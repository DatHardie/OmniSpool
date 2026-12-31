// LCDWIKI ES3C40P: ST7796S on SPI2, FT6336U on I2C
#if defined(ARDUINO_ARCH_ESP32)
#include "OsdPanel.h"

#include "../ui/OsdScroll.h"
#include "../ui/OsdSent.h"
#include "../ui/OsdUi.h"

#include <Arduino.h>
#include <lvgl.h>

#include "driver/i2c_master.h"
#include "driver/spi_master.h"
#include "esp32-hal-i2c.h"
#include "esp_heap_caps.h"
#include "esp_lcd_io_spi.h"
#include "esp_lcd_panel_io.h"

#include <algorithm>
#include <atomic>
#include <initializer_list>
#include <iterator>

namespace osd::panel {

namespace {

// LCDWIKI ES3C40P specification, 4.2
constexpr int PinSck = 12, PinMosi = 11, PinMiso = 13, PinCs = 10, PinDc = 46;
constexpr int PinBacklight = 45; // high: on
constexpr int LightHz = 25000, LightBits = 8; // 25 kHz: not audible
constexpr int Duties[] = {26, 55, 100, 167, 256}; // even steps for the eye
static_assert(std::size(Duties) == ui::MaxBrightness);
constexpr int Width = 320, Height = 480, Lines = 48;
constexpr std::uint16_t TouchAddress = 0x38;
// ST7796S, MIPI DCS commands
constexpr std::uint8_t Nothing = 0x00, SleepIn = 0x10, SleepOut = 0x11, DisplayOff = 0x28, DisplayOn = 0x29, Columns = 0x2A,
                       Rows = 0x2B, Write = 0x2C, ScrollRows = 0x33, ScrollStart = 0x37;

esp_lcd_panel_io_handle_t g_io = nullptr;
i2c_master_dev_handle_t g_touch = nullptr;
lv_display_t *g_display = nullptr;
bool g_on = true;
int g_level = ui::MaxBrightness;
int g_duty = 0;         // of the backlight now
bool g_swallow = false; // finger that woke the display
bool g_pressed = false; // last good touch reading
lv_point_t g_point = {};
std::atomic<int> g_windows{0}; // color transfers to come
ui::Sent *g_sent = nullptr;
TaskHandle_t g_sender = nullptr;
SemaphoreHandle_t g_idle = nullptr; // the sender's
lv_area_t g_area = {};
ui::scroll::Part g_parts[ui::scroll::MaxParts];
int g_partCount = 0;
std::uint16_t *g_pixels = nullptr;

bool colorDone(esp_lcd_panel_io_handle_t, esp_lcd_panel_io_event_data_t *, void *)
{
    if (--g_windows == 0)
        lv_display_flush_ready(g_display);
    return false;
}

void sendCommand(lv_display_t *, const std::uint8_t *cmd, size_t, const std::uint8_t *param, size_t n)
{
    esp_lcd_panel_io_tx_param(g_io, cmd[0], param, n);
}

void send(std::uint8_t cmd, std::initializer_list<int> values)
{
    std::uint8_t bytes[6];
    size_t n = 0;
    for (const int v : values) {
        bytes[n++] = static_cast<std::uint8_t>(v >> 8);
        bytes[n++] = static_cast<std::uint8_t>(v);
    }
    esp_lcd_panel_io_tx_param(g_io, cmd, bytes, n);
}

// Moves pixels, see Sent
void sendRows(int x1, int x2, int from, int count, std::uint16_t *pixels)
{
    for (int done = 0; done < count; done += ui::Sent::MaxRows) {
        const int rows = std::min(count - done, ui::Sent::MaxRows);
        ui::Sent::Window w;
        if (!g_sent->changed(x1, x2, from + done, rows, pixels + done * (x2 - x1 + 1), &w))
            continue;
        send(Columns, {w.x1, w.x2});
        send(Rows, {w.row, w.row + w.rows - 1});
        ++g_windows;
        const auto bytes = static_cast<size_t>((w.x2 - w.x1 + 1) * w.rows * 2);
        if (esp_lcd_panel_io_tx_color(g_io, Write, w.pixels, bytes) != ESP_OK)
            colorDone(nullptr, nullptr, nullptr); // else LVGL waits forever
    }
}

// Compares and sends while LVGL draws on
void sendAreas(void *)
{
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        lv_draw_rgb565_swap(g_pixels, lv_area_get_size(&g_area)); // panel wants big endian
        g_windows = 1; // this loop
        std::uint16_t *pixels = g_pixels;
        for (int i = 0; i < g_partCount; ++i) {
            const int rows = g_parts[i].y2 - g_parts[i].y1 + 1;
            sendRows(g_area.x1, g_area.x2, g_parts[i].row, rows, pixels);
            pixels += rows * lv_area_get_width(&g_area);
        }
        xSemaphoreGive(g_idle);
        colorDone(nullptr, nullptr, nullptr);
    }
}

void flush(lv_display_t *, const lv_area_t *area, std::uint8_t *pixels)
{
    xSemaphoreTake(g_idle, portMAX_DELAY);
    g_area = *area;
    g_partCount = ui::scroll::split(area->y1, area->y2, g_parts);
    g_pixels = reinterpret_cast<std::uint16_t *>(pixels);
    xTaskNotifyGive(g_sender);
}

void shiftRows(const ui::scroll::Shift &shift)
{
    const int height = shift.height ? shift.height : Height;
    xSemaphoreTake(g_idle, portMAX_DELAY);
    send(ScrollRows, {shift.top, height, Height - shift.top - height});
    send(ScrollStart, {shift.top + shift.offset});
    xSemaphoreGive(g_idle);
}

void blankRows(const ui::scroll::Shift &rows, lv_color_t color)
{
    xSemaphoreTake(g_idle, portMAX_DELAY);
    esp_lcd_panel_io_tx_param(g_io, Nothing, nullptr, 0); // waits for the transfers
    auto *pixels = reinterpret_cast<std::uint16_t *>(lv_display_get_buf_active(g_display)->data);
    std::fill_n(pixels, Width * ui::Sent::MaxRows, __builtin_bswap16(lv_color_to_u16(color)));
    g_windows = 1; // LVGL waits for none of these
    for (int done = 0; done < rows.height; done += ui::Sent::MaxRows)
        sendRows(0, Width - 1, rows.top + done, std::min(rows.height - done, ui::Sent::MaxRows), pixels);
    esp_lcd_panel_io_tx_param(g_io, Nothing, nullptr, 0);
    xSemaphoreGive(g_idle);
}

void light(int duty)
{
    if (duty != g_duty)
        ledcWrite(PinBacklight, duty);
    g_duty = duty;
}

// Waits for running color transfers first
void setPanel(bool on)
{
    xSemaphoreTake(g_idle, portMAX_DELAY);
    if (on) {
        esp_lcd_panel_io_tx_param(g_io, SleepOut, nullptr, 0);
        vTaskDelay(pdMS_TO_TICKS(120));
        esp_lcd_panel_io_tx_param(g_io, DisplayOn, nullptr, 0);
        light(Duties[g_level - 1]);
    } else {
        light(0);
        esp_lcd_panel_io_tx_param(g_io, DisplayOff, nullptr, 0);
        esp_lcd_panel_io_tx_param(g_io, SleepIn, nullptr, 0);
        vTaskDelay(pdMS_TO_TICKS(6)); // 5 ms before the next command
        g_sent->forget(); // the dark panel gets everything anew
        lv_obj_invalidate(lv_screen_active());
    }
    xSemaphoreGive(g_idle);
    g_on = on;
}

// FT6336U: TD_STATUS, then the first point
bool touchRead(std::uint8_t *r, size_t n)
{
    std::uint8_t reg = 0x02;
    return g_touch && i2c_master_transmit_receive(g_touch, &reg, 1, r, n, 20) == ESP_OK;
}

#if defined(OSD_SCRIPT)
volatile int g_scriptReads = 0; // left with a finger
int g_scriptCount = 1;
lv_point_t g_scriptFrom = {}, g_scriptTo = {};
#endif

void readTouch(lv_indev_t *, lv_indev_data_t *data)
{
    std::uint8_t r[5] = {};
#if defined(OSD_SCRIPT)
    g_pressed = g_scriptReads > 0;
    if (g_pressed) {
        --g_scriptReads;
        const int left = g_scriptReads;
        g_point.x = g_scriptTo.x;
        g_point.y = g_scriptTo.y + (g_scriptFrom.y - g_scriptTo.y) * left / g_scriptCount;
    } else
#endif
    // Failed read: keep the last state
    if (touchRead(r, sizeof r)) {
        const std::uint8_t points = r[0] & 0x0F;
        g_pressed = points >= 1 && points <= 2; // FT6336U: two at most
        if (g_pressed) {
            g_point.x = ((r[1] & 0x0F) << 8) | r[2];
            g_point.y = ((r[3] & 0x0F) << 8) | r[4];
        }
    }
    data->state = LV_INDEV_STATE_RELEASED;
    data->point = g_point;
    if (!g_on) {
        if (g_pressed) {
            setPanel(true); // wake only, no click
            g_swallow = true;
        }
    }
    if (g_swallow) {
        g_swallow = g_pressed;
        if (g_pressed)
            lv_display_trigger_activity(g_display); // held finger counts
        return;
    }
    if (!g_pressed)
        return;
    data->state = LV_INDEV_STATE_PRESSED;
}

std::uint32_t tick()
{
    return millis();
}

bool startPanel()
{
    spi_bus_config_t bus = {};
    bus.sclk_io_num = PinSck;
    bus.mosi_io_num = PinMosi;
    bus.miso_io_num = PinMiso;
    bus.quadwp_io_num = -1;
    bus.quadhd_io_num = -1;
    bus.max_transfer_sz = Width * Lines * 2;
    if (spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO) != ESP_OK)
        return false;
    esp_lcd_panel_io_spi_config_t io = {};
    io.cs_gpio_num = static_cast<gpio_num_t>(PinCs);
    io.dc_gpio_num = static_cast<gpio_num_t>(PinDc);
    io.spi_mode = 0;
    io.pclk_hz = 15 * 1000 * 1000; // at most (ST7796S 7.4.3)
    io.trans_queue_depth = 10;
    io.on_color_trans_done = colorDone;
    io.lcd_cmd_bits = 8;
    io.lcd_param_bits = 8;
    return esp_lcd_new_panel_io_spi(static_cast<esp_lcd_spi_bus_handle_t>(SPI2_HOST), &io, &g_io)
        == ESP_OK;
}

// Own device on Wire's bus, if it answers
void startTouch()
{
    auto *bus = static_cast<i2c_master_bus_handle_t>(i2cBusHandle(0));
    if (!bus)
        return;
    i2c_device_config_t dev = {};
    dev.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    dev.device_address = TouchAddress;
    dev.scl_speed_hz = 400000;
    if (i2c_master_bus_add_device(bus, &dev, &g_touch) != ESP_OK) {
        g_touch = nullptr;
        return;
    }
    // Ready 300 ms after power-up (data sheet)
    std::uint8_t r[1];
    for (int i = 0; i < 10; ++i) {
        if (touchRead(r, sizeof r))
            return;
        vTaskDelay(pdMS_TO_TICKS(50));
    }
    i2c_master_bus_rm_device(g_touch);
    g_touch = nullptr;
}

} // namespace

bool begin()
{
    if (!ledcAttach(PinBacklight, LightHz, LightBits) || !ledcWrite(PinBacklight, 0) || !startPanel())
        return false;
    startTouch();
    lv_tick_set_cb(tick);
    g_display = lv_st7796_create(Width, Height, LV_LCD_FLAG_BGR, sendCommand, nullptr);
    const size_t size = Width * Lines * 2;
    void *buf1 = heap_caps_malloc(size, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    void *buf2 = heap_caps_malloc(size, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    if (!g_display || !buf1 || !buf2)
        return false;
    lv_st7796_set_invert(g_display, true); // measured: BGR and inverted
    static ui::Sent sent(static_cast<std::uint16_t *>(heap_caps_malloc(Width * Height * 2, MALLOC_CAP_SPIRAM)), Width, Height);
    g_sent = &sent;
    g_idle = xSemaphoreCreateBinary();
    if (!g_idle || xTaskCreatePinnedToCore(sendAreas, "panel", 3072, nullptr, uxTaskPriorityGet(nullptr) + 3, &g_sender, 0) != pdPASS)
        return false;
    xSemaphoreGive(g_idle);
    lv_display_set_flush_cb(g_display, flush);
    ui::scroll::begin(g_display, {shiftRows, blankRows});
    lv_display_set_buffers(g_display, buf1, buf2, size, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_indev_t *touch = lv_indev_create();
    lv_indev_set_type(touch, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(touch, readTouch);
    return true;
}

bool hasTouch()
{
    return g_touch;
}

void wake()
{
    lv_display_trigger_activity(g_display);
    if (!g_on)
        setPanel(true);
    light(Duties[g_level - 1]); // first time after begin()
}

void setBrightness(int level)
{
    g_level = level;
    if (g_duty > 0)
        light(Duties[level - 1]);
}

bool isOn()
{
    return g_on;
}

#if defined(OSD_SCRIPT)
void touch(int x, int fromY, int toY, int reads)
{
    g_scriptFrom.x = g_scriptTo.x = x;
    g_scriptFrom.y = fromY;
    g_scriptTo.y = toY;
    g_scriptCount = reads;
    g_scriptReads = reads;
}
#endif

void turnOffAfter(std::uint32_t offMs)
{
    if (g_on && offMs && lv_display_get_inactive_time(g_display) > offMs)
        setPanel(false);
}

} // namespace osd::panel
#endif

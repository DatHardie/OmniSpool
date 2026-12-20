// LCDWIKI ES3C40P: ST7796S on SPI2, FT6336U on I2C
#if defined(ARDUINO_ARCH_ESP32)
#include "../OmniSpoolDevice.h"
#include "../i18n/OsdTexts.h"
#include "../ui/OsdFonts.h"
#include "../ui/OsdHome.h"

#include <Arduino.h>
#include <Preferences.h>
#include <lvgl.h>

#include "driver/i2c_master.h"
#include "driver/spi_master.h"
#include "esp32-hal-i2c.h"
#include "esp_heap_caps.h"
#include "esp_lcd_io_spi.h"
#include "esp_lcd_panel_io.h"
#include "esp_timer.h"

namespace osd {

namespace {

// LCDWIKI ES3C40P specification, 4.2
constexpr int PinSck = 12, PinMosi = 11, PinMiso = 13, PinCs = 10, PinDc = 46;
constexpr int PinBacklight = 45; // high: on
constexpr int Width = 320, Height = 480, Lines = 48;
constexpr std::uint16_t TouchAddress = 0x38;
constexpr std::uint32_t DefaultOffSeconds = 30; // user decision 2026-12-20
constexpr const char *Prefs = "omnispool";
// ST7796S, MIPI DCS commands
constexpr std::uint8_t Nop = 0x00, SleepIn = 0x10, SleepOut = 0x11, DisplayOff = 0x28, DisplayOn = 0x29;

esp_lcd_panel_io_handle_t g_io = nullptr;
i2c_master_dev_handle_t g_touch = nullptr;
lv_display_t *g_display = nullptr;
std::uint32_t g_offMs = 0;
bool g_on = true;
bool g_swallow = false; // finger that woke the display
bool g_pressed = false; // last good touch reading
lv_point_t g_point = {};
int g_firmware = 0;
std::uint32_t g_offSeconds = 0;
home::Page g_page = home::Page::Home;
bool g_rebuild = false; // set by the screen's buttons
std::int64_t g_flushUs = 0, g_flushFrom = 0; // waiting for or calling flush

bool colorDone(esp_lcd_panel_io_handle_t, esp_lcd_panel_io_event_data_t *, void *)
{
    lv_display_flush_ready(g_display);
    return false;
}

void sendCommand(lv_display_t *, const std::uint8_t *cmd, size_t, const std::uint8_t *param, size_t n)
{
    esp_lcd_panel_io_tx_param(g_io, cmd[0], param, n);
}

void sendColor(lv_display_t *, const std::uint8_t *cmd, size_t, std::uint8_t *param, size_t n)
{
    lv_draw_rgb565_swap(param, n / 2); // panel wants big endian
    if (esp_lcd_panel_io_tx_color(g_io, cmd[0], param, n) != ESP_OK)
        lv_display_flush_ready(g_display); // else LVGL waits forever
}

// Waits for running color transfers first
void setPanel(bool on)
{
    if (on) {
        esp_lcd_panel_io_tx_param(g_io, SleepOut, nullptr, 0);
        vTaskDelay(pdMS_TO_TICKS(120));
        esp_lcd_panel_io_tx_param(g_io, DisplayOn, nullptr, 0);
        digitalWrite(PinBacklight, HIGH);
    } else {
        digitalWrite(PinBacklight, LOW);
        esp_lcd_panel_io_tx_param(g_io, DisplayOff, nullptr, 0);
        esp_lcd_panel_io_tx_param(g_io, SleepIn, nullptr, 0);
        vTaskDelay(pdMS_TO_TICKS(6)); // 5 ms before the next command
    }
    g_on = on;
}

// FT6336U: TD_STATUS, then the first point
bool touchRead(std::uint8_t *r, size_t n)
{
    std::uint8_t reg = 0x02;
    return g_touch && i2c_master_transmit_receive(g_touch, &reg, 1, r, n, 20) == ESP_OK;
}

void readTouch(lv_indev_t *, lv_indev_data_t *data)
{
    std::uint8_t r[5] = {};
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
    home::setTouch(g_point.x, g_point.y);
}

void showMemory(lv_timer_t *)
{
    home::setMemory(heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                    heap_caps_get_largest_free_block(MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL),
                    heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
}

std::uint32_t tick()
{
    return millis();
}

void flushStarts(lv_event_t *)
{
    g_flushFrom = esp_timer_get_time();
}

void flushEnds(lv_event_t *)
{
    g_flushUs += esp_timer_get_time() - g_flushFrom;
}

// Waits for queued color transfers
void drain()
{
    esp_lcd_panel_io_tx_param(g_io, Nop, nullptr, 0);
}

// Whole screen until the panel has it; ms
void redraw(std::uint32_t *totalMs, std::uint32_t *cpuMs)
{
    drain(); // nothing in flight before the start
    lv_obj_invalidate(lv_screen_active());
    g_flushUs = 0;
    const std::int64_t start = esp_timer_get_time();
    lv_refr_now(g_display);
    const std::int64_t last = esp_timer_get_time();
    drain(); // the last strip
    const std::int64_t end = esp_timer_get_time();
    g_flushUs += end - last;
    const std::int64_t total = end - start;
    *totalMs = static_cast<std::uint32_t>(total / 1000);
    *cpuMs = static_cast<std::uint32_t>((total - g_flushUs) / 1000);
}

// First draw of new screen, then cached glyphs
void measureRedraw()
{
    std::uint32_t first, firstCpu, again, againCpu;
    redraw(&first, &firstCpu);
    redraw(&again, &againCpu);
    home::setRedraw(first, firstCpu, again, againCpu);
}

void changeLanguage(texts::Language language)
{
    texts::setLanguage(language);
    Preferences prefs;
    if (prefs.begin(Prefs, false)) {
        prefs.putString("lang", texts::code(language));
        prefs.end();
    }
    g_rebuild = true; // not inside the button's event
}

void changePage(home::Page page)
{
    g_page = page;
    g_rebuild = true;
}

void buildScreen()
{
    home::create(lv_screen_active(), g_firmware, g_offSeconds, g_page, {changeLanguage, changePage});
    measureRedraw();
    showMemory(nullptr); // after the glyph caches filled
}

// The only task that calls lv_*
void uiTask(void *)
{
    for (;;) {
        std::uint32_t wait = lv_timer_handler();
        if (g_rebuild) {
            g_rebuild = false;
            buildScreen();
        }
        if (g_on && g_offMs && lv_display_get_inactive_time(g_display) > g_offMs)
            setPanel(false);
        wait = wait < 5 ? 5 : (wait > 30 ? 30 : wait);
        vTaskDelay(pdMS_TO_TICKS(wait));
    }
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
    io.pclk_hz = 20 * 1000 * 1000;
    io.trans_queue_depth = 10;
    io.on_color_trans_done = colorDone;
    io.lcd_cmd_bits = 8;
    io.lcd_param_bits = 8;
    return esp_lcd_new_panel_io_spi(static_cast<esp_lcd_spi_bus_handle_t>(SPI2_HOST), &io, &g_io)
        == ESP_OK;
}

// Own device on Wire's bus; true: it answers
bool startTouch()
{
    auto *bus = static_cast<i2c_master_bus_handle_t>(i2cBusHandle(0));
    if (!bus)
        return false;
    i2c_device_config_t dev = {};
    dev.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    dev.device_address = TouchAddress;
    dev.scl_speed_hz = 400000;
    if (i2c_master_bus_add_device(bus, &dev, &g_touch) != ESP_OK) {
        g_touch = nullptr;
        return false;
    }
    // Ready 300 ms after power-up (data sheet)
    std::uint8_t r[1];
    for (int i = 0; i < 10; ++i) {
        if (touchRead(r, sizeof r))
            return true;
        vTaskDelay(pdMS_TO_TICKS(50));
    }
    return false;
}

} // namespace

bool begin(int firmware)
{
    pinMode(PinBacklight, OUTPUT);
    digitalWrite(PinBacklight, LOW);
    if (!startPanel())
        return false;
    const bool hasTouch = startTouch();
    Preferences prefs;
    std::uint32_t offSeconds = DefaultOffSeconds;
    texts::Language language = texts::Language::English;
    if (prefs.begin(Prefs, true)) {
        offSeconds = prefs.getUInt("disp_off_s", DefaultOffSeconds); // 0: never
        language = texts::fromCode(prefs.getString("lang", "en").c_str());
        prefs.end();
    }
    texts::setLanguage(language);
    if (!hasTouch)
        offSeconds = 0; // nothing could wake it
    g_offMs = offSeconds * 1000;

    lv_init();
    lv_tick_set_cb(tick);
    fonts::begin(); // else built-in font, no umlauts
    g_display = lv_st7796_create(Width, Height, LV_LCD_FLAG_BGR, sendCommand, sendColor);
    lv_st7796_set_invert(g_display, true); // measured: BGR and inverted
    const size_t size = Width * Lines * 2;
    void *buf1 = heap_caps_malloc(size, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    void *buf2 = heap_caps_malloc(size, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    if (!g_display || !buf1 || !buf2)
        return false;
    lv_display_set_buffers(g_display, buf1, buf2, size, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_add_event_cb(g_display, flushStarts, LV_EVENT_FLUSH_WAIT_START, nullptr);
    lv_display_add_event_cb(g_display, flushEnds, LV_EVENT_FLUSH_WAIT_FINISH, nullptr);
    lv_display_add_event_cb(g_display, flushStarts, LV_EVENT_FLUSH_START, nullptr);
    lv_display_add_event_cb(g_display, flushEnds, LV_EVENT_FLUSH_FINISH, nullptr);
    lv_indev_t *touch = lv_indev_create();
    lv_indev_set_type(touch, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(touch, readTouch);

    g_firmware = firmware;
    g_offSeconds = offSeconds;
    lv_timer_create(showMemory, 2000, nullptr);
    buildScreen();
    digitalWrite(PinBacklight, HIGH);
    // Core 0; loop() and reader on core 1
    return xTaskCreatePinnedToCore(uiTask, "ui", 8192, nullptr, 1, nullptr, 0) == pdPASS;
}

} // namespace osd
#endif

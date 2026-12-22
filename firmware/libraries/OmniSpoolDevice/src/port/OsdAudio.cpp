#if defined(ARDUINO_ARCH_ESP32)
#include "OsdAudio.h"

#include "../session/OsdSounds.h"

#include <Arduino.h>

#include <algorithm>
#include <atomic>
#include <iterator>

#include "driver/i2c_master.h"
#include "driver/i2s_std.h"
#include "esp32-hal-i2c.h"

namespace osd::audio {

namespace {

// LCDWIKI ES3C40P, schematic: IO8 goes to DSDIN of the codec, IO6 is its output
constexpr gpio_num_t PinMclk = GPIO_NUM_4, PinBclk = GPIO_NUM_5, PinData = GPIO_NUM_8, PinSelect = GPIO_NUM_7;
constexpr int PinAmplifier = 1; // low: on
constexpr std::uint8_t CodecAddress = 0x18;

i2c_master_dev_handle_t g_codec = nullptr;
i2s_chan_handle_t g_channel = nullptr;
TaskHandle_t g_task = nullptr;
std::atomic<int> g_next{0}; // tone * 256 + volume, 0: none

struct Request
{
    std::uint8_t sound = 0, volume = 0; // sound 0: none
    std::uint8_t time = 0;              // 100 ms, 0: no end
    std::uint8_t count = 0;             // the same one again
    bool operator==(const Request &o) const
    {
        return sound == o.sound && volume == o.volume && time == o.time && count == o.count;
    }
};
std::atomic<Request> g_run{Request()};
#if defined(OSD_SCRIPT)
std::atomic<unsigned> g_played{0}, g_failed{0};
std::atomic<int> g_last{0}, g_running{0};
std::atomic<unsigned> g_blocks{0}, g_slowest{0};
#endif

struct Register
{
    std::uint8_t address, value;
};

// Playback only, clock from MCLK = 256 * sample rate, slave, I2S 16 bit.
// Values from Espressif's es8311 component (esp-bsp 850ee48)
// Copyright (c) Espressif Systems (Shanghai) CO LTD, Apache-2.0
constexpr Register Setup[] = {
    {0x00, 0x00}, {0x00, 0x80},               // out of reset, power on
    {0x01, 0x3F},                             // all clocks, MCLK pin
    {0x02, 0x00}, {0x03, 0x10}, {0x04, 0x10}, // dividers for 256 fs
    {0x05, 0x00}, {0x06, 0x03}, {0x07, 0x00}, {0x08, 0xFF},
    {0x09, 0x0C}, {0x0A, 0x0C},               // 16 bit, I2S
    {0x0D, 0x01}, {0x0E, 0x02},               // analog part
    {0x12, 0x00}, {0x13, 0x10},               // DAC and its output
    {0x1C, 0x6A}, {0x37, 0x08},               // no equalizers
    {0x32, 0xBF},                             // 0 dB, the samples set the volume
};

bool write(const Register &r)
{
    const std::uint8_t bytes[] = {r.address, r.value};
    return i2c_master_transmit(g_codec, bytes, sizeof bytes, 20) == ESP_OK;
}

// Needs the clock
bool startCodec()
{
    if (!write({0x00, 0x1F})) // reset
        return false;
    vTaskDelay(pdMS_TO_TICKS(20));
    for (const Register &r : Setup) {
        if (!write(r))
            return false;
    }
    return true;
}

bool startChannel()
{
    i2s_chan_config_t channel = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_AUTO, I2S_ROLE_MASTER);
    channel.auto_clear_after_cb = true; // silence, not the last block again
    if (i2s_new_channel(&channel, &g_channel, nullptr) != ESP_OK)
        return false;
    i2s_std_config_t config = {};
    config.clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(Synth::Rate); // MCLK 256 fs
    config.slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO);
    config.slot_cfg.slot_mask = I2S_STD_SLOT_BOTH;
    config.gpio_cfg.mclk = PinMclk;
    config.gpio_cfg.bclk = PinBclk;
    config.gpio_cfg.ws = PinSelect;
    config.gpio_cfg.dout = PinData;
    config.gpio_cfg.din = I2S_GPIO_UNUSED;
    if (i2s_channel_init_std_mode(g_channel, &config) == ESP_OK)
        return true;
    i2s_del_channel(g_channel);
    g_channel = nullptr;
    return false;
}

bool send(const std::int16_t *samples, std::size_t count)
{
    std::size_t written = 0;
    return i2s_channel_write(g_channel, samples, count * sizeof *samples, &written, 200) == ESP_OK;
}

// Needs the clock; before the first tone nobody else uses the bus
bool g_codecRuns = false;

std::int16_t g_samples[256]; // of the task
constexpr std::int16_t Silence[256] = {};

bool playTone(int next)
{
    bool sent = true;
    Synth synth(next / 256, next % 256);
    for (std::size_t n = std::size(g_samples); n == std::size(g_samples);) {
        n = synth.fill(g_samples, std::size(g_samples));
        sent = (n == 0 || send(g_samples, n)) && sent;
    }
#if defined(OSD_SCRIPT)
    g_last = next / 256;
    ++g_played;
#endif
    return sent;
}

// Until another request or a tone; over: its time is up
bool playRunning(const Request &request, bool *over)
{
    bool sent = true;
    Running running(request.sound, request.volume);
    int left = request.time * (Synth::Rate / 10);
    for (bool last = false; !last;) {
        *over = request.time && left <= 0;
        last = *over || g_next != 0 || !(g_run.load() == request);
#if defined(OSD_SCRIPT)
        const unsigned long start = micros();
#endif
        running.fill(g_samples, std::size(g_samples), last);
#if defined(OSD_SCRIPT)
        g_slowest = std::max<unsigned>(g_slowest, micros() - start);
        ++g_blocks;
        g_running = last ? 0 : request.sound;
#endif
        sent = send(g_samples, std::size(g_samples)) && sent;
        left -= static_cast<int>(std::size(g_samples));
    }
    for (int i = 0; i < 3; ++i)
        send(Silence, std::size(Silence)); // sets the next tone apart
    return sent;
}

void playTask(void *)
{
    Request over; // its time is up
    for (;;) {
        bool sent = true;
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        const auto runs = [&over] {
            const Request request = g_run;
            return request.sound && !(request == over);
        };
        if ((!g_next && !runs()) || i2s_channel_enable(g_channel) != ESP_OK)
            continue;
        // Again after an error
        g_codecRuns = g_codecRuns || startCodec();
        if (g_codecRuns) {
            digitalWrite(PinAmplifier, LOW);
            // The amplifier needs about 100 ms, FM8002E
            for (int i = 0; i < 5; ++i)
                sent = send(Silence, std::size(Silence)) && sent;
            for (;;) {
                if (const int next = g_next.exchange(0)) {
                    sent = playTone(next) && sent;
                } else if (runs()) {
                    const Request request = g_run;
                    bool ended = false;
                    sent = playRunning(request, &ended) && sent;
                    if (ended || request.time)
                        over = request; // a preview does not go on after a tone
                } else {
                    break;
                }
            }
            // Longer than the DMA buffers hold
            for (int i = 0; i < 8; ++i)
                send(Silence, std::size(Silence));
            digitalWrite(PinAmplifier, HIGH);
        }
#if defined(OSD_SCRIPT)
        g_failed += !g_codecRuns || !sent;
#endif
        i2s_channel_disable(g_channel);
    }
}

} // namespace

bool begin()
{
    pinMode(PinAmplifier, OUTPUT);
    digitalWrite(PinAmplifier, HIGH);
    auto *bus = static_cast<i2c_master_bus_handle_t>(i2cBusHandle(0));
    if (!bus || i2c_master_probe(bus, CodecAddress, 20) != ESP_OK)
        return false;
    i2c_device_config_t device = {};
    device.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    device.device_address = CodecAddress;
    device.scl_speed_hz = 400000;
    if (i2c_master_bus_add_device(bus, &device, &g_codec) != ESP_OK)
        return false;
    if (!startChannel())
        return false;
    if (i2s_channel_enable(g_channel) == ESP_OK) {
        g_codecRuns = startCodec();
        i2s_channel_disable(g_channel);
    }
    return xTaskCreatePinnedToCore(playTask, "tones", 4096, nullptr, 2, &g_task, 0) == pdPASS;
}

void play(int tone, int volume)
{
    if (!g_task)
        return;
    g_next = tone * 256 + volume;
    xTaskNotifyGive(g_task);
}

void run(int sound, int volume, int ms)
{
    if (!g_task)
        return;
    const Request before = g_run;
    g_run = Request{static_cast<std::uint8_t>(sound), static_cast<std::uint8_t>(volume),
                    static_cast<std::uint8_t>(std::min(ms / 100, 255)), static_cast<std::uint8_t>(before.count + 1)};
    xTaskNotifyGive(g_task);
}

#if defined(OSD_SCRIPT)
State state()
{
    return {g_played, g_failed, g_task ? static_cast<unsigned>(uxTaskGetStackHighWaterMark(g_task)) : 0, g_last,
            g_running, g_blocks, g_slowest};
}
#endif

} // namespace osd::audio
#endif

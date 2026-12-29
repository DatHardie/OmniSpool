#if defined(ARDUINO_ARCH_ESP32)
#include "OsdOta.h"

#include "OsdHttp.h"

#include <OmniSpoolUpdate.h>
#include <OsuRelease.h>
#include <Preferences.h>

#include <atomic>
#include <memory>
#include <mutex>
#include <utility>

#include "esp_ota_ops.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace osd {

namespace {

constexpr const char *Space = "osd-update", *TriedKey = "tried"; // NVS

struct Job
{
    std::string address, board; // board: only look
    osc::release::Offer offer;
    unsigned id = 0;
};

std::mutex g_lock; // for the next three
std::unique_ptr<UpdatePort::Reply> g_reply;
bool g_running = false; // one task at a time
bool g_final = false;   // it becomes the next start now
std::atomic<unsigned> g_wanted{0}; // id of the last job
std::atomic<std::uint32_t> g_loaded{0}, g_all{0};
#if defined(OSD_SCRIPT)
std::atomic<unsigned> g_stackLeft{0};
#endif

void remember(bool tried)
{
    Preferences store;
    if (!store.begin(Space, false))
        return;
    if (tried)
        store.putBool(TriedKey, true);
    else if (store.isKey(TriedKey))
        store.remove(TriedKey);
    store.end();
}

// false: given up; else it is final
bool keep(unsigned id)
{
    const std::lock_guard<std::mutex> lock(g_lock);
    return g_final = g_wanted == id;
}

UpdatePort::Reply load(const Job &job)
{
    UpdatePort::Reply reply;
    const auto stop = [&job] { return g_wanted != job.id; };
    const NoPowerSave fast;
    // Until data comes: it opens the connection itself
    std::unique_lock<std::mutex> alone(handshake());
    osu::Answer answer;
    if (!job.board.empty()) {
        answer = osu::look(job.address, job.board, stop, &reply.offer);
    } else {
        osu::Firmware firmware;
        firmware.address = job.address;
        firmware.offer = job.offer;
        firmware.stop = stop;
        firmware.loaded = [&alone](std::uint32_t bytes, std::uint32_t all) {
            if (alone)
                alone.unlock();
            g_all = all;
            g_loaded = bytes;
        };
        firmware.keep = [&job] {
            const bool good = keep(job.id);
            if (good)
                remember(true);
            return good;
        };
        answer = osu::install(firmware);
        if (!answer.error.isEmpty())
            remember(false);
    }
    reply.status = answer.status;
    reply.network = answer.network;
    reply.error = answer.error;
    return reply;
}

void run(void *data)
{
    {
        const std::unique_ptr<Job> job(static_cast<Job *>(data));
        UpdatePort::Reply reply = load(*job);
#if defined(OSD_SCRIPT)
        g_stackLeft = uxTaskGetStackHighWaterMark(nullptr);
#endif
        const std::lock_guard<std::mutex> lock(g_lock);
        g_running = g_final = false;
        if (g_wanted == job->id)
            g_reply = std::make_unique<UpdatePort::Reply>(std::move(reply));
    }
    vTaskDelete(nullptr);
}

void start(std::unique_ptr<Job> job)
{
    const std::lock_guard<std::mutex> lock(g_lock);
    g_reply.reset();
    g_loaded = g_all = 0;
    job->id = ++g_wanted;
    // One given up needs a moment to end
    if (!g_running && xTaskCreatePinnedToCore(run, "ota", osu::StackBytes, job.get(), 1, nullptr, 0) == pdPASS) {
        g_running = true;
        job.release();
        return;
    }
    g_reply = std::make_unique<UpdatePort::Reply>();
    if (g_running)
        g_reply->error = downloadStillEnds();
    else
        g_reply->network = osc::onlineText(osc::Online::NoMemory);
}

} // namespace

UpdatePort updatePort(const std::string &board)
{
    UpdatePort port;
    port.look = [board](const std::string &address) {
        auto job = std::make_unique<Job>();
        job->address = address;
        job->board = board;
        start(std::move(job));
    };
    port.install = [](const std::string &address, const osc::release::Offer &offer) {
        auto job = std::make_unique<Job>();
        job->address = address;
        job->offer = offer;
        start(std::move(job));
    };
    port.next = [](UpdatePort::Reply *reply) {
        const std::lock_guard<std::mutex> lock(g_lock);
        if (!g_reply)
            return false;
        *reply = std::move(*g_reply);
        g_reply.reset();
        return true;
    };
    port.loaded = [](std::uint32_t *all) {
        *all = g_all;
        return g_loaded.load();
    };
    port.abandon = [] {
        const std::lock_guard<std::mutex> lock(g_lock);
        if (g_final || (g_reply && g_loaded))
            return false;
        ++g_wanted;
        g_reply.reset();
        return true;
    };
    port.restart = [] { esp_restart(); };
    port.busy = [] {
        const std::lock_guard<std::mutex> lock(g_lock);
        return g_running;
    };
    return port;
}

#if defined(OSD_SCRIPT)
unsigned updateStackLeft()
{
    return g_stackLeft;
}
#endif

FirmwareNote updateNote()
{
    bool tried = false;
    Preferences store;
    if (store.begin(Space, true)) { // fails before the first update
        tried = store.isKey(TriedKey);
        store.end();
    }
    if (!tried)
        return FirmwareNote::None;
    esp_ota_img_states_t state = ESP_OTA_IMG_UNDEFINED;
    esp_ota_get_state_partition(esp_ota_get_running_partition(), &state);
    if (state == ESP_OTA_IMG_PENDING_VERIFY)
        return FirmwareNote::Checking;
    // None: flashed from the PC since then
    return esp_ota_get_last_invalid_partition() ? FirmwareNote::WentBack : FirmwareNote::None;
}

void rememberUpdate()
{
    remember(true);
}

void confirmFirmware()
{
    osu::confirm();
    remember(false);
}

} // namespace osd
#endif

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

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace osd {

namespace {

constexpr const char *Space = "osd-update", *TriedKey = "tried"; // NVS

struct Job
{
    std::string url;
    std::uint32_t size = 0; // 0: a small file
    osc::Bytes sha256;
    int version = 0;
    unsigned id = 0;
};

std::mutex g_lock; // for the next three
std::unique_ptr<UpdatePort::Reply> g_reply;
bool g_running = false; // one task at a time
bool g_final = false;   // it becomes the next start now
std::atomic<unsigned> g_wanted{0}; // id of the last job
std::atomic<std::uint32_t> g_loaded{0};
#if defined(OSD_SCRIPT)
std::atomic<unsigned> g_stackLeft{0};
#endif

void remember(int version) // 0: forget
{
    Preferences store;
    if (!store.begin(Space, false))
        return;
    if (version > 0)
        store.putInt(TriedKey, version);
    else if (store.isKey(TriedKey))
        store.remove(TriedKey);
    store.end();
}

// false: given up; else it cannot be given up any more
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
    osu::Answer answer;
    if (job.size == 0) {
        answer = osu::loadDescription(job.url, stop, &reply.body);
    } else {
        osu::Firmware firmware;
        firmware.url = job.url;
        firmware.size = job.size;
        firmware.sha256 = job.sha256;
        firmware.stop = stop;
        firmware.loaded = [](std::uint32_t bytes) { g_loaded = bytes; };
        firmware.keep = [&job] {
            const bool good = keep(job.id);
            if (good)
                remember(job.version);
            return good;
        };
        answer = osu::install(firmware);
        if (!answer.error.isEmpty())
            remember(0);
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
    g_loaded = 0;
    job->id = ++g_wanted;
    // One given up needs a moment to end
    if (!g_running && xTaskCreatePinnedToCore(run, "ota", osu::StackBytes, job.get(), 1, nullptr, 0) == pdPASS) {
        g_running = true;
        job.release();
        return;
    }
    g_reply = std::make_unique<UpdatePort::Reply>();
    if (g_running)
        g_reply->error = OSC_TR("OsdUpdate", "The last download still ends. Try again in a moment.");
    else
        g_reply->network = osc::onlineText(osc::Online::NoMemory);
}

} // namespace

UpdatePort updatePort()
{
    UpdatePort port;
    port.get = [](const std::string &url) {
        auto job = std::make_unique<Job>();
        job->url = url;
        start(std::move(job));
    };
    port.install = [](const std::string &url, std::uint32_t size, const osc::Bytes &sha256, int version) {
        auto job = std::make_unique<Job>();
        job->url = url;
        job->size = size;
        job->sha256 = sha256;
        job->version = version;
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
    port.loaded = [] { return g_loaded.load(); };
    port.abandon = [] {
        const std::lock_guard<std::mutex> lock(g_lock);
        if (g_final || (g_reply && g_loaded))
            return false;
        ++g_wanted;
        g_reply.reset();
        return true;
    };
    port.isGenuine = osu::isGenuine;
    port.restart = [] { esp_restart(); };
    port.busy = [] {
        const std::lock_guard<std::mutex> lock(g_lock);
        return g_running;
    };
    port.room = osu::room();
    return port;
}

bool canUpdate()
{
    return osu::hasKey();
}

#if defined(OSD_SCRIPT)
unsigned updateStackLeft()
{
    return g_stackLeft;
}
#endif

const char *updateServer()
{
    return osu::server();
}

int updateNote()
{
    int tried = 0;
    Preferences store;
    if (store.begin(Space, true)) { // fails before the first update
        tried = store.getInt(TriedKey, 0);
        store.end();
    }
    return tried;
}

void confirmFirmware()
{
    osu::confirm();
    if (updateNote())
        remember(0);
}

} // namespace osd
#endif

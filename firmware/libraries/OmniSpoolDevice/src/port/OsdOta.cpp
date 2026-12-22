#if defined(ARDUINO_ARCH_ESP32)
#include "OsdOta.h"

#include "OsdHttp.h"

#include <Preferences.h>

#include <atomic>
#include <memory>
#include <mutex>
#include <utility>

#include "esp_ota_ops.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sodium.h"

// Ed25519 public key as hex, see docs/building.md; empty: no updates
#if !defined(OSD_UPDATE_KEY)
#define OSD_UPDATE_KEY ""
#endif
// Test builds ask another server
#if !defined(OSD_UPDATE_URL)
#define OSD_UPDATE_URL Update::Releases
#endif

namespace osd {

namespace {

constexpr std::uint32_t StackBytes = 12288; // TLS, as for Spoolman
constexpr std::size_t MaxFile = 1024;
constexpr int FileLimitS = 30, ImageLimitS = 900;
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

osc::Bytes key()
{
    osc::Bytes bytes;
    osc::fromHex(OSD_UPDATE_KEY, &bytes);
    return bytes.size() == crypto_sign_PUBLICKEYBYTES ? bytes : osc::Bytes();
}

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

// Other slot; gives up unless finished
class Slot
{
public:
    Slot()
    {
        crypto_hash_sha256_init(&m_hash); // uses the heap
        m_slot = esp_ota_get_next_update_partition(nullptr);
        m_begun = m_open = m_slot && esp_ota_begin(m_slot, OTA_WITH_SEQUENTIAL_WRITES, &m_handle) == ESP_OK;
    }
    ~Slot()
    {
        if (!m_hashed)
            hash();
        if (m_open)
            esp_ota_abort(m_handle);
        // The boot loader might fall back on it, unchecked
        if (m_begun && !m_kept)
            esp_partition_erase_range(m_slot, 0, m_slot->erase_size);
    }
    Slot(const Slot &) = delete;
    Slot &operator=(const Slot &) = delete;
    bool isOpen() const { return m_open; }
    bool write(const char *data, std::size_t size)
    {
        crypto_hash_sha256_update(&m_hash, reinterpret_cast<const unsigned char *>(data), size);
        return esp_ota_write(m_handle, data, size) == ESP_OK;
    }
    bool fits(const osc::Bytes &sha256)
    {
        return hash() == sha256;
    }
    bool finish(int version)
    {
        m_open = false; // freed in any case
        if (esp_ota_end(m_handle) != ESP_OK)
            return false;
        remember(version);
        m_kept = esp_ota_set_boot_partition_skip_validate(m_slot) == ESP_OK; // checked just now
        if (!m_kept)
            remember(0);
        return m_kept;
    }

private:
    osc::Bytes hash()
    {
        osc::Bytes bytes(crypto_hash_sha256_BYTES, '\0');
        crypto_hash_sha256_final(&m_hash, reinterpret_cast<unsigned char *>(bytes.data()));
        m_hashed = true;
        return bytes;
    }

    const esp_partition_t *m_slot = nullptr;
    esp_ota_handle_t m_handle = 0;
    crypto_hash_sha256_state m_hash;
    bool m_begun = false, m_open = false, m_hashed = false, m_kept = false;
};

// false: given up; else it cannot be given up any more
bool keep(unsigned id)
{
    const std::lock_guard<std::mutex> lock(g_lock);
    return g_final = g_wanted == id;
}

UpdatePort::Reply loadFile(const Job &job, Fetch *fetch)
{
    UpdatePort::Reply reply;
    fetch->limitS = FileLimitS;
    fetch->take = [&reply](const char *data, std::size_t size) {
        if (reply.body.size() + size > MaxFile)
            return false;
        reply.body.append(data, size);
        return true;
    };
    reply.network = osd::fetch(*fetch, &reply.status);
    return reply;
}

UpdatePort::Reply loadImage(const Job &job, Fetch *fetch)
{
    UpdatePort::Reply reply;
    Slot slot;
    if (!slot.isOpen()) {
        reply.error = OSC_TR("OsdUpdate", "The flash memory does not accept the update.");
        return reply;
    }
    bool written = true, small = true;
    fetch->limitS = ImageLimitS;
    fetch->take = [&](const char *data, std::size_t size) {
        small = g_loaded + size <= job.size;
        written = small && slot.write(data, size);
        g_loaded += written ? size : 0;
        return written;
    };
    reply.network = osd::fetch(*fetch, &reply.status);
    if (small && !written)
        reply.error = OSC_TR("OsdUpdate", "Writing the update failed. The firmware did not change.");
    if (!reply.error.isEmpty() || !reply.network.isEmpty() || reply.status != 200)
        return reply;
    if (!small || g_loaded != job.size || !slot.fits(job.sha256))
        reply.error = OSC_TR("OsdUpdate", "The download is damaged. The firmware did not change.");
    else if (keep(job.id) && !slot.finish(job.version))
        reply.error = OSC_TR("OsdUpdate", "The update is not usable. The firmware did not change.");
    return reply;
}

void run(void *data)
{
    {
        const std::unique_ptr<Job> job(static_cast<Job *>(data));
        Fetch fetch;
        fetch.url = job->url;
        fetch.mayFollow = [](const std::string &url) { return Update::mayFollow(OSD_UPDATE_URL, url); };
        fetch.stop = [id = job->id] { return g_wanted != id; };
        UpdatePort::Reply reply = job->size ? loadImage(*job, &fetch) : loadFile(*job, &fetch);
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
    if (!g_running && xTaskCreatePinnedToCore(run, "ota", StackBytes, job.get(), 1, nullptr, 0) == pdPASS) {
        g_running = true;
        job.release();
        return;
    }
    g_reply = std::make_unique<UpdatePort::Reply>();
    if (g_running)
        g_reply->error = OSC_TR("OsdUpdate", "The last download still ends. Try again in a moment.");
    else
        g_reply->network = OSC_TR("OsdHttp", "out of memory");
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
    port.isGenuine = [](const osc::Bytes &signature, const osc::Bytes &text) {
        const osc::Bytes known = key();
        return !known.empty() && signature.size() == crypto_sign_BYTES
            && crypto_sign_verify_detached(reinterpret_cast<const unsigned char *>(signature.data()),
                                           reinterpret_cast<const unsigned char *>(text.data()), text.size(),
                                           reinterpret_cast<const unsigned char *>(known.data())) == 0;
    };
    port.restart = [] { esp_restart(); };
    port.busy = [] {
        const std::lock_guard<std::mutex> lock(g_lock);
        return g_running;
    };
    const esp_partition_t *slot = esp_ota_get_next_update_partition(nullptr);
    port.room = slot ? slot->size : 0;
    return port;
}

bool canUpdate()
{
    return !key().empty();
}

#if defined(OSD_SCRIPT)
unsigned updateStackLeft()
{
    return g_stackLeft;
}
#endif

const char *updateServer()
{
    return OSD_UPDATE_URL;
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
    esp_ota_mark_app_valid_cancel_rollback(); // no effect without an update
    if (updateNote())
        remember(0);
}

} // namespace osd

// The core would keep every version that starts
extern "C" bool verifyRollbackLater()
{
    return true;
}
#endif

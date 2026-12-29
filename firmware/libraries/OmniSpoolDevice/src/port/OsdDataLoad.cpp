#if defined(ARDUINO_ARCH_ESP32)
#include "OsdDataLoad.h"

#include "OsdHttp.h"
#include "OsdJson.h"
#include "OsdMemory.h"
#include "OsdUnpack.h"
#include "../session/OsdUpdate.h"

#include <atomic>
#include <memory>
#include <mutex>
#include <strings.h>
#include <utility>

#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace osd {

namespace {

using Next = osc::database::Loader::Next;

constexpr std::uint32_t StackBytes = 12288; // TLS

struct Job
{
    Storage storage;
    DataClaim *claim;
    DataJob what;
    unsigned id = 0;
};

std::mutex g_lock; // for the next two
std::unique_ptr<DataReply> g_reply;
DataProgress g_progress;
std::atomic<unsigned> g_wanted{0}; // id of the last job
#if defined(OSD_SCRIPT)
std::atomic<unsigned> g_stackLeft{0};
#endif

// One connection: 170 files, a second each
class Fetcher
{
public:
    explicit Fetcher(std::function<bool()> stop) : m_stop(std::move(stop))
    {
        esp_http_client_config_t config = {};
        config.url = osc::tigerdb::SourceUrl;
        config.user_agent = "OmniSpool";
        config.timeout_ms = LimitS * 1000;
        config.disable_auto_redirect = true;
        config.event_handler = onEvent;
        config.user_data = &m_gzip;
        config.crt_bundle_attach = esp_crt_bundle_attach;
        config.buffer_size = 2048;
        config.buffer_size_tx = 1024;
        config.addr_type = HTTP_ADDR_TYPE_INET;
        m_client = esp_http_client_init(&config);
    }
    ~Fetcher() { esp_http_client_cleanup(m_client); }
    Fetcher(const Fetcher &) = delete;
    Fetcher &operator=(const Fetcher &) = delete;

    // got: bytes of the file, still packed
    osc::Text get(const Next &file, const Pieces &take, const std::function<void(std::size_t)> &got, int *status)
    {
        using Packed = Next::Packed;
        // A twentieth of the bytes for plain texts
        const char *const encoding = file.packed == Packed::None ? "gzip" : "identity";
        if (!m_client || esp_http_client_set_url(m_client, file.url.c_str()) != ESP_OK
            || esp_http_client_set_header(m_client, "Accept-Encoding", encoding) != ESP_OK)
            return osc::onlineText(osc::Online::NoMemory);
        osc::Text error;
        // The server may have ended the connection meanwhile
        for (bool old = std::exchange(m_open, false);; old = false) {
            error = ask();
            if (error.isEmpty() || !old || m_stop())
                break;
            esp_http_client_close(m_client);
        }
        *status = error.isEmpty() ? esp_http_client_get_status_code(m_client) : 0;
        if (*status == 200) {
            const Pieces plain = file.packed == Packed::Zlib ? inflate(take) : file.packed == Packed::Gzip ? gunzip(take) : take;
            error = read([&](const char *data, std::size_t size) {
                got(size);
                return plain(data, size);
            });
        }
        m_open = *status == 200 && esp_http_client_is_complete_data_received(m_client);
        if (!m_open) {
            esp_http_client_clear_response_buffer(m_client); // else it precedes the next answer
            esp_http_client_close(m_client);
        }
        return error;
    }

private:
    static constexpr int LimitS = 10; // without any answer, as in the app
    static constexpr int SliceMs = 500; // how fast stop works

    static esp_err_t onEvent(esp_http_client_event_t *event)
    {
        if (event->event_id == HTTP_EVENT_ON_HEADER && strcasecmp(event->header_key, "Content-Encoding") == 0)
            *static_cast<bool *>(event->user_data) = strcasecmp(event->header_value, "gzip") == 0;
        return ESP_OK;
    }

    // Again while nothing comes; negative: failed
    template <typename Read>
    std::int64_t patiently(Read read) const
    {
        const std::int64_t end = esp_timer_get_time() + LimitS * 1000000LL;
        std::int64_t got = 0;
        do {
            got = read();
        } while (got == -ESP_ERR_HTTP_EAGAIN && !m_stop() && esp_timer_get_time() < end);
        return got;
    }

    static osc::Text reasonOf(std::int64_t got)
    {
        return got == -ESP_ERR_HTTP_EAGAIN ? osc::onlineText(osc::Online::TimedOut).arg(LimitS)
                                           : osc::onlineText(osc::Online::Lost);
    }

    // Until the head of the answer
    osc::Text ask()
    {
        m_gzip = false;
        esp_http_client_set_timeout_ms(m_client, LimitS * 1000);
        if (esp_http_client_open(m_client, 0) != ESP_OK) {
            int tls = 0;
            esp_http_client_get_and_clear_last_tls_error(m_client, &tls, nullptr);
            return tls ? osc::onlineText(osc::Online::NotEncrypted).arg(tls) : osc::onlineText(osc::Online::NotReachable);
        }
        esp_http_client_set_timeout_ms(m_client, SliceMs);
        const std::int64_t got = patiently([this] { return esp_http_client_fetch_headers(m_client); });
        return got < 0 ? reasonOf(got) : osc::Text();
    }

    osc::Text read(const Pieces &plain) const
    {
        const Pieces take = m_gzip ? gunzip(plain) : plain;
        const auto piece = std::make_unique<char[]>(PieceBytes);
        while (!m_stop()) {
            vTaskDelay(1); // the idle task is watched
            if (heap_caps_get_free_size(MALLOC_CAP_SPIRAM) < LeastFree) // new would restart the board
                return osc::onlineText(osc::Online::NoMemory);
            const std::int64_t got = patiently([&] { return esp_http_client_read(m_client, piece.get(), PieceBytes); });
            if (got < 0)
                return reasonOf(got);
            if (got == 0)
                return esp_http_client_is_complete_data_received(m_client) ? osc::Text() : osc::onlineText(osc::Online::Lost);
            if (!take(piece.get(), static_cast<std::size_t>(got)))
                break;
        }
        return {};
    }

    static constexpr int PieceBytes = 2048;
    static constexpr std::size_t LeastFree = 1024 * 1024; // sorting and writing take 0.6 MB

    std::function<bool()> m_stop;
    esp_http_client_handle_t m_client = nullptr;
    bool m_open = false; // from the file before
    bool m_gzip = false; // this answer
};

DataReply load(const Job &job)
{
    const NoPowerSave fast;
    const ListMemory memory; // thousands of small blocks
    DataSource source;
    source.parse = json::parseObject;
    source.stop = [&job] { return g_wanted != job.id; };
    source.rest = [] { vTaskDelay(1); }; // the idle task is watched
    source.loaded = [](const DataProgress &progress) {
        const std::lock_guard<std::mutex> lock(g_lock);
        g_progress = progress;
    };
    Fetcher fetcher(source.stop);
    source.get = [&fetcher](const Next &file, const DataSource::Take &take,
                            const std::function<void(std::size_t)> &got, int *status) {
        return fetcher.get(file, take, got, status);
    };
    return loadData(job.storage, job.what, source);
}

void run(void *data)
{
    {
        const std::unique_ptr<Job> job(static_cast<Job *>(data));
        DataReply reply = load(*job);
#if defined(OSD_SCRIPT)
        g_stackLeft = uxTaskGetStackHighWaterMark(nullptr);
#endif
        const std::lock_guard<std::mutex> lock(g_lock);
        job->claim->free();
        if (g_wanted == job->id)
            g_reply = std::make_unique<DataReply>(std::move(reply));
    }
    vTaskDelete(nullptr);
}

} // namespace

DataPort dataPort(const Storage &storage, DataClaim *claim)
{
    DataPort port;
    port.start = [storage, claim](DataJob what) {
        const ListMemory memory;
        auto job = std::make_unique<Job>(Job{storage, claim, std::move(what), 0});
        const std::lock_guard<std::mutex> lock(g_lock);
        g_reply.reset();
        g_progress = {job->what.kinds.front(), 0, 0};
        job->id = ++g_wanted;
        const bool claimed = claim->take();
        if (claimed && xTaskCreatePinnedToCore(run, "data", StackBytes, job.get(), 1, nullptr, 0) == pdPASS) {
            job.release();
            return;
        }
        if (claimed)
            claim->free();
        g_reply = std::make_unique<DataReply>();
        g_reply->failed.push_back({{}, claimed ? osc::onlineText(osc::Online::NoMemory) : downloadStillEnds()});
    };
    port.next = [](DataReply *reply) {
        const std::lock_guard<std::mutex> lock(g_lock);
        if (!g_reply)
            return false;
        *reply = std::move(*g_reply);
        g_reply.reset();
        return true;
    };
    port.progress = [] {
        const std::lock_guard<std::mutex> lock(g_lock);
        return g_progress;
    };
    port.abandon = [] {
        const std::lock_guard<std::mutex> lock(g_lock);
        ++g_wanted;
        g_reply.reset();
    };
    port.busy = [claim] { return claim->isTaken(); };
    port.fromPc = [] { return DataFromPc(); };
    return port;
}

#if defined(OSD_SCRIPT)
unsigned dataStackLeft()
{
    return g_stackLeft;
}
#endif

} // namespace osd
#endif

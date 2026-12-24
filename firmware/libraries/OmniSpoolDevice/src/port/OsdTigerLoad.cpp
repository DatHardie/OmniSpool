#if defined(ARDUINO_ARCH_ESP32)
#include "OsdTigerLoad.h"

#include "OsdHttp.h"
#include "OsdJson.h"
#include "OsdMemory.h"

#include <algorithm>
#include <atomic>
#include <memory>
#include <mutex>
#include <strings.h>
#include <utility>

#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "miniz.h"

namespace osd {

namespace {

constexpr std::uint32_t StackBytes = 12288; // TLS

struct Job
{
    Storage storage;
    osc::tigerdb::Tables current;
    unsigned id = 0;
};

std::mutex g_lock; // for the next two
std::unique_ptr<TigerReply> g_reply;
bool g_running = false; // one task at a time
std::atomic<unsigned> g_wanted{0}; // id of the last job
std::atomic<std::size_t> g_loaded{0}, g_all{0};
#if defined(OSD_SCRIPT)
std::atomic<unsigned> g_stackLeft{0};
#endif

using Take = std::function<bool(const char *, std::size_t)>;

// gzip, a twentieth of the bytes; the decoder is in the ROM
class Unpacker
{
public:
    explicit Unpacker(const Take &take) : m_take(take) { tinfl_init(m_state.get()); }

    // false: enough or broken; the caller checks the content
    bool add(const std::uint8_t *data, std::size_t size)
    {
        if (!m_started) {
            m_head.append(reinterpret_cast<const char *>(data), size);
            const std::size_t head = headBytes();
            if (head == 0)
                return m_head.size() < MaxHead;
            m_started = head <= m_head.size();
            const osc::Bytes rest = m_head.substr(std::min(head, m_head.size()));
            return m_started && inflate(reinterpret_cast<const std::uint8_t *>(rest.data()), rest.size());
        }
        return inflate(data, size);
    }

private:
    static constexpr std::size_t MaxHead = 4096, Window = TINFL_LZ_DICT_SIZE;

    // RFC 1952; 0: not all of it there yet, npos: no gzip
    std::size_t headBytes() const
    {
        enum { HasSum = 2, HasExtra = 4, HasName = 8, HasComment = 16 };
        if (m_head.size() < 12)
            return 0;
        if (m_head.compare(0, 3, "\x1F\x8B\x08") != 0)
            return std::string::npos;
        const int flags = m_head[3];
        std::size_t at = 10;
        if (flags & HasExtra)
            at += 2 + static_cast<std::uint8_t>(m_head[10]) + 256 * static_cast<std::uint8_t>(m_head[11]);
        for (const int text : {HasName, HasComment}) {
            if (!(flags & text))
                continue;
            const std::size_t end = m_head.find('\0', at);
            if (end == std::string::npos)
                return 0;
            at = end + 1;
        }
        at += flags & HasSum ? 2 : 0;
        return at <= m_head.size() ? at : 0;
    }

    bool inflate(const std::uint8_t *data, std::size_t size)
    {
        while (!m_done) {
            std::size_t in = size, out = Window - m_at;
            const tinfl_status status = tinfl_decompress(m_state.get(), data, &in, m_window.get(), m_window.get() + m_at,
                                                         &out, TINFL_FLAG_HAS_MORE_INPUT);
            data += in;
            size -= in;
            if (out && !m_take(reinterpret_cast<const char *>(m_window.get()) + m_at, out))
                return false;
            m_at = (m_at + out) % Window;
            m_done = status == TINFL_STATUS_DONE; // the sum behind it is not needed
            if (status < TINFL_STATUS_DONE)
                return false;
            if (status == TINFL_STATUS_NEEDS_MORE_INPUT)
                break;
        }
        return true;
    }

    const Take &m_take;
    std::unique_ptr<tinfl_decompressor> m_state = std::make_unique<tinfl_decompressor>();
    std::unique_ptr<std::uint8_t[]> m_window = std::make_unique<std::uint8_t[]>(Window);
    std::size_t m_at = 0;
    osc::Bytes m_head;
    bool m_started = false, m_done = false;
};

// All files over one connection: 170 of them, a second each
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
        config.user_data = &m_packed;
        config.crt_bundle_attach = esp_crt_bundle_attach;
        config.buffer_size = 2048;
        config.buffer_size_tx = 1024;
        config.addr_type = HTTP_ADDR_TYPE_INET;
        m_client = esp_http_client_init(&config);
        if (m_client)
            esp_http_client_set_header(m_client, "Accept-Encoding", "gzip");
    }
    ~Fetcher() { esp_http_client_cleanup(m_client); }
    Fetcher(const Fetcher &) = delete;
    Fetcher &operator=(const Fetcher &) = delete;

    osc::Text get(const std::string &url, const Take &take, int *status)
    {
        if (!m_client || esp_http_client_set_url(m_client, url.c_str()) != ESP_OK)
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
        if (*status == 200)
            error = read(take);
        m_open = *status == 200 && esp_http_client_is_complete_data_received(m_client);
        if (!m_open)
            esp_http_client_close(m_client);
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
        m_packed = false;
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

    osc::Text read(const Take &take) const
    {
        Unpacker unpacker(take);
        const auto piece = std::make_unique<char[]>(PieceBytes);
        while (!m_stop()) {
            vTaskDelay(1); // the idle task is watched
            const std::int64_t got = patiently([&] { return esp_http_client_read(m_client, piece.get(), PieceBytes); });
            if (got < 0)
                return reasonOf(got);
            if (got == 0)
                return esp_http_client_is_complete_data_received(m_client) ? osc::Text() : osc::onlineText(osc::Online::Lost);
            const auto size = static_cast<std::size_t>(got);
            if (!(m_packed ? unpacker.add(reinterpret_cast<const std::uint8_t *>(piece.get()), size) : take(piece.get(), size)))
                break;
        }
        return {};
    }

    static constexpr int PieceBytes = 2048;

    std::function<bool()> m_stop;
    esp_http_client_handle_t m_client = nullptr;
    bool m_open = false;   // from the file before
    bool m_packed = false; // this answer
};

TigerReply load(const Job &job)
{
    const NoPowerSave fast;
    const ListMemory memory; // thousands of small blocks
    TigerSource source;
    source.parse = json::parseObject;
    source.stop = [&job] { return g_wanted != job.id; };
    source.loaded = [](std::size_t done, std::size_t all) {
        g_all = all;
        g_loaded = done;
    };
    Fetcher fetcher(source.stop);
    source.get = [&fetcher](const std::string &url, const Take &take, int *status) { return fetcher.get(url, take, status); };
    return loadTiger(job.storage, job.current, source);
}

void run(void *data)
{
    {
        const std::unique_ptr<Job> job(static_cast<Job *>(data));
        TigerReply reply = load(*job);
#if defined(OSD_SCRIPT)
        g_stackLeft = uxTaskGetStackHighWaterMark(nullptr);
#endif
        const std::lock_guard<std::mutex> lock(g_lock);
        g_running = false;
        if (g_wanted == job->id)
            g_reply = std::make_unique<TigerReply>(std::move(reply));
    }
    vTaskDelete(nullptr);
}

} // namespace

TigerPort tigerPort(const Storage &storage)
{
    TigerPort port;
    port.start = [storage](const osc::tigerdb::Tables &current) {
        const ListMemory memory;
        auto job = std::make_unique<Job>(Job{storage, current, 0});
        const std::lock_guard<std::mutex> lock(g_lock);
        g_reply.reset();
        g_loaded = g_all = 0;
        job->id = ++g_wanted;
        if (!g_running && xTaskCreatePinnedToCore(run, "tiger", StackBytes, job.get(), 1, nullptr, 0) == pdPASS) {
            g_running = true;
            job.release();
            return;
        }
        g_reply = std::make_unique<TigerReply>();
        g_reply->error = osc::onlineText(osc::Online::NoMemory);
    };
    port.next = [](TigerReply *reply) {
        const std::lock_guard<std::mutex> lock(g_lock);
        if (!g_reply)
            return false;
        *reply = std::move(*g_reply);
        g_reply.reset();
        return true;
    };
    port.loaded = [](std::size_t *all) {
        *all = g_all;
        return g_loaded.load();
    };
    port.abandon = [] {
        const std::lock_guard<std::mutex> lock(g_lock);
        ++g_wanted;
        g_reply.reset();
    };
    port.busy = [] {
        const std::lock_guard<std::mutex> lock(g_lock);
        return g_running;
    };
    return port;
}

#if defined(OSD_SCRIPT)
unsigned tigerStackLeft()
{
    return g_stackLeft;
}
#endif

} // namespace osd
#endif

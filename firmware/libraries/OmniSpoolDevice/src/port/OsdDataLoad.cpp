#if defined(ARDUINO_ARCH_ESP32)
#include "OsdDataLoad.h"

#include "OsdHttp.h"
#include "OsdKdf.h"
#include "OsdMemory.h"
#include "OsdUnpack.h"
#include "../session/OsdUpdate.h"

#include <algorithm>
#include <atomic>
#include <deque>
#include <memory>
#include <mutex>
#include <utility>

#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/task.h"

namespace osd {

namespace {

using Next = osc::database::Loader::Next;
using Got = std::function<void(std::size_t)>;

constexpr std::uint32_t StackBytes = 12288; // TLS or the card
constexpr std::size_t LeastFree = 1024 * 1024; // of PSRAM, else no more data
constexpr std::size_t LeastForOthers = 2560 * 1024; // the first file needs room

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

// One connection, kept for the next file
class Fetcher
{
public:
    explicit Fetcher(std::function<bool()> stop) : m_stop(std::move(stop)) {}
    ~Fetcher()
    {
        if (m_client)
            esp_http_client_cleanup(m_client);
    }
    Fetcher(const Fetcher &) = delete;
    Fetcher &operator=(const Fetcher &) = delete;

    static std::string hostOf(const Next &file) { return file.url.substr(0, file.url.find('/', 8)); } // behind https://
    const std::string &host() const { return m_host; } // empty: not connected

    // take: false ends it
    osc::Text get(const Next &file, const DataSource::Take &take, int *status)
    {
        *status = 0;
        const std::string host = hostOf(file);
        if (!m_host.empty() && host != m_host)
            close();
        if (!prepare(file))
            return osc::onlineText(osc::Online::NoMemory);
        osc::Text error;
        // The server may have ended the connection meanwhile
        for (bool old = !std::exchange(m_host, {}).empty();; old = false) {
            error = ask(file.body, old);
            if (error.isEmpty() || !old || m_stop())
                break;
            esp_http_client_close(m_client);
        }
        if (error.isEmpty())
            *status = esp_http_client_get_status_code(m_client);
        if (*status == 200)
            error = read(take);
        if (*status == 200 && esp_http_client_is_complete_data_received(m_client))
            m_host = host;
        else
            close();
        return error;
    }

private:
    static constexpr int LimitS = 10; // without any answer, as in the app
    static constexpr int GitLimitS = 20; // it collects the files first
    static constexpr int SliceMs = 500; // how fast stop works
    static constexpr int PieceBytes = 4096, BodyBytes = 16384;

    void close()
    {
        esp_http_client_clear_response_buffer(m_client); // else it precedes the next answer
        esp_http_client_close(m_client);
        m_host.clear();
    }

    // false: no memory
    bool prepare(const Next &file)
    {
        if (!m_client) {
            esp_http_client_config_t config = {};
            config.url = file.url.c_str();
            config.user_agent = "OmniSpool";
            config.disable_auto_redirect = true;
            config.crt_bundle_attach = esp_crt_bundle_attach;
            config.buffer_size = PieceBytes;
            config.buffer_size_tx = 2048;
            config.addr_type = HTTP_ADDR_TYPE_INET;
            m_client = esp_http_client_init(&config);
        }
        const bool post = !file.body.empty();
        const auto set = [this](const char *key, const char *value) {
            return esp_http_client_set_header(m_client, key, value) == ESP_OK;
        };
        bool good = m_client && esp_http_client_set_url(m_client, file.url.c_str()) == ESP_OK
            && esp_http_client_set_method(m_client, post ? HTTP_METHOD_POST : HTTP_METHOD_GET) == ESP_OK
            && set("Accept-Encoding", file.asSent ? "gzip" : "identity");
        for (const auto &[key, value] : osc::database::GitHeaders) {
            if (good && post)
                good = set(key, value);
            else if (good)
                esp_http_client_delete_header(m_client, key);
        }
        m_limitS = post ? GitLimitS : LimitS;
        return good;
    }

    // Again while nothing comes; negative: failed
    template <typename Read>
    std::int64_t patiently(Read read) const
    {
        const std::int64_t end = esp_timer_get_time() + m_limitS * 1000000LL;
        std::int64_t got = 0;
        do {
            got = read();
        } while (got == -ESP_ERR_HTTP_EAGAIN && !m_stop() && esp_timer_get_time() < end);
        return got;
    }

    osc::Text reasonOf(std::int64_t got) const
    {
        return got == -ESP_ERR_HTTP_EAGAIN ? osc::onlineText(osc::Online::TimedOut).arg(m_limitS)
                                           : osc::onlineText(osc::Online::Lost);
    }

    // Until the answer's head; old: already open
    osc::Text ask(const std::string &body, bool old)
    {
        std::unique_lock<std::mutex> alone(handshake(), std::defer_lock);
        if (!old)
            alone.lock();
        if (m_stop())
            return osc::onlineText(osc::Online::Lost);
        esp_http_client_set_timeout_ms(m_client, LimitS * 1000);
        if (esp_http_client_open(m_client, static_cast<int>(body.size())) != ESP_OK) {
            int tls = 0;
            esp_http_client_get_and_clear_last_tls_error(m_client, &tls, nullptr);
            return tls ? osc::onlineText(osc::Online::NotEncrypted).arg(tls) : osc::onlineText(osc::Online::NotReachable);
        }
        if (alone)
            alone.unlock();
        for (std::size_t sent = 0; sent < body.size();) {
            const int n = esp_http_client_write(m_client, body.data() + sent,
                                                static_cast<int>(std::min<std::size_t>(BodyBytes, body.size() - sent)));
            if (n <= 0)
                return osc::onlineText(osc::Online::Lost);
            sent += static_cast<std::size_t>(n);
        }
        esp_http_client_set_timeout_ms(m_client, SliceMs);
        const std::int64_t got = patiently([this] { return esp_http_client_fetch_headers(m_client); });
        return got < 0 ? reasonOf(got) : osc::Text();
    }

    osc::Text read(const DataSource::Take &take)
    {
        const auto piece = std::make_unique<char[]>(PieceBytes);
        while (!m_stop()) {
            vTaskDelay(1); // the idle task is watched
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

    std::function<bool()> m_stop;
    esp_http_client_handle_t m_client = nullptr;
    std::string m_host; // of the open connection
    int m_limitS = LimitS;
};

// Loads on core 0, get() elsewhere
class Downloads
{
public:
    explicit Downloads(std::function<bool()> stop) : m_stop(std::move(stop)) {}
    ~Downloads()
    {
        m_ends = true;
        while (m_tasks > 0)
            vTaskDelay(1);
    }
    Downloads(const Downloads &) = delete;
    Downloads &operator=(const Downloads &) = delete;

    // Come later, in this order
    void add(const std::vector<Next> &files)
    {
        const std::lock_guard<std::mutex> lock(m_lock);
        for (const Next &file : files) {
            if (find(file) == m_files.end())
                m_files.push_back(std::make_shared<File>(file));
        }
        share();
    }

    // told: bytes of the file, still packed
    osc::Text get(const Next &next, const DataSource::Take &take, const Got &told, int *status)
    {
        *status = 0;
        const std::shared_ptr<File> file = first(next);
        if (!file)
            return osc::onlineText(osc::Online::NoMemory);
        if (next.packed != Next::Packed::None) {
            if (!m_unpacker)
                m_unpacker = newUnpacker();
            m_unpacker->start(next.packed == Next::Packed::Zlib ? osc::Unpacker::Format::Zlib : osc::Unpacker::Format::Gzip, take);
        }
        osc::Text error;
        while (!m_stop()) {
            osc::Bytes piece;
            {
                const std::lock_guard<std::mutex> lock(m_lock);
                if (!file->pieces.empty()) {
                    piece = std::move(file->pieces.front());
                    file->pieces.pop_front();
                    file->kept -= piece.size();
                } else if (file->isDone) {
                    *status = file->status;
                    error = file->error;
                    break;
                }
            }
            if (piece.empty()) {
                vTaskDelay(1);
                continue;
            }
            told(piece.size());
            if (!(next.packed == Next::Packed::None ? take(piece.data(), piece.size())
                                                    : m_unpacker->feed(piece.data(), piece.size()))) {
                *status = 200;
                break;
            }
        }
        const std::lock_guard<std::mutex> lock(m_lock);
        file->isDropped = true;
        m_files.erase(std::find(m_files.begin(), m_files.end(), file));
        share();
        return error;
    }

private:
    static constexpr std::size_t Connections = 4;
    static constexpr std::size_t MostKept = 2 * 1024 * 1024; // bytes; the first file always
    static constexpr std::size_t MostOfFirst = 512 * 1024;

    struct File
    {
        explicit File(const Next &n) : next(n) {}

        Next next;
        std::deque<osc::Bytes> pieces; // not used yet
        std::size_t kept = 0; // bytes of these
        osc::Text error;
        int status = 0;
        bool isTaken = false, isDone = false, isDropped = false;
    };
    struct Connection
    {
        Downloads *all = nullptr;
        std::string host; // empty: not connected
        std::shared_ptr<File> file; // null: idle
    };

    // Under m_lock
    std::deque<std::shared_ptr<File>>::iterator find(const Next &next)
    {
        return std::find_if(m_files.begin(), m_files.end(),
                            [&next](const auto &file) { return file->next.url == next.url && file->next.body == next.body; });
    }

    // Null: no memory for a connection
    std::shared_ptr<File> first(const Next &next)
    {
        const std::lock_guard<std::mutex> lock(m_lock);
        const auto it = find(next);
        for (auto before = m_files.begin(); before != it; ++before) // planned otherwise meanwhile
            (*before)->isDropped = true;
        m_files.erase(m_files.begin(), it);
        if (m_files.empty())
            m_files.push_back(std::make_shared<File>(next));
        share();
        return m_connections.empty() ? nullptr : m_files.front();
    }

    // Under m_lock: files for idle connections
    void share()
    {
        std::size_t kept = 0;
        for (const std::shared_ptr<File> &file : m_files) {
            if (kept > MostKept)
                break;
            kept += file->kept;
            if (file->isTaken)
                continue;
            Connection *const connection = idle(Fetcher::hostOf(file->next));
            if (!connection)
                break;
            file->isTaken = true;
            connection->file = file;
        }
    }

    // Best an open one, then a new one
    Connection *idle(const std::string &host)
    {
        Connection *best = nullptr;
        const auto rank = [&host](const Connection &c) { return c.host == host ? 2 : c.host.empty() ? 1 : 0; };
        for (const auto &connection : m_connections) {
            if (!connection->file && (!best || rank(*connection) > rank(*best)))
                best = connection.get();
        }
        if ((best && rank(*best) > 0) || m_connections.size() == Connections)
            return best;
        auto added = std::make_unique<Connection>();
        added->all = this;
        ++m_tasks;
        // PSRAM: nothing here writes the flash memory
        if (xTaskCreatePinnedToCoreWithCaps(run, "download", StackBytes, added.get(), 1, nullptr, 0, MALLOC_CAP_SPIRAM) != pdPASS) {
            --m_tasks;
            return best;
        }
        m_connections.push_back(std::move(added));
        return m_connections.back().get();
    }

    // Waits for room; false: ends the file
    bool keep(File *file, const char *data, std::size_t size)
    {
        for (; !m_ends && !m_stop(); vTaskDelay(2)) {
            const std::lock_guard<std::mutex> lock(m_lock);
            if (file->isDropped)
                return false;
            const bool isFirst = m_files.front().get() == file;
            const std::size_t free = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
            std::size_t kept = 0;
            for (const std::shared_ptr<File> &f : m_files)
                kept += f->kept;
            if (isFirst ? file->kept < MostOfFirst && free >= LeastFree : kept < MostKept && free >= LeastForOthers) {
                file->pieces.emplace_back(data, size);
                file->kept += size;
                return true;
            }
            if (!isFirst || free >= LeastFree || file->kept > 0)
                continue;
            if (kept == 0) { // new would restart the board
                file->error = osc::onlineText(osc::Online::NoMemory);
                return false;
            }
            for (auto other = m_files.begin() + 1; other != m_files.end(); ++other) { // come again
                (*other)->isDropped = true;
                (*other)->pieces.clear();
            }
            m_files.erase(m_files.begin() + 1, m_files.end());
        }
        return false;
    }

    void work(Connection *connection)
    {
        Fetcher fetcher([this] { return m_ends || m_stop(); });
        for (; !m_ends && !m_stop(); vTaskDelay(2)) {
            std::shared_ptr<File> file;
            {
                const std::lock_guard<std::mutex> lock(m_lock);
                file = connection->file;
            }
            if (!file)
                continue;
            int status = 0;
            const osc::Text error = fetcher.get(
                file->next, [&](const char *data, std::size_t size) { return keep(file.get(), data, size); }, &status);
            const std::lock_guard<std::mutex> lock(m_lock);
            if (!error.isEmpty() && !file->isDropped && m_files.front() != file) {
                *file = File(file->next); // the server did not wait: again
            } else {
                if (file->error.isEmpty())
                    file->error = error;
                file->status = status;
                file->isDone = true;
            }
            connection->host = fetcher.host();
            connection->file.reset();
            share();
        }
    }

    static void run(void *data)
    {
        {
            auto *const connection = static_cast<Connection *>(data);
            Downloads *const all = connection->all;
            {
                const ListMemory memory;
                all->work(connection);
            }
            --all->m_tasks;
        }
        vTaskDeleteWithCaps(nullptr);
    }

    const std::function<bool()> m_stop;
    std::unique_ptr<osc::Unpacker> m_unpacker;
    std::atomic<bool> m_ends{false};
    std::atomic<int> m_tasks{0};
    std::mutex m_lock; // for all below
    std::deque<std::shared_ptr<File>> m_files;
    std::vector<std::unique_ptr<Connection>> m_connections;
};

DataReply load(const Job &job)
{
    const NoPowerSave fast;
    const ListMemory memory; // thousands of small blocks
    DataSource source;
    source.stop = [&job] { return g_wanted != job.id; };
    source.rest = [] { vTaskDelay(1); };
    source.loaded = [](const DataProgress &progress) {
        const std::lock_guard<std::mutex> lock(g_lock);
        g_progress = progress;
    };
    source.unpacker = newUnpacker;
    source.random = [](std::size_t count) {
        osc::Bytes bytes(count, '\0');
        esp_fill_random(bytes.data(), count);
        return bytes;
    };
    Downloads downloads(source.stop); // connections stay open for all kinds
    source.soon = [&downloads](const std::vector<Next> &files) { downloads.add(files); };
    source.get = [&downloads](const Next &file, const DataSource::Take &take, const Got &got, int *status) {
        return downloads.get(file, take, got, status);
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
        g_progress = {job->what.front(), 0, 0};
        job->id = ++g_wanted;
        const bool claimed = claim->take();
        // Core 0 has network and screen
        if (claimed && xTaskCreatePinnedToCore(run, "data", StackBytes, job.get(), ReaderPriority - 1, nullptr, 1) == pdPASS) {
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

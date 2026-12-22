#if defined(ARDUINO_ARCH_ESP32)
#include "OsdHttp.h"

#include "../session/OsdJsonList.h"
#include "OsdJson.h"
#include "OsdMemory.h"

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <cstring>
#include <mutex>
#include <strings.h>
#include <utility>

#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/netdb.h"
#include "mbedtls/ssl.h"
#include "mbedtls/x509_crt.h"
#include "sodium.h"

namespace osd {

namespace {

using osc::spoolman::Response;

constexpr int LimitS = 10;  // without any answer, as in the app
constexpr int ObjectLimitS = 20, ListLimitS = 60; // all of a slow answer
constexpr int SliceMs = 500; // how fast abandon() works
constexpr std::uint32_t StackBytes = 12288;
constexpr std::size_t MaxBody = 65536, MaxElement = 65536, MaxElements = 5000;
constexpr std::size_t MaxKept = 1024 * 1024; // texts of a list

std::mutex g_lock; // for the next three
std::unique_ptr<Http::Call> g_call;
std::unique_ptr<Http::Reply> g_reply;
unsigned g_callId = 0;
std::atomic<unsigned> g_wanted{0}; // id of the last call
TaskHandle_t g_task = nullptr;

// Ends the client, then its login data
class Client
{
public:
    explicit Client(const esp_http_client_config_t &config) : m_client(esp_http_client_init(&config)) {}
    ~Client()
    {
        if (!m_client)
            return;
        char *login = nullptr;
        if (esp_http_client_get_header(m_client, "Authorization", &login) == ESP_OK && login)
            sodium_memzero(login, strlen(login));
        esp_http_client_cleanup(m_client);
    }
    Client(const Client &) = delete;
    Client &operator=(const Client &) = delete;
    operator esp_http_client_handle_t() const { return m_client; }

private:
    esp_http_client_handle_t m_client;
};

// Certificate of the user's own authority
class OwnCa
{
public:
    explicit OwnCa(const std::string &pem)
    {
        mbedtls_x509_crt_init(&m_chain);
        if (pem.empty())
            return;
        // The size includes the end mark
        m_good = mbedtls_x509_crt_parse(&m_chain, reinterpret_cast<const unsigned char *>(pem.c_str()), pem.size() + 1) == 0;
        s_trusted = m_good ? &m_chain : nullptr;
    }
    ~OwnCa()
    {
        s_trusted = nullptr;
        mbedtls_x509_crt_free(&m_chain);
    }
    OwnCa(const OwnCa &) = delete;
    OwnCa &operator=(const OwnCa &) = delete;
    bool isGood() const { return m_good; }

    // The known authorities stay valid
    static esp_err_t attach(void *config)
    {
        const esp_err_t attached = esp_crt_bundle_attach(config);
        if (attached == ESP_OK && s_trusted)
            mbedtls_ssl_conf_ca_chain(static_cast<mbedtls_ssl_config *>(config), s_trusted, nullptr);
        return attached;
    }

private:
    static inline mbedtls_x509_crt *s_trusted = nullptr; // one task only
    mbedtls_x509_crt m_chain;
    bool m_good = true;
};

esp_err_t onEvent(esp_http_client_event_t *event)
{
    if (event->event_id == HTTP_EVENT_ON_HEADER && strcasecmp(event->header_key, "Location") == 0)
        *static_cast<std::string *>(event->user_data) = event->header_value;
    return ESP_OK;
}

bool addLogin(esp_http_client_handle_t client, const Http::Call &call)
{
    if (call.user.empty())
        return true;
    std::string plain, header;
    const std::size_t size = call.user.size() + 1 + call.password.size();
    plain.reserve(size); // no copies while they grow
    plain.append(call.user).append(1, ':').append(call.password);
    header.reserve(6 + sodium_base64_ENCODED_LEN(size, sodium_base64_VARIANT_ORIGINAL));
    header = "Basic ";
    header.resize(header.capacity());
    sodium_bin2base64(&header[6], header.size() - 6, reinterpret_cast<const unsigned char *>(plain.data()), plain.size(),
                      sodium_base64_VARIANT_ORIGINAL);
    const bool set = esp_http_client_set_header(client, "Authorization", header.c_str()) == ESP_OK;
    osc::wipe(&plain);
    osc::wipe(&header);
    return set;
}

// Of a failed connect
osc::Text reasonOf(int error)
{
    switch (error) {
    case ECONNREFUSED:
    case ECONNRESET: // lwIP's answer to a closed port
        return OSC_TR("OsdHttp", "connection refused");
    case EHOSTUNREACH:
    case ENETUNREACH:
        return OSC_TR("OsdHttp", "computer not reachable");
    }
    return OSC_TR("OsdHttp", "no connection (code %1)").arg(error);
}

osc::Text tlsReasonOf(int code)
{
    switch (-code) {
    case MBEDTLS_ERR_X509_FATAL_ERROR: // by the list of authorities
        return OSC_TR("OsdHttp", "its certificate is not trusted. With an authority of your own, save its certificate "
                                 "as %1 on the microSD card").arg(Spoolman::CaPath);
    case MBEDTLS_ERR_X509_CERT_VERIFY_FAILED:
        return OSC_TR("OsdHttp", "its certificate is for another address or not accepted");
    }
    return OSC_TR("OsdHttp", "no encrypted connection (code %1)").arg(code);
}

Response unreachable(const osc::Text &detail)
{
    return {Response::Kind::Unreachable, 0, {}, {}, detail};
}

Response timedOut(int seconds = LimitS)
{
    return {Response::Kind::Timeout, 0, {}, {}, osc::Text("", "%1").arg(seconds)};
}

// Memory for the texts of an entry
template <typename Entry>
std::size_t kept(const Entry &entry, const std::string &name)
{
    std::size_t size = name.size() + entry.vendor.size() + entry.material.size() + entry.colorHex.size();
    for (const std::string &tag : entry.tags)
        size += sizeof tag + tag.size();
    return size;
}

// The body in pieces
class Body
{
public:
    explicit Body(ListKind kind)
        : m_kind(kind), m_list(MaxElement, [this](const std::string &json) { return add(json); })
    {
    }
    // false: enough
    bool take(const char *data, std::size_t size)
    {
        if (m_kind != ListKind::None)
            return m_list.feed(data, size);
        m_text.append(data, std::min(size, MaxBody - m_text.size()));
        return m_text.size() < MaxBody;
    }
    void moveTo(Http::Reply *reply)
    {
        reply->goodList = m_kind != ListKind::None && m_list.isComplete();
        reply->spools = std::move(m_spools);
        reply->filaments = std::move(m_filaments);
        reply->response.body = std::move(m_text);
    }

private:
    bool add(const std::string &json)
    {
        if (++m_count > MaxElements)
            return false;
        if (m_kind == ListKind::Spools) {
            m_spools.emplace_back();
            osc::spoolman::Spool &spool = m_spools.back();
            return json::parseSpool(json, &spool) && (m_kept += kept(spool, spool.filament)) <= MaxKept;
        }
        m_filaments.emplace_back();
        osc::spoolman::Filament &filament = m_filaments.back();
        return json::parseFilament(json, &filament) && (m_kept += kept(filament, filament.name)) <= MaxKept;
    }

    ListKind m_kind;
    JsonList m_list;
    std::size_t m_count = 0, m_kept = 0;
    std::vector<osc::spoolman::Spool> m_spools;
    std::vector<osc::spoolman::Filament> m_filaments;
    osc::Bytes m_text;
};

// Again while nothing comes; negative: failed
template <typename Go, typename Read>
std::int64_t patiently(Go go, std::int64_t last, Read read)
{
    const std::int64_t end = std::min(esp_timer_get_time() + LimitS * 1000000LL, last);
    std::int64_t got = 0;
    do {
        got = read();
    } while (got == -ESP_ERR_HTTP_EAGAIN && go() && esp_timer_get_time() < end);
    return got;
}

// Else a wrong name looks like no answer
bool resolves(const std::string &host)
{
    const addrinfo hints = {.ai_family = AF_INET, .ai_socktype = SOCK_STREAM};
    addrinfo *address = nullptr;
    if (getaddrinfo(host.c_str(), nullptr, &hints, &address) != 0)
        return false;
    freeaddrinfo(address);
    return true;
}

// true: no known authority for the certificate
bool perform(const Http::Call &call, unsigned id, Http::Reply *reply)
{
    Response &r = reply->response;
    const bool secure = call.server.secure;
    const int port = call.server.port > 0 ? call.server.port : secure ? 443 : 80;
    if (!resolves(call.server.host)) {
        r = unreachable(OSC_TR("OsdHttp", "host not found"));
        return false;
    }
    if (g_wanted != id)
        return false;

    const OwnCa ca(call.ca); // outlives the client
    if (!ca.isGood()) {
        r = unreachable(OSC_TR("OsdHttp", "the file %1 on the microSD card is not a certificate").arg(Spoolman::CaPath));
        return false;
    }
    std::string location;
    const std::string path = call.server.path + call.request.path;
    esp_http_client_config_t config = {};
    config.host = call.server.host.c_str();
    config.port = port;
    config.path = path.c_str();
    config.query = call.request.query.empty() ? nullptr : call.request.query.c_str();
    config.user_agent = "OmniSpool";
    config.method = call.request.verb == "POST"     ? HTTP_METHOD_POST
                    : call.request.verb == "DELETE" ? HTTP_METHOD_DELETE
                                                    : HTTP_METHOD_GET;
    config.timeout_ms = LimitS * 1000;
    config.disable_auto_redirect = true; // it could take the password along
    config.max_authorization_retries = -1;
    config.event_handler = onEvent;
    config.user_data = &location;
    config.transport_type = secure ? HTTP_TRANSPORT_OVER_SSL : HTTP_TRANSPORT_OVER_TCP;
    config.crt_bundle_attach = secure ? OwnCa::attach : nullptr;
    config.buffer_size = 2048;
    config.buffer_size_tx = 1024;
    config.addr_type = HTTP_ADDR_TYPE_INET;
    const Client client(config);
    const std::string &body = call.request.body;
    if (!client || !addLogin(client, call)
        || (!body.empty() && esp_http_client_set_header(client, "Content-Type", "application/json") != ESP_OK)) {
        r = unreachable(OSC_TR("OsdHttp", "out of memory"));
        return false;
    }
    const std::int64_t start = esp_timer_get_time();
    const esp_err_t opened = esp_http_client_open(client, static_cast<int>(body.size()));
    if (opened != ESP_OK) {
        const int error = esp_http_client_get_errno(client);
        const bool late = opened == ESP_ERR_HTTP_CONNECTING || error == ETIMEDOUT || error == EINPROGRESS
            || esp_timer_get_time() - start >= LimitS * 1000000LL;
        int tls = 0; // 0: failed before the encryption
        if (secure)
            esp_http_client_get_and_clear_last_tls_error(client, &tls, nullptr); // the core keeps no flags
        r = tls ? unreachable(tlsReasonOf(tls)) : late ? timedOut() : unreachable(reasonOf(error));
        return -tls == MBEDTLS_ERR_X509_FATAL_ERROR;
    }
    if (!body.empty()
        && esp_http_client_write(client, body.data(), static_cast<int>(body.size())) != static_cast<int>(body.size())) {
        r = unreachable(OSC_TR("OsdHttp", "connection lost"));
        return false;
    }
    esp_http_client_set_timeout_ms(client, SliceMs);
    const std::int64_t asked = esp_timer_get_time();
    const auto wanted = [id] { return g_wanted == id; };
    std::int64_t got = patiently(wanted, asked + LimitS * 1000000LL, [&client] { return esp_http_client_fetch_headers(client); });
    if (got < 0) {
        r = got == -ESP_ERR_HTTP_EAGAIN ? timedOut() : unreachable(OSC_TR("OsdHttp", "no answer"));
        return false;
    }
    r.status = esp_http_client_get_status_code(client);
    const ListKind kind = r.status == 200 ? listOf(call.request) : ListKind::None;
    std::unique_ptr<ListMemory> memory;
    if (kind != ListKind::None)
        memory = std::make_unique<ListMemory>();
    const int limit = kind != ListKind::None ? ListLimitS : ObjectLimitS;
    const std::int64_t last = asked + limit * 1000000LL;
    Body text(kind);
    static char piece[2048]; // one task only
    for (bool more = true; more && g_wanted == id;) {
        got = patiently(wanted, last, [&client] { return esp_http_client_read(client, piece, sizeof piece); });
        if (got > 0 && esp_timer_get_time() >= last) {
            r = timedOut(limit); // piece by piece, but too slow
            return false;
        }
        more = got > 0 && text.take(piece, static_cast<std::size_t>(got));
        if (more)
            vTaskDelay(1); // the idle task is watched
    }
    if (got < 0 || (got == 0 && !esp_http_client_is_complete_data_received(client))) {
        r = got == -ESP_ERR_HTTP_EAGAIN ? timedOut() : unreachable(OSC_TR("OsdHttp", "connection lost"));
        return false;
    }
    r.kind = Response::Kind::Answer;
    r.location = std::move(location);
    text.moveTo(reply);
    return false;
}

// Off while a request runs, else each packet waits
class NoPowerSave
{
public:
    NoPowerSave() { count(1); }
    ~NoPowerSave() { count(-1); }
    NoPowerSave(const NoPowerSave &) = delete;
    NoPowerSave &operator=(const NoPowerSave &) = delete;

private:
    static void count(int more)
    {
        static std::mutex lock;
        static int users = 0;
        const std::lock_guard<std::mutex> hold(lock);
        users += more;
        esp_wifi_set_ps(users ? WIFI_PS_NONE : WIFI_PS_MIN_MODEM); // the default
    }
};

void run(void *)
{
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        std::unique_ptr<Http::Call> call;
        unsigned id = 0;
        {
            const std::lock_guard<std::mutex> lock(g_lock);
            call = std::move(g_call);
            id = g_callId;
        }
        if (!call)
            continue;
        auto reply = std::make_unique<Http::Reply>();
        {
            const NoPowerSave fast;
            if (perform(*call, id, reply.get()) && !call->ca.empty() && g_wanted == id) {
                call->ca.clear(); // cross-signed ones need the bundle alone
                *reply = {};
                perform(*call, id, reply.get());
            }
        }
        call.reset(); // wipes the password
        const std::lock_guard<std::mutex> lock(g_lock);
        if (g_wanted == id)
            g_reply = std::move(reply);
    }
}

void abandon()
{
    const std::lock_guard<std::mutex> lock(g_lock);
    ++g_wanted;
    g_call.reset();
    g_reply.reset();
}

void send(std::unique_ptr<Http::Call> call)
{
    // Core 0; the reader runs on core 1
    if (!g_task && xTaskCreatePinnedToCore(run, "http", StackBytes, nullptr, 1, &g_task, 0) != pdPASS)
        g_task = nullptr;
    const std::lock_guard<std::mutex> lock(g_lock);
    g_callId = ++g_wanted;
    g_reply.reset();
    if (!g_task) {
        g_reply = std::make_unique<Http::Reply>();
        g_reply->response = unreachable(OSC_TR("OsdHttp", "out of memory"));
        return;
    }
    g_call = std::move(call);
    xTaskNotifyGive(g_task);
}

bool next(Http::Reply *reply)
{
    const std::lock_guard<std::mutex> lock(g_lock);
    if (!g_reply)
        return false;
    *reply = std::move(*g_reply);
    g_reply.reset();
    return true;
}

osc::Text seconds(int limit)
{
    return OSC_TR("OsdHttp", "no answer within %1 seconds").arg(limit);
}

// location: where to go on, else empty
osc::Text fetchOnce(const Fetch &fetch, const std::string &url, std::int64_t last, int *status, std::string *location)
{
    const std::size_t from = url.find("://") + 3;
    if (!resolves(url.substr(from, url.find_first_of(":/?", from) - from)))
        return OSC_TR("OsdHttp", "host not found");
    esp_http_client_config_t config = {};
    config.url = url.c_str();
    config.user_agent = "OmniSpool";
    config.timeout_ms = LimitS * 1000;
    config.disable_auto_redirect = true; // checked first
    config.event_handler = onEvent;
    config.user_data = location;
    config.crt_bundle_attach = esp_crt_bundle_attach;
    config.buffer_size = 4096; // long addresses in the header
    config.buffer_size_tx = 2560;
    config.addr_type = HTTP_ADDR_TYPE_INET;
    const Client client(config);
    if (!client)
        return OSC_TR("OsdHttp", "out of memory");
    const esp_err_t opened = esp_http_client_open(client, 0);
    if (opened != ESP_OK) {
        int tls = 0;
        esp_http_client_get_and_clear_last_tls_error(client, &tls, nullptr);
        return tls ? OSC_TR("OsdHttp", "no encrypted connection (code %1)").arg(tls)
                   : reasonOf(esp_http_client_get_errno(client));
    }
    esp_http_client_set_timeout_ms(client, SliceMs);
    const auto wanted = [&fetch] { return !fetch.stop(); };
    std::int64_t got = patiently(wanted, last, [&client] { return esp_http_client_fetch_headers(client); });
    if (got < 0)
        return got == -ESP_ERR_HTTP_EAGAIN ? seconds(LimitS) : OSC_TR("OsdHttp", "no answer");
    *status = esp_http_client_get_status_code(client);
    if (*status != 200)
        return {};
    location->clear();
    auto piece = std::make_unique<char[]>(4096);
    for (bool more = true; more && wanted();) {
        got = patiently(wanted, last, [&] { return esp_http_client_read(client, piece.get(), 4096); });
        if (got > 0 && esp_timer_get_time() >= last)
            return seconds(fetch.limitS);
        if (got > 0 && !fetch.take(piece.get(), static_cast<std::size_t>(got)))
            return {};
        more = got > 0;
        vTaskDelay(1); // the idle task is watched
    }
    if (got < 0 || !esp_http_client_is_complete_data_received(client))
        return got == -ESP_ERR_HTTP_EAGAIN ? seconds(LimitS) : OSC_TR("OsdHttp", "connection lost");
    return {};
}

} // namespace

osc::Text fetch(const Fetch &fetch, int *status)
{
    constexpr int MaxHops = 5;
    const std::int64_t last = esp_timer_get_time() + fetch.limitS * 1000000LL;
    std::string url = fetch.url;
    osc::Text error;
    const NoPowerSave fast;
    for (int hop = 0; hop <= MaxHops; ++hop) {
        std::string location;
        *status = 0;
        error = fetchOnce(fetch, url, last, status, &location);
        if (!error.isEmpty() || *status < 300 || *status > 399 || fetch.stop())
            break;
        if (hop == MaxHops || !fetch.mayFollow(location)) {
            error = OSC_TR("OsdHttp", "the server sends the download on to another address");
            break;
        }
        url = std::move(location);
    }
    return error;
}

#if defined(OSD_SCRIPT)
unsigned httpStackLeft()
{
    return g_task ? static_cast<unsigned>(uxTaskGetStackHighWaterMark(g_task)) : 0;
}
#endif

Http httpClient()
{
    return {json::parseObject, send, next, abandon};
}

} // namespace osd
#endif

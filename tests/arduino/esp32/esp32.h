// ESP32 functions of network and update code
// Servers, router, flash and hashes are simulated
#ifndef ESP32_H
#define ESP32_H

#include "../Arduino.h"
#include "sdkconfig.h"

#include <cerrno>
#include <memory>
#include <strings.h>

namespace sim {

// What a server says to a GET
struct WebAnswer
{
    int status = 200;
    std::string body, location;
    bool tellsSize = true;
    size_t sends = size_t(-1); // then the connection breaks
    bool stalls = false;       // or nothing more comes
    int msPerPiece = 1;
    int error = 0; // of GET, instead of a status
    int tls = 0;   // of the encryption
};
inline std::map<std::string, WebAnswer> web; // others: not reachable
inline std::vector<std::string> asked;
inline bool dns = true;

// TCP connection of an app
struct Socket
{
    std::string toBoard, fromBoard;
    bool open = true;
    size_t room = size_t(-1);  // the app takes no more
    size_t piece = size_t(-1); // nor more at once
    int pauseMs = 0;           // after every piece
    uint64_t busyUntil = 0;
};
inline std::deque<std::shared_ptr<Socket>> calls; // not yet accepted
inline std::map<int, std::shared_ptr<Socket>> &sockets()
{
    static std::map<int, std::shared_ptr<Socket>> all;
    return all;
}
// Where the firmware puts what an app sends
inline const uint8_t *netInput = nullptr;
inline size_t netInputSize = 0; // the most so far
inline bool listens = false;
inline std::map<std::string, std::string> announced; // TXT, empty: concealed

// Router
inline std::string ssid = "Workshop", wifiPassword = "12345678";
inline bool radio = true;
inline bool router = true;          // in reach
inline bool dhcp = true;            // it gives addresses
inline int joinMs = 0;              // until a try ends
inline std::deque<int> refusals;    // reasons, one per try
inline int leaveReason = 8;         // when the board disconnects
inline std::vector<uint32_t> tries; // times of WiFi.begin()
inline std::vector<uint32_t> radioStarts; // the same of WiFi.mode()

inline bool taskMemory = true; // for another task
inline bool psram = true;

// Second program slot
constexpr uint32_t SlotSize = 0x1E0000;
inline std::string slot, slotMd5;
inline uint32_t slotSize = 0; // 0: no update
inline bool flashFails = false;
inline std::string next; // starts after a restart
inline int restarts = 0, confirmed = 0;

// Of the test program
std::string md5(const std::string &data);
std::string sha256(const std::string &data);
std::string hmacSha256(const std::string &key, const std::string &data);

inline void resetNet()
{
    web.clear();
    asked.clear();
    dns = true;
    calls.clear();
    radio = router = dhcp = taskMemory = psram = true;
    joinMs = 0;
    refusals.clear();
    leaveReason = 8;
    tries.clear();
    radioStarts.clear();
    slot.clear();
    slotSize = 0;
    flashFails = false;
    next.clear();
    restarts = confirmed = 0;
}

} // namespace sim

inline SerialPort Serial0;
#define HSPI 2
enum gpio_num_t : int {};
#define GPIO_DRIVE_CAP_0 0
inline void gpio_set_drive_capability(gpio_num_t, int) {}
// Variant esp32
constexpr int TX = 1, RX = 3, SS = 5, SCK = 18, MISO = 19, MOSI = 23;
#define digitalPinCanOutput(p) ((p) < 34 && !((p) >= 28 && (p) <= 31) && (p) != 24 && (p) != 20)

class String : public std::string
{
public:
    using std::string::string;
};
class IPAddress
{
public:
    String toString() const { return "192.0.2.7"; }
};

inline void *ps_malloc(size_t size) { return sim::psram ? malloc(size) : nullptr; }
using portMUX_TYPE = int;
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(lock) (void)(lock)
#define portEXIT_CRITICAL(lock) (void)(lock)

struct EspClass
{
    void restart() { sim::restarts++; }
};
inline EspClass ESP;

// --- Network ---------------------------------------------------------

struct NetworkManager
{
    int hostByName(const char *, IPAddress &) { return sim::dns; }
};
inline NetworkManager Network;

class NetworkClient : public Stream
{
public:
    NetworkClient() = default;
    explicit NetworkClient(std::shared_ptr<sim::Socket> s) : m_socket(std::move(s)) {}
    explicit operator bool() { return connected(); }
    uint8_t connected() { return m_socket && (m_socket->open || !m_socket->toBoard.empty()); }
    int available() override { return m_socket ? int(m_socket->toBoard.size()) : 0; }
    int read(uint8_t *data, size_t size)
    {
        const size_t n = std::min(size, size_t(available()));
        if (n) {
            memcpy(data, m_socket->toBoard.data(), n);
            m_socket->toBoard.erase(0, n);
            sim::netInputSize = std::max(n, sim::netInput == data ? sim::netInputSize : 0);
            sim::netInput = data;
        }
        return n ? int(n) : -1;
    }
    int read() override
    {
        const int b = peek();
        if (b >= 0)
            m_socket->toBoard.erase(0, 1);
        return b;
    }
    int peek() override { return available() ? uint8_t(m_socket->toBoard[0]) : -1; }
    using Print::write;
    size_t write(uint8_t b) override { return write(&b, 1); }
    size_t write(const uint8_t *data, size_t size) override
    {
        if (!connected())
            return 0;
        m_socket->fromBoard.append(reinterpret_cast<const char *>(data), size);
        return size;
    }
    void stop()
    {
        if (m_socket)
            m_socket->open = false;
        m_socket.reset();
        sim::sockets().erase(m_fd);
        m_fd = -1;
    }
    int fd()
    {
        if (m_socket && m_fd < 0) {
            static int last = 0;
            sim::sockets()[m_fd = ++last] = m_socket;
        }
        return m_socket && m_socket->open ? m_fd : -1;
    }
    void setNoDelay(bool) {}
    void setTimeout(int) {}
    int setOption(int, int *) { return 0; }

    int tlsError = 0; // HTTPClient knows only this class

private:
    std::shared_ptr<sim::Socket> m_socket;
    int m_fd = -1;
};

class NetworkServer
{
public:
    explicit NetworkServer(uint16_t) {}
    ~NetworkServer() { stop(); }
    void begin() { sim::listens = true; }
    explicit operator bool() const { return sim::listens; }
    void setNoDelay(bool) {}
    NetworkClient accept()
    {
        if (sim::calls.empty())
            return NetworkClient();
        NetworkClient client(sim::calls.front());
        sim::calls.pop_front();
        return client;
    }
    void stop() { sim::listens = false; }
};

class NetworkClientSecure : public NetworkClient
{
public:
    void useBuiltinCACertBundle() {}
    void setHandshakeTimeout(unsigned long) {}
    int lastError(char *, size_t) { return tlsError; }
};

#define TCP_KEEPIDLE 1
#define TCP_KEEPINTVL 2
#define TCP_KEEPCNT 3
#define MSG_DONTWAIT 1
inline int send(int fd, const void *data, size_t size, int)
{
    const auto it = sim::sockets().find(fd);
    if (it == sim::sockets().end()) {
        errno = EBADF;
        return -1;
    }
    sim::Socket &s = *it->second;
    const size_t taken = std::min({size, s.room, s.piece});
    if (!taken || sim::us < s.busyUntil) {
        errno = EAGAIN;
        return -1;
    }
    s.fromBoard.append(static_cast<const char *>(data), taken);
    s.room -= taken;
    s.busyUntil = sim::us + uint64_t(s.pauseMs) * 1000;
    return int(taken);
}

typedef int esp_err_t;
#define ESP_OK 0
struct mdns_txt_item_t
{
    const char *key, *value;
};
inline esp_err_t mdns_init() { return ESP_OK; }
inline void mdns_free() { sim::announced.clear(); }
inline esp_err_t mdns_hostname_set(const char *) { return ESP_OK; }
inline esp_err_t mdns_service_add(const char *name, const char *, const char *, uint16_t, mdns_txt_item_t *text, size_t count)
{
    sim::announced = {{"name", name}};
    for (size_t i = 0; i < count; i++)
        sim::announced[text[i].key] = text[i].value;
    return ESP_OK;
}

#define ESP_MAC_BASE 0
inline esp_err_t esp_read_mac(uint8_t *mac, int)
{
    const uint8_t value[6] = {0x02, 0, 0, 0x1A, 0x2B, 0x3C};
    memcpy(mac, value, 6);
    return ESP_OK;
}
inline void esp_fill_random(void *data, size_t size)
{
    static uint8_t next = 0; // different every time
    for (size_t i = 0; i < size; i++)
        static_cast<uint8_t *>(data)[i] = uint8_t(++next * 37);
}

// --- Wi-Fi -----------------------------------------------------------

enum { WIFI_OFF, WIFI_STA };
enum arduino_event_id_t { ARDUINO_EVENT_WIFI_STA_DISCONNECTED };
struct arduino_event_info_t
{
    struct
    {
        uint8_t reason;
    } wifi_sta_disconnected;
};
typedef size_t network_event_handle_t;

// begin() returns at once; polling shows the result
class WiFiClass
{
public:
    void persistent(bool) {}
    void setHostname(const char *) {}
    bool mode(int m)
    {
        if (m == WIFI_STA)
            sim::radioStarts.push_back(sim::ms());
        if (m == WIFI_OFF || !sim::radio)
            m_state = Idle;
        return sim::radio;
    }
    void setAutoReconnect(bool) {}
    void setSleep(bool) {}
    void disconnect(bool = false)
    {
        if (m_state != Idle)
            m_reasons.push_back(sim::leaveReason);
        m_state = Idle;
    }
    void begin(const char *ssid, const char *password)
    {
        m_ssid = ssid;
        m_password = password ? password : "";
        m_state = Trying;
        m_since = sim::ms();
        sim::tries.push_back(m_since);
    }
    bool isConnected()
    {
        if (m_state == Trying && sim::ms() - m_since >= uint32_t(sim::joinMs))
            lose(refusal());
        if (m_state == Linked && !sim::router)
            lose(200); // no beacon any more
        for (int reason : std::exchange(m_reasons, {})) {
            if (m_lost)
                m_lost(ARDUINO_EVENT_WIFI_STA_DISCONNECTED, {{uint8_t(reason)}});
        }
        return m_state == Linked && sim::dhcp;
    }
    IPAddress localIP() { return {}; }
    network_event_handle_t onEvent(std::function<void(arduino_event_id_t, arduino_event_info_t)> f, arduino_event_id_t)
    {
        m_lost = std::move(f);
        return 1;
    }
    void removeEvent(network_event_handle_t) { m_lost = nullptr; }

private:
    // Reasons of wifi_err_reason_t; 0: joined
    int refusal()
    {
        if (!sim::refusals.empty()) {
            const int reason = sim::refusals.front();
            sim::refusals.pop_front();
            return reason;
        }
        if (!sim::router || m_ssid != sim::ssid)
            return 201;
        return m_password == sim::wifiPassword ? 0 : 15;
    }
    void lose(int reason)
    {
        m_state = reason ? Idle : Linked;
        if (reason)
            m_reasons.push_back(reason);
    }

    enum { Idle, Trying, Linked } m_state = Idle; // Linked: maybe without address
    uint32_t m_since = 0;
    std::string m_ssid, m_password;
    std::vector<int> m_reasons; // not yet told
    std::function<void(arduino_event_id_t, arduino_event_info_t)> m_lost;
};
inline WiFiClass WiFi;

// A task runs at once to its end
typedef void *TaskHandle_t;
#define pdPASS 1
#define errCOULD_NOT_ALLOCATE_REQUIRED_MEMORY (-1)
#define pdTRUE 1
#define portMAX_DELAY 0xFFFFFFFFu
inline int xTaskCreate(void (*run)(void *), const char *, uint32_t, void *data, int, TaskHandle_t *)
{
    if (!sim::taskMemory)
        return errCOULD_NOT_ALLOCATE_REQUIRED_MEMORY;
    run(data);
    return pdPASS;
}
inline TaskHandle_t xTaskGetCurrentTaskHandle() { return nullptr; }
inline void xTaskNotifyGive(TaskHandle_t) {}
inline void vTaskDelete(TaskHandle_t) {}
inline uint32_t ulTaskNotifyTake(int, uint32_t) { return 1; }

// --- HTTP ------------------------------------------------------------

#define HTTPC_ERROR_CONNECTION_REFUSED (-1)
#define HTTPC_ERROR_CONNECTION_LOST (-5)
#define HTTPC_ERROR_NO_HTTP_SERVER (-7)
#define HTTPC_ERROR_TOO_LESS_RAM (-8)
#define HTTPC_ERROR_READ_TIMEOUT (-11)
#define HTTPC_DISABLE_FOLLOW_REDIRECTS 0

// Data arrives in pieces while time passes
class WebStream : public NetworkClient
{
public:
    void start(const sim::WebAnswer &answer)
    {
        m_answer = answer;
        m_at = 0;
    }
    int available() override
    {
        const size_t end = std::min(m_answer.sends, m_answer.body.size());
        if (m_at >= end)
            return 0;
        sim::us += uint64_t(m_answer.msPerPiece) * 1000;
        return int(std::min<size_t>(1460, end - m_at));
    }
    using NetworkClient::read;
    int read(uint8_t *data, size_t size)
    {
        memcpy(data, m_answer.body.data() + m_at, size);
        m_at += size;
        return int(size);
    }
    uint8_t connected() { return m_answer.stalls || m_at < std::min(m_answer.sends, m_answer.body.size()); }

private:
    sim::WebAnswer m_answer;
    size_t m_at = 0;
};

class HTTPClient
{
public:
    void setReuse(bool) {}
    void useHTTP10(bool) {}
    void setUserAgent(const char *) {}
    void setTimeout(uint16_t ms) { m_timeoutMs = ms; }
    void setFollowRedirects(int) {}
    void collectHeaders(const char **names, size_t count) { m_names.assign(names, names + count); }
    bool begin(NetworkClient &client, const char *url)
    {
        m_client = &client;
        m_url = url;
        return true;
    }
    int GET()
    {
        sim::asked.push_back(m_url);
        const auto it = sim::web.find(m_url);
        m_client->tlsError = it == sim::web.end() ? -1 : it->second.tls;
        if (it == sim::web.end())
            return HTTPC_ERROR_CONNECTION_REFUSED;
        m_answer = it->second;
        if (m_answer.error == HTTPC_ERROR_READ_TIMEOUT)
            sim::us += uint64_t(m_timeoutMs) * 1000;
        if (m_answer.error)
            return m_answer.error;
        m_stream.start(m_answer);
        return m_answer.status;
    }
    // Only what collectHeaders() asked for
    String header(const char *name)
    {
        const bool kept = std::any_of(m_names.begin(), m_names.end(),
                                      [name](const std::string &n) { return strcasecmp(n.c_str(), name) == 0; });
        return kept && strcasecmp(name, "Location") == 0 ? m_answer.location.c_str() : "";
    }
    int getSize() { return m_answer.tellsSize ? int(m_answer.body.size()) : -1; }
    WebStream &getStream() { return m_stream; }
    void end() {}

private:
    NetworkClient *m_client = nullptr;
    uint16_t m_timeoutMs = 5000;
    std::vector<std::string> m_names;
    std::string m_url;
    sim::WebAnswer m_answer;
    WebStream m_stream;
};

// --- Flash -----------------------------------------------------------

#define ESP_IMAGE_HEADER_MAGIC 0xE9
#define ESP_APP_DESC_MAGIC_WORD 0xABCD5432
// Layout as in esp_app_format.h, 24 and 8 bytes
struct esp_image_header_t
{
    uint8_t magic, start[11];
    uint16_t chip_id;
    uint8_t rest[10];
};
struct esp_image_segment_header_t
{
    uint32_t load_addr, data_len;
};
static_assert(sizeof(esp_image_header_t) == 24 && sizeof(esp_image_segment_header_t) == 8, "as in flash");

struct esp_partition_t
{
    uint32_t size;
};
inline const esp_partition_t *esp_ota_get_next_update_partition(const esp_partition_t *)
{
    static const esp_partition_t slot{sim::SlotSize};
    return &slot;
}
inline const esp_partition_t *esp_ota_get_running_partition() { return nullptr; }
enum esp_ota_img_states_t { ESP_OTA_IMG_PENDING_VERIFY };
inline esp_err_t esp_ota_get_state_partition(const esp_partition_t *, esp_ota_img_states_t *state)
{
    *state = ESP_OTA_IMG_PENDING_VERIFY;
    return ESP_OK;
}
inline esp_err_t esp_ota_mark_app_valid_cancel_rollback()
{
    sim::confirmed++;
    return ESP_OK;
}

// As Updater.cpp of the core
class UpdateClass
{
public:
    bool begin(uint32_t size)
    {
        if (sim::slotSize || !size || size > sim::SlotSize)
            return false;
        sim::slotSize = size;
        sim::slot.clear();
        sim::slotMd5.clear();
        return true;
    }
    bool setMD5(const char *md5)
    {
        sim::slotMd5 = md5;
        for (char &c : sim::slotMd5)
            c = char(tolower(uint8_t(c)));
        return sim::slotMd5.size() == 32;
    }
    size_t write(uint8_t *data, size_t size)
    {
        if (!sim::slotSize || sim::flashFails || sim::slot.size() + size > sim::slotSize)
            return 0;
        sim::slot.append(reinterpret_cast<char *>(data), size);
        return size;
    }
    bool end()
    {
        const bool good = sim::slotSize && sim::slot.size() == sim::slotSize
            && (sim::slotMd5.empty() || sim::slotMd5 == sim::md5(sim::slot));
        sim::slotSize = 0;
        if (good)
            sim::next = sim::slot;
        return good;
    }
    bool isRunning() { return sim::slotSize > 0; }
    void abort() { sim::slotSize = 0; }
};
inline UpdateClass Update;

class MD5Builder
{
public:
    void begin() { m_data.clear(); }
    void add(uint8_t *data, size_t size) { m_data.append(reinterpret_cast<char *>(data), size); }
    void calculate() {}
    void getChars(char *out) { strcpy(out, sim::md5(m_data).c_str()); }

private:
    std::string m_data;
};

// --- Hashes ----------------------------------------------------------

typedef int psa_status_t;
typedef int psa_algorithm_t;
typedef int psa_key_id_t;
struct psa_key_attributes_t
{
};
struct psa_hash_operation_t
{
    std::string data;
};
#define PSA_SUCCESS 0
#define PSA_ALG_SHA_256 1
#define PSA_ALG_HMAC(hash) (hash)
#define PSA_KEY_TYPE_HMAC 1
#define PSA_KEY_USAGE_SIGN_MESSAGE 1
#define PSA_HASH_OPERATION_INIT {}
#define PSA_KEY_ATTRIBUTES_INIT {}
inline psa_status_t psa_crypto_init() { return PSA_SUCCESS; }
inline psa_status_t psa_hash_setup(psa_hash_operation_t *, psa_algorithm_t) { return PSA_SUCCESS; }
inline psa_status_t psa_hash_abort(psa_hash_operation_t *) { return PSA_SUCCESS; }
inline psa_status_t psa_hash_update(psa_hash_operation_t *o, const uint8_t *data, size_t size)
{
    o->data.append(reinterpret_cast<const char *>(data), size);
    return PSA_SUCCESS;
}
inline psa_status_t psa_hash_finish(psa_hash_operation_t *o, uint8_t *hash, size_t, size_t *size)
{
    const std::string h = sim::sha256(o->data);
    memcpy(hash, h.data(), *size = h.size());
    return PSA_SUCCESS;
}
inline void psa_set_key_type(psa_key_attributes_t *, int) {}
inline void psa_set_key_usage_flags(psa_key_attributes_t *, int) {}
inline void psa_set_key_algorithm(psa_key_attributes_t *, psa_algorithm_t) {}
inline std::string &psaKey()
{
    static std::string key;
    return key;
}
inline psa_status_t psa_import_key(const psa_key_attributes_t *, const uint8_t *data, size_t size, psa_key_id_t *)
{
    psaKey().assign(reinterpret_cast<const char *>(data), size);
    return PSA_SUCCESS;
}
inline psa_status_t psa_destroy_key(psa_key_id_t)
{
    psaKey().clear();
    return PSA_SUCCESS;
}
inline psa_status_t psa_mac_compute(psa_key_id_t, psa_algorithm_t, const uint8_t *data, size_t size, uint8_t *mac, size_t,
                                    size_t *macSize)
{
    const std::string m = sim::hmacSha256(psaKey(), std::string(reinterpret_cast<const char *>(data), size));
    memcpy(mac, m.data(), *macSize = m.size());
    return PSA_SUCCESS;
}

#endif // ESP32_H

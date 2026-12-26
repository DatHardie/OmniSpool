#if defined(ARDUINO_ARCH_ESP32) || defined(ESP8266)
#include "OsuNet.h"

#if defined(OSU_WIFI)
#include <OscProtocol.h>

#include <algorithm>
#include <memory>
#include <utility>

#if defined(ESP8266)
#include <ESP8266WiFi.h>
#include <ESP8266mDNS.h>
#include <bearssl/bearssl_hmac.h>
#else
#include <NetworkClient.h>
#include <NetworkServer.h>

#include "esp_mac.h"
#include "esp_random.h"
#include "lwip/sockets.h"
#include "mdns.h"
#include "psa/crypto.h"
#endif

namespace osu::net {

namespace {

#if defined(ESP8266)
using Server = WiFiServer;
using Client = WiFiClient;
#else
using Server = NetworkServer;
using Client = NetworkClient;
#endif

constexpr std::uint32_t LoginMs = 15000;  // then the next app may come
constexpr std::uint32_t StallMs = 3000;   // the app takes nothing
constexpr std::uint32_t PenaltyMs = 1000; // after a wrong proof
constexpr int IdleS = 5, ProbeS = 3, Probes = 3; // a vanished app
constexpr std::size_t PacketBytes = 536;  // one TCP segment on ESP8266

Board g_board;
std::unique_ptr<Server> g_server;
Client g_client;
std::unique_ptr<char[]> g_line;
std::uint8_t g_packet[PacketBytes];
std::size_t g_packed = 0;
// Reading single bytes takes 18 us each
std::uint8_t g_received[PacketBytes];
std::size_t g_filled = 0, g_taken = 0;
osc::access::Access g_access;
bool g_open = false;     // somebody may come in
bool g_welcome = false;  // the app may send commands
osc::Bytes g_nonce;
std::uint32_t g_sinceMs = 0;
bool g_penalty = false;  // since g_penaltyMs
std::uint32_t g_penaltyMs = 0;

osc::Bytes hmacSha256(const osc::Bytes &key, const osc::Bytes &message)
{
    std::uint8_t mac[32];
#if defined(ESP8266)
    br_hmac_key_context keyed;
    br_hmac_context context;
    br_hmac_key_init(&keyed, &br_sha256_vtable, key.data(), key.size());
    br_hmac_init(&context, &keyed, 0);
    br_hmac_update(&context, message.data(), message.size());
    const std::size_t size = br_hmac_out(&context, mac);
#else
    const psa_algorithm_t algorithm = PSA_ALG_HMAC(PSA_ALG_SHA_256);
    psa_key_attributes_t attributes = PSA_KEY_ATTRIBUTES_INIT;
    psa_set_key_type(&attributes, PSA_KEY_TYPE_HMAC);
    psa_set_key_usage_flags(&attributes, PSA_KEY_USAGE_SIGN_MESSAGE);
    psa_set_key_algorithm(&attributes, algorithm);
    psa_key_id_t id = 0;
    std::size_t size = 0;
    if (psa_crypto_init() != PSA_SUCCESS
        || psa_import_key(&attributes, reinterpret_cast<const std::uint8_t *>(key.data()), key.size(), &id)
            != PSA_SUCCESS)
        return {};
    if (psa_mac_compute(id, algorithm, reinterpret_cast<const std::uint8_t *>(message.data()), message.size(), mac,
                        sizeof mac, &size) != PSA_SUCCESS)
        size = 0;
    psa_destroy_key(id);
#endif
    return {reinterpret_cast<const char *>(mac), size};
}

osc::Bytes randomBytes(std::size_t count)
{
    osc::Bytes bytes(count, '\0');
#if defined(ESP8266)
    ESP.random(reinterpret_cast<std::uint8_t *>(bytes.data()), count);
#else
    esp_fill_random(bytes.data(), count);
#endif
    return bytes;
}

void announce()
{
    const std::string host = name(), firmware = std::to_string(g_board.firmware),
                      protocol = std::to_string(g_board.protocol);
#if defined(ESP8266)
    if (!MDNS.begin(host.c_str()))
        return;
    const MDNSResponder::hMDNSService service = MDNS.addService(host.c_str(), SP_NET_SERVICE, "tcp", SP_NET_PORT);
    MDNS.addServiceTxt(service, SP_KEY_MCU, g_board.mcu.c_str());
    MDNS.addServiceTxt(service, SP_KEY_FW, firmware.c_str());
    MDNS.addServiceTxt(service, SP_KEY_PROTO, protocol.c_str());
    MDNS.addServiceTxt(service, SP_NET_PROTECTED, isProtected() ? "1" : "0");
#else
    if (mdns_init() != ESP_OK)
        return;
    mdns_hostname_set(host.c_str());
    mdns_txt_item_t text[] = {{SP_KEY_MCU, g_board.mcu.c_str()},
                              {SP_KEY_FW, firmware.c_str()},
                              {SP_KEY_PROTO, protocol.c_str()},
                              {SP_NET_PROTECTED, isProtected() ? "1" : "0"},
                              {SP_KEY_BOARD, g_board.board.c_str()}};
    const std::size_t count = sizeof text / sizeof *text;
    mdns_service_add(host.c_str(), "_" SP_NET_SERVICE, "_tcp", SP_NET_PORT, text,
                     g_board.board.empty() ? count - 1 : count);
#endif
}

void conceal()
{
#if defined(ESP8266)
    MDNS.close();
#else
    mdns_free();
#endif
}

void takeAccess()
{
    const Stored stored = load();
    g_access = stored.access;
    g_open = stored.readable;
}

// Also frees the buffer: never within a request
void drop()
{
    g_client.stop();
    g_packed = g_filled = g_taken = 0;
    std::fill_n(g_received, sizeof g_received, 0); // unread requests
    g_welcome = false;
    g_nonce.clear();
    if (!g_line)
        return;
    // It may hold half a request
    volatile char *line = g_line.get(); // not optimized away
    for (std::size_t i = 0; i <= g_board.lineBytes; ++i)
        line[i] = 0;
    g_line.reset();
    if (g_board.used)
        g_board.used(false);
}

void welcome(Client &&client)
{
    g_client = std::move(client);
    g_client.setNoDelay(true);
#if defined(ESP8266)
    g_client.setTimeout(StallMs);
    g_client.keepAlive(IdleS, ProbeS, Probes);
#else
    int idle = IdleS, probe = ProbeS, probes = Probes;
    g_client.setOption(TCP_KEEPIDLE, &idle); // the core has switched it on
    g_client.setOption(TCP_KEEPINTVL, &probe);
    g_client.setOption(TCP_KEEPCNT, &probes);
#endif
    g_line.reset(new (std::nothrow) char[g_board.lineBytes + 1]);
    if (!g_line) {
        g_client.stop();
        return;
    }
    g_packed = 0;
    g_sinceMs = millis(); // a penalty goes on
    g_welcome = !g_access.isSet();
    if (g_board.used)
        g_board.used(true);
}

// One packet; false: the app left or stalls
bool push(const std::uint8_t *data, std::size_t size)
{
#if defined(ESP8266)
    return g_client.connected() && g_client.write(data, size) == size;
#else
    for (std::uint32_t moved = millis(); size > 0;) {
        const int fd = g_client.fd();
        if (fd < 0)
            return false;
        const int sent = send(fd, data, size, MSG_DONTWAIT);
        if (sent > 0) {
            data += sent;
            size -= sent;
            moved = millis();
        } else if ((errno != EAGAIN && errno != EWOULDBLOCK) || millis() - moved > StallMs) {
            return false;
        } else {
            delay(1);
        }
    }
    return true;
#endif
}

} // namespace

int Port::available()
{
    if (!g_line)
        return 0;
    if (g_penalty && millis() - g_penaltyMs < PenaltyMs)
        return 0;
    g_penalty = false;
    if (g_taken == g_filled) {
        g_taken = g_filled = 0;
        if (const int waiting = g_client.available(); waiting > 0) {
            const int size = g_client.read(g_received, std::min<std::size_t>(waiting, sizeof g_received));
            g_filled = size > 0 ? size : 0;
        }
    }
    return int(g_filled - g_taken);
}

int Port::read()
{
    // It may be part of a password
    return available() > 0 ? std::exchange(g_received[g_taken++], 0) : -1;
}

int Port::peek()
{
    return available() > 0 ? g_received[g_taken] : -1;
}

std::size_t Port::write(std::uint8_t byte)
{
    if (!g_line)
        return 0;
    g_packet[g_packed++] = byte;
    if (byte == '\n' || g_packed == sizeof g_packet)
        flush();
    return 1;
}

std::size_t Port::write(const std::uint8_t *data, std::size_t size)
{
    for (std::size_t i = 0; i < size; ++i)
        write(data[i]);
    return size;
}

void Port::flush()
{
    // Half a line is worse than none
    if (g_packed && !push(g_packet, g_packed))
        g_client.stop();
    g_packed = 0;
}

bool isConnected()
{
    return g_client.connected();
}

Port &port()
{
    static Port port;
    return port;
}

char *lineBuffer()
{
    return g_line.get();
}

void begin(Board board)
{
    g_board = std::move(board);
    takeAccess();
}

bool tick(bool joined)
{
    if (joined && !g_server) {
        std::unique_ptr<Server> server(new (std::nothrow) Server(SP_NET_PORT));
        if (!server)
            return false;
        server->begin();
#if defined(ARDUINO_ARCH_ESP32)
        if (!*server)
            return false; // the destructor closes it
#endif
        server->setNoDelay(true);
        g_server = std::move(server);
        announce();
    }
    if (!g_server)
        return false;
#if defined(ESP8266)
    MDNS.update();
#endif
    if (g_line && (!g_client.connected() || (!g_welcome && millis() - g_sinceMs > LoginMs)))
        drop();
    Client next = g_server->accept();
    if (!next || !next.connected())
        return false;
    if (g_line || !g_open) {
        const std::string line = std::string(R"({"status":"error","code":")") + (g_line ? SP_ERR_BUSY : SP_ERR_NO_STORAGE)
            + R"(","message":")"
            + (g_line ? "Another app uses this reader" : "The access password cannot be read; set it again over USB")
            + R"(","name":")" + name() + "\"}\n";
        next.write(reinterpret_cast<const std::uint8_t *>(line.data()), line.size());
        next.stop();
        return false;
    }
    welcome(std::move(next));
    return g_line != nullptr;
}

void end()
{
    drop();
    if (!g_server)
        return;
    conceal();
    g_server->stop();
    g_server.reset();
}

std::string name()
{
    std::uint8_t mac[6] = {};
#if defined(ESP8266)
    WiFi.macAddress(mac);
#else
    esp_read_mac(mac, ESP_MAC_BASE);
#endif
    char text[20];
    snprintf(text, sizeof text, "omnispool-%02x%02x%02x", mac[3], mac[4], mac[5]);
    return text;
}

bool isProtected()
{
    return g_access.isSet() || !g_open;
}

bool protect(const osc::access::Access &access)
{
    Stored stored = load();
    stored.access = access;
    const bool saved = save(stored);
    end(); // announced anew, an app logs in again
    takeAccess();
    return saved && g_open && g_access.isSet() == access.isSet() && g_access.key == access.key;
}

bool needsLogin()
{
    return !g_welcome;
}

Challenge challenge()
{
    g_nonce = randomBytes(osc::access::NonceSize);
    return {g_access.salt, g_nonce, g_access.rounds};
}

bool login(const osc::Bytes &proof)
{
    const osc::Bytes nonce = std::move(g_nonce);
    g_nonce.clear(); // only once
    if (g_welcome)
        return true;
    g_welcome = nonce.size() == osc::access::NonceSize && g_access.isGood()
        && proof.size() == osc::access::KeySize
        && osc::access::isSame(proof, osc::access::proof(g_access.key, nonce, hmacSha256));
    if (!g_welcome) {
        g_penalty = true;
        g_penaltyMs = millis();
    }
    return g_welcome;
}

} // namespace osu::net
#endif
#endif

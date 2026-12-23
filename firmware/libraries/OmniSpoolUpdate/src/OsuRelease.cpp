#if defined(ARDUINO_ARCH_ESP32) || defined(ESP8266)
#include "OsuRelease.h"

#include "OmniSpoolUpdate.h"

#if defined(OSU_WIFI)
#include <Arduino.h>

#include <OscOnline.h>

#include <algorithm>
#include <memory>

#if defined(ESP8266)
#include <ESP8266HTTPClient.h>
#include <ESP8266WiFi.h>
#include <StackThunk.h>
#include <WiFiClientSecureBearSSL.h>
#else
#include <HTTPClient.h>
#include <NetworkClientSecure.h>

#include "esp_ota_ops.h"
#include "psa/crypto.h"
#endif

#if !defined(OMNISPOOL_UPDATE_KEY)
#define OMNISPOOL_UPDATE_KEY ""
#endif
// Test builds ask another server
#if !defined(OMNISPOOL_UPDATE_URL)
#define OMNISPOOL_UPDATE_URL osc::release::Releases
#endif

#if defined(ESP8266)
// BearSSL needs more stack than loop() has
make_stack_thunk(br_ecdsa_i15_vrfy_raw);
extern "C" uint32_t thunk_br_ecdsa_i15_vrfy_raw(const br_ec_impl *impl, const void *hash, size_t hashLen,
                                                const br_ec_public_key *key, const void *signature, size_t length);
#endif

namespace osu {

namespace {

#if defined(ESP8266)
constexpr int NoConnection = HTTPC_ERROR_CONNECTION_FAILED;
#else
constexpr int NoConnection = HTTPC_ERROR_CONNECTION_REFUSED; // or any other reason
#endif
constexpr int LimitS = 10; // without any answer, as in the app
constexpr int MaxHops = 5;
constexpr std::size_t PieceSize = 2048;

osc::Bytes key()
{
    osc::Bytes bytes;
    osc::fromHex(OMNISPOOL_UPDATE_KEY, &bytes);
    return bytes.size() == 65 && bytes[0] == 4 ? bytes : osc::Bytes();
}

#if defined(ESP8266)
using Plain = WiFiClient;
struct Secure : BearSSL::WiFiClientSecure
{
    // No memory for the authorities; the signature protects
    Secure() { setInsecure(); }
    int error() { return getLastSSLError(); }
};
#else
using Plain = NetworkClient;
struct Secure : NetworkClientSecure
{
    Secure()
    {
        useBuiltinCACertBundle();
        setHandshakeTimeout(LimitS); // else 120 s
    }
    int error()
    {
        char text[2];
        return lastError(text, sizeof text);
    }
};
#endif

osc::Text seconds(int limit)
{
    return osc::onlineText(osc::Online::TimedOut).arg(limit);
}

osc::Text reasonOf(int error, int tls)
{
    switch (error) {
    case NoConnection:
        // -1: before the encryption began
        return tls && tls != -1 ? osc::onlineText(osc::Online::NotEncrypted).arg(tls)
                                : osc::onlineText(osc::Online::NotReachable);
    case HTTPC_ERROR_READ_TIMEOUT:
        return seconds(LimitS);
    case HTTPC_ERROR_TOO_LESS_RAM:
        return osc::onlineText(osc::Online::NoMemory);
    }
    return osc::onlineText(osc::Online::NoAnswer);
}

bool resolves(const std::string &url)
{
    const std::size_t from = url.find("://") + 3;
    const String host(url.substr(from, url.find_first_of(":/?", from) - from).c_str());
    IPAddress address;
#if defined(ESP8266)
    return WiFi.hostByName(host.c_str(), address) == 1;
#else
    return Network.hostByName(host.c_str(), address) == 1;
#endif
}

// location: where to go on, else empty
osc::Text once(const Download &download, const std::string &url, unsigned long start, int *status, std::string *location)
{
    if (!resolves(url))
        return osc::onlineText(osc::Online::HostNotFound);
    Plain plain;
    std::unique_ptr<Secure> secure;
    if (url.compare(0, 6, "https:") == 0) {
        secure = std::make_unique<Secure>();
        secure->setTimeout(LimitS * 1000);
    }
    HTTPClient http;
    http.setReuse(false);
    http.useHTTP10(true); // no pieces with lengths in between
    http.setUserAgent("OmniSpool");
    http.setTimeout(LimitS * 1000);
    http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS); // checked first
    const char *names[] = {"Location"};
    http.collectHeaders(names, 1);
    if (!http.begin(secure ? *secure : plain, url.c_str()))
        return osc::onlineText(osc::Online::NoMemory);
    const int code = http.GET();
    if (code <= 0) {
        const osc::Text reason = reasonOf(code, secure ? secure->error() : 0);
        http.end();
        return reason;
    }
    *status = code;
    *location = http.header("Location").c_str();
    if (code != 200) {
        http.end();
        return {};
    }
    osc::Text error;
    const int size = http.getSize(); // -1: not told
    auto &stream = http.getStream();
    const auto piece = std::make_unique<std::uint8_t[]>(PieceSize);
    std::size_t filled = 0, got = 0;
    for (unsigned long last = millis();;) {
        const bool whole = size >= 0 && got >= static_cast<std::size_t>(size);
        const int ready = whole ? 0 : stream.available();
        if (ready > 0) {
            const int n = stream.read(piece.get() + filled, std::min<std::size_t>(ready, PieceSize - filled));
            if (n > 0) {
                filled += static_cast<std::size_t>(n);
                got += static_cast<std::size_t>(n);
                last = millis();
            }
        }
        const bool ended = whole || (ready <= 0 && !stream.connected());
        // Whole pieces: the first one tells the chip
        if (filled == PieceSize || (ended && filled)) {
            if (!download.take(piece.get(), filled))
                break;
            filled = 0;
        }
        if (download.stop && download.stop())
            break;
        if (ended) {
            if (size >= 0 && !whole)
                error = osc::onlineText(osc::Online::Lost);
            break;
        }
        if (millis() - start >= download.limitS * 1000UL) {
            error = seconds(download.limitS);
            break;
        }
        if (millis() - last >= LimitS * 1000UL) {
            error = seconds(LimitS);
            break;
        }
        delay(ready > 0 ? 0 : 1); // the idle task is watched
    }
    http.end();
    return error;
}

} // namespace

bool hasKey()
{
    return !key().empty();
}

const char *server()
{
    return OMNISPOOL_UPDATE_URL;
}

bool isGenuine(const osc::Bytes &signature, const osc::Bytes &text)
{
    const osc::Bytes known = key();
    if (known.empty() || signature.size() != 64)
        return false;
#if defined(ESP8266)
    std::uint8_t hash[br_sha256_SIZE];
    br_sha256_context context;
    br_sha256_init(&context);
    br_sha256_update(&context, text.data(), text.size());
    br_sha256_out(&context, hash);
    osc::Bytes point = known; // BearSSL wants it writable
    const br_ec_public_key pub = {BR_EC_secp256r1, reinterpret_cast<unsigned char *>(&point[0]), point.size()};
    stack_thunk_add_ref();
    const bool good = thunk_br_ecdsa_i15_vrfy_raw(br_ec_get_default(), hash, sizeof hash, &pub, signature.data(),
                                                  signature.size()) == 1;
    stack_thunk_del_ref();
    return good;
#else
    constexpr psa_algorithm_t Algorithm = PSA_ALG_ECDSA(PSA_ALG_SHA_256);
    psa_key_attributes_t attributes = PSA_KEY_ATTRIBUTES_INIT;
    psa_set_key_type(&attributes, PSA_KEY_TYPE_ECC_PUBLIC_KEY(PSA_ECC_FAMILY_SECP_R1));
    psa_set_key_usage_flags(&attributes, PSA_KEY_USAGE_VERIFY_MESSAGE);
    psa_set_key_algorithm(&attributes, Algorithm);
    const auto bytes = [](const osc::Bytes &b) { return reinterpret_cast<const std::uint8_t *>(b.data()); };
    psa_key_id_t id = 0;
    if (psa_crypto_init() != PSA_SUCCESS || psa_import_key(&attributes, bytes(known), known.size(), &id) != PSA_SUCCESS)
        return false;
    const bool good = psa_verify_message(id, Algorithm, bytes(text), text.size(), bytes(signature), signature.size())
        == PSA_SUCCESS;
    psa_destroy_key(id);
    return good;
#endif
}

std::uint32_t room()
{
#if defined(ESP8266)
    return ESP.getFreeSketchSpace();
#else
    const esp_partition_t *slot = esp_ota_get_next_update_partition(nullptr);
    return slot ? slot->size : 0;
#endif
}

osc::Text download(const Download &download, int *status)
{
    const unsigned long start = millis();
    std::string url = download.url;
    for (int hop = 0;; ++hop) {
        std::string location;
        *status = 0;
        const osc::Text error = once(download, url, start, status, &location);
        if (!error.isEmpty() || *status < 300 || *status > 399 || (download.stop && download.stop()))
            return error;
        if (hop == MaxHops || !osc::release::mayFollow(server(), location))
            return osc::onlineText(osc::Online::SentOn);
        url = std::move(location);
    }
}

Answer loadDescription(const std::string &url, const std::function<bool()> &stop, osc::Bytes *text)
{
    Answer answer;
    Download d;
    d.url = url;
    d.stop = stop;
    d.take = [text](std::uint8_t *data, std::size_t size) {
        if (text->size() + size > osc::release::MaxDescription)
            return false;
        text->append(reinterpret_cast<const char *>(data), size);
        return true;
    };
    answer.network = download(d, &answer.status);
    return answer;
}

Answer install(const Firmware &firmware)
{
    Answer answer;
    if (firmware.sha256.size() != 32
        || begin(firmware.size, reinterpret_cast<const std::uint8_t *>(firmware.sha256.data())) != Begun::Yes) {
        answer.error = osc::onlineText(osc::Online::NoRoom);
        return answer;
    }
    Written written = Written::Yes;
    std::uint32_t loaded = 0;
    bool fits = true;
    Download d;
    d.url = firmware.url;
    d.stop = firmware.stop;
    d.limitS = 900;
    d.take = [&](std::uint8_t *data, std::size_t size) {
        fits = size <= firmware.size - loaded;
        if (fits)
            written = write(data, size);
        if (!fits || written != Written::Yes)
            return false;
        loaded += size;
        firmware.loaded(loaded);
        return true;
    };
    answer.network = download(d, &answer.status);
    if (written == Written::WrongChip) {
        answer.error = osc::onlineText(osc::Online::NotUsable);
    } else if (written == Written::Failed) {
        answer.error = osc::onlineText(osc::Online::WriteFailed);
    } else if (answer.network.isEmpty() && answer.status == 200 && !(firmware.stop && firmware.stop())) {
        const bool complete = fits && loaded == firmware.size;
        if (complete && !firmware.keep())
            return cancel(), answer;
        if (complete && finish())
            return answer;
        answer.error = osc::onlineText(osc::Online::Damaged);
    }
    cancel();
    return answer;
}

} // namespace osu
#endif
#endif

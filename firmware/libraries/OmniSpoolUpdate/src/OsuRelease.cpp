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
#include <WiFiClientSecureBearSSL.h>
#include <bearssl/bearssl_hash.h>
#else
#include <HTTPClient.h>
#include <NetworkClientSecure.h>

#include "esp_app_desc.h"
#include "esp_app_format.h"
#include "esp_ota_ops.h"
#include "psa/crypto.h"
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

// Of the whole file
class Sha256
{
public:
#if defined(ESP8266)
    Sha256() { br_sha256_init(&m_context); }
    void add(const std::uint8_t *data, std::size_t size) { br_sha256_update(&m_context, data, size); }
    osc::Bytes result()
    {
        std::uint8_t hash[br_sha256_SIZE];
        br_sha256_out(&m_context, hash);
        return {reinterpret_cast<const char *>(hash), sizeof hash};
    }

private:
    br_sha256_context m_context;
#else
    Sha256()
    {
        if (psa_crypto_init() != PSA_SUCCESS || psa_hash_setup(&m_hash, PSA_ALG_SHA_256) != PSA_SUCCESS)
            psa_hash_abort(&m_hash);
    }
    ~Sha256() { psa_hash_abort(&m_hash); }
    Sha256(const Sha256 &) = delete;
    Sha256 &operator=(const Sha256 &) = delete;
    void add(const std::uint8_t *data, std::size_t size) { psa_hash_update(&m_hash, data, size); }
    osc::Bytes result() // empty: failed before
    {
        std::uint8_t hash[32];
        std::size_t size = 0;
        const bool good = psa_hash_finish(&m_hash, hash, sizeof hash, &size) == PSA_SUCCESS;
        return {reinterpret_cast<const char *>(hash), good ? size : 0};
    }

private:
    psa_hash_operation_t m_hash = PSA_HASH_OPERATION_INIT;
#endif
};

#if defined(ESP8266)
constexpr std::uint32_t AppStart = 0; // boot loader and app are one
bool isApp(const std::uint8_t *, std::size_t)
{
    return true;
}
#else
// Files as for a cable have boot loader and tables first
constexpr std::uint32_t AppStart = 0x10000;
bool isApp(const std::uint8_t *data, std::size_t size)
{
    constexpr std::size_t At = sizeof(esp_image_header_t) + sizeof(esp_image_segment_header_t);
    std::uint32_t magic = 0;
    if (size < At + sizeof magic)
        return false;
    memcpy(&magic, data + At, sizeof magic);
    return magic == ESP_APP_DESC_MAGIC_WORD;
}
#endif

// Bytes a file may have
std::uint32_t room()
{
#if defined(ESP8266)
    return ESP.getFreeSketchSpace();
#else
    const esp_partition_t *slot = esp_ota_get_next_update_partition(nullptr);
    return slot ? slot->size + AppStart : 0;
#endif
}

#if defined(ESP8266)
using Plain = WiFiClient;
struct Secure : BearSSL::WiFiClientSecure
{
    // No memory for the authorities: anyone could answer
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
osc::Text once(Download &download, const std::string &url, unsigned long start, int *status, std::string *location)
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
    download.size = size > 0 ? static_cast<std::uint32_t>(size) : 0;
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

osc::Text download(Download *download, int *status)
{
    const unsigned long start = millis();
    std::string url = download->url;
    for (int hop = 0;; ++hop) {
        std::string location;
        *status = 0;
        const osc::Text error = once(*download, url, start, status, &location);
        if (!error.isEmpty() || *status < 300 || *status > 399 || (download->stop && download->stop()))
            return error;
        url = hop < MaxHops ? osc::release::next(url, location) : std::string();
        if (url.empty())
            return osc::onlineText(osc::Online::SentOn);
    }
}

Answer look(const std::string &address, const std::string &board, const std::function<bool()> &stop,
            osc::release::Offer *offer)
{
    Answer answer;
    answer.error = osc::release::addressError(address);
    if (!answer.error.isEmpty())
        return answer;
    osc::Bytes text;
    Download d;
    d.url = osc::release::description(address);
    d.stop = stop;
    d.take = [&text](std::uint8_t *data, std::size_t size) {
        text.append(reinterpret_cast<const char *>(data), std::min(size, osc::release::MaxDescription - text.size()));
        return text.size() < osc::release::MaxDescription;
    };
    answer.network = download(&d, &answer.status);
    const bool sentAway = answer.status / 100 == 3; // e.g. to a login page
    if ((!answer.network.isEmpty() && !sentAway) || (stop && stop()))
        return answer;
    if (answer.status != 200)
        text.clear(); // some servers say 403, not 404
    if (!osc::release::readOffer(text, board, room(), offer, &answer.error))
        return answer;
    if (offer->version > 0 && offer->size > 0) {
        answer.status = 200;
        return answer;
    }
    // Is the file there, how large is it
    d.url = address;
    d.take = [](std::uint8_t *, std::size_t) { return false; };
    answer.network = download(&d, &answer.status);
    if (offer->size == 0)
        offer->size = d.size;
    if (answer.network.isEmpty() && answer.status == 200 && (offer->size == 0 || offer->size > room()))
        answer.error = osc::onlineText(offer->size ? osc::Online::TooLarge : osc::Online::NoSize);
    return answer;
}

Answer install(const Firmware &firmware)
{
    Answer answer;
    Written written = Written::Yes;
    Sha256 hash;
    std::uint32_t all = firmware.offer.size, loaded = 0, skip = 0;
    bool fits = true, roomy = true;
    Begun began = Begun::Yes;
    Download d;
    d.url = firmware.address;
    d.stop = firmware.stop;
    d.limitS = 900;
    d.take = [&](std::uint8_t *data, std::size_t size) {
        if (loaded == 0) {
            all = d.size ? d.size : all;
            skip = isApp(data, size) ? 0 : AppStart;
            fits = all > skip && (firmware.offer.size == 0 || firmware.offer.size == all);
            began = fits ? begin(all - skip) : Begun::NoRoom;
            roomy = began == Begun::Yes;
        }
        fits = fits && size <= all - loaded;
        if (!fits || !roomy)
            return false;
        hash.add(data, size);
        // Whole pieces: none has both
        if (loaded >= skip)
            written = write(data, size);
        if (written != Written::Yes)
            return false;
        loaded += size;
        firmware.loaded(loaded, all);
        return true;
    };
    answer.network = download(&d, &answer.status);
    if (written == Written::WrongChip) {
        answer.error = osc::onlineText(osc::Online::NotUsable);
    } else if (written == Written::Failed) {
        answer.error = osc::onlineText(osc::Online::WriteFailed);
    } else if (fits && !roomy) {
        answer.error = osc::onlineText(began == Begun::NeedsReset ? osc::Online::NeedsReset : osc::Online::NoRoom);
    } else if (answer.network.isEmpty() && answer.status == 200 && !(firmware.stop && firmware.stop())) {
        const osc::Bytes &wanted = firmware.offer.sha256;
        const bool complete = fits && loaded > skip && loaded == all && (wanted.empty() || hash.result() == wanted);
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

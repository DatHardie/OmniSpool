#if defined(ARDUINO_ARCH_ESP32) || defined(ESP8266)
#include "OsuStation.h"

#if defined(OSU_STATION)
#include <OscOnline.h>

#if defined(ESP8266)
#include <ESP8266WiFi.h>
extern "C" {
#include <user_interface.h>
}
#else
#include <Preferences.h>
#include <WiFi.h>

#include "nvs.h"
#endif

#include <atomic>
#include <cstring>

namespace osu::station {

namespace {

using Kind = Result::Kind;
using osc::Online;

constexpr unsigned long JoinMs = 30000;

#if defined(ESP8266)
// In the settings area of the SDK
void read(std::string *ssid, std::string *password)
{
    station_config config = {};
    wifi_station_get_config_default(&config);
    const auto text = [](const std::uint8_t *data, std::size_t size) {
        const char *chars = reinterpret_cast<const char *>(data);
        return std::string(chars, strnlen(chars, size));
    };
    *ssid = text(config.ssid, sizeof config.ssid);
    *password = text(config.password, sizeof config.password);
}

void write(const std::string &ssid, const std::string &password)
{
    WiFi.persistent(true);
    if (ssid.empty()) {
        // Two copies in turns: overwrite both
        station_config other = {};
        other.ssid[0] = '-';
        wifi_station_set_config(&other);
        WiFi.disconnect(false, true);
    } else
        WiFi.begin(ssid.c_str(), password.c_str(), 0, nullptr, false);
    WiFi.persistent(false);
}
#else
constexpr const char *Space = "osu-wifi", *SsidKey = "ssid", *PasswordKey = "password";

void read(std::string *ssid, std::string *password)
{
    Preferences store;
    if (!store.begin(Space, true)) // fails before the first one
        return;
    *ssid = store.getString(SsidKey, "").c_str();
    *password = store.getString(PasswordKey, "").c_str();
    store.end();
}

void write(const std::string &ssid, const std::string &password)
{
    // Purge: old values do not stay readable
    nvs_handle_t nvs = 0;
    if (nvs_open(Space, NVS_READWRITE_PURGE, &nvs) != ESP_OK)
        return;
    nvs_erase_all(nvs);
    if (!ssid.empty()) {
        nvs_set_str(nvs, SsidKey, ssid.c_str());
        nvs_set_str(nvs, PasswordKey, password.c_str());
    }
    nvs_commit(nvs);
    nvs_close(nvs);
}
#endif

struct Radio
{
    Radio()
    {
        WiFi.persistent(false); // the core stores nothing by itself
        started = WiFi.mode(WIFI_STA);
    }
    ~Radio()
    {
        WiFi.disconnect(true);
        WiFi.mode(WIFI_OFF);
    }
    bool started;
};

Result wifi(Online what)
{
    return {Kind::Wifi, osc::onlineText(what)};
}

bool stopped(const Stop &stop)
{
    return stop && stop();
}

// Both cores try again by themselves; two losses are enough
std::atomic<int> g_losses{0}, g_reason{0};

void lost(int reason)
{
    if (reason == 8 || reason == 36) // left on purpose, between two tries
        return;
    g_reason = reason;
    g_losses = g_losses + 1; // only one writes
}

#if defined(ESP8266)
struct Losses
{
    Losses() { g_losses = 0; }
    WiFiEventHandler handler =
        WiFi.onStationModeDisconnected([](const WiFiEventStationModeDisconnected &e) { lost(e.reason); });
};
#else
struct Losses
{
    Losses() { g_losses = 0; }
    ~Losses() { WiFi.removeEvent(id); }
    network_event_handle_t id = WiFi.onEvent(
        [](arduino_event_id_t, arduino_event_info_t info) { lost(info.wifi_sta_disconnected.reason); },
        ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
};
#endif

Result join(const Radio &radio, const std::string &ssid, const std::string &password, const Stop &stop)
{
    if (!radio.started)
        return wifi(Online::NotStarted);
    const Losses losses;
    WiFi.begin(ssid.c_str(), password.empty() ? nullptr : password.c_str());
    for (const unsigned long start = millis(); WiFi.status() != WL_CONNECTED; delay(50)) {
        if (stopped(stop))
            return {Kind::Stopped, {}};
        const bool late = millis() - start >= JoinMs;
        const Online what = osc::wifiIssue(g_reason);
        // Another protection is no matter of luck
        if (g_losses < (what == Online::OtherProtection ? 1 : 2) && !late)
            continue;
        if (g_losses == 0)
            return wifi(Online::NoAddress);
        return {Kind::Wifi, what == Online::Refused ? osc::onlineText(what).arg(g_reason.load()) : osc::onlineText(what)};
    }
    return {};
}

Result joinStored(const Radio &radio, const Stop &stop)
{
    std::string ssid, password;
    read(&ssid, &password);
    const Result result = ssid.empty() ? wifi(Online::NotConnected) : join(radio, ssid, password, stop);
    osc::wipe(&password);
    return result;
}

// TLS needs more stack than loop() has
void withStack(Result *result, const std::function<void()> &work)
{
#if defined(ESP8266)
    (void)result;
    work(); // BearSSL brings its own
#else
    struct Job
    {
        const std::function<void()> &work;
        TaskHandle_t caller;
    } job = {work, xTaskGetCurrentTaskHandle()};
    const auto run = [](void *data) {
        const Job *job = static_cast<Job *>(data);
        job->work();
        xTaskNotifyGive(job->caller);
        vTaskDelete(nullptr);
    };
    if (xTaskCreate(run, "update", StackBytes, &job, 1, nullptr) == pdPASS)
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    else
        *result = {Kind::Download, osc::onlineText(Online::NoReleases).arg(osc::onlineText(Online::NoMemory))};
#endif
}

Result told(const Answer &answer, bool firmware, const Stop &stop)
{
    if (stopped(stop))
        return {Kind::Stopped, {}};
    if (!answer.error.isEmpty())
        return {Kind::Update, answer.error};
    const osc::Text text = osc::release::answerError(firmware, answer.status, answer.network);
    return {text.isEmpty() ? Kind::Good : answer.status == 404 ? Kind::Update : Kind::Download, text};
}

Result lookNow(const Stop &stop, osc::release::Offer *offer)
{
    osc::Bytes file;
    const Answer answer = loadDescription(osc::release::description(server(), board()), stop, &file);
    Result result = told(answer, false, stop);
    if (result.kind == Kind::Good && !osc::release::readOffer(file, board(), room(), isGenuine, offer, &result.text))
        result.kind = Kind::Update;
    return result;
}

} // namespace

const char *board()
{
#if defined(ESP8266)
    return "esp8266_d1mini";
#else
    return CONFIG_IDF_TARGET;
#endif
}

std::string network()
{
    std::string ssid, password;
    read(&ssid, &password);
    osc::wipe(&password);
    return ssid;
}

Result store(const std::string &ssid, const std::string &password, const Stop &stop, std::string *address)
{
    const osc::Text error = osc::wifiEntryError(ssid, password);
    if (!error.isEmpty())
        return {Kind::Wifi, error};
    const Radio radio;
    const Result result = join(radio, ssid, password, stop);
    if (result.kind != Kind::Good)
        return result;
    *address = WiFi.localIP().toString().c_str();
    write(ssid, password);
    return result;
}

void forget()
{
#if defined(ESP8266)
    const Radio radio; // the SDK stores only in station mode
#endif
    write({}, {});
}

Result look(const Stop &stop, osc::release::Offer *offer)
{
    const Radio radio;
    Result result = joinStored(radio, stop);
    if (result.kind == Kind::Good)
        withStack(&result, [&] { result = lookNow(stop, offer); });
    return result;
}

Result load(int running, const Stop &stop, const std::function<void(std::uint32_t bytes, std::uint32_t all)> &loaded,
            osc::release::Offer *offer)
{
    const Radio radio;
    Result result = joinStored(radio, stop);
    if (result.kind != Kind::Good)
        return result;
    withStack(&result, [&] {
        result = lookNow(stop, offer);
        if (result.kind != Kind::Good || offer->version <= running)
            return;
        Firmware firmware;
        firmware.url = osc::release::firmware(server(), board());
        firmware.size = offer->size;
        firmware.sha256 = offer->sha256;
        firmware.stop = stop;
        firmware.loaded = [&](std::uint32_t bytes) { loaded(bytes, offer->size); };
        bool kept = false; // too late to give up
        firmware.keep = [&] { return kept = !stopped(stop); };
        const Answer answer = install(firmware);
        if (!kept || !answer.error.isEmpty())
            result = told(answer, true, stop);
    });
    return result;
}

} // namespace osu::station
#endif
#endif

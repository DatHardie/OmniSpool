#if defined(ARDUINO_ARCH_ESP32) || defined(ESP8266)
#include "OsuStation.h"

#if defined(OSU_STATION)
#include "OsuNet.h"

#include <OscOnline.h>

#if defined(ESP8266)
#include <ESP8266WiFi.h>
#else
#include <WiFi.h>
#endif

#include <algorithm>
#include <atomic>

namespace osu::station {

namespace {

using Kind = Result::Kind;
using osc::Online;

constexpr unsigned long JoinMs = 30000;
// Between two tries; the first one needs an address, too
constexpr unsigned long FirstPauseMs = 15000, LastPauseMs = 60000;

bool g_wanted = false; // a network is stored
unsigned long g_triedMs = 0, g_pauseMs = FirstPauseMs;

bool start()
{
    WiFi.persistent(false); // the core stores nothing by itself
#if defined(ESP8266)
    WiFi.hostname(net::name().c_str());
#else
    WiFi.setHostname(net::name().c_str());
#endif
    const bool started = WiFi.mode(WIFI_STA);
    // Tries of the core end with some reasons
    WiFi.setAutoReconnect(false);
#if defined(ESP8266)
    WiFi.setSleepMode(WIFI_NONE_SLEEP);
#else
    WiFi.setSleep(false); // else every answer takes 0.1 s
#endif
    return started;
}

void connect(const std::string &ssid, const std::string &password)
{
    WiFi.disconnect();
    WiFi.begin(ssid.c_str(), password.empty() ? nullptr : password.c_str());
    g_triedMs = millis();
}

void connectStored()
{
    const Stored stored = load();
    if (!stored.ssid.empty() && start())
        connect(stored.ssid, stored.password);
}

Result wifi(Online what)
{
    return {Kind::Wifi, osc::onlineText(what)};
}

bool stopped(const Stop &stop)
{
    return stop && stop();
}

// The second loss tells the reason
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

Result join(const std::string &ssid, const std::string &password, const Stop &stop)
{
    if (!start())
        return wifi(Online::NotStarted);
    WiFi.disconnect();
    const Losses losses;
    connect(ssid, password);
    bool again = false;
    for (const unsigned long begun = millis(); !WiFi.isConnected(); delay(50)) {
        if (stopped(stop))
            return {Kind::Stopped, {}};
        const bool late = millis() - begun >= JoinMs;
        const Online what = osc::wifiIssue(g_reason);
        // Another protection is no matter of luck
        if (g_losses < (what == Online::OtherProtection ? 1 : 2) && !late) {
            if (g_losses == 1 && !again)
                connect(ssid, password);
            again = again || g_losses == 1;
            continue;
        }
        if (g_losses == 0)
            return wifi(Online::NoAddress);
        return {Kind::Wifi, what == Online::Refused ? osc::onlineText(what).arg(g_reason.load()) : osc::onlineText(what)};
    }
    return {};
}

Result joinStored(const Stop &stop)
{
#if defined(ESP8266)
    // TLS needs the memory; tick() starts it again
    if (!net::lineBuffer())
        net::end();
#endif
    if (isJoined())
        return {};
    const Stored stored = load();
    return stored.ssid.empty() ? wifi(Online::NotConnected) : join(stored.ssid, stored.password, stop);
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
        *result = {Kind::Download, osc::onlineText(Online::NoServer).arg(osc::onlineText(Online::NoMemory))};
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

// Id of its firmware
const char *board()
{
#if defined(ESP8266)
    return "esp8266_d1mini";
#else
    return CONFIG_IDF_TARGET;
#endif
}

std::string addressOr(const std::string &address)
{
    return address.empty() ? osc::release::latest(board()) : address;
}

} // namespace

void begin()
{
    g_wanted = !network().empty();
    if (g_wanted)
        connectStored();
}

void tick()
{
    if (!g_wanted)
        return;
    if (isJoined()) {
        // After a loss the next try comes soon
        g_triedMs = millis() - FirstPauseMs + 2000;
        g_pauseMs = FirstPauseMs;
        return;
    }
    if (millis() - g_triedMs < g_pauseMs)
        return;
    connectStored();
    g_pauseMs = std::min(g_pauseMs * 2, LastPauseMs);
}

bool isJoined()
{
    return g_wanted && WiFi.isConnected(); // status() misses some losses
}

std::string address()
{
    return isJoined() ? std::string(WiFi.localIP().toString().c_str()) : std::string();
}

std::string network()
{
    return load().ssid;
}

Result store(const std::string &ssid, const std::string &password, const Stop &stop)
{
    const osc::Text error = osc::wifiEntryError(ssid, password);
    if (!error.isEmpty())
        return {Kind::Wifi, error};
    net::end(); // it announces the new address later
    Result result = join(ssid, password, stop);
    if (result.kind == Kind::Good) {
        Stored stored = load();
        stored.ssid = ssid;
        stored.password = password;
        if (!save(stored))
            result = wifi(Online::NotSaved);
    }
    if (result.kind == Kind::Good) {
        g_wanted = true;
        return result;
    }
    WiFi.disconnect();
    begin();
    if (!g_wanted)
        WiFi.mode(WIFI_OFF);
    return result;
}

void forget()
{
    net::end();
    save({}); // the access password, too
    net::protect({});
    g_wanted = false;
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
}

Result look(const std::string &address, const Stop &stop, osc::release::Offer *offer)
{
    Result result = joinStored(stop);
    if (result.kind == Kind::Good)
        withStack(&result, [&] { result = told(osu::look(addressOr(address), board(), stop, offer), false, stop); });
    return result;
}

Result install(const std::string &address, int version, const Stop &stop,
            const std::function<void(std::uint32_t bytes, std::uint32_t all)> &loaded, osc::release::Offer *offer)
{
    Result result = joinStored(stop);
    if (result.kind != Kind::Good)
        return result;
    withStack(&result, [&] {
        Firmware firmware;
        firmware.address = addressOr(address);
        result = told(osu::look(firmware.address, board(), stop, offer), false, stop);
        if (result.kind != Kind::Good)
            return;
        if (version > 0 && offer->version != version) {
            result = {Kind::Update, osc::onlineText(Online::OtherVersion)};
            return;
        }
        firmware.offer = *offer;
        firmware.stop = stop;
        firmware.loaded = loaded;
        bool kept = false; // too late to give up
        firmware.keep = [&] { return kept = !stopped(stop); };
        const Answer answer = osu::install(firmware);
        if (!kept || !answer.error.isEmpty())
            result = told(answer, true, stop);
    });
    return result;
}

} // namespace osu::station
#endif
#endif

#if defined(ARDUINO_ARCH_ESP32)
#include "OsdRadio.h"

#include <cstdio>
#include <cstring>

#include "esp_event.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

namespace osd {

namespace {

constexpr std::uint8_t MaxFound = 60;

struct Message // copied by the queue
{
    Radio::Event::Kind kind;
    int reason;
    char address[16];
};

QueueHandle_t g_events = nullptr;
esp_netif_t *g_netif = nullptr;

// In the event task: only pass it on
void onEvent(void *, esp_event_base_t base, std::int32_t id, void *data)
{
    using Kind = Radio::Event::Kind;
    Message m = {};
    if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        m.kind = Kind::Address;
        esp_ip4addr_ntoa(&static_cast<ip_event_got_ip_t *>(data)->ip_info.ip, m.address, sizeof m.address);
    } else if (base == IP_EVENT && id == IP_EVENT_STA_LOST_IP) {
        m.kind = Kind::AddressLost;
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_CONNECTED) {
        m.kind = Kind::Joined;
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        m.kind = Kind::Lost;
        m.reason = static_cast<wifi_event_sta_disconnected_t *>(data)->reason;
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_SCAN_DONE) {
        m.kind = static_cast<wifi_event_sta_scan_done_t *>(data)->status == 0 ? Kind::Found : Kind::SearchFailed;
    } else {
        return;
    }
    xQueueSend(g_events, &m, 0);
}

bool prepare()
{
    if (!g_events)
        g_events = xQueueCreate(16, sizeof(Message));
    if (!g_events || esp_netif_init() != ESP_OK)
        return false;
    const esp_err_t loop = esp_event_loop_create_default();
    if (loop != ESP_OK && loop != ESP_ERR_INVALID_STATE) // there is one
        return false;
    if (!g_netif)
        g_netif = esp_netif_create_default_wifi_sta();
    std::uint8_t mac[6] = {};
    char name[24];
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    snprintf(name, sizeof name, "omnispool-%02x%02x%02x", mac[3], mac[4], mac[5]);
    esp_netif_set_hostname(g_netif, name);
    wifi_init_config_t config = WIFI_INIT_CONFIG_DEFAULT();
    config.nvs_enable = 0; // no password in the flash
    if (esp_wifi_init(&config) != ESP_OK)
        return false;
    return esp_wifi_set_storage(WIFI_STORAGE_RAM) == ESP_OK
        && esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, onEvent, nullptr) == ESP_OK
        && esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, onEvent, nullptr) == ESP_OK
        && esp_event_handler_register(IP_EVENT, IP_EVENT_STA_LOST_IP, onEvent, nullptr) == ESP_OK
        && esp_wifi_set_mode(WIFI_MODE_STA) == ESP_OK && esp_wifi_start() == ESP_OK;
}

bool start()
{
    static bool started = false;
    if (!started) {
        started = prepare();
        if (!started) {
            esp_event_handler_unregister(WIFI_EVENT, ESP_EVENT_ANY_ID, onEvent);
            esp_event_handler_unregister(IP_EVENT, IP_EVENT_STA_GOT_IP, onEvent);
            esp_event_handler_unregister(IP_EVENT, IP_EVENT_STA_LOST_IP, onEvent);
            esp_wifi_deinit();
        }
    }
    return started;
}

bool search()
{
    wifi_scan_config_t config = {};
    config.max_scan_ap_num = MaxFound;
    return esp_wifi_scan_start(&config, false) == ESP_OK;
}

// Empty: open; null: this device cannot join it
const char *protectionName(wifi_auth_mode_t mode)
{
    switch (mode) {
    case WIFI_AUTH_OPEN:
        return "";
    case WIFI_AUTH_WPA2_PSK:
    case WIFI_AUTH_WPA_WPA2_PSK:
        return "WPA2";
    case WIFI_AUTH_WPA3_PSK:
        return "WPA3";
    case WIFI_AUTH_WPA2_WPA3_PSK:
        return "WPA2/WPA3";
    default:
        return nullptr;
    }
}

std::vector<Network> found()
{
    std::vector<Network> networks;
    std::uint16_t count = 0;
    wifi_ap_record_t record;
    esp_wifi_scan_get_ap_num(&count);
    for (; count > 0 && esp_wifi_scan_get_ap_record(&record) == ESP_OK; --count) {
        if (const char *protection = protectionName(record.authmode))
            networks.push_back({reinterpret_cast<const char *>(record.ssid), protection, record.rssi});
    }
    esp_wifi_clear_ap_list();
    return networks;
}

bool rejoin()
{
    return esp_wifi_connect() == ESP_OK;
}

bool join(const std::string &ssid, const std::string &password)
{
    static wifi_config_t config; // not on the stack: core dumps
    config = {};
    if (ssid.size() > sizeof config.sta.ssid || password.size() >= sizeof config.sta.password)
        return false;
    memcpy(config.sta.ssid, ssid.data(), ssid.size());
    memcpy(config.sta.password, password.data(), password.size());
    config.sta.threshold.authmode = password.empty() ? WIFI_AUTH_OPEN : WIFI_AUTH_WPA2_PSK;
    config.sta.sae_pwe_h2e = WPA3_SAE_PWE_BOTH;
    config.sta.scan_method = WIFI_ALL_CHANNEL_SCAN; // strongest one
    const bool set = esp_wifi_set_config(WIFI_IF_STA, &config) == ESP_OK;
    volatile std::uint8_t *bytes = config.sta.password;
    for (std::size_t i = 0; i < sizeof config.sta.password; ++i)
        bytes[i] = 0;
    return set && rejoin();
}

void leave()
{
    esp_wifi_disconnect();
}

bool next(Radio::Event *event)
{
    Message m;
    if (!g_events || xQueueReceive(g_events, &m, 0) != pdTRUE)
        return false;
    *event = {m.kind, m.reason, m.address};
    return true;
}

} // namespace

Radio wifiRadio()
{
    return {start, search, found, join, rejoin, leave, next};
}

} // namespace osd

// lwIP and esp_netif bring PPP code with other licenses.
// Nothing here uses PPP: these keep it out.
extern "C" {
int ppp_init() { return 0; }
void *esp_netif_new_ppp(void *, const void *) { return nullptr; }
esp_err_t esp_netif_start_ppp(void *) { return ESP_ERR_NOT_SUPPORTED; }
esp_err_t esp_netif_stop_ppp(void *) { return ESP_ERR_NOT_SUPPORTED; }
void esp_netif_destroy_ppp(void *) {}
void esp_netif_ppp_set_default_netif(void *) {}
esp_err_t esp_netif_lwip_ppp_input(void *, void *, std::size_t, void *) { return ESP_ERR_NOT_SUPPORTED; }
esp_err_t esp_netif_ppp_set_auth_internal(void *, int, const char *, const char *) { return ESP_ERR_NOT_SUPPORTED; }
} // extern "C"
#endif

#if defined(ARDUINO_ARCH_ESP32)
#include "OsuStation.h"

// lwIP and esp_netif bring PPP code with other licenses.
// Nothing here uses PPP: these keep it out.
#if defined(OSU_STATION) || defined(OMNISPOOL_BOARD_ES3C40P)
#include <cstddef>

#include "esp_err.h"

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
#endif

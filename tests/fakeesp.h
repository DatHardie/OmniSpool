#ifndef FAKEESP_H
#define FAKEESP_H

// What OmniSpoolDevice/src/port uses of the ESP32 core
// Names and values: Arduino core 4.0.0, ESP-IDF
// CMakeLists.txt makes a header of each name

#include <sys/stat.h>
#include <sys/time.h>
#include <sys/types.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#define CONFIG_SOC_WIFI_SUPPORTED 1
#define CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL 4096

using esp_err_t = int;
constexpr esp_err_t ESP_OK = 0, ESP_FAIL = -1, ESP_ERR_INVALID_STATE = 0x103, ESP_ERR_NOT_FOUND = 0x105,
                    ESP_ERR_TIMEOUT = 0x107;

// ---- FreeRTOS: threads, one tick is 1 ms

using BaseType_t = int;
using UBaseType_t = unsigned;
using TickType_t = std::uint32_t;
constexpr BaseType_t pdTRUE = 1, pdFALSE = 0, pdPASS = 1, pdFAIL = 0;
constexpr TickType_t portMAX_DELAY = 0xFFFFFFFF;
constexpr TickType_t pdMS_TO_TICKS(std::uint32_t ms) { return ms; }

struct FakeTask;
struct FakeSemaphore;
struct FakeStream;
struct FakeQueue;
using TaskHandle_t = FakeTask *;
using SemaphoreHandle_t = FakeSemaphore *;
using StreamBufferHandle_t = FakeStream *;
using QueueHandle_t = FakeQueue *;

BaseType_t xTaskCreatePinnedToCore(void (*run)(void *), const char *name, std::uint32_t stack, void *data,
                                   UBaseType_t priority, TaskHandle_t *task, BaseType_t core);
BaseType_t xTaskCreatePinnedToCoreWithCaps(void (*run)(void *), const char *name, std::uint32_t stack, void *data,
                                           UBaseType_t priority, TaskHandle_t *task, BaseType_t core, UBaseType_t caps);
void vTaskDelete(TaskHandle_t task); // itself, as its last call
void vTaskDeleteWithCaps(TaskHandle_t task);
void vTaskDelay(TickType_t ticks);
std::uint32_t ulTaskNotifyTake(BaseType_t clear, TickType_t ticks);
void xTaskNotifyGive(TaskHandle_t task);
UBaseType_t uxTaskGetStackHighWaterMark(TaskHandle_t task);
UBaseType_t uxTaskPriorityGet(TaskHandle_t task);
void vTaskPrioritySet(TaskHandle_t task, UBaseType_t priority);

SemaphoreHandle_t xSemaphoreCreateBinary();
BaseType_t xSemaphoreTake(SemaphoreHandle_t semaphore, TickType_t ticks);
BaseType_t xSemaphoreGive(SemaphoreHandle_t semaphore);

StreamBufferHandle_t xStreamBufferCreate(std::size_t size, std::size_t trigger);
std::size_t xStreamBufferBytesAvailable(StreamBufferHandle_t stream);
std::size_t xStreamBufferSpacesAvailable(StreamBufferHandle_t stream);
std::size_t xStreamBufferReceive(StreamBufferHandle_t stream, void *data, std::size_t size, TickType_t ticks);
std::size_t xStreamBufferSend(StreamBufferHandle_t stream, const void *data, std::size_t size, TickType_t ticks);

QueueHandle_t xQueueCreate(UBaseType_t length, UBaseType_t itemSize);
BaseType_t xQueueSend(QueueHandle_t queue, const void *item, TickType_t ticks);
BaseType_t xQueueReceive(QueueHandle_t queue, void *item, TickType_t ticks);

struct portMUX_TYPE
{
    std::mutex mutex;
};
#define portMUX_INITIALIZER_UNLOCKED {}
inline void portENTER_CRITICAL(portMUX_TYPE *mux) { mux->mutex.lock(); }
inline void portEXIT_CRITICAL(portMUX_TYPE *mux) { mux->mutex.unlock(); }

// ---- Arduino

std::uint32_t millis();
std::uint32_t micros();
void delay(std::uint32_t ms);
constexpr int OUTPUT = 3, HIGH = 1, LOW = 0;
void pinMode(int pin, int mode);
void digitalWrite(int pin, int level);
bool ledcAttach(std::uint8_t pin, std::uint32_t hz, std::uint8_t bits);
bool ledcWrite(std::uint8_t pin, std::uint32_t duty);

class Print
{
public:
    virtual ~Print() = default;
    virtual std::size_t write(std::uint8_t byte) = 0;
    virtual std::size_t write(const std::uint8_t *data, std::size_t size);
    std::size_t print(const char *text);
    std::size_t print(char c) { return write(static_cast<std::uint8_t>(c)); }
    std::size_t println(const char *text) { return print(text) + print("\r\n"); }
    virtual void flush() {}
};
class Stream : public Print
{
public:
    virtual int available() = 0;
    virtual int read() = 0;
    virtual int peek() = 0;
};

// NVS name spaces, by the first name
class Preferences
{
public:
    bool begin(const char *space, bool readOnly);
    void end();
    bool isKey(const char *key);
    bool remove(const char *key);
    std::size_t putBool(const char *key, bool value) { return putUInt(key, value); }
    bool getBool(const char *key, bool fallback) { return getUInt(key, fallback) != 0; }
    std::size_t putUInt(const char *key, std::uint32_t value);
    std::uint32_t getUInt(const char *key, std::uint32_t fallback);
    std::size_t putString(const char *key, const char *value);
    std::string getString(const char *key, const char *fallback);
    std::size_t putBytes(const char *key, const void *data, std::size_t size);
    std::size_t getBytesLength(const char *key);
    std::size_t getBytes(const char *key, void *data, std::size_t size);

private:
    std::string m_space;
    bool m_readOnly = true;
};

// ---- System

std::int64_t esp_timer_get_time();
void esp_restart();
void esp_fill_random(void *data, std::size_t size);
std::uint32_t esp_rom_crc32_le(std::uint32_t crc, const std::uint8_t *data, std::uint32_t size);
constexpr int ESP_LOG_NONE = 0;
inline void esp_log_level_set(const char *, int) {}
esp_err_t esp_core_dump_image_check();
esp_err_t esp_core_dump_image_erase();
struct esp_task_wdt_config_t
{
    std::uint32_t timeout_ms;
    std::uint32_t idle_core_mask;
    bool trigger_panic;
};
esp_err_t esp_task_wdt_reconfigure(const esp_task_wdt_config_t *config);

constexpr std::uint32_t MALLOC_CAP_8BIT = 4, MALLOC_CAP_DMA = 8, MALLOC_CAP_SPIRAM = 1024, MALLOC_CAP_INTERNAL = 2048;
void *heap_caps_malloc(std::size_t size, std::uint32_t caps);
void *heap_caps_malloc_prefer(std::size_t size, std::size_t count, ...);
void *heap_caps_calloc_prefer(std::size_t n, std::size_t size, std::size_t count, ...);
void *heap_caps_realloc_prefer(void *old, std::size_t size, std::size_t count, ...);
void heap_caps_free(void *memory);
void heap_caps_malloc_extmem_enable(std::size_t limit);
std::size_t heap_caps_get_free_size(std::uint32_t caps);
std::size_t heap_caps_get_largest_free_block(std::uint32_t caps);
inline std::size_t heap_caps_get_minimum_free_size(std::uint32_t) { return 40000; }

struct esp_partition_t
{
    char label[17];
};
enum esp_partition_type_t { ESP_PARTITION_TYPE_DATA = 1 };
enum esp_partition_subtype_t { ESP_PARTITION_SUBTYPE_DATA_SPIFFS = 0x82 };
enum esp_ota_img_states_t : unsigned {
    ESP_OTA_IMG_PENDING_VERIFY = 1,
    ESP_OTA_IMG_VALID = 2,
    ESP_OTA_IMG_UNDEFINED = 0xFFFFFFFF
};
const esp_partition_t *esp_partition_find_first(esp_partition_type_t type, esp_partition_subtype_t subtype, const char *label);
esp_err_t esp_partition_read_raw(const esp_partition_t *partition, std::size_t from, void *data, std::size_t size);
const esp_partition_t *esp_ota_get_running_partition();
const esp_partition_t *esp_ota_get_last_invalid_partition();
esp_err_t esp_ota_get_state_partition(const esp_partition_t *partition, esp_ota_img_states_t *state);

// ---- NVS

using nvs_handle_t = std::uint32_t;
enum nvs_open_mode_t { NVS_READONLY, NVS_READWRITE, NVS_READWRITE_PURGE };
constexpr esp_err_t ESP_ERR_NVS_NOT_FOUND = 0x1102, ESP_ERR_NVS_NOT_ENOUGH_SPACE = 0x1105;
esp_err_t nvs_open(const char *space, nvs_open_mode_t mode, nvs_handle_t *handle);
void nvs_close(nvs_handle_t handle);
esp_err_t nvs_get_blob(nvs_handle_t handle, const char *key, void *data, std::size_t *size);
esp_err_t nvs_set_blob(nvs_handle_t handle, const char *key, const void *data, std::size_t size);
esp_err_t nvs_erase_key(nvs_handle_t handle, const char *key);
esp_err_t nvs_commit(nvs_handle_t handle);

// ---- Pins and buses

enum gpio_num_t : int { GPIO_NUM_4 = 4, GPIO_NUM_5 = 5, GPIO_NUM_7 = 7, GPIO_NUM_8 = 8, GPIO_NUM_38 = 38, GPIO_NUM_39, GPIO_NUM_40,
                  GPIO_NUM_41, GPIO_NUM_47 = 47, GPIO_NUM_48 };

struct FakeBus;
struct FakeChip;
using i2c_master_bus_handle_t = FakeBus *;
using i2c_master_dev_handle_t = FakeChip *;
enum i2c_addr_bit_len_t { I2C_ADDR_BIT_LEN_7 };
struct i2c_device_config_t
{
    i2c_addr_bit_len_t dev_addr_length;
    std::uint16_t device_address;
    std::uint32_t scl_speed_hz;
};
void *i2cBusHandle(std::uint8_t number);
esp_err_t i2c_master_probe(i2c_master_bus_handle_t bus, std::uint16_t address, int timeoutMs);
esp_err_t i2c_master_bus_add_device(i2c_master_bus_handle_t bus, const i2c_device_config_t *config,
                                    i2c_master_dev_handle_t *device);
esp_err_t i2c_master_bus_rm_device(i2c_master_dev_handle_t device);
esp_err_t i2c_master_transmit(i2c_master_dev_handle_t device, const std::uint8_t *data, std::size_t size, int timeoutMs);
esp_err_t i2c_master_transmit_receive(i2c_master_dev_handle_t device, const std::uint8_t *data, std::size_t size,
                                      std::uint8_t *answer, std::size_t answerSize, int timeoutMs);

struct FakeSound;
using i2s_chan_handle_t = FakeSound *;
enum { I2S_NUM_AUTO = -1, I2S_ROLE_MASTER = 0, I2S_DATA_BIT_WIDTH_16BIT = 16, I2S_SLOT_MODE_MONO = 1, I2S_STD_SLOT_BOTH = 3 };
constexpr gpio_num_t I2S_GPIO_UNUSED = static_cast<gpio_num_t>(-1);
struct i2s_chan_config_t
{
    int id, role;
    bool auto_clear_after_cb;
};
struct i2s_std_config_t
{
    struct { std::uint32_t sample_rate_hz; } clk_cfg;
    struct { int data_bit_width, slot_mode, slot_mask; } slot_cfg;
    struct { gpio_num_t mclk, bclk, ws, dout, din; } gpio_cfg;
};
#define I2S_CHANNEL_DEFAULT_CONFIG(number, role) {number, role, false}
#define I2S_STD_CLK_DEFAULT_CONFIG(rate) {static_cast<std::uint32_t>(rate)}
#define I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(bits, mode) {bits, mode, 0}
esp_err_t i2s_new_channel(const i2s_chan_config_t *config, i2s_chan_handle_t *out, i2s_chan_handle_t *in);
esp_err_t i2s_del_channel(i2s_chan_handle_t channel);
esp_err_t i2s_channel_init_std_mode(i2s_chan_handle_t channel, const i2s_std_config_t *config);
esp_err_t i2s_channel_enable(i2s_chan_handle_t channel);
esp_err_t i2s_channel_disable(i2s_chan_handle_t channel);
esp_err_t i2s_channel_write(i2s_chan_handle_t channel, const void *data, std::size_t size, std::size_t *written,
                            std::uint32_t timeoutMs);

enum { SPI2_HOST = 1, SPI_DMA_CH_AUTO = 3 };
struct spi_bus_config_t
{
    int mosi_io_num, miso_io_num, sclk_io_num, quadwp_io_num, quadhd_io_num, max_transfer_sz;
};
esp_err_t spi_bus_initialize(int host, const spi_bus_config_t *config, int dma);
struct FakeLcd;
using esp_lcd_panel_io_handle_t = FakeLcd *;
using esp_lcd_spi_bus_handle_t = int;
struct esp_lcd_panel_io_event_data_t
{
};
struct esp_lcd_panel_io_spi_config_t
{
    gpio_num_t cs_gpio_num, dc_gpio_num;
    int spi_mode;
    unsigned pclk_hz;
    std::size_t trans_queue_depth;
    bool (*on_color_trans_done)(esp_lcd_panel_io_handle_t, esp_lcd_panel_io_event_data_t *, void *);
    void *user_ctx;
    int lcd_cmd_bits, lcd_param_bits;
};
esp_err_t esp_lcd_new_panel_io_spi(esp_lcd_spi_bus_handle_t bus, const esp_lcd_panel_io_spi_config_t *config,
                                   esp_lcd_panel_io_handle_t *io);
esp_err_t esp_lcd_panel_io_tx_param(esp_lcd_panel_io_handle_t io, int command, const void *data, std::size_t size);
esp_err_t esp_lcd_panel_io_tx_color(esp_lcd_panel_io_handle_t io, int command, const void *data, std::size_t size);

// ---- microSD card, files in FakeEsp::sdDir

struct sdmmc_card_t;
struct sdmmc_host_t
{
    int slot;
};
struct sdmmc_slot_config_t
{
    gpio_num_t clk, cmd, d0, d1, d2, d3;
    std::uint8_t width;
};
struct esp_vfs_fat_mount_config_t
{
    bool format_if_mount_failed;
    int max_files;
    std::size_t allocation_unit_size;
};
#define SDMMC_HOST_DEFAULT() {1}
#define SDMMC_SLOT_CONFIG_DEFAULT() {}
#define VFS_FAT_MOUNT_DEFAULT_CONFIG() {false, 5, 0}
esp_err_t sdmmc_get_status(sdmmc_card_t *card);
esp_err_t esp_vfs_fat_sdmmc_mount(const char *root, const sdmmc_host_t *host, const void *slot,
                                  const esp_vfs_fat_mount_config_t *config, sdmmc_card_t **card);
esp_err_t esp_vfs_fat_sdcard_unmount(const char *root, sdmmc_card_t *card);
esp_err_t esp_vfs_fat_sdcard_format_cfg(const char *root, sdmmc_card_t *card, esp_vfs_fat_mount_config_t *config);

// ---- Wi-Fi

using esp_event_base_t = const char *;
extern const esp_event_base_t WIFI_EVENT, IP_EVENT;
enum { WIFI_EVENT_SCAN_DONE = 1, WIFI_EVENT_STA_CONNECTED = 4, WIFI_EVENT_STA_DISCONNECTED = 5 };
enum { IP_EVENT_STA_GOT_IP = 0, IP_EVENT_STA_LOST_IP = 1 };
constexpr std::int32_t ESP_EVENT_ANY_ID = -1;
using esp_event_handler_t = void (*)(void *data, esp_event_base_t base, std::int32_t id, void *event);
esp_err_t esp_event_loop_create_default();
esp_err_t esp_event_handler_register(esp_event_base_t base, std::int32_t id, esp_event_handler_t handler, void *data);
esp_err_t esp_event_handler_unregister(esp_event_base_t base, std::int32_t id, esp_event_handler_t handler);

struct esp_netif_t;
struct esp_ip4_addr_t
{
    std::uint32_t addr; // network byte order
};
struct esp_netif_ip_info_t
{
    esp_ip4_addr_t ip;
};
struct ip_event_got_ip_t
{
    esp_netif_ip_info_t ip_info;
};
esp_err_t esp_netif_init();
esp_netif_t *esp_netif_create_default_wifi_sta();
esp_err_t esp_netif_set_hostname(esp_netif_t *netif, const char *name);
char *esp_ip4addr_ntoa(const esp_ip4_addr_t *address, char *text, int size);

enum wifi_auth_mode_t { WIFI_AUTH_OPEN, WIFI_AUTH_WEP, WIFI_AUTH_WPA_PSK, WIFI_AUTH_WPA2_PSK, WIFI_AUTH_WPA_WPA2_PSK,
                        WIFI_AUTH_ENTERPRISE, WIFI_AUTH_WPA3_PSK, WIFI_AUTH_WPA2_WPA3_PSK };
enum wifi_second_chan_t { WIFI_SECOND_CHAN_NONE };
enum wifi_ps_type_t { WIFI_PS_NONE, WIFI_PS_MIN_MODEM };
enum { WIFI_STORAGE_RAM = 1, WIFI_MODE_STA = 1, WIFI_IF_STA = 0, WPA3_SAE_PWE_BOTH = 3, WIFI_ALL_CHANNEL_SCAN = 1 };
struct wifi_init_config_t
{
    int nvs_enable;
};
#define WIFI_INIT_CONFIG_DEFAULT() {1}
struct wifi_config_t
{
    struct
    {
        std::uint8_t ssid[32], password[64];
        int scan_method;
        struct { wifi_auth_mode_t authmode; } threshold;
        int sae_pwe_h2e;
    } sta;
};
struct wifi_scan_config_t
{
    std::uint8_t max_scan_ap_num;
};
struct wifi_ap_record_t
{
    std::uint8_t ssid[33];
    std::int8_t rssi;
    wifi_auth_mode_t authmode;
};
struct wifi_event_sta_disconnected_t
{
    std::uint8_t reason;
};
struct wifi_event_sta_scan_done_t
{
    std::uint32_t status; // 0: good
};
esp_err_t esp_wifi_init(const wifi_init_config_t *config);
esp_err_t esp_wifi_deinit();
esp_err_t esp_wifi_set_storage(int storage);
esp_err_t esp_wifi_set_mode(int mode);
esp_err_t esp_wifi_start();
esp_err_t esp_wifi_set_ps(wifi_ps_type_t type);
esp_err_t esp_wifi_get_channel(std::uint8_t *channel, wifi_second_chan_t *second);
esp_err_t esp_wifi_scan_start(const wifi_scan_config_t *config, bool block);
esp_err_t esp_wifi_scan_get_ap_num(std::uint16_t *count);
esp_err_t esp_wifi_scan_get_ap_record(wifi_ap_record_t *record);
esp_err_t esp_wifi_clear_ap_list();
esp_err_t esp_wifi_set_config(int interface, const wifi_config_t *config);
esp_err_t esp_wifi_connect();
esp_err_t esp_wifi_disconnect();

// ---- HTTP client and TLS

int mbedtls_platform_set_calloc_free(void *(*allocate)(std::size_t, std::size_t), void (*release)(void *));
struct mbedtls_x509_crt
{
    bool used;
};
struct mbedtls_ssl_config;
constexpr int MBEDTLS_ERR_X509_CERT_VERIFY_FAILED = -0x2700, MBEDTLS_ERR_X509_FATAL_ERROR = -0x3000;
void mbedtls_x509_crt_init(mbedtls_x509_crt *chain);
void mbedtls_x509_crt_free(mbedtls_x509_crt *chain);
int mbedtls_x509_crt_parse(mbedtls_x509_crt *chain, const unsigned char *data, std::size_t size);
void mbedtls_ssl_conf_ca_chain(mbedtls_ssl_config *config, mbedtls_x509_crt *chain, void *revoked);
esp_err_t esp_crt_bundle_attach(void *config);

constexpr esp_err_t ESP_ERR_HTTP_CONNECT = 0x7002, ESP_ERR_HTTP_CONNECTING = 0x7006, ESP_ERR_HTTP_EAGAIN = 0x7007;
struct esp_http_client;
using esp_http_client_handle_t = esp_http_client *;
enum esp_http_client_event_id_t { HTTP_EVENT_ON_HEADER = 3 };
struct esp_http_client_event_t
{
    esp_http_client_event_id_t event_id;
    void *user_data;
    char *header_key, *header_value;
};
enum esp_http_client_method_t { HTTP_METHOD_GET, HTTP_METHOD_POST, HTTP_METHOD_PUT, HTTP_METHOD_PATCH, HTTP_METHOD_DELETE };
enum { HTTP_TRANSPORT_OVER_TCP = 1, HTTP_TRANSPORT_OVER_SSL = 2, HTTP_ADDR_TYPE_INET = 2 };
struct esp_http_client_config_t
{
    const char *url, *host, *path, *query, *user_agent;
    int port;
    esp_http_client_method_t method;
    int timeout_ms;
    bool disable_auto_redirect;
    int max_authorization_retries;
    esp_err_t (*event_handler)(esp_http_client_event_t *event);
    void *user_data;
    int transport_type, buffer_size, buffer_size_tx, addr_type;
    esp_err_t (*crt_bundle_attach)(void *config);
};
esp_http_client_handle_t esp_http_client_init(const esp_http_client_config_t *config);
esp_err_t esp_http_client_cleanup(esp_http_client_handle_t client);
esp_err_t esp_http_client_set_url(esp_http_client_handle_t client, const char *url);
esp_err_t esp_http_client_set_method(esp_http_client_handle_t client, esp_http_client_method_t method);
esp_err_t esp_http_client_set_header(esp_http_client_handle_t client, const char *key, const char *value);
esp_err_t esp_http_client_delete_header(esp_http_client_handle_t client, const char *key);
esp_err_t esp_http_client_get_header(esp_http_client_handle_t client, const char *key, char **value);
esp_err_t esp_http_client_set_timeout_ms(esp_http_client_handle_t client, int ms);
esp_err_t esp_http_client_open(esp_http_client_handle_t client, int bodySize);
int esp_http_client_write(esp_http_client_handle_t client, const char *data, int size);
std::int64_t esp_http_client_fetch_headers(esp_http_client_handle_t client);
int esp_http_client_get_status_code(esp_http_client_handle_t client);
int esp_http_client_read(esp_http_client_handle_t client, char *data, int size);
bool esp_http_client_is_complete_data_received(esp_http_client_handle_t client);
int esp_http_client_get_errno(esp_http_client_handle_t client);
esp_err_t esp_http_client_get_and_clear_last_tls_error(esp_http_client_handle_t client, int *code, int *flags);
esp_err_t esp_http_client_close(esp_http_client_handle_t client);
esp_err_t esp_http_client_clear_response_buffer(esp_http_client_handle_t client);

// ---- ROM: inflate, here only stored blocks

constexpr std::size_t TINFL_LZ_DICT_SIZE = 32768;
constexpr std::uint32_t TINFL_FLAG_PARSE_ZLIB_HEADER = 1, TINFL_FLAG_HAS_MORE_INPUT = 2;
using mz_uint32 = std::uint32_t;
enum tinfl_status { TINFL_STATUS_ADLER32_MISMATCH = -2, TINFL_STATUS_FAILED = -1, TINFL_STATUS_DONE = 0, TINFL_STATUS_NEEDS_MORE_INPUT = 1,
                    TINFL_STATUS_HAS_MORE_OUTPUT = 2 };
struct tinfl_decompressor
{
    std::uint8_t head[5];
    int headSize;
    std::size_t left;
    bool last, begun;
    std::uint32_t low, high; // Adler-32, low less one
    std::uint32_t m_num_bits; // read ahead, as in the ROM
};
#define tinfl_init(state) (*(state) = tinfl_decompressor{})
tinfl_status tinfl_decompress(tinfl_decompressor *state, const std::uint8_t *in, std::size_t *inSize, std::uint8_t *outStart,
                              std::uint8_t *out, std::size_t *outSize, std::uint32_t flags);

// ---- PSA: HMAC-SHA-256

using psa_status_t = int;
using psa_algorithm_t = std::uint32_t;
using psa_key_id_t = std::uint32_t;
constexpr psa_status_t PSA_SUCCESS = 0;
constexpr psa_algorithm_t PSA_ALG_SHA_256 = 0x02000009;
constexpr psa_algorithm_t PSA_ALG_HMAC(psa_algorithm_t hash) { return 0x03800000 | (hash & 0xFF); }
constexpr int PSA_KEY_TYPE_HMAC = 0x1100, PSA_KEY_USAGE_SIGN_MESSAGE = 0x0400;
struct psa_key_attributes_t
{
    int type, usage;
    psa_algorithm_t algorithm;
};
#define PSA_KEY_ATTRIBUTES_INIT {}
inline void psa_set_key_type(psa_key_attributes_t *a, int type) { a->type = type; }
inline void psa_set_key_usage_flags(psa_key_attributes_t *a, int usage) { a->usage = usage; }
inline void psa_set_key_algorithm(psa_key_attributes_t *a, psa_algorithm_t algorithm) { a->algorithm = algorithm; }
psa_status_t psa_crypto_init();
psa_status_t psa_import_key(const psa_key_attributes_t *attributes, const std::uint8_t *data, std::size_t size, psa_key_id_t *id);
psa_status_t psa_mac_compute(psa_key_id_t id, psa_algorithm_t algorithm, const std::uint8_t *data, std::size_t size,
                             std::uint8_t *mac, std::size_t macSize, std::size_t *length);
psa_status_t psa_destroy_key(psa_key_id_t id);

// ---- What a test sets and sees

// One request and what the server does
struct FakeAnswer
{
    esp_err_t opened = ESP_OK;
    int error = 0, tls = 0; // errno, code of the encryption
    int status = 200;
    std::vector<std::pair<std::string, std::string>> headers;
    std::vector<std::string> pieces; // "" lets the time of a read pass
    int pieceMs = 0;                 // time each piece takes
    bool complete = true;            // else the connection ends too early
    std::int64_t headerResult = 0;   // negative: instead of the headers
};
struct FakeRequest
{
    std::string url, host, path, query, verb, body;
    int port = 0, announced = 0; // length of the body
    bool secure = false;
    std::map<std::string, std::string> headers;
};

struct FakeEsp
{
    // Held while a test changes what tasks read
    std::recursive_mutex lock;
    std::atomic<std::int64_t> skippedUs{0}; // clock goes on, nobody waited
    std::atomic<bool> noTasks{false};
    std::string noTask; // the one of this name fails
    std::map<std::string, UBaseType_t> stackCaps; // of tasks made with some
    esp_task_wdt_config_t watchdog = {5000, 1, true}; // as the core starts it
    void *(*tlsMalloc)(std::size_t, std::size_t) = nullptr; // null: internal memory
    std::atomic<int> tasks{0}; // still running
    std::atomic<std::size_t> smallBlocks{CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL}; // limit of the heap
    std::atomic<std::size_t> freePsram{6800000};
    std::atomic<int> restarts{0};
    std::atomic<bool> hasCoreDump{false};
    std::map<int, int> pins; // level or duty
    std::map<int, int> pwm;  // bits of these pins
    int dutyWrites = 0;

    std::map<std::string, std::map<std::string, std::string>> preferences, nvs;
    std::vector<nvs_open_mode_t> nvsOpened;
    bool nvsFails = false, nvsFull = false;
    esp_ota_img_states_t imageState = ESP_OTA_IMG_UNDEFINED;
    bool wentBack = false; // there is an invalid slot

    // Address, bytes written, answer; false: no chip
    std::function<bool(int address, const std::vector<std::uint8_t> &sent, std::vector<std::uint8_t> *answer)> i2c;
    std::vector<std::int16_t> samples; // to the speaker
    bool soundOn = false;
    std::function<void(int command, const std::vector<std::uint8_t> &data)> lcd;

    std::string sdDir;
    esp_err_t sdMount = ESP_OK; // of the next attempts
    int sdMounts = 0;
    int sdFormats = -1; // done; -1: never allowed
    esp_err_t sdFormat = ESP_OK; // of the next ones
    bool sdZero = false;  // full: 0 bytes written, no error
    int sdSyncError = 0;  // errno of fsync(), 0: works
    bool sdGone = false;     // no answer, no file works
    std::size_t sdRoom = SIZE_MAX; // bytes that can still be written
    std::function<void()> onSdWrite; // before each one
    std::vector<std::size_t> sdWrites; // their sizes
    bool sdBroken = false;   // nothing on it can be changed
    int sdFailingRename = 0; // 1: only the next one
    bool sdFlips = false;    // what is read is not what was written

    std::vector<std::string> wifi; // calls
    std::function<bool(const std::string &call)> wifiWorks; // empty: all do
    std::vector<wifi_ap_record_t> networks;
    wifi_config_t wifiConfig = {}; // as given to the driver
    const wifi_config_t *wifiSource = nullptr;
    std::string hostName;

    std::vector<std::string> hosts; // names that resolve
    std::vector<FakeAnswer> answers; // the next ones
    std::function<FakeAnswer(const FakeRequest &)> server; // instead of them, with the body
    std::vector<FakeRequest> requests;
    std::function<void()> onRead; // before each read of an answer
    int openClients = 0;
    int connections = 0; // opened by all clients
    int handshakeMs = 0; // each really takes that long
    std::atomic<int> handshakes{0}, mostHandshakes{0}; // now, at most
    std::atomic<int> serverPort{0}; // of the test build's server
    bool trustsOwn = false; // the last encrypted request
};
FakeEsp &fakeEsp();

// As the event task of the driver
void fakeEvent(esp_event_base_t base, std::int32_t id, void *data);

#endif // FAKEESP_H

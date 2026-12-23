#if defined(ARDUINO_ARCH_ESP32) || defined(ESP8266)
#include "OmniSpoolUpdate.h"

#include <MD5Builder.h>
#include <string.h>
#include <strings.h>

#if defined(ESP8266)
#include <Updater.h>
#include <bearssl/bearssl_hash.h>
#include <eboot_command.h>
#else
#include <Update.h>

#include "esp_app_format.h"
#include "esp_ota_ops.h"
#endif

namespace osu {

namespace {

bool g_first = false; // the header is still to come
#if defined(ESP8266)
// Update knows MD5 only
bool g_hashed = false;
br_sha256_context g_hash;
uint8_t g_expected[br_sha256_SIZE];
#endif

#if defined(ESP8266)
constexpr size_t HeaderSize = 8;
// Boot loader entry in the ESP8266's instruction RAM
bool fitsChip(const uint8_t *data)
{
    return data[0] == 0xE9 && data[6] == 0x10 && data[7] == 0x40;
}
#else
constexpr size_t HeaderSize = sizeof(esp_image_header_t);
bool fitsChip(const uint8_t *data)
{
    esp_image_header_t header;
    memcpy(&header, data, sizeof header);
    return header.magic == ESP_IMAGE_HEADER_MAGIC && header.chip_id == CONFIG_IDF_FIRMWARE_CHIP_ID;
}
#endif

Begun begun(bool good)
{
    g_first = true;
    if (good)
        return Begun::Yes;
#if defined(ESP8266)
    // Its boot loader copies only after a real reset
    const bool reset = Update.getError() == UPDATE_ERROR_BOOTSTRAP;
#else
    const bool reset = false;
#endif
    cancel();
    return reset ? Begun::NeedsReset : Begun::NoRoom;
}

} // namespace

Begun begin(uint32_t size, const char *md5)
{
    cancel();
#if defined(ESP8266)
    g_hashed = false;
#endif
    return begun(Update.begin(size) && Update.setMD5(md5));
}

Begun begin(uint32_t size, const uint8_t sha256[32])
{
    cancel();
#if defined(ESP8266)
    g_hashed = true;
    br_sha256_init(&g_hash);
    memcpy(g_expected, sha256, sizeof g_expected);
    return begun(Update.begin(size));
#else
    char hex[65];
    for (int i = 0; i < 32; ++i)
        snprintf(hex + 2 * i, 3, "%02x", sha256[i]);
    return begun(Update.begin(size) && Update.setSHA256(hex));
#endif
}

bool isIntact(const uint8_t *data, size_t len, const char *md5)
{
    MD5Builder hash;
    hash.begin();
    hash.add(const_cast<uint8_t *>(data), len);
    hash.calculate();
    char text[33];
    hash.getChars(text);
    return strcasecmp(text, md5) == 0;
}

Written write(uint8_t *data, size_t len)
{
    if (g_first && (len < HeaderSize || !fitsChip(data)))
        return Written::WrongChip;
    g_first = false;
#if defined(ESP8266)
    if (g_hashed)
        br_sha256_update(&g_hash, data, len);
#endif
    return Update.write(data, len) == len ? Written::Yes : Written::Failed;
}

bool finish()
{
#if defined(ESP8266)
    if (g_hashed) {
        uint8_t hash[br_sha256_SIZE];
        br_sha256_out(&g_hash, hash);
        if (memcmp(hash, g_expected, sizeof hash) != 0)
            return false;
    }
#endif
    return Update.end();
}

void cancel()
{
    if (!Update.isRunning())
        return;
#if defined(ESP8266)
    Update.end();
    eboot_command_clear(); // end() takes a complete one
#else
    Update.abort();
#endif
}

void confirm()
{
#if defined(ARDUINO_ARCH_ESP32)
    static bool done = false;
    if (done)
        return;
    done = true;
    esp_ota_img_states_t state;
    if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) == ESP_OK
        && state == ESP_OTA_IMG_PENDING_VERIFY)
        esp_ota_mark_app_valid_cancel_rollback();
#endif
}

} // namespace osu

#if defined(ARDUINO_ARCH_ESP32)
// The core would keep every version that starts
extern "C" bool verifyRollbackLater()
{
    return true;
}
#endif
#endif

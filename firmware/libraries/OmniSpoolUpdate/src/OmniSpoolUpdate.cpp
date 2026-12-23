#if defined(ARDUINO_ARCH_ESP32) || defined(ESP8266)
#include "OmniSpoolUpdate.h"

#include <MD5Builder.h>
#include <string.h>
#include <strings.h>

#if defined(ESP8266)
#include <Updater.h>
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
    return begun(Update.begin(size) && (!md5 || Update.setMD5(md5)));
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
    return Update.write(data, len) == len ? Written::Yes : Written::Failed;
}

bool finish()
{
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

#if defined(ARDUINO_ARCH_ESP32) || defined(ESP8266)
#include "OsuStore.h"

#if defined(OSU_WIFI)
#if defined(ESP8266)
#include <EEPROM.h>
#include <coredecls.h>
#else
#include "nvs.h"
#include "nvs_flash.h"
#endif

#include <cstring>

namespace osu {

namespace {

// Written in one go: never the network without its password
struct Record
{
    char ssid[33], password[64];
    std::uint8_t salt[osc::access::SaltSize], key[osc::access::KeySize];
    std::uint8_t isSet;
    std::uint32_t rounds;
};

std::string text(const char *data, std::size_t size)
{
    return std::string(data, strnlen(data, size));
}

Stored toStored(const Record &record)
{
    Stored stored;
    stored.ssid = text(record.ssid, sizeof record.ssid);
    stored.password = text(record.password, sizeof record.password);
    if (record.isSet) {
        stored.access.salt.assign(reinterpret_cast<const char *>(record.salt), sizeof record.salt);
        stored.access.key.assign(reinterpret_cast<const char *>(record.key), sizeof record.key);
        stored.access.rounds = record.rounds;
        stored.readable = stored.access.isGood();
    }
    return stored;
}

Record toRecord(const Stored &stored)
{
    Record record = {};
    strlcpy(record.ssid, stored.ssid.c_str(), sizeof record.ssid);
    strlcpy(record.password, stored.password.c_str(), sizeof record.password);
    if (stored.access.isGood()) {
        memcpy(record.salt, stored.access.salt.data(), sizeof record.salt);
        memcpy(record.key, stored.access.key.data(), sizeof record.key);
        record.rounds = stored.access.rounds;
        record.isSet = 1;
    }
    return record;
}

#if defined(ESP8266)
struct Sector
{
    char magic[4];
    Record record;
    std::uint32_t crc; // of all before
};
constexpr char Magic[] = "OSN1";

std::uint32_t crcOf(const Sector &sector)
{
    return crc32(&sector, offsetof(Sector, crc));
}
#else
constexpr const char *Space = "osu-wifi", *Key = "record";
#endif

} // namespace

#if defined(ESP8266)
Stored load()
{
    Sector sector;
    EEPROM.begin(sizeof sector);
    EEPROM.get(0, sector);
    EEPROM.end();
    // Another firmware's data, or never saved: nothing
    const bool good = memcmp(sector.magic, Magic, sizeof sector.magic) == 0 && sector.crc == crcOf(sector);
    const Stored stored = good ? toStored(sector.record) : Stored();
    memset(&sector, 0, sizeof sector);
    return stored;
}

bool save(const Stored &stored)
{
    Sector sector = {};
    memcpy(sector.magic, Magic, sizeof sector.magic);
    sector.record = toRecord(stored);
    sector.crc = crcOf(sector);
    EEPROM.begin(sizeof sector);
    EEPROM.put(0, sector);
    const bool saved = EEPROM.end(); // writes it
    memset(&sector, 0, sizeof sector);
    return saved;
}
#else
Stored load()
{
    Stored stored;
    nvs_handle_t nvs = 0;
    esp_err_t error = nvs_open(Space, NVS_READONLY, &nvs);
    if (error == ESP_OK) {
        Record record;
        std::size_t size = sizeof record;
        error = nvs_get_blob(nvs, Key, &record, &size);
        nvs_close(nvs);
        if (error == ESP_OK && size == sizeof record)
            stored = toStored(record);
        else if (error == ESP_OK)
            error = ESP_ERR_NVS_INVALID_LENGTH;
        memset(&record, 0, sizeof record);
    }
    if (error != ESP_OK && error != ESP_ERR_NVS_NOT_FOUND) // not found: never saved
        stored.readable = false;
    return stored;
}

bool save(const Stored &stored)
{
    // Purge: the old value does not stay readable
    nvs_handle_t nvs = 0;
    if (nvs_open(Space, NVS_READWRITE_PURGE, &nvs) != ESP_OK)
        return false;
    Record record = toRecord(stored);
    const bool good = nvs_set_blob(nvs, Key, &record, sizeof record) == ESP_OK && nvs_commit(nvs) == ESP_OK;
    memset(&record, 0, sizeof record);
    nvs_close(nvs);
    return good;
}
#endif

} // namespace osu
#endif
#endif

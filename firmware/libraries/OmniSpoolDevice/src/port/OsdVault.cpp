#if defined(ARDUINO_ARCH_ESP32)
#include "OsdVault.h"

#include <utility>

#include "esp_random.h"
#include "esp_wifi.h"
#include "nvs.h"
#include "sodium.h"

namespace osd {

namespace {

constexpr const char *Space = "osd_secrets";

const unsigned char *data(const osc::Bytes &bytes)
{
    return reinterpret_cast<const unsigned char *>(bytes.data());
}

osc::Bytes seal(const osc::Bytes &key, const osc::Bytes &nonce, const osc::Bytes &ad, const osc::Bytes &plain)
{
    if (key.size() != crypto_aead_xchacha20poly1305_ietf_KEYBYTES
        || nonce.size() != crypto_aead_xchacha20poly1305_ietf_NPUBBYTES)
        return {};
    osc::Bytes sealed(plain.size() + crypto_aead_xchacha20poly1305_ietf_ABYTES, '\0');
    unsigned long long size = 0;
    crypto_aead_xchacha20poly1305_ietf_encrypt(reinterpret_cast<unsigned char *>(sealed.data()), &size, data(plain),
                                               plain.size(), data(ad), ad.size(), nullptr, data(nonce), data(key));
    sealed.resize(size);
    return sealed;
}

bool open(const osc::Bytes &key, const osc::Bytes &nonce, const osc::Bytes &ad, const osc::Bytes &sealed,
          osc::Bytes *plain)
{
    if (key.size() != crypto_aead_xchacha20poly1305_ietf_KEYBYTES
        || nonce.size() != crypto_aead_xchacha20poly1305_ietf_NPUBBYTES
        || sealed.size() < crypto_aead_xchacha20poly1305_ietf_ABYTES)
        return false;
    plain->resize(sealed.size());
    unsigned long long size = 0;
    const bool good = crypto_aead_xchacha20poly1305_ietf_decrypt(reinterpret_cast<unsigned char *>(plain->data()),
                                                                 &size, nullptr, data(sealed), sealed.size(),
                                                                 data(ad), ad.size(), data(nonce), data(key)) == 0;
    plain->resize(good ? size : 0);
    return good;
}

// True random numbers need the radio, esp_random.h
osc::Bytes random(std::size_t count)
{
    std::uint8_t channel = 0;
    wifi_second_chan_t second = WIFI_SECOND_CHAN_NONE;
    if (esp_wifi_get_channel(&channel, &second) != ESP_OK)
        return {};
    osc::Bytes bytes(count, '\0');
    esp_fill_random(bytes.data(), count);
    return bytes;
}

Storage::Read load(const char *name, osc::Bytes *record)
{
    nvs_handle_t nvs = 0;
    esp_err_t error = nvs_open(Space, NVS_READONLY, &nvs);
    if (error != ESP_OK) // no name space yet: nothing stored
        return error == ESP_ERR_NVS_NOT_FOUND ? Storage::Read::Missing : Storage::Read::Failed;
    std::size_t size = 0;
    error = nvs_get_blob(nvs, name, nullptr, &size);
    if (error == ESP_OK) {
        record->resize(size);
        error = nvs_get_blob(nvs, name, record->data(), &size);
    }
    nvs_close(nvs);
    return error == ESP_OK ? Storage::Read::Ok
        : error == ESP_ERR_NVS_NOT_FOUND ? Storage::Read::Missing : Storage::Read::Failed;
}

// Purge: old values do not stay readable
template <typename Use>
bool change(Use use)
{
    nvs_handle_t nvs = 0;
    if (nvs_open(Space, NVS_READWRITE_PURGE, &nvs) != ESP_OK)
        return false;
    const bool done = use(nvs) == ESP_OK && nvs_commit(nvs) == ESP_OK;
    nvs_close(nvs);
    return done;
}

bool store(const char *name, const osc::Bytes &record)
{
    return change([&](nvs_handle_t nvs) { return nvs_set_blob(nvs, name, record.data(), record.size()); });
}

bool erase(const char *name)
{
    return change([&](nvs_handle_t nvs) { return nvs_erase_key(nvs, name); });
}

} // namespace

Secrets::Hooks vaultHooks(osc::HmacSha256 hmac)
{
    return {std::move(hmac), seal, open, random, load, store, erase};
}

} // namespace osd
#endif

#ifndef OSU_RELEASE_H
#define OSU_RELEASE_H

#include "OsuKey.h"

#if defined(ESP8266)
#define OSU_WIFI 1
#elif defined(ARDUINO_ARCH_ESP32)
#include "sdkconfig.h"
#if defined(CONFIG_SOC_WIFI_SUPPORTED) || defined(CONFIG_ESP_HOSTED_ENABLED)
#define OSU_WIFI 1
#endif
#endif

#if defined(OSU_WIFI)
#include <OscRelease.h>

#include <cstdint>
#include <functional>
#include <string>

// Firmware from the releases on GitHub
namespace osu {

bool hasKey(); // else no updates over Wi-Fi
const char *server();
// With the key of this firmware
bool isGenuine(const osc::Bytes &signature, const osc::Bytes &text);
std::uint32_t room(); // bytes for a firmware

// One download; needs the Wi-Fi joined before
struct Download
{
    std::string url;
    std::function<bool()> stop; // the user gave up
    std::function<bool(std::uint8_t *data, std::size_t size)> take; // of a 200; false: enough
    int limitS = 30; // for all of it
};
osc::Text download(const Download &download, int *status); // empty: complete

// Status and network as osc::release::answerError() wants them
struct Answer
{
    int status = 0;
    osc::Text network;
    osc::Text error; // of the flash memory or the file
};
Answer loadDescription(const std::string &url, const std::function<bool()> &stop, osc::Bytes *text);

struct Firmware
{
    std::string url;
    std::uint32_t size = 0;
    osc::Bytes sha256;
    std::function<bool()> stop;
    std::function<void(std::uint32_t bytes)> loaded; // so far
    std::function<bool()> keep; // it fits; false: given up
};
// The next start runs it if nothing is wrong
Answer install(const Firmware &firmware);

// Stack for TLS; loop() has too little on ESP32
constexpr std::uint32_t StackBytes = 12288;

} // namespace osu
#endif

#endif // OSU_RELEASE_H

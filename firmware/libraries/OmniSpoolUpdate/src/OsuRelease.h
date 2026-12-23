#ifndef OSU_RELEASE_H
#define OSU_RELEASE_H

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

// Firmware from the web
namespace osu {

// One download; needs the Wi-Fi joined before
struct Download
{
    std::string url;
    std::function<bool()> stop; // the user gave up
    std::function<bool(std::uint8_t *data, std::size_t size)> take; // of a 200; false: enough
    int limitS = 30; // for all of it
    std::uint32_t size = 0; // told by the server, 0: not
};
osc::Text download(Download *download, int *status); // empty: complete

// Status and network as osc::release::answerError() wants them
struct Answer
{
    int status = 0;
    osc::Text network;
    osc::Text error; // of the flash memory or the file
};
// What the address has for this board
Answer look(const std::string &address, const std::string &board, const std::function<bool()> &stop,
            osc::release::Offer *offer);

struct Firmware
{
    std::string address;
    osc::release::Offer offer; // of look()
    std::function<bool()> stop;
    std::function<void(std::uint32_t bytes, std::uint32_t all)> loaded; // so far
    std::function<bool()> keep; // it fits; false: given up
};
// The next start runs it if nothing is wrong
Answer install(const Firmware &firmware);

// Stack for TLS; loop() has too little on ESP32
constexpr std::uint32_t StackBytes = 12288;

} // namespace osu
#endif

#endif // OSU_RELEASE_H

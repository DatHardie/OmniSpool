#ifndef OSC_RELEASE_H
#define OSC_RELEASE_H

#include "OscBytes.h"
#include "OscText.h"

#include <cstdint>
#include <functional>
#include <string>

// Reader firmware from the releases on GitHub, over Wi-Fi
// OmniSpool-<board>.ota: signed description, .ota.bin: firmware
namespace osc::release {

constexpr const char *Releases = "https://github.com/DatHardie/OmniSpool/releases/latest/download/";
constexpr std::size_t MaxDescription = 1024; // bytes

struct Offer
{
    int version = 0;
    std::uint32_t size = 0;
    Bytes sha256;
};

// ECDSA P-256 with SHA-256, r and s of 32 bytes each
using IsGenuine = std::function<bool(const Bytes &signature, const Bytes &text)>;

std::string description(const std::string &base, const std::string &board);
std::string firmware(const std::string &base, const std::string &board);
// room: bytes for the firmware
bool readOffer(const Bytes &file, const std::string &board, std::uint32_t room, const IsGenuine &isGenuine, Offer *offer,
               Text *error);
// GitHub sends downloads on to another host
bool mayFollow(const std::string &base, const std::string &url);
// What to say about an answer; empty: it is complete
// firmware: else the description. network: why there is no answer
Text answerError(bool firmware, int status, const Text &network);

} // namespace osc::release

#endif // OSC_RELEASE_H

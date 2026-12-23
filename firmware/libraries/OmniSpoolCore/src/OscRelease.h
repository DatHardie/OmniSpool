#ifndef OSC_RELEASE_H
#define OSC_RELEASE_H

#include "OscBytes.h"
#include "OscText.h"

#include <cstdint>
#include <string>

// Reader firmware from the web: any firmware file (.bin)
// Its .json beside it, as in firmware/images, may be missing
namespace osc::release {

constexpr std::size_t MaxAddress = 200, MaxDescription = 1024; // bytes

struct Offer
{
    int version = 0;        // 0: not told
    std::uint32_t size = 0; // of the file, 0: not told
    Bytes sha256;           // of the file, empty: not told
};

std::string latest(const std::string &board); // OmniSpool's newest release
// Empty: may be asked
Text addressError(const std::string &address);
std::string description(const std::string &address);
// Tells nothing: fine. room: bytes a file may have
bool readOffer(const Bytes &file, const std::string &board, std::uint32_t room, Offer *offer, Text *error);
// Where "Location: to" leads; empty: nowhere, or to less protection
std::string next(const std::string &from, const std::string &to);
// What to say about an answer; empty: it is complete
// firmware: while installing. network: why there is no answer
Text answerError(bool firmware, int status, const Text &network);

} // namespace osc::release

#endif // OSC_RELEASE_H

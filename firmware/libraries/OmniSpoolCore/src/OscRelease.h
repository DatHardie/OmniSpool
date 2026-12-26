#ifndef OSC_RELEASE_H
#define OSC_RELEASE_H

#include "OscBytes.h"
#include "OscText.h"

#include <cstdint>
#include <string>

// Reader firmware from the web: any .bin file
// Its .json, as in firmware/images, may be missing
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
// Says nothing: fine. room: most bytes allowed
bool readOffer(const Bytes &file, const std::string &board, std::uint32_t room, Offer *offer, Text *error);
// Where "Location: to" leads; empty: nowhere or unsafe
std::string next(const std::string &from, const std::string &to);
// What to say about an answer; empty: complete
// firmware: while installing. network: why no answer
Text answerError(bool firmware, int status, const Text &network);

} // namespace osc::release

#endif // OSC_RELEASE_H

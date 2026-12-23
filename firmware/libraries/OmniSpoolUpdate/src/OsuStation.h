#ifndef OSU_STATION_H
#define OSU_STATION_H

#include "OsuRelease.h"

// The display board joins networks by itself
#if defined(OSU_WIFI) && !defined(OMNISPOOL_BOARD_ES3C40P)
#define OSU_STATION 1

// Wi-Fi of a board without a screen: stays in the stored network
namespace osu::station {

struct Result
{
    enum class Kind { Good, Stopped, Wifi, Download, Update };
    Kind kind = Kind::Good;
    osc::Text text; // of the last three
};
using Stop = std::function<bool()>; // the user gave up

void begin(); // setup(): joins, does not wait
void tick();  // loop(): joins again
bool isJoined();
std::string address(); // empty: not joined

std::string network(); // the stored one, empty: none
// Stored only if it can be joined; else back to the old one
Result store(const std::string &ssid, const std::string &password, const Stop &stop);
void forget();

// Empty address: the newest release of OmniSpool
Result look(const std::string &address, const Stop &stop, osc::release::Offer *offer);
// The next start runs it. version: only this one, 0: any
Result install(const std::string &address, int version, const Stop &stop,
            const std::function<void(std::uint32_t bytes, std::uint32_t all)> &loaded, osc::release::Offer *offer);

} // namespace osu::station
#endif

#endif // OSU_STATION_H

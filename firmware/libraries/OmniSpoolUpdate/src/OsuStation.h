#ifndef OSU_STATION_H
#define OSU_STATION_H

#include "OsuRelease.h"

// The display board joins networks by itself
#if defined(OSU_WIFI) && !defined(OMNISPOOL_BOARD_ES3C40P)
#define OSU_STATION 1

// Wi-Fi of a board without a screen, on only while needed
// The flash keeps one network, readable for who has the board
namespace osu::station {

struct Result
{
    enum class Kind { Good, Stopped, Wifi, Download, Update };
    Kind kind = Kind::Good;
    osc::Text text; // of the last three
};
using Stop = std::function<bool()>; // the user gave up

std::string network(); // the stored one, empty: none
// Stored only if it can be joined
Result store(const std::string &ssid, const std::string &password, const Stop &stop, std::string *address);
void forget();

// Empty address: the newest release of OmniSpool
Result look(const std::string &address, const Stop &stop, osc::release::Offer *offer);
// The next start runs it. version: only this one, 0: any
Result load(const std::string &address, int version, const Stop &stop,
            const std::function<void(std::uint32_t bytes, std::uint32_t all)> &loaded, osc::release::Offer *offer);

} // namespace osu::station
#endif

#endif // OSU_STATION_H

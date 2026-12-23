#ifndef OSU_STATION_H
#define OSU_STATION_H

#include "OsuRelease.h"

// The display board joins networks by itself
#if defined(OSU_WIFI) && defined(OMNISPOOL_UPDATE_KEY) && !defined(OMNISPOOL_BOARD_ES3C40P)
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

const char *board(); // id of its firmware in a release
std::string network(); // the stored one, empty: none
// Stored only if it can be joined
Result store(const std::string &ssid, const std::string &password, const Stop &stop, std::string *address);
void forget();

Result look(const Stop &stop, osc::release::Offer *offer);
// Newer than running: the next start runs it, else as look()
Result load(int running, const Stop &stop, const std::function<void(std::uint32_t bytes, std::uint32_t all)> &loaded,
            osc::release::Offer *offer);

} // namespace osu::station
#endif

#endif // OSU_STATION_H

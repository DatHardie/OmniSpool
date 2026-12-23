#ifndef OSU_STORE_H
#define OSU_STORE_H

#include "OsuRelease.h"

#if defined(OSU_WIFI)
#include <OscAccess.h>

#include <string>

// What the board keeps for the network, readable for who has the board
namespace osu {

struct Stored
{
    std::string ssid, password; // of the network, not on boards with a screen
    osc::access::Access access; // of apps in the network
    bool readable = true;       // false: nobody may come in

    ~Stored() { osc::wipe(&password); osc::wipe(&access.key); }
};
Stored load();
// Replaces all of it; false: not saved
bool save(const Stored &stored);

} // namespace osu
#endif

#endif // OSU_STORE_H

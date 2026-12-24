#ifndef OSD_TIGERLOAD_H
#define OSD_TIGERLOAD_H

#include "../session/OsdTiger.h"

namespace osd {

// TigerTag products onto the card, in an own task
// Needs the Wi-Fi started before
TigerPort tigerPort(const Storage &storage);
#if defined(OSD_SCRIPT)
unsigned tigerStackLeft(); // of the last download
#endif

} // namespace osd

#endif // OSD_TIGERLOAD_H

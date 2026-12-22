#ifndef OSD_OTA_H
#define OSD_OTA_H

#include "../session/OsdUpdate.h"

namespace osd {

// Newer firmware into the other slot, in an own task
// Needs the Wi-Fi started before
// Without the hooks of the reader
UpdatePort updatePort();
bool canUpdate(); // the firmware has a key for updates
const char *updateServer();
#if defined(OSD_SCRIPT)
unsigned updateStackLeft(); // of the last download
#endif

int updateNote(); // version tried, 0: none
// This start works: keep the version, forget the note
void confirmFirmware();

} // namespace osd

#endif // OSD_OTA_H

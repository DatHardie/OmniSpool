#ifndef OSD_OTA_H
#define OSD_OTA_H

#include "../session/OsdUpdate.h"

namespace osd {

// New firmware into the other slot, in an own task
// Needs the Wi-Fi started before
// Without the hooks of the reader
UpdatePort updatePort(const std::string &board);
#if defined(OSD_SCRIPT)
unsigned updateStackLeft(); // of the last download
#endif

// How the last one went; at the start, before confirmFirmware()
FirmwareNote updateNote();
// This start works: keep the version, forget the note
void confirmFirmware();
void rememberUpdate(); // the next start tells how it went

} // namespace osd

#endif // OSD_OTA_H

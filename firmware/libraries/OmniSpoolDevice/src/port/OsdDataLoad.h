#ifndef OSD_DATALOAD_H
#define OSD_DATALOAD_H

#include "../session/OsdDatabases.h"

namespace osd {

// Loads tag type data onto the card
// Needs the Wi-Fi started before
// fromPc stays empty; claim: of all writers
DataPort dataPort(const Storage &storage, DataClaim *claim);
#if defined(OSD_SCRIPT)
unsigned dataStackLeft(); // of the last download
#endif

} // namespace osd

#endif // OSD_DATALOAD_H

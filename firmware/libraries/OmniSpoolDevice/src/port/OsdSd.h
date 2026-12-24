#ifndef OSD_SD_H
#define OSD_SD_H

#include "../session/OsdDumps.h"

namespace osd {

// microSD card with FAT; never formats it
// Blocking; begin() to commit(): one task only
Storage sdStorage();

} // namespace osd

#endif // OSD_SD_H

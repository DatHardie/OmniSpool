#ifndef OSD_HTTP_H
#define OSD_HTTP_H

#include "../session/OsdSpoolman.h"

namespace osd {

// Requests over Wi-Fi, in an own task
// Needs the Wi-Fi started before
Http httpClient();
#if defined(OSD_SCRIPT)
unsigned httpStackLeft(); // 0: not started
#endif

} // namespace osd

#endif // OSD_HTTP_H

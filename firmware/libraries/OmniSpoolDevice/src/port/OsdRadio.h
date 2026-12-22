#ifndef OSD_RADIO_H
#define OSD_RADIO_H

#include "../session/OsdWifi.h"

namespace osd {

// ESP-IDF station; keeps nothing in the flash
Radio wifiRadio();

} // namespace osd

#endif // OSD_RADIO_H

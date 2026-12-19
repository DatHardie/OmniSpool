#ifndef OSD_HOME_H
#define OSD_HOME_H

#include <lvgl.h>

#include <cstdint>

// Placeholder screen until the device screens
namespace osd::home {

void create(lv_obj_t *screen, int firmware, std::uint32_t offSeconds);
void setTouch(int x, int y);
void setMemory(std::uint32_t internalFree, std::uint32_t dmaBlock, std::uint32_t psramFree);

} // namespace osd::home

#endif // OSD_HOME_H

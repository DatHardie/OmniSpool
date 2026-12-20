#ifndef OSD_HOME_H
#define OSD_HOME_H

#include "../i18n/OsdTexts.h"

#include <lvgl.h>

#include <cstdint>

// Placeholder screens until the device screens
namespace osd::home {

// Home, then the glyph table in three sizes
enum class Page { Home, Glyphs14, Glyphs18, Glyphs22 };

// Button callbacks; rebuild later, not inside
struct Handlers
{
    void (*language)(texts::Language);
    void (*page)(Page);
};

// Replaces the content of screen
void create(lv_obj_t *screen, int firmware, std::uint32_t offSeconds, Page page, Handlers handlers);
void setTouch(int x, int y);
void setMemory(std::uint32_t internalFree, std::uint32_t dmaBlock, std::uint32_t psramFree);
// Whole redraw and the part without flushing
void setRedraw(std::uint32_t firstMs, std::uint32_t firstCpuMs, std::uint32_t againMs,
               std::uint32_t againCpuMs);

} // namespace osd::home

#endif // OSD_HOME_H

#ifndef OSD_FONTS_H
#define OSD_FONTS_H

#include <lvgl.h>

// Noto Sans at run time through TinyTTF
namespace osd::fonts {

// Pixel sizes of the UI concept
enum class Size { Small = 14, Medium = 18, Large = 22 };

// After lv_init; false: built-in font, no umlauts
bool begin();
// Text; LV_SYMBOL_* come from the built-in font
const lv_font_t *get(Size size);
// LV_SYMBOL_* only: tiles, process screen
const lv_font_t *symbols(bool large);

} // namespace osd::fonts

#endif // OSD_FONTS_H

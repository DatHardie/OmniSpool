#include "OsdFonts.h"

#include <OsdFontData.h>

namespace osd::fonts {

namespace {

constexpr Size Sizes[] = {Size::Small, Size::Medium, Size::Large};
lv_font_t *g_fonts[3] = {};

int index(Size size)
{
    for (int i = 0; i < 3; ++i) {
        if (Sizes[i] == size)
            return i;
    }
    return 0;
}

} // namespace

bool begin()
{
    bool ok = true;
    for (int i = 0; i < 3; ++i) {
        if (!g_fonts[i])
            g_fonts[i] = lv_tiny_ttf_create_data(osd_noto_sans, osd_noto_sans_size, static_cast<int>(Sizes[i]));
        ok = ok && g_fonts[i];
    }
    return ok;
}

const lv_font_t *get(Size size)
{
    const lv_font_t *font = g_fonts[index(size)];
    return font ? font : LV_FONT_DEFAULT;
}

} // namespace osd::fonts

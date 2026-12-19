#include "OsdHome.h"

namespace osd::home {

namespace {
lv_obj_t *g_touch = nullptr;
lv_obj_t *g_memory = nullptr;
lv_obj_t *g_dot = nullptr;

lv_obj_t *label(lv_obj_t *parent, const char *text, const lv_font_t *font, int y)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_label_set_text(l, text);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_white(), 0);
    lv_obj_align(l, LV_ALIGN_TOP_MID, 0, y);
    return l;
}
} // namespace

void create(lv_obj_t *screen, int firmware, std::uint32_t offSeconds)
{
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x16181C), 0);
    lv_obj_set_scrollable(screen, false);
    label(screen, "OmniSpool", &lv_font_montserrat_28, 60);
    lv_obj_t *version = label(screen, "", &lv_font_montserrat_14, 110);
    lv_label_set_text_fmt(version, "Firmware v%d", firmware);
    lv_obj_t *off = label(screen, "", &lv_font_montserrat_14, 140);
    if (offSeconds == 0)
        lv_label_set_text(off, "Display stays on");
    else
        lv_label_set_text_fmt(off, "Display off after %u s", static_cast<unsigned>(offSeconds));
    label(screen, "Display test: tap anywhere", &lv_font_montserrat_14, 200);
    g_touch = label(screen, "Touch -", &lv_font_montserrat_14, 230);
    g_memory = label(screen, "", &lv_font_montserrat_14, 420);
    g_dot = lv_obj_create(screen);
    lv_obj_remove_style_all(g_dot);
    lv_obj_set_size(g_dot, 12, 12);
    lv_obj_set_style_radius(g_dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(g_dot, lv_color_hex(0x3DDC84), 0);
    lv_obj_set_style_bg_opa(g_dot, LV_OPA_COVER, 0);
    lv_obj_set_hidden(g_dot, true);
}

void setTouch(int x, int y)
{
    if (!g_touch)
        return;
    lv_label_set_text_fmt(g_touch, "Touch %d, %d", x, y);
    lv_obj_set_pos(g_dot, x - 6, y - 6);
    lv_obj_set_hidden(g_dot, false);
}

void setMemory(std::uint32_t internalFree, std::uint32_t dmaBlock, std::uint32_t psramFree)
{
    if (!g_memory)
        return;
    lv_label_set_text_fmt(g_memory, "RAM free %u KB, DMA block %u KB\nPSRAM free %u KB",
                          static_cast<unsigned>(internalFree / 1024),
                          static_cast<unsigned>(dmaBlock / 1024),
                          static_cast<unsigned>(psramFree / 1024));
    lv_obj_set_style_text_align(g_memory, LV_TEXT_ALIGN_CENTER, 0);
}

} // namespace osd::home

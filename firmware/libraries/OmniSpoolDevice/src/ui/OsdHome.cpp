#include "OsdHome.h"

#include "OsdFonts.h"

namespace osd::home {

namespace {
lv_obj_t *g_touch = nullptr;
lv_obj_t *g_memory = nullptr;
lv_obj_t *g_redraw = nullptr;
lv_obj_t *g_dot = nullptr;
Handlers g_handlers = {};
Page g_page = Page::Home;

lv_obj_t *label(lv_obj_t *parent, const std::string &text, fonts::Size size, int y)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_label_set_text(l, text.c_str());
    lv_obj_set_style_text_font(l, fonts::get(size), 0);
    lv_obj_set_style_text_color(l, lv_color_white(), 0);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(l, LV_ALIGN_TOP_MID, 0, y);
    return l;
}

lv_obj_t *button(lv_obj_t *parent, const std::string &text, int x, int y, lv_event_cb_t clicked)
{
    lv_obj_t *b = lv_button_create(parent);
    lv_obj_set_size(b, 142, 56);
    lv_obj_align(b, LV_ALIGN_TOP_MID, x, y);
    lv_obj_add_event_cb(b, clicked, LV_EVENT_CLICKED, nullptr);
    lv_obj_t *l = lv_label_create(b);
    lv_label_set_text(l, text.c_str());
    lv_obj_set_style_text_font(l, fonts::get(fonts::Size::Medium), 0);
    lv_obj_center(l);
    return b;
}

void appendUtf8(std::string &out, std::uint32_t c)
{
    if (c < 0x80) {
        out += static_cast<char>(c);
    } else if (c < 0x800) {
        out += static_cast<char>(0xC0 | (c >> 6));
        out += static_cast<char>(0x80 | (c & 0x3F));
    } else {
        out += static_cast<char>(0xE0 | (c >> 12));
        out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (c & 0x3F));
    }
}

// Characters of the UI concept, section 0
std::string glyphTable()
{
    std::string out;
    for (std::uint32_t c = 0x21; c <= 0x7E; ++c)
        appendUtf8(out, c);
    for (std::uint32_t c = 0xA1; c <= 0xFF; ++c) {
        if (c != 0xAD) // soft hyphen: invisible
            appendUtf8(out, c);
    }
    for (std::uint32_t c : {0x2013u, 0x2019u, 0x201Cu, 0x201Eu, 0x2026u, 0x2122u, 0x20ACu})
        appendUtf8(out, c);
    return out;
}

void languageClicked(lv_event_t *)
{
    const bool german = texts::language() == texts::Language::German;
    if (g_handlers.language)
        g_handlers.language(german ? texts::Language::English : texts::Language::German);
}

void pageClicked(lv_event_t *)
{
    static constexpr Page Next[] = {Page::Glyphs14, Page::Glyphs18, Page::Glyphs22, Page::Home};
    if (g_handlers.page)
        g_handlers.page(Next[static_cast<int>(g_page)]);
}

void createHome(lv_obj_t *screen, int firmware, std::uint32_t offSeconds)
{
    using texts::render;
    label(screen, "OmniSpool", fonts::Size::Large, 40);
    label(screen, render(OSC_TR("OsdHome", "Firmware v%1").arg(firmware)), fonts::Size::Small, 80);
    label(screen,
          offSeconds == 0 ? render(OSC_TR("OsdHome", "Display stays on"))
                          : render(OSC_TR("OsdHome", "Display off after %1 s").arg(offSeconds)),
          fonts::Size::Small, 105);
    label(screen, render(OSC_TR("OsdHome", "Display test: tap anywhere")), fonts::Size::Medium, 140);
    g_touch = label(screen, render(OSC_TR("OsdHome", "Touch: -")), fonts::Size::Small, 175);
    // Glyph check, same in both languages
    label(screen, "äöü ÄÖÜ ß € ° µ – „“ … ™", fonts::Size::Medium, 210);
    // Each language under its own name
    button(screen, texts::language() == texts::Language::German ? "English" : "Deutsch", -79, 255,
           languageClicked);
    button(screen, render(OSC_TR("OsdHome", "Glyphs")), 79, 255, pageClicked);
}

void createGlyphs(lv_obj_t *screen, fonts::Size size)
{
    const int px = static_cast<int>(size);
    label(screen, texts::render(OSC_TR("OsdHome", "Glyphs %1 px").arg(px)), fonts::Size::Large, 8);
    lv_obj_t *table = label(screen, glyphTable(), size, 42); // 22 px: 10 lines, to 332
    lv_label_set_long_mode(table, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_width(table, 300);
    lv_obj_set_style_text_align(table, LV_TEXT_ALIGN_LEFT, 0);
    button(screen, texts::render(OSC_TR("OsdHome", "Next")), 0, 334, pageClicked);
}
} // namespace

void create(lv_obj_t *screen, int firmware, std::uint32_t offSeconds, Page page, Handlers handlers)
{
    g_handlers = handlers;
    g_page = page;
    g_touch = nullptr;
    lv_obj_clean(screen);
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x16181C), 0);
    lv_obj_set_scrollable(screen, false);
    if (page == Page::Home)
        createHome(screen, firmware, offSeconds);
    else
        createGlyphs(screen, page == Page::Glyphs14   ? fonts::Size::Small
                             : page == Page::Glyphs18 ? fonts::Size::Medium
                                                      : fonts::Size::Large);
    g_redraw = label(screen, "", fonts::Size::Small, 392);
    g_memory = label(screen, "", fonts::Size::Small, 436);
    g_dot = lv_obj_create(screen);
    lv_obj_remove_style_all(g_dot);
    lv_obj_set_size(g_dot, 12, 12);
    lv_obj_set_style_radius(g_dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(g_dot, lv_color_hex(0x3DDC84), 0);
    lv_obj_set_style_bg_opa(g_dot, LV_OPA_COVER, 0);
    lv_obj_set_clickable(g_dot, false); // must not catch taps
    lv_obj_set_hidden(g_dot, true);
}

void setTouch(int x, int y)
{
    if (!g_dot)
        return;
    if (g_touch)
        lv_label_set_text(g_touch, texts::render(OSC_TR("OsdHome", "Touch %1, %2").arg(x).arg(y)).c_str());
    lv_obj_set_pos(g_dot, x - 6, y - 6);
    lv_obj_set_hidden(g_dot, false);
}

void setMemory(std::uint32_t internalFree, std::uint32_t dmaBlock, std::uint32_t psramFree)
{
    if (!g_memory)
        return;
    const std::string text = texts::render(OSC_TR("OsdHome", "RAM free %1 KB, DMA block %2 KB\nPSRAM free %3 KB")
                                               .arg(internalFree / 1024)
                                               .arg(dmaBlock / 1024)
                                               .arg(psramFree / 1024));
    lv_label_set_text(g_memory, text.c_str());
}

void setRedraw(std::uint32_t firstMs, std::uint32_t firstCpuMs, std::uint32_t againMs,
               std::uint32_t againCpuMs)
{
    if (!g_redraw)
        return;
    const std::string text = texts::render(OSC_TR("OsdHome", "First redraw %1 ms, CPU %2 ms\nAgain %3 ms, CPU %4 ms")
                                               .arg(firstMs)
                                               .arg(firstCpuMs)
                                               .arg(againMs)
                                               .arg(againCpuMs));
    lv_label_set_text(g_redraw, text.c_str());
}

} // namespace osd::home

#include "OsdWidgets.h"

#include "OsdScroll.h"

#include <cstdlib>
#include <iterator>

namespace osd::ui {

lv_obj_t *box(lv_obj_t *parent, int x, int y, int w, int h, std::uint32_t background, int radius)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_scrollable(o, false);
    lv_obj_set_clickable(o, false);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_bg_color(o, lv_color_hex(background), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(o, radius, 0);
    return o;
}

lv_obj_t *circle(lv_obj_t *parent, int x, int y, int size, std::uint32_t background)
{
    return box(parent, x, y, size, size, background, LV_RADIUS_CIRCLE);
}

void outline(lv_obj_t *object, int width, std::uint32_t border)
{
    lv_obj_set_style_border_width(object, width, 0);
    lv_obj_set_style_border_color(object, lv_color_hex(border), 0);
}

lv_obj_t *label(lv_obj_t *parent, int x, int y, int w, const std::string &text, Size size, std::uint32_t text_color)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_label_set_text(l, text.c_str());
    lv_obj_set_style_text_font(l, fonts::get(size), 0);
    lv_obj_set_style_text_color(l, lv_color_hex(text_color), 0);
    lv_obj_set_pos(l, x, y);
    if (w > 0) {
        lv_obj_set_width(l, w);
        lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_WRAP);
    }
    return l;
}

lv_obj_t *line(lv_obj_t *parent, int x, int y, int w, const std::string &text, Size size, std::uint32_t text_color)
{
    lv_obj_t *l = label(parent, x, y, w, text, size, text_color);
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_height(l, lv_font_get_line_height(fonts::get(size)));
    return l;
}

int textWidth(const std::string &text, Size size)
{
    lv_point_t full;
    lv_text_get_size(&full, text.c_str(), fonts::get(size), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    return full.x;
}

lv_obj_t *fitted(lv_obj_t *parent, int x, int y, int w, const std::string &text, Size size, Size smaller,
                 std::uint32_t text_color)
{
    if (textWidth(text, size) <= w)
        return line(parent, x, y, w, text, size, text_color);
    const int less = lv_font_get_line_height(fonts::get(size)) - lv_font_get_line_height(fonts::get(smaller));
    return line(parent, x, y + less / 2, w, text, smaller, text_color);
}

lv_obj_t *centered(lv_obj_t *parent, int y, const std::string &text, Size size, std::uint32_t text_color)
{
    lv_obj_t *l = label(parent, 16, y, 288, text, size, text_color);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    return l;
}

lv_obj_t *symbol(lv_obj_t *parent, const char *symbol, bool large, std::uint32_t text_color)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_label_set_text(l, symbol);
    lv_obj_set_style_text_font(l, fonts::symbols(large), 0);
    lv_obj_set_style_text_color(l, lv_color_hex(text_color), 0);
    return l;
}

static void polyline(lv_obj_t *parent, const lv_point_precise_t *points, std::uint32_t count, std::uint32_t line_color)
{
    lv_obj_t *l = lv_line_create(parent);
    lv_obj_remove_style_all(l);
    lv_line_set_points(l, points, count); // keeps the pointer
    lv_obj_set_style_line_width(l, 2, 0);
    lv_obj_set_style_line_rounded(l, true, 0);
    lv_obj_set_style_line_color(l, lv_color_hex(line_color), 0);
}

lv_obj_t *noTagSymbol(lv_obj_t *parent, int x, int y, std::uint32_t line_color)
{
    static const lv_point_precise_t tag[] = {{3, 2}, {8, 2}, {14, 8}, {8, 14}, {3, 9}, {3, 2}};
    static const lv_point_precise_t cross[] = {{1, 15}, {15, 1}};
    lv_obj_t *o = box(parent, x, y, 18, 18, color::Surface);
    lv_obj_set_style_bg_opa(o, LV_OPA_TRANSP, 0);
    polyline(o, tag, std::size(tag), line_color);
    polyline(o, cross, std::size(cross), line_color);
    return o;
}

lv_obj_t *spoolSymbol(lv_obj_t *parent, int x, int y, std::uint32_t line_color)
{
    lv_obj_t *o = circle(parent, x, y, 14, color::Background);
    outline(o, 2, line_color);
    lv_obj_center(circle(o, 0, 0, 4, line_color));
    return o;
}

// As in OsdList: LVGL ends the scrolling first
static constexpr std::uint32_t StillMs = 100;
static std::uint32_t g_scrolledAt = 0;
static bool g_hasScrolled = false;
static bool g_stopsScroll = false; // this press only stops a list

// A finger that slid off picks nothing
static void onlyOnTarget(lv_event_t *e)
{
    lv_indev_t *finger = lv_indev_active();
    if (!finger)
        return;
    lv_point_t at;
    lv_indev_get_point(finger, &at);
    if (g_stopsScroll || !lv_obj_hit_test(lv_event_get_target_obj(e), &at))
        lv_event_stop_processing(e);
}

void onClick(lv_obj_t *object, lv_event_cb_t clicked, void *user)
{
    lv_obj_set_clickable(object, true);
    lv_obj_add_event_cb(
        object, [](lv_event_t *) { g_stopsScroll = g_hasScrolled && lv_tick_elaps(g_scrolledAt) < StillMs; },
        LV_EVENT_PRESSED, nullptr);
    lv_obj_add_event_cb(object, onlyOnTarget, LV_EVENT_CLICKED, nullptr);
    lv_obj_add_event_cb(object, clicked, LV_EVENT_CLICKED, user);
    // Shown at once under the finger
    lv_obj_set_style_bg_color(object, lv_color_hex(color::Line), LV_STATE_PRESSED);
}

lv_obj_t *button(lv_obj_t *parent, int x, int y, int w, int h, const std::string &text, std::uint32_t background)
{
    lv_obj_t *b = box(parent, x, y, w, h, background, 10);
    lv_obj_t *l = label(b, 0, 0, w - 12, text, Size::Medium, color::White);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(l);
    return b;
}

lv_obj_t *scrollArea(lv_obj_t *parent, int x, int y, int w, int h)
{
    lv_obj_t *o = box(parent, x, y, w, h, color::Background);
    lv_obj_set_scrollable(o, true);
    lv_obj_set_clickable(o, true);
    lv_obj_set_scroll_dir(o, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(o, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_style_width(o, 4, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_color(o, lv_color_hex(color::Muted), LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, LV_PART_SCROLLBAR);
    lv_obj_set_style_radius(o, 2, LV_PART_SCROLLBAR);
    lv_obj_add_event_cb(
        o,
        [](lv_event_t *) {
            g_scrolledAt = lv_tick_get();
            g_hasScrolled = true;
        },
        LV_EVENT_SCROLL, nullptr);
    scroll::watch(o);
    return o;
}

std::uint32_t parseColor(const std::string &hex, std::uint32_t fallback)
{
    if ((hex.size() != 6 && hex.size() != 8) || hex.find_first_not_of("0123456789ABCDEFabcdef") != std::string::npos)
        return fallback;
    return static_cast<std::uint32_t>(std::strtoul(hex.substr(0, 6).c_str(), nullptr, 16));
}

} // namespace osd::ui

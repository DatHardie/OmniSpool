#include "OsdScroll.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <vector>

namespace osd::ui::scroll {

namespace {

// Never a scroll position: draw all
constexpr int Unknown = -1000000;

struct Area
{
    lv_obj_t *object = nullptr;
    int drawnY = Unknown;  // scroll position on the panel
    int from = 0, to = -1; // changed since then, in the content
};

lv_display_t *g_display = nullptr;
Panel g_panel = {};
Shift g_shift;
std::vector<Area> g_areas;
lv_obj_t *g_moved = nullptr;   // since the last drawing
lv_obj_t *g_shifted = nullptr; // object of g_shift
bool g_filling = false;        // LVGL invalidates the area next
bool g_settled = false;        // nothing scrolls until the drawing

lv_area_t boxOf(const lv_obj_t *object)
{
    lv_area_t box;
    lv_obj_get_coords(object, &box);
    return box;
}

bool inside(const lv_area_t &a, const lv_area_t &whole)
{
    return a.x1 >= whole.x1 && a.x2 <= whole.x2 && a.y1 >= whole.y1 && a.y2 <= whole.y2;
}

lv_area_t bar(lv_obj_t *object)
{
    lv_area_t box = boxOf(object);
    box.x1 = box.x2 - lv_obj_get_style_width(object, LV_PART_SCROLLBAR) + 1;
    return box;
}

void changed(Area &area, int y1, int y2)
{
    const lv_area_t box = boxOf(area.object);
    const int by = lv_obj_get_scroll_y(area.object) - box.y1;
    const bool none = area.to < area.from;
    area.from = none ? y1 + by : std::min(area.from, y1 + by);
    area.to = none ? y2 + by : std::max(area.to, y2 + by);
}

// Whole rows move: nothing else may lie there
bool alone(lv_obj_t *object)
{
    const lv_area_t box = boxOf(object);
    if (box.y1 < 0 || box.y2 >= lv_display_get_vertical_resolution(g_display))
        return false;
    if (lv_obj_get_child_count(lv_display_get_layer_top(g_display)) > 0)
        return false;
    lv_obj_t *parent = lv_obj_get_parent(object);
    for (std::uint32_t i = 0; i < lv_obj_get_child_count(parent); ++i) {
        const lv_obj_t *other = lv_obj_get_child(parent, static_cast<std::int32_t>(i));
        const lv_area_t beside = boxOf(other);
        if (other != object && !lv_obj_is_hidden(other) && beside.y1 <= box.y2 && beside.y2 >= box.y1)
            return false;
    }
    return true;
}

void invalidated(lv_event_t *e)
{
    if (g_settled)
        return;
    auto *box = static_cast<lv_area_t *>(lv_event_get_param(e));
    for (Area &area : g_areas) {
        const lv_area_t whole = boxOf(area.object);
        const lv_area_t common = {LV_MAX(box->x1, whole.x1), LV_MAX(box->y1, whole.y1), LV_MIN(box->x2, whole.x2),
                                  LV_MIN(box->y2, whole.y2)};
        if (common.x1 > common.x2 || common.y1 > common.y2)
            continue;
        const lv_area_t side = bar(area.object);
        if (g_filling && area.object == g_moved && inside(*box, whole)) {
            // Rows filled while scrolling are new ones
            g_filling = !inside(whole, *box);
            *box = side;
        } else if (!inside(common, side)) {
            changed(area, common.y1, common.y2);
        }
    }
}

void redraw(lv_obj_t *object, const lv_area_t *part = nullptr)
{
    const bool settled = g_settled;
    g_settled = true;
    if (part)
        lv_obj_invalidate_area(object, part);
    else
        lv_obj_invalidate(object);
    g_settled = settled;
}

bool isShifted(lv_obj_t *object)
{
    const lv_area_t box = boxOf(object);
    return box.y1 == g_shift.top && lv_area_get_height(&box) == g_shift.height;
}

// Blank rows look the same in any order
void straighten()
{
    lv_obj_t *screen = lv_display_get_screen_active(g_display);
    g_panel.blank(g_shift, lv_obj_get_style_bg_color(screen, LV_PART_MAIN));
    g_shift = {};
    g_panel.shift(g_shift);
    redraw(screen);
}

// Rows may stay shifted until others scroll
void newPage()
{
    bool scrolls = false;
    for (const Area &a : g_areas) {
        if (isShifted(a.object)) {
            g_shifted = a.object;
            return;
        }
        scrolls = scrolls || lv_obj_get_scroll_top(a.object) > 0 || lv_obj_get_scroll_bottom(a.object) > 0;
    }
    if (scrolls)
        straighten();
}

void scrolled()
{
    const auto area = std::find_if(g_areas.begin(), g_areas.end(), [](const Area &a) { return a.object == g_moved; });
    const lv_area_t box = boxOf(g_moved);
    const int height = lv_area_get_height(&box);
    const int by = lv_obj_get_scroll_y(g_moved) - area->drawnY;
    if (g_filling || std::abs(by) >= height || !alone(g_moved)) {
        redraw(g_moved);
        return;
    }
    const bool straightens = !isShifted(g_moved) && g_shift.offset != 0;
    if (straightens)
        straighten();
    if (!isShifted(g_moved))
        g_shift = {box.y1, height, 0};
    g_shifted = g_moved;
    if (straightens)
        return;
    const int moved = box.y1 - lv_obj_get_scroll_y(g_moved);
    lv_area_t rows = {box.x1, LV_MAX(box.y1, area->from + moved), box.x2, LV_MIN(box.y2, area->to + moved)};
    if (rows.y1 <= rows.y2)
        redraw(g_moved, &rows);
    if (by == 0)
        return;
    g_shift.offset = ((g_shift.offset + by) % height + height) % height;
    lv_area_t added = box;
    if (by > 0)
        added.y1 = box.y2 - by + 1;
    else
        added.y2 = box.y1 - by - 1;
    redraw(g_moved, &added);
}

void drawingStarts(lv_event_t *)
{
    g_settled = true;
    lv_obj_update_layout(lv_display_get_screen_active(g_display)); // puts new rows in place
    if (g_shift.offset != 0 && !g_shifted)
        newPage();
    if (g_moved)
        scrolled();
}

void drawingEnds(lv_event_t *)
{
    for (Area &area : g_areas) {
        area.drawnY = lv_obj_get_scroll_y(area.object);
        area.from = 0;
        area.to = -1;
    }
    if (g_moved) // after the new rows
        g_panel.shift(g_shift);
    g_moved = nullptr;
    g_filling = false;
    g_settled = false;
}

} // namespace

void begin(lv_display_t *display, const Panel &panel)
{
    g_display = display;
    g_panel = panel;
    lv_display_add_event_cb(display, invalidated, LV_EVENT_INVALIDATE_AREA, nullptr);
    lv_display_add_event_cb(display, drawingStarts, LV_EVENT_REFR_START, nullptr);
    lv_display_add_event_cb(display, drawingEnds, LV_EVENT_REFR_READY, nullptr);
}

void watch(lv_obj_t *area)
{
    if (!g_display)
        return;
    g_areas.push_back({area});
    lv_obj_add_event_cb(
        area,
        [](lv_event_t *e) {
            auto *object = static_cast<lv_obj_t *>(lv_event_get_current_target(e));
            if (g_moved && g_moved != object) { // two at once: draw both
                for (Area &other : g_areas)
                    other.drawnY = Unknown;
                redraw(g_moved);
            }
            g_moved = object;
            g_filling = true;
        },
        LV_EVENT_SCROLL, nullptr);
    lv_obj_add_event_cb(
        area,
        [](lv_event_t *e) {
            const auto *object = static_cast<lv_obj_t *>(lv_event_get_current_target(e));
            g_areas.erase(std::remove_if(g_areas.begin(), g_areas.end(),
                                         [object](const Area &a) { return a.object == object; }),
                          g_areas.end());
            if (g_moved == object)
                g_moved = nullptr;
            if (g_shifted == object)
                g_shifted = nullptr;
        },
        LV_EVENT_DELETE, nullptr);
}

int split(int y1, int y2, Part *parts)
{
    int n = 0;
    for (int y = y1; y <= y2;) {
        const int bottom = g_shift.top + g_shift.height; // first row below
        int row = y, last = y2;
        if (y < g_shift.top) {
            last = std::min(y2, g_shift.top - 1);
        } else if (y < bottom) {
            const int wrap = bottom - g_shift.offset; // shows the first memory row
            row = y < wrap ? y + g_shift.offset : y - wrap + g_shift.top;
            last = std::min(y2, (y < wrap ? wrap : bottom) - 1);
        }
        parts[n++] = {y, last, row};
        y = last + 1;
    }
    return n;
}

} // namespace osd::ui::scroll

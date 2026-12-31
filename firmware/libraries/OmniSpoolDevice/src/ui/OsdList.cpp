#include "OsdList.h"

#include "OsdWidgets.h"

#include <algorithm>
#include <utility>

namespace osd::ui {

namespace {

constexpr std::uint32_t StillMs = 100;

} // namespace

List::List(lv_obj_t *parent, int y, int height, Fill fill, std::function<void(int)> picked, bool bars)
    : m_area(scrollArea(parent, 12, y, 304, height)), m_fill(std::move(fill)), m_picked(std::move(picked)),
      m_slots(static_cast<size_t>((height - 1) / RowHeight + 2))
{
    m_end = box(m_area, 0, 0, 1, 1, color::Background);
    for (Slot &s : m_slots) {
        s.list = this;
        s.box = box(m_area, 0, 0, 296, RowHeight, color::Background);
        lv_obj_set_style_border_side(s.box, LV_BORDER_SIDE_BOTTOM, 0);
        outline(s.box, 1, color::Line);
        s.dot = circle(s.box, 8, 12, 32, color::Background);
        outline(s.dot, 2, color::Line);
        s.name = line(s.box, 0, 0, 10, "", Size::Medium, color::Text);
        s.detail = line(s.box, 0, 31, 10, "", Size::Small, color::Muted);
        s.value = line(s.box, 196, 18, 92, "", Size::Small, color::Muted);
        lv_obj_set_style_text_align(s.value, LV_TEXT_ALIGN_RIGHT, 0);
        s.mark = label(s.box, 264, 15, 0, LV_SYMBOL_OK, Size::Medium, color::PrimaryLight);
        for (int i = 0; bars && i < 4; ++i)
            s.bars[i] = box(s.box, 262 + 6 * i, 32 - 5 * i, 4, 6 + 5 * i, color::Line);
        onClick(
            s.box,
            [](lv_event_t *e) {
                const Slot *slot = static_cast<Slot *>(lv_event_get_user_data(e));
                if (slot->index == slot->list->m_pressed && slot->index >= 0)
                    slot->list->m_picked(slot->index);
            },
            &s);
        lv_obj_add_event_cb(
            s.box,
            [](lv_event_t *e) {
                const Slot *slot = static_cast<Slot *>(lv_event_get_user_data(e));
                // LVGL already ended the scrolling here
                slot->list->m_pressed = lv_tick_elaps(slot->list->m_movedAt) < StillMs ? -1 : slot->index;
            },
            LV_EVENT_PRESSED, &s);
    }
    lv_obj_add_event_cb(
        m_area,
        [](lv_event_t *e) {
            List *list = static_cast<List *>(lv_event_get_user_data(e));
            list->m_movedAt = lv_tick_get();
            list->refresh();
        },
        LV_EVENT_SCROLL, this);
}

void List::setCount(int count, int scrollY)
{
    m_count = count;
    m_pressed = -1; // the rows changed under the finger
    for (Slot &s : m_slots)
        s.index = -1;
    lv_obj_set_y(m_end, std::max(count * RowHeight - 1, 0));
    lv_obj_update_layout(m_area);
    const int bottom = std::max(count * RowHeight - static_cast<int>(lv_obj_get_height(m_area)), 0);
    lv_obj_scroll_to_y(m_area, std::clamp(scrollY, 0, bottom), LV_ANIM_OFF);
    refresh();
    lv_obj_invalidate(m_area); // other rows, not only moved ones
    m_movedAt = lv_tick_get() - StillMs;
}

void List::renew()
{
    for (Slot &s : m_slots)
        bind(&s, s.index);
}

// Only sets values: runs inside scroll events
void List::refresh()
{
    const int slots = static_cast<int>(m_slots.size());
    const int top = std::max(scrollY(), 0) / RowHeight;
    for (int i = top; i < top + slots; ++i) {
        Slot &s = m_slots[static_cast<size_t>(i % slots)];
        if (s.index != i)
            bind(&s, i);
    }
}

void List::bind(Slot *slot, int index)
{
    slot->index = index;
    lv_obj_set_hidden(slot->box, index >= m_count);
    if (index >= m_count)
        return;
    Row row;
    m_fill(index, &row);
    const int x = row.dot ? 52 : 12;
    const int right = !row.value.empty() ? 190 : row.selected || row.bars >= 0 ? 254 : 288;
    lv_obj_set_y(slot->box, index * RowHeight);
    lv_obj_set_hidden(slot->dot, !row.dot);
    lv_obj_set_style_bg_color(slot->dot, lv_color_hex(parseColor(row.colorHex, color::Background)), 0);
    lv_label_set_text(slot->name, row.name.c_str());
    lv_obj_set_pos(slot->name, x, row.detail.empty() ? 15 : 5);
    lv_obj_set_width(slot->name, right - x);
    lv_label_set_text(slot->detail, row.detail.c_str());
    lv_obj_set_style_text_color(slot->detail, lv_color_hex(row.good ? color::GoodLight : color::Muted), 0);
    lv_obj_set_x(slot->detail, x);
    lv_obj_set_width(slot->detail, right - x);
    lv_label_set_text(slot->value, row.value.c_str());
    lv_obj_set_hidden(slot->mark, !row.selected);
    for (int i = 0; slot->bars[0] && i < 4; ++i) {
        lv_obj_set_hidden(slot->bars[i], row.bars < 0);
        lv_obj_set_style_bg_color(slot->bars[i], lv_color_hex(i < row.bars ? color::PrimaryLight : color::Line), 0);
    }
}

} // namespace osd::ui

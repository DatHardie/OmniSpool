#ifndef OSD_LIST_H
#define OSD_LIST_H

#include <lvgl.h>

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace osd::ui {

// Long list; only the visible rows are objects
class List
{
public:
    static constexpr int RowHeight = 56;
    struct Row
    {
        std::string name, detail, value;
        std::string colorHex; // of the dot
        bool dot = false;
        bool selected = false;
        bool good = false; // detail in green
        int bars = -1; // signal, 0 to 4
    };
    using Fill = std::function<void(int index, Row *row)>;

    // picked runs inside an LVGL event
    // bars: rows may show a signal
    List(lv_obj_t *parent, int y, int height, Fill fill, std::function<void(int)> picked, bool bars = false);
    List(const List &) = delete;
    List &operator=(const List &) = delete;

    void setCount(int count, int scrollY);
    // Fills the visible rows again
    void renew();
    int scrollY() const { return lv_obj_get_scroll_y(m_area); }

private:
    struct Slot
    {
        List *list = nullptr;
        int index = -1;
        lv_obj_t *box = nullptr, *dot = nullptr, *name = nullptr, *detail = nullptr, *value = nullptr, *mark = nullptr;
        lv_obj_t *bars[4] = {};
    };

    void refresh();
    void bind(Slot *slot, int index);

    lv_obj_t *m_area = nullptr;
    lv_obj_t *m_end = nullptr; // keeps the scroll range
    Fill m_fill;
    std::function<void(int)> m_picked;
    std::vector<Slot> m_slots;
    int m_count = 0;
    std::uint32_t m_movedAt = 0;
    int m_pressed = -1; // -1: the touch stopped the list
};

} // namespace osd::ui

#endif // OSD_LIST_H

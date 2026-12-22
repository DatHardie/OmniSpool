#ifndef OSD_KEYS_H
#define OSD_KEYS_H

#include <lvgl.h>

#include <functional>
#include <string>
#include <vector>

namespace osd::ui {

// Keys in the lower half of the screen
class Keys
{
public:
    enum class Layout { Letters, Digits, Symbols, Hex, Number };
    struct Events // run inside an LVGL event
    {
        std::function<void(const std::string &)> typed;
        std::function<void()> erase;
        std::function<void()> ok;
        std::function<void(Layout)> layout; // another one is wanted
    };

    // ascii: no umlauts, for passwords
    Keys(lv_obj_t *parent, Layout layout, bool ascii, Events events);
    Keys(const Keys &) = delete;
    Keys &operator=(const Keys &) = delete;

    void setOk(bool enabled);
    // Capitals for the next letter
    void setShift(bool on);
    bool shift() const { return m_shift; }

private:
    enum class Kind { Text, Shift, Erase, Ok, Letters, Digits, Symbols };
    struct Key
    {
        Keys *keys = nullptr;
        Kind kind = Kind::Text;
        std::string lower, upper;
        lv_obj_t *box = nullptr, *label = nullptr;
    };

    void add(lv_obj_t *parent, int x, int y, int width, const std::string &text);
    void pressed(const Key &key);

    Events m_events;
    std::vector<Key> m_keys; // fixed once built
    lv_obj_t *m_ok = nullptr;
    bool m_shift = false;
};

} // namespace osd::ui

#endif // OSD_KEYS_H

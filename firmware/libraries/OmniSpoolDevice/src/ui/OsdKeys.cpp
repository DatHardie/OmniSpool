#include "OsdKeys.h"

#include "../i18n/OsdTexts.h"
#include "OsdWidgets.h"

#include <utility>

namespace osd::ui {

namespace {

constexpr int Top = 236, RowPitch = 60, KeyHeight = 56, Gap = 2;

struct Cell
{
    const char *text;
    int width;
};
using Rows = std::vector<std::vector<Cell>>;

constexpr char Space[] = " ", Shift[] = LV_SYMBOL_UP, Erase[] = LV_SYMBOL_BACKSPACE, Ok[] = "OK", ToLetters[] = "ABC",
               ToDigits[] = "123", ToSymbols[] = "#+=";

Rows rowsOf(Keys::Layout layout, bool ascii)
{
    const bool german = texts::language() == texts::Language::German;
    switch (layout) {
    case Keys::Layout::Letters:
        return {{{"q", 30}, {"w", 30}, {"e", 30}, {"r", 30}, {"t", 30}, {german ? "z" : "y", 30}, {"u", 30}, {"i", 30},
                 {"o", 30}, {"p", 30}},
                {{"a", 30}, {"s", 30}, {"d", 30}, {"f", 30}, {"g", 30}, {"h", 30}, {"j", 30}, {"k", 30}, {"l", 30}},
                {{Shift, 46}, {german ? "y" : "z", 30}, {"x", 30}, {"c", 30}, {"v", 30}, {"b", 30}, {"n", 30},
                 {"m", 30}, {Erase, 46}},
                german && !ascii ? std::vector<Cell>{{ToDigits, 46}, {"ä", 30}, {"ö", 30}, {"ü", 30}, {Space, 76}, {".", 30},
                                           {Ok, 64}}
                       : std::vector<Cell>{{ToDigits, 62}, {",", 30}, {Space, 124}, {".", 30}, {Ok, 64}}};
    case Keys::Layout::Digits:
        return {{{"1", 30}, {"2", 30}, {"3", 30}, {"4", 30}, {"5", 30}, {"6", 30}, {"7", 30}, {"8", 30}, {"9", 30},
                 {"0", 30}},
                {{"-", 30}, {"/", 30}, {":", 30}, {";", 30}, {"(", 30}, {")", 30}, {"$", 30}, {"&", 30}, {"@", 30},
                 {"\"", 30}},
                {{ToSymbols, 46}, {".", 42}, {",", 42}, {"?", 42}, {"!", 42}, {"'", 42}, {Erase, 46}},
                {{ToLetters, 62}, {Space, 188}, {Ok, 64}}};
    case Keys::Layout::Symbols:
        return {{{"[", 30}, {"]", 30}, {"{", 30}, {"}", 30}, {"#", 30}, {"%", 30}, {"^", 30}, {"*", 30}, {"+", 30},
                 {"=", 30}},
                {{"_", 30}, {"\\", 30}, {"|", 30}, {"~", 30}, {"<", 30}, {">", 30}, {"`", 30}},
                ascii ? std::vector<Cell>{{ToDigits, 46}, {"-", 53}, {"/", 53}, {"@", 53}, {"!", 53}, {Erase, 46}}
                      : std::vector<Cell>{{ToDigits, 46}, {"ä", 53}, {"ö", 53}, {"ü", 53}, {"ß", 53}, {Erase, 46}},
                {{ToLetters, 62}, {",", 30}, {Space, 124}, {".", 30}, {Ok, 64}}};
    case Keys::Layout::Hex:
        return {{{"1", 62}, {"2", 62}, {"3", 62}, {"A", 62}, {"B", 62}},
                {{"4", 62}, {"5", 62}, {"6", 62}, {"C", 62}, {"D", 62}},
                {{"7", 62}, {"8", 62}, {"9", 62}, {"E", 62}, {"F", 62}},
                {{Erase, 126}, {"0", 62}, {Ok, 126}}};
    case Keys::Layout::Number:
        break;
    }
    return {{{"1", 104}, {"2", 104}, {"3", 104}},
            {{"4", 104}, {"5", 104}, {"6", 104}},
            {{"7", 104}, {"8", 104}, {"9", 104}},
            {{Erase, 104}, {"0", 104}, {Ok, 104}}};
}

std::string capital(const std::string &letter)
{
    if (letter.size() == 1 && letter[0] >= 'a' && letter[0] <= 'z')
        return std::string(1, static_cast<char>(letter[0] - 0x20));
    // U+00E0 to U+00FE: 32 below
    if (letter.size() == 2 && letter[0] == '\xC3' && letter != "ß")
        return {letter[0], static_cast<char>(letter[1] - 0x20)};
    return letter;
}

} // namespace

Keys::Keys(lv_obj_t *parent, Layout layout, bool ascii, Events events) : m_events(std::move(events))
{
    lv_obj_t *back = box(parent, 0, Top, 320, 480 - Top, color::Surface);
    const Rows rows = rowsOf(layout, ascii);
    size_t count = 0;
    for (const std::vector<Cell> &row : rows)
        count += row.size();
    m_keys.reserve(count); // events point at the keys
    int y = 4;
    for (const std::vector<Cell> &row : rows) {
        int width = -Gap;
        for (const Cell &cell : row)
            width += cell.width + Gap;
        int x = (320 - width) / 2;
        for (const Cell &cell : row) {
            add(back, x, y, cell.width, cell.text);
            x += cell.width + Gap;
        }
        y += RowPitch;
    }
}

void Keys::add(lv_obj_t *parent, int x, int y, int width, const std::string &text)
{
    Key key;
    key.keys = this;
    key.lower = text;
    key.upper = capital(text);
    key.kind = text == Shift       ? Kind::Shift
               : text == Erase     ? Kind::Erase
               : text == Ok        ? Kind::Ok
               : text == ToLetters ? Kind::Letters
               : text == ToDigits  ? Kind::Digits
               : text == ToSymbols ? Kind::Symbols
                                   : Kind::Text;
    key.box = box(parent, x, y, width, KeyHeight,
                  key.kind == Kind::Text ? color::Raised
                  : key.kind == Kind::Ok ? color::Primary
                                         : color::Line,
                  6);
    key.label = label(key.box, 0, 0, 0, text, Size::Medium, color::Text);
    lv_obj_center(key.label);
    m_keys.push_back(std::move(key));
    Key *stored = &m_keys.back();
    const auto event = [](lv_event_t *e) {
        const Key *k = static_cast<Key *>(lv_event_get_user_data(e));
        k->keys->pressed(*k);
    };
    lv_obj_set_clickable(stored->box, true);
    lv_obj_set_style_bg_color(stored->box, lv_color_hex(color::PrimaryLight), LV_STATE_PRESSED);
    if (stored->kind == Kind::Erase) { // repeats while held
        lv_obj_add_event_cb(stored->box, event, LV_EVENT_SHORT_CLICKED, stored);
        lv_obj_add_event_cb(stored->box, event, LV_EVENT_LONG_PRESSED_REPEAT, stored);
    } else {
        lv_obj_add_event_cb(stored->box, event, LV_EVENT_CLICKED, stored);
    }
    if (stored->kind == Kind::Ok) {
        m_ok = stored->box;
        lv_obj_set_style_bg_color(m_ok, lv_color_hex(color::Raised), LV_STATE_DISABLED);
        lv_obj_set_style_opa(m_ok, LV_OPA_50, LV_STATE_DISABLED);
    }
}

void Keys::pressed(const Key &key)
{
    switch (key.kind) {
    case Kind::Text:
        m_events.typed(m_shift ? key.upper : key.lower);
        break;
    case Kind::Shift:
        setShift(!m_shift);
        break;
    case Kind::Erase:
        m_events.erase();
        break;
    case Kind::Ok:
        m_events.ok();
        break;
    case Kind::Letters:
        m_events.layout(Layout::Letters);
        break;
    case Kind::Digits:
        m_events.layout(Layout::Digits);
        break;
    case Kind::Symbols:
        m_events.layout(Layout::Symbols);
        break;
    }
}

void Keys::setOk(bool enabled)
{
    lv_obj_set_state(m_ok, LV_STATE_DISABLED, !enabled);
}

void Keys::setShift(bool on)
{
    if (on == m_shift)
        return;
    m_shift = on;
    for (const Key &key : m_keys) {
        if (key.kind == Kind::Text && key.lower != key.upper)
            lv_label_set_text(key.label, (on ? key.upper : key.lower).c_str());
        else if (key.kind == Kind::Shift)
            lv_obj_set_style_bg_color(key.box, lv_color_hex(on ? color::Primary : color::Line), 0);
    }
}

} // namespace osd::ui

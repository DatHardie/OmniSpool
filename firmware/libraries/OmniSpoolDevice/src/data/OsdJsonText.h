#ifndef OSD_JSONTEXT_H
#define OSD_JSONTEXT_H

#include <cstddef>
#include <string>
#include <string_view>

namespace osd {

// JSON read in place, without a tree
// 16,500 products: a tree takes 5 s more
// A Value of the Osc...Json.h templates
class JsonText
{
public:
    // text: stays; good: false at the first error
    JsonText(std::string_view text, bool *good) : m_text(text), m_good(good) {}

    bool isAbsent() const { return m_text.empty() || first() == 'n'; }
    bool isObject() const { return first() == '{'; }
    bool isArray() const { return first() == '['; }
    bool isString() const { return first() == '"'; }
    bool isNumber() const { return first() == '-' || (first() >= '0' && first() <= '9'); }
    std::string text() const;
    double number() const;

    // use: false: enough
    template <typename Use>
    bool each(Use use) const
    {
        std::size_t at = 1;
        JsonText value({}, m_good);
        for (bool more = isArray() && !isEmpty(); more; more = goesOn(&at)) {
            if (!valueAt(&at, &value))
                break;
            if (!use(value))
                return false;
        }
        return true;
    }
    // Keys without escapes, in their order
    template <typename Use>
    void members(Use use) const
    {
        std::size_t at = 1;
        JsonText key({}, m_good), value({}, m_good);
        for (bool more = isObject() && !isEmpty(); more; more = goesOn(&at)) {
            if (!valueAt(&at, &key) || !key.isString() || !colonAt(&at) || !valueAt(&at, &value)) {
                *m_good = false;
                break;
            }
            use(key.m_text.substr(1, key.m_text.size() - 2), value);
        }
    }

private:
    char first() const { return m_text.empty() ? '\0' : m_text.front(); }
    bool isEmpty() const; // brackets only
    void skipSpace(std::size_t *at) const;
    bool valueAt(std::size_t *at, JsonText *value) const;
    bool colonAt(std::size_t *at) const;
    bool goesOn(std::size_t *at) const; // after a value

    std::string_view m_text; // of this value
    bool *m_good;
};

} // namespace osd

#endif // OSD_JSONTEXT_H

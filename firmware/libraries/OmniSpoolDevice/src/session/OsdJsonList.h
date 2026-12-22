#ifndef OSD_JSONLIST_H
#define OSD_JSONLIST_H

#include <cstddef>
#include <functional>
#include <string>
#include <utility>

namespace osd {

// Cuts a long JSON array into its elements
// Holds one element, does not check it
class JsonList
{
public:
    // false: stop, the list is bad
    using Element = std::function<bool(const std::string &json)>;

    JsonList(std::size_t maxElement, Element element) : m_max(maxElement), m_element(std::move(element)) {}

    // Any piece of the text; false: bad list
    bool feed(const char *data, std::size_t size);
    bool isComplete() const { return m_state == State::End; }

private:
    enum class State { Start, First, Next, Element, End, Bad };

    bool take(char c);

    std::size_t m_max;
    Element m_element;
    State m_state = State::Start;
    std::string m_text;
    int m_depth = 0;
    bool m_quoted = false, m_escaped = false;
};

} // namespace osd

#endif // OSD_JSONLIST_H

#include "OscJsonList.h"

namespace osc {

bool JsonList::feed(const char *data, std::size_t size)
{
    for (std::size_t i = 0; i < size && m_state != State::Bad; ++i) {
        // What take() only appends, in one go
        std::size_t plain = i;
        if (m_quoted) {
            while (!m_escaped && plain < size && data[plain] != '"' && data[plain] != '\\')
                ++plain;
        } else if (m_depth > 0) {
            const auto counts = [](char c) { return c == '"' || c == '{' || c == '}' || c == '[' || c == ']'; };
            while (plain < size && !counts(data[plain]))
                ++plain;
        }
        m_text.append(data + i, plain - i);
        i = plain;
        if (m_text.size() > m_max || (i < size && !take(data[i])))
            m_state = State::Bad;
    }
    return m_state != State::Bad;
}

bool JsonList::take(char c)
{
    const bool space = c == ' ' || c == '\t' || c == '\r' || c == '\n';
    switch (m_state) {
    case State::Start:
        if (c == '[')
            m_state = State::First;
        return space || c == '[';
    case State::First:
    case State::Next:
        if (space)
            return true;
        if (c == ']') {
            const bool empty = m_state == State::First;
            m_state = State::End;
            return empty; // else a comma too many
        }
        m_state = State::Element;
        m_text.clear();
        break;
    case State::Element:
        break;
    case State::End:
        return space;
    case State::Bad:
        return false;
    }
    if (m_quoted) {
        if (m_escaped)
            m_escaped = false;
        else if (c == '\\')
            m_escaped = true;
        else if (c == '"')
            m_quoted = false;
    } else if (m_depth == 0 && (c == ',' || c == ']')) {
        m_state = c == ',' ? State::Next : State::End;
        return !m_text.empty() && m_element(m_text);
    } else if (c == '"') {
        m_quoted = true;
    } else if (c == '{' || c == '[') {
        ++m_depth;
    } else if ((c == '}' || c == ']') && --m_depth < 0) {
        return false;
    }
    m_text += c;
    return m_text.size() <= m_max;
}

} // namespace osc

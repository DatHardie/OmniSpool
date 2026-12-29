#include "OscTree.h"

#if OSC_DATA_PROJECTS
#include "OscStrings.h"

#include <algorithm>

// YAML 1.1 as PyYAML's SafeLoader reads it
namespace osc {
namespace {

using Kind = Tree::Kind;

bool isDigit(char c)
{
    return c >= '0' && c <= '9';
}

bool isOneOf(std::string_view text, std::initializer_list<std::string_view> list)
{
    return std::find(list.begin(), list.end(), text) != list.end();
}

bool only(std::string_view chars, std::string_view text)
{
    return !text.empty() && text.find_first_not_of(chars) == std::string_view::npos;
}

constexpr std::string_view Digits = "0123456789", WithBars = "0123456789_";

// 1:30, counts in sixties
bool isSixties(std::string_view text)
{
    std::size_t colon = text.find(':');
    if (colon == std::string_view::npos || !only(WithBars, text.substr(0, colon)))
        return false;
    while (colon != std::string_view::npos) {
        const std::size_t next = text.find(':', colon + 1);
        const std::string_view part = text.substr(colon + 1, next == std::string_view::npos ? next : next - colon - 1);
        if (!only(Digits, part) || part.size() > 2 || (part.size() == 2 && part[0] > '5'))
            return false;
        colon = next;
    }
    return true;
}

// 2026-01-31, also with a time
bool isDate(std::string_view text)
{
    std::size_t at = 0;
    const auto digits = [&](std::size_t min, std::size_t max) {
        const std::size_t from = at;
        while (at < text.size() && at - from < max && isDigit(text[at]))
            ++at;
        return at - from >= min;
    };
    const auto one = [&](std::string_view chars) {
        const bool found = at < text.size() && chars.find(text[at]) != std::string_view::npos;
        at += found ? 1 : 0;
        return found;
    };
    const auto blanks = [&] {
        const std::size_t from = at;
        while (one(" \t"))
            ;
        return at > from;
    };
    if (text.size() == 10 && digits(4, 4) && one("-") && digits(2, 2) && one("-") && digits(2, 2))
        return true;
    at = 0;
    if (!digits(4, 4) || !one("-") || !digits(1, 2) || !one("-") || !digits(1, 2) || !(one("Tt") || blanks())
        || !digits(1, 2) || !one(":") || !digits(2, 2) || !one(":") || !digits(2, 2))
        return false;
    if (one("."))
        digits(0, text.size());
    if (at == text.size())
        return true;
    blanks();
    if (!one("Z") && (!one("+-") || !digits(1, 2) || (one(":") && !digits(2, 2))))
        return false;
    return at == text.size();
}

// Kind of a plain word; cleans up numbers
Kind kindOf(char *word, std::size_t *size)
{
    const std::string_view text(word, *size);
    if (isOneOf(text, {"", "~", "null", "Null", "NULL"}))
        return Kind::Null;
    if (isOneOf(text, {"yes", "Yes", "YES", "no", "No", "NO", "true", "True", "TRUE", "false", "False", "FALSE", "on",
                       "On", "ON", "off", "Off", "OFF"}))
        return Kind::Bool;
    if (isOneOf(text, {"<<", "=", ".nan", ".NaN", ".NAN"}))
        return Kind::Other;
    const bool sign = text[0] == '+' || text[0] == '-';
    const std::string_view plain = text.substr(sign ? 1 : 0);
    if (isOneOf(plain, {".inf", ".Inf", ".INF"}))
        return Kind::Other;
    if (plain.empty() || !(isDigit(plain[0]) || (plain[0] == '.' && !sign && plain.size() > 1 && isDigit(plain[1]))))
        return Kind::String;
    const std::size_t point = plain.find('.');
    const std::string_view front = plain.substr(0, point);
    std::string_view decimals = point == std::string_view::npos ? std::string_view() : plain.substr(point + 1);
    if (const std::size_t e = decimals.find_first_of("eE"); e != std::string_view::npos) {
        const std::string_view power = decimals.substr(e + 1);
        if (power.size() < 2 || (power[0] != '+' && power[0] != '-') || !only(Digits, power.substr(1)))
            return Kind::String;
        decimals = decimals.substr(0, e);
    }
    if (!decimals.empty() && !only(WithBars, decimals))
        return !sign && isDate(plain) ? Kind::Other : Kind::String;
    // Numbers that nobody writes there
    const bool whole = point == std::string_view::npos, zero = front.size() > 1 && front[0] == '0';
    if (isSixties(front) && !(whole && zero))
        return Kind::Other;
    if (whole && zero
        && (only("01234567_", front.substr(1)) || (front[1] == 'b' && only("01_", front.substr(2)))
            || (front[1] == 'x' && only("0123456789abcdefABCDEF_", front.substr(2)))))
        return Kind::Other;
    if ((!front.empty() && !only(WithBars, front)) || (whole && zero))
        return !sign && isDate(plain) ? Kind::Other : Kind::String;
    char *const end = std::remove_if(word, word + *size, [](char c) { return c == '_'; });
    if (word[0] == '+')
        word[0] = '0';
    *size = std::size_t(end - word);
    return Kind::Number;
}

class YamlText
{
public:
    YamlText(std::string *text, Tree *tree) : m_text(*text), m_tree(tree) {}

    bool parse()
    {
        std::uint32_t last = 0;
        if (!nextLine())
            return false;
        if (m_column == 0 && isMarker("---")) {
            m_at += 3;
            if (!nextLine() || (m_at < m_text.size() && !m_newLine))
                return false; // more on the same line
        }
        if (m_at >= m_text.size()) {
            m_tree.add(0, &last, {});
            return true;
        }
        if (isMarker("...") || !node(0, &last, {}, -1, 0))
            return false;
        if (m_column == 0 && isMarker("..."))
            m_at += 3;
        return nextLine() && m_at >= m_text.size() && !m_tree.isFull();
    }

private:
    static constexpr int MaxDepth = 16;

    char here(std::size_t ahead = 0) const { return m_at + ahead < m_text.size() ? m_text[m_at + ahead] : '\n'; }
    static bool isBlank(char c) { return c == ' ' || c == '\n' || c == '\t'; }
    static bool isFlow(char c) { return std::string_view(",[]{}").find(c) != std::string_view::npos; }
    bool isMarker(std::string_view marker) const
    {
        return m_text.compare(m_at, 3, marker) == 0 && isBlank(here(3));
    }
    bool isDash() const { return here() == '-' && isBlank(here(1)); }
    // No plain word starts like this
    bool isIndicator() const
    {
        return std::string_view(",[]{}#&*!|>'\"%@`").find(here()) != std::string_view::npos
               || (std::string_view("-?:").find(here()) != std::string_view::npos && isBlank(here(1)));
    }

    // Past blanks and comments to the next content
    // m_column: its place in the line
    bool nextLine()
    {
        m_newLine = m_at == 0;
        std::size_t start = m_text.rfind('\n', m_at ? m_at - 1 : 0);
        start = m_at == 0 || start == std::string::npos ? 0 : start + 1;
        for (; m_at < m_text.size(); ++m_at) {
            const char c = m_text[m_at];
            if (c == '\n') {
                start = m_at + 1;
                m_newLine = true;
            } else if (c == '#' && (m_at == start || isBlank(m_text[m_at - 1]))) {
                m_at = std::min(m_text.find('\n', m_at), m_text.size()) - 1;
            } else if (c == '\t') {
                return false;
            } else if (c != ' ') {
                break;
            }
        }
        m_column = int(m_at - start);
        return true;
    }

    // From its first character to the next content
    // Lines of it lie further right than outer
    bool node(std::uint32_t parent, std::uint32_t *last, std::string_view key, int outer, int depth)
    {
        if (depth > MaxDepth)
            return false;
        const std::uint32_t index = m_tree.add(parent, last, key);
        if (isDash())
            return list(index, depth);
        const std::size_t start = m_at;
        std::string_view first;
        if (keyHere(&first))
            return map(index, first, depth);
        m_at = start;
        return scalar(index, outer, depth);
    }

    // "key:"; else false, somewhere
    bool keyHere(std::string_view *out)
    {
        const char c = here();
        if (c == '"' || c == '\'') {
            const std::size_t start = m_at;
            if (!isQuotedKey())
                return false;
            m_at = start;
            if (!quoted(out))
                return false;
        } else if (isIndicator()) {
            return false;
        } else {
            const std::size_t start = m_at;
            std::size_t end = start;
            for (; here() != '\n' && !(here() == ':' && isBlank(here(1))); ++m_at) {
                if (here() == '#' && m_at > start && isBlank(m_text[m_at - 1]))
                    return false;
                if (!isBlank(here()))
                    end = m_at + 1;
            }
            *out = std::string_view(m_text).substr(start, end - start);
        }
        while (here() == ' ')
            ++m_at;
        return here() == ':' && isBlank(here(1));
    }

    // Looks only: quoted() changes the text
    bool isQuotedKey() const
    {
        const char quote = here();
        std::size_t at = m_at + 1;
        for (; at < m_text.size() && m_text[at] != '\n'; ++at) {
            if (quote == '"' && m_text[at] == '\\')
                ++at;
            else if (m_text[at] == quote && quote == '\'' && at + 1 < m_text.size() && m_text[at + 1] == quote)
                ++at;
            else if (m_text[at] == quote)
                break;
        }
        at = at < m_text.size() && m_text[at] == quote ? m_text.find_first_not_of(' ', at + 1) : std::string::npos;
        return at != std::string::npos && m_text[at] == ':' && (at + 1 == m_text.size() || isBlank(m_text[at + 1]));
    }

    bool map(std::uint32_t index, std::string_view key, int depth)
    {
        const int column = m_column;
        std::uint32_t last = 0;
        m_tree.set(index, Kind::Map);
        for (;;) {
            // At the colon behind the key
            ++m_at;
            if (!nextLine())
                return false;
            const bool below = m_newLine || m_at >= m_text.size();
            if (below && (m_at >= m_text.size() || m_column < column || (m_column == column && !isDash())))
                m_tree.add(index, &last, key); // null
            else if (below ? !node(index, &last, key, column, depth + 1)
                           : isDash() || !scalar(m_tree.add(index, &last, key), column, depth))
                return false;
            if (m_at >= m_text.size() || m_column < column || (m_column == 0 && isMarker("...")))
                return true;
            if (m_column > column || isDash() || !keyHere(&key))
                return false;
        }
    }

    bool list(std::uint32_t index, int depth)
    {
        const int column = m_column;
        std::uint32_t last = 0;
        m_tree.set(index, Kind::List);
        while (m_at < m_text.size() && m_column == column && isDash()) {
            ++m_at;
            if (!nextLine())
                return false;
            if (m_at >= m_text.size() || (m_newLine && m_column <= column))
                m_tree.add(index, &last, {}); // null
            else if (!node(index, &last, {}, column, depth + 1))
                return false;
        }
        return m_at >= m_text.size() || m_column <= column;
    }

    // Not a list or map of lines
    bool scalar(std::uint32_t index, int outer, int depth)
    {
        const char c = here();
        std::string_view text;
        if (c == '|' || c == '>') {
            if (!block(outer, &text))
                return false;
            m_tree.set(index, Kind::String, text);
            return true;
        }
        if (c == '[' || c == '{') {
            if (!flow(index, depth))
                return false;
        } else if (c == '"' || c == '\'') {
            if (!quoted(&text))
                return false;
            m_tree.set(index, Kind::String, text);
        } else if (!plain(index, outer, false)) {
            return false;
        }
        return nextLine() && (m_newLine || m_at >= m_text.size());
    }

    // Lines become words, empty lines line ends
    // At a line's end; to: the text's end
    std::size_t fold(std::size_t to)
    {
        std::size_t ends = 0;
        while (m_at < m_text.size() && isBlank(m_text[m_at]))
            ends += m_text[m_at++] == '\n' ? 1 : 0;
        if (ends == 1)
            m_text[to++] = ' ';
        for (; ends > 1; --ends)
            m_text[to++] = '\n';
        return to;
    }

    bool plain(std::uint32_t index, int outer, bool inFlow)
    {
        if (isIndicator() || (inFlow && here() == '?'))
            return false;
        const std::size_t from = m_at;
        std::size_t to = from, end = from; // end: without blanks
        for (;;) {
            for (; here() != '\n'; ++m_at) {
                const char c = here();
                if (c == '#' && isBlank(m_text[m_at - 1]))
                    break;
                if (c == ':' && (isBlank(here(1)) || (inFlow && isFlow(here(1))))) {
                    if (!inFlow)
                        return false; // a key inside of a value
                    break;
                }
                if (inFlow && isFlow(c))
                    break;
                m_text[to++] = c;
                if (!isBlank(c))
                    end = to;
            }
            if (here() != '\n' || m_at >= m_text.size())
                break;
            // The next line, if it lies further right
            const std::size_t stop = m_at;
            std::size_t next = m_at, start = m_at;
            for (; next < m_text.size() && isBlank(m_text[next]); ++next)
                start = m_text[next] == '\n' ? next + 1 : start;
            if (next >= m_text.size() || m_text[next] == '#' || (!inFlow && int(next - start) <= outer)
                || (inFlow && isFlow(m_text[next]))
                || (next == start && (m_text.compare(next, 3, "---") == 0 || m_text.compare(next, 3, "...") == 0))) {
                m_at = stop;
                break;
            }
            to = end = fold(end);
        }
        std::size_t size = end - from;
        const Kind kind = kindOf(&m_text[from], &size);
        const std::string_view text = std::string_view(m_text).substr(from, size);
        const bool yes = kind == Kind::Bool && ((text[0] | 32) == 'y' || (text[0] | 32) == 't' || (text[1] | 32) == 'n');
        m_tree.set(index, kind, kind == Kind::Bool ? yes ? "true" : "false" : kind == Kind::Null ? "" : text);
        return true;
    }

    // Decoded in place
    bool quoted(std::string_view *out)
    {
        const char quote = m_text[m_at++];
        const std::size_t from = m_at;
        std::size_t to = from, end = from; // end: without blanks
        while (m_at < m_text.size()) {
            const char c = m_text[m_at];
            if (c == quote) {
                ++m_at;
                if (quote == '\'' && here() == quote && m_at < m_text.size()) {
                    m_text[to++] = quote;
                    end = to;
                    ++m_at;
                    continue;
                }
                *out = std::string_view(m_text).substr(from, to - from);
                return true;
            }
            if (c == '\n') {
                to = end = fold(end);
                continue;
            }
            ++m_at;
            if (c == '\\' && quote == '"') {
                if (!escape(&to))
                    return false;
                end = to;
                continue;
            }
            m_text[to++] = c;
            if (!isBlank(c))
                end = to;
        }
        return false;
    }

    // Behind the backslash
    bool escape(std::size_t *to)
    {
        static constexpr std::string_view Names = "0abtnvfre \"/\\N_LP";
        static constexpr char32_t Codes[] = {0, 7, 8, 9, 10, 11, 12, 13, 27, ' ', '"', '/', '\\', 0x85, 0xA0, 0x2028, 0x2029};
        const char name = here();
        if (m_at++ >= m_text.size())
            return false;
        if (name == '\n') { // the line goes on
            while (m_at < m_text.size() && isBlank(m_text[m_at]))
                ++m_at;
            return true;
        }
        char32_t code = 0;
        if (const std::size_t i = Names.find(name); i != std::string_view::npos) {
            code = Codes[i];
        } else {
            const int digits = name == 'x' ? 2 : name == 'u' ? 4 : name == 'U' ? 8 : 0;
            for (int i = 0; i < digits; ++i, ++m_at) {
                const char c = here(), low = char(c | 32);
                if (!isDigit(c) && (low < 'a' || low > 'f'))
                    return false;
                code = code << 4 | char32_t(isDigit(c) ? c - '0' : low - 'a' + 10);
            }
            if (digits == 0 || code > 0x10FFFF || (code >= 0xD800 && code <= 0xDFFF))
                return false;
        }
        char bytes[4];
        const std::size_t size = putUtf8(code, bytes);
        if (*to + size > m_at)
            return false; // no room; nobody writes so many
        std::copy(bytes, bytes + size, m_text.begin() + std::ptrdiff_t(*to));
        *to += size;
        return true;
    }

    // | keeps the lines, > folds them
    bool block(int outer, std::string_view *out)
    {
        const bool folded = m_text[m_at++] == '>';
        char chomp = ' ';
        int indent = 0, blank = 0; // longest blank line in front
        for (; here() != '\n' && here() != ' '; ++m_at) {
            if (here() == '+' || here() == '-')
                chomp = here();
            else if (here() >= '1' && here() <= '9')
                indent = std::max(outer, 0) + here() - '0';
            else
                return false;
        }
        while (here() == ' ')
            ++m_at;
        if (here() == '#')
            m_at = std::min(m_text.find('\n', m_at), m_text.size());
        if (here() != '\n')
            return false;
        const std::size_t from = m_at;
        std::size_t to = from, breaks = 0; // line ends not written yet
        bool any = false, wordBefore = false;
        while (m_at < m_text.size()) {
            const std::size_t start = m_at + 1; // of the next line
            breaks += m_at > from ? 1 : 0;
            std::size_t at = start;
            while (at < m_text.size() && m_text[at] == ' ' && (indent == 0 || at < start + std::size_t(indent)))
                ++at;
            if (at < m_text.size() && m_text[at] != '\n') {
                const int column = int(at - start);
                if (indent == 0 ? column <= std::max(outer, 0) || column < blank : column < indent)
                    break;
                indent = column;
                const std::size_t end = std::min(m_text.find('\n', at), m_text.size());
                const bool word = m_text[at] != ' ' && m_text[at] != '\t';
                if (folded && wordBefore && word && --breaks == 0)
                    m_text[to++] = ' ';
                for (; breaks > 0; --breaks)
                    m_text[to++] = '\n';
                std::copy(m_text.begin() + std::ptrdiff_t(at), m_text.begin() + std::ptrdiff_t(end),
                          m_text.begin() + std::ptrdiff_t(to));
                to += end - at;
                any = true;
                wordBefore = word;
                at = end;
            } else {
                blank = std::max(blank, int(at - start));
            }
            m_at = at;
        }
        if (chomp != '+')
            breaks = chomp == ' ' && any ? std::min<std::size_t>(breaks, 1) : 0;
        for (; breaks > 0; --breaks)
            m_text[to++] = '\n';
        *out = std::string_view(m_text).substr(from, to - from);
        return nextLine();
    }

    // From [ or { to behind its end
    bool flow(std::uint32_t index, int depth)
    {
        const bool isMap = m_text[m_at++] == '{';
        const char end = isMap ? '}' : ']';
        std::uint32_t last = 0;
        m_tree.set(index, isMap ? Kind::Map : Kind::List);
        for (;;) {
            if (depth > MaxDepth || !nextLine())
                return false;
            if (here() == end && m_at < m_text.size()) {
                ++m_at;
                return true;
            }
            std::string_view key;
            if (isMap) {
                if (here() == '"' || here() == '\'') {
                    if (!quoted(&key))
                        return false;
                } else if (isIndicator() || here() == '?') {
                    return false;
                } else {
                    const std::size_t from = m_at;
                    std::size_t to = from;
                    while (here() != '\n' && !isFlow(here()) && !(here() == ':' && (isBlank(here(1)) || isFlow(here(1))))) {
                        ++m_at;
                        to = isBlank(m_text[m_at - 1]) ? to : m_at;
                    }
                    key = std::string_view(m_text).substr(from, to - from);
                }
                if (!nextLine() || here() != ':')
                    return false;
                ++m_at;
                if (!nextLine())
                    return false;
            }
            const std::uint32_t item = m_tree.add(index, &last, key);
            const char c = here();
            std::string_view text;
            if (c == '[' || c == '{') {
                if (!flow(item, depth + 1))
                    return false;
            } else if (c == '"' || c == '\'') {
                if (!quoted(&text))
                    return false;
                m_tree.set(item, Kind::String, text);
            } else if (!(isMap && (c == ',' || c == end)) && !plain(item, -1, true)) {
                return false;
            }
            if (!nextLine() || (here() != ',' && here() != end))
                return false;
            m_at += here() == ',' ? 1 : 0;
        }
    }

    std::string &m_text;
    TreeBuilder m_tree;
    std::size_t m_at = 0;
    int m_column = 0;
    bool m_newLine = false; // the content began a line
};

} // namespace

bool Tree::parseYaml(std::string *text)
{
    if (!isUtf8(*text))
        return false;
    text->erase(std::remove(text->begin(), text->end(), '\r'), text->end());
    return YamlText(text, this).parse();
}

} // namespace osc
#endif // OSC_DATA_PROJECTS

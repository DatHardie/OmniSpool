#include "OscTree.h"

#if OSC_DATA_PROJECTS

#include <algorithm>
#include <array>
#include <utility>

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

// What a character may mean, one bit each
enum Meaning : std::uint8_t {
    Blank = 1,
    Flow = 2,
    Sign = 4,       // no plain word starts like this
    SignAlone = 8,  // the same, with a blank behind it
    PlainStop = 16, // may end a plain word
    QuoteStop = 32,
    Special = 64, // else a plain word is a text
};

constexpr std::array<std::uint8_t, 256> meanings()
{
    std::array<std::uint8_t, 256> all{};
    constexpr std::pair<std::string_view, std::uint8_t> List[] = {
        {" \n\t", Blank}, {",[]{}", Flow}, {",[]{}#&*!|>'\"%@`", Sign}, {"-?:", SignAlone}, {"\n:#", PlainStop},
        {"\n\\'\"", QuoteStop}, {"0123456789+-.~<=nNyYtTfFoO", Special},
    };
    for (const auto &entry : List) {
        for (const char c : entry.first)
            all[static_cast<unsigned char>(c)] = std::uint8_t(all[static_cast<unsigned char>(c)] | entry.second);
    }
    return all;
}

constexpr std::array<std::uint8_t, 256> Meanings = meanings();

inline bool is(char c, int meaning)
{
    return (Meanings[static_cast<unsigned char>(c)] & meaning) != 0;
}

// 1000 or 1.75: most numbers are like that
bool isSimpleNumber(std::string_view text)
{
    std::size_t at = 0, points = 0;
    for (; at < text.size() && (isDigit(text[at]) || (text[at] == '.' && points++ == 0)); ++at)
        ;
    return at == text.size() && isDigit(text[0]) && (text[0] != '0' || text.size() == 1 || text[1] == '.');
}

// Starts with a letter, but no special word
bool isOtherWord(std::string_view text)
{
    const char first = char(text[0] | 32), second = text.size() > 1 ? char(text[1] | 32) : ' ';
    if (first < 'a')
        return false;
    constexpr std::string_view Starts = "yenutrfaonofno";
    for (std::size_t i = 0; text.size() <= 5 && i < Starts.size(); i += 2) {
        if (first == Starts[i] && second == Starts[i + 1])
            return false;
    }
    return first != '~';
}

// Kind of a plain word; cleans up numbers
Kind kindOf(char *word, std::size_t *size)
{
    const std::string_view text(word, *size);
    if (!text.empty() && (!is(text[0], Special) || isOtherWord(text)))
        return Kind::String;
    if (!text.empty() && isSimpleNumber(text))
        return Kind::Number;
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
    // text: with Padding line ends behind it
    YamlText(std::string *text, Tree *tree)
        : m_begin(&(*text)[0]), m_end(m_begin + text->size() - Padding), m_at(m_begin), m_line(m_begin), m_tree(tree)
    {
    }

    static constexpr std::size_t Padding = 4;

    bool parse()
    {
        std::uint32_t last = 0;
        if (!nextLine())
            return false;
        if (m_column == 0 && isMarker("---")) {
            m_at += 3;
            if (!nextLine() || (m_at < m_end && !m_newLine))
                return false; // more on the same line
        }
        if (m_at >= m_end) {
            m_tree.add(0, &last, {});
            return true;
        }
        if (isMarker("...") || !node(0, &last, {}, -1, 0))
            return false;
        if (m_column == 0 && isMarker("..."))
            m_at += 3;
        return nextLine() && m_at >= m_end && !m_tree.isFull();
    }

private:
    static constexpr int MaxDepth = 16;

    static bool isBlank(char c) { return is(c, Blank); }
    static bool isFlow(char c) { return is(c, Flow); }
    static std::string_view between(const char *from, const char *to) { return {from, std::size_t(to - from)}; }
    static bool startsWith(const char *at, std::string_view three) { return std::string_view(at, 3) == three; }
    static char *withoutBlanks(char *from, char *to)
    {
        while (to > from && isBlank(to[-1]))
            --to;
        return to;
    }
    // At the latest the padding
    static char *lineEnd(char *at)
    {
        while (*at != '\n')
            ++at;
        return at;
    }
    bool isMarker(std::string_view marker) const { return startsWith(m_at, marker) && isBlank(m_at[3]); }
    bool isDash() const { return *m_at == '-' && isBlank(m_at[1]); }
    // No plain word starts like this
    bool isIndicator() const { return is(*m_at, Sign) || (is(*m_at, SignAlone) && isBlank(m_at[1])); }

    // Past blanks and comments to the next content
    // m_column: its place in the line
    bool nextLine()
    {
        m_newLine = m_at == m_begin;
        char *at = m_at;
        for (;; ++at) {
            const char c = *at;
            if (c == ' ')
                continue;
            if (c == '\n') {
                if (at >= m_end)
                    break;
                m_line = at + 1;
                m_newLine = true;
            } else if (c == '#' && (at == m_line || isBlank(at[-1]))) {
                at = lineEnd(at) - 1;
            } else if (c == '\t') {
                return false;
            } else {
                break;
            }
        }
        m_at = at;
        m_column = int(at - m_line);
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
        char *const start = m_at;
        std::string_view first;
        if (keyHere(&first))
            return map(index, first, depth);
        m_at = start;
        return scalar(index, outer, depth);
    }

    // "key:"; else false, somewhere
    bool keyHere(std::string_view *out)
    {
        if (*m_at == '"' || *m_at == '\'') {
            char *const start = m_at;
            if (!isQuotedKey())
                return false;
            m_at = start;
            if (!quoted(out))
                return false;
        } else if (isIndicator()) {
            return false;
        } else {
            char *const start = m_at;
            char *at = start;
            for (;; ++at) {
                while (!is(*at, PlainStop))
                    ++at;
                if (*at == '\n' || (*at == ':' && isBlank(at[1])))
                    break;
                if (*at == '#' && at > start && isBlank(at[-1]))
                    return false;
            }
            *out = between(start, withoutBlanks(start, at));
            m_at = at;
        }
        while (*m_at == ' ')
            ++m_at;
        return *m_at == ':' && isBlank(m_at[1]);
    }

    // Looks only: quoted() changes the text
    bool isQuotedKey() const
    {
        const char quote = *m_at;
        const char *at = m_at + 1;
        for (; at < m_end && *at != '\n'; ++at) {
            if (quote == '"' && *at == '\\')
                ++at;
            else if (*at == quote && quote == '\'' && at[1] == quote)
                ++at;
            else if (*at == quote)
                break;
        }
        if (at >= m_end || *at != quote)
            return false;
        do {
            ++at;
        } while (*at == ' ');
        return *at == ':' && isBlank(at[1]);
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
            const bool below = m_newLine || m_at >= m_end;
            if (below && (m_at >= m_end || m_column < column || (m_column == column && !isDash())))
                m_tree.add(index, &last, key); // null
            else if (below ? !node(index, &last, key, column, depth + 1)
                           : isDash() || !scalar(m_tree.add(index, &last, key), column, depth))
                return false;
            if (m_at >= m_end || m_column < column || (m_column == 0 && isMarker("...")))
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
        while (m_at < m_end && m_column == column && isDash()) {
            ++m_at;
            if (!nextLine())
                return false;
            if (m_at >= m_end || (m_newLine && m_column <= column))
                m_tree.add(index, &last, {}); // null
            else if (!node(index, &last, {}, column, depth + 1))
                return false;
        }
        return m_at >= m_end || m_column <= column;
    }

    // Not a list or map of lines
    bool scalar(std::uint32_t index, int outer, int depth)
    {
        const char c = *m_at;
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
        return nextLine() && (m_newLine || m_at >= m_end);
    }

    // To the next word; number of line ends
    std::size_t skipBlanks()
    {
        std::size_t ends = 0;
        for (; m_at < m_end && isBlank(*m_at); ++m_at) {
            if (*m_at == '\n') {
                m_line = m_at + 1;
                ++ends;
            }
        }
        return ends;
    }

    // Lines become words, empty lines line ends
    // At a line's end; to: the text's end
    char *fold(char *to)
    {
        std::size_t ends = skipBlanks();
        if (ends == 1)
            *to++ = ' ';
        for (; ends > 1; --ends)
            *to++ = '\n';
        return to;
    }

    bool plain(std::uint32_t index, int outer, bool inFlow)
    {
        if (isIndicator() || (inFlow && *m_at == '?'))
            return false;
        char *const from = m_at;
        char *end = from; // of the text, without blanks
        const int stops = inFlow ? PlainStop | Flow : PlainStop;
        for (;;) {
            char *const start = m_at;
            char *at = start;
            for (;; ++at) {
                while (!is(*at, stops))
                    ++at;
                if (*at == '\n' || (*at == '#' && isBlank(at[-1])) || (inFlow && isFlow(*at)))
                    break;
                if (*at == ':' && (isBlank(at[1]) || (inFlow && isFlow(at[1])))) {
                    if (!inFlow)
                        return false; // a key inside of a value
                    break;
                }
            }
            char *const stop = withoutBlanks(start, at);
            end = end == start ? stop : std::copy(start, stop, end);
            m_at = at;
            if (at >= m_end || *at != '\n')
                break;
            // The next line, if it lies further right
            const char *next = at, *line = at;
            for (; next < m_end && isBlank(*next); ++next)
                line = *next == '\n' ? next + 1 : line;
            if (next >= m_end || *next == '#' || (!inFlow && int(next - line) <= outer) || (inFlow && isFlow(*next))
                || (next == line && (startsWith(next, "---") || startsWith(next, "..."))))
                break;
            end = fold(end);
        }
        std::size_t size = std::size_t(end - from);
        const Kind kind = kindOf(from, &size);
        const std::string_view text(from, size);
        const bool yes = kind == Kind::Bool && ((text[0] | 32) == 'y' || (text[0] | 32) == 't' || (text[1] | 32) == 'n');
        m_tree.set(index, kind, kind == Kind::Bool ? yes ? "true" : "false" : kind == Kind::Null ? "" : text);
        return true;
    }

    // Decoded in place
    bool quoted(std::string_view *out)
    {
        const char quote = *m_at++;
        char *const from = m_at;
        char *to = from, *kept = from; // kept: with its blanks
        while (m_at < m_end) {
            char *at = m_at;
            while (!is(*at, QuoteStop))
                ++at;
            to = to == m_at ? at : std::copy(m_at, at, to);
            m_at = at;
            if (at >= m_end)
                break;
            if (*at == '\n') {
                to = kept = fold(withoutBlanks(kept, to));
                continue;
            }
            ++m_at;
            if (*at == '\\' && quote == '"') {
                if (!escape(&to))
                    return false;
                kept = to;
                continue;
            }
            if (*at == quote) {
                if (quote == '"' || *m_at != quote) {
                    *out = between(from, to);
                    return true;
                }
                ++m_at; // two of them mean one
                kept = to + 1;
            }
            *to++ = *at;
        }
        return false;
    }

    // Behind the backslash
    bool escape(char **to)
    {
        static constexpr std::string_view Names = "0abtnvfre \"/\\N_LP";
        static constexpr char32_t Codes[] = {0, 7, 8, 9, 10, 11, 12, 13, 27, ' ', '"', '/', '\\', 0x85, 0xA0, 0x2028, 0x2029};
        if (m_at >= m_end)
            return false;
        if (*m_at == '\n') { // the line goes on
            skipBlanks();
            return true;
        }
        const char name = *m_at++;
        char32_t code = 0;
        if (const std::size_t i = Names.find(name); i != std::string_view::npos) {
            code = Codes[i];
        } else {
            const int digits = name == 'x' ? 2 : name == 'u' ? 4 : name == 'U' ? 8 : 0;
            for (int i = 0; i < digits; ++i, ++m_at) {
                const char c = *m_at, low = char(c | 32);
                if (!isDigit(c) && (low < 'a' || low > 'f'))
                    return false;
                code = code << 4 | char32_t(isDigit(c) ? c - '0' : low - 'a' + 10);
            }
            if (digits == 0 || code > 0x10FFFF || (code >= 0xD800 && code <= 0xDFFF))
                return false;
        }
        char bytes[4];
        const std::size_t size = putUtf8(code, bytes);
        if (size > std::size_t(m_at - *to))
            return false; // no room; nobody writes so many
        *to = std::copy(bytes, bytes + size, *to);
        return true;
    }

    // | keeps the lines, > folds them
    bool block(int outer, std::string_view *out)
    {
        const bool folded = *m_at++ == '>';
        char chomp = ' ';
        int indent = 0, blank = 0; // longest blank line in front
        for (; *m_at != '\n' && *m_at != ' '; ++m_at) {
            if (*m_at == '+' || *m_at == '-')
                chomp = *m_at;
            else if (*m_at >= '1' && *m_at <= '9')
                indent = std::max(outer, 0) + *m_at - '0';
            else
                return false;
        }
        while (*m_at == ' ')
            ++m_at;
        if (*m_at == '#')
            m_at = lineEnd(m_at);
        if (*m_at != '\n')
            return false;
        char *const from = m_at;
        char *to = from;
        std::size_t breaks = 0; // line ends not written yet
        bool any = false, wordBefore = false;
        while (m_at < m_end) {
            char *const start = m_at + 1; // of the next line
            breaks += m_at > from ? 1 : 0;
            char *at = start;
            while (at < m_end && *at == ' ' && (indent == 0 || at < start + indent))
                ++at;
            if (at < m_end && *at != '\n') {
                const int column = int(at - start);
                if (indent == 0 ? column <= std::max(outer, 0) || column < blank : column < indent)
                    break;
                indent = column;
                char *const end = lineEnd(at);
                const bool word = *at != ' ' && *at != '\t';
                if (folded && wordBefore && word && --breaks == 0)
                    *to++ = ' ';
                for (; breaks > 0; --breaks)
                    *to++ = '\n';
                to = std::copy(at, end, to);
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
            *to++ = '\n';
        *out = between(from, to);
        return nextLine();
    }

    // From [ or { to behind its end
    bool flow(std::uint32_t index, int depth)
    {
        const bool isMap = *m_at++ == '{';
        const char end = isMap ? '}' : ']';
        std::uint32_t last = 0;
        m_tree.set(index, isMap ? Kind::Map : Kind::List);
        for (;;) {
            if (depth > MaxDepth || !nextLine())
                return false;
            if (*m_at == end) {
                ++m_at;
                return true;
            }
            std::string_view key;
            if (isMap) {
                if (*m_at == '"' || *m_at == '\'') {
                    if (!quoted(&key))
                        return false;
                } else if (isIndicator() || *m_at == '?') {
                    return false;
                } else {
                    char *const from = m_at;
                    while (*m_at != '\n' && !isFlow(*m_at) && !(*m_at == ':' && (isBlank(m_at[1]) || isFlow(m_at[1]))))
                        ++m_at;
                    key = between(from, withoutBlanks(from, m_at));
                }
                if (!nextLine() || *m_at != ':')
                    return false;
                ++m_at;
                if (!nextLine())
                    return false;
            }
            const std::uint32_t item = m_tree.add(index, &last, key);
            const char c = *m_at;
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
            if (!nextLine() || (*m_at != ',' && *m_at != end))
                return false;
            m_at += *m_at == ',' ? 1 : 0;
        }
    }

    char *const m_begin;
    char *const m_end;
    char *m_at;
    char *m_line; // where the line of m_at starts
    TreeBuilder m_tree;
    int m_column = 0;
    bool m_newLine = false; // the content began a line
};

} // namespace

bool Tree::parseYaml(std::string *text)
{
    if (!isText(*text))
        return false;
    if (text->find('\r') != std::string::npos)
        text->erase(std::remove(text->begin(), text->end(), '\r'), text->end());
    text->append(YamlText::Padding, '\n');
    return YamlText(text, this).parse();
}

} // namespace osc
#endif // OSC_DATA_PROJECTS

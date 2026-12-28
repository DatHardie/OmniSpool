#include "OsdJsonText.h"

#include <OscBytes.h>
#include <OscStrings.h>

#include <cstdint>

namespace osd {

namespace {

constexpr std::size_t None = std::string_view::npos;

bool isSpace(char c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

// After the closing quote
std::size_t endOfString(std::string_view text, std::size_t at)
{
    for (++at; at < text.size(); ++at) {
        if (text[at] == '"')
            return at + 1;
        if (text[at] == '\\')
            ++at;
    }
    return None;
}

std::size_t endOfValue(std::string_view text, std::size_t at)
{
    if (at >= text.size())
        return None;
    if (text[at] == '"')
        return endOfString(text, at);
    if (text[at] == '{' || text[at] == '[') {
        int depth = 0;
        while (at < text.size()) {
            const char c = text[at];
            if (c == '"') {
                at = endOfString(text, at);
                if (at == None)
                    return None;
                continue;
            }
            ++at;
            if (c == '{' || c == '[')
                ++depth;
            else if ((c == '}' || c == ']') && --depth == 0)
                return at;
        }
        return None;
    }
    const std::size_t from = at;
    while (at < text.size() && text[at] != ',' && text[at] != '}' && text[at] != ']' && !isSpace(text[at]))
        ++at;
    const std::string_view word = text.substr(from, at - from);
    const bool number = !word.empty() && (word[0] == '-' || (word[0] >= '0' && word[0] <= '9'));
    return number || word == "null" || word == "true" || word == "false" ? at : None;
}

// 4 hex digits; false: others
bool unitAt(std::string_view text, std::size_t at, std::uint32_t *unit)
{
    osc::Bytes bytes;
    if (text.size() < at + 4 || !osc::fromHex(std::string(text.substr(at, 4)), &bytes) || bytes.size() != 2)
        return false;
    *unit = static_cast<std::uint32_t>(static_cast<std::uint8_t>(bytes[0]) << 8 | static_cast<std::uint8_t>(bytes[1]));
    return true;
}

void appendUtf8(std::uint32_t c, std::string *out)
{
    const auto add = [out](std::uint32_t byte) { *out += static_cast<char>(byte); };
    if (c < 0x80)
        return add(c);
    if (c >= 0x10000) {
        add(0xF0 | c >> 18);
        add(0x80 | (c >> 12 & 0x3F));
    } else if (c >= 0x800) {
        add(0xE0 | c >> 12);
    } else {
        return add(0xC0 | c >> 6), add(0x80 | (c & 0x3F));
    }
    add(0x80 | (c >> 6 & 0x3F));
    add(0x80 | (c & 0x3F));
}

} // namespace

std::string JsonText::text() const
{
    if (!isString())
        return {};
    const std::string_view in = m_text.substr(1, m_text.size() - 2);
    if (in.find('\\') == None)
        return std::string(in);
    std::string out;
    for (std::size_t i = 0; i < in.size(); ++i) {
        if (in[i] != '\\') {
            out += in[i];
            continue;
        }
        constexpr std::string_view Names = "\"\\/bfnrt", Meant = "\"\\/\b\f\n\r\t";
        const char name = ++i < in.size() ? in[i] : '\0';
        std::uint32_t unit = 0, low = 0;
        if (const std::size_t known = Names.find(name); known != None) {
            out += Meant[known];
            continue;
        }
        bool good = name == 'u' && unitAt(in, i + 1, &unit) && unit != 0;
        i += 4;
        if (good && unit >= 0xD800 && unit < 0xE000) {
            good = unit < 0xDC00 && in.substr(i + 1, 2) == "\\u" && unitAt(in, i + 3, &low) && low >= 0xDC00 && low < 0xE000;
            unit = 0x10000 + ((unit & 0x3FF) << 10) + (low & 0x3FF);
            i += 6;
        }
        if (!good) {
            *m_good = false;
            return {};
        }
        appendUtf8(unit, &out);
    }
    return out;
}

double JsonText::number() const
{
    // Nearly all: a few digits, maybe a point
    std::uint32_t digits = 0, divisor = 0;
    std::size_t i = 0;
    for (; i < m_text.size() && i < 9; ++i) {
        const char c = m_text[i];
        if (c == '.' && divisor == 0 && i > 0) {
            divisor = 1;
        } else if (c >= '0' && c <= '9') {
            digits = digits * 10 + static_cast<std::uint32_t>(c - '0');
            divisor *= 10;
        } else {
            break;
        }
    }
    if (i == m_text.size() && divisor != 1)
        return divisor ? static_cast<double>(digits) / divisor : digits;
    double value = 0;
    if (!isNumber() || !osc::toDouble(std::string(m_text), &value))
        *m_good = false;
    return value;
}

bool JsonText::isEmpty() const
{
    std::size_t at = 1;
    skipSpace(&at);
    if (at >= m_text.size() || m_text[at] != (isObject() ? '}' : ']'))
        return false;
    *m_good = *m_good && at + 1 == m_text.size();
    return true;
}

void JsonText::skipSpace(std::size_t *at) const
{
    while (*at < m_text.size() && isSpace(m_text[*at]))
        ++*at;
}

bool JsonText::valueAt(std::size_t *at, JsonText *value) const
{
    skipSpace(at);
    const std::size_t end = endOfValue(m_text, *at);
    if (end == None) {
        *m_good = false;
        return false;
    }
    value->m_text = m_text.substr(*at, end - *at);
    *at = end;
    return true;
}

bool JsonText::colonAt(std::size_t *at) const
{
    skipSpace(at);
    return *at < m_text.size() && m_text[(*at)++] == ':';
}

bool JsonText::goesOn(std::size_t *at) const
{
    skipSpace(at);
    if (*at < m_text.size() && m_text[*at] == ',') {
        ++*at;
        return true;
    }
    // Its own bracket, and nothing behind it
    *m_good = *m_good && *at + 1 == m_text.size() && m_text[*at] == (isObject() ? '}' : ']');
    return false;
}

} // namespace osd

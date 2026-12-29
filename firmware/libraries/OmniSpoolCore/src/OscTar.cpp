#include "OscTar.h"

#if OSC_DATA_PROJECTS
#include <algorithm>
#include <cstdio>

namespace osc {
namespace {

constexpr std::uint64_t MaxSize = 1024 * 1024 * 1024; // of one file

// Octal digits up to a blank or NUL
bool octal(std::string_view field, std::uint64_t *out)
{
    std::uint64_t value = 0;
    std::size_t digits = 0;
    for (const char c : field) {
        if (c == ' ' && digits == 0)
            continue;
        if (c == ' ' || c == '\0')
            break;
        if (c < '0' || c > '7')
            return false;
        value = value * 8 + std::uint64_t(c - '0');
        ++digits;
    }
    *out = value;
    return digits > 0;
}

std::string_view upToNul(std::string_view field)
{
    return field.substr(0, field.find('\0'));
}

} // namespace

bool TarReader::feed(const char *data, std::size_t size)
{
    while (size > 0 && m_state != State::Bad && m_state != State::End) {
        std::size_t take = 0;
        if (m_state == State::Head) {
            take = std::min(size, Block - m_text.size());
            m_text.append(data, take);
            if (m_text.size() == Block && !head())
                m_state = State::Bad;
        } else if (m_left > 0) {
            take = std::min(size, m_left);
            if (m_state != State::Skip)
                m_text.append(data, take);
            m_left -= take;
        } else {
            take = std::min(size, m_padding);
            m_padding -= take;
        }
        data += take;
        size -= take;
        const bool inFile = m_state == State::Content || m_state == State::Pax || m_state == State::Skip;
        if (inFile && m_left == 0 && m_padding == 0 && !ended())
            m_state = State::Bad;
    }
    return m_state != State::Bad;
}

bool TarReader::head()
{
    const std::string_view h = m_text;
    if (h.find_first_not_of('\0') == std::string_view::npos) {
        m_state = State::End;
        return true;
    }
    std::uint64_t size = 0, time = 0, sum = 0;
    if (!octal(h.substr(124, 12), &size) || !octal(h.substr(136, 12), &time) || !octal(h.substr(148, 8), &sum))
        return false;
    // The sum counts its own field as blanks
    for (std::size_t i = 0; i < Block; ++i)
        sum -= i >= 148 && i < 156 ? std::uint64_t(' ') : static_cast<unsigned char>(h[i]);
    if (sum != 0)
        return false;
    if (size > MaxSize)
        return false;
    const char type = h[156];
    m_left = std::size_t(size);
    m_padding = std::size_t((Block - size % Block) % Block);
    if (type == 'x' || type == 'g') {
        m_state = State::Pax;
        m_global = type == 'g';
        m_text.clear();
        return size <= m_max;
    }
    const std::string_view name = upToNul(h.substr(0, 100)), prefix = upToNul(h.substr(345, 155));
    m_entry.path.clear();
    if (!m_longPath.empty())
        m_entry.path.swap(m_longPath);
    else if (h.substr(257, 5) == "ustar" && !prefix.empty())
        m_entry.path.append(prefix).append("/").append(name);
    else
        m_entry.path = name;
    m_longPath.clear();
    m_entry.time = std::int64_t(time);
    m_entry.isFile = type == '0' || type == '\0';
    const Want want = m_ask(m_entry);
    m_state = want == Want::Content ? State::Content : State::Skip;
    m_text.clear();
    return want == Want::Skip || (want == Want::Content && size <= m_max);
}

// All of a file is there
bool TarReader::ended()
{
    const State state = m_state;
    m_state = State::Head;
    const bool ok = state == State::Content ? m_take(m_entry, &m_text) : state == State::Pax ? pax() : true;
    m_text.clear();
    return ok;
}

// Lines "<length> key=value"
bool TarReader::pax()
{
    std::string_view rest = m_text;
    while (!rest.empty()) {
        std::size_t length = 0, at = 0;
        for (; at < rest.size() && at < 8 && rest[at] >= '0' && rest[at] <= '9'; ++at)
            length = length * 10 + std::size_t(rest[at] - '0');
        if (length <= at || length > rest.size() || rest[at] != ' ' || rest[length - 1] != '\n')
            return false;
        const std::string_view line = rest.substr(at + 1, length - at - 2);
        const std::size_t equals = line.find('=');
        if (equals == std::string_view::npos)
            return false;
        const std::string_view key = line.substr(0, equals), value = line.substr(equals + 1);
        if (m_global && key == "comment")
            m_commit = value;
        else if (!m_global && key == "path")
            m_longPath = value;
        rest.remove_prefix(length);
    }
    return true;
}

std::string utcText(std::int64_t seconds)
{
    // Years start in March, eras have 400
    const std::int64_t days = seconds / 86400 + 719468, second = seconds % 86400;
    const std::int64_t era = days / 146097, day = days % 146097;
    const std::int64_t year = (day - day / 1460 + day / 36524 - day / 146096) / 365;
    const std::int64_t inYear = day - (365 * year + year / 4 - year / 100), month = (5 * inYear + 2) / 153;
    const int realMonth = int(month < 10 ? month + 3 : month - 9);
    char text[48];
    std::snprintf(text, sizeof text, "%04d-%02d-%02dT%02d:%02d:%02dZ", int(era * 400 + year + (realMonth <= 2 ? 1 : 0)),
                  realMonth, int(inYear - (153 * month + 2) / 5 + 1), int(second / 3600), int(second / 60 % 60),
                  int(second % 60));
    return text;
}

} // namespace osc
#endif // OSC_DATA_PROJECTS

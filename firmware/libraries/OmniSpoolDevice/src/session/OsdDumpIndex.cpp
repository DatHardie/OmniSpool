#include "OsdDumpIndex.h"

#include <utility>

namespace osd {

namespace {

constexpr std::size_t MaxText = 256, MaxUids = 65535, MaxNames = 65536, MaxDepth = 32;
constexpr const char *Separator = " / "; // between type and color

} // namespace

void DumpIndex::clear()
{
    *this = DumpIndex(std::move(m_parse));
}

bool DumpIndex::feed(const char *data, std::size_t size)
{
    // One block each, not many small ones
    if (m_names.capacity() < 8192)
        m_names.reserve(8192);
    if (m_uids.capacity() < 10240)
        m_uids.reserve(10240);
    for (std::size_t i = 0; i < size && m_state != State::Done; ++i) {
        if (!take(data[i])) {
            clear();
            m_state = State::Bad;
            return false;
        }
    }
    return m_state != State::Done;
}

bool DumpIndex::take(char c)
{
    if (m_state == State::Bad)
        return false;
    if (m_quoted) {
        if (!m_escaped && c == '"') {
            m_quoted = false;
            return takeText();
        }
        m_escaped = !m_escaped && c == '\\';
        // Too long: only bad where it is needed
        if (m_text.size() <= MaxText)
            m_text += c;
        return true;
    }
    if (m_scalar) {
        const bool more = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || c == 'E' || c == '.' || c == '+' || c == '-';
        if (more)
            return true;
        m_scalar = false; // c ends it
    }
    if (c == ' ' || c == '\t' || c == '\r' || c == '\n')
        return true;
    const bool value = m_state == State::Value || m_state == State::FirstValue;
    switch (c) {
    case '"':
        m_text.clear();
        m_quoted = true;
        return value || m_state == State::Key || m_state == State::FirstKey;
    case '{':
    case '[':
        return value && open(c);
    case '}':
    case ']':
        return close(c);
    case ':':
        if (m_state != State::Colon)
            return false;
        m_state = State::Value;
        return true;
    case ',':
        if (m_state != State::Next || m_open.empty())
            return false;
        m_state = m_open.back() == '{' ? State::Key : State::Value;
        return true;
    default: // number, true, false, null
        m_scalar = value && ((c >= '0' && c <= '9') || c == '-' || c == 't' || c == 'f' || c == 'n');
        m_state = State::Next;
        return m_scalar;
    }
}

bool DumpIndex::takeText()
{
    if (m_state == State::Key || m_state == State::FirstKey) {
        std::swap(m_key, m_text);
        m_state = State::Colon;
        return true;
    }
    m_state = State::Next;
    return m_wanted < 4 || !isWanted() || addUid();
}

bool DumpIndex::open(char bracket)
{
    const bool wanted = isWanted();
    m_open += bracket;
    m_state = bracket == '{' ? State::FirstKey : State::FirstValue;
    if (!wanted || m_wanted == 4)
        return m_open.size() <= MaxDepth;
    if (bracket != (m_wanted < 3 ? '{' : '['))
        return m_wanted > 0; // the whole is an object
    if (m_wanted == 1 && m_key != "materials")
        return true;
    if (m_wanted == 2) {
        if (!decode(&m_key))
            return false;
        m_materials.push_back({addName(m_key), static_cast<std::uint32_t>(m_types.size()), 0});
    } else if (m_wanted == 3 && !addColor()) {
        return false;
    }
    ++m_wanted;
    return true;
}

bool DumpIndex::close(char bracket)
{
    if (m_open.empty() || m_open.back() != (bracket == '}' ? '{' : '['))
        return false;
    if (m_state != State::Next && m_state != (bracket == '}' ? State::FirstKey : State::FirstValue))
        return false;
    const bool wanted = isWanted();
    m_open.pop_back();
    m_state = State::Next;
    if (!wanted)
        return !m_open.empty();
    // Nothing without a dump is offered
    if (m_wanted == 4 && m_colors.back().count == 0) {
        m_colors.pop_back();
        if (--m_types.back().count == 0) {
            m_types.pop_back();
            --m_materials.back().count;
        }
    } else if (m_wanted == 3 && m_materials.back().count == 0) {
        m_materials.pop_back();
    } else if (m_wanted == 2) {
        m_state = State::Done;
    }
    return --m_wanted > 0; // else without "materials"
}

bool DumpIndex::addColor()
{
    std::string type = m_key;
    if (!decode(&type))
        return false;
    const std::size_t at = type.find(Separator);
    std::string color;
    if (at != std::string::npos) {
        color = type.substr(at + 3);
        type.resize(at);
    }
    Node &material = m_materials.back();
    if (material.count == 0 || type != name(m_types.back())) {
        m_types.push_back({addName(type), static_cast<std::uint32_t>(m_colors.size()), 0});
        ++material.count;
    }
    m_colors.push_back({addName(color), static_cast<std::uint32_t>(m_uids.size()), 0});
    ++m_types.back().count;
    return m_names.size() <= MaxNames;
}

// Others cannot be cloned
bool DumpIndex::addUid()
{
    osc::Bytes uid;
    if (m_text.size() != 8 || !osc::fromHex(m_text, &uid) || uid.size() != 4)
        return true;
    std::uint32_t value = 0;
    for (const char c : uid)
        value = value << 8 | static_cast<unsigned char>(c);
    m_uids.push_back(value);
    ++m_colors.back().count;
    return m_uids.size() <= MaxUids;
}

bool DumpIndex::decode(std::string *text) const
{
    if (text->size() > MaxText)
        return false;
    if (text->find('\\') == std::string::npos)
        return true;
    osc::JsonObject object;
    if (!m_parse || !m_parse("{\"" + *text + "\":0}", &object) || object.size() != 1)
        return false;
    *text = object.front().first;
    return text->find('\0') == std::string::npos;
}

std::uint32_t DumpIndex::addName(const std::string &name)
{
    const auto at = static_cast<std::uint32_t>(m_names.size());
    m_names += name;
    m_names += '\0';
    return at;
}

std::string DumpIndex::uid(std::size_t index) const
{
    osc::Bytes bytes;
    for (int shift = 24; shift >= 0; shift -= 8)
        bytes += static_cast<char>(m_uids[index] >> shift & 0xFF);
    return osc::toHex(bytes);
}

std::size_t DumpIndex::uidsOfType(const Node &type) const
{
    const Node &last = m_colors[type.first + type.count - 1];
    return last.first + last.count - m_colors[type.first].first;
}

std::size_t DumpIndex::uidsOfMaterial(const Node &material) const
{
    std::size_t sum = 0;
    for (std::size_t i = 0; i < material.count; ++i)
        sum += uidsOfType(m_types[material.first + i]);
    return sum;
}

} // namespace osd

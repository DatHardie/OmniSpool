#include "OscTigerPack.h"

#if OSC_DATA_BRANCH
#include "OscDatabase.h"
#include "OscStrings.h"

#include <algorithm>

namespace osc::tigerdb {
namespace {

constexpr std::string_view Magic = "OSTIGER1";
constexpr std::size_t HeadSize = 28; // with the date
constexpr std::size_t MaxLine = 40;
constexpr std::size_t MaxIndex = 256 * 1024; // now 30 KB

// index.tsv, or a brand's number; no path
bool isTable(std::string_view name)
{
    constexpr std::string_view end = ".tsv";
    if (name == IndexName)
        return true;
    if (name.size() <= end.size() || name.size() > 5 + end.size() || name.substr(name.size() - end.size()) != end)
        return false;
    return std::all_of(name.begin(), name.end() - end.size(), [](char c) { return c >= '0' && c <= '9'; });
}

} // namespace

bool PackReader::saved(bool ok)
{
    m_notSaved = m_notSaved || !ok;
    return ok;
}

bool PackReader::feed(std::string_view data)
{
    while (!data.empty()) {
        if (m_inFile) {
            const std::string_view piece = data.substr(0, m_left);
            if (piece.empty())
                return false; // nothing comes behind the index
            if (m_isIndex)
                m_index += piece;
            else if (!saved(m_store.write(piece)))
                return false;
            m_left -= piece.size();
            data.remove_prefix(piece.size());
            if (m_left > 0)
                continue;
            if (m_isIndex) {
                if (!saveIndex())
                    return false;
                continue;
            }
            m_inFile = false;
            if (!saved(m_store.commit()))
                return false;
        } else if (!m_started) {
            const std::string_view piece = data.substr(0, HeadSize - m_line.size());
            m_line += piece;
            data.remove_prefix(piece.size());
            m_started = m_line.size() == HeadSize;
            if (m_started && m_line.compare(0, Magic.size(), Magic) != 0)
                return false;
            if (m_started)
                m_line.clear();
        } else {
            const std::size_t end = data.find('\n');
            m_line += data.substr(0, std::min(end, MaxLine));
            if (m_line.size() >= MaxLine)
                return false;
            if (end == std::string_view::npos)
                return true;
            data.remove_prefix(end + 1);
            if (!begin())
                return false;
        }
    }
    return true;
}

bool PackReader::begin()
{
    const std::size_t tab = m_line.find('\t');
    if (tab == std::string::npos)
        return false;
    const std::string name = m_line.substr(0, tab), number = m_line.substr(tab + 1);
    const bool digits = !number.empty() && std::all_of(number.begin(), number.end(), [](char c) { return c >= '0' && c <= '9'; });
    bool ok = false;
    const int size = toInt(number, &ok);
    if (!digits || !ok || std::size_t(size) > database::MaxFile || !isTable(name))
        return false;
    m_line.clear();
    m_isIndex = name == IndexName;
    m_left = std::size_t(size);
    if (m_isIndex) {
        m_inFile = true;
        return m_left > 0 && m_left <= MaxIndex;
    }
    if (!saved(m_store.begin(name)))
        return false;
    m_inFile = m_left > 0;
    return m_inFile || saved(m_store.commit()); // a brand without products
}

// Without a good one no product is found
bool PackReader::saveIndex()
{
    Tables tables;
    return parseTables(m_index, &tables) && saved(m_store.begin(IndexName) && m_store.write(m_index));
}

} // namespace osc::tigerdb
#endif // OSC_DATA_BRANCH

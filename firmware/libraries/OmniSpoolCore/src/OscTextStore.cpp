#include "OscTextStore.h"

#include <algorithm>
#include <cstring>

namespace osc::database {

std::string_view TextStore::keep(std::string_view text)
{
    if (text.empty())
        return {};
    if (text.size() > m_room) {
        m_room = std::max(Block, text.size());
        m_blocks.push_back(std::make_unique<char[]>(m_room));
        m_bytes += m_room;
    }
    // From the end on, as block sizes differ
    m_room -= text.size();
    char *const place = m_blocks.back().get() + m_room;
    std::memcpy(place, text.data(), text.size());
    return {place, text.size()};
}

} // namespace osc::database

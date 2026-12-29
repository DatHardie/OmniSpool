#ifndef OSC_TEXTSTORE_H
#define OSC_TEXTSTORE_H

#include <cstddef>
#include <memory>
#include <string_view>
#include <vector>

namespace osc::database {

// Text that stays, in few large blocks
class TextStore
{
public:
    std::string_view keep(std::string_view text);
    std::size_t bytes() const { return m_bytes; }

private:
    static constexpr std::size_t Block = 32 * 1024;

    std::vector<std::unique_ptr<char[]>> m_blocks;
    std::size_t m_room = 0; // in the last one
    std::size_t m_bytes = 0;
};

} // namespace osc::database

#endif // OSC_TEXTSTORE_H

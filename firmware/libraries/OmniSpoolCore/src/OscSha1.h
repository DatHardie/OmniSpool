#ifndef OSC_SHA1_H
#define OSC_SHA1_H

#include "OscFeatures.h"

#include <array>
#include <cstdint>
#include <string_view>

#if OSC_DATA_PROJECTS
namespace osc {

// SHA-1 (FIPS 180-4) in pieces, for git's ids
class Sha1
{
public:
    using Sum = std::array<char, 20>;

    void add(std::string_view data);
    Sum result(); // ends the object

private:
    void block(const char *data);

    std::array<std::uint32_t, 5> m_state{0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476, 0xc3d2e1f0};
    std::array<char, 64> m_buffer{};
    std::uint64_t m_size = 0;
};

} // namespace osc
#endif // OSC_DATA_PROJECTS

#endif // OSC_SHA1_H

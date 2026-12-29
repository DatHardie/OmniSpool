#ifndef OSC_SHA256_H
#define OSC_SHA256_H

#include "OscBytes.h"

#include <array>
#include <cstdint>

namespace osc {

// SHA-256 (FIPS 180-4) in pieces
class Sha256
{
public:
    void add(std::string_view data);
    Bytes result(); // 32 bytes; ends the object

private:
    void block();

    std::array<std::uint32_t, 8> m_state{0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                                         0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    std::array<std::uint8_t, 64> m_buffer{};
    std::uint64_t m_size = 0;
};

Bytes sha256(std::string_view data);
#if OSC_DATA_PROJECTS
Bytes hmacSha256(const Bytes &key, const Bytes &message); // RFC 2104
#endif

} // namespace osc

#endif // OSC_SHA256_H

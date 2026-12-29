#include "OscSha256.h"

namespace osc {
namespace {

// FIPS 180-4, 4.2.2
constexpr std::uint32_t K[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};

std::uint32_t rotr(std::uint32_t x, int n)
{
    return (x >> n) | (x << (32 - n));
}

} // namespace

void Sha256::block()
{
    std::uint32_t w[64];
    for (std::size_t i = 0; i < 16; ++i)
        w[i] = std::uint32_t(m_buffer[4 * i]) << 24 | std::uint32_t(m_buffer[4 * i + 1]) << 16
               | std::uint32_t(m_buffer[4 * i + 2]) << 8 | m_buffer[4 * i + 3];
    for (std::size_t i = 16; i < 64; ++i) {
        const std::uint32_t a = w[i - 15], b = w[i - 2];
        w[i] = w[i - 16] + (rotr(a, 7) ^ rotr(a, 18) ^ (a >> 3)) + w[i - 7]
               + (rotr(b, 17) ^ rotr(b, 19) ^ (b >> 10));
    }
    auto s = m_state;
    for (std::size_t i = 0; i < 64; ++i) {
        const std::uint32_t t1 = s[7] + (rotr(s[4], 6) ^ rotr(s[4], 11) ^ rotr(s[4], 25))
                                 + ((s[4] & s[5]) ^ (~s[4] & s[6])) + K[i] + w[i];
        const std::uint32_t t2 = (rotr(s[0], 2) ^ rotr(s[0], 13) ^ rotr(s[0], 22))
                                 + ((s[0] & s[1]) ^ (s[0] & s[2]) ^ (s[1] & s[2]));
        s = {t1 + t2, s[0], s[1], s[2], s[3] + t1, s[4], s[5], s[6]};
    }
    for (std::size_t i = 0; i < 8; ++i)
        m_state[i] += s[i];
}

void Sha256::add(std::string_view data)
{
    for (const char c : data) {
        m_buffer[m_size++ % 64] = std::uint8_t(c);
        if (m_size % 64 == 0)
            block();
    }
}

Bytes Sha256::result()
{
    const std::uint64_t bits = m_size * 8;
    add(std::string_view("\x80", 1));
    while (m_size % 64 != 56)
        add(std::string_view("\0", 1));
    for (int i = 7; i >= 0; --i) {
        const char c = char(bits >> (8 * i));
        add(std::string_view(&c, 1));
    }
    Bytes out;
    for (const std::uint32_t v : m_state)
        for (int i = 3; i >= 0; --i)
            out += char(v >> (8 * i));
    return out;
}

Bytes sha256(std::string_view data)
{
    Sha256 h;
    h.add(data);
    return h.result();
}

#if OSC_DATA_PROJECTS
Bytes hmacSha256(const Bytes &key, const Bytes &message)
{
    constexpr std::size_t Block = 64;
    const Bytes &used = key.size() > Block ? sha256(key) : key;
    char inside[Block], outside[Block];
    for (std::size_t i = 0; i < Block; ++i) {
        const char c = i < used.size() ? used[i] : '\0';
        inside[i] = char(c ^ 0x36);
        outside[i] = char(c ^ 0x5C);
    }
    Sha256 inner, outer;
    inner.add({inside, Block});
    inner.add(message);
    outer.add({outside, Block});
    outer.add(inner.result());
    return outer.result();
}
#endif // OSC_DATA_PROJECTS

} // namespace osc

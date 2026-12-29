#include "OscSha1.h"

#if OSC_DATA_PROJECTS
#include <algorithm>
#include <cstddef>

namespace osc {

// Written out: 40 MB on a display
void Sha1::block(const char *data)
{
    std::uint32_t w[80];
// Macros: -Os would call functions
#define OSC_ROTL(x, n) (((x) << (n)) | ((x) >> (32 - (n))))
    for (std::size_t i = 0; i < 16; ++i, data += 4) {
        const auto byte = [data](std::size_t k) { return std::uint32_t(static_cast<unsigned char>(data[k])); };
        w[i] = byte(0) << 24 | byte(1) << 16 | byte(2) << 8 | byte(3);
    }
    for (std::size_t i = 16; i < 80; ++i) {
        const std::uint32_t x = w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16];
        w[i] = OSC_ROTL(x, 1);
    }
    std::uint32_t a = m_state[0], b = m_state[1], c = m_state[2], d = m_state[3], e = m_state[4];
    const std::uint32_t *next = w;
#define OSC_ROUND(a, b, c, d, e, f, k) \
    e += OSC_ROTL(a, 5) + (f) + (k) + *next++; \
    b = OSC_ROTL(b, 30)
#define OSC_ROUNDS(F, k) \
    for (const std::uint32_t *const end = next + 20; next != end;) { \
        OSC_ROUND(a, b, c, d, e, F(b, c, d), k); \
        OSC_ROUND(e, a, b, c, d, F(a, b, c), k); \
        OSC_ROUND(d, e, a, b, c, F(e, a, b), k); \
        OSC_ROUND(c, d, e, a, b, F(d, e, a), k); \
        OSC_ROUND(b, c, d, e, a, F(c, d, e), k); \
    }
#define OSC_CHOICE(x, y, z) ((z) ^ ((x) & ((y) ^ (z))))
#define OSC_PARITY(x, y, z) ((x) ^ (y) ^ (z))
#define OSC_MAJORITY(x, y, z) (((x) & (y)) | ((z) & ((x) | (y))))
    OSC_ROUNDS(OSC_CHOICE, 0x5a827999)
    OSC_ROUNDS(OSC_PARITY, 0x6ed9eba1)
    OSC_ROUNDS(OSC_MAJORITY, 0x8f1bbcdc)
    OSC_ROUNDS(OSC_PARITY, 0xca62c1d6)
#undef OSC_MAJORITY
#undef OSC_PARITY
#undef OSC_CHOICE
#undef OSC_ROUNDS
#undef OSC_ROUND
#undef OSC_ROTL
    m_state[0] += a;
    m_state[1] += b;
    m_state[2] += c;
    m_state[3] += d;
    m_state[4] += e;
}

void Sha1::add(std::string_view data)
{
    while (!data.empty()) {
        const std::size_t have = std::size_t(m_size % 64);
        if (have == 0 && data.size() >= 64) {
            block(data.data());
            m_size += 64;
            data.remove_prefix(64);
            continue;
        }
        const std::size_t take = std::min(data.size(), 64 - have);
        std::copy_n(data.data(), take, m_buffer.data() + have);
        m_size += take;
        data.remove_prefix(take);
        if (m_size % 64 == 0)
            block(m_buffer.data());
    }
}

Sha1::Sum Sha1::result()
{
    const std::uint64_t bits = m_size * 8;
    add(std::string_view("\x80", 1));
    while (m_size % 64 != 56)
        add(std::string_view("\0", 1));
    char size[8];
    for (int i = 0; i < 8; ++i)
        size[i] = char(bits >> (56 - 8 * i));
    add({size, sizeof size});
    Sum sum{};
    for (std::size_t i = 0; i < sum.size(); ++i)
        sum[i] = char(m_state[i / 4] >> (24 - 8 * (i % 4)));
    return sum;
}

} // namespace osc
#endif // OSC_DATA_PROJECTS

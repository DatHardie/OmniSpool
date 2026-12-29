#include "OscInflate.h"

#if OSC_FEATURE_INFLATE
#include <algorithm>
#include <utility>

namespace osc {
namespace {

constexpr std::size_t Window = 32 * 1024, OutBytes = 64 * 1024;
constexpr std::size_t InBytes = 1024; // at once; streams may be short
constexpr int MaxLength = 15; // of a code

} // namespace

Inflate::Inflate() : m_out(Window + OutBytes) {}

Inflate::Inflate(Take take) : Inflate()
{
    m_take = std::move(take);
}

void Inflate::start(Format format, Take take)
{
    m_take = std::move(take);
    m_format = format;
    m_state = State::Head;
    m_in.clear();
    m_bits = {};
    m_last = false;
    m_end = m_sent = m_used = 0;
}

void Inflate::fill(Bits *bits) const
{
    while (bits->have <= 56 && bits->at < m_in.size()) {
        bits->hold |= std::uint64_t(static_cast<unsigned char>(m_in[bits->at++])) << bits->have;
        bits->have += 8;
    }
}

std::uint32_t Inflate::number(Bits *bits, int count) const
{
    fill(bits);
    if (bits->have < count) {
        bits->lacks = true;
        return 0;
    }
    const auto value = std::uint32_t(bits->hold & ((std::uint64_t(1) << count) - 1));
    bits->hold >>= count;
    bits->have -= count;
    return value;
}

int Inflate::symbol(Bits *bits, const Table &table) const
{
    fill(bits);
    const int entry = table[bits->hold & ((1U << MaxLength) - 1)], length = entry & 15;
    if (length > bits->have || (length == 0 && bits->have < MaxLength)) {
        bits->lacks = true;
        return -1;
    }
    bits->hold >>= length;
    bits->have -= length;
    return length ? entry >> 4 : -1;
}

// RFC 1951, 3.2.2
bool Inflate::build(const std::uint8_t *lengths, std::size_t count, Table *table)
{
    std::uint32_t next[MaxLength + 2] = {};
    for (std::size_t i = 0; i < count; ++i)
        ++next[lengths[i] + 1];
    next[1] = 0; // length 0: not used
    for (int length = 1; length <= MaxLength + 1; ++length)
        next[length] = (next[length] + next[length - 1]) << 1;
    // Now next[n]: the first code of n bits
    table->assign(std::size_t(1) << MaxLength, 0);
    for (std::size_t i = 0; i < count; ++i) {
        const int length = lengths[i];
        if (length == 0)
            continue;
        std::uint32_t code = next[length]++, turned = 0;
        if (code >> length)
            return false; // too many codes
        for (int bit = 0; bit < length; ++bit, code >>= 1)
            turned = turned << 1 | (code & 1);
        for (std::size_t at = turned; at < table->size(); at += std::size_t(1) << length)
            (*table)[at] = std::uint16_t(i << 4 | std::size_t(length));
    }
    return true;
}

bool Inflate::feed(const char *data, std::size_t size)
{
    m_used = 0;
    while (m_used < size && m_state != State::Done && m_state != State::Bad) {
        const std::size_t piece = std::min(size - m_used, InBytes);
        m_in.append(data + m_used, piece);
        m_used += piece;
        for (bool lacks = false; !lacks && m_state != State::Done && m_state != State::Bad;) {
            // An incomplete part is read again
            Bits bits = m_bits;
            const State state = m_state;
            const bool good = state == State::Head     ? head(&bits)
                              : state == State::Block  ? block(&bits)
                              : state == State::Stored ? stored(&bits)
                              : state == State::Codes  ? codes(&bits)
                                                       : sum(&bits);
            lacks = bits.lacks;
            if (!good && !lacks)
                m_state = State::Bad;
            if (!lacks)
                m_bits = bits;
        }
        m_in.erase(0, m_bits.at);
        m_bits.at = 0;
    }
    if (m_state == State::Done) { // what follows is left
        m_used -= m_in.size() + std::size_t(m_bits.have / 8);
        m_in.clear();
        m_bits = {};
    }
    if (m_state != State::Bad && !flush())
        m_state = State::Bad;
    return m_state != State::Bad;
}

bool Inflate::head(Bits *bits)
{
    if (m_format == Format::Zlib) {
        const std::uint32_t method = number(bits, 8), flags = number(bits, 8);
        m_state = bits->lacks ? State::Head : State::Block;
        return (method & 15) == 8 && method >> 4 <= 7 && (method << 8 | flags) % 31 == 0 && !(flags & 32);
    }
    if (number(bits, 24) != 0x088B1F)
        return false;
    const std::uint32_t flags = number(bits, 8);
    number(bits, 24); // time, system
    number(bits, 24);
    if (flags & 4) {
        for (std::uint32_t extra = number(bits, 16); extra > 0 && !bits->lacks; --extra)
            number(bits, 8);
    }
    for (const std::uint32_t text : {8U, 16U}) { // name, comment
        while (flags & text && !bits->lacks && number(bits, 8) != 0)
            ;
    }
    if (flags & 2)
        number(bits, 16);
    m_state = bits->lacks ? State::Head : State::Block;
    return true;
}

bool Inflate::block(Bits *bits)
{
    if (m_last) {
        m_state = State::Sum;
        return true;
    }
    const bool last = number(bits, 1);
    const std::uint32_t type = number(bits, 2);
    if (bits->lacks || type == 3)
        return false;
    if (type == 0) {
        number(bits, bits->have % 8);
        const std::uint32_t size = number(bits, 16), other = number(bits, 16);
        if (bits->lacks || size != (~other & 0xFFFF))
            return false;
        m_left = size;
        m_state = State::Stored;
        m_last = last;
        return true;
    }
    std::uint8_t lengths[320] = {};
    std::size_t symbols = 288, distances = 30;
    if (type == 1) {
        for (std::size_t i = 0; i < symbols; ++i)
            lengths[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
        std::fill(lengths + symbols, lengths + symbols + distances, std::uint8_t(5));
    } else {
        static constexpr std::uint8_t Order[] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
        symbols = number(bits, 5) + 257;
        distances = number(bits, 5) + 1;
        const std::size_t count = number(bits, 4) + 4;
        std::uint8_t first[19] = {};
        for (std::size_t i = 0; i < count; ++i)
            first[Order[i]] = std::uint8_t(number(bits, 3));
        if (bits->lacks || symbols > 286 || !build(first, 19, &m_symbols))
            return false;
        for (std::size_t i = 0; i < symbols + distances;) {
            const int s = symbol(bits, m_symbols);
            if (s < 0)
                return false;
            if (s < 16) {
                lengths[i++] = std::uint8_t(s);
                continue;
            }
            const std::size_t times = s == 16 ? 3 + number(bits, 2) : s == 17 ? 3 + number(bits, 3) : 11 + number(bits, 7);
            if (bits->lacks || (s == 16 && i == 0) || i + times > symbols + distances)
                return false;
            std::fill(lengths + i, lengths + i + times, s == 16 ? lengths[i - 1] : std::uint8_t(0));
            i += times;
        }
    }
    m_state = State::Codes;
    m_last = last;
    return build(lengths, symbols, &m_symbols) && build(lengths + symbols, distances, &m_distances);
}

bool Inflate::stored(Bits *bits)
{
    for (; m_left > 0; --m_left) {
        const std::uint32_t byte = number(bits, 8);
        if (bits->lacks)
            return true;
        if (!put(std::uint8_t(byte)))
            return false;
        m_bits = *bits;
    }
    m_state = State::Block;
    return true;
}

bool Inflate::codes(Bits *bits)
{
    static constexpr std::uint16_t Lengths[] = {3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23, 27,
                                                31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
    static constexpr std::uint8_t LengthBits[] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2,
                                                  2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
    static constexpr std::uint16_t Distances[] = {1,   2,   3,   4,   5,   7,    9,    13,   17,   25,
                                                  33,  49,  65,  97,  129, 193,  257,  385,  513,  769,
                                                  1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
    for (;;) {
        const int s = symbol(bits, m_symbols);
        if (s < 0 || s > 285)
            return bits->lacks;
        if (s == 256) {
            m_state = State::Block;
            return true;
        }
        if (s < 256) {
            if (!put(std::uint8_t(s)))
                return false;
        } else {
            std::size_t length = Lengths[s - 257] + number(bits, LengthBits[s - 257]);
            const int d = symbol(bits, m_distances);
            if (d < 0 || d > 29)
                return bits->lacks;
            const std::size_t distance = Distances[d] + number(bits, d < 4 ? 0 : d / 2 - 1);
            if (bits->lacks)
                return true;
            if (distance > m_end)
                return false;
            for (; length > 0; --length) {
                if (!put(std::uint8_t(m_out[m_end - distance])))
                    return false;
            }
        }
        m_bits = *bits;
    }
}

bool Inflate::sum(Bits *bits)
{
    number(bits, bits->have % 8);
    number(bits, 32);
    if (m_format == Format::Gzip)
        number(bits, 32); // and the size
    if (!bits->lacks)
        m_state = State::Done;
    return true;
}

bool Inflate::put(std::uint8_t byte)
{
    if (m_end == m_out.size()) {
        if (!flush())
            return false;
        std::copy(m_out.end() - Window, m_out.end(), m_out.begin());
        m_end = m_sent = Window;
    }
    m_out[m_end++] = char(byte);
    return true;
}

bool Inflate::flush()
{
    const std::size_t from = std::exchange(m_sent, m_end);
    return from == m_end || m_take(m_out.data() + from, m_end - from);
}

} // namespace osc
#endif // OSC_FEATURE_INFLATE

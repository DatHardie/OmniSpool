#ifndef OSC_INFLATE_H
#define OSC_INFLATE_H

#include "OscFeatures.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#if OSC_FEATURE_INFLATE
namespace osc {

// Unpacks gzip (RFC 1952)
// Displays have a decoder in their ROM
class Inflate
{
public:
    using Take = std::function<bool(const char *data, std::size_t size)>;

    explicit Inflate(Take take);

    // false: damaged or refused; ignores the check sum
    bool feed(const char *data, std::size_t size);
    bool isComplete() const { return m_state == State::Done; }

private:
    enum class State { Head, Block, Stored, Codes, Done, Bad };
    using Table = std::vector<std::uint16_t>; // by 15 bits: symbol * 16 + length

    // Bits of m_in, low ones first
    struct Bits
    {
        std::size_t at = 0; // next byte of m_in
        std::uint64_t hold = 0;
        int have = 0;
        bool lacks = false; // more input needed
    };
    void fill(Bits *bits) const;
    std::uint32_t number(Bits *bits, int count) const;
    int symbol(Bits *bits, const Table &table) const; // -1: none
    static bool build(const std::uint8_t *lengths, std::size_t count, Table *table);

    bool head(Bits *bits);
    bool block(Bits *bits);
    bool stored(Bits *bits);
    bool codes(Bits *bits);
    bool put(std::uint8_t byte);
    bool flush();

    Take m_take;
    State m_state = State::Head;
    std::string m_in; // not used up yet
    Bits m_bits;
    bool m_last = false; // block
    std::size_t m_left = 0; // of a stored block
    Table m_symbols, m_distances;
    std::vector<char> m_out; // the last 32 KB, then new bytes
    std::size_t m_end = 0, m_sent = 0;
};

} // namespace osc
#endif // OSC_FEATURE_INFLATE

#endif // OSC_INFLATE_H

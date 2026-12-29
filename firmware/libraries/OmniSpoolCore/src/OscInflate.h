#ifndef OSC_INFLATE_H
#define OSC_INFLATE_H

#include "OscFeatures.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace osc {

// One packed stream after another
// Displays have a decoder in their ROM
class Unpacker
{
public:
    enum class Format { Gzip, Zlib }; // RFC 1952, RFC 1950
    using Take = std::function<bool(const char *data, std::size_t size)>;

    virtual ~Unpacker() = default;
    virtual void start(Format format, Take take) = 0;
    // false: damaged or refused; ignores the check sum
    virtual bool feed(const char *data, std::size_t size) = 0;
    virtual bool isComplete() const = 0;  // with its check sum
    virtual std::size_t used() const = 0; // bytes of the last feed()
};

#if OSC_FEATURE_INFLATE
class Inflate : public Unpacker
{
public:
    Inflate();
    explicit Inflate(Take take); // gzip

    void start(Format format, Take take) override;
    bool feed(const char *data, std::size_t size) override;
    bool isComplete() const override { return m_state == State::Done; }
    std::size_t used() const override { return m_used; }

private:
    enum class State { Head, Block, Stored, Codes, Sum, Done, Bad };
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
    bool sum(Bits *bits);
    bool put(std::uint8_t byte);
    bool flush();

    Take m_take;
    Format m_format = Format::Gzip;
    State m_state = State::Head;
    std::size_t m_used = 0;
    std::string m_in; // not used up yet
    Bits m_bits;
    bool m_last = false; // block
    std::size_t m_left = 0; // of a stored block
    Table m_symbols, m_distances;
    std::vector<char> m_out; // the last 32 KB, then new bytes
    std::size_t m_end = 0, m_sent = 0;
};

#endif // OSC_FEATURE_INFLATE

} // namespace osc

#endif // OSC_INFLATE_H

#include "OscCbor.h"

#include "OscStrings.h"

#include <climits>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace osc::cbor {

namespace {

enum Major { Unsigned, Negative, ByteString, TextString, ArrayType, MapType, Tag, Simple };
constexpr unsigned char Break = 0xFF;

struct Head
{
    int major = 0;
    int info = 0;
    bool indefinite = false; // also the break
    unsigned long long value = 0;
    std::size_t size = 0; // 0: damaged
};

unsigned char at(const Bytes &data, std::size_t pos)
{
    return static_cast<unsigned char>(data[pos]);
}

Head readHead(const Bytes &data, std::size_t pos)
{
    Head h;
    if (pos >= data.size())
        return h;
    h.major = at(data, pos) >> 5;
    h.info = at(data, pos) & 0x1F;
    if (h.info < 24) {
        h.value = static_cast<unsigned long long>(h.info);
        h.size = 1;
        return h;
    }
    if (h.info == 31) {
        h.indefinite = true;
        h.size = h.major == Unsigned || h.major == Negative || h.major == Tag ? 0 : 1;
        return h;
    }
    if (h.info > 27)
        return h; // reserved
    const std::size_t bytes = std::size_t(1) << (h.info - 24);
    if (data.size() - pos - 1 < bytes)
        return h;
    for (std::size_t i = 0; i < bytes; ++i)
        h.value = h.value << 8 | at(data, pos + 1 + i);
    // Simple values below 32 need one byte
    if (h.major == Simple && h.info == 24 && h.value < 32)
        return h;
    h.size = 1 + bytes;
    return h;
}

// Appends the string; its bytes, 0: damaged
std::size_t stringLength(const Bytes &data, std::size_t pos, const Head &head, Bytes *content)
{
    const auto chunk = [&data, content](std::size_t start, const Head &h) -> std::size_t {
        if (h.value > data.size() - start - h.size)
            return 0;
        const Bytes text = data.substr(start + h.size, static_cast<std::size_t>(h.value));
        if (h.major == TextString && !isUtf8(text))
            return 0;
        if (content)
            *content += text;
        return h.size + text.size();
    };
    if (!head.indefinite)
        return chunk(pos, head);
    std::size_t end = pos + head.size;
    while (end < data.size() && at(data, end) != Break) {
        const Head h = readHead(data, end);
        const std::size_t length = h.size && h.major == head.major && !h.indefinite ? chunk(end, h) : 0;
        if (length == 0)
            return 0;
        end += length;
    }
    return end < data.size() ? end + 1 - pos : 0;
}

// An open array or map
struct Open
{
    bool indefinite = false;
    bool map = false;
    bool odd = false; // key without value, if indefinite
    unsigned long long left = 0;
};

std::uint16_t toHalf(float value)
{
    std::uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof bits);
    const std::uint32_t sign = bits >> 16 & 0x8000;
    const int exponent = static_cast<int>(bits >> 23 & 0xFF) - 127 + 15;
    std::uint32_t mantissa = bits & 0x7FFFFF;
    if (exponent >= 31) // too large, infinite or no number
        return static_cast<std::uint16_t>(sign | 0x7C00 | (exponent == 143 && mantissa ? 0x200 : 0));
    if (exponent < -10)
        return static_cast<std::uint16_t>(sign);
    int shift = 13;
    std::uint32_t half = 0;
    if (exponent <= 0) {
        mantissa |= 0x800000; // subnormal
        shift = 14 - exponent;
    } else {
        half = static_cast<std::uint32_t>(exponent) << 10;
    }
    half |= mantissa >> shift;
    const std::uint32_t rest = mantissa & ((std::uint32_t(1) << shift) - 1);
    const std::uint32_t middle = std::uint32_t(1) << (shift - 1);
    if (rest > middle || (rest == middle && (half & 1)))
        ++half; // may carry into the exponent
    return static_cast<std::uint16_t>(sign | half);
}

double fromHalf(std::uint16_t half)
{
    const int exponent = half >> 10 & 0x1F;
    const int mantissa = half & 0x3FF;
    double value = 0;
    if (exponent == 31)
        value = mantissa ? std::nan("") : HUGE_VAL;
    else if (exponent == 0)
        value = std::ldexp(mantissa, -24);
    else
        value = std::ldexp(mantissa + 1024, exponent - 25);
    return half & 0x8000 ? -value : value;
}

template <typename T, typename Bits>
double bitsTo(unsigned long long value)
{
    const Bits bits = static_cast<Bits>(value);
    T out = 0;
    std::memcpy(&out, &bits, sizeof out);
    return static_cast<double>(out);
}

Bytes bigEndian(int first, unsigned long long value, int bytes)
{
    Bytes out(1, static_cast<char>(first));
    for (int i = bytes - 1; i >= 0; --i)
        out += static_cast<char>(value >> (8 * i) & 0xFF);
    return out;
}

} // namespace

// Without recursion: a tag may nest deeply
std::size_t itemLength(const Bytes &data, std::size_t pos)
{
    const std::size_t start = pos;
    std::vector<Open> open;
    bool tagged = false;
    for (;;) {
        const Head h = readHead(data, pos);
        if (h.size == 0)
            return 0;
        if (h.major == Tag) {
            tagged = true;
            pos += h.size;
            continue;
        }
        if (h.major == Simple && h.indefinite) {
            if (open.empty() || !open.back().indefinite || open.back().odd || tagged)
                return 0;
            open.pop_back();
            pos += h.size;
        } else if (h.major == ByteString || h.major == TextString) {
            const std::size_t length = stringLength(data, pos, h, nullptr);
            if (length == 0)
                return 0;
            pos += length;
        } else {
            pos += h.size;
            if (h.major == ArrayType || h.major == MapType) {
                if (h.value > data.size() - pos)
                    return 0; // more items than bytes
                const bool map = h.major == MapType;
                if (h.indefinite || h.value > 0) {
                    open.push_back({h.indefinite, map, false, map ? 2 * h.value : h.value});
                    tagged = false;
                    continue;
                }
            }
        }
        tagged = false;
        // The item is complete, maybe also its containers
        while (!open.empty()) {
            Open &o = open.back();
            if (o.indefinite) {
                o.odd = o.map && !o.odd;
                break;
            }
            if (--o.left > 0)
                break;
            open.pop_back();
        }
        if (open.empty())
            return pos - start;
    }
}

Value decode(const Bytes &raw)
{
    Value v;
    if (itemLength(raw, 0) == 0)
        return v;
    const Head h = readHead(raw, 0);
    v.kind = Value::Kind::Other;
    switch (h.major) {
    case Unsigned:
    case Negative: {
        const bool negative = h.major == Negative;
        if (h.value <= static_cast<unsigned long long>(LLONG_MAX)) {
            v.kind = Value::Kind::Integer;
            v.integer = negative ? -1 - static_cast<long long>(h.value) : static_cast<long long>(h.value);
        } else {
            v.kind = Value::Kind::Double;
            v.number = negative ? -1.0 - static_cast<double>(h.value) : static_cast<double>(h.value);
        }
        break;
    }
    case ByteString:
    case TextString:
        v.kind = h.major == ByteString ? Value::Kind::Bytes : Value::Kind::Text;
        stringLength(raw, 0, h, &v.data);
        break;
    case ArrayType:
        v.kind = Value::Kind::Array;
        for (std::size_t pos = h.size; h.indefinite ? at(raw, pos) != Break : v.items.size() < h.value;) {
            const std::size_t length = itemLength(raw, pos);
            v.items.push_back(raw.substr(pos, length));
            pos += length;
        }
        break;
    case Simple:
        if (h.info == 20 || h.info == 21) {
            v.kind = Value::Kind::Bool;
            v.flag = h.info == 21;
        } else if (h.info >= 25 && h.info <= 27) {
            v.kind = Value::Kind::Double;
            v.number = h.info == 25   ? fromHalf(static_cast<std::uint16_t>(h.value))
                       : h.info == 26 ? bitsTo<float, std::uint32_t>(h.value)
                                      : bitsTo<double, std::uint64_t>(h.value);
        }
        break;
    default:
        break;
    }
    return v;
}

MapHead mapHead(const Bytes &data, std::size_t pos)
{
    const std::size_t start = pos;
    Head h = readHead(data, pos);
    while (h.size && h.major == Tag) {
        pos += h.size;
        h = readHead(data, pos);
    }
    if (h.size == 0 || h.major != MapType)
        return {};
    return {pos + h.size - start, h.indefinite, h.value};
}

Bytes head(int major, unsigned long long value)
{
    const int type = major << 5;
    if (value < 24)
        return Bytes(1, static_cast<char>(type | static_cast<int>(value)));
    if (value <= 0xFF)
        return bigEndian(type | 24, value, 1);
    if (value <= 0xFFFF)
        return bigEndian(type | 25, value, 2);
    if (value <= 0xFFFFFFFF)
        return bigEndian(type | 26, value, 4);
    return bigEndian(type | 27, value, 8);
}

Bytes integer(long long value)
{
    return value < 0 ? head(Negative, static_cast<unsigned long long>(-1 - value))
                     : head(Unsigned, static_cast<unsigned long long>(value));
}

Bytes half(float value)
{
    return bigEndian(0xF9, toHalf(value), 2);
}

Bytes single(float value)
{
    std::uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof bits);
    return bigEndian(0xFA, bits, 4);
}

Bytes real(double value)
{
    std::uint64_t bits = 0;
    std::memcpy(&bits, &value, sizeof bits);
    return bigEndian(0xFB, bits, 8);
}

double nearestHalf(float value)
{
    return fromHalf(toHalf(value));
}

} // namespace osc::cbor

#ifndef OSC_CBOR_H
#define OSC_CBOR_H

#include "OscBytes.h"

#include <cstddef>
#include <vector>

// CBOR items (RFC 8949) for OpenPrintTag
namespace osc::cbor {

struct Value
{
    enum class Kind { Invalid, Integer, Double, Bytes, Text, Array, Bool, Other };
    Kind kind = Kind::Invalid;
    long long integer = 0;
    double number = 0; // also integers beyond 64 bits
    bool flag = false;
    Bytes data;               // bytes or UTF-8 text
    std::vector<Bytes> items; // array, each item raw
};

// Tags, maps, null and simple values: Other
Value decode(const Bytes &raw);
// Item size including tags, 0: damaged
std::size_t itemLength(const Bytes &data, std::size_t pos);

// Map head at pos, after its tags
struct MapHead
{
    std::size_t size = 0; // with the tags, 0: no map
    bool indefinite = false;
    unsigned long long pairs = 0; // unless indefinite
};
MapHead mapHead(const Bytes &data, std::size_t pos);

// Shortest head of a major type
Bytes head(int major, unsigned long long value);
Bytes integer(long long value);
Bytes half(float value);
Bytes single(float value);
Bytes real(double value);
// Rounded to the nearest half, ties to even
double nearestHalf(float value);

} // namespace osc::cbor

#endif // OSC_CBOR_H

#ifndef OSC_BYTES_H
#define OSC_BYTES_H

#include <string>
#include <string_view>
#include <vector>

namespace osc {

// Raw bytes; may contain zero bytes
using Bytes = std::string;

// Upper-case hex, two digits per byte
std::string toHex(std::string_view bytes);
// Strict hex; on false *out is unchanged
bool fromHex(std::string_view hex, Bytes *out);
// As QByteArray::fromHex: skips other characters
Bytes looseHex(std::string_view hex);
// As QByteArray::mid: empty past the end
Bytes slice(const Bytes &bytes, size_t pos, size_t len = Bytes::npos);
// Overwrites a password or key, then clears it
void wipe(std::string *secret);
void wipe(std::vector<std::string> *secrets);

} // namespace osc

#endif // OSC_BYTES_H

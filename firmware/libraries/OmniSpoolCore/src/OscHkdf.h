#ifndef OSC_HKDF_H
#define OSC_HKDF_H

#include "OscBytes.h"

#include <cstddef>
#include <functional>

namespace osc {

// HMAC-SHA256(key, message); the platform provides it
using HmacSha256 = std::function<Bytes(const Bytes &key, const Bytes &message)>;

// HKDF-SHA256, RFC 5869; empty on bad input
Bytes hkdfSha256(const Bytes &ikm, const Bytes &salt, const Bytes &info, std::size_t length,
                 const HmacSha256 &hmac);

} // namespace osc

#endif // OSC_HKDF_H

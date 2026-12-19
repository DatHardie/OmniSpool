#include "OscHkdf.h"

namespace osc {

Bytes hkdfSha256(const Bytes &ikm, const Bytes &salt, const Bytes &info, std::size_t length,
                 const HmacSha256 &hmac)
{
    constexpr std::size_t HashLen = 32;
    if (!hmac || length > 255 * HashLen)
        return {};
    // 2.2: no salt means HashLen zeros
    const Bytes prk = hmac(salt.empty() ? Bytes(HashLen, '\0') : salt, ikm);
    if (prk.size() != HashLen)
        return {}; // hook is no HMAC-SHA256
    Bytes out, t;
    for (unsigned counter = 1; out.size() < length; ++counter) {
        t = hmac(prk, t + info + char(counter));
        if (t.size() != HashLen)
            return {};
        out += t;
    }
    out.resize(length);
    return out;
}

} // namespace osc

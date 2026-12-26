#include "OscAccess.h"

namespace osc::access {

#if OSC_FEATURE_PC_EXTRAS
Text passwordError(const std::string &password)
{
    if (password.size() < MinPassword || password.size() > MaxPassword)
        return OSC_TR("Access", "The access password needs %1 to %2 bytes (umlauts count twice).")
            .arg(static_cast<int>(MinPassword))
            .arg(static_cast<int>(MaxPassword));
    return {};
}
#endif // OSC_FEATURE_PC_EXTRAS

Bytes proof(const Bytes &key, const Bytes &nonce, const HmacSha256 &hmac)
{
    return hmac(key, "OmniSpool login" + nonce);
}

bool isSame(const Bytes &a, const Bytes &b)
{
    if (a.size() != b.size())
        return false;
    unsigned char difference = 0;
    for (std::size_t i = 0; i < a.size(); ++i)
        difference |= static_cast<unsigned char>(a[i] ^ b[i]);
    return difference == 0;
}

} // namespace osc::access

#ifndef OSC_ACCESS_H
#define OSC_ACCESS_H

#include "OscBytes.h"
#include "OscHkdf.h"
#include "OscText.h"

#include <cstddef>
#include <cstdint>

// Password of a reader in the network
// Apps derive a key; readers never get passwords
namespace osc::access {

constexpr std::size_t SaltSize = 16, KeySize = 32, NonceSize = 16;
constexpr std::size_t MinPassword = 8, MaxPassword = 63; // bytes, as for Wi-Fi
constexpr std::uint32_t Rounds = 600000; // PBKDF2-HMAC-SHA256, OWASP 2026
constexpr std::uint32_t MinRounds = 100000, MaxRounds = 5000000; // of a reader

struct Access
{
    Bytes salt, key; // empty: everyone may use the reader
    std::uint32_t rounds = 0;

    bool isSet() const { return !key.empty(); }
    bool isGood() const
    {
        return salt.size() == SaltSize && key.size() == KeySize && rounds >= MinRounds && rounds <= MaxRounds;
    }
};

#if OSC_FEATURE_PC_EXTRAS
// Empty: may be used
Text passwordError(const std::string &password);
#endif
// Answer to the reader's nonce: proves the key
Bytes proof(const Bytes &key, const Bytes &nonce, const HmacSha256 &hmac);
// Takes as long for a wrong one
bool isSame(const Bytes &a, const Bytes &b);

} // namespace osc::access

#endif // OSC_ACCESS_H

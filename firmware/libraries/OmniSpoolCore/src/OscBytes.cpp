#include "OscBytes.h"

namespace osc {
namespace {

int nibble(char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

} // namespace

std::string toHex(std::string_view bytes)
{
    static const char digits[] = "0123456789ABCDEF";
    std::string out;
    out.reserve(bytes.size() * 2);
    for (unsigned char b : bytes) {
        out += digits[b >> 4];
        out += digits[b & 0x0F];
    }
    return out;
}

bool fromHex(std::string_view hex, Bytes *out)
{
    if (hex.size() % 2 != 0)
        return false;
    Bytes bytes;
    bytes.reserve(hex.size() / 2);
    for (size_t i = 0; i < hex.size(); i += 2) {
        const int hi = nibble(hex[i]), lo = nibble(hex[i + 1]);
        if (hi < 0 || lo < 0)
            return false;
        bytes += char(hi << 4 | lo);
    }
    *out = std::move(bytes);
    return true;
}

Bytes looseHex(std::string_view hex)
{
    std::string digits;
    for (const char c : hex) {
        if (nibble(c) >= 0)
            digits += c;
    }
    // Odd count: the first digit is a byte
    if (digits.size() % 2 != 0)
        digits.insert(digits.begin(), '0');
    Bytes bytes;
    fromHex(digits, &bytes);
    return bytes;
}

#if OSC_FEATURE_BLOCK_WRITE
static bool isHexSeparator(char c)
{
    return c == ' ' || (c >= '\t' && c <= '\r') || c == ':' || c == '-';
}

bool isTypedHex(std::string_view text)
{
    for (const char c : text) {
        if (!isHexSeparator(c) && nibble(c) < 0)
            return false;
    }
    return true;
}

bool typedHex(std::string_view text, Bytes *out)
{
    std::string digits;
    for (const char c : text) {
        if (!isHexSeparator(c))
            digits += c;
    }
    Bytes bytes;
    if (digits.empty() || !fromHex(digits, &bytes))
        return false;
    *out = std::move(bytes);
    return true;
}
#endif // OSC_FEATURE_BLOCK_WRITE

Bytes slice(const Bytes &bytes, size_t pos, size_t len)
{
    return pos > bytes.size() ? Bytes() : bytes.substr(pos, len);
}

void wipe(std::string *secret)
{
    secret->resize(secret->capacity());
    volatile char *bytes = secret->data(); // not optimized away
    for (size_t i = 0; i < secret->size(); ++i)
        bytes[i] = 0;
    secret->clear();
}

void wipe(std::vector<std::string> *secrets)
{
    for (std::string &secret : *secrets)
        wipe(&secret);
    secrets->clear();
}

} // namespace osc

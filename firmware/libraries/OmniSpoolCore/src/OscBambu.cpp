#include "OscBambu.h"

#include <algorithm>

namespace osc::bambu {

namespace {

// As QByteArray::mid: empty past the end
Bytes slice(const Bytes &b, std::size_t pos, std::size_t len)
{
    return pos > b.size() ? Bytes() : b.substr(pos, len);
}

// Printable ASCII up to the first zero byte
std::string printable(const Bytes &bytes)
{
    std::string out;
    for (const char c : bytes) {
        if (c == 0)
            break;
        if (c >= 32 && c < 127)
            out += c;
    }
    const std::size_t first = out.find_first_not_of(' ');
    if (first == std::string::npos)
        return {};
    return out.substr(first, out.find_last_not_of(' ') - first + 1);
}

// ASCII only, no locale: UIDs are hex
bool equalNoCase(const std::string &a, const std::string &b)
{
    const auto fold = [](unsigned char c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; };
    return a.size() == b.size()
        && std::equal(a.begin(), a.end(), b.begin(),
                      [&fold](unsigned char x, unsigned char y) { return fold(x) == fold(y); });
}

// Block start, or npos when past the data
std::size_t blockStart(const Bytes &data, int block)
{
    if (block < 0 || std::size_t(block) > data.size() / Dump::BlockSize)
        return std::string::npos;
    return std::size_t(block) * Dump::BlockSize;
}

} // namespace

bool Dump::isValid() const
{
    return !uid.empty() && data.size() == std::size_t(BlockCount * BlockSize);
}

std::string Dump::text(int block) const
{
    const std::size_t at = blockStart(data, block);
    return at == std::string::npos ? std::string() : printable(slice(data, at, BlockSize));
}

std::string Dump::variantId() const
{
    return printable(slice(data, BlockSize, 8));
}

std::string Dump::colorRgba() const
{
    return "#" + osc::toHex(slice(data, 5 * BlockSize, 4));
}

std::string Dump::toHex() const
{
    return osc::toHex(data);
}

std::string Dump::blockHex(int block) const
{
    const std::size_t at = blockStart(data, block);
    return at == std::string::npos ? std::string() : osc::toHex(slice(data, at, BlockSize));
}

int Dump::addDerivedKeys(const HmacSha256 &hmac)
{
    Bytes bytes;
    if (!isValid() || !fromHex(uid, &bytes) || bytes.empty())
        return 0;
    const std::vector<Bytes> keysA = deriveKeysA(bytes, hmac), keysB = deriveKeysB(bytes, hmac);
    if (keysA.size() < 16 || keysB.size() < 16)
        return 0;
    int filled = 0;
    for (int sector = 0; sector < 16; ++sector) {
        const std::size_t at = std::size_t(sector * 4 + 3) * BlockSize;
        const auto fill = [this](std::size_t key, const Bytes &derived) {
            if (data.compare(key, 6, Bytes(6, '\0')) != 0)
                return false;
            data.replace(key, 6, derived);
            return true;
        };
        const bool a = fill(at, keysA[std::size_t(sector)]), b = fill(at + 10, keysB[std::size_t(sector)]);
        filled += a || b ? 1 : 0;
    }
    return filled;
}

Dump Dump::fromHexBlocks(const std::string &uid, const std::vector<std::string> &blocks)
{
    Dump dump;
    if (blocks.size() != std::size_t(BlockCount))
        return dump;
    Bytes data;
    for (const std::string &hex : blocks) {
        Bytes bytes;
        if (hex.size() != 2 * BlockSize || !fromHex(hex, &bytes))
            return dump;
        data += bytes;
    }
    dump.uid = uid;
    dump.data = data;
    return dump;
}

namespace {

// HKDF-SHA256 (RFC 5869) as RFID Tag Guide deriveKeys.py
std::vector<Bytes> deriveKeys(const Bytes &uid, const Bytes &info, const HmacSha256 &hmac)
{
    static const Bytes master("\x9a\x75\x9c\xf2\xc4\xf7\xca\xff\x22\x2c\xb9\x76\x9b\x41\xbc\x96", 16);
    if (uid.empty())
        return {};
    const Bytes okm = hkdfSha256(uid, master, info, 16 * 6, hmac);
    std::vector<Bytes> keys;
    for (std::size_t i = 0; i + 6 <= okm.size(); i += 6)
        keys.push_back(okm.substr(i, 6));
    return keys;
}

} // namespace

std::vector<Bytes> Dump::deriveKeysA(const Bytes &uid, const HmacSha256 &hmac)
{
    return deriveKeys(uid, Bytes("RFID-A\0", 7), hmac);
}

// Matches every key B of the shipped dumps
std::vector<Bytes> Dump::deriveKeysB(const Bytes &uid, const HmacSha256 &hmac)
{
    return deriveKeys(uid, Bytes("RFID-B\0", 7), hmac);
}

bool Dump::sameClone(const Dump &a, const Dump &b)
{
    if (!equalNoCase(a.uid, b.uid) || a.data.size() != b.data.size())
        return false;
    for (int blk = 0; blk < BlockCount; ++blk) {
        const std::size_t at = std::size_t(blk) * BlockSize;
        const bool trailer = blk % 4 == 3;
        const std::size_t from = trailer ? at + 6 : at;
        const std::size_t len = trailer ? 4 : BlockSize;
        if (slice(a.data, from, len) != slice(b.data, from, len))
            return false;
    }
    return true;
}

} // namespace osc::bambu

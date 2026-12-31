#include "OscBambu.h"

#include "OscStrings.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace osc::bambu {

namespace {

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

// Block start, or npos when past the data
std::size_t blockStart(const Bytes &data, int block)
{
    if (block < 0 || (std::size_t(block) + 1) * Dump::BlockSize > data.size())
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

#if OSC_FEATURE_PC_EXTRAS
std::string Dump::variantId() const
{
    return printable(slice(data, BlockSize, 8));
}
#endif // OSC_FEATURE_PC_EXTRAS

Values Dump::values() const
{
    Values out;
    if (!isValid())
        return out;
    const auto number = [this](int block, int byte) {
        const std::size_t at = std::size_t(block * BlockSize + byte);
        return int(std::uint8_t(data[at])) | int(std::uint8_t(data[at + 1])) << 8;
    };
    out.weight = number(5, 4);
    float diameter = 0;
    static_assert(sizeof diameter == 4);
    std::uint32_t bits = std::uint32_t(number(5, 8)) | std::uint32_t(number(5, 10)) << 16;
    std::memcpy(&diameter, &bits, sizeof diameter);
    // Also false for "not a number"
    if (diameter > 0 && diameter < 10)
        out.diameter = std::round(diameter * 100) / 100;
    out.dryTemp = number(6, 0);
    out.dryTime = number(6, 2);
    out.nozzleMax = number(6, 8);
    out.nozzleMin = number(6, 10);
    return out;
}

std::string Dump::colorRgba() const
{
    return "#" + osc::toHex(slice(data, 5 * BlockSize, 4));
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

std::string Dump::toJson() const
{
    std::string out = "{\"blocks\":[";
    for (int block = 0; block < BlockCount; ++block)
        out += (block ? ",\"" : "\"") + blockHex(block) + '"';
    return out + "],\"uid\":\"" + uid + "\"}";
}

bool isFileName(const std::string &uid)
{
    return !uid.empty() && uid.size() <= 20 && std::all_of(uid.begin(), uid.end(), [](char c) {
        return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
    });
}

bool isCloneUid(const std::string &uid)
{
    Bytes bytes;
    return uid.size() == 8 && fromHex(uid, &bytes);
}

Found judge(const std::string &uid, bool readable, const Dump &content, bool ownScan)
{
    if (!readable)
        return Found::Kept;
    if (content.isValid())
        return equalNoCase(content.uid, uid) ? Found::Dump : Found::Kept;
    return ownScan ? Found::Broken : Found::None;
}

Keep keep(Found found, const Dump &stored, const Dump &read)
{
    switch (found) {
    case Found::None:
        return Keep::Save;
    case Found::Broken:
        return Keep::Replace;
    case Found::Kept:
        return Keep::Unusable;
    case Found::Dump:
        break;
    }
    return Dump::sameClone(stored, read) ? Keep::Stored : Keep::Differs;
}

Text keepText(Keep keep, const std::string &uid)
{
    switch (keep) {
    case Keep::Save:
    case Keep::Replace:
        break;
    case Keep::Stored:
        return OSC_TR("BambuRead", "This tag is already saved.");
    case Keep::Differs:
        return OSC_TR("BambuRead", "Warning: the tag differs from the saved data of tag %1; the "
                                   "saved file is kept.").arg(uid);
    case Keep::Unusable:
        return OSC_TR("BambuRead", "The stored file for tag %1 cannot be read or belongs to another tag. It stays; "
                                   "the tag was not saved.").arg(uid);
    }
    return {};
}

Text notSavedText(const std::string &folder)
{
    return OSC_TR("BambuRead", "The tag could not be saved in %1.").arg(folder);
}

int draw(std::uint32_t count, std::uint32_t random, const std::string &before,
         const std::function<std::string(std::uint32_t)> &uid, const std::function<bool(const std::string &)> &usable)
{
    if (count == 0)
        return -1;
    std::uint32_t at = random % count;
    if (count > 1 && uid(at) == before)
        at = (at + 1) % count;
    for (std::uint32_t i = 0; i < std::min(count, MaxDraws); ++i, at = (at + 1) % count) {
        if (usable(uid(at)))
            return static_cast<int>(at);
    }
    return -1;
}

} // namespace osc::bambu

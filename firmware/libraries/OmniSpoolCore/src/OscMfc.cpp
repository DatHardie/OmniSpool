#include "OscMfc.h"

#include "OscNdef.h"

namespace osc::mfc {

namespace {

constexpr std::uint8_t GpbMad1 = 0xC1; // AN10787 2.4: DA, MA, version 1
constexpr std::uint8_t GpbMad2 = 0xC2;
constexpr std::uint8_t GpbSector16 = 0x00; // RFU, AN10787 2.4
const char NdefAid[] = "\x03\xE1"; // memory order, AN10787 3.7

Bytes ndefAccess(Protection protection)
{
    switch (protection) {
    case Protection::None:
        return accessBytes({0, 0, 0, 3}); // 7F 07 88
    case Protection::Password:
        return accessBytes({4, 4, 4, 3}); // 78 77 88: write with key B
    case Protection::Lock:
        return accessBytes({2, 2, 2, 6}); // 07 8F 0F
    }
    return {};
}

Bytes madAccess(Protection protection)
{
    return protection == Protection::Lock ? accessBytes({2, 2, 2, 6}) : accessBytes({4, 4, 4, 3});
}

Bytes keyBFor(Protection protection, const Bytes &keyB)
{
    return protection == Protection::Password ? keyB : transportKey();
}

Bytes madDirectory(int aids)
{
    Bytes dir(1, char(0x01)); // info byte, as Android, ESPHome, Adafruit
    for (int i = 0; i < aids; ++i)
        dir += NdefAid;
    return Bytes(1, char(madCrc(dir))) + dir;
}

} // namespace

Bytes transportKey()
{
    return Bytes(6, char(0xFF));
}

Bytes madKeyA()
{
    return Bytes("\xA0\xA1\xA2\xA3\xA4\xA5", 6);
}

Bytes transportAccess()
{
    return accessBytes({0, 0, 0, 1});
}

Bytes transportTrailer(const Bytes &keyA, const Bytes &keyB)
{
    return trailer(keyA, transportAccess(), GpbTransport, keyB);
}

Bytes ndefKeyA()
{
    return Bytes("\xD3\xF7\xD3\xF7\xD3\xF7", 6);
}

Bytes accessBytes(const Conditions &c)
{
    std::uint8_t c1 = 0, c2 = 0, c3 = 0;
    for (int i = 0; i < 4; ++i) {
        c1 |= std::uint8_t(((c[i] >> 2) & 1) << i);
        c2 |= std::uint8_t(((c[i] >> 1) & 1) << i);
        c3 |= std::uint8_t((c[i] & 1) << i);
    }
    // MF1S50YYX_V1 Rev. 3.2, Figure 10
    Bytes out(3, '\0');
    out[0] = char(((~c2 & 0x0F) << 4) | (~c1 & 0x0F));
    out[1] = char((c1 << 4) | (~c3 & 0x0F));
    out[2] = char((c3 << 4) | c2);
    return out;
}

bool accessBytesValid(const Bytes &bytes)
{
    if (bytes.size() != 3)
        return false;
    const std::uint8_t b6 = std::uint8_t(bytes[0]), b7 = std::uint8_t(bytes[1]),
                       b8 = std::uint8_t(bytes[2]);
    return (b6 & 0x0F) == ((~b7 >> 4) & 0x0F) && (b6 >> 4) == (~b8 & 0x0F)
        && (b7 & 0x0F) == ((~b8 >> 4) & 0x0F);
}

bool decodeAccess(const Bytes &bytes, Conditions *conditions)
{
    if (!accessBytesValid(bytes))
        return false;
    const std::uint8_t c1 = std::uint8_t(bytes[1]) >> 4;
    const std::uint8_t c2 = std::uint8_t(bytes[2]) & 0x0F;
    const std::uint8_t c3 = std::uint8_t(bytes[2]) >> 4;
    for (int i = 0; i < 4; ++i)
        (*conditions)[i] =
            std::uint8_t((((c1 >> i) & 1) << 2) | (((c2 >> i) & 1) << 1) | ((c3 >> i) & 1));
    return true;
}

int sectorCount(int tagBlocks)
{
    return tagBlocks <= 128 ? tagBlocks / 4 : 32 + (tagBlocks - 128) / 16;
}

int firstBlock(int sector)
{
    return sector < 32 ? sector * 4 : 128 + (sector - 32) * 16;
}

int blocksInSector(int sector)
{
    return sector < 32 ? 4 : 16;
}

int trailerBlock(int sector)
{
    return firstBlock(sector) + blocksInSector(sector) - 1;
}

int sectorOf(int block)
{
    return block < 128 ? block / 4 : 32 + (block - 128) / 16;
}

bool isTrailer(int block)
{
    return block == trailerBlock(sectorOf(block));
}

bool block0TypeValid(const Bytes &b)
{
    if (b.size() < 8)
        return false;
    // Types as in the firmware, NXP AN10833
    const int type = std::uint8_t(b[5]) & 0x7F;
    return (type == 0x08 || type == 0x09 || type == 0x18) && (std::uint8_t(b[6]) & 0xC0) == 0;
}

bool block0Valid(const Bytes &b)
{
    return b.size() == 16 && b[4] == char(b[0] ^ b[1] ^ b[2] ^ b[3]) && block0TypeValid(b);
}

std::uint8_t madCrc(const Bytes &bytes)
{
    // AN10787 2.2: x^8+x^4+x^3+x^2+1, preset E3h read bit-mirrored (C7h)
    std::uint8_t crc = 0xC7;
    for (char ch : bytes) {
        crc ^= std::uint8_t(ch);
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc & 0x80) ? std::uint8_t((crc << 1) ^ 0x1D) : std::uint8_t(crc << 1);
    }
    return crc;
}

Bytes trailer(const Bytes &keyA, const Bytes &access, std::uint8_t gpb, const Bytes &keyB)
{
    return keyA + access + Bytes(1, char(gpb)) + keyB;
}

Layout ndefLayout(int tagBlocks)
{
    Layout layout;
    layout.tagBlocks = tagBlocks;
    if (tagBlocks != 64 && tagBlocks != 256)
        return layout;
    for (int s = 1; s < sectorCount(tagBlocks); ++s) {
        if (s == 16)
            continue; // MAD2 on 4K
        layout.sectors.push_back(s);
        layout.capacity += (blocksInSector(s) - 1) * 16;
    }
    return layout;
}

Mad parseMad(const Bytes &sector0, const Bytes &sector16)
{
    Mad mad;
    if (sector0.size() != 32) {
        mad.error = OSC_TR("mfc", "MAD: unexpected length.");
        return mad;
    }
    if (madCrc(sector0.substr(1)) != std::uint8_t(sector0[0])) {
        mad.error = OSC_TR("mfc", "MAD: checksum wrong.");
        return mad;
    }
    std::vector<Bytes> aids;
    for (size_t i = 2; i < 32; i += 2)
        aids.push_back(sector0.substr(i, 2)); // sectors 1-15
    if (!sector16.empty()) {
        if (sector16.size() != 48 || madCrc(sector16.substr(1)) != std::uint8_t(sector16[0])) {
            mad.error = OSC_TR("mfc", "MAD2 (sector 16): checksum wrong.");
            return mad;
        }
        aids.push_back(Bytes(2, '\0')); // sector 16 itself
        for (size_t i = 2; i < 48; i += 2)
            aids.push_back(sector16.substr(i, 2)); // sectors 17-39
    }
    bool started = false, ended = false;
    for (size_t i = 0; i < aids.size(); ++i) {
        const int sector = int(i) + 1;
        const Bytes &aid = aids[i];
        if (aid == NdefAid) {
            if (!ended) {
                started = true;
                mad.ndefSectors.push_back(sector);
            }
        } else if (aid[1] != '\0') {
            mad.otherApplications = true; // function cluster 00 = administration
        }
        if (started && aid != NdefAid && sector != 16)
            ended = true;
    }
    mad.ok = !mad.ndefSectors.empty();
    if (!mad.ok)
        mad.error = OSC_TR("mfc", "MAD: no NDEF sector.");
    return mad;
}

Text madBlocker(const Mad &mad, int tagBlocks)
{
    if (!mad.ok)
        return mad.error;
    if (mad.otherApplications)
        return OSC_TR("MfcNdefJob", "Another application uses this tag; OmniSpool does not overwrite it.");
    if (mad.ndefSectors != ndefLayout(tagBlocks).sectors)
        return OSC_TR("MfcNdefJob", "The tag is formatted differently; OmniSpool cannot write it.");
    return {};
}

Bytes tlv(const Bytes &message, int capacity, Text *error)
{
    Bytes out = ndef::tlv(message);
    if (long(out.size()) > capacity) {
        if (error) {
            //: %1 = needed bytes, %2 = available bytes
            *error = OSC_TR("mfc", "The data does not fit on the MIFARE Classic "
                                   "tag: %1 bytes needed, %2 available.")
                         .arg(out.size())
                         .arg(capacity)
                         .as(Text::Meaning::Stays);
        }
        return {};
    }
    if (long(out.size()) < capacity)
        out += char(ndef::TlvTerminator);
    return out;
}

Bytes dataArea(const Bytes &blocks, int firstBlockNumber)
{
    Bytes out;
    for (size_t i = 0; i + 16 <= blocks.size(); i += 16) {
        if (!isTrailer(firstBlockNumber + int(i / 16)))
            out += blocks.substr(i, 16);
    }
    return out;
}

TagProtection tagProtection(Protection protection)
{
    return protection == Protection::Lock       ? TagProtection::Lock
           : protection == Protection::Password ? TagProtection::Password
                                                : TagProtection::None;
}

bool protectionOf(const Bytes &access, Protection *protection)
{
    for (Protection p : {Protection::None, Protection::Password, Protection::Lock}) {
        if (access == ndefAccess(p)) {
            *protection = p;
            return true;
        }
    }
    return false;
}

TrailerRights trailerRights(std::uint8_t trailerCondition, bool withKeyB)
{
    const bool a = !withKeyB;
    const bool b = withKeyB;
    switch (trailerCondition) {
    case 0:
        return {a, false, a};
    case 1:
        return {a, a, a};
    case 3:
        return {b, b, b};
    case 4:
        return {b, false, b};
    case 5:
        return {false, b, false};
    default:
        return {}; // 2, 6, 7: never
    }
}

bool keyBReadable(std::uint8_t trailerCondition)
{
    return trailerCondition == 0 || trailerCondition == 1 || trailerCondition == 2;
}

#if OSC_FEATURE_TAG_REPORT
Text dataAccessText(std::uint8_t condition)
{
    switch (condition) {
    case 0:
        return OSC_TR("mfc", "read A|B, write A|B (transport)");
    case 1:
        return OSC_TR("mfc", "read A|B, write never, decrement A|B (value block)");
    case 2:
        return OSC_TR("mfc", "read A|B, write never");
    case 3:
        return OSC_TR("mfc", "read B, write B");
    case 4:
        return OSC_TR("mfc", "read A|B, write B");
    case 5:
        return OSC_TR("mfc", "read B, write never");
    case 6:
        return OSC_TR("mfc", "read A|B, write B, increment B, decrement A|B (value block)");
    case 7:
        return OSC_TR("mfc", "read never, write never");
    }
    return {};
}

Text trailerAccessText(std::uint8_t condition)
{
    switch (condition) {
    case 0:
        return OSC_TR("mfc", "key A write A; access bits read A, write never; key B read A, write A");
    case 1:
        return OSC_TR("mfc", "key A write A; access bits read A, write A; key B read A, write A (transport)");
    case 2:
        return OSC_TR("mfc", "keys never writable; access bits read A, write never; key B read A");
    case 3:
        return OSC_TR("mfc", "key A write B; access bits read A|B, write B; key B write B");
    case 4:
        return OSC_TR("mfc", "key A write B; access bits read A|B, write never; key B write B");
    case 5:
        return OSC_TR("mfc", "keys never writable; access bits read A|B, write B");
    case 6:
    case 7:
        return OSC_TR("mfc", "keys and access bits never writable (locked for good)");
    }
    return {};
}
#endif // OSC_FEATURE_TAG_REPORT

bool dataWritable(std::uint8_t condition, bool withKeyB)
{
    return condition == 0 || (withKeyB && (condition == 3 || condition == 4 || condition == 6));
}

bool writableWithKeyB(const Bytes &access)
{
    Conditions c;
    if (!decodeAccess(access, &c) || c[3] != 3)
        return false;
    for (int i = 0; i < 3; ++i) {
        if (!dataWritable(c[i], true))
            return false;
    }
    return true;
}

bool writableWithKeyA(const Bytes &access)
{
    Conditions c;
    return decodeAccess(access, &c) && c == Conditions{0, 0, 0, 1};
}

bool isFinal(const Write &write)
{
    for (size_t i = 0; i + 16 <= write.data.size(); i += 16) {
        Conditions c;
        if (isTrailer(write.block + int(i / 16)) && decodeAccess(write.data.substr(i + 6, 3), &c)
            && !trailerRights(c[3], false).any() && !trailerRights(c[3], true).any())
            return true;
    }
    return false;
}

bool startAt(Write *write, int block)
{
    if (block < write->block || size_t(block - write->block) * 16 > write->data.size())
        return false;
    write->data.erase(0, size_t(block - write->block) * 16);
    write->block = block;
    return true;
}

std::vector<Write> planNdef(int tagBlocks, const Bytes &message, Protection protection,
                            const Bytes &keyB, Text *error)
{
    const Layout layout = ndefLayout(tagBlocks);
    if (!layout.isValid()) {
        if (error)
            *error = OSC_TR("mfc", "NDEF needs a MIFARE Classic 1K or 4K tag.");
        return {};
    }
    if (protection == Protection::Password && keyB.size() != 6) {
        if (error)
            *error = OSC_TR("mfc", "Key B must have 6 bytes.");
        return {};
    }
    Bytes area = tlv(message, layout.capacity, error);
    if (area.empty())
        return {};
    area.append(size_t(layout.capacity) - area.size(), '\0');

    const Bytes b = keyBFor(protection, keyB);
    const std::uint8_t gpb = protection == Protection::Lock ? GpbNdefReadOnly : GpbNdefReadWrite;
    std::vector<Write> writes;
    size_t pos = 0;
    for (int s : layout.sectors) {
        const size_t dataBytes = size_t(blocksInSector(s) - 1) * 16;
        const Bytes sectorBytes =
            area.substr(pos, dataBytes) + trailer(ndefKeyA(), ndefAccess(protection), gpb, b);
        pos += dataBytes;
        // Join contiguous sectors, at most MaxBlocks
        if (!writes.empty()
            && writes.back().block + int(writes.back().data.size() / 16) == firstBlock(s)
            && int(writes.back().data.size() / 16) + blocksInSector(s) <= MaxBlocks) {
            writes.back().data += sectorBytes;
        } else {
            writes.push_back({firstBlock(s), sectorBytes});
        }
    }
    const Bytes madTrailerAccess = madAccess(protection);
    if (tagBlocks == 256) {
        Bytes mad2 = madDirectory(23);
        if (mad2.size() < 48)
            mad2.append(48 - mad2.size(), '\0');
        writes.push_back({64, mad2 + trailer(madKeyA(), madTrailerAccess, GpbSector16, b)});
    }
    const Bytes mad1 = madDirectory(15);
    writes.push_back(
        {1, mad1 + trailer(madKeyA(), madTrailerAccess, tagBlocks == 256 ? GpbMad2 : GpbMad1, b)});
    return writes;
}

std::vector<Write> planTrailers(int tagBlocks, Protection protection, const Bytes &keyB)
{
    const Layout layout = ndefLayout(tagBlocks);
    std::vector<Write> writes;
    if (!layout.isValid() || (protection == Protection::Password && keyB.size() != 6))
        return writes;
    const Bytes b = keyBFor(protection, keyB);
    const std::uint8_t gpb = protection == Protection::Lock ? GpbNdefReadOnly : GpbNdefReadWrite;
    for (int s : layout.sectors)
        writes.push_back({trailerBlock(s), trailer(ndefKeyA(), ndefAccess(protection), gpb, b)});
    if (tagBlocks == 256)
        writes.push_back({trailerBlock(16), trailer(madKeyA(), madAccess(protection), GpbSector16, b)});
    writes.push_back({trailerBlock(0), trailer(madKeyA(), madAccess(protection),
                                               tagBlocks == 256 ? GpbMad2 : GpbMad1, b)});
    return writes;
}

} // namespace osc::mfc

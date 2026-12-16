#include "mfc.h"

#include <QCoreApplication>

namespace mfc {

namespace {

constexpr quint8 TlvNdef = 0x03;
constexpr quint8 TlvTerminator = 0xFE;
constexpr quint8 GpbNdefReadWrite = 0x40; // version 1.0, AN1304 6.1
constexpr quint8 GpbNdefReadOnly = 0x43;
constexpr quint8 GpbMad1 = 0xC1; // AN10787 2.4: DA, MA, version 1
constexpr quint8 GpbMad2 = 0xC2;
constexpr quint8 GpbSector16 = 0x00; // RFU, AN10787 2.4
const QByteArray NdefAid = QByteArray::fromHex("03E1"); // memory order, AN10787 3.7

QByteArray ndefAccess(Protection protection)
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

QByteArray madAccess(Protection protection)
{
    return protection == Protection::Lock ? accessBytes({2, 2, 2, 6}) : accessBytes({4, 4, 4, 3});
}

QByteArray keyBFor(Protection protection, const QByteArray &keyB)
{
    return protection == Protection::Password ? keyB : transportKey();
}

QByteArray madDirectory(int aids)
{
    QByteArray dir(1, char(0x01)); // info byte, as Android, ESPHome, Adafruit
    for (int i = 0; i < aids; ++i)
        dir.append(NdefAid);
    return QByteArray(1, char(madCrc(dir))) + dir;
}

} // namespace

QByteArray transportKey()
{
    return QByteArray(6, char(0xFF));
}

QByteArray madKeyA()
{
    return QByteArray::fromHex("A0A1A2A3A4A5");
}

QByteArray ndefKeyA()
{
    return QByteArray::fromHex("D3F7D3F7D3F7");
}

QByteArray accessBytes(const Conditions &c)
{
    quint8 c1 = 0, c2 = 0, c3 = 0;
    for (int i = 0; i < 4; ++i) {
        c1 |= quint8(((c[i] >> 2) & 1) << i);
        c2 |= quint8(((c[i] >> 1) & 1) << i);
        c3 |= quint8((c[i] & 1) << i);
    }
    // MF1S50YYX_V1 Rev. 3.2, Figure 10
    QByteArray out(3, '\0');
    out[0] = char(((~c2 & 0x0F) << 4) | (~c1 & 0x0F));
    out[1] = char((c1 << 4) | (~c3 & 0x0F));
    out[2] = char((c3 << 4) | c2);
    return out;
}

bool accessBytesValid(const QByteArray &bytes)
{
    if (bytes.size() != 3)
        return false;
    const quint8 b6 = quint8(bytes.at(0)), b7 = quint8(bytes.at(1)), b8 = quint8(bytes.at(2));
    return (b6 & 0x0F) == ((~b7 >> 4) & 0x0F) && (b6 >> 4) == (~b8 & 0x0F)
        && (b7 & 0x0F) == ((~b8 >> 4) & 0x0F);
}

bool decodeAccess(const QByteArray &bytes, Conditions *conditions)
{
    if (!accessBytesValid(bytes))
        return false;
    const quint8 c1 = quint8(bytes.at(1)) >> 4;
    const quint8 c2 = quint8(bytes.at(2)) & 0x0F;
    const quint8 c3 = quint8(bytes.at(2)) >> 4;
    for (int i = 0; i < 4; ++i)
        (*conditions)[i] = quint8((((c1 >> i) & 1) << 2) | (((c2 >> i) & 1) << 1) | ((c3 >> i) & 1));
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

bool block0Valid(const QByteArray &b)
{
    if (b.size() != 16)
        return false;
    const char bcc = char(b.at(0) ^ b.at(1) ^ b.at(2) ^ b.at(3));
    return b.at(4) == bcc && (quint8(b.at(5)) & 0x08) != 0 && (quint8(b.at(6)) & 0xC0) == 0;
}

quint8 madCrc(const QByteArray &bytes)
{
    // AN10787 2.2: x^8+x^4+x^3+x^2+1, preset E3h read bit-mirrored (C7h)
    quint8 crc = 0xC7;
    for (char ch : bytes) {
        crc ^= quint8(ch);
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc & 0x80) ? quint8((crc << 1) ^ 0x1D) : quint8(crc << 1);
    }
    return crc;
}

QByteArray trailer(const QByteArray &keyA, const QByteArray &access, quint8 gpb,
                   const QByteArray &keyB)
{
    return keyA + access + QByteArray(1, char(gpb)) + keyB;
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
        layout.sectors.append(s);
        layout.capacity += (blocksInSector(s) - 1) * 16;
    }
    return layout;
}

Mad parseMad(const QByteArray &sector0, const QByteArray &sector16)
{
    Mad mad;
    if (sector0.size() != 32) {
        mad.error = QCoreApplication::translate("mfc", "MAD: unexpected length.");
        return mad;
    }
    if (madCrc(sector0.mid(1)) != quint8(sector0.at(0))) {
        mad.error = QCoreApplication::translate("mfc", "MAD: checksum wrong.");
        return mad;
    }
    QList<QByteArray> aids;
    for (int i = 2; i < 32; i += 2)
        aids.append(sector0.mid(i, 2)); // sectors 1-15
    if (!sector16.isEmpty()) {
        if (sector16.size() != 48 || madCrc(sector16.mid(1)) != quint8(sector16.at(0))) {
            mad.error = QCoreApplication::translate("mfc", "MAD2 (sector 16): checksum wrong.");
            return mad;
        }
        aids.append(QByteArray(2, '\0')); // sector 16 itself
        for (int i = 2; i < 48; i += 2)
            aids.append(sector16.mid(i, 2)); // sectors 17-39
    }
    bool started = false, ended = false;
    for (int i = 0; i < aids.size(); ++i) {
        const int sector = i + 1;
        const QByteArray &aid = aids.at(i);
        if (aid == NdefAid) {
            if (!ended) {
                started = true;
                mad.ndefSectors.append(sector);
            }
        } else if (aid.at(1) != '\0') {
            mad.otherApplications = true; // function cluster 00 = administration
        }
        if (started && aid != NdefAid && sector != 16)
            ended = true;
    }
    mad.ok = !mad.ndefSectors.isEmpty();
    if (!mad.ok)
        mad.error = QCoreApplication::translate("mfc", "MAD: no NDEF sector.");
    return mad;
}

QByteArray tlv(const QByteArray &message, int capacity, QString *error)
{
    QByteArray out(1, char(TlvNdef));
    if (message.size() < 0xFF) {
        out.append(char(message.size()));
    } else {
        out.append(char(0xFF));
        out.append(char((message.size() >> 8) & 0xFF));
        out.append(char(message.size() & 0xFF));
    }
    out.append(message);
    if (out.size() > capacity) {
        if (error) {
            //: %1 = needed bytes, %2 = available bytes
            *error = QCoreApplication::translate("mfc", "The data does not fit on the MIFARE Classic "
                                                        "tag: %1 bytes needed, %2 available.")
                         .arg(out.size())
                         .arg(capacity);
        }
        return {};
    }
    if (out.size() < capacity)
        out.append(char(TlvTerminator));
    return out;
}

QByteArray dataArea(const QByteArray &blocks, int firstBlockNumber)
{
    QByteArray out;
    for (qsizetype i = 0; i + 16 <= blocks.size(); i += 16) {
        if (!isTrailer(firstBlockNumber + int(i / 16)))
            out.append(blocks.mid(i, 16));
    }
    return out;
}

bool protectionOf(const QByteArray &access, Protection *protection)
{
    for (Protection p : {Protection::None, Protection::Password, Protection::Lock}) {
        if (access == ndefAccess(p)) {
            *protection = p;
            return true;
        }
    }
    return false;
}

TrailerRights trailerRights(quint8 trailerCondition, bool withKeyB)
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

bool keyBReadable(quint8 trailerCondition)
{
    return trailerCondition == 0 || trailerCondition == 1 || trailerCondition == 2;
}

QString dataAccessText(quint8 condition)
{
    switch (condition) {
    case 0:
        return QCoreApplication::translate("mfc", "read A|B, write A|B (transport)");
    case 1:
        return QCoreApplication::translate("mfc", "read A|B, write never, decrement A|B (value block)");
    case 2:
        return QCoreApplication::translate("mfc", "read A|B, write never");
    case 3:
        return QCoreApplication::translate("mfc", "read B, write B");
    case 4:
        return QCoreApplication::translate("mfc", "read A|B, write B");
    case 5:
        return QCoreApplication::translate("mfc", "read B, write never");
    case 6:
        return QCoreApplication::translate("mfc", "read A|B, write B, increment B, decrement A|B (value block)");
    case 7:
        return QCoreApplication::translate("mfc", "read never, write never");
    }
    return {};
}

QString trailerAccessText(quint8 condition)
{
    switch (condition) {
    case 0:
        return QCoreApplication::translate("mfc", "key A write A; access bits read A, write never; key B read A, write A");
    case 1:
        return QCoreApplication::translate("mfc", "key A write A; access bits read A, write A; key B read A, write A (transport)");
    case 2:
        return QCoreApplication::translate("mfc", "keys never writable; access bits read A, write never; key B read A");
    case 3:
        return QCoreApplication::translate("mfc", "key A write B; access bits read A|B, write B; key B write B");
    case 4:
        return QCoreApplication::translate("mfc", "key A write B; access bits read A|B, write never; key B write B");
    case 5:
        return QCoreApplication::translate("mfc", "keys never writable; access bits read A|B, write B");
    case 6:
    case 7:
        return QCoreApplication::translate("mfc", "keys and access bits never writable (locked for good)");
    }
    return {};
}

bool writableWithKeyB(const QByteArray &access)
{
    Conditions c;
    if (!decodeAccess(access, &c) || c[3] != 3)
        return false;
    for (int i = 0; i < 3; ++i) {
        if (c[i] != 0 && c[i] != 3 && c[i] != 4 && c[i] != 6)
            return false; // data table, MF1S50YYX_V1 Table 8
    }
    return true;
}

bool writableWithKeyA(const QByteArray &access)
{
    Conditions c;
    return decodeAccess(access, &c) && c == Conditions{0, 0, 0, 1};
}

QList<Write> planNdef(int tagBlocks, const QByteArray &message, Protection protection,
                      const QByteArray &keyB, QString *error)
{
    const Layout layout = ndefLayout(tagBlocks);
    if (!layout.isValid()) {
        if (error)
            *error = QCoreApplication::translate("mfc", "NDEF needs a MIFARE Classic 1K or 4K tag.");
        return {};
    }
    if (protection == Protection::Password && keyB.size() != 6) {
        if (error)
            *error = QCoreApplication::translate("mfc", "Key B must have 6 bytes.");
        return {};
    }
    QByteArray area = tlv(message, layout.capacity, error);
    if (area.isEmpty())
        return {};
    area.append(QByteArray(layout.capacity - area.size(), '\0'));

    const QByteArray b = keyBFor(protection, keyB);
    const quint8 gpb = protection == Protection::Lock ? GpbNdefReadOnly : GpbNdefReadWrite;
    QList<Write> writes;
    qsizetype pos = 0;
    for (int s : layout.sectors) {
        const int dataBytes = (blocksInSector(s) - 1) * 16;
        const QByteArray sectorBytes = area.mid(pos, dataBytes)
                                     + trailer(ndefKeyA(), ndefAccess(protection), gpb, b);
        pos += dataBytes;
        // Join contiguous sectors, at most 64 blocks
        if (!writes.isEmpty() && writes.last().block + writes.last().data.size() / 16 == firstBlock(s)
            && writes.last().data.size() / 16 + blocksInSector(s) <= 64) {
            writes.last().data.append(sectorBytes);
        } else {
            writes.append({firstBlock(s), sectorBytes});
        }
    }
    const QByteArray madTrailerAccess = madAccess(protection);
    if (tagBlocks == 256) {
        const QByteArray mad2 = madDirectory(23).leftJustified(48, '\0');
        writes.append({64, mad2 + trailer(madKeyA(), madTrailerAccess, GpbSector16, b)});
    }
    const QByteArray mad1 = madDirectory(15);
    writes.append({1, mad1 + trailer(madKeyA(), madTrailerAccess,
                                     tagBlocks == 256 ? GpbMad2 : GpbMad1, b)});
    return writes;
}

QList<Write> planTrailers(int tagBlocks, Protection protection, const QByteArray &keyB)
{
    const Layout layout = ndefLayout(tagBlocks);
    QList<Write> writes;
    if (!layout.isValid() || (protection == Protection::Password && keyB.size() != 6))
        return writes;
    const QByteArray b = keyBFor(protection, keyB);
    const quint8 gpb = protection == Protection::Lock ? GpbNdefReadOnly : GpbNdefReadWrite;
    for (int s : layout.sectors)
        writes.append({trailerBlock(s), trailer(ndefKeyA(), ndefAccess(protection), gpb, b)});
    if (tagBlocks == 256)
        writes.append({trailerBlock(16), trailer(madKeyA(), madAccess(protection), GpbSector16, b)});
    writes.append({trailerBlock(0), trailer(madKeyA(), madAccess(protection),
                                            tagBlocks == 256 ? GpbMad2 : GpbMad1, b)});
    return writes;
}

} // namespace mfc

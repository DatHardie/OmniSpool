#include "type5.h"

#include "ndef.h"
#include "protocol.h"

#include <QCoreApplication>

using namespace Qt::StringLiterals;

namespace type5 {

namespace {

QString tr(const char *text)
{
    return QCoreApplication::translate("type5", text);
}

QByteArray uidBytes(const QString &uid)
{
    const QByteArray bytes = QByteArray::fromHex(uid.toLatin1());
    return bytes.size() == 8 ? bytes : QByteArray();
}

// ICODE type: SL2S2602 Tables 7, 8
enum class Icode { None, Sli, Slix, Slix2 };

Icode icode(const QString &uid)
{
    const QByteArray b = uidBytes(uid);
    if (!b.startsWith(QByteArray::fromHex("E00401")))
        return Icode::None;
    // UID bits 37 and 36
    switch ((quint8(b.at(3)) >> 3) & 0x03) {
    case 0:
        return Icode::Sli;
    case 1:
        return Icode::Slix2;
    case 2:
        return Icode::Slix;
    default:
        return Icode::None;
    }
}

} // namespace

// DS13519 Tables 161, 162 and 166 to 169
SystemInfo parseSystemInfo(const QByteArray &data, bool extended)
{
    SystemInfo info;
    if (data.size() < 9)
        return info;
    const quint8 flags = quint8(data.at(0));
    const int sizeBytes = extended ? 3 : 2;
    const int length = 9 + (flags & 0x01 ? 1 : 0) + (flags & 0x02 ? 1 : 0)
                       + (flags & 0x04 ? sizeBytes : 0) + (flags & 0x08 ? 1 : 0);
    if (data.size() < length)
        return info;
    int at = 9 + (flags & 0x01 ? 1 : 0); // DSFID: known from the inventory
    if (flags & 0x02)
        info.afi = data.mid(at++, 1);
    if (flags & 0x04) {
        info.blocks = quint8(data.at(at)) + (extended ? quint8(data.at(at + 1)) << 8 : 0) + 1;
        info.blockSize = (quint8(data.at(at + sizeBytes - 1)) & 0x1F) + 1;
        at += sizeBytes;
    }
    if (flags & 0x08)
        info.icRef = data.mid(at, 1);
    info.valid = true;
    return info;
}

QList<int> Memory::lockedBlocks() const
{
    QList<int> out;
    for (int i = 0; i < blocks.size(); ++i) {
        if (blocks.at(i).locked == 1)
            out << i;
    }
    return out;
}

QList<int> Memory::unreadableBlocks() const
{
    QList<int> out;
    for (int i = 0; i < blocks.size(); ++i) {
        if (blocks.at(i).data.isEmpty())
            out << i;
    }
    return out;
}

QByteArray Memory::data(const QString &uid) const
{
    QByteArray out;
    for (int i = 0; i < blocks.size(); ++i) {
        if (blocks.at(i).data.isEmpty() || isCounterBlock(uid, i))
            break;
        out += blocks.at(i).data;
    }
    return out;
}

QJsonObject request(const QString &uid, const QByteArray &data, bool option)
{
    QJsonObject cmd{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_I15_XFER)},
                    {proto::str(SP_KEY_UID), uid},
                    {proto::str(SP_KEY_DATA), QString::fromLatin1(data.toHex().toUpper())}};
    if (option)
        cmd.insert(proto::str(SP_KEY_FLAGS), 0x40);
    return cmd;
}

// The number of blocks is sent minus one
QByteArray readRequest(int first, int count, bool multiple, bool extended)
{
    QByteArray out;
    out += char(multiple ? (extended ? ExtReadMultiple : ReadMultiple)
                         : (extended ? ExtReadSingle : ReadSingle));
    const auto number = [&out, extended](int n) {
        out += char(n & 0xFF);
        if (extended)
            out += char(n >> 8);
    };
    number(first);
    if (multiple)
        number(count - 1);
    return out;
}

// Option flag: lock status before each block
QList<Block> parseBlocks(const QByteArray &data, int count, int blockSize, bool option)
{
    const int unit = blockSize + (option ? 1 : 0);
    if (blockSize < 1 || data.isEmpty() || data.size() % unit != 0 || data.size() > count * unit)
        return {};
    // Could also be all blocks without status
    if (option && count > 1 && data.size() == count * blockSize)
        return {};
    QList<Block> out;
    for (int i = 0; i < data.size(); i += unit) {
        Block b;
        if (option)
            b.locked = quint8(data.at(i)) & 0x01;
        b.data = data.mid(i + (option ? 1 : 0), blockSize);
        out << b;
    }
    return out;
}

// Manufacturer codes: SL2S2602 9.2.1, DS13519 Table 86
QString manufacturer(const QString &uid)
{
    const QByteArray b = uidBytes(uid);
    if (b.isEmpty())
        return {};
    switch (quint8(b.at(1))) {
    case 0x02:
        return u"STMicroelectronics"_s;
    case 0x04:
        return u"NXP"_s;
    default:
        return {};
    }
}

QString chipName(const QString &uid, const QByteArray &icRef)
{
    switch (icode(uid)) {
    case Icode::Sli:
        return u"ICODE SLI"_s;
    case Icode::Slix:
        return u"ICODE SLIX"_s;
    case Icode::Slix2:
        return u"ICODE SLIX2"_s;
    case Icode::None:
        break;
    }
    const QByteArray b = uidBytes(uid);
    // IC reference: DS13519 Table 161
    if (!b.isEmpty() && quint8(b.at(1)) == 0x02 && icRef.size() == 1) {
        if (quint8(icRef.at(0)) == 0x50)
            return u"ST25DV04KC"_s;
        if (quint8(icRef.at(0)) == 0x51)
            return u"ST25DV16KC/ST25DV64KC"_s;
    }
    const QString name = manufacturer(uid);
    if (!name.isEmpty())
        //: %1 = manufacturer
        return tr("NFC-V tag (%1)").arg(name);
    //: %1 = manufacturer code of the UID, hex
    return tr("NFC-V tag (manufacturer %1)")
        .arg(b.isEmpty() ? u"?"_s : QString::fromLatin1(b.mid(1, 1).toHex().toUpper()));
}

bool isSlix2(const QString &uid)
{
    return icode(uid) == Icode::Slix2;
}

bool isCounterBlock(const QString &uid, int block)
{
    return block == 79 && icode(uid) == Icode::Slix2;
}

bool NxpInfo::writeProtected(int block) const
{
    return valid && (block < pointer ? writeProtectedL() : writeProtectedH());
}

// SL2S2602 Table 71: pointer, conditions, locks, features
NxpInfo parseNxpInfo(const QByteArray &data)
{
    NxpInfo info;
    if (data.size() < 7)
        return info;
    info.valid = true;
    info.pointer = quint8(data.at(0));
    info.conditions = quint8(data.at(1));
    info.locks = quint8(data.at(2));
    for (int i = 0; i < 4; ++i)
        info.features |= quint32(quint8(data.at(3 + i))) << (8 * i);
    return info;
}

QByteArray nxpRequest(quint8 code, const QByteArray &parameters)
{
    return QByteArray(1, char(code)) + char(NxpManufacturer) + parameters;
}

// 4-byte container: OpenPrintTag utils/nfc_initialize.py @9794821
QByteArray ndefMessage(const QByteArray &data, bool *found)
{
    *found = false;
    if (data.size() < 4 || quint8(data.at(0)) != 0xE1 || data.at(2) == 0)
        return {};
    return ndef::findTlvMessage(data.mid(4, quint8(data.at(2)) * 8 - 4), found);
}

} // namespace type5

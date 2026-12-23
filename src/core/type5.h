#ifndef TYPE5_H
#define TYPE5_H

#include <OscType5.h>

#include <QByteArray>
#include <QJsonObject>
#include <QList>
#include <QString>

// NFC-V tags (ISO/IEC 15693, NFC Forum Type 5)
// ST DS13519 Rev. 9, NXP SL2S2602 Rev. 4.1
namespace type5 {

// Answer to GET SYSTEM INFORMATION
struct SystemInfo
{
    bool valid = false;
    QByteArray afi;    // empty: not reported, as below
    QByteArray icRef;
    int blocks = 0;    // 0: not reported
    int blockSize = 0;
};

// GET NXP SYSTEM INFORMATION: SL2S2602 9.5.3.18
using NxpInfo = osc::type5::NxpInfo;

struct Block
{
    QByteArray data; // empty: not readable
    int locked = -1; // -1 unknown
};

struct Memory
{
    int blockSize = 0;
    QList<Block> blocks;
    bool multiple = false; // READ MULTIPLE BLOCKS worked
    NxpInfo nxp;           // ICODE SLIX2 only

    bool isRead() const { return blockSize > 0 && !blocks.isEmpty(); }
    QList<int> lockedBlocks() const;
    QList<int> unreadableBlocks() const;
    // User data up to the first gap
    QByteArray data(const QString &uid) const;
};
osc::type5::Memory toCore(const Memory &memory);
Memory fromCore(const osc::type5::Memory &memory);

// Request with "uid"; option: lock status too
QJsonObject request(const QString &uid, const QByteArray &data, bool option = false);

QString manufacturer(const QString &uid);
// Holds a counter, not data (SL2S2602 9.5.3.21)
bool isCounterBlock(const QString &uid, int block);
// NDEF message behind a capability container
QByteArray ndefMessage(const QByteArray &data, bool *found);

} // namespace type5

#endif // TYPE5_H

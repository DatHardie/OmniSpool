#ifndef TYPE5_H
#define TYPE5_H

#include <QByteArray>
#include <QJsonObject>
#include <QList>
#include <QString>

// NFC-V tags (ISO/IEC 15693, NFC Forum Type 5)
// ST DS13519 Rev. 9, NXP SL2S2602 Rev. 4.1
namespace type5 {

// Request codes the app sends, DS13519 Table 104
enum Code : quint8 {
    ReadSingle = 0x20,
    WriteSingle = 0x21,
    ReadMultiple = 0x23,
    SystemInformation = 0x2B,
    ExtReadSingle = 0x30,
    ExtReadMultiple = 0x33,
    ExtSystemInformation = 0x3B,
};

// Answer to GET SYSTEM INFORMATION
struct SystemInfo
{
    bool valid = false;
    QByteArray afi;    // empty: not reported, as below
    QByteArray icRef;
    int blocks = 0;    // 0: not reported
    int blockSize = 0;
};
SystemInfo parseSystemInfo(const QByteArray &data, bool extended);

struct Block
{
    QByteArray data; // empty: not readable
    int locked = -1; // -1 unknown
};

struct Memory
{
    int blockSize = 0;
    QList<Block> blocks;

    bool isRead() const { return blockSize > 0 && !blocks.isEmpty(); }
    QList<int> lockedBlocks() const;
    QList<int> unreadableBlocks() const;
    // User data up to the first gap
    QByteArray data(const QString &uid) const;
};

// Request with "uid"; option: lock status too
QJsonObject request(const QString &uid, const QByteArray &data, bool option = false);
QByteArray readRequest(int first, int count, bool multiple, bool extended);
// Blocks of a read answer; empty: unexpected length
QList<Block> parseBlocks(const QByteArray &data, int count, int blockSize, bool option);

QString manufacturer(const QString &uid);
QString chipName(const QString &uid, const QByteArray &icRef);
// Holds a counter, not data (SL2S2602 9.5.3.21)
bool isCounterBlock(const QString &uid, int block);
// NDEF message behind a capability container
QByteArray ndefMessage(const QByteArray &data, bool *found);

} // namespace type5

#endif // TYPE5_H

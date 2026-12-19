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
    LockBlock = 0x22,
    WriteAfi = 0x27,
    LockAfi = 0x28,
    WriteDsfid = 0x29,
    LockDsfid = 0x2A,
    BlockSecurityStatus = 0x2C,
};

// NXP custom commands, SL2S2602 9.5.3
enum NxpCode : quint8 {
    NxpManufacturer = 0x04,
    ResetEas = 0xA3,
    LockEas = 0xA4,
    NxpSystemInformation = 0xAB,
    GetRandomNumber = 0xB2,
    SetPassword = 0xB3,
    WritePassword = 0xB4,
    ProtectPage = 0xB6,
    ReadSignature = 0xBD,
};
// Password identifiers, Table 13
enum PasswordId : quint8 { ReadPassword = 0x01, WritePasswordId = 0x02, PrivacyPassword = 0x04,
                           DestroyPassword = 0x08 };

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

// GET NXP SYSTEM INFORMATION: SL2S2602 9.5.3.18
struct NxpInfo
{
    bool valid = false;
    int pointer = 0;       // first block of page H
    quint8 conditions = 0; // Table 72
    quint8 locks = 0;      // Table 73
    quint32 features = 0;  // Table 74, LSB first (not tested)

    bool writeProtectedL() const { return conditions & 0x02; }
    bool writeProtectedH() const { return conditions & 0x20; }
    bool isProtected() const { return conditions & 0x33; }
    bool protectionLocked() const { return locks & 0x08; }
    // Write protected by password, from the conditions
    bool writeProtected(int block) const;
};
NxpInfo parseNxpInfo(const QByteArray &data);
// Request with the NXP manufacturer code
QByteArray nxpRequest(quint8 code, const QByteArray &parameters = {});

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

// Request with "uid"; option: lock status too
QJsonObject request(const QString &uid, const QByteArray &data, bool option = false);
QByteArray readRequest(int first, int count, bool multiple, bool extended);
// Blocks of a read answer; empty: unexpected length
QList<Block> parseBlocks(const QByteArray &data, int count, int blockSize, bool option);

QString manufacturer(const QString &uid);
QString chipName(const QString &uid, const QByteArray &icRef);
bool isSlix2(const QString &uid);
// Holds a counter, not data (SL2S2602 9.5.3.21)
bool isCounterBlock(const QString &uid, int block);
// NDEF message behind a capability container
QByteArray ndefMessage(const QByteArray &data, bool *found);

} // namespace type5

#endif // TYPE5_H

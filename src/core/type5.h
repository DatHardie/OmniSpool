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

// Request codes, NXP commands, password IDs: OscType5.h
using osc::type5::Code;
using osc::type5::ReadSingle;
using osc::type5::WriteSingle;
using osc::type5::ReadMultiple;
using osc::type5::SystemInformation;
using osc::type5::ExtReadSingle;
using osc::type5::ExtReadMultiple;
using osc::type5::ExtSystemInformation;
using osc::type5::LockBlock;
using osc::type5::WriteAfi;
using osc::type5::LockAfi;
using osc::type5::WriteDsfid;
using osc::type5::LockDsfid;
using osc::type5::BlockSecurityStatus;
using osc::type5::NxpCode;
using osc::type5::NxpManufacturer;
using osc::type5::ResetEas;
using osc::type5::LockEas;
using osc::type5::NxpSystemInformation;
using osc::type5::GetRandomNumber;
using osc::type5::SetPassword;
using osc::type5::WritePassword;
using osc::type5::ProtectPage;
using osc::type5::ReadSignature;
using osc::type5::PasswordId;
using osc::type5::ReadPassword;
using osc::type5::WritePasswordId;
using osc::type5::PrivacyPassword;
using osc::type5::DestroyPassword;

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
using NxpInfo = osc::type5::NxpInfo;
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
osc::type5::Memory toCore(const Memory &memory);
Memory fromCore(const osc::type5::Memory &memory);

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

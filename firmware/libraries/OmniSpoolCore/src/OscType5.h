#ifndef OSC_TYPE5_H
#define OSC_TYPE5_H

#include "OscBytes.h"
#include "OscJson.h"
#include "OscText.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

// NFC-V tags (ISO/IEC 15693, NFC Forum Type 5)
// ST DS13519 Rev. 9, NXP SL2S2602 Rev. 4.2
namespace osc::type5 {

// Per read: with lock status, one reply
inline constexpr int MaxReadBytes = 160;

// Request codes the app sends, DS13519 Table 104
enum Code : std::uint8_t {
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
};

// NXP custom commands, SL2S2602 9.5.3
enum NxpCode : std::uint8_t {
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
enum PasswordId : std::uint8_t { ReadPassword = 0x01, WritePasswordId = 0x02, PrivacyPassword = 0x04,
                                 DestroyPassword = 0x08 };

// Wait for a lost tag, then read again
inline constexpr int AgainMs = 1000;
// The spool slipped: wait for it
inline constexpr int SlipMs = 5000;

// "select" type of NFC-V tags (app)
inline constexpr char SelectType[] = "ISO15693";
// and their system information as hex
inline constexpr char KeySystemInfo[] = "sysinfo";

// WRITE SINGLE BLOCK: one byte block number
inline constexpr int MaxWriteBlock = 0xFF;

// Answer to GET SYSTEM INFORMATION
struct SystemInfo
{
    bool valid = false;
    Bytes afi;    // empty: not reported, as below
    Bytes icRef;
    int blocks = 0; // 0: not reported
    int blockSize = 0;
};
SystemInfo parseSystemInfo(const Bytes &data, bool extended);

// GET NXP SYSTEM INFORMATION: SL2S2602 9.5.3.18
struct NxpInfo
{
    bool valid = false;
    int pointer = 0;            // first block of page H
    std::uint8_t conditions = 0; // Table 72
    std::uint8_t locks = 0;      // Table 73

    bool readProtectedL() const { return conditions & 0x01; }
    bool readProtectedH() const { return conditions & 0x10; }
    bool writeProtectedL() const { return conditions & 0x02; }
    bool writeProtectedH() const { return conditions & 0x20; }
    bool isProtected() const { return conditions & 0x33; }
    bool afiLocked() const { return locks & 0x01; }
    bool easLocked() const { return locks & 0x02; }
    bool dsfidLocked() const { return locks & 0x04; }
    bool protectionLocked() const { return locks & 0x08; }
    // Pages L and H, up to block last
    struct Page
    {
        int first, last; // last below first: empty
        bool read, write; // needs a password
    };
    std::array<Page, 2> pages(int last) const;
    // Write protected by password, from the conditions
    bool writeProtected(int block) const;
};
NxpInfo parseNxpInfo(const Bytes &data);
// NXP request; no default (ADL with Qt)
Bytes nxpRequest(std::uint8_t code, const Bytes &parameters);

struct Block
{
    Bytes data;      // empty: not readable
    int locked = -1; // -1 unknown
};

struct Memory
{
    int blockSize = 0;
    std::vector<Block> blocks;
    bool multiple = false; // READ MULTIPLE BLOCKS worked
    NxpInfo nxp;           // ICODE SLIX2 only

    bool isRead() const { return blockSize > 0 && !blocks.empty(); }
    std::vector<int> lockedBlocks() const;
    std::vector<int> unreadableBlocks() const;
    // User data up to the first gap
    Bytes data(const std::string &uid) const;
};

// i15xfer command; option: lock status too
JsonObject request(const std::string &uid, const Bytes &data, bool option);
Bytes readRequest(int first, int count, bool multiple, bool extended);
// Blocks of a read answer; empty: unexpected length
std::vector<Block> parseBlocks(const Bytes &data, int count, int blockSize, bool option);

std::string manufacturer(const std::string &uid);
Text chipName(const std::string &uid, const Bytes &icRef);
bool isSlix2(const std::string &uid);
// Holds a counter, not data (SL2S2602 9.5.3.21)
bool isCounterBlock(const std::string &uid, int block);
// Request with the same result when done twice
bool isRepeatable(const std::string &uid, const Bytes &data);
// Unknown request codes count as writing
bool changesTag(std::uint8_t code);
// NDEF message; start: its offset from block 0
Bytes ndefMessage(const Bytes &data, bool *found, size_t *start = nullptr);

} // namespace osc::type5

#endif // OSC_TYPE5_H

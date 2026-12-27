#ifndef OSC_MFC_H
#define OSC_MFC_H

#include "OscBytes.h"
#include "OscFeatures.h"
#include "OscTagProtection.h"
#include "OscText.h"

#include <array>
#include <cstdint>
#include <vector>

// MIFARE Classic access bits, MAD, NDEF (AN1304, AN10787)
namespace osc::mfc {

// C1C2C3 per block group, C1 is bit 2
using Conditions = std::array<std::uint8_t, 4>;

Bytes transportKey(); // FFFFFFFFFFFF
Bytes madKeyA();      // A0A1A2A3A4A5, AN1304 2.5.1
Bytes ndefKeyA();     // D3F7D3F7D3F7, AN1304 2.5.2
// General purpose byte of a sector
inline constexpr std::uint8_t GpbNdefReadWrite = 0x40; // version 1.0, AN1304 6.1
inline constexpr std::uint8_t GpbNdefReadOnly = 0x43;
inline constexpr std::uint8_t GpbTransport = 0x69;
Bytes transportAccess(); // FF0780
Bytes transportTrailer(const Bytes &keyA, const Bytes &keyB);

Bytes accessBytes(const Conditions &conditions);
bool accessBytesValid(const Bytes &bytes);
bool decodeAccess(const Bytes &bytes, Conditions *conditions);

// Writable trailer parts per key, MF1S50YYX_V1 Table 7
struct TrailerRights
{
    bool keyA = false;
    bool access = false; // with the GPB byte
    bool keyB = false;
    bool any() const { return keyA || access || keyB; }
};
TrailerRights trailerRights(std::uint8_t trailerCondition, bool withKeyB);
// Data blocks, MF1S50YYX_V1 Table 8
bool dataWritable(std::uint8_t condition, bool withKeyB);
// Readable key B cannot authenticate
bool keyBReadable(std::uint8_t trailerCondition);
#if OSC_FEATURE_TAG_REPORT
// Plain text, Tables 7 and 8
Text trailerAccessText(std::uint8_t condition);
Text dataAccessText(std::uint8_t condition);
#endif

int sectorCount(int tagBlocks);
int firstBlock(int sector);
int blocksInSector(int sector);
int trailerBlock(int sector);
int sectorOf(int block);
bool isTrailer(int block);

// SAK and ATQA: Classic with 4-byte UID
bool block0TypeValid(const Bytes &block0);
// The same and the BCC
bool block0Valid(const Bytes &block);

// MAD CRC-8 over info byte, AIDs (AN10787 2.2)
std::uint8_t madCrc(const Bytes &bytes);
Bytes trailer(const Bytes &keyA, const Bytes &access, std::uint8_t gpb, const Bytes &keyB);

enum class Protection {
    None,     // key B FFFFFFFFFFFF, AN1304 read/write
    Password, // secret key B, data writable only with it
    Lock,     // AN1304 read-only, permanent
};
TagProtection tagProtection(Protection protection);

// NDEF sectors and their capacity in bytes
struct Layout
{
    int tagBlocks = 0;
    std::vector<int> sectors;
    int capacity = 0;
    bool isValid() const { return !sectors.empty(); }
};

Layout ndefLayout(int tagBlocks);

struct Mad
{
    bool ok = false;
    std::vector<int> ndefSectors; // contiguous run from the first one
    bool otherApplications = false;
    Text error;
};

// Sector 0 blocks 1-2; sector 16 blocks 0-2
Mad parseMad(const Bytes &sector0, const Bytes &sector16 = {});

// Why this directory stops a write; else empty
Text madBlocker(const Mad &mad, int tagBlocks);

// NDEF TLV, terminator only if room (AN1304 6.4.3)
Bytes tlv(const Bytes &message, int capacity, Text *error);
// Data blocks of the sectors, trailers left out
Bytes dataArea(const Bytes &blocks, int firstBlockNumber);

// Blocks per mfcread or mfcwrite, PROTOCOL.md
inline constexpr int MaxBlocks = 64;

// One mfcwrite: whole blocks, contiguous
struct Write
{
    int block = 0;
    Bytes data;
};
// Holds a trailer that no key can change
bool isFinal(const Write &write);
// Drops the blocks before; false: not in it
bool startAt(Write *write, int block);

// One failed login is no wrong key
class Logins
{
public:
    void restart() { m_refused = 0; }
    // Counts a refusal; true: ask again
    bool refused(size_t keys = 1) { return ++m_refused < 2 * keys; }

private:
    size_t m_refused = 0; // nothing is written then
};

// Protection written by planNdef, else false
bool protectionOf(const Bytes &access, Protection *protection);
// Data and trailer writable with key B
bool writableWithKeyB(const Bytes &access);
// Transport configuration: writable with key A
bool writableWithKeyA(const Bytes &access);

std::vector<Write> planNdef(int tagBlocks, const Bytes &message, Protection protection,
                            const Bytes &keyB, Text *error);
std::vector<Write> planTrailers(int tagBlocks, Protection protection, const Bytes &keyB);

} // namespace osc::mfc

#endif // OSC_MFC_H

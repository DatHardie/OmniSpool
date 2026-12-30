#ifndef OSC_BAMBU_H
#define OSC_BAMBU_H

#include "OscBytes.h"
#include "OscHkdf.h"
#include "OscText.h"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

// Bambu Lab dumps: 64 blocks of 16 bytes
namespace osc::bambu {

#if OSC_FEATURE_PC_EXTRAS
// Blocks 5 and 6; 0: not given
struct Values
{
    int weight = 0;      // g
    double diameter = 0; // mm
    int dryTemp = 0;     // °C
    int dryTime = 0;     // h
    int nozzleMin = 0;   // °C
    int nozzleMax = 0;
};
#endif // OSC_FEATURE_PC_EXTRAS

struct Dump
{
    static constexpr int BlockCount = 64;
    static constexpr int BlockSize = 16;

    std::string uid;
    Bytes data;

    bool isValid() const;
    std::string text(int block) const;
    std::string material() const { return text(2); }
    std::string filamentName() const { return text(4); }
#if OSC_FEATURE_PC_EXTRAS
    std::string variantId() const; // block 1 bytes 0-7, RFID Tag Guide
    Values values() const;
#endif
    std::string productionDate() const { return text(12); }
    std::string colorRgba() const;
    std::string blockHex(int block) const;
    std::string toJson() const; // file of a scan, compact
    // Keys never read back: fill zeros
    // Returns the number of sectors filled
    int addDerivedKeys(const HmacSha256 &hmac);

    // 64 blocks of 32 hex digits, else invalid
    static Dump fromHexBlocks(const std::string &uid, const std::vector<std::string> &blocks);
    static std::vector<Bytes> deriveKeysA(const Bytes &uid, const HmacSha256 &hmac);
    static std::vector<Bytes> deriveKeysB(const Bytes &uid, const HmacSha256 &hmac);
    // Trailers: compare access bits, keys read 00
    static bool sameClone(const Dump &a, const Dump &b);
};

// UID as file name: no path
bool isFileName(const std::string &uid);
// Magic tags take 4-byte UIDs only
bool isCloneUid(const std::string &uid);
// What a stored file is worth, best last
// Broken: half a scan; Kept: unreadable, another tag
enum class Found { None, Broken, Kept, Dump };
Found judge(const std::string &uid, bool readable, const Dump &content, bool ownScan);
// What happens to a dump just read
enum class Keep { Save, Replace, Stored, Differs, Unusable };
Keep keep(Found found, const Dump &stored, const Dump &read);
// Why it is not saved; Save, Replace: empty
Text keepText(Keep keep, const std::string &uid);
// Writing the file failed; folder: of the scans
Text notSavedText(const std::string &folder);

constexpr std::uint32_t MaxDraws = 3; // files that cannot be cloned
// Random dump, another one than before if possible
// Its index; -1: none of MaxDraws was usable
int draw(std::uint32_t count, std::uint32_t random, const std::string &before,
         const std::function<std::string(std::uint32_t)> &uid, const std::function<bool(const std::string &)> &usable);

} // namespace osc::bambu

#endif // OSC_BAMBU_H

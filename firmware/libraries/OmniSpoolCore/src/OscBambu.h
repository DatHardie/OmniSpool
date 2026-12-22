#ifndef OSC_BAMBU_H
#define OSC_BAMBU_H

#include "OscBytes.h"
#include "OscHkdf.h"

#include <string>
#include <vector>

// Bambu Lab dumps: 64 blocks of 16 bytes
namespace osc::bambu {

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
    std::string variantId() const; // block 1 bytes 0-7, RFID Tag Guide
    std::string productionDate() const { return text(12); }
    std::string colorRgba() const;
    std::string toHex() const;
    std::string blockHex(int block) const;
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

} // namespace osc::bambu

#endif // OSC_BAMBU_H

#ifndef OSC_TIGERTAG_H
#define OSC_TIGERTAG_H

#include "OscBytes.h"
#include "OscFeatures.h"

#include <array>
#include <cstdint>
#include <string>

// TigerTag data: TigerTag-RFID-Guide, README, section 2
namespace osc::tiger {

inline constexpr int FirstPage = 4;
inline constexpr int PageBytes = 4;
inline constexpr std::size_t FieldBytes = 80; // pages 04-17
inline constexpr std::size_t TagBytes = 144;  // with the signature, pages 04-27
inline constexpr std::size_t MessageBytes = 28;
inline constexpr std::uint32_t NoProduct = 0xFFFFFFFF; // TigerTag without catalog product
// Own values: no maker, plain color
inline constexpr std::uint16_t GenericBrand = 65535;
inline constexpr char GenericName[] = "Generic"; // in its list
inline constexpr std::uint8_t BasicAspect = 104;

enum class Kind {
    None, // no TigerTag
    Standard,
    Plus, // with a catalog product
    Init, // prepared, no data yet
};

// "Certified" only when valid
enum class Signature { None, Valid, Invalid };

// Table numbers of the TigerTag database
inline constexpr std::uint8_t TypeFilament = 142;
inline constexpr std::uint8_t TypeResin = 173;
inline constexpr std::uint8_t Diameter175 = 56;
inline constexpr std::uint8_t Diameter285 = 221;
inline constexpr std::uint8_t UnitGram = 21;
inline constexpr std::uint8_t UnitKilogram = 35;
// Diameters OmniSpool writes
inline constexpr std::uint8_t Diameters[] = {Diameter175, Diameter285};
inline constexpr std::uint32_t MaxMeasure = 0xFFFFFF;
inline constexpr std::uint16_t TdMin = 10, TdMax = 1000; // tenths

using Rgb = std::array<std::uint8_t, 3>;

// 0: not given, except where noted
struct Data
{
    Kind kind = Kind::None;
    std::uint32_t product = NoProduct;
    std::uint16_t material = 0;
    std::uint8_t aspect1 = 0;
    std::uint8_t aspect2 = 0;
    std::uint8_t type = TypeFilament;
    std::uint8_t diameter = 0; // resin: minutes of mixing
    std::uint16_t brand = 0;
    Rgb color{};
    std::uint8_t alpha = 255;
    std::uint32_t measure = 0; // 24 bits
    std::uint8_t unit = UnitGram;
    std::uint16_t nozzleMin = 0; // resin: working temperature
    std::uint16_t nozzleMax = 0;
    std::uint8_t dryTemp = 0; // resin: curing
    std::uint8_t dryTime = 0; // hours; resin: minutes
    std::uint8_t bedMin = 0;  // resin: washing, °C
    std::uint8_t bedMax = 0;  // resin: washing, minutes
    std::uint32_t timestamp = 0; // seconds since 2000-01-01 UTC
    Rgb color2{};
    std::uint8_t tagIndex = 0; // index << 4 | count
    Rgb color3{};
    std::uint16_t td = 0; // tenths, 10-1000
    std::string message;  // UTF-8
    std::uint32_t available = 0; // 24 bits

    bool operator==(const Data &o) const;
    bool operator!=(const Data &o) const { return !(*this == o); }
};

// area: from page 4; kind None: no TigerTag
Data parse(const Bytes &area);
// Always TagBytes, without a signature
Bytes build(const Data &data);
// uid: 7 bytes
Signature signature(const Bytes &uid, const Bytes &area);
// With another key, for tests
Signature signature(const Bytes &uid, const Bytes &area, const Bytes &key);
#if OSC_FEATURE_PC_EXTRAS
// Only for tests; empty: TigerTag's own key
void setSignatureKey(const Bytes &key);
#endif
#if OSC_FEATURE_TAG_CLONE
// A valid signature stays valid with these data
bool keepsSignature(const Bytes &before, const Bytes &after);
#endif
// At most MessageBytes, whole characters
std::string fitMessage(const std::string &text);
// Grams, 0 if the unit is no weight
std::uint32_t grams(const Data &data);
std::uint32_t gramsLeft(const Data &data);
// Makers leave the rest at 0: not given
bool isUsed(const Data &data);
// Weight and temperatures may differ
bool sameFilament(const Data &a, const Data &b);
// Own tag: TigerTag, no maker, 1.75 mm
Data ownData();
// No rest given: the spool is full
void setFull(Data *data);
// "1.75", "2.85"; empty: another number
const char *diameterMm(std::uint8_t diameter);
// Its table number; 0: none of Diameters
std::uint8_t diameterFor(const std::string &mm);
// No date: only "tag 1 of 1"
void singleIfUndated(Data *data);

} // namespace osc::tiger

#endif // OSC_TIGERTAG_H

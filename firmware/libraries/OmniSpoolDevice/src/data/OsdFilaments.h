#ifndef OSD_FILAMENTS_H
#define OSD_FILAMENTS_H

#include <cstdint>
#include <string>
#include <vector>

// Filament list, built in or from the card
namespace osd::filaments {

struct Values
{
    static constexpr int MaxWeights = 8, MaxDiameters = 3;
    uint16_t minTemp, maxTemp;        // °C, 0: unknown
    uint16_t weights[MaxWeights];     // g, 0: none
    uint16_t diameters[MaxDiameters]; // 1/100 mm, 0: none
    uint16_t minBed, maxBed;          // °C, 0: unknown
    uint16_t density;                 // 1/10000 g/cm³, 0: unknown
    uint16_t spools[MaxWeights];      // empty, 1/10 g, by weight
};

struct Color
{
    const char *name; // UTF-8
    uint32_t code;
    uint16_t values;
    uint8_t digits; // 0, 6 or 8 hex digits
};

struct Material
{
    const char *name;
    uint16_t first, count; // colors
};

struct Maker
{
    const char *name;
    uint16_t first, count; // materials
};

struct Table
{
    const Maker *makers;
    const Material *materials;
    const Color *colors;
    const Values *values;
    uint16_t makerCount, materialCount, colorCount, valueCount;
};

// In flash, from data/filament_db.json
const Table &shipped();
const char *shippedDate(); // of its source

struct Range
{
    uint16_t first = 0, count = 0;
};

// Out of range: empty
Range materials(const Table &t, int maker);
Range colors(const Table &t, int material);
const Values *values(const Table &t, int color);
// Index or -1; exact name first, then folded
int findMaker(const Table &t, const std::string &name);
std::string hex(const Color &color); // empty if unknown

// Lower case without accents, for searching
std::string fold(const std::string &utf8);
// Indices whose name contains the text
std::vector<uint16_t> searchMakers(const Table &t, const std::string &text);
std::vector<uint16_t> searchColors(const Table &t, Range range, const std::string &text);

} // namespace osd::filaments

#endif // OSD_FILAMENTS_H

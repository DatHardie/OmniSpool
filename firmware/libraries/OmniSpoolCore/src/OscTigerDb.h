#ifndef OSC_TIGERDB_H
#define OSC_TIGERDB_H

#include "OscFeatures.h"
#include "OscTigerTag.h"

#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

// TigerTag database: tables, brands and products
namespace osc::tigerdb {

struct Material
{
    std::uint16_t id = 0;
    std::uint8_t type = 0; // tiger::TypeFilament or TypeResin
    std::string name;
    std::string family; // e.g. PLA for PLA+
    // Recommended, 0: none
    int nozzleMin = 0, nozzleMax = 0, dryTemp = 0, dryTime = 0, bedMin = 0, bedMax = 0;
};

struct Aspect
{
    std::uint8_t id = 0;
    int colors = 0;
    std::string name;
};

struct Brand
{
    std::uint16_t id = 0;
    bool filament = false;
    std::string name;
};

// Offered for a filament tag
inline bool offered(const Material &m) { return m.type == tiger::TypeFilament; }
inline bool offered(const Aspect &a) { return a.colors > 0; } // else: none
inline bool offered(const Brand &b) { return b.filament; }

// Products of one brand
struct BrandFile
{
    std::uint16_t brand = 0;
    int products = 0;
    std::string source; // name of the file
};

// Fields of a TigerTag+, names from the package
struct Product
{
    std::uint32_t id = 0;
    std::string series;
    std::string name; // mostly the colour
    std::string sku;
    tiger::Data data; // without brand and timestamp
};

// Small tables, list of brand files
struct Tables
{
    std::string date; // of the source, ISO 8601 UTC
    std::vector<Material> materials;
    std::vector<Aspect> aspects;
    std::vector<Brand> brands;
    std::vector<BrandFile> files;

    bool isValid() const { return !date.empty() && !materials.empty() && !aspects.empty() && !brands.empty(); }
    // nullptr if unknown
    const Material *material(std::uint16_t id) const;
    const Aspect *aspect(std::uint8_t id) const;
    const Brand *brand(std::uint16_t id) const;
    const BrandFile *file(std::uint16_t brand) const;
#if OSC_FEATURE_PC_EXTRAS
    // Colours on the tag, at least 1
    int colorCount(const tiger::Data &data) const;
#endif
};

// Recommended temperatures and drying of the material
void fillFromMaterial(tiger::Data *data, const Material &material);

// As tab-separated lines, without the brand files
std::string tablesText(const Tables &tables);
// false: broken, *out is unusable
bool parseTables(std::string_view text, Tables *out);

// Digits only, at most max
template <typename T>
bool wholeFrom(std::string_view digits, T *out, std::uint32_t max = std::numeric_limits<T>::max())
{
    std::uint64_t n = 0;
    if (digits.empty() || digits.size() > 10)
        return false;
    for (const char c : digits) {
        if (c < '0' || c > '9')
            return false;
        n = n * 10 + std::uint64_t(c - '0');
    }
    if (n > max)
        return false;
    *out = T(n);
    return true;
}

} // namespace osc::tigerdb

#endif // OSC_TIGERDB_H

#ifndef OSC_TIGERDB_H
#define OSC_TIGERDB_H

#include "OscFeatures.h"
#include "OscJson.h"
#include "OscTigerTag.h"

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

// TigerTag database of OmniSpool: tab-separated lines
// One index, one file per brand
namespace osc::tigerdb {

inline constexpr char IndexName[] = "index.tsv";
// Date of an index that was never complete
inline constexpr char PartialDate[] = "1970-01-01T00:00:00Z";
// CC0-1.0, database/ of TigerTag-RFID-Guide
inline constexpr char SourceUrl[] =
    "https://raw.githubusercontent.com/TigerTag-Project/TigerTag-RFID-Guide/main/database/";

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
    std::uint32_t bytes = 0; // of the source file
    std::string sha256;      // of the source file
    std::string source;      // its name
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

// The index: small tables, list of brand files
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

// false: broken, *out is unusable
bool parseTables(std::string_view text, Tables *out);
// Every brand file of the index is there
bool hasBrandFiles(const Tables &tables, const std::function<bool(const std::string &name)> &exists);
std::string tablesText(const Tables &tables);
bool parseProduct(std::string_view line, Product *out);
std::string productLine(const Product &product); // with the line end
// e.g. "19961.tsv"
std::string fileName(std::uint16_t brand);

// Text of an object member, else empty
std::string memberText(const std::string &json, const std::string &key);
// Object with only these members
std::string membersText(const std::string &json, const std::vector<std::string> &keys);
// One element of the source lists; false: skip
bool materialFrom(const std::string &json, const JsonParser &parse, Material *out);
bool aspectFrom(const std::string &json, const JsonParser &parse, Aspect *out);
bool brandFrom(const std::string &json, const JsonParser &parse, Brand *out);
bool fileFrom(const std::string &json, const JsonParser &parse, BrandFile *out);
bool productFrom(const std::string &json, const JsonParser &parse, Product *out);

} // namespace osc::tigerdb

#endif // OSC_TIGERDB_H

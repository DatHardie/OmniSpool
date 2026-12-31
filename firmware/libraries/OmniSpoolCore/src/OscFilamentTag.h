#ifndef OSC_FILAMENTTAG_H
#define OSC_FILAMENTTAG_H

#include "OscOpenPrintTag.h"
#include "OscOpenSpool.h"
#include "OscTagAnalysis.h"
#include "OscTigerDb.h"

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace osc::spoolman {
struct Spool;
}

// A filament known by name, as tag data
namespace osc::filamenttag {

// What tags take of it; 0, empty: none
struct SpoolValues
{
    std::string brand, material, color, hex;
    std::string weight, diameter; // as in openspool::Data
    int nozzle = 0, bed = 0;
    double density = 0;
    std::optional<double> emptySpool;
};
SpoolValues valuesOf(const spoolman::Spool &spool);
#if OSC_FEATURE_PC_EXTRAS
// Over those of the list; its gaps stay
void takeValues(const SpoolValues &spool, openspool::Data *data, opt::DbValues *numbers);
#endif

// Of a read tag; 0, empty: not given
struct TagValues
{
    std::string brand;
    std::string material;         // "PLA"
    std::string detail;           // "PLA Matte", if the tag is more exact
    std::string type;             // of OpenSpool
    std::string color;            // its name
    std::string hex;              // 6 or 8 digits, as on the tag
    std::string weight, diameter; // as in openspool::Data
    std::string nominal;          // weight by its name, if weighed
    int nozzleMin = 0, nozzleMax = 0, bedMin = 0, bedMax = 0;
    double density = 0;
    std::optional<double> remaining, emptySpool; // g; no remaining: full, or unknown
    // Numbers of TigerTag; product: only if known
    std::uint16_t tigerMaterial = 0, tigerBrand = 0;
    std::uint8_t tigerAspect = tiger::BasicAspect;
    std::uint32_t tigerProduct = tiger::NoProduct;
    bool twoTags = false; // its spool has a second one
    Text problem; // why its data cannot be read

    // RRGGBB; empty: none, or colorless
    std::string rgb() const;
    const std::string &product() const { return detail.empty() ? material : detail; }
    const std::string &packed() const { return nominal.empty() ? weight : nominal; }
    // A brand alone is no filament
    bool usable() const { return !product().empty() || !color.empty() || !rgb().empty(); }
};
// Missing ones: such tags give no values
struct TagTables
{
    JsonParser parseJson;
    const opt::Spec *openPrintTag = nullptr;
    const tigerdb::Tables *tiger = nullptr;
    // false: not in the database
    std::function<bool(std::uint16_t brand, std::uint32_t id, tigerdb::Product *product)> tigerProduct;
};
TagValues tagValues(const taganalysis::Report &report, const TagTables &tables);
// As if they were on a tag
TagValues tagValues(const SpoolValues &spool);
// Over those of the list; its gaps stay
void takeValues(const TagValues &tag, openspool::Data *data, opt::DbValues *numbers);

// Weight in g, diameter; 0: fits all
bool samePackage(double grams, double diameter, double otherGrams, double otherDiameter);

// Filament of a list or of Spoolman
struct Product
{
    std::string brand, material, name;
    std::string hex; // several: comma separated
    double diameter = 0, weight = 0; // 0: not compared
};
// But for case, accents, spaces, hyphens; "Generic": none
bool sameBrand(const std::string &a, const std::string &b);
// Certain: if no other is, see OnlyCertain
enum class Match { None, Proposal, Certain };
Match match(const TagValues &tag, const Product &product);
// Gets every product; several certain ones: none is
class OnlyCertain
{
public:
    void add(int id, Match match)
    {
        if (match == Match::Certain)
            m_id = m_count++ == 0 ? id : -1;
    }
    int id() const { return m_id; } // else -1

private:
    int m_id = -1, m_count = 0;
};

// Grams left; empty: full or unknown
std::optional<int> gramsLeft(const std::string &fullWeight, const std::optional<double> &remaining);

// Main fields of a new spool, without gaps
opt::Fields openPrintTag(const openspool::Data &data, const std::string &materialType, const opt::DbValues &values);

// For what openspool::Data has no field
struct TigerExtras
{
    std::uint16_t material = 0; // 0: by the name
    std::uint8_t aspect = tiger::BasicAspect;
    std::string materialType; // of OpenPrintTag, another name of it
    bool typicalTemps = false; // of the type, not the product
    bool ownBed = false; // not of the material
    int minBed = 0, maxBed = 0;
    std::optional<int> left;
};
// Own values, no product of the database
// errors: gets what no value stands for
tiger::Data tigerTag(const openspool::Data &data, const TigerExtras &extras, const tigerdb::Tables &names,
                     std::vector<Text> *errors = nullptr);

} // namespace osc::filamenttag

#endif // OSC_FILAMENTTAG_H

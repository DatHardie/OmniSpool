#ifndef OSC_FILAMENTTAG_H
#define OSC_FILAMENTTAG_H

#include "OscOpenPrintTag.h"
#include "OscOpenSpool.h"
#include "OscSpoolman.h"
#include "OscTigerDb.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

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
// Its color, as lists may name it
std::vector<std::string> colorNames(const SpoolValues &spool);
// Over those of the list; its gaps stay
void takeValues(const SpoolValues &spool, openspool::Data *data, opt::DbValues *numbers);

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
    int minBed = 0, maxBed = 0;
    std::optional<int> left;
};
// Own values, no product of the database
// errors: gets what no value stands for
tiger::Data tigerTag(const openspool::Data &data, const TigerExtras &extras, const tigerdb::Tables &names,
                     std::vector<Text> *errors = nullptr);

} // namespace osc::filamenttag

#endif // OSC_FILAMENTTAG_H

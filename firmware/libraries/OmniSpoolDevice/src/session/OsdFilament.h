#ifndef OSD_FILAMENT_H
#define OSD_FILAMENT_H

#include "../data/OsdFilaments.h"
#include "OsdTiger.h"

#include <OmniSpoolCore.h>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace osd {

// OpenSpool data as entered on the screens
struct Filament
{
    osc::openspool::Data data;
    bool listed = false; // a color of the list
    bool ownCode = true; // the list has no usable color code
    filaments::Values values = {}; // of the listed color
    std::string materialType;  // of OpenPrintTag, empty: not set
    bool typicalTemps = false; // of the type, not the product
    // Of a spool in Spoolman, else unknown
    int spoolId = 0;
    std::optional<double> remaining, emptySpool; // g
    // Of TigerTag; 0: by the product's name
    std::uint16_t tigerMaterial = 0;
    std::uint8_t tigerAspect = osc::tiger::BasicAspect;
    std::uint16_t bedOf = 0; // material the bed values belong to

    // Replaces all but the note
    void pickColor(const filaments::Table &table, int maker, int material, int color);
    // A new product clears weight and diameter
    void pickOwn(const std::string &brand, const std::string &material, const std::string &hex,
                 const std::string &name);
    // Values of Spoolman first, gaps from the table
    // Maker and material may stay empty
    void pickSpool(const filaments::Table &table, const osc::spoolman::Spool &spool);
    // The same with values of a tag
    void pickTag(const filaments::Table &table, const osc::filamenttag::TagValues &tag);
    // With temperatures of the color or type
    void pickType(const std::string &type);
    // For OpenPrintTag; an own product takes its name
    void pickMaterialType(const std::string &type);
    // By hand: a full spool
    void pickWeight(const std::string &weight);
    // Grams left; empty: full or unknown
    std::optional<int> left() const;
    // Material as shown
    const std::string &product() const { return data.material.empty() ? data.type : data.material; }
};

// 175 -> "1.75"
std::string diameterText(int hundredths);
// New spool; only values known of this product
osc::opt::Request openPrintTagRequest(const Filament &filament, osc::TagProtection protection);
// Own values, no product of the database
// errors: gets what no value stands for
osc::tiger::Data tigerTagData(const Filament &filament, const osc::tigerdb::Tables &names,
                              std::vector<osc::Text> *errors = nullptr);

} // namespace osd

#endif // OSD_FILAMENT_H

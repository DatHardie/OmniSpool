#ifndef OSD_FILAMENT_H
#define OSD_FILAMENT_H

#include "../data/OsdFilaments.h"

#include <OmniSpoolCore.h>

#include <string>
#include <vector>

namespace osd {

// OpenSpool data as entered on the screens
struct Filament
{
    osc::openspool::Data data;
    int color = -1; // of the table, -1: own color

    // Replaces all but the note
    void pickColor(const filaments::Table &table, int maker, int material, int color);
    // A new product clears weight and diameter
    void pickOwn(const std::string &brand, const std::string &material, const std::string &hex,
                 const std::string &name);
    // With temperatures of the color or type
    void pickType(const filaments::Table &table, const std::string &type);
    // Material as shown
    const std::string &product() const { return data.material.empty() ? data.type : data.material; }
};

// 175 -> "1.75"
std::string diameterText(int hundredths);
// Empty: fits, or nothing to compare
osc::Text typeHint(const osc::openspool::Data &data);
// Size and the tags it fits
osc::Text sizeText(const osc::Bytes &ndefMessage);

} // namespace osd

#endif // OSD_FILAMENT_H

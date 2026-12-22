#ifndef OSD_CARD_H
#define OSD_CARD_H

#include <OmniSpoolCore.h>

#include <string>
#include <vector>

namespace osd {

// What the start screen shows of a tag
struct Card
{
    std::string uid;
    osc::Text chip;
    osc::taganalysis::Content content = osc::taganalysis::Content::Unknown;
    // Filament on the tag, as far as known
    std::string brand;
    std::string material;
    std::string colorName;
    std::string colorHex; // 6 or 8 digits, empty: none
    int minTemp = 0;      // 0: none
    int maxTemp = 0;
    std::string diameter; // mm
    std::string weight;   // g
    osc::Text detail;     // other content
    osc::Text warning;    // may be no original chip
    bool canReset = false;
    std::vector<osc::Text> resetBlockers; // why not
    bool needsPassword = false; // unknown when it was read
};

Card cardOf(const osc::taganalysis::Report &report, const osc::JsonParser &parseJson);

} // namespace osd

#endif // OSD_CARD_H

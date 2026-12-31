#ifndef OSD_CARD_H
#define OSD_CARD_H

#include "OsdTiger.h"

#include <OmniSpoolCore.h>

#include <optional>
#include <string>
#include <vector>

namespace osd {

// What the start screen shows of a tag
struct Card
{
    std::string uid;
    osc::Text chip;
    bool fitsTigerTag = false; // its kind
    osc::taganalysis::Content content = osc::taganalysis::Content::Unknown;
    osc::filamenttag::TagValues values; // its filament, for another tag
    // The same as shown
    std::string brand;
    std::string material;
    std::string colorName;
    std::string colorHex; // 6 or 8 digits, empty: none
    int minTemp = 0;      // 0: none
    int maxTemp = 0;
    std::string diameter; // mm
    std::string weight;   // g, of the full spool
    std::string left;     // g; empty: full, or unknown
    osc::Text detail;     // other content
    osc::Text warning;    // may be no original chip
    std::optional<osc::TagProtection> protection; // empty: unknown
    bool canReset = false;
    std::vector<osc::Text> resetBlockers; // why not
    bool needsPassword = false; // unknown when it was read
};

// passwordSaved: as for osc::tagreset::plan
// tiger: names for TigerTags, may be null
Card cardOf(const osc::taganalysis::Report &report, const osc::JsonParser &parseJson, bool passwordSaved = false,
            const TigerData *tiger = nullptr);

} // namespace osd

#endif // OSD_CARD_H

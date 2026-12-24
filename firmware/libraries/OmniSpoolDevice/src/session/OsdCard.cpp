#include "OsdCard.h"

#include "../data/OsdOpenPrintTag.h"

#include <cmath>

namespace osd {

using osc::taganalysis::Content;

namespace {

// 0: not set, or out of any range
int degrees(const osc::opt::Fields &main, const char *field)
{
    const osc::opt::Value &v = osc::opt::valueAt(main, field);
    const double value = v.isNumber() ? v.toDouble() : 0;
    return value > 0 && value < 1000 ? static_cast<int>(std::lround(value)) : 0;
}

std::string positive(const osc::opt::Fields &main, const char *field)
{
    const osc::opt::Value &v = osc::opt::valueAt(main, field);
    return v.isNumber() && v.toDouble() > 0 ? osc::numberText(v.toDouble()) : std::string();
}

} // namespace

Card cardOf(const osc::taganalysis::Report &report, const osc::JsonParser &parseJson)
{
    Card card;
    card.uid = report.identity.uid;
    card.chip = report.identity.chipName();
    card.content = report.content;
    card.warning = osc::tagid::originWarning(report.identity);
    const osc::tagreset::Plan plan = osc::tagreset::plan(report);
    card.canReset = plan.possible();
    if (report.family != osc::taganalysis::Family::Type5) // never possible: no fault of this tag
        card.resetBlockers = plan.blockers;
    if (report.content == Content::Bambu) {
        const osc::bambu::Dump dump = osc::taganalysis::bambuDump(report);
        card.brand = "Bambu Lab";
        card.material = dump.filamentName().empty() ? dump.material() : dump.filamentName();
        card.colorHex = osc::openspool::normalizeHex(dump.colorRgba());
        return card;
    }
    if (report.content == Content::OpenSpool) {
        bool found = false;
        osc::openspool::Data data;
        osc::Text error;
        if (osc::openspool::fromNdefMessage(osc::taganalysis::ndefMessage(report, &found), parseJson, &data,
                                            &error)) {
            card.brand = data.brand;
            card.material = data.material.empty() ? data.type : data.material;
            card.colorName = data.colorName;
            card.colorHex = osc::openspool::normalizeHex(data.colorHex);
            card.minTemp = data.minTemp;
            card.maxTemp = data.maxTemp;
            card.diameter = data.diameter;
            card.weight = data.weight;
        }
        return card;
    }
    card.detail = report.contentDetail;
    if (report.content != Content::OpenPrintTag)
        return card;
    const osc::opt::Reading tag = osc::opt::read(openprinttag::shipped(), report);
    if (!tag.code.empty()) {
        card.detail = tag.message;
        return card;
    }
    const osc::opt::Fields &main = *tag.data[static_cast<int>(osc::opt::Region::Main)];
    card.brand = osc::opt::textAt(main, "brand_name");
    card.material = osc::opt::textAt(main, "material_type");
    card.colorName = osc::opt::textAt(main, "material_name");
    card.colorHex = osc::openspool::normalizeHex(osc::opt::textAt(main, "primary_color"));
    card.minTemp = degrees(main, "min_print_temperature");
    card.maxTemp = degrees(main, "max_print_temperature");
    card.diameter = positive(main, "filament_diameter");
    const std::string actual = positive(main, "actual_netto_full_weight");
    card.weight = actual.empty() ? positive(main, "nominal_netto_full_weight") : actual;
    if (!card.material.empty() || !card.colorName.empty())
        card.detail = {}; // shown field by field
    return card;
}

} // namespace osd

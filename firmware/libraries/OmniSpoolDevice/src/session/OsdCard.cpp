#include "OsdCard.h"

#include "../data/OsdOpenPrintTag.h"

#include <cmath>

namespace osd {

using osc::taganalysis::Content;

Card cardOf(const osc::taganalysis::Report &report, const osc::JsonParser &parseJson, bool passwordSaved,
            const TigerData *tiger)
{
    Card card;
    card.uid = report.identity.uid;
    card.chip = report.identity.chipName();
    card.fitsTigerTag = osc::writecheck::fitsTigerTag(report.family);
    card.content = report.content;
    card.warning = osc::tagid::originWarning(report.identity);
    card.protection = osc::taganalysis::protectionOf(report);
    card.resetBlockers = osc::writecheck::reset(report, passwordSaved);
    card.canReset = card.resetBlockers.empty();
    osc::filamenttag::TagTables tables{parseJson};
    if (report.content == Content::OpenPrintTag) // built only when needed
        tables.openPrintTag = &openprinttag::shipped();
    if (tiger) {
        tables.tiger = &tiger->names();
        tables.tigerProduct = [tiger](std::uint16_t brand, std::uint32_t id, osc::tigerdb::Product *product) {
            return tiger->find(brand, id, product);
        };
    }
    card.values = osc::filamenttag::tagValues(report, tables);
    const osc::filamenttag::TagValues &v = card.values;
    card.brand = v.brand;
    if (v.usable() && report.tiger.brand == osc::tiger::GenericBrand)
        card.brand = osc::tiger::GenericName;
    card.material = v.product();
    card.colorName = v.color;
    card.colorHex = v.hex;
    card.minTemp = v.nozzleMin;
    card.maxTemp = v.nozzleMax;
    card.diameter = v.diameter;
    card.weight = v.weight;
    if (v.remaining)
        card.left = osc::exactNumberText(std::round(*v.remaining));
    if (report.content == Content::Bambu) {
        if (!card.canReset)
            card.resetBlockers = {OSC_TR("OsdSession", "Protected by Bambu Lab.")};
        return card;
    }
    if (report.content == Content::OpenSpool)
        return card;
    card.detail = v.problem.isEmpty() ? report.contentDetail : v.problem;
    if (report.content == Content::OpenPrintTag && (!card.material.empty() || !card.colorName.empty()))
        card.detail = {}; // shown field by field
    return card;
}

} // namespace osd

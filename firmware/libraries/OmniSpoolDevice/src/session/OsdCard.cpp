#include "OsdCard.h"

namespace osd {

using osc::taganalysis::Content;

Card cardOf(const osc::taganalysis::Report &report, const osc::JsonParser &parseJson)
{
    Card card;
    card.uid = report.identity.uid;
    card.chip = report.identity.chipName();
    card.content = report.content;
    card.warning = osc::tagid::originWarning(report.identity);
    const osc::tagreset::Plan plan = osc::tagreset::plan(report);
    card.canReset = plan.possible();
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
    return card;
}

} // namespace osd

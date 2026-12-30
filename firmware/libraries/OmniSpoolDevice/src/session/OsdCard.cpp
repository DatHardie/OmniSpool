#include "OsdCard.h"

#include "../data/OsdOpenPrintTag.h"

#include <cmath>

namespace osd {

using osc::taganalysis::Content;

namespace {

// 0: not set, or out of any range
int degrees(const osc::opt::Fields &main, const char *field)
{
    const osc::opt::Value v = osc::opt::valueAt(main, field);
    const double value = v.isNumber() ? v.toDouble() : 0;
    return value > 0 && value < 1000 ? static_cast<int>(std::lround(value)) : 0;
}

std::string positive(const osc::opt::Fields &main, const char *field)
{
    const osc::opt::Value v = osc::opt::valueAt(main, field);
    return v.isNumber() && v.toDouble() > 0 ? osc::numberText(v.toDouble()) : std::string();
}

// Only a filament; other content keeps its title
void addTiger(const osc::tiger::Data &d, const TigerData &tiger, Card *card)
{
    using osc::tiger::Kind;
    if (d.kind == Kind::Init || d.type != osc::tiger::TypeFilament)
        return;
    const osc::tigerdb::Tables &names = tiger.names();
    const osc::tigerdb::Brand *brand = names.brand(d.brand);
    const osc::tigerdb::Material *material = names.material(d.material);
    const osc::tigerdb::Aspect *aspect = names.aspect(d.aspect1);
    card->brand = brand ? brand->name : std::string();
    card->material = material ? material->name : std::string();
    if (aspect && osc::tigerdb::offered(*aspect) && d.aspect1 != osc::tiger::BasicAspect)
        card->material += (card->material.empty() ? "" : " ") + aspect->name;
    osc::tigerdb::Product product;
    if (d.kind == Kind::Plus && tiger.find(d.brand, d.product, &product)) {
        card->material = product.series;
        card->colorName = product.name;
    }
    card->colorHex = osc::toHex(osc::Bytes(d.color.begin(), d.color.end()));
    card->minTemp = d.nozzleMin;
    card->maxTemp = d.nozzleMax;
    card->diameter = osc::tiger::diameterMm(d.diameter);
    if (const std::uint32_t grams = osc::tiger::grams(d)) {
        card->weight = std::to_string(grams);
        if (osc::tiger::isUsed(d))
            card->left = std::to_string(osc::tiger::gramsLeft(d));
    }
}

} // namespace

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
    if (report.content == Content::Bambu) {
        const osc::bambu::Dump dump = osc::taganalysis::bambuDump(report);
        card.brand = "Bambu Lab";
        card.material = dump.filamentName().empty() ? dump.material() : dump.filamentName();
        card.colorHex = osc::openspool::normalizeHex(dump.colorRgba());
        if (!card.canReset)
            card.resetBlockers = {OSC_TR("OsdSession", "Protected by Bambu Lab.")};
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
    if (report.content == Content::TigerTag && tiger)
        addTiger(report.tiger, *tiger, &card);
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
    const double weight = osc::opt::fullWeight(main);
    card.weight = weight > 0 ? osc::numberText(weight) : std::string();
    if (const auto &aux = tag.data[static_cast<int>(osc::opt::Region::Aux)]) {
        if (const std::optional<double> left = osc::opt::remainingWeight(main, *aux))
            card.left = osc::numberText(std::round(*left));
    }
    if (!card.material.empty() || !card.colorName.empty())
        card.detail = {}; // shown field by field
    return card;
}

} // namespace osd

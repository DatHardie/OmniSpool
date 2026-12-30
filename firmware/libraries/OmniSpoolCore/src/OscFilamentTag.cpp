#include "OscFilamentTag.h"

#include "OscStrings.h"

#include <algorithm>
#include <cmath>

namespace osc::filamenttag {

SpoolValues valuesOf(const spoolman::Spool &spool)
{
    const spoolman::Values &v = spool.values;
    SpoolValues out;
    out.brand = trimmed(spool.vendor);
    out.material = trimmed(spool.material);
    out.color = trimmed(spool.filament);
    out.hex = spool.firstColor();
    // Out of range counts as not given
    if (spool.fullWeight >= 0.5 && spool.fullWeight < 100000)
        out.weight = std::to_string(std::lround(spool.fullWeight));
    if (v.diameter >= 0.005 && v.diameter < 100)
        out.diameter = numberText(std::round(v.diameter * 100) / 100);
    if (v.extruderTemp > 0 && v.extruderTemp <= openspool::MaxTemp)
        out.nozzle = v.extruderTemp;
    if (v.bedTemp > 0 && v.bedTemp <= openspool::MaxTemp)
        out.bed = v.bedTemp;
    if (v.density >= 0.00005 && v.density < 6.5535)
        out.density = v.density;
    out.emptySpool = v.emptySpool;
    return out;
}

std::vector<std::string> colorNames(const SpoolValues &spool)
{
    if (spool.color.empty())
        return {};
    // Some lists have "PETG Chalky Blue"
    return {spool.color, spool.material + ' ' + spool.color};
}

void takeValues(const SpoolValues &spool, openspool::Data *data, opt::DbValues *numbers)
{
    if (!spool.hex.empty())
        data->colorHex = spool.hex;
    if (spool.nozzle)
        data->minTemp = data->maxTemp = spool.nozzle;
    if (!spool.weight.empty())
        data->weight = spool.weight;
    if (!spool.diameter.empty())
        data->diameter = spool.diameter;
    if (spool.bed)
        numbers->minBed = numbers->maxBed = spool.bed;
    if (spool.density > 0)
        numbers->density = spool.density;
    if (spool.emptySpool)
        numbers->emptySpool = *spool.emptySpool;
}

std::optional<int> gramsLeft(const std::string &fullWeight, const std::optional<double> &remaining)
{
    const int full = toInt(fullWeight);
    if (!remaining || *remaining < 0 || *remaining >= full)
        return std::nullopt;
    const int grams = static_cast<int>(std::lround(*remaining));
    return grams < full ? std::optional(grams) : std::nullopt;
}

opt::Fields openPrintTag(const openspool::Data &d, const std::string &materialType, const opt::DbValues &values)
{
    opt::Fields out;
    const auto text = [&out](const char *field, const std::string &value) {
        if (!value.empty())
            out[field] = opt::textValue(value);
    };
    text("material_class", "FFF");
    text("brand_name", d.brand);
    text("material_name", d.colorName);
    text("material_type", materialType);
    text("primary_color", d.colorHex.empty() ? std::string() : '#' + d.colorHex);
    for (const auto &[field, value] : opt::dbFields(values))
        out[field] = opt::numberValue(value);
    return out;
}

tiger::Data tigerTag(const openspool::Data &d, const TigerExtras &extras, const tigerdb::Tables &names,
                     std::vector<Text> *errors)
{
    // Number of the entry so named, else 0
    const auto named = [](const auto &entries, const std::string &name) -> std::uint16_t {
        for (const auto &e : entries) {
            if (!name.empty() && equalNoCase(e.name, name))
                return e.id;
        }
        return 0;
    };
    tiger::Data t = tiger::ownData();
    if (const std::uint16_t brand = named(names.brands, trimmed(d.brand)))
        t.brand = brand;
    t.material = extras.material;
    for (const std::string &name : {trimmed(d.material.empty() ? d.type : d.material), extras.materialType})
        t.material = t.material ? t.material : named(names.materials, name);
    t.aspect1 = extras.aspect;
    Bytes rgb;
    const bool colored = fromHex(d.colorHex, &rgb) && rgb.size() >= t.color.size();
    for (std::size_t i = 0; colored && i < t.color.size(); ++i)
        t.color[i] = static_cast<std::uint8_t>(rgb[i]);
    if (const Text error = openspool::colorError(d.colorHex); errors && !error.isEmpty())
        errors->push_back(error);
    if (!d.diameter.empty())
        t.diameter = tiger::diameterFor(d.diameter); // others: refused
    t.measure = static_cast<std::uint32_t>(std::max(toInt(d.weight), 0));
    tiger::setFull(&t);
    if (extras.left) // 0 would mean a full spool
        t.available = static_cast<std::uint32_t>(std::max(*extras.left, 1));
    const tigerdb::Material *m = names.material(t.material);
    if (m)
        tigerdb::fillFromMaterial(&t, *m);
    if (!m || !extras.typicalTemps || m->nozzleMax <= 0) {
        t.nozzleMin = static_cast<std::uint16_t>(d.minTemp);
        t.nozzleMax = static_cast<std::uint16_t>(d.maxTemp);
    }
    if (!extras.material && extras.minBed > 0 && extras.maxBed > 0 && extras.maxBed < 256) {
        t.bedMin = static_cast<std::uint8_t>(extras.minBed);
        t.bedMax = static_cast<std::uint8_t>(extras.maxBed);
    }
    return t;
}

} // namespace osc::filamenttag

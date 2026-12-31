#include "OsdFilament.h"

#include "../data/OsdOpenPrintTag.h"

#include <algorithm>
#include <cmath>

namespace osd {

namespace {

// The only value of a list, else empty
template <size_t N> int single(const uint16_t (&values)[N])
{
    return values[0] != 0 && (N == 1 || values[1] == 0) ? values[0] : 0;
}

std::string materialTypeFor(const std::string &material)
{
    return osc::opt::materialTypeFor(openprinttag::shipped(), material);
}

} // namespace

void Filament::pickColor(const filaments::Table &table, int maker, int material, int index)
{
    const filaments::Values *found = filaments::values(table, index);
    if (maker < 0 || maker >= table.makerCount || material < 0 || material >= table.materialCount || !found)
        return;
    const filaments::Color &picked = table.colors[index];
    spoolId = 0;
    remaining.reset();
    emptySpool.reset();
    listed = true;
    ownCode = picked.digits != 6;
    values = *found;
    data.brand = table.makers[maker].name;
    data.material = table.materials[material].name;
    data.colorName = picked.name;
    // 8 digits: order of alpha differs per entry
    data.colorHex = picked.digits == 6 ? filaments::hex(picked) : std::string();
    const int weight = single(values.weights), diameter = single(values.diameters);
    data.weight = weight ? std::to_string(weight) : std::string();
    data.diameter = diameter ? diameterText(diameter) : std::string();
    materialType = materialTypeFor(data.material);
    tigerMaterial = bedOf = 0;
    tigerAspect = osc::tiger::BasicAspect;
    pickType(osc::openspool::typeForMaterial(data.material));
}

void Filament::pickOwn(const std::string &brand, const std::string &material, const std::string &hex,
                       const std::string &name)
{
    if (brand != data.brand || material != product()) {
        data.weight.clear();
        data.diameter.clear();
    }
    spoolId = 0;
    remaining.reset();
    emptySpool.reset();
    listed = false;
    ownCode = true;
    values = {};
    tigerMaterial = bedOf = 0;
    tigerAspect = osc::tiger::BasicAspect;
    data.brand = brand;
    data.material = material;
    data.colorHex = osc::openspool::normalizeHex(hex);
    data.colorName = name;
    pickType(osc::openspool::typeForMaterial(material));
    if (data.type == material)
        data.material.clear(); // the type says it, saves bytes
    materialType = materialTypeFor(material);
}

void Filament::pickSpool(const filaments::Table &table, const osc::spoolman::Spool &spool)
{
    pickTag(table, osc::filamenttag::tagValues(osc::filamenttag::valuesOf(spool)));
    spoolId = spool.id;
    remaining = spool.remainingWeight;
}

void Filament::pickTag(const filaments::Table &table, const osc::filamenttag::TagValues &tag)
{
    data.weight.clear();
    data.diameter.clear();
    int maker = -1, material = -1;
    osc::filamenttag::OnlyCertain found;
    for (int m = 0; m < table.makerCount; ++m) {
        if (!osc::filamenttag::sameBrand(table.makers[m].name, tag.brand))
            continue;
        const filaments::Range materials = filaments::materials(table, m);
        for (int i = materials.first; i < materials.first + materials.count; ++i) {
            const filaments::Range colors = filaments::colors(table, i);
            for (int c = colors.first; c < colors.first + colors.count; ++c) {
                // One entry stands for all its sizes
                found.add(c, osc::filamenttag::match(tag, {table.makers[m].name, table.materials[i].name,
                                                           table.colors[c].name, filaments::hex(table.colors[c])}));
                if (found.id() == c) {
                    maker = m;
                    material = i;
                }
            }
        }
    }
    pickOwn(tag.brand, tag.product(), tag.rgb(), tag.color);
    if (found.id() >= 0)
        pickColor(table, maker, material, found.id());
    const std::string type = tag.type.empty() ? osc::openspool::typeForMaterial(tag.material) : tag.type;
    if (!type.empty() && type != data.type) {
        pickType(type);
        if (!listed && data.material == type)
            data.material.clear();
    }
    if (materialType.empty())
        materialType = materialTypeFor(tag.material);
    const std::string hex = data.colorHex;
    osc::opt::DbValues numbers;
    osc::filamenttag::takeValues(tag, &data, &numbers);
    // The same product, only its color code differs
    if (data.colorHex != hex) {
        listed = false;
        ownCode = true;
    }
    if (tag.nozzleMin > 0 || tag.nozzleMax > 0)
        typicalTemps = false;
    if (numbers.maxBed > 0) {
        values.minBed = static_cast<std::uint16_t>(numbers.minBed);
        values.maxBed = static_cast<std::uint16_t>(numbers.maxBed);
    }
    if (numbers.density > 0 && numbers.density < 6.5535)
        values.density = static_cast<std::uint16_t>(std::lround(numbers.density * 10000));
    remaining = tag.remaining;
    emptySpool = tag.emptySpool;
    tigerMaterial = tag.tigerMaterial;
    tigerAspect = tag.tigerAspect;
    if (numbers.maxBed > 0)
        bedOf = tigerMaterial;
}

void Filament::pickWeight(const std::string &weight)
{
    if (weight != data.weight)
        emptySpool.reset(); // of another size
    spoolId = 0;
    remaining.reset();
    data.weight = weight;
}

std::optional<int> Filament::left() const
{
    return osc::filamenttag::gramsLeft(data.weight, remaining);
}

void Filament::pickType(const std::string &type)
{
    if (data.material.empty() && type != data.type) {
        tigerMaterial = 0; // the type names the product
        if (!listed)
            values = {};
    }
    data.type = type;
    if (!listed && data.material.empty())
        materialType = materialTypeFor(type);
    data.minTemp = values.minTemp;
    data.maxTemp = values.maxTemp;
    typicalTemps = osc::openspool::fillTemperatures(type, &data.minTemp, &data.maxTemp);
}

void Filament::pickMaterialType(const std::string &type)
{
    // Only a product named like a listed type
    const std::string name = osc::trimmed(product()), known = materialTypeFor(name);
    if (!listed && !type.empty() && !known.empty() && osc::equalNoCase(name, known) && known != type) {
        data.material.clear();
        values = {}; // of the other material
        pickType(osc::openspool::typeForMaterial(type));
        if (data.type != type)
            data.material = type;
    }
    materialType = type;
}

std::string diameterText(int hundredths)
{
    std::string text = std::to_string(hundredths / 100);
    const int rest = hundredths % 100;
    if (rest > 0) {
        text += '.';
        text += static_cast<char>('0' + rest / 10);
        if (rest % 10 > 0)
            text += static_cast<char>('0' + rest % 10);
    }
    return text;
}

osc::opt::Request openPrintTagRequest(const Filament &filament, osc::TagProtection protection)
{
    const osc::openspool::Data &d = filament.data;
    osc::opt::Request r;
    r.clear = true;
    r.protection = protection;
    osc::opt::DbValues n;
    osc::toDouble(d.diameter, &n.diameter);
    const int weight = osc::toInt(d.weight);
    n.weight = weight;
    if (!filament.typicalTemps) {
        n.minPrint = d.minTemp;
        n.maxPrint = d.maxTemp;
    }
    const filaments::Values &v = filament.values;
    n.minBed = v.minBed;
    n.maxBed = v.maxBed;
    n.density = v.density / 10000.0;
    for (int i = 0; i < filaments::Values::MaxWeights; ++i) {
        if (weight > 0 && v.weights[i] == weight)
            n.emptySpool = v.spools[i] / 10.0;
    }
    if (filament.emptySpool)
        n.emptySpool = *filament.emptySpool;
    r.main = osc::filamenttag::openPrintTag(d, filament.materialType, n);
    if (const std::optional<int> left = filament.left())
        r.aux["consumed_weight"] = osc::opt::numberValue(weight - *left);
    return r;
}

osc::tiger::Data tigerTagData(const Filament &filament, const osc::tigerdb::Tables &names,
                              std::vector<osc::Text> *errors)
{
    osc::filamenttag::TigerExtras extras;
    extras.material = filament.tigerMaterial;
    extras.aspect = filament.tigerAspect;
    extras.materialType = materialTypeFor(osc::trimmed(filament.product()));
    extras.typicalTemps = filament.typicalTemps;
    extras.ownBed = filament.bedOf == filament.tigerMaterial;
    extras.minBed = filament.values.minBed;
    extras.maxBed = filament.values.maxBed;
    extras.left = filament.left();
    return osc::filamenttag::tigerTag(filament.data, extras, names, errors);
}

} // namespace osd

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

// Index of the same name, else -1
template <typename Entry>
int findNamed(const Entry *entries, filaments::Range range, const std::string &name)
{
    const std::string wanted = filaments::fold(osc::trimmed(name));
    for (int i = range.first; i < range.first + range.count && !wanted.empty(); ++i) {
        if (filaments::fold(entries[i].name) == wanted)
            return i;
    }
    return -1;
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
    tigerMaterial = 0;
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
    tigerMaterial = 0;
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
    const osc::filamenttag::SpoolValues v = osc::filamenttag::valuesOf(spool);
    data.weight.clear();
    data.diameter.clear();
    const int maker = filaments::findMaker(table, v.brand);
    const int material = findNamed(table.materials, filaments::materials(table, maker), v.material);
    int found = -1;
    for (const std::string &name : osc::filamenttag::colorNames(v)) {
        if (found < 0)
            found = findNamed(table.colors, filaments::colors(table, material), name);
    }
    pickOwn(v.brand, v.material, v.hex, v.color);
    if (found >= 0)
        pickColor(table, maker, material, found);
    const std::string hex = data.colorHex;
    osc::opt::DbValues numbers;
    osc::filamenttag::takeValues(v, &data, &numbers);
    // The same product, only its color code differs
    if (data.colorHex != hex) {
        listed = false;
        ownCode = true;
    }
    if (v.nozzle)
        typicalTemps = false;
    if (numbers.minBed > 0)
        values.minBed = values.maxBed = static_cast<std::uint16_t>(numbers.minBed);
    if (numbers.density > 0)
        values.density = static_cast<std::uint16_t>(std::lround(numbers.density * 10000));
    spoolId = spool.id;
    remaining = spool.remainingWeight;
    emptySpool = v.emptySpool;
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
    extras.minBed = filament.values.minBed;
    extras.maxBed = filament.values.maxBed;
    extras.left = filament.left();
    return osc::filamenttag::tigerTag(filament.data, extras, names, errors);
}

} // namespace osd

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
    const std::string brand = osc::trimmed(spool.vendor), product = osc::trimmed(spool.material);
    const std::string hex = spool.firstColor();
    data.weight.clear();
    data.diameter.clear();
    const int maker = filaments::findMaker(table, brand);
    const int material = findNamed(table.materials, filaments::materials(table, maker), product);
    const int found = findNamed(table.colors, filaments::colors(table, material), spool.filament);
    pickOwn(brand, product, hex, osc::trimmed(spool.filament));
    if (found >= 0) {
        pickColor(table, maker, material, found);
        // Another shade is not this entry
        if (!hex.empty() && hex != data.colorHex) {
            data.colorHex = hex;
            listed = false;
            ownCode = true;
            values = {};
        }
    }
    const osc::spoolman::Values &v = spool.values;
    if (v.extruderTemp > 0 && v.extruderTemp <= osc::openspool::MaxTemp) {
        data.minTemp = data.maxTemp = v.extruderTemp;
        typicalTemps = false;
    }
    if (spool.fullWeight >= 0.5 && spool.fullWeight < 100000)
        data.weight = std::to_string(std::lround(spool.fullWeight));
    if (v.diameter >= 0.005 && v.diameter < 100)
        data.diameter = diameterText(static_cast<int>(std::lround(v.diameter * 100)));
    if (v.bedTemp > 0 && v.bedTemp <= osc::openspool::MaxTemp)
        values.minBed = values.maxBed = static_cast<std::uint16_t>(v.bedTemp);
    if (v.density >= 0.00005 && v.density < 6.5535)
        values.density = static_cast<std::uint16_t>(std::lround(v.density * 10000));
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
    const int full = osc::toInt(data.weight);
    if (!remaining || *remaining < 0 || *remaining >= full)
        return std::nullopt;
    const int grams = static_cast<int>(std::lround(*remaining));
    return grams < full ? std::optional(grams) : std::nullopt;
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
    const auto text = [&r](const char *field, const std::string &value) {
        if (!value.empty())
            r.main[field] = osc::opt::textValue(value);
    };
    text("material_class", "FFF");
    text("brand_name", d.brand);
    text("material_name", d.colorName);
    text("material_type", filament.materialType);
    text("primary_color", d.colorHex.empty() ? std::string() : '#' + d.colorHex);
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
    for (const auto &[field, value] : osc::opt::dbFields(n))
        r.main[field] = osc::opt::numberValue(value);
    if (const std::optional<int> left = filament.left())
        r.aux["consumed_weight"] = osc::opt::numberValue(weight - *left);
    return r;
}

osc::tiger::Data tigerTagData(const Filament &filament, const osc::tigerdb::Tables &names,
                              std::vector<osc::Text> *errors)
{
    const osc::openspool::Data &d = filament.data;
    // Number of the entry so named, else 0
    const auto named = [](const auto &entries, const std::string &name) -> std::uint16_t {
        for (const auto &e : entries) {
            if (!name.empty() && osc::equalNoCase(e.name, name))
                return e.id;
        }
        return 0;
    };
    osc::tiger::Data t = osc::tiger::ownData();
    if (const std::uint16_t brand = named(names.brands, osc::trimmed(d.brand)))
        t.brand = brand;
    t.material = filament.tigerMaterial;
    for (const std::string &name : {osc::trimmed(filament.product()), materialTypeFor(osc::trimmed(filament.product()))})
        t.material = t.material ? t.material : named(names.materials, name);
    t.aspect1 = filament.tigerAspect;
    osc::Bytes rgb;
    const bool colored = osc::fromHex(d.colorHex, &rgb) && rgb.size() >= t.color.size();
    for (std::size_t i = 0; colored && i < t.color.size(); ++i)
        t.color[i] = static_cast<std::uint8_t>(rgb[i]);
    if (const osc::Text error = osc::openspool::colorError(d.colorHex); errors && !error.isEmpty())
        errors->push_back(error);
    if (!d.diameter.empty())
        t.diameter = osc::tiger::diameterFor(d.diameter); // others: refused
    t.measure = static_cast<std::uint32_t>(std::max(osc::toInt(d.weight), 0));
    osc::tiger::setFull(&t);
    if (const std::optional<int> left = filament.left())
        t.available = static_cast<std::uint32_t>(*left);
    const osc::tigerdb::Material *m = names.material(t.material);
    if (m)
        osc::tigerdb::fillFromMaterial(&t, *m);
    if (!m || !filament.typicalTemps || m->nozzleMax <= 0) {
        t.nozzleMin = static_cast<std::uint16_t>(d.minTemp);
        t.nozzleMax = static_cast<std::uint16_t>(d.maxTemp);
    }
    const filaments::Values &v = filament.values;
    if (!filament.tigerMaterial && v.minBed > 0 && v.maxBed > 0 && v.maxBed < 256) {
        t.bedMin = static_cast<std::uint8_t>(v.minBed);
        t.bedMax = static_cast<std::uint8_t>(v.maxBed);
    }
    return t;
}

} // namespace osd

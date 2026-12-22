#include "OsdFilament.h"

#include "../data/OsdOpenPrintTag.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace osd {

namespace {

// The only value of a list, else empty
template <size_t N> int single(const uint16_t (&values)[N])
{
    return values[0] != 0 && (N == 1 || values[1] == 0) ? values[0] : 0;
}

// First color, without alpha
std::string colorOf(const osc::spoolman::Spool &spool)
{
    std::string hex = osc::openspool::normalizeHex(spool.colorHex.substr(0, spool.colorHex.find(',')));
    hex.resize(std::min<std::size_t>(hex.size(), 6));
    return hex;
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

std::string typeFor(const std::string &material)
{
    const std::vector<std::string> &types = osc::openspool::filamentTypes();
    return std::find(types.begin(), types.end(), material) != types.end() ? material
                                                                         : osc::openspool::typeForMaterial(material);
}

} // namespace

void Filament::pickColor(const filaments::Table &table, int maker, int material, int index)
{
    const filaments::Values *values = filaments::values(table, index);
    if (maker < 0 || maker >= table.makerCount || material < 0 || material >= table.materialCount || !values)
        return;
    const filaments::Color &picked = table.colors[index];
    color = index;
    data.brand = table.makers[maker].name;
    data.material = table.materials[material].name;
    data.colorName = picked.name;
    // 8 digits: order of alpha differs per entry
    data.colorHex = picked.digits == 6 ? filaments::hex(picked) : std::string();
    const int weight = single(values->weights), diameter = single(values->diameters);
    data.weight = weight ? std::to_string(weight) : std::string();
    data.diameter = diameter ? diameterText(diameter) : std::string();
    materialType = materialTypeFor(data.material);
    pickType(table, typeFor(data.material));
}

void Filament::pickOwn(const std::string &brand, const std::string &material, const std::string &hex,
                       const std::string &name)
{
    if (brand != data.brand || material != product()) {
        data.weight.clear();
        data.diameter.clear();
    }
    color = -1;
    data.brand = brand;
    data.material = material;
    data.colorHex = osc::openspool::normalizeHex(hex);
    data.colorName = name;
    pickType({}, typeFor(material));
    if (data.type == material)
        data.material.clear(); // the type says it, saves bytes
    materialType = materialTypeFor(material);
}

void Filament::pickSpool(const filaments::Table &table, const osc::spoolman::Spool &spool)
{
    const std::string brand = osc::trimmed(spool.vendor), product = osc::trimmed(spool.material);
    const std::string hex = colorOf(spool);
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
            color = -1;
        }
    }
    const osc::spoolman::Values &v = spool.values;
    if (v.extruderTemp > 0 && v.extruderTemp <= osc::openspool::MaxTemp) {
        data.minTemp = data.maxTemp = v.extruderTemp;
        typicalTemps = false;
    }
    if (v.weight >= 0.5 && v.weight < 100000)
        data.weight = std::to_string(std::lround(v.weight));
    if (v.diameter >= 0.005 && v.diameter < 100)
        data.diameter = diameterText(static_cast<int>(std::lround(v.diameter * 100)));
}

void Filament::pickType(const filaments::Table &table, const std::string &type)
{
    data.type = type;
    if (color < 0 && data.material.empty())
        materialType = materialTypeFor(type);
    const filaments::Values *values = filaments::values(table, color);
    data.minTemp = data.maxTemp = 0;
    typicalTemps = !(values && values->minTemp > 0);
    if (!typicalTemps) {
        data.minTemp = values->minTemp;
        data.maxTemp = values->maxTemp;
    } else {
        osc::openspool::defaultTemperatures(type, &data.minTemp, &data.maxTemp);
    }
}

void Filament::pickMaterialType(const filaments::Table &table, const std::string &type)
{
    // Only a product named like a listed type
    const std::string named = materialTypeFor(product());
    if (color < 0 && !type.empty() && !named.empty() && named != type) {
        data.material.clear();
        pickType(table, typeFor(type));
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

osc::Text typeHint(const osc::openspool::Data &data)
{
    if (data.type.empty() || data.material.empty() || osc::openspool::typeFitsMaterial(data.type, data.material))
        return {};
    return OSC_TR("filamentcheck", "The filament type %1 does not fit the material %2.").arg(data.type).arg(data.material);
}

osc::Text sizeText(const osc::Bytes &ndefMessage)
{
    const int size = static_cast<int>(osc::ndef::wrapTlv(ndefMessage).size());
    std::string fits;
    const auto add = [&fits](const char *name) { fits += (fits.empty() ? "" : ", ") + std::string(name); };
    for (const auto &[name, capacity] : {std::pair{"NTAG213", 144}, std::pair{"NTAG215", 496}, std::pair{"NTAG216", 872}}) {
        if (size <= capacity)
            add(name);
    }
    // Terminator TLV is optional on MIFARE Classic
    for (const auto &[name, blocks] : {std::pair{"MIFARE Classic 1K", 64}, std::pair{"MIFARE Classic 4K", 256}}) {
        if (size - 1 <= osc::mfc::ndefLayout(blocks).capacity)
            add(name);
    }
    if (fits.empty())
        return OSC_TR("OpenSpoolTab", "%1 bytes on the tag: too large for every NTAG.").arg(size);
    return OSC_TR("OpenSpoolTab", "%1 bytes on the tag, fits %2.").arg(size).arg(fits);
}

std::string materialTypeFor(const std::string &material)
{
    const std::string wanted = filaments::fold(osc::trimmed(material));
    for (const osc::opt::Item &item : openprinttag::shipped().items("material_type")) {
        if (filaments::fold(item.name) == wanted)
            return item.name;
    }
    return {};
}

osc::opt::Request openPrintTagRequest(const Filament &filament, const filaments::Table &table,
                                      osc::TagProtection protection)
{
    const osc::openspool::Data &d = filament.data;
    osc::opt::Request r;
    r.clear = true;
    r.protection = protection;
    const auto text = [&r](const char *field, const std::string &value) {
        if (!value.empty())
            r.main[field] = osc::opt::textValue(value);
    };
    const auto number = [&r](const char *field, double value) {
        if (value > 0)
            r.main[field] = osc::opt::numberValue(value);
    };
    text("material_class", "FFF");
    text("brand_name", d.brand);
    text("material_name", d.colorName);
    text("material_type", filament.materialType);
    text("primary_color", d.colorHex.empty() ? std::string() : '#' + d.colorHex);
    double diameter = 0;
    osc::toDouble(d.diameter, &diameter);
    number("filament_diameter", diameter);
    const int weight = osc::toInt(d.weight);
    number("nominal_netto_full_weight", weight);
    if (!filament.typicalTemps) {
        number("min_print_temperature", d.minTemp);
        number("max_print_temperature", d.maxTemp);
    }
    const filaments::Values *v = filaments::values(table, filament.color);
    if (!v)
        return r;
    number("min_bed_temperature", v->minBed);
    number("max_bed_temperature", v->maxBed);
    number("density", v->density / 10000.0);
    for (int i = 0; i < filaments::Values::MaxWeights; ++i) {
        if (weight > 0 && v->weights[i] == weight)
            number("empty_container_weight", v->spools[i] / 10.0);
    }
    return r;
}

osc::Text openPrintTagSize(const osc::opt::Request &request)
{
    const osc::opt::Spec &spec = openprinttag::shipped();
    std::vector<osc::opt::Entry> entries;
    std::vector<osc::Text> errors;
    osc::opt::apply(spec, osc::opt::Region::Main, request.main, {}, &entries, &errors);
    const int size = static_cast<int>(osc::opt::encodeSection(entries, true).size());
    osc::Text room;
    for (const auto &[chip, usable] : {std::pair{"ICODE SLIX2", 316}, std::pair{"ST25DV04KC", 512},
                                       std::pair{"ICODE SLIX", 112}}) {
        osc::Text error;
        const int capacity =
            osc::opt::parseTag(osc::opt::initialize(osc::opt::layoutFor(usable, 4, true), &error)).main.size;
        const osc::Text one = (size <= capacity ? OSC_TR("OpenPrintTagTab", "%1 (%2)")
                                                : OSC_TR("OpenPrintTagTab", "%1 (%2, too small)"))
                                  .arg(chip)
                                  .arg(capacity);
        room = room.isEmpty() ? one : osc::Text("", "%1, %2").arg(room).arg(one);
    }
    return OSC_TR("OpenPrintTagTab", "Main section: %1 bytes. Room on a new tag: %2. On a tag that holds "
                                     "OpenPrintTag already, the room it has counts.")
        .arg(size)
        .arg(room);
}

} // namespace osd

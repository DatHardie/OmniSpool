#include "OsdFilament.h"

#include <algorithm>
#include <utility>

namespace osd {

namespace {

// The only value of a list, else empty
template <size_t N> int single(const uint16_t (&values)[N])
{
    return values[0] != 0 && (N == 1 || values[1] == 0) ? values[0] : 0;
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
}

void Filament::pickType(const filaments::Table &table, const std::string &type)
{
    data.type = type;
    const filaments::Values *values = filaments::values(table, color);
    data.minTemp = data.maxTemp = 0;
    if (values && values->minTemp > 0) {
        data.minTemp = values->minTemp;
        data.maxTemp = values->maxTemp;
    } else {
        osc::openspool::defaultTemperatures(type, &data.minTemp, &data.maxTemp);
    }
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

} // namespace osd

#ifndef OSC_SPOOLMANJSON_H
#define OSC_SPOOLMANJSON_H

#include "OscSpoolman.h"
#include "OscStrings.h"

#include <cmath>
#include <limits>

// Spools and filaments from any JSON tree
// Value kinds: isAbsent() (missing, null), isObject(), isArray()
// Also isString(), isNumber(), isBool()
// Reads: at(key), text(), number(), boolean()
// each(function): stops at false
namespace osc::spoolman::json {

// Positive integer id, otherwise 0
template <typename Value>
int positiveId(const Value &value)
{
    if (!value.isNumber())
        return 0;
    const double id = value.number();
    return id > 0 && id <= std::numeric_limits<int>::max() && id == std::floor(id) ? static_cast<int>(id) : 0;
}

// Missing or null is empty; other types fail
template <typename Value>
bool optionalText(const Value &value, std::string *out)
{
    *out = value.isString() ? value.text() : std::string();
    return value.isString() || value.isAbsent();
}

// To the second; no date is empty
inline std::string dateTime(const std::string &text)
{
    constexpr char Shape[] = "0000-00-00T00:00:00";
    constexpr std::size_t Size = sizeof Shape - 1;
    if (text.size() < Size)
        return {};
    for (std::size_t i = 0; i < Size; ++i) {
        if (Shape[i] == '0' ? text[i] < '0' || text[i] > '9' : text[i] != Shape[i])
            return {};
    }
    const int month = toInt(text.substr(5, 2)), day = toInt(text.substr(8, 2));
    return month >= 1 && month <= 12 && day >= 1 && day <= 31 ? text.substr(0, Size) + 'Z' : std::string();
}

// Anything but a positive number is 0
template <typename Value>
double positive(const Value &value)
{
    return value.isNumber() && value.number() > 0 ? value.number() : 0;
}

// 0: a refill without a reel
template <typename Value>
std::optional<double> emptyWeight(const Value &owner, const char *key)
{
    const Value weight = owner.at(key);
    return weight.isNumber() && weight.number() >= 0 ? std::optional(weight.number()) : std::nullopt;
}

template <typename Value>
Values readValues(const Value &filament)
{
    Values v{positiveId(filament.at("settings_extruder_temp")), positive(filament.at("weight")),
             positive(filament.at("diameter")), positiveId(filament.at("settings_bed_temp")),
             positive(filament.at("density")), emptyWeight(filament, "spool_weight")};
    // As Spoolman does when it weighs
    if (const Value vendor = filament.at("vendor"); !v.emptySpool && vendor.isObject())
        v.emptySpool = emptyWeight(vendor, "empty_spool_weight");
    return v;
}

template <typename Value>
bool readVendor(const Value &vendor, std::string *out)
{
    out->clear();
    return vendor.isAbsent() || (vendor.isObject() && optionalText(vendor.at("name"), out));
}

template <typename Value>
bool readTags(const Value &tags, std::vector<std::string> *out)
{
    out->clear();
    if (!tags.isArray())
        return tags.isAbsent();
    return tags.each([out](const Value &tag) {
        const bool good = tag.isObject() && tag.at("uid").isString();
        if (good)
            out->push_back(tag.at("uid").text());
        return good;
    });
}

// One color, else the multi-color list
template <typename Value>
bool readColor(const Value &filament, std::string *color)
{
    std::string several;
    if (!optionalText(filament.at("color_hex"), color) || !optionalText(filament.at("multi_color_hexes"), &several))
        return false;
    if (color->empty())
        *color = several;
    return true;
}

template <typename Value>
bool readFilament(const Value &value, Filament *filament)
{
    if (!value.isObject())
        return false;
    filament->id = positiveId(value.at("id"));
    filament->values = readValues(value);
    const Value vendor = value.at("vendor");
    filament->vendorId = vendor.isObject() ? positiveId(vendor.at("id")) : 0;
    optionalText(value.at("external_id"), &filament->externalId);
    return filament->id != 0 && optionalText(value.at("name"), &filament->name)
        && optionalText(value.at("material"), &filament->material) && readColor(value, &filament->colorHex)
        && readVendor(vendor, &filament->vendor) && readTags(value.at("tags"), &filament->tags);
}

// Entry of SpoolmanDB; odd values are left out
template <typename Value>
bool readCatalog(const Value &value, Filament *filament)
{
    if (!value.isObject())
        return false;
    optionalText(value.at("id"), &filament->externalId);
    optionalText(value.at("manufacturer"), &filament->vendor);
    optionalText(value.at("name"), &filament->name);
    optionalText(value.at("material"), &filament->material);
    filament->values = {positiveId(value.at("extruder_temp")), positive(value.at("weight")),
                        positive(value.at("diameter")), positiveId(value.at("bed_temp")),
                        positive(value.at("density")), emptyWeight(value, "spool_weight")};
    const auto hex = [](const Value &color) {
        return color.isString() ? openspool::normalizeHex(color.text()) : std::string();
    };
    filament->colorHex = hex(value.at("color_hex"));
    std::string several, direction;
    if (const Value colors = value.at("color_hexes"); colors.isArray()) {
        colors.each([&](const Value &color) {
            const std::string one = hex(color);
            several += (several.empty() || one.empty() ? "" : ",") + one;
            return true;
        });
    }
    // Spoolman takes several only with a direction
    optionalText(value.at("multi_color_direction"), &direction);
    if (several.find(',') != std::string::npos && !direction.empty()) {
        filament->colorHex = several;
        filament->colorDirection = direction;
    }
    return true;
}

template <typename Value>
bool readSpool(const Value &value, Spool *spool)
{
    if (!value.isObject())
        return false;
    spool->id = positiveId(value.at("id"));
    if (spool->id == 0)
        return false;
    const Value filament = value.at("filament");
    if (!filament.isAbsent()) {
        if (!filament.isObject())
            return false;
        spool->filamentId = positiveId(filament.at("id"));
        spool->values = readValues(filament);
        if (!optionalText(filament.at("name"), &spool->filament)
            || !optionalText(filament.at("material"), &spool->material) || !readColor(filament, &spool->colorHex)
            || !readVendor(filament.at("vendor"), &spool->vendor))
            return false;
    }
    const Value remaining = value.at("remaining_weight"), archived = value.at("archived");
    if ((!remaining.isNumber() && !remaining.isAbsent()) || (!archived.isBool() && !archived.isAbsent()))
        return false;
    if (remaining.isNumber())
        spool->remainingWeight = remaining.number();
    // Of this spool, else of its filament
    const double initial = positive(value.at("initial_weight"));
    spool->fullWeight = initial > 0 ? initial : spool->values.weight;
    spool->weightOfFilament = initial <= 0 && spool->fullWeight > 0;
    if (const std::optional<double> empty = emptyWeight(value, "spool_weight"))
        spool->values.emptySpool = empty;
    spool->archived = archived.isBool() && archived.boolean();
    // Odd ones do not cost the list
    optionalText(value.at("location"), &spool->location);
    const Value used = value.at("last_used");
    spool->lastUsed = used.isString() ? dateTime(used.text()) : std::string();
    return readTags(value.at("tags"), &spool->tags);
}

// Reply to /tag/scan: at most one owner
template <typename Value>
bool readScan(const Value &value, std::vector<Spool> *spools, std::vector<Filament> *filaments)
{
    spools->clear();
    filaments->clear();
    if (!value.isObject() || !value.at("uid").isString())
        return false;
    const Value spool = value.at("spool"), filament = value.at("filament");
    // An owner comes with its data
    if (spool.isAbsent() != value.at("matched_spool_id").isAbsent()
        || filament.isAbsent() != value.at("matched_filament_id").isAbsent())
        return false;
    if (!spool.isAbsent()) {
        spools->emplace_back();
        if (!readSpool(spool, &spools->back()))
            return false;
    }
    if (filament.isAbsent())
        return true;
    filaments->emplace_back();
    return readFilament(filament, &filaments->back());
}

// Spools or filaments; empty if one is wrong
template <typename Value, typename Entry>
bool readList(const Value &list, bool (*read)(const Value &, Entry *), std::vector<Entry> *out)
{
    out->clear();
    const bool good = list.isArray() && list.each([read, out](const Value &value) {
        out->emplace_back();
        return read(value, &out->back());
    });
    if (!good)
        out->clear();
    return good;
}

} // namespace osc::spoolman::json

#endif // OSC_SPOOLMANJSON_H

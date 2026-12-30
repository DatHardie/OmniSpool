#include "OscOpenSpool.h"

#include "OscMfc.h"
#include "OscNdef.h"
#include "OscNtag.h"
#include "OscStrings.h"

#include <algorithm>
#include <cstdint>
#include <utility>

namespace osc::openspool {

namespace {

const char MimeJson[] = "application/json";

// spuder/OpenSpool @c060a06 pn532_rfid-solo.yaml, pretty_json
constexpr size_t FirmwareMaxJson = 1024;

// Bambu Studio, PrintConfig.cpp "filament_type" (master, 2026-12-03)
const char *const BambuTypes[] = {
    "PLA",    "ABS",    "ASA",     "ASA-CF", "PETG",    "PCTG",   "TPU",    "TPU-AMS", "PC",
    "PA",     "PA-CF",  "PA-GF",   "PA6-CF", "PLA-CF",  "PET-CF", "PETG-CF", "PVA",   "HIPS",
    "PLA-AERO", "PPS",  "PPS-CF",  "PPA-CF", "PPA-GF",  "ABS-GF", "ASA-AERO", "PE",   "PP",
    "EVA",    "PHA",    "BVOH",    "PE-CF",  "PP-CF",   "PP-GF"};

// Nozzle range of the Bambu base profiles (resources/profiles/BBL/filament)
const std::pair<const char *, std::pair<int, int>> BambuTemperatures[] = {
    {"PLA", {190, 240}},  {"ABS", {240, 280}}, {"ASA", {240, 280}}, {"TPU", {200, 250}},
    {"PA", {260, 300}},   {"PC", {260, 290}},  {"PETG", {220, 260}}, {"PVA", {190, 240}},
    {"HIPS", {220, 270}}, {"PP", {220, 250}},  {"PPS", {300, 340}}, {"PCTG", {220, 260}}};

bool isType(const std::string &name)
{
    return std::find(std::begin(BambuTypes), std::end(BambuTypes), name) != std::end(BambuTypes);
}

bool isDigit(char c)
{
    return c >= '0' && c <= '9';
}

std::string stripDigits(std::string s)
{
    while (!s.empty() && isDigit(s.back()))
        s.pop_back();
    return s;
}

// QString::section(u'-', 0, 0)
std::string firstSection(const std::string &s)
{
    return s.substr(0, s.find('-'));
}

// PA6-CF -> PA, TPU-AMS -> TPU
std::string family(const std::string &type)
{
    return stripDigits(firstSection(upperAscii(trimmed(type))));
}

// ^(CF|GF)\d*$ -> "CF" or "GF", else empty
std::string fiberOf(const std::string &w)
{
    if (w.size() < 2 || (w.compare(0, 2, "CF") != 0 && w.compare(0, 2, "GF") != 0))
        return {};
    for (size_t i = 2; i < w.size(); ++i) {
        if (!isDigit(w[i]))
            return {};
    }
    return w.substr(0, 2);
}

bool positiveWholeNumber(const std::string &text)
{
    bool ok = false;
    const int value = toInt(trimmed(text), &ok);
    return ok && value > 0;
}

// String trimmed, number as the caller wrote it
std::string fieldText(const JsonValue &v)
{
    if (v.kind == JsonValue::Kind::String)
        return trimmed(v.text);
    if (v.kind == JsonValue::Kind::Number)
        return v.text;
    return {};
}

} // namespace

const std::vector<std::string> &filamentTypes()
{
    static const std::vector<std::string> types(std::begin(BambuTypes), std::end(BambuTypes));
    return types;
}

std::string typeForMaterial(const std::string &material)
{
    const std::string name = upperAscii(trimmed(material));
    if (isType(name))
        return name;
    // Words, e.g. PLA+WOOD, "Silk PLA", PA12-CF15
    std::vector<std::string> list;
    std::string fiber;
    for (const std::string &w : upperWords(name)) {
        const std::string f = fiberOf(w);
        if (f.empty())
            list.push_back(w);
        else if (fiber.empty())
            fiber = "-" + f;
    }
    std::string found;
    for (size_t i = 0; i < list.size(); ++i) {
        const std::string &w = list[i];
        // Variant word first: PLA AERO, TPU AMS
        std::vector<std::string> candidates;
        if (i + 1 < list.size())
            candidates.push_back(w + "-" + list[i + 1]);
        candidates.push_back(w + fiber);
        candidates.push_back(stripDigits(w) + fiber);
        candidates.push_back(w);
        candidates.push_back(stripDigits(w));
        for (const std::string &c : candidates) {
            if (c.empty() || c[0] == '-' || !isType(c))
                continue;
            if (found.empty())
                found = c;
            else if (family(found) != family(c))
                return {}; // blend, e.g. PC+ABS
            break;
        }
    }
    return found;
}

bool typeFitsMaterial(const std::string &type, const std::string &material)
{
    const std::string expected = typeForMaterial(material);
    if (expected.empty() || trimmed(type).empty())
        return true; // nothing to compare
    return family(type) == family(expected);
}

Text typeHint(const std::string &type, const std::string &material)
{
    if (typeFitsMaterial(type, material))
        return {};
    //: %1 = filament type, %2 = material
    return OSC_TR("filamentcheck", "The filament type %1 does not fit the material %2.").arg(type).arg(material);
}

#if OSC_FEATURE_PC_EXTRAS
std::string materialForType(const std::string &type, const std::vector<std::string> &materials)
{
    const std::string wanted = upperAscii(trimmed(type));
    if (wanted.empty())
        return {};
    // Same name, exact type, then same family
    for (const std::string &m : materials) {
        if (upperAscii(trimmed(m)) == wanted)
            return m;
    }
    for (const std::string &m : materials) {
        if (typeForMaterial(m) == wanted)
            return m;
    }
    for (const std::string &m : materials) {
        if (!typeForMaterial(m).empty() && typeFitsMaterial(wanted, m))
            return m;
    }
    return {};
}
#endif // OSC_FEATURE_PC_EXTRAS

bool defaultTemperatures(const std::string &type, int *minTemp, int *maxTemp)
{
    // Variants (-CF, -GF, -AERO, -AMS): base type
    const std::string upper = upperAscii(trimmed(type));
    for (const std::string &key : {upper, stripDigits(firstSection(upper))}) {
        for (const auto &[name, range] : BambuTemperatures) {
            if (key == name) {
                *minTemp = range.first;
                *maxTemp = range.second;
                return true;
            }
        }
    }
    return false;
}

bool fillTemperatures(const std::string &type, int *minTemp, int *maxTemp)
{
    if (*minTemp > 0)
        return false;
    *minTemp = *maxTemp = 0;
    defaultTemperatures(type, minTemp, maxTemp);
    return true;
}

std::string normalizeHex(const std::string &text)
{
    std::string hex = upperAscii(trimmed(text));
    if (!hex.empty() && hex[0] == '#')
        hex.erase(0, 1);
    if (hex.size() != 6 && hex.size() != 8)
        return {};
    for (const char c : hex) {
        if (!isDigit(c) && (c < 'A' || c > 'F'))
            return {};
    }
    return hex;
}

Text colorError(const std::string &hex)
{
    // Spec: 6 digits; U1 misreads 8
    if (normalizeHex(hex).size() == 6)
        return {};
    return OSC_TR("openspool", "Color code must have 6 hex digits (RRGGBB, e.g. FF8800).");
}

std::vector<Text> validate(const Data &d)
{
    std::vector<Text> errors;
    if (trimmed(d.brand).empty())
        errors.push_back(OSC_TR("openspool", "Brand is missing."));
    if (trimmed(d.type).empty())
        errors.push_back(OSC_TR("openspool", "Filament type is missing."));
    if (const Text error = colorError(d.colorHex); !error.isEmpty())
        errors.push_back(error);
    if (d.minTemp <= 0 || d.maxTemp <= 0 || d.minTemp > d.maxTemp || d.maxTemp > MaxTemp)
        errors.push_back(OSC_TR("openspool", "Enter both nozzle temperatures, the lower one first, at most %1 °C.")
                             .arg(MaxTemp));
    if (!trimmed(d.weight).empty() && !positiveWholeNumber(d.weight))
        errors.push_back(OSC_TR("openspool", "Weight must be a positive whole number (grams)."));
    double diameter = 0;
    if (!trimmed(d.diameter).empty() && !(toDouble(d.diameter, &diameter) && diameter > 0))
        errors.push_back(OSC_TR("openspool", "Diameter must be a positive number (mm)."));
    return errors;
}

std::vector<std::pair<std::string, std::string>> jsonMembers(const Data &d)
{
    // Values as strings, as in the spec's example
    const std::string hex = normalizeHex(d.colorHex);
    std::vector<std::pair<std::string, std::string>> m{
        {"protocol", "openspool"},
        {"version", "1.0"},
        {"type", trimmed(d.type)},
        // Invalid input stays visible in the preview
        {"color_hex", hex.empty() ? trimmed(d.colorHex) : hex},
        {"brand", trimmed(d.brand)},
        {"min_temp", std::to_string(d.minTemp)},
        {"max_temp", std::to_string(d.maxTemp)}};
    const auto put = [&m](const char *key, const std::string &value) {
        if (!trimmed(value).empty())
            m.emplace_back(key, trimmed(value));
    };
    put("color_name", d.colorName);
    put("material", d.material);
    put("weight", d.weight);
    put("diameter", d.diameter);
    put("note", d.note);
    return m;
}

std::string toJson(const Data &d)
{
#if OSC_FEATURE_PC_EXTRAS
    JsonObject all;
    for (const auto &[key, value] : jsonMembers(d))
        all.emplace_back(key, jsonString(value));
    for (const auto &[key, json] : d.others)
        all.emplace_back(key, JsonValue{JsonValue::Kind::Number, json}); // as it stands
    return compactJson(all);
#else
    return jsonText(jsonMembers(d));
#endif
}

Bytes toNdefMessage(const Data &d)
{
    return ndef::encodeMessage({{ndef::TnfMimeMedia, MimeJson, toJson(d)}});
}

// ArduinoJson 7: CRLF, two spaces per level
std::size_t indentedSize(const std::string &json)
{
    std::size_t size = json.size();
    std::size_t depth = 0;
    bool inText = false;
    const auto newLine = [&size, &depth] { size += 2 + 2 * depth; };
    for (std::size_t i = 0; i < json.size(); ++i) {
        const char c = json[i];
        const char following = i + 1 < json.size() ? json[i + 1] : '\0';
        if (inText) {
            if (c == '\\')
                ++i;
            else if (c == '"')
                inText = false;
        } else if (c == '"') {
            inText = true;
        } else if (c == ':') {
            ++size;
        } else if (c == ',') {
            newLine();
        } else if (c == '{' || c == '[') {
            if (following == '}' || following == ']') {
                ++i; // empty: no line break
                continue;
            }
            ++depth;
            newLine();
        } else if ((c == '}' || c == ']') && depth > 0) {
            --depth;
            newLine();
        }
    }
    return size;
}

Text sizeText(const Bytes &ndefMessage)
{
    const size_t size = ndef::wrapTlv(ndefMessage).size();
    std::string small;
    const auto add = [&small](const char *name) { small += (small.empty() ? "" : ", ") + std::string(name); };
    // NTAG213: too small for most; the check says
    for (const char *type : {"NTAG215", "NTAG216"}) {
        if (size > size_t(std::uint8_t(ntag::defaultCc(type)[2])) * 8)
            add(type);
    }
    for (const auto &[name, blocks] : {std::pair{"MIFARE Classic 1K", 64}, std::pair{"MIFARE Classic 4K", 256}}) {
        if (mfc::tlv(ndefMessage, mfc::ndefLayout(blocks).capacity, nullptr).empty())
            add(name);
    }
    if (small.empty())
        return {};
    //: %1 = list of tag types
    const Text text = OSC_TR("OpenSpoolTab", "Too much data for %1.").arg(small);
    bool ok = false;
    const std::vector<ndef::Record> records = ndef::decodeMessage(ndefMessage, &ok);
    if (records.empty() || indentedSize(records.front().payload) <= FirmwareMaxJson)
        return text;
    return Text("", "%1\n%2").arg(text).arg(
        OSC_TR("OpenSpoolTab", "Too much data for readers with OpenSpool's own firmware."));
}

#if OSC_FEATURE_PC_EXTRAS
bool sameFilament(const Data &a, const Data &b, bool fillsIn)
{
    const auto fits = [fillsIn](const std::string &x, const std::string &y) {
        return x == y || (fillsIn && (x.empty() || y.empty()));
    };
    const auto code = [](const std::string &text) {
        const std::string hex = normalizeHex(text);
        return hex.size() == 8 && hex.substr(6) == "FF" ? hex.substr(0, 6) : hex;
    };
    return a.brand == b.brand && a.type == b.type && code(a.colorHex) == code(b.colorHex) && fits(a.material, b.material)
        && fits(a.colorName, b.colorName);
}

namespace {

bool isOwnKey(const std::string &key)
{
    for (const char *own : {"protocol", "version", "type", "brand", "color_hex", "min_temp", "max_temp", "color_name",
                            "material", "weight", "diameter", "note"}) {
        if (key == own)
            return true;
    }
    return false;
}

} // namespace
#endif

bool fromJson(const JsonObject &json, Data *d, Text *error)
{
    const JsonValue protocol = jsonValue(json, "protocol");
    if (protocol.kind != JsonValue::Kind::String || protocol.text != "openspool") {
        *error = OSC_TR("openspool", "This is not an OpenSpool tag.");
        return false;
    }
    Data out;
    out.type = fieldText(jsonValue(json, "type"));
    out.brand = fieldText(jsonValue(json, "brand"));
    out.colorHex = normalizeHex(fieldText(jsonValue(json, "color_hex")));
    out.minTemp = toInt(fieldText(jsonValue(json, "min_temp")));
    out.maxTemp = toInt(fieldText(jsonValue(json, "max_temp")));
    out.colorName = fieldText(jsonValue(json, "color_name"));
    out.material = fieldText(jsonValue(json, "material"));
    out.weight = fieldText(jsonValue(json, "weight"));
    out.diameter = fieldText(jsonValue(json, "diameter"));
    out.note = fieldText(jsonValue(json, "note"));
#if OSC_FEATURE_PC_EXTRAS
    for (const auto &[key, value] : json) {
        if (isOwnKey(key) || (value.kind != JsonValue::Kind::String && value.text.empty()))
            continue;
        out.others.emplace_back(key, value.kind == JsonValue::Kind::String ? jsonQuoted(value.text) : value.text);
    }
#endif
    *d = out;
    return true;
}

bool hasForeignRecords(const Bytes &message)
{
    bool ok = false;
    const std::vector<ndef::Record> records = ndef::decodeMessage(message, &ok);
    if (!ok)
        return false;
    for (const ndef::Record &r : records) {
        if (r.tnf != ndef::TnfMimeMedia || r.type != MimeJson)
            return true;
    }
    return false;
}

bool fromNdefMessage(const Bytes &message, const JsonParser &parse, Data *d, Text *error)
{
    bool ok = false;
    const std::vector<ndef::Record> records = ndef::decodeMessage(message, &ok);
    if (!ok) {
        *error = OSC_TR("openspool", "The OpenSpool data on the tag is damaged.");
        return false;
    }
    for (const ndef::Record &r : records) {
        if (r.tnf != ndef::TnfMimeMedia || r.type != MimeJson)
            continue;
        JsonObject object;
        if (!parse || !parse(r.payload, &object)) {
            *error = OSC_TR("openspool", "The OpenSpool data on the tag is damaged.");
            return false;
        }
        return fromJson(object, d, error);
    }
    *error = OSC_TR("openspool", "This is not an OpenSpool tag.");
    return false;
}

} // namespace osc::openspool

#include "OscOpenPrintTag.h"

#include "OscCbor.h"
#include "OscOpenSpool.h"
#include "OscStrings.h"
#include "OscType5.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <iterator>
#include <map>
#include <utility>

namespace osc::opt {

namespace {

using cbor::integer;

// The key must not be a number
std::string lowerHex(const Bytes &bytes)
{
    std::string text = toHex(bytes);
    for (char &c : text) {
        if (c >= 'A' && c <= 'F')
            c = static_cast<char>(c + 32);
    }
    return text;
}

// utils/fields.py CompactFloat: shortest within 0.001
Bytes encodeNumber(double value)
{
    if (value == std::floor(value) && std::abs(value) < 9.2e18)
        return integer(static_cast<long long>(value));
    const float single = static_cast<float>(value);
    if (std::abs(value - cbor::nearestHalf(single)) < 0.001)
        return cbor::half(single);
    if (std::abs(value - static_cast<double>(single)) < 0.001)
        return cbor::single(single);
    return cbor::real(value);
}

// utils/fields.py CompactFloat.decode
Value decodeNumber(const cbor::Value &v)
{
    if (v.kind == cbor::Value::Kind::Integer)
        return integerValue(v.integer);
    if (v.kind != cbor::Value::Kind::Double || !std::isfinite(v.number))
        return {};
    const double d = v.number;
    if (d == std::floor(d))
        return numberValue(d);
    // Python round(): exact value, ties to even
    const double p = d * 1000;
    double q = std::nearbyint(p);
    // Rounding error of p; newlib's fma() is inexact
    const double c = d * 134217729; // 2^27 + 1: splits d
    const double high = c - (c - d);
    const double e = high * 1000 - p + (d - high) * 1000;
    if (std::abs(p - q) == 0.5 && e != 0)
        q = e > 0 ? std::ceil(p) : std::floor(p);
    return numberValue(q / 1000);
}

// Exactly one CBOR item
bool oneItem(const Bytes &raw)
{
    return !raw.empty() && cbor::itemLength(raw, 0) == raw.size();
}

bool keyLess(const Entry &a, const Entry &b)
{
    if (a.key.size() != b.key.size())
        return a.key.size() < b.key.size();
    return std::memcmp(a.key.data(), b.key.data(), a.key.size()) < 0;
}

// Integer from JSON, tolerant to integral strings
bool toInteger(const Value &v, long long *out)
{
    if (v.isNumber()) {
        const double d = v.toDouble();
        if (!std::isfinite(d) || d != std::floor(d) || std::abs(d) > 9.0e15)
            return false;
        *out = static_cast<long long>(d);
        return true;
    }
    return v.kind == Value::Kind::Text && toLongLong(trimmed(v.text), out);
}

bool toNumber(const Value &v, double *out)
{
    if (!v.isNumber())
        return v.kind == Value::Kind::Text && osc::toDouble(v.text, out);
    *out = v.toDouble();
    return std::isfinite(*out);
}

// Enum item by name or number
bool enumKey(const Spec &spec, const Field &f, const Value &v, long long *key, Text *error)
{
    if (v.kind == Value::Kind::Text) {
        const std::string name = trimmed(v.text);
        const std::vector<Item> &items = spec.items(f.enumName);
        auto it = std::find_if(items.begin(), items.end(), [&name](const Item &i) { return i.name == name; });
        if (it == items.end()) {
            const std::string upper = upperAscii(name);
            it = std::find_if(items.begin(), items.end(),
                              [&upper](const Item &i) { return upperAscii(i.name) == upper; });
        }
        if (it != items.end()) {
            *key = it->key;
            return true;
        }
    } else if (toInteger(v, key) && *key >= 0 && *key <= 65535) {
        return true; // unknown items: 3.1
    }
    //: %1 = field, %2 = value
    const Text text = OSC_TR("opt", "%1: unknown value %2.");
    *error = Text(text).arg(f.name).arg(valueText(v));
    return false;
}

bool inRange(const Field &f, double value, Text *error)
{
    if ((f.min && value < *f.min) || (f.max && value > *f.max)) {
        //: %1 = field, %2 = value, %3 = lowest, %4 = highest
        const Text text = OSC_TR("opt", "%1: %2 is outside %3 to %4.");
        *error = Text(text).arg(f.name).arg(numberText(value)).arg(numberText(f.min.value_or(value)))
                     .arg(numberText(f.max.value_or(value)));
        return false;
    }
    return true;
}

// 8-4-4-4-12 hex digits, maybe in braces
bool parseUuid(const std::string &text, Bytes *out)
{
    Bytes bytes;
    const bool braced = !text.empty() && text[0] == '{';
    std::size_t pos = braced ? 1 : 0;
    for (const std::size_t digits : {8, 4, 4, 4, 12}) {
        Bytes part;
        if (pos + digits > text.size() || !fromHex(std::string_view(text).substr(pos, digits), &part))
            return false;
        bytes += part;
        pos += digits;
        if (digits != 12 && (pos >= text.size() || text[pos++] != '-'))
            return false;
    }
    // Nothing may follow but the closing brace
    if (text.compare(pos, std::string::npos, braced ? "}" : "") != 0)
        return false;
    if (bytes.find_first_not_of('\0') == Bytes::npos)
        return false; // the null UUID
    *out = bytes;
    return true;
}

std::string uuidText(const Bytes &bytes)
{
    std::string text = lowerHex(bytes);
    for (const std::size_t at : {20, 16, 12, 8})
        text.insert(at, 1, '-');
    return text;
}

// One value as raw CBOR; empty on error
Bytes encodeValue(const Spec &spec, const Field &f, const Value &v, Text *error)
{
    const auto expects = [&f, error](const Text &what) {
        //: %1 = field, %2 = what it expects
        const Text text = OSC_TR("opt", "%1 expects %2.");
        *error = Text(text).arg(f.name).arg(what);
        return Bytes();
    };
    switch (f.type) {
    case Type::Int:
    case Type::Timestamp: {
        long long i = 0;
        if (!toInteger(v, &i))
            return expects(OSC_TR("opt", "a whole number"));
        return inRange(f, static_cast<double>(i), error) ? integer(i) : Bytes();
    }
    case Type::Number: {
        double d = 0;
        if (!toNumber(v, &d))
            return expects(OSC_TR("opt", "a number"));
        return inRange(f, d, error) ? encodeNumber(d) : Bytes();
    }
    case Type::String:
        // Invalid UTF-8 makes the whole section unreadable
        if (v.kind != Value::Kind::Text || !isUtf8(v.text))
            return expects(OSC_TR("opt", "a text"));
        if (f.maxLength > 0 && v.text.size() > static_cast<std::size_t>(f.maxLength)) {
            //: %1 = field, %2 = bytes allowed, %3 = bytes given
            const Text text = OSC_TR("opt", "%1 is too long: %3 bytes, at most %2 (umlauts count twice).");
            *error = Text(text).arg(f.name).arg(f.maxLength).arg(v.text.size());
            return {};
        }
        return cbor::head(3, v.text.size()) + v.text;
    case Type::Enum: {
        long long key = 0;
        return enumKey(spec, f, v, &key, error) ? integer(key) : Bytes();
    }
    case Type::EnumArray: {
        if (v.kind != Value::Kind::List)
            return expects(OSC_TR("opt", "a list"));
        if (f.maxLength > 0 && v.list.size() > static_cast<std::size_t>(f.maxLength)) {
            //: %1 = field, %2 = items allowed
            const Text text = OSC_TR("opt", "%1: at most %2 items.");
            *error = Text(text).arg(f.name).arg(f.maxLength);
            return {};
        }
        Bytes out(1, '\x9F'); // indefinite, like the reference
        for (const Value &item : v.list) {
            long long key = 0;
            if (!enumKey(spec, f, item, &key, error))
                return {};
            out += integer(key);
        }
        return out + '\xFF';
    }
    case Type::ColorRgba: {
        const std::string s = v.kind == Value::Kind::Text ? openspool::normalizeHex(v.text) : std::string();
        Bytes bytes;
        if (s.empty() || !fromHex(s, &bytes))
            return expects(OSC_TR("opt", "a color as #RRGGBB or #RRGGBBAA"));
        return cbor::head(2, bytes.size()) + bytes;
    }
    case Type::ColorLab: {
        double lab[3] = {0, 0, 0};
        if (v.kind != Value::Kind::List || v.list.size() != 3 || !toNumber(v.list[0], &lab[0])
            || !toNumber(v.list[1], &lab[1]) || !toNumber(v.list[2], &lab[2]))
            return expects(OSC_TR("opt", "three numbers [L*, a*, b*]"));
        // utils/schema/field_types.schema.json
        if (lab[0] < 0 || lab[0] > 100 || std::abs(lab[1]) > 150 || std::abs(lab[2]) > 150)
            return expects(OSC_TR("opt", "L* from 0 to 100, a* and b* from -150 to 150"));
        Bytes out(1, '\x83'); // definite, like the reference
        for (const double d : lab)
            out += encodeNumber(d);
        return out;
    }
    case Type::Uuid: {
        Bytes uuid;
        if (v.kind != Value::Kind::Text || !parseUuid(trimmed(v.text), &uuid))
            return expects(OSC_TR("opt", "a UUID"));
        return cbor::head(2, uuid.size()) + uuid;
    }
    case Type::Bool:
        if (v.kind != Value::Kind::Bool)
            return expects(OSC_TR("opt", "true or false"));
        return Bytes(1, v.flag ? '\xF5' : '\xF4');
    }
    return {};
}

// Missing: not valid for this field
Value decodeOne(const Spec &spec, const Field &f, const Bytes &raw)
{
    using Kind = cbor::Value::Kind;
    const cbor::Value v = cbor::decode(raw);
    const auto enumValue = [&spec, &f](const cbor::Value &item) -> Value {
        // Items 0 to 65535: nfc_data_format.md 3.1
        if (item.kind != Kind::Integer || item.integer < 0 || item.integer > 65535)
            return {};
        const Item *known = spec.item(f.enumName, static_cast<int>(item.integer));
        return known ? textValue(known->name) : integerValue(item.integer);
    };
    // All items valid, else Missing
    const auto list = [&v](const auto &decode) {
        Value out;
        for (const Bytes &item : v.items) {
            out.list.push_back(decode(cbor::decode(item)));
            if (out.list.back().kind == Value::Kind::Missing)
                return Value();
        }
        out.kind = Value::Kind::List;
        return out;
    };
    switch (f.type) {
    case Type::Int:
    case Type::Timestamp: {
        const Value n = decodeNumber(v);
        return n.isNumber() && n.toDouble() == std::floor(n.toDouble()) ? n : Value();
    }
    case Type::Number:
        return decodeNumber(v);
    case Type::String:
        return v.kind == Kind::Text ? textValue(v.data) : Value();
    case Type::Enum:
        return enumValue(v);
    case Type::EnumArray:
        return v.kind == Kind::Array ? list(enumValue) : Value();
    case Type::ColorRgba:
        return v.kind == Kind::Bytes && (v.data.size() == 3 || v.data.size() == 4)
                   ? textValue('#' + lowerHex(v.data)) : Value();
    case Type::ColorLab:
        return v.kind == Kind::Array && v.items.size() == 3 ? list(decodeNumber) : Value();
    case Type::Uuid:
        return v.kind == Kind::Bytes && v.data.size() == 16 ? textValue(uuidText(v.data)) : Value();
    case Type::Bool:
        if (v.kind == Kind::Bool) {
            Value out;
            out.kind = Value::Kind::Bool;
            out.flag = v.flag;
            return out;
        }
        return {};
    }
    return {};
}

// Only what writing accepts; the rest stays raw
Value decodeValue(const Spec &spec, const Field &f, const Bytes &raw)
{
    const Value v = decodeOne(spec, f, raw);
    Text error;
    return v.kind == Value::Kind::Missing || encodeValue(spec, f, v, &error).empty() ? Value() : v;
}

template <typename Match>
void removeEntries(std::vector<Entry> *entries, const Match &match)
{
    entries->erase(std::remove_if(entries->begin(), entries->end(), match), entries->end());
}

// Same key number or, without one, same bytes
std::function<bool(const Entry &)> sameKey(const Bytes &key)
{
    const int number = intKey(key);
    if (number < 0)
        return [key](const Entry &e) { return e.key == key; };
    return [number](const Entry &e) { return intKey(e.key) == number; };
}

// Replaces the first entry in place
void setEntry(std::vector<Entry> *entries, const Bytes &key, const Bytes &value)
{
    const auto same = sameKey(key);
    const auto first = std::find_if(entries->begin(), entries->end(), same);
    if (first == entries->end()) {
        entries->push_back({key, value});
        return;
    }
    *first = {key, value};
    entries->erase(std::remove_if(first + 1, entries->end(), same), entries->end());
}

// URI prefixes: nfcpy/ndeflib @2afb429 src/ndef/uri.py:47-54
std::string uriOf(const Bytes &payload)
{
    static const char *const prefixes[] = {
        "", "http://www.", "https://www.", "http://", "https://", "tel:", "mailto:",
        "ftp://anonymous:anonymous@", "ftp://ftp.", "ftps://", "sftp://", "smb://", "nfs://",
        "ftp://", "dav://", "news:", "telnet://", "imap:", "rtsp://", "urn:", "pop:", "sip:",
        "sips:", "tftp:", "btspp://", "btl2cap://", "btgoep://", "tcpobex://", "irdaobex://",
        "file://", "urn:epc:id:", "urn:epc:tag:", "urn:epc:pat:", "urn:epc:raw:", "urn:epc:",
        "urn:nfc:"};
    if (payload.empty())
        return {};
    const std::size_t code = static_cast<unsigned char>(payload[0]);
    return (code < std::size(prefixes) ? prefixes[code] : "") + payload.substr(1);
}

// Region stops as in utils/record.py _setup_regions
void setUpRegions(Record *r, const Bytes &payload)
{
    const Section metaSection = decodeSection(payload.substr(0, MaxRegion));
    if (metaSection.corrupt) {
        r->error = damagedText();
        return;
    }
    // Not an integer 0 to INT_MAX: outside, corrupt
    const auto number = [&metaSection](int key) -> std::optional<long long> {
        const Entry *e = metaSection.find(key);
        if (!e)
            return std::nullopt;
        const int value = intKey(e->value);
        return value < 0 ? INT_MAX : value;
    };
    // Keys 0 to 3: data/meta_fields.yaml
    const long long mainOffset = number(0).value_or(metaSection.used);
    const std::optional<long long> mainSize = number(1);
    const std::optional<long long> auxOffset = number(2);
    const std::optional<long long> auxSize = number(3);
    if (auxSize && !auxOffset) {
        r->error = damagedText();
        return;
    }
    const long long end = static_cast<long long>(payload.size());
    std::vector<long long> stops{mainOffset, end};
    if (auxOffset)
        stops.push_back(*auxOffset);
    std::sort(stops.begin(), stops.end());
    const auto area = [&stops, &payload, end](long long offset, std::optional<long long> size) {
        if (!size) {
            const auto next = std::upper_bound(stops.begin(), stops.end(), offset);
            size = next == stops.end() ? 0 : *next - offset;
        }
        Area a;
        a.present = true;
        // Out of the payload: corrupt, never written
        const bool inside = *size > 0 && offset + *size <= end;
        a.offset = static_cast<int>(std::min(offset, end));
        a.size = inside ? static_cast<int>(*size) : 0;
        if (inside)
            a.section = decodeSection(payload.substr(static_cast<std::size_t>(offset), static_cast<std::size_t>(*size)));
        else
            a.section.corrupt = true;
        return a;
    };
    r->meta = area(0, std::nullopt);
    r->main = area(mainOffset, mainSize);
    if (auxOffset)
        r->aux = area(*auxOffset, auxSize);
    // Overlapping regions: writing one ruins the other
    const bool shared = r->main.size > 0 && r->aux.size > 0 && r->main.offset < r->aux.offset + r->aux.size
                        && r->aux.offset < r->main.offset + r->main.size;
    for (Area *a : {&r->main, &r->aux}) {
        if (shared)
            a->size = 0;
        if (a->present && a->offset < metaSection.used) {
            a->size = 0;
            a->section = Section();
            a->section.corrupt = true;
        }
    }
    // Aux within the data of main: none
    if (shared && r->aux.offset >= r->main.offset && r->aux.offset < r->main.offset + r->main.section.used) {
        r->aux.section = Section();
        r->aux.section.corrupt = true;
    }
    r->found = true;
}

void addIfGreater(const Fields &fields, const char *low, const char *high, std::vector<Text> *out)
{
    const Value a = valueAt(fields, low);
    const Value b = valueAt(fields, high);
    //: %1, %3 = fields, %2, %4 = values
    const Text text = OSC_TR("opt", "%1 (%2) is greater than %3 (%4).");
    double lower = 0, upper = 0;
    if (toNumber(a, &lower) && toNumber(b, &upper) && lower > upper)
        out->push_back(Text(text).arg(low).arg(valueText(a)).arg(high).arg(valueText(b)));
}

} // namespace

Text damagedText()
{
    return OSC_TR("opt", "The OpenPrintTag data on the tag is damaged.");
}

const char *regionName(Region region)
{
    switch (region) {
    case Region::Meta:
        return "meta";
    case Region::Main:
        return "main";
    case Region::Aux:
        return "aux";
    }
    return "";
}

const Field *Spec::field(Region region, int key) const
{
    for (const Field &f : fields[static_cast<int>(region)]) {
        if (f.key == key)
            return &f;
    }
    return nullptr;
}

const Field *Spec::field(Region region, const std::string &name) const
{
    for (const Field &f : fields[static_cast<int>(region)]) {
        if (f.name == name)
            return &f;
    }
    return nullptr;
}

const std::vector<Item> &Spec::items(const std::string &enumName) const
{
    static const std::vector<Item> none;
    const auto it = enums.find(enumName);
    return it == enums.end() ? none : it->second;
}

const Item *Spec::item(const std::string &enumName, int key) const
{
    for (const Item &i : items(enumName)) {
        if (i.key == key)
            return &i;
    }
    return nullptr;
}

Value textValue(std::string text)
{
    Value v;
    v.kind = Value::Kind::Text;
    v.text = std::move(text);
    return v;
}

Value integerValue(long long value)
{
    Value v;
    v.kind = Value::Kind::Integer;
    v.integer = value;
    return v;
}

Value numberValue(double value)
{
    if (value == std::floor(value) && std::abs(value) < 9.0e18)
        return integerValue(static_cast<long long>(value));
    Value v;
    v.kind = Value::Kind::Double;
    v.number = value;
    return v;
}

std::string valueText(const Value &v)
{
    switch (v.kind) {
    case Value::Kind::Missing:
    case Value::Kind::Null:
        return "null";
    case Value::Kind::Bool:
        return v.flag ? "true" : "false";
    case Value::Kind::Integer:
        return std::to_string(v.integer);
    case Value::Kind::Double:
        return exactNumberText(v.number);
    case Value::Kind::Text:
    case Value::Kind::List:
    case Value::Kind::Other:
        break;
    }
    return v.text;
}

const Value &valueAt(const Fields &fields, const std::string &name)
{
    static const Value missing;
    const auto it = fields.find(name);
    return it == fields.end() ? missing : it->second;
}

std::string textAt(const Fields &fields, const std::string &name, const std::string &fallback)
{
    const Value &v = valueAt(fields, name);
    return v.kind == Value::Kind::Text ? v.text : fallback;
}

int intKey(const Bytes &rawKey)
{
    const cbor::Value v = cbor::decode(rawKey);
    return v.kind == cbor::Value::Kind::Integer && v.integer >= 0 && v.integer <= INT_MAX
               ? static_cast<int>(v.integer) : -1;
}

const Entry *Section::find(int key) const
{
    for (const Entry &e : entries) {
        if (intKey(e.key) == key)
            return &e;
    }
    return nullptr;
}

// Padding after the map is ignored
Section decodeSection(const Bytes &region)
{
    Section damaged;
    damaged.corrupt = true;
    const cbor::MapHead head = cbor::mapHead(region, 0);
    // The whole map at once, also its end
    const std::size_t used = head.size ? cbor::itemLength(region, 0) : 0;
    if (used == 0)
        return damaged;
    Section s;
    const std::size_t end = head.indefinite ? used - 1 : used;
    for (std::size_t pos = head.size; pos < end;) {
        const std::size_t key = cbor::itemLength(region, pos);
        const std::size_t value = cbor::itemLength(region, pos + key);
        s.entries.push_back({region.substr(pos, key), region.substr(pos + key, value)});
        pos += key + value;
    }
    s.used = static_cast<int>(used);
    return s;
}

Bytes encodeSection(std::vector<Entry> entries, bool indefinite)
{
    std::stable_sort(entries.begin(), entries.end(), keyLess);
    Bytes out = indefinite ? Bytes(1, '\xBF') : cbor::head(5, entries.size());
    for (const Entry &e : entries)
        out += e.key + e.value;
    if (indefinite)
        out += '\xFF';
    return out;
}

Fields toFields(const Spec &spec, Region region, const Section &section, Fields *unknown)
{
    Fields out;
    for (const Entry &e : section.entries) {
        const int key = intKey(e.key);
        const Field *f = key < 0 ? nullptr : spec.field(region, key);
        Value v = f ? decodeValue(spec, *f, e.value) : Value();
        // Unknown or invalid: kept as found
        if (v.kind == Value::Kind::Missing || !out.emplace(f->name, std::move(v)).second)
            (*unknown)[lowerHex(e.key)] = textValue(lowerHex(e.value));
    }
    return out;
}

bool apply(const Spec &spec, Region region, const Fields &fields, const Fields &unknown,
           std::vector<Entry> *entries, std::vector<Text> *errors)
{
    const std::size_t before = errors->size();
    for (const auto &[hexKey, given] : unknown) {
        //: %1 = region, %2 = key in hex
        const Text where = OSC_TR("opt", "unknown_fields.%1.%2");
        const auto refuse = [&, name = hexKey](const Text &text) {
            errors->push_back(Text(text).arg(Text(where).arg(regionName(region)).arg(name)));
        };
        Bytes key;
        Bytes value;
        if (!fromHex(hexKey, &key) || !oneItem(key)) {
            refuse(OSC_TR("opt", "%1: the key is not one CBOR item in hex."));
        } else if (given.kind == Value::Kind::Null) {
            removeEntries(entries, sameKey(key)); // one entry per key number
        } else if (given.kind != Value::Kind::Text || !fromHex(given.text, &value) || !oneItem(value)) {
            refuse(OSC_TR("opt", "%1: the value is not one CBOR item in hex."));
        } else {
            setEntry(entries, key, value);
        }
    }
    for (const auto &[name, given] : fields) {
        const Field *f = spec.field(region, name);
        if (!f) {
            //: %1 = region, %2 = field
            const Text text = OSC_TR("opt", "Unknown field %1.%2.");
            errors->push_back(Text(text).arg(regionName(region)).arg(name));
            continue;
        }
        const Bytes key = integer(f->key);
        if (given.kind == Value::Kind::Null) {
            removeEntries(entries, sameKey(key)); // also in a longer encoding
            continue;
        }
        Text error;
        const Bytes value = encodeValue(spec, *f, given, &error);
        if (value.empty())
            errors->push_back(error);
        else
            setEntry(entries, key, value);
    }
    return errors->size() == before;
}

// As the forms call the fields
Text withLabels(const Text &text)
{
    static const std::map<std::string, Text> labels{
        {"brand_name", OSC_TR("OptLabel", "Brand")},
        {"material_name", OSC_TR("OptLabel", "Material name")},
        {"primary_color", OSC_TR("OptLabel", "Color code")},
        {"material_class", OSC_TR("OptLabel", "Material class")},
        {"material_type", OSC_TR("OptLabel", "Material type")},
        {"tags", OSC_TR("OptLabel", "Material properties")},
        {"min_print_temperature", OSC_TR("OptLabel", "Nozzle temperature (min)")},
        {"max_print_temperature", OSC_TR("OptLabel", "Nozzle temperature (max)")},
        {"preheat_temperature", OSC_TR("OptLabel", "Preheat temperature")},
        {"min_bed_temperature", OSC_TR("OptLabel", "Bed temperature (min)")},
        {"max_bed_temperature", OSC_TR("OptLabel", "Bed temperature (max)")},
        {"density", OSC_TR("OptLabel", "Density")},
        {"filament_diameter", OSC_TR("OptLabel", "Diameter")},
        {"nominal_netto_full_weight", OSC_TR("OptLabel", "Net weight (nominal)")},
        {"actual_netto_full_weight", OSC_TR("OptLabel", "Net weight (actual)")},
        {"nominal_full_length", OSC_TR("OptLabel", "Length (nominal)")},
        {"actual_full_length", OSC_TR("OptLabel", "Length (actual)")},
        {"empty_container_weight", OSC_TR("OptLabel", "Empty spool")},
        {"gtin", OSC_TR("OptLabel", "GTIN")},
        {"manufactured_date", OSC_TR("OptLabel", "Manufactured")},
#if OSC_FEATURE_PC_EXTRAS
        {"instance_uuid", OSC_TR("OptLabel", "Spool UUID")},
        {"package_uuid", OSC_TR("OptLabel", "Package UUID")},
        {"material_uuid", OSC_TR("OptLabel", "Material UUID")},
        {"brand_uuid", OSC_TR("OptLabel", "Brand UUID")},
        {"brand_specific_instance_id", OSC_TR("OptLabel", "Spool ID of the brand")},
        {"brand_specific_package_id", OSC_TR("OptLabel", "Package ID of the brand")},
        {"brand_specific_material_id", OSC_TR("OptLabel", "Material ID of the brand")},
        {"material_abbreviation", OSC_TR("OptLabel", "Material abbreviation")},
        {"write_protection", OSC_TR("OptLabel", "Write protection")},
        {"country_of_origin", OSC_TR("OptLabel", "Country of origin")},
        {"expiration_date", OSC_TR("OptLabel", "Expiration date")},
        {"primary_color_lab", OSC_TR("OptLabel", "Color (L*a*b*)")},
        {"primary_color_ral", OSC_TR("OptLabel", "Color (RAL)")},
        {"secondary_color_0", OSC_TR("OptLabel", "Secondary color 1")},
        {"secondary_color_1", OSC_TR("OptLabel", "Secondary color 2")},
        {"secondary_color_2", OSC_TR("OptLabel", "Secondary color 3")},
        {"secondary_color_3", OSC_TR("OptLabel", "Secondary color 4")},
        {"secondary_color_4", OSC_TR("OptLabel", "Secondary color 5")},
        {"transmission_distance", OSC_TR("OptLabel", "Transmission distance (TD)")},
        {"certifications", OSC_TR("OptLabel", "Certifications")},
        {"hardness_shore_a", OSC_TR("OptLabel", "Hardness (Shore A)")},
        {"hardness_shore_d", OSC_TR("OptLabel", "Hardness (Shore D)")},
        {"min_nozzle_diameter", OSC_TR("OptLabel", "Nozzle diameter (min)")},
        {"min_chamber_temperature", OSC_TR("OptLabel", "Chamber temperature (min)")},
        {"max_chamber_temperature", OSC_TR("OptLabel", "Chamber temperature (max)")},
        {"chamber_temperature", OSC_TR("OptLabel", "Chamber temperature")},
        {"container_width", OSC_TR("OptLabel", "Spool width")},
        {"container_outer_diameter", OSC_TR("OptLabel", "Spool outer diameter")},
        {"container_inner_diameter", OSC_TR("OptLabel", "Spool inner diameter")},
        {"container_hole_diameter", OSC_TR("OptLabel", "Spool hole diameter")},
        {"viscosity_18c", OSC_TR("OptLabel", "Viscosity at 18 °C")},
        {"viscosity_25c", OSC_TR("OptLabel", "Viscosity at 25 °C")},
        {"viscosity_40c", OSC_TR("OptLabel", "Viscosity at 40 °C")},
        {"viscosity_60c", OSC_TR("OptLabel", "Viscosity at 60 °C")},
        {"container_volumetric_capacity", OSC_TR("OptLabel", "Container volume")},
        {"cure_wavelength", OSC_TR("OptLabel", "Curing wavelength")},
        {"drying_temperature", OSC_TR("OptLabel", "Drying temperature")},
        {"drying_time", OSC_TR("OptLabel", "Drying time")},
        {"workgroup", OSC_TR("OptLabel", "Workgroup")},
        {"general_purpose_range_user", OSC_TR("OptLabel", "User of the general purpose range")},
        {"last_stir_time", OSC_TR("OptLabel", "Last stirred")},
        {"storage_location", OSC_TR("OptLabel", "Storage location")},
        {"purchase_time", OSC_TR("OptLabel", "Purchased")},
        {"purchase_price", OSC_TR("OptLabel", "Purchase price")},
        {"purchase_currency", OSC_TR("OptLabel", "Purchase currency")},
#endif
        {"consumed_weight", OSC_TR("OptLabel", "Used")}};
    return text.withArgs([](const std::string &arg) {
        const auto it = labels.find(arg);
        return it == labels.end() ? Text() : it->second;
    });
}

// Impossible values, OpenSpool refuses them as well
std::vector<Text> valueErrors(const Spec &spec, Region region, const Fields &fields)
{
    static const char *const positive[] = {
        "nominal_netto_full_weight", "actual_netto_full_weight", "nominal_full_length", "actual_full_length", "density",
        "filament_diameter", "min_nozzle_diameter", "min_print_temperature", "max_print_temperature"};
    std::vector<Text> out;
    for (const auto &[name, value] : fields) {
        const Field *f = spec.field(region, name);
        double number = 0;
        if (!f || (f->type != Type::Int && f->type != Type::Number) || !toNumber(value, &number))
            continue;
        const bool above = std::find(std::begin(positive), std::end(positive), name) != std::end(positive);
        //: %1 = field
        const Text zero = OSC_TR("opt", "%1 must be greater than 0.");
        const Text negative = OSC_TR("opt", "%1 must not be negative.");
        if (number < 0 || (above && number == 0))
            out.push_back(Text(above ? zero : negative).arg(name));
    }
    for (Text &error : rangeErrors(fields, fields))
        out.push_back(std::move(error));
    return out;
}

std::vector<Text> rangeErrors(const Fields &main, const Fields &given)
{
    static const std::pair<const char *, const char *> ranges[] = {
        {"min_print_temperature", "max_print_temperature"},
        {"min_bed_temperature", "max_bed_temperature"},
        {"min_chamber_temperature", "max_chamber_temperature"}};
    std::vector<Text> out;
    for (const auto &[low, high] : ranges) {
        double number = 0;
        if (toNumber(valueAt(given, low), &number) || toNumber(valueAt(given, high), &number))
            addIfGreater(main, low, high, &out);
    }
    return out;
}

// utils/opt_check.py:71-78, all pairs in order
std::vector<Text> relationErrors(const Fields &main)
{
    static const std::vector<const char *> chains[] = {
        {"nominal_netto_full_weight", "actual_netto_full_weight"},
        {"nominal_full_length", "actual_full_length"},
        {"preheat_temperature", "min_print_temperature", "max_print_temperature"},
        {"min_bed_temperature", "max_bed_temperature"},
        {"min_chamber_temperature", "chamber_temperature", "max_chamber_temperature"},
        {"container_hole_diameter", "container_inner_diameter", "container_outer_diameter"}};
    std::vector<Text> out;
    for (const auto &chain : chains) {
        for (std::size_t i = 0; i < chain.size(); ++i) {
            for (std::size_t k = i + 1; k < chain.size(); ++k)
                addIfGreater(main, chain[i], chain[k], &out);
        }
    }
    return out;
}

std::vector<std::string> missingRecommended(const Spec &spec, const Fields &main)
{
    std::vector<std::string> out;
    for (const Field &f : spec.fields[static_cast<int>(Region::Main)]) {
        if (f.recommended && !main.count(f.name))
            out.push_back(f.name);
    }
    return out;
}

std::vector<Text> impliedTagWarnings(const Spec &spec, const Fields &main)
{
    const std::vector<Value> &tags = valueAt(main, "tags").list;
    const auto isSet = [&tags](const std::string &name) {
        return std::any_of(tags.begin(), tags.end(), [&name](const Value &v) {
            return v.kind == Value::Kind::Text && v.text == name;
        });
    };
    //: %1, %2 = material properties
    const Text text = OSC_TR("opt", "The property %1 is set, but the property %2 it implies is not.");
    std::vector<Text> out;
    for (const Item &i : spec.items("tags")) {
        if (!isSet(i.name))
            continue;
        for (const std::string &implied : i.implies) {
            if (!isSet(implied))
                out.push_back(Text(text).arg(i.name).arg(implied));
        }
    }
    return out;
}

const Area &Record::area(Region region) const
{
    return region == Region::Meta ? meta : region == Region::Main ? main : aux;
}

Record parseTag(const Bytes &data)
{
    Record r;
    const auto at = [&data](int i) {
        return i >= 0 && static_cast<std::size_t>(i) < data.size()
                   ? static_cast<int>(static_cast<unsigned char>(data[static_cast<std::size_t>(i)])) : -1;
    };
    const auto mid = [&data](int pos, long long size) {
        return data.substr(std::min(static_cast<std::size_t>(pos), data.size()), static_cast<std::size_t>(size));
    };
    if (at(0) != 0xE1) {
        r.error = at(0) == 0xE2 ? OSC_TR("opt", "OmniSpool cannot read tags of this size.")
                                : OSC_TR("opt", "The tag holds no OpenPrintTag data.");
        return r;
    }
    r.capacity = std::max(0, at(2)) * 8;
    bool found = false;
    std::size_t start = 0;
    const int length = static_cast<int>(type5::ndefMessage(data, &found, &start).size());
    if (!found) {
        r.error = OSC_TR("opt", "The tag holds no OpenPrintTag data.");
        return r;
    }
    const int message = static_cast<int>(start);
    // Records with their offsets
    int pos = message;
    const int stop = message + length;
    while (pos < stop) {
        const int head = at(pos);
        const bool isShort = head & 0x10;
        const bool hasId = head & 0x08;
        int p = pos + 1;
        const int typeLength = at(p++);
        long long payloadLength = 0;
        for (int i = 0; i < (isShort ? 1 : 4); ++i)
            payloadLength = payloadLength << 8 | std::max(0, at(p++));
        const int idLength = hasId ? at(p++) : 0;
        const int type = p;
        const int payload = p + typeLength + idLength;
        if (typeLength < 0 || idLength < 0 || payload + payloadLength > stop) {
            r.error = damagedText();
            return r;
        }
        const Bytes typeName = mid(type, typeLength);
        const int tnf = head & 0x07;
        if (tnf == 0x01 && typeName == "U" && r.uri.empty())
            r.uri = uriOf(mid(payload, payloadLength));
        if (tnf == ndef::TnfMimeMedia && typeName == MimeType) {
            if (head & 0x20) {
                r.error = OSC_TR("opt", "OmniSpool cannot read this OpenPrintTag data (split record).");
                return r;
            }
            r.preceding = pos - message;
            r.payloadStart = payload;
            r.payloadSize = static_cast<int>(payloadLength);
            setUpRegions(&r, mid(payload, payloadLength));
            return r;
        }
        if (head & 0x40)
            break;
        pos = payload + static_cast<int>(payloadLength);
    }
    r.error = OSC_TR("opt", "The tag holds no OpenPrintTag data.");
    return r;
}

std::string summary(const Spec &spec, const Bytes &data)
{
    Fields unknown;
    const Fields main = toFields(spec, Region::Main, parseTag(data).main.section, &unknown);
    std::string out;
    for (const char *key : {"material_type", "brand_name", "material_name", "primary_color"}) {
        const Value v = valueAt(main, key);
        const std::string text = v.kind == Value::Kind::Missing ? std::string() : valueText(v);
        if (!text.empty())
            out += (out.empty() ? "" : ", ") + text;
    }
    return out;
}

#if OSC_FEATURE_READ_FLOWS
namespace {

// RFC 4122 4.3, version 5
Bytes uuid5(const char *space, const Bytes &name, const Sha1 &sha1)
{
    Bytes ns;
    parseUuid(space, &ns);
    Bytes hash = slice(sha1(ns + name), 0, 16);
    if (hash.size() != 16)
        return {};
    hash[6] = char((std::uint8_t(hash[6]) & 0x0F) | 0x50);
    hash[8] = char((std::uint8_t(hash[8]) & 0x3F) | 0x80);
    return hash;
}

} // namespace

Uuids uuids(const Fields &main, const std::string &uid, const Sha1 &sha1)
{
    const auto given = [&main](const char *name, const Bytes &derived) {
        Bytes own;
        return parseUuid(trimmed(textAt(main, name)), &own) ? own : derived;
    };
    const std::string brandName = textAt(main, "brand_name");
    const Bytes brand =
        given("brand_uuid", brandName.empty() ? Bytes() : uuid5("5269dfb7-1559-440a-85be-aba5f3eff2d2", brandName, sha1));
    const std::string materialName = textAt(main, "material_name");
    const Bytes material = given("material_uuid", brand.empty() || materialName.empty()
                                                      ? Bytes()
                                                      : uuid5("616fc86d-7d99-4953-96c7-46d2836b9be9",
                                                              brand + materialName, sha1));
    const Value gtin = valueAt(main, "gtin");
    const bool hasGtin = gtin.kind == Value::Kind::Integer || gtin.kind == Value::Kind::Double;
    const Bytes package = given("package_uuid", brand.empty() || !hasGtin
                                                    ? Bytes()
                                                    : uuid5("6f7d485e-db8d-4979-904e-a231cd6602b2",
                                                            brand + std::to_string(static_cast<long long>(gtin.toDouble())),
                                                            sha1));
    // NFC-V UID with E0 first: 3.2.1
    Bytes tagUid;
    const bool uidOk = fromHex(uid, &tagUid) && tagUid.size() == 8 && std::uint8_t(tagUid[0]) == 0xE0;
    const Bytes instance =
        given("instance_uuid", uidOk ? uuid5("31062f81-b5bd-4f86-a5f8-46367e841508", tagUid, sha1) : Bytes());
    const auto text = [](const Bytes &uuid) { return uuid.empty() ? std::string() : uuidText(uuid); };
    return {text(brand), text(material), text(package), text(instance)};
}
#endif // OSC_FEATURE_READ_FLOWS

std::vector<std::pair<const char *, double>> dbFields(const DbValues &v)
{
    std::vector<std::pair<const char *, double>> out;
    for (const auto &[field, value] : std::initializer_list<std::pair<const char *, double>>{
             {"filament_diameter", v.diameter},
             {WeightField, v.weight},
             {"min_print_temperature", v.minPrint},
             {"max_print_temperature", v.maxPrint},
             {"min_bed_temperature", v.minBed},
             {"max_bed_temperature", v.maxBed},
             {"density", v.density},
             {EmptySpoolField, v.emptySpool}}) {
        if (value > 0)
            out.emplace_back(field, value);
    }
    return out;
}

double fullWeight(const Fields &main)
{
    for (const char *field : {"actual_netto_full_weight", WeightField}) {
        const Value v = valueAt(main, field);
        if (v.isNumber() && v.toDouble() > 0)
            return v.toDouble();
    }
    return 0;
}

std::optional<double> remainingWeight(const Fields &main, const Fields &aux)
{
    const double full = fullWeight(main);
    const Value used = valueAt(aux, "consumed_weight");
    if (full <= 0 || !used.isNumber() || used.toDouble() <= 0)
        return std::nullopt;
    return std::max(full - used.toDouble(), 0.0);
}

std::string materialTypeFor(const Spec &spec, const std::string &material)
{
    const std::vector<Item> &items = spec.items("material_type");
    const std::vector<std::string> &others = openspool::filamentTypes();
    const std::vector<std::string> words = upperWords(upperAscii(material));
    const auto isNumber = [](const std::string &word) {
        return std::all_of(word.begin(), word.end(), [](char c) { return c >= '0' && c <= '9'; });
    };
    std::string found;
    bool isListed = false;
    for (std::size_t i = 0; i < words.size();) {
        // Split names first: PET-G, PA 6.6
        std::size_t used = std::min<std::size_t>(3, words.size() - i);
        auto item = items.end();
        for (; used > 0 && item == items.end(); --used) {
            std::string name;
            for (std::size_t k = i; k < i + used; ++k)
                name += words[k];
            item = std::find_if(items.begin(), items.end(), [&](const Item &one) { return upperAscii(one.name) == name; });
        }
        const std::size_t at = i;
        i += used + 1;
        const bool here = item != items.end();
        // PA and PE are plastics too, not listed
        if (!here && std::find(others.begin(), others.end(), words[at]) == others.end())
            continue;
        const std::string type = here ? item->name : words[at];
        if (!found.empty() && type != found)
            return {}; // blend, e.g. PC+ABS
        // PA6/66 is no PA6
        if (here && isNumber(type.substr(type.size() - 1)) && i < words.size() && isNumber(words[i]))
            return {};
        found = type;
        isListed = here;
    }
    return isListed ? found : std::string();
}

Bytes initialize(const Layout &layout, Text *error)
{
    const int size = layout.capacity;
    if (size <= 0 || size % 8 != 0 || size / 8 > 255) {
        *error = OSC_TR("opt", "Invalid tag size %1.").arg(size);
        return {};
    }
    // CC: magic, version 1.0, free access
    const Bytes cc = "\xE1\x40";
    int message = size - 4 - 1 - 2;
    int tlvHeader = 2;
    if (message > 0xFE) {
        tlvHeader = 4;
        message -= 2;
    }
    const int preceding = static_cast<int>(ndef::encodeMessage(layout.preceding).size());
    int header = 3 + static_cast<int>(sizeof MimeType - 1);
    int payloadStart = 4 + tlvHeader + preceding + header;
    int payloadSize = message - header - preceding;
    const Text tooSmall = OSC_TR("opt", "The tag is too small for OpenPrintTag.");
    if (payloadSize <= 8) {
        *error = tooSmall;
        return {};
    }
    if (payloadSize > 255) {
        header += 3; // 4-byte payload length
        payloadStart += 3;
        payloadSize -= 3;
        if (payloadSize <= 255) {
            *error = OSC_TR("opt", "Unable to fill the NDEF message for tag size %1.").arg(size);
            return {};
        }
    }
    Bytes payload(static_cast<std::size_t>(payloadSize), '\0');
    std::vector<Entry> meta;
    int mainSize = payloadSize;
    if (layout.auxSize > 0) {
        int aux = payloadSize - layout.auxSize;
        aux -= (payloadStart + aux) % std::max(1, layout.blockSize); // blocks of the tag
        if (aux <= 0) {
            *error = tooSmall;
            return {};
        }
        meta.push_back({integer(2), integer(aux)});
        payload[static_cast<std::size_t>(aux)] = '\xA0';
        mainSize = aux;
    }
    const Bytes metaBytes = encodeSection(meta, false);
    payload.replace(0, metaBytes.size(), metaBytes);
    mainSize -= static_cast<int>(metaBytes.size());
    if (mainSize < (layout.auxSize > 0 ? 4 : 8)) {
        *error = tooSmall;
        return {};
    }
    payload[metaBytes.size()] = '\xA0';
    std::vector<ndef::Record> records = layout.preceding;
    records.push_back({ndef::TnfMimeMedia, MimeType, payload});
    const Bytes ndefMessage = ndef::encodeMessage(records);
    if (ndefMessage.size() != static_cast<std::size_t>(message)) {
        *error = OSC_TR("opt", "NDEF message size %1, expected %2.").arg(ndefMessage.size()).arg(message);
        return {};
    }
    Bytes out = cc + static_cast<char>(size / 8) + (layout.readMultiple ? '\x01' : '\0');
    out += '\x03';
    if (tlvHeader == 4)
        out += Bytes("\xFF") + static_cast<char>(message >> 8);
    out += static_cast<char>(message & 0xFF);
    out += ndefMessage + '\xFE';
    out.resize(static_cast<std::size_t>(size), '\0');
    return out;
}

Layout layoutFor(int usableBytes, int blockSize, bool readMultiple)
{
    Layout l;
    l.blockSize = std::max(1, blockSize);
    l.readMultiple = readMultiple;
    // WRITE SINGLE BLOCK: block numbers up to 255
    const int top = std::min({usableBytes, 256 * l.blockSize, MaxCapacity});
    for (l.capacity = top / 8 * 8; l.capacity > 0; l.capacity -= 8) {
        l.auxSize = l.capacity >= 256 ? AuxSize : MinAuxSize;
        Text error;
        const Record r = parseTag(initialize(l, &error));
        if (r.found && r.main.size <= MaxRegion)
            return l;
    }
    l.capacity = 0;
    l.auxSize = 0;
    return l;
}

Text sizeText(const Spec &spec, const Fields &main)
{
    std::vector<Entry> entries;
    std::vector<Text> errors;
    apply(spec, Region::Main, main, {}, &entries, &errors);
    const int size = static_cast<int>(encodeSection(entries, true).size());
    Text error;
    const int capacity = parseTag(initialize(layoutFor(316, 4, true), &error)).main.size; // ICODE SLIX2
    return size <= capacity ? Text() : OSC_TR("OpenPrintTagTab", "Too much data for an ICODE SLIX2 tag.");
}

bool writeArea(Bytes *data, const Record &record, Region region, const Bytes &section, Text *error)
{
    const Area &a = record.area(region);
    const int start = record.payloadStart + a.offset;
    if (!record.found || !a.present || a.size <= 0 || a.offset + a.size > record.payloadSize
        || static_cast<std::size_t>(start + a.size) > data->size()) {
        *error = OSC_TR("opt", "The tag has no %1 region.").arg(regionName(region));
        return false;
    }
    if (section.size() > static_cast<std::size_t>(MaxRegion)) {
        //: %1 = bytes needed, %2 = bytes possible
        const Text text = OSC_TR("opt", "Too much data: %1 bytes, at most %2 are possible.");
        *error = Text(text).arg(section.size()).arg(MaxRegion);
        return false;
    }
    if (section.size() > static_cast<std::size_t>(a.size)) {
        //: %1 = bytes needed, %2 = bytes on the tag
        const Text text = OSC_TR("opt", "The data does not fit on this tag: %1 bytes needed, %2 available.");
        *error = Text(text).arg(section.size()).arg(a.size);
        return false;
    }
    Bytes padded = section;
    padded.resize(static_cast<std::size_t>(a.size), '\0');
    data->replace(static_cast<std::size_t>(start), padded.size(), padded);
    return true;
}

} // namespace osc::opt

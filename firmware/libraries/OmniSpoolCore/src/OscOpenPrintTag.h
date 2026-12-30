#ifndef OSC_OPENPRINTTAG_H
#define OSC_OPENPRINTTAG_H

#include "OscBytes.h"
#include "OscNdef.h"
#include "OscText.h"

#include <map>
#include <optional>
#include <string>
#include <vector>

// OpenPrintTag: CBOR sections in one NDEF record
// Spec: prusa3d/OpenPrintTag @979482192cd3, docs_src/nfc_data_format.md
// Also docs_src/nfc_technical_details.md, utils/*.py
namespace osc::opt {

// NDEF MIME type, docs_src/nfc_data_format.md section 2
inline constexpr char MimeType[] = "application/vnd.openprinttag";
inline constexpr int MaxRegion = 512;    // nfc_data_format.md 3.1
inline constexpr int MaxCapacity = 2040; // 4-byte capability container
inline constexpr int AuxSize = 32;       // recommended, section 2
inline constexpr int MinAuxSize = 16;

enum class Region { Meta, Main, Aux };
inline constexpr Region AllRegions[] = {Region::Meta, Region::Main, Region::Aux};
const char *regionName(Region region);

enum class Type { Int, Number, String, Enum, EnumArray, Timestamp, ColorRgba, ColorLab, Uuid, Bool };

struct Item
{
    int key = 0;
    std::string name;
    std::vector<std::string> implies;
};

struct Field
{
    int key = -1;
    std::string name;
    Type type = Type::Int;
    bool recommended = false;
    int maxLength = 0; // bytes or items, 0: none
    std::optional<double> min;
    std::optional<double> max;
    std::string enumName; // list of an enum field
};

// Field tables, filled by the caller
struct Spec
{
    std::vector<Field> fields[3]; // by region
    std::map<std::string, std::vector<Item>> enums;

    const Field *field(Region region, int key) const;
    const Field *field(Region region, const std::string &name) const;
    const std::vector<Item> &items(const std::string &enumName) const;
    const Item *item(const std::string &enumName, int key) const;
};

// A field's value as JSON has it
struct Value
{
    enum class Kind { Missing, Null, Bool, Integer, Double, Text, List, Other };
    Kind kind = Kind::Missing;
    bool flag = false;
    long long integer = 0;
    double number = 0;
    std::string text; // List, Other: compact JSON for messages
    std::vector<Value> list;

    bool isNumber() const { return kind == Kind::Integer || kind == Kind::Double; }
    double toDouble() const { return kind == Kind::Integer ? double(integer) : number; }
};
Value textValue(std::string text);
Value integerValue(long long value);
// Whole numbers become integers, as in QJsonValue
Value numberValue(double value);
// As shown in messages
std::string valueText(const Value &value);

// By field name, or hex key and value
using Fields = std::map<std::string, Value>;
// Missing if absent
const Value &valueAt(const Fields &fields, const std::string &name);
// Fallback unless it is a text
std::string textAt(const Fields &fields, const std::string &name, const std::string &fallback = {});

// One map entry as raw CBOR
struct Entry
{
    Bytes key;
    Bytes value;
};
// Unsigned integer key, -1 otherwise
int intKey(const Bytes &rawKey);

// A CBOR map at a region's start
struct Section
{
    std::vector<Entry> entries; // in tag order
    int used = 0;               // bytes of the map
    bool corrupt = false;

    const Entry *find(int key) const;
};
Section decodeSection(const Bytes &region);
// Canonical order (RFC 7049 3.9), like the reference
Bytes encodeSection(std::vector<Entry> entries, bool indefinite);

// Known fields, others hex in unknown
Fields toFields(const Spec &spec, Region region, const Section &section, Fields *unknown);
// Changes by field name, null removes; false: errors
bool apply(const Spec &spec, Region region, const Fields &fields, const Fields &unknown,
           std::vector<Entry> *entries, std::vector<Text> *errors);
// Impossible values and turned ranges; refused
std::vector<Text> valueErrors(const Spec &spec, Region region, const Fields &fields);
// Lowest above highest, if given names one
std::vector<Text> rangeErrors(const Fields &main, const Fields &given);
// Values against each other, like utils/opt_check.py
std::vector<Text> relationErrors(const Fields &main);
// Field names as a form calls them
Text withLabels(const Text &text);
std::vector<std::string> missingRecommended(const Spec &spec, const Fields &main);
std::vector<Text> impliedTagWarnings(const Spec &spec, const Fields &main);

// The record on a tag
struct Area
{
    bool present = false;
    int offset = 0; // from the payload start
    int size = 0;
    Section section;
};

struct Record
{
    bool found = false;
    Text error;           // why not found or not usable
    int capacity = 0;     // from the capability container
    int payloadStart = 0; // from block 0
    int payloadSize = 0;
    std::string uri;      // first URI record, if any
    int preceding = 0;    // bytes of the records before
    Area meta;
    Area main;
    Area aux;

    const Area &area(Region region) const;
    // Present, and the map is readable
    bool hasMain() const { return found && !main.section.corrupt; }
    bool hasAux() const { return found && aux.present && !aux.section.corrupt; }
};
Text damagedText();
// data: the tag memory from block 0
Record parseTag(const Bytes &data);
// Material, brand, name, color of a tag
std::string summary(const Spec &spec, const Bytes &data);
// Listed type in the name, else empty
std::string materialTypeFor(const Spec &spec, const std::string &material);

// SHA-1 of the bytes, from the host
using Sha1 = std::function<Bytes(const Bytes &)>;
#if OSC_FEATURE_READ_FLOWS
// nfc_data_format.md 3.2.1; empty: not derivable
struct Uuids
{
    std::string brand, material, package, instance;
};
// A given *_uuid field wins
Uuids uuids(const Fields &main, const std::string &uid, const Sha1 &sha1);
#endif

// Numbers of a filament database entry, 0: none
struct DbValues
{
    double minPrint = 0, maxPrint = 0, minBed = 0, maxBed = 0;
    double density = 0, diameter = 0;
    double weight = 0, emptySpool = 0; // of the spool
};
inline constexpr char WeightField[] = "nominal_netto_full_weight";
inline constexpr char EmptySpoolField[] = "empty_container_weight";
// The fields they fill, zeros left out
std::vector<std::pair<const char *, double>> dbFields(const DbValues &values);
// Net weight in g: actual, else nominal
double fullWeight(const Fields &main); // 0: neither given
// Grams left; empty: full or unknown
std::optional<double> remainingWeight(const Fields &main, const Fields &aux);

struct Layout
{
    int capacity = 0; // bytes in the capability container
    int blockSize = 4;
    int auxSize = AuxSize; // 0: no aux region
    bool readMultiple = true;
    std::vector<ndef::Record> preceding; // records before ours
};
// Like utils/nfc_initialize.py; empty on error
Bytes initialize(const Layout &layout, Text *error);
// Capacity for a tag; 0: too small
Layout layoutFor(int usableBytes, int blockSize, bool readMultiple);
// Main section bytes, the room on new tags
Text sizeText(const Spec &spec, const Fields &main);
// Writes a section into its region, zero padded
bool writeArea(Bytes *data, const Record &record, Region region, const Bytes &section, Text *error);

} // namespace osc::opt

#endif // OSC_OPENPRINTTAG_H

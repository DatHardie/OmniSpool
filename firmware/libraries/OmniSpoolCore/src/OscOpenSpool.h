#ifndef OSC_OPENSPOOL_H
#define OSC_OPENSPOOL_H

#include "OscBytes.h"
#include "OscFeatures.h"
#include "OscJson.h"
#include "OscText.h"

#include <string>
#include <vector>

// OpenSpool data (github.com/spuder/OpenSpool, version 1.0)
namespace osc::openspool {

struct Data
{
    // Required fields
    std::string type; // Bambu Studio filament type
    std::string brand;
    std::string colorHex; // 6 or 8 hex digits, no '#'
    int minTemp = 0;
    int maxTemp = 0;
    // OmniSpool extras, written only when set
    std::string colorName;
    std::string material; // SpoolmanDB material, e.g. TPU-95A
    std::string weight;   // grams
    std::string diameter; // mm
    std::string note;
#if OSC_FEATURE_PC_EXTRAS
    // Of other programs: key and value as JSON
    std::vector<std::pair<std::string, std::string>> others;
#endif
};

inline constexpr int MaxTemp = 500;

const std::vector<std::string> &filamentTypes();
// Empty if unknown or ambiguous (blends)
std::string typeForMaterial(const std::string &material);
// Same base material, e.g. TPU-AMS for TPU-95A
bool typeFitsMaterial(const std::string &type, const std::string &material);
// Empty: fits, or nothing to compare
Text typeHint(const std::string &type, const std::string &material);
#if OSC_FEATURE_PC_EXTRAS
// Best material for type, else empty
std::string materialForType(const std::string &type, const std::vector<std::string> &materials);
#endif
bool defaultTemperatures(const std::string &type, int *minTemp, int *maxTemp);
// Without product values: of the type, else 0
// false: the product has its own
bool fillTemperatures(const std::string &type, int *minTemp, int *maxTemp);
std::string normalizeHex(const std::string &text);
#if OSC_FEATURE_PC_EXTRAS
// fillsIn: a missing material or color name fits
bool sameFilament(const Data &a, const Data &b, bool fillsIn);
#endif

// Empty: 6 digits
Text colorError(const std::string &hex);
std::vector<Text> validate(const Data &data);
// Members of the JSON object, in writing order
std::vector<std::pair<std::string, std::string>> jsonMembers(const Data &data);
// Compact JSON, keys sorted as QJsonDocument writes them
std::string toJson(const Data &data);
Bytes toNdefMessage(const Data &data);
// Compact JSON as OpenSpool's own firmware indents it
std::size_t indentedSize(const std::string &json);
// Bytes on the tag, and which tags fit
Text sizeText(const Bytes &ndefMessage);
bool fromJson(const JsonObject &json, Data *data, Text *error);
bool fromNdefMessage(const Bytes &message, const JsonParser &parse, Data *data, Text *error);
// Records of others; damaged own data has none
bool hasForeignRecords(const Bytes &message);

} // namespace osc::openspool

#endif // OSC_OPENSPOOL_H

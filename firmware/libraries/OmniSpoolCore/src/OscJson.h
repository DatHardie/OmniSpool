#ifndef OSC_JSON_H
#define OSC_JSON_H

#include "OscBytes.h"

#include <functional>
#include <string>
#include <utility>
#include <vector>

// Flat JSON objects; parsing stays with the caller
namespace osc {

struct JsonValue
{
    enum class Kind { Missing, String, Number, Other };
    Kind kind = Kind::Missing;
    std::string text; // string, or number in the caller's form
};

using JsonObject = std::vector<std::pair<std::string, JsonValue>>;
// The caller's parser: false if not an object
using JsonParser = std::function<bool(const Bytes &json, JsonObject *object)>;

// Last value of key; Missing if absent
JsonValue jsonValue(const JsonObject &object, const std::string &key);
// Compact text, keys sorted, like QJsonDocument
std::string jsonText(std::vector<std::pair<std::string, std::string>> members);

} // namespace osc

#endif // OSC_JSON_H

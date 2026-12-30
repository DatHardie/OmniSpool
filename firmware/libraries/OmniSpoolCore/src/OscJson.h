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
    enum class Kind { Missing, String, Number, Bool, Other };
    Kind kind = Kind::Missing;
    // String; number or true/false as written
    std::string text; // Other: its JSON, or empty
};

using JsonObject = std::vector<std::pair<std::string, JsonValue>>;
// The caller's parser: false if not an object
using JsonParser = std::function<bool(const Bytes &json, JsonObject *object)>;

inline JsonValue jsonString(std::string text)
{
    return {JsonValue::Kind::String, std::move(text)};
}
inline JsonValue jsonNumber(long long value)
{
    return {JsonValue::Kind::Number, std::to_string(value)};
}
inline JsonValue jsonBool(bool value)
{
    return {JsonValue::Kind::Bool, value ? "true" : "false"};
}

// Last value of key; Missing if absent
JsonValue jsonValue(const JsonObject &object, const std::string &key);
// Text of a string, else empty
std::string stringAt(const JsonObject &object, const std::string &key);
// Whole number in int range, else fallback
int intAt(const JsonObject &object, const std::string &key, int fallback = 0);
// Replaces key or appends it, as QJsonObject::insert
void jsonInsert(JsonObject *object, const std::string &key, JsonValue value);
// Removes key, if there
void jsonRemove(JsonObject *object, const std::string &key);
// Compact, keys sorted; skips Missing and Other
std::string compactJson(const JsonObject &object);
// Commands may hold passwords
void wipe(JsonObject *object);
// String literal as QJsonDocument writes it
std::string jsonQuoted(const std::string &text);
// Compact text, keys sorted, like QJsonDocument
std::string jsonText(std::vector<std::pair<std::string, std::string>> members);

} // namespace osc

#endif // OSC_JSON_H

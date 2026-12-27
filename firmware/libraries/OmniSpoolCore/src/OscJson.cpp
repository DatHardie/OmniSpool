#include "OscJson.h"

#include "OscStrings.h"

#include <algorithm>

namespace osc {

namespace {

// QJsonDocument escaping, measured with Qt 6.12
void appendString(std::string &out, const std::string &s)
{
    static const char hex[] = "0123456789abcdef";
    out += '"';
    for (const char c : s) {
        const auto u = static_cast<unsigned char>(c);
        switch (c) {
        case '"':
            out += "\\\"";
            break;
        case '\\':
            out += "\\\\";
            break;
        case '\b':
            out += "\\b";
            break;
        case '\f':
            out += "\\f";
            break;
        case '\n':
            out += "\\n";
            break;
        case '\r':
            out += "\\r";
            break;
        case '\t':
            out += "\\t";
            break;
        default:
            if (u < 0x20) {
                out += "\\u00";
                out += hex[u >> 4];
                out += hex[u & 0x0F];
            } else {
                out += c;
            }
        }
    }
    out += '"';
}

} // namespace

void wipe(JsonObject *object)
{
    for (auto &member : *object)
        wipe(&member.second.text);
    object->clear();
}

JsonValue jsonValue(const JsonObject &object, const std::string &key)
{
    for (auto it = object.rbegin(); it != object.rend(); ++it) {
        if (it->first == key)
            return it->second;
    }
    return {};
}

std::string stringAt(const JsonObject &object, const std::string &key)
{
    const JsonValue v = jsonValue(object, key);
    return v.kind == JsonValue::Kind::String ? v.text : std::string();
}

int intAt(const JsonObject &object, const std::string &key, int fallback)
{
    const JsonValue v = jsonValue(object, key);
    bool ok = false;
    const int n = v.kind == JsonValue::Kind::Number ? toInt(v.text, &ok) : 0;
    return ok ? n : fallback;
}

void jsonInsert(JsonObject *object, const std::string &key, JsonValue value)
{
    // One entry per key, at its last place
    auto last = object->end();
    for (auto it = object->begin(); it != object->end(); ++it) {
        if (it->first == key)
            last = it;
    }
    if (last == object->end()) {
        object->emplace_back(key, std::move(value));
        return;
    }
    last->second = std::move(value);
    const std::pair<std::string, JsonValue> kept = *last;
    jsonRemove(object, key);
    object->push_back(kept);
}

void jsonRemove(JsonObject *object, const std::string &key)
{
    object->erase(std::remove_if(object->begin(), object->end(), [&key](const auto &m) { return m.first == key; }),
                  object->end());
}

std::string compactJson(const JsonObject &object)
{
    JsonObject members = object;
    std::stable_sort(members.begin(), members.end(),
                     [](const auto &a, const auto &b) { return a.first < b.first; });
    std::string out = "{";
    for (size_t i = 0; i < members.size(); ++i) {
        const JsonValue &v = members[i].second;
        if ((i + 1 < members.size() && members[i + 1].first == members[i].first)
            || v.kind == JsonValue::Kind::Missing || v.kind == JsonValue::Kind::Other)
            continue;
        if (out.size() > 1)
            out += ',';
        appendString(out, members[i].first);
        out += ':';
        if (v.kind == JsonValue::Kind::String)
            appendString(out, v.text);
        else
            out += v.text;
    }
    return out + '}';
}

std::string jsonQuoted(const std::string &text)
{
    std::string out;
    out.reserve(text.size() + 2);
    appendString(out, text);
    return out;
}

std::string jsonText(std::vector<std::pair<std::string, std::string>> members)
{
    // Stable: the last duplicate wins, as in QJsonObject
    std::stable_sort(members.begin(), members.end(),
                     [](const auto &a, const auto &b) { return a.first < b.first; });
    std::string out = "{";
    for (size_t i = 0; i < members.size(); ++i) {
        if (i + 1 < members.size() && members[i + 1].first == members[i].first)
            continue;
        if (out.size() > 1)
            out += ',';
        appendString(out, members[i].first);
        out += ':';
        appendString(out, members[i].second);
    }
    return out + '}';
}

} // namespace osc

#include "OscJson.h"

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

JsonValue jsonValue(const JsonObject &object, const std::string &key)
{
    for (auto it = object.rbegin(); it != object.rend(); ++it) {
        if (it->first == key)
            return it->second;
    }
    return {};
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

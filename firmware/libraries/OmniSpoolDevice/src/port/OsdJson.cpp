#if __has_include(<cJSON.h>)
#include "OsdJson.h"
#include "OsdMemory.h"

#include <OscPasswordExportJson.h>
#include <OscProtocol.h>
#include <OscSpoolmanJson.h>
#include <OscStrings.h>

#include <cJSON.h>

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>

namespace osd::json {

namespace {

using Tree = std::unique_ptr<cJSON, void (*)(cJSON *)>;

// Tag content is foreign: cJSON recurses per level
constexpr int MaxDepth = 16;

bool isShallow(const std::string &text)
{
    int depth = 0;
    bool quoted = false;
    for (size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (quoted) {
            if (c == '\\')
                ++i;
            else if (c == '"')
                quoted = false;
        } else if (c == '"') {
            quoted = true;
        } else if (c == '{' || c == '[') {
            if (++depth > MaxDepth)
                return false;
        } else if (c == '}' || c == ']') {
            --depth;
        }
    }
    return true;
}

Tree parse(const std::string &text)
{
    cJSON *root = nullptr;
    if (isShallow(text) && osc::isUtf8(text)) {
        const char *end = nullptr;
        root = cJSON_ParseWithLengthOpts(text.data(), text.size(), &end, false);
        // Only white space may follow
        for (; root && end < text.data() + text.size(); ++end) {
            if (*end != ' ' && *end != '\t' && *end != '\r' && *end != '\n') {
                cJSON_Delete(root);
                root = nullptr;
            }
        }
    }
    return Tree(root, cJSON_Delete);
}

// Shortest text that reads back the same
std::string numberText(double value)
{
    char text[32];
    if (std::floor(value) == value && std::fabs(value) < 1e15) {
        std::snprintf(text, sizeof text, "%lld", static_cast<long long>(value));
        return text;
    }
    for (int digits = 15; digits <= 17; ++digits) {
        std::snprintf(text, sizeof text, "%.*g", digits, value);
        if (std::strtod(text, nullptr) == value)
            break;
    }
    return text;
}

osc::JsonObject members(const cJSON *object)
{
    osc::JsonObject out;
    const cJSON *item = nullptr;
    cJSON_ArrayForEach(item, object)
    {
        osc::JsonValue v;
        v.kind = osc::JsonValue::Kind::Other;
        if (cJSON_IsString(item))
            v = osc::jsonString(item->valuestring);
        else if (cJSON_IsNumber(item) && std::isfinite(item->valuedouble))
            v = {osc::JsonValue::Kind::Number, numberText(item->valuedouble)};
        else if (cJSON_IsBool(item))
            v = osc::jsonBool(cJSON_IsTrue(item));
        out.emplace_back(item->string ? item->string : "", std::move(v));
    }
    return out;
}

const cJSON *member(const cJSON *object, const char *key)
{
    return cJSON_GetObjectItemCaseSensitive(object, key);
}

std::vector<std::string> strings(const cJSON *list)
{
    std::vector<std::string> out;
    const cJSON *item = nullptr;
    if (cJSON_IsArray(list)) {
        cJSON_ArrayForEach(item, list)
        {
            if (cJSON_IsString(item))
                out.emplace_back(item->valuestring);
        }
    }
    return out;
}

std::string text(const cJSON *object, const char *key)
{
    const cJSON *item = member(object, key);
    return cJSON_IsString(item) ? item->valuestring : std::string();
}

int number(const cJSON *object, const char *key, int fallback)
{
    const cJSON *item = member(object, key);
    if (!cJSON_IsNumber(item) || std::floor(item->valuedouble) != item->valuedouble
        || std::fabs(item->valuedouble) > INT_MAX)
        return fallback;
    return static_cast<int>(item->valuedouble);
}

// For OscSpoolmanJson.h and OscPasswordExportJson.h
class Value
{
public:
    explicit Value(const cJSON *item) : m_item(item) {}
    bool isAbsent() const { return !m_item || cJSON_IsNull(m_item); }
    bool isObject() const { return cJSON_IsObject(m_item); }
    bool isArray() const { return cJSON_IsArray(m_item); }
    bool isString() const { return cJSON_IsString(m_item); }
    bool isNumber() const { return cJSON_IsNumber(m_item); }
    bool isBool() const { return cJSON_IsBool(m_item); }
    Value at(const char *key) const { return Value(member(m_item, key)); }
    std::string text() const { return m_item->valuestring; }
    double number() const { return m_item->valuedouble; }
    bool boolean() const { return cJSON_IsTrue(m_item); }
    template <typename Use>
    bool each(Use use) const
    {
        const cJSON *item = nullptr;
        cJSON_ArrayForEach(item, m_item)
        {
            if (!use(Value(item)))
                return false;
        }
        return true;
    }
    template <typename Use>
    void members(Use use) const
    {
        const cJSON *item = nullptr;
        cJSON_ArrayForEach(item, m_item) use(item->string, Value(item));
    }

private:
    const cJSON *m_item;
};

osc::ReaderInfo info(const cJSON *root)
{
    osc::ReaderInfo r;
    r.valid = true;
    r.protocol = osc::ReaderInfo::protocolOf(number(root, SP_KEY_PROTO, 1));
    r.firmware = number(root, SP_KEY_FW, 0);
    r.device = text(root, SP_KEY_DEVICE);
    r.mcu = text(root, SP_KEY_MCU);
    r.board = text(root, SP_KEY_BOARD);
    r.commands = strings(member(root, SP_KEY_CMDS));
    const cJSON *readers = member(root, SP_KEY_READERS);
    const cJSON *slot = nullptr;
    if (cJSON_IsArray(readers)) {
        cJSON_ArrayForEach(slot, readers)
        {
            r.readers.push_back({text(slot, SP_KEY_CHIP), text(slot, SP_KEY_VER), strings(member(slot, SP_KEY_RF)),
                                 strings(member(slot, SP_KEY_RAW)), text(slot, SP_KEY_BUS)});
        }
    }
    r.chips = strings(member(root, SP_KEY_CHIPS));
    r.maxLine = osc::ReaderInfo::limitOf(number(root, SP_KEY_MAXLINE, -1));
    r.maxData = osc::ReaderInfo::limitOf(number(root, SP_KEY_MAXDATA, -1));
    r.events = strings(member(root, SP_KEY_EVENTS));
    return r;
}

} // namespace

bool parseObject(const osc::Bytes &json, osc::JsonObject *object)
{
    const Tree root = parse(json);
    if (!cJSON_IsObject(root.get()))
        return false;
    *object = members(root.get());
    return true;
}

osc::bambu::Dump parseDump(const osc::Bytes &json)
{
    const Tree root = parse(json);
    const cJSON *blocks = member(root.get(), "blocks");
    const std::vector<std::string> hex = strings(blocks);
    // strings() leaves out what is no text
    if (cJSON_GetArraySize(blocks) != static_cast<int>(hex.size()))
        return {};
    return osc::bambu::Dump::fromHexBlocks(text(root.get(), "uid"), hex);
}

bool parseSpool(const std::string &json, osc::spoolman::Spool *spool)
{
    const Tree root = parse(json);
    return osc::spoolman::json::readSpool(Value(root.get()), spool);
}

bool parseFilament(const std::string &json, osc::spoolman::Filament *filament)
{
    const Tree root = parse(json);
    return osc::spoolman::json::readFilament(Value(root.get()), filament);
}

osc::pwexport::State parsePasswords(const osc::Bytes &json, osc::pwexport::Content *content)
{
    const ListMemory memory; // up to 42 KB in small blocks
    const Tree root = parse(json);
    const osc::pwexport::State state = osc::pwexport::readContent(Value(root.get()), content);
    // Freed memory keeps its content
    const cJSON *item = nullptr;
    cJSON_ArrayForEach(item, member(root.get(), "passwords"))
    {
        for (const char *key : {"pwd", "pack"}) {
            const cJSON *secret = member(item, key);
            if (cJSON_IsString(secret))
                std::fill_n(static_cast<volatile char *>(secret->valuestring), std::strlen(secret->valuestring), '\0');
        }
    }
    return state;
}

Incoming parseLine(const std::string &line)
{
    Incoming in;
    const Tree tree = parse(line);
    const cJSON *root = tree.get();
    if (!cJSON_IsObject(root))
        return in;
    in.id = number(root, SP_KEY_ID, 0);
    const std::string status = text(root, SP_KEY_STATUS);
    if (status == SP_ST_EVENT) {
        if (text(root, SP_KEY_EVENT) == SP_EV_PROGRESS) {
            in.kind = Incoming::Kind::Progress;
            in.done = number(root, SP_KEY_DONE, 0);
            in.total = number(root, SP_KEY_TOTAL, 0);
        }
        return in;
    }
    if (status != SP_ST_OK && status != SP_ST_ERROR)
        return in;
    in.kind = Incoming::Kind::Reply;
    in.reply.message = members(root);
    const cJSON *tags = member(root, SP_KEY_TAGS);
    const cJSON *tag = nullptr;
    if (cJSON_IsArray(tags)) {
        cJSON_ArrayForEach(tag, tags)
        {
            if (cJSON_IsObject(tag))
                in.reply.tags.push_back(members(tag));
        }
    }
    const cJSON *magic = member(root, SP_KEY_MAGIC);
    in.reply.hasMagic = cJSON_IsArray(magic);
    in.reply.magic = strings(magic);
    if (status == SP_ST_OK && cJSON_IsArray(member(root, SP_KEY_CMDS))) {
        in.kind = Incoming::Kind::Identity;
        in.info = info(root);
    }
    return in;
}

} // namespace osd::json
#endif

#include "fakecjson.h"

#include <atomic>
#include <cstdlib>
#include <cstring>
#include <string>

void (*fakeJsonFreed)(const char *text, std::size_t size) = nullptr;

namespace {

std::atomic<int> g_items{0};

class Parser
{
public:
    Parser(const char *text, std::size_t size) : m_at(text), m_end(text + size) {}
    const char *at() const { return m_at; }

    // null: no value here
    cJSON *value()
    {
        skip();
        auto *item = new cJSON;
        ++g_items;
        if (read(item))
            return item;
        cJSON_Delete(item);
        return nullptr;
    }

private:
    void skip()
    {
        while (m_at < m_end && static_cast<unsigned char>(*m_at) <= ' ')
            ++m_at;
    }
    bool take(char c)
    {
        skip();
        if (m_at == m_end || *m_at != c)
            return false;
        ++m_at;
        return true;
    }
    bool word(const char *text)
    {
        const std::size_t size = std::strlen(text);
        if (static_cast<std::size_t>(m_end - m_at) < size || std::strncmp(m_at, text, size) != 0)
            return false;
        m_at += size;
        return true;
    }

    bool read(cJSON *item)
    {
        if (m_at == m_end)
            return false;
        if (word("null") || word("true") || word("false")) {
            item->type = m_at[-1] == 'l' ? cJSON_NULL : m_at[-2] == 'u' ? cJSON_True : cJSON_False;
            return true;
        }
        if (*m_at == '"') {
            item->type = cJSON_String;
            return text(&item->valuestring);
        }
        if (*m_at == '-' || (*m_at >= '0' && *m_at <= '9'))
            return number(item);
        if (*m_at == '[' || *m_at == '{')
            return list(item, *m_at == '{');
        return false;
    }

    bool number(cJSON *item)
    {
        std::string digits;
        while (m_at < m_end && std::strchr("0123456789+-eE.", *m_at) && *m_at)
            digits += *m_at++;
        char *end = nullptr;
        item->type = cJSON_Number;
        item->valuedouble = std::strtod(digits.c_str(), &end);
        m_at -= digits.c_str() + digits.size() - end; // the rest is no number
        return end != digits.c_str();
    }

    bool list(cJSON *item, bool object)
    {
        const char close = object ? '}' : ']';
        item->type = object ? cJSON_Object : cJSON_Array;
        ++m_at;
        if (take(close))
            return true;
        cJSON **next = &item->child;
        do {
            char *name = nullptr;
            skip();
            if (object && (!text(&name) || !take(':'))) {
                std::free(name);
                return false;
            }
            *next = value();
            if (!*next) {
                std::free(name);
                return false;
            }
            (*next)->string = name;
            next = &(*next)->next;
        } while (take(','));
        return take(close);
    }

    bool hex(unsigned *code)
    {
        if (m_end - m_at < 4)
            return false;
        const std::string digits(m_at, 4);
        if (digits.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos)
            return false;
        *code = static_cast<unsigned>(std::strtoul(digits.c_str(), nullptr, 16));
        m_at += 4;
        return true;
    }

    bool escaped(std::string *out)
    {
        unsigned code = 0, low = 0;
        if (!hex(&code) || (code >= 0xDC00 && code < 0xE000))
            return false;
        if (code >= 0xD800 && code < 0xDC00) {
            if (!word("\\u") || !hex(&low) || low < 0xDC00 || low > 0xDFFF)
                return false;
            code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
        }
        if (code < 0x80) {
            *out += static_cast<char>(code);
            return true;
        }
        const int more = code < 0x800 ? 1 : code < 0x10000 ? 2 : 3;
        *out += static_cast<char>((0xFF00 >> (more + 1) & 0xFF) | code >> 6 * more);
        for (int i = more - 1; i >= 0; --i)
            *out += static_cast<char>(0x80 | (code >> 6 * i & 0x3F));
        return true;
    }

    bool text(char **out)
    {
        if (m_at == m_end || *m_at != '"')
            return false;
        std::string value;
        for (++m_at; m_at < m_end && *m_at != '"';) {
            const char c = *m_at++;
            if (c != '\\') {
                value += c;
                continue;
            }
            if (m_at == m_end)
                return false;
            const char kind = *m_at++;
            constexpr const char *From = "\"\\/bfnrt", *To = "\"\\/\b\f\n\r\t";
            const char *found = kind ? std::strchr(From, kind) : nullptr;
            if (found)
                value += To[found - From];
            else if (kind != 'u' || !escaped(&value))
                return false;
        }
        if (m_at == m_end)
            return false;
        ++m_at;
        *out = static_cast<char *>(std::malloc(value.size() + 1));
        std::memcpy(*out, value.c_str(), value.size() + 1);
        return true;
    }

    const char *m_at, *m_end;
};

} // namespace

cJSON *cJSON_ParseWithLengthOpts(const char *text, std::size_t size, const char **end, int needsEnd)
{
    if (needsEnd)
        std::abort(); // not used
    Parser parser(text, size);
    cJSON *root = parser.value();
    *end = parser.at();
    return root;
}

void cJSON_Delete(cJSON *item)
{
    while (item) {
        cJSON *next = item->next;
        cJSON_Delete(item->child);
        if (item->valuestring && fakeJsonFreed)
            fakeJsonFreed(item->valuestring, std::strlen(item->valuestring));
        std::free(item->valuestring);
        std::free(item->string);
        delete item;
        --g_items;
        item = next;
    }
}

cJSON *cJSON_GetObjectItemCaseSensitive(const cJSON *object, const char *name)
{
    cJSON *item = nullptr;
    cJSON_ArrayForEach(item, object)
    {
        if (item->string && std::strcmp(item->string, name) == 0)
            return item;
    }
    return nullptr;
}

int cJSON_GetArraySize(const cJSON *array)
{
    int size = 0;
    const cJSON *item = nullptr;
    cJSON_ArrayForEach(item, array) ++size;
    return size;
}

int fakeJsonItems()
{
    return g_items;
}

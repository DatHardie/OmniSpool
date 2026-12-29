#include "OscTree.h"

#if OSC_DATA_PROJECTS
#include "OscStrings.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace osc {

std::uint32_t TreeBuilder::add(std::uint32_t parent, std::uint32_t *last, std::string_view key)
{
    const auto index = std::uint32_t(m_nodes.size());
    if (index >= MaxNodes)
        return index - 1; // the parser refuses it
    m_nodes.push_back({Kind::Null, 0, 0, key, {}});
    Tree::Node *const nodes = m_nodes.data();
    if (index > 0)
        (*last ? nodes[*last].next : nodes[parent].first) = index;
    *last = index;
    return index;
}

bool isText(const std::string &text)
{
    // Many bytes at once
    std::uint32_t all = 0, words[8];
    std::size_t at = 0;
    for (; text.size() - at >= sizeof words; at += sizeof words) {
        std::memcpy(words, text.data() + at, sizeof words);
        for (const std::uint32_t word : words)
            all |= word;
    }
    for (; at < text.size(); ++at)
        all |= static_cast<unsigned char>(text[at]);
    return (all & 0x80808080) == 0 || isUtf8(text);
}

bool Tree::Value::number(double *out) const
{
    return kind() == Kind::Number && numberFrom(text(), out);
}

bool Tree::Value::isTrue() const
{
    double n = 0;
    switch (kind()) {
    case Kind::Missing:
    case Kind::Null:
        return false;
    case Kind::Bool:
        return text() == "true";
    case Kind::Number:
        return !number(&n) || n != 0;
    case Kind::String:
        return !text().empty();
    case Kind::List:
    case Kind::Map:
        return bool(first());
    case Kind::Other:
        break;
    }
    return true;
}

Tree::Value Tree::Value::operator[](std::string_view key) const
{
    std::uint32_t found = 0;
    if (isMap()) {
        const Node *const nodes = m_tree->m_nodes.data();
        for (std::uint32_t i = nodes[m_index].first; i != 0; i = nodes[i].next) {
            const std::string_view name = nodes[i].key;
            if (name.size() == key.size() && std::memcmp(name.data(), key.data(), key.size()) == 0)
                found = i;
        }
    }
    return at(found);
}

std::size_t putUtf8(char32_t c, char *out)
{
    if (c < 0x80) {
        out[0] = char(c);
        return 1;
    }
    const std::size_t size = c < 0x800 ? 2 : c < 0x10000 ? 3 : 4;
    for (std::size_t i = size; i-- > 1; c >>= 6)
        out[i] = char(0x80 | (c & 0x3F));
    out[0] = char((0xF00 >> size & 0xFF) | c);
    return size;
}

bool numberFrom(std::string_view text, double *out)
{
    // Up to 2^53 and 10^22: one exact division
    static constexpr double Powers[] = {1, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10, 1e11, 1e12, 1e13, 1e14, 1e15};
    std::uint64_t digits = 0;
    std::size_t count = 0, decimals = 0;
    bool point = false;
    const bool negative = !text.empty() && text[0] == '-';
    for (const char c : text.substr(negative || (!text.empty() && text[0] == '+') ? 1 : 0)) {
        if (c == '.' && !point) {
            point = true;
            continue;
        }
        if (c < '0' || c > '9' || ++count > 15)
            return toDouble(std::string(text), out);
        digits = digits * 10 + std::uint64_t(c - '0');
        decimals += point ? 1 : 0;
    }
    if (count == 0)
        return false;
    const double value = double(digits) / Powers[decimals];
    *out = negative ? -value : value;
    return true;
}

std::string pythonNumber(double value)
{
    constexpr double Exact = 9007199254740992.0; // 2^53
    std::string sign = value < 0 ? "-" : "";
    const double plain = std::fabs(value);
    // The fewest decimals that give the same number
    double power = 1;
    for (std::size_t decimals = 0; decimals <= 6 && plain * power < Exact; ++decimals, power *= 10) {
        const auto whole = std::uint64_t(plain * power + 0.5);
        if (double(whole) / power != plain)
            continue;
        std::string text = std::to_string(whole);
        if (decimals == 0)
            return whole ? sign + text : text;
        if (text.size() <= decimals)
            text.insert(0, decimals + 1 - text.size(), '0');
        // Python changes to 1e-05 there
        if (plain < 1e-4)
            break;
        return sign + text.insert(text.size() - decimals, 1, '.');
    }
    return exactNumberText(value);
}

namespace {

class JsonText
{
public:
    // The 0 behind the text stops every loop
    JsonText(std::string *text, Tree *tree) : m_at(&(*text)[0]), m_end(m_at + text->size()), m_tree(tree) {}

    bool parse()
    {
        std::uint32_t last = 0;
        blanks();
        if (!value(0, &last, {}, 0))
            return false;
        blanks();
        return m_at == m_end && !m_tree.isFull();
    }

private:
    static constexpr int MaxDepth = 16; // the stack of a display is small

    static std::string_view between(const char *from, const char *to) { return {from, std::size_t(to - from)}; }
    bool take(char c)
    {
        const bool there = *m_at == c;
        m_at += there ? 1 : 0;
        return there;
    }
    bool word(const char *w)
    {
        const std::size_t size = std::strlen(w);
        const bool there = std::strncmp(m_at, w, size) == 0;
        m_at += there ? size : 0;
        return there;
    }
    void blanks()
    {
        char *at = m_at;
        while (*at == ' ' || *at == '\n' || *at == '\r' || *at == '\t')
            ++at;
        m_at = at;
    }
    std::size_t digits()
    {
        const char *const from = m_at;
        while (*m_at >= '0' && *m_at <= '9')
            ++m_at;
        return std::size_t(m_at - from);
    }

    bool value(std::uint32_t parent, std::uint32_t *last, std::string_view key, int depth)
    {
        using Kind = Tree::Kind;
        if (depth > MaxDepth || m_tree.isFull())
            return false;
        const std::uint32_t node = m_tree.add(parent, last, key);
        std::string_view text;
        const char *const from = m_at;
        switch (*m_at) {
        case '{':
        case '[':
            m_tree.set(node, *from == '{' ? Kind::Map : Kind::List);
            return members(node, *from == '{', depth);
        case '"':
            if (!string(&text))
                return false;
            m_tree.set(node, Kind::String, text);
            return true;
        case 't':
        case 'f':
            m_tree.set(node, Kind::Bool, *from == 't' ? "true" : "false");
            return word(*from == 't' ? "true" : "false");
        case 'n':
            return word("null");
        default:
            if (!number(&text))
                return false;
            m_tree.set(node, Kind::Number, text);
            return true;
        }
    }

    bool members(std::uint32_t node, bool map, int depth)
    {
        const char end = map ? '}' : ']';
        std::uint32_t last = 0;
        ++m_at;
        blanks();
        if (take(end))
            return true;
        do {
            std::string_view key;
            blanks();
            if (map) {
                if (*m_at != '"' || !string(&key))
                    return false;
                blanks();
                if (!take(':'))
                    return false;
                blanks();
            }
            if (!value(node, &last, key, depth + 1))
                return false;
            blanks();
        } while (take(','));
        return take(end);
    }

    bool number(std::string_view *out)
    {
        const char *const from = m_at;
        take('-');
        if (!take('0') && digits() == 0)
            return false;
        if (take('.') && digits() == 0)
            return false;
        if (take('e') || take('E')) {
            if (!take('+'))
                take('-');
            if (digits() == 0)
                return false;
        }
        *out = between(from, m_at);
        return true;
    }

    bool hex4(char32_t *out)
    {
        *out = 0;
        for (int i = 0; i < 4; ++i, ++m_at) {
            const char c = *m_at;
            const int digit = c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1;
            if (digit < 0)
                return false;
            *out = *out << 4 | char32_t(digit);
        }
        return true;
    }

    // Decoded in place: never longer than before
    bool string(std::string_view *out)
    {
        char *const from = ++m_at;
        char *to = from;
        for (;;) {
            char *at = m_at;
            while (*at != '"' && *at != '\\' && static_cast<unsigned char>(*at) >= 0x20)
                ++at;
            to = to == m_at ? at : std::copy(m_at, at, to);
            m_at = at + 1;
            if (*at == '"') {
                *out = between(from, to);
                return true;
            }
            if (*at != '\\')
                return false;
            static constexpr std::string_view Names = "\"\\/bfnrt", Codes = "\"\\/\b\f\n\r\t";
            const char name = *m_at;
            if (const std::size_t i = Names.find(name); i != std::string_view::npos) {
                *to++ = Codes[i];
                ++m_at;
                continue;
            }
            char32_t code = 0, low = 0;
            if (!take('u') || !hex4(&code))
                return false;
            if (code >= 0xD800 && code < 0xDC00 && word("\\u")) {
                if (!hex4(&low) || low < 0xDC00 || low > 0xDFFF)
                    return false;
                code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
            }
            if (code >= 0xD800 && code <= 0xDFFF)
                return false;
            to += putUtf8(code, to);
        }
    }

    char *m_at;
    char *const m_end;
    TreeBuilder m_tree;
};

} // namespace

bool Tree::parseJson(std::string *text)
{
    return isText(*text) && JsonText(text, this).parse();
}

} // namespace osc
#endif // OSC_DATA_PROJECTS

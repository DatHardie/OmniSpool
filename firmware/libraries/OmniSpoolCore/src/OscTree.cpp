#include "OscTree.h"

#if OSC_DATA_PROJECTS
#include "OscStrings.h"

#include <cmath>

namespace osc {

std::uint32_t TreeBuilder::add(std::uint32_t parent, std::uint32_t *last, std::string_view key)
{
    if (isFull())
        return std::uint32_t(m_nodes.size() - 1); // the parser refuses it
    const auto index = std::uint32_t(m_nodes.size());
    m_nodes.emplace_back();
    m_nodes[index].key = key;
    if (index > 0)
        (*last ? m_nodes[*last].next : m_nodes[parent].first) = index;
    *last = index;
    return index;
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
    Value found;
    if (isMap()) {
        for (Value v = first(); v; v = v.next()) {
            if (v.key() == key)
                found = v;
        }
    }
    return found;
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
    JsonText(std::string *text, Tree *tree) : m_text(*text), m_tree(tree) {}

    bool parse()
    {
        std::uint32_t last = 0;
        blanks();
        if (!value(0, &last, {}, 0))
            return false;
        blanks();
        return m_at == m_text.size() && !m_tree.isFull();
    }

private:
    static constexpr int MaxDepth = 16; // the stack of a display is small

    bool is(char c) const { return m_at < m_text.size() && m_text[m_at] == c; }
    bool take(char c)
    {
        const bool there = is(c);
        m_at += there ? 1 : 0;
        return there;
    }
    bool word(std::string_view w)
    {
        const bool there = m_text.compare(m_at, w.size(), w) == 0;
        m_at += there ? w.size() : 0;
        return there;
    }
    void blanks()
    {
        while (is(' ') || is('\n') || is('\r') || is('\t'))
            ++m_at;
    }
    std::size_t digits()
    {
        const std::size_t from = m_at;
        while (m_at < m_text.size() && m_text[m_at] >= '0' && m_text[m_at] <= '9')
            ++m_at;
        return m_at - from;
    }

    bool value(std::uint32_t parent, std::uint32_t *last, std::string_view key, int depth)
    {
        using Kind = Tree::Kind;
        if (m_at >= m_text.size() || depth > MaxDepth || m_tree.isFull())
            return false;
        const std::uint32_t node = m_tree.add(parent, last, key);
        const char c = m_text[m_at];
        if (c == '{' || c == '[') {
            m_tree.set(node, c == '{' ? Kind::Map : Kind::List);
            return members(node, c == '{', depth);
        }
        std::string_view text;
        if (c == '"') {
            if (!string(&text))
                return false;
            m_tree.set(node, Kind::String, text);
            return true;
        }
        for (const char *name : {"true", "false"}) {
            if (word(name)) {
                m_tree.set(node, Kind::Bool, name);
                return true;
            }
        }
        if (word("null"))
            return true;
        if (!number(&text))
            return false;
        m_tree.set(node, Kind::Number, text);
        return true;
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
                if (!is('"') || !string(&key))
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
        const std::size_t from = m_at;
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
        *out = std::string_view(m_text).substr(from, m_at - from);
        return true;
    }

    bool hex4(char32_t *out)
    {
        *out = 0;
        for (int i = 0; i < 4; ++i, ++m_at) {
            const char c = m_at < m_text.size() ? m_text[m_at] : ' ';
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
        const std::size_t from = ++m_at;
        std::size_t to = from;
        while (m_at < m_text.size()) {
            const char c = m_text[m_at++];
            if (c == '"') {
                *out = std::string_view(m_text).substr(from, to - from);
                return true;
            }
            if (static_cast<unsigned char>(c) < 0x20)
                return false;
            if (c != '\\') {
                m_text[to++] = c;
                continue;
            }
            static constexpr std::string_view Names = "\"\\/bfnrt", Codes = "\"\\/\b\f\n\r\t";
            const char name = m_at < m_text.size() ? m_text[m_at++] : ' ';
            if (const std::size_t i = Names.find(name); i != std::string_view::npos) {
                m_text[to++] = Codes[i];
                continue;
            }
            char32_t code = 0, low = 0;
            if (name != 'u' || !hex4(&code))
                return false;
            if (code >= 0xD800 && code < 0xDC00 && word("\\u")) {
                if (!hex4(&low) || low < 0xDC00 || low > 0xDFFF)
                    return false;
                code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
            }
            if (code >= 0xD800 && code <= 0xDFFF)
                return false;
            to += putUtf8(code, &m_text[to]);
        }
        return false;
    }

    std::string &m_text;
    TreeBuilder m_tree;
    std::size_t m_at = 0;
};

} // namespace

bool Tree::parseJson(std::string *text)
{
    return isUtf8(*text) && JsonText(text, this).parse();
}

} // namespace osc
#endif // OSC_DATA_PROJECTS

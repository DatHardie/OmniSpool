#ifndef OSC_TREE_H
#define OSC_TREE_H

#include "OscFeatures.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#if OSC_DATA_PROJECTS
namespace osc {

// Small JSON or YAML file, read as Python
class Tree
{
public:
    enum class Kind : std::uint8_t { Missing, Null, Bool, Number, String, List, Map, Other };

private:
    struct Node
    {
        Kind kind = Kind::Null;
        std::uint32_t first = 0, next = 0; // 0: none
        std::string_view key, text;
    };

public:
    // Valid until the next parse
    class Value
    {
    public:
        Value() = default;
        Kind kind() const { return m_tree ? node().kind : Kind::Missing; }
        bool isMap() const { return kind() == Kind::Map; }
        bool isList() const { return kind() == Kind::List; }
        bool isString() const { return kind() == Kind::String; }
        // Of a string, number or bool, else empty
        std::string_view text() const { return m_tree ? node().text : std::string_view(); }
        // false: no number
        bool number(double *out) const;
        // Python: not None, False, 0 or empty
        bool isTrue() const;
        // Of a map; the last one counts
        Value operator[](std::string_view key) const;
        std::string_view key() const { return m_tree ? node().key : std::string_view(); }
        // Of a list or map: first(), then next()
        Value first() const { return at(m_tree ? node().first : 0); }
        Value next() const { return at(m_tree ? node().next : 0); }
        explicit operator bool() const { return m_tree != nullptr; }

    private:
        friend class Tree;
        Value(const Tree *tree, std::uint32_t index) : m_tree(tree), m_index(index) {}
        const Node &node() const { return m_tree->m_nodes[m_index]; }
        Value at(std::uint32_t index) const { return index ? Value(m_tree, index) : Value(); }

        const Tree *m_tree = nullptr;
        std::uint32_t m_index = 0;
    };

    // Both change text and point into it
    // false: damaged, or not supported
    bool parseJson(std::string *text);
    // Without anchors, tags, several documents
    bool parseYaml(std::string *text);
    Value root() const { return m_nodes.empty() ? Value() : Value(this, 0); }

private:
    friend class TreeBuilder;

    std::vector<Node> m_nodes;
};

// Fills a tree, for the parsers
class TreeBuilder
{
public:
    using Kind = Tree::Kind;

    explicit TreeBuilder(Tree *tree) : m_nodes(tree->m_nodes) { m_nodes.clear(); }

    // Behind last in parent; the first: root
    // At the limit: the last one again
    std::uint32_t add(std::uint32_t parent, std::uint32_t *last, std::string_view key);
    bool isFull() const { return m_nodes.size() >= MaxNodes; }
    void set(std::uint32_t node, Kind kind, std::string_view text = {})
    {
        m_nodes[node].kind = kind;
        m_nodes[node].text = text;
    }

private:
    static constexpr std::size_t MaxNodes = 50000; // 1.4 MB on a display

    std::vector<Tree::Node> &m_nodes;
};

// isUtf8(), quicker for plain ASCII
bool isText(const std::string &text);
// A code point as UTF-8, up to 4
std::size_t putUtf8(char32_t c, char *out);
// Decimal text of JSON or YAML, exact
bool numberFrom(std::string_view text, double *out);
// As Python's json writes it
std::string pythonNumber(double value);

} // namespace osc
#endif // OSC_DATA_PROJECTS

#endif // OSC_TREE_H

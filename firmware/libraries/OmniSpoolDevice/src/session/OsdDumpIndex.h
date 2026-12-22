#ifndef OSD_DUMPINDEX_H
#define OSD_DUMPINDEX_H

#include <OmniSpoolCore.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace osd {

// Material, type and color of the shipped dumps
// Reads the "materials" of index.json in pieces
class DumpIndex
{
public:
    // Its children in the next table
    struct Node
    {
        std::uint32_t name = 0;
        std::uint32_t first = 0, count = 0;
    };

    explicit DumpIndex(osc::JsonParser parse) : m_parse(std::move(parse)) {}

    void clear();
    // false: enough read, or bad
    bool feed(const char *data, std::size_t size);
    bool isRead() const { return m_state == State::Done; }

    // Materials > types > colors > UIDs
    const std::vector<Node> &materials() const { return m_materials; }
    const std::vector<Node> &types() const { return m_types; }
    const std::vector<Node> &colors() const { return m_colors; }
    const char *name(const Node &node) const { return m_names.c_str() + node.name; }
    std::string uid(std::size_t index) const;
    std::size_t uidCount() const { return m_uids.size(); }
    std::size_t uidsOfType(const Node &type) const;
    std::size_t uidsOfMaterial(const Node &material) const;

private:
    enum class State { Value, FirstValue, Key, FirstKey, Colon, Next, Done, Bad };

    bool take(char c);
    bool takeText();
    bool open(char bracket);
    bool close(char bracket);
    bool addColor();
    bool addUid();
    bool decode(std::string *text) const;
    std::uint32_t addName(const std::string &name);
    bool isWanted() const { return m_wanted == m_open.size(); }

    osc::JsonParser m_parse;
    State m_state = State::Value;
    std::string m_open;      // brackets
    std::size_t m_wanted = 0; // of them on the way to the UIDs
    std::string m_text, m_key;
    bool m_quoted = false, m_escaped = false, m_scalar = false;
    std::string m_names; // each ends with 0
    std::vector<Node> m_materials, m_types, m_colors;
    std::vector<std::uint32_t> m_uids;
};

} // namespace osd

#endif // OSD_DUMPINDEX_H

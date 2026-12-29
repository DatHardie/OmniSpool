#ifndef OSC_BAMBUTREE_H
#define OSC_BAMBUTREE_H

#include "OscFeatures.h"
#include "OscFiles.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#if OSC_DATA_PROJECTS
namespace osc::bambu {

// Material, type and color of the collected dumps
// From the paths of the Bambu-Lab-RFID-Library:
// <material>/<type>/<color>/<UID>[ - 250g]/*-dump.bin
// One dump per UID folder; others are read
class DumpTree
{
public:
    // Its children in the next table
    struct Node
    {
        std::uint32_t name = 0;
        std::uint32_t first = 0, count = 0;
    };
    enum class Step { More, Done, Failed }; // Failed: not readable

    explicit DumpTree(const Files &files) : m_files(files) {} // files outlives it

    // Until it is no longer More
    // 256 folders each; the first reads their list
    Step step();

    // Materials > types > colors > UIDs, sorted
    // Each UID once
    const std::vector<Node> &materials() const { return m_materials; }
    const std::vector<Node> &types() const { return m_types; }
    const std::vector<Node> &colors() const { return m_colors; }
    std::size_t count() const { return m_uids.size(); }
    const char *name(const Node &node) const { return m_names.c_str() + node.name; }
    std::string uid(std::size_t index) const;

private:
    bool addFolder(const std::string &path);
    bool isNew(std::uint32_t uid);
    bool addUid(const std::string_view (&names)[3], std::uint32_t uid);

    const Files &m_files;
    std::size_t m_next = 0;
    bool m_failed = false;
    std::string m_names; // each ends with 0
    std::vector<Node> m_materials, m_types, m_colors;
    std::vector<std::uint32_t> m_uids;
    std::vector<std::uint32_t> m_known; // hash table; 0: free
};

} // namespace osc::bambu
#endif // OSC_DATA_PROJECTS

#endif // OSC_BAMBUTREE_H

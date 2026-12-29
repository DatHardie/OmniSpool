#ifndef OSD_FILAMENTLIST_H
#define OSD_FILAMENTLIST_H

#include "OsdFilaments.h"

#include <OscMakers.h>

#include <cstddef>
#include <memory>
#include <set>
#include <string>
#include <vector>

// Makers and their products as a table
// For the generator of OsdFilamentData.cpp and the device
namespace osd::filaments {

using Product = osc::makers::Product;
using Brand = osc::makers::Maker;

class Builder
{
public:
    Builder();
    Builder(const Builder &) = delete;
    Builder &operator=(const Builder &) = delete;

    // What does not fit stays out; problem: why
    // false: more than a table can hold
    bool add(const Brand &brand, std::string *problem = nullptr);
    // Valid until the next add()
    Table table() const;

private:
    struct Less
    {
        const std::vector<Values> *all;
        bool operator()(std::uint16_t a, std::uint16_t b) const;
    };

    const char *keep(const std::string &text);

    std::vector<Maker> m_makers;
    std::vector<Material> m_materials;
    std::vector<Color> m_colors;
    std::vector<Values> m_values;
    std::set<std::uint16_t, Less> m_known; // of m_values, each once
    std::vector<std::unique_ptr<char[]>> m_texts;
    std::size_t m_blockSize = 0, m_room = 0; // of the last one
    std::size_t m_bytes = 0;                  // of all
};

} // namespace osd::filaments

#endif // OSD_FILAMENTLIST_H

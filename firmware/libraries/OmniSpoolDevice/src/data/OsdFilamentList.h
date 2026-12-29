#ifndef OSD_FILAMENTLIST_H
#define OSD_FILAMENTLIST_H

#include "OsdFilaments.h"

#include <OscMakers.h>

#include <climits>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <utility>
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

// One of "manufacturers" in filament_db.json
// Value: see OscSpoolmanJson.h, members()
template <typename Value>
bool readBrand(const Value &value, Brand *brand)
{
    const auto text = [](const Value &v) { return v.isString() ? v.text() : std::string(); };
    const auto number = [](const Value &v) { return v.isNumber() ? v.number() : 0; };
    const auto whole = [number](const Value &v) {
        const double n = number(v);
        return n == std::floor(n) && std::fabs(n) <= INT_MAX ? static_cast<int>(n) : 0;
    };
    const auto range = [whole](const Value &v, int *from, int *to) {
        std::vector<int> ends;
        v.each([&](const Value &end) {
            ends.push_back(whole(end));
            return ends.size() < 3;
        });
        if (ends.size() == 2) {
            *from = ends[0];
            *to = ends[1];
        }
    };
    const auto readProduct = [&](std::string_view key, const Value &v, Product *p) {
        if (key == "name")
            p->name = text(v);
        else if (key == "material")
            p->material = text(v);
        else if (key == "hex")
            p->hex = text(v);
        else if (key == "temp")
            range(v, &p->minTemp, &p->maxTemp);
        else if (key == "bed_temp")
            range(v, &p->minBed, &p->maxBed);
        else if (key == "density")
            p->density = number(v);
        else if (key == "weights")
            v.each([&](const Value &weight) {
                p->weights.push_back(whole(weight));
                return true;
            });
        else if (key == "diameters")
            v.each([&](const Value &diameter) {
                p->diameters.push_back(number(diameter));
                return true;
            });
        else if (key == "spool_weights" && v.isObject())
            v.members([&](std::string_view weight, const Value &spool) {
                p->spools.emplace_back(std::atoi(std::string(weight).c_str()), number(spool));
            });
    };
    if (!value.isObject())
        return false;
    value.members([&](std::string_view key, const Value &v) {
        if (key == "name")
            brand->name = text(v);
        else if (key == "materials")
            v.each([&](const Value &material) {
                brand->materials.push_back(text(material));
                return true;
            });
        else if (key == "colors")
            v.each([&](const Value &color) {
                brand->products.emplace_back();
                if (color.isObject())
                    color.members([&](std::string_view name, const Value &c) { readProduct(name, c, &brand->products.back()); });
                return true;
            });
    });
    return true;
}

} // namespace osd::filaments

#endif // OSD_FILAMENTLIST_H

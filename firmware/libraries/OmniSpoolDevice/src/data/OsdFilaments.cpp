#include "OsdFilaments.h"

#include <OscFilamentTag.h>

#include <cstdio>

namespace osd::filaments {

namespace {

Range cut(uint16_t first, uint16_t count, uint16_t size)
{
    if (first >= size)
        return {};
    return {first, static_cast<uint16_t>(count < size - first ? count : size - first)};
}

} // namespace

Range materials(const Table &t, int maker)
{
    if (maker < 0 || maker >= t.makerCount)
        return {};
    return cut(t.makers[maker].first, t.makers[maker].count, t.materialCount);
}

Range colors(const Table &t, int material)
{
    if (material < 0 || material >= t.materialCount)
        return {};
    return cut(t.materials[material].first, t.materials[material].count, t.colorCount);
}

const Values *values(const Table &t, int color)
{
    if (color < 0 || color >= t.colorCount || t.colors[color].values >= t.valueCount)
        return nullptr;
    return &t.values[t.colors[color].values];
}

int findMaker(const Table &t, const std::string &name)
{
    for (int i = 0; i < t.makerCount; ++i) {
        if (name == t.makers[i].name)
            return i;
    }
    // Typed without capitals or umlauts
    for (int i = 0; i < t.makerCount && !fold(name).empty(); ++i) {
        if (osc::filamenttag::sameBrand(name, t.makers[i].name))
            return i;
    }
    return -1;
}

std::string hex(const Color &color)
{
    if (color.digits != 6 && color.digits != 8)
        return {};
    char text[9];
    std::snprintf(text, sizeof text, "%0*lX", color.digits, static_cast<unsigned long>(color.code));
    return text;
}

std::vector<uint16_t> searchMakers(const Table &t, const std::string &text)
{
    const std::string wanted = fold(text);
    std::vector<uint16_t> found;
    for (uint16_t i = 0; i < t.makerCount; ++i) {
        if (fold(t.makers[i].name).find(wanted) != std::string::npos)
            found.push_back(i);
    }
    return found;
}

std::vector<uint16_t> searchColors(const Table &t, Range range, const std::string &text)
{
    const std::string wanted = fold(text);
    std::vector<uint16_t> found;
    range = cut(range.first, range.count, t.colorCount);
    for (uint16_t i = range.first; i < range.first + range.count; ++i) {
        if (fold(t.colors[i].name).find(wanted) != std::string::npos)
            found.push_back(i);
    }
    return found;
}

} // namespace osd::filaments

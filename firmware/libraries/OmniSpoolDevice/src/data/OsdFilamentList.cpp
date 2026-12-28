#include "OsdFilamentList.h"

#include "OsdJsonText.h"

#include <OscStrings.h>

#include <algorithm>
#include <cstring>

namespace osd::filaments {

namespace {

constexpr std::size_t Max = 65535; // std::uint16_t
constexpr std::size_t TextBlock = 16 * 1024, MaxTexts = 2 * 1024 * 1024;

bool fits(int value, int least)
{
    return value >= least && value <= static_cast<int>(Max);
}

// In units of 1/scale; -1: not exact
int scaled(double value, int scale)
{
    const double units = std::round(value * scale);
    return units >= 0 && units <= Max && std::fabs(value * scale - units) < 1e-6 ? static_cast<int>(units) : -1;
}

std::string pair(int a, int b)
{
    return std::to_string(a) + " to " + std::to_string(b);
}

// refuse: gets what does not fit
template <typename Refuse>
Values valuesOf(const Product &p, Refuse refuse)
{
    Values v = {};
    const auto set = [](std::uint16_t *to, int value) { *to = static_cast<std::uint16_t>(value); };
    const auto range = [&](const char *name, int from, int to, std::uint16_t *min, std::uint16_t *max) {
        if (!fits(from, 0) || !fits(to, 0))
            return refuse(name + pair(from, to));
        set(min, from);
        set(max, to);
    };
    range("temperature ", p.minTemp, p.maxTemp, &v.minTemp, &v.maxTemp);
    range("bed temperature ", p.minBed, p.maxBed, &v.minBed, &v.maxBed);
    if (p.weights.size() > Values::MaxWeights)
        refuse(std::to_string(p.weights.size()) + " weights");
    if (p.diameters.size() > Values::MaxDiameters)
        refuse(std::to_string(p.diameters.size()) + " diameters");
    std::size_t known = 0;
    int next = 0;
    for (const int weight : p.weights) {
        if (next == Values::MaxWeights)
            break;
        if (!fits(weight, 1)) {
            refuse("weight " + std::to_string(weight));
            continue;
        }
        const auto spool = std::find_if(p.spools.begin(), p.spools.end(), [weight](const auto &s) { return s.first == weight; });
        if (spool != p.spools.end()) {
            ++known;
            const int tenths = scaled(spool->second, 10);
            if (tenths < 0)
                refuse("empty spool " + osc::exactNumberText(spool->second));
            else
                set(&v.spools[next], tenths);
        }
        set(&v.weights[next++], weight);
    }
    if (known != p.spools.size())
        refuse("empty spool of a weight not listed");
    next = 0;
    for (const double diameter : p.diameters) {
        const int hundredths = scaled(diameter, 100);
        if (hundredths < 1)
            refuse("diameter " + osc::exactNumberText(diameter));
        else if (next < Values::MaxDiameters)
            set(&v.diameters[next++], hundredths);
    }
    const int density = scaled(p.density, 10000);
    if (density < 0)
        refuse("density " + osc::exactNumberText(p.density));
    else
        set(&v.density, density);
    return v;
}

// false: no color code
bool parseHex(const std::string &hex, std::uint32_t *code)
{
    std::uint32_t value = 0;
    for (const char c : hex) {
        const int digit = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (digit < 0)
            return false;
        value = value << 4 | static_cast<std::uint32_t>(digit);
    }
    *code = value;
    return hex.empty() || hex.size() == 6 || hex.size() == 8;
}

} // namespace

bool Builder::Less::operator()(std::uint16_t a, std::uint16_t b) const
{
    static_assert(sizeof(Values) % sizeof(std::uint16_t) == 0 && alignof(Values) == alignof(std::uint16_t), "no gaps");
    return std::memcmp(&(*all)[a], &(*all)[b], sizeof(Values)) < 0;
}

Builder::Builder() : m_known(Less{&m_values})
{
}

// Blocks stay in place while the list grows
const char *Builder::keep(const std::string &text)
{
    const std::size_t size = text.size() + 1;
    if (size > m_room) {
        m_room = std::max(size, TextBlock);
        m_texts.emplace_back(new char[m_room]);
        m_blockSize = m_room;
    }
    char *const at = m_texts.back().get() + (m_blockSize - m_room);
    std::memcpy(at, text.c_str(), size);
    m_room -= size;
    m_bytes += size;
    return at;
}

bool Builder::add(const Brand &brand, std::string *problem)
{
    const auto refuse = [&](const std::string &what) {
        if (problem && problem->empty())
            *problem = brand.name + what;
    };
    const auto count = [](const auto &list) { return static_cast<std::uint16_t>(list.size()); };
    if (m_makers.size() == Max || m_materials.size() + brand.materials.size() > Max
        || m_colors.size() + brand.products.size() > Max)
        return false;
    m_makers.push_back({keep(brand.name), count(m_materials), count(brand.materials)});
    std::size_t listed = 0;
    for (const std::string &material : brand.materials) {
        const std::uint16_t first = count(m_colors);
        for (const Product &p : brand.products) {
            if (p.material != material || m_colors.size() == Max)
                continue;
            ++listed;
            std::uint32_t code = 0;
            const bool coded = parseHex(p.hex, &code);
            if (!coded)
                refuse(' ' + p.name + ": color code \"" + p.hex + '"');
            m_values.push_back(valuesOf(p, [&](const std::string &why) {
                refuse(' ' + p.material + ' ' + p.name + ": " + why + " does not fit");
            }));
            if (m_values.size() > Max)
                return false;
            const auto known = m_known.insert(static_cast<std::uint16_t>(m_values.size() - 1));
            if (!known.second)
                m_values.pop_back();
            m_colors.push_back({keep(p.name), coded ? code : 0, *known.first,
                                static_cast<std::uint8_t>(coded ? p.hex.size() : 0)});
        }
        m_materials.push_back({keep(material), first, static_cast<std::uint16_t>(m_colors.size() - first)});
    }
    if (listed != brand.products.size())
        refuse(": materials do not match the colors");
    return m_bytes <= MaxTexts;
}

Table Builder::table() const
{
    const auto count = [](const auto &list) { return static_cast<std::uint16_t>(list.size()); };
    return {m_makers.data(), m_materials.data(), m_colors.data(), m_values.data(),
            count(m_makers), count(m_materials), count(m_colors), count(m_values)};
}

bool parseBrand(const std::string &json, Brand *brand)
{
    bool good = osc::isUtf8(json);
    const std::size_t end = json.find_last_not_of(" \t\r\n") + 1; // 0: none
    return good && readBrand(JsonText(std::string_view(json).substr(0, end), &good), brand) && good;
}

} // namespace osd::filaments

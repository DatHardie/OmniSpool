#include "OscTigerDb.h"

#include <algorithm>

namespace osc::tigerdb {
namespace {

constexpr int Version = 1;

class Fields
{
public:
    explicit Fields(std::string_view line)
    {
        for (;;) {
            const std::size_t tab = line.find('\t');
            m_fields.push_back(line.substr(0, tab));
            if (tab == std::string_view::npos)
                break;
            line.remove_prefix(tab + 1);
        }
    }
    std::string text(std::size_t i) const { return i < m_fields.size() ? std::string(m_fields[i]) : std::string(); }
    template <typename T>
    bool number(std::size_t i, T *out) const
    {
        return i < m_fields.size() && wholeFrom(m_fields[i], out);
    }

private:
    std::vector<std::string_view> m_fields;
};

std::string line(std::initializer_list<std::string> fields)
{
    std::string out;
    for (const std::string &f : fields)
        out += (out.empty() ? "" : "\t") + f;
    return out + '\n';
}

template <typename T>
std::string num(T value)
{
    return std::to_string(value);
}

template <typename T, typename Id>
const T *find(const std::vector<T> &list, Id id)
{
    const auto it = std::find_if(list.begin(), list.end(), [id](const T &t) { return t.id == id; });
    return it == list.end() ? nullptr : &*it;
}

} // namespace

void fillFromMaterial(tiger::Data *data, const Material &material)
{
    data->nozzleMin = static_cast<std::uint16_t>(material.nozzleMin);
    data->nozzleMax = static_cast<std::uint16_t>(material.nozzleMax);
    data->bedMin = static_cast<std::uint8_t>(material.bedMin);
    data->bedMax = static_cast<std::uint8_t>(material.bedMax);
    data->dryTemp = static_cast<std::uint8_t>(material.dryTemp);
    data->dryTime = static_cast<std::uint8_t>(material.dryTime);
}

const Material *Tables::material(std::uint16_t id) const
{
    return find(materials, id);
}

const Aspect *Tables::aspect(std::uint8_t id) const
{
    return find(aspects, id);
}

const Brand *Tables::brand(std::uint16_t id) const
{
    return find(brands, id);
}

const BrandFile *Tables::file(std::uint16_t id) const
{
    const auto it = std::find_if(files.begin(), files.end(), [id](const BrandFile &f) { return f.brand == id; });
    return it == files.end() ? nullptr : &*it;
}

#if OSC_FEATURE_PC_EXTRAS
// README, section 2.5: the second aspect counts first
int Tables::colorCount(const tiger::Data &d) const
{
    const Aspect *two = aspect(d.aspect2);
    if (two && two->colors > 1)
        return two->colors;
    const Aspect *one = aspect(d.aspect1);
    return one && one->colors > 1 ? one->colors : 1;
}
#endif // OSC_FEATURE_PC_EXTRAS

std::string tablesText(const Tables &t)
{
    std::string out = line({"tigertag", num(Version), t.date});
    for (const Material &m : t.materials)
        out += line({"material", num(m.id), num(m.type), m.name, m.family, num(m.nozzleMin), num(m.nozzleMax),
                     num(m.dryTemp), num(m.dryTime), num(m.bedMin), num(m.bedMax)});
    for (const Aspect &a : t.aspects)
        out += line({"aspect", num(a.id), num(a.colors), a.name});
    for (const Brand &b : t.brands)
        out += line({"brand", num(b.id), num(int(b.filament)), b.name});
    return out;
}

bool parseTables(std::string_view text, Tables *out)
{
    *out = {};
    while (!text.empty()) {
        const std::size_t end = text.find('\n');
        const Fields f(text.substr(0, end));
        text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);
        const std::string kind = f.text(0);
        if (out->date.empty()) {
            int version = 0;
            if (kind != "tigertag" || !f.number(1, &version) || version != Version || f.text(2).empty())
                return false;
            out->date = f.text(2);
        } else if (kind == "material") {
            Material m;
            if (!f.number(1, &m.id) || !f.number(2, &m.type) || !f.number(5, &m.nozzleMin)
                || !f.number(6, &m.nozzleMax) || !f.number(7, &m.dryTemp) || !f.number(8, &m.dryTime)
                || !f.number(9, &m.bedMin) || !f.number(10, &m.bedMax))
                return false;
            m.name = f.text(3);
            m.family = f.text(4);
            out->materials.push_back(std::move(m));
        } else if (kind == "aspect") {
            Aspect a;
            if (!f.number(1, &a.id) || !f.number(2, &a.colors))
                return false;
            a.name = f.text(3);
            out->aspects.push_back(std::move(a));
        } else if (kind == "brand") {
            Brand b;
            int filament = 0;
            if (!f.number(1, &b.id) || !f.number(2, &filament))
                return false;
            b.filament = filament != 0;
            b.name = f.text(3);
            out->brands.push_back(std::move(b));
        }
    }
    return out->isValid();
}

} // namespace osc::tigerdb

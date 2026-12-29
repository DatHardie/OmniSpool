#include "OscTigerDb.h"
#include "OscStrings.h"

#include <algorithm>
#include <limits>

namespace osc::tigerdb {
namespace {

constexpr int Version = 1;

class Fields
{
public:
    explicit Fields(std::string_view line)
    {
        if (!line.empty() && line.back() == '\r') // checked out on Windows
            line.remove_suffix(1);
        for (;;) {
            const std::size_t tab = line.find('\t');
            m_fields.push_back(line.substr(0, tab));
            if (tab == std::string_view::npos)
                break;
            line.remove_prefix(tab + 1);
        }
    }
    std::size_t count() const { return m_fields.size(); }
    std::string text(std::size_t i) const { return i < m_fields.size() ? std::string(m_fields[i]) : std::string(); }
    template <typename T>
    bool number(std::size_t i, T *out, std::uint32_t max = std::numeric_limits<T>::max()) const
    {
        return i < m_fields.size() && wholeFrom(m_fields[i], out, max);
    }
    // RRGGBB, empty: black
    bool color(std::size_t i, tiger::Rgb *out) const
    {
        Bytes b;
        if (i < m_fields.size() && m_fields[i].empty())
            return true;
        if (!fromHex(text(i), &b) || b.size() != out->size())
            return false;
        std::copy(b.begin(), b.end(), out->begin());
        return true;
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

std::string colorText(const tiger::Rgb &c)
{
    return toHex(Bytes(c.begin(), c.end()));
}

template <typename T, typename Id>
const T *find(const std::vector<T> &list, Id id)
{
    const auto it = std::find_if(list.begin(), list.end(), [id](const T &t) { return t.id == id; });
    return it == list.end() ? nullptr : &*it;
}

} // namespace

bool isSourceName(std::string_view name)
{
    return name.size() > 5 && name.size() <= 64 && name.compare(name.size() - 5, 5, ".json") == 0
           && std::all_of(name.begin(), name.end() - 5, [](char c) {
                  return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
              });
}

std::string memberText(const std::string &json, const std::string &key)
{
    int depth = 0;
    bool quoted = false, escaped = false, found = false;
    std::size_t begin = 0; // of the string or the member
    for (std::size_t i = 0; i < json.size(); ++i) {
        const char c = json[i];
        if (quoted) {
            if (escaped)
                escaped = false;
            else if (c == '\\')
                escaped = true;
            else if (c == '"') {
                quoted = false;
                if (depth == 1 && json.compare(begin, i - begin, key) == 0) {
                    const std::size_t next = json.find_first_not_of(" \t\r\n", i + 1);
                    if (next == std::string::npos || json[next] != ':')
                        continue; // a value
                    const std::size_t value = json.find_first_not_of(" \t\r\n", next + 1);
                    if (value == std::string::npos || json[value] != '{')
                        return {};
                    found = true;
                    begin = i = value;
                    ++depth;
                }
            }
        } else if (c == '"') {
            quoted = true;
            if (!found)
                begin = i + 1;
        } else if (c == '{' || c == '[') {
            ++depth;
        } else if (c == '}' || c == ']') {
            if (--depth == 1 && found)
                return json.substr(begin, i - begin + 1);
        }
    }
    return {};
}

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

std::string fileName(std::uint16_t brand)
{
    return num(brand) + ".tsv";
}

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
    for (const BrandFile &f : t.files)
        out += line({"file", num(f.brand), num(f.products), num(f.bytes), f.sha256, f.source});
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
        } else if (kind == "file") {
            BrandFile b;
            if (!f.number(1, &b.brand) || !f.number(2, &b.products) || !f.number(3, &b.bytes)
                || f.text(4).size() != 64 || !isSourceName(f.text(5)))
                return false;
            b.sha256 = f.text(4);
            b.source = f.text(5);
            out->files.push_back(std::move(b));
        }
        // Other lines: from a newer version
    }
    return out->isValid();
}

bool hasBrandFiles(const Tables &tables, const std::function<bool(const std::string &name)> &exists)
{
    return std::all_of(tables.files.begin(), tables.files.end(),
                       [&exists](const BrandFile &f) { return exists(fileName(f.brand)); });
}

std::string productLine(const Product &p)
{
    const tiger::Data &d = p.data;
    const auto extra = [](const tiger::Rgb &c) { return c == tiger::Rgb{} ? std::string() : colorText(c); };
    return line({num(p.id), p.series, p.name, p.sku, num(d.material), num(d.aspect1), num(d.aspect2), num(d.diameter),
                 num(d.measure), num(d.nozzleMin), num(d.nozzleMax), num(d.dryTemp), num(d.dryTime), num(d.bedMin),
                 num(d.bedMax), colorText(d.color), num(d.alpha), extra(d.color2), extra(d.color3)});
}

bool parseProduct(std::string_view text, Product *p)
{
    *p = {};
    const Fields f(text);
    tiger::Data &d = p->data;
    p->series = f.text(1);
    p->name = f.text(2);
    p->sku = f.text(3);
    d.kind = tiger::Kind::Plus;
    const bool ok = f.count() >= 19 && f.number(0, &p->id) && f.number(4, &d.material) && f.number(5, &d.aspect1)
                    && f.number(6, &d.aspect2) && f.number(7, &d.diameter) && f.number(8, &d.measure, 0xFFFFFF)
                    && f.number(9, &d.nozzleMin) && f.number(10, &d.nozzleMax) && f.number(11, &d.dryTemp)
                    && f.number(12, &d.dryTime) && f.number(13, &d.bedMin) && f.number(14, &d.bedMax)
                    && f.color(15, &d.color) && f.number(16, &d.alpha) && f.color(17, &d.color2)
                    && f.color(18, &d.color3);
    d.product = p->id;
    d.available = d.measure;
    return ok && p->id != 0 && p->id != tiger::NoProduct;
}

} // namespace osc::tigerdb

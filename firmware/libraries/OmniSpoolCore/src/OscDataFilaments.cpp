#include "OscDataProjects.h"

#if OSC_DATA_PROJECTS
#include "OscJson.h"
#include "OscMakers.h"
#include "OscStrings.h"
#include "OscTree.h"

#include <algorithm>
#include <array>
#include <deque>
#include <optional>
#include <set>

// SpoolmanDB and the OpenPrintTag database, one output
// Step by step as tools/parsers/spoolmandb.py and openprinttagdb.py
namespace osc::database {
namespace {

using Value = Tree::Value;

// str.lower() of Python for European letters
std::string lowered(std::string_view text)
{
    std::string out;
    out.reserve(text.size());
    for (std::size_t i = 0; i < text.size(); ++i) {
        const auto a = static_cast<unsigned char>(text[i]);
        if (a < 0xC3 || a > 0xD0 || i + 1 >= text.size()) {
            out += a >= 'A' && a <= 'Z' ? char(a + 32) : char(a);
            continue;
        }
        char32_t c = char32_t(a & 0x1F) << 6 | (static_cast<unsigned char>(text[++i]) & 0x3F);
        const bool even = c % 2 == 0;
        if ((c >= 0xC0 && c <= 0xDE && c != 0xD7) || (c >= 0x391 && c <= 0x3AB) || (c >= 0x410 && c <= 0x42F))
            c += 32;
        else if ((c >= 0x100 && c <= 0x137 && c != 0x130) || (c >= 0x14A && c <= 0x177))
            c += even ? 1 : 0;
        else if ((c >= 0x139 && c <= 0x148) || (c >= 0x179 && c <= 0x17E))
            c += even ? 0 : 1;
        else if (c == 0x178)
            c = 0xFF;
        else if (c >= 0x400 && c <= 0x40F)
            c += 80;
        else if (c == 0x386 || (c >= 0x388 && c <= 0x38A))
            c += c == 0x386 ? 38 : 37;
        else if (c == 0x38C || c == 0x38E || c == 0x38F)
            c += c == 0x38C ? 64 : 63;
        char bytes[4];
        out.append(bytes, putUtf8(c, bytes));
    }
    return out;
}

// Whole; out of range as if missing
std::int32_t whole(double value)
{
    return value > -1e9 && value < 1e9 ? std::int32_t(value) : 0;
}

std::int32_t degrees(const Value &value)
{
    double n = 0;
    return value.number(&n) ? whole(n) : 0;
}

// 0: none
std::int32_t grams(const Value &value)
{
    double n = 0;
    return value.number(&n) && n > 0 ? whole(n + 0.5) : 0;
}

// What a source tells beside name, material, color
struct Extras
{
    struct Range
    {
        std::int32_t low = 0, high = 0; // high 0: none
        bool operator!=(const Range &o) const { return low != o.low || high != o.high; }
    };
    struct Spool
    {
        std::int32_t weight = 0;
        std::optional<double> empty; // none: sources disagree
    };
    Range temp, bed;
    double density = 0; // 0: none
    std::vector<Spool> spools;
    std::vector<std::int32_t> weights; // sorted, each once
    std::vector<double> diameters;

    void addSpool(std::int32_t weight, std::optional<double> empty)
    {
        const auto it = std::find_if(spools.begin(), spools.end(), [weight](const Spool &s) { return s.weight == weight; });
        if (it == spools.end())
            spools.push_back({weight, empty});
        else if (it->empty != empty)
            it->empty.reset();
    }
    // One of "weights"; 0: not usable
    void addWeight(std::int32_t weight, std::optional<double> empty)
    {
        if (weight == 0)
            return;
        weights.push_back(weight);
        if (empty)
            addSpool(weight, empty);
    }
};

template <typename T>
void sortUnique(std::vector<T> *list)
{
    std::sort(list->begin(), list->end());
    list->erase(std::unique(list->begin(), list->end()), list->end());
}

// One of "manufacturers"
class Maker
{
public:
    void add(std::string_view name, std::string_view material, std::string_view hex, std::size_t variants,
             const Extras &extras)
    {
        const auto known = std::find_if(m_materials.begin(), m_materials.end(),
                                        [material](const Material &m) { return m.name == material; });
        if (known == m_materials.end())
            m_materials.push_back({material, variants});
        else
            known->variants += variants;
        // In the order of the output
        constexpr char End = '\0';
        std::string key = lowered(material) + End + lowered(name) + End;
        key.append(hex).append(1, End).append(material).append(1, End).append(name);
        Color &color = m_colors.try_emplace(std::move(key), Color{name, material, hex, {}, {}, {}}).first->second;
        merge(&color, extras);
    }

    void write(std::string_view name, std::string *out) const
    {
        *out += "{\"name\":" + jsonQuoted(std::string(name)) + ",\"materials\":[";
        const std::vector<std::string_view> materials = sortedMaterials();
        for (const std::string_view &m : materials)
            *out += (&m == &materials.front() ? "" : ",") + jsonQuoted(std::string(m));
        *out += "],\"colors\":[";
        bool first = true;
        for (const auto &color : m_colors) {
            *out += first ? "" : ",";
            first = false;
            write(color.second, out);
        }
        *out += "]}";
    }

    // Moves the next ones there; false: all moved
    bool move(std::size_t count, makers::Maker *out)
    {
        if (out->materials.empty()) {
            const std::vector<std::string_view> materials = sortedMaterials();
            out->materials.assign(materials.begin(), materials.end());
            out->products.reserve(m_colors.size());
        }
        for (; count > 0 && !m_colors.empty(); --count) {
            out->products.emplace_back();
            write(m_colors.begin()->second, &out->products.back());
            m_colors.erase(m_colors.begin());
        }
        return !m_colors.empty();
    }

private:
    enum Field : std::uint8_t { Temp, Bed, Density, Weights, Diameters, Fields };
    struct Material
    {
        std::string_view name;
        std::size_t variants = 0;
    };
    struct Color
    {
        std::string_view name, material, hex;
        Extras extras;
        std::vector<Field> order; // as they came
        std::array<bool, Fields> disputed;
    };

    // Same color in several blocks: merges the lists
    static void merge(Color *color, const Extras &more)
    {
        Extras &have = color->extras;
        const auto isNew = [color](Field field) {
            const bool known = std::find(color->order.begin(), color->order.end(), field) != color->order.end();
            if (!known)
                color->order.push_back(field);
            return !known;
        };
        const auto one = [&](Field field, bool given, auto *value, const auto &other) {
            if (!given)
                return;
            if (isNew(field))
                *value = other;
            else if (*value != other)
                color->disputed[field] = true; // the value stays empty
        };
        one(Temp, more.temp.high != 0, &have.temp, more.temp);
        one(Bed, more.bed.high != 0, &have.bed, more.bed);
        one(Density, more.density != 0, &have.density, more.density);
        const auto all = [&](Field field, auto *list, const auto &others) {
            if (others.empty())
                return;
            isNew(field);
            list->insert(list->end(), others.begin(), others.end());
            sortUnique(list);
        };
        all(Weights, &have.weights, more.weights);
        all(Diameters, &have.diameters, more.diameters);
        for (const Extras::Spool &s : more.spools)
            have.addSpool(s.weight, s.empty);
    }

    // By number of variants, then by name
    std::vector<std::string_view> sortedMaterials() const
    {
        std::vector<std::pair<std::string, const Material *>> materials;
        for (const Material &m : m_materials)
            materials.emplace_back(lowered(m.name), &m);
        std::stable_sort(materials.begin(), materials.end(), [](const auto &a, const auto &b) {
            const std::size_t x = a.second->variants, y = b.second->variants;
            return x != y ? x > y : a.first < b.first;
        });
        std::vector<std::string_view> names;
        for (const auto &m : materials)
            names.push_back(m.second->name);
        return names;
    }

    static void write(const Color &c, makers::Product *out)
    {
        const Extras &e = c.extras;
        out->name = c.name;
        out->material = c.material;
        out->hex = c.hex;
        if (!c.disputed[Temp]) {
            out->minTemp = e.temp.low;
            out->maxTemp = e.temp.high;
        }
        if (!c.disputed[Bed]) {
            out->minBed = e.bed.low;
            out->maxBed = e.bed.high;
        }
        out->density = c.disputed[Density] ? 0 : e.density;
        out->weights.assign(e.weights.begin(), e.weights.end());
        out->diameters = e.diameters;
        for (const Extras::Spool &s : e.spools) {
            if (s.empty)
                out->spools.emplace_back(s.weight, *s.empty);
        }
    }

    static void write(const Color &c, std::string *out)
    {
        const Extras &e = c.extras;
        *out += "{\"name\":" + jsonQuoted(std::string(c.name)) + ",\"material\":" + jsonQuoted(std::string(c.material))
                + ",\"hex\":" + jsonQuoted(std::string(c.hex));
        const auto range = [out](const char *key, const Extras::Range &r) {
            *out += key + std::to_string(r.low) + ',' + std::to_string(r.high) + ']';
        };
        const auto list = [out](const char *key, const auto &values) {
            *out += key;
            for (const auto &v : values)
                *out += (&v == &values.front() ? "" : ",") + pythonNumber(double(v));
            *out += ']';
        };
        for (const Field field : c.order) {
            if (c.disputed[field])
                continue;
            if (field == Temp)
                range(",\"temp\":[", e.temp);
            else if (field == Bed)
                range(",\"bed_temp\":[", e.bed);
            else if (field == Density)
                *out += ",\"density\":" + pythonNumber(e.density);
            else if (field == Weights)
                list(",\"weights\":[", e.weights);
            else
                list(",\"diameters\":[", e.diameters);
        }
        bool any = false;
        for (const Extras::Spool &s : e.spools) {
            if (!s.empty)
                continue;
            *out += (any ? ",\"" : ",\"spool_weights\":{\"") + std::to_string(s.weight) + "\":" + pythonNumber(*s.empty);
            any = true;
        }
        *out += any ? "}}" : "}";
    }

    std::vector<Material> m_materials; // as they came
    std::map<std::string, Color> m_colors;
};

} // namespace

// What both have: makers, one per step
class FilamentConverter : public Converter
{
public:
    std::size_t kept() const override { return m_texts.bytes(); }

    std::size_t finish(const std::string &date, const std::string &commit) override
    {
        m_head = "{\"source\":" + jsonQuoted(std::string(source()) + ", " + commit.substr(0, 7) + ')') + ",\"updated\":"
                 + jsonQuoted(date) + ",\"manufacturers\":[";
        return sort();
    }

    void step(std::size_t number, std::string *out) override
    {
        *out += number == 0 ? m_head : ",";
        begin(number);
        while (add(number, 1000)) {
        }
        m_maker.write(name(number), out);
        m_groups[number].products = {};
        if (number + 1 == m_groups.size())
            *out += "]}";
    }

    // ---- Instead of finish() and step(), for makers::List

    // Instead of take(); true: a maker with products
    // Then products() counts these files
    virtual bool takeName(std::string_view path, std::string *content) = 0;
    // Number of makers, by name
    std::size_t sort()
    {
        if (!collect())
            return 0;
        for (Group &g : m_groups)
            g.order = lowered(g.name);
        std::stable_sort(m_groups.begin(), m_groups.end(), [](const Group &a, const Group &b) { return a.order < b.order; });
        return m_groups.size();
    }
    std::string_view name(std::size_t number) const { return m_groups[number].name; }
    const std::vector<std::uint32_t> &products(std::size_t number) const { return m_groups[number].products; }
    void begin(std::size_t number)
    {
        m_maker = {};
        m_added = 0;
        begin(m_groups[number].products);
    }
    // The next ones; false: that was all
    bool add(std::size_t number, std::size_t count)
    {
        const std::vector<std::uint32_t> &products = m_groups[number].products;
        for (; m_added < products.size() && count > 0; --count)
            add(products[m_added++], &m_maker);
        return m_added < products.size();
    }
    // Afterwards, in parts, too
    bool move(std::size_t count, makers::Maker *out) { return m_maker.move(count, out); }

protected:
    struct Group
    {
        std::string_view name;
        std::vector<std::uint32_t> products;
        std::string order;
    };

    virtual const char *source() const = 0; // for the label
    virtual bool collect() = 0; // fills the groups; false: nothing usable
    virtual void begin(const std::vector<std::uint32_t> &) {} // the products of a maker
    virtual void add(std::uint32_t product, Maker *maker) = 0;

    // The one of this name
    Group &group(std::string_view name)
    {
        const auto it = m_numbers.find(name);
        if (it != m_numbers.end())
            return m_groups[it->second];
        const std::string_view kept = m_texts.keep(name);
        m_numbers.emplace(kept, m_groups.size());
        m_groups.push_back({kept, {}, {}});
        return m_groups.back();
    }
    // trimmed(); the text stays until the next file
    std::string_view trimmedText(std::string_view text)
    {
        const auto isPlain = [](char c) { return c > ' ' && c < 0x7F; };
        if (text.empty() || (isPlain(text.front()) && isPlain(text.back())))
            return text;
        return m_texts.keep(trimmed(std::string(text)));
    }
    // Same text, kept once
    std::string_view once(std::string_view text)
    {
        const auto it = m_known.find(text);
        return it != m_known.end() ? it->first : m_known.emplace(m_texts.keep(text), 0).first->first;
    }

    TextStore m_texts;
    Tree m_tree;

private:
    std::vector<Group> m_groups;
    std::map<std::string_view, std::size_t> m_numbers;
    std::map<std::string_view, int> m_known;
    std::string m_head;
    Maker m_maker;
    std::size_t m_added = 0; // products of it
};

namespace {

// ---- SpoolmanDB

class OpenSpoolConverter : public FilamentConverter
{
public:
    bool wants(std::string_view path) const override
    {
        constexpr std::string_view Dir = "filaments/", End = ".json";
        return path.size() >= Dir.size() + End.size() && path.substr(0, Dir.size()) == Dir
               && path.substr(path.size() - End.size()) == End && path.find('/', Dir.size()) == std::string_view::npos;
    }

    bool take(std::string_view, std::string *content) override
    {
        const Value filaments = m_tree.parseJson(content) ? m_tree.root()["filaments"] : Value();
        std::string_view brand;
        std::string full;
        if (!filaments.isList() || !textOr(m_tree.root()["manufacturer"], "Unknown", &brand))
            return false;
        brand = trimmedText(brand);
        Group *maker = nullptr;
        for (Value f = filaments.first(); f; f = f.next()) {
            std::string_view name, material;
            const Value weights = f["weights"], diameters = f["diameters"], colors = f["colors"];
            if (!f.isMap() || !textOr(f["material"], "Unknown", &material) || !textOr(f["name"], "", &name)
                || !isListOrFalse(weights) || !isListOrFalse(diameters) || (colors && !colors.isList()))
                return false;
            Filament filament;
            if (!extras(f, weights, diameters, &filament.extras))
                return false;
            filament.variants = std::max<std::size_t>(1, count(weights)) * std::max<std::size_t>(1, count(diameters));
            bool any = false;
            for (Value c = colors.first(); c; c = c.next()) {
                std::string_view color, hex;
                const Value code = c["hex"].isTrue() ? c["hex"] : c["hexes"].isTrue() ? c["hexes"].first() : Value();
                if (!c.isMap() || !textOr(c["name"], "", &color) || !textOr(code, "", &hex))
                    return false;
                fill(name, color, &full);
                const std::string_view product = trimmedText(full);
                if (product.empty())
                    continue;
                maker = maker ? maker : &group(brand);
                maker->products.push_back(std::uint32_t(m_products.size()));
                if (!any) // before its products: the next may be damaged
                    m_filaments.push_back(std::move(filament));
                any = true;
                m_products.push_back({m_texts.keep(product), once(trimmedText(material)), m_texts.keep(trimmedText(hex)),
                                      std::uint32_t(m_filaments.size() - 1)});
            }
        }
        return true;
    }

    // The first key names the maker
    bool takeName(std::string_view, std::string *content) override
    {
        std::string_view brand;
        std::size_t at = 0;
        const auto skip = [&at, content](std::string_view what) {
            at = content->find_first_not_of(" \t\r\n", at);
            const bool found = at != std::string::npos && content->compare(at, what.size(), what) == 0;
            at += found ? what.size() : 0;
            return found;
        };
        if (skip("{") && skip("\"manufacturer\"") && skip(":") && skip("\"")) {
            const std::size_t end = content->find_first_of("\"\\", at);
            if (end != std::string::npos && (*content)[end] == '"')
                content->replace(end + 1, std::string::npos, "}");
        }
        if (!m_tree.parseJson(content) || !textOr(m_tree.root()["manufacturer"], "Unknown", &brand))
            return false;
        group(trimmedText(brand)).products.push_back(m_names++);
        return true;
    }

protected:
    const char *source() const override { return "SpoolmanDB (https://github.com/Donkie/SpoolmanDB"; }
    bool collect() override { return !m_products.empty() || m_names > 0; }
    void add(std::uint32_t product, Maker *maker) override
    {
        const Product &p = m_products[product];
        const Filament &f = m_filaments[p.filament];
        maker->add(p.name, p.material, p.hex, f.variants, f.extras);
    }

private:
    struct Filament
    {
        Extras extras;
        std::size_t variants = 1;
    };
    struct Product
    {
        std::string_view name, material, hex;
        std::uint32_t filament = 0;
    };

    // Python: value or fallback; false: no text
    static bool textOr(const Value &value, const char *fallback, std::string_view *out)
    {
        const bool isTrue = value.isTrue();
        *out = isTrue ? value.text() : fallback;
        return !isTrue || value.isString();
    }
    static bool isListOrFalse(const Value &value) { return value.isList() || !value.isTrue(); }
    static std::size_t count(const Value &list)
    {
        std::size_t n = 0;
        for (Value v = list.first(); v; v = v.next())
            ++n;
        return n;
    }
    static void fill(std::string_view name, std::string_view color, std::string *out)
    {
        constexpr std::string_view Place = "{color_name}";
        *out = name;
        for (std::size_t at = 0; (at = out->find(Place, at)) != std::string::npos; at += color.size())
            out->replace(at, Place.size(), color);
    }
    // From <key>_range, else <key>
    static Extras::Range range(const Value &filament, const char *key)
    {
        const Value both = filament[std::string(key) + "_range"];
        if (both.isList() && count(both) == 2) {
            const std::int32_t a = degrees(both.first()), b = degrees(both.first().next());
            if (std::min(a, b) > 0)
                return {std::min(a, b), std::max(a, b)};
        }
        const std::int32_t t = std::max<std::int32_t>(degrees(filament[key]), 0);
        return {t, t};
    }
    static bool extras(const Value &filament, const Value &weights, const Value &diameters, Extras *out)
    {
        out->temp = range(filament, "extruder_temp");
        out->bed = range(filament, "bed_temp");
        double n = 0;
        if (filament["density"].number(&n) && n > 0)
            out->density = n;
        for (Value w = weights.first(); w; w = w.next()) {
            if (!w.isMap() && w.isTrue())
                return false;
            out->addWeight(grams(w["weight"]), w["spool_weight"].number(&n) ? std::optional<double>(n) : std::nullopt);
        }
        for (Value d = diameters.first(); d; d = d.next()) {
            if (d.number(&n) && n != 0)
                out->diameters.push_back(n);
        }
        sortUnique(&out->weights);
        sortUnique(&out->diameters);
        return true;
    }

    std::deque<Product> m_products;
    std::deque<Filament> m_filaments;
    std::uint32_t m_names = 0;
};

// ---- OpenPrintTag database

std::uint64_t hashOf(std::string_view text)
{
    std::uint64_t hash = 0xCBF29CE484222325; // FNV-1a
    for (const char c : text)
        hash = (hash ^ static_cast<unsigned char>(c)) * 0x100000001B3;
    return hash;
}

class OpenPrintTagConverter : public FilamentConverter
{
public:
    bool wants(std::string_view path) const override
    {
        constexpr std::string_view End = ".yaml";
        return partOf(path) != Part::None && path.size() > End.size() && path.substr(path.size() - End.size()) == End;
    }

    bool take(std::string_view path, std::string *content) override
    {
        if (!m_tree.parseYaml(content))
            return false;
        const Value row = m_tree.root(), type = row["class"];
        if (!row.isMap() || (type && !(type.isString() && type.text() == "FFF")))
            return true; // resin
        const std::string_view slug = text(row, "slug");
        const std::uint32_t folder = m_folders.add(path.substr(0, path.rfind('/')));
        double n = 0;
        switch (partOf(path)) {
        case Part::Brands:
            m_brands.push_back({hashOf(slug), folder, m_texts.keep(text(row, "name"))});
            break;
        case Part::Containers:
            m_containers.push_back({hashOf(slug), folder,
                                    row["empty_weight"].number(&n) ? std::optional<double>(n) : std::nullopt});
            break;
        case Part::Packages:
            m_packages.push_back({hashOf(text(row["material"], "slug")), hashOf(text(row["container"], "slug")),
                                  grams(row["nominal_netto_full_weight"]),
                                  row["filament_diameter"].number(&n) && n > 0 && n < 10 ? n : 0, folder});
            break;
        case Part::Materials: {
            Material m;
            const std::string_view name = text(row, "name"), type = text(row, "type");
            const std::string_view material = type.empty() ? text(row, "abbreviation") : type;
            if (name.empty() || material.empty())
                break;
            m.slug = hashOf(slug);
            m.brand = hashOf(text(row["brand"], "slug"));
            m.name = m_texts.keep(name);
            m.material = once(material);
            m.hex = m_texts.keep(hexOf(row));
            const Value properties = row["properties"];
            if (properties["density"].number(&n) && n > 0)
                m.density = n;
            m.temp = range(properties, "min_print_temperature", "max_print_temperature", 1);
            m.bed = range(properties, "min_bed_temperature", "max_bed_temperature", 0);
            m.folder = folder;
            m_materials.push_back(m);
            break;
        }
        case Part::None:
            break;
        }
        return true;
    }

    // The folder has the slug of its brand
    bool takeName(std::string_view path, std::string *content) override
    {
        const std::size_t count = m_materials.size();
        if (!take(path, content) || m_materials.size() == count)
            return false;
        const std::string_view folder = path.substr(0, path.rfind('/'));
        const bool good = m_materials.back().brand == hashOf(folder.substr(folder.rfind('/') + 1));
        if (!good)
            m_materials.pop_back();
        return good;
    }

protected:
    const char *source() const override
    {
        return "OpenPrintTag database (https://github.com/OpenPrintTag/openprinttag-database";
    }

    bool collect() override
    {
        const std::vector<std::uint32_t> places = m_folders.places();
        const auto inOrder = [&places](const auto &a, const auto &b) { return places[a.folder] < places[b.folder]; };
        std::stable_sort(m_brands.begin(), m_brands.end(), inOrder);
        std::stable_sort(m_containers.begin(), m_containers.end(), inOrder);
        std::map<std::uint64_t, std::string_view> brands;
        for (const Brand &b : m_brands)
            brands[b.slug] = b.name;
        for (const Container &c : m_containers)
            m_empty[c.slug] = c.empty;
        for (const Package &p : m_packages)
            m_sold.push_back({p.material, places[p.folder], std::uint32_t(m_sold.size())});
        std::sort(m_sold.begin(), m_sold.end(), [](const Sold &a, const Sold &b) {
            return a.material != b.material ? a.material < b.material : a.place != b.place ? a.place < b.place : a.package < b.package;
        });
        std::vector<std::uint32_t> order(m_materials.size());
        for (std::size_t i = 0; i < order.size(); ++i)
            order[i] = std::uint32_t(i);
        std::sort(order.begin(), order.end(), [&](std::uint32_t a, std::uint32_t b) {
            const std::uint32_t x = m_materials[a].folder, y = m_materials[b].folder;
            return x != y ? places[x] < places[y] : a < b;
        });
        bool any = false;
        for (const std::uint32_t i : order) {
            const auto brand = brands.find(m_materials[i].brand);
            if (brand == brands.end() || brand->second.empty())
                continue;
            group(brand->second).products.push_back(i);
            any = true;
        }
        return any;
    }

    void begin(const std::vector<std::uint32_t> &products) override
    {
        m_codes.clear();
        // One product with two colors: which is right?
        for (const std::uint32_t i : products) {
            const Material &m = m_materials[i];
            const auto known = m_codes.try_emplace({m.name, m.material}, m.hex).first;
            if (known->second != m.hex)
                known->second = {};
        }
    }

    void add(std::uint32_t product, Maker *maker) override
    {
        const Material &m = m_materials[product];
        Extras extras;
        extras.temp = m.temp;
        extras.bed = m.bed;
        extras.density = m.density;
        std::size_t sold = 0;
        const auto first = std::lower_bound(m_sold.begin(), m_sold.end(), m.slug,
                                            [](const Sold &s, std::uint64_t slug) { return s.material < slug; });
        for (auto it = first; it != m_sold.end() && it->material == m.slug; ++it, ++sold) {
            const Package &p = m_packages[it->package];
            const auto empty = m_empty.find(p.container);
            extras.addWeight(p.weight, empty == m_empty.end() ? std::nullopt : empty->second);
            if (p.diameter != 0)
                extras.diameters.push_back(p.diameter);
        }
        sortUnique(&extras.weights);
        sortUnique(&extras.diameters);
        maker->add(m.name, m.material, m_codes.at({m.name, m.material}), std::max<std::size_t>(1, sold), extras);
    }

private:
    enum class Part { None, Brands, Containers, Packages, Materials };
    // Slugs as hash: 36000 texts take too much
    struct Brand
    {
        std::uint64_t slug = 0;
        std::uint32_t folder = 0;
        std::string_view name;
    };
    struct Container
    {
        std::uint64_t slug = 0;
        std::uint32_t folder = 0;
        std::optional<double> empty;
    };
    struct Package
    {
        std::uint64_t material = 0, container = 0;
        std::int32_t weight = 0;
        double diameter = 0; // 0: none
        std::uint32_t folder = 0;
    };
    struct Sold
    {
        std::uint64_t material = 0;
        std::uint32_t place = 0, package = 0; // of its folder; in m_packages
    };
    struct Material
    {
        std::uint64_t slug = 0, brand = 0;
        std::string_view name, material, hex;
        double density = 0;
        Extras::Range temp, bed;
        std::uint32_t folder = 0;
    };

    static Part partOf(std::string_view path)
    {
        const auto in = [path](std::string_view dir) { return path.substr(0, dir.size()) == dir; };
        return in("data/materials/")             ? Part::Materials
               : in("data/material-packages/")   ? Part::Packages
               : in("data/material-containers/") ? Part::Containers
               : in("data/brands/")              ? Part::Brands
                                                 : Part::None;
    }
    std::string_view text(const Value &row, std::string_view key)
    {
        const Value value = row[key];
        return value.isString() ? trimmedText(value.text()) : std::string_view();
    }
    // Only both together
    static Extras::Range range(const Value &properties, const char *min, const char *max, std::int32_t least)
    {
        const std::int32_t low = degrees(properties[min]), high = degrees(properties[max]);
        return low >= least && low <= high ? Extras::Range{low, high} : Extras::Range();
    }
    // #RRGGBB or #RRGGBBAA; without a full alpha
    std::string hexOf(const Value &row)
    {
        const std::string code = upperAscii(std::string(text(row["primary_color"], "color_rgba")));
        if ((code.size() != 7 && code.size() != 9) || code[0] != '#'
            || code.find_first_not_of("0123456789ABCDEF", 1) != std::string::npos)
            return {};
        return code.substr(1, code.size() == 7 || code.compare(7, 2, "FF") == 0 ? 6 : 8);
    }

    Folders m_folders;
    std::vector<Brand> m_brands;
    std::vector<Container> m_containers;
    std::deque<Package> m_packages;
    std::deque<Material> m_materials;
    std::vector<Sold> m_sold; // by material
    std::map<std::uint64_t, std::optional<double>> m_empty;
    std::map<std::pair<std::string_view, std::string_view>, std::string_view> m_codes; // of the maker
};

} // namespace

std::unique_ptr<Converter> openSpoolConverter()
{
    return std::make_unique<OpenSpoolConverter>();
}

std::unique_ptr<Converter> openPrintTagConverter()
{
    return std::make_unique<OpenPrintTagConverter>();
}

} // namespace osc::database

// ---- One maker after another

namespace osc::makers {
namespace {

constexpr std::size_t PieceBytes = 8 * 1024;          // parsed in a step
constexpr std::size_t MaxFolder = 4 * 1024 * 1024;    // 0.8 MB in 2026
constexpr std::size_t PieceProducts = 32;             // added in a step
constexpr std::string_view Filaments = "filaments", Brands = "data/brands", Containers = "data/material-containers",
                           Packages = "data/material-packages", Materials = "data/materials";

bool isIn(std::string_view path, std::string_view base)
{
    return path.substr(0, base.size()) == base && (path.size() == base.size() || path[base.size()] == '/');
}

// Of the folder right below base; empty: elsewhere
std::string_view nameBelow(std::string_view path, std::string_view base)
{
    if (!isIn(path, base) || path.size() == base.size())
        return {};
    path.remove_prefix(base.size() + 1);
    return path.substr(0, path.find('/'));
}

} // namespace

List::List(Source source, const Files &files) : m_source(source), m_files(files)
{
    restart(State::Names);
    addFolders(source == Source::SpoolmanDb ? Filaments : Brands, source == Source::SpoolmanDb);
    if (source == Source::OpenPrintTag)
        addFolders(Materials, true);
}

List::~List() = default;

void List::restart(State state)
{
    m_state = state;
    m_converter.reset(m_source == Source::SpoolmanDb ? new database::OpenSpoolConverter
                                                     : static_cast<database::FilamentConverter *>(new database::OpenPrintTagConverter));
    m_jobs.clear();
    m_ends.clear();
    m_job = m_next = 0;
    m_maker = {};
}

void List::addFolders(std::string_view base, bool isForNames)
{
    for (const std::string &folder : m_files.folders()) {
        if (isIn(folder, base))
            m_jobs.push_back({folder, false, isForNames});
    }
}

void List::open(std::size_t maker)
{
    restart(State::Files);
    m_maker.name = m_names[maker];
    if (m_source == Source::SpoolmanDb) {
        for (const std::string &file : m_places[maker])
            m_jobs.push_back({file, true, false});
        return;
    }
    addFolders(Brands, false);
    addFolders(Containers, false);
    const std::vector<std::string> &folders = m_files.folders();
    std::set<std::string_view> known; // brands with materials
    for (const std::string &folder : folders)
        known.insert(nameBelow(folder, Materials));
    const std::vector<std::string> &own = m_places[maker];
    for (const std::string &folder : folders) {
        // No brand of that name: packages of any
        const std::string_view brand = nameBelow(folder, Packages);
        if (!brand.empty() && (std::find(own.begin(), own.end(), brand) != own.end() || known.count(brand) == 0))
            m_jobs.push_back({folder, false, false});
    }
    for (const std::string &brand : own)
        addFolders(std::string(Materials) + '/' + brand, false);
}

bool List::load(const Job &job)
{
    m_texts.clear();
    m_ends.clear();
    m_next = 0;
    m_path = job.isFile ? job.path : job.path + '/';
    if (job.isFile) {
        const bool read = m_files.read(job.path, [this](const char *data, std::size_t size) {
            m_texts.append(data, size);
            return m_texts.size() <= MaxFolder;
        });
        m_ends.push_back(m_texts.size());
        return read && m_texts.size() <= MaxFolder;
    }
    std::string path = m_path;
    bool fits = true;
    return m_files.each(job.path, [&](std::string_view name, std::string *content) {
        path.replace(m_path.size(), std::string::npos, name);
        if (!m_converter->wants(path))
            return true;
        if (job.isForNames) {
            if (!m_converter->takeName(path, content))
                return true;
            m_found.push_back(m_source == Source::SpoolmanDb ? path : std::string(nameBelow(job.path, Materials)));
            return m_source == Source::SpoolmanDb; // else one is enough
        }
        fits = content->size() <= MaxFolder - m_texts.size();
        if (fits) {
            m_texts += *content;
            m_ends.push_back(m_texts.size());
        }
        return fits;
    }) && fits;
}

// A damaged file only lacks its own products
void List::parse()
{
    std::size_t at = m_next == 0 ? 0 : m_ends[m_next - 1];
    const std::size_t stop = at + PieceBytes;
    for (; m_next < m_ends.size() && at < stop; at = m_ends[m_next++]) {
        m_text.assign(m_texts, at, m_ends[m_next] - at);
        m_converter->take(m_path, &m_text);
    }
}

void List::finishNames()
{
    const std::size_t count = m_converter->sort();
    m_names.clear();
    m_places.assign(count, {});
    for (std::size_t i = 0; i < count; ++i) {
        m_names.emplace_back(m_converter->name(i));
        for (const std::uint32_t file : m_converter->products(i))
            m_places[i].push_back(m_found[file]);
    }
    m_found = {};
}

// false: nothing usable
bool List::find()
{
    const std::size_t count = m_converter->sort();
    for (m_group = 0; m_group < count && m_converter->name(m_group) != m_maker.name; ++m_group) {
    }
    if (m_group < count)
        m_converter->begin(m_group);
    return m_group < count;
}

List::Step List::step()
{
    if (m_state == State::Done || m_state == State::Failed)
        return m_state == State::Done ? Step::Done : Step::Failed;
    if (m_state == State::Add) {
        if (m_converter->add(m_group, PieceProducts) || m_converter->move(PieceProducts, &m_maker))
            return Step::More;
    } else if (m_next < m_ends.size()) {
        parse();
        return Step::More;
    } else if (m_job < m_jobs.size()) {
        if (load(m_jobs[m_job++]))
            return Step::More;
        m_converter.reset();
        m_state = State::Failed;
        return Step::Failed;
    } else if (m_state == State::Names) {
        finishNames();
    } else if (find()) {
        m_state = State::Add;
        return Step::More;
    }
    m_converter.reset();
    m_texts = {};
    m_state = State::Done;
    return Step::Done;
}

} // namespace osc::makers
#endif // OSC_DATA_PROJECTS

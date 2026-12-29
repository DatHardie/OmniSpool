#include "OscTigerSource.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <iterator>
#include <limits>
#include <type_traits>
#include <utility>
#include <vector>

namespace osc::tigerdb {
namespace {

using Value = Tree::Value;

constexpr std::size_t MaxTable = 512 * 1024; // 54 KB in 2026
constexpr std::string_view Folder = "database/";

// Runs of control characters and blanks: one blank
void clean(std::string_view text, std::string *out)
{
    std::size_t i = 0;
    for (char last = ' '; i < text.size() && (std::uint8_t(text[i]) > ' ' || (text[i] == ' ' && last != ' ')); ++i)
        last = text[i];
    out->assign(text.data(), i); // mostly all of it
    for (; i < text.size(); ++i) {
        if (std::uint8_t(text[i]) > ' ')
            *out += text[i];
        else if (!out->empty() && out->back() != ' ')
            *out += ' ';
    }
    if (!out->empty() && out->back() == ' ')
        out->pop_back();
}

std::string cleaned(const Value &text)
{
    std::string out;
    clean(text.isString() ? text.text() : std::string_view(), &out);
    return out;
}

template <typename T>
bool take(const Value &row, std::string_view key, T *out, std::uint32_t max = std::numeric_limits<T>::max())
{
    const Value v = row[key];
    if (v.kind() == Tree::Kind::Null)
        return *out = 0, true;
    return v.kind() == Tree::Kind::Number && wholeFrom(v.text(), out, max);
}

// "1 kg", "750 g": id_unit wrong for kg
std::uint32_t gramsFrom(std::string_view text)
{
    std::uint64_t thousandths = 0;
    int decimals = -1;
    std::size_t i = 0;
    for (; i < text.size() && i < 12; ++i) {
        if (text[i] == '.' && decimals < 0) {
            decimals = 0;
        } else if (text[i] >= '0' && text[i] <= '9') {
            if (decimals < 3)
                thousandths = thousandths * 10 + std::uint64_t(text[i] - '0');
            decimals += decimals >= 0 && decimals < 3 ? 1 : 0;
        } else {
            break;
        }
    }
    for (int d = std::max(decimals, 0); d < 3; ++d)
        thousandths *= 10;
    const std::string_view unit = text.substr(i);
    const std::uint64_t grams = unit == " kg" ? thousandths : unit == " g" ? (thousandths + 500) / 1000 : 0;
    return grams <= 0xFFFFFF ? std::uint32_t(grams) : 0;
}

bool materialFrom(const Value &row, Material *m)
{
    const Value best = row["recommended"];
    m->name = cleaned(row["label"]);
    m->family = cleaned(row["material_type"]);
    take(best, "nozzleTempMin", &m->nozzleMin, 0xFFFF);
    take(best, "nozzleTempMax", &m->nozzleMax, 0xFFFF);
    take(best, "dryTemp", &m->dryTemp, 0xFF);
    take(best, "dryTime", &m->dryTime, 0xFF);
    take(best, "bedTempMin", &m->bedMin, 0xFF);
    take(best, "bedTempMax", &m->bedMax, 0xFF);
    return take(row, "id", &m->id) && take(row, "product_type_id", &m->type) && !m->name.empty();
}

bool aspectFrom(const Value &row, Aspect *a)
{
    a->name = cleaned(row["label"]);
    return take(row, "id", &a->id) && take(row, "color_count", &a->colors, 5) && !a->name.empty();
}

bool brandFrom(const Value &row, Brand *b)
{
    b->name = cleaned(row["name"]);
    for (Value type = row["type_ids"].first(); type; type = type.next()) {
        std::uint8_t id = 0;
        b->filament = b->filament || (wholeFrom(type.text(), &id) && id == tiger::TypeFilament);
    }
    return take(row, "id", &b->id) && !b->name.empty();
}

// e.g. id_acme.json, without a folder
bool isSourceName(std::string_view name)
{
    return name.size() > 5 && name.size() <= 64 && name.compare(name.size() - 5, 5, ".json") == 0
           && std::all_of(name.begin(), name.end() - 5, [](char c) {
                  return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
              });
}

bool fileFrom(const Value &row, BrandFile *f)
{
    f->source = std::string(row["file"].text());
    return take(row, "id_brand", &f->brand) && take(row, "entries", &f->products) && isSourceName(f->source);
}

// all: not one may be unusable
template <typename T, typename From, typename Id>
bool rowsFrom(const Value &list, From from, Id id, bool all, std::vector<T> *out)
{
    for (Value row = list.first(); row; row = row.next()) {
        T one;
        if (row.isMap() && from(row, &one))
            out->push_back(std::move(one));
        else if (all)
            return false;
    }
    std::sort(out->begin(), out->end(), [id](const T &a, const T &b) { return id(a) < id(b); });
    return list.isList() && !out->empty();
}

// Below database/
const char *sourceName(Source source)
{
    switch (source) {
    case Source::Files:
        return "brands/index.json";
    case Source::Materials:
        return "id_material.json";
    case Source::Aspects:
        return "id_aspect.json";
    case Source::Brands:
        break;
    }
    return "id_brand.json";
}

// Rows by id; false: nothing usable
// Leaves out unusable rows, but no brand file
bool addRows(Source source, const Value &root, Tables *out)
{
    const auto id = [](const auto &row) { return row.id; };
    switch (source) {
    case Source::Files:
        return rowsFrom(root["brands"], fileFrom, [](const BrandFile &f) { return f.brand; }, true, &out->files);
    case Source::Materials:
        return rowsFrom(root, materialFrom, id, false, &out->materials);
    case Source::Aspects:
        return rowsFrom(root, aspectFrom, id, false, &out->aspects);
    case Source::Brands:
        break;
    }
    return rowsFrom(root, brandFrom, id, false, &out->brands);
}

// ---- Products

constexpr std::size_t MaxElement = 16 * 1024; // 2 KB in 2026

enum Field {
    RfidData, Id, Measure, Name, Series, Sku,
    ColorA, ColorB, ColorB2, ColorB3, ColorG, ColorG2, ColorG3, ColorR, ColorR2, ColorR3,
    Data1, Data2, Data3, Data4, Data5, Data6, Data7, Aspect1, Aspect2, MaterialId, Type,
    FieldCount
};

constexpr std::string_view FieldNames[] = {
    "RFID_Data", "id", "measure", "name", "series", "sku",
    "color_a", "color_b", "color_b2", "color_b3", "color_g", "color_g2", "color_g3", "color_r", "color_r2", "color_r3",
    "data1", "data2", "data3", "data4", "data5", "data6", "data7", "id_aspect1", "id_aspect2", "id_material", "id_type",
};
static_assert(std::size(FieldNames) == FieldCount, "one name each");

// Finds a name with one comparison
constexpr std::size_t slotOf(std::string_view name)
{
    const std::size_t size = name.size();
    return size < 2 ? 0 : (std::size_t(name[size - 1]) + std::size_t(name[size - 2]) * 11 + size * 4) & 63;
}
constexpr std::array<std::uint8_t, 64> slots()
{
    std::array<std::uint8_t, 64> all{};
    for (std::uint8_t &slot : all)
        slot = FieldCount;
    for (std::size_t i = 0; i < FieldCount; ++i)
        all[slotOf(FieldNames[i])] = std::uint8_t(i);
    return all;
}
constexpr std::array<std::uint8_t, 64> Slots = slots();
constexpr bool hasOwnSlots()
{
    for (std::size_t i = 0; i < FieldCount; ++i) {
        if (Slots[slotOf(FieldNames[i])] != i)
            return false;
    }
    return true;
}
static_assert(hasOwnSlots(), "two names in one slot");

// What ends a run of characters
enum Stop : std::uint8_t { NoSpace = 1, NoWord = 2, Nested = 4, TextStop = 8 };

constexpr std::array<std::uint8_t, 256> stops()
{
    std::array<std::uint8_t, 256> all{};
    for (std::uint8_t &stop : all)
        stop = NoSpace | NoWord;
    constexpr std::pair<std::string_view, std::uint8_t> List[] = {
        {" \t\r\n", NoSpace}, {"0123456789+-.Eabcdefghijklmnopqrstuvwxyz", NoWord}, {"\"{}[]", Nested}, {"\"\\}", TextStop},
    };
    for (const auto &entry : List) {
        for (const char c : entry.first)
            all[std::size_t(c)] = std::uint8_t(all[std::size_t(c)] ^ entry.second);
    }
    return all;
}

constexpr std::array<std::uint8_t, 256> Stops = stops();

inline bool is(char c, Stop stop)
{
    return (Stops[static_cast<unsigned char>(c)] & stop) != 0;
}

// '}' ends every kind; most time passes here
const char *until(Stop stop, const char *at)
{
    for (;; at += 4) {
        if (is(at[0], stop))
            return at;
        if (is(at[1], stop))
            return at + 1;
        if (is(at[2], stop))
            return at + 2;
        if (is(at[3], stop))
            return at + 3;
    }
}

// JSON text that may end anywhere
// Empty or false: damaged, or atEnd()
class Scan
{
public:
    // A '}' at end stops every run
    Scan(const char *data, const char *end) : m_at(data), m_end(end) {}

    const char *at() const { return m_at; }
    bool atEnd() const { return m_at >= m_end; }
    // Past blanks
    char next()
    {
        if (!is(*m_at, NoSpace))
            m_at = until(NoSpace, m_at + 1);
        return *m_at;
    }
    bool take(char c)
    {
        const bool there = (*m_at == c || next() == c) && !atEnd();
        m_at += there ? 1 : 0;
        return there;
    }
    // With its quotes, not decoded
    std::string_view text()
    {
        if (*m_at != '"' && next() != '"')
            return {};
        const char *const from = m_at, *at = until(TextStop, from + 1);
        while (*at != '"' && at < m_end)
            at = until(TextStop, *at == '\\' ? std::min(at + 2, m_end) : at + 1);
        return upTo(from, at + 1);
    }
    // Text, word, or a whole list or map
    std::string_view value()
    {
        const char c = next();
        if (c == '"')
            return text();
        const char *const from = m_at, *at = from;
        if (c != '{' && c != '[')
            return upTo(from, until(NoWord, from));
        for (int depth = 1; depth > 0;) {
            m_at = at = until(Nested, at + 1);
            if (atEnd())
                return {};
            if (*at != '"')
                depth += (*at | 32) == '{' ? 1 : -1; // also [
            else if (text().empty())
                return {};
            else
                at = m_at - 1;
        }
        return upTo(from, at + 1);
    }

private:
    std::string_view upTo(const char *from, const char *to)
    {
        m_at = std::min(to, m_end);
        return atEnd() ? std::string_view() : std::string_view(from, std::size_t(to - from));
    }

    const char *m_at;
    const char *const m_end;
};

inline bool isSame(std::string_view a, std::string_view b)
{
    return a.size() == b.size() && std::memcmp(a.data(), b.data(), a.size()) == 0;
}

// Of a product, or of its RFID_Data
bool members(Scan *scan, bool isData, std::string_view *values)
{
    if (!scan->take('{'))
        return false;
    if (scan->take('}'))
        return true;
    do {
        const std::string_view name = scan->text();
        if (name.empty() || !scan->take(':'))
            return false;
        const std::string_view plain(name.data() + 1, name.size() - 2);
        const int slot = Slots[slotOf(plain)];
        const bool known = slot != FieldCount && (slot >= ColorA) == isData && isSame(FieldNames[slot], plain);
        if (known && slot == RfidData && scan->next() == '{') {
            if (!members(scan, true, values))
                return false;
            continue;
        }
        const std::string_view value = scan->value();
        if (value.empty())
            return false;
        if (known)
            values[slot] = value;
    } while (scan->take(','));
    return scan->take('}');
}

} // namespace

// Whole rows only; returns the bytes used up
// end: a '}' stands there
std::size_t ProductReader::run(const char *data, const char *end)
{
    static_assert(std::extent_v<decltype(m_values)> == FieldCount, "one value each");
    Scan scan(data, end);
    for (;;) {
        const bool isMap = scan.next() == '{';
        const std::size_t used = std::size_t(scan.at() - data);
        if (scan.atEnd())
            return used;
        switch (m_state) {
        case State::Start:
            m_state = scan.take('[') ? State::First : State::Bad;
            break;
        case State::After:
            m_state = scan.take(',') ? State::Element : scan.take(']') ? State::End : State::Bad;
            break;
        case State::First:
        case State::Element:
            if (m_state == State::First && scan.take(']')) {
                m_state = State::End;
                break;
            }
            std::fill(std::begin(m_values), std::end(m_values), std::string_view());
            if (isMap ? !members(&scan, false, m_values) : scan.value().empty()) {
                if (scan.atEnd())
                    return used;
                m_state = State::Bad;
                break;
            }
            m_state = !readProduct() || m_take(m_product) ? State::After : State::Enough;
            break;
        case State::End:
        case State::Enough:
        case State::Bad:
            m_state = State::Bad;
        }
        if (m_state == State::Bad || m_state == State::Enough)
            return std::size_t(end - data);
    }
}

bool ProductReader::feed(const char *data, std::size_t size)
{
    const auto going = [this] { return m_state != State::Bad && m_state != State::Enough; };
    while (size > 0 && going()) {
        const std::string_view piece(data, size);
        const std::size_t had = m_rest.size();
        std::size_t used = 0;
        if (had == 0) {
            // Most rows straight from the piece
            const std::size_t last = piece.rfind('}');
            used = last == std::string_view::npos ? 0 : run(data, data + last);
            m_rest = piece.substr(used);
            // Otherwise the last one goes on
            if (going() && (last == std::string_view::npos || piece.find('"', last) == std::string_view::npos))
                m_rest.erase(0, runRest());
            return going() && m_rest.size() <= MaxElement;
        }
        // As much as its last row needs
        const std::size_t more = std::min<std::size_t>(size, 1024);
        m_rest.append(data, more);
        used = runRest();
        const std::size_t taken = used > had ? used - had : more;
        m_rest.erase(0, used > had ? std::string::npos : used);
        data += taken;
        size -= taken;
        if (m_rest.size() > MaxElement)
            m_state = State::Bad;
    }
    return going();
}

std::size_t ProductReader::runRest()
{
    m_rest.push_back('}');
    const std::size_t used = run(m_rest.data(), m_rest.data() + m_rest.size() - 1);
    m_rest.pop_back();
    return used;
}

// false: nothing for a tag
bool ProductReader::readProduct()
{
    const auto number = [this](Field field, auto *out) {
        *out = 0;
        return wholeFrom(m_values[field], out) || isSame(m_values[field], "null");
    };
    const auto text = [this](Field field, std::string *out) {
        const std::string_view value = m_values[field];
        const bool quoted = !value.empty() && value[0] == '"';
        if (!quoted || value.find('\\') == std::string_view::npos) {
            clean(quoted ? value.substr(1, value.size() - 2) : std::string_view(), out);
            return isText(*out);
        }
        std::string json(value);
        const bool good = m_tree.parseJson(&json);
        clean(good ? m_tree.root().text() : std::string_view(), out);
        return good;
    };
    const auto color = [&](Field red, Field green, Field blue, tiger::Rgb *out) {
        const bool good = number(red, &(*out)[0]) & number(green, &(*out)[1]) & number(blue, &(*out)[2]);
        if (!good)
            *out = {};
        return good;
    };
    Product &p = m_product;
    tiger::Data &d = p.data;
    std::string measure;
    const bool good = number(Type, &d.type) && d.type == tiger::TypeFilament
                      && number(Id, &p.id) && p.id != 0 && p.id != tiger::NoProduct
                      && number(MaterialId, &d.material) && number(Aspect1, &d.aspect1) && number(Aspect2, &d.aspect2)
                      && number(Data1, &d.diameter) && number(Data2, &d.nozzleMin) && number(Data3, &d.nozzleMax)
                      && number(Data4, &d.dryTemp) && number(Data5, &d.dryTime) && number(Data6, &d.bedMin)
                      && number(Data7, &d.bedMax) && number(ColorA, &d.alpha) && color(ColorR, ColorG, ColorB, &d.color)
                      && text(Series, &p.series) && text(Name, &p.name) && text(Sku, &p.sku) && text(Measure, &measure);
    if (!good)
        return false;
    color(ColorR2, ColorG2, ColorB2, &d.color2);
    color(ColorR3, ColorG3, ColorB3, &d.color3);
    d.kind = tiger::Kind::Plus;
    d.product = p.id;
    d.measure = d.available = gramsFrom(measure);
    return true;
}

// ---- Files

bool readTable(const Files &files, Source source, Tables *out)
{
    std::string text;
    Tree tree;
    const bool read = files.read(std::string(Folder) + sourceName(source), [&text](const char *data, std::size_t size) {
        text.append(data, size);
        return text.size() <= MaxTable;
    });
    out->date = files.date();
    return read && text.size() <= MaxTable && tree.parseJson(&text) && addRows(source, tree.root(), out);
}

bool readTables(const Files &files, Tables *out)
{
    *out = {};
    for (const Source source : Sources) {
        if (!readTable(files, source, out))
            return false;
    }
    return out->isValid();
}

bool eachProduct(const Files &files, const BrandFile &file, const ProductReader::Take &take)
{
    bool enough = false;
    ProductReader products(file.brand, [&](const Product &p) {
        enough = !take(p);
        return !enough;
    });
    const bool read = files.read(std::string(Folder) + "brands/" + file.source, [&products](const char *data, std::size_t size) {
        return products.feed(data, size);
    });
    return enough || (read && products.isComplete());
}

} // namespace osc::tigerdb

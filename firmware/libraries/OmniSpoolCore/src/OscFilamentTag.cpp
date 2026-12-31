#include "OscFilamentTag.h"

#include "OscBambu.h"
#include "OscOpenPrintTagPlan.h"
#include "OscSpoolman.h"
#include "OscStrings.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace osc::filamenttag {

namespace {

using Words = std::vector<std::string>;

Words words(const std::string &name)
{
    Words out(1);
    for (const char c : fold(name)) {
        if (c != ' ' && c != '-')
            out.back() += c;
        else if (!out.back().empty())
            out.emplace_back();
    }
    if (out.back().empty())
        out.pop_back();
    return out;
}

std::string joined(const Words &words, std::size_t from = 0)
{
    std::string out;
    for (std::size_t i = from; i < words.size(); ++i)
        out += words[i];
    return out;
}

bool has(const Words &words, const std::string &word)
{
    return std::find(words.begin(), words.end(), word) != words.end();
}

// Those of Bambu Lab and usual others
bool isFinish(const std::string &word)
{
    static constexpr const char *Finishes[] = {
        "aero",     "fr",      "galaxy", "glitter", "glow", "hf",    "lite",    "marble",  "matt",  "matte",  "metal",
        "metallic", "palette", "pure",   "satin",   "silk", "silk+", "sparkle", "support", "tough", "tough+", "wood",
        "translucent"};
    return std::any_of(std::begin(Finishes), std::end(Finishes),
                       [&word](const char *finish) { return word == finish; });
}

std::string brandKey(const std::string &brand)
{
    const std::string key = joined(words(brand));
    return key == fold(tiger::GenericName) ? std::string() : key;
}

// Transparent ones carry a meaningless color
std::string rgbOf(const std::string &text)
{
    const std::string hex = openspool::normalizeHex(text);
    return hex.size() == 8 && hex.compare(6, 2, "00") == 0 ? std::string() : hex.substr(0, 6);
}

double numberOf(const std::string &text)
{
    double value = 0;
    return toDouble(text, &value) ? value : 0;
}

std::string numberOrNone(double value)
{
    return value > 0 ? numberText(value) : std::string();
}

void readBambu(const bambu::Dump &dump, TagValues *out)
{
    const bambu::Values v = dump.values();
    out->brand = "Bambu Lab";
    out->twoTags = true; // one at each side
    out->material = dump.material();
    out->detail = dump.filamentName();
    out->hex = openspool::normalizeHex(dump.colorRgba());
    out->weight = numberOrNone(v.weight);
    out->diameter = numberOrNone(v.diameter);
    out->nozzleMin = v.nozzleMin;
    out->nozzleMax = v.nozzleMax;
}

void readOpenSpool(const openspool::Data &d, TagValues *out)
{
    out->brand = d.brand;
    out->material = d.type.empty() ? d.material : d.type;
    out->detail = d.type.empty() ? std::string() : d.material;
    out->type = d.type;
    out->color = d.colorName;
    out->hex = openspool::normalizeHex(d.colorHex);
    out->nozzleMin = d.minTemp;
    out->nozzleMax = d.maxTemp;
    out->weight = d.weight;
    out->diameter = d.diameter;
}

void readOpenPrintTag(const opt::Reading &tag, TagValues *out)
{
    if (!tag.code.empty()) {
        out->problem = tag.message;
        return;
    }
    const opt::Fields &main = *tag.data[static_cast<int>(opt::Region::Main)];
    const auto number = [&main](const char *field) {
        const opt::Value v = opt::valueAt(main, field);
        return v.isNumber() && v.toDouble() > 0 ? v.toDouble() : 0.0;
    };
    const auto degrees = [&number](const char *field) {
        const double value = number(field);
        return value < 1000 ? static_cast<int>(std::lround(value)) : 0;
    };
    out->brand = trimmed(opt::textAt(main, "brand_name"));
    out->material = trimmed(opt::textAt(main, "material_type"));
    out->color = trimmed(opt::textAt(main, "material_name"));
    out->hex = openspool::normalizeHex(opt::textAt(main, "primary_color"));
    out->nozzleMin = degrees("min_print_temperature");
    out->nozzleMax = degrees("max_print_temperature");
    out->bedMin = degrees("min_bed_temperature");
    out->bedMax = degrees("max_bed_temperature");
    out->density = number("density");
    out->diameter = numberOrNone(number("filament_diameter"));
    out->weight = numberOrNone(opt::fullWeight(main));
    out->nominal = numberOrNone(number(opt::WeightField));
    if (const opt::Value v = opt::valueAt(main, opt::EmptySpoolField); v.isNumber() && v.toDouble() >= 0)
        out->emptySpool = v.toDouble();
    if (const auto &aux = tag.data[static_cast<int>(opt::Region::Aux)])
        out->remaining = opt::remainingWeight(main, *aux);
}

void readTiger(const tiger::Data &d, const TagTables &tables, TagValues *out)
{
    if (d.kind == tiger::Kind::Init || d.type != tiger::TypeFilament)
        return;
    const tigerdb::Brand *brand = tables.tiger->brand(d.brand);
    const tigerdb::Material *material = tables.tiger->material(d.material);
    const tigerdb::Aspect *aspect = tables.tiger->aspect(d.aspect1);
    if (brand && d.brand != tiger::GenericBrand)
        out->brand = brand->name;
    if (material) {
        out->material = material->name;
        out->tigerMaterial = d.material;
    }
    if (aspect && tigerdb::offered(*aspect) && d.aspect1 != tiger::BasicAspect) {
        out->detail = out->material + (out->material.empty() ? "" : " ") + aspect->name;
        out->tigerAspect = d.aspect1;
    }
    tigerdb::Product product;
    if (d.kind == tiger::Kind::Plus && tables.tigerProduct && tables.tigerProduct(d.brand, d.product, &product)) {
        out->detail = product.series;
        out->color = product.name;
        out->tigerBrand = d.brand;
        out->tigerProduct = d.product;
    }
    out->hex = toHex(Bytes(d.color.begin(), d.color.end()));
    out->nozzleMin = d.nozzleMin;
    out->nozzleMax = d.nozzleMax;
    out->bedMin = d.bedMin;
    out->bedMax = d.bedMax;
    out->diameter = tiger::diameterMm(d.diameter);
    if (const std::uint32_t grams = tiger::grams(d)) {
        out->weight = std::to_string(grams);
        if (tiger::isUsed(d))
            out->remaining = tiger::gramsLeft(d);
    }
}

} // namespace

SpoolValues valuesOf(const spoolman::Spool &spool)
{
    const spoolman::Values &v = spool.values;
    SpoolValues out;
    out.brand = trimmed(spool.vendor);
    out.material = trimmed(spool.material);
    out.color = trimmed(spool.filament);
    out.hex = spool.firstColor();
    // Out of range counts as not given
    if (spool.fullWeight >= 0.5 && spool.fullWeight < 100000)
        out.weight = std::to_string(std::lround(spool.fullWeight));
    if (v.diameter >= 0.005 && v.diameter < 100)
        out.diameter = numberText(std::round(v.diameter * 100) / 100);
    if (v.extruderTemp > 0 && v.extruderTemp <= openspool::MaxTemp)
        out.nozzle = v.extruderTemp;
    if (v.bedTemp > 0 && v.bedTemp <= openspool::MaxTemp)
        out.bed = v.bedTemp;
    if (v.density >= 0.00005 && v.density < 6.5535)
        out.density = v.density;
    out.emptySpool = v.emptySpool;
    return out;
}

#if OSC_FEATURE_PC_EXTRAS
void takeValues(const SpoolValues &spool, openspool::Data *data, opt::DbValues *numbers)
{
    takeValues(tagValues(spool), data, numbers);
}
#endif // OSC_FEATURE_PC_EXTRAS

std::string TagValues::rgb() const
{
    return rgbOf(hex);
}

TagValues tagValues(const taganalysis::Report &report, const TagTables &tables)
{
    using taganalysis::Content;
    TagValues out;
    bool found = false;
    openspool::Data data;
    if (report.content == Content::Bambu)
        readBambu(taganalysis::bambuDump(report), &out);
    else if (report.content == Content::OpenSpool
             && openspool::fromNdefMessage(taganalysis::ndefMessage(report, &found), tables.parseJson, &data,
                                           &out.problem))
        readOpenSpool(data, &out);
    else if (report.content == Content::OpenPrintTag && tables.openPrintTag)
        readOpenPrintTag(opt::read(*tables.openPrintTag, report), &out);
    else if (report.content == Content::TigerTag && tables.tiger)
        readTiger(report.tiger, tables, &out);
    return out;
}

TagValues tagValues(const SpoolValues &spool)
{
    TagValues out;
    out.brand = spool.brand;
    out.material = spool.material;
    out.color = spool.color;
    out.hex = spool.hex;
    out.weight = spool.weight;
    out.diameter = spool.diameter;
    out.nozzleMin = out.nozzleMax = spool.nozzle;
    out.bedMin = out.bedMax = spool.bed;
    out.density = spool.density;
    out.emptySpool = spool.emptySpool;
    return out;
}

void takeValues(const TagValues &tag, openspool::Data *data, opt::DbValues *numbers)
{
    // One of the two stands for both
    const auto range = [](int low, int high, auto *min, auto *max) {
        if (low <= 0 && high <= 0)
            return;
        *min = low > 0 ? low : high;
        *max = high > 0 ? high : low;
    };
    if (const std::string rgb = tag.rgb(); !rgb.empty())
        data->colorHex = rgb;
    range(tag.nozzleMin, tag.nozzleMax, &data->minTemp, &data->maxTemp);
    range(tag.bedMin, tag.bedMax, &numbers->minBed, &numbers->maxBed);
    double grams = 0;
    if (toDouble(tag.weight, &grams) && grams >= 0.5 && grams < 100000)
        data->weight = std::to_string(std::lround(grams));
    else if (!tag.weight.empty())
        data->weight = tag.weight; // the form tells
    if (!tag.diameter.empty())
        data->diameter = tag.diameter;
    if (tag.density > 0)
        numbers->density = tag.density;
    if (tag.emptySpool)
        numbers->emptySpool = *tag.emptySpool;
}

bool sameBrand(const std::string &a, const std::string &b)
{
    return brandKey(a) == brandKey(b);
}

bool samePackage(double grams, double diameter, double otherGrams, double otherDiameter)
{
    const auto fits = [](double a, double b, double within) { return a <= 0 || b <= 0 || std::fabs(a - b) <= within; };
    return fits(grams, otherGrams, 1) && fits(diameter, otherDiameter, 0.0101);
}

Match match(const TagValues &tag, const Product &product)
{
    if (!sameBrand(tag.brand, product.brand))
        return Match::None;
    const Words base = words(tag.material), detail = words(tag.detail), material = words(product.material);
    const bool exact = !detail.empty() && joined(material) == joined(detail);
    if (!exact && joined(material) != joined(base))
        return Match::None;
    const Words name = words(product.name), wanted = words(tag.color);
    // Without the material in front
    const auto bare = [&](const Words &list) {
        std::size_t i = 0;
        while (i + 1 < list.size() && (has(base, list[i]) || has(detail, list[i]) || has(material, list[i])))
            ++i;
        return joined(list, i);
    };
    const std::string rgb = tag.rgb();
    const bool sameName = !wanted.empty() && bare(wanted) == bare(name);
    // 8 digits: alpha place unknown
    const std::string hex = openspool::normalizeHex(product.hex.substr(0, product.hex.find(',')));
    const bool sameColor = !rgb.empty() && rgb == hex;
    if (!sameName && !sameColor)
        return Match::None;
    // "Basic" is in no list
    const bool finish = exact || std::all_of(detail.begin(), detail.end(), [&](const std::string &word) {
        return word == "basic" || has(base, word) || has(name, word);
    });
    const bool otherFinish = std::any_of(name.begin(), name.end(), [&](const std::string &word) {
        return isFinish(word) && !has(base, word) && !has(detail, word);
    });
    // No finish named: every one fits
    const bool oneColor = product.hex.find(',') == std::string::npos;
    const bool sameProduct = finish && (wanted.empty() ? oneColor && (detail.empty() || !otherFinish) : sameName);
    return sameProduct && samePackage(numberOf(tag.packed()), numberOf(tag.diameter), product.weight, product.diameter)
               ? Match::Certain : Match::Proposal;
}

std::optional<int> gramsLeft(const std::string &fullWeight, const std::optional<double> &remaining)
{
    const int full = toInt(fullWeight);
    if (!remaining || *remaining < 0 || *remaining >= full)
        return std::nullopt;
    const int grams = static_cast<int>(std::lround(*remaining));
    return grams < full ? std::optional(grams) : std::nullopt;
}

opt::Fields openPrintTag(const openspool::Data &d, const std::string &materialType, const opt::DbValues &values)
{
    opt::Fields out;
    const auto text = [&out](const char *field, const std::string &value) {
        if (!value.empty())
            out[field] = opt::textValue(value);
    };
    text("material_class", "FFF");
    text("brand_name", d.brand);
    text("material_name", d.colorName);
    text("material_type", materialType);
    text("primary_color", d.colorHex.empty() ? std::string() : '#' + d.colorHex);
    for (const auto &[field, value] : opt::dbFields(values))
        out[field] = opt::numberValue(value);
    return out;
}

tiger::Data tigerTag(const openspool::Data &d, const TigerExtras &extras, const tigerdb::Tables &names,
                     std::vector<Text> *errors)
{
    // Number of the entry so named, else 0
    const auto named = [](const auto &entries, const std::string &name) -> std::uint16_t {
        for (const auto &e : entries) {
            if (!name.empty() && equalNoCase(e.name, name))
                return e.id;
        }
        return 0;
    };
    tiger::Data t = tiger::ownData();
    if (const std::uint16_t brand = named(names.brands, trimmed(d.brand)))
        t.brand = brand;
    t.material = extras.material;
    for (const std::string &name : {trimmed(d.material.empty() ? d.type : d.material), extras.materialType})
        t.material = t.material ? t.material : named(names.materials, name);
    t.aspect1 = extras.aspect;
    Bytes rgb;
    const bool colored = fromHex(d.colorHex, &rgb) && rgb.size() >= t.color.size();
    for (std::size_t i = 0; colored && i < t.color.size(); ++i)
        t.color[i] = static_cast<std::uint8_t>(rgb[i]);
    if (const Text error = openspool::colorError(d.colorHex); errors && !error.isEmpty())
        errors->push_back(error);
    if (!d.diameter.empty())
        t.diameter = tiger::diameterFor(d.diameter); // others: refused
    t.measure = static_cast<std::uint32_t>(std::max(toInt(d.weight), 0));
    tiger::setFull(&t);
    if (extras.left) // 0 would mean a full spool
        t.available = static_cast<std::uint32_t>(std::max(*extras.left, 1));
    const tigerdb::Material *m = names.material(t.material);
    if (m)
        tigerdb::fillFromMaterial(&t, *m);
    if (!m || !extras.typicalTemps || m->nozzleMax <= 0) {
        t.nozzleMin = static_cast<std::uint16_t>(d.minTemp);
        t.nozzleMax = static_cast<std::uint16_t>(d.maxTemp);
    }
    if ((!extras.material || extras.ownBed) && extras.minBed > 0 && extras.maxBed > 0 && extras.maxBed < 256) {
        t.bedMin = static_cast<std::uint8_t>(extras.minBed);
        t.bedMax = static_cast<std::uint8_t>(extras.maxBed);
    }
    return t;
}

} // namespace osc::filamenttag

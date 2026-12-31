#include "spooltag.h"

#include "corebridge.h"
#include "filamentdb.h"
#include "openprinttag.h"
#include "tigertagdb.h"

#include <OscFilamentTag.h>
#include <OscStrings.h>

using namespace Qt::StringLiterals;
using osc::filamenttag::SpoolValues;

namespace spooltag {

namespace {

struct Filament
{
    osc::openspool::Data data;
    osc::opt::DbValues numbers;
    std::string materialType; // of OpenPrintTag
    bool typicalTemps = false;
    std::optional<int> left;
};

const ColorEntry *entryOf(const SpoolValues &v, const FilamentDb &db, QString *maker)
{
    const osc::filamenttag::TagValues spool = osc::filamenttag::tagValues(v);
    osc::filamenttag::OnlyCertain found;
    const ColorEntry *entry = nullptr;
    int id = 0;
    for (const Manufacturer &m : db.manufacturers()) {
        const std::string brand = corebridge::toStd(m.name);
        if (!osc::filamenttag::sameBrand(brand, v.brand))
            continue;
        for (const ColorEntry &c : m.colors) {
            // One entry stands for all its sizes
            found.add(++id, osc::filamenttag::match(spool, {brand, corebridge::toStd(c.material),
                                                            corebridge::toStd(c.name), corebridge::toStd(c.hex)}));
            if (found.id() == id) {
                entry = &c;
                *maker = m.name;
            }
        }
    }
    return found.id() > 0 ? entry : nullptr;
}

Filament filamentOf(const SpoolmanSpool &spool, const FilamentDb *db)
{
    const SpoolValues v = osc::filamenttag::valuesOf(spool.core);
    QString maker;
    const ColorEntry *entry = db ? entryOf(v, *db, &maker) : nullptr;
    Filament f;
    osc::openspool::Data &d = f.data;
    d.brand = v.brand;
    d.material = v.material;
    d.colorName = v.color;
    if (entry) {
        d.brand = corebridge::toStd(maker);
        d.material = corebridge::toStd(entry->material);
        d.colorName = corebridge::toStd(entry->name);
        d.colorHex = corebridge::toStd(entry->rgb());
        d.minTemp = entry->minTemp;
        d.maxTemp = entry->maxTemp;
        if (entry->weights.size() == 1)
            d.weight = std::to_string(entry->weights.first());
        if (entry->diameters.size() == 1)
            d.diameter = osc::numberText(entry->diameters.first());
        f.numbers.minBed = entry->minBed;
        f.numbers.maxBed = entry->maxBed;
        f.numbers.density = entry->density;
    }
    osc::filamenttag::takeValues(v, &d, &f.numbers);
    if (entry && !v.emptySpool)
        f.numbers.emptySpool = entry->spoolWeights.value(osc::toInt(d.weight));
    d.type = osc::openspool::typeForMaterial(d.material);
    f.typicalTemps = osc::openspool::fillTemperatures(d.type, &d.minTemp, &d.maxTemp);
    osc::toDouble(d.diameter, &f.numbers.diameter);
    f.numbers.weight = osc::toInt(d.weight);
    if (!f.typicalTemps) {
        f.numbers.minPrint = d.minTemp;
        f.numbers.maxPrint = d.maxTemp;
    }
    f.materialType = osc::opt::materialTypeFor(opt::Spec::shipped().core(), d.material);
    f.left = osc::filamenttag::gramsLeft(d.weight, spool.remainingWeight);
    return f;
}

} // namespace

OpenSpoolData openSpool(const SpoolmanSpool &spool, const FilamentDb &db)
{
    return openspool::fromCore(filamentOf(spool, &db).data);
}

OpenPrintTagFields openPrintTag(const SpoolmanSpool &spool, const FilamentDb &db)
{
    const Filament f = filamentOf(spool, &db);
    OpenPrintTagFields out;
    out.main = opt::fromCore(osc::filamenttag::openPrintTag(f.data, f.materialType, f.numbers));
    if (f.left)
        out.aux.insert(u"consumed_weight"_s, osc::toInt(f.data.weight) - *f.left);
    return out;
}

tigertag::Data tigerTag(const SpoolmanSpool &spool, const TigerTagDb &db)
{
    const Filament f = filamentOf(spool, nullptr);
    osc::filamenttag::TigerExtras extras;
    extras.materialType = f.materialType;
    extras.typicalTemps = f.typicalTemps;
    extras.minBed = int(f.numbers.minBed);
    extras.maxBed = int(f.numbers.maxBed);
    extras.left = f.left;
    return osc::filamenttag::tigerTag(f.data, extras, db.tables());
}

} // namespace spooltag

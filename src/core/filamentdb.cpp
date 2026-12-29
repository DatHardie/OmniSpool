#include "filamentdb.h"

#include "corebridge.h"
#include "datafiles.h"
#include "openspool.h"

#include <OscMakers.h>

QString ColorEntry::rgb() const
{
    const QString code = openspool::normalizeHex(hex);
    return code.size() == 6 ? code : QString();
}

FilamentDb::FilamentDb(osc::database::Kind kind, QObject *parent)
    : QObject(parent)
    , m_kind(kind)
{
}

bool FilamentDb::load()
{
    // A damaged one: the other
    bool found = false;
    for (const datafiles::Set &set : datafiles::sets(m_kind)) {
        QList<Manufacturer> makers;
        if (!read(set.folder, &makers))
            continue;
        m_manufacturers = makers;
        m_date = set.date;
        found = true;
        break;
    }
    emit loaded();
    return found;
}

bool FilamentDb::read(const QString &folder, QList<Manufacturer> *out) const
{
    using namespace osc::makers;
    const auto files = datafiles::open(m_kind, folder);
    if (!files)
        return false;
    List list(m_kind == osc::database::Kind::OpenSpool ? Source::SpoolmanDb : Source::OpenPrintTag, *files);
    const auto isDone = [&list] {
        List::Step step = list.step();
        while (step == List::Step::More)
            step = list.step();
        return step == List::Step::Done;
    };
    if (!isDone())
        return false;
    for (std::size_t i = 0; i < list.names().size(); ++i) {
        list.open(i);
        if (!isDone())
            return false;
        const Maker &maker = list.maker();
        if (maker.products.empty())
            continue;
        Manufacturer m;
        m.name = corebridge::fromStd(maker.name);
        m.materials = corebridge::toQStringList(maker.materials);
        for (const Product &p : maker.products) {
            ColorEntry entry;
            entry.name = corebridge::fromStd(p.name);
            entry.material = corebridge::fromStd(p.material);
            entry.hex = corebridge::fromStd(p.hex);
            entry.minTemp = p.minTemp;
            entry.maxTemp = p.maxTemp;
            entry.weights = QList<int>(p.weights.begin(), p.weights.end());
            entry.diameters = QList<double>(p.diameters.begin(), p.diameters.end());
            entry.density = p.density;
            entry.minBed = p.minBed;
            entry.maxBed = p.maxBed;
            for (const auto &[weight, empty] : p.spools)
                entry.spoolWeights.insert(weight, empty);
            m.colors.append(entry);
        }
        out->append(m);
    }
    return !out->isEmpty();
}

int FilamentDb::productCount() const
{
    int count = 0;
    for (const Manufacturer &m : m_manufacturers)
        count += int(m.colors.size());
    return count;
}

const Manufacturer *FilamentDb::maker(const QString &name) const
{
    for (const Manufacturer &m : m_manufacturers) {
        if (m.name.compare(name, Qt::CaseInsensitive) == 0)
            return &m;
    }
    return nullptr;
}

QStringList FilamentDb::materialsOf(const QString &manufacturer) const
{
    const Manufacturer *m = maker(manufacturer);
    return m ? m->materials : QStringList();
}

QList<ColorEntry> FilamentDb::colorsFor(const QString &manufacturer,
                                        const QString &material) const
{
    QList<ColorEntry> out;
    if (const Manufacturer *m = maker(manufacturer)) {
        for (const ColorEntry &c : m->colors) {
            if (material.isEmpty() || c.material.compare(material, Qt::CaseInsensitive) == 0)
                out.append(c);
        }
    }
    return out;
}

const ColorEntry *FilamentDb::find(const QString &manufacturer, const QString &material,
                                   const QString &name) const
{
    const Manufacturer *m = name.isEmpty() ? nullptr : maker(manufacturer);
    if (!m)
        return nullptr;
    for (const ColorEntry &c : m->colors) {
        if (c.name == name && (material.isEmpty() || c.material.compare(material, Qt::CaseInsensitive) == 0))
            return &c;
    }
    return nullptr;
}

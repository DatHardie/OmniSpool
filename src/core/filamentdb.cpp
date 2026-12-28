#include "filamentdb.h"

#include "openspool.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

using namespace Qt::StringLiterals;

namespace {
// Reads the extra fields of filament_db.json
void readExtras(const QJsonObject &c, ColorEntry *entry)
{
    const QJsonArray temp = c.value(u"temp").toArray();
    if (temp.size() == 2) {
        entry->minTemp = temp.at(0).toInt();
        entry->maxTemp = temp.at(1).toInt();
    }
    for (const QJsonValue &w : c.value(u"weights").toArray())
        entry->weights << w.toInt();
    for (const QJsonValue &d : c.value(u"diameters").toArray())
        entry->diameters << d.toDouble();
    entry->density = c.value(u"density").toDouble();
    const QJsonArray bed = c.value(u"bed_temp").toArray();
    if (bed.size() == 2) {
        entry->minBed = bed.at(0).toInt();
        entry->maxBed = bed.at(1).toInt();
    }
    const QJsonObject spools = c.value(u"spool_weights").toObject();
    for (auto it = spools.begin(); it != spools.end(); ++it)
        entry->spoolWeights.insert(it.key().toInt(), it.value().toDouble());
}

} // namespace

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
    for (const datafiles::File &file : datafiles::files(m_kind)) {
        QList<Manufacturer> makers;
        if (!readFile(file.path, &makers))
            continue;
        m_manufacturers = makers;
        m_file = file;
        found = true;
        break;
    }
    emit loaded();
    return found;
}

bool FilamentDb::readFile(const QString &path, QList<Manufacturer> *out)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return false;
    const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
    for (const QJsonValue &v : root.value(u"manufacturers").toArray()) {
        const QJsonObject o = v.toObject();
        Manufacturer m;
        m.name = o.value(u"name").toString();
        for (const QJsonValue &mv : o.value(u"materials").toArray())
            m.materials << mv.toString();
        for (const QJsonValue &cv : o.value(u"colors").toArray()) {
            const QJsonObject c = cv.toObject();
            ColorEntry entry;
            entry.name = c.value(u"name").toString();
            entry.material = c.value(u"material").toString();
            entry.hex = c.value(u"hex").toString();
            readExtras(c, &entry);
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

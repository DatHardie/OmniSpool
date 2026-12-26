#include "filamentdb.h"

#include "openspool.h"

#include <QCoreApplication>
#include <QDate>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
#include <QUrl>

#include <algorithm>
#include <tuple>

using namespace Qt::StringLiterals;

namespace {
const auto SpoolmanDbUrl = "https://donkie.github.io/SpoolmanDB/filaments.json"_L1;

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

QJsonObject writeEntry(const ColorEntry &c)
{
    QJsonObject o{{u"name"_s, c.name}, {u"material"_s, c.material}, {u"hex"_s, c.hex}};
    if (c.minTemp > 0)
        o.insert(u"temp"_s, QJsonArray{c.minTemp, c.maxTemp});
    QJsonArray weights;
    for (int w : c.weights)
        weights.append(w);
    if (!weights.isEmpty())
        o.insert(u"weights"_s, weights);
    QJsonArray diameters;
    for (double d : c.diameters)
        diameters.append(d);
    if (!diameters.isEmpty())
        o.insert(u"diameters"_s, diameters);
    if (c.density > 0)
        o.insert(u"density"_s, c.density);
    if (c.minBed > 0)
        o.insert(u"bed_temp"_s, QJsonArray{c.minBed, c.maxBed});
    QJsonObject spools;
    for (auto it = c.spoolWeights.begin(); it != c.spoolWeights.end(); ++it)
        spools.insert(QString::number(it.key()), it.value());
    if (!spools.isEmpty())
        o.insert(u"spool_weights"_s, spools);
    return o;
}

// Whole degrees, cut as in spoolmandb.py
int degrees(const QJsonValue &value)
{
    return int(value.toDouble());
}

template<typename T> void addSorted(QList<T> *list, T value)
{
    if (value > 0 && !list->contains(value)) {
        list->append(value);
        std::sort(list->begin(), list->end());
    }
}

} // namespace

QString ColorEntry::rgb() const
{
    const QString code = openspool::normalizeHex(hex);
    return code.size() == 6 ? code : QString();
}

FilamentDb::FilamentDb(QObject *parent)
    : QObject(parent)
{
}

QString FilamentDb::dbPath() const
{
    // Tests keep the real database untouched
    const QString overridePath = qEnvironmentVariable("OMNISPOOL_FILAMENT_DB");
    if (!overridePath.isEmpty())
        return overridePath;
    return QCoreApplication::applicationDirPath() + u"/data/filament_db.json"_s;
}

// Refreshed copy: builds and updates leave it
QString FilamentDb::userPath() const
{
    if (!qEnvironmentVariable("OMNISPOOL_FILAMENT_DB").isEmpty())
        return dbPath();
    const QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return base.isEmpty() ? QString() : base + u"/filament_db.json"_s;
}

bool FilamentDb::load()
{
    bool shipped = readFile(dbPath());
    // Override set: no working directory fallback
    if (!shipped && !QFile::exists(dbPath())
        && qEnvironmentVariable("OMNISPOOL_FILAMENT_DB").isEmpty())
        shipped = readFile(u"data/filament_db.json"_s); // run from the development environment
    // Own refresh, unless the program brings newer
    FilamentDb own;
    if (userPath() != dbPath() && own.readFile(userPath())
        && (!shipped || own.m_updated > m_updated)) {
        m_manufacturers = own.m_manufacturers;
        m_updated = own.m_updated;
        m_source = own.m_source;
        return true;
    }
    return shipped;
}

bool FilamentDb::readFile(const QString &path)
{
    QFile f(path);
    if (path.isEmpty() || !f.open(QIODevice::ReadOnly))
        return false;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject())
        return false;

    const QJsonObject root = doc.object();
    m_updated = root.value(u"updated").toString();
    m_source = root.value(u"source").toString();
    m_manufacturers.clear();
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
        m_manufacturers.append(m);
    }
    return !m_manufacturers.isEmpty();
}

bool FilamentDb::save(QString *error)
{
    QJsonArray makers;
    for (const Manufacturer &m : std::as_const(m_manufacturers)) {
        QJsonArray colors;
        for (const ColorEntry &c : m.colors)
            colors.append(writeEntry(c));
        makers.append(QJsonObject{{u"name"_s, m.name},
                                  {u"materials"_s, QJsonArray::fromStringList(m.materials)},
                                  {u"colors"_s, colors}});
    }
    const QJsonObject root{{u"source"_s, m_source}, {u"updated"_s, m_updated},
                           {u"manufacturers"_s, makers}};

    const QString path = userPath();
    if (path.isEmpty()) {
        if (error)
            *error = tr("no folder for user data");
        return false;
    }
    QDir().mkpath(QFileInfo(path).absolutePath());
    // Whole file or the old one
    QSaveFile f(path);
    const QByteArray data = QJsonDocument(root).toJson(QJsonDocument::Compact);
    if (f.open(QIODevice::WriteOnly) && f.write(data) == data.size() && f.commit())
        return true;
    if (error)
        *error = f.errorString();
    return false;
}

void FilamentDb::setDownload(const QUrl &url, int timeoutMs, qint64 maxBytes)
{
    m_url = url;
    m_timeoutMs = timeoutMs;
    m_maxBytes = maxBytes;
}

void FilamentDb::refreshFromInternet()
{
    if (!m_network)
        m_network = new QNetworkAccessManager(this);
    QNetworkRequest request(m_url.isEmpty() ? QUrl(SpoolmanDbUrl) : m_url);
    request.setTransferTimeout(m_timeoutMs);
    QNetworkReply *reply = m_network->get(request);
    limitReply(reply, m_maxBytes);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError && !isTooLong(reply)) {
            emit refreshed(false, tr("Download failed: %1").arg(reply->errorString()));
            return;
        }
        if (isTooLong(reply) || !compileAndApply(reply->readAll())) {
            emit refreshed(false, tr("Invalid response from SpoolmanDB."));
            return;
        }
        // In use already: refill the lists
        if (QString error; !save(&error)) {
            //: %1 makers, %2 date, %3 reason
            emit refreshed(true, tr("Filament database updated: %1 brands, as of %2. It "
                                    "could not be saved (%3) and applies until OmniSpool closes.")
                                     .arg(m_manufacturers.size())
                                     .arg(m_updated, error));
            return;
        }
        emit refreshed(true, tr("Filament database updated: %1 brands, as of %2.")
                                 .arg(m_manufacturers.size())
                                 .arg(m_updated));
    });
}

bool FilamentDb::compileAndApply(const QByteArray &rawSpoolmanJson)
{
    QJsonParseError perr{};
    const QJsonDocument doc = QJsonDocument::fromJson(rawSpoolmanJson, &perr);
    if (perr.error != QJsonParseError::NoError || !doc.isArray())
        return false;

    QHash<QString, QHash<QString, int>> materialsByMaker; // entries per material
    QHash<QString, QHash<QString, ColorEntry>> colorsByMaker; // key name|material|hex
    QSet<QString> tempConflicts;
    QSet<QString> bedConflicts;
    QSet<QString> densityConflicts;
    QSet<QString> spoolConflicts; // key and weight
    for (const QJsonValue &v : doc.array()) {
        const QJsonObject e = v.toObject();
        QString maker = e.value(u"manufacturer").toString().trimmed();
        if (maker.isEmpty())
            maker = u"Unknown"_s;
        QString material = e.value(u"material").toString().trimmed();
        if (material.isEmpty())
            material = u"Unknown"_s;
        const QString name = e.value(u"name").toString().trimmed();
        QString hex = e.value(u"color_hex").toString().trimmed();
        if (hex.isEmpty()) {
            const QJsonArray hexes = e.value(u"color_hexes").toArray();
            if (!hexes.isEmpty())
                hex = hexes.first().toString().trimmed();
        }
        if (name.isEmpty())
            continue;
        ++materialsByMaker[maker][material];
        // One entry per weight x diameter x color
        const QString key = maker + u'|' + name + u'|' + material + u'|' + hex;
        ColorEntry &entry = colorsByMaker[maker][name + u'|' + material + u'|' + hex];
        entry.name = name;
        entry.material = material;
        entry.hex = hex;
        const QJsonArray range = e.value(u"extruder_temp_range").toArray();
        const int single = degrees(e.value(u"extruder_temp"));
        int lo = 0, hi = 0;
        if (range.size() == 2 && degrees(range.at(0)) > 0 && degrees(range.at(1)) > 0) {
            lo = qMin(degrees(range.at(0)), degrees(range.at(1)));
            hi = qMax(degrees(range.at(0)), degrees(range.at(1)));
        } else if (single > 0) {
            lo = hi = single;
        }
        // Sources disagree: temperature stays empty
        if (lo > 0 && !tempConflicts.contains(key)) {
            if (entry.minTemp > 0 && (entry.minTemp != lo || entry.maxTemp != hi)) {
                entry.minTemp = entry.maxTemp = 0;
                tempConflicts.insert(key);
            } else {
                entry.minTemp = lo;
                entry.maxTemp = hi;
            }
        }
        addSorted(&entry.weights, qRound(e.value(u"weight").toDouble()));
        addSorted(&entry.diameters, e.value(u"diameter").toDouble());
        // compile_filaments.py: density, bed_temp, spool_weight
        const QJsonArray bedRange = e.value(u"bed_temp_range").toArray();
        int bedLo = degrees(e.value(u"bed_temp"));
        int bedHi = bedLo;
        if (bedRange.size() == 2 && degrees(bedRange.at(0)) > 0 && degrees(bedRange.at(1)) > 0) {
            bedLo = qMin(degrees(bedRange.at(0)), degrees(bedRange.at(1)));
            bedHi = qMax(degrees(bedRange.at(0)), degrees(bedRange.at(1)));
        }
        if (bedLo > 0 && !bedConflicts.contains(key)) {
            if (entry.minBed > 0 && (entry.minBed != bedLo || entry.maxBed != bedHi)) {
                entry.minBed = entry.maxBed = 0;
                bedConflicts.insert(key);
            } else {
                entry.minBed = bedLo;
                entry.maxBed = bedHi;
            }
        }
        const double density = e.value(u"density").toDouble();
        if (density > 0 && !densityConflicts.contains(key)) {
            if (entry.density > 0 && entry.density != density) {
                entry.density = 0;
                densityConflicts.insert(key);
            } else {
                entry.density = density;
            }
        }
        const int weight = qRound(e.value(u"weight").toDouble());
        const QString spoolKey = key + u'|' + QString::number(weight);
        if (weight > 0 && e.value(u"spool_weight").isDouble() && !spoolConflicts.contains(spoolKey)) {
            const double spool = e.value(u"spool_weight").toDouble();
            if (entry.spoolWeights.contains(weight) && entry.spoolWeights.value(weight) != spool) {
                entry.spoolWeights.remove(weight);
                spoolConflicts.insert(spoolKey);
            } else {
                entry.spoolWeights.insert(weight, spool);
            }
        }
    }

    QList<Manufacturer> result;
    QStringList makerNames = materialsByMaker.keys();
    makerNames.sort(Qt::CaseInsensitive);
    for (const QString &maker : std::as_const(makerNames)) {
        Manufacturer m;
        m.name = maker;
        // Most variants first, as in spoolmandb.py
        const QHash<QString, int> counts = materialsByMaker.value(maker);
        m.materials = counts.keys();
        std::sort(m.materials.begin(), m.materials.end(), [&counts](const QString &a, const QString &b) {
            const int na = counts.value(a), nb = counts.value(b);
            return na != nb ? na > nb : a.compare(b, Qt::CaseInsensitive) < 0;
        });
        m.colors = colorsByMaker.value(maker).values();
        std::sort(m.colors.begin(), m.colors.end(), [](const ColorEntry &a, const ColorEntry &b) {
            int order = a.material.compare(b.material, Qt::CaseInsensitive);
            if (order == 0)
                order = a.name.compare(b.name, Qt::CaseInsensitive);
            // Never equal: the same order every time
            return order != 0 ? order < 0
                              : std::tie(a.hex, a.material, a.name) < std::tie(b.hex, b.material, b.name);
        });
        result.append(m);
    }
    if (result.isEmpty()) // keep the data we have
        return false;

    m_manufacturers = result;
    m_source = u"SpoolmanDB (https://donkie.github.io/SpoolmanDB/)"_s;
    m_updated = QDate::currentDate().toString(Qt::ISODate);
    return true;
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

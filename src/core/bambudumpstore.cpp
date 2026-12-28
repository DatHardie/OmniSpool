#include "bambudumpstore.h"

#include "corebridge.h"

#include <OscBambuFlow.h>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QRandomGenerator>
#include <QSaveFile>
#include <QStandardPaths>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace {

QJsonObject readJsonObject(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    return doc.isObject() ? doc.object() : QJsonObject();
}

// Atomic: own scans exist only here
bool writeFile(const QString &path, const QByteArray &data)
{
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return false;
    f.write(data);
    return f.commit();
}

bool writeJson(const QString &path, const QJsonObject &object)
{
    return writeFile(path, QJsonDocument(object).toJson(QJsonDocument::Compact));
}

constexpr QLatin1StringView Between(" / "); // name and color

// Key as in tools/parsers/bambu.py
QString variantKey(const QString &name, const QString &color)
{
    return (name.isEmpty() ? u"(unknown)"_s : name) + Between + color;
}

// Adds to the index of the scans
void addToIndex(QJsonObject &index, const QString &uid, const QString &material, const QString &name,
                const QString &color)
{
    const QString key = variantKey(name, color);
    QJsonObject materials = index.take(u"materials").toObject();
    QJsonObject meta = index.take(u"meta").toObject();
    QJsonObject variants = materials.take(material).toObject();
    QJsonArray list = variants.take(key).toArray();
    list.append(uid);
    variants[key] = list;
    materials[material] = variants;
    meta[uid] = QJsonObject{{u"material"_s, material}, {u"name"_s, name}, {u"color"_s, color}, {u"source"_s, u"scan"_s}};
    index[u"materials"] = materials;
    index[u"meta"] = meta;
}

// Part of the collection
osc::bambu::ReadAt reader(QFile *file)
{
    return [file](std::size_t at, std::size_t size, osc::Bytes *out) {
        if (!file->seek(qint64(at)))
            return false;
        *out = corebridge::toBytes(file->read(qint64(size)));
        return out->size() == size;
    };
}

// false: not one, or cut off
// Each time: another program may have replaced it
bool openPack(QFile *file, osc::bambu::PackHead *head)
{
    return file->open(QIODevice::ReadOnly)
           && osc::bambu::parsePackHead(file->read(osc::bambu::PackHead::Size).toStdString(), head)
           && file->size() == qint64(head->dumpAt(head->count));
}

bool isPack(const QString &path)
{
    QFile file(path);
    osc::bambu::PackHead head;
    return openPack(&file, &head);
}

} // namespace

// ---------------------------------------------------------------------------
// BambuDump: Qt types around osc::bambu
// ---------------------------------------------------------------------------
namespace {

// One byte per UTF-16 unit, as toLatin1 before
std::string latin1(const QString &s)
{
    return corebridge::toBytes(s.toLatin1());
}

osc::bambu::Dump toCore(const BambuDump &d)
{
    return {latin1(d.uid), corebridge::toBytes(d.data)};
}

} // namespace

bool BambuDump::isValid() const
{
    return toCore(*this).isValid();
}

QList<QByteArray> BambuDump::deriveKeysA(const QByteArray &uid)
{
    QList<QByteArray> keys;
    for (const osc::Bytes &k : osc::bambu::Dump::deriveKeysA(corebridge::toBytes(uid), corebridge::hmacSha256))
        keys.append(corebridge::toQByteArray(k));
    return keys;
}

int BambuDump::addDerivedKeys()
{
    osc::bambu::Dump d = toCore(*this);
    const int filled = d.addDerivedKeys(corebridge::hmacSha256);
    if (filled > 0)
        data = corebridge::toQByteArray(d.data);
    return filled;
}

QString BambuDump::material() const
{
    return QString::fromLatin1(toCore(*this).material());
}

QString BambuDump::filamentName() const
{
    return QString::fromLatin1(toCore(*this).filamentName());
}

QString BambuDump::productionDate() const
{
    return QString::fromLatin1(toCore(*this).productionDate());
}

QString BambuDump::variantId() const
{
    return QString::fromLatin1(toCore(*this).variantId());
}

QString BambuDump::colorRgba() const
{
    return QString::fromLatin1(toCore(*this).colorRgba());
}

BambuDump BambuDump::fromJsonBlocks(const QString &uid, const QJsonArray &blocks)
{
    std::vector<std::string> hex;
    for (const QJsonValue &v : blocks)
        hex.push_back(latin1(v.toString()));
    const osc::bambu::Dump d = osc::bambu::Dump::fromHexBlocks(latin1(uid), hex);
    BambuDump dump;
    if (!d.data.empty()) {
        dump.uid = uid;
        dump.data = corebridge::toQByteArray(d.data);
    }
    return dump;
}

// ---------------------------------------------------------------------------
// BambuDumpStore
// ---------------------------------------------------------------------------
BambuDumpStore::BambuDumpStore(const QString &collection, const QString &scanDir)
    : m_scanDir(scanDir)
{
    if (isPack(collection))
        m_collection = collection;
}

datafiles::File BambuDumpStore::collectionFile()
{
    for (const datafiles::File &file : datafiles::files(osc::database::Kind::Bambu)) {
        if (isPack(file.path))
            return file;
    }
    return {};
}

// User data: builds and updates leave it alone
QString BambuDumpStore::defaultScanDir()
{
    // Tests keep the user's scans untouched
    const QString overrideDir = qEnvironmentVariable("OMNISPOOL_BAMBU_SCANS_DIR");
    if (!overrideDir.isEmpty())
        return overrideDir;
    const QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return base.isEmpty() ? QString() : base + u"/bambu_dumps"_s;
}

QString BambuDumpStore::scanDir() const
{
    return m_scanDir;
}

bool BambuDumpStore::load()
{
    m_materials.clear();
    m_entries.clear();
    QFile file(m_collection);
    osc::bambu::PackHead head;
    osc::Bytes index;
    if (!m_collection.isEmpty() && openPack(&file, &head))
        reader(&file)(osc::bambu::PackHead::indexAt(), head.indexSize, &index);
    const QJsonObject materials =
        QJsonDocument::fromJson(corebridge::toQByteArray(index)).object().value(u"materials").toObject();
    for (auto m = materials.begin(); m != materials.end(); ++m) {
        const QJsonObject variants = m.value().toObject();
        for (auto v = variants.begin(); v != variants.end(); ++v) {
            for (const QJsonValue &uid : v.value().toArray())
                addEntry(uid.toString(), {m.key(), v.key()});
        }
    }
    const bool found = !m_entries.isEmpty();
    m_scanIndex = m_scanDir.isEmpty() ? QJsonObject()
                                      : readJsonObject(QDir(m_scanDir).filePath(u"index.json"_s));
    addScans();
    adoptLooseScans();
    return found;
}

// Each UID once
void BambuDumpStore::addEntry(const QString &uid, const Entry &entry)
{
    if (m_entries.contains(uid))
        return;
    m_entries.insert(uid, entry);
    m_materials[entry.material][entry.variant].append(uid);
}

// Own scans after the collection
void BambuDumpStore::addScans()
{
    const QJsonObject scans = m_scanIndex.value(u"meta").toObject();
    for (auto it = scans.begin(); it != scans.end(); ++it) {
        const QJsonObject o = it.value().toObject();
        addEntry(it.key(), {o.value(u"material").toString(),
                            variantKey(o.value(u"name").toString(), o.value(u"color").toString())});
    }
}

// Files copied in, e.g. from the microSD card
// Only in memory: loading changes no file
void BambuDumpStore::adoptLooseScans()
{
    static const QRegularExpression name(u"^([0-9A-F]{8,20})\\.json$"_s);
    if (m_scanDir.isEmpty())
        return;
    QList<First> firsts;
    const QStringList files = QDir(m_scanDir).entryList({u"*.json"_s}, QDir::Files, QDir::Name);
    for (const QString &file : files) {
        const QString uid = name.match(file).captured(1);
        if (uid.isEmpty() || m_entries.contains(uid))
            continue;
        const BambuDump dump = readDump(uid);
        if (!dump.isValid() || dump.uid != uid || !dump.data.startsWith(QByteArray::fromHex(uid.toLatin1())))
            continue;
        if (firsts.isEmpty())
            firsts = firstDumps();
        if (addScan(dump, firsts))
            firsts.append({uid, dump, 1});
    }
}

QStringList BambuDumpStore::materials() const
{
    return m_materials.keys();
}

QStringList BambuDumpStore::variants(const QString &material) const
{
    return m_materials.value(material).keys();
}

QStringList BambuDumpStore::uids(const QString &material, const QString &variant) const
{
    return m_materials.value(material).value(variant);
}

int BambuDumpStore::totalDumps() const
{
    return int(m_entries.size());
}

osc::bambu::Found BambuDumpStore::findInCollection(const QString &uid, BambuDump *dump) const
{
    using osc::bambu::Found;
    if (m_collection.isEmpty())
        return Found::None;
    QFile file(m_collection);
    osc::bambu::PackHead head;
    if (!openPack(&file, &head))
        return Found::Kept;
    osc::bambu::Dump here;
    const Found found = osc::bambu::findInPack(head, reader(&file), corebridge::toStd(uid), &here);
    if (found == Found::Dump)
        *dump = {corebridge::fromStd(here.uid), corebridge::toQByteArray(here.data)};
    return found;
}

osc::bambu::Found BambuDumpStore::find(const QString &uid, BambuDump *dump) const
{
    using osc::bambu::Found;
    if (!osc::bambu::isFileName(corebridge::toStd(uid)))
        return Found::None;
    BambuDump here;
    Found found = findInCollection(uid, &here);
    if (QFile f(QDir(m_scanDir).filePath(uid + u".json"_s)); found != Found::Dump && !m_scanDir.isEmpty() && f.exists()) {
        const bool readable = f.open(QIODevice::ReadOnly);
        const QJsonObject o = QJsonDocument::fromJson(readable ? f.readAll() : QByteArray()).object();
        here = BambuDump::fromJsonBlocks(o.value(u"uid").toString(), o.value(u"blocks").toArray());
        found = std::max(found, osc::bambu::judge(corebridge::toStd(uid), readable, toCore(here), true));
    }
    if (found == Found::Dump) {
        here.addDerivedKeys();
        *dump = here;
    }
    return found;
}

BambuDump BambuDumpStore::readDump(const QString &uid) const
{
    BambuDump dump;
    return find(uid, &dump) == osc::bambu::Found::Dump ? dump : BambuDump();
}

BambuDumpStore::Pick BambuDumpStore::pickRandom(const QString &material, const QString &variant,
                                                const QString &before) const
{
    const auto text = [](const char *source) { return QCoreApplication::translate("BambuTab", source); };
    const QStringList list = uids(material, variant);
    if (list.isEmpty())
        return {u"not_found"_s,
                text(QT_TRANSLATE_NOOP("BambuTab", "No dump available for this material and filament/color.")), {}};
    // Not usable: the clone tells the last reason
    BambuDump dump;
    QString last, chosen;
    osc::bambu::draw(
        std::uint32_t(list.size()), QRandomGenerator::global()->generate(), corebridge::toStd(before),
        [&list](std::uint32_t i) { return corebridge::toStd(list.at(i)); },
        [&](const std::string &uid) {
            last = corebridge::fromStd(uid);
            const BambuDump one = readDump(last);
            if (!one.isValid())
                return false;
            dump = one;
            chosen = last;
            osc::Text error;
            return osc::bambu::CloneFlow({{}, {}, corebridge::hmacSha256}).start(toCore(one), &error);
        });
    if (!dump.isValid())
        return {proto::str(osc::code::Failed),
                text(QT_TRANSLATE_NOOP("BambuTab", "Bambu dump could not be loaded: %1")).arg(last), {}};
    return {{},
            text(QT_TRANSLATE_NOOP("BambuTab", "Randomly chosen dump: UID %1 (%2 / %3, %4 of %5)"))
                .arg(dump.uid, material, variant)
                .arg(list.indexOf(chosen) + 1)
                .arg(list.size()),
            dump};
}

bool BambuDumpStore::saveScan(const BambuDump &dump, QString *path)
{
    if (!dump.isValid() || !osc::bambu::isFileName(corebridge::toStd(dump.uid)) || m_scanDir.isEmpty() || !QDir().mkpath(m_scanDir))
        return false;
    const QString file = QDir(m_scanDir).filePath(dump.uid + u".json"_s);
    if (!writeFile(file, corebridge::toQByteArray(toCore(dump).toJson())))
        return false;
    if (path)
        *path = file;
    registerScan(dump);
    return true;
}

bool BambuDumpStore::registerScan(const BambuDump &dump)
{
    return addScan(dump, firstDumps()) && writeScanIndex();
}

bool BambuDumpStore::addScan(const BambuDump &dump, const QList<First> &firsts)
{
    // Key: name (block 4) / RGBA (block 5)
    QString material = dump.material();
    if (material.isEmpty() || m_entries.contains(dump.uid))
        return false;
    QString name = dump.filamentName();
    QString color = dump.colorRgba();
    // Collection entry found: use its color name
    if (const auto match = m_entries.constFind(matchingDump(dump, firsts)); match != m_entries.constEnd()) {
        const qsizetype at = match->variant.lastIndexOf(Between);
        material = match->material;
        name = match->variant.left(at);
        color = match->variant.mid(at + Between.size());
    }
    addEntry(dump.uid, {material, variantKey(name, color)});
    addToIndex(m_scanIndex, dump.uid, material, name, color);
    return true;
}

QList<BambuDumpStore::First> BambuDumpStore::firstDumps() const
{
    QList<First> list;
    for (const QMap<QString, QStringList> &variants : m_materials) {
        for (const QStringList &uids : variants) {
            const BambuDump dump = readDump(uids.first());
            if (dump.isValid())
                list.append({uids.first(), dump, uids.size()});
        }
    }
    return list;
}

// First dump of the best matching index entry
QString BambuDumpStore::matchingDump(const BambuDump &dump, const QList<First> &firsts)
{
    const QString variant = dump.variantId();
    const QString name = dump.filamentName();
    QString best;
    int bestScore = 0;
    qsizetype bestCount = 0;
    for (const First &first : firsts) {
        // Variant ID first, else name and color
        int score = 0;
        if (!variant.isEmpty() && first.dump.variantId() == variant)
            score = 2;
        else if (!name.isEmpty() && first.dump.filamentName() == name
                 && first.dump.colorRgba() == dump.colorRgba())
            score = 1;
        if (score > bestScore || (score > 0 && score == bestScore && first.count > bestCount)) {
            best = first.uid;
            bestScore = score;
            bestCount = first.count;
        }
    }
    return best;
}

bool BambuDumpStore::writeScanIndex() const
{
    return writeJson(QDir(m_scanDir).filePath(u"index.json"_s), m_scanIndex);
}

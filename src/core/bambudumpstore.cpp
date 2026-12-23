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

// Key as in tools/parsers/bambu.py
void addEntry(QJsonObject &index, const QString &uid, const QJsonObject &entry)
{
    const QString name = entry.value(u"name").toString();
    const QString key = (name.isEmpty() ? u"(unknown)"_s : name) + u" / "_s
                        + entry.value(u"color").toString();
    const QString material = entry.value(u"material").toString();
    QJsonObject materials = index.take(u"materials").toObject();
    QJsonObject meta = index.take(u"meta").toObject();
    QJsonObject variants = materials.take(material).toObject();
    QJsonArray list = variants.take(key).toArray();
    list.append(uid);
    variants[key] = list;
    materials[material] = variants;
    meta[uid] = entry;
    index[u"materials"] = materials;
    index[u"meta"] = meta;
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

// Null when empty, as before
QString orNull(const std::string &s)
{
    return s.empty() ? QString() : QString::fromLatin1(s);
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

bool BambuDump::sameClone(const BambuDump &a, const BambuDump &b)
{
    return osc::bambu::Dump::sameClone(toCore(a), toCore(b));
}

QList<QByteArray> BambuDump::deriveKeysA(const QByteArray &uid)
{
    QList<QByteArray> keys;
    for (const osc::Bytes &k : osc::bambu::Dump::deriveKeysA(corebridge::toBytes(uid), corebridge::hmacSha256))
        keys.append(corebridge::toQByteArray(k));
    return keys;
}

QList<QByteArray> BambuDump::deriveKeysB(const QByteArray &uid)
{
    QList<QByteArray> keys;
    for (const osc::Bytes &k : osc::bambu::Dump::deriveKeysB(corebridge::toBytes(uid), corebridge::hmacSha256))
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

QString BambuDump::text(int block) const
{
    return orNull(toCore(*this).text(block));
}

QString BambuDump::variantId() const
{
    return orNull(toCore(*this).variantId());
}

QString BambuDump::colorRgba() const
{
    return QString::fromLatin1(toCore(*this).colorRgba());
}

QJsonArray BambuDump::toJsonBlocks() const
{
    const osc::bambu::Dump d = toCore(*this);
    QJsonArray blocks;
    for (int i = 0; i < BlockCount; ++i)
        blocks.append(QString::fromLatin1(d.blockHex(i)));
    return blocks;
}

QString BambuDump::toHex() const
{
    return orNull(toCore(*this).toHex());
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
BambuDumpStore::BambuDumpStore(const QString &dir, const QString &scanDir)
    : m_dir(dir)
    , m_scanDir(scanDir)
{
}

QString BambuDumpStore::defaultDir()
{
    // Tests keep the real collection untouched
    const QString overrideDir = qEnvironmentVariable("OMNISPOOL_BAMBU_DUMPS_DIR");
    if (!overrideDir.isEmpty())
        return overrideDir;

    // Neu data/bambu_dumps, alte Ablage weiter nutzbar
    const QString app = QCoreApplication::applicationDirPath();
    const QString current = app + u"/data/bambu_dumps"_s;
    const QString legacy = app + u"/bambu_dumps"_s;
    if (!QDir(current).exists() && QDir(legacy).exists())
        return legacy;
    return current;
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

QString BambuDumpStore::dir() const
{
    return m_dir;
}

QString BambuDumpStore::scanDir() const
{
    return m_scanDir;
}

bool BambuDumpStore::load()
{
    m_index = readJsonObject(QDir(m_dir).filePath(u"index.json"_s));
    m_scanIndex = m_scanDir.isEmpty() ? QJsonObject()
                                      : readJsonObject(QDir(m_scanDir).filePath(u"index.json"_s));
    adoptOldScans();
    addScans();
    adoptLooseScans();
    return !m_index.isEmpty();
}

// Older versions saved scans into the collection
void BambuDumpStore::adoptOldScans()
{
    static const QRegularExpression hexUid(u"^[0-9A-Fa-f]{8,20}$"_s);
    if (m_scanDir.isEmpty())
        return;
    const QJsonObject meta = m_index.value(u"meta").toObject();
    bool changed = false;
    for (auto it = meta.begin(); it != meta.end(); ++it) {
        const QJsonObject entry = it.value().toObject();
        if (entry.value(u"source").toString() != u"scan" || !hexUid.match(it.key()).hasMatch()
            || m_scanIndex.value(u"meta").toObject().contains(it.key()))
            continue;
        // Copy only, the old file stays
        const QString from = QDir(m_dir).filePath(it.key() + u".json"_s);
        const QString to = QDir(m_scanDir).filePath(it.key() + u".json"_s);
        if (!QFile::exists(from) || !QDir().mkpath(m_scanDir)
            || (!QFile::exists(to) && !QFile::copy(from, to)))
            continue;
        addEntry(m_scanIndex, it.key(), entry);
        changed = true;
    }
    if (changed)
        writeScanIndex();
}

// Own scans after the collection, each UID once
void BambuDumpStore::addScans()
{
    const QJsonObject scans = m_scanIndex.value(u"meta").toObject();
    for (auto it = scans.begin(); it != scans.end(); ++it) {
        if (!m_index.value(u"meta").toObject().contains(it.key()))
            addEntry(m_index, it.key(), it.value().toObject());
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
        if (uid.isEmpty() || m_index.value(u"meta").toObject().contains(uid))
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
    QStringList names = m_index.value(u"materials").toObject().keys();
    names.sort();
    return names;
}

QStringList BambuDumpStore::variants(const QString &material) const
{
    QStringList names = m_index.value(u"materials").toObject().value(material).toObject().keys();
    names.sort();
    return names;
}

QStringList BambuDumpStore::uids(const QString &material, const QString &variant) const
{
    QStringList out;
    const QJsonArray arr = m_index.value(u"materials").toObject().value(material).toObject()
                               .value(variant).toArray();
    for (const QJsonValue &v : arr)
        out << v.toString();
    return out;
}

int BambuDumpStore::dumpCount(const QString &material, const QString &variant) const
{
    const QJsonObject variants = m_index.value(u"materials").toObject().value(material).toObject();
    int n = 0;
    for (auto it = variants.begin(); it != variants.end(); ++it) {
        if (variant.isEmpty() || it.key() == variant)
            n += it.value().toArray().size();
    }
    return n;
}

int BambuDumpStore::totalDumps() const
{
    return m_index.value(u"meta").toObject().size();
}

QString BambuDumpStore::collectionDate() const
{
    const QString sources = QDir(m_dir).filePath(u"../sources.json"_s);
    return readJsonObject(sources).value(u"bambu").toObject().value(u"date").toString();
}

osc::bambu::Found BambuDumpStore::find(const QString &uid, BambuDump *dump) const
{
    using osc::bambu::Found;
    if (!osc::bambu::isFileName(corebridge::toStd(uid)))
        return Found::None;
    Found found = Found::None;
    for (const QString &dir : {m_dir, m_scanDir}) {
        QFile f(QDir(dir).filePath(uid + u".json"_s));
        if (dir.isEmpty() || !f.exists())
            continue;
        const bool readable = f.open(QIODevice::ReadOnly);
        const QJsonObject o = QJsonDocument::fromJson(readable ? f.readAll() : QByteArray()).object();
        BambuDump here = BambuDump::fromJsonBlocks(o.value(u"uid").toString(), o.value(u"blocks").toArray());
        const Found one = osc::bambu::judge(corebridge::toStd(uid), readable, toCore(here), dir == m_scanDir);
        if (one == Found::Dump) {
            here.addDerivedKeys();
            *dump = here;
            return one;
        }
        found = std::max(found, one);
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
    // Not usable: the clone tells the reason of the last one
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
        return {u"failed"_s,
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
    // Schluessel: Name (Block 4) / RGBA (Block 5)
    QString material = dump.material();
    if (material.isEmpty() || m_index.value(u"meta").toObject().contains(dump.uid))
        return false;
    QString name = dump.filamentName();
    QString color = dump.colorRgba();
    // Collection entry found: use its color name
    const QJsonObject match =
        m_index.value(u"meta").toObject().value(matchingDump(dump, firsts)).toObject();
    if (!match.isEmpty()) {
        material = match.value(u"material").toString();
        name = match.value(u"name").toString();
        color = match.value(u"color").toString();
    }
    const QJsonObject entry{{u"material"_s, material}, {u"name"_s, name},
                            {u"color"_s, color}, {u"source"_s, u"scan"_s}};
    addEntry(m_index, dump.uid, entry);
    addEntry(m_scanIndex, dump.uid, entry);
    return true;
}

QList<BambuDumpStore::First> BambuDumpStore::firstDumps() const
{
    QList<First> list;
    const QJsonObject materials = m_index.value(u"materials").toObject();
    for (auto m = materials.begin(); m != materials.end(); ++m) {
        const QJsonObject variants = m.value().toObject();
        for (auto v = variants.begin(); v != variants.end(); ++v) {
            const QJsonArray uids = v.value().toArray();
            if (uids.isEmpty())
                continue;
            const QString uid = uids.first().toString();
            const BambuDump dump = readDump(uid);
            if (dump.isValid())
                list.append({uid, dump, uids.size()});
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

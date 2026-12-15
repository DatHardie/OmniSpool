#include "bambudumpstore.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QMessageAuthenticationCode>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>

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
bool writeJson(const QString &path, const QJsonObject &object)
{
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return false;
    f.write(QJsonDocument(object).toJson(QJsonDocument::Compact));
    return f.commit();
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

// Printable ASCII up to the first zero byte
QString printable(const QByteArray &bytes)
{
    QString out;
    for (const char c : bytes) {
        if (c == 0)
            break;
        if (c >= 32 && c < 127)
            out += QLatin1Char(c);
    }
    return out.trimmed();
}

// UID as file name: no path
bool isFileName(const QString &uid)
{
    static const QRegularExpression safe(u"^[0-9A-Za-z]{1,20}\\z"_s);
    return safe.match(uid).hasMatch();
}

} // namespace

// ---------------------------------------------------------------------------
// BambuDump
// ---------------------------------------------------------------------------
bool BambuDump::isValid() const
{
    return !uid.isEmpty() && data.size() == BlockCount * BlockSize;
}

// HKDF-SHA256 (RFC 5869) as RFID Tag Guide deriveKeys.py
bool BambuDump::sameClone(const BambuDump &a, const BambuDump &b)
{
    if (a.uid.compare(b.uid, Qt::CaseInsensitive) != 0 || a.data.size() != b.data.size())
        return false;
    for (int blk = 0; blk < BlockCount; ++blk) {
        const qsizetype at = qsizetype(blk) * BlockSize;
        const bool trailer = blk % 4 == 3;
        const qsizetype from = trailer ? at + 6 : at;
        const qsizetype len = trailer ? 4 : BlockSize;
        if (a.data.mid(from, len) != b.data.mid(from, len))
            return false;
    }
    return true;
}

QList<QByteArray> BambuDump::deriveKeysA(const QByteArray &uid)
{
    static const unsigned char master[16] = {0x9a, 0x75, 0x9c, 0xf2, 0xc4, 0xf7, 0xca, 0xff,
                                             0x22, 0x2c, 0xb9, 0x76, 0x9b, 0x41, 0xbc, 0x96};
    if (uid.isEmpty())
        return {};
    const QByteArray salt(reinterpret_cast<const char *>(master), sizeof(master));
    const QByteArray prk = QMessageAuthenticationCode::hash(uid, salt, QCryptographicHash::Sha256);
    const QByteArray info("RFID-A\0", 7);
    QByteArray out;
    QByteArray t;
    for (int counter = 1; out.size() < 16 * 6; ++counter) {
        t = QMessageAuthenticationCode::hash(t + info + QByteArray(1, char(counter)), prk,
                                             QCryptographicHash::Sha256);
        out += t;
    }
    QList<QByteArray> keys;
    for (int i = 0; i < 16; ++i)
        keys.append(out.mid(i * 6, 6));
    return keys;
}

// Key A never reads back: fill zeros
int BambuDump::addDerivedKeys()
{
    const QByteArray hex = uid.toLatin1();
    const QByteArray bytes = QByteArray::fromHex(hex);
    if (!isValid() || bytes.isEmpty() || bytes.toHex().compare(hex, Qt::CaseInsensitive) != 0)
        return 0;
    const QList<QByteArray> keys = deriveKeysA(bytes);
    int filled = 0;
    for (int sector = 0; sector < 16; ++sector) {
        const qsizetype at = qsizetype(sector * 4 + 3) * BlockSize;
        if (data.mid(at, 6) != QByteArray(6, '\0'))
            continue;
        data.replace(at, 6, keys.at(sector));
        ++filled;
    }
    return filled;
}

QString BambuDump::text(int block) const
{
    return printable(data.mid(block * BlockSize, BlockSize));
}

QString BambuDump::variantId() const
{
    return printable(data.mid(BlockSize, 8));
}

QString BambuDump::colorRgba() const
{
    return u'#' + QString::fromLatin1(data.mid(5 * BlockSize, 4).toHex().toUpper());
}

QJsonArray BambuDump::toJsonBlocks() const
{
    QJsonArray blocks;
    for (int i = 0; i < BlockCount; ++i)
        blocks.append(QString::fromLatin1(data.mid(i * BlockSize, BlockSize).toHex().toUpper()));
    return blocks;
}

QString BambuDump::toHex() const
{
    return QString::fromLatin1(data.toHex().toUpper());
}

BambuDump BambuDump::fromJsonBlocks(const QString &uid, const QJsonArray &blocks)
{
    BambuDump dump;
    if (blocks.size() != BlockCount)
        return dump;
    QByteArray data;
    for (const QJsonValue &v : blocks) {
        const QByteArray hex = v.toString().toLatin1();
        const QByteArray bytes = QByteArray::fromHex(hex);
        if (hex.size() != 2 * BlockSize || bytes.size() != BlockSize)
            return dump;
        data += bytes;
    }
    dump.uid = uid;
    dump.data = data;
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

// Collection first, then own scans
BambuDump BambuDumpStore::readDump(const QString &uid) const
{
    if (!isFileName(uid))
        return {};
    const auto read = [&uid](const QString &dir) {
        const QJsonObject o = readJsonObject(QDir(dir).filePath(uid + u".json"_s));
        return BambuDump::fromJsonBlocks(o.value(u"uid").toString(),
                                         o.value(u"blocks").toArray());
    };
    BambuDump dump = read(m_dir);
    if (!dump.isValid() && !m_scanDir.isEmpty())
        dump = read(m_scanDir);
    dump.addDerivedKeys();
    return dump;
}

bool BambuDumpStore::saveScan(const BambuDump &dump, QString *path)
{
    if (!dump.isValid() || !isFileName(dump.uid) || m_scanDir.isEmpty() || !QDir().mkpath(m_scanDir))
        return false;
    const QString file = QDir(m_scanDir).filePath(dump.uid + u".json"_s);
    const QJsonObject o{{u"uid"_s, dump.uid}, {u"blocks"_s, dump.toJsonBlocks()}};
    if (!writeJson(file, o))
        return false;
    if (path)
        *path = file;
    registerScan(dump);
    return true;
}

bool BambuDumpStore::registerScan(const BambuDump &dump)
{
    // Schluessel: Name (Block 4) / RGBA (Block 5)
    QString material = dump.material();
    if (material.isEmpty() || m_index.value(u"meta").toObject().contains(dump.uid))
        return false;
    QString name = dump.filamentName();
    QString color = dump.colorRgba();
    // Collection entry found: use its color name
    const QJsonObject match =
        m_index.value(u"meta").toObject().value(matchingDump(dump)).toObject();
    if (!match.isEmpty()) {
        material = match.value(u"material").toString();
        name = match.value(u"name").toString();
        color = match.value(u"color").toString();
    }
    const QJsonObject entry{{u"material"_s, material}, {u"name"_s, name},
                            {u"color"_s, color}, {u"source"_s, u"scan"_s}};
    addEntry(m_index, dump.uid, entry);
    addEntry(m_scanIndex, dump.uid, entry);
    return writeScanIndex();
}

// First dump of the best matching index entry
QString BambuDumpStore::matchingDump(const BambuDump &dump) const
{
    const QString variant = dump.variantId();
    const QString name = dump.filamentName();
    QString best;
    int bestScore = 0;
    qsizetype bestCount = 0;
    const QJsonObject materials = m_index.value(u"materials").toObject();
    for (auto m = materials.begin(); m != materials.end(); ++m) {
        const QJsonObject variants = m.value().toObject();
        for (auto v = variants.begin(); v != variants.end(); ++v) {
            const QJsonArray uids = v.value().toArray();
            if (uids.isEmpty())
                continue;
            const BambuDump first = readDump(uids.first().toString());
            if (!first.isValid())
                continue;
            // Variant ID first, else name and color
            int score = 0;
            if (!variant.isEmpty() && first.variantId() == variant)
                score = 2;
            else if (!name.isEmpty() && first.filamentName() == name
                     && first.colorRgba() == dump.colorRgba())
                score = 1;
            if (score > bestScore || (score > 0 && score == bestScore && uids.size() > bestCount)) {
                best = uids.first().toString();
                bestScore = score;
                bestCount = uids.size();
            }
        }
    }
    return best;
}

bool BambuDumpStore::writeScanIndex() const
{
    return writeJson(QDir(m_scanDir).filePath(u"index.json"_s), m_scanIndex);
}

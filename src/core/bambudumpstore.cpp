#include "bambudumpstore.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QtGlobal>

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

bool writeJson(const QString &path, const QJsonObject &object)
{
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    return f.write(QJsonDocument(object).toJson(QJsonDocument::Compact)) >= 0;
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

} // namespace

// ---------------------------------------------------------------------------
// BambuDump
// ---------------------------------------------------------------------------
bool BambuDump::isValid() const
{
    return !uid.isEmpty() && data.size() == BlockCount * BlockSize;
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
BambuDumpStore::BambuDumpStore(const QString &dir)
    : m_dir(dir)
{
}

QString BambuDumpStore::defaultDir()
{
    // Overridable for tests so they do not delete or modify the collection
    // in the build directory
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

QString BambuDumpStore::dir() const
{
    return m_dir;
}

bool BambuDumpStore::load()
{
    m_index = readJsonObject(QDir(m_dir).filePath(u"index.json"_s));
    return !m_index.isEmpty();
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

BambuDump BambuDumpStore::readDump(const QString &uid) const
{
    const QJsonObject o = readJsonObject(QDir(m_dir).filePath(uid + u".json"_s));
    return BambuDump::fromJsonBlocks(o.value(u"uid").toString(), o.value(u"blocks").toArray());
}

bool BambuDumpStore::saveScan(const BambuDump &dump, QString *path)
{
    if (!dump.isValid() || !QDir().mkpath(m_dir))
        return false;
    const QString file = QDir(m_dir).filePath(dump.uid + u".json"_s);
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
    QJsonObject meta = m_index.value(u"meta").toObject();
    if (material.isEmpty() || meta.contains(dump.uid))
        return false;
    QString name = dump.filamentName();
    QString color = dump.colorRgba();
    QString key = (name.isEmpty() ? u"(unknown)"_s : name) + u" / "_s + color;
    // Collection entry found: use its color name
    const QJsonObject match = meta.value(matchingDump(dump)).toObject();
    if (!match.isEmpty()) {
        material = match.value(u"material").toString();
        name = match.value(u"name").toString();
        color = match.value(u"color").toString();
        key = name + u" / "_s + color;
    }

    QJsonObject materials = m_index.value(u"materials").toObject();
    QJsonObject variants = materials.value(material).toObject();
    QJsonArray list = variants.value(key).toArray();
    list.append(dump.uid);
    variants[key] = list;
    materials[material] = variants;
    m_index[u"materials"] = materials;
    meta[dump.uid] = QJsonObject{{u"material"_s, material}, {u"name"_s, name},
                                 {u"color"_s, color}, {u"source"_s, u"scan"_s}};
    m_index[u"meta"] = meta;
    return writeIndex();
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

bool BambuDumpStore::writeIndex() const
{
    return writeJson(QDir(m_dir).filePath(u"index.json"_s), m_index);
}

#include "tagkeys.h"

#include "bambudumpstore.h"
#include "corebridge.h"

// Qt types around osc::tagkeys
namespace tagkeys {

namespace {

std::vector<std::vector<osc::tagkeys::Key>> sectorsToCore(const QList<QList<Key>> &sectors)
{
    std::vector<std::vector<osc::tagkeys::Key>> out;
    for (const QList<Key> &list : sectors) {
        std::vector<osc::tagkeys::Key> keys;
        for (const Key &k : list)
            keys.push_back(toCore(k));
        out.push_back(std::move(keys));
    }
    return out;
}

QList<QList<Key>> sectorsFromCore(const std::vector<std::vector<osc::tagkeys::Key>> &sectors)
{
    QList<QList<Key>> out;
    for (const auto &list : sectors) {
        QList<Key> keys;
        for (const osc::tagkeys::Key &k : list)
            keys.append(fromCore(k));
        out.append(keys);
    }
    return out;
}

} // namespace

osc::tagkeys::Key toCore(const Key &key)
{
    return {corebridge::toBytes(key.key), key.source};
}

Key fromCore(const osc::tagkeys::Key &key)
{
    return {corebridge::orNullBytes(key.key), key.source};
}

osc::tagkeys::Keys toCore(const Keys &keys)
{
    osc::tagkeys::Keys out;
    out.classicA = sectorsToCore(keys.classicA);
    out.classicB = sectorsToCore(keys.classicB);
    for (const QByteArray &p : keys.ntagPasswords)
        out.ntagPasswords.push_back(corebridge::toBytes(p));
    return out;
}

Keys fromCore(const osc::tagkeys::Keys &keys)
{
    Keys out;
    out.classicA = sectorsFromCore(keys.classicA);
    out.classicB = sectorsFromCore(keys.classicB);
    for (const osc::Bytes &p : keys.ntagPasswords)
        out.ntagPasswords.append(corebridge::orNullBytes(p));
    return out;
}

Keys forUid(const QString &uid, int sectors, const BambuDump &dump)
{
    const std::string id = corebridge::toStd(uid);
    // Same UID with Qt's case folding, as before
    const bool same = dump.uid.compare(uid, Qt::CaseInsensitive) == 0;
    const osc::bambu::Dump core{same ? id : corebridge::toStd(dump.uid), corebridge::toBytes(dump.data)};
    return fromCore(osc::tagkeys::forUid(id, sectors, core, corebridge::hmacSha256));
}

void addPassword(Keys *keys, const QByteArray &pwdPack)
{
    osc::tagkeys::Keys core = toCore(*keys);
    osc::tagkeys::addPassword(&core, corebridge::toBytes(pwdPack));
    *keys = fromCore(core);
}

void addKeys(Keys *keys, const Keys &more)
{
    osc::tagkeys::Keys core = toCore(*keys);
    osc::tagkeys::addKeys(&core, toCore(more));
    *keys = fromCore(core);
}

QString sourceName(Source source)
{
    return corebridge::orNull(osc::tagkeys::sourceName(source));
}

} // namespace tagkeys

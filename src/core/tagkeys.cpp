#include "tagkeys.h"

#include "bambudumpstore.h"
#include "mfc.h"

#include <QCoreApplication>

namespace tagkeys {

namespace {

void append(QList<Key> *list, const QByteArray &key, Source source)
{
    if (key.size() != 6)
        return;
    for (const Key &k : *list) {
        if (k.key == key)
            return;
    }
    list->append({key, source});
}

} // namespace

Keys forUid(const QString &uid, int sectors, const BambuDump &dump)
{
    Keys keys;
    const QByteArray zero(6, '\0');
    // Bambu Lab tags are 1K
    const QList<QByteArray> bambu = sectors == 16
        ? BambuDump::deriveKeysA(QByteArray::fromHex(uid.toLatin1()))
        : QList<QByteArray>();
    const bool useDump = dump.isValid() && sectors == 16
        && dump.uid.compare(uid, Qt::CaseInsensitive) == 0;
    for (int s = 0; s < sectors; ++s) {
        QList<Key> a;
        QList<Key> b;
        append(&a, mfc::transportKey(), Source::Transport);
        append(&a, mfc::madKeyA(), Source::Mad);
        append(&a, mfc::ndefKeyA(), Source::Ndef);
        if (bambu.size() == 16)
            append(&a, bambu.at(s), Source::Bambu);
        append(&b, mfc::transportKey(), Source::Transport);
        if (useDump) {
            const QByteArray t = dump.data.mid((s * 4 + 3) * BambuDump::BlockSize,
                                               BambuDump::BlockSize);
            if (t.left(6) != zero)
                append(&a, t.left(6), Source::Dump);
            if (t.mid(10, 6) != zero)
                append(&b, t.mid(10, 6), Source::Dump);
        }
        append(&a, zero, Source::Zero);
        append(&b, zero, Source::Zero); // clones of own scans
        keys.classicA.append(a);
        keys.classicB.append(b);
    }
    return keys;
}

void addPassword(Keys *keys, const QByteArray &pwdPack)
{
    if (pwdPack.size() != 6)
        return;
    for (QList<Key> &b : keys->classicB)
        append(&b, pwdPack, Source::Password);
    if (!keys->ntagPasswords.contains(pwdPack))
        keys->ntagPasswords.append(pwdPack);
}

void addKeys(Keys *keys, const Keys &more)
{
    for (qsizetype s = 0; s < qMin(keys->classicA.size(), more.classicA.size()); ++s) {
        for (const Key &k : more.classicA.at(s))
            append(&keys->classicA[s], k.key, k.source);
    }
    for (qsizetype s = 0; s < qMin(keys->classicB.size(), more.classicB.size()); ++s) {
        for (const Key &k : more.classicB.at(s))
            append(&keys->classicB[s], k.key, k.source);
    }
}

QString sourceName(Source source)
{
    switch (source) {
    case Source::Transport:
        return QCoreApplication::translate("tagkeys", "transport");
    case Source::Mad:
        return QCoreApplication::translate("tagkeys", "MAD");
    case Source::Ndef:
        return QCoreApplication::translate("tagkeys", "NDEF");
    case Source::Bambu:
        return QCoreApplication::translate("tagkeys", "Bambu");
    case Source::Dump:
        return QCoreApplication::translate("tagkeys", "dump");
    case Source::Zero:
        return QCoreApplication::translate("tagkeys", "zero");
    case Source::Password:
        return QCoreApplication::translate("tagkeys", "password");
    case Source::Read:
        return QCoreApplication::translate("tagkeys", "readable");
    }
    return {};
}

} // namespace tagkeys

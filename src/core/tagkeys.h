#ifndef TAGKEYS_H
#define TAGKEYS_H

#include <OscTagKeys.h>

#include <QByteArray>
#include <QList>
#include <QString>

struct BambuDump;

// Key candidates for a tag, by origin
namespace tagkeys {

using Source = osc::tagkeys::Source;

struct Key
{
    QByteArray key;
    Source source = Source::Transport;
    bool isEmpty() const { return key.isEmpty(); }
};

struct Keys
{
    QList<QList<Key>> classicA;      // per sector, in order
    QList<QList<Key>> classicB;      // per sector, in order
    QList<QByteArray> ntagPasswords; // PWD + PACK, 6 bytes
};

// Defaults, Bambu keys of the UID, stored dump
Keys forUid(const QString &uid, int sectors, const BambuDump &dump);
// OmniSpool password: MFC key B, NTAG PWD+PACK
void addPassword(Keys *keys, const QByteArray &pwdPack);
// Keys known from elsewhere, per sector
void addKeys(Keys *keys, const Keys &more);
QString sourceName(Source source);
osc::tagkeys::Key toCore(const Key &key);
Key fromCore(const osc::tagkeys::Key &key);
osc::tagkeys::Keys toCore(const Keys &keys);
Keys fromCore(const osc::tagkeys::Keys &keys);

} // namespace tagkeys

#endif // TAGKEYS_H

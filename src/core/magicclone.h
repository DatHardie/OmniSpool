#ifndef MAGICCLONE_H
#define MAGICCLONE_H

#include "commandsequence.h"

#include <OscMagicClone.h>

#include <QByteArray>
#include <QList>

// Reader steps for magic card clones
namespace magicclone {

inline constexpr int GtuTimeoutMs = osc::magicclone::GtuTimeoutMs;

// Gen 1 backdoor write, as Proxmark3 cload
QList<CommandSequence::Step> ufuidWrite(const QByteArray &blocks, int firstBlock = 0);
// Seal UFUID for good (RFID Tag Guide WriteTags.md)
QList<CommandSequence::Step> ufuidSeal();
// Gen 2/FUID: block 0, then the rest
QList<CommandSequence::Step> cuidWrite(const QByteArray &blocks, const QString &targetUid,
                                       int maxLine);
// Gen 4 GTU write with password
QList<CommandSequence::Step> gtuWrite(const QByteArray &blocks,
                                      const QByteArray &password = QByteArray(4, '\0'),
                                      int firstBlock = 0);
// Same tag as checked: select and every wupa
QList<CommandSequence::Step> boundTo(const QString &uid, QList<CommandSequence::Step> steps,
                                     const QString &newUid = {});

} // namespace magicclone

#endif // MAGICCLONE_H

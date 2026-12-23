#ifndef MAGICCLONE_H
#define MAGICCLONE_H

#include "commandsequence.h"

#include <OscMagicClone.h>

#include <QByteArray>
#include <QList>

// Reader steps for magic card clones
namespace magicclone {

// Gen 1 backdoor write, as Proxmark3 cload
QList<CommandSequence::Step> ufuidWrite(const QByteArray &blocks, int firstBlock = 0);
// Gen 4 GTU write with password
QList<CommandSequence::Step> gtuWrite(const QByteArray &blocks,
                                      const QByteArray &password = QByteArray(4, '\0'),
                                      int firstBlock = 0);
// Same tag as checked: select and every wupa
QList<CommandSequence::Step> boundTo(const QString &uid, QList<CommandSequence::Step> steps,
                                     const QString &newUid = {});

} // namespace magicclone

#endif // MAGICCLONE_H

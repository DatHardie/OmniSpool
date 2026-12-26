#ifndef TAGCLONE_H
#define TAGCLONE_H

#include "taganalysis.h"

#include <OscTagClone.h>

#include <QByteArray>
#include <QStringList>

// Qt types for osc::tagclone
namespace tagclone {

// A tag as read, ready to write
struct Source
{
    tagid::Identity identity;
    taganalysis::Family family = taganalysis::Family::None;
    QByteArray image;     // MIFARE Classic: all blocks with keys
    tagkeys::Keys keys;   // MIFARE Classic: keys of the image
    QByteArray cc;        // NTAG: capability container
    QByteArray data;      // NTAG: user memory
    type5::Memory memory; // NFC-V
    bool bambu = false;
    QStringList notes;    // what a clone will not have
    QStringList blockers; // why it cannot be cloned

    bool isValid() const { return identity.isValid() && blockers.isEmpty(); }
};

using Method = osc::tagclone::Method;

Source fromCore(const osc::tagclone::Source &source);

} // namespace tagclone

#endif // TAGCLONE_H

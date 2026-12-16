#ifndef TAGCLONE_H
#define TAGCLONE_H

#include "commandsequence.h"
#include "taganalysis.h"

#include <QByteArray>
#include <QList>
#include <QStringList>

// Clones one tag onto another, content not interpreted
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
Source source(const taganalysis::Report &report);

enum class Method {
    Memory,  // UID stays
    Cuid,    // Gen 2: block 0 like any block
    Fuid,    // the same, UID only once
    Gen1,    // backdoor 40/43, UFUID not sealed
    Gen4Gtu, // CF commands
};

// Only what the target lacks
struct Plan
{
    Method method = Method::Memory;
    QList<CommandSequence::Step> steps;
    QStringList blockers;

    bool writesUid() const { return method != Method::Memory; }
    // The tag holds the clone already
    bool isDone() const { return blockers.isEmpty() && steps.isEmpty(); }
};
// withUid false: the UID may differ
Plan plan(const Source &source, const taganalysis::Report &target, bool withUid = true);

} // namespace tagclone

#endif // TAGCLONE_H

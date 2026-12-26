#ifndef TAGCLONE_H
#define TAGCLONE_H

#include "commandsequence.h"
#include "taganalysis.h"

#include <OscTagClone.h>

#include <QByteArray>
#include <QList>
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
Source source(const taganalysis::Report &report);

using Method = osc::tagclone::Method;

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

osc::tagclone::Source toCore(const Source &source);
Source fromCore(const osc::tagclone::Source &source);
osc::tagclone::Plan toCore(const Plan &plan);
Plan fromCore(const osc::tagclone::Plan &plan);

} // namespace tagclone

#endif // TAGCLONE_H

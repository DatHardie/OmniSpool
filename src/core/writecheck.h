#ifndef WRITECHECK_H
#define WRITECHECK_H

#include "taganalysis.h"

#include <QByteArray>
#include <QStringList>

namespace tagclone {
struct Source;
}

// May a mode write the analysed tag?
// Each function returns the reasons against it; empty allows it.
// Modes only the PC has; others: OscWriteCheck.h
namespace writecheck {

// Writes the first block of each sector back
QStringList sectorScan(const taganalysis::Report &report);
// As osc::writecheck::type5Block, for writes that send no password
QStringList type5BlockOpen(const taganalysis::Report &report, int block, const QByteArray &data);
// The clone of another tag
QStringList tagClone(const taganalysis::Report &report, const tagclone::Source &source);

} // namespace writecheck

#endif // WRITECHECK_H

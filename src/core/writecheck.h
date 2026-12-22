#ifndef WRITECHECK_H
#define WRITECHECK_H

#include "taganalysis.h"
#include "tagprotection.h"

#include <QByteArray>
#include <QStringList>

namespace tagclone {
struct Source;
}
namespace opt {
struct Request;
}

// May a mode write the analysed tag?
// Each function returns the reasons against it; empty allows it.
// A new mode that writes tags adds its function here.
namespace writecheck {

QStringList openSpool(const taganalysis::Report &report, const QByteArray &ndefMessage,
                      TagProtection protection = TagProtection::Keep);
QStringList openSpoolUnprotect(const taganalysis::Report &report);
// The reason of openSpoolUnprotect for unprotected tags
QString noPassword();
QStringList bambuClone(const taganalysis::Report &report);
QStringList reset(const taganalysis::Report &report);
// Writes the first block of each sector back
QStringList sectorScan(const taganalysis::Report &report);
// One block of an NFC-V tag
QStringList type5Block(const taganalysis::Report &report, int block, const QByteArray &data);
// As type5Block, for writes that send no password
QStringList type5BlockOpen(const taganalysis::Report &report, int block, const QByteArray &data);
// OpenPrintTag data and protection
QStringList openPrintTag(const taganalysis::Report &report, const opt::Request &request);
QStringList openPrintTagUnprotect(const taganalysis::Report &report);
// The clone of another tag
QStringList tagClone(const taganalysis::Report &report, const tagclone::Source &source);

} // namespace writecheck

#endif // WRITECHECK_H

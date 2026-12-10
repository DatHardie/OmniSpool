#ifndef WRITECHECK_H
#define WRITECHECK_H

#include "taganalysis.h"

#include <QByteArray>
#include <QStringList>

// May a mode write the analysed tag?
// Each function returns the reasons against it; empty allows it.
// A new mode that writes tags adds its function here.
namespace writecheck {

QStringList openSpool(const taganalysis::Report &report, const QByteArray &ndefMessage);
QStringList openSpoolUnprotect(const taganalysis::Report &report);
QStringList bambuClone(const taganalysis::Report &report);

} // namespace writecheck

#endif // WRITECHECK_H

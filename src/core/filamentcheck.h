#ifndef FILAMENTCHECK_H
#define FILAMENTCHECK_H

#include "filamentdb.h"
#include "openspool.h"

#include <QStringList>

#include <optional>

// Consistency hints for written data, never refusals
namespace filamentcheck {

// SpoolmanDB first, then own colors
std::optional<ColorEntry> knownColor(const FilamentDb &db, const QString &brand, const QString &material,
                                     const QString &name);
// Text only, compares nothing
QString colorHint(const QString &hex, const QString &color, const QString &knownHex);
// Type vs. material, colour vs. colour code
QStringList warnings(const OpenSpoolData &data, const FilamentDb &db);

} // namespace filamentcheck

#endif // FILAMENTCHECK_H

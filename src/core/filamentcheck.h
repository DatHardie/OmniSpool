#ifndef FILAMENTCHECK_H
#define FILAMENTCHECK_H

#include "openspool.h"

#include <QStringList>

class FilamentDb;

// Consistency hints for written data, never refusals
namespace filamentcheck {

// Type vs. material, colour vs. colour code
QStringList warnings(const OpenSpoolData &data, const FilamentDb &db);

} // namespace filamentcheck

#endif // FILAMENTCHECK_H

#ifndef FILAMENTCOLORS_H
#define FILAMENTCOLORS_H

#include "filamentdb.h"

#include <QList>
#include <QString>

#include <optional>

// Own colors and color names, for every tag mode
namespace filamentcolors {

// Own colors of a brand and material (QSettings)
QList<ColorEntry> ownColors(const QString &brand, const QString &material);
std::optional<ColorEntry> ownColor(const QString &brand, const QString &material, const QString &name);
// Replaces an own color of the same name
void saveOwnColor(const QString &brand, const QString &material, const QString &name,
                  const QString &hex);
void removeOwnColor(const QString &brand, const QString &material, const QString &name);
// Nearest CSS color keyword; empty if hex invalid
QString nearestName(const QString &hex);

} // namespace filamentcolors

#endif // FILAMENTCOLORS_H

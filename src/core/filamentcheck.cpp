#include "filamentcheck.h"

#include "filamentcolors.h"

#include <QCoreApplication>

namespace filamentcheck {

namespace {

QString tr(const char *text)
{
    return QCoreApplication::translate("filamentcheck", text);
}

} // namespace

std::optional<ColorEntry> knownColor(const FilamentDb &db, const QString &brand, const QString &material,
                                     const QString &name)
{
    if (const ColorEntry *listed = db.find(brand, material, name))
        return *listed;
    return filamentcolors::ownColor(brand, material, name);
}

QStringList warnings(const OpenSpoolData &data, const FilamentDb &db)
{
    QStringList out;
    if (!data.material.isEmpty() && !openspool::typeFitsMaterial(data.type, data.material))
        out << tr("The filament type %1 does not fit the material %2.").arg(data.type, data.material);
    const std::optional<ColorEntry> known = knownColor(db, data.brand, data.material, data.colorName);
    const QString knownHex = known ? known->rgb() : QString();
    const QString hex = openspool::normalizeHex(data.colorHex);
    if (!knownHex.isEmpty() && !hex.isEmpty() && hex != knownHex)
        out << tr("The color code %1 does not fit the color %2 (%3).")
                   .arg(hex, data.colorName, knownHex);
    return out;
}

} // namespace filamentcheck

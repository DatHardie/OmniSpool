#include "filamentcheck.h"

#include "filamentcolors.h"

#include <QCoreApplication>

namespace filamentcheck {

std::optional<ColorEntry> knownColor(const FilamentDb &db, const QString &brand, const QString &material,
                                     const QString &name)
{
    if (const ColorEntry *listed = db.find(brand, material, name))
        return *listed;
    return filamentcolors::ownColor(brand, material, name);
}

QString colorHint(const QString &hex, const QString &color, const QString &knownHex)
{
    //: %1 = color code, %2 = color, %3 = its color code
    return QCoreApplication::translate("filamentcheck", "The color code %1 does not fit the color %2 (%3).")
        .arg(hex, color, knownHex);
}

QStringList warnings(const OpenSpoolData &data, const FilamentDb &db)
{
    QStringList out;
    if (const QString hint = openspool::typeHint(data.type, data.material); !hint.isEmpty())
        out << hint;
    const std::optional<ColorEntry> known = knownColor(db, data.brand, data.material, data.colorName);
    const QString knownHex = known ? known->rgb() : QString();
    const QString hex = openspool::normalizeHex(data.colorHex);
    if (!knownHex.isEmpty() && !hex.isEmpty() && hex != knownHex)
        out << colorHint(hex, data.colorName, knownHex);
    return out;
}

} // namespace filamentcheck

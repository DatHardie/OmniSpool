#include "filamentcheck.h"

#include "filamentcolors.h"
#include "filamentdb.h"

#include <QCoreApplication>

namespace filamentcheck {

namespace {

QString tr(const char *text)
{
    return QCoreApplication::translate("filamentcheck", text);
}

} // namespace

QStringList warnings(const OpenSpoolData &data, const FilamentDb &db)
{
    QStringList out;
    if (!data.material.isEmpty() && !openspool::typeFitsMaterial(data.type, data.material))
        out << tr("The filament type %1 does not fit the material %2.").arg(data.type, data.material);
    if (data.colorName.isEmpty())
        return out;
    // SpoolmanDB first, then own colours
    QString knownHex;
    for (const ColorEntry &c : db.colorsFor(data.brand, data.material)) {
        if (c.name == data.colorName) {
            knownHex = openspool::normalizeHex(c.hex);
            break;
        }
    }
    if (knownHex.isEmpty()) {
        for (const ColorEntry &c : filamentcolors::ownColors(data.brand, data.material)) {
            if (c.name == data.colorName) {
                knownHex = openspool::normalizeHex(c.hex);
                break;
            }
        }
    }
    const QString hex = openspool::normalizeHex(data.colorHex);
    if (!knownHex.isEmpty() && !hex.isEmpty() && hex != knownHex)
        out << tr("The color code %1 does not fit the color %2 (%3).")
                   .arg(hex, data.colorName, knownHex);
    return out;
}

} // namespace filamentcheck

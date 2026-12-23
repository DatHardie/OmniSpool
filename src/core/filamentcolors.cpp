#include "filamentcolors.h"

#include <QColor>
#include <QSettings>
#include <QVariantMap>

#include <limits>

using namespace Qt::StringLiterals;

namespace filamentcolors {

namespace {
constexpr auto SettingKey = "filament/ownColors"_L1;

bool sameSlot(const QVariantMap &m, const QString &brand, const QString &material)
{
    return m.value(u"brand"_s).toString() == brand
           && m.value(u"material"_s).toString().compare(material, Qt::CaseInsensitive) == 0;
}
} // namespace

QList<ColorEntry> ownColors(const QString &brand, const QString &material)
{
    QList<ColorEntry> out;
    for (const QVariant &v : QSettings().value(SettingKey).toList()) {
        const QVariantMap m = v.toMap();
        if (!sameSlot(m, brand, material))
            continue;
        ColorEntry c;
        c.name = m.value(u"name"_s).toString();
        c.material = m.value(u"material"_s).toString();
        c.hex = m.value(u"hex"_s).toString();
        out << c;
    }
    return out;
}

std::optional<ColorEntry> ownColor(const QString &brand, const QString &material, const QString &name)
{
    if (name.isEmpty())
        return std::nullopt;
    for (const ColorEntry &c : ownColors(brand, material)) {
        if (c.name == name)
            return c;
    }
    return std::nullopt;
}

void saveOwnColor(const QString &brand, const QString &material, const QString &name,
                  const QString &hex)
{
    removeOwnColor(brand, material, name);
    QSettings settings;
    QVariantList list = settings.value(SettingKey).toList();
    list << QVariantMap{{u"brand"_s, brand}, {u"material"_s, material}, {u"name"_s, name},
                        {u"hex"_s, hex}};
    settings.setValue(SettingKey, list);
}

void removeOwnColor(const QString &brand, const QString &material, const QString &name)
{
    QSettings settings;
    QVariantList list = settings.value(SettingKey).toList();
    list.removeIf([&](const QVariant &v) {
        const QVariantMap m = v.toMap();
        return sameSlot(m, brand, material) && m.value(u"name"_s).toString() == name;
    });
    settings.setValue(SettingKey, list);
}

QString nearestName(const QString &hex)
{
    const QColor target = QColor::fromString(u'#' + hex);
    if (hex.size() != 6 || !target.isValid())
        return {};
    QString best;
    int bestDistance = std::numeric_limits<int>::max();
    for (const QString &name : QColor::colorNames()) {
        const QColor c = QColor::fromString(name);
        if (c.alpha() < 255)
            continue; // "transparent"
        // Redmean distance, compuphase.com/cmetric.htm
        const int mean = (target.red() + c.red()) / 2;
        const int r = target.red() - c.red();
        const int g = target.green() - c.green();
        const int b = target.blue() - c.blue();
        const int distance = (((512 + mean) * r * r) >> 8) + 4 * g * g
                             + (((767 - mean) * b * b) >> 8);
        if (distance < bestDistance) {
            bestDistance = distance;
            best = name;
        }
    }
    return best;
}

} // namespace filamentcolors

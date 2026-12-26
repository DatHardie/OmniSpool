#include "devicefilaments.h"

#include "devicetexts.h"
#include "core/filamentdb.h"

#include <OsdFilaments.h>

#include <QHash>
#include <QLocale>

#include <algorithm>
#include <cmath>

using namespace Qt::StringLiterals;
using osd::filaments::Values;

namespace devicefilaments {

namespace {

constexpr qsizetype Max = 65535; // uint16_t

bool fits(int value, bool zero)
{
    return value >= (zero ? 0 : 1) && value <= Max;
}

// In units of 1/scale; -1: not exact
int scaled(double value, int scale)
{
    const double units = std::round(value * scale);
    return units >= 0 && units <= Max && std::abs(value * scale - units) < 1e-6 ? int(units) : -1;
}

QString exact(double value)
{
    return QString::number(value, 'g', QLocale::FloatingPointShortest);
}

// Row of the value table, or why not
QByteArray valueRow(const ColorEntry &c, QString *why)
{
    const auto refuse = [why](const QString &value) {
        *why = value;
        return QByteArray();
    };
    if (c.weights.size() > Values::MaxWeights)
        return refuse(u"%1 weights"_s.arg(c.weights.size()));
    if (c.diameters.size() > Values::MaxDiameters)
        return refuse(u"%1 diameters"_s.arg(c.diameters.size()));
    if (!fits(c.minTemp, true) || !fits(c.maxTemp, true))
        return refuse(u"temperature %1 to %2"_s.arg(c.minTemp).arg(c.maxTemp));
    if (!fits(c.minBed, true) || !fits(c.maxBed, true))
        return refuse(u"bed temperature %1 to %2"_s.arg(c.minBed).arg(c.maxBed));
    QByteArray weights, diameters, spools;
    qsizetype known = 0;
    for (const int w : c.weights) {
        const int spool = scaled(c.spoolWeights.value(w, 0), 10);
        if (!fits(w, false))
            return refuse(u"weight %1"_s.arg(w));
        if (spool < 0)
            return refuse(u"empty spool %1"_s.arg(exact(c.spoolWeights.value(w))));
        known += c.spoolWeights.contains(w);
        weights += (weights.isEmpty() ? "" : ", ") + QByteArray::number(w);
        spools += (spools.isEmpty() ? "" : ", ") + QByteArray::number(spool);
    }
    for (const double d : c.diameters) {
        const int hundredths = scaled(d, 100);
        if (hundredths < 1)
            return refuse(u"diameter %1"_s.arg(exact(d)));
        diameters += (diameters.isEmpty() ? "" : ", ") + QByteArray::number(hundredths);
    }
    const int density = scaled(c.density, 10000);
    if (density < 0)
        return refuse(u"density %1"_s.arg(exact(c.density)));
    if (known != c.spoolWeights.size())
        return refuse(u"empty spool of a weight not listed"_s);
    return QByteArray::number(c.minTemp) + ", " + QByteArray::number(c.maxTemp) + ", {" + weights
           + "}, {" + diameters + "}, " + QByteArray::number(c.minBed) + ", " + QByteArray::number(c.maxBed) + ", "
           + QByteArray::number(density) + ", {" + spools + '}';
}

QByteArray row(const QString &name, qsizetype first, qsizetype count)
{
    return "    {" + devicetexts::literal(name.toUtf8()) + ", " + QByteArray::number(first) + ", "
           + QByteArray::number(count) + "},\n";
}

} // namespace

QByteArray generate(const QList<Manufacturer> &makers, QString *error)
{
    error->clear();
    QByteArray makerRows, materialRows, colorRows, valueRows;
    QHash<QByteArray, qsizetype> values;
    qsizetype materialCount = 0, colorCount = 0;
    for (const Manufacturer &m : makers) {
        const qsizetype firstMaterial = materialCount;
        qsizetype listed = 0;
        for (const QString &material : m.materials) {
            const qsizetype firstColor = colorCount;
            for (const ColorEntry &c : m.colors) {
                if (c.material != material)
                    continue;
                bool ok = false;
                const uint code = c.hex.toUInt(&ok, 16);
                if (!c.hex.isEmpty() && (!ok || (c.hex.size() != 6 && c.hex.size() != 8))) {
                    *error = u"%1 %2: color code \"%3\""_s.arg(m.name, c.name, c.hex);
                    return {};
                }
                QString why;
                const QByteArray value = valueRow(c, &why);
                if (value.isEmpty()) {
                    *error = u"%1 %2 %3: %4 does not fit"_s.arg(m.name, c.material, c.name, why);
                    return {};
                }
                if (!values.contains(value)) {
                    values.insert(value, values.size());
                    valueRows += "    {" + value + "},\n";
                }
                colorRows += "    {" + devicetexts::literal(c.name.toUtf8()) + ", 0x"
                             + QByteArray::number(code, 16).toUpper() + ", "
                             + QByteArray::number(values.value(value)) + ", "
                             + QByteArray::number(c.hex.size()) + "},\n";
                ++colorCount;
            }
            materialRows += row(material, firstColor, colorCount - firstColor);
            ++materialCount;
            listed += colorCount - firstColor;
        }
        if (listed != m.colors.size()) {
            *error = u"%1: materials do not match the colors"_s.arg(m.name);
            return {};
        }
        makerRows += row(m.name, firstMaterial, materialCount - firstMaterial);
    }
    if (colorCount == 0 || std::max({makers.size(), materialCount, colorCount, values.size()}) > Max) {
        *error = u"%1 colors do not fit the table"_s.arg(colorCount);
        return {};
    }
    const auto count = [](qsizetype n) { return QByteArray::number(n); };
    return "// Generated from filament_db.json by update_device_filaments, do not edit\n"
           "// Data: SpoolmanDB, MIT License, Copyright (c) 2024 Donkie\n"
           "#include \"OsdFilaments.h\"\n\n"
           "namespace osd::filaments {\n\n"
           "namespace {\n\n"
           "const Maker Makers[] = {\n" + makerRows + "};\n\n"
           "const Material Materials[] = {\n" + materialRows + "};\n\n"
           "const Color Colors[] = {\n" + colorRows + "};\n\n"
           "const Values ValueSets[] = {\n" + valueRows + "};\n\n"
           "const Table Shipped = {\n    Makers, Materials, Colors, ValueSets,\n    "
           + count(makers.size()) + ", " + count(materialCount) + ", " + count(colorCount) + ", "
           + count(values.size()) + "};\n\n"
           "} // namespace\n\n"
           "const Table &shipped()\n{\n    return Shipped;\n}\n\n"
           "} // namespace osd::filaments\n";
}

} // namespace devicefilaments

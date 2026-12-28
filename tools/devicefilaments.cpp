#include "devicefilaments.h"

#include "core/corebridge.h"
#include "devicetexts.h"

#include <OscDatabase.h>
#include <OsdFilamentList.h>

#include <QJsonDocument>
#include <QJsonObject>

using namespace Qt::StringLiterals;
using namespace osd::filaments;

namespace devicefilaments {

namespace {

QByteArray row(const char *name, int first, int count)
{
    return "    {" + devicetexts::literal(name) + ", " + QByteArray::number(first) + ", " + QByteArray::number(count)
           + "},\n";
}

// The first ones, zeros behind them left out
template <size_t N>
QByteArray list(const uint16_t (&values)[N], const uint16_t (&counted)[N])
{
    QByteArray text = "{";
    for (size_t i = 0; i < N && counted[i] != 0; ++i)
        text += (i ? ", " : "") + QByteArray::number(values[i]);
    return text + '}';
}

QByteArray row(const Values &v)
{
    const auto n = [](int value) { return QByteArray::number(value) + ", "; };
    return "    {" + n(v.minTemp) + n(v.maxTemp) + list(v.weights, v.weights) + ", " + list(v.diameters, v.diameters)
           + ", " + n(v.minBed) + n(v.maxBed) + n(v.density) + list(v.spools, v.weights) + "},\n";
}

} // namespace

QByteArray generate(const QByteArray &json, QString *error)
{
    error->clear();
    const std::string date =
        osc::database::dateFrom(osc::database::Kind::OpenSpool, json.left(osc::database::HeadBytes).toStdString());
    Builder builder;
    std::string problem;
    const bool good =
        corebridge::Value(QJsonDocument::fromJson(json).object()).at("manufacturers").each([&](const corebridge::Value &v) {
            Brand brand;
            return readBrand(v, &brand) && builder.add(brand, &problem) && problem.empty();
        });
    const Table t = builder.table();
    if (!good || t.colorCount == 0 || date.empty()) {
        *error = !problem.empty() ? QString::fromStdString(problem)
                 : date.empty()   ? u"no date"_s
                                  : u"%1 colors do not fit the table"_s.arg(t.colorCount);
        return {};
    }
    QByteArray makers, materials, colors, values;
    for (int i = 0; i < t.makerCount; ++i)
        makers += row(t.makers[i].name, t.makers[i].first, t.makers[i].count);
    for (int i = 0; i < t.materialCount; ++i)
        materials += row(t.materials[i].name, t.materials[i].first, t.materials[i].count);
    for (int i = 0; i < t.colorCount; ++i) {
        const Color &c = t.colors[i];
        colors += "    {" + devicetexts::literal(c.name) + ", 0x" + QByteArray::number(c.code, 16).toUpper() + ", "
                  + QByteArray::number(c.values) + ", " + QByteArray::number(c.digits) + "},\n";
    }
    for (int i = 0; i < t.valueCount; ++i)
        values += row(t.values[i]);
    const auto count = [](int n) { return QByteArray::number(n); };
    return "// Generated from filament_db.json by update_device_filaments, do not edit\n"
           "// Data: SpoolmanDB, MIT License, Copyright (c) 2024 Donkie\n"
           "#include \"OsdFilaments.h\"\n\n"
           "namespace osd::filaments {\n\n"
           "namespace {\n\n"
           "const Maker Makers[] = {\n" + makers + "};\n\n"
           "const Material Materials[] = {\n" + materials + "};\n\n"
           "const Color Colors[] = {\n" + colors + "};\n\n"
           "const Values ValueSets[] = {\n" + values + "};\n\n"
           "const Table Shipped = {\n    Makers, Materials, Colors, ValueSets,\n    "
           + count(t.makerCount) + ", " + count(t.materialCount) + ", " + count(t.colorCount) + ", "
           + count(t.valueCount) + "};\n\n"
           "} // namespace\n\n"
           "const Table &shipped()\n{\n    return Shipped;\n}\n\n"
           "const char *shippedDate()\n{\n    return " + devicetexts::literal(QByteArray::fromStdString(date)) + ";\n}\n\n"
           "} // namespace osd::filaments\n";
}

} // namespace devicefilaments

#include "deviceopenprinttag.h"

#include "devicetexts.h"

#include <OsdOpenPrintTag.h>

using namespace Qt::StringLiterals;
using osd::openprinttag::ItemRow;

namespace deviceopenprinttag {

namespace {

const char *typeName(osc::opt::Type type)
{
    switch (type) {
    case osc::opt::Type::Int:
        return "Int";
    case osc::opt::Type::Number:
        return "Number";
    case osc::opt::Type::String:
        return "String";
    case osc::opt::Type::Enum:
        return "Enum";
    case osc::opt::Type::EnumArray:
        return "EnumArray";
    case osc::opt::Type::Timestamp:
        return "Timestamp";
    case osc::opt::Type::ColorRgba:
        return "ColorRgba";
    case osc::opt::Type::ColorLab:
        return "ColorLab";
    case osc::opt::Type::Uuid:
        return "Uuid";
    case osc::opt::Type::Bool:
        return "Bool";
    }
    return "";
}

QByteArray limit(const std::optional<double> &value)
{
    return value ? QByteArray::number(*value, 'g', 17) : QByteArray("None");
}

} // namespace

QByteArray generate(const osc::opt::Spec &spec, const QString &source, QString *error)
{
    error->clear();
    QByteArray fields, items;
    qsizetype fieldCount = 0, itemCount = 0;
    static constexpr const char *Regions[] = {"Meta", "Main", "Aux"};
    for (int region = 0; region < 3; ++region) {
        for (const osc::opt::Field &f : spec.fields[region]) {
            if (f.key < 0 || f.name.empty()) {
                *error = u"%1: field without key or name"_s.arg(QString::fromLatin1(Regions[region]));
                return {};
            }
            fields += QByteArray("    {Region::") + Regions[region] + ", " + QByteArray::number(f.key) + ", "
                      + devicetexts::literal(QByteArray::fromStdString(f.name)) + ", Type::" + typeName(f.type)
                      + (f.recommended ? ", true, " : ", false, ") + QByteArray::number(f.maxLength) + ", "
                      + limit(f.min) + ", " + limit(f.max) + ", "
                      + devicetexts::literal(QByteArray::fromStdString(f.enumName)) + "},\n";
            ++fieldCount;
        }
    }
    for (const auto &[list, entries] : spec.enums) {
        for (const osc::opt::Item &item : entries) {
            if (item.implies.size() > size_t(ItemRow::MaxImplies)) {
                *error = u"%1: too many implied entries"_s.arg(QString::fromStdString(item.name));
                return {};
            }
            QByteArray implies;
            for (const std::string &name : item.implies)
                implies += (implies.isEmpty() ? "" : ", ") + devicetexts::literal(QByteArray::fromStdString(name));
            items += "    {" + devicetexts::literal(QByteArray::fromStdString(list)) + ", "
                     + QByteArray::number(item.key) + ", " + devicetexts::literal(QByteArray::fromStdString(item.name))
                     + ", {" + implies + "}},\n";
            ++itemCount;
        }
    }
    if (fieldCount == 0 || itemCount == 0) {
        *error = u"empty tables"_s;
        return {};
    }
    return "// Generated from openprinttag.json by update_device_openprinttag, do not edit\n"
           "// Data: " + source.toUtf8() + "\n"
           "// MIT License, Copyright 2025 PRUSA RESEARCH A.S.\n"
           "#include \"OsdOpenPrintTag.h\"\n\n"
           "#include <limits>\n\n"
           "namespace osd::openprinttag {\n\n"
           "namespace {\n\n"
           "using osc::opt::Region;\n"
           "using osc::opt::Type;\n\n"
           "constexpr double None = std::numeric_limits<double>::quiet_NaN();\n\n"
           "const FieldRow Fields[] = {\n" + fields + "};\n\n"
           "const ItemRow Items[] = {\n" + items + "};\n\n"
           "const Rows Shipped = {Fields, " + QByteArray::number(fieldCount) + ", Items, "
           + QByteArray::number(itemCount) + "};\n\n"
           "} // namespace\n\n"
           "const Rows &shippedRows()\n{\n    return Shipped;\n}\n\n"
           "} // namespace osd::openprinttag\n";
}

} // namespace deviceopenprinttag

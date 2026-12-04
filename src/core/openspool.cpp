#include "openspool.h"

#include "ndef.h"

#include <QCoreApplication>
#include <QHash>
#include <QJsonDocument>
#include <QRegularExpression>

using namespace Qt::StringLiterals;

namespace openspool {

namespace {

const auto MimeJson = "application/json"_ba;

// Bambu Studio, PrintConfig.cpp "filament_type" (master, 2026-12-03)
const QStringList &bambuTypes()
{
    static const QStringList types{
        u"PLA"_s,    u"ABS"_s,    u"ASA"_s,      u"ASA-CF"_s, u"PETG"_s,     u"PCTG"_s,
        u"TPU"_s,    u"TPU-AMS"_s, u"PC"_s,      u"PA"_s,     u"PA-CF"_s,    u"PA-GF"_s,
        u"PA6-CF"_s, u"PLA-CF"_s, u"PET-CF"_s,   u"PETG-CF"_s, u"PVA"_s,     u"HIPS"_s,
        u"PLA-AERO"_s, u"PPS"_s,  u"PPS-CF"_s,   u"PPA-CF"_s, u"PPA-GF"_s,   u"ABS-GF"_s,
        u"ASA-AERO"_s, u"PE"_s,   u"PP"_s,       u"EVA"_s,    u"PHA"_s,      u"BVOH"_s,
        u"PE-CF"_s,  u"PP-CF"_s,  u"PP-GF"_s};
    return types;
}

// Duesenbereich der Bambu-Grundprofile (resources/profiles/BBL/filament)
const QHash<QString, std::pair<int, int>> &bambuTemperatures()
{
    static const QHash<QString, std::pair<int, int>> temps{
        {u"PLA"_s, {190, 240}},  {u"ABS"_s, {240, 280}}, {u"ASA"_s, {240, 280}},
        {u"TPU"_s, {200, 250}},  {u"PA"_s, {260, 300}},  {u"PC"_s, {260, 290}},
        {u"PETG"_s, {220, 260}}, {u"PVA"_s, {190, 240}}, {u"HIPS"_s, {220, 270}},
        {u"PP"_s, {220, 250}},   {u"PPS"_s, {300, 340}}, {u"PCTG"_s, {220, 260}}};
    return temps;
}

QString stripDigits(QString s)
{
    while (!s.isEmpty() && s.back().isDigit())
        s.chop(1);
    return s;
}

QString jsonText(const QJsonValue &v)
{
    if (v.isString())
        return v.toString().trimmed();
    if (v.isDouble())
        return v.toVariant().toString();
    return {};
}

bool positiveNumber(const QString &text)
{
    bool ok = false;
    const double value = text.toDouble(&ok);
    return ok && value > 0;
}

// Readers parse weight as integer (Snapmaker U1)
bool positiveWholeNumber(const QString &text)
{
    bool ok = false;
    const int value = text.trimmed().toInt(&ok);
    return ok && value > 0;
}

} // namespace

QStringList filamentTypes()
{
    return bambuTypes();
}

QString typeForMaterial(const QString &material)
{
    const QString name = material.trimmed().toUpper();
    if (bambuTypes().contains(name))
        return name;
    // z. B. PLA+ -> PLA, PA12-CF15 -> PA-CF, TPU-95A -> TPU
    static const QRegularExpression split(u"^([A-Z0-9]+)[+-]?(.*)$"_s);
    const QRegularExpressionMatch m = split.match(name);
    if (!m.hasMatch())
        return {};
    const QString base = m.captured(1);
    const QString rest = m.captured(2);
    QString fiber;
    if (rest.startsWith("CF"_L1))
        fiber = u"-CF"_s;
    else if (rest.startsWith("GF"_L1))
        fiber = u"-GF"_s;
    const QStringList candidates{base + fiber, stripDigits(base) + fiber, base, stripDigits(base)};
    for (const QString &c : candidates) {
        if (!c.isEmpty() && bambuTypes().contains(c))
            return c;
    }
    return {};
}

bool defaultTemperatures(const QString &type, int *minTemp, int *maxTemp)
{
    // Varianten (-CF, -GF, -AERO, -AMS) nutzen den Grundtyp
    const QString upper = type.trimmed().toUpper();
    for (const QString &key : {upper, stripDigits(upper.section(u'-', 0, 0))}) {
        const auto it = bambuTemperatures().constFind(key);
        if (it != bambuTemperatures().cend()) {
            *minTemp = it->first;
            *maxTemp = it->second;
            return true;
        }
    }
    return false;
}

QString normalizeHex(const QString &text)
{
    QString hex = text.trimmed().toUpper();
    if (hex.startsWith(u'#'))
        hex.remove(0, 1);
    static const QRegularExpression valid(u"^([0-9A-F]{6}|[0-9A-F]{8})$"_s);
    return valid.match(hex).hasMatch() ? hex : QString();
}

QStringList validate(const OpenSpoolData &d)
{
    QStringList errors;
    if (d.brand.trimmed().isEmpty())
        errors << QCoreApplication::translate("openspool", "Brand is missing.");
    if (d.type.trimmed().isEmpty())
        errors << QCoreApplication::translate("openspool", "Filament type is missing.");
    // Spec: 6 digits; U1 misreads 8
    if (normalizeHex(d.colorHex).size() != 6)
        errors << QCoreApplication::translate("openspool", "Color code must have 6 hex digits (RRGGBB, e.g. FF8800).");
    if (d.minTemp <= 0 || d.maxTemp <= 0 || d.minTemp > d.maxTemp || d.maxTemp > MaxTemp)
        errors << QCoreApplication::translate("openspool", "Nozzle temperatures must satisfy 0 < min <= max <= %1 °C.").arg(MaxTemp);
    if (!d.weight.trimmed().isEmpty() && !positiveWholeNumber(d.weight))
        errors << QCoreApplication::translate("openspool", "Weight must be a positive whole number (grams).");
    if (!d.diameter.trimmed().isEmpty() && !positiveNumber(d.diameter))
        errors << QCoreApplication::translate("openspool", "Diameter must be a positive number (mm).");
    return errors;
}

QJsonObject toJson(const OpenSpoolData &d)
{
    // Werte als Zeichenketten wie im Beispiel der Spezifikation
    QJsonObject o{{u"protocol"_s, u"openspool"_s},
                  {u"version"_s, u"1.0"_s},
                  {u"type"_s, d.type.trimmed()},
                  {u"color_hex"_s, normalizeHex(d.colorHex)},
                  {u"brand"_s, d.brand.trimmed()},
                  {u"min_temp"_s, QString::number(d.minTemp)},
                  {u"max_temp"_s, QString::number(d.maxTemp)}};
    const auto put = [&o](const QString &key, const QString &value) {
        if (!value.trimmed().isEmpty())
            o.insert(key, value.trimmed());
    };
    put(u"color_name"_s, d.colorName);
    put(u"weight"_s, d.weight);
    put(u"diameter"_s, d.diameter);
    put(u"note"_s, d.note);
    return o;
}

QByteArray toNdefMessage(const OpenSpoolData &d)
{
    const QByteArray json = QJsonDocument(toJson(d)).toJson(QJsonDocument::Compact);
    return ndef::encodeMessage({{ndef::TnfMimeMedia, MimeJson, json}});
}

bool fromJson(const QJsonObject &json, OpenSpoolData *d, QString *error)
{
    if (json.value(u"protocol").toString() != "openspool"_L1) {
        *error = QCoreApplication::translate("openspool", "No OpenSpool data (protocol field missing).");
        return false;
    }
    OpenSpoolData out;
    out.type = jsonText(json.value(u"type"));
    out.brand = jsonText(json.value(u"brand"));
    out.colorHex = normalizeHex(jsonText(json.value(u"color_hex")));
    out.minTemp = jsonText(json.value(u"min_temp")).toInt();
    out.maxTemp = jsonText(json.value(u"max_temp")).toInt();
    out.colorName = jsonText(json.value(u"color_name"));
    out.weight = jsonText(json.value(u"weight"));
    out.diameter = jsonText(json.value(u"diameter"));
    out.note = jsonText(json.value(u"note"));
    *d = out;
    return true;
}

bool fromNdefMessage(const QByteArray &message, OpenSpoolData *d, QString *error)
{
    bool ok = false;
    const QList<ndef::Record> records = ndef::decodeMessage(message, &ok);
    if (!ok) {
        *error = QCoreApplication::translate("openspool", "The NDEF message on the tag is damaged.");
        return false;
    }
    for (const ndef::Record &r : records) {
        if (r.tnf != ndef::TnfMimeMedia || r.type != MimeJson)
            continue;
        const QJsonDocument doc = QJsonDocument::fromJson(r.payload);
        if (!doc.isObject()) {
            *error = QCoreApplication::translate("openspool", "The JSON record on the tag is invalid.");
            return false;
        }
        return fromJson(doc.object(), d, error);
    }
    *error = QCoreApplication::translate("openspool", "The tag has no application/json record (not an OpenSpool tag).");
    return false;
}

} // namespace openspool

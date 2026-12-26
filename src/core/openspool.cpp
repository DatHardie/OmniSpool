#include "openspool.h"

#include "corebridge.h"

#include <QJsonDocument>

// Qt types around osc::openspool
namespace openspool {

namespace {

using corebridge::fromStd;
using corebridge::toStd;

} // namespace

OpenSpoolData fromCore(const osc::openspool::Data &c)
{
    OpenSpoolData d;
    d.type = fromStd(c.type);
    d.brand = fromStd(c.brand);
    d.colorHex = fromStd(c.colorHex);
    d.minTemp = c.minTemp;
    d.maxTemp = c.maxTemp;
    d.colorName = fromStd(c.colorName);
    d.material = fromStd(c.material);
    d.weight = fromStd(c.weight);
    d.diameter = fromStd(c.diameter);
    d.note = fromStd(c.note);
    return d;
}

osc::openspool::Data toCore(const OpenSpoolData &d)
{
    osc::openspool::Data c;
    c.type = toStd(d.type);
    c.brand = toStd(d.brand);
    c.colorHex = toStd(d.colorHex);
    c.minTemp = d.minTemp;
    c.maxTemp = d.maxTemp;
    c.colorName = toStd(d.colorName);
    c.material = toStd(d.material);
    c.weight = toStd(d.weight);
    c.diameter = toStd(d.diameter);
    c.note = toStd(d.note);
    return c;
}

QStringList filamentTypes()
{
    return corebridge::toQStringList(osc::openspool::filamentTypes());
}

QString typeForMaterial(const QString &material)
{
    return corebridge::orNull(osc::openspool::typeForMaterial(toStd(material)));
}

bool typeFitsMaterial(const QString &type, const QString &material)
{
    return osc::openspool::typeFitsMaterial(toStd(type), toStd(material));
}

QString typeHint(const QString &type, const QString &material)
{
    return corebridge::toQString(osc::openspool::typeHint(toStd(type), toStd(material)));
}

QString materialForType(const QString &type, const QStringList &materials)
{
    // The list entry itself, as before
    const std::vector<std::string> list = corebridge::toStrings(materials);
    const std::string found = osc::openspool::materialForType(toStd(type), list);
    for (size_t i = 0; i < list.size(); ++i) {
        if (!found.empty() && list[i] == found)
            return materials.at(qsizetype(i));
    }
    return {};
}

bool fillTemperatures(const QString &type, int *minTemp, int *maxTemp)
{
    return osc::openspool::fillTemperatures(toStd(type), minTemp, maxTemp);
}

QString normalizeHex(const QString &text)
{
    return corebridge::orNull(osc::openspool::normalizeHex(toStd(text)));
}

QStringList validate(const OpenSpoolData &d)
{
    return corebridge::toQStringList(osc::openspool::validate(toCore(d)));
}

QJsonObject toJson(const OpenSpoolData &d)
{
    QJsonObject o;
    for (const auto &[key, value] : osc::openspool::jsonMembers(toCore(d)))
        o.insert(fromStd(key), fromStd(value));
    return o;
}

QByteArray toNdefMessage(const OpenSpoolData &d)
{
    return corebridge::toQByteArray(osc::openspool::toNdefMessage(toCore(d)));
}

QString sizeText(const OpenSpoolData &d)
{
    return corebridge::toQString(osc::openspool::sizeText(osc::openspool::toNdefMessage(toCore(d))));
}

bool fromJson(const QJsonObject &json, OpenSpoolData *d, QString *error)
{
    osc::openspool::Data core;
    osc::Text text;
    if (!osc::openspool::fromJson(corebridge::toJsonObject(json), &core, &text)) {
        *error = corebridge::toQString(text);
        return false;
    }
    *d = fromCore(core);
    return true;
}

bool fromNdefMessage(const QByteArray &message, OpenSpoolData *d, QString *error)
{
    osc::openspool::Data core;
    osc::Text text;
    if (!osc::openspool::fromNdefMessage(corebridge::toBytes(message), corebridge::parseJsonObject, &core, &text)) {
        *error = corebridge::toQString(text);
        return false;
    }
    *d = fromCore(core);
    return true;
}

} // namespace openspool

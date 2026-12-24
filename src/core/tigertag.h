#ifndef TIGERTAG_H
#define TIGERTAG_H

#include <OscTigerDb.h>
#include <OscTigerTag.h>

#include <QDateTime>
#include <QJsonObject>
#include <QJsonValue>
#include <QString>
#include <QStringList>

class TigerTagDb;

// TigerTag data with the names of the database
namespace tigertag {

using Data = osc::tiger::Data;

// Same object as "tigertag read" and --data
QJsonObject json(const Data &data, const TigerTagDb &db);
// An entry of the database
QJsonObject json(const osc::tigerdb::Product &product, const TigerTagDb &db);
// Numbers of the source or names; unknown keys are errors
bool fromJson(const QJsonObject &object, const TigerTagDb &db, Data *data, QString *error);
// "valid", "none" or "invalid"
QString signatureName(osc::tiger::Signature signature);
// Empty if the number is unknown
QString materialName(const Data &data, const TigerTagDb &db);
QString brandName(const Data &data, const TigerTagDb &db);
QString aspectName(quint8 id, const TigerTagDb &db);
// As written: colours on the tag, #RRGGBB
QStringList colors(const Data &data, const TigerTagDb &db);
QDateTime date(const Data &data); // invalid if not given
quint32 timestamp(const QDateTime &time);
// "FF8800" or "#ff8800"
bool parseColor(const QString &text, osc::tiger::Rgb *color);
double diameter(const Data &data); // mm, 0: unknown

} // namespace tigertag

#endif // TIGERTAG_H

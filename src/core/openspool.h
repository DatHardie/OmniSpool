#ifndef OPENSPOOL_H
#define OPENSPOOL_H

#include <OscOpenSpool.h>

#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>

// OpenSpool data (github.com/spuder/OpenSpool, version 1.0)
struct OpenSpoolData
{
    // Required fields
    QString type; // Bambu Studio filament type
    QString brand;
    QString colorHex; // 6 or 8 hex digits, no '#'
    int minTemp = 0;
    int maxTemp = 0;
    // OmniSpool extras, written only when set
    QString colorName;
    QString material; // SpoolmanDB material, e.g. TPU-95A
    QString weight;   // grams
    QString diameter; // mm
    QString note;
};

namespace openspool {

inline constexpr int MaxTemp = osc::openspool::MaxTemp;

QStringList filamentTypes();
// Empty if unknown or ambiguous (blends)
QString typeForMaterial(const QString &material);
// Same base material, e.g. TPU-AMS for TPU-95A
bool typeFitsMaterial(const QString &type, const QString &material);
// Empty: fits, or nothing to compare
QString typeHint(const QString &type, const QString &material);
// Best of materials for type, empty if none fits
QString materialForType(const QString &type, const QStringList &materials);
// Without product values: of the type, else 0
bool fillTemperatures(const QString &type, int *minTemp, int *maxTemp);
QString normalizeHex(const QString &text);

osc::openspool::Data toCore(const OpenSpoolData &data);
OpenSpoolData fromCore(const osc::openspool::Data &data);
QStringList validate(const OpenSpoolData &data);
QJsonObject toJson(const OpenSpoolData &data);
QByteArray toNdefMessage(const OpenSpoolData &data);
// Bytes on the tag and the tags they fit
QString sizeText(const OpenSpoolData &data);
bool fromJson(const QJsonObject &json, OpenSpoolData *data, QString *error);
bool fromNdefMessage(const QByteArray &message, OpenSpoolData *data, QString *error);

} // namespace openspool

#endif // OPENSPOOL_H

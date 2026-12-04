#ifndef OPENSPOOL_H
#define OPENSPOOL_H

#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>

// OpenSpool-Daten (github.com/spuder/OpenSpool, Version 1.0)
struct OpenSpoolData
{
    // Pflichtfelder
    QString type; // Bambu-Studio-Materialtyp
    QString brand;
    QString colorHex; // 6 oder 8 Hex-Zeichen, ohne '#'
    int minTemp = 0;
    int maxTemp = 0;
    // OmniSpool-Zusatzfelder, nur wenn gesetzt
    QString colorName;
    QString weight;   // Gramm
    QString diameter; // mm
    QString note;
};

namespace openspool {

inline constexpr int MaxTemp = 500;

QStringList filamentTypes();
QString typeForMaterial(const QString &material);
bool defaultTemperatures(const QString &type, int *minTemp, int *maxTemp);
QString normalizeHex(const QString &text);

QStringList validate(const OpenSpoolData &data);
QJsonObject toJson(const OpenSpoolData &data);
QByteArray toNdefMessage(const OpenSpoolData &data);
bool fromJson(const QJsonObject &json, OpenSpoolData *data, QString *error);
bool fromNdefMessage(const QByteArray &message, OpenSpoolData *data, QString *error);

} // namespace openspool

#endif // OPENSPOOL_H

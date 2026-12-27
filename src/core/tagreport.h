#ifndef TAGREPORT_H
#define TAGREPORT_H

#include "bambudumpstore.h"
#include "ntag.h"
#include "openspool.h"
#include "readerinfo.h"
#include "taganalysis.h"
#include "tagidentity.h"

#include <QJsonObject>
#include <QStringList>

// Text and JSON output for GUI and CLI
namespace tagreport {

// Tag info: chip, magic features, modes
QStringList tagInfoLines(const tagid::Identity &identity);
// Entry for taganalysis::describe()
osc::tagreport::Field modesField(const tagid::Identity &identity);
// null: nothing there
QJsonValue textJson(const QString &text);
// The same object in every result
QJsonObject identityJson(const tagid::Identity &identity);
QJsonObject tagInfoJson(const tagid::Identity &identity);

// Sector scan reply of the firmware
QStringList scanLines(const QJsonObject &response);
int scanWritable(const QJsonObject &response);
QJsonObject scanJson(const tagid::Identity &identity, const QJsonObject &response);

// NTAG memory, configuration and NDEF records
QStringList ntagLines(const ntag::TagInfo &tag);
// Object "type2", without the identity
QJsonObject ntagJson(const ntag::TagInfo &tag);

// NFC-V memory and NDEF records
QStringList type5Lines(const taganalysis::Report &report);
// Object "type5", without the identity; null: not read
QJsonValue type5Json(const taganalysis::Report &report);

QJsonObject readerJson(const ReaderInfo &info);
// passwordSaved: as for tagreset::plan
QJsonObject analysisJson(const taganalysis::Report &report, bool passwordSaved = false);
QJsonObject openSpoolJson(const OpenSpoolData &data);
QJsonObject bambuJson(const BambuDump &dump);

// Keys A of a Bambu tag as hex
QStringList bambuKeys(const QString &uid);
// Bambu keys A of a UID, per sector
QStringList bambuKeyLines(const QString &uid, const QStringList &keys);

} // namespace tagreport

#endif // TAGREPORT_H

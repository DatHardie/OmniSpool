#ifndef USEDTAGS_H
#define USEDTAGS_H

#include <OscDatabase.h>

#include <QList>
#include <QString>

// Tag types in use; at first all
namespace usedtags {

using Kind = osc::database::Kind;

// Of a type without a database
inline constexpr QLatin1StringView Spoolman{"spoolman"};

QString id(Kind kind);
bool isUsed(const QString &id);
void setUsed(const QString &id, bool used);
QList<Kind> kinds(); // used ones with a database

} // namespace usedtags

#endif // USEDTAGS_H

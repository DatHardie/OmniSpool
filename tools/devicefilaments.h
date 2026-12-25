#ifndef DEVICEFILAMENTS_H
#define DEVICEFILAMENTS_H

#include <QByteArray>
#include <QList>
#include <QString>

struct Manufacturer;

// Filament table of the display boards from data/filament_db.json
namespace devicefilaments {

// C++ source of the table, empty on error
QByteArray generate(const QList<Manufacturer> &makers, QString *error);

} // namespace devicefilaments

#endif // DEVICEFILAMENTS_H

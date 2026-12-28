#ifndef DEVICEFILAMENTS_H
#define DEVICEFILAMENTS_H

#include <QByteArray>
#include <QString>

// Filament table of the display boards from data/filament_db.json
namespace devicefilaments {

// C++ source of the table, empty on error
QByteArray generate(const QByteArray &json, QString *error);

} // namespace devicefilaments

#endif // DEVICEFILAMENTS_H

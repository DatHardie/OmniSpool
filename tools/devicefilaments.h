#ifndef DEVICEFILAMENTS_H
#define DEVICEFILAMENTS_H

#include <OscMakers.h>

#include <QByteArray>
#include <QString>

#include <string>
#include <vector>

// Filament table of the display boards from SpoolmanDB
namespace devicefilaments {

// C++ source of the table, empty on error
QByteArray generate(const osc::Files &files, QString *error);
QByteArray generate(const std::vector<osc::makers::Maker> &makers, const std::string &date, QString *error);

} // namespace devicefilaments

#endif // DEVICEFILAMENTS_H

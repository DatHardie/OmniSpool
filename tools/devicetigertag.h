#ifndef DEVICETIGERTAG_H
#define DEVICETIGERTAG_H

#include <OscFiles.h>

#include <QByteArray>
#include <QString>

// TigerTag names of the display boards
namespace devicetigertag {

// C++ source of the lines, empty on error
QByteArray generate(const osc::Files &files, QString *error);

} // namespace devicetigertag

#endif // DEVICETIGERTAG_H

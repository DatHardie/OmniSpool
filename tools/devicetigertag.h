#ifndef DEVICETIGERTAG_H
#define DEVICETIGERTAG_H

#include <QByteArray>
#include <QString>

// TigerTag names of the display boards from data/tigertag/index.tsv
namespace devicetigertag {

// C++ source of the lines, empty on error
QByteArray generate(const QByteArray &index, QString *error);

} // namespace devicetigertag

#endif // DEVICETIGERTAG_H

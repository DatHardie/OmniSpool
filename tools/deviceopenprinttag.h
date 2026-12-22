#ifndef DEVICEOPENPRINTTAG_H
#define DEVICEOPENPRINTTAG_H

#include <OmniSpoolCore.h>

#include <QByteArray>
#include <QString>

// OpenPrintTag tables of the display boards from data/openprinttag.json
namespace deviceopenprinttag {

// C++ source of the rows, empty on error
QByteArray generate(const osc::opt::Spec &spec, const QString &source, QString *error);

} // namespace deviceopenprinttag

#endif // DEVICEOPENPRINTTAG_H

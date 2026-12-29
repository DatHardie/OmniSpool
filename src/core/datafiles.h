#ifndef DATAFILES_H
#define DATAFILES_H

#include <OscDatabase.h>

#include <QList>
#include <QString>

#include <string>

// Databases of the program and their updates
// TigerTag has a folder: TigerTagDb
namespace datafiles {

struct File
{
    QString path; // empty: not there
    QString date; // full, empty: none in the file
};

// Program and update, the newer one first
QList<File> files(osc::database::Kind kind);
// Where an update goes; empty: no user folder
QString updatePath(osc::database::Kind kind);
// Of the original projects, for displays
// name: osc::originals::dataName(), indexName()
QString originalPath(const std::string &name);

} // namespace datafiles

#endif // DATAFILES_H

#ifndef DATAFILES_H
#define DATAFILES_H

#include <OscDatabase.h>
#include <OscOriginals.h>

#include <QList>
#include <QString>

#include <cstddef>
#include <memory>
#include <string>

// Files of the original projects (OscOriginals.h)
// One set of the program, one user's
namespace datafiles {

using Kind = osc::database::Kind;

struct Set
{
    QString folder;
    QString date; // full, of the commit
};

// Path of what comes with the program
// Beside it or where packages keep it
// programFolder: for tests
QString shipped(const QString &name, const QString &programFolder = {});
// Usable ones, the newer one first
// As old: the user's, perhaps half an update
QList<Set> sets(Kind kind);
QString userFolder(); // empty: none
// name: osc::originals::dataName(), indexName()
QString path(const QString &folder, const std::string &name);
// Opens each time: others may replace it
bool readPart(const QString &folder, const std::string &name, std::size_t at, std::size_t size, osc::Bytes *out);
// Keeps its files open: only for one operation
// null: not usable
std::unique_ptr<osc::originals::Reader> open(Kind kind, const QString &folder);
// Program's is newer: the user's becomes a copy
// false: not saved
bool takeShipped(Kind kind);

} // namespace datafiles

#endif // DATAFILES_H

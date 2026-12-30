#ifndef SPOOLTAG_H
#define SPOOLTAG_H

#include "openspool.h"
#include "spoolmanclient.h"
#include "tigertag.h"

class FilamentDb;
class TigerTagDb;

// Spool of Spoolman as tag data
// Gaps come from the filament database
namespace spooltag {

OpenSpoolData openSpool(const SpoolmanSpool &spool, const FilamentDb &db);

struct OpenPrintTagFields
{
    QJsonObject main;
    QJsonObject aux; // used amount, if any is used
};
OpenPrintTagFields openPrintTag(const SpoolmanSpool &spool, const FilamentDb &db);

// diameter 0: a size TigerTag does not know
tigertag::Data tigerTag(const SpoolmanSpool &spool, const TigerTagDb &db);

} // namespace spooltag

#endif // SPOOLTAG_H

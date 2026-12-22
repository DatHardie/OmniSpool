#ifndef OSD_OPENPRINTTAG_H
#define OSD_OPENPRINTTAG_H

#include <OmniSpoolCore.h>

// Field tables of OpenPrintTag, plain data in flash
namespace osd::openprinttag {

struct FieldRow
{
    osc::opt::Region region;
    int key;
    const char *name;
    osc::opt::Type type;
    bool recommended;
    int maxLength;
    double min, max; // NaN: none
    const char *enumName;
};
struct ItemRow
{
    static constexpr int MaxImplies = 2;
    const char *list;
    int key;
    const char *name;
    const char *implies[MaxImplies]; // nullptr: none
};
struct Rows
{
    const FieldRow *fields;
    int fieldCount;
    const ItemRow *items;
    int itemCount;
};

// Generated from data/openprinttag.json
const Rows &shippedRows();
osc::opt::Spec toSpec(const Rows &rows);
// Built once, then kept
const osc::opt::Spec &shipped();

} // namespace osd::openprinttag

#endif // OSD_OPENPRINTTAG_H

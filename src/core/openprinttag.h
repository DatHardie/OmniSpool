#ifndef OPENPRINTTAG_H
#define OPENPRINTTAG_H

#include "ndef.h"

#include <OscOpenPrintTag.h>

#include <QByteArray>
#include <QJsonObject>
#include <QList>
#include <QMap>
#include <QString>
#include <QStringList>

#include <optional>

// OpenPrintTag: CBOR sections in one NDEF record.
// prusa3d/OpenPrintTag @979482192cd3: docs_src/nfc_data_format.md,
// docs_src/nfc_technical_details.md, utils/*.py
namespace opt {

using osc::opt::MimeType;
using osc::opt::MaxRegion;
using osc::opt::MaxCapacity;
using osc::opt::AuxSize;
using osc::opt::MinAuxSize;

using osc::opt::Region;
QString regionName(Region region);

using osc::opt::Type;

struct Item
{
    int key = 0;
    QString name;
    QString display; // empty: as name
    QString category;
    QStringList implies;
};

struct Field
{
    int key = -1;
    QString name;
    Type type = Type::Int;
    bool required = false;
    bool recommended = false;
    int maxLength = 0; // bytes or items, 0: none
    std::optional<double> min;
    std::optional<double> max;
    QString unit;
    QString category; // fff, sla, user_data or empty
    QString enumName; // list of an enum field
};

// Field tables from data/openprinttag.json
class Spec
{
public:
    // Built into the program
    static const Spec &shipped();
    bool load(const QByteArray &json, QString *error);
    bool isValid() const { return !m_fields[1].isEmpty(); }
    const QList<Field> &fields(Region region) const { return m_fields[int(region)]; }
    const Field *field(Region region, int key) const;
    const Field *field(Region region, const QString &name) const;
    const QList<Item> &items(const QString &enumName) const;
    const Item *item(const QString &enumName, int key) const;
    QString source() const { return m_source; }
    QString updated() const { return m_updated; }
    const osc::opt::Spec &core() const { return m_core; }

private:
    QList<Field> m_fields[3];
    QMap<QString, QList<Item>> m_items;
    QString m_source;
    QString m_updated;
    osc::opt::Spec m_core; // the same tables
};

// JSON values to OmniSpoolCore and back
osc::opt::Fields toCore(const QJsonObject &fields);
QJsonObject fromCore(const osc::opt::Fields &fields);

// One map entry as raw CBOR
struct Entry
{
    QByteArray key;
    QByteArray value;
};
// Unsigned integer key, -1 otherwise
int intKey(const QByteArray &rawKey);

// A CBOR map at a region's start
struct Section
{
    QList<Entry> entries; // in tag order
    int used = 0;         // bytes of the map
    bool corrupt = false;

    const Entry *find(int key) const;
};
osc::opt::Section toCore(const Section &section);
Section decodeSection(const QByteArray &region);
// Canonical order (RFC 7049 3.9), like the reference
QByteArray encodeSection(const QList<Entry> &entries, bool indefinite);

// Known fields as JSON, others hex in unknown
QJsonObject toJson(const Spec &spec, Region region, const Section &section, QJsonObject *unknown);
// Changes by field name, null removes; false: errors
bool apply(const Spec &spec, Region region, const QJsonObject &fields, const QJsonObject &unknown,
           QList<Entry> *entries, QStringList *errors);
// Values against each other, like utils/opt_check.py
QStringList relationErrors(const QJsonObject &main);
QStringList missingRecommended(const Spec &spec, const QJsonObject &main);
QStringList impliedTagWarnings(const Spec &spec, const QJsonObject &main);

// The record on a tag
struct Area
{
    bool present = false;
    int offset = 0; // from the payload start
    int size = 0;
    Section section;
};

struct Record
{
    bool found = false;
    QString error;        // why not found or not usable
    int capacity = 0;     // from the capability container
    int payloadStart = 0; // from block 0
    int payloadSize = 0;
    QString uri;          // first URI record, if any
    Area meta;
    Area main;
    Area aux;

    const Area &area(Region region) const;
};
Record fromCore(const osc::opt::Record &record);
// data: the tag memory from block 0
Record parseTag(const QByteArray &data);

struct Layout
{
    int capacity = 0;  // bytes in the capability container
    int blockSize = 4;
    int auxSize = AuxSize; // 0: no aux region
    bool readMultiple = true;
    QList<ndef::Record> preceding; // records before ours
};
// Like utils/nfc_initialize.py; empty on error
QByteArray initialize(const Layout &layout, QString *error);
// Capacity for a tag; 0: too small
Layout layoutFor(int usableBytes, int blockSize, bool readMultiple);
// Writes a section into its region, zero padded
bool writeArea(QByteArray *data, const Record &record, Region region, const QByteArray &section,
               QString *error);

// Listed type of that name, else empty
QString materialTypeFor(const Spec &spec, const QString &material);
// Bytes of the main section, room on new tags
QString sizeText(const Spec &spec, const QJsonObject &main);

// UUIDs: nfc_data_format.md 3.2.1, empty if not derivable
QJsonObject uuids(const QJsonObject &main, const QString &uid);

} // namespace opt

#endif // OPENPRINTTAG_H

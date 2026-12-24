#ifndef OPENPRINTTAG_H
#define OPENPRINTTAG_H

#include <OscOpenPrintTag.h>

#include <QByteArray>
#include <QJsonObject>
#include <QList>
#include <QMap>
#include <QString>
#include <QStringList>

// OpenPrintTag: CBOR sections in one NDEF record.
// prusa3d/OpenPrintTag @979482192cd3: docs_src/nfc_data_format.md,
// docs_src/nfc_technical_details.md, utils/*.py
namespace opt {

using osc::opt::Region;
QString regionName(Region region);

using osc::opt::Type;

struct Item
{
    QString name;
    QString display; // empty: as name
};

// Limits and lists: Spec::core()
struct Field
{
    int key = -1;
    QString name;
    Type type = Type::Int;
    bool required = false;
    QString unit;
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
    const Field *field(Region region, const QString &name) const;
    const QList<Item> &items(const QString &enumName) const;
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

// A CBOR map at a region's start
struct Section
{
    QList<Entry> entries; // in tag order
    int used = 0;         // bytes of the map
    bool corrupt = false;
};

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

// Listed type of that name, else empty
QString materialTypeFor(const Spec &spec, const QString &material);
// Bytes of the main section, room on new tags
QString sizeText(const Spec &spec, const QJsonObject &main);
QString fieldLabel(const QString &field);

// UUIDs: nfc_data_format.md 3.2.1, empty if not derivable
QJsonObject uuids(const QJsonObject &main, const QString &uid);

} // namespace opt

#endif // OPENPRINTTAG_H

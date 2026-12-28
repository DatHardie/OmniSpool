#ifndef FILAMENTDB_H
#define FILAMENTDB_H

#include "datafiles.h"

#include <QList>
#include <QMap>
#include <QObject>
#include <QStringList>

struct ColorEntry
{
    QString name;     // color or product name of the maker
    QString material; // PLA, PETG, ...
    QString hex;      // e.g. "013220" (without '#')
    int minTemp = 0;  // nozzle temperature, 0 = unknown
    int maxTemp = 0;
    QList<int> weights;       // net weight in g
    QList<double> diameters;  // mm
    double density = 0;       // g/cm³, 0 = unknown
    int minBed = 0;           // bed temperature, 0 = unknown
    int maxBed = 0;
    QMap<int, double> spoolWeights; // net weight: empty spool, g

    // RRGGBB; empty for 8 digits: alpha place unknown
    QString rgb() const;
};

struct Manufacturer
{
    QString name;
    QStringList materials;
    QList<ColorEntry> colors;
};

// Filaments of OpenSpool or OpenPrintTag
// File of the program or a newer update
class FilamentDb : public QObject
{
    Q_OBJECT

public:
    explicit FilamentDb(osc::database::Kind kind = osc::database::Kind::OpenSpool, QObject *parent = nullptr);

    bool load();
    const datafiles::File &file() const { return m_file; } // the loaded one

    const QList<Manufacturer> &manufacturers() const { return m_manufacturers; }
    QString date() const { return m_file.date.left(10); } // yyyy-MM-dd
    int productCount() const;
    QList<ColorEntry> colorsFor(const QString &manufacturer, const QString &material) const;
    QStringList materialsOf(const QString &manufacturer) const;
    // As colorsFor(), exact name; nullptr: not listed
    const ColorEntry *find(const QString &manufacturer, const QString &material, const QString &name) const;

signals:
    void loaded();

private:
    const Manufacturer *maker(const QString &name) const; // ignores case
    static bool readFile(const QString &path, QList<Manufacturer> *out);

    osc::database::Kind m_kind;
    datafiles::File m_file;
    QList<Manufacturer> m_manufacturers;
};

#endif // FILAMENTDB_H

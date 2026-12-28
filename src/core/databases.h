#ifndef DATABASES_H
#define DATABASES_H

#include "datafiles.h"

#include <QObject>

class FilamentDb;
class TigerTagDb;

// The loaded database of every tag type
class Databases : public QObject
{
    Q_OBJECT

public:
    using Kind = osc::database::Kind;

    explicit Databases(QObject *parent = nullptr);

    void load();
    void load(Kind kind); // again, after an update
    FilamentDb *openSpool() const { return m_openSpool; }
    FilamentDb *openPrintTag() const { return m_openPrintTag; }
    TigerTagDb *tigerTag() const { return m_tigerTag; }
    // The one in use; no path: not there
    datafiles::File file(Kind kind) const;
    QString date(Kind kind) const { return file(kind).date.left(10); } // yyyy-MM-dd
    // Tag types, e.g. "OpenSpool, TigerTag"
    static QString titles(const QList<Kind> &kinds);

signals:
    void loaded(osc::database::Kind kind);

private:
    FilamentDb *m_openSpool;
    FilamentDb *m_openPrintTag;
    TigerTagDb *m_tigerTag;
    datafiles::File m_bambu; // BambuDumpStore reads it
};

#endif // DATABASES_H

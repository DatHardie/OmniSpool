#ifndef DATABASES_H
#define DATABASES_H

#include <OscDatabase.h>

#include <QMap>
#include <QObject>
#include <QString>

class FilamentDb;
class TigerTagDb;

// The loaded database of every tag type
class Databases : public QObject
{
    Q_OBJECT

public:
    using Kind = osc::database::Kind;

    explicit Databases(QObject *parent = nullptr);

    void load(); // all
    void load(const QList<Kind> &kinds);
    void load(Kind kind); // again, after an update
    bool isLoaded(Kind kind) const { return m_newest.contains(kind); } // read, perhaps not there
    void loadChanged(); // those another program replaced
    FilamentDb *openSpool() const { return m_openSpool; }
    FilamentDb *openPrintTag() const { return m_openPrintTag; }
    TigerTagDb *tigerTag() const { return m_tigerTag; }
    QString date(Kind kind) const; // yyyy-MM-dd, also unread; empty: not there
    // Tag types, e.g. "OpenSpool, TigerTag"
    static QString titles(const QList<Kind> &kinds);

signals:
    void loaded(osc::database::Kind kind);

private:
    FilamentDb *m_openSpool;
    FilamentDb *m_openPrintTag;
    TigerTagDb *m_tigerTag;
    QString m_bambuDate; // BambuDumpStore reads its files
    QMap<Kind, QString> m_newest; // full dates of the files
};

#endif // DATABASES_H

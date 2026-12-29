#ifndef TIGERTAGDB_H
#define TIGERTAGDB_H

#include <OscTigerDb.h>

#include <QList>
#include <QObject>
#include <QString>

#include <optional>

// TigerTag products: data/tigertag or the newer update
class TigerTagDb : public QObject
{
    Q_OBJECT

public:
    explicit TigerTagDb(QObject *parent = nullptr);

    bool load();
    const osc::tigerdb::Tables &tables() const { return m_tables; }
    QString date() const; // yyyy-MM-dd
    int productCount() const;
    // A file as the tables name it
    QString filePath(const QString &name) const;
    // In source order; empty if not there
    QList<osc::tigerdb::Product> products(quint16 brand) const;
    std::optional<osc::tigerdb::Product> product(quint16 brand, quint32 id) const;
    std::optional<osc::tigerdb::Product> product(quint32 id) const; // of any brand

    // For DatabaseUpdate; false: no folder to save in
    bool beginUpdate();
    static QString updatePath(const QString &name); // empty: no user folder
    QString updateMessage(bool changed) const;

signals:
    void loaded();

private:
    static QString shippedDir();
    static QString userDir();
    bool readTables(const QString &dir, osc::tigerdb::Tables *out) const;

    osc::tigerdb::Tables m_tables;
    bool m_own = false; // tables from the user folder
};

#endif // TIGERTAGDB_H

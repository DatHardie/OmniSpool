#ifndef TIGERTAGDB_H
#define TIGERTAGDB_H

#include <OscTigerSource.h>

#include <QList>
#include <QObject>
#include <QString>

#include <optional>

// TigerTag products from the newer set of datafiles
// Tables stay loaded, products come from the file
class TigerTagDb : public QObject
{
    Q_OBJECT

public:
    explicit TigerTagDb(QObject *parent = nullptr);

    bool load();
    const osc::tigerdb::Tables &tables() const { return m_tables; }
    QString date() const; // yyyy-MM-dd
    int productCount() const;
    // In source order; empty if not there
    QList<osc::tigerdb::Product> products(quint16 brand) const;
    std::optional<osc::tigerdb::Product> product(quint16 brand, quint32 id) const;
    std::optional<osc::tigerdb::Product> product(quint32 id) const; // of any brand

signals:
    void loaded();

private:
    void eachProduct(quint16 brand, const osc::tigerdb::ProductReader::Take &take) const;

    osc::tigerdb::Tables m_tables;
    QString m_folder; // of the tables
};

#endif // TIGERTAGDB_H

#ifndef FILAMENTDB_H
#define FILAMENTDB_H

#include <QList>
#include <QObject>
#include <QStringList>

class QNetworkAccessManager;

struct ColorEntry
{
    QString name;     // Farb-/Produktname des Herstellers
    QString material; // PLA, PETG, ...
    QString hex;      // z. B. "013220" (ohne '#')
    int minTemp = 0;  // Duesentemperatur, 0 = unbekannt
    int maxTemp = 0;
    QList<int> weights;       // Nettogewicht in g
    QList<double> diameters;  // mm
};

struct Manufacturer
{
    QString name;
    QStringList materials;
    QList<ColorEntry> colors;
};

/*
 * Filament-Datenbank: data/filament_db.json (aus tools/update_sources.py),
 * optional neu aus der SpoolmanDB im Netz zusammengestellt.
 */
class FilamentDb : public QObject
{
    Q_OBJECT

public:
    explicit FilamentDb(QObject *parent = nullptr);

    bool load();
    bool save();
    void refreshFromInternet(); // asynchron, Ergebnis per refreshed()
    // SpoolmanDB filaments.json; false: nothing usable, data kept
    bool compileAndApply(const QByteArray &rawSpoolmanJson);

    const QList<Manufacturer> &manufacturers() const { return m_manufacturers; }
    QString updated() const { return m_updated; }
    QString source() const { return m_source; }
    QList<ColorEntry> colorsFor(const QString &manufacturer, const QString &material) const;

signals:
    void refreshed(bool ok, const QString &message);

private:
    QString dbPath() const;

    QNetworkAccessManager *m_network = nullptr;
    QList<Manufacturer> m_manufacturers;
    QString m_updated;
    QString m_source;
};

#endif // FILAMENTDB_H

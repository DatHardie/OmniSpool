#ifndef FILAMENTDB_H
#define FILAMENTDB_H

#include "replylimit.h"

#include <QList>
#include <QMap>
#include <QObject>
#include <QStringList>
#include <QUrl>

class QNetworkAccessManager;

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

// Filament database: shipped file or SpoolmanDB
class FilamentDb : public QObject
{
    Q_OBJECT

public:
    explicit FilamentDb(QObject *parent = nullptr);

    bool load();
    bool save(QString *error = nullptr); // into the user data folder
    void refreshFromInternet(); // asynchronous, result by refreshed()
    void setDownload(const QUrl &url, int timeoutMs, qint64 maxBytes = MaxReplyBytes); // tests
    // SpoolmanDB filaments.json; false: nothing usable, data kept
    bool compileAndApply(const QByteArray &rawSpoolmanJson);

    const QList<Manufacturer> &manufacturers() const { return m_manufacturers; }
    QString updated() const { return m_updated; }
    QString source() const { return m_source; }
    QList<ColorEntry> colorsFor(const QString &manufacturer, const QString &material) const;
    QStringList materialsOf(const QString &manufacturer) const;
    // As colorsFor(), exact name; nullptr: not listed
    const ColorEntry *find(const QString &manufacturer, const QString &material, const QString &name) const;

signals:
    void refreshed(bool ok, const QString &message);

private:
    const Manufacturer *maker(const QString &name) const; // ignores case
    QString dbPath() const;
    QString userPath() const;
    bool readFile(const QString &path);

    QNetworkAccessManager *m_network = nullptr;
    QUrl m_url;
    int m_timeoutMs = 30000;
    qint64 m_maxBytes = MaxReplyBytes;
    QList<Manufacturer> m_manufacturers;
    QString m_updated;
    QString m_source;
};

#endif // FILAMENTDB_H

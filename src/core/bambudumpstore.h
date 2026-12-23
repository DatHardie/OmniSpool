#ifndef BAMBUDUMPSTORE_H
#define BAMBUDUMPSTORE_H

#include <OscBambu.h>

#include <QByteArray>
#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>

// Ein Bambu-Tag-Dump: 64 Bloecke zu 16 Bytes
struct BambuDump
{
    static constexpr int BlockCount = osc::bambu::Dump::BlockCount;
    static constexpr int BlockSize = osc::bambu::Dump::BlockSize;

    QString uid;
    QByteArray data;

    bool isValid() const;
    QString text(int block) const;
    QString material() const { return text(2); }
    QString filamentName() const { return text(4); }
    QString variantId() const; // block 1 bytes 0-7, RFID Tag Guide
    QString productionDate() const { return text(12); }
    QString colorRgba() const;
    QJsonArray toJsonBlocks() const;
    QString toHex() const;
    int addDerivedKeys();

    static BambuDump fromJsonBlocks(const QString &uid, const QJsonArray &blocks);
    static QList<QByteArray> deriveKeysA(const QByteArray &uid);
    static QList<QByteArray> deriveKeysB(const QByteArray &uid);
    // Trailers: compare access bits, keys read 00
    static bool sameClone(const BambuDump &a, const BambuDump &b);
};

// Dump-Ordner mit index.json (Format siehe tools/parsers/bambu.py)
// Eigene Scans: eigener Ordner, eigene index.json
class BambuDumpStore
{
public:
    explicit BambuDumpStore(const QString &dir = defaultDir(),
                            const QString &scanDir = defaultScanDir());

    static QString defaultDir();
    static QString defaultScanDir();
    QString dir() const;
    QString scanDir() const;
    bool load();

    QStringList materials() const;
    QStringList variants(const QString &material) const;
    QStringList uids(const QString &material, const QString &variant) const;
    int dumpCount(const QString &material, const QString &variant = QString()) const;
    int totalDumps() const;
    QString collectionDate() const;

    // Collection first, then own scans
    osc::bambu::Found find(const QString &uid, BambuDump *dump) const;
    BambuDump readDump(const QString &uid) const;
    // Random dump of a variant for a clone
    struct Pick
    {
        QString code;    // empty on success
        QString message; // for the log
        BambuDump dump;
    };
    // before: another one if possible
    Pick pickRandom(const QString &material, const QString &variant, const QString &before = {}) const;
    bool saveScan(const BambuDump &dump, QString *path = nullptr);

private:
    bool registerScan(const BambuDump &dump);
    void adoptOldScans();
    void addScans();
    void adoptLooseScans();
    // First dump of each variant
    struct First
    {
        QString uid;
        BambuDump dump;
        qsizetype count = 0; // dumps of the variant
    };
    QList<First> firstDumps() const;
    static QString matchingDump(const BambuDump &dump, const QList<First> &firsts);
    bool addScan(const BambuDump &dump, const QList<First> &firsts);
    bool writeScanIndex() const;

    QString m_dir;
    QString m_scanDir;
    QJsonObject m_index;     // collection and own scans
    QJsonObject m_scanIndex; // own scans only
};

#endif // BAMBUDUMPSTORE_H

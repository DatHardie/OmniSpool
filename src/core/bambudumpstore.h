#ifndef BAMBUDUMPSTORE_H
#define BAMBUDUMPSTORE_H

#include "datafiles.h"

#include <OscBambu.h>

#include <QByteArray>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QMap>
#include <QString>
#include <QStringList>

// Bambu tag dump: 64 blocks of 16 bytes
struct BambuDump
{
    static constexpr int BlockCount = osc::bambu::Dump::BlockCount;
    static constexpr int BlockSize = osc::bambu::Dump::BlockSize;

    QString uid;
    QByteArray data;

    bool isValid() const;
    QString material() const;
    QString filamentName() const;
    QString variantId() const; // block 1 bytes 0-7, RFID Tag Guide
    QString productionDate() const;
    QString colorRgba() const;
    osc::bambu::Values values() const;
    int addDerivedKeys();

    static BambuDump fromJsonBlocks(const QString &uid, const QJsonArray &blocks);
    static QList<QByteArray> deriveKeysA(const QByteArray &uid);
};

// Collection: a set of datafiles
// Own scans: a folder with index.json
class BambuDumpStore
{
public:
    // collection: its folder; empty: the usual ones
    explicit BambuDumpStore(const QString &collection = {}, const QString &scanDir = defaultScanDir());

    static QString defaultScanDir();
    QString scanDir() const;
    bool load();
    QString date() const { return m_collections.value(0).date.left(10); } // yyyy-MM-dd; empty: no collection

    QStringList materials() const;
    QStringList variants(const QString &material) const;
    QStringList uids(const QString &material, const QString &variant) const;
    int totalDumps() const;
    // Where its filament is listed; false: nowhere
    bool place(const BambuDump &dump, QString *material, QString *variant) const;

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
    // Place of a dump in the lists
    struct Entry
    {
        QString material;
        QString variant; // "name / color"
    };
    void addEntry(const QString &uid, const Entry &entry);
    bool addCollection(const QString &folder); // false: not readable
    osc::bambu::Found findInCollection(const QString &uid, BambuDump *dump) const;
    bool registerScan(const BambuDump &dump);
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

    // First one in use; load() drops unreadable ones
    QList<datafiles::Set> m_collections;
    QString m_scanDir;
    // Collection and own scans
    QMap<QString, QMap<QString, QStringList>> m_materials;
    QHash<QString, Entry> m_entries; // by UID
    QJsonObject m_scanIndex; // own scans only
};

#endif // BAMBUDUMPSTORE_H

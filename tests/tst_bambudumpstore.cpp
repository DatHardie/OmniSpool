#include "core/bambudumpstore.h"
#include "core/corebridge.h"
#include "fakeoriginals.h"
#include "realoriginals.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QScopeGuard>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

using osc::database::Kind;

namespace {

osc::bambu::Dump toCore(const BambuDump &d)
{
    return {corebridge::toStd(d.uid), corebridge::toBytes(d.data)};
}

QList<QByteArray> deriveKeysB(const QByteArray &uid)
{
    QList<QByteArray> keys;
    for (const osc::Bytes &k : osc::bambu::Dump::deriveKeysB(corebridge::toBytes(uid), corebridge::hmacSha256))
        keys.append(corebridge::toQByteArray(k));
    return keys;
}

// Its UID in block 0
osc::bambu::Dump dumpOf(const char *uid, QByteArray data)
{
    data.replace(0, 4, QByteArray::fromHex(uid));
    return {uid, corebridge::toBytes(data)};
}

// Own folder, data of another one
osc::bambu::Dump missing(const char *uid)
{
    return {uid, corebridge::toBytes(QByteArray::fromHex("0F0F0F0F").leftJustified(1024, '\0'))};
}

// Dumps of a material, or of one variant
int dumpCount(const BambuDumpStore &store, const QString &material, const QString &variant = {})
{
    int n = 0;
    for (const QString &v : store.variants(material)) {
        if (variant.isEmpty() || v == variant)
            n += int(store.uids(material, v).size());
    }
    return n;
}

} // namespace

class TestBambuDumpStore : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void listsMaterialsAndVariants();
    void countsDumps();
    void replacedCollection();
    void missingCollection();
    void readsValidDump();
    void unusableCollection();
    void dumpFieldsFromBlocks();
    void printValues();
    void placeOfDump();
    void savesScanUnderCollectionKey();
    void scanFallsBackToColorCode();
    void variantIdBeatsNameAndColor();
    void brokenCollectionEntriesIgnored();
    void doesNotRegisterTwice();
    void scanWithoutMaterialIsNotIndexed();
    void scanWithoutNameUsesPlaceholder();
    void rejectsInvalidScan();
    void derivesKeys();
    void shippedCollection();
    void addDerivedKeysFillsOnlyZeros();
    void addDerivedKeysRejectsInvalid();
    void readDumpAddsKeys();
    void scansStayOutOfCollection();
    void scansSurviveNewCollection();
    void loadingWritesNothing();
    void brokenScanIndexIgnored();
    void scanInCollectionListedOnce();
    void looseScansAdopted();
    void badLooseScansSkipped();
    void foundFiles();
    void pickRandom();
    void noScanFolderNoSave();
    void uidIsNoPath_data();
    void uidIsNoPath();
    void sameClone_data();
    void sameClone();

private:
    static QByteArray data(const char *material, const char *name, const char *rgba, const QByteArray &block1 = {});
    static QJsonArray blocks(const char *material, const char *name, const char *rgba,
                             const QByteArray &block1 = {});
    void writeJson(const QString &file, const QJsonObject &o);

    QByteArray fileBytes(const QString &file) const;
    // The collection, both files
    QByteArray saved() const { return FakeOriginals::saved(Kind::Bambu, m_folder); }
    void save(const FakeDumps &dumps) { saveDumps(m_folder, dumps); }

    QTemporaryDir m_tmp;
    QString m_folder;  // of the collection
    FakeDumps m_dumps;
    QString m_scanDir;
};

QByteArray TestBambuDumpStore::fileBytes(const QString &file) const
{
    QFile f(file);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

QByteArray TestBambuDumpStore::data(const char *material, const char *name, const char *rgba, const QByteArray &block1)
{
    QByteArray data(64 * 16, 0);
    data.replace(16, block1.size(), block1);
    data.replace(2 * 16, qstrlen(material), material);
    data.replace(4 * 16, qstrlen(name), name);
    const QByteArray color = QByteArray::fromHex(rgba);
    data.replace(5 * 16, color.size(), color);
    return data;
}

QJsonArray TestBambuDumpStore::blocks(const char *material, const char *name, const char *rgba,
                                      const QByteArray &block1)
{
    const QByteArray data = TestBambuDumpStore::data(material, name, rgba, block1);
    QJsonArray out;
    for (int i = 0; i < 64; ++i)
        out.append(QString::fromLatin1(data.mid(i * 16, 16).toHex().toUpper()));
    return out;
}

void TestBambuDumpStore::writeJson(const QString &file, const QJsonObject &o)
{
    QFile f(file);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(QJsonDocument(o).toJson());
}

void TestBambuDumpStore::init()
{
    QVERIFY(m_tmp.isValid());
    m_folder = m_tmp.filePath(u"originals"_s);
    m_scanDir = m_tmp.filePath(u"user/bambu_dumps"_s);
    QDir(m_scanDir).removeRecursively();
    const QByteArray basic = data("PLA", "PLA Basic", "000000FF");
    m_dumps = {{"PLA/PLA Basic/Black", {dumpOf("0A000001", basic), dumpOf("0A000002", basic)}},
               {"PLA/PLA-CF/Black", {dumpOf("0A000003", data("PLA", "PLA-CF", "000000FF"))}}};
    save(m_dumps);
}

void TestBambuDumpStore::listsMaterialsAndVariants()
{
    BambuDumpStore store(m_folder, m_scanDir);
    QVERIFY(store.load());
    QCOMPARE(store.materials(), QStringList{u"PLA"_s});
    QCOMPARE(store.variants(u"PLA"_s), (QStringList{u"PLA Basic / Black"_s, u"PLA-CF / Black"_s}));
    QCOMPARE(store.uids(u"PLA"_s, u"PLA Basic / Black"_s), (QStringList{u"0A000001"_s, u"0A000002"_s}));
    QVERIFY(store.variants(u"ABS"_s).isEmpty());
}

void TestBambuDumpStore::countsDumps()
{
    BambuDumpStore store(m_folder, m_scanDir);
    store.load();
    QCOMPARE(dumpCount(store, u"PLA"_s), 3);
    QCOMPARE(dumpCount(store, u"PLA"_s, u"PLA Basic / Black"_s), 2);
    QCOMPARE(dumpCount(store, u"PLA"_s, u"Nope"_s), 0);
    QCOMPARE(dumpCount(store, u"ABS"_s), 0);
    QCOMPARE(store.totalDumps(), 3);
}

// The command line loads while the app runs
void TestBambuDumpStore::replacedCollection()
{
    BambuDumpStore store(m_folder, m_scanDir);
    QVERIFY(store.load());
    FakeDumps more = m_dumps;
    more["PLA/PLA Basic/Cocoa Brown"] = {dumpOf("01000001", data("PLA", "PLA Basic", "000000FF"))};
    saveDumps(m_folder, more, u"2026-02-03T04:05:06Z"_s);
    for (const char *uid : {"0A000001", "0A000002", "0A000003"})
        QCOMPARE(store.readDump(QString::fromLatin1(uid)).uid, QString::fromLatin1(uid));
    QVERIFY(store.pickRandom(u"PLA"_s, u"PLA-CF / Black"_s).dump.isValid());
    // Cut off: none, and no wrong one
    FakeOriginals::damage(Kind::Bambu, m_folder, FakeOriginals::Damage::Data);
    BambuDump dump;
    QCOMPARE(store.find(u"0A000001"_s, &dump), osc::bambu::Found::Kept);
    QVERIFY(!dump.isValid() && !store.readDump(u"0A000001"_s).isValid());
}

void TestBambuDumpStore::missingCollection()
{
    BambuDumpStore none(m_tmp.filePath(u"nowhere"_s), m_scanDir);
    QVERIFY(!none.load());
    QVERIFY(none.date().isEmpty());
    // Own scans do without
    QVERIFY(none.saveScan(BambuDump::fromJsonBlocks(u"C0FFEE01"_s, blocks("PLA", "PLA Basic", "000000FF"))));
    BambuDump dump;
    QCOMPARE(none.find(u"C0FFEE01"_s, &dump), osc::bambu::Found::Dump);
    QCOMPARE(none.find(u"0A000001"_s, &dump), osc::bambu::Found::None);
}

void TestBambuDumpStore::readsValidDump()
{
    BambuDumpStore store(m_folder, m_scanDir);
    const BambuDump dump = store.readDump(u"0A000001"_s);
    QVERIFY(dump.isValid());
    QCOMPARE(dump.uid, u"0A000001"_s);
    QCOMPARE(toCore(dump).data.size(), size_t(1024));
}

// The next one is used
void TestBambuDumpStore::unusableCollection()
{
    const QByteArray before = qgetenv("OMNISPOOL_ORIGINALS_DIR");
    const auto back = qScopeGuard([&before] {
        qputenv("OMNISPOOL_ORIGINALS_DIR", before);
        qunsetenv("OMNISPOOL_SHIPPED_ORIGINALS_DIR");
    });
    const QString newer = m_tmp.filePath(u"newer"_s);
    qputenv("OMNISPOOL_ORIGINALS_DIR", newer.toUtf8());
    qputenv("OMNISPOOL_SHIPPED_ORIGINALS_DIR", m_folder.toUtf8());
    const auto saveNewer = [&newer] {
        saveDumps(newer, {{"ABS/ABS/Red", {dumpOf("0B000001", data("ABS", "ABS", "FF0000FF"))}}}, u"2026-02-03T04:05:06Z"_s);
    };
    saveNewer();
    BambuDumpStore store({}, m_scanDir);
    QVERIFY(store.load());
    QCOMPARE(store.date(), u"2026-02-03"_s);
    QCOMPARE(store.materials(), QStringList{u"ABS"_s});
    QVERIFY(!store.readDump(u"0A000001"_s).isValid());
    for (const auto damage : {FakeOriginals::Damage::Data, FakeOriginals::Damage::Index, FakeOriginals::Damage::Contents}) {
        saveNewer();
        FakeOriginals::damage(Kind::Bambu, newer, damage);
        BambuDumpStore next({}, m_scanDir);
        QVERIFY(next.load());
        QCOMPARE(next.date(), u"2026-01-02"_s);
        QCOMPARE(next.materials(), QStringList{u"PLA"_s});
        QVERIFY(next.readDump(u"0A000001"_s).isValid() && !next.readDump(u"0B000001"_s).isValid());
        // No other one
        BambuDumpStore only(newer, m_scanDir);
        QVERIFY(!only.load());
        QVERIFY(only.totalDumps() == 0 && only.date().isEmpty());
        BambuDump dump;
        QCOMPARE(only.find(u"0B000001"_s, &dump), osc::bambu::Found::None);
    }
}

void TestBambuDumpStore::dumpFieldsFromBlocks()
{
    const BambuDump dump = BambuDump::fromJsonBlocks(u"AB"_s,
                                                     blocks("PETG", "PETG HF", "11223344"));
    QCOMPARE(dump.material(), u"PETG"_s);
    QCOMPARE(dump.filamentName(), u"PETG HF"_s);
    QCOMPARE(dump.colorRgba(), u"#11223344"_s);
    QCOMPARE(QJsonDocument::fromJson(corebridge::toQByteArray(toCore(dump).toJson())).object().value(u"blocks"_s),
             QJsonValue(blocks("PETG", "PETG HF", "11223344")));
    QVERIFY(dump.variantId().isEmpty());
    // Variant ID: bytes 0-7, material ID: bytes 8-15
    QByteArray block1("G02-K0\0\0GFG02", 13);
    QCOMPARE(BambuDump::fromJsonBlocks(u"AB"_s, blocks("PETG", "PETG HF", "11223344", block1))
                 .variantId(),
             u"G02-K0"_s);
    block1 = "ABCDEFGHGFA00";
    QCOMPARE(BambuDump::fromJsonBlocks(u"AB"_s, blocks("PLA", "PLA Basic", "11223344", block1))
                 .variantId(),
             u"ABCDEFGH"_s);
}

// Blocks 5 and 6, RFID Tag Guide
void TestBambuDumpStore::printValues()
{
    const auto of = [](const char *block5, const char *block6) {
        QJsonArray data = blocks("PLA", "PLA Basic", "11223344");
        data[5] = QString::fromLatin1(block5);
        data[6] = QString::fromLatin1(block6);
        const BambuDump dump = BambuDump::fromJsonBlocks(u"AB"_s, data);
        QTest::qCompare(dump.isValid(), true, "valid", "true", __FILE__, __LINE__);
        return dump.values();
    };
    osc::bambu::Values v = of("11223344E80300000000E03F00000000", "3700080001002D00E600BE0000000000");
    QCOMPARE(v.weight, 1000);
    QCOMPARE(v.diameter, 1.75);
    QCOMPARE(v.dryTemp, 55);
    QCOMPARE(v.dryTime, 8);
    QCOMPARE(v.nozzleMin, 190);
    QCOMPARE(v.nozzleMax, 230);
    // Rounded; not a number, negative, huge: none
    v = of("11223344FA0000005AA3E03F00000000", "00000000000000000000000000000000");
    QCOMPARE(v.weight, 250);
    QCOMPARE(v.diameter, 1.75);
    QCOMPARE(v.nozzleMax, 0);
    for (const char *diameter : {"0000C07F", "0000E0BF", "00007A44", "00000000", "0000807F"})
        QCOMPARE(of((QByteArray("1122334400000000") + diameter + "00000000").constData(),
                    "00000000000000000000000000000000").diameter, 0.0);
    QCOMPARE(BambuDump().values().weight, 0);
}

// Where the lists have a scanned filament
void TestBambuDumpStore::placeOfDump()
{
    BambuDumpStore store(m_folder, m_scanDir);
    store.load();
    QString material = u"old"_s, variant = u"old"_s;
    BambuDump known;
    known.uid = u"0A000001"_s;
    QVERIFY(store.place(known, &material, &variant));
    QCOMPARE(material, u"PLA"_s);
    QCOMPARE(variant, u"PLA Basic / Black"_s);
    // Another spool of the same filament
    material.clear();
    variant.clear();
    QVERIFY(store.place(BambuDump::fromJsonBlocks(u"C0FFEE01"_s, blocks("PLA", "PLA Basic", "000000FF")), &material, &variant));
    QCOMPARE(material, u"PLA"_s);
    QCOMPARE(variant, u"PLA Basic / Black"_s);
    // Not in the lists: nothing is changed
    for (const BambuDump &other : {BambuDump::fromJsonBlocks(u"C0FFEE02"_s, blocks("ABS", "ABS", "12345678")), BambuDump()}) {
        QVERIFY(!store.place(other, &material, &variant));
        QCOMPARE(material, u"PLA"_s);
        QCOMPARE(variant, u"PLA Basic / Black"_s);
    }
}

void TestBambuDumpStore::savesScanUnderCollectionKey()
{
    BambuDumpStore store(m_folder, m_scanDir);
    store.load();
    const BambuDump scan = BambuDump::fromJsonBlocks(u"C0FFEE01"_s,
                                                     blocks("PLA", "PLA Basic", "000000FF"));
    QString path;
    QVERIFY(store.saveScan(scan, &path));
    QCOMPARE(path, QDir(m_scanDir).filePath(u"C0FFEE01.json"_s));
    QVERIFY(QFile::exists(path));
    QCOMPARE(store.uids(u"PLA"_s, u"PLA Basic / Black"_s),
             (QStringList{u"0A000001"_s, u"0A000002"_s, u"C0FFEE01"_s}));
    QCOMPARE(store.variants(u"PLA"_s), (QStringList{u"PLA Basic / Black"_s, u"PLA-CF / Black"_s}));

    BambuDumpStore reloaded(m_folder, m_scanDir);
    QVERIFY(reloaded.load());
    QCOMPARE(reloaded.totalDumps(), 4);
    QCOMPARE(dumpCount(reloaded, u"PLA"_s, u"PLA Basic / Black"_s), 3);
    // Loading adds the derived keys
    BambuDump expected = scan;
    QCOMPARE(expected.addDerivedKeys(), 16);
    QCOMPARE(reloaded.readDump(u"C0FFEE01"_s).data, expected.data);
}

void TestBambuDumpStore::scanFallsBackToColorCode()
{
    BambuDumpStore store(m_folder, m_scanDir);
    store.load();
    // Same name, other color: no entry
    QVERIFY(store.saveScan(BambuDump::fromJsonBlocks(u"C0FFEE05"_s,
                                                     blocks("PLA", "PLA Basic", "11223344"))));
    QCOMPARE(store.uids(u"PLA"_s, u"PLA Basic / #11223344"_s), QStringList{u"C0FFEE05"_s});
    QCOMPARE(dumpCount(store, u"PLA"_s, u"PLA Basic / Black"_s), 2);
}

void TestBambuDumpStore::variantIdBeatsNameAndColor()
{
    const QByteArray variant("A00-K1\0\0GFA00", 13);
    m_dumps.remove("PLA/PLA-CF/Black");
    m_dumps["PLA/PLA Basic/Charcoal"] = {dumpOf("0A000006", data("PLA", "PLA Basic", "000000FF", variant))};
    save(m_dumps);
    BambuDumpStore store(m_folder, m_scanDir);
    QVERIFY(store.load());
    // Black has more dumps, Charcoal the variant ID
    QVERIFY(store.saveScan(BambuDump::fromJsonBlocks(
        u"C0FFEE06"_s, blocks("PLA", "PLA Basic", "000000FF", variant))));
    QVERIFY(store.saveScan(BambuDump::fromJsonBlocks(
        u"C0FFEE07"_s, blocks("PLA", "PLA Matte", "FFFFFFFF", variant))));
    QCOMPARE(store.uids(u"PLA"_s, u"PLA Basic / Charcoal"_s),
             (QStringList{u"0A000006"_s, u"C0FFEE06"_s, u"C0FFEE07"_s}));
    QCOMPARE(dumpCount(store, u"PLA"_s, u"PLA Basic / Black"_s), 2);
}

void TestBambuDumpStore::brokenCollectionEntriesIgnored()
{
    save({{"PLA/PLA Basic/Black", {missing("0A000009")}}});
    BambuDumpStore store(m_folder, m_scanDir);
    QVERIFY(store.load());
    QVERIFY(store.saveScan(BambuDump::fromJsonBlocks(u"C0FFEE08"_s,
                                                     blocks("PLA", "PLA Basic", "000000FF"))));
    QCOMPARE(store.uids(u"PLA"_s, u"PLA Basic / #000000FF"_s), QStringList{u"C0FFEE08"_s});
}

void TestBambuDumpStore::doesNotRegisterTwice()
{
    BambuDumpStore store(m_folder, m_scanDir);
    store.load();
    const BambuDump scan = BambuDump::fromJsonBlocks(u"C0FFEE01"_s,
                                                     blocks("PLA", "PLA Basic", "000000FF"));
    QVERIFY(store.saveScan(scan));
    QVERIFY(store.saveScan(scan));
    QCOMPARE(dumpCount(store, u"PLA"_s, u"PLA Basic / Black"_s), 3);
    // UID already known from the collection
    QVERIFY(store.saveScan(BambuDump::fromJsonBlocks(u"0A000001"_s,
                                                     blocks("PLA", "PLA Basic", "000000FF"))));
    QCOMPARE(dumpCount(store, u"PLA"_s, u"PLA Basic / Black"_s), 3);
    QCOMPARE(store.totalDumps(), 4);
}

void TestBambuDumpStore::scanWithoutMaterialIsNotIndexed()
{
    BambuDumpStore store(m_folder, m_scanDir);
    store.load();
    QVERIFY(store.saveScan(BambuDump::fromJsonBlocks(u"C0FFEE02"_s,
                                                     blocks("", "PLA Basic", "000000FF"))));
    QCOMPARE(store.totalDumps(), 3);
}

void TestBambuDumpStore::scanWithoutNameUsesPlaceholder()
{
    BambuDumpStore store(m_folder, m_scanDir);
    store.load();
    QVERIFY(store.saveScan(BambuDump::fromJsonBlocks(u"C0FFEE03"_s,
                                                     blocks("PETG", "", "11223344"))));
    QCOMPARE(store.variants(u"PETG"_s), QStringList{u"(unknown) / #11223344"_s});
}

void TestBambuDumpStore::rejectsInvalidScan()
{
    BambuDumpStore store(m_folder, m_scanDir);
    store.load();
    QVERIFY(!store.saveScan(BambuDump()));
    QJsonArray shortBlocks = blocks("PLA", "PLA Basic", "000000FF");
    shortBlocks.removeLast();
    QVERIFY(!store.saveScan(BambuDump::fromJsonBlocks(u"C0FFEE04"_s, shortBlocks)));
    QCOMPARE(store.totalDumps(), 3);
}

// Vectors from the shipped dumps 000AF845 and 8C077C63
void TestBambuDumpStore::derivesKeys()
{
    const QList<QByteArray> keys = BambuDump::deriveKeysA(QByteArray::fromHex("000AF845"));
    QCOMPARE(keys.size(), 16);
    QCOMPARE(keys.at(0), QByteArray::fromHex("5CD3F9B4DAC7"));
    QCOMPARE(keys.at(1), QByteArray::fromHex("97DFA622295E"));
    QCOMPARE(keys.at(15), QByteArray::fromHex("9F97F53CE15D"));
    QVERIFY(BambuDump::deriveKeysA(QByteArray()).isEmpty());
    const QList<QByteArray> keysB = deriveKeysB(QByteArray::fromHex("8C077C63"));
    QCOMPARE(keysB.size(), 16);
    QCOMPARE(keysB.at(0), QByteArray::fromHex("DA4CC84DBAC1"));
    QCOMPARE(keysB.at(15), QByteArray::fromHex("8E2458C8437B"));
    QVERIFY(deriveKeysB(QByteArray()).isEmpty());
}

// Every listed dump is there, with all keys
void TestBambuDumpStore::shippedCollection()
{
    NEED_ORIGINALS();
    BambuDumpStore store(realoriginals::folder(), QString());
    QVERIFY(store.load());
    int dumps = 0;
    for (const QString &material : store.materials()) {
        for (const QString &variant : store.variants(material)) {
            QVERIFY2(variant.contains(u" / "_s), qPrintable(variant));
            for (const QString &one : store.uids(material, variant)) {
                const BambuDump dump = store.readDump(one);
                QVERIFY2(dump.isValid(), qPrintable(one));
                QCOMPARE(dump.uid, one);
                const QByteArray uid = QByteArray::fromHex(one.toLatin1());
                QCOMPARE(dump.data.left(4), uid);
                const QList<QByteArray> keys = BambuDump::deriveKeysA(uid), keysB = deriveKeysB(uid);
                for (int sector = 0; sector < 16; ++sector) {
                    const qsizetype at = qsizetype(sector * 4 + 3) * BambuDump::BlockSize;
                    const bool isDerived = dump.data.mid(at + 10, 6) == keysB.at(sector);
                    // One has its keys B mixed up there
                    QVERIFY2(dump.data.mid(at, 6) == keys.at(sector) && (isDerived || one == u"BA968EE9"_s),
                             qPrintable(u"%1 sector %2"_s.arg(one).arg(sector)));
                }
                ++dumps;
            }
        }
    }
    QCOMPARE(dumps, store.totalDumps());
    QVERIFY(dumps > 9000);
}

void TestBambuDumpStore::addDerivedKeysFillsOnlyZeros()
{
    BambuDump dump = BambuDump::fromJsonBlocks(u"000AF845"_s, blocks("PLA", "PLA Basic", "000000FF"));
    const QByteArray own = QByteArray::fromHex("112233445566");
    dump.data.replace(7 * 16, 6, own); // sector 1: own keys
    dump.data.replace(7 * 16 + 10, 6, own);
    dump.data.replace(11 * 16, 6, own); // sector 2: own key A
    QCOMPARE(dump.addDerivedKeys(), 15);
    QCOMPARE(dump.data.mid(3 * 16, 6), QByteArray::fromHex("5CD3F9B4DAC7"));
    QCOMPARE(dump.data.mid(7 * 16, 6), own);
    QCOMPARE(dump.data.mid(3 * 16 + 6, 4), QByteArray(4, '\0'));
    const QList<QByteArray> keysB = deriveKeysB(QByteArray::fromHex("000AF845"));
    QCOMPARE(dump.data.mid(3 * 16 + 10, 6), keysB.at(0));
    QCOMPARE(dump.data.mid(7 * 16 + 10, 6), own);
    QCOMPARE(dump.data.mid(11 * 16, 6), own);
    QCOMPARE(dump.data.mid(11 * 16 + 10, 6), keysB.at(2));
    QCOMPARE(dump.addDerivedKeys(), 0);
}

void TestBambuDumpStore::addDerivedKeysRejectsInvalid()
{
    for (const QString &uid : {u"U1"_s, u"ZZ"_s, u"0A0B0C0"_s, u"0A 0B"_s}) {
        BambuDump dump = BambuDump::fromJsonBlocks(uid, blocks("PLA", "PLA Basic", "000000FF"));
        const QByteArray before = dump.data;
        QCOMPARE(dump.addDerivedKeys(), 0);
        QCOMPARE(dump.data, before);
    }
    BambuDump empty;
    QCOMPARE(empty.addDerivedKeys(), 0);
    QVERIFY(empty.data.isEmpty());
}

void TestBambuDumpStore::readDumpAddsKeys()
{
    m_dumps["PLA/PLA Basic/Black"] << dumpOf("000AF845", data("PLA", "PLA Basic", "000000FF"));
    save(m_dumps);
    const BambuDump dump = BambuDumpStore(m_folder, m_scanDir).readDump(u"000AF845"_s);
    QVERIFY(dump.isValid());
    QCOMPARE(dump.data.mid(3 * 16, 6), QByteArray::fromHex("5CD3F9B4DAC7"));
    QCOMPARE(dump.data.mid(63 * 16, 6), QByteArray::fromHex("9F97F53CE15D"));
}

void TestBambuDumpStore::scansStayOutOfCollection()
{
    const QByteArray old = saved();
    BambuDumpStore store(m_folder, m_scanDir);
    store.load();
    QVERIFY(store.saveScan(BambuDump::fromJsonBlocks(u"C0FFEE01"_s,
                                                     blocks("PLA", "PLA Basic", "000000FF"))));
    QCOMPARE(saved(), old);
    QCOMPARE(QDir(m_folder).entryList(QDir::Files), (QStringList{u"bambu.data"_s, u"bambu.index"_s}));
    const QJsonObject scans =
        QJsonDocument::fromJson(fileBytes(QDir(m_scanDir).filePath(u"index.json"_s))).object();
    QCOMPARE(scans.value(u"meta"_s).toObject().keys(), QStringList{u"C0FFEE01"_s});
    QCOMPARE(scans.value(u"meta"_s).toObject().value(u"C0FFEE01"_s).toObject()
                 .value(u"source"_s).toString(),
             u"scan"_s);
    QCOMPARE(scans.value(u"materials"_s).toObject().value(u"PLA"_s).toObject()
                 .value(u"PLA Basic / Black"_s).toArray(),
             QJsonArray{u"C0FFEE01"_s});
}

// An update replaces the collection
void TestBambuDumpStore::scansSurviveNewCollection()
{
    BambuDumpStore store(m_folder, m_scanDir);
    store.load();
    QVERIFY(store.saveScan(BambuDump::fromJsonBlocks(u"C0FFEE01"_s,
                                                     blocks("PLA", "PLA Basic", "000000FF"))));
    QVERIFY(store.saveScan(BambuDump::fromJsonBlocks(u"C0FFEE03"_s,
                                                     blocks("PETG", "", "11223344"))));
    save({{"PLA/PLA Basic/Black", {m_dumps["PLA/PLA Basic/Black"].at(1)}}});
    BambuDumpStore reloaded(m_folder, m_scanDir);
    QVERIFY(reloaded.load());
    QCOMPARE(reloaded.uids(u"PLA"_s, u"PLA Basic / Black"_s),
             (QStringList{u"0A000002"_s, u"C0FFEE01"_s}));
    QCOMPARE(reloaded.variants(u"PETG"_s), QStringList{u"(unknown) / #11223344"_s});
    QCOMPARE(reloaded.totalDumps(), 3);
    QVERIFY(reloaded.readDump(u"C0FFEE01"_s).isValid());
    // Without load, as the tag analysis does
    QVERIFY(BambuDumpStore(m_folder, m_scanDir).readDump(u"C0FFEE03"_s).isValid());
}

void TestBambuDumpStore::loadingWritesNothing()
{
    m_dumps["PLA/PLA Basic/Black"] << missing("C0FFEE0A");
    save(m_dumps);
    const QByteArray old = saved();
    BambuDumpStore store(m_folder, m_scanDir);
    QVERIFY(store.load());
    QCOMPARE(store.totalDumps(), 4);
    QVERIFY(!store.readDump(u"C0FFEE0A"_s).isValid());
    QVERIFY(!QDir(m_scanDir).exists());
    QVERIFY(!old.isEmpty());
    QCOMPARE(saved(), old);
}

void TestBambuDumpStore::brokenScanIndexIgnored()
{
    QVERIFY(QDir().mkpath(m_scanDir));
    QFile f(QDir(m_scanDir).filePath(u"index.json"_s));
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("{\"meta\":");
    f.close();
    BambuDumpStore store(m_folder, m_scanDir);
    QVERIFY(store.load());
    QCOMPARE(store.totalDumps(), 3);
    // The next scan writes a valid index
    QVERIFY(store.saveScan(BambuDump::fromJsonBlocks(u"C0FFEE01"_s,
                                                     blocks("PLA", "PLA Basic", "000000FF"))));
    BambuDumpStore reloaded(m_folder, m_scanDir);
    QVERIFY(reloaded.load());
    QCOMPARE(reloaded.totalDumps(), 4);
}

void TestBambuDumpStore::scanInCollectionListedOnce()
{
    const QJsonObject scan{{u"material"_s, u"PLA"_s}, {u"name"_s, u"PLA Basic"_s},
                           {u"color"_s, u"Black"_s}, {u"source"_s, u"scan"_s}};
    QVERIFY(QDir().mkpath(m_scanDir));
    writeJson(QDir(m_scanDir).filePath(u"index.json"_s),
              {{u"materials"_s, QJsonObject{{u"PLA"_s, QJsonObject{
                                    {u"PLA Basic / Black"_s, QJsonArray{u"0A000001"_s}}}}}},
               {u"meta"_s, QJsonObject{{u"0A000001"_s, scan}}}});
    BambuDumpStore store(m_folder, m_scanDir);
    QVERIFY(store.load());
    QCOMPARE(store.uids(u"PLA"_s, u"PLA Basic / Black"_s), (QStringList{u"0A000001"_s, u"0A000002"_s}));
    QCOMPARE(store.totalDumps(), 3);
}

// Files without an index entry
// As on the tag: UID in block 0
static QJsonObject scanOf(const QString &uid, QJsonArray list)
{
    if (!list.isEmpty())
        list[0] = uid.leftJustified(32, u'0');
    return {{u"uid"_s, uid}, {u"blocks"_s, list}};
}

void TestBambuDumpStore::looseScansAdopted()
{
    QVERIFY(QDir().mkpath(m_scanDir));
    const auto path = [this](const QString &name) { return QDir(m_scanDir).filePath(name + u".json"_s); };
    const QJsonObject red = scanOf(u"ABCD0001"_s, blocks("PETG", "PETG HF", "FF0000FF"));
    writeJson(path(u"ABCD0001"_s), red);
    {
        // An own scan with its entry
        BambuDumpStore first(m_folder, m_scanDir);
        QVERIFY(first.saveScan(BambuDump::fromJsonBlocks(u"ABCD0002"_s, blocks("ABS", "ABS", "00FF00FF"))));
    }
    writeJson(path(u"ABCD0003"_s), scanOf(u"ABCD0003"_s, blocks("PETG", "PETG HF", "FF0000FF")));
    const QByteArray index = fileBytes(path(u"index"_s));
    BambuDumpStore store(m_folder, m_scanDir);
    store.load();
    const QStringList both{u"ABCD0001"_s, u"ABCD0003"_s};
    QCOMPARE(store.uids(u"PETG"_s, u"PETG HF / #FF0000FF"_s), both);
    QCOMPARE(store.uids(u"ABS"_s, u"ABS / #00FF00FF"_s), QStringList{u"ABCD0002"_s});
    // Loading changes no file
    QCOMPARE(fileBytes(path(u"index"_s)), index);
    QCOMPARE(QJsonDocument::fromJson(fileBytes(path(u"ABCD0001"_s))).object(), red);
    // The next own scan enters them
    QVERIFY(store.saveScan(BambuDump::fromJsonBlocks(u"ABCD0004"_s, blocks("ABS", "ABS", "00FF00FF"))));
    const QByteArray after = fileBytes(path(u"index"_s));
    QVERIFY(after.contains("ABCD0001") && after.contains("ABCD0003") && after.contains("ABCD0004"));
    BambuDumpStore again(m_folder, m_scanDir);
    again.load();
    QCOMPARE(again.totalDumps(), store.totalDumps());
    QCOMPARE(again.uids(u"PETG"_s, u"PETG HF / #FF0000FF"_s), both);

    // A damaged index: the files are still found
    QFile damaged(path(u"index"_s));
    QVERIFY(damaged.open(QIODevice::WriteOnly) && damaged.write("{") == 1);
    damaged.close();
    BambuDumpStore third(m_folder, m_scanDir);
    third.load();
    QCOMPARE(third.uids(u"PETG"_s, u"PETG HF / #FF0000FF"_s), both);
    QCOMPARE(fileBytes(path(u"index"_s)), QByteArray("{"));
}

void TestBambuDumpStore::badLooseScansSkipped()
{
    BambuDumpStore none(m_folder, m_scanDir);
    none.load();
    const int total = none.totalDumps();
    QVERIFY(!QDir(m_scanDir).exists()); // looking makes no folder

    QVERIFY(QDir().mkpath(m_scanDir + u"/ABCD0009.json"_s)); // a folder
    const QJsonArray good = blocks("PETG", "PETG HF", "FF0000FF");
    const auto write = [&](const QString &name, const QJsonObject &o) {
        writeJson(QDir(m_scanDir).filePath(name), o);
    };
    QJsonArray few = good;
    few.removeLast();
    write(u"ABCD0001.json"_s, scanOf(u"ABCD0001"_s, few));
    write(u"ABCD0002.json"_s, scanOf(u"ABCD0003"_s, good)); // other UID inside
    write(u"copy of ABCD0004.json"_s, scanOf(u"copy of ABCD0004"_s, good));
    write(u"ABCD0005.json"_s, scanOf(u"ABCD0005"_s, blocks("", "", ""))); // no material
    write(u"ABCD0006.json.tmp"_s, scanOf(u"ABCD0006"_s, good));
    write(u"abcd0008.json"_s, scanOf(u"abcd0008"_s, good)); // readers report capitals
    write(u"ABCD.json"_s, scanOf(u"ABCD"_s, good));
    QJsonObject renamed = scanOf(u"ABCD000B"_s, good); // blocks of another tag
    renamed.insert(u"uid"_s, u"ABCD000A"_s);
    write(u"ABCD000A.json"_s, renamed);
    QFile broken(QDir(m_scanDir).filePath(u"ABCD0007.json"_s));
    QVERIFY(broken.open(QIODevice::WriteOnly) && broken.write("{\"uid\":\"ABCD0007\",\"blo") > 0);
    broken.close();
    BambuDumpStore store(m_folder, m_scanDir);
    store.load();
    QCOMPARE(store.totalDumps(), total);
    QVERIFY(!QFile::exists(QDir(m_scanDir).filePath(u"index.json"_s)));
}

void TestBambuDumpStore::uidIsNoPath_data()
{
    QTest::addColumn<QString>("uid");
    QTest::newRow("parent folder") << u"../../x"_s;
    QTest::newRow("windows parent folder") << u"..\\x"_s;
    QTest::newRow("absolute") << u"/tmp/x"_s;
    QTest::newRow("drive") << u"C:x"_s;
    QTest::newRow("dot") << u"."_s;
    QTest::newRow("empty") << QString();
    QTest::newRow("too long") << QString(21, u'A');
    QTest::newRow("line break") << u"0A0B0C0D\n"_s;
}

// The UID comes from the reader
void TestBambuDumpStore::uidIsNoPath()
{
    QFETCH(QString, uid);
    QTemporaryDir dir;
    const QString scans = dir.filePath(u"a/b/scans"_s);
    BambuDumpStore store(m_folder, scans);
    store.load();
    QString path;
    QVERIFY(!store.saveScan(BambuDump::fromJsonBlocks(uid, blocks("PLA", "PLA Basic", "000000FF")), &path));
    QVERIFY(path.isEmpty());
    QVERIFY(!QDir(dir.path()).exists(u"a"_s) || QDir(dir.filePath(u"a"_s)).entryList({u"*.json"_s}, QDir::Files).isEmpty());
    QVERIFY(!store.readDump(uid).isValid());
}

void TestBambuDumpStore::foundFiles()
{
    using osc::bambu::Found;
    BambuDumpStore store(m_folder, m_scanDir);
    store.load();
    QVERIFY(QDir().mkpath(m_scanDir));
    const auto find = [&store](const QString &uid) {
        BambuDump dump;
        const Found found = store.find(uid, &dump);
        if ((found == Found::Dump) != dump.isValid() || store.readDump(uid).isValid() != dump.isValid())
            qFatal("find and readDump differ");
        return found;
    };
    const QJsonArray good = blocks("PLA", "PLA Basic", "000000FF");
    const QDir scans(m_scanDir);
    QCOMPARE(find(u"C0FFEE01"_s), Found::None);
    QCOMPARE(find(u"../0A000001"_s), Found::None);
    QCOMPARE(find(u"0A000001"_s), Found::Dump);
    writeJson(scans.filePath(u"C0FFEE05.json"_s), {{u"uid"_s, u"C0FFEE05"_s}, {u"blocks"_s, good}});
    QCOMPARE(find(u"C0FFEE05"_s), Found::Dump);
    // A folder of that name: cannot be opened
    QVERIFY(scans.mkpath(u"C0FFEE01.json"_s));
    QCOMPARE(find(u"C0FFEE01"_s), Found::Kept);
    writeJson(scans.filePath(u"C0FFEE02.json"_s), {{u"uid"_s, u"C0FFEE03"_s}, {u"blocks"_s, good}});
    QCOMPARE(find(u"C0FFEE02"_s), Found::Kept); // of another tag
    writeJson(scans.filePath(u"C0FFEE04.json"_s), {{u"uid"_s, u"C0FFEE04"_s}});
    QCOMPARE(find(u"C0FFEE04"_s), Found::Broken);
    QJsonArray few = good, badHex = good;
    few.removeLast();
    badHex[7] = u"XYZ"_s;
    writeJson(scans.filePath(u"C0FFEE06.json"_s), {{u"uid"_s, u"C0FFEE06"_s}, {u"blocks"_s, few}});
    writeJson(scans.filePath(u"C0FFEE07.json"_s), {{u"uid"_s, u"C0FFEE07"_s}, {u"blocks"_s, badHex}});
    QCOMPARE(find(u"C0FFEE06"_s), Found::Broken);
    QCOMPARE(find(u"C0FFEE07"_s), Found::Broken);
}

void TestBambuDumpStore::pickRandom()
{
    // As real dumps: BCC, SAK, ATQA, access bits
    const auto real = [](const char *uid, char bcc = 0) {
        const QByteArray id = QByteArray::fromHex(uid);
        QByteArray all = data("PLA", "PLA Basic", "000000FF");
        all.replace(0, 8, id + char(id[0] ^ id[1] ^ id[2] ^ id[3] ^ bcc) + QByteArray::fromHex("080400"));
        for (int sector = 0; sector < 16; ++sector)
            all.replace((sector * 4 + 3) * 16, 16, QByteArray::fromHex("00000000000087878769000000000000"));
        return dumpOf(uid, all);
    };
    const auto index = [this](const QList<osc::bambu::Dump> &dumps) {
        save({{"PLA/PLA Basic/Red", dumps}});
        BambuDumpStore store(m_folder, QString());
        store.load();
        return store;
    };
    const QString one = u"C0FFEE01"_s, two = u"C0FFEE02"_s, bad = u"C0FFEE03"_s, red = u"PLA Basic / Red"_s;
    BambuDumpStore store = index({real("C0FFEE01"), real("C0FFEE02")});
    QCOMPARE(store.pickRandom(u"PLA"_s, u"Blue"_s).code, u"not_found"_s);
    for (int i = 0; i < 20; ++i) {
        const BambuDumpStore::Pick pick = store.pickRandom(u"PLA"_s, red, i % 2 ? one : two);
        QVERIFY(pick.code.isEmpty());
        QCOMPARE(pick.dump.uid, i % 2 ? two : one);
        QCOMPARE(pick.message, u"Randomly chosen dump: UID %1 (PLA / PLA Basic / Red, %2 of 2)"_s.arg(pick.dump.uid).arg(i % 2 ? 2 : 1));
    }
    // Skips what cannot be cloned or read
    store = index({real("C0FFEE03", 1), real("C0FFEE01"), missing("C0FFEE09")});
    for (int i = 0; i < 20; ++i)
        QCOMPARE(store.pickRandom(u"PLA"_s, red).dump.uid, one);
    // Only such: the clone tells why
    store = index({real("C0FFEE03", 1)});
    QVERIFY(store.pickRandom(u"PLA"_s, red).code.isEmpty());
    QCOMPARE(store.pickRandom(u"PLA"_s, red).dump.uid, bad);
    store = index({missing("C0FFEE09")});
    const BambuDumpStore::Pick none = store.pickRandom(u"PLA"_s, red);
    QCOMPARE(none.code, u"failed"_s);
    QCOMPARE(none.message, u"Bambu dump could not be loaded: C0FFEE09"_s);
}

void TestBambuDumpStore::noScanFolderNoSave()
{
    BambuDumpStore store(m_folder, QString());
    QVERIFY(store.load());
    QVERIFY(!store.saveScan(BambuDump::fromJsonBlocks(u"C0FFEE01"_s,
                                                      blocks("PLA", "PLA Basic", "000000FF"))));
    QCOMPARE(store.totalDumps(), 3);
    QCOMPARE(QDir(m_folder).entryList(QDir::Files).size(), 2);
    QVERIFY(store.readDump(u"0A000001"_s).isValid());
    QVERIFY(!store.readDump(u"C0FFEE01"_s).isValid());
}

void TestBambuDumpStore::sameClone_data()
{
    QTest::addColumn<QString>("uid");
    QTest::addColumn<int>("offset"); // changed byte, -1 none
    QTest::addColumn<int>("size");   // data size of the copy
    QTest::addColumn<bool>("same");
    QTest::newRow("identical") << u"C0FFEE01"_s << -1 << 1024 << true;
    QTest::newRow("uid lower case") << u"c0ffee01"_s << -1 << 1024 << true;
    QTest::newRow("other uid") << u"C0FFEE02"_s << -1 << 1024 << false;
    QTest::newRow("data block") << u"C0FFEE01"_s << 16 * 5 + 3 << 1024 << false;
    QTest::newRow("block 0") << u"C0FFEE01"_s << 4 << 1024 << false;
    QTest::newRow("trailer key A") << u"C0FFEE01"_s << 16 * 7 << 1024 << true;
    QTest::newRow("trailer key B") << u"C0FFEE01"_s << 16 * 7 + 12 << 1024 << true;
    QTest::newRow("access bits") << u"C0FFEE01"_s << 16 * 7 + 6 << 1024 << false;
    QTest::newRow("GPB") << u"C0FFEE01"_s << 16 * 7 + 9 << 1024 << false;
    QTest::newRow("shorter") << u"C0FFEE01"_s << -1 << 1008 << false;
}

void TestBambuDumpStore::sameClone()
{
    QFETCH(QString, uid);
    QFETCH(int, offset);
    QFETCH(int, size);
    QFETCH(bool, same);
    BambuDump a;
    a.uid = u"C0FFEE01"_s;
    a.data = QByteArray(1024, char(0x11));
    BambuDump b = a;
    b.uid = uid;
    if (offset >= 0)
        b.data[offset] = char(0x22);
    b.data.truncate(size);
    QCOMPARE(osc::bambu::Dump::sameClone(toCore(a), toCore(b)), same);
    QCOMPARE(osc::bambu::Dump::sameClone(toCore(b), toCore(a)), same);
}

QTEST_GUILESS_MAIN(TestBambuDumpStore)
#include "tst_bambudumpstore.moc"

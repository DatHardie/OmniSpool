#include "core/bambudumpstore.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

class TestBambuDumpStore : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void listsMaterialsAndVariants();
    void countsDumps();
    void readsCollectionDate();
    void readsValidDump();
    void rejectsInvalidDumps();
    void dumpFieldsFromBlocks();
    void savesScanUnderCollectionKey();
    void scanFallsBackToColorCode();
    void variantIdBeatsNameAndColor();
    void brokenCollectionEntriesIgnored();
    void doesNotRegisterTwice();
    void scanWithoutMaterialIsNotIndexed();
    void scanWithoutNameUsesPlaceholder();
    void rejectsInvalidScan();

private:
    static QJsonArray blocks(const char *material, const char *name, const char *rgba,
                             const QByteArray &block1 = {});
    void writeJson(const QString &file, const QJsonObject &o);

    QTemporaryDir m_tmp;
    QString m_dir;
};

QJsonArray TestBambuDumpStore::blocks(const char *material, const char *name, const char *rgba,
                                      const QByteArray &block1)
{
    QByteArray data(64 * 16, 0);
    data.replace(16, block1.size(), block1);
    data.replace(2 * 16, qstrlen(material), material);
    data.replace(4 * 16, qstrlen(name), name);
    const QByteArray color = QByteArray::fromHex(rgba);
    data.replace(5 * 16, color.size(), color);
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
    m_dir = m_tmp.filePath(u"data/bambu_dumps"_s);
    QDir(m_dir).removeRecursively();
    QVERIFY(QDir().mkpath(m_dir));
    for (const char *uid : {"U1", "U2"}) {
        writeJson(QDir(m_dir).filePath(QString::fromLatin1(uid) + u".json"_s),
                  {{u"uid"_s, QString::fromLatin1(uid)},
                   {u"blocks"_s, blocks("PLA", "PLA Basic", "000000FF")}});
    }
    writeJson(QDir(m_dir).filePath(u"U3.json"_s),
              {{u"uid"_s, u"U3"_s}, {u"blocks"_s, blocks("PLA", "PLA-CF", "000000FF")}});
    QJsonArray shortBlocks = blocks("PLA", "PLA Basic", "000000FF");
    shortBlocks.removeLast();
    writeJson(QDir(m_dir).filePath(u"U4.json"_s),
              {{u"uid"_s, u"U4"_s}, {u"blocks"_s, shortBlocks}});
    QJsonArray badHex = blocks("PLA", "PLA Basic", "000000FF");
    badHex[7] = u"XYZ"_s;
    writeJson(QDir(m_dir).filePath(u"U5.json"_s), {{u"uid"_s, u"U5"_s}, {u"blocks"_s, badHex}});

    const QJsonObject basic{{u"material"_s, u"PLA"_s}, {u"name"_s, u"PLA Basic"_s},
                            {u"color"_s, u"Black"_s}};
    writeJson(QDir(m_dir).filePath(u"index.json"_s),
              {{u"materials"_s, QJsonObject{{u"PLA"_s, QJsonObject{
                                    {u"PLA Basic / Black"_s, QJsonArray{u"U1"_s, u"U2"_s}},
                                    {u"PLA-CF / Black"_s, QJsonArray{u"U3"_s}}}}}},
               {u"meta"_s, QJsonObject{{u"U1"_s, basic}, {u"U2"_s, basic}, {u"U3"_s, basic}}}});
    writeJson(m_tmp.filePath(u"data/sources.json"_s),
              {{u"bambu"_s, QJsonObject{{u"date"_s, u"2026-12-02"_s}}}});
}

void TestBambuDumpStore::listsMaterialsAndVariants()
{
    BambuDumpStore store(m_dir);
    QVERIFY(store.load());
    QCOMPARE(store.materials(), QStringList{u"PLA"_s});
    QCOMPARE(store.variants(u"PLA"_s), (QStringList{u"PLA Basic / Black"_s, u"PLA-CF / Black"_s}));
    QCOMPARE(store.uids(u"PLA"_s, u"PLA Basic / Black"_s), (QStringList{u"U1"_s, u"U2"_s}));
    QVERIFY(store.variants(u"ABS"_s).isEmpty());
}

void TestBambuDumpStore::countsDumps()
{
    BambuDumpStore store(m_dir);
    store.load();
    QCOMPARE(store.dumpCount(u"PLA"_s), 3);
    QCOMPARE(store.dumpCount(u"PLA"_s, u"PLA Basic / Black"_s), 2);
    QCOMPARE(store.dumpCount(u"PLA"_s, u"Nope"_s), 0);
    QCOMPARE(store.dumpCount(u"ABS"_s), 0);
    QCOMPARE(store.totalDumps(), 3);
}

void TestBambuDumpStore::readsCollectionDate()
{
    BambuDumpStore store(m_dir);
    QCOMPARE(store.collectionDate(), u"2026-12-02"_s);
    BambuDumpStore missing(m_tmp.filePath(u"nowhere/bambu_dumps"_s));
    QVERIFY(missing.collectionDate().isEmpty());
    QVERIFY(!missing.load());
}

void TestBambuDumpStore::readsValidDump()
{
    BambuDumpStore store(m_dir);
    const BambuDump dump = store.readDump(u"U1"_s);
    QVERIFY(dump.isValid());
    QCOMPARE(dump.uid, u"U1"_s);
    QCOMPARE(dump.toHex().size(), 2048);
}

void TestBambuDumpStore::rejectsInvalidDumps()
{
    BambuDumpStore store(m_dir);
    QVERIFY(!store.readDump(u"U4"_s).isValid()); // 63 Bloecke
    QVERIFY(!store.readDump(u"U5"_s).isValid()); // kaputtes Hex
    QVERIFY(!store.readDump(u"U9"_s).isValid()); // Datei fehlt
}

void TestBambuDumpStore::dumpFieldsFromBlocks()
{
    const BambuDump dump = BambuDump::fromJsonBlocks(u"AB"_s,
                                                     blocks("PETG", "PETG HF", "11223344"));
    QCOMPARE(dump.material(), u"PETG"_s);
    QCOMPARE(dump.filamentName(), u"PETG HF"_s);
    QCOMPARE(dump.colorRgba(), u"#11223344"_s);
    QCOMPARE(dump.toJsonBlocks(), blocks("PETG", "PETG HF", "11223344"));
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

void TestBambuDumpStore::savesScanUnderCollectionKey()
{
    BambuDumpStore store(m_dir);
    store.load();
    const BambuDump scan = BambuDump::fromJsonBlocks(u"C0FFEE01"_s,
                                                     blocks("PLA", "PLA Basic", "000000FF"));
    QString path;
    QVERIFY(store.saveScan(scan, &path));
    QVERIFY(QFile::exists(path));
    QCOMPARE(store.uids(u"PLA"_s, u"PLA Basic / Black"_s),
             (QStringList{u"U1"_s, u"U2"_s, u"C0FFEE01"_s}));
    QCOMPARE(store.variants(u"PLA"_s), (QStringList{u"PLA Basic / Black"_s, u"PLA-CF / Black"_s}));

    BambuDumpStore reloaded(m_dir);
    QVERIFY(reloaded.load());
    QCOMPARE(reloaded.totalDumps(), 4);
    QCOMPARE(reloaded.dumpCount(u"PLA"_s, u"PLA Basic / Black"_s), 3);
    QCOMPARE(reloaded.readDump(u"C0FFEE01"_s).data, scan.data);
}

void TestBambuDumpStore::scanFallsBackToColorCode()
{
    BambuDumpStore store(m_dir);
    store.load();
    // Same name, other color: no entry
    QVERIFY(store.saveScan(BambuDump::fromJsonBlocks(u"C0FFEE05"_s,
                                                     blocks("PLA", "PLA Basic", "11223344"))));
    QCOMPARE(store.uids(u"PLA"_s, u"PLA Basic / #11223344"_s), QStringList{u"C0FFEE05"_s});
    QCOMPARE(store.dumpCount(u"PLA"_s, u"PLA Basic / Black"_s), 2);
}

void TestBambuDumpStore::variantIdBeatsNameAndColor()
{
    const QByteArray variant("A00-K1\0\0GFA00", 13);
    writeJson(QDir(m_dir).filePath(u"U6.json"_s),
              {{u"uid"_s, u"U6"_s},
               {u"blocks"_s, blocks("PLA", "PLA Basic", "000000FF", variant)}});
    const QJsonObject basic{{u"material"_s, u"PLA"_s}, {u"name"_s, u"PLA Basic"_s},
                            {u"color"_s, u"Black"_s}};
    const QJsonObject charcoal{{u"material"_s, u"PLA"_s}, {u"name"_s, u"PLA Basic"_s},
                               {u"color"_s, u"Charcoal"_s}};
    writeJson(QDir(m_dir).filePath(u"index.json"_s),
              {{u"materials"_s, QJsonObject{{u"PLA"_s, QJsonObject{
                                    {u"PLA Basic / Black"_s, QJsonArray{u"U1"_s, u"U2"_s}},
                                    {u"PLA Basic / Charcoal"_s, QJsonArray{u"U6"_s}}}}}},
               {u"meta"_s, QJsonObject{{u"U1"_s, basic}, {u"U2"_s, basic}, {u"U6"_s, charcoal}}}});
    BambuDumpStore store(m_dir);
    QVERIFY(store.load());
    // Black has more dumps, Charcoal the variant ID
    QVERIFY(store.saveScan(BambuDump::fromJsonBlocks(
        u"C0FFEE06"_s, blocks("PLA", "PLA Basic", "000000FF", variant))));
    QVERIFY(store.saveScan(BambuDump::fromJsonBlocks(
        u"C0FFEE07"_s, blocks("PLA", "PLA Matte", "FFFFFFFF", variant))));
    QCOMPARE(store.uids(u"PLA"_s, u"PLA Basic / Charcoal"_s),
             (QStringList{u"U6"_s, u"C0FFEE06"_s, u"C0FFEE07"_s}));
    QCOMPARE(store.dumpCount(u"PLA"_s, u"PLA Basic / Black"_s), 2);
}

void TestBambuDumpStore::brokenCollectionEntriesIgnored()
{
    const QJsonObject basic{{u"material"_s, u"PLA"_s}, {u"name"_s, u"PLA Basic"_s},
                            {u"color"_s, u"Black"_s}};
    writeJson(QDir(m_dir).filePath(u"index.json"_s),
              {{u"materials"_s, QJsonObject{{u"PLA"_s, QJsonObject{
                                    {u"PLA Basic / Black"_s, QJsonArray{u"MISSING"_s}},
                                    {u"PLA Basic / Gray"_s, QJsonArray{u"U4"_s}},
                                    {u"PLA Basic / Empty"_s, QJsonArray{}}}}}},
               {u"meta"_s, QJsonObject{{u"MISSING"_s, basic}, {u"U4"_s, basic}}}});
    BambuDumpStore store(m_dir);
    QVERIFY(store.load());
    QVERIFY(store.saveScan(BambuDump::fromJsonBlocks(u"C0FFEE08"_s,
                                                     blocks("PLA", "PLA Basic", "000000FF"))));
    QCOMPARE(store.uids(u"PLA"_s, u"PLA Basic / #000000FF"_s), QStringList{u"C0FFEE08"_s});
}

void TestBambuDumpStore::doesNotRegisterTwice()
{
    BambuDumpStore store(m_dir);
    store.load();
    const BambuDump scan = BambuDump::fromJsonBlocks(u"C0FFEE01"_s,
                                                     blocks("PLA", "PLA Basic", "000000FF"));
    QVERIFY(store.saveScan(scan));
    QVERIFY(store.saveScan(scan));
    QCOMPARE(store.dumpCount(u"PLA"_s, u"PLA Basic / Black"_s), 3);
    // Bereits bekannte UID aus der Sammlung
    QVERIFY(store.saveScan(BambuDump::fromJsonBlocks(u"U1"_s,
                                                     blocks("PLA", "PLA Basic", "000000FF"))));
    QCOMPARE(store.dumpCount(u"PLA"_s, u"PLA Basic / Black"_s), 3);
    QCOMPARE(store.totalDumps(), 4);
}

void TestBambuDumpStore::scanWithoutMaterialIsNotIndexed()
{
    BambuDumpStore store(m_dir);
    store.load();
    QVERIFY(store.saveScan(BambuDump::fromJsonBlocks(u"C0FFEE02"_s,
                                                     blocks("", "PLA Basic", "000000FF"))));
    QCOMPARE(store.totalDumps(), 3);
}

void TestBambuDumpStore::scanWithoutNameUsesPlaceholder()
{
    BambuDumpStore store(m_dir);
    store.load();
    QVERIFY(store.saveScan(BambuDump::fromJsonBlocks(u"C0FFEE03"_s,
                                                     blocks("PETG", "", "11223344"))));
    QCOMPARE(store.variants(u"PETG"_s), QStringList{u"(unknown) / #11223344"_s});
}

void TestBambuDumpStore::rejectsInvalidScan()
{
    BambuDumpStore store(m_dir);
    store.load();
    QVERIFY(!store.saveScan(BambuDump()));
    QJsonArray shortBlocks = blocks("PLA", "PLA Basic", "000000FF");
    shortBlocks.removeLast();
    QVERIFY(!store.saveScan(BambuDump::fromJsonBlocks(u"C0FFEE04"_s, shortBlocks)));
    QCOMPARE(store.totalDumps(), 3);
}

QTEST_GUILESS_MAIN(TestBambuDumpStore)
#include "tst_bambudumpstore.moc"

#include "bambupack.h"
#include "core/bambudumpstore.h"
#include "core/corebridge.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QScopeGuard>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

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
    void rejectsInvalidCollection_data();
    void rejectsInvalidCollection();
    void newerCollectionWins();
    void dumpFieldsFromBlocks();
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
    void collectionLeavesScansAlone();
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

    QTemporaryDir m_tmp;
    QString m_pack;
    QList<bambupack::Dump> m_dumps;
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
    m_pack = m_tmp.filePath(u"data/bambu_dumps.bin"_s);
    m_scanDir = m_tmp.filePath(u"user/bambu_dumps"_s);
    QDir(m_scanDir).removeRecursively();
    const QByteArray basic = data("PLA", "PLA Basic", "000000FF");
    m_dumps = {{u"PLA"_s, u"PLA Basic / Black"_s, u"0A000001"_s, basic},
               {u"PLA"_s, u"PLA Basic / Black"_s, u"0A000002"_s, basic},
               {u"PLA"_s, u"PLA-CF / Black"_s, u"0A000003"_s, data("PLA", "PLA-CF", "000000FF")}};
    QVERIFY(bambupack::write(m_pack, m_dumps));
}

void TestBambuDumpStore::listsMaterialsAndVariants()
{
    BambuDumpStore store(m_pack, m_scanDir);
    QVERIFY(store.load());
    QCOMPARE(store.materials(), QStringList{u"PLA"_s});
    QCOMPARE(store.variants(u"PLA"_s), (QStringList{u"PLA Basic / Black"_s, u"PLA-CF / Black"_s}));
    QCOMPARE(store.uids(u"PLA"_s, u"PLA Basic / Black"_s), (QStringList{u"0A000001"_s, u"0A000002"_s}));
    QVERIFY(store.variants(u"ABS"_s).isEmpty());
}

void TestBambuDumpStore::countsDumps()
{
    BambuDumpStore store(m_pack, m_scanDir);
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
    BambuDumpStore store(m_pack, m_scanDir);
    QVERIFY(store.load());
    QList<bambupack::Dump> more = m_dumps;
    more.prepend({u"PLA"_s, u"PLA Basic / Cocoa Brown"_s, u"01000001"_s, m_dumps.first().data});
    QVERIFY(bambupack::write(m_pack, more, "2026-02-03T04:05:06Z"));
    for (const bambupack::Dump &d : std::as_const(m_dumps))
        QCOMPARE(store.readDump(d.uid).uid, d.uid);
    QVERIFY(store.pickRandom(u"PLA"_s, u"PLA-CF / Black"_s).dump.isValid());
    // Cut off: none, and no wrong one
    QFile file(m_pack);
    QVERIFY(file.resize(file.size() - 1));
    QVERIFY(!store.readDump(m_dumps.first().uid).isValid());
}

void TestBambuDumpStore::missingCollection()
{
    BambuDumpStore missing(m_tmp.filePath(u"nowhere/bambu_dumps.bin"_s), m_scanDir);
    QVERIFY(!missing.load());
}

void TestBambuDumpStore::readsValidDump()
{
    BambuDumpStore store(m_pack, m_scanDir);
    const BambuDump dump = store.readDump(u"0A000001"_s);
    QVERIFY(dump.isValid());
    QCOMPARE(dump.uid, u"0A000001"_s);
    QCOMPARE(toCore(dump).data.size(), size_t(1024));
}

void TestBambuDumpStore::rejectsInvalidCollection_data()
{
    QTest::addColumn<QByteArray>("pack");
    const QByteArray good = bambupack::build({{u"PLA"_s, u"A / B"_s, u"0A000001"_s, data("PLA", "A", "000000FF")}});
    QTest::newRow("empty") << QByteArray();
    QTest::newRow("cut off") << good.chopped(1);
    QTest::newRow("too long") << good + '\0';
    QTest::newRow("only the head") << good.left(36);
    QTest::newRow("other format") << "X" + good.sliced(1);
    QTest::newRow("html") << QByteArray("<html>404</html>");
}

void TestBambuDumpStore::rejectsInvalidCollection()
{
    QFETCH(QByteArray, pack);
    QFile f(m_pack);
    QVERIFY(f.open(QIODevice::WriteOnly) && f.write(pack) == pack.size());
    f.close();
    BambuDumpStore store(m_pack, m_scanDir);
    QVERIFY(!store.load());
    QCOMPARE(store.totalDumps(), 0);
    BambuDump dump;
    QCOMPARE(store.find(u"0A000001"_s, &dump), osc::bambu::Found::None);
    qputenv("OMNISPOOL_BAMBU_DUMPS", m_pack.toUtf8());
    QVERIFY(BambuDumpStore::collectionFile().path.isEmpty());
    qunsetenv("OMNISPOOL_BAMBU_DUMPS");
}

// Program data against an update
void TestBambuDumpStore::newerCollectionWins()
{
    QStandardPaths::setTestModeEnabled(true);
    const QString folder = QDir::currentPath();
    const auto back = qScopeGuard([&folder] {
        QStandardPaths::setTestModeEnabled(false);
        QDir::setCurrent(folder);
    });
    QVERIFY(QDir::setCurrent(m_tmp.path())); // its data/ is the program's
    const QString program = u"data/bambu_dumps.bin"_s, update = datafiles::updatePath(osc::database::Kind::Bambu);
    QVERIFY(!update.isEmpty() && QFileInfo(update) != QFileInfo(program));
    const auto used = [] { return BambuDumpStore::collectionFile(); };
    QFile::remove(update);
    QCOMPARE(used().path, program);
    QVERIFY(bambupack::write(update, {m_dumps.first()}, "2026-01-02T03:04:06Z")); // a second newer
    QCOMPARE(used().path, update);
    QCOMPARE(used().date, u"2026-01-02T03:04:06Z"_s);
    BambuDumpStore store;
    QVERIFY(store.load());
    QCOMPARE(store.uids(u"PLA"_s, u"PLA Basic / Black"_s), QStringList{u"0A000001"_s});
    // As old, older or damaged: the program's
    QVERIFY(bambupack::write(update, {m_dumps.first()}));
    QCOMPARE(used().path, program);
    QVERIFY(bambupack::write(update, {m_dumps.first()}, "2001-01-01T00:00:00Z"));
    QCOMPARE(used().path, program);
    QFile f(update);
    QVERIFY(f.open(QIODevice::WriteOnly) && f.write("OSBAMBU12099-01-01T00:00:00Z") > 0);
    f.close();
    QCOMPARE(used().path, program);
    // No program data at all
    QVERIFY(QFile::remove(program) && QFile::remove(update));
    QVERIFY(used().path.isEmpty());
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

void TestBambuDumpStore::savesScanUnderCollectionKey()
{
    BambuDumpStore store(m_pack, m_scanDir);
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

    BambuDumpStore reloaded(m_pack, m_scanDir);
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
    BambuDumpStore store(m_pack, m_scanDir);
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
    m_dumps[2] = {u"PLA"_s, u"PLA Basic / Charcoal"_s, u"0A000006"_s, data("PLA", "PLA Basic", "000000FF", variant)};
    QVERIFY(bambupack::write(m_pack, m_dumps));
    BambuDumpStore store(m_pack, m_scanDir);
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
    // Listed, but not in the file
    QVERIFY(bambupack::write(m_pack, {{u"PLA"_s, u"PLA Basic / Black"_s, u"0A000009"_s, {}},
                                      {u"PLA"_s, u"PLA Basic / Gray"_s, u"MISSING"_s, {}}}));
    BambuDumpStore store(m_pack, m_scanDir);
    QVERIFY(store.load());
    QVERIFY(store.saveScan(BambuDump::fromJsonBlocks(u"C0FFEE08"_s,
                                                     blocks("PLA", "PLA Basic", "000000FF"))));
    QCOMPARE(store.uids(u"PLA"_s, u"PLA Basic / #000000FF"_s), QStringList{u"C0FFEE08"_s});
}

void TestBambuDumpStore::doesNotRegisterTwice()
{
    BambuDumpStore store(m_pack, m_scanDir);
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
    BambuDumpStore store(m_pack, m_scanDir);
    store.load();
    QVERIFY(store.saveScan(BambuDump::fromJsonBlocks(u"C0FFEE02"_s,
                                                     blocks("", "PLA Basic", "000000FF"))));
    QCOMPARE(store.totalDumps(), 3);
}

void TestBambuDumpStore::scanWithoutNameUsesPlaceholder()
{
    BambuDumpStore store(m_pack, m_scanDir);
    store.load();
    QVERIFY(store.saveScan(BambuDump::fromJsonBlocks(u"C0FFEE03"_s,
                                                     blocks("PETG", "", "11223344"))));
    QCOMPARE(store.variants(u"PETG"_s), QStringList{u"(unknown) / #11223344"_s});
}

void TestBambuDumpStore::rejectsInvalidScan()
{
    BambuDumpStore store(m_pack, m_scanDir);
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
    BambuDumpStore store(QStringLiteral(OMNISPOOL_SOURCE_DATA "/bambu_dumps.bin"), QString());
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
                    QVERIFY2(dump.data.mid(at, 6) == keys.at(sector) && dump.data.mid(at + 10, 6) == keysB.at(sector),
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
    m_dumps << bambupack::Dump{u"PLA"_s, u"PLA Basic / Black"_s, u"000AF845"_s, data("PLA", "PLA Basic", "000000FF")};
    QVERIFY(bambupack::write(m_pack, m_dumps));
    const BambuDump dump = BambuDumpStore(m_pack, m_scanDir).readDump(u"000AF845"_s);
    QVERIFY(dump.isValid());
    QCOMPARE(dump.data.mid(3 * 16, 6), QByteArray::fromHex("5CD3F9B4DAC7"));
    QCOMPARE(dump.data.mid(63 * 16, 6), QByteArray::fromHex("9F97F53CE15D"));
}

void TestBambuDumpStore::scansStayOutOfCollection()
{
    const QByteArray pack = fileBytes(m_pack);
    BambuDumpStore store(m_pack, m_scanDir);
    store.load();
    QVERIFY(store.saveScan(BambuDump::fromJsonBlocks(u"C0FFEE01"_s,
                                                     blocks("PLA", "PLA Basic", "000000FF"))));
    QCOMPARE(fileBytes(m_pack), pack);
    QCOMPARE(QFileInfo(m_pack).dir().entryList(QDir::Files), QStringList{u"bambu_dumps.bin"_s});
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

// Build copy or update replaces the collection
void TestBambuDumpStore::scansSurviveNewCollection()
{
    BambuDumpStore store(m_pack, m_scanDir);
    store.load();
    QVERIFY(store.saveScan(BambuDump::fromJsonBlocks(u"C0FFEE01"_s,
                                                     blocks("PLA", "PLA Basic", "000000FF"))));
    QVERIFY(store.saveScan(BambuDump::fromJsonBlocks(u"C0FFEE03"_s,
                                                     blocks("PETG", "", "11223344"))));
    QVERIFY(bambupack::write(m_pack, {m_dumps.at(1)}));
    BambuDumpStore reloaded(m_pack, m_scanDir);
    QVERIFY(reloaded.load());
    QCOMPARE(reloaded.uids(u"PLA"_s, u"PLA Basic / Black"_s),
             (QStringList{u"0A000002"_s, u"C0FFEE01"_s}));
    QCOMPARE(reloaded.variants(u"PETG"_s), QStringList{u"(unknown) / #11223344"_s});
    QCOMPARE(reloaded.totalDumps(), 3);
    QVERIFY(reloaded.readDump(u"C0FFEE01"_s).isValid());
    // Without load, as the tag analysis does
    QVERIFY(BambuDumpStore(m_pack, m_scanDir).readDump(u"C0FFEE03"_s).isValid());
}

void TestBambuDumpStore::collectionLeavesScansAlone()
{
    // Whatever an entry says, loading writes nothing
    m_dumps << bambupack::Dump{u"PLA"_s, u"PLA Basic / Black"_s, u"../C0FFEE0A"_s, {}};
    QVERIFY(bambupack::write(m_pack, m_dumps));
    const QByteArray old = fileBytes(m_pack);
    BambuDumpStore store(m_pack, m_scanDir);
    QVERIFY(store.load());
    QCOMPARE(store.totalDumps(), 4);
    QVERIFY(!store.readDump(u"../C0FFEE0A"_s).isValid()); // listed, never read
    QVERIFY(!QDir(m_scanDir).exists());
    QVERIFY(!old.isEmpty());
    QCOMPARE(fileBytes(m_pack), old);
}

void TestBambuDumpStore::brokenScanIndexIgnored()
{
    QVERIFY(QDir().mkpath(m_scanDir));
    QFile f(QDir(m_scanDir).filePath(u"index.json"_s));
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("{\"meta\":");
    f.close();
    BambuDumpStore store(m_pack, m_scanDir);
    QVERIFY(store.load());
    QCOMPARE(store.totalDumps(), 3);
    // The next scan writes a valid index
    QVERIFY(store.saveScan(BambuDump::fromJsonBlocks(u"C0FFEE01"_s,
                                                     blocks("PLA", "PLA Basic", "000000FF"))));
    BambuDumpStore reloaded(m_pack, m_scanDir);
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
    BambuDumpStore store(m_pack, m_scanDir);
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
        BambuDumpStore first(m_pack, m_scanDir);
        QVERIFY(first.saveScan(BambuDump::fromJsonBlocks(u"ABCD0002"_s, blocks("ABS", "ABS", "00FF00FF"))));
    }
    writeJson(path(u"ABCD0003"_s), scanOf(u"ABCD0003"_s, blocks("PETG", "PETG HF", "FF0000FF")));
    const QByteArray index = fileBytes(path(u"index"_s));
    BambuDumpStore store(m_pack, m_scanDir);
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
    BambuDumpStore again(m_pack, m_scanDir);
    again.load();
    QCOMPARE(again.totalDumps(), store.totalDumps());
    QCOMPARE(again.uids(u"PETG"_s, u"PETG HF / #FF0000FF"_s), both);

    // A damaged index: the files are still found
    QFile damaged(path(u"index"_s));
    QVERIFY(damaged.open(QIODevice::WriteOnly) && damaged.write("{") == 1);
    damaged.close();
    BambuDumpStore third(m_pack, m_scanDir);
    third.load();
    QCOMPARE(third.uids(u"PETG"_s, u"PETG HF / #FF0000FF"_s), both);
    QCOMPARE(fileBytes(path(u"index"_s)), QByteArray("{"));
}

void TestBambuDumpStore::badLooseScansSkipped()
{
    BambuDumpStore none(m_pack, m_scanDir);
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
    BambuDumpStore store(m_pack, m_scanDir);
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
    BambuDumpStore store(dir.filePath(u"a/b/dumps.bin"_s), scans);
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
    BambuDumpStore store(m_pack, m_scanDir);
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
    QTemporaryDir tmp;
    // As real dumps: BCC, SAK, ATQA, access bits
    const auto dumpOf = [](const QString &uid, char bcc = 0) {
        const QByteArray id = QByteArray::fromHex(uid.toLatin1());
        QByteArray all = data("PLA", "PLA Basic", "000000FF");
        all.replace(0, 8, id + char(id[0] ^ id[1] ^ id[2] ^ id[3] ^ bcc) + QByteArray::fromHex("080400"));
        for (int sector = 0; sector < 16; ++sector)
            all.replace((sector * 4 + 3) * 16, 16, QByteArray::fromHex("00000000000087878769000000000000"));
        return bambupack::Dump{u"PLA"_s, u"Red"_s, uid, all};
    };
    const auto index = [&](const QList<bambupack::Dump> &dumps) {
        const QString path = tmp.filePath(u"bambu_dumps.bin"_s);
        if (!bambupack::write(path, dumps))
            qFatal("collection not written");
        BambuDumpStore store(path, QString());
        store.load();
        return store;
    };
    const QString one = u"C0FFEE01"_s, two = u"C0FFEE02"_s, bad = u"C0FFEE03"_s;
    const bambupack::Dump missing{u"PLA"_s, u"Red"_s, u"C0FFEE09"_s, {}};
    BambuDumpStore store = index({dumpOf(one), dumpOf(two)});
    QCOMPARE(store.pickRandom(u"PLA"_s, u"Blue"_s).code, u"not_found"_s);
    for (int i = 0; i < 20; ++i) {
        const BambuDumpStore::Pick pick = store.pickRandom(u"PLA"_s, u"Red"_s, i % 2 ? one : two);
        QVERIFY(pick.code.isEmpty());
        QCOMPARE(pick.dump.uid, i % 2 ? two : one);
        QCOMPARE(pick.message, u"Randomly chosen dump: UID %1 (PLA / Red, %2 of 2)"_s.arg(pick.dump.uid).arg(i % 2 ? 2 : 1));
    }
    // Skips what cannot be cloned or read
    store = index({dumpOf(bad, 1), dumpOf(one), missing});
    for (int i = 0; i < 20; ++i)
        QCOMPARE(store.pickRandom(u"PLA"_s, u"Red"_s).dump.uid, one);
    // Only such: the clone tells why
    store = index({dumpOf(bad, 1)});
    QVERIFY(store.pickRandom(u"PLA"_s, u"Red"_s).code.isEmpty());
    QCOMPARE(store.pickRandom(u"PLA"_s, u"Red"_s).dump.uid, bad);
    store = index({missing});
    const BambuDumpStore::Pick none = store.pickRandom(u"PLA"_s, u"Red"_s);
    QCOMPARE(none.code, u"failed"_s);
    QCOMPARE(none.message, u"Bambu dump could not be loaded: C0FFEE09"_s);
}

void TestBambuDumpStore::noScanFolderNoSave()
{
    BambuDumpStore store(m_pack, QString());
    QVERIFY(store.load());
    QVERIFY(!store.saveScan(BambuDump::fromJsonBlocks(u"C0FFEE01"_s,
                                                      blocks("PLA", "PLA Basic", "000000FF"))));
    QCOMPARE(store.totalDumps(), 3);
    QCOMPARE(QFileInfo(m_pack).dir().entryList(QDir::Files), QStringList{u"bambu_dumps.bin"_s});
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

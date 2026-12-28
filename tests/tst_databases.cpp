#include "bambupack.h"
#include "core/bambudumpstore.h"
#include "core/databases.h"
#include "core/databasesender.h"
#include "core/databaseupdate.h"
#include "core/filamentdb.h"
#include "core/openspool.h"
#include "core/processtracker.h"
#include "core/readerconnection.h"
#include "core/tigertagdb.h"
#include "fakefiles.h"
#include "fakefwreader.h"

#include <QDirIterator>
#include <QRandomGenerator>
#include <QScopeGuard>
#include <QSettings>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using Kind = osc::database::Kind;

namespace {

const QList<Kind> All(std::begin(osc::database::Kinds), std::end(osc::database::Kinds));

QByteArray contents(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

void write(const QString &path, const QByteArray &data)
{
    QFile f(path);
    if (!QDir().mkpath(QFileInfo(path).absolutePath()) || !f.open(QIODevice::WriteOnly) || f.write(data) != data.size())
        qFatal("not written: %s", qPrintable(path));
}

// filament_db.json with one color
QByteArray filaments(const QByteArray &date, const QByteArray &brand)
{
    return R"({"source":"Test","updated":")" + date + R"(","manufacturers":[{"name":")" + brand
           + R"(","materials":["PLA"],"colors":[{"name":"Red","material":"PLA","hex":"FF0000"}]}]})";
}

QByteArray dumps(const QByteArray &date, const QString &uid)
{
    QByteArray data(1024, '\0');
    data.replace(2 * 16, 3, "PLA");
    return bambupack::build({{u"PLA"_s, u"PLA Basic / Black"_s, uid, data}}, date);
}

// Reader behind a connection, greeted and free
struct Link
{
    explicit Link(FakeDataCard *card = nullptr)
    {
        reader.card = card;
        connection.attachDevice(&device);
        greet();
        if (!QTest::qWaitFor([this] { return !connection.isBusy(); }))
            qFatal("reader stays busy");
    }
    void greet() { device.feed(QJsonDocument(reader.identity("ready")).toJson(QJsonDocument::Compact) + '\n'); }

    FakeFwReader reader;
    ReaderDevice device{&reader};
    ReaderConnection connection;
};

// Its protected parts
class Transfer : public DatabaseTransfer
{
public:
    void cancel() override {}
    using DatabaseTransfer::begin;
    using DatabaseTransfer::beginPart;
    using DatabaseTransfer::setProgress;
};

} // namespace

class TestDatabases : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void newerFileWins_data();
    void newerFileWins();
    void filamentValues();
    void nothingThere();
    void updatesAll();
    void updateFails_data();
    void updateFails();
    void updateGoesOn();
    void updateNotSaved();
    void updateCancelled();
    void packedIndex();
    void progressTexts();
    void sendsNewer();
    void sendFails_data();
    void sendFails();
    void sendRepeats_data();
    void sendRepeats();
    void sendUnplugged();
    void sendCancelled();
    void sendRefused();

private:
    QString path(const QString &name) const { return m_dir->filePath(name); }
    // Old data of every type
    void writeOld();

    QTemporaryDir m_settings;
    std::unique_ptr<QTemporaryDir> m_dir;
};

void TestDatabases::initTestCase()
{
    QVERIFY(m_settings.isValid());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settings.path());
    QCoreApplication::setOrganizationName(u"OmniSpoolTest"_s);
    QCoreApplication::setApplicationName(u"Databases"_s);
    QSettings().setValue(u"ui/language"_s, u"en"_s);
}

void TestDatabases::init()
{
    m_dir = std::make_unique<QTemporaryDir>();
    qputenv("OMNISPOOL_FILAMENT_DB", path(u"filament_db.json"_s).toUtf8());
    qputenv("OMNISPOOL_OPENPRINTTAG_DB", path(u"openprinttag_db.json"_s).toUtf8());
    qputenv("OMNISPOOL_BAMBU_DUMPS", path(u"bambu_dumps.bin"_s).toUtf8());
    qputenv("OMNISPOOL_TIGERTAG_DIR", path(u"tigertag"_s).toUtf8());
    qputenv("OMNISPOOL_TIGERTAG_DATA", path(u"none"_s).toUtf8());
    qputenv("OMNISPOOL_TIGERTAG_URL", "http://127.0.0.1:9/"); // never the real source
    qputenv("OMNISPOOL_DATA_URL", "http://127.0.0.1:9/");
}

void TestDatabases::writeOld()
{
    write(path(u"filament_db.json"_s), filaments("2026-11-18", "Old"));
    write(path(u"openprinttag_db.json"_s), filaments("2026-12-07T11:08:22Z", "Older"));
    write(path(u"bambu_dumps.bin"_s), dumps("2026-12-04T14:42:53Z", u"0A000001"_s));
    const QDir expected(QStringLiteral(TIGERTAG_VECTORS "/expected"));
    for (const QString &name : expected.entryList(QDir::Files))
        write(path(u"tigertag/"_s + name), contents(expected.filePath(name)));
}

void TestDatabases::newerFileWins_data()
{
    QTest::addColumn<QByteArray>("update"); // its date
    QTest::addColumn<bool>("wins");
    QTest::newRow("a second newer") << QByteArray("2026-12-07T11:08:23Z") << true;
    QTest::newRow("the same") << QByteArray("2026-12-07T11:08:22Z") << false;
    QTest::newRow("a second older") << QByteArray("2026-12-07T11:08:21Z") << false;
    QTest::newRow("only a newer day") << QByteArray("2026-12-08") << true;
    QTest::newRow("only the same day") << QByteArray("2026-12-07") << false;
    QTest::newRow("no date") << QByteArray() << false;
    QTest::newRow("not a date") << QByteArray("tomorrow") << false;
}

// Program data against an update
void TestDatabases::newerFileWins()
{
    QFETCH(QByteArray, update);
    QFETCH(bool, wins);
    for (const char *name : {"OMNISPOOL_FILAMENT_DB", "OMNISPOOL_OPENPRINTTAG_DB"})
        qputenv(name, QByteArray());
    QStandardPaths::setTestModeEnabled(true);
    const QString folder = QDir::currentPath();
    const auto back = qScopeGuard([&folder] {
        QStandardPaths::setTestModeEnabled(false);
        QDir::setCurrent(folder);
    });
    QVERIFY(QDir::setCurrent(m_dir->path())); // its data/ is the program's
    for (const Kind kind : {Kind::OpenSpool, Kind::OpenPrintTag}) {
        const QString shipped = u"data/"_s + QLatin1StringView(osc::database::fileName(kind)), own = datafiles::updatePath(kind);
        QVERIFY(!QFile::exists(QCoreApplication::applicationDirPath() + u'/' + shipped));
        const auto clean = qScopeGuard([&own] { QFile::remove(own); });
        write(shipped, filaments("2026-12-07T11:08:22Z", "Program"));
        write(own, filaments(update, "Update"));
        FilamentDb db(kind);
        QSignalSpy loaded(&db, &FilamentDb::loaded);
        QVERIFY(db.load());
        QCOMPARE(loaded.size(), 1);
        QCOMPARE(db.manufacturers().size(), 1);
        QCOMPARE(db.manufacturers().first().name, wins ? u"Update"_s : u"Program"_s);
        QCOMPARE(db.file().path, wins ? own : shipped);
        QCOMPARE(db.date(), wins ? QString::fromLatin1(update).left(10) : u"2026-12-07"_s);
        // Damaged: the other one
        write(own, filaments("2099-01-01T00:00:00Z", "Update").chopped(3));
        QVERIFY(db.load());
        QCOMPARE(db.manufacturers().first().name, u"Program"_s);
        write(shipped, "");
        write(own, filaments("2026-01-01", "Update"));
        QVERIFY(db.load());
        QCOMPARE(db.date(), u"2026-01-01"_s);
        // Both unusable: the loaded one stays
        write(own, R"({"updated":"2026-12-09","manufacturers":[]})");
        QVERIFY(!db.load());
        QCOMPARE(db.manufacturers().first().name, u"Update"_s);
        QVERIFY(!FilamentDb(kind).load());
    }
}

void TestDatabases::filamentValues()
{
    write(path(u"filament_db.json"_s), R"({"updated":"2026-12-07T11:08:22Z","manufacturers":[{"name":"Acme",
        "materials":["PLA+MATTE","PLA+GLOSS","asa"],"colors":[
        {"name":"Red","material":"asa","hex":"FF0000","temp":[200,220],"bed_temp":[55,65],"density":1.24,
         "weights":[250,1000],"diameters":[1.75,2.85],"spool_weights":{"250":90,"1000":168.7}},
        {"name":"Plain","material":"asa","hex":""},
        {"name":"Clear","material":"asa","hex":"FEFEFFCC","temp":[200]}]}]})");
    FilamentDb db;
    QVERIFY(db.load());
    QCOMPARE(db.productCount(), 3);
    const ColorEntry *red = db.find(u"acme"_s, u"ASA"_s, u"Red"_s);
    QVERIFY(red);
    QCOMPARE(red->minTemp, 200);
    QCOMPARE(red->maxTemp, 220);
    QCOMPARE(red->minBed, 55);
    QCOMPARE(red->maxBed, 65);
    QCOMPARE(red->density, 1.24);
    QCOMPARE(red->weights, (QList<int>{250, 1000}));
    QCOMPARE(red->diameters, (QList<double>{1.75, 2.85}));
    QCOMPARE(red->spoolWeights, (QMap<int, double>{{250, 90}, {1000, 168.7}}));
    const ColorEntry *plain = db.find(u"Acme"_s, u"asa"_s, u"Plain"_s);
    QVERIFY(plain && plain->rgb().isEmpty() && plain->minTemp == 0 && plain->density == 0 && plain->weights.isEmpty());
    const ColorEntry *clear = db.find(u"Acme"_s, u"asa"_s, u"Clear"_s);
    QVERIFY(clear && clear->rgb().isEmpty() && clear->minTemp == 0);
    // Order of the file: the usual material first
    QCOMPARE(db.materialsOf(u"Acme"_s), (QStringList{u"PLA+MATTE"_s, u"PLA+GLOSS"_s, u"asa"_s}));
    QCOMPARE(openspool::materialForType(u"PLA"_s, db.materialsOf(u"Acme"_s)), u"PLA+MATTE"_s);
}

void TestDatabases::nothingThere()
{
    Databases all;
    QSignalSpy loaded(&all, &Databases::loaded);
    all.load();
    QCOMPARE(loaded.size(), 4);
    for (const Kind kind : All) {
        QVERIFY(all.date(kind).isEmpty());
        QVERIFY(all.file(kind).path.isEmpty());
    }
    QCOMPARE(Databases::titles(All), u"OpenSpool, OpenPrintTag, TigerTag, Bambu Lab"_s);
    writeOld();
    all.load();
    QCOMPARE(all.date(Kind::OpenSpool), u"2026-11-18"_s);
    QCOMPARE(all.date(Kind::OpenPrintTag), u"2026-12-07"_s);
    QCOMPARE(all.date(Kind::TigerTag), u"2026-01-02"_s);
    QCOMPARE(all.date(Kind::Bambu), u"2026-12-04"_s);
    QCOMPARE(all.openPrintTag()->manufacturers().first().name, u"Older"_s);
}

void TestDatabases::updatesAll()
{
    writeOld();
    FakeFiles tiger;
    const QDir source(QStringLiteral(TIGERTAG_VECTORS "/source/database"));
    for (QDirIterator it(source.path(), QDir::Files, QDirIterator::Subdirectories); it.hasNext();) {
        const QString file = it.next();
        tiger.files.insert(source.relativeFilePath(file), contents(file));
    }
    qputenv("OMNISPOOL_TIGERTAG_URL", tiger.url().toUtf8());
    FakeDataBranch web;
    const QByteArray spool = filaments("2026-12-08T01:02:03Z", "New"), print = filaments("2026-12-07T11:08:22Z", "Newer"),
                     bambu = dumps("2026-12-04T14:42:54Z", u"0A000002"_s);
    web.put(u"openspool"_s, "2026-12-08T01:02:03Z", spool);
    web.put(u"openprinttag"_s, "2026-12-07T11:08:22Z", print); // the same date
    web.put(u"bambu"_s, "2026-12-04T14:42:54Z", bambu);
    Databases all;
    all.load();
    DatabaseUpdate update(&all);
    update.setSource(web.url(), 5000);
    QSignalSpy finished(&update, &DatabaseTransfer::finished), log(&update, &DatabaseTransfer::logMessage),
        loaded(&all, &Databases::loaded);
    qint64 done = 0, total = 0;
    QStringList texts;
    connect(&update, &DatabaseTransfer::progress, &update, [&](qint64 d, qint64 t) {
        QVERIFY(d <= t && (d >= done || t != total || d == 0));
        done = d;
        total = t;
        texts << update.progressText();
    });
    update.start(All);
    QVERIFY(update.isRunning());
    update.start(All); // not twice
    QVERIFY(finished.wait(10000));
    QVERIFY2(finished.first().first().toBool(), qPrintable(update.result().message));
    QVERIFY(!update.isRunning());
    QCOMPARE(update.result().changed, (QList<Kind>{Kind::OpenSpool, Kind::Bambu}));
    QCOMPARE(loaded.size(), 2);
    QCOMPARE(contents(path(u"filament_db.json"_s)), spool);
    QCOMPARE(contents(path(u"bambu_dumps.bin"_s)), bambu);
    QCOMPARE(all.openSpool()->manufacturers().first().name, u"New"_s);
    QCOMPARE(all.openPrintTag()->manufacturers().first().name, u"Older"_s); // not fetched
    QCOMPARE(all.date(Kind::Bambu), u"2026-12-04"_s);
    QCOMPARE(BambuDumpStore().readDump(u"0A000002"_s).uid, u"0A000002"_s);
    QCOMPARE(web.requests.count(u"openprinttag-0a1b.z"_s), 0);
    QCOMPARE(tiger.requests, QStringList{u"manifest.json"_s});
    QCOMPARE(log.size(), 4);
    QCOMPARE(log.at(0).first().toString(), u"OpenSpool data updated, as of 2026-12-08."_s);
    QCOMPARE(log.at(1).first().toString(), u"The OpenPrintTag data is up to date, as of 2026-12-07."_s);
    QVERIFY(log.at(2).first().toString().startsWith(u"The TigerTag data is up to date"_s));
    QVERIFY(texts.contains(u"OpenSpool ..."_s) && texts.contains(u"TigerTag ..."_s));
    QCOMPARE(QDir(m_dir->path()).entryList(QDir::Files).size(), 3); // no leftovers

    // Nothing left to do
    finished.clear();
    web.requests.clear();
    update.start(All);
    QVERIFY(finished.wait(10000));
    QVERIFY(finished.first().first().toBool() && update.result().changed.isEmpty());
    QCOMPARE(web.requests, QStringList(3, u"index.json"_s));
    // TigerTag alone, from nothing
    QVERIFY(QDir(path(u"tigertag"_s)).removeRecursively());
    all.load();
    finished.clear();
    done = total = 0;
    update.start({Kind::TigerTag});
    QVERIFY(finished.wait(10000));
    QCOMPARE(update.result().changed, QList<Kind>{Kind::TigerTag});
    QVERIFY(total > 0 && done == total);
    QCOMPARE(all.date(Kind::TigerTag), u"2026-01-02"_s);
}

void TestDatabases::updateFails_data()
{
    using Change = std::function<void(FakeDataBranch *)>;
    QTest::addColumn<Change>("change");
    QTest::addColumn<QString>("code");
    const QString file = u"bambu-0a1b.z"_s;
    const auto field = [](const char *key, const QJsonValue &value) {
        return Change([=](FakeDataBranch *w) { w->change(u"bambu"_s, QString::fromLatin1(key), value); });
    };
    QTest::newRow("status 500") << Change([](FakeDataBranch *w) { w->status = 500; }) << u"http"_s;
    QTest::newRow("error page without end") << Change([](FakeDataBranch *w) { w->endless = true; }) << u"http"_s;
    QTest::newRow("no index") << Change([](FakeDataBranch *w) { w->files.remove(u"index.json"_s); }) << u"http"_s;
    QTest::newRow("no file") << Change([=](FakeDataBranch *w) { w->files.remove(file); }) << u"http"_s;
    QTest::newRow("no server") << Change([](FakeDataBranch *w) { w->close(); }) << u"network"_s;
    QTest::newRow("silent") << Change([](FakeDataBranch *w) { w->silent = true; }) << u"timeout"_s;
    QTest::newRow("silent file") << Change([=](FakeDataBranch *w) { w->mute = file; }) << u"timeout"_s;
    QTest::newRow("breaks off") << Change([=](FakeDataBranch *w) { w->cut = file; }) << u"network"_s;
    QTest::newRow("index no JSON") << Change([](FakeDataBranch *w) { w->files[u"index.json"_s] = "<html>"; }) << u"bad_reply"_s;
    QTest::newRow("index too long") << Change([](FakeDataBranch *w) { w->files[u"index.json"_s] += QByteArray(100000, ' '); }) << u"bad_reply"_s;
    QTest::newRow("not listed") << Change([](FakeDataBranch *w) { w->files[u"index.json"_s].replace("bambu\"", "other\""); }) << u"bad_reply"_s;
    QTest::newRow("path as name") << field("file", u"../bambu.z"_s) << u"bad_reply"_s;
    QTest::newRow("other hash") << field("sha256", QString(64, u'0')) << u"bad_reply"_s;
    QTest::newRow("other size") << field("size", 1234) << u"bad_reply"_s;
    QTest::newRow("packed too small") << field("packed", 10) << u"bad_reply"_s;
    QTest::newRow("too large") << field("size", 1000000000) << u"bad_reply"_s;
    QTest::newRow("no zlib") << Change([=](FakeDataBranch *w) { w->files[file].fill('x'); }) << u"bad_reply"_s;
    QTest::newRow("damaged zlib") << Change([=](FakeDataBranch *w) {
        QByteArray &data = w->files[file];
        data[data.size() / 2] = char(data[data.size() / 2] ^ 0x55);
    }) << u"bad_reply"_s;
    QTest::newRow("empty file") << Change([=](FakeDataBranch *w) { w->files[file].clear(); }) << u"bad_reply"_s;
    QTest::newRow("longer file") << Change([=](FakeDataBranch *w) { w->files[file] += QByteArray(5000, 'x'); }) << u"bad_reply"_s;
}

// The old file stays
void TestDatabases::updateFails()
{
    QFETCH(std::function<void(FakeDataBranch *)>, change);
    QFETCH(QString, code);
    writeOld();
    const QByteArray old = contents(path(u"bambu_dumps.bin"_s));
    FakeDataBranch web;
    web.put(u"bambu"_s, "2026-12-05T00:00:00Z", dumps("2026-12-05T00:00:00Z", u"0A000002"_s));
    change(&web);
    Databases all;
    all.load();
    DatabaseUpdate update(&all);
    update.setSource(web.url(), 500);
    QSignalSpy finished(&update, &DatabaseTransfer::finished);
    update.start({Kind::Bambu});
    QVERIFY(finished.wait(10000));
    QCOMPARE(finished.size(), 1);
    QVERIFY(!finished.first().first().toBool());
    QCOMPARE(update.result().code, code);
    QVERIFY(!update.result().message.isEmpty());
    QVERIFY(update.result().changed.isEmpty());
    QCOMPARE(contents(path(u"bambu_dumps.bin"_s)), old);
    QCOMPARE(QDir(m_dir->path()).entryList(QDir::Files).size(), 3);
    QCOMPARE(all.date(Kind::Bambu), u"2026-12-04"_s);
}

void TestDatabases::updateGoesOn()
{
    FakeDataBranch web;
    web.put(u"openspool"_s, "2026-12-08T01:02:03Z", filaments("2026-12-08T01:02:03Z", "New"));
    web.put(u"openprinttag"_s, "2026-12-08T01:02:03Z", filaments("2026-12-08T01:02:03Z", "Newer"));
    web.change(u"openspool"_s, u"sha256"_s, QString(64, u'0'));
    Databases all;
    all.load();
    DatabaseUpdate update(&all);
    update.setSource(web.url(), 5000);
    QSignalSpy finished(&update, &DatabaseTransfer::finished);
    // One is damaged: the next one still comes
    update.start({Kind::OpenSpool, Kind::OpenPrintTag});
    QVERIFY(finished.wait(10000));
    QCOMPARE(update.result().code, u"bad_reply"_s);
    QVERIFY(update.result().message.startsWith(u"OpenSpool: "_s));
    QCOMPARE(update.result().changed, QList<Kind>{Kind::OpenPrintTag});
    // No connection: not asked four times
    web.close();
    finished.clear();
    QSignalSpy log(&update, &DatabaseTransfer::logMessage);
    update.start(All);
    QVERIFY(finished.wait(10000));
    QCOMPARE(update.result().code, u"network"_s);
    QVERIFY(update.result().message.startsWith(u"OpenSpool: "_s) && log.isEmpty());
}

void TestDatabases::updateNotSaved()
{
    FakeDataBranch web;
    web.put(u"openspool"_s, "2026-12-08T01:02:03Z", filaments("2026-12-08T01:02:03Z", "New"));
    // A file where the folder should be
    write(path(u"file"_s), "x");
    qputenv("OMNISPOOL_FILAMENT_DB", path(u"file/filament_db.json"_s).toUtf8());
    Databases all;
    all.load();
    DatabaseUpdate update(&all);
    update.setSource(web.url(), 5000);
    QSignalSpy finished(&update, &DatabaseTransfer::finished);
    update.start({Kind::OpenSpool});
    QVERIFY(finished.wait(10000));
    QCOMPARE(update.result().code, u"save_failed"_s);
    QCOMPARE(web.requests, QStringList{u"index.json"_s});
}

void TestDatabases::updateCancelled()
{
    writeOld();
    FakeDataBranch web;
    web.put(u"openspool"_s, "2026-12-08T01:02:03Z", filaments("2026-12-08T01:02:03Z", "New"));
    web.put(u"bambu"_s, "2026-12-08T01:02:03Z", dumps("2026-12-08T01:02:03Z", u"0A000002"_s));
    web.mute = u"bambu-0a1b.z"_s;
    FakeFiles tiger;
    tiger.silent = true;
    qputenv("OMNISPOOL_TIGERTAG_URL", tiger.url().toUtf8());
    Databases all;
    all.load();
    DatabaseUpdate update(&all);
    update.setSource(web.url(), 60000);
    QSignalSpy finished(&update, &DatabaseTransfer::finished);
    update.cancel(); // nothing runs
    QVERIFY(finished.isEmpty());
    // In the file, after a whole one
    update.start({Kind::OpenSpool, Kind::Bambu, Kind::OpenPrintTag});
    QTRY_VERIFY(web.requests.contains(web.mute));
    update.cancel();
    QCOMPARE(finished.size(), 1);
    QVERIFY(!finished.first().first().toBool());
    QCOMPARE(update.result().code, u"cancelled"_s);
    QCOMPARE(update.result().changed, QList<Kind>{Kind::OpenSpool});
    QCOMPARE(QDir(m_dir->path()).entryList(QDir::Files).size(), 3);
    // In the TigerTag source
    update.start({Kind::TigerTag});
    QTRY_VERIFY(!tiger.requests.isEmpty());
    update.cancel();
    QVERIFY(!all.tigerTag()->isUpdating());
    QCOMPARE(finished.size(), 2);
    QTest::qWait(50);
    QCOMPARE(finished.size(), 2);
    // And once more
    web.mute.clear();
    update.start({Kind::Bambu});
    QVERIFY(finished.wait(10000));
    QVERIFY(finished.last().first().toBool());
}

// GitHub sends the index compressed
void TestDatabases::packedIndex()
{
    FakeDataBranch web;
    web.put(u"openspool"_s, "2026-12-08T01:02:03Z", filaments("2026-12-08T01:02:03Z", "New"));
    web.files[u"index.json"_s] = qCompress(web.files[u"index.json"_s]).sliced(4);
    web.headers[u"index.json"_s] = "Content-Encoding: deflate\r\n";
    Databases all;
    all.load();
    DatabaseUpdate update(&all);
    update.setSource(web.url(), 5000);
    QSignalSpy finished(&update, &DatabaseTransfer::finished);
    update.start({Kind::OpenSpool});
    QVERIFY(finished.wait(10000));
    QVERIFY2(finished.first().first().toBool(), qPrintable(update.result().message));
    QCOMPARE(all.date(Kind::OpenSpool), u"2026-12-08"_s);
}

void TestDatabases::progressTexts()
{
    Transfer t;
    t.begin();
    QCOMPARE(t.progressText(), u"Preparing ..."_s);
    t.setProgress(1200000, 5000000);
    QCOMPARE(t.progressText(), u"1.2 of 5.0 MB"_s);
    t.beginPart(u"Bambu Lab"_s);
    QCOMPARE(t.progressText(), u"Bambu Lab ..."_s);
    t.setProgress(0, 3100000);
    QTest::qWait(2100); // earlier it says no time
    t.setProgress(1550000, 3100000);
    QCOMPARE(t.progressText(), u"Bambu Lab: 1.6 of 3.1 MB, about 5 s left"_s);
    // The next one measures anew
    t.beginPart(u"TigerTag"_s);
    t.setProgress(100000, 3100000);
    QCOMPARE(t.progressText(), u"TigerTag: 0.1 of 3.1 MB"_s);
    QSettings().setValue(u"ui/language"_s, u"de"_s);
    const auto back = qScopeGuard([] { QSettings().setValue(u"ui/language"_s, u"en"_s); });
    QVERIFY2(t.progressText().contains(u"0,1"_s), qPrintable(t.progressText()));
}

void TestDatabases::sendsNewer()
{
    writeOld();
    Databases all;
    all.load();
    FakeDataCard card;
    card.files[u"openprinttag_db.json"_s] = filaments("2026-12-07T11:08:22Z", "There");
    card.files[u"bambu_dumps.bin"_s] = dumps("2026-12-04T14:42:52Z", u"0A000009"_s);
    Link link(&card);
    ReaderConnection &connection = link.connection;
    QVERIFY(DatabaseSender::isSupported(connection.readerInfo()));
    DatabaseSender sender(&connection, &all);
    QSignalSpy finished(&sender, &DatabaseTransfer::finished);
    qint64 done = 0, total = 0;
    connect(&sender, &DatabaseTransfer::progress, &sender, [&](qint64 d, qint64 t) {
        QVERIFY(d >= done && d <= t && (total == 0 || t == total));
        done = d;
        total = t;
    });
    QString error;
    QVERIFY2(sender.start(All, &error), qPrintable(error));
    QVERIFY(connection.processes()->isActive());
    QVERIFY(!sender.start(All, &error)); // not twice
    QVERIFY(finished.wait(10000));
    QVERIFY2(finished.first().first().toBool(), qPrintable(sender.result().message));
    QVERIFY(!connection.processes()->isActive());
    QCOMPARE(sender.result().changed, (QList<Kind>{Kind::OpenSpool, Kind::TigerTag, Kind::Bambu}));
    QCOMPARE(card.saved, (QStringList{u"filament_db.json"_s, u"tigertag/1.tsv"_s, u"tigertag/2.tsv"_s,
                                      u"tigertag/index.tsv"_s, u"bambu_dumps.bin"_s}));
    for (const QString &name : std::as_const(card.saved))
        QCOMPARE(card.files.value(name), contents(path(name)));
    QVERIFY(total > 0 && done == total);
    QVERIFY(link.reader.longest <= card.maxLine);
    // All there now
    finished.clear();
    done = total = 0;
    card.saved.clear();
    QVERIFY(sender.start(All, &error));
    QVERIFY(finished.wait(10000));
    QVERIFY(finished.first().first().toBool() && sender.result().changed.isEmpty() && card.saved.isEmpty());
}

void TestDatabases::sendFails_data()
{
    using Change = std::function<void(FakeDataCard *)>;
    QTest::addColumn<Change>("change");
    QTest::addColumn<QString>("code");
    QTest::addColumn<QString>("message");
    QTest::addColumn<int>("stops");
    QTest::newRow("no card") << Change([](FakeDataCard *c) { c->there = false; }) << u"no_storage"_s
                             << u"The display has no usable microSD card."_s << 0;
    QTest::newRow("full") << Change([](FakeDataCard *c) { c->full = true; }) << u"write_failed"_s
                          << u"The microSD card of the display is full or cannot be written."_s << 0;
    QTest::newRow("busy") << Change([](FakeDataCard *c) { c->busy = true; }) << u"busy"_s << QString() << 0;
    QTest::newRow("damaged") << Change([](FakeDataCard *c) { c->damaged = true; }) << u"verify_failed"_s
                             << u"The data arrived damaged. Try again."_s << 0;
    QTest::newRow("short lines") << Change([](FakeDataCard *c) { c->maxLine = 100; }) << u"failed"_s << QString() << 1;
    QTest::newRow("no line length") << Change([](FakeDataCard *c) { c->maxLine = 0; }) << u"failed"_s << QString() << 1;
    QTest::newRow("offset stays") << Change([](FakeDataCard *c) { c->wrongOffset = 0; }) << u"failed"_s << QString() << 1;
    QTest::newRow("offset too far") << Change([](FakeDataCard *c) { c->wrongOffset = 99999999; }) << u"failed"_s << QString() << 1;
    QTest::newRow("only garbage") << Change([](FakeDataCard *c) { c->garbled = {1, 2, 3, 4}; }) << u"failed"_s << QString() << 1;
    QTest::newRow("no answer") << Change([](FakeDataCard *c) { c->lost = {2, 3, 4, 5}; }) << u"failed"_s << QString() << 1;
}

void TestDatabases::sendFails()
{
    QFETCH(std::function<void(FakeDataCard *)>, change);
    QFETCH(QString, code);
    QFETCH(QString, message);
    QFETCH(int, stops);
    // Several blocks, hard to pack
    QByteArray noise(20000, '\0');
    for (char &c : noise)
        c = char('A' + QRandomGenerator::global()->bounded(26));
    write(path(u"filament_db.json"_s), filaments("2026-12-08T01:02:03Z", noise));
    Databases all;
    all.load();
    FakeDataCard card;
    change(&card);
    Link link(&card);
    ReaderConnection &connection = link.connection;
    DatabaseSender sender(&connection, &all);
    sender.setTimeout(100);
    QSignalSpy finished(&sender, &DatabaseTransfer::finished);
    QString error;
    QVERIFY(sender.start(All, &error));
    QVERIFY(finished.wait(10000));
    QCOMPARE(finished.size(), 1);
    QVERIFY(!finished.first().first().toBool());
    QCOMPARE(sender.result().code, code);
    QVERIFY(!sender.result().message.isEmpty());
    if (!message.isEmpty())
        QCOMPARE(sender.result().message, message);
    QVERIFY(sender.result().changed.isEmpty() && card.saved.isEmpty());
    QCOMPARE(card.stops, stops);
    QVERIFY(!connection.processes()->isActive());
}

void TestDatabases::sendRepeats_data()
{
    QTest::addColumn<QList<int>>("lost");
    QTest::addColumn<QList<int>>("garbled");
    QTest::addColumn<QList<int>>("replyLost");
    QTest::addColumn<int>("starts");
    const int last = 8; // of this file, see below
    QTest::newRow("lines lost") << QList<int>{1, 2, 5} << QList<int>{} << QList<int>{} << 1;
    QTest::newRow("lines garbled") << QList<int>{} << QList<int>{2, 3, 4} << QList<int>{} << 1;
    QTest::newRow("reply lost") << QList<int>{} << QList<int>{} << QList<int>{3} << 1;
    // Saved or not: the file goes again
    QTest::newRow("last reply lost") << QList<int>{} << QList<int>{} << QList<int>{last} << 2;
}

void TestDatabases::sendRepeats()
{
    QFETCH(QList<int>, lost);
    QFETCH(QList<int>, garbled);
    QFETCH(QList<int>, replyLost);
    QFETCH(int, starts);
    // 8 blocks: dumps that cannot be packed
    QByteArray noise(1024, '\0');
    QList<bambupack::Dump> list;
    for (int i = 0; i < 15; ++i) {
        for (char &c : noise)
            c = char(QRandomGenerator::global()->bounded(256));
        list << bambupack::Dump{u"PLA"_s, u"A / B"_s, u"0A0000%1"_s.arg(i, 2, 16, u'0').toUpper(), noise};
    }
    QVERIFY(bambupack::write(path(u"bambu_dumps.bin"_s), list));
    Databases all;
    all.load();
    FakeDataCard card;
    card.lost = QSet<int>(lost.begin(), lost.end());
    card.garbled = QSet<int>(garbled.begin(), garbled.end());
    card.replyLost = QSet<int>(replyLost.begin(), replyLost.end());
    Link link(&card);
    ReaderConnection &connection = link.connection;
    DatabaseSender sender(&connection, &all);
    sender.setTimeout(100);
    QSignalSpy finished(&sender, &DatabaseTransfer::finished);
    QString error;
    QVERIFY(sender.start({Kind::Bambu}, &error));
    QVERIFY(finished.wait(10000));
    QVERIFY2(finished.first().first().toBool(), qPrintable(sender.result().message));
    QCOMPARE(card.files.value(u"bambu_dumps.bin"_s), contents(path(u"bambu_dumps.bin"_s)));
    QCOMPARE(card.starts, starts);
    QCOMPARE(sender.result().changed, QList<Kind>{Kind::Bambu});
}

void TestDatabases::sendUnplugged()
{
    writeOld();
    Databases all;
    all.load();
    for (const bool restart : {false, true}) {
        FakeDataCard card;
        Link link(&card);
        ReaderConnection &connection = link.connection;
        DatabaseSender sender(&connection, &all);
        QSignalSpy finished(&sender, &DatabaseTransfer::finished);
        connect(&sender, &DatabaseTransfer::progress, &connection, [&](qint64 done, qint64) {
            if (done == 0)
                return;
            if (restart)
                link.greet();
            else
                connection.close();
        });
        QString error;
        QVERIFY(sender.start(All, &error));
        QTRY_COMPARE(finished.size(), 1);
        QCOMPARE(sender.result().code, u"no_answer"_s);
        QVERIFY(!sender.result().message.isEmpty());
        QVERIFY(!connection.processes()->isActive());
        QVERIFY(!sender.isRunning());
        QTest::qWait(20);
        QCOMPARE(finished.size(), 1);
    }
}

void TestDatabases::sendCancelled()
{
    writeOld();
    Databases all;
    all.load();
    FakeDataCard card;
    Link link(&card);
    ReaderConnection &connection = link.connection;
    DatabaseSender sender(&connection, &all);
    QSignalSpy finished(&sender, &DatabaseTransfer::finished);
    QString error;
    sender.cancel(); // nothing runs
    // At once: nothing was started
    QVERIFY(sender.start(All, &error));
    sender.cancel();
    QVERIFY(finished.wait(10000));
    QCOMPARE(sender.result().code, u"cancelled"_s);
    QCOMPARE(card.starts + card.stops, 0);
    // After the first whole file
    connect(&sender, &DatabaseTransfer::progress, &sender, [&](qint64 done, qint64) {
        if (done > 0)
            sender.cancel();
    });
    finished.clear();
    QVERIFY(sender.start(All, &error));
    QVERIFY(finished.wait(10000));
    QCOMPARE(sender.result().code, u"cancelled"_s);
    QCOMPARE(sender.result().changed, QList<Kind>{Kind::OpenSpool});
    QCOMPARE(card.saved, QStringList{u"filament_db.json"_s});
    // The reader is free again
    QVERIFY(connection.blockedMessage(true).isEmpty());
}

void TestDatabases::sendRefused()
{
    Databases all;
    all.load();
    Link link; // no display
    DatabaseSender sender(&link.connection, &all);
    QSignalSpy finished(&sender, &DatabaseTransfer::finished);
    QString error;
    QVERIFY(!sender.start(All, &error));
    QCOMPARE(error, DatabaseSender::notSupportedMessage());
    link.connection.close();
    QVERIFY(!sender.start(All, &error));
    QCOMPARE(error, ReaderConnection::notConnectedMessage());
    QVERIFY(finished.isEmpty() && !sender.isRunning());
}

QTEST_MAIN(TestDatabases)
#include "tst_databases.moc"

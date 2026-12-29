#include "bambupack.h"
#include "core/bambudumpstore.h"
#include "core/corebridge.h"
#include "core/databases.h"
#include "core/databasesender.h"
#include "core/databaseupdate.h"
#include "core/filamentdb.h"
#include "core/openspool.h"
#include "core/originalsupdate.h"
#include "core/processtracker.h"
#include "core/readerconnection.h"
#include "core/tigertagdb.h"
#include "fakearchive.h"
#include "fakefiles.h"
#include "fakefwreader.h"
#include "fakeprojects.h"
#include "tigerpack.h"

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

// Letters that do not pack well
QByteArray noise(int size)
{
    QByteArray text(size, '\0');
    for (char &c : text)
        c = char('A' + QRandomGenerator::global()->bounded(26));
    return text;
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

// Files as a loader of OmniSpoolCore stores them
struct Saved
{
    QMap<QString, QByteArray> files;
    QString name;
    QByteArray content;
    QByteArray fails; // begin, write or commit
    int writes = 0;

    osc::database::Loader::Store store()
    {
        osc::database::Loader::Store s;
        s.begin = [this](const std::string &n) {
            name = QString::fromStdString(n);
            content.clear();
            return fails != "begin";
        };
        s.write = [this](std::string_view data) {
            content.append(data.data(), qsizetype(data.size()));
            ++writes;
            return fails != "write";
        };
        s.commit = [this] {
            if (fails != "commit")
                files[name] = content;
            return fails != "commit";
        };
        return s;
    }
};

using Loader = osc::database::Loader;
using Next = Loader::Next;

const char *folderOf(Kind kind)
{
    return kind == Kind::OpenSpool ? "spoolmandb" : kind == Kind::OpenPrintTag ? "openprinttagdb" : "bambu";
}

QByteArray expectedOf(Kind kind)
{
    return contents(QStringLiteral(PROJECT_VECTORS "/expected/") + QLatin1StringView(osc::database::fileName(kind)));
}

FakeArchive archiveOf(Kind kind)
{
    return FakeArchive(QStringLiteral(PROJECT_VECTORS "/") + QLatin1StringView(folderOf(kind)));
}

std::unique_ptr<Loader> fromProject(Kind kind, Saved *saved, const char *have = "")
{
    return osc::database::makeLoader(kind, corebridge::parseJsonObject, saved->store(), have, {},
                                     osc::database::Origin::Projects);
}

// Archive in pieces, all work; used: bytes taken
Next loadAll(Loader *loader, const QByteArray &tar, qsizetype piece = 4096, qsizetype *used = nullptr)
{
    Next next = loader->start();
    qsizetype at = 0;
    for (bool more = true; more && at < tar.size(); at += piece)
        more = loader->data(tar.constData() + at, size_t(std::min(piece, tar.size() - at)));
    if (used)
        *used = at;
    std::size_t done = next.done;
    const std::size_t total = next.total;
    for (next = loader->fetched(); next.kind == Next::Kind::Work; next = loader->fetched()) {
        // The bar goes on, not to its end
        if (next.done < done || next.done >= next.total || next.total != total)
            qFatal("the bar jumps");
        done = next.done;
    }
    return next;
}

using Origin = osc::database::Origin;

const char *archivePath(Kind kind)
{
    return kind == Kind::OpenSpool      ? "Donkie/SpoolmanDB/tar.gz/refs/heads/main"
           : kind == Kind::OpenPrintTag ? "OpenPrintTag/openprinttag-database/tar.gz/refs/heads/main"
                                        : "queengooborg/Bambu-Lab-RFID-Library/tar.gz/refs/heads/main";
}

// All databases on one server, of either origin
class FakeOrigins : public FakeDataBranch
{
public:
    // Each time later than before
    explicit FakeOrigins(Origin from) : origin(from)
    {
        add(Kind::OpenSpool, u"2026-12-08T01:02:03Z"_s);
        add(Kind::OpenPrintTag, u"2026-12-08T01:02:03Z"_s);
        add(Kind::Bambu, u"2026-12-08T01:02:03Z"_s);
        if (origin == Origin::Branch) {
            put(u"tigertag"_s, "2026-01-02T03:04:05Z", tigerpack::build(tigerpack::files(QStringLiteral(TIGERTAG_VECTORS "/expected"))));
            return;
        }
        const QDir source(QStringLiteral(TIGERTAG_VECTORS "/source/database"));
        for (QDirIterator it(source.path(), QDir::Files, QDirIterator::Subdirectories); it.hasNext();) {
            const QString file = it.next();
            files.insert(source.relativeFilePath(file), contents(file));
        }
    }

    // expected: the same file from both
    void add(Kind kind, const QString &date)
    {
        expected[kind] = expectedOf(kind).replace("2026-01-02T03:04:05Z", date.toLatin1());
        if (origin == Origin::Branch) {
            put(QLatin1StringView(osc::database::name(kind)), date.toLatin1(), expected[kind]);
        } else {
            FakeArchive archive = archiveOf(kind);
            archive.time = QDateTime::fromString(date, Qt::ISODate).toSecsSinceEpoch();
            files[QLatin1StringView(archivePath(kind))] = FakeArchive::gzip(archive.tar());
        }
    }

    const Origin origin;
    QMap<Kind, QByteArray> expected;
};

// Values of a tree, for comparing
QByteArray shown(const osc::Tree::Value &v)
{
    using TreeKind = osc::Tree::Kind;
    double n = 0;
    QByteArrayList parts;
    for (auto child = v.first(); child; child = child.next())
        parts << (v.isMap() ? QByteArray(child.key().data(), qsizetype(child.key().size())) + ':' : QByteArray()) + shown(child);
    const QByteArray text(v.text().data(), qsizetype(v.text().size()));
    switch (v.kind()) {
    case TreeKind::Missing:
        return "missing";
    case TreeKind::Null:
        return "null";
    case TreeKind::Bool:
        return text;
    case TreeKind::Number:
        return v.number(&n) ? QByteArray::fromStdString(osc::pythonNumber(n)) : "?";
    case TreeKind::String:
        return '"' + text + '"';
    case TreeKind::List:
        return '[' + parts.join(',') + ']';
    case TreeKind::Map:
        return '{' + parts.join(',') + '}';
    case TreeKind::Other:
        break;
    }
    return "other";
}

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
    void projectsAsTheTools_data();
    void projectsAsTheTools();
    void projectsUpToDate();
    void projectsRefused_data();
    void projectsRefused();
    void projectsNotSaved();
    void projectsGivenUp();
    void projectsPaths();
    void archives();
    void trees_data();
    void trees();
    void numbers();
    void inflates();
    void updatesAll_data();
    void updatesAll();
    void updateFails_data();
    void updateFails();
    void updatesTigerBrands();
    void projectFails_data();
    void projectFails();
    void updateGoesOn();
    void updateNotSaved();
    void updateCancelled();
    void projectCancelled();
    void packedIndex();
    void progressTexts();
    void sendsNewest();
    void sendsWithoutWeb();
    void sendNotSaved();
    void sendFails_data();
    void sendFails();
    void sendRepeats_data();
    void sendRepeats();
    void sendUnplugged();
    void sendCancelled();
    void sendByTwoPrograms();
    void sendRefused();

private:
    QString path(const QString &name) const { return m_dir->filePath(name); }
    // Old data of every type
    void writeOld();
    // The wanted files of a project, no others
    static void verifyOnCard(const FakeDataCard &card, Kind kind, const QMap<QByteArray, QByteArray> &files);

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
    qputenv("OMNISPOOL_ORIGINALS_DIR", path(u"originals"_s).toUtf8());
    for (const char *url : {"OMNISPOOL_DATA_URL", "OMNISPOOL_PROJECTS_URL"}) // never the real sources
        qputenv(url, "http://127.0.0.1:9/");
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

void TestDatabases::verifyOnCard(const FakeDataCard &card, Kind kind, const QMap<QByteArray, QByteArray> &files)
{
    osc::originals::Reader reader(kind, card.reader(), [] { return std::make_unique<osc::Inflate>(); });
    QVERIFY(reader.open() && reader.isComplete());
    QMap<QByteArray, QByteArray> found, wanted = files;
    for (const std::string &folder : reader.folders()) {
        QVERIFY(reader.each(folder, [&](std::string_view name, std::string *content) {
            found.insert(QByteArray::fromStdString(folder + '/').append(name.data(), qsizetype(name.size())), QByteArray::fromStdString(*content));
            return true;
        }));
    }
    wanted.remove("README.md");
    QCOMPARE(found, wanted);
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

void TestDatabases::projectsAsTheTools_data()
{
    QTest::addColumn<int>("kind");
    QTest::addColumn<int>("piece");
    for (const Kind kind : {Kind::OpenSpool, Kind::OpenPrintTag, Kind::Bambu}) {
        for (const int piece : {1, 511, 512, 1000000})
            QTest::addRow("%s in %d", osc::database::name(kind), piece) << int(kind) << piece;
    }
}

// expected/ comes from tools/parsers
void TestDatabases::projectsAsTheTools()
{
    QFETCH(int, kind);
    QFETCH(int, piece);
    const auto of = Kind(kind);
    for (const char *have : {"", "2025-12-31", "2026-01-02T03:04:04Z"}) {
        Saved saved;
        const auto loader = fromProject(of, &saved, have);
        const Next first = loader->start();
        QCOMPARE(first.kind, Next::Kind::Fetch);
        QVERIFY(first.packed == Next::Packed::Gzip && first.bytes > 0 && first.total > first.bytes);
        QVERIFY(QByteArray::fromStdString(first.url).startsWith("https://codeload.github.com/"));
        QCOMPARE(first.total - first.work, first.bytes);
        QCOMPARE(first.doneAt(5), 5U);
        QCOMPARE(first.doneAt(first.bytes * 2), first.bytes); // larger by now
        const Next last = loadAll(loader.get(), archiveOf(of).tar(), piece);
        QVERIFY2(last.kind == Next::Kind::Finished, last.code.c_str());
        QCOMPARE(last.done, last.total);
        QVERIFY(loader->changed());
        QCOMPARE(loader->date(), "2026-01-02T03:04:05Z");
        QCOMPARE(saved.files.keys(), QStringList{QLatin1StringView(osc::database::fileName(of))});
        QCOMPARE(saved.files.first(), expectedOf(of));
        QCOMPARE(osc::database::dateFrom(of, saved.files.first().first(512).toStdString()), loader->date());
        QCOMPARE(loader->fetched().kind, Next::Kind::Failed); // over
    }
}

// The first entry tells the date
void TestDatabases::projectsUpToDate()
{
    for (const Kind kind : {Kind::OpenSpool, Kind::OpenPrintTag, Kind::Bambu}) {
        for (const char *have : {"2026-01-02T03:04:05Z", "2026-02-01T00:00:00Z"}) {
            Saved saved;
            const auto loader = fromProject(kind, &saved, have);
            qsizetype used = 0;
            QCOMPARE(loadAll(loader.get(), archiveOf(kind).tar(), 512, &used).kind, Next::Kind::Finished);
            QCOMPARE(used, 3 * 512); // commit, first folder
            QVERIFY(!loader->changed());
            QCOMPARE(loader->date(), have);
            QVERIFY(saved.name.isEmpty());
        }
    }
}

void TestDatabases::projectsRefused_data()
{
    using Change = std::function<void(FakeArchive *)>;
    QTest::addColumn<int>("kind");
    QTest::addColumn<Change>("change");
    QTest::addColumn<int>("cut"); // of the end
    QTest::addColumn<int>("flip"); // this byte
    const auto file = [](const char *name, const QByteArray &content) {
        return Change([=](FakeArchive *a) { a->files[name] = content; });
    };
    const auto without = [](const char *start) {
        return Change([=](FakeArchive *a) { a->files.removeIf([=](auto it) { return it.key().startsWith(start); }); });
    };
    const Change same = [](FakeArchive *) {};
    const int spool = int(Kind::OpenSpool), print = int(Kind::OpenPrintTag), bambu = int(Kind::Bambu);
    for (const int kind : {spool, print, bambu}) {
        const char *name = osc::database::name(Kind(kind));
        QTest::addRow("%s without its end", name) << kind << same << 1024 << -1;
        QTest::addRow("%s half", name) << kind << same << 5000 << -1;
        QTest::addRow("%s damaged name", name) << kind << same << 0 << 1540;
        QTest::addRow("%s damaged first entry", name) << kind << same << 0 << 1030;
        QTest::addRow("%s nothing usable", name) << kind << Change([](FakeArchive *a) { a->files = {{"README.md", "x"}}; }) << 0 << -1;
        if (kind != bambu) // takes any folders
            QTest::addRow("%s other folders", name) << kind << Change([](FakeArchive *a) { a->folder = "a/b/"; }) << 0 << -1;
    }
    QTest::newRow("maker no JSON") << spool << file("filaments/b.json", "{") << 0 << -1;
    QTest::newRow("maker a list") << spool << file("filaments/b.json", "[]") << 0 << -1;
    QTest::newRow("maker without filaments") << spool << file("filaments/b.json", R"({"manufacturer":"B"})") << 0 << -1;
    QTest::newRow("filaments no list") << spool << file("filaments/b.json", R"({"filaments":{}})") << 0 << -1;
    QTest::newRow("maker a number") << spool << file("filaments/b.json", R"({"filaments":[],"manufacturer":5})") << 0 << -1;
    QTest::newRow("material a number") << spool << file("filaments/b.json", R"({"filaments":[{"material":5}]})") << 0 << -1;
    QTest::newRow("colors no list") << spool << file("filaments/b.json", R"({"filaments":[{"colors":null}]})") << 0 << -1;
    QTest::newRow("no UTF-8") << spool << file("filaments/b.json", "{\"filaments\":[],\"a\":\"\xFF\"}") << 0 << -1;
    QTest::newRow("too large") << spool << file("filaments/b.json", QByteArray(1100000, ' ')) << 0 << -1;
    QTest::newRow("too many values") << spool << file("filaments/b.json", "{\"filaments\":[],\"a\":[" + QByteArray("0,").repeated(60000) + "0]}") << 0 << -1;
    QTest::newRow("too many lines") << print << file("data/brands/b.yaml", QByteArray("- a\n").repeated(60000)) << 0 << -1;
    QTest::newRow("no YAML") << print << file("data/materials/acme/b.yaml", "[: broken") << 0 << -1;
    QTest::newRow("no YAML in a brand") << print << file("data/brands/b.yaml", "a: b: c\n") << 0 << -1;
    QTest::newRow("no brands") << print << without("data/brands/") << 0 << -1;
    QTest::newRow("no materials") << print << without("data/materials/") << 0 << -1;
    QTest::newRow("no readable dump") << bambu << without("PLA") << 0 << -1;
}

void TestDatabases::projectsRefused()
{
    QFETCH(int, kind);
    QFETCH(std::function<void(FakeArchive *)>, change);
    QFETCH(int, cut);
    QFETCH(int, flip);
    FakeArchive archive = archiveOf(Kind(kind));
    change(&archive);
    QByteArray tar = archive.tar().chopped(cut);
    if (flip >= 0)
        tar[flip] = char(tar[flip] ^ 1);
    Saved saved;
    const auto loader = fromProject(Kind(kind), &saved, "2025-01-01");
    const Next next = loadAll(loader.get(), tar);
    QCOMPARE(next.kind, Next::Kind::Failed);
    QCOMPARE(next.code, "bad_reply");
    QVERIFY(!next.message.isEmpty() && !loader->changed());
    QVERIFY(saved.files.isEmpty() && saved.name.isEmpty()); // not even begun
}

void TestDatabases::projectsNotSaved()
{
    for (const Kind kind : {Kind::OpenSpool, Kind::OpenPrintTag, Kind::Bambu}) {
        for (const char *step : {"begin", "write", "commit"}) {
            Saved saved;
            saved.fails = step;
            const auto loader = fromProject(kind, &saved);
            const Next next = loadAll(loader.get(), archiveOf(kind).tar());
            QCOMPARE(next.kind, Next::Kind::Failed);
            QCOMPARE(next.code, "save_failed");
            QVERIFY(!loader->changed() && saved.files.isEmpty());
            // And once more, from the start
            saved.fails.clear();
            QCOMPARE(loadAll(loader.get(), archiveOf(kind).tar()).kind, Next::Kind::Finished);
            QCOMPARE(saved.files.first(), expectedOf(kind));
        }
    }
}

// Between any two steps
void TestDatabases::projectsGivenUp()
{
    FakeArchive archive = archiveOf(Kind::Bambu);
    // Enough for several pieces
    const QByteArray dump = archive.files.value("PLA/PLA Basic/Black/hf-mf-00000002-dump.json");
    for (int i = 0; i < 100; ++i) {
        const QByteArray uid = QByteArray::number(0x10000000 + i, 16).toUpper();
        archive.files["PLA/A/B/" + uid + "-dump.json"] = QByteArray(dump).replace("00000002", uid);
    }
    const QByteArray tar = archive.tar();
    Saved saved;
    int steps = 0;
    for (int stop = 0; stop <= steps; ++stop) {
        const auto loader = fromProject(Kind::Bambu, &saved);
        loader->start();
        QVERIFY(loader->data(tar.constData(), size_t(tar.size())));
        Next next = loader->fetched();
        for (steps = 0; next.kind == Next::Kind::Work && steps < stop; ++steps)
            next = loader->fetched();
        if (next.kind == Next::Kind::Work) {
            ++steps;
            loader->keep();
            QVERIFY(saved.files.isEmpty());
        }
    }
    QVERIFY(steps >= 4);
    QCOMPARE(saved.files.size(), 1);
    // Few large writes
    saved.writes = 0;
    QCOMPARE(loadAll(fromProject(Kind::Bambu, &saved).get(), tar).kind, Next::Kind::Finished);
    QVERIFY(saved.writes <= saved.files.first().size() / 32768 + 2);
}

// Names that Windows cannot check out
void TestDatabases::projectsPaths()
{
    FakeArchive archive = archiveOf(Kind::Bambu);
    const QByteArray dump = archive.files.take("PLA-CF/PLA-CF/Green/hf-mf-FF000006-dump.json");
    archive.files["PLA-CF/PLA-CF/Gr\xC3\xBCn \"\xF0\x9F\x98\x80\"/" + QByteArray(120, 'x') + "/a-dump.json"] = dump;
    Saved saved;
    QCOMPARE(loadAll(fromProject(Kind::Bambu, &saved).get(), archive.tar()).kind, Next::Kind::Finished);
    // As Python's json.dumps
    QVERIFY(saved.files.first().contains(R"("PLA-CF":{"PLA-CF / Gr\u00fcn \"\ud83d\ude00\"":["FF000006"]}}})"));
}

void TestDatabases::archives()
{
    using osc::TarReader;
    QStringList seen;
    QByteArray taken;
    const auto read = [&](const QByteArray &tar, TarReader::Want want = TarReader::Want::Content) {
        seen.clear();
        taken.clear();
        TarReader reader(
            2000,
            [&](const TarReader::Entry &e) {
                seen << QString::fromStdString(e.path) + (e.isFile ? u"" : u" -");
                return e.isFile ? want : TarReader::Want::Skip;
            },
            [&](const TarReader::Entry &, std::string *content) {
                taken += QByteArray::fromStdString(*content) + '|';
                return *content != "stop";
            });
        const bool good = reader.feed(tar.constData(), size_t(tar.size()));
        return QByteArray(good ? "good" : "bad") + (reader.isComplete() ? " whole " : " ") + QByteArray::fromStdString(reader.commit());
    };
    const FakeArchive a;
    const QByteArray end = FakeArchive::end(), name(300, 'n');
    QCOMPARE(read(a.entry("a", '0', "one") + a.entry("b", '0') + a.entry("c", '2') + a.entry("d", '0', QByteArray(512, 'd')) + end),
             "good whole ");
    QCOMPARE(seen, (QStringList{u"a"_s, u"b"_s, u"c -"_s, u"d"_s}));
    QCOMPARE(taken, "one||" + QByteArray(512, 'd') + '|');
    // Long names, only for the next entry
    QCOMPARE(read(a.entry("x", 'x', FakeArchive::pax("path", name) + FakeArchive::pax("other", "1")) + a.entry("a", '0') + a.entry("b", '0') + end),
             "good whole ");
    QCOMPARE(seen, (QStringList{QString::fromLatin1(name), u"b"_s}));
    QByteArray prefixed = a.entry("a", '0');
    const qlonglong sum = prefixed.mid(148, 7).toLongLong(nullptr, 8);
    prefixed.replace(345, 3, "p/q");
    QCOMPARE(read(prefixed + end), "bad "); // the sum does not match
    prefixed.replace(148, 7, QByteArray::number(sum + 'p' + '/' + 'q', 8).rightJustified(7, '0'));
    QCOMPARE(read(prefixed + end), "good whole ");
    QCOMPARE(seen, QStringList{u"p/q/a"_s});
    QCOMPARE(read(a.entry("g", 'g', FakeArchive::pax("comment", "abc")) + end), "good whole abc");
    QCOMPARE(read(a.entry("x", 'x', "99 path=a\n") + a.entry("a", '0') + end), "bad ");
    QCOMPARE(read(a.entry("x", 'x', "nothing") + a.entry("a", '0') + end), "bad ");
    QCOMPARE(read(a.entry("a", '0', QByteArray(2001, 'a')) + end), "bad ");
    QCOMPARE(read(a.entry("a", '0', "stop") + a.entry("b", '0') + end), "bad ");
    QCOMPARE(read(a.entry("a", '0') + a.entry("b", '0') + end, TarReader::Want::Stop), "bad ");
    QCOMPARE(seen, QStringList{u"a"_s});
    QCOMPARE(read(a.entry("a", '0', "one")), "good ");
    QCOMPARE(read(a.entry("a", '0', "one").chopped(1)), "good ");
    QCOMPARE(read(QByteArray(600, 'x')), "bad ");
    QCOMPARE(osc::utcText(0), "1970-01-01T00:00:00Z");
    QCOMPARE(osc::utcText(951782399), "2000-02-28T23:59:59Z");
    QCOMPARE(osc::utcText(951782400), "2000-02-29T00:00:00Z");
    QCOMPARE(osc::utcText(1798761599), "2026-12-31T23:59:59Z");
    QCOMPARE(osc::utcText(4107542400), "2100-03-01T00:00:00Z");
}

void TestDatabases::trees_data()
{
    QTest::addColumn<bool>("yaml");
    QTest::addColumn<QByteArray>("text");
    QTest::addColumn<QByteArray>("want"); // null: refused
    const auto json = [](const char *text, const char *want) { QTest::addRow("json %s", text) << false << QByteArray(text) << QByteArray(want); };
    const auto yaml = [](const char *text, const char *want) {
        QTest::addRow("yaml %s", QByteArray(text).replace('\n', "\\n").constData()) << true << QByteArray(text) << QByteArray(want);
    };
    json(R"( {"a":[1,-2.50,1e2,0],"b":{"c":null},"b":true,"d":"x\"\\\/\b\u00e9\ud83d\ude00"} )",
         "{a:[1,-2.5,100,0],b:{c:null},b:true,d:\"x\"\\/\b\xC3\xA9\xF0\x9F\x98\x80\"}");
    json("[]", "[]");
    json("5", "5");
    for (const char *bad : {"", "[1,]", "[1 2]", "{\"a\"}", "{\"a\":1,}", "{a:1}", "[01]", "[1.]", "[.5]", "[+1]", "[1e]", "\"a", "\"\\x\"",
                            "\"\\ud83d\"", "\"\\ud83dx\"", "\"\\u12g4\"", "\"\n\"", "[] []", "tru", "[[[[[[[[[[[[[[[[[[[[1]]]]]]]]]]]]]]]]]]]]"})
        json(bad, nullptr);
    // As PyYAML reads them
    yaml("a: b\nc:\n  d: 1\n  e:\n  - x\n  - y: 2\n    z: 3\nf:\n", "{a:\"b\",c:{d:1,e:[\"x\",{y:2,z:3}]},f:null}");
    yaml("a:\n- 1\n-\n- - 2\n  - 3\nb: ~", "{a:[1,null,[2,3]],b:null}");
    yaml("# x\n---\na: b # c\nd: e#f\n...\n", "{a:\"b\",d:\"e#f\"}");
    yaml("a: 'it''s'\nb: \"q\\\"\\t\\u00e9\\x41\"\n'c d': \"\"", "{a:\"it's\",b:\"q\"\t\xC3\xA9" "A\",c d:\"\"}");
    yaml("a: one\n  two\n\n  three\nb: 'one\n\n  two '", "{a:\"one two\nthree\",b:\"one\ntwo \"}");
    yaml("a: |\n  x\n   y\n\n  z\nb: >-\n  x\n  y\n\n  z\n\nc: |+\n  x\n\n", "{a:\"x\n y\n\nz\n\",b:\"x y\nz\",c:\"x\n\n\"}");
    yaml("a: |\n   \n  # x\nb: 1", "{a:\"\",b:1}"); // the blank line counts
    yaml("a: {}\nb: [1, 'x', y z]\nc: {d: 1, 'e': [], f g: }", "{a:{},b:[1,\"x\",\"y z\"],c:{d:1,e:[],f g:null}}");
    yaml("[1.5, .5, 5., -3, +4, 1_000, 1.5e+3, 1e3, 1.75mm, 10000g, 123-3D, 08]",
         "[1.5,0.5,5,-3,4,1000,1500,\"1e3\",\"1.75mm\",\"10000g\",\"123-3D\",\"08\"]");
    yaml("[yes, No, on, y, null, Null, nULL, true]", "[true,false,true,\"y\",null,null,\"nULL\",true]");
    yaml("[0x1F, 017, 0b1, 1:30, .inf, .NaN, 2026-01-31, 2026-01-31T10:00:00Z]", "[other,other,other,other,other,other,other,other]");
    yaml("a: b\r\nc: d\r\n", "{a:\"b\",c:\"d\"}");
    yaml("", "null");
    yaml("# only\n", "null");
    yaml("a: http://x.y/z:1", "{a:\"http://x.y/z:1\"}");
    for (const char *bad : {"a: b: c", "a: b\n  c: d", "a:\n    b: 1\n  c: 2", "a: 'x", "a: \"x\\q\"", "a: [1", "a: {b: 1", "a: 'x' y", "a: &b c",
                            "a: *b", "a: !x y", "? a\n: b", "a: b\n---\nc: d", "a: @x", "a\nb: c", "- a\nb: c", "a: b\n- c", "\ta: b", "a: \xFF",
                            "[: broken"})
        yaml(bad, nullptr);
}

void TestDatabases::trees()
{
    QFETCH(bool, yaml);
    QFETCH(QByteArray, text);
    QFETCH(QByteArray, want);
    std::string content = text.toStdString();
    osc::Tree tree;
    const bool good = yaml ? tree.parseYaml(&content) : tree.parseJson(&content);
    QCOMPARE(good, !want.isNull());
    if (good)
        QCOMPARE(shown(tree.root()), want);
    // What is missing has no value
    QVERIFY(!osc::Tree().root()["a"]["b"].first());
}

// As Python writes them
void TestDatabases::numbers()
{
    for (const char *text : {"0", "1", "-1", "1.24", "168.7", "0.05", "0.001", "0.0001", "1.234567", "0.1234567", "1000000", "123456789.5",
                             "-2.5", "9007199254740991", "0.1", "1e-05"}) {
        double n = 0;
        QVERIFY2(osc::numberFrom(text, &n), text);
        QCOMPARE(n, QByteArray(text).toDouble());
        QCOMPARE(osc::pythonNumber(n), text);
    }
    double n = 0;
    QVERIFY(osc::numberFrom("2.50", &n) && osc::pythonNumber(n) == "2.5");
    QVERIFY(osc::numberFrom("1000.0", &n) && osc::pythonNumber(n) == "1000");
    QVERIFY(osc::numberFrom("0.30000000000000004", &n) && n == 0.1 + 0.2);
    for (const char *bad : {"", "-", ".", "1.2.3", "x", "1x"})
        QVERIFY2(!osc::numberFrom(bad, &n), bad);
}

void TestDatabases::inflates()
{
    QByteArray noise(100000, '\0');
    for (char &c : noise)
        c = char(QRandomGenerator::global()->bounded(256));
    const QByteArray tar = archiveOf(Kind::OpenPrintTag).tar();
    for (const QByteArray &data : {QByteArray("x"), tar, noise, noise + tar + noise + tar}) {
        const QByteArray packed = FakeArchive::gzip(data), zlib = qCompress(data).sliced(4);
        for (const qsizetype piece : {qsizetype(1), qsizetype(1000), packed.size()}) {
            QByteArray out;
            osc::Inflate inflate([&out](const char *d, std::size_t size) {
                out.append(d, qsizetype(size));
                return true;
            });
            for (qsizetype at = 0; at < packed.size(); at += piece) {
                QVERIFY(at >= packed.size() - 8 || !inflate.isComplete());
                QVERIFY(inflate.feed(packed.constData() + at, size_t(std::min(piece, packed.size() - at))));
            }
            QVERIFY(inflate.isComplete());
            QCOMPARE(out, data);
        }
        // Another format, refused, cut off
        osc::Inflate other([](const char *, std::size_t) { return true; });
        QVERIFY(!other.feed(zlib.constData(), size_t(zlib.size())));
        osc::Inflate refused([](const char *, std::size_t) { return false; });
        QVERIFY(!refused.feed(packed.constData(), size_t(packed.size())));
        osc::Inflate cut([](const char *, std::size_t) { return true; });
        QVERIFY(cut.feed(packed.constData(), size_t(packed.size() / 2)) && !cut.isComplete());
    }
}

void TestDatabases::updatesAll_data()
{
    QTest::addColumn<Origin>("origin");
    QTest::newRow("branch data") << Origin::Branch;
    QTest::newRow("original projects") << Origin::Projects;
}

// The same files and texts from both
void TestDatabases::updatesAll()
{
    QFETCH(Origin, origin);
    writeOld();
    FakeOrigins web(origin);
    web.add(Kind::OpenPrintTag, u"2026-12-07T11:08:22Z"_s); // the same date
    web.add(Kind::Bambu, u"2026-12-04T14:42:54Z"_s);
    Databases all;
    all.load();
    DatabaseUpdate update(&all);
    update.setSource(web.url(), 5000, origin);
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
    QCOMPARE(contents(path(u"filament_db.json"_s)), web.expected[Kind::OpenSpool]);
    QCOMPARE(contents(path(u"bambu_dumps.bin"_s)), web.expected[Kind::Bambu]);
    QCOMPARE(all.openSpool()->manufacturers().first().name, u"ACME"_s);
    QCOMPARE(all.openPrintTag()->manufacturers().first().name, u"Older"_s); // not fetched
    QCOMPARE(all.date(Kind::Bambu), u"2026-12-04"_s);
    QCOMPARE(BambuDumpStore().readDump(u"0A000003"_s).uid, u"0A000003"_s);
    const bool branch = origin == Origin::Branch;
    const QString index = u"index.json"_s;
    QCOMPARE(web.requests, branch ? (QStringList{index, u"openspool-0a1b.z"_s, index, index, index, u"bambu-0a1b.z"_s})
                                  : (QStringList{QLatin1StringView(archivePath(Kind::OpenSpool)), QLatin1StringView(archivePath(Kind::OpenPrintTag)),
                                                 u"manifest.json"_s, QLatin1StringView(archivePath(Kind::Bambu))}));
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
    QCOMPARE(web.requests.size(), 4);
    QVERIFY(!branch || web.requests == QStringList(4, index));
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
    QCOMPARE(tigerpack::files(path(u"tigertag"_s)), tigerpack::files(QStringLiteral(TIGERTAG_VECTORS "/expected")));
    QCOMPARE(QDir(path(u"tigertag"_s)).entryList(QDir::Files).size(), 3);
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
    QTest::newRow("status 429") << Change([](FakeDataBranch *w) { w->status = 429; }) << u"http"_s;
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

// Unchanged brands stay in the program's folder
void TestDatabases::updatesTigerBrands()
{
    qputenv("OMNISPOOL_TIGERTAG_DATA", TIGERTAG_VECTORS "/expected");
    tigerpack::Files files = tigerpack::files(QStringLiteral(TIGERTAG_VECTORS "/expected"));
    FakeDataBranch web;
    Databases all;
    all.load();
    DatabaseUpdate update(&all);
    update.setSource(web.url(), 5000);
    QSignalSpy finished(&update, &DatabaseTransfer::finished);
    const auto names = [this] { return QDir(path(u"tigertag"_s)).entryList(QDir::Files); };
    const auto load = [&](const QByteArray &date) {
        files[2].second.replace(files[2].second.indexOf("2026-"), 20, date);
        web.put(u"tigertag"_s, date, tigerpack::build(files, date));
        finished.clear();
        update.start({Kind::TigerTag});
        return finished.wait(10000) && finished.first().first().toBool() && update.result().changed.contains(Kind::TigerTag);
    };
    files[1].second.replace("White", "Snow white");
    QVERIFY(load("2026-02-03T00:00:00Z"));
    QCOMPARE(names(), (QStringList{u"2.tsv"_s, u"index.tsv"_s}));
    QCOMPARE(QString::fromStdString(all.tigerTag()->products(2).first().name), u"Snow white"_s);
    QCOMPARE(all.tigerTag()->products(1).size(), 10);
    // As in the program again: the own counts
    files[1].second.replace("Snow white", "White");
    QVERIFY(load("2026-02-04T00:00:00Z"));
    QCOMPARE(names(), (QStringList{u"2.tsv"_s, u"index.tsv"_s}));
    QCOMPARE(QString::fromStdString(all.tigerTag()->products(2).first().name), u"White"_s);
    QCOMPARE(all.date(Kind::TigerTag), u"2026-02-04"_s);
    // A lost file comes back without newer data
    files[1].second.replace("White", "Snow white");
    QVERIFY(load("2026-02-05T00:00:00Z"));
    QVERIFY(QFile::remove(path(u"tigertag/2.tsv"_s)));
    qputenv("OMNISPOOL_TIGERTAG_DATA", "/none");
    QVERIFY(load("2026-02-05T00:00:00Z"));
    QCOMPARE(names(), (QStringList{u"1.tsv"_s, u"2.tsv"_s, u"index.tsv"_s}));
}

void TestDatabases::projectFails_data()
{
    using Change = std::function<void(FakeOrigins *)>;
    QTest::addColumn<Change>("change");
    QTest::addColumn<QString>("code");
    const QString file = QLatin1StringView(archivePath(Kind::Bambu));
    const auto content = [=](const std::function<void(QByteArray *)> &to) {
        return Change([=](FakeOrigins *w) { to(&w->files[file]); });
    };
    QTest::newRow("status 500") << Change([](FakeOrigins *w) { w->status = 500; }) << u"http"_s;
    QTest::newRow("no archive") << Change([=](FakeOrigins *w) { w->files.remove(file); }) << u"http"_s;
    QTest::newRow("no server") << Change([](FakeOrigins *w) { w->close(); }) << u"network"_s;
    QTest::newRow("silent") << Change([](FakeOrigins *w) { w->silent = true; }) << u"timeout"_s;
    QTest::newRow("breaks off") << Change([=](FakeOrigins *w) { w->cut = file; }) << u"network"_s;
    QTest::newRow("empty") << content([](QByteArray *d) { d->clear(); }) << u"bad_reply"_s;
    QTest::newRow("a page") << content([](QByteArray *d) { *d = "<html>Try again</html>"; }) << u"bad_reply"_s;
    QTest::newRow("cut off") << content([](QByteArray *d) { d->truncate(d->size() / 2); }) << u"bad_reply"_s;
    QTest::newRow("damaged") << content([](QByteArray *d) {
        for (qsizetype i = d->size() / 2; i < d->size() / 2 + 100; ++i)
            (*d)[i] = char(0xFF);
    }) << u"bad_reply"_s;
    QTest::newRow("no archive in it") << content([](QByteArray *d) { *d = FakeArchive::gzip(QByteArray(5000, 'x')); }) << u"bad_reply"_s;
    QTest::newRow("other project") << content([](QByteArray *d) { *d = FakeArchive::gzip(archiveOf(Kind::OpenSpool).tar()); }) << u"bad_reply"_s;
}

// The old file stays
void TestDatabases::projectFails()
{
    QFETCH(std::function<void(FakeOrigins *)>, change);
    QFETCH(QString, code);
    writeOld();
    // Older than any archive here
    write(path(u"bambu_dumps.bin"_s), dumps("2025-12-04T14:42:53Z", u"0A000001"_s));
    const QByteArray old = contents(path(u"bambu_dumps.bin"_s));
    FakeOrigins web(Origin::Projects);
    change(&web);
    Databases all;
    all.load();
    DatabaseUpdate update(&all);
    update.setSource(web.url(), 500, Origin::Projects);
    QSignalSpy finished(&update, &DatabaseTransfer::finished);
    update.start({Kind::Bambu});
    QVERIFY(finished.wait(10000));
    QCOMPARE(finished.size(), 1);
    QCOMPARE(update.result().code, code);
    QVERIFY(!update.result().message.isEmpty() && update.result().changed.isEmpty());
    QCOMPARE(contents(path(u"bambu_dumps.bin"_s)), old);
    QCOMPARE(QDir(m_dir->path()).entryList(QDir::Files).size(), 3);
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
    // In the TigerTag package
    web.mute = u"tigertag-0a1b.z"_s;
    web.put(u"tigertag"_s, "2026-12-08T01:02:03Z", "never sent");
    update.start({Kind::TigerTag});
    QTRY_VERIFY(web.requests.contains(web.mute));
    update.cancel();
    QVERIFY(!update.isRunning());
    QCOMPARE(all.date(Kind::TigerTag), u"2026-01-02"_s);
    QCOMPARE(finished.size(), 2);
    QTest::qWait(50);
    QCOMPARE(finished.size(), 2);
    // And once more
    web.mute.clear();
    update.start({Kind::Bambu});
    QVERIFY(finished.wait(10000));
    QVERIFY(finished.last().first().toBool());
}

// While it loads and in the work after
void TestDatabases::projectCancelled()
{
    writeOld();
    const QByteArray old = contents(path(u"bambu_dumps.bin"_s));
    FakeOrigins web(Origin::Projects);
    web.mute = QLatin1StringView(archivePath(Kind::Bambu));
    Databases all;
    all.load();
    DatabaseUpdate update(&all);
    update.setSource(web.url(), 60000, Origin::Projects);
    QSignalSpy finished(&update, &DatabaseTransfer::finished);
    update.start({Kind::OpenSpool, Kind::Bambu});
    QTRY_VERIFY(web.requests.contains(web.mute));
    update.cancel();
    QCOMPARE(update.result().code, u"cancelled"_s);
    QCOMPARE(update.result().changed, QList<Kind>{Kind::OpenSpool});
    web.mute.clear();
    int steps = 0;
    for (int stopAt = 1; stopAt < 100; ++stopAt) {
        finished.clear();
        steps = 0;
        // The bar passes the archive: work
        const auto watch = connect(&update, &DatabaseTransfer::progress, &update, [&](qint64 done, qint64 total) {
            if (done >= 28512738 && done < total && ++steps == stopAt)
                QMetaObject::invokeMethod(&update, &DatabaseUpdate::cancel, Qt::QueuedConnection);
        });
        update.start({Kind::Bambu});
        QVERIFY(finished.wait(10000));
        disconnect(watch);
        QTest::qWait(1); // nothing goes on
        QCOMPARE(finished.size(), 1);
        QCOMPARE(QDir(m_dir->path()).entryList(QDir::Files).size(), 3);
        if (steps < stopAt)
            break;
        QCOMPARE(update.result().code, u"cancelled"_s);
        QCOMPARE(contents(path(u"bambu_dumps.bin"_s)), old);
    }
    QVERIFY(steps >= 2);
    QVERIFY(finished.first().first().toBool());
    QCOMPARE(contents(path(u"bambu_dumps.bin"_s)), web.expected[Kind::Bambu]);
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
    // Megabytes only of the download
    t.setProgress(1200000, 5000000, 1000000);
    QCOMPARE(t.progressText(), u"1.2 of 4.0 MB"_s);
    t.setProgress(4500000, 5000000, 1000000);
    QCOMPARE(t.progressText(), u"4.0 of 4.0 MB"_s);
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

// Loads the originals, sends what the display lacks
void TestDatabases::sendsNewest()
{
    FakeProjects web;
    qputenv("OMNISPOOL_PROJECTS_URL", web.url().toUtf8());
    FakeDataCard card;
    Link link(&card);
    ReaderConnection &connection = link.connection;
    QVERIFY(DatabaseSender::isSupported(connection.readerInfo()));
    DatabaseSender sender(&connection);
    QSignalSpy finished(&sender, &DatabaseTransfer::finished), log(&sender, &DatabaseTransfer::logMessage);
    QStringList texts;
    qint64 done = 0, total = 0;
    connect(&sender, &DatabaseTransfer::progress, &sender, [&](qint64 d, qint64 t) {
        QVERIFY(d <= t && (d >= done || t != total));
        done = d;
        total = t;
        texts << sender.progressText();
    });
    const auto send = [&] {
        finished.clear();
        card.saved.clear();
        texts.clear();
        web.requests.clear();
        QString error;
        return sender.start(All, &error) && finished.wait(10000) && finished.size() == 1 && finished.first().first().toBool();
    };
    QVERIFY2(send(), qPrintable(sender.result().message));
    QCOMPARE(sender.result().changed, All);
    QCOMPARE(card.saved, (QStringList{u"originals/openspool.data"_s, u"originals/openspool.index"_s, u"originals/openprinttag.data"_s,
                                      u"originals/openprinttag.index"_s, u"originals/tigertag.data"_s, u"originals/tigertag.index"_s,
                                      u"originals/bambu.data"_s, u"originals/bambu.index"_s}));
    for (const QString &name : std::as_const(card.saved))
        QCOMPARE(card.files.value(name), contents(path(name)));
    for (const Kind kind : All) {
        verifyOnCard(card, kind, web.git[kind].files);
        QCOMPARE(sender.date(kind), u"2026-01-02"_s);
    }
    // As the server sent them
    QVERIFY(card.files.value(u"originals/tigertag.data"_s).size() < 5000);
    QCOMPARE(texts.first(), u"Preparing ..."_s);
    for (const QString &text : {u"Loading OpenSpool ..."_s, u"Loading Bambu Lab ..."_s, u"Sending ..."_s, u"Sending: 0.0 of 0.0 MB"_s})
        QVERIFY2(texts.contains(text), qPrintable(texts.join(u'\n')));
    QVERIFY(total > 0 && done == total);
    QVERIFY(link.reader.longest <= card.maxLine);
    QVERIFY(log.isEmpty() && !connection.processes()->isActive());
    // All there now: one small request each
    QVERIFY2(send(), qPrintable(sender.result().message));
    QVERIFY(sender.result().changed.isEmpty() && card.saved.isEmpty());
    QCOMPARE(web.requests.size(), 4);
    QCOMPARE(sender.date(Kind::Bambu), u"2026-01-02"_s);
    // Only the new dump, behind a crash's rest
    QFile data(path(u"originals/bambu.data"_s));
    QVERIFY(data.open(QIODevice::Append) && data.write("half a file") > 0);
    data.close();
    FakeGit &bambu = web.git[Kind::Bambu];
    web.addDump("0A000003");
    bambu.time += 24 * 3600;
    bambu.asked.clear();
    QVERIFY(send());
    QCOMPARE(sender.result().changed, QList<Kind>{Kind::Bambu});
    QCOMPARE(bambu.asked.size(), 1);
    QCOMPARE(sender.date(Kind::Bambu), u"2026-01-03"_s);
    verifyOnCard(card, Kind::Bambu, bambu.files);
    // The display has them: not loaded
    QVERIFY(QDir(path(u"originals"_s)).removeRecursively());
    bambu.asked.clear();
    QVERIFY(send());
    QVERIFY(sender.result().changed.isEmpty() && bambu.asked.isEmpty());
    QVERIFY(!QFile::exists(path(u"originals/bambu.data"_s)) && !QFile::exists(path(u"originals/openspool.data"_s)));
}

// Sends what is on this computer
void TestDatabases::sendsWithoutWeb()
{
    FakeProjects web;
    qputenv("OMNISPOOL_PROJECTS_URL", web.url().toUtf8());
    FakeDataCard card;
    Link link(&card);
    DatabaseSender sender(&link.connection);
    QSignalSpy finished(&sender, &DatabaseTransfer::finished), log(&sender, &DatabaseTransfer::logMessage);
    const auto send = [&] {
        finished.clear();
        log.clear();
        card.saved.clear();
        web.requests.clear();
        QString error;
        return sender.start(All, &error) && finished.wait(10000);
    };
    // One of them fails: the others are sent
    const QMap<QByteArray, QByteArray> dumps = std::exchange(web.git[Kind::Bambu].files, {});
    const QString brand = QString::fromLatin1(FakeProjects::repository(Kind::TigerTag) + '/' + web.git[Kind::TigerTag].commit())
                          + u"/database/brands/id_7.json"_s;
    web.files[brand] = "damaged";
    QVERIFY(send());
    QCOMPARE(sender.result().code, u"bad_reply"_s);
    QVERIFY2(sender.result().message.startsWith(u"TigerTag: "_s), qPrintable(sender.result().message));
    QCOMPARE(sender.result().changed, (QList<Kind>{Kind::OpenSpool, Kind::OpenPrintTag}));
    QCOMPARE(card.saved.size(), 4);
    QVERIFY(sender.date(Kind::TigerTag).isEmpty() && sender.date(Kind::Bambu).isEmpty());
    QVERIFY(OriginalsUpdate::files(Kind::TigerTag).date.isEmpty()); // not all there
    // Goes on with those that are missing
    web.files.remove(brand);
    web.git[Kind::Bambu].files = dumps;
    const int before = int(web.git[Kind::TigerTag].files.size());
    QVERIFY(send());
    QVERIFY2(sender.result().code.isEmpty(), qPrintable(sender.result().message));
    QCOMPARE(sender.result().changed, (QList<Kind>{Kind::TigerTag, Kind::Bambu}));
    const qsizetype again = web.asked(Kind::TigerTag).size() - 2; // commit and folders
    QVERIFY2(again > 0 && again < before, QByteArray::number(again));
    verifyOnCard(card, Kind::TigerTag, web.git[Kind::TigerTag].files);
    // An update breaks off, another display
    FakeGit &tiger = web.git[Kind::TigerTag];
    for (const char *id : {"3", "12"})
        tiger.files["database/brands/id_" + QByteArray(id) + ".json"] = "[\"" + QByteArray(id) + "\"]";
    tiger.time += 24 * 3600;
    const QString last = QString::fromLatin1(FakeProjects::repository(Kind::TigerTag) + '/' + tiger.commit())
                         + u"/database/brands/id_3.json"_s;
    web.files[last] = "damaged";
    card.files.clear();
    QVERIFY(send());
    QVERIFY2(sender.result().code.isEmpty(), qPrintable(sender.result().message));
    QCOMPARE(sender.result().changed, All);
    QCOMPARE(sender.date(Kind::TigerTag), u"2026-01-02"_s);
    QCOMPARE(log.size(), 1);
    QVERIFY(card.files.value(u"originals/tigertag.data"_s) == contents(path(u"originals/tigertag.data"_s)));
    web.files.remove(last);
    QVERIFY(send());
    QCOMPARE(sender.result().changed, QList<Kind>{Kind::TigerTag});
    QCOMPARE(sender.date(Kind::TigerTag), u"2026-01-03"_s);
    verifyOnCard(card, Kind::TigerTag, tiger.files);
    // No connection, another display
    web.close();
    card.files.clear();
    QVERIFY(send());
    QVERIFY2(sender.result().code.isEmpty(), qPrintable(sender.result().message));
    QCOMPARE(sender.result().changed, All);
    QCOMPARE(log.size(), 1);
    QVERIFY(log.first().first().toString().startsWith(u"OpenSpool: Download failed: "_s));
    // Nothing to send, but perhaps newer ones
    QVERIFY(send());
    QCOMPARE(sender.result().code, u"network"_s);
    QVERIFY(sender.result().changed.isEmpty() && card.saved.isEmpty() && log.isEmpty());
    // Only some are here
    QVERIFY(QFile::remove(path(u"originals/bambu.index"_s)));
    card.files.clear();
    QVERIFY(send());
    QCOMPARE(sender.result().code, u"network"_s);
    QCOMPARE(sender.result().changed, (QList<Kind>{Kind::OpenSpool, Kind::OpenPrintTag, Kind::TigerTag}));
}

// A file where the folder should be
void TestDatabases::sendNotSaved()
{
    FakeProjects web;
    qputenv("OMNISPOOL_PROJECTS_URL", web.url().toUtf8());
    write(path(u"file"_s), "x");
    qputenv("OMNISPOOL_ORIGINALS_DIR", path(u"file/originals"_s).toUtf8());
    FakeDataCard card;
    Link link(&card);
    DatabaseSender sender(&link.connection);
    QSignalSpy finished(&sender, &DatabaseTransfer::finished);
    QString error;
    QVERIFY(sender.start(All, &error));
    QVERIFY(finished.wait(10000));
    QCOMPARE(sender.result().code, u"save_failed"_s);
    QVERIFY(sender.result().message.startsWith(u"OpenSpool: "_s) && card.starts == 0);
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
    FakeProjects web;
    qputenv("OMNISPOOL_PROJECTS_URL", web.url().toUtf8());
    web.git[Kind::OpenSpool].files.insert("filaments/noise.json", noise(20000)); // several blocks
    FakeDataCard card;
    change(&card);
    Link link(&card);
    ReaderConnection &connection = link.connection;
    DatabaseSender sender(&connection);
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
    const int last = 8; // of the data file, see below
    QTest::newRow("lines lost") << QList<int>{1, 2, 5} << QList<int>{} << QList<int>{} << 2;
    QTest::newRow("lines garbled") << QList<int>{} << QList<int>{2, 3, 4} << QList<int>{} << 2;
    QTest::newRow("reply lost") << QList<int>{} << QList<int>{} << QList<int>{3} << 2;
    // Saved or not: the file goes again
    QTest::newRow("last reply lost") << QList<int>{} << QList<int>{} << QList<int>{last} << 3;
    QTest::newRow("last reply of the index lost") << QList<int>{} << QList<int>{} << QList<int>{last + 1} << 3;
}

void TestDatabases::sendRepeats()
{
    QFETCH(QList<int>, lost);
    QFETCH(QList<int>, garbled);
    QFETCH(QList<int>, replyLost);
    QFETCH(int, starts);
    // 8 blocks: 15 dumps that cannot be packed
    FakeProjects web;
    qputenv("OMNISPOOL_PROJECTS_URL", web.url().toUtf8());
    for (int i = 3; i <= 15; ++i)
        web.addDump("0A0000" + QByteArray::number(i, 16).rightJustified(2, '0').toUpper());
    FakeDataCard card;
    card.lost = QSet<int>(lost.begin(), lost.end());
    card.garbled = QSet<int>(garbled.begin(), garbled.end());
    card.replyLost = QSet<int>(replyLost.begin(), replyLost.end());
    Link link(&card);
    DatabaseSender sender(&link.connection);
    sender.setTimeout(100);
    QSignalSpy finished(&sender, &DatabaseTransfer::finished);
    QString error;
    QVERIFY(sender.start({Kind::Bambu}, &error));
    QVERIFY(finished.wait(10000));
    QVERIFY2(finished.first().first().toBool(), qPrintable(sender.result().message));
    verifyOnCard(card, Kind::Bambu, web.git[Kind::Bambu].files);
    QCOMPARE(card.starts, starts);
    QCOMPARE(sender.result().changed, QList<Kind>{Kind::Bambu});
}

void TestDatabases::sendUnplugged()
{
    FakeProjects web;
    qputenv("OMNISPOOL_PROJECTS_URL", web.url().toUtf8());
    for (const bool restart : {false, true}) {
        for (const QString &step : {u"Loading OpenSpool ..."_s, u"Loading Tiger"_s, u"Sending ..."_s, u"Sending: "_s}) {
            QDir(path(u"originals"_s)).removeRecursively();
            FakeDataCard card;
            Link link(&card);
            ReaderConnection &connection = link.connection;
            DatabaseSender sender(&connection);
            QSignalSpy finished(&sender, &DatabaseTransfer::finished);
            connect(&sender, &DatabaseTransfer::progress, &connection, [&] {
                if (!sender.progressText().startsWith(step))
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
            QCOMPARE(card.starts > 0, step == u"Sending: "_s);
            QTest::qWait(20);
            QCOMPARE(finished.size(), 1);
        }
    }
}

void TestDatabases::sendCancelled()
{
    FakeProjects web;
    qputenv("OMNISPOOL_PROJECTS_URL", web.url().toUtf8());
    web.git[Kind::OpenPrintTag].files.insert("data/materials/acme/noise.yaml", noise(20000)); // several blocks
    FakeDataCard card;
    Link link(&card);
    ReaderConnection &connection = link.connection;
    DatabaseSender sender(&connection);
    QSignalSpy finished(&sender, &DatabaseTransfer::finished);
    QString error;
    sender.cancel(); // nothing runs
    // At once: nothing was started
    QVERIFY(sender.start(All, &error));
    sender.cancel();
    QVERIFY(finished.wait(10000));
    QCOMPARE(sender.result().code, u"cancelled"_s);
    QCOMPARE(card.starts + card.stops, 0);
    QVERIFY(web.requests.isEmpty());
    // While it loads
    web.mute = QString::fromLatin1(FakeProjects::repository(Kind::OpenPrintTag)) + u"/tar.gz/refs/heads/main"_s;
    finished.clear();
    QVERIFY(sender.start(All, &error));
    QTRY_VERIFY(web.requests.contains(web.mute));
    sender.cancel();
    QCOMPARE(finished.size(), 1);
    QCOMPARE(sender.result().code, u"cancelled"_s);
    QCOMPARE(card.starts + card.stops, 0);
    QVERIFY(connection.blockedMessage(true).isEmpty());
    web.mute.clear();
    // Data is of no use without its index
    int files = 0;
    connect(&sender, &DatabaseTransfer::progress, &sender, [&](qint64 done, qint64) {
        if (done > 0 && sender.progressText().startsWith(u"Sending: "_s) && card.saved.size() == files)
            sender.cancel();
    });
    files = 1;
    finished.clear();
    QVERIFY(sender.start(All, &error));
    QVERIFY(finished.wait(10000));
    QCOMPARE(sender.result().code, u"cancelled"_s);
    QCOMPARE(sender.result().changed, QList<Kind>{Kind::OpenSpool});
    QCOMPARE(card.saved, (QStringList{u"originals/openspool.data"_s, u"originals/openspool.index"_s}));
    QCOMPARE(card.stops, 0);
    // Within the data: the display drops it
    files = 2;
    finished.clear();
    QVERIFY(sender.start(All, &error));
    QVERIFY(finished.wait(10000));
    QCOMPARE(sender.result().code, u"cancelled"_s);
    QVERIFY(sender.result().changed.isEmpty());
    QCOMPARE(card.saved.size(), 2);
    QCOMPARE(card.stops, 1);
    // The reader is free again
    QVERIFY(connection.blockedMessage(true).isEmpty());
}

// They would write into the same files
void TestDatabases::sendByTwoPrograms()
{
    FakeProjects web;
    qputenv("OMNISPOOL_PROJECTS_URL", web.url().toUtf8());
    web.mute = QString::fromLatin1(FakeProjects::repository(Kind::Bambu)) + u"/git-upload-pack"_s;
    FakeDataCard card, otherCard;
    Link link(&card), otherLink(&otherCard);
    DatabaseSender sender(&link.connection), other(&otherLink.connection);
    QSignalSpy finished(&other, &DatabaseTransfer::finished);
    QString error;
    QVERIFY(sender.start({Kind::Bambu}, &error));
    QTRY_VERIFY(web.requests.contains(web.mute));
    QVERIFY(!other.start(All, &error));
    QCOMPARE(error, u"Another OmniSpool program is sending databases. Try again later."_s);
    QVERIFY(!other.isRunning() && !otherLink.connection.processes()->isActive());
    sender.cancel();
    web.mute.clear();
    QVERIFY(other.start(All, &error));
    QVERIFY(finished.wait(10000));
    QVERIFY2(finished.first().first().toBool(), qPrintable(other.result().message));
    QVERIFY(sender.start(All, &error)); // free again
}

void TestDatabases::sendRefused()
{
    Link link; // no display
    DatabaseSender sender(&link.connection);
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

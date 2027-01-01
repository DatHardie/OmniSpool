#include "core/bambudumpstore.h"
#include "core/corebridge.h"
#include "core/databases.h"
#include "core/databasesender.h"
#include "core/databaseupdate.h"
#include "core/datafiles.h"
#include "core/filamentdb.h"
#include "core/openspool.h"
#include "core/processtracker.h"
#include "core/readerconnection.h"
#include "core/tigertagdb.h"
#include "fakearchive.h"
#include "fakefwreader.h"
#include "fakeoriginals.h"

#include <QDir>
#include <QRandomGenerator>
#include <QScopeGuard>
#include <QSettings>
#include <QSignalSpy>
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

// Files of a project; mark: a listed name
FakeMaker::Files marked(Kind kind, const QByteArray &mark)
{
    if (kind == Kind::Bambu)
        return {{"PLA/PLA Basic/" + mark + "/0A000001/x-dump.bin", QByteArray::fromHex("0A000001").leftJustified(1024, 'x')}};
    if (kind != Kind::TigerTag)
        return FakeMaker{mark, {{"Red"}}}.files(kind);
    FakeMaker::Files files = FakeProjects::tigerTag();
    files["database/id_brand.json"].replace("Brand 1\"", mark + '"');
    return files;
}

void save(Kind kind, const QString &folder, const QByteArray &mark, const char *date)
{
    FakeOriginals web;
    web.git[kind].files = marked(kind, mark);
    web.setDate(kind, QString::fromLatin1(date));
    web.save(kind, folder);
}

// The mark an app shows; empty: nothing
QString listed(Kind kind)
{
    if (kind == Kind::Bambu) {
        BambuDumpStore store;
        return store.load() ? store.variants(u"PLA"_s).value(0).section(u" / "_s, 1) : QString();
    }
    if (kind == Kind::TigerTag) {
        TigerTagDb db;
        return db.load() ? corebridge::fromStd(db.tables().brand(1)->name) : QString();
    }
    FilamentDb db(kind);
    return db.load() ? db.manufacturers().first().name : QString();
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

// Address on the server
QString archiveOf(Kind kind)
{
    return QString::fromLatin1(FakeProjects::repository(kind)) + u"/tar.gz/refs/heads/main"_s;
}
QString gitOf(Kind kind)
{
    return QString::fromLatin1(FakeProjects::repository(kind)) + u"/git-upload-pack"_s;
}

// An update that runs to its end
struct Updated
{
    DatabaseUpdate update;
    QStringList log;
    QList<Kind> loaded;
    QString code, message;

    explicit Updated(const FakeFiles &web, int timeoutMs = 5000)
    {
        update.setServer(web.url(), timeoutMs);
        QObject::connect(&update, &DatabaseTransfer::logMessage, &update, [this](const QString &text) { log << text; });
        QObject::connect(&update, &DatabaseTransfer::loaded, &update, [this](Kind kind) { loaded << kind; });
    }
    // false: with code and message
    bool run(const QList<Kind> &kinds = All)
    {
        log.clear();
        loaded.clear();
        QSignalSpy finished(&update, &DatabaseTransfer::finished);
        QString error;
        if (!update.start(kinds, &error))
            qFatal("not started: %s", qPrintable(error));
        if (finished.isEmpty() && !finished.wait(15000))
            qFatal("no end");
        code = update.result().code;
        message = update.result().message;
        return finished.size() == 1 && finished.first().first().toBool() && !update.isRunning();
    }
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
        return v.number(&n) ? QByteArray::number(n, 'g', QLocale::FloatingPointShortest) : "?";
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
    void newerSetWins_data();
    void newerSetWins();
    void unusableSet_data();
    void unusableSet();
    void filamentValues_data();
    void filamentValues();
    void nothingThere();
    void archives();
    void trees_data();
    void trees();
    void numbers();
    void inflates();
    void updatesAll();
    void updateFails_data();
    void updateFails();
    void updateGoesOn();
    void updateNotSaved();
    void updateCancelled();
    void updateBreaksOff();
    void updateClosed();
    void updateFromShipped_data();
    void updateFromShipped();
    void oldIndexGoesFirst();
    void updateOfUnusable_data();
    void updateOfUnusable();
    void updateForBuild();
    void progressTexts();
    void sendsNewest();
    void sendsUsedOnly();
    void sendsWithoutWeb();
    void sendsShipped();
    void sendNotSaved();
    void sendFails_data();
    void sendFails();
    void sendRepeats_data();
    void sendRepeats();
    void sendUnplugged();
    void sendCancelled();
    void notByTwoPrograms();
    void sendRefused();

private:
    QString path(const QString &name) const { return m_dir->filePath(name); }
    QString own() const { return path(u"originals"_s); }
    QString shipped() const { return path(u"shipped"_s); }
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
    qputenv("OMNISPOOL_ORIGINALS_DIR", own().toUtf8());
    qputenv("OMNISPOOL_SHIPPED_ORIGINALS_DIR", shipped().toUtf8());
    qputenv("OMNISPOOL_PROJECTS_URL", "http://127.0.0.1:9/"); // never the real sources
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

void TestDatabases::newerSetWins_data()
{
    QTest::addColumn<Kind>("kind");
    QTest::addColumn<QByteArray>("date"); // of the user's; empty: none
    QTest::addColumn<QString>("mark");
    for (const Kind kind : All) {
        const char *name = osc::database::name(kind);
        QTest::addRow("%s a second newer", name) << kind << QByteArray("2026-12-07T11:08:23Z") << u"User"_s;
        QTest::addRow("%s the same", name) << kind << QByteArray("2026-12-07T11:08:22Z") << u"User"_s;
        QTest::addRow("%s a second older", name) << kind << QByteArray("2026-12-07T11:08:21Z") << u"Program"_s;
        QTest::addRow("%s only the program's", name) << kind << QByteArray() << u"Program"_s;
    }
}

void TestDatabases::newerSetWins()
{
    QFETCH(Kind, kind);
    QFETCH(QByteArray, date);
    QFETCH(QString, mark);
    save(kind, shipped(), "Program", "2026-12-07T11:08:22Z");
    if (!date.isEmpty())
        save(kind, own(), "User", date.constData());
    QCOMPARE(datafiles::sets(kind).size(), date.isEmpty() ? 1 : 2);
    QCOMPARE(listed(kind), mark);
    Databases all;
    QSignalSpy loaded(&all, &Databases::loaded);
    all.load(kind);
    QCOMPARE(loaded.size(), 1);
    QCOMPARE(all.date(kind), u"2026-12-07"_s);
    // Without the program's: the user's
    QVERIFY(QDir(shipped()).removeRecursively());
    QCOMPARE(listed(kind), date.isEmpty() ? QString() : u"User"_s);
}

void TestDatabases::unusableSet_data()
{
    QTest::addColumn<Kind>("kind");
    QTest::addColumn<int>("damage"); // -1: incomplete
    for (const Kind kind : All) {
        const char *name = osc::database::name(kind);
        QTest::addRow("%s incomplete", name) << kind << -1;
        QTest::addRow("%s data cut off", name) << kind << int(FakeOriginals::Damage::Data);
        QTest::addRow("%s index cut off", name) << kind << int(FakeOriginals::Damage::Index);
        QTest::addRow("%s index damaged", name) << kind << int(FakeOriginals::Damage::Contents);
        QTest::addRow("%s data of another load", name) << kind << int(FakeOriginals::Damage::Id);
    }
}

// Newer, but the other one is used
void TestDatabases::unusableSet()
{
    QFETCH(Kind, kind);
    QFETCH(int, damage);
    const auto spoil = [&](const QString &folder) {
        damage < 0 ? FakeOriginals::makeIncomplete(kind, folder) : FakeOriginals::damage(kind, folder, FakeOriginals::Damage(damage));
    };
    save(kind, shipped(), "Program", "2026-12-07T11:08:22Z");
    save(kind, own(), "User", "2026-12-08T11:08:22Z");
    QCOMPARE(listed(kind), u"User"_s);
    spoil(own());
    QCOMPARE(listed(kind), u"Program"_s);
    Databases all;
    all.load(kind);
    QCOMPARE(all.date(kind), u"2026-12-07"_s);
    save(kind, own(), "User", "2026-12-06T11:08:22Z");
    spoil(shipped());
    QCOMPARE(listed(kind), u"User"_s);
    spoil(own());
    QCOMPARE(listed(kind), QString());
}

void TestDatabases::filamentValues_data()
{
    QTest::addColumn<Kind>("kind");
    QTest::newRow("OpenSpool") << Kind::OpenSpool;
    QTest::newRow("OpenPrintTag") << Kind::OpenPrintTag;
}

// The same from both formats
void TestDatabases::filamentValues()
{
    QFETCH(Kind, kind);
    const FakeMaker acme{"Acme \xC3\xA9 's",
                         {{"Red", "asa", "FF0000", {200, 220}, {55, 65}, 1.24, {{250, 90}, {1000, 168.7}}, {1.75, 2.85}},
                          {"Plain", "asa", ""},
                          {"Clear", "asa", "FEFEFFCC", {200, 200}},
                          {"Gloss", "PLA+GLOSS", "010203", {}, {}, 0, {{1000, 0}}},
                          {"Matte", "PLA+MATTE", "010203", {}, {}, 0, {{250, 0}, {1000, 0}}}}};
    FakeOriginals web;
    web.git[kind].files = acme.files(kind);
    web.git[kind].files.insert(FakeMaker{"Zeta", {{"Blue"}}}.files(kind));
    // Nothing to choose from: not listed
    web.git[kind].files.insert(FakeMaker{"Nothing", {}}.files(kind));
    web.save(kind, own());
    FilamentDb db(kind);
    QVERIFY(db.load());
    QCOMPARE(db.productCount(), 6);
    QCOMPARE(db.manufacturers().size(), 2);
    const QString maker = u"Acme \u00e9 's"_s;
    QCOMPARE(db.manufacturers().first().name, maker);
    const ColorEntry *red = db.find(maker.toUpper(), u"ASA"_s, u"Red"_s);
    QVERIFY(red);
    QCOMPARE(red->minTemp, 200);
    QCOMPARE(red->maxTemp, 220);
    QCOMPARE(red->minBed, 55);
    QCOMPARE(red->maxBed, 65);
    QCOMPARE(red->density, 1.24);
    QCOMPARE(red->rgb(), u"FF0000"_s);
    QCOMPARE(red->weights, (QList<int>{250, 1000}));
    QCOMPARE(red->diameters, (QList<double>{1.75, 2.85}));
    QCOMPARE(red->spoolWeights, (QMap<int, double>{{250, 90}, {1000, 168.7}}));
    const ColorEntry *plain = db.find(maker, u"asa"_s, u"Plain"_s);
    QVERIFY(plain && plain->rgb().isEmpty() && plain->minTemp == 0 && plain->density == 0 && plain->weights.isEmpty());
    const ColorEntry *clear = db.find(maker, u"asa"_s, u"Clear"_s);
    QVERIFY(clear && clear->rgb().isEmpty() && clear->minTemp == 200 && clear->maxTemp == 200);
    QCOMPARE(clear->hex, u"FEFEFFCC"_s);
    QVERIFY(!db.find(maker, u"asa"_s, u"Blue"_s));
    // The usual material first
    QCOMPARE(db.materialsOf(maker), (QStringList{u"asa"_s, u"PLA+MATTE"_s, u"PLA+GLOSS"_s}));
    QCOMPARE(openspool::materialForType(u"PLA"_s, db.materialsOf(maker)), u"PLA+MATTE"_s);
}

void TestDatabases::nothingThere()
{
    Databases all;
    QSignalSpy loaded(&all, &Databases::loaded);
    all.load();
    QCOMPARE(loaded.size(), 4);
    for (const Kind kind : All) {
        QVERIFY(all.date(kind).isEmpty());
        QVERIFY(datafiles::sets(kind).isEmpty());
        QCOMPARE(listed(kind), QString());
    }
    QCOMPARE(Databases::titles(All), u"OpenSpool, OpenPrintTag, TigerTag, Bambu Lab"_s);
    QVERIFY(!QDir(own()).exists()); // looking makes no folder
    save(Kind::OpenSpool, own(), "Old", "2026-11-18T00:00:00Z");
    save(Kind::OpenPrintTag, own(), "Older", "2026-12-07T11:08:22Z");
    save(Kind::TigerTag, own(), "Tiger", "2026-01-02T03:04:05Z");
    save(Kind::Bambu, own(), "Black", "2026-12-04T14:42:53Z");
    all.load();
    QCOMPARE(all.date(Kind::OpenSpool), u"2026-11-18"_s);
    QCOMPARE(all.date(Kind::OpenPrintTag), u"2026-12-07"_s);
    QCOMPARE(all.date(Kind::TigerTag), u"2026-01-02"_s);
    QCOMPARE(all.date(Kind::Bambu), u"2026-12-04"_s);
    QCOMPARE(all.openPrintTag()->manufacturers().first().name, u"Older"_s);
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

void TestDatabases::numbers()
{
    for (const char *text : {"0", "1", "-1", "1.24", "168.7", "0.05", "0.001", "0.0001", "1.234567", "0.1234567", "1000000", "123456789.5",
                             "-2.5", "9007199254740991", "0.1", "1e-05"}) {
        double n = 0;
        QVERIFY2(osc::numberFrom(text, &n), text);
        QCOMPARE(n, QByteArray(text).toDouble());
    }
    double n = 0;
    QVERIFY(osc::numberFrom("2.50", &n) && n == 2.5);
    QVERIFY(osc::numberFrom("1000.0", &n) && n == 1000);
    QVERIFY(osc::numberFrom("0.30000000000000004", &n) && n == 0.1 + 0.2);
    for (const char *bad : {"", "-", ".", "1.2.3", "x", "1x"})
        QVERIFY2(!osc::numberFrom(bad, &n), bad);
}

void TestDatabases::inflates()
{
    QByteArray noise(100000, '\0');
    for (char &c : noise)
        c = char(QRandomGenerator::global()->bounded(256));
    const QByteArray tar = FakeArchive(QStringLiteral(PROJECT_VECTORS "/openprinttagdb")).tar();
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

// Only what is newer, and what it changes
void TestDatabases::updatesAll()
{
    FakeOriginals web;
    for (const Kind kind : All)
        web.save(kind, own());
    web.git[Kind::OpenSpool].files.insert(FakeMaker{"3D", {{"Blue"}}}.files(Kind::OpenSpool));
    web.setDate(Kind::OpenSpool, u"2026-12-08T01:02:03Z"_s);
    web.addDump("0A000003");
    web.setDate(Kind::Bambu, u"2026-12-04T14:42:54Z"_s);
    Databases all;
    all.load();
    DatabaseUpdate update;
    update.setServer(web.url(), 5000);
    connect(&update, &DatabaseTransfer::loaded, &all, qOverload<Kind>(&Databases::load));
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
    QString error;
    QVERIFY(update.start(All, &error));
    QVERIFY(update.isRunning());
    QVERIFY(update.start(All, &error)); // not twice
    QVERIFY(finished.wait(10000));
    QCOMPARE(finished.size(), 1);
    QVERIFY2(finished.first().first().toBool(), qPrintable(update.result().message));
    QVERIFY(!update.isRunning());
    QCOMPARE(update.result().changed, (QList<Kind>{Kind::OpenSpool, Kind::Bambu}));
    QCOMPARE(loaded.size(), 2);
    QCOMPARE(all.openSpool()->manufacturers().first().name, u"3D"_s);
    QCOMPARE(all.date(Kind::OpenSpool), u"2026-12-08"_s);
    QCOMPARE(all.date(Kind::Bambu), u"2026-12-04"_s);
    QVERIFY(BambuDumpStore().readDump(u"0A000003"_s).isValid());
    QCOMPARE(log.size(), 4);
    QCOMPARE(log.at(0).first().toString(), u"OpenSpool data updated, as of 2026-12-08."_s);
    QCOMPARE(log.at(1).first().toString(), u"The OpenPrintTag data is up to date, as of 2026-01-02."_s);
    QCOMPARE(log.at(2).first().toString(), u"The TigerTag data is up to date, as of 2026-01-02."_s);
    QCOMPARE(log.at(3).first().toString(), u"Bambu Lab data updated, as of 2026-12-04."_s);
    QVERIFY(texts.contains(u"Loading OpenSpool ..."_s) && texts.contains(u"Loading TigerTag ..."_s));
    QCOMPARE(QDir(own()).entryList(QDir::Files).size(), 8); // no leftovers, no lock
    QCOMPARE(web.git[Kind::Bambu].asked.size(), 3); // two of them for save()

    // Nothing left to do
    Updated again(web);
    web.requests.clear();
    QVERIFY(again.run());
    QVERIFY(again.update.result().changed.isEmpty() && again.loaded.isEmpty());
    QCOMPARE(web.requests, (QStringList{gitOf(Kind::OpenSpool), gitOf(Kind::OpenPrintTag), gitOf(Kind::TigerTag), gitOf(Kind::Bambu)}));
    // From nothing: archives where they are small
    QVERIFY(QDir(own()).removeRecursively());
    web.requests.clear();
    done = total = 0;
    QVERIFY(again.run());
    QCOMPARE(again.loaded, All);
    QCOMPARE(web.requests.first(2), (QStringList{archiveOf(Kind::OpenSpool), archiveOf(Kind::OpenPrintTag)}));
    for (const Kind kind : All)
        QVERIFY(!listed(kind).isEmpty());
    QCOMPARE(TigerTagDb().products(2).size(), 0); // not loaded
    all.load();
    QCOMPARE(all.tigerTag()->productCount(), 20);
    QCOMPARE(corebridge::fromStd(all.tigerTag()->products(2).first().name), u"Color 2"_s);
}

void TestDatabases::updateFails_data()
{
    using Change = std::function<void(FakeOriginals *)>;
    QTest::addColumn<bool>("isFirst"); // an archive, else from git
    QTest::addColumn<Change>("change");
    QTest::addColumn<QString>("code");
    for (const bool isFirst : {true, false}) {
        const char *name = isFirst ? "first" : "newer";
        const QString file = isFirst ? archiveOf(Kind::OpenSpool) : gitOf(Kind::OpenSpool);
        const auto answer = [=](const QByteArray &content) { return Change([=](FakeOriginals *w) { w->files[file] = content; }); };
        QTest::addRow("%s: status 500", name) << isFirst << Change([](FakeOriginals *w) { w->status = 500; }) << u"http"_s;
        QTest::addRow("%s: status 429", name) << isFirst << Change([](FakeOriginals *w) { w->status = 429; }) << u"http"_s;
        QTest::addRow("%s: error page without end", name) << isFirst << Change([](FakeOriginals *w) { w->endless = true; }) << u"http"_s;
        QTest::addRow("%s: not there", name) << isFirst << Change([](FakeOriginals *w) { w->made = {}; }) << u"http"_s;
        QTest::addRow("%s: no server", name) << isFirst << Change([](FakeOriginals *w) { w->close(); }) << u"network"_s;
        QTest::addRow("%s: silent", name) << isFirst << Change([](FakeOriginals *w) { w->silent = true; }) << u"timeout"_s;
        QTest::addRow("%s: breaks off", name) << isFirst << Change([=](FakeOriginals *w) { w->cut = file; }) << u"network"_s;
        QTest::addRow("%s: empty", name) << isFirst << answer("") << u"bad_reply"_s;
        QTest::addRow("%s: a page", name) << isFirst << answer("<html>Try again</html>") << u"bad_reply"_s;
    }
    const auto archive = [](const std::function<void(QByteArray *)> &to) {
        return Change([=](FakeOriginals *w) {
            QByteArray content = FakeArchive::gzip(w->git[Kind::OpenSpool].archive());
            to(&content);
            w->files[archiveOf(Kind::OpenSpool)] = content;
        });
    };
    QTest::newRow("first: cut off") << true << archive([](QByteArray *d) { d->truncate(d->size() / 2); }) << u"bad_reply"_s;
    QTest::newRow("first: damaged") << true << archive([](QByteArray *d) {
        d->replace(d->size() / 2, 100, QByteArray(100, '\xFF'));
    }) << u"bad_reply"_s;
    QTest::newRow("first: no archive in it") << true << archive([](QByteArray *d) {
        *d = FakeArchive::gzip(QByteArray(5000, 'x'));
    }) << u"bad_reply"_s;
    QTest::newRow("first: other project") << true << archive([](QByteArray *d) {
        *d = FakeArchive::gzip(FakeArchive(QStringLiteral(PROJECT_VECTORS "/openprinttagdb")).tar());
    }) << u"bad_reply"_s;
}

// The old files stay
void TestDatabases::updateFails()
{
    constexpr Kind kind = Kind::OpenSpool;
    QFETCH(bool, isFirst);
    QFETCH(std::function<void(FakeOriginals *)>, change);
    QFETCH(QString, code);
    FakeOriginals web;
    if (!isFirst)
        web.save(kind, own());
    const QByteArray old = FakeOriginals::saved(kind, own());
    web.git[kind].files.insert(FakeMaker{"New", {{"Blue"}}}.files(kind));
    web.git[kind].time += 24 * 3600;
    change(&web);
    Updated one(web, 500);
    QVERIFY(!one.run({kind}));
    QCOMPARE(one.code, code);
    QVERIFY(!one.message.isEmpty());
    QVERIFY(one.update.result().changed.isEmpty() && one.loaded.isEmpty() && one.log.isEmpty());
    QCOMPARE(FakeOriginals::saved(kind, own()), old);
    QCOMPARE(QDir(own()).entryList(QDir::Files).size(), isFirst ? 0 : 2);
    QCOMPARE(listed(kind), isFirst ? QString() : u"Acme"_s);
}

void TestDatabases::updateGoesOn()
{
    FakeOriginals web;
    web.files[archiveOf(Kind::OpenSpool)] = "damaged";
    Updated one(web);
    // One is damaged: the next one still comes
    QVERIFY(!one.run({Kind::OpenSpool, Kind::OpenPrintTag}));
    QCOMPARE(one.code, u"bad_reply"_s);
    QVERIFY(one.message.startsWith(u"OpenSpool: "_s));
    QCOMPARE(one.update.result().changed, QList<Kind>{Kind::OpenPrintTag});
    QCOMPARE(one.update.failures().size(), 1);
    // No connection: not asked four times
    web.close();
    QVERIFY(!one.run());
    QCOMPARE(one.code, u"network"_s);
    QVERIFY(one.message.startsWith(u"OpenSpool: "_s) && one.log.isEmpty());
    QCOMPARE(one.update.failures().size(), 1);
    QCOMPARE(one.update.failures().first().kinds, All);
}

void TestDatabases::updateNotSaved()
{
    FakeOriginals web;
    // A file where the folder should be
    write(path(u"file"_s), "x");
    qputenv("OMNISPOOL_ORIGINALS_DIR", path(u"file/originals"_s).toUtf8());
    Updated one(web);
    QVERIFY(!one.run({Kind::OpenSpool}));
    QCOMPARE(one.code, u"save_failed"_s);
    // The program's set cannot be copied
    save(Kind::OpenSpool, shipped(), "Program", "2026-01-01T00:00:00Z");
    web.requests.clear();
    QVERIFY(!one.run({Kind::OpenSpool}));
    QCOMPARE(one.code, u"save_failed"_s);
    QVERIFY(!one.message.isEmpty() && web.requests.isEmpty());
    QCOMPARE(listed(Kind::OpenSpool), u"Program"_s);
    // A folder that cannot be written
    qputenv("OMNISPOOL_ORIGINALS_DIR", own().toUtf8());
    QVERIFY(QDir().mkpath(own()));
    const auto back = qScopeGuard([this] { QFile::setPermissions(own(), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner); });
    QVERIFY(QFile::setPermissions(own(), QFile::ReadOwner | QFile::ExeOwner));
    if (QFile probe(own() + u"/probe"_s); probe.open(QIODevice::WriteOnly))
        QSKIP("This user, or system, writes into every folder");
    QVERIFY(!one.run({Kind::OpenSpool}));
    QCOMPARE(one.code, u"save_failed"_s);
    QCOMPARE(listed(Kind::OpenSpool), u"Program"_s);
}

void TestDatabases::updateCancelled()
{
    FakeOriginals web;
    web.save(Kind::Bambu, own());
    const QByteArray old = FakeOriginals::saved(Kind::Bambu, own());
    web.addDump("0A000003");
    web.git[Kind::Bambu].time += 24 * 3600;
    web.mute = gitOf(Kind::Bambu);
    DatabaseUpdate update;
    update.setServer(web.url(), 60000);
    QSignalSpy finished(&update, &DatabaseTransfer::finished);
    QString error;
    update.cancel(); // nothing runs
    QVERIFY(finished.isEmpty());
    // While it asks, after a whole one
    QVERIFY(update.start({Kind::OpenSpool, Kind::Bambu}, &error));
    QTRY_VERIFY(web.requests.contains(web.mute));
    update.cancel();
    QCOMPARE(finished.size(), 1);
    QVERIFY(!finished.first().first().toBool() && !update.isRunning());
    QCOMPARE(update.result().code, u"cancelled"_s);
    QCOMPARE(update.result().changed, QList<Kind>{Kind::OpenSpool});
    QCOMPARE(FakeOriginals::saved(Kind::Bambu, own()), old);
    QCOMPARE(QDir(own()).entryList(QDir::Files).size(), 4);
    QTest::qWait(50); // nothing goes on
    QCOMPARE(finished.size(), 1);
    web.mute.clear();
    // Between any two steps
    const QString data = own() + u"/bambu.data"_s, index = own() + u"/bambu.index"_s;
    const QByteArray oldData = contents(data), oldIndex = contents(index);
    int steps = 0;
    for (int stopAt = 1; stopAt < 100; ++stopAt) {
        write(data, oldData);
        write(index, oldIndex);
        finished.clear();
        steps = 0;
        const auto watch = connect(&update, &DatabaseTransfer::progress, &update, [&](qint64, qint64 total) {
            if (total > 0 && ++steps == stopAt)
                QMetaObject::invokeMethod(&update, &DatabaseUpdate::cancel, Qt::QueuedConnection);
        });
        QVERIFY(update.start({Kind::Bambu}, &error));
        QVERIFY(finished.wait(10000));
        disconnect(watch);
        QTest::qWait(1);
        QCOMPARE(finished.size(), 1);
        QCOMPARE(listed(Kind::Bambu), u"Black"_s);
        if (update.result().code.isEmpty())
            break;
        QCOMPARE(update.result().code, u"cancelled"_s);
    }
    QVERIFY(steps >= 1);
    QVERIFY(BambuDumpStore().readDump(u"0A000003"_s).isValid());
    QCOMPARE(QDir(own()).entryList(QDir::Files).size(), 4);
}

// What came stays, the rest comes later
void TestDatabases::updateBreaksOff()
{
    FakeOriginals web;
    FakeGit &tiger = web.git[Kind::TigerTag];
    web.save(Kind::TigerTag, own());
    TigerTagDb db;
    QVERIFY(db.load());
    const auto name = [&db](quint16 brand) { return corebridge::fromStd(db.products(brand).value(0).name); };
    for (const char *id : {"3", "12"})
        tiger.files["database/brands/id_" + QByteArray(id) + ".json"].replace("Color", "Colour");
    tiger.time += 24 * 3600;
    const QString last = QString::fromLatin1(FakeProjects::repository(Kind::TigerTag) + '/' + tiger.commit()) + u"/database/brands/id_3.json"_s;
    web.files[last] = "damaged";
    Updated one(web);
    QVERIFY(!one.run({Kind::TigerTag}));
    QCOMPARE(one.code, u"bad_reply"_s);
    QVERIFY(one.loaded.isEmpty());
    // Old date, all readable; before and after loading
    for (int i = 0; i < 2; ++i) {
        QCOMPARE(db.date(), u"2026-01-02"_s);
        QCOMPARE(name(3), u"Color 3"_s);
        QCOMPARE(name(12), u"Colour 12"_s);
        QCOMPARE(db.productCount(), 20);
        QVERIFY(db.load());
    }
    web.files.remove(last);
    web.requests.clear();
    QVERIFY(one.run({Kind::TigerTag}));
    const QStringList asked = web.asked(Kind::TigerTag);
    QCOMPARE(asked.last().section(u'/', 1), u"database/brands/id_3.json"_s);
    QVERIFY(asked.filter(u"id_12"_s).isEmpty());
    QVERIFY(db.load());
    QCOMPARE(db.date(), u"2026-01-03"_s);
    QCOMPARE(name(3), u"Colour 3"_s);
}

// The program ends meanwhile
void TestDatabases::updateClosed()
{
    FakeOriginals web;
    web.mute = QString::fromLatin1(FakeProjects::repository(Kind::TigerTag) + '/' + web.git[Kind::TigerTag].commit())
               + u"/database/brands/index.json"_s; // the last one
    auto update = std::make_unique<DatabaseUpdate>();
    update->setServer(web.url(), 60000);
    QString error;
    QVERIFY(update->start({Kind::TigerTag}, &error));
    QTRY_VERIFY(web.requests.contains(web.mute));
    QTest::qWait(1500); // the others are there
    update.reset();
    QVERIFY(datafiles::sets(Kind::TigerTag).isEmpty()); // not whole
    QCOMPARE(QDir(own()).entryList(QDir::Files), (QStringList{u"tigertag.data"_s, u"tigertag.index"_s})); // no lock
    web.mute.clear();
    web.requests.clear();
    Updated one(web);
    QVERIFY(one.run({Kind::TigerTag}));
    QCOMPARE(web.requests.filter(u"database/"_s).size(), 1);
    QCOMPARE(listed(Kind::TigerTag), u"Brand 1"_s);
}

void TestDatabases::updateFromShipped_data()
{
    using Change = std::function<void(FakeOriginals *)>;
    QTest::addColumn<Change>("change"); // since the program's set
    QTest::addColumn<int>("contents");  // to load
    QTest::addColumn<bool>("isOlder");  // a set of the user is there
    for (const bool isOlder : {false, true}) {
        const char *name = isOlder ? "over an older one" : "first";
        QTest::addRow("%s: a new dump", name) << Change([](FakeOriginals *w) { w->addDump("0A000003"); }) << 1 << isOlder;
        QTest::addRow("%s: only a deletion", name) << Change([](FakeOriginals *w) {
            w->git[Kind::Bambu].files.removeIf([](auto it) { return it.key().contains("0A000002"); });
        }) << 0 << isOlder;
        QTest::addRow("%s: nothing", name) << Change() << 0 << isOlder;
    }
}

// A copy of the program's set goes on
void TestDatabases::updateFromShipped()
{
    QFETCH(std::function<void(FakeOriginals *)>, change);
    QFETCH(int, contents);
    QFETCH(bool, isOlder);
    if (isOlder)
        save(Kind::Bambu, own(), "Older", "2026-01-01T00:00:00Z");
    FakeOriginals web;
    FakeGit &bambu = web.git[Kind::Bambu];
    web.save(Kind::Bambu, shipped());
    const QByteArray before = FakeOriginals::saved(Kind::Bambu, shipped());
    if (change) {
        change(&web);
        bambu.time += 24 * 3600;
    }
    bambu.asked.clear();
    Updated one(web);
    QVERIFY2(one.run({Kind::Bambu}), qPrintable(one.message));
    QCOMPARE(bambu.asked.size(), contents);
    QCOMPARE(one.loaded.size(), change ? 1 : 0);
    QCOMPARE(FakeOriginals::saved(Kind::Bambu, shipped()), before);
    QCOMPARE(datafiles::sets(Kind::Bambu).first().folder, own());
    QCOMPARE(datafiles::sets(Kind::Bambu).first().date, change ? u"2026-01-03T03:04:05Z"_s : u"2026-01-02T03:04:05Z"_s);
    // Without the program's: whole
    QVERIFY(QDir(shipped()).removeRecursively());
    BambuDumpStore store;
    QVERIFY(store.load());
    QCOMPARE(store.totalDumps(), bambu.files.size());
    for (const QString &uid : store.uids(u"PLA"_s, u"PLA Basic / Black"_s))
        QVERIFY(store.readDump(uid).isValid());
}

// Else it may fit the new data
void TestDatabases::oldIndexGoesFirst()
{
    const QString data = own() + u"/openspool.data"_s, index = own() + u"/openspool.index"_s;
    save(Kind::OpenSpool, shipped(), "Program", "2026-12-07T11:08:22Z");
    save(Kind::OpenSpool, own(), "User", "2026-12-06T11:08:22Z");
    // A folder: the data cannot be saved
    QVERIFY(QFile::remove(data) && QDir().mkpath(data));
    QVERIFY(!datafiles::takeShipped(Kind::OpenSpool));
    QVERIFY(!QFile::exists(index));
    QCOMPARE(listed(Kind::OpenSpool), u"Program"_s);
    QVERIFY(QDir().rmdir(data));
    QVERIFY(datafiles::takeShipped(Kind::OpenSpool));
    QCOMPARE(FakeOriginals::saved(Kind::OpenSpool, own()), FakeOriginals::saved(Kind::OpenSpool, shipped()));
    // Newer already, or as old: stays
    for (const char *date : {"2026-12-07T11:08:22Z", "2026-12-08T11:08:22Z"}) {
        save(Kind::OpenSpool, own(), "User", date);
        const QByteArray before = FakeOriginals::saved(Kind::OpenSpool, own());
        QVERIFY(datafiles::takeShipped(Kind::OpenSpool));
        QCOMPARE(FakeOriginals::saved(Kind::OpenSpool, own()), before);
    }
    // Nothing to take
    QVERIFY(QDir(own()).removeRecursively() && QDir(shipped()).removeRecursively());
    QVERIFY(datafiles::takeShipped(Kind::OpenSpool));
    QVERIFY(!QDir(own()).exists());
}

void TestDatabases::updateOfUnusable_data()
{
    unusableSet_data();
}

// Damaged, or half of a first load
void TestDatabases::updateOfUnusable()
{
    QFETCH(Kind, kind);
    QFETCH(int, damage);
    FakeOriginals web;
    web.save(kind, own());
    if (damage < 0)
        FakeOriginals::makeIncomplete(kind, own());
    else
        FakeOriginals::damage(kind, own(), FakeOriginals::Damage(damage));
    QCOMPARE(listed(kind), QString());
    Updated one(web);
    QVERIFY2(one.run({kind}), qPrintable(one.message));
    QCOMPARE(one.loaded, QList<Kind>{kind});
    QVERIFY(!listed(kind).isEmpty());
    QCOMPARE(datafiles::sets(kind).first().date, u"2026-01-02T03:04:05Z"_s);
}

// Another folder, given commits
void TestDatabases::updateForBuild()
{
    FakeOriginals web;
    QMap<Kind, QString> commits;
    for (const Kind kind : All) {
        commits.insert(kind, QString::fromLatin1(web.git[kind].commit()));
        web.git[kind].time += 24 * 3600; // newer ones do not count
    }
    save(Kind::OpenSpool, own(), "User", "2026-12-07T11:08:22Z");
    save(Kind::OpenSpool, shipped(), "Program", "2026-12-08T11:08:22Z");
    const QByteArray before = FakeOriginals::saved(Kind::OpenSpool, own());
    const QString target = path(u"build/data/originals"_s);
    Updated one(web);
    one.update.setTarget(target, commits);
    QVERIFY2(one.run(), qPrintable(one.message));
    QCOMPARE(one.loaded, All);
    QVERIFY(web.requests.filter(u"tar.gz"_s).isEmpty());
    QCOMPARE(QDir(target).entryList(QDir::Files).size(), 8);
    QCOMPARE(FakeOriginals::saved(Kind::OpenSpool, own()), before);
    // Once more: nothing to ask
    web.requests.clear();
    QVERIFY(one.run());
    QVERIFY(one.loaded.isEmpty() && web.requests.isEmpty());
    qputenv("OMNISPOOL_ORIGINALS_DIR", target.toUtf8());
    for (const Kind kind : All) {
        QCOMPARE(datafiles::sets(kind).last().date, u"2026-01-02T03:04:05Z"_s);
        QVERIFY(!listed(kind).isEmpty());
    }
    // No such commit
    commits[Kind::OpenSpool] = QString(40, u'a');
    one.update.setTarget(path(u"other"_s), commits);
    QVERIFY(!one.run({Kind::OpenSpool}));
    QCOMPARE(one.code, u"bad_reply"_s);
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
    Databases all;
    QSignalSpy loaded(&all, &Databases::loaded);
    connect(&sender, &DatabaseTransfer::loaded, &all, qOverload<Kind>(&Databases::load));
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
        loaded.clear();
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
    // This computer shows them, too
    QCOMPARE(loaded.size(), 4);
    QCOMPARE(all.openSpool()->manufacturers().first().name, u"Acme"_s);
    QCOMPARE(all.date(Kind::Bambu), u"2026-01-02"_s);
    // All there now: one small request each
    QVERIFY2(send(), qPrintable(sender.result().message));
    QVERIFY(sender.result().changed.isEmpty() && card.saved.isEmpty() && loaded.isEmpty());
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

// Not what the display leaves unused
void TestDatabases::sendsUsedOnly()
{
    FakeProjects web;
    qputenv("OMNISPOOL_PROJECTS_URL", web.url().toUtf8());
    FakeDataCard card;
    Link link(&card);
    DatabaseSender sender(&link.connection);
    QSignalSpy finished(&sender, &DatabaseTransfer::finished);
    const auto send = [&](const QJsonArray &unused, bool onlyUsed) {
        finished.clear();
        web.requests.clear();
        card.unused = unused;
        QString error;
        return sender.start(All, &error, onlyUsed) && (!finished.isEmpty() || finished.wait(10000)) && finished.size() == 1
               && finished.first().first().toBool();
    };
    const QStringList allNames{u"openspool"_s, u"openprinttag"_s, u"tigertag"_s, u"bambu"_s};
    QVERIFY2(send(QJsonArray::fromStringList(allNames), true), qPrintable(sender.result().message)); // none in use
    QVERIFY(sender.result().changed.isEmpty() && card.saved.isEmpty() && web.requests.isEmpty());
    QVERIFY(send({u"openspool"_s, u"openprinttag"_s, u"bambu"_s, u"later"_s, 7}, true));
    QCOMPARE(sender.result().changed, QList<Kind>{Kind::TigerTag});
    QCOMPARE(card.saved, (QStringList{u"originals/tigertag.data"_s, u"originals/tigertag.index"_s}));
    QVERIFY(!QFile::exists(path(u"originals/bambu.data"_s))); // not loaded, either
    QVERIFY(send({u"openspool"_s, u"openprinttag"_s, u"bambu"_s}, false)); // omnispool-cli database send all
    QCOMPARE(sender.result().changed, (QList<Kind>{Kind::OpenSpool, Kind::OpenPrintTag, Kind::Bambu}));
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
    QVERIFY(datafiles::sets(Kind::TigerTag).isEmpty()); // not all there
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

// Those of the program, too
void TestDatabases::sendsShipped()
{
    FakeOriginals web;
    qputenv("OMNISPOOL_PROJECTS_URL", web.url().toUtf8());
    web.save(Kind::OpenSpool, shipped());
    web.save(Kind::Bambu, shipped());
    const QMap<QByteArray, QByteArray> before = web.git[Kind::Bambu].files;
    web.addDump("0A000003");
    web.git[Kind::Bambu].time += 24 * 3600;
    web.git[Kind::Bambu].asked.clear();
    FakeDataCard card;
    Link link(&card);
    DatabaseSender sender(&link.connection);
    QSignalSpy finished(&sender, &DatabaseTransfer::finished);
    QString error;
    QVERIFY(sender.start({Kind::OpenSpool, Kind::Bambu}, &error));
    QVERIFY(finished.wait(10000));
    QVERIFY2(sender.result().code.isEmpty(), qPrintable(sender.result().message));
    QCOMPARE(sender.result().changed, (QList<Kind>{Kind::OpenSpool, Kind::Bambu}));
    QCOMPARE(web.git[Kind::Bambu].asked.size(), 1);
    verifyOnCard(card, Kind::OpenSpool, web.git[Kind::OpenSpool].files);
    verifyOnCard(card, Kind::Bambu, web.git[Kind::Bambu].files);
    // No connection, no folder to save in
    web.close();
    QVERIFY(QDir(own()).removeRecursively());
    write(path(u"file"_s), "x");
    for (const QString &folder : {own(), path(u"file/originals"_s)}) {
        qputenv("OMNISPOOL_ORIGINALS_DIR", folder.toUtf8());
        card.files.clear();
        finished.clear();
        QVERIFY(sender.start({Kind::Bambu}, &error));
        QVERIFY(finished.wait(10000));
        QVERIFY2(sender.result().code.isEmpty(), qPrintable(sender.result().message));
        QCOMPARE(sender.result().changed, QList<Kind>{Kind::Bambu});
        verifyOnCard(card, Kind::Bambu, before);
    }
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
    QSignalSpy messages(&link.connection, &ReaderConnection::logMessage);
    QVERIFY(sender.start({Kind::Bambu}, &error));
    QVERIFY(finished.wait(10000));
    QVERIFY2(finished.first().first().toBool(), qPrintable(sender.result().message));
    verifyOnCard(card, Kind::Bambu, web.git[Kind::Bambu].files);
    QCOMPARE(card.starts, starts);
    QCOMPARE(sender.result().changed, QList<Kind>{Kind::Bambu});
    // Done again: no "Timeout" beside the progress
    for (const QList<QVariant> &said : std::as_const(messages))
        QVERIFY2(!said.first().toString().contains(u"Timeout"_s), qPrintable(said.first().toString()));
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
    web.mute = archiveOf(Kind::OpenPrintTag);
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
void TestDatabases::notByTwoPrograms()
{
    FakeProjects web;
    qputenv("OMNISPOOL_PROJECTS_URL", web.url().toUtf8());
    web.mute = gitOf(Kind::Bambu);
    FakeDataCard card, otherCard;
    Link link(&card), otherLink(&otherCard);
    DatabaseSender sender(&link.connection), other(&otherLink.connection);
    DatabaseUpdate update, second;
    QSignalSpy finished(&other, &DatabaseTransfer::finished), updated(&update, &DatabaseTransfer::finished);
    const QString message = u"Another OmniSpool program is loading or sending databases. Try again later."_s;
    const auto refused = [&] {
        finished.clear();
        QString error;
        return other.start(All, &error) && finished.wait(10000) && other.result().code == u"busy"_s
               && other.result().message == message && otherCard.starts == 0 && !other.isRunning()
               && !otherLink.connection.processes()->isActive();
    };
    // While one sends
    QString error;
    QVERIFY(sender.start({Kind::Bambu}, &error));
    QTRY_VERIFY(web.requests.contains(web.mute));
    QVERIFY(!update.start(All, &error));
    QCOMPARE(error, message);
    QVERIFY(!update.isRunning() && updated.isEmpty());
    QVERIFY(refused());
    sender.cancel();
    // While one loads
    web.requests.clear();
    QVERIFY(update.start({Kind::Bambu}, &error));
    QTRY_VERIFY(web.requests.contains(web.mute));
    error.clear();
    QVERIFY(!second.start(All, &error));
    QCOMPARE(error, message);
    QVERIFY(refused());
    // Another folder is free
    second.setTarget(path(u"build"_s), {});
    QVERIFY(second.start({Kind::OpenSpool}, &error));
    second.cancel();
    update.cancel();
    // Free again, also after its end
    web.mute.clear();
    finished.clear();
    QVERIFY(other.start(All, &error));
    QVERIFY(finished.wait(10000));
    QVERIFY2(finished.first().first().toBool(), qPrintable(other.result().message));
    updated.clear();
    QVERIFY(update.start(All, &error));
    QVERIFY(updated.wait(10000));
    QVERIFY(second.start({Kind::OpenSpool}, &error));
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

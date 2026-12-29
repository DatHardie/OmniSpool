#include "core/corebridge.h"
#include "core/databases.h"
#include "core/databaseupdate.h"
#include "core/tigertagdb.h"
#include "fakefiles.h"
#include "tigerpack.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
namespace db = osc::tigerdb;

namespace {

QByteArray contents(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

// Files of tests/tigertag/source, changed at will
class FakeSource : public FakeFiles
{
public:
    FakeSource()
    {
        const QDir dir(QStringLiteral(TIGERTAG_VECTORS "/source/database"));
        QDirIterator it(dir.path(), QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString path = it.next();
            files.insert(dir.relativeFilePath(path), contents(path));
        }
    }

    // As the source does: new date, new checksums
    void change(const QString &date, const QString &brand, const QByteArray &from, const QByteArray &to)
    {
        const auto hash = [](const QByteArray &d) {
            return QCryptographicHash::hash(d, QCryptographicHash::Sha256).toHex();
        };
        QByteArray &index = files[u"brands/index.json"_s];
        QByteArray &file = files[u"brands/"_s + brand];
        const QByteArray old = hash(file), size = "\"bytes\": " + QByteArray::number(file.size());
        file.replace(from, to);
        index.replace(old, hash(file)).replace(size, "\"bytes\": " + QByteArray::number(file.size()));
        const QByteArray catalog = hash(date.toUtf8());
        QByteArray &manifest = files[u"manifest.json"_s];
        const qsizetype at = index.indexOf("sourceSha256\": \"") + 16;
        const QByteArray before = index.mid(at, 64);
        index.replace(before, catalog);
        manifest.replace(before, catalog);
        const qsizetype when = manifest.indexOf("generatedAt\": \"") + 15;
        manifest.replace(when, manifest.indexOf('"', when) - when, date.toUtf8());
    }
    // A table, with its new size and checksum
    void changeTable(const QString &name, const QByteArray &from, const QByteArray &to)
    {
        const auto hash = [](const QByteArray &d) {
            return QCryptographicHash::hash(d, QCryptographicHash::Sha256).toHex();
        };
        QByteArray &file = files[name], &manifest = files[u"manifest.json"_s];
        const QByteArray old = hash(file), size = "\"bytes\": " + QByteArray::number(file.size());
        file.replace(from, to);
        manifest.replace(old, hash(file)).replace(size, "\"bytes\": " + QByteArray::number(file.size()));
    }
};

// The app's data, updated file by file
struct OwnData
{
    Databases all;
    DatabaseUpdate update{&all};

    explicit OwnData(const FakeSource &source, int timeoutMs = 5000)
    {
        update.setSource(source.url(), timeoutMs, DatabaseUpdate::Origin::Projects);
    }
    TigerTagDb *db() const { return all.tigerTag(); }
    TigerTagDb *operator->() const { return all.tigerTag(); }
    void start() { update.start({osc::database::Kind::TigerTag}); }
};

struct Result
{
    bool ok = false, changed = false;
    QString code, message;
};

Result updated(OwnData *data)
{
    QSignalSpy finished(&data->update, &DatabaseTransfer::finished), log(&data->update, &DatabaseTransfer::logMessage);
    data->start();
    if (finished.isEmpty() && !finished.wait(15000))
        return {false, false, u"no signal"_s, {}};
    const DatabaseTransfer::Result &r = data->update.result();
    return {finished.first().first().toBool(), !r.changed.isEmpty(), r.code,
            log.isEmpty() ? r.message : log.first().first().toString()};
}

using PackFiles = tigerpack::Files;
using tigerpack::build;

PackFiles packFiles()
{
    return tigerpack::files(QStringLiteral(TIGERTAG_VECTORS "/expected"));
}

// Loads a package as app and display do
struct PackLoad
{
    PackFiles saved;
    QByteArray fails; // this step at the last file
    QByteArray hash;  // empty: the right one
    std::string lacks; // this file is not there
    qsizetype piece = 1000;
    osc::database::Loader::Next last;
    bool changed = false;

    void run(const QByteArray &raw, const std::string &have = {})
    {
        using namespace osc::database;
        QByteArray name, content;
        const auto works = [&](const char *step) { return fails != step || name != "index.tsv"; };
        Loader::Store store;
        store.begin = [&](const std::string &n) {
            name = QByteArray::fromStdString(n);
            content.clear();
            return works("begin");
        };
        store.write = [&](std::string_view data) {
            content.append(data.data(), qsizetype(data.size()));
            return works("write");
        };
        store.commit = [&] {
            if (works("commit"))
                saved.append({name, content});
            return works("commit");
        };
        store.exists = [&](const std::string &n) { return n != lacks; };
        osc::tigerdb::Tables tables;
        if (!have.empty())
            osc::tigerdb::parseTables(packFiles().last().second.toStdString(), &tables);
        const auto loader = makeLoader(Kind::TigerTag, corebridge::parseJsonObject, store, have, tables, Origin::Branch);
        changed = false;
        last = loader->start();
        const QByteArray sum = hash.isEmpty() ? QCryptographicHash::hash(raw, QCryptographicHash::Sha256).toHex() : hash;
        const QByteArray index = R"({"tigertag":{"file":"tigertag-0123.z","packed":500,"date":"2026-01-02T03:04:05Z","size":)"
                                 + QByteArray::number(raw.size()) + R"(,"sha256":")" + sum + "\"}}";
        loader->data(index.constData(), std::size_t(index.size()));
        last = loader->fetched();
        if (last.kind != Loader::Next::Kind::Fetch)
            return;
        bool more = true;
        for (qsizetype at = 0; more && at < raw.size(); at += piece)
            more = loader->data(raw.constData() + at, std::size_t(std::min(piece, raw.size() - at)));
        last = loader->fetched();
        changed = loader->changed();
    }
};

} // namespace

class TestTigerTagDb : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void shippedData();
    void updateAll();
    void updateChanged();
    void updateFails_data();
    void updateFails();
    void updateSkipsRows();
    void updateWithoutProducts();
    void updateNotSaved();
    void updateCancelled();
    void updateClosed();
    void updateErrorPage();
    void updateContinuesShipped();
    void packageLoads();
    void packageRefused_data();
    void packageRefused();
    void packageNotSaved();
    void olderOwnData();
    void parseInvalid();
    void colorCounts();
    void materialValues();

private:
    QString own(const QString &name) const { return m_dir->filePath(name); }

    std::unique_ptr<QTemporaryDir> m_dir;
};

// Its values replace all, other fields stay
void TestTigerTagDb::materialValues()
{
    db::Material m;
    m.nozzleMin = 190;
    m.nozzleMax = 0xFFFF;
    m.dryTemp = 55;
    m.dryTime = 8;
    m.bedMin = 50;
    m.bedMax = 255;
    osc::tiger::Data d = osc::tiger::ownData();
    d.measure = 1000;
    db::fillFromMaterial(&d, m);
    QCOMPARE(int(d.nozzleMin), 190);
    QCOMPARE(int(d.nozzleMax), 0xFFFF);
    QCOMPARE(int(d.dryTemp), 55);
    QCOMPARE(int(d.dryTime), 8);
    QCOMPARE(int(d.bedMin), 50);
    QCOMPARE(int(d.bedMax), 255);
    QCOMPARE(d.measure, 1000u);
    // None recommended: not given
    db::fillFromMaterial(&d, db::Material());
    QCOMPARE(int(d.nozzleMax), 0);
    QCOMPARE(int(d.bedMax), 0);
}

void TestTigerTagDb::init()
{
    m_dir = std::make_unique<QTemporaryDir>();
    qputenv("OMNISPOOL_TIGERTAG_DIR", m_dir->path().toUtf8());
    // No shipped data beside the program
    qputenv("OMNISPOOL_TIGERTAG_DATA", m_dir->filePath(u"none"_s).toUtf8());
}

// Every line readable, every number known
void TestTigerTagDb::shippedData()
{
    qputenv("OMNISPOOL_TIGERTAG_DATA", OMNISPOOL_SOURCE_DATA "/tigertag");
    TigerTagDb data;
    QVERIFY(data.load());
    const db::Tables &t = data.tables();
    QCOMPARE(QByteArray::fromStdString(db::tablesText(t)), contents(QStringLiteral(OMNISPOOL_SOURCE_DATA "/tigertag/index.tsv")).replace("\r\n", "\n"));
    QVERIFY(QDate::fromString(data.date(), Qt::ISODate).isValid());
    for (const db::BrandFile &f : t.files) {
        QVERIFY2(t.brand(f.brand), f.source.c_str());
        const QList<db::Product> products = data.products(f.brand);
        QVERIFY2(products.size() == f.products, f.source.c_str());
        QByteArray text;
        for (const db::Product &p : products) {
            QVERIFY(t.material(p.data.material) && t.aspect(p.data.aspect1));
            QVERIFY(!p.name.empty() && !p.series.empty());
            text += QByteArray::fromStdString(db::productLine(p));
        }
        QCOMPARE(text, contents(QStringLiteral(OMNISPOOL_SOURCE_DATA "/tigertag/")
                                + QString::fromStdString(db::fileName(f.brand))).replace("\r\n", "\n"));
    }
    QVERIFY(data.productCount() > 30000);
    QVERIFY(data.products(12345).isEmpty());
}

// Same result as tools/parsers/tigertag.py
void TestTigerTagDb::updateAll()
{
    FakeSource source;
    OwnData data(source);
    QVERIFY(!data->load());
    QSignalSpy progress(&data.update, &DatabaseTransfer::progress);
    const Result r = updated(&data);
    QVERIFY2(r.ok && r.changed, qPrintable(r.message));
    QVERIFY(r.code.isEmpty());
    QVERIFY(r.message.contains(u"11 products"_s) && r.message.contains(u"2026-01-02"_s));
    const qint64 total = progress.last().at(1).toLongLong();
    QCOMPARE(total, source.files.value(u"brands/id_acme.json"_s).size() + source.files.value(u"brands/id_beta-2.json"_s).size());
    QCOMPARE(progress.last().at(0).toLongLong(), total);
    const QDir expected(QStringLiteral(TIGERTAG_VECTORS "/expected"));
    const QStringList names = expected.entryList(QDir::Files);
    QCOMPARE(names, (QStringList{u"1.tsv"_s, u"2.tsv"_s, u"index.tsv"_s}));
    for (const QString &name : names)
        QCOMPARE(contents(own(name)), contents(expected.filePath(name)));
    QCOMPARE(QDir(m_dir->path()).entryList(QDir::Files), names); // no leftovers
    // Now and after the next start
    TigerTagDb next;
    QVERIFY(next.load());
    for (TigerTagDb *d : {data.db(), &next}) {
        QCOMPARE(d->productCount(), 11);
        const auto p = d->product(1, 4294700419u);
        QVERIFY(p);
        QCOMPARE(QString::fromStdString(p->name), u"Big \"number\" {x]"_s);
        QCOMPARE(p->data.measure, 1000u);
        QCOMPARE(int(p->data.brand), 1);
        QVERIFY(p->data.kind == osc::tiger::Kind::Plus && p->data.product == 4294700419u);
        QVERIFY(!d->product(2, 4294700419u));
    }
}

void TestTigerTagDb::updateChanged()
{
    FakeSource source;
    OwnData data(source);
    QVERIFY(updated(&data).ok);
    // Nothing new: one request
    source.requests.clear();
    Result r = updated(&data);
    QVERIFY(r.ok && !r.changed);
    QCOMPARE(source.requests, QStringList{u"manifest.json"_s});
    // One brand changed: only that one
    source.change(u"2026-02-03T00:00:00Z"_s, u"id_beta-2.json"_s, "White", "Snow white");
    source.requests.clear();
    r = updated(&data);
    QVERIFY2(r.ok && r.changed, qPrintable(r.message));
    QCOMPARE(source.requests.last(), u"brands/id_beta-2.json"_s);
    QCOMPARE(source.requests.size(), 6);
    QCOMPARE(QString::fromStdString(data->products(2).first().name), u"Snow white"_s);
    QCOMPARE(data->date(), u"2026-02-03"_s);
    QCOMPARE(data->productCount(), 11);
    // A missing file is loaded again
    QVERIFY(QFile::remove(own(u"1.tsv"_s)));
    source.requests.clear();
    QVERIFY(updated(&data).ok);
    QCOMPARE(source.requests.last(), u"brands/id_acme.json"_s);
    QCOMPARE(data->products(1).size(), 10);
}

void TestTigerTagDb::updateFails_data()
{
    using Change = std::function<void(FakeSource *)>;
    QTest::addColumn<Change>("change");
    QTest::addColumn<QString>("code");
    const auto replace = [](const char *file, const char *from, const char *to) {
        return Change([=](FakeSource *s) { s->files[QString::fromLatin1(file)].replace(from, to); });
    };
    QTest::newRow("status 500") << Change([](FakeSource *s) { s->status = 500; }) << u"http"_s;
    QTest::newRow("status 403 with a page") << Change([](FakeSource *s) { s->status = 403; }) << u"http"_s;
    QTest::newRow("brand file missing") << Change([](FakeSource *s) { s->files.remove(u"brands/id_acme.json"_s); }) << u"http"_s;
    QTest::newRow("no server") << Change([](FakeSource *s) { s->close(); }) << u"network"_s;
    QTest::newRow("silent") << Change([](FakeSource *s) { s->silent = true; }) << u"timeout"_s;
    QTest::newRow("breaks off") << Change([](FakeSource *s) { s->cut = u"brands/id_acme.json"_s; }) << u"network"_s;
    QTest::newRow("manifest no JSON") << Change([](FakeSource *s) { s->files[u"manifest.json"_s] = "<html>"; }) << u"bad_reply"_s;
    QTest::newRow("manifest without files") << replace("manifest.json", "\"files\"", "\"other\"") << u"bad_reply"_s;
    QTest::newRow("manifest without date") << replace("manifest.json", "generatedAt", "other") << u"bad_reply"_s;
    QTest::newRow("other version") << replace("brands/index.json", "sourceSha256\": \"", "sourceSha256\": \"0") << u"bad_reply"_s;
    QTest::newRow("path as file name") << replace("brands/index.json", "id_acme.json", "../acme.json") << u"bad_reply"_s;
    QTest::newRow("table changed") << replace("id_material.json", "PLA+", "PLA-") << u"bad_reply"_s;
    QTest::newRow("table longer") << replace("id_aspect.json", "Basic", "Basic one") << u"bad_reply"_s;
    QTest::newRow("table far too long") << Change([](FakeSource *s) {
        s->changeTable(u"id_aspect.json"_s, "]", QByteArray(600000, ' ') + "]");
    }) << u"bad_reply"_s;
    QTest::newRow("products in other fields") << Change([](FakeSource *s) {
        s->change(u"2026-02-03T00:00:02Z"_s, u"id_acme.json"_s, "RFID_Data", "RFID");
    }) << u"bad_reply"_s;
    QTest::newRow("brand changed") << replace("brands/id_acme.json", "Black", "Blank") << u"bad_reply"_s;
    QTest::newRow("brand longer") << replace("brands/id_acme.json", "Black", "Blackest") << u"bad_reply"_s;
    QTest::newRow("brand shorter") << replace("brands/id_beta-2.json", "White", "") << u"bad_reply"_s;
}

// Old data stays, except brands already loaded
void TestTigerTagDb::updateFails()
{
    QFETCH(std::function<void(FakeSource *)>, change);
    QFETCH(QString, code);
    FakeSource source;
    OwnData data(source, 1000);
    QVERIFY(updated(&data).ok);
    const QByteArray index = contents(own(u"index.tsv"_s)), acme = contents(own(u"1.tsv"_s));
    source.change(u"2026-02-03T00:00:00Z"_s, u"id_acme.json"_s, "Half", "Half a kilo");
    source.change(u"2026-02-03T00:00:01Z"_s, u"id_beta-2.json"_s, "2.85", "2.86");
    const auto files = source.files;
    change(&source);
    const Result r = updated(&data);
    QVERIFY(!r.ok && !r.changed);
    QCOMPARE(r.code, code);
    QVERIFY(!r.message.isEmpty());
    QVERIFY(!data.update.isRunning());
    // The second brand failed: the first one stays
    const bool part = QByteArray(QTest::currentDataTag()) == "brand shorter";
    QCOMPARE(contents(own(u"index.tsv"_s)) != index, part);
    QCOMPARE(contents(own(u"1.tsv"_s)) != acme, part);
    QCOMPARE(data->date(), u"2026-01-02"_s);
    QCOMPARE(data->products(1).size(), 10);
    QCOMPARE(QDir(m_dir->path()).entryList(QDir::Files).size(), 3);
    if (!part)
        return;
    QCOMPARE(QString::fromStdString(data->products(1).at(2).name), u"Half a kilo"_s);
    // The next update loads only the rest
    source.files = files;
    source.requests.clear();
    QVERIFY(updated(&data).ok);
    QVERIFY(!source.requests.contains(u"brands/id_acme.json"_s));
    QCOMPARE(source.requests.last(), u"brands/id_beta-2.json"_s);
    QCOMPARE(data->date(), u"2026-02-03"_s);
}

// One unusable row is no reason to stop
void TestTigerTagDb::updateSkipsRows()
{
    FakeSource source;
    source.changeTable(u"id_brand.json"_s, "Acme  3D", " ");
    OwnData data(source);
    const Result r = updated(&data);
    QVERIFY2(r.ok && r.changed, qPrintable(r.message));
    QVERIFY(!data->tables().brand(1));
    QVERIFY(data->tables().brand(2));
    QCOMPARE(data->productCount(), 11);
}

// First data without one readable product
void TestTigerTagDb::updateWithoutProducts()
{
    FakeSource source;
    source.change(u"2026-02-03T00:00:00Z"_s, u"id_acme.json"_s, "RFID_Data", "RFID");
    source.change(u"2026-02-03T00:00:01Z"_s, u"id_beta-2.json"_s, "RFID_Data", "RFID");
    OwnData data(source);
    const Result r = updated(&data);
    QVERIFY(!r.ok && !r.changed);
    QCOMPARE(r.code, u"bad_reply"_s);
    QVERIFY(!QFile::exists(own(u"index.tsv"_s)));
}

void TestTigerTagDb::updateNotSaved()
{
    FakeSource source;
    // A file where the folder should be
    QFile file(own(u"file"_s));
    QVERIFY(file.open(QIODevice::WriteOnly));
    qputenv("OMNISPOOL_TIGERTAG_DIR", own(u"file"_s).toUtf8());
    OwnData data(source);
    const Result r = updated(&data);
    QVERIFY(!r.ok);
    QCOMPARE(r.code, u"save_failed"_s);
    QVERIFY(source.requests.isEmpty());
}

void TestTigerTagDb::updateCancelled()
{
    FakeSource source;
    source.silent = true;
    OwnData data(source, 60000);
    QSignalSpy spy(&data.update, &DatabaseTransfer::finished);
    data.start();
    data.start(); // already running
    QTRY_COMPARE(source.requests.size(), 1);
    data.update.cancel();
    QVERIFY(!data.update.isRunning());
    QCOMPARE(data.update.result().code, u"cancelled"_s);
    QTest::qWait(50);
    QCOMPARE(spy.size(), 1);
    source.silent = false;
    QVERIFY(updated(&data).ok);
    // Between two brands: the first one stays
    source.change(u"2026-02-03T00:00:00Z"_s, u"id_acme.json"_s, "Half", "Half a kilo");
    source.change(u"2026-02-03T00:00:01Z"_s, u"id_beta-2.json"_s, "2.85", "2.86");
    source.mute = u"brands/id_beta-2.json"_s;
    source.requests.clear();
    data.start();
    QTRY_VERIFY(source.requests.contains(source.mute));
    data.update.cancel();
    TigerTagDb next;
    QVERIFY(next.load());
    for (TigerTagDb *d : {data.db(), &next}) {
        QCOMPARE(d->date(), u"2026-01-02"_s);
        QCOMPARE(QString::fromStdString(d->products(1).at(2).name), u"Half a kilo"_s);
    }
    source.mute.clear();
    source.requests.clear();
    QVERIFY(updated(&data).ok);
    QVERIFY(!source.requests.contains(u"brands/id_acme.json"_s));
    QCOMPARE(data->date(), u"2026-02-03"_s);
}

// The program ends meanwhile: the first brand stays
void TestTigerTagDb::updateClosed()
{
    FakeSource source;
    source.mute = u"brands/id_beta-2.json"_s;
    auto all = std::make_unique<Databases>();
    auto update = std::make_unique<DatabaseUpdate>(all.get());
    update->setSource(source.url(), 60000, DatabaseUpdate::Origin::Projects);
    update->start({osc::database::Kind::TigerTag});
    QTRY_VERIFY(source.requests.contains(source.mute));
    all.reset(); // as the main window ends
    update.reset();
    TigerTagDb next;
    QVERIFY(next.load());
    QCOMPARE(next.productCount(), 10);
    QCOMPARE(QDir(m_dir->path()).entryList(QDir::Files), (QStringList{u"1.tsv"_s, u"index.tsv"_s}));
}

// Ends without waiting for the rest
void TestTigerTagDb::updateErrorPage()
{
    FakeSource source;
    source.endless = true;
    OwnData data(source, 60000);
    const Result r = updated(&data);
    QVERIFY(!r.ok);
    QCOMPARE(r.code, u"http"_s);
}

// The first update stops: its brands count, too
void TestTigerTagDb::updateContinuesShipped()
{
    qputenv("OMNISPOOL_TIGERTAG_DATA", TIGERTAG_VECTORS "/expected");
    FakeSource source;
    source.change(u"2026-02-03T00:00:00Z"_s, u"id_acme.json"_s, "Half", "Half a kilo");
    source.change(u"2026-02-03T00:00:01Z"_s, u"id_beta-2.json"_s, "2.85", "2.86");
    source.mute = u"brands/id_beta-2.json"_s;
    OwnData data(source, 60000);
    QVERIFY(data->load());
    data.start();
    QTRY_VERIFY(source.requests.contains(source.mute));
    data.update.cancel();
    TigerTagDb next;
    QVERIFY(next.load());
    for (TigerTagDb *d : {data.db(), &next}) {
        QCOMPARE(d->date(), u"2026-01-02"_s);
        QCOMPARE(QString::fromStdString(d->products(1).at(2).name), u"Half a kilo"_s);
        QCOMPARE(d->products(2).size(), 1); // of the program
    }
    source.mute.clear();
    source.requests.clear();
    QVERIFY(updated(&data).ok);
    QVERIFY(!source.requests.contains(u"brands/id_acme.json"_s));
    QCOMPARE(source.requests.last(), u"brands/id_beta-2.json"_s);
    QCOMPARE(data->date(), u"2026-02-03"_s);
}

// Same files as one by one
void TestTigerTagDb::packageLoads()
{
    using Kind = osc::database::Loader::Next::Kind;
    const PackFiles files = packFiles();
    const QByteArray raw = build(files);
    for (const qsizetype piece : {qsizetype(1), qsizetype(29), raw.size()}) {
        PackLoad load;
        load.piece = piece;
        load.run(raw, "2026-01-01");
        QVERIFY2(load.last.kind == Kind::Finished, load.last.code.c_str());
        QVERIFY(load.changed);
        QCOMPARE(load.saved, files); // the index last
        load.saved.clear();
        load.run(raw, "2026-01-02T03:04:05Z");
        QVERIFY(load.last.kind == Kind::Finished && !load.changed && load.saved.isEmpty());
        load.lacks = "2.tsv"; // loaded again without newer data
        load.run(raw, "2026-01-02T03:04:05Z");
        QVERIFY(load.last.kind == Kind::Finished && load.changed);
        QCOMPARE(load.saved, files);
    }
    // A brand without products
    PackFiles empty = files;
    empty[0].second.clear();
    PackLoad load;
    load.run(build(empty));
    QVERIFY(load.last.kind == Kind::Finished);
    QCOMPARE(load.saved, empty);
    // Loading single files goes on from here
    for (const auto &[name, content] : files) {
        QFile f(own(QString::fromLatin1(name)));
        QVERIFY(f.open(QIODevice::WriteOnly) && f.write(content) == content.size());
    }
    FakeSource source;
    OwnData data(source);
    QVERIFY(data->load());
    const Result r = updated(&data);
    QVERIFY(r.ok && !r.changed);
    QCOMPARE(source.requests, QStringList{u"manifest.json"_s});
}

void TestTigerTagDb::packageRefused_data()
{
    QTest::addColumn<QByteArray>("raw");
    QTest::addColumn<QByteArray>("hash");
    QTest::addColumn<int>("saved"); // brands before the fault
    const PackFiles files = packFiles();
    const QByteArray good = build(files);
    const auto named = [&](const char *name) {
        PackFiles changed = files;
        changed[1].first = name;
        return build(changed);
    };
    const auto sized = [&](const char *size) {
        return QByteArray(good).replace("\n2.tsv\t" + QByteArray::number(files[1].second.size()), QByteArray("\n2.tsv\t") + size);
    };
    QTest::newRow("other hash") << good << QByteArray(64, '0') << 2;
    QTest::newRow("other format") << QByteArray(good).replace("OSTIGER1", "OSTIGER2") << QByteArray() << 0;
    QTest::newRow("only the head") << good.first(28) << QByteArray() << 0;
    QTest::newRow("half the head") << good.first(10) << QByteArray() << 0;
    QTest::newRow("index cut off") << good.chopped(1) << QByteArray() << 2;
    const auto indexed = [&](const char *old, const char *now) {
        PackFiles changed = files;
        changed[2].second.replace(old, now);
        return build(changed);
    };
    QTest::newRow("index not readable") << indexed("file\t2\t", "file\t70000\t") << QByteArray() << 2;
    QTest::newRow("index of another version") << indexed("tigertag\t", "tigertag\t9") << QByteArray() << 2;
    QTest::newRow("index empty") << build({files[0], files[1], {"index.tsv", ""}}) << QByteArray() << 2;
    QTest::newRow("index too large") << build({files[0], files[1], {"index.tsv", QByteArray(300000, 'x')}}) << QByteArray() << 2;
    QTest::newRow("without index") << build(files.first(2)) << QByteArray() << 2;
    QTest::newRow("data behind the index") << good + "3.tsv\t0\n" << QByteArray() << 2;
    QTest::newRow("path as name") << named("../2.tsv") << QByteArray() << 1;
    QTest::newRow("absolute path") << named("/2.tsv") << QByteArray() << 1;
    QTest::newRow("letters as name") << named("b.tsv") << QByteArray() << 1;
    QTest::newRow("other file") << named("2.txt") << QByteArray() << 1;
    QTest::newRow("no name") << named("") << QByteArray() << 1;
    QTest::newRow("long line") << named(QByteArray(200, '1').constData()) << QByteArray() << 1;
    QTest::newRow("no size") << sized("") << QByteArray() << 1;
    QTest::newRow("negative size") << sized("-1") << QByteArray() << 1;
    QTest::newRow("size no number") << sized("12x") << QByteArray() << 1;
    QTest::newRow("size too large") << sized("99999999") << QByteArray() << 1;
    QTest::newRow("size far too large") << sized("99999999999999999999") << QByteArray() << 1;
}

// The old index stays: all is repeated
void TestTigerTagDb::packageRefused()
{
    QFETCH(QByteArray, raw);
    QFETCH(QByteArray, hash);
    QFETCH(int, saved);
    for (const qsizetype piece : {qsizetype(1), raw.size()}) {
        PackLoad load;
        load.hash = hash;
        load.piece = piece;
        load.run(raw);
        QVERIFY(load.last.kind == osc::database::Loader::Next::Kind::Failed && !load.changed);
        QCOMPARE(load.last.code, "bad_reply");
        QCOMPARE(load.saved, packFiles().first(saved));
    }
}

void TestTigerTagDb::packageNotSaved()
{
    for (const char *step : {"begin", "write", "commit"}) {
        PackLoad load;
        load.fails = step;
        load.run(build(packFiles()));
        QVERIFY(load.last.kind == osc::database::Loader::Next::Kind::Failed && !load.changed);
        QCOMPARE(load.last.code, "save_failed");
        QCOMPARE(load.saved, packFiles().first(2));
    }
}

// A newer program wins over an old update
void TestTigerTagDb::olderOwnData()
{
    FakeSource source;
    {
        OwnData data(source);
        QVERIFY(updated(&data).ok);
    }
    QTemporaryDir shipped;
    const auto copy = [&](const QByteArray &from, const QByteArray &to) {
        for (const QString &name : {u"index.tsv"_s, u"1.tsv"_s, u"2.tsv"_s}) {
            QFile f(shipped.filePath(name));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(contents(own(name)).replace(from, to));
        }
    };
    copy("2026-01-02", "2026-01-01");
    qputenv("OMNISPOOL_TIGERTAG_DATA", shipped.path().toUtf8());
    OwnData data(source);
    QVERIFY(data->load());
    QCOMPARE(data->date(), u"2026-01-02"_s);
    copy("2026-01-02", "2026-01-03");
    QFile stale(shipped.filePath(u"2.tsv"_s));
    QVERIFY(stale.open(QIODevice::WriteOnly));
    stale.write(contents(own(u"2.tsv"_s)).replace("White", "Newer"));
    stale.close();
    QVERIFY(data->load());
    QCOMPARE(data->date(), u"2026-01-03"_s);
    QCOMPARE(QString::fromStdString(data->products(2).first().name), u"Newer"_s);
    // The update builds on it, drops old files
    source.change(u"2026-02-03T00:00:00Z"_s, u"id_acme.json"_s, "Half", "Half a kilo");
    QVERIFY(updated(&data).changed);
    QVERIFY(!QFile::exists(own(u"2.tsv"_s)));
    QCOMPARE(QString::fromStdString(data->products(2).first().name), u"Newer"_s);
    QCOMPARE(QString::fromStdString(data->products(1).at(2).name), u"Half a kilo"_s);
}

void TestTigerTagDb::parseInvalid()
{
    const std::string good = contents(QStringLiteral(TIGERTAG_VECTORS "/expected/index.tsv")).toStdString();
    db::Tables t;
    QVERIFY(db::parseTables(good, &t));
    QCOMPARE(db::tablesText(t), good);
    // Newer lines, Windows line ends, no last one
    QString windows = QString::fromStdString(good);
    windows.replace(u'\n', u"\r\n"_s);
    QVERIFY(db::parseTables(windows.toStdString(), &t));
    QCOMPARE(db::tablesText(t), good);
    QVERIFY(db::parseTables(good + "shape\t1\tround\n", &t));
    QVERIFY(db::parseTables(good.substr(0, good.size() - 1), &t));
    const auto with = [&](const char *from, const char *to) {
        QString s = QString::fromStdString(good);
        const qsizetype at = s.indexOf(QLatin1StringView(from));
        return s.replace(at, qsizetype(strlen(from)), QLatin1StringView(to)).toStdString();
    };
    for (const std::string &bad :
         {std::string(), std::string("x"), with("tigertag\t1", "tigertag\t2"), with("material\t100", "material\t65536"),
          with("aspect\t0", "aspect\t256"), with("aspect\t0", "aspect\t-1"), with("brand\t1", "brand\t"),
          with("id_acme.json", "../id_acme.json"), with("id_acme.json", "id_acme.txt"),
          good.substr(0, good.find("aspect")), good.substr(good.find("material"))})
        QVERIFY2(!db::parseTables(bad, &t), bad.substr(0, 60).c_str());
    const std::string line = contents(QStringLiteral(TIGERTAG_VECTORS "/expected/1.tsv")).split('\n').first().toStdString();
    db::Product p;
    QVERIFY(db::parseProduct(line, &p));
    QVERIFY(db::parseProduct(line + "\r", &p));
    QVERIFY(db::parseProduct(line + "\tmore", &p));
    for (const char *bad : {"", "10", "x\tPLA\tBlack\tA-1\t100\t104\t0\t56\t1000\t200\t230\t50\t6\t50\t60\t010203\t255\t\t",
                            "0\tPLA\tBlack\tA-1\t100\t104\t0\t56\t1000\t200\t230\t50\t6\t50\t60\t010203\t255\t\t",
                            "10\tPLA\tBlack\tA-1\t100\t104\t0\t56\t16777216\t200\t230\t50\t6\t50\t60\t010203\t255\t\t",
                            "10\tPLA\tBlack\tA-1\t100\t104\t0\t56\t1000\t200\t230\t50\t6\t50\t60\t0102\t255\t\t",
                            "10\tPLA\tBlack\tA-1\t100\t104\t0\t56\t1000\t200\t230\t50\t6\t50\t60\t010203\t255\t"})
        QVERIFY2(!db::parseProduct(bad, &p), bad);
}

void TestTigerTagDb::colorCounts()
{
    db::Tables t;
    QVERIFY(db::parseTables(contents(QStringLiteral(TIGERTAG_VECTORS "/expected/index.tsv")).toStdString(), &t));
    osc::tiger::Data d;
    const auto count = [&](int one, int two) {
        d.aspect1 = std::uint8_t(one);
        d.aspect2 = std::uint8_t(two);
        return t.colorCount(d);
    };
    QCOMPARE(count(104, 0), 1);
    QCOMPARE(count(104, 24), 3);
    QCOMPARE(count(252, 0), 2);
    QCOMPARE(count(252, 24), 3);
    QCOMPARE(count(77, 78), 1); // unknown
}

QTEST_GUILESS_MAIN(TestTigerTagDb)
#include "tst_tigertagdb.moc"

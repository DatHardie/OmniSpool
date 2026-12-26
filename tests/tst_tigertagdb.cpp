#include "core/tigertagdb.h"
#include "core/corebridge.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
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
class FakeSource : public QTcpServer
{
public:
    QMap<QString, QByteArray> files;
    QStringList requests;
    int status = 200;
    bool silent = false;
    QString cut; // this file breaks off
    QString mute; // no answer for this file
    bool endless = false; // an error page without end

    FakeSource()
    {
        const QDir dir(QStringLiteral(TIGERTAG_VECTORS "/source/database"));
        QDirIterator it(dir.path(), QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString path = it.next();
            files.insert(dir.relativeFilePath(path), contents(path));
        }
        listen(QHostAddress::LocalHost);
        connect(this, &QTcpServer::newConnection, this, [this] {
            QTcpSocket *s = nextPendingConnection();
            connect(s, &QTcpSocket::readyRead, this, [this, s] { answer(s); });
            connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
        });
    }

    QString url() const { return u"http://127.0.0.1:%1/database/"_s.arg(serverPort()); }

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

private:
    void answer(QTcpSocket *s)
    {
        const QByteArray path = s->readAll().split(' ').value(1);
        const QString name = QString::fromUtf8(path).section(u"/database/"_s, 1);
        requests << name;
        if (silent || name == mute)
            return;
        if (endless) {
            s->write("HTTP/1.1 500 x\r\nContent-Length: 1000000000\r\n\r\n" + QByteArray(2 * 1024 * 1024, 'x'));
            return;
        }
        const int code = !files.contains(name) ? 404 : status;
        const QByteArray body = files.value(name);
        s->write("HTTP/1.1 " + QByteArray::number(code) + " x\r\nContent-Length: " + QByteArray::number(body.size())
                 + "\r\nConnection: close\r\n\r\n" + (name == cut ? body.left(body.size() / 2) : body));
        s->disconnectFromHost();
    }
};

struct Result
{
    bool ok = false, changed = false;
    QString code, message;
};

Result updated(TigerTagDb *data)
{
    QSignalSpy spy(data, &TigerTagDb::updated);
    data->update();
    if (spy.isEmpty() && !spy.wait(15000))
        return {false, false, u"no signal"_s, {}};
    const QVariantList v = spy.first();
    return {v.at(0).toBool(), v.at(1).toBool(), v.at(2).toString(), v.at(3).toString()};
}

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
    void updateErrorPage();
    void updateContinuesShipped();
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
    TigerTagDb data;
    QVERIFY(!data.load());
    data.setSource(source.url(), 5000);
    QSignalSpy progress(&data, &TigerTagDb::progress);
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
    for (const TigerTagDb *d : {&data, &next}) {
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
    TigerTagDb data;
    data.setSource(source.url(), 5000);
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
    QCOMPARE(QString::fromStdString(data.products(2).first().name), u"Snow white"_s);
    QCOMPARE(data.date(), u"2026-02-03"_s);
    QCOMPARE(data.productCount(), 11);
    // A missing file is loaded again
    QVERIFY(QFile::remove(own(u"1.tsv"_s)));
    source.requests.clear();
    QVERIFY(updated(&data).ok);
    QCOMPARE(source.requests.last(), u"brands/id_acme.json"_s);
    QCOMPARE(data.products(1).size(), 10);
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
    TigerTagDb data;
    data.setSource(source.url(), 1000);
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
    QVERIFY(!data.isUpdating());
    // The second brand failed: the first one stays
    const bool part = QByteArray(QTest::currentDataTag()) == "brand shorter";
    QCOMPARE(contents(own(u"index.tsv"_s)) != index, part);
    QCOMPARE(contents(own(u"1.tsv"_s)) != acme, part);
    QCOMPARE(data.date(), u"2026-01-02"_s);
    QCOMPARE(data.products(1).size(), 10);
    QCOMPARE(QDir(m_dir->path()).entryList(QDir::Files).size(), 3);
    if (!part)
        return;
    QCOMPARE(QString::fromStdString(data.products(1).at(2).name), u"Half a kilo"_s);
    // The next update loads only the rest
    source.files = files;
    source.requests.clear();
    QVERIFY(updated(&data).ok);
    QVERIFY(!source.requests.contains(u"brands/id_acme.json"_s));
    QCOMPARE(source.requests.last(), u"brands/id_beta-2.json"_s);
    QCOMPARE(data.date(), u"2026-02-03"_s);
}

// One unusable row is no reason to stop
void TestTigerTagDb::updateSkipsRows()
{
    FakeSource source;
    source.changeTable(u"id_brand.json"_s, "Acme  3D", " ");
    TigerTagDb data;
    data.setSource(source.url(), 5000);
    const Result r = updated(&data);
    QVERIFY2(r.ok && r.changed, qPrintable(r.message));
    QVERIFY(!data.tables().brand(1));
    QVERIFY(data.tables().brand(2));
    QCOMPARE(data.productCount(), 11);
}

// First data without one readable product
void TestTigerTagDb::updateWithoutProducts()
{
    FakeSource source;
    source.change(u"2026-02-03T00:00:00Z"_s, u"id_acme.json"_s, "RFID_Data", "RFID");
    source.change(u"2026-02-03T00:00:01Z"_s, u"id_beta-2.json"_s, "RFID_Data", "RFID");
    TigerTagDb data;
    data.setSource(source.url(), 5000);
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
    TigerTagDb data;
    data.setSource(source.url(), 5000);
    const Result r = updated(&data);
    QVERIFY(!r.ok);
    QCOMPARE(r.code, u"save_failed"_s);
    QVERIFY(source.requests.isEmpty());
}

void TestTigerTagDb::updateCancelled()
{
    FakeSource source;
    source.silent = true;
    TigerTagDb data;
    data.setSource(source.url(), 60000);
    QSignalSpy spy(&data, &TigerTagDb::updated);
    data.update();
    data.update(); // already running
    QTRY_COMPARE(source.requests.size(), 1);
    data.cancel();
    QVERIFY(!data.isUpdating());
    QTest::qWait(50);
    QVERIFY(spy.isEmpty());
    source.silent = false;
    QVERIFY(updated(&data).ok);
    // Between two brands: the first one stays
    source.change(u"2026-02-03T00:00:00Z"_s, u"id_acme.json"_s, "Half", "Half a kilo");
    source.change(u"2026-02-03T00:00:01Z"_s, u"id_beta-2.json"_s, "2.85", "2.86");
    source.mute = u"brands/id_beta-2.json"_s;
    source.requests.clear();
    data.update();
    QTRY_VERIFY(source.requests.contains(source.mute));
    data.cancel();
    TigerTagDb next;
    QVERIFY(next.load());
    for (const TigerTagDb *d : {&data, &next}) {
        QCOMPARE(d->date(), u"2026-01-02"_s);
        QCOMPARE(QString::fromStdString(d->products(1).at(2).name), u"Half a kilo"_s);
    }
    source.mute.clear();
    source.requests.clear();
    QVERIFY(updated(&data).ok);
    QVERIFY(!source.requests.contains(u"brands/id_acme.json"_s));
    QCOMPARE(data.date(), u"2026-02-03"_s);
}

// Ends without waiting for the rest
void TestTigerTagDb::updateErrorPage()
{
    FakeSource source;
    source.endless = true;
    TigerTagDb data;
    data.setSource(source.url(), 60000);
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
    TigerTagDb data;
    QVERIFY(data.load());
    data.setSource(source.url(), 60000);
    data.update();
    QTRY_VERIFY(source.requests.contains(source.mute));
    data.cancel();
    TigerTagDb next;
    QVERIFY(next.load());
    for (const TigerTagDb *d : {&data, &next}) {
        QCOMPARE(d->date(), u"2026-01-02"_s);
        QCOMPARE(QString::fromStdString(d->products(1).at(2).name), u"Half a kilo"_s);
        QCOMPARE(d->products(2).size(), 1); // of the program
    }
    source.mute.clear();
    source.requests.clear();
    QVERIFY(updated(&data).ok);
    QVERIFY(!source.requests.contains(u"brands/id_acme.json"_s));
    QCOMPARE(source.requests.last(), u"brands/id_beta-2.json"_s);
    QCOMPARE(data.date(), u"2026-02-03"_s);
}

// A newer program wins over an old update
void TestTigerTagDb::olderOwnData()
{
    FakeSource source;
    {
        TigerTagDb data;
        data.setSource(source.url(), 5000);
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
    TigerTagDb data;
    QVERIFY(data.load());
    QCOMPARE(data.date(), u"2026-01-02"_s);
    copy("2026-01-02", "2026-01-03");
    QFile stale(shipped.filePath(u"2.tsv"_s));
    QVERIFY(stale.open(QIODevice::WriteOnly));
    stale.write(contents(own(u"2.tsv"_s)).replace("White", "Newer"));
    stale.close();
    QVERIFY(data.load());
    QCOMPARE(data.date(), u"2026-01-03"_s);
    QCOMPARE(QString::fromStdString(data.products(2).first().name), u"Newer"_s);
    // The update builds on it, drops old files
    data.setSource(source.url(), 5000);
    source.change(u"2026-02-03T00:00:00Z"_s, u"id_acme.json"_s, "Half", "Half a kilo");
    QVERIFY(updated(&data).changed);
    QVERIFY(!QFile::exists(own(u"2.tsv"_s)));
    QCOMPARE(QString::fromStdString(data.products(2).first().name), u"Newer"_s);
    QCOMPARE(QString::fromStdString(data.products(1).at(2).name), u"Half a kilo"_s);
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

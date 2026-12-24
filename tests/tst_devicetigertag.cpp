#include "devicetigertag.h"
#include "fakedevice.h"
#include "faketiger.h"

#include <OsdTiger.h>
#include <OsdTigerTag.h>

#include <QDir>
#include <QFile>
#include <QtTest>

using namespace Qt::StringLiterals;
using fakedevice::FakeCard;
using faketiger::FakePort;
using osc::tigerdb::Product;
using osd::TigerData;
using osd::TigerView;

// TigerTag database of the display boards
class TestDeviceTigerTag : public QObject
{
    Q_OBJECT

private slots:
    void tableIsCurrent();
    void generatorRefuses();
    void products();
    void otherCards();
    void load();
    void loadBreaksOff();
    void loadFails();
    void update();
    void updateRefused();
};

namespace {

QByteArray contents(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

QString vectors(const QString &name)
{
    return QStringLiteral(TIGERTAG_VECTORS "/") + name;
}

std::string onCard(const QString &name)
{
    return TigerData::Dir + ("/" + name.toStdString());
}

void fill(FakeCard *card)
{
    for (const QString &name : QDir(vectors(u"expected"_s)).entryList(QDir::Files))
        card->files[onCard(name)] = contents(vectors(u"expected/"_s + name)).toStdString();
}

bool isAsExpected(const FakeCard &card)
{
    FakeCard expected;
    fill(&expected);
    return card.files == expected.files;
}

// The source from tests/tigertag, asked file by file
struct FakeSource
{
    std::vector<std::string> asked;
    std::string failing; // part of an address
    int status = 200;    // of it
    osc::Text error;     // of it, after its first half
    bool stopped = false, stops = false; // while it loads
    std::size_t done = 0, all = 0;

    osd::TigerSource source()
    {
        osd::TigerSource s;
        s.parse = corebridge::parseJsonObject;
        s.get = [this](const std::string &url, const std::function<bool(const char *, std::size_t)> &take, int *code) {
            asked.push_back(url);
            const std::string base = osc::tigerdb::SourceUrl;
            const bool fails = !failing.empty() && url.find(failing) != std::string::npos;
            *code = fails ? status : 200;
            if (url.rfind(base, 0) != 0 || *code != 200)
                return osc::Text();
            const std::string body =
                contents(vectors(u"source/database/"_s + QString::fromStdString(url.substr(base.size())))).toStdString();
            for (std::size_t at = 0; at < body.size(); at += 100) {
                if (fails && at > body.size() / 2) {
                    stopped = stops;
                    return error;
                }
                if (!take(body.data() + at, std::min<std::size_t>(100, body.size() - at)))
                    break;
            }
            return osc::Text();
        };
        s.stop = [this] { return stopped; };
        s.loaded = [this](std::size_t bytes, std::size_t of) {
            done = bytes;
            all = of;
        };
        return s;
    }
};

constexpr char NoNames[] = "";

} // namespace

void TestDeviceTigerTag::tableIsCurrent()
{
    const QString file =
        QStringLiteral(OMNISPOOL_SOURCE_DIR) + u"/firmware/libraries/OmniSpoolDevice/src/data/OsdTigerTagData.cpp"_s;
    const QByteArray index = contents(QStringLiteral(OMNISPOOL_SOURCE_DIR) + u"/data/tigertag/index.tsv"_s);
    QString error;
    const QByteArray table = devicetigertag::generate(index, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    if (qEnvironmentVariableIntValue("OMNISPOOL_UPDATE_DEVICE_TIGERTAG") == 1) {
        QFile out(file);
        QVERIFY(out.open(QIODevice::WriteOnly | QIODevice::Truncate));
        QCOMPARE(out.write(table), table.size());
        return;
    }
    QFile in(file);
    QVERIFY(in.open(QIODevice::ReadOnly | QIODevice::Text)); // CRLF checkouts
    QVERIFY2(in.readAll() == table,
             "OsdTigerTagData.cpp is stale: cmake --build build --target update_device_tigertag");
    // The same names as the app
    osc::tigerdb::Tables app, device;
    QVERIFY(osc::tigerdb::parseTables(index.toStdString(), &app));
    QVERIFY(osc::tigerdb::parseTables(osd::tigertag::shippedNames(), &device));
    QVERIFY(device.isValid() && device.files.empty());
    app.files.clear();
    QCOMPARE(osc::tigerdb::tablesText(device), osc::tigerdb::tablesText(app));
}

void TestDeviceTigerTag::generatorRefuses()
{
    QString error;
    for (const char *index : {"", "x", "tigertag\t1\t2026-01-02T03:04:05Z\n"}) {
        QVERIFY(devicetigertag::generate(index, &error).isEmpty());
        QVERIFY(!error.isEmpty());
    }
}

void TestDeviceTigerTag::products()
{
    FakeCard card;
    fill(&card);
    TigerData data(card.storage(), osd::tigertag::shippedNames());
    QVERIFY(!data.hasProducts());
    Product p;
    QVERIFY(data.find(1, 16, &p)); // also before load()
    data.load();
    QVERIFY(data.hasProducts());
    QCOMPARE(data.card().brands.size(), 4U);
    p = {};
    QVERIFY(data.find(1, 16, &p));
    QCOMPARE(p.name, std::string("Three colours"));
    QCOMPARE(int(p.data.brand), 1);
    QCOMPARE(p.data.product, 16U);
    QVERIFY(p.data.kind == osc::tiger::Kind::Plus);
    QVERIFY(!data.find(1, 99, &p));
    QVERIFY(!data.find(2, 16, &p));
    QVERIFY(!data.find(3, 16, &p)); // brand without a file
    int count = 0;
    QVERIFY(data.each(1, [&](const Product &) { return ++count < 3; }));
    QCOMPARE(count, 3);
    QVERIFY(data.each(1, [&](const Product &) { return ++count > 0; }));
    QCOMPARE(count, 13);
}

void TestDeviceTigerTag::otherCards()
{
    FakeCard card;
    fill(&card);
    TigerData data(card.storage(), osd::tigertag::shippedNames());
    data.load();
    // Invented data of 2026-01-02 is older
    QVERIFY(data.names().brands.size() > 100);
    osc::Bytes &index = card.files[onCard(u"index.tsv"_s)];
    index.replace(index.find("2026-01-02"), 10, "2099-01-02");
    data.load();
    QCOMPARE(data.names().brands.size(), 4U);
    // Pulled out, then broken
    Product p;
    card.state = osd::Storage::State::NoCard;
    QVERIFY(!data.find(1, 16, &p));
    data.load();
    QVERIFY(!data.hasProducts());
    QVERIFY(data.names().brands.size() > 100);
    card.state = osd::Storage::State::Ready;
    for (const osc::Bytes &bad : {osc::Bytes(), osc::Bytes("\xFF\xFE"), osc::Bytes(300000, 'x'), osc::Bytes(100, '\n')}) {
        index = bad;
        data.load();
        QVERIFY(!data.hasProducts());
    }
    card.files.erase(onCard(u"index.tsv"_s));
    data.load();
    QVERIFY(!data.hasProducts());
    // Endless line, broken lines: only the good ones
    int count = 0;
    osc::Bytes &brand = card.files[onCard(u"1.tsv"_s)];
    brand = "x\n\n1\t2\t3\n" + brand + osc::Bytes(100000, 'y');
    const int before = card.pieces;
    QVERIFY(data.each(1, [&](const Product &) { return ++count > 0; }));
    QCOMPARE(count, 10);
    QVERIFY(card.pieces - before < 6);
    card.failingPiece = card.pieces;
    QVERIFY(!data.each(1, [](const Product &) { return true; }));
}

void TestDeviceTigerTag::load()
{
    FakeCard card;
    FakeSource web;
    osd::TigerReply reply = osd::loadTiger(card.storage(), {}, web.source());
    QVERIFY2(reply.error.isEmpty(), reply.error.render().c_str());
    QVERIFY(reply.changed);
    QVERIFY(isAsExpected(card));
    QCOMPARE(web.asked.size(), 7U); // manifest, list, 3 tables, 2 brands
    QVERIFY(web.all > 0 && web.done == web.all);
    // Nothing new: only the manifest
    TigerData data(card.storage(), NoNames);
    data.load();
    web.asked.clear();
    reply = osd::loadTiger(card.storage(), data.card(), web.source());
    QVERIFY(reply.error.isEmpty() && !reply.changed);
    QCOMPARE(web.asked.size(), 1U);
    // Power lost while a file was replaced
    for (const QString &name : {u"index.tsv"_s, u"1.tsv"_s}) {
        card.files[onCard(name) + ".old"] = card.files[onCard(name)];
        card.files.erase(onCard(name));
        data.load();
        Product p;
        QVERIFY(data.hasProducts() && data.find(1, 16, &p));
        QVERIFY(isAsExpected(card));
    }
    // A file is gone
    card.files.erase(onCard(u"2.tsv"_s));
    reply = osd::loadTiger(card.storage(), data.card(), web.source());
    QVERIFY(reply.error.isEmpty());
    QVERIFY(isAsExpected(card));
}

void TestDeviceTigerTag::loadBreaksOff()
{
    FakeCard card;
    FakeSource web;
    web.failing = "id_beta-2.json";
    web.error = osc::onlineText(osc::Online::Lost);
    for (const bool stops : {false, true}) {
        card.files.clear();
        web.stops = stops;
        web.stopped = false;
        const osd::TigerReply reply = osd::loadTiger(card.storage(), {}, web.source());
        QVERIFY(!reply.error.isEmpty() && !reply.changed);
        QCOMPARE(std::exchange(card.drops, 0), 1); // no file stays open
        // The first brand stays, the second one is not offered
        TigerData data(card.storage(), NoNames);
        data.load();
        QVERIFY(data.hasProducts());
        QCOMPARE(data.card().files.size(), 1U);
        QCOMPARE(data.card().date, std::string(osc::tigerdb::PartialDate));
        Product p;
        QVERIFY(data.find(1, 16, &p));
        // The next time only the rest
        FakeSource rest;
        QVERIFY(osd::loadTiger(card.storage(), data.card(), rest.source()).error.isEmpty());
        QCOMPARE(rest.asked.size(), 6U);
        QVERIFY(isAsExpected(card));
    }
    // An update that breaks off keeps the old brand
    TigerData data(card.storage(), NoNames);
    osc::Bytes &index = card.files[onCard(u"index.tsv"_s)];
    index.replace(index.find("2026-01-02"), 10, "2025-01-02");
    for (std::size_t at = 0; (at = index.find("file\t", at)) != std::string::npos; ++at) {
        const std::size_t sha = index.find('\t', index.find('\t', index.find('\t', at + 5) + 1) + 1) + 1;
        index[sha] = index[sha] == '0' ? '1' : '0';
    }
    data.load();
    web.stopped = web.stops = false;
    QVERIFY(!osd::loadTiger(card.storage(), data.card(), web.source()).error.isEmpty());
    const osc::tigerdb::Tables before = data.card();
    data.load();
    QCOMPARE(data.card().date, std::string("2025-01-02T03:04:05Z"));
    QCOMPARE(data.card().files.size(), 2U);
    QVERIFY(data.card().files[0].sha256 != before.files[0].sha256);
    QCOMPARE(data.card().files[1].sha256, before.files[1].sha256);
}

void TestDeviceTigerTag::loadFails()
{
    FakeSource web;
    web.failing = "manifest.json";
    web.status = 404;
    FakeCard card;
    osd::TigerReply reply = osd::loadTiger(card.storage(), {}, web.source());
    QCOMPARE(reply.error.render(), std::string("Download failed: HTTP 404"));
    QVERIFY(card.files.empty());
    web.failing.clear();
    card.room = 200;
    reply = osd::loadTiger(card.storage(), {}, web.source());
    QCOMPARE(reply.error.render(), std::string("The microSD card is full."));
    QVERIFY(card.files.empty());
    card.room = SIZE_MAX;
    card.fault = osd::Storage::Written::Failed;
    reply = osd::loadTiger(card.storage(), {}, web.source());
    QCOMPARE(reply.error.render(), std::string("The TigerTag data could not be saved."));
    QVERIFY(card.files.empty());
}

void TestDeviceTigerTag::update()
{
    FakeCard card;
    TigerData data(card.storage(), NoNames);
    FakePort port;
    osd::TigerUpdate update(port.port(), &data);
    update.tick();
    QVERIFY(update.view().state == TigerView::State::Idle);
    update.start(true);
    QVERIFY(update.view().state == TigerView::State::Loading);
    update.start(true); // once
    QCOMPARE(port.starts, 1);
    QVERIFY(port.date.empty());
    port.loaded = 5;
    port.all = 10;
    const unsigned revision = update.revision();
    update.tick();
    QCOMPARE(update.view().loaded, 5U);
    QCOMPARE(update.view().size, 10U);
    QCOMPARE(update.revision(), revision);
    fill(&card);
    port.reply = osd::TigerReply{true, {}};
    update.tick();
    QVERIFY(update.view().state == TigerView::State::Done);
    QVERIFY(update.view().changed);
    QVERIFY(update.revision() != revision);
    QVERIFY(data.hasProducts());
    // Again, given up
    update.start(true);
    QCOMPARE(port.date, std::string("2026-01-02T03:04:05Z"));
    update.cancel();
    QCOMPARE(port.abandoned, 1);
    QVERIFY(update.view().state == TigerView::State::Idle);
    // What it left counts once it has ended
    port.ends = true;
    card.files.clear();
    update.tick();
    QVERIFY(data.hasProducts());
    port.ends = false;
    update.tick();
    QVERIFY(!data.hasProducts());
    fill(&card);
    port.ends = true;
    update.start(true);
    QVERIFY(update.view().state == TigerView::State::Failed);
    QCOMPARE(port.starts, 2);
    update.cancel();
    QVERIFY(update.view().state == TigerView::State::Idle);
}

void TestDeviceTigerTag::updateRefused()
{
    FakeCard card;
    TigerData data(card.storage(), NoNames);
    FakePort port;
    osd::TigerUpdate update(port.port(), &data);
    update.start(false);
    QVERIFY(update.view().state == TigerView::State::Failed);
    QCOMPARE(update.view().message.render(), osc::onlineText(osc::Online::NotConnected).render());
    card.state = osd::Storage::State::NoCard;
    update.start(true);
    QVERIFY(update.view().state == TigerView::State::Failed);
    QCOMPARE(update.view().message.render(), osd::cardError(osd::Storage::State::NoCard).render());
    QCOMPARE(port.starts, 0);
    card.state = osd::Storage::State::Ready;
    update.start(true);
    port.reply = osd::TigerReply{false, osc::Text("", "x")};
    update.tick();
    QVERIFY(update.view().state == TigerView::State::Failed);
    QCOMPARE(update.view().message.render(), std::string("x"));
}

QTEST_GUILESS_MAIN(TestDeviceTigerTag)
#include "tst_devicetigertag.moc"

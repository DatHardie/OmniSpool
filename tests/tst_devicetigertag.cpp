#include "devicetigertag.h"
#include "fakedevice.h"
#include "fakeoriginals.h"
#include "realoriginals.h"

#include <OscTigerSource.h>
#include <OsdTiger.h>
#include <OsdTigerTag.h>

#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

using namespace Qt::StringLiterals;
using fakedevice::FakeCard;
using osc::tigerdb::Product;
using osd::TigerData;

// TigerTag database of the display boards
class TestDeviceTigerTag : public QObject
{
    Q_OBJECT

private slots:
    void tableIsCurrent();
    void generatorRefuses();
    void products();
    void otherCards();
};

namespace {

constexpr osc::database::Kind Tiger = osc::database::Kind::TigerTag;

// Made-up products of tests/tigertag
struct Source : FakeOriginals
{
    Source() { use(Tiger, QStringLiteral(TIGERTAG_VECTORS "/source")); }
};

} // namespace

void TestDeviceTigerTag::tableIsCurrent()
{
    NEED_ORIGINALS();
    const QString file =
        QStringLiteral(OMNISPOOL_SOURCE_DIR) + u"/firmware/libraries/OmniSpoolDevice/src/data/OsdTigerTagData.cpp"_s;
    const auto files = datafiles::open(Tiger, realoriginals::folder());
    QVERIFY(files);
    QString error;
    const QByteArray table = devicetigertag::generate(*files, &error);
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
    QVERIFY(osc::tigerdb::readTables(*files, &app));
    QVERIFY(osc::tigerdb::parseTables(osd::tigertag::shippedNames(), &device));
    QVERIFY(device.isValid());
    QCOMPARE(osc::tigerdb::tablesText(device), osc::tigerdb::tablesText(app));
}

void TestDeviceTigerTag::generatorRefuses()
{
    const QTemporaryDir dir;
    Source web;
    const auto generated = [&](QString *error) {
        web.save(Tiger, dir.path());
        return devicetigertag::generate(*datafiles::open(Tiger, dir.path()), error);
    };
    QString error;
    const QByteArray table = generated(&error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY(table.contains("material\\011"));
    const QMap<QByteArray, QByteArray> good = web.git[Tiger].files;
    for (const char *name : {"id_brand.json", "id_material.json", "id_aspect.json", "brands/index.json"}) {
        for (const char *content : {" ", "x", "[]", "{}"}) {
            web.git[Tiger].files = good;
            web.git[Tiger].files["database/" + QByteArray(name)] = content;
            QVERIFY2(generated(&error).isEmpty(), name);
            QVERIFY(!error.isEmpty());
        }
        web.git[Tiger].files.remove("database/" + QByteArray(name));
        QVERIFY2(generated(&error).isEmpty(), name);
    }
}

void TestDeviceTigerTag::products()
{
    FakeCard card;
    Source().put(Tiger, &card.files);
    TigerData data(card.originals(), osd::tigertag::shippedNames());
    QVERIFY(!data.hasProducts()); // before load()
    Product p;
    QVERIFY(!data.find(1, 16, &p));
    data.load();
    QVERIFY(data.hasProducts());
    QCOMPARE(data.card().brands.size(), 4U);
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
    Source source;
    source.put(Tiger, &card.files);
    TigerData data(card.originals(), osd::tigertag::shippedNames());
    data.load();
    // Invented data of 2026-01-02 is older
    QVERIFY(data.names().brands.size() > 100);
    source.setDate(Tiger, u"2099-01-02T03:04:05Z"_s);
    source.put(Tiger, &card.files);
    data.load();
    QCOMPARE(data.names().brands.size(), 4U);
    // Read once per version
    const int parts = card.parts;
    data.load();
    QVERIFY(card.parts - parts <= 2);
    // The PC sent only the data
    const FakeOriginals::Files whole = card.files;
    source.put(Tiger, &card.files);
    card.files[osd::dataPath(osc::originals::indexName(Tiger))] = whole.at(osd::dataPath(osc::originals::indexName(Tiger)));
    data.load();
    QVERIFY(!data.hasProducts());
    card.files = whole;
    data.load();
    QVERIFY(data.hasProducts());
    // Pulled out, then broken
    Product p;
    card.state = osd::Storage::State::NoCard;
    QVERIFY(!data.find(1, 16, &p));
    data.load();
    QVERIFY(!data.hasProducts());
    QVERIFY(data.names().brands.size() > 100);
    card.state = osd::Storage::State::Ready;
    const FakeOriginals::Files good = card.files;
    const std::string index = osd::dataPath(osc::originals::indexName(Tiger)), content = osd::dataPath(osc::originals::dataName(Tiger));
    for (const osc::Bytes &bad : {osc::Bytes(), osc::Bytes("\xFF\xFE"), osc::Bytes(300000, 'x'), good.at(index).substr(0, 100)}) {
        card.files[index] = bad;
        data.load();
        QVERIFY(!data.hasProducts());
    }
    for (const osc::Bytes &bad : {osc::Bytes(), osc::Bytes(300000, 'x'), good.at(content).substr(0, 60),
                                  good.at(content).substr(0, 40) + osc::Bytes(300000, 'x')}) {
        card.files = good;
        card.files[content] = bad;
        data.load();
        QVERIFY(!data.hasProducts());
    }
    card.files = {{content, good.at(content)}};
    data.load();
    QVERIFY(!data.hasProducts());
    // Fails on the way
    card.files = good;
    data.load();
    QVERIFY(data.hasProducts());
    card.files[content].resize(good.at(content).size() / 3);
    QVERIFY(!data.each(1, [](const Product &) { return true; }));
}

QTEST_GUILESS_MAIN(TestDeviceTigerTag)
#include "tst_devicetigertag.moc"

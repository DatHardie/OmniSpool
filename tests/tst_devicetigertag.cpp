#include "devicetigertag.h"
#include "fakedevice.h"

#include <OsdTiger.h>
#include <OsdTigerTag.h>

#include <QDir>
#include <QFile>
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

QTEST_GUILESS_MAIN(TestDeviceTigerTag)
#include "tst_devicetigertag.moc"

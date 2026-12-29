#include "core/datafiles.h"
#include "core/tigertagdb.h"
#include "fakeoriginals.h"
#include "realoriginals.h"

#include <QDate>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
namespace db = osc::tigerdb;
using osc::database::Kind;

namespace {

QByteArray contents(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

} // namespace

class TestTigerTagDb : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void shippedData();
    void products();
    void damagedTables();
    void replacedSet();
    void parseInvalid();
    void colorCounts();
    void materialValues();

private:
    QString own() const { return m_dir->filePath(u"originals"_s); }
    QString shipped() const { return m_dir->filePath(u"shipped"_s); }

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
    qputenv("OMNISPOOL_ORIGINALS_DIR", own().toUtf8());
    qputenv("OMNISPOOL_SHIPPED_ORIGINALS_DIR", shipped().toUtf8());
}

// Every product readable, every number known
void TestTigerTagDb::shippedData()
{
    NEED_ORIGINALS();
    qputenv("OMNISPOOL_SHIPPED_ORIGINALS_DIR", realoriginals::folder().toUtf8());
    TigerTagDb data;
    QVERIFY(data.load());
    const db::Tables &t = data.tables();
    QVERIFY(QDate::fromString(data.date(), Qt::ISODate).isValid());
    for (const db::BrandFile &f : t.files) {
        QVERIFY2(t.brand(f.brand), f.source.c_str());
        const QList<db::Product> products = data.products(f.brand);
        QVERIFY2(!products.isEmpty() && products.size() <= f.products, f.source.c_str());
        for (const db::Product &p : products) {
            QVERIFY(t.material(p.data.material) && t.aspect(p.data.aspect1));
            QVERIFY(!p.name.empty() && !p.series.empty());
        }
    }
    QVERIFY(data.productCount() > 30000);
    QVERIFY(data.products(12345).isEmpty());
}

void TestTigerTagDb::products()
{
    TigerTagDb data;
    QVERIFY(!data.load());
    QVERIFY(data.date().isEmpty() && data.products(1).isEmpty() && !data.product(1, 10) && data.productCount() == 0);
    FakeOriginals web;
    web.use(Kind::TigerTag, QStringLiteral(TIGERTAG_VECTORS "/source"));
    web.save(Kind::TigerTag, own());
    QSignalSpy loaded(&data, &TigerTagDb::loaded);
    QVERIFY(data.load());
    QCOMPARE(loaded.size(), 1);
    QCOMPARE(data.date(), u"2026-01-02"_s);
    QCOMPARE(data.productCount(), 19); // as the source tells
    QCOMPARE(data.products(1).size(), 10);
    QCOMPARE(data.products(2).size(), 1);
    QVERIFY(data.products(3).isEmpty() && data.products(65535).isEmpty()); // no file
    const auto p = data.product(1, 4294700419u);
    QVERIFY(p);
    QCOMPARE(QString::fromStdString(p->name), u"Big \"number\" {x]"_s);
    QCOMPARE(p->data.measure, 1000u);
    QCOMPARE(int(p->data.brand), 1);
    QVERIFY(p->data.kind == osc::tiger::Kind::Plus && p->data.product == 4294700419u);
    QVERIFY(!data.product(2, 4294700419u) && !data.product(3, 4294700419u));
    // Of any brand
    QCOMPARE(QString::fromStdString(data.product(4294700419u)->name), QString::fromStdString(p->name));
    QCOMPARE(int(data.product(30)->data.brand), 2);
    QVERIFY(!data.product(5) && !data.product(0));
}

// Opens, but its tables are not readable
void TestTigerTagDb::damagedTables()
{
    FakeOriginals web;
    web.use(Kind::TigerTag, QStringLiteral(TIGERTAG_VECTORS "/source"));
    web.save(Kind::TigerTag, shipped());
    web.setDate(Kind::TigerTag, u"2026-02-03T00:00:00Z"_s);
    web.git[Kind::TigerTag].files["database/id_material.json"] = "[]";
    web.save(Kind::TigerTag, own());
    QCOMPARE(datafiles::sets(Kind::TigerTag).first().folder, own());
    TigerTagDb data;
    QVERIFY(data.load());
    QCOMPARE(data.date(), u"2026-01-02"_s);
    QCOMPARE(data.products(1).size(), 10);
    // No other one: nothing stays
    QVERIFY(QDir(shipped()).removeRecursively());
    QVERIFY(!data.load());
    QVERIFY(data.date().isEmpty() && data.tables().materials.empty() && data.products(1).isEmpty());
}

// Between two loads
void TestTigerTagDb::replacedSet()
{
    FakeOriginals web;
    web.use(Kind::TigerTag, QStringLiteral(TIGERTAG_VECTORS "/source"));
    web.save(Kind::TigerTag, own());
    TigerTagDb data;
    QVERIFY(data.load());
    web.git[Kind::TigerTag].files["database/brands/id_beta-2.json"].replace("White", "Snow white");
    web.setDate(Kind::TigerTag, u"2026-02-03T00:00:00Z"_s);
    web.save(Kind::TigerTag, own());
    QCOMPARE(QString::fromStdString(data.products(2).first().name), u"Snow white"_s);
    QVERIFY(data.load());
    QCOMPARE(data.date(), u"2026-02-03"_s);
    // Gone, or damaged
    FakeOriginals::damage(Kind::TigerTag, own(), FakeOriginals::Damage::Index);
    QVERIFY(data.products(2).isEmpty());
    QVERIFY(QDir(own()).removeRecursively());
    QVERIFY(data.products(2).isEmpty() && !data.product(30));
}

void TestTigerTagDb::parseInvalid()
{
    const std::string good = contents(QStringLiteral(TIGERTAG_VECTORS "/expected/tables.tsv")).toStdString();
    db::Tables t;
    QVERIFY(db::parseTables(good, &t));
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
          good.substr(0, good.find("aspect")), good.substr(good.find("material"))})
        QVERIFY2(!db::parseTables(bad, &t), bad.substr(0, 60).c_str());
}

void TestTigerTagDb::colorCounts()
{
    db::Tables t;
    QVERIFY(db::parseTables(contents(QStringLiteral(TIGERTAG_VECTORS "/expected/tables.tsv")).toStdString(), &t));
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

#include "devicefilaments.h"
#include "core/filamentdb.h"

#include <OsdFilaments.h>

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTest>

using namespace Qt::StringLiterals;
namespace fil = osd::filaments;

// Filament table of the display boards
class TestDeviceFilaments : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void tableIsCurrent();
    void everyEntry();
    void bounds();
    void hexCodes();
    void fold_data();
    void fold();
    void search();
    void generatorRefuses_data();
    void generatorRefuses();

private:
    FilamentDb m_db;
};

namespace {

const QString DbFile = QStringLiteral(OMNISPOOL_SOURCE_DIR "/data/filament_db.json");
const QString TableFile =
    QStringLiteral(OMNISPOOL_SOURCE_DIR "/firmware/libraries/OmniSpoolDevice/src/data/OsdFilamentData.cpp");

const fil::Maker Makers[] = {{"Ünal", 0, 2}, {"Broken", 1, 9}, {"Lost", 7, 1}};
const fil::Material Materials[] = {{"PLA", 0, 2}, {"PETG", 2, 5}};
const fil::Color Colors[] = {{"Grün", 0x00FF00, 0, 6}, {"Klar", 0x3CD8100C, 0, 8}, {"Weiß™", 0, 3, 0}};
const fil::Values ValueSets[] = {{190, 220, {1000}, {175}}};
const fil::Table Small = {Makers, Materials, Colors, ValueSets, 3, 2, 3, 1};

ColorEntry color(const QString &hex, const QList<int> &weights = {1000},
                 const QList<double> &diameters = {1.75}, int minTemp = 190)
{
    ColorEntry c;
    c.name = u"Red"_s;
    c.material = u"PLA"_s;
    c.hex = hex;
    c.weights = weights;
    c.diameters = diameters;
    c.minTemp = minTemp;
    c.maxTemp = 220;
    return c;
}

// As in filament_db.json
QByteArray listOf(const QList<Manufacturer> &makers, const QString &date = u"2026-01-02T03:04:05Z"_s)
{
    QJsonArray list;
    for (const Manufacturer &m : makers) {
        QJsonArray colors;
        for (const ColorEntry &c : m.colors) {
            QJsonArray weights, diameters;
            for (const int w : c.weights)
                weights.append(w);
            for (const double d : c.diameters)
                diameters.append(d);
            QJsonObject spools;
            for (auto it = c.spoolWeights.begin(); it != c.spoolWeights.end(); ++it)
                spools.insert(QString::number(it.key()), it.value());
            colors.append(QJsonObject{{u"name"_s, c.name}, {u"material"_s, c.material}, {u"hex"_s, c.hex},
                                      {u"temp"_s, QJsonArray{c.minTemp, c.maxTemp}}, {u"weights"_s, weights},
                                      {u"diameters"_s, diameters}, {u"density"_s, c.density},
                                      {u"bed_temp"_s, QJsonArray{c.minBed, c.maxBed}}, {u"spool_weights"_s, spools}});
        }
        list.append(QJsonObject{{u"name"_s, m.name}, {u"materials"_s, QJsonArray::fromStringList(m.materials)},
                                {u"colors"_s, colors}});
    }
    // "manufacturers" would come first in QJsonDocument
    return "{\"updated\":\"" + date.toUtf8() + "\",\"manufacturers\":" + QJsonDocument(list).toJson(QJsonDocument::Compact) + '}';
}

} // namespace

void TestDeviceFilaments::initTestCase()
{
    qputenv("OMNISPOOL_FILAMENT_DB", DbFile.toUtf8());
    QVERIFY(m_db.load());
}

void TestDeviceFilaments::tableIsCurrent()
{
    QString error;
    QFile db(DbFile);
    QVERIFY(db.open(QIODevice::ReadOnly));
    const QByteArray table = devicefilaments::generate(db.readAll(), &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    if (qEnvironmentVariableIntValue("OMNISPOOL_UPDATE_DEVICE_FILAMENTS") == 1) {
        QFile out(TableFile);
        QVERIFY(out.open(QIODevice::WriteOnly | QIODevice::Truncate));
        QCOMPARE(out.write(table), table.size());
        return;
    }
    QFile in(TableFile);
    QVERIFY(in.open(QIODevice::ReadOnly | QIODevice::Text)); // CRLF checkouts
    QVERIFY2(in.readAll() == table,
             "OsdFilamentData.cpp is stale: cmake --build build --target update_device_filaments");
}

void TestDeviceFilaments::everyEntry()
{
    const fil::Table &t = fil::shipped();
    QCOMPARE(qsizetype(t.makerCount), m_db.manufacturers().size());
    QCOMPARE(QString::fromLatin1(fil::shippedDate()), m_db.file().date);
    int seen = 0;
    for (const Manufacturer &m : m_db.manufacturers()) {
        const int maker = fil::findMaker(t, m.name.toStdString());
        QVERIFY(maker >= 0);
        const fil::Range materials = fil::materials(t, maker);
        QCOMPARE(qsizetype(materials.count), m.materials.size());
        for (int i = 0; i < materials.count; ++i) {
            const int material = materials.first + i;
            QCOMPARE(QString::fromUtf8(t.materials[material].name), m.materials[i]);
            const QList<ColorEntry> wanted = m_db.colorsFor(m.name, m.materials[i]);
            const fil::Range colors = fil::colors(t, material);
            QCOMPARE(qsizetype(colors.count), wanted.size());
            for (int k = 0; k < colors.count; ++k, ++seen) {
                const fil::Color &c = t.colors[colors.first + k];
                const ColorEntry &w = wanted[k];
                QCOMPARE(QString::fromUtf8(c.name), w.name);
                QCOMPARE(QString::fromStdString(fil::hex(c)), w.hex.toUpper());
                const fil::Values *v = fil::values(t, colors.first + k);
                QVERIFY(v);
                QCOMPARE(int(v->minTemp), w.minTemp);
                QCOMPARE(int(v->maxTemp), w.maxTemp);
                for (int n = 0; n < fil::Values::MaxWeights; ++n)
                    QCOMPARE(int(v->weights[n]), w.weights.value(n, 0));
                for (int n = 0; n < fil::Values::MaxDiameters; ++n)
                    QCOMPARE(v->diameters[n] / 100.0, w.diameters.value(n, 0.0));
                QCOMPARE(int(v->minBed), w.minBed);
                QCOMPARE(int(v->maxBed), w.maxBed);
                QCOMPARE(v->density / 10000.0, w.density);
                for (int n = 0; n < fil::Values::MaxWeights; ++n)
                    QCOMPARE(v->spools[n] / 10.0, w.spoolWeights.value(w.weights.value(n, 0), 0.0));
            }
        }
    }
    QCOMPARE(seen, int(t.colorCount));
}

void TestDeviceFilaments::bounds()
{
    QCOMPARE(int(fil::materials(Small, 0).count), 2);
    QCOMPARE(int(fil::materials(Small, 1).count), 1); // cut at the end
    QCOMPARE(int(fil::materials(Small, 2).count), 0);
    QCOMPARE(int(fil::materials(Small, 3).count), 0);
    QCOMPARE(int(fil::materials(Small, -1).count), 0);
    QCOMPARE(int(fil::colors(Small, 0).count), 2);
    QCOMPARE(int(fil::colors(Small, 1).count), 1);
    QCOMPARE(int(fil::colors(Small, 2).count), 0);
    QCOMPARE(int(fil::colors(Small, -1).count), 0);
    QVERIFY(fil::values(Small, 0));
    QVERIFY(!fil::values(Small, 2)); // no such value set
    QVERIFY(!fil::values(Small, 3));
    QVERIFY(!fil::values(Small, -1));
    QCOMPARE(fil::findMaker(Small, "Lost"), 2);
    QCOMPARE(fil::findMaker(Small, "lost"), 2);
    QCOMPARE(fil::findMaker(Small, "los"), -1);
    QCOMPARE(fil::findMaker(Small, ""), -1);
}

void TestDeviceFilaments::hexCodes()
{
    QCOMPARE(fil::hex(Colors[0]), std::string("00FF00"));
    QCOMPARE(fil::hex(Colors[1]), std::string("3CD8100C"));
    QCOMPARE(fil::hex(Colors[2]), std::string());
}

void TestDeviceFilaments::fold_data()
{
    QTest::addColumn<QString>("text");
    QTest::addColumn<QString>("folded");
    QTest::newRow("empty") << QString() << QString();
    QTest::newRow("ascii") << u"PLA-CF Red 2"_s << u"pla-cf red 2"_s;
    QTest::newRow("umlauts") << u"ÄÖÜäöü"_s << u"aouaou"_s;
    QTest::newRow("accents") << u"ÀÅÇÉÎÑÓØÚÝ àåçéîñóøúýÿ"_s << u"aaceinoouy aaceinoouyy"_s;
    QTest::newRow("two letters") << u"ß Æ æ Þ þ"_s << u"ss ae ae th th"_s;
    QTest::newRow("no letters") << u"×÷™’"_s << u"×÷™’"_s;
}

void TestDeviceFilaments::fold()
{
    QFETCH(QString, text);
    QFETCH(QString, folded);
    QCOMPARE(QString::fromStdString(fil::fold(text.toStdString())), folded);
    QCOMPARE(fil::fold("a\xC3"), std::string("a\xC3")); // cut UTF-8
    QCOMPARE(fil::fold("\xC3" "A"), std::string("\xC3" "a"));
}

void TestDeviceFilaments::search()
{
    using List = std::vector<uint16_t>;
    QCOMPARE(fil::searchMakers(Small, ""), (List{0, 1, 2}));
    QCOMPARE(fil::searchMakers(Small, "UNA"), (List{0}));
    QCOMPARE(fil::searchMakers(Small, "ün"), (List{0}));
    QCOMPARE(fil::searchMakers(Small, "x"), List());
    const fil::Range all{0, 3};
    QCOMPARE(fil::searchColors(Small, all, "r"), (List{0, 1}));
    QCOMPARE(fil::searchColors(Small, all, "weiss"), (List{2}));
    QCOMPARE(fil::searchColors(Small, {1, 1}, "r"), (List{1}));
    QCOMPARE(fil::searchColors(Small, {2, 40}, ""), (List{2}));
    QCOMPARE(fil::searchColors(Small, {3, 1}, ""), List());
}

void TestDeviceFilaments::generatorRefuses_data()
{
    QTest::addColumn<ColorEntry>("entry");
    QTest::addColumn<QString>("why"); // empty: accepted
    QTest::newRow("valid") << color(u"FF0000"_s) << QString();
    QTest::newRow("no color") << color({}) << QString();
    QTest::newRow("8 digits") << color(u"ff0000aa"_s) << QString();
    QTest::newRow("7 digits") << color(u"FF00001"_s) << u"color code \"FF00001\""_s;
    QTest::newRow("not hex") << color(u"FF00GG"_s) << u"color code \"FF00GG\""_s;
    QTest::newRow("8 weights") << color(u"FF0000"_s, {1, 2, 3, 4, 5, 6, 7, 65535}) << QString();
    QTest::newRow("9 weights") << color(u"FF0000"_s, {1, 2, 3, 4, 5, 6, 7, 8, 9}) << u"PLA Red: 9 weights"_s;
    QTest::newRow("weight 0") << color(u"FF0000"_s, {0}) << u"PLA Red: weight 0"_s;
    QTest::newRow("weight 65536") << color(u"FF0000"_s, {65536}) << u"PLA Red: weight 65536"_s;
    QTest::newRow("no diameter") << color(u"FF0000"_s, {}, {}) << QString();
    QTest::newRow("4 diameters") << color(u"FF0000"_s, {}, {1, 2, 3, 4}) << u"PLA Red: 4 diameters"_s;
    QTest::newRow("diameter 1.755") << color(u"FF0000"_s, {}, {1.755}) << u"PLA Red: diameter 1.755"_s;
    QTest::newRow("diameter -1") << color(u"FF0000"_s, {}, {-1}) << u"PLA Red: diameter -1"_s;
    QTest::newRow("temperature -1") << color(u"FF0000"_s, {}, {}, -1) << u"PLA Red: temperature -1 to 220"_s;
    const auto with = [](double density, int bed, const QMap<int, double> &spools) {
        ColorEntry c = color(u"FF0000"_s, {1000});
        c.density = density;
        c.maxBed = bed;
        c.spoolWeights = spools;
        return c;
    };
    QTest::newRow("bed, density, spool") << with(1.1965, 110, {{1000, 219.2}}) << QString();
    QTest::newRow("bed -1") << with(1.24, -1, {}) << u"PLA Red: bed temperature 0 to -1"_s;
    QTest::newRow("density 1.23456") << with(1.23456, 60, {}) << u"PLA Red: density 1.23456"_s;
    QTest::newRow("density 7") << with(7, 60, {}) << u"PLA Red: density 7"_s;
    QTest::newRow("density -1") << with(-1, 60, {}) << u"PLA Red: density -1"_s;
    QTest::newRow("spool 0.05") << with(1.24, 60, {{1000, 0.05}}) << u"PLA Red: empty spool 0.05"_s;
    QTest::newRow("spool 6554") << with(1.24, 60, {{1000, 6554}}) << u"PLA Red: empty spool 6554"_s;
    QTest::newRow("spool of another weight") << with(1.24, 60, {{750, 200}}) << u"PLA Red: empty spool of a weight not listed"_s;
}

void TestDeviceFilaments::generatorRefuses()
{
    QFETCH(ColorEntry, entry);
    QFETCH(QString, why);
    const bool ok = why.isEmpty();
    QString error;
    const Manufacturer m{u"Maker \"1\""_s, {u"PLA"_s}, {entry}};
    const QByteArray table = devicefilaments::generate(listOf({m}), &error);
    QCOMPARE(!table.isEmpty(), ok);
    QCOMPARE(error.isEmpty(), ok);
    QVERIFY2(error.contains(why), qPrintable(error));
    QCOMPARE(table.contains("\"Maker \\\"1\\\"\""), ok);

    // Colors without a listed material, no date, nothing
    for (const QByteArray &bad : {listOf({{u"M"_s, {u"ABS"_s}, {entry}}}), listOf({m}, {}), listOf({}), QByteArray("{}"),
                                  QByteArray("x"), QByteArray()}) {
        QVERIFY(devicefilaments::generate(bad, &error).isEmpty());
        QVERIFY(!error.isEmpty());
    }
}

QTEST_GUILESS_MAIN(TestDeviceFilaments)
#include "tst_devicefilaments.moc"

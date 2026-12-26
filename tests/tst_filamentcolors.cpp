#include "core/filamentcheck.h"
#include "core/filamentcolors.h"

#include <QCoreApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QScopeGuard>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

class TestFilamentColors : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void nearestName_data();
    void nearestName();
    void ownColorsPerBrandAndMaterial();
    void ownColorReplacedByName();
    void ownColorRemoved();
    void sameResultAsParser();
    void lookup();
    void knownColor();
    void warnings();

private:
    static void fill(FilamentDb *db);
    QTemporaryDir m_dir;
};

void TestFilamentColors::initTestCase()
{
    QVERIFY(m_dir.isValid());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_dir.path());
    QCoreApplication::setOrganizationName(u"OmniSpoolTest"_s);
    QCoreApplication::setApplicationName(u"FilamentColors"_s);
}

void TestFilamentColors::init()
{
    QSettings().clear();
}

void TestFilamentColors::nearestName_data()
{
    QTest::addColumn<QString>("hex");
    QTest::addColumn<QString>("name");
    QTest::newRow("exact red") << u"FF0000"_s << u"red"_s;
    QTest::newRow("exact white") << u"FFFFFF"_s << u"white"_s;
    QTest::newRow("near black") << u"010101"_s << u"black"_s;
    QTest::newRow("near orange") << u"FFA501"_s << u"orange"_s;
    QTest::newRow("lower case") << u"00ff00"_s << u"lime"_s;
    QTest::newRow("three digits") << u"123"_s << QString();
    QTest::newRow("eight digits") << u"FF000080"_s << QString();
    QTest::newRow("not hex") << u"GG0000"_s << QString();
    QTest::newRow("empty") << QString() << QString();
}

void TestFilamentColors::nearestName()
{
    QFETCH(QString, hex);
    QFETCH(QString, name);
    QCOMPARE(filamentcolors::nearestName(hex), name);
}

void TestFilamentColors::ownColorsPerBrandAndMaterial()
{
    QVERIFY(filamentcolors::ownColors(u"Acme"_s, u"PLA"_s).isEmpty());
    filamentcolors::saveOwnColor(u"Acme"_s, u"PLA"_s, u"Night"_s, u"112233"_s);
    filamentcolors::saveOwnColor(u"Acme"_s, u"PETG"_s, u"Sky"_s, u"88CCFF"_s);
    filamentcolors::saveOwnColor(u"Other"_s, u"PLA"_s, u"Sand"_s, u"C2B280"_s);
    const QList<ColorEntry> pla = filamentcolors::ownColors(u"Acme"_s, u"pla"_s);
    QCOMPARE(pla.size(), 1);
    QCOMPARE(pla.first().name, u"Night"_s);
    QCOMPARE(pla.first().hex, u"112233"_s);
    QCOMPARE(pla.first().material, u"PLA"_s);
    QCOMPARE(filamentcolors::ownColors(u"Acme"_s, u"PETG"_s).size(), 1);
    QVERIFY(filamentcolors::ownColors(u"acme"_s, u"PLA"_s).isEmpty()); // brand exact
    QVERIFY(filamentcolors::ownColors(u"Acme"_s, QString()).isEmpty());
}

void TestFilamentColors::ownColorReplacedByName()
{
    filamentcolors::saveOwnColor(u"Acme"_s, u"PLA"_s, u"Night"_s, u"112233"_s);
    filamentcolors::saveOwnColor(u"Acme"_s, u"PLA"_s, u"Day"_s, u"FFEEDD"_s);
    filamentcolors::saveOwnColor(u"Acme"_s, u"PLA"_s, u"Night"_s, u"000011"_s);
    const QList<ColorEntry> colors = filamentcolors::ownColors(u"Acme"_s, u"PLA"_s);
    QCOMPARE(colors.size(), 2);
    QCOMPARE(colors.at(0).name, u"Day"_s);
    QCOMPARE(colors.at(1).name, u"Night"_s);
    QCOMPARE(colors.at(1).hex, u"000011"_s);
}

void TestFilamentColors::ownColorRemoved()
{
    filamentcolors::saveOwnColor(u"Acme"_s, u"PLA"_s, u"Night"_s, u"112233"_s);
    filamentcolors::saveOwnColor(u"Acme"_s, u"PETG"_s, u"Night"_s, u"112233"_s);
    filamentcolors::removeOwnColor(u"Acme"_s, u"PLA"_s, u"Unknown"_s); // no effect
    QCOMPARE(filamentcolors::ownColors(u"Acme"_s, u"PLA"_s).size(), 1);
    filamentcolors::removeOwnColor(u"Acme"_s, u"pla"_s, u"Night"_s);
    QVERIFY(filamentcolors::ownColors(u"Acme"_s, u"PLA"_s).isEmpty());
    QCOMPARE(filamentcolors::ownColors(u"Acme"_s, u"PETG"_s).size(), 1);
}

void TestFilamentColors::fill(FilamentDb *db)
{
    QVERIFY(db->compileAndApply(R"([
        {"manufacturer":"Acme","material":"PLA","name":"Red","color_hex":"FF0000"},
        {"manufacturer":"Acme","material":"PLA","name":"Clear","color_hex":"00FFFFFF"},
        {"manufacturer":"Acme","material":"PETG","name":"Red","color_hex":"00FF00"}])"));
}

// Same result as tools/parsers/spoolmandb.py
void TestFilamentColors::sameResultAsParser()
{
    const auto read = [](const QString &path) {
        QFile f(path);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    };
    const QString vectors = QStringLiteral(SPOOLMANDB_VECTORS), saved = m_dir.filePath(u"db.json"_s);
    const QByteArray before = qgetenv("OMNISPOOL_FILAMENT_DB");
    const auto restore = qScopeGuard([before] { qputenv("OMNISPOOL_FILAMENT_DB", before); });
    qputenv("OMNISPOOL_FILAMENT_DB", saved.toUtf8());
    FilamentDb db;
    QVERIFY(db.compileAndApply(read(vectors + u"/filaments.json"_s)));
    QVERIFY(db.save());
    const QJsonArray expected = QJsonDocument::fromJson(read(vectors + u"/expected.json"_s)).array();
    QCOMPARE(expected.size(), 1);
    QCOMPARE(QJsonDocument::fromJson(read(saved)).object().value(u"manufacturers"_s).toArray(), expected);
}

void TestFilamentColors::lookup()
{
    FilamentDb db;
    fill(&db);
    const auto hex = [&db](const QString &brand, const QString &material, const QString &name) {
        const ColorEntry *entry = db.find(brand, material, name);
        return entry ? entry->hex : u"-"_s;
    };
    QCOMPARE(hex(u"acme"_s, u"pla"_s, u"Red"_s), u"FF0000"_s);
    QCOMPARE(hex(u"Acme"_s, u"PETG"_s, u"Red"_s), u"00FF00"_s);
    QVERIFY(hex(u"Acme"_s, QString(), u"Red"_s) != u"-"_s); // any material
    QCOMPARE(hex(u"Acme"_s, u"PLA"_s, u"red"_s), u"-"_s);
    QCOMPARE(hex(u"Acme"_s, u"PLA"_s, QString()), u"-"_s);
    QCOMPARE(hex(u"Other"_s, u"PLA"_s, u"Red"_s), u"-"_s);
    QCOMPARE(hex(u"Acme"_s, u"ABS"_s, u"Red"_s), u"-"_s);
    QCOMPARE(db.materialsOf(u"ACME"_s).size(), 2);
    QVERIFY(db.materialsOf(u"x"_s).isEmpty() && db.materialsOf(QString()).isEmpty());
}

void TestFilamentColors::knownColor()
{
    FilamentDb db;
    fill(&db);
    filamentcolors::saveOwnColor(u"Acme"_s, u"PLA"_s, u"Night"_s, u"112233"_s);
    filamentcolors::saveOwnColor(u"Acme"_s, u"PLA"_s, u"Red"_s, u"0000FF"_s);
    filamentcolors::saveOwnColor(u"Acme"_s, u"PLA"_s, u"Clear"_s, u"FEFEFE"_s);
    const auto known = [&db](const QString &name) {
        const std::optional<ColorEntry> color = filamentcheck::knownColor(db, u"Acme"_s, u"PLA"_s, name);
        return color ? color->rgb() : u"-"_s;
    };
    QCOMPARE(known(u"Red"_s), u"FF0000"_s); // the list first
    QCOMPARE(known(u"Night"_s), u"112233"_s);
    QCOMPARE(known(u"Clear"_s), QString()); // listed, place of alpha unknown
    QCOMPARE(known(QString()), u"-"_s);
    QCOMPARE(known(u"Nope"_s), u"-"_s);
    QVERIFY(!filamentcolors::ownColor(u"acme"_s, u"PLA"_s, u"Night"_s)); // brand exact
}

void TestFilamentColors::warnings()
{
    FilamentDb db;
    fill(&db);
    filamentcolors::saveOwnColor(u"Acme"_s, u"PLA"_s, u"Night"_s, u"112233"_s);
    filamentcolors::saveOwnColor(u"Acme"_s, u"PLA"_s, u"Clear"_s, u"FEFEFE"_s);
    const auto hints = [&db](const QString &color, const QString &hex) {
        OpenSpoolData data;
        data.type = data.material = u"PLA"_s;
        data.brand = u"Acme"_s;
        data.colorName = color;
        data.colorHex = hex;
        return filamentcheck::warnings(data, db);
    };
    QCOMPARE(hints(u"Red"_s, u"112233"_s),
             QStringList{u"The color code 112233 does not fit the color Red (FF0000)."_s});
    QVERIFY(hints(u"Clear"_s, u"112233"_s).isEmpty());
    QVERIFY(hints(u"Night"_s, u"112233"_s).isEmpty());
    QVERIFY(hints(u"Night"_s, u"xyz"_s).isEmpty());
    QCOMPARE(hints(u"Night"_s, u"445566"_s).size(), 1);
    QVERIFY(hints(QString(), u"112233"_s).isEmpty());
}

QTEST_GUILESS_MAIN(TestFilamentColors)
#include "tst_filamentcolors.moc"

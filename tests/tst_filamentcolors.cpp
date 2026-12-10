#include "core/filamentcolors.h"

#include <QCoreApplication>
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

private:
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

QTEST_GUILESS_MAIN(TestFilamentColors)
#include "tst_filamentcolors.moc"

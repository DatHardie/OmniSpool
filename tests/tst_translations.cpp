#include <QDir>
#include <QTest>
#include <QTranslator>

using namespace Qt::StringLiterals;

// Prueft die gebaute deutsche Uebersetzung
class TestTranslations : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void translatesKeyTexts_data();
    void translatesKeyTexts();
    void keepsPlaceholders();

private:
    QTranslator m_de;
};

void TestTranslations::initTestCase()
{
    QVERIFY(m_de.load(QDir(QStringLiteral(OMNISPOOL_QM_DIR)).filePath(u"OmniSpool_de.qm"_s)));
}

void TestTranslations::translatesKeyTexts_data()
{
    QTest::addColumn<QString>("context");
    QTest::addColumn<QString>("source");
    QTest::addColumn<QString>("expected");
    QTest::newRow("connect") << u"ReaderPanel"_s << u"Connect"_s << u"Verbinden"_s;
    QTest::newRow("tab") << u"MainWindow"_s << u"Diagnostics"_s << u"Diagnose"_s;
    QTest::newRow("planned") << u"Planned"_s << u"%1 (planned)"_s << u"%1 (geplant)"_s;
    QTest::newRow("umlaut") << u"DiagnosticsTab"_s << u"Device"_s << u"Gerät"_s;
}

void TestTranslations::translatesKeyTexts()
{
    QFETCH(QString, context);
    QFETCH(QString, source);
    QFETCH(QString, expected);
    QCOMPARE(m_de.translate(context.toLatin1(), source.toUtf8()), expected);
}

void TestTranslations::keepsPlaceholders()
{
    const QString de = m_de.translate("BambuTab", "Randomly chosen dump: UID %1 (%2 / %3, %4 of %5)");
    for (int i = 1; i <= 5; ++i)
        QVERIFY(de.contains(u"%%1"_s.arg(i)));
    QVERIFY(m_de.translate("MainWindow", "unknown text").isEmpty());
}

QTEST_GUILESS_MAIN(TestTranslations)
#include "tst_translations.moc"

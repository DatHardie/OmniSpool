#include <QDir>
#include <QFile>
#include <QRegularExpression>
#include <QTest>
#include <QTranslator>
#include <QXmlStreamReader>

using namespace Qt::StringLiterals;

// Checks the built German translation
class TestTranslations : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void translatesKeyTexts_data();
    void translatesKeyTexts();
    void keepsPlaceholders();
    void countedTexts();
    void findsMasculineTag_data();
    void findsMasculineTag();
    void tagIsNeuter();

private:
    QTranslator m_de;
};

namespace {

// "das Tag": finds masculine articles and endings
bool masculineTag(const QString &text)
{
    static const QRegularExpression re(
        uR"re(\b(?:[Dd]er|[Dd]en|[Dd]iese[rn]|[KkSsMm]?[Ee]inen|[Jj]ede[rn]|[Ww]elche[rn]|[Dd]erselbe|[Dd]enselben))re"
        uR"re((?: \w+en?| \S+- oder)? (?:[\w/+-]*Tag|NTAG\w*)(?![\w-]))re"
        uR"re(|\b(?!(?:od|ab|wied)er\b)\w+er (?:[\w/+-]*Tag|NTAG\w*)(?![\w-]))re"
        uR"re(|^\w+en Tag(?![\w-]))re"_s,
        QRegularExpression::UseUnicodePropertiesOption);
    return re.match(text).hasMatch();
}

} // namespace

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
    // Starts the German flash question
    QTest::newRow("flash question") << u"FirmwareUpdate"_s << u"the OmniSpool firmware v%1"_s << u"OmniSpool-Firmware v%1"_s;
}

void TestTranslations::translatesKeyTexts()
{
    QFETCH(QString, context);
    QFETCH(QString, source);
    QFETCH(QString, expected);
    QCOMPARE(m_de.translate(context.toLatin1(), source.toUtf8()), expected);
}

// "1 password", "2 passwords": also in English
void TestTranslations::countedTexts()
{
    QTranslator en;
    QVERIFY(en.load(QDir(QStringLiteral(OMNISPOOL_QM_DIR)).filePath(u"OmniSpool_en.qm"_s)));
    const char *source = "Send %n saved password(s) to the display device?";
    QCOMPARE(en.translate("PasswordTransfer", source, nullptr, 1), u"Send %n saved password to the display device?"_s);
    for (const int many : {0, 2, 21})
        QCOMPARE(en.translate("PasswordTransfer", source, nullptr, many),
                 u"Send %n saved passwords to the display device?"_s);
    QCOMPARE(m_de.translate("PasswordTransfer", source, nullptr, 1),
             u"%n gespeichertes Passwort an das Display-Gerät senden?"_s);
    QCOMPARE(m_de.translate("PasswordTransfer", source, nullptr, 2),
             u"%n gespeicherte Passwörter an das Display-Gerät senden?"_s);
    // Every counted text has its English forms
    QFile ts(QStringLiteral(OMNISPOOL_SOURCE_DIR "/translations/OmniSpool_en.ts"));
    QVERIFY(ts.open(QIODevice::ReadOnly));
    const QByteArray text = ts.readAll();
    QVERIFY(text.contains("numerus=\"yes\""));
    QVERIFY(!text.contains("unfinished") && !text.contains("<numerusform></numerusform>"));
}

void TestTranslations::keepsPlaceholders()
{
    const QString de = m_de.translate("BambuTab", "Randomly chosen dump: UID %1 (%2 / %3, %4 of %5)");
    for (int i = 1; i <= 5; ++i)
        QVERIFY(de.contains(u"%%1"_s.arg(i)));
    QVERIFY(m_de.translate("MainWindow", "unknown text").isEmpty());
}

void TestTranslations::findsMasculineTag_data()
{
    QTest::addColumn<QString>("text");
    QTest::addColumn<bool>("masculine");
    QTest::newRow("article") << u"Den Tag auflegen"_s << true;
    QTest::newRow("adjective") << u"Leerer Tag"_s << true;
    QTest::newRow("accusative") << u"Anderen Tag auflegen"_s << true;
    QTest::newRow("umlaut") << u"ein geschützter Tag"_s << true;
    QTest::newRow("compound") << u"einen leeren Magic-Tag"_s << true;
    QTest::newRow("two types") << u"einen NTAG21x- oder MIFARE-Classic-Tag"_s << true;
    QTest::newRow("chip") << u"auf den NTAG215"_s << true;
    QTest::newRow("neuter") << u"Das Tag auflegen"_s << false;
    QTest::newRow("none") << u"kein Tag"_s << false;
    QTest::newRow("plural") << u"auf den Tags"_s << false;
    QTest::newRow("dative") << u"zu einem anderen Tag"_s << false;
    QTest::newRow("password") << u"der gespeicherten Tag-Passwörter"_s << false;
    QTest::newRow("neuter types") << u"ein NTAG21x- oder MIFARE-Classic-Tag"_s << false;
    QTest::newRow("memory") << u"Der NTAG-Speicher"_s << false;
}

void TestTranslations::findsMasculineTag()
{
    QFETCH(QString, text);
    QFETCH(bool, masculine);
    QCOMPARE(masculineTag(text), masculine);
}

void TestTranslations::tagIsNeuter()
{
    QFile file(QStringLiteral(OMNISPOOL_SOURCE_DIR "/translations/OmniSpool_de.ts"));
    QVERIFY(file.open(QIODevice::ReadOnly));
    QXmlStreamReader xml(&file);
    QStringList wrong;
    int texts = 0;
    while (!xml.atEnd()) {
        xml.readNext();
        if (!xml.isStartElement() || xml.name() != "translation"_L1)
            continue;
        const QString text = xml.readElementText(QXmlStreamReader::IncludeChildElements);
        ++texts;
        if (masculineTag(text))
            wrong << text;
    }
    QVERIFY2(!xml.hasError(), qPrintable(xml.errorString()));
    QVERIFY(texts > 0);
    QVERIFY2(wrong.isEmpty(), qPrintable(wrong.join(u"\n"_s)));
}

QTEST_GUILESS_MAIN(TestTranslations)
#include "tst_translations.moc"

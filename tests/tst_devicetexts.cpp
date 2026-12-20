#include "devicetexts.h"

#include <OsdTexts.h>

#include <QDirIterator>
#include <QFile>
#include <QRegularExpression>
#include <QSet>
#include <QTemporaryDir>
#include <QTest>
#include <QXmlStreamReader>

#include <cstring>

using namespace Qt::StringLiterals;

// Device text table from OmniSpool_de.ts and its lookup
class TestDeviceTexts : public QObject
{
    Q_OBJECT

private slots:
    void tableIsCurrent();
    void everyTextInTs();
    void scannerReadsLiterals();
    void tableIsSorted();
    void everyEntryFound();
    void lookupFallsBack();
    void renderWithArguments();
    void languageCodes_data();
    void languageCodes();
    void generatorSelects();
    void generatorEscapes();
    void generatorRefuses_data();
    void generatorRefuses();

private:
    QString writeTs(const QByteArray &messages);
    QTemporaryDir m_dir;
    int m_count = 0;
};

namespace {

const QString TsFile = QStringLiteral(OMNISPOOL_SOURCE_DIR "/translations/OmniSpool_de.ts");
const QString TableFile =
    QStringLiteral(OMNISPOOL_SOURCE_DIR "/firmware/libraries/OmniSpoolDevice/src/i18n/OsdTextsDe.cpp");

using Key = QPair<QByteArray, QByteArray>;

// C string literal content, common escapes only
QByteArray unescape(const QByteArray &in)
{
    QByteArray out;
    for (qsizetype i = 0; i < in.size(); ++i) {
        if (in[i] != '\\' || i + 1 == in.size()) {
            out += in[i];
            continue;
        }
        const char c = in[++i];
        if (c >= '0' && c <= '7') {
            int v = 0, n = 0;
            for (; n < 3 && i < in.size() && in[i] >= '0' && in[i] <= '7'; ++n, ++i)
                v = v * 8 + (in[i] - '0');
            --i;
            out += char(v);
        } else {
            out += c == 'n' ? '\n' : c == 't' ? '\t' : c == 'r' ? '\r' : c;
        }
    }
    return out;
}

// OSC_TR("context", "source" "more") in source code
QList<Key> oscTexts(const QByteArray &code)
{
    static const QRegularExpression call(
        uR"re(OSC_TR\(\s*"((?:[^"\\]|\\.)*)"\s*,((?:\s*"(?:[^"\\]|\\.)*")+)\s*\))re"_s);
    static const QRegularExpression piece(uR"re("((?:[^"\\]|\\.)*)")re"_s);
    QList<Key> keys;
    const QString text = QString::fromUtf8(code);
    for (auto m = call.globalMatch(text); m.hasNext();) {
        const auto match = m.next();
        QByteArray source;
        for (auto p = piece.globalMatch(match.captured(2)); p.hasNext();)
            source += unescape(p.next().captured(1).toUtf8());
        keys.append({unescape(match.captured(1).toUtf8()), source});
    }
    return keys;
}

// Messages of the .ts with a device location
QSet<Key> tsDeviceKeys(const QString &tsFile)
{
    QSet<Key> keys;
    QFile file(tsFile);
    if (!file.open(QIODevice::ReadOnly))
        return keys;
    QXmlStreamReader xml(&file);
    QByteArray context, source;
    bool device = false;
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isStartElement() && xml.name() == "name"_L1) {
            context = xml.readElementText().toUtf8();
        } else if (xml.isStartElement() && xml.name() == "message"_L1) {
            device = false;
        } else if (xml.isStartElement() && xml.name() == "location"_L1) {
            const QString f = xml.attributes().value("filename"_L1).toString();
            device = device || f.contains("OmniSpoolCore/"_L1) || f.contains("OmniSpoolDevice/"_L1);
        } else if (xml.isStartElement() && xml.name() == "source"_L1) {
            source = xml.readElementText().toUtf8();
        } else if (xml.isEndElement() && xml.name() == "message"_L1 && device) {
            keys.insert({context, source});
        }
    }
    return keys;
}

QByteArray message(const char *file, const char *source, const QByteArray &translation,
                   const QByteArray &extra = {})
{
    return "<message" + extra + "><location filename=\"" + file + "\" line=\"1\"/><source>" + source
           + "</source>" + translation + "</message>";
}

} // namespace

QString TestDeviceTexts::writeTs(const QByteArray &body)
{
    const QString path = m_dir.filePath(u"t%1.ts"_s.arg(++m_count));
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return {};
    f.write("<?xml version=\"1.0\" encoding=\"utf-8\"?>\n<!DOCTYPE TS>\n<TS version=\"2.1\" language=\"de_DE\">"
            + body + "</TS>\n");
    return path;
}

void TestDeviceTexts::tableIsCurrent()
{
    QString error;
    const QByteArray table = devicetexts::generate(TsFile, "German", &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    if (qEnvironmentVariableIntValue("OMNISPOOL_UPDATE_DEVICE_TEXTS") == 1) {
        QFile out(TableFile);
        QVERIFY(out.open(QIODevice::WriteOnly | QIODevice::Truncate));
        QCOMPARE(out.write(table), table.size());
        return;
    }
    QFile in(TableFile);
    QVERIFY(in.open(QIODevice::ReadOnly | QIODevice::Text)); // CRLF checkouts
    QVERIFY2(in.readAll() == table, "OsdTextsDe.cpp is stale: cmake --build build --target update_device_texts");
}

void TestDeviceTexts::everyTextInTs()
{
    // update_translations was run for every OSC_TR
    const QSet<Key> ts = tsDeviceKeys(TsFile);
    QVERIFY(!ts.isEmpty());
    int found = 0;
    for (const char *dir : {"/firmware/libraries/OmniSpoolCore/src", "/firmware/libraries/OmniSpoolDevice/src"}) {
        QDirIterator it(QStringLiteral(OMNISPOOL_SOURCE_DIR) + QLatin1StringView(dir), {u"*.cpp"_s, u"*.h"_s},
                        QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            QFile f(it.next());
            QVERIFY(f.open(QIODevice::ReadOnly));
            const QByteArray code = f.readAll();
            const QList<Key> keys = oscTexts(code);
            // Every call read, except the #define
            static const QRegularExpression call(uR"(\bOSC_TR\s*\()"_s);
            qsizetype calls = 0;
            for (auto m = call.globalMatch(QString::fromUtf8(code)); m.hasNext(); m.next())
                ++calls;
            if (code.contains("#define OSC_TR("))
                --calls;
            QVERIFY2(keys.size() == calls, qPrintable(f.fileName() + u": OSC_TR without literal texts"_s));
            for (const Key &k : keys) {
                ++found;
                QVERIFY2(ts.contains(k), qPrintable(u"%1: %2 \"%3\" is not in OmniSpool_de.ts, run update_translations"_s
                                                        .arg(f.fileName(), QString::fromUtf8(k.first),
                                                             QString::fromUtf8(k.second))));
            }
        }
    }
    QVERIFY(found > 0);
}

void TestDeviceTexts::scannerReadsLiterals()
{
    const QList<Key> keys = oscTexts(R"(x = OSC_TR("Ctx", "Say \"hi\"\n" "more").arg(1);
#define OSC_TR(context, source) ::osc::Text(context, source)
OSC_TR( "C2" ,
        "multi\303\244line" )
tr("Ctx", "not a device text"); OSC_TR(name, "no literal context"))"_ba);
    QCOMPARE(keys.size(), 2);
    QCOMPARE(keys[0], Key("Ctx"_ba, "Say \"hi\"\nmore"_ba));
    QCOMPARE(keys[1], Key("C2"_ba, "multi\303\244line"_ba));
    QVERIFY(oscTexts("OSC_TR(\"open\", \"no end\""_ba).isEmpty());
    QVERIFY(tsDeviceKeys(m_dir.filePath(u"missing.ts"_s)).isEmpty());
}

void TestDeviceTexts::tableIsSorted()
{
    QVERIFY(osd::texts::GermanCount > 0);
    for (std::size_t i = 1; i < osd::texts::GermanCount; ++i) {
        const auto &a = osd::texts::German[i - 1];
        const auto &b = osd::texts::German[i];
        const int c = std::strcmp(a.context, b.context);
        QVERIFY2(c < 0 || (c == 0 && std::strcmp(a.source, b.source) < 0), b.source);
    }
}

void TestDeviceTexts::everyEntryFound()
{
    QString error;
    const QList<devicetexts::Entry> entries = devicetexts::read(TsFile, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(entries.size(), qsizetype(osd::texts::GermanCount));
    for (const devicetexts::Entry &e : entries) {
        const char *de = osd::texts::translate(osd::texts::Language::German, e.context.constData(),
                                               e.source.constData());
        QCOMPARE(QByteArray(de), e.translation);
    }
}

void TestDeviceTexts::lookupFallsBack()
{
    using osd::texts::Language;
    const char *source = "Display stays on";
    QCOMPARE(QByteArray(osd::texts::translate(Language::German, "OsdHome", source)), "Display bleibt an"_ba);
    // English, unknown text or context: the source pointer
    QVERIFY(osd::texts::translate(Language::English, "OsdHome", source) == source);
    const char *unknown = "no such text";
    QVERIFY(osd::texts::translate(Language::German, "OsdHome", unknown) == unknown);
    QVERIFY(osd::texts::translate(Language::German, "NoContext", source) == source);
    QVERIFY(osd::texts::translate(Language::German, "osdhome", source) == source);
    const char *empty = "";
    QVERIFY(osd::texts::translate(Language::German, empty, empty) == empty);
    QVERIFY(osd::texts::translate(Language::German, nullptr, source) == source);
    QVERIFY(osd::texts::translate(Language::German, "OsdHome", nullptr) == nullptr);
}

void TestDeviceTexts::renderWithArguments()
{
    using osd::texts::Language;
    osd::texts::setLanguage(Language::German);
    QCOMPARE(osd::texts::language(), Language::German);
    QCOMPARE(osd::texts::render(OSC_TR("OsdHome", "Display off after %1 s").arg(180)),
             std::string("Display aus nach 180 s"));
    QCOMPARE(osd::texts::render(OSC_TR("OsdHome", "unknown %1").arg("x")), std::string("unknown x"));
    osd::texts::setLanguage(Language::English);
    QCOMPARE(osd::texts::render(OSC_TR("OsdHome", "Display off after %1 s").arg(180)),
             std::string("Display off after 180 s"));
}

void TestDeviceTexts::languageCodes_data()
{
    QTest::addColumn<QByteArray>("code");
    QTest::addColumn<bool>("german");
    QTest::newRow("de") << "de"_ba << true;
    QTest::newRow("en") << "en"_ba << false;
    QTest::newRow("empty") << ""_ba << false;
    QTest::newRow("upper") << "DE"_ba << false;
    QTest::newRow("longer") << "de_DE"_ba << false;
    QTest::newRow("other") << "fr"_ba << false;
}

void TestDeviceTexts::languageCodes()
{
    QFETCH(QByteArray, code);
    QFETCH(bool, german);
    const auto language = osd::texts::fromCode(code.constData());
    QCOMPARE(language == osd::texts::Language::German, german);
    QCOMPARE(QByteArray(osd::texts::code(language)), german ? "de"_ba : "en"_ba);
    QCOMPARE(osd::texts::fromCode(nullptr), osd::texts::Language::English);
}

void TestDeviceTexts::generatorSelects()
{
    const QString ts = writeTs(
        "<context><name>Zeta</name>"
        + message("../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp", "b", "<translation>B</translation>")
        + message("../firmware/libraries/OmniSpoolDevice/src/ui/OsdHome.cpp", "a", "<translation>A</translation>")
        + message("../src/core/mfc.cpp", "app only", "<translation>nur App</translation>")
        + message("../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp", "open",
                  "<translation type=\"unfinished\">offen</translation>")
        + message("../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp", "empty", "<translation></translation>")
        + message("../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp", "gone",
                  "<translation type=\"vanished\">weg</translation>")
        + "</context><context><name>Alpha</name>"
        + message("../src/core/mfc.cpp", "both", "<translation>beide</translation>")
              .replace("</source>", "</source><location filename=\"../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp\" line=\"2\"/>")
        + "</context>");
    QString error;
    const QList<devicetexts::Entry> e = devicetexts::read(ts, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(e.size(), 3);
    QCOMPARE(e[0].context + '/' + e[0].source, "Alpha/both"_ba);
    QCOMPARE(e[1].context + '/' + e[1].source + '=' + e[1].translation, "Zeta/a=A"_ba);
    QCOMPARE(e[2].context + '/' + e[2].source + '=' + e[2].translation, "Zeta/b=B"_ba);
    const QByteArray table = devicetexts::generate(ts, "Test", &error);
    QVERIFY(error.isEmpty());
    QVERIFY(table.contains("const Entry Test[] = {\n    {\"Alpha\", \"both\", \"beide\"},\n"));
    QVERIFY(table.contains("const std::size_t TestCount = sizeof Test / sizeof Test[0];"));
}

void TestDeviceTexts::generatorEscapes()
{
    const QString ts = writeTs(
        "<context><name>C</name>"
        + message("../firmware/libraries/OmniSpoolDevice/src/ui/OsdHome.cpp", "Say &quot;%1&quot;\\n?",
                  "<translation>Sag „%1“\nÄ\\</translation>")
        + "</context>");
    QString error;
    const QByteArray table = devicetexts::generate(ts, "German", &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    // UTF-8 as octal escapes, quotes, backslash, newline
    QVERIFY2(table.contains(R"({"C", "Say \"%1\"\\n?", "Sag \342\200\236%1\342\200\234\n\303\204\\"},)"),
             table.constData());
    // ?? would start a trigraph
    const QString question = writeTs(
        "<context><name>D</name>"
        + message("../firmware/libraries/OmniSpoolDevice/src/ui/OsdHome.cpp", "What?\?\?", "<translation>Was?\?!</translation>")
        + "</context>");
    QVERIFY2(devicetexts::generate(question, "German", &error).contains(R"({"D", "What?\?\?", "Was?\?!"},)"),
             qPrintable(error));
}

void TestDeviceTexts::generatorRefuses_data()
{
    const char *dev = "../firmware/libraries/OmniSpoolCore/src/OscMfc.cpp";
    QTest::addColumn<QByteArray>("body");
    QTest::addColumn<QString>("expected");
    QTest::newRow("plural") << "<context><name>C</name>"
                                   + message(dev, "%n tags", "<translation><numerusform>%n Tag</numerusform></translation>",
                                             " numerus=\"yes\"")
                                   + "</context>"
                            << u"plural forms and comments"_s;
    QTest::newRow("comment") << "<context><name>C</name>"
                                    + message(dev, "Open", "<comment>door</comment><translation>Auf</translation>")
                                    + "</context>"
                             << u"plural forms and comments"_s;
    QTest::newRow("twice") << "<context><name>C</name>" + message(dev, "x", "<translation>1</translation>")
                                  + message(dev, "x", "<translation>2</translation>") + "</context>"
                           << u"appears twice"_s;
    QTest::newRow("no device texts")
        << "<context><name>C</name>" + message("../src/core/mfc.cpp", "x", "<translation>1</translation>")
               + "</context>"
        << u"has no translated device texts"_s;
    QTest::newRow("mismatch") << "<context><name>C</name><message>"_ba << u"tag mismatch"_s;
    QTest::newRow("child element")
        << "<context><name>C</name>" + message(dev, "x", "<translation>a<byte value=\"x9\"/></translation>")
               + "</context>"
        << u"Expected character data"_s;
}

void TestDeviceTexts::generatorRefuses()
{
    QFETCH(QByteArray, body);
    QFETCH(QString, expected);
    QString error;
    QVERIFY(devicetexts::generate(writeTs(body), "German", &error).isEmpty());
    QVERIFY2(error.contains(expected), qPrintable(error));
    QVERIFY(devicetexts::generate(m_dir.filePath(u"missing.ts"_s), "German", &error).isEmpty());
    QVERIFY(error.startsWith(u"cannot open"_s));
    // Not a .ts file, cut off, empty
    const QList<QPair<QByteArray, QString>> files = {
        {"<html></html>", u"not a .ts file"_s},
        {"<?xml version=\"1.0\"?><TS><context><name>C</name>", u"Premature end"_s},
        {"", u"Premature end"_s},
    };
    for (const auto &[content, why] : files) {
        const QString other = m_dir.filePath(u"other%1.ts"_s.arg(++m_count));
        QFile f(other);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(content);
        f.close();
        QVERIFY(devicetexts::read(other, &error).isEmpty());
        QVERIFY2(error.contains(why), qPrintable(error));
    }
}

QTEST_GUILESS_MAIN(TestDeviceTexts)
#include "tst_devicetexts.moc"

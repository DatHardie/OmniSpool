#include "devicetexts.h"

#include <OsdTexts.h>

#include <QDir>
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
    void scannerReadsGuards();
    void scannerRefuses_data();
    void scannerRefuses();
    void generatorGuards();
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

// OSC_TR("context", "source" "more") in source code
QList<Key> oscTexts(const QByteArray &code)
{
    QString error;
    QList<Key> keys;
    for (const devicetexts::Use &use : devicetexts::scan(code, &error))
        keys.append({use.context, use.source});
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
            static const QRegularExpression call(uR"(\bOSC_(TR|STEP)\s*\()"_s);
            qsizetype calls = 0;
            for (auto m = call.globalMatch(QString::fromUtf8(code)); m.hasNext(); m.next())
                ++calls;
            calls -= code.count("#define OSC_TR(") + code.count("#define OSC_STEP(");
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
    const char *source = "Settings";
    QCOMPARE(QByteArray(osd::texts::translate(Language::German, "OsdUi", source)), "Einstellungen"_ba);
    // English, unknown text or context: the source pointer
    QVERIFY(osd::texts::translate(Language::English, "OsdUi", source) == source);
    const char *unknown = "no such text";
    QVERIFY(osd::texts::translate(Language::German, "OsdUi", unknown) == unknown);
    QVERIFY(osd::texts::translate(Language::German, "NoContext", source) == source);
    QVERIFY(osd::texts::translate(Language::German, "osdui", source) == source);
    const char *empty = "";
    QVERIFY(osd::texts::translate(Language::German, empty, empty) == empty);
    QVERIFY(osd::texts::translate(Language::German, nullptr, source) == source);
    QVERIFY(osd::texts::translate(Language::German, "OsdUi", nullptr) == nullptr);
}

void TestDeviceTexts::renderWithArguments()
{
    using osd::texts::Language;
    osd::texts::setLanguage(Language::German);
    QCOMPARE(osd::texts::language(), Language::German);
    QCOMPARE(osd::texts::render(OSC_TR("OsdUi", "%1 of %2 MB").arg("1").arg("2")),
             std::string("1 von 2 MB"));
    QCOMPARE(osd::texts::render(OSC_TR("OsdUi", "unknown %1").arg("x")), std::string("unknown x"));
    osd::texts::setLanguage(Language::English);
    QCOMPARE(osd::texts::render(OSC_TR("OsdUi", "%1 of %2 MB").arg("1").arg("2")),
             std::string("1 of 2 MB"));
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
        + message("../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp", "a", "<translation>A</translation>")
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

void TestDeviceTexts::scannerReadsGuards()
{
    QString error;
    const QList<devicetexts::Use> uses = devicetexts::scan(R"(#ifndef HEADER_H
#define HEADER_H
OSC_TR("C", "always");
#if OSC_FEATURE_ONE // comment
OSC_TR("C", "one");
#  if OSC_FEATURE_TWO
OSC_TR("C",
       "both");
#  endif
#ifdef OTHER
OSC_TR("C", "one, other");
#endif
#else
OSC_TR("C", "without one");
#endif
#if OSC_FEATURE_ONE || OTHER
OSC_TR("C", "mixed");
#endif
#if defined(OSC_FEATURE_ONE)
OSC_TR("C", "defined");
#endif
#ifdef OSC_FEATURE_ONE
OSC_TR("C", "ifdef");
#endif
// #if OSC_FEATURE_ONE
OSC_TR("C", "comment");
#if OSC_FEATURE_TWO
OSC_TR("C", "two"); OSC_TR("C", "two again");
#endif
OSC_TR("C", "end");
OSC_STEP("C", "step");
#if OSC_FEATURE_ONE
OSC_STEP("C", "step of one");
#endif
#if OSC_FEATURE_STEP_TEXTS
OSC_STEP("C", "step twice");
#endif
#endif
)"_ba,
                                                           &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QByteArrayList got;
    for (const devicetexts::Use &use : uses)
        got.append(use.source + '=' + use.guard);
    const QByteArrayList expected = {
        "always=",   "one=OSC_FEATURE_ONE",   "both=OSC_FEATURE_ONE && OSC_FEATURE_TWO",
        "one, other=OSC_FEATURE_ONE", "without one=", "mixed=", "defined=", "ifdef=", "comment=",
        "two=OSC_FEATURE_TWO", "two again=OSC_FEATURE_TWO", "end=",
        "step=OSC_FEATURE_STEP_TEXTS", "step of one=OSC_FEATURE_ONE && OSC_FEATURE_STEP_TEXTS",
        "step twice=OSC_FEATURE_STEP_TEXTS",
    };
    QCOMPARE(got, expected);
}

void TestDeviceTexts::scannerRefuses_data()
{
    QTest::addColumn<QByteArray>("code");
    QTest::addColumn<QString>("expected");
    QTest::newRow("endif alone") << "OSC_TR(\"C\", \"a\");\n#endif\n"_ba << u"line 2: #endif without #if"_s;
    QTest::newRow("open feature") << "#if OSC_FEATURE_ONE\nOSC_TR(\"C\", \"a\");\n"_ba << u"#if without #endif"_s;
    QTest::newRow("open other") << "#ifndef X\n#if OSC_FEATURE_ONE\n#endif\n"_ba << u"#if without #endif"_s;
}

void TestDeviceTexts::scannerRefuses()
{
    QFETCH(QByteArray, code);
    QFETCH(QString, expected);
    QString error;
    QVERIFY(devicetexts::scan(code, &error).isEmpty());
    QCOMPARE(error, expected);
}

void TestDeviceTexts::generatorGuards()
{
    // Sources beside the .ts, as lupdate names them
    QDir dir(m_dir.path());
    QVERIFY(dir.mkpath(u"firmware/libraries/OmniSpoolCore/src"_s));
    QVERIFY(dir.mkpath(u"tr"_s));
    const auto write = [&](const QString &name, const QByteArray &content) {
        QFile f(dir.filePath(name));
        return f.open(QIODevice::WriteOnly) && f.write(content) == content.size();
    };
    QVERIFY(write(u"firmware/libraries/OmniSpoolCore/src/OscA.cpp"_s, R"(OSC_TR("C", "always");
#if OSC_FEATURE_ONE
OSC_TR("C", "one"); OSC_TR("C", "one more"); OSC_TR("C", "always"); OSC_TR("C", "one or two");
OSC_TR("D", "one"); OSC_TR("C", "moved");
#endif
)"));
    QVERIFY(write(u"firmware/libraries/OmniSpoolCore/src/OscB.cpp"_s, R"(#if OSC_FEATURE_TWO
OSC_TR("C", "one or two");
#if OSC_FEATURE_ONE
OSC_TR("C", "nested or two");
#endif
OSC_TR("C", "nested or two");
#endif
)"));
    // No location of the .ts names this file
    QVERIFY(write(u"firmware/libraries/OmniSpoolCore/src/OscC.cpp"_s, "OSC_TR(\"C\", \"moved\");\n"));
    const char *a = "../firmware/libraries/OmniSpoolCore/src/OscA.cpp";
    const char *b = "../firmware/libraries/OmniSpoolCore/src/OscB.cpp";
    const auto both = [&](const char *source, const QByteArray &translation) {
        return message(a, source, translation)
            .replace("</source>", "</source><location filename=\"" + QByteArray(b) + "\" line=\"9\"/>");
    };
    const QByteArray body = "<context><name>C</name>" + message(a, "always", "<translation>immer</translation>")
                            + message(a, "one", "<translation>eins</translation>")
                            + message(a, "one more", "<translation>noch eins</translation>")
                            + both("one or two", "<translation>eins oder zwei</translation>")
                            + message(a, "moved", "<translation>verschoben</translation>")
                            + message(b, "nested or two", "<translation>beide oder zwei</translation>")
                            + message(a, "not in the code", "<translation>fehlt</translation>")
                            + "</context><context><name>D</name>"
                            + message(a, "one", "<translation>eins</translation>") + "</context>";
    const QString ts = dir.filePath(u"tr/guards.ts"_s);
    QVERIFY(write(u"tr/guards.ts"_s,
                  "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n<!DOCTYPE TS>\n<TS version=\"2.1\">" + body + "</TS>\n"));
    QString error;
    const QByteArray table = devicetexts::generate(ts, "Test", &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY2(table.contains(R"(#include <OscFeatures.h>

namespace osd::texts {

const Entry Test[] = {
    {"C", "always", "immer"},
    {"C", "moved", "verschoben"},
#if (OSC_FEATURE_TWO) || (OSC_FEATURE_TWO && OSC_FEATURE_ONE)
    {"C", "nested or two", "beide oder zwei"},
#endif
    {"C", "not in the code", "fehlt"},
#if OSC_FEATURE_ONE
    {"C", "one", "eins"},
    {"C", "one more", "noch eins"},
#endif
#if (OSC_FEATURE_ONE) || (OSC_FEATURE_TWO)
    {"C", "one or two", "eins oder zwei"},
#endif
#if OSC_FEATURE_ONE
    {"D", "one", "eins"},
#endif
};
)"),
             table.constData());
    // An unreadable source stops the table
    const QString unread = dir.filePath(u"firmware/libraries/OmniSpoolCore/src/OscC.cpp"_s);
    QVERIFY(QFile::setPermissions(unread, QFile::Permissions()));
    if (!QFile(unread).open(QIODevice::ReadOnly)) { // root and Windows still read it
        QVERIFY(devicetexts::generate(ts, "Test", &error).isEmpty());
        QCOMPARE(error, u"cannot open ../firmware/libraries/OmniSpoolCore/src/OscC.cpp"_s);
    }
    QVERIFY(QFile::setPermissions(unread, QFile::ReadOwner | QFile::WriteOwner));
    // A broken source stops the table
    QVERIFY(write(u"firmware/libraries/OmniSpoolCore/src/OscB.cpp"_s, "#if OSC_FEATURE_TWO\n"));
    QVERIFY(devicetexts::generate(ts, "Test", &error).isEmpty());
    QCOMPARE(error, u"../firmware/libraries/OmniSpoolCore/src/OscB.cpp: #if without #endif"_s);
}

void TestDeviceTexts::generatorEscapes()
{
    const QString ts = writeTs(
        "<context><name>C</name>"
        + message("../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp", "Say &quot;%1&quot;\\n?",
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
        + message("../firmware/libraries/OmniSpoolDevice/src/ui/OsdUi.cpp", "What?\?\?", "<translation>Was?\?!</translation>")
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

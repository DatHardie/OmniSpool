#include "core/datafiles.h"
#include "core/language.h"

#include <QDir>
#include <QLibraryInfo>
#include <QTemporaryDir>
#include <QTest>
#include <QTranslator>

using namespace Qt::StringLiterals;

// Where the program finds what it comes with
class TestShippedFiles : public QObject
{
    Q_OBJECT

private slots:
    void places_data();
    void places();
    void besideTheProgramFirst();
    void nowhere();
    void qtTexts_data();
    void qtTexts();
};

namespace {

bool write(const QString &path, const QByteArray &content)
{
    QFile file(path);
    return QDir().mkpath(QFileInfo(path).path()) && file.open(QIODevice::WriteOnly)
           && file.write(content) == content.size();
}

} // namespace

void TestShippedFiles::places_data()
{
    QTest::addColumn<QString>("program");
    QTest::addColumn<QString>("file");
    QTest::addColumn<QString>("name");

    QTest::newRow("build folder, Windows") << u"OmniSpool"_s << u"OmniSpool/data/originals/a"_s << u"data/originals"_s;
    QTest::newRow("tool, Windows") << u"OmniSpool"_s << u"OmniSpool/esptool/esptool"_s << u"esptool/esptool"_s;
    QTest::newRow("data, macOS") << u"O.app/Contents/MacOS"_s << u"O.app/Contents/Resources/data/originals/a"_s
                                 << u"data/originals"_s;
    QTest::newRow("tool, macOS") << u"O.app/Contents/MacOS"_s << u"O.app/Contents/Helpers/esptool"_s << u"esptool"_s;
    QTest::newRow("data, Linux") << u"usr/bin"_s << u"usr/share/omnispool/firmware/a"_s << u"firmware"_s;
    QTest::newRow("tool, Linux") << u"usr/bin"_s << u"usr/libexec/omnispool/avrdude/avrdude"_s << u"avrdude/avrdude"_s;
}

void TestShippedFiles::places()
{
    QFETCH(QString, program);
    QFETCH(QString, file);
    QFETCH(QString, name);
    QTemporaryDir dir;
    QVERIFY(QDir(dir.path()).mkpath(program));
    QVERIFY(write(dir.filePath(file), "x"));
    const QString found = datafiles::shipped(name, dir.filePath(program));
    QVERIFY2(QFileInfo::exists(found), qPrintable(found));
    QVERIFY2(!found.contains(u".."_s), qPrintable(found));
    QVERIFY2(dir.filePath(file).startsWith(found), qPrintable(found));
}

// A build folder inside an installation
void TestShippedFiles::besideTheProgramFirst()
{
    QTemporaryDir dir;
    QVERIFY(write(dir.filePath(u"bin/firmware/new"_s), "x"));
    QVERIFY(write(dir.filePath(u"share/omnispool/firmware/old"_s), "x"));
    QCOMPARE(datafiles::shipped(u"firmware"_s, dir.filePath(u"bin"_s)), dir.filePath(u"bin/firmware"_s));
}

void TestShippedFiles::nowhere()
{
    QTemporaryDir dir;
    for (const QString &name : {u"firmware"_s, u"esptool/esptool"_s}) {
        const QString found = datafiles::shipped(name, dir.path());
        QCOMPARE(found, dir.filePath(name));
        QVERIFY(!QFileInfo::exists(found));
    }
}

void TestShippedFiles::qtTexts_data()
{
    QTest::addColumn<QString>("name");
    QTest::addColumn<bool>("found");

    QTest::newRow("installed Qt") << u"qtbase_de.qm"_s << true;
    QTest::newRow("package") << u"qt_de.qm"_s << true;
    QTest::newRow("other language") << u"qt_fr.qm"_s << false;
}

void TestShippedFiles::qtTexts()
{
    QFETCH(QString, name);
    QFETCH(bool, found);
    const QString texts = QLibraryInfo::path(QLibraryInfo::TranslationsPath) + u"/qtbase_de.qm"_s;
    if (!QFileInfo::exists(texts))
        QSKIP("This Qt has no translations");
    QTemporaryDir dir;
    QVERIFY(QFile::copy(texts, dir.filePath(name)));
    QTranslator translator;
    QCOMPARE(language::loadQtTexts(&translator, QLocale(u"de"_s), dir.path()), found);
    QCOMPARE(translator.translate("QPlatformTheme", "Cancel"), found ? u"Abbrechen"_s : QString());
}

QTEST_GUILESS_MAIN(TestShippedFiles)
#include "tst_shippedfiles.moc"

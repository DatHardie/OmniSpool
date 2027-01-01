#include "core/datafiles.h"
#include "fakeoriginals.h"

#include <OscOriginalsUpdate.h>

#include <QDir>
#include <QProcess>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

using namespace Qt::StringLiterals;
using osc::database::Kind;
using osc::database::Kinds;

// The build's step that loads the databases
class TestLoadOriginals : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void loads();
    void goesOn();
    void stopped();
    void otherCommit();
    void unusableList_data();
    void unusableList();
    void package();
    void noServer();

private:
    struct Ended
    {
        bool complete = false; // stamp: the list
        int warnings = 0;
        QString errors;
    };
    // As CMake calls it
    Ended build(const QString &server = {}, const QString &missing = {}) const;
    void writeList(const QByteArray &text) const;
    QByteArray list() const; // current commits of the projects
    QByteArray commitThere(Kind kind) const;
    QString folder() const { return m_dir->filePath(u"originals"_s); }
    QString stamp() const { return folder() + u"/sources.json"_s; }

    std::unique_ptr<QTemporaryDir> m_dir;
    std::unique_ptr<FakeOriginals> m_web;
};

namespace {

void wait(QProcess *process)
{
    while (!process->waitForFinished(1) && process->state() != QProcess::NotRunning)
        QCoreApplication::processEvents(); // the server
}

QByteArray contents(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

} // namespace

void TestLoadOriginals::init()
{
    m_dir = std::make_unique<QTemporaryDir>();
    m_web = std::make_unique<FakeOriginals>();
    writeList(list());
}

QByteArray TestLoadOriginals::list() const
{
    // A project without a database, too
    QJsonObject projects{{u"format"_s, QJsonObject{{u"repo"_s, u"prusa3d/OpenPrintTag"_s}, {u"commit"_s, u"1"_s}}}};
    for (const Kind kind : Kinds)
        projects.insert(QString::fromLatin1(osc::database::name(kind)),
                        QJsonObject{{u"repo"_s, QString::fromLatin1(FakeProjects::repository(kind))}, {u"ref"_s, u"main"_s},
                                    {u"commit"_s, QString::fromLatin1(m_web->git[kind].commit())}});
    return QJsonDocument(projects).toJson();
}

void TestLoadOriginals::writeList(const QByteArray &text) const
{
    QFile file(m_dir->filePath(u"list.json"_s));
    QVERIFY(file.open(QIODevice::WriteOnly) && file.write(text) == text.size());
}

TestLoadOriginals::Ended TestLoadOriginals::build(const QString &server, const QString &missing) const
{
    const QString sources = m_dir->filePath(u"list.json"_s);
    QProcess cmake;
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert(u"OMNISPOOL_PROJECTS_URL"_s, server.isEmpty() ? m_web->url() : server);
    cmake.setProcessEnvironment(environment);
    cmake.start(QStringLiteral(CMAKE_PROGRAM),
                {u"-DLOADER="_s + QStringLiteral(LOADER), u"-DSOURCES="_s + sources, u"-DFOLDER="_s + folder(),
                 u"-DSTAMP="_s + stamp(), u"-DQT_BIN="_s + QStringLiteral(QT_BIN), u"-DMISSING="_s + missing,
                 u"-P"_s, QStringLiteral(LOAD_SCRIPT)});
    wait(&cmake);
    const QString errors = QString::fromUtf8(cmake.readAllStandardError());
    // Ends only the build of a package
    if (cmake.exitStatus() != QProcess::NormalExit || cmake.exitCode() != 0)
        return {false, -1, errors};
    return {QFile::exists(stamp()) && contents(stamp()) == contents(sources), int(errors.count(u"CMake Warning"_s)), errors};
}

// Hex; empty: not complete
QByteArray TestLoadOriginals::commitThere(Kind kind) const
{
    osc::originals::IndexHead head;
    const bool there = datafiles::open(kind, folder())
                       && osc::originals::parseIndexHead(contents(datafiles::path(folder(), osc::originals::indexName(kind))).toStdString(), &head);
    return there && head.isComplete ? QByteArray(head.commit.data(), qsizetype(head.commit.size())).toHex() : QByteArray();
}

void TestLoadOriginals::loads()
{
    Ended ended = build();
    QVERIFY2(ended.complete && ended.warnings == 0, qPrintable(ended.errors));
    for (const Kind kind : Kinds) {
        QCOMPARE(commitThere(kind), m_web->git[kind].commit());
        const QStringList asked = m_web->asked(kind);
        QVERIFY(!asked.isEmpty());
        QCOMPARE(asked.filter(u"tar.gz"_s), QStringList()); // its files would be unchecked
    }
    // The user's own ones stay
    QVERIFY(!QFile::exists(datafiles::path(datafiles::userFolder(), osc::originals::indexName(Kind::OpenSpool))));
    // All there: no request
    ended = build();
    QVERIFY2(ended.complete && ended.warnings == 0, qPrintable(ended.errors));
    QCOMPARE(m_web->requests, QStringList());
}

void TestLoadOriginals::goesOn()
{
    const QString file = QString::fromLatin1(FakeProjects::repository(Kind::TigerTag) + '/' + m_web->git[Kind::TigerTag].commit())
                         + u"/database/brands/id_7.json"_s;
    m_web->cut = file;
    Ended ended = build();
    QVERIFY(!ended.complete);
    QCOMPARE(ended.warnings, 1);
    QVERIFY2(ended.errors.contains(u"TigerTag: "_s), qPrintable(ended.errors));
    QVERIFY(!commitThere(Kind::OpenSpool).isEmpty() && commitThere(Kind::TigerTag).isEmpty());
    m_web->cut.clear();
    m_web->requests.clear();
    ended = build();
    QVERIFY2(ended.complete, qPrintable(ended.errors));
    QCOMPARE(m_web->asked(Kind::OpenSpool), QStringList());
    const QStringList rest = m_web->asked(Kind::TigerTag).filter(u"/brands/id_"_s);
    QVERIFY(rest.contains(file.section(u'/', 2)) && rest.size() < 20);
}

// Ctrl+C: what is loaded stays
void TestLoadOriginals::stopped()
{
#ifndef Q_OS_UNIX
    QSKIP("QProcess ends no console program here");
#endif
    m_web->mute = QString::fromLatin1(FakeProjects::repository(Kind::TigerTag) + '/' + m_web->git[Kind::TigerTag].commit())
                  + u"/database/brands/id_9.json"_s;
    QProcess loader;
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert(u"OMNISPOOL_PROJECTS_URL"_s, m_web->url());
    loader.setProcessEnvironment(environment);
    loader.start(QStringLiteral(LOADER), {m_dir->filePath(u"list.json"_s), folder()});
    QTRY_VERIFY_WITH_TIMEOUT(m_web->requests.contains(m_web->mute), 10000);
    QTest::qWait(300);
    loader.terminate();
    wait(&loader);
    QCOMPARE(loader.exitStatus(), QProcess::NormalExit);
    QCOMPARE(loader.exitCode(), 1);
    QVERIFY(QFile::exists(datafiles::path(folder(), osc::originals::indexName(Kind::TigerTag))));
    m_web->requests.clear();
    m_web->mute.clear();
    const Ended ended = build();
    QVERIFY2(ended.complete, qPrintable(ended.errors));
    const QStringList rest = m_web->asked(Kind::TigerTag).filter(u"/brands/id_"_s);
    QVERIFY(!rest.isEmpty() && rest.size() < 20);
}

void TestLoadOriginals::otherCommit()
{
    QVERIFY(build().complete);
    m_web->requests.clear();
    // The projects go on, the list does not
    const QByteArray before = m_web->git[Kind::OpenSpool].commit(), old = list();
    m_web->git[Kind::OpenSpool].files.insert("filaments/new.json", FakeMaker{"New", {{"Blue"}}}.files(Kind::OpenSpool).first());
    m_web->git[Kind::Bambu].files.insert("README.md", "other"); // none of our files
    QVERIFY(build().complete);
    QCOMPARE(m_web->requests, QStringList());
    QCOMPARE(commitThere(Kind::OpenSpool), before);
    writeList(list());
    QVERIFY(build().complete);
    for (const Kind kind : Kinds)
        QCOMPARE(commitThere(kind), m_web->git[kind].commit());
    QCOMPARE(m_web->asked(Kind::OpenPrintTag), QStringList());
    QVERIFY(!m_web->asked(Kind::Bambu).isEmpty());
    m_web->requests.clear();
    QVERIFY(build().complete);
    QCOMPARE(m_web->requests, QStringList());
    // And back
    writeList(old);
    QVERIFY(build().complete);
    QCOMPARE(commitThere(Kind::OpenSpool), before);
}

void TestLoadOriginals::unusableList_data()
{
    QTest::addColumn<QByteArray>("from"); // empty: to is the list
    QTest::addColumn<QByteArray>("to");
    QTest::addColumn<QString>("why");
    QTest::addColumn<bool>("asks");
    const QByteArray repo = "Donkie/SpoolmanDB", commit = FakeOriginals().git[Kind::OpenSpool].commit();
    const QString missing = u"names no commit of Donkie/SpoolmanDB"_s;
    QTest::newRow("empty") << QByteArray() << QByteArray() << missing << false;
    QTest::newRow("no JSON") << QByteArray() << QByteArray("commit: 1") << missing << false;
    QTest::newRow("a list") << QByteArray() << QByteArray("[1]") << missing << false;
    QTest::newRow("no project") << QByteArray() << QByteArray("{}") << missing << false;
    QTest::newRow("unknown project") << repo << QByteArray("Donkie/Spoolman") << missing << false;
    QTest::newRow("last one missing") << QByteArray("queengooborg") << QByteArray("someone")
                                      << u"names no commit of queengooborg/Bambu-Lab-RFID-Library"_s << false;
    QTest::newRow("no commit") << commit << QByteArray() << missing << false;
    QTest::newRow("branch") << commit << QByteArray("main") << u"OpenSpool: "_s << false;
    QTest::newRow("39 digits") << commit << commit.chopped(1) << u"OpenSpool: "_s << false;
    QTest::newRow("no such commit") << commit << QByteArray(40, '1') << u"OpenSpool: "_s << true;
}

void TestLoadOriginals::unusableList()
{
    QFETCH(QByteArray, from);
    QFETCH(QByteArray, to);
    QFETCH(QString, why);
    QFETCH(bool, asks);
    writeList(from.isEmpty() ? to : list().replace(from, to));
    const Ended ended = build();
    QVERIFY(!ended.complete);
    QCOMPARE(ended.warnings, 1);
    // CMake wraps the lines
    QVERIFY2(ended.errors.simplified().contains(why), qPrintable(ended.errors));
    QCOMPARE(!m_web->asked(Kind::OpenSpool).isEmpty(), asks);
    QVERIFY(commitThere(Kind::OpenSpool).isEmpty());
}

// Never without its databases
void TestLoadOriginals::package()
{
    const QString url = m_web->url();
    m_web->close();
    Ended ended = build(url, u"SEND_ERROR"_s);
    QCOMPARE(ended.warnings, -1);
    QVERIFY(!ended.complete && !QFile::exists(stamp()));
    QVERIFY2(ended.errors.contains(u"Download failed"_s), qPrintable(ended.errors));
    m_web = std::make_unique<FakeOriginals>();
    ended = build({}, u"SEND_ERROR"_s);
    QVERIFY2(ended.complete && ended.warnings == 0, qPrintable(ended.errors));
}

void TestLoadOriginals::noServer()
{
    // An old stamp would end the attempts
    QVERIFY(QDir().mkpath(folder()));
    QVERIFY(QFile::copy(m_dir->filePath(u"list.json"_s), stamp()));
    const QString url = m_web->url();
    m_web->close();
    Ended ended = build(url);
    QVERIFY(!ended.complete);
    QCOMPARE(ended.warnings, 1);
    QCOMPARE(ended.errors.count(u"Download failed"_s), 1); // once for all
    QVERIFY(!QFile::exists(stamp()));
    QVERIFY(ended.errors.contains(u"OMNISPOOL_FETCH_DATA=OFF"_s));
    m_web = std::make_unique<FakeOriginals>();
    ended = build();
    QVERIFY2(ended.complete, qPrintable(ended.errors));
}

QTEST_GUILESS_MAIN(TestLoadOriginals)
#include "tst_loadoriginals.moc"

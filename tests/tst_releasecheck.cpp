#include "core/corebridge.h"
#include "core/releasecheck.h"
#include "fakefiles.h"

#include <OscRelease.h>

#include <QCoreApplication>
#include <QTest>

using namespace Qt::StringLiterals;

using Outcome = ReleaseCheck::Outcome;

static const QString Latest = u"repos/DatHardie/OmniSpool/releases/latest"_s;

class TestReleaseCheck : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void versions_data();
    void versions();
    void page();
    void newest_data();
    void newest();
    void noVersion_data();
    void noVersion();
    void noRelease();
    void refused_data();
    void refused();
    void endlessPage();
    void noAnswer();
    void brokenOff();
    void serverGone();
    void tellsNothing();

private:
    struct Answer
    {
        Outcome outcome;
        QString message;
    };

    // Exactly one
    Answer ask()
    {
        QList<Answer> answers;
        const auto heard = connect(m_check, &ReleaseCheck::finished, this, [&answers](Outcome outcome, const QString &message) {
            answers.append({outcome, message});
        });
        m_check->start();
        const bool ended = QTest::qWaitFor([&answers] { return !answers.isEmpty(); });
        QTest::qWait(0);
        disconnect(heard);
        return ended && answers.size() == 1 ? answers.first() : Answer{Outcome::Failed, u"%1 answers"_s.arg(answers.size())};
    }

    FakeFiles *m_web = nullptr;
    ReleaseCheck *m_check = nullptr;
};

static QByteArray release(const QByteArray &tag)
{
    return R"({"id":1,"tag_name":")" + tag + R"(","draft":false})";
}

void TestReleaseCheck::init()
{
    QCoreApplication::setApplicationVersion(u"0.0.1"_s);
    m_web = new FakeFiles;
    qputenv("OMNISPOOL_PROJECTS_URL", m_web->url().toUtf8());
    m_check = new ReleaseCheck;
}

void TestReleaseCheck::cleanup()
{
    delete m_check;
    delete m_web;
}

void TestReleaseCheck::versions_data()
{
    QTest::addColumn<QString>("tag");
    QTest::addColumn<QString>("version"); // empty: none
    QTest::newRow("as we tag") << u"v0.1.0"_s << u"0.1.0"_s;
    QTest::newRow("capital") << u"V0.1.0"_s << u"0.1.0"_s;
    QTest::newRow("number only") << u"0.1.0"_s << u"0.1.0"_s;
    QTest::newRow("zeros stay") << u"v1.0.0"_s << u"1.0.0"_s;
    QTest::newRow("four parts") << u"v0.0.1.2"_s << u"0.0.1.2"_s;
    QTest::newRow("candidate") << u"v0.1.0-rc1"_s << u"0.1.0"_s;
    QTest::newRow("empty") << QString() << QString();
    QTest::newRow("only v") << u"v"_s << QString();
    QTest::newRow("two v") << u"vv1.0"_s << QString();
    QTest::newRow("word") << u"nightly"_s << QString();
    QTest::newRow("word, number") << u"release-1"_s << QString();
    QTest::newRow("too large") << u"v99999999999.0"_s << QString();
}

void TestReleaseCheck::versions()
{
    QFETCH(QString, tag);
    QFETCH(QString, version);
    QCOMPARE(ReleaseCheck::versionOf(tag).toString(), version);
    QCOMPARE(ReleaseCheck::versionOf(tag).isNull(), version.isEmpty());
}

// Where the readers get their firmware
void TestReleaseCheck::page()
{
    const QString page = ReleaseCheck::page().toString();
    QCOMPARE(page, u"https://github.com/DatHardie/OmniSpool/releases/latest"_s);
    QVERIFY(corebridge::fromStd(osc::release::latest("esp32")).startsWith(page + u'/'));
}

void TestReleaseCheck::newest_data()
{
    QTest::addColumn<QString>("own");
    QTest::addColumn<QByteArray>("tag");
    QTest::addColumn<QString>("newer"); // empty: ours is as new
    QTest::newRow("newer") << u"0.0.1"_s << "v0.1.0"_ba << u"0.1.0"_s;
    QTest::newRow("newer, without v") << u"0.0.1"_s << "0.1.0"_ba << u"0.1.0"_s;
    QTest::newRow("numbers, not text") << u"0.0.9"_s << "v0.0.10"_ba << u"0.0.10"_s;
    QTest::newRow("candidate") << u"0.0.1"_s << "v0.1.0-rc1"_ba << u"0.1.0"_s;
    QTest::newRow("same") << u"0.0.1"_s << "v0.0.1"_ba << QString();
    QTest::newRow("same, longer") << u"0.0.1"_s << "v0.0.1.0"_ba << QString();
    QTest::newRow("same, shorter") << u"1.0.0"_s << "v1.0"_ba << QString();
    QTest::newRow("older") << u"0.0.1"_s << "v0.0.0.9"_ba << QString();
    QTest::newRow("older number") << u"0.0.10"_s << "v0.0.9"_ba << QString();
}

void TestReleaseCheck::newest()
{
    QFETCH(QString, own);
    QFETCH(QByteArray, tag);
    QFETCH(QString, newer);
    QCoreApplication::setApplicationVersion(own);
    m_web->files[Latest] = release(tag);
    const Answer answer = ask();
    if (newer.isEmpty()) {
        QVERIFY(answer.outcome == Outcome::Current);
        QCOMPARE(answer.message, u"The latest release is version %1: no update needed."_s.arg(QString::fromLatin1(tag).remove(u'v')));
    } else {
        QVERIFY(answer.outcome == Outcome::Newer);
        QCOMPARE(answer.message, u"Version %1 is available."_s.arg(newer));
    }
}

void TestReleaseCheck::noVersion_data()
{
    QTest::addColumn<QByteArray>("body");
    QTest::newRow("no tag") << R"({"id":1})"_ba;
    QTest::newRow("empty tag") << release({});
    QTest::newRow("a number") << R"({"tag_name":1})"_ba;
    QTest::newRow("a word") << release("nightly");
    QTest::newRow("too large") << release("v99999999999.0");
    QTest::newRow("a list") << '[' + release("v9.0.0") + ']';
    QTest::newRow("a page") << "<html>v9.0.0</html>"_ba;
    QTest::newRow("half") << release("v9.0.0").first(20);
    QTest::newRow("nothing") << ""_ba;
}

void TestReleaseCheck::noVersion()
{
    QFETCH(QByteArray, body);
    m_web->files[Latest] = body;
    const Answer answer = ask();
    QVERIFY(answer.outcome == Outcome::NoVersion);
    QCOMPARE(answer.message, u"The latest release tells no version."_s);
}

void TestReleaseCheck::noRelease()
{
    const Answer answer = ask();
    QVERIFY(answer.outcome == Outcome::NoRelease);
    QCOMPARE(answer.message, u"There is no release yet."_s);
}

void TestReleaseCheck::refused_data()
{
    QTest::addColumn<int>("status");
    for (const int status : {403, 429, 500})
        QTest::addRow("%d", status) << status;
}

void TestReleaseCheck::refused()
{
    QFETCH(int, status);
    m_web->files[Latest] = release("v9.0.0");
    m_web->status = status;
    Answer answer = ask();
    QVERIFY(answer.outcome == Outcome::Failed);
    QCOMPARE(answer.message, u"The server answered with code %1."_s.arg(status));
    // Later it does
    m_web->status = 200;
    answer = ask();
    QVERIFY(answer.outcome == Outcome::Newer);
}

void TestReleaseCheck::endlessPage()
{
    m_web->endless = true;
    const Answer answer = ask();
    QVERIFY(answer.outcome == Outcome::Failed);
    QCOMPARE(answer.message, u"The server answered with code 500."_s);
}

void TestReleaseCheck::noAnswer()
{
    m_web->files[Latest] = release("v9.0.0");
    m_web->silent = true;
    m_check->setTimeout(1000);
    Answer answer = ask();
    QVERIFY(answer.outcome == Outcome::Failed);
    QCOMPARE(answer.message, u"The address cannot be reached: no answer within 1 seconds."_s);
    m_web->silent = false;
    answer = ask();
    QVERIFY(answer.outcome == Outcome::Newer);
}

void TestReleaseCheck::brokenOff()
{
    m_web->files[Latest] = release("v9.0.0");
    m_web->cut = Latest;
    Answer answer = ask();
    QVERIFY(answer.outcome == Outcome::Failed);
    QVERIFY2(answer.message.startsWith(u"The address cannot be reached: "_s), qPrintable(answer.message));
    m_web->cut.clear();
    answer = ask();
    QVERIFY(answer.outcome == Outcome::Newer);
}

void TestReleaseCheck::serverGone()
{
    m_web->close();
    const Answer answer = ask();
    QVERIFY(answer.outcome == Outcome::Failed);
    QVERIFY2(answer.message.startsWith(u"The address cannot be reached: "_s), qPrintable(answer.message));
}

// Nor asks by itself
void TestReleaseCheck::tellsNothing()
{
    m_web->files[Latest] = release("v9.0.0");
    QTest::qWait(50);
    QVERIFY(m_web->requests.isEmpty());
    ask();
    QCOMPARE(m_web->requests, QStringList{Latest});
    const QByteArray head = m_web->heads.first();
    QVERIFY2(head.startsWith("GET /database/repos/DatHardie/OmniSpool/releases/latest HTTP/1.1\r\n"), head.constData());
    const QByteArrayList lines = head.toLower().split('\n');
    QVERIFY2(lines.contains("user-agent: omnispool\r"), head.constData());
    QVERIFY2(lines.contains("accept-language: en\r"), head.constData());
    QVERIFY2(!head.toLower().contains("cookie"), head.constData());
}

QTEST_GUILESS_MAIN(TestReleaseCheck)
#include "tst_releasecheck.moc"

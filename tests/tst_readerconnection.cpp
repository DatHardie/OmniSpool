#include "core/readerconnection.h"
#include "loopbackdevice.h"

#include <QJsonDocument>
#include <QSignalSpy>
#include <QTest>

using namespace Qt::StringLiterals;

class TestReaderConnection : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void refusesActionWithoutConnection();
    void sendsCommandAsJsonLine();
    void readyMessageIsNoResponse();
    void responseFinishesAction();
    void statusFinishesAction_data();
    void statusFinishesAction();
    void responseSplitAcrossReads();
    void errorResponseIsLogged();
    void quietErrors_data();
    void quietErrors();
    void quietErrorsEndWithAction();
    void refusesSecondActionWhileBusy();
    void timeoutReleasesBusyState();
    void unknownLineIsLogged();
    void rawLineDoesNotStartAction();
    void closeWhileBusy();
    void greetingPingsWithoutReady();
    void greetingSkippedAfterReady();
    void greetingErrorIsNotReady();
    void greetingTimeout();
    void greetingSkippedWhileBusy();
    void greetingStopsOnClose();
    void requestIdsIncrease();
    void replyMatchedById_data();
    void replyMatchedById();
    void lateReplyIgnored();
    void eventIsNoReply();
    void subscribesAfterReady();
    void noSubscription_data();
    void noSubscription();
    void subscriptionWaitsForRunningAction();
    void subscriptionAfterGreeting();
    void commandTooLongRefused();
    void overlongReplyDiscarded();
    void errorCodeOfReply();
    void closeResetsReaderInfo();
    void processTracker();

private:
    static QJsonObject json(const char *text);
    bool logContains(const QString &text) const;

    ReaderConnection *m_conn = nullptr;
    LoopbackDevice *m_device = nullptr;
    QSignalSpy *m_log = nullptr;
};

QJsonObject TestReaderConnection::json(const char *text)
{
    return QJsonDocument::fromJson(QByteArray(text)).object();
}

bool TestReaderConnection::logContains(const QString &text) const
{
    for (const QList<QVariant> &args : *m_log) {
        if (args.at(0).toString().contains(text))
            return true;
    }
    return false;
}

void TestReaderConnection::init()
{
    m_conn = new ReaderConnection;
    m_device = new LoopbackDevice(m_conn);
    m_log = new QSignalSpy(m_conn, &ReaderConnection::logMessage);
}

void TestReaderConnection::cleanup()
{
    delete m_log;
    delete m_conn;
}

void TestReaderConnection::refusesActionWithoutConnection()
{
    QVERIFY(!m_conn->startAction(u"a"_s, u"Test"_s, json(R"({"cmd":"scan"})")));
    QVERIFY(!m_conn->isBusy());
    QVERIFY(logContains(u"Connect to the reader first."_s));
}

void TestReaderConnection::sendsCommandAsJsonLine()
{
    m_conn->attachDevice(m_device);
    QVERIFY(m_conn->startAction(u"a"_s, u"Test"_s, json(R"({"cmd":"scan"})")));
    QCOMPARE(m_device->takeWritten(), QByteArray(R"({"cmd":"scan","id":1})" "\n"));
    QVERIFY(m_conn->isBusy());
    QCOMPARE(m_conn->currentAction(), u"Test"_s);
}

void TestReaderConnection::readyMessageIsNoResponse()
{
    m_conn->attachDevice(m_device);
    QSignalSpy messages(m_conn, &ReaderConnection::messageReceived);
    QSignalSpy finished(m_conn, &ReaderConnection::actionFinished);
    m_conn->startAction(u"a"_s, u"Test"_s, json(R"({"cmd":"scan"})"));
    m_device->feed(R"({"status":"ready","device":"X","fw":9})" "\n");
    QCOMPARE(messages.count(), 1);
    QCOMPARE(finished.count(), 0);
    QVERIFY(m_conn->isBusy());
}

void TestReaderConnection::responseFinishesAction()
{
    m_conn->attachDevice(m_device);
    QSignalSpy busy(m_conn, &ReaderConnection::busyChanged);
    QSignalSpy finished(m_conn, &ReaderConnection::actionFinished);
    m_conn->startAction(u"scan"_s, u"Test"_s, json(R"({"cmd":"scan"})"));
    m_device->feed(R"({"status":"scan","uid":"AA","sectors":[]})" "\n");
    QCOMPARE(finished.count(), 1);
    QCOMPARE(finished.at(0).at(0).toString(), u"scan"_s);
    QCOMPARE(finished.at(0).at(1).toJsonObject().value(u"uid").toString(), u"AA"_s);
    QVERIFY(!m_conn->isBusy());
    QCOMPARE(busy.count(), 2);
    QCOMPARE(busy.at(0).at(0).toBool(), true);
    QCOMPARE(busy.at(1).at(0).toBool(), false);
}

void TestReaderConnection::statusFinishesAction_data()
{
    QTest::addColumn<QString>("status");
    QTest::addColumn<bool>("finishes");
    for (const char *s : {"ok", "error", "scan", "ntag", "bambu", "bambukdf"})
        QTest::newRow(s) << QString::fromLatin1(s) << true;
    // "data" gehoerte zum entfallenen FTG1-Format
    for (const char *s : {"data", "ready", "unknown", ""})
        QTest::newRow(s[0] ? s : "empty") << QString::fromLatin1(s) << false;
}

void TestReaderConnection::statusFinishesAction()
{
    QFETCH(QString, status);
    QFETCH(bool, finishes);
    m_conn->attachDevice(m_device);
    QSignalSpy finished(m_conn, &ReaderConnection::actionFinished);
    QVERIFY(m_conn->startAction(u"a"_s, u"Test"_s, json(R"({"cmd":"ping"})")));
    m_device->feed(QJsonDocument(QJsonObject{{u"status"_s, status}}).toJson(QJsonDocument::Compact)
                   + '\n');
    QCOMPARE(finished.count(), finishes ? 1 : 0);
    QCOMPARE(m_conn->isBusy(), !finishes);
}

void TestReaderConnection::responseSplitAcrossReads()
{
    m_conn->attachDevice(m_device);
    QSignalSpy finished(m_conn, &ReaderConnection::actionFinished);
    m_conn->startAction(u"a"_s, u"Test"_s, json(R"({"cmd":"ping"})"));
    m_device->feed(R"({"status":"ok",)");
    QCOMPARE(finished.count(), 0);
    m_device->feed("\"device\":\"D\",\"fw\":9}\r\n");
    QCOMPARE(finished.count(), 1);
}

void TestReaderConnection::errorResponseIsLogged()
{
    m_conn->attachDevice(m_device);
    QSignalSpy finished(m_conn, &ReaderConnection::actionFinished);
    m_conn->startAction(u"a"_s, u"Test"_s, json(R"({"cmd":"scan"})"));
    m_device->feed(R"({"status":"error","message":"No tag"})" "\n");
    QCOMPARE(finished.count(), 1);
    QVERIFY(logContains(u"Reader error: No tag"_s));
}

void TestReaderConnection::quietErrors_data()
{
    QTest::addColumn<QStringList>("quiet");
    QTest::addColumn<QByteArray>("reply");
    QTest::addColumn<bool>("logged");
    QTest::addColumn<int>("finished");
    const QStringList auth{u"auth_failed"_s};
    const QByteArray authReply(
        R"({"status":"error","id":1,"code":"auth_failed","message":"Auth"})");
    QTest::newRow("quiet code") << auth << authReply << false << 1;
    QTest::newRow("other code")
        << auth << QByteArray(R"({"status":"error","id":1,"code":"no_tag","message":"No tag"})")
        << true << 1;
    QTest::newRow("no code") << auth << QByteArray(R"({"status":"error","id":1,"message":"Auth"})")
                             << true << 1;
    QTest::newRow("no quiet list") << QStringList{} << authReply << true << 1;
    QTest::newRow("other id")
        << auth << QByteArray(R"({"status":"error","id":7,"code":"auth_failed","message":"Auth"})")
        << true << 0;
}

void TestReaderConnection::quietErrors()
{
    QFETCH(QStringList, quiet);
    QFETCH(QByteArray, reply);
    QFETCH(bool, logged);
    QFETCH(int, finished);
    m_conn->attachDevice(m_device);
    QSignalSpy done(m_conn, &ReaderConnection::actionFinished);
    QVERIFY(m_conn->startAction(u"a"_s, u"Test"_s, json(R"({"cmd":"mfcread"})"), 0, quiet));
    m_device->feed(reply + '\n');
    QCOMPARE(logContains(u"Reader error:"_s), logged);
    QCOMPARE(done.count(), finished);
}

void TestReaderConnection::quietErrorsEndWithAction()
{
    m_conn->attachDevice(m_device);
    QVERIFY(m_conn->startAction(u"a"_s, u"Test"_s, json(R"({"cmd":"mfcread"})"), 0,
                                {u"auth_failed"_s}));
    m_device->feed(R"({"status":"error","id":1,"code":"auth_failed","message":"Auth"})" "\n");
    QVERIFY(!logContains(u"Reader error:"_s));
    QVERIFY(m_conn->startAction(u"b"_s, u"Test"_s, json(R"({"cmd":"mfcread"})")));
    m_device->feed(R"({"status":"error","id":2,"code":"auth_failed","message":"Auth"})" "\n");
    QVERIFY(logContains(u"Reader error: Auth"_s));
}

void TestReaderConnection::refusesSecondActionWhileBusy()
{
    m_conn->attachDevice(m_device);
    QVERIFY(m_conn->startAction(u"a"_s, u"First"_s, json(R"({"cmd":"scan"})")));
    QVERIFY(!m_conn->startAction(u"b"_s, u"Second"_s, json(R"({"cmd":"ping"})")));
    QVERIFY(logContains(u"Another action is still running (First)."_s));
    QCOMPARE(m_device->takeWritten().count('\n'), 1);
}

void TestReaderConnection::timeoutReleasesBusyState()
{
    m_conn->attachDevice(m_device);
    m_conn->setTimeout(50);
    m_conn->startAction(u"a"_s, u"Slow"_s, json(R"({"cmd":"scan"})"));
    QTRY_VERIFY(!m_conn->isBusy());
    QVERIFY(logContains(u"Timeout: Slow"_s));
}

void TestReaderConnection::unknownLineIsLogged()
{
    m_conn->attachDevice(m_device);
    QSignalSpy lines(m_conn, &ReaderConnection::lineReceived);
    m_device->feed("garbage\n\n");
    QCOMPARE(lines.count(), 1);
    QVERIFY(logContains(u"Reader sent an unknown line: garbage"_s));
}

void TestReaderConnection::rawLineDoesNotStartAction()
{
    m_conn->attachDevice(m_device);
    QSignalSpy sent(m_conn, &ReaderConnection::lineSent);
    QVERIFY(m_conn->sendRaw(R"( {"cmd":"ping"} )"));
    QCOMPARE(m_device->takeWritten(), QByteArray(R"({"cmd":"ping"})" "\n"));
    QCOMPARE(sent.count(), 1);
    QVERIFY(!m_conn->isBusy());
}

void TestReaderConnection::closeWhileBusy()
{
    m_conn->attachDevice(m_device);
    QSignalSpy changed(m_conn, &ReaderConnection::connectionChanged);
    m_conn->startAction(u"a"_s, u"Test"_s, json(R"({"cmd":"scan"})"));
    m_conn->close();
    QVERIFY(!m_conn->isBusy());
    QVERIFY(!m_conn->isOpen());
    QCOMPARE(changed.count(), 1);
    QCOMPARE(changed.at(0).at(0).toBool(), false);
}

void TestReaderConnection::greetingPingsWithoutReady()
{
    m_conn->attachDevice(m_device);
    QSignalSpy ready(m_conn, &ReaderConnection::readerReady);
    m_conn->scheduleGreeting(10);
    QTRY_VERIFY(m_conn->isBusy());
    QCOMPARE(m_device->takeWritten(), QByteArray(R"({"cmd":"ping","id":1})" "\n"));
    m_device->feed(R"({"status":"ok","device":"X","fw":10,"proto":2})" "\n");
    QCOMPARE(ready.count(), 1);
    QCOMPARE(ready.at(0).at(0).toJsonObject().value(u"fw").toInt(), 10);
    QVERIFY(!m_conn->isBusy());
}

void TestReaderConnection::greetingSkippedAfterReady()
{
    m_conn->attachDevice(m_device);
    QSignalSpy ready(m_conn, &ReaderConnection::readerReady);
    m_conn->scheduleGreeting(50);
    m_device->feed(R"({"status":"ready","device":"X","fw":10,"proto":2})" "\n");
    QCOMPARE(ready.count(), 1);
    QTest::qWait(120);
    QVERIFY(m_device->takeWritten().isEmpty());
    QVERIFY(!m_conn->isBusy());
}

void TestReaderConnection::greetingErrorIsNotReady()
{
    m_conn->attachDevice(m_device);
    QSignalSpy ready(m_conn, &ReaderConnection::readerReady);
    m_conn->scheduleGreeting(10);
    QTRY_VERIFY(m_conn->isBusy());
    m_device->feed(R"({"status":"error","message":"Unknown command"})" "\n");
    QCOMPARE(ready.count(), 0);
    QVERIFY(!m_conn->isBusy());
    QVERIFY(logContains(u"Reader error: Unknown command"_s));
}

void TestReaderConnection::greetingTimeout()
{
    m_conn->attachDevice(m_device);
    QSignalSpy ready(m_conn, &ReaderConnection::readerReady);
    m_conn->scheduleGreeting(10, 50);
    QTRY_VERIFY(m_conn->isBusy());
    QTRY_VERIFY(!m_conn->isBusy());
    QCOMPARE(ready.count(), 0);
    QVERIFY(logContains(u"Timeout: Reader check"_s));
    // Short greeting timeout must not stick
    m_conn->setTimeout(500);
    m_conn->startAction(u"a"_s, u"Slow"_s, json(R"({"cmd":"scan"})"));
    QTest::qWait(150);
    QVERIFY(m_conn->isBusy());
}

void TestReaderConnection::greetingSkippedWhileBusy()
{
    m_conn->attachDevice(m_device);
    m_conn->startAction(u"a"_s, u"User"_s, json(R"({"cmd":"scan"})"));
    m_device->takeWritten();
    m_conn->scheduleGreeting(10);
    QTest::qWait(60);
    QVERIFY(m_device->takeWritten().isEmpty());
    QVERIFY(!logContains(u"Another action is still running"_s));
}

void TestReaderConnection::greetingStopsOnClose()
{
    m_conn->attachDevice(m_device);
    m_conn->scheduleGreeting(30);
    m_conn->close();
    QTest::qWait(80);
    QVERIFY(m_device->takeWritten().isEmpty());
    QVERIFY(!m_conn->isBusy());
}

void TestReaderConnection::requestIdsIncrease()
{
    m_conn->attachDevice(m_device);
    QVERIFY(m_conn->startAction(u"a"_s, u"Test"_s, json(R"({"cmd":"ping"})")));
    QCOMPARE(m_device->takeWritten(), QByteArray(R"({"cmd":"ping","id":1})" "\n"));
    m_device->feed(R"({"status":"ok","id":1})" "\n");
    // A caller's own "id" is replaced
    QVERIFY(m_conn->startAction(u"b"_s, u"Test"_s, json(R"({"cmd":"ping","id":99})")));
    QCOMPARE(m_device->takeWritten(), QByteArray(R"({"cmd":"ping","id":2})" "\n"));
}

void TestReaderConnection::replyMatchedById_data()
{
    QTest::addColumn<QByteArray>("reply");
    QTest::addColumn<bool>("finishes");
    QTest::newRow("same id") << QByteArray(R"({"status":"ok","id":1})") << true;
    QTest::newRow("same id, new status") << QByteArray(R"({"status":"ok","cmd":"x","id":1})")
                                         << true;
    QTest::newRow("no id (protocol 2)") << QByteArray(R"({"status":"ok"})") << true;
    QTest::newRow("other id") << QByteArray(R"({"status":"ok","id":2})") << false;
    QTest::newRow("id as string") << QByteArray(R"({"status":"ok","id":"1"})") << false;
    QTest::newRow("id fraction") << QByteArray(R"({"status":"ok","id":1.5})") << false;
    QTest::newRow("id null") << QByteArray(R"({"status":"ok","id":null})") << false;
    QTest::newRow("unknown status, same id") << QByteArray(R"({"status":"x","id":1})") << true;
}

void TestReaderConnection::replyMatchedById()
{
    QFETCH(QByteArray, reply);
    QFETCH(bool, finishes);
    m_conn->attachDevice(m_device);
    QSignalSpy finished(m_conn, &ReaderConnection::actionFinished);
    QVERIFY(m_conn->startAction(u"a"_s, u"Test"_s, json(R"({"cmd":"ping"})")));
    m_device->feed(reply + '\n');
    QCOMPARE(finished.count(), finishes ? 1 : 0);
    QCOMPARE(m_conn->isBusy(), !finishes);
}

void TestReaderConnection::lateReplyIgnored()
{
    m_conn->attachDevice(m_device);
    m_conn->setTimeout(30);
    QSignalSpy finished(m_conn, &ReaderConnection::actionFinished);
    QVERIFY(m_conn->startAction(u"slow"_s, u"Slow"_s, json(R"({"cmd":"scan"})")));
    QTRY_VERIFY(!m_conn->isBusy());
    m_conn->setTimeout(5000);
    QVERIFY(m_conn->startAction(u"next"_s, u"Next"_s, json(R"({"cmd":"ping"})")));
    m_device->feed(R"({"status":"scan","id":1,"sectors":[]})" "\n");
    QCOMPARE(finished.count(), 0);
    QVERIFY(m_conn->isBusy());
    m_device->feed(R"({"status":"ok","id":2})" "\n");
    QCOMPARE(finished.count(), 1);
    QCOMPARE(finished.at(0).at(0).toString(), u"next"_s);
}

void TestReaderConnection::eventIsNoReply()
{
    m_conn->attachDevice(m_device);
    QSignalSpy finished(m_conn, &ReaderConnection::actionFinished);
    QSignalSpy events(m_conn, &ReaderConnection::readerEvent);
    QSignalSpy messages(m_conn, &ReaderConnection::messageReceived);
    QVERIFY(m_conn->startAction(u"a"_s, u"Test"_s, json(R"({"cmd":"scan"})")));
    m_device->feed(R"({"status":"event","event":"progress","cmd":"scan","id":1,)"
                   R"("done":1,"total":15})" "\n");
    m_device->feed(R"({"status":"event","event":"unknown"})" "\n");
    QCOMPARE(events.count(), 2);
    QCOMPARE(events.at(0).at(0).toJsonObject().value(u"done").toInt(), 1);
    QCOMPARE(finished.count(), 0);
    QCOMPARE(messages.count(), 0);
    QVERIFY(m_conn->isBusy());
}

void TestReaderConnection::subscribesAfterReady()
{
    m_conn->attachDevice(m_device);
    QSignalSpy ready(m_conn, &ReaderConnection::readerReady);
    m_device->feed(R"({"status":"ready","device":"X","fw":11,"proto":3,"mcu":"ESP8266",)"
                   R"("cmds":["ping","subscribe","scan"],"events":["progress"],"maxline":8192})"
                   "\n");
    QCOMPARE(ready.count(), 1);
    QVERIFY(m_conn->readerInfo().isValid());
    QCOMPARE(m_conn->readerInfo().protocol(), 3);
    QCOMPARE(m_device->takeWritten(),
             QByteArray(R"({"cmd":"subscribe","events":["progress"],"id":1})" "\n"));
    QVERIFY(m_conn->isBusy());
    QCOMPARE(m_conn->currentAction(), u"Reader check"_s);
    m_device->feed(R"({"status":"ok","cmd":"subscribe","id":1,"events":["progress"]})" "\n");
    QVERIFY(!m_conn->isBusy());
    QVERIFY(m_device->takeWritten().isEmpty());
}

void TestReaderConnection::noSubscription_data()
{
    QTest::addColumn<QByteArray>("ready");
    QTest::newRow("protocol 2")
        << QByteArray(R"({"status":"ready","device":"X","fw":10,"proto":2})");
    QTest::newRow("no subscribe command")
        << QByteArray(R"({"status":"ready","proto":3,"cmds":["ping"],"events":["progress"]})");
    QTest::newRow("no progress event")
        << QByteArray(R"({"status":"ready","proto":3,"cmds":["subscribe"],"events":["tag"]})");
    QTest::newRow("events not a list")
        << QByteArray(R"({"status":"ready","proto":3,"cmds":["subscribe"],"events":"progress"})");
}

void TestReaderConnection::noSubscription()
{
    QFETCH(QByteArray, ready);
    m_conn->attachDevice(m_device);
    m_device->feed(ready + '\n');
    QVERIFY(m_conn->readerInfo().isValid());
    QVERIFY(m_device->takeWritten().isEmpty());
    QVERIFY(!m_conn->isBusy());
}

void TestReaderConnection::subscriptionWaitsForRunningAction()
{
    m_conn->attachDevice(m_device);
    QVERIFY(m_conn->startAction(u"a"_s, u"User"_s, json(R"({"cmd":"scan"})")));
    m_device->takeWritten();
    // Reader reset during the action
    m_device->feed(R"({"status":"ready","proto":3,"cmds":["subscribe"],"events":["progress"]})"
                   "\n");
    QVERIFY(m_device->takeWritten().isEmpty());
    QCOMPARE(m_conn->currentAction(), u"User"_s);
    m_device->feed(R"({"status":"error","id":1,"code":"no_tag","message":"No tag"})" "\n");
    QCOMPARE(m_device->takeWritten(),
             QByteArray(R"({"cmd":"subscribe","events":["progress"],"id":2})" "\n"));
}

void TestReaderConnection::subscriptionAfterGreeting()
{
    m_conn->attachDevice(m_device);
    QSignalSpy ready(m_conn, &ReaderConnection::readerReady);
    m_conn->scheduleGreeting(10);
    QTRY_VERIFY(m_conn->isBusy());
    QCOMPARE(m_device->takeWritten(), QByteArray(R"({"cmd":"ping","id":1})" "\n"));
    m_device->feed(R"({"status":"ok","cmd":"ping","id":1,"proto":3,)"
                   R"("cmds":["ping","subscribe"],"events":["progress"]})" "\n");
    QCOMPARE(ready.count(), 1);
    QCOMPARE(m_device->takeWritten(),
             QByteArray(R"({"cmd":"subscribe","events":["progress"],"id":2})" "\n"));
}

void TestReaderConnection::commandTooLongRefused()
{
    m_conn->attachDevice(m_device);
    m_device->feed(R"({"status":"ready","proto":3,"cmds":["ping"],"maxline":30})" "\n");
    QCOMPARE(m_conn->readerInfo().maxLine(), 30);
    // {"cmd":"ping","id":1} has 21 characters
    QVERIFY(m_conn->startAction(u"a"_s, u"Short"_s, json(R"({"cmd":"ping"})")));
    m_device->feed(R"({"status":"ok","id":1})" "\n");
    QVERIFY(!m_conn->startAction(u"b"_s, u"Long"_s,
                                 json(R"({"cmd":"bambukdf","uid":"0011223344"})")));
    QVERIFY(!m_conn->isBusy());
    // {"cmd":"bambukdf","id":2,"uid":"0011223344"} has 44 characters
    QVERIFY(logContains(u"The command is too long for this reader (44 of 30 characters)."_s));
    QCOMPARE(m_device->takeWritten(), QByteArray(R"({"cmd":"ping","id":1})" "\n"));
}

void TestReaderConnection::overlongReplyDiscarded()
{
    m_conn->attachDevice(m_device);
    QSignalSpy lines(m_conn, &ReaderConnection::lineReceived);
    m_device->feed(QByteArray(ReaderConnection::MaxReplyBytes + 1, 'x'));
    QVERIFY(logContains(u"longer than 1 MiB"_s));
    m_device->feed("tail of the long line\n" R"({"status":"ready","fw":11})" "\n");
    QCOMPARE(lines.count(), 1);
    QCOMPARE(lines.at(0).at(0).toByteArray(), QByteArray(R"({"status":"ready","fw":11})"));
    // A line of exactly the limit is accepted
    const QByteArray limit = R"({"status":"ready","x":")"
                             + QByteArray(ReaderConnection::MaxReplyBytes - 25, 'y') + R"("})";
    QCOMPARE(limit.size(), ReaderConnection::MaxReplyBytes);
    m_device->feed(limit + '\n');
    QCOMPARE(lines.count(), 2);
}

void TestReaderConnection::errorCodeOfReply()
{
    QCOMPARE(ReaderConnection::errorCode(json(R"({"status":"error","code":"wrong_tag"})")),
             u"wrong_tag"_s);
    QVERIFY(ReaderConnection::errorCode(json(R"({"status":"error","message":"x"})")).isEmpty());
    QVERIFY(ReaderConnection::errorCode(json(R"({"status":"error","code":7})")).isEmpty());
}

void TestReaderConnection::closeResetsReaderInfo()
{
    m_conn->attachDevice(m_device);
    m_device->feed(R"({"status":"ready","proto":3,"cmds":["ping"],"maxline":100})" "\n");
    QVERIFY(m_conn->readerInfo().isValid());
    m_conn->close();
    QVERIFY(!m_conn->readerInfo().isValid());
    QCOMPARE(m_conn->readerInfo().maxLine(), ReaderInfo::LegacyMaxLine);
}

void TestReaderConnection::processTracker()
{
    ProcessTracker *p = m_conn->processes();
    QSignalSpy changed(p, &ProcessTracker::changed);
    QVERIFY(!p->isActive());
    QCOMPARE(p->name(), QString());
    const int outer = p->begin(u"Outer"_s);
    p->progress(outer, 2, 16);
    QVERIFY(p->isActive());
    QCOMPARE(p->name(), u"Outer"_s);
    QCOMPARE(p->done(), 2);
    QCOMPARE(p->total(), 16);
    // Nested process shows on top
    const int inner = p->begin(u"Inner"_s);
    QCOMPARE(p->name(), u"Inner"_s);
    QCOMPARE(p->total(), 0);
    // Invalid values and tokens are ignored
    const qsizetype signals_ = changed.count();
    p->progress(inner, 5, 3);
    p->progress(inner, -1, 3);
    p->progress(inner, 1, -1);
    p->progress(outer + inner + 1, 1, 2);
    p->end(outer + inner + 1);
    QCOMPARE(changed.count(), signals_);
    QCOMPARE(p->done(), 0);
    p->progress(inner, 3, 3);
    QCOMPARE(p->done(), 3);
    p->end(inner);
    QCOMPARE(p->name(), u"Outer"_s);
    QCOMPARE(p->done(), 2);
    // Step text of the newest process
    QCOMPARE(p->step(), QString());
    const qsizetype before = changed.count();
    p->setStep(outer, u"Sector 1"_s);
    QCOMPARE(changed.count(), before + 1);
    QCOMPARE(p->step(), u"Sector 1"_s);
    p->setStep(outer, u"Sector 1"_s); // same text: no signal
    QCOMPARE(changed.count(), before + 1);
    p->setStep(outer + 100, u"Wrong token"_s);
    p->setStep(0, u"Zero token"_s);
    p->setStep(-1, u"Negative token"_s);
    QCOMPARE(changed.count(), before + 1);
    QCOMPARE(p->step(), u"Sector 1"_s);
    const int nested = p->begin(u"Nested"_s);
    QCOMPARE(p->step(), QString());
    p->setStep(nested, u"Inner step"_s);
    p->setStep(outer, u"Sector 2"_s);
    QCOMPARE(p->step(), u"Inner step"_s);
    p->end(nested);
    QCOMPARE(p->step(), u"Sector 2"_s);
    p->setStep(outer, QString());
    QCOMPARE(p->step(), QString());
    // Ends in any order
    const int third = p->begin(u"Third"_s);
    p->end(outer);
    QCOMPARE(p->name(), u"Third"_s);
    p->end(third);
    QVERIFY(!p->isActive());
    p->end(third);
    QVERIFY(!p->isActive());
    QCOMPARE(p->step(), QString());
    p->setStep(third, u"Ended"_s);
    QCOMPARE(p->step(), QString());
}

QTEST_GUILESS_MAIN(TestReaderConnection)
#include "tst_readerconnection.moc"

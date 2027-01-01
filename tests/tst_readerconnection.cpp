#include "core/bambudumpstore.h"
#include "core/readeraction.h"
#include "core/readerconnection.h"
#include "fakentag.h"
#include "loopbackdevice.h"

#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QTemporaryFile>
#include <QTest>

#include <algorithm>
#ifdef Q_OS_LINUX
#include <fcntl.h>
#include <poll.h>
#include <stdlib.h>
#include <unistd.h>
#endif

using namespace Qt::StringLiterals;

class TestReaderConnection : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void refusesActionWithoutConnection();
    void noAccess();
    void sendsCommandAsJsonLine();
    void readyMessageIsNoResponse();
    void restartEndsAction_data();
    void restartEndsAction();
    void restartDuringReaderCheck();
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
    void unknownLineIsNotLogged();
    void rawLineDoesNotStartAction();
    void rawLineWaitsForRunningTasks();
    void closeWhileBusy();
    void greetingPingsWithoutReady();
    void greetingSkippedAfterReady();
    void greetingErrorIsNotReady();
    void greetingTimeout();
    void greetingSkippedWhileBusy();
    void replyWithoutId();
    void greetingStopsOnClose();
    void greetingRetriesAfterCutLine();    void readyEndsGreeting();
    void openAsksAtOnce_data();
    void openAsksAtOnce();
    void errorTexts();
    void bootFailureIsToldOnce();
    void readyAfterBootOutput();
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
    void shownLine_data();
    void shownLine();
    void signalsHidePasswords();
    void overlongReplyDiscarded();
    void overlongLineEndsWithConnection();
    void errorCodeOfReply();
    void closeResetsReaderInfo();
    void processTracker();
    void splitsLongWrites_data();
    void splitsLongWrites();
    void splitWriteChecksWholeRange_data();
    void splitWriteChecksWholeRange();
    void splitWriteStopsHalfWay_data();
    void splitWriteStopsHalfWay();
    void splitsLargeMfcRead_data();
    void splitsLargeMfcRead();
    void splitEndsWithItsAction_data();
    void splitEndsWithItsAction();
    void splitUsesNewLimit();
    void readsNtagInRanges_data();
    void readsNtagInRanges();
    void bambuReadSectorBySector();
    void bambuReadErrors();
    void splitStopsAtError();
    void oldFirmwareRefused();
    void expectedUid();
    void tagWait();
    void findsNfcVTags_data();
    void findsNfcVTags();
    void nfcVSearchInTurns();
    void nfcVExpectedUid();
    void nfcVBambuRead();

private:
    // PN5180 with firmware 33
    void feedNfcVReader(bool rf = true);
    static QJsonObject json(const QByteArray &text);
    // Current firmware; maxData: "maxdata"
    void feedReader(int maxData = 300);
    // Answers every command until none follows
    QList<QByteArray> answerAll(const std::function<QJsonObject(const QJsonObject &)> &tag);
    bool logContains(const QString &text) const;

    ReaderConnection *m_conn = nullptr;
    LoopbackDevice *m_device = nullptr;
    QSignalSpy *m_log = nullptr;
};

QJsonObject TestReaderConnection::json(const QByteArray &text)
{
    return QJsonDocument::fromJson(text).object();
}

void TestReaderConnection::feedReader(int maxData)
{
    m_device->feed(R"({"status":"ready","device":"OmniSpool-RP2040","fw":32,"proto":16,)"
                   R"("cmds":["ping","scan","ntagread","ntagwrite","select","mfcread","mfcwrite",)"
                   R"("raw","field","mfcwprobe"],"maxline":300,"maxdata":)"
                   + QByteArray::number(maxData) + "}\n");
    QCOMPARE(m_conn->readerInfo().maxLine(), 300);
    QCOMPARE(m_conn->readerInfo().maxData(), maxData);
}

void TestReaderConnection::feedNfcVReader(bool rf)
{
    m_conn->attachDevice(m_device);
    m_device->feed(R"({"status":"ready","device":"OmniSpool-RP2040","fw":33,"proto":19,)"
                   R"("cmds":["ping","select","mfcread","i15inv","i15xfer"],"readers":[{"chip":"PN5180",)"
                   R"("rf":["14a")" + QByteArray(rf ? R"(,"15693")" : "")
                   + R"(]}],"maxline":300,"maxdata":300})" "\n");
    m_device->takeWritten();
}

QList<QByteArray> TestReaderConnection::answerAll(
    const std::function<QJsonObject(const QJsonObject &)> &tag)
{
    QList<QByteArray> lines;
    for (int guard = 0; guard < 1000; ++guard) {
        const QByteArray line = m_device->takeWritten().trimmed();
        if (line.isEmpty())
            break;
        lines << line;
        QJsonObject cmd = QJsonDocument::fromJson(line).object();
        QJsonObject reply = tag(cmd);
        reply.insert(u"id"_s, cmd.value(u"id"_s));
        m_device->feed(QJsonDocument(reply).toJson(QJsonDocument::Compact) + '\n');
    }
    return lines;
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

// Linux names the group for the port
void TestReaderConnection::noAccess()
{
#ifdef Q_OS_LINUX
    QTemporaryFile port;
    QVERIFY(port.open());
    const QString name = port.fileName();
    const auto text = [&name] { return ReaderConnection::openFailedText(name, u"Permission denied"_s); };
    const QString plain = u"Could not open "_s + name + u": Permission denied"_s;
    QCOMPARE(text(), plain); // may be written: other reasons
    QVERIFY(port.setPermissions(QFile::ReadOwner | QFile::WriteGroup));
    if (QFileInfo(name).isWritable())
        QSKIP("root may write everything");
    QCOMPARE(text(), plain + u"\nYou may not use this port yet: add your user to the group "_s + QFileInfo(name).group()
                         + u", then log out and in again."_s);
    // No group helps
    QVERIFY(port.setPermissions(QFile::ReadOwner));
    QCOMPARE(text(), plain);
    QCOMPARE(ReaderConnection::noAccessText(u"OMNISPOOL_TEST_NO_PORT"_s), QString());
#else
    QSKIP("only on Linux");
#endif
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

// "ready" of a known reader: it restarted
void TestReaderConnection::restartEndsAction_data()
{
    QTest::addColumn<QString>("command");
    QTest::newRow("single") << uR"({"cmd":"scan"})"_s;
    QTest::newRow("split write")
        << u"{\"cmd\":\"ntagwrite\",\"uid\":\"04A1B2C3\",\"page\":4,\"data\":\"%1\"}"_s.arg(QString(800, u'A'));
}

void TestReaderConnection::restartEndsAction()
{
    QFETCH(QString, command);
    const QByteArray ready = R"({"status":"ready","device":"X","fw":35,"proto":19,"mcu":"ESP8266",)"
                             R"("cmds":["ping","subscribe","scan","ntagwrite"],"events":["progress"],)"
                             R"("readers":[{"chip":"MFRC522"}],"maxline":300,"maxdata":300})" "\n";
    m_conn->attachDevice(m_device);
    m_device->feed(ready);
    answerAll([](const QJsonObject &) { return json(R"({"status":"ok"})"); });
    QVERIFY(!m_conn->isBusy());
    ReaderAction action(m_conn, u"test"_s);
    QSignalSpy finished(&action, &ReaderAction::finished);
    QSignalSpy answered(m_conn, &ReaderConnection::actionFinished);
    QVERIFY(action.start(u"Long work"_s, json(command.toUtf8().constData())));
    m_device->takeWritten();
    m_device->feed(ready);
    // One empty result, nothing more sent
    QTRY_COMPARE(finished.count(), 1);
    QVERIFY(finished.at(0).at(0).toJsonObject().isEmpty());
    QCOMPARE(answered.count(), 0);
    QVERIFY(logContains(u"The reader restarted"_s));
    QVERIFY(logContains(u"Long work"_s));
    const QList<QByteArray> sent = answerAll([](const QJsonObject &) { return json(R"({"status":"ok"})"); });
    QCOMPARE(sent.size(), 1);
    QVERIFY(sent.first().contains("subscribe"));
    QVERIFY(!m_conn->isBusy());
    // Late reply of the old command: ignored
    m_device->feed(R"({"status":"ok","id":2,"uid":"AA"})" "\n");
    QCOMPARE(finished.count(), 1);
    QVERIFY(action.start(u"Next"_s, json(R"({"cmd":"scan"})")));
}

// Own checks end quietly and run again
void TestReaderConnection::restartDuringReaderCheck()
{
    const QByteArray ready = R"({"status":"ready","device":"X","fw":35,"proto":19,)"
                             R"("cmds":["ping","subscribe"],"events":["progress"]})" "\n";
    m_conn->attachDevice(m_device);
    m_device->feed(ready);
    QVERIFY(m_device->takeWritten().contains("subscribe"));
    QVERIFY(m_conn->isBusy());
    m_device->feed(ready);
    QVERIFY(m_device->takeWritten().contains("subscribe"));
    QVERIFY(!logContains(u"restarted"_s));
    m_device->feed(R"({"status":"ok","id":2})" "\n");
    QVERIFY(!m_conn->isBusy());
}

void TestReaderConnection::responseFinishesAction()
{
    m_conn->attachDevice(m_device);
    QSignalSpy busy(m_conn, &ReaderConnection::busyChanged);
    QSignalSpy finished(m_conn, &ReaderConnection::actionFinished);
    m_conn->startAction(u"scan"_s, u"Test"_s, json(R"({"cmd":"scan"})"));
    m_device->feed(R"({"status":"ok","uid":"AA","sectors":[]})" "\n");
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
    for (const char *s : {"ok", "error"})
        QTest::newRow(s) << QString::fromLatin1(s) << true;
    for (const char *s : {"scan", "ntag", "data", "ready", "unknown", ""})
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
    if (reply.contains("no_tag")) { // once more, and nothing to tell yet
        QVERIFY(m_log->isEmpty() || !logContains(u"No tag on the reader."_s));
        QCOMPARE(done.count(), 0);
        m_device->feed(QByteArray(reply).replace("\"id\":1", "\"id\":2") + '\n');
    }
    QCOMPARE(logContains(u"Reader error: Auth"_s) || logContains(u"No tag on the reader."_s), logged);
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

void TestReaderConnection::unknownLineIsNotLogged()
{
    m_conn->attachDevice(m_device);
    QSignalSpy lines(m_conn, &ReaderConnection::lineReceived);
    m_device->feed("garbage\n\n");
    // ESP8266 boot output at the wrong baud rate
    m_device->feed(QByteArray("x\x00\x01\x7F\xFF\x1Fy\n", 8));
    QCOMPARE(lines.count(), 2);
    QVERIFY(m_log->isEmpty()); // only in the raw log
}

// No raw line between two steps
void TestReaderConnection::rawLineWaitsForRunningTasks()
{
    m_conn->attachDevice(m_device);
    QVERIFY(m_conn->startAction(u"x"_s, u"Write tag"_s, {{u"cmd"_s, u"mfcwrite"_s}}));
    m_device->takeWritten();
    QVERIFY(!m_conn->sendRaw(R"({"cmd":"ping"})"));
    QVERIFY(m_device->takeWritten().isEmpty());
    QVERIFY(logContains(u"Another action is still running (Write tag)."_s));
    m_device->feed(R"({"status":"ok","id":1})" "\n");
    QVERIFY(!m_conn->isBusy());
    const int process = m_conn->processes()->begin(u"Reset tag"_s); // between steps
    QVERIFY(!m_conn->sendRaw(R"({"cmd":"ping"})"));
    QVERIFY(m_device->takeWritten().isEmpty());
    QVERIFY(logContains(u"Another action is still running (Reset tag)."_s));
    m_conn->processes()->end(process);
    QVERIFY(m_conn->sendRaw(R"({"cmd":"ping"})"));
    QCOMPARE(m_device->takeWritten(), QByteArray(R"({"cmd":"ping"})" "\n"));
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
    m_device->feed(R"({"status":"ok","device":"X","fw":32,"proto":16})" "\n");
    QCOMPARE(ready.count(), 1);
    QCOMPARE(ready.at(0).at(0).toJsonObject().value(u"fw").toInt(), 32);
    QVERIFY(!m_conn->isBusy());
}

void TestReaderConnection::greetingSkippedAfterReady()
{
    m_conn->attachDevice(m_device);
    QSignalSpy ready(m_conn, &ReaderConnection::readerReady);
    m_conn->scheduleGreeting(50);
    m_device->feed(R"({"status":"ready","device":"X","fw":32,"proto":16})" "\n");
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

void TestReaderConnection::greetingRetriesAfterCutLine()
{
    m_conn->attachDevice(m_device);
    QSignalSpy ready(m_conn, &ReaderConnection::readerReady);
    m_conn->scheduleGreeting(10);
    QTRY_VERIFY(m_conn->isBusy());
    QCOMPARE(m_device->takeWritten(), QByteArray(R"({"cmd":"ping","id":1})" "\n"));
    // Rest of a line a crashed program cut
    m_device->feed(R"({"status":"error","code":"invalid_json","message":"Invalid JSON command"})" "\n");
    QCOMPARE(m_device->takeWritten(), QByteArray(R"({"cmd":"ping","id":2})" "\n"));
    m_device->feed(R"({"status":"ok","id":2,"device":"X","fw":32,"proto":16})" "\n");
    QCOMPARE(ready.count(), 1);
    // Only one retry per greeting
    m_conn->scheduleGreeting(10);
    QTRY_VERIFY(m_conn->isBusy());
    m_device->takeWritten();
    m_device->feed(R"({"status":"error","code":"line_too_long","message":"Line too long"})" "\n");
    QCOMPARE(m_device->takeWritten(), QByteArray(R"({"cmd":"ping","id":4})" "\n"));
    m_device->feed(R"({"status":"error","code":"invalid_json","message":"Invalid JSON command"})" "\n");
    QVERIFY(m_device->takeWritten().isEmpty());
    QVERIFY(!m_conn->isBusy());
    QCOMPARE(ready.count(), 1);
    // Other errors: no retry
    m_conn->scheduleGreeting(10);
    QTRY_VERIFY(m_conn->isBusy());
    m_device->takeWritten();
    m_device->feed(R"({"status":"error","code":"unknown_command","message":"Unknown command"})" "\n");
    QVERIFY(m_device->takeWritten().isEmpty());
    QCOMPARE(ready.count(), 1);
}
// The board restarted after the ping
void TestReaderConnection::readyEndsGreeting()
{
    m_conn->attachDevice(m_device);
    m_conn->scheduleGreeting(0);
    QTRY_VERIFY(m_conn->isBusy());
    m_device->takeWritten();
    m_device->feed(R"({"status":"ready","device":"X","fw":32,"proto":16,)"
                   R"("cmds":["subscribe"],"events":["progress"]})" "\n");
    QCOMPARE(m_conn->readerInfo().firmware(), 32);
    // At once, not after the ping timeout
    QCOMPARE(m_device->takeWritten(),
             QByteArray(R"({"cmd":"subscribe","events":["progress"],"id":2})" "\n"));
    // Late answer to the ping: ignored
    m_device->feed(R"({"status":"ok","cmd":"ping","id":1,"device":"X","fw":31,"proto":16})" "\n");
    QVERIFY(m_conn->isBusy());
    QCOMPARE(m_conn->readerInfo().firmware(), 32);
    m_device->feed(R"({"status":"ok","cmd":"subscribe","id":2})" "\n");
    QVERIFY(!m_conn->isBusy());
    QVERIFY(m_log->isEmpty());
}

void TestReaderConnection::openAsksAtOnce_data()
{
    QTest::addColumn<QByteArray>("answer"); // to the first ping
    QTest::addColumn<int>("secondPingMs");  // latest time; 0: none needed
    const QByteArray identity = R"("device":"X","fw":32,"proto":16})" "\n";
    const QByteArray boot = "ets Jun  8 2016 00:22:57\r\n";
    QTest::newRow("keeps running") << QByteArray(R"({"status":"ok","cmd":"ping","id":1,)" + identity) << 0;
    QTest::newRow("restarts") << QByteArray(boot + R"({"status":"ready",)" + identity) << 0;
    // Below the 1.5 s of the greeting
    QTest::newRow("cut-off line before the ping")
        << QByteArray(R"({"status":"error","code":"invalid_json","message":"Invalid JSON command"})" "\n") << 1000;
    QTest::newRow("silent") << QByteArray() << 3000;
    QTest::newRow("boot output only") << boot << 3000;
    QTest::newRow("reply to an older command")
        << QByteArray(R"({"status":"ok","cmd":"scan","id":1,"sectors":[]})" "\n") << 3000;
    QTest::newRow("older command without id")
        << QByteArray(R"({"status":"ok","cmd":"scan","sectors":[]})" "\n") << 3000;
}

// Pseudo terminal as the board's port
void TestReaderConnection::openAsksAtOnce()
{
#ifdef Q_OS_LINUX
    QFETCH(QByteArray, answer);
    QFETCH(int, secondPingMs);
    const int master = ::posix_openpt(O_RDWR | O_NOCTTY);
    QVERIFY(master >= 0);
    const auto closeMaster = qScopeGuard([master] { ::close(master); });
    QVERIFY(::grantpt(master) == 0 && ::unlockpt(master) == 0);
    QByteArray sent;
    const auto written = [master, &sent](int waitMs) {
        pollfd p{master, POLLIN, 0};
        char data[256];
        if (::poll(&p, 1, waitMs) > 0) {
            if (const ssize_t n = ::read(master, data, sizeof data); n > 0)
                sent.append(data, n);
        }
        return sent;
    };
    const auto feed = [master](const QByteArray &line) {
        return ::write(master, line.constData(), size_t(line.size())) == ssize_t(line.size());
    };
    QVERIFY(m_conn->open(QString::fromLocal8Bit(::ptsname(master))));
    QVERIFY(m_conn->isGreetingDue());
    // Sent before the event loop runs
    QCOMPARE(written(1000), QByteArray(R"({"cmd":"ping","id":1})" "\n"));
    sent.clear();
    QVERIFY(feed(answer));
    if (secondPingMs > 0) {
        QTRY_COMPARE_WITH_TIMEOUT(written(0), QByteArray(R"({"cmd":"ping","id":2})" "\n"), secondPingMs);
        QVERIFY(!m_conn->readerInfo().isValid());
        QVERIFY(feed(R"({"status":"ok","cmd":"ping","id":2,"device":"X","fw":32,"proto":16})" "\n"));
    }
    QTRY_COMPARE(m_conn->readerInfo().firmware(), 32);
    QVERIFY(!m_conn->isGreetingDue()); // no ping follows
    QVERIFY(!m_conn->isBusy());
    QVERIFY(m_log->isEmpty());
    m_conn->close();
#else
    QSKIP("Needs a pseudo terminal");
#endif
}

void TestReaderConnection::errorTexts()
{
    const auto text = [](const char *code, const char *message) {
        return ReaderConnection::errorText(QJsonObject{{u"code"_s, QLatin1StringView(code)},
                                                       {u"message"_s, QLatin1StringView(message)}});
    };
    QCOMPARE(text("no_tag", "No tag detected (timeout)"), u"No tag on the reader."_s);
    QCOMPARE(text("several_tags", "Several"), u"Several tags on the reader. Leave only one."_s);
    QCOMPARE(text("tag_lost", "Tag lost"), u"The tag was lost during the command."_s);
    QCOMPARE(text("auth_failed", "Authentication failed"), u"Authentication failed."_s);
    QCOMPARE(text("read_failed", "Read failed"), u"Reading failed."_s);
    QCOMPARE(text("write_failed", "Write failed"), u"Writing failed."_s);
    QCOMPARE(text("verify_failed", "Verification failed"), u"Reading back after writing failed."_s);
    QCOMPARE(text("tag_mismatch", ""), u"Another tag is on the reader."_s);
    // Codes with details keep the reader's text
    QCOMPARE(text("invalid_argument", "Invalid block (0-255)"), u"Invalid block (0-255)"_s);
    QCOMPARE(text("some_new_code", ""), u"some_new_code"_s);
    QCOMPARE(ReaderConnection::errorText({}), QString());
    // Logs and outputs keep hints and details
    const auto shown = [](const char *code, const char *message) {
        return ReaderConnection::shownError(QJsonObject{{u"code"_s, QLatin1StringView(code)},
                                                        {u"message"_s, QLatin1StringView(message)}});
    };
    QCOMPARE(shown("no_tag", "No tag detected (timeout)"), u"No tag on the reader."_s);
    QCOMPARE(shown("several_tags", "Several"), u"Several tags on the reader. Leave only one."_s);
    QCOMPARE(shown("tag_lost", "Tag lost"), u"The tag was lost during the command."_s);
    for (const char *message : {"Read failed (tag password-protected for reading?)", "Other tag: 04A1 instead of 04B2"})
        QCOMPARE(shown("read_failed", message), QString::fromLatin1(message));
    // Firmware up to 50 guesses a lock
    for (const char *message : {"Write failed", "Write failed (write-protected or locked?)"})
        QCOMPARE(shown("write_failed", message), u"Writing failed."_s);
    for (const char *message : {"Writing the sector trailer failed", "Press RST or unplug the board once, then try again"})
        QCOMPARE(shown("write_failed", message), QString::fromLatin1(message));
    QCOMPARE(shown("verify_failed", "Write failed"), u"Write failed"_s); // other code
    QCOMPARE(ReaderConnection::shownError({}), QString());
}

// Seen on an ESP32, wire at GPIO11
void TestReaderConnection::bootFailureIsToldOnce()
{
    m_conn->attachDevice(m_device);
    QSignalSpy lines(m_conn, &ReaderConnection::lineReceived);
    const auto count = [this](const QString &part) {
        return std::count_if(m_log->cbegin(), m_log->cend(),
                             [&](const QList<QVariant> &entry) { return entry.at(0).toString().contains(part); });
    };
    const QByteArray boot = "ets Jun  8 2016 00:22:57\r\n\r\nrst:0x10 (RTCWDT_RTC_RESET),boot:0x13 "
                            "(SPI_FAST_FLASH_BOOT)\r\nflash read err, 1000\r\nets_main.c 371 \r\n";
    for (int i = 0; i < 20; ++i)
        m_device->feed(boot);
    QCOMPARE(lines.count(), 80); // the raw log keeps all
    QCOMPARE(count(u"does not start"_s), 1);
    QCOMPARE(m_log->count(), 1); // nothing else
    // The reader answers: told again later
    m_device->feed(R"({"status":"ready","device":"X","fw":38,"proto":19,"readers":[]})" "\n");
    m_device->feed("invalid header: 0xffffffff\r\ninvalid header: 0xffffffff\r\n");
    QCOMPARE(count(u"does not start"_s), 2);
    QCOMPARE(count(u"invalid header"_s), 0);
    // A new connection tells it again
    m_conn->close();
    LoopbackDevice other;
    other.open(QIODevice::ReadWrite);
    m_conn->attachDevice(&other);
    other.feed(boot);
    QCOMPARE(count(u"does not start"_s), 3);
    m_conn->close();
}

// ESP8266 reset: boot output and "ready" in one
void TestReaderConnection::readyAfterBootOutput()
{
    m_conn->attachDevice(m_device);
    QSignalSpy ready(m_conn, &ReaderConnection::readerReady);
    const QByteArray message = R"({"status":"ready","device":"X","fw":32,"proto":16,"readers":[{"chip":"MFRC522"}]})";
    const QByteArray boot("{l\x03\x8c\xe3s\x92l\x04\xfe", 10);
    m_device->feed(boot + message + '\n');
    QCOMPARE(ready.count(), 1);
    QCOMPARE(m_conn->readerInfo().firmware(), 32);
    QVERIFY(!logContains(u"\"fw\":32"_s));
    // Reset in the middle of a reply
    m_device->feed(R"({"status":"ok","id":1,"data":"00)" + boot + message + '\n');
    QCOMPARE(ready.count(), 2);
    // Cut off, or nothing behind the boot output
    m_device->feed(boot + message.chopped(1) + '\n');
    m_device->feed(boot + '\n');
    m_device->feed(boot + R"({"status":)" + '\n');
    QCOMPARE(ready.count(), 2);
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
    // Made up for after the action
    QSignalSpy ready(m_conn, &ReaderConnection::readerReady);
    m_device->feed(R"({"status":"ok","id":1,"sectors":[]})" "\n");
    QByteArray sent;
    QTRY_VERIFY(!(sent += m_device->takeWritten()).isEmpty());
    QCOMPARE(sent, QByteArray(R"({"cmd":"ping","id":2})" "\n"));
    m_device->feed(R"({"status":"ok","id":2,"device":"X","fw":32,"proto":16})" "\n");
    QCOMPARE(ready.count(), 1);
    QVERIFY(m_conn->readerInfo().isValid());
    // The same after a timeout
    m_conn->setTimeout(40);
    m_conn->startAction(u"a"_s, u"User"_s, json(R"({"cmd":"scan"})"));
    m_device->takeWritten();
    m_conn->scheduleGreeting(10);
    QTRY_VERIFY(logContains(u"Timeout: User"_s));
    sent.clear();
    QTRY_VERIFY(!(sent += m_device->takeWritten()).isEmpty());
    QCOMPARE(sent, QByteArray(R"({"cmd":"ping","id":4})" "\n"));
    m_device->feed(R"({"status":"ok","id":4,"device":"X","fw":32,"proto":16})" "\n");
    // "ready" meanwhile: no ping needed
    m_conn->startAction(u"a"_s, u"User"_s, json(R"({"cmd":"scan"})"));
    m_device->takeWritten();
    m_conn->scheduleGreeting(10);
    QTest::qWait(30);
    m_device->feed(R"({"status":"ready","device":"X","fw":32,"proto":16})" "\n");
    m_device->feed(R"({"status":"ok","id":5,"sectors":[]})" "\n");
    QVERIFY(m_device->takeWritten().isEmpty());
}

// Raw replies have no "id"
void TestReaderConnection::replyWithoutId()
{
    m_conn->attachDevice(m_device);
    m_device->feed(R"({"status":"ready","device":"X","fw":32,"proto":16})" "\n");
    QVERIFY(m_conn->sendRaw(R"({"cmd":"scan"})"));
    QSignalSpy finished(m_conn, &ReaderConnection::actionFinished);
    QSignalSpy messages(m_conn, &ReaderConnection::messageReceived);
    QVERIFY(m_conn->startAction(u"a"_s, u"Test"_s, json(R"({"cmd":"select"})")));
    m_device->feed(R"({"status":"ok","sectors":[]})" "\n");
    m_device->feed(R"({"status":"error","code":"no_tag","message":"No tag"})" "\n");
    QCOMPARE(finished.count(), 0);
    QCOMPARE(messages.count(), 2); // shown in the console
    QVERIFY(m_conn->isBusy());
    m_device->feed(R"({"status":"ok","uid":"3A1C6DAE","id":1})" "\n");
    QCOMPARE(finished.count(), 1);
    QCOMPARE(finished.at(0).at(1).toJsonObject().value(u"uid").toString(), u"3A1C6DAE"_s);
    // An unreadable line has no id to echo
    for (const char *code : {"invalid_json", "line_too_long"}) {
        finished.clear();
        QVERIFY(m_conn->startAction(u"a"_s, u"Test"_s, json(R"({"cmd":"select"})")));
        m_device->feed(QByteArray(R"({"status":"error","code":")") + code + "\"}\n");
        QCOMPARE(finished.count(), 1);
    }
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
    QTest::newRow("no id, not identified") << QByteArray(R"({"status":"ok"})") << true;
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
    m_device->feed(R"({"status":"ok","id":1,"sectors":[]})" "\n");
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
    m_device->feed(R"({"status":"ready","device":"X","fw":32,"proto":16,"mcu":"ESP8266",)"
                   R"("cmds":["ping","subscribe","scan"],"events":["progress"],"maxline":8192})"
                   "\n");
    QCOMPARE(ready.count(), 1);
    QVERIFY(m_conn->readerInfo().isValid());
    QCOMPARE(m_conn->readerInfo().protocol(), 16);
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
    QTest::newRow("protocol 2") << QByteArray(R"({"status":"ready","device":"X","fw":10,"proto":2})");
    QTest::newRow("protocol 15")
        << QByteArray(R"({"status":"ready","proto":15,"cmds":["subscribe"],"events":["progress"]})");
    QTest::newRow("no subscribe command")
        << QByteArray(R"({"status":"ready","proto":16,"cmds":["ping"],"events":["progress"]})");
    QTest::newRow("no progress event")
        << QByteArray(R"({"status":"ready","proto":16,"cmds":["subscribe"],"events":["tag"]})");
    QTest::newRow("events not a list")
        << QByteArray(R"({"status":"ready","proto":16,"cmds":["subscribe"],"events":"progress"})");
}

void TestReaderConnection::noSubscription()
{
    QFETCH(QByteArray, ready);
    m_conn->attachDevice(m_device);
    m_device->feed(ready + '\n');
    QVERIFY(m_conn->readerInfo().isValid());
    QVERIFY(m_device->takeWritten().isEmpty());
    QVERIFY(!m_conn->isBusy());
    QVERIFY(m_log->isEmpty()); // not even tried
}

void TestReaderConnection::subscriptionWaitsForRunningAction()
{
    m_conn->attachDevice(m_device);
    QVERIFY(m_conn->startAction(u"a"_s, u"User"_s, json(R"({"cmd":"select"})")));
    m_device->takeWritten();
    // Reader reset during the action
    m_device->feed(R"({"status":"ready","proto":16,"cmds":["subscribe"],"events":["progress"]})"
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
    m_device->feed(R"({"status":"ok","cmd":"ping","id":1,"proto":16,)"
                   R"("cmds":["ping","subscribe"],"events":["progress"]})" "\n");
    QCOMPARE(ready.count(), 1);
    QCOMPARE(m_device->takeWritten(),
             QByteArray(R"({"cmd":"subscribe","events":["progress"],"id":2})" "\n"));
}

void TestReaderConnection::commandTooLongRefused()
{
    m_conn->attachDevice(m_device);
    m_device->feed(R"({"status":"ready","proto":16,"cmds":["ping"],"maxline":30})" "\n");
    QCOMPARE(m_conn->readerInfo().maxLine(), 30);
    // {"cmd":"ping","id":1} has 21 characters
    QVERIFY(m_conn->startAction(u"a"_s, u"Short"_s, json(R"({"cmd":"ping"})")));
    m_device->feed(R"({"status":"ok","id":1})" "\n");
    QVERIFY(!m_conn->startAction(u"b"_s, u"Long"_s,
                                 json(R"({"cmd":"select","uid":"0011223344"})")));
    QVERIFY(!m_conn->isBusy());
    // {"cmd":"select","id":2,"uid":"0011223344"} has 42 characters
    QVERIFY(logContains(u"The command is too long for this reader (42 of 30 characters)."_s));
    QCOMPARE(m_device->takeWritten(), QByteArray(R"({"cmd":"ping","id":1})" "\n"));
    // The waiting time counts: {"cmd":"select","id":2,"timeout":2500}
    m_conn->setTagWait(2500);
    QVERIFY(!m_conn->startAction(u"c"_s, u"Long"_s, json(R"({"cmd":"select"})")));
    QVERIFY(!m_conn->isBusy());
    QVERIFY(logContains(u"The command is too long for this reader (38 of 30 characters)."_s));
    QVERIFY(m_device->takeWritten().isEmpty());
}

void TestReaderConnection::shownLine_data()
{
    QTest::addColumn<QByteArray>("line");
    QTest::addColumn<QByteArray>("shown"); // empty: unchanged
    const QByteArray data = "00112233445566778899AABBCCDDEEFF"_ba;
    const QByteArray trailer = "FFFFFFFFFFFFFF078069A1B2C3D4E5F6"_ba;
    const QByteArray masked = "FFFFFFFFFFFFFF078069************"_ba;
    const QByteArray blank = "000000000000FF078069FFFFFFFFFFFF"_ba;
    const auto mfc = [](const char *cmd, int block, const QByteArray &bytes) {
        return QByteArray(R"({"block":)" + QByteArray::number(block) + R"(,"cmd":")" + cmd + R"(","data":")" + bytes + "\"}");
    };
    QTest::newRow("ntagread") << R"({"cmd":"ntagread","pwd":"11223344"})"_ba << R"({"cmd":"ntagread","pwd":"***"})"_ba;
    QTest::newRow("ntagprotect") << R"({"cmd":"ntagprotect","newpwd":"11223344","pack":"AABB","pwd":"55667788"})"_ba
                                 << R"({"cmd":"ntagprotect","newpwd":"***","pack":"***","pwd":"***"})"_ba;
    QTest::newRow("pwdsave") << R"({"cmd":"pwdsave","name":"Shelf","pack":"AABB","pwd":"11223344"})"_ba
                             << R"({"cmd":"pwdsave","name":"Shelf","pack":"***","pwd":"***"})"_ba;
    QTest::newRow("spoolsave") << R"({"cmd":"spoolsave","password":"correct horse","url":"http://h","user":"hans"})"_ba
                               << R"({"cmd":"spoolsave","password":"***","url":"http://h","user":"hans"})"_ba;
    QTest::newRow("number") << R"({"cmd":"ntagread","pwd":11223344})"_ba << R"({"cmd":"ntagread","pwd":"***"})"_ba;
    QTest::newRow("key B") << R"({"cmd":"mfcread","key":"A1B2C3D4E5F6","keyb":true})"_ba
                           << R"({"cmd":"mfcread","key":"***","keyb":true})"_ba;
    QTest::newRow("key B lower") << R"({"cmd":"mfcread","key":"a1b2c3d4e5f6","keyb":true})"_ba
                                 << R"({"cmd":"mfcread","key":"***","keyb":true})"_ba;
    QTest::newRow("trailer") << mfc("mfcwrite", 7, trailer) << mfc("mfcwrite", 7, masked);
    QTest::newRow("sector") << mfc("mfcwrite", 4, data + data + data + trailer)
                            << mfc("mfcwrite", 4, data + data + data + masked);
    QTest::newRow("4K trailer") << mfc("mfcwrite", 143, trailer) << mfc("mfcwrite", 143, masked);
    QTest::newRow("reply") << mfc("mfcread", 4, data + data + data + trailer)
                           << mfc("mfcread", 4, data + data + data + masked);
    const auto raw = [](const QByteArray &bytes) { return QByteArray(R"({"cmd":"raw","data":")" + bytes + "\"}"); };
    QTest::newRow("Gen 1 trailer") << raw(trailer) << raw(masked);
    QTest::newRow("Gen 4 trailer") << raw("CF00000000CD07" + trailer) << raw("CF00000000CD07" + masked);
    QTest::newRow("Gen 4, 4K trailer") << raw("CF00000000CD8F" + trailer) << raw("CF00000000CD8F" + masked);
    QTest::newRow("SLIX2 set") << R"({"cmd":"i15xfer","data":"B3040211223344"})"_ba
                               << R"({"cmd":"i15xfer","data":"B30402********"})"_ba;
    QTest::newRow("SLIX2 write") << R"({"cmd":"i15xfer","data":"b4040211223344"})"_ba
                                 << R"({"cmd":"i15xfer","data":"b40402********"})"_ba;
    const QByteArrayList same{
        R"({ "cmd" : "ping" })"_ba,
        R"({"cmd":"mfcread","key":"A1B2C3D4E5F6"})"_ba,
        R"({"cmd":"mfcread","key":"A1B2C3D4E5F6","keyb":false})"_ba,
        R"({"cmd":"mfcread","key":"FFFFFFFFFFFF","keyb":true})"_ba,
        R"({"cmd":"mfcread","key":"000000000000","keyb":true})"_ba,
        mfc("mfcwrite", 4, data),
        mfc("mfcwrite", 7, blank),
        mfc("mfcwrite", 7, trailer.left(30)),
        mfc("mfcwrite", 143 - 16 * 2 + 1, trailer), // 112: no trailer
        raw(data),
        raw(blank),
        raw(trailer.left(30)),
        raw("85000000000000000000000000000008"), // seals a UFUID card
        raw("CF00000000CD07" + blank),
        raw("CF00000000CD06" + trailer), // no trailer
        raw("CF00000000CD07" + trailer.left(30)),
        R"({"cmd":"i15xfer","data":"210411223344"})"_ba,
        R"({"cmd":"i15xfer","data":"B20402"})"_ba,
        "not json"_ba, "[1,2]"_ba, ""_ba};
    for (qsizetype i = 0; i < same.size(); ++i)
        QTest::addRow("same %d", int(i)) << same.at(i) << QByteArray();
}

void TestReaderConnection::shownLine()
{
    QFETCH(QByteArray, line);
    QFETCH(QByteArray, shown);
    QCOMPARE(ReaderConnection::shownLine(line), shown.isEmpty() ? line : shown);
}

void TestReaderConnection::signalsHidePasswords()
{
    m_conn->attachDevice(m_device);
    feedReader();
    m_device->takeWritten();
    QSignalSpy sent(m_conn, &ReaderConnection::lineSent);
    QSignalSpy received(m_conn, &ReaderConnection::lineReceived);
    QSignalSpy finished(m_conn, &ReaderConnection::actionFinished);
    QVERIFY(m_conn->startAction(u"r"_s, u"Read"_s, json(R"({"cmd":"mfcread","block":7,"key":"A1B2C3D4E5F6","keyb":true})")));
    const QByteArray written = m_device->takeWritten();
    QVERIFY(written.contains("A1B2C3D4E5F6"));
    QCOMPARE(sent.count(), 1);
    QVERIFY(!sent.at(0).at(0).toByteArray().contains("A1B2C3D4E5F6"));
    m_device->feedReply(R"({"status":"ok","cmd":"mfcread","block":7,"data":"FFFFFFFFFFFFFF078069C1C2C3C4C5C6"})");
    QCOMPARE(received.count(), 1);
    QVERIFY(!received.at(0).at(0).toByteArray().contains("C1C2C3C4C5C6"));
    // The caller gets the real data
    QCOMPARE(finished.count(), 1);
    QVERIFY(finished.at(0).at(1).toJsonObject().value(u"data"_s).toString().endsWith(u"C1C2C3C4C5C6"_s));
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

// Next connection: its first line counts
void TestReaderConnection::overlongLineEndsWithConnection()
{
    m_conn->attachDevice(m_device);
    QSignalSpy lines(m_conn, &ReaderConnection::lineReceived);
    m_device->feed(QByteArray(ReaderConnection::MaxReplyBytes + 1, 'x'));
    QVERIFY(logContains(u"longer than 1 MiB"_s));
    m_conn->close();
    auto *next = new LoopbackDevice(this);
    m_conn->attachDevice(next);
    next->feed(R"({"status":"ready","fw":11})" "\n");
    QCOMPARE(lines.count(), 1);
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
    m_device->feed(R"({"status":"ready","proto":16,"cmds":["ping"],"maxline":100})" "\n");
    QVERIFY(m_conn->readerInfo().isValid());
    m_conn->close();
    QVERIFY(!m_conn->readerInfo().isValid());
    QCOMPARE(m_conn->readerInfo().maxLine(), osc::ReaderInfo::DefaultLimit);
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
    // Not shown: never in front of others
    QVERIFY(p->isShown());
    const int hidden = p->begin(u"Hidden"_s, false);
    QCOMPARE(p->name(), u"Outer"_s);
    QVERIFY(p->isShown());
    p->end(outer);
    QVERIFY(p->isActive() && !p->isShown());
    QCOMPARE(p->name(), u"Hidden"_s);
    const int above = p->begin(u"Above"_s);
    QVERIFY(p->isShown());
    QCOMPARE(p->name(), u"Above"_s);
    p->end(above);
    QVERIFY(m_conn->isTaskRunning() && !m_conn->isBusy());
    QCOMPARE(m_conn->runningTask(), u"Hidden"_s);
    p->end(hidden);
    QVERIFY(!m_conn->isTaskRunning() && !p->isShown());
    // Ends in any order
    const int second = p->begin(u"Second"_s);
    const int third = p->begin(u"Third"_s);
    p->end(second);
    QCOMPARE(p->name(), u"Third"_s);
    p->end(third);
    QVERIFY(!p->isActive());
    p->end(third);
    QVERIFY(!p->isActive());
    QCOMPARE(p->step(), QString());
    p->setStep(third, u"Ended"_s);
    QCOMPARE(p->step(), QString());
}

void TestReaderConnection::splitsLongWrites_data()
{
    QTest::addColumn<QString>("cmd");
    QTest::addColumn<QString>("posKey");
    QTest::addColumn<int>("start");
    QTest::addColumn<int>("bytes");
    QTest::addColumn<int>("unit");
    QTest::newRow("mfcwrite 63 blocks") << u"mfcwrite"_s << u"block"_s << 1 << 63 * 16 << 16;
    QTest::newRow("ntagwrite 888 bytes") << u"ntagwrite"_s << u"page"_s << 4 << 888 << 4;
}

void TestReaderConnection::splitsLongWrites()
{
    QFETCH(QString, cmd);
    QFETCH(QString, posKey);
    QFETCH(int, start);
    QFETCH(int, bytes);
    QFETCH(int, unit);
    m_conn->attachDevice(m_device);
    feedReader();
    QSignalSpy finished(m_conn, &ReaderConnection::actionFinished);
    QSignalSpy progress(m_conn, &ReaderConnection::readerEvent);
    QByteArray data(bytes, '\0');
    for (int i = 0; i < bytes; ++i)
        data[i] = char(i * 7);
    const QJsonObject command{{u"cmd"_s, cmd}, {posKey, start}, {u"key"_s, u"FFFFFFFFFFFF"_s},
                              {u"data"_s, QString::fromLatin1(data.toHex().toUpper())},
                              {u"uid"_s, u"3A1C6DAE"_s}};
    QVERIFY(m_conn->startAction(u"w"_s, u"Write"_s, command));
    QByteArray written(bytes, '\0');
    QList<int> order;
    const int end = start + bytes / unit - 1;
    const QList<QByteArray> lines = answerAll([&](const QJsonObject &c) {
        // Same keys, the whole range in "end"
        if (c.value(u"uid"_s).toString() != u"3A1C6DAE"_s || c.value(u"end"_s).toInt(-1) != end)
            return json(R"({"status":"error","code":"invalid_argument","message":"keys"})");
        const QByteArray d = QByteArray::fromHex(c.value(u"data"_s).toString().toLatin1());
        const int pos = c.value(posKey).toInt();
        written.replace((pos - start) * unit, d.size(), d);
        order << pos;
        return QJsonObject{{u"status"_s, u"ok"_s}, {u"bytes"_s, int(d.size())}};
    });
    QVERIFY(lines.size() > 1);
    for (const QByteArray &l : lines)
        QVERIFY2(l.size() <= 300, l.left(40).constData());
    QCOMPARE(written, data);
    // MIFARE Classic in order; NTAG: last piece first
    QList<int> ascending = order;
    std::sort(ascending.begin(), ascending.end());
    if (cmd == u"ntagwrite"_s)
        ascending.prepend(ascending.takeLast());
    QCOMPARE(order, ascending);
    QCOMPARE(finished.count(), 1);
    QCOMPARE(finished.at(0).at(0).toString(), u"w"_s);
    const QJsonObject reply = finished.at(0).at(1).toJsonObject();
    QCOMPARE(reply.value(u"status"_s).toString(), u"ok"_s);
    QCOMPARE(reply.value(u"bytes"_s).toInt(), bytes);
    QCOMPARE(reply.value(u"cmd"_s).toString(), cmd);
    QCOMPARE(progress.count(), lines.size());
    QVERIFY(!m_conn->isBusy());
}

void TestReaderConnection::splitWriteChecksWholeRange_data()
{
    QTest::addColumn<QString>("cmd");
    QTest::addColumn<bool>("honorsEnd"); // firmware 36 and later
    QTest::newRow("ntagwrite, firmware 35") << u"ntagwrite"_s << false;
    QTest::newRow("ntagwrite, firmware 36") << u"ntagwrite"_s << true;
    QTest::newRow("mfcwrite, firmware 36") << u"mfcwrite"_s << true;
}

// Too long for the tag: nothing written
void TestReaderConnection::splitWriteChecksWholeRange()
{
    QFETCH(QString, cmd);
    QFETCH(bool, honorsEnd);
    m_conn->attachDevice(m_device);
    feedReader();
    QSignalSpy finished(m_conn, &ReaderConnection::actionFinished);
    const bool ntag = cmd == u"ntagwrite"_s;
    const QString posKey = ntag ? u"page"_s : u"block"_s;
    const int unit = ntag ? 4 : 16;
    const int limit = ntag ? 0x27 : 63; // NTAG213, MIFARE Classic 1K
    // Page 4: 148 bytes; block 52: 16 blocks
    const int start = ntag ? 4 : 52;
    const int bytes = ntag ? 148 : 16 * 16;
    const QJsonObject command{{u"cmd"_s, cmd}, {posKey, start}, {u"key"_s, u"FFFFFFFFFFFF"_s},
                              {u"data"_s, QString(u"AB"_s).repeated(bytes)}, {u"uid"_s, u"3A1C6DAE"_s}};
    QVERIFY(m_conn->startAction(u"w"_s, u"Write"_s, command));
    int written = 0;
    const QList<QByteArray> lines = answerAll([&](const QJsonObject &c) {
        const int n = int(c.value(u"data"_s).toString().size()) / 2 / unit;
        int last = c.value(posKey).toInt() + n - 1;
        if (honorsEnd && c.contains(u"end"_s)) {
            if (c.value(u"end"_s).toInt() < last)
                return json(R"({"status":"error","code":"invalid_argument","message":"Invalid end"})");
            last = c.value(u"end"_s).toInt();
        }
        if (last > limit)
            return json(R"({"status":"error","code":"invalid_argument","message":"Range outside the tag"})");
        written += n;
        return QJsonObject{{u"status"_s, u"ok"_s}, {u"bytes"_s, n * unit}};
    });
    QCOMPARE(written, 0);
    QCOMPARE(lines.size(), 1);
    QCOMPARE(finished.count(), 1);
    const QJsonObject reply = finished.first().at(1).toJsonObject();
    QCOMPARE(reply.value(u"code"_s).toString(), u"invalid_argument"_s);
    QCOMPARE(reply.value(u"message"_s).toString(), u"Range outside the tag"_s);
}

void TestReaderConnection::splitWriteStopsHalfWay_data()
{
    QTest::addColumn<int>("goodParts");
    QTest::addColumn<QString>("code");
    QTest::addColumn<QString>("expected");
    for (const char *code : {"no_tag", "tag_mismatch", "tag_lost", "auth_failed", "write_failed"}) {
        const QString c = QString::fromLatin1(code);
        QTest::addRow("%s at once", code) << 0 << c << c;
        QTest::addRow("%s later", code) << 1 << c << u"write_failed"_s;
    }
    QTest::newRow("auth_failed much later") << 3 << u"auth_failed"_s << u"write_failed"_s;
    QTest::newRow("verify_failed later") << 2 << u"verify_failed"_s << u"verify_failed"_s;
}

// Earlier parts are written: never "no_tag"
void TestReaderConnection::splitWriteStopsHalfWay()
{
    QFETCH(int, goodParts);
    QFETCH(QString, code);
    QFETCH(QString, expected);
    m_conn->attachDevice(m_device);
    feedReader();
    for (const char *command : {R"({"cmd":"ntagwrite","page":4})", R"({"cmd":"mfcwrite","block":4})"}) {
        QSignalSpy finished(m_conn, &ReaderConnection::actionFinished);
        QJsonObject cmd = json(command);
        cmd.insert(u"data"_s, QString(u"00"_s).repeated(480));
        QVERIFY(m_conn->startAction(u"w"_s, u"Write"_s, cmd));
        int part = 0;
        const QList<QByteArray> lines = answerAll([&](const QJsonObject &) {
            if (part++ < goodParts)
                return json(R"({"status":"ok","bytes":48})");
            return QJsonObject{{u"status"_s, u"error"_s}, {u"code"_s, code},
                               {u"message"_s, u"Reason"_s}, {u"page"_s, 9}};
        });
        // Failed twice, unless a repetition cannot help
        const bool ntag = cmd.value(u"cmd"_s) == u"ntagwrite"_s;
        const bool twice = code == u"no_tag"_s || (ntag && code != u"tag_mismatch"_s && code != u"auth_failed"_s);
        QCOMPARE(lines.size(), goodParts + (twice ? 2 : 1));
        QCOMPARE(finished.count(), 1);
        const QJsonObject reply = finished.first().at(1).toJsonObject();
        QCOMPARE(reply.value(u"status"_s).toString(), u"error"_s);
        // MIFARE Classic goes on with another key
        const bool nextKey = code == u"auth_failed"_s && cmd.value(u"cmd"_s) == u"mfcwrite"_s;
        QCOMPARE(reply.value(u"code"_s).toString(), nextKey ? code : expected);
        QCOMPARE(reply.value(u"message"_s).toString(), u"Reason"_s);
        QCOMPARE(reply.value(u"page"_s).toInt(), 9);
    }
}

void TestReaderConnection::splitsLargeMfcRead_data()
{
    QTest::addColumn<int>("maxData");
    QTest::addColumn<QList<int>>("counts");
    QTest::newRow("300") << 300 << QList<int>{18, 18, 18, 10};
    QTest::newRow("319") << 319 << QList<int>{19, 19, 19, 7};
    QTest::newRow("320") << 320 << QList<int>{20, 20, 20, 4};
    QTest::newRow("whole tag") << 1024 << QList<int>{64};
    QTest::newRow("less than a block") << 15 << QList<int>{64}; // the reader answers
}

void TestReaderConnection::splitsLargeMfcRead()
{
    QFETCH(int, maxData);
    QFETCH(QList<int>, counts);
    m_conn->attachDevice(m_device);
    feedReader(maxData);
    QSignalSpy finished(m_conn, &ReaderConnection::actionFinished);
    QVERIFY(m_conn->startAction(u"r"_s, u"Read"_s,
                                json(R"({"cmd":"mfcread","block":0,"count":64,"key":"FFFFFFFFFFFF"})")));
    QList<int> asked;
    answerAll([&](const QJsonObject &c) {
        const int b = c.value(u"block"_s).toInt();
        const int n = c.value(u"count"_s).toInt();
        asked << n;
        QByteArray d;
        for (int i = b; i < b + n; ++i)
            d += QByteArray(16, char(i));
        return QJsonObject{{u"status"_s, u"ok"_s}, {u"block"_s, b}, {u"type"_s, u"MIFARE_1K"_s},
                           {u"data"_s, QString::fromLatin1(d.toHex().toUpper())}};
    });
    QCOMPARE(asked, counts);
    QCOMPARE(finished.count(), 1);
    const QJsonObject reply = finished.at(0).at(1).toJsonObject();
    QCOMPARE(reply.value(u"block"_s).toInt(-1), 0);
    const QByteArray data = QByteArray::fromHex(reply.value(u"data"_s).toString().toLatin1());
    QCOMPARE(data.size(), 64 * 16);
    for (int i = 0; i < 64; ++i)
        QVERIFY2(data.mid(i * 16, 16) == QByteArray(16, char(i)), qPrintable(QString::number(i)));
}

void TestReaderConnection::splitEndsWithItsAction_data()
{
    QTest::addColumn<bool>("early");   // slot of messageReceived, else of readerEvent
    QTest::addColumn<bool>("restart"); // and starts another action
    QTest::newRow("reply, close") << true << false;
    QTest::newRow("reply, restart") << true << true;
    QTest::newRow("progress, close") << false << false;
    QTest::newRow("progress, restart") << false << true;
}

// A slot ends the action between two pieces
void TestReaderConnection::splitEndsWithItsAction()
{
    QFETCH(bool, early);
    QFETCH(bool, restart);
    m_conn->attachDevice(m_device);
    feedReader(300);
    LoopbackDevice next;
    const QByteArray command = R"({"cmd":"mfcwrite","block":4,"key":"FFFFFFFFFFFF","data":")" + QByteArray(480, '0')
                               + R"("})";
    bool done = false;
    const auto slot = [&] {
        if (std::exchange(done, true))
            return;
        m_conn->close();
        if (restart) {
            m_conn->attachDevice(&next);
            QVERIFY(m_conn->startAction(u"r"_s, u"Read"_s, json(R"({"cmd":"ntagread"})")));
        }
    };
    if (early)
        connect(m_conn, &ReaderConnection::messageReceived, m_conn, slot);
    else
        connect(m_conn, &ReaderConnection::readerEvent, m_conn, slot);
    QSignalSpy finished(m_conn, &ReaderConnection::actionFinished);
    QVERIFY(m_conn->startAction(u"w"_s, u"Write"_s, json(command)));
    QVERIFY(m_device->takeWritten().contains("mfcwrite"));
    m_device->feedReply(R"({"status":"ok","bytes":48})");
    QVERIFY(done);
    // Nothing more of the old action
    QVERIFY(!m_device->takeWritten().contains("mfcwrite"));
    const QByteArray lines = next.takeWritten();
    QVERIFY(!lines.contains("mfcwrite"));
    QCOMPARE(lines.contains("ntagread"), restart);
    QCOMPARE(finished.count(), 0);
    QCOMPARE(m_conn->isBusy(), restart);
    m_conn->close();
}

// Started before the reader told its limits
void TestReaderConnection::splitUsesNewLimit()
{
    m_conn->attachDevice(m_device);
    QVERIFY(m_conn->startAction(u"n"_s, u"NTAG"_s, json(R"({"cmd":"ntagread"})")));
    QVERIFY(m_device->takeWritten().contains(R"("count":36)"));
    feedReader(64);
    m_device->feedReply(R"({"status":"ok","pages":231,"data":")" + QByteArray(288, '0') + R"("})");
    QVERIFY(m_device->takeWritten().contains(R"("count":16)"));
}

void TestReaderConnection::readsNtagInRanges_data()
{
    QTest::addColumn<int>("maxData");
    for (int n : {300, 200, 143, 1000, 7, 1})
        QTest::addRow("%d", n) << n;
}

void TestReaderConnection::readsNtagInRanges()
{
    m_conn->attachDevice(m_device);
    QFETCH(int, maxData);
    feedReader(maxData);
    const int perReply = qMax(1, maxData / 4);
    QSignalSpy finished(m_conn, &ReaderConnection::actionFinished);
    for (const char *type : {"NTAG213", "NTAG215", "NTAG216"}) {
        FakeNtag tag{QString::fromLatin1(type)};
        tag.replyLimit = qMax(4, maxData);
        for (int i = 0; i < tag.data.size(); ++i)
            tag.data[i] = char(i * 13 + 5);
        QVERIFY(m_conn->startAction(u"n"_s, u"NTAG"_s, json(R"({"cmd":"ntagread"})")));
        const QList<QByteArray> lines = answerAll([&](const QJsonObject &c) { return tag.handle(c); });
        for (const QByteArray &l : lines)
            QVERIFY2(l.contains(R"("page":)"), l.constData());
        const QJsonObject reply = finished.last().at(1).toJsonObject();
        QCOMPARE(reply.value(u"status"_s).toString(), u"ok"_s);
        QCOMPARE(reply.value(u"model"_s).toString(), QString::fromLatin1(type));
        QCOMPARE(QByteArray::fromHex(reply.value(u"data"_s).toString().toLatin1()), tag.data);
        QVERIFY(!reply.contains(u"page"_s));
        // 36 pages first, then as many as fit
        const int rest = int(tag.data.size() / 4) - qMin(36, perReply);
        QCOMPARE(lines.size(), 1 + (rest + perReply - 1) / perReply);
    }
}

void TestReaderConnection::bambuReadSectorBySector()
{
    m_conn->attachDevice(m_device);
    feedReader();
    QSignalSpy finished(m_conn, &ReaderConnection::actionFinished);
    const QList<QByteArray> keys = BambuDump::deriveKeysA(QByteArray::fromHex("3A1C6DAE"));
    QVERIFY(m_conn->startAction(u"b"_s, u"Bambu"_s, json(R"({"cmd":"bamburead"})")));
    int sector = 0;
    const QList<QByteArray> lines = answerAll([&](const QJsonObject &c) {
        if (c.value(u"cmd"_s).toString() == u"select"_s)
            return json(R"({"status":"ok","uid":"3A1C6DAE","type":"MIFARE_1K","sak":"08"})");
        // Key A from the UID, sector by sector
        if (c.value(u"block"_s).toInt() != sector * 4 || c.value(u"count"_s).toInt() != 4
            || c.value(u"key"_s).toString() != QString::fromLatin1(keys.at(sector).toHex().toUpper())
            || c.value(u"uid"_s).toString() != u"3A1C6DAE"_s)
            return json(R"({"status":"error","code":"auth_failed","message":"x","block":0})");
        QByteArray d;
        for (int b = 0; b < 4; ++b)
            d += QByteArray(16, char(sector * 4 + b));
        ++sector;
        return QJsonObject{{u"status"_s, u"ok"_s},
                           {u"data"_s, QString::fromLatin1(d.toHex().toUpper())}};
    });
    QCOMPARE(lines.size(), 17);
    QCOMPARE(finished.count(), 1);
    const QJsonObject reply = finished.at(0).at(1).toJsonObject();
    QCOMPARE(reply.value(u"status"_s).toString(), u"ok"_s);
    QCOMPARE(reply.value(u"uid"_s).toString(), u"3A1C6DAE"_s);
    QCOMPARE(reply.value(u"cmd"_s).toString(), u"bamburead"_s);
    const QJsonArray blocks = reply.value(u"blocks"_s).toArray();
    QCOMPARE(blocks.size(), 64);
    for (int b = 0; b < 64; ++b)
        QCOMPARE(blocks.at(b).toString(), QString::fromLatin1(QByteArray(16, char(b)).toHex().toUpper()));
}

void TestReaderConnection::bambuReadErrors()
{
    m_conn->attachDevice(m_device);
    feedReader();
    QSignalSpy finished(m_conn, &ReaderConnection::actionFinished);
    // Key not accepted: names the sector
    QVERIFY(m_conn->startAction(u"b"_s, u"Bambu"_s, json(R"({"cmd":"bamburead"})")));
    QList<QByteArray> lines = answerAll([](const QJsonObject &c) {
        if (c.value(u"cmd"_s).toString() == u"select"_s)
            return json(R"({"status":"ok","uid":"3A1C6DAE","type":"MIFARE_1K"})");
        if (c.value(u"block"_s).toInt() < 12)
            return json(R"({"status":"ok","data":"00000000000000000000000000000000"})");
        return json(R"({"status":"error","code":"auth_failed","message":"Authentication failed","block":12})");
    });
    QCOMPARE(lines.size(), 1 + 3 + 2); // stops at sector 3
    QJsonObject reply = finished.last().at(1).toJsonObject();
    QCOMPARE(reply.value(u"code"_s).toString(), u"read_failed"_s);
    QCOMPARE(reply.value(u"message"_s).toString(),
             u"Bambu key not accepted at sector 3 (not an original Bambu tag?)"_s);
    QVERIFY(logContains(u"Reader error: Bambu key not accepted at sector 3"_s));
    QVERIFY(!logContains(u"Reader error: Authentication failed"_s));
    // Not a MIFARE Classic tag
    QVERIFY(m_conn->startAction(u"b"_s, u"Bambu"_s, json(R"({"cmd":"bamburead"})")));
    lines = answerAll([](const QJsonObject &) {
        return json(R"({"status":"ok","uid":"04A1B2C3D4E5F6","type":"ULTRALIGHT_NTAG"})");
    });
    QCOMPARE(lines.size(), 1);
    reply = finished.last().at(1).toJsonObject();
    QCOMPARE(reply.value(u"code"_s).toString(), u"wrong_tag"_s);
    QCOMPARE(reply.value(u"type"_s).toString(), u"ULTRALIGHT_NTAG"_s);
    // No tag: the select error as it is
    QVERIFY(m_conn->startAction(u"b"_s, u"Bambu"_s, json(R"({"cmd":"bamburead"})")));
    answerAll([](const QJsonObject &) {
        return json(R"j({"status":"error","code":"no_tag","message":"No tag detected (timeout)"})j");
    });
    QCOMPARE(finished.last().at(1).toJsonObject().value(u"code"_s).toString(), u"no_tag"_s);
    QVERIFY(!m_conn->isBusy());
}

void TestReaderConnection::splitStopsAtError()
{
    m_conn->attachDevice(m_device);
    feedReader();
    QSignalSpy finished(m_conn, &ReaderConnection::actionFinished);
    QVERIFY(m_conn->startAction(u"r"_s, u"Read"_s,
                                json(R"({"cmd":"mfcread","block":0,"count":64,"key":"FFFFFFFFFFFF"})")));
    const QList<QByteArray> lines = answerAll([](const QJsonObject &c) {
        if (c.value(u"block"_s).toInt() == 0)
            return json(R"({"status":"ok","data":"00"})");
        return json(R"({"status":"error","code":"auth_failed","message":"Authentication failed","block":20})");
    });
    QCOMPARE(lines.size(), 2);
    QCOMPARE(finished.count(), 1);
    const QJsonObject reply = finished.at(0).at(1).toJsonObject();
    QCOMPARE(reply.value(u"code"_s).toString(), u"auth_failed"_s);
    QCOMPARE(reply.value(u"block"_s).toInt(), 20);
    QCOMPARE(reply.value(u"cmd"_s).toString(), u"mfcread"_s);
    QVERIFY(logContains(u"Reader error: Authentication failed"_s));
    // Never split what one command could not carry
    const QList<QJsonObject> invalid = {
        {{u"cmd"_s, u"ntagwrite"_s}, {u"page"_s, 4}, {u"data"_s, QString(u"A"_s).repeated(301)}},
        {{u"cmd"_s, u"ntagwrite"_s}, {u"page"_s, 4}, {u"data"_s, QString(u"00"_s).repeated(896)}},
        {{u"cmd"_s, u"mfcwrite"_s}, {u"block"_s, 4}, {u"key"_s, u"FFFFFFFFFFFF"_s},
         {u"data"_s, QString(u"00"_s).repeated(65 * 16)}},
        {{u"cmd"_s, u"mfcwrite"_s}, {u"block"_s, 4}, {u"key"_s, u"FFFFFFFFFFFF"_s},
         {u"data"_s, QString(u"XY"_s).repeated(32 * 16)}},
        {{u"cmd"_s, u"mfcwrite"_s}, {u"block"_s, u"4"_s}, {u"key"_s, u"FFFFFFFFFFFF"_s},
         {u"data"_s, QString(u"00"_s).repeated(32 * 16)}}};
    for (const QJsonObject &c : invalid) {
        QVERIFY(!m_conn->startAction(u"w"_s, u"Write"_s, c));
        QVERIFY(!m_conn->isBusy());
    }
    QVERIFY(logContains(u"The command is too long for this reader"_s));
    QVERIFY(m_device->takeWritten().isEmpty());
}

// Never released: only the greeting, then an update
void TestReaderConnection::oldFirmwareRefused()
{
    m_conn->attachDevice(m_device);
    m_device->feed(R"({"status":"ready","fw":31,"proto":15,"cmds":["ping","subscribe","scan","select",)"
                   R"("ntagread","ntagwrite","mfcread","mfcwrite","cfgset"],"events":["progress"],)"
                   R"("maxline":300})" "\n");
    QVERIFY(m_conn->readerInfo().isValid());
    QVERIFY(m_conn->notReadyMessage().contains(u"firmware 31"_s));
    QVERIFY(m_conn->notReadyMessage().contains(u"version 32"_s));
    for (const char *cmd : {"select", "scan", "ntagread", "ntagwrite", "mfcread", "mfcwrite", "raw",
                            "cfgset", "subscribe", "bamburead"}) {
        m_log->clear();
        QVERIFY2(!m_conn->startAction(u"a"_s, u"Old"_s, {{u"cmd"_s, QString::fromLatin1(cmd)}}), cmd);
        QVERIFY(!m_conn->isBusy());
        QVERIFY(logContains(u"OmniSpool needs version 32"_s));
    }
    QVERIFY(m_device->takeWritten().isEmpty());
    QVERIFY(m_conn->startAction(u"p"_s, u"Ping"_s, json(R"({"cmd":"ping"})")));
    QVERIFY(!m_device->takeWritten().isEmpty());
    // After the update everything works
    m_device->feed(R"({"status":"ready","fw":32,"proto":16,"cmds":["select"]})" "\n");
    m_device->feedReply(R"({"status":"ok"})");
    QVERIFY(m_conn->notReadyMessage().isEmpty());
    QVERIFY(m_conn->startAction(u"a"_s, u"New"_s, json(R"({"cmd":"select"})")));
}

// The first select must find the named tag
void TestReaderConnection::expectedUid()
{
    m_conn->attachDevice(m_device);
    feedReader();
    QSignalSpy finished(m_conn, &ReaderConnection::actionFinished);
    const auto select = [&](const char *uid) {
        finished.clear();
        m_conn->startAction(u"s"_s, u"Select"_s, json(R"({"cmd":"select"})"));
        m_device->feedReply(QByteArray(R"({"status":"ok","cmd":"select","type":"MIFARE_1K","uid":")")
                            + uid + "\"}");
        return finished.isEmpty() ? QJsonObject() : finished.first().at(1).toJsonObject();
    };
    m_conn->setExpectedUid(u"3A1C6DAE"_s);
    // Again and again, until the tag is there
    for (const char *uid : {"11223344", "3A1C6DAE00", ""}) {
        const QJsonObject other = select(uid);
        QCOMPARE(other.value(u"status"_s).toString(), u"error"_s);
        QCOMPARE(other.value(u"code"_s).toString(), u"tag_mismatch"_s);
        QCOMPARE(other.value(u"uid"_s).toString(), QString::fromLatin1(uid));
        QCOMPARE(other.value(u"type"_s).toString(), u"MIFARE_1K"_s);
        QCOMPARE(other.value(u"cmd"_s).toString(), u"select"_s);
    }
    QVERIFY(logContains(u"Tag 11223344 is on the reader instead of tag 3A1C6DAE."_s));
    // Other commands and errors are not touched
    m_conn->startAction(u"r"_s, u"Read"_s, json(R"({"cmd":"mfcread","block":4,"count":1})"));
    m_device->feedReply(R"({"status":"ok","uid":"11223344","data":"00"})");
    QCOMPARE(finished.last().at(1).toJsonObject().value(u"status"_s).toString(), u"ok"_s);
    m_conn->startAction(u"s"_s, u"Select"_s, json(R"({"cmd":"select"})"));
    m_device->feedReply(R"({"status":"error","code":"no_tag","message":"No tag"})");
    QCOMPARE(finished.last().at(1).toJsonObject().value(u"code"_s).toString(), u"no_tag"_s);
    // The select of a Bambu read
    finished.clear();
    m_device->takeWritten();
    QVERIFY(m_conn->startAction(u"b"_s, u"Bambu"_s, json(R"({"cmd":"bamburead"})")));
    QCOMPARE(answerAll([](const QJsonObject &) {
                 return json(R"({"status":"ok","uid":"11223344","type":"MIFARE_1K"})");
             }).size(),
             1);
    QCOMPARE(finished.first().at(1).toJsonObject().value(u"code"_s).toString(), u"tag_mismatch"_s);
    // Found: a clone may change its UID
    QCOMPARE(select("3a1c6dae").value(u"status"_s).toString(), u"ok"_s);
    QCOMPARE(select("0A0B0C0D").value(u"status"_s).toString(), u"ok"_s);
}

void TestReaderConnection::findsNfcVTags_data()
{
    QTest::addColumn<QByteArray>("tags");
    QTest::addColumn<QByteArray>("info");
    QTest::addColumn<QByteArray>("expected"); // of the caller
    const QByteArray one = R"([{"uid":"E0040108662F6FBC","dsfid":"A5"}])";
    const QByteArray info = R"({"status":"ok","uid":"E0040108662F6FBC","data":"0FBC6F2F66080104E0A5004F0301"})";
    const QByteArray found = R"({"status":"ok","cmd":"select","uid":"E0040108662F6FBC","type":"ISO15693",)"
                             R"("dsfid":"A5")";
    QTest::newRow("with system information")
        << one << info << found + R"(,"sysinfo":"0FBC6F2F66080104E0A5004F0301"})";
    QTest::newRow("refused by the tag")
        << one << R"({"status":"error","code":"tag_error","tagcode":"0F"})"_ba << found + "}";
    QTest::newRow("no valid answer")
        << one << R"({"status":"error","code":"read_failed"})"_ba << found + "}";
    QTest::newRow("gone") << one << R"({"status":"error","code":"tag_lost"})"_ba
                          << R"({"status":"error","code":"tag_lost","cmd":"select"})"_ba;
    QTest::newRow("several: the first")
        << R"([{"uid":"E0040108662F6FBC","dsfid":"A5"},{"uid":"E002500000000000","dsfid":"00"}])"_ba
        << info << found + R"(,"sysinfo":"0FBC6F2F66080104E0A5004F0301"})";
}

void TestReaderConnection::findsNfcVTags()
{
    QFETCH(QByteArray, tags);
    QFETCH(QByteArray, info);
    QFETCH(QByteArray, expected);
    feedNfcVReader();
    QSignalSpy finished(m_conn, &ReaderConnection::actionFinished);
    QVERIFY(m_conn->startAction(u"s"_s, u"Select"_s, json(R"({"cmd":"select"})")));
    const QList<QByteArray> sent = answerAll([&](const QJsonObject &cmd) {
        const QString name = cmd.value(u"cmd"_s).toString();
        if (name == u"select"_s)
            return json(R"({"status":"error","code":"no_tag","message":"No tag"})");
        return json(name == u"i15inv"_s ? R"({"status":"ok","tags":)" + tags + "}" : info);
    });
    // Noise: asked three times, a lost tag twice
    QCOMPARE(sent.size(), info.contains("read_failed") ? 5 : info.contains("tag_lost") ? 4 : 3);
    const auto request = [&](int i) {
        QJsonObject o = QJsonDocument::fromJson(sent.at(i)).object();
        o.remove(u"id"_s);
        return o;
    };
    QCOMPARE(request(0), json(R"({"cmd":"select","timeout":500})"));
    QCOMPARE(request(1), json(R"({"cmd":"i15inv","timeout":300})"));
    QCOMPARE(request(2), json(R"({"cmd":"i15xfer","uid":"E0040108662F6FBC","data":"2B"})"));
    QCOMPARE(finished.size(), 1);
    QCOMPARE(finished.first().at(0).toString(), u"s"_s);
    QCOMPARE(finished.first().at(1).toJsonObject(), json(expected));
    QVERIFY(!logContains(u"No tag"_s)); // only a turn of the search
    QCOMPARE(logContains(u"2 NFC-V tags are on the reader; using E0040108662F6FBC."_s), tags.contains("E00250"));
    QVERIFY(!m_conn->isBusy());
}

void TestReaderConnection::nfcVSearchInTurns()
{
    feedNfcVReader();
    QSignalSpy finished(m_conn, &ReaderConnection::actionFinished);
    const auto search = [&](const char *command) {
        finished.clear();
        QStringList names;
        QList<int> waits;
        m_conn->startAction(u"s"_s, u"Select"_s, json(command));
        while (finished.isEmpty() && names.size() < 100) {
            const QJsonObject cmd = QJsonDocument::fromJson(m_device->takeWritten()).object();
            names << cmd.value(u"cmd"_s).toString();
            waits << cmd.value(u"timeout"_s).toInt();
            QTest::qWait(waits.last()); // the reader waits that long
            m_device->feedReply(R"({"status":"error","code":"no_tag","message":"No tag"})");
        }
        for (int i = 0; i < names.size(); i++) {
            if (names.at(i) != (i % 2 ? u"i15inv"_s : u"select"_s))
                return QList<int>();
        }
        return waits;
    };
    // One turn each, never below 100 ms
    QCOMPARE(search(R"({"cmd":"select","timeout":100})"), (QList<int>{100, 100}));
    QCOMPARE(finished.first().at(1).toJsonObject().value(u"code"_s).toString(), u"no_tag"_s);
    QVERIFY(logContains(u"No tag on the reader."_s));
    const QList<int> waits = search(R"({"cmd":"select","timeout":1200})");
    QVERIFY(waits.size() == 4);
    QCOMPARE(waits.first(), 500);
    QCOMPARE(waits.at(1), 300);
    QVERIFY(waits.at(2) >= 100 && waits.at(2) <= 400);
    // ISO 14443-A tag: nothing else is asked
    finished.clear();
    m_conn->startAction(u"s"_s, u"Select"_s, json(R"({"cmd":"select"})"));
    QCOMPARE(answerAll([](const QJsonObject &) {
                 return json(R"({"status":"ok","uid":"11223344","type":"MIFARE_1K"})");
             }).size(), 1);
    QCOMPARE(finished.first().at(1).toJsonObject().value(u"uid"_s).toString(), u"11223344"_s);
    // Other errors end the search
    finished.clear();
    m_conn->startAction(u"s"_s, u"Select"_s, json(R"({"cmd":"select"})"));
    QCOMPARE(answerAll([](const QJsonObject &cmd) {
                 return cmd.value(u"cmd"_s) == u"select"_s
                            ? json(R"({"status":"error","code":"no_tag"})")
                            : json(R"({"status":"error","code":"internal"})");
             }).size(), 2);
    QCOMPARE(finished.first().at(1).toJsonObject().value(u"code"_s).toString(), u"internal"_s);
    // A chip without ISO 15693: one plain select
    feedNfcVReader(false);
    m_conn->startAction(u"s"_s, u"Select"_s, json(R"({"cmd":"select"})"));
    const QList<QByteArray> sent = answerAll([](const QJsonObject &) {
        return json(R"({"status":"error","code":"no_tag"})");
    });
    QCOMPARE(sent.size(), 1);
    QVERIFY(!sent.first().contains("timeout"));
}

void TestReaderConnection::nfcVExpectedUid()
{
    feedNfcVReader();
    QSignalSpy finished(m_conn, &ReaderConnection::actionFinished);
    const auto select = [&] {
        finished.clear();
        m_conn->startAction(u"s"_s, u"Select"_s, json(R"({"cmd":"select"})"));
        answerAll([&](const QJsonObject &cmd) {
            const QString name = cmd.value(u"cmd"_s).toString();
            return name == u"select"_s   ? json(R"({"status":"error","code":"no_tag"})")
                   : name == u"i15inv"_s ? json(R"({"status":"ok","tags":[{"uid":"E002500000000000","dsfid":"00"},)"
                                                R"({"uid":"E0040108662F6FBC","dsfid":"A5"}]})")
                                         : json(R"({"status":"error","code":"tag_error"})");
        });
        return finished.first().at(1).toJsonObject();
    };
    m_conn->setExpectedUid(u"E0040108662F6FBC"_s);
    QCOMPARE(select().value(u"uid"_s).toString(), u"E0040108662F6FBC"_s); // the second one
    QCOMPARE(select().value(u"uid"_s).toString(), u"E002500000000000"_s); // found once, then any
    m_conn->setExpectedUid(u"E0040108662F6F00"_s);
    const QJsonObject other = select();
    QCOMPARE(other.value(u"code"_s).toString(), u"tag_mismatch"_s);
    QCOMPARE(other.value(u"uid"_s).toString(), u"E002500000000000"_s);
    QVERIFY(logContains(u"Tag E002500000000000 is on the reader instead of tag E0040108662F6F00."_s));
}

void TestReaderConnection::nfcVBambuRead()
{
    feedNfcVReader();
    QSignalSpy finished(m_conn, &ReaderConnection::actionFinished);
    QVERIFY(m_conn->startAction(u"b"_s, u"Bambu"_s, json(R"({"cmd":"bamburead"})")));
    QCOMPARE(answerAll([](const QJsonObject &cmd) {
                 const QString name = cmd.value(u"cmd"_s).toString();
                 return name == u"select"_s   ? json(R"({"status":"error","code":"no_tag"})")
                        : name == u"i15inv"_s ? json(R"({"status":"ok","tags":[{"uid":"E0040108662F6FBC"}]})")
                                              : json(R"({"status":"error","code":"tag_error"})");
             }).size(), 3);
    const QJsonObject reply = finished.first().at(1).toJsonObject();
    QCOMPARE(reply.value(u"code"_s).toString(), u"wrong_tag"_s);
    QCOMPARE(reply.value(u"cmd"_s).toString(), u"bamburead"_s);
    QCOMPARE(reply.value(u"uid"_s).toString(), u"E0040108662F6FBC"_s);
}

void TestReaderConnection::tagWait()
{
    m_conn->attachDevice(m_device);
    feedReader();
    const auto sent = [this](const char *command) {
        m_conn->startAction(u"a"_s, u"Test"_s, json(command));
        const QJsonObject cmd = QJsonDocument::fromJson(m_device->takeWritten()).object();
        m_device->feedReply(R"({"status":"error","code":"no_tag"})");
        // Repeated once, with a short wait; never "select"
        if (cmd.value(u"cmd"_s) == u"select"_s && !m_device->takeWritten().isEmpty())
            return QJsonValue(u"searched again"_s);
        if (const QJsonObject again = QJsonDocument::fromJson(m_device->takeWritten()).object(); !again.isEmpty()) {
            if (again.value(u"cmd"_s) != cmd.value(u"cmd"_s) || again.value(u"timeout"_s).toInt() > 1000)
                return QJsonValue(u"other repetition"_s);
            m_device->feedReply(R"({"status":"error","code":"no_tag"})");
        }
        return cmd.value(u"timeout"_s);
    };
    QVERIFY(sent(R"({"cmd":"select"})").isUndefined());
    m_conn->setTagWait(2500);
    QCOMPARE(sent(R"({"cmd":"select"})").toInt(), 2500);
    QCOMPARE(sent(R"({"cmd":"bamburead"})").toInt(), 2500);
    QCOMPARE(sent(R"({"cmd":"select","timeout":300})").toInt(), 300);
    QVERIFY(sent(R"({"cmd":"mfcread","block":4,"count":1})").isUndefined());
    QVERIFY(sent(R"({"cmd":"ping"})").isUndefined());
}

QTEST_GUILESS_MAIN(TestReaderConnection)
#include "tst_readerconnection.moc"

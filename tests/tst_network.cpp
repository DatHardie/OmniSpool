#include "core/firmwareupdate.h"
#include "core/networklink.h"
#include "core/networkreader.h"
#include "core/readerconnection.h"
#include "core/readersearch.h"
#include "core/secretbackend.h"
#include "fakenetreader.h"

#include <QBuffer>
#include <QRandomGenerator>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

namespace {
const QString Name = u"omnispool-1a2b3c"_s, Port = u"wifi:omnispool-1a2b3c"_s;
const QByteArray Password = "test password";
const QByteArray Recorded = QByteArray::fromHex(
    "0077840000000001000000030a5f6f6d6e6973706f6f6c045f746370056c6f63616c00000c0001000011940013106f6d6e69"
    "73706f6f6c2d303030306230c00cc02d00210001000000780019000000001ef0106f6d6e6973706f6f6c2d303030306230c0"
    "1cc02d0010000100001194001e0470773d300870726f746f3d32320566773d3432096d63753d4553503332c0520001000100"
    "0000780004c0000207");
}

class TestNetwork : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void password();
    void ports_data();
    void ports();
    void remembers();
    void firstLine();
    void realAnswer();
    void answers_data();
    void answers();
    void brokenAnswers();
    void searchFinds();
    void searchAsksKnown();
    void searchFindsNothing();
    void connects_data();
    void connects();
    void movedReader();
    void otherReaderThere();
    void notReachable();
    void busyReader();
    void noReader();
    void closesWhileOpening();
    void readerLeaves();
    void remembersOverUsb();
    void remembersLateAddress();
    void forgetsWithoutNetwork();
    void unreadablePassword();
    void login();
    void wrongPassword();
    void keyIsKept();
    void savingIsTold();
    void passwordChanged();
    void unsafeLogin_data();
    void unsafeLogin();
    void hidesSecrets();
    void flashes_data();
    void flashes();
    void flashNotPossible();
    void flashNoRoom();
    void flashBrokenOff();
    void loads_data();
    void loads();
    void flashQuestion();
    void flashCancelledTooLate();

private:
    QTemporaryDir m_dir;
};

void TestNetwork::initTestCase()
{
    QVERIFY(m_dir.isValid());
    QCoreApplication::setOrganizationName(u"OmniSpoolTest"_s);
    QCoreApplication::setApplicationName(u"tst_network"_s);
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_dir.path());
}

void TestNetwork::init()
{
    QSettings().clear();
    ReaderSearch::setResponder(QHostAddress::LocalHost, 9); // nobody answers
}

void TestNetwork::password()
{
    using namespace osc::access;
    QVERIFY(!passwordError("").isEmpty());
    QVERIFY(!passwordError("1234567").isEmpty());
    QVERIFY(passwordError("12345678").isEmpty());
    QVERIFY(passwordError(std::string(63, 'x')).isEmpty());
    QVERIFY(!passwordError(std::string(64, 'x')).isEmpty());
    QVERIFY(passwordError("ääää").isEmpty()); // 8 bytes
    QCOMPARE(passwordError("äää").render(),
             std::string("The access password needs 8 to 63 bytes (umlauts count twice)."));
    QVERIFY(isSame("ab", "ab"));
    QVERIFY(!isSame("ab", "aB"));
    QVERIFY(!isSame("ab", "abc"));
    // HMAC-SHA256(32 x 0Bh, "OmniSpool login" 16 x 00h)
    QCOMPARE(corebridge::toQByteArray(proof(osc::Bytes(32, '\x0B'), osc::Bytes(16, '\0'), corebridge::hmacSha256)).toHex(),
             QByteArray("216ab17c39763d87bdf04d390eecffef951895301ce62c2b594a67123494636c"));
    Access access{osc::Bytes(16, 's'), osc::Bytes(32, 'k'), MinRounds};
    QVERIFY(access.isGood());
    access.rounds = MinRounds - 1;
    QVERIFY(!access.isGood());
    QVERIFY(!Access().isGood());
}

void TestNetwork::ports_data()
{
    QTest::addColumn<QString>("port");
    QTest::addColumn<QString>("name");
    QTest::addColumn<QString>("address");
    QTest::addColumn<int>("tcp");
    QTest::newRow("name") << Port << Name << QString() << 7920;
    QTest::newRow("address") << u"wifi:192.0.2.7"_s << QString() << u"192.0.2.7"_s << 7920;
    QTest::newRow("with port") << u"wifi:192.0.2.7:8000"_s << QString() << u"192.0.2.7"_s << 8000;
    QTest::newRow("bad port") << u"wifi:192.0.2.7:0"_s << QString() << QString() << 7920;
    QTest::newRow("letters as port") << u"wifi:192.0.2.7:x"_s << QString() << QString() << 7920;
    QTest::newRow("slash") << u"wifi:a/b"_s << QString() << QString() << 7920;
    QTest::newRow("empty") << u"wifi:"_s << QString() << QString() << 7920;
    QTest::newRow("too long") << u"wifi:"_s + QString(64, u'a') << QString() << QString() << 7920;
}

void TestNetwork::ports()
{
    QFETCH(QString, port);
    QVERIFY(NetworkReader::isPort(port));
    QVERIFY(!NetworkReader::isPort(u"/dev/ttyUSB0"_s));
    QVERIFY(!NetworkReader::isPort(u"COM3"_s));
    const NetworkReader reader = NetworkReader::fromPort(port);
    QTEST(reader.name, "name");
    QTEST(reader.address.toString(), "address");
    QTEST(int(reader.port), "tcp");
}

void TestNetwork::remembers()
{
    NetworkReader reader;
    reader.remember();
    reader.name = Name;
    reader.remember(); // no address
    reader.address = QHostAddress(u"2001:db8::1"_s);
    reader.remember();
    QVERIFY(NetworkReader::known().isEmpty());
    reader.address = QHostAddress(u"192.0.2.7"_s);
    reader.remember();
    QCOMPARE(NetworkReader::known().size(), 1);
    QCOMPARE(NetworkReader::fromPort(Port).address, reader.address);
    reader.port = 8000;
    reader.remember();
    QCOMPARE(NetworkReader::known().at(0).port, 8000);
    QSettings().setValue(u"network/readers/other"_s, u"nonsense"_s);
    QCOMPARE(NetworkReader::known().size(), 1);
    // Without a name nothing is forgotten
    NetworkReader().forget();
    QCOMPARE(NetworkReader::known().size(), 1);
    reader.forget();
    QVERIFY(NetworkReader::known().isEmpty());
    QVERIFY(QSettings().contains(u"network/readers/other"_s));
}

void TestNetwork::firstLine()
{
    const auto read = [](const QByteArray &sent, QByteArray *line) {
        QBuffer device;
        device.setData(sent);
        return device.open(QIODevice::ReadOnly) && NetworkReader::readFirstLine(&device, line);
    };
    QByteArray line;
    QVERIFY(!read({}, &line));
    QVERIFY(!read("{\"status\"", &line)); // the rest follows
    QVERIFY(!read(QByteArray(16383, 'x'), &line));
    QVERIFY(line.isEmpty());
    QVERIFY(read("one\r\ntwo\r\n", &line));
    QCOMPARE(line, "one"_ba);
    // Endless: no reader
    QVERIFY(read(QByteArray(20000, 'x'), &line));
    QVERIFY(!line.isEmpty() && line.size() <= 16384);
}

// ESP32, firmware 42, recorded; only the address differs
void TestNetwork::realAnswer()
{
    const QByteArray packet = Recorded;
    const QList<NetworkReader> found = ReaderSearch::parse(packet, QHostAddress(u"192.0.2.99"_s));
    QCOMPARE(found.size(), 1);
    QCOMPARE(found.at(0).name, u"omnispool-0000b0"_s);
    QCOMPARE(found.at(0).address.toString(), u"192.0.2.7"_s);
    QCOMPARE(found.at(0).port, 7920);
    QCOMPARE(found.at(0).mcu, u"ESP32"_s);
    QCOMPARE(found.at(0).firmware, 42);
    QCOMPARE(found.at(0).protocol, 22);
    QVERIFY(!found.at(0).isProtected);
    // As sent: one question for PTR _omnispool._tcp.local
    QCOMPARE(ReaderSearch::question(),
             QByteArray("\0\0\0\0\0\x01\0\0\0\0\0\0\x0A_omnispool\x04_tcp\x05local\0\0\x0C\0\x01", 39));
}

void TestNetwork::answers_data()
{
    QTest::addColumn<QByteArray>("packet");
    QTest::addColumn<int>("count");
    QTest::addColumn<QString>("address");
    DnsAnswer a;
    QTest::newRow("usual") << a.packet() << 1 << u"127.0.0.1"_s;
    QByteArray question = a.packet();
    question[2] = 0;
    QTest::newRow("no answer") << question << 0 << QString();
    a.address.clear();
    QTest::newRow("no address: the sender") << a.packet() << 1 << u"192.0.2.99"_s;
    a = {};
    a.ttl = 0;
    QTest::newRow("leaves") << a.packet() << 0 << QString();
    a = {};
    a.service = "_http";
    QTest::newRow("other service") << a.packet() << 0 << QString();
    a = {};
    a.srv = false;
    QTest::newRow("no port") << a.packet() << 0 << QString();
    a = {};
    a.port = 0;
    QTest::newRow("port 0") << a.packet() << 0 << QString();
    a = {};
    a.name = "my reader/x";
    QTest::newRow("strange name") << a.packet() << 0 << QString();
    // Before a usual answer: reading ends there
    a = {};
    QByteArray tooLong = a.packet();
    tooLong[7] = char(tooLong[7] + 1);
    tooLong.insert(12, a.record(DnsAnswer::labels((QByteArray(60, 'x') + '.').repeated(4) + QByteArray(60, 'x')), 16, "\0"));
    QTest::newRow("name too long") << tooLong << 0 << QString();
    tooLong = a.packet();
    tooLong[7] = char(tooLong[7] + 1);
    tooLong.insert(12, a.record(DnsAnswer::labels((QByteArray(60, 'x') + '.').repeated(3) + QByteArray(60, 'x')), 16, "\0"));
    QTest::newRow("long name") << tooLong << 1 << u"127.0.0.1"_s;
    QTest::newRow("empty") << QByteArray() << 0 << QString();
    QTest::newRow("header") << QByteArray("\0\0\x84\0\0\0\0\x05\0\0\0\0", 12) << 0 << QString();
    // Name that points at itself
    QTest::newRow("loop") << QByteArray("\0\0\x84\0\0\0\0\x01\0\0\0\0\xC0\x0C\0\x0C\0\x01\0\0\0\x78\0\x02\xC0\x0C", 26) << 0
                          << QString();
}

void TestNetwork::answers()
{
    QFETCH(QByteArray, packet);
    const QList<NetworkReader> found = ReaderSearch::parse(packet, QHostAddress(u"192.0.2.99"_s));
    QTEST(int(found.size()), "count");
    if (!found.isEmpty())
        QTEST(found.at(0).address.toString(), "address");
}

// Anyone in the network can send anything
void TestNetwork::brokenAnswers()
{
    const QByteArray good = Recorded, mine = DnsAnswer().packet();
    for (const QByteArray &packet : {good, mine}) {
        for (qsizetype size = 0; size < packet.size(); ++size)
            ReaderSearch::parse(packet.left(size), {});
        QRandomGenerator random(1);
        for (int i = 0; i < 20000; ++i) {
            QByteArray broken = packet;
            for (int n = random.bounded(1, 6); n > 0; --n)
                broken[random.bounded(broken.size())] = char(random.bounded(256));
            for (const NetworkReader &reader : ReaderSearch::parse(broken, {}))
                QVERIFY(NetworkReader::isName(reader.name));
        }
    }
}

void TestNetwork::searchFinds()
{
    FakeNetReader net;
    net.setPassword(Password);
    ReaderSearch search;
    QSignalSpy changed(&search, &ReaderSearch::changed), finished(&search, &ReaderSearch::finished);
    search.start();
    QVERIFY(search.isRunning());
    QTRY_COMPARE(search.found().size(), 1);
    QCOMPARE(search.found().at(0).name, Name);
    QCOMPARE(search.found().at(0).port, net.port());
    QVERIFY(search.found().at(0).isProtected);
    QCOMPARE(changed.count(), 2);
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, ReaderSearch::SearchMs + 1000);
    QVERIFY(!search.isRunning());
    QCOMPARE(net.questions, 3);
    QCOMPARE(search.found().size(), 1);
    QCOMPARE(net.clients, 0); // found, so not disturbed
    // Only readers somebody uses stay known
    QVERIFY(NetworkReader::known().isEmpty());
    search.start();
    QVERIFY(search.found().isEmpty());
    search.stop();
    QTest::qWait(200);
    QCOMPARE(finished.count(), 1);
}

// Behind a router
void TestNetwork::searchAsksKnown()
{
    FakeNetReader net;
    net.announces = false;
    QSettings().setValue(u"network/readers/omnispool-1a2b3c"_s, u"127.0.0.1:%1"_s.arg(net.port()));
    ReaderSearch search;
    search.start();
    QTRY_COMPARE(search.found().size(), 1);
    QCOMPARE(search.found().at(0).name, Name);
    QCOMPARE(search.found().at(0).mcu, u"ESP32"_s);
    QCOMPARE(search.found().at(0).firmware, 42);
    QVERIFY(!search.found().at(0).isProtected);
    QTRY_VERIFY(!net.hasClient()); // free again
    // Another reader got the address
    net.reader.name = u"omnispool-ffffff"_s;
    net.setPassword(Password);
    search.start();
    QTRY_COMPARE(search.found().size(), 1);
    QCOMPARE(search.found().at(0).name, u"omnispool-ffffff"_s);
    QVERIFY(search.found().at(0).isProtected);
    QVERIFY(NetworkReader::known().isEmpty());
}

void TestNetwork::searchFindsNothing()
{
    QSettings().setValue(u"network/readers/omnispool-1a2b3c"_s, u"127.0.0.1:9"_s);
    ReaderSearch search;
    QSignalSpy finished(&search, &ReaderSearch::finished);
    search.start();
    QVERIFY(finished.wait(ReaderSearch::SearchMs + 1000));
    QVERIFY(search.found().isEmpty());
    QCOMPARE(NetworkReader::known().size(), 1); // perhaps switched off
}

void TestNetwork::connects_data()
{
    QTest::addColumn<bool>("known");
    QTest::addColumn<bool>("byAddress");
    QTest::newRow("searched") << false << false;
    QTest::newRow("known") << true << false;
    QTest::newRow("address") << false << true;
}

void TestNetwork::connects()
{
    QFETCH(bool, known);
    QFETCH(bool, byAddress);
    FakeNetReader net;
    const QString address = u"127.0.0.1:%1"_s.arg(net.port());
    if (known)
        QSettings().setValue(u"network/readers/omnispool-1a2b3c"_s, address);
    ReaderConnection connection;
    QSignalSpy changed(&connection, &ReaderConnection::connectionChanged), failed(&connection, &ReaderConnection::openFailed);
    QVERIFY(connection.open(byAddress ? u"wifi:"_s + address : Port));
    QVERIFY(connection.isOpening());
    QVERIFY(!connection.isOpen());
    QTRY_VERIFY(connection.readerInfo().isValid() && !connection.isBusy());
    QVERIFY(connection.isOpen());
    QVERIFY(!connection.isOpening());
    QCOMPARE(changed.count(), 1);
    QCOMPARE(failed.count(), 0);
    QCOMPARE(net.questions > 0, !known && !byAddress);
    QCOMPARE(connection.readerInfo().firmware(), 42);
    QCOMPARE(NetworkReader::fromPort(Port).port, net.port());
    // As over USB
    QSignalSpy finished(&connection, &ReaderConnection::actionFinished);
    QVERIFY(connection.startAction(u"t"_s, u"t"_s, {{u"cmd"_s, u"select"_s}}));
    QTRY_COMPARE(finished.count(), 1);
    connection.close();
    QCOMPARE(changed.count(), 2);
    QTRY_VERIFY(!net.hasClient());
}

void TestNetwork::movedReader()
{
    FakeNetReader net;
    QSettings().setValue(u"network/readers/omnispool-1a2b3c"_s, u"127.0.0.1:9"_s);
    ReaderConnection connection;
    QVERIFY(connection.open(Port));
    QTRY_VERIFY(connection.isOpen());
    QCOMPARE(NetworkReader::fromPort(Port).port, net.port());
}

void TestNetwork::otherReaderThere()
{
    FakeNetReader net;
    net.reader.name = u"omnispool-ffffff"_s;
    QSettings().setValue(u"network/readers/omnispool-1a2b3c"_s, u"127.0.0.1:%1"_s.arg(net.port()));
    ReaderConnection connection;
    QSignalSpy failed(&connection, &ReaderConnection::openFailed);
    QVERIFY(connection.open(Port));
    QVERIFY(failed.wait(ReaderSearch::SearchMs + 2000));
    QVERIFY(failed.at(0).at(0).toString().startsWith(u"omnispool-1a2b3c was not found in the network."_s));
    QVERIFY(!connection.isOpen());
    QVERIFY(!connection.isOpening());
    QVERIFY(NetworkReader::known().isEmpty());
}

void TestNetwork::notReachable()
{
    ReaderConnection connection;
    QSignalSpy failed(&connection, &ReaderConnection::openFailed);
    QVERIFY(connection.open(u"wifi:127.0.0.1:9"_s));
    QTRY_COMPARE(failed.count(), 1);
    QVERIFY(failed.at(0).at(0).toString().startsWith(u"Could not connect to 127.0.0.1:"_s));
    QVERIFY(connection.open(u"wifi:a/b"_s));
    QCOMPARE(failed.count(), 2);
}

void TestNetwork::busyReader()
{
    FakeNetReader net;
    net.busy = true;
    ReaderConnection connection;
    QSignalSpy failed(&connection, &ReaderConnection::openFailed);
    QVERIFY(connection.open(Port));
    QTRY_COMPARE(failed.count(), 1);
    QVERIFY2(!failed.at(0).at(0).toString().isEmpty(), qPrintable(failed.at(0).at(0).toString()));
}

// Something else listens there
void TestNetwork::noReader()
{
    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost));
    connect(&server, &QTcpServer::newConnection, &server, [&server] {
        server.nextPendingConnection()->write("HTTP/1.1 400 Bad Request\r\n\r\n");
    });
    ReaderConnection connection;
    QSignalSpy failed(&connection, &ReaderConnection::openFailed);
    QVERIFY(connection.open(u"wifi:127.0.0.1:%1"_s.arg(server.serverPort())));
    QTRY_COMPARE(failed.count(), 1);
    QCOMPARE(failed.at(0).at(0).toString(), u"Could not connect to 127.0.0.1: no OmniSpool reader"_s);
}

void TestNetwork::closesWhileOpening()
{
    FakeNetReader net;
    net.mute = true;
    ReaderConnection connection;
    QSignalSpy changed(&connection, &ReaderConnection::connectionChanged), failed(&connection, &ReaderConnection::openFailed);
    QVERIFY(connection.open(Port));
    QTRY_VERIFY(net.hasClient());
    connection.close();
    QVERIFY(!connection.isOpening());
    QTRY_VERIFY(!net.hasClient());
    QCOMPARE(changed.count(), 0);
    QCOMPARE(failed.count(), 0);
}

void TestNetwork::readerLeaves()
{
    FakeNetReader net;
    ReaderConnection connection;
    QStringList log;
    connect(&connection, &ReaderConnection::logMessage, this, [&log](const QString &text) { log << text; });
    QVERIFY(connection.open(Port));
    QTRY_VERIFY(connection.readerInfo().isValid() && !connection.isBusy());
    net.reader.mute = true;
    QVERIFY(connection.startAction(u"t"_s, u"t"_s, {{u"cmd"_s, u"select"_s}}));
    net.drop();
    QTRY_VERIFY(!connection.isOpen());
    QVERIFY(!connection.isBusy());
    QVERIFY(!connection.readerInfo().isValid());
    QVERIFY(log.last().startsWith(u"Reader disconnected:"_s));
    QVERIFY(connection.isLossTold());
    // The next connection ends on request
    QVERIFY(connection.open(Port));
    QTRY_VERIFY(connection.isOpen());
    QVERIFY(!connection.isLossTold());
    connection.close();
    QVERIFY(!connection.isLossTold());
}

// The way to a reader no search reaches
void TestNetwork::remembersOverUsb()
{
    FakeFwReader reader;
    reader.name = Name;
    ReaderDevice device(&reader);
    ReaderConnection connection;
    connection.attachDevice(&device);
    connection.scheduleGreeting(0);
    QTRY_VERIFY(connection.readerInfo().isValid());
    QCOMPARE(NetworkReader::fromPort(Port).address.toString(), u"192.0.2.7"_s);
}

// A reader joins its network only after "ready"
void TestNetwork::remembersLateAddress()
{
    FakeFwReader reader;
    reader.name = Name;
    reader.wifi = true;
    reader.joined = false;
    ReaderDevice device(&reader);
    ReaderConnection connection;
    connection.attachDevice(&device);
    connection.scheduleGreeting(0);
    QTRY_VERIFY(connection.readerInfo().isValid());
    QVERIFY(NetworkReader::known().isEmpty());
    // Not into a raw command: another line withdraws
    QTRY_VERIFY(!connection.isTaskRunning());
    QVERIFY(connection.sendRaw(R"({"cmd":"select"})"));
    QTest::qWait(11000);
    QVERIFY(NetworkReader::known().isEmpty());
    connection.scheduleGreeting(0);
    QTRY_COMPARE_WITH_TIMEOUT(NetworkReader::known().size(), 1, 12000);
    QCOMPARE(NetworkReader::fromPort(Port).address.toString(), u"192.0.2.7"_s);
}

void TestNetwork::forgetsWithoutNetwork()
{
    ReaderConnection connection;
    const QString key = u"network/readers/omnispool-1a2b3c"_s;
    const auto told = [&](const QJsonObject &message) {
        QSettings().setValue(key, u"192.0.2.7"_s);
        connection.rememberNetwork(message);
        return QSettings().value(key).toString();
    };
    QCOMPARE(told({{u"name"_s, Name}, {u"ssid"_s, QString()}}), QString());
    QCOMPARE(told({{u"name"_s, Name}, {u"ssid"_s, u"Home"_s}, {u"address"_s, u"192.0.2.8"_s}}), u"192.0.2.8"_s);
    // Not there now, as "ready" before it joins
    QCOMPARE(told({{u"name"_s, Name}, {u"ssid"_s, u"Home"_s}}), u"192.0.2.7"_s);
    QCOMPARE(told({{u"name"_s, Name}}), u"192.0.2.7"_s);
    QCOMPARE(told({{u"ssid"_s, QString()}}), u"192.0.2.7"_s);
}

void TestNetwork::unreadablePassword()
{
    FakeNetReader net;
    net.unreadable = true;
    ReaderConnection connection;
    QSignalSpy failed(&connection, &ReaderConnection::openFailed);
    QVERIFY(connection.open(Port));
    QTRY_COMPARE(failed.count(), 1);
    QCOMPARE(failed.at(0).at(0).toString(),
             u"The access password saved on omnispool-1a2b3c cannot be read. Set it again over USB."_s);
}

void TestNetwork::login()
{
    FakeNetReader net;
    net.setPassword(Password);
    ReaderConnection connection;
    QSignalSpy needed(connection.network(), &NetworkLink::passwordNeeded);
    QVERIFY(connection.open(Port));
    QTRY_COMPARE(needed.count(), 1);
    QCOMPARE(needed.at(0).at(0).toString(), Name);
    QVERIFY(!needed.at(0).at(1).toBool());
    QVERIFY(!connection.isOpening());
    QTRY_VERIFY(!net.hasClient()); // free while somebody types
    connection.network()->usePassword(QString::fromLatin1(Password));
    QVERIFY(connection.isOpening());
    QTRY_VERIFY(connection.readerInfo().isValid());
    QCOMPARE(net.logins, 1);
    // The next time without a question
    connection.close();
    QTRY_VERIFY(!net.hasClient());
    QVERIFY(connection.open(Port));
    QTRY_VERIFY(connection.readerInfo().isValid());
    QCOMPARE(needed.count(), 1);
}

void TestNetwork::wrongPassword()
{
    FakeNetReader net;
    net.setPassword(Password);
    ReaderConnection connection;
    QSignalSpy needed(connection.network(), &NetworkLink::passwordNeeded);
    QVERIFY(connection.open(Port));
    QTRY_COMPARE(needed.count(), 1);
    connection.network()->usePassword(u"another one"_s);
    QTRY_COMPARE(needed.count(), 2);
    QVERIFY(needed.at(1).at(1).toBool());
    QVERIFY(!connection.isOpen());
    connection.network()->usePassword(QString::fromLatin1(Password));
    QTRY_VERIFY(connection.isOpen());
}

namespace {
// Outlives the connection, as the keychain
struct SharedSecrets : MemorySecretBackend
{
    static QHash<QString, QByteArray> data;
    static int writes;
    void read(const QString &key, Done done) override
    {
        QTimer::singleShot(10, qApp, [key, done] { done(data.contains(key), data.value(key), {}); });
    }
    void write(const QString &key, const QByteArray &value, Done done) override
    {
        ++writes;
        data.insert(key, value);
        done(true, {}, {});
    }
};
QHash<QString, QByteArray> SharedSecrets::data;
int SharedSecrets::writes = 0;
}

void TestNetwork::keyIsKept()
{
    SharedSecrets::data.clear();
    SharedSecrets::writes = 0;
    FakeNetReader net;
    net.setPassword(Password);
    for (int i = 0; i < 2; ++i) {
        ReaderConnection connection;
        connection.network()->setSecrets(std::make_unique<SharedSecrets>());
        QSignalSpy needed(connection.network(), &NetworkLink::passwordNeeded);
        QVERIFY(connection.open(Port));
        QTRY_VERIFY(connection.isOpen() || needed.count() == 1);
        QCOMPARE(needed.count(), i == 0 ? 1 : 0);
        if (i == 0)
            connection.network()->usePassword(QString::fromLatin1(Password));
        QTRY_VERIFY(connection.isOpen());
        connection.close();
        QTRY_VERIFY(!net.hasClient());
    }
    QCOMPARE(SharedSecrets::writes, 1); // not what came from there
    // Salt and key, never the password
    QCOMPARE(SharedSecrets::data.keys(), QStringList{u"reader-access/omnispool-1a2b3c"_s});
    const QByteArray kept = SharedSecrets::data.value(u"reader-access/omnispool-1a2b3c"_s);
    QCOMPARE(kept.size(), 48);
    QVERIFY(!kept.contains(Password));
}

void TestNetwork::savingIsTold()
{
    struct Late : MemorySecretBackend
    {
        QList<Done> *waiting;
        explicit Late(QList<Done> *list) : waiting(list) {}
        void write(const QString &, const QByteArray &, Done done) override { *waiting << done; }
        void remove(const QString &, Done done) override { *waiting << done; }
    };
    QList<SecretBackend::Done> waiting;
    auto link = std::make_unique<NetworkLink>();
    link->setSecrets(std::make_unique<Late>(&waiting));
    link->keepAccess(Name, {});
    QVERIFY(!link->isSaving());
    link->keepAccess(Name, {osc::Bytes(16, 's'), osc::Bytes(32, 'k'), osc::access::MinRounds});
    link->forgetAccess(Name);
    QCOMPARE(waiting.size(), 2);
    waiting.at(0)(true, {}, {});
    QVERIFY(link->isSaving());
    waiting.at(1)(false, {}, u"locked"_s);
    QVERIFY(!link->isSaving());
    link->forgetAccess(Name);
    link.reset();
    waiting.at(2)(true, {}, {}); // comes too late
}

void TestNetwork::passwordChanged()
{
    FakeNetReader net;
    net.setPassword(Password);
    ReaderConnection connection;
    QSignalSpy needed(connection.network(), &NetworkLink::passwordNeeded);
    QVERIFY(connection.open(Port));
    QTRY_COMPARE(needed.count(), 1);
    connection.network()->usePassword(QString::fromLatin1(Password));
    QTRY_VERIFY(connection.isOpen());
    connection.close();
    QTRY_VERIFY(!net.hasClient());
    net.setPassword("a new password", osc::access::MinRounds, 't');
    QVERIFY(connection.open(Port));
    QTRY_COMPARE(needed.count(), 2);
    QVERIFY(!needed.at(1).at(1).toBool());
    connection.network()->usePassword(u"a new password"_s);
    QTRY_VERIFY(connection.isOpen());
}

void TestNetwork::unsafeLogin_data()
{
    QTest::addColumn<int>("rounds");
    QTest::newRow("few") << 1000;
    QTest::newRow("none") << 0;
    QTest::newRow("too many") << 50000000;
}

// Would tell a false reader about the password
void TestNetwork::unsafeLogin()
{
    QFETCH(int, rounds);
    FakeNetReader net;
    net.setPassword(Password, 1000);
    net.access.rounds = quint32(rounds);
    ReaderConnection connection;
    QSignalSpy needed(connection.network(), &NetworkLink::passwordNeeded), failed(&connection, &ReaderConnection::openFailed);
    QVERIFY(connection.open(Port));
    QTRY_COMPARE(failed.count(), 1);
    QCOMPARE(needed.count(), 0);
    QCOMPARE(net.logins, 0);
}

void TestNetwork::hidesSecrets()
{
    QCOMPARE(ReaderConnection::shownLine(R"({"cmd":"login","proof":"00ff"})"), QByteArray(R"({"cmd":"login","proof":"***"})"));
    const QByteArray line = ReaderConnection::shownLine(R"({"cmd":"wifipwd","key":"00ff","rounds":600000,"salt":"11"})");
    QVERIFY(line.contains(R"("key":"***")") && line.contains(R"("salt":"11")"));
}

void TestNetwork::flashes_data()
{
    QTest::addColumn<int>("fw");      // of the file, 0: own file
    QTest::addColumn<int>("runs");    // afterwards
    QTest::addColumn<bool>("replyLost");
    QTest::addColumn<QString>("text");
    QTest::newRow("shipped") << 43 << 43 << false << u"OK: the reader runs the new firmware v43."_s;
    QTest::newRow("own file") << 0 << 42 << false << u"The reader restarted with firmware v42."_s;
    QTest::newRow("last reply lost") << 43 << 43 << true << u"OK: the reader runs the new firmware v43."_s;
    QTest::newRow("last reply lost, same version") << 42 << 42 << true << u"The reader reports firmware v42 as before."_s;
}

void TestNetwork::flashes()
{
    QFETCH(int, fw);
    QFETCH(int, runs);
    QFETCH(bool, replyLost);
    FakeNetReader net;
    net.reader.nextFw = runs;
    const QByteArray app = fakeApp(30000);
    if (replyLost)
        net.reader.replyLost = {int((app.size() + 2047) / 2048)};
    ReaderConnection connection;
    QStringList log;
    connect(&connection, &ReaderConnection::logMessage, this, [&log](const QString &text) { log << text; });
    QVERIFY(connection.open(Port));
    QTRY_VERIFY(connection.readerInfo().isValid() && !connection.isTaskRunning());
    QFile file(m_dir.filePath(u"fw.bin"_s));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(fakeImage(app));
    file.close();
    FirmwareUpdate update(&connection, nullptr);
    connect(&update, &FirmwareUpdate::logMessage, this, [&log](const QString &text) { log << text; });
    QSignalSpy finished(&update, &FirmwareUpdate::finished);
    QVERIFY(update.canStart(u"esp32"_s, Port));
    QVERIFY(update.start({u"esp32"_s, u"ESP32"_s, Port, {file.fileName(), fw, SP_PROTOCOL_VERSION}, true}));
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 30000);
    QVERIFY2(finished.at(0).at(0).toBool(), qPrintable(log.join(u'\n')));
    QCOMPARE(net.reader.written, app);
    QCOMPARE(update.result().readerFw, runs);
    QCOMPARE(update.result().code, QString());
    QCOMPARE(update.result().port, Port);
    QVERIFY(update.result().reopened);
    QVERIFY(connection.isOpen());
    QFETCH(QString, text);
    QVERIFY2(log.join(u'\n').contains(text), qPrintable(log.join(u'\n')));
}

void TestNetwork::flashNotPossible()
{
    FakeNetReader net;
    net.reader.updates = false;
    ReaderConnection connection;
    FirmwareUpdate update(&connection, nullptr);
    QVERIFY(!update.canStart(u"esp32"_s, Port));
    QCOMPARE(update.result().code, u"not_connected"_s);
    QVERIFY(connection.open(Port));
    QTRY_VERIFY(connection.readerInfo().isValid() && !connection.isTaskRunning());
    QVERIFY(!update.start({u"esp32"_s, u"ESP32"_s, Port, {u"x.bin"_s, 43, SP_PROTOCOL_VERSION}, true}));
    QCOMPARE(update.result().code, u"not_supported"_s);
    QVERIFY(connection.isOpen());
}

// Wi-Fi cannot reach the boot loader
void TestNetwork::flashNoRoom()
{
    FakeNetReader net;
    net.reader.room = 1000;
    ReaderConnection connection;
    QVERIFY(connection.open(Port));
    QTRY_VERIFY(connection.readerInfo().isValid() && !connection.isTaskRunning());
    QFile file(m_dir.filePath(u"fw.bin"_s));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(fakeImage(fakeApp(3000)));
    file.close();
    FirmwareUpdate update(&connection, nullptr);
    QSignalSpy finished(&update, &FirmwareUpdate::finished);
    QVERIFY(update.start({u"esp32"_s, u"ESP32"_s, Port, {file.fileName(), 43, SP_PROTOCOL_VERSION}, true}));
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 30000);
    QCOMPARE(update.result().code, u"flash_failed"_s);
    QCOMPARE(update.result().message, u"Flashing failed: The board has no room for a second firmware.\n"
                                      "The reader keeps its firmware.\nFlash it over USB instead."_s);
}

void TestNetwork::flashBrokenOff()
{
    FakeNetReader net;
    ReaderConnection connection;
    QVERIFY(connection.open(Port));
    QTRY_VERIFY(connection.readerInfo().isValid() && !connection.isTaskRunning());
    QFile file(m_dir.filePath(u"fw.bin"_s));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(fakeImage(fakeApp(100000)));
    file.close();
    FirmwareUpdate update(&connection, nullptr);
    QSignalSpy finished(&update, &FirmwareUpdate::finished);
    connect(&update, &FirmwareUpdate::progress, this, [&net](int percent) {
        if (percent > 30)
            net.drop();
    });
    QVERIFY(update.start({u"esp32"_s, u"ESP32"_s, Port, {file.fileName(), 43, SP_PROTOCOL_VERSION}, true}));
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 10000);
    QVERIFY(!finished.at(0).at(0).toBool());
    QCOMPARE(update.result().code, u"flash_failed"_s);
    QVERIFY(update.result().message.contains(u"The reader keeps its firmware."_s));
    QVERIFY(net.reader.written.isEmpty());
}

void TestNetwork::loads_data()
{
    QTest::addColumn<int>("runs"); // afterwards
    QTest::addColumn<bool>("replyLost");
    QTest::addColumn<bool>("returns");
    QTest::addColumn<QString>("code");
    QTest::addColumn<QString>("text");
    QTest::newRow("installed") << 43 << false << true << QString() << u"OK: the reader runs the new firmware v43."_s;
    QTest::newRow("reply lost") << 43 << true << true << QString() << u"OK: the reader runs the new firmware v43."_s;
    QTest::newRow("reply lost, old firmware")
        << 42 << true << true << u"no_answer"_s << u"The connection to the reader was lost. The reader keeps its firmware."_s;
    QTest::newRow("reply lost, away") << 43 << true << false << u"no_answer"_s
                                      << u"The connection to the reader was lost. It is not known whether it has the new firmware."_s;
}

// The release from the internet, asked without cable
void TestNetwork::loads()
{
    QFETCH(int, runs);
    QFETCH(bool, replyLost);
    QFETCH(bool, returns);
    QFETCH(QString, code);
    FakeNetReader net;
    net.reader.nextFw = runs;
    net.reader.loadReplyLost = replyLost;
    net.returns = returns;
    ReaderConnection connection;
    QVERIFY(connection.open(Port));
    QTRY_VERIFY(connection.readerInfo().isValid() && !connection.isTaskRunning());
    FirmwareUpdate update(&connection, nullptr);
    QStringList log;
    connect(&update, &FirmwareUpdate::logMessage, this, [&log](const QString &text) { log << text; });
    QSignalSpy finished(&update, &FirmwareUpdate::finished);
    FirmwareUpdate::Request request{u"esp32"_s, u"ESP32"_s, Port, {QString(), 43, 0}, true};
    request.overWifi = true;
    QVERIFY(update.start(request));
    if (!returns) {
        QTRY_VERIFY(!connection.isOpen());
        QTest::qWait(1500);
        QCOMPARE(finished.count(), 0); // it may still come
        update.cancel();
        QCOMPARE(finished.count(), 1);
        // A later connection is no answer to it
        net.reader.fw = 43;
        net.listen();
        QVERIFY(connection.open(Port));
        QTRY_VERIFY(connection.readerInfo().isValid());
        QTest::qWait(3500);
        QCOMPARE(finished.count(), 1);
        QVERIFY(!connection.isTaskRunning());
        connection.close();
    }
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 30000);
    QCOMPARE(finished.at(0).at(0).toBool(), code.isEmpty());
    QCOMPARE(update.result().code, code);
    QFETCH(QString, text);
    const QString told = log.join(u'\n') + u'\n' + update.result().message;
    QVERIFY2(told.contains(text), qPrintable(told));
    QCOMPARE(connection.isOpen(), returns);
    QVERIFY(!connection.isOpening());
}

// No advice to unplug: it may still copy
void TestNetwork::flashCancelledTooLate()
{
    FakeNetReader net;
    net.returns = false;
    ReaderConnection connection;
    QVERIFY(connection.open(Port));
    QTRY_VERIFY(connection.readerInfo().isValid() && !connection.isTaskRunning());
    FirmwareUpdate update(&connection, nullptr);
    QStringList log;
    connect(&update, &FirmwareUpdate::logMessage, this, [&log](const QString &text) { log << text; });
    QSignalSpy finished(&update, &FirmwareUpdate::finished);
    FirmwareUpdate::Request request{u"esp32"_s, u"ESP32"_s, Port, {QString(), 43, 0}, true};
    request.overWifi = true;
    QVERIFY(update.start(request));
    QTRY_VERIFY(!connection.isOpen());
    QCOMPARE(finished.count(), 0);
    update.cancel();
    QCOMPARE(finished.count(), 1);
    QVERIFY(finished.at(0).at(0).toBool());
    QVERIFY2(log.last().contains(u"Do not unplug it now"_s), qPrintable(log.join(u'\n')));
}

void TestNetwork::flashQuestion()
{
    const QString text = FirmwareUpdate::question({u"esp32"_s, u"ESP32"_s, Port, {u"fw.bin"_s, 43, SP_PROTOCOL_VERSION}, true});
    QVERIFY2(text.contains(u"ESP32 on omnispool-1a2b3c?"_s), qPrintable(text));
}

QTEST_GUILESS_MAIN(TestNetwork)
#include "tst_network.moc"

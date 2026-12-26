#include "core/firmwareupdate.h"
#include "core/networklink.h"
#include "core/processtracker.h"
#include "core/readerconnection.h"
#include "core/readerwifi.h"
#include "fakefwreader.h"
#include "ui/readerpanel.h"
#include "ui/wifidialog.h"

#include <OscOnline.h>

#include <QApplication>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPointer>
#include <QPushButton>
#include <QPasswordDigestor>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

class TestReaderWifi : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void fakeRefusesAsFirmware_data();
    void fakeRefusesAsFirmware();
    void joinInTheNetwork();
    void support_data();
    void support();
    void joinRefusal_data();
    void joinRefusal();
    void entry_data();
    void entry();
    void network();
    void accessPassword();
    void accessDisconnected();
    void accessCancelled();
    void failures_data();
    void failures();
    void busy();
    void cancels();
    void connectionLost();
    void restartEndsIt_data();
    void restartEndsIt();
    void hidesPassword();
    void progressKeepsWaiting();
    void installs_data();
    void installs();
    void installFails_data();
    void installFails();
    void installCancelled();
    void installConnectionLost();
    void installReset_data();
    void installReset();
    void panelAfterInstall();
    void notSupported();
    void question();
    void dialogJoins();
    void dialogProtects();
    void dialogOfScreen();
    void dialogInstalls();
    void dialogAfterFailure();
    void dialogClosesWhileAsking();
    void dialogStops();

private:
    void connectReader();
    FirmwareUpdate::Request request(int fw = 43) const;

    QTemporaryDir m_settings;
    std::unique_ptr<FakeFwReader> m_reader;
    std::unique_ptr<ReaderDevice> m_device;
    std::unique_ptr<ReaderConnection> m_connection;
    QStringList m_log;
};

// Readers are remembered in the settings
void TestReaderWifi::initTestCase()
{
    QVERIFY(m_settings.isValid());
    QCoreApplication::setOrganizationName(u"OmniSpoolTest"_s);
    QCoreApplication::setApplicationName(u"tst_readerwifi"_s);
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settings.path());
}

void TestReaderWifi::init()
{
    m_log.clear();
    m_reader = std::make_unique<FakeFwReader>();
    m_reader->wifi = true;
    m_device = std::make_unique<ReaderDevice>(m_reader.get());
    m_connection = std::make_unique<ReaderConnection>();
    connect(m_connection.get(), &ReaderConnection::logMessage, this, [this](const QString &text) { m_log << text; });
}

void TestReaderWifi::cleanup()
{
    m_connection.reset();
    m_device.reset();
    m_reader.reset();
}

void TestReaderWifi::connectReader()
{
    m_connection->attachDevice(m_device.get());
    m_connection->scheduleGreeting(0);
    QTRY_VERIFY(m_connection->readerInfo().isValid() && !m_connection->isTaskRunning());
    m_log.clear();
}

// Of the question before an update
static void answer(QWidget *dialog, bool yes)
{
    auto *box = dialog->findChild<QMessageBox *>();
    QVERIFY(box);
    for (QAbstractButton *b : box->buttons()) {
        if ((box->buttonRole(b) == QMessageBox::AcceptRole) == yes)
            b->click();
    }
    QTRY_VERIFY(!dialog->findChild<QMessageBox *>());
}

FirmwareUpdate::Request TestReaderWifi::request(int fw) const
{
    FirmwareUpdate::Request r;
    r.mcu = u"esp32"_s;
    r.mcuName = u"ESP32"_s;
    r.firmware.fw = fw;
    r.confirmed = r.overWifi = true;
    return r;
}

void TestReaderWifi::fakeRefusesAsFirmware_data()
{
    QTest::addColumn<bool>("wireless");
    QTest::addColumn<bool>("screen");
    QTest::addColumn<QByteArrayList>("lines");
    QTest::addColumn<QString>("code"); // of the last reply; empty: ok
    const QByteArray join = R"({"cmd":"wifiset","ssid":"Home"})", protect = R"({"cmd":"wifipwd"})";
    const QString unknown = u"unknown_command"_s, usbOnly = u"not_supported"_s, invalid = u"invalid_argument"_s;
    QTest::newRow("unknown") << false << false << QByteArrayList{R"({"cmd":"nonsense"})"} << unknown;
    QTest::newRow("join over USB") << false << false << QByteArrayList{join} << QString();
    QTest::newRow("join in the network") << true << false << QByteArrayList{join} << usbOnly;
    QTest::newRow("join, network on the screen") << false << true << QByteArrayList{join} << unknown;
    QTest::newRow("protect over USB") << false << false << QByteArrayList{protect} << QString();
    QTest::newRow("protect in the network") << true << false << QByteArrayList{protect} << usbOnly;
    QTest::newRow("check, other version") << false << false << QByteArrayList{R"({"cmd":"fwcheck","fw":42})"} << QString();
    QTest::newRow("load, other version")
        << false << false << QByteArrayList{R"({"cmd":"fwload","fw":42})"} << u"update_refused"_s;
    const auto md5 = [](const QByteArray &data) { return QCryptographicHash::hash(data, QCryptographicHash::Md5).toHex(); };
    const auto start = [](const QByteArray &sum, const QByteArray &more = {}) {
        return QByteArray(R"({"cmd":"fwupdate","size":4,"md5":")" + sum + '"' + more + '}');
    };
    const auto block = [&md5](const QByteArray &data) {
        return QByteArray(R"({"cmd":"fwupdate","offset":0,"data":")" + data.toHex() + R"(","md5":")" + md5(data) + R"("})");
    };
    const QByteArray good = start(md5("1234"));
    QTest::newRow("start") << false << false << QByteArrayList{good} << QString();
    QTest::newRow("short md5") << false << false << QByteArrayList{start("00ff")} << invalid;
    QTest::newRow("md5 no hex") << false << false << QByteArrayList{start(QByteArray(32, 'x'))} << invalid;
    QTest::newRow("fastest") << false << false << QByteArrayList{start(md5("1234"), R"(,"baud":921600)")} << QString();
    QTest::newRow("too fast") << false << false << QByteArrayList{start(md5("1234"), R"(,"baud":921601)")} << invalid;
    QTest::newRow("too slow") << false << false << QByteArrayList{start(md5("1234"), R"(,"baud":9600)")} << invalid;
    QTest::newRow("block") << false << false << QByteArrayList{good, block("123")} << QString();
    QTest::newRow("empty block") << false << false << QByteArrayList{good, block("")} << invalid;
    const QByteArray sum = R"("md5":")" + md5("123") + '"', data = R"({"cmd":"fwupdate","data":"313233")";
    const QString missing = u"missing_argument"_s;
    QTest::newRow("block without offset") << false << false << QByteArrayList{good, data + ',' + sum + '}'} << missing;
    QTest::newRow("offset null") << false << false << QByteArrayList{good, data + R"(,"offset":null,)" + sum + '}'} << missing;
    QTest::newRow("offset as text") << false << false << QByteArrayList{good, data + R"(,"offset":"0",)" + sum + '}'} << invalid;
    QTest::newRow("offset with fraction") << false << false << QByteArrayList{good, data + R"(,"offset":0.5,)" + sum + '}'} << invalid;
    QTest::newRow("block without md5") << false << false << QByteArrayList{good, data + R"(,"offset":0})"} << missing;
    QTest::newRow("block beyond the end") << false << false << QByteArrayList{good, block("12345")} << invalid;
}

// Else tests miss what OmniSpool.ino refuses
void TestReaderWifi::fakeRefusesAsFirmware()
{
    QFETCH(bool, wireless);
    QFETCH(bool, screen);
    QFETCH(QByteArrayList, lines);
    FakeFwReader reader;
    reader.wifi = true;
    reader.name = u"omnispool-1a2b3c"_s;
    reader.wireless = wireless;
    reader.screen = screen;
    QJsonObject reply;
    reader.send = [&reply](const QByteArray &line) { reply = QJsonDocument::fromJson(line).object(); };
    for (const QByteArray &line : lines) {
        reply = {};
        reader.take(line);
    }
    QFETCH(QString, code);
    QCOMPARE(reply.value(u"status"_s).toString(), code.isEmpty() ? u"ok"_s : u"error"_s);
    QCOMPARE(reply.value(u"code"_s).toString(), code);
}

// The network is chosen over USB only
void TestReaderWifi::joinInTheNetwork()
{
    m_reader->name = u"omnispool-1a2b3c"_s;
    m_reader->wireless = true;
    connectReader();
    QVERIFY(!ReaderWifi::canJoin(m_connection->readerInfo()));
    ReaderWifi wifi(m_connection.get());
    QSignalSpy failed(&wifi, &ReaderWifi::failed);
    QVERIFY(wifi.join(u"Home"_s, u"geheim123"_s));
    QTRY_COMPARE(failed.size(), 1);
    QCOMPARE(failed.first().first().toString(), u"not_supported"_s);
    QVERIFY(m_reader->ssid.isEmpty());
}

void TestReaderWifi::support_data()
{
    QTest::addColumn<QStringList>("commands");
    QTest::addColumn<bool>("shown");
    QTest::addColumn<bool>("joins");
    QTest::addColumn<bool>("protects");
    QTest::addColumn<bool>("loads");
    const QStringList load{u"fwcheck"_s, u"fwload"_s};
    QTest::newRow("over USB") << QStringList{u"wifiget"_s, u"wifiset"_s, u"wifipwd"_s} + load << true << true << true << true;
    QTest::newRow("in the network") << QStringList{u"wifiget"_s} + load << true << false << false << true;
    QTest::newRow("screen") << QStringList{u"wifiget"_s, u"wifipwd"_s} << true << false << true << false;
    QTest::newRow("none") << QStringList{u"fwupdate"_s} << false << false << false << false;
}

void TestReaderWifi::joinRefusal_data()
{
    QTest::addColumn<QStringList>("commands");
    QTest::addColumn<QString>("board");
    QTest::addColumn<QString>("port");
    QTest::addColumn<QString>("text");
    const QString net = NetworkReader::portOf(u"omnispool-1a2b3c"_s);
    const QString choose = u"Choose the network in the settings of the reader."_s;
    const QString display = u"esp32s3_lcdwiki_es3c40p"_s;
    QTest::newRow("USB, network on the screen") << QStringList{u"wifiget"_s, u"wifipwd"_s} << QString() << u"/dev/ttyUSB0"_s << choose;
    QTest::newRow("USB, display board") << QStringList{u"fwupdate"_s} << display << u"COM3"_s << choose;
    QTest::newRow("USB, no Wi-Fi") << QStringList{u"fwupdate"_s} << QString() << u"/dev/ttyUSB0"_s
                                   << u"The firmware of this reader offers no Wi-Fi."_s;
    QTest::newRow("network, display board")
        << QStringList{u"wifiget"_s} << display << net
        << u"Choose the network in the settings of the reader. Its access password can be changed only over USB."_s;
    QTest::newRow("network, no screen") << QStringList{u"wifiget"_s} << QString() << net
                                        << u"Network and access password can be changed only over USB."_s;
}

void TestReaderWifi::joinRefusal()
{
    QFETCH(QStringList, commands);
    QFETCH(QString, board);
    QFETCH(QString, port);
    QJsonObject identity = m_reader->identity("ok");
    identity.insert(u"cmds"_s, QJsonArray::fromStringList(commands));
    if (!board.isEmpty()) {
        identity.insert(u"board"_s, board);
        identity.insert(u"mcu"_s, u"ESP32-S3"_s);
    }
    QTEST(ReaderWifi::joinRefusal(ReaderInfo::fromMessage(identity), port), "text");
}

void TestReaderWifi::support()
{
    QFETCH(QStringList, commands);
    QJsonObject identity = m_reader->identity("ok");
    identity.insert(u"cmds"_s, QJsonArray::fromStringList(commands));
    const ReaderInfo info = ReaderInfo::fromMessage(identity);
    QTEST(ReaderWifi::isSupported(info), "shown");
    QTEST(ReaderWifi::canJoin(info), "joins");
    QTEST(ReaderWifi::canProtect(info), "protects");
    QTEST(ReaderWifi::canLoadFirmware(info), "loads");
}

void TestReaderWifi::entry_data()
{
    QTest::addColumn<QString>("ssid");
    QTest::addColumn<QString>("password");
    QTest::addColumn<bool>("good");
    QTest::newRow("usual") << u"Home"_s << u"12345678"_s << true;
    QTest::newRow("open") << u"Home"_s << QString() << true;
    QTest::newRow("longest") << QString(32, u'a') << QString(63, u'b') << true;
    QTest::newRow("umlauts, 32 bytes") << QString(16, u'\u00e4') << QString() << true;
    QTest::newRow("no name") << QString() << u"12345678"_s << false;
    QTest::newRow("name too long") << QString(33, u'a') << QString() << false;
    QTest::newRow("umlauts, 34 bytes") << QString(17, u'\u00e4') << QString() << false;
    QTest::newRow("password too short") << u"Home"_s << u"1234567"_s << false;
    QTest::newRow("password too long") << u"Home"_s << QString(64, u'b') << false;
}

void TestReaderWifi::entry()
{
    QFETCH(QString, ssid);
    QFETCH(QString, password);
    QFETCH(bool, good);
    QCOMPARE(ReaderWifi::entryError(ssid, password).isEmpty(), good);
}

static QStringList taken(QSignalSpy *network)
{
    const auto now = network->takeFirst().first().value<ReaderWifi::Network>();
    return {now.ssid, now.address, now.name, now.isProtected ? u"protected"_s : u"open"_s};
}

void TestReaderWifi::network()
{
    m_reader->name = u"omnispool-1a2b3c"_s;
    connectReader();
    ReaderWifi wifi(m_connection.get());
    QSignalSpy network(&wifi, &ReaderWifi::network), found(&wifi, &ReaderWifi::firmwareFound), failed(&wifi, &ReaderWifi::failed);
    QVERIFY(wifi.askNetwork());
    QVERIFY(!wifi.askNetwork()); // one at a time
    QTRY_COMPARE(network.size(), 1);
    QCOMPARE(taken(&network), (QStringList{QString(), QString(), m_reader->name, u"open"_s}));
    QVERIFY(wifi.join(u"K\u00fcche \"2\""_s, u"geheim\\12"_s));
    QTRY_COMPARE(network.size(), 1);
    QCOMPARE(taken(&network), (QStringList{u"K\u00fcche \"2\""_s, u"192.0.2.7"_s, m_reader->name, u"open"_s}));
    QCOMPARE(m_reader->password, u"geheim\\12"_s);
    QTRY_VERIFY(!m_connection->isTaskRunning());
    QVERIFY(wifi.lookForFirmware());
    QTRY_COMPARE(found.size(), 1);
    QCOMPARE(found.takeFirst(), (QVariantList{43, qint64(1000000)}));
    QTRY_VERIFY(!m_connection->isTaskRunning());
    m_reader->webFw = 0;
    QVERIFY(wifi.lookForFirmware(u"http://192.0.2.9/fix.bin"_s));
    QTRY_COMPARE(found.size(), 1);
    QCOMPARE(found.first(), (QVariantList{0, qint64(1000000)}));
    QCOMPARE(m_reader->addresses, (QStringList{QString(), u"http://192.0.2.9/fix.bin"_s}));
    QTRY_VERIFY(!m_connection->isTaskRunning());
    QVERIFY(wifi.forget());
    QTRY_COMPARE(network.size(), 1);
    QCOMPARE(taken(&network).first(), QString());
    QVERIFY(m_reader->ssid.isEmpty());
    QCOMPARE(failed.size(), 0);
    QVERIFY(m_log.isEmpty());
}

// The reader gets a key, never the password
void TestReaderWifi::accessPassword()
{
    m_reader->name = u"omnispool-1a2b3c"_s;
    connectReader();
    ReaderWifi wifi(m_connection.get());
    QSignalSpy network(&wifi, &ReaderWifi::network), failed(&wifi, &ReaderWifi::failed);
    QVERIFY(wifi.protect(u"wegwerf password"_s));
    QVERIFY(wifi.isRunning());
    QVERIFY(!wifi.askNetwork());
    QTRY_COMPARE_WITH_TIMEOUT(network.size(), 1, 20000); // 600000 rounds
    QCOMPARE(taken(&network).last(), u"protected"_s);
    QCOMPARE(m_reader->accessKey.size(), 64);
    QCOMPARE(m_reader->accessSalt.size(), 32);
    QCOMPARE(m_reader->accessRounds, qint64(osc::access::Rounds));
    const QString salt = m_reader->accessSalt;
    QTRY_VERIFY(!m_connection->isTaskRunning());
    QVERIFY(wifi.protect(u"wegwerf password"_s));
    QTRY_COMPARE_WITH_TIMEOUT(network.size(), 1, 20000);
    QVERIFY(m_reader->accessSalt != salt);
    network.clear();
    QTRY_VERIFY(!m_connection->isTaskRunning());
    QVERIFY(wifi.unprotect());
    QTRY_COMPARE(network.size(), 1);
    QCOMPARE(taken(&network).last(), u"open"_s);
    QVERIFY(m_reader->accessKey.isEmpty());
    QCOMPARE(failed.size(), 0);
}

void TestReaderWifi::accessDisconnected()
{
    connectReader();
    ReaderWifi wifi(m_connection.get());
    QSignalSpy failed(&wifi, &ReaderWifi::failed);
    QVERIFY(wifi.protect(u"wegwerf password"_s));
    m_connection->close();
    QCOMPARE(failed.size(), 1);
    QTest::qWait(1500);
    QCOMPARE(failed.size(), 1);
    QVERIFY(m_reader->accessKey.isEmpty());
}

// While the key is computed
void TestReaderWifi::accessCancelled()
{
    m_reader->name = u"omnispool-1a2b3c"_s;
    connectReader();
    ReaderWifi wifi(m_connection.get());
    QSignalSpy network(&wifi, &ReaderWifi::network), failed(&wifi, &ReaderWifi::failed);
    QVERIFY(wifi.protect(u"wegwerf password"_s));
    wifi.cancel();
    QCOMPARE(failed.size(), 1);
    QCOMPARE(failed.at(0).at(0).toString(), u"cancelled"_s);
    QVERIFY(!wifi.isRunning());
    // The first key must not answer the second
    QVERIFY(wifi.protect(u"another password"_s));
    QTRY_COMPARE_WITH_TIMEOUT(network.size(), 1, 20000);
    QTest::qWait(1500);
    QCOMPARE(network.size(), 1);
    QCOMPARE(failed.size(), 1);
    QCOMPARE(QByteArray::fromHex(m_reader->accessKey.toLatin1()),
             QPasswordDigestor::deriveKeyPbkdf2(QCryptographicHash::Sha256, "another password",
                                                QByteArray::fromHex(m_reader->accessSalt.toLatin1()),
                                                int(m_reader->accessRounds), osc::access::KeySize));
    {
        ReaderWifi gone(m_connection.get());
        QTRY_VERIFY(!m_connection->isTaskRunning());
        QVERIFY(gone.protect(u"wegwerf password"_s));
    }
    QTest::qWait(1500);
}

void TestReaderWifi::failures_data()
{
    QTest::addColumn<QByteArray>("code");
    QTest::addColumn<QString>("message");
    QTest::addColumn<bool>("cable"); // names the other way
    QTest::newRow("password") << "wifi_failed"_ba << u"The password is probably wrong. A weak signal can cause this too."_s << false;
    QTest::newRow("nested") << "download_failed"_ba
                            << u"The address cannot be reached: no answer within 10 seconds."_s << false;
    QTest::newRow("no file") << "update_refused"_ba << u"There is no firmware at this address."_s << false;
    QTest::newRow("later text") << "update_refused"_ba << u"Moon phase wrong"_s << false;
    QTest::newRow("too large") << "update_refused"_ba << u"The update is too large for this device."_s << true;
    QTest::newRow("no room") << "update_refused"_ba << u"The flash memory does not accept the update."_s << true;
}

// Quiet: the caller shows it
void TestReaderWifi::failures()
{
    QFETCH(QByteArray, code);
    QFETCH(QString, message);
    QFETCH(bool, cable);
    connectReader();
    ReaderWifi wifi(m_connection.get());
    QSignalSpy failed(&wifi, &ReaderWifi::failed);
    m_reader->wifiCode = code;
    m_reader->wifiMessage = message;
    QVERIFY(wifi.lookForFirmware());
    QTRY_COMPARE(failed.size(), 1);
    const QString shown = cable ? message + u" Flash it over USB instead."_s : message;
    QCOMPARE(failed.first(), (QVariantList{QString::fromLatin1(code), shown}));
    QVERIFY(m_log.isEmpty());
    QVERIFY(!wifi.isRunning());
    // Installing says the same
    m_reader->wifiCode = code;
    QTRY_VERIFY(!m_connection->isTaskRunning());
    FirmwareUpdate update(m_connection.get(), nullptr);
    QSignalSpy finished(&update, &FirmwareUpdate::finished);
    QVERIFY(update.start(request()));
    QTRY_COMPARE(finished.size(), 1);
    QCOMPARE(update.result().message, shown);
}

void TestReaderWifi::busy()
{
    ReaderWifi wifi(m_connection.get());
    QVERIFY(!wifi.askNetwork()); // not connected
    connectReader();
    const int process = m_connection->processes()->begin(u"Test"_s);
    QVERIFY(!wifi.askNetwork());
    m_connection->processes()->end(process);
    QVERIFY(wifi.askNetwork());
}

void TestReaderWifi::cancels()
{
    connectReader();
    ReaderWifi wifi(m_connection.get());
    QSignalSpy failed(&wifi, &ReaderWifi::failed);
    wifi.cancel(); // nothing runs
    QCOMPARE(m_reader->interrupts, 0);
    m_reader->holds = true;
    QVERIFY(wifi.join(u"Home"_s, {}));
    QTest::qWait(50);
    QCOMPARE(failed.size(), 0);
    wifi.cancel();
    QTRY_COMPARE(failed.size(), 1);
    QCOMPARE(failed.first().first().toString(), u"cancelled"_s);
    QCOMPARE(m_reader->interrupts, 1);
}

void TestReaderWifi::connectionLost()
{
    connectReader();
    ReaderWifi wifi(m_connection.get());
    QSignalSpy failed(&wifi, &ReaderWifi::failed);
    m_reader->holds = true;
    QVERIFY(wifi.join(u"Home"_s, {}));
    m_connection->close();
    QCOMPARE(failed.size(), 1);
    QVERIFY(!wifi.isRunning());
}

void TestReaderWifi::restartEndsIt_data()
{
    QTest::addColumn<bool>("panel");
    QTest::newRow("alone") << false;
    QTest::newRow("the panel sends its setting first") << true;
}

void TestReaderWifi::restartEndsIt()
{
    QFETCH(bool, panel);
    m_reader->chip = !panel;
    const std::unique_ptr<ReaderPanel> sidebar(panel ? new ReaderPanel(m_connection.get()) : nullptr);
    connectReader();
    QTRY_COMPARE(m_reader->settings, int(panel));
    QTRY_VERIFY(!m_connection->isTaskRunning());
    ReaderWifi wifi(m_connection.get());
    QSignalSpy failed(&wifi, &ReaderWifi::failed);
    m_reader->holds = true;
    QVERIFY(wifi.join(u"Home"_s, {}));
    m_reader->restart();
    QTRY_COMPARE(failed.size(), 1);
    QCOMPARE(failed.first().last().toString(), u"The reader restarted."_s);
    QTRY_COMPARE(m_reader->settings, 2 * int(panel));
}

void TestReaderWifi::hidesPassword()
{
    connectReader();
    QSignalSpy sent(m_connection.get(), &ReaderConnection::lineSent);
    ReaderWifi wifi(m_connection.get());
    QVERIFY(wifi.join(u"Home"_s, u"geheim123"_s));
    QCOMPARE(sent.size(), 1);
    const QByteArray line = sent.first().first().toByteArray();
    QVERIFY(line.contains("Home"));
    QVERIFY2(!line.contains("geheim"), line.constData());
}

// A long download is no dead reader
void TestReaderWifi::progressKeepsWaiting()
{
    connectReader();
    m_reader->holds = true;
    QSignalSpy timedOut(m_connection.get(), &ReaderConnection::timedOut);
    QVERIFY(m_connection->startAction(u"test"_s, u"Test"_s, {{u"cmd"_s, u"fwload"_s}}, 300));
    const QByteArray event = R"({"status":"event","event":"progress","done":1,"total":9,"cmd":"fwload","id":%1})";
    // The last request: greeting, subscribe, this one
    const QByteArray mine = QByteArray(event).replace("%1", "3"), other = QByteArray(event).replace("%1", "2");
    for (int i = 0; i < 4; ++i) {
        QTest::qWait(150);
        m_device->feed(mine + "\n");
        QCoreApplication::processEvents();
    }
    QCOMPARE(timedOut.size(), 0);
    QTest::qWait(150);
    m_device->feed(other + "\n"); // of another command
    QTRY_COMPARE_WITH_TIMEOUT(timedOut.size(), 1, 250);
}

void TestReaderWifi::installs_data()
{
    QTest::addColumn<int>("fw");
    QTest::addColumn<int>("after"); // reported then
    QTest::addColumn<bool>("replyLost");
    QTest::addColumn<QString>("message");
    const QString same = u"The reader reports firmware v42 as before. If the new file did not start, the old one still runs."_s;
    QTest::newRow("newer") << 43 << 43 << false << u"OK: the reader runs the new firmware v43."_s;
    QTest::newRow("older") << 41 << 41 << false << u"OK: the reader runs the new firmware v41."_s;
    QTest::newRow("same again") << 42 << 42 << false << same;
    QTest::newRow("tells no version") << 0 << 7 << false << u"The reader restarted with firmware v7."_s;
    QTest::newRow("tells no version, same after") << 0 << 42 << false << same;
    QTest::newRow("restart before the reply") << 43 << 43 << true << u"OK: the reader runs the new firmware v43."_s;
}

void TestReaderWifi::installs()
{
    QFETCH(int, fw);
    QFETCH(int, after);
    QFETCH(bool, replyLost);
    QFETCH(QString, message);
    connectReader();
    m_reader->loadReplyLost = replyLost;
    m_reader->webFw = fw;
    m_reader->nextFw = after;
    FirmwareUpdate update(m_connection.get(), nullptr);
    QSignalSpy finished(&update, &FirmwareUpdate::finished), progress(&update, &FirmwareUpdate::progress);
    FirmwareUpdate::Request own = request(fw);
    own.address = u"http://192.0.2.9/fix.bin"_s;
    QVERIFY(update.start(own));
    QVERIFY(update.isRunning());
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY(finished.first().first().toBool());
    QCOMPARE(update.result().code, QString());
    QCOMPARE(update.result().readerFw, after);
    QCOMPARE(update.result().message, message);
    QCOMPARE(m_reader->addresses, QStringList{own.address});
    QCOMPARE(progress.size(), 4);
    QCOMPARE(progress.last().first().toInt(), 100);
    QVERIFY(!m_connection->processes()->isActive());
    QVERIFY(m_reader->confirmed); // it heard the app
}

void TestReaderWifi::installFails_data()
{
    QTest::addColumn<QByteArray>("code");
    QTest::addColumn<int>("webFw");
    QTest::addColumn<QString>("result");
    QTest::newRow("no Wi-Fi") << "wifi_failed"_ba << 43 << u"wifi_failed"_s;
    QTest::newRow("download") << "download_failed"_ba << 43 << u"download_failed"_s;
    QTest::newRow("refused") << "update_refused"_ba << 43 << u"update_refused"_s;
    QTest::newRow("changed since the question") << QByteArray() << 44 << u"update_refused"_s;
}

void TestReaderWifi::installFails()
{
    QFETCH(QByteArray, code);
    QFETCH(int, webFw);
    QFETCH(QString, result);
    connectReader();
    m_reader->wifiCode = code;
    m_reader->webFw = webFw;
    FirmwareUpdate update(m_connection.get(), nullptr);
    QSignalSpy finished(&update, &FirmwareUpdate::finished);
    QVERIFY(update.start(request()));
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY(!finished.first().first().toBool());
    QCOMPARE(update.result().code, result);
    QVERIFY(!update.result().message.isEmpty());
    QVERIFY(!m_connection->processes()->isActive());
    QVERIFY(m_connection->isOpen());
    QCOMPARE(m_reader->fw, 42);
    // And once more
    m_reader->webFw = 43;
    QTRY_VERIFY(!m_connection->isTaskRunning());
    QVERIFY(update.start(request()));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 10000);
    QVERIFY(finished.last().first().toBool());
}

void TestReaderWifi::installCancelled()
{
    connectReader();
    m_reader->holds = true;
    FirmwareUpdate update(m_connection.get(), nullptr);
    QSignalSpy finished(&update, &FirmwareUpdate::finished);
    QVERIFY(update.start(request()));
    QTest::qWait(50);
    update.cancel();
    QTRY_COMPARE(finished.size(), 1);
    QCOMPARE(update.result().code, u"cancelled"_s);
}

void TestReaderWifi::installConnectionLost()
{
    connectReader();
    m_reader->holds = true;
    FirmwareUpdate update(m_connection.get(), nullptr);
    QSignalSpy finished(&update, &FirmwareUpdate::finished);
    QVERIFY(update.start(request()));
    m_connection->close();
    QCOMPARE(finished.size(), 1);
    QCOMPARE(update.result().code, u"no_answer"_s);
    QVERIFY(!m_connection->processes()->isActive());
}

// Reset while loading: nothing installed, or nobody knows
void TestReaderWifi::installReset_data()
{
    QTest::addColumn<int>("wanted");
    QTest::addColumn<int>("after");
    QTest::addColumn<QString>("message");
    const QString kept = u"The reader restarted. The reader keeps its firmware."_s;
    const QString unknown = u"The reader restarted. It is not known whether it has the new firmware."_s;
    QTest::newRow("newer") << 43 << 42 << kept;
    QTest::newRow("older") << 41 << 42 << kept;
    QTest::newRow("same again") << 42 << 42 << unknown;
    QTest::newRow("tells no version") << 0 << 42 << unknown;
    QTest::newRow("yet another one") << 43 << 44 << unknown;
}

void TestReaderWifi::installReset()
{
    QFETCH(int, wanted);
    QFETCH(int, after);
    QFETCH(QString, message);
    connectReader();
    m_reader->holds = true;
    m_reader->nextFw = after;
    FirmwareUpdate update(m_connection.get(), nullptr);
    QSignalSpy finished(&update, &FirmwareUpdate::finished), status(&update, &FirmwareUpdate::status);
    QVERIFY(update.start(request(wanted)));
    m_reader->restart();
    QTRY_COMPARE(finished.size(), 1);
    QVERIFY(!finished.first().first().toBool());
    QCOMPARE(update.result().code, u"no_answer"_s);
    QCOMPARE(update.result().message, message);
    QCOMPARE(status.last().first().toString(), u"Flashing failed."_s);
}

// The restarted reader forgot its setting
void TestReaderWifi::panelAfterInstall()
{
    m_reader->chip = false;
    ReaderPanel panel(m_connection.get());
    connectReader();
    QTRY_COMPARE(m_reader->settings, 1);
    QTRY_VERIFY(!m_connection->isTaskRunning());
    auto *update = panel.findChild<FirmwareUpdate *>();
    QVERIFY(update->start(request()));
    QTRY_VERIFY_WITH_TIMEOUT(!update->isRunning(), 10000);
    QTRY_COMPARE(m_reader->settings, 2);
}

void TestReaderWifi::notSupported()
{
    m_reader->wifi = false;
    connectReader();
    FirmwareUpdate update(m_connection.get(), nullptr);
    QVERIFY(!update.start(request()));
    QCOMPARE(update.result().code, u"not_supported"_s);
}

void TestReaderWifi::question()
{
    const QString text = FirmwareUpdate::question(request());
    QVERIFY(text.contains(u"v43"_s) && text.contains(u"ESP32"_s) && !text.contains(u"Source"_s));
    QVERIFY(!text.contains(u"BOOT"_s));
    FirmwareUpdate::Request own = request(0);
    own.address = u"http://192.0.2.9/fix.bin"_s;
    const QString other = FirmwareUpdate::question(own);
    QVERIFY(other.contains(own.address) && other.contains(u"tells no version"_s));
}

void TestReaderWifi::dialogProtects()
{
    m_reader->name = u"omnispool-1a2b3c"_s;
    connectReader();
    FirmwareUpdate update(m_connection.get(), nullptr);
    WifiDialog dialog(m_connection.get(), &update, request(0));
    dialog.show();
    auto *set = dialog.findChild<QPushButton *>(u"wifiProtect"_s), *remove = dialog.findChild<QPushButton *>(u"wifiUnprotect"_s);
    auto *password = dialog.findChild<QLineEdit *>(u"wifiAccessPassword"_s);
    QVERIFY(set->isVisible());
    QVERIFY(!set->isEnabled() && !remove->isEnabled());
    QCOMPARE(set->toolTip(), NetworkLink::passwordError(QString()));
    QCOMPARE(remove->toolTip(), u"No password is set."_s);
    password->setText(u"short"_s);
    QVERIFY(!set->isEnabled());
    password->setText(u"long enough"_s);
    QTRY_VERIFY(set->isEnabled());
    QVERIFY(set->toolTip().isEmpty());
    set->click();
    QVERIFY(!set->isEnabled());
    QTRY_VERIFY_WITH_TIMEOUT(remove->isEnabled(), 20000);
    QVERIFY(password->text().isEmpty());
    QVERIFY(!m_reader->accessKey.isEmpty());
    remove->click();
    QTRY_VERIFY(m_reader->accessKey.isEmpty());
    QTRY_VERIFY(!remove->isEnabled());
}

// Network on its screen, no firmware from web
void TestReaderWifi::dialogOfScreen()
{
    m_reader->name = u"omnispool-1a2b3c"_s;
    m_reader->screen = true;
    m_reader->ssid = u"Home"_s;
    connectReader();
    FirmwareUpdate update(m_connection.get(), nullptr);
    WifiDialog dialog(m_connection.get(), &update, request(0));
    dialog.show();
    QTRY_VERIFY(dialog.findChild<QLabel *>(u"wifiNetwork"_s)->text().contains(u"Home"_s));
    QVERIFY(!dialog.findChild<QLineEdit *>(u"wifiSsid"_s)->isVisible());
    QVERIFY(!dialog.findChild<QPushButton *>(u"wifiLook"_s)->isVisible());
    QVERIFY(dialog.findChild<QPushButton *>(u"wifiProtect"_s)->isVisible());
    QCOMPARE(dialog.findChild<QLabel *>(u"wifiNoEntry"_s)->text(), u"Choose the network in the settings of the reader."_s);
}

void TestReaderWifi::dialogJoins()
{
    m_reader->name = u"omnispool-1a2b3c"_s;
    connectReader();
    FirmwareUpdate update(m_connection.get(), nullptr);
    WifiDialog dialog(m_connection.get(), &update, request(0));
    dialog.show();
    const auto button = [&dialog](const char16_t *name) { return dialog.findChild<QPushButton *>(QString(name)); };
    const auto text = [&dialog](const char16_t *name) { return dialog.findChild<QLabel *>(QString(name))->text(); };
    auto *ssid = dialog.findChild<QLineEdit *>(u"wifiSsid"_s), *password = dialog.findChild<QLineEdit *>(u"wifiPassword"_s);
    QTRY_COMPARE(text(u"wifiNetwork"), u"The reader has no network yet."_s);
    QVERIFY(!button(u"wifiJoin")->isEnabled());
    QVERIFY(!button(u"wifiLook")->isEnabled());
    QCOMPARE(button(u"wifiJoin")->toolTip(), ReaderWifi::entryError(QString(), QString()));
    QCOMPARE(button(u"wifiLook")->toolTip(), u"The reader has no network yet."_s);
    QCOMPARE(button(u"wifiForget")->toolTip(), button(u"wifiLook")->toolTip());
    ssid->setText(u"<b>Home</b>"_s);
    password->setText(u"short"_s);
    QVERIFY(!button(u"wifiJoin")->isEnabled());
    password->setText(u"long enough"_s);
    QTRY_VERIFY(button(u"wifiJoin")->isEnabled());
    QTest::keyClick(password, Qt::Key_Return);
    QTRY_VERIFY(text(u"wifiNetwork").startsWith(u"Connected to <b>Home</b> as omnispool-1a2b3c (192.0.2.7)."_s));
    QCOMPARE(m_reader->password, u"long enough"_s);
    QVERIFY(password->text().isEmpty());
    QTRY_VERIFY(button(u"wifiForget")->isEnabled());
    // An error stays readable, the entry too
    m_reader->wifiCode = "wifi_failed";
    m_reader->wifiMessage = u"No Wi-Fi connection."_s;
    button(u"wifiLook")->click();
    QTRY_COMPARE(text(u"wifiStatus"), u"No Wi-Fi connection."_s);
    QCOMPARE(ssid->text(), u"<b>Home</b>"_s);
    QTRY_VERIFY(button(u"wifiForget")->isEnabled());
    button(u"wifiForget")->click();
    QTRY_COMPARE(text(u"wifiNetwork"), u"The reader has no network yet."_s);
    QVERIFY(!button(u"wifiForget")->isEnabled());
}

void TestReaderWifi::dialogInstalls()
{
    m_reader->ssid = u"Home"_s;
    connectReader();
    FirmwareUpdate update(m_connection.get(), nullptr);
    WifiDialog dialog(m_connection.get(), &update, request(0));
    dialog.show();
    const auto button = [&dialog](const char16_t *name) { return dialog.findChild<QPushButton *>(QString(name)); };
    const auto text = [&dialog](const char16_t *name) { return dialog.findChild<QLabel *>(QString(name))->text(); };
    QTRY_VERIFY(button(u"wifiLook")->isEnabled());
    QCOMPARE(text(u"wifiFirmware"), u"The reader runs firmware v42."_s);
    QVERIFY(!button(u"wifiInstall")->isEnabled());
    QCOMPARE(button(u"wifiInstall")->toolTip(), u"Check for new firmware first."_s);
    const auto finds = [&](int fw, const QString &message) {
        QTRY_VERIFY(button(u"wifiLook")->isEnabled());
        m_reader->webFw = fw;
        button(u"wifiLook")->click();
        QTRY_COMPARE(text(u"wifiStatus"), message);
        QTRY_VERIFY(button(u"wifiLook")->isEnabled());
    };
    for (const int fw : {42, 41}) {
        finds(fw, u"The reader runs v42, the latest release has v%1: no update needed."_s.arg(fw));
        QVERIFY(!button(u"wifiInstall")->isEnabled());
    }
    finds(0, u"The latest release tells no version."_s);
    QVERIFY(button(u"wifiInstall")->isEnabled());
    finds(43, u"Firmware v43 is available."_s);
    QVERIFY(button(u"wifiInstall")->isEnabled());
    QCOMPARE(button(u"wifiInstall")->text(), u"Install v43"_s);
    // First no, then yes
    for (const bool yes : {false, true}) {
        button(u"wifiInstall")->click();
        answer(&dialog, yes);
        QCOMPARE(update.isRunning(), yes);
    }
    QTRY_VERIFY_WITH_TIMEOUT(!update.isRunning(), 10000);
    QCOMPARE(text(u"wifiStatus"), u"OK: the reader runs the new firmware v43."_s);
    QTRY_COMPARE(text(u"wifiFirmware"), u"The reader runs firmware v43."_s);
    QVERIFY(!button(u"wifiInstall")->isEnabled());
}

// It can be tried again
void TestReaderWifi::dialogAfterFailure()
{
    m_reader->ssid = u"Home"_s;
    connectReader();
    FirmwareUpdate update(m_connection.get(), nullptr);
    WifiDialog dialog(m_connection.get(), &update, request(0));
    dialog.show();
    auto *look = dialog.findChild<QPushButton *>(u"wifiLook"_s), *install = dialog.findChild<QPushButton *>(u"wifiInstall"_s);
    QTRY_VERIFY(look->isEnabled());
    look->click();
    QTRY_VERIFY(install->isEnabled());
    m_reader->wifiCode = "download_failed";
    install->click();
    answer(&dialog, true);
    QTRY_VERIFY(!update.isRunning());
    QTRY_VERIFY(install->isEnabled());
    install->click();
    QVERIFY(dialog.findChild<QMessageBox *>()->text().contains(u"v43"_s));
    answer(&dialog, true);
    QTRY_VERIFY_WITH_TIMEOUT(!update.isRunning(), 10000);
    QCOMPARE(m_reader->fw, 43);
    QVERIFY(!install->isEnabled());
}

// Unplugged at the question
void TestReaderWifi::dialogClosesWhileAsking()
{
    m_reader->ssid = u"Home"_s;
    connectReader();
    FirmwareUpdate update(m_connection.get(), nullptr);
    QPointer<WifiDialog> dialog = new WifiDialog(m_connection.get(), &update, request(0));
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->show();
    auto *look = dialog->findChild<QPushButton *>(u"wifiLook"_s), *install = dialog->findChild<QPushButton *>(u"wifiInstall"_s);
    QTRY_VERIFY(look->isEnabled());
    look->click();
    QTRY_VERIFY(install->isEnabled());
    install->click();
    QVERIFY(dialog->findChild<QMessageBox *>());
    m_connection->close();
    QTRY_VERIFY(!dialog);
    QVERIFY(!update.isRunning());
}

// Escape stops the reader first, then closes
void TestReaderWifi::dialogStops()
{
    m_reader->ssid = u"Home"_s;
    connectReader();
    FirmwareUpdate update(m_connection.get(), nullptr);
    WifiDialog dialog(m_connection.get(), &update, request(0));
    dialog.show();
    auto *look = dialog.findChild<QPushButton *>(u"wifiLook"_s);
    QTRY_VERIFY(look->isEnabled());
    m_reader->holds = true;
    look->click();
    QTest::qWait(30);
    QVERIFY(dialog.findChild<QPushButton *>(u"wifiCancel"_s)->isVisible());
    dialog.reject();
    QVERIFY(dialog.isVisible());
    QTRY_VERIFY(look->isEnabled());
    QCOMPARE(m_reader->interrupts, 1);
    dialog.reject();
    QVERIFY(!dialog.isVisible());
}

QTEST_MAIN(TestReaderWifi)
#include "tst_readerwifi.moc"

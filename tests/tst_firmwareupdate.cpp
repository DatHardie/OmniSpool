#include "core/firmwaresender.h"
#include "core/firmwareupdate.h"
#include "core/processtracker.h"
#include "core/protocol.h"
#include "core/readerconnection.h"
#include "fakefwreader.h"

#include <QFile>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QSocketNotifier>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

#ifdef Q_OS_LINUX
#include <fcntl.h>
#include <stdlib.h>
#include <termios.h>
#include <unistd.h>
#endif

using namespace Qt::StringLiterals;

#ifdef Q_OS_LINUX
// Reader behind a pseudo terminal as serial port
class ReaderPort : public QObject
{
    Q_OBJECT

public:
    explicit ReaderPort(FakeFwReader *reader)
    {
        m_master = ::posix_openpt(O_RDWR | O_NOCTTY);
        if (m_master < 0 || ::grantpt(m_master) != 0 || ::unlockpt(m_master) != 0)
            return;
        name = QString::fromLocal8Bit(::ptsname(m_master));
        // Raw, and kept open between two openings
        m_slave = ::open(name.toLocal8Bit().constData(), O_RDWR | O_NOCTTY);
        termios t;
        ::tcgetattr(m_slave, &t);
        ::cfmakeraw(&t);
        ::tcsetattr(m_slave, TCSANOW, &t);
        reader->send = [this](const QByteArray &line) {
            if (::write(m_master, line.constData(), size_t(line.size())) != line.size())
                qWarning("pseudo terminal: not written");
        };
        m_notifier = std::make_unique<QSocketNotifier>(m_master, QSocketNotifier::Read);
        connect(m_notifier.get(), &QSocketNotifier::activated, this, [this, reader] {
            char data[8192];
            const ssize_t n = ::read(m_master, data, sizeof data);
            if (n > 0)
                m_buffer.append(data, n);
            for (qsizetype end; (end = m_buffer.indexOf('\n')) >= 0;) {
                const QByteArray line = m_buffer.first(end);
                m_buffer.remove(0, end + 1);
                reader->take(line);
            }
        });
    }
    ~ReaderPort() override
    {
        m_notifier.reset();
        ::close(m_slave);
        ::close(m_master);
    }

    QString name;

private:
    int m_master = -1, m_slave = -1;
    QByteArray m_buffer;
    std::unique_ptr<QSocketNotifier> m_notifier;
};
#endif

class TestFirmwareUpdate : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void updatePart();
    void updatePartRejects();
    void updatePartOfShippedImages_data();
    void updatePartOfShippedImages();
    void sends_data();
    void sends();
    void sendFails_data();
    void sendFails();
    void slowAfterDeafReader();
    void cancelled();
    void cancelledTooLate_data();
    void cancelledTooLate();
    void connectionLost();
    void readerRestarts();
    void hidesData();
    void refusesInvalidStart();
    void readerTakesUpdate_data();
    void readerTakesUpdate();
    void toolIsEnough();
    void noTemporaryFolder();
    void oldFirmwareNeedsBoot();
    void toolHasWritten();
    void withoutTool();
    void noRoom();
    void badFile();
    void comesBackWithOldFirmware();
    void neverReports();
    void cancelWhileSending();
    void cancelWhileAsking();
    void questionWithoutButtons();

private:
    QString write(const QString &name, const QByteArray &content);

    QTemporaryDir m_dir;
};

void TestFirmwareUpdate::init()
{
    QVERIFY(m_dir.isValid());
    qputenv("OMNISPOOL_ESPTOOL", FAKE_ESPTOOL);
    qputenv("FAKE_ESPTOOL_MODE", "no-boot");
}

void TestFirmwareUpdate::cleanup()
{
    qunsetenv("OMNISPOOL_ESPTOOL");
    qunsetenv("FAKE_ESPTOOL_MODE");
}

QString TestFirmwareUpdate::write(const QString &name, const QByteArray &content)
{
    QFile f(m_dir.filePath(name));
    return f.open(QIODevice::WriteOnly) && f.write(content) == content.size() ? f.fileName() : QString();
}

void TestFirmwareUpdate::updatePart()
{
    const QByteArray app = fakeApp(5000);
    QCOMPARE(FirmwareSender::updatePart(u"esp32"_s, fakeImage(app)), app);
    // Padding at the end, another place
    QCOMPARE(FirmwareSender::updatePart(u"esp32p4"_s, fakeImage(app, 0x20000, 4096)), app);
    // The ESP8266 gets the whole file
    const QByteArray esp8266 = "\xE9\x02\x02\x40\x80\xF4\x10\x40" + QByteArray(100, 'z');
    QCOMPARE(FirmwareSender::updatePart(u"esp8266_d1mini"_s, esp8266), esp8266);
}

void TestFirmwareUpdate::updatePartRejects()
{
    const QByteArray app = fakeApp(5000);
    QByteArray noHash = app, bent = app, noMagic = app, huge = app;
    noHash[23] = 0;
    bent[100] = 'y';
    noMagic[0] = 'x';
    qToLittleEndian(quint32(0xFFFFFFF0), huge.data() + 28);
    const QByteArray good = fakeImage(app);
    for (const QByteArray &image : {QByteArray(), QByteArray(16, '\xE9'), app, good.first(0x10010),
                                    good.first(good.size() - 1), good.first(0x8000), fakeImage(noHash),
                                    fakeImage(bent), fakeImage(noMagic), fakeImage(huge),
                                    QByteArray(0x20000, '\xFF')}) {
        QString error;
        QVERIFY(FirmwareSender::updatePart(u"esp32"_s, image, &error).isEmpty());
        QCOMPARE(error, u"The file is not a complete firmware image."_s);
    }
    QByteArray outside = good; // entry beyond the file
    qToLittleEndian(quint32(0xFFFF0000), outside.data() + 0x8000 + 2 * 32 + 4);
    QVERIFY(FirmwareSender::updatePart(u"esp32"_s, outside).isEmpty());
    QVERIFY(FirmwareSender::updatePart(u"esp8266_d1mini"_s, QByteArray(100, 'z')).isEmpty());
    QVERIFY(FirmwareSender::updatePart(u"esp8266_d1mini"_s, QByteArray()).isEmpty());
}

void TestFirmwareUpdate::updatePartOfShippedImages_data()
{
    QTest::addColumn<QString>("id");
    QTest::addColumn<int>("chip"); // esp_chip_id_t
    QTest::newRow("esp32") << u"esp32"_s << 0;
    QTest::newRow("esp32s2") << u"esp32s2"_s << 2;
    QTest::newRow("esp32s3") << u"esp32s3"_s << 9;
    QTest::newRow("esp32c3") << u"esp32c3"_s << 5;
    QTest::newRow("esp32c5") << u"esp32c5"_s << 23;
    QTest::newRow("esp32c6") << u"esp32c6"_s << 13;
    QTest::newRow("esp32h2") << u"esp32h2"_s << 16;
    QTest::newRow("esp32p4") << u"esp32p4"_s << 18;
    QTest::newRow("esp32s31") << u"esp32s31"_s << 32;
    QTest::newRow("esp8266_d1mini") << u"esp8266_d1mini"_s << -1;
}

void TestFirmwareUpdate::updatePartOfShippedImages()
{
    QFETCH(QString, id);
    QFETCH(int, chip);
    QFile file(QStringLiteral(OMNISPOOL_FIRMWARE_IMAGES "/OmniSpool-%1.bin").arg(id));
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QByteArray image = file.readAll();
    QString error;
    const QByteArray part = FirmwareSender::updatePart(id, image, &error);
    QVERIFY2(!part.isEmpty(), qPrintable(error));
    if (chip < 0) {
        QCOMPARE(part.sliced(6, 2), QByteArray("\x10\x40")); // checked by OmniSpoolUpdate
        return;
    }
    QCOMPARE(int(qFromLittleEndian<quint16>(part.constData() + 12)), chip);
    // The first slot starts next: the tool overrules
    QCOMPARE(image.sliced(0xe000, 4), QByteArray("\1\0\0\0", 4));
}

void TestFirmwareUpdate::sends_data()
{
    QTest::addColumn<QList<int>>("garbled");
    QTest::addColumn<QList<int>>("altered");
    QTest::addColumn<bool>("noFast");
    QTest::addColumn<int>("payload");
    const QList<int> none;
    QTest::newRow("smooth") << none << none << false << 30000;
    QTest::newRow("one block") << none << none << false << 100;
    QTest::newRow("native USB") << none << none << true << 30000;
    QTest::newRow("garbled lines") << QList<int>{1, 3, 4, 5} << none << false << 30000;
    QTest::newRow("last line garbled") << QList<int>{15} << none << false << 30000;
    QTest::newRow("a piece missing in valid lines") << none << QList<int>{1, 4, 5, 18} << false << 30000;
}

void TestFirmwareUpdate::sends()
{
    QFETCH(QList<int>, garbled);
    QFETCH(QList<int>, altered);
    QFETCH(bool, noFast);
    QFETCH(int, payload);
    FakeFwReader reader;
    reader.garbled = QSet<int>(garbled.begin(), garbled.end());
    reader.altered = QSet<int>(altered.begin(), altered.end());
    reader.noFast = noFast;
    reader.restarts = false;
    ReaderDevice device(&reader);
    ReaderConnection connection;
    connection.attachDevice(&device);
    FirmwareSender sender(&connection);
    QSignalSpy finished(&sender, &FirmwareSender::finished);
    QSignalSpy progress(&sender, &FirmwareSender::progress);
    const QByteArray app = fakeApp(payload);
    QVERIFY(sender.start(app));
    QVERIFY(sender.isRunning());
    QVERIFY(!sender.start(app));
    QVERIFY(finished.wait(10000));
    QVERIFY2(finished.at(0).at(0).toBool(), qPrintable(finished.at(0).at(1).toString()));
    QCOMPARE(reader.written, app);
    QCOMPARE(reader.starts, 1);
    QCOMPARE(reader.stops, 0);
    QCOMPARE(progress.last().at(0).toInt(), 100);
    QVERIFY(reader.longest <= reader.maxLine);
    QCOMPARE(reader.dataLines, int((app.size() + 2047) / 2048 + garbled.size() + altered.size()));
    QVERIFY(!sender.isRunning());
}

void TestFirmwareUpdate::sendFails_data()
{
    QTest::addColumn<QString>("way");
    QTest::addColumn<QString>("error");
    QTest::addColumn<int>("stops");
    QTest::newRow("no room") << u"room"_s << u"The board has no room for a second firmware."_s << 0;
    QTest::newRow("flash") << u"flash"_s << u"Test: write_failed"_s << 0;
    QTest::newRow("damaged") << u"damaged"_s << u"Test: verify_failed"_s << 0;
    QTest::newRow("other chip") << u"chip"_s << u"Test: not_supported"_s << 0;
    QTest::newRow("only garbage") << u"garbage"_s << u"Test: invalid_json"_s << 1;
    QTest::newRow("no fwupdate") << u"old"_s << u"Test: unknown_command"_s << 0;
}

void TestFirmwareUpdate::sendFails()
{
    QFETCH(QString, way);
    QFETCH(QString, error);
    QFETCH(int, stops);
    FakeFwReader reader;
    reader.restarts = false;
    if (way == u"room"_s)
        reader.room = 1000;
    reader.brokenAt = way == u"flash"_s ? 5 : -1;
    reader.damaged = way == u"damaged"_s;
    reader.wrongChip = way == u"chip"_s;
    if (way == u"garbage"_s)
        reader.garbled = {3, 4, 5, 6, 7, 8};
    reader.updates = way != u"old"_s;
    ReaderDevice device(&reader);
    ReaderConnection connection;
    connection.attachDevice(&device);
    FirmwareSender sender(&connection);
    QSignalSpy finished(&sender, &FirmwareSender::finished);
    QVERIFY(sender.start(fakeApp(30000)));
    QVERIFY(finished.wait(10000));
    QCOMPARE(finished.count(), 1);
    QVERIFY(!finished.at(0).at(0).toBool());
    QCOMPARE(finished.at(0).at(1).toString(), error);
    QCOMPARE(reader.stops, stops);
    QCOMPARE(sender.hasNoRoom(), way == u"room"_s);
    QVERIFY(reader.written.isEmpty());
    // The next request is an ordinary one again
    QVERIFY(connection.startAction(u"t"_s, u"t"_s, {{u"cmd"_s, u"ping"_s}}));
    QVERIFY(!connection.startAction(u"t"_s, u"t"_s, {{u"cmd"_s, u"raw"_s}, {u"data"_s, QString(1000, u'0')}}));
}

// The faster speed does not work here
void TestFirmwareUpdate::slowAfterDeafReader()
{
    FakeFwReader reader;
    reader.deafWhenFast = true;
    reader.restarts = false;
    ReaderDevice device(&reader);
    ReaderConnection connection;
    connection.attachDevice(&device);
    FirmwareSender sender(&connection);
    sender.setGiveUpTime(50);
    QSignalSpy finished(&sender, &FirmwareSender::finished);
    const QByteArray app = fakeApp(9000);
    QVERIFY(sender.start(app));
    QVERIFY(finished.wait(20000));
    QVERIFY2(finished.at(0).at(0).toBool(), qPrintable(finished.at(0).at(1).toString()));
    QCOMPARE(reader.starts, 2);
    QCOMPARE(reader.baud, 0);
    QCOMPARE(reader.written, app);
}

void TestFirmwareUpdate::cancelled()
{
    FakeFwReader reader;
    ReaderDevice device(&reader);
    ReaderConnection connection;
    connection.attachDevice(&device);
    FirmwareSender sender(&connection);
    QSignalSpy finished(&sender, &FirmwareSender::finished);
    sender.cancel(); // nothing runs
    QCOMPARE(finished.count(), 0);
    connect(&sender, &FirmwareSender::progress, &sender, [&](int percent) {
        if (percent > 40)
            sender.cancel();
    });
    QVERIFY(sender.start(fakeApp(30000)));
    QVERIFY(finished.wait(10000));
    QVERIFY(!finished.at(0).at(0).toBool());
    QCOMPARE(finished.at(0).at(1).toString(), u"Cancelled."_s);
    QCOMPARE(reader.stops, 1);
    QVERIFY(reader.written.isEmpty());
}

void TestFirmwareUpdate::cancelledTooLate_data()
{
    QTest::addColumn<bool>("damaged");
    QTest::newRow("arrived") << false;
    QTest::newRow("arrived damaged") << true;
}

// Only the last block is missing
void TestFirmwareUpdate::cancelledTooLate()
{
    QFETCH(bool, damaged);
    FakeFwReader reader;
    reader.restarts = false;
    reader.damaged = damaged;
    ReaderDevice device(&reader);
    ReaderConnection connection;
    connection.attachDevice(&device);
    FirmwareSender sender(&connection);
    QSignalSpy finished(&sender, &FirmwareSender::finished);
    connect(&sender, &FirmwareSender::progress, &sender, [&](int percent) {
        if (percent > 90)
            sender.cancel();
    });
    const QByteArray app = fakeApp(30000);
    QVERIFY(sender.start(app));
    QVERIFY(finished.wait(10000));
    QCOMPARE(finished.at(0).at(0).toBool(), !damaged);
    QCOMPARE(reader.stops, damaged ? 1 : 0);
    QCOMPARE(reader.written, damaged ? QByteArray() : app);
}

void TestFirmwareUpdate::connectionLost()
{
    FakeFwReader reader;
    ReaderDevice device(&reader);
    ReaderConnection connection;
    connection.attachDevice(&device);
    FirmwareSender sender(&connection);
    QSignalSpy finished(&sender, &FirmwareSender::finished);
    connect(&sender, &FirmwareSender::progress, &connection, [&](int percent) {
        if (percent > 40)
            connection.close();
    });
    QVERIFY(sender.start(fakeApp(30000)));
    QVERIFY(finished.wait(10000));
    QCOMPARE(finished.count(), 1);
    QVERIFY(!finished.at(0).at(0).toBool());
    QCOMPARE(finished.at(0).at(1).toString(), u"The connection to the reader was lost."_s);
}

void TestFirmwareUpdate::readerRestarts()
{
    FakeFwReader reader;
    reader.nextFw = 42;
    ReaderDevice device(&reader);
    ReaderConnection connection;
    connection.attachDevice(&device);
    QVERIFY(connection.startAction(u"t"_s, u"t"_s, {{u"cmd"_s, u"ping"_s}}));
    QTRY_VERIFY(!connection.isBusy());
    FirmwareSender sender(&connection);
    QSignalSpy finished(&sender, &FirmwareSender::finished);
    bool once = false;
    connect(&sender, &FirmwareSender::progress, &reader, [&](int percent) {
        if (percent > 40 && !std::exchange(once, true)) {
            reader.mute = true;
            reader.restart();
        }
    });
    QVERIFY(sender.start(fakeApp(30000)));
    QVERIFY(finished.wait(10000));
    QCOMPARE(finished.count(), 1);
    QVERIFY(!finished.at(0).at(0).toBool());
    QCOMPARE(finished.at(0).at(1).toString(), u"The reader restarted."_s);
}

void TestFirmwareUpdate::hidesData()
{
    const QByteArray line = R"({"cmd":"fwupdate","data":"00112233","offset":0})";
    QCOMPARE(ReaderConnection::shownLine(line), QByteArray(R"j({"cmd":"fwupdate","data":"(4)","offset":0})j"));
    const QByteArray first = R"({"cmd":"fwupdate","size":4})";
    QCOMPARE(ReaderConnection::shownLine(first), first);
}

void TestFirmwareUpdate::refusesInvalidStart()
{
    FakeFwReader reader;
    ReaderDevice device(&reader);
    ReaderConnection connection;
    FirmwareSender sender(&connection);
    QVERIFY(!sender.start(fakeApp(100))); // not connected
    connection.attachDevice(&device);
    QVERIFY(!sender.start({}));
    QVERIFY(connection.startAction(u"t"_s, u"t"_s, {{u"cmd"_s, u"ping"_s}}));
    QVERIFY(!sender.start(fakeApp(100))); // busy
    QCOMPARE(reader.starts, 0);
}

#ifdef Q_OS_LINUX
#define NEEDS_PORT
#else
#define NEEDS_PORT QSKIP("Needs a pseudo terminal")
struct ReaderPort
{
    explicit ReaderPort(FakeFwReader *) {}
    QString name;
};
#endif

namespace {
// Update with everything it says
struct Run
{
    explicit Run(FakeFwReader *reader) : port(reader), update(&connection, nullptr), finished(&update, &FirmwareUpdate::finished)
    {
        QObject::connect(&update, &FirmwareUpdate::logMessage, &update, [this](const QString &t) { log << t; });
        QObject::connect(&connection, &ReaderConnection::logMessage, &update, [this](const QString &t) { log << t; });
    }
    bool connectReader()
    {
        QSignalSpy ready(&connection, &ReaderConnection::readerReady);
        return connection.open(port.name) && ready.wait(5000)
               && QTest::qWaitFor([this] { return !connection.isBusy() && !connection.isTaskRunning(); }, 5000);
    }
    FirmwareUpdate::Request request(const QString &file, int fw = 43) const
    {
        return {u"esp32"_s, u"ESP32"_s, port.name, {file, fw, SP_PROTOCOL_VERSION}, true};
    }
    ReaderPort port;
    ReaderConnection connection;
    FirmwareUpdate update;
    QSignalSpy finished;
    QStringList log;
};
}

void TestFirmwareUpdate::readerTakesUpdate_data()
{
    QTest::addColumn<bool>("connected"); // before the update
    QTest::newRow("connected") << true;
    QTest::newRow("not connected") << false;
}

// Boot loader silent: no BOOT button wired
void TestFirmwareUpdate::readerTakesUpdate()
{
    NEEDS_PORT;
    QFETCH(bool, connected);
    FakeFwReader reader;
    Run run(&reader);
    const QByteArray app = fakeApp(30000);
    const QString file = write(u"fw.bin"_s, fakeImage(app));
    if (connected)
        QVERIFY(run.connectReader());
    QSignalSpy running(&run.update, &FirmwareUpdate::runningChanged);
    QVERIFY(run.update.start(run.request(file)));
    QTRY_COMPARE_WITH_TIMEOUT(run.finished.count(), 1, 20000);
    const QString log = run.log.join(u'\n');
    QVERIFY2(run.finished.at(0).at(0).toBool(), qPrintable(log));
    QCOMPARE(reader.written, app);
    QVERIFY(reader.confirmed);
    QCOMPARE(run.update.result().readerFw, 43);
    QCOMPARE(run.update.result().code, QString());
    QVERIFY(run.update.result().reopened);
    QCOMPARE(run.update.result().port, run.port.name);
    QVERIFY(log.contains(u"OK: the reader runs the new firmware v43."_s));
    QVERIFY(!log.contains(u"hold BOOT"_s, Qt::CaseInsensitive));
    QVERIFY2(!log.contains(u"Reader error"_s), qPrintable(log));
    QVERIFY(run.connection.isOpen());
    QVERIFY(!run.connection.processes()->isActive());
    QCOMPARE(running.count(), 2);
    QVERIFY(!run.update.isRunning());
}

void TestFirmwareUpdate::toolIsEnough()
{
    NEEDS_PORT;
    qunsetenv("FAKE_ESPTOOL_MODE");
    FakeFwReader reader;
    Run run(&reader);
    QVERIFY(run.connectReader());
    QVERIFY(run.update.start(run.request(write(u"fw.bin"_s, fakeImage(fakeApp(3000))))));
    QTRY_COMPARE_WITH_TIMEOUT(run.finished.count(), 1, 20000);
    QVERIFY(run.finished.at(0).at(0).toBool());
    QCOMPARE(reader.starts, 0);
}

// The tool never starts: still connected
void TestFirmwareUpdate::noTemporaryFolder()
{
    NEEDS_PORT;
    FakeFwReader reader;
    Run run(&reader);
    QVERIFY(run.connectReader());
    const QString file = write(u"fw.bin"_s, fakeImage(fakeApp(3000)));
    const auto restore = qScopeGuard([before = qgetenv("TMPDIR")] {
        if (before.isEmpty())
            qunsetenv("TMPDIR");
        else
            qputenv("TMPDIR", before);
    });
    qputenv("TMPDIR", "/no/such/folder");
    QVERIFY(run.update.start(run.request(file)));
    QCOMPARE(run.finished.count(), 1);
    QVERIFY(!run.finished.at(0).at(0).toBool());
    QCOMPARE(run.update.result().code, u"flash_failed"_s);
    QCOMPARE(run.update.result().message,
             u"Flashing failed: No files can be written to the temporary folder /no/such/folder."_s);
    QVERIFY(!run.connection.processes()->isActive());
    QVERIFY(run.connection.isOpen());
    QTRY_VERIFY(run.connection.readerInfo().isValid());
    QCOMPARE(reader.starts, 0);
}

void TestFirmwareUpdate::oldFirmwareNeedsBoot()
{
    NEEDS_PORT;
    FakeFwReader reader;
    reader.updates = false;
    Run run(&reader);
    const QString file = write(u"fw.bin"_s, fakeImage(fakeApp(3000)));
    // Not known before: asked once
    QVERIFY(run.update.start(run.request(file)));
    QTRY_COMPARE_WITH_TIMEOUT(run.finished.count(), 1, 20000);
    QVERIFY(!run.finished.at(0).at(0).toBool());
    QCOMPARE(run.update.result().code, u"flash_failed"_s);
    QVERIFY2(run.log.last().startsWith(u"Flashing failed: A fatal error occurred: Failed to connect"_s),
             qPrintable(run.log.last()));
    QVERIFY(run.log.last().contains(u"hold BOOT"_s, Qt::CaseInsensitive));
    QVERIFY(!run.connection.processes()->isActive());
    // Known: not asked again
    run.connection.close();
    QVERIFY(run.connectReader());
    QVERIFY(run.update.start(run.request(file)));
    QTRY_COMPARE_WITH_TIMEOUT(run.finished.count(), 2, 2000);
    QCOMPARE(run.update.result().code, u"flash_failed"_s);
    QVERIFY(!run.connection.isOpen());
    // No answer at all
    reader.mute = true;
    QVERIFY(run.update.start(run.request(file)));
    QTRY_COMPARE_WITH_TIMEOUT(run.finished.count(), 3, 20000);
    QCOMPARE(run.update.result().code, u"flash_failed"_s);
    QCOMPARE(reader.starts, 0);
}

// Broken off while it writes: no working firmware
void TestFirmwareUpdate::toolHasWritten()
{
    NEEDS_PORT;
    qputenv("FAKE_ESPTOOL_MODE", "broken-off");
    FakeFwReader reader;
    Run run(&reader);
    QVERIFY(run.connectReader());
    QVERIFY(run.update.start(run.request(write(u"fw.bin"_s, fakeImage(fakeApp(3000))))));
    QTRY_COMPARE_WITH_TIMEOUT(run.finished.count(), 1, 20000);
    QCOMPARE(run.update.result().code, u"flash_failed"_s);
    QCOMPARE(reader.starts, 0);
    QVERIFY(run.log.last().contains(u"hold BOOT"_s, Qt::CaseInsensitive));
}

void TestFirmwareUpdate::withoutTool()
{
    NEEDS_PORT;
    qputenv("OMNISPOOL_ESPTOOL", "/no/such/esptool");
    FakeFwReader reader;
    Run run(&reader);
    const QString file = write(u"fw.bin"_s, fakeImage(fakeApp(3000)));
    QVERIFY(!run.update.start(run.request(file)));
    QCOMPARE(run.update.result().code, u"no_esptool"_s);
    QVERIFY(run.connectReader());
    QVERIFY(run.update.start(run.request(file)));
    QTRY_COMPARE_WITH_TIMEOUT(run.finished.count(), 1, 20000);
    QVERIFY2(run.finished.at(0).at(0).toBool(), qPrintable(run.log.join(u'\n')));
    QCOMPARE(run.update.result().readerFw, 43);
    // A file that is no image: nothing sent
    const int starts = reader.starts;
    QVERIFY(run.update.start(run.request(write(u"bad.bin"_s, "x"))));
    QTRY_COMPARE_WITH_TIMEOUT(run.finished.count(), 2, 20000);
    QCOMPARE(run.update.result().code, u"flash_failed"_s);
    QVERIFY(run.log.last().contains(u"The file is not a complete firmware image."_s));
    QVERIFY(run.log.last().endsWith(u"The reader keeps its firmware."_s));
    QCOMPARE(reader.starts, starts);
}

// Old partition table: only the boot loader changes
void TestFirmwareUpdate::noRoom()
{
    NEEDS_PORT;
    FakeFwReader reader;
    reader.room = 1000;
    Run run(&reader);
    const QString file = write(u"fw.bin"_s, fakeImage(fakeApp(3000)));
    QVERIFY(run.update.start(run.request(file)));
    QTRY_COMPARE_WITH_TIMEOUT(run.finished.count(), 1, 20000);
    QCOMPARE(run.update.result().code, u"flash_failed"_s);
    const QString text = u"Flashing failed: The board has no room for a second firmware.\nThe reader keeps its firmware.\n"_s;
    QCOMPARE(run.log.last(), text + FirmwareFlasher::preparation(u"esp32"_s, true));
    QVERIFY(run.log.last().contains(u"Hold BOOT"_s));
    // No boot loader without esptool
    qputenv("OMNISPOOL_ESPTOOL", "/no/such/esptool");
    QVERIFY(run.update.start(run.request(file)));
    QTRY_COMPARE_WITH_TIMEOUT(run.finished.count(), 2, 20000);
    QCOMPARE(run.log.last(), text + u"esptool not found. Install esptool 5 or newer."_s);
    // The next failure has another reason, no code
    reader.room = 0x1E0000;
    connect(&run.update, &FirmwareUpdate::progress, &run.update, [&] { run.connection.close(); });
    QVERIFY(run.update.start(run.request(write(u"fw.bin"_s, fakeImage(fakeApp(30000))))));
    QTRY_COMPARE_WITH_TIMEOUT(run.finished.count(), 3, 20000);
    QVERIFY2(run.log.last().contains(u"The connection to the reader was lost."_s), qPrintable(run.log.last()));
    QVERIFY(run.log.last().endsWith(u"The reader keeps its firmware."_s));
}

// Its fault is not a missing button
void TestFirmwareUpdate::badFile()
{
    NEEDS_PORT;
    FakeFwReader reader;
    Run run(&reader);
    QVERIFY(run.update.start(run.request(write(u"bad.bin"_s, fakeImage(fakeApp(3000)).chopped(1)))));
    QTRY_COMPARE_WITH_TIMEOUT(run.finished.count(), 1, 20000);
    QCOMPARE(run.update.result().code, u"flash_failed"_s);
    QCOMPARE(run.log.last(), u"Flashing failed: The file is not a complete firmware image.\nThe reader keeps its firmware."_s);
    QCOMPARE(reader.starts, 0);
    QVERIFY(!run.connection.processes()->isActive());
}

// It did not start: the boot loader returned
void TestFirmwareUpdate::comesBackWithOldFirmware()
{
    NEEDS_PORT;
    FakeFwReader reader;
    reader.nextFw = 42;
    Run run(&reader);
    QVERIFY(run.update.start(run.request(write(u"fw.bin"_s, fakeImage(fakeApp(3000))))));
    QTRY_COMPARE_WITH_TIMEOUT(run.finished.count(), 1, 20000);
    QCOMPARE(run.update.result().code, u"version_mismatch"_s);
    QCOMPARE(run.update.result().readerFw, 42);
}

void TestFirmwareUpdate::neverReports()
{
    NEEDS_PORT;
    FakeFwReader reader;
    reader.restarts = false;
    Run run(&reader);
    QVERIFY(run.connectReader());
    const QMetaObject::Connection mute =
        connect(&run.update, &FirmwareUpdate::progress, &reader, [&](int percent) { reader.mute = percent == 100; });
    QVERIFY(run.update.start(run.request(write(u"fw.bin"_s, fakeImage(fakeApp(3000))))));
    QTRY_COMPARE_WITH_TIMEOUT(run.finished.count(), 1, 40000);
    disconnect(mute);
    QVERIFY(run.finished.at(0).at(0).toBool());
    QCOMPARE(run.update.result().readerFw, -1);
    QVERIFY(run.log.last().contains(u"has not reported yet"_s));
    QVERIFY(!run.connection.processes()->isActive());
}

void TestFirmwareUpdate::cancelWhileSending()
{
    NEEDS_PORT;
    FakeFwReader reader;
    Run run(&reader);
    QVERIFY(run.connectReader());
    connect(&run.update, &FirmwareUpdate::progress, &run.update, [&](int percent) {
        if (percent > 30)
            run.update.cancel();
    });
    const QString file = write(u"fw.bin"_s, fakeImage(fakeApp(30000)));
    QVERIFY(run.update.start(run.request(file)));
    QTRY_COMPARE_WITH_TIMEOUT(run.finished.count(), 1, 20000);
    QCOMPARE(run.update.result().code, u"cancelled"_s);
    QCOMPARE(run.log.last(), u"Flashing cancelled. The reader keeps its firmware."_s);
    QCOMPARE(reader.stops, 1);
    QVERIFY(run.connection.isOpen());
    // While the tool runs
    qputenv("FAKE_ESPTOOL_MODE", "hang");
    QVERIFY(run.update.start(run.request(file)));
    QTRY_VERIFY(run.update.flasher()->isRunning());
    run.update.cancel();
    QTRY_COMPARE_WITH_TIMEOUT(run.finished.count(), 2, 20000);
    QCOMPARE(run.update.result().code, u"cancelled"_s);
    QVERIFY(run.log.last().contains(u"may have no working firmware"_s));
}

// No boot loader, the running firmware silent yet
void TestFirmwareUpdate::cancelWhileAsking()
{
    NEEDS_PORT;
    FakeFwReader reader;
    reader.mute = true;
    Run run(&reader);
    QVERIFY(run.update.start(run.request(write(u"fw.bin"_s, fakeImage(fakeApp(30000))))));
    QTRY_VERIFY(run.connection.isOpen());
    run.update.cancel();
    QCOMPARE(run.finished.count(), 1);
    QCOMPARE(run.update.result().code, u"cancelled"_s);
    QCOMPARE(run.log.last(), u"Flashing cancelled. The reader keeps its firmware."_s);
    QCOMPARE(reader.starts, 0);
}

void TestFirmwareUpdate::questionWithoutButtons()
{
    FirmwareUpdate::Request r{u"esp32"_s, u"ESP32"_s, u"COM3"_s, {u"fw.bin"_s, 43, 22}};
    // Only after a failure
    QVERIFY(!FirmwareUpdate::question(r).contains(u"BOOT"_s));
    QVERIFY(FirmwareFlasher::preparation(r.mcu, true).contains(u"Hold BOOT"_s));
    r.takesIt = true;
    QVERIFY(!FirmwareUpdate::question(r).contains(u"BOOT"_s));
    QVERIFY(FirmwareUpdate::question(r).startsWith(u"Write the OmniSpool firmware v43"_s));
}

QTEST_GUILESS_MAIN(TestFirmwareUpdate)
#include "tst_firmwareupdate.moc"

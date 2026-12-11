#include "core/firmwareflasher.h"

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

class TestFirmwareFlasher : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void canFlash();
    void argumentsForD1Mini();
    void argumentsForEsp32();
    void argumentsRejectInvalid();
    void progressPercent_data();
    void progressPercent();
    void stepText_data();
    void stepText();
    void portLocation();
    void bundledFirmware();
    void bundledFirmwareRejectsInvalid_data();
    void bundledFirmwareRejectsInvalid();
    void bundledFirmwareForEsp32();
    void findEsptoolFromEnvironment();
    void flashSucceeds();
    void flashFails();
    void startRejectsInvalid();
    void startFailsForNonProgram();

private:
    void writeFirmware(const QByteArray &json, bool withBin = true,
                       const QString &mcuId = u"esp8266_d1mini"_s);
    QStringList writtenArguments() const;

    QTemporaryDir m_dir;
};

void TestFirmwareFlasher::init()
{
    QVERIFY(m_dir.isValid());
    QDir(m_dir.path()).removeRecursively();
    QDir().mkpath(m_dir.path());
    qputenv("OMNISPOOL_FIRMWARE_DIR", QDir::toNativeSeparators(m_dir.path()).toUtf8());
    qputenv("OMNISPOOL_ESPTOOL", FAKE_ESPTOOL);
    qputenv("FAKE_ESPTOOL_ARGS", QDir::toNativeSeparators(m_dir.filePath(u"args.txt"_s)).toUtf8());
    qunsetenv("FAKE_ESPTOOL_MODE");
}

void TestFirmwareFlasher::cleanup()
{
    for (const char *name : {"OMNISPOOL_FIRMWARE_DIR", "OMNISPOOL_ESPTOOL", "FAKE_ESPTOOL_ARGS",
                             "FAKE_ESPTOOL_MODE"})
        qunsetenv(name);
}

void TestFirmwareFlasher::writeFirmware(const QByteArray &json, bool withBin,
                                        const QString &mcuId)
{
    if (withBin) {
        QFile bin(m_dir.filePath(u"OmniSpool-%1.bin"_s.arg(mcuId)));
        QVERIFY(bin.open(QIODevice::WriteOnly));
        bin.write(QByteArray(16, '\xE9'));
    }
    QFile meta(m_dir.filePath(u"OmniSpool-%1.json"_s.arg(mcuId)));
    QVERIFY(meta.open(QIODevice::WriteOnly));
    meta.write(json);
}

QStringList TestFirmwareFlasher::writtenArguments() const
{
    QFile f(m_dir.filePath(u"args.txt"_s));
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(f.readAll()).split(u'\n', Qt::SkipEmptyParts);
}

void TestFirmwareFlasher::canFlash()
{
    QVERIFY(FirmwareFlasher::canFlash(u"esp8266_d1mini"_s));
    for (const QString &id : {u"esp32"_s, u"esp32s2"_s, u"esp32s3"_s, u"esp32c3"_s, u"esp32c5"_s,
                              u"esp32c6"_s, u"esp32h2"_s, u"esp32p4"_s, u"esp32s31"_s})
        QVERIFY2(FirmwareFlasher::canFlash(id), qPrintable(id));
    // Not built by the Arduino core, other families
    for (const QString &id : {u"esp32c2"_s, u"esp32c61"_s, u"ESP32"_s, u"esp8266"_s,
                              u"rp2040"_s, QString()})
        QVERIFY2(!FirmwareFlasher::canFlash(id), qPrintable(id));
}

void TestFirmwareFlasher::argumentsForD1Mini()
{
    const QStringList expected{u"--chip"_s, u"esp8266"_s, u"--port"_s, u"/dev/ttyUSB0"_s,
                               u"--baud"_s, u"921600"_s, u"--before"_s, u"default-reset"_s,
                               u"--after"_s, u"hard-reset"_s, u"write-flash"_s, u"0x0"_s,
                               u"/tmp/fw.bin"_s};
    QCOMPARE(FirmwareFlasher::arguments(u"esp8266_d1mini"_s, u"/dev/ttyUSB0"_s, u"/tmp/fw.bin"_s),
             expected);
}

void TestFirmwareFlasher::argumentsForEsp32()
{
    const QStringList expected{u"--chip"_s, u"esp32s3"_s, u"--port"_s, u"COM7"_s,
                               u"--baud"_s, u"921600"_s, u"--before"_s, u"default-reset"_s,
                               u"--after"_s, u"hard-reset"_s, u"write-flash"_s, u"-z"_s,
                               u"--flash-mode"_s, u"keep"_s, u"--flash-freq"_s, u"keep"_s,
                               u"--flash-size"_s, u"keep"_s, u"0x0"_s, u"fw.bin"_s};
    QCOMPARE(FirmwareFlasher::arguments(u"esp32s3"_s, u"COM7"_s, u"fw.bin"_s), expected);
    QCOMPARE(FirmwareFlasher::arguments(u"esp32s31"_s, u"COM7"_s, u"fw.bin"_s).at(1),
             u"esp32s31"_s);
}

void TestFirmwareFlasher::argumentsRejectInvalid()
{
    QVERIFY(FirmwareFlasher::arguments(u"esp32c2"_s, u"COM3"_s, u"fw.bin"_s).isEmpty());
    QVERIFY(FirmwareFlasher::arguments(u"esp32"_s, QString(), u"fw.bin"_s).isEmpty());
    QVERIFY(FirmwareFlasher::arguments(u"esp8266_d1mini"_s, QString(), u"fw.bin"_s).isEmpty());
    QVERIFY(FirmwareFlasher::arguments(u"esp8266_d1mini"_s, u"COM3"_s, QString()).isEmpty());
}

void TestFirmwareFlasher::progressPercent_data()
{
    QTest::addColumn<QString>("line");
    QTest::addColumn<int>("percent");
    QTest::newRow("start") << u"Writing at 0x00000000 [     ]   0.0% 0/1024 bytes..."_s << 0;
    QTest::newRow("half") << u"Writing at 0x00000200 [==>  ]  45.7% 468/1024 bytes..."_s << 45;
    QTest::newRow("done") << u"Writing at 0x00000400 [=====] 100.0% 1024/1024 bytes..."_s << 100;
    QTest::newRow("integer") << u"Uploading stub 37%"_s << 37;
    QTest::newRow("none") << u"Hash of data verified."_s << -1;
    QTest::newRow("bytes") << u"Wrote 1024 bytes at 0x00000000 in 0.1 seconds."_s << -1;
    QTest::newRow("over 100") << u"Something 150%"_s << -1;
    QTest::newRow("empty") << QString() << -1;
}

void TestFirmwareFlasher::progressPercent()
{
    QFETCH(QString, line);
    QFETCH(int, percent);
    QCOMPARE(FirmwareFlasher::progressPercent(line), percent);
}

// Lines as esptool 5.7.0 prints them
void TestFirmwareFlasher::stepText_data()
{
    QTest::addColumn<QString>("line");
    QTest::addColumn<QString>("step");
    const QString connect = u"Connect to the controller"_s;
    const QString stub = u"Start the flasher stub"_s;
    const QString erase = u"Erase the flash memory"_s;
    const QString restart = u"Restart the controller"_s;
    QTest::newRow("connecting") << u"Connecting...."_s << connect;
    QTest::newRow("connecting long") << u"Connecting.............."_s << connect;
    QTest::newRow("detect") << u"Detecting chip type... ESP8266"_s << u"Detect the chip"_s;
    QTest::newRow("upload stub") << u"Uploading stub flasher..."_s << stub;
    QTest::newRow("run stub") << u"Running stub flasher..."_s << stub;
    QTest::newRow("baud") << u"Changing baud rate to 921600..."_s << u"Change the transfer speed"_s;
    QTest::newRow("flash size") << u"Configuring flash size..."_s << u"Configure the flash memory"_s;
    QTest::newRow("erase range") << u"Flash will be erased from 0x00000000 to 0x0004bfff..."_s << erase;
    QTest::newRow("erase rom") << u"Erasing flash..."_s << erase;
    QTest::newRow("write") << u"Writing at 0x00000200 [==>  ]  45.7% 468/1024 bytes..."_s
                           << u"Write the firmware"_s;
    QTest::newRow("verify") << u"Verifying written data..."_s << u"Verify the written data"_s;
    QTest::newRow("usb reconnect") << u"Waiting for the chip to reconnect"_s
                                   << u"Wait for the chip to reconnect"_s;
    QTest::newRow("hard reset") << u"Hard resetting via RTS pin..."_s << restart;
    QTest::newRow("soft reset") << u"Soft resetting..."_s << restart;
    QTest::newRow("leaving") << u"Leaving..."_s << restart;
    // No phase of its own
    QTest::newRow("empty") << QString() << QString();
    QTest::newRow("version") << u"esptool v5.7.0"_s << QString();
    QTest::newRow("stub running") << u"Stub flasher running."_s << QString();
    QTest::newRow("changed") << u"Changed."_s << QString();
    QTest::newRow("hash") << u"Hash of data verified."_s << QString();
    QTest::newRow("wrote") << u"Wrote 1024 bytes at 0x00000000 in 0.1 seconds."_s << QString();
    QTest::newRow("lower case") << u"connecting...."_s << QString();
    QTest::newRow("not at start") << u"ERROR: Connecting failed"_s << QString();
    QTest::newRow("other percent") << u"Uploading stub 37%"_s << QString();
}

void TestFirmwareFlasher::stepText()
{
    QFETCH(QString, line);
    QFETCH(QString, step);
    QCOMPARE(FirmwareFlasher::stepText(line), step);
}

void TestFirmwareFlasher::portLocation()
{
#ifdef Q_OS_WIN
    QCOMPARE(FirmwareFlasher::portLocation(u"OMNISPOOL_NO_PORT"_s), u"OMNISPOOL_NO_PORT"_s);
#else
    QCOMPARE(FirmwareFlasher::portLocation(u"OMNISPOOL_NO_PORT"_s), u"/dev/OMNISPOOL_NO_PORT"_s);
    QCOMPARE(FirmwareFlasher::portLocation(u"/dev/OMNISPOOL_NO_PORT"_s), u"/dev/OMNISPOOL_NO_PORT"_s);
#endif
}

void TestFirmwareFlasher::bundledFirmware()
{
    writeFirmware(R"({"mcu":"esp8266_d1mini","fw":14,"proto":5})");
    const FirmwareFlasher::Firmware fw = FirmwareFlasher::bundledFirmware(u"esp8266_d1mini"_s);
    QCOMPARE(fw.path, QDir(m_dir.path()).filePath(u"OmniSpool-esp8266_d1mini.bin"_s));
    QCOMPARE(fw.fw, 14);
    QCOMPARE(fw.proto, 5);
    QVERIFY(FirmwareFlasher::bundledFirmware(u"esp32"_s).path.isEmpty());
}

void TestFirmwareFlasher::bundledFirmwareRejectsInvalid_data()
{
    QTest::addColumn<QByteArray>("json");
    QTest::addColumn<bool>("withBin");
    QTest::newRow("no bin") << QByteArray(R"({"mcu":"esp8266_d1mini","fw":14,"proto":5})") << false;
    QTest::newRow("other mcu") << QByteArray(R"({"mcu":"esp32","fw":14,"proto":5})") << true;
    QTest::newRow("fw 0") << QByteArray(R"({"mcu":"esp8266_d1mini","fw":0,"proto":5})") << true;
    QTest::newRow("fw text") << QByteArray(R"({"mcu":"esp8266_d1mini","fw":"14","proto":5})") << true;
    QTest::newRow("no proto") << QByteArray(R"({"mcu":"esp8266_d1mini","fw":14})") << true;
    QTest::newRow("broken") << QByteArray("{\"mcu\":") << true;
}

void TestFirmwareFlasher::bundledFirmwareRejectsInvalid()
{
    QFETCH(QByteArray, json);
    QFETCH(bool, withBin);
    writeFirmware(json, withBin);
    QVERIFY(FirmwareFlasher::bundledFirmware(u"esp8266_d1mini"_s).path.isEmpty());
}

void TestFirmwareFlasher::bundledFirmwareForEsp32()
{
    writeFirmware(R"({"mcu":"esp32s3","fw":14,"proto":5})", true, u"esp32s3"_s);
    const FirmwareFlasher::Firmware fw = FirmwareFlasher::bundledFirmware(u"esp32s3"_s);
    QCOMPARE(fw.path, QDir(m_dir.path()).filePath(u"OmniSpool-esp32s3.bin"_s));
    QCOMPARE(fw.fw, 14);
    // Image of another chip under this name
    writeFirmware(R"({"mcu":"esp32","fw":14,"proto":5})", true, u"esp32c3"_s);
    QVERIFY(FirmwareFlasher::bundledFirmware(u"esp32c3"_s).path.isEmpty());
    QVERIFY(FirmwareFlasher::bundledFirmware(u"esp32c6"_s).path.isEmpty());
}

void TestFirmwareFlasher::findEsptoolFromEnvironment()
{
    QCOMPARE(FirmwareFlasher::findEsptool(), QString::fromLocal8Bit(FAKE_ESPTOOL));
    qputenv("OMNISPOOL_ESPTOOL", QDir::toNativeSeparators(m_dir.filePath(u"missing"_s)).toUtf8());
    QVERIFY(FirmwareFlasher::findEsptool().isEmpty());
}

void TestFirmwareFlasher::flashSucceeds()
{
    FirmwareFlasher flasher;
    QSignalSpy progress(&flasher, &FirmwareFlasher::progress);
    QSignalSpy lines(&flasher, &FirmwareFlasher::outputLine);
    QSignalSpy steps(&flasher, &FirmwareFlasher::step);
    QSignalSpy finished(&flasher, &FirmwareFlasher::finished);
    const QStringList args = FirmwareFlasher::arguments(u"esp8266_d1mini"_s, u"/dev/OMNISPOOL_NO_PORT"_s,
                                                        u"fw.bin"_s);
    QVERIFY(flasher.start(FirmwareFlasher::findEsptool(), args));
    QVERIFY(flasher.isRunning());
    QVERIFY(!flasher.start(FirmwareFlasher::findEsptool(), args));
    QTRY_COMPARE(finished.count(), 1);
    QVERIFY(!flasher.isRunning());
    QCOMPARE(finished.at(0).at(0).toBool(), true);
    QCOMPARE(finished.at(0).at(1).toString(), QString());
    QCOMPARE(writtenArguments(), args);
    QList<int> percents;
    for (const QList<QVariant> &p : progress)
        percents.append(p.at(0).toInt());
    QCOMPARE(percents, (QList<int>{0, 50, 100}));
    QStringList text;
    for (const QList<QVariant> &l : lines)
        text.append(l.at(0).toString());
    QVERIFY(text.contains(u"Hash of data verified."_s));
    QVERIFY(!text.join(u'\n').contains(u'%'));
    // Phases, progress lines included
    QStringList phases;
    for (const QList<QVariant> &st : steps)
        phases.append(st.at(0).toString());
    const QString write = u"Write the firmware"_s;
    QCOMPARE(phases, (QStringList{u"Connect to the controller"_s, write, write, write,
                                  u"Restart the controller"_s}));
}

void TestFirmwareFlasher::flashFails()
{
    qputenv("FAKE_ESPTOOL_MODE", "fail");
    FirmwareFlasher flasher;
    QSignalSpy finished(&flasher, &FirmwareFlasher::finished);
    QVERIFY(flasher.start(FirmwareFlasher::findEsptool(), {u"--chip"_s, u"esp8266"_s}));
    QTRY_COMPARE(finished.count(), 1);
    QCOMPARE(finished.at(0).at(0).toBool(), false);
    QCOMPARE(finished.at(0).at(1).toString(),
             u"ERROR: A fatal error occurred: Could not open /dev/OMNISPOOL_TEST_NO_PORT, "
             "the port is busy or doesn't exist."_s);

    // Without an error line: last line, else exit code
    qputenv("FAKE_ESPTOOL_MODE", "plain");
    QVERIFY(flasher.start(FirmwareFlasher::findEsptool(), {u"--chip"_s, u"esp8266"_s}));
    QTRY_COMPARE(finished.count(), 2);
    QCOMPARE(finished.at(1).at(1).toString(), u"Something else went wrong"_s);
    qputenv("FAKE_ESPTOOL_MODE", "quiet");
    QVERIFY(flasher.start(FirmwareFlasher::findEsptool(), {u"--chip"_s, u"esp8266"_s}));
    QTRY_COMPARE(finished.count(), 3);
    QCOMPARE(finished.at(2).at(0).toBool(), false);
    QCOMPARE(finished.at(2).at(1).toString(), u"esptool ended with code 3."_s);
}

void TestFirmwareFlasher::startRejectsInvalid()
{
    FirmwareFlasher flasher;
    QVERIFY(!flasher.start(QString(), {u"--chip"_s}));
    QVERIFY(!flasher.start(FirmwareFlasher::findEsptool(), {}));
    QVERIFY(!flasher.isRunning());
}

void TestFirmwareFlasher::startFailsForNonProgram()
{
#ifdef Q_OS_UNIX
    // Executable bit, but no program
    const QString path = m_dir.filePath(u"not-a-program"_s);
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("\x01\x02\x03");
    f.close();
    QVERIFY(f.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
    FirmwareFlasher flasher;
    QSignalSpy finished(&flasher, &FirmwareFlasher::finished);
    QVERIFY(flasher.start(path, {u"--chip"_s}));
    QTRY_COMPARE(finished.count(), 1);
    QCOMPARE(finished.at(0).at(0).toBool(), false);
    QVERIFY(finished.at(0).at(1).toString().startsWith(u"esptool could not be started"_s));
    QVERIFY(!flasher.isRunning());
#else
    QSKIP("Needs Unix file permissions");
#endif
}

QTEST_MAIN(TestFirmwareFlasher)
#include "tst_firmwareflasher.moc"

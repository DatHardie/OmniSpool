#include "core/firmwareflasher.h"
#include "core/firmwareupdate.h"
#include "core/protocol.h"
#include "core/readerconnection.h"
#include "core/hardware.h"
#include "loopbackdevice.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QStorageInfo>
#include <QElapsedTimer>
#include <QTemporaryDir>
#include <QTimer>
#include <QTest>
#include <QtEndian>

#include <algorithm>
#include <cerrno>

#ifdef Q_OS_UNIX
#include <signal.h>
#endif
#ifdef Q_OS_LINUX
#include <fcntl.h>
#include <poll.h>
#include <stdlib.h>
#include <unistd.h>
#endif

using namespace Qt::StringLiterals;

static QString findEsptool()
{
    return FirmwareFlasher::findTool(FirmwareFlasher::Tool::Esptool);
}

static QString firstDrive(const QString &mcuId)
{
    return FirmwareFlasher::findUf2Drives(mcuId).value(0);
}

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
    void tools();
    void argumentsForAvr();
    void argumentsUseShippedAvrdudeConfig();
    void fallbackArguments();
    void argumentsForUnoR4();
    void bundledFirmwareForAvr();
    void flashFallsBackToOldBootLoader();
    void mcuForDevice_data();
    void mcuForDevice();
    void arduinoPins();
    void i2cReaderPins_data();
    void i2cReaderPins();
    void pinsWithoutReset_data();
    void pinsWithoutReset();
    void pn5180BusyPin();
    void pn71xxPins();
    void defaultPinsSelectable();
    void st25rPins();
    void readersForChip();
    void readerSetting_data();
    void readerSetting();
    void progressPercent_data();
    void progressPercent();
    void stepText_data();
    void stepText();
    void portLocation();
    void bundledFirmware();
    void bundledFirmwareRejectsInvalid_data();
    void bundledFirmwareRejectsInvalid();
    void missingFirmware();
    void bundledFirmwareForEsp32();
    void repositoryImages();
    void findEsptoolFromEnvironment();
    void flashSucceeds();
    void flashKeepsSettings();
    void flashFails();
    void startRejectsInvalid();
    void startFailsForNonProgram();
    void uf2Chips();
    void uf2Problem_data();
    void uf2Problem();
    void bundledFirmwareForPico();
    void findUf2Drive();
    void flashUf2Succeeds();
    void flashUf2WithoutDrive();
    void flashUf2RejectsWrongImage();
    void flashUf2WriteFails();
    void flashUf2LastBlockBoardBack();
    void cancelFlash();
    void cancelEndsBothProcesses();
    void cancelStubbornTool();
    void startUf2RejectsInvalid();
    void makerBoardTools();
    void argumentsForMakerBoards();
    void toUf2_data();
    void toUf2();
    void toUf2Layout();
    void findUf2DriveForMakerBoards();
    void flashUf2FromBin();
    void flashUf2NrfWithoutDrive();
    void flashUf2NrfByCommand();
    void bundledFirmwareForMakerBoards();
    void makerBoardPins();
    void espReservedPins();
    void toolheadBoards();
    void toolheadPinsMatchFirmware();
    void needsDtr();
    void startToolDfu();
    void startToolTouch();
    void startToolRejectsInvalid();
    void usablePort_data();
    void usablePort();
    void flashUf2OnlyOwnDrive();
    void flashUf2LeavesOtherPort();
    void flashUf2SeveralDrives();
    void flashUf2MountsDrive();
    void dfuReconnectsToNewPort();
    void leonardoBootLoaderPort();
    void updateIgnoresForeignPort();
    void shippedToolsAcceptArguments_data();
    void shippedToolsAcceptArguments();
    void questionShowsPreparation();
    void resetReminderAfterFlash();
    void checkEndsWithConnection();
    void flasherBusyMessage();
    void mcuForReportedBoard();
    void boardGuard();
    void updateOffer_data();
    void updateOffer();
    void updateBoards();
    void versionAfterFlash();

private:
    static QByteArray uf2Block(quint32 family, quint32 flags = 0x2000u,
                               quint32 magic0 = 0x0A324655u);
    QString makeDrive(const QString &name, const QByteArray &boardId);
    QString writeImage(const QByteArray &image);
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
                             "FAKE_ESPTOOL_MODE", "OMNISPOOL_UF2_DRIVES", "OMNISPOOL_AVRDUDE",
                             "OMNISPOOL_DFU_UTIL", "OMNISPOOL_BOSSAC"})
        qunsetenv(name);
    FirmwareFlasher::setPortSource({});
}

// One block as pico-sdk boot/uf2.h describes it
QByteArray TestFirmwareFlasher::uf2Block(quint32 family, quint32 flags, quint32 magic0)
{
    QByteArray b(512, '\0');
    const auto put = [&b](int at, quint32 v) { qToLittleEndian(v, b.data() + at); };
    put(0, magic0);
    put(4, 0x9E5D5157u);
    put(8, flags);
    put(12, 0x10000000u);
    put(16, 256);
    put(24, 1);
    put(28, family);
    put(508, 0x0AB16F30u);
    return b;
}

QString TestFirmwareFlasher::makeDrive(const QString &name, const QByteArray &boardId)
{
    const QString root = m_dir.filePath(name);
    QDir().mkpath(root);
    if (!boardId.isEmpty()) {
        QFile info(QDir(root).filePath(u"INFO_UF2.TXT"_s));
        if (info.open(QIODevice::WriteOnly))
            info.write("UF2 Bootloader v3.0\r\nModel: Raspberry Pi RP2\r\nBoard-ID: " + boardId
                       + "\r\n");
    }
    return root;
}

QString TestFirmwareFlasher::writeImage(const QByteArray &image)
{
    const QString path = m_dir.filePath(u"image.uf2"_s);
    QFile f(path);
    if (f.open(QIODevice::WriteOnly))
        f.write(image);
    return path;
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
    // RP2040/RP2350 via UF2
    QVERIFY(FirmwareFlasher::canFlash(u"rp2040"_s));
    QVERIFY(FirmwareFlasher::canFlash(u"rp2350"_s));
    // Arduino boards: avrdude, dfu-util, bossac
    for (const QString &id : {u"avr"_s, u"atmega2560"_s, u"atmega32u4"_s, u"atmega4809"_s,
                              u"ra4m1"_s, u"ra4m1_wifi"_s})
        QVERIFY2(FirmwareFlasher::canFlash(id), qPrintable(id));
    // Board with its own ESP32 image
    QVERIFY(FirmwareFlasher::canFlash(u"esp32s3_lcdwiki_es3c40p"_s));
    // Not built by the Arduino core, other families
    for (const QString &id : {u"esp32c2"_s, u"esp32c61"_s, u"ESP32"_s, u"esp8266"_s,
                              u"RP2040"_s, u"picow"_s, u"rp2350-riscv"_s, u"atmega328p"_s,
                              u"ATMEGA2560"_s, u"ra4m1-wifi"_s, u"stm32"_s, QString(),
                              u"esp32s3_lcdwiki"_s, u"ESP32S3_LCDWIKI_ES3C40P"_s, u"es3c40p"_s,
                              u"esp32s3_lcdwiki_es3c40p_x"_s, u"esp32s3_bogus"_s})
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
    // Board image: its chip, never the board id
    QCOMPARE(FirmwareFlasher::arguments(u"esp32s3_lcdwiki_es3c40p"_s, u"COM7"_s, u"fw.bin"_s),
             expected);
}

void TestFirmwareFlasher::argumentsRejectInvalid()
{
    QVERIFY(FirmwareFlasher::arguments(u"esp32c2"_s, u"COM3"_s, u"fw.bin"_s).isEmpty());
    QVERIFY(FirmwareFlasher::arguments(u"esp32s3_bogus"_s, u"COM3"_s, u"fw.bin"_s).isEmpty());
    QVERIFY(FirmwareFlasher::arguments(u"esp32s3_lcdwiki_es3c40p"_s, QString(), u"fw.bin"_s).isEmpty());
    QVERIFY(FirmwareFlasher::arguments(u"esp32"_s, QString(), u"fw.bin"_s).isEmpty());
    QVERIFY(FirmwareFlasher::arguments(u"esp8266_d1mini"_s, QString(), u"fw.bin"_s).isEmpty());
    QVERIFY(FirmwareFlasher::arguments(u"esp8266_d1mini"_s, u"COM3"_s, QString()).isEmpty());
    // No esptool for the Pico
    QVERIFY(FirmwareFlasher::arguments(u"rp2040"_s, u"COM3"_s, u"fw.uf2"_s).isEmpty());
}

void TestFirmwareFlasher::tools()
{
    using T = FirmwareFlasher::Tool;
    QCOMPARE(FirmwareFlasher::tool(u"esp8266_d1mini"_s), T::Esptool);
    QCOMPARE(FirmwareFlasher::tool(u"esp32s3_lcdwiki_es3c40p"_s), T::Esptool);
    QCOMPARE(FirmwareFlasher::tool(u"rp2040"_s), T::Uf2);
    QCOMPARE(FirmwareFlasher::tool(u"avr"_s), T::Avrdude);
    QCOMPARE(FirmwareFlasher::tool(u"atmega4809"_s), T::Avrdude);
    QCOMPARE(FirmwareFlasher::tool(u"ra4m1"_s), T::DfuUtil);
    QCOMPARE(FirmwareFlasher::tool(u"ra4m1_wifi"_s), T::Bossac);
    QCOMPARE(FirmwareFlasher::tool(u"bogus"_s), T::None);
    QCOMPARE(FirmwareFlasher::toolName(T::DfuUtil), u"dfu-util"_s);
    QCOMPARE(FirmwareFlasher::toolName(T::Uf2), QString());
    // OMNISPOOL_<NAME> wins; a missing file means none
    qputenv("OMNISPOOL_AVRDUDE", FAKE_ESPTOOL);
    QCOMPARE(FirmwareFlasher::findTool(T::Avrdude), QString::fromUtf8(FAKE_ESPTOOL));
    qputenv("OMNISPOOL_DFU_UTIL", QDir::toNativeSeparators(m_dir.filePath(u"missing"_s)).toUtf8());
    QCOMPARE(FirmwareFlasher::findTool(T::DfuUtil), QString());
    QCOMPARE(FirmwareFlasher::findTool(T::Uf2), QString());
}

void TestFirmwareFlasher::argumentsForAvr()
{
    const QString port = u"/dev/ttyACM0"_s;
    QCOMPARE(FirmwareFlasher::arguments(u"avr"_s, port, u"fw.hex"_s),
             (QStringList{u"-p"_s, u"atmega328p"_s, u"-c"_s, u"arduino"_s, u"-P"_s, port, u"-b"_s,
                          u"115200"_s, u"-D"_s, u"-U"_s, u"flash:w:fw.hex:i"_s}));
    QCOMPARE(FirmwareFlasher::arguments(u"atmega2560"_s, port, u"fw.hex"_s),
             (QStringList{u"-p"_s, u"atmega2560"_s, u"-c"_s, u"wiring"_s, u"-P"_s, port, u"-b"_s,
                          u"115200"_s, u"-D"_s, u"-U"_s, u"flash:w:fw.hex:i"_s}));
    // Leonardo, Nano Every: no avrdude -r
    QCOMPARE(FirmwareFlasher::arguments(u"atmega32u4"_s, port, u"fw.hex"_s),
             (QStringList{u"-p"_s, u"atmega32u4"_s, u"-c"_s, u"avr109"_s, u"-P"_s, port, u"-b"_s,
                          u"57600"_s, u"-D"_s, u"-U"_s, u"flash:w:fw.hex:i"_s}));
    // Nano Every: erase, fuses of the core
    QCOMPARE(FirmwareFlasher::arguments(u"atmega4809"_s, port, u"fw.hex"_s),
             (QStringList{u"-p"_s, u"atmega4809"_s, u"-c"_s, u"jtag2updi"_s, u"-P"_s, port, u"-b"_s,
                          u"115200"_s, u"-e"_s, u"-D"_s, u"-U"_s, u"flash:w:fw.hex:i"_s,
                          u"-U"_s, u"fuse2:w:0x01:m"_s, u"-U"_s, u"fuse5:w:0xC9:m"_s, u"-U"_s,
                          u"fuse8:w:0x00:m"_s}));
    QVERIFY(FirmwareFlasher::arguments(u"avr"_s, QString(), u"fw.hex"_s).isEmpty());
    QVERIFY(FirmwareFlasher::arguments(u"avr"_s, port, QString()).isEmpty());
}

void TestFirmwareFlasher::argumentsUseShippedAvrdudeConfig()
{
    const QString program = m_dir.filePath(u"avrdude/avrdude"_s);
    QDir().mkpath(m_dir.filePath(u"avrdude"_s));
    // No config next to it: avrdude's own default
    QCOMPARE(FirmwareFlasher::arguments(u"avr"_s, u"COM3"_s, u"fw.hex"_s, program).first(), u"-p"_s);
    QFile conf(m_dir.filePath(u"avrdude/avrdude.conf"_s));
    QVERIFY(conf.open(QIODevice::WriteOnly));
    conf.close();
    const QStringList args = FirmwareFlasher::arguments(u"avr"_s, u"COM3"_s, u"fw.hex"_s, program);
    QCOMPARE(args.mid(0, 3), (QStringList{u"-C"_s, conf.fileName(), u"-p"_s}));
}

void TestFirmwareFlasher::fallbackArguments()
{
    QStringList expected = FirmwareFlasher::arguments(u"avr"_s, u"COM3"_s, u"fw.hex"_s);
    expected[expected.indexOf(u"115200"_s)] = u"57600"_s;
    QCOMPARE(FirmwareFlasher::fallbackArguments(u"avr"_s, u"COM3"_s, u"fw.hex"_s), expected);
    for (const QString &id : {u"atmega2560"_s, u"atmega32u4"_s, u"atmega4809"_s, u"ra4m1"_s,
                              u"esp8266_d1mini"_s, u"bogus"_s})
        QVERIFY2(FirmwareFlasher::fallbackArguments(id, u"COM3"_s, u"fw.hex"_s).isEmpty(),
                 qPrintable(id));
    QVERIFY(FirmwareFlasher::fallbackArguments(u"avr"_s, QString(), u"fw.hex"_s).isEmpty());
}

void TestFirmwareFlasher::argumentsForUnoR4()
{
    // Minima: DFU by USB ID, no port needed
    const QStringList dfu{u"--device"_s, u"0x2341:0x0069,:0x0369"_s, u"-D"_s, u"fw.bin"_s,
                          u"-a0"_s, u"-Q"_s};
    QCOMPARE(FirmwareFlasher::arguments(u"ra4m1"_s, QString(), u"fw.bin"_s), dfu);
    QCOMPARE(FirmwareFlasher::arguments(u"ra4m1"_s, u"COM5"_s, u"fw.bin"_s), dfu);
    QCOMPARE(FirmwareFlasher::arguments(u"ra4m1_wifi"_s, u"COM5"_s, u"fw.bin"_s),
             (QStringList{u"-a"_s, u"--port=COM5"_s, u"-U"_s, u"-e"_s, u"-w"_s, u"fw.bin"_s,
                          u"-R"_s}));
    QVERIFY(FirmwareFlasher::arguments(u"ra4m1_wifi"_s, QString(), u"fw.bin"_s).isEmpty());
    QVERIFY(FirmwareFlasher::arguments(u"ra4m1"_s, QString(), QString()).isEmpty());
}

void TestFirmwareFlasher::bundledFirmwareForAvr()
{
    // AVR images are .hex
    writeFirmware(R"({"mcu":"avr","fw":22,"proto":9})", true, u"avr"_s);
    QVERIFY(FirmwareFlasher::bundledFirmware(u"avr"_s).path.isEmpty());
    QFile hex(m_dir.filePath(u"OmniSpool-avr.hex"_s));
    QVERIFY(hex.open(QIODevice::WriteOnly));
    hex.write(":00000001FF\n");
    hex.close();
    const FirmwareFlasher::Firmware fw = FirmwareFlasher::bundledFirmware(u"avr"_s);
    QCOMPARE(fw.path, hex.fileName());
    QCOMPARE(fw.fw, 22);
    // R4: .bin, own image per board
    writeFirmware(R"({"mcu":"ra4m1","fw":22,"proto":9})", true, u"ra4m1_wifi"_s);
    QVERIFY(FirmwareFlasher::bundledFirmware(u"ra4m1_wifi"_s).path.isEmpty());
}

void TestFirmwareFlasher::flashFallsBackToOldBootLoader()
{
    qputenv("FAKE_ESPTOOL_MODE", "fail-115200");
    FirmwareFlasher flasher;
    QSignalSpy lines(&flasher, &FirmwareFlasher::outputLine);
    QSignalSpy finished(&flasher, &FirmwareFlasher::finished);
    const QString port = u"/dev/OMNISPOOL_NO_PORT"_s;
    const QStringList args = FirmwareFlasher::arguments(u"avr"_s, port, u"fw.hex"_s);
    const QStringList second = FirmwareFlasher::fallbackArguments(u"avr"_s, port, u"fw.hex"_s);
    QVERIFY(flasher.start(QString::fromUtf8(FAKE_ESPTOOL), args, second));
    QTRY_COMPARE(finished.count(), 1);
    QCOMPARE(finished.at(0).at(0).toBool(), true);
    QCOMPARE(writtenArguments(), second);
    QStringList text;
    for (const QList<QVariant> &l : lines)
        text.append(l.at(0).toString());
    QVERIFY2(text.join(u'\n').contains(u"trying the older boot loader settings"_s),
             qPrintable(text.join(u'\n')));
    // Without a second try the error stays
    QVERIFY(flasher.start(QString::fromUtf8(FAKE_ESPTOOL), args));
    QTRY_COMPARE(finished.count(), 2);
    QCOMPARE(finished.at(1).at(0).toBool(), false);
    QCOMPARE(finished.at(1).at(1).toString(), u"avrdude error: programmer is not responding"_s);
}

void TestFirmwareFlasher::mcuForDevice_data()
{
    QTest::addColumn<QString>("reported");
    QTest::addColumn<int>("pid");
    QTest::addColumn<QString>("id");
    QTest::addColumn<int>("vid");
    // Maker boards: USB ID of the sketch (boards.txt)
    QTest::newRow("feather m0") << u"SAMD21"_s << 0x801b << u"samd21_feather_m0"_s << 0x239a;
    QTest::newRow("qt py m0") << u"samd21"_s << 0x80cb << u"samd21_qtpy_m0"_s << 0x239a;
    QTest::newRow("xiao samd21") << u"SAMD21"_s << 0x802f << u"samd21_xiao"_s << 0x2886;
    QTest::newRow("mkr wifi 1010") << u"SAMD21"_s << 0x8054 << u"samd21_mkrwifi1010"_s << 0x2341;
    QTest::newRow("nano 33 iot") << u"SAMD21"_s << 0x8057 << u"samd21_nano33iot"_s << 0x2341;
    QTest::newRow("feather m4") << u"SAMD51"_s << 0x8022 << u"samd51_feather_m4"_s << 0x239a;
    QTest::newRow("itsybitsy m4") << u"SAMD51"_s << 0x802b << u"samd51_itsybitsy_m4"_s << 0x239a;
    QTest::newRow("metro m4") << u"SAMD51"_s << 0x8020 << u"samd51_metro_m4"_s << 0x239a;
    QTest::newRow("feather nrf52840") << u"NRF52840"_s << 0x8029 << u"nrf52840_feather"_s << 0x239a;
    QTest::newRow("xiao nrf52840") << u"NRF52840"_s << 0x8044 << u"nrf52840_xiao"_s << 0x2886;
    QTest::newRow("due") << u"SAM3X8E"_s << 0x003d << u"sam3x8e"_s << 0x2341;
    QTest::newRow("due other port") << u"SAM3X8E"_s << 0 << u"sam3x8e"_s << 0;
    QTest::newRow("black pill f401") << u"STM32F401"_s << 0x5740 << u"stm32f401_blackpill"_s << 0x0483;
    QTest::newRow("black pill f411") << u"STM32F411"_s << 0 << u"stm32f411_blackpill"_s << 0;
    // Several boards per chip: unknown USB ID tells nothing
    QTest::newRow("samd21 clone") << u"SAMD21"_s << 0x8054 << QString() << 0x1234;
    QTest::newRow("samd51 boot loader") << u"SAMD51"_s << 0x0022 << QString() << 0x239a;
    QTest::newRow("nrf52840 no usb") << u"NRF52840"_s << 0 << QString() << 0;
    QTest::newRow("wrong chip") << u"SAMD51"_s << 0x801b << QString() << 0x239a;
    QTest::newRow("stm32 other") << u"STM32G0B1"_s << 0x5740 << QString() << 0x0483;
    // Toolhead boards: one board per chip, or several
    QTest::newRow("h36 v2") << u"STM32G431"_s << 0x5740 << u"stm32g431_fysetc_h36_v2"_s << 0x0483;
    QTest::newRow("ebb pro no usb") << u"STM32H723"_s << 0 << u"stm32h723_btt_ebb_pro"_s << 0;
    QTest::newRow("rp2040 toolhead") << u"RP2040"_s << 0xf00a << QString() << 0x2e8a;
    QTest::newRow("pico") << u"RP2040"_s << 0x000a << u"rp2040"_s << 0x2e8a;
    QTest::newRow("pico no usb") << u"RP2040"_s << 0 << u"rp2040"_s << 0;
    QTest::newRow("pico 2") << u"RP2350"_s << 0x000f << u"rp2350"_s << 0x2e8a;
    QTest::newRow("esp8266") << u"ESP8266"_s << 0 << u"esp8266_d1mini"_s << 0;
    QTest::newRow("esp32-s3") << u"ESP32-S3"_s << 0 << u"esp32s3"_s << 0;
    QTest::newRow("uno") << u"ATMEGA328P"_s << 0 << u"avr"_s << 0;
    QTest::newRow("mega") << u"ATMEGA2560"_s << 0 << u"atmega2560"_s << 0;
    QTest::newRow("leonardo") << u"ATMEGA32U4"_s << 0x8036 << u"atmega32u4"_s << 0;
    QTest::newRow("nano every") << u"ATMEGA4809"_s << 0 << u"atmega4809"_s << 0;
    QTest::newRow("r4 minima") << u"RA4M1"_s << 0x0069 << u"ra4m1"_s << 0;
    QTest::newRow("r4 unknown port") << u"RA4M1"_s << 0 << u"ra4m1"_s << 0;
    QTest::newRow("r4 wifi") << u"RA4M1"_s << 0x1002 << u"ra4m1_wifi"_s << 0;
    QTest::newRow("r4 wifi boot") << u"RA4M1"_s << 0x006D << u"ra4m1_wifi"_s << 0;
    QTest::newRow("unknown") << u"ATMEGA8"_s << 0 << QString() << 0;
    QTest::newRow("empty") << QString() << 0 << QString() << 0;
}

void TestFirmwareFlasher::mcuForDevice()
{
    QFETCH(QString, reported);
    QFETCH(int, pid);
    QFETCH(QString, id);
    QFETCH(int, vid);
    const QStringList ids = hw::mcuCandidates(reported, quint16(pid), quint16(vid));
    QCOMPARE(ids.size() == 1 ? ids.first() : QString(), id);
}

void TestFirmwareFlasher::i2cReaderPins_data()
{
    QTest::addColumn<QString>("mcu");
    QTest::addColumn<int>("sda");
    QTest::addColumn<int>("scl");
    QTest::addColumn<bool>("fixed");
    // Wire defaults of the cores (pins_arduino.h)
    QTest::newRow("ESP8266") << u"esp8266_d1mini"_s << 4 << 5 << false;
    QTest::newRow("ESP32") << u"esp32"_s << 21 << 22 << false;
    QTest::newRow("ESP32-C5") << u"esp32c5"_s << 0 << 1 << false;
    QTest::newRow("ESP32-C6") << u"esp32c6"_s << 23 << 22 << false;
    QTest::newRow("RP2350") << u"rp2350"_s << 4 << 5 << false;
    QTest::newRow("Uno R4 WiFi: core pins only") << u"ra4m1_wifi"_s << 18 << 19 << true;
    QTest::newRow("Uno: no I2C firmware") << u"avr"_s << -1 << -1 << true;
    QTest::newRow("unknown chip") << u"z80"_s << -1 << -1 << true;
}

void TestFirmwareFlasher::i2cReaderPins()
{
    QFETCH(QString, mcu);
    QFETCH(int, sda);
    QFETCH(int, scl);
    QFETCH(bool, fixed);
    const QList<hw::PinRole> roles = hw::readerPins(mcu, u"rfid2"_s);
    QCOMPARE(hw::readerPins(mcu, u"rfid2"_s, hw::BusI2c).size(), roles.size());
    if (sda < 0) {
        QVERIFY(roles.isEmpty());
        QVERIFY(hw::readerPins(mcu, u"rc522"_s, hw::BusI2c).isEmpty());
        return;
    }
    QCOMPARE(roles.size(), 2);
    QCOMPARE(roles[0].role, u"SDA"_s);
    QCOMPARE(roles[0].defaultGpio, sda);
    QCOMPARE(roles[1].role, u"SCL"_s);
    QCOMPARE(roles[1].defaultGpio, scl);
    QCOMPARE(roles[0].fixed, fixed);
    QCOMPARE(roles[1].fixed, fixed);
    QVERIFY(hw::readerPins(mcu, u"rfid2"_s, hw::BusSpi).isEmpty()); // module is I2C only
    // RC522 on I2C: same pins plus RST
    const QList<hw::PinRole> rc = hw::readerPins(mcu, u"rc522"_s, hw::BusI2c);
    QCOMPARE(rc.size(), 3);
    QCOMPARE(rc[2].role, u"RST"_s);
    QCOMPARE(rc[2].defaultGpio, hw::readerPins(mcu, u"rc522"_s, hw::BusSpi)[1].defaultGpio);
}

void TestFirmwareFlasher::pinsWithoutReset_data()
{
    QTest::addColumn<QString>("reader");
    QTest::newRow("PN532") << u"pn532"_s;
    QTest::newRow("CLRC663") << u"clrc663"_s;
}

// PN532 RSTPD_N and CLRC663 PDOWN stay off the app
void TestFirmwareFlasher::pinsWithoutReset()
{
    QFETCH(QString, reader);
    const auto same = [](const QList<hw::PinRole> &a, const QList<hw::PinRole> &b) {
        if (a.size() != b.size())
            return false;
        for (qsizetype i = 0; i < a.size(); ++i) {
            if (a[i].role != b[i].role || a[i].defaultGpio != b[i].defaultGpio
                || a[i].fixed != b[i].fixed)
                return false;
        }
        return true;
    };
    const QStringList avr{u"avr"_s, u"atmega2560"_s, u"atmega32u4"_s, u"atmega4809"_s};
    int boards = 0;
    for (const hw::Mcu &m : hw::mcus()) {
        const QList<hw::PinRole> spi = hw::readerPins(m.id, reader, hw::BusSpi);
        const QList<hw::PinRole> i2c = hw::readerPins(m.id, reader, hw::BusI2c);
        if (avr.contains(m.id)) { // firmware: MFRC522 on SPI only
            QVERIFY2(spi.isEmpty() && i2c.isEmpty(), qPrintable(m.id));
            continue;
        }
        // RC522 pins without RST
        QList<hw::PinRole> rc = hw::readerPins(m.id, u"rc522"_s, hw::BusSpi);
        rc.removeIf([](const hw::PinRole &r) { return r.role == u"RST"_s; });
        QVERIFY2(same(spi, rc), qPrintable(m.id));
        // RFID2 pins: SDA and SCL
        QVERIFY2(same(i2c, hw::readerPins(m.id, u"rfid2"_s, hw::BusI2c)), qPrintable(m.id));
        boards += !spi.isEmpty() || !i2c.isEmpty();
    }
    QVERIFY(boards > 40);
    const QList<hw::PinRole> d1 = hw::readerPins(u"esp8266_d1mini"_s, reader);
    QCOMPARE(d1.size(), 4); // SS, SCK, MOSI, MISO
    QCOMPARE(d1[0].role, u"SDA / SS"_s);
    QCOMPARE(d1[0].defaultGpio, 15);
}

// BUSY: first pin without another role, no boot pin
void TestFirmwareFlasher::pn5180BusyPin()
{
    int boards = 0;
    for (const hw::Mcu &m : hw::mcus()) {
        const QList<hw::PinRole> roles = hw::readerPins(m.id, u"pn5180"_s, hw::BusSpi);
        QVERIFY2(hw::readerPins(m.id, u"pn5180"_s, hw::BusI2c).isEmpty(), qPrintable(m.id));
        if (roles.isEmpty())
            continue;
        ++boards;
        QStringList names;
        int busy = -2;
        for (const hw::PinRole &r : roles) {
            names << r.role;
            if (r.role == u"BUSY"_s)
                busy = r.defaultGpio;
        }
        QCOMPARE(names, (QStringList{u"SDA / SS"_s, u"BUSY"_s, u"RST"_s, u"SCK"_s, u"MOSI"_s,
                                     u"MISO"_s}));
        QVERIFY2(busy >= 0, qPrintable(m.id));
        for (const hw::PinRole &r : roles)
            QVERIFY2(r.role == u"BUSY"_s || r.defaultGpio != busy, qPrintable(m.id + u' ' + r.role));
        for (const hw::PinRole &r : hw::readerPins(m.id, u"rc522"_s, hw::BusI2c))
            QVERIFY2(r.defaultGpio != busy, qPrintable(m.id)); // not an I2C pin
        bool onBoard = false;
        for (const hw::BoardPin &p : hw::boardPins(m.id)) {
            if (p.gpio == busy) {
                onBoard = true;
                QVERIFY2(p.strap == 0, qPrintable(m.id)); // no boot pin
            }
        }
        QVERIFY2(onBoard, qPrintable(m.id));
    }
    QVERIFY(boards > 30);
    QCOMPARE(hw::readerPins(u"esp8266_d1mini"_s, u"pn5180"_s)[1].defaultGpio, 16); // D0
    QVERIFY(hw::readerPins(u"avr"_s, u"pn5180"_s).isEmpty()); // 8-bit AVR: MFRC522 only
    QVERIFY(hw::readerPins(u"rp2040_mks_thr"_s, u"pn5180"_s).isEmpty()); // no pin left for BUSY
}

// IRQ: a free pin; VEN: the reset pin or a free one
void TestFirmwareFlasher::pn71xxPins()
{
    int i2cBoards = 0, spiBoards = 0;
    const auto check = [](const QString &mcu, const QList<hw::PinRole> &roles, const QStringList &names) {
        QStringList got;
        QList<int> pins;
        int irq = -1;
        for (const hw::PinRole &r : roles) {
            got << r.role;
            if (pins.contains(r.defaultGpio) || r.defaultGpio < 0)
                return u"%1: pin of %2"_s.arg(mcu, r.role);
            pins << r.defaultGpio;
            if (r.role == u"IRQ"_s)
                irq = r.defaultGpio;
        }
        if (got != names)
            return u"%1: %2"_s.arg(mcu, got.join(u' '));
        for (const hw::BoardPin &p : hw::boardPins(mcu)) {
            if (p.gpio == irq && p.strap)
                return u"%1: IRQ on a boot pin"_s.arg(mcu);
        }
        return QString();
    };
    for (const hw::Mcu &m : hw::mcus()) {
        QVERIFY2(hw::readerPins(m.id, u"pn7150"_s, hw::BusSpi).isEmpty(), qPrintable(m.id)); // I2C only
        const QList<hw::PinRole> i2c = hw::readerPins(m.id, u"pn7150"_s, hw::BusI2c);
        const QList<hw::PinRole> spi = hw::readerPins(m.id, u"pn7160"_s, hw::BusSpi);
        if (!i2c.isEmpty()) {
            ++i2cBoards;
            const QString e = check(m.id, i2c, {u"SDA"_s, u"SCL"_s, u"IRQ"_s, u"VEN"_s});
            QVERIFY2(e.isEmpty(), qPrintable(e));
            // Same pins for the PN7160; I2C is its first bus
            QCOMPARE(hw::readerPins(m.id, u"pn7160"_s).size(), 4);
            QCOMPARE(hw::readerPins(m.id, u"pn7160"_s)[0].role, u"SDA"_s);
        }
        if (!spi.isEmpty()) {
            ++spiBoards;
            const QString e = check(m.id, spi, {u"SDA / SS"_s, u"IRQ"_s, u"VEN"_s, u"SCK"_s, u"MOSI"_s,
                                                u"MISO"_s});
            QVERIFY2(e.isEmpty(), qPrintable(e));
        }
    }
    QVERIFY(i2cBoards > 25);
    QVERIFY(spiBoards > 25);
    // The firmware searches on SPI, too: IRQ not on a pin it drives
    for (const hw::Mcu &m : hw::mcus()) {
        const QList<hw::PinRole> i2c = hw::readerPins(m.id, u"pn7150"_s, hw::BusI2c);
        for (const hw::PinRole &r : hw::readerPins(m.id, u"rc522"_s, hw::BusSpi)) {
            if (!i2c.isEmpty() && r.role != u"RST"_s && r.role != u"MISO"_s)
                QVERIFY2(i2c[2].defaultGpio != r.defaultGpio, qPrintable(m.id + u' ' + r.role));
        }
    }
    const std::pair<QString, QString> irqPins[] = {{u"stm32g0b1_fysetc_h36_v13"_s, u"PC13"_s},
                                                   {u"stm32g0b1_btt_sb2209"_s, u"PB9"_s},
                                                   {u"stm32g0b1_btt_sb2240"_s, u"PB9"_s},
                                                   {u"stm32g0b1_btt_ebb42_v1"_s, u"PB7"_s}};
    for (const auto &[mcu, pin] : irqPins) {
        const int irq = hw::readerPins(mcu, u"pn7150"_s, hw::BusI2c)[2].defaultGpio;
        QString label;
        for (const hw::BoardPin &p : hw::boardPins(mcu)) {
            if (p.gpio == irq)
                label = p.label;
        }
        QVERIFY2(label.contains(pin), qPrintable(mcu + u": "_s + label));
    }
    const QList<hw::PinRole> d1 = hw::readerPins(u"esp8266_d1mini"_s, u"pn7150"_s);
    QCOMPARE(d1[2].defaultGpio, 16); // IRQ on D0
    QCOMPARE(d1[3].defaultGpio, 0);  // VEN on D3, the reset pin
    // 8-bit AVR: MFRC522 only; I2C-only toolhead connector: no pin left
    QVERIFY(hw::readerPins(u"avr"_s, u"pn7150"_s, hw::BusI2c).isEmpty());
    QVERIFY(hw::readerPins(u"stm32g0b1_btt_ebb36_gen2"_s, u"pn7160"_s, hw::BusI2c).isEmpty());
    // MKS THR: the reset pad is SDA, VEN takes another pad
    const QList<hw::PinRole> thr = hw::readerPins(u"rp2040_mks_thr"_s, u"pn7150"_s);
    QCOMPARE(thr[0].defaultGpio, 22);
    QCOMPARE(thr[2].defaultGpio, 16);
    QCOMPARE(thr[3].defaultGpio, 17);
}

// ST25R3916: the PN532 pins and an optional IRQ
void TestFirmwareFlasher::st25rPins()
{
    const QStringList avr{u"avr"_s, u"atmega2560"_s, u"atmega32u4"_s, u"atmega4809"_s};
    int spiBoards = 0, i2cBoards = 0;
    for (const hw::Mcu &m : hw::mcus()) {
        for (int bus : {hw::BusSpi, hw::BusI2c}) {
            QList<hw::PinRole> roles = hw::readerPins(m.id, u"st25r3916"_s, bus);
            const QList<hw::PinRole> pn532 = hw::readerPins(m.id, u"pn532"_s, bus);
            if (avr.contains(m.id)) { // firmware: MFRC522 on SPI only
                QVERIFY2(roles.isEmpty(), qPrintable(m.id));
                continue;
            }
            QCOMPARE(roles.isEmpty(), pn532.isEmpty());
            if (roles.isEmpty())
                continue;
            ++(bus == hw::BusSpi ? spiBoards : i2cBoards);
            int irqs = 0;
            for (const hw::PinRole &r : roles) {
                if (r.role != u"IRQ"_s) {
                    QVERIFY2(!r.optional && r.defaultGpio >= 0, qPrintable(m.id + u' ' + r.role));
                    continue;
                }
                ++irqs;
                QVERIFY2(r.optional && !r.fixed && r.defaultGpio == -1, qPrintable(m.id));
            }
            // Display board: no pin left next to SPI
            QCOMPARE(irqs, bus == hw::BusSpi && (hw::boardInfo(m.id).flags & hw::DisplayBoard) ? 0 : 1);
            roles.removeIf([](const hw::PinRole &r) { return r.role == u"IRQ"_s; });
            QCOMPARE(roles.size(), pn532.size());
            for (qsizetype i = 0; i < roles.size(); ++i) {
                QCOMPARE(roles[i].role, pn532[i].role);
                QCOMPARE(roles[i].defaultGpio, pn532[i].defaultGpio);
                QCOMPARE(roles[i].fixed, pn532[i].fixed);
            }
        }
    }
    QVERIFY(spiBoards > 25);
    QVERIFY(i2cBoards > 25);
    // SPI first, IRQ after SS; I2C: IRQ last
    const QList<hw::PinRole> spi = hw::readerPins(u"esp32s3"_s, u"st25r3916"_s);
    QCOMPARE(spi[0].role, u"SDA / SS"_s);
    QCOMPARE(spi[1].role, u"IRQ"_s);
    QCOMPARE(hw::readerPins(u"esp8266_d1mini"_s, u"st25r3916"_s, hw::BusI2c).last().role, u"IRQ"_s);
    // I2C-only toolhead connector: works without the IRQ
    QVERIFY(hw::readerPins(u"stm32g0b1_btt_ebb36_gen2"_s, u"st25r3916"_s, hw::BusSpi).isEmpty());
    QCOMPARE(hw::readerPins(u"stm32g0b1_btt_ebb36_gen2"_s, u"st25r3916"_s, hw::BusI2c).size(), 3);
    // No other reader has an optional pin
    for (const hw::Reader &r : hw::readers()) {
        for (const hw::PinRole &p : hw::readerPins(u"esp32s3"_s, r.id, hw::BusSpi))
            QCOMPARE(p.optional, r.id == u"st25r3916" && p.role == u"IRQ"_s);
    }
}

// The sidebar offers every default pin
void TestFirmwareFlasher::defaultPinsSelectable()
{
    int checked = 0;
    for (const hw::Mcu &m : hw::mcus()) {
        QList<int> board;
        for (const hw::BoardPin &p : hw::boardPins(m.id))
            board << p.gpio;
        for (const hw::Reader &r : hw::readers()) {
            for (const int bus : {int(hw::BusSpi), int(hw::BusI2c)}) {
                const QList<hw::PinRole> roles = hw::readerPins(m.id, r.id, bus);
                QList<int> fixed;
                for (const hw::PinRole &p : roles) {
                    if (p.fixed)
                        fixed << p.defaultGpio;
                }
                for (const hw::PinRole &p : roles) {
                    if (p.fixed || (p.optional && p.defaultGpio < 0))
                        continue;
                    ++checked;
                    QVERIFY2(board.contains(p.defaultGpio) && !fixed.contains(p.defaultGpio),
                             qPrintable(u"%1 %2 bus %3: %4 = GPIO %5"_s.arg(m.id, r.id).arg(bus)
                                            .arg(p.role).arg(p.defaultGpio)));
                }
            }
        }
    }
    QVERIFY(checked > 500);
    // MKS THR, RC522 on I2C: RST is SDA
    QCOMPARE(hw::readerSetting(u"rp2040_mks_thr"_s, u"rc522"_s, hw::BusI2c, 0x28, {}),
             u"mfrc522,i2c,addr=40"_s);
}

void TestFirmwareFlasher::readersForChip()
{
    const QStringList rfid2First{u"rfid2"_s, u"rc522"_s}, rc522First{u"rc522"_s, u"rfid2"_s};
    QCOMPARE(hw::readersForChip(u"MFRC522"_s, hw::BusI2c), rfid2First);
    QCOMPARE(hw::readersForChip(u"MFRC522"_s, hw::BusSpi), rc522First);
    // All names of the firmware (chipName)
    const QList<QPair<QString, QString>> names{
        {u"PN532"_s, u"pn532"_s},      {u"CLRC663"_s, u"clrc663"_s},     {u"MFRC630"_s, u"clrc663"_s},
        {u"MFRC631"_s, u"clrc663"_s},  {u"PN5180"_s, u"pn5180"_s},       {u"PN7150"_s, u"pn7150"_s},
        {u"PN7160"_s, u"pn7160"_s},    {u"PN7161"_s, u"pn7160"_s},       {u"ST25R3916"_s, u"st25r3916"_s},
        {u"ST25R3916B"_s, u"st25r3916"_s}};
    for (const auto &[chip, reader] : names) {
        for (const int bus : {int(hw::BusSpi), int(hw::BusI2c)})
            QCOMPARE(hw::readersForChip(chip, bus), QStringList{reader});
    }
    for (const QString &chip : {QString(), u"TRF7970A"_s, u"mfrc522"_s, u"PN53"_s, u"rc522"_s})
        QVERIFY2(hw::readersForChip(chip, hw::BusSpi).isEmpty(), qPrintable(chip));
    // Every supported reader is found
    QStringList found = rc522First;
    for (const auto &name : names)
        found << name.second;
    for (const hw::Reader &r : hw::readers())
        QVERIFY2(!r.supported || found.contains(r.id), qPrintable(r.id));
}

void TestFirmwareFlasher::readerSetting_data()
{
    QTest::addColumn<QString>("mcu");
    QTest::addColumn<QString>("reader");
    QTest::addColumn<int>("bus");
    QTest::addColumn<int>("address");
    QTest::addColumn<QStringList>("pins"); // role=gpio
    QTest::addColumn<QString>("value");
    const auto spi = int(hw::BusSpi), i2c = int(hw::BusI2c);
    QTest::newRow("RC522 SPI") << u"esp8266_d1mini"_s << u"rc522"_s << spi << 0x28
                               << QStringList{u"SDA / SS=15"_s, u"RST=0"_s}
                               << u"mfrc522,spi,ss=15,rst=0"_s;
    QTest::newRow("RC522 SPI, other pins") << u"rp2040"_s << u"rc522"_s << spi << 0x28
                                           << QStringList{u"SDA / SS=5"_s, u"RST=-1"_s}
                                           << u"mfrc522,spi,ss=5,rst=-1"_s;
    QTest::newRow("RC522 I2C, core pins") << u"esp8266_d1mini"_s << u"rc522"_s << i2c << 0x29
                                          << QStringList{u"SDA=4"_s, u"SCL=5"_s, u"RST=0"_s}
                                          << u"mfrc522,i2c,addr=41,rst=0"_s;
    QTest::newRow("RC522 I2C, moved") << u"esp32s3"_s << u"rc522"_s << i2c << 0x28
                                      << QStringList{u"SDA=1"_s, u"SCL=2"_s, u"RST=4"_s}
                                      << u"mfrc522,i2c,sda=1,scl=2,addr=40,rst=4"_s;
    QTest::newRow("RFID2") << u"esp32s3"_s << u"rfid2"_s << i2c << 0x28
                           << QStringList{u"SDA=8"_s, u"SCL=9"_s} << u"mfrc522,i2c,addr=40"_s;
    QTest::newRow("RFID2, Uno R4") << u"ra4m1"_s << u"rfid2"_s << i2c << 0x28 << QStringList{}
                                   << u"mfrc522,i2c,addr=40"_s;
    QTest::newRow("RFID2 on SPI") << u"esp32s3"_s << u"rfid2"_s << spi << 0x28 << QStringList{}
                                  << QString();
    QTest::newRow("RFID2, Uno: no I2C") << u"avr"_s << u"rfid2"_s << i2c << 0x28 << QStringList{}
                                        << QString();
    QTest::newRow("PN532 SPI") << u"esp32s3"_s << u"pn532"_s << spi << 0x24
                               << QStringList{u"SDA / SS=10"_s} << u"pn532,spi,ss=10,rst=-1"_s;
    QTest::newRow("PN532 I2C") << u"esp32s3"_s << u"pn532"_s << i2c << 0x24
                               << QStringList{u"SDA=8"_s, u"SCL=9"_s} << u"pn532,i2c,addr=36"_s;
    QTest::newRow("PN532 I2C, moved") << u"esp8266_d1mini"_s << u"pn532"_s << i2c << 0x24
                                      << QStringList{u"SDA=12"_s, u"SCL=14"_s}
                                      << u"pn532,i2c,sda=12,scl=14,addr=36"_s;
    QTest::newRow("PN532, Uno: no driver") << u"avr"_s << u"pn532"_s << spi << 0x24
                                           << QStringList{u"SDA / SS=10"_s} << QString();
    QTest::newRow("PN532, Uno R4") << u"ra4m1"_s << u"pn532"_s << spi << 0x24
                                   << QStringList{u"SDA / SS=10"_s} << u"pn532,spi,ss=10,rst=-1"_s;
    QTest::newRow("CLRC663 SPI") << u"esp32s3"_s << u"clrc663"_s << spi << 0x2B
                                 << QStringList{u"SDA / SS=10"_s} << u"clrc663,spi,ss=10,rst=-1"_s;
    QTest::newRow("CLRC663 I2C") << u"esp32s3"_s << u"clrc663"_s << i2c << 0x2B
                                 << QStringList{u"SDA=8"_s, u"SCL=9"_s} << u"clrc663,i2c,addr=43"_s;
    QTest::newRow("CLRC663 I2C 0x28") << u"esp8266_d1mini"_s << u"clrc663"_s << i2c << 0x28
                                      << QStringList{u"SDA=4"_s, u"SCL=5"_s}
                                      << u"clrc663,i2c,addr=40"_s;
    QTest::newRow("CLRC663, Mega: no driver") << u"atmega2560"_s << u"clrc663"_s << spi << 0x2B
                                              << QStringList{u"SDA / SS=53"_s} << QString();
    QTest::newRow("PN5180") << u"esp8266_d1mini"_s << u"pn5180"_s << spi << 0
                            << QStringList{u"SDA / SS=15"_s, u"BUSY=16"_s, u"RST=0"_s}
                            << u"pn5180,spi,ss=15,busy=16,rst=0"_s;
    QTest::newRow("PN5180 without BUSY") << u"esp32s3"_s << u"pn5180"_s << spi << 0
                                         << QStringList{u"SDA / SS=10"_s, u"BUSY=-1"_s, u"RST=4"_s}
                                         << QString();
    QTest::newRow("PN5180 without RST") << u"esp32s3"_s << u"pn5180"_s << spi << 0
                                        << QStringList{u"SDA / SS=10"_s, u"BUSY=5"_s, u"RST=-1"_s}
                                        << QString();
    QTest::newRow("PN5180 on I2C") << u"esp32s3"_s << u"pn5180"_s << i2c << 0
                                   << QStringList{u"SDA=8"_s, u"SCL=9"_s} << QString();
    QTest::newRow("PN7150") << u"esp8266_d1mini"_s << u"pn7150"_s << i2c << 0x28
                            << QStringList{u"SDA=4"_s, u"SCL=5"_s, u"IRQ=16"_s, u"VEN=0"_s}
                            << u"pn7150,i2c,addr=40,irq=16,rst=0"_s;
    QTest::newRow("PN7160 I2C, moved") << u"esp32s3"_s << u"pn7160"_s << i2c << 0x29
                                       << QStringList{u"SDA=1"_s, u"SCL=2"_s, u"IRQ=5"_s, u"VEN=4"_s}
                                       << u"pn7160,i2c,sda=1,scl=2,addr=41,irq=5,rst=4"_s;
    QTest::newRow("PN7160 SPI") << u"esp8266_d1mini"_s << u"pn7160"_s << spi << 0x28
                                << QStringList{u"SDA / SS=15"_s, u"IRQ=16"_s, u"VEN=0"_s}
                                << u"pn7160,spi,ss=15,irq=16,rst=0"_s;
    QTest::newRow("PN7150 on SPI") << u"esp8266_d1mini"_s << u"pn7150"_s << spi << 0x28
                                   << QStringList{u"SDA / SS=15"_s, u"IRQ=16"_s, u"VEN=0"_s}
                                   << QString();
    QTest::newRow("PN7160 without IRQ") << u"esp32s3"_s << u"pn7160"_s << i2c << 0x28
                                        << QStringList{u"SDA=8"_s, u"SCL=9"_s, u"IRQ=-1"_s, u"VEN=4"_s}
                                        << QString();
    QTest::newRow("PN7160 without VEN") << u"esp32s3"_s << u"pn7160"_s << spi << 0x28
                                        << QStringList{u"SDA / SS=10"_s, u"IRQ=5"_s} << QString();
    QTest::newRow("PN7150, Uno: no driver") << u"avr"_s << u"pn7150"_s << i2c << 0x28
                                            << QStringList{u"IRQ=2"_s, u"VEN=3"_s} << QString();
    QTest::newRow("ST25R3916 SPI") << u"esp32s3"_s << u"st25r3916"_s << spi << 0x50
                                   << QStringList{u"SDA / SS=10"_s, u"IRQ=-1"_s}
                                   << u"st25r3916,spi,ss=10,rst=-1"_s;
    QTest::newRow("ST25R3916 SPI, IRQ") << u"esp32s3"_s << u"st25r3916"_s << spi << 0x50
                                        << QStringList{u"SDA / SS=10"_s, u"IRQ=5"_s}
                                        << u"st25r3916,spi,ss=10,irq=5,rst=-1"_s;
    QTest::newRow("ST25R3916 SPI, IRQ on GPIO 0") << u"esp8266_d1mini"_s << u"st25r3916"_s << spi << 0x50
                                                  << QStringList{u"SDA / SS=15"_s, u"IRQ=0"_s}
                                                  << u"st25r3916,spi,ss=15,irq=0,rst=-1"_s;
    QTest::newRow("ST25R3916 I2C") << u"esp32s3"_s << u"st25r3916"_s << i2c << 0x50
                                   << QStringList{u"SDA=8"_s, u"SCL=9"_s} << u"st25r3916,i2c,addr=80"_s;
    QTest::newRow("ST25R3916 I2C, moved, IRQ") << u"esp8266_d1mini"_s << u"st25r3916"_s << i2c << 0x50
                                               << QStringList{u"SDA=12"_s, u"SCL=14"_s, u"IRQ=16"_s}
                                               << u"st25r3916,i2c,sda=12,scl=14,addr=80,irq=16"_s;
    QTest::newRow("ST25R3916, Uno: no driver") << u"avr"_s << u"st25r3916"_s << spi << 0x50
                                               << QStringList{u"SDA / SS=10"_s} << QString();
    QTest::newRow("IRQ of another reader ignored") << u"esp32s3"_s << u"pn532"_s << spi << 0x24
                                                   << QStringList{u"SDA / SS=10"_s, u"IRQ=5"_s}
                                                   << u"pn532,spi,ss=10,rst=-1"_s;
    QTest::newRow("USB reader") << u"esp32s3"_s << u"acr122u"_s << 0 << 0 << QStringList{}
                                << QString();
}

void TestFirmwareFlasher::readerSetting()
{
    QFETCH(QString, mcu);
    QFETCH(QString, reader);
    QFETCH(int, bus);
    QFETCH(int, address);
    QFETCH(QStringList, pins);
    QFETCH(QString, value);
    QHash<QString, int> byRole;
    for (const QString &p : pins)
        byRole.insert(p.section(u'=', 0, 0), p.section(u'=', 1).toInt());
    QCOMPARE(hw::readerSetting(mcu, reader, bus, address, byRole), value);
}

void TestFirmwareFlasher::arduinoPins()
{
    // SPI pins as in the cores, SS/RST as in the sketch
    const auto roles = [](const QString &mcu) {
        QList<int> gpios;
        for (const hw::PinRole &r : hw::readerPins(mcu, u"rc522"_s))
            gpios.append(r.defaultGpio);
        return gpios;
    };
    QCOMPARE(roles(u"avr"_s), (QList<int>{10, 9, 13, 11, 12}));
    QCOMPARE(roles(u"atmega2560"_s), (QList<int>{53, 5, 52, 51, 50}));
    QCOMPARE(roles(u"atmega32u4"_s), (QList<int>{10, 9, 15, 16, 14}));
    QCOMPARE(roles(u"ra4m1_wifi"_s), (QList<int>{10, 9, 13, 11, 12}));
    QVERIFY(roles(u"avr"_s.left(2)).isEmpty());
    QCOMPARE(hw::pinLabel(u"avr"_s, 10), u"D10"_s);
    QCOMPARE(hw::pinLabel(u"avr"_s, 14), u"A0"_s);
    QCOMPARE(hw::pinLabel(u"atmega32u4"_s, 15), u"ICSP-3"_s);
    QCOMPARE(hw::pinLabel(u"esp32"_s, 5), u"GPIO5"_s);
    // Uno: D0/D1 carry the USB bridge
    bool rx = false;
    for (const hw::BoardPin &p : hw::boardPins(u"avr"_s))
        rx = rx || p.gpio == 0;
    QVERIFY(!rx);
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
    // avrdude 8.3, dfu-util 0.11, bossac 1.9.1
    QTest::newRow("avrdude write") << u"Writing | ##### | 100% 0.00s"_s << u"Write the firmware"_s;
    QTest::newRow("avrdude read") << u"Reading | ##### | 100% 0.00s"_s << u"Verify the written data"_s;
    QTest::newRow("dfu-util") << u"Download\t[=========================] 100%"_s
                              << u"Write the firmware"_s;
    QTest::newRow("bossac erase") << u"Erase flash"_s << erase;
    QTest::newRow("bossac write") << u"Write 63628 bytes to flash (249 pages)"_s
                                  << u"Write the firmware"_s;
    QTest::newRow("bossac verify") << u"Verify 63628 bytes of flash"_s << u"Verify the written data"_s;
    // No phase of its own
    QTest::newRow("empty") << QString() << QString();
    QTest::newRow("avrdude input") << u"Reading 26522 bytes for flash from input file fw.hex"_s
                                   << QString();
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

// Both files are needed, named in full
void TestFirmwareFlasher::missingFirmware()
{
    const auto native = [this](const QString &name) { return QDir::toNativeSeparators(m_dir.filePath(name)); };
    const QString uf2 = native(u"OmniSpool-rp2040.uf2"_s), json = native(u"OmniSpool-rp2040.json"_s);
    QCOMPARE(QDir::toNativeSeparators(FirmwareFlasher::firmwareDir()), QDir::toNativeSeparators(m_dir.path()));
    QCOMPARE(FirmwareFlasher::missingFirmware(u"rp2040"_s), (QStringList{uf2, json}));
    QCOMPARE(FirmwareUpdate::noFirmware(u"rp2040"_s, u"RP2040 (Pico / Pico W)"_s),
             u"This program has no firmware for the RP2040 (Pico / Pico W)."_s);
    const QString text = FirmwareUpdate::noFirmware(u"rp2040"_s, u"RP2040 (Pico / Pico W)"_s, true);
    for (const QString &part : {uf2, json, u"RP2040 (Pico / Pico W)"_s, u"arduino-cli"_s})
        QVERIFY2(text.contains(part), qPrintable(text));
    QFile image(m_dir.filePath(u"OmniSpool-rp2040.uf2"_s));
    QVERIFY(image.open(QIODevice::WriteOnly));
    image.close();
    QCOMPARE(FirmwareFlasher::missingFirmware(u"rp2040"_s), QStringList{json});
    QFile version(m_dir.filePath(u"OmniSpool-rp2040.json"_s));
    for (const char *content : {R"({"mcu":"rp2350","fw":35,"proto":17})", "{", ""}) { // of another board, broken
        QVERIFY(version.open(QIODevice::WriteOnly));
        version.write(content);
        version.close();
        QCOMPARE(FirmwareFlasher::missingFirmware(u"rp2040"_s), QStringList{json});
        QVERIFY(FirmwareFlasher::bundledFirmware(u"rp2040"_s).path.isEmpty());
    }
    QVERIFY(version.open(QIODevice::WriteOnly));
    version.write(R"({"mcu":"rp2040","fw":35,"proto":17})");
    version.close();
    QVERIFY(FirmwareFlasher::missingFirmware(u"rp2040"_s).isEmpty());
    QVERIFY(!FirmwareFlasher::bundledFirmware(u"rp2040"_s).path.isEmpty());
    QVERIFY(QFile::remove(image.fileName()));
    QCOMPARE(FirmwareFlasher::missingFirmware(u"rp2040"_s), QStringList{uf2});
    QVERIFY(QFile::remove(version.fileName()));
    // Other boards, other image types
    QCOMPARE(FirmwareFlasher::missingFirmware(u"esp32c5"_s).first(), native(u"OmniSpool-esp32c5.bin"_s));
    QCOMPARE(FirmwareFlasher::missingFirmware(u"avr"_s).first(), native(u"OmniSpool-avr.hex"_s));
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
    // Board image: its own name, not the chip's
    const QString board = u"esp32s3_lcdwiki_es3c40p"_s;
    writeFirmware(R"({"mcu":"esp32s3","fw":14,"proto":5})", true, board);
    QVERIFY(FirmwareFlasher::bundledFirmware(board).path.isEmpty());
    writeFirmware(R"({"mcu":"esp32s3_lcdwiki_es3c40p","fw":1002,"proto":19})", true, board);
    QCOMPARE(FirmwareFlasher::bundledFirmware(board).path,
             QDir(m_dir.path()).filePath(u"OmniSpool-esp32s3_lcdwiki_es3c40p.bin"_s));
    QCOMPARE(FirmwareFlasher::bundledFirmware(board).fw, 1002);
    QCOMPARE(FirmwareFlasher::bundledFirmware(u"esp32s3"_s).fw, 14);
}

// Image bytes without UF2 or Intel HEX framing
static QByteArray imageContent(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    const QByteArray data = file.readAll();
    QByteArray out;
    if (path.endsWith(u".uf2")) {
        for (qsizetype i = 0; i + 512 <= data.size(); i += 512)
            out += data.mid(i + 32, qFromLittleEndian<quint32>(data.constData() + i + 16));
    } else if (path.endsWith(u".hex")) {
        for (const QByteArray &line : data.split('\n')) {
            const QByteArray record = QByteArray::fromHex(line.trimmed().mid(1));
            if (record.size() > 5 && record.at(3) == 0)
                out += record.mid(4, quint8(record.at(0)));
        }
    } else {
        out = data;
    }
    return out;
}

// Current version, no local paths, none missing
void TestFirmwareFlasher::repositoryImages()
{
    QFile ino(QStringLiteral(OMNISPOOL_FIRMWARE_INO));
    QVERIFY(ino.open(QIODevice::ReadOnly));
    static const QRegularExpression version(u"FW_VERSION = (\\d+)"_s);
    const QString source = QString::fromUtf8(ino.readAll());
    // The build scripts read exactly one such line
    int lines = 0;
    for (QRegularExpressionMatchIterator it = version.globalMatch(source); it.hasNext(); it.next())
        ++lines;
    QCOMPARE(lines, 1);
    const int fw = version.match(source).captured(1).toInt();
    QVERIFY(fw > 0);
    // Board images: own count, above the general one
    static const QRegularExpression ownVersion(uR"(^#define FW_VERSION_(\w+) +(\d+))"_s,
                                               QRegularExpression::MultilineOption);
    QHash<QString, int> own;
    for (const QRegularExpressionMatch &m : ownVersion.globalMatch(source))
        own.insert(m.captured(1).toLower(), m.captured(2).toInt());
    QVERIFY(own.contains(u"esp32s3_lcdwiki_es3c40p"_s));
    QVERIFY(!own.contains(u"esp32s3"_s));
    QFile cmake(QStringLiteral(OMNISPOOL_FIRMWARE_CMAKE));
    QVERIFY(cmake.open(QIODevice::ReadOnly));
    static const QRegularExpression target(uR"(^\s+(\w+) \w+:\w+:\S+$)"_s,
                                           QRegularExpression::MultilineOption);
    QStringList ids;
    for (const QRegularExpressionMatch &m : target.globalMatch(QString::fromUtf8(cmake.readAll())))
        ids << m.captured(1);
    QStringList flashable;
    for (const hw::Mcu &m : hw::mcus()) {
        if (m.supported && FirmwareFlasher::canFlash(m.id))
            flashable << m.id;
    }
    ids.sort();
    flashable.sort();
    QCOMPARE(ids, flashable);
    for (auto it = own.cbegin(); it != own.cend(); ++it) {
        QVERIFY2(ids.contains(it.key()), qPrintable(it.key()));
        QVERIFY2(it.value() > fw, qPrintable(it.key()));
    }

    const QDir dir(QStringLiteral(OMNISPOOL_FIRMWARE_IMAGES));
    qputenv("OMNISPOOL_FIRMWARE_DIR", QDir::toNativeSeparators(dir.path()).toUtf8());
    static const QRegularExpression local(uR"(/home/|/Users/|/root/|/tmp/|\\Users\\|rduino15)"_s);
    // Their licenses do not allow it, see firmware.cmake
    static const QRegularExpression noImage(u"^(ra4m1|stm32)"_s);
    QStringList expected;
    for (const QString &id : std::as_const(ids)) {
        if (noImage.match(id).hasMatch())
            continue;
        const FirmwareFlasher::Firmware image = FirmwareFlasher::bundledFirmware(id);
        QVERIFY2(!image.path.isEmpty(), qPrintable(id));
        const int want = own.value(id, fw);
        QVERIFY2(image.fw == want, qPrintable(u"%1: v%2, expected v%3"_s.arg(id).arg(image.fw).arg(want)));
        QVERIFY2(image.proto == SP_PROTOCOL_VERSION, qPrintable(id));
        const QByteArray content = imageContent(image.path);
        QVERIFY2(content.size() > 20000, qPrintable(id));
        QVERIFY2(FirmwareFlasher::isWholeImage(id, image.path), qPrintable(id));
        // The board checks a download against them
        QFile raw(image.path), description(dir.filePath(u"OmniSpool-"_s + id + u".json"_s));
        QVERIFY(raw.open(QIODevice::ReadOnly) && description.open(QIODevice::ReadOnly));
        const QByteArray bytes = raw.readAll();
        const QJsonObject told = QJsonDocument::fromJson(description.readAll()).object();
        QVERIFY2(told.value(u"size"_s).toInteger() == bytes.size(), qPrintable(id));
        QVERIFY2(told.value(u"sha256"_s).toString().toLatin1()
                     == QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex(), qPrintable(id));
        const QRegularExpressionMatch m = local.match(QString::fromLatin1(content));
        QVERIFY2(!m.hasMatch(), qPrintable(id + u": "_s + m.captured()));
        expected << QFileInfo(image.path).fileName() << u"OmniSpool-"_s + id + u".json"_s;
    }
    expected.sort();
    QStringList files = dir.entryList(QDir::Files);
    files.sort();
    QCOMPARE(files, expected);

    // Every license text is named, every named one is there
    QFile notices(QStringLiteral(OMNISPOOL_FIRMWARE_IMAGES "/../../THIRD_PARTY_NOTICES.md"));
    QVERIFY(notices.open(QIODevice::ReadOnly));
    QString table = QString::fromUtf8(notices.readAll());
    table = table.mid(table.indexOf(u"| Images | Parts | License texts |"_s));
    table.truncate(table.indexOf(u"\n\n"_s));
    static const QRegularExpression text(u"`([A-Za-z0-9_.-]+\\.txt)`"_s);
    QStringList named;
    for (const QRegularExpressionMatch &m : text.globalMatch(table))
        named << m.captured(1);
    named.removeDuplicates();
    named.sort();
    QStringList texts = QDir(dir.filePath(u"licenses"_s)).entryList(QDir::Files);
    texts.sort();
    QCOMPARE(named, texts);
}

void TestFirmwareFlasher::findEsptoolFromEnvironment()
{
    QCOMPARE(findEsptool(), QString::fromLocal8Bit(FAKE_ESPTOOL));
    qputenv("OMNISPOOL_ESPTOOL", QDir::toNativeSeparators(m_dir.filePath(u"missing"_s)).toUtf8());
    QVERIFY(findEsptool().isEmpty());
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
    QVERIFY(flasher.start(findEsptool(), args));
    QVERIFY(flasher.isRunning());
    QVERIFY(!flasher.start(findEsptool(), args));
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

void TestFirmwareFlasher::flashKeepsSettings()
{
    const QString board = u"esp32s3_lcdwiki_es3c40p"_s, port = u"COM7"_s;
    QTemporaryDir dir;
    const auto write = [&](const QString &name, const QByteArray &content) {
        QFile f(dir.filePath(name));
        return f.open(QIODevice::WriteOnly) && f.write(content) == content.size() ? f.fileName() : QString();
    };
    const auto read = [](const QString &name) {
        QFile f(name);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    };
    const QByteArray front(0x9000, 'a'), blank(0x5000, '\xff'), back(0x3000, 'b');
    const QString image = write(u"fw.bin"_s, front + blank + back);
    const QStringList whole = FirmwareFlasher::arguments(board, port, image);
    const QStringList args = FirmwareFlasher::keepSettings(board, whole, dir.path());
    QCOMPARE(args.size(), whole.size() + 2);
    QCOMPARE(args.first(whole.size() - 2), whole.first(whole.size() - 2));
    QCOMPARE(args.at(args.size() - 4), u"0x0"_s);
    QCOMPARE(read(args.at(args.size() - 3)), front);
    QCOMPARE(args.at(args.size() - 2), u"0xe000"_s);
    QCOMPARE(read(args.last()), back);
    // The shipped images have this layout
    const QDir images(QStringLiteral(OMNISPOOL_FIRMWARE_IMAGES));
    const QStringList files = images.entryList({u"OmniSpool-esp32*.bin"_s});
    QVERIFY(files.size() >= 10);
    for (const QString &file : files) {
        const QString id = QFileInfo(file).completeBaseName().sliced(QStringLiteral("OmniSpool-").size());
        const QStringList all = FirmwareFlasher::arguments(id, port, images.filePath(file));
        QCOMPARE(FirmwareFlasher::keepSettings(id, all, dir.path()).size(), all.size() + 2);
    }
    // Written whole: other boards, other files
    QByteArray used = front + blank + back;
    used[0x9000 + 100] = 0;
    for (const QString &file : {write(u"used.bin"_s, used), write(u"short.bin"_s, front + blank),
                                write(u"empty.bin"_s, {}), dir.filePath(u"missing.bin"_s)}) {
        const QStringList all = FirmwareFlasher::arguments(board, port, file);
        QCOMPARE(FirmwareFlasher::keepSettings(board, all, dir.path()), all);
    }
    const QStringList other = FirmwareFlasher::arguments(u"esp8266_d1mini"_s, port, image);
    QCOMPARE(FirmwareFlasher::keepSettings(u"esp8266_d1mini"_s, other, dir.path()), other);
    // Never written whole over the settings
    QCOMPARE(FirmwareFlasher::keepSettings(board, whole, dir.filePath(u"no/such"_s)), QStringList());
    QCOMPARE(FirmwareFlasher::keepSettings(board, whole, QString()), QStringList());
    QCOMPARE(FirmwareFlasher::keepSettings(board, {}, dir.path()), QStringList());
    // And the tool gets it
    FirmwareFlasher flasher;
    QSignalSpy finished(&flasher, &FirmwareFlasher::finished);
    QVERIFY(flasher.startTool(board, u"OMNISPOOL_NO_PORT"_s, image, findEsptool()));
    QVERIFY(!flasher.startTool(board, u"OMNISPOOL_NO_PORT"_s, image, findEsptool()));
    QTRY_COMPARE(finished.count(), 1);
    const QStringList written = writtenArguments();
    QCOMPARE(written.at(written.size() - 2), u"0xe000"_s);
    QVERIFY(!QFile::exists(written.last())); // removed again
}

void TestFirmwareFlasher::flashFails()
{
    qputenv("FAKE_ESPTOOL_MODE", "fail");
    FirmwareFlasher flasher;
    QSignalSpy finished(&flasher, &FirmwareFlasher::finished);
    QVERIFY(flasher.start(findEsptool(), {u"--chip"_s, u"esp8266"_s}));
    QTRY_COMPARE(finished.count(), 1);
    QCOMPARE(finished.at(0).at(0).toBool(), false);
    QCOMPARE(finished.at(0).at(1).toString(),
             u"ERROR: A fatal error occurred: Could not open /dev/OMNISPOOL_TEST_NO_PORT, "
             "the port is busy or doesn't exist."_s);

    // Without an error line: last line, else exit code
    qputenv("FAKE_ESPTOOL_MODE", "plain");
    QVERIFY(flasher.start(findEsptool(), {u"--chip"_s, u"esp8266"_s}));
    QTRY_COMPARE(finished.count(), 2);
    QCOMPARE(finished.at(1).at(1).toString(), u"Something else went wrong"_s);
    qputenv("FAKE_ESPTOOL_MODE", "quiet");
    QVERIFY(flasher.start(findEsptool(), {u"--chip"_s, u"esp8266"_s}));
    QTRY_COMPARE(finished.count(), 3);
    QCOMPARE(finished.at(2).at(0).toBool(), false);
    QCOMPARE(finished.at(2).at(1).toString(), u"fake_esptool ended with code 3."_s);
}

void TestFirmwareFlasher::startRejectsInvalid()
{
    FirmwareFlasher flasher;
    QVERIFY(!flasher.start(QString(), {u"--chip"_s}));
    QVERIFY(!flasher.start(findEsptool(), {}));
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
    QVERIFY(finished.at(0).at(1).toString().startsWith(u"not-a-program could not be started"_s));
    QVERIFY(!flasher.isRunning());
#else
    QSKIP("Needs Unix file permissions");
#endif
}

void TestFirmwareFlasher::uf2Chips()
{
    QVERIFY(FirmwareFlasher::isUf2(u"rp2040"_s));
    QVERIFY(FirmwareFlasher::isUf2(u"rp2350"_s));
    for (const QString &id : {u"esp32"_s, u"esp8266_d1mini"_s, u"RP2040"_s, QString()})
        QVERIFY2(!FirmwareFlasher::isUf2(id), qPrintable(id));
}

void TestFirmwareFlasher::uf2Problem_data()
{
    QTest::addColumn<QString>("mcu");
    QTest::addColumn<QByteArray>("image");
    QTest::addColumn<QString>("problem");
    const QString notUf2 = u"Not a UF2 file."_s;
    const QString not2040 = u"The UF2 file is not for the RP2040."_s;
    const QString not2350 = u"The UF2 file is not for the RP2350."_s;
    const QByteArray b2040 = uf2Block(0xe48bff56u);
    const QByteArray abs = uf2Block(0xe48bff57u);
    QTest::newRow("rp2040") << u"rp2040"_s << b2040 + b2040 << QString();
    QTest::newRow("rp2350 arm, abs block") << u"rp2350"_s << abs + uf2Block(0xe48bff59u)
                                            << QString();
    QTest::newRow("rp2350 risc-v") << u"rp2350"_s << uf2Block(0xe48bff5au) << QString();
    QTest::newRow("rp2350 arm-ns") << u"rp2350"_s << uf2Block(0xe48bff5bu) << QString();
    QTest::newRow("empty") << u"rp2040"_s << QByteArray() << notUf2;
    QTest::newRow("short") << u"rp2040"_s << b2040.left(511) << notUf2;
    QTest::newRow("bin") << u"rp2040"_s << QByteArray(512, '\xE9') << notUf2;
    QTest::newRow("bad magic") << u"rp2040"_s << b2040 + uf2Block(0xe48bff56u, 0x2000u, 1u)
                               << notUf2;
    QTest::newRow("bad end") << u"rp2040"_s << b2040.left(508) + QByteArray(4, '\0') << notUf2;
    QTest::newRow("no family") << u"rp2040"_s << uf2Block(0xe48bff56u, 0u) << not2040;
    QTest::newRow("rp2350 for rp2040") << u"rp2040"_s << abs + uf2Block(0xe48bff59u) << not2040;
    QTest::newRow("rp2040 for rp2350") << u"rp2350"_s << b2040 << not2350;
    QTest::newRow("only abs block") << u"rp2350"_s << abs << not2350;
    QTest::newRow("cyw43 firmware") << u"rp2350"_s << uf2Block(0xe48bff55u) << not2350;
    QTest::newRow("esp32") << u"esp32"_s << b2040
                           << u"This microcontroller is not flashed with UF2 files."_s;
}

void TestFirmwareFlasher::uf2Problem()
{
    QFETCH(QString, mcu);
    QFETCH(QByteArray, image);
    QFETCH(QString, problem);
    QCOMPARE(FirmwareFlasher::uf2Problem(mcu, image), problem);
}

void TestFirmwareFlasher::bundledFirmwareForPico()
{
    writeFirmware(R"({"mcu":"rp2040","fw":16,"proto":5})", false, u"rp2040"_s);
    // .bin is not enough
    QFile bin(m_dir.filePath(u"OmniSpool-rp2040.bin"_s));
    QVERIFY(bin.open(QIODevice::WriteOnly));
    bin.close();
    QVERIFY(FirmwareFlasher::bundledFirmware(u"rp2040"_s).path.isEmpty());
    QFile uf2(m_dir.filePath(u"OmniSpool-rp2040.uf2"_s));
    QVERIFY(uf2.open(QIODevice::WriteOnly));
    uf2.write(uf2Block(0xe48bff56u));
    uf2.close();
    const FirmwareFlasher::Firmware fw = FirmwareFlasher::bundledFirmware(u"rp2040"_s);
    QCOMPARE(fw.path, QDir(m_dir.path()).filePath(u"OmniSpool-rp2040.uf2"_s));
    QCOMPARE(fw.fw, 16);
    QVERIFY(FirmwareFlasher::bundledFirmware(u"rp2350"_s).path.isEmpty());
}

void TestFirmwareFlasher::findUf2Drive()
{
    const QString d2350 = makeDrive(u"d2350"_s, "RP2350");
    const QString none = makeDrive(u"none"_s, QByteArray());
    const QString other = makeDrive(u"other"_s, "RPI-RP2-OTHER");
    const QString d2040 = makeDrive(u"d2040"_s, "RPI-RP2");
    qputenv("OMNISPOOL_UF2_DRIVES",
            QStringList{d2350, none, other, d2040}.join(QDir::listSeparator()).toUtf8());
    QCOMPARE(FirmwareFlasher::uf2Drives(), (QStringList{d2350, none, other, d2040}));
    QCOMPARE(firstDrive(u"rp2040"_s), d2040);
    QCOMPARE(firstDrive(u"rp2350"_s), d2350);
    QVERIFY(firstDrive(u"esp32"_s).isEmpty());
    // Only drives that take the file
    qputenv("OMNISPOOL_UF2_DRIVES", d2350.toUtf8());
    QVERIFY(firstDrive(u"rp2040"_s).isEmpty());
#ifdef Q_OS_UNIX
    QVERIFY(QFile::setPermissions(d2350, QFile::ReadOwner | QFile::ExeOwner));
    QVERIFY(firstDrive(u"rp2350"_s).isEmpty());
    QVERIFY(QFile::setPermissions(d2350, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
#endif
}

void TestFirmwareFlasher::flashUf2Succeeds()
{
    const QString drive = makeDrive(u"d2040"_s, "RPI-RP2");
    qputenv("OMNISPOOL_UF2_DRIVES", drive.toUtf8());
    QByteArray image;
    for (int i = 0; i < 70; ++i) // more than two chunks
        image += uf2Block(0xe48bff56u);
    FirmwareFlasher flasher;
    flasher.setUf2Timeout(300);
    QSignalSpy progress(&flasher, &FirmwareFlasher::progress);
    QSignalSpy steps(&flasher, &FirmwareFlasher::step);
    QSignalSpy finished(&flasher, &FirmwareFlasher::finished);
    QVERIFY(flasher.startUf2(u"rp2040"_s, QString(), writeImage(image)));
    QVERIFY(flasher.isRunning());
    QVERIFY(!flasher.startUf2(u"rp2040"_s, QString(), writeImage(image)));
    QVERIFY(!flasher.start(findEsptool(), {u"--chip"_s}));
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 5000);
    QVERIFY(!flasher.isRunning());
    QCOMPARE(finished.at(0).at(0).toBool(), true);
    QFile written(QDir(drive).filePath(u"OmniSpool.uf2"_s));
    QVERIFY(written.open(QIODevice::ReadOnly));
    QCOMPARE(written.readAll(), image);
    QList<int> percents;
    for (const QList<QVariant> &p : progress)
        percents.append(p.at(0).toInt());
    QCOMPARE(percents, (QList<int>{45, 91, 100}));
    QStringList phases;
    for (const QList<QVariant> &st : steps)
        phases.append(st.at(0).toString());
    // No port: no boot loader reset
    QCOMPARE(phases, (QStringList{u"Wait for the boot loader drive"_s, u"Write the firmware"_s,
                                  u"Wait for the chip to reconnect"_s}));
    QVERIFY(flasher.reconnectPort().isEmpty());
}

void TestFirmwareFlasher::flashUf2WithoutDrive()
{
    qputenv("OMNISPOOL_UF2_DRIVES", makeDrive(u"d2350"_s, "RP2350").toUtf8());
    FirmwareFlasher flasher;
    flasher.setUf2Timeout(300);
    QSignalSpy finished(&flasher, &FirmwareFlasher::finished);
    QVERIFY(flasher.startUf2(u"rp2040"_s, QString(), writeImage(uf2Block(0xe48bff56u))));
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 5000);
    QCOMPARE(finished.at(0).at(0).toBool(), false);
    QVERIFY(finished.at(0).at(1).toString().contains(u"Hold BOOTSEL"_s));
    QVERIFY(!flasher.isRunning());
}

void TestFirmwareFlasher::flashUf2RejectsWrongImage()
{
    const QString drive = makeDrive(u"d2040"_s, "RPI-RP2");
    qputenv("OMNISPOOL_UF2_DRIVES", drive.toUtf8());
    FirmwareFlasher flasher;
    QSignalSpy finished(&flasher, &FirmwareFlasher::finished);
    QVERIFY(flasher.startUf2(u"rp2040"_s, QString(), writeImage(uf2Block(0xe48bff59u))));
    QTRY_COMPARE(finished.count(), 1);
    QCOMPARE(finished.at(0).at(1).toString(), u"The UF2 file is not for the RP2040."_s);
    // Missing file
    QVERIFY(flasher.startUf2(u"rp2040"_s, QString(), m_dir.filePath(u"missing.uf2"_s)));
    QTRY_COMPARE(finished.count(), 2);
    QVERIFY(finished.at(1).at(1).toString().contains(u"could not be read"_s));
    QVERIFY(!QFile::exists(QDir(drive).filePath(u"OmniSpool.uf2"_s)));
}

void TestFirmwareFlasher::flashUf2WriteFails()
{
    const QString drive = makeDrive(u"d2350"_s, "RP2350");
    qputenv("OMNISPOOL_UF2_DRIVES", drive.toUtf8());
    // Target name taken by a folder
    QVERIFY(QDir(drive).mkdir(u"OmniSpool.uf2"_s));
    FirmwareFlasher flasher;
    QSignalSpy finished(&flasher, &FirmwareFlasher::finished);
    QVERIFY(flasher.startUf2(u"rp2350"_s, QString(),
                             writeImage(uf2Block(0xe48bff57u) + uf2Block(0xe48bff59u))));
    QTRY_COMPARE(finished.count(), 1);
    QCOMPARE(finished.at(0).at(0).toBool(), false);
    QVERIFY(finished.at(0).at(1).toString().startsWith(u"Writing to "_s));
    QVERIFY(!flasher.isRunning());
#ifdef Q_OS_LINUX
    // Drive full: error before, warning at the last block
    QVERIFY(QDir(drive).rmdir(u"OmniSpool.uf2"_s));
    QVERIFY(QFile::link(u"/dev/full"_s, QDir(drive).filePath(u"OmniSpool.uf2"_s)));
    QByteArray big = uf2Block(0xe48bff57u);
    for (int i = 0; i < 70; ++i)
        big += uf2Block(0xe48bff59u);
    QSignalSpy progress(&flasher, &FirmwareFlasher::progress);
    QVERIFY(flasher.startUf2(u"rp2350"_s, QString(), writeImage(big)));
    QTRY_COMPARE(finished.count(), 2);
    QCOMPARE(finished.at(1).at(0).toBool(), false);
    QVERIFY2(finished.at(1).at(1).toString().contains(qt_error_string(ENOSPC)),
             qPrintable(finished.at(1).at(1).toString()));
    QVERIFY(progress.isEmpty());
    flasher.setUf2Timeout(300);
    QSignalSpy lines(&flasher, &FirmwareFlasher::outputLine);
    QVERIFY(flasher.startUf2(u"rp2350"_s, QString(), writeImage(uf2Block(0xe48bff59u))));
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 3, 5000);
    // Error and no board: not written
    QCOMPARE(finished.at(2).at(0).toBool(), false);
    QVERIFY2(finished.at(2).at(1).toString().contains(u"did not come back"_s),
             qPrintable(finished.at(2).at(1).toString()));
    QStringList text;
    for (const QList<QVariant> &l : lines)
        text.append(l.at(0).toString());
    QVERIFY(text.join(u'\n').contains(u"error after the last block"_s));
#endif
}

// Error at the last block, board restarts
void TestFirmwareFlasher::flashUf2LastBlockBoardBack()
{
#ifdef Q_OS_LINUX
    const QString drive = makeDrive(u"d2350"_s, "RP2350");
    qputenv("OMNISPOOL_UF2_DRIVES", drive.toUtf8());
    QVERIFY(QFile::link(u"/dev/full"_s, QDir(drive).filePath(u"OmniSpool.uf2"_s)));
    bool back = false;
    FirmwareFlasher::setPortSource([&back] {
        return back ? QList<FirmwareFlasher::Port>{{u"p2"_s, u"/dev/p2"_s, 0x2e8a, 0x0009, {}}}
                    : QList<FirmwareFlasher::Port>{};
    });
    FirmwareFlasher flasher;
    flasher.setUf2Timeout(3000);
    QSignalSpy finished(&flasher, &FirmwareFlasher::finished);
    QSignalSpy lines(&flasher, &FirmwareFlasher::outputLine);
    QVERIFY(flasher.startUf2(u"rp2350"_s, QString(), writeImage(uf2Block(0xe48bff59u))));
    QTimer::singleShot(300, this, [&back] { back = true; });
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 5000);
    QCOMPARE(finished.at(0).at(0).toBool(), true);
    QCOMPARE(flasher.reconnectPort(), u"p2"_s);
    QVERIFY(lines.count() > 0);
#else
    QSKIP("Needs /dev/full");
#endif
}

// A stuck tool or wait can be ended
void TestFirmwareFlasher::cancelFlash()
{
    FirmwareFlasher flasher;
    QSignalSpy finished(&flasher, &FirmwareFlasher::finished);
    QSignalSpy running(&flasher, &FirmwareFlasher::runningChanged);
    flasher.cancel(); // idle: nothing happens
    QCOMPARE(finished.count(), 0);
    qputenv("FAKE_ESPTOOL_MODE", "hang");
    QVERIFY(flasher.start(QString::fromUtf8(FAKE_ESPTOOL), {u"write-flash"_s}, {u"again"_s}));
    QTRY_VERIFY(QFile::exists(m_dir.filePath(u"args.txt"_s))); // the tool runs
    QElapsedTimer t;
    t.start();
    flasher.cancel();
    QTRY_COMPARE(finished.count(), 1);
    QVERIFY(t.elapsed() < 5000);
    QCOMPARE(finished.at(0).at(0).toBool(), false);
    QCOMPARE(finished.at(0).at(1).toString(), u"Cancelled."_s);
    QVERIFY(flasher.wasCancelled());
    QVERIFY(!flasher.isRunning());
    QTest::qWait(200); // no second try after a cancel
    QCOMPARE(finished.count(), 1);
    // Waiting for the boot loader drive
    qputenv("OMNISPOOL_UF2_DRIVES", m_dir.filePath(u"none"_s).toUtf8());
    flasher.setUf2Timeout(30000);
    QVERIFY(flasher.startUf2(u"rp2040"_s, QString(), writeImage(uf2Block(0xe48bff56u))));
    QVERIFY(!flasher.wasCancelled());
    QTRY_VERIFY(flasher.isRunning());
    flasher.cancel();
    QTRY_COMPARE(finished.count(), 2);
    QCOMPARE(finished.at(1).at(1).toString(), u"Cancelled."_s);
    QVERIFY(!flasher.isRunning());
    QCOMPARE(running.last().at(0).toBool(), false);
}

// The second one would keep port and chip busy
void TestFirmwareFlasher::cancelEndsBothProcesses()
{
#ifdef Q_OS_UNIX
    FirmwareFlasher flasher;
    QSignalSpy finished(&flasher, &FirmwareFlasher::finished);
    const QString path = m_dir.filePath(u"child.txt"_s);
    const auto restore = qScopeGuard([] { qunsetenv("FAKE_ESPTOOL_CHILD"); });
    qputenv("FAKE_ESPTOOL_CHILD", QFile::encodeName(path));
    qputenv("FAKE_ESPTOOL_MODE", "two");
    // It ends with a code, as after taskkill on Windows
    QVERIFY(flasher.start(QString::fromUtf8(FAKE_ESPTOOL), {u"write-flash"_s}, {u"again"_s}));
    const auto child = [&path] {
        QFile f(path);
        return f.open(QIODevice::ReadOnly) ? f.readAll().toInt() : 0;
    };
    QTRY_VERIFY(child() > 0);
    const pid_t pid = child();
    QCOMPARE(::kill(pid, 0), 0);
    flasher.cancel();
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 1500);
    QTRY_VERIFY(::kill(pid, 0) != 0);
    QCOMPARE(finished.at(0).at(1).toString(), u"Cancelled."_s);
    QTest::qWait(200); // no second try
    QVERIFY(!flasher.isRunning());
    QVERIFY(flasher.wasCancelled());
#endif
}

void TestFirmwareFlasher::cancelStubbornTool()
{
#ifdef Q_OS_UNIX
    FirmwareFlasher flasher;
    QSignalSpy finished(&flasher, &FirmwareFlasher::finished);
    qputenv("FAKE_ESPTOOL_MODE", "stubborn");
    QVERIFY(flasher.start(QString::fromUtf8(FAKE_ESPTOOL), {u"write-flash"_s}));
    QTRY_VERIFY(QFile::exists(m_dir.filePath(u"args.txt"_s)));
    QTest::qWait(100); // it ignores the signal by now
    flasher.cancel();
    flasher.cancel(); // impatient
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 5000);
    QVERIFY(flasher.wasCancelled());
    QTest::qWait(100);
    QCOMPARE(finished.count(), 1);
#endif
}

void TestFirmwareFlasher::startUf2RejectsInvalid()
{
    FirmwareFlasher flasher;
    const QString image = writeImage(uf2Block(0xe48bff56u));
    QVERIFY(!flasher.startUf2(u"esp32"_s, QString(), image));
    QVERIFY(!flasher.startUf2(u"rp2040"_s, QString(), QString()));
    QVERIFY(!flasher.isRunning());
}

void TestFirmwareFlasher::makerBoardTools()
{
    using T = FirmwareFlasher::Tool;
    const QStringList uf2{u"samd21_feather_m0"_s, u"samd21_qtpy_m0"_s, u"samd21_xiao"_s,
                          u"samd51_feather_m4"_s, u"samd51_itsybitsy_m4"_s, u"samd51_metro_m4"_s,
                          u"nrf52840_feather"_s, u"nrf52840_xiao"_s};
    for (const QString &id : uf2) {
        QCOMPARE(FirmwareFlasher::tool(id), T::Uf2);
        QVERIFY(!FirmwareFlasher::needsPort(id));
        QCOMPARE(FirmwareFlasher::filePatterns(id), u"*.uf2 *.bin *.hex"_s);
        QVERIFY2(!FirmwareFlasher::preparation(id).isEmpty(), qPrintable(id));
    }
    for (const QString &id : {u"samd21_mkrwifi1010"_s, u"samd21_nano33iot"_s, u"sam3x8e"_s}) {
        QCOMPARE(FirmwareFlasher::tool(id), T::Bossac);
        QVERIFY(FirmwareFlasher::needsPort(id));
        QCOMPARE(FirmwareFlasher::filePatterns(id), u"*.bin"_s);
        if (id != u"sam3x8e"_s) // only after a failure
            QVERIFY2(FirmwareFlasher::preparation(id).isEmpty(), qPrintable(id));
        QVERIFY2(!FirmwareFlasher::preparation(id, true).isEmpty(), qPrintable(id));
    }
    for (const QString &id : {u"stm32f401_blackpill"_s, u"stm32f411_blackpill"_s}) {
        QCOMPARE(FirmwareFlasher::tool(id), T::DfuUtil);
        QVERIFY(!FirmwareFlasher::needsPort(id));
        QVERIFY(FirmwareFlasher::preparation(id).contains(u"BOOT0"_s));
    }
    // Earlier boards keep their way
    QCOMPARE(FirmwareFlasher::filePatterns(u"rp2040"_s), u"*.uf2"_s);
    QCOMPARE(FirmwareFlasher::filePatterns(u"avr"_s), u"*.hex"_s);
    QCOMPARE(FirmwareFlasher::filePatterns(u"esp32"_s), u"*.bin"_s);
    QVERIFY(FirmwareFlasher::filePatterns(u"bogus"_s).isEmpty());
    for (const QString &id : {u"rp2040"_s, u"avr"_s, u"ra4m1"_s, u"bogus"_s})
        QVERIFY2(FirmwareFlasher::preparation(id).isEmpty(), qPrintable(id));
    // ESP boards: BOOT by hand when auto reset fails
    for (const QString &id : {u"esp8266_d1mini"_s, u"esp32"_s, u"esp32c3"_s, u"esp32s3"_s,
                              u"esp32s3_lcdwiki_es3c40p"_s}) {
        QVERIFY2(FirmwareFlasher::needsPort(id), qPrintable(id));
        QCOMPARE(FirmwareFlasher::filePatterns(id), u"*.bin"_s);
        const QString text = FirmwareFlasher::preparation(id, true);
        QVERIFY2(FirmwareFlasher::preparation(id).isEmpty() && text.contains(u"Hold BOOT"_s) && text.contains(u"EN or RST"_s), qPrintable(id));
    }
    // Toolhead boards: STM32 ROM DFU, RP2040 UF2
    for (const QString &id : {u"stm32g0b1_btt_sb2209"_s, u"stm32g0b1_fysetc_h36_v13"_s,
                              u"stm32g431_fysetc_h36_v2"_s, u"stm32h723_btt_ebb_pro"_s}) {
        QCOMPARE(FirmwareFlasher::tool(id), T::DfuUtil);
        QVERIFY(!FirmwareFlasher::needsPort(id));
        const QString text = FirmwareFlasher::preparation(id);
        QVERIFY2(text.contains(u"BOOT"_s) && !text.contains(u"24 V"_s), qPrintable(id));
    }
    // EBB V1.1: boot loader switches the heater on
    for (const QString &id : {u"stm32g0b1_btt_ebb36_v1"_s, u"stm32g0b1_btt_ebb42_v1"_s})
        QVERIFY2(FirmwareFlasher::preparation(id).contains(u"Disconnect 24 V"_s), qPrintable(id));
    for (const QString &id : {u"rp2040_mks_thr"_s, u"rp2040_mellow_sb2040_v3"_s,
                              u"rp2040_btt_sb2209_usb"_s}) {
        QCOMPARE(FirmwareFlasher::tool(id), T::Uf2);
        QCOMPARE(FirmwareFlasher::filePatterns(id), u"*.uf2"_s);
        QVERIFY2(FirmwareFlasher::preparation(id).contains(u"hold BOOT"_s), qPrintable(id));
    }
    for (const QString &id : {u"stm32g0b1"_s, u"rp2040_bogus_x"_s, u"stm32h723"_s})
        QVERIFY2(!FirmwareFlasher::canFlash(id), qPrintable(id));
    QVERIFY(FirmwareFlasher::needsPort(u"avr"_s));
    QVERIFY(!FirmwareFlasher::needsPort(u"ra4m1"_s));
    QVERIFY(!FirmwareFlasher::needsPort(u"bogus"_s));
    for (const QString &id : {u"stm32"_s, u"stm32f401"_s, u"samd21"_s, u"nrf52840"_s})
        QVERIFY2(!FirmwareFlasher::canFlash(id), qPrintable(id));
}

void TestFirmwareFlasher::argumentsForMakerBoards()
{
    // MKR, Nano 33 IoT: boot loader port, offset for bossac 1.9
    const QStringList samba{u"--port=/dev/ttyACM1"_s, u"-U"_s, u"-i"_s, u"--offset=0x2000"_s,
                            u"-w"_s, u"-v"_s, u"fw.bin"_s, u"-R"_s};
    QCOMPARE(FirmwareFlasher::arguments(u"samd21_mkrwifi1010"_s, u"/dev/ttyACM1"_s, u"fw.bin"_s),
             samba);
    QCOMPARE(FirmwareFlasher::arguments(u"samd21_nano33iot"_s, u"/dev/ttyACM1"_s, u"fw.bin"_s),
             samba);
    // Due: bossac 1.9 takes -U0 as one word
    QCOMPARE(FirmwareFlasher::arguments(u"sam3x8e"_s, u"COM4"_s, u"fw.bin"_s),
             (QStringList{u"--port=COM4"_s, u"-U0"_s, u"-e"_s, u"-w"_s, u"-v"_s,
                          u"-b"_s, u"fw.bin"_s, u"-R"_s}));
    // Black Pill: DfuSe, port not used
    const QStringList dfu{u"--device"_s, u"0483:df11"_s, u"-a"_s, u"0"_s, u"-s"_s,
                          u"0x08000000:leave"_s, u"-D"_s, u"fw.bin"_s};
    QCOMPARE(FirmwareFlasher::arguments(u"stm32f411_blackpill"_s, QString(), u"fw.bin"_s), dfu);
    QCOMPARE(FirmwareFlasher::arguments(u"stm32f401_blackpill"_s, u"COM9"_s, u"fw.bin"_s), dfu);
    // Invalid: no port, no file, UF2 boards
    QVERIFY(FirmwareFlasher::arguments(u"sam3x8e"_s, QString(), u"fw.bin"_s).isEmpty());
    QVERIFY(FirmwareFlasher::arguments(u"samd21_nano33iot"_s, u"COM4"_s, QString()).isEmpty());
    QVERIFY(FirmwareFlasher::arguments(u"stm32f411_blackpill"_s, QString(), QString()).isEmpty());
    QVERIFY(FirmwareFlasher::arguments(u"samd21_xiao"_s, u"COM4"_s, u"fw.bin"_s).isEmpty());
    QVERIFY(FirmwareFlasher::fallbackArguments(u"sam3x8e"_s, u"COM4"_s, u"fw.bin"_s).isEmpty());
}

// Intel HEX line with checksum
static QByteArray hexLine(quint8 type, quint16 offset, const QByteArray &data)
{
    QByteArray raw;
    raw.append(char(data.size()));
    raw.append(char(offset >> 8));
    raw.append(char(offset & 0xFF));
    raw.append(char(type));
    raw.append(data);
    quint8 sum = 0;
    for (char c : raw)
        sum += quint8(c);
    raw.append(char(quint8(-sum)));
    return ':' + raw.toHex().toUpper() + "\r\n";
}

void TestFirmwareFlasher::toUf2_data()
{
    QTest::addColumn<QString>("mcu");
    QTest::addColumn<QByteArray>("file");
    QTest::addColumn<int>("blocks"); // 0: refused
    QTest::addColumn<QString>("problem");
    const QByteArray eof = hexLine(0x01, 0, {});
    const QByteArray nrfBase = hexLine(0x04, 0, QByteArray::fromHex("0002"));
    const QByteArray data16(16, '\x5A');
    const QString hexError = u"Not a valid Intel HEX file."_s;
    QTest::newRow("samd21 bin") << u"samd21_xiao"_s << QByteArray(600, '\x11') << 3 << QString();
    QTest::newRow("samd51 bin") << u"samd51_metro_m4"_s << QByteArray(256, '\x22') << 1
                                << QString();
    QTest::newRow("nrf hex") << u"nrf52840_feather"_s
                             << nrfBase + hexLine(0x00, 0x6000, data16)
                                    + hexLine(0x00, 0x6100, data16) + eof
                             << 2 << QString();
    QTest::newRow("hex segment address") << u"samd21_feather_m0"_s
                                         << hexLine(0x02, 0, QByteArray::fromHex("0200"))
                                                + hexLine(0x00, 0, data16) + eof
                                         << 1 << QString();
    QTest::newRow("hex start record") << u"nrf52840_xiao"_s
                                      << nrfBase + hexLine(0x00, 0x7000, data16)
                                             + hexLine(0x05, 0, QByteArray(4, '\0')) + eof
                                      << 1 << QString();
    QByteArray badSum = nrfBase + hexLine(0x00, 0x6000, data16) + eof;
    const qsizetype sumAt = badSum.indexOf("\r\n:00000001") - 1; // checksum of the data line
    QVERIFY(sumAt > 0);
    badSum[sumAt] = badSum.at(sumAt) == 'F' ? 'E' : 'F';
    QTest::newRow("hex bad checksum") << u"nrf52840_feather"_s << badSum << 0 << hexError;
    QTest::newRow("hex no eof") << u"nrf52840_feather"_s << nrfBase + hexLine(0x00, 0x6000, data16)
                                << 0 << hexError;
    QTest::newRow("hex after eof") << u"nrf52840_feather"_s
                                   << nrfBase + eof + hexLine(0x00, 0x6000, data16) << 0
                                   << hexError;
    QTest::newRow("hex bad type") << u"nrf52840_feather"_s
                                  << hexLine(0x06, 0, data16) + eof << 0 << hexError;
    QTest::newRow("hex bad digits") << u"nrf52840_feather"_s << QByteArray(":10XX\r\n") + eof
                                    << 0 << hexError;
    QTest::newRow("hex short") << u"nrf52840_feather"_s << QByteArray(":00\r\n") << 0
                               << hexError;
    QTest::newRow("hex boot loader area") << u"nrf52840_feather"_s
                                          << hexLine(0x00, 0x1000, data16) + eof << 0
                                          << u"The firmware lies outside the application area "
                                             "of the nRF52840 (0x26000 to 0xed000)."_s;
    QTest::newRow("empty") << u"samd21_xiao"_s << QByteArray() << 0
                           << u"The firmware file is empty."_s;
    QTest::newRow("bin too big") << u"samd21_qtpy_m0"_s << QByteArray(0x3e001, '\0') << 0
                                 << u"The firmware lies outside the application area of the "
                                    "SAMD21 (0x2000 to 0x40000)."_s;
    QTest::newRow("bin fills flash") << u"samd21_qtpy_m0"_s << QByteArray(0x3e000, '\0') << 992
                                     << QString();
    QTest::newRow("uf2 wrong family") << u"samd21_xiao"_s << uf2Block(0x55114460u) << 0
                                      << u"The UF2 file is not for the SAMD21."_s;
    QTest::newRow("uf2 rp2040") << u"rp2040"_s << uf2Block(0xe48bff56u) << 1 << QString();
    QTest::newRow("bin for rp2040") << u"rp2040"_s << QByteArray(512, '\x11') << 0
                                    << u"Not a UF2 file."_s;
}

void TestFirmwareFlasher::toUf2()
{
    QFETCH(QString, mcu);
    QFETCH(QByteArray, file);
    QFETCH(int, blocks);
    QFETCH(QString, problem);
    QString error;
    const QByteArray image = FirmwareFlasher::toUf2(mcu, file, &error);
    QCOMPARE(image.size(), blocks * 512);
    QCOMPARE(error, problem);
    if (blocks > 0)
        QCOMPARE(FirmwareFlasher::uf2Problem(mcu, image), QString());
}

// Block fields as microsoft/uf2 README describes them
void TestFirmwareFlasher::toUf2Layout()
{
    QByteArray bin(300, '\x11');
    bin[299] = '\x22';
    const QByteArray image = FirmwareFlasher::toUf2(u"samd51_feather_m4"_s, bin);
    QCOMPARE(image.size(), 1024);
    const auto word = [&image](int at) { return qFromLittleEndian<quint32>(image.constData() + at); };
    QCOMPARE(word(8), 0x2000u);
    QCOMPARE(word(12), 0x4000u);
    QCOMPARE(word(16), 256u);
    QCOMPARE(word(20), 0u);
    QCOMPARE(word(24), 2u);
    QCOMPARE(word(28), 0x55114460u);
    QCOMPARE(word(512 + 12), 0x4100u);
    QCOMPARE(word(512 + 20), 1u);
    // Rest of the page 0xFF, rest of the block 0
    QCOMPARE(image.at(512 + 32 + 43), '\x22');
    QCOMPARE(image.at(512 + 32 + 44), '\xFF');
    QCOMPARE(image.at(512 + 32 + 256), '\0');
    QCOMPARE(word(512 + 508), 0x0AB16F30u);
    // Hex: addresses from the file
    const QByteArray hex = hexLine(0x04, 0, QByteArray::fromHex("0002"))
                           + hexLine(0x00, 0x7010, QByteArray(4, '\x33')) + hexLine(0x01, 0, {});
    const QByteArray nrf = FirmwareFlasher::toUf2(u"nrf52840_xiao"_s, hex);
    QCOMPARE(nrf.size(), 512);
    QCOMPARE(qFromLittleEndian<quint32>(nrf.constData() + 12), 0x27000u);
    QCOMPARE(qFromLittleEndian<quint32>(nrf.constData() + 28), 0xada52840u);
    QCOMPARE(nrf.mid(32, 16), QByteArray(16, '\xFF'));
    QCOMPARE(nrf.mid(48, 4), QByteArray(4, '\x33'));
}

void TestFirmwareFlasher::findUf2DriveForMakerBoards()
{
    const QString old = makeDrive(u"old"_s, "SAMD21G18A-Feather-v0");
    const QString metro = makeDrive(u"metro"_s, "SAMD51J19A-Metro-v0");
    const QString qtpy = makeDrive(u"qtpy"_s, "SAMD21E18A-QTPy-v0");
    qputenv("OMNISPOOL_UF2_DRIVES",
            QStringList{old, metro, qtpy}.join(QDir::listSeparator()).toUtf8());
    QCOMPARE(firstDrive(u"samd21_feather_m0"_s), old);
    QCOMPARE(firstDrive(u"samd51_metro_m4"_s), metro);
    QCOMPARE(firstDrive(u"samd21_qtpy_m0"_s), qtpy);
    // Other boards with the same chip: no drive
    QVERIFY(firstDrive(u"samd21_xiao"_s).isEmpty());
    QVERIFY(firstDrive(u"samd51_feather_m4"_s).isEmpty());
    QVERIFY(firstDrive(u"rp2040"_s).isEmpty());
    QVERIFY(firstDrive(u"samd21_mkrwifi1010"_s).isEmpty());
    const QString current = makeDrive(u"new"_s, "SAMD21G18A-Feather-M0-Express-v0");
    qputenv("OMNISPOOL_UF2_DRIVES", current.toUtf8());
    QCOMPARE(firstDrive(u"samd21_feather_m0"_s), current);
}

void TestFirmwareFlasher::flashUf2FromBin()
{
    const QString drive = makeDrive(u"xiao"_s, "SAMD21G18A-XIAO-v0");
    qputenv("OMNISPOOL_UF2_DRIVES", drive.toUtf8());
    const QByteArray bin(1000, '\x5A');
    const QString path = m_dir.filePath(u"fw.bin"_s);
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(bin);
    f.close();
    FirmwareFlasher flasher;
    flasher.setUf2Timeout(300);
    QSignalSpy finished(&flasher, &FirmwareFlasher::finished);
    QVERIFY(flasher.startUf2(u"samd21_xiao"_s, QString(), path));
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 5000);
    QCOMPARE(finished.at(0).at(0).toBool(), true);
    QFile written(QDir(drive).filePath(u"OmniSpool.uf2"_s));
    QVERIFY(written.open(QIODevice::ReadOnly));
    QCOMPARE(written.readAll(), FirmwareFlasher::toUf2(u"samd21_xiao"_s, bin));
    written.close(); // Windows removes no open file
    // Broken hex: nothing written
    QVERIFY(QFile::remove(written.fileName()));
    QFile hex(m_dir.filePath(u"fw.hex"_s));
    QVERIFY(hex.open(QIODevice::WriteOnly));
    hex.write(":10000000\r\n");
    hex.close();
    QVERIFY(flasher.startUf2(u"samd21_xiao"_s, QString(), hex.fileName()));
    QTRY_COMPARE(finished.count(), 2);
    QCOMPARE(finished.at(1).at(1).toString(), u"Not a valid Intel HEX file."_s);
    QVERIFY(!QFile::exists(written.fileName()));
}

void TestFirmwareFlasher::flashUf2NrfWithoutDrive()
{
    // A drive of another board does not count
    qputenv("OMNISPOOL_UF2_DRIVES", makeDrive(u"feather"_s, "SAMD21G18A-Feather-v0").toUtf8());
    FirmwareFlasher flasher;
    flasher.setUf2Timeout(300);
    QSignalSpy finished(&flasher, &FirmwareFlasher::finished);
    QSignalSpy steps(&flasher, &FirmwareFlasher::step);
    const QByteArray hex = hexLine(0x04, 0, QByteArray::fromHex("0002"))
                           + hexLine(0x00, 0x6000, QByteArray(16, '\x01')) + hexLine(0x01, 0, {});
    QFile f(m_dir.filePath(u"fw.hex"_s));
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(hex);
    f.close();
    QVERIFY(flasher.startUf2(u"nrf52840_feather"_s, QString(), f.fileName()));
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 5000);
    QCOMPARE(finished.at(0).at(0).toBool(), false);
    QVERIFY(finished.at(0).at(1).toString().contains(u"reset button twice"_s));
    QCOMPARE(steps.count(), 1);
    QCOMPARE(steps.at(0).at(0).toString(), u"Wait for the boot loader drive"_s);
}

// The running firmware opens the drive, 1200 baud would not
void TestFirmwareFlasher::flashUf2NrfByCommand()
{
#ifdef Q_OS_LINUX
    const QString foreign = makeDrive(u"foreign"_s, "nRF52840-Feather-revE");
    qputenv("OMNISPOOL_UF2_DRIVES", foreign.toUtf8());
    const int master = ::posix_openpt(O_RDWR | O_NOCTTY);
    QVERIFY(master >= 0);
    const auto close = qScopeGuard([master] { ::close(master); });
    QVERIFY(::grantpt(master) == 0 && ::unlockpt(master) == 0);
    const QString pty = QString::fromLocal8Bit(::ptsname(master));
    FirmwareFlasher::setPortSource([pty] {
        return QList<FirmwareFlasher::Port>{{pty, pty, 0x239a, 0x8029, {}}};
    });
    QFile f(m_dir.filePath(u"fw.hex"_s));
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(hexLine(0x04, 0, QByteArray::fromHex("0002")) + hexLine(0x00, 0x6000, QByteArray(16, '\x01'))
            + hexLine(0x01, 0, {}));
    f.close();
    FirmwareFlasher flasher;
    flasher.setUf2Timeout(3000);
    QSignalSpy finished(&flasher, &FirmwareFlasher::finished), steps(&flasher, &FirmwareFlasher::step);
    QVERIFY(flasher.startUf2(u"nrf52840_feather"_s, pty, f.fileName()));
    QTRY_COMPARE_WITH_TIMEOUT(steps.count(), 2, 5000);
    char got[64] = {};
    QVERIFY(::read(master, got, sizeof got - 1) > 0);
    QCOMPARE(QByteArray(got), "\n{\"cmd\":\"bootloader\"}\n");
    const QString drive = makeDrive(u"own"_s, "nRF52840-Feather-revE");
    qputenv("OMNISPOOL_UF2_DRIVES", (foreign + QDir::listSeparator() + drive).toUtf8());
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 8000);
    QVERIFY2(finished.at(0).at(0).toBool(), qPrintable(finished.at(0).at(1).toString()));
    QVERIFY(QFile::exists(QDir(drive).filePath(u"OmniSpool.uf2"_s)));
    QVERIFY(!QFile::exists(QDir(foreign).filePath(u"OmniSpool.uf2"_s)));
    QCOMPARE(steps.at(0).at(0).toString(), u"Restart the controller into its boot loader"_s);
#endif
}

void TestFirmwareFlasher::bundledFirmwareForMakerBoards()
{
    // nRF52: the core's .hex; SAMD: .bin
    writeFirmware(R"({"mcu":"nrf52840_feather","fw":23,"proto":10})", true,
                  u"nrf52840_feather"_s);
    QVERIFY(FirmwareFlasher::bundledFirmware(u"nrf52840_feather"_s).path.isEmpty());
    QFile hex(m_dir.filePath(u"OmniSpool-nrf52840_feather.hex"_s));
    QVERIFY(hex.open(QIODevice::WriteOnly));
    hex.write(":00000001FF\n");
    hex.close();
    QCOMPARE(FirmwareFlasher::bundledFirmware(u"nrf52840_feather"_s).path, hex.fileName());
    writeFirmware(R"({"mcu":"samd51_metro_m4","fw":23,"proto":10})", true, u"samd51_metro_m4"_s);
    const FirmwareFlasher::Firmware samd = FirmwareFlasher::bundledFirmware(u"samd51_metro_m4"_s);
    QVERIFY(samd.path.endsWith(u"OmniSpool-samd51_metro_m4.bin"_s));
    QCOMPARE(samd.fw, 23);
    // JSON of another board
    writeFirmware(R"({"mcu":"samd51_metro_m4","fw":23,"proto":10})", true, u"samd51_feather_m4"_s);
    QVERIFY(FirmwareFlasher::bundledFirmware(u"samd51_feather_m4"_s).path.isEmpty());
    // Toolhead boards: STM32 .bin, RP2040 .uf2
    writeFirmware(R"({"mcu":"stm32g0b1_btt_sb2209","fw":24,"proto":10})", true,
                  u"stm32g0b1_btt_sb2209"_s);
    QVERIFY(FirmwareFlasher::bundledFirmware(u"stm32g0b1_btt_sb2209"_s)
                .path.endsWith(u"OmniSpool-stm32g0b1_btt_sb2209.bin"_s));
    writeFirmware(R"({"mcu":"rp2040_mks_thr","fw":24,"proto":10})", true, u"rp2040_mks_thr"_s);
    QVERIFY(FirmwareFlasher::bundledFirmware(u"rp2040_mks_thr"_s).path.isEmpty()); // .bin only
    QFile uf2(m_dir.filePath(u"OmniSpool-rp2040_mks_thr.uf2"_s));
    QVERIFY(uf2.open(QIODevice::WriteOnly));
    uf2.write(QByteArray(512, '\0'));
    uf2.close();
    QCOMPARE(FirmwareFlasher::bundledFirmware(u"rp2040_mks_thr"_s).path, uf2.fileName());
}

void TestFirmwareFlasher::makerBoardPins()
{
    // XIAO footprint: SS D3, RST D2; SPI and I2C fixed
    const QList<hw::PinRole> spi = hw::readerPins(u"samd21_xiao"_s, u"rc522"_s, hw::BusSpi);
    QCOMPARE(spi.size(), 5);
    QCOMPARE(spi.at(0).defaultGpio, 3);
    QVERIFY(!spi.at(0).fixed);
    QCOMPARE(spi.at(1).defaultGpio, 2);
    QCOMPARE(spi.at(2).defaultGpio, 8);
    QVERIFY(spi.at(2).fixed);
    const QList<hw::PinRole> i2c = hw::readerPins(u"samd21_xiao"_s, u"rc522"_s, hw::BusI2c);
    QCOMPARE(i2c.size(), 3);
    QCOMPARE(i2c.at(0).defaultGpio, 4);
    QVERIFY(i2c.at(0).fixed);
    QCOMPARE(hw::readerPins(u"samd21_xiao"_s, u"rfid2"_s, hw::BusI2c).size(), 2);
    // Every default pin lies on the header
    for (const hw::Mcu &m : hw::mcus()) {
        if (m.vendor == u"espressif" || m.vendor == u"raspberrypi" || !m.supported)
            continue;
        QList<int> header;
        for (const hw::BoardPin &p : hw::boardPins(m.id))
            header << p.gpio;
        for (int bus : {int(hw::BusSpi), int(hw::BusI2c)}) {
            for (const hw::PinRole &r : hw::readerPins(m.id, u"rc522"_s, bus))
                QVERIFY2(header.contains(r.defaultGpio),
                         qPrintable(m.id + u' ' + r.role));
        }
    }
    QCOMPARE(hw::pinLabel(u"samd51_metro_m4"_s, 25), u"ICSP-3"_s);
    QCOMPARE(hw::pinLabel(u"samd21_feather_m0"_s, 10), u"D10"_s);
    // Due: D0/D1 carry the host link
    for (const hw::BoardPin &p : hw::boardPins(u"sam3x8e"_s))
        QVERIFY(p.gpio > 1);
    // ItsyBitsy M4: D5 is output only at Vhi
    for (const hw::BoardPin &p : hw::boardPins(u"samd51_itsybitsy_m4"_s))
        QVERIFY(p.gpio != 5);
    QCOMPARE(hw::readerSetting(u"samd21_nano33iot"_s, u"rc522"_s, hw::BusSpi, 0x28,
                               {{u"SDA / SS"_s, 10}, {u"RST"_s, 9}}),
             u"mfrc522,spi,ss=10,rst=9"_s);
    QCOMPARE(hw::readerSetting(u"sam3x8e"_s, u"rc522"_s, hw::BusI2c, 0x28,
                               {{u"SDA"_s, 20}, {u"SCL"_s, 21}, {u"RST"_s, 9}}),
             u"mfrc522,i2c,addr=40,rst=9"_s);
}

void TestFirmwareFlasher::espReservedPins()
{
    // Firmware refuses exactly what the app hides
    QFile ino(QStringLiteral(OMNISPOOL_FIRMWARE_INO));
    QVERIFY(ino.open(QIODevice::ReadOnly));
    const QString src = QString::fromUtf8(ino.readAll());
    static const QRegularExpression re(
        uR"(defined\(CONFIG_IDF_TARGET_(ESP32\w*)\)\s+static const uint8_t ESP_RESERVED\[\] = \{([^}]*)\})"_s);
    QHash<QString, QList<int>> fw;
    for (const QRegularExpressionMatch &m : re.globalMatch(src)) {
        QList<int> pins;
        for (const QString &n : m.captured(2).split(u',', Qt::SkipEmptyParts))
            pins << n.trimmed().toInt();
        fw.insert(m.captured(1).toLower(), pins);
    }
    QCOMPARE(fw.size(), 9);
    QVERIFY(fw.value(u"esp32"_s).contains(6));  // flash clock
    QVERIFY(fw.value(u"esp32c3"_s).contains(18)); // USB D-
    QVERIFY(!fw.value(u"esp32"_s).contains(5));
    for (const hw::Mcu &m : hw::mcus()) {
        if (!m.id.startsWith(u"esp32"))
            continue;
        // Boards: their chip's list, header pins only
        const bool board = m.id.contains(u'_');
        const QString chip = board ? m.id.section(u'_', 0, 0) : m.id;
        QVERIFY2(fw.contains(chip), qPrintable(m.id));
        const QList<int> reserved = fw.value(chip);
        QList<int> all = reserved;
        for (const hw::BoardPin &p : hw::boardPins(m.id)) {
            QVERIFY2(!reserved.contains(p.gpio), qPrintable(m.id + u' ' + QString::number(p.gpio)));
            all << p.gpio;
        }
        if (board)
            continue;
        // Together GPIO0 .. n-1, each once
        std::sort(all.begin(), all.end());
        for (int i = 0; i < all.size(); ++i)
            QVERIFY2(all.at(i) == i, qPrintable(m.id + u' ' + QString::number(i)));
    }
}

void TestFirmwareFlasher::toolheadBoards()
{
    // EBB36 V1.x: MOSI behind the endstop filter, I2C only
    const QString ebb36 = u"stm32g0b1_btt_ebb36_v1"_s;
    QVERIFY(hw::readerPins(ebb36, u"rc522"_s, hw::BusSpi).isEmpty());
    const QList<hw::PinRole> i2c = hw::readerPins(ebb36, u"rc522"_s);
    QCOMPARE(i2c.size(), 2); // no reset pin on P8
    QCOMPARE(i2c.at(0).role, u"SDA"_s);
    QCOMPARE(i2c.at(0).defaultGpio, 20);
    QVERIFY(i2c.at(0).fixed);
    QCOMPARE(i2c.at(1).defaultGpio, 19);
    QCOMPARE(hw::pinLabel(ebb36, 19), u"P8-3 PB3"_s);
    QCOMPARE(hw::readerSetting(ebb36, u"rfid2"_s, hw::BusI2c, 0x28, {}), u"mfrc522,i2c,addr=40"_s);
    QVERIFY(hw::readerSetting(ebb36, u"rc522"_s, hw::BusSpi, 0x28, {}).isEmpty());
    // SB2209: SPI2 on P18, ADXL345 CS not offered
    const QList<hw::PinRole> spi = hw::readerPins(u"stm32g0b1_btt_sb2209"_s, u"rc522"_s, hw::BusSpi);
    QCOMPARE(spi.size(), 5);
    QCOMPARE(spi.at(0).defaultGpio, 10);
    QCOMPARE(spi.at(1).defaultGpio, 8);
    QCOMPARE(spi.at(2).defaultGpio, 26);
    QCOMPARE(hw::pinLabel(u"stm32g0b1_btt_sb2209"_s, 8), u"P18-8 PA8"_s);
    for (const hw::BoardPin &p : hw::boardPins(u"stm32g0b1_btt_sb2240"_s))
        QVERIFY(p.gpio != 28 && p.gpio != 15); // ADXL345, TMC2240
    QCOMPARE(hw::readerSetting(u"stm32g0b1_btt_sb2209"_s, u"rc522"_s, hw::BusSpi, 0x28,
                               {{u"SDA / SS"_s, 10}, {u"RST"_s, 8}}),
             u"mfrc522,spi,ss=10,rst=8"_s);
    // Notes on supply and power
    QCOMPARE(hw::boardInfo(u"stm32g0b1_fysetc_h36_v13"_s).supplyMv, 3300);
    QCOMPARE(hw::boardInfo(u"stm32g0b1_btt_sb2209"_s).supplyMv, 5000);
    QCOMPARE(hw::boardInfo(u"stm32g0b1_btt_sb2209"_s).usbJumper, u"JP3 USB_5V"_s);
    QVERIFY(hw::boardInfo(u"stm32g0b1_btt_ebb36_gen2"_s).flags & hw::Needs24V);
    QVERIFY(hw::boardInfo(u"stm32h723_btt_ebb_pro"_s).flags & hw::FpcAdapter);
    QVERIFY(hw::boardInfo(u"rp2040_mks_thr"_s).flags & hw::SolderPads);
    QCOMPARE(hw::boardInfo(u"rp2040_mks_thr"_s).supplyMv, 0);
    QVERIFY(hw::boardInfo(u"rp2040_mellow_sb2040_v1"_s).flags & hw::FanBoard);
    QVERIFY(hw::boardInfo(u"rp2040_btt_sb2209_usb"_s).flags & hw::Logic5V);
    QCOMPARE(hw::boardInfo(u"esp32"_s).flags, 0);
    QCOMPARE(hw::boardInfo(u"samd21_xiao"_s).supplyMv, 0);
    // Shared chip and USB ID: the user picks
    QCOMPARE(hw::mcuCandidates(u"STM32G0B1"_s, 0x5740, 0x0483).size(), 8);
    QCOMPARE(hw::mcuCandidates(u"RP2040"_s, 0xf00a, 0x2e8a).size(), 6);
    QCOMPARE(hw::mcuCandidates(u"RP2040"_s, 0x000a, 0x2e8a), QStringList{u"rp2040"_s});
    QVERIFY(hw::mcuCandidates(u"STM32G0B2"_s, 0x5740, 0x0483).isEmpty());
    QVERIFY(hw::needsDtr(0x2e8a, 0xf00a));
    // ES3C40P: I2C on IIC, SPI on the other header
    const QString es = u"esp32s3_lcdwiki_es3c40p"_s;
    QCOMPARE(hw::mcuCandidates(u"ESP32-S3"_s, 0x1001, 0x303a), QStringList{u"esp32s3"_s});
    QCOMPARE(hw::mcuCandidates(u"ESP32-S3"_s, 0, 0), QStringList{u"esp32s3"_s});
    // Four pins: no RST, IRQ, BUSY or VEN left
    for (const QString &reader : {u"rc522"_s, u"pn532"_s, u"clrc663"_s, u"st25r3916"_s}) {
        const QList<hw::PinRole> spi = hw::readerPins(es, reader, hw::BusSpi);
        QStringList wires;
        QHash<QString, int> pins;
        for (const hw::PinRole &r : spi) {
            QVERIFY2(r.fixed && !r.optional, qPrintable(reader + r.role));
            wires << u"%1=%2"_s.arg(r.role).arg(r.defaultGpio);
            pins.insert(r.role, r.defaultGpio);
        }
        QCOMPARE(wires, (QStringList{u"SDA / SS=21"_s, u"SCK=14"_s, u"MOSI=2"_s, u"MISO=3"_s}));
        QVERIFY2(hw::readerSetting(es, reader, hw::BusSpi, 0, pins).endsWith(u",spi,ss=21,rst=-1"_s),
                 qPrintable(reader));
    }
    for (const QString &reader : {u"pn5180"_s, u"pn7160"_s, u"pn7150"_s})
        QVERIFY2(hw::readerPins(es, reader, hw::BusSpi).isEmpty(), qPrintable(reader));
    // IRQ on the pin SPI only reads
    const QList<hw::PinRole> nci = hw::readerPins(es, u"pn7160"_s, hw::BusI2c);
    QCOMPARE(nci.size(), 4);
    QCOMPARE(nci.at(2).defaultGpio, 3);
    QCOMPARE(nci.at(3).defaultGpio, 2);
    const QList<hw::PinRole> pn532 = hw::readerPins(es, u"pn532"_s, hw::BusI2c);
    QCOMPARE(pn532.size(), 2);
    QCOMPARE(pn532.at(0).defaultGpio, 16);
    QVERIFY(pn532.at(0).fixed);
    QCOMPARE(pn532.at(1).defaultGpio, 15);
    QVERIFY(pn532.at(1).fixed);
    QCOMPARE(hw::readerSetting(es, u"pn532"_s, hw::BusI2c, 0x24, {}), u"pn532,i2c,addr=36"_s);
    QVERIFY(hw::readerSetting(es, u"pn5180"_s, hw::BusSpi, 0, {}).isEmpty());
    QCOMPARE(hw::pinLabel(es, 16), u"IIC_SDA"_s);
    QList<int> header;
    for (const hw::BoardPin &p : hw::boardPins(es))
        header << p.gpio;
    std::sort(header.begin(), header.end());
    QCOMPARE(header, (QList<int>{2, 3, 14, 15, 16, 21}));
    QCOMPARE(hw::boardInfo(es).flags, hw::DisplayBoard | hw::BoardImage);
    QCOMPARE(hw::boardInfo(u"esp32s3"_s).flags, 0);
}

void TestFirmwareFlasher::toolheadPinsMatchFirmware()
{
    // firmware.cmake: id FQBN+OMNISPOOL_BOARD_<name>
    QFile cmake(QStringLiteral(OMNISPOOL_FIRMWARE_CMAKE));
    QVERIFY(cmake.open(QIODevice::ReadOnly));
    static const QRegularExpression target(uR"(^\s*(\w+) \S+\+(OMNISPOOL_BOARD_\w+)\)?\s*$)"_s,
                                           QRegularExpression::MultilineOption);
    QHash<QString, QString> boards;
    for (const QRegularExpressionMatch &m : target.globalMatch(QString::fromUtf8(cmake.readAll())))
        boards.insert(m.captured(1), m.captured(2));
    QCOMPARE(boards.size(), 17); // toolhead and display boards
    QFile cmakeAgain(QStringLiteral(OMNISPOOL_FIRMWARE_CMAKE));
    QVERIFY(cmakeAgain.open(QIODevice::ReadOnly));
    static const QRegularExpression displaySet(uR"(set\(_fw_display_ids ([^)]*)\))"_s);
    const QStringList displayIds = displaySet.match(QString::fromUtf8(cmakeAgain.readAll()))
                                       .captured(1).split(u' ', Qt::SkipEmptyParts);
    QCOMPARE(displayIds, QStringList{u"esp32s3_lcdwiki_es3c40p"_s});
    QFile ino(QStringLiteral(OMNISPOOL_FIRMWARE_INO));
    QVERIFY(ino.open(QIODevice::ReadOnly));
    const QString src = QString::fromUtf8(ino.readAll());
    static const QRegularExpression define(uR"(#define (\w+) +(-?\d+))"_s);
    for (auto it = boards.cbegin(); it != boards.cend(); ++it) {
        const QString id = it.key();
        QVERIFY2(FirmwareFlasher::canFlash(id), qPrintable(id));
        QVERIFY2(std::any_of(hw::mcus().cbegin(), hw::mcus().cend(),
                             [&id](const hw::Mcu &m) { return m.id == id && m.supported; }),
                 qPrintable(id));
        // Block up to the next board or platform
        const QRegularExpression head(u"#(?:if|elif) [^\n]*defined\\(%1\\)[^\n]*\n"_s.arg(it.value()));
        const QRegularExpressionMatch h = head.match(src);
        QVERIFY2(h.hasMatch(), qPrintable(it.value()));
        const int end = src.indexOf(u"\n#elif defined"_s, h.capturedEnd());
        const QString block = src.mid(h.capturedEnd(), end - h.capturedEnd());
        QHash<QString, int> v;
        for (const QRegularExpressionMatch &m : define.globalMatch(block))
            v.insert(m.captured(1), m.captured(2).toInt());
        const bool noSpi = block.contains(u"#define OMNI_NO_SPI"_s);
        const QList<hw::PinRole> spi = hw::readerPins(id, u"rc522"_s, hw::BusSpi);
        QCOMPARE(spi.isEmpty(), noSpi);
        if (!noSpi) {
            const bool rst = v.value(u"RST_PIN"_s) >= 0;
            QCOMPARE(spi.size(), rst ? 5 : 4);
            QCOMPARE(spi.at(0).defaultGpio, v.value(u"SS_PIN"_s));
            if (rst)
                QCOMPARE(spi.at(1).defaultGpio, v.value(u"RST_PIN"_s));
            QCOMPARE(spi.at(rst + 1).defaultGpio, v.value(u"OMNI_SCK"_s));
            QCOMPARE(spi.at(rst + 2).defaultGpio, v.value(u"OMNI_MOSI"_s));
            QCOMPARE(spi.at(rst + 3).defaultGpio, v.value(u"OMNI_MISO"_s));
        }
        const QList<hw::PinRole> i2c = hw::readerPins(id, u"rfid2"_s, hw::BusI2c);
        QCOMPARE(i2c.size(), 2);
        QCOMPARE(i2c.at(0).defaultGpio, v.value(u"OMNI_SDA"_s));
        QCOMPARE(i2c.at(1).defaultGpio, v.value(u"OMNI_SCL"_s));
        // Board ID sent as "board": the image ID
        static const QRegularExpression boardId(uR"re(#define OMNI_BOARD "([^"]*)")re"_s);
        const QRegularExpressionMatch b = boardId.match(block);
        if (b.hasMatch())
            QCOMPARE(b.captured(1), id);
        QCOMPARE(b.hasMatch(), bool(hw::boardInfo(id).flags & hw::BoardImage));
        // Free pins: the header without the I2C pair
        static const QRegularExpression freePins(uR"(#define OMNI_PINS \{([^}]*)\})"_s);
        const QRegularExpressionMatch f = freePins.match(block);
        if (f.hasMatch()) {
            QList<int> listed, header;
            for (const QString &n : f.captured(1).split(u',', Qt::SkipEmptyParts))
                listed << n.trimmed().toInt();
            for (const hw::BoardPin &p : hw::boardPins(id)) {
                if (p.gpio != i2c.at(0).defaultGpio && p.gpio != i2c.at(1).defaultGpio)
                    header << p.gpio;
            }
            std::sort(listed.begin(), listed.end());
            std::sort(header.begin(), header.end());
            QCOMPARE(listed, header);
        }
        // Display boards share I2C with touch
        QCOMPARE(block.contains(u"#define OMNI_SHARED_WIRE"_s), bool(hw::boardInfo(id).flags & hw::DisplayBoard));
        // Display boards get LVGL from firmware.cmake
        QCOMPARE(block.contains(u"#define OMNI_DISPLAY"_s), displayIds.contains(id));
        QCOMPARE(block.contains(u"#define OMNI_I2C_TAKEN"_s), bool(hw::boardInfo(id).flags & hw::DisplayBoard));
    }
}

void TestFirmwareFlasher::needsDtr()
{
    QVERIFY(hw::needsDtr(0x239a, 0x801b));
    QVERIFY(hw::needsDtr(0x2886, 0x8044));
    QVERIFY(hw::needsDtr(0x2341, 0x8057));
    // Leonardo, Uno R4 Minima, Due Native port
    for (int pid : {0x8036, 0x0069, 0x003e})
        QVERIFY2(hw::needsDtr(0x2341, quint16(pid)), qPrintable(QString::number(pid, 16)));
    // Their boot loaders and boards with a bridge
    for (int pid : {0x0036, 0x0369, 0x1002, 0x0058})
        QVERIFY2(!hw::needsDtr(0x2341, quint16(pid)), qPrintable(QString::number(pid, 16)));
    QVERIFY(!hw::needsDtr(0x1a86, 0x8036));
    // Due Programming Port: 16U2 resets on DTR
    QVERIFY(!hw::needsDtr(0x2341, 0x003d));
    // Boot loaders, bridges, other boards
    QVERIFY(!hw::needsDtr(0x239a, 0x001b));
    QVERIFY(!hw::needsDtr(0x1a86, 0x7523));
    QVERIFY(!hw::needsDtr(0x2341, 0x0043));
    QVERIFY(!hw::needsDtr(0, 0));
}

void TestFirmwareFlasher::startToolDfu()
{
    qputenv("OMNISPOOL_DFU_UTIL", FAKE_ESPTOOL);
    FirmwareFlasher flasher;
    flasher.setPortTimeout(300);
    QSignalSpy finished(&flasher, &FirmwareFlasher::finished);
    QSignalSpy running(&flasher, &FirmwareFlasher::runningChanged);
    QSignalSpy lines(&flasher, &FirmwareFlasher::outputLine);
    QSignalSpy steps(&flasher, &FirmwareFlasher::step);
    const QString program = FirmwareFlasher::findTool(FirmwareFlasher::Tool::DfuUtil);
    QVERIFY(flasher.startTool(u"stm32f411_blackpill"_s, QString(), u"fw.bin"_s, program));
    QVERIFY(flasher.isRunning());
    QVERIFY(!flasher.startTool(u"stm32f411_blackpill"_s, QString(), u"fw.bin"_s, program));
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 5000);
    QCOMPARE(finished.at(0).at(0).toBool(), true);
    QVERIFY(!flasher.isRunning());
    QCOMPARE(writtenArguments(),
             FirmwareFlasher::arguments(u"stm32f411_blackpill"_s, QString(), u"fw.bin"_s));
    // One running phase, no sketch port in the test
    QCOMPARE(running.count(), 2);
    QCOMPARE(running.at(0).at(0).toBool(), true);
    QCOMPARE(running.at(1).at(0).toBool(), false);
    QCOMPARE(steps.last().at(0).toString(), u"Wait for the chip to reconnect"_s);
    QVERIFY(lines.last().at(0).toString().contains(u"did not come back"_s));
    QVERIFY(flasher.reconnectPort().isEmpty());
    // Tool fails: no wait for the port
    qputenv("FAKE_ESPTOOL_MODE", "plain");
    QVERIFY(flasher.startTool(u"stm32f401_blackpill"_s, QString(), u"fw.bin"_s, program));
    QTRY_COMPARE(finished.count(), 2);
    QCOMPARE(finished.at(1).at(0).toBool(), false);
    QCOMPARE(finished.at(1).at(1).toString(), u"Something else went wrong"_s);
    QCOMPARE(running.count(), 4);
}

void TestFirmwareFlasher::startToolTouch()
{
    FirmwareFlasher flasher;
    flasher.setPortTimeout(300);
    QSignalSpy finished(&flasher, &FirmwareFlasher::finished);
    QSignalSpy running(&flasher, &FirmwareFlasher::runningChanged);
    // Port missing: the reset fails, nothing runs
    QVERIFY(flasher.startTool(u"samd21_mkrwifi1010"_s, u"/dev/OMNISPOOL_NO_PORT"_s, u"fw.bin"_s,
                              QString::fromUtf8(FAKE_ESPTOOL)));
    QTRY_COMPARE(finished.count(), 1);
    QCOMPARE(finished.at(0).at(0).toBool(), false);
    QVERIFY2(finished.at(0).at(1).toString().contains(u"boot loader reset"_s),
             qPrintable(finished.at(0).at(1).toString()));
    QVERIFY(writtenArguments().isEmpty());
    QCOMPARE(running.count(), 2);
#ifdef Q_OS_LINUX
    // A pseudo terminal takes the 1200-baud reset
    const int master = ::posix_openpt(O_RDWR | O_NOCTTY);
    QVERIFY(master >= 0);
    QVERIFY(::grantpt(master) == 0 && ::unlockpt(master) == 0);
    const QString pty = QString::fromLocal8Bit(::ptsname(master));
    // MKR: no boot loader port appears
    QVERIFY(flasher.startTool(u"samd21_mkrwifi1010"_s, pty, u"fw.bin"_s,
                              QString::fromUtf8(FAKE_ESPTOOL)));
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 2, 5000);
    QCOMPARE(finished.at(1).at(0).toBool(), false);
    QVERIFY(finished.at(1).at(1).toString().contains(u"did not appear"_s));
    QVERIFY(writtenArguments().isEmpty());
    // Due: same port after the reset, no wait afterwards
    QVERIFY(flasher.startTool(u"sam3x8e"_s, pty, u"fw.bin"_s, QString::fromUtf8(FAKE_ESPTOOL)));
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 3, 5000);
    QCOMPARE(finished.at(2).at(0).toBool(), true);
    QCOMPARE(writtenArguments(), FirmwareFlasher::arguments(u"sam3x8e"_s, pty, u"fw.bin"_s));
    QVERIFY(flasher.reconnectPort().isEmpty());
    ::close(master);
#endif
}

void TestFirmwareFlasher::startToolRejectsInvalid()
{
    FirmwareFlasher flasher;
    const QString program = QString::fromUtf8(FAKE_ESPTOOL);
    // Touch boards need a port; all need file and program
    QVERIFY(!flasher.startTool(u"sam3x8e"_s, QString(), u"fw.bin"_s, program));
    QVERIFY(!flasher.startTool(u"samd21_nano33iot"_s, QString(), u"fw.bin"_s, program));
    QVERIFY(!flasher.startTool(u"stm32f411_blackpill"_s, QString(), QString(), program));
    QVERIFY(!flasher.startTool(u"stm32f411_blackpill"_s, QString(), u"fw.bin"_s, QString()));
    QVERIFY(!flasher.startTool(u"bogus"_s, u"COM3"_s, u"fw.bin"_s, program));
    QVERIFY(!flasher.isRunning());
    // Other boards: arguments and fallback as before
    QSignalSpy finished(&flasher, &FirmwareFlasher::finished);
    qputenv("FAKE_ESPTOOL_MODE", "fail-115200");
    QVERIFY(flasher.startTool(u"avr"_s, u"/dev/OMNISPOOL_NO_PORT"_s, u"fw.hex"_s, program));
    QTRY_COMPARE(finished.count(), 1);
    QCOMPARE(finished.at(0).at(0).toBool(), true);
    QCOMPARE(writtenArguments(),
             FirmwareFlasher::fallbackArguments(u"avr"_s, FirmwareFlasher::portLocation(
                                                    u"/dev/OMNISPOOL_NO_PORT"_s),
                                                u"fw.hex"_s, program));
}

void TestFirmwareFlasher::usablePort_data()
{
    QTest::addColumn<QString>("mcu");
    QTest::addColumn<int>("vid");
    QTest::addColumn<int>("pid");
    QTest::addColumn<bool>("usable");
    const auto row = [](const char *name, const char *mcu, int vid, int pid, bool usable) {
        QTest::newRow(name) << QString::fromLatin1(mcu) << vid << pid << usable;
    };
    row("Pico", "rp2040", 0x2e8a, 0x000a, true);
    row("Pico 2", "rp2350", 0x2e8a, 0x000f, true);
    row("RP2040 toolhead board", "rp2040_mks_thr", 0x2e8a, 0xf00a, true);
    row("Pico, CH340 on the port", "rp2040", 0x1a86, 0x7523, false);
    row("Pico, no USB ID", "rp2040", 0, 0, false);
    row("Pico, STM32 on the port", "rp2040", 0x0483, 0x5740, false);
    row("Feather M0", "samd21_feather_m0", 0x239a, 0x801b, true);
    row("Feather M0, boot loader port", "samd21_feather_m0", 0x239a, 0x001b, false);
    row("Feather M0, Feather M4 on the port", "samd21_feather_m0", 0x239a, 0x8022, false);
    row("XIAO nRF52840", "nrf52840_xiao", 0x2886, 0x8044, true);
    row("Uno R4 Minima", "ra4m1", 0x2341, 0x0069, true);
    row("Uno R4 Minima, Mega on the port", "ra4m1", 0x2341, 0x0042, false);
    // DFU by buttons: no port then
    row("Black Pill", "stm32f411_blackpill", 0x0483, 0x5740, false);
    row("STM32 toolhead board", "stm32g0b1_btt_sb2209", 0x0483, 0x5740, false);
    // The tool needs the port: never dropped
    row("ESP8266", "esp8266_d1mini", 0x1a86, 0x7523, true);
    row("Due", "sam3x8e", 0x2341, 0x003d, true);
    row("Uno, unknown adapter", "avr", 0, 0, true);
}

void TestFirmwareFlasher::usablePort()
{
    QFETCH(QString, mcu);
    QFETCH(int, vid);
    QFETCH(int, pid);
    QFETCH(bool, usable);
    FirmwareFlasher::setPortSource([=] {
        return QList<FirmwareFlasher::Port>{{u"other"_s, u"/dev/other"_s, 0x2e8a, 0x000a, u"X"_s},
                                            {u"p1"_s, u"/dev/p1"_s, quint16(vid), quint16(pid), u"S"_s}};
    });
    for (const QString &port : {u"p1"_s, u"/dev/p1"_s})
        QCOMPARE(FirmwareFlasher::usablePort(mcu, port), usable ? port : QString());
    QCOMPARE(FirmwareFlasher::usablePort(mcu, QString()), QString());
    // Unplugged meanwhile
    QCOMPARE(FirmwareFlasher::usablePort(mcu, u"p2"_s),
             FirmwareFlasher::needsPort(mcu) ? u"p2"_s : QString());
#ifdef Q_OS_UNIX
    // Link such as /dev/serial/by-id
    const QString link = m_dir.filePath(u"by-id"_s);
    const QString file = QFileInfo(m_dir.path()).canonicalFilePath() + u"/device"_s;
    QFile device(file);
    QVERIFY(device.open(QIODevice::WriteOnly));
    QVERIFY(QFile::link(file, link));
    FirmwareFlasher::setPortSource([=] {
        return QList<FirmwareFlasher::Port>{{u"p1"_s, file, quint16(vid), quint16(pid), u"S"_s}};
    });
    QCOMPARE(FirmwareFlasher::usablePort(mcu, link), usable ? link : QString());
#endif
}

#ifdef Q_OS_LINUX
// Pseudo terminal; notices open and close
struct FakePort
{
    FakePort()
        : master(::posix_openpt(O_RDWR | O_NOCTTY))
    {
        if (master >= 0 && ::grantpt(master) == 0 && ::unlockpt(master) == 0)
            name = QString::fromLocal8Bit(::ptsname(master));
    }
    ~FakePort() { ::close(master); }
    bool touched() const
    {
        pollfd p{master, POLLIN, 0};
        return ::poll(&p, 1, 0) > 0 && (p.revents & POLLHUP);
    }
    int master;
    QString name;
};
#endif

// Another Pico waits in its boot loader
void TestFirmwareFlasher::flashUf2OnlyOwnDrive()
{
#ifdef Q_OS_LINUX
    const FakePort reader;
    QVERIFY(!reader.name.isEmpty() && !reader.touched());
    const FirmwareFlasher::Port port{reader.name, reader.name, 0x2e8a, 0x000a, u"E6"_s};
    bool running = true;
    FirmwareFlasher::setPortSource([&] {
        return running ? QList<FirmwareFlasher::Port>{port} : QList<FirmwareFlasher::Port>{};
    });
    const QString other = makeDrive(u"other"_s, "RPI-RP2");
    qputenv("OMNISPOOL_UF2_DRIVES", other.toUtf8());
    FirmwareFlasher flasher;
    flasher.setUf2Timeout(400);
    QSignalSpy finished(&flasher, &FirmwareFlasher::finished);
    QSignalSpy lines(&flasher, &FirmwareFlasher::outputLine);
    QSignalSpy steps(&flasher, &FirmwareFlasher::step);
    // Only the foreign drive: nothing is written
    const QString image = writeImage(uf2Block(0xe48bff56u));
    QVERIFY(flasher.startUf2(u"rp2040"_s, reader.name, image));
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 5000);
    QCOMPARE(finished.at(0).at(0).toBool(), false);
    QVERIFY(reader.touched());
    QCOMPARE(steps.at(0).at(0).toString(), u"Restart the controller into its boot loader"_s);
    QVERIFY(lines.at(0).at(0).toString().contains(u"belongs to another board"_s));
    QVERIFY(!QFile::exists(QDir(other).filePath(u"OmniSpool.uf2"_s)));

    // The reader's own drive appears after the reset
    flasher.setUf2Timeout(5000);
    QVERIFY(flasher.startUf2(u"rp2040"_s, reader.name, image));
    QTest::qWait(300);
    QVERIFY(flasher.isRunning());
    running = false;
    const QString own = makeDrive(u"own"_s, "RPI-RP2");
    qputenv("OMNISPOOL_UF2_DRIVES", (other + QDir::listSeparator() + own).toUtf8());
    QTRY_VERIFY_WITH_TIMEOUT(QFile::exists(QDir(own).filePath(u"OmniSpool.uf2"_s)), 5000);
    QTest::qWait(300);
    QCOMPARE(finished.count(), 1); // waits for the port
    running = true;
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 2, 5000);
    QCOMPARE(finished.at(1).at(0).toBool(), true);
    QCOMPARE(flasher.reconnectPort(), reader.name);
    QVERIFY(!QFile::exists(QDir(other).filePath(u"OmniSpool.uf2"_s)));
#endif
}

// Another device on the port: left alone
void TestFirmwareFlasher::flashUf2LeavesOtherPort()
{
#ifdef Q_OS_LINUX
    const FakePort device;
    const FirmwareFlasher::Port port{device.name, device.name, 0x0483, 0x5740, u"S1"_s};
    FirmwareFlasher::setPortSource([=] { return QList<FirmwareFlasher::Port>{port}; });
    const QString drive = makeDrive(u"d2040"_s, "RPI-RP2");
    qputenv("OMNISPOOL_UF2_DRIVES", drive.toUtf8());
    FirmwareFlasher flasher;
    flasher.setUf2Timeout(300);
    QSignalSpy finished(&flasher, &FirmwareFlasher::finished);
    QVERIFY(flasher.startUf2(u"rp2040"_s, device.name, writeImage(uf2Block(0xe48bff56u))));
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 5000);
    QCOMPARE(finished.at(0).at(0).toBool(), true);
    QVERIFY(QFile::exists(QDir(drive).filePath(u"OmniSpool.uf2"_s)));
    QVERIFY(!device.touched());
    QVERIFY(flasher.reconnectPort().isEmpty());
#endif
}

void TestFirmwareFlasher::flashUf2SeveralDrives()
{
    const QString a = makeDrive(u"a"_s, "RPI-RP2");
    const QString b = makeDrive(u"b"_s, "RPI-RP2");
    qputenv("OMNISPOOL_UF2_DRIVES", (a + QDir::listSeparator() + b).toUtf8());
    QCOMPARE(FirmwareFlasher::findUf2Drives(u"rp2040"_s), (QStringList{a, b}));
    FirmwareFlasher flasher;
    flasher.setUf2Timeout(300);
    QSignalSpy finished(&flasher, &FirmwareFlasher::finished);
    QVERIFY(flasher.startUf2(u"rp2040"_s, QString(), writeImage(uf2Block(0xe48bff56u))));
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 5000);
    QCOMPARE(finished.at(0).at(0).toBool(), false);
    const QString error = finished.at(0).at(1).toString();
    QVERIFY(error.startsWith(u"Several boot loader drives fit"_s));
    QVERIFY(error.contains(QDir::toNativeSeparators(a)) && error.contains(QDir::toNativeSeparators(b)));
    for (const QString &d : {a, b})
        QVERIFY(!QFile::exists(QDir(d).filePath(u"OmniSpool.uf2"_s)));
}

// Nobody mounts the reader's drive: udisks does
void TestFirmwareFlasher::flashUf2MountsDrive()
{
#ifdef Q_OS_LINUX
    const QDir bin(m_dir.filePath(u"bin"_s));
    QVERIFY(bin.mkpath(u"."_s));
    const auto restore = qScopeGuard([path = qgetenv("PATH")] { qputenv("PATH", path); });
    qputenv("PATH", QFile::encodeName(bin.path()));
    const auto program = [&bin](const QString &name, const QByteArray &script) {
        QFile f(bin.filePath(name));
        return f.open(QIODevice::WriteOnly) && f.write("#!/bin/sh\n" + script) > 0
               && f.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    };
    // Without lsblk, then with its raw output
    QVERIFY(FirmwareFlasher::unmountedUf2Drives(u"rp2040"_s).isEmpty());
    QVERIFY(program(u"lsblk"_s, "printf '/dev/sda  \\n/dev/sda1 RP2350 \\n/dev/sdb1 RPI-RP2 /mnt/a\\n"
                                "/dev/sdc1 DATA \\n/dev/sdd1 RPI-RP2 \\n/dev/sde1  /mnt/b\\n'\n"));
    QCOMPARE(FirmwareFlasher::unmountedUf2Drives(u"rp2040"_s), QStringList{u"/dev/sdd1"_s});
    QCOMPARE(FirmwareFlasher::unmountedUf2Drives(u"rp2040_mks_thr"_s), QStringList{u"/dev/sdd1"_s});
    QCOMPARE(FirmwareFlasher::unmountedUf2Drives(u"rp2350"_s), QStringList{u"/dev/sda1"_s});
    for (const QString &id : {u"samd21_xiao"_s, u"esp32"_s, QString()})
        QVERIFY(FirmwareFlasher::unmountedUf2Drives(id).isEmpty());

    const FakePort reader;
    QVERIFY(!reader.name.isEmpty());
    FirmwareFlasher::setPortSource([name = reader.name] {
        return QList<FirmwareFlasher::Port>{{name, name, 0x2e8a, 0x000a, u"E6"_s}};
    });
    const QString drive = makeDrive(u"own"_s, {}); // empty until mounted
    qputenv("OMNISPOOL_UF2_DRIVES", drive.toUtf8());
    const QString calls = m_dir.filePath(u"calls.txt"_s);
    const auto mounts = [&calls] {
        QFile f(calls);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    };
    const QByteArray log = "echo \"$@\" >> '" + QFile::encodeName(calls) + "'\n";
    const QByteArray call = "mount -b /dev/sdy1 --no-user-interaction\n";
    FirmwareFlasher flasher;
    QSignalSpy finished(&flasher, &FirmwareFlasher::finished);
    QSignalSpy lines(&flasher, &FirmwareFlasher::outputLine);
    // Another board was there before the reset
    QVERIFY(program(u"udisksctl"_s, log + "exit 1\n"));
    QVERIFY(program(u"lsblk"_s, "printf '/dev/sdx1 RPI-RP2 \\n'\n"));
    QVERIFY(flasher.startUf2(u"rp2040"_s, reader.name, writeImage(uf2Block(0xe48bff56u))));
    QTRY_VERIFY(!lines.isEmpty());
    QVERIFY(lines.at(0).at(0).toString().contains(u"/dev/sdx1 belongs to another board"_s));
    // Two new drives: the reader's is unknown
    QVERIFY(program(u"lsblk"_s, "printf '/dev/sdx1 RPI-RP2 \\n/dev/sdy1 RPI-RP2 \\n/dev/sdz1 RPI-RP2 \\n'\n"));
    QTest::qWait(2500);
    QCOMPARE(mounts(), QByteArray());
    // One new drive: refused once, then mounted
    QVERIFY(program(u"lsblk"_s, "printf '/dev/sdx1 RPI-RP2 \\n/dev/sdy1 RPI-RP2 \\n'\n"));
    QTRY_COMPARE_WITH_TIMEOUT(mounts(), call, 5000);
    QVERIFY(program(u"udisksctl"_s, log + "printf 'Board-ID: RPI-RP2\\r\\n' > '" + QFile::encodeName(drive)
                                        + "/INFO_UF2.TXT'\n"));
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 5000);
    QVERIFY2(finished.at(0).at(0).toBool(), qPrintable(finished.at(0).at(1).toString()));
    QCOMPARE(mounts(), call + call);
    const QString written = QDir(drive).filePath(u"OmniSpool.uf2"_s);
    QVERIFY(QFile::exists(written));
    // The desktop mounts the other board's drive meanwhile
    QVERIFY(QFile::remove(written));
    QVERIFY(QFile::rename(QDir(drive).filePath(u"INFO_UF2.TXT"_s), m_dir.filePath(u"info.txt"_s)));
    QVERIFY(program(u"lsblk"_s, "printf '" + QStorageInfo(drive).device() + " RPI-RP2 \\n'\n"));
    lines.clear();
    flasher.setUf2Timeout(1000);
    QVERIFY(flasher.startUf2(u"rp2040"_s, reader.name, writeImage(uf2Block(0xe48bff56u))));
    QTRY_VERIFY(!lines.isEmpty());
    QVERIFY(lines.at(0).at(0).toString().contains(u"belongs to another board"_s));
    QVERIFY(QFile::copy(m_dir.filePath(u"info.txt"_s), QDir(drive).filePath(u"INFO_UF2.TXT"_s)));
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 2, 5000);
    QVERIFY(!finished.at(1).at(0).toBool());
    QVERIFY(!QFile::exists(written));
#endif
}

// Same board already connected: not the flashed one
void TestFirmwareFlasher::dfuReconnectsToNewPort()
{
    qputenv("OMNISPOOL_DFU_UTIL", FAKE_ESPTOOL);
    const FirmwareFlasher::Port old{u"p1"_s, u"/dev/p1"_s, 0x0483, 0x5740, u"S1"_s};
    const FirmwareFlasher::Port fresh{u"p2"_s, u"/dev/p2"_s, 0x0483, 0x5740, u"S2"_s};
    QList<FirmwareFlasher::Port> list{old};
    FirmwareFlasher::setPortSource([&list] { return list; });
    FirmwareFlasher flasher;
    flasher.setPortTimeout(300);
    QSignalSpy finished(&flasher, &FirmwareFlasher::finished);
    const QString program = FirmwareFlasher::findTool(FirmwareFlasher::Tool::DfuUtil);
    QVERIFY(flasher.startTool(u"stm32f411_blackpill"_s, u"p1"_s, u"fw.bin"_s, program));
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 5000);
    QCOMPARE(finished.at(0).at(0).toBool(), true);
    QVERIFY(flasher.reconnectPort().isEmpty());
    flasher.setPortTimeout(5000);
    QVERIFY(flasher.startTool(u"stm32f411_blackpill"_s, u"p1"_s, u"fw.bin"_s, program));
    QTest::qWait(500);
    list = {old, fresh};
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 2, 5000);
    QCOMPARE(flasher.reconnectPort(), u"p2"_s);
}

// Leonardo: boot loader with another USB ID
void TestFirmwareFlasher::leonardoBootLoaderPort()
{
#ifdef Q_OS_LINUX
    const FakePort board;
    using Ports = QList<FirmwareFlasher::Port>;
    const FirmwareFlasher::Port other{u"p9"_s, u"/dev/p9"_s, 0x2341, 0x8036, u"X"_s};
    const FirmwareFlasher::Port sketch{board.name, board.name, 0x2341, 0x8036, {}};
    const FirmwareFlasher::Port boot{board.name, board.name, 0x2341, 0x0036, {}};
    Ports list{other, sketch};
    FirmwareFlasher::setPortSource([&list] { return list; });
    FirmwareFlasher flasher;
    flasher.setPortTimeout(5000);
    QSignalSpy finished(&flasher, &FirmwareFlasher::finished);
    QSignalSpy lines(&flasher, &FirmwareFlasher::outputLine);
    const QString program = QString::fromUtf8(FAKE_ESPTOOL);
    QVERIFY(flasher.startTool(u"atmega32u4"_s, board.name, u"fw.hex"_s, program));
    QVERIFY(board.touched());
    QTest::qWait(500);
    QVERIFY(writtenArguments().isEmpty()); // still the sketch
    list = {other};
    QTest::qWait(300);
    list = {other, boot};
    QTest::qWait(500);
    list = {other}; // appears, vanishes, stays
    QTest::qWait(300);
    QVERIFY(writtenArguments().isEmpty());
    list = {other, boot};
    QTRY_VERIFY_WITH_TIMEOUT(!writtenArguments().isEmpty(), 4000);
    QCOMPARE(writtenArguments(),
             FirmwareFlasher::arguments(u"atmega32u4"_s, board.name, u"fw.hex"_s, program));
    QVERIFY(lines.at(0).at(0).toString().contains(board.name));
    QTest::qWait(500);
    QCOMPARE(finished.count(), 0); // waits for the sketch
    list = {other, sketch};
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 3000);
    QCOMPARE(finished.at(0).at(0).toBool(), true);
    QCOMPARE(flasher.reconnectPort(), board.name);

    // Nothing new: the chosen port
    QFile::remove(m_dir.filePath(u"args.txt"_s));
    flasher.setPortTimeout(400);
    QVERIFY(flasher.startTool(u"atmega32u4"_s, board.name, u"fw.hex"_s, program));
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 2, 5000);
    QVERIFY(!writtenArguments().isEmpty());
    QVERIFY(flasher.reconnectPort().isEmpty());

    // Nano Every: reset, then the same port
    const FakePort every;
    QVERIFY(flasher.startTool(u"atmega4809"_s, every.name, u"fw.hex"_s, program));
    QVERIFY(every.touched());
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 3, 5000);
    QCOMPARE(writtenArguments(),
             FirmwareFlasher::arguments(u"atmega4809"_s, every.name, u"fw.hex"_s, program));
#endif
}

void TestFirmwareFlasher::updateIgnoresForeignPort()
{
    const QString drive = makeDrive(u"d2040"_s, "RPI-RP2");
    qputenv("OMNISPOOL_UF2_DRIVES", drive.toUtf8());
    const FirmwareFlasher::Port foreign{u"p1"_s, u"/dev/p1"_s, 0x1a86, 0x7523, {}};
    FirmwareFlasher::setPortSource([=] { return QList<FirmwareFlasher::Port>{foreign}; });
    ReaderConnection connection;
    FirmwareUpdate update(&connection, nullptr);
    update.flasher()->setUf2Timeout(300);
    QStringList log;
    connect(&update, &FirmwareUpdate::logMessage, this, [&log](const QString &t) { log << t; });
    QSignalSpy finished(&update, &FirmwareUpdate::finished);
    const QString image = writeImage(uf2Block(0xe48bff56u));
    update.setVerbose(true); // command line
    QVERIFY(update.start({u"rp2040"_s, u"Pico"_s, u"p1"_s, {image, 30, 15}, true}));
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 5000);
    QCOMPARE(finished.at(0).at(0).toBool(), true);
    QCOMPARE(log.first(), u"p1 is not used to flash the Pico."_s);
    QCOMPARE(log.last(), u"Firmware written. Connect the reader to check its version."_s);
    QVERIFY(update.result().port.isEmpty());
    QCOMPARE(log.filter(QRegularExpression(u"^UF2: Boot loader drive: "_s)).size(), 1);
    QVERIFY(!update.result().reopened);
    QVERIFY(!connection.isOpen());
}

void TestFirmwareFlasher::shippedToolsAcceptArguments_data()
{
    QTest::addColumn<QString>("mcu");
    for (const char *mcu : {"sam3x8e", "samd21_mkrwifi1010", "samd21_nano33iot", "ra4m1_wifi", "avr",
                            "atmega2560", "atmega32u4", "atmega4809", "ra4m1", "stm32f411_blackpill",
                            "esp8266_d1mini", "esp32s3", "esp32s3_lcdwiki_es3c40p"})
        QTest::newRow(mcu) << QString::fromLatin1(mcu);
}

// The real tools, without a board
void TestFirmwareFlasher::shippedToolsAcceptArguments()
{
    QFETCH(QString, mcu);
    const QString name = FirmwareFlasher::toolName(FirmwareFlasher::tool(mcu));
    // Tests run in a folder below the program
    QString program = QDir(QStringLiteral(OMNISPOOL_QM_DIR)).filePath(name + u'/' + name);
#ifdef Q_OS_WIN
    program += u".exe"_s;
#endif
    if (!QFileInfo(program).isExecutable())
        QSKIP("Tool not shipped with this build");
    const QString file = m_dir.filePath(u"fw.hex"_s);
    QFile f(file);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(":00000001FF\n");
    f.close();
    QProcess p;
    p.setProcessChannelMode(QProcess::MergedChannels);
    QStringList args = FirmwareFlasher::arguments(mcu, u"/dev/OMNISPOOL_NO_PORT"_s, file, program);
    const bool dfu = FirmwareFlasher::tool(mcu) == FirmwareFlasher::Tool::DfuUtil;
    if (dfu) // never a DFU device that is really there
        args << u"-S"_s << u"OMNISPOOL_NO_BOARD"_s;
    p.start(program, args);
    QVERIFY(p.waitForFinished(30000));
    const QString output = QString::fromUtf8(p.readAll());
    // Fails at the board, not the options
    QVERIFY2(p.exitCode() != 0, qPrintable(output));
    const QString expected = dfu                         ? u"No DFU capable USB device"_s
                             : mcu == u"ra4m1_wifi"_s ? u"Failed to open port at 1200bps"_s
                                                      : u"OMNISPOOL_NO_PORT"_s;
    QVERIFY2(output.contains(expected), qPrintable(output));
    for (const QString &bad : {u"extra arguments"_s, u"--help"_s, u"invalid option"_s, u"Usage"_s})
        QVERIFY2(!output.contains(bad, Qt::CaseInsensitive), qPrintable(output));
}

void TestFirmwareFlasher::questionShowsPreparation()
{
    FirmwareUpdate::Request r{u"esp32"_s, u"ESP32"_s, u"COM3"_s, {u"fw.bin"_s, 23, 10}};
    QString q = FirmwareUpdate::question(r);
    QVERIFY(q.startsWith(u"Write the OmniSpool firmware v23 to the ESP32 on COM3?"_s));
    QVERIFY(q.endsWith(u"The firmware on the controller is replaced."_s));
    QVERIFY(!q.contains(u"file manager"_s)); // no boot drive
    QVERIFY(FirmwareUpdate::driveNote(u"esp32"_s).isEmpty());
    // Pico: its own text and the drive note
    r = {u"rp2040"_s, u"RP2040"_s, QString(), {u"fw.uf2"_s, 23, 10}};
    QVERIFY(FirmwareUpdate::question(r).contains(u"Hold BOOTSEL"_s));
    QVERIFY(!FirmwareUpdate::question(r).contains(u"EN or RST"_s));
    QVERIFY(FirmwareUpdate::question(r).endsWith(FirmwareUpdate::driveNote(u"rp2040"_s)));
    QVERIFY(FirmwareUpdate::driveNote(u"rp2040"_s).contains(u"file manager"_s));
    // A port is used: the question names it
    r.port = u"COM7"_s;
    QVERIFY(FirmwareUpdate::question(r).startsWith(
        u"Write the OmniSpool firmware v23 to the RP2040 on COM7?"_s));
    r = {u"nrf52840_xiao"_s, u"nRF52840"_s, u"COM7"_s, {u"fw.hex"_s, 23, 10}};
    QVERIFY(FirmwareUpdate::question(r).contains(u"nRF52840 on COM7?"_s));
    r = {u"nrf52840_xiao"_s, u"nRF52840"_s, QString(), {u"fw.hex"_s, 23, 10}};
    q = FirmwareUpdate::question(r);
    QVERIFY(q.contains(FirmwareUpdate::driveNote(u"nrf52840_xiao"_s)));
    QVERIFY(q.endsWith(FirmwareFlasher::preparation(u"nrf52840_xiao"_s)));
}

void TestFirmwareFlasher::resetReminderAfterFlash()
{
#ifdef Q_OS_LINUX
    // Pseudo terminal as the reader's port
    const int master = ::posix_openpt(O_RDWR | O_NOCTTY);
    QVERIFY(master >= 0);
    QVERIFY(::grantpt(master) == 0 && ::unlockpt(master) == 0);
    const QString pty = QString::fromLocal8Bit(::ptsname(master));
    const auto closeMaster = qScopeGuard([master] { ::close(master); });
    const QString reminder = u"press EN or RST once"_s;
    ReaderConnection connection;
    FirmwareUpdate update(&connection, nullptr);
    QStringList log;
    connect(&update, &FirmwareUpdate::logMessage, this, [&log](const QString &t) { log << t; });
    QSignalSpy finished(&update, &FirmwareUpdate::finished);
    // No start-up message: reminder after the greeting
    QVERIFY(update.start({u"esp32"_s, u"ESP32"_s, pty, {u"fw.bin"_s, 23, 10}, true}));
    QTRY_COMPARE(finished.count(), 1);
    QCOMPARE(finished.at(0).at(0).toBool(), true);
    QVERIFY(update.result().reopened);
    QVERIFY(!log.join(u'\n').contains(reminder));
    QTRY_VERIFY_WITH_TIMEOUT(log.join(u'\n').contains(reminder), 8000);
    // Reader reports: no reminder
    connection.close();
    log.clear();
    QVERIFY(update.start({u"esp32"_s, u"ESP32"_s, pty, {u"fw.bin"_s, 23, 10}, true}));
    QTRY_COMPARE(finished.count(), 2);
    const QByteArray ready = R"({"status":"ready","device":"OmniSpool-ESP32","fw":23,"proto":10,"mcu":"ESP32"})" "\n";
    QCOMPARE(::write(master, ready.constData(), size_t(ready.size())), ssize_t(ready.size()));
    QTRY_VERIFY(log.join(u'\n').contains(u"OK: the reader runs the new firmware v23."_s));
    QTest::qWait(ReaderConnection::GreetingDelayMs + ReaderConnection::GreetingTimeoutMs + 1000);
    QVERIFY(!log.join(u'\n').contains(reminder));
    connection.close();
#else
    QSKIP("Needs a pseudo terminal");
#endif
}

// Another board later: not the flashed one
void TestFirmwareFlasher::checkEndsWithConnection()
{
#ifdef Q_OS_LINUX
    const int master = ::posix_openpt(O_RDWR | O_NOCTTY);
    QVERIFY(master >= 0);
    QVERIFY(::grantpt(master) == 0 && ::unlockpt(master) == 0);
    const QString pty = QString::fromLocal8Bit(::ptsname(master));
    const auto closeMaster = qScopeGuard([master] { ::close(master); });
    ReaderConnection connection;
    FirmwareUpdate update(&connection, nullptr);
    QStringList log;
    connect(&update, &FirmwareUpdate::logMessage, this, [&log](const QString &t) { log << t; });
    QSignalSpy finished(&update, &FirmwareUpdate::finished);
    QVERIFY(update.start({u"esp32"_s, u"ESP32"_s, pty, {u"fw.bin"_s, 23, 10}, true}));
    QTRY_COMPARE(finished.count(), 1);
    QVERIFY(update.result().reopened);
    connection.close(); // the flashed board never reported
    QString error;
    QVERIFY2(connection.open(pty, &error), qPrintable(error));
    QSignalSpy ready(&connection, &ReaderConnection::readerReady);
    const QByteArray line = R"({"status":"ready","device":"Other","fw":30,"proto":16,"mcu":"ESP32"})" "\n";
    QCOMPARE(::write(master, line.constData(), size_t(line.size())), ssize_t(line.size()));
    QTRY_COMPARE(ready.count(), 1);
    QTest::qWait(50);
    QVERIFY2(!log.join(u'\n').contains(u"expected v23"_s), qPrintable(log.join(u'\n')));
    QVERIFY(!log.join(u'\n').contains(u"OK: the reader runs"_s));
    QCOMPARE(update.result().readerFw, -1);
    connection.close();
#else
    QSKIP("Needs a pseudo terminal");
#endif
}

// Flasher busy elsewhere: said why
void TestFirmwareFlasher::flasherBusyMessage()
{
    qputenv("OMNISPOOL_UF2_DRIVES", m_dir.filePath(u"none"_s).toUtf8());
    ReaderConnection connection;
    FirmwareUpdate update(&connection, nullptr);
    update.flasher()->setUf2Timeout(30000);
    QVERIFY(update.flasher()->startUf2(u"rp2040"_s, QString(), writeImage(uf2Block(0xe48bff56u))));
    QSignalSpy finished(&update, &FirmwareUpdate::finished);
    QVERIFY(update.start({u"esp32"_s, u"ESP32"_s, u"OMNISPOOL_TEST_NO_PORT"_s, {u"fw.bin"_s, 23, 10}, true}));
    QTRY_COMPARE(finished.count(), 1);
    QCOMPARE(finished.at(0).at(0).toBool(), false);
    QCOMPARE(update.result().code, u"busy"_s);
    QCOMPARE(update.result().message, u"The firmware is already being written."_s);
    update.flasher()->cancel();
}

// Protocol 19: "board" names the only fitting image
void TestFirmwareFlasher::mcuForReportedBoard()
{
    for (const QString &board : {u"esp32s3_unknown_board"_s, u"ESP32S3"_s, u"../x"_s, u" "_s}) {
        QVERIFY2(hw::mcuCandidates(u"ESP32-S3"_s, 0, 0, board).isEmpty(), qPrintable(board));
        QVERIFY(hw::mcuCandidates(u"ESP32-S3"_s, 0x1001, 0x303a, board).isEmpty());
        QCOMPARE(hw::boardImage(u"ESP32-S3"_s, board), QString());
    }
    // An image without maker board: chip not checked
    QCOMPARE(hw::mcuCandidates(u"ESP32-S3"_s, 0, 0, u"esp32s3"_s), QStringList{u"esp32s3"_s});
    QCOMPARE(hw::boardImage(u"ESP8266"_s, u"esp8266_d1mini"_s), u"esp8266_d1mini"_s);
    // ES3C40P: board wins, chip must fit
    const QString es = u"esp32s3_lcdwiki_es3c40p"_s;
    QCOMPARE(hw::mcuCandidates(u"ESP32-S3"_s, 0x1001, 0x303a, es), QStringList{es});
    QCOMPARE(hw::mcuCandidates(QString(), 0, 0, es), QStringList{es});
    QVERIFY(hw::mcuCandidates(u"ESP32"_s, 0, 0, es).isEmpty());
    QVERIFY(hw::mcuCandidates(u"ESP32-S3"_s, 0, 0, u"esp32s3_lcdwiki"_s).isEmpty());
    // A known board: only that one
    const QString sb = u"rp2040_mellow_sb2040_v3"_s;
    QCOMPARE(hw::mcuCandidates(u"RP2040"_s, 0, 0, sb), QStringList{sb});
    QCOMPARE(hw::mcuCandidates(u"rp2040"_s, 0xf00a, 0x2e8a, sb), QStringList{sb});
    QCOMPARE(hw::mcuCandidates(QString(), 0, 0, sb), QStringList{sb});
    QCOMPARE(hw::mcuCandidates(u"STM32G0B1"_s, 0, 0, u"stm32g0b1_btt_sb2209"_s),
             QStringList{u"stm32g0b1_btt_sb2209"_s});
    // Board and chip disagree: none
    QVERIFY(hw::mcuCandidates(u"ESP32-S3"_s, 0, 0, sb).isEmpty());
    QVERIFY(hw::mcuCandidates(u"ESP32-S3"_s, 0, 0, u"samd21_xiao"_s).isEmpty());
    QCOMPARE(hw::boardImage(u"STM32G431"_s, u"stm32g0b1_btt_sb2209"_s), QString());
    // Without a board: as before
    QCOMPARE(hw::mcuCandidates(u"ESP32-S3"_s, 0, 0, {}), QStringList{u"esp32s3"_s});
    QCOMPARE(hw::mcuCandidates(u"ESP32-S3"_s, 0x1001, 0x303a), QStringList{u"esp32s3"_s});
    QVERIFY(FirmwareFlasher::bundledFirmware(u"../x"_s).path.isEmpty());
}

// Shipped firmware against the reader's
void TestFirmwareFlasher::updateOffer_data()
{
    QTest::addColumn<QString>("fw"); // JSON value, empty: not sent
    QTest::addColumn<int>("proto");
    QTest::addColumn<int>("shippedProto"); // 0: nothing shipped
    QTest::addColumn<bool>("newer");
    QTest::addColumn<bool>("required");
    QTest::addColumn<bool>("missing");
    const int now = SP_PROTOCOL_VERSION;
    QTest::newRow("older") << u"33"_s << now << now << true << false << false;
    QTest::newRow("same") << u"34"_s << now << now << false << false << false;
    QTest::newRow("newer reader") << u"35"_s << now << now << false << false << false;
    QTest::newRow("old protocol") << u"33"_s << 15 << now << true << true << false;
    QTest::newRow("shipped old too") << u"33"_s << 15 << 15 << true << false << false;
    QTest::newRow("old, same version") << u"34"_s << 15 << now << false << false << false;
    QTest::newRow("old, none shipped") << u"33"_s << 15 << 0 << false << false << true;
    QTest::newRow("current, none shipped") << u"33"_s << now << 0 << false << false << false;
    // No version: maybe foreign firmware
    for (const QString &fw : {u""_s, u"0"_s, u"-1"_s, u"\"33\""_s, u"null"_s})
        QTest::newRow(qPrintable(u"no version: "_s + fw)) << fw << 15 << now << false << false << false;
}

void TestFirmwareFlasher::updateOffer()
{
    QFETCH(const QString, fw);
    QFETCH(const int, proto);
    QFETCH(const int, shippedProto);
    const QString d1 = u"esp8266_d1mini"_s;
    if (shippedProto > 0)
        writeFirmware(u"{\"mcu\":\"%1\",\"fw\":34,\"proto\":%2}"_s.arg(d1).arg(shippedProto).toUtf8(), true, d1);
    else
        QFile::remove(m_dir.filePath(u"OmniSpool-%1.json"_s.arg(d1)));
    QJsonObject message = QJsonDocument::fromJson(u"{\"mcu\":\"ESP8266\",\"proto\":%1%2}"_s.arg(proto)
                                                      .arg(fw.isEmpty() ? QString() : u",\"fw\":"_s + fw).toUtf8())
                              .object();
    QVERIFY(!message.isEmpty());
    const ReaderInfo info = ReaderInfo::fromMessage(message);
    const QStringList boards = FirmwareUpdate::boards(info, {});
    QCOMPARE(boards, QStringList{d1});
    const FirmwareUpdate::Offer offer = FirmwareUpdate::check(info, boards);
    QCOMPARE(offer.board, d1);
    QVERIFY(!offer.unsure);
    QCOMPARE(offer.shipped.fw, shippedProto > 0 ? 34 : 0);
    QTEST(offer.newer, "newer");
    QTEST(offer.required, "required");
    QTEST(offer.missing, "missing");
    if (offer.newer)
        QCOMPARE(FirmwareUpdate::offerText(info, offer),
                 u"Firmware update available: the reader runs v33, this program ships v34."_s);
}

void TestFirmwareFlasher::updateBoards()
{
    const auto info = [](const QByteArray &fields) {
        return ReaderInfo::fromMessage(QJsonDocument::fromJson("{\"fw\":1,\"proto\":15" + fields + "}").object());
    };
    const auto offer = [&](const QByteArray &fields, const QString &preferred = {}) {
        const ReaderInfo i = info(fields);
        return FirmwareUpdate::check(i, FirmwareUpdate::boards(i, {}), preferred);
    };
    // Several boards: the preferred one, if it fits
    const QByteArray g0 = R"(,"mcu":"STM32G0B1")";
    QVERIFY(FirmwareUpdate::boards(info(g0), {}).size() > 1);
    QCOMPARE(offer(g0, u"stm32g0b1_btt_sb2209"_s).board, u"stm32g0b1_btt_sb2209"_s);
    QVERIFY(offer(g0, u"stm32g0b1_btt_sb2209"_s).unsure);
    QVERIFY(offer(g0, u"esp8266_d1mini"_s).board.isEmpty());
    QVERIFY(offer(g0).board.isEmpty());
    // The USB ID counts for a device file, too
    FirmwareFlasher::setPortSource(
        [] { return QList<FirmwareFlasher::Port>{{u"ttyACM9"_s, u"/dev/ttyACM9"_s, 0x2341, 0x1002, {}}}; });
    const ReaderInfo r4 = info(R"(,"mcu":"RA4M1")");
    QCOMPARE(FirmwareUpdate::boards(r4, u"ttyACM9"_s), QStringList{u"ra4m1_wifi"_s});
    QCOMPARE(FirmwareUpdate::boards(r4, u"/dev/ttyACM9"_s), QStringList{u"ra4m1_wifi"_s});
    QCOMPARE(FirmwareUpdate::boards(r4, u"/dev/ttyACM8"_s), QStringList{u"ra4m1"_s});
    FirmwareFlasher::setPortSource({});
    // Not told: the preferred one; told wrong: none
    for (const QByteArray &fields : {QByteArray(), QByteArray(R"(,"mcu":5)")}) {
        QCOMPARE(offer(fields, u"esp8266_d1mini"_s).board, u"esp8266_d1mini"_s);
        QVERIFY(!offer(fields, u"esp8266_d1mini"_s).unsure);
        QVERIFY(offer(fields).board.isEmpty());
    }
    for (const QByteArray &fields : {QByteArray(R"(,"mcu":"")"), QByteArray(R"(,"mcu":"Z80")"),
                                     QByteArray(R"(,"mcu":"ESP8266","board":"nope")")})
        QVERIFY2(offer(fields, u"esp8266_d1mini"_s).board.isEmpty(), fields.constData());
    // Not flashable here: nothing is missing
    const ReaderInfo old = info({});
    for (const hw::Mcu &m : hw::mcus()) {
        const FirmwareUpdate::Offer o = FirmwareUpdate::check(old, {m.id});
        QVERIFY2(!o.missing || FirmwareFlasher::canFlash(m.id), qPrintable(m.id));
    }
    // Refusals name no write
    QVERIFY(FirmwareUpdate::boardRefusal(info(g0), {}).first.isEmpty());
    const ReaderInfo unknown = info(R"(,"mcu":"ESP8266","board":"nope")");
    for (const QString &mcu : {QString(), u"esp8266_d1mini"_s})
        QCOMPARE(FirmwareUpdate::boardRefusal(unknown, mcu),
                 qMakePair(u"unknown_board"_s, FirmwareUpdate::unknownBoard(u"nope"_s)));
    const ReaderInfo known = info(R"(,"mcu":"ESP8266","board":"esp8266_d1mini")");
    QVERIFY(FirmwareUpdate::boardRefusal(known, {}).first.isEmpty());
    QVERIFY(FirmwareUpdate::boardRefusal(known, u"esp8266_d1mini"_s).first.isEmpty());
    QCOMPARE(FirmwareUpdate::boardRefusal(known, u"esp32s3"_s),
             qMakePair(u"wrong_board"_s, FirmwareUpdate::wrongBoard(u"esp8266_d1mini"_s, u"esp32s3"_s)));
}

// The first identification after the flash
void TestFirmwareFlasher::versionAfterFlash()
{
#ifdef Q_OS_LINUX
    const int master = ::posix_openpt(O_RDWR | O_NOCTTY);
    QVERIFY(master >= 0);
    QVERIFY(::grantpt(master) == 0 && ::unlockpt(master) == 0);
    const QString pty = QString::fromLocal8Bit(::ptsname(master));
    const auto closeMaster = qScopeGuard([master] { ::close(master); });
    ReaderConnection connection;
    FirmwareUpdate update(&connection, nullptr);
    QStringList log;
    connect(&update, &FirmwareUpdate::logMessage, this, [&log](const QString &t) { log << t; });
    QSignalSpy finished(&update, &FirmwareUpdate::finished);
    QSignalSpy ready(&connection, &ReaderConnection::readerReady);
    // An own file has to be the whole flash memory
    QFile whole(m_dir.filePath(u"fw.bin"_s)), program(m_dir.filePath(u"app.bin"_s));
    QVERIFY(whole.open(QIODevice::WriteOnly) && program.open(QIODevice::WriteOnly));
    whole.write(QByteArray(0x8000, '\xFF') + QByteArray::fromHex("AA50"));
    program.write(QByteArray(0x9000, '\xE9'));
    whole.close();
    program.close();
    update.start({u"esp32"_s, u"ESP32"_s, pty, {program.fileName(), 0, 10}, true});
    QTRY_COMPARE(update.result().code, u"invalid_argument"_s);
    QVERIFY(log.join(u'\n').contains(u"app.bin holds only the program"_s));
    const auto flash = [&](int shipped, const QByteArray &fw) {
        connection.close();
        log.clear();
        finished.clear();
        ready.clear();
        if (!update.start({u"esp32"_s, u"ESP32"_s, pty, {whole.fileName(), shipped, 10}, true})
            || !QTest::qWaitFor([&] { return finished.count() == 1; }))
            return false;
        const QByteArray line = "{\"status\":\"ready\",\"device\":\"OmniSpool-ESP32\",\"proto\":10" + fw + "}\n";
        return ::write(master, line.constData(), size_t(line.size())) == ssize_t(line.size())
               && QTest::qWaitFor([&] { return ready.count() == 1; });
    };
    const QString warning = u"Warning: the reader reports firmware v22, expected v23."_s;
    QVERIFY(flash(23, ",\"fw\":23"));
    QVERIFY(update.result().code.isEmpty());
    QCOMPARE(update.result().readerFw, 23);
    QVERIFY(flash(23, ",\"fw\":22"));
    QCOMPARE(update.result().code, u"version_mismatch"_s);
    QCOMPARE(update.result().message, warning);
    QCOMPARE(log.last(), warning);
    QCOMPARE(update.result().readerFw, 22);
    // Without a number nothing is compared
    for (const QByteArray &fw : {QByteArray(), QByteArray(",\"fw\":\"23\"")}) {
        QVERIFY(flash(23, fw));
        QVERIFY(update.result().code.isEmpty());
        QCOMPARE(update.result().readerFw, -1);
    }
    QVERIFY(flash(0, ",\"fw\":22")); // own file
    QVERIFY(update.result().code.isEmpty());
    QVERIFY(!log.join(u'\n').contains(u"Warning"_s));
    connection.close();
#else
    QSKIP("Needs a pseudo terminal");
#endif
}

// Board image reader: only its own
void TestFirmwareFlasher::boardGuard()
{
    writeFirmware(R"({"mcu":"esp32s3","fw":38,"proto":19})", true, u"esp32s3"_s);
    ReaderConnection connection;
    auto *device = new LoopbackDevice(&connection);
    connection.attachDevice(device);
    device->feed(R"({"status":"ready","device":"OmniSpool-ESP32-S3","fw":1001,"proto":19,)"
                 R"("mcu":"ESP32-S3","board":"esp32s3_unknown_board"})" "\n");
    QTRY_COMPARE(connection.readerInfo().board(), u"esp32s3_unknown_board"_s);
    FirmwareUpdate update(&connection, nullptr);
    QVERIFY(!update.start({u"esp32s3"_s, u"ESP32-S3"_s, u"OMNISPOOL_TEST_NO_PORT"_s,
                           FirmwareFlasher::bundledFirmware(u"esp32s3"_s), true}));
    QCOMPARE(update.result().code, u"unknown_board"_s);
    QCOMPARE(update.result().message,
             FirmwareUpdate::unknownBoard(u"esp32s3_unknown_board"_s) + u" Nothing written."_s);
    QVERIFY(!QFile::exists(m_dir.filePath(u"args.txt"_s)));
    // Another known board's firmware: wrong board
    device->feed(R"({"status":"ready","device":"OmniSpool-ESP8266","fw":38,"proto":19,)"
                 R"("mcu":"ESP8266","board":"esp8266_d1mini"})" "\n");
    QTRY_COMPARE(connection.readerInfo().board(), u"esp8266_d1mini"_s);
    QVERIFY(!update.canStart(u"esp32s3"_s, u"OMNISPOOL_TEST_NO_PORT"_s));
    QCOMPARE(update.result().code, u"wrong_board"_s);
    QVERIFY(update.result().message.contains(u"ESP8266 (NodeMCU / D1 mini)"_s));
    QVERIFY(update.result().message.contains(u"ESP32-S3"_s));
    // UF2 without port: refused too
    QVERIFY(!update.canStart(u"rp2040"_s, QString()));
    QCOMPARE(update.result().message, FirmwareUpdate::wrongBoard(u"esp8266_d1mini"_s, u"rp2040"_s)
                                          + u" Nothing written."_s);
    // Its own board: allowed
    QVERIFY(update.canStart(u"esp8266_d1mini"_s, u"OMNISPOOL_TEST_NO_PORT"_s));
    // DFU board: no port, guarded all the same
    device->feed(R"({"status":"ready","device":"OmniSpool-STM32G0B1","fw":38,"proto":19,)"
                 R"("mcu":"STM32G0B1","board":"stm32g0b1_btt_sb2209"})" "\n");
    QTRY_COMPARE(connection.readerInfo().board(), u"stm32g0b1_btt_sb2209"_s);
    QVERIFY(!update.canStart(u"stm32g0b1_btt_ebb36_v1"_s, QString()));
    QCOMPARE(update.result().message,
             FirmwareUpdate::wrongBoard(u"stm32g0b1_btt_sb2209"_s, u"stm32g0b1_btt_ebb36_v1"_s)
                 + u" Nothing written."_s);
    // Own board passes; dfu-util may be missing
    QVERIFY(update.canStart(u"stm32g0b1_btt_sb2209"_s, QString())
            || update.result().code == u"no_flash_tool"_s);
    // Board and chip disagree: unknown
    device->feed(R"({"status":"ready","device":"OmniSpool-ESP32-S3","fw":38,"proto":19,)"
                 R"("mcu":"ESP32-S3","board":"stm32g0b1_btt_sb2209"})" "\n");
    QTRY_COMPARE(connection.readerInfo().mcu(), u"ESP32-S3"_s);
    QVERIFY(!update.canStart(u"stm32g0b1_btt_sb2209"_s, QString()));
    QCOMPARE(update.result().code, u"unknown_board"_s);
    QVERIFY(update.result().message.startsWith(FirmwareUpdate::unknownBoard(u"stm32g0b1_btt_sb2209"_s)));
    QVERIFY(!QFile::exists(m_dir.filePath(u"args.txt"_s)));
    // ES3C40P image: not the general S3 image
    device->feed(R"({"status":"ready","device":"OmniSpool-ESP32-S3","fw":1001,"proto":19,)"
                 R"("mcu":"ESP32-S3","board":"esp32s3_lcdwiki_es3c40p"})" "\n");
    QTRY_COMPARE(connection.readerInfo().board(), u"esp32s3_lcdwiki_es3c40p"_s);
    QVERIFY(!update.canStart(u"esp32s3"_s, u"OMNISPOOL_TEST_NO_PORT"_s));
    QCOMPARE(update.result().message,
             FirmwareUpdate::wrongBoard(u"esp32s3_lcdwiki_es3c40p"_s, u"esp32s3"_s) + u" Nothing written."_s);
    QVERIFY(update.result().message.contains(u"ESP32-S3 (LCDWIKI ES3C40P)"_s));
    QVERIFY(update.canStart(u"esp32s3_lcdwiki_es3c40p"_s, u"OMNISPOOL_TEST_NO_PORT"_s));
    // Its flash question warns: one board only
    const auto ask = [](const QString &id, const QString &name) {
        return FirmwareUpdate::question({id, name, u"COM7"_s, {u"fw.bin"_s, 1001, 19}, false});
    };
    QVERIFY(ask(u"esp32s3_lcdwiki_es3c40p"_s, u"ESP32-S3 (LCDWIKI ES3C40P)"_s)
                .contains(u"only for the ESP32-S3 (LCDWIKI ES3C40P)"_s));
    QVERIFY(!ask(u"esp32s3"_s, u"ESP32-S3"_s).contains(u"only for the"_s));
    // General firmware: no guard
    device->feed(R"({"status":"ready","device":"OmniSpool-ESP32-S3","fw":38,"proto":19,"mcu":"ESP32-S3"})" "\n");
    QTRY_VERIFY(connection.readerInfo().board().isEmpty());
    QVERIFY(update.canStart(u"esp32s3"_s, u"OMNISPOOL_TEST_NO_PORT"_s));
    // Board image onto it: allowed, question warns
    QVERIFY(update.canStart(u"esp32s3_lcdwiki_es3c40p"_s, u"OMNISPOOL_TEST_NO_PORT"_s));
    // Not identified yet: wait for its board
    connection.scheduleGreeting(60000);
    QVERIFY(!update.canStart(u"esp32s3"_s, u"OMNISPOOL_TEST_NO_PORT"_s));
    QCOMPARE(update.result().code, u"busy"_s);
    // Identified during the question: refused before writing
    struct LaterAsker : Asker
    {
        std::function<void(bool)> answer;
        void ask(const Question &, std::function<void(bool)> a) override { answer = std::move(a); }
    } asker;
    FirmwareUpdate later(&connection, &asker);
    device->feed(R"({"status":"ready","device":"OmniSpool-ESP32-S3","fw":38,"proto":19,"mcu":"ESP32-S3"})" "\n");
    QTRY_VERIFY(!connection.isGreetingDue());
    QVERIFY(later.start({u"esp32s3"_s, u"ESP32-S3"_s, u"OMNISPOOL_TEST_NO_PORT"_s,
                         FirmwareFlasher::bundledFirmware(u"esp32s3"_s), false}));
    QVERIFY(asker.answer);
    device->feed(R"({"status":"ready","device":"OmniSpool-ESP8266","fw":38,"proto":19,)"
                 R"("mcu":"ESP8266","board":"esp8266_d1mini"})" "\n");
    QTRY_COMPARE(connection.readerInfo().board(), u"esp8266_d1mini"_s);
    asker.answer(true);
    QCOMPARE(later.result().code, u"wrong_board"_s);
    QVERIFY(!later.isRunning());
    QVERIFY(!QFile::exists(m_dir.filePath(u"args.txt"_s)));
}

QTEST_MAIN(TestFirmwareFlasher)
#include "tst_firmwareflasher.moc"

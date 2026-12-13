#include "core/firmwareflasher.h"
#include "core/hardware.h"

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QtEndian>

#include <cerrno>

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
    void bundledFirmwareForEsp32();
    void findEsptoolFromEnvironment();
    void flashSucceeds();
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
    void startUf2RejectsInvalid();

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
    // Not built by the Arduino core, other families
    for (const QString &id : {u"esp32c2"_s, u"esp32c61"_s, u"ESP32"_s, u"esp8266"_s,
                              u"RP2040"_s, u"picow"_s, u"rp2350-riscv"_s, u"atmega328p"_s,
                              u"ATMEGA2560"_s, u"ra4m1-wifi"_s, u"stm32"_s, QString()})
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
    // No esptool for the Pico
    QVERIFY(FirmwareFlasher::arguments(u"rp2040"_s, u"COM3"_s, u"fw.uf2"_s).isEmpty());
}

void TestFirmwareFlasher::tools()
{
    using T = FirmwareFlasher::Tool;
    QCOMPARE(FirmwareFlasher::tool(u"esp8266_d1mini"_s), T::Esptool);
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
    // Leonardo: 1200-baud reset, longer wait
    QCOMPARE(FirmwareFlasher::arguments(u"atmega32u4"_s, port, u"fw.hex"_s),
             (QStringList{u"-p"_s, u"atmega32u4"_s, u"-c"_s, u"avr109"_s, u"-P"_s, port, u"-b"_s,
                          u"57600"_s, u"-r"_s, u"-r"_s, u"-D"_s, u"-U"_s, u"flash:w:fw.hex:i"_s}));
    // Nano Every: reset, erase, fuses of the core
    QCOMPARE(FirmwareFlasher::arguments(u"atmega4809"_s, port, u"fw.hex"_s),
             (QStringList{u"-p"_s, u"atmega4809"_s, u"-c"_s, u"jtag2updi"_s, u"-P"_s, port, u"-b"_s,
                          u"115200"_s, u"-r"_s, u"-e"_s, u"-D"_s, u"-U"_s, u"flash:w:fw.hex:i"_s,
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
    QTest::newRow("esp8266") << u"ESP8266"_s << 0 << u"esp8266_d1mini"_s;
    QTest::newRow("esp32-s3") << u"ESP32-S3"_s << 0 << u"esp32s3"_s;
    QTest::newRow("uno") << u"ATMEGA328P"_s << 0 << u"avr"_s;
    QTest::newRow("mega") << u"ATMEGA2560"_s << 0 << u"atmega2560"_s;
    QTest::newRow("leonardo") << u"ATMEGA32U4"_s << 0x8036 << u"atmega32u4"_s;
    QTest::newRow("nano every") << u"ATMEGA4809"_s << 0 << u"atmega4809"_s;
    QTest::newRow("r4 minima") << u"RA4M1"_s << 0x0069 << u"ra4m1"_s;
    QTest::newRow("r4 unknown port") << u"RA4M1"_s << 0 << u"ra4m1"_s;
    QTest::newRow("r4 wifi") << u"RA4M1"_s << 0x1002 << u"ra4m1_wifi"_s;
    QTest::newRow("r4 wifi boot") << u"RA4M1"_s << 0x006D << u"ra4m1_wifi"_s;
    QTest::newRow("unknown") << u"ATMEGA8"_s << 0 << QString();
    QTest::newRow("empty") << QString() << 0 << QString();
}

void TestFirmwareFlasher::mcuForDevice()
{
    QFETCH(QString, reported);
    QFETCH(int, pid);
    QFETCH(QString, id);
    QCOMPARE(hw::mcuForDevice(reported, quint16(pid)), id);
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
    QTest::newRow("PN532: no driver") << u"esp32s3"_s << u"pn532"_s << spi << 0x24 << QStringList{}
                                      << QString();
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
    QCOMPARE(hw::pinLabel(u"avr"_s, 10), u"D10 (10)"_s);
    QCOMPARE(hw::pinLabel(u"avr"_s, 14), u"A0 (14)"_s);
    QCOMPARE(hw::pinLabel(u"atmega32u4"_s, 15), u"ICSP-3 (15)"_s);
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
    QCOMPARE(finished.at(2).at(1).toString(), u"fake_esptool ended with code 3."_s);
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
    QCOMPARE(FirmwareFlasher::findUf2Drive(u"rp2040"_s), d2040);
    QCOMPARE(FirmwareFlasher::findUf2Drive(u"rp2350"_s), d2350);
    QVERIFY(FirmwareFlasher::findUf2Drive(u"esp32"_s).isEmpty());
    // Only drives that take the file
    qputenv("OMNISPOOL_UF2_DRIVES", d2350.toUtf8());
    QVERIFY(FirmwareFlasher::findUf2Drive(u"rp2040"_s).isEmpty());
#ifdef Q_OS_UNIX
    QVERIFY(QFile::setPermissions(d2350, QFile::ReadOwner | QFile::ExeOwner));
    QVERIFY(FirmwareFlasher::findUf2Drive(u"rp2350"_s).isEmpty());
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
    QVERIFY(!flasher.start(FirmwareFlasher::findEsptool(), {u"--chip"_s}));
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
    QCOMPARE(finished.at(2).at(0).toBool(), true);
    QStringList text;
    for (const QList<QVariant> &l : lines)
        text.append(l.at(0).toString());
    QVERIFY(text.join(u'\n').contains(u"error after the last block"_s));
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

QTEST_MAIN(TestFirmwareFlasher)
#include "tst_firmwareflasher.moc"

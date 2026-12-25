#include "firmwareflasher.h"

#include "hardware.h"
#include "protocol.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QSerialPort>
#include <QSerialPortInfo>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QTimer>
#include <QtEndian>

#include <algorithm>
#include <iterator>
#include <utility>

#if defined(Q_OS_WIN)
#include <io.h>
#elif defined(Q_OS_UNIX)
#include <unistd.h>
#endif

using namespace Qt::StringLiterals;

namespace {
const auto D1Mini = "esp8266_d1mini"_L1;
// esptool --chip names, also our ids
const QLatin1StringView Esp32Chips[] = {"esp32"_L1, "esp32s2"_L1, "esp32s3"_L1,
                                        "esp32c3"_L1, "esp32c5"_L1, "esp32c6"_L1,
                                        "esp32h2"_L1, "esp32p4"_L1, "esp32s31"_L1};
// Boards with their own ESP32 image: esptool chip
struct EspBoard
{
    QLatin1StringView id;
    QLatin1StringView chip;
};
const EspBoard EspBoards[] = {{"esp32s3_lcdwiki_es3c40p"_L1, "esp32s3"_L1}};

// esptool --chip; empty: no ESP
QString espChip(const QString &mcuId)
{
    if (mcuId == D1Mini)
        return u"esp8266"_s;
    if (std::find(std::begin(Esp32Chips), std::end(Esp32Chips), mcuId) != std::end(Esp32Chips))
        return mcuId;
    for (const EspBoard &b : EspBoards) {
        if (b.id == mcuId)
            return b.chip;
    }
    return {};
}

QString exeName(const QString &name)
{
#ifdef Q_OS_WIN
    return name + u".exe"_s;
#else
    return name;
#endif
}

const auto Rp2040 = "rp2040"_L1;
const auto Rp2350 = "rp2350"_L1;
// Uno R4: Minima via DFU, WiFi via its ESP32-S3 bridge
const auto Ra4m1 = "ra4m1"_L1;
const auto Ra4m1Wifi = "ra4m1_wifi"_L1;

// avrdude part, programmer, speed (boards.txt)
struct AvrBoard
{
    QLatin1StringView id;
    QLatin1StringView part;
    QLatin1StringView programmer;
    int speed;
};
const AvrBoard AvrBoards[] = {
    {"avr"_L1, "atmega328p"_L1, "arduino"_L1, 115200},
    {"atmega2560"_L1, "atmega2560"_L1, "wiring"_L1, 115200},
    {"atmega32u4"_L1, "atmega32u4"_L1, "avr109"_L1, 57600},
    {"atmega4809"_L1, "atmega4809"_L1, "jtag2updi"_L1, 115200},
};

const AvrBoard *findAvr(const QString &mcuId)
{
    for (const AvrBoard &b : AvrBoards) {
        if (b.id == mcuId)
            return &b;
    }
    return nullptr;
}

// avrdude like the Arduino cores; speed 0 = board default
QStringList avrdudeArguments(const AvrBoard &b, const QString &port, const QString &file,
                             const QString &program, int speed)
{
    QStringList args;
    // Shipped avrdude: its config lies next to it
    const QString conf = program.isEmpty()
                             ? QString()
                             : QFileInfo(program).dir().filePath(u"avrdude.conf"_s);
    if (!conf.isEmpty() && QFileInfo::exists(conf))
        args << u"-C"_s << conf;
    args << u"-p"_s << b.part << u"-c"_s << b.programmer << u"-P"_s << port << u"-b"_s
         << QString::number(speed > 0 ? speed : b.speed);
    // Nano Every: erase, then the fuses of the core
    const bool every = b.id == "atmega4809"_L1;
    if (every)
        args << u"-e"_s;
    args << u"-D"_s << u"-U"_s << u"flash:w:%1:i"_s.arg(file);
    if (every)
        args << u"-U"_s << u"fuse2:w:0x01:m"_s << u"-U"_s << u"fuse5:w:0xC9:m"_s << u"-U"_s
             << u"fuse8:w:0x00:m"_s;
    return args;
}
// pico-sdk 2.3.1 boot/uf2.h
constexpr quint32 Uf2Magic0 = 0x0A324655u;
constexpr quint32 Uf2Magic1 = 0x9E5D5157u;
constexpr quint32 Uf2MagicEnd = 0x0AB16F30u;
constexpr quint32 Uf2FamilyPresent = 0x00002000u;
constexpr quint32 Rp2040Family = 0xe48bff56u;
constexpr quint32 AbsoluteFamily = 0xe48bff57u;
constexpr quint32 Rp2350ArmS = 0xe48bff59u;
constexpr quint32 Rp2350Riscv = 0xe48bff5au;
constexpr quint32 Rp2350ArmNs = 0xe48bff5bu;
constexpr quint16 RaspberryPiVid = 0x2e8a; // arduino-pico boards.txt
constexpr qsizetype Uf2BlockSize = 512;
constexpr qsizetype Uf2Chunk = 32 * Uf2BlockSize;
constexpr quint32 Uf2Payload = 256;
// microsoft/uf2 utils/uf2families.json
constexpr quint32 Samd21Family = 0x68ed2b88u;
constexpr quint32 Samd51Family = 0x55114460u;
constexpr quint32 Nrf52840Family = 0xada52840u;
constexpr quint16 AdafruitVid = 0x239a;
constexpr quint16 SeeedVid = 0x2886;
constexpr quint16 ArduinoVid = 0x2341;
constexpr quint16 StVid = 0x0483;
constexpr quint16 Ra4m1Pid = 0x0069; // Minima sketch, boards.txt

// Maker boards with a UF2 boot loader; flash from boards.txt
struct Uf2Board
{
    QLatin1StringView id;
    QLatin1StringView chip;
    quint32 family;
    quint32 start, end;            // application area
    QLatin1StringView boardIds;    // INFO_UF2.TXT, '|' between
    bool touch;                    // 1200 baud opens the drive
    QLatin1StringView image;       // shipped file
    quint16 vid, pid;              // sketch port
    quint32 boardFamily = 0;       // nRF52 boot loader: also VID/PID
};
const Uf2Board Uf2Boards[] = {
    // Board-ID changed in uf2-samdx1 7d17cf4 (2018)
    {"samd21_feather_m0"_L1, "SAMD21"_L1, Samd21Family, 0x2000, 0x40000,
     "SAMD21G18A-Feather-M0-Express-v0|SAMD21G18A-Feather-v0"_L1, true, ".bin"_L1, AdafruitVid, 0x801b},
    {"samd21_qtpy_m0"_L1, "SAMD21"_L1, Samd21Family, 0x2000, 0x40000,
     "SAMD21E18A-QTPy-v0"_L1, true, ".bin"_L1, AdafruitVid, 0x80cb},
    {"samd21_xiao"_L1, "SAMD21"_L1, Samd21Family, 0x2000, 0x40000,
     "SAMD21G18A-XIAO-v0"_L1, true, ".bin"_L1, SeeedVid, 0x802f},
    {"samd51_feather_m4"_L1, "SAMD51"_L1, Samd51Family, 0x4000, 0x80000,
     "SAMD51J19A-FeatherM4-v0"_L1, true, ".bin"_L1, AdafruitVid, 0x8022},
    {"samd51_itsybitsy_m4"_L1, "SAMD51"_L1, Samd51Family, 0x4000, 0x80000,
     "SAMD51G19A-Itsy-v0"_L1, true, ".bin"_L1, AdafruitVid, 0x802b},
    {"samd51_metro_m4"_L1, "SAMD51"_L1, Samd51Family, 0x4000, 0x80000,
     "SAMD51J19A-Metro-v0"_L1, true, ".bin"_L1, AdafruitVid, 0x8020},
    // 1200 baud starts serial DFU only: our firmware is asked
    // revD before boot loader 0bc8a899 (2024)
    {"nrf52840_feather"_L1, "nRF52840"_L1, Nrf52840Family, 0x26000, 0xed000,
     "nRF52840-Feather-revE|nRF52840-Feather-revD"_L1, false, ".hex"_L1, AdafruitVid, 0x8029,
     0x239a0029u},
    // Seeed images and upstream; Sense boot loader seen on plain boards
    {"nrf52840_xiao"_L1, "nRF52840"_L1, Nrf52840Family, 0x27000, 0xed000,
     "Seeed_XIAO_nRF52840|Seeed_XIAO_nRF52840_Sense|nRF52840-SeeedXiao-v1|"
     "nRF52840-SeeedXiaoSense-v1"_L1,
     false, ".hex"_L1, SeeedVid, 0x8044, 0x28860044u},
};

const Uf2Board *findUf2Board(const QString &mcuId)
{
    for (const Uf2Board &b : Uf2Boards) {
        if (b.id == mcuId)
            return &b;
    }
    return nullptr;
}

// Boards whose port changes around the flash (boards.txt)
struct PortBoard
{
    QLatin1StringView id;
    bool touch;      // 1200-baud reset first
    quint16 vid;
    quint16 bootPid; // boot loader port; 0: same port
    quint16 appPid;  // sketch port afterwards; 0: same port
};
constexpr quint16 AnyPid = 0xffff; // whatever port comes next
const PortBoard PortBoards[] = {
    {"samd21_mkrwifi1010"_L1, true, ArduinoVid, 0x0054, 0x8054},
    {"samd21_nano33iot"_L1, true, ArduinoVid, 0x0057, 0x8057},
    {"sam3x8e"_L1, true, ArduinoVid, 0, 0},
    // avrdude -r needs libserialport, its releases lack it
    {"atmega32u4"_L1, true, ArduinoVid, AnyPid, AnyPid}, // clones: own IDs
    {"atmega4809"_L1, true, ArduinoVid, 0, 0},
    {"stm32f401_blackpill"_L1, false, StVid, 0, 0x5740},
    {"stm32f411_blackpill"_L1, false, StVid, 0, 0x5740},
    // Toolhead boards: ROM DFU, BOOT0 and reset
    {"stm32g0b1_fysetc_h36_v13"_L1, false, StVid, 0, 0x5740},
    {"stm32g0b1_btt_sb2209"_L1, false, StVid, 0, 0x5740},
    {"stm32g0b1_btt_sb2240"_L1, false, StVid, 0, 0x5740},
    {"stm32g0b1_btt_ebb36_v1"_L1, false, StVid, 0, 0x5740},
    {"stm32g0b1_btt_ebb42_v1"_L1, false, StVid, 0, 0x5740},
    {"stm32g0b1_btt_ebb36_gen2"_L1, false, StVid, 0, 0x5740},
    {"stm32g0b1_btt_ebb42_gen2"_L1, false, StVid, 0, 0x5740},
    {"stm32g0b1_ldo_nitehawk_sb_v2"_L1, false, StVid, 0, 0x5740},
    {"stm32g431_fysetc_h36_v2"_L1, false, StVid, 0, 0x5740},
    {"stm32h723_btt_ebb_pro"_L1, false, StVid, 0, 0x5740},
};

const PortBoard *findPortBoard(const QString &mcuId)
{
    for (const PortBoard &b : PortBoards) {
        if (b.id == mcuId)
            return &b;
    }
    return nullptr;
}

// Pico boards and the RP2040 toolhead boards
bool isRp2040(const QString &mcuId)
{
    if (mcuId == Rp2040)
        return true;
    if (!mcuId.startsWith("rp2040_"_L1))
        return false;
    for (const hw::Mcu &m : hw::mcus()) {
        if (m.id == mcuId)
            return m.supported;
    }
    return false;
}

bool isPico(const QString &mcuId)
{
    return isRp2040(mcuId) || mcuId == Rp2350;
}

// Opens the port at 1200 baud, drops DTR
QString touch1200(const QString &port)
{
    QSerialPort serial(port);
    if (!serial.open(QIODevice::ReadWrite))
        return serial.errorString();
    serial.setBaudRate(1200);
    serial.setDataTerminalReady(false);
    serial.close();
    return {};
}

// Our firmware opens the drive (nRF52)
QString askBootLoader(const QString &port)
{
    QSerialPort serial(port);
    if (!serial.open(QIODevice::ReadWrite))
        return serial.errorString();
    serial.write("\n{\"cmd\":\"" + QByteArray(proto::str(SP_CMD_BOOTLOADER).latin1()) + "\"}\n");
    serial.waitForBytesWritten(1000);
    serial.waitForReadyRead(1000); // closing earlier may lose it
    return {};
}

std::function<QList<FirmwareFlasher::Port>()> portSource;

QList<FirmwareFlasher::Port> ports()
{
    if (portSource)
        return portSource();
    QList<FirmwareFlasher::Port> list;
    for (const QSerialPortInfo &p : QSerialPortInfo::availablePorts())
        list.append({p.portName(), p.systemLocation(), p.vendorIdentifier(), p.productIdentifier(),
                     p.serialNumber()});
    return list;
}

// By name, device file or link (/dev/serial/by-id)
FirmwareFlasher::Port findPort(const QString &port)
{
    if (port.isEmpty())
        return {};
#ifdef Q_OS_UNIX
    const QString file = QFileInfo(port).canonicalFilePath();
#else
    const QString file;
#endif
    for (const FirmwareFlasher::Port &p : ports()) {
        if (p.name == port || p.location == port || (!file.isEmpty() && p.location == file))
            return p;
    }
    return {};
}

QStringList portNames()
{
    QStringList names;
    for (const FirmwareFlasher::Port &p : ports())
        names << p.name;
    return names;
}

// Name and USB ID: names may stay
QString portKey(const FirmwareFlasher::Port &p)
{
    return u"%1|%2|%3"_s.arg(p.name).arg(p.vid).arg(p.pid);
}

QStringList portKeys()
{
    QStringList keys;
    for (const FirmwareFlasher::Port &p : ports())
        keys << portKey(p);
    return keys;
}

// Intel HEX: data, EOF, segment and linear addresses
bool parseHex(const QByteArray &text, QMap<quint32, QByteArray> *pages)
{
    quint32 upper = 0;
    bool eof = false;
    for (QByteArray line : text.split('\n')) {
        line = line.trimmed();
        if (line.isEmpty())
            continue;
        if (eof || line.at(0) != ':' || line.size() < 11 || line.size() % 2 == 0)
            return false;
        const QByteArray raw = QByteArray::fromHex(line.mid(1));
        if (raw.size() * 2 != line.size() - 1)
            return false;
        const auto *r = reinterpret_cast<const uchar *>(raw.constData());
        const int len = r[0];
        if (raw.size() != len + 5)
            return false;
        uchar sum = 0;
        for (uchar c : raw)
            sum += c;
        if (sum != 0)
            return false;
        const quint32 offset = quint32(r[1]) << 8 | r[2];
        switch (r[3]) {
        case 0x00:
            for (int i = 0; i < len; ++i) {
                const quint32 at = upper + offset + quint32(i);
                QByteArray &page = (*pages)[at & ~(Uf2Payload - 1)];
                if (page.isEmpty())
                    page = QByteArray(Uf2Payload, '\xFF');
                page[at & (Uf2Payload - 1)] = char(r[4 + i]);
            }
            break;
        case 0x01:
            eof = true;
            break;
        case 0x02:
        case 0x04:
            if (len != 2)
                return false;
            upper = (quint32(r[4]) << 8 | r[5]) << (r[3] == 0x02 ? 4 : 16);
            break;
        case 0x03:
        case 0x05:
            break; // start address
        default:
            return false;
        }
    }
    return eof;
}

QString chipName(const QString &mcuId)
{
    if (const Uf2Board *b = findUf2Board(mcuId))
        return b->chip;
    return isRp2040(mcuId) ? u"RP2040"_s : u"RP2350"_s;
}

// INFO_UF2.TXT of the boot ROMs and boot loaders
QStringList boardIds(const QString &mcuId)
{
    if (const Uf2Board *b = findUf2Board(mcuId))
        return QString(b->boardIds).split(u'|');
    return {isRp2040(mcuId) ? u"RPI-RP2"_s : u"RP2350"_s};
}

bool uf2FamilyFits(const QString &mcuId, quint32 family)
{
    if (const Uf2Board *b = findUf2Board(mcuId))
        return family == b->family || (b->boardFamily && family == b->boardFamily);
    if (isRp2040(mcuId))
        return family == Rp2040Family;
    return family == AbsoluteFamily || family == Rp2350ArmS || family == Rp2350Riscv
        || family == Rp2350ArmNs;
}

bool syncToDisk(QFile &file)
{
    if (!file.flush())
        return false;
#if defined(Q_OS_WIN)
    return _commit(file.handle()) == 0;
#elif defined(Q_OS_UNIX)
    return ::fsync(file.handle()) == 0;
#else
    return true;
#endif
}
}

FirmwareFlasher::FirmwareFlasher(QObject *parent)
    : QObject(parent)
{
}

FirmwareFlasher::Tool FirmwareFlasher::tool(const QString &mcuId)
{
    if (!espChip(mcuId).isEmpty())
        return Tool::Esptool;
    if (isPico(mcuId) || findUf2Board(mcuId))
        return Tool::Uf2;
    if (findAvr(mcuId))
        return Tool::Avrdude;
    if (mcuId == Ra4m1)
        return Tool::DfuUtil;
    // Black Pill: STM32 ROM DFU; others: SAM-BA
    if (const PortBoard *b = findPortBoard(mcuId))
        return b->vid == StVid ? Tool::DfuUtil : Tool::Bossac;
    if (mcuId == Ra4m1Wifi)
        return Tool::Bossac;
    return Tool::None;
}

bool FirmwareFlasher::canFlash(const QString &mcuId)
{
    return tool(mcuId) != Tool::None;
}

bool FirmwareFlasher::isUf2(const QString &mcuId)
{
    return tool(mcuId) == Tool::Uf2;
}

QString FirmwareFlasher::toolName(Tool tool)
{
    switch (tool) {
    case Tool::Esptool: return u"esptool"_s;
    case Tool::Avrdude: return u"avrdude"_s;
    case Tool::DfuUtil: return u"dfu-util"_s;
    case Tool::Bossac: return u"bossac"_s;
    case Tool::None:
    case Tool::Uf2: break;
    }
    return {};
}

// OMNISPOOL_<NAME>, shipped copy, then PATH
QString FirmwareFlasher::findTool(Tool tool)
{
    const QString name = toolName(tool);
    if (name.isEmpty())
        return {};
    const QByteArray var = "OMNISPOOL_" + name.toUpper().replace(u'-', u'_').toLatin1();
    const QString env = qEnvironmentVariable(var.constData());
    if (!env.isEmpty())
        return QFileInfo(env).isExecutable() ? env : QString();
    const QString shipped = QDir(QCoreApplication::applicationDirPath())
                                .filePath(name + u'/' + exeName(name));
    if (QFileInfo(shipped).isExecutable())
        return shipped;
    return QStandardPaths::findExecutable(name);
}

static QString imageSuffix(const QString &mcuId)
{
    if (const Uf2Board *uf2 = findUf2Board(mcuId))
        return uf2->image;
    const FirmwareFlasher::Tool t = FirmwareFlasher::tool(mcuId);
    return t == FirmwareFlasher::Tool::Uf2       ? u".uf2"_s
           : t == FirmwareFlasher::Tool::Avrdude ? u".hex"_s
                                                 : u".bin"_s;
}

static QString shippedFile(const QString &mcuId, const QString &suffix)
{
    return QDir(FirmwareFlasher::firmwareDir()).filePath(u"OmniSpool-"_s + mcuId + suffix);
}

QString FirmwareFlasher::firmwareDir()
{
    const QString dir = qEnvironmentVariable("OMNISPOOL_FIRMWARE_DIR");
    return dir.isEmpty() ? QDir(QCoreApplication::applicationDirPath()).filePath(u"firmware"_s) : dir;
}

QStringList FirmwareFlasher::missingFirmware(const QString &mcuId)
{
    if (!bundledFirmware(mcuId).path.isEmpty())
        return {};
    const QString image = shippedFile(mcuId, imageSuffix(mcuId));
    const QString json = shippedFile(mcuId, u".json"_s);
    QStringList files;
    if (!QFileInfo(image).isFile())
        files << QDir::toNativeSeparators(image);
    if (files.isEmpty() || !QFileInfo(json).isFile())
        files << QDir::toNativeSeparators(json);
    return files;
}

// Shipped .bin or .uf2 with matching .json, else empty
FirmwareFlasher::Firmware FirmwareFlasher::bundledFirmware(const QString &mcuId)
{
    if (!canFlash(mcuId))
        return {};
    const QString image = shippedFile(mcuId, imageSuffix(mcuId));
    QFile json(shippedFile(mcuId, u".json"_s));
    if (!QFileInfo(image).isFile() || !json.open(QIODevice::ReadOnly))
        return {};
    const QJsonObject o = QJsonDocument::fromJson(json.readAll()).object();
    const int fw = o.value(u"fw").toInt(0);
    const int proto = o.value(u"proto").toInt(0);
    if (o.value(u"mcu").toString() != mcuId || fw <= 0 || proto <= 0)
        return {};
    return {image, fw, proto};
}

bool FirmwareFlasher::needsPort(const QString &mcuId)
{
    const Tool t = tool(mcuId);
    return t != Tool::None && t != Tool::Uf2 && t != Tool::DfuUtil;
}

void FirmwareFlasher::setPortSource(std::function<QList<Port>()> source)
{
    portSource = std::move(source);
}

// Other devices on the chosen port stay untouched
QString FirmwareFlasher::usablePort(const QString &mcuId, const QString &port)
{
    if (port.isEmpty() || needsPort(mcuId))
        return port;
    const Port p = findPort(port);
    bool fits = false;
    if (const Uf2Board *b = findUf2Board(mcuId))
        fits = p.vid == b->vid && p.pid == b->pid;
    else if (isPico(mcuId))
        fits = p.vid == RaspberryPiVid;
    else if (mcuId == Ra4m1)
        fits = p.vid == ArduinoVid && p.pid == Ra4m1Pid;
    // STM32 with a port: not in DFU
    return fits ? port : QString();
}

QString FirmwareFlasher::filePatterns(const QString &mcuId)
{
    if (findUf2Board(mcuId))
        return u"*.uf2 *.bin *.hex"_s;
    switch (tool(mcuId)) {
    case Tool::Uf2: return u"*.uf2"_s;
    case Tool::Avrdude: return u"*.hex"_s;
    case Tool::None: return {};
    default: return u"*.bin"_s;
    }
}

// Buttons and ports per board documentation
QString FirmwareFlasher::preparation(const QString &mcuId, bool failed)
{
    if (findUf2Board(mcuId))
        return tr("If no drive appears, press the reset button twice quickly.");
    if (mcuId == "sam3x8e"_L1)
        return tr("Connect the Due's Programming Port (next to the power jack).");
    if (mcuId == "samd21_mkrwifi1010"_L1 || mcuId == "samd21_nano33iot"_L1)
        return failed ? tr("Press the reset button twice quickly and flash again.") : QString();
    if (mcuId.endsWith("_blackpill"_L1))
        return tr("Hold BOOT0, press and release NRST, then release BOOT0.");
    // EBB36/42 V1.1: boot loader drives the heater pin
    if (hw::boardInfo(mcuId).flags & hw::HeaterInDfu)
        return tr("Disconnect 24 V first: on V1.1 the boot loader switches the heater on. Hold BOOT, press and "
                  "release RST, then release BOOT.");
    if (tool(mcuId) == Tool::DfuUtil && mcuId.startsWith("stm32"_L1))
        return tr("Hold BOOT (BOOT0), press and release RESET (RST), then release BOOT.");
    if (mcuId.startsWith("rp2040_"_L1))
        return tr("If no drive appears: hold BOOT while connecting USB, or hold BOOT and "
                  "press RESET.");
    // Boards without auto reset, or DTR/RTS not passed on
    if (tool(mcuId) == Tool::Esptool)
        return failed ? tr("Hold BOOT (FLASH on NodeMCU boards), press and release EN or RST, release BOOT "
                           "and flash again.")
                      : QString();
    return {};
}

bool FirmwareFlasher::isWholeImage(const QString &mcu, const QString &path)
{
    if (tool(mcu) != Tool::Esptool || mcu.startsWith(u"esp8266"_s))
        return true;
    QFile file(path);
    // Partition table of the core's merged image
    return file.open(QIODevice::ReadOnly) && file.seek(0x8000) && file.read(2) == QByteArray::fromHex("AA50");
}

FirmwareFlasher::Port FirmwareFlasher::usbPort(const QString &port)
{
    return findPort(port);
}

QString FirmwareFlasher::portLocation(const QString &portName)
{
    const QString location = QSerialPortInfo(portName).systemLocation();
    if (!location.isEmpty())
        return location;
#ifdef Q_OS_WIN
    return portName;
#else
    return portName.startsWith(u'/') ? portName : u"/dev/"_s + portName;
#endif
}

// Same settings as the Arduino core uploads
QStringList FirmwareFlasher::arguments(const QString &mcuId, const QString &port,
                                       const QString &file, const QString &program)
{
    const Tool t = tool(mcuId);
    if (t == Tool::None || t == Tool::Uf2 || file.isEmpty())
        return {};
    // Black Pill: STM32 ROM DFU, DfuSe address (AN2606)
    if (t == Tool::DfuUtil && mcuId != Ra4m1)
        return {u"--device"_s, u"0483:df11"_s, u"-a"_s, u"0"_s, u"-s"_s,
                u"0x08000000:leave"_s, u"-D"_s, file};
    // Minima: DFU by USB ID (renesas_uno boards.txt, platform.txt)
    if (t == Tool::DfuUtil)
        return {u"--device"_s, u"0x2341:0x0069,:0x0369"_s, u"-D"_s, file, u"-a0"_s, u"-Q"_s};
    if (port.isEmpty())
        return {};
    if (t == Tool::Avrdude)
        return avrdudeArguments(*findAvr(mcuId), port, file, program, 0);
    // Due: Programming Port, after the touch (sam platform.txt)
    if (mcuId == "sam3x8e"_L1)
        return {u"--port="_s + port, u"-U0"_s, u"-e"_s, u"-w"_s, u"-v"_s, u"-b"_s,
                file, u"-R"_s};
    // MKR, Nano 33 IoT: boot loader port; bossac 1.8+ needs the offset
    if (t == Tool::Bossac && mcuId != Ra4m1Wifi)
        return {u"--port="_s + port, u"-U"_s, u"-i"_s, u"--offset=0x2000"_s, u"-w"_s, u"-v"_s,
                file, u"-R"_s};
    // R4 WiFi: -a sends the 1200-baud reset
    if (t == Tool::Bossac)
        return {u"-a"_s, u"--port="_s + port, u"-U"_s, u"-e"_s, u"-w"_s, file, u"-R"_s};
    const QString chip = espChip(mcuId);
    QStringList args{u"--chip"_s, chip, u"--port"_s, port, u"--baud"_s, u"921600"_s,
                     u"--before"_s, u"default-reset"_s, u"--after"_s, u"hard-reset"_s,
                     u"write-flash"_s};
    // ESP32: merged image, keep its header
    if (mcuId != D1Mini)
        args << u"-z"_s << u"--flash-mode"_s << u"keep"_s << u"--flash-freq"_s << u"keep"_s
             << u"--flash-size"_s << u"keep"_s;
    return args << u"0x0"_s << file;
}

// The partition nvs is blank in the merged image
QStringList FirmwareFlasher::keepSettings(const QString &mcuId, const QStringList &arguments, const QString &dir)
{
    constexpr qsizetype NvsStart = 0x9000, NvsEnd = 0xe000;
    if (!mcuId.startsWith("esp32"_L1) || arguments.size() < 2)
        return arguments;
    QFile in(arguments.last());
    if (!in.open(QIODevice::ReadOnly))
        return arguments;
    const QByteArray image = in.readAll();
    if (image.size() <= NvsEnd || image.mid(NvsStart, NvsEnd - NvsStart).count('\xff') != NvsEnd - NvsStart)
        return arguments; // brings its own settings
    if (dir.isEmpty())
        return {};
    QStringList parts;
    for (const auto &[offset, content] : {std::pair(u"0x0"_s, image.first(NvsStart)),
                                          std::pair(u"0xe000"_s, image.sliced(NvsEnd))}) {
        QFile out(QDir(dir).filePath(offset + u".bin"_s));
        if (!out.open(QIODevice::WriteOnly) || out.write(content) != content.size() || !out.flush())
            return {};
        parts << offset << out.fileName();
    }
    return arguments.first(arguments.size() - 2) + parts;
}

QStringList FirmwareFlasher::fallbackArguments(const QString &mcuId, const QString &port,
                                               const QString &file, const QString &program)
{
    // Nano with the old boot loader: 57600 baud (boards.txt)
    if (mcuId != "avr"_L1 || port.isEmpty() || file.isEmpty())
        return {};
    return avrdudeArguments(*findAvr(mcuId), port, file, program, 57600);
}

// esptool progress lines end in "NN.N%"
int FirmwareFlasher::progressPercent(const QString &line)
{
    static const QRegularExpression re(u"(\\d{1,3}(?:\\.\\d+)?)\\s*%"_s);
    QRegularExpressionMatch last;
    for (QRegularExpressionMatchIterator it = re.globalMatch(line); it.hasNext();)
        last = it.next();
    if (!last.hasMatch())
        return -1;
    const double value = last.captured(1).toDouble();
    return value <= 100.0 ? int(value) : -1;
}

// Messages of esptool 5.7.0 (loader.py, cmds.py)
QString FirmwareFlasher::stepText(const QString &line)
{
    if (line.startsWith(u"Connecting"_s))
        return tr("Connect to the controller");
    if (line.startsWith(u"Detecting chip type"_s))
        return tr("Detect the chip");
    if (line.startsWith(u"Uploading stub flasher"_s) || line.startsWith(u"Running stub flasher"_s))
        return tr("Start the flasher stub");
    if (line.startsWith(u"Changing baud rate"_s))
        return tr("Change the transfer speed");
    if (line.startsWith(u"Configuring flash size"_s))
        return tr("Configure the flash memory");
    if (line.startsWith(u"Flash will be erased"_s) || line.startsWith(u"Erasing flash"_s))
        return tr("Erase the flash memory");
    if (line.startsWith(u"Writing at"_s))
        return tr("Write the firmware");
    if (line.startsWith(u"Verifying written data"_s))
        return tr("Verify the written data");
    if (line.startsWith(u"Waiting for the chip to reconnect"_s))
        return tr("Wait for the chip to reconnect");
    if (line.startsWith(u"Hard resetting"_s) || line.startsWith(u"Soft resetting"_s)
        || line.startsWith(u"Leaving"_s))
        return tr("Restart the controller");
    // avrdude 8.3, dfu-util 0.11, bossac 1.9.1
    if (line.startsWith(u"Writing |"_s) || line.startsWith(u"Download"_s)
        || line.startsWith(u"Write "_s))
        return tr("Write the firmware");
    if (line.startsWith(u"Reading |"_s) || line.startsWith(u"Verify "_s))
        return tr("Verify the written data");
    if (line.startsWith(u"Erase flash"_s))
        return tr("Erase the flash memory");
    return {};
}

// Blocks with magic numbers and the chip's family
QString FirmwareFlasher::uf2Problem(const QString &mcuId, const QByteArray &image)
{
    if (!isUf2(mcuId))
        return tr("This microcontroller is not flashed with UF2 files.");
    if (image.isEmpty() || image.size() % Uf2BlockSize != 0)
        return tr("Not a UF2 file.");
    bool chipBlock = false;
    for (qsizetype at = 0; at < image.size(); at += Uf2BlockSize) {
        const auto *b = reinterpret_cast<const uchar *>(image.constData() + at);
        if (qFromLittleEndian<quint32>(b) != Uf2Magic0
            || qFromLittleEndian<quint32>(b + 4) != Uf2Magic1
            || qFromLittleEndian<quint32>(b + 508) != Uf2MagicEnd)
            return tr("Not a UF2 file.");
        const quint32 flags = qFromLittleEndian<quint32>(b + 8);
        const quint32 family = qFromLittleEndian<quint32>(b + 28);
        if (!(flags & Uf2FamilyPresent) || !uf2FamilyFits(mcuId, family))
            return tr("The UF2 file is not for the %1.").arg(chipName(mcuId));
        chipBlock = chipBlock || family != AbsoluteFamily;
        // Boot loader and settings stay untouched
        if (const Uf2Board *board = findUf2Board(mcuId)) {
            const quint32 addr = qFromLittleEndian<quint32>(b + 12);
            const quint32 size = qFromLittleEndian<quint32>(b + 16);
            if (size > 476 || addr < board->start || addr > board->end - size)
                return tr("The firmware lies outside the application area of the %1 "
                          "(0x%2 to 0x%3).")
                    .arg(chipName(mcuId))
                    .arg(board->start, 0, 16)
                    .arg(board->end, 0, 16);
        }
    }
    return chipBlock ? QString() : tr("The UF2 file is not for the %1.").arg(chipName(mcuId));
}

QByteArray FirmwareFlasher::toUf2(const QString &mcuId, const QByteArray &file, QString *error)
{
    const auto fail = [error](const QString &text) {
        if (error)
            *error = text;
        return QByteArray();
    };
    const bool uf2 = file.size() >= Uf2BlockSize
                     && qFromLittleEndian<quint32>(file.constData()) == Uf2Magic0;
    const Uf2Board *board = findUf2Board(mcuId);
    if (uf2 || !board) {
        const QString problem = uf2Problem(mcuId, file);
        return problem.isEmpty() ? file : fail(problem);
    }
    QMap<quint32, QByteArray> pages;
    if (file.startsWith(':')) {
        if (!parseHex(file, &pages))
            return fail(tr("Not a valid Intel HEX file."));
    } else {
        for (qsizetype at = 0; at < file.size(); at += Uf2Payload) {
            QByteArray page = file.mid(at, Uf2Payload);
            page.append(QByteArray(Uf2Payload - page.size(), '\xFF'));
            pages.insert(board->start + quint32(at), page);
        }
    }
    if (pages.isEmpty())
        return fail(tr("The firmware file is empty."));
    // Blocks as microsoft/uf2 README describes them
    QByteArray out;
    const quint32 count = quint32(pages.size());
    quint32 n = 0;
    for (auto it = pages.cbegin(); it != pages.cend(); ++it, ++n) {
        QByteArray b(Uf2BlockSize, '\0');
        const auto put = [&b](int at, quint32 v) { qToLittleEndian(v, b.data() + at); };
        put(0, Uf2Magic0);
        put(4, Uf2Magic1);
        put(8, Uf2FamilyPresent);
        put(12, it.key());
        put(16, Uf2Payload);
        put(20, n);
        put(24, count);
        put(28, board->family);
        b.replace(32, Uf2Payload, it.value());
        put(508, Uf2MagicEnd);
        out += b;
    }
    const QString problem = uf2Problem(mcuId, out);
    return problem.isEmpty() ? out : fail(problem);
}

// OMNISPOOL_UF2_DRIVES, else mounted FAT volumes
QStringList FirmwareFlasher::uf2Drives()
{
    const QString env = qEnvironmentVariable("OMNISPOOL_UF2_DRIVES");
    if (!env.isEmpty())
        return env.split(QDir::listSeparator(), Qt::SkipEmptyParts);
    QStringList roots;
    for (const QStorageInfo &v : QStorageInfo::mountedVolumes()) {
        const QString type = QString::fromLatin1(v.fileSystemType()).toLower();
        if (v.isValid() && v.isReady() && !v.isReadOnly()
            && (type.contains(u"fat"_s) || type == u"msdos"))
            roots << v.rootPath();
    }
    return roots;
}

QStringList FirmwareFlasher::findUf2Drives(const QString &mcuId)
{
    QStringList found;
    if (!isUf2(mcuId))
        return found;
    for (const QString &root : uf2Drives()) {
        QFile info(QDir(root).filePath(u"INFO_UF2.TXT"_s));
        if (!QFileInfo(root).isWritable() || !info.open(QIODevice::ReadOnly | QIODevice::Text))
            continue;
        const QStringList lines = QString::fromLatin1(info.read(4096)).split(u'\n');
        for (const QString &line : lines) {
            if (line.startsWith(u"Board-ID:"_s) && boardIds(mcuId).contains(line.mid(9).trimmed())) {
                found << root;
                break;
            }
        }
    }
    return found;
}

QStringList FirmwareFlasher::unmountedUf2Drives(const QString &mcuId)
{
    QStringList devices;
    if (!isPico(mcuId))
        return devices;
#ifdef Q_OS_LINUX // elsewhere the system mounts every drive
    QProcess lsblk;
    lsblk.start(u"lsblk"_s, {u"-nrpo"_s, u"NAME,LABEL,MOUNTPOINT"_s});
    if (!lsblk.waitForFinished(1000))
        return devices;
    const QStringList lines = QString::fromUtf8(lsblk.readAllStandardOutput()).split(u'\n');
    for (const QString &line : lines) {
        const QStringList columns = line.split(u' ');
        // The boot ROMs use the Board-ID as label
        if (boardIds(mcuId).contains(columns.value(1)) && columns.value(2).isEmpty())
            devices << columns.at(0);
    }
#endif
    return devices;
}

bool FirmwareFlasher::isRunning() const
{
    return m_process != nullptr || m_uf2 != Uf2Step::Idle || m_portStep != PortStep::Idle;
}

void FirmwareFlasher::setPortTimeout(int ms)
{
    m_portTimeout = ms;
}

void FirmwareFlasher::setUf2Timeout(int ms)
{
    m_uf2Timeout = ms;
}

QString FirmwareFlasher::reconnectPort() const
{
    return m_reconnectPort;
}

bool FirmwareFlasher::startUf2(const QString &mcuId, const QString &port, const QString &file)
{
    if (isRunning() || !isUf2(mcuId) || file.isEmpty())
        return false;
    m_cancelled = false;
    m_uf2SyncFailed = false;
    m_uf2Mcu = mcuId;
    m_uf2Port = usablePort(mcuId, port);
    m_uf2File = file;
    m_uf2Serial = findPort(m_uf2Port).serial;
    m_uf2OtherDrives.clear();
    m_uf2Unmounted = 0;
    m_reconnectPort.clear();
    m_uf2Image.clear();
    m_uf2Written = 0;
    if (!m_uf2Timer) {
        m_uf2Timer = new QTimer(this);
        connect(m_uf2Timer, &QTimer::timeout, this, &FirmwareFlasher::uf2Tick);
    }
    m_uf2 = Uf2Step::Start;
    emit runningChanged(true);
    m_uf2Timer->start(0);
    return true;
}

void FirmwareFlasher::uf2Tick()
{
    switch (m_uf2) {
    case Uf2Step::Idle:
        m_uf2Timer->stop();
        return;
    case Uf2Step::Start: {
        QFile in(m_uf2File);
        if (!in.open(QIODevice::ReadOnly)) {
            finishUf2(false, tr("%1 could not be read: %2")
                                 .arg(QDir::toNativeSeparators(m_uf2File), in.errorString()));
            return;
        }
        QString problem;
        m_uf2Image = toUf2(m_uf2Mcu, in.readAll(), &problem);
        if (m_uf2Image.isEmpty()) {
            finishUf2(false, problem);
            return;
        }
        // Board on the port still runs: foreign drives
        if (!m_uf2Port.isEmpty())
            m_uf2OtherDrives = findUf2Drives(m_uf2Mcu) + unmountedUf2Drives(m_uf2Mcu);
        for (const QString &other : std::as_const(m_uf2OtherDrives))
            //: %1 = drive, %2 = serial port
            emit outputLine(tr("Boot loader drive %1 belongs to another board than the one on "
                               "%2; it is not used.")
                                .arg(QDir::toNativeSeparators(other), m_uf2Port));
        const Uf2Board *board = findUf2Board(m_uf2Mcu);
        if (!m_uf2Port.isEmpty()) {
            emit step(tr("Restart the controller into its boot loader"));
            // arduino-pico, ArduinoCore-samd: 1200 baud with DTR off
            const QString error = board && !board->touch ? askBootLoader(m_uf2Port) : touch1200(m_uf2Port);
            if (!error.isEmpty())
                emit outputLine(tr("%1 could not be opened for the boot loader reset: %2")
                                    .arg(m_uf2Port, error));
        }
        emit step(tr("Wait for the boot loader drive"));
        m_uf2Clock.start();
        m_uf2 = Uf2Step::WaitDrive;
        m_uf2Timer->start(200);
        return;
    }
    case Uf2Step::WaitDrive: {
        QStringList drives = findUf2Drives(m_uf2Mcu);
        drives.removeIf([this](const QString &d) {
            // Seen before it was mounted: by its device file
            return m_uf2OtherDrives.contains(d)
                   || m_uf2OtherDrives.contains(QString::fromLocal8Bit(QStorageInfo(d).device()));
        });
        if (drives.size() > 1) {
            //: %1 = drives
            finishUf2(false, tr("Several boot loader drives fit: %1. Leave only the board to be "
                                "flashed in its boot loader.")
                                 .arg(QDir::toNativeSeparators(drives.join(u", "_s))));
            return;
        }
        const QString drive = drives.value(0);
        if (drive.isEmpty()) {
            if (m_uf2Clock.elapsed() <= m_uf2Timeout) {
                mountUf2Drive();
                return;
            }
            if (findUf2Board(m_uf2Mcu))
                finishUf2(false, tr("No boot loader drive of the %1 found. Press the reset "
                                    "button twice quickly, wait until its drive appears (on "
                                    "Linux it must be mounted) and flash again.")
                                     .arg(chipName(m_uf2Mcu)));
            else if (m_uf2Mcu.startsWith("rp2040_"_L1))
                finishUf2(false, tr("No boot loader drive of the %1 found. Hold BOOT while "
                                    "connecting USB, or hold BOOT and press RESET, wait until "
                                    "its drive appears (on Linux it must be mounted) and flash "
                                    "again.")
                                     .arg(chipName(m_uf2Mcu)));
            else
                finishUf2(false, tr("No boot loader drive of the %1 found. Hold BOOTSEL while "
                                    "plugging the board in, wait until its drive appears (on "
                                    "Linux it must be mounted) and flash again.")
                                     .arg(chipName(m_uf2Mcu)));
            return;
        }
        m_portsInBootLoader = portNames();
        m_uf2Target = QDir(drive).filePath(u"OmniSpool.uf2"_s);
        emit outputLine(tr("Boot loader drive: %1").arg(QDir::toNativeSeparators(drive)));
        emit step(tr("Write the firmware"));
        m_uf2 = Uf2Step::Write;
        m_uf2Timer->start(0);
        return;
    }
    case Uf2Step::Write: {
        if (!m_uf2Out) {
            m_uf2Out = new QFile(m_uf2Target, this);
            if (!m_uf2Out->open(QIODevice::WriteOnly)) {
                finishUf2(false, tr("Writing to %1 failed: %2")
                                     .arg(QDir::toNativeSeparators(m_uf2Target),
                                          m_uf2Out->errorString()));
                return;
            }
        }
        const QByteArray chunk = m_uf2Image.mid(m_uf2Written, Uf2Chunk);
        const bool last = m_uf2Written + chunk.size() >= m_uf2Image.size();
        // Sync per chunk: real progress, no long freeze
        const bool written = m_uf2Out->write(chunk) == chunk.size();
        const bool synced = written && syncToDisk(*m_uf2Out);
        if (!written || (!synced && !last)) {
            const QString why = m_uf2Out->error() != QFileDevice::NoError
                                    ? m_uf2Out->errorString()
                                    : qt_error_string();
            finishUf2(false, tr("Writing to %1 failed: %2")
                                 .arg(QDir::toNativeSeparators(m_uf2Target), why));
            return;
        }
        m_uf2Written += chunk.size();
        emit progress(int(m_uf2Written * 100 / m_uf2Image.size()));
        if (!last)
            return;
        // The boot loader restarts after the last block
        m_uf2SyncFailed = !synced;
        if (!synced)
            emit outputLine(tr("The drive reported an error after the last block; the board "
                               "may already have restarted."));
        m_uf2Out->close();
        delete m_uf2Out;
        m_uf2Out = nullptr;
        emit step(tr("Wait for the chip to reconnect"));
        m_uf2Clock.restart();
        m_uf2 = Uf2Step::WaitPort;
        m_uf2Timer->start(200);
        return;
    }
    case Uf2Step::WaitPort: {
        const Uf2Board *board = findUf2Board(m_uf2Mcu);
        for (const Port &p : ports()) {
            const bool fresh = !m_portsInBootLoader.contains(p.name);
            // Maker boards: boot loader port has its own PID
            const bool sketch = !board || (p.vid == board->vid && p.pid == board->pid);
            const bool same = !sketch ? false
                              : m_uf2Serial.isEmpty()
                                  ? fresh && (p.name == m_uf2Port
                                              || p.vid == (board ? board->vid : RaspberryPiVid))
                                  : p.serial == m_uf2Serial && (fresh || !board);
            if (same) {
                m_reconnectPort = p.name;
                finishUf2(true, {});
                return;
            }
        }
        if (m_uf2Clock.elapsed() > m_uf2Timeout) {
            // Error and no restart: not written
            if (m_uf2SyncFailed) {
                finishUf2(false, tr("The drive reported an error after the last block and the "
                                    "board did not come back; the firmware is probably not "
                                    "written."));
                return;
            }
            emit outputLine(tr("The reader did not come back as a serial port; connect it "
                               "manually."));
            finishUf2(true, {});
        }
        return;
    }
    }
}

// E.g. a locked desktop mounts nothing
void FirmwareFlasher::mountUf2Drive()
{
    QStringList devices = unmountedUf2Drives(m_uf2Mcu);
    devices.removeIf([this](const QString &d) { return m_uf2OtherDrives.contains(d); });
    // Every 2 s, so the desktop comes first
    m_uf2Unmounted = devices.size() == 1 ? m_uf2Unmounted + 1 : 0;
    if (m_uf2Unmounted == 0 || m_uf2Unmounted % 10 != 0)
        return;
    QProcess udisks;
    udisks.setProgram(u"udisksctl"_s);
    udisks.setArguments({u"mount"_s, u"-b"_s, devices.at(0), u"--no-user-interaction"_s});
    // Not into the output of omnispool-cli
    udisks.setStandardOutputFile(QProcess::nullDevice());
    udisks.setStandardErrorFile(QProcess::nullDevice());
    udisks.startDetached(); // the next ticks look for the drive
}

void FirmwareFlasher::finishUf2(bool ok, const QString &error)
{
    m_uf2Timer->stop();
    delete m_uf2Out;
    m_uf2Out = nullptr;
    m_uf2 = Uf2Step::Idle;
    m_uf2Image.clear();
    emit runningChanged(false);
    emit finished(ok, error);
}

bool FirmwareFlasher::startTool(const QString &mcuId, const QString &port, const QString &file,
                                const QString &program)
{
    const PortBoard *b = findPortBoard(mcuId);
    if (!b) {
        const QString location = port.isEmpty() ? QString() : portLocation(port);
        if (isRunning())
            return false;
        m_parts = std::make_unique<QTemporaryDir>();
        return start(program, keepSettings(mcuId, arguments(mcuId, location, file, program), m_parts->path()),
                     fallbackArguments(mcuId, location, file, program));
    }
    if (isRunning() || program.isEmpty() || file.isEmpty() || (b->touch && port.isEmpty()))
        return false;
    m_cancelled = false;
    m_portMcu = mcuId;
    m_portFile = file;
    m_portProgram = program;
    m_portOriginal = usablePort(mcuId, port);
    m_portSerial = findPort(m_portOriginal).serial;
    m_portsInBootLoader = b->bootPid == AnyPid ? portKeys() : portNames();
    m_bootKey.clear();
    m_reconnectPort.clear();
    if (!m_portTimer) {
        m_portTimer = new QTimer(this);
        connect(m_portTimer, &QTimer::timeout, this, &FirmwareFlasher::portTick);
    }
    m_portStep = b->touch ? PortStep::WaitBoot : PortStep::Tool;
    emit runningChanged(true);
    if (b->touch) {
        emit step(tr("Restart the controller into its boot loader"));
        if (const QString error = touch1200(port); !error.isEmpty()) {
            finishPort(false, tr("%1 could not be opened for the boot loader reset: %2")
                                  .arg(port, error));
            return true;
        }
    }
    m_portClock.start();
    // Due: 16U2 erases and resets in about 0.5 s
    m_portTimer->start(b->touch ? (b->bootPid ? 200 : 1000) : 0);
    return true;
}

void FirmwareFlasher::portTick()
{
    const PortBoard *b = findPortBoard(m_portMcu);
    switch (m_portStep) {
    case PortStep::Idle:
        m_portTimer->stop();
        return;
    case PortStep::WaitBoot:
    case PortStep::Tool: {
        QString port = m_portOriginal;
        if (m_portStep == PortStep::WaitBoot && b->bootPid == AnyPid) {
            const QStringList now = portKeys();
            if (m_bootKey.isEmpty() || !now.contains(m_bootKey)) {
                m_bootKey.clear();
                for (const QString &key : now) {
                    if (!m_portsInBootLoader.contains(key))
                        m_bootKey = key;
                }
                m_portsInBootLoader = now;
                m_bootClock.start();
                if (!m_bootKey.isEmpty() || m_portClock.elapsed() <= m_portTimeout)
                    return;
                emit outputLine(tr("No boot loader port appeared; trying %1.").arg(port));
            } else if (m_bootClock.elapsed() < 1000) { // may vanish again
                return;
            } else {
                port = m_bootKey.section(u'|', 0, 0);
                emit outputLine(tr("Boot loader port: %1").arg(port));
            }
        } else if (m_portStep == PortStep::WaitBoot && b->bootPid) {
            port.clear();
            for (const Port &p : ports()) {
                if (p.vid == b->vid && p.pid == b->bootPid)
                    port = p.name;
            }
            if (port.isEmpty()) {
                if (m_portClock.elapsed() > m_portTimeout)
                    finishPort(false, tr("The boot loader did not appear as a serial port. "
                                         "Press the reset button twice quickly and flash "
                                         "again."));
                return;
            }
            emit outputLine(tr("Boot loader port: %1").arg(port));
        }
        m_portTimer->stop();
        m_portStep = PortStep::Tool;
        const QString location = port.isEmpty() ? QString() : portLocation(port);
        if (!start(m_portProgram, arguments(m_portMcu, location, m_portFile, m_portProgram)))
            finishPort(false, tr("%1 could not be started.")
                                  .arg(QFileInfo(m_portProgram).completeBaseName()));
        return;
    }
    case PortStep::WaitApp:
        for (const Port &p : ports()) {
            // DFU: only a new port
            const bool same = m_portOriginal.isEmpty() ? !m_portsInBootLoader.contains(p.name)
                                                       : m_portSerial.isEmpty() || p.serial == m_portSerial;
            const bool next = b->appPid == AnyPid
                                  ? !m_portsInBootLoader.contains(portKey(p))
                                  : p.vid == b->vid && p.pid == b->appPid && same;
            if (next) {
                m_reconnectPort = p.name;
                finishPort(true, {});
                return;
            }
        }
        if (m_portClock.elapsed() > m_portTimeout) {
            emit outputLine(tr("The reader did not come back as a serial port; connect it "
                               "manually."));
            finishPort(true, {});
        }
        return;
    }
}

// esptool is two processes; killed, the second goes on
void FirmwareFlasher::endProcess()
{
#ifdef Q_OS_WIN
    QProcess::startDetached(u"taskkill"_s, {u"/T"_s, u"/F"_s, u"/PID"_s, QString::number(m_process->processId())});
#else
    m_process->terminate();
#endif
    QTimer::singleShot(2000, m_process, &QProcess::kill);
}

void FirmwareFlasher::cancel()
{
    if (!isRunning())
        return;
    m_cancelled = true;
    if (m_process)
        endProcess(); // its finished() reports
    else if (m_uf2 != Uf2Step::Idle)
        finishUf2(false, tr("Cancelled."));
    else if (m_portStep != PortStep::Idle)
        finishPort(false, tr("Cancelled."));
}

void FirmwareFlasher::finishPort(bool ok, const QString &error)
{
    m_portTimer->stop();
    m_portStep = PortStep::Idle;
    emit runningChanged(false);
    emit finished(ok, error);
}

// Sketch port after the tool, else done
void FirmwareFlasher::processDone(bool ok, const QString &error)
{
    if (m_portStep == PortStep::Tool) {
        const PortBoard *b = findPortBoard(m_portMcu);
        if (ok && b && b->appPid) {
            emit step(tr("Wait for the chip to reconnect"));
            m_portStep = PortStep::WaitApp;
            m_portClock.restart();
            m_portTimer->start(200);
            return;
        }
        m_portStep = PortStep::Idle;
    }
    m_parts.reset();
    emit runningChanged(false);
    emit finished(ok, error);
}

bool FirmwareFlasher::start(const QString &program, const QStringList &arguments,
                            const QStringList &fallback)
{
    const bool inSequence = m_portStep == PortStep::Tool;
    if ((isRunning() && !(inSequence && !m_process)) || program.isEmpty() || arguments.isEmpty())
        return false;
    if (!inSequence) {
        m_reconnectPort.clear();
        m_cancelled = false;
    }
    m_program = program;
    m_fallback = fallback;
    const QString name = QFileInfo(program).completeBaseName();
    m_buffer.clear();
    m_lastLine.clear();
    m_errorLine.clear();
    m_process = new QProcess(this);
    m_process->setProcessChannelMode(QProcess::MergedChannels);
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(u"NO_COLOR"_s, u"1"_s);
    m_process->setProcessEnvironment(env);
    connect(m_process, &QProcess::readyReadStandardOutput, this, &FirmwareFlasher::readOutput);
    connect(m_process, &QProcess::finished, this, [this, name](int code, QProcess::ExitStatus status) {
        readOutput();
        m_buffer.append('\n');
        readOutput();
        const bool ok = status == QProcess::NormalExit && code == 0 && !m_cancelled;
        QString error;
        if (m_cancelled)
            error = tr("Cancelled.");
        else if (status != QProcess::NormalExit)
            error = tr("%1 crashed.").arg(name);
        else if (!ok && !m_errorLine.isEmpty())
            error = m_errorLine;
        else if (!ok)
            error = m_lastLine.isEmpty() ? tr("%1 ended with code %2.").arg(name).arg(code)
                                         : m_lastLine;
        m_process->deleteLater();
        m_process = nullptr;
        // Second try, e.g. Nano with the old boot loader
        if (!ok && !m_cancelled && status == QProcess::NormalExit && !m_fallback.isEmpty()) {
            emit outputLine(tr("%1 failed (%2); trying the older boot loader settings.")
                                .arg(name, error));
            emit runningChanged(false);
            start(m_program, std::exchange(m_fallback, {}));
            return;
        }
        processDone(ok, error);
    });
    connect(m_process, &QProcess::errorOccurred, this, [this, name](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart || !m_process)
            return;
        const QString text = m_process->errorString();
        m_process->deleteLater();
        m_process = nullptr;
        processDone(false, tr("%1 could not be started: %2").arg(name, text));
    });
    if (!inSequence)
        emit runningChanged(true);
    m_process->start(program, arguments);
    return true;
}

// Lines end with \n or \r
void FirmwareFlasher::readOutput()
{
    if (m_process)
        m_buffer.append(m_process->readAllStandardOutput());
    for (;;) {
        const qsizetype n = m_buffer.indexOf('\n');
        const qsizetype r = m_buffer.indexOf('\r');
        const qsizetype end = n < 0 ? r : r < 0 ? n : qMin(n, r);
        if (end < 0)
            return;
        const QString line = QString::fromUtf8(m_buffer.left(end)).trimmed();
        m_buffer.remove(0, end + 1);
        if (line.isEmpty())
            continue;
        const QString phase = stepText(line);
        if (!phase.isEmpty())
            emit step(phase);
        const int percent = progressPercent(line);
        if (percent >= 0) {
            emit progress(percent);
            continue;
        }
        m_lastLine = line;
        // esptool 5: "ERROR: A fatal error occurred: ..."
        if (line.startsWith(u"ERROR"_s) || line.contains(u"fatal error"_s, Qt::CaseInsensitive))
            m_errorLine = line;
        emit outputLine(line);
    }
}

#include "hardware.h"

using namespace Qt::StringLiterals;

namespace hw {

namespace {
// ESP32, RP2040, RP2350: one generic build per chip
struct ChipPins
{
    QString id;
    int count;                 // GPIO0 .. count-1
    QList<int> reserved;       // absent, flash, USB, UART0, input-only
    QList<QPair<int, char>> straps;
    int ss, sck, mosi, miso;   // core defaults (pins_arduino.h)
    int rst;
    int sda, scl;              // Wire defaults (pins_arduino.h)
};

// ESP-IDF v6.1.1 GPIO docs, datasheets section 3
const QList<ChipPins> &chipPins()
{
    static const QList<ChipPins> list = {
        {u"esp32"_s, 40, {1, 3, 6, 7, 8, 9, 10, 11, 16, 17, 20, 24, 28, 29, 30, 31,
                          34, 35, 36, 37, 38, 39},
         {{0, 'H'}, {12, 'L'}}, 5, 18, 23, 19, 4, 21, 22},
        {u"esp32s2"_s, 47, {19, 20, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 43, 44, 46},
         {{0, 'H'}, {45, 'L'}}, 34, 36, 35, 37, 4, 8, 9},
        {u"esp32s3"_s, 49, {19, 20, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35,
                            36, 37, 43, 44},
         {{0, 'H'}, {45, 'L'}}, 10, 12, 11, 13, 4, 8, 9},
        {u"esp32c3"_s, 22, {12, 13, 14, 15, 16, 17, 18, 19, 20, 21},
         {{2, 'H'}, {9, 'H'}}, 7, 4, 6, 5, 3, 8, 9},
        {u"esp32c5"_s, 29, {11, 12, 13, 14, 16, 17, 18, 19, 20, 21, 22},
         {{28, 'H'}}, 6, 10, 8, 9, 4, 0, 1},
        {u"esp32c6"_s, 31, {12, 13, 14, 16, 17, 24, 25, 26, 27, 28, 29, 30},
         {{9, 'H'}}, 18, 21, 19, 20, 3, 23, 22},
        {u"esp32h2"_s, 28, {7, 15, 16, 17, 18, 19, 20, 21, 23, 24, 26, 27},
         {{9, 'H'}}, 0, 10, 25, 11, 4, 12, 22},
        {u"esp32p4"_s, 55, {24, 25, 37, 38},
         {{35, 'H'}}, 26, 36, 32, 33, 4, 7, 8},
        {u"esp32s31"_s, 62, {26, 27, 28, 29, 30, 31, 32, 41, 58, 59},
         {{61, 'H'}}, 37, 40, 38, 39, 4, 2, 3},
        // pico-sdk 2.3.1 boards pico*.h: GP23-25, 29 on the board
        {u"rp2040"_s, 30, {23, 24, 25, 29}, {}, 17, 18, 19, 16, 20, 4, 5},
        {u"rp2350"_s, 30, {23, 24, 25, 29}, {}, 17, 18, 19, 16, 20, 4, 5},
    };
    return list;
}

// Arduino boards: pin numbers as printed (D, A)
struct ArduinoPins
{
    QString id;
    int digital;             // D0 .. digital-1
    int analog, analogCount; // A0 = analog
    QList<int> reserved;     // UART of the USB bridge
    QList<QPair<int, QString>> icsp; // SPI only on the ICSP header
    int ss, sck, mosi, miso, rst;
    int sda = -1, scl = -1;  // I2C reader only with cfgset
};

// Core variants pins_arduino.h; SS/RST as the MFRC522 library
const QList<ArduinoPins> &arduinoPins()
{
    static const QList<ArduinoPins> list = {
        {u"avr"_s, 14, 14, 6, {0, 1}, {}, 10, 13, 11, 12, 9},
        {u"atmega2560"_s, 54, 54, 16, {0, 1}, {}, 53, 52, 51, 50, 5},
        {u"atmega32u4"_s, 14, 18, 6, {}, {{14, u"ICSP-1"_s}, {15, u"ICSP-3"_s}, {16, u"ICSP-4"_s}},
         10, 15, 16, 14, 9},
        {u"atmega4809"_s, 14, 14, 8, {}, {}, 10, 13, 11, 12, 9},
        {u"ra4m1"_s, 14, 14, 6, {}, {}, 10, 13, 11, 12, 9, 18, 19},
        {u"ra4m1_wifi"_s, 14, 14, 6, {}, {}, 10, 13, 11, 12, 9, 18, 19},
    };
    return list;
}

const ArduinoPins *findArduino(const QString &mcuId)
{
    for (const ArduinoPins &a : arduinoPins()) {
        if (a.id == mcuId)
            return &a;
    }
    return nullptr;
}

const ChipPins *findChip(const QString &mcuId)
{
    for (const ChipPins &c : chipPins()) {
        if (c.id == mcuId)
            return &c;
    }
    return nullptr;
}
} // namespace

const QList<Vendor> &vendors()
{
    // Arduino boards: chips of Microchip and Renesas
    static const QList<Vendor> list = {
        {u"espressif"_s, u"Espressif"_s, {}},
        {u"raspberrypi"_s, u"Raspberry Pi"_s, {}},
        {u"microchip"_s, u"Microchip"_s, u"Arduino Uno, Nano, Mega \u2026"_s},
        {u"renesas"_s, u"Renesas"_s, u"Arduino Uno R4"_s},
        {u"st"_s, u"STMicroelectronics"_s, {}},
    };
    return list;
}

const QList<Mcu> &mcus()
{
    // id, Name, Hersteller, Firmware vorhanden, WLAN, Bluetooth, experimentell
    // ESP32 radios: SOC_*_SUPPORTED in soc_caps.h
    static const QList<Mcu> list = {
        {u"esp8266_d1mini"_s, u"ESP8266 (NodeMCU / D1 mini)"_s, u"espressif"_s, true, true, false},
        {u"esp32"_s, u"ESP32"_s, u"espressif"_s, true, true, true, true},
        {u"esp32s2"_s, u"ESP32-S2"_s, u"espressif"_s, true, true, false, true},
        {u"esp32s3"_s, u"ESP32-S3"_s, u"espressif"_s, true, true, true, true},
        {u"esp32c3"_s, u"ESP32-C3"_s, u"espressif"_s, true, true, true, true},
        {u"esp32c5"_s, u"ESP32-C5"_s, u"espressif"_s, true, true, true, true},
        {u"esp32c6"_s, u"ESP32-C6"_s, u"espressif"_s, true, true, true, true},
        {u"esp32h2"_s, u"ESP32-H2"_s, u"espressif"_s, true, false, true, true},
        {u"esp32p4"_s, u"ESP32-P4"_s, u"espressif"_s, true, false, false, true},
        {u"esp32s31"_s, u"ESP32-S31"_s, u"espressif"_s, true, true, true, true},
        {u"rp2040"_s, u"RP2040 (Pico / Pico W)"_s, u"raspberrypi"_s, true, true, true, true},
        {u"rp2350"_s, u"RP2350 (Pico 2 / Pico 2 W)"_s, u"raspberrypi"_s, true, true, true, true},
        // Arduino boards; Uno R4 WiFi radio: ESP32-S3 module
        {u"avr"_s, u"ATmega328P (Arduino Uno / Nano)"_s, u"microchip"_s, true, false, false, true},
        {u"atmega2560"_s, u"ATmega2560 (Arduino Mega 2560)"_s, u"microchip"_s, true, false, false, true},
        {u"atmega32u4"_s, u"ATmega32U4 (Arduino Leonardo)"_s, u"microchip"_s, true, false, false, true},
        {u"atmega4809"_s, u"ATmega4809 (Arduino Nano Every)"_s, u"microchip"_s, true, false, false, true},
        {u"ra4m1"_s, u"RA4M1 (Arduino Uno R4 Minima)"_s, u"renesas"_s, true, false, false, true},
        {u"ra4m1_wifi"_s, u"RA4M1 (Arduino Uno R4 WiFi)"_s, u"renesas"_s, true, true, true, true},
    };
    return list;
}

const QList<Reader> &readers()
{
    // id, Name, Firmware vorhanden, PC-Geraet
    static const QList<Reader> list = {
        // MFRC522 I2C address with EA LOW: 0101xxx (Rev. 3.9 8.1.4.4)
        {u"rc522"_s, u"RC522 (MFRC522)"_s, true, false, BusSpi | BusI2c,
         {0x28, 0x29, 0x2A, 0x2B, 0x2C, 0x2D, 0x2E, 0x2F}},
        {u"rfid2"_s, u"M5Stack RFID2 (WS1850S, I\u00B2C)"_s, true, false, BusI2c, {0x28}},
        {u"pn532"_s, u"PN532"_s, false, false, BusSpi | BusI2c},
        {u"pn5180"_s, u"PN5180 (NFC-V)"_s, false, false, BusSpi},
        {u"pn7150"_s, u"PN7150 (NFC-V)"_s, false, false, BusI2c},
        {u"acr122u"_s, u"ACR122U (USB)"_s, false, true, 0},
        {u"proxmark3"_s, u"Proxmark3 Easy (USB)"_s, false, true, 0},
        {u"chameleon"_s, u"Chameleon Ultra (USB/BLE)"_s, false, true, 0},
    };
    return list;
}

QList<BoardPin> boardPins(const QString &mcuId)
{
    // RX/TX fehlen: belegt durch USB-Seriell
    if (mcuId == u"esp8266_d1mini") {
        return {{u"D0"_s, 16, 0}, {u"D1"_s, 5, 0},  {u"D2"_s, 4, 0},
                {u"D3"_s, 0, 'H'}, {u"D4"_s, 2, 'H'}, {u"D5"_s, 14, 0},
                {u"D6"_s, 12, 0}, {u"D7"_s, 13, 0}, {u"D8"_s, 15, 'L'}};
    }
    QList<BoardPin> pins;
    if (const ArduinoPins *a = findArduino(mcuId)) {
        for (int d = 0; d < a->digital; ++d) {
            if (!a->reserved.contains(d))
                pins.append({u"D%1"_s.arg(d), d, 0});
        }
        for (int i = 0; i < a->analogCount; ++i)
            pins.append({u"A%1"_s.arg(i), a->analog + i, 0});
        for (const auto &p : a->icsp)
            pins.append({p.second, p.first, 0});
        return pins;
    }
    if (const ChipPins *c = findChip(mcuId)) {
        for (int gpio = 0; gpio < c->count; ++gpio) {
            if (c->reserved.contains(gpio))
                continue;
            char strap = 0;
            for (const auto &s : c->straps) {
                if (s.first == gpio)
                    strap = s.second;
            }
            pins.append({QString(), gpio, strap});
        }
    }
    return pins;
}

// Drivers exist for the MFRC522 family only
QList<PinRole> readerPins(const QString &mcuId, const QString &readerId, int bus)
{
    const Reader *reader = nullptr;
    for (const Reader &r : readers()) {
        if (r.id == readerId)
            reader = &r;
    }
    if (!reader || reader->pcDevice || (readerId != u"rc522" && readerId != u"rfid2"))
        return {};
    if (bus == 0)
        bus = (reader->buses & BusSpi) ? BusSpi : BusI2c;
    if (!(reader->buses & bus))
        return {};
    const bool d1mini = mcuId == u"esp8266_d1mini";
    const ChipPins *c = findChip(mcuId);
    const ArduinoPins *a = findArduino(mcuId);
    if (bus == BusSpi) {
        if (d1mini)
            return {{u"SDA / SS"_s, 15, false}, {u"RST"_s, 0, false},
                    {u"SCK"_s, 14, true}, {u"MOSI"_s, 13, true}, {u"MISO"_s, 12, true}};
        if (a)
            return {{u"SDA / SS"_s, a->ss, false}, {u"RST"_s, a->rst, false},
                    {u"SCK"_s, a->sck, true}, {u"MOSI"_s, a->mosi, true}, {u"MISO"_s, a->miso, true}};
        if (c)
            return {{u"SDA / SS"_s, c->ss, false}, {u"RST"_s, c->rst, false},
                    {u"SCK"_s, c->sck, true}, {u"MOSI"_s, c->mosi, true}, {u"MISO"_s, c->miso, true}};
        return {};
    }
    // Wire defaults; the firmware moves them on ESP and RP2040
    const int sda = d1mini ? 4 : c ? c->sda : a ? a->sda : -1;
    const int scl = d1mini ? 5 : c ? c->scl : a ? a->scl : -1;
    if (sda < 0)
        return {};
    const bool fixed = !d1mini && !c;
    QList<PinRole> roles{{u"SDA"_s, sda, fixed}, {u"SCL"_s, scl, fixed}};
    if (readerId == u"rc522")
        roles.append({u"RST"_s, d1mini ? 0 : c ? c->rst : a->rst, false});
    return roles;
}

QString pinLabel(const QString &mcuId, int gpio)
{
    const bool arduino = findArduino(mcuId) != nullptr;
    for (const BoardPin &p : boardPins(mcuId)) {
        if (p.gpio == gpio && !p.label.isEmpty())
            return arduino ? u"%1 (%2)"_s.arg(p.label).arg(gpio)
                           : u"%1 (GPIO%2)"_s.arg(p.label).arg(gpio);
    }
    return arduino ? QString::number(gpio) : u"GPIO%1"_s.arg(gpio);
}

// Format of the firmware's cfgset "reader" (PROTOCOL.md)
QString readerSetting(const QString &mcuId, const QString &readerId, int bus, int i2cAddress,
                      const QHash<QString, int> &pins)
{
    if (readerPins(mcuId, readerId, bus).isEmpty())
        return {};
    if (bus == BusSpi)
        return u"mfrc522,spi,ss=%1,rst=%2"_s.arg(pins.value(u"SDA / SS"_s, -1))
            .arg(pins.value(u"RST"_s, -1));
    QString value = u"mfrc522,i2c"_s;
    // The core's pins need no mention
    int sda = -1, scl = -1;
    for (const PinRole &r : readerPins(mcuId, readerId, bus)) {
        if (r.role == u"SDA")
            sda = r.defaultGpio;
        if (r.role == u"SCL")
            scl = r.defaultGpio;
    }
    if (pins.value(u"SDA"_s, sda) != sda || pins.value(u"SCL"_s, scl) != scl)
        value += u",sda=%1,scl=%2"_s.arg(pins.value(u"SDA"_s)).arg(pins.value(u"SCL"_s));
    value += u",addr=%1"_s.arg(i2cAddress);
    if (pins.contains(u"RST"_s))
        value += u",rst=%1"_s.arg(pins.value(u"RST"_s));
    return value;
}

// "ESP32-S3" -> "esp32s3"; empty if unknown
QString mcuForDevice(const QString &reported, quint16 usbProductId)
{
    if (reported.compare(u"ESP8266"_s, Qt::CaseInsensitive) == 0)
        return u"esp8266_d1mini"_s; // only ESP8266 board so far
    if (reported.compare(u"ATMEGA328P"_s, Qt::CaseInsensitive) == 0)
        return u"avr"_s;
    // Uno R4 WiFi: sketch 0x1002, boot loader 0x006D (boards.txt)
    if (reported.compare(u"RA4M1"_s, Qt::CaseInsensitive) == 0)
        return usbProductId == 0x1002 || usbProductId == 0x006D ? u"ra4m1_wifi"_s : u"ra4m1"_s;
    QString id = reported.toLower();
    id.remove(u'-');
    for (const Mcu &m : mcus()) {
        if (m.id == id && m.supported)
            return id;
    }
    return {};
}

} // namespace hw

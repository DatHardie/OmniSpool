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
};

// ESP-IDF v6.1.1 GPIO docs, datasheets section 3
const QList<ChipPins> &chipPins()
{
    static const QList<ChipPins> list = {
        {u"esp32"_s, 40, {1, 3, 6, 7, 8, 9, 10, 11, 16, 17, 20, 24, 28, 29, 30, 31,
                          34, 35, 36, 37, 38, 39},
         {{0, 'H'}, {12, 'L'}}, 5, 18, 23, 19, 4},
        {u"esp32s2"_s, 47, {19, 20, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 43, 44, 46},
         {{0, 'H'}, {45, 'L'}}, 34, 36, 35, 37, 4},
        {u"esp32s3"_s, 49, {19, 20, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35,
                            36, 37, 43, 44},
         {{0, 'H'}, {45, 'L'}}, 10, 12, 11, 13, 4},
        {u"esp32c3"_s, 22, {12, 13, 14, 15, 16, 17, 18, 19, 20, 21},
         {{2, 'H'}, {9, 'H'}}, 7, 4, 6, 5, 3},
        {u"esp32c5"_s, 29, {11, 12, 13, 14, 16, 17, 18, 19, 20, 21, 22},
         {{28, 'H'}}, 6, 10, 8, 9, 4},
        {u"esp32c6"_s, 31, {12, 13, 14, 16, 17, 24, 25, 26, 27, 28, 29, 30},
         {{9, 'H'}}, 18, 21, 19, 20, 3},
        {u"esp32h2"_s, 28, {7, 15, 16, 17, 18, 19, 20, 21, 23, 24, 26, 27},
         {{9, 'H'}}, 0, 10, 25, 11, 4},
        {u"esp32p4"_s, 55, {24, 25, 37, 38},
         {{35, 'H'}}, 26, 36, 32, 33, 4},
        {u"esp32s31"_s, 62, {26, 27, 28, 29, 30, 31, 32, 41, 58, 59},
         {{61, 'H'}}, 37, 40, 38, 39, 4},
        // pico-sdk 2.3.1 boards pico*.h: GP23-25, 29 on the board
        {u"rp2040"_s, 30, {23, 24, 25, 29}, {}, 17, 18, 19, 16, 20},
        {u"rp2350"_s, 30, {23, 24, 25, 29}, {}, 17, 18, 19, 16, 20},
    };
    return list;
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
    // id, Name, Hersteller, Firmware vorhanden, WLAN, Bluetooth, eingeschraenkt, experimentell
    // ESP32 radios: SOC_*_SUPPORTED in soc_caps.h
    static const QList<Mcu> list = {
        {u"esp8266_d1mini"_s, u"ESP8266 (Wemos/LOLIN D1 mini)"_s, u"espressif"_s, true, true, false, false},
        {u"esp32"_s, u"ESP32"_s, u"espressif"_s, true, true, true, false, true},
        {u"esp32s2"_s, u"ESP32-S2"_s, u"espressif"_s, true, true, false, false, true},
        {u"esp32s3"_s, u"ESP32-S3"_s, u"espressif"_s, true, true, true, false, true},
        {u"esp32c3"_s, u"ESP32-C3"_s, u"espressif"_s, true, true, true, false, true},
        {u"esp32c5"_s, u"ESP32-C5"_s, u"espressif"_s, true, true, true, false, true},
        {u"esp32c6"_s, u"ESP32-C6"_s, u"espressif"_s, true, true, true, false, true},
        {u"esp32h2"_s, u"ESP32-H2"_s, u"espressif"_s, true, false, true, false, true},
        {u"esp32p4"_s, u"ESP32-P4"_s, u"espressif"_s, true, false, false, false, true},
        {u"esp32s31"_s, u"ESP32-S31"_s, u"espressif"_s, true, true, true, false, true},
        {u"rp2040"_s, u"RP2040 (Pico / Pico W)"_s, u"raspberrypi"_s, true, true, true, false, true},
        {u"rp2350"_s, u"RP2350 (Pico 2 / Pico 2 W)"_s, u"raspberrypi"_s, true, true, true, false, true},
        // Planned: Arduino boards
        {u"avr"_s, u"ATmega328P (Arduino Uno / Nano)"_s, u"microchip"_s, false, false, false, true},
        {u"atmega2560"_s, u"ATmega2560 (Arduino Mega 2560)"_s, u"microchip"_s, false, false, false, false},
        {u"atmega32u4"_s, u"ATmega32U4 (Arduino Leonardo)"_s, u"microchip"_s, false, false, false, false},
        {u"atmega4809"_s, u"ATmega4809 (Arduino Nano Every)"_s, u"microchip"_s, false, false, false, false},
        {u"ra4m1"_s, u"RA4M1 (Arduino Uno R4 Minima / WiFi)"_s, u"renesas"_s, false, false, false, false},
    };
    return list;
}

const QList<Reader> &readers()
{
    // id, Name, Firmware vorhanden, PC-Geraet
    static const QList<Reader> list = {
        {u"rc522"_s, u"RC522 (MFRC522, SPI)"_s, true, false},
        {u"pn532"_s, u"PN532"_s, false, false},
        {u"pn5180"_s, u"PN5180 (NFC-V)"_s, false, false},
        {u"pn7150"_s, u"PN7150 (NFC-V)"_s, false, false},
        {u"acr122u"_s, u"ACR122U (USB)"_s, false, true},
        {u"proxmark3"_s, u"Proxmark3 Easy (USB)"_s, false, true},
        {u"chameleon"_s, u"Chameleon Ultra (USB/BLE)"_s, false, true},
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

QList<PinRole> readerPins(const QString &mcuId, const QString &readerId)
{
    if (mcuId == u"esp8266_d1mini" && readerId == u"rc522") {
        return {{u"SDA / SS"_s, 15, false}, {u"RST"_s, 0, false},
                {u"SCK"_s, 14, true}, {u"MOSI"_s, 13, true}, {u"MISO"_s, 12, true}};
    }
    const ChipPins *c = findChip(mcuId);
    if (c && readerId == u"rc522") {
        return {{u"SDA / SS"_s, c->ss, false}, {u"RST"_s, c->rst, false},
                {u"SCK"_s, c->sck, true}, {u"MOSI"_s, c->mosi, true}, {u"MISO"_s, c->miso, true}};
    }
    return {};
}

QString pinLabel(const QString &mcuId, int gpio)
{
    for (const BoardPin &p : boardPins(mcuId)) {
        if (p.gpio == gpio && !p.label.isEmpty())
            return u"%1 (GPIO%2)"_s.arg(p.label).arg(gpio);
    }
    return u"GPIO%1"_s.arg(gpio);
}

// "ESP32-S3" -> "esp32s3"; empty if unknown
QString mcuForDevice(const QString &reported)
{
    if (reported.compare(u"ESP8266"_s, Qt::CaseInsensitive) == 0)
        return u"esp8266_d1mini"_s; // only ESP8266 board so far
    QString id = reported.toLower();
    id.remove(u'-');
    for (const Mcu &m : mcus()) {
        if (m.id == id && m.supported)
            return id;
    }
    return {};
}

} // namespace hw

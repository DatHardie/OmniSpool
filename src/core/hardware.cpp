#include "hardware.h"

#include "protocol.h"

#include <QCoreApplication>

using namespace Qt::StringLiterals;

namespace hw {

namespace {

// The sidebar shows them: its context
struct Notes
{
    Q_DECLARE_TR_FUNCTIONS(ReaderPanel)
};

} // namespace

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

// Boards with a reader connector: labels, pin numbers
struct ConnectorBoard
{
    QString id;
    QString chip;                    // "mcu" of the firmware
    QList<QPair<QString, int>> pins; // header pins
    int ss, rst, sck, mosi, miso, sda, scl;
    quint16 vid;
    QList<quint16> pids;             // sketch ports
    BoardInfo info = {};
};

// Core variants (variant.cpp) and the makers' pinout pages
const QList<ConnectorBoard> &connectorBoards()
{
    static const QList<ConnectorBoard> list = {
        // Toolhead boards: connector pin and MCU pin, -1: no bus
        // arduino-pico "generic": 2e8a:f00a
        {u"rp2040_mellow_sb2040_v3"_s, u"RP2040"_s, {{u"JP12-3"_s, 6}, {u"JP12-2"_s, 7}},
         -1, -1, -1, -1, -1, 6, 7, 0x2e8a, {0xf00a}, {3300, 0, {}}},
        {u"rp2040_mellow_sb2040_v1"_s, u"RP2040"_s, {{u"JP7-2"_s, 16}, {u"JP7-1"_s, 17}},
         -1, -1, -1, -1, -1, 16, 17, 0x2e8a, {0xf00a}, {5000, FanBoard, {}}},
        {u"rp2040_mellow_sht36_v3"_s, u"RP2040"_s, {{u"CN2-3"_s, 18}, {u"CN2-2"_s, 19}},
         -1, -1, -1, -1, -1, 18, 19, 0x2e8a, {0xf00a}, {5000, 0, {}}},
        {u"rp2040_ldo_nitehawk_sb_v1"_s, u"RP2040"_s, {{u"SU"_s, 2}, {u"FS"_s, 3}},
         -1, -1, -1, -1, -1, 2, 3, 0x2e8a, {0xf00a}, {3300, Needs24V | SolderPads, {}}},
        {u"rp2040_btt_sb2209_usb"_s, u"RP2040"_s, {{u"P9-4"_s, 28}, {u"P9-3"_s, 29}},
         -1, -1, -1, -1, -1, 28, 29, 0x2e8a, {0xf00a}, {5000, Needs24V | Logic5V, {}}},
        {u"rp2040_mks_thr"_s, u"RP2040"_s,
         {{u"T1"_s, 16}, {u"T2"_s, 17}, {u"T3"_s, 18}, {u"T4"_s, 19}, {u"T5"_s, 22}, {u"T6"_s, 23}},
         17, 22, 18, 19, 16, 22, 23, 0x2e8a, {0xf00a}, {0, SolderPads, u"J1 USBPWR"_s}},
        // ES3C40P: no USB ID, generic S3 shares 303a:1001
        {u"esp32s3_lcdwiki_es3c40p"_s, u"ESP32-S3"_s,
         // IO3 first: IRQ there, the firmware never drives it
         {{u"IIC_SDA"_s, 16}, {u"IIC_SCL"_s, 15}, {u"IO3"_s, 3}, {u"IO2"_s, 2}, {u"IO14"_s, 14},
          {u"IO21"_s, 21}},
         21, -1, 14, 2, 3, 16, 15, 0, {}, {0, DisplayBoard | BoardImage, {}}},
    };
    return list;
}

const ConnectorBoard *findConnectorBoard(const QString &mcuId)
{
    for (const ConnectorBoard &b : connectorBoards()) {
        if (b.id == mcuId)
            return &b;
    }
    return nullptr;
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
        {u"raspberrypi"_s, u"Raspberry Pi"_s, u"Pico, BTT, LDO, Mellow, MKS"_s},
        {u"microchip"_s, u"Microchip"_s, u"Arduino"_s},
        {u"renesas"_s, u"Renesas"_s, u"Arduino Uno R4"_s},
    };
    return list;
}

const QList<Mcu> &mcus()
{
    // id, name, vendor, supported, Wi-Fi, Bluetooth, experimental
    // ESP32 radios: SOC_*_SUPPORTED in soc_caps.h
    static const QList<Mcu> list = {
        {u"esp8266_d1mini"_s, u"ESP8266 (NodeMCU / D1 mini)"_s, u"espressif"_s, true, true, false},
        {u"esp32"_s, u"ESP32"_s, u"espressif"_s, true, true, true},
        {u"esp32s2"_s, u"ESP32-S2"_s, u"espressif"_s, true, true, false, true},
        {u"esp32s3"_s, u"ESP32-S3"_s, u"espressif"_s, true, true, true, true},
        {u"esp32c3"_s, u"ESP32-C3"_s, u"espressif"_s, true, true, true, true},
        {u"esp32c5"_s, u"ESP32-C5"_s, u"espressif"_s, true, true, true, true},
        {u"esp32c6"_s, u"ESP32-C6"_s, u"espressif"_s, true, true, true, true},
        {u"esp32h2"_s, u"ESP32-H2"_s, u"espressif"_s, true, false, true, true},
        {u"esp32p4"_s, u"ESP32-P4"_s, u"espressif"_s, true, true, false, true},
        {u"esp32s31"_s, u"ESP32-S31"_s, u"espressif"_s, true, true, true, true},
        {u"esp32s3_lcdwiki_es3c40p"_s, u"ESP32-S3 (LCDWIKI ES3C40P)"_s, u"espressif"_s, true, true, true},
        {u"rp2040"_s, u"RP2040 (Pico / Pico W)"_s, u"raspberrypi"_s, true, true, true},
        {u"rp2350"_s, u"RP2350 (Pico 2 / Pico 2 W)"_s, u"raspberrypi"_s, true, true, true, true},
        // Arduino boards; Uno R4 WiFi radio: ESP32-S3 module
        {u"avr"_s, u"ATmega328P (Arduino Uno / Nano)"_s, u"microchip"_s, true, false, false, true},
        {u"atmega2560"_s, u"ATmega2560 (Arduino Mega 2560)"_s, u"microchip"_s, true, false, false, true},
        {u"atmega32u4"_s, u"ATmega32U4 (Arduino Leonardo)"_s, u"microchip"_s, true, false, false, true},
        {u"atmega4809"_s, u"ATmega4809 (Arduino Nano Every)"_s, u"microchip"_s, true, false, false, true},
        {u"ra4m1"_s, u"RA4M1 (Arduino Uno R4 Minima)"_s, u"renesas"_s, true, false, false, true},
        {u"ra4m1_wifi"_s, u"RA4M1 (Arduino Uno R4 WiFi)"_s, u"renesas"_s, true, true, true, true},
        // Toolhead boards, used over USB
        {u"rp2040_mellow_sb2040_v3"_s, u"RP2040 (Mellow Fly SB2040 V3 / Pro V3)"_s, u"raspberrypi"_s, true, false, false, true},
        {u"rp2040_mellow_sb2040_v1"_s, u"RP2040 (Mellow Fly SB2040 V1 / V2 / Pro)"_s, u"raspberrypi"_s, true, false, false, true},
        {u"rp2040_mellow_sht36_v3"_s, u"RP2040 (Mellow Fly SHT36 V3)"_s, u"raspberrypi"_s, true, false, false, true},
        {u"rp2040_ldo_nitehawk_sb_v1"_s, u"RP2040 (LDO Nitehawk-SB V1)"_s, u"raspberrypi"_s, true, false, false, true},
        {u"rp2040_btt_sb2209_usb"_s, u"RP2040 (BTT EBB SB2209 USB)"_s, u"raspberrypi"_s, true, false, false, true},
        {u"rp2040_mks_thr"_s, u"RP2040 (MKS THR36 / THR42)"_s, u"raspberrypi"_s, true, false, false, true},
    };
    return list;
}

const QList<Reader> &readers()
{
    // id, name, supported, PC device
    static const QList<Reader> list = {
        // MFRC522 I2C address with EA LOW: 0101xxx (Rev. 3.9 8.1.4.4)
        {u"rc522"_s, u"RC522 (MFRC522)"_s, true, false, BusSpi | BusI2c,
         {0x28, 0x29, 0x2A, 0x2B, 0x2C, 0x2D, 0x2E, 0x2F}},
        {u"rfid2"_s, u"M5Stack RFID2 (WS1850S, I\u00B2C)"_s, true, false, BusI2c, {0x28}, true},
        // PN532 I2C address fixed (UM0701-02 6.2.4)
        {u"pn532"_s, u"PN532"_s, true, false, BusSpi | BusI2c, {0x24}, true},
        // 01010xx (CLRC663 Rev. 5.4 8.4.4.6); Elechouse: 0x2B
        {u"clrc663"_s, u"CLRC663 / MFRC630"_s, true, false, BusSpi | BusI2c,
         {0x2B, 0x2A, 0x29, 0x28}, true},
        {u"pn5180"_s, u"PN5180"_s, true, false, BusSpi, {}, true},
        // 01010xx (UM10936 Table 3, PN7160 data sheet Table 14)
        {u"pn7150"_s, u"PN7150"_s, true, false, BusI2c, {0x28, 0x29, 0x2A, 0x2B}, true},
        {u"pn7160"_s, u"PN7160 / PN7161"_s, true, false, BusSpi | BusI2c,
         {0x28, 0x29, 0x2A, 0x2B}, true, true},
        // I2C address fixed (DS12484 4.3.4)
        {u"st25r3916"_s, u"ST25R3916 / ST25R3916B"_s, true, false, BusSpi | BusI2c, {0x50}, true},
        {u"acr122u"_s, u"ACR122U (USB)"_s, false, true, 0},
        {u"proxmark3"_s, u"Proxmark3 Easy (USB)"_s, false, true, 0},
        {u"chameleon"_s, u"Chameleon Ultra (USB/BLE)"_s, false, true, 0},
    };
    return list;
}

QList<BoardPin> boardPins(const QString &mcuId)
{
    // No RX/TX: used by USB serial
    if (mcuId == u"esp8266_d1mini") {
        return {{u"D0"_s, 16, 0}, {u"D1"_s, 5, 0},  {u"D2"_s, 4, 0},
                {u"D3"_s, 0, 'H'}, {u"D4"_s, 2, 'H'}, {u"D5"_s, 14, 0},
                {u"D6"_s, 12, 0}, {u"D7"_s, 13, 0}, {u"D8"_s, 15, 'L'}};
    }
    QList<BoardPin> pins;
    if (const ConnectorBoard *m = findConnectorBoard(mcuId)) {
        for (const auto &p : m->pins)
            pins.append({p.first, p.second, 0});
        return pins;
    }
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

// Drivers: MFRC522 family, PN532, CLRC663
QList<PinRole> readerPins(const QString &mcuId, const QString &readerId, int bus)
{
    const Reader *reader = nullptr;
    for (const Reader &r : readers()) {
        if (r.id == readerId)
            reader = &r;
    }
    const bool mfrc522 = readerId == u"rc522" || readerId == u"rfid2";
    // No reset pin: PN532 RSTPD_N open, CLRC663 PDOWN pulled low
    // ST25R3916: no reset pin at all, IRQ optional
    const bool st25 = readerId == u"st25r3916";
    const bool noReset = readerId == u"pn532" || readerId == u"clrc663" || st25;
    const bool pn5180 = readerId == u"pn5180";
    // NCI chips: IRQ and VEN
    const bool nci = readerId == u"pn7150" || readerId == u"pn7160";
    if (!reader || reader->pcDevice || (!mfrc522 && !noReset && !pn5180 && !nci))
        return {};
    const ArduinoPins *a = findArduino(mcuId);
    // 8-bit AVR firmware: MFRC522 on SPI only
    if (!mfrc522 && hasFixedPins(mcuId))
        return {};
    const ConnectorBoard *board = findConnectorBoard(mcuId);
    // I2C-only toolhead boards: no SPI
    const bool spi = (reader->buses & BusSpi) && (!board || board->sck >= 0);
    if (bus == 0)
        bus = spi && !reader->preferI2c ? BusSpi : BusI2c;
    if (!(reader->buses & bus))
        return {};
    const bool d1mini = mcuId == u"esp8266_d1mini";
    const ChipPins *c = findChip(mcuId);
    // PN5180 BUSY: first pin without another role, no boot pin
    const auto freePin = [&mcuId](const QList<int> &used) {
        for (const BoardPin &p : boardPins(mcuId)) {
            if (!p.strap && !used.contains(p.gpio))
                return p.gpio;
        }
        return -1;
    };
    // IRQ: a free pin; VEN: the reset pin, else a free one
    const auto nciRoles = [&freePin](QList<int> used, int rst) {
        const bool rstFree = rst >= 0 && !used.contains(rst); // MKS THR: RST is SDA
        if (rstFree)
            used.append(rst);
        const int irq = freePin(used);
        used.append(irq);
        const int ven = rstFree ? rst : freePin(used);
        return irq < 0 || ven < 0 ? QList<PinRole>()
                                  : QList<PinRole>{{u"IRQ"_s, irq, false}, {u"VEN"_s, ven, false}};
    };
    // The firmware searches on SPI, too: better no such pin
    const auto nciOnI2c = [&nciRoles](int sda, int scl, const QList<int> &spi, int rst) {
        const QList<PinRole> roles = nciRoles(QList<int>{sda, scl} + spi, rst);
        return roles.isEmpty() ? nciRoles({sda, scl}, rst) : roles;
    };
    const auto spiRoles = [noReset, st25, pn5180, nci, &freePin, &nciRoles](int ss, int rst, int sck,
                                                                          int mosi, int miso, int sda,
                                                                          int scl) {
        QList<PinRole> roles{{u"SDA / SS"_s, ss, false}, {u"RST"_s, rst, false},
                             {u"SCK"_s, sck, true}, {u"MOSI"_s, mosi, true}, {u"MISO"_s, miso, true}};
        if (noReset || nci)
            roles.removeAt(1);
        if (st25)
            roles.insert(1, {u"IRQ"_s, -1, false, true});
        if (pn5180) {
            const int busy = freePin({ss, rst, sck, mosi, miso, sda, scl});
            if (busy < 0)
                return QList<PinRole>(); // no pin left for BUSY
            roles.insert(1, {u"BUSY"_s, busy, false});
        }
        if (nci) {
            const QList<PinRole> extra = nciRoles({ss, sck, mosi, miso, sda, scl}, rst);
            if (extra.isEmpty())
                return QList<PinRole>();
            roles.insert(1, extra[0]);
            roles.insert(2, extra[1]);
        }
        return roles;
    };
    // Connector boards: SPI and Wire fixed
    if (const ConnectorBoard *m = board) {
        if (bus == BusSpi) {
            QList<PinRole> roles;
            if (m->sck >= 0)
                roles = spiRoles(m->ss, m->rst, m->sck, m->mosi, m->miso, m->sda, m->scl);
            // Display boards: four pins, none left for others
            if ((m->info.flags & DisplayBoard) && !roles.isEmpty()) {
                roles.removeIf([](const PinRole &r) { return r.role == u"RST" || r.role == u"IRQ"; });
                roles[0].fixed = true;
            }
            return roles;
        }
        if (m->sda < 0)
            return {};
        QList<PinRole> roles{{u"SDA"_s, m->sda, true}, {u"SCL"_s, m->scl, true}};
        // MKS THR: RST is SDA
        if (readerId == u"rc522" && m->rst >= 0 && m->rst != m->sda && m->rst != m->scl)
            roles.append({u"RST"_s, m->rst, false});
        if (st25)
            roles.append({u"IRQ"_s, -1, false, true});
        if (nci) {
            const QList<PinRole> extra = nciOnI2c(m->sda, m->scl, {m->ss, m->sck, m->mosi, m->miso}, m->rst);
            if (extra.isEmpty())
                return {};
            roles += extra;
        }
        return roles;
    }
    if (bus == BusSpi) {
        if (d1mini)
            return spiRoles(15, 0, 14, 13, 12, 4, 5);
        if (a)
            return spiRoles(a->ss, a->rst, a->sck, a->mosi, a->miso, a->sda, a->scl);
        if (c)
            return spiRoles(c->ss, c->rst, c->sck, c->mosi, c->miso, c->sda, c->scl);
        return {};
    }
    // Wire defaults; the firmware moves them on ESP and RP2040
    const int sda = d1mini ? 4 : c ? c->sda : a ? a->sda : -1;
    const int scl = d1mini ? 5 : c ? c->scl : a ? a->scl : -1;
    if (sda < 0)
        return {};
    const bool fixed = !d1mini && !c;
    QList<PinRole> roles{{u"SDA"_s, sda, fixed}, {u"SCL"_s, scl, fixed}};
    const int rst = d1mini ? 0 : c ? c->rst : a->rst;
    if (readerId == u"rc522")
        roles.append({u"RST"_s, rst, false});
    if (st25)
        roles.append({u"IRQ"_s, -1, false, true});
    if (nci) {
        const QList<int> spi = d1mini ? QList<int>{15, 14, 13, 12}
                               : c    ? QList<int>{c->ss, c->sck, c->mosi, c->miso}
                                      : QList<int>{a->ss, a->sck, a->mosi, a->miso};
        const QList<PinRole> extra = nciOnI2c(sda, scl, spi, rst);
        if (extra.isEmpty())
            return {};
        roles += extra;
    }
    return roles;
}

bool hasFixedPins(const QString &mcuId)
{
    const ArduinoPins *a = findArduino(mcuId);
    return a && a->sda < 0;
}

bool hasNetwork(const QString &mcuId)
{
    for (const Mcu &m : mcus()) {
        if (m.id == mcuId)
            return m.supported && m.wifi && m.vendor == u"espressif"_s; // OsuRelease.h, OSU_WIFI
    }
    return false;
}

QString pinLabel(const QString &mcuId, int gpio)
{
    const bool arduino = findArduino(mcuId) != nullptr || findConnectorBoard(mcuId) != nullptr;
    for (const BoardPin &p : boardPins(mcuId)) {
        if (p.gpio == gpio && !p.label.isEmpty())
            return arduino ? p.label
                           : u"%1 (GPIO%2)"_s.arg(p.label).arg(gpio);
    }
    return arduino ? QString::number(gpio) : u"GPIO%1"_s.arg(gpio);
}

// Reader ids with their chips
struct ReaderChip
{
    QString reader;       // hw::Reader id
    const char *setting;  // name in the reader setting
    QStringList reported; // names the firmware reports (chipName)
};

static const QList<ReaderChip> &readerChips()
{
    static const QList<ReaderChip> chips{
        {u"rc522"_s, SP_CHIP_MFRC522, {u"MFRC522"_s}},
        {u"rfid2"_s, SP_CHIP_MFRC522, {u"MFRC522"_s}},
        {u"pn532"_s, SP_CHIP_PN532, {u"PN532"_s}},
        {u"clrc663"_s, SP_CHIP_CLRC663, {u"CLRC663"_s, u"MFRC630"_s, u"MFRC631"_s}},
        {u"pn5180"_s, SP_CHIP_PN5180, {u"PN5180"_s}},
        {u"pn7150"_s, SP_CHIP_PN7150, {u"PN7150"_s}},
        {u"pn7160"_s, SP_CHIP_PN7160, {u"PN7160"_s, u"PN7161"_s}},
        {u"st25r3916"_s, SP_CHIP_ST25R3916, {u"ST25R3916"_s, u"ST25R3916B"_s}},
    };
    return chips;
}

QStringList readersForChip(const QString &chip, int bus)
{
    QStringList out;
    for (const ReaderChip &c : readerChips()) {
        if (c.reported.contains(chip))
            out << c.reader;
    }
    // Two modules with the MFRC522: the RFID2 is I2C
    if (bus == BusI2c && out.removeOne(u"rfid2"_s))
        out.prepend(u"rfid2"_s);
    return out;
}

// Format of the firmware's cfgset "reader" (PROTOCOL.md)
QString readerSetting(const QString &mcuId, const QString &readerId, int bus, int i2cAddress,
                      const QHash<QString, int> &pins)
{
    if (readerPins(mcuId, readerId, bus).isEmpty())
        return {};
    QString chip;
    for (const ReaderChip &c : readerChips()) {
        if (c.reader == readerId)
            chip = proto::str(c.setting);
    }
    // ST25R3916: IRQ only when a pin is chosen
    const int irq = readerId == u"st25r3916" ? pins.value(u"IRQ"_s, -1) : -1;
    const QString irqPart = irq >= 0 ? u",irq=%1"_s.arg(irq) : QString();
    // PN71xx: no setting without IRQ and VEN
    const bool nci = readerId == u"pn7150" || readerId == u"pn7160";
    const QString nciPins = u",irq=%1,rst=%2"_s.arg(pins.value(u"IRQ"_s, -1)).arg(pins.value(u"VEN"_s, -1));
    if (nci && (pins.value(u"IRQ"_s, -1) < 0 || pins.value(u"VEN"_s, -1) < 0))
        return {};
    if (nci && bus == BusSpi)
        return u"%1,spi,ss=%2"_s.arg(chip).arg(pins.value(u"SDA / SS"_s, -1)) + nciPins;
    // PN5180: no setting without BUSY and RST
    if (readerId == u"pn5180")
        return pins.value(u"BUSY"_s, -1) < 0 || pins.value(u"RST"_s, -1) < 0
                   ? QString()
                   : u"%1,spi,ss=%2,busy=%3,rst=%4"_s.arg(chip)
                         .arg(pins.value(u"SDA / SS"_s, -1))
                         .arg(pins.value(u"BUSY"_s))
                         .arg(pins.value(u"RST"_s));
    if (bus == BusSpi)
        return u"%1,spi,ss=%2"_s.arg(chip).arg(pins.value(u"SDA / SS"_s, -1)) + irqPart
               + u",rst=%1"_s.arg(pins.value(u"RST"_s, -1));
    QString value = chip + u",i2c"_s;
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
    if (nci)
        return value + nciPins;
    value += irqPart;
    if (pins.contains(u"RST"_s))
        value += u",rst=%1"_s.arg(pins.value(u"RST"_s));
    return value;
}

QStringList mcuCandidates(const QString &reported, quint16 usbProductId, quint16 usbVendorId,
                          const QString &board)
{
    // Board image: that board or none
    if (!board.isEmpty()) {
        const QString image = boardImage(reported, board);
        return image.isEmpty() ? QStringList() : QStringList{image};
    }
    // Connector boards: chip, then USB ID
    QStringList boards, byUsb;
    for (const ConnectorBoard &m : connectorBoards()) {
        if (reported.compare(m.chip, Qt::CaseInsensitive) != 0)
            continue;
        if (m.vid == usbVendorId && m.pids.contains(usbProductId))
            byUsb << m.id;
        boards << m.id;
    }
    if (!byUsb.isEmpty())
        return byUsb;
    if (reported.compare(u"ESP8266"_s, Qt::CaseInsensitive) == 0)
        return {u"esp8266_d1mini"_s}; // only ESP8266 board so far
    if (reported.compare(u"ATMEGA328P"_s, Qt::CaseInsensitive) == 0)
        return {u"avr"_s};
    // Uno R4 WiFi: sketch 0x1002, boot loader 0x006D (boards.txt)
    if (reported.compare(u"RA4M1"_s, Qt::CaseInsensitive) == 0)
        return {usbProductId == 0x1002 || usbProductId == 0x006D ? u"ra4m1_wifi"_s : u"ra4m1"_s};
    QString id = reported.toLower();
    id.remove(u'-');
    // RP2040: Pico unless a toolhead USB ID matched
    for (const Mcu &m : mcus()) {
        if (m.id == id && m.supported)
            return {id};
    }
    return boards;
}

QString boardImage(const QString &reported, const QString &board)
{
    const Mcu *mcu = nullptr;
    for (const Mcu &each : mcus()) {
        if (each.id == board)
            mcu = &each;
    }
    if (!mcu || !mcu->supported)
        return {};
    // Connector boards: chip must fit; tools check others
    const ConnectorBoard *m = findConnectorBoard(board);
    if (m && !reported.isEmpty() && reported.compare(m->chip, Qt::CaseInsensitive) != 0)
        return {};
    return board;
}

BoardInfo boardInfo(const QString &mcuId)
{
    const ConnectorBoard *m = findConnectorBoard(mcuId);
    return m ? m->info : BoardInfo();
}

QStringList wiringNotes(const QString &mcu, const QString &reader, int bus, const QMap<QString, int> &pins)
{
    const QList<PinRole> roles = readerPins(mcu, reader, bus);
    QStringList lines;
    QMap<int, QString> used;
    for (const PinRole &r : roles) {
        const int gpio = pins.value(r.role, -1);
        if (used.contains(gpio))
            lines << Notes::tr("%1 and %2 use the same pin.").arg(used.value(gpio), r.role);
        used.insert(gpio, r.role);
        for (const BoardPin &p : boardPins(mcu)) {
            if (p.gpio != gpio || r.fixed || gpio == r.defaultGpio) // the usual module fits
                continue;
            if (p.strap == 'L')
                lines << Notes::tr("%1 is a boot pin and must be LOW at power-up.")
                             .arg(pinLabel(mcu, gpio));
            else if (p.strap == 'H')
                lines << Notes::tr("%1 is a boot pin and must be HIGH at power-up.")
                             .arg(pinLabel(mcu, gpio));
        }
    }
    // ESP32-DevKitC V4 user guide, notes on J2 and J3
    if (mcu == u"esp32"_s && !roles.isEmpty())
        lines << Notes::tr("Leave the pins CMD, CLK and SD0 to SD3 (D0 to D3) free, otherwise the ESP32 does not "
                    "start.");
    const bool i2c = bus == BusI2c;
    // RP2040 Table 280: SDA 4n with SCL 4n+1, or 4n+2 with 4n+3
    const int sda = pins.value(u"SDA"_s, -1), scl = pins.value(u"SCL"_s, -1);
    if (i2c && (mcu == u"rp2040"_s || mcu == u"rp2350"_s) && (sda % 2 != 0 || scl % 4 != sda % 4 + 1))
        lines << Notes::tr("SDA and SCL must belong to the same I\u00B2C block: SDA on GPIO 0, 4, 8 "
                    "\u2026 with SCL on GPIO 1, 5, 9 \u2026, or SDA on GPIO 2, 6, 10 \u2026 with "
                    "SCL on GPIO 3, 7, 11 \u2026");
    if (i2c && reader == u"rc522"_s)
        lines << Notes::tr("The usual RC522 module is wired for SPI; I\u00B2C needs changes on the "
                    "module.");
    // Elechouse PN532 V3 manual, interface switch
    if (reader == u"pn532"_s && !roles.isEmpty()) {
        lines << (i2c ? Notes::tr("PN532 module switches: 1 ON, 2 OFF for I\u00B2C.")
                      : Notes::tr("PN532 module switches: 1 OFF, 2 ON for SPI."));
        // ITEAD PN532 NFC module
        lines << (i2c ? Notes::tr("Modules with the switches SET0 and SET1: SET0 on H, SET1 on L for I\u00B2C.")
                      : Notes::tr("Modules with the switches SET0 and SET1: SET0 on L, SET1 on H for SPI."));
        lines << Notes::tr("On boards with 3.3 V signals, supply the PN532 with 3.3 V.");
    }
    // Elechouse CLRC663 V1 manual and schematic
    if (reader == u"clrc663"_s && !roles.isEmpty()) {
        lines << (i2c ? Notes::tr("CLRC663 module switches: 1 ON, 2 ON for I\u00B2C; address 0x2B "
                           "unless J1 or J2 is bridged.")
                      : Notes::tr("CLRC663 module switches: 1 OFF, 2 OFF for SPI."));
        lines << Notes::tr("Pin 3V3 of the CLRC663 module may be an output: connect only 5 V and measure it before wiring it.");
        lines << Notes::tr("CLRC663 modules with a pin SD: connect SD to GND.");
    }
    // Toolhead boards: connector, supply, power
    const BoardInfo board = boardInfo(mcu);
    if ((board.flags & DisplayBoard) && !roles.isEmpty()) {
        if (!i2c)
            lines << Notes::tr("The connector with IO2 to IO21 carries only signals: GND and 3.3 V are on the IIC "
                        "connector.");
        if (reader == u"rc522"_s)
            lines << Notes::tr("Connect RST of the RC522 to 3.3 V.");
    }
    if (board.supplyMv == 5000)
        lines << Notes::tr("The connector supplies 5 V; a 3.3 V reader needs a 3.3 V regulator.");
    else if (board.supplyMv == 3300)
        lines << Notes::tr("The connector supplies 3.3 V for the reader.");
    else if (board.flags & SolderPads)
        lines << Notes::tr("The pads carry no supply voltage; take 5 V from another connector "
                    "through a 3.3 V regulator.");
    if (board.flags & SolderPads)
        lines << Notes::tr("The reader pins are solder pads without a connector.");
    if (board.flags & FanBoard)
        lines << Notes::tr("The I\u00B2C pins are on the fan board header; remove the fan board "
                    "first.");
    if (board.flags & Logic5V)
        lines << Notes::tr("A level shifter on the board puts 5 V signals on the I\u00B2C "
                    "connector.");
    if (board.flags & Needs24V)
        lines << Notes::tr("The board runs only with 24 V at its power input; USB alone does not "
                    "power it.");
    else if (!board.usbJumper.isEmpty())
        //: %1 = jumper name on the board, e.g. "JP3 VUSB"
        lines << Notes::tr("Powered over USB only with the jumper %1 set.").arg(board.usbJumper);
    // Elechouse ST25R3916B module data sheet, M5Stack U216 page
    if (reader == u"st25r3916"_s && !roles.isEmpty()) {
        lines << (i2c ? Notes::tr("ST25R3916 on I\u00B2C: M5Stack NFC Unit (5 V, no IRQ pin), or the "
                           "Elechouse module with its solder pad I2C closed.")
                      : Notes::tr("ST25R3916 on SPI: the Elechouse module as delivered."));
        lines << Notes::tr("The Elechouse module needs 5 V; its signals are 3.3 V.");
        lines << Notes::tr("IRQ may stay unconnected.");
    }
    // PN5180 data sheet Tables 124, 128
    if (reader == u"pn5180"_s && !roles.isEmpty()) {
        lines << Notes::tr("The PN5180 module needs 5 V (up to 250 mA) and 3.3 V (about 40 mA); its signals are 3.3 V.");
        if (pins.value(u"BUSY"_s, -1) < 0)
            lines << Notes::tr("Choose a free pin for BUSY.");
    }
    // Elechouse module schematics; UM10936, UM11495
    const bool pn7150 = reader == u"pn7150"_s, pn7160 = reader == u"pn7160"_s;
    if ((pn7150 || pn7160) && !roles.isEmpty()) {
        lines << Notes::tr("IRQ and VEN must both be connected.");
        if (pn7150)
            lines << Notes::tr("PN7150 module: VBAT 3 to 5 V, PVDD 3.3 V.");
        else
            lines << Notes::tr("PN7160 module: VDD 3.3 V, VANT 3.3 V or 5 V, DWL left open. Before 5 V on VANT check that "
                        "VDD and VANT are not connected (bridge R25).");
        if (pn7160 && i2c)
            lines << Notes::tr("The PN7160 module has no I\u00B2C pull-ups: 2.2 k\u03A9 from SDA and "
                        "SCL to 3.3 V.");
    }
    return lines;
}

bool needsDtr(quint16 usbVendorId, quint16 usbProductId)
{
    // Leonardo, Uno R4 Minima (boards.txt)
    if (usbVendorId == 0x2341 && (usbProductId == 0x8036 || usbProductId == 0x0069))
        return true;
    for (const ConnectorBoard &m : connectorBoards()) {
        if (m.vid == usbVendorId && m.pids.contains(usbProductId))
            return true;
    }
    return false;
}

} // namespace hw

#include "OscHardware.h"

#if OSC_FEATURE_BOARD_TABLES

#include "OscProtocol.h"

#include <algorithm>
#include <utility>

namespace osc::hw {

namespace {

template <typename List, typename Value>
bool has(const List &list, const Value &value)
{
    return std::find(list.begin(), list.end(), value) != list.end();
}

bool has(const Pins &pins, const char *role)
{
    return pins.count(role) > 0;
}

// GPIO of a role, 0 unless given otherwise
int pin(const Pins &pins, const std::string &role, int fallback = 0)
{
    const auto it = pins.find(role);
    return it == pins.end() ? fallback : it->second;
}

std::string lower(std::string text)
{
    for (char &c : text) {
        if (c >= 'A' && c <= 'Z')
            c = char(c - 'A' + 'a');
    }
    return text;
}

// ASCII letters without case
bool same(const std::string &a, const std::string &b)
{
    return lower(a) == lower(b);
}

std::string num(int value)
{
    return std::to_string(value);
}

} // namespace

namespace {
// ESP32, RP2040, RP2350: one generic build per chip
struct ChipPins
{
    std::string id;
    int count;                 // GPIO0 .. count-1
    std::vector<int> reserved;       // absent, flash, USB, UART0, input-only
    std::vector<std::pair<int, char>> straps;
    int ss, sck, mosi, miso;   // core defaults (pins_arduino.h)
    int rst;
    int sda, scl;              // Wire defaults (pins_arduino.h)
};

// ESP-IDF v6.1.1 GPIO docs, datasheets section 3
const std::vector<ChipPins> &chipPins()
{
    static const std::vector<ChipPins> list = {
        {"esp32", 40, {1, 3, 6, 7, 8, 9, 10, 11, 16, 17, 20, 24, 28, 29, 30, 31,
                          34, 35, 36, 37, 38, 39},
         {{0, 'H'}, {12, 'L'}}, 5, 18, 23, 19, 4, 21, 22},
        {"esp32s2", 47, {19, 20, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 43, 44, 46},
         {{0, 'H'}, {45, 'L'}}, 34, 36, 35, 37, 4, 8, 9},
        {"esp32s3", 49, {19, 20, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35,
                            36, 37, 43, 44},
         {{0, 'H'}, {45, 'L'}}, 10, 12, 11, 13, 4, 8, 9},
        {"esp32c3", 22, {12, 13, 14, 15, 16, 17, 18, 19, 20, 21},
         {{2, 'H'}, {9, 'H'}}, 7, 4, 6, 5, 3, 8, 9},
        {"esp32c5", 29, {11, 12, 13, 14, 16, 17, 18, 19, 20, 21, 22},
         {{28, 'H'}}, 6, 10, 8, 9, 4, 0, 1},
        {"esp32c6", 31, {12, 13, 14, 16, 17, 24, 25, 26, 27, 28, 29, 30},
         {{9, 'H'}}, 18, 21, 19, 20, 3, 23, 22},
        {"esp32h2", 28, {7, 15, 16, 17, 18, 19, 20, 21, 23, 24, 26, 27},
         {{9, 'H'}}, 0, 10, 25, 11, 4, 12, 22},
        {"esp32p4", 55, {24, 25, 37, 38},
         {{35, 'H'}}, 26, 36, 32, 33, 4, 7, 8},
        {"esp32s31", 62, {26, 27, 28, 29, 30, 31, 32, 41, 58, 59},
         {{61, 'H'}}, 37, 40, 38, 39, 4, 2, 3},
        // pico-sdk 2.3.1 pico*.h: GP23-25, 29 on board
        {"rp2040", 30, {23, 24, 25, 29}, {}, 17, 18, 19, 16, 20, 4, 5},
        {"rp2350", 30, {23, 24, 25, 29}, {}, 17, 18, 19, 16, 20, 4, 5},
    };
    return list;
}

// Arduino boards: pin numbers as printed (D, A)
struct ArduinoPins
{
    std::string id;
    int digital;             // D0 .. digital-1
    int analog, analogCount; // A0 = analog
    std::vector<int> reserved;     // UART of the USB bridge
    std::vector<std::pair<int, std::string>> icsp; // SPI only on the ICSP header
    int ss, sck, mosi, miso, rst;
    int sda = -1, scl = -1;  // I2C reader only with cfgset
};

// Core variants pins_arduino.h; SS/RST as the MFRC522 library
const std::vector<ArduinoPins> &arduinoPins()
{
    static const std::vector<ArduinoPins> list = {
        {"avr", 14, 14, 6, {0, 1}, {}, 10, 13, 11, 12, 9},
        {"atmega2560", 54, 54, 16, {0, 1}, {}, 53, 52, 51, 50, 5},
        {"atmega32u4", 14, 18, 6, {}, {{14, "ICSP-1"}, {15, "ICSP-3"}, {16, "ICSP-4"}},
         10, 15, 16, 14, 9},
        {"atmega4809", 14, 14, 8, {}, {}, 10, 13, 11, 12, 9},
        {"ra4m1", 14, 14, 6, {}, {}, 10, 13, 11, 12, 9, 18, 19},
        {"ra4m1_wifi", 14, 14, 6, {}, {}, 10, 13, 11, 12, 9, 18, 19},
    };
    return list;
}

// Boards with a reader connector: labels, pin numbers
struct ConnectorBoard
{
    std::string id;
    std::string chip;                    // "mcu" of the firmware
    std::vector<std::pair<std::string, int>> pins; // header pins
    int ss, rst, sck, mosi, miso, sda, scl;
    std::uint16_t vid;
    std::vector<std::uint16_t> pids;             // sketch ports
    BoardInfo info = {};
};

// Core variants (variant.cpp) and the makers' pinout pages
const std::vector<ConnectorBoard> &connectorBoards()
{
    static const std::vector<ConnectorBoard> list = {
        // Toolhead boards: connector and MCU pin, -1: none
        // arduino-pico "generic": 2e8a:f00a
        {"rp2040_mellow_sb2040_v3", "RP2040", {{"JP12-3", 6}, {"JP12-2", 7}},
         -1, -1, -1, -1, -1, 6, 7, 0x2e8a, {0xf00a}, {3300, 0, {}}},
        {"rp2040_mellow_sb2040_v1", "RP2040", {{"JP7-2", 16}, {"JP7-1", 17}},
         -1, -1, -1, -1, -1, 16, 17, 0x2e8a, {0xf00a}, {5000, FanBoard, {}}},
        {"rp2040_mellow_sht36_v3", "RP2040", {{"CN2-3", 18}, {"CN2-2", 19}},
         -1, -1, -1, -1, -1, 18, 19, 0x2e8a, {0xf00a}, {5000, 0, {}}},
        {"rp2040_ldo_nitehawk_sb_v1", "RP2040", {{"SU", 2}, {"FS", 3}},
         -1, -1, -1, -1, -1, 2, 3, 0x2e8a, {0xf00a}, {3300, Needs24V | SolderPads, {}}},
        {"rp2040_btt_sb2209_usb", "RP2040", {{"P9-4", 28}, {"P9-3", 29}},
         -1, -1, -1, -1, -1, 28, 29, 0x2e8a, {0xf00a}, {5000, Needs24V | Logic5V, {}}},
        {"rp2040_mks_thr", "RP2040",
         {{"T1", 16}, {"T2", 17}, {"T3", 18}, {"T4", 19}, {"T5", 22}, {"T6", 23}},
         17, 22, 18, 19, 16, 22, 23, 0x2e8a, {0xf00a}, {0, SolderPads, "J1 USBPWR"}},
        // ES3C40P: no USB ID, generic S3 shares 303a:1001
        {"esp32s3_lcdwiki_es3c40p", "ESP32-S3",
         // IO3 first: IRQ there, the firmware never drives
         {{"IIC_SDA", 16}, {"IIC_SCL", 15}, {"IO3", 3}, {"IO2", 2}, {"IO14", 14},
          {"IO21", 21}},
         21, -1, 14, 2, 3, 16, 15, 0, {}, {0, DisplayBoard | BoardImage, {}}},
    };
    return list;
}

const ConnectorBoard *findConnectorBoard(const std::string &mcuId)
{
    for (const ConnectorBoard &b : connectorBoards()) {
        if (b.id == mcuId)
            return &b;
    }
    return nullptr;
}

const ArduinoPins *findArduino(const std::string &mcuId)
{
    for (const ArduinoPins &a : arduinoPins()) {
        if (a.id == mcuId)
            return &a;
    }
    return nullptr;
}

const ChipPins *findChip(const std::string &mcuId)
{
    for (const ChipPins &c : chipPins()) {
        if (c.id == mcuId)
            return &c;
    }
    return nullptr;
}
} // namespace

const std::vector<Vendor> &vendors()
{
    // Arduino boards: chips of Microchip and Renesas
    static const std::vector<Vendor> list = {
        {"espressif", "Espressif", {}},
        {"raspberrypi", "Raspberry Pi", "Pico, BTT, LDO, Mellow, MKS"},
        {"microchip", "Microchip", "Arduino"},
        {"renesas", "Renesas", "Arduino Uno R4"},
    };
    return list;
}

const std::vector<Mcu> &mcus()
{
    // id, name, vendor, Wi-Fi, Bluetooth, experimental
    // ESP32 radios: SOC_*_SUPPORTED in soc_caps.h
    static const std::vector<Mcu> list = {
        {"esp8266_d1mini", "ESP8266 (NodeMCU / D1 mini)", "espressif", true, false},
        {"esp32", "ESP32", "espressif", true, true},
        {"esp32s2", "ESP32-S2", "espressif", true, false, true},
        {"esp32s3", "ESP32-S3", "espressif", true, true, true},
        {"esp32c3", "ESP32-C3", "espressif", true, true, true},
        {"esp32c5", "ESP32-C5", "espressif", true, true, true},
        {"esp32c6", "ESP32-C6", "espressif", true, true, true},
        {"esp32h2", "ESP32-H2", "espressif", false, true, true},
        {"esp32p4", "ESP32-P4", "espressif", true, false, true},
        {"esp32s31", "ESP32-S31", "espressif", true, true, true},
        {"esp32s3_lcdwiki_es3c40p", "ESP32-S3 (LCDWIKI ES3C40P)", "espressif", true, true},
        {"rp2040", "RP2040 (Pico / Pico W)", "raspberrypi", true, true},
        {"rp2350", "RP2350 (Pico 2 / Pico 2 W)", "raspberrypi", true, true, true},
        // Arduino boards; Uno R4 WiFi radio: ESP32-S3 module
        {"avr", "ATmega328P (Arduino Uno / Nano)", "microchip", false, false, true},
        {"atmega2560", "ATmega2560 (Arduino Mega 2560)", "microchip", false, false, true},
        {"atmega32u4", "ATmega32U4 (Arduino Leonardo)", "microchip", false, false, true},
        {"atmega4809", "ATmega4809 (Arduino Nano Every)", "microchip", false, false, true},
        {"ra4m1", "RA4M1 (Arduino Uno R4 Minima)", "renesas", false, false, true},
        {"ra4m1_wifi", "RA4M1 (Arduino Uno R4 WiFi)", "renesas", true, true, true},
        // Toolhead boards, used over USB
        {"rp2040_mellow_sb2040_v3", "RP2040 (Mellow Fly SB2040 V3 / Pro V3)", "raspberrypi", false, false, true},
        {"rp2040_mellow_sb2040_v1", "RP2040 (Mellow Fly SB2040 V1 / V2 / Pro)", "raspberrypi", false, false, true},
        {"rp2040_mellow_sht36_v3", "RP2040 (Mellow Fly SHT36 V3)", "raspberrypi", false, false, true},
        {"rp2040_ldo_nitehawk_sb_v1", "RP2040 (LDO Nitehawk-SB V1)", "raspberrypi", false, false, true},
        {"rp2040_btt_sb2209_usb", "RP2040 (BTT EBB SB2209 USB)", "raspberrypi", false, false, true},
        {"rp2040_mks_thr", "RP2040 (MKS THR36 / THR42)", "raspberrypi", false, false, true},
    };
    return list;
}

const std::vector<Reader> &readers()
{
    // id, name, supported, PC device
    static const std::vector<Reader> list = {
        // MFRC522 I2C, EA LOW: 0101xxx (Rev. 3.9 8.1.4.4)
        {"rc522", "RC522 (MFRC522)", true, false, BusSpi | BusI2c,
         {0x28, 0x29, 0x2A, 0x2B, 0x2C, 0x2D, 0x2E, 0x2F}},
        {"rfid2", "M5Stack RFID2 (WS1850S, I²C)", true, false, BusI2c, {0x28}, true},
        // PN532 I2C address fixed (UM0701-02 6.2.4)
        {"pn532", "PN532", true, false, BusSpi | BusI2c, {0x24}, true},
        // 01010xx (CLRC663 Rev. 5.4 8.4.4.6); Elechouse: 0x2B
        {"clrc663", "CLRC663 / MFRC630", true, false, BusSpi | BusI2c,
         {0x2B, 0x2A, 0x29, 0x28}, true},
        {"pn5180", "PN5180", true, false, BusSpi, {}, true},
        // 01010xx (UM10936 Table 3, PN7160 Table 14)
        {"pn7150", "PN7150", true, false, BusI2c, {0x28, 0x29, 0x2A, 0x2B}, true},
        {"pn7160", "PN7160 / PN7161", true, false, BusSpi | BusI2c,
         {0x28, 0x29, 0x2A, 0x2B}, true, true},
        // I2C address fixed (DS12484 4.3.4)
        {"st25r3916", "ST25R3916 / ST25R3916B", true, false, BusSpi | BusI2c, {0x50}, true},
        {"acr122u", "ACR122U (USB)", false, true, 0},
        {"proxmark3", "Proxmark3 Easy (USB)", false, true, 0},
        {"chameleon", "Chameleon Ultra (USB/BLE)", false, true, 0},
    };
    return list;
}

std::vector<BoardPin> boardPins(const std::string &mcuId)
{
    // No RX/TX: used by USB serial
    if (mcuId == "esp8266_d1mini") {
        return {{"D0", 16, 0}, {"D1", 5, 0},  {"D2", 4, 0},
                {"D3", 0, 'H'}, {"D4", 2, 'H'}, {"D5", 14, 0},
                {"D6", 12, 0}, {"D7", 13, 0}, {"D8", 15, 'L'}};
    }
    std::vector<BoardPin> pins;
    if (const ConnectorBoard *m = findConnectorBoard(mcuId)) {
        for (const auto &p : m->pins)
            pins.push_back({p.first, p.second, 0});
        return pins;
    }
    if (const ArduinoPins *a = findArduino(mcuId)) {
        for (int d = 0; d < a->digital; ++d) {
            if (!has(a->reserved, d))
                pins.push_back({"D" + num(d), d, 0});
        }
        for (int i = 0; i < a->analogCount; ++i)
            pins.push_back({"A" + num(i), a->analog + i, 0});
        for (const auto &p : a->icsp)
            pins.push_back({p.second, p.first, 0});
        return pins;
    }
    if (const ChipPins *c = findChip(mcuId)) {
        for (int gpio = 0; gpio < c->count; ++gpio) {
            if (has(c->reserved, gpio))
                continue;
            char strap = 0;
            for (const auto &s : c->straps) {
                if (s.first == gpio)
                    strap = s.second;
            }
            pins.push_back({std::string(), gpio, strap});
        }
    }
    return pins;
}

// Drivers: MFRC522 family, PN532, CLRC663
std::vector<PinRole> readerPins(const std::string &mcuId, const std::string &readerId, int bus)
{
    const Reader *reader = nullptr;
    for (const Reader &r : readers()) {
        if (r.id == readerId)
            reader = &r;
    }
    const bool mfrc522 = readerId == "rc522" || readerId == "rfid2";
    // No reset: PN532 RSTPD_N open, CLRC663 PDOWN low
    // ST25R3916: no reset pin at all, IRQ optional
    const bool st25 = readerId == "st25r3916";
    const bool noReset = readerId == "pn532" || readerId == "clrc663" || st25;
    const bool pn5180 = readerId == "pn5180";
    // NCI chips: IRQ and VEN
    const bool nci = readerId == "pn7150" || readerId == "pn7160";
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
    const bool d1mini = mcuId == "esp8266_d1mini";
    const ChipPins *c = findChip(mcuId);
    // PN5180 BUSY: first free pin, no boot pin
    const auto freePin = [&mcuId](const std::vector<int> &used) {
        for (const BoardPin &p : boardPins(mcuId)) {
            if (!p.strap && !has(used, p.gpio))
                return p.gpio;
        }
        return -1;
    };
    // IRQ: free pin; VEN: reset pin, else free
    const auto nciRoles = [&freePin](std::vector<int> used, int rst) {
        const bool rstFree = rst >= 0 && !has(used, rst); // MKS THR: RST is SDA
        if (rstFree)
            used.push_back(rst);
        const int irq = freePin(used);
        used.push_back(irq);
        const int ven = rstFree ? rst : freePin(used);
        std::vector<PinRole> roles;
        if (irq >= 0 && ven >= 0) {
            roles.push_back({"IRQ", irq, false});
            roles.push_back({"VEN", ven, false});
        }
        return roles;
    };
    // The firmware searches SPI too: avoid such pins
    const auto nciOnI2c = [&nciRoles](int sda, int scl, const std::vector<int> &spi, int rst) {
        std::vector<int> used{sda, scl};
        used.insert(used.end(), spi.begin(), spi.end());
        const std::vector<PinRole> roles = nciRoles(used, rst);
        return roles.empty() ? nciRoles({sda, scl}, rst) : roles;
    };
    const auto spiRoles = [noReset, st25, pn5180, nci, &freePin, &nciRoles](int ss, int rst, int sck,
                                                                          int mosi, int miso, int sda,
                                                                          int scl) {
        std::vector<PinRole> roles{{"SDA / SS", ss, false}, {"RST", rst, false},
                             {"SCK", sck, true}, {"MOSI", mosi, true}, {"MISO", miso, true}};
        if (noReset || nci)
            roles.erase(roles.begin() + 1);
        if (st25)
            roles.insert(roles.begin() + 1, {"IRQ", -1, false, true});
        if (pn5180) {
            const int busy = freePin({ss, rst, sck, mosi, miso, sda, scl});
            if (busy < 0)
                return std::vector<PinRole>(); // no pin left for BUSY
            roles.insert(roles.begin() + 1, {"BUSY", busy, false});
        }
        if (nci) {
            const std::vector<PinRole> extra = nciRoles({ss, sck, mosi, miso, sda, scl}, rst);
            if (extra.empty())
                return std::vector<PinRole>();
            roles.insert(roles.begin() + 1, extra.begin(), extra.end());
        }
        return roles;
    };
    // Connector boards: SPI and Wire fixed
    if (const ConnectorBoard *m = board) {
        if (bus == BusSpi) {
            std::vector<PinRole> roles;
            if (m->sck >= 0)
                roles = spiRoles(m->ss, m->rst, m->sck, m->mosi, m->miso, m->sda, m->scl);
            // Display boards: four pins, none left for others
            if ((m->info.flags & DisplayBoard) && !roles.empty()) {
                roles.erase(std::remove_if(roles.begin(), roles.end(),
                                           [](const PinRole &r) { return r.role == "RST" || r.role == "IRQ"; }),
                            roles.end());
                roles[0].fixed = true;
            }
            return roles;
        }
        if (m->sda < 0)
            return {};
        std::vector<PinRole> roles{{"SDA", m->sda, true}, {"SCL", m->scl, true}};
        // MKS THR: RST is SDA
        if (readerId == "rc522" && m->rst >= 0 && m->rst != m->sda && m->rst != m->scl)
            roles.push_back({"RST", m->rst, false});
        if (st25)
            roles.push_back({"IRQ", -1, false, true});
        if (nci) {
            const std::vector<PinRole> extra = nciOnI2c(m->sda, m->scl, {m->ss, m->sck, m->mosi, m->miso}, m->rst);
            if (extra.empty())
                return {};
            roles.insert(roles.end(), extra.begin(), extra.end());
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
    // Wire defaults; the firmware moves them (ESP, RP2040)
    const int sda = d1mini ? 4 : c ? c->sda : a ? a->sda : -1;
    const int scl = d1mini ? 5 : c ? c->scl : a ? a->scl : -1;
    if (sda < 0)
        return {};
    const bool fixed = !d1mini && !c;
    std::vector<PinRole> roles{{"SDA", sda, fixed}, {"SCL", scl, fixed}};
    const int rst = d1mini ? 0 : c ? c->rst : a->rst;
    if (readerId == "rc522")
        roles.push_back({"RST", rst, false});
    if (st25)
        roles.push_back({"IRQ", -1, false, true});
    if (nci) {
        const std::vector<int> spi = d1mini ? std::vector<int>{15, 14, 13, 12}
                               : c    ? std::vector<int>{c->ss, c->sck, c->mosi, c->miso}
                                      : std::vector<int>{a->ss, a->sck, a->mosi, a->miso};
        const std::vector<PinRole> extra = nciOnI2c(sda, scl, spi, rst);
        if (extra.empty())
            return {};
        roles.insert(roles.end(), extra.begin(), extra.end());
    }
    return roles;
}

bool hasFixedPins(const std::string &mcuId)
{
    const ArduinoPins *a = findArduino(mcuId);
    return a && a->sda < 0;
}

bool hasNetwork(const std::string &mcuId)
{
    for (const Mcu &m : mcus()) {
        if (m.id == mcuId)
            return m.wifi && m.vendor == "espressif"; // OsuRelease.h, OSU_WIFI
    }
    return false;
}

std::string pinLabel(const std::string &mcuId, int gpio)
{
    const bool arduino = findArduino(mcuId) != nullptr || findConnectorBoard(mcuId) != nullptr;
    for (const BoardPin &p : boardPins(mcuId)) {
        if (p.gpio == gpio && !p.label.empty())
            return arduino ? p.label : p.label + " (GPIO" + num(gpio) + ")";
    }
    return arduino ? num(gpio) : "GPIO" + num(gpio);
}

// Reader ids with their chips
struct ReaderChip
{
    std::string reader;       // hw::Reader id
    const char *setting;  // name in the reader setting
    std::vector<std::string> reported; // names the firmware reports (chipName)
};

static const std::vector<ReaderChip> &readerChips()
{
    static const std::vector<ReaderChip> chips{
        {"rc522", SP_CHIP_MFRC522, {"MFRC522"}},
        {"rfid2", SP_CHIP_MFRC522, {"MFRC522"}},
        {"pn532", SP_CHIP_PN532, {"PN532"}},
        {"clrc663", SP_CHIP_CLRC663, {"CLRC663", "MFRC630", "MFRC631"}},
        {"pn5180", SP_CHIP_PN5180, {"PN5180"}},
        {"pn7150", SP_CHIP_PN7150, {"PN7150"}},
        {"pn7160", SP_CHIP_PN7160, {"PN7160", "PN7161"}},
        {"st25r3916", SP_CHIP_ST25R3916, {"ST25R3916", "ST25R3916B"}},
    };
    return chips;
}

std::vector<std::string> readersForChip(const std::string &chip, int bus)
{
    std::vector<std::string> out;
    for (const ReaderChip &c : readerChips()) {
        if (has(c.reported, chip))
            out.push_back(c.reader);
    }
    // Two MFRC522 modules: the RFID2 is I2C
    const auto rfid2 = std::find(out.begin(), out.end(), "rfid2");
    if (bus == BusI2c && rfid2 != out.end())
        std::rotate(out.begin(), rfid2, rfid2 + 1);
    return out;
}

JsonObject settingCommand(const std::string &value)
{
    return {{SP_KEY_CMD, jsonString(SP_CMD_CFG_SET)}, {SP_KEY_NAME, jsonString(SP_CFG_READER)}, {SP_KEY_VALUE, jsonString(value)}};
}

// Format of the firmware's cfgset "reader" (PROTOCOL.md)
std::string readerSetting(const std::string &mcuId, const std::string &readerId, int bus, int i2cAddress,
                      const Pins &pins)
{
    if (readerPins(mcuId, readerId, bus).empty())
        return {};
    std::string chip;
    for (const ReaderChip &c : readerChips()) {
        if (c.reader == readerId)
            chip = c.setting;
    }
    // ST25R3916: IRQ only when a pin is chosen
    const int irq = readerId == "st25r3916" ? pin(pins, "IRQ", -1) : -1;
    const std::string irqPart = irq >= 0 ? ",irq=" + num(irq) : std::string();
    // PN71xx: no setting without IRQ and VEN
    const bool nci = readerId == "pn7150" || readerId == "pn7160";
    const std::string nciPins = ",irq=" + num(pin(pins, "IRQ", -1)) + ",rst=" + num(pin(pins, "VEN", -1));
    if (nci && (pin(pins, "IRQ", -1) < 0 || pin(pins, "VEN", -1) < 0))
        return {};
    if (nci && bus == BusSpi)
        return chip + ",spi,ss=" + num(pin(pins, "SDA / SS", -1)) + nciPins;
    // PN5180: no setting without BUSY and RST
    if (readerId == "pn5180")
        return pin(pins, "BUSY", -1) < 0 || pin(pins, "RST", -1) < 0
                   ? std::string()
                   : chip + ",spi,ss=" + num(pin(pins, "SDA / SS", -1)) + ",busy=" + num(pin(pins, "BUSY"))
                         + ",rst=" + num(pin(pins, "RST"));
    if (bus == BusSpi)
        return chip + ",spi,ss=" + num(pin(pins, "SDA / SS", -1)) + irqPart + ",rst=" + num(pin(pins, "RST", -1));
    std::string value = chip + ",i2c";
    // The core's pins need no mention
    int sda = -1, scl = -1;
    for (const PinRole &r : readerPins(mcuId, readerId, bus)) {
        if (r.role == "SDA")
            sda = r.defaultGpio;
        if (r.role == "SCL")
            scl = r.defaultGpio;
    }
    if (pin(pins, "SDA", sda) != sda || pin(pins, "SCL", scl) != scl)
        value += ",sda=" + num(pin(pins, "SDA")) + ",scl=" + num(pin(pins, "SCL"));
    value += ",addr=" + num(i2cAddress);
    if (nci)
        return value + nciPins;
    value += irqPart;
    if (has(pins, "RST"))
        value += ",rst=" + num(pin(pins, "RST"));
    return value;
}

std::vector<std::string> mcuCandidates(const std::string &reported, std::uint16_t usbProductId, std::uint16_t usbVendorId,
                          const std::string &board)
{
    // Board image: that board or none
    if (!board.empty()) {
        const std::string image = boardImage(reported, board);
        return image.empty() ? std::vector<std::string>() : std::vector<std::string>{image};
    }
    // Connector boards: chip, then USB ID
    std::vector<std::string> boards, byUsb;
    for (const ConnectorBoard &m : connectorBoards()) {
        if (!same(reported, m.chip))
            continue;
        if (m.vid == usbVendorId && has(m.pids, usbProductId))
            byUsb.push_back(m.id);
        boards.push_back(m.id);
    }
    if (!byUsb.empty())
        return byUsb;
    if (same(reported, "ESP8266"))
        return {"esp8266_d1mini"}; // only ESP8266 board so far
    if (same(reported, "ATMEGA328P"))
        return {"avr"};
    // R4 WiFi: sketch 0x1002, loader 0x006D (boards.txt)
    if (same(reported, "RA4M1"))
        return {usbProductId == 0x1002 || usbProductId == 0x006D ? "ra4m1_wifi" : "ra4m1"};
    std::string id = lower(reported);
    id.erase(std::remove(id.begin(), id.end(), '-'), id.end());
    // RP2040: Pico unless a toolhead USB ID matched
    for (const Mcu &m : mcus()) {
        if (m.id == id)
            return {id};
    }
    return boards;
}

std::string boardImage(const std::string &reported, const std::string &board)
{
    const Mcu *mcu = nullptr;
    for (const Mcu &each : mcus()) {
        if (each.id == board)
            mcu = &each;
    }
    if (!mcu)
        return {};
    // Connector boards: chip must fit; tools check others
    const ConnectorBoard *m = findConnectorBoard(board);
    if (m && !reported.empty() && !same(reported, m->chip))
        return {};
    return board;
}

BoardInfo boardInfo(const std::string &mcuId)
{
    const ConnectorBoard *m = findConnectorBoard(mcuId);
    return m ? m->info : BoardInfo();
}

std::vector<Text> wiringNotes(const std::string &mcu, const std::string &reader, int bus, const Pins &pins)
{
    const std::vector<PinRole> roles = readerPins(mcu, reader, bus);
    std::vector<Text> lines;
    std::map<int, std::string> used;
    for (const PinRole &r : roles) {
        const int gpio = pin(pins, r.role, -1);
        if (used.count(gpio))
            lines.push_back(OSC_TR("ReaderPanel", "%1 and %2 use the same pin.").arg(used[gpio]).arg(r.role));
        used[gpio] = r.role;
        for (const BoardPin &p : boardPins(mcu)) {
            if (p.gpio != gpio || r.fixed || gpio == r.defaultGpio) // the usual module fits
                continue;
            if (p.strap == 'L')
                lines.push_back(OSC_TR("ReaderPanel", "%1 is a boot pin and must be LOW at power-up.")
                             .arg(pinLabel(mcu, gpio)));
            else if (p.strap == 'H')
                lines.push_back(OSC_TR("ReaderPanel", "%1 is a boot pin and must be HIGH at power-up.")
                             .arg(pinLabel(mcu, gpio)));
        }
    }
    // ESP32-DevKitC V4 user guide, notes on J2, J3
    if (mcu == "esp32" && !roles.empty())
        lines.push_back(OSC_TR("ReaderPanel", "Leave the pins CMD, CLK and SD0 to SD3 (D0 to D3) free, otherwise the ESP32 does not "
                    "start."));
    const bool i2c = bus == BusI2c;
    // RP2040 Table 280: SDA/SCL 4n/4n+1 or 4n+2/4n+3
    const int sda = pin(pins, "SDA", -1), scl = pin(pins, "SCL", -1);
    if (i2c && (mcu == "rp2040" || mcu == "rp2350") && (sda % 2 != 0 || scl % 4 != sda % 4 + 1))
        lines.push_back(OSC_TR("ReaderPanel", "SDA and SCL must belong to the same I²C block: SDA on GPIO 0, 4, 8 "
                    "… with SCL on GPIO 1, 5, 9 …, or SDA on GPIO 2, 6, 10 … with "
                    "SCL on GPIO 3, 7, 11 …"));
    if (i2c && reader == "rc522")
        lines.push_back(OSC_TR("ReaderPanel", "The usual RC522 module is wired for SPI; I²C needs changes on the "
                    "module."));
    // Elechouse PN532 V3 manual, interface switch
    if (reader == "pn532" && !roles.empty()) {
        lines.push_back((i2c ? OSC_TR("ReaderPanel", "PN532 module switches: 1 ON, 2 OFF for I²C.")
                      : OSC_TR("ReaderPanel", "PN532 module switches: 1 OFF, 2 ON for SPI.")));
        // ITEAD PN532 NFC module
        lines.push_back((i2c ? OSC_TR("ReaderPanel", "Modules with the switches SET0 and SET1: SET0 on H, SET1 on L for I²C.")
                      : OSC_TR("ReaderPanel", "Modules with the switches SET0 and SET1: SET0 on L, SET1 on H for SPI.")));
        lines.push_back(OSC_TR("ReaderPanel", "On boards with 3.3 V signals, supply the PN532 with 3.3 V."));
    }
    // Elechouse CLRC663 V1 manual and schematic
    if (reader == "clrc663" && !roles.empty()) {
        lines.push_back((i2c ? OSC_TR("ReaderPanel", "CLRC663 module switches: 1 ON, 2 ON for I²C; address 0x2B "
                           "unless J1 or J2 is bridged.")
                      : OSC_TR("ReaderPanel", "CLRC663 module switches: 1 OFF, 2 OFF for SPI.")));
        lines.push_back(OSC_TR("ReaderPanel", "Pin 3V3 of the CLRC663 module may be an output: connect only 5 V and measure it before wiring it."));
        lines.push_back(OSC_TR("ReaderPanel", "CLRC663 modules with a pin SD: connect SD to GND."));
    }
    // Toolhead boards: connector, supply, power
    const BoardInfo board = boardInfo(mcu);
    if ((board.flags & DisplayBoard) && !roles.empty()) {
        if (!i2c)
            lines.push_back(OSC_TR("ReaderPanel", "The connector with IO2 to IO21 carries only signals: GND and 3.3 V are on the IIC "
                        "connector."));
        if (reader == "rc522")
            lines.push_back(OSC_TR("ReaderPanel", "Connect RST of the RC522 to 3.3 V."));
    }
    if (board.supplyMv == 5000)
        lines.push_back(OSC_TR("ReaderPanel", "The connector supplies 5 V; a 3.3 V reader needs a 3.3 V regulator."));
    else if (board.supplyMv == 3300)
        lines.push_back(OSC_TR("ReaderPanel", "The connector supplies 3.3 V for the reader."));
    else if (board.flags & SolderPads)
        lines.push_back(OSC_TR("ReaderPanel", "The pads carry no supply voltage; take 5 V from another connector "
                    "through a 3.3 V regulator."));
    if (board.flags & SolderPads)
        lines.push_back(OSC_TR("ReaderPanel", "The reader pins are solder pads without a connector."));
    if (board.flags & FanBoard)
        lines.push_back(OSC_TR("ReaderPanel", "The I²C pins are on the fan board header; remove the fan board "
                    "first."));
    if (board.flags & Logic5V)
        lines.push_back(OSC_TR("ReaderPanel", "A level shifter on the board puts 5 V signals on the I²C "
                    "connector."));
    if (board.flags & Needs24V)
        lines.push_back(OSC_TR("ReaderPanel", "The board runs only with 24 V at its power input; USB alone does not "
                    "power it."));
    else if (!board.usbJumper.empty())
        //: %1 = jumper name on the board, e.g. "J1 USBPWR"
        lines.push_back(OSC_TR("ReaderPanel", "Powered over USB only with the jumper %1 set.").arg(board.usbJumper));
    // Elechouse ST25R3916B module data sheet, M5Stack U216 page
    if (reader == "st25r3916" && !roles.empty()) {
        lines.push_back((i2c ? OSC_TR("ReaderPanel", "ST25R3916 on I²C: M5Stack NFC Unit (5 V, no IRQ pin), or the "
                           "Elechouse module with its solder pad I2C closed.")
                      : OSC_TR("ReaderPanel", "ST25R3916 on SPI: the Elechouse module as delivered.")));
        lines.push_back(OSC_TR("ReaderPanel", "The Elechouse module needs 5 V; its signals are 3.3 V."));
        lines.push_back(OSC_TR("ReaderPanel", "IRQ may stay unconnected."));
    }
    // PN5180 data sheet Tables 124, 128
    if (reader == "pn5180" && !roles.empty()) {
        lines.push_back(OSC_TR("ReaderPanel", "The PN5180 module needs 5 V (up to 250 mA) and 3.3 V (about 40 mA); its signals are 3.3 V."));
        if (pin(pins, "BUSY", -1) < 0)
            lines.push_back(OSC_TR("ReaderPanel", "Choose a free pin for BUSY."));
    }
    // Elechouse module schematics; UM10936, UM11495
    const bool pn7150 = reader == "pn7150", pn7160 = reader == "pn7160";
    if ((pn7150 || pn7160) && !roles.empty()) {
        lines.push_back(OSC_TR("ReaderPanel", "IRQ and VEN must both be connected."));
        if (pn7150)
            lines.push_back(OSC_TR("ReaderPanel", "PN7150 module: VBAT 3 to 5 V, PVDD 3.3 V."));
        else
            lines.push_back(OSC_TR("ReaderPanel", "PN7160 module: VDD 3.3 V, VANT 3.3 V or 5 V, DWL left open. Before 5 V on VANT check that "
                        "VDD and VANT are not connected (bridge R25)."));
        if (pn7160 && i2c)
            lines.push_back(OSC_TR("ReaderPanel", "The PN7160 module has no I²C pull-ups: 2.2 kΩ from SDA and "
                        "SCL to 3.3 V."));
    }
    return lines;
}

bool needsDtr(std::uint16_t usbVendorId, std::uint16_t usbProductId)
{
    // Leonardo, Uno R4 Minima (boards.txt)
    if (usbVendorId == 0x2341 && (usbProductId == 0x8036 || usbProductId == 0x0069))
        return true;
    for (const ConnectorBoard &m : connectorBoards()) {
        if (m.vid == usbVendorId && has(m.pids, usbProductId))
            return true;
    }
    return false;
}

} // namespace osc::hw

#endif // OSC_FEATURE_BOARD_TABLES

#ifndef HARDWARE_H
#define HARDWARE_H

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

// Bekannte Controller, Reader und Board-Pins
namespace hw {

// Chip maker, first sidebar list
struct Vendor
{
    QString id;
    QString name;
    QString boards;  // hint, e.g. Arduino boards
};

struct Mcu
{
    QString id;
    QString name;
    QString vendor;  // Vendor::id
    bool supported;  // Firmware vorhanden
    bool wifi;       // of the chip, or of one beside it
    bool bluetooth;
    bool experimental = false; // auf Hardware nicht getestet
};

// Buses of a reader module (flags)
enum ReaderBus { BusSpi = 1, BusI2c = 2 };

struct Reader
{
    QString id;
    QString name;
    bool supported;
    bool pcDevice;   // direkt am PC, ohne Controller
    int buses = BusSpi;
    QList<int> i2cAddresses = {}; // choices, first is the default
    bool experimental = false;    // driver not tested on hardware
    bool preferI2c = false;       // usual module: I2C
};

struct BoardPin
{
    QString label;   // Board-Beschriftung, z. B. "D8"
    int gpio;
    char strap;      // Startpegel 'L'/'H', 0 = frei
};

struct PinRole
{
    QString role;    // z. B. "SDA / SS"
    int defaultGpio;
    bool fixed;      // Hardware-SPI, nicht waehlbar
    bool optional = false; // may stay unused (-1)
};

const QList<Vendor> &vendors();
const QList<Mcu> &mcus();
const QList<Reader> &readers();
QList<BoardPin> boardPins(const QString &mcuId);
// bus 0: the reader's first bus
QList<PinRole> readerPins(const QString &mcuId, const QString &readerId, int bus = 0);
QString pinLabel(const QString &mcuId, int gpio);
// 8-bit AVR: no cfgset, always default pins
bool hasFixedPins(const QString &mcuId);
// The firmware joins a network and is found there
bool hasNetwork(const QString &mcuId);
// cfgset value; pins by role; empty if none
QString readerSetting(const QString &mcuId, const QString &readerId, int bus, int i2cAddress,
                      const QHash<QString, int> &pins);
// Reader ids for a reported chip, usual module first
QStringList readersForChip(const QString &chip, int bus);
// "mcu" of ready/ping; USB IDs tell boards with one chip apart
// Fitting boards; a reported "board" only
QStringList mcuCandidates(const QString &reported, quint16 usbProductId = 0,
                          quint16 usbVendorId = 0, const QString &board = {});
// Reported "board" if known and fitting, else empty
QString boardImage(const QString &reported, const QString &board);

// Toolhead boards: what the reader connector offers
enum BoardFlag {
    Needs24V = 1,    // USB alone does not power the board
    SolderPads = 2,  // reader pins are pads, no connector
    FanBoard = 4,    // I2C on the fan board header
    Logic5V = 8,     // level shifter, 5 V signals
    FpcAdapter = 16, // FPC connector, pin 1 unclear
    HeaterInDfu = 32, // ROM boot loader switches the heater on
    // 5 V for readers like the PN5180
    FiveVoltJumper = 64,   // Nano 33 IoT: VUSB only with SJ1
    FiveVoltUnclear = 128, // documents disagree on the 5 V pin
    UsbBudget500 = 256,    // 500 mA from USB for all outputs
    DisplayBoard = 512,    // I2C shared with touch, SPI header without supply
    BoardImage = 1024      // firmware for this board only
};
struct BoardInfo
{
    int supplyMv = 0;  // supply at the reader connector, 0: none
    int flags = 0;     // BoardFlag
    QString usbJumper; // jumper for USB power, empty: none needed
    QString fiveVolt;  // 5 V pin if the connector has 3.3 V
};
// Empty for boards without notes
BoardInfo boardInfo(const QString &mcuId);
// Native USB boards that send only with DTR set
bool needsDtr(quint16 usbVendorId, quint16 usbProductId);

} // namespace hw

#endif // HARDWARE_H

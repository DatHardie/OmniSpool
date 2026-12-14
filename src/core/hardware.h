#ifndef HARDWARE_H
#define HARDWARE_H

#include <QHash>
#include <QList>
#include <QString>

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
    bool wifi;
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
};

const QList<Vendor> &vendors();
const QList<Mcu> &mcus();
const QList<Reader> &readers();
QList<BoardPin> boardPins(const QString &mcuId);
// bus 0: the reader's first bus
QList<PinRole> readerPins(const QString &mcuId, const QString &readerId, int bus = 0);
QString pinLabel(const QString &mcuId, int gpio);
// cfgset value; pins by role; empty if none
QString readerSetting(const QString &mcuId, const QString &readerId, int bus, int i2cAddress,
                      const QHash<QString, int> &pins);
// "mcu" of ready/ping; USB IDs tell boards with one chip apart
QString mcuForDevice(const QString &reported, quint16 usbProductId = 0, quint16 usbVendorId = 0);
// Native USB boards that send only with DTR set
bool needsDtr(quint16 usbVendorId, quint16 usbProductId);

} // namespace hw

#endif // HARDWARE_H

#ifndef HARDWARE_H
#define HARDWARE_H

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

struct Reader
{
    QString id;
    QString name;
    bool supported;
    bool pcDevice;   // direkt am PC, ohne Controller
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
QList<PinRole> readerPins(const QString &mcuId, const QString &readerId);
QString pinLabel(const QString &mcuId, int gpio);
// "mcu" of ready/ping; USB product ID tells Uno R4 boards apart
QString mcuForDevice(const QString &reported, quint16 usbProductId = 0);

} // namespace hw

#endif // HARDWARE_H

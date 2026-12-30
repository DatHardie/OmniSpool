#include "usbreader.h"

#include "hardware.h"

#include <QFileInfo>
#include <QRegularExpression>
#include <QSettings>
#include <QUrl>

using namespace Qt::StringLiterals;

namespace {

#ifdef Q_OS_LINUX
// CP2102 boards all say "0001"
constexpr qsizetype MinSerial = 8;
#endif

// Elsewhere Qt may tell the hub's serial number
QString deviceOf(const FirmwareFlasher::Port &port)
{
#ifdef Q_OS_LINUX
    // Socket and interface: .../1-9.2:1.0/ttyUSB0
    static const QRegularExpression socket(u"/(\\d+-[\\d.]+):([\\d.]+)(/|$)"_s);
    const QRegularExpressionMatch match = socket.match(
        QFileInfo(u"/sys/class/tty/%1/device"_s.arg(port.name)).canonicalFilePath());
    if (port.serial.size() >= MinSerial)
        return port.serial + u':' + match.captured(2);
    if (match.hasMatch())
        return match.captured(1) + u':' + match.captured(2);
#endif
    return port.name; // bound to the device
}

// Settings key; empty: no USB device
QString key(const FirmwareFlasher::Port &port)
{
    const QString device = UsbReader::device(port);
    return device.isEmpty() ? QString() : u"reader/usb/"_s + device;
}

} // namespace

QString UsbReader::device(const FirmwareFlasher::Port &port)
{
    if (port.vid == 0)
        return {};
    return u"%1-%2-%3"_s.arg(port.vid, 4, 16, u'0').arg(port.pid, 4, 16, u'0')
        .arg(QString::fromLatin1(QUrl::toPercentEncoding(deviceOf(port))));
}

bool UsbReader::mayBe(const QString &device, const QString &other)
{
    static const QRegularExpression socket(u"^([0-9a-f]{4}-[0-9a-f]{4}-)\\d+-[\\d.]+%3A"_s);
    const QRegularExpressionMatch saved = socket.match(device), now = socket.match(other);
    return saved.hasMatch() && now.hasMatch() && saved.captured(1) == now.captured(1);
}

QString UsbReader::name() const
{
    const hw::Mcu *board = hw::findMcu(mcu);
    if (!board)
        return {};
    return chip.isEmpty() ? board->name : u"%1 · %2"_s.arg(board->name, chip);
}

UsbReader UsbReader::known(const FirmwareFlasher::Port &port)
{
    const QString device = key(port);
    const QStringList stored = device.isEmpty() ? QStringList() : QSettings().value(device).toStringList();
    return stored.size() == 2 ? UsbReader{stored.first(), stored.last()} : UsbReader();
}

void UsbReader::remember(const FirmwareFlasher::Port &port) const
{
    const QString device = key(port);
    if (const QStringList stored{mcu, chip}; !device.isEmpty() && QSettings().value(device).toStringList() != stored)
        QSettings().setValue(device, stored);
}

void UsbReader::forget(const FirmwareFlasher::Port &port)
{
    if (const QString device = key(port); !device.isEmpty())
        QSettings().remove(device);
}

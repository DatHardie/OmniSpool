#include "hardware.h"

#include "corebridge.h"

// Qt types around osc::hw
namespace hw {

namespace {

using corebridge::fromStd;
using corebridge::orNull;
using corebridge::toStd;

template <typename Map>
osc::hw::Pins toCore(const Map &pins)
{
    osc::hw::Pins out;
    for (auto it = pins.cbegin(); it != pins.cend(); ++it)
        out[toStd(it.key())] = it.value();
    return out;
}

} // namespace

const QList<Vendor> &vendors()
{
    static const QList<Vendor> list = [] {
        QList<Vendor> out;
        for (const osc::hw::Vendor &v : osc::hw::vendors())
            out.append({fromStd(v.id), fromStd(v.name), orNull(v.boards)});
        return out;
    }();
    return list;
}

const QList<Mcu> &mcus()
{
    static const QList<Mcu> list = [] {
        QList<Mcu> out;
        for (const osc::hw::Mcu &m : osc::hw::mcus())
            out.append({fromStd(m.id), fromStd(m.name), fromStd(m.vendor), m.wifi, m.bluetooth,
                        m.experimental});
        return out;
    }();
    return list;
}

const Mcu *findMcu(const QString &id)
{
    for (const Mcu &m : mcus()) {
        if (m.id == id)
            return &m;
    }
    return nullptr;
}

const QList<Reader> &readers()
{
    static const QList<Reader> list = [] {
        QList<Reader> out;
        for (const osc::hw::Reader &r : osc::hw::readers())
            out.append({fromStd(r.id), fromStd(r.name), r.supported, r.pcDevice, r.buses,
                        QList<int>(r.i2cAddresses.begin(), r.i2cAddresses.end()), r.experimental, r.preferI2c});
        return out;
    }();
    return list;
}

QList<BoardPin> boardPins(const QString &mcuId)
{
    QList<BoardPin> out;
    for (const osc::hw::BoardPin &p : osc::hw::boardPins(toStd(mcuId)))
        out.append({orNull(p.label), p.gpio, p.strap});
    return out;
}

QList<PinRole> readerPins(const QString &mcuId, const QString &readerId, int bus)
{
    QList<PinRole> out;
    for (const osc::hw::PinRole &r : osc::hw::readerPins(toStd(mcuId), toStd(readerId), bus))
        out.append({fromStd(r.role), r.defaultGpio, r.fixed, r.optional});
    return out;
}

QString pinLabel(const QString &mcuId, int gpio)
{
    return fromStd(osc::hw::pinLabel(toStd(mcuId), gpio));
}

bool hasFixedPins(const QString &mcuId)
{
    return osc::hw::hasFixedPins(toStd(mcuId));
}

bool hasNetwork(const QString &mcuId)
{
    return osc::hw::hasNetwork(toStd(mcuId));
}

QJsonObject settingCommand(const QString &value)
{
    return corebridge::toQJsonObject(osc::hw::settingCommand(toStd(value)));
}

QString readerSetting(const QString &mcuId, const QString &readerId, int bus, int i2cAddress,
                      const QHash<QString, int> &pins)
{
    return orNull(osc::hw::readerSetting(toStd(mcuId), toStd(readerId), bus, i2cAddress, toCore(pins)));
}

QStringList readersForChip(const QString &chip, int bus)
{
    return corebridge::toQStringList(osc::hw::readersForChip(toStd(chip), bus));
}

QStringList mcuCandidates(const QString &reported, quint16 usbProductId, quint16 usbVendorId, const QString &board)
{
    return corebridge::toQStringList(
        osc::hw::mcuCandidates(toStd(reported), usbProductId, usbVendorId, toStd(board)));
}

QString boardImage(const QString &reported, const QString &board)
{
    return orNull(osc::hw::boardImage(toStd(reported), toStd(board)));
}

BoardInfo boardInfo(const QString &mcuId)
{
    const osc::hw::BoardInfo info = osc::hw::boardInfo(toStd(mcuId));
    return {info.supplyMv, info.flags, orNull(info.usbJumper)};
}

QStringList wiringNotes(const QString &mcuId, const QString &readerId, int bus, const QMap<QString, int> &pins)
{
    return corebridge::toQStringList(osc::hw::wiringNotes(toStd(mcuId), toStd(readerId), bus, toCore(pins)));
}

bool needsDtr(quint16 usbVendorId, quint16 usbProductId)
{
    return osc::hw::needsDtr(usbVendorId, usbProductId);
}

} // namespace hw

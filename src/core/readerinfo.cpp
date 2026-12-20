#include "readerinfo.h"

#include "corebridge.h"
#include "protocol.h"

#include <QJsonArray>

using namespace Qt::StringLiterals;

namespace {

// Strings of a JSON array
void stringList(const QJsonValue &value, QStringList *out)
{
    out->clear();
    for (const QJsonValue &entry : value.toArray()) {
        if (entry.isString())
            out->append(entry.toString());
    }
}

// One entry per slot, also without chip
QList<ReaderInfo::Frontend> parseReaders(const QJsonValue &value)
{
    QList<ReaderInfo::Frontend> readers;
    for (const QJsonValue &entry : value.toArray()) {
        const QJsonObject o = entry.toObject();
        ReaderInfo::Frontend f;
        f.chip = o.value(proto::str(SP_KEY_CHIP)).toString();
        f.version = o.value(proto::str(SP_KEY_VER)).toString();
        stringList(o.value(proto::str(SP_KEY_RF)), &f.rf);
        stringList(o.value(proto::str(SP_KEY_RAW)), &f.raw);
        f.bus = o.value(proto::str(SP_KEY_BUS)).toString();
        readers.append(f);
    }
    return readers;
}

} // namespace

ReaderInfo ReaderInfo::fromMessage(const QJsonObject &message)
{
    using corebridge::toStrings;
    ReaderInfo info;
    info.m_device = message.value(proto::str(SP_KEY_DEVICE)).toString();
    info.m_mcu = message.value(proto::str(SP_KEY_MCU)).toString();
    info.m_board = message.value(proto::str(SP_KEY_BOARD)).toString();
    stringList(message.value(proto::str(SP_KEY_CMDS)), &info.m_commands);
    info.m_readers = parseReaders(message.value(proto::str(SP_KEY_READERS)));
    stringList(message.value(proto::str(SP_KEY_CHIPS)), &info.m_chips);
    stringList(message.value(proto::str(SP_KEY_EVENTS)), &info.m_events);

    osc::ReaderInfo &c = info.m_core;
    c.valid = true;
    c.protocol = osc::ReaderInfo::protocolOf(message.value(proto::str(SP_KEY_PROTO)).toInt(1));
    c.firmware = message.value(proto::str(SP_KEY_FW)).toInt(0);
    c.device = corebridge::toStd(info.m_device);
    c.mcu = corebridge::toStd(info.m_mcu);
    c.board = corebridge::toStd(info.m_board);
    c.commands = toStrings(info.m_commands);
    for (const Frontend &f : std::as_const(info.m_readers))
        c.readers.push_back({corebridge::toStd(f.chip), corebridge::toStd(f.version), toStrings(f.rf),
                             toStrings(f.raw), corebridge::toStd(f.bus)});
    c.chips = toStrings(info.m_chips);
    c.maxLine = osc::ReaderInfo::limitOf(message.value(proto::str(SP_KEY_MAXLINE)).toInteger(-1));
    c.maxData = osc::ReaderInfo::limitOf(message.value(proto::str(SP_KEY_MAXDATA)).toInteger(-1));
    c.events = toStrings(info.m_events);
    return info;
}

bool ReaderInfo::supports(QLatin1StringView command) const
{
    return m_core.supports(corebridge::toStd(QString(command)));
}

bool ReaderInfo::hasEvent(QLatin1StringView event) const
{
    return m_core.hasEvent(corebridge::toStd(QString(event)));
}

bool ReaderInfo::hasChip(int reader) const
{
    return m_core.hasChip(reader);
}

bool ReaderInfo::hasRf(QLatin1StringView rf, int reader) const
{
    return m_core.hasRf(corebridge::toStd(QString(rf)), reader);
}

bool ReaderInfo::hasRaw(QLatin1StringView ability, int reader) const
{
    return m_core.hasRaw(corebridge::toStd(QString(ability)), reader);
}

bool ReaderInfo::hasFullRaw(int reader) const
{
    return m_core.hasFullRaw(reader);
}

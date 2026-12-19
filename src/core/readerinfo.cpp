#include "readerinfo.h"

#include "protocol.h"

#include <QJsonArray>

#include <limits>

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

// Positive limit, else the default
int limit(const QJsonValue &value)
{
    const qint64 n = value.toInteger(-1);
    return n > 0 ? int(qMin<qint64>(n, std::numeric_limits<int>::max())) : ReaderInfo::DefaultLimit;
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
    ReaderInfo info;
    info.m_valid = true;
    info.m_protocol = qMax(1, message.value(proto::str(SP_KEY_PROTO)).toInt(1));
    info.m_firmware = message.value(proto::str(SP_KEY_FW)).toInt(0);
    info.m_device = message.value(proto::str(SP_KEY_DEVICE)).toString();
    info.m_mcu = message.value(proto::str(SP_KEY_MCU)).toString();
    info.m_board = message.value(proto::str(SP_KEY_BOARD)).toString();

    stringList(message.value(proto::str(SP_KEY_CMDS)), &info.m_commands);
    info.m_readers = parseReaders(message.value(proto::str(SP_KEY_READERS)));
    stringList(message.value(proto::str(SP_KEY_CHIPS)), &info.m_chips);
    info.m_maxLine = limit(message.value(proto::str(SP_KEY_MAXLINE)));
    info.m_maxData = limit(message.value(proto::str(SP_KEY_MAXDATA)));
    stringList(message.value(proto::str(SP_KEY_EVENTS)), &info.m_events);
    return info;
}

bool ReaderInfo::supports(QLatin1StringView command) const
{
    return m_commands.contains(command);
}

bool ReaderInfo::hasEvent(QLatin1StringView event) const
{
    return m_events.contains(event);
}

bool ReaderInfo::hasChip(int reader) const
{
    return reader >= 0 && reader < m_readers.size() && !m_readers.at(reader).chip.isEmpty();
}

bool ReaderInfo::hasRf(QLatin1StringView rf, int reader) const
{
    return reader >= 0 && reader < m_readers.size() && m_readers.at(reader).rf.contains(rf);
}

bool ReaderInfo::hasRaw(QLatin1StringView ability, int reader) const
{
    return reader >= 0 && reader < m_readers.size() && m_readers.at(reader).raw.contains(ability);
}

bool ReaderInfo::hasFullRaw(int reader) const
{
    return hasRaw(proto::str(SP_RAW_BITS), reader) && hasRaw(proto::str(SP_RAW_NOCRC), reader);
}

#include "readerinfo.h"

#include "protocol.h"

#include <QJsonArray>

#include <limits>

using namespace Qt::StringLiterals;

namespace {

// Strings of a JSON array; false if no array
bool stringList(const QJsonValue &value, QStringList *out)
{
    if (!value.isArray())
        return false;
    out->clear();
    for (const QJsonValue &entry : value.toArray()) {
        if (entry.isString())
            out->append(entry.toString());
    }
    return true;
}

// Commands of firmware without "cmds"
QStringList legacyCommands(int protocol)
{
    QStringList cmds{proto::str(SP_CMD_PING), proto::str(SP_CMD_SCAN),
                     proto::str(SP_CMD_BAMBU_KDF), proto::str(SP_CMD_BAMBU_READ),
                     proto::str(SP_CMD_BAMBU_WRITE)};
    if (protocol >= 2) {
        cmds << proto::str(SP_CMD_NTAG_READ) << proto::str(SP_CMD_NTAG_WRITE)
             << proto::str(SP_CMD_NTAG_PROTECT) << proto::str(SP_CMD_NTAG_UNPROTECT)
             << proto::str(SP_CMD_NTAG_LOCK);
    }
    return cmds;
}

QList<ReaderInfo::Frontend> parseReaders(const QJsonValue &value, bool *present)
{
    QList<ReaderInfo::Frontend> readers;
    *present = value.isArray();
    for (const QJsonValue &entry : value.toArray()) {
        const QJsonObject o = entry.toObject();
        const QJsonValue chip = o.value(proto::str(SP_KEY_CHIP));
        if (!chip.isString())
            continue;
        ReaderInfo::Frontend f;
        f.chip = chip.toString();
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

    if (!stringList(message.value(proto::str(SP_KEY_CMDS)), &info.m_commands))
        info.m_commands = legacyCommands(info.m_protocol);

    bool readersPresent = false;
    info.m_readers = parseReaders(message.value(proto::str(SP_KEY_READERS)), &readersPresent);
    if (!readersPresent) // older firmware: one RC522
        info.m_readers = {Frontend{u"MFRC522"_s, QString(), {proto::str(SP_RF_14A)}, {}}};

    const qint64 maxLine = message.value(proto::str(SP_KEY_MAXLINE)).toInteger(-1);
    if (maxLine > 0)
        info.m_maxLine = int(qMin<qint64>(maxLine, std::numeric_limits<int>::max()));

    stringList(message.value(proto::str(SP_KEY_ENC)), &info.m_encodings);
    if (!info.m_encodings.contains(proto::str(SP_ENC_HEX)))
        info.m_encodings.prepend(proto::str(SP_ENC_HEX));
    stringList(message.value(proto::str(SP_KEY_EVENTS)), &info.m_events);
    stringList(message.value(proto::str(SP_KEY_OPTS)), &info.m_options);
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

bool ReaderInfo::hasOption(QLatin1StringView key) const
{
    return m_options.contains(key);
}

bool ReaderInfo::hasEncoding(QLatin1StringView encoding) const
{
    return m_encodings.contains(encoding);
}

bool ReaderInfo::hasRf(QLatin1StringView rf, int reader) const
{
    return reader >= 0 && reader < m_readers.size() && m_readers.at(reader).rf.contains(rf);
}

bool ReaderInfo::hasRaw(QLatin1StringView ability, int reader) const
{
    return reader >= 0 && reader < m_readers.size() && m_readers.at(reader).raw.contains(ability);
}

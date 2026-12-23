#include "readerinfo.h"

#include "corebridge.h"
#include "protocol.h"

#include <QCoreApplication>

using namespace Qt::StringLiterals;

ReaderInfo ReaderInfo::fromMessage(const QJsonObject &message)
{
    using corebridge::fromStd;
    using corebridge::toQStringList;
    ReaderInfo info;
    const osc::ReaderInfo &c = info.m_core = osc::json::readInfo(corebridge::Value(message));
    info.m_device = fromStd(c.device);
    info.m_mcu = fromStd(c.mcu);
    info.m_hasMcu = message.value(proto::str(SP_KEY_MCU)).isString();
    info.m_board = fromStd(c.board);
    info.m_commands = toQStringList(c.commands);
    for (const osc::ReaderInfo::Frontend &f : c.readers)
        info.m_readers.append({fromStd(f.chip), fromStd(f.version), toQStringList(f.rf), toQStringList(f.raw),
                               fromStd(f.bus)});
    info.m_chips = toQStringList(c.chips);
    info.m_events = toQStringList(c.events);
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

QString ReaderInfo::noNfcV() const
{
    // Without a chip the reader itself answers
    if (!hasChip() || hasRf(proto::str(SP_RF_15693)))
        return {};
    return QCoreApplication::translate("Cli", "The reader chip %1 has no NFC-V support (ISO 15693) in this "
                                              "firmware.").arg(m_readers.first().chip);
}

bool ReaderInfo::hasRaw(QLatin1StringView ability, int reader) const
{
    return m_core.hasRaw(corebridge::toStd(QString(ability)), reader);
}

bool ReaderInfo::hasFullRaw(int reader) const
{
    return m_core.hasFullRaw(reader);
}

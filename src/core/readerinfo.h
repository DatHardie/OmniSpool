#ifndef READERINFO_H
#define READERINFO_H

#include <OscReaderInfo.h>

#include <QJsonObject>
#include <QLatin1StringView>
#include <QList>
#include <QString>
#include <QStringList>

// Identification and capabilities from "ready" or ping
class ReaderInfo
{
public:
    // One reader slot
    struct Frontend
    {
        QString chip; // empty: no reader chip found
        QString version;
        QStringList rf;
        QStringList raw; // SP_RAW_*
        QString bus;     // SP_BUS_*, empty if not sent
    };

    // Older firmware: only recognized and updated
    static constexpr int MinProtocol = osc::ReaderInfo::MinProtocol;
    static constexpr int MinFirmware = osc::ReaderInfo::MinFirmware;
    // Both limits if the reader names none
    static constexpr int DefaultLimit = osc::ReaderInfo::DefaultLimit;

    ReaderInfo() = default;
    static ReaderInfo fromMessage(const QJsonObject &message);

    const osc::ReaderInfo &core() const { return m_core; }
    bool isValid() const { return m_core.valid; }
    bool isSupported() const { return m_core.isSupported(); }
    int protocol() const { return m_core.protocol; }
    int firmware() const { return m_core.firmware; }
    QString device() const { return m_device; }
    QString mcu() const { return m_mcu; }
    bool hasMcu() const { return m_hasMcu; } // sent, maybe empty
    QString board() const { return m_board; } // image id; empty: choose by mcu
    QStringList commands() const { return m_commands; }
    QList<Frontend> readers() const { return m_readers; }
    QStringList chips() const { return m_chips; } // accepted by the reader setting
    int maxLine() const { return m_core.maxLine; }
    int maxData() const { return m_core.maxData; } // data bytes per reply
    QStringList events() const { return m_events; }

    bool supports(QLatin1StringView command) const;
    bool hasEvent(QLatin1StringView event) const;
    bool hasChip(int reader = 0) const;
    bool hasRf(QLatin1StringView rf, int reader = 0) const;
    // Why it has no NFC-V, else empty
    QString noNfcV() const;
    bool hasRaw(QLatin1StringView ability, int reader = 0) const;
    bool hasFullRaw(int reader = 0) const; // short frames, frames without CRC

private:
    osc::ReaderInfo m_core; // decides
    // Qt copies of its strings, as sent
    QString m_device;
    QString m_mcu;
    bool m_hasMcu = false;
    QString m_board;
    QStringList m_commands;
    QList<Frontend> m_readers;
    QStringList m_chips;
    QStringList m_events;
};

#endif // READERINFO_H

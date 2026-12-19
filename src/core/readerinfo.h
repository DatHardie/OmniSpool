#ifndef READERINFO_H
#define READERINFO_H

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
    static constexpr int MinProtocol = 16;
    static constexpr int MinFirmware = 32;
    // Both limits if the reader names none
    static constexpr int DefaultLimit = 300;

    ReaderInfo() = default;
    static ReaderInfo fromMessage(const QJsonObject &message);

    bool isValid() const { return m_valid; }
    bool isSupported() const { return m_valid && m_protocol >= MinProtocol; }
    int protocol() const { return m_protocol; }
    int firmware() const { return m_firmware; }
    QString device() const { return m_device; }
    QString mcu() const { return m_mcu; }
    QString board() const { return m_board; } // image id; empty: choose by mcu
    QStringList commands() const { return m_commands; }
    QList<Frontend> readers() const { return m_readers; }
    QStringList chips() const { return m_chips; } // accepted by the reader setting
    int maxLine() const { return m_maxLine; }
    int maxData() const { return m_maxData; } // data bytes per reply
    QStringList events() const { return m_events; }

    bool supports(QLatin1StringView command) const;
    bool hasEvent(QLatin1StringView event) const;
    bool hasChip(int reader = 0) const;
    bool hasRf(QLatin1StringView rf, int reader = 0) const;
    bool hasRaw(QLatin1StringView ability, int reader = 0) const;
    bool hasFullRaw(int reader = 0) const; // short frames, frames without CRC

private:
    bool m_valid = false;
    int m_protocol = 0;
    int m_firmware = 0;
    QString m_device;
    QString m_mcu;
    QString m_board;
    QStringList m_commands;
    QList<Frontend> m_readers;
    QStringList m_chips;
    int m_maxLine = DefaultLimit;
    int m_maxData = DefaultLimit;
    QStringList m_events;
};

#endif // READERINFO_H

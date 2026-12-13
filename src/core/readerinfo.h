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
    // One RF front end of the reader
    struct Frontend
    {
        QString chip;
        QString version;
        QStringList rf;
        QStringList raw; // protocol 4: SP_RAW_*
        QString bus;     // protocol 10: SP_BUS_*, empty if not sent
    };

    // Line limit of protocol 1 and 2 firmware
    static constexpr int LegacyMaxLine = 8192;

    ReaderInfo() = default;
    static ReaderInfo fromMessage(const QJsonObject &message);

    bool isValid() const { return m_valid; }
    int protocol() const { return m_protocol; }
    int firmware() const { return m_firmware; }
    QString device() const { return m_device; }
    QString mcu() const { return m_mcu; }
    QStringList commands() const { return m_commands; }
    QList<Frontend> readers() const { return m_readers; }
    int maxLine() const { return m_maxLine; }
    QStringList encodings() const { return m_encodings; }
    QStringList events() const { return m_events; }
    QStringList options() const { return m_options; }

    bool supports(QLatin1StringView command) const;
    bool hasEvent(QLatin1StringView event) const;
    bool hasOption(QLatin1StringView key) const;
    bool hasEncoding(QLatin1StringView encoding) const;
    bool hasRf(QLatin1StringView rf, int reader = 0) const;
    bool hasRaw(QLatin1StringView ability, int reader = 0) const;

private:
    bool m_valid = false;
    int m_protocol = 0;
    int m_firmware = 0;
    QString m_device;
    QString m_mcu;
    QStringList m_commands;
    QList<Frontend> m_readers;
    int m_maxLine = LegacyMaxLine;
    QStringList m_encodings;
    QStringList m_events;
    QStringList m_options;
};

#endif // READERINFO_H

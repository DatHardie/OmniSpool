#ifndef LOOPBACKDEVICE_H
#define LOOPBACKDEVICE_H

#include <QIODevice>
#include <QJsonDocument>
#include <QJsonObject>

// Ersatz fuer den seriellen Port in Tests
class LoopbackDevice : public QIODevice
{
    Q_OBJECT

public:
    explicit LoopbackDevice(QObject *parent = nullptr)
        : QIODevice(parent)
    {
        open(QIODevice::ReadWrite | QIODevice::Unbuffered);
    }

    // Daten "vom Reader" einspeisen
    void feed(const QByteArray &data)
    {
        m_incoming += data;
        emit readyRead();
    }

    // Protocol 3: reply with the last command's id
    void feedReply(const QByteArray &json)
    {
        QJsonObject reply = QJsonDocument::fromJson(json).object();
        if (!m_lastId.isUndefined() && !reply.contains(QStringLiteral("id")))
            reply.insert(QStringLiteral("id"), m_lastId);
        feed(QJsonDocument(reply).toJson(QJsonDocument::Compact) + '\n');
    }

    QByteArray takeWritten()
    {
        QByteArray out = m_written;
        m_written.clear();
        return out;
    }

    bool isSequential() const override { return true; }
    qint64 bytesAvailable() const override
    {
        return m_incoming.size() + QIODevice::bytesAvailable();
    }

protected:
    qint64 readData(char *data, qint64 maxSize) override
    {
        const qint64 n = qMin(maxSize, qint64(m_incoming.size()));
        memcpy(data, m_incoming.constData(), size_t(n));
        m_incoming.remove(0, n);
        return n;
    }

    qint64 writeData(const char *data, qint64 size) override
    {
        m_written.append(data, size);
        const QJsonObject command = QJsonDocument::fromJson(QByteArray(data, size)).object();
        if (!command.isEmpty())
            m_lastId = command.value(QStringLiteral("id"));
        return size;
    }

private:
    QByteArray m_incoming;
    QByteArray m_written;
    QJsonValue m_lastId{QJsonValue::Undefined};
};

#endif // LOOPBACKDEVICE_H

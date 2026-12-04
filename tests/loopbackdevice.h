#ifndef LOOPBACKDEVICE_H
#define LOOPBACKDEVICE_H

#include <QIODevice>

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
        return size;
    }

private:
    QByteArray m_incoming;
    QByteArray m_written;
};

#endif // LOOPBACKDEVICE_H

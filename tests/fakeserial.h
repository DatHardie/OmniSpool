#ifndef FAKESERIAL_H
#define FAKESERIAL_H

#include <QByteArray>
#include <QString>

#ifdef Q_OS_LINUX
#include <fcntl.h>
#include <poll.h>
#include <stdlib.h>
#include <unistd.h>

// Serial port of a reader, can be unplugged
class FakeSerial
{
public:
    FakeSerial()
        : m_master(::posix_openpt(O_RDWR | O_NOCTTY))
    {
        if (m_master >= 0 && ::grantpt(m_master) == 0 && ::unlockpt(m_master) == 0)
            m_name = QString::fromLocal8Bit(::ptsname(m_master));
    }
    ~FakeSerial() { unplug(); }
    Q_DISABLE_COPY_MOVE(FakeSerial)

    QString name() const { return m_name; } // empty: no pseudo terminal
    bool feed(const QByteArray &data)
    {
        return ::write(m_master, data.constData(), size_t(data.size())) == ssize_t(data.size());
    }
    QByteArray takeWritten()
    {
        QByteArray out;
        char data[1024];
        for (pollfd p{m_master, POLLIN, 0}; m_master >= 0 && ::poll(&p, 1, 0) > 0;) {
            const ssize_t n = ::read(m_master, data, sizeof data);
            if (n <= 0)
                break;
            out.append(data, n);
        }
        return out;
    }
    // The open port reports a lost device
    void unplug()
    {
        if (m_master >= 0)
            ::close(m_master);
        m_master = -1;
    }

private:
    int m_master;
    QString m_name;
};
#endif

#endif // FAKESERIAL_H

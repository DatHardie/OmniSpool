#ifndef FAKEFILES_H
#define FAKEFILES_H

#include <QByteArray>
#include <QCryptographicHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QStringList>
#include <QTcpServer>
#include <QTcpSocket>

// Web server of a data source
class FakeFiles : public QTcpServer
{
public:
    QMap<QString, QByteArray> files;
    QStringList requests;
    int status = 200;
    bool silent = false;
    QString cut; // this file breaks off
    QString mute; // no answer for this file
    bool endless = false; // an error page without end
    QMap<QString, QByteArray> headers; // more of them, with line ends

    FakeFiles()
    {
        listen(QHostAddress::LocalHost);
        connect(this, &QTcpServer::newConnection, this, [this] {
            QTcpSocket *s = nextPendingConnection();
            connect(s, &QTcpSocket::readyRead, this, [this, s] { answer(s); });
            connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
        });
    }

    QString url() const { return QStringLiteral("http://127.0.0.1:%1/database/").arg(serverPort()); }

private:
    void answer(QTcpSocket *s)
    {
        const QByteArray path = s->readAll().split(' ').value(1);
        const QString name = QString::fromUtf8(path).section(QStringLiteral("/database/"), 1);
        requests << name;
        if (silent || name == mute)
            return;
        if (endless) {
            s->write("HTTP/1.1 500 x\r\nContent-Length: 1000000000\r\n\r\n" + QByteArray(2 * 1024 * 1024, 'x'));
            return;
        }
        const int code = !files.contains(name) ? 404 : status;
        const QByteArray body = files.value(name);
        s->write("HTTP/1.1 " + QByteArray::number(code) + " x\r\nContent-Length: " + QByteArray::number(body.size())
                 + "\r\n" + headers.value(name) + "Connection: close\r\n\r\n"
                 + (name == cut ? body.left(body.size() / 2) : body));
        s->disconnectFromHost();
    }
};

// Branch "data": index.json and packed files
class FakeDataBranch : public FakeFiles
{
public:
    void put(const QString &name, const QByteArray &date, const QByteArray &data)
    {
        const QString file = name + QStringLiteral("-0a1b.z");
        files[file] = qCompress(data).sliced(4);
        change(name, QStringLiteral("file"), file);
        change(name, QStringLiteral("date"), QString::fromLatin1(date));
        change(name, QStringLiteral("packed"), files[file].size());
        change(name, QStringLiteral("size"), data.size());
        change(name, QStringLiteral("sha256"),
               QString::fromLatin1(QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex()));
    }
    void change(const QString &name, const QString &key, const QJsonValue &value)
    {
        QJsonObject entry = m_entries[name].toObject();
        entry[key] = value;
        m_entries[name] = entry;
        files[QStringLiteral("index.json")] = QJsonDocument(m_entries).toJson();
    }

private:
    QJsonObject m_entries;
};

#endif // FAKEFILES_H

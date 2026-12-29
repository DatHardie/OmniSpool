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

#include <functional>
#include <utility>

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
    // All others; body: of a POST
    std::function<QByteArray(const QString &name, const QByteArray &body)> made;

    FakeFiles()
    {
        listen(QHostAddress::LocalHost);
        connect(this, &QTcpServer::newConnection, this, [this] {
            QTcpSocket *s = nextPendingConnection();
            connect(s, &QTcpSocket::readyRead, this, [this, s, request = QByteArray()]() mutable {
                request += s->readAll();
                const qsizetype end = request.indexOf("\r\n\r\n");
                if (end >= 0 && request.size() - end - 4 >= lengthIn(request.first(end)))
                    answer(s, std::exchange(request, {}), end + 4);
            });
            connect(s, &QTcpSocket::disconnected, s, &QObject::deleteLater);
        });
    }

    QString url() const { return QStringLiteral("http://127.0.0.1:%1/database/").arg(serverPort()); }

private:
    static qsizetype lengthIn(const QByteArray &head)
    {
        const QByteArray key = "\r\ncontent-length:";
        const qsizetype at = head.toLower().indexOf(key);
        return at < 0 ? 0 : head.sliced(at + key.size()).split('\r').first().trimmed().toLongLong();
    }

    void answer(QTcpSocket *s, const QByteArray &request, qsizetype bodyAt)
    {
        const QByteArray path = request.split(' ').value(1);
        const QString name = QString::fromUtf8(path).section(QStringLiteral("/database/"), 1);
        requests << name;
        if (silent || name == mute)
            return;
        if (endless) {
            s->write("HTTP/1.1 500 x\r\nContent-Length: 1000000000\r\n\r\n" + QByteArray(2 * 1024 * 1024, 'x'));
            return;
        }
        const QByteArray body = !files.contains(name) && made ? made(name, request.sliced(bodyAt)) : files.value(name);
        const int code = !files.contains(name) && body.isNull() ? 404 : status;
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

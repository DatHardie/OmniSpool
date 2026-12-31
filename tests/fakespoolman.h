#ifndef FAKESPOOLMAN_H
#define FAKESPOOLMAN_H

#include <QHash>
#include <QHostAddress>
#include <QObject>
#include <QPointer>
#include <QQueue>
#include <QTcpServer>
#include <QTcpSocket>

#include <utility>

using namespace Qt::StringLiterals;

inline QByteArray fakeSpoolmanReason(int status)
{
    switch (status) {
    case 200: return "OK"_ba;
    case 201: return "Created"_ba;
    case 204: return "No Content"_ba;
    case 302: return "Found"_ba;
    case 400: return "Bad Request"_ba;
    case 401: return "Unauthorized"_ba;
    case 404: return "Not Found"_ba;
    case 409: return "Conflict"_ba;
    default: return "Internal Server Error"_ba;
    }
}

// Minimal HTTP/1.1 server standing in for Spoolman
class FakeSpoolman : public QObject
{
    Q_OBJECT

public:
    struct Request
    {
        QByteArray method;
        QByteArray target;
        QHash<QByteArray, QByteArray> headers; // lower-case names
        QByteArray body;
    };

    explicit FakeSpoolman(QObject *parent = nullptr)
        : QObject(parent)
    {
        connect(&m_server, &QTcpServer::newConnection, this, &FakeSpoolman::onConnection);
        m_server.listen(QHostAddress::LocalHost, 0);
    }

    bool isListening() const { return m_server.isListening(); }
    QString url(const QString &basePath = QString()) const
    {
        return u"http://127.0.0.1:%1%2"_s.arg(m_server.serverPort()).arg(basePath);
    }
    void reply(int status, const QByteArray &body = {}, const QByteArray &headers = {})
    {
        m_replies.enqueue({status, body, headers});
    }
    // Accept the request, never answer
    void hang() { m_replies.enqueue({0, {}, {}}); }
    // Those of hang(): the connection breaks
    void dropAll()
    {
        for (const QPointer<QTcpSocket> &socket : std::exchange(m_hanging, {})) {
            if (socket)
                socket->abort();
        }
    }

    QByteArrayList lines() const
    {
        QByteArrayList out;
        for (const Request &r : requests)
            out.append(r.method + ' ' + r.target);
        return out;
    }

    QList<Request> requests;

private:
    struct Reply
    {
        int status;
        QByteArray body;
        QByteArray headers;
    };

    void onConnection()
    {
        while (QTcpSocket *socket = m_server.nextPendingConnection()) {
            connect(socket, &QTcpSocket::readyRead, this, [this, socket] { onData(socket); });
            connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
        }
    }

    void onData(QTcpSocket *socket)
    {
        QByteArray &buffer = m_buffers[socket];
        buffer += socket->readAll();
        const qsizetype headerEnd = buffer.indexOf("\r\n\r\n");
        if (headerEnd < 0)
            return;
        Request request;
        const QByteArrayList headerLines = buffer.left(headerEnd).split('\n');
        const QByteArrayList first = headerLines.first().trimmed().split(' ');
        request.method = first.value(0);
        request.target = first.value(1);
        for (qsizetype i = 1; i < headerLines.size(); ++i) {
            const QByteArray line = headerLines.at(i).trimmed();
            const qsizetype colon = line.indexOf(':');
            if (colon > 0)
                request.headers.insert(line.left(colon).toLower(), line.mid(colon + 1).trimmed());
        }
        const qsizetype length = request.headers.value("content-length"_ba, "0"_ba).toLongLong();
        if (buffer.size() < headerEnd + 4 + length)
            return;
        request.body = buffer.mid(headerEnd + 4, length);
        m_buffers.remove(socket);
        requests.append(request);

        const Reply reply = m_replies.isEmpty()
            ? Reply{500, R"({"message":"no reply queued"})"_ba, {}}
            : m_replies.dequeue();
        if (reply.status == 0) {
            m_hanging << socket;
            return;
        }
        QByteArray out = "HTTP/1.1 " + QByteArray::number(reply.status) + ' '
            + fakeSpoolmanReason(reply.status) + "\r\n";
        out += "Content-Type: application/json\r\n";
        out += "Content-Length: " + QByteArray::number(reply.body.size()) + "\r\n";
        out += "Connection: close\r\n" + reply.headers + "\r\n" + reply.body;
        socket->write(out);
        socket->disconnectFromHost();
    }

    QTcpServer m_server;
    QQueue<Reply> m_replies;
    QHash<QTcpSocket *, QByteArray> m_buffers;
    QList<QPointer<QTcpSocket>> m_hanging;
};

#endif // FAKESPOOLMAN_H

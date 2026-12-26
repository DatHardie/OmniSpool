#ifndef FAKENETREADER_H
#define FAKENETREADER_H

#include "core/corebridge.h"
#include "core/readersearch.h"
#include "fakefwreader.h"

#include <OscAccess.h>

#include <QPasswordDigestor>
#include <QPointer>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUdpSocket>

// DNS-SD answer: PTR, SRV, TXT, A
struct DnsAnswer
{
    QByteArray name = "omnispool-1a2b3c", service = "_omnispool";
    QHostAddress address{QHostAddress::LocalHost}; // null: no A record
    quint16 port = 7920;
    QList<QByteArray> text{"mcu=ESP32", "fw=42", "proto=22", "pw=0"};
    quint32 ttl = 120;
    bool srv = true;

    static QByteArray labels(const QByteArray &dotted)
    {
        QByteArray out;
        for (const QByteArray &label : dotted.split('.'))
            out += char(label.size()) + label;
        return out + '\0';
    }
    static QByteArray number(quint32 value, int bytes)
    {
        QByteArray out;
        for (int i = bytes - 1; i >= 0; --i)
            out += char(value >> (8 * i));
        return out;
    }
    QByteArray record(const QByteArray &owner, int type, const QByteArray &data) const
    {
        return owner + number(type, 2) + number(1, 2) + number(ttl, 4) + number(data.size(), 2) + data;
    }
    QByteArray packet() const
    {
        const QByteArray type = service + "._tcp.local", instance = labels(name + '.' + type), host = labels(name + ".local");
        QByteArray txt;
        for (const QByteArray &item : text)
            txt += char(item.size()) + item;
        QList<QByteArray> records{record(labels(type), 12, instance)};
        if (srv)
            records << record(instance, 33, number(0, 4) + number(port, 2) + host);
        records << record(instance, 16, txt);
        if (!address.isNull())
            records << record(host, 1, number(address.toIPv4Address(), 4));
        return QByteArray("\0\0\x84\0\0\0", 6) + number(records.size(), 2) + QByteArray(4, '\0') + records.join();
    }
};

// Network reader on this PC, behaves as OsuNet.cpp
class FakeNetReader : public QObject
{
    Q_OBJECT

public:
    FakeFwReader reader;
    osc::access::Access access;
    bool announces = true;
    QList<QByteArray> others; // more names it answers for
    bool busy = false;
    bool mute = false;      // connects, says nothing
    bool unreadable = false; // its access password
    bool returns = true;    // after a restart
    int restartMs = 100;    // away during it
    int questions = 0, logins = 0, clients = 0;

    FakeNetReader()
    {
        reader.name = QStringLiteral("omnispool-1a2b3c");
        reader.address = QStringLiteral("127.0.0.1");
        reader.wireless = true;
        reader.wifi = true;
        reader.ssid = QStringLiteral("Home");
        reader.send = [this](const QByteArray &line) {
            if (m_client)
                m_client->write(line);
        };
        reader.onRestart = [this] {
            m_server.close();
            drop();
            if (returns)
                QTimer::singleShot(restartMs, this, [this] { listen(); });
        };
        connect(&m_server, &QTcpServer::newConnection, this, &FakeNetReader::greet);
        m_server.listen(QHostAddress::LocalHost);
        m_port = m_server.serverPort();
        m_mdns.bind(QHostAddress::LocalHost);
        connect(&m_mdns, &QUdpSocket::readyRead, this, [this] {
            while (m_mdns.hasPendingDatagrams()) {
                QByteArray packet(m_mdns.pendingDatagramSize(), '\0');
                QHostAddress from;
                quint16 port = 0;
                m_mdns.readDatagram(packet.data(), packet.size(), &from, &port);
                questions += packet == ReaderSearch::question();
                if (!announces)
                    continue;
                DnsAnswer a = answer();
                m_mdns.writeDatagram(a.packet(), from, port);
                for (const QByteArray &name : std::as_const(others)) {
                    a.name = name;
                    m_mdns.writeDatagram(a.packet(), from, port);
                }
            }
        });
        ReaderSearch::setResponder(QHostAddress::LocalHost, m_mdns.localPort());
    }
    ~FakeNetReader() override { drop(); }
    quint16 port() const { return m_port; }
    void listen() { m_server.listen(QHostAddress::LocalHost, m_port); }
    DnsAnswer answer() const
    {
        DnsAnswer a;
        a.name = reader.name.toLatin1();
        a.port = m_port;
        a.text = {"mcu=" + reader.mcu.toLatin1(), "fw=" + QByteArray::number(reader.fw), "proto=22",
                  access.isSet() ? "pw=1" : "pw=0"};
        return a;
    }
    void setPassword(const QByteArray &password, quint32 rounds = osc::access::MinRounds, char salt = 's')
    {
        access.salt = osc::Bytes(osc::access::SaltSize, salt);
        access.rounds = rounds;
        access.key = corebridge::toBytes(QPasswordDigestor::deriveKeyPbkdf2(
            QCryptographicHash::Sha256, password, corebridge::toQByteArray(access.salt), int(rounds), osc::access::KeySize));
    }
    void drop()
    {
        if (m_client) {
            m_client->disconnect(this);
            m_client->disconnectFromHost();
            m_client->deleteLater();
        }
        m_client = nullptr;
    }
    bool hasClient() const { return m_client != nullptr; }

private:
    void say(QTcpSocket *client, QJsonObject message)
    {
        message.insert(QStringLiteral("name"), reader.name);
        client->write(QJsonDocument(message).toJson(QJsonDocument::Compact) + "\r\n");
    }
    void askLogin()
    {
        m_nonce = QByteArray::number(++m_nonces).rightJustified(osc::access::NonceSize, 'n');
        say(m_client, {{QStringLiteral("status"), QStringLiteral("error")},
                       {QStringLiteral("code"), QStringLiteral("login_needed")},
                       {QStringLiteral("salt"), QString::fromLatin1(corebridge::toQByteArray(access.salt).toHex())},
                       {QStringLiteral("rounds"), qint64(access.rounds)},
                       {QStringLiteral("nonce"), QString::fromLatin1(m_nonce.toHex())}});
    }
    void greet()
    {
        QTcpSocket *next = m_server.nextPendingConnection();
        ++clients;
        if (m_client || busy) {
            say(next, {{QStringLiteral("status"), QStringLiteral("error")}, {QStringLiteral("code"), QStringLiteral("busy")},
                       {QStringLiteral("message"), QStringLiteral("Another app uses this reader")}});
            next->disconnectFromHost();
            return;
        }
        if (unreadable) {
            say(next, {{QStringLiteral("status"), QStringLiteral("error")}, {QStringLiteral("code"), QStringLiteral("no_storage")},
                       {QStringLiteral("message"), QStringLiteral("Access password not readable")}});
            next->disconnectFromHost();
            return;
        }
        m_client = next;
        m_welcome = !access.isSet();
        connect(next, &QTcpSocket::disconnected, this, &FakeNetReader::drop);
        connect(next, &QTcpSocket::readyRead, this, [this, next] {
            while (m_client == next && next->canReadLine())
                take(next->readLine());
        });
        if (mute)
            return;
        if (m_welcome)
            say(next, reader.identity("ready"));
        else
            askLogin();
    }
    void take(const QByteArray &line)
    {
        if (line == "\n") {
            reader.interrupted();
            return;
        }
        if (m_welcome) {
            reader.take(line.trimmed());
            return;
        }
        const QJsonObject request = QJsonDocument::fromJson(line).object();
        const QByteArray proof = QByteArray::fromHex(request.value(QStringLiteral("proof")).toString().toLatin1());
        logins += request.value(QStringLiteral("cmd")).toString() == QLatin1String("login");
        m_welcome = proof == corebridge::toQByteArray(osc::access::proof(access.key, corebridge::toBytes(m_nonce),
                                                                         corebridge::hmacSha256));
        if (m_welcome)
            say(m_client, reader.identity("ready"));
        else
            askLogin();
    }

    QTcpServer m_server;
    QUdpSocket m_mdns;
    QPointer<QTcpSocket> m_client;
    quint16 m_port = 0;
    bool m_welcome = false;
    QByteArray m_nonce;
    int m_nonces = 0;
};

#endif // FAKENETREADER_H

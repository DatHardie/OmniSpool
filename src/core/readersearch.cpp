#include "readersearch.h"

#include <QHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkInterface>
#include <QTcpSocket>
#include <QUdpSocket>
#include <QtEndian>

#include <utility>

using namespace Qt::StringLiterals;

namespace {

constexpr quint16 MdnsPort = 5353;
constexpr int AskAtMs[] = {0, 700, 2000}; // answers get lost in Wi-Fi
constexpr int KnownAtMs = 300;            // no search beats this
constexpr qsizetype MaxName = 255; // RFC 1035
constexpr qsizetype MaxFound = 64;
enum Type : quint16 { A = 1, Ptr = 12, Txt = 16, Srv = 33 };
const QByteArray Service = "_" SP_NET_SERVICE "._tcp.local";

const QHostAddress &group()
{
    static const QHostAddress address(u"224.0.0.251"_s);
    return address;
}

struct Responder
{
    QHostAddress address;
    quint16 port = 0; // 0: the group
};
Responder g_responder;

// DNS message, RFC 1035
class Reader
{
public:
    explicit Reader(const QByteArray &packet)
        : m_packet(packet)
    {
    }

    bool good = true;
    qsizetype at = 0;

    quint16 number()
    {
        const QByteArray two = bytes(2);
        return good ? qFromBigEndian<quint16>(two.constData()) : 0;
    }
    QByteArray bytes(qsizetype count)
    {
        if (!good || count < 0 || at + count > m_packet.size()) {
            good = false;
            return {};
        }
        const QByteArray part = m_packet.mid(at, count);
        at += count;
        return part;
    }
    // Lower case; pointers only lead back: it ends
    QByteArray name()
    {
        QByteArray text;
        qsizetype pos = at, last = -1;
        for (qsizetype limit = m_packet.size(); good;) {
            if (pos >= limit)
                break;
            const int length = uchar(m_packet[pos]);
            if (length == 0) {
                at = last < 0 ? pos + 1 : last;
                return text.toLower();
            }
            if ((length & 0xC0) == 0xC0) {
                if (pos + 1 >= m_packet.size())
                    break;
                const qsizetype target = (length & 0x3F) << 8 | uchar(m_packet[pos + 1]);
                if (last < 0)
                    last = pos + 2;
                if (target >= pos)
                    break;
                limit = pos; // never the same place twice
                pos = target;
                continue;
            }
            if (length > 63 || pos + 1 + length > m_packet.size() || text.size() + length > MaxName)
                break;
            if (!text.isEmpty())
                text += '.';
            text += m_packet.mid(pos + 1, length);
            pos += 1 + length;
        }
        good = false;
        return {};
    }

private:
    const QByteArray &m_packet;
};

} // namespace

ReaderSearch::ReaderSearch(QObject *parent)
    : QObject(parent)
{
    m_timer.setInterval(100);
    connect(&m_timer, &QTimer::timeout, this, &ReaderSearch::tick);
}

void ReaderSearch::setResponder(const QHostAddress &address, quint16 port)
{
    g_responder = {address, port};
}

QByteArray ReaderSearch::question()
{
    QByteArray packet(12, '\0');
    packet[5] = 1; // one question
    for (const QByteArray &label : Service.split('.'))
        packet += char(label.size()) + label;
    return packet + QByteArray("\0\x00\x0C\x00\x01", 5); // PTR, IN
}

QList<NetworkReader> ReaderSearch::parse(const QByteArray &packet, const QHostAddress &sender)
{
    Reader reader(packet);
    reader.number(); // ID
    const quint16 flags = reader.number();
    const int questions = reader.number();
    int records = reader.number();
    records += reader.number();
    records += reader.number();
    if (!reader.good || !(flags & 0x8000))
        return {};
    for (int i = 0; i < questions && reader.good; ++i) {
        reader.name();
        reader.bytes(4);
    }
    QHash<QByteArray, NetworkReader> readers; // by full name
    QHash<QByteArray, QByteArray> hosts;
    QHash<QByteArray, QHostAddress> addresses;
    for (int i = 0; i < records && reader.good; ++i) {
        const QByteArray owner = reader.name();
        const quint16 type = reader.number();
        reader.bytes(2); // class
        const bool goodbye = reader.bytes(4) == QByteArray(4, '\0'); // time to live
        const qsizetype length = reader.number(), next = reader.at + length;
        if (!reader.good || next > packet.size())
            break;
        const bool ours = owner.endsWith('.' + Service);
        if (goodbye) {
            // leaves the network
        } else if (type == Srv && ours) {
            reader.bytes(4); // priority, weight
            const quint16 port = reader.number();
            readers[owner].port = port;
            hosts[owner] = reader.name();
        } else if (type == Txt && ours) {
            NetworkReader &r = readers[owner];
            const QByteArray data = reader.bytes(length);
            for (qsizetype at = 0; at < data.size(); at += 1 + uchar(data[at])) {
                const QByteArray item = data.mid(at + 1, uchar(data[at]));
                const qsizetype split = item.indexOf('=');
                const QByteArray key = item.left(split);
                const QString value = split < 0 ? QString() : QString::fromUtf8(item.mid(split + 1)).left(64);
                if (key == SP_KEY_MCU)
                    r.mcu = value;
                else if (key == SP_KEY_BOARD)
                    r.board = value;
                else if (key == SP_KEY_FW)
                    r.firmware = value.toInt();
                else if (key == SP_KEY_PROTO)
                    r.protocol = value.toInt();
                else if (key == SP_NET_PROTECTED)
                    r.isProtected = value == u"1"_s;
            }
        } else if (type == A && length == 4) {
            addresses[owner] = QHostAddress(qFromBigEndian<quint32>(reader.bytes(4).constData()));
        }
        reader.at = next;
    }
    QList<NetworkReader> found;
    for (auto it = readers.cbegin(); it != readers.cend(); ++it) {
        NetworkReader r = *it;
        r.name = QString::fromLatin1(it.key().chopped(Service.size() + 1));
        r.address = addresses.value(hosts.value(it.key()), sender);
        // Without SRV it cannot be reached
        if (NetworkReader::isName(r.name) && hosts.contains(it.key()) && r.port > 0)
            found << r;
    }
    return found;
}

void ReaderSearch::start()
{
    end();
    m_found.clear();
    m_asked = 0;
    m_knownAsked = false;
    m_clock.start();
    m_timer.start();
    emit changed();
    if (!isRunning())
        return;
    const auto open = [this](const QHostAddress &local, quint16 port, QAbstractSocket::BindMode mode) {
        auto *socket = new QUdpSocket(this);
        if (!socket->bind(local, port, mode)) {
            delete socket;
            return static_cast<QUdpSocket *>(nullptr);
        }
        connect(socket, &QUdpSocket::readyRead, this, [this, socket] { read(socket); });
        m_sockets << socket;
        return socket;
    };
    if (g_responder.port) {
        open(QHostAddress::LocalHost, 0, QUdpSocket::DefaultForPlatform);
        return;
    }
    // Firewalls often admit only answers to the group
    QUdpSocket *shared = open(QHostAddress::AnyIPv4, MdnsPort, QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint);
    for (const QNetworkInterface &net : QNetworkInterface::allInterfaces()) {
        const auto flags = net.flags();
        if (!(flags & QNetworkInterface::IsUp) || !(flags & QNetworkInterface::IsRunning)
            || !(flags & QNetworkInterface::CanMulticast) || (flags & QNetworkInterface::IsLoopBack))
            continue;
        for (const QNetworkAddressEntry &entry : net.addressEntries()) {
            if (entry.ip().protocol() != QAbstractSocket::IPv4Protocol)
                continue;
            if (QUdpSocket *own = open(entry.ip(), 0, QUdpSocket::DefaultForPlatform))
                own->setMulticastInterface(net);
            if (shared)
                shared->joinMulticastGroup(group(), net);
            break;
        }
    }
}

void ReaderSearch::stop()
{
    end();
}

void ReaderSearch::tick()
{
    const qint64 now = m_clock.elapsed();
    if (m_asked < int(std::size(AskAtMs)) && now >= AskAtMs[m_asked]) {
        ++m_asked;
        ask();
    }
    if (!m_knownAsked && now >= KnownAtMs) {
        m_knownAsked = true;
        askKnown();
    }
    if (now < SearchMs)
        return;
    end();
    emit finished();
}

void ReaderSearch::ask()
{
    const QByteArray packet = question();
    if (g_responder.port) {
        for (QUdpSocket *socket : std::as_const(m_sockets))
            socket->writeDatagram(packet, g_responder.address, g_responder.port);
        return;
    }
    for (QUdpSocket *socket : std::as_const(m_sockets)) {
        if (socket->localPort() != MdnsPort) {
            socket->writeDatagram(packet, group(), MdnsPort);
            continue;
        }
        // From port 5353 answers go to the group
        for (const QNetworkInterface &net : QNetworkInterface::allInterfaces()) {
            if ((net.flags() & QNetworkInterface::IsLoopBack) || !(net.flags() & QNetworkInterface::IsRunning)
                || !(net.flags() & QNetworkInterface::CanMulticast))
                continue;
            socket->setMulticastInterface(net);
            socket->writeDatagram(packet, group(), MdnsPort);
        }
    }
}

void ReaderSearch::read(QUdpSocket *socket)
{
    while (socket->hasPendingDatagrams()) {
        QByteArray packet(qMax(qint64(0), socket->pendingDatagramSize()), '\0');
        QHostAddress sender;
        const qint64 size = socket->readDatagram(packet.data(), packet.size(), &sender);
        if (size < 0)
            break;
        packet.truncate(size);
        for (const NetworkReader &reader : parse(packet, sender))
            add(reader);
        if (!isRunning())
            return; // stopped by a receiver, socket deleted later
    }
}

// Behind a router: the reader names itself
void ReaderSearch::askKnown()
{
    for (const NetworkReader &known : NetworkReader::known()) {
        bool there = false;
        for (const NetworkReader &reader : std::as_const(m_found))
            there = there || reader.name == known.name;
        if (there)
            continue;
        auto *socket = new QTcpSocket(this);
        m_tries << socket;
        connect(socket, &QTcpSocket::readyRead, this, [this, socket, known] {
            QByteArray line;
            if (!NetworkReader::readFirstLine(socket, &line))
                return;
            const QJsonObject message = QJsonDocument::fromJson(line).object();
            socket->abort(); // free for the connection
            NetworkReader reader = NetworkReader::fromMessage(message);
            if (reader.name.isEmpty())
                return;
            if (reader.name != known.name)
                known.forget(); // the address belongs to another one
            reader.address = known.address;
            reader.port = known.port;
            reader.isProtected = message.contains(proto::str(SP_KEY_NONCE));
            add(reader);
        });
        socket->connectToHost(known.address, known.port);
    }
}

void ReaderSearch::add(const NetworkReader &reader)
{
    for (NetworkReader &old : m_found) {
        if (old.name != reader.name)
            continue;
        // A reader in use tells only its name
        if (old.address == reader.address && old.port == reader.port && (old.protocol > 0 || reader.protocol == 0))
            return;
        old = reader;
        emit changed();
        return;
    }
    if (m_found.size() >= MaxFound)
        return;
    m_found << reader;
    emit changed();
}

void ReaderSearch::end()
{
    m_timer.stop();
    for (QUdpSocket *socket : std::exchange(m_sockets, {})) {
        socket->disconnect(this);
        socket->close();
        socket->deleteLater();
    }
    for (QTcpSocket *socket : std::exchange(m_tries, {})) {
        socket->disconnect(this);
        socket->abort();
        socket->deleteLater();
    }
}

#include "networklink.h"

#include "corebridge.h"
#include "readerconnection.h"
#include "readersearch.h"
#include "secretbackend.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QPasswordDigestor>
#include <QRandomGenerator>
#include <QTcpSocket>
#include <QThread>

#include <utility>

#if defined(Q_OS_WIN)
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#endif

using namespace Qt::StringLiterals;
using osc::access::Access;

namespace {

constexpr int ConnectMs = 4000;
constexpr int FirstLineMs = 6000;
constexpr qsizetype MaxFirstLine = 16384;
constexpr int IdleS = 5, ProbeS = 2, Probes = 3; // a reader without power

QString secretName(const QString &name)
{
    return u"reader-access/"_s + name;
}

// Notices a reader that vanished within seconds
void watch(const QTcpSocket &socket)
{
    const auto set = [handle = socket.socketDescriptor()](int option, int value) {
        setsockopt(handle, IPPROTO_TCP, option, reinterpret_cast<const char *>(&value), sizeof value);
    };
#if defined(TCP_KEEPIDLE)
    set(TCP_KEEPIDLE, IdleS);
#elif defined(TCP_KEEPALIVE)
    set(TCP_KEEPALIVE, IdleS);
#endif
#if defined(TCP_KEEPINTVL) && defined(TCP_KEEPCNT)
    set(TCP_KEEPINTVL, ProbeS);
    set(TCP_KEEPCNT, Probes);
#endif
    // The same for lines on their way
#if defined(TCP_USER_TIMEOUT)
    set(TCP_USER_TIMEOUT, (IdleS + ProbeS * Probes) * 1000);
#elif defined(TCP_RXT_CONNDROPTIME)
    set(TCP_RXT_CONNDROPTIME, IdleS + ProbeS * Probes);
#elif defined(TCP_MAXRT)
    set(TCP_MAXRT, IdleS + ProbeS * Probes);
#endif
}

} // namespace

NetworkLink::NetworkLink(QObject *parent)
    : QObject(parent)
    , m_secrets(std::make_unique<MemorySecretBackend>())
    , m_search(new ReaderSearch(this))
{
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, [this] { lost(tr("no answer")); });
    connect(m_search, &ReaderSearch::changed, this, [this] {
        if (m_step != Step::Search)
            return;
        for (const NetworkReader &found : m_search->found()) {
            if (found.name != m_reader.name)
                continue;
            m_search->stop();
            m_reader = found;
            connectTo();
            return;
        }
    });
    connect(m_search, &ReaderSearch::finished, this, [this] {
        if (m_step == Step::Search)
            //: %1 = name of the reader in the network
            fail(tr("%1 was not found in the network. Is it switched on? If its address changed, connect it "
                    "once over USB.").arg(m_reader.name));
    });
}

NetworkLink::~NetworkLink() = default;

void NetworkLink::setSecrets(std::unique_ptr<SecretBackend> secrets)
{
    m_secrets = std::move(secrets);
}

void NetworkLink::open(const NetworkReader &reader)
{
    cancel();
    m_reader = reader;
    m_searched = m_reader.name.isEmpty(); // an address is final
    m_secretsRead = false;
    if (m_reader.address.isNull())
        search();
    else
        connectTo();
}

void NetworkLink::cancel()
{
    ++m_run;
    m_step = Step::Idle;
    m_timer.stop();
    m_search->stop();
    dropSocket();
}

void NetworkLink::dropSocket()
{
    m_loggedIn = false;
    if (!m_socket)
        return;
    m_socket->disconnect(this);
    m_socket->abort();
    m_socket->deleteLater();
    m_socket = nullptr;
}

void NetworkLink::fail(const QString &text)
{
    cancel();
    emit failed(text);
}

void NetworkLink::search()
{
    m_searched = true;
    if (m_reader.name.isEmpty()) {
        fail(tr("This is no reader in the network."));
        return;
    }
    dropSocket();
    m_timer.stop();
    m_step = Step::Search;
    m_search->start();
}

void NetworkLink::connectTo()
{
    dropSocket();
    m_step = Step::Connect;
    m_socket = new QTcpSocket(this);
    connect(m_socket, &QTcpSocket::connected, this, [this] {
        m_socket->setSocketOption(QAbstractSocket::LowDelayOption, 1);
        m_socket->setSocketOption(QAbstractSocket::KeepAliveOption, 1);
        watch(*m_socket);
        m_timer.start(FirstLineMs);
    });
    connect(m_socket, &QTcpSocket::errorOccurred, this, [this] { lost(m_socket->errorString()); });
    connect(m_socket, &QTcpSocket::readyRead, this, [this] {
        while (m_socket && m_step == Step::Connect) {
            if (m_socket->canReadLine())
                onLine(m_socket->readLine(MaxFirstLine).trimmed());
            else if (m_socket->bytesAvailable() >= MaxFirstLine)
                lost(tr("no OmniSpool reader"));
            else
                return;
        }
    });
    m_timer.start(ConnectMs);
    m_socket->connectToHost(m_reader.address, m_reader.port);
}

void NetworkLink::lost(const QString &reason)
{
    if (m_step == Step::Key) { // it does not wait for the key
        dropSocket();
        return;
    }
    // Perhaps it has another address now
    if (!m_searched) {
        search();
        return;
    }
    const QString who = m_reader.name.isEmpty() ? m_reader.address.toString() : m_reader.name;
    //: %1 = reader, %2 = reason
    fail(tr("Could not connect to %1: %2").arg(who, reason));
}

void NetworkLink::onLine(const QByteArray &line)
{
    const QJsonObject message = QJsonDocument::fromJson(line).object();
    const QString status = message.value(proto::str(SP_KEY_STATUS)).toString();
    const NetworkReader told = NetworkReader::fromMessage(message);
    if (status.isEmpty()) {
        lost(tr("no OmniSpool reader"));
        return;
    }
    // The address belongs to another one now
    if (!m_reader.name.isEmpty() && !told.name.isEmpty() && told.name != m_reader.name) {
        lost(tr("another reader answers"));
        return;
    }
    if (m_reader.name.isEmpty())
        m_reader.name = told.name;
    const QString code = ReaderConnection::errorCode(message);
    if (code == proto::str(SP_ERR_LOGIN_NEEDED)) {
        onLoginNeeded(message);
        return;
    }
    if (!code.isEmpty()) {
        //: %1 = name of the reader in the network
        fail(code == proto::str(SP_ERR_NO_STORAGE)
                 ? tr("The access password saved on %1 cannot be read. Set it again over USB.").arg(m_reader.name)
                 : ReaderConnection::errorText(message));
        return;
    }
    if (status != proto::str(SP_ST_READY))
        return;
    if (m_loggedIn)
        keepAccess(m_reader.name, m_keys.value(m_reader.name));
    m_reader.remember();
    QTcpSocket *socket = m_socket;
    m_socket->disconnect(this);
    m_socket = nullptr;
    cancel();
    emit connected(socket, line);
}

void NetworkLink::onLoginNeeded(const QJsonObject &message)
{
    const auto bytes = [&message](const char *key) {
        return QByteArray::fromHex(message.value(proto::str(key)).toString().toLatin1());
    };
    const bool wrong = std::exchange(m_loggedIn, false);
    m_asked = {};
    m_asked.salt = corebridge::toBytes(bytes(SP_KEY_SALT));
    m_asked.rounds = quint32(qMax<qint64>(0, message.value(proto::str(SP_KEY_ROUNDS)).toInteger()));
    m_nonce = bytes(SP_KEY_NONCE);
    // Few rounds: someone wants to guess the password
    if (m_asked.salt.size() != osc::access::SaltSize || m_nonce.size() != osc::access::NonceSize
        || m_asked.rounds < osc::access::MinRounds || m_asked.rounds > osc::access::MaxRounds) {
        fail(tr("%1 asks for the password in an unknown or unsafe way.").arg(m_reader.name));
        return;
    }
    if (wrong) {
        m_keys.remove(m_reader.name);
        m_secretsRead = true;
        askPassword(true);
        return;
    }
    if (m_keys.contains(m_reader.name)) {
        login();
        return;
    }
    if (m_secretsRead) {
        askPassword(false);
        return;
    }
    m_secretsRead = true;
    m_step = Step::Key;
    m_timer.stop();
    QPointer<NetworkLink> self(this);
    m_secrets->read(secretName(m_reader.name), [self, run = m_run](bool ok, const QByteArray &data, const QString &) {
        if (!self || self->m_run != run)
            return;
        constexpr qsizetype Salt = osc::access::SaltSize, Key = osc::access::KeySize;
        Access access = self->m_asked;
        if (ok && data.size() == Salt + Key && data.left(Salt) == corebridge::toQByteArray(access.salt)) {
            access.key = corebridge::toBytes(data.mid(Salt));
            self->m_keys.insert(self->m_reader.name, access);
        }
        if (!self->m_keys.contains(self->m_reader.name))
            self->askPassword(false);
        else if (self->m_socket)
            self->login();
        else
            self->connectTo(); // it took too long
    });
}

void NetworkLink::login()
{
    m_step = Step::Connect;
    const Access access = m_keys.value(m_reader.name);
    // The reader has got another password since
    if (access.salt != m_asked.salt) {
        m_keys.remove(m_reader.name);
        askPassword(false);
        return;
    }
    const QByteArray proof = corebridge::toQByteArray(
        osc::access::proof(access.key, corebridge::toBytes(m_nonce), corebridge::hmacSha256));
    m_loggedIn = true;
    m_timer.start(FirstLineMs);
    const QJsonObject command{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_LOGIN)},
                              {proto::str(SP_KEY_PROOF), QString::fromLatin1(proof.toHex())}};
    m_socket->write(QJsonDocument(command).toJson(QJsonDocument::Compact) + '\n');
}

// Typing takes longer than the reader waits
void NetworkLink::askPassword(bool wrong)
{
    cancel();
    emit passwordNeeded(m_reader.name, wrong);
}

void NetworkLink::usePassword(const QString &password)
{
    cancel();
    m_step = Step::Key;
    deriveKey(password, m_asked, [this, run = m_run](const Access &access) {
        if (m_run != run)
            return;
        m_keys.insert(m_reader.name, access);
        m_searched = false;
        connectTo();
    });
}

QString NetworkLink::passwordError(const QString &password)
{
    return corebridge::toQString(osc::access::passwordError(corebridge::toStd(password)));
}

void NetworkLink::makeAccess(const QString &password, const std::function<void(const Access &)> &done)
{
    Access access;
    access.rounds = osc::access::Rounds;
    QByteArray salt(osc::access::SaltSize, '\0');
    for (char &c : salt)
        c = char(QRandomGenerator::system()->bounded(256));
    access.salt = corebridge::toBytes(salt);
    deriveKey(password, access, done);
}

void NetworkLink::deriveKey(const QString &password, const Access &access,
                            const std::function<void(const Access &)> &done)
{
    auto result = std::make_shared<Access>(access);
    QThread *thread = QThread::create([result, secret = password.toUtf8()] {
        result->key = corebridge::toBytes(QPasswordDigestor::deriveKeyPbkdf2(
            QCryptographicHash::Sha256, secret, corebridge::toQByteArray(result->salt), int(result->rounds),
            osc::access::KeySize));
    });
    connect(thread, &QThread::finished, this, [result, done] { done(*result); });
    connect(thread, &QThread::finished, thread, &QObject::deleteLater);
    thread->start();
}

void NetworkLink::keepAccess(const QString &name, const Access &access)
{
    if (!access.isGood())
        return;
    m_keys.insert(name, access);
    m_secrets->write(secretName(name), corebridge::toQByteArray(access.salt) + corebridge::toQByteArray(access.key),
                     saved()); // else asked again
}

void NetworkLink::forgetAccess(const QString &name)
{
    m_keys.remove(name);
    m_secrets->remove(secretName(name), saved());
}

std::function<void(bool, const QByteArray &, const QString &)> NetworkLink::saved()
{
    ++m_saving;
    return [self = QPointer(this)](bool, const QByteArray &, const QString &) {
        if (self)
            --self->m_saving;
    };
}

#include "readerwifi.h"

#include "corebridge.h"
#include "firmwaresender.h"
#include "hardware.h"
#include "networklink.h"
#include "protocol.h"
#include "readerconnection.h"
#include "readerinfo.h"

#include <OscOnline.h>
#include <OscRelease.h>

#include <QJsonObject>

#include <utility>

using namespace Qt::StringLiterals;

namespace {
const auto ActionId = "reader_wifi"_L1;
constexpr int JoinTimeoutMs = 45000; // the reader gives up after 30 s
}

ReaderWifi::ReaderWifi(ReaderConnection *connection, QObject *parent)
    : QObject(parent)
    , m_connection(connection)
{
    connect(m_connection, &ReaderConnection::actionFinished, this,
            [this](const QString &id, const QJsonObject &reply) {
                if (id == ActionId && isRunning())
                    onReply(reply);
            });
    connect(m_connection, &ReaderConnection::timedOut, this, [this](const QString &id) {
        if (id == ActionId && isRunning())
            fail(proto::str(osc::code::NoAnswer), ReaderConnection::noAnswerText());
    });
    connect(m_connection, &ReaderConnection::connectionChanged, this, [this](bool open) {
        if (!open && isRunning())
            fail(proto::str(osc::code::NoAnswer), ReaderConnection::lostText());
    });
    connect(m_connection, &ReaderConnection::readerReady, this, [this] {
        if (isRunning())
            fail(proto::str(osc::code::NoAnswer), ReaderConnection::restartedText());
    });
}

bool ReaderWifi::isSupported(const ReaderInfo &info)
{
    return info.supports(proto::str(SP_CMD_WIFI_GET));
}

bool ReaderWifi::canJoin(const ReaderInfo &info)
{
    return info.supports(proto::str(SP_CMD_WIFI_SET));
}

bool ReaderWifi::canProtect(const ReaderInfo &info)
{
    return info.supports(proto::str(SP_CMD_WIFI_PWD));
}

bool ReaderWifi::canLoadFirmware(const ReaderInfo &info)
{
    return info.supports(proto::str(SP_CMD_FW_LOAD));
}

QString ReaderWifi::joinRefusal(const ReaderInfo &info, const QString &port)
{
    // Over USB only boards with screens lack it
    const bool screen = (hw::boardInfo(hw::boardImage(info.mcu(), info.board())).flags & hw::DisplayBoard)
        || (isSupported(info) && !NetworkReader::isPort(port));
    if (!NetworkReader::isPort(port))
        return screen ? tr("Choose the network in the settings of the reader.")
                      : tr("The firmware of this reader offers no Wi-Fi.");
    return screen ? tr("Choose the network in the settings of the reader. Its access password can be changed only over USB.")
                  : tr("Network and access password can be changed only over USB.");
}

QString ReaderWifi::entryError(const QString &ssid, const QString &password)
{
    return corebridge::toQString(osc::wifiEntryError(corebridge::toStd(ssid), corebridge::toStd(password)));
}

QString ReaderWifi::addressError(const QString &address)
{
    return address.isEmpty() ? QString() : corebridge::toQString(osc::release::addressError(corebridge::toStd(address)));
}

bool ReaderWifi::askNetwork()
{
    return send(tr("Wi-Fi network"), {{proto::str(SP_KEY_CMD), proto::str(SP_CMD_WIFI_GET)}}, 0);
}

bool ReaderWifi::join(const QString &ssid, const QString &password)
{
    return send(tr("Join Wi-Fi network"),
                {{proto::str(SP_KEY_CMD), proto::str(SP_CMD_WIFI_SET)},
                 {proto::str(SP_KEY_SSID), ssid},
                 {proto::str(SP_KEY_PASSWORD), password}},
                JoinTimeoutMs);
}

bool ReaderWifi::forget()
{
    return send(tr("Forget Wi-Fi network"),
                {{proto::str(SP_KEY_CMD), proto::str(SP_CMD_WIFI_SET)}, {proto::str(SP_KEY_SSID), QString()}}, 0);
}

bool ReaderWifi::protect(const QString &password)
{
    if (isRunning() || !m_connection->isOpen() || m_connection->isTaskRunning())
        return false;
    m_command = proto::str(SP_CMD_WIFI_PWD);
    m_connection->network()->makeAccess(password, [this, self = QPointer(this), run = ++m_run](const osc::access::Access &access) {
        if (!self || m_run != run)
            return; // cancelled or disconnected meanwhile
        m_command.clear();
        m_access = access;
        const auto hex = [](const osc::Bytes &bytes) {
            return QString::fromLatin1(corebridge::toQByteArray(bytes).toHex());
        };
        if (!send(tr("Access password"), {{proto::str(SP_KEY_CMD), proto::str(SP_CMD_WIFI_PWD)},
                                          {proto::str(SP_KEY_KEY), hex(access.key)},
                                          {proto::str(SP_KEY_SALT), hex(access.salt)},
                                          {proto::str(SP_KEY_ROUNDS), qint64(access.rounds)}}, 0))
            fail(proto::str(SP_ERR_BUSY), tr("The reader does something else; try again."));
    });
    return true;
}

bool ReaderWifi::unprotect()
{
    m_access = {};
    return send(tr("Access password"), {{proto::str(SP_KEY_CMD), proto::str(SP_CMD_WIFI_PWD)}}, 0);
}

bool ReaderWifi::lookForFirmware(const QString &address)
{
    QJsonObject command{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_FW_CHECK)}};
    if (!address.isEmpty())
        command.insert(proto::str(SP_KEY_URL), address);
    return send(tr("Look for new firmware"), command, 0);
}

void ReaderWifi::cancel()
{
    if (m_command == proto::str(SP_CMD_WIFI_PWD) && !m_connection->isBusy())
        fail(proto::str(SP_ERR_CANCELLED), tr("Cancelled.")); // no key yet
    else if (isRunning())
        m_connection->interrupt();
}

bool ReaderWifi::send(const QString &description, QJsonObject command, int timeoutMs)
{
    if (isRunning() || !m_connection->isOpen() || m_connection->isTaskRunning())
        return false;
    m_command = command.value(proto::str(SP_KEY_CMD)).toString();
    const QStringList quiet{proto::str(SP_ERR_WIFI_FAILED), proto::str(SP_ERR_DOWNLOAD_FAILED),
                            proto::str(SP_ERR_UPDATE_REFUSED), proto::str(SP_ERR_CANCELLED)};
    if (m_connection->startAction(ActionId, description, command, timeoutMs, quiet))
        return true;
    m_command.clear();
    return false;
}

void ReaderWifi::fail(const QString &code, const QString &text)
{
    m_command.clear();
    ++m_run;
    emit failed(code, text);
}

void ReaderWifi::onReply(const QJsonObject &reply)
{
    if (const QString code = ReaderConnection::errorCode(reply); !code.isEmpty()) {
        fail(code, code == proto::str(SP_ERR_CANCELLED) ? tr("Cancelled.") : FirmwareSender::loadError(reply));
        return;
    }
    const QString command = std::exchange(m_command, QString());
    m_connection->rememberNetwork(reply);
    if (command == proto::str(SP_CMD_FW_CHECK)) {
        emit firmwareFound(reply.value(proto::str(SP_KEY_FW)).toInt(),
                           reply.value(proto::str(SP_KEY_SIZE)).toInteger());
        return;
    }
    const Network now{reply.value(proto::str(SP_KEY_SSID)).toString(), reply.value(proto::str(SP_KEY_ADDRESS)).toString(),
                      reply.value(proto::str(SP_KEY_NAME)).toString(), reply.value(proto::str(SP_KEY_PROTECTED)).toBool()};
    // This program need not ask for it
    if (command == proto::str(SP_CMD_WIFI_PWD) && now.isProtected)
        m_connection->network()->keepAccess(now.name, m_access);
    else if (!now.isProtected && !now.name.isEmpty() && command != proto::str(SP_CMD_WIFI_GET))
        m_connection->network()->forgetAccess(now.name);
    m_access = {};
    emit network(now);
}

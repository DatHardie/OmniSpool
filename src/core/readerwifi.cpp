#include "readerwifi.h"

#include "corebridge.h"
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
            fail(u"no_answer"_s, tr("The reader does not answer."));
    });
    connect(m_connection, &ReaderConnection::connectionChanged, this, [this](bool open) {
        if (!open && isRunning())
            fail(u"no_answer"_s, tr("The connection to the reader was lost."));
    });
    connect(m_connection, &ReaderConnection::readerReady, this, [this] {
        if (isRunning())
            fail(u"no_answer"_s, tr("The reader restarted."));
    });
}

bool ReaderWifi::isSupported(const ReaderInfo &info)
{
    return info.supports(proto::str(SP_CMD_WIFI_SET)) && info.supports(proto::str(SP_CMD_FW_LOAD));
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

bool ReaderWifi::lookForFirmware(const QString &address)
{
    QJsonObject command{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_FW_CHECK)}};
    if (!address.isEmpty())
        command.insert(proto::str(SP_KEY_URL), address);
    return send(tr("Look for new firmware"), command, 0);
}

void ReaderWifi::cancel()
{
    if (isRunning())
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
    emit failed(code, text);
}

void ReaderWifi::onReply(const QJsonObject &reply)
{
    if (const QString code = ReaderConnection::errorCode(reply); !code.isEmpty()) {
        fail(code, code == proto::str(SP_ERR_CANCELLED) ? tr("Cancelled.") : ReaderConnection::errorText(reply));
        return;
    }
    const QString command = std::exchange(m_command, QString());
    if (command == proto::str(SP_CMD_FW_CHECK))
        emit firmwareFound(reply.value(proto::str(SP_KEY_FW)).toInt(),
                           reply.value(proto::str(SP_KEY_SIZE)).toInteger());
    else
        emit network(reply.value(proto::str(SP_KEY_SSID)).toString(),
                     reply.value(proto::str(SP_KEY_ADDRESS)).toString());
}

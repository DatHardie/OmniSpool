#include "readerconnection.h"

#include "corebridge.h"
#include "hardware.h"
#include "networklink.h"
#include "protocol.h"

#include <QFile>
#include <QFileInfo>
#include <QIODevice>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QSerialPortInfo>
#include <QTcpSocket>

#include <limits>

using namespace Qt::StringLiterals;

namespace {
const auto GreetingAction = "reader_greeting"_L1;
const auto SubscribeAction = "reader_subscribe"_L1;
const auto AddressAction = "reader_address"_L1;
constexpr int AddressMs = 10000; // a reader joins its network after "ready"

QString cmdOf(const QJsonObject &command)
{
    return command.value(proto::str(SP_KEY_CMD)).toString();
}

}

ReaderConnection::ReaderConnection(QObject *parent)
    : QObject(parent)
    , m_network(new NetworkLink(this))
    , m_splitter(corebridge::hmacSha256)
{
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, &ReaderConnection::onTimeout);
    m_greetingTimer.setSingleShot(true);
    connect(&m_greetingTimer, &QTimer::timeout, this, &ReaderConnection::sendGreeting);
    m_addressTimer.setSingleShot(true);
    m_addressTimer.setInterval(AddressMs);
    connect(&m_addressTimer, &QTimer::timeout, this, [this] {
        if (isTaskRunning())
            m_addressTimer.start();
        else if (isOpen())
            startAction(AddressAction, tr("Reader check"), {{proto::str(SP_KEY_CMD), proto::str(SP_CMD_WIFI_GET)}},
                        m_greetingTimeoutMs);
    });
    connect(m_network, &NetworkLink::connected, this, &ReaderConnection::attachSocket);
    connect(m_network, &NetworkLink::failed, this, &ReaderConnection::openFailed);
}

ReaderConnection::~ReaderConnection()
{
    dropUnsent();
}

bool ReaderConnection::open(const QString &port, QString *errorText)
{
    close();
    if (!NetworkReader::isPort(port))
        return openSerial(port, errorText);
    m_network->open(NetworkReader::fromPort(port));
    return true;
}

bool ReaderConnection::isOpening() const
{
    return m_network->isOpening();
}

void ReaderConnection::attachSocket(QTcpSocket *socket, const QByteArray &ready)
{
    m_socket = socket;
    m_socket->setParent(this);
    connect(m_socket, &QTcpSocket::disconnected, this, [this] {
        m_lossTold = true;
        emit logMessage(tr("Reader disconnected: %1").arg(m_socket->errorString()));
        close();
    });
    attachDevice(m_socket);
    if (m_socket)
        processLine(ready);
    if (m_socket)
        onReadyRead(); // came with the first line
}

bool ReaderConnection::openSerial(const QString &portName, QString *errorText)
{
    auto *serial = new QSerialPort(portName, this);
    serial->setBaudRate(QSerialPort::Baud115200);
    serial->setDataBits(QSerialPort::Data8);
    serial->setParity(QSerialPort::NoParity);
    serial->setStopBits(QSerialPort::OneStop);
    serial->setFlowControl(QSerialPort::NoFlowControl);
    if (!serial->open(QIODevice::ReadWrite)) {
        if (errorText)
            *errorText = serial->errorString();
        delete serial;
        return false;
    }
    // Linux, macOS set DTR on open, Windows not
    const QSerialPortInfo usb(portName);
    if (hw::needsDtr(usb.vendorIdentifier(), usb.productIdentifier()))
        serial->setDataTerminalReady(true);
    m_serial = serial;
    connect(m_serial, &QSerialPort::errorOccurred, this, &ReaderConnection::onSerialError);
    attachDevice(m_serial);
    // Opening restarts some boards; those miss this ping
    scheduleGreeting();
    sendGreeting();
    serial->flush(); // before an Arduino boot loader listens
    return true;
}

void ReaderConnection::attachDevice(QIODevice *device)
{
    m_device = device;
    m_stopped = false;
    m_lossTold = false;
    m_buffer.clear();
    m_discardLine = false; // the old connection's line
    m_bootFailed = false;
    connect(device, &QIODevice::readyRead, this, &ReaderConnection::onReadyRead);
    emit connectionChanged(true);
}

ReaderInfo ReaderConnection::readerInfo() const
{
    return m_info;
}

QString ReaderConnection::errorCode(const QJsonObject &message)
{
    return message.value(proto::str(SP_KEY_CODE)).toString();
}

QString ReaderConnection::errorText(const QJsonObject &message)
{
    return corebridge::toQString(osc::errorText(corebridge::toJsonObject(message)));
}

QString ReaderConnection::shownError(const QJsonObject &message)
{
    return corebridge::toQString(osc::shownError(corebridge::toJsonObject(message)));
}

QString ReaderConnection::noAnswerText()
{
    return corebridge::toQString(osc::noAnswerText());
}

QString ReaderConnection::lostText()
{
    return tr("The connection to the reader was lost.");
}

QString ReaderConnection::restartedText()
{
    return tr("The reader restarted.");
}

// Only firmware text tells whose it is
QString ReaderConnection::errorLine(const QJsonObject &message)
{
    const QString text = shownError(message);
    return text == message.value(proto::str(SP_KEY_ERROR)).toString() ? tr("Reader error: %1").arg(text) : text;
}

QByteArray ReaderConnection::shownLine(const QByteArray &line)
{
    QJsonObject message = QJsonDocument::fromJson(line).object();
    bool changed = false;
    const auto hide = [&](const char *key, const QString &text) {
        message.insert(proto::str(key), text);
        changed = true;
    };
    // Factory keys are no passwords
    const auto isSecret = [](const QString &key) {
        return key.compare(u"FFFFFFFFFFFF"_s, Qt::CaseInsensitive) != 0 && key != u"000000000000"_s;
    };
    for (const char *key : {SP_KEY_PWD, SP_KEY_NEWPWD, SP_KEY_PACK, SP_KEY_PASSWORD, SP_KEY_PROOF}) {
        if (message.contains(proto::str(key)))
            hide(key, u"***"_s);
    }
    // Key A is never a password
    if (message.value(proto::str(SP_KEY_KEYB)).toBool() && message.contains(proto::str(SP_KEY_KEY))
        && isSecret(message.value(proto::str(SP_KEY_KEY)).toString()))
        hide(SP_KEY_KEY, u"***"_s);
    const QString command = cmdOf(message);
    if (command == proto::str(SP_CMD_WIFI_PWD) && message.contains(proto::str(SP_KEY_KEY)))
        hide(SP_KEY_KEY, u"***"_s);
    QString data = message.value(proto::str(SP_KEY_DATA)).toString();
    // Key B ends a sector trailer
    const auto hideKeyB = [&](qsizetype trailer) {
        if (isSecret(data.mid(trailer + 20, 12)))
            hide(SP_KEY_DATA, data.replace(trailer + 20, 12, QString(12, u'*')));
    };
    if (command == proto::str(SP_CMD_MFC_READ) || command == proto::str(SP_CMD_MFC_WRITE)) {
        const int first = message.value(proto::str(SP_KEY_BLOCK)).toInt();
        for (int i = 0; (i + 1) * 32 <= data.size(); ++i) {
            if (osc::mfc::isTrailer(first + i))
                hideKeyB(i * 32);
        }
    } else if (command == proto::str(SP_CMD_RAW)) {
        const osc::Bytes frame = corebridge::toBytes(QByteArray::fromHex(data.toLatin1()));
        // Gen 4: CF, password, CD, block number, data
        if (frame.size() == 23 && frame[0] == '\xCF' && frame[5] == '\xCD') {
            if (osc::mfc::isTrailer(std::uint8_t(frame[6])))
                hideKeyB(14);
        } else if (frame.size() == 16 && osc::mfc::accessBytesValid(frame.substr(6, 3))) {
            hideKeyB(0); // Gen 1 tells no block number
        }
    } else if ((command == proto::str(SP_CMD_FW_UPDATE) || command == proto::str(SP_CMD_DATA_SAVE)) && !data.isEmpty()) {
        hide(SP_KEY_DATA, u"(%1)"_s.arg(data.size() / 2)); // too long to show
    } else if (command == proto::str(SP_CMD_I15_XFER)) {
        // Code, manufacturer and password ID stay
        const int code = data.left(2).toInt(nullptr, 16);
        if (data.size() > 6 && (code == osc::type5::SetPassword || code == osc::type5::WritePassword))
            hide(SP_KEY_DATA, data.left(6) + QString(data.size() - 6, u'*'));
    }
    return changed ? QJsonDocument(message).toJson(QJsonDocument::Compact) : line;
}

QString ReaderConnection::notIdentifiedMessage(bool flashHint)
{
    return flashHint ? tr("The reader has not identified itself yet; try again in a moment (is the "
                          "firmware flashed?).")
                     : tr("The reader has not identified itself yet; try again in a moment.");
}

QString ReaderConnection::notReadyMessage() const
{
    if (!m_info.isValid())
        return notIdentifiedMessage();
    if (m_info.isSupported())
        return {};
    return tr("The reader runs firmware %1; OmniSpool needs version %2 or newer. Please flash the "
              "current firmware first.")
        .arg(m_info.firmware())
        .arg(ReaderInfo::MinFirmware);
}

QString ReaderConnection::notConnectedMessage()
{
    return tr("Connect to the reader first.");
}

QList<QSerialPortInfo> ReaderConnection::usablePorts()
{
    QList<QSerialPortInfo> ports;
    for (const QSerialPortInfo &port : QSerialPortInfo::availablePorts()) {
        // Linux names 32 ports even without the chip
        QFile type(u"/sys/class/tty/%1/type"_s.arg(port.portName()));
        if (!port.portName().startsWith(u"ttyS"_s) || !type.open(QIODevice::ReadOnly) || type.readAll().trimmed() != "0")
            ports << port;
    }
    return ports;
}

QString ReaderConnection::openFailedText(const QString &port, const QString &error)
{
    const QString advice = noAccessText(port);
    return tr("Could not open %1: %2").arg(port, error) + (advice.isEmpty() ? advice : u'\n' + advice);
}

QString ReaderConnection::noAccessText(const QString &port)
{
#ifdef Q_OS_LINUX
    const QFileInfo device(port.startsWith(u'/') ? port : u"/dev/"_s + port);
    if (device.exists() && !device.isWritable() && device.permission(QFile::WriteGroup))
        //: %1 = group of the serial ports, e.g. dialout
        return tr("You may not use this port yet: add your user to the group %1, then log out and in again.")
            .arg(device.group());
#else
    Q_UNUSED(port)
#endif
    return {};
}

QString ReaderConnection::busyMessage() const
{
    return tr("Another action is still running (%1).").arg(runningTask());
}

QString ReaderConnection::inUseMessage(bool alsoTasks) const
{
    if (!isOpen())
        return notConnectedMessage();
    if (alsoTasks ? isTaskRunning() : isBusy())
        return busyMessage();
    return m_stopped ? tr("Cancelled; no further command is sent.") : QString();
}

QString ReaderConnection::blockedMessage(bool alsoTasks) const
{
    const QString reason = inUseMessage(alsoTasks);
    return reason.isEmpty() ? notReadyMessage() : reason;
}

void ReaderConnection::setBaudRate(int baud)
{
    if (m_serial)
        m_serial->setBaudRate(baud > 0 ? baud : int(QSerialPort::Baud115200));
}

void ReaderConnection::close()
{
    m_network->cancel();
    if (!m_device)
        return;
    m_greetingTimer.stop();
    m_addressTimer.stop();
    m_lineLimit = 0;
    dropUnsent();
    m_info = ReaderInfo();
    m_subscribePending = false;
    m_identifyPending = false;
    disconnect(m_device, nullptr, this, nullptr);
    if (m_serial) {
        m_serial->close();
        m_serial->deleteLater();
        m_serial = nullptr;
    }
    if (m_socket) {
        m_socket->close();
        m_socket->deleteLater();
        m_socket = nullptr;
    }
    m_device = nullptr;
    if (isBusy())
        finishAction();
    emit connectionChanged(false);
}

// Closing would wait up to 30 s (Linux)
void ReaderConnection::dropUnsent()
{
    if (m_serial && !m_info.isValid())
        m_serial->clear(QSerialPort::Output);
}

bool ReaderConnection::isOpen() const
{
    return m_device && m_device->isOpen();
}

bool ReaderConnection::isTaskRunning() const
{
    return isBusy() || m_processes.isActive();
}

bool ReaderConnection::isGreetingDue() const
{
    return isOpen() && m_greetingTimer.isActive();
}

QString ReaderConnection::runningTask() const
{
    return m_processes.isActive() ? m_processes.name() : m_actionDescription;
}

bool ReaderConnection::isBusy() const
{
    return !m_actionId.isEmpty();
}

ProcessTracker *ReaderConnection::processes()
{
    return &m_processes;
}

QString ReaderConnection::currentAction() const
{
    return m_actionDescription;
}

void ReaderConnection::setTimeout(int milliseconds)
{
    m_timeoutMs = milliseconds;
}

void ReaderConnection::scheduleGreeting(int delayMs, int timeoutMs)
{
    m_greetingTimeoutMs = timeoutMs;
    m_greetingRetried = false;
    m_greetingTimer.start(delayMs);
}

void ReaderConnection::sendGreeting()
{
    if (!isOpen())
        return;
    if (m_actionId == GreetingAction)
        finishAction(); // the board restarted and missed it
    if (isBusy()) {
        m_identifyPending = true; // after the running action
        return;
    }
    startAction(GreetingAction, tr("Reader check"),
                {{proto::str(SP_KEY_CMD), proto::str(SP_CMD_PING)}}, m_greetingTimeoutMs);
}

bool ReaderConnection::startAction(const QString &actionId, const QString &description,
                                   const QJsonObject &command, int timeoutMs,
                                   const QStringList &quietErrors)
{
    if (const QString reason = inUseMessage(); !reason.isEmpty()) {
        emit logMessage(reason);
        return false;
    }
    // Older firmware: only the greeting, then the update
    if (m_info.isValid() && !m_info.isSupported() && cmdOf(command) != proto::str(SP_CMD_PING)) {
        emit logMessage(notReadyMessage());
        return false;
    }
    osc::Splitter splitter = m_splitter;
    osc::Text error;
    switch (splitter.plan(corebridge::toJsonObject(command), m_info.core(), m_tagWaitMs, &error)) {
    case osc::Splitter::Plan::Refused:
        emit logMessage(corebridge::toQString(error));
        return false;
    case osc::Splitter::Plan::Split:
        beginAction(actionId, description, quietErrors);
        m_splitter = splitter;
        m_splitTimeoutMs = timeoutMs;
        m_splitClock.start();
        proceedSplit(m_splitter.first(m_splitClock.elapsed()));
        return true;
    case osc::Splitter::Plan::Whole:
        break;
    }
    // Lists of the command are only here
    QJsonObject request = command;
    const QString timeout = proto::str(SP_KEY_TIMEOUT);
    if (const QJsonValue wait = corebridge::toQJsonObject(splitter.command()).value(timeout); !wait.isUndefined())
        request.insert(timeout, wait);
    QJsonObject line = request;
    line.insert(proto::str(SP_KEY_ID), m_nextRequestId);
    error = osc::Splitter::tooLong(size_t(QJsonDocument(line).toJson(QJsonDocument::Compact).size()),
                                   m_lineLimit > 0 ? m_lineLimit : m_info.maxLine());
    if (!error.isEmpty()) {
        emit logMessage(corebridge::toQString(error));
        return false;
    }
    beginAction(actionId, description, quietErrors);
    m_repeat.sent(corebridge::toJsonObject(request), m_info.maxLine());
    sendRequest(request, timeoutMs);
    return true;
}

void ReaderConnection::beginAction(const QString &actionId, const QString &description,
                                   const QStringList &quietErrors)
{
    m_actionId = actionId;
    m_actionDescription = description;
    m_actionQuietErrors = quietErrors;
    emit busyChanged(true);
}

bool ReaderConnection::sendRequest(const QJsonObject &command, int timeoutMs)
{
    QJsonObject request = command;
    m_sentCommand = cmdOf(command);
    const int requestId = m_nextRequestId;
    request.insert(proto::str(SP_KEY_ID), requestId);
    m_nextRequestId = requestId == std::numeric_limits<int>::max() ? 1 : requestId + 1;
    m_actionRequestId = requestId;
    writeLine(QJsonDocument(request).toJson(QJsonDocument::Compact));
    m_timer.start(timeoutMs > 0 ? timeoutMs : m_timeoutMs);
    return true;
}

bool ReaderConnection::sendRaw(const QByteArray &line)
{
    // Never between two steps of a write
    if (const QString reason = inUseMessage(true); !reason.isEmpty()) {
        emit logMessage(reason);
        return false;
    }
    m_addressTimer.stop(); // another line may withdraw this one
    writeLine(line.trimmed());
    return true;
}

void ReaderConnection::interrupt()
{
    if (isOpen() && isBusy())
        m_device->write("\n"); // no command, readers skip it
}

void ReaderConnection::writeLine(const QByteArray &line)
{
    m_device->write(line + '\n');
    emit lineSent(shownLine(line));
}

void ReaderConnection::onReadyRead()
{
    m_buffer += m_device->readAll();
    qsizetype idx;
    while ((idx = m_buffer.indexOf('\n')) >= 0) {
        const QByteArray line = m_buffer.left(idx).trimmed();
        m_buffer.remove(0, idx + 1);
        if (m_discardLine) { // rest of an overlong line
            m_discardLine = false;
            continue;
        }
        if (!line.isEmpty())
            processLine(line);
    }
    if (m_buffer.size() > MaxReplyBytes) {
        m_buffer.clear();
        if (!m_discardLine)
            emit logMessage(tr("The reader sent a line longer than 1 MiB; it was discarded."));
        m_discardLine = true;
    }
}

void ReaderConnection::processLine(const QByteArray &line)
{
    emit lineReceived(shownLine(line));
    QJsonParseError err{};
    QJsonDocument doc = QJsonDocument::fromJson(line, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        // ESP8266: boot output without line end before "ready"
        const qsizetype start = line.lastIndexOf("{\"status\":");
        doc = start > 0 ? QJsonDocument::fromJson(line.mid(start)) : QJsonDocument();
        checkBootFailure(doc.isObject() ? line.left(start) : line);
        if (!doc.isObject())
            return;
    }
    m_bootFailed = false;
    QJsonObject message = doc.object();
    QString status = message.value(proto::str(SP_KEY_STATUS)).toString();
    if (status == proto::str(SP_ST_EVENT)) {
        // During a split it reports the progress
        if (!m_splitter.isActive()) {
            if (isBusy() && isReplyToAction(message))
                m_timer.start(); // it still works
            emit readerEvent(message);
        }
        return;
    }
    if (status == proto::str(SP_ST_READY)) {
        m_identifyPending = false;
        // It restarted; no reply to the greeting either
        if (isBusy() && (m_info.isValid() || m_actionId == GreetingAction))
            onRestart();
        onReaderIdentified(message);
    }
    const bool reply = isBusy() && isReplyToAction(message);
    if (reply && isOtherTag(message)) {
        message = otherTag(message);
        status = proto::str(SP_ST_ERROR);
    }
    if (reply && status == proto::str(SP_ST_ERROR)) {
        const osc::Reply failed = corebridge::toReply(message);
        if (m_repeat.wants(failed)) {
            sendRequest(corebridge::toQJsonObject(m_repeat.command()), m_timer.interval());
            return;
        }
        if (const osc::Reply &counting = m_repeat.counting(failed); &counting != &failed)
            message = corebridge::toQJsonObject(counting, {});
    }
    const bool split = reply && m_splitter.isActive();
    // Rest of a cut line before the ping
    const bool again = reply && m_actionId == GreetingAction && !m_greetingRetried && status == proto::str(SP_ST_ERROR)
                       && (errorCode(message) == proto::str(SP_ERR_INVALID_JSON)
                           || errorCode(message) == proto::str(SP_ERR_LINE_TOO_LONG));
    if (status == proto::str(SP_ST_ERROR) && !split && !again
        && !(reply && m_actionQuietErrors.contains(errorCode(message))))
        emit logMessage(errorLine(message));
    const int finished = m_finished;
    emit messageReceived(message);
    if (split) {
        if (finished == m_finished) // not closed meanwhile
            proceedSplit(m_splitter.reply(corebridge::toReply(message), corebridge::toStd(m_expectedUid),
                                          m_splitClock.elapsed()));
    } else if (reply) {
        const QString id = m_actionId;
        finishAction();
        if (again) {
            m_greetingRetried = true;
            sendGreeting();
            return;
        }
        emit actionFinished(id, message);
        if (id == AddressAction)
            rememberNetwork(message);
        if (id == GreetingAction && status == proto::str(SP_ST_OK))
            onReaderIdentified(message);
    }
    startSubscription();
}

// The ESP32 boot ROM repeats its lines endlessly
void ReaderConnection::checkBootFailure(const QByteArray &line)
{
    if (m_bootFailed)
        return;
    // Header at 0x1000 or 0x0 unreadable (esptool)
    m_bootFailed = line.contains("flash read err") || line.toLower().contains("invalid header");
    if (m_bootFailed) {
        emit logMessage(tr("The board does not start: it cannot read firmware from its flash memory. Is a wire "
                           "on a pin of the flash chip (ESP32: CMD, CLK, SD0 to SD3 or D0 to D3)? Unplug USB and "
                           "move it. Otherwise flash the firmware again."));
    }
}

void ReaderConnection::onReaderIdentified(const QJsonObject &message)
{
    m_greetingTimer.stop();
    m_info = ReaderInfo::fromMessage(message);
    rememberNetwork(message);
    if (!m_socket && m_info.supports(proto::str(SP_CMD_WIFI_GET)) && !message.contains(proto::str(SP_KEY_ADDRESS)))
        m_addressTimer.start();
    m_splitter.setMaxData(m_info.maxData());
    // A reset ends subscriptions, so subscribe again
    m_subscribePending = m_info.isSupported() && m_info.supports(proto::str(SP_CMD_SUBSCRIBE))
                         && m_info.hasEvent(proto::str(SP_EV_PROGRESS));
    emit readerReady(message);
}

void ReaderConnection::rememberNetwork(const QJsonObject &message) const
{
    if (m_socket) // the one in use is known
        return;
    const NetworkReader reader = NetworkReader::fromMessage(message);
    const QJsonValue ssid = message.value(proto::str(SP_KEY_SSID));
    // No network stored: the address is free
    if (ssid.isString() && ssid.toString().isEmpty() && reader.address.isNull())
        reader.forget();
    else
        reader.remember();
}

void ReaderConnection::refreshIdentity()
{
    m_identifyPending = true;
    startSubscription();
}

void ReaderConnection::startSubscription()
{
    if (!isOpen() || isBusy())
        return;
    if (m_identifyPending) {
        m_identifyPending = false;
        m_greetingRetried = false;
        startAction(GreetingAction, tr("Reader check"),
                    {{proto::str(SP_KEY_CMD), proto::str(SP_CMD_PING)}}, m_greetingTimeoutMs);
        return;
    }
    if (!m_subscribePending)
        return;
    m_subscribePending = false;
    const QJsonObject command{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_SUBSCRIBE)},
                              {proto::str(SP_KEY_EVENTS),
                               QJsonArray{proto::str(SP_EV_PROGRESS)}}};
    startAction(SubscribeAction, tr("Reader check"), command, m_greetingTimeoutMs);
}

bool ReaderConnection::isReplyToAction(const QJsonObject &message) const
{
    // Left over from a program before
    const QString command = cmdOf(message);
    if (m_actionId == GreetingAction && !command.isEmpty() && command != proto::str(SP_CMD_PING))
        return false;
    // Readers echo "id"
    const QJsonValue id = message.value(proto::str(SP_KEY_ID));
    if (!id.isUndefined())
        return id.toInteger(-1) == m_actionRequestId;
    // Without: raw line, or an unreadable one
    const QString code = errorCode(message);
    if (m_info.isValid() && code != proto::str(SP_ERR_INVALID_JSON)
        && code != proto::str(SP_ERR_LINE_TOO_LONG))
        return false;
    return isResponse(message);
}

QJsonObject ReaderConnection::otherTag(const QJsonObject &found) const
{
    osc::Text error;
    const osc::Reply other = osc::Splitter::otherTag(corebridge::toJsonObject(found),
                                                     corebridge::toStd(m_expectedUid), &error);
    return corebridge::toQJsonObject(other, error);
}

// Later selects are checked by the flows
bool ReaderConnection::isOtherTag(const QJsonObject &message)
{
    if (m_expectedUid.isEmpty() || m_sentCommand != proto::str(SP_CMD_SELECT)
        || message.value(proto::str(SP_KEY_STATUS)).toString() != proto::str(SP_ST_OK))
        return false;
    if (message.value(proto::str(SP_KEY_UID)).toString().compare(m_expectedUid, Qt::CaseInsensitive))
        return true;
    m_expectedUid.clear(); // a clone gets a new UID
    return false;
}

bool ReaderConnection::isResponse(const QJsonObject &message)
{
    // "ready" follows a reset, not a command
    const QString status = message.value(proto::str(SP_KEY_STATUS)).toString();
    return status == proto::str(SP_ST_OK) || status == proto::str(SP_ST_ERROR);
}

void ReaderConnection::proceedSplit(const osc::Splitter::Next &next)
{
    const int finished = m_finished;
    if (next.uidFound)
        m_expectedUid.clear();
    if (!next.log.isEmpty())
        emit logMessage(corebridge::toQString(next.log));
    if (next.total > 0) {
        emit readerEvent({{proto::str(SP_KEY_STATUS), proto::str(SP_ST_EVENT)},
                          {proto::str(SP_KEY_EVENT), proto::str(SP_EV_PROGRESS)},
                          {proto::str(SP_KEY_DONE), next.done},
                          {proto::str(SP_KEY_TOTAL), next.total}});
    }
    if (finished != m_finished) // closed meanwhile
        return;
    if (!next.send) {
        finishSplit(corebridge::toQJsonObject(next.reply, next.error));
        return;
    }
    m_repeat.sent(next.command, m_info.maxLine());
    sendRequest(corebridge::toQJsonObject(next.command), m_splitTimeoutMs);
}

void ReaderConnection::finishSplit(const QJsonObject &response)
{
    const QString id = m_actionId;
    if (response.value(proto::str(SP_KEY_STATUS)).toString() == proto::str(SP_ST_ERROR)
        && !m_actionQuietErrors.contains(errorCode(response)))
        emit logMessage(errorLine(response));
    finishAction();
    emit actionFinished(id, response);
    startSubscription();
}

void ReaderConnection::finishAction()
{
    ++m_finished;
    m_splitter.reset();
    m_repeat.wipe();
    m_timer.stop();
    m_actionId.clear();
    m_actionDescription.clear();
    m_actionQuietErrors.clear();
    m_actionRequestId = 0;
    emit busyChanged(false);
}

void ReaderConnection::onTimeout()
{
    if (!isBusy())
        return;
    if (!m_actionQuietErrors.contains(proto::str(osc::code::NoAnswer)))
        emit logMessage(tr("Timeout: %1 (is the reader responding, is the firmware flashed?)")
                            .arg(m_actionDescription));
    const QString id = m_actionId;
    finishAction();
    emit timedOut(id);
    startSubscription();
}

// The command is lost, no reply follows
void ReaderConnection::onRestart()
{
    if (m_actionId != GreetingAction && m_actionId != SubscribeAction)
        //: %1 = action, e.g. Write OpenSpool tag
        emit logMessage(tr("The reader restarted; stopped: %1").arg(m_actionDescription));
    finishAction();
}

void ReaderConnection::onSerialError(QSerialPort::SerialPortError error)
{
    if (error != QSerialPort::ResourceError)
        return;
    m_lossTold = true;
    emit logMessage(tr("Reader disconnected: %1").arg(m_serial->errorString()));
    close();
}

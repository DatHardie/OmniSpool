#include "readerconnection.h"

#include "protocol.h"

#include <QIODevice>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>

#include <limits>

using namespace Qt::StringLiterals;

namespace {
const auto GreetingAction = "reader_greeting"_L1;
const auto SubscribeAction = "reader_subscribe"_L1;
}

ReaderConnection::ReaderConnection(QObject *parent)
    : QObject(parent)
{
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, &ReaderConnection::onTimeout);
    m_greetingTimer.setSingleShot(true);
    connect(&m_greetingTimer, &QTimer::timeout, this, &ReaderConnection::sendGreeting);
}

bool ReaderConnection::openSerial(const QString &portName, QString *errorText)
{
    close();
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
    m_serial = serial;
    connect(m_serial, &QSerialPort::errorOccurred, this, &ReaderConnection::onSerialError);
    attachDevice(m_serial);
    // Opening resets the ESP only on some systems
    scheduleGreeting();
    return true;
}

void ReaderConnection::attachDevice(QIODevice *device)
{
    m_device = device;
    m_buffer.clear();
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

QString ReaderConnection::notIdentifiedMessage()
{
    return tr("The reader has not identified itself yet; try again in a moment (is the "
              "firmware flashed?).");
}

void ReaderConnection::close()
{
    if (!m_device)
        return;
    m_greetingTimer.stop();
    m_info = ReaderInfo();
    m_subscribePending = false;
    disconnect(m_device, nullptr, this, nullptr);
    if (m_serial) {
        m_serial->close();
        m_serial->deleteLater();
        m_serial = nullptr;
    }
    m_device = nullptr;
    if (isBusy())
        finishAction();
    emit connectionChanged(false);
}

bool ReaderConnection::isOpen() const
{
    return m_device && m_device->isOpen();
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
    m_greetingTimer.start(delayMs);
}

void ReaderConnection::sendGreeting()
{
    // A running action already talks to the reader
    if (!isOpen() || isBusy())
        return;
    startAction(GreetingAction, tr("Reader check"),
                {{proto::str(SP_KEY_CMD), proto::str(SP_CMD_PING)}}, m_greetingTimeoutMs);
}

bool ReaderConnection::startAction(const QString &actionId, const QString &description,
                                   const QJsonObject &command, int timeoutMs,
                                   const QStringList &quietErrors)
{
    if (!isOpen()) {
        emit logMessage(tr("Connect to the reader first."));
        return false;
    }
    if (isBusy()) {
        emit logMessage(tr("Another action is still running (%1).").arg(m_actionDescription));
        return false;
    }
    // Readers before protocol 3 ignore "id"
    QJsonObject request = command;
    const int requestId = m_nextRequestId;
    request.insert(proto::str(SP_KEY_ID), requestId);
    const QByteArray line = QJsonDocument(request).toJson(QJsonDocument::Compact);
    if (line.size() > m_info.maxLine()) {
        emit logMessage(tr("The command is too long for this reader (%1 of %2 characters).")
                            .arg(line.size())
                            .arg(m_info.maxLine()));
        return false;
    }
    m_nextRequestId = requestId == std::numeric_limits<int>::max() ? 1 : requestId + 1;
    m_actionId = actionId;
    m_actionDescription = description;
    m_actionQuietErrors = quietErrors;
    m_actionRequestId = requestId;
    emit busyChanged(true);
    writeLine(line);
    m_timer.start(timeoutMs > 0 ? timeoutMs : m_timeoutMs);
    return true;
}

bool ReaderConnection::sendRaw(const QByteArray &line)
{
    if (!isOpen()) {
        emit logMessage(tr("Connect to the reader first."));
        return false;
    }
    writeLine(line.trimmed());
    return true;
}

void ReaderConnection::writeLine(const QByteArray &line)
{
    m_device->write(line + '\n');
    emit lineSent(line);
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
    emit lineReceived(line);
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(line, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        emit logMessage(tr("Reader sent an unknown line: %1").arg(QString::fromUtf8(line)));
        return;
    }
    const QJsonObject message = doc.object();
    const QString status = message.value(proto::str(SP_KEY_STATUS)).toString();
    if (status == proto::str(SP_ST_EVENT)) {
        emit readerEvent(message);
        return;
    }
    if (status == proto::str(SP_ST_READY)) {
        m_greetingTimer.stop();
        onReaderIdentified(message);
    }
    const bool reply = isBusy() && isReplyToAction(message);
    if (status == proto::str(SP_ST_ERROR)
        && !(reply && m_actionQuietErrors.contains(errorCode(message))))
        emit logMessage(tr("Reader error: %1")
                            .arg(message.value(proto::str(SP_KEY_ERROR)).toString()));
    emit messageReceived(message);
    if (reply) {
        const QString id = m_actionId;
        finishAction();
        emit actionFinished(id, message);
        if (id == GreetingAction && status == proto::str(SP_ST_OK))
            onReaderIdentified(message);
    }
    startSubscription();
}

void ReaderConnection::onReaderIdentified(const QJsonObject &message)
{
    m_info = ReaderInfo::fromMessage(message);
    // A reset ends subscriptions, so subscribe again
    m_subscribePending = m_info.supports(proto::str(SP_CMD_SUBSCRIBE))
                         && m_info.hasEvent(proto::str(SP_EV_PROGRESS));
    emit readerReady(message);
}

void ReaderConnection::startSubscription()
{
    if (!m_subscribePending || !isOpen() || isBusy())
        return;
    m_subscribePending = false;
    const QJsonObject command{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_SUBSCRIBE)},
                              {proto::str(SP_KEY_EVENTS),
                               QJsonArray{proto::str(SP_EV_PROGRESS)}}};
    startAction(SubscribeAction, tr("Reader check"), command, m_greetingTimeoutMs);
}

bool ReaderConnection::isReplyToAction(const QJsonObject &message) const
{
    // Protocol 3 echoes "id"; older readers answer in order
    const QJsonValue id = message.value(proto::str(SP_KEY_ID));
    if (!id.isUndefined())
        return id.toInteger(-1) == m_actionRequestId;
    return isResponse(message);
}

bool ReaderConnection::isResponse(const QJsonObject &message)
{
    // "ready" follows a reset, not a command
    const QString status = message.value(proto::str(SP_KEY_STATUS)).toString();
    return status == proto::str(SP_ST_OK) || status == proto::str(SP_ST_ERROR)
        || status == proto::str(SP_ST_SCAN) || status == proto::str(SP_ST_NTAG)
        || status == proto::str(SP_ST_BAMBU) || status == proto::str(SP_ST_BAMBU_KDF);
}

void ReaderConnection::finishAction()
{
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
    emit logMessage(tr("Timeout: %1 (is the reader responding, is the firmware flashed?)")
                        .arg(m_actionDescription));
    finishAction();
    startSubscription();
}

void ReaderConnection::onSerialError(QSerialPort::SerialPortError error)
{
    if (error != QSerialPort::ResourceError)
        return;
    emit logMessage(tr("Reader disconnected: %1").arg(m_serial->errorString()));
    close();
}

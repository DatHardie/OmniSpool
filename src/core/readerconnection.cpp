#include "readerconnection.h"

#include "bambudumpstore.h"
#include "corebridge.h"
#include "hardware.h"
#include "protocol.h"

#include <QIODevice>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QSerialPortInfo>

#include <limits>

using namespace Qt::StringLiterals;

namespace {
const auto GreetingAction = "reader_greeting"_L1;
const auto SubscribeAction = "reader_subscribe"_L1;

QString hex(const QByteArray &bytes)
{
    return QString::fromLatin1(bytes.toHex().toUpper());
}

QString cmdOf(const QJsonObject &command)
{
    return command.value(proto::str(SP_KEY_CMD)).toString();
}

QJsonObject errorReply(const char *code, const QString &message)
{
    return {{proto::str(SP_KEY_STATUS), proto::str(SP_ST_ERROR)},
            {proto::str(SP_KEY_CODE), QLatin1StringView(code)},
            {proto::str(SP_KEY_ERROR), message}};
}
}

ReaderConnection::ReaderConnection(QObject *parent)
    : QObject(parent)
    , m_splitter(corebridge::hmacSha256)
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
    // Linux and macOS set DTR on open, Windows not
    const QSerialPortInfo usb(portName);
    if (hw::needsDtr(usb.vendorIdentifier(), usb.productIdentifier()))
        serial->setDataTerminalReady(true);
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
    return corebridge::orNull(osc::errorText(corebridge::toJsonObject(message)));
}

QString ReaderConnection::notIdentifiedMessage()
{
    return tr("The reader has not identified itself yet; try again in a moment (is the "
              "firmware flashed?).");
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

void ReaderConnection::close()
{
    if (!m_device)
        return;
    m_greetingTimer.stop();
    m_info = ReaderInfo();
    m_subscribePending = false;
    m_identifyPending = false;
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
    if (!isOpen()) {
        emit logMessage(tr("Connect to the reader first."));
        return false;
    }
    if (isBusy()) {
        emit logMessage(tr("Another action is still running (%1).").arg(m_actionDescription));
        return false;
    }
    // Older firmware: only the greeting, then the update
    if (m_info.isValid() && !m_info.isSupported() && cmdOf(command) != proto::str(SP_CMD_PING)) {
        emit logMessage(notReadyMessage());
        return false;
    }
    if (cmdOf(command) == proto::CmdBambuKeys) { // computed here, answered later
        beginAction(actionId, description, quietErrors);
        QJsonObject reply = localKdf(command);
        reply.insert(proto::str(SP_KEY_CMD), proto::CmdBambuKeys);
        QTimer::singleShot(0, this, [this, reply, actionId] {
            if (m_actionId == actionId)
                finishSplit(reply);
        });
        return true;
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
        proceedSplit(m_splitter.first(m_splitClock.elapsed()), {});
        return true;
    case osc::Splitter::Plan::Whole:
        break;
    }
    QJsonObject request = command;
    request.insert(proto::str(SP_KEY_ID), m_nextRequestId);
    const QByteArray line = QJsonDocument(request).toJson(QJsonDocument::Compact);
    if (line.size() > m_info.maxLine()) {
        emit logMessage(tr("The command is too long for this reader (%1 of %2 characters).")
                            .arg(line.size())
                            .arg(m_info.maxLine()));
        return false;
    }
    beginAction(actionId, description, quietErrors);
    sendRequest(command, timeoutMs);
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
    if (m_tagWaitMs > 0 && m_sentCommand == proto::str(SP_CMD_SELECT)
        && !request.contains(proto::str(SP_KEY_TIMEOUT)))
        request.insert(proto::str(SP_KEY_TIMEOUT), m_tagWaitMs);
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
    if (!isOpen()) {
        emit logMessage(tr("Connect to the reader first."));
        return false;
    }
    // Never between two steps of a write
    if (isTaskRunning()) {
        emit logMessage(tr("Another action is still running (%1).").arg(runningTask()));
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
    QJsonDocument doc = QJsonDocument::fromJson(line, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        // ESP8266: boot output without line end before "ready"
        const qsizetype start = line.lastIndexOf("{\"status\":");
        doc = start > 0 ? QJsonDocument::fromJson(line.mid(start)) : QJsonDocument();
        // Boot output: no control characters in the log
        QString text = QString::fromUtf8(doc.isObject() ? line.left(start) : line);
        for (QChar &c : text) {
            if (c.unicode() < 0x20 || c.unicode() == 0x7F || c == QChar::ReplacementCharacter)
                c = u'?';
        }
        logUnknownLine(text);
        if (!doc.isObject())
            return;
    }
    m_bootFailed = false;
    QJsonObject message = doc.object();
    QString status = message.value(proto::str(SP_KEY_STATUS)).toString();
    if (status == proto::str(SP_ST_EVENT)) {
        // During a split the progress comes from the split
        if (!m_splitter.isActive())
            emit readerEvent(message);
        return;
    }
    if (status == proto::str(SP_ST_READY)) {
        m_greetingTimer.stop();
        m_identifyPending = false;
        // Known reader says "ready" again: it restarted
        if (isBusy() && m_info.isValid())
            onRestart();
        onReaderIdentified(message);
    }
    const bool reply = isBusy() && isReplyToAction(message);
    if (reply && isOtherTag(message)) {
        message = otherTag(message);
        status = proto::str(SP_ST_ERROR);
    }
    const bool split = reply && m_splitter.isActive();
    if (status == proto::str(SP_ST_ERROR) && !split
        && !(reply && m_actionQuietErrors.contains(errorCode(message))))
        emit logMessage(tr("Reader error: %1")
                            .arg(message.value(proto::str(SP_KEY_ERROR)).toString()));
    const int finished = m_finished;
    emit messageReceived(message);
    if (split) {
        if (finished == m_finished) // not closed meanwhile
            proceedSplit(m_splitter.reply(corebridge::toReply(message), corebridge::toStd(m_expectedUid),
                                          m_splitClock.elapsed()),
                         message);
    } else if (reply) {
        const QString id = m_actionId;
        finishAction();
        // Rest of a cut-off line glued to the ping
        const QString code = errorCode(message);
        if (id == GreetingAction && !m_greetingRetried && status == proto::str(SP_ST_ERROR)
            && (code == proto::str(SP_ERR_INVALID_JSON) || code == proto::str(SP_ERR_LINE_TOO_LONG))) {
            m_greetingRetried = true;
            sendGreeting();
            return;
        }
        emit actionFinished(id, message);
        if (id == GreetingAction && status == proto::str(SP_ST_OK))
            onReaderIdentified(message);
    }
    startSubscription();
}

// The ESP32 boot ROM repeats its lines without end
void ReaderConnection::logUnknownLine(const QString &text)
{
    if (m_bootFailed)
        return;
    emit logMessage(tr("Reader sent an unknown line: %1").arg(text));
    // Header at 0x1000 or 0x0 unreadable (esptool, "Boot Mode Selection")
    m_bootFailed = text.contains(u"flash read err"_s) || text.contains(u"invalid header"_s, Qt::CaseInsensitive);
    if (m_bootFailed) {
        emit logMessage(tr("The board does not start: it cannot read firmware from its flash memory. Is a wire "
                           "on a pin of the flash chip (ESP32: CMD, CLK, SD0 to SD3 or D0 to D3)? Unplug USB and "
                           "move it. Otherwise flash the firmware again. Further lines of this kind are hidden."));
    }
}

void ReaderConnection::onReaderIdentified(const QJsonObject &message)
{
    m_info = ReaderInfo::fromMessage(message);
    m_splitter.setMaxData(m_info.maxData());
    // A reset ends subscriptions, so subscribe again
    m_subscribePending = m_info.isSupported() && m_info.supports(proto::str(SP_CMD_SUBSCRIBE))
                         && m_info.hasEvent(proto::str(SP_EV_PROGRESS));
    emit readerReady(message);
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
    return splitAnswer(osc::Splitter::otherTag(corebridge::toJsonObject(found),
                                               corebridge::toStd(m_expectedUid)),
                       found);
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

void ReaderConnection::proceedSplit(const osc::Splitter::Next &next, const QJsonObject &message)
{
    const int finished = m_finished;
    if (next.uidFound)
        m_expectedUid.clear();
    if (next.keep)
        m_splitBase = message;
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
    if (next.send)
        sendRequest(corebridge::toQJsonObject(next.command), m_splitTimeoutMs);
    else
        finishSplit(splitAnswer(next.answer, message));
}

QJsonObject ReaderConnection::splitAnswer(const osc::Splitter::Answer &answer, const QJsonObject &message) const
{
    using From = osc::Splitter::Answer::From;
    QJsonObject response = answer.from == From::Kept      ? m_splitBase
                           : answer.from == From::Current ? message
                                                          : QJsonObject();
    const QJsonObject set = corebridge::toQJsonObject(answer.set);
    for (auto it = set.begin(); it != set.end(); ++it)
        response.insert(it.key(), it.value());
    if (!answer.error.isEmpty())
        response.insert(proto::str(SP_KEY_ERROR), corebridge::toQString(answer.error));
    if (answer.blocks)
        response.insert(proto::KeyBlocks, QJsonArray::fromStringList(corebridge::toQStringList(*answer.blocks)));
    for (const std::string &key : answer.removed)
        response.remove(corebridge::fromStd(key));
    return response;
}

void ReaderConnection::finishSplit(const QJsonObject &response)
{
    const QString id = m_actionId;
    if (response.value(proto::str(SP_KEY_STATUS)).toString() == proto::str(SP_ST_ERROR)
        && !m_actionQuietErrors.contains(errorCode(response)))
        emit logMessage(tr("Reader error: %1")
                            .arg(response.value(proto::str(SP_KEY_ERROR)).toString()));
    finishAction();
    emit actionFinished(id, response);
    startSubscription();
}

// Bambu keys from the UID
QJsonObject ReaderConnection::localKdf(const QJsonObject &command) const
{
    const QString uidHex = command.value(proto::str(SP_KEY_UID)).toString();
    const QByteArray uid = QByteArray::fromHex(uidHex.toLatin1());
    if (uidHex.size() < 4 || uidHex.size() > 32 || uidHex.size() % 2 != 0
        || hex(uid).compare(uidHex, Qt::CaseInsensitive) != 0)
        return errorReply(SP_ERR_INVALID_ARGUMENT, u"Invalid UID"_s);
    QJsonArray keys;
    for (const QByteArray &k : BambuDump::deriveKeysA(uid))
        keys.append(hex(k));
    return {{proto::str(SP_KEY_STATUS), proto::str(SP_ST_OK)},
            {proto::str(SP_KEY_UID), uidHex},
            {proto::str(SP_KEY_KEYS), keys}};
}

void ReaderConnection::finishAction()
{
    ++m_finished;
    m_splitter.reset();
    m_splitBase = {};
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
    emit logMessage(tr("Reader disconnected: %1").arg(m_serial->errorString()));
    close();
}

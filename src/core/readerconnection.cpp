#include "readerconnection.h"

#include "bambudumpstore.h"
#include "hardware.h"
#include "protocol.h"
#include "type5.h"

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
constexpr int NtagSmallestUserPages = 36; // NTAG213, pages 4-39
constexpr int MfcMaxBlocks = 64;          // per mfcread/mfcwrite, PROTOCOL.md
constexpr int NtagMaxBytes = 892;         // ntagwrite: CC and 888 user bytes
constexpr int TagWaitMs = 10000;          // default of "timeout", PROTOCOL.md
constexpr int MinTagWaitMs = 100;
// Search in turns: ISO 14443-A, then ISO 15693
constexpr int SelectTurnMs = 500;
constexpr int InventoryTurnMs = 300;

QString hex(const QByteArray &bytes)
{
    return QString::fromLatin1(bytes.toHex().toUpper());
}

QString cmdOf(const QJsonObject &command)
{
    return command.value(proto::str(SP_KEY_CMD)).toString();
}

// Line with the longest id startAction adds
qsizetype lineSize(QJsonObject command)
{
    command.insert(proto::str(SP_KEY_ID), std::numeric_limits<int>::max());
    return QJsonDocument(command).toJson(QJsonDocument::Compact).size();
}

// Write data in pieces that fit; empty if impossible
// Only what one command could carry: no invalid pieces
QList<QJsonObject> splitWrite(const QJsonObject &command, int maxLine, int unit,
                              QLatin1StringView posKey, int maxBytes)
{
    const QString text = command.value(proto::str(SP_KEY_DATA)).toString();
    const QByteArray data = QByteArray::fromHex(text.toLatin1());
    const QJsonValue start = command.value(posKey);
    if (data.isEmpty() || data.size() % unit != 0 || data.size() > maxBytes
        || data.size() * 2 != text.size() || !start.isDouble())
        return {};
    QJsonObject empty = command;
    // Every piece names the whole range (firmware 36)
    empty.insert(proto::str(SP_KEY_END), start.toInt() + int(data.size()) / unit - 1);
    empty.insert(proto::str(SP_KEY_DATA), QString());
    const qsizetype room = maxLine - lineSize(empty) - 8; // longer position number
    const int units = int(qMin<qsizetype>(room / (2 * unit), MfcMaxBlocks));
    if (units < 1)
        return {};
    QList<QJsonObject> pieces;
    for (int pos = 0; pos < data.size(); pos += units * unit) {
        QJsonObject piece = empty;
        piece.insert(posKey, start.toInt() + pos / unit);
        piece.insert(proto::str(SP_KEY_DATA), hex(data.mid(pos, units * unit)));
        pieces.append(piece);
    }
    return pieces;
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
    const QString code = errorCode(message);
    if (code == proto::str(SP_ERR_NO_TAG))
        return tr("No tag on the reader.");
    if (code == proto::str(SP_ERR_TAG_LOST))
        return tr("The tag was lost during the command.");
    if (code == proto::str(SP_ERR_AUTH_FAILED))
        return tr("Authentication failed.");
    if (code == proto::str(SP_ERR_READ_FAILED))
        return tr("Reading failed.");
    if (code == proto::str(SP_ERR_WRITE_FAILED))
        return tr("Writing failed.");
    if (code == proto::str(SP_ERR_VERIFY_FAILED))
        return tr("Reading back after writing failed.");
    if (code == proto::str(SP_ERR_TAG_MISMATCH))
        return tr("Another tag is on the reader.");
    const QString text = message.value(proto::str(SP_KEY_ERROR)).toString();
    return text.isEmpty() ? code : text;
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
    Split split;
    QString error;
    if (planSplit(command, &split, &error)) {
        beginAction(actionId, description, quietErrors);
        split.timeoutMs = timeoutMs;
        m_split = split;
        if (m_split.kind == Split::None) { // computed here, answered later
            const QJsonObject reply = localKdf(command);
            QTimer::singleShot(0, this, [this, reply, actionId] {
                if (m_actionId == actionId)
                    finishSplit(reply);
            });
            return true;
        }
        if (m_split.findMs > 0) {
            m_split.pending.clear();
            m_split.findTime.start();
            m_split.pending.append(findRequest(proto::str(SP_CMD_SELECT)));
        }
        sendRequest(m_split.pending.takeFirst(), timeoutMs);
        return true;
    }
    if (!error.isEmpty()) {
        emit logMessage(error);
        return false;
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

// true: split (or local Bambu keys); error: impossible
bool ReaderConnection::planSplit(const QJsonObject &command, Split *split, QString *error) const
{
    const QString cmd = cmdOf(command);
    const int maxLine = m_info.maxLine();
    split->cmd = cmd;
    split->command = command;
    if (cmd == proto::CmdBambuKeys)
        return true; // Kind None: answered locally
    if ((cmd == proto::CmdBambuRead || cmd == proto::str(SP_CMD_SELECT))
        && m_info.supports(proto::str(SP_CMD_I15_INV)) && m_info.hasRf(proto::str(SP_RF_15693))) {
        split->findMs = command.value(proto::str(SP_KEY_TIMEOUT))
                            .toInt(m_tagWaitMs > 0 ? m_tagWaitMs : TagWaitMs);
    }
    if (cmd == proto::str(SP_CMD_SELECT) && split->findMs > 0) {
        split->kind = Split::Find;
        return true;
    }
    if (cmd == proto::CmdBambuRead) {
        split->kind = Split::BambuRead;
        QJsonObject select{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_SELECT)}};
        if (command.contains(proto::str(SP_KEY_TIMEOUT)))
            select.insert(proto::str(SP_KEY_TIMEOUT), command.value(proto::str(SP_KEY_TIMEOUT)));
        split->pending = {select};
        split->total = 17; // select, 16 sectors
        return true;
    }
    if (cmd == proto::str(SP_CMD_NTAG_READ) && !command.contains(proto::str(SP_KEY_PAGE))) {
        QJsonObject first = command;
        first.insert(proto::str(SP_KEY_PAGE), 4);
        first.insert(proto::str(SP_KEY_COUNT), qMin(NtagSmallestUserPages, qMax(1, m_info.maxData() / 4)));
        split->kind = Split::NtagRead;
        split->pending = {first};
        return true;
    }
    const int maxBlocks = qMin(MfcMaxBlocks, m_info.maxData() / 16);
    const QJsonValue count = command.value(proto::str(SP_KEY_COUNT));
    const QJsonValue block = command.value(proto::str(SP_KEY_BLOCK));
    if (cmd == proto::str(SP_CMD_MFC_READ) && count.isDouble() && block.isDouble()
        && count.toInt() > maxBlocks && count.toInt() <= MfcMaxBlocks && maxBlocks > 0) {
        for (int b = 0; b < count.toInt(); b += maxBlocks) {
            QJsonObject piece = command;
            piece.insert(proto::str(SP_KEY_BLOCK), block.toInt() + b);
            piece.insert(proto::str(SP_KEY_COUNT), qMin(maxBlocks, count.toInt() - b));
            split->pending.append(piece);
        }
        split->kind = Split::MfcRead;
        split->total = int(split->pending.size());
        return true;
    }
    const bool mfcWrite = cmd == proto::str(SP_CMD_MFC_WRITE);
    if ((mfcWrite || cmd == proto::str(SP_CMD_NTAG_WRITE)) && lineSize(command) > maxLine) {
        split->pending = mfcWrite ? splitWrite(command, maxLine, 16, proto::str(SP_KEY_BLOCK),
                                               MfcMaxBlocks * 16)
                                  : splitWrite(command, maxLine, 4, proto::str(SP_KEY_PAGE),
                                               NtagMaxBytes);
        // Last page first: older firmware refuses before writing
        if (!mfcWrite && split->pending.size() > 1)
            split->pending.prepend(split->pending.takeLast());
        if (split->pending.isEmpty()) {
            *error = tr("The command is too long for this reader (%1 of %2 characters).")
                         .arg(lineSize(command))
                         .arg(maxLine);
            return false;
        }
        split->kind = Split::Write;
        split->total = int(split->pending.size());
        return true;
    }
    return false;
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
        emit logMessage(tr("Reader sent an unknown line: %1").arg(text));
        if (!doc.isObject())
            return;
    }
    QJsonObject message = doc.object();
    QString status = message.value(proto::str(SP_KEY_STATUS)).toString();
    if (status == proto::str(SP_ST_EVENT)) {
        // During a split the progress comes from the split
        if (m_split.kind == Split::None)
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
    const bool split = reply && m_split.kind != Split::None;
    if (status == proto::str(SP_ST_ERROR) && !split
        && !(reply && m_actionQuietErrors.contains(errorCode(message))))
        emit logMessage(tr("Reader error: %1")
                            .arg(message.value(proto::str(SP_KEY_ERROR)).toString()));
    emit messageReceived(message);
    if (split) {
        onSplitReply(message);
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

void ReaderConnection::onReaderIdentified(const QJsonObject &message)
{
    m_info = ReaderInfo::fromMessage(message);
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
    const QString uid = found.value(proto::str(SP_KEY_UID)).toString();
    //: %1 = UID on the reader, %2 = expected UID
    QJsonObject other = errorReply(SP_ERR_TAG_MISMATCH,
                                   tr("Tag %1 is on the reader instead of tag %2.")
                                       .arg(uid, m_expectedUid));
    for (const char *key : {SP_KEY_CMD, SP_KEY_ID, SP_KEY_UID, SP_KEY_TYPE})
        other.insert(proto::str(key), found.value(proto::str(key)));
    return other;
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

QJsonObject ReaderConnection::findRequest(QLatin1StringView cmd) const
{
    const int left = int(m_split.findMs - m_split.findTime.elapsed());
    const int turn = cmd == proto::str(SP_CMD_SELECT) ? SelectTurnMs : InventoryTurnMs;
    return {{proto::str(SP_KEY_CMD), cmd},
            {proto::str(SP_KEY_TIMEOUT), qBound(MinTagWaitMs, left, turn)}};
}

bool ReaderConnection::findTag(QJsonObject *message)
{
    Split &s = m_split;
    const bool ok = message->value(proto::str(SP_KEY_STATUS)).toString() == proto::str(SP_ST_OK);
    const QString code = errorCode(*message);
    const bool none = !ok && code == proto::str(SP_ERR_NO_TAG);
    if (m_sentCommand == proto::str(SP_CMD_SELECT)) {
        if (!none)
            return true;
        sendRequest(findRequest(proto::str(SP_CMD_I15_INV)), s.timeoutMs);
        return false;
    }
    if (m_sentCommand == proto::str(SP_CMD_I15_INV)) {
        const QJsonArray tags = message->value(proto::str(SP_KEY_TAGS)).toArray();
        if ((none || (ok && tags.isEmpty())) && s.findTime.elapsed() < s.findMs) {
            sendRequest(findRequest(proto::str(SP_CMD_SELECT)), s.timeoutMs);
            return false;
        }
        if (!ok)
            return true;
        if (tags.isEmpty()) {
            *message = errorReply(SP_ERR_NO_TAG, tr("No tag on the reader."));
            return true;
        }
        QJsonObject tag = tags.first().toObject();
        for (const QJsonValue &v : tags) {
            if (!v[proto::str(SP_KEY_UID)].toString().compare(m_expectedUid, Qt::CaseInsensitive))
                tag = v.toObject();
        }
        const QString uid = tag.value(proto::str(SP_KEY_UID)).toString();
        if (!m_expectedUid.isEmpty() && uid.compare(m_expectedUid, Qt::CaseInsensitive)) {
            *message = otherTag(tag);
            return true;
        }
        m_expectedUid.clear();
        if (tags.size() > 1)
            //: %1 = number of tags, %2 = UID
            emit logMessage(tr("%1 NFC-V tags are on the reader; using %2.").arg(tags.size()).arg(uid));
        s.nfcV = {{proto::str(SP_KEY_STATUS), proto::str(SP_ST_OK)},
                  {proto::str(SP_KEY_UID), uid},
                  {proto::str(SP_KEY_TYPE), proto::TypeIso15693},
                  {proto::str(SP_KEY_DSFID), tag.value(proto::str(SP_KEY_DSFID))}};
        sendRequest(type5::request(uid, QByteArray(1, char(type5::SystemInformation))), s.timeoutMs);
        return false;
    }
    // Optional command: a refusal is an answer
    if (!ok && code != proto::str(SP_ERR_TAG_ERROR) && code != proto::str(SP_ERR_READ_FAILED))
        return true;
    if (ok)
        s.nfcV.insert(proto::KeySystemInfo, message->value(proto::str(SP_KEY_DATA)));
    *message = s.nfcV;
    return true;
}

void ReaderConnection::onSplitReply(QJsonObject message)
{
    Split &s = m_split;
    if (s.findMs > 0 && s.done == 0) {
        if (!findTag(&message))
            return;
        if (s.kind == Split::Find)
            return finishSplit(message);
    }
    const bool ok = message.value(proto::str(SP_KEY_STATUS)).toString() != proto::str(SP_ST_ERROR);
    if (!ok && s.kind == Split::BambuRead && s.done > 0) {
        // Names the sector and the likely reason
        const int b = message.value(proto::str(SP_KEY_BLOCK)).toInt(-1);
        if (errorCode(message) == proto::str(SP_ERR_AUTH_FAILED))
            return finishSplit(errorReply(b == 0 ? "no_data" : SP_ERR_READ_FAILED,
                                          u"Bambu key not accepted at sector %1 (not an original "
                                          "Bambu tag?)"_s.arg(b / 4)));
        if (errorCode(message) == proto::str(SP_ERR_READ_FAILED) && b >= 0)
            return finishSplit(errorReply(SP_ERR_READ_FAILED,
                                          u"Read error at block %1 (sector %2)"_s.arg(b).arg(b / 4)));
    }
    // MIFARE Classic goes on with another key
    const bool nextKey = cmdOf(s.command) == proto::str(SP_CMD_MFC_WRITE)
                         && errorCode(message) == proto::str(SP_ERR_AUTH_FAILED);
    if (!ok && s.kind == Split::Write && s.done > 0 && !nextKey
        && errorCode(message) != proto::str(SP_ERR_VERIFY_FAILED)) {
        // "no_tag" would mean nothing was written
        QJsonObject partly = message;
        partly.insert(proto::str(SP_KEY_CODE), proto::str(SP_ERR_WRITE_FAILED));
        return finishSplit(partly);
    }
    if (!ok)
        return finishSplit(message);
    switch (s.kind) {
    case Split::Write:
        s.bytes += message.value(proto::str(SP_KEY_BYTES)).toInt();
        s.base = message;
        s.base.insert(proto::str(SP_KEY_BYTES), s.bytes);
        break;
    case Split::MfcRead:
    case Split::NtagRead:
        if (s.base.isEmpty())
            s.base = message;
        s.data += QByteArray::fromHex(message.value(proto::str(SP_KEY_DATA)).toString().toLatin1());
        break;
    case Split::BambuRead:
        if (s.done == 0) {
            // UID, then 16 sectors with keys from the UID
            s.base = message;
            s.uid = message.value(proto::str(SP_KEY_UID)).toString();
            const QString type = message.value(proto::str(SP_KEY_TYPE)).toString();
            if (type != u"MIFARE_1K"_s && type != u"MIFARE_4K"_s) {
                QJsonObject e = errorReply(SP_ERR_WRONG_TAG, u"Not a MIFARE Classic tag"_s);
                e.insert(proto::str(SP_KEY_UID), s.uid);
                e.insert(proto::str(SP_KEY_TYPE), type);
                return finishSplit(e);
            }
            const QList<QByteArray> keys = BambuDump::deriveKeysA(QByteArray::fromHex(s.uid.toLatin1()));
            if (keys.size() != 16)
                return finishSplit(errorReply(SP_ERR_INTERNAL, u"No UID for the Bambu keys"_s));
            for (int sector = 0; sector < 16; ++sector) {
                s.pending.append({{proto::str(SP_KEY_CMD), proto::str(SP_CMD_MFC_READ)},
                                  {proto::str(SP_KEY_BLOCK), sector * 4},
                                  {proto::str(SP_KEY_COUNT), 4},
                                  {proto::str(SP_KEY_KEY), hex(keys.at(sector))},
                                  {proto::str(SP_KEY_UID), s.uid}});
            }
        } else {
            const QByteArray data = QByteArray::fromHex(
                message.value(proto::str(SP_KEY_DATA)).toString().toLatin1());
            for (int i = 0; i + 16 <= data.size(); i += 16)
                s.blocks.append(hex(data.mid(i, 16)));
        }
        break;
    case Split::None:
    case Split::Find:
        break;
    }
    ++s.done;
    if (s.kind == Split::NtagRead && s.done == 1) {
        // Remaining user memory from the page count
        const int userPages = s.base.value(proto::str(SP_KEY_PAGES)).toInt() - 9;
        const int maxPages = qMax(1, m_info.maxData() / 4);
        for (int page = 4 + int(s.data.size() / 4); page < 4 + userPages; page += maxPages) {
            QJsonObject piece = s.command;
            piece.insert(proto::str(SP_KEY_PAGE), page);
            piece.insert(proto::str(SP_KEY_COUNT), qMin(maxPages, 4 + userPages - page));
            s.pending.append(piece);
        }
        s.total = 1 + int(s.pending.size());
    }
    if (s.total > 1) {
        emit readerEvent({{proto::str(SP_KEY_STATUS), proto::str(SP_ST_EVENT)},
                          {proto::str(SP_KEY_EVENT), proto::str(SP_EV_PROGRESS)},
                          {proto::str(SP_KEY_DONE), s.done},
                          {proto::str(SP_KEY_TOTAL), s.total}});
    }
    if (!s.pending.isEmpty()) {
        sendRequest(s.pending.takeFirst(), s.timeoutMs);
        return;
    }
    QJsonObject result = s.base;
    if (s.kind == Split::MfcRead || s.kind == Split::NtagRead) {
        result.insert(proto::str(SP_KEY_DATA), hex(s.data));
        if (s.kind == Split::MfcRead)
            result.insert(proto::str(SP_KEY_BLOCK), s.command.value(proto::str(SP_KEY_BLOCK)));
        else
            result.remove(proto::str(SP_KEY_PAGE));
    } else if (s.kind == Split::BambuRead) {
        result.insert(proto::KeyBlocks, s.blocks); // select reply and blocks
    }
    finishSplit(result);
}

void ReaderConnection::finishSplit(QJsonObject response)
{
    const QString id = m_actionId;
    response.insert(proto::str(SP_KEY_CMD), m_split.cmd);
    response.remove(proto::str(SP_KEY_ID));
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
    m_split = Split();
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

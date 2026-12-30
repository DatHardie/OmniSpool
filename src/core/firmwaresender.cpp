#include "firmwaresender.h"

#include "protocol.h"
#include "readerconnection.h"
#include "readerinfo.h"

#include <OscOnline.h>

#include <QCryptographicHash>
#include <QtEndian>

#include <utility>

using namespace Qt::StringLiterals;

namespace {
const auto ActionId = "firmware_send"_L1;
constexpr int FastBaud = 921600; // as esptool here
constexpr int MaxTries = 4;
constexpr int BlockTimeoutMs = 5000;
constexpr int EndTimeoutMs = 20000; // the reader checks all of it
constexpr qsizetype Envelope = 140; // of a line with data

QString md5(const QByteArray &data)
{
    return QString::fromLatin1(QCryptographicHash::hash(data, QCryptographicHash::Md5).toHex());
}

// App image with its own hash (esp_app_format.h)
QByteArray appPart(const QByteArray &app)
{
    constexpr qsizetype Header = 24, Hash = 32;
    if (app.size() < Header || uchar(app[0]) != 0xE9 || app[23] != 1)
        return {};
    qsizetype end = Header;
    for (int i = 0; i < app[1]; ++i) {
        if (end + 8 > app.size())
            return {};
        end += 8 + qsizetype(qFromLittleEndian<quint32>(app.constData() + end + 4));
    }
    end = (end / 16 + 1) * 16; // checksum in the last byte
    if (end + Hash > app.size()
        || QCryptographicHash::hash(app.first(end), QCryptographicHash::Sha256) != app.sliced(end, Hash))
        return {};
    return app.first(end + Hash);
}
}

FirmwareSender::FirmwareSender(ReaderConnection *connection, QObject *parent)
    : QObject(parent)
    , m_connection(connection)
{
    m_wait.setSingleShot(true);
    connect(&m_wait, &QTimer::timeout, this, [this] {
        m_tries = 0;
        send(Step::Start);
    });
    connect(m_connection, &ReaderConnection::actionFinished, this,
            [this](const QString &id, const QJsonObject &reply) {
                if (id == ActionId && isRunning())
                    onReply(reply);
            });
    connect(m_connection, &ReaderConnection::timedOut, this, [this](const QString &id) {
        if (id == ActionId && isRunning())
            onNoReply();
    });
    connect(m_connection, &ReaderConnection::connectionChanged, this, [this](bool open) {
        if (open || !isRunning())
            return;
        // Over Wi-Fi the restart can overtake the reply
        m_unsure = m_step == Step::Data && m_offset + m_block >= m_firmware.size();
        finish(m_unsure, m_unsure ? QString() : ReaderConnection::lostText());
    });
    // Restarted in between: the old firmware runs
    connect(m_connection, &ReaderConnection::readerReady, this, [this] {
        if (isRunning())
            finish(false, ReaderConnection::restartedText());
    });
}

bool FirmwareSender::canSend(const ReaderInfo &info)
{
    return info.supports(proto::str(SP_CMD_FW_UPDATE));
}

QByteArray FirmwareSender::updatePart(const QString &mcuId, const QByteArray &image, QString *error)
{
    constexpr qsizetype Table = 0x8000, Entry = 32;
    QByteArray part;
    if (mcuId.startsWith("esp8266"_L1)) {
        if (image.size() > 8 && uchar(image[0]) == 0xE9)
            part = image; // boot loader included, as its updater wants it
    } else if (image.size() > Table + Entry) {
        // First app partition (gen_esp32part.py): type 0
        for (qsizetype at = Table; at + Entry <= image.size() && image.sliced(at, 2) == "\xAA\x50"; at += Entry) {
            if (image[at + 2] != 0)
                continue;
            part = appPart(image.mid(qsizetype(qFromLittleEndian<quint32>(image.constData() + at + 4))));
            break;
        }
    }
    if (part.isEmpty() && error)
        *error = tr("The file is not a complete firmware image.");
    return part;
}

QString FirmwareSender::overUsbText()
{
    return tr("Flash it over USB instead.");
}

QString FirmwareSender::loadError(const QJsonObject &reply)
{
    const QString text = ReaderConnection::errorText(reply);
    const QString said = reply.value(proto::str(SP_KEY_ERROR)).toString();
    for (const osc::Online room : {osc::Online::TooLarge, osc::Online::NoRoom}) {
        if (said == QLatin1StringView(osc::onlineText(room).source()))
            return text + u' ' + overUsbText();
    }
    return text;
}

bool FirmwareSender::start(const QByteArray &firmware)
{
    if (isRunning() || firmware.isEmpty() || !m_connection->isOpen() || m_connection->isBusy())
        return false;
    m_firmware = firmware;
    m_fast = true;
    m_cancelled = m_unsure = m_noRoom = false;
    m_tries = 0;
    m_error.clear();
    send(Step::Start);
    return true;
}

void FirmwareSender::cancel()
{
    if (!isRunning())
        return;
    m_cancelled = true;
    if (m_step == Step::Wait)
        finish(false, tr("Cancelled."));
    // else with the next reply
}

void FirmwareSender::send(Step step)
{
    m_step = step;
    QJsonObject command{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_FW_UPDATE)}};
    int timeout = BlockTimeoutMs;
    if (step == Step::Start) {
        m_offset = 0;
        command.insert(proto::str(SP_KEY_SIZE), m_firmware.size());
        command.insert(proto::str(SP_KEY_MD5), md5(m_firmware));
        if (m_fast)
            command.insert(proto::str(SP_KEY_BAUD), FastBaud);
    } else if (step == Step::Data) {
        const QByteArray block = m_firmware.sliced(m_offset, qMin(m_block, m_firmware.size() - m_offset));
        command.insert(proto::str(SP_KEY_OFFSET), m_offset);
        command.insert(proto::str(SP_KEY_DATA), QString::fromLatin1(block.toHex()));
        command.insert(proto::str(SP_KEY_MD5), md5(block));
        if (m_offset + block.size() == m_firmware.size())
            timeout = EndTimeoutMs;
    } else {
        command.insert(proto::str(SP_KEY_SIZE), 0);
    }
    const QStringList quiet{proto::str(SP_ERR_INVALID_JSON),     proto::str(SP_ERR_LINE_TOO_LONG),
                            proto::str(SP_ERR_INVALID_ARGUMENT), proto::str(SP_ERR_MISSING_ARGUMENT),
                            proto::str(SP_ERR_NO_STORAGE),       proto::str(SP_ERR_WRITE_FAILED),
                            proto::str(SP_ERR_VERIFY_FAILED),    proto::str(SP_ERR_UNKNOWN_COMMAND),
                            proto::str(SP_ERR_NOT_SUPPORTED),
                            proto::str(osc::code::NoAnswer)}; // tried again
    if (!m_connection->startAction(ActionId, tr("Flash firmware"), command, timeout, quiet) && isRunning())
        finish(false, m_error.isEmpty() ? tr("The reader does not take the firmware.") : m_error);
}

// A garbled line, or its reply
void FirmwareSender::sendAgain(const QString &error)
{
    if (m_error.isEmpty())
        m_error = error;
    if (++m_tries < MaxTries)
        send(m_step);
    else
        stop(m_error);
}

void FirmwareSender::onReply(const QJsonObject &reply)
{
    if (m_step == Step::Stop) {
        finish(false, m_error);
        return;
    }
    // All arrived: the reader restarts with it
    if (m_cancelled && reply.value(proto::str(SP_KEY_OFFSET)).toInteger(-1) != m_firmware.size()) {
        stop(tr("Cancelled."));
        return;
    }
    if (const QString code = ReaderConnection::errorCode(reply); !code.isEmpty()) {
        const QString text = ReaderConnection::shownError(reply);
        const QStringList garbled{proto::str(SP_ERR_INVALID_JSON), proto::str(SP_ERR_LINE_TOO_LONG),
                                  proto::str(SP_ERR_INVALID_ARGUMENT), proto::str(SP_ERR_MISSING_ARGUMENT)};
        // All others end the update; usual speed again
        m_noRoom = code == proto::str(SP_ERR_NO_STORAGE);
        if (garbled.contains(code))
            sendAgain(text);
        else
            finish(false, m_noRoom ? tr("The board has no room for a second firmware.") : text);
        return;
    }
    if (m_step == Step::Start) {
        const int maxLine = reply.value(proto::str(SP_KEY_MAXLINE)).toInt();
        m_block = (maxLine - Envelope) / 2;
        if (m_block <= 0) {
            finish(false, tr("The reader does not take the firmware."));
            return;
        }
        m_connection->setLineLimit(maxLine);
        m_fast = reply.contains(proto::str(SP_KEY_BAUD));
        if (m_fast)
            m_connection->setBaudRate(reply.value(proto::str(SP_KEY_BAUD)).toInt());
    }
    const qsizetype next = reply.value(proto::str(SP_KEY_OFFSET)).toInteger(-1);
    if (next < 0 || next > m_firmware.size() || (m_step == Step::Data && next == m_offset)) {
        sendAgain(tr("The reader does not take the firmware."));
        return;
    }
    m_tries = 0;
    m_error.clear();
    m_offset = next;
    emit progress(int(m_offset * 100 / m_firmware.size()));
    if (m_offset == m_firmware.size())
        finish(true, {});
    else if (isRunning())
        send(Step::Data);
}

void FirmwareSender::onNoReply()
{
    const QString error = ReaderConnection::noAnswerText();
    if (m_step == Step::Stop) {
        finish(false, m_error);
        return;
    }
    if (m_cancelled) {
        stop(tr("Cancelled."));
        return;
    }
    // Nothing arrives at higher speed: again without
    if (m_step == Step::Data && m_offset == 0 && m_fast) {
        m_fast = false;
        m_connection->setBaudRate(0);
        m_step = Step::Wait;
        m_wait.start(m_giveUpMs);
        return;
    }
    sendAgain(error);
}

void FirmwareSender::stop(const QString &error)
{
    m_error = error;
    send(Step::Stop);
}

void FirmwareSender::finish(bool ok, const QString &error)
{
    m_step = Step::Idle;
    m_wait.stop();
    m_firmware.clear();
    m_connection->setLineLimit(0);
    m_connection->setBaudRate(0);
    emit finished(ok, error);
}

#include "databasesender.h"

#include "corebridge.h"
#include "databaseupdate.h"
#include "datafiles.h"
#include "protocol.h"
#include "readeraction.h"
#include "readerconnection.h"

#include <QCryptographicHash>
#include <QJsonArray>

#include <algorithm>
#include <utility>

using namespace Qt::StringLiterals;
namespace originals = osc::originals;

namespace {
constexpr int MaxTries = 4;
constexpr int BlockTimeoutMs = 3000; // the display gives up after 10 s
constexpr int StartTimeoutMs = 20000; // it may still load the file before
constexpr int EndTimeoutMs = 60000;   // it unpacks and checks the file
constexpr qsizetype Envelope = 140;   // of a line with data
constexpr qsizetype MaxBlock = 2048;
}

DatabaseSender::DatabaseSender(ReaderConnection *connection, QObject *parent)
    : DatabaseTransfer(parent)
    , m_connection(connection)
    , m_update(new DatabaseUpdate(this))
    , m_action(new ReaderAction(connection, u"databases"_s, this))
{
    connect(m_action, &ReaderAction::finished, this, [this](const QJsonObject &reply) {
        if (!isRunning())
            return;
        if (reply.isEmpty())
            onNoReply();
        else
            onReply(reply);
    });
    connect(connection, &ReaderConnection::readerReady, this, [this] {
        if (!isRunning())
            return;
        fail(proto::str(osc::code::NoAnswer), ReaderConnection::restartedText());
        finish();
    });
    connect(connection, &ReaderConnection::connectionChanged, this, [this](bool open) {
        if (open || m_step != Step::Load)
            return; // else m_action tells it
        fail(proto::str(osc::code::NoAnswer), ReaderConnection::lostText(), true);
        finish();
    });
    connect(m_update, &DatabaseTransfer::progress, this, &DatabaseTransfer::progress);
    connect(m_update, &DatabaseTransfer::loaded, this, &DatabaseTransfer::loaded);
    connect(m_update, &DatabaseTransfer::finished, this, &DatabaseSender::onLoaded);
}

bool DatabaseSender::isSupported(const ReaderInfo &info)
{
    return info.isSupported() && info.supports(proto::str(SP_CMD_DATA_SAVE));
}

QString DatabaseSender::notSupportedMessage()
{
    return tr("Connect a display with current firmware first.");
}

bool DatabaseSender::start(const QList<Kind> &kinds, QString *error, bool onlyUsed)
{
    if (const QString reason = m_connection->blockedMessage(true); !reason.isEmpty()) {
        *error = reason;
        return false;
    }
    if (!isSupported(m_connection->readerInfo())) {
        *error = notSupportedMessage();
        return false;
    }
    m_dates.clear();
    for (const Kind kind : kinds)
        m_dates.insert(kind, {});
    m_files.clear();
    m_sent = m_all = 0;
    m_tries = 0;
    m_again = m_cancelled = false;
    m_onlyUsed = onlyUsed;
    m_error.clear();
    m_process = m_connection->processes()->begin(tr("Send databases"));
    begin();
    send(Step::Dates);
    return true;
}

void DatabaseSender::cancel()
{
    m_cancelled = isRunning(); // with the next reply
    m_update->cancel();
}

QString DatabaseSender::progressText() const
{
    return m_update->isRunning() ? m_update->progressText() : DatabaseTransfer::progressText();
}

void DatabaseSender::send(Step step)
{
    m_step = step;
    QJsonObject command{{proto::str(SP_KEY_CMD), proto::str(step == Step::Dates ? SP_CMD_DATA_GET : SP_CMD_DATA_SAVE)}};
    int timeout = BlockTimeoutMs;
    if (step == Step::Dates || step == Step::Start)
        timeout = StartTimeoutMs;
    if (step == Step::Start) {
        const File &file = m_files.first();
        m_offset = 0;
        command.insert(proto::str(SP_KEY_NAME), file.name);
        command.insert(proto::str(SP_KEY_SIZE), file.size);
        command.insert(proto::str(SP_KEY_PACKED), file.packed.size());
        command.insert(proto::str(SP_KEY_SHA256), file.sha256);
    } else if (step == Step::Data) {
        const QByteArray &packed = m_files.first().packed;
        const QByteArray block = packed.mid(m_offset, m_block);
        command.insert(proto::str(SP_KEY_OFFSET), m_offset);
        command.insert(proto::str(SP_KEY_DATA), QString::fromLatin1(block.toHex()));
        if (m_offset + block.size() == packed.size())
            timeout = EndTimeoutMs;
    } else if (step == Step::Stop) {
        command.insert(proto::str(SP_KEY_PACKED), 0);
    }
    const QStringList quiet{proto::str(SP_ERR_INVALID_JSON),     proto::str(SP_ERR_LINE_TOO_LONG),
                            proto::str(SP_ERR_INVALID_ARGUMENT), proto::str(SP_ERR_MISSING_ARGUMENT),
                            proto::str(SP_ERR_NO_STORAGE),       proto::str(SP_ERR_WRITE_FAILED),
                            proto::str(SP_ERR_VERIFY_FAILED),    proto::str(SP_ERR_BUSY),
                            proto::str(osc::code::NoAnswer)}; // tried again
    if (m_action->start(tr("Send databases"), command, m_timeoutMs ? m_timeoutMs : timeout, quiet) || !isRunning())
        return;
    if (m_connection->isOpen())
        fail(proto::str(SP_ERR_BUSY), corebridge::toQString(osc::notAcceptedText()), true);
    else
        fail(proto::str(osc::code::NoAnswer), ReaderConnection::lostText(), true);
    finish();
}

void DatabaseSender::onLoaded()
{
    if (m_step != Step::Load)
        return; // given up
    if (m_cancelled)
        return stop(proto::str(SP_ERR_CANCELLED), {});
    beginPart(tr("Sending"));
    if (!isRunning())
        return;
    if (!collect())
        return stop(proto::str(osc::code::Failed), tr("The data on this computer could not be read."));
    nextFile();
}

bool DatabaseSender::collect()
{
    for (auto it = m_dates.cbegin(); it != m_dates.cend(); ++it) {
        const QList<datafiles::Set> sets = datafiles::sets(it.key());
        if (sets.isEmpty() || sets.first().date <= it.value())
            continue;
        const datafiles::Set &set = sets.first();
        const auto read = [&set](const std::string &name, std::size_t at, std::size_t size, osc::Bytes *out) {
            return datafiles::readPart(set.folder, name, at, size, out);
        };
        originals::Index index(it.key(), read);
        if (!index.open())
            return false;
        const std::pair<std::string, std::size_t> files[] = {
            {originals::dataName(it.key()), index.head().used},
            {originals::indexName(it.key()), index.head().sumAt() + std::tuple_size<osc::Sha1::Sum>::value}};
        for (const auto &[name, size] : files) {
            osc::Bytes content;
            if (!read(name, 0, size, &content))
                return false;
            const QByteArray data = corebridge::toQByteArray(content);
            // Qt puts the size before the stream
            const QByteArray packed = qCompress(data).sliced(4);
            const bool isFirst = m_files.isEmpty() || m_files.last().kind != it.key();
            m_files.append({it.key(), set.date, corebridge::fromStd(name), data.size(),
                            QString::fromLatin1(QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex()), packed, !isFirst});
            m_all += packed.size();
        }
    }
    return true;
}

// A garbled line, or its reply
void DatabaseSender::sendAgain(const QString &error)
{
    if (m_error.isEmpty())
        m_error = error.isEmpty() ? corebridge::toQString(osc::notAcceptedText()) : error;
    if (++m_tries < MaxTries)
        send(m_step);
    else
        stop(proto::str(osc::code::Failed), m_error);
}

void DatabaseSender::onReply(const QJsonObject &reply)
{
    if (m_step == Step::Stop)
        return finish();
    if (const QString code = ReaderConnection::errorCode(reply); !code.isEmpty())
        return onError(reply, code);
    const qsizetype next = reply.value(proto::str(SP_KEY_OFFSET)).toInteger(-1);
    const bool whole = m_step == Step::Data && next == m_files.first().packed.size();
    if (isStopping() && !whole)
        return stop(proto::str(SP_ERR_CANCELLED), {});
    if (m_step == Step::Dates) {
        for (auto it = m_dates.begin(); it != m_dates.end(); ++it)
            it.value() = reply.value(QLatin1StringView(osc::database::name(it.key()))).toString();
        const QJsonArray unused = m_onlyUsed ? reply.value(proto::str(SP_KEY_UNUSED)).toArray() : QJsonArray();
        m_dates.removeIf([&unused](const auto &date) { return unused.contains(QLatin1StringView(osc::database::name(date.key()))); });
        m_step = Step::Load;
        if (QString error; !m_update->start(m_dates, &error))
            stop(proto::str(SP_ERR_BUSY), error);
        return;
    }
    if (m_step == Step::Start) {
        const int maxLine = reply.value(proto::str(SP_KEY_MAXLINE)).toInt();
        m_block = qMin((maxLine - Envelope) / 2, MaxBlock);
        if (m_block <= 0)
            return stop(proto::str(osc::code::Failed), corebridge::toQString(osc::notAcceptedText()));
        m_connection->setLineLimit(maxLine);
    }
    if (next < 0 || next > m_files.first().packed.size() || (m_step == Step::Data && next == m_offset))
        return sendAgain(corebridge::toQString(osc::notAcceptedText()));
    m_tries = 0;
    m_error.clear();
    m_offset = next;
    setProgress(m_sent + m_offset, m_all);
    if (!isRunning())
        return; // ended by who heard it
    m_connection->processes()->progress(m_process, int(m_sent + m_offset), int(m_all));
    if (!whole)
        return send(Step::Data);
    const File sent = m_files.takeFirst();
    m_sent += sent.packed.size();
    if (m_files.isEmpty() || m_files.first().kind != sent.kind) {
        m_result.changed << sent.kind;
        m_dates[sent.kind] = sent.date;
    }
    m_again = false;
    if (isStopping()) {
        failCancelled();
        return finish();
    }
    nextFile();
}

void DatabaseSender::nextFile()
{
    if (!m_files.isEmpty())
        return send(Step::Start);
    // Without the newest ones: older ones may do
    for (const DatabaseUpdate::Failure &failure : m_update->failures()) {
        const bool isSent = std::all_of(failure.kinds.begin(), failure.kinds.end(),
                                        [this](Kind kind) { return m_result.changed.contains(kind); });
        if (isSent)
            emit logMessage(failure.message);
        else
            fail(failure.code, failure.message);
    }
    finish();
}

void DatabaseSender::onError(const QJsonObject &reply, const QString &code)
{
    const QStringList garbled{proto::str(SP_ERR_INVALID_JSON), proto::str(SP_ERR_LINE_TOO_LONG),
                              proto::str(SP_ERR_INVALID_ARGUMENT), proto::str(SP_ERR_MISSING_ARGUMENT)};
    if (isStopping())
        return stop(proto::str(SP_ERR_CANCELLED), {});
    if (garbled.contains(code))
        return sendAgain(ReaderConnection::shownError(reply));
    // All others end the transfer
    QString text = ReaderConnection::errorText(reply);
    if (code == proto::str(SP_ERR_NO_STORAGE))
        text = tr("The display has no usable microSD card.");
    else if (code == proto::str(SP_ERR_WRITE_FAILED))
        text = tr("The microSD card of the display is full or cannot be written.");
    else if (code == proto::str(SP_ERR_VERIFY_FAILED))
        text = tr("The data arrived damaged. Try again.");
    fail(code, text);
    finish();
}

void DatabaseSender::onNoReply()
{
    if (!m_connection->isOpen() || !m_connection->readerInfo().isValid()) {
        fail(proto::str(osc::code::NoAnswer), ReaderConnection::lostText(), true);
        return finish();
    }
    if (m_step == Step::Stop)
        return finish();
    if (isStopping())
        return stop(proto::str(SP_ERR_CANCELLED), {});
    // Saved or not: unknown, so once more
    if (m_step == Step::Data && m_offset + m_block >= m_files.first().packed.size() && !m_again) {
        m_again = true;
        return send(Step::Start);
    }
    sendAgain(ReaderConnection::noAnswerText());
}

void DatabaseSender::stop(const QString &code, const QString &message)
{
    if (code == proto::str(SP_ERR_CANCELLED))
        failCancelled();
    else
        fail(code, message);
    if (m_step == Step::Dates || m_step == Step::Load)
        finish(); // nothing was started
    else
        send(Step::Stop);
}

void DatabaseSender::finish()
{
    m_step = Step::Idle;
    m_update->cancel();
    m_files.clear();
    m_connection->setLineLimit(0);
    m_connection->processes()->end(m_process);
    end();
}

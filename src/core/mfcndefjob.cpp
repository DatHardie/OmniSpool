#include "mfcndefjob.h"

#include "corebridge.h"
#include "readerconnection.h"

#include <QTimer>

namespace {

const QString ActionId = QStringLiteral("mfcndef");

osc::mfcndef::Request toCore(const MfcNdefJob::Request &request)
{
    osc::mfcndef::Request out;
    out.kind = request.kind;
    out.uid = corebridge::toStd(request.uid);
    out.tagBlocks = request.tagBlocks;
    out.message = corebridge::toBytes(request.message);
    out.protection = request.protection;
    out.keepProtection = request.keepProtection;
    out.newKeyB = corebridge::toBytes(request.newKeyB);
    for (const QByteArray &key : request.keyBCandidates)
        out.keyBCandidates.push_back(corebridge::toBytes(key));
    return out;
}

} // namespace

MfcNdefJob::MfcNdefJob(ReaderConnection *connection, QObject *parent)
    : QObject(parent)
    , m_connection(connection)
{
    connect(m_connection, &ReaderConnection::actionFinished, this, &MfcNdefJob::onActionFinished);
    connect(m_connection, &ReaderConnection::busyChanged, this, &MfcNdefJob::onBusyChanged);
}

bool MfcNdefJob::start(const Request &request, QString *error)
{
    return start(toCore(request), error);
}

bool MfcNdefJob::start(const osc::mfcndef::Request &request, QString *error)
{
    if (isRunning()) {
        *error = tr("Another MIFARE Classic action is still running.");
        return false;
    }
    m_kind = request.kind;
    const osc::JobNext first = m_job.start(request);
    if (first.kind == osc::JobNext::Kind::Failed) {
        *error = corebridge::toQString(first.error);
        return false;
    }
    m_running = true;
    m_process = m_connection->processes()->begin(description());
    if (!send(first)) {
        m_running = false;
        m_connection->processes()->end(m_process);
        *error = corebridge::toQString(m_job.notSent().error);
        return false;
    }
    return true;
}

QString MfcNdefJob::description() const
{
    switch (m_kind) {
    case Kind::Read:
        return tr("Read MIFARE Classic tag");
    case Kind::Write:
        return tr("Write MIFARE Classic tag");
    case Kind::Protect:
        return tr("Change MIFARE Classic protection");
    }
    return {};
}

bool MfcNdefJob::send(const osc::JobNext &next)
{
    ++m_step;
    m_answered = false;
    m_connection->processes()->setStep(m_process, corebridge::toQString(next.step));
    return m_connection->startAction(ActionId, description(), corebridge::toQJsonObject(next.command),
                                     next.timeoutMs, corebridge::toQStringList(next.quiet));
}

void MfcNdefJob::proceed(const osc::JobNext &next)
{
    for (const osc::Text &text : next.log)
        emit logMessage(corebridge::toQString(text));
    if (next.kind == osc::JobNext::Kind::Send) {
        if (!send(next))
            proceed(m_job.notSent());
        return;
    }
    m_running = false;
    m_connection->processes()->end(m_process);
    emit finished(next.kind == osc::JobNext::Kind::Finished, corebridge::orNull(next.error),
                  corebridge::toQByteArray(outcome().message));
}

void MfcNdefJob::onBusyChanged(bool busy)
{
    if (busy || !m_running)
        return;
    // Timeout or close: no reply follows
    const int step = m_step;
    QTimer::singleShot(0, this, [this, step] {
        if (m_running && m_step == step && !m_answered)
            proceed(m_job.noAnswer());
    });
}

void MfcNdefJob::onActionFinished(const QString &actionId, const QJsonObject &response)
{
    if (actionId != ActionId || !m_running)
        return;
    m_answered = true;
    proceed(m_job.reply(corebridge::toReply(response)));
}

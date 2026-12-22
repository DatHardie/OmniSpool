#include "mfcresetjob.h"

#include "corebridge.h"
#include "readerconnection.h"

#include <QTimer>

namespace {

const QString ActionId = QStringLiteral("mfcreset");

std::vector<std::vector<osc::Bytes>> toCore(const QList<QList<QByteArray>> &keys)
{
    std::vector<std::vector<osc::Bytes>> out;
    for (const QList<QByteArray> &list : keys) {
        out.emplace_back();
        for (const QByteArray &key : list)
            out.back().push_back(corebridge::toBytes(key));
    }
    return out;
}

} // namespace

MfcResetJob::MfcResetJob(ReaderConnection *connection, QObject *parent)
    : QObject(parent)
    , m_connection(connection)
{
    connect(m_connection, &ReaderConnection::actionFinished, this, &MfcResetJob::onActionFinished);
    connect(m_connection, &ReaderConnection::busyChanged, this, &MfcResetJob::onBusyChanged);
}

bool MfcResetJob::start(const Request &request, QString *error)
{
    if (isRunning()) {
        *error = tr("Another MIFARE Classic action is still running.");
        return false;
    }
    const osc::JobNext first = m_job.start({corebridge::toStd(request.uid), request.tagBlocks,
                                            toCore(request.keysA), toCore(request.keysB),
                                            {request.trailers.begin(), request.trailers.end()}});
    if (first.kind == osc::JobNext::Kind::Failed) {
        *error = corebridge::toQString(first.error);
        return false;
    }
    m_running = true;
    m_process = m_connection->processes()->begin(tr("Reset tag"));
    m_connection->processes()->progress(m_process, first.done, first.total);
    if (!send(first)) {
        m_running = false;
        m_connection->processes()->end(m_process);
        *error = corebridge::toQString(m_job.notSent().error);
        return false;
    }
    return true;
}

bool MfcResetJob::send(const osc::JobNext &next)
{
    ++m_step;
    m_answered = false;
    m_connection->processes()->setStep(m_process, corebridge::toQString(next.step));
    return m_connection->startAction(ActionId, tr("Reset MIFARE Classic tag"),
                                     corebridge::toQJsonObject(next.command), next.timeoutMs,
                                     corebridge::toQStringList(next.quiet));
}

void MfcResetJob::proceed(const osc::JobNext &next)
{
    if (next.total > 0) {
        emit progress(next.done, next.total);
        m_connection->processes()->progress(m_process, next.done, next.total);
    }
    if (next.kind == osc::JobNext::Kind::Send) {
        if (!send(next))
            proceed(m_job.notSent());
        return;
    }
    m_running = false;
    m_connection->processes()->end(m_process);
    emit finished(next.kind == osc::JobNext::Kind::Finished, corebridge::orNull(next.error));
}

void MfcResetJob::onBusyChanged(bool busy)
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

void MfcResetJob::onActionFinished(const QString &actionId, const QJsonObject &response)
{
    if (actionId != ActionId || !m_running)
        return;
    m_answered = true;
    proceed(m_job.reply(corebridge::toReply(response)));
}

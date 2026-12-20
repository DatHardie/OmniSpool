#include "commandsequence.h"

#include "corebridge.h"

#include "protocol.h"
#include "readerconnection.h"

#include <QTimer>

namespace {
const QString ActionId = QStringLiteral("sequence");
}

CommandSequence::CommandSequence(ReaderConnection *connection, QObject *parent)
    : QObject(parent)
    , m_connection(connection)
{
    connect(m_connection, &ReaderConnection::actionFinished, this,
            &CommandSequence::onActionFinished);
    connect(m_connection, &ReaderConnection::busyChanged, this, &CommandSequence::onBusyChanged);
}

bool CommandSequence::start(const QString &description, const QList<Step> &steps)
{
    if (isRunning() || steps.isEmpty())
        return false;
    m_description = description;
    m_steps = steps;
    m_index = 0;
    m_process = m_connection->processes()->begin(description);
    m_connection->processes()->progress(m_process, 0, int(steps.size()));
    m_connection->processes()->setStep(m_process, steps.first().text);
    if (!m_connection->startAction(ActionId, m_description, m_steps.first().command,
                                   m_steps.first().timeoutMs)) {
        m_connection->processes()->end(m_process);
        m_index = -1;
        return false;
    }
    ++m_sent;
    m_answered = false;
    return true;
}

void CommandSequence::sendCurrent()
{
    const Step &step = m_steps.at(m_index);
    ++m_sent;
    m_answered = false;
    m_connection->processes()->setStep(m_process, step.text);
    if (!m_connection->startAction(ActionId, m_description, step.command, step.timeoutMs))
        finish(false, tr("The reader did not accept the command."));
}

void CommandSequence::onBusyChanged(bool busy)
{
    if (busy || !isRunning())
        return;
    // Timeout or close: no reply follows
    const int sent = m_sent;
    QTimer::singleShot(0, this, [this, sent] {
        if (isRunning() && m_sent == sent && !m_answered)
            finish(false, tr("The reader did not answer."));
    });
}

void CommandSequence::onActionFinished(const QString &actionId, const QJsonObject &response)
{
    if (actionId != ActionId || !isRunning())
        return;
    m_answered = true;
    const Step &step = m_steps.at(m_index);
    if (response.value(proto::str(SP_KEY_STATUS)).toString() != proto::str(SP_ST_OK)) {
        const QString text = response.value(proto::str(SP_KEY_ERROR)).toString();
        //: %1 = step number, %2 = reader error
        finish(false, tr("Step %1 failed: %2").arg(m_index + 1).arg(text),
               ReaderConnection::errorCode(response));
        return;
    }
    const QString uid = response.value(proto::str(SP_KEY_UID)).toString();
    if (!step.uids.isEmpty() && !step.uids.contains(uid, Qt::CaseInsensitive)) {
        //: %1 = UID on the reader, %2 = expected UID
        const QString text = m_index == 0
                                 ? tr("Tag %1 is on the reader instead of tag %2; nothing written.")
                                 : tr("Tag %1 is on the reader instead of tag %2; stopped.");
        finish(false, text.arg(uid, step.uids.first()), proto::str(SP_ERR_TAG_MISMATCH));
        return;
    }
    const QString data = response.value(proto::str(SP_KEY_DATA)).toString().toUpper();
    if (!step.expect.isEmpty() && data != step.expect) {
        //: %1 = step number, %2 = expected answer, %3 = received answer
        finish(false, tr("Step %1: the tag answered \"%3\" instead of \"%2\".")
                          .arg(m_index + 1)
                          .arg(step.expect, data.isEmpty() ? tr("nothing") : data));
        return;
    }
    ++m_index;
    emit progress(m_index, int(m_steps.size()));
    m_connection->processes()->progress(m_process, m_index, int(m_steps.size()));
    if (m_index >= m_steps.size())
        finish(true, {});
    else
        sendCurrent();
}

void CommandSequence::finish(bool ok, const QString &error, const QString &code)
{
    m_failedStep = ok ? -1 : m_index;
    m_errorCode = code;
    m_index = -1;
    m_connection->processes()->end(m_process);
    emit finished(ok, error);
}

osc::Step toCore(const CommandSequence::Step &step)
{
    return {corebridge::toJsonObject(step.command), corebridge::toStd(step.expect), step.timeoutMs,
            step.text.isEmpty() ? osc::Text() : osc::Text("", "%1").arg(corebridge::toStd(step.text)),
            corebridge::toStrings(step.uids)};
}

CommandSequence::Step fromCore(const osc::Step &step)
{
    return {corebridge::toQJsonObject(step.command), corebridge::orNull(step.expect), step.timeoutMs,
            corebridge::orNull(step.text), corebridge::toQStringList(step.uids)};
}

std::vector<osc::Step> toCore(const QList<CommandSequence::Step> &steps)
{
    std::vector<osc::Step> out;
    for (const CommandSequence::Step &s : steps)
        out.push_back(toCore(s));
    return out;
}

QList<CommandSequence::Step> fromCore(const std::vector<osc::Step> &steps)
{
    QList<CommandSequence::Step> out;
    for (const osc::Step &s : steps)
        out.append(fromCore(s));
    return out;
}

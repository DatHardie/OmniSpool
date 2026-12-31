#include "commandsequence.h"

#include "corebridge.h"

#include "processbar.h"
#include "readerconnection.h"

#include <QTimer>

namespace {
const QString ActionId = QStringLiteral("sequence");
}

CommandSequence::CommandSequence(ReaderConnection *connection, QObject *parent)
    : QObject(parent)
    , m_connection(connection)
    , m_ownBar(new ProcessBar(connection, this))
{
    connect(m_connection, &ReaderConnection::actionFinished, this,
            &CommandSequence::onActionFinished);
    connect(m_connection, &ReaderConnection::busyChanged, this, &CommandSequence::onBusyChanged);
}

bool CommandSequence::start(const QString &description, const QList<Step> &steps, ProcessBar *bar)
{
    if (isRunning() || steps.isEmpty())
        return false;
    m_description = description;
    m_steps = steps;
    m_running = true;
    m_bar = bar ? bar : m_ownBar;
    if (!bar)
        m_ownBar->start(m_connection->processes()->begin(description));
    const osc::JobNext first = m_sequence.start(toCore(steps));
    m_bar->step(first.done, first.total, first.part);
    if (!send(first)) {
        end();
        return false;
    }
    return true;
}

void CommandSequence::end()
{
    m_running = false;
    if (m_bar == m_ownBar)
        m_connection->processes()->end(m_ownBar->token());
}

bool CommandSequence::send(const osc::JobNext &next)
{
    ++m_sent;
    m_answered = false;
    m_connection->processes()->setStep(m_bar->token(), corebridge::toQString(next.step));
    const QJsonObject command = m_sequence.isChecking() ? corebridge::toQJsonObject(next.command)
                                                        : m_steps.at(m_sequence.step()).command;
    return m_connection->startAction(ActionId, m_description, command, next.timeoutMs,
                                     corebridge::toQStringList(next.quiet));
}

void CommandSequence::proceed(const osc::JobNext &next)
{
    m_bar->step(next.done, next.total, next.part);
    if (next.kind == osc::JobNext::Kind::Send) {
        if (!send(next))
            proceed(m_sequence.notSent());
        return;
    }
    m_failedStep = m_sequence.failedStep();
    m_errorCode = corebridge::fromStd(next.code);
    end();
    emit finished(next.kind == osc::JobNext::Kind::Finished, corebridge::toQString(next.error));
}

void CommandSequence::onBusyChanged(bool busy)
{
    if (busy || !isRunning())
        return;
    // Timeout or close: no reply follows
    const int sent = m_sent;
    QTimer::singleShot(0, this, [this, sent] {
        if (isRunning() && m_sent == sent && !m_answered)
            proceed(m_sequence.noAnswer());
    });
}

void CommandSequence::onActionFinished(const QString &actionId, const QJsonObject &response)
{
    if (actionId != ActionId || !isRunning())
        return;
    m_answered = true;
    proceed(m_sequence.reply(corebridge::toReply(response)));
}

osc::Step toCore(const CommandSequence::Step &step)
{
    return {corebridge::toJsonObject(step.command), corebridge::toStd(step.expect), step.timeoutMs,
            step.text.isEmpty() ? osc::Text() : osc::Text("", "%1").arg(corebridge::toStd(step.text)),
            corebridge::toStrings(step.uids), step.back};
}

CommandSequence::Step fromCore(const osc::Step &step)
{
    return {corebridge::toQJsonObject(step.command), corebridge::fromStd(step.expect), step.timeoutMs,
            corebridge::toQString(step.text), corebridge::toQStringList(step.uids), step.back};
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

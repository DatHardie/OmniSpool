#include "writegate.h"

#include "corebridge.h"
#include "readerconnection.h"
#include "taganalyzer.h"
#include "tagreset.h"

WriteGate::WriteGate(ReaderConnection *connection, PasswordStore *passwords, QObject *parent)
    : QObject(parent)
    , m_connection(connection)
    , m_analyzer(new TagAnalyzer(connection, passwords, this))
{
    connect(m_analyzer, &TagAnalyzer::finished, this, &WriteGate::onFinished);
}

bool WriteGate::start(const QString &mode, Check check, std::function<void()> cleared)
{
    if (!m_connection->isOpen()) {
        emit logMessage(tr("Connect to the reader first."));
        return false;
    }
    if (m_connection->isBusy()) {
        emit logMessage(tr("Another action is still running (%1).").arg(m_connection->currentAction()));
        return false;
    }
    if (const QString reason = m_connection->notReadyMessage(); !reason.isEmpty()) {
        emit logMessage(reason);
        return false;
    }
    m_mode = mode;
    m_code.clear();
    m_check = std::move(check);
    m_cleared = std::move(cleared);
    //: %1 = mode, e.g. OpenSpool
    m_analyzer->setProcessName(tr("%1: checking the tag").arg(mode));
    QString error;
    if (!m_analyzer->start(&error)) {
        emit logMessage(error);
        return false;
    }
    emit logMessage(corebridge::toQString(osc::gate::checking(corebridge::toStd(mode))));
    return true;
}

void WriteGate::setMoreKeys(const tagkeys::Keys &keys)
{
    m_analyzer->setMoreKeys(keys);
}

void WriteGate::setTryLimited(bool on)
{
    m_analyzer->setTryLimited(on);
}

void WriteGate::setPassword(const QString &name, PasswordStore::Fetch fetch)
{
    m_analyzer->setPassword(name, std::move(fetch));
}

bool WriteGate::isRunning() const
{
    return m_analyzer->isRunning();
}

const taganalysis::Report &WriteGate::report() const
{
    return m_analyzer->report();
}

bool WriteGate::isCheckedTag(const QString &uid)
{
    if (osc::gate::isCheckedTag(tagid::toCore(m_analyzer->report().identity), corebridge::toStd(uid)))
        return true;
    emit logMessage(corebridge::toQString(osc::gate::tagChanged()));
    return false;
}

void WriteGate::onFinished(bool ok, const QString &error)
{
    const taganalysis::Report &report = m_analyzer->report();
    const std::string mode = corebridge::toStd(m_mode);
    const osc::gate::Verdict verdict =
        ok ? osc::gate::decide(mode, taganalysis::toCore(report), corebridge::toStrings(m_check(report)))
           : osc::gate::failed(mode, corebridge::toStd(error), corebridge::toStd(m_analyzer->errorCode()));
    const QString text = corebridge::toQString(verdict.message);
    m_code = corebridge::orNull(verdict.code);
    emit logMessage(text);
    if (!ok) {
        emit refused(text);
        return;
    }
    if (!verdict.cleared) {
        const tagreset::Plan plan = tagreset::fromCore(verdict.reset);
        emit logMessage(tagreset::brief(report, plan));
        // Reset only where it can work
        emit hint(plan.possible() ? Hint{Hint::Kind::Reset, report.identity.uid}
                                  : Hint{Hint::Kind::Analyse, {}});
        emit refused(text);
        return;
    }
    if (!verdict.warning.isEmpty())
        emit logMessage(corebridge::toQString(verdict.warning));
    m_cleared();
}

QString WriteGate::keepTagHint()
{
    return corebridge::toQString(osc::gate::keepTagHint());
}

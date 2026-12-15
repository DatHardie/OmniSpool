#include "writegate.h"

#include "protocol.h"
#include "readerconnection.h"
#include "taganalyzer.h"
#include "tagidentity.h"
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
    if (!m_connection->readerInfo().isValid()) {
        emit logMessage(ReaderConnection::notIdentifiedMessage());
        return false;
    }
    // No write without a check
    if (!m_connection->readerInfo().supports(proto::str(SP_CMD_SELECT))) {
        emit logMessage(tr("Writing needs reader firmware 12 or newer: OmniSpool checks every tag "
                           "before writing. Please flash the current firmware."));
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
    //: %1 = mode, e.g. OpenSpool
    emit logMessage(tr("%1: checking the tag before writing ... (place the tag on the reader)")
                        .arg(mode));
    return true;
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
    if (!uid.isEmpty() && uid == m_analyzer->report().identity.uid)
        return true;
    emit logMessage(tr("The tag changed after the check; nothing written."));
    return false;
}

void WriteGate::onFinished(bool ok, const QString &error)
{
    if (!ok) {
        //: %1 = mode, %2 = reason
        const QString text = tr("%1: tag check failed, nothing written: %2").arg(m_mode, error);
        m_code = m_analyzer->errorCode();
        emit logMessage(text);
        emit refused(text);
        return;
    }
    const taganalysis::Report &report = m_analyzer->report();
    const QStringList reasons = m_check(report);
    if (!reasons.isEmpty()) {
        //: %1 = mode, %2 = reasons
        m_code = QStringLiteral("refused");
        const QString text = tr("%1 cannot write this tag, nothing written: %2")
                                 .arg(m_mode, reasons.join(u' '));
        emit logMessage(text);
        const tagreset::Plan plan = tagreset::plan(report);
        emit logMessage(tagreset::brief(report, plan));
        // Reset only where it can work
        emit hint(plan.possible() ? Hint{Hint::Kind::Reset, report.identity.uid}
                                  : Hint{Hint::Kind::Analyse, {}});
        emit refused(text);
        return;
    }
    //: %1 = UID, %2 = chip, %3 = content
    emit logMessage(tr("Tag %1 checked (%2, content %3).")
                        .arg(report.identity.uid, report.identity.chipName(),
                             taganalysis::contentName(report.content)));
    m_cleared();
}

QString WriteGate::keepTagHint()
{
    return tr("Keep the tag on the reader until writing is done; removing it while a sector "
              "is written can make that sector unusable for good.");
}

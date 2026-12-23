#include "tagreset.h"

#include "corebridge.h"
#include "readeraction.h"
#include "readerconnection.h"

#include <QCoreApplication>

using namespace Qt::StringLiterals;
using namespace taganalysis;

namespace tagreset {

namespace {

QString tr(const char *text)
{
    return QCoreApplication::translate("tagreset", text);
}

} // namespace

Plan plan(const Report &report)
{
    return fromCore(osc::tagreset::plan(taganalysis::toCore(report)));
}

Plan fromCore(const osc::tagreset::Plan &c)
{
    Plan p;
    p.strategy = c.strategy;
    p.steps = corebridge::toQStringList(c.steps);
    p.keeps = corebridge::toQStringList(c.keeps);
    p.blockers = corebridge::toQStringList(c.blockers);
    p.strongConfirm = c.strongConfirm;
    p.core = c;
    return p;
}

QByteArray transportImage(int tagBlocks)
{
    return corebridge::orNullBytes(osc::tagreset::transportImage(tagBlocks));
}

QString brief(const Report &report, const Plan &p)
{
    if (!report.identity.isValid())
        return tr("Analysis: no tag identified.");
    QString content = taganalysis::contentName(report.content);
    if (!report.contentDetail.isEmpty())
        content += u" ("_s + report.contentDetail + u')';
    //: %1 = UID, %2 = chip, %3 = content
    const QString tag = tr("Analysis: tag %1 (%2), content %3.")
                            .arg(report.identity.uid, report.identity.chipName(), content);
    if (p.possible())
        return tag + u' ' + tr("Reset possible.");
    return tag + u' ' + tr("Reset not possible: %1").arg(p.blockers.join(u' '));
}

taganalysis::Field summary(const Plan &p)
{
    if (!p.possible())
        return {tr("Reset:"), QStringList{tr("not possible")} + p.blockers};
    return {tr("Reset:"), QStringList{tr("possible")} + p.steps + p.keeps};
}

} // namespace tagreset

TagResetJob::TagResetJob(ReaderConnection *connection, QObject *parent)
    : QObject(parent)
    , m_connection(connection)
    , m_action(new ReaderAction(connection, u"tag-reset"_s, this))
{
    connect(m_action, &ReaderAction::finished, this, [this](const QJsonObject &response) {
        if (m_running)
            proceed(response.isEmpty() ? m_job.noAnswer() : m_job.reply(corebridge::toReply(response)));
    });
}

bool TagResetJob::start(const tagreset::Plan &plan, QString *error)
{
    if (isRunning()) {
        *error = tr("Another reset is still running.");
        return false;
    }
    const osc::JobNext first = m_job.start(plan.core);
    if (first.kind == osc::JobNext::Kind::Failed) {
        *error = corebridge::toQString(first.error);
        return false;
    }
    m_running = true;
    m_process = m_connection->processes()->begin(tr("Reset tag"));
    m_connection->processes()->progress(m_process, first.done, first.total);
    if (!send(first)) {
        *error = corebridge::toQString(m_job.notSent().error);
        stop();
        return false;
    }
    return true;
}

bool TagResetJob::send(const osc::JobNext &next)
{
    m_connection->processes()->setStep(m_process, corebridge::toQString(next.step));
    return m_action->start(tr("Reset tag"), corebridge::toQJsonObject(next.command), next.timeoutMs,
                           corebridge::toQStringList(next.quiet));
}

void TagResetJob::proceed(const osc::JobNext &next)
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
    stop();
    emit finished(next.kind == osc::JobNext::Kind::Finished, corebridge::orNull(next.error));
}

void TagResetJob::stop()
{
    m_running = false;
    m_job.wipePasswords();
    m_connection->processes()->end(m_process);
}

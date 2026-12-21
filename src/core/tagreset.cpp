#include "tagreset.h"

#include "corebridge.h"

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
    MfcResetJob::Request &r = p.classic;
    r.uid = corebridge::orNull(c.classic.uid);
    r.tagBlocks = c.classic.tagBlocks;
    for (const std::vector<osc::Bytes> &keys : c.classic.keysA) {
        QList<QByteArray> list;
        for (const osc::Bytes &k : keys)
            list.append(corebridge::toQByteArray(k));
        r.keysA.append(list);
    }
    for (const std::vector<osc::Bytes> &keys : c.classic.keysB) {
        QList<QByteArray> list;
        for (const osc::Bytes &k : keys)
            list.append(corebridge::toQByteArray(k));
        r.keysB.append(list);
    }
    r.trailers = QList<MfcResetJob::TrailerWrite>(c.classic.trailers.begin(), c.classic.trailers.end());
    p.sequence = ::fromCore(c.sequence);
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
    , m_classic(new MfcResetJob(connection, this))
    , m_sequence(new CommandSequence(connection, this))
{
    connect(m_classic, &MfcResetJob::progress, this, &TagResetJob::progress);
    connect(m_classic, &MfcResetJob::finished, this, &TagResetJob::finished);
    connect(m_sequence, &CommandSequence::progress, this, &TagResetJob::progress);
    connect(m_sequence, &CommandSequence::finished, this, &TagResetJob::finished);
}

bool TagResetJob::isRunning() const
{
    return m_classic->isRunning() || m_sequence->isRunning();
}

bool TagResetJob::start(const tagreset::Plan &plan, QString *error)
{
    if (isRunning()) {
        *error = tr("Another reset is still running.");
        return false;
    }
    if (!plan.possible()) {
        *error = plan.blockers.isEmpty() ? tr("Nothing to reset.") : plan.blockers.first();
        return false;
    }
    if (plan.strategy == tagreset::Strategy::Classic)
        return m_classic->start(plan.classic, error);
    if (!m_sequence->start(tr("Reset tag"), plan.sequence)) {
        *error = tr("The reader did not accept the command.");
        return false;
    }
    return true;
}

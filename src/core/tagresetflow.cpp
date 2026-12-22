#include "tagresetflow.h"

#include "corebridge.h"
#include "passwordstore.h"
#include "writegate.h"

#include <QPointer>

TagResetFlow::TagResetFlow(ReaderConnection *connection, PasswordStore *passwords, Asker *asker,
                           QObject *parent)
    : QObject(parent)
    , m_passwords(passwords)
    , m_gate(new WriteGate(connection, passwords, this))
    , m_job(new TagResetJob(connection, this))
    , m_asker(asker)
{
    connect(m_gate, &WriteGate::logMessage, this, [this](const QString &text) { m_gateText = text; });
    connect(m_gate, &WriteGate::refused, this, [this] {
        if (m_running)
            proceed(m_flow.refused(corebridge::toStd(m_gate->code()), corebridge::shown(m_gateText)));
    });
    connect(m_job, &TagResetJob::finished, this, [this](bool ok, const QString &error) {
        if (m_running)
            proceed(m_flow.ended(ok, corebridge::shown(error)));
    });
}

bool TagResetFlow::start(const QString &expectedUid, QString *error)
{
    if (m_running)
        return false;
    m_result = Result();
    m_gateText.clear();
    if (!m_gate->start(corebridge::toQString(osc::tagreset::Flow::mode()),
                       [this](const taganalysis::Report &r) { return check(r); },
                       [this] {
                           if (m_running)
                               proceed(m_flow.cleared());
                       })) {
        *error = m_gateText;
        return false;
    }
    m_flow.start(corebridge::toStd(expectedUid));
    m_running = true;
    return true;
}

// Reasons against it
QStringList TagResetFlow::check(const taganalysis::Report &report)
{
    const std::vector<osc::Text> reasons = m_flow.check(taganalysis::toCore(report));
    m_result.report = report;
    m_result.plan = tagreset::fromCore(m_flow.plan());
    emit analysed(m_result.report, m_result.plan);
    return corebridge::toQStringList(reasons);
}

void TagResetFlow::proceed(const osc::FlowNext &next)
{
    using Kind = osc::FlowNext::Kind;
    if (next.kind == Kind::Ask) {
        QPointer<TagResetFlow> self(this);
        m_asker->ask(corebridge::toQuestion(next.question), [self](bool yes) {
            if (self)
                self->proceed(self->m_flow.answered(yes));
        });
        return;
    }
    if (next.kind == Kind::Run) {
        run(next);
        return;
    }
    const bool ok = next.kind == Kind::Finished;
    // Repairing block 0 leaves the sectors protected
    if (ok && m_passwords && m_result.plan.strategy != tagreset::Strategy::WrongType)
        m_passwords->clearUid(m_result.report.identity.uid);
    m_result.code = corebridge::orNull(next.code);
    m_result.message = corebridge::toQString(next.message);
    m_running = false;
    emit finished(ok, ok ? QString() : m_result.message);
}

void TagResetFlow::run(const osc::FlowNext &next)
{
    QString startError;
    if (!m_job->start(m_result.plan, &startError)) {
        proceed(m_flow.notStarted(corebridge::shown(startError)));
        return;
    }
    for (const osc::Text &text : next.logStarted)
        emit stepMessage(corebridge::toQString(text));
}

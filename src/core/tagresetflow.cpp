#include "tagresetflow.h"

#include "corebridge.h"
#include "writegate.h"

#include <QPointer>

namespace {

// Already translated
osc::Text shown(const QString &text)
{
    return osc::Text("", "%1").arg(corebridge::toStd(text));
}

} // namespace

TagResetFlow::TagResetFlow(ReaderConnection *connection, PasswordStore *passwords, Asker *asker,
                           QObject *parent)
    : QObject(parent)
    , m_gate(new WriteGate(connection, passwords, this))
    , m_job(new TagResetJob(connection, this))
    , m_asker(asker)
{
    connect(m_gate, &WriteGate::logMessage, this, [this](const QString &text) { m_gateText = text; });
    connect(m_gate, &WriteGate::refused, this, [this] {
        if (m_running)
            proceed(m_flow.refused(corebridge::toStd(m_gate->code()), shown(m_gateText)));
    });
    connect(m_job, &TagResetJob::finished, this, [this](bool ok, const QString &error) {
        if (m_running)
            proceed(m_flow.ended(ok, shown(error)));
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

void TagResetFlow::proceed(const osc::tagreset::Flow::Next &next)
{
    using Kind = osc::tagreset::Flow::Next::Kind;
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
    m_result.code = corebridge::orNull(next.code);
    m_result.message = corebridge::toQString(next.message);
    m_running = false;
    emit finished(ok, ok ? QString() : m_result.message);
}

void TagResetFlow::run(const osc::tagreset::Flow::Next &next)
{
    QString startError;
    if (!m_job->start(m_result.plan, &startError)) {
        proceed(m_flow.notStarted(shown(startError)));
        return;
    }
    for (const osc::Text &text : next.log)
        emit stepMessage(corebridge::toQString(text));
}

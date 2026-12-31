#include "tagresetflow.h"

#include "corebridge.h"
#include "processbar.h"
#include "readeraction.h"
#include "readerconnection.h"
#include "writegate.h"

#include <QPointer>

#include <utility>

using namespace Qt::StringLiterals;

TagResetFlow::TagResetFlow(ReaderConnection *connection, PasswordStore *passwords, Asker *asker,
                           QObject *parent)
    : QObject(parent)
    , m_connection(connection)
    , m_store(passwords)
    , m_names(passwords)
    , m_gate(new WriteGate(connection, passwords, this))
    , m_job(new TagResetJob(connection, this))
    , m_action(new ReaderAction(connection, u"tag-reset-nfcv"_s, this))
    , m_bar(new ProcessBar(connection, this))
    , m_asker(asker)
    , m_flow(passwords ? &m_names : nullptr)
{
    connect(m_gate, &WriteGate::logMessage, this, [this](const QString &text) { m_gateText = text; });
    connect(m_gate, &WriteGate::refused, this, [this] {
        if (m_running)
            proceed(m_flow.refused(corebridge::toStd(m_gate->code()), corebridge::shown(m_gateText)));
    });
    connect(m_action, &ReaderAction::finished, this, [this](const QJsonObject &response) {
        if (m_running)
            proceed(response.isEmpty() ? m_flow.noAnswer() : m_flow.reply(corebridge::toReply(response)));
    });
    connect(m_job, &TagResetJob::finished, this, [this](bool ok, const QString &error) {
        if (m_running)
            proceed(m_flow.ended(ok, corebridge::shown(error), corebridge::toStd(m_job->errorCode())));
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
std::vector<osc::Text> TagResetFlow::check(const taganalysis::Report &report)
{
    std::vector<osc::Text> reasons = m_flow.check(taganalysis::toCore(report));
    m_result.report = report;
    m_result.plan = tagreset::fromCore(m_flow.plan());
    emit analysed(m_result.report, m_result.plan);
    return reasons;
}

void TagResetFlow::proceed(const osc::FlowNext &next)
{
    using Kind = osc::FlowNext::Kind;
    QPointer<TagResetFlow> self(this);
    if (next.kind == Kind::Ask) {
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
    for (const std::vector<osc::Text> *texts : {&next.log, &next.logStarted}) {
        for (const osc::Text &text : *texts)
            emit stepMessage(corebridge::toQString(text));
    }
    if (next.kind == Kind::Fetch) {
        m_store->fetch(corebridge::fromStd(next.password), [self](bool ok, const NtagPassword &pw, const QString &error) {
            if (self)
                self->proceed(ok ? self->m_flow.fetched(corebridge::toBytes(pw.pwd), corebridge::toBytes(pw.pack))
                                 : self->m_flow.notFetched(corebridge::shown(error)));
        });
        return;
    }
    if (next.kind == Kind::Send) {
        if (!m_task) {
            m_task = m_connection->processes()->begin(TagResetJob::processName());
            m_bar->start(m_task);
        }
        const QString step = corebridge::toQString(next.description);
        m_connection->processes()->setStep(m_task, step);
        m_bar->step(next.done, next.total, next.part);
        if (!m_action->start(step, corebridge::toQJsonObject(next.command), 0, corebridge::toQStringList(next.quiet)))
            proceed(m_flow.notSent());
        return;
    }
    const bool ok = next.kind == Kind::Finished;
    if (ok)
        m_result.warnings = corebridge::toQStringList(next.log);
    m_result.code = m_gate->endCode(next.code);
    m_result.message = corebridge::toQString(next.message);
    m_running = false;
    m_flow.wipePasswords();
    if (m_task)
        m_connection->processes()->end(std::exchange(m_task, 0));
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

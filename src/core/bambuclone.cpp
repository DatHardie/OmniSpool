#include "bambuclone.h"

#include "commandsequence.h"
#include "corebridge.h"
#include "processbar.h"
#include "readeraction.h"
#include "readerconnection.h"
#include "writegate.h"

#include <QPointer>

#include <utility>

using namespace Qt::StringLiterals;

namespace {

osc::bambu::Dump toCore(const BambuDump &dump)
{
    return {corebridge::toStd(dump.uid), corebridge::toBytes(dump.data)};
}

} // namespace

BambuClone::BambuClone(ReaderConnection *connection, PasswordStore *passwords, Asker *asker, QObject *parent)
    : QObject(parent)
    , m_connection(connection)
    , m_asker(asker)
    , m_gate(new WriteGate(connection, passwords, this))
    , m_sequence(new CommandSequence(connection, this))
    , m_action(new ReaderAction(connection, u"bambu-clone"_s, this))
    , m_bar(new ProcessBar(connection, this))
    , m_names(passwords)
    , m_flow({[this] { return m_connection->readerInfo().core(); }, [this] { return blocked(); },
              corebridge::hmacSha256}, passwords ? &m_names : nullptr)
{
    m_gate->setTryLimited(false); // never writes NTAGs
    connect(m_gate, &WriteGate::logMessage, this, &BambuClone::logMessage);
    connect(m_gate, &WriteGate::hint, this, &BambuClone::hint);
    connect(m_gate, &WriteGate::refused, this, [this](const QString &text) {
        if (m_running)
            proceed(m_flow.refused(corebridge::toStd(m_gate->code()), corebridge::shown(text)));
    });
    connect(m_sequence, &CommandSequence::finished, this, [this](bool ok, const QString &error) {
        if (m_running)
            proceed(m_flow.ended(ok, corebridge::shown(error), corebridge::toStd(m_sequence->errorCode()),
                                 m_sequence->failedStep()));
    });
    connect(m_action, &ReaderAction::finished, this, [this](const QJsonObject &response) {
        if (m_running)
            proceed(response.isEmpty() ? m_flow.noAnswer() : m_flow.reply(corebridge::toReply(response)));
    });
    // Remember the last text for the CLI
    connect(this, &BambuClone::logMessage, this,
            [this](const QString &text) { m_result.message = text; });
}

bool BambuClone::start(const BambuDump &dump, const std::function<BambuDump(const QString &uid)> &ownDump)
{
    if (m_running)
        return false;
    m_result = Result();
    m_result.dump = dump;
    osc::Text error;
    osc::bambu::CloneFlow::OwnDump own;
    if (ownDump)
        own = [ownDump](const std::string &uid) { return toCore(ownDump(QString::fromStdString(uid))); };
    if (!m_flow.start(toCore(dump), &error, std::move(own))) {
        m_result.code = proto::str(SP_ERR_INVALID_ARGUMENT);
        emit logMessage(corebridge::toQString(error));
        return false;
    }
    m_running = true;
    const auto check = [this](const taganalysis::Report &report) { return m_flow.check(taganalysis::toCore(report)); };
    const bool started = m_gate->start(u"Bambu Lab"_s, check, [this] {
        const osc::bambu::Dump &used = m_flow.dump();
        m_result.dump = {QString::fromStdString(used.uid), corebridge::toQByteArray(used.data)};
        proceed(m_flow.cleared());
    });
    if (!started) {
        m_result.code = m_gate->endCode(SP_ERR_BUSY); // the gate logged why
        m_running = false;
    }
    return started;
}

bool BambuClone::checkAms()
{
    if (m_running)
        return false;
    m_result = Result();
    const osc::FlowNext first = m_flow.checkAms();
    if (first.kind == osc::FlowNext::Kind::Failed) {
        m_result.ams = m_flow.result().ams;
        for (const osc::Text &text : first.log)
            emit logMessage(corebridge::toQString(text));
        return false;
    }
    m_running = true;
    proceed(first);
    return true;
}

// Before the AMS check, if any
osc::Text BambuClone::blocked() const
{
    return corebridge::shown(m_connection->blockedMessage());
}

void BambuClone::proceed(const osc::FlowNext &next)
{
    using Kind = osc::FlowNext::Kind;
    const auto show = [this](const std::vector<osc::Text> &log) {
        for (const osc::Text &text : log)
            emit logMessage(corebridge::toQString(text));
    };
    show(next.log);
    QPointer<BambuClone> self(this);
    const QString step = corebridge::toQString(next.description);
    if (next.stages > 0 && !m_task) {
        m_task = m_connection->processes()->begin(tr("Write Bambu clone"));
        m_bar->start(m_task);
    }
    if (m_task) {
        m_connection->processes()->setStep(m_task, step);
        m_bar->stage(next.stage, next.stages);
    }
    switch (next.kind) {
    case Kind::Send:
        if (m_task)
            m_bar->step(next.done, next.total, next.part);
        if (m_action->start(step, corebridge::toQJsonObject(next.command), 0,
                            corebridge::toQStringList(next.quiet)))
            show(next.logStarted);
        else
            proceed(m_flow.notSent()); // the connection logged why
        return;
    case Kind::Ask:
        m_asker->ask(corebridge::toQuestion(next.question), [self](bool yes) {
            if (self)
                self->proceed(self->m_flow.answered(yes));
        });
        return;
    case Kind::Run:
        if (m_sequence->start(step, fromCore(m_flow.steps()), m_bar))
            show(next.logStarted);
        else
            proceed(m_flow.notStarted());
        return;
    case Kind::Fetch:
    case Kind::Finished:
    case Kind::Failed:
        break;
    }
    const osc::bambu::CloneFlow::Result &r = m_flow.result();
    m_result.card = tagid::fromCore(r.card);
    m_result.path = r.path;
    m_result.verified = r.verified;
    m_result.ams = r.ams;
    m_result.code = m_gate->endCode(next.code);
    if (!next.message.isEmpty())
        m_result.message = corebridge::toQString(next.message);
    if (r.ams == Ams::Writable)
        emit amsWarning(corebridge::toQString(r.amsWarning));
    if (next.hint == osc::FlowNext::Hint::Reset)
        emit hint({Hint::Kind::Reset, next.uidMayDiffer ? QString() : m_result.card.uid});
    m_running = false;
    if (m_task)
        m_connection->processes()->end(std::exchange(m_task, 0));
    emit finished(next.kind == Kind::Finished);
}

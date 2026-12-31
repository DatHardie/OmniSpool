#include "openspoolwrite.h"

#include "corebridge.h"
#include "mfcndefjob.h"
#include "processbar.h"
#include "readeraction.h"
#include "readerconnection.h"
#include "writegate.h"

#include <QPointer>

using namespace Qt::StringLiterals;

OpenSpoolWrite::OpenSpoolWrite(ReaderConnection *connection, PasswordStore *store, Asker *asker,
                               QObject *parent)
    : QObject(parent)
    , m_connection(connection)
    , m_store(store)
    , m_names(store)
    , m_asker(asker)
    , m_gate(new WriteGate(connection, store, this))
    , m_mfc(new MfcNdefJob(connection, this))
    , m_action(new ReaderAction(connection, u"openspool-write"_s, this))
    , m_bar(new ProcessBar(connection, this))
    , m_flow(&m_names)
{
    m_fetch = [this](const QString &name, PasswordStore::Fetched done) {
        m_store->fetch(name, std::move(done));
    };
    connect(m_gate, &WriteGate::logMessage, this, &OpenSpoolWrite::logMessage);
    connect(m_gate, &WriteGate::hint, this, &OpenSpoolWrite::hint);
    connect(m_gate, &WriteGate::refused, this, [this](const QString &text) {
        if (m_running)
            proceed(m_flow.refused(corebridge::toStd(m_gate->code()), corebridge::shown(text)));
    });
    connect(m_mfc, &MfcNdefJob::logMessage, this, &OpenSpoolWrite::logMessage);
    connect(m_mfc, &MfcNdefJob::finished, this, [this] {
        if (m_running)
            proceed(m_flow.ended(m_mfc->outcome()));
    });
    connect(m_action, &ReaderAction::finished, this, [this](const QJsonObject &response) {
        if (m_running)
            proceed(response.isEmpty() ? m_flow.noAnswer() : m_flow.reply(corebridge::toReply(response)));
    });
    // Remember the last text for the CLI
    connect(this, &OpenSpoolWrite::logMessage, this,
            [this](const QString &text) { m_result.message = text; });
}

bool OpenSpoolWrite::start(const Request &request)
{
    if (m_running)
        return false;
    m_result = Result();
    osc::Text error;
    if (!m_flow.start({openspool::toCore(request.data), request.protection,
                       corebridge::toStd(request.passwordName), request.removeOnly,
                       request.keepsOthers ? osc::JsonParser(corebridge::parseJsonObject) : osc::JsonParser(),
                       corebridge::toStd(request.readUid)},
                      &error)) {
        emit logMessage(corebridge::toQString(error));
        m_result.code = proto::str(SP_ERR_INVALID_ARGUMENT);
        return false;
    }
    m_running = true;
    // The keychain may answer late, e.g. while locked
    m_task = m_connection->processes()->begin(
        request.removeOnly ? tr("Remove tag password") : tr("Write OpenSpool tag"), false);
    m_bar->start(m_task);
    const auto check = [this](const taganalysis::Report &report) {
        return m_flow.check(taganalysis::toCore(report));
    };
    m_gate->setPassword(request.passwordName, m_fetch);
    if (!m_gate->start(u"OpenSpool"_s, check, [this] { proceed(m_flow.cleared()); })) {
        m_result.code = m_gate->endCode(SP_ERR_BUSY); // the gate logged why
        m_running = false;
        m_connection->processes()->end(m_task);
        return false;
    }
    return true;
}

void OpenSpoolWrite::proceed(const osc::FlowNext &next)
{
    using Kind = osc::FlowNext::Kind;
    const auto show = [this](const std::vector<osc::Text> &log) {
        for (const osc::Text &text : log)
            emit logMessage(corebridge::toQString(text));
    };
    show(next.log);
    QPointer<OpenSpoolWrite> self(this);
    switch (next.kind) {
    case Kind::Send: {
        const QString step = corebridge::toQString(next.description);
        m_connection->processes()->setStep(m_task, step);
        m_bar->step(next.done, next.total, next.part);
        if (m_action->start(step, corebridge::toQJsonObject(next.command)))
            show(next.logStarted);
        else
            proceed(m_flow.notSent()); // the connection logged why
        return;
    }
    case Kind::Ask:
        m_asker->ask(corebridge::toQuestion(next.question), [self](bool yes) {
            if (self)
                self->proceed(self->m_flow.answered(yes));
        });
        return;
    case Kind::Fetch:
        m_fetch(corebridge::fromStd(next.password), [self](bool ok, const NtagPassword &pw, const QString &error) {
            if (self)
                self->proceed(ok ? self->m_flow.fetched(corebridge::toBytes(pw.pwd), corebridge::toBytes(pw.pack))
                                 : self->m_flow.notFetched(corebridge::shown(error)));
        });
        return;
    case Kind::Run: {
        QString error;
        if (m_mfc->start(m_flow.request(), &error))
            show(next.logStarted);
        else
            proceed(m_flow.notStarted(corebridge::shown(error)));
        return;
    }
    case Kind::Finished:
    case Kind::Failed:
        break;
    }
    m_result.identity = tagid::fromCore(m_flow.identity());
    m_result.protection = m_flow.protection();
    m_result.code = m_gate->endCode(next.code);
    if (!next.message.isEmpty())
        m_result.message = corebridge::toQString(next.message);
    if (next.code == osc::code::Declined)
        emit logMessage(m_result.message);
    if (next.hint == osc::FlowNext::Hint::Reset)
        emit hint({Hint::Kind::Reset, m_result.identity.uid});
    end(next.kind == Kind::Finished);
}

void OpenSpoolWrite::end(bool ok)
{
    m_running = false;
    m_flow.wipePasswords();
    m_connection->processes()->end(m_task);
    emit finished(ok);
}

#include "openprinttagwrite.h"

#include "corebridge.h"
#include "processbar.h"
#include "protocol.h"
#include "readeraction.h"
#include "readerconnection.h"
#include "taganalysis.h"
#include "writegate.h"

#include <QPointer>
#include <QUuid>

using namespace Qt::StringLiterals;

namespace opt {

osc::opt::Request toCore(const Request &r)
{
    return {toCore(r.main), toCore(r.aux), toCore(r.unknownMain), toCore(r.unknownAux), r.clear, r.protection,
            r.unprotectOnly, corebridge::toStd(r.newInstanceUuid), corebridge::toStrings(r.keepInvalid),
            corebridge::toStd(r.readUid)};
}

QStringList inputErrors(const Request &request, bool labels)
{
    std::vector<osc::Text> errors = osc::opt::inputErrors(Spec::shipped().core(), toCore(request));
    for (osc::Text &e : errors)
        e = labels ? osc::opt::withLabels(e) : e;
    return corebridge::toQStringList(errors);
}

QJsonValue protectionJson(const std::optional<TagProtection> &protection)
{
    return protection ? QJsonValue(protectionName(*protection)) : QJsonValue(QJsonValue::Null);
}

} // namespace opt

OpenPrintTagWrite::OpenPrintTagWrite(ReaderConnection *connection, PasswordStore *store,
                                     Asker *asker, QObject *parent)
    : QObject(parent)
    , m_connection(connection)
    , m_store(store)
    , m_names(store)
    , m_asker(asker)
    , m_gate(new WriteGate(connection, store, this))
    , m_action(new ReaderAction(connection, u"openprinttag-write"_s, this))
    , m_bar(new ProcessBar(connection, this))
    , m_flow(&opt::Spec::shipped().core(), &m_names)
{
    m_fetch = [this](const QString &name, PasswordStore::Fetched done) {
        m_store->fetch(name, std::move(done));
    };
    connect(m_gate, &WriteGate::logMessage, this, &OpenPrintTagWrite::logMessage);
    connect(m_gate, &WriteGate::hint, this, &OpenPrintTagWrite::hint);
    connect(m_gate, &WriteGate::refused, this, [this](const QString &text) {
        if (m_running)
            proceed(m_flow.refused(corebridge::toStd(m_gate->code()), corebridge::shown(text)));
    });
    connect(m_action, &ReaderAction::finished, this, [this](const QJsonObject &response) {
        if (m_running)
            proceed(response.isEmpty() ? m_flow.noAnswer() : m_flow.reply(corebridge::toReply(response)));
    });
    // Remember the last text for the CLI
    connect(this, &OpenPrintTagWrite::logMessage, this,
            [this](const QString &text) { m_result.message = text; });
}

bool OpenPrintTagWrite::start(const opt::Request &request, const QString &passwordName)
{
    if (m_running)
        return false;
    m_result = Result();
    opt::Request r = request;
    if (r.newInstanceUuid.isEmpty())
        r.newInstanceUuid = QUuid::createUuid().toString(QUuid::WithoutBraces);
    osc::Text error;
    if (!m_flow.start(opt::toCore(r), corebridge::toStd(passwordName), &error)) {
        m_result.code = proto::str(SP_ERR_INVALID_ARGUMENT);
        emit logMessage(corebridge::toQString(error));
        return false;
    }
    if (const QString reason = m_connection->readerInfo().noNfcV(); !reason.isEmpty()) {
        m_result.code = proto::str(SP_ERR_NOT_SUPPORTED);
        emit logMessage(reason);
        return false;
    }
    m_running = true;
    m_task = m_connection->processes()->begin(
        request.unprotectOnly ? tr("Remove tag password") : tr("Write OpenPrintTag tag"), false);
    m_bar->start(m_task);
    const WriteGate::Check check = [this](const taganalysis::Report &report) {
        return m_flow.check(taganalysis::toCore(report));
    };
    if (!m_gate->start(u"OpenPrintTag"_s, check, [this] {
            if (m_running)
                proceed(m_flow.cleared());
        })) {
        m_result.code = m_gate->endCode(SP_ERR_BUSY); // the gate logged why
        stop();
        return false;
    }
    return true;
}

void OpenPrintTagWrite::proceed(const osc::FlowNext &next)
{
    using Kind = osc::FlowNext::Kind;
    for (const osc::Text &text : next.log)
        emit logMessage(corebridge::toQString(text));
    QPointer<OpenPrintTagWrite> self(this);
    switch (next.kind) {
    case Kind::Send: {
        const QString step = corebridge::toQString(next.description);
        m_connection->processes()->setStep(m_task, step);
        m_bar->step(next.done, next.total, next.part);
        if (!m_action->start(step, corebridge::toQJsonObject(next.command), 0, corebridge::toQStringList(next.quiet)))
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
    case Kind::Run: // never asked for
    case Kind::Finished:
    case Kind::Failed:
        break;
    }
    const osc::opt::WriteFlow::Result &r = m_flow.result();
    m_result.identity = tagid::fromCore(r.identity);
    m_result.initialized = r.initialized;
    m_result.blocksWritten = r.blocksWritten;
    m_result.protection = r.protection;
    m_result.main = opt::fromCore(r.main);
    m_result.aux = opt::fromCore(r.aux);
    m_result.warnings = corebridge::toQStringList(r.warnings);
    m_result.code = m_gate->endCode(next.code);
    if (!next.message.isEmpty())
        m_result.message = corebridge::toQString(next.message);
    if (next.code == osc::code::Declined)
        emit logMessage(m_result.message);
    if (next.hint == osc::FlowNext::Hint::Analyse)
        emit hint({Hint::Kind::Analyse, m_result.identity.uid});
    stop();
    emit finished(next.kind == Kind::Finished);
}

void OpenPrintTagWrite::stop()
{
    m_running = false;
    m_flow.wipePasswords();
    m_connection->processes()->end(m_task);
}

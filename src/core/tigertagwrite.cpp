#include "tigertagwrite.h"
#include "corebridge.h"
#include "readeraction.h"
#include "readerconnection.h"
#include "taganalysis.h"
#include "writegate.h"

#include <QPointer>

using namespace Qt::StringLiterals;

TigerTagWrite::TigerTagWrite(ReaderConnection *connection, PasswordStore *store, Asker *asker, QObject *parent)
    : QObject(parent)
    , m_connection(connection)
    , m_asker(asker)
    , m_gate(new WriteGate(connection, store, this))
    , m_action(new ReaderAction(connection, u"tigertag-write"_s, this))
{
    connect(m_gate, &WriteGate::logMessage, this, &TigerTagWrite::logMessage);
    connect(m_gate, &WriteGate::hint, this, &TigerTagWrite::hint);
    connect(m_gate, &WriteGate::refused, this, [this](const QString &text) {
        if (m_running)
            proceed(m_flow.refused(corebridge::toStd(m_gate->code()), corebridge::shown(text)));
    });
    connect(m_action, &ReaderAction::finished, this, [this](const QJsonObject &response) {
        if (m_running)
            proceed(response.isEmpty() ? m_flow.noAnswer() : m_flow.reply(corebridge::toReply(response)));
    });
    // Remember the last text for the CLI
    connect(this, &TigerTagWrite::logMessage, this, [this](const QString &text) { m_result.message = text; });
}

bool TigerTagWrite::start(tigertag::Data data, bool keepsPair)
{
    if (m_running)
        return false;
    m_result = Result();
    if (data.timestamp == 0)
        data.timestamp = tigertag::timestamp(QDateTime::currentDateTimeUtc());
    m_result.data = data;
    osc::Text error;
    if (!m_flow.start(data, &error, keepsPair)) {
        m_result.code = proto::str(SP_ERR_INVALID_ARGUMENT);
        emit logMessage(corebridge::toQString(error));
        return false;
    }
    m_running = true;
    m_task = m_connection->processes()->begin(tr("Write TigerTag"), false);
    const WriteGate::Check check = [this](const taganalysis::Report &report) {
        return m_flow.check(taganalysis::toCore(report));
    };
    if (!m_gate->start(u"TigerTag"_s, check, [this] {
            if (m_running)
                proceed(m_flow.cleared());
        })) {
        m_result.code = m_gate->endCode(SP_ERR_BUSY); // the gate logged why
        stop();
        return false;
    }
    return true;
}

void TigerTagWrite::proceed(const osc::FlowNext &next)
{
    using Kind = osc::FlowNext::Kind;
    for (const osc::Text &text : next.log)
        emit logMessage(corebridge::toQString(text));
    if (next.kind == Kind::Send) {
        const QString step = corebridge::toQString(next.description);
        m_connection->processes()->setStep(m_task, step);
        if (!m_action->start(step, corebridge::toQJsonObject(next.command)))
            proceed(m_flow.notSent()); // the connection logged why
        return;
    }
    if (next.kind == Kind::Ask) {
        QPointer<TigerTagWrite> self(this);
        m_asker->ask(corebridge::toQuestion(next.question), [self](bool yes) {
            if (self)
                self->proceed(self->m_flow.answered(yes));
        });
        return;
    }
    const bool ok = next.kind == Kind::Finished;
    m_result.identity = tagid::fromCore(m_flow.result().identity);
    m_result.code = m_gate->endCode(next.code);
    if (!next.message.isEmpty()) {
        const QString text = corebridge::toQString(next.message);
        if (ok || next.code == osc::code::Declined)
            emit logMessage(text);
        m_result.message = text;
    }
    stop();
    emit finished(ok);
}

void TigerTagWrite::stop()
{
    m_running = false;
    m_connection->processes()->end(m_task);
}

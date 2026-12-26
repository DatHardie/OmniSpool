#include "type5write.h"

#include "corebridge.h"
#include "protocol.h"
#include "readeraction.h"
#include "readerconnection.h"
#include "taganalysis.h"
#include "writegate.h"

#include <QPointer>

using namespace Qt::StringLiterals;

Type5Write::Type5Write(ReaderConnection *connection, Asker *asker, QObject *parent)
    : QObject(parent)
    , m_connection(connection)
    , m_asker(asker)
    , m_gate(new WriteGate(connection, nullptr, this))
    , m_action(new ReaderAction(connection, u"type5-write"_s, this))
{
    connect(m_gate, &WriteGate::logMessage, this, &Type5Write::logMessage);
    connect(m_gate, &WriteGate::hint, this, &Type5Write::hint);
    connect(m_gate, &WriteGate::refused, this, [this](const QString &text) {
        if (m_running)
            proceed(m_flow.refused(corebridge::toStd(m_gate->code()), corebridge::shown(text)));
    });
    connect(m_action, &ReaderAction::finished, this, [this](const QJsonObject &response) {
        if (m_running)
            proceed(response.isEmpty() ? m_flow.noAnswer() : m_flow.reply(corebridge::toReply(response)));
    });
}

QByteArray Type5Write::typedData(const QString &text)
{
    osc::Bytes bytes;
    return osc::typedHex(corebridge::toStd(text), &bytes) ? corebridge::toQByteArray(bytes) : QByteArray();
}

bool Type5Write::mayBecomeData(const QString &text)
{
    return osc::isTypedHex(corebridge::toStd(text));
}

bool Type5Write::start(int block, const QByteArray &data)
{
    if (m_running)
        return false;
    m_result = Result();
    if (const QString reason = m_connection->readerInfo().noNfcV(); !reason.isEmpty()) {
        m_result.code = proto::str(SP_ERR_NOT_SUPPORTED);
        m_result.message = reason;
        emit logMessage(reason);
        return false;
    }
    m_flow.start(block, corebridge::toBytes(data));
    const auto check = [this](const taganalysis::Report &report) {
        return m_flow.check(taganalysis::toCore(report));
    };
    if (!m_gate->start(tr("NFC-V block"), check, [this] {
            if (m_running)
                proceed(m_flow.cleared());
        })) {
        m_result.code = m_gate->endCode(SP_ERR_BUSY); // the gate logged why
        return false;
    }
    m_running = true;
    return true;
}

void Type5Write::proceed(const osc::FlowNext &next)
{
    using Kind = osc::FlowNext::Kind;
    for (const osc::Text &text : next.log)
        emit logMessage(corebridge::toQString(text));
    QPointer<Type5Write> self(this);
    switch (next.kind) {
    case Kind::Send:
        if (!m_action->start(corebridge::toQString(next.description), corebridge::toQJsonObject(next.command)))
            proceed(m_flow.notSent()); // the connection logged why
        return;
    case Kind::Ask:
        m_asker->ask(corebridge::toQuestion(next.question), [self](bool yes) {
            if (self)
                self->proceed(self->m_flow.answered(yes));
        });
        return;
    case Kind::Fetch: // never asked for
    case Kind::Run:
    case Kind::Finished:
    case Kind::Failed:
        break;
    }
    m_result.identity = tagid::fromCore(m_flow.identity());
    m_result.before = corebridge::toQByteArray(m_flow.before());
    m_result.code = m_gate->endCode(next.code);
    m_result.message = corebridge::toQString(next.message);
    m_running = false;
    emit finished(next.kind == Kind::Finished);
}

#include "ntagread.h"

#include "corebridge.h"
#include "readeraction.h"

using namespace Qt::StringLiterals;

NtagRead::NtagRead(ReaderConnection *connection, QObject *parent)
    : QObject(parent)
    , m_action(new ReaderAction(connection, u"ntag-read"_s, this))
{
    connect(m_action, &ReaderAction::finished, this, [this](const QJsonObject &response) {
        proceed(response.isEmpty() ? m_flow.noAnswer() : m_flow.reply(corebridge::toReply(response)));
    });
}

bool NtagRead::start()
{
    if (m_action->isRunning())
        return false;
    m_result = Result();
    const osc::FlowNext first = m_flow.start();
    if (m_action->start(corebridge::toQString(first.description), corebridge::toQJsonObject(first.command), 0,
                        corebridge::toQStringList(first.quiet)))
        return true;
    m_flow.notSent();
    return false;
}

void NtagRead::proceed(const osc::FlowNext &next)
{
    if (next.kind == osc::FlowNext::Kind::Send) {
        if (!m_action->start(corebridge::toQString(next.description), corebridge::toQJsonObject(next.command), 0,
                             corebridge::toQStringList(next.quiet)))
            proceed(m_flow.notSent());
        return;
    }
    m_result.identity = tagid::fromCore(m_flow.identity());
    m_result.ntag = ntag::fromCore(m_flow.tag());
    m_result.code = corebridge::fromStd(next.code);
    m_result.message = corebridge::toQString(next.message);
    emit finished(next.kind == osc::FlowNext::Kind::Finished, next.readerError ? QString() : m_result.message);
}

#include "openspoolread.h"

#include "corebridge.h"
#include "mfcndefjob.h"
#include "readeraction.h"

using namespace Qt::StringLiterals;

std::optional<TagProtection> OpenSpoolRead::Result::tagProtection() const
{
    if (ntag.isValid())
        return ntag.isReadOnly()            ? TagProtection::Lock
               : ntag.isPasswordProtected() ? TagProtection::Password
                                            : TagProtection::None;
    if (!protectionKnown)
        return std::nullopt;
    return protection == mfc::Protection::Lock       ? TagProtection::Lock
           : protection == mfc::Protection::Password ? TagProtection::Password
                                                     : TagProtection::None;
}

OpenSpoolRead::OpenSpoolRead(ReaderConnection *connection, QObject *parent)
    : QObject(parent)
    , m_action(new ReaderAction(connection, u"openspool-read"_s, this))
    , m_mfc(new MfcNdefJob(connection, this))
    , m_flow(corebridge::parseJsonObject)
{
    connect(m_action, &ReaderAction::finished, this, [this](const QJsonObject &response) {
        proceed(response.isEmpty() ? m_flow.noAnswer() : m_flow.reply(corebridge::toReply(response)));
    });
    connect(m_mfc, &MfcNdefJob::logMessage, this, &OpenSpoolRead::logMessage);
    connect(m_mfc, &MfcNdefJob::finished, this, [this] {
        if (m_running)
            proceed(m_flow.ended(m_mfc->outcome()));
    });
}

bool OpenSpoolRead::start()
{
    if (m_running)
        return false;
    m_result = Result();
    const osc::FlowNext first = m_flow.start();
    if (!m_action->start(corebridge::toQString(first.description), corebridge::toQJsonObject(first.command)))
        return false;
    m_running = true;
    for (const osc::Text &text : first.logStarted)
        emit logMessage(corebridge::toQString(text));
    return true;
}

void OpenSpoolRead::proceed(const osc::FlowNext &next)
{
    using Kind = osc::FlowNext::Kind;
    for (const osc::Text &text : next.log)
        emit logMessage(corebridge::toQString(text));
    if (next.kind == Kind::Send) {
        if (!m_action->start(corebridge::toQString(next.description), corebridge::toQJsonObject(next.command)))
            proceed(m_flow.notSent());
        return;
    }
    if (next.kind == Kind::Run) {
        QString error;
        if (!m_mfc->start(m_flow.request(), &error))
            proceed(m_flow.notStarted(corebridge::shown(error)));
        return;
    }
    const osc::openspool::ReadFlow::Result &r = m_flow.result();
    m_result.identity = tagid::fromCore(r.identity);
    m_result.ntag = ntag::fromCore(r.ntag);
    m_result.protectionKnown = r.protectionKnown;
    m_result.protection = r.protection;
    m_result.code = corebridge::orNull(next.code);
    m_result.message = corebridge::orNull(next.message);
    const bool ok = next.kind == Kind::Finished;
    QString error;
    if (ok) // again, for absent and empty fields
        openspool::fromNdefMessage(corebridge::toQByteArray(r.message), &m_result.data, &error);
    else if (!next.readerError)
        error = m_result.message;
    m_running = false;
    emit finished(ok, error);
}

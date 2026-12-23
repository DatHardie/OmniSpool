#include "ntagread.h"

#include "protocol.h"
#include "readeraction.h"
#include "readerconnection.h"

using namespace Qt::StringLiterals;

NtagRead::NtagRead(ReaderConnection *connection, QObject *parent)
    : QObject(parent)
    , m_action(new ReaderAction(connection, u"ntag-read"_s, this))
{
    connect(m_action, &ReaderAction::finished, this, &NtagRead::onAnswer);
}

bool NtagRead::start()
{
    if (m_action->isRunning())
        return false;
    m_result = Result();
    m_reading = false;
    return m_action->start(tr("NTAG details"), {{proto::str(SP_KEY_CMD), proto::str(SP_CMD_SELECT)}});
}

void NtagRead::onAnswer(const QJsonObject &response)
{
    if (response.isEmpty())
        return fail(u"no_answer"_s, {}, true);
    if (response.value(proto::str(SP_KEY_STATUS)).toString() == proto::str(SP_ST_ERROR)) {
        const QString code = ReaderConnection::errorCode(response);
        return fail(code.isEmpty() ? u"failed"_s : code, ReaderConnection::shownError(response), true);
    }
    const QString unexpected = tr("Unexpected answer from the reader (NTAG data).");
    if (m_reading) {
        m_result.ntag = ntag::fromResponse(response);
        if (!m_result.ntag.isValid())
            return fail(u"unexpected_reply"_s, unexpected, false);
        emit finished(true, {});
        return;
    }
    m_result.identity = tagid::fromResponse(response);
    if (m_result.identity.isNfcV())
        return fail(proto::str(SP_ERR_WRONG_TAG),
                    tr("This is no NTAG213/215/216 tag: %1").arg(tagid::describe(m_result.identity)), false);
    if (m_result.identity.uid.isEmpty())
        return fail(u"unexpected_reply"_s, unexpected, false);
    m_reading = true;
    if (!m_action->start(tr("NTAG details"), {{proto::str(SP_KEY_CMD), proto::str(SP_CMD_NTAG_READ)},
                                             {proto::str(SP_KEY_UID), m_result.identity.uid}}))
        fail(u"busy"_s, {}, true);
}

void NtagRead::fail(const QString &code, const QString &message, bool logged)
{
    m_result.code = code;
    m_result.message = message;
    emit finished(false, logged ? QString() : message);
}

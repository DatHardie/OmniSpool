#include "openspoolread.h"

#include "mfcndefjob.h"
#include "ndef.h"
#include "protocol.h"
#include "readeraction.h"
#include "readerconnection.h"

using namespace Qt::StringLiterals;

OpenSpoolRead::OpenSpoolRead(ReaderConnection *connection, QObject *parent)
    : QObject(parent)
    , m_connection(connection)
    , m_select(new ReaderAction(connection, u"openspool-select"_s, this))
    , m_ntag(new ReaderAction(connection, u"openspool-ntag"_s, this))
    , m_mfc(new MfcNdefJob(connection, this))
{
    connect(m_select, &ReaderAction::finished, this, &OpenSpoolRead::onSelected);
    connect(m_ntag, &ReaderAction::finished, this, &OpenSpoolRead::onNtag);
    connect(m_mfc, &MfcNdefJob::logMessage, this, &OpenSpoolRead::logMessage);
    connect(m_mfc, &MfcNdefJob::finished, this, &OpenSpoolRead::onMfcFinished);
}

bool OpenSpoolRead::start()
{
    if (m_running)
        return false;
    m_result = Result();
    const QJsonObject select{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_SELECT)}};
    // Older firmware: NTAG only, as before
    if (m_connection->isOpen() && m_connection->readerInfo().supports(proto::str(SP_CMD_SELECT))) {
        if (!m_select->start(tr("Identify tag"), select))
            return false;
        m_running = true;
        emit logMessage(tr("Checking the tag ... (place the tag on the reader)"));
        return true;
    }
    const QJsonObject read{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_NTAG_READ)}};
    if (!m_ntag->start(tr("Read OpenSpool tag"), read))
        return false;
    m_running = true;
    emit logMessage(tr("Reading the NTAG ... (place the tag on the reader)"));
    return true;
}

void OpenSpoolRead::onSelected(const QJsonObject &response)
{
    if (response.isEmpty()) {
        fail(u"no_answer"_s, {}); // the connection logged it
        return;
    }
    if (response.value(proto::str(SP_KEY_STATUS)).toString() != proto::str(SP_ST_OK)) {
        failReader(response);
        return;
    }
    m_result.identity = tagid::fromResponse(response);
    emit logMessage(tagid::describe(m_result.identity));
    if (m_result.identity.sak == u"00"_s) {
        // Type 2: NTAG flow
        const QJsonObject read{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_NTAG_READ)}};
        if (!m_ntag->start(tr("Read OpenSpool tag"), read))
            fail(u"busy"_s, {});
        return;
    }
    const int blocks = m_result.identity.classicBlocks();
    if (blocks == 64 || blocks == 256) {
        MfcNdefJob::Request request;
        request.uid = m_result.identity.uid;
        request.tagBlocks = blocks;
        QString error;
        if (!m_mfc->start(request, &error))
            fail(u"busy"_s, error);
        return;
    }
    fail(proto::str(SP_ERR_WRONG_TAG),
         blocks == 20 ? tr("OmniSpool writes NDEF only on MIFARE Classic 1K and 4K.")
                      : tr("OpenSpool needs an NTAG21x or a MIFARE Classic 1K/4K tag."));
}

void OpenSpoolRead::onNtag(const QJsonObject &response)
{
    const ntag::TagInfo tag = ntag::fromResponse(response);
    if (!tag.isValid()) {
        if (response.isEmpty())
            fail(u"no_answer"_s, {});
        else
            failReader(response);
        return;
    }
    m_result.ntag = tag;
    emit logMessage(ntag::describe(tag));
    bool found = false;
    const QByteArray message = ndef::findTlvMessage(tag.data, &found);
    if (!found || message.isEmpty()) {
        fail(u"no_data"_s, tr("No NDEF data on the tag (empty or not formatted)."));
        return;
    }
    decode(message);
}

void OpenSpoolRead::onMfcFinished(bool ok, const QString &error, const QByteArray &message)
{
    if (!m_running)
        return;
    if (!ok) {
        fail(u"read_failed"_s, error);
        return;
    }
    m_result.protectionKnown = m_mfc->protectionKnown();
    m_result.protection = m_mfc->protection();
    if (m_result.protectionKnown) {
        switch (m_result.protection) {
        case mfc::Protection::None:
            emit logMessage(tr("Protection: none."));
            break;
        case mfc::Protection::Password:
            emit logMessage(tr("Protection: password (key B)."));
            break;
        case mfc::Protection::Lock:
            emit logMessage(tr("Protection: locked (read-only)."));
            break;
        }
    }
    decode(message);
}

void OpenSpoolRead::decode(const QByteArray &message)
{
    QString error;
    if (!openspool::fromNdefMessage(message, &m_result.data, &error)) {
        fail(u"invalid_data"_s, error);
        return;
    }
    const OpenSpoolData &d = m_result.data;
    emit logMessage(tr("OpenSpool data read: %1 %2, #%3, %4-%5 °C.")
                        .arg(d.brand, d.type, d.colorHex)
                        .arg(d.minTemp)
                        .arg(d.maxTemp));
    m_running = false;
    emit finished(true, {});
}

void OpenSpoolRead::fail(const QString &code, const QString &error)
{
    m_result.code = code.isEmpty() ? u"failed"_s : code;
    if (m_result.message.isEmpty())
        m_result.message = error;
    m_running = false;
    emit finished(false, error);
}

void OpenSpoolRead::failReader(const QJsonObject &response)
{
    m_result.message = response.value(proto::str(SP_KEY_ERROR)).toString();
    fail(ReaderConnection::errorCode(response), {});
}

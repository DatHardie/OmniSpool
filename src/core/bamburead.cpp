#include "bamburead.h"

#include "protocol.h"
#include "readeraction.h"
#include "readerconnection.h"

#include <QJsonArray>

using namespace Qt::StringLiterals;

BambuRead::BambuRead(ReaderConnection *connection, BambuDumpStore *store, QObject *parent)
    : QObject(parent)
    , m_connection(connection)
    , m_store(store)
    , m_read(new ReaderAction(connection, u"bambu-read"_s, this))
{
    connect(m_read, &ReaderAction::finished, this, &BambuRead::onRead);
}

bool BambuRead::start(bool save)
{
    if (m_running)
        return false;
    m_result = Result();
    m_save = save;
    const QJsonObject cmd{{proto::str(SP_KEY_CMD), proto::CmdBambuRead}};
    if (!m_read->start(tr("Read Bambu tag"), cmd))
        return false;
    m_running = true;
    emit logMessage(tr("Reading original Bambu tag (keys are derived from the UID) ..."));
    return true;
}

void BambuRead::onRead(const QJsonObject &response)
{
    if (response.isEmpty()) {
        fail(u"no_answer"_s, {});
        return;
    }
    const QString status = response.value(proto::str(SP_KEY_STATUS)).toString();
    if (status == proto::str(SP_ST_ERROR)) {
        // Point to the analysis
        const QString code = ReaderConnection::errorCode(response);
        if (code == proto::str(SP_ERR_READ_FAILED) || code == u"no_data"_s)
            emit hint({Hint::Kind::Analyse, {}});
        failReader(response);
        return;
    }
    m_result.identity = tagid::fromResponse(response);
    BambuDump dump = BambuDump::fromJsonBlocks(response.value(proto::str(SP_KEY_UID)).toString(),
                                               response.value(proto::KeyBlocks).toArray());
    if (status != proto::str(SP_ST_OK) || !dump.isValid()) {
        fail(u"unexpected_reply"_s, tr("Unexpected Bambu response (block data)."));
        return;
    }
    // Key A reads back as 00
    if (const int filled = dump.addDerivedKeys(); filled > 0)
        emit logMessage(tr("Key A derived from the UID for %1 of 16 sectors (not readable "
                           "from the tag).")
                            .arg(filled));
    m_result.dump = dump;
    if (m_store) {
        // Never overwrite a valid stored dump
        const BambuDump stored = m_store->readDump(dump.uid);
        if (stored.isValid()) {
            const bool same = BambuDump::sameClone(stored, dump);
            m_result.dump = same ? stored : dump; // stored file keeps key B
            m_result.stored = same ? Stored::AlreadyStored : Stored::Differs;
            emit logMessage(same ? tr("Dump %1 is already stored; the stored file with all keys "
                                      "is used.")
                                       .arg(dump.uid)
                                 : tr("Warning: the tag differs from the stored dump %1; the "
                                      "stored file is kept.")
                                       .arg(dump.uid));
        } else if (m_save) {
            if (m_store->saveScan(dump, &m_result.path)) {
                m_result.stored = Stored::Saved;
                emit logMessage(tr("Dump saved: %1").arg(m_result.path));
            } else {
                m_result.stored = Stored::SaveFailed;
                emit logMessage(tr("Dump could not be saved in %1.").arg(m_store->scanDir()));
            }
        }
    }
    m_running = false;
    emit finished(true, {});
}

void BambuRead::fail(const QString &code, const QString &error)
{
    m_result.code = code.isEmpty() ? u"failed"_s : code;
    if (m_result.message.isEmpty())
        m_result.message = error;
    m_running = false;
    emit finished(false, error);
}

void BambuRead::failReader(const QJsonObject &response)
{
    m_result.message = response.value(proto::str(SP_KEY_ERROR)).toString();
    fail(ReaderConnection::errorCode(response), {});
}

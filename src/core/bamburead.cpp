#include "bamburead.h"

#include "corebridge.h"
#include "readeraction.h"

using namespace Qt::StringLiterals;

BambuRead::BambuRead(ReaderConnection *connection, BambuDumpStore *store, QObject *parent)
    : QObject(parent)
    , m_store(store)
    , m_read(new ReaderAction(connection, u"bambu-read"_s, this))
    , m_flow(corebridge::hmacSha256)
{
    connect(m_read, &ReaderAction::finished, this, [this](const QJsonObject &response) {
        proceed(response.isEmpty() ? m_flow.noAnswer() : m_flow.reply(corebridge::toReply(response)));
    });
}

bool BambuRead::start(bool save)
{
    if (m_running)
        return false;
    m_result = Result();
    m_save = save;
    const osc::FlowNext first = m_flow.start();
    if (!m_read->start(corebridge::toQString(first.description), corebridge::toQJsonObject(first.command)))
        return false;
    m_running = true;
    for (const osc::Text &text : first.logStarted)
        emit logMessage(corebridge::toQString(text));
    return true;
}

void BambuRead::proceed(const osc::FlowNext &next)
{
    for (const osc::Text &text : next.log)
        emit logMessage(corebridge::toQString(text));
    m_result.identity = tagid::fromCore(m_flow.identity());
    m_result.code = corebridge::orNull(next.code);
    m_result.message = corebridge::orNull(next.message);
    const bool ok = next.kind == osc::FlowNext::Kind::Finished;
    if (ok) {
        const osc::bambu::Dump &dump = m_flow.dump();
        m_result.dump = {corebridge::fromStd(dump.uid), corebridge::toQByteArray(dump.data)};
        if (m_store)
            keepDump();
    } else if (next.hint == osc::FlowNext::Hint::Analyse) {
        emit hint({Hint::Kind::Analyse, {}});
    }
    m_running = false;
    emit finished(ok, next.readerError ? QString() : m_result.message);
}

void BambuRead::keepDump()
{
    const BambuDump dump = m_result.dump;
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

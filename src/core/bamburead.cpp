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
    if (!m_read->start(corebridge::toQString(first.description), corebridge::toQJsonObject(first.command), 0,
                       corebridge::toQStringList(first.quiet)))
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
    m_result.code = corebridge::fromStd(next.code);
    m_result.message = corebridge::toQString(next.message);
    const bool ok = next.kind == osc::FlowNext::Kind::Finished;
    if (ok) {
        const osc::bambu::Dump &dump = m_flow.dump();
        m_result.dump = {corebridge::fromStd(dump.uid), corebridge::toQByteArray(dump.data)};
        if (m_store)
            keepDump();
    } else {
        if (!next.readerError && !m_result.message.isEmpty())
            emit logMessage(m_result.message);
        if (next.hint == osc::FlowNext::Hint::Analyse) // beside the message
            emit hint({Hint::Kind::Analyse, {}});
    }
    m_running = false;
    emit finished(ok);
}

void BambuRead::keepDump()
{
    using osc::bambu::Keep;
    const osc::bambu::Dump &dump = m_flow.dump();
    BambuDump stored;
    const osc::bambu::Found found = m_store->find(m_result.dump.uid, &stored);
    const Keep keep = osc::bambu::keep(found, {dump.uid, corebridge::toBytes(stored.data)}, dump);
    if (keep == Keep::Stored || keep == Keep::Differs) {
        if (keep == Keep::Stored)
            m_result.dump = stored; // the stored file keeps key B
        m_result.stored = keep == Keep::Stored ? Stored::AlreadyStored : Stored::Differs;
        emit logMessage(corebridge::toQString(osc::bambu::keepText(keep, dump.uid)));
    } else if (!m_save) {
        return;
    } else if (keep == Keep::Unusable) {
        m_result.stored = Stored::SaveFailed;
        emit logMessage(corebridge::toQString(osc::bambu::keepText(keep, dump.uid)));
    } else if (m_store->saveScan(m_result.dump, &m_result.path)) {
        m_result.stored = Stored::Saved;
        emit logMessage(tr("Tag saved: %1").arg(m_result.path));
    } else {
        m_result.stored = Stored::SaveFailed;
        emit logMessage(corebridge::toQString(osc::bambu::notSavedText(corebridge::toStd(m_store->scanDir()))));
    }
}

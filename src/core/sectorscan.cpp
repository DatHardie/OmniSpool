#include "sectorscan.h"

#include "bambudumpstore.h"
#include "corebridge.h"
#include "protocol.h"
#include "readeraction.h"
#include "readerconnection.h"
#include "tagidentity.h"
#include "writecheck.h"
#include "writegate.h"

using namespace Qt::StringLiterals;

SectorScan::SectorScan(ReaderConnection *connection, QObject *parent)
    : QObject(parent)
    , m_connection(connection)
    , m_gate(new WriteGate(connection, nullptr, this))
    , m_scan(new ReaderAction(connection, u"scan"_s, this))
{
    connect(m_gate, &WriteGate::logMessage, this, &SectorScan::logMessage);
    connect(m_gate, &WriteGate::refused, this, [this](const QString &text) {
        if (!m_running)
            return;
        // The reader's code for other tags
        m_result.code = m_gate->code() == QLatin1StringView(osc::gate::Refused) ? proto::str(SP_ERR_WRONG_TAG) : m_gate->code();
        m_result.message = text;
        m_running = false;
        emit finished(false, {});
    });
    connect(m_scan, &ReaderAction::finished, this, &SectorScan::onScanned);
}

bool SectorScan::start()
{
    if (m_running)
        return false;
    m_result = Result();
    const auto check = [](const taganalysis::Report &report) {
        return corebridge::shown(writecheck::sectorScan(report));
    };
    if (!m_gate->start(tr("Sector scan"), check, [this] { onCleared(); }))
        return false;
    m_running = true;
    return true;
}

void SectorScan::onCleared()
{
    if (!m_running)
        return;
    const tagid::Identity identity = m_gate->report().identity;
    m_result.identity = identity;
    QString keys;
    // Bambu keys A of sectors 0-15: 1K tags only
    const QByteArray uid = identity.classicBlocks() == 64 ? QByteArray::fromHex(identity.uid.toLatin1()) : QByteArray();
    for (const QByteArray &k : BambuDump::deriveKeysA(uid))
        keys += QString::fromLatin1(k.toHex().toUpper());
    if (!keys.isEmpty())
        emit logMessage(tr("Trying the Bambu keys derived from UID %1 first.").arg(identity.uid));
    emit logMessage(WriteGate::keepTagHint());
    if (!sendScan(keys)) {
        m_result.code = u"busy"_s;
        m_running = false;
        emit finished(false, {});
    }
}

bool SectorScan::sendScan(const QString &keys)
{
    // Writes blocks back: only on the checked tag
    QJsonObject cmd{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_SCAN)},
                    {proto::str(SP_KEY_UID), m_gate->report().identity.uid}};
    if (!keys.isEmpty())
        cmd.insert(proto::str(SP_KEY_KEYS), keys);
    m_result.keysSent = !keys.isEmpty();
    return m_scan->start(tr("Sector scan"), cmd);
}

void SectorScan::onScanned(const QJsonObject &response)
{
    if (response.isEmpty()
        || response.value(proto::str(SP_KEY_STATUS)).toString() == proto::str(SP_ST_ERROR)) {
        fail(response);
        return;
    }
    m_result.response = response;
    m_running = false;
    emit finished(true, {});
}

void SectorScan::fail(const QJsonObject &response)
{
    m_result.code = response.isEmpty() ? u"no_answer"_s : ReaderConnection::errorCode(response);
    if (m_result.code.isEmpty())
        m_result.code = u"failed"_s;
    m_result.message = ReaderConnection::shownError(response);
    m_running = false;
    emit finished(false, {});
}

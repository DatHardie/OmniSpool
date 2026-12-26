#include "sectorscan.h"

#include "corebridge.h"
#include "protocol.h"
#include "readeraction.h"
#include "readerconnection.h"
#include "tagidentity.h"
#include "writegate.h"

#include <OscSectorScan.h>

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
        return osc::sectorscan::check(taganalysis::toCore(report));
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
    m_result.identity = m_gate->report().identity;
    const osc::sectorscan::Start scan =
        osc::sectorscan::start(tagid::toCore(m_result.identity), corebridge::hmacSha256);
    for (const osc::Text &line : scan.log)
        emit logMessage(corebridge::toQString(line));
    m_result.keysSent = scan.keysSent;
    if (!m_scan->start(tr("Sector scan"), corebridge::toQJsonObject(scan.command))) {
        m_result.code = u"busy"_s;
        m_running = false;
        emit finished(false, {});
    }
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

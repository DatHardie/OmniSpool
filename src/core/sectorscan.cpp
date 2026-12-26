#include "sectorscan.h"

#include "corebridge.h"
#include "frontend.h"
#include "protocol.h"
#include "readeraction.h"
#include "readerconnection.h"
#include "tagidentity.h"
#include "writegate.h"

#include <OscSectorScan.h>

#include <QCoreApplication>
#include <QPointer>

using namespace Qt::StringLiterals;

SectorScan::SectorScan(ReaderConnection *connection, Asker *asker, QObject *parent)
    : QObject(parent)
    , m_connection(connection)
    , m_asker(asker)
    , m_gate(new WriteGate(connection, nullptr, this))
    , m_scan(new ReaderAction(connection, u"scan"_s, this))
{
    connect(m_gate, &WriteGate::logMessage, this, &SectorScan::logMessage);
    connect(m_gate, &WriteGate::refused, this, [this](const QString &text) {
        if (!m_running)
            return;
        m_result.code = m_gate->code();
        m_result.message = text;
        m_running = false;
        emit finished(false);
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
    QPointer<SectorScan> self(this);
    m_asker->ask(corebridge::toQuestion(osc::sectorscan::question()), [self](bool yes) {
        if (!self || !self->m_running)
            return;
        if (yes)
            return self->scan();
        self->m_result.code = proto::str(osc::code::Declined);
        self->m_result.message = QCoreApplication::translate("BambuClone", "Cancelled.");
        self->m_running = false;
        emit self->finished(false);
    });
}

void SectorScan::scan()
{
    m_result.identity = m_gate->report().identity;
    const osc::sectorscan::Start scan =
        osc::sectorscan::start(tagid::toCore(m_result.identity), corebridge::hmacSha256);
    for (const osc::Text &line : scan.log)
        emit logMessage(corebridge::toQString(line));
    m_result.keysSent = scan.keysSent;
    if (!m_scan->start(tr("Sector scan"), corebridge::toQJsonObject(scan.command))) {
        // Unplugged while the question was open
        m_result.code = proto::str(m_connection->isOpen() ? SP_ERR_BUSY : osc::code::NoAnswer);
        m_result.message = m_connection->blockedMessage();
        m_running = false;
        emit finished(false);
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
    emit finished(true);
}

void SectorScan::fail(const QJsonObject &response)
{
    m_result.code = response.isEmpty() ? QString(proto::str(osc::code::NoAnswer)) : ReaderConnection::errorCode(response);
    if (m_result.code.isEmpty())
        m_result.code = proto::str(osc::code::Failed);
    m_result.message = ReaderConnection::shownError(response);
    m_running = false;
    emit finished(false);
}

#include "tigertagread.h"

#include "corebridge.h"
#include "readerconnection.h"
#include "taganalyzer.h"

#include <OscTigerTagFlow.h>

using namespace Qt::StringLiterals;

TigerTagRead::TigerTagRead(ReaderConnection *connection, QObject *parent)
    : QObject(parent)
    , m_analyzer(new TagAnalyzer(connection, nullptr, this))
{
    m_analyzer->setProcessName(tr("TigerTag: read the tag"));
    connect(m_analyzer, &TagAnalyzer::finished, this, &TigerTagRead::onAnalysed);
}

bool TigerTagRead::start()
{
    if (isRunning())
        return false;
    m_result = Result();
    if (!m_analyzer->start(&m_result.message)) {
        m_result.code = proto::str(SP_ERR_BUSY);
        return false;
    }
    emit logMessage(tr("Reading the tag ... (place the tag on the reader)"));
    return true;
}

bool TigerTagRead::isRunning() const
{
    return m_analyzer->isRunning();
}

void TigerTagRead::onAnalysed(bool ok, const QString &error)
{
    m_result.report = m_analyzer->report();
    if (!ok) {
        m_result.code = m_analyzer->errorCode();
        if (m_result.code.isEmpty())
            m_result.code = proto::str(osc::code::Failed);
        m_result.message = error;
    } else {
        const osc::tigertag::Reading reading = osc::tigertag::read(taganalysis::toCore(m_result.report));
        m_result.code = corebridge::fromStd(reading.code);
        m_result.message = corebridge::toQString(reading.message);
    }
    if (!m_result.message.isEmpty())
        emit logMessage(m_result.message);
    emit finished(m_result.code.isEmpty());
}

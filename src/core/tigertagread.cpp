#include "tigertagread.h"
#include "protocol.h"
#include "readerconnection.h"
#include "taganalyzer.h"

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
        m_result.code = u"busy"_s;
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
        m_result.code = m_analyzer->errorCode().isEmpty() ? u"failed"_s : m_analyzer->errorCode();
        m_result.message = error;
    } else if (m_result.report.family != taganalysis::Family::Ntag && m_result.report.type2.isEmpty()) {
        m_result.code = proto::str(SP_ERR_WRONG_TAG);
        m_result.message = tr("TigerTags are NFC Forum Type 2 tags such as NTAG213.");
    } else if (m_result.report.content != taganalysis::Content::TigerTag) {
        m_result.code = u"no_data"_s;
        m_result.message = tr("The tag holds no TigerTag data.");
    }
    if (!m_result.message.isEmpty())
        emit logMessage(m_result.message);
    emit finished(m_result.code.isEmpty());
}

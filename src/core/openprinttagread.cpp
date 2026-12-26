#include "openprinttagread.h"

#include "corebridge.h"
#include "openprinttagwrite.h"
#include "protocol.h"
#include "readerconnection.h"
#include "tagreport.h"
#include "taganalyzer.h"

#include <QJsonArray>
#include <QJsonDocument>

using namespace Qt::StringLiterals;

OpenPrintTagRead::OpenPrintTagRead(ReaderConnection *connection, QObject *parent)
    : QObject(parent)
    , m_connection(connection)
    , m_analyzer(new TagAnalyzer(connection, nullptr, this))
{
    m_analyzer->setProcessName(tr("OpenPrintTag: read the tag"));
    connect(m_analyzer, &TagAnalyzer::finished, this, &OpenPrintTagRead::onAnalysed);
}

bool OpenPrintTagRead::start()
{
    if (isRunning())
        return false;
    m_result = Result();
    if (const QString reason = m_connection->readerInfo().noNfcV(); !reason.isEmpty()) {
        m_result.code = proto::str(SP_ERR_NOT_SUPPORTED);
        m_result.message = reason;
        emit logMessage(reason);
        return false;
    }
    if (!m_analyzer->start(&m_result.message)) {
        m_result.code = proto::str(SP_ERR_BUSY);
        return false;
    }
    emit logMessage(tr("Reading the tag ... (place the tag on the reader)"));
    return true;
}

bool OpenPrintTagRead::isRunning() const
{
    return m_analyzer->isRunning();
}

void OpenPrintTagRead::onAnalysed(bool ok, const QString &error)
{
    if (!ok) {
        end(m_analyzer->errorCode().isEmpty() ? QString(proto::str(osc::code::Failed)) : m_analyzer->errorCode(), error);
        return;
    }
    m_result.report = m_analyzer->report();
    const osc::opt::Reading reading =
        osc::opt::read(opt::Spec::shipped().core(), taganalysis::toCore(m_result.report));
    m_result.record = opt::fromCore(reading.record);
    m_result.protection = opt::protectionJson(reading.protection);
    for (opt::Region region : osc::opt::AllRegions) {
        if (!reading.code.empty())
            break;
        const auto &data = reading.data[int(region)];
        m_result.data.insert(opt::regionName(region),
                             data ? QJsonValue(opt::fromCore(*data)) : QJsonValue(QJsonValue::Null));
        if (const auto &unknown = reading.unknown[int(region)]; !unknown.empty())
            m_result.unknown.insert(opt::regionName(region), opt::fromCore(unknown));
    }
    m_result.invalid = corebridge::toQStringList(reading.invalid);
    end(corebridge::fromStd(reading.code), corebridge::toQString(reading.message));
}

void OpenPrintTagRead::end(const QString &code, const QString &text)
{
    m_result.code = code;
    if (!code.isEmpty())
        m_result.message = text;
    if (!text.isEmpty())
        emit logMessage(text);
    emit finished(code.isEmpty());
}

QJsonObject OpenPrintTagRead::json(const Result &result)
{
    const opt::Record &r = result.record;
    const QJsonObject main = result.data.value(u"main"_s).toObject();
    QJsonObject regions;
    for (opt::Region region : {opt::Region::Meta, opt::Region::Main, opt::Region::Aux}) {
        const opt::Area &a = r.area(region);
        regions.insert(opt::regionName(region),
                       !a.present ? QJsonValue(QJsonValue::Null)
                                  : QJsonObject{{u"offset"_s, a.offset},
                                                {u"size"_s, a.size > 0 ? QJsonValue(a.size)
                                                                       : QJsonValue(QJsonValue::Null)},
                                                {u"used"_s, a.section.corrupt ? QJsonValue(QJsonValue::Null)
                                                                              : QJsonValue(a.section.used)}});
    }
    return {{u"tag"_s, tagreport::identityJson(result.report.identity)},
            {u"data"_s, result.data},
            {u"unknown_fields"_s, result.unknown},
            {u"uuids"_s, opt::uuids(main, result.report.identity.uid)},
            {u"uri"_s, r.uri.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(r.uri)},
            {u"regions"_s, regions},
            {u"protection"_s, result.protection}};
}

QStringList OpenPrintTagRead::lines(const Result &result)
{
    QStringList out;
    for (const QString &region : {u"main"_s, u"aux"_s}) {
        const QJsonObject o = result.data.value(region).toObject();
        if (o.isEmpty())
            continue;
        out << region + u':';
        for (auto it = o.begin(); it != o.end(); ++it) {
            const QJsonValue v = it.value();
            const QString text = v.isString() ? v.toString()
                : QString::fromUtf8(QJsonDocument(QJsonArray{v}).toJson(QJsonDocument::Compact))
                      .mid(1).chopped(1);
            out << u"  %1: %2"_s.arg(it.key(), text);
        }
    }
    if (!result.record.uri.isEmpty())
        out << u"uri: "_s + result.record.uri;
    return out;
}

#include "openprinttagread.h"

#include "openprinttagwrite.h"
#include "protocol.h"
#include "tagreport.h"
#include "taganalyzer.h"

#include <QJsonArray>
#include <QJsonDocument>

using namespace Qt::StringLiterals;

OpenPrintTagRead::OpenPrintTagRead(ReaderConnection *connection, QObject *parent)
    : QObject(parent)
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
    if (!m_analyzer->start(&m_result.message)) {
        m_result.code = u"busy"_s;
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
        fail(m_analyzer->errorCode(), error);
        return;
    }
    m_result.report = m_analyzer->report();
    const taganalysis::Report &report = m_result.report;
    if (report.family != taganalysis::Family::Type5) {
        fail(proto::str(SP_ERR_WRONG_TAG),
             tr("OpenPrintTag needs an NFC-V tag (ISO 15693): %1").arg(tagid::describe(report.identity)));
        return;
    }
    if (!report.type5.isRead()) {
        fail(proto::str(SP_ERR_READ_FAILED), tr("The memory of the tag could not be read."));
        return;
    }
    m_result.protection = opt::protectionOf(report);
    m_result.record = opt::parseTag(report.type5.data(report.identity.uid));
    const opt::Record &r = m_result.record;
    if (!r.found) {
        fail(u"no_data"_s, r.error.isEmpty() ? tr("No OpenPrintTag data on the tag.") : r.error);
        return;
    }
    if (r.main.section.corrupt) {
        fail(u"invalid_data"_s, tr("The main section of the OpenPrintTag data is damaged."));
        return;
    }
    const opt::Spec &spec = opt::Spec::shipped();
    for (opt::Region region : {opt::Region::Meta, opt::Region::Main, opt::Region::Aux}) {
        const opt::Area &a = r.area(region);
        if (!a.present) {
            m_result.data.insert(opt::regionName(region), QJsonValue::Null);
            continue;
        }
        QJsonObject unknown;
        m_result.data.insert(opt::regionName(region), opt::toJson(spec, region, a.section, &unknown));
        if (!unknown.isEmpty())
            m_result.unknown.insert(opt::regionName(region), unknown);
    }
    const QJsonObject main = m_result.data.value(u"main"_s).toObject();
    //: %1 = brand, %2 = material name
    emit logMessage(tr("OpenPrintTag data read: %1 %2.")
                        .arg(main.value(u"brand_name"_s).toString(),
                             main.value(u"material_name"_s).toString()));
    emit finished(true);
}

void OpenPrintTagRead::fail(const QString &code, const QString &text)
{
    m_result.code = code.isEmpty() ? u"failed"_s : code;
    m_result.message = text;
    if (!text.isEmpty())
        emit logMessage(text);
    emit finished(false);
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
                                                {u"size"_s, a.size},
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

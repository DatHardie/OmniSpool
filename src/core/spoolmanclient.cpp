#include "spoolmanclient.h"

#include "corebridge.h"

#include <OscSpoolmanJson.h>

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace spoolman = osc::spoolman;

namespace {

using corebridge::Value;

template <typename Entry>
bool readList(const osc::Bytes &json, bool (*read)(const Value &, Entry *), std::vector<Entry> *out)
{
    const QJsonDocument doc = QJsonDocument::fromJson(corebridge::toQByteArray(json));
    return spoolman::json::readList(Value(doc.array()), read, out) && doc.isArray();
}

// Already translated
osc::Text plainText(const QString &text)
{
    return text.isEmpty() ? osc::Text() : osc::Text("", "%1").arg(corebridge::toStd(text));
}

} // namespace

SpoolmanClient::SpoolmanClient(QObject *parent)
    : QObject(parent)
    , m_nam(new QNetworkAccessManager(this))
{
}

QUrl SpoolmanClient::serverUrl(const QString &text, QString *error)
{
    // Never echo the text: may hold passwords
    const auto fail = [error](const QString &message) {
        if (error)
            *error = message;
        return QUrl();
    };
    if (const osc::Text problem = spoolman::serverProblem(corebridge::toStd(text)); !problem.isEmpty())
        return fail(corebridge::toQString(problem));
    const QUrl url(text.trimmed(), QUrl::StrictMode);
    if (!url.isValid() || url.host().isEmpty())
        return fail(corebridge::toQString(spoolman::badServer()));

    QString path = url.path();
    while (path.endsWith(u'/'))
        path.chop(1);
    QUrl result;
    result.setScheme(url.scheme().toLower());
    result.setHost(url.host());
    result.setPort(url.port());
    result.setPath(path);
    return result;
}

bool SpoolmanClient::supportsTags(const QString &version)
{
    return spoolman::supportsTags(corebridge::toStd(version));
}

QString SpoolmanClient::minimumVersion()
{
    return corebridge::fromStd(spoolman::minimumVersion());
}

QString SpoolmanClient::normalizeUid(const QString &uid)
{
    return corebridge::fromStd(spoolman::normalizeUid(corebridge::toStd(uid.toUpper())));
}

spoolman::Parser SpoolmanClient::parser()
{
    return {corebridge::parseJsonObject,
            [](const osc::Bytes &json, std::vector<spoolman::Spool> *spools) {
                return readList(json, spoolman::json::readSpool<Value>, spools);
            },
            [](const osc::Bytes &json, std::vector<spoolman::Filament> *filaments) {
                return readList(json, spoolman::json::readFilament<Value>, filaments);
            },
            [](const osc::Bytes &json, std::vector<spoolman::Spool> *spools,
               std::vector<spoolman::Filament> *filaments) {
                const QJsonDocument doc = QJsonDocument::fromJson(corebridge::toQByteArray(json));
                return spoolman::json::readScan(Value(doc.object()), spools, filaments);
            },
            [](const osc::Bytes &json, std::vector<spoolman::Filament> *filaments) {
                return readList(json, spoolman::json::readCatalog<Value>, filaments);
            }};
}

QList<SpoolmanSpool> SpoolmanClient::fromCore(const std::vector<spoolman::Spool> &spools)
{
    using corebridge::fromStd;
    QList<SpoolmanSpool> list;
    for (const spoolman::Spool &s : spools)
        list.append({s.id, s.filamentId, fromStd(s.filament), fromStd(s.vendor), fromStd(s.material),
                     fromStd(s.colorHex), s.remainingWeight, s.fullWeight, s.archived, corebridge::toQStringList(s.tags),
                     corebridge::fromStd(s.firstColor()), s});
    return list;
}

QList<SpoolmanFilament> SpoolmanClient::fromCore(const std::vector<spoolman::Filament> &filaments)
{
    using corebridge::fromStd;
    QList<SpoolmanFilament> list;
    for (const spoolman::Filament &f : filaments)
        list.append({f.id, fromStd(f.name), fromStd(f.vendor), fromStd(f.material), fromStd(f.colorHex),
                     corebridge::toQStringList(f.tags)});
    return list;
}

bool SpoolmanClient::setServer(const QString &text, QString *error)
{
    m_server = serverUrl(text, error);
    return m_server.isValid();
}

void SpoolmanClient::setUser(const QString &user)
{
    m_user = user;
}

void SpoolmanClient::setPassword(const QString &password)
{
    m_password = password;
}

void SpoolmanClient::setTimeout(int milliseconds)
{
    m_timeoutMs = milliseconds;
}

void SpoolmanClient::exchange(const spoolman::Request &r, Answered answered)
{
    QUrl url = m_server;
    url.setPath(m_server.path() + corebridge::fromStd(r.path));
    if (!r.query.empty())
        url.setQuery(corebridge::fromStd(r.query));
    QNetworkRequest request(url);
    request.setTransferTimeout(m_timeoutMs);
    // A redirect could carry the password elsewhere
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::ManualRedirectPolicy);
    request.setRawHeader("Accept"_ba, "application/json"_ba);
    if (!m_user.isEmpty()) {
        const QByteArray token = QString(m_user + u':' + m_password).toUtf8().toBase64();
        request.setRawHeader("Authorization"_ba, "Basic "_ba + token);
    }
    if (!r.body.empty())
        request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json"_ba);
    QNetworkReply *reply = m_nam->sendCustomRequest(request, QByteArray::fromStdString(r.verb),
                                                    QByteArray::fromStdString(r.body));
    limitReply(reply, m_maxReply);
    connect(reply, &QNetworkReply::finished, this, [this, reply, answered] {
        reply->deleteLater();
        const QNetworkReply::NetworkError error = reply->error();
        const QVariant status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute);
        spoolman::Response response;
        if (!isTooLong(reply)
            && (error == QNetworkReply::OperationCanceledError || error == QNetworkReply::TimeoutError)) {
            response.kind = spoolman::Response::Kind::Timeout;
            response.detail = plainText(u"%1"_s.arg(m_timeoutMs / 1000.0));
        } else if (!status.isValid()) {
            response.detail = plainText(reply->errorString());
        } else {
            response.kind = spoolman::Response::Kind::Answer;
            response.status = status.toInt();
            // An aborted reply is closed
            response.body = corebridge::toBytes(reply->isOpen() ? reply->readAll() : QByteArray());
            response.location = corebridge::toStd(QString::fromUtf8(reply->rawHeader("Location"_ba)));
            response.detail = plainText(reply->attribute(QNetworkRequest::HttpReasonPhraseAttribute).toString());
        }
        answered(response);
    });
}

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

// For OscSpoolmanJson.h
class Value
{
public:
    explicit Value(QJsonValue value) : m_value(std::move(value)) {}

    bool isAbsent() const { return m_value.isUndefined() || m_value.isNull(); }
    bool isObject() const { return m_value.isObject(); }
    bool isArray() const { return m_value.isArray(); }
    bool isString() const { return m_value.isString(); }
    bool isNumber() const { return m_value.isDouble(); }
    bool isBool() const { return m_value.isBool(); }
    Value at(const char *key) const { return Value(m_value[QLatin1StringView(key)]); }
    std::string text() const { return corebridge::toStd(m_value.toString()); }
    double number() const { return m_value.toDouble(); }
    bool boolean() const { return m_value.toBool(); }
    template <typename Each>
    bool each(Each each) const
    {
        const QJsonArray values = m_value.toArray();
        return std::all_of(values.begin(), values.end(), [&each](const QJsonValue &v) { return each(Value(v)); });
    }

private:
    QJsonValue m_value;
};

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
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty())
        return fail(tr("Enter the address of the Spoolman server."));
    const QUrl url(trimmed, QUrl::StrictMode);
    const QString scheme = url.scheme().toLower();
    if (!url.isValid() || (scheme != "http"_L1 && scheme != "https"_L1) || url.host().isEmpty())
        return fail(tr("The server address must start with http:// or https:// and name a host."));
    if (!url.userInfo().isEmpty())
        return fail(tr("Enter the user name and password in their own fields, not in the "
                       "server address."));
    if (url.hasQuery() || url.hasFragment())
        return fail(tr("The server address must not contain \"?\" or \"#\"."));

    QString path = url.path();
    while (path.endsWith(u'/'))
        path.chop(1);
    QUrl result;
    result.setScheme(scheme);
    result.setHost(url.host());
    result.setPort(url.port());
    result.setPath(path);
    return result;
}

bool SpoolmanClient::versionAtLeast(const QString &version, int major, int minor, int patch)
{
    return spoolman::versionAtLeast(corebridge::toStd(version), major, minor, patch);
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
    return corebridge::orNull(spoolman::normalizeUid(corebridge::toStd(uid.toUpper())));
}

QList<SpoolmanSpool> SpoolmanClient::parseSpools(const QByteArray &json, bool *ok)
{
    std::vector<spoolman::Spool> spools;
    *ok = parser().spools(corebridge::toBytes(json), &spools);
    return fromCore(spools);
}

QList<SpoolmanFilament> SpoolmanClient::parseFilaments(const QByteArray &json, bool *ok)
{
    std::vector<spoolman::Filament> filaments;
    *ok = parser().filaments(corebridge::toBytes(json), &filaments);
    return fromCore(filaments);
}

spoolman::Parser SpoolmanClient::parser()
{
    return {corebridge::parseJsonObject,
            [](const osc::Bytes &json, std::vector<spoolman::Spool> *spools) {
                return readList(json, spoolman::json::readSpool<Value>, spools);
            },
            [](const osc::Bytes &json, std::vector<spoolman::Filament> *filaments) {
                return readList(json, spoolman::json::readFilament<Value>, filaments);
            }};
}

QList<SpoolmanSpool> SpoolmanClient::fromCore(const std::vector<spoolman::Spool> &spools)
{
    using corebridge::fromStd;
    QList<SpoolmanSpool> list;
    for (const spoolman::Spool &s : spools)
        list.append({s.id, s.filamentId, fromStd(s.filament), fromStd(s.vendor), fromStd(s.material),
                     fromStd(s.colorHex), s.remainingWeight, s.archived, corebridge::toQStringList(s.tags)});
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
    connect(reply, &QNetworkReply::finished, this, [this, reply, answered] {
        reply->deleteLater();
        const QNetworkReply::NetworkError error = reply->error();
        const QVariant status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute);
        spoolman::Response response;
        if (error == QNetworkReply::OperationCanceledError || error == QNetworkReply::TimeoutError) {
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

void SpoolmanClient::run(const std::shared_ptr<Job> &job, const Job::Next &next, const Done &done)
{
    for (const osc::Text &text : next.log)
        emit logMessage(corebridge::toQString(text));
    if (next.finished) {
        const spoolman::Result &r = job->result();
        done({r.error, r.httpStatus, corebridge::toQString(r.message), r.holder});
        return;
    }
    if (!m_server.isValid()) {
        done({Error::Input, 0, tr("Enter the address of the Spoolman server."), {}});
        return;
    }
    exchange(next.request, [this, job, done](const spoolman::Response &response) {
        run(job, job->answered(response), done);
    });
}

void SpoolmanClient::checkServer(InfoDone done)
{
    const auto job = std::make_shared<Job>(parser());
    run(job, job->check(), [job, done](const Result &r) { done(r, corebridge::fromStd(job->version())); });
}

void SpoolmanClient::fetchSpools(bool withArchived, SpoolsDone done)
{
    const auto job = std::make_shared<Job>(parser());
    run(job, job->fetchSpools(withArchived), [job, done](const Result &r) { done(r, fromCore(job->spools())); });
}

void SpoolmanClient::findSpoolsByTag(const QString &uid, SpoolsDone done)
{
    const auto job = std::make_shared<Job>(parser());
    run(job, job->findSpools(corebridge::toStd(uid)),
        [job, done](const Result &r) { done(r, fromCore(job->spools())); });
}

void SpoolmanClient::findFilamentsByTag(const QString &uid, FilamentsDone done)
{
    const auto job = std::make_shared<Job>(parser());
    run(job, job->findFilaments(corebridge::toStd(uid)),
        [job, done](const Result &r) { done(r, fromCore(job->filaments())); });
}

void SpoolmanClient::linkTag(int spoolId, const QString &uid, const QString &format, Done done)
{
    const auto job = std::make_shared<Job>(parser());
    run(job, job->link(spoolId, corebridge::toStd(uid), corebridge::toStd(format)), done);
}

void SpoolmanClient::moveTag(const Holder &from, int spoolId, const QString &uid,
                             const QString &format, Done done)
{
    const auto job = std::make_shared<Job>(parser());
    run(job, job->move(from, spoolId, corebridge::toStd(uid), corebridge::toStd(format)), done);
}

void SpoolmanClient::unlinkTags(int spoolId, const QStringList &uids, Done done)
{
    const auto job = std::make_shared<Job>(parser());
    run(job, job->unlink(spoolId, corebridge::toStrings(uids)), done);
}

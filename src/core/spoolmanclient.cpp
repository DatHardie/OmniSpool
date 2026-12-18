#include "spoolmanclient.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>

#include <array>
#include <limits>

using namespace Qt::StringLiterals;

namespace {

const auto ApiPath = "/api/v1"_L1;
// Column size in Spoolman (spoolman/tags/__init__.py)
constexpr qsizetype MaxUidHexDigits = 64;

// Positive integer id, otherwise 0
int positiveId(const QJsonValue &value)
{
    if (!value.isDouble())
        return 0;
    const qint64 id = value.toInteger(0);
    return id > 0 && id <= std::numeric_limits<int>::max() ? int(id) : 0;
}

// Missing or null is empty; other types fail
bool optionalString(const QJsonObject &object, QLatin1StringView key, QString *out)
{
    const QJsonValue value = object.value(key);
    if (value.isUndefined() || value.isNull()) {
        out->clear();
        return true;
    }
    if (!value.isString())
        return false;
    *out = value.toString();
    return true;
}

bool isAbsent(const QJsonValue &value)
{
    return value.isUndefined() || value.isNull();
}

bool parseVendor(const QJsonObject &filament, QString *out)
{
    const QJsonValue vendor = filament.value("vendor"_L1);
    if (isAbsent(vendor)) {
        out->clear();
        return true;
    }
    return vendor.isObject() && optionalString(vendor.toObject(), "name"_L1, out);
}

bool parseTags(const QJsonValue &tags, QStringList *out)
{
    out->clear();
    if (isAbsent(tags))
        return true;
    if (!tags.isArray())
        return false;
    for (const QJsonValue &tag : tags.toArray()) {
        const QJsonValue uid = tag.toObject().value("uid"_L1);
        if (!uid.isString())
            return false;
        out->append(uid.toString());
    }
    return true;
}

// One color, else the multi-color list
bool parseColor(const QJsonObject &filament, QString *color)
{
    QString multiColor;
    if (!optionalString(filament, "color_hex"_L1, color)
        || !optionalString(filament, "multi_color_hexes"_L1, &multiColor))
        return false;
    if (color->isEmpty())
        *color = multiColor;
    return true;
}

bool parseFilament(const QJsonValue &value, SpoolmanFilament *filament)
{
    if (!value.isObject())
        return false;
    const QJsonObject o = value.toObject();
    filament->id = positiveId(o.value("id"_L1));
    return filament->id != 0 && optionalString(o, "name"_L1, &filament->name)
        && optionalString(o, "material"_L1, &filament->material)
        && parseColor(o, &filament->colorHex)
        && parseVendor(o, &filament->vendor) && parseTags(o.value("tags"_L1), &filament->tags);
}

bool parseSpool(const QJsonValue &value, SpoolmanSpool *spool)
{
    if (!value.isObject())
        return false;
    const QJsonObject o = value.toObject();
    spool->id = positiveId(o.value("id"_L1));
    if (spool->id == 0)
        return false;

    const QJsonValue filament = o.value("filament"_L1);
    if (!isAbsent(filament)) {
        if (!filament.isObject())
            return false;
        const QJsonObject f = filament.toObject();
        spool->filamentId = positiveId(f.value("id"_L1));
        if (!optionalString(f, "name"_L1, &spool->filament)
            || !optionalString(f, "material"_L1, &spool->material)
            || !parseColor(f, &spool->colorHex)) {
            return false;
        }
        if (!parseVendor(f, &spool->vendor))
            return false;
    }

    const QJsonValue remaining = o.value("remaining_weight"_L1);
    if (remaining.isDouble())
        spool->remainingWeight = remaining.toDouble();
    else if (!isAbsent(remaining))
        return false;

    const QJsonValue archived = o.value("archived"_L1);
    if (archived.isBool())
        spool->archived = archived.toBool();
    else if (!isAbsent(archived))
        return false;

    return parseTags(o.value("tags"_L1), &spool->tags);
}

bool hasTag(const QStringList &tags, const QString &normalized)
{
    for (const QString &tag : tags) {
        if (SpoolmanClient::normalizeUid(tag) == normalized)
            return true;
    }
    return false;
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
    QString text = version.trimmed();
    if (text.startsWith(u'v', Qt::CaseInsensitive))
        text.remove(0, 1);
    qsizetype end = 0;
    while (end < text.size()
           && ((text.at(end) >= u'0' && text.at(end) <= u'9') || text.at(end) == u'.')) {
        ++end;
    }
    while (end > 0 && text.at(end - 1) == u'.')
        --end;
    if (end == 0)
        return false;
    const QStringList parts = text.left(end).split(u'.');
    std::array<int, 3> have{0, 0, 0};
    for (qsizetype i = 0; i < parts.size(); ++i) {
        bool ok = false;
        const int n = parts.at(i).toInt(&ok);
        if (!ok)
            return false;
        if (i < 3)
            have[size_t(i)] = n;
    }
    const std::array<int, 3> want{major, minor, patch};
    if (have != want)
        return have > want;
    // Pre-release of the minimum is older (SemVer 11)
    const QString suffix = text.mid(end);
    return suffix.isEmpty() || suffix.startsWith(u'+');
}

bool SpoolmanClient::supportsTags(const QString &version)
{
    return versionAtLeast(version, MinMajor, MinMinor, MinPatch);
}

QString SpoolmanClient::normalizeUid(const QString &uid)
{
    // Same rules as spoolman/tags/__init__.py normalize_uid()
    static const QRegularExpression separators(u"[\\s:_.-]+"_s);
    static const QRegularExpression hexOnly(u"^[0-9A-F]+$"_s);
    QString s = uid;
    s.remove(separators);
    s = s.toUpper();
    if (s.startsWith("0X"_L1))
        s.remove(0, 2);
    if (s.isEmpty() || s.size() > MaxUidHexDigits || s.size() % 2 != 0
        || !hexOnly.match(s).hasMatch()) {
        return {};
    }
    return s;
}

QList<SpoolmanSpool> SpoolmanClient::parseSpools(const QByteArray &json, bool *ok)
{
    *ok = false;
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    if (!doc.isArray())
        return {};
    QList<SpoolmanSpool> spools;
    for (const QJsonValue &value : doc.array()) {
        SpoolmanSpool spool;
        if (!parseSpool(value, &spool))
            return {};
        spools.append(spool);
    }
    *ok = true;
    return spools;
}

QList<SpoolmanFilament> SpoolmanClient::parseFilaments(const QByteArray &json, bool *ok)
{
    *ok = false;
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    if (!doc.isArray())
        return {};
    QList<SpoolmanFilament> filaments;
    for (const QJsonValue &value : doc.array()) {
        SpoolmanFilament filament;
        if (!parseFilament(value, &filament))
            return {};
        filaments.append(filament);
    }
    *ok = true;
    return filaments;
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

SpoolmanClient::Result SpoolmanClient::failure(Error error, const QString &message,
                                               int httpStatus)
{
    Result r;
    r.error = error;
    r.message = message;
    r.httpStatus = httpStatus;
    return r;
}

QString SpoolmanClient::minimumVersion()
{
    return u"%1.%2.%3"_s.arg(MinMajor).arg(MinMinor).arg(MinPatch);
}

void SpoolmanClient::send(const QByteArray &verb, const QString &path, const QUrlQuery &query,
                          const QByteArray &body, Handler handler)
{
    if (!m_server.isValid()) {
        handler(failure(Error::Input, tr("Enter the address of the Spoolman server.")), {});
        return;
    }
    QUrl url = m_server;
    url.setPath(m_server.path() + ApiPath + path);
    if (!query.isEmpty())
        url.setQuery(query);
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
    if (!body.isEmpty())
        request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json"_ba);
    QNetworkReply *reply = m_nam->sendCustomRequest(request, verb, body);
    connect(reply, &QNetworkReply::finished, this, [this, reply, handler] {
        reply->deleteLater();
        // An aborted reply is closed
        const QByteArray data = reply->isOpen() ? reply->readAll() : QByteArray();
        handler(resultOf(reply, data), data);
    });
}

SpoolmanClient::Result SpoolmanClient::resultOf(QNetworkReply *reply,
                                                const QByteArray &body) const
{
    const QNetworkReply::NetworkError error = reply->error();
    if (error == QNetworkReply::OperationCanceledError || error == QNetworkReply::TimeoutError) {
        return failure(Error::Timeout, tr("The Spoolman server did not answer within %1 s.")
                                           .arg(m_timeoutMs / 1000.0));
    }
    const QVariant status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute);
    if (!status.isValid()) {
        return failure(Error::Network,
                       tr("The Spoolman server cannot be reached: %1").arg(reply->errorString()));
    }
    const int code = status.toInt();
    if (code >= 200 && code < 300) {
        Result ok;
        ok.httpStatus = code;
        return ok;
    }
    if (code >= 300 && code < 400) {
        return failure(Error::Http,
                       tr("The Spoolman server redirects to %1. Check the server address "
                          "(http or https, base path).")
                           .arg(QString::fromUtf8(reply->rawHeader("Location"_ba))),
                       code);
    }
    // Spoolman error bodies carry "message"
    QString detail = QJsonDocument::fromJson(body).object().value("message"_L1).toString();
    if (detail.isEmpty())
        detail = reply->attribute(QNetworkRequest::HttpReasonPhraseAttribute).toString();
    const QString message = detail.isEmpty()
        ? tr("The Spoolman server answered with HTTP %1.").arg(code)
        : tr("The Spoolman server answered with HTTP %1: %2").arg(QString::number(code), detail);
    return failure(Error::Http, message, code);
}

void SpoolmanClient::checkServer(InfoDone done)
{
    send("GET"_ba, u"/info"_s, {}, {}, [done](const Result &r, const QByteArray &body) {
        if (!r.ok()) {
            done(r, {});
            return;
        }
        const QJsonValue version = QJsonDocument::fromJson(body).object().value("version"_L1);
        if (!version.isString()) {
            done(failure(Error::BadReply, tr("Unexpected reply from the Spoolman server."),
                         r.httpStatus),
                 {});
            return;
        }
        done(r, version.toString());
    });
}

void SpoolmanClient::requireTags(std::function<void()> next, Done fail)
{
    checkServer([next, fail](const Result &r, const QString &version) {
        if (!r.ok()) {
            fail(r);
            return;
        }
        if (!supportsTags(version)) {
            fail(failure(Error::TooOld,
                         tr("Spoolman %1 or newer is needed (this server: %2).")
                             .arg(minimumVersion(), version.isEmpty() ? tr("unknown") : version)));
            return;
        }
        next();
    });
}

void SpoolmanClient::fetchSpools(bool withArchived, SpoolsDone done)
{
    QUrlQuery query;
    if (withArchived)
        query.addQueryItem(u"allow_archived"_s, u"true"_s);
    send("GET"_ba, u"/spool"_s, query, {}, [done](const Result &r, const QByteArray &body) {
        if (!r.ok()) {
            done(r, {});
            return;
        }
        bool ok = false;
        const QList<SpoolmanSpool> spools = parseSpools(body, &ok);
        if (!ok) {
            done(failure(Error::BadReply, tr("Unexpected reply from the Spoolman server."),
                         r.httpStatus),
                 {});
            return;
        }
        done(r, spools);
    });
}

void SpoolmanClient::findSpoolsByTag(const QString &uid, SpoolsDone done)
{
    const QString normalized = normalizeUid(uid);
    if (normalized.isEmpty()) {
        done(failure(Error::Input, tr("Invalid tag UID: %1").arg(uid)), {});
        return;
    }
    const auto fail = [done](const Result &r) { done(r, {}); };
    requireTags([this, normalized, done] {
        QUrlQuery query;
        query.addQueryItem(u"tag"_s, normalized);
        query.addQueryItem(u"allow_archived"_s, u"true"_s);
        send("GET"_ba, u"/spool"_s, query, {},
             [normalized, done](const Result &r, const QByteArray &body) {
                 if (!r.ok()) {
                     done(r, {});
                     return;
                 }
                 bool ok = false;
                 const QList<SpoolmanSpool> spools = parseSpools(body, &ok);
                 if (!ok) {
                     done(failure(Error::BadReply,
                                  tr("Unexpected reply from the Spoolman server."),
                                  r.httpStatus),
                          {});
                     return;
                 }
                 // Do not trust the filter alone
                 QList<SpoolmanSpool> matches;
                 for (const SpoolmanSpool &spool : spools) {
                     if (hasTag(spool.tags, normalized))
                         matches.append(spool);
                 }
                 done(r, matches);
             });
    }, fail);
}

void SpoolmanClient::findFilamentsByTag(const QString &uid, FilamentsDone done)
{
    const QString normalized = normalizeUid(uid);
    if (normalized.isEmpty()) {
        done(failure(Error::Input, tr("Invalid tag UID: %1").arg(uid)), {});
        return;
    }
    const auto fail = [done](const Result &r) { done(r, {}); };
    requireTags([this, normalized, done] {
        QUrlQuery query;
        query.addQueryItem(u"tag"_s, normalized);
        send("GET"_ba, u"/filament"_s, query, {},
             [normalized, done](const Result &r, const QByteArray &body) {
                 if (!r.ok()) {
                     done(r, {});
                     return;
                 }
                 bool ok = false;
                 const QList<SpoolmanFilament> filaments = parseFilaments(body, &ok);
                 if (!ok) {
                     done(failure(Error::BadReply,
                                  tr("Unexpected reply from the Spoolman server."),
                                  r.httpStatus),
                          {});
                     return;
                 }
                 QList<SpoolmanFilament> matches;
                 for (const SpoolmanFilament &filament : filaments) {
                     if (hasTag(filament.tags, normalized))
                         matches.append(filament);
                 }
                 done(r, matches);
             });
    }, fail);
}

void SpoolmanClient::linkTag(int spoolId, const QString &uid, const QString &format, Done done)
{
    const QString normalized = normalizeUid(uid);
    if (normalized.isEmpty() || spoolId <= 0) {
        done(failure(Error::Input, tr("Invalid tag UID or spool: %1, %2")
                                       .arg(uid, QString::number(spoolId))));
        return;
    }
    requireTags([this, spoolId, normalized, format, done] {
        postTag(spoolId, normalized, format, done);
    }, done);
}

void SpoolmanClient::postTag(int spoolId, const QString &uid, const QString &format, Done done)
{
    QJsonObject body{{u"uid"_s, uid}};
    if (!format.isEmpty())
        body.insert(u"format"_s, format);
    send("POST"_ba, u"/spool/%1/tag"_s.arg(spoolId), {},
         QJsonDocument(body).toJson(QJsonDocument::Compact),
         [uid, done](const Result &result, const QByteArray &reply) {
             Result r = result;
             if (r.httpStatus == 409) {
                 const QJsonObject o = QJsonDocument::fromJson(reply).object();
                 r.error = Error::Conflict;
                 r.holder.spoolId = positiveId(o.value("spool_id"_L1));
                 r.holder.filamentId = positiveId(o.value("filament_id"_L1));
                 if (r.holder.spoolId > 0) {
                     r.message = tr("Tag %1 is already linked to spool %2.")
                                     .arg(uid, QString::number(r.holder.spoolId));
                 } else if (r.holder.filamentId > 0) {
                     r.message = tr("Tag %1 is already linked to filament %2.")
                                     .arg(uid, QString::number(r.holder.filamentId));
                 }
             }
             done(r);
         });
}

void SpoolmanClient::deleteTag(const Holder &holder, const QString &uid, Done done)
{
    const QString path = holder.spoolId > 0
        ? u"/spool/%1/tag/%2"_s.arg(QString::number(holder.spoolId), uid)
        : u"/filament/%1/tag/%2"_s.arg(QString::number(holder.filamentId), uid);
    send("DELETE"_ba, path, {}, {}, [done](const Result &r, const QByteArray &) { done(r); });
}

void SpoolmanClient::moveTag(const Holder &from, int spoolId, const QString &uid,
                             const QString &format, Done done)
{
    const QString normalized = normalizeUid(uid);
    if (normalized.isEmpty() || spoolId <= 0 || !from.isValid()) {
        done(failure(Error::Input, tr("Invalid tag UID or spool: %1, %2")
                                       .arg(uid, QString::number(spoolId))));
        return;
    }
    const QString source = from.spoolId > 0 ? tr("spool %1").arg(from.spoolId)
                                            : tr("filament %1").arg(from.filamentId);
    // Two requests: Spoolman has no atomic move
    requireTags([this, from, source, spoolId, normalized, format, done] {
        deleteTag(from, normalized,
                  [this, source, spoolId, normalized, format, done](const Result &result) {
            if (!result.ok()) {
                Result r = result;
                r.message = tr("Unlinking tag %1 from %2 failed: %3")
                                .arg(normalized, source, result.message);
                done(r);
                return;
            }
            emit logMessage(tr("Step 1 of 2: tag %1 unlinked from %2.").arg(normalized, source));
            postTag(spoolId, normalized, format,
                    [this, spoolId, normalized, done](const Result &r2) {
                Result r = r2;
                if (r.ok()) {
                    emit logMessage(tr("Step 2 of 2: tag %1 linked to spool %2.")
                                        .arg(normalized, QString::number(spoolId)));
                } else {
                    r.message = tr("Step 2 of 2 failed, tag %1 is now not linked to anything: %2")
                                    .arg(normalized, r2.message);
                }
                done(r);
            });
        });
    }, done);
}

void SpoolmanClient::unlinkTags(int spoolId, const QStringList &uids, Done done)
{
    QStringList normalized;
    for (const QString &uid : uids) {
        const QString n = normalizeUid(uid);
        if (n.isEmpty() || spoolId <= 0) {
            done(failure(Error::Input, tr("Invalid tag UID or spool: %1, %2")
                                           .arg(uid, QString::number(spoolId))));
            return;
        }
        normalized.append(n);
    }
    if (normalized.isEmpty()) {
        done(failure(Error::Input, tr("Spool %1 has no linked tag.").arg(spoolId)));
        return;
    }
    requireTags([this, spoolId, normalized, done] { unlinkNext(spoolId, normalized, done); },
                done);
}

void SpoolmanClient::unlinkNext(int spoolId, QStringList uids, Done done)
{
    if (uids.isEmpty()) {
        done(Result());
        return;
    }
    const QString uid = uids.takeFirst();
    Holder holder;
    holder.spoolId = spoolId;
    deleteTag(holder, uid, [this, spoolId, uid, uids, done](const Result &result) {
        // Removed meanwhile: the others still go
        if (result.httpStatus == 404) {
            emit logMessage(tr("Tag %1 was no longer linked to spool %2.")
                                .arg(uid, QString::number(spoolId)));
            unlinkNext(spoolId, uids, done);
            return;
        }
        if (!result.ok()) {
            Result r = result;
            r.message = tr("Unlinking tag %1 from spool %2 failed: %3")
                            .arg(uid, QString::number(spoolId), result.message);
            done(r);
            return;
        }
        emit logMessage(tr("Tag %1 unlinked from spool %2.").arg(uid, QString::number(spoolId)));
        unlinkNext(spoolId, uids, done);
    });
}

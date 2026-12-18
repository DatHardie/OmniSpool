#include "spoolmanlink.h"

#include <QPointer>
#include <QSettings>
#include <QUrl>

using namespace Qt::StringLiterals;

SpoolmanLink::SpoolmanLink(Asker *asker, QObject *parent)
    : QObject(parent)
    , m_client(new SpoolmanClient(this))
    , m_asker(asker)
{
    connect(m_client, &SpoolmanClient::logMessage, this, [this](const QString &text) {
        m_lastLog = text;
        emit logMessage(text);
    });
}

QString SpoolmanLink::errorCode(SpoolmanClient::Error error)
{
    switch (error) {
    case SpoolmanClient::Error::None: return {};
    case SpoolmanClient::Error::Input: return u"invalid_argument"_s;
    case SpoolmanClient::Error::Network: return u"network"_s;
    case SpoolmanClient::Error::Timeout: return u"timeout"_s;
    case SpoolmanClient::Error::Http: return u"http"_s;
    case SpoolmanClient::Error::BadReply: return u"bad_reply"_s;
    case SpoolmanClient::Error::TooOld: return u"too_old"_s;
    case SpoolmanClient::Error::Conflict: return u"conflict"_s;
    }
    return u"failed"_s;
}

SpoolmanLink::Result SpoolmanLink::fromClient(const SpoolmanClient::Result &r) const
{
    Result result;
    result.code = errorCode(r.error);
    result.httpStatus = r.httpStatus;
    result.holder = r.holder;
    // An HTTP status: the server answered
    result.sent = r.ok() || r.httpStatus > 0;
    return result;
}

QString SpoolmanLink::origin(const QString &server)
{
    const QUrl url = SpoolmanClient::serverUrl(server);
    if (!url.isValid())
        return {};
    QUrl result;
    result.setScheme(url.scheme());
    result.setHost(url.host());
    const int usual = url.scheme() == "https"_L1 ? 443 : 80;
    result.setPort(url.port() == usual ? -1 : url.port());
    return result.toString();
}

QString SpoolmanLink::passwordServer()
{
    // Earlier versions: the saved address
    const QSettings settings;
    return settings.contains(passwordServerKey()) ? settings.value(passwordServerKey()).toString()
                                                  : origin(settings.value(urlKey()).toString());
}

bool SpoolmanLink::passwordFits(const QString &server)
{
    const QString wanted = origin(server);
    return !wanted.isEmpty() && wanted == passwordServer();
}

QString SpoolmanLink::otherServerHint()
{
    const QString saved = passwordServer();
    return saved.isEmpty()
               ? tr("No password is saved for this Spoolman server; no login is sent.")
               //: %1 = server address
               : tr("The saved Spoolman password belongs to %1; no login is sent to this server.")
                     .arg(saved);
}

void SpoolmanLink::say(Result *result, const QString &text)
{
    result->message = text;
    emit logMessage(text);
}

void SpoolmanLink::finish(Result result, const Done &done)
{
    m_busy = false;
    done(result);
}

void SpoolmanLink::run(std::function<void()> request, Done done)
{
    if (m_busy) {
        done({u"busy"_s, tr("Another Spoolman request is still running.")});
        return;
    }
    QString error;
    if (!m_client->setServer(m_server, &error)) {
        Result result{u"invalid_argument"_s};
        say(&result, error);
        done(result);
        return;
    }
    m_busy = true;
    m_lastLog.clear();
    const auto withCredentials = [this](std::function<void()> next) {
        if (m_credentials) {
            m_credentials(std::move(next));
            return;
        }
        m_client->setUser(m_user);
        next();
    };
    const QUrl server = m_client->server();
    if (m_user.isEmpty() || server.scheme() != "http"_L1
        || m_plainHttpAllowed.contains(server.toString())) {
        withCredentials(std::move(request));
        return;
    }
    // Ask outside button and network callbacks
    QPointer<SpoolmanLink> self(this);
    QMetaObject::invokeMethod(this, [self, server, request, done, withCredentials] {
        if (!self)
            return;
        self->m_asker->ask(
            {u"plain-http"_s, Question::Kind::Warning, tr("Unencrypted connection"),
             tr("%1 uses http:// without encryption. The user name and "
                "password can be read on the way to the server.\n\n"
                "Send them anyway? An https:// address (e.g. through a "
                "reverse proxy) avoids this.")
                 .arg(server.toString()),
             {}, {}},
            [self, server, request, done, withCredentials](bool yes) {
                if (!self)
                    return;
                if (!yes) {
                    Result result{u"declined"_s};
                    self->say(&result, tr("Nothing sent: the password goes over http:// "
                                          "only after you confirm the warning."));
                    self->finish(result, done);
                    return;
                }
                self->m_plainHttpAllowed.append(server.toString());
                withCredentials(request);
            });
    }, Qt::QueuedConnection);
}

void SpoolmanLink::check(Done done)
{
    run([this, done] {
        m_client->checkServer([this, done](const SpoolmanClient::Result &r, const QString &version) {
            Result result = fromClient(r);
            result.version = version;
            if (!r.ok()) {
                say(&result, r.message);
            } else if (SpoolmanClient::supportsTags(version)) {
                say(&result, tr("Connected to Spoolman %1.").arg(version));
            } else {
                say(&result, tr("Connected to Spoolman %1. Linking tags needs Spoolman "
                                "%2 or newer.")
                                 .arg(version, SpoolmanClient::minimumVersion()));
            }
            finish(result, done);
        });
    }, done);
}

void SpoolmanLink::spools(bool withArchived, Done done)
{
    run([this, withArchived, done] {
        m_client->fetchSpools(withArchived, [this, done](const SpoolmanClient::Result &r,
                                                         const QList<SpoolmanSpool> &spools) {
            Result result = fromClient(r);
            result.spools = spools;
            if (!r.ok())
                say(&result, r.message);
            finish(result, done);
        });
    }, done);
}

void SpoolmanLink::link(int spoolId, const QString &uid, Done done)
{
    const QString normalized = SpoolmanClient::normalizeUid(uid);
    const QString shown = normalized.isEmpty() ? uid : normalized;
    run([this, spoolId, shown, done] {
        m_client->linkTag(spoolId, shown, {}, [this, spoolId, shown, done](
                                                  const SpoolmanClient::Result &r) {
            Result result = fromClient(r);
            if (r.ok()) {
                say(&result, tr("Tag %1 linked to spool %2.").arg(shown, QString::number(spoolId)));
                finish(result, done);
                return;
            }
            say(&result, r.message);
            if (r.error != SpoolmanClient::Error::Conflict || !r.holder.isValid()) {
                finish(result, done);
                return;
            }
            // Ask outside the network callback
            QPointer<SpoolmanLink> self(this);
            const SpoolmanClient::Holder holder = r.holder;
            QMetaObject::invokeMethod(this, [self, holder, spoolId, shown, done] {
                if (self)
                    self->offerMove(holder, spoolId, shown, done);
            }, Qt::QueuedConnection);
        });
    }, done);
}

void SpoolmanLink::offerMove(const SpoolmanClient::Holder &holder, int spoolId,
                             const QString &uid, Done done)
{
    const QString source = holder.spoolId > 0 ? tr("spool %1").arg(holder.spoolId)
                                              : tr("filament %1").arg(holder.filamentId);
    QPointer<SpoolmanLink> self(this);
    m_asker->ask({u"spoolman-move"_s, Question::Kind::Question, tr("Move tag"),
                  tr("Tag %1 is linked to %2. Unlink it there and link it to "
                     "spool %3?")
                      .arg(uid, source, QString::number(spoolId)),
                  {}, {}},
                 [self, holder, spoolId, uid, done](bool yes) {
                     if (!self)
                         return;
                     if (!yes) {
                         Result result{u"declined"_s};
                         result.holder = holder;
                         self->finish(result, done);
                         return;
                     }
                     self->m_client->moveTag(holder, spoolId, uid, {},
                                             [self, holder, done](const SpoolmanClient::Result &r) {
                         if (!self)
                             return;
                         Result result = self->fromClient(r);
                         result.holder = holder;
                         result.moveTried = true;
                         if (r.ok())
                             result.message = self->m_lastLog;
                         else
                             self->say(&result, r.message);
                         self->finish(result, done);
                     });
                 });
}

void SpoolmanLink::unlink(const SpoolmanSpool &spool, Done done)
{
    if (m_busy) {
        done({u"busy"_s, tr("Another Spoolman request is still running.")});
        return;
    }
    if (spool.tags.isEmpty()) {
        Result result{u"not_linked"_s};
        say(&result, tr("Spool %1 has no linked tag.").arg(spool.id));
        done(result);
        return;
    }
    QPointer<SpoolmanLink> self(this);
    m_asker->ask({u"spoolman-unlink"_s, Question::Kind::Question, tr("Unlink tag"),
                  tr("Unlink %n tag(s) from spool %1?", nullptr, int(spool.tags.size()))
                          .arg(spool.id)
                      + u"\n\n"_s + spool.tags.join(u'\n'),
                  {}, {}},
                 [self, spool, done](bool yes) {
                     if (!self)
                         return;
                     if (!yes) {
                         done({u"declined"_s});
                         return;
                     }
                     self->run([self, spool, done] {
                         self->m_client->unlinkTags(spool.id, spool.tags,
                                                    [self, done](const SpoolmanClient::Result &r) {
                             if (!self)
                                 return;
                             Result result = self->fromClient(r);
                             if (r.ok())
                                 result.message = self->m_lastLog;
                             else
                                 self->say(&result, r.message);
                             self->finish(result, done);
                         });
                     }, done);
                 });
}

void SpoolmanLink::find(const QString &uid, Done done)
{
    const QString normalized = SpoolmanClient::normalizeUid(uid);
    const QString shown = normalized.isEmpty() ? uid : normalized;
    run([this, shown, done] {
        m_client->findSpoolsByTag(shown, [this, shown, done](const SpoolmanClient::Result &r,
                                                             const QList<SpoolmanSpool> &spools) {
            if (r.ok() && spools.isEmpty()) {
                // A tag can also identify a filament
                findFilament(shown, done);
                return;
            }
            Result result = fromClient(r);
            result.spools = spools;
            if (!r.ok())
                say(&result, r.message);
            else
                say(&result, tr("Tag %1 belongs to spool %2.")
                                 .arg(shown, QString::number(spools.first().id)));
            finish(result, done);
        });
    }, done);
}

void SpoolmanLink::findFilament(const QString &uid, Done done)
{
    m_client->findFilamentsByTag(uid, [this, uid, done](const SpoolmanClient::Result &r,
                                                        const QList<SpoolmanFilament> &filaments) {
        Result result = fromClient(r);
        result.filaments = filaments;
        if (!r.ok()) {
            say(&result, r.message);
        } else if (filaments.isEmpty()) {
            say(&result, tr("No spool or filament is linked to tag %1.").arg(uid));
        } else {
            const SpoolmanFilament &filament = filaments.first();
            QStringList name{filament.vendor, filament.name};
            name.removeAll(QString());
            const QString id = QString::number(filament.id);
            say(&result, name.isEmpty() ? tr("Tag %1 belongs to filament %2.").arg(uid, id)
                                        : tr("Tag %1 belongs to filament %2 (%3).")
                                              .arg(uid, id, name.join(" - "_L1)));
        }
        finish(result, done);
    });
}

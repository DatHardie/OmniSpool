#include "spoolmanlink.h"

#include "corebridge.h"

#include <QPointer>
#include <QSettings>
#include <QUrl>

using namespace Qt::StringLiterals;

SpoolmanLink::SpoolmanLink(Asker *asker, QObject *parent)
    : QObject(parent)
    , m_client(new SpoolmanClient(this))
    , m_asker(asker)
{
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

void SpoolmanLink::run(const std::shared_ptr<Flow> &flow, const Done &done)
{
    if (m_busy) {
        done({u"busy"_s, tr("Another Spoolman request is still running.")});
        return;
    }
    QString error;
    if (!m_client->setServer(m_server, &error)) {
        emit logMessage(error);
        done({u"invalid_argument"_s, error});
        return;
    }
    m_busy = true;
    const QUrl server = m_client->server();
    const bool ask = !m_user.isEmpty() && server.scheme() == "http"_L1
        && !m_plainHttpAllowed.contains(server.toString());
    step(flow, flow->begin(ask ? corebridge::toStd(server.toString()) : std::string()), done);
}

void SpoolmanLink::step(const std::shared_ptr<Flow> &flow, const Flow::Next &next, const Done &done)
{
    for (const osc::Text &text : next.log)
        emit logMessage(corebridge::toQString(text));
    QPointer<SpoolmanLink> self(this);
    switch (next.kind) {
    case Flow::Next::Kind::None:
        return;
    case Flow::Next::Kind::Ask: {
        // Ask outside button and network callbacks
        const Question question = corebridge::toQuestion(next.question);
        QMetaObject::invokeMethod(this, [self, flow, question, done] {
            if (!self)
                return;
            self->m_asker->ask(question, [self, flow, question, done](bool yes) {
                if (!self)
                    return;
                if (yes && question.id == "plain-http"_L1)
                    self->m_plainHttpAllowed.append(self->m_client->server().toString());
                self->step(flow, flow->answer(yes), done);
            });
        }, Qt::QueuedConnection);
        return;
    }
    case Flow::Next::Kind::Login: {
        const auto loggedIn = [self, flow, done] {
            if (self)
                self->step(flow, flow->loggedIn(), done);
        };
        if (m_credentials) {
            m_credentials(loggedIn);
            return;
        }
        m_client->setUser(m_user);
        loggedIn();
        return;
    }
    case Flow::Next::Kind::Send:
        m_client->exchange(next.request, [self, flow, done](const osc::spoolman::Response &response) {
            if (self)
                self->step(flow, flow->answered(response), done);
        });
        return;
    case Flow::Next::Kind::Finished:
        break;
    }
    const Flow::Outcome &o = flow->outcome();
    Result result{corebridge::fromStd(o.code), corebridge::toQString(o.message)};
    result.httpStatus = o.httpStatus;
    result.version = corebridge::fromStd(o.version);
    result.spools = SpoolmanClient::fromCore(o.spools);
    result.filaments = SpoolmanClient::fromCore(o.filaments);
    result.holder = o.holder;
    result.moveTried = o.moveTried;
    result.sent = o.sent;
    m_busy = false;
    done(result);
}

void SpoolmanLink::check(Done done)
{
    const auto flow = std::make_shared<Flow>(SpoolmanClient::parser());
    flow->check();
    run(flow, done);
}

void SpoolmanLink::spools(bool withArchived, Done done)
{
    const auto flow = std::make_shared<Flow>(SpoolmanClient::parser());
    flow->spools(withArchived);
    run(flow, done);
}

void SpoolmanLink::link(int spoolId, const QString &uid, Done done)
{
    const auto flow = std::make_shared<Flow>(SpoolmanClient::parser());
    flow->link(spoolId, corebridge::toStd(uid));
    run(flow, done);
}

void SpoolmanLink::unlink(const SpoolmanSpool &spool, Done done)
{
    if (m_busy) {
        done({u"busy"_s, tr("Another Spoolman request is still running.")});
        return;
    }
    if (spool.tags.isEmpty()) {
        const QString text = tr("Spool %1 has no linked tag.").arg(spool.id);
        emit logMessage(text);
        done({u"not_linked"_s, text});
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
                     const auto flow = std::make_shared<Flow>(SpoolmanClient::parser());
                     flow->unlink(spool.id, corebridge::toStrings(spool.tags));
                     self->run(flow, done);
                 });
}

void SpoolmanLink::find(const QString &uid, Done done)
{
    const auto flow = std::make_shared<Flow>(SpoolmanClient::parser());
    flow->find(corebridge::toStd(uid));
    run(flow, done);
}

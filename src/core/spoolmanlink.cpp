#include "spoolmanlink.h"

#include "corebridge.h"
#include "openprinttag.h"
#include "secretbackend.h"
#include "taganalysis.h"
#include "tigertagdb.h"

#include <OscFilamentTag.h>

#include <QPointer>
#include <QSettings>
#include <QUrl>

#include <utility>

using namespace Qt::StringLiterals;

namespace {

// Empty if invalid
std::string address(const QString &server)
{
    return corebridge::toStd(SpoolmanClient::serverUrl(server).toString());
}

osc::filamenttag::TagValues valuesOf(const osc::taganalysis::Report &tag)
{
    osc::filamenttag::TagTables tables{corebridge::parseJsonObject, &opt::Spec::shipped().core()};
    TigerTagDb db;
    if (tag.content == osc::taganalysis::Content::TigerTag && db.load()) { // read only when needed
        tables.tiger = &db.tables();
        tables.tigerProduct = [&db](std::uint16_t brand, std::uint32_t id, osc::tigerdb::Product *product) {
            const std::optional<osc::tigerdb::Product> found = db.product(brand, id);
            if (found)
                *product = *found;
            return found.has_value();
        };
    }
    return osc::filamenttag::tagValues(tag, tables);
}

} // namespace

SpoolmanLink::SpoolmanLink(Asker *asker, QObject *parent)
    : QObject(parent)
    , m_client(new SpoolmanClient(this))
    , m_asker(asker)
{
}

QString SpoolmanLink::origin(const QString &server)
{
    return corebridge::fromStd(osc::spoolman::origin(address(server)));
}

QString SpoolmanLink::passwordServer()
{
    return QSettings().value(passwordServerKey()).toString();
}

bool SpoolmanLink::passwordFits(const QString &server)
{
    return osc::spoolman::sameOrigin(address(server), corebridge::toStd(passwordServer()));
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

void SpoolmanLink::setPassword(const QString &password)
{
    m_client->setPassword(password);
    m_passwordKnown = true;
    m_toldLoginError.clear();
}

void SpoolmanLink::login(SecretBackend *secrets, const std::optional<QString> &typed, const QString &hintEnd,
                         std::function<void()> next)
{
    // Another server gets neither user name nor password
    const bool fits = sendsLogin(typed.has_value());
    m_loginError.clear();
    m_client->setUser(fits ? m_user : QString());
    const QString hintFor = fits || m_user.isEmpty() ? QString() : origin(m_server);
    if (!hintFor.isEmpty() && hintFor != m_hintedServer)
        emit logMessage(otherServerHint() + u' ' + hintEnd);
    m_hintedServer = hintFor;
    if (typed)
        setPassword(*typed);
    if (m_user.isEmpty() || !fits || m_passwordKnown) {
        next();
        return;
    }
    QPointer<SpoolmanLink> self(this);
    secrets->read(passwordKey(), [self, next](bool ok, const QByteArray &data, const QString &error) {
        if (!self)
            return;
        if (ok || error == SecretBackend::notFoundText())
            self->setPassword(QString::fromUtf8(data));
        else // read again next time
            self->m_loginError = tr("Reading the saved Spoolman password failed: %1").arg(error);
        next();
    });
}

void SpoolmanLink::prepareLogin(std::function<void()> next)
{
    if (m_credentials) {
        m_credentials(std::move(next));
        return;
    }
    m_client->setUser({});
    next();
}

void SpoolmanLink::run(const std::shared_ptr<Flow> &flow, const Done &done)
{
    if (m_busy) {
        done({proto::str(SP_ERR_BUSY), tr("Another Spoolman request is still running.")});
        return;
    }
    QString error;
    if (!m_client->setServer(m_server, &error)) {
        emit logMessage(error);
        done({proto::str(SP_ERR_INVALID_ARGUMENT), error});
        return;
    }
    m_busy = true;
    // No warning where login() sends nothing
    const bool sends = m_credentials && sendsLogin(m_passwordTyped);
    step(flow, flow->begin(osc::spoolman::plainServer(corebridge::toStd(m_client->server().toString()),
                                                      sends ? corebridge::toStd(m_user) : std::string(),
                                                      m_plainHttpAllowed)), done);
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
                    self->m_plainHttpAllowed.push_back(corebridge::toStd(self->m_client->server().toString()));
                self->step(flow, flow->answer(yes), done);
            });
        }, Qt::QueuedConnection);
        return;
    }
    case Flow::Next::Kind::Login: {
        const auto loggedIn = [self, flow, done] {
            if (!self)
                return;
            // The request goes out without a password
            const QString &error = self->m_loginError;
            if (!error.isEmpty() && std::exchange(self->m_toldLoginError, error) != error)
                emit self->logMessage(error);
            self->step(flow, flow->loggedIn(), done);
        };
        prepareLogin(loggedIn);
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
    result.locations = corebridge::toQStringList(o.locations);
    result.holder = o.holder;
    result.moveTried = o.moveTried;
    result.sent = o.sent;
    result.remaining = o.remaining;
    result.offer = o.offer;
    result.spoolId = o.spoolId;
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

void SpoolmanLink::link(int spoolId, const QString &uid, Done done, const QString &name)
{
    const auto flow = std::make_shared<Flow>(SpoolmanClient::parser());
    flow->link(spoolId, corebridge::toStd(uid), corebridge::toStd(name));
    run(flow, done);
}

void SpoolmanLink::weigh(const SpoolmanSpool &spool, double scale, double emptySpool, Done done)
{
    const auto flow = std::make_shared<Flow>(SpoolmanClient::parser());
    flow->weigh(spool.core, scale, emptySpool);
    run(flow, done);
}

void SpoolmanLink::retire(const SpoolmanSpool &spool, Done done)
{
    const auto flow = std::make_shared<Flow>(SpoolmanClient::parser());
    flow->retire(spool.core);
    run(flow, done);
}

void SpoolmanLink::locations(Done done)
{
    const auto flow = std::make_shared<Flow>(SpoolmanClient::parser());
    flow->locations();
    run(flow, done);
}

void SpoolmanLink::relocate(int spoolId, const QString &location, Done done)
{
    const auto flow = std::make_shared<Flow>(SpoolmanClient::parser());
    flow->relocate(spoolId, corebridge::toStd(location));
    run(flow, done);
}

void SpoolmanLink::offer(const taganalysis::Report &tag, Done done)
{
    const osc::taganalysis::Report report = taganalysis::toCore(tag);
    const auto flow = std::make_shared<Flow>(SpoolmanClient::parser());
    flow->offer(report.identity.uid, valuesOf(report));
    run(flow, done);
}

void SpoolmanLink::create(osc::spoolman::Offer &offer, const osc::spoolman::Choice &choice, double weight, Done done)
{
    const auto flow = std::make_shared<Flow>(SpoolmanClient::parser());
    flow->create(offer, choice, weight);
    run(flow, done);
}

void SpoolmanLink::unlink(const SpoolmanSpool &spool, Done done)
{
    const auto flow = std::make_shared<Flow>(SpoolmanClient::parser());
    flow->unlink(spool.id, corebridge::toStrings(spool.tags));
    run(flow, done);
}

void SpoolmanLink::find(const QString &uid, Done done)
{
    const auto flow = std::make_shared<Flow>(SpoolmanClient::parser());
    flow->find(corebridge::toStd(uid));
    run(flow, done);
}

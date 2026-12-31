#include "OsdSpoolman.h"

#include "../data/OsdFilaments.h"
#include "OsdAsk.h"

#include <OscProtocol.h>

#include <algorithm>
#include <utility>

namespace osd {

using osc::spoolman::Filament;
using osc::spoolman::Spool;

namespace {

constexpr const char *Record = "spoolman";
constexpr std::uint8_t ServerField = 1, UserField = 2, PasswordField = 3;
constexpr long long QuietMs = 60000; // user decision 2026-12-31

osc::Text secretText(Secrets::State state)
{
    if (state == Secrets::State::NoCard)
        return OSC_TR("OsdSpoolman", "The saved server needs the microSD card with its key. Insert the card and "
                                     "try again.");
    return Secrets::text(state);
}

} // namespace

ListKind listOf(const osc::spoolman::Request &request)
{
    if (request.verb != "GET")
        return ListKind::None;
    return request.path == "/api/v1/spool"                      ? ListKind::Spools
           : request.path == "/api/v1/filament"                 ? ListKind::Filaments
           : request.path == "/api/v1/external/filament/search" ? ListKind::Catalog
                                                                : ListKind::None;
}

bool hasTag(const Spool &spool, const std::string &uid)
{
    return !uid.empty() && std::any_of(spool.tags.begin(), spool.tags.end(), [&uid](const std::string &tag) {
        return osc::spoolman::normalizeUid(tag) == uid;
    });
}

Spoolman::Spoolman(Http http, Secrets secrets, Storage card, std::string readerId)
    : m_http(std::move(http)), m_secrets(std::move(secrets)), m_card(std::move(card)), m_flow(parser()),
      m_readerId(std::move(readerId))
{
}

osc::spoolman::Parser Spoolman::parser()
{
    osc::spoolman::Parser p;
    p.object = m_http.object;
    // The port has parsed them already
    p.spools = [this](const osc::Bytes &, std::vector<Spool> *spools) {
        *spools = std::move(m_reply.spools);
        return m_reply.goodList;
    };
    p.filaments = [this](const osc::Bytes &, std::vector<Filament> *filaments) {
        *filaments = std::move(m_reply.filaments);
        return m_reply.goodList;
    };
    p.catalog = p.filaments;
    p.scan = m_http.scan;
    return p;
}

bool Spoolman::isWriting() const
{
    const Action a = m_view.action;
    return m_view.state == State::Working
        && (a == Action::Link || a == Action::Unlink || a == Action::Weigh || a == Action::Retire
            || a == Action::Relocate || a == Action::Create);
}

// ---- Server and login

Secrets::State Spoolman::read(std::string *server, std::string *user, std::string *password) const
{
    Secrets::Fields fields;
    const Secrets::State state = m_secrets.read(Record, &fields);
    for (const auto &field : fields) {
        if (field.first == ServerField)
            *server = field.second;
        else if (field.first == UserField)
            *user = field.second;
        else if (field.first == PasswordField)
            *password = field.second;
    }
    wipe(&fields);
    if (state == Secrets::State::Ok && !osc::spoolman::parseServer(*server, nullptr).isValid())
        return Secrets::State::Damaged;
    return state;
}

bool Spoolman::hasRecord() const
{
    return m_secrets.has(Record);
}

void Spoolman::dropPassword()
{
    osc::wipe(&m_password);
}

void Spoolman::begin()
{
    m_http.abandon();
    dropPassword();
    m_entered = false;
    m_looked.clear();
    m_passed.clear();
    m_quietEndMs = 0;
    m_archived = m_awaited = m_placesWanted = false;
    m_view = {};
    m_view.uid = m_tag;
    changed();
    m_view.stored = m_secrets.has(Record);
    if (!m_view.stored)
        return;
    std::string server, user;
    m_password.reserve(MaxPassword + 1); // no copies while it grows
    m_view.secret = read(&server, &user, &m_password);
    if (m_view.secret == Secrets::State::Ok) {
        m_view.server = server;
        m_view.user = user;
        m_view.hasPassword = !m_password.empty();
    }
    dropPassword(); // read again for each action
    if (m_view.secret != Secrets::State::Ok)
        fail("secret", secretText(m_view.secret));
}

void Spoolman::setUp(const std::string &server, const std::string &user, const std::optional<std::string> &password)
{
    static const std::string none; // no copy of the password
    const osc::Text problem = osc::spoolman::deviceProblem(server, user, password ? *password : none);
    if (!problem.isEmpty()) {
        m_view.action = Action::Check;
        return fail(SP_ERR_INVALID_ARGUMENT, problem);
    }
    m_http.abandon();
    const std::string address = osc::spoolman::parseServer(server, nullptr).text();
    const bool same = address == m_view.server && user == m_view.user;
    m_password.reserve(MaxPassword + 1);
    const bool kept = same && (user.empty() || !password);
    if (user.empty()) {
        dropPassword();
    } else if (password) {
        dropPassword();
        m_password.append(*password);
    } else if (!keepsPassword(address, user)) {
        dropPassword();
    } else if (m_password.empty()) {
        std::string oldServer, oldUser;
        m_view.secret = read(&oldServer, &oldUser, &m_password);
        if (m_view.secret == Secrets::State::Ok && (oldServer != m_view.server || oldUser != m_view.user))
            m_view.secret = Secrets::State::Damaged;
        if (m_view.secret != Secrets::State::Ok) {
            m_view.action = Action::Check;
            dropPassword();
            return fail("secret", secretText(m_view.secret));
        }
    }
    View view;
    view.server = address;
    view.user = user;
    view.hasPassword = !m_password.empty();
    view.uid = m_tag;
    view.stored = kept && m_view.stored;
    m_view = std::move(view);
    m_archived = m_awaited = false;
    m_looked.clear();
    m_passed.clear();
    m_quietEndMs = 0;
    m_entered = m_entered || !kept;
    start(Action::Check);
}

Secrets::State Spoolman::write(const std::string &server, const std::string &user, const std::string &password,
                               bool createKey) const
{
    Secrets::Fields fields; // built in place: no further copy
    fields.reserve(3);
    fields.emplace_back(ServerField, server);
    fields.emplace_back(UserField, user);
    fields.emplace_back(PasswordField, password);
    const Secrets::State state = m_secrets.write(Record, fields, createKey);
    wipe(&fields);
    return state;
}

Secrets::State Spoolman::take(const std::string &server, const std::string &user, const std::string &password,
                              bool createKey)
{
    const Secrets::State state = write(server, user, password, createKey);
    if (state == Secrets::State::Ok)
        begin();
    return state;
}

void Spoolman::save(bool createKey)
{
    const Secrets::State state = write(m_view.server, m_view.user, m_password, createKey);
    m_view.askKey = state == Secrets::State::NoKey && !createKey;
    m_view.secret = state;
    m_view.stored = state == Secrets::State::Ok;
    if (m_view.stored)
        dropPassword();
    changed();
}

void Spoolman::store()
{
    if (!m_view.stored && !m_entered && !m_view.server.empty())
        save(false);
}

void Spoolman::answerKey(bool create)
{
    if (!m_view.askKey)
        return;
    m_view.askKey = false;
    if (create)
        save(true);
    changed();
}

void Spoolman::forget()
{
    m_secrets.erase(Record);
    begin();
}

bool Spoolman::keepsPassword(const std::string &server, const std::string &user) const
{
    return m_view.hasPassword && user == m_view.user && osc::spoolman::sameOrigin(server, m_view.server);
}

// ---- Actions

void Spoolman::load(bool archived)
{
    m_archived = archived;
    reload();
}

void Spoolman::reload()
{
    m_awaited = true;
    start(Action::List);
}

void Spoolman::setTag(const std::string &uid)
{
    const std::string tag = osc::spoolman::normalizeUid(uid);
    if (tag == m_tag || isWriting() || m_view.state == State::Ask)
        return;
    if (m_view.action == Action::Find && m_view.state != State::Done) {
        m_http.abandon();
        m_view.state = State::Idle; // not about this tag
        if (m_view.stored)
            dropPassword();
    }
    m_tag = m_view.uid = tag;
    m_looked.clear();
    m_passed.clear();
    forgetOwner();
    changed();
}

void Spoolman::lookAt(const std::string &uid)
{
    setTag(uid);
    m_looked = m_tag; // not in the list, it may be old
    if (m_tag.empty() || m_view.ownerKnown || m_passed == m_tag || m_view.state == State::Working
        || m_view.state == State::Ask || !m_online || m_view.server.empty()
        || !osc::spoolman::plainServer(m_view.server, m_view.user, m_plain).empty())
        return;
    if (m_nowMs < m_quietEndMs)
        m_passed = m_tag;
    else
        start(Action::Find);
}

void Spoolman::sortBy(osc::spoolman::Order order)
{
    m_order = order;
    osc::spoolman::sortSpools(&m_view.spools, order);
    changed();
}

// In the list, else ask the server
void Spoolman::lookUp(bool ask)
{
    m_looked = m_tag;
    for (const Spool &spool : m_view.spools) {
        if (hasTag(spool, m_tag)) {
            m_view.spool = spool;
            m_view.ownerKnown = true;
            return changed();
        }
    }
    if (ask)
        start(Action::Find);
}

void Spoolman::link(int spoolId)
{
    if (isWriting() || m_tag.empty())
        return;
    m_spoolId = spoolId;
    m_looked = m_tag; // no search behind the result
    start(Action::Link);
}

void Spoolman::unlink()
{
    if (isWriting() || m_tag.empty() || !m_view.spool)
        return;
    m_spoolId = m_view.spool->id;
    start(Action::Unlink);
}

void Spoolman::weigh(const Spool &spool, double scale, double emptySpool)
{
    if (isWriting())
        return;
    m_spool = spool;
    m_scale = scale;
    m_emptySpool = emptySpool;
    m_looked = m_tag; // no search behind the result
    start(Action::Weigh);
}

void Spoolman::retire(const Spool &spool)
{
    if (isWriting())
        return;
    m_spool = spool;
    start(Action::Retire);
}

void Spoolman::places()
{
    m_placesWanted = true;
}

void Spoolman::relocate(const Spool &spool, const std::string &location)
{
    if (isWriting())
        return;
    m_spool = spool;
    m_location = osc::trimmed(location);
    m_looked = m_tag; // no search behind the result
    start(Action::Relocate);
}

void Spoolman::offer(const std::string &uid, const osc::filamenttag::TagValues &tag)
{
    if (isWriting() || m_view.state == State::Ask)
        return;
    if (m_view.server.empty()) // card inserted meanwhile?
        begin();
    setTag(uid);
    m_values = tag;
    m_looked = m_tag; // no search behind the result
    m_view.offer = {};
    forgetOwner();
    start(Action::Offer);
}

void Spoolman::create(const osc::spoolman::Choice &choice, double weight)
{
    if (isWriting() || m_view.offer.uid.empty())
        return;
    m_choice = choice;
    m_fullWeight = weight;
    m_spool = {};
    m_looked = m_tag; // no search behind the result
    start(Action::Create);
}

void Spoolman::checkOwner()
{
    if (!m_view.ownerKnown && !isWriting())
        m_looked.clear();
}

void Spoolman::retry()
{
    if (isWriting() || m_view.state == State::Ask)
        return;
    if (m_view.action == Action::Offer)
        return offer(m_tag, m_values);
    if (m_view.server.empty() || m_view.action == Action::None)
        return begin();
    if (m_view.action != Action::Find)
        return start(m_view.action);
    m_view.state = State::Idle;
    m_looked.clear();
    changed();
}

void Spoolman::cancel()
{
    if (isWriting())
        return;
    if (m_entered)
        return begin(); // the stored server
    m_http.abandon();
    m_placesWanted = false;
    m_view.offer = {};
    if (m_view.stored)
        dropPassword();
    if (m_view.state == State::Working || m_view.state == State::Ask) {
        m_view.state = State::Idle;
        m_looked = m_tag; // no new search by itself
        changed();
    }
}

void Spoolman::start(Action action)
{
    m_http.abandon();
    m_placesWanted = false;
    m_view.action = action;
    m_view.state = State::Working;
    m_view.code.clear();
    m_view.message = {};
    changed();
    if (m_view.server.empty())
        return fail("secret", secretText(m_view.secret));
    if (!m_online)
        return fail("offline", osc::onlineText(osc::Online::NotConnected));
    m_ca.clear();
    if (osc::spoolman::parseServer(m_view.server, nullptr).secure && m_card.state() == Storage::State::Ready
        && m_card.read(CaPath, &m_ca) == Storage::Read::Failed)
        return fail("ca", OSC_TR("OsdSpoolman", "The certificate file %1 cannot be read. It may have up to 8 KB.")
                              .arg(CaPath));
    switch (action) {
    case Action::None:
    case Action::Check:
        m_flow.check();
        break;
    case Action::List:
        m_flow.spools(m_archived);
        break;
    case Action::Find:
        m_flow.scan(m_tag, m_readerId);
        break;
    case Action::Link: {
        std::string name;
        for (const Spool &s : m_view.spools) {
            if (s.id == m_spoolId)
                name = osc::spoolman::productName(s.vendor, s.material, s.filament);
        }
        m_flow.link(m_spoolId, m_tag, name);
        break;
    }
    case Action::Unlink:
        m_flow.unlink(m_spoolId, {m_tag});
        break;
    case Action::Weigh:
        m_flow.weigh(m_spool, m_scale, m_emptySpool);
        break;
    case Action::Retire:
        m_flow.retire(m_spool);
        break;
    case Action::Places:
        m_flow.locations();
        break;
    case Action::Relocate:
        m_flow.relocate(m_spool.id, m_location);
        break;
    case Action::Offer:
        m_flow.offer(m_tag, m_values);
        break;
    case Action::Create: // the same offer again: nothing comes twice
        m_flow.create(m_view.offer, m_choice, m_fullWeight);
        break;
    }
    step(m_flow.begin(osc::spoolman::plainServer(m_view.server, m_view.user, m_plain)));
}

void Spoolman::answer(bool yes)
{
    if (m_view.state != State::Ask)
        return;
    if (yes && m_view.question.id == "plain-http")
        m_plain.push_back(m_view.server);
    step(m_flow.answer(yes));
}

void Spoolman::step(Flow::Next next)
{
    if (!next.log.empty())
        m_view.message = next.log.back();
    switch (next.kind) {
    case Flow::Next::Kind::None:
        return;
    case Flow::Next::Kind::Ask:
        m_view.state = State::Ask;
        m_askEndMs = 0;
        m_view.question = next.question;
        if (m_view.stored)
            dropPassword();
        return changed();
    case Flow::Next::Kind::Login:
        return step(m_flow.loggedIn());
    case Flow::Next::Kind::Send:
        m_view.state = State::Working;
        changed();
        return send(std::move(next.request));
    case Flow::Next::Kind::Finished:
        return finished();
    }
}

void Spoolman::send(osc::spoolman::Request request)
{
    if (m_view.stored && m_view.hasPassword && m_password.empty()) {
        std::string server, user;
        m_password.reserve(MaxPassword + 1);
        Secrets::State state = read(&server, &user, &m_password);
        if (state == Secrets::State::Ok && (server != m_view.server || user != m_view.user))
            state = Secrets::State::Damaged;
        if (state != Secrets::State::Ok) {
            m_view.secret = state;
            return fail("secret", secretText(state));
        }
    }
    auto call = std::make_unique<Http::Call>();
    call->server = osc::spoolman::parseServer(m_view.server, nullptr);
    call->user = m_view.user;
    call->password.reserve(MaxPassword + 1);
    call->password.append(m_password);
    call->request = std::move(request);
    call->ca = m_ca;
    m_http.send(std::move(call));
}

void Spoolman::fail(const std::string &code, const osc::Text &message)
{
    m_view.state = m_view.action == Action::Places ? State::Idle : State::Failed;
    if (m_view.action == Action::Find && m_online)
        m_passed = m_tag;
    m_view.code = code;
    m_view.message = message;
    if (m_view.stored)
        dropPassword();
    changed();
}

void Spoolman::finished()
{
    Flow::Outcome o = m_flow.takeOutcome();
    if (m_view.stored)
        dropPassword();
    m_view.code = o.code;
    m_view.message = o.message;
    m_view.state = o.ok()                                                   ? State::Done
                   : o.code == osc::code::Declined && o.message.isEmpty() ? State::Idle
                                                                          : State::Failed;
    changed();
    if (o.ok()) {
        m_quietEndMs = 0;
        m_passed.clear();
    } else if (o.code == "network" || o.code == "timeout" || m_view.action == Action::Find) {
        m_quietEndMs = m_nowMs + QuietMs;
        m_passed = m_tag;
    }
    switch (m_view.action) {
    case Action::None:
        return;
    case Action::Check:
        if (!o.ok())
            return;
        m_entered = false;
        if (!m_view.stored)
            save(false);
        return;
    case Action::List:
        if (!o.ok())
            return;
        osc::spoolman::sortSpools(&o.spools, m_order);
        m_view.spools = std::move(o.spools);
        m_view.listed = true;
        m_awaited = false;
        m_view.archived = m_archived;
        m_looked.clear();
        forgetOwner(); // maybe moved meanwhile
        return;
    case Action::Find:
    case Action::Offer:
        if (!o.ok())
            return;
        m_view.ownerKnown = true;
        if (!o.filaments.empty())
            m_view.filament = std::move(o.filaments.front());
        else if (o.spools.empty())
            m_view.offer = std::move(o.offer);
        if (o.spools.empty())
            return;
        m_view.spool = std::move(o.spools.front());
        for (Spool &spool : m_view.spools) {
            if (spool.id == m_view.spool->id)
                spool = *m_view.spool; // newer
        }
        return;
    case Action::Link:
    case Action::Unlink:
        if (o.ok() && m_reply.response.status != 404)
            return moved(m_view.action == Action::Link ? m_spoolId : 0);
        if (m_view.state == State::Idle)
            return;
        // Done in part or moved: load again
        forgetOwner();
        m_view.listed = false;
        return;
    case Action::Weigh:
        if (o.ok()) {
            return change([this, &o](Spool *spool) {
                spool->remainingWeight = o.remaining;
                spool->fullWeight = std::max(spool->fullWeight, o.remaining);
                spool->weightOfFilament = false;
                spool->values.emptySpool = m_emptySpool;
            });
        }
        if (m_view.state != State::Idle)
            m_view.listed = false; // done in part: load again
        return;
    case Action::Retire:
        if (m_view.state == State::Idle)
            return; // declined
        forgetOwner();
        m_view.listed = false;
        return;
    case Action::Places:
        m_view.state = State::Idle; // no error: others can be typed
        if (o.ok())
            m_view.locations = std::move(o.locations);
        return;
    case Action::Relocate:
        if (o.ok())
            return change([this](Spool *spool) { spool->location = m_location; });
        m_view.listed = false; // deleted, or maybe saved
        return;
    case Action::Create:
        if (m_view.state == State::Idle)
            return; // not moved: the offer stays
        if (o.spoolId > 0)
            m_spool = created(o.spoolId, o.ok());
        if (o.sent || o.spoolId > 0) {
            forgetOwner();
            m_view.listed = false;
        }
        if (o.ok()) {
            m_view.spool = m_spool;
            m_view.ownerKnown = true;
            m_view.offer = {};
        }
        return;
    }
}

// As sent; the list brings the rest
Spool Spoolman::created(int id, bool isLinked) const
{
    const bool isNew = m_choice.kind != osc::spoolman::Choice::Kind::Spool;
    Spool spool = isNew ? osc::spoolman::spoolOf(m_choice.filament) : m_choice.spool;
    spool.id = id;
    if (isNew && m_fullWeight > 0) {
        spool.fullWeight = m_fullWeight;
        spool.weightOfFilament = false;
    }
    if (isNew && m_view.offer.tag.emptySpool)
        spool.values.emptySpool = m_view.offer.tag.emptySpool;
    if (isLinked)
        spool.tags.push_back(m_view.offer.uid);
    return spool;
}

void Spoolman::change(const std::function<void(Spool *)> &apply)
{
    apply(&m_spool);
    if (m_view.spool && m_view.spool->id == m_spool.id)
        apply(&*m_view.spool);
    for (Spool &spool : m_view.spools) {
        if (spool.id == m_spool.id)
            apply(&spool);
    }
}

void Spoolman::forgetOwner()
{
    m_view.ownerKnown = false;
    m_view.spool.reset();
    m_view.filament.reset();
}

// The same change in the list
void Spoolman::moved(int spoolId)
{
    forgetOwner();
    m_view.ownerKnown = true;
    for (Spool &spool : m_view.spools) {
        std::vector<std::string> &tags = spool.tags;
        tags.erase(std::remove_if(tags.begin(), tags.end(),
                                  [this](const std::string &t) { return osc::spoolman::normalizeUid(t) == m_tag; }),
                   tags.end());
        if (spool.id != spoolId)
            continue;
        tags.push_back(m_tag);
        m_view.spool = spool;
    }
    if (spoolId && !m_view.spool) // not in the list: load again
        m_view.ownerKnown = m_view.listed = false;
}

void Spoolman::tick(bool online, long long nowMs)
{
    if (online && !m_online)
        m_quietEndMs = 0;
    m_online = online;
    m_nowMs = nowMs;
    while (m_http.next(&m_reply))
        step(m_flow.answered(m_reply.response));
    if (m_view.state != State::Ask)
        m_askEndMs = 0;
    else if (!m_askEndMs)
        m_askEndMs = nowMs + AskMs;
    else if (nowMs >= m_askEndMs)
        answer(false); // else the screen never goes dark
    if (m_view.state == State::Working || m_view.state == State::Ask)
        return;
    // A failed list is still to be seen
    if (std::exchange(m_placesWanted, false) && (m_view.state != State::Failed || m_view.action != Action::List))
        return start(Action::Places);
    if (m_view.listed && !m_tag.empty() && m_looked != m_tag)
        lookUp(m_view.state != State::Failed || m_view.action != Action::List);
}

} // namespace osd

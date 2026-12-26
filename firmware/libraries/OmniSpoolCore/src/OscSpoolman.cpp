#include "OscSpoolman.h"

#include "OscOpenSpool.h"
#include "OscProtocol.h"
#include "OscReply.h"
#include "OscStrings.h"

#include <algorithm>
#include <array>
#include <iterator>

namespace osc::spoolman {

namespace {

const char ApiPath[] = "/api/v1";
// Column size in Spoolman (spoolman/tags/__init__.py)
constexpr std::size_t MaxUidHexDigits = 64;

bool isDigit(char c)
{
    return c >= '0' && c <= '9';
}

std::string tagPath(const Holder &holder, const std::string &uid)
{
    return (holder.spoolId > 0 ? "/spool/" + std::to_string(holder.spoolId)
                               : "/filament/" + std::to_string(holder.filamentId))
        + "/tag/" + uid;
}

Text invalidLink(const std::string &uid, int spoolId)
{
    return OSC_TR("SpoolmanClient", "Invalid tag UID or spool: %1, %2").arg(uid).arg(spoolId);
}

Text badReply()
{
    return OSC_TR("SpoolmanClient", "Unexpected reply from the Spoolman server.");
}

bool isAlnum(char c)
{
    return isDigit(c) || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

// A name, or IPv4 as four plain numbers
bool isHost(const std::string &host)
{
    if (host.empty() || host.size() > 253)
        return false;
    int labels = 0;
    bool number = false, plain = true;
    for (std::size_t from = 0; from <= host.size(); ++labels) {
        const std::size_t to = std::min(host.find('.', from), host.size());
        const std::string label = host.substr(from, to - from);
        if (label.empty() || label.size() > 63 || !isAlnum(label.front()) || !isAlnum(label.back())
            || !std::all_of(label.begin(), label.end(), [](char c) { return isAlnum(c) || c == '-' || c == '_'; }))
            return false;
        const bool digits = std::all_of(label.begin(), label.end(), isDigit);
        number = digits || label.compare(0, 2, "0x") == 0 || label.compare(0, 2, "0b") == 0;
        plain = plain && digits && label.size() <= 3 && toInt(label) <= 255 && (label.size() == 1 || label[0] != '0');
        from = to + 1;
    }
    // Other numbers mean different addresses elsewhere
    return !number || (plain && labels == 4);
}

template <typename Entry>
std::vector<Entry> withTag(const std::vector<Entry> &entries, const std::string &normalized)
{
    std::vector<Entry> matches;
    std::copy_if(entries.begin(), entries.end(), std::back_inserter(matches), [&normalized](const Entry &entry) {
        return std::any_of(entry.tags.begin(), entry.tags.end(),
                           [&normalized](const std::string &tag) { return normalizeUid(tag) == normalized; });
    });
    return matches;
}

} // namespace

std::string Spool::firstColor() const
{
    return openspool::normalizeHex(colorHex.substr(0, colorHex.find(','))).substr(0, 6);
}

bool versionAtLeast(const std::string &version, int major, int minor, int patch)
{
    std::string text = trimmed(version);
    if (!text.empty() && (text[0] == 'v' || text[0] == 'V'))
        text.erase(0, 1);
    std::size_t end = 0;
    while (end < text.size() && (isDigit(text[end]) || text[end] == '.'))
        ++end;
    while (end > 0 && text[end - 1] == '.')
        --end;
    if (end == 0)
        return false;
    std::array<int, 3> have{0, 0, 0};
    std::size_t part = 0;
    for (std::size_t from = 0; from <= end; ++part) {
        const std::size_t to = std::min(text.find('.', from), end);
        bool ok = false;
        const int n = toInt(text.substr(from, to - from), &ok);
        if (!ok)
            return false;
        if (part < have.size())
            have[part] = n;
        from = to + 1;
    }
    const std::array<int, 3> want{major, minor, patch};
    if (have != want)
        return have > want;
    // Pre-release of the minimum is older (SemVer 11)
    return end == text.size() || text[end] == '+';
}

bool supportsTags(const std::string &version)
{
    return versionAtLeast(version, MinMajor, MinMinor, MinPatch);
}

std::string minimumVersion()
{
    return std::to_string(MinMajor) + '.' + std::to_string(MinMinor) + '.' + std::to_string(MinPatch);
}

std::string normalizeUid(const std::string &uid)
{
    // Same rules as spoolman/tags/__init__.py normalize_uid()
    std::string s;
    for (const char c : uid) {
        if ((c >= '\t' && c <= '\r') || c == ' ' || c == ':' || c == '_' || c == '.' || c == '-')
            continue;
        s += c;
    }
    s = upperAscii(std::move(s));
    if (s.compare(0, 2, "0X") == 0)
        s.erase(0, 2);
    const bool hex = std::all_of(s.begin(), s.end(), [](char c) { return isDigit(c) || (c >= 'A' && c <= 'F'); });
    return hex && s.size() <= MaxUidHexDigits && s.size() % 2 == 0 ? s : std::string();
}

std::string Server::text() const
{
    if (!isValid())
        return {};
    return (secure ? "https://" : "http://") + host + (port ? ':' + std::to_string(port) : std::string()) + path;
}

Text badServer()
{
    return OSC_TR("SpoolmanClient", "The server address must start with http:// or https:// and name a host.");
}

Text serverProblem(const std::string &text)
{
    const std::string address = trimmed(text);
    if (address.empty())
        return OSC_TR("SpoolmanClient", "Enter the address of the Spoolman server.");
    const std::size_t colon = address.find("://");
    const std::string scheme = upperAscii(address.substr(0, std::min<std::size_t>(colon, 6)));
    if (colon == std::string::npos || (scheme != "HTTP" && scheme != "HTTPS"))
        return badServer();
    const std::size_t from = colon + 3, end = std::min(address.find_first_of("/?#", from), address.size());
    if (address.substr(from, end - from).find('@') != std::string::npos)
        return OSC_TR("SpoolmanClient", "Enter the user name and password in their own fields, not in the "
                                        "server address.");
    if (address.find_first_of("?#", end) != std::string::npos)
        return OSC_TR("SpoolmanClient", "The server address must not contain \"?\" or \"#\".");
    return {};
}

Server parseServer(const std::string &text, Text *error)
{
    const auto fail = [error](const Text &message) {
        if (error)
            *error = message;
        return Server();
    };
    if (const Text problem = serverProblem(text); !problem.isEmpty())
        return fail(problem);
    const Text bad = badServer();
    const std::string address = trimmed(text);
    const std::size_t from = address.find("://") + 3, end = std::min(address.find('/', from), address.size());
    const std::string authority = address.substr(from, end - from);

    Server server;
    server.secure = from == 8; // https://
    server.host = authority.substr(0, authority.find(':'));
    for (char &c : server.host)
        c = c >= 'A' && c <= 'Z' ? static_cast<char>(c + 0x20) : c;
    if (server.host.size() < authority.size()) {
        const std::string port = authority.substr(server.host.size() + 1);
        if (port.empty() || port.size() > 5 || !std::all_of(port.begin(), port.end(), isDigit))
            return fail(bad);
        server.port = toInt(port);
        if (server.port < 1 || server.port > 65535)
            return fail(bad);
    }
    server.path = address.substr(end);
    while (!server.path.empty() && server.path.back() == '/')
        server.path.pop_back();
    const bool good = std::all_of(server.path.begin(), server.path.end(), [](char c) {
        return isAlnum(c) || c == '/' || c == '-' || c == '.' || c == '_' || c == '~';
    });
    return good && isHost(server.host) ? server : fail(bad);
}

Text tooLongForDevice()
{
    return OSC_TR("SpoolmanClient", "Server address, user name or password is too long for the device.");
}

Text deviceProblem(const std::string &server, const std::string &user, const std::string &password)
{
    Text error;
    const Server parsed = parseServer(server, &error);
    if (!parsed.isValid())
        return error;
    if (parsed.host == "localhost" || parsed.host.compare(0, 4, "127.") == 0)
        //: %1 = localhost or 127.0.0.1
        return OSC_TR("SpoolmanClient", "%1 only works on the computer itself. Enter the name or address the "
                                        "computer has in the network.").arg(parsed.host);
    if (parsed.text().size() > MaxServer || user.size() > MaxUser || password.size() > MaxPassword)
        return tooLongForDevice();
    return {};
}

std::string origin(const std::string &address)
{
    const std::size_t scheme = address.find("://");
    if (scheme == std::string::npos)
        return {};
    std::string out = address.substr(0, address.find('/', scheme + 3));
    const std::string usual = out.compare(0, 8, "https://") == 0 ? ":443" : ":80";
    if (out.size() > usual.size() && out.compare(out.size() - usual.size(), usual.size(), usual) == 0)
        out.resize(out.size() - usual.size());
    return out;
}

bool sameOrigin(const std::string &a, const std::string &b)
{
    return !origin(a).empty() && origin(a) == origin(b);
}

std::string plainServer(const std::string &address, const std::string &user, const std::vector<std::string> &agreed)
{
    const bool ask = address.compare(0, 7, "http://") == 0 && !user.empty()
        && std::find(agreed.begin(), agreed.end(), address) == agreed.end();
    return ask ? address : std::string();
}

std::string errorCode(Error error)
{
    switch (error) {
    case Error::None: return {};
    case Error::Input: return SP_ERR_INVALID_ARGUMENT;
    case Error::Network: return "network";
    case Error::Timeout: return "timeout";
    case Error::Http: return "http";
    case Error::BadReply: return "bad_reply";
    case Error::TooOld: return "too_old";
    case Error::Conflict: return "conflict";
    case Error::NotLinked: return "not_linked";
    }
    return code::Failed;
}

// ---- Job

Job::Next Job::check()
{
    return begin(Kind::Check, {}, 0, {});
}

Job::Next Job::fetchSpools(bool withArchived)
{
    begin(Kind::Spools, {}, 0, {});
    return send(State::List, "GET", "/spool", withArchived ? "allow_archived=true" : "");
}

Job::Next Job::findSpools(const std::string &uid)
{
    return begin(Kind::FindSpools, {uid}, 0, {});
}

Job::Next Job::findFilaments(const std::string &uid)
{
    return begin(Kind::FindFilaments, {uid}, 0, {});
}

Job::Next Job::link(int spoolId, const std::string &uid, const std::string &format)
{
    return begin(Kind::Link, {uid}, spoolId, format);
}

Job::Next Job::move(const Holder &from, int spoolId, const std::string &uid, const std::string &format)
{
    m_from = from;
    return begin(Kind::Move, {uid}, spoolId, format);
}

Job::Next Job::unlink(int spoolId, const std::vector<std::string> &uids)
{
    m_from = {spoolId, 0};
    return begin(Kind::Unlink, uids, spoolId, {});
}

Job::Next Job::begin(Kind kind, const std::vector<std::string> &uids, int spoolId, const std::string &format)
{
    m_kind = kind;
    m_state = State::Idle;
    m_uids.clear();
    m_index = 0;
    m_spoolId = spoolId;
    m_format = format;
    m_result = {};
    m_version.clear();
    m_spools.clear();
    m_filaments.clear();
    m_log.clear();
    const bool find = kind == Kind::FindSpools || kind == Kind::FindFilaments;
    const bool change = kind == Kind::Link || kind == Kind::Move || kind == Kind::Unlink;
    for (const std::string &uid : uids) {
        const std::string normalized = normalizeUid(uid);
        if (find && normalized.empty())
            return fail(Error::Input, OSC_TR("SpoolmanClient", "Invalid tag UID: %1").arg(uid));
        if (change && (normalized.empty() || spoolId <= 0 || (kind == Kind::Move && !m_from.isValid())))
            return fail(Error::Input, invalidLink(uid, spoolId));
        m_uids.push_back(normalized);
    }
    if (change && m_uids.empty())
        return fail(Error::NotLinked, OSC_TR("SpoolmanClient", "Spool %1 has no linked tag.").arg(spoolId));
    return send(State::Info, "GET", "/info");
}

Job::Next Job::send(State state, const char *verb, const std::string &path, const std::string &query,
                    const std::string &body)
{
    m_state = state;
    Next next;
    next.request = {verb, ApiPath + path, query, body};
    next.log.swap(m_log);
    return next;
}

Job::Next Job::finish()
{
    m_state = State::Idle;
    Next next;
    next.finished = true;
    next.log.swap(m_log);
    return next;
}

Job::Next Job::fail(Error error, const Text &message)
{
    m_result.error = error;
    m_result.message = message;
    return finish();
}

Job::Next Job::answered(const Response &response)
{
    const int status = response.kind == Response::Kind::Answer ? response.status : 0;
    m_result = {};
    m_result.httpStatus = status;
    if (response.kind == Response::Kind::Timeout) {
        m_result.error = Error::Timeout;
        m_result.message = OSC_TR("SpoolmanClient", "The Spoolman server did not answer within %1 s.")
                               .arg(response.detail);
    } else if (response.kind == Response::Kind::Unreachable) {
        m_result.error = Error::Network;
        m_result.message = OSC_TR("SpoolmanClient", "The Spoolman server cannot be reached: %1").arg(response.detail);
    } else if (status >= 300 && status < 400) {
        m_result.error = Error::Http;
        m_result.message = OSC_TR("SpoolmanClient", "The Spoolman server redirects to %1. Check the server address "
                                                    "(http or https, base path).").arg(response.location);
    } else if (status < 200 || status >= 300) {
        m_result.error = Error::Http;
        // Spoolman error bodies carry "message"
        JsonObject object;
        const std::string message =
            m_parser.object(response.body, &object) ? stringAt(object, "message") : std::string();
        const Text detail = message.empty() ? response.detail : Text("", "%1").arg(message);
        m_result.message = detail.isEmpty()
            ? OSC_TR("SpoolmanClient", "The Spoolman server answered with HTTP %1.").arg(status)
            : OSC_TR("SpoolmanClient", "The Spoolman server answered with HTTP %1: %2").arg(status).arg(detail);
    }
    switch (m_state) {
    case State::Idle:
        break;
    case State::Info: {
        if (!m_result.ok())
            return finish();
        JsonObject object;
        const JsonValue version = m_parser.object(response.body, &object) ? jsonValue(object, "version") : JsonValue();
        if (version.kind != JsonValue::Kind::String)
            return fail(Error::BadReply, badReply());
        m_version = version.text;
        return afterInfo();
    }
    case State::List:
        return m_result.ok() ? onList(response.body) : finish();
    case State::Delete:
        return onDeleted();
    case State::Post:
        return onPosted(response.body);
    }
    return finish();
}

Job::Next Job::afterInfo()
{
    if (m_kind == Kind::Check)
        return finish();
    if (!supportsTags(m_version)) {
        m_result.httpStatus = 0; // no request for tags was sent
        const Text needed = OSC_TR("SpoolmanClient", "Spoolman %1 or newer is needed (this server: %2).")
                                .arg(minimumVersion());
        return fail(Error::TooOld, m_version.empty() ? Text(needed).arg(OSC_TR("SpoolmanClient", "unknown"))
                                                     : Text(needed).arg(m_version));
    }
    switch (m_kind) {
    case Kind::FindSpools:
        return send(State::List, "GET", "/spool", "tag=" + m_uids.front() + "&allow_archived=true");
    case Kind::FindFilaments:
        return send(State::List, "GET", "/filament", "tag=" + m_uids.front());
    case Kind::Link:
        return postTag();
    case Kind::Move:
    case Kind::Unlink:
        return deleteTag();
    case Kind::Check:
    case Kind::Spools:
        break;
    }
    return finish();
}

Job::Next Job::onList(const Bytes &body)
{
    const bool good = m_kind == Kind::FindFilaments ? m_parser.filaments(body, &m_filaments)
                                                    : m_parser.spools(body, &m_spools);
    if (!good) {
        m_spools.clear();
        m_filaments.clear();
        return fail(Error::BadReply, badReply());
    }
    // Do not trust the filter alone
    if (m_kind == Kind::FindSpools)
        m_spools = withTag(m_spools, m_uids.front());
    else if (m_kind == Kind::FindFilaments)
        m_filaments = withTag(m_filaments, m_uids.front());
    return finish();
}

Job::Next Job::deleteTag()
{
    return send(State::Delete, "DELETE", tagPath(m_from, m_uids[m_index]));
}

Job::Next Job::onDeleted()
{
    const std::string &uid = m_uids[m_index];
    if (m_kind == Kind::Move) {
        // Two requests: Spoolman has no atomic move
        const Text source = m_from.spoolId > 0 ? OSC_TR("SpoolmanClient", "spool %1").arg(m_from.spoolId)
                                               : OSC_TR("SpoolmanClient", "filament %1").arg(m_from.filamentId);
        if (!m_result.ok()) {
            m_result.message = OSC_TR("SpoolmanClient", "Unlinking tag %1 from %2 failed: %3")
                                   .arg(uid).arg(source).arg(m_result.message);
            return finish();
        }
        return postTag();
    }
    if (m_result.httpStatus == 404) { // removed meanwhile: the others still go
        m_log.push_back(OSC_TR("SpoolmanClient", "Tag %1 was no longer linked to spool %2.").arg(uid).arg(m_spoolId));
    } else if (!m_result.ok()) {
        m_result.message = OSC_TR("SpoolmanClient", "Unlinking tag %1 from spool %2 failed: %3")
                               .arg(uid).arg(m_spoolId).arg(m_result.message);
        return finish();
    } else {
        m_log.push_back(OSC_TR("SpoolmanClient", "Tag %1 unlinked from spool %2.").arg(uid).arg(m_spoolId));
    }
    if (++m_index < m_uids.size())
        return deleteTag();
    m_result = {};
    return finish();
}

Job::Next Job::postTag()
{
    JsonObject body{{"uid", jsonString(m_uids.front())}};
    if (!m_format.empty())
        jsonInsert(&body, "format", jsonString(m_format));
    return send(State::Post, "POST", "/spool/" + std::to_string(m_spoolId) + "/tag", {}, compactJson(body));
}

Job::Next Job::onPosted(const Bytes &body)
{
    const std::string &uid = m_uids.front();
    if (m_result.httpStatus == 409) {
        JsonObject object;
        m_result.error = Error::Conflict;
        if (m_parser.object(body, &object))
            m_result.holder = {std::max(intAt(object, "spool_id"), 0), std::max(intAt(object, "filament_id"), 0)};
        const Holder &holder = m_result.holder;
        if (holder.spoolId > 0)
            m_result.message = OSC_TR("SpoolmanClient", "Tag %1 is already linked to spool %2.")
                                   .arg(uid).arg(holder.spoolId);
        else if (holder.filamentId > 0)
            m_result.message = OSC_TR("SpoolmanClient", "Tag %1 is already linked to filament %2.")
                                   .arg(uid).arg(holder.filamentId);
    }
    if (m_kind == Kind::Move) {
        if (!m_result.ok())
            m_result.message = OSC_TR("SpoolmanClient", "Tag %1 is now not linked to anything: %2")
                                   .arg(uid).arg(m_result.message);
    }
    return finish();
}

// ---- Flow

void Flow::spools(bool withArchived)
{
    m_action = Action::Spools;
    m_archived = withArchived;
}

void Flow::link(int spoolId, const std::string &uid)
{
    const std::string normalized = normalizeUid(uid);
    m_action = Action::Link;
    m_spoolId = spoolId;
    m_uids = {normalized.empty() ? uid : normalized};
}

void Flow::unlink(int spoolId, const std::vector<std::string> &uids)
{
    m_action = Action::Unlink;
    m_spoolId = spoolId;
    m_uids = uids;
}

void Flow::find(const std::string &uid)
{
    const std::string normalized = normalizeUid(uid);
    m_action = Action::FindSpools;
    m_uids = {normalized.empty() ? uid : normalized};
}

Flow::Next Flow::begin(const std::string &plainServer)
{
    // Used before: from the start again
    if (m_action == Action::Move)
        m_action = Action::Link;
    else if (m_action == Action::FindFilaments)
        m_action = Action::FindSpools;
    m_outcome = {};
    m_log.clear();
    m_plainServer = plainServer;
    if (m_action != Action::Unlink)
        return login();
    if (m_uids.empty())
        return run(m_action); // ends with not_linked
    Question question;
    question.id = "spoolman-unlink";
    question.title = OSC_TR("SpoolmanLink", "Unlink tag");
    if (m_uids.size() == 1) {
        question.text = OSC_TR("SpoolmanLink", "Unlink tag %1 from spool %2 in Spoolman? The data on the tag stays.")
                            .arg(uid()).arg(m_spoolId);
    } else {
        std::string uids;
        for (const std::string &one : m_uids)
            uids += (uids.empty() ? "" : "\n") + one;
        //: %1 = spool number, %2 = tag UIDs, one per line
        question.text = OSC_TR("SpoolmanLink", "Unlink these tags from spool %1 in Spoolman? The data on the tags "
                                               "stays.\n\n%2").arg(m_spoolId).arg(uids);
    }
    return ask(std::move(question));
}

Flow::Next Flow::login()
{
    if (!m_plainServer.empty()) {
        Question question;
        question.id = "plain-http";
        question.kind = Question::Kind::Warning;
        question.title = OSC_TR("SpoolmanLink", "Unencrypted connection");
        question.text = OSC_TR("SpoolmanLink", "%1 uses http:// without encryption. The user name and "
                                               "password can be read on the way to the server.\n\n"
                                               "Send them anyway? An https:// address (e.g. through a "
                                               "reverse proxy) avoids this.").arg(m_plainServer);
        return ask(std::move(question));
    }
    Next next;
    next.kind = m_due = Next::Kind::Login;
    return next;
}

Flow::Next Flow::ask(Question question)
{
    m_asked = question.id;
    Next next;
    next.kind = m_due = Next::Kind::Ask;
    next.question = std::move(question);
    next.log.swap(m_log);
    return next;
}

Flow::Next Flow::answer(bool yes)
{
    if (m_due != Next::Kind::Ask)
        return {};
    if (m_asked == "plain-http") {
        if (!yes)
            return declined(OSC_TR("SpoolmanLink", "Nothing sent: the password goes over http:// "
                                                   "only after you confirm the warning."));
        m_plainServer.clear();
        return login();
    }
    if (m_asked == "spoolman-unlink")
        return yes ? login() : declined({});
    if (!yes) {
        const Holder holder = m_outcome.holder;
        m_outcome = {};
        m_outcome.holder = holder;
        return declined({});
    }
    return run(Action::Move);
}

Flow::Next Flow::declined(const Text &message)
{
    m_outcome.code = code::Declined;
    return finish(message);
}

Flow::Next Flow::loggedIn()
{
    return m_due == Next::Kind::Login ? run(m_action) : Next();
}

Flow::Next Flow::answered(const Response &response)
{
    return m_due == Next::Kind::Send ? advance(m_job.answered(response)) : Next();
}

Flow::Next Flow::run(Action action)
{
    m_action = action;
    switch (action) {
    case Action::Check:
        break;
    case Action::Spools:
        return advance(m_job.fetchSpools(m_archived));
    case Action::Link:
        return advance(m_job.link(m_spoolId, uid(), {}));
    case Action::Move:
        return advance(m_job.move(m_outcome.holder, m_spoolId, uid(), {}));
    case Action::Unlink:
        return advance(m_job.unlink(m_spoolId, m_uids));
    case Action::FindSpools:
        return advance(m_job.findSpools(uid()));
    case Action::FindFilaments:
        return advance(m_job.findFilaments(uid()));
    }
    return advance(m_job.check());
}

Flow::Next Flow::advance(Job::Next job)
{
    m_log.insert(m_log.end(), job.log.begin(), job.log.end());
    if (!m_log.empty())
        m_outcome.message = m_log.back();
    if (job.finished)
        return ended();
    Next next;
    next.kind = m_due = Next::Kind::Send;
    next.log.swap(m_log);
    next.request = std::move(job.request);
    return next;
}

void Flow::tell(const Text &message)
{
    if (message.isEmpty())
        return;
    m_outcome.message = message;
    m_log.push_back(message);
}

// The text is shown, too
Flow::Next Flow::finish(const Text &message)
{
    tell(message);
    Next next;
    next.kind = m_due = Next::Kind::Finished;
    next.log.swap(m_log);
    return next;
}

Flow::Next Flow::ended()
{
    const Result &r = m_job.result();
    if (r.ok() && m_action == Action::FindSpools && m_job.spools().empty())
        return run(Action::FindFilaments); // a tag can also identify a filament
    m_outcome.code = errorCode(r.error);
    m_outcome.httpStatus = r.httpStatus;
    m_outcome.sent = r.ok() || r.httpStatus > 0;
    m_outcome.version = m_action == Action::Check ? m_job.version() : std::string();
    m_outcome.spools = m_job.takeSpools();
    m_outcome.filaments = m_job.takeFilaments();
    if (m_action == Action::Move)
        m_outcome.moveTried = true; // holder: the former owner
    else
        m_outcome.holder = r.holder;
    if (!r.ok()) {
        if (m_action != Action::Link || r.error != Error::Conflict || !r.holder.isValid())
            return finish(r.message);
        const Text source = r.holder.spoolId > 0 ? OSC_TR("SpoolmanLink", "spool %1").arg(r.holder.spoolId)
                                                 : OSC_TR("SpoolmanLink", "filament %1").arg(r.holder.filamentId);
        Question question;
        question.id = "spoolman-move";
        question.title = OSC_TR("SpoolmanLink", "Move tag");
        question.text = OSC_TR("SpoolmanLink", "Tag %1 is linked to %2. Unlink it there and link it to "
                                               "spool %3?").arg(uid()).arg(source).arg(m_spoolId);
        return ask(std::move(question));
    }
    switch (m_action) {
    case Action::Check:
        if (supportsTags(m_outcome.version))
            return finish(OSC_TR("SpoolmanLink", "Connected to Spoolman %1.").arg(m_outcome.version));
        return finish(OSC_TR("SpoolmanLink", "Connected to Spoolman %1. Linking tags needs Spoolman "
                                             "%2 or newer.").arg(m_outcome.version).arg(minimumVersion()));
    case Action::Link:
    case Action::Move:
        return finish(OSC_TR("SpoolmanLink", "Tag %1 linked to spool %2.").arg(uid()).arg(m_spoolId));
    case Action::FindSpools:
        return finish(OSC_TR("SpoolmanLink", "Tag %1 belongs to spool %2.")
                          .arg(uid()).arg(m_outcome.spools.front().id));
    case Action::FindFilaments: {
        if (m_outcome.filaments.empty())
            return finish(OSC_TR("SpoolmanLink", "No spool or filament is linked to tag %1.").arg(uid()));
        const Filament &filament = m_outcome.filaments.front();
        const std::string name = filament.vendor
            + (filament.vendor.empty() || filament.name.empty() ? "" : " - ") + filament.name;
        const Text text = name.empty() ? OSC_TR("SpoolmanLink", "Tag %1 belongs to filament %2.")
                                       : OSC_TR("SpoolmanLink", "Tag %1 belongs to filament %2 (%3).");
        Text filled = Text(text).arg(uid()).arg(filament.id);
        return finish(name.empty() ? filled : filled.arg(name));
    }
    case Action::Spools:
    case Action::Unlink:
        break;
    }
    return finish({}); // the log says it
}

} // namespace osc::spoolman

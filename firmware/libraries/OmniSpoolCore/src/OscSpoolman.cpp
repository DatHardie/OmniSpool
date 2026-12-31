#include "OscSpoolman.h"

#include "OscJsonList.h"
#include "OscOpenSpool.h"
#include "OscProtocol.h"
#include "OscReply.h"
#include "OscStrings.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <limits>
#include <string_view>
#include <tuple>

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

JsonValue number(double value)
{
    return {JsonValue::Kind::Number, exactNumberText(value)};
}

} // namespace

std::string Spool::firstColor() const
{
    return openspool::normalizeHex(colorHex.substr(0, colorHex.find(','))).substr(0, 6);
}

std::string productName(const std::string &vendor, const std::string &material, const std::string &name)
{
    std::string out;
    // Many names start with the material
    for (const std::string &part : {vendor, name.find(material) == std::string::npos ? material : std::string(), name}) {
        if (!part.empty())
            out += (out.empty() ? "" : " ") + part;
    }
    return out;
}

Text weighProblem(const Spool &spool, double scale, double emptySpool)
{
    if (scale < emptySpool)
        return OSC_TR("SpoolmanLink", "Lighter than the empty spool");
    // Spoolman needs the full weight for 0 g
    if (scale <= emptySpool && spool.fullWeight <= 0)
        return OSC_TR("SpoolmanLink", "Nothing left: use \"Spool empty\"");
    return {};
}

const char *orderId(Order order)
{
    switch (order) {
    case Order::Number: return "number";
    case Order::Newest: return "newest";
    case Order::LastUsed: return "last_used";
    case Order::Brand: return "brand";
    case Order::Material: return "material";
    case Order::Location: return "location";
    case Order::Left: return "left";
    }
    return "";
}

Order orderOf(const std::string &id)
{
    const auto order = std::find_if(std::begin(Orders), std::end(Orders), [&id](Order o) { return id == orderId(o); });
    return order == std::end(Orders) ? Order::Number : *order;
}

Text orderText(Order order)
{
    switch (order) {
    case Order::Number: return OSC_TR("SpoolmanLink", "By number");
    case Order::Newest: return OSC_TR("SpoolmanLink", "Newest first");
    case Order::LastUsed: return OSC_TR("SpoolmanLink", "Last used first");
    case Order::Brand: return OSC_TR("SpoolmanLink", "By brand");
    case Order::Material: return OSC_TR("SpoolmanLink", "By material");
    case Order::Location: return OSC_TR("SpoolmanLink", "By location");
    case Order::Left: return OSC_TR("SpoolmanLink", "Least left first");
    }
    return {};
}

void sortSpools(std::vector<Spool> *spools, Order order)
{
    struct Key
    {
        double number = 0;
        std::size_t from = 0, size = 0; // in texts
        int tie = 0;
        std::size_t at = 0;
    };
    std::string texts; // one block: spares a display's memory
    const auto add = [&texts](const std::string &part) {
        texts += part.empty() ? "\xFF" : fold(part); // missing ones last
        texts += '\0';
    };
    std::vector<Key> keys;
    keys.reserve(spools->size());
    for (const Spool &s : *spools) {
        Key key;
        key.from = texts.size();
        key.tie = s.id;
        key.at = keys.size();
        switch (order) {
        case Order::Number:
            break;
        case Order::Newest:
            key.tie = -s.id;
            break;
        case Order::LastUsed:
            // Below 0, so later is less; never: 0
            for (const char c : s.lastUsed) {
                if (isDigit(c))
                    key.number = key.number * 10 - (c - '0');
            }
            if (s.lastUsed.empty())
                key.tie = -s.id;
            break;
        case Order::Brand:
            add(s.vendor);
            add(s.material);
            add(s.filament);
            break;
        case Order::Material:
            add(s.material);
            add(s.vendor);
            add(s.filament);
            break;
        case Order::Location:
            add(s.location);
            break;
        case Order::Left:
            key.number = s.remainingWeight.value_or(std::numeric_limits<double>::infinity());
            break;
        }
        key.size = texts.size() - key.from;
        keys.push_back(key);
    }
    const auto rank = [all = std::string_view(texts)](const Key &key) {
        return std::tuple(key.number, all.substr(key.from, key.size), key.tie);
    };
    std::sort(keys.begin(), keys.end(), [&rank](const Key &a, const Key &b) { return rank(a) < rank(b); });
    std::vector<Spool> sorted;
    sorted.reserve(keys.size());
    for (const Key &key : keys)
        sorted.push_back(std::move((*spools)[key.at]));
    *spools = std::move(sorted);
}

Text nothingText(std::size_t loaded, bool withoutTag, bool searched)
{
    if (!withoutTag || loaded == 0)
        return OSC_TR("SpoolmanLink", "No spool found");
    return searched ? OSC_TR("SpoolmanLink", "No spool without tag found")
                    : OSC_TR("SpoolmanLink", "Every spool has a tag");
}

std::vector<std::string> knownLocations(const std::vector<std::string> &own, const std::vector<Spool> &spools)
{
    std::vector<std::string> places;
    const auto add = [&places](const std::string &place) {
        if (!place.empty() && std::find(places.begin(), places.end(), place) == places.end())
            places.push_back(place);
    };
    for (const std::string &place : own)
        add(place);
    const auto listed = static_cast<std::ptrdiff_t>(places.size());
    for (const Spool &spool : spools)
        add(spool.location);
    // The same whatever the order of the spools
    std::sort(places.begin() + listed, places.end(), [](const std::string &a, const std::string &b) {
        return std::pair(fold(a), a) < std::pair(fold(b), b);
    });
    return places;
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

Job::Next Job::scan(const std::string &uid, const std::string &readerId)
{
    if (Next invalid = begin(Kind::Scan, {uid}, 0, {}); invalid.finished)
        return invalid;
    JsonObject body{{"uid", jsonString(m_uids.front())}};
    if (!readerId.empty())
        jsonInsert(&body, "reader_id", jsonString(readerId));
    return send(State::Scan, "POST", "/tag/scan", {}, compactJson(body));
}

Job::Next Job::fetchHolder(const Holder &holder, const std::string &uid)
{
    begin(holder.spoolId > 0 ? Kind::FindSpools : Kind::FindFilaments, {uid}, 0, {});
    return search();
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

Job::Next Job::weigh(const Spool &spool, double scale, double emptySpool)
{
    begin(Kind::Weigh, {}, spool.id, {});
    m_scale = scale;
    m_remaining = netWeight(scale, emptySpool);
    JsonObject fields;
    if (spool.values.emptySpool != emptySpool)
        jsonInsert(&fields, "spool_weight", number(emptySpool));
    // Spoolman 0.27.0 takes 0 g as not given
    m_byScale = emptySpool > 0;
    // Without its own, Spoolman tells a wrong rest
    if (!m_byScale || spool.fullWeight <= 0 || spool.weightOfFilament)
        jsonInsert(&fields, "initial_weight", number(std::max(spool.fullWeight, m_remaining)));
    if (!m_byScale)
        jsonInsert(&fields, "remaining_weight", number(m_remaining));
    return fields.empty() ? measure() : patch(fields);
}

Job::Next Job::retire(const Spool &spool)
{
    begin(Kind::Retire, {}, spool.id, {});
    m_from = {spool.id, 0};
    for (const std::string &uid : spool.tags) {
        if (const std::string normalized = normalizeUid(uid); !normalized.empty())
            m_uids.push_back(normalized);
    }
    m_fullWeight = spool.fullWeight;
    // Tags first: failing leaves it listed
    return m_uids.empty() ? archive() : deleteTag();
}

Job::Next Job::archive()
{
    JsonObject fields{{"archived", jsonBool(true)}};
    if (m_fullWeight > 0)
        jsonInsert(&fields, "used_weight", number(m_fullWeight));
    return patch(fields);
}

Job::Next Job::fetchLocations()
{
    begin(Kind::Locations, {}, 0, {});
    return send(State::Places, "GET", "/setting/locations");
}

Job::Next Job::relocate(int spoolId, const std::string &location)
{
    begin(Kind::Relocate, {}, spoolId, {});
    return patch({{"location", jsonString(location)}});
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
    m_locations.clear();
    m_log.clear();
    m_changed = m_byScale = false;
    const bool find = kind == Kind::FindSpools || kind == Kind::FindFilaments || kind == Kind::Scan;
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
    const bool saved = m_result.ok() || response.kind == Response::Kind::Timeout; // maybe
    m_changed = m_changed || (saved && m_state >= State::Delete);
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
    case State::Scan:
        // Unknown to older servers: ask for the version
        if (status == 404)
            return send(State::Info, "GET", "/info");
        return m_result.ok() ? onList(response.body) : finish();
    case State::Places:
        // A server without them has none
        if (response.kind == Response::Kind::Answer) {
            m_result = {};
            m_result.httpStatus = status;
            readLocations(response.body);
        }
        break;
    case State::Delete:
        return onDeleted();
    case State::Post:
        return onPosted(response.body);
    case State::Patch:
        return m_result.ok() && m_byScale ? measure() : finish();
    case State::Measure: {
        JsonObject object;
        double left = 0;
        // Else as calculated
        if (m_result.ok() && m_parser.object(response.body, &object)
            && toDouble(jsonValue(object, "remaining_weight").text, &left))
            m_remaining = left;
        break;
    }
    }
    return finish();
}

Job::Next Job::patch(const JsonObject &fields)
{
    return send(State::Patch, "PATCH", "/spool/" + std::to_string(m_spoolId), {}, compactJson(fields));
}

Job::Next Job::measure()
{
    return send(State::Measure, "PUT", "/spool/" + std::to_string(m_spoolId) + "/measure", {},
                compactJson({{"weight", number(m_scale)}}));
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
    case Kind::FindFilaments:
        return search();
    case Kind::Link:
        return postTag();
    case Kind::Move:
    case Kind::Unlink:
        return deleteTag();
    case Kind::Scan: // new enough, but refused
        m_result.httpStatus = 404;
        return fail(Error::Http, OSC_TR("SpoolmanClient", "The Spoolman server answered with HTTP %1.").arg(404));
    case Kind::Check:
    case Kind::Spools:
    case Kind::Weigh:
    case Kind::Retire:
    case Kind::Locations:
    case Kind::Relocate:
        break;
    }
    return finish();
}

Job::Next Job::search()
{
    if (m_kind == Kind::FindFilaments)
        return send(State::List, "GET", "/filament", "tag=" + m_uids.front());
    return send(State::List, "GET", "/spool", "tag=" + m_uids.front() + "&allow_archived=true");
}

Job::Next Job::onList(const Bytes &body)
{
    const bool good = m_kind == Kind::Scan            ? m_parser.scan(body, &m_spools, &m_filaments)
                      : m_kind == Kind::FindFilaments ? m_parser.filaments(body, &m_filaments)
                                                      : m_parser.spools(body, &m_spools);
    if (!good) {
        m_spools.clear();
        m_filaments.clear();
        return fail(Error::BadReply, badReply());
    }
    // Do not trust the filter alone
    if (m_kind != Kind::Spools) {
        m_spools = withTag(m_spools, m_uids.front());
        m_filaments = withTag(m_filaments, m_uids.front());
    }
    return finish();
}

// "value" holds a JSON list as text
void Job::readLocations(const Bytes &body)
{
    JsonObject setting;
    const std::string list = m_parser.object(body, &setting) ? stringAt(setting, "value") : std::string();
    JsonList names(list.size(), [this](const std::string &json) {
        JsonObject one;
        std::string name = m_parser.object("{\"name\":" + json + '}', &one) ? stringAt(one, "name") : std::string();
        if (!name.empty())
            m_locations.push_back(std::move(name));
        return true;
    });
    if (!names.feed(list.data(), list.size()) || !names.isComplete())
        m_locations.clear();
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
    return m_kind == Kind::Retire ? archive() : finish();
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

namespace {

Text named(const Text &what, const std::string &name)
{
    return name.empty() ? what : Text("", "%1 (%2)").arg(what).arg(name);
}

} // namespace

void Flow::spools(bool withArchived)
{
    m_action = Action::Spools;
    m_archived = withArchived;
}

void Flow::link(int spoolId, const std::string &uid, const std::string &name)
{
    const std::string normalized = normalizeUid(uid);
    m_action = Action::Link;
    m_spoolId = spoolId;
    m_name = name;
    m_uids = {normalized.empty() ? uid : normalized};
}

void Flow::unlink(int spoolId, const std::vector<std::string> &uids)
{
    m_action = Action::Unlink;
    m_spoolId = spoolId;
    m_uids = uids;
}

void Flow::weigh(const Spool &spool, double scale, double emptySpool)
{
    m_action = Action::Weigh;
    m_spoolId = spool.id;
    m_spool = spool;
    m_scale = scale;
    m_emptySpool = emptySpool;
}

void Flow::retire(const Spool &spool)
{
    m_action = Action::Retire;
    m_spoolId = spool.id;
    m_spool = spool;
}

void Flow::find(const std::string &uid)
{
    const std::string normalized = normalizeUid(uid);
    m_action = Action::FindSpools;
    m_uids = {normalized.empty() ? uid : normalized};
}

void Flow::scan(const std::string &uid, const std::string &readerId)
{
    m_action = Action::Scan;
    m_uids = {uid};
    m_readerId = readerId;
}

void Flow::locations()
{
    m_action = Action::Locations;
}

void Flow::relocate(int spoolId, const std::string &location)
{
    m_action = Action::Relocate;
    m_spoolId = spoolId;
    m_location = trimmed(location);
}

Flow::Next Flow::begin(const std::string &plainServer)
{
    // Used before: from the start again
    if (m_action == Action::Move || m_action == Action::Holder)
        m_action = Action::Link;
    else if (m_action == Action::FindFilaments)
        m_action = Action::FindSpools;
    m_outcome = {};
    m_log.clear();
    m_plainServer = plainServer;
    if (m_action == Action::Retire)
        return askRetire();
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

Flow::Next Flow::askRetire()
{
    Question question;
    question.id = "spoolman-empty";
    question.title = OSC_TR("SpoolmanLink", "Is the spool empty?");
    const Text spool = named(OSC_TR("SpoolmanLink", "spool %1").arg(m_spoolId),
                             productName(m_spool.vendor, m_spool.material, m_spool.filament));
    //: %1 = "spool 5 (Prusament PLA Galaxy Black)"
    question.text = m_spool.tags.empty()
        ? OSC_TR("SpoolmanLink", "This puts %1 into the archive of Spoolman with 0 g left.").arg(spool)
        : m_spool.tags.size() > 1
        ? OSC_TR("SpoolmanLink", "This puts %1 into the archive of Spoolman with 0 g left. Its tags can then be linked "
                                 "to new spools.").arg(spool)
        : OSC_TR("SpoolmanLink", "This puts %1 into the archive of Spoolman with 0 g left. Its tag can then be linked "
                                 "to a new spool.").arg(spool);
    question.acceptText = OSC_TR("SpoolmanLink", "Spool is empty");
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
    if (m_asked == "spoolman-unlink" || m_asked == "spoolman-empty")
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
    case Action::Holder:
        return advance(m_job.fetchHolder(m_outcome.holder, uid()));
    case Action::Move:
        return advance(m_job.move(m_outcome.holder, m_spoolId, uid(), {}));
    case Action::Unlink:
        return advance(m_job.unlink(m_spoolId, m_uids));
    case Action::FindSpools:
        return advance(m_job.findSpools(uid()));
    case Action::FindFilaments:
        return advance(m_job.findFilaments(uid()));
    case Action::Scan:
        return advance(m_job.scan(uid(), m_readerId));
    case Action::Weigh:
        return advance(m_job.weigh(m_spool, m_scale, m_emptySpool));
    case Action::Retire:
        return advance(m_job.retire(m_spool));
    case Action::Locations:
        return advance(m_job.fetchLocations());
    case Action::Relocate:
        return advance(m_job.relocate(m_spoolId, m_location));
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

// Empty name: the holder's data did not come
Flow::Next Flow::askMove(const std::string &holderName)
{
    const Holder &holder = m_outcome.holder;
    const Text source = holder.spoolId > 0 ? OSC_TR("SpoolmanLink", "spool %1").arg(holder.spoolId)
                                           : OSC_TR("SpoolmanLink", "filament %1").arg(holder.filamentId);
    Question question;
    question.id = "spoolman-move";
    question.title = OSC_TR("SpoolmanLink", "Move tag");
    //: %1 = tag UID, %2 and %3 = "spool 5 (Prusament PLA Galaxy Black)"
    question.text = OSC_TR("SpoolmanLink", "Tag %1 is linked to %2. Unlink it there and link it to %3?")
                        .arg(uid()).arg(named(source, holderName))
                        .arg(named(OSC_TR("SpoolmanLink", "spool %1").arg(m_spoolId), m_name));
    return ask(std::move(question));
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
    if (m_action == Action::Holder) {
        const Holder &holder = m_outcome.holder;
        for (const Spool &s : m_job.spools()) {
            if (s.id == holder.spoolId)
                return askMove(productName(s.vendor, s.material, s.filament));
        }
        for (const Filament &f : m_job.filaments()) {
            if (f.id == holder.filamentId)
                return askMove(productName(f.vendor, f.material, f.name));
        }
        return askMove({});
    }
    m_outcome.code = errorCode(r.error);
    m_outcome.httpStatus = r.httpStatus;
    m_outcome.sent = r.ok() || r.httpStatus > 0 || m_job.changed();
    m_outcome.version = m_action == Action::Check ? m_job.version() : std::string();
    m_outcome.spools = m_job.takeSpools();
    m_outcome.filaments = m_job.takeFilaments();
    m_outcome.locations = m_job.locations();
    m_outcome.remaining = m_job.remaining();
    if (m_action == Action::Move)
        m_outcome.moveTried = true; // holder: the former owner
    else
        m_outcome.holder = r.holder;
    if (!r.ok()) {
        if (m_action != Action::Link || r.error != Error::Conflict || !r.holder.isValid())
            return finish(r.message);
        return run(Action::Holder);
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
    case Action::Weigh:
        //: %2 = grams
        return finish(OSC_TR("SpoolmanLink", "Spool %1: %2 g left.").arg(m_spoolId)
                          .arg(numberText(std::round(m_outcome.remaining))));
    case Action::Retire:
        return finish(OSC_TR("SpoolmanLink", "Spool %1 is in the archive.").arg(m_spoolId));
    case Action::Relocate:
        if (m_location.empty())
            return finish(OSC_TR("SpoolmanLink", "Spool %1 has no location now.").arg(m_spoolId));
        //: %1 = spool number, %2 = its place
        return finish(OSC_TR("SpoolmanLink", "Location of spool %1: %2").arg(m_spoolId).arg(m_location));
    case Action::Spools:
    case Action::Scan:
    case Action::Locations:
    case Action::Holder: // asked above
    case Action::Unlink:
        break;
    }
    return finish({}); // the log or the outcome says it
}

} // namespace osc::spoolman

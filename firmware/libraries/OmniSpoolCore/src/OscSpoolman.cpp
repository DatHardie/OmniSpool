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

// 0: out of range, not given
double within(double value, double least, double most)
{
    return value >= least && value <= most ? value : 0;
}

double within(const std::string &text, double least, double most)
{
    double value = 0;
    return toDouble(text, &value) ? within(value, least, most) : 0;
}

double packedWeight(const filamenttag::TagValues &tag)
{
    return within(tag.packed(), MinWeight, MaxWeight);
}

double diameterOf(const filamenttag::TagValues &tag)
{
    return within(tag.diameter, 0.5, 5);
}

bool sameSizes(double weight, double diameter, const Values &values)
{
    return filamenttag::samePackage(weight, diameter, values.weight, values.diameter);
}

// Nothing known tells them apart
bool sameFilament(const Filament &a, const Filament &b)
{
    return filamenttag::sameBrand(a.vendor, b.vendor) && fold(a.material) == fold(b.material)
        && fold(a.name) == fold(b.name) && sameSizes(a.values.weight, a.values.diameter, b.values)
        && (a.colorHex.empty() || b.colorHex.empty() || upperAscii(a.colorHex) == upperAscii(b.colorHex));
}

filamenttag::Match matchOf(const filamenttag::TagValues &tag, const Filament &f, bool withSizes = true)
{
    return filamenttag::match(tag, {f.vendor, f.material, f.name, f.colorHex, withSizes ? f.values.diameter : 0,
                                    withSizes ? f.values.weight : 0});
}

// How well an entry of SpoolmanDB fits
enum Rank { NoFit, Proposal, OtherSize, Certain };

Rank rankOf(const filamenttag::TagValues &tag, const Filament &entry)
{
    using filamenttag::Match;
    const Match match = matchOf(tag, entry);
    if (match != Match::Proposal)
        return match == Match::Certain ? Certain : NoFit;
    return matchOf(tag, entry, false) == Match::Certain ? OtherSize : Proposal;
}

double gramsOf(const Choice &c)
{
    return c.kind == Choice::Kind::Spool && c.spool.fullWeight > 0 ? c.spool.fullWeight : c.filament.values.weight;
}

// Only where rows of one name differ
void nameSizes(std::vector<Choice> *choices)
{
    for (Choice &c : *choices) {
        const auto differs = [&](const std::function<double(const Choice &)> &size) {
            return size(c) > 0 && std::any_of(choices->begin(), choices->end(), [&](const Choice &other) {
                const Filament &a = c.filament, &b = other.filament;
                return size(c) != size(other)
                    && fold(productName(a.vendor, a.material, a.name)) == fold(productName(b.vendor, b.material, b.name));
            });
        };
        if (differs(gramsOf))
            c.size = numberText(std::round(gramsOf(c))) + " g";
        if (differs([](const Choice &one) { return one.filament.values.diameter; }))
            c.size += (c.size.empty() ? "" : ", ") + numberText(c.filament.values.diameter) + " mm";
    }
    std::vector<std::string> more(choices->size()); // the names stay until all are compared
    for (std::size_t i = 0; i < choices->size(); ++i) {
        const Choice &c = (*choices)[i];
        const auto isTwin = [&c](const Choice &other) {
            return (c.kind == Choice::Kind::New) == (other.kind == Choice::Kind::New)
                && (c.filament.id != other.filament.id || c.filament.colorHex != other.filament.colorHex)
                && c.size == other.size && fold(choiceName(c, true)) == fold(choiceName(other, true));
        };
        if (std::any_of(choices->begin(), choices->end(), isTwin))
            more[i] = '#' + (c.filament.id > 0 ? std::to_string(c.filament.id) : upperAscii(c.filament.colorHex));
    }
    for (std::size_t i = 0; i < choices->size(); ++i) {
        std::string &size = (*choices)[i].size;
        if (more[i].size() > 1)
            size += (size.empty() ? "" : ", ") + more[i];
    }
}

// The words of a search, in any order
class Words
{
public:
    explicit Words(const std::string &text)
    {
        const std::string wanted = fold(text);
        for (std::size_t from = 0; from < wanted.size();) {
            const std::size_t to = std::min(wanted.find(' ', from), wanted.size());
            if (to > from)
                m_words.push_back(wanted.substr(from, to - from));
            from = to + 1;
        }
    }
    bool isEmpty() const { return m_words.empty(); }
    bool areIn(const std::string &text) const
    {
        const std::string all = fold(text);
        return std::all_of(m_words.begin(), m_words.end(),
                           [&all](const std::string &word) { return all.find(word) != std::string::npos; });
    }

private:
    std::vector<std::string> m_words;
};

// Column size in Spoolman, in letters
std::string shortened(const std::string &utf8)
{
    std::size_t letters = 0, end = 0;
    for (; end < utf8.size(); ++end) {
        if ((static_cast<unsigned char>(utf8[end]) & 0xC0) != 0x80 && ++letters > 64)
            break;
    }
    return trimmed(utf8.substr(0, end));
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

std::string choiceName(const Choice &choice, bool withMaker)
{
    const Filament &f = choice.filament;
    const std::string name = withMaker || f.name.empty() ? productName(f.vendor, f.material, f.name) : f.name;
    return name + (name.empty() || choice.size.empty() ? "" : ", ") + choice.size;
}

std::vector<Choice> choicesOf(const Offer &offer, const Filament &filament)
{
    std::vector<Choice> out{{Choice::Kind::Filament, filament, {}, {}}};
    for (const Spool &s : offer.spools) {
        if (s.filamentId == filament.id)
            out.push_back({Choice::Kind::Spool, filament, s, {}});
    }
    nameSizes(&out);
    return out;
}

double startWeight(const Offer &offer, const Choice &choice)
{
    const double own = within(offer.tag.weight, MinWeight, MaxWeight); // as weighed
    return own > 0 ? own : choice.filament.values.weight;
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

std::vector<int> searchSpools(const std::vector<Spool> &spools, const std::string &text, bool withoutTag)
{
    const Words words(text);
    std::vector<int> found;
    for (std::size_t i = 0; i < spools.size(); ++i) {
        const Spool &s = spools[i];
        if (withoutTag && s.isTagged())
            continue;
        if (words.isEmpty()
            || words.areIn("#" + std::to_string(s.id) + ' ' + s.vendor + ' ' + s.material + ' ' + s.filament + ' '
                           + s.location))
            found.push_back(static_cast<int>(i));
    }
    return found;
}

std::vector<int> searchFilaments(const std::vector<Filament> &filaments, const std::string &text)
{
    const Words words(text);
    std::vector<int> found;
    for (std::size_t i = 0; i < filaments.size(); ++i) {
        const Filament &f = filaments[i];
        if (words.isEmpty()
            || words.areIn("#" + std::to_string(f.id) + ' ' + f.vendor + ' ' + f.material + ' ' + f.name + ' '
                           + numberText(std::round(f.values.weight)) + " g"))
            found.push_back(static_cast<int>(i));
    }
    return found;
}

Spool spoolOf(const Filament &filament)
{
    Spool spool;
    spool.filamentId = filament.id;
    spool.filament = filament.name;
    spool.vendor = filament.vendor;
    spool.material = filament.material;
    spool.colorHex = filament.colorHex;
    spool.values = filament.values;
    spool.fullWeight = filament.values.weight;
    spool.weightOfFilament = spool.fullWeight > 0;
    return spool;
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
    m_offer = {};
    m_catalog.clear();
    m_page = 0;
    m_rank = NoFit;
    m_density = 0;
    m_changed = m_byScale = false;
    const bool find = kind == Kind::FindSpools || kind == Kind::FindFilaments || kind == Kind::Scan
        || kind == Kind::Offer || kind == Kind::Create;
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
    case State::Filaments:
        return onFilaments(response.body);
    case State::Catalog:
        return onCatalog(response.body);
    case State::Materials:
        if (m_result.ok())
            readDensity(response.body);
        return finishOffer();
    case State::Vendors:
        return m_result.ok() ? onVendors(response.body) : finish();
    case State::NewVendor:
    case State::NewFilament:
    case State::NewSpool:
        return m_result.ok() ? onCreated(response.body) : finish();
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
    case Kind::Offer:
        return listSpools();
    case Kind::Scan: // new enough, but refused
        m_result.httpStatus = 404;
        return fail(Error::Http, OSC_TR("SpoolmanClient", "The Spoolman server answered with HTTP %1.").arg(404));
    case Kind::Check:
    case Kind::Spools:
    case Kind::Weigh:
    case Kind::Retire:
    case Kind::Locations:
    case Kind::Relocate:
    case Kind::Create:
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
    if (m_kind == Kind::Offer || m_kind == Kind::Create)
        return onSpools();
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

void Job::setHolder(const Holder &holder)
{
    const std::string &uid = m_uids.front();
    m_result.error = Error::Conflict;
    m_result.holder = holder;
    if (holder.spoolId > 0)
        m_result.message = OSC_TR("SpoolmanClient", "Tag %1 is already linked to spool %2.")
                               .arg(uid).arg(holder.spoolId);
    else if (holder.filamentId > 0)
        m_result.message = OSC_TR("SpoolmanClient", "Tag %1 is already linked to filament %2.")
                               .arg(uid).arg(holder.filamentId);
}

Job::Next Job::onPosted(const Bytes &body)
{
    if (m_result.httpStatus == 409) {
        JsonObject object;
        m_parser.object(body, &object);
        setHolder({std::max(intAt(object, "spool_id"), 0), std::max(intAt(object, "filament_id"), 0)});
    }
    if (m_kind == Kind::Move) {
        if (!m_result.ok())
            m_result.message = OSC_TR("SpoolmanClient", "Tag %1 is now not linked to anything: %2")
                                   .arg(m_uids.front()).arg(m_result.message);
    }
    return finish();
}

// ---- Job: new spool

namespace {

constexpr std::size_t CatalogPage = 100; // Spoolman gives no more
constexpr int CatalogPages = 10;         // enough for any maker

} // namespace

Job::Next Job::offer(const std::string &uid, const filamenttag::TagValues &tag)
{
    Next next = begin(Kind::Offer, {uid}, 0, {});
    if (!next.finished) {
        m_offer.uid = m_uids.front();
        m_offer.tag = tag;
    }
    return next;
}

Job::Next Job::create(const std::string &uid, const NewSpool &spool)
{
    if (Next invalid = begin(Kind::Create, {uid}, 0, {}); invalid.finished)
        return invalid;
    m_new = spool;
    // A try before may have made some
    return m_new.filament.id > 0 ? listSpools() : send(State::Filaments, "GET", "/filament");
}

Job::Next Job::listSpools()
{
    return send(State::List, "GET", "/spool", "allow_archived=true");
}

Job::Next Job::onSpools()
{
    std::vector<Spool> spools = std::move(m_spools);
    m_spools = withTag(spools, m_uids.front());
    if (m_kind == Kind::Offer) {
        if (!m_spools.empty())
            return finish();
        for (const Spool &s : spools)
            m_offer.lastSpool = std::max(m_offer.lastSpool, s.id);
        const std::size_t most = m_offer.tag.twoTags ? 1 : 0; // tags it may have
        std::copy_if(std::make_move_iterator(spools.begin()), std::make_move_iterator(spools.end()),
                     std::back_inserter(m_spools),
                     [most](const Spool &s) { return s.tags.size() <= most && !s.archived; });
        std::stable_partition(m_spools.begin(), m_spools.end(), [](const Spool &s) { return !s.isTagged(); });
        return send(State::Filaments, "GET", "/filament");
    }
    const std::vector<Spool> owners = std::move(m_spools);
    m_spools.clear();
    // Made by a try before, unused since
    const auto isOurs = [this](const Spool &s) {
        return m_new.again && s.id > m_new.lastSpool && s.filamentId > 0 && s.filamentId == m_new.filament.id
            && filamenttag::samePackage(m_new.weight, 0, s.fullWeight, 0) && s.lastUsed.empty() && s.location.empty();
    };
    if (!owners.empty() && isOurs(owners.front())) {
        m_spoolId = owners.front().id;
        return finish();
    }
    for (const Spool &s : spools) {
        if (isOurs(s) && !s.isTagged() && !s.archived)
            m_spoolId = s.id;
    }
    if (m_spoolId > 0)
        return postTag();
    if (!owners.empty()) {
        setHolder({owners.front().id, 0});
        return finish();
    }
    if (m_new.filament.id > 0)
        return postSpool();
    return m_new.filament.vendorId > 0 || m_new.filament.vendor.empty() ? postFilament()
                                                                         : send(State::Vendors, "GET", "/vendor");
}

Job::Next Job::onFilaments(const Bytes &body)
{
    if (!m_result.ok() || !m_parser.filaments(body, &m_filaments)) {
        m_spools.clear();
        m_filaments.clear();
        return m_result.ok() ? fail(Error::BadReply, badReply()) : finish();
    }
    std::vector<Filament> owners = withTag(m_filaments, m_uids.front());
    if (m_kind == Kind::Create) {
        const std::vector<Filament> filaments = std::move(m_filaments);
        m_filaments.clear();
        if (!owners.empty()) {
            setHolder({0, owners.front().id});
            return finish();
        }
        Filament &wanted = m_new.filament;
        for (const Filament &f : filaments) {
            if (wanted.vendorId <= 0 && !wanted.vendor.empty() && filamenttag::sameBrand(f.vendor, wanted.vendor))
                wanted.vendorId = f.vendorId;
            if (f.id > m_new.lastFilament && sameFilament(f, wanted))
                wanted.id = f.id;
        }
        return listSpools();
    }
    if (!owners.empty()) {
        m_spools.clear();
        m_filaments = std::move(owners);
        return finish();
    }
    for (const Filament &f : m_filaments)
        m_offer.lastFilament = std::max(m_offer.lastFilament, f.id);
    // Its entries always name maker and material
    const filamenttag::TagValues &tag = m_offer.tag;
    return filamenttag::sameBrand(tag.brand, {}) || tag.product().empty() ? onCatalog({}) : searchCatalog();
}

Job::Next Job::searchCatalog()
{
    // Single words: "BambuLab" finds "Bambu Lab"
    const filamenttag::TagValues &tag = m_offer.tag;
    std::string words;
    for (const char c : trimmed(tag.brand) + ' ' + (tag.material.empty() ? tag.detail : tag.material)) {
        if (c >= 'A' && c <= 'Z' && !words.empty() && words.back() >= 'a' && words.back() <= 'z')
            words += ' ';
        words += c == '-' ? ' ' : c;
    }
    return send(State::Catalog, "GET", "/external/filament/search",
                "query=" + percentEncoded(words) + "&limit=" + std::to_string(CatalogPage)
                    + "&offset=" + std::to_string(m_page * CatalogPage));
}

Job::Next Job::onCatalog(const Bytes &body)
{
    const filamenttag::TagValues &tag = m_offer.tag;
    std::vector<Filament> page;
    // Without it, the tag's own values are left
    if (m_state != State::Catalog || !m_result.ok() || !m_parser.catalog(body, &page))
        page.clear();
    for (Filament &entry : page) {
        const Rank rank = rankOf(tag, entry);
        if (rank > m_rank) {
            m_rank = rank;
            m_catalog.clear();
        }
        if (rank == m_rank && rank != NoFit)
            m_catalog.push_back(std::move(entry));
    }
    if (page.size() >= CatalogPage && ++m_page < CatalogPages)
        return searchCatalog();
    const bool needsDensity =
        m_rank < OtherSize && certainFilament() < 0 && newFilament(nullptr).values.density <= 0;
    if (needsDensity && diameterOf(tag) > 0 && !tag.product().empty())
        return send(State::Materials, "GET", "/external/material");
    return finishOffer();
}

// By its exact name; "Flexible (TPU)" is TPU
void Job::readDensity(const Bytes &body)
{
    bool exact = false;
    JsonList materials(body.size(), [this, &exact](const std::string &json) {
        JsonObject one;
        if (exact || !m_parser.object(json, &one))
            return true;
        const std::string name = fold(stringAt(one, "material"));
        const auto is = [&name](const std::string &wanted) {
            const std::string inBrackets = '(' + fold(wanted) + ')';
            return !wanted.empty()
                && (name == fold(wanted)
                    || (name.size() > inBrackets.size()
                        && name.compare(name.size() - inBrackets.size(), inBrackets.size(), inBrackets) == 0));
        };
        exact = is(m_offer.tag.detail);
        if (exact || is(m_offer.tag.material))
            toDouble(jsonValue(one, "density").text, &m_density);
        return true;
    });
    materials.feed(body.data(), body.size());
}

int Job::certainFilament() const
{
    filamenttag::OnlyCertain only;
    for (const Filament &f : m_filaments)
        only.add(f.id, matchOf(m_offer.tag, f));
    return only.id();
}

// entry: of SpoolmanDB; none: the tag alone
Filament Job::newFilament(const Filament *entry) const
{
    const filamenttag::TagValues &tag = m_offer.tag;
    const double weight = packedWeight(tag), diameter = diameterOf(tag), density = within(tag.density, 0.3, 10);
    Filament f;
    Values &v = f.values;
    if (entry) {
        f = *entry;
        // The entry is of another package
        if (!sameSizes(weight, diameter, v)) {
            f.externalId.clear();
            v.emptySpool.reset();
        }
    } else {
        f.vendor = filamenttag::sameBrand(tag.brand, {}) ? std::string() : tag.brand;
        f.material = tag.material.empty() ? tag.detail : tag.material;
        f.name = tag.color.empty() ? tag.detail : tag.color;
        f.colorHex = tag.rgb();
        // So that the next such tag finds it
        if (matchOf(tag, f) == filamenttag::Match::Proposal) {
            if (fold(tag.detail).find(fold(tag.material)) != std::string::npos)
                f.material = tag.detail;
            else if (f.name != tag.detail) // a series
                f.name = tag.detail + ' ' + f.name;
        }
        v.density = m_density;
    }
    f.vendor = shortened(f.vendor);
    f.material = shortened(f.material);
    f.name = shortened(f.name);
    v.weight = weight > 0 ? weight : within(v.weight, MinWeight, MaxWeight);
    v.diameter = diameter > 0 ? diameter : within(v.diameter, 0.5, 5);
    v.density = density > 0 ? density : within(v.density, 0.3, 10);
    if (v.extruderTemp <= 0)
        v.extruderTemp = tag.nozzleMax > 0 ? tag.nozzleMax : tag.nozzleMin;
    if (v.bedTemp <= 0)
        v.bedTemp = tag.bedMax > 0 ? tag.bedMax : tag.bedMin;
    if (tag.emptySpool && *tag.emptySpool >= 0 && *tag.emptySpool <= MaxWeight)
        v.emptySpool = tag.emptySpool;
    return f;
}

Job::Next Job::finishOffer()
{
    using filamenttag::Match;
    m_result = {}; // of the catalog
    Offer &offer = m_offer;
    int chosen = certainFilament();
    std::vector<const Filament *> known;
    for (const Match wanted : {Match::Certain, Match::Proposal}) {
        for (const Filament &f : m_filaments) {
            if (matchOf(offer.tag, f) == wanted)
                known.push_back(&f);
        }
    }
    std::vector<Filament> made;
    // One in Spoolman already stands for it
    const auto add = [&](Filament f, bool hasReel) {
        if (f.values.density <= 0 || f.values.diameter <= 0)
            return;
        auto same = std::find_if(m_filaments.begin(), m_filaments.end(), [&f](const Filament &one) {
            return !f.externalId.empty() && one.externalId == f.externalId;
        });
        if (same != m_filaments.end() && m_rank == Certain && m_catalog.size() == 1 && chosen < 0)
            chosen = same->id;
        if (same == m_filaments.end())
            same = std::find_if(m_filaments.begin(), m_filaments.end(), [&](const Filament &one) {
                // By its name: the shade may differ
                return sameFilament(one, f)
                    || (!offer.tag.color.empty() && matchOf(offer.tag, one) == Match::Certain
                        && matchOf(offer.tag, f) == Match::Certain
                        && sameSizes(f.values.weight, f.values.diameter, one.values));
            });
        if (same != m_filaments.end()) {
            if (std::find(known.begin(), known.end(), &*same) == known.end())
                known.push_back(&*same);
            return;
        }
        const auto twin = std::find_if(made.begin(), made.end(),
                                       [&f](const Filament &one) { return sameFilament(one, f); });
        if (twin == made.end()) {
            made.push_back(std::move(f));
        } else if (hasReel && twin->externalId != f.externalId) {
            // Only the reel differs: which one is unknown
            twin->externalId.clear();
            if (twin->values.emptySpool != f.values.emptySpool)
                twin->values.emptySpool.reset();
        }
    };
    const double weight = packedWeight(offer.tag), diameter = diameterOf(offer.tag);
    for (const bool sizesFit : {true, false}) {
        for (const Filament &entry : m_catalog) {
            if (sameSizes(weight, diameter, entry.values) == sizesFit)
                add(newFilament(&entry), sizesFit);
        }
    }
    if (m_rank < OtherSize && chosen < 0) {
        const Filament own = newFilament(nullptr);
        add(own, false);
        if (made.empty() && (own.values.density <= 0 || own.values.diameter <= 0))
            offer.problem = OSC_TR("SpoolmanLink", "Density or diameter of this filament is unknown, and Spoolman "
                                                   "needs both for a new one. Choose another filament or create it in "
                                                   "Spoolman first.");
    }

    for (const Filament *f : known) {
        if (f->id == chosen)
            offer.chosen = static_cast<int>(offer.choices.size());
        offer.choices.push_back({Choice::Kind::Filament, *f, {}, {}});
    }
    // Those of the chosen one first
    for (const bool ofChosen : {true, false}) {
        for (Spool &s : m_spools) {
            if (s.id <= 0 || (s.filamentId == chosen) != ofChosen)
                continue;
            const auto of = std::find_if(known.begin(), known.end(),
                                         [&s](const Filament *f) { return f->id == s.filamentId; });
            if (of != known.end())
                offer.choices.push_back({Choice::Kind::Spool, **of, std::move(s), {}});
            else
                offer.spools.push_back(std::move(s));
            s.id = 0; // moved
        }
    }
    if (std::any_of(offer.choices.begin(), offer.choices.end(), [](const Choice &c) { return c.spool.isTagged(); })) {
        offer.chosen = -1; // only the user knows
        offer.problem = OSC_TR("SpoolmanLink", "Bambu Lab spools have two tags. If this is the second one, choose its "
                                               "spool, else the filament.");
    }
    if (offer.choices.empty() && made.size() == 1 && m_rank != Proposal)
        offer.chosen = 0;
    for (Filament &f : made)
        offer.choices.push_back({Choice::Kind::New, std::move(f), {}, {}});
    nameSizes(&offer.choices);
    std::vector<Spool> order;
    order.reserve(m_filaments.size());
    for (const Filament &f : m_filaments) {
        order.push_back(spoolOf(f));
        order.back().id = static_cast<int>(order.size()) - 1; // its place
    }
    sortSpools(&order, Order::Brand);
    for (const Spool &s : order)
        offer.filaments.push_back(std::move(m_filaments[static_cast<std::size_t>(s.id)]));
    m_filaments.clear();
    m_spools.clear();
    m_catalog.clear();
    return finish();
}

Job::Next Job::onVendors(const Bytes &body)
{
    Filament &wanted = m_new.filament;
    JsonList vendors(body.size(), [this, &wanted](const std::string &json) {
        JsonObject one;
        if (wanted.vendorId <= 0 && m_parser.object(json, &one)
            && filamenttag::sameBrand(stringAt(one, "name"), wanted.vendor))
            wanted.vendorId = intAt(one, "id");
        return true;
    });
    // Not all read: it could come twice
    if (!vendors.feed(body.data(), body.size()) || !vendors.isComplete())
        return fail(Error::BadReply, badReply());
    return wanted.vendorId > 0 ? postFilament()
                               : send(State::NewVendor, "POST", "/vendor", {},
                                      compactJson({{"name", jsonString(wanted.vendor)}}));
}

Job::Next Job::postFilament()
{
    const Filament &f = m_new.filament;
    JsonObject fields{{"density", number(f.values.density)}, {"diameter", number(f.values.diameter)}};
    const auto text = [&fields](const char *key, const std::string &value) {
        if (!value.empty())
            jsonInsert(&fields, key, jsonString(value));
    };
    const auto size = [&fields](const char *key, double value) {
        if (value > 0)
            jsonInsert(&fields, key, number(value));
    };
    text("name", f.name);
    text("material", f.material);
    text("external_id", f.externalId);
    text(f.colorDirection.empty() ? "color_hex" : "multi_color_hexes", f.colorHex);
    text("multi_color_direction", f.colorDirection);
    size("vendor_id", f.vendorId);
    size("weight", f.values.weight);
    size("settings_extruder_temp", f.values.extruderTemp);
    size("settings_bed_temp", f.values.bedTemp);
    if (f.values.emptySpool)
        jsonInsert(&fields, "spool_weight", number(*f.values.emptySpool));
    return send(State::NewFilament, "POST", "/filament", {}, compactJson(fields));
}

Job::Next Job::postSpool()
{
    JsonObject fields{{"filament_id", jsonNumber(m_new.filament.id)}};
    // Without its own, Spoolman tells a wrong rest
    if (m_new.weight > 0) {
        jsonInsert(&fields, "initial_weight", number(m_new.weight));
        if (m_new.remaining && *m_new.remaining < m_new.weight)
            jsonInsert(&fields, "remaining_weight", number(std::max(*m_new.remaining, 0.0)));
    }
    if (m_new.emptySpool && *m_new.emptySpool >= 0 && *m_new.emptySpool <= MaxWeight)
        jsonInsert(&fields, "spool_weight", number(*m_new.emptySpool));
    return send(State::NewSpool, "POST", "/spool", {}, compactJson(fields));
}

Job::Next Job::onCreated(const Bytes &body)
{
    JsonObject object;
    const int id = m_parser.object(body, &object) ? intAt(object, "id") : 0;
    if (id <= 0)
        return fail(Error::BadReply, badReply());
    if (m_state == State::NewVendor) {
        m_new.filament.vendorId = id;
        return postFilament();
    }
    if (m_state == State::NewFilament) {
        m_new.filament.id = id;
        return postSpool();
    }
    m_spoolId = id;
    return postTag();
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

void Flow::offer(const std::string &uid, const filamenttag::TagValues &tag)
{
    const std::string normalized = normalizeUid(uid);
    m_action = Action::Offer;
    m_uids = {normalized.empty() ? uid : normalized};
    m_tag = tag;
}

void Flow::create(Offer &offer, const Choice &choice, double weight)
{
    const Filament &f = choice.filament;
    const std::string name = productName(f.vendor, f.material, f.name);
    if (choice.kind == Choice::Kind::Spool)
        return link(choice.spool.id, offer.uid, name);
    m_action = Action::Create;
    m_uids = {offer.uid};
    m_name = name;
    m_new = {f, within(weight, MinWeight, MaxWeight), offer.tag.remaining, offer.tag.emptySpool, offer.lastSpool,
             offer.lastFilament, std::exchange(offer.tried, true)};
}

Flow::Next Flow::begin(const std::string &plainServer)
{
    // Used before: from the start again
    if (m_action == Action::Move || m_action == Action::Holder)
        m_action = m_creating ? Action::Create : Action::Link;
    else if (m_action == Action::FindFilaments)
        m_action = Action::FindSpools;
    m_creating = m_action == Action::Create;
    m_outcome = {};
    m_log.clear();
    m_plainServer = plainServer;
    if (m_action == Action::Offer && !m_tag.usable()) {
        m_outcome.code = errorCode(Error::Input);
        return finish(m_tag.problem.isEmpty() ? OSC_TR("SpoolmanLink", "There is no filament data on this tag.")
                                              : m_tag.problem);
    }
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
    if (!yes && m_creating) // the spool is there
        return finish(notLinked(m_outcome.message));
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
    case Action::Offer:
        return advance(m_job.offer(uid(), m_tag));
    case Action::Create: {
        Job::Next first = m_job.create(uid(), m_new);
        m_new.again = true; // at the next begin()
        return advance(std::move(first));
    }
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

Text Flow::notLinked(const Text &reason) const
{
    //: %1 = spool number, %2 = reason
    return OSC_TR("SpoolmanLink", "Spool #%1 was created, but the tag is not linked: %2").arg(m_spoolId).arg(reason);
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
    m_outcome.offer = m_job.takeOffer();
    if (m_action == Action::Create)
        m_spoolId = m_job.spoolId();
    const bool isMove = m_action == Action::Move;
    if (m_creating || (r.ok() && (isMove || m_action == Action::Link)))
        m_outcome.spoolId = m_spoolId;
    if (isMove)
        m_outcome.moveTried = true; // holder: the former owner
    else
        m_outcome.holder = r.holder;
    if (!r.ok()) {
        const bool isMade = m_creating && m_spoolId > 0;
        if (isMove || (m_action != Action::Link && !isMade) || r.error != Error::Conflict || !r.holder.isValid())
            return finish(isMade ? notLinked(r.message) : r.message);
        m_outcome.message = r.message;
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
    case Action::Create:
        if (m_creating)
            return finish(OSC_TR("SpoolmanLink", "Spool #%1 created and linked to the tag.").arg(m_spoolId));
        return finish(OSC_TR("SpoolmanLink", "Tag %1 linked to spool %2.").arg(uid()).arg(m_spoolId));
    case Action::Offer:
    case Action::FindSpools:
        if (!m_outcome.spools.empty())
            return finish(OSC_TR("SpoolmanLink", "Tag %1 belongs to spool %2.")
                              .arg(uid()).arg(m_outcome.spools.front().id));
        if (m_outcome.filaments.empty())
            break; // the offer says it
        [[fallthrough]];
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

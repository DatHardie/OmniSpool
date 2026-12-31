#ifndef OSC_SPOOLMAN_H
#define OSC_SPOOLMAN_H

#include "OscBytes.h"
#include "OscFeatures.h"
#include "OscFilamentTag.h"
#include "OscJson.h"
#include "OscQuestion.h"
#include "OscText.h"

#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

// Spoolman API v1: spools and native tag links
// Requests and replies only, no network access
namespace osc::spoolman {

// Of the filament; 0: not given
struct Values
{
    int extruderTemp = 0; // °C
    double weight = 0;    // g, full spool without the reel
    double diameter = 0;  // mm
    int bedTemp = 0;      // °C
    double density = 0;   // g/cm³
    std::optional<double> emptySpool; // g; its own, else the filament's or maker's
};

// One spool from GET /api/v1/spool
struct Spool
{
    int id = 0;
    int filamentId = 0; // 0: not sent
    std::string filament;
    std::string vendor;
    std::string material;
    std::string colorHex; // several: comma separated
    std::optional<double> remainingWeight;
    double fullWeight = 0; // g, 0: unknown
    bool weightOfFilament = false; // the spool has none
    bool archived = false;
    std::vector<std::string> tags;
    std::string location; // empty: none
    std::string lastUsed; // UTC, "2026-12-30T17:05:09Z"; empty: never
    Values values;

    // RRGGBB of the first color, else empty
    std::string firstColor() const;
    bool isTagged() const { return !tags.empty(); }
};

// One filament from GET /api/v1/filament
struct Filament
{
    int id = 0;
    std::string name;
    std::string vendor;
    std::string material;
    std::string colorHex; // several: comma separated
    std::vector<std::string> tags;
    Values values;
    int vendorId = 0;           // 0: none
    std::string externalId;     // of SpoolmanDB
    std::string colorDirection; // of several colors, only from SpoolmanDB
};

// "Prusament PLA Galaxy Black", parts may be empty
std::string productName(const std::string &vendor, const std::string &material, const std::string &name);

// One way to bring a tag into Spoolman
struct Choice
{
    enum class Kind {
        Filament, // of Spoolman, gets a new spool
        Spool,    // only linked; tagged: gets its second tag
        New,      // filament and spool are created
    };
    Kind kind = Kind::New;
    Filament filament; // also of Spool; New: id 0
    Spool spool;       // of Spool
    std::string size;  // "2000 g" or "#9", if only this differs
};
// "Galaxy Black, 2000 g"; withMaker: the full name
std::string choiceName(const Choice &choice, bool withMaker);

// What fits a read tag, see Flow::offer()
struct Offer
{
    std::string uid;
    filamenttag::TagValues tag;
    std::vector<Choice> choices;     // filaments, spools, new ones
    int chosen = -1;                 // the certain one; -1: none
    Text problem;                    // why none is chosen, if known
    std::vector<Filament> filaments; // all of Spoolman, sorted
    std::vector<Spool> spools;       // as choices, of filaments not above
    int lastSpool = 0, lastFilament = 0; // highest numbers so far
    bool tried = false;                  // set by create()
};
// Another filament: new, or spools without a tag
std::vector<Choice> choicesOf(const Offer &offer, const Filament &filament);
// Limits of the weight field, g
constexpr int MinWeight = 1, MaxWeight = 50000;
// The tag's, else the filament's; 0: unknown
double startWeight(const Offer &offer, const Choice &choice);

// Current owner of a tag UID (409 reply)
struct Holder
{
    int spoolId = 0;
    int filamentId = 0;
    bool isValid() const { return spoolId > 0 || filamentId > 0; }
};

// Filament of a spool on the scale, g
inline double netWeight(double scale, double emptySpool)
{
    return scale > emptySpool ? scale - emptySpool : 0;
}
// Why it cannot be saved; empty: it can
Text weighProblem(const Spool &spool, double scale, double emptySpool);

// How a list of spools is sorted
enum class Order { Number, Newest, LastUsed, Brand, Material, Location, Left };
inline constexpr Order Orders[] = {Order::Number,   Order::Newest,   Order::LastUsed, Order::Brand,
                                   Order::Material, Order::Location, Order::Left};
const char *orderId(Order order);     // as stored in the settings
Order orderOf(const std::string &id); // unknown: Number
Text orderText(Order order);
// Rows by number, maker, material, name, location
std::vector<int> searchSpools(const std::vector<Spool> &spools, const std::string &text, bool withoutTag = false);
// The same for filaments, also by their weight
std::vector<int> searchFilaments(const std::vector<Filament> &filaments, const std::string &text);
// A spool of it, as far as known
Spool spoolOf(const Filament &filament);
// Unknown values last, equal ones by number
void sortSpools(std::vector<Spool> *spools, Order order);
// Why no row of the loaded spools shows
Text nothingText(std::size_t loaded, bool withoutTag, bool searched);

// Column size in Spoolman, in letters
constexpr std::size_t MaxLocation = 64;
// Spoolman's own first, then those of the spools
std::vector<std::string> knownLocations(const std::vector<std::string> &own, const std::vector<Spool> &spools);

// Native tags exist since Spoolman 0.27.0
constexpr int MinMajor = 0, MinMinor = 27, MinPatch = 0;

bool versionAtLeast(const std::string &version, int major, int minor, int patch);
bool supportsTags(const std::string &version);
std::string minimumVersion();
// Upper-case hex as in Spoolman, empty if invalid
std::string normalizeUid(const std::string &uid);

// Server address for a device: ASCII, no IPv6
struct Server
{
    bool secure = false; // https
    std::string host;
    int port = 0; // 0: not given
    std::string path; // without "/" at the end
    bool isValid() const { return !host.empty(); }
    std::string text() const; // empty if invalid
};
// Messages never hold the text: maybe passwords
// Scheme, login, "?", "#"; empty: usable so far
Text serverProblem(const std::string &text);
Text badServer(); // host, port or path not usable
Server parseServer(const std::string &text, Text *error);
// Most bytes a display device saves
constexpr std::size_t MaxServer = 200, MaxUser = 64, MaxPassword = 128;
Text tooLongForDevice();
// Why a display cannot use them; empty: fine
Text deviceProblem(const std::string &server, const std::string &user, const std::string &password);
// These take addresses as Server::text() gives them
// Scheme, host, port; the usual port left out
std::string origin(const std::string &address);
// A password for a may go to b
bool sameOrigin(const std::string &a, const std::string &b);
// Address to ask about before login; empty: none
std::string plainServer(const std::string &address, const std::string &user, const std::vector<std::string> &agreed);

struct Request
{
    std::string verb;
    std::string path; // below the server address
    std::string query;
    std::string body; // JSON
};

struct Response
{
    enum class Kind { Answer, Timeout, Unreachable };
    Kind kind = Kind::Unreachable;
    int status = 0; // HTTP, of Answer
    Bytes body;
    std::string location; // of a redirect
    // Reason phrase, time limit in s, or cause
    Text detail;
};

// The caller's JSON reader, see OscSpoolmanJson.h
struct Parser
{
    JsonParser object;
    std::function<bool(const Bytes &json, std::vector<Spool> *spools)> spools;
    std::function<bool(const Bytes &json, std::vector<Filament> *filaments)> filaments;
    // Answer to a scan: one spool or filament
    std::function<bool(const Bytes &json, std::vector<Spool> *spools, std::vector<Filament> *filaments)> scan;
    // One page of SpoolmanDB; filaments without id
    std::function<bool(const Bytes &json, std::vector<Filament> *filaments)> catalog;
};

enum class Error { None, Input, Network, Timeout, Http, BadReply, TooOld, Conflict, NotLinked };
// Stable name, as in the CLI
std::string errorCode(Error error);

struct Result
{
    Error error = Error::None;
    int httpStatus = 0;
    Text message;
    Holder holder;
    bool ok() const { return error == Error::None; }
};

// What Job::create() saves
struct NewSpool
{
    Filament filament; // id 0: created first
    double weight = 0; // g, full; 0: unknown
    std::optional<double> remaining, emptySpool; // g
    int lastSpool = 0, lastFilament = 0; // newer: of a try before
    bool again = false;                  // there was one
};

// One action on the server, a few requests
class Job
{
public:
    struct Next
    {
        bool finished = false; // see the getters
        Request request;       // else this, then answered()
        std::vector<Text> log; // shown first
    };

    explicit Job(Parser parser) : m_parser(std::move(parser)) {}

    Next check();
    Next fetchSpools(bool withArchived);
    Next findSpools(const std::string &uid);
    Next findFilaments(const std::string &uid);
    // Both in one request; readerId may be empty
    Next scan(const std::string &uid, const std::string &readerId);
    // After link() met a conflict: its data
    Next fetchHolder(const Holder &holder, const std::string &uid);
    Next link(int spoolId, const std::string &uid, const std::string &format);
    Next move(const Holder &from, int spoolId, const std::string &uid, const std::string &format);
    Next unlink(int spoolId, const std::vector<std::string> &uids);
    // scale: with the reel; saves another emptySpool first
    Next weigh(const Spool &spool, double scale, double emptySpool);
    // Nothing left, into the archive, its tags unlinked
    Next retire(const Spool &spool);
    // Places Spoolman lists, also empty ones
    Next fetchLocations();
    // Changes nothing else; empty: none
    Next relocate(int spoolId, const std::string &location);
    // Reads only; the tag's owner: spools() or filaments()
    Next offer(const std::string &uid, const filamenttag::TagValues &tag);
    // Again after a failure: nothing comes twice
    Next create(const std::string &uid, const NewSpool &spool);
    Next answered(const Response &response);

    const Result &result() const { return m_result; }
    const std::string &version() const { return m_version; }
    const std::vector<Spool> &spools() const { return m_spools; }
    const std::vector<Filament> &filaments() const { return m_filaments; }
    const std::vector<std::string> &locations() const { return m_locations; }
    // After create(), also if only the link failed
    int spoolId() const { return m_spoolId; }
    // Grams left after weigh(), as the server says
    double remaining() const { return m_remaining; }
    // Something was saved, or maybe
    bool changed() const { return m_changed; }
    // Long lists: moved, not copied
    std::vector<Spool> takeSpools() { return std::move(m_spools); }
    std::vector<Filament> takeFilaments() { return std::move(m_filaments); }
    Offer takeOffer() { return std::move(m_offer); }

private:
    enum class Kind {
        Check, Spools, FindSpools, FindFilaments, Scan, Link, Move, Unlink, Weigh, Retire, Locations, Relocate, Offer,
        Create
    };
    // Reading ones first; from Delete on, changing ones
    enum class State {
        Idle, Info, List, Scan, Places, Filaments, Catalog, Materials, Vendors,
        Delete, Post, Patch, Measure, NewVendor, NewFilament, NewSpool
    };

    Next begin(Kind kind, const std::vector<std::string> &uids, int spoolId, const std::string &format);
    Next send(State state, const char *verb, const std::string &path, const std::string &query = {},
              const std::string &body = {});
    Next finish();
    Next fail(Error error, const Text &message);
    Next afterInfo();
    Next search();
    Next onList(const Bytes &body);
    void readLocations(const Bytes &body);
    Next deleteTag();
    Next onDeleted();
    Next postTag();
    Next onPosted(const Bytes &body);
    Next patch(const JsonObject &fields);
    Next measure();
    Next archive();
    void setHolder(const Holder &holder);
    Next listSpools();
    Next onSpools();
    Next onFilaments(const Bytes &body);
    Next searchCatalog();
    Next onCatalog(const Bytes &body);
    void readDensity(const Bytes &body);
    int certainFilament() const;
    Filament newFilament(const Filament *entry) const;
    Next finishOffer();
    Next onVendors(const Bytes &body);
    Next postFilament();
    Next postSpool();
    Next onCreated(const Bytes &body);

    Parser m_parser;
    Kind m_kind = Kind::Check;
    State m_state = State::Idle;
    std::vector<std::string> m_uids; // normalized
    std::size_t m_index = 0;
    int m_spoolId = 0;
    double m_scale = 0, m_remaining = 0, m_fullWeight = 0;
    bool m_byScale = false; // the server does the sum
    bool m_changed = false;
    std::string m_format;
    Holder m_from;
    Result m_result;
    std::string m_version;
    std::vector<Spool> m_spools;
    std::vector<Filament> m_filaments;
    std::vector<std::string> m_locations;
    std::vector<Text> m_log;
    Offer m_offer;
    std::vector<Filament> m_catalog; // what fits best
    int m_page = 0, m_rank = 0;      // of the catalog
    double m_density = 0;            // of the material
    NewSpool m_new;
};

// One action with its questions and messages
class Flow
{
public:
    struct Next
    {
        enum class Kind {
            None,     // nothing was due
            Ask,      // question, then answer()
            Login,    // set user and password, then loggedIn()
            Send,     // request, then answered()
            Finished, // outcome()
        };
        Kind kind = Kind::None;
        std::vector<Text> log; // shown first
        Question question;
        Request request;
    };
    struct Outcome
    {
        std::string code; // empty on success
        Text message;     // last logged text
        int httpStatus = 0;
        std::string version;
        std::vector<Spool> spools;
        std::vector<Filament> filaments;
        std::vector<std::string> locations; // see knownLocations()
        Holder holder; // owner after a conflict
        double remaining = 0; // g, after weigh()
        Offer offer;     // of offer(), if the tag has no owner
        int spoolId = 0; // linked or created, even if not linked
        bool moveTried = false;
        bool sent = false; // answered, or something may be saved
        bool ok() const { return code.empty(); }
    };

    explicit Flow(Parser parser) : m_job(std::move(parser)) {}

    // What to do; begin() starts it
    void check() { m_action = Action::Check; }
    void spools(bool withArchived);
    // Conflict: asks spoolman-move, then moves
    // name: of the spool, for the question
    void link(int spoolId, const std::string &uid, const std::string &name = {});
    // Asks spoolman-unlink; no tags: not_linked
    void unlink(int spoolId, const std::vector<std::string> &uids);
    // Spool first, then filament
    void find(const std::string &uid);
    // The same in one request, without a message
    void scan(const std::string &uid, const std::string &readerId);
    void weigh(const Spool &spool, double scale, double emptySpool);
    // Asks spoolman-empty, then archives it
    void retire(const Spool &spool);
    // None known is no error
    void locations();
    // Changes nothing else; empty: none
    void relocate(int spoolId, const std::string &location);
    // The tag's owner, else what fits; changes nothing
    void offer(const std::string &uid, const filamenttag::TagValues &tag);
    // Again after a failure: nothing comes twice
    void create(Offer &offer, const Choice &choice, double weight); // g when full; 0: unknown

    // Set if login data would go unencrypted
    Next begin(const std::string &plainServer);
    Next answer(bool yes);
    Next loggedIn();
    Next answered(const Response &response);

    const Outcome &outcome() const { return m_outcome; }
    Outcome takeOutcome() { return std::move(m_outcome); }

private:
    enum class Action {
        Check, Spools, Link, Holder, Move, Unlink, FindSpools, FindFilaments, Scan, Weigh, Retire, Locations, Relocate,
        Offer, Create
    };

    Next askRetire();
    Next login(); // maybe asks plain-http first
    Next ask(Question question);
    Next run(Action action);
    Next advance(Job::Next next);
    Next ended();
    void tell(const Text &message);
    Next finish(const Text &message);
    Next declined(const Text &message);
    Next askMove(const std::string &holderName);
    Text notLinked(const Text &reason) const;
    const std::string &uid() const { return m_uids.front(); }

    Job m_job;
    Action m_action = Action::Check;
    Next::Kind m_due = Next::Kind::None; // the last step
    std::string m_asked;       // id of the last question
    std::string m_plainServer; // to ask about, empty: none
    bool m_archived = false;
    int m_spoolId = 0;
    std::string m_name;
    std::string m_readerId; // of scan()
    std::string m_location; // of relocate()
    Spool m_spool; // of weigh() and retire()
    double m_scale = 0, m_emptySpool = 0;
    filamenttag::TagValues m_tag; // of offer()
    NewSpool m_new;               // of create()
    bool m_creating = false;      // also while its tag moves
    std::vector<std::string> m_uids;
    std::vector<Text> m_log;
    Outcome m_outcome;
};

} // namespace osc::spoolman

#endif // OSC_SPOOLMAN_H

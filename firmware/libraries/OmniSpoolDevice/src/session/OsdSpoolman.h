#ifndef OSD_SPOOLMAN_H
#define OSD_SPOOLMAN_H

#include "OsdSecrets.h"

#include <OmniSpoolCore.h>

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace osd {

// Requests by the port; calls never wait
struct Http
{
    struct Call
    {
        Call() = default;
        Call(const Call &) = delete;
        Call &operator=(const Call &) = delete;
        ~Call() { osc::wipe(&password); }
        osc::spoolman::Server server;
        std::string user, password;
        std::string ca; // PEM, trusted besides the known ones
        osc::spoolman::Request request;
    };
    struct Reply
    {
        osc::spoolman::Response response;
        // Lists come parsed, without a body
        bool goodList = false;
        std::vector<osc::spoolman::Spool> spools;
        std::vector<osc::spoolman::Filament> filaments;
    };
    osc::JsonParser object;
    std::function<void(std::unique_ptr<Call>)> send; // replaces one not yet sent
    std::function<bool(Reply *)> next;
    std::function<void()> abandon; // no reply to the last call
};
enum class ListKind { None, Spools, Filaments };
ListKind listOf(const osc::spoolman::Request &request);

struct SpoolmanView
{
    enum class State { Idle, Working, Ask, Done, Failed };
    enum class Action { None, Check, List, Find, Link, Unlink, Weigh, Retire };

    State state = State::Idle;
    Action action = Action::None; // under way or the last one
    std::string code; // CLI codes, "offline" or "secret"
    osc::Text message;
    osc::Question question; // of Ask

    std::string server, user; // empty server: not known
    bool hasPassword = false;
    bool stored = false; // the device has a record
    Secrets::State secret = Secrets::State::Ok;
    bool askKey = false; // create a key? answerKey()

    bool listed = false, archived = false;
    std::vector<osc::spoolman::Spool> spools; // order of the server
    // Owner of the tag; both empty: not linked
    std::string uid;
    bool ownerKnown = false;
    std::optional<osc::spoolman::Spool> spool;
    std::optional<osc::spoolman::Filament> filament;
};

// Spools on the server and the tag's link
// No input, output or clock of its own
class Spoolman
{
public:
    using View = SpoolmanView;
    static constexpr std::size_t MaxServer = osc::spoolman::MaxServer, MaxUser = osc::spoolman::MaxUser,
                                 MaxPassword = osc::spoolman::MaxPassword;

    // For an authority of one's own
    static constexpr const char *CaPath = "/OmniSpool/ca.pem";

    Spoolman(Http http, Secrets secrets, Storage card);
    Spoolman(const Spoolman &) = delete;
    Spoolman &operator=(const Spoolman &) = delete;

    const View &view() const { return m_view; }
    unsigned revision() const { return m_revision; } // changes with the view
    Storage::State card() const { return m_secrets.card(); }
    Secrets::State key() const { return m_secrets.key(); } // of the card
    bool entered() const { return m_entered; } // not checked yet
    bool hasRecord() const;                   // maybe of another server
    // Change under way: do not leave
    bool isWriting() const;

    void begin(); // reads the record
    void tick(bool online, long long nowMs);

    // The known password fits this server and user
    bool keepsPassword(const std::string &server, const std::string &user) const;
    // Checks the server, then stores it
    // No password: the known one is kept
    void setUp(const std::string &server, const std::string &user, const std::optional<std::string> &password);
    // From the PC: stored at once, then begin()
    // Not stored: nothing changes
    Secrets::State take(const std::string &server, const std::string &user, const std::string &password,
                        bool createKey);
    void answerKey(bool create);
    void store(); // again
    void forget();

    void load(bool archived);
    void reload(); // the list last asked for
    // Asked for, but not received
    bool awaitsList() const { return m_awaited; }
    void setTag(const std::string &uid); // looks for its owner
    void link(int spoolId);              // the tag
    void unlink();                       // the tag from its spool
    // scale: with the reel, g
    void weigh(const osc::spoolman::Spool &spool, double scale, double emptySpool);
    void retire(const osc::spoolman::Spool &spool); // empty: into the archive
    // Looks for it if it is unknown
    void checkOwner();
    void answer(bool yes);
    void retry();  // the last action
    void cancel(); // not while writing

private:
    using State = View::State;
    using Action = View::Action;
    using Flow = osc::spoolman::Flow;

    osc::spoolman::Parser parser();
    void start(Action action);
    void step(Flow::Next next);
    void send(osc::spoolman::Request request);
    void finished();
    void fail(const std::string &code, const osc::Text &message);
    void lookUp(bool ask);
    void forgetOwner();
    void moved(int spoolId); // 0: unlinked
    Secrets::State read(std::string *server, std::string *user, std::string *password) const;
    Secrets::State write(const std::string &server, const std::string &user, const std::string &password,
                         bool createKey) const;
    void save(bool createKey);
    void dropPassword();
    void changed() { ++m_revision; }

    Http m_http;
    Secrets m_secrets;
    Storage m_card;
    View m_view;
    unsigned m_revision = 0;
    Flow m_flow;
    Http::Reply m_reply; // of the last call
    std::string m_password; // for one action, or not stored
    std::string m_ca;       // CaPath, for one action
    bool m_entered = false;
    bool m_online = false;
    long long m_askEndMs = 0; // 0: no question waits
    bool m_archived = false; // asked for
    bool m_awaited = false;
    std::vector<std::string> m_plain; // user agreed to http://
    std::string m_tag;    // on the reader
    std::string m_looked; // asked the server for it
    int m_spoolId = 0;    // of link() and unlink()
    osc::spoolman::Spool m_spool; // of weigh() and retire()
    double m_scale = 0, m_emptySpool = 0;
};

// Rows whose number, maker, material or name match
std::vector<int> searchSpools(const std::vector<osc::spoolman::Spool> &spools, const std::string &text);
bool hasTag(const osc::spoolman::Spool &spool, const std::string &uid);

} // namespace osd

#endif // OSD_SPOOLMAN_H

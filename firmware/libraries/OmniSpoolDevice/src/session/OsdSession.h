#ifndef OSD_SESSION_H
#define OSD_SESSION_H

#include "OsdCard.h"
#include "OsdMode.h"
#include "OsdReader.h"

#include <OmniSpoolCore.h>

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace osd {

// What the screens show
struct View
{
    enum class Tag {
        Starting, // no answer to "ping" yet
        NoReader, // no reader chip found
        PcBusy,   // the PC uses the reader
        None,
        Checking,
        Present, // see card
        Failed,  // see error
    };
    // Process screen of a mode
    enum class State {
        None,
        Wait, // for a tag
        Check,
        Ask, // see question
        Write,
        Done,
        Refused, // see reasons, nothing written
        Failed,
    };

    bool nfcV = false; // the reader reads ISO 15693
    bool fullRaw = false; // the reader finds and writes magic tags
    Tag tag = Tag::Starting;
    Card card;
    Card last;           // read last; empty: none, or written since
    bool lifted = false; // no tag lies there, last stays
    std::string uid; // also of Checking and Failed
    osc::Text error;
    unsigned placed = 0; // tags laid down so far
    unsigned laid = 0;   // for tones: also while waiting, not after PC
    // Work under way; total 0: no progress known
    int done = 0;
    int total = 0;

    State state = State::None;
    unsigned shown = 0; // states so far, also the same one again
    bool otherTag = false; // Wait: the finished tag still lies there
    bool sparedTag = false; // otherTag: it is the spared one
    bool lost = false;     // Check, Write: the tag slipped away
    osc::Text title, subtitle;
    osc::Text message;
    std::vector<osc::Text> reasons;
    osc::Text warning; // tag may be no original
    osc::Text caution; // Done: stays until the user has seen it
    osc::Question question;
    std::string code;     // of Refused and Failed
    std::string resetUid; // resetting this tag helps, else empty
    bool uidMayDiffer = false; // resetUid: writing may have changed it
    std::string cloneUid; // Done: a dump to clone, else empty
    Subject subject;      // what the process writes or reads
    bool writes = true;   // false: the mode only reads
    osc::Text keepHint;   // Write: about lifting the tag
    bool repeats = false; // Done: retry() takes the next tag
};

// Only ISO 15693 has 8 bytes
inline bool isType5Uid(const std::string &uid)
{
    return uid.size() == 16;
}

// Watches the reader and runs the modes
// No input, output or clock of its own
class Session
{
public:
    struct Hooks
    {
        osc::HmacSha256 hmac;
        osc::JsonParser parseJson;
        Render render;
        // Reader for one process; false: PC uses it
        std::function<bool()> claim;
        std::function<void()> release;
        std::function<bool()> pcActive;
        // Saved Bambu Lab dump; may be null
        std::function<osc::bambu::Dump(const std::string &uid)> dump;
        // Outside a process; as Passwords::lookUp(), may be null
        std::function<std::vector<osc::Bytes>(const std::string &uid, osc::Text *problem)> passwords;
        const TigerData *tiger = nullptr; // names for TigerTags
    };

    explicit Session(Hooks hooks);

    // Changes with view(), except for the step
    unsigned revision() const { return m_revision; }
    // Changes with step, done and total
    unsigned stepRevision() const { return m_stepRevision; }
    const View &view() const { return m_view; }
    const osc::ReaderInfo &readerInfo() const { return m_reader.info(); }

    // Screens; only while no process runs
    // otherThan: UID of a tag possibly still there
    void begin(std::shared_ptr<Mode> mode, long long nowMs, const std::string &otherThan = {});
    // Before begin(): never writes this tag, until leave()
    void spare(const std::string &uid);
    const std::string &spared() const { return m_sparedUid; }
    void answer(bool yes, long long nowMs);
    // The mode again, with any tag
    // After Done: any but the one just written
    void retry(long long nowMs);
    // Leaves the process, unless it writes
    void leave(long long nowMs);
    // Other passwords saved: reads the tag again
    void checkAgain();
    void forgetLast(); // of the view
    // The last analysis could not read saved ones
    bool lacksPasswords() const { return !m_passwordProblem.isEmpty(); }

    // Against writing; ok: a tag is present
    // Password: whether the chosen one fits is open
    std::vector<osc::Text> openSpoolReasons(const osc::Bytes &ndefMessage, osc::TagProtection protection,
                                            bool *ok) const;
    // Whether a saved one fits is still open
    std::vector<osc::Text> openPrintTagReasons(const osc::opt::Request &request, bool *ok) const;
    std::vector<osc::Text> tigerTagReasons(bool *ok) const;

    // Often, also without anything received
    void tick(long long nowMs);
    // Often; waitedMs: search time, 0: none
    void searches(int waitedMs, long long nowMs);
    void received(const Incoming &message, long long nowMs);
    // Next line to send, empty: none
    std::string takeLine() { return m_reader.takeLine(); }

private:
    enum class Doing { Nothing, Ping, Watch, Analyse, Flow, Job };

    void changed() { ++m_revision; }
    // The screen shows the result, reader free
    bool hasEnded() const;
    void idle(View::Tag tag, long long nextMs);
    void ping(long long nowMs);
    void watch(long long nowMs);
    void watched(const osc::Reply &reply, long long nowMs);
    void tagFound(const std::string &uid, long long nowMs);
    void tagGone(long long nowMs, const osc::Text &several = {});
    void watchAgain(long long nextMs);
    void fail(const osc::Text &error, long long nextMs);
    // First the reader, then the tag
    void search(long long nowMs);
    void searchAny(long long nowMs);
    void waitForOther(const std::string &uid, long long nowMs);
    // Written just now, or spared
    bool isKept(const std::string &uid) const;
    void analyse(long long nowMs);
    void proceed(osc::Analyzer::Next next, long long nowMs);
    void proceed(osc::FlowNext next, long long nowMs);
    void runJob(osc::JobNext next, long long nowMs);
    std::vector<osc::Bytes> passwords();
    // The card may be why no password fits
    void explain(std::vector<osc::Text> *reasons, bool reset = false) const;
    Card cardOfTag(); // with the saved passwords
    void analysed(long long nowMs);
    void analysisFailed(const osc::Analyzer::Next &next, long long nowMs);
    void show(View::State state);
    // Bar of a new analysis or process
    void restartBar();
    void showBar();
    // Of one command, never of a watch
    void progress(int done, int total);
    void end(const osc::FlowNext &next);
    void noAnswer(long long nowMs);

    Hooks m_hooks;
    Reader m_reader;
    osc::Analyzer m_analyzer;
    std::shared_ptr<Mode> m_mode;
    View m_view;
    unsigned m_revision = 1;
    unsigned m_stepRevision = 1;
    Doing m_doing = Doing::Nothing;
    bool m_claimed = false;
    osc::Text m_passwordProblem; // of the last analysis
    bool m_hasPasswords = false; // saved ones for its tag
    std::string m_seenUid;    // analysed, also without success
    bool m_outdated = false;  // while it is analysed
    bool m_reread = false;    // Done: read the finished tag again
    bool m_lastByMode = false; // View::last without its reset check
    std::string m_lyingUid;   // last tag found, until it is gone
    bool m_lyingKnown = true; // false: a process may have changed it
    bool m_afterPc = false;   // the PC may have changed it
    bool m_searched = false;  // Wait: no tag was there
    std::string m_refusedUid; // the mode wants another tag
    std::string m_writtenUid; // never twice in a row
    std::string m_sparedUid;
    bool m_light = false;     // this watch only reads
    int m_lightFails = 0;
    int m_misses = 0; // watches in a row without tag
    int m_lost = 0;   // analyses in a row without end
    long long m_againMs = 0;   // Failed: of the next analysis
    long long m_worksFrom = 0; // of Check or Write
    osc::Bar m_bar;            // of the analysis or the process
    long long m_nextMs = 0; // of the next watch
    long long m_endMs = 0; // of waiting for a tag or an answer
};

} // namespace osd

#endif // OSD_SESSION_H

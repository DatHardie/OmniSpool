#ifndef OSC_BAMBUFLOW_H
#define OSC_BAMBUFLOW_H

#include "OscBambu.h"
#include "OscFeatures.h"
#include "OscFlow.h"
#include "OscHkdf.h"
#include "OscMfc.h"
#include "OscMfcReset.h"
#include "OscPasswordNames.h"
#include "OscReaderInfo.h"
#include "OscReply.h"
#include "OscSequence.h"
#include "OscTagAnalysis.h"
#include "OscTagIdentity.h"
#include "OscText.h"

#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace osc::bambu {

#if OSC_FEATURE_READ_FLOWS
// Reads an original Bambu tag
class ReadFlow
{
public:
    explicit ReadFlow(HmacSha256 hmac) : m_hmac(std::move(hmac)) {}

    FlowNext start();
    FlowNext reply(const Reply &reply);
    // The command could not be sent
    FlowNext notSent();
    // Timeout, or the connection closed
    FlowNext noAnswer();

    const tagid::Identity &identity() const { return m_identity; }
    // Complete with key A after success
    const Dump &dump() const { return m_dump; }

private:
    FlowNext fail(const std::string &code, const Text &error);

    HmacSha256 m_hmac;
    tagid::Identity m_identity;
    Dump m_dump;
    bool m_running = false;
};
#endif // OSC_FEATURE_READ_FLOWS

// Why the analysed tag gives no dump
// unread: sectors of a Bambu tag not read
std::vector<Text> readCheck(const taganalysis::Report &report, std::vector<int> *unread);

// Can the AMS overwrite block 0?
enum class Ams { NotChecked, Safe, Writable, NoResult, Skipped };

// Writes a Bambu dump onto a magic card
class CloneFlow
{
public:
    struct Hooks
    {
        std::function<ReaderInfo()> reader;
        // Why nothing can be sent; may be null
        std::function<Text()> blocked;
        HmacSha256 hmac; // derives the keys of a UID
    };
    struct Result
    {
        tagid::Identity card; // as identified before writing
        tagid::ClonePath path = tagid::ClonePath::None;
        bool verified = false;
        Ams ams = Ams::NotChecked;
        Text amsWarning; // Writable: show it clearly
    };

    // names may be null; forgets an emptied tag
    explicit CloneFlow(Hooks hooks, PasswordNames *names = nullptr) : m_hooks(std::move(hooks)), m_names(names) {}

    // Dump of the chosen filament by its UID
    using OwnDump = std::function<Dump(const std::string &uid)>;

    // false: invalid dump; then the write gate
    // own may be null: stopped clones keep theirs
    bool start(Dump dump, Text *error, OwnDump own = {});
#if OSC_FEATURE_AMS_CHECK
    // AMS check of the tag on the reader
    // No code: not possible
    FlowNext checkAms();
#endif
    // Reasons against it, for the write gate
    std::vector<Text> check(const taganalysis::Report &report);
    // The gate refused, or the analysis failed
    FlowNext refused(const std::string &code, const Text &message);
    // The gate cleared the tag
    FlowNext cleared();
    FlowNext answered(bool yes);
    FlowNext reply(const Reply &reply);
    // The command could not be sent
    FlowNext notSent();
    // Timeout, or the connection closed
    FlowNext noAnswer();
    // Run: a Sequence with these steps
    const std::vector<Step> &steps() const { return m_steps; }
    // The sequence did not start
    FlowNext notStarted(const Text &error = {});
    // code, failedStep: from the sequence
    FlowNext ended(bool ok, const Text &error, const std::string &code, int failedStep);

    const Result &result() const { return m_result; }
    // The one written; a stopped clone's own
    const Dump &dump() const { return m_dump; }
    // What a question names; empty for empty tags
    Text replaces() const;

private:
    enum class State {
        Idle, Checking, Checked, Asking, Probe, Empty, Write, Verify, Seal, SealCheck, AmsSelect, AmsA, AmsB
    };

    std::vector<Text> judge(const taganalysis::Report &report);
    void log(const Text &text);
    FlowNext next(FlowNext::Kind kind);
    FlowNext send(State state, const Text &description, JsonObject command);
    FlowNext ask(Question question);
    FlowNext run(State state, const Text &description, std::vector<Step> steps, std::vector<Text> logStarted);
    // Empties, writes, compares, seals
    void count(FlowNext *next) const;
    FlowNext handle(const Reply &reply, bool answer);
    FlowNext chosen();
    // A tag in use: reset, then the clone
    // The original has the UID of its clone
    FlowNext probeAgain();
    FlowNext empty();
    FlowNext emptied(const JobNext &job);
    FlowNext writeCuid();
    FlowNext writeUfuid();
    FlowNext writeGtu();
    FlowNext onVerified(const Reply &reply, bool answer);
    FlowNext onSealChecked(const Reply &reply);
    // Checks block 0, or ends successfully
    FlowNext finishWithAms();
    // Send, else the log holds the reason
    bool startAms(FlowNext *next);
    // Why no AMS check runs; empty: it can
    bool amsPossible();
#if OSC_FEATURE_AMS_CHECK
    FlowNext onAmsSelected(const Reply &reply, bool answer);
#endif
    FlowNext probeBlock0(bool keyB);
    FlowNext onAmsProbe(bool keyB, const Reply &reply);
    FlowNext succeed();
    FlowNext fail(const std::string &code, const Text &text, bool resetHint = false);
    FlowNext failReader(const Reply &reply, bool answer);

    Hooks m_hooks;
    PasswordNames *m_names;
    Dump m_dump;
    Dump m_chosen; // while m_dump is the own one
    OwnDump m_own;
    Result m_result;
    State m_state = State::Idle;
    tagid::Identity m_checked; // the tag the gate saw
    tagid::ClonePath m_path = tagid::ClonePath::None; // of that tag
    bool m_isFilled = false; // or its content is unknown
    bool m_isInUse = false;  // needs m_reset first
    std::vector<bool> m_rest; // sectors a stopped clone lacks
    bool m_takesBlock0 = false;
    mfc::Logins m_logins; // of the probe that is out
    // Tag of the AMS check: sector 0
    std::string m_amsUid;
    Bytes m_amsKeys[2];
#if OSC_FEATURE_AMS_CHECK
    bool m_amsAlone = false; // not after a clone
#endif
    mfcreset::Request m_erase;
    mfcreset::Job m_reset;
    int m_sectorsDone = 0;
    int m_sectors = 0;
    std::vector<Step> m_steps;
    std::string m_readerError; // text of the last error reply
    std::vector<Text> m_log;
    Text m_last;
};

} // namespace osc::bambu

#endif // OSC_BAMBUFLOW_H

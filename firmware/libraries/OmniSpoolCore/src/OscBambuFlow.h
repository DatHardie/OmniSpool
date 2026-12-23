#ifndef OSC_BAMBUFLOW_H
#define OSC_BAMBUFLOW_H

#include "OscBambu.h"
#include "OscFlow.h"
#include "OscHkdf.h"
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

    explicit CloneFlow(Hooks hooks) : m_hooks(std::move(hooks)) {}

    // false: invalid dump; then the write gate
    bool start(Dump dump, Text *error);
    // AMS check alone; no code: not possible
    FlowNext checkAms(Dump dump);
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
    FlowNext notStarted();
    // code, failedStep: from the sequence
    FlowNext ended(bool ok, const Text &error, const std::string &code, int failedStep);

    const Result &result() const { return m_result; }

private:
    enum class State { Idle, Checking, Checked, Select, Asking, Write, Verify, Seal, SealCheck, AmsA, AmsB };

    void log(const Text &text);
    FlowNext next(FlowNext::Kind kind);
    FlowNext send(State state, const Text &description, JsonObject command);
    FlowNext ask(Question question);
    FlowNext run(State state, const Text &description, std::vector<Step> steps, std::vector<Text> logStarted);
    FlowNext handle(const Reply &reply, bool answer);
    FlowNext onSelected(const Reply &reply, bool answer);
    FlowNext writeCuid();
    FlowNext writeUfuid();
    FlowNext writeGtu();
    FlowNext onVerified(const Reply &reply);
    FlowNext onSealChecked(const Reply &reply);
    // Checks block 0, or ends successfully
    FlowNext finishWithAms();
    // Send, else the log holds the reason
    bool startAms(FlowNext *next);
    FlowNext probeBlock0(bool keyB);
    FlowNext onAmsProbe(bool keyB, const Reply &reply);
    FlowNext succeed();
    FlowNext fail(const std::string &code, const Text &text, bool resetHint = false);

    Hooks m_hooks;
    Dump m_dump;
    Result m_result;
    State m_state = State::Idle;
    tagid::Identity m_checked; // the tag the gate saw
    bool m_isFilled = false;   // or its content is unknown
    std::vector<Step> m_steps;
    std::string m_readerError; // text of the last error reply
    std::vector<Text> m_log;
    Text m_last;
};

} // namespace osc::bambu

#endif // OSC_BAMBUFLOW_H

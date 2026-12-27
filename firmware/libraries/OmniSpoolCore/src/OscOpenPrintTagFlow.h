#ifndef OSC_OPENPRINTTAGFLOW_H
#define OSC_OPENPRINTTAGFLOW_H

#include "OscBytes.h"
#include "OscFlow.h"
#include "OscOpenPrintTag.h"
#include "OscOpenPrintTagPlan.h"
#include "OscPasswordNames.h"
#include "OscReply.h"
#include "OscTagAnalysis.h"
#include "OscTagIdentity.h"
#include "OscTagProtection.h"
#include "OscText.h"

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace osc::opt {

// Writes OpenPrintTag data, sets or removes protection
// Request::erase: asks nothing, reports bare reasons
class WriteFlow
{
public:
    struct Result
    {
        tagid::Identity identity;
        bool initialized = false;
        int blocksWritten = 0;
        TagProtection protection = TagProtection::None; // as left behind
        Fields main;
        Fields aux;
        std::vector<Text> warnings;
    };

    WriteFlow(const Spec *spec, PasswordNames *names) : m_spec(spec), m_names(names) {}

    // passwordName: new password, or the tag's
    // false: invalid request; then the write gate
    bool start(Request request, std::string passwordName, Text *error);
    // Reasons against it, for the write gate
    std::vector<Text> check(const taganalysis::Report &report);
    // The gate refused, or the analysis failed
    FlowNext refused(const std::string &code, const Text &message);
    // The gate cleared the tag
    FlowNext cleared();
    FlowNext answered(bool yes);
    // Saved password: 4 bytes, the rest unused
    FlowNext fetched(const Bytes &pwd, const Bytes &pack);
    FlowNext notFetched(const Text &error);
    FlowNext reply(const Reply &reply);
    // The command could not be sent
    FlowNext notSent();
    // Timeout, or the connection closed
    FlowNext noAnswer();

    const Result &result() const { return m_result; }
    // After the end
    void wipePasswords();

private:
    enum class State { Idle, Checking, Checked, AskFirst, AskLock, Fetch, Steps };
    // What a failure at this step means
    enum class Stage { Prepare, Data, Protect, Optional, Last };
    struct Step
    {
        Text text;
        Bytes data; // i15xfer request
        Stage stage = Stage::Data;
        std::uint8_t passwordId = 0; // SET PASSWORD after GET RANDOM NUMBER
        Bytes password;
        bool knownPassword = false; // tries the tag's known passwords
        int verifyFirst = -1;       // read back
        int verifyCount = 0;
        bool fieldOff = false;
        bool checkPages = false; // compare GET NXP SYSTEM INFORMATION
        int checkLock = -1;      // did LOCK BLOCK reach this block?
        bool again = false;      // sent once more
        bool afterWrite = false; // did WRITE PASSWORD reach the tag?
        bool lost = false;       // part of loginAgain()
    };

    void log(const Text &text);
    void warn(const Text &text);
    FlowNext next(FlowNext::Kind kind);
    FlowNext ask(State state, Question question);
    FlowNext askLock();
    FlowNext fetchPasswords();
    FlowNext fetchNext();
    FlowNext buildSteps();
    void addStep(const Text &text, Bytes data, Stage stage);
    void addFieldOff(std::size_t at);
    void addAuth(std::uint8_t id, const Bytes &password, Stage stage);
    void addKnownAuth(std::uint8_t id, Stage stage);
    void addWritePassword(std::uint8_t id, const Bytes &password, Stage stage);
    void addVerify();
    void forget(std::uint8_t id);
    void forgetAll();
    const std::vector<Bytes> &candidates(std::uint8_t id) const;
    bool tryNextPassword(const Step &step);
    void skipLock(std::uint8_t code);
    bool askWhatHappened(const Step &step, const std::string &error);
    bool lockAgain(const Step &check);
    bool loginAgain(const Step &step, const Reply &reply);
    std::vector<Step> takeRest();
    Text stageText(const Step &step) const;
    FlowNext nextStep();
    FlowNext handle(const Reply &reply, const std::string &failure);
    FlowNext failStep(const Step &step, const Reply &reply, const std::string &code);
    FlowNext succeed();
    FlowNext fail(const std::string &code, const Text &text, bool analyse = false);

    const Spec *m_spec;
    PasswordNames *m_names;
    Request m_request;
    std::string m_passwordName;
    State m_state = State::Idle;
    taganalysis::Report m_report; // the tag the gate saw
    bool m_hasNoPassword = false; // the only reason against unprotectOnly
    Plan m_plan;
    Result m_result;
    std::string m_uid;
    std::vector<std::string> m_oldNames; // link and pending before this run
    std::vector<std::string> m_toFetch; // names left
    std::vector<Bytes> m_fetched;
    Bytes m_new; // chosen password
    // The tag's possible passwords, likeliest first
    std::vector<Bytes> m_readWriteKnown;
    std::vector<Bytes> m_privacyKnown;
    std::map<std::uint8_t, std::size_t> m_try; // index into the lists
    std::set<std::pair<std::uint8_t, std::size_t>> m_twice; // tried again already
    std::map<std::uint8_t, Bytes> m_given;     // passwords given since field on
    Reply m_lost;                              // why loginAgain() runs
    Step m_lostStep;
    std::vector<Step> m_steps;
    std::size_t m_step = 0; // running one plus 1
    Bytes m_random;
    bool m_written = false; // tag changed
    int m_locked = 0;       // blocks locked for good
    int m_lockAgain = 0;    // LOCK BLOCK sent once more
    bool m_restores = false; // erase: sets known passwords back
    bool m_skipLast = false;
    bool m_isMute = false; // after SET PASSWORD: field off at the end
    std::string m_endCode; // failed, but the field goes off first
    Text m_endText;
    bool m_endAnalyse = false;
    std::vector<Text> m_log;
};

} // namespace osc::opt

#endif // OSC_OPENPRINTTAGFLOW_H

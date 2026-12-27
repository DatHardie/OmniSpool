#ifndef OSC_TAGRESETFLOW_H
#define OSC_TAGRESETFLOW_H

#include "OscFlow.h"
#include "OscJob.h"
#include "OscMfc.h"
#include "OscMfcReset.h"
#include "OscOpenPrintTagFlow.h"
#include "OscPasswordNames.h"
#include "OscQuestion.h"
#include "OscReply.h"
#include "OscSequence.h"
#include "OscTagAnalysis.h"
#include "OscTagReset.h"
#include "OscText.h"

#include <string>
#include <vector>

namespace osc::tagreset {

// Runs a plan, job by tag family
class Job
{
public:
    // Fails at once if not possible
    JobNext start(const Plan &plan);
    // Code of a failure: for Flow::ended()
    JobNext reply(const Reply &reply);
    // The command could not be sent
    JobNext notSent();
    // Timeout, or the connection closed
    JobNext noAnswer();
    // After the end
    void wipePasswords();

private:
    bool m_isClassic = false;
    mfcreset::Job m_classic;
    Sequence m_sequence;
};

// Write gate, question, probe, reset, in this order
class Flow
{
public:
    // names may be null; resets forget the tag
    explicit Flow(PasswordNames *names = nullptr);
    // Name of the mode for the write gate
    static Text mode();
    static Text title();

    // expectedUid: refuse when another tag lies there
    void start(std::string expectedUid);
    // Reasons against it, for the write gate
    std::vector<Text> check(const taganalysis::Report &report);
    // The gate refused, or the analysis failed
    FlowNext refused(const std::string &code, const Text &message);
    // The gate cleared the tag
    FlowNext cleared();
    FlowNext answered(bool yes);
    // Run: the Job did not start
    FlowNext notStarted(const Text &error);
    // code: from the job
    FlowNext ended(bool ok, const Text &error, const std::string &code = {});
    // The probe; NFC-V tags: all without a Job
    FlowNext reply(const Reply &reply);
    FlowNext notSent();
    FlowNext noAnswer();
    FlowNext fetched(const Bytes &pwd, const Bytes &pack);
    FlowNext notFetched(const Text &error);

    // Complete after check()
    const Plan &plan() const { return m_plan; }
    // After the end; the plan is then empty
    void wipePasswords();

private:
    enum class State { Idle, Checking, Checked, Asking, Probing, Running };

    Question question() const;
    FlowNext probe();
    FlowNext run();
    FlowNext forwarded(FlowNext next);
    FlowNext fail(const std::string &code, const Text &message);

    PasswordNames *m_names;
    opt::WriteFlow m_type5; // erases NFC-V tags
    State m_state = State::Idle;
    std::string m_expected;
    std::string m_uid;
    Plan m_plan;
    mfc::Logins m_logins; // of the probe
    std::string m_code; // own refusal of check()
    Text m_message;
};

} // namespace osc::tagreset

#endif // OSC_TAGRESETFLOW_H

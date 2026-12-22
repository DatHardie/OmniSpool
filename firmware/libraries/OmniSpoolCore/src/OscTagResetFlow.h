#ifndef OSC_TAGRESETFLOW_H
#define OSC_TAGRESETFLOW_H

#include "OscJob.h"
#include "OscMfcReset.h"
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
    JobNext reply(const Reply &reply);
    // The command could not be sent
    JobNext notSent();
    // Timeout, or the connection closed
    JobNext noAnswer();

private:
    bool m_isClassic = false;
    mfcreset::Job m_classic;
    Sequence m_sequence;
};

// Write gate, question, reset, in this order
class Flow
{
public:
    // What to do now
    struct Next
    {
        enum class Kind {
            Ask,      // question, then answered()
            Run,      // show log, run plan(), then ended()
            Finished, // message
            Failed,   // code and message
        };
        Kind kind = Kind::Failed;
        Question question;
        std::vector<Text> log;
        std::string code;
        Text message;
    };

    // Name of the mode for the write gate
    static Text mode();

    // expectedUid: refuse when another tag lies there
    void start(std::string expectedUid);
    // Reasons against it, for the write gate
    std::vector<Text> check(const taganalysis::Report &report);
    // The gate refused, or the analysis failed
    Next refused(const std::string &code, const Text &message);
    // The gate cleared the tag
    Next cleared();
    Next answered(bool yes);
    // The job did not start
    Next notStarted(const Text &error);
    Next ended(bool ok, const Text &error);

    // Complete after check()
    const Plan &plan() const { return m_plan; }

private:
    enum class State { Idle, Checking, Checked, Asking, Running };

    Question question() const;
    Next fail(const std::string &code, const Text &message);

    State m_state = State::Idle;
    std::string m_expected;
    std::string m_uid;
    Plan m_plan;
    std::string m_code; // own refusal of check()
    Text m_message;
};

} // namespace osc::tagreset

#endif // OSC_TAGRESETFLOW_H

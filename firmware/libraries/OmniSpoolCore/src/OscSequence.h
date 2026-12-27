#ifndef OSC_SEQUENCE_H
#define OSC_SEQUENCE_H

#include "OscJob.h"
#include "OscJson.h"
#include "OscMfc.h"
#include "OscNtag.h"
#include "OscReply.h"
#include "OscText.h"

#include <string>
#include <vector>

// Reader commands run one after another
namespace osc {

// Raw READ whose answer starts with the UID
inline constexpr char ReadBlock0[] = "3000";

struct Step
{
    JsonObject command;
    std::string expect; // expected reply "data" in hex, empty: any
    int timeoutMs = 0;
    Text text;                     // status bar step
    std::vector<std::string> uids; // allowed reply "uid", empty: any
    // Bad answer: again from so many steps before
    // -1: stop
    int back = -1;
    bool limited = false; // NTAG that counts wrong passwords
};

// Runs steps, stops at the first failure
class Sequence
{
public:
    // Fails at once without steps
    JobNext start(std::vector<Step> steps);
    JobNext reply(const Reply &reply);
    // The command could not be sent
    JobNext notSent();
    // Timeout, or the connection closed
    JobNext noAnswer();

    // Step whose command is out, else -1
    int step() const { return m_index; }
    // The command out is not the step's
    bool isChecking() const { return m_waiting || m_shortened || m_rewritten >= 0; }
    // After a failure, else -1
    int failedStep() const { return m_failedStep; }
    // After the end: the commands may hold passwords
    void wipeCommands();

private:
    JobNext send() const;
    JobNext fail(const Text &error, const std::string &code = {});
    int opened() const;
    JobNext again(bool lost);
    JobNext nextStep();
    // mfcwrite: the sector of the failed block again
    JobNext writeAgain(const Reply &reply);
    // Reads what may be stored, with new keys
    enum class Look { TrailerA, TrailerB, Data, Uid };
    JobNext look(Look what);
    JobNext onLook(const Reply &reply);
    // Block 0: the UID shows the result
    JobNext lookUid(const Reply &reply);
    JobNext onUid(const Reply &reply);
    // Empty: a tag this step may write to
    Text otherTag(const Step &step, const std::string &uid) const;

    std::vector<Step> m_steps;
    int m_index = -1;
    int m_reached = 0; // farthest step
    int m_repeats = 0; // since then
    int m_returns = 0; // of a lost tag, since then
    int m_resume = -1; // step to go on with
    bool m_waiting = false; // for a lost tag
    bool m_looking = false; // mfcwrite: is the sector stored
    Look m_look = Look::TrailerA;
    bool m_dataOpen = false; // data blocks failed after their check
    bool m_shortened = false; // mfcwrite: from a failed sector on
    mfc::Logins m_logins;     // of its first sector
    ntag::Again m_ntag;
    int m_rewritten = -1;   // sector written a second time
    Reply m_refusal;        // why it was
    int m_failedStep = -1;
};

} // namespace osc

#endif // OSC_SEQUENCE_H

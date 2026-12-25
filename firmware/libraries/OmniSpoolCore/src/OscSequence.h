#ifndef OSC_SEQUENCE_H
#define OSC_SEQUENCE_H

#include "OscJob.h"
#include "OscJson.h"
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
    // Garbled or missing answer: again from so many
    // steps before, -1: stop
    int back = -1;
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
    // The command out is not that of the step
    bool isChecking() const { return m_checking; }
    // After a failure, else -1
    int failedStep() const { return m_failedStep; }
    // After the end: the commands may hold passwords
    void wipeCommands();

private:
    JobNext send() const;
    JobNext fail(const Text &error, const std::string &code = {});
    JobNext again();
    // Empty: a tag this step may write to
    Text otherTag(const Step &step, const std::string &uid) const;

    std::vector<Step> m_steps;
    int m_index = -1;
    int m_reached = 0; // farthest step
    int m_repeats = 0; // since then
    bool m_checking = false;
    int m_failedStep = -1;
};

} // namespace osc

#endif // OSC_SEQUENCE_H

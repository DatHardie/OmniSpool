#ifndef OSC_FLOW_H
#define OSC_FLOW_H

#include "OscJson.h"
#include "OscQuestion.h"
#include "OscText.h"

#include <string>
#include <vector>

namespace osc {

// What the flow of a mode wants now
struct FlowNext
{
    enum class Kind {
        Send,     // command, then reply()
        Ask,      // question, then answered()
        Fetch,    // saved password by name, then fetched()
        Run,      // the job of the flow, then ended()
        Finished, // done
        Failed,   // code and message; also if nothing was due
    };
    // What helps after a failure
    enum class Hint { None, Analyse, Reset };
    Kind kind = Kind::Failed;
    std::vector<Text> log;        // shown first
    std::vector<Text> logStarted; // shown once command or job runs
    Text description;             // name of the command
    JsonObject command;
    Question question;
    std::string password; // name to fetch
    std::vector<std::string> quiet; // error codes the flow shows itself
    int done = 0;                   // progress, unless total is 0
    int total = 0;
    int part = 0;                   // steps this command does, see osc::Bar
    int stage = 0;                  // of stages, if it has several
    int stages = 0;
    Hint hint = Hint::None;
    bool uidMayDiffer = false; // Reset: writing may have changed it
    std::string code;
    Text message;             // empty: unknown error
    bool readerError = false; // the reader's text, or logged already
};

} // namespace osc

#endif // OSC_FLOW_H

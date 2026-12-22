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
    Kind kind = Kind::Failed;
    std::vector<Text> log;        // shown first
    std::vector<Text> logStarted; // shown once command or job runs
    Text description;             // name of the command
    JsonObject command;
    Question question;
    std::string password;   // name to fetch
    bool resetHint = false; // a reset may help
    std::string code;
    Text message;             // empty: unknown error
    bool readerError = false; // message is the reader's text
};

} // namespace osc

#endif // OSC_FLOW_H

#ifndef OSC_JOB_H
#define OSC_JOB_H

#include "OscJson.h"
#include "OscText.h"

#include <string>
#include <vector>

namespace osc {

// What a job of reader commands wants now
struct JobNext
{
    enum class Kind {
        Send,     // command, then reply()
        Finished, // done
        Failed,   // error and code; also if none was running
    };
    Kind kind = Kind::Failed;
    std::vector<Text> log; // shown first
    JsonObject command;
    int timeoutMs = 0;              // 0: default
    std::vector<std::string> quiet; // expected error codes
    Text step;                      // for the status bar
    int done = 0;                   // progress, unless total is 0
    int total = 0;
    int part = 0; // steps this command does, see osc::Bar
    Text error;
    std::string code; // the reader's, may be empty
};

} // namespace osc

#endif // OSC_JOB_H

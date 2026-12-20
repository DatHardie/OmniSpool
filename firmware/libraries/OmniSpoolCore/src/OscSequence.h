#ifndef OSC_SEQUENCE_H
#define OSC_SEQUENCE_H

#include "OscJson.h"
#include "OscText.h"

#include <string>
#include <vector>

// Reader commands run one after another
namespace osc {

struct Step
{
    JsonObject command;
    std::string expect; // expected reply "data" in hex, empty: any
    int timeoutMs = 0;
    Text text;                     // status bar step
    std::vector<std::string> uids; // allowed reply "uid", empty: any
};

} // namespace osc

#endif // OSC_SEQUENCE_H

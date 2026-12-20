#ifndef OSC_TAGRESET_H
#define OSC_TAGRESET_H

#include "OscBytes.h"
#include "OscMfcReset.h"
#include "OscSequence.h"
#include "OscTagAnalysis.h"
#include "OscText.h"

#include <vector>

// Back to the delivery state, per tag family
namespace osc::tagreset {

enum class Strategy { None, Classic, Gen1Backdoor, Gen4Gtu, Ntag, WrongType };

struct Plan
{
    Strategy strategy = Strategy::None;
    std::vector<Text> steps;    // what will be written
    std::vector<Text> keeps;    // what stays as it is
    std::vector<Text> blockers; // why it is not possible
    bool strongConfirm = false; // cannot be recreated
    mfcreset::Request classic;  // Classic
    std::vector<Step> sequence; // all others

    bool possible() const { return strategy != Strategy::None && blockers.empty(); }
};

Plan plan(const taganalysis::Report &report);
// Blocks 1 to the end in transport state
Bytes transportImage(int tagBlocks);

} // namespace osc::tagreset

#endif // OSC_TAGRESET_H

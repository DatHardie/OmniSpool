#ifndef OSC_GATE_H
#define OSC_GATE_H

#include "OscFeatures.h"
#include "OscMfc.h"
#include "OscReply.h"
#include "OscTagAnalysis.h"
#include "OscTagReset.h"
#include "OscText.h"

#include <string>
#include <vector>

// May a mode write the analysed tag?
namespace osc::gate {

// Code of a tag the mode cannot write
inline constexpr char Refused[] = "refused";

struct Verdict
{
    bool cleared = false; // only then may the mode write
    std::string code;     // Refused, or why the analysis failed
    Text message;
    Text warning;         // cleared: may be no original tag
    tagreset::Plan reset; // refused: the way back
};

#if OSC_FEATURE_PC_EXTRAS
Text checking(const std::string &mode);
#endif
// mode, error: as shown to the user
Verdict failed(const std::string &mode, const std::string &error, const std::string &code);
// reasons: from the mode's writecheck; empty allows writing
Verdict decide(const std::string &mode, const taganalysis::Report &report, const std::vector<Text> &reasons);

// uid: tag about to be written
bool isCheckedTag(const tagid::Identity &checked, const std::string &uid);
Text tagChanged();
// Before the first write; code: why it stopped
Text nothingWritten(const std::string &code, const Text &error);
// Block 0 of an original takes no write
enum class Block0 { Writable, Fixed, Unknown, Again }; // Again: send the probe once more
JsonObject block0Probe(const mfcreset::Request &clone);
Block0 block0Answer(const Reply &reply, mfc::Logins *logins);
// Shown when writing starts
Text keepTagHint(bool sectors = true); // MIFARE Classic: a break can ruin one

} // namespace osc::gate

#endif // OSC_GATE_H

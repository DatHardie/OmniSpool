#ifndef OSC_TAGCLONE_H
#define OSC_TAGCLONE_H

#include "OscBytes.h"
#include "OscFeatures.h"
#include "OscFlow.h"
#include "OscSequence.h"
#include "OscTagAnalysis.h"
#include "OscTagKeys.h"
#include "OscText.h"
#include "OscType5.h"

#include <string>
#include <vector>

#if OSC_FEATURE_TAG_CLONE

// Clones one tag onto another, content not interpreted
namespace osc::tagclone {

// A tag as read, ready to write
struct Source
{
    tagid::Identity identity;
    taganalysis::Family family = taganalysis::Family::None;
    Bytes image;          // MIFARE Classic: all blocks with keys
    tagkeys::Keys keys;   // MIFARE Classic: keys of the image
    Bytes cc;             // NTAG: capability container
    Bytes data;           // NTAG: user memory
    type5::Memory memory; // NFC-V
    bool bambu = false;
    std::vector<Text> notes;    // what a clone will not have
    std::vector<Text> blockers; // why it cannot be cloned

    bool isValid() const { return identity.isValid() && blockers.empty(); }
};
Source source(const taganalysis::Report &report);

enum class Method {
    Memory,  // UID stays
    Cuid,    // Gen 2: block 0 like any block
    Fuid,    // the same, UID only once
    Gen1,    // backdoor 40/43, UFUID not sealed
    Gen4Gtu, // CF commands
};

// Only what the target lacks
struct Plan
{
    Method method = Method::Memory;
    std::vector<Step> steps;
    std::vector<Text> blockers;

    bool writesUid() const { return method != Method::Memory; }
    // The tag holds the clone already
    bool isDone() const { return blockers.empty() && steps.empty(); }
};
// withUid false: the UID may differ
Plan plan(const Source &source, const taganalysis::Report &target, bool withUid = true);
// Before writing plan of source onto target
Question question(const Source &source, const Plan &plan, const taganalysis::Report &target);

// Reads a tag, writes clones onto other tags.
// The caller analyses, asks and runs the steps
class Flow
{
public:
    struct Result
    {
        tagid::Identity target; // as found before writing
        Method method = Method::Memory;
        bool written = false; // false: the clone was there already
        bool verified = false;
        bool sameUid = false;
        std::string code; // empty on success
        Text message;
    };

    const Source &source() const { return m_source; }
    const Result &result() const { return m_result; }
    const std::vector<Step> &steps() const { return m_plan.steps; }
    // Run: the analysis, then verified()
    bool isVerifying() const { return m_state == State::Verifying; }

    // The tag to clone was analysed
    FlowNext sourceRead(bool ok, const taganalysis::Report &report, const std::string &code, const Text &error);
    // Failed unless a source is kept
    FlowNext begin();
    // Why the target cannot take it
    std::vector<Text> check(const taganalysis::Report &target) const;
    // A reset can make the target fit
    bool resetHelps(const taganalysis::Report &target) const;
    FlowNext cleared(const taganalysis::Report &target);
    FlowNext answered(bool yes);
    FlowNext notStarted();
    FlowNext ended(bool ok, const Text &error, const std::string &code, int failedStep);
    FlowNext verified(bool ok, const taganalysis::Report &report, const Text &error);

private:
    enum class State { Idle, Checking, Asking, Writing, Verifying };

    FlowNext succeed(const Text &message);
    FlowNext fail(const std::string &code, const Text &message);

    Source m_source;
    Plan m_plan;
    Result m_result;
    State m_state = State::Idle;
};

} // namespace osc::tagclone

#endif // OSC_FEATURE_TAG_CLONE

#endif // OSC_TAGCLONE_H

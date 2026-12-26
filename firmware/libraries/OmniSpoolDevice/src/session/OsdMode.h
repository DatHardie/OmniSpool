#ifndef OSD_MODE_H
#define OSD_MODE_H

#include "OsdDumps.h"
#include "OsdPasswords.h"

#include <OmniSpoolCore.h>

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace osd {

// What the process writes or reads
struct Subject
{
    std::string text;
    std::string colorHex; // empty: none
};

// A function for tags: flow and job
class Mode
{
public:
    virtual ~Mode() = default;

    // Head of the process screen
    virtual osc::Text title() const = 0;
    virtual osc::Text subtitle() const { return {}; }
    // Name for the write gate
    virtual osc::Text gateName() const = 0;
    virtual Subject subject() const { return {}; }
    // While it writes
    virtual osc::Text keepHint() const { return osc::gate::keepTagHint(); }
    // false: only reads, so without write gate
    virtual bool writes() const { return true; }
    // Done offers the same for the next tag
    virtual bool repeats() const { return false; }
    // Done, but the user must know this
    virtual osc::Text caution() const { return {}; }
    // Done: UID of a dump to clone, else empty
    virtual std::string dumpUid() const { return {}; }
    // Writing may leave another UID on the tag
    virtual bool changesUid() const { return false; }
    // Before every tag; false: error says why
    virtual bool start(osc::Text *error) = 0;
    // For the analysis: PWD and PACK this tag may have
    virtual std::vector<osc::Bytes> passwords(const std::string &) { return {}; }
    // The next start accepts any tag
    virtual void takeAnyTag() {}
    // As in the flows of OmniSpoolCore
    virtual std::vector<osc::Text> check(const osc::taganalysis::Report &report) = 0;
    virtual osc::FlowNext refused(const std::string &code, const osc::Text &message) = 0;
    virtual osc::FlowNext cleared() = 0;
    virtual osc::FlowNext answered(bool yes) = 0;
    // Commands of the flow itself
    virtual osc::FlowNext reply(const osc::Reply &) { return {}; }
    virtual osc::FlowNext notSent() { return {}; }
    virtual osc::FlowNext noAnswer() { return {}; }
    virtual osc::FlowNext fetch(const std::string &) { return {}; }
    // Run: the job, then jobEnded()
    virtual osc::JobNext startJob() { return {}; }
    virtual osc::JobNext jobReply(const osc::Reply &) { return {}; }
    virtual osc::JobNext jobNotSent() { return {}; }
    virtual osc::JobNext jobNoAnswer() { return {}; }
    virtual osc::FlowNext jobEnded(const osc::JobNext &) { return {}; }
};

// passwords, all modes: may be null, else open only during a process

// expectedUid: only this tag, empty: any
std::shared_ptr<Mode> resetMode(std::string expectedUid, Passwords *passwords);

// data must be valid; protection: not Keep; passwordName: for Password
std::shared_ptr<Mode> openSpoolMode(osc::openspool::Data data, osc::TagProtection protection, Passwords *passwords,
                                    std::string passwordName = {});
// The rule of that mode, without its question
// passwordTried: false: the chosen one may still fit
std::vector<osc::Text> openSpoolReasons(const osc::taganalysis::Report &report, const osc::Bytes &ndefMessage,
                                        osc::TagProtection protection, bool passwordTried = true);
// Button and check mark of a permanent lock
void asksLock(osc::Question *question);
// Says more than that OmniSpool does not know it
void replaceUnknown(std::vector<osc::Text> *reasons, const osc::Text &text);
// Would a saved password help against these reasons?
// reset: only a reset needs that of the directory
bool needsPassword(const std::vector<osc::Text> &reasons, const osc::taganalysis::Report &report, bool reset = false);

using Random = std::function<osc::Bytes(std::size_t count)>;
// request: valid, clears; protection: not Keep; passwordName: for Password
std::shared_ptr<Mode> openPrintTagMode(osc::opt::Request request, Random random, Passwords *passwords,
                                       std::string passwordName = {});
// The rule of that mode, without its questions
// passwordSaved: one that may fit the tag
std::vector<osc::Text> openPrintTagReasons(const osc::taganalysis::Report &report,
                                           const osc::opt::Request &request, bool passwordSaved);
// RFC 9562 version 4, from 16 random bytes
std::string randomUuid(osc::Bytes random);

// data must be valid
// passwords: may be null
std::shared_ptr<Mode> tigerTagMode(osc::tiger::Data data, Subject subject, Passwords *passwords);

Subject subjectOf(const osc::bambu::Dump &dump);
// Saves the dump of a Bambu Lab tag
std::shared_ptr<Mode> bambuReadMode(osc::HmacSha256 hmac, std::shared_ptr<const Dumps> dumps);
// Writes the dump onto a magic tag
// passwords: may be null
// once: a stopped clone goes on with its tag only
// own: may be null, see CloneFlow::start
std::shared_ptr<Mode> bambuCloneMode(osc::bambu::Dump dump, osc::HmacSha256 hmac,
                                     std::function<osc::ReaderInfo()> reader, Passwords *passwords,
                                     bool once = false, osc::bambu::CloneFlow::OwnDump own = {});

} // namespace osd

#endif // OSD_MODE_H

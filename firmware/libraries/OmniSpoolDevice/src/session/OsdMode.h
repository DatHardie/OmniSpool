#ifndef OSD_MODE_H
#define OSD_MODE_H

#include <OmniSpoolCore.h>

#include <memory>
#include <string>
#include <vector>

namespace osd {

// A function that writes tags: flow and job
class Mode
{
public:
    virtual ~Mode() = default;

    // Head of the process screen
    virtual osc::Text title() const = 0;
    // Name for the write gate
    virtual osc::Text gateName() const = 0;
    // Before every tag; false: error says why
    virtual bool start(osc::Text *error) = 0;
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
    virtual osc::FlowNext notFetched(const osc::Text &) { return {}; }
    // Run: the job, then jobEnded()
    virtual osc::JobNext startJob() { return {}; }
    virtual osc::JobNext jobReply(const osc::Reply &) { return {}; }
    virtual osc::JobNext jobNotSent() { return {}; }
    virtual osc::JobNext jobNoAnswer() { return {}; }
    virtual osc::FlowNext jobEnded(const osc::JobNext &) { return {}; }
};

// expectedUid: only this tag, empty: any
std::shared_ptr<Mode> resetMode(std::string expectedUid);

} // namespace osd

#endif // OSD_MODE_H

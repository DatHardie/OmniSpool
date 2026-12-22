#include "OsdMode.h"

#include <utility>

namespace osd {

namespace {

class ResetMode : public Mode
{
public:
    explicit ResetMode(std::string expectedUid) : m_expected(std::move(expectedUid)) {}

    osc::Text title() const override { return OSC_TR("OsdMode", "Reset tag"); }
    osc::Text gateName() const override { return osc::tagreset::Flow::mode(); }
    bool start(osc::Text *) override
    {
        m_flow.start(m_expected);
        return true;
    }
    void takeAnyTag() override { m_expected.clear(); }
    std::vector<osc::Text> check(const osc::taganalysis::Report &report) override { return m_flow.check(report); }
    osc::FlowNext refused(const std::string &code, const osc::Text &message) override
    {
        return m_flow.refused(code, message);
    }
    osc::FlowNext cleared() override { return m_flow.cleared(); }
    osc::FlowNext answered(bool yes) override { return m_flow.answered(yes); }
    osc::JobNext startJob() override { return m_job.start(m_flow.plan()); }
    osc::JobNext jobReply(const osc::Reply &reply) override { return m_job.reply(reply); }
    osc::JobNext jobNotSent() override { return m_job.notSent(); }
    osc::JobNext jobNoAnswer() override { return m_job.noAnswer(); }
    osc::FlowNext jobEnded(const osc::JobNext &end) override
    {
        return m_flow.ended(end.kind == osc::JobNext::Kind::Finished, end.error);
    }

private:
    std::string m_expected;
    osc::tagreset::Flow m_flow;
    osc::tagreset::Job m_job;
};

} // namespace

std::shared_ptr<Mode> resetMode(std::string expectedUid)
{
    return std::make_shared<ResetMode>(std::move(expectedUid));
}

} // namespace osd

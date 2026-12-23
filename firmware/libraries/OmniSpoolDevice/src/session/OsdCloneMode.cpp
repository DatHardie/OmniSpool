#include "OsdMode.h"

#include <OscProtocol.h>

#include <utility>

namespace osd {

namespace {

using osc::bambu::Ams;
using osc::tagid::ClonePath;

class BambuCloneMode : public Mode
{
public:
    BambuCloneMode(osc::bambu::Dump dump, osc::HmacSha256 hmac, std::function<osc::ReaderInfo()> reader)
        : m_dump(std::move(dump)), m_flow({std::move(reader), {}, std::move(hmac)})
    {
    }

    osc::Text title() const override { return OSC_TR("OsdMode", "Write"); }
    osc::Text subtitle() const override { return gateName(); }
    osc::Text gateName() const override { return osc::Text("", "Bambu Lab"); }
    Subject subject() const override { return subjectOf(m_dump); }
    osc::Text caution() const override
    {
        if (m_flow.result().ams != Ams::Writable)
            return {};
        return OSC_TR("OsdMode", "Do not put this tag into the AMS: its block 0 accepts writes, and the AMS would make "
                                 "the tag unusable.");
    }
    bool changesUid() const override { return true; }

    bool start(osc::Text *error) override
    {
        return m_flow.start(m_dump, error);
    }
    std::vector<osc::Text> check(const osc::taganalysis::Report &report) override
    {
        return m_flow.check(report);
    }
    osc::FlowNext refused(const std::string &code, const osc::Text &message) override
    {
        return m_flow.refused(code, message);
    }
    osc::FlowNext cleared() override { return m_flow.cleared(); }
    osc::FlowNext answered(bool yes) override { return worded(m_flow.answered(yes)); }
    osc::FlowNext reply(const osc::Reply &reply) override { return worded(m_flow.reply(reply)); }
    osc::FlowNext notSent() override { return worded(m_flow.notSent()); }
    osc::FlowNext noAnswer() override { return worded(m_flow.noAnswer()); }

    osc::JobNext startJob() override
    {
        const osc::JobNext next = m_job.start(m_flow.steps());
        m_started = next.kind != osc::JobNext::Kind::Failed;
        return next;
    }
    osc::JobNext jobReply(const osc::Reply &reply) override { return m_job.reply(reply); }
    osc::JobNext jobNotSent() override
    {
        m_started = m_started && m_job.step() > 0;
        return m_job.notSent();
    }
    osc::JobNext jobNoAnswer() override { return m_job.noAnswer(); }
    osc::FlowNext jobEnded(const osc::JobNext &end) override
    {
        if (m_started)
            return worded(m_flow.ended(end.kind == osc::JobNext::Kind::Finished, end.error, end.code,
                                       m_job.failedStep()));
        osc::FlowNext next = m_flow.notStarted();
        next.message = end.error;
        return next;
    }

private:
    osc::FlowNext worded(osc::FlowNext next) const
    {
        osc::Question &q = next.question;
        if (next.kind == osc::FlowNext::Kind::Ask && m_flow.result().path == ClonePath::Fuid) {
            q.kind = osc::Question::Kind::Warning;
            //: %1 = UID
            q.text = OSC_TR("OsdMode", "A FUID tag takes the UID only once: it keeps UID %1 for good. If writing stops "
                                       "halfway, the clone can never be finished.\n\nDo not swap the tag now.")
                         .arg(m_dump.uid);
            q.acceptText = OSC_TR("OpenSpoolTab", "Write tag");
            q.checkText = OSC_TR("OsdMode", "I know that the tag keeps this UID for good.");
        } else if (next.kind == osc::FlowNext::Kind::Ask && m_flow.result().path == ClonePath::Ufuid) {
            q.kind = osc::Question::Kind::Warning;
            q.acceptText = OSC_TR("OsdMode", "Write and lock");
            q.checkText = OSC_TR("OsdMode", "I know that this tag can never be changed again.");
        } else if (next.kind == osc::FlowNext::Kind::Finished) {
            const osc::Text done =
                (m_flow.result().path == ClonePath::Ufuid
                     ? OSC_TR("BambuClone", "OK: Bambu clone written, verified and sealed (UID %1).")
                     : OSC_TR("BambuClone", "OK: Bambu clone written and verified (UID %1)."))
                    .arg(m_dump.uid);
            next.message = m_flow.result().ams == Ams::Writable
                               ? done // see caution()
                               : osc::Text("", "%1\n\n%2").arg(done).arg(next.message);
        }
        return next;
    }

    osc::bambu::Dump m_dump;
    osc::bambu::CloneFlow m_flow;
    osc::Sequence m_job;
    bool m_started = false;
};

} // namespace

std::shared_ptr<Mode> bambuCloneMode(osc::bambu::Dump dump, osc::HmacSha256 hmac,
                                     std::function<osc::ReaderInfo()> reader)
{
    return std::make_shared<BambuCloneMode>(std::move(dump), std::move(hmac), std::move(reader));
}

} // namespace osd

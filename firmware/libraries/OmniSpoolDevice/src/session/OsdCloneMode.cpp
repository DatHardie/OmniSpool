#include "OsdMode.h"
#include "OsdOpenPasswords.h"

#include <OscProtocol.h>

#include <utility>

namespace osd {

namespace {

using osc::bambu::Ams;
using osc::tagid::ClonePath;

class BambuCloneMode : public Mode
{
public:
    BambuCloneMode(osc::bambu::Dump dump, osc::HmacSha256 hmac, std::function<osc::ReaderInfo()> reader,
                   Passwords *passwords, bool once, osc::bambu::CloneFlow::OwnDump own)
        : m_dump(std::move(dump)), m_own(std::move(own)), m_passwords(passwords),
          m_flow({std::move(reader), {}, std::move(hmac)}, m_passwords.names()), m_once(once)
    {
    }

    osc::Text title() const override { return OSC_TR("OsdMode", "Write"); }
    osc::Text subtitle() const override { return gateName(); }
    osc::Text gateName() const override { return osc::Text("", "Bambu Lab"); }
    Subject subject() const override { return subjectOf(m_dump); }
    osc::Text caution() const override
    {
        return m_flow.result().amsWarning;
    }
    bool changesUid() const override { return true; }

    bool start(osc::Text *error) override
    {
        m_passwords.start();
        m_started = false;
        return m_flow.start(m_dump, error, m_own);
    }
    std::vector<osc::Bytes> passwords(const std::string &uid) override
    {
        // NTAGs have 7 bytes and count wrong ones
        return uid.size() == 8 ? m_passwords.forTag(uid, {}) : std::vector<osc::Bytes>();
    }
    std::vector<osc::Text> check(const osc::taganalysis::Report &report) override
    {
        std::vector<osc::Text> reasons = m_passwords.explained(m_flow.check(report), report, true);
        m_passwords.close();
        // Else two tags with one UID
        const std::string &uid = report.identity.uid;
        if (reasons.empty() && !m_stoppedUid.empty() && !osc::equalNoCase(uid, m_stoppedUid)
            && !osc::equalNoCase(uid, m_flow.dump().uid))
            reasons.push_back(OSC_TR("OsdMode", "The tag of the stopped clone may already have this UID. Go back and write "
                                                "again: this tag then gets another one.")
                                  .as(osc::Text::Meaning::Stays));
        return reasons;
    }
    osc::FlowNext refused(const std::string &code, const osc::Text &message) override
    {
        m_passwords.close(); // also if the tag could not be read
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
        osc::FlowNext next = m_flow.notStarted(end.error);
        if (next.message.isEmpty())
            next.message = end.error;
        return next;
    }

private:
    osc::FlowNext worded(osc::FlowNext next)
    {
        // Block 0 may be written; not_possible comes before
        if (m_once && m_started && next.kind == osc::FlowNext::Kind::Failed && next.code != "not_possible"
            && (next.hint == osc::FlowNext::Hint::Reset || next.code == "seal_unconfirmed"))
            m_stoppedUid = m_flow.result().card.uid;
        osc::Question &q = next.question;
        if (next.kind == osc::FlowNext::Kind::Ask && m_flow.result().path == ClonePath::Fuid) {
            q.kind = osc::Question::Kind::Warning;
            //: %1 = UID
            q.text = OSC_TR("OsdMode", "A FUID tag takes the UID only once: it keeps UID %1 for good.\n\n"
                                       "Do not swap the tag now.")
                         .arg(m_dump.uid);
            if (!m_flow.replaces().isEmpty())
                q.text = osc::Text("", "%1\n\n%2").arg(m_flow.replaces()).arg(q.text);
            q.acceptText = OSC_TR("OpenSpoolTab", "Write tag");
            q.checkText = OSC_TR("OsdMode", "I know that the tag keeps this UID for good.");
        } else if (next.kind == osc::FlowNext::Kind::Ask && m_flow.result().path == ClonePath::Ufuid) {
            q.kind = osc::Question::Kind::Warning;
            q.acceptText = OSC_TR("OsdMode", "Write and lock");
            q.checkText = OSC_TR("OsdMode", "I know that this tag can never be changed again.");
        } else if (next.kind == osc::FlowNext::Kind::Ask && q.acceptText.isEmpty()) {
            q.acceptText = OSC_TR("OpenSpoolTab", "Write tag");
        } else if (next.kind == osc::FlowNext::Kind::Finished && m_flow.result().ams == Ams::Writable) {
            next.message = {}; // see caution()
        }
        return next;
    }

    osc::bambu::Dump m_dump;
    osc::bambu::CloneFlow::OwnDump m_own;
    OpenPasswords m_passwords;
    osc::bambu::CloneFlow m_flow;
    osc::Sequence m_job;
    bool m_started = false;
    bool m_once;
    std::string m_stoppedUid;
};

} // namespace

std::shared_ptr<Mode> bambuCloneMode(osc::bambu::Dump dump, osc::HmacSha256 hmac,
                                     std::function<osc::ReaderInfo()> reader, Passwords *passwords, bool once,
                                     osc::bambu::CloneFlow::OwnDump own)
{
    return std::make_shared<BambuCloneMode>(std::move(dump), std::move(hmac), std::move(reader), passwords, once,
                                            std::move(own));
}

} // namespace osd

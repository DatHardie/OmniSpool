#include "OsdMode.h"

#include <OscProtocol.h>

#include <utility>

namespace osd {

namespace {

using osc::bambu::Ams;
using osc::tagid::ClonePath;

// Asks more than the app: no keyboard, small screen
class BambuCloneMode : public Mode
{
public:
    BambuCloneMode(osc::bambu::Dump dump, osc::HmacSha256 hmac, std::function<osc::ReaderInfo()> reader)
        : m_dump(std::move(dump)), m_hmac(std::move(hmac)), m_flow({std::move(reader), {}})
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
        m_asking = false;
        m_dump.addDerivedKeys(m_hmac);
        if (!m_flow.start(m_dump, error))
            return false;
        // Reading back needs exactly these keys
        osc::Bytes uid;
        osc::fromHex(m_dump.uid, &uid);
        const std::vector<osc::Bytes> keys = osc::bambu::Dump::deriveKeysA(uid, m_hmac);
        for (size_t s = 0; s < 16; ++s) {
            if (keys.size() == 16 && m_dump.data.compare((s * 4 + 3) * osc::bambu::Dump::BlockSize, 6, keys[s]) == 0)
                continue;
            //: %1 = UID
            *error = OSC_TR("OsdMode", "The keys in dump %1 do not belong to its UID; a clone of it could not be checked.")
                         .arg(m_dump.uid);
            return false;
        }
        return true;
    }
    std::vector<osc::Text> check(const osc::taganalysis::Report &report) override
    {
        osc::Text reason;
        const bool empty = report.content == osc::taganalysis::Content::Empty;
        m_overwrites = !empty && osc::tagid::clonePath(report.identity, &reason) == ClonePath::Gen4Gtu;
        m_filled = !empty;
        m_uid = report.identity.uid;
        return m_flow.check(report);
    }
    osc::FlowNext refused(const std::string &code, const osc::Text &message) override
    {
        return m_flow.refused(code, message);
    }
    // Gen 4 needs no empty tag
    osc::FlowNext cleared() override
    {
        if (!m_overwrites)
            return m_flow.cleared();
        m_asking = true;
        osc::FlowNext next;
        next.kind = osc::FlowNext::Kind::Ask;
        next.question = {"magic-overwrite", osc::Question::Kind::Warning, OSC_TR("OsdMode", "Tag is not empty"),
                         replaces(),
                         OSC_TR("OpenSpoolTab", "Write tag"), {}};
        return next;
    }
    osc::FlowNext answered(bool yes) override
    {
        if (!std::exchange(m_asking, false))
            return worded(m_flow.answered(yes));
        return yes ? m_flow.cleared() : m_flow.refused("declined", OSC_TR("BambuClone", "Cancelled."));
    }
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
    osc::Text replaces() const
    {
        return OSC_TR("OsdMode", "The clone replaces all data and the UID of tag %1.").arg(m_uid);
    }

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
            if (m_filled)
                q.text = osc::Text("", "%1\n\n%2").arg(replaces()).arg(q.text);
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
    osc::HmacSha256 m_hmac;
    osc::bambu::CloneFlow m_flow;
    osc::Sequence m_job;
    std::string m_uid; // of the tag before the clone
    bool m_filled = false, m_overwrites = false, m_asking = false, m_started = false;
};

} // namespace

std::shared_ptr<Mode> bambuCloneMode(osc::bambu::Dump dump, osc::HmacSha256 hmac,
                                     std::function<osc::ReaderInfo()> reader)
{
    return std::make_shared<BambuCloneMode>(std::move(dump), std::move(hmac), std::move(reader));
}

} // namespace osd

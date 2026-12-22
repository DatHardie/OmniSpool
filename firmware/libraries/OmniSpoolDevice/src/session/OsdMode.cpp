#include "OsdMode.h"

#include <algorithm>
#include <cstring>
#include <optional>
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

// This device saves no tag passwords yet
class NoPasswords : public osc::PasswordNames
{
public:
    bool contains(const std::string &) const override { return false; }
    std::string forUid(const std::string &) const override { return {}; }
    void setForUid(const std::string &, const std::string &) override {}
    std::string pendingForUid(const std::string &) const override { return {}; }
    void setPendingForUid(const std::string &, const std::string &) override {}
    void clearUid(const std::string &) override {}
};

// The job tries only the transport key
bool passwordUnknown(const osc::taganalysis::Report &report)
{
    using osc::taganalysis::Sector;
    if (report.family == osc::taganalysis::Family::Ntag)
        return report.ntag.isPasswordProtected();
    return report.family == osc::taganalysis::Family::Classic
           && std::any_of(report.sectors.begin(), report.sectors.end(), [](const Sector &s) {
                  return s.kind == osc::taganalysis::SectorKind::Ndef && s.keyB.key != osc::mfc::transportKey();
              });
}

class OpenSpoolMode : public Mode
{
public:
    OpenSpoolMode(osc::openspool::Data data, osc::TagProtection protection)
        : m_data(std::move(data)), m_protection(protection)
    {
    }

    osc::Text title() const override { return OSC_TR("OsdMode", "Write"); }
    osc::Text subtitle() const override { return gateName(); }
    osc::Text gateName() const override { return osc::Text("", "OpenSpool"); }
    Subject subject() const override
    {
        std::string text = m_data.brand + ' ' + (m_data.material.empty() ? m_data.type : m_data.material);
        if (!m_data.colorName.empty())
            text += " \xC2\xB7 " + m_data.colorName;
        return {std::move(text), m_data.colorHex};
    }
    bool repeats() const override { return true; }

    bool start(osc::Text *error) override
    {
        const std::vector<osc::Text> errors = osc::openspool::validate(m_data);
        if (!errors.empty()) {
            *error = errors.front();
            return false;
        }
        m_message = osc::openspool::toNdefMessage(m_data);
        m_held.reset();
        m_notes = {};
        return m_flow.start({m_message, m_protection, {}, false}, error);
    }
    std::vector<osc::Text> check(const osc::taganalysis::Report &report) override
    {
        m_newCc = report.family == osc::taganalysis::Family::Ntag
                  && osc::ntag::planWrite(report.ntag, m_message).startPage == 3;
        // Always first: the flow remembers the tag
        const std::vector<osc::Text> reasons = m_flow.check(report);
        return reasons.empty() ? openSpoolReasons(report, m_message, m_protection) : reasons;
    }
    osc::FlowNext refused(const std::string &code, const osc::Text &message) override
    {
        return m_flow.refused(code, message);
    }
    osc::FlowNext cleared() override
    {
        const osc::Text cc = OSC_TR("OsdMode", "This tag has no NDEF format yet. Writing gives it one (capability "
                                               "container, one-time programmable); this cannot be undone.");
        osc::FlowNext next = m_flow.cleared();
        osc::Question &q = next.question;
        if (next.kind == osc::FlowNext::Kind::Ask) {
            if (m_newCc)
                q.text = osc::Text("", "%1\n\n%2").arg(q.text).arg(cc);
            q.acceptText = OSC_TR("OsdMode", "Write and lock");
            q.checkText = OSC_TR("OsdMode", "I know that this tag can never be changed again.");
        } else if (m_newCc) {
            m_held = std::move(next);
            next = {};
            next.kind = osc::FlowNext::Kind::Ask;
            q.id = "ntag-cc";
            q.kind = osc::Question::Kind::Warning;
            q.title = OSC_TR("OsdMode", "Format tag");
            q.text = cc;
            q.acceptText = OSC_TR("OpenSpoolTab", "Write tag");
            q.checkText = OSC_TR("OsdMode", "I know that this cannot be undone.");
        }
        return next;
    }
    osc::FlowNext answered(bool yes) override
    {
        if (!m_held)
            return noted(m_flow.answered(yes));
        osc::FlowNext next = std::move(*m_held);
        m_held.reset();
        if (!yes) {
            next = {};
            next.code = "declined";
            next.message = OSC_TR("OpenSpoolWrite", "Cancelled.");
        }
        return next;
    }
    osc::FlowNext reply(const osc::Reply &reply) override { return noted(m_flow.reply(reply)); }
    osc::FlowNext notSent() override { return noted(m_flow.notSent()); }
    osc::FlowNext noAnswer() override { return noted(m_flow.noAnswer()); }
    osc::FlowNext notFetched(const osc::Text &error) override { return noted(m_flow.notFetched(error)); }

    osc::JobNext startJob() override
    {
        const osc::JobNext next = m_job.start(m_flow.request());
        m_started = next.kind != osc::JobNext::Kind::Failed;
        return next;
    }
    osc::JobNext jobReply(const osc::Reply &reply) override { return m_job.reply(reply); }
    osc::JobNext jobNotSent() override { return m_job.notSent(); }
    osc::JobNext jobNoAnswer() override { return m_job.noAnswer(); }
    osc::FlowNext jobEnded(const osc::JobNext &end) override
    {
        return noted(m_started ? m_flow.ended(m_job.outcome()) : m_flow.notStarted(end.error));
    }

private:
    // The result shows all lines of the flow
    osc::FlowNext noted(osc::FlowNext next)
    {
        for (const osc::Text &line : next.log) {
            if (std::strcmp(line.context(), "OpenSpoolWrite") == 0)
                m_notes = m_notes.isEmpty() ? line : osc::Text("", "%1\n%2").arg(m_notes).arg(line);
        }
        if (next.kind == osc::FlowNext::Kind::Finished)
            next.message = m_notes;
        return next;
    }

    osc::openspool::Data m_data;
    osc::TagProtection m_protection;
    osc::Bytes m_message;
    bool m_newCc = false;
    std::optional<osc::FlowNext> m_held; // until the question is answered
    osc::Text m_notes;
    NoPasswords m_names;
    osc::openspool::WriteFlow m_flow{&m_names};
    osc::mfcndef::Job m_job;
    bool m_started = false;
};

} // namespace

std::shared_ptr<Mode> resetMode(std::string expectedUid)
{
    return std::make_shared<ResetMode>(std::move(expectedUid));
}

std::shared_ptr<Mode> openSpoolMode(osc::openspool::Data data, osc::TagProtection protection)
{
    return std::make_shared<OpenSpoolMode>(std::move(data), protection);
}

std::vector<osc::Text> openSpoolReasons(const osc::taganalysis::Report &report, const osc::Bytes &ndefMessage,
                                        osc::TagProtection protection)
{
    std::vector<osc::Text> reasons = osc::writecheck::openSpool(report, ndefMessage, protection);
    if (reasons.empty() && passwordUnknown(report))
        reasons.push_back(OSC_TR("tagreset", "A password protects the tag, and OmniSpool does not know it."));
    return reasons;
}

} // namespace osd

#include "OscTagResetFlow.h"

#include "OscGate.h"
#include "OscStrings.h"
#include "OscWriteCheck.h"

#include <utility>

namespace osc::tagreset {

namespace {

// pattern: string literal with %1 and %2
Text joined(const std::vector<Text> &texts, const char *pattern)
{
    Text out;
    for (const Text &t : texts)
        out = out.isEmpty() ? t : Text("", pattern).arg(out).arg(t);
    return out;
}

} // namespace

JobNext Job::start(const Plan &plan)
{
    m_isClassic = plan.strategy == Strategy::Classic;
    if (!plan.possible()) {
        JobNext next;
        next.error = plan.blockers.empty() ? OSC_TR("TagResetJob", "Nothing to reset.") : plan.blockers.front();
        return next;
    }
    return m_isClassic ? m_classic.start(plan.classic) : m_sequence.start(plan.sequence);
}

JobNext Job::reply(const Reply &reply)
{
    return m_isClassic ? m_classic.reply(reply) : m_sequence.reply(reply);
}

JobNext Job::notSent()
{
    return m_isClassic ? m_classic.notSent() : m_sequence.notSent();
}

JobNext Job::noAnswer()
{
    return m_isClassic ? m_classic.noAnswer() : m_sequence.noAnswer();
}

void Job::wipePasswords()
{
    m_classic.wipeKeys();
    m_sequence.wipeCommands();
}

void Flow::wipePasswords()
{
    m_plan.classic.wipeKeys();
    for (Step &step : m_plan.sequence) {
        for (auto &member : step.command)
            wipe(&member.second.text);
    }
    m_plan = {};
}

Text Flow::mode()
{
    return OSC_TR("TagResetFlow", "Reset");
}

void Flow::start(std::string expectedUid)
{
    *this = Flow(m_names);
    m_expected = std::move(expectedUid);
    m_state = State::Checking;
}

std::vector<Text> Flow::check(const taganalysis::Report &report)
{
    if (m_state != State::Checking && m_state != State::Checked)
        return {}; // not started
    m_state = State::Checking;
    m_code.clear();
    m_message = {};
    m_uid = report.identity.uid;
    m_plan = tagreset::plan(report);
    if (!m_expected.empty() && !equalNoCase(m_uid, m_expected)) {
        m_code = "tag_mismatch";
        //: %1 = UID on the reader, %2 = UID of the tag to reset
        const Text text = OSC_TR("TagResetFlow", "Tag %1 is on the reader instead of tag %2; nothing was reset.");
        m_message = Text(text).arg(m_uid).arg(m_expected);
        return {m_message};
    }
    const std::vector<Text> blockers = writecheck::reset(report);
    if (!blockers.empty()) {
        m_code = "not_possible";
        m_message = OSC_TR("TagResetFlow", "Reset not possible: %1").arg(joined(blockers, "%1 %2"));
        return blockers;
    }
    m_state = State::Checked;
    return {};
}

FlowNext Flow::refused(const std::string &code, const Text &message)
{
    // check() left its own code and text
    return m_code.empty() ? fail(code, message) : fail(m_code, m_message);
}

FlowNext Flow::cleared()
{
    if (m_state != State::Checked)
        return {};
    m_state = State::Asking;
    FlowNext next;
    next.kind = FlowNext::Kind::Ask;
    next.question = question();
    return next;
}

FlowNext Flow::answered(bool yes)
{
    if (m_state != State::Asking)
        return {};
    if (!yes)
        return fail("declined", OSC_TR("TagResetFlow", "Reset cancelled; the tag was not changed."));
    m_state = State::Running;
    FlowNext next;
    next.kind = FlowNext::Kind::Run;
    next.logStarted = {OSC_TR("TagResetFlow", "Resetting tag %1 ...").arg(m_uid), gate::keepTagHint()};
    return next;
}

FlowNext Flow::notStarted(const Text &error)
{
    return fail("busy", error);
}

FlowNext Flow::ended(bool ok, const Text &error)
{
    if (m_state != State::Running)
        return {};
    if (!ok)
        return fail("reset_failed", OSC_TR("TagResetFlow", "Reset of tag %1 stopped: %2 Place the tag again and "
                                                           "repeat the reset to continue.")
                                        .arg(m_uid)
                                        .arg(error));
    // Repairing block 0 leaves the sectors protected
    if (m_names && m_plan.strategy != Strategy::WrongType)
        m_names->clearUid(m_uid);
    m_state = State::Idle;
    FlowNext next;
    next.kind = FlowNext::Kind::Finished;
    next.message = OSC_TR("TagResetFlow", "Tag %1 reset.").arg(m_uid);
    return next;
}

Question Flow::question() const
{
    std::vector<Text> keeps;
    for (const Text &k : m_plan.keeps)
        keeps.push_back(Text("", "- %1").arg(k));
    Question q;
    q.id = m_plan.strongConfirm ? "reset-unrecoverable" : "reset";
    q.kind = Question::Kind::Warning;
    q.title = OSC_TR("TagResetFlow", "Reset tag");
    //: %1 = UID, %2 = what is written, %3 = what stays
    const Text text = OSC_TR("TagResetFlow", "Reset tag %1?\n\n%2\n\nStays:\n%3");
    q.text = Text(text).arg(m_uid).arg(joined(m_plan.steps, "%1\n%2")).arg(joined(keeps, "%1\n%2"));
    q.acceptText = OSC_TR("TagResetFlow", "Reset");
    if (m_plan.strongConfirm)
        q.checkText = OSC_TR("TagResetFlow", "I know what I am doing and want to erase this tag.");
    return q;
}

FlowNext Flow::fail(const std::string &code, const Text &message)
{
    m_state = State::Idle;
    FlowNext next;
    next.code = code;
    next.message = message;
    return next;
}

} // namespace osc::tagreset

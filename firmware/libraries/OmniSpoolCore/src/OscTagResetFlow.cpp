#include "OscTagResetFlow.h"

#include "OscGate.h"
#include "OscProtocol.h"
#include "OscStrings.h"
#include "OscWriteCheck.h"

#include <utility>

namespace osc::tagreset {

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
    JobNext next = m_isClassic ? m_classic.reply(reply) : m_sequence.reply(reply);
    // Steps before may have written
    if (!m_isClassic && !next.code.empty() && m_sequence.failedStep() > 0)
        next.code = SP_ERR_WRITE_FAILED;
    return next;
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

namespace {

NoPasswordNames NoNames;

// No object at start: boards never reset
const opt::Spec *noFields()
{
    static const opt::Spec spec;
    return &spec;
}

} // namespace

Flow::Flow(PasswordNames *names) : m_names(names), m_type5(noFields(), names ? names : &NoNames) {}

void Flow::wipePasswords()
{
    m_type5.wipePasswords();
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

Text Flow::title()
{
    return OSC_TR("TagResetFlow", "Reset tag");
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
    const bool passwordSaved = m_names && !m_names->namesForTag(m_uid).empty();
    m_plan = tagreset::plan(report, passwordSaved);
    if (!m_expected.empty() && !equalNoCase(m_uid, m_expected)) {
        m_code = SP_ERR_TAG_MISMATCH;
        //: %1 = UID on the reader, %2 = UID of the tag to reset
        const Text text = OSC_TR("TagResetFlow", "Tag %1 is on the reader instead of tag %2; nothing was reset.");
        m_message = Text(text).arg(m_uid).arg(m_expected);
        return {m_message};
    }
    const std::vector<Text> blockers = writecheck::reset(report, passwordSaved);
    if (!blockers.empty()) {
        m_code = "not_possible";
        m_message = OSC_TR("TagResetFlow", "Reset not possible: %1").arg(joined(blockers));
        return blockers;
    }
    if (m_plan.strategy == Strategy::Type5) {
        opt::Request erase;
        erase.erase = true;
        Text error;
        m_type5.start(erase, {}, &error);
        m_type5.check(report);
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
        return fail(code::Declined, OSC_TR("TagResetFlow", "Reset cancelled; the tag was not changed."));
    // Its original may lie there now
    return m_plan.classic.isClone ? probe() : run();
}

FlowNext Flow::probe()
{
    m_state = State::Probing;
    FlowNext next;
    next.kind = FlowNext::Kind::Send;
    next.description = OSC_STEP("magicclone", "Check that the same tag is on the reader");
    next.command = gate::block0Probe(m_plan.classic);
    next.quiet = tagErrors(); // shown as the result
    return next;
}

FlowNext Flow::run()
{
    m_state = State::Running;
    const bool type5 = m_plan.strategy == Strategy::Type5;
    FlowNext next;
    next.kind = FlowNext::Kind::Run;
    if (type5)
        next = forwarded(m_type5.cleared());
    next.logStarted = {OSC_STEP("TagResetFlow", "Resetting tag %1 ...").arg(m_uid), gate::keepTagHint(!type5)};
    return next;
}

FlowNext Flow::reply(const Reply &reply)
{
    if (m_state != State::Probing)
        return forwarded(m_type5.reply(reply));
    const gate::Block0 block0 = gate::block0Answer(reply, &m_logins);
    if (block0 == gate::Block0::Again)
        return probe();
    if (block0 == gate::Block0::Writable)
        return run();
    if (block0 == gate::Block0::Fixed)
        return fail(SP_ERR_TAG_MISMATCH, gate::tagChanged());
    return fail(reply.code().empty() ? code::Failed : reply.code(), errorText(reply.message));
}

FlowNext Flow::notSent()
{
    if (m_state == State::Probing)
        return notStarted(notAcceptedText());
    return forwarded(m_type5.notSent());
}

FlowNext Flow::noAnswer()
{
    if (m_state == State::Probing)
        return fail(code::NoAnswer, noAnswerText());
    return forwarded(m_type5.noAnswer());
}

FlowNext Flow::fetched(const Bytes &pwd, const Bytes &pack)
{
    return forwarded(m_type5.fetched(pwd, pack));
}

FlowNext Flow::notFetched(const Text &error)
{
    return forwarded(m_type5.notFetched(error));
}

// Ends worded as for other tags
FlowNext Flow::forwarded(FlowNext next)
{
    using Kind = FlowNext::Kind;
    if (m_state != State::Running)
        return {};
    next.log.clear();
    if (next.kind == Kind::Finished) {
        next = ended(true, {});
        next.log = m_type5.result().warnings;
    } else if (next.kind == Kind::Failed) {
        const bool password = next.code == "password_needed" || next.code == "password";
        if (password) // nothing changed
            next = fail(next.code, OSC_TR("TagResetFlow", "Reset not possible: %1").arg(next.message));
        else if (next.code == SP_ERR_BUSY)
            next = notStarted(notAcceptedText());
        else
            next = ended(false, next.message, next.code);
    }
    return next;
}

FlowNext Flow::notStarted(const Text &error)
{
    return fail(SP_ERR_BUSY, error);
}

FlowNext Flow::ended(bool ok, const Text &error, const std::string &code)
{
    if (m_state != State::Running)
        return {};
    const bool classic = m_plan.strategy == Strategy::Classic;
    // Its job says write_failed once something was sent
    const bool nothing = classic ? !code.empty() && code != SP_ERR_WRITE_FAILED
                                 : code == SP_ERR_BUSY || notSentToTag(code);
    if (!ok && nothing)
        return fail(code, classic && code == SP_ERR_BUSY ? error : gate::nothingWritten(code, error));
    if (!ok)
        return fail("reset_failed", OSC_TR("TagResetFlow", "Reset of tag %1 stopped: %2 Place the tag again and "
                                                           "repeat the reset to continue.")
                                        .arg(m_uid)
                                        .arg(error));
    // Repairing block 0 leaves the sectors protected
    // Type5: forgotten with the passwords on the tag
    if (m_names && m_plan.strategy != Strategy::WrongType && m_plan.strategy != Strategy::Type5)
        m_names->clearUid(m_uid);
    m_state = State::Idle;
    FlowNext next;
    next.kind = FlowNext::Kind::Finished;
    next.message = OSC_TR("TagResetFlow", "Tag reset.");
    return next;
}

Question Flow::question() const
{
    Question q;
    q.id = m_plan.strongConfirm ? "reset-unrecoverable" : "reset";
    q.kind = Question::Kind::Warning;
    q.title = title();
    //: %1 = what is erased
    const Text text = OSC_TR("TagResetFlow", "%1\n\nThe UID stays.");
    q.text = Text(text).arg(joined(m_plan.steps, "%1\n%2"));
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

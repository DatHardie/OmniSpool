#include "OscSequence.h"

#include "OscProtocol.h"
#include "OscStrings.h"

#include <algorithm>
#include <utility>

namespace osc {

JobNext Sequence::start(std::vector<Step> steps)
{
    m_steps = std::move(steps);
    m_failedStep = -1;
    m_index = 0;
    if (m_steps.empty())
        return notSent();
    JobNext next = send();
    next.total = int(m_steps.size());
    return next;
}

JobNext Sequence::send() const
{
    const Step &step = m_steps[size_t(m_index)];
    JobNext next;
    next.kind = JobNext::Kind::Send;
    next.command = step.command;
    next.timeoutMs = step.timeoutMs;
    next.step = step.text;
    return next;
}

JobNext Sequence::reply(const Reply &reply)
{
    if (m_index < 0)
        return {}; // no command is out
    const Step &step = m_steps[size_t(m_index)];
    if (!reply.isOk()) {
        //: %1 = step number, %2 = reader error
        const Text error = OSC_TR("CommandSequence", "Step %1 failed: %2");
        return fail(Text(error).arg(m_index + 1).arg(stringAt(reply.message, SP_KEY_ERROR)), reply.code());
    }
    const std::string uid = stringAt(reply.message, SP_KEY_UID);
    const auto isUid = [&uid](const std::string &allowed) { return upperAscii(allowed) == upperAscii(uid); };
    if (!step.uids.empty() && std::none_of(step.uids.begin(), step.uids.end(), isUid)) {
        //: %1 = UID on the reader, %2 = expected UID
        const Text error = m_index == 0
                               ? OSC_TR("CommandSequence", "Tag %1 is on the reader instead of tag %2; nothing written.")
                               : OSC_TR("CommandSequence", "Tag %1 is on the reader instead of tag %2; stopped.");
        return fail(Text(error).arg(uid).arg(step.uids.front()), SP_ERR_TAG_MISMATCH);
    }
    const std::string data = upperAscii(stringAt(reply.message, SP_KEY_DATA));
    if (!step.expect.empty() && data != step.expect) {
        //: %1 = step number, %2 = expected answer, %3 = received answer
        Text error = OSC_TR("CommandSequence", "Step %1: the tag answered \"%3\" instead of \"%2\".");
        error.arg(m_index + 1).arg(step.expect);
        if (data.empty())
            error.arg(OSC_TR("CommandSequence", "nothing"));
        else
            error.arg(data);
        return fail(error);
    }
    const int total = int(m_steps.size());
    ++m_index;
    JobNext next;
    if (m_index < total) {
        next = send();
    } else {
        m_index = -1;
        next.kind = JobNext::Kind::Finished;
    }
    next.done = m_index < 0 ? total : m_index;
    next.total = total;
    return next;
}

JobNext Sequence::notSent()
{
    return fail(OSC_TR("CommandSequence", "The reader did not accept the command."));
}

JobNext Sequence::noAnswer()
{
    return fail(OSC_TR("CommandSequence", "The reader did not answer."));
}

void Sequence::wipeCommands()
{
    for (Step &step : m_steps) {
        for (auto &member : step.command)
            wipe(&member.second.text);
    }
    m_steps.clear();
}

JobNext Sequence::fail(const Text &error, const std::string &code)
{
    m_failedStep = m_index;
    m_index = -1;
    JobNext next;
    next.error = error;
    next.code = code;
    return next;
}

} // namespace osc

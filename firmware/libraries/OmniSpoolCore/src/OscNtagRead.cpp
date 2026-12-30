#include "OscNtagRead.h"

#include <OmniSpoolProtocol.h>

#if OSC_FEATURE_TAG_REPORT

namespace osc::ntag {

FlowNext ReadFlow::start()
{
    m_identity = tagid::Identity();
    m_tag = TagInfo();
    return send(State::Select, {{SP_KEY_CMD, jsonString(SP_CMD_SELECT)}});
}

FlowNext ReadFlow::reply(const Reply &reply)
{
    if (m_state == State::Idle)
        return {}; // no command is out
    if (m_state == State::Read && reply.code() == SP_ERR_WRONG_TAG && m_identity.ntagModel().empty())
        return otherTag();
    if (reply.isError())
        return fail(reply.code(), shownError(reply.message), true);
    if (m_state == State::Read) {
        m_tag = fromReply(reply);
        if (!m_tag.isValid())
            return fail("unexpected_reply", unexpectedReply(), false);
        m_state = State::Idle;
        FlowNext next;
        next.kind = FlowNext::Kind::Finished;
        return next;
    }
    m_identity = tagid::fromReply(tagid::selectReply(reply));
    if (m_identity.isNfcV())
        return otherTag();
    if (m_identity.uid.empty())
        return fail("unexpected_reply", unexpectedReply(), false);
    return send(State::Read, {{SP_KEY_CMD, jsonString(SP_CMD_NTAG_READ)}, {SP_KEY_UID, jsonString(m_identity.uid)}});
}

FlowNext ReadFlow::notSent()
{
    return m_state == State::Idle ? FlowNext() : fail(SP_ERR_BUSY, {}, true);
}

FlowNext ReadFlow::noAnswer()
{
    return m_state == State::Idle ? FlowNext() : fail(code::NoAnswer, noAnswerText(), true);
}

FlowNext ReadFlow::send(State state, JsonObject command)
{
    m_state = state;
    FlowNext next;
    next.kind = FlowNext::Kind::Send;
    next.description = OSC_TR("NtagRead", "NTAG details");
    next.command = std::move(command);
    if (m_identity.ntagModel().empty())
        next.quiet = {SP_ERR_WRONG_TAG};
    return next;
}

FlowNext ReadFlow::otherTag()
{
    //: %1 = what the tag is
    const Text text = OSC_TR("NtagRead", "This is no NTAG213/215/216 tag: %1");
    return fail(SP_ERR_WRONG_TAG, Text(text).arg(tagid::describe(m_identity)), false);
}

FlowNext ReadFlow::fail(const std::string &code, const Text &error, bool shown)
{
    m_state = State::Idle;
    FlowNext next;
    next.code = code.empty() ? code::Failed : code;
    next.message = error;
    next.readerError = shown;
    return next;
}

} // namespace osc::ntag

#endif // OSC_FEATURE_TAG_REPORT

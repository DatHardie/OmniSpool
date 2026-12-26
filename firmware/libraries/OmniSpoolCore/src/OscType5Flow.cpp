#include "OscType5Flow.h"

#if OSC_FEATURE_BLOCK_WRITE

#include "OscProtocol.h"
#include "OscType5.h"
#include "OscWriteCheck.h"

#include <utility>

namespace osc::type5 {

using Kind = FlowNext::Kind;

namespace {

// "01 23 AB"
std::string spacedHex(const Bytes &bytes)
{
    std::string text = toHex(bytes);
    for (std::size_t i = text.size(); i > 2; i -= 2)
        text.insert(i - 2, 1, ' ');
    return text;
}

} // namespace

void WriteFlow::start(int block, Bytes data)
{
    *this = WriteFlow();
    m_block = block;
    m_data = std::move(data);
    m_state = State::Checking;
}

std::vector<Text> WriteFlow::check(const taganalysis::Report &report)
{
    const std::vector<Text> reasons = writecheck::type5BlockOpen(report, m_block, m_data);
    if (m_state != State::Checking && m_state != State::Checked)
        return reasons; // not started
    m_state = State::Checking;
    if (reasons.empty()) {
        m_checked = report.identity;
        m_found = report.type5.blocks[static_cast<std::size_t>(m_block)].data;
        m_state = State::Checked;
    }
    return reasons;
}

FlowNext WriteFlow::refused(const std::string &code, const Text &message)
{
    FlowNext out = end(Kind::Failed, code, message);
    out.log.clear(); // the gate told it
    return out;
}

FlowNext WriteFlow::cleared()
{
    if (m_state != State::Checked)
        return {};
    m_identity = m_checked;
    m_before = m_found;
    m_state = State::Asking;
    //: %1 = block, %2 = UID, %3 = old bytes, %4 = new bytes
    const Text text = OSC_TR("Type5Write", "Write block %1 of tag %2?\n\nNow: %3\nNew: %4");
    FlowNext out;
    out.kind = Kind::Ask;
    out.question = {"block-write", Question::Kind::Warning, OSC_TR("Type5Write", "Write block"),
                    Text(text).arg(m_block).arg(m_identity.uid).arg(spacedHex(m_before)).arg(spacedHex(m_data)),
                    OSC_TR("Type5Write", "Write"), {}};
    return out;
}

FlowNext WriteFlow::answered(bool yes)
{
    if (m_state != State::Asking)
        return {};
    if (!yes)
        return end(Kind::Failed, "declined", OSC_TR("Type5Write", "Cancelled; nothing written."));
    return send(State::Write, OSC_TR("Type5Write", "Write NFC-V block"),
                Bytes(1, static_cast<char>(WriteSingle)) + static_cast<char>(m_block) + m_data);
}

FlowNext WriteFlow::send(State state, const Text &description, const Bytes &data)
{
    m_state = state;
    FlowNext out;
    out.kind = Kind::Send;
    out.description = description;
    out.command = request(m_identity.uid, data, false);
    return out;
}

FlowNext WriteFlow::notSent()
{
    if (m_state != State::Write && m_state != State::Verify)
        return {};
    // The sender told why
    return end(Kind::Failed, m_state == State::Write ? "busy" : "verify_failed", {});
}

FlowNext WriteFlow::reply(const Reply &reply)
{
    return m_state == State::Write    ? onWritten(reply, true)
           : m_state == State::Verify ? onReadBack(reply, true)
                                      : FlowNext();
}

FlowNext WriteFlow::noAnswer()
{
    return m_state == State::Write    ? onWritten({}, false)
           : m_state == State::Verify ? onReadBack({}, false)
                                      : FlowNext();
}

FlowNext WriteFlow::onWritten(const Reply &reply, bool answer)
{
    if (answer && reply.isOk())
        return send(State::Verify, OSC_TR("Type5Write", "Read NFC-V block"), readRequest(m_block, 1, false, false));
    const std::string code = reply.code();
    // Nothing was sent to the tag
    if (notSentToTag(code))
        return end(Kind::Failed, code, errorText(reply.message));
    //: %1 = block, %2 = error code of the tag, hex
    const Text refused = OSC_TR("Type5Write", "The tag refused to write block %1 (error %2).");
    const Text failed = OSC_TR("Type5Write", "Writing block %1 failed; it may be damaged, write it again.");
    return end(Kind::Failed, "write_failed",
               code == SP_ERR_TAG_ERROR ? Text(refused).arg(m_block).arg(stringAt(reply.message, SP_KEY_TAGCODE))
                                        : Text(failed).arg(m_block));
}

FlowNext WriteFlow::onReadBack(const Reply &reply, bool answer)
{
    if (!answer || !reply.isOk())
        return end(Kind::Failed, "verify_failed",
                   OSC_TR("Type5Write", "Block %1 was written but could not be read back.").arg(m_block));
    const Bytes back = looseHex(stringAt(reply.message, SP_KEY_DATA));
    //: %1 = block, %2 = bytes on the tag
    const Text other = OSC_TR("Type5Write", "Block %1 reads back as %2, not as written.");
    if (back != m_data)
        return end(Kind::Failed, "verify_failed", Text(other).arg(m_block).arg(spacedHex(back)));
    //: %1 = block, %2 = UID, %3 = bytes
    const Text written = OSC_TR("Type5Write", "Block %1 of tag %2 written and read back: %3.");
    return end(Kind::Finished, {}, Text(written).arg(m_block).arg(m_identity.uid).arg(spacedHex(m_data)));
}

FlowNext WriteFlow::end(Kind kind, const std::string &code, const Text &message)
{
    m_state = State::Idle;
    FlowNext out;
    out.kind = kind;
    out.code = code;
    out.message = message;
    if (!message.isEmpty())
        out.log.push_back(message);
    return out;
}

} // namespace osc::type5

#endif // OSC_FEATURE_BLOCK_WRITE

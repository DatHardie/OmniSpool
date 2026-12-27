#include "OscSequence.h"

#include "OscProtocol.h"
#include "OscStrings.h"
#include "OscType5.h"

#include <algorithm>
#include <utility>

namespace osc {

JobNext Sequence::start(std::vector<Step> steps)
{
    m_steps = std::move(steps);
    m_failedStep = -1;
    m_index = 0;
    m_reached = 0;
    m_repeats = 0;
    m_returns = 0;
    m_resume = -1;
    m_waiting = m_looking = m_shortened = false;
    m_logins.restart();
    m_ntag.restart();
    m_rewritten = -1;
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
    // May be repeated, else fail() tells it
    next.quiet = {SP_ERR_READ_FAILED, SP_ERR_WRITE_FAILED, SP_ERR_AUTH_FAILED,
                  SP_ERR_TAG_LOST,    SP_ERR_VERIFY_FAILED, SP_ERR_NO_TAG};
    return next;
}

// Where the frames begin: after ReadBlock0, else "select"
int Sequence::opened() const
{
    if (m_steps.empty() || stringAt(m_steps.front().command, SP_KEY_CMD) != SP_CMD_SELECT)
        return -1;
    for (size_t i = 1; i < m_steps.size(); ++i) {
        if (stringAt(m_steps[i].command, SP_KEY_DATA) == ReadBlock0)
            return int(i);
    }
    return 0;
}

// A saving tag disturbs its own answer
// It slipped: wait for it, open it again
JobNext Sequence::again(bool lost)
{
    constexpr int MaxRepeats = 2; // it may still save at the first
    constexpr int MaxReturns = 5;
    const int back = m_steps[size_t(m_index)].back, opens = opened();
    if (back < 0)
        return {};
    const bool returns = opens >= 0 && (lost || m_index == 0 || m_repeats == MaxRepeats);
    if (returns ? m_returns == MaxReturns : m_repeats == MaxRepeats)
        return {};
    if (returns) {
        ++m_returns;
        m_repeats = 0;
        if (m_index > opens)
            m_resume = m_index - back;
        m_index = 0;
    } else {
        ++m_repeats;
        m_index -= back;
    }
    JobNext next = send();
    m_waiting = returns;
    if (returns)
        jsonInsert(&next.command, SP_KEY_TIMEOUT, jsonNumber(type5::SlipMs));
    next.done = m_reached;
    next.total = int(m_steps.size());
    return next;
}

namespace {

mfc::Write writeOf(const JsonObject &command)
{
    return {intAt(command, SP_KEY_BLOCK, -1), looseHex(stringAt(command, SP_KEY_DATA))};
}

void setWrite(JsonObject *command, const mfc::Write &write)
{
    jsonInsert(command, SP_KEY_BLOCK, jsonNumber(write.block));
    jsonInsert(command, SP_KEY_DATA, jsonString(toHex(write.data)));
}

} // namespace

JobNext Sequence::writeAgain(const Reply &reply)
{
    JsonObject &command = m_steps[size_t(m_index)].command;
    mfc::Write write = writeOf(command);
    const int block = intAt(reply.message, SP_KEY_BLOCK, -1);
    if (stringAt(command, SP_KEY_CMD) != SP_CMD_MFC_WRITE || write.block < 0 || block < 0)
        return {};
    const int sector = mfc::sectorOf(block);
    const bool failed = maybeWritten(reply.code());
    // Some tags take block 0 only once
    if (write.block == 0 && reply.code() == SP_ERR_TAG_LOST)
        return lookUid(reply);
    if (write.block == 0)
        return !failed && m_logins.refused() ? send() : JobNext();
    const int from = std::max(write.block, mfc::firstBlock(sector));
    if (failed || from > write.block)
        m_logins.restart();
    const bool login = !failed && m_logins.refused();
    if ((!failed && !login && m_rewritten != sector) || !mfc::startAt(&write, from) || write.data.empty())
        return {};
    setWrite(&command, write);
    if (reply.code() == SP_ERR_TAG_LOST) // or it is gone
        jsonInsert(&command, SP_KEY_TIMEOUT, jsonNumber(type5::SlipMs));
    m_shortened = true;
    if (login)
        return send();
    if (m_rewritten != sector) {
        m_rewritten = sector;
        m_refusal = reply;
        return send();
    }
    const int trailer = mfc::trailerBlock(sector);
    const bool reached = (failed && block == trailer) || intAt(m_refusal.message, SP_KEY_BLOCK, -1) == trailer;
    if (!reached || !mfc::startAt(&write, trailer))
        return {}; // its keys stay
    m_logins.restart();
    m_dataOpen = failed && block != trailer;
    return look(Look::TrailerA);
}

JobNext Sequence::look(Look what)
{
    const JsonObject &command = m_steps[size_t(m_index)].command;
    mfc::Write write = writeOf(command);
    const int first = write.block, trailer = mfc::trailerBlock(m_rewritten);
    mfc::startAt(&write, trailer);
    m_looking = true;
    m_look = what;
    const bool keyB = what == Look::TrailerB;
    JobNext next = send();
    next.command = {{SP_KEY_CMD, jsonString(SP_CMD_MFC_READ)},
                    {SP_KEY_BLOCK, jsonNumber(what == Look::Data ? first : trailer)},
                    {SP_KEY_COUNT, jsonNumber(what == Look::Data ? trailer - first : 1)},
                    {SP_KEY_KEY, jsonString(toHex(write.data.substr(keyB ? 10 : 0, 6)))},
                    {SP_KEY_UID, jsonString(stringAt(command, SP_KEY_UID))}};
    if (keyB)
        jsonInsert(&next.command, SP_KEY_KEYB, jsonBool(true));
    return next;
}

JobNext Sequence::lookUid(const Reply &reply)
{
    constexpr int MaxLooks = 5;
    if (m_returns == MaxLooks)
        return {};
    ++m_returns;
    m_refusal = reply;
    m_looking = m_waiting = true;
    m_look = Look::Uid;
    JobNext next = send();
    next.command = {{SP_KEY_CMD, jsonString(SP_CMD_SELECT)}, {SP_KEY_TIMEOUT, jsonNumber(type5::SlipMs)}};
    return next;
}

JobNext Sequence::onUid(const Reply &reply)
{
    m_waiting = false;
    const JsonObject &command = m_steps[size_t(m_index)].command;
    const std::string uid = stringAt(reply.message, SP_KEY_UID), old = stringAt(command, SP_KEY_UID);
    const std::string fresh = stringAt(command, SP_KEY_DATA).substr(0, 8);
    if (reply.isOk() && !equalNoCase(old, fresh)) {
        if (equalNoCase(uid, fresh))
            return nextStep();
        if (equalNoCase(uid, old))
            return send();
    }
    return fail(shownError(m_refusal.message), m_refusal.code());
}

JobNext Sequence::onLook(const Reply &reply)
{
    if (m_look == Look::Uid)
        return onUid(reply);
    if ((reply.code() == SP_ERR_AUTH_FAILED || reply.code() == SP_ERR_READ_FAILED) && m_logins.refused())
        return look(m_look);
    JsonObject &command = m_steps[size_t(m_index)].command;
    mfc::Write write = writeOf(command);
    const Bytes data = write.data.substr(0, size_t(mfc::trailerBlock(m_rewritten) - write.block) * 16);
    mfc::startAt(&write, mfc::trailerBlock(m_rewritten));
    const Bytes read = looseHex(stringAt(reply.message, SP_KEY_DATA));
    mfc::Conditions c;
    // A hidden key B shows by its login
    const bool hidden = mfc::decodeAccess(write.data.substr(6, 3), &c) && !mfc::keyBReadable(c[3]);
    const bool isData = m_look == Look::Data;
    if (!reply.isOk() || (isData && read != data)
        || (!isData && (read.size() != 16 || read.compare(6, 4, write.data, 6, 4) != 0
                        || (!hidden && read.compare(10, 6, write.data, 10, 6) != 0))))
        return fail(shownError(m_refusal.message), m_refusal.code());
    m_logins.restart();
    if (hidden && m_look == Look::TrailerA)
        return look(Look::TrailerB);
    if (m_dataOpen && !isData)
        return look(Look::Data);
    mfc::startAt(&write, write.block + 1);
    if (write.data.empty())
        return nextStep();
    setWrite(&command, write);
    return send();
}

Text Sequence::otherTag(const Step &step, const std::string &uid) const
{
    const auto isUid = [&uid](const std::string &allowed) { return equalNoCase(allowed, uid); };
    // The new UID only after block 0
    const bool isOld = m_resume < 0 && m_index <= opened();
    if (step.uids.empty() || std::any_of(step.uids.begin(), isOld ? step.uids.begin() + 1 : step.uids.end(), isUid))
        return {};
    //: %1 = UID on the reader, %2 = expected UID
    Text error = m_reached == 0
                     ? OSC_TR("CommandSequence", "Tag %1 is on the reader instead of tag %2; nothing written.")
                     : OSC_TR("CommandSequence", "Tag %1 is on the reader instead of tag %2; stopped.");
    return std::move(error).arg(uid).arg(step.uids.front());
}

JobNext Sequence::reply(const Reply &reply)
{
    if (m_index < 0)
        return {}; // no command is out
    if (std::exchange(m_looking, false))
        return onLook(reply);
    const Step &step = m_steps[size_t(m_index)];
    const bool waited = std::exchange(m_waiting, false);
    if (!reply.isOk()) {
        const std::string code = reply.code();
        const bool lost = code == SP_ERR_NO_TAG || code == SP_ERR_TAG_LOST;
        // "select" has waited for it already
        if ((lost || code == SP_ERR_READ_FAILED) && !(code == SP_ERR_NO_TAG && (waited || (m_index == 0 && opened() >= 0)))) {
            const JobNext next = again(lost);
            if (next.kind == JobNext::Kind::Send)
                return next;
        }
        if (maybeWritten(code) || code == SP_ERR_AUTH_FAILED) {
            const JobNext next = writeAgain(reply);
            if (next.kind == JobNext::Kind::Send)
                return next;
        }
        if (m_ntag.wants(reply, step.limited, &m_steps[size_t(m_index)].command))
            return send();
        const Reply &counting = m_ntag.counting(reply);
        return fail(shownError(counting.message), counting.code());
    }
    const std::string data = upperAscii(stringAt(reply.message, SP_KEY_DATA));
    std::string uid = stringAt(reply.message, SP_KEY_UID);
    if (!step.uids.empty() && stringAt(step.command, SP_KEY_DATA) == ReadBlock0) {
        if (data.size() != 36) { // 16 bytes and CRC_A
            const JobNext next = again(false);
            return next.kind == JobNext::Kind::Send
                       ? next
                       : fail(OSC_TR("CommandSequence", "The tag gave an unexpected answer."));
        }
        uid = data.substr(0, step.uids.front().size());
    }
    if (const Text other = otherTag(step, uid); !other.isEmpty())
        return fail(other, SP_ERR_TAG_MISMATCH);
    if (!step.expect.empty() && data != step.expect) {
        const JobNext next = again(false);
        if (next.kind == JobNext::Kind::Send)
            return next;
        return fail(OSC_TR("CommandSequence", "The tag gave an unexpected answer."));
    }
    return nextStep();
}

JobNext Sequence::nextStep()
{
    m_rewritten = -1;
    m_shortened = false;
    m_logins.restart();
    m_ntag.restart();
    const int total = int(m_steps.size());
    if (m_resume >= 0 && m_index == opened())
        m_index = std::exchange(m_resume, -1);
    else if (++m_index > m_reached) {
        m_reached = m_index;
        m_repeats = 0;
        m_returns = 0;
    }
    JobNext next;
    if (m_index < total) {
        next = send();
    } else {
        m_index = -1;
        next.kind = JobNext::Kind::Finished;
    }
    next.done = m_index < 0 ? total : m_reached;
    next.total = total;
    return next;
}

JobNext Sequence::notSent()
{
    return fail(notAcceptedText());
}

JobNext Sequence::noAnswer()
{
    return fail(noAnswerText());
}

void Sequence::wipeCommands()
{
    for (Step &step : m_steps)
        wipe(&step.command);
    m_steps.clear();
    m_ntag.wipe();
}

JobNext Sequence::fail(const Text &error, const std::string &code)
{
    m_failedStep = std::max(m_index, m_reached);
    m_index = -1;
    JobNext next;
    next.error = error;
    // The first try may have written
    next.code = m_rewritten >= 0 ? SP_ERR_WRITE_FAILED : code;
    m_rewritten = -1;
    m_shortened = false;
    return next;
}

} // namespace osc

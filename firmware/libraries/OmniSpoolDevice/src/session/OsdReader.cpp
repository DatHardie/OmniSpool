#include "OsdReader.h"

#include <OscProtocol.h>

#include <algorithm>
#include <climits>

namespace osd {

namespace {
// Like the app: the PC may use it
constexpr int AnswerMs = 120000;
} // namespace

bool Reader::start(const osc::JsonObject &command, int tagWaitMs, long long nowMs, osc::Text *error)
{
    using Plan = osc::Splitter::Plan;
    abandon();
    m_tagWaitMs = tagWaitMs;
    switch (m_splitter.plan(command, m_info, tagWaitMs, error)) {
    case Plan::Refused:
        return false;
    case Plan::Split: {
        const osc::Splitter::Next next = m_splitter.first(nowMs);
        if (!next.send)
            return false;
        m_done = next.done;
        m_total = next.total;
        send(next.command, nowMs);
        return true;
    }
    case Plan::Whole:
        break;
    }
    send(command, nowMs);
    if (int(m_line.size()) <= m_info.maxLine)
        return true;
    *error = OSC_TR("ReaderConnection", "The command is too long for this reader (%1 of %2 characters).")
                 .arg(m_line.size())
                 .arg(m_info.maxLine);
    abandon();
    return false;
}

void Reader::send(osc::JsonObject command, long long nowMs)
{
    if (m_tagWaitMs > 0 && osc::stringAt(command, SP_KEY_CMD) == SP_CMD_SELECT
        && osc::jsonValue(command, SP_KEY_TIMEOUT).kind == osc::JsonValue::Kind::Missing)
        osc::jsonInsert(&command, SP_KEY_TIMEOUT, osc::jsonNumber(m_tagWaitMs));
    m_lastId = m_lastId == INT_MAX ? 1 : m_lastId + 1;
    m_id = m_lastId;
    osc::jsonInsert(&command, SP_KEY_ID, osc::jsonNumber(m_id));
    m_line = osc::compactJson(command);
    m_deadline = nowMs + AnswerMs + std::max(0, m_tagWaitMs);
}

std::string Reader::takeLine()
{
    std::string line;
    line.swap(m_line);
    return line;
}

std::optional<osc::Reply> Reader::received(const Incoming &message, long long nowMs)
{
    if (m_id == 0 || message.id != m_id
        || (message.kind != Incoming::Kind::Reply && message.kind != Incoming::Kind::Identity))
        return {};
    if (!m_splitter.isActive()) {
        m_id = 0;
        return message.reply;
    }
    const osc::Splitter::Next next = m_splitter.reply(message.reply, {}, nowMs);
    if (next.keep)
        m_kept = message.reply;
    m_done = next.done;
    m_total = next.total;
    if (next.send) {
        send(next.command, nowMs);
        return {};
    }
    osc::Reply whole = merged(next.answer, message.reply);
    abandon();
    return whole;
}

osc::Reply Reader::merged(const osc::Splitter::Answer &answer, const osc::Reply &current) const
{
    using From = osc::Splitter::Answer::From;
    osc::Reply out = answer.from == From::Kept ? m_kept : answer.from == From::Current ? current : osc::Reply();
    for (const auto &[key, value] : answer.set)
        osc::jsonInsert(&out.message, key, value);
    if (!answer.error.isEmpty())
        osc::jsonInsert(&out.message, SP_KEY_ERROR, osc::jsonString(m_render(answer.error)));
    if (answer.blocks)
        out.blocks = *answer.blocks;
    for (const std::string &key : answer.removed)
        out.message.erase(std::remove_if(out.message.begin(), out.message.end(),
                                         [&key](const auto &member) { return member.first == key; }),
                          out.message.end());
    return out;
}

bool Reader::timedOut(long long nowMs)
{
    if (m_id == 0 || nowMs < m_deadline)
        return false;
    abandon();
    return true;
}

void Reader::abandon()
{
    m_splitter.reset();
    m_kept = {};
    m_line.clear();
    m_id = 0;
    m_done = 0;
    m_total = 0;
}

} // namespace osd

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
        m_repeat.sent(next.command, m_info.maxLine);
        send(next.command, nowMs);
        return true;
    }
    case Plan::Whole:
        break;
    }
    m_repeat.sent(m_splitter.command(), m_info.maxLine);
    send(m_splitter.command(), nowMs);
    *error = osc::Splitter::tooLong(m_line.size(), m_info.maxLine);
    if (error->isEmpty())
        return true;
    abandon();
    return false;
}

void Reader::send(osc::JsonObject command, long long nowMs)
{
    m_lastId = m_lastId == INT_MAX ? 1 : m_lastId + 1;
    m_id = m_lastId;
    osc::jsonInsert(&command, SP_KEY_ID, osc::jsonNumber(m_id));
    m_line = m_sent = osc::compactJson(command);
    // "raw" waits for the answer, not a tag
    const bool searches = osc::stringAt(command, SP_KEY_CMD) != SP_CMD_RAW;
    const int searchMs = searches ? osc::intAt(command, SP_KEY_TIMEOUT, osc::Splitter::TagWaitMs) : 0;
    m_searchEnd = searchMs > SearchMs ? nowMs + searchMs : 0;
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
    // Only one part of the wait is over
    if (nowMs < m_searchEnd && message.reply.code() == SP_ERR_NO_TAG) {
        m_line = m_sent;
        return {};
    }
    if (m_repeat.wants(message.reply)) {
        send(m_repeat.command(), nowMs);
        return {};
    }
    const osc::Reply reply = m_repeat.counting(message.reply);
    if (!m_splitter.isActive()) {
        m_id = 0;
        m_repeat.wipe();
        return reply;
    }
    osc::Splitter::Next next = m_splitter.reply(reply, {}, nowMs);
    m_done = next.done;
    m_total = next.total;
    if (next.send) {
        m_repeat.sent(next.command, m_info.maxLine);
        send(next.command, nowMs);
        return {};
    }
    if (!next.error.isEmpty())
        osc::jsonInsert(&next.reply.message, SP_KEY_ERROR, osc::jsonString(m_render(next.error)));
    abandon();
    return std::move(next.reply);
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
    m_repeat.wipe();
    m_line.clear();
    m_sent.clear();
    m_id = 0;
    m_done = 0;
    m_total = 0;
}

} // namespace osd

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
    osc::Splitter::Next next = m_splitter.reply(message.reply, {}, nowMs);
    m_done = next.done;
    m_total = next.total;
    if (next.send) {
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
    m_line.clear();
    m_id = 0;
    m_done = 0;
    m_total = 0;
}

} // namespace osd

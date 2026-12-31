#include "OscBar.h"

#include <algorithm>

namespace osc {

void Bar::stage(int done, int total)
{
    if (total <= 0 || (done == m_stage.done && total == m_stage.total))
        return;
    m_stage = {done, total};
    m_step = m_command = {};
    m_part = 0;
    show();
}

void Bar::step(int done, int total, int part)
{
    m_command = {};
    m_part = part;
    if (total > 0)
        m_step = {done, total};
    show();
}

void Bar::command(int done, int total)
{
    if (total <= 0 || done < 0 || done > total)
        return;
    m_command = {done, total};
    show();
}

void Bar::show()
{
    const bool counts = m_command.total > 0 && (m_step.total == 0 || m_part > 0);
    if (!counts && m_step.total == 0 && m_stage.total == 0)
        return;
    Count now = counts ? m_command : Count{0, 1};
    if (m_step.total > 0)
        now = {m_step.done * now.total + m_part * now.done, m_step.total * now.total};
    if (m_stage.total > 0)
        now = {m_stage.done * now.total + now.done, m_stage.total * now.total};
    now.done = std::min(now.done, now.total);
    // Repeated or added steps: the bar waits
    if (m_shown.total == 0
        || static_cast<long long>(now.done) * m_shown.total > static_cast<long long>(m_shown.done) * now.total)
        m_shown = now;
}

} // namespace osc

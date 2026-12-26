#include "OsdUpdate.h"

#include "OsdArbiter.h"

#include <utility>

namespace osd {

void Update::to(UpdateView::State state)
{
    m_view.state = state;
    m_waits = false;
    ++m_revision;
}

void Update::fail(const osc::Text &message)
{
    m_view.message = message;
    to(UpdateView::State::Failed);
}

void Update::look(bool online)
{
    if (runs())
        return;
    m_view = {};
    if (!online)
        return fail(osc::onlineText(osc::Online::NotConnected));
    to(UpdateView::State::Looking);
    m_waits = m_port.busy();
    if (!m_waits)
        m_port.look(source());
}

void Update::install()
{
    if (m_view.state != UpdateView::State::Found)
        return;
    if (!m_claimed && !m_port.claim())
        return fail(pcUsesReader());
    m_claimed = true;
    m_view.loaded = 0;
    to(UpdateView::State::Loading);
    m_port.install(source(), m_offer);
}

void Update::cancel()
{
    const bool asked = m_view.state == UpdateView::State::Looking || m_view.state == UpdateView::State::Loading;
    if (m_view.state == UpdateView::State::Idle || m_view.state == UpdateView::State::Done
        || m_view.state == UpdateView::State::FromPc || (asked && !m_port.abandon()))
        return;
    m_view = {};
    to(UpdateView::State::Idle);
}

void Update::fromPc(std::uint32_t done, std::uint32_t all)
{
    if (all == 0) {
        if (m_view.state == UpdateView::State::FromPc)
            fail(OSC_TR("OsdUpdate", "The update from the PC was broken off. The firmware did not change."));
        return;
    }
    if (m_view.state != UpdateView::State::FromPc) {
        cancel();
        m_view = {};
        to(UpdateView::State::FromPc);
    }
    m_view.loaded = done;
    m_view.size = all;
}

void Update::tick(long long nowMs)
{
    if (m_claimed && !runs() && !m_port.busy()) {
        m_port.release();
        m_claimed = false;
    }
    if (m_waits) {
        if (m_port.busy())
            return;
        m_waits = false;
        m_port.look(source());
    }
    if (m_view.state == UpdateView::State::Done) {
        if (m_doneMs < 0)
            m_doneMs = nowMs;
        else if (nowMs - m_doneMs >= RestartMs)
            m_port.restart();
        return;
    }
    if (m_view.state == UpdateView::State::Loading) {
        std::uint32_t all = 0;
        m_view.loaded = m_port.loaded(&all);
        if (all)
            m_view.size = all;
    }
    UpdatePort::Reply reply;
    if ((m_view.state != UpdateView::State::Looking && m_view.state != UpdateView::State::Loading) || !m_port.next(&reply))
        return;
    if (!reply.error.isEmpty())
        return fail(reply.error);
    const osc::Text error = osc::release::answerError(m_view.state == UpdateView::State::Loading, reply.status, reply.network);
    if (!error.isEmpty())
        return fail(error);
    if (m_view.state == UpdateView::State::Loading)
        return to(UpdateView::State::Done);
    m_offer = reply.offer;
    m_view.version = m_offer.version;
    m_view.size = m_offer.size;
    to(UpdateView::State::Found);
}

} // namespace osd

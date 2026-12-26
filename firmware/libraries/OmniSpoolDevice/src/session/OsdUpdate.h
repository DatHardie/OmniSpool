#ifndef OSD_UPDATE_H
#define OSD_UPDATE_H

#include <OmniSpoolCore.h>

#include <cstdint>
#include <functional>
#include <string>

namespace osd {

// How the last update went
enum class FirmwareNote : std::uint8_t { None, Checking, Worked, WentBack };

// By the port; calls never wait
// A download given up still runs
inline osc::Text downloadStillEnds()
{
    return OSC_TR("OsdUpdate", "The last download still ends. Try again in a moment.");
}

struct UpdatePort
{
    struct Reply
    {
        int status = 0;    // HTTP, 0: no answer
        osc::release::Offer offer; // of look()
        osc::Text error;   // empty: fine
        osc::Text network; // why there is no answer
    };
    std::function<void(const std::string &address)> look;
    // Into the other slot; it starts next once all is there
    std::function<void(const std::string &address, const osc::release::Offer &offer)> install;
    std::function<bool(Reply *)> next; // of the last call
    std::function<std::uint32_t(std::uint32_t *all)> loaded; // bytes of install()
    std::function<bool()> abandon; // no reply to the last call; false: too late, it is installed
    std::function<void()> restart;
    // The reader: flash writes disturb it, a restart cuts it off
    std::function<bool()> claim; // false: the PC uses it
    std::function<void()> release;
    std::function<bool()> busy; // one given up still ends
};

struct UpdateView
{
    enum class State { Idle, Looking, Found, Loading, FromPc, Done, Failed };
    State state = State::Idle;
    int version = 0; // on offer, 0: not told
    std::uint32_t size = 0, loaded = 0;
    osc::Text message; // of Failed
};

// Firmware of the latest release, only when asked for
// No input, output or clock of its own
class Update
{
public:
    static constexpr long long RestartMs = 2000; // the screen says so

    // Address of another file: only for tests
    Update(UpdatePort port, std::string board, std::string address = {})
        : m_port(std::move(port)), m_board(std::move(board)), m_address(std::move(address))
    {
    }
    Update(const Update &) = delete;
    Update &operator=(const Update &) = delete;

    const UpdateView &view() const { return m_view; }
    unsigned revision() const { return m_revision; } // not for loaded

    void look(bool online);
    void install(); // the one found
    void cancel(); // also forgets a result
    void tick(long long nowMs);
    // The PC sends one; all 0: it does not (any more)
    void fromPc(std::uint32_t done, std::uint32_t all);

private:
    void to(UpdateView::State state);
    void fail(const osc::Text &message);
    bool runs() const
    {
        return m_view.state == UpdateView::State::Loading || m_view.state == UpdateView::State::FromPc
            || m_view.state == UpdateView::State::Done;
    }

    std::string source() const { return m_address.empty() ? osc::release::latest(m_board) : m_address; }

    UpdatePort m_port;
    std::string m_board, m_address;
    UpdateView m_view;
    osc::release::Offer m_offer;
    unsigned m_revision = 0;
    long long m_doneMs = -1;
    bool m_claimed = false;
};

} // namespace osd

#endif // OSD_UPDATE_H

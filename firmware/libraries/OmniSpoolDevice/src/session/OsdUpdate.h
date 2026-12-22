#ifndef OSD_UPDATE_H
#define OSD_UPDATE_H

#include <OmniSpoolCore.h>

#include <cstdint>
#include <functional>
#include <string>

namespace osd {

// By the port; calls never wait
struct UpdatePort
{
    struct Reply
    {
        int status = 0;    // HTTP, 0: no answer
        osc::Bytes body;   // of get()
        osc::Text error;   // empty: fine
        osc::Text network; // why there is no answer
    };
    std::function<void(const std::string &url)> get; // small files
    // Into the other slot; it starts next once size and hash fit
    std::function<void(const std::string &url, std::uint32_t size, const osc::Bytes &sha256, int version)> install;
    std::function<bool(Reply *)> next; // of the last call
    std::function<std::uint32_t()> loaded; // bytes of install()
    std::function<bool()> abandon; // no reply to the last call; false: too late, it is installed
    // Ed25519 with the key of the firmware
    std::function<bool(const osc::Bytes &signature, const osc::Bytes &text)> isGenuine;
    std::function<void()> restart;
    // The reader: flash writes disturb it, a restart cuts it off
    std::function<bool()> claim; // false: the PC uses it
    std::function<void()> release;
    std::function<bool()> busy; // one given up still ends
    std::uint32_t room = 0; // bytes of a slot
};

struct UpdateView
{
    enum class State { Idle, Looking, Current, Found, Loading, Done, Failed };
    State state = State::Idle;
    int version = 0; // on offer
    std::uint32_t size = 0, loaded = 0;
    osc::Text message; // of Failed
};

// Newer firmware from the releases on GitHub, only when asked for
// No input, output or clock of its own
class Update
{
public:
    static constexpr const char *Releases = "https://github.com/DatHardie/OmniSpool/releases/latest/download/";
    static constexpr long long RestartMs = 2000; // the screen says so

    struct Offer
    {
        int version = 0;
        std::uint32_t size = 0;
        osc::Bytes sha256;
    };

    Update(UpdatePort port, osc::JsonParser parse, std::string board, int version, std::string base = Releases)
        : m_port(std::move(port)), m_parse(std::move(parse)), m_board(std::move(board)), m_version(version),
          m_base(std::move(base))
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

    // Two lines: JSON, its signature in Base64
    bool read(const osc::Bytes &file, Offer *offer, osc::Text *error) const;
    // GitHub sends downloads on to another host
    static bool mayFollow(const std::string &base, const std::string &url);

private:
    void to(UpdateView::State state);
    void fail(const osc::Text &message);
    bool runs() const { return m_view.state == UpdateView::State::Loading || m_view.state == UpdateView::State::Done; }
    std::string file(const char *suffix) const { return m_base + "OmniSpool-" + m_board + suffix; }

    UpdatePort m_port;
    osc::JsonParser m_parse;
    std::string m_board;
    int m_version;
    std::string m_base;
    UpdateView m_view;
    Offer m_offer;
    unsigned m_revision = 0;
    long long m_doneMs = -1;
    bool m_claimed = false;
};

} // namespace osd

#endif // OSD_UPDATE_H

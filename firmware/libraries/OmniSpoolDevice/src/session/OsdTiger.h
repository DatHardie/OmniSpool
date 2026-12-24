#ifndef OSD_TIGER_H
#define OSD_TIGER_H

#include "OsdDumps.h"

#include <OmniSpoolCore.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>

namespace osd {

// Finish of a plain color
inline constexpr std::uint8_t BasicAspect = 104;
inline constexpr std::uint16_t GenericBrand = 65535;

// TigerTag products on the microSD card, names also built in
class TigerData
{
public:
    static constexpr const char *Dir = "/OmniSpool/tigertag"; // data/tigertag

    // Held while many small blocks are taken; may be empty
    using Memory = std::function<std::shared_ptr<void>()>;

    // builtIn: lines of an index without brand files
    TigerData(Storage storage, const char *builtIn, Memory memory = {});

    Storage::State state() const { return m_storage.state(); }
    // Each time anew: the card may be another one
    void load();
    bool hasProducts() const { return !m_card.files.empty(); }
    const osc::tigerdb::Tables &card() const { return m_card; }
    // The newer ones
    const osc::tigerdb::Tables &names() const;
    // false: not on the card
    bool find(std::uint16_t brand, std::uint32_t id, osc::tigerdb::Product *product) const;
    // Every product of the brand; take: false: enough
    bool each(std::uint16_t brand, const std::function<bool(const osc::tigerdb::Product &)> &take) const;

private:
    Storage m_storage;
    Memory m_memory;
    osc::tigerdb::Tables m_builtIn, m_card;
};

struct TigerReply
{
    bool changed = false;
    osc::Text error; // empty: all of it is there
};

// Where the database comes from
struct TigerSource
{
    osc::JsonParser parse;
    // One file; empty: complete. status: of HTTP
    std::function<osc::Text(const std::string &url, const std::function<bool(const char *, std::size_t)> &take, int *status)>
        get;
    std::function<bool()> stop; // the user gave up
    std::function<void(std::size_t done, std::size_t all)> loaded; // bytes
};
// Loads what changed; blocks for minutes
// current: index of the card, may be empty
TigerReply loadTiger(const Storage &storage, const osc::tigerdb::Tables &current, const TigerSource &source);

// By the port; calls never wait
struct TigerPort
{
    std::function<void(const osc::tigerdb::Tables &current)> start;
    std::function<bool(TigerReply *)> next; // of the last start
    std::function<std::size_t(std::size_t *all)> loaded;
    std::function<void()> abandon; // no reply to the last start
    std::function<bool()> busy;    // one given up still ends
};

struct TigerView
{
    enum class State { Idle, Loading, Done, Failed };
    State state = State::Idle;
    std::size_t loaded = 0, size = 0; // size 0: not known yet
    bool changed = false; // Done: else it was up to date
    osc::Text message;    // of Failed
};

// Updates the products on the card, only when asked for
class TigerUpdate
{
public:
    TigerUpdate(TigerPort port, TigerData *data) : m_port(std::move(port)), m_data(data) {}
    TigerUpdate(const TigerUpdate &) = delete;
    TigerUpdate &operator=(const TigerUpdate &) = delete;

    const TigerView &view() const { return m_view; }
    unsigned revision() const { return m_revision; } // not for loaded

    void start(bool online);
    void cancel(); // also forgets a result
    void tick();
    bool busy() const { return m_port.busy(); } // also one given up

private:
    void to(TigerView::State state);
    void fail(const osc::Text &message);

    TigerPort m_port;
    TigerData *m_data;
    TigerView m_view;
    unsigned m_revision = 0;
    bool m_ending = false; // one given up
};

} // namespace osd

#endif // OSD_TIGER_H

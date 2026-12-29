#ifndef OSD_DATABASES_H
#define OSD_DATABASES_H

#include "OsdDumps.h"
#include "OsdLists.h"
#include "OsdTiger.h"

#include <OmniSpoolCore.h>

#include <array>
#include <atomic>
#include <cstddef>
#include <functional>
#include <iterator>
#include <string>
#include <vector>

namespace osd {

using DataKind = osc::database::Kind;
// One per kind, in the order of Kinds
template <typename T>
using PerKind = std::array<T, std::size(osc::database::Kinds)>;

// One writer at a time, any task
class DataClaim
{
public:
    bool take() { return !m_taken.exchange(true); } // false: another one has it
    void free() { m_taken = false; }
    bool isTaken() const { return m_taken; }

private:
    std::atomic<bool> m_taken{false};
};

struct DataProgress
{
    DataKind kind = DataKind::OpenSpool;
    std::size_t done = 0, total = 0; // bytes; total 0: not known yet
};

// ---- From the internet

using DataJob = std::vector<DataKind>; // one after another

struct DataReply
{
    struct Failed
    {
        std::vector<DataKind> kinds; // empty: all
        osc::Text error;
    };
    bool changed = false;
    std::vector<Failed> failed; // each error once
};

struct DataSource
{
    using Next = osc::database::Loader::Next;
    using Take = std::function<bool(const char *, std::size_t)>;
    // One file; empty: complete. status: of HTTP
    // got: bytes before they are unpacked
    std::function<osc::Text(const Next &file, const Take &take, const std::function<void(std::size_t)> &got, int *status)>
        get;
    // The next ones, to load meanwhile
    std::function<void(const std::vector<Next> &files)> soon; // may be empty
    Originals::Reader::NewUnpacker unpacker;
    std::function<osc::Bytes(std::size_t)> random;
    std::function<bool()> stop; // the user gave up
    std::function<void()> rest; // before each step without a download
    std::function<void(const DataProgress &)> loaded;
};
// Loads what is newer; blocks for minutes
DataReply loadData(const Storage &storage, const DataJob &job, const DataSource &source);

// ---- From the PC, see DataInbox

struct DataFromPc
{
    bool runs = false;
    unsigned begun = 0, saved = 0; // files since the start
    DataProgress progress;         // of the file now
};

// By the port; calls never wait
struct DataPort
{
    std::function<void(DataJob job)> start;
    std::function<bool(DataReply *)> next; // of the last start
    std::function<DataProgress()> progress;
    std::function<void()> abandon; // no reply to the last start
    std::function<bool()> busy;    // one still writes to the card
    std::function<DataFromPc()> fromPc;
};

struct DataView
{
    enum class State { Idle, Loading, FromPc, Done, Failed };
    State state = State::Idle;
    DataProgress progress;
    osc::Text left;       // empty: not known yet
    bool changed = false; // Done: else all was up to date
    std::vector<DataReply::Failed> failed;
};

std::string builtInDate(DataKind kind); // empty: none

// Tag type data on the card
class Databases
{
public:
    static constexpr long long PauseMs = 2000; // between files from the PC

    struct Entry
    {
        std::string date; // empty: none
        bool builtIn = false;
        bool isComplete = true;
    };

    Databases(DataPort port, Storage storage, Lists *lists, TigerData *tiger)
        : m_port(std::move(port)), m_storage(std::move(storage)), m_lists(lists), m_tiger(tiger)
    {
    }
    Databases(const Databases &) = delete;
    Databases &operator=(const Databases &) = delete;

    const DataView &view() const { return m_view; }
    unsigned revision() const { return m_revision; } // not for progress

    void look(); // the card may be another one
    void setDamaged(DataKind kind); // its contents, seen in use
    const Entry &entry(DataKind kind) const { return m_entries[static_cast<std::size_t>(kind)]; }
    // Not usable, for any task
    bool isDamaged(DataKind kind) const { return m_unusable[static_cast<std::size_t>(kind)]; }

    void start(std::vector<DataKind> kinds, bool online);
    void cancel(); // also forgets a result
    void tick(long long nowMs);
    bool busy() const { return m_port.busy(); } // also one given up

private:
    void to(DataView::State state);
    void fail(const osc::Text &message);
    void reload();
    void takeFromPc(long long nowMs);

    DataPort m_port;
    Storage m_storage;
    Lists *m_lists;
    TigerData *m_tiger;
    PerKind<Entry> m_entries;
    PerKind<bool> m_damaged{}; // until something changes
    PerKind<std::atomic<bool>> m_unusable{};
    DataView m_view;
    osc::database::TimeLeft m_left;
    unsigned m_revision = 0;
    unsigned m_begun = 0, m_saved = 0; // files of the PC seen
    long long m_pcMs = 0;              // the last one ran
    bool m_ending = false;             // one given up
};

} // namespace osd

#endif // OSD_DATABASES_H

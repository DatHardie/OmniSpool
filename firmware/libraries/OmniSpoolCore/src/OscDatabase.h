#ifndef OSC_DATABASE_H
#define OSC_DATABASE_H

#include "OscJson.h"
#include "OscSha256.h"
#include "OscText.h"
#include "OscTigerDbUpdate.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

// Filament data by tag type
namespace osc::database {

enum class Kind { OpenSpool, OpenPrintTag, TigerTag, Bambu };
inline constexpr Kind Kinds[] = {Kind::OpenSpool, Kind::OpenPrintTag, Kind::TigerTag, Kind::Bambu};

const char *name(Kind kind);  // for commands, never changes
const char *title(Kind kind); // the tag type
bool kindFrom(std::string_view name, Kind *out);

// Same names in data/, user folder and card
const char *fileName(Kind kind); // TigerTag: its index
// What the PC may send to the card
bool isDataFile(std::string_view path);
inline constexpr std::size_t MaxFile = 64 * 1024 * 1024; // packed or not
// Date in the first HeadBytes; empty: none
inline constexpr std::size_t HeadBytes = 512;
std::string dateFrom(Kind kind, std::string_view head);

// Branch "data": index.json and one file each
// Files are zlib streams (RFC 1950)
inline constexpr char SourceUrl[] = "https://raw.githubusercontent.com/DatHardie/OmniSpool/data/";

// Loads a newer file; not for TigerTag
class Update
{
public:
    using Store = tigerdb::Update::Store;
    using Next = tigerdb::Update::Next; // bytes, done, total: packed

    // have: date of the old file, maybe empty
    Update(Kind kind, JsonParser parse, Store store, std::string have);

    Next start();
    // Next piece, unpacked; false: stop, fetched()
    bool data(const char *data, std::size_t size);
    Next fetched();

    // Once finished
    bool changed() const { return m_changed; }
    const std::string &date() const { return m_date; }

private:
    enum class State { Idle, Index, File };

    Next fail(const char *code);

    Kind m_kind;
    JsonParser m_parse;
    Store m_store;
    std::string m_have, m_date;
    State m_state = State::Idle;
    std::string m_text; // the index
    std::string m_sha256;
    std::size_t m_expected = 0, m_size = 0;
    Sha256 m_hash;
    bool m_tooLong = false, m_saveFailed = false, m_changed = false;
};

// How long a running transfer still takes
class TimeLeft
{
public:
    void start(std::int64_t nowMs);
    void update(std::size_t done, std::size_t total, std::int64_t nowMs);
    int seconds() const { return m_seconds; } // -1: not known yet
    Text text() const;                        // empty: not known yet

private:
    std::int64_t m_start = 0;
    int m_seconds = -1;
};

} // namespace osc::database

#endif // OSC_DATABASE_H

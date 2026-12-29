#ifndef OSC_DATABASE_H
#define OSC_DATABASE_H

#include "OscDataLoader.h"
#include "OscDataProjects.h"
#include "OscInflate.h"
#include "OscJson.h"
#include "OscSha256.h"
#include "OscText.h"
#include "OscTigerDbUpdate.h"
#include "OscTigerPack.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

// Filament data by tag type
namespace osc::database {

enum class Kind { OpenSpool, OpenPrintTag, TigerTag, Bambu };
inline constexpr Kind Kinds[] = {Kind::OpenSpool, Kind::OpenPrintTag, Kind::TigerTag, Kind::Bambu};

const char *name(Kind kind);  // for commands, never changes
const char *title(Kind kind); // the tag type
bool kindFrom(std::string_view name, Kind *out);

// Same names in data/ and user folder
const char *fileName(Kind kind); // TigerTag: its index
// What the PC sends to the card: OscOriginals.h
bool isDataFile(std::string_view path);
inline constexpr std::size_t MaxFile = 64 * 1024 * 1024; // packed or not
// Date in the first HeadBytes; empty: none
inline constexpr std::size_t HeadBytes = 512;
std::string dateFrom(Kind kind, std::string_view head);

#if OSC_DATA_PROJECTS
// Files of the original projects, unchanged
// have: date of a built-in list, maybe empty
// id: 16 random bytes, for a new file
std::unique_ptr<Loader> makeOriginalsLoader(Kind kind, Loader::Store store, std::unique_ptr<Unpacker> unpacker,
                                            std::string have, Bytes id);
#endif

#if OSC_DATA_BRANCH
// The app's own: branch "data", original projects
enum class Origin { Branch, Projects };
inline constexpr Origin BuiltOrigin = OSC_DATA_FROM_ORIGIN ? Origin::Projects : Origin::Branch;

// have: date of the old data, maybe empty
// tiger: old index for Kind::TigerTag, maybe empty
// Names in store: fileName(), TigerTag's without folder
std::unique_ptr<Loader> makeLoader(Kind kind, JsonParser parse, Loader::Store store, std::string have,
                                   tigerdb::Tables tiger, Origin origin = BuiltOrigin);

// Branch "data": index.json and one file each
// Files are zlib streams (RFC 1950)
inline constexpr char SourceUrl[] = "https://raw.githubusercontent.com/DatHardie/OmniSpool/data/";

// Loads a newer file of the branch
class Update : public Loader
{
public:
    // have: date of the old file, maybe empty
    Update(Kind kind, JsonParser parse, Store store, std::string have);

    Next start() override;
    bool data(const char *data, std::size_t size) override;
    Next fetched() override;

    // Once finished
    bool changed() const override { return m_changed; }
    const std::string &date() const override { return m_date; }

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
    std::unique_ptr<tigerdb::PackReader> m_files; // of TigerTag
    bool m_tooLong = false, m_saveFailed = false, m_changed = false;
};
#endif // OSC_DATA_BRANCH

Text statusText(int status); // of HTTP, part of a sentence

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

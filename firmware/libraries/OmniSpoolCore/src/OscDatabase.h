#ifndef OSC_DATABASE_H
#define OSC_DATABASE_H

#include "OscBytes.h"
#include "OscDataLoader.h"
#include "OscInflate.h"
#include "OscText.h"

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

// What the PC sends to the card: OscOriginals.h
bool isDataFile(std::string_view path);
inline constexpr std::size_t MaxFile = 64 * 1024 * 1024; // packed or not

// Files of the original projects, unchanged
// have: date of a built-in list, maybe empty
// id: 16 random bytes, for a new file
// commit: only this one, ignores have
std::unique_ptr<Loader> makeOriginalsLoader(Kind kind, Loader::Store store, std::unique_ptr<Unpacker> unpacker,
                                            std::string have, Bytes id, std::string commit = {});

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

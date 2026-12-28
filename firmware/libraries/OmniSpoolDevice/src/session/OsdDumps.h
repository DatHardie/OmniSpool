#ifndef OSD_DUMPS_H
#define OSD_DUMPS_H

#include <OmniSpoolCore.h>

#include "OsdDumpIndex.h"

#include <functional>
#include <string>
#include <vector>

namespace osd {

// Files on the microSD card, by the port
struct Storage
{
    enum class State { Ready, NoCard, NoFileSystem };
    enum class Read { Ok, Missing, Failed }; // too large: Failed
    enum class Written { Ok, Full, Failed };
    std::function<State()> state; // mounts the card if needed
    std::function<Read(const std::string &path, osc::Bytes *content)> read;
    // Makes the folder, checks; leaves no partial file
    // replace false: fails if the file exists
    std::function<Written(const std::string &path, const osc::Bytes &content, bool replace)> write;
    // Of any size; take returns false: enough read
    std::function<Read(const std::string &path, const std::function<bool(const char *, std::size_t)> &take)> pieces;
    // From a position; content shorter: the end
    std::function<Read(const std::string &path, std::size_t at, std::size_t size, osc::Bytes *content)> part;
    // File names in a folder, the last ones
    std::function<Read(const std::string &dir, std::size_t max, std::vector<std::string> *names)> list;
    std::function<bool(const std::string &path)> remove;
    // In pieces; commit() checks and replaces the old
    // After a failure only begin() goes on
    std::function<Written(const std::string &path)> begin;
    std::function<Written(const char *data, std::size_t size)> add;
    std::function<Written()> commit;
    std::function<void()> drop; // gives up the file begun
    // The old file, if power failed during commit()
    std::function<bool(const std::string &path)> recover;
};

// Files of data/ on the card
inline std::string dataPath(const std::string &name)
{
    return "/OmniSpool/" + name;
}
// Reads; after a power loss the old file
template <typename Read>
Storage::Read recovering(const Storage &storage, const std::string &path, Read read)
{
    const Storage::Read result = read();
    const bool again = result == Storage::Read::Missing && storage.recover && storage.recover(path);
    return again ? read() : result;
}
// Date of the file; empty: none
std::string dataDate(const Storage &storage, osc::database::Kind kind);

// Why the card cannot be used; Ready: empty
inline osc::Text cardError(Storage::State state)
{
    switch (state) {
    case Storage::State::Ready:
        break;
    case Storage::State::NoCard:
        return OSC_TR("OsdMode", "No microSD card found. Insert a card formatted with FAT32.");
    case Storage::State::NoFileSystem:
        return OSC_TR("OsdMode", "The microSD card cannot be read. This device needs FAT32; cards over 32 GB "
                                 "come with exFAT.");
    }
    return {};
}

// Bambu Lab dumps: the collection and own scans
class Dumps
{
public:
    using Parser = std::function<osc::bambu::Dump(const osc::Bytes &json)>;

    using Found = osc::bambu::Found;

    static constexpr const char *ScanDir = "/OmniSpool/bambu_scans";
    static constexpr std::size_t MaxScans = 1000; // listed

    Dumps(Storage storage, Parser parse);

    Storage::State state() const { return m_storage.state(); }
    // Collection first, then own scans
    Found find(const std::string &uid, osc::bambu::Dump *dump) const;
    // Only own scans: the collection takes long
    Found findScan(const std::string &uid, osc::bambu::Dump *dump) const;
    static std::string scanPath(const std::string &uid);
    // replace: only after Found::Broken
    Storage::Written save(const osc::bambu::Dump &dump, bool replace) const;
    // Of the collection; Failed: not readable, or damaged
    Storage::Read readIndex(DumpIndex *index) const;
    // UIDs by file name, reverse folder order
    Storage::Read scans(std::vector<std::string> *uids) const;

private:
    Storage m_storage;
    Parser m_parse;
};

} // namespace osd

#endif // OSD_DUMPS_H

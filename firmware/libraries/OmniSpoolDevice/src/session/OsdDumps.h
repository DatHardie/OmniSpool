#ifndef OSD_DUMPS_H
#define OSD_DUMPS_H

#include <OmniSpoolCore.h>

#include "OsdDumpIndex.h"

#include <functional>
#include <initializer_list>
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
    // File names in a folder, the last ones
    std::function<Read(const std::string &dir, std::size_t max, std::vector<std::string> *names)> list;
    std::function<bool(const std::string &path)> remove;
    // One file in pieces; commit() checks and replaces the old one
    // After a failure only begin() goes on
    std::function<Written(const std::string &path)> begin;
    std::function<Written(const char *data, std::size_t size)> add;
    std::function<Written()> commit;
    std::function<void()> drop; // gives up the file begun
    // The old file, if power was lost while commit() replaced it
    std::function<bool(const std::string &path)> recover;
};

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

// Bambu Lab dumps in files of the app
class Dumps
{
public:
    using Parser = std::function<osc::bambu::Dump(const osc::Bytes &json)>;

    using Found = osc::bambu::Found;

    static constexpr const char *CollectionDir = "/OmniSpool/bambu_dumps"; // data/bambu_dumps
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
    // Failed: not readable, or no such index
    Storage::Read readIndex(DumpIndex *index) const;
    // UIDs by file name, last saved first
    Storage::Read scans(std::vector<std::string> *uids) const;

private:
    Found findIn(std::initializer_list<const char *> dirs, const std::string &uid, osc::bambu::Dump *dump) const;

    Storage m_storage;
    Parser m_parse;
};

} // namespace osd

#endif // OSD_DUMPS_H

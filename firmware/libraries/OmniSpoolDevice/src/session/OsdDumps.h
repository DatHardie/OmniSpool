#ifndef OSD_DUMPS_H
#define OSD_DUMPS_H

#include <OmniSpoolCore.h>

#include <functional>
#include <string>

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
};

// Bambu Lab dumps in files of the app
class Dumps
{
public:
    using Parser = std::function<osc::bambu::Dump(const osc::Bytes &json)>;

    // Broken: half a scan, may be replaced
    // Kept: not readable now, or of another tag
    enum class Found { None, Dump, Broken, Kept };

    static constexpr const char *CollectionDir = "/OmniSpool/bambu_dumps"; // data/bambu_dumps
    static constexpr const char *ScanDir = "/OmniSpool/bambu_scans";

    Dumps(Storage storage, Parser parse);

    Storage::State state() const { return m_storage.state(); }
    // Collection first, then own scans
    Found find(const std::string &uid, osc::bambu::Dump *dump) const;
    static std::string scanPath(const std::string &uid);
    // replace: only after Found::Broken
    Storage::Written save(const osc::bambu::Dump &dump, bool replace) const;
    // As BambuDumpStore::saveScan
    static std::string text(const osc::bambu::Dump &dump);

private:
    Storage m_storage;
    Parser m_parse;
};

} // namespace osd

#endif // OSD_DUMPS_H

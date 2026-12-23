#include "OsdDumps.h"

#include <OscStrings.h>

#include <algorithm>
#include <utility>

namespace osd {

namespace {

std::string pathOf(const char *dir, const std::string &uid)
{
    return std::string(dir) + '/' + uid + ".json";
}

} // namespace

osc::Text cardError(Storage::State state)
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

Dumps::Dumps(Storage storage, Parser parse) : m_storage(std::move(storage)), m_parse(std::move(parse))
{
}

Dumps::Found Dumps::find(const std::string &uid, osc::bambu::Dump *dump) const
{
    return findIn({CollectionDir, ScanDir}, uid, dump);
}

Dumps::Found Dumps::findScan(const std::string &uid, osc::bambu::Dump *dump) const
{
    return findIn({ScanDir}, uid, dump);
}

Dumps::Found Dumps::findIn(std::initializer_list<const char *> dirs, const std::string &uid,
                           osc::bambu::Dump *dump) const
{
    if (!osc::bambu::isFileName(uid))
        return Found::None;
    if (m_storage.state() != Storage::State::Ready)
        return Found::Kept;
    Found found = Found::None;
    for (const char *dir : dirs) {
        osc::Bytes content;
        const Storage::Read read = m_storage.read(pathOf(dir, uid), &content);
        if (read == Storage::Read::Missing)
            continue;
        const osc::bambu::Dump here = read == Storage::Read::Ok ? m_parse(content) : osc::bambu::Dump();
        const Found one = osc::bambu::judge(uid, read == Storage::Read::Ok, here, dir == ScanDir);
        if (one == Found::Dump) {
            *dump = here;
            return one;
        }
        found = std::max(found, one);
    }
    return found;
}

std::string Dumps::scanPath(const std::string &uid)
{
    return pathOf(ScanDir, uid);
}

Storage::Written Dumps::save(const osc::bambu::Dump &dump, bool replace) const
{
    if (!dump.isValid() || !osc::bambu::isFileName(dump.uid) || m_storage.state() != Storage::State::Ready)
        return Storage::Written::Failed;
    return m_storage.write(scanPath(dump.uid), dump.toJson(), replace);
}

Storage::Read Dumps::readIndex(DumpIndex *index) const
{
    index->clear();
    if (m_storage.state() != Storage::State::Ready)
        return Storage::Read::Failed;
    const Storage::Read read =
        m_storage.pieces(std::string(CollectionDir) + "/index.json",
                         [index](const char *data, std::size_t size) { return index->feed(data, size); });
    if (read == Storage::Read::Ok && index->isRead())
        return read;
    index->clear();
    return read == Storage::Read::Missing ? read : Storage::Read::Failed;
}

Storage::Read Dumps::scans(std::vector<std::string> *uids) const
{
    uids->clear();
    if (m_storage.state() != Storage::State::Ready)
        return Storage::Read::Failed;
    std::vector<std::string> names;
    const Storage::Read read = m_storage.list(ScanDir, MaxScans, &names);
    if (read != Storage::Read::Ok)
        return read;
    for (auto name = names.rbegin(); name != names.rend(); ++name) {
        // Only 4-byte UIDs can be cloned
        const std::string uid = name->substr(0, 8);
        if (name->size() == 13 && osc::equalNoCase(name->substr(8), ".json")
            && uid.find_first_not_of("0123456789ABCDEFabcdef") == std::string::npos)
            uids->push_back(uid);
    }
    return read;
}

} // namespace osd

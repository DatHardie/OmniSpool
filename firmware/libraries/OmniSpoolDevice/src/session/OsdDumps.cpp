#include "OsdDumps.h"

#include <algorithm>
#include <utility>

namespace osd {

namespace {

// UID as file name: no path
bool isFileName(const std::string &uid)
{
    return !uid.empty() && uid.size() <= 20 && std::all_of(uid.begin(), uid.end(), [](char c) {
        return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
    });
}

// FAT names have no case
bool sameUid(const std::string &a, const std::string &b)
{
    const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? c + 32 : +c; };
    return std::equal(a.begin(), a.end(), b.begin(), b.end(),
                      [lower](char x, char y) { return lower(x) == lower(y); });
}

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
    if (!isFileName(uid))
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
        if (here.isValid() && sameUid(here.uid, uid)) {
            *dump = here;
            return Found::Dump;
        }
        if (read == Storage::Read::Failed || here.isValid())
            found = Found::Kept;
        else if (dir == ScanDir && found == Found::None)
            found = Found::Broken;
    }
    return found;
}

std::string Dumps::scanPath(const std::string &uid)
{
    return pathOf(ScanDir, uid);
}

Storage::Written Dumps::save(const osc::bambu::Dump &dump, bool replace) const
{
    if (!dump.isValid() || !isFileName(dump.uid) || m_storage.state() != Storage::State::Ready)
        return Storage::Written::Failed;
    return m_storage.write(scanPath(dump.uid), text(dump), replace);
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
        if (name->size() == 13 && sameUid(name->substr(8), ".json")
            && uid.find_first_not_of("0123456789ABCDEFabcdef") == std::string::npos)
            uids->push_back(uid);
    }
    return read;
}

std::string Dumps::text(const osc::bambu::Dump &dump)
{
    std::string out = "{\"blocks\":[";
    for (int block = 0; block < osc::bambu::Dump::BlockCount; ++block)
        out += (block ? ",\"" : "\"") + dump.blockHex(block) + '"';
    return out + "],\"uid\":\"" + dump.uid + "\"}";
}

} // namespace osd

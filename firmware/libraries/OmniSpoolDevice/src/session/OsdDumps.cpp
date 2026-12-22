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

Dumps::Dumps(Storage storage, Parser parse) : m_storage(std::move(storage)), m_parse(std::move(parse))
{
}

Dumps::Found Dumps::find(const std::string &uid, osc::bambu::Dump *dump) const
{
    if (!isFileName(uid))
        return Found::None;
    if (m_storage.state() != Storage::State::Ready)
        return Found::Kept;
    Found found = Found::None;
    for (const char *dir : {CollectionDir, ScanDir}) {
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

std::string Dumps::text(const osc::bambu::Dump &dump)
{
    std::string out = "{\"blocks\":[";
    for (int block = 0; block < osc::bambu::Dump::BlockCount; ++block)
        out += (block ? ",\"" : "\"") + dump.blockHex(block) + '"';
    return out + "],\"uid\":\"" + dump.uid + "\"}";
}

} // namespace osd

#include "OsdDumps.h"

#include <OscStrings.h>

#include <algorithm>
#include <utility>

namespace osd {

namespace {

std::string collection()
{
    return dataPath(osc::database::fileName(osc::database::Kind::Bambu));
}

Storage::Read readStart(const Storage &storage, const std::string &path, std::size_t size, osc::Bytes *start)
{
    return recovering(storage, path, [&] { return storage.part(path, 0, size, start); });
}

// Failed: damaged, too
Storage::Read readHead(const Storage &storage, osc::bambu::PackHead *head)
{
    osc::Bytes start, end;
    const Storage::Read read = readStart(storage, collection(), osc::bambu::PackHead::Size, &start);
    if (read != Storage::Read::Ok)
        return read;
    // Cut short: the last dump is missing
    const bool whole = osc::bambu::parsePackHead(start, head)
        && storage.part(collection(), head->dumpAt(head->count) - 1, 1, &end) == Storage::Read::Ok && end.size() == 1;
    return whole ? Storage::Read::Ok : Storage::Read::Failed;
}

} // namespace

std::string dataDate(const Storage &storage, osc::database::Kind kind)
{
    if (storage.state() != Storage::State::Ready)
        return {};
    osc::Bytes start;
    osc::bambu::PackHead pack;
    if (kind == osc::database::Kind::Bambu && readHead(storage, &pack) != Storage::Read::Ok)
        return {};
    if (readStart(storage, dataPath(osc::database::fileName(kind)), osc::database::HeadBytes, &start) != Storage::Read::Ok)
        return {};
    return osc::database::dateFrom(kind, start);
}

Dumps::Dumps(Storage storage, Parser parse) : m_storage(std::move(storage)), m_parse(std::move(parse))
{
}

Dumps::Found Dumps::find(const std::string &uid, osc::bambu::Dump *dump) const
{
    if (!osc::bambu::isFileName(uid))
        return Found::None;
    if (m_storage.state() != Storage::State::Ready)
        return Found::Kept;
    osc::bambu::PackHead head;
    // Damaged: it hides no scan
    Found found = Found::None;
    if (readHead(m_storage, &head) == Storage::Read::Ok)
        found = osc::bambu::findInPack(
            head,
            [this](std::size_t at, std::size_t size, osc::Bytes *out) {
                return m_storage.part(collection(), at, size, out) == Storage::Read::Ok;
            },
            uid, dump);
    return found == Found::Dump ? found : std::max(found, findScan(uid, dump));
}

Dumps::Found Dumps::findScan(const std::string &uid, osc::bambu::Dump *dump) const
{
    if (!osc::bambu::isFileName(uid))
        return Found::None;
    if (m_storage.state() != Storage::State::Ready)
        return Found::Kept;
    osc::Bytes content;
    const Storage::Read read = m_storage.read(scanPath(uid), &content);
    if (read == Storage::Read::Missing)
        return Found::None;
    osc::bambu::Dump here = read == Storage::Read::Ok ? m_parse(content) : osc::bambu::Dump();
    const Found found = osc::bambu::judge(uid, read == Storage::Read::Ok, here, true);
    if (found == Found::Dump)
        *dump = std::move(here);
    return found;
}

std::string Dumps::scanPath(const std::string &uid)
{
    return std::string(ScanDir) + '/' + uid + ".json";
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
    osc::bambu::PackHead head;
    const Storage::Read read = readHead(m_storage, &head);
    if (read != Storage::Read::Ok)
        return read;
    constexpr std::size_t PieceBytes = 16 * 1024;
    osc::Bytes piece;
    for (std::size_t at = 0; at < head.indexSize; at += piece.size()) {
        const std::size_t size = std::min(PieceBytes, head.indexSize - at);
        if (m_storage.part(collection(), osc::bambu::PackHead::indexAt() + at, size, &piece) != Storage::Read::Ok
            || piece.size() != size || !index->feed(piece.data(), size))
            break;
    }
    if (index->isRead())
        return Storage::Read::Ok;
    index->clear();
    return Storage::Read::Failed;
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
        const std::string uid = name->substr(0, 8);
        if (name->size() == 13 && osc::equalNoCase(name->substr(8), ".json")
            && osc::bambu::isCloneUid(uid))
            uids->push_back(uid);
    }
    return read;
}

} // namespace osd

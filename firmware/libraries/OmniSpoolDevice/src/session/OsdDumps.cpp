#include "OsdDumps.h"

#include <OscStrings.h>

#include <algorithm>
#include <utility>

namespace osd {

osc::originals::ReadPart partsOf(const Storage &storage)
{
    return [card = std::make_shared<const Storage>(storage)](const std::string &name, std::size_t at, std::size_t size,
                                                             osc::Bytes *out) {
        const std::string path = dataPath(name);
        return recovering(*card, path, [&] { return card->part(path, at, size, out); }) == Storage::Read::Ok
            && out->size() == size;
    };
}

DataState dataState(const Storage &storage, osc::database::Kind kind)
{
    osc::originals::Index index(kind, partsOf(storage));
    if (storage.state() != Storage::State::Ready || !index.open())
        return {};
    return {index.head().date, index.head().isComplete};
}

std::unique_ptr<Originals::Reader> Originals::open(Kind kind) const
{
    auto files = std::make_unique<Reader>(kind, partsOf(storage), unpacker);
    return files->open() ? std::move(files) : nullptr;
}

osc::Bytes Originals::mark(Kind kind) const
{
    osc::Bytes start, data;
    osc::originals::IndexHead head;
    const osc::originals::ReadPart read = partsOf(storage);
    const bool good = read(osc::originals::indexName(kind), 0, osc::originals::IndexHead::Size, &start)
        && osc::originals::parseIndexHead(start, &head)
        && read(osc::originals::dataName(kind), 0, osc::originals::DataHead::Size, &data)
        && osc::originals::DataHead::id(data) == head.data; // the PC sends it first
    return good ? start : osc::Bytes();
}

// ---- Collection

Collection::State Collection::step()
{
    if (m_state != State::Reading)
        return m_state;
    const std::shared_ptr<void> held = m_originals.held();
    constexpr Originals::Kind Bambu = Originals::Kind::Bambu;
    if (!m_files) {
        m_files = m_originals.open(Bambu);
        osc::Bytes start;
        const std::string index = dataPath(osc::originals::indexName(Bambu));
        if (!m_files)
            return m_state = m_originals.storage.part(index, 0, 1, &start) == Storage::Read::Missing ? State::Missing : State::Failed;
        m_tree = std::make_unique<Tree>(*m_files);
        return m_state;
    }
    const Tree::Step step = m_tree->step();
    if (step == Tree::Step::More)
        return m_state;
    m_files.reset(); // the names of all folders
    if (step == Tree::Step::Failed)
        m_tree.reset();
    return m_state = step == Tree::Step::Done ? State::Read : State::Failed;
}

// ---- Dumps

Dumps::Dumps(Originals originals, Parser parse) : m_originals(std::move(originals)), m_parse(std::move(parse))
{
}

Dumps::Found Dumps::find(const std::string &uid, osc::bambu::Dump *dump) const
{
    if (!osc::bambu::isFileName(uid))
        return Found::None;
    if (state() != Storage::State::Ready)
        return Found::Kept;
    // Damaged: it hides no scan
    const std::unique_ptr<Originals::Reader> files = m_originals.open(Originals::Kind::Bambu);
    const Found found = files ? files->find(uid, dump) : Found::None;
    return found == Found::Dump ? found : std::max(found, findScan(uid, dump));
}

Dumps::Found Dumps::findScan(const std::string &uid, osc::bambu::Dump *dump) const
{
    if (!osc::bambu::isFileName(uid))
        return Found::None;
    if (state() != Storage::State::Ready)
        return Found::Kept;
    osc::Bytes content;
    const Storage::Read read = m_originals.storage.read(scanPath(uid), &content);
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
    if (!dump.isValid() || !osc::bambu::isFileName(dump.uid) || state() != Storage::State::Ready)
        return Storage::Written::Failed;
    return m_originals.storage.write(scanPath(dump.uid), dump.toJson(), replace);
}

Storage::Read Dumps::scans(std::vector<std::string> *uids) const
{
    uids->clear();
    if (state() != Storage::State::Ready)
        return Storage::Read::Failed;
    std::vector<std::string> names;
    const Storage::Read read = m_originals.storage.list(ScanDir, MaxScans, &names);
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

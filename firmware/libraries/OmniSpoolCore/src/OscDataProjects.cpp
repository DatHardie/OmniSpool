#include "OscDataProjects.h"

#if OSC_DATA_PROJECTS
#include <algorithm>
#include <cstring>

namespace osc::database {
#if OSC_DATA_BRANCH
namespace {

constexpr std::size_t MaxProjectFile = 512 * 1024; // the largest one takes 120 KB
constexpr std::size_t PieceBytes = 32 * 1024;       // of a write
#ifdef ARDUINO
constexpr std::size_t MaxKept = 5 * 1024 * 1024; // of 8 MB PSRAM
#else
constexpr std::size_t MaxKept = 512 * 1024 * 1024;
#endif

// Without the folder around all
std::string_view inside(std::string_view path)
{
    const std::size_t slash = path.find('/');
    return slash == std::string_view::npos ? std::string_view() : path.substr(slash + 1);
}

} // namespace

ProjectUpdate::ProjectUpdate(const Project &project, std::string name, Store store, std::string have)
    : m_project(project), m_name(std::move(name)), m_store(std::move(store)), m_have(std::move(have))
{
}

Loader::Next ProjectUpdate::fail(const char *code)
{
    m_state = State::Idle;
    m_archive.reset();
    m_converter.reset();
    return failed(code);
}

Loader::Next ProjectUpdate::start()
{
    m_upToDate = m_tooMuch = m_changed = false;
    m_date.clear();
    m_step = m_steps = 0;
    m_out.clear();
    m_converter = m_project.converter();
    m_archive = std::make_unique<TarReader>(
        MaxProjectFile, [this](const TarReader::Entry &entry) { return ask(entry); },
        [this](const TarReader::Entry &entry, std::string *content) { return take(entry, content); });
    m_state = State::Archive;
    Next next;
    next.kind = Next::Kind::Fetch;
    next.url = std::string(ProjectsUrl) + m_project.path;
    next.packed = Next::Packed::Gzip;
    next.bytes = m_project.bytes;
    next.total = m_project.bytes + m_project.work;
    next.work = m_project.work;
    return next;
}

TarReader::Want ProjectUpdate::ask(const TarReader::Entry &entry)
{
    if (m_date.empty()) {
        m_date = utcText(entry.time);
        m_upToDate = !m_have.empty() && m_date <= m_have;
        if (m_upToDate)
            return TarReader::Want::Stop;
    }
    return entry.isFile && m_converter->wants(inside(entry.path)) ? TarReader::Want::Content : TarReader::Want::Skip;
}

bool ProjectUpdate::take(const TarReader::Entry &entry, std::string *content)
{
    if (!m_converter->take(inside(entry.path), content))
        return false;
    m_tooMuch = m_converter->kept() > MaxKept;
    return !m_tooMuch;
}

bool ProjectUpdate::data(const char *data, std::size_t size)
{
    return m_state == State::Archive && m_archive->feed(data, size);
}

Loader::Next ProjectUpdate::work(State state)
{
    m_state = state;
    Next next;
    next.kind = Next::Kind::Work;
    next.total = m_project.bytes + m_project.work;
    next.work = m_project.work;
    next.done = m_project.bytes + (m_steps ? std::size_t(std::uint64_t(m_project.work) * m_step / m_steps) : 0);
    next.done = std::min(next.done, next.total - 1);
    return next;
}

Loader::Next ProjectUpdate::fetched()
{
    Next next;
    switch (m_state) {
    case State::Idle:
        break;
    case State::Archive:
        if (m_upToDate) {
            m_state = State::Idle;
            m_date = m_have;
            next.kind = Next::Kind::Finished;
            return next;
        }
        if (m_tooMuch)
            return fail("no_memory");
        return m_archive->isComplete() ? work(State::Sort) : fail("bad_reply");
    case State::Sort:
        m_steps = m_converter->finish(m_date, m_archive->commit());
        m_archive.reset();
        if (m_steps == 0)
            return fail("bad_reply");
        return m_store.begin(m_name) ? work(State::Write) : fail("save_failed");
    case State::Write:
        while (m_step < m_steps && m_out.size() < PieceBytes)
            m_converter->step(m_step++, &m_out);
        if (!m_store.write(m_out))
            return fail("save_failed");
        m_out.clear();
        if (m_step < m_steps)
            return work(State::Write);
        if (!m_store.commit())
            return fail("save_failed");
        m_state = State::Idle;
        m_converter.reset();
        m_changed = true;
        next.kind = Next::Kind::Finished;
        next.done = next.total = m_project.bytes + m_project.work;
        next.work = m_project.work;
        return next;
    }
    return next;
}

#endif // OSC_DATA_BRANCH

std::string_view TextStore::keep(std::string_view text)
{
    if (text.empty())
        return {};
    if (text.size() > m_room) {
        m_room = std::max(Block, text.size());
        m_blocks.push_back(std::make_unique<char[]>(m_room));
        m_bytes += m_room;
    }
    // From the end on, as block sizes differ
    m_room -= text.size();
    char *const place = m_blocks.back().get() + m_room;
    std::memcpy(place, text.data(), text.size());
    return {place, text.size()};
}

std::uint32_t Folders::add(std::string_view path)
{
    if (m_numbers.empty() || path != m_last) { // files come folder by folder
        m_last = path;
        std::string key = m_last;
        std::replace(key.begin(), key.end(), '/', '\0');
        m_lastNumber = m_numbers.emplace(std::move(key), std::uint32_t(m_numbers.size())).first->second;
    }
    return m_lastNumber;
}

std::vector<std::uint32_t> Folders::places() const
{
    std::vector<std::uint32_t> places(m_numbers.size());
    std::uint32_t place = 0;
    for (const auto &folder : m_numbers)
        places[folder.second] = place++;
    return places;
}

} // namespace osc::database
#endif // OSC_DATA_PROJECTS

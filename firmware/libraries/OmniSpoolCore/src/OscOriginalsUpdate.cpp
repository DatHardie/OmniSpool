#include "OscOriginalsUpdate.h"

#include <algorithm>
#include <numeric>
#include <type_traits>
#include <utility>

namespace osc::originals {

// Measured 2026-12-29, for bar and requests
struct Source
{
    const char *repository;
    const char *end;        // of the wanted files
    std::size_t archive;    // bytes, packed; 0: there is no small one
    std::size_t trees;      // bytes of all
    bool allTrees;          // few: always all at once
    std::size_t files, each; // number, packed bytes
    std::size_t group;      // files of a request; 0: single files
};

namespace {

constexpr std::size_t MaxText = 4 * 1024 * 1024;      // names and ids
constexpr std::size_t MaxNewText = 1536 * 1024;       // of an update, if there is an archive
constexpr std::size_t MaxHeld = 2 * 1024 * 1024;      // contents of a request
constexpr std::size_t MaxContent = 512 * 1024;        // the largest one takes 120 KB
constexpr std::size_t MaxTree = 1024 * 1024;          // 215 KB
constexpr std::size_t MaxSingle = 4 * 1024 * 1024;    // as sent
constexpr std::size_t MaxAnswer = 64 * 1024;          // about the branch
constexpr std::size_t MaxPath = 512, MaxName = 255;
constexpr std::size_t TreesPerRequest = 1200;
constexpr std::size_t MostAhead = 2; // requests for contents
constexpr std::size_t Piece = 16 * 1024; // of a write
constexpr std::size_t IdSize = std::tuple_size<git::Id>::value;
constexpr std::size_t DumpSize = std::size_t(bambu::Dump::BlockCount * bambu::Dump::BlockSize);
constexpr std::uint32_t Refused = 1; // position of an unusable file

const Source &sourceOf(Kind kind)
{
    static constexpr Source All[] = {
        {"Donkie/SpoolmanDB", ".json", 120156, 4721, true, 92, 1150, 80},
        {"OpenPrintTag/openprinttag-database", ".yaml", 2716869, 1056082, false, 36423, 130, 1200},
        {"TigerTag-Project/TigerTag-RFID-Guide", ".json", 0, 10559, true, 181, 14600, 0},
        {"queengooborg/Bambu-Lab-RFID-Library", "-dump.bin", 0, 1718424, false, 9612, 665, 1200},
    };
    return All[static_cast<int>(kind)];
}

bool startsWith(std::string_view text, std::string_view start)
{
    return text.substr(0, start.size()) == start;
}

bool endsWith(std::string_view text, std::string_view end)
{
    return text.size() >= end.size() && text.substr(text.size() - end.size()) == end;
}

std::string_view viewOf(const git::Id &id)
{
    return {id.data(), id.size()};
}

// A part of a path, nothing hidden
bool isName(std::string_view name)
{
    return !name.empty() && name.size() <= MaxName && name[0] != '.' && std::all_of(name.begin(), name.end(), [](char c) {
        return c != '/' && static_cast<unsigned char>(c) >= ' ';
    });
}

bool isPath(std::string_view path)
{
    if (path.size() > MaxPath)
        return false;
    for (std::size_t at = 0, end = 0; end != std::string_view::npos; at = end + 1) {
        end = path.find('/', at);
        if (!isName(path.substr(at, end == std::string_view::npos ? end : end - at)))
            return false;
    }
    return true;
}

bool isOpenPrintTagPart(std::string_view path)
{
    for (const std::string_view part : {"data/brands", "data/materials", "data/material-packages", "data/material-containers"}) {
        if (startsWith(path, part) && (path.size() == part.size() || path[part.size()] == '/'))
            return true;
    }
    return false;
}

// Has wanted files, maybe further down
bool wantsFolder(Kind kind, std::string_view path)
{
    switch (kind) {
    case Kind::OpenSpool:
        return path == "filaments";
    case Kind::OpenPrintTag:
        return path == "data" || isOpenPrintTagPart(path);
    case Kind::TigerTag:
        return path == "database" || path == "database/brands";
    case Kind::Bambu:
        break;
    }
    return true;
}

// name: ends as it should
bool wantsFile(Kind kind, std::string_view folder, std::string_view name)
{
    switch (kind) {
    case Kind::OpenSpool:
        return folder == "filaments";
    case Kind::OpenPrintTag:
        return isOpenPrintTagPart(folder);
    case Kind::TigerTag:
        return folder == "database/brands"
               || (folder == "database" && (name == "id_brand.json" || name == "id_material.json" || name == "id_aspect.json"));
    case Kind::Bambu:
        break;
    }
    return std::count(folder.begin(), folder.end(), '/') >= 2; // material/name/color
}

std::string joined(std::string_view folder, std::string_view name)
{
    std::string path(folder);
    if (!path.empty())
        path += '/';
    return path.append(name);
}

// The folder around it, "" at the top
std::string_view above(std::string_view path)
{
    const std::size_t slash = path.rfind('/');
    return path.substr(0, slash == std::string_view::npos ? 0 : slash);
}

// For an address
std::string encoded(std::string_view path)
{
    constexpr char Digits[] = "0123456789ABCDEF";
    std::string out;
    for (const char c : path) {
        const auto byte = static_cast<unsigned char>(c);
        const bool isPlain = (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')
                             || std::string_view("/-_.~").find(c) != std::string_view::npos;
        if (isPlain) {
            out += c;
        } else {
            out += '%';
            out += Digits[byte >> 4];
            out += Digits[byte & 15];
        }
    }
    return out;
}

// Git's order: a folder counts as "name/"
bool isBeforeInTree(const git::TreeEntry &a, const git::TreeEntry &b)
{
    const std::size_t size = std::min(a.name.size(), b.name.size());
    if (const int order = a.name.compare(0, size, b.name, 0, size); order != 0)
        return order < 0;
    const auto next = [size](const git::TreeEntry &e) {
        return e.name.size() > size ? static_cast<unsigned char>(e.name[size]) : e.isFolder ? '/' : 0;
    };
    return next(a) < next(b);
}

} // namespace

const char *repository(Kind kind)
{
    return sourceOf(kind).repository;
}

// Pinned: no archive, its files are not checked
Update::Update(Kind kind, Store store, std::unique_ptr<Unpacker> unpacker, std::string have, Bytes id, std::string commit)
    : m_kind(kind), m_source(sourceOf(kind)), m_store(std::move(store)), m_unpacker(std::move(unpacker)),
      m_pinned(std::move(commit)), m_archive(m_pinned.empty() ? m_source.archive : 0),
      m_have(m_pinned.empty() ? std::move(have) : std::string()), m_newId(std::move(id))
{
}

// ---- Steps

void Update::clear()
{
    m_kept.clear();
    m_tar.reset();
    m_answer.reset();
    m_upToDate = m_tooMuch = m_saveFailed = false;
    m_text = {};
    m_texts = {};
    m_trees = {};
    m_asked = {};
    m_waiting = {};
    m_dirs = {};
    m_files = {};
    m_byId = {};
    m_places.clear();
    m_objects.clear();
    m_held = m_left = m_done = m_total = 0;
    m_next = 0;
    m_head = {};
    m_open = m_canKeep = false;
    m_used = m_start = 0;
}

Update::Next Update::fail(const char *code)
{
    m_state = State::Idle;
    return failed(code);
}

Update::Next Update::work(State state)
{
    m_state = state;
    Next next;
    next.kind = Next::Kind::Work;
    next.done = m_done;
    next.total = m_total;
    return next;
}

Update::Next Update::finished(bool changed)
{
    const std::size_t total = m_total;
    clear();
    m_old.reset();
    m_state = State::Idle;
    m_changed = changed;
    Next next;
    next.kind = Next::Kind::Finished;
    next.done = next.total = total;
    return next;
}

Update::Next Update::fetch(State state, std::string url, std::size_t bytes)
{
    m_state = state;
    m_text.clear();
    m_tooMuch = false;
    return to(std::move(url), bytes);
}

Update::Next Update::to(std::string url, std::size_t bytes) const
{
    Next next;
    next.kind = Next::Kind::Fetch;
    next.url = std::move(url);
    next.bytes = bytes;
    next.done = m_done;
    next.total = m_total;
    return next;
}

Update::Next Update::start()
{
    clear();
    m_date.clear();
    m_changed = m_fresh = false;
    m_group = m_source.group;
    m_old = std::make_unique<Index>(m_kind, m_store.read);
    if (!m_old->open())
        m_old.reset();
    if (!m_pinned.empty()) {
        Bytes id;
        if (m_pinned.size() != 2 * IdSize || !fromHex(m_pinned, &id))
            return fail("bad_reply");
        std::copy(id.begin(), id.end(), m_commit.begin());
        return compareCommit();
    }
    if (!m_old && m_archive)
        return archive();
    Next next = askGit(State::Main, {}, git::Without::Nothing, 0);
    next.body = git::mainRequest();
    return next;
}

bool Update::data(const char *data, std::size_t size)
{
    switch (m_state) {
    case State::Archive:
        return m_tar->feed(data, size);
    case State::Trees:
    case State::Contents:
        return m_answer->feed(data, size);
    case State::Main:
    case State::Single:
        m_tooMuch = size > (m_state == State::Main ? MaxAnswer : MaxSingle) - m_text.size();
        if (!m_tooMuch)
            m_text.append(data, size);
        return !m_tooMuch;
    default:
        return false;
    }
}

Update::Next Update::fetched()
{
    switch (std::exchange(m_state, State::Idle)) {
    case State::Idle:
        break;
    case State::Archive:
        if (m_upToDate) {
            m_date = m_have;
            return finished(false);
        }
        if (m_saveFailed)
            return fail("save_failed");
        if (m_tooMuch)
            return fail("no_memory");
        if (Bytes id; m_tar->isComplete() && !m_files.empty() && fromHex(m_tar->commit(), &id) && id.size() == IdSize) {
            std::copy(id.begin(), id.end(), m_commit.begin());
            m_tar.reset();
            nameFolders();
            m_done = m_total;
            return work(State::Save);
        }
        return fail("bad_reply");
    case State::Main:
        if (m_tooMuch || !git::mainFrom(m_text, &m_commit))
            return fail("bad_reply");
        return compareCommit();
    case State::Trees:
        return afterTrees();
    case State::Compare:
        return compare();
    case State::Contents: {
        const std::size_t before = m_left;
        if (!takeContents())
            return fail("save_failed");
        // Every answer brings something, or ends it
        if (m_left == before && (!m_tooMuch || m_group == 1))
            return fail("bad_reply");
        if (m_tooMuch)
            m_group = std::max<std::size_t>(m_group / 2, 1);
        return next();
    }
    case State::Single:
        return takeSingle();
    case State::Save:
        m_canKeep = false;
        if (std::find(m_kept.begin(), m_kept.end(), true) == m_kept.end()
            && std::all_of(m_files.begin(), m_files.end(), [](const File &file) { return file.at == Refused; }))
            return fail("bad_reply");
        return save(true, m_date) ? finished(true) : fail("save_failed");
    }
    return {};
}

// ---- The archive of all files

Update::Next Update::archive()
{
    m_tar = std::make_unique<TarReader>(
        MaxContent, [this](const TarReader::Entry &entry) { return ask(entry); },
        [this](const TarReader::Entry &entry, std::string *content) { return take(entry, content); });
    m_date.clear();
    m_total = m_source.archive;
    Next next = fetch(State::Archive, std::string(ArchivesUrl) + m_source.repository + "/tar.gz/refs/heads/main",
                      m_source.archive);
    next.packed = Next::Packed::Gzip;
    return next;
}

TarReader::Want Update::ask(const TarReader::Entry &entry)
{
    if (m_date.empty()) {
        m_date = utcText(entry.time);
        m_upToDate = m_date <= m_have;
        if (m_upToDate)
            return TarReader::Want::Stop;
    }
    // Inside the folder around all
    const std::string_view path = std::string_view(entry.path).substr(std::min(entry.path.find('/'), entry.path.size() - 1) + 1);
    const std::size_t slash = path.rfind('/');
    const bool wanted = entry.isFile && slash != std::string_view::npos && endsWith(path, m_source.end) && isPath(path)
                        && wantsFile(m_kind, path.substr(0, slash), path.substr(slash + 1));
    return wanted ? TarReader::Want::Content : TarReader::Want::Skip;
}

bool Update::take(const TarReader::Entry &entry, std::string *content)
{
    const std::string_view path = std::string_view(entry.path).substr(entry.path.find('/') + 1);
    const std::size_t slash = path.rfind('/');
    auto place = m_places.find(path.substr(0, slash));
    if (place == m_places.end()) {
        const std::string_view folder = m_texts.keep(path.substr(0, slash));
        place = m_places.emplace(folder, std::uint32_t(m_dirs.size())).first;
        m_dirs.push_back({folder, {}});
    }
    std::string text(viewOf(git::idOf(git::Type::Blob, *content)));
    text += char(path.size() - slash - 1);
    text += path.substr(slash + 1);
    File file(m_texts.keep(text).data(), place->second);
    m_tooMuch = m_texts.bytes() > MaxText || m_files.size() >= MaxCount;
    if (m_tooMuch || !openData() || !write(*content, &file.at))
        return false;
    file.size = std::uint32_t(content->size());
    m_files.push_back(file);
    return true;
}

// Git's ids of folders, for the next update
// Wrong with other files there: loaded again then
void Update::nameFolders()
{
    for (std::size_t i = 0; i < m_dirs.size(); ++i) { // grows
        const std::string_view path = above(m_dirs[i].path);
        if (!path.empty() && m_places.emplace(path, std::uint32_t(m_dirs.size())).second)
            m_dirs.push_back({path, {}});
    }
    m_places.clear();
    order();
    for (std::size_t i = m_dirs.size(); i-- > 0;) { // those below first
        std::vector<git::TreeEntry> entries;
        for (std::uint32_t k = 0; k < m_dirs[i].count; ++k) {
            const File &file = m_files[m_dirs[i].first + k];
            entries.push_back({false, file.name(), file.id()});
        }
        const std::string start = joined(m_dirs[i].path, "");
        for (auto it = std::lower_bound(m_dirs.begin(), m_dirs.end(), start,
                                        [](const Dir &dir, const std::string &p) { return isBefore(dir.path, p); });
             it != m_dirs.end() && startsWith(it->path, start); ++it) {
            const std::string_view name = it->path.substr(start.size());
            if (name.find('/') == std::string_view::npos)
                entries.push_back({true, name, it->id});
        }
        std::sort(entries.begin(), entries.end(), isBeforeInTree);
        const auto mode = [](const git::TreeEntry &entry) -> std::string_view { return entry.isFolder ? "40000 " : "100644 "; };
        std::size_t size = 0;
        for (const git::TreeEntry &entry : entries)
            size += mode(entry).size() + entry.name.size() + 1 + IdSize;
        Sha1 sum = git::idOf(git::Type::Tree, size);
        for (const git::TreeEntry &entry : entries) {
            sum.add(mode(entry));
            sum.add(entry.name);
            sum.add(std::string_view("\0", 1));
            sum.add(entry.id);
        }
        m_dirs[i].id = m_texts.keep(viewOf(sum.result()));
    }
}

// ---- What is there: commit and folders

Update::Next Update::askGit(State state, const std::vector<std::string_view> &ids, git::Without without, std::size_t bytes)
{
    m_answer = std::make_unique<git::Answer>(m_unpacker.get(), state == State::Trees ? MaxTree : MaxContent,
                                             [this](git::Answer::Object *object) { return takeObject(object); });
    Next next = fetch(state, std::string(GitUrl) + m_source.repository + "/git-upload-pack", bytes);
    next.body = git::fetchRequest(ids, without);
    return next;
}

Update::Next Update::again()
{
    clear();
    return m_archive ? archive() : trees();
}

Update::Next Update::compareCommit()
{
    if (m_old && m_old->head().isComplete && m_old->head().commit == viewOf(m_commit)) {
        if (m_old->loadFolders() && m_old->all([](const Index::Folder &, const Index::File &) {})) {
            m_date = std::max(m_old->head().date, m_have);
            return finished(false);
        }
        m_old.reset(); // damaged
        return again();
    }
    return trees();
}

Update::Next Update::trees()
{
    const bool useOld = m_old && !m_fresh;
    if (useOld && !m_old->loadFolders()) {
        m_old.reset();
        return again();
    }
    m_kept.assign(useOld ? m_old->folders().size() : 0, false);
    // What an interrupted load lacks is known
    const bool rest = useOld && !m_old->head().isComplete && m_old->head().commit == viewOf(m_commit);
    const bool all = !rest && (m_source.allTrees || !useOld);
    if (!useOld)
        m_total = m_source.trees + m_source.files * m_source.each;
    return askGit(State::Trees, {viewOf(m_commit)}, all ? git::Without::Blobs : git::Without::Trees, all ? m_source.trees : 0);
}

bool Update::takeObject(git::Answer::Object *object)
{
    if (m_state == State::Contents) {
        m_held += object->content.size();
        m_tooMuch = m_held > MaxHeld;
        if (!m_tooMuch)
            m_objects.push_back(std::move(*object));
    } else if (object->type == git::Type::Commit) {
        if (git::idOf(object->type, object->content) == m_commit && !git::parseCommit(object->content, &m_head))
            m_head = {};
    } else if (object->type == git::Type::Tree) {
        keepTree(object->content);
        m_tooMuch = m_texts.bytes() > (m_archive ? MaxNewText : MaxText) || m_trees.size() > MaxCount;
    }
    return !m_tooMuch; // a tree as delta: asked for again
}

// Its id, then type, id, name of each
void Update::keepTree(std::string_view content)
{
    std::string text(viewOf(git::idOf(git::Type::Tree, content)));
    if (!m_asked.empty() && !std::binary_search(m_asked.begin(), m_asked.end(), std::string_view(text)))
        return;
    ++m_received;
    git::eachEntry(content, [&](const git::TreeEntry &entry) {
        if (!isName(entry.name) || (!entry.isFolder && !endsWith(entry.name, m_source.end)))
            return;
        text += entry.isFolder ? '/' : ' ';
        text += entry.id;
        text += char(entry.name.size());
        text += entry.name;
    });
    m_trees.push_back(m_texts.keep(text));
}

Update::Next Update::afterTrees()
{
    if (m_tooMuch && m_archive && !m_fresh) { // most folders are new
        m_fresh = true;
        return again();
    }
    if (m_tooMuch)
        return fail("no_memory");
    if (!m_answer->isComplete() || m_head.date.empty())
        return fail("bad_reply");
    if (m_dirs.empty()) {
        m_date = m_head.date;
        if (m_date <= m_have) {
            m_date = m_have;
            return finished(false);
        }
        if (m_old && !m_fresh && !m_old->head().isComplete && m_old->head().commit == viewOf(m_commit)) {
            if (resume())
                return next();
            m_old.reset();
            return again();
        }
        m_dirs.push_back({{}, m_texts.keep(viewOf(m_head.tree))});
        m_waiting = {0};
    } else if (m_received == 0) {
        return fail("bad_reply");
    }
    if (!expand())
        return fail("no_memory");
    m_done = m_total ? m_source.trees : 0;
    if (m_waiting.empty())
        return work(State::Compare);
    m_asked.clear();
    for (const std::uint32_t dir : m_waiting)
        m_asked.push_back(m_dirs[dir].id);
    std::sort(m_asked.begin(), m_asked.end());
    m_asked.erase(std::unique(m_asked.begin(), m_asked.end()), m_asked.end());
    m_asked.resize(std::min(m_asked.size(), TreesPerRequest));
    m_received = 0;
    return askGit(State::Trees, m_asked, git::Without::Trees, 0);
}

// Down all folders whose tree is there
bool Update::expand()
{
    std::sort(m_trees.begin(), m_trees.end());
    std::vector<std::uint32_t> dirs = std::exchange(m_waiting, {});
    for (std::size_t i = 0; i < dirs.size(); ++i) { // grows
        const std::uint32_t number = dirs[i];
        const Dir dir = m_dirs[number];
        const auto tree = std::lower_bound(m_trees.begin(), m_trees.end(), dir.id);
        if (tree == m_trees.end() || !startsWith(*tree, dir.id)) {
            m_waiting.push_back(number);
            continue;
        }
        for (std::string_view rest = tree->substr(IdSize); !rest.empty();) {
            const File file(rest.data() + 1, number);
            const bool isFolder = rest[0] == '/';
            rest.remove_prefix(1 + IdSize + 1 + file.name().size());
            if (!isFolder) {
                if (wantsFile(m_kind, dir.path, file.name()))
                    m_files.push_back(file);
                continue;
            }
            const std::string path = joined(dir.path, file.name());
            if (path.size() > MaxPath || !wantsFolder(m_kind, path))
                continue;
            const Index::Folder *old = m_kept.empty() ? nullptr : m_old->folder(path);
            if (old && old->isComplete && old->id == file.id()) { // with all below
                const std::vector<Index::Folder> &folders = m_old->folders();
                m_kept[std::size_t(old - folders.data())] = true;
                const std::string start = path + '/';
                for (auto it = std::lower_bound(folders.begin(), folders.end(), start,
                                                [](const Index::Folder &f, const std::string &p) { return isBefore(f.path, p); });
                     it != folders.end() && startsWith(it->path, start); ++it)
                    m_kept[std::size_t(it - folders.begin())] = true;
                continue;
            }
            dirs.push_back(std::uint32_t(m_dirs.size()));
            m_dirs.push_back({m_texts.keep(path), file.id()});
        }
        if (m_dirs.size() > MaxCount || m_files.size() > MaxCount || m_texts.bytes() > MaxText)
            return false;
    }
    if (m_waiting.empty())
        m_trees = {};
    return true;
}

// ---- Compared with the files that are there

// Folders by path, files by folder and name
void Update::order()
{
    std::vector<std::uint32_t> places(m_dirs.size()), numbers(m_dirs.size());
    std::iota(numbers.begin(), numbers.end(), 0);
    std::sort(numbers.begin(), numbers.end(),
              [this](std::uint32_t a, std::uint32_t b) { return isBefore(m_dirs[a].path, m_dirs[b].path); });
    std::deque<Dir> dirs;
    for (const std::uint32_t number : numbers) {
        places[number] = std::uint32_t(dirs.size());
        dirs.push_back(m_dirs[number]);
    }
    m_dirs.swap(dirs);
    for (File &file : m_files)
        file.dir = places[file.dir];
    const auto before = [](const File &a, const File &b) { return a.dir != b.dir ? a.dir < b.dir : a.name() < b.name(); };
    if (!std::is_sorted(m_files.begin(), m_files.end(), before))
        std::sort(m_files.begin(), m_files.end(), before);
    m_files.erase(std::unique(m_files.begin(), m_files.end(),
                              [&before](const File &a, const File &b) { return !before(a, b); }),
                  m_files.end());
    for (std::uint32_t i = 0; i < m_files.size(); ++i) {
        Dir &dir = m_dirs[m_files[i].dir];
        if (dir.count++ == 0)
            dir.first = i;
    }
}

void Update::orderIds()
{
    m_byId.resize(m_files.size());
    std::iota(m_byId.begin(), m_byId.end(), 0);
    std::sort(m_byId.begin(), m_byId.end(), [this](std::uint32_t a, std::uint32_t b) {
        const int order = m_files[a].id().compare(m_files[b].id());
        return order != 0 ? order < 0 : a < b;
    });
}

template <typename Do>
void Update::eachWith(std::string_view id, Do what)
{
    for (auto it = std::lower_bound(m_byId.begin(), m_byId.end(), id,
                                    [this](std::uint32_t file, std::string_view i) { return m_files[file].id() < i; });
         it != m_byId.end() && m_files[*it].id() == id; ++it)
        what(m_files[*it]);
}

Update::Dir *Update::dirOf(std::string_view path)
{
    const auto it = std::lower_bound(m_dirs.begin(), m_dirs.end(), path,
                                     [](const Dir &dir, std::string_view p) { return isBefore(dir.path, p); });
    return it != m_dirs.end() && it->path == path ? &*it : nullptr;
}

// Goes on with an interrupted load
bool Update::resume()
{
    if (m_old->head().fileBytes > MaxText)
        return false; // never written by us
    const std::vector<Index::Folder> &folders = m_old->folders();
    std::vector<std::uint32_t> places(folders.size());
    for (std::size_t i = 0; i < folders.size(); ++i) {
        m_kept[i] = folders[i].isComplete;
        places[i] = std::uint32_t(m_dirs.size());
        if (!m_kept[i])
            m_dirs.push_back({folders[i].path, folders[i].id});
    }
    const bool good = m_old->all([&](const Index::Folder &folder, const Index::File &file) {
        if (folder.isComplete)
            return;
        std::string text(file.id);
        text += char(file.name.size());
        text += file.name;
        File same(m_texts.keep(text).data(), places[std::size_t(&folder - folders.data())]);
        same.at = file.at;
        same.uid = file.uid;
        same.size = file.size;
        same.isPacked = file.isPacked;
        same.isOld = file.isOld;
        m_files.push_back(same);
    });
    if (!good)
        return false;
    order();
    orderIds();
    m_left = missing(MaxCount).size();
    m_total = m_left * m_source.each;
    m_start = m_used = m_old->head().used;
    m_canKeep = true;
    return true;
}

Update::Next Update::compare()
{
    std::size_t total = m_files.size(), same = 0;
    std::vector<std::pair<std::uint32_t, std::uint32_t>> stay; // position, size
    const bool useOld = m_old && !m_fresh;
    order();
    orderIds();
    if (useOld) {
        const Index::Folder *last = nullptr;
        const Dir *dir = nullptr;
        const auto as = [](const Index::File &file, bool isOld, File *out) {
            out->at = file.at;
            out->size = file.size;
            out->uid = file.uid;
            out->isPacked = file.isPacked;
            out->isOld = isOld;
        };
        const bool good = m_old->all([&](const Index::Folder &folder, const Index::File &file) {
            if (m_kept[std::size_t(&folder - m_old->folders().data())]) {
                ++total;
                stay.emplace_back(file.at, file.size);
                return;
            }
            if (file.at == 0)
                return;
            if (!file.isOld) {
                bool isUsed = false;
                eachWith(file.id, [&](File &f) {
                    if (!f.isMissing())
                        return;
                    as(file, false, &f);
                    isUsed = true;
                });
                if (isUsed)
                    stay.emplace_back(file.at, file.size);
            }
            // Until the new one is there
            if (std::exchange(last, &folder) != &folder)
                dir = dirOf(folder.path);
            if (!dir)
                return;
            const auto end = m_files.begin() + std::ptrdiff_t(dir->first + dir->count);
            const auto it = std::lower_bound(m_files.begin() + std::ptrdiff_t(dir->first), end, file.name,
                                             [](const File &f, std::string_view name) { return f.name() < name; });
            if (it == end || it->name() != file.name)
                return;
            same += it->id() == file.id && !file.isOld ? 1 : 0;
            if (it->at == 0)
                as(file, true, &*it);
        });
        if (!good) {
            m_old.reset();
            return again();
        }
    }
    if (total == 0)
        return fail("bad_reply"); // another layout: replace nothing
    m_left = missing(MaxCount).size();
    if (useOld) {
        // Only other files of the project changed
        // A pinned commit still goes into the index
        if (m_pinned.empty() && same == m_files.size() && total == m_old->head().files && m_old->head().isComplete) {
            m_date = m_old->head().date;
            return finished(false);
        }
        std::sort(stay.begin(), stay.end());
        stay.erase(std::unique(stay.begin(), stay.end()), stay.end());
        std::uint64_t used = DataHead::Size;
        for (const auto &file : stay)
            used += file.second;
        m_start = m_used = m_old->head().used;
        // Mostly replaced files, or the archive is smaller
        if (used < m_used / 2 || (m_archive && m_left > total / 2)) {
            m_fresh = true;
            return again();
        }
    }
    m_total = m_done + m_left * m_source.each;
    m_canKeep = true;
    return next();
}

// ---- Contents

// By path, each content once
std::vector<std::uint32_t> Update::missing(std::size_t most) const
{
    std::vector<std::uint32_t> files;
    for (std::uint32_t i = m_next; i < m_files.size() && files.size() < most; ++i) {
        if (!m_files[i].isMissing())
            continue;
        const auto first = std::lower_bound(m_byId.begin(), m_byId.end(), m_files[i].id(),
                                            [this](std::uint32_t file, std::string_view id) { return m_files[file].id() < id; });
        if (*first == i)
            files.push_back(i);
    }
    return files;
}

Update::Next Update::next()
{
    while (m_next < m_files.size() && !m_files[m_next].isMissing())
        ++m_next;
    if (m_next == m_files.size())
        return work(State::Save);
    if (m_group == 0) {
        Next next = single(m_files[m_next]);
        m_state = State::Single;
        m_text.clear();
        m_tooMuch = false;
        return next;
    }
    m_objects.clear();
    m_held = 0;
    m_answer = std::make_unique<git::Answer>(m_unpacker.get(), MaxContent,
                                             [this](git::Answer::Object *object) { return takeObject(object); });
    m_state = State::Contents;
    m_tooMuch = false;
    const std::vector<std::uint32_t> files = missing(m_group);
    return contents(files.data(), files.size());
}

Update::Next Update::contents(const std::uint32_t *files, std::size_t count) const
{
    std::vector<std::string_view> ids;
    for (std::size_t i = 0; i < count; ++i)
        ids.push_back(m_files[files[i]].id());
    Next next = to(std::string(GitUrl) + m_source.repository + "/git-upload-pack", count * m_source.each);
    next.body = git::fetchRequest(ids, git::Without::Nothing);
    return next;
}

Update::Next Update::single(const File &file) const
{
    Next next = to(std::string(FilesUrl) + m_source.repository + '/' + git::toHex(viewOf(m_commit)) + '/'
                       + encoded(joined(m_dirs[file.dir].path, file.name())),
                   m_source.each);
    next.asSent = true;
    return next;
}

std::vector<Update::Next> Update::ahead(std::size_t count) const
{
    std::vector<Next> files;
    if (m_state == State::Contents) {
        const std::vector<std::uint32_t> rest = missing(m_group * (std::min(count, MostAhead) + 1));
        for (std::size_t at = m_group; at < rest.size(); at += m_group)
            files.push_back(contents(rest.data() + at, std::min(m_group, rest.size() - at)));
    }
    if (m_state != State::Single)
        return files;
    for (const std::uint32_t file : missing(count + 1)) {
        if (file != m_next)
            files.push_back(single(m_files[file]));
    }
    return files;
}

bool Update::put(std::string_view id, std::string_view content, bool isPacked)
{
    std::uint32_t at = Refused, uid = 0;
    if (m_kind != Kind::Bambu || content.size() == DumpSize) {
        if (!openData() || !write(content, &at))
            return false;
        for (std::size_t i = 0; m_kind == Kind::Bambu && i < 4; ++i)
            uid = uid << 8 | static_cast<unsigned char>(content[i]);
    }
    eachWith(id, [&](File &file) {
        file.at = at;
        file.size = at == Refused ? 0 : std::uint32_t(content.size());
        file.uid = uid;
        file.isPacked = isPacked;
        file.isOld = false;
    });
    --m_left;
    m_done += std::min(m_source.each, m_total - m_done);
    return true;
}

// Of the last answer, in our order
bool Update::takeContents()
{
    std::map<git::Id, std::size_t> found;
    std::vector<std::size_t> deltas;
    for (std::size_t i = 0; i < m_objects.size(); ++i) {
        if (m_objects[i].type == git::Type::Delta)
            deltas.push_back(i);
        else
            found.emplace(git::idOf(m_objects[i].type, m_objects[i].content), i);
    }
    // A base may be a delta itself
    for (std::size_t before = 0; before != deltas.size() && !m_tooMuch;) {
        before = deltas.size();
        std::vector<std::size_t> rest;
        for (const std::size_t i : deltas) {
            git::Answer::Object &object = m_objects[i];
            const auto base = found.find(object.base);
            std::string content;
            if (base == found.end()) {
                rest.push_back(i);
            } else if (git::applyDelta(m_objects[base->second].content, object.content, MaxContent, &content)) {
                m_held += content.size() - object.content.size();
                m_tooMuch = m_held > MaxHeld;
                if (m_tooMuch)
                    break;
                object.content = std::move(content);
                found.emplace(git::idOf(git::Type::Blob, object.content), i);
            }
        }
        deltas.swap(rest);
    }
    for (const std::uint32_t file : missing(m_group)) {
        git::Id id;
        const std::string_view wanted = m_files[file].id();
        std::copy(wanted.begin(), wanted.end(), id.begin());
        const auto it = found.find(id);
        if (it != found.end() && !put(wanted, m_objects[it->second].content, false))
            return false;
    }
    m_objects.clear();
    return true;
}

Update::Next Update::takeSingle()
{
    const std::string_view id = m_files[m_next].id();
    const bool isPacked = startsWith(m_text, "\x1F\x8B") && m_text.size() > 18;
    std::size_t size = m_text.size();
    for (std::size_t i = 0; isPacked && i < 4; ++i) // told by the last bytes
        size = (i ? size << 8 : 0) | static_cast<unsigned char>(m_text[m_text.size() - 1 - i]);
    Sha1 sum = git::idOf(git::Type::Blob, size);
    const auto add = [&sum](const char *data, std::size_t bytes) {
        sum.add({data, bytes});
        return true;
    };
    bool good = !m_tooMuch;
    if (isPacked) {
        m_unpacker->start(Unpacker::Format::Gzip, add);
        good = good && m_unpacker->feed(m_text.data(), m_text.size()) && m_unpacker->isComplete()
               && m_unpacker->used() == m_text.size();
    } else {
        add(m_text.data(), m_text.size());
    }
    if (!good || viewOf(sum.result()) != id)
        return fail("bad_reply");
    return put(id, m_text, isPacked) ? next() : fail("save_failed");
}

// ---- Our two files

bool Update::openData()
{
    if (m_open)
        return true;
    const std::string name = dataName(m_kind);
    if (m_old && !m_fresh) {
        m_open = m_store.extend(name, m_old->head().used);
    } else {
        m_start = m_used = DataHead::Size;
        m_open = m_store.begin(name) && m_store.write(DataHead::text(m_newId));
    }
    m_saveFailed = !m_open;
    return m_open;
}

bool Update::write(std::string_view content, std::uint32_t *at)
{
    m_saveFailed = content.size() > database::MaxFile - m_used || !m_store.write(content);
    if (m_saveFailed)
        return false;
    *at = m_used;
    m_used += std::uint32_t(content.size());
    return true;
}

template <typename Do>
void Update::eachFolder(Do what) const
{
    static const std::vector<Index::Folder> None;
    const std::vector<Index::Folder> &old = m_kept.empty() ? None : m_old->folders();
    auto dir = m_dirs.begin();
    for (std::size_t i = 0; i < old.size() || dir != m_dirs.end();) {
        if (i < old.size() && !m_kept[i]) {
            ++i;
        } else if (dir != m_dirs.end() && (i == old.size() || isBefore(dir->path, old[i].path))) {
            if (!dir->path.empty()) // the root has none
                what(*dir);
            ++dir;
        } else {
            what(old[i++]);
        }
    }
}

bool Update::save(bool isComplete, const std::string &date)
{
    if (std::exchange(m_open, false) && !m_store.commit())
        return false;
    // Nothing above an incomplete folder is complete
    for (const File &file : m_files) {
        if (!file.isMissing())
            continue;
        for (std::string_view path = m_dirs[file.dir].path; !path.empty(); path = above(path)) {
            Dir *dir = dirOf(path);
            if (!dir || !std::exchange(dir->isComplete, false))
                break;
        }
    }
    const bool hasUids = m_kind == Kind::Bambu;
    const auto toFolder = [&](const auto &any) {
        if constexpr (std::is_same_v<std::decay_t<decltype(any)>, Dir>) {
            Index::Folder folder;
            folder.path = any.path;
            folder.id = any.id;
            folder.isComplete = any.isComplete;
            for (std::uint32_t i = any.first; i < any.first + any.count; ++i) {
                if (m_files[i].at == Refused)
                    continue;
                ++folder.count;
                folder.hasContent = folder.hasContent || m_files[i].at != 0;
                folder.bytes += std::uint32_t(Index::sizeOf(m_files[i].name().size(), hasUids));
            }
            return folder;
        } else {
            return Index::Folder(any);
        }
    };
    IndexHead head;
    head.data = m_old && !m_fresh ? m_old->head().data : m_newId;
    head.date = date;
    head.commit = viewOf(m_commit);
    head.isComplete = isComplete;
    head.used = m_used;
    eachFolder([&](const auto &any) {
        const Index::Folder folder = toFolder(any);
        std::string text;
        Index::put(folder, &text);
        ++head.folders;
        head.folderBytes += std::uint32_t(text.size());
        head.files += folder.count;
        head.fileBytes += folder.bytes;
        if (hasUids)
            head.uids += folder.count;
    });
    for (const File &file : m_files)
        head.uids -= hasUids && file.at == 0 ? 1 : 0;
    if (!m_store.begin(indexName(m_kind)))
        return false;
    Sha1 sum;
    std::string out;
    bool good = true;
    const auto flush = [&](std::size_t least) {
        if (out.size() < least)
            return;
        sum.add(out);
        good = good && m_store.write(out);
        out.clear();
    };
    out = head.text();
    eachFolder([&](const auto &any) {
        Index::put(toFolder(any), &out);
        flush(Piece);
    });
    struct Uid
    {
        std::uint32_t uid, at, number;
    };
    std::vector<Uid> uids;
    uids.reserve(head.uids);
    const auto addUid = [&](const Index::File &file) {
        if (hasUids && file.at != 0)
            uids.push_back({file.uid, file.at, std::uint32_t(uids.size())});
        return true;
    };
    eachFolder([&](const auto &any) {
        if constexpr (std::is_same_v<std::decay_t<decltype(any)>, Dir>) {
            for (std::uint32_t i = any.first; i < any.first + any.count; ++i) {
                const File &from = m_files[i];
                if (from.at == Refused)
                    continue;
                Index::File file;
                file.name = from.name();
                file.id = from.id();
                file.at = from.at;
                file.size = from.size;
                file.uid = from.uid;
                file.isPacked = from.isPacked;
                file.isOld = from.isOld;
                Index::put(file, hasUids, &out);
                addUid(file);
                flush(Piece);
            }
        } else {
            std::string_view text;
            good = good && m_old->raw(any, &text);
            out += text;
            good = good && (!hasUids || m_old->files(any, addUid));
            flush(Piece);
        }
    });
    // The first path of a UID counts
    std::sort(uids.begin(), uids.end(),
              [](const Uid &a, const Uid &b) { return a.uid != b.uid ? a.uid < b.uid : a.number < b.number; });
    for (const Uid &uid : uids) {
        Index::put(uid.uid, uid.at, &out);
        flush(Piece);
    }
    flush(0);
    return good && m_store.write(viewOf(sum.result())) && m_store.commit();
}

void Update::keep()
{
    if (!std::exchange(m_canKeep, false) || m_saveFailed)
        return;
    const bool saved = takeContents(); // of a broken off answer
    if (saved && m_used > m_start && !(m_old && m_fresh)) // else the old files stay
        save(false, m_old ? m_old->head().date : PartialDate);
    clear();
}

} // namespace osc::originals

#include "OscOriginals.h"

#if OSC_DATA_PROJECTS
#include <algorithm>

namespace osc::originals {
namespace {

constexpr std::string_view DataMagic = "OSFILES1", IndexMagic = "OSINDEX1";
constexpr std::size_t DateSize = 20, IdSize = std::tuple_size<Sha1::Sum>::value, UidEntry = 8;
constexpr std::uint32_t Complete = 1;                         // flag of the index
constexpr std::uint32_t Partial = 1U << 31, Empty = 1U << 30; // of a folder, with its count
constexpr std::uint32_t Packed = 1U << 31, Old = 1U << 30;    // of a file, with its size
constexpr std::uint32_t MaxTable = 4 * 1024 * 1024;           // folders; files of one folder
constexpr std::uint32_t MaxFileTable = 16 * 1024 * 1024;
constexpr std::size_t PieceBytes = 32 * 1024, MaxPiece = 64 * 1024; // of a read
constexpr std::size_t FirstBytes = 4 * 1024;                         // of a folder
constexpr std::size_t MaxUnpacked = 32 * 1024 * 1024;

void put32(std::uint32_t value, std::string *out)
{
    for (int shift = 0; shift < 32; shift += 8)
        *out += char(value >> shift & 0xFF);
}

// Takes numbers and texts off the front
class Parts
{
public:
    explicit Parts(std::string_view text) : m_text(text) {}
    bool isGood() const { return m_good; }
    std::size_t left() const { return m_text.size(); }
    std::string_view text(std::size_t size)
    {
        m_good = m_good && size <= m_text.size();
        const std::string_view part = m_good ? m_text.substr(0, size) : std::string_view();
        m_text.remove_prefix(part.size());
        return part;
    }
    std::uint32_t number(std::size_t bytes = 4)
    {
        std::uint32_t value = 0;
        const std::string_view part = text(bytes);
        for (std::size_t i = part.size(); i-- > 0;)
            value = value << 8 | static_cast<unsigned char>(part[i]);
        return value;
    }

private:
    std::string_view m_text;
    bool m_good = true;
};

bool isDate(std::string_view text)
{
    return text.size() == DateSize && text[4] == '-' && text[10] == 'T' && text.back() == 'Z'
           && std::all_of(text.begin(), text.end(), [](char c) { return c > ' ' && c <= 'Z' && c != '"' && c != '\\'; });
}

std::string fileOf(Kind kind, const char *end)
{
    return std::string("originals/") + database::name(kind) + end;
}

} // namespace

std::string dataName(Kind kind)
{
    return fileOf(kind, ".data");
}

std::string indexName(Kind kind)
{
    return fileOf(kind, ".index");
}

// ---- Heads

std::string DataHead::text(std::string_view id)
{
    std::string out(DataMagic);
    out += id.substr(0, IdSize);
    out.resize(Size);
    return out;
}

std::string_view DataHead::id(std::string_view start)
{
    return start.size() >= Size && start.substr(0, DataMagic.size()) == DataMagic ? start.substr(DataMagic.size(), IdSize)
                                                                                  : std::string_view();
}

std::string IndexHead::text() const
{
    std::string out(IndexMagic);
    out += data;
    out += date;
    out += commit;
    for (const std::uint32_t n : {isComplete ? Complete : 0U, used, folders, folderBytes, files, fileBytes, uids})
        put32(n, &out);
    return out;
}

bool parseIndexHead(std::string_view start, IndexHead *out)
{
    Parts parts(start);
    if (parts.text(IndexMagic.size()) != IndexMagic)
        return false;
    out->data = parts.text(DataHead::IdSize);
    out->date = parts.text(DateSize);
    out->commit = parts.text(IdSize);
    out->isComplete = parts.number() & Complete;
    for (std::uint32_t *n : {&out->used, &out->folders, &out->folderBytes, &out->files, &out->fileBytes, &out->uids})
        *n = parts.number();
    return parts.isGood() && isDate(out->date) && out->used >= DataHead::Size && out->used <= database::MaxFile
           && out->folders <= MaxCount && out->folderBytes <= MaxTable && out->files <= MaxCount
           && out->fileBytes <= MaxFileTable && out->uids <= out->files;
}

// ---- Window

bool Window::get(std::size_t at, std::size_t size, std::size_t more, std::string_view *out)
{
    if (size == 0) {
        *out = {};
        return true;
    }
    if (at < m_at || at > end() || size > end() - at) {
        m_at = at;
        if (!m_read(m_name, at, std::max(size, more), &m_text) || m_text.size() < size) {
            m_text.clear();
            return false;
        }
    }
    *out = std::string_view(m_text).substr(at - m_at, size);
    return true;
}

// ---- Index

bool isBefore(std::string_view path, std::string_view other)
{
    const auto weight = [](char c) { return c == '/' ? -1 : int(static_cast<unsigned char>(c)); };
    return std::lexicographical_compare(path.begin(), path.end(), other.begin(), other.end(),
                                        [&](char a, char b) { return weight(a) < weight(b); });
}

Index::Index(Kind kind, ReadPart read) : m_kind(kind), m_read(read), m_window(std::move(read), indexName(kind)) {}

bool Index::open()
{
    const std::string name = indexName(m_kind), data = dataName(m_kind);
    Bytes text;
    m_folders.clear();
    m_window = Window(m_read, name);
    return m_read(name, 0, IndexHead::Size, &text) && parseIndexHead(text, &m_head) && m_read(name, m_head.sumAt(), IdSize, &text)
           && m_read(data, 0, DataHead::Size, &text) && DataHead::id(text) == m_head.data
           && m_read(data, m_head.used - 1, 1, &text); // all is there
}

bool Index::loadFolders()
{
    m_folders.clear();
    if (!m_read(indexName(m_kind), IndexHead::Size, m_head.folderBytes, &m_text) || m_text.size() != m_head.folderBytes)
        return false;
    Parts parts(m_text);
    m_folders.reserve(m_head.folders);
    std::uint64_t at = 0, files = 0;
    for (std::uint32_t i = 0; i < m_head.folders; ++i) {
        Folder folder;
        folder.at = std::uint32_t(at);
        folder.bytes = parts.number();
        const std::uint32_t count = parts.number();
        folder.count = count & ~(Partial | Empty);
        folder.isComplete = !(count & Partial);
        folder.hasContent = !(count & Empty);
        folder.id = parts.text(IdSize);
        folder.path = parts.text(parts.number(2));
        at += folder.bytes;
        files += folder.count;
        if (!parts.isGood() || folder.bytes > MaxTable || at > m_head.fileBytes || files > m_head.files
            || (i > 0 && !isBefore(m_folders.back().path, folder.path)))
            break;
        m_folders.push_back(folder);
    }
    const bool good = m_folders.size() == m_head.folders && parts.left() == 0 && at == m_head.fileBytes && files == m_head.files;
    if (!good)
        m_folders.clear();
    return good;
}

const Index::Folder *Index::folder(std::string_view path) const
{
    const auto it = std::lower_bound(m_folders.begin(), m_folders.end(), path,
                                     [](const Folder &folder, std::string_view p) { return isBefore(folder.path, p); });
    return it != m_folders.end() && it->path == path ? &*it : nullptr;
}

bool Index::parse(const Folder &folder, std::string_view text, const Take &take) const
{
    Parts parts(text);
    std::string_view last;
    for (std::uint32_t i = 0; i < folder.count; ++i) {
        File file;
        file.at = parts.number();
        const std::uint32_t size = parts.number();
        file.size = size & ~(Packed | Old);
        file.isPacked = size & Packed;
        file.isOld = size & Old;
        file.id = parts.text(IdSize);
        file.uid = m_kind == Kind::Bambu ? parts.number() : 0;
        file.name = parts.text(parts.number(1));
        const bool fits = file.at == 0
                          || (file.at >= DataHead::Size && file.at <= m_head.used && file.size <= m_head.used - file.at);
        const bool isMissing = file.at == 0 || file.isOld;
        if (!parts.isGood() || !fits || (isMissing && folder.isComplete) || file.name <= last)
            return false;
        last = file.name;
        if (!take(file))
            return true;
    }
    return parts.left() == 0;
}

bool Index::raw(const Folder &folder, std::string_view *out) const
{
    const std::size_t rest = m_head.fileBytes - folder.at; // the next folders'
    return m_window.get(m_head.filesAt() + folder.at, folder.bytes, std::min(rest, PieceBytes), out);
}

bool Index::files(const Folder &folder, const Take &take) const
{
    std::string_view text;
    return raw(folder, &text) && parse(folder, text, take);
}

bool Index::files(const Folder &folder, Bytes *text, std::vector<File> *out) const
{
    std::string_view found;
    if (!raw(folder, &found))
        return false;
    *text = found;
    out->clear();
    out->reserve(folder.count);
    return parse(folder, *text, [out](const File &file) {
        if (file.at != 0)
            out->push_back(file);
        return true;
    });
}

bool Index::all(const std::function<void(const Folder &folder, const File &file)> &take) const
{
    Sha1 sum;
    sum.add(m_head.text());
    sum.add(m_text);
    std::string_view text;
    for (const Folder &folder : m_folders) {
        if (!raw(folder, &text))
            return false;
        sum.add(text);
        if (!parse(folder, text, [&](const File &file) { return take(folder, file), true; }))
            return false;
    }
    for (std::size_t at = m_head.uidsAt(), size = 0; at < m_head.sumAt(); at += size) {
        size = std::min(m_head.sumAt() - at, PieceBytes);
        if (!m_window.get(at, size, size, &text))
            return false;
        sum.add(text);
    }
    const Sha1::Sum found = sum.result();
    return m_window.get(m_head.sumAt(), IdSize, IdSize, &text) && text == std::string_view(found.data(), found.size());
}

void Index::put(const File &file, bool hasUid, std::string *out)
{
    put32(file.at, out);
    put32(file.size | (file.isPacked ? Packed : 0) | (file.isOld ? Old : 0), out);
    *out += file.id;
    if (hasUid)
        put32(file.uid, out);
    *out += char(file.name.size());
    *out += file.name;
}

std::size_t Index::sizeOf(std::size_t name, bool hasUid)
{
    return 4 + 4 + IdSize + (hasUid ? 4 : 0) + 1 + name;
}

void Index::put(const Folder &folder, std::string *out)
{
    put32(folder.bytes, out);
    put32(folder.count | (folder.isComplete ? 0 : Partial) | (folder.hasContent ? 0 : Empty), out);
    *out += folder.id;
    *out += char(folder.path.size() & 0xFF);
    *out += char(folder.path.size() >> 8);
    *out += folder.path;
}

void Index::put(std::uint32_t uid, std::uint32_t at, std::string *out)
{
    put32(uid, out);
    put32(at, out);
}

// ---- Reader

Reader::Reader(Kind kind, ReadPart read, NewUnpacker unpacker)
    : m_kind(kind), m_read(read), m_newUnpacker(std::move(unpacker)), m_index(kind, read),
      m_data(std::move(read), dataName(kind))
{
}

bool Reader::open()
{
    m_loaded = false;
    m_folders.clear();
    m_data = Window(m_read, dataName(m_kind));
    return m_index.open();
}

bool Reader::load() const
{
    if (!m_loaded) {
        m_loaded = m_index.loadFolders();
        for (const Index::Folder &folder : m_index.folders()) {
            if (folder.hasContent)
                m_folders.emplace_back(folder.path);
        }
    }
    return m_loaded;
}

const std::vector<std::string> &Reader::folders() const
{
    load();
    return m_folders;
}

bool Reader::content(const Index::File &file, const Piece &take) const
{
    if (!file.isPacked && file.size <= MaxPiece) {
        std::string_view text;
        return m_data.get(file.at, file.size, file.size, &text) && (take(text.data(), text.size()), true);
    }
    const std::unique_ptr<Unpacker> unpacker = file.isPacked ? m_newUnpacker() : nullptr;
    bool enough = false;
    const auto some = [&](const char *data, std::size_t size) {
        enough = enough || !take(data, size);
        return !enough;
    };
    if (unpacker)
        unpacker->start(Unpacker::Format::Gzip, some);
    Bytes text;
    for (std::size_t done = 0; done < file.size && !enough; done += text.size()) {
        const std::size_t size = std::min<std::size_t>(file.size - done, PieceBytes);
        if (!m_read(dataName(m_kind), file.at + done, size, &text) || text.size() != size)
            return false;
        if (!(unpacker ? unpacker->feed(text.data(), size) : some(text.data(), size)) && !enough)
            return false;
    }
    return enough || !unpacker || unpacker->isComplete();
}

bool Reader::each(std::string_view path, const Take &take) const
{
    if (!load())
        return false;
    const Index::Folder *folder = m_index.folder(path);
    if (!folder)
        return true; // nothing there
    Bytes text; // take may read others
    std::vector<Index::File> files;
    if (!m_index.files(*folder, &text, &files))
        return false;
    std::size_t next = 0, end = 0; // files one after another
    std::size_t ahead = FirstBytes; // more with every file: take may stop
    for (std::size_t i = 0; i < files.size(); ++i, ahead = std::min(2 * ahead, MaxPiece)) {
        const Index::File &file = files[i];
        if (i >= next) {
            // Goes on where the last folder ended
            const bool goesOn = file.at == m_data.end();
            end = goesOn ? std::min<std::size_t>(file.at + PieceBytes, m_index.head().used) : 0;
            ahead = goesOn ? MaxPiece : ahead;
            std::size_t behind = file.at + file.size;
            for (next = i + 1; next < files.size() && files[next].at == behind; ++next)
                behind += files[next].size;
            end = std::max(end, behind);
        }
        std::string content;
        if (file.isPacked) {
            const auto add = [&content](const char *data, std::size_t size) {
                if (size > MaxUnpacked - content.size())
                    return false;
                content.append(data, size);
                return true;
            };
            if (!this->content(file, add))
                return false;
        } else {
            std::string_view found;
            if (!m_data.get(file.at, file.size, std::min<std::size_t>(end - file.at, ahead), &found))
                return false;
            content = found;
        }
        if (!take(file.name, &content))
            break;
    }
    return true;
}

bool Reader::read(std::string_view path, const Piece &take) const
{
    const std::size_t slash = path.rfind('/');
    if (slash == std::string_view::npos || !load())
        return false;
    const Index::Folder *folder = m_index.folder(path.substr(0, slash));
    Index::File found;
    if (!folder || !m_index.files(*folder, [&](const Index::File &file) {
            if (file.name == path.substr(slash + 1))
                found = file;
            return found.at == 0;
        }))
        return false;
    return found.at != 0 && content(found, take);
}

bambu::Found Reader::find(const std::string &uid, bambu::Dump *dump) const
{
    using bambu::Found;
    Bytes wanted, text;
    if (m_kind != Kind::Bambu || !bambu::isCloneUid(uid) || !fromHex(uid, &wanted))
        return Found::None;
    std::uint32_t number = 0;
    for (const char c : wanted)
        number = number << 8 | static_cast<unsigned char>(c);
    // The first that is not smaller
    std::size_t from = 0, to = m_index.head().uids;
    const std::string name = indexName(m_kind);
    while (from < to) {
        const std::size_t middle = from + (to - from) / 2;
        if (!m_read(name, m_index.head().uidsAt() + middle * UidEntry, UidEntry, &text))
            return Found::Kept;
        Parts(text).number() < number ? from = middle + 1 : to = middle;
    }
    if (from == m_index.head().uids)
        return Found::None;
    if (!m_read(name, m_index.head().uidsAt() + from * UidEntry, UidEntry, &text))
        return Found::Kept;
    Parts parts(text);
    if (parts.number() != number)
        return Found::None;
    bambu::Dump found;
    found.uid = toHex(wanted);
    if (!m_read(dataName(m_kind), parts.number(), bambu::Dump::BlockCount * bambu::Dump::BlockSize, &found.data)
        || !found.isValid() || found.data.compare(0, wanted.size(), wanted) != 0)
        return Found::Kept;
    *dump = std::move(found);
    return Found::Dump;
}

} // namespace osc::originals
#endif // OSC_DATA_PROJECTS

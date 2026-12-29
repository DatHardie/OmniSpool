#include "OscDatabase.h"
#include "OscBambuPack.h"
#include "OscOnline.h"
#include "OscOriginalsUpdate.h"
#include "OscStrings.h"

#include <algorithm>
#include <utility>

namespace osc::database {
namespace {

struct Names
{
    const char *name, *title, *file;
};

const Names &names(Kind kind)
{
    static constexpr Names All[] = {
        {"openspool", "OpenSpool", "filament_db.json"},
        {"openprinttag", "OpenPrintTag", "openprinttag_db.json"},
        {"tigertag", "TigerTag", "tigertag/index.tsv"},
        {"bambu", "Bambu Lab", "bambu_dumps.bin"},
    };
    return All[static_cast<int>(kind)];
}

bool isDate(std::string_view text)
{
    return text.size() >= 10 && text.size() <= 32 && text[4] == '-' && text[7] == '-'
           && std::all_of(text.begin(), text.end(), [](char c) {
                  return (c >= '0' && c <= '9') || c == '-' || c == ':' || c == '.' || c == 'T' || c == 'Z';
              });
}

} // namespace

const char *name(Kind kind)
{
    return names(kind).name;
}

const char *title(Kind kind)
{
    return names(kind).title;
}

const char *fileName(Kind kind)
{
    return names(kind).file;
}

bool kindFrom(std::string_view name, Kind *out)
{
    for (const Kind kind : Kinds) {
        if (name == names(kind).name) {
            *out = kind;
            return true;
        }
    }
    return false;
}

bool isDataFile(std::string_view path)
{
#if OSC_DATA_PROJECTS
    for (const Kind kind : Kinds) {
        if (path == originals::dataName(kind) || path == originals::indexName(kind))
            return true;
    }
#endif
    return false;
}

std::string dateFrom(Kind kind, std::string_view head)
{
    std::string date;
    if (kind == Kind::Bambu) {
        bambu::PackHead pack;
        if (bambu::parsePackHead(head, &pack))
            date = pack.date;
    } else if (kind == Kind::TigerTag) {
        // First line: tigertag, version, date
        const std::string_view line = head.substr(0, head.find('\n'));
        const std::size_t tab = line.rfind('\t');
        if (line.substr(0, 9) == "tigertag\t" && tab != std::string_view::npos)
            date = std::string(line.substr(tab + 1));
    } else {
        constexpr std::string_view key = "\"updated\":";
        const std::size_t at = head.find(key);
        const std::size_t from = at == std::string_view::npos ? at : head.find('"', at + key.size());
        const std::size_t end = from == std::string_view::npos ? from : head.find('"', from + 1);
        if (end != std::string_view::npos)
            date = std::string(head.substr(from + 1, end - from - 1));
    }
    return isDate(date) ? date : std::string();
}

// ---- Loader

Loader::Next Loader::failed(const char *code)
{
    Next next;
    next.code = code;
    next.message = next.code == "save_failed" ? OSC_TR("Database", "The data could not be saved.")
                   : next.code == "no_memory" ? onlineText(Online::NoMemory)
                                              : OSC_TR("Database", "The data on the internet is incomplete. Try again later.");
    return next;
}

#if OSC_DATA_PROJECTS
std::unique_ptr<Loader> makeOriginalsLoader(Kind kind, Loader::Store store, std::unique_ptr<Unpacker> unpacker,
                                            std::string have, Bytes id)
{
    return std::make_unique<originals::Update>(kind, std::move(store), std::move(unpacker), std::move(have), std::move(id));
}
#endif

#if OSC_DATA_BRANCH
std::unique_ptr<Loader> makeLoader(Kind kind, JsonParser parse, Loader::Store store, std::string have,
                                   tigerdb::Tables tiger, Origin origin)
{
    if (origin == Origin::Projects) {
        if (kind == Kind::TigerTag)
            return std::make_unique<tigerdb::Update>(std::move(parse), std::move(store), std::move(tiger));
        static constexpr Project OpenSpool{"Donkie/SpoolmanDB/tar.gz/refs/heads/main", 120156, 60000, openSpoolConverter},
            OpenPrintTag{"OpenPrintTag/openprinttag-database/tar.gz/refs/heads/main", 2716869, 500000, openPrintTagConverter},
            Bambu{"queengooborg/Bambu-Lab-RFID-Library/tar.gz/refs/heads/main", 28512738, 2500000, bambuConverter};
        return std::make_unique<ProjectUpdate>(kind == Kind::OpenSpool      ? OpenSpool
                                               : kind == Kind::OpenPrintTag ? OpenPrintTag
                                                                            : Bambu,
                                               fileName(kind), std::move(store), std::move(have));
    }
    if (kind == Kind::TigerTag && !(tiger.isValid() && tigerdb::hasBrandFiles(tiger, store.exists)))
        have.clear(); // loads all again
    return std::make_unique<Update>(kind, std::move(parse), std::move(store), std::move(have));
}

// ---- Update

namespace {

constexpr std::size_t MaxIndex = 16 * 1024;

// No path, no other server
bool isPlainName(const std::string &file)
{
    return !file.empty() && file.size() <= 80 && file[0] != '.' && std::all_of(file.begin(), file.end(), [](char c) {
        return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || c == '_' || c == '-' || c == '.';
    });
}

} // namespace

Update::Update(Kind kind, JsonParser parse, Store store, std::string have)
    : m_kind(kind), m_parse(std::move(parse)), m_store(std::move(store)), m_have(std::move(have))
{
}

Update::Next Update::fail(const char *code)
{
    m_state = State::Idle;
    return failed(code);
}

Update::Next Update::start()
{
    m_state = State::Index;
    m_text.clear();
    m_size = 0;
    m_expected = MaxIndex;
    m_tooLong = m_saveFailed = m_changed = false;
    Next next;
    next.kind = Next::Kind::Fetch;
    next.url = std::string(SourceUrl) + "index.json";
    return next;
}

bool Update::data(const char *data, std::size_t size)
{
    if (m_state == State::Idle || size > m_expected - m_size) {
        m_tooLong = true;
        return false;
    }
    m_size += size;
    if (m_state == State::Index) {
        m_text.append(data, size);
        return true;
    }
    m_hash.add({data, size});
    if (m_files) {
        const bool good = m_files->feed({data, size});
        m_saveFailed = m_files->notSaved();
        m_tooLong = !good; // or damaged
        return good;
    }
    m_saveFailed = !m_store.write({data, size});
    return !m_saveFailed;
}

Update::Next Update::fetched()
{
    const State state = std::exchange(m_state, State::Idle);
    if (state == State::Idle)
        return {};
    if (m_saveFailed)
        return fail("save_failed");
    if (m_tooLong)
        return fail("bad_reply");
    Next next;
    if (state == State::File) {
        if (m_size != m_expected || !equalNoCase(toHex(m_hash.result()), m_sha256) || (m_files && !m_files->isComplete()))
            return fail("bad_reply");
        if (!m_store.commit())
            return fail("save_failed");
        m_changed = true;
        next.kind = Next::Kind::Finished;
        return next;
    }
    JsonObject entry;
    if (!m_parse(tigerdb::memberText(m_text, name(m_kind)), &entry))
        return fail("bad_reply");
    const std::string file = stringAt(entry, "file");
    const int packed = intAt(entry, "packed"), size = intAt(entry, "size");
    m_date = stringAt(entry, "date");
    m_sha256 = stringAt(entry, "sha256");
    if (!isPlainName(file) || !isDate(m_date) || m_sha256.size() != 64 || packed <= 0 || size <= 0
        || std::size_t(packed) > MaxFile || std::size_t(size) > MaxFile)
        return fail("bad_reply");
    if (!m_have.empty() && m_date <= m_have) {
        m_date = m_have;
        next.kind = Next::Kind::Finished;
        return next;
    }
    m_files = m_kind == Kind::TigerTag ? std::make_unique<tigerdb::PackReader>(m_store) : nullptr;
    if (!m_files && !m_store.begin(fileName(m_kind)))
        return fail("save_failed");
    m_state = State::File;
    m_size = 0;
    m_expected = std::size_t(size);
    m_hash = {};
    next.kind = Next::Kind::Fetch;
    next.url = SourceUrl + file;
    next.packed = Next::Packed::Zlib;
    next.bytes = next.total = std::size_t(packed);
    return next;
}

#endif // OSC_DATA_BRANCH

Text statusText(int status)
{
    // GitHub's limit for single files
    return status == 429 ? OSC_TR("Database", "too many downloads, try again later") : Text("", "HTTP %1").arg(status);
}

// ---- TimeLeft

void TimeLeft::start(std::int64_t nowMs)
{
    m_start = nowMs;
    m_seconds = -1;
}

void TimeLeft::update(std::size_t done, std::size_t total, std::int64_t nowMs)
{
    constexpr std::int64_t FirstMs = 2000; // earlier it jumps
    const std::int64_t took = nowMs - m_start;
    if (took < FirstMs || done == 0 || total == 0)
        return;
    const double left = done < total ? double(total - done) * double(took) / double(done) / 1000 : 0;
    m_seconds = int(std::min(left, 86400.0) + 0.5);
}

Text TimeLeft::text() const
{
    if (m_seconds < 0)
        return {};
    if (m_seconds < 60)
        return OSC_TR("Database", "about %1 s left").arg(std::max((m_seconds + 4) / 5 * 5, 5));
    return OSC_TR("Database", "about %1 min left").arg((m_seconds + 30) / 60);
}

} // namespace osc::database

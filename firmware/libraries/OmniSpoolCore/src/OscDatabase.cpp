#include "OscDatabase.h"
#include "OscBambuPack.h"
#include "OscStrings.h"

#include <algorithm>
#include <utility>

namespace osc::database {
namespace {

constexpr std::size_t MaxIndex = 16 * 1024;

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

// No path, no other server
bool isPlainName(const std::string &file)
{
    return !file.empty() && file.size() <= 80 && file[0] != '.' && std::all_of(file.begin(), file.end(), [](char c) {
        return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || c == '_' || c == '-' || c == '.';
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
    for (const Kind kind : Kinds) {
        if (path == names(kind).file)
            return true;
    }
    constexpr std::string_view dir = "tigertag/", end = ".tsv";
    if (path.size() <= dir.size() + end.size() || path.substr(0, dir.size()) != dir
        || path.substr(path.size() - end.size()) != end)
        return false;
    const std::string_view brand = path.substr(dir.size(), path.size() - dir.size() - end.size());
    return brand.size() <= 5 && std::all_of(brand.begin(), brand.end(), [](char c) { return c >= '0' && c <= '9'; });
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

// ---- Update

Update::Update(Kind kind, JsonParser parse, Store store, std::string have)
    : m_kind(kind), m_parse(std::move(parse)), m_store(std::move(store)), m_have(std::move(have))
{
}

Update::Next Update::fail(const char *code)
{
    m_state = State::Idle;
    Next next;
    next.code = code;
    next.message = code == std::string_view("save_failed")
                       ? OSC_TR("Database", "The data could not be saved.")
                       : OSC_TR("Database", "The data on the internet is incomplete. Try again later.");
    return next;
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
        if (m_size != m_expected || !equalNoCase(toHex(m_hash.result()), m_sha256))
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
    if (!m_store.begin(fileName(m_kind)))
        return fail("save_failed");
    m_state = State::File;
    m_size = 0;
    m_expected = std::size_t(size);
    m_hash = {};
    next.kind = Next::Kind::Fetch;
    next.url = SourceUrl + file;
    next.packed = true;
    next.bytes = next.total = std::size_t(packed);
    return next;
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

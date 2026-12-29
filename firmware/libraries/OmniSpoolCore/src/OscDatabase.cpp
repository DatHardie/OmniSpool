#include "OscDatabase.h"
#include "OscOnline.h"
#include "OscOriginalsUpdate.h"

#include <algorithm>
#include <utility>

namespace osc::database {
namespace {

struct Names
{
    const char *name, *title;
};

const Names &names(Kind kind)
{
    static constexpr Names All[] = {
        {"openspool", "OpenSpool"},
        {"openprinttag", "OpenPrintTag"},
        {"tigertag", "TigerTag"},
        {"bambu", "Bambu Lab"},
    };
    return All[static_cast<int>(kind)];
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
        if (path == originals::dataName(kind) || path == originals::indexName(kind))
            return true;
    }
    return false;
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

std::unique_ptr<Loader> makeOriginalsLoader(Kind kind, Loader::Store store, std::unique_ptr<Unpacker> unpacker,
                                            std::string have, Bytes id, std::string commit)
{
    return std::make_unique<originals::Update>(kind, std::move(store), std::move(unpacker), std::move(have), std::move(id),
                                               std::move(commit));
}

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

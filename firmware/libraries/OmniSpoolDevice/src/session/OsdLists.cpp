#include "OsdLists.h"

#include <algorithm>
#include <utility>

namespace osd {

namespace {

constexpr std::size_t PieceBytes = 32 * 1024;
constexpr std::size_t MaxBrand = 512 * 1024; // 127 KB in 2026

std::string pathOf(osc::database::Kind kind)
{
    return dataPath(osc::database::fileName(kind));
}

} // namespace

Lists::Lists(Storage storage, Memory memory) : m_storage(std::move(storage)), m_memory(std::move(memory))
{
}

const filaments::Table &Lists::table(Kind kind) const
{
    if (list(kind).builder)
        return list(kind).table;
    return kind == Kind::OpenPrintTag ? table(Kind::OpenSpool) : filaments::shipped();
}

std::string Lists::date(Kind kind) const
{
    const std::string date = dataDate(m_storage, kind);
    return date == list(kind).damaged ? std::string() : date;
}

void Lists::changed()
{
    for (List &l : m_lists)
        l.date = l.damaged = {};
}

bool Lists::prepare(Kind kind)
{
    if (m_storage.state() != Storage::State::Ready) {
        m_job.reset(); // what was read stays
        return true;
    }
    const std::string found = date(kind);
    if (found.empty() || (kind == Kind::OpenSpool && found <= filaments::shippedDate())) {
        list(kind) = {{}, list(kind).damaged, nullptr, {}};
        if (kind == Kind::OpenPrintTag)
            return prepare(Kind::OpenSpool);
        m_job.reset();
        return true;
    }
    if (list(kind).builder && list(kind).date == found) {
        m_job.reset();
        return true;
    }
    if (m_job && m_job->kind == kind && m_job->date == found)
        return false; // goes on
    m_job.reset();
    const std::shared_ptr<void> held = m_memory ? m_memory() : nullptr;
    auto job = std::make_unique<Job>();
    job->kind = kind;
    job->date = found;
    job->builder = std::make_unique<filaments::Builder>();
    job->makers = std::make_unique<osc::JsonList>(MaxBrand, [builder = job->builder.get()](const std::string &json) {
        filaments::Brand brand;
        return filaments::parseBrand(json, &brand) && builder->add(brand);
    });
    m_job = std::move(job);
    return false;
}

// false: damaged
bool Lists::readPiece()
{
    osc::Bytes piece;
    if (m_storage.part(pathOf(m_job->kind), m_job->at, PieceBytes, &piece) != Storage::Read::Ok || piece.empty())
        return false;
    std::size_t from = 0;
    if (m_job->at == 0) {
        constexpr std::string_view Key = "\"manufacturers\":";
        from = piece.find(Key);
        if (from == std::string::npos)
            return false;
        from += Key.size();
    }
    m_job->at += piece.size();
    // The rest of the file is no list
    while (from < piece.size() && !m_job->makers->isComplete()) {
        const std::size_t end = std::min(piece.find(']', from), piece.size() - 1) + 1;
        if (!m_job->makers->feed(piece.data() + from, end - from))
            return false;
        from = end;
    }
    return true;
}

void Lists::tick()
{
    if (!m_job)
        return;
    const std::shared_ptr<void> held = m_memory ? m_memory() : nullptr;
    const bool good = readPiece();
    if (good && !m_job->makers->isComplete())
        return;
    const std::unique_ptr<Job> job = std::move(m_job);
    // Replaced or gone while it was read
    if (date(job->kind) != job->date) {
        prepare(job->kind);
        return;
    }
    const filaments::Table table = job->builder->table();
    if (good && table.colorCount > 0) {
        list(job->kind) = {job->date, {}, std::move(job->builder), table};
        return;
    }
    // No card: not the fault of the file
    if (m_storage.state() == Storage::State::Ready)
        list(job->kind).damaged = job->date;
    if (job->kind == Kind::OpenPrintTag)
        prepare(Kind::OpenSpool);
}

} // namespace osd

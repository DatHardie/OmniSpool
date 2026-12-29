#include "OsdLists.h"

#include <utility>

namespace osd {

namespace {

constexpr int StepsPerTick = 4; // see osc::makers::List

} // namespace

const filaments::Table &Lists::table(Kind kind) const
{
    if (list(kind).builder)
        return list(kind).table;
    return kind == Kind::OpenPrintTag ? table(Kind::OpenSpool) : filaments::shipped();
}

DataState Lists::state(Kind kind) const
{
    const osc::Bytes &damaged = list(kind).damaged;
    if (!damaged.empty() && m_originals.mark(kind) == damaged)
        return {};
    return dataState(m_originals.storage, kind);
}

void Lists::changed()
{
    for (List &l : m_lists)
        l.mark = l.damaged = {};
}

bool Lists::prepare(Kind kind, const std::string &maker)
{
    m_job.reset();
    if (m_originals.storage.state() != Storage::State::Ready) {
        for (List &l : m_lists)
            l = {}; // the built-in one has all materials
        return true;
    }
    const std::shared_ptr<void> held = m_originals.held();
    List &l = list(kind);
    const osc::Bytes found = m_originals.mark(kind);
    if (found.empty() || found != l.mark) {
        l = {found, l.damaged, nullptr, nullptr, -1, nullptr, {}};
        if (!found.empty() && found != l.damaged)
            l.files = m_originals.open(kind);
        if (l.files && (kind == Kind::OpenPrintTag || l.files->date() > filaments::shippedDate()))
            l.makers = std::make_unique<osc::makers::List>(
                kind == Kind::OpenPrintTag ? osc::makers::Source::OpenPrintTag : osc::makers::Source::SpoolmanDb, *l.files);
    }
    if (l.makers)
        return open({kind, maker});
    return kind == Kind::OpenSpool || prepare(Kind::OpenSpool, maker);
}

bool Lists::open(Job job)
{
    List &l = list(job.kind);
    if (l.builder) {
        job.index = job.maker.empty() ? -1 : filaments::findMaker(l.table, job.maker);
        if (job.index < 0 || job.index == l.opened)
            return true;
        l.makers->open(static_cast<std::size_t>(job.index));
    }
    m_job = std::make_unique<Job>(std::move(job));
    return false;
}

// false: no makers, or they do not fit
bool Lists::build(List *list, int maker)
{
    auto builder = std::make_unique<filaments::Builder>();
    bool fits = !list->makers->names().empty();
    for (int i = 0; fits && i < static_cast<int>(list->makers->names().size()); ++i) {
        filaments::Brand name;
        name.name = list->makers->names()[static_cast<std::size_t>(i)];
        fits = builder->add(i == maker ? list->makers->maker() : name);
    }
    if (!fits)
        return false;
    list->opened = maker;
    list->table = builder->table();
    list->builder = std::move(builder);
    return true;
}

void Lists::tick()
{
    using Step = osc::makers::List::Step;
    if (!m_job)
        return;
    const std::shared_ptr<void> held = m_originals.held();
    List &l = list(m_job->kind);
    Step step = Step::More;
    for (int i = 0; i < StepsPerTick && step == Step::More; ++i)
        step = l.makers->step();
    if (step == Step::More)
        return;
    const std::unique_ptr<Job> job = std::move(m_job);
    // Replaced or gone while it was read
    if (l.mark.empty() || m_originals.mark(job->kind) != l.mark) {
        l.mark.clear();
        prepare(job->kind, job->maker);
        return;
    }
    if (step == Step::Done && build(&l, job->index)) {
        open({job->kind, job->maker}); // the maker, if only names were read
        return;
    }
    l.damaged = std::exchange(l.mark, {});
    prepare(job->kind, job->maker); // without the damaged one
}

} // namespace osd

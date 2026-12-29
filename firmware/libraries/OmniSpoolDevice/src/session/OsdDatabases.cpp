#include "OsdDatabases.h"

#include "OsdUpdate.h"

#include <algorithm>
#include <memory>
#include <utility>

namespace osd {

namespace {

using osc::database::Loader;
using Next = Loader::Next;

constexpr std::size_t SoonFiles = 8; // enough for all connections

// Files as Loader sees them
Loader::Store storeFor(const Storage &storage, bool *full)
{
    const auto good = [full](Storage::Written written) {
        *full = *full || written == Storage::Written::Full;
        return written == Storage::Written::Ok;
    };
    Loader::Store store;
    store.begin = [&storage, good](const std::string &name) { return good(storage.begin(dataPath(name))); };
    store.extend = [&storage, good](const std::string &name, std::size_t at) { return good(storage.extend(dataPath(name), at)); };
    store.write = [&storage, good](std::string_view data) { return good(storage.add(data.data(), data.size())); };
    store.commit = [&storage, good] { return good(storage.commit()); };
    store.read = partsOf(storage);
    return store;
}

// Empty: finished; stopped: before the rest
osc::Text run(Loader *update, DataKind kind, const DataSource &source, const std::function<void()> &stopped)
{
    Next next = update->start();
    while (next.kind == Next::Kind::Fetch || next.kind == Next::Kind::Work) {
        std::size_t got = 0;
        int status = 200;
        osc::Text error;
        source.loaded({kind, next.done, next.total});
        if (next.kind == Next::Kind::Fetch && source.soon) {
            std::vector<Next> files = update->ahead(SoonFiles);
            files.insert(files.begin(), next);
            source.soon(files);
        }
        if (next.kind == Next::Kind::Work)
            source.rest();
        else
            error = source.get(
                next, [update](const char *data, std::size_t size) { return update->data(data, size); },
                [&](std::size_t size) {
                    got += size;
                    if (next.total)
                        source.loaded({kind, next.doneAt(got), next.total});
                },
                &status);
        if (source.stop() || !error.isEmpty() || status != 200) {
            stopped();
            return OSC_TR("TigerTagDb", "Download failed: %1").arg(error.isEmpty() ? osc::database::statusText(status) : error);
        }
        next = update->fetched();
    }
    if (next.kind != Next::Kind::Failed)
        return {};
    stopped();
    return next.message;
}

osc::Text loadOne(const Storage &storage, DataKind kind, const DataSource &source, bool *changed)
{
    bool full = false;
    const std::unique_ptr<Loader> update =
        osc::database::makeOriginalsLoader(kind, storeFor(storage, &full), source.unpacker(), builtInDate(kind),
                                           source.random(osc::originals::DataHead::IdSize));
    const osc::Text error = run(update.get(), kind, source, [&] {
        update->keep(); // the next time goes on from here
        storage.drop();
    });
    *changed = update->changed();
    return full ? OSC_TR("OsdTiger", "The microSD card is full.") : error;
}

bool isSame(const osc::Text &a, const osc::Text &b)
{
    return a.render() == b.render();
}

} // namespace

DataReply loadData(const Storage &storage, const DataJob &job, const DataSource &source)
{
    DataReply reply;
    for (const DataKind kind : job) {
        bool changed = false;
        const osc::Text error = loadOne(storage, kind, source, &changed);
        reply.changed = reply.changed || changed;
        if (source.stop())
            break;
        if (error.isEmpty())
            continue;
        const auto same = std::find_if(reply.failed.begin(), reply.failed.end(),
                                       [&error](const DataReply::Failed &f) { return isSame(f.error, error); });
        if (same != reply.failed.end())
            same->kinds.push_back(kind);
        else
            reply.failed.push_back({{kind}, error});
    }
    return reply;
}

// ---- Databases

std::string builtInDate(DataKind kind)
{
    return kind == DataKind::OpenSpool ? filaments::shippedDate() : "";
}

void Databases::look()
{
    m_tiger->load();
    const auto set = [this](DataKind kind, DataState state) {
        if (m_damaged[static_cast<std::size_t>(kind)])
            state = {};
        m_entries[static_cast<std::size_t>(kind)] = {std::move(state.date), false, state.isComplete};
    };
    set(DataKind::OpenPrintTag, m_lists->state(DataKind::OpenPrintTag));
    DataState tiger = dataState(m_storage, DataKind::TigerTag);
    if (tiger.isComplete && !m_tiger->hasProducts())
        tiger = {}; // damaged
    set(DataKind::TigerTag, std::move(tiger));
    set(DataKind::Bambu, dataState(m_storage, DataKind::Bambu));
    DataState list = m_lists->state(DataKind::OpenSpool);
    const std::string builtIn = builtInDate(DataKind::OpenSpool);
    if (list.date > builtIn)
        set(DataKind::OpenSpool, std::move(list));
    else
        m_entries[static_cast<std::size_t>(DataKind::OpenSpool)] = {builtIn, true, true};
    for (const DataKind kind : osc::database::Kinds)
        m_unusable[static_cast<std::size_t>(kind)] = dataState(m_storage, kind).date > entry(kind).date;
}

void Databases::setDamaged(DataKind kind)
{
    m_damaged[static_cast<std::size_t>(kind)] = true;
    look();
    ++m_revision;
}

// After changes on the card
void Databases::reload()
{
    m_lists->changed();
    m_damaged = {};
    look();
    ++m_revision;
}

void Databases::to(DataView::State state)
{
    m_view.state = state;
    ++m_revision;
}

void Databases::fail(const osc::Text &message)
{
    m_view.failed = {{{}, message}};
    to(DataView::State::Failed);
}

void Databases::start(std::vector<DataKind> kinds, bool online)
{
    if (m_view.state == DataView::State::Loading || m_view.state == DataView::State::FromPc)
        return;
    m_view = {};
    const osc::Text noCard = cardError(m_storage.state());
    if (!noCard.isEmpty())
        return fail(noCard);
    if (!online)
        return fail(osc::onlineText(osc::Online::NotConnected));
    if (m_port.busy())
        return fail(downloadStillEnds());
    look(); // the card may be another one
    for (const DataKind kind : kinds) {
        if (isDamaged(kind)) // else it counts as new
            m_storage.remove(dataPath(osc::originals::indexName(kind)));
    }
    m_view.progress.kind = kinds.front();
    to(DataView::State::Loading);
    m_port.start(std::move(kinds));
}

void Databases::cancel()
{
    if (m_view.state == DataView::State::Idle || m_view.state == DataView::State::FromPc)
        return;
    if (m_view.state == DataView::State::Loading) {
        m_port.abandon();
        m_ending = true;
    }
    m_view = {};
    to(DataView::State::Idle);
}

// The app sends one file after another
void Databases::takeFromPc(long long nowMs)
{
    const DataFromPc pc = m_port.fromPc();
    if (pc.runs || pc.begun != m_begun) {
        if (m_view.state != DataView::State::FromPc) {
            m_view = {};
            m_view.progress.kind = pc.progress.kind;
            to(DataView::State::FromPc);
        }
        if (pc.progress.kind != m_view.progress.kind)
            reload(); // of the one before
        if (pc.begun != m_begun)
            m_left.start(nowMs);
        m_begun = pc.begun;
        m_pcMs = nowMs;
        m_view.progress = pc.progress;
        m_left.update(pc.progress.done, pc.progress.total, nowMs);
        m_view.left = m_left.text();
    } else if (m_view.state == DataView::State::FromPc && nowMs - m_pcMs >= PauseMs) {
        // The data came without its index: not usable
        const bool usable = !dataState(m_storage, m_view.progress.kind).date.empty();
        m_view = {};
        m_view.changed = std::exchange(m_saved, pc.saved) != pc.saved && usable;
        reload();
        to(m_view.changed ? DataView::State::Done : DataView::State::Idle);
    }
}

void Databases::tick(long long nowMs)
{
    if (m_ending && !m_port.busy()) {
        m_ending = false;
        reload(); // what it left
    }
    if (m_view.state != DataView::State::Loading)
        return takeFromPc(nowMs);
    const DataProgress before = std::exchange(m_view.progress, m_port.progress());
    const DataProgress &now = m_view.progress;
    if (now.kind != before.kind)
        reload(); // of the one before
    if (now.kind != before.kind || now.total != before.total || now.done == 0) // nothing came yet
        m_left.start(nowMs);
    m_left.update(now.done, now.total, nowMs);
    m_view.left = m_left.text();
    DataReply reply;
    if (!m_port.next(&reply))
        return;
    m_view.changed = reply.changed;
    m_view.failed = std::move(reply.failed);
    reload(); // also after a part of it
    to(m_view.failed.empty() ? DataView::State::Done : DataView::State::Failed);
}

} // namespace osd

#include "OsdTiger.h"

#include <algorithm>
#include <utility>

namespace osd {

using osc::tigerdb::Product;
using osc::tigerdb::Tables;

namespace {

constexpr std::size_t MaxIndex = 256 * 1024; // 29 KB in 2026
constexpr std::size_t MaxLine = 4096;

std::string path(const std::string &name)
{
    return TigerData::Dir + ("/" + name);
}

Storage::Read pieces(const Storage &storage, const std::string &name,
                     const std::function<bool(const char *, std::size_t)> &take)
{
    const Storage::Read read = storage.pieces(path(name), take);
    const bool again = read == Storage::Read::Missing && storage.recover && storage.recover(path(name));
    return again ? storage.pieces(path(name), take) : read;
}

} // namespace

TigerData::TigerData(Storage storage, const char *builtIn, Memory memory)
    : m_storage(std::move(storage)), m_memory(std::move(memory))
{
    const std::shared_ptr<void> held = m_memory ? m_memory() : nullptr;
    if (!osc::tigerdb::parseTables(builtIn, &m_builtIn))
        m_builtIn = {};
}

void TigerData::load()
{
    m_card = {};
    if (m_storage.state() != Storage::State::Ready)
        return;
    const std::shared_ptr<void> held = m_memory ? m_memory() : nullptr;
    std::string text;
    const Storage::Read read = pieces(m_storage, osc::tigerdb::IndexName, [&](const char *data, std::size_t size) {
        text.append(data, size);
        return text.size() <= MaxIndex;
    });
    if (read != Storage::Read::Ok || text.size() > MaxIndex || !osc::tigerdb::parseTables(text, &m_card))
        m_card = {};
}

const Tables &TigerData::names() const
{
    return m_card.isValid() && m_card.date >= m_builtIn.date ? m_card : m_builtIn;
}

bool TigerData::each(std::uint16_t brand, const std::function<bool(const Product &)> &take) const
{
    if (m_storage.state() != Storage::State::Ready)
        return false;
    std::string line; // the end of a piece
    Product product;
    bool more = true;
    const Storage::Read read =
        pieces(m_storage, osc::tigerdb::fileName(brand), [&](const char *data, std::size_t size) {
            for (std::size_t at = 0; more && at < size;) {
                const char *const end = std::find(data + at, data + size, '\n');
                line.append(data + at, end);
                at = static_cast<std::size_t>(end - data) + 1;
                if (end == data + size)
                    break;
                if (osc::tigerdb::parseProduct(line, &product)) {
                    product.data.brand = brand;
                    more = take(product);
                }
                line.clear();
            }
            return more && line.size() < MaxLine;
        });
    return read == Storage::Read::Ok;
}

bool TigerData::find(std::uint16_t brand, std::uint32_t id, Product *product) const
{
    bool found = false;
    each(brand, [&](const Product &p) {
        if (p.id != id)
            return true;
        *product = p;
        found = true;
        return false;
    });
    return found;
}

TigerReply loadTiger(const Storage &storage, const Tables &current, const TigerSource &source)
{
    using Next = osc::tigerdb::Update::Next;
    TigerReply reply;
    osc::tigerdb::Update::Store store;
    bool full = false;
    store.exists = [&](const std::string &name) {
        return pieces(storage, name, [](const char *, std::size_t) { return false; }) == Storage::Read::Ok;
    };
    const auto good = [&](Storage::Written written) {
        full = full || written == Storage::Written::Full;
        return written == Storage::Written::Ok;
    };
    store.begin = [&](const std::string &name) { return good(storage.begin(path(name))); };
    store.write = [&](std::string_view data) { return good(storage.add(data.data(), data.size())); };
    store.commit = [&] { return good(storage.commit()); };
    osc::tigerdb::Update update(source.parse, std::move(store), current);
    const auto keep = [&] {
        if (storage.drop)
            storage.drop();
        update.keep(); // the next time goes on from here
    };
    Next next = update.start();
    while (next.kind == Next::Kind::Fetch) {
        std::size_t got = 0;
        int status = 0;
        source.loaded(next.done, next.total);
        const osc::Text error = source.get(
            next.url,
            [&](const char *data, std::size_t size) {
                got += size;
                if (next.total)
                    source.loaded(next.done + got, next.total);
                return update.data(data, size);
            },
            &status);
        if (source.stop() || !error.isEmpty() || status != 200) {
            keep();
            const osc::Text http = osc::Text("", "HTTP %1").arg(status);
            reply.error = OSC_TR("TigerTagDb", "Download failed: %1").arg(error.isEmpty() ? http : error);
            return reply;
        }
        next = update.fetched();
    }
    if (next.kind == Next::Kind::Failed) {
        keep();
        reply.error = full ? OSC_TR("OsdTiger", "The microSD card is full.") : next.message;
    }
    reply.changed = update.changed();
    return reply;
}

// ---- Update

void TigerUpdate::to(TigerView::State state)
{
    m_view.state = state;
    ++m_revision;
}

void TigerUpdate::fail(const osc::Text &message)
{
    m_view.message = message;
    to(TigerView::State::Failed);
}

void TigerUpdate::start(bool online)
{
    if (m_view.state == TigerView::State::Loading)
        return;
    m_view = {};
    const osc::Text noCard = cardError(m_data->state());
    if (!noCard.isEmpty())
        return fail(noCard);
    if (!online)
        return fail(osc::onlineText(osc::Online::NotConnected));
    if (m_port.busy())
        return fail(OSC_TR("OsdUpdate", "The last download still ends. Try again in a moment."));
    m_data->load();
    to(TigerView::State::Loading);
    m_port.start(m_data->card());
}

void TigerUpdate::cancel()
{
    if (m_view.state == TigerView::State::Idle)
        return;
    if (m_view.state == TigerView::State::Loading) {
        m_port.abandon();
        m_ending = true;
    }
    m_view = {};
    to(TigerView::State::Idle);
}

void TigerUpdate::tick()
{
    if (m_ending && !m_port.busy()) {
        m_ending = false;
        m_data->load(); // what it left
        ++m_revision;
    }
    if (m_view.state != TigerView::State::Loading)
        return;
    m_view.loaded = m_port.loaded(&m_view.size);
    TigerReply reply;
    if (!m_port.next(&reply))
        return;
    m_data->load(); // also after a part of it
    if (!reply.error.isEmpty())
        return fail(reply.error);
    m_view.changed = reply.changed;
    to(TigerView::State::Done);
}

} // namespace osd

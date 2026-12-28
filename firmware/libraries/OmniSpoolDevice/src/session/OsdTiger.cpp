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
    return recovering(storage, path(name), [&] { return storage.pieces(path(name), take); });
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

} // namespace osd

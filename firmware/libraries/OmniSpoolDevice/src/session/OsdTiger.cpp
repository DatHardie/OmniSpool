#include "OsdTiger.h"

#include <OscTigerSource.h>

#include <utility>

namespace osd {

using osc::tigerdb::Product;
using osc::tigerdb::Tables;

TigerData::TigerData(Originals originals, const char *builtIn) : m_originals(std::move(originals))
{
    const std::shared_ptr<void> held = m_originals.held();
    if (!osc::tigerdb::parseTables(builtIn, &m_builtIn))
        m_builtIn = {};
}

void TigerData::load()
{
    constexpr Originals::Kind Kind = Originals::Kind::TigerTag;
    const std::shared_ptr<void> held = m_originals.held();
    osc::Bytes mark = state() == Storage::State::Ready ? m_originals.mark(Kind) : osc::Bytes();
    if (!mark.empty() && mark == m_mark)
        return;
    m_card = {};
    m_files = mark.empty() ? nullptr : m_originals.open(Kind);
    const bool good = m_files && osc::tigerdb::readTables(*m_files, &m_card) && m_card.isValid();
    if (!good)
        m_card = {};
    m_mark = good ? std::move(mark) : osc::Bytes();
}

const Tables &TigerData::names() const
{
    return m_card.isValid() && m_card.date >= m_builtIn.date ? m_card : m_builtIn;
}

bool TigerData::each(std::uint16_t brand, const std::function<bool(const Product &)> &take) const
{
    const osc::tigerdb::BrandFile *file = m_card.file(brand);
    if (!file || state() != Storage::State::Ready)
        return false;
    const std::shared_ptr<void> held = m_originals.held();
    return osc::tigerdb::eachProduct(*m_files, *file, take);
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

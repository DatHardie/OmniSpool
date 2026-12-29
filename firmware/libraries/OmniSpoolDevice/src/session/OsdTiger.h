#ifndef OSD_TIGER_H
#define OSD_TIGER_H

#include "OsdDumps.h"

#include <OmniSpoolCore.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <string>

namespace osd {

// TigerTag products on the card, names built in
class TigerData
{
public:
    // builtIn: lines of an index without brand files
    TigerData(Originals originals, const char *builtIn);

    Storage::State state() const { return m_originals.storage.state(); }
    // Each time anew: the card may have changed
    void load();
    bool hasProducts() const { return !m_card.files.empty(); }
    const osc::tigerdb::Tables &card() const { return m_card; }
    // The newer ones
    const osc::tigerdb::Tables &names() const;
    // false: not on the card
    bool find(std::uint16_t brand, std::uint32_t id, osc::tigerdb::Product *product) const;
    // Every product of the brand; take: false: enough
    bool each(std::uint16_t brand, const std::function<bool(const osc::tigerdb::Product &)> &take) const;

private:
    Originals m_originals;
    osc::tigerdb::Tables m_builtIn, m_card;
    osc::Bytes m_mark; // of m_card, see Originals
    std::unique_ptr<Originals::Reader> m_files;
};

} // namespace osd

#endif // OSD_TIGER_H

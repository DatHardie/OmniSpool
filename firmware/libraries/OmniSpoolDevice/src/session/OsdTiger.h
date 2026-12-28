#ifndef OSD_TIGER_H
#define OSD_TIGER_H

#include "OsdDumps.h"

#include <OmniSpoolCore.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>

namespace osd {

// TigerTag products on the card, names built in
class TigerData
{
public:
    static constexpr const char *Dir = "/OmniSpool/tigertag"; // data/tigertag

    // Held during many small reads; may be empty
    using Memory = std::function<std::shared_ptr<void>()>;

    // builtIn: lines of an index without brand files
    TigerData(Storage storage, const char *builtIn, Memory memory = {});

    Storage::State state() const { return m_storage.state(); }
    // Each time anew: the card may have changed
    void load();
    // Hold it while card() is copied
    std::shared_ptr<void> memory() const { return m_memory ? m_memory() : nullptr; }
    bool hasProducts() const { return !m_card.files.empty(); }
    const osc::tigerdb::Tables &card() const { return m_card; }
    // The newer ones
    const osc::tigerdb::Tables &names() const;
    // false: not on the card
    bool find(std::uint16_t brand, std::uint32_t id, osc::tigerdb::Product *product) const;
    // Every product of the brand; take: false: enough
    bool each(std::uint16_t brand, const std::function<bool(const osc::tigerdb::Product &)> &take) const;

private:
    Storage m_storage;
    Memory m_memory;
    osc::tigerdb::Tables m_builtIn, m_card;
};

} // namespace osd

#endif // OSD_TIGER_H

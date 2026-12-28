#ifndef OSD_LISTS_H
#define OSD_LISTS_H

#include "../data/OsdFilamentList.h"
#include "OsdDumps.h"

#include <OmniSpoolCore.h>

#include <cstddef>
#include <functional>
#include <memory>
#include <string>

namespace osd {

// Filament lists of the forms, large ones: card
class Lists
{
public:
    using Kind = osc::database::Kind; // OpenSpool or OpenPrintTag
    // Held during many small blocks; may be empty
    using Memory = std::function<std::shared_ptr<void>()>;

    explicit Lists(Storage storage, Memory memory = {});

    // Looks at the card; false: tick() until isReady()
    // Only here and in tick() a table changes
    bool prepare(Kind kind);
    void tick(); // the next piece
    bool isReady() const { return !m_job; }
    // OpenPrintTag without its own list: the other
    const filaments::Table &table(Kind kind) const;

    // On the card and usable; empty: none
    std::string date(Kind kind) const;
    void changed(); // files may be other ones

private:
    struct List
    {
        std::string date, damaged; // of the file read last
        std::unique_ptr<filaments::Builder> builder;
        filaments::Table table = {};
    };
    struct Job
    {
        Kind kind;
        std::string date;
        std::unique_ptr<filaments::Builder> builder;
        std::unique_ptr<osc::JsonList> makers;
        std::size_t at = 0;
    };

    List &list(Kind kind) { return m_lists[kind == Kind::OpenPrintTag]; }
    const List &list(Kind kind) const { return m_lists[kind == Kind::OpenPrintTag]; }
    bool readPiece();

    Storage m_storage;
    Memory m_memory;
    List m_lists[2];
    std::unique_ptr<Job> m_job;
};

} // namespace osd

#endif // OSD_LISTS_H

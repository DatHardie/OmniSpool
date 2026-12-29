#ifndef OSD_LISTS_H
#define OSD_LISTS_H

#include "../data/OsdFilamentList.h"
#include "OsdDumps.h"

#include <OmniSpoolCore.h>
#include <OscMakers.h>

#include <cstddef>
#include <memory>
#include <string>

namespace osd {

// Filament lists of the forms, large ones: card
class Lists
{
public:
    using Kind = osc::database::Kind; // OpenSpool or OpenPrintTag

    explicit Lists(Originals originals) : m_originals(std::move(originals)) {}

    // All makers, but only this one has materials
    // Looks at the card; false: tick() until isReady()
    // Only here and in tick() a table changes
    bool prepare(Kind kind, const std::string &maker = {});
    void tick(); // the next piece
    bool isReady() const { return !m_job; }
    // OpenPrintTag without its own list: the other
    // The built-in one is always complete
    const filaments::Table &table(Kind kind) const;

    // On the card and usable; date empty: none
    DataState state(Kind kind) const;
    void changed(); // files may be other ones

private:
    // m_makers and all below: of these files
    struct List
    {
        osc::Bytes mark, damaged; // see Originals
        std::unique_ptr<Originals::Reader> files;
        std::unique_ptr<osc::makers::List> makers;
        int opened = -1; // the one with materials
        std::unique_ptr<filaments::Builder> builder; // once there are names
        filaments::Table table = {};
    };
    struct Job
    {
        Kind kind;
        std::string maker;
        int index = -1; // of maker, once it is read
    };

    List &list(Kind kind) { return m_lists[kind == Kind::OpenPrintTag]; }
    const List &list(Kind kind) const { return m_lists[kind == Kind::OpenPrintTag]; }
    bool open(Job job); // false: tick() goes on
    static bool build(List *list, int maker);

    Originals m_originals;
    List m_lists[2];
    std::unique_ptr<Job> m_job;
};

} // namespace osd

#endif // OSD_LISTS_H

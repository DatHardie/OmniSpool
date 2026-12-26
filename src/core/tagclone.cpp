#include "tagclone.h"

#include "corebridge.h"

namespace tagclone {

Source fromCore(const osc::tagclone::Source &c)
{
    Source s;
    s.identity = tagid::fromCore(c.identity);
    s.family = c.family;
    s.image = corebridge::toQByteArray(c.image);
    s.keys = tagkeys::fromCore(c.keys);
    s.cc = corebridge::toQByteArray(c.cc);
    s.data = corebridge::toQByteArray(c.data);
    s.memory = type5::fromCore(c.memory);
    s.bambu = c.bambu;
    s.notes = corebridge::toQStringList(c.notes);
    s.blockers = corebridge::toQStringList(c.blockers);
    return s;
}

} // namespace tagclone

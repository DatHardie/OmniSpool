#include "tagclone.h"

#include "corebridge.h"

namespace tagclone {

osc::tagclone::Source toCore(const Source &s)
{
    osc::tagclone::Source c;
    c.identity = tagid::toCore(s.identity);
    c.family = s.family;
    c.image = corebridge::toBytes(s.image);
    c.keys = tagkeys::toCore(s.keys);
    c.cc = corebridge::toBytes(s.cc);
    c.data = corebridge::toBytes(s.data);
    c.memory = type5::toCore(s.memory);
    c.bambu = s.bambu;
    c.notes = corebridge::shown(s.notes);
    c.blockers = corebridge::shown(s.blockers);
    return c;
}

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

osc::tagclone::Plan toCore(const Plan &p)
{
    return {p.method, ::toCore(p.steps), corebridge::shown(p.blockers)};
}

Plan fromCore(const osc::tagclone::Plan &c)
{
    return {c.method, ::fromCore(c.steps), corebridge::toQStringList(c.blockers)};
}

Source source(const taganalysis::Report &report)
{
    return fromCore(osc::tagclone::source(taganalysis::toCore(report)));
}

Plan plan(const Source &source, const taganalysis::Report &target, bool withUid)
{
    return fromCore(osc::tagclone::plan(toCore(source), taganalysis::toCore(target), withUid));
}

} // namespace tagclone

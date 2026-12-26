#include "taganalysis.h"

#include "corebridge.h"


using namespace Qt::StringLiterals;

namespace taganalysis {

osc::taganalysis::Sector toCore(const Sector &s)
{
    osc::taganalysis::Sector c;
    c.index = s.index;
    c.keyA = tagkeys::toCore(s.keyA);
    c.keyB = tagkeys::toCore(s.keyB);
    c.keyBReadable = s.keyBReadable;
    c.access = corebridge::toBytes(s.access);
    c.gpb = s.gpb;
    c.blocks = corebridge::toBytes(s.blocks);
    c.kind = s.kind;
    return c;
}

osc::taganalysis::Report toCore(const Report &r)
{
    osc::taganalysis::Report c;
    c.identity = tagid::toCore(r.identity);
    c.family = r.family;
    for (const Sector &s : r.sectors)
        c.sectors.push_back(toCore(s));
    c.block0Writable = r.block0Writable;
    c.wrongTypeBlock0 = corebridge::toBytes(r.wrongTypeBlock0);
    c.wrongTypeKey = corebridge::toBytes(r.wrongTypeKey);
    c.wrongTypeKeyB = r.wrongTypeKeyB;
    c.ntag = ntag::toCore(r.ntag);
    c.ntagPassword = corebridge::toBytes(r.ntagPassword);
    for (const QByteArray &password : r.ntagRefused)
        c.ntagRefused.push_back(corebridge::toBytes(password));
    c.type2 = corebridge::toBytes(r.type2);
    c.type5 = type5::toCore(r.type5);
    c.content = r.content;
    c.tiger = r.tiger;
    c.tigerSignature = r.tigerSignature;
    if (!r.contentDetail.isEmpty())
        c.contentDetail = osc::Text("", "%1").arg(corebridge::toStd(r.contentDetail));
    return c;
}

Report fromCore(const osc::taganalysis::Report &c)
{
    using corebridge::orNullBytes;
    Report r;
    r.identity = tagid::fromCore(c.identity);
    r.family = c.family;
    for (const osc::taganalysis::Sector &s : c.sectors)
        r.sectors.append({s.index, tagkeys::fromCore(s.keyA), tagkeys::fromCore(s.keyB), s.keyBReadable,
                          orNullBytes(s.access), s.gpb, orNullBytes(s.blocks), s.kind});
    r.block0Writable = c.block0Writable;
    r.wrongTypeBlock0 = orNullBytes(c.wrongTypeBlock0);
    r.wrongTypeKey = orNullBytes(c.wrongTypeKey);
    r.wrongTypeKeyB = c.wrongTypeKeyB;
    r.ntag = ntag::fromCore(c.ntag);
    r.ntagPassword = orNullBytes(c.ntagPassword);
    for (const osc::Bytes &password : c.ntagRefused)
        r.ntagRefused.append(corebridge::toQByteArray(password));
    r.type2 = orNullBytes(c.type2);
    r.type5 = type5::fromCore(c.type5);
    r.content = c.content;
    r.tiger = c.tiger;
    r.tigerSignature = c.tigerSignature;
    r.contentDetail = corebridge::orNull(c.contentDetail);
    return r;
}

int Sector::trailerCondition() const
{
    return toCore(*this).trailerCondition();
}

QString contentName(Content content)
{
    return corebridge::orNull(osc::taganalysis::contentName(content));
}

QStringList describe(const Report &report, const std::vector<osc::tagreport::Field> &extra)
{
    return corebridge::toQStringList(osc::tagreport::describe(toCore(report), extra, corebridge::translate));
}

} // namespace taganalysis

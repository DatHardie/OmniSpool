#include "tagidentity.h"

#include "corebridge.h"
#include "protocol.h"

// Qt types around osc::tagid
namespace tagid {

namespace {

using corebridge::toQByteArray;
using corebridge::toBytes;
using corebridge::toQString;
using corebridge::toStd;

} // namespace

osc::tagid::Identity toCore(const Identity &id)
{
    osc::tagid::Identity c;
    c.uid = toStd(id.uid);
    c.atqa = toStd(id.atqa);
    c.sak = toStd(id.sak);
    c.type = toStd(id.type);
    c.getver = toBytes(id.getver);
    c.sig = toBytes(id.sig);
    c.sigRead = id.sigRead;
    c.ats = toBytes(id.ats);
    c.magic = corebridge::toStrings(id.magic);
    c.magicChecked = id.magicChecked;
    c.dsfid = toBytes(id.dsfid);
    c.system = {id.system.valid, toBytes(id.system.afi), toBytes(id.system.icRef), id.system.blocks,
                id.system.blockSize};
    return c;
}

Identity fromCore(const osc::tagid::Identity &c)
{
    Identity id;
    id.uid = corebridge::fromStd(c.uid);
    id.atqa = corebridge::fromStd(c.atqa);
    id.sak = corebridge::fromStd(c.sak);
    id.type = corebridge::fromStd(c.type);
    id.getver = toQByteArray(c.getver);
    id.sig = toQByteArray(c.sig);
    id.sigRead = c.sigRead;
    id.ats = toQByteArray(c.ats);
    id.magic = corebridge::toQStringList(c.magic);
    id.magicChecked = c.magicChecked;
    id.dsfid = toQByteArray(c.dsfid);
    id.system = {c.system.valid, toQByteArray(c.system.afi), toQByteArray(c.system.icRef), c.system.blocks,
                 c.system.blockSize};
    return id;
}

bool Identity::isClassic() const
{
    return toCore(*this).isClassic();
}

bool Identity::isNfcV() const
{
    return toCore(*this).isNfcV();
}

QString Identity::ntagModel() const
{
    return corebridge::fromStd(toCore(*this).ntagModel());
}

osc::ntagsig::Origin Identity::origin() const
{
    return toCore(*this).origin();
}

QString Identity::chipName() const
{
    return toQString(toCore(*this).chipName());
}

Identity fromResponse(const QJsonObject &response)
{
    using osc::tagid::fromReply;
    return fromCore(fromReply(osc::tagid::selectReply(corebridge::toReply(response))));
}

QString typedUid(const QString &text)
{
    return corebridge::fromStd(osc::tagid::typedUid(corebridge::toStd(text)));
}

QString invalidUidText()
{
    return corebridge::toQString(osc::tagid::invalidUidText());
}

QString describe(const Identity &identity)
{
    return toQString(osc::tagid::describe(toCore(identity)));
}

QString notNfcVText(const Identity &identity)
{
    return toQString(osc::tagid::notNfcV(toCore(identity)));
}

QString unexpectedUidText()
{
    return toQString(osc::tagid::unexpectedUid());
}

QString originWarning(const Identity &identity)
{
    return corebridge::toQString(osc::tagid::originWarning(toCore(identity)));
}

QList<ModeFit> modes(const Identity &identity)
{
    QList<ModeFit> out;
    for (const osc::tagid::ModeFit &m : osc::tagid::modes(toCore(identity)))
        out.append({m.mode, m.possible, toQString(m.note)});
    return out;
}

} // namespace tagid

#include "tagidentity.h"

#include "corebridge.h"
#include "protocol.h"

// Qt types around osc::tagid
namespace tagid {

namespace {

using corebridge::orNullBytes;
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
    id.uid = corebridge::orNull(c.uid);
    id.atqa = corebridge::orNull(c.atqa);
    id.sak = corebridge::orNull(c.sak);
    id.type = corebridge::orNull(c.type);
    id.getver = orNullBytes(c.getver);
    id.sig = orNullBytes(c.sig);
    id.sigRead = c.sigRead;
    id.ats = orNullBytes(c.ats);
    id.magic = corebridge::toQStringList(c.magic);
    id.magicChecked = c.magicChecked;
    id.dsfid = orNullBytes(c.dsfid);
    id.system = {c.system.valid, orNullBytes(c.system.afi), orNullBytes(c.system.icRef), c.system.blocks,
                 c.system.blockSize};
    return id;
}

namespace {

// Non-null when the reply sent a string
QString sent(const QJsonObject &o, const char *key, const std::string &value)
{
    return o.value(QLatin1StringView(key)).isString() ? corebridge::fromStd(value) : QString();
}

} // namespace

bool Identity::isClassic() const
{
    return toCore(*this).isClassic();
}

bool Identity::isNfcV() const
{
    return toCore(*this).isNfcV();
}

int Identity::classicBlocks() const
{
    return toCore(*this).classicBlocks();
}

QString Identity::ntagModel() const
{
    return corebridge::orNull(toCore(*this).ntagModel());
}

ntagsig::Origin Identity::origin() const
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
    const osc::tagid::Identity c = fromReply(osc::tagid::selectReply(corebridge::toReply(response)));
    Identity id = fromCore(c);
    if (c.isValid()) {
        id.atqa = sent(response, SP_KEY_ATQA, c.atqa);
        id.sak = sent(response, SP_KEY_SAK, c.sak);
        id.type = sent(response, SP_KEY_TYPE, c.type);
    }
    return id;
}

QString typedUid(const QString &text)
{
    return corebridge::orNull(osc::tagid::typedUid(corebridge::toStd(text)));
}

QString describe(const Identity &identity)
{
    return toQString(osc::tagid::describe(toCore(identity)));
}

QString originWarning(const Identity &identity)
{
    return corebridge::orNull(osc::tagid::originWarning(toCore(identity)));
}

QStringList magicDescriptions(const Identity &identity)
{
    return corebridge::toQStringList(osc::tagid::magicDescriptions(toCore(identity)));
}

QString modeName(Mode mode)
{
    return corebridge::orNull(osc::tagid::modeName(mode));
}

ClonePath clonePath(const Identity &identity, QString *reason)
{
    osc::Text why;
    const ClonePath path = osc::tagid::clonePath(toCore(identity), &why);
    if (reason && path == ClonePath::None)
        *reason = toQString(why);
    return path;
}

QList<ModeFit> modes(const Identity &identity)
{
    QList<ModeFit> out;
    for (const osc::tagid::ModeFit &m : osc::tagid::modes(toCore(identity)))
        out.append({m.mode, m.possible, toQString(m.note)});
    return out;
}

} // namespace tagid

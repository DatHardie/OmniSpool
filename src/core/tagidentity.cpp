#include "tagidentity.h"

#include "corebridge.h"
#include "protocol.h"

#include <QJsonArray>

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

namespace {

std::string text(const QJsonObject &o, const char *key)
{
    return toStd(o.value(QLatin1StringView(key)).toString());
}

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
    osc::tagid::SelectReply r;
    r.status = text(response, SP_KEY_STATUS);
    r.uid = text(response, SP_KEY_UID);
    r.atqa = text(response, SP_KEY_ATQA);
    r.sak = text(response, SP_KEY_SAK);
    r.type = text(response, SP_KEY_TYPE);
    r.getver = text(response, SP_KEY_GETVER);
    r.ats = text(response, SP_KEY_ATS);
    r.dsfid = text(response, SP_KEY_DSFID);
    r.sysinfo = toStd(response.value(proto::KeySystemInfo).toString());
    const QJsonValue sig = response.value(proto::str(SP_KEY_SIG));
    r.hasSig = sig.isString();
    r.sig = toStd(sig.toString());
    const QJsonValue magic = response.value(proto::str(SP_KEY_MAGIC));
    r.hasMagic = magic.isArray();
    for (const QJsonValue &v : magic.toArray()) {
        if (v.isString())
            r.magic.push_back(toStd(v.toString()));
    }
    const osc::tagid::Identity c = osc::tagid::fromReply(r);
    Identity id;
    if (!c.isValid())
        return id;
    id.uid = corebridge::fromStd(c.uid);
    id.atqa = sent(response, SP_KEY_ATQA, c.atqa);
    id.sak = sent(response, SP_KEY_SAK, c.sak);
    id.type = sent(response, SP_KEY_TYPE, c.type);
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

#include "ntag.h"

#include "corebridge.h"
#include "protocol.h"

// Qt types and JSON around osc::ntag
namespace ntag {

namespace {

using corebridge::toBytes;
using corebridge::toQByteArray;

osc::ntag::TagInfo toCore(const TagInfo &t)
{
    return {t.uid.toStdString(), t.type.toStdString(), t.pages, toBytes(t.cc), toBytes(t.lock),
            t.auth0, t.access, toBytes(t.data)};
}

} // namespace

bool TagInfo::isValid() const
{
    return toCore(*this).isValid();
}

bool TagInfo::isFormatted() const
{
    return toCore(*this).isFormatted();
}

bool TagInfo::isPasswordProtected() const
{
    return toCore(*this).isPasswordProtected();
}

bool TagInfo::isReadOnly() const
{
    return toCore(*this).isReadOnly();
}

int TagInfo::ndefCapacity() const
{
    return toCore(*this).ndefCapacity();
}

TagInfo fromResponse(const QJsonObject &response)
{
    TagInfo t;
    if (response.value(proto::str(SP_KEY_STATUS)).toString() != proto::str(SP_ST_OK))
        return t;
    t.uid = response.value(proto::str(SP_KEY_UID)).toString();
    t.type = response.value(proto::str(SP_KEY_MODEL)).toString();
    t.pages = response.value(proto::str(SP_KEY_PAGES)).toInt();
    t.cc = QByteArray::fromHex(response.value(proto::str(SP_KEY_CC)).toString().toLatin1());
    t.lock = QByteArray::fromHex(response.value(proto::str(SP_KEY_LOCK)).toString().toLatin1());
    t.auth0 = response.value(proto::str(SP_KEY_AUTH0)).toInt(0xFF);
    t.access = response.value(proto::str(SP_KEY_ACCESS)).toInt();
    t.data = QByteArray::fromHex(response.value(proto::str(SP_KEY_DATA)).toString().toLatin1());
    return t;
}

QByteArray defaultCc(const QString &type)
{
    const osc::Bytes cc = osc::ntag::defaultCc(type.toStdString());
    return cc.empty() ? QByteArray() : toQByteArray(cc);
}

WritePlan planWrite(const TagInfo &tag, const QByteArray &ndefMessage)
{
    const osc::ntag::WritePlan p = osc::ntag::planWrite(toCore(tag), toBytes(ndefMessage));
    return {p.startPage, p.bytes.empty() ? QByteArray() : toQByteArray(p.bytes),
            p.error.isEmpty() ? QString() : corebridge::toQString(p.error)};
}

QString describe(const TagInfo &tag)
{
    return corebridge::toQString(osc::ntag::describe(toCore(tag)));
}

} // namespace ntag

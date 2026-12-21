#include "ntag.h"

#include "corebridge.h"

// Qt types and JSON around osc::ntag
namespace ntag {

using corebridge::toBytes;
using corebridge::toQByteArray;

osc::ntag::TagInfo toCore(const TagInfo &t)
{
    return {t.uid.toStdString(), t.type.toStdString(), t.pages, toBytes(t.cc), toBytes(t.lock),
            t.auth0, t.access, toBytes(t.data)};
}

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

TagInfo fromCore(const osc::ntag::TagInfo &t)
{
    using corebridge::orNull;
    using corebridge::orNullBytes;
    return {orNull(t.uid), orNull(t.type), t.pages, orNullBytes(t.cc), orNullBytes(t.lock),
            t.auth0, t.access, orNullBytes(t.data)};
}

TagInfo fromResponse(const QJsonObject &response)
{
    return fromCore(osc::ntag::fromReply(corebridge::toReply(response)));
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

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
    using corebridge::fromStd;
    using corebridge::toQByteArray;
    return {fromStd(t.uid), fromStd(t.type), t.pages, toQByteArray(t.cc), toQByteArray(t.lock),
            t.auth0, t.access, toQByteArray(t.data)};
}

TagInfo fromResponse(const QJsonObject &response)
{
    return fromCore(osc::ntag::fromReply(corebridge::toReply(response)));
}

} // namespace ntag

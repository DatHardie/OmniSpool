#include "ntag.h"

#include "ndef.h"
#include "protocol.h"

#include <QCoreApplication>

using namespace Qt::StringLiterals;

namespace ntag {

namespace {

// CC je Typ, NXP-Datenblatt Rev. 3.2, Tabelle 4
QByteArray ccFor(const QString &type)
{
    if (type == "NTAG213"_L1)
        return QByteArray::fromHex("E1101200");
    if (type == "NTAG215"_L1)
        return QByteArray::fromHex("E1103E00");
    if (type == "NTAG216"_L1)
        return QByteArray::fromHex("E1106D00");
    return {};
}

} // namespace

bool TagInfo::isValid() const
{
    return !uid.isEmpty() && !ccFor(type).isEmpty() && cc.size() == 4 && lock.size() == 5
        && !data.isEmpty() && data.size() % 4 == 0;
}

bool TagInfo::isFormatted() const
{
    return cc.size() == 4 && quint8(cc.at(0)) == 0xE1;
}

bool TagInfo::isPasswordProtected() const
{
    return auth0 < pages;
}

bool TagInfo::isReadOnly() const
{
    if (cc.size() == 4 && quint8(cc.at(3)) != 0)
        return true;
    return lock.count('\0') != lock.size();
}

int TagInfo::ndefCapacity() const
{
    const QByteArray c = isFormatted() ? cc : ccFor(type);
    const int fromCc = c.size() == 4 ? quint8(c.at(2)) * 8 : 0;
    return qMin(fromCc, int(data.size()));
}

TagInfo fromResponse(const QJsonObject &response)
{
    TagInfo t;
    if (response.value(proto::str(SP_KEY_STATUS)).toString() != proto::str(SP_ST_NTAG))
        return t;
    t.uid = response.value(proto::str(SP_KEY_UID)).toString();
    t.type = response.value(proto::str(SP_KEY_TYPE)).toString();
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
    return ccFor(type);
}

WritePlan planWrite(const TagInfo &tag, const QByteArray &ndefMessage)
{
    WritePlan plan;
    if (!tag.isValid()) {
        plan.error = QCoreApplication::translate("ntag", "Unexpected answer from the reader (NTAG data).");
        return plan;
    }
    if (tag.isReadOnly()) {
        plan.error = QCoreApplication::translate("ntag", "The tag is locked (read-only) and cannot be written.");
        return plan;
    }
    const QByteArray tlv = ndef::wrapTlv(ndefMessage);
    if (tag.isFormatted()) {
        if ((quint8(tag.cc.at(1)) >> 4) != 1) {
            plan.error = QCoreApplication::translate("ntag", "Unsupported NDEF version in the capability container (%1).")
                             .arg(QString::fromLatin1(tag.cc.toHex().toUpper()));
            return plan;
        }
        plan.bytes = tlv;
    } else if (tag.cc == QByteArray(4, '\0')) {
        plan.startPage = 3;
        plan.bytes = ccFor(tag.type) + tlv;
    } else {
        plan.error = QCoreApplication::translate("ntag", "The tag is not NDEF formatted (capability container %1).")
                         .arg(QString::fromLatin1(tag.cc.toHex().toUpper()));
        return plan;
    }
    if (tlv.size() > tag.ndefCapacity()) {
        //: %1 = tag type, %2 = needed bytes, %3 = available bytes
        plan.error = QCoreApplication::translate("ntag", "The data does not fit on the %1: %2 bytes needed, %3 available.")
                         .arg(tag.type)
                         .arg(tlv.size())
                         .arg(tag.ndefCapacity());
        plan.bytes.clear();
        return plan;
    }
    while (plan.bytes.size() % 4)
        plan.bytes.append('\0');
    return plan;
}

QString describe(const TagInfo &tag)
{
    QString protection = QCoreApplication::translate("ntag", "none");
    if (tag.isReadOnly())
        protection = QCoreApplication::translate("ntag", "locked (read-only)");
    else if (tag.isPasswordProtected())
        protection = (tag.access & 0x80) ? QCoreApplication::translate("ntag", "password for reading and writing (from page %1)")
                                                .arg(tag.auth0)
                                          : QCoreApplication::translate("ntag", "password for writing (from page %1)").arg(tag.auth0);
    //: %1 = type, %2 = UID, %3 = bytes, %4 = protection
    return QCoreApplication::translate("ntag", "%1, UID %2, NDEF memory %3 bytes, protection: %4")
        .arg(tag.type, tag.uid)
        .arg(tag.ndefCapacity())
        .arg(protection);
}

} // namespace ntag

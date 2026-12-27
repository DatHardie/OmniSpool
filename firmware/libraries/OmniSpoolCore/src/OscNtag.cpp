#include "OscNtag.h"

#include "OscProtocol.h"

#include "OscNdef.h"
#include "OscType5.h"

#include <algorithm>
#include <cstdint>
#include <utility>

namespace osc::ntag {

namespace {

// CC per type, NTAG data sheet Table 4
Bytes ccFor(const std::string &type)
{
    if (type == "NTAG213")
        return Bytes("\xE1\x10\x12\x00", 4);
    if (type == "NTAG215")
        return Bytes("\xE1\x10\x3E\x00", 4);
    if (type == "NTAG216")
        return Bytes("\xE1\x10\x6D\x00", 4);
    return {};
}

} // namespace

bool TagInfo::isValid() const
{
    return !uid.empty() && !ccFor(type).empty() && cc.size() == 4 && lock.size() == 5
        && !data.empty() && data.size() % 4 == 0;
}

bool TagInfo::isFormatted() const
{
    return cc.size() == 4 && std::uint8_t(cc[0]) == 0xE1;
}

bool TagInfo::isPasswordProtected() const
{
    return auth0 < pages;
}

bool TagInfo::isReadOnly() const
{
    if (cc.size() == 4 && std::uint8_t(cc[3]) != 0)
        return true;
    return std::count(lock.begin(), lock.end(), '\0') != long(lock.size());
}

TagProtection TagInfo::protection() const
{
    return isReadOnly()            ? TagProtection::Lock
           : isPasswordProtected() ? TagProtection::Password
                                   : TagProtection::None;
}

int TagInfo::ndefCapacity() const
{
    const Bytes c = isFormatted() ? cc : ccFor(type);
    const int fromCc = c.size() == 4 ? std::uint8_t(c[2]) * 8 : 0;
    return std::min(fromCc, int(data.size()));
}

TagInfo fromReply(const Reply &reply)
{
    TagInfo t;
    if (!reply.isOk())
        return t;
    const JsonObject &m = reply.message;
    t.uid = stringAt(m, SP_KEY_UID);
    t.type = stringAt(m, SP_KEY_MODEL);
    t.pages = intAt(m, SP_KEY_PAGES);
    t.cc = looseHex(stringAt(m, SP_KEY_CC));
    t.lock = looseHex(stringAt(m, SP_KEY_LOCK));
    t.auth0 = intAt(m, SP_KEY_AUTH0, 0xFF);
    t.access = intAt(m, SP_KEY_ACCESS);
    t.data = looseHex(stringAt(m, SP_KEY_DATA));
    return t;
}

Bytes defaultCc(const std::string &type)
{
    return ccFor(type);
}

Text unexpectedReply()
{
    return OSC_TR("ntag", "Unexpected answer from the reader (NTAG data).");
}

WritePlan planArea(const TagInfo &tag, int size)
{
    WritePlan plan;
    if (!tag.isValid()) {
        plan.error = unexpectedReply();
        return plan;
    }
    if (tag.isReadOnly()) {
        plan.error = OSC_TR("ntag", "The tag is locked (read-only) and cannot be written.");
        return plan;
    }
    if (tag.isFormatted()) {
        if ((std::uint8_t(tag.cc[1]) >> 4) != 1) {
            plan.error = OSC_TR("ntag", "Unsupported NDEF version in the capability container (%1).")
                             .arg(toHex(tag.cc))
                             .as(Text::Meaning::Stays);
            return plan;
        }
    } else if (tag.cc == Bytes(4, '\0')) {
        plan.startPage = 3;
        plan.bytes = ccFor(tag.type);
    } else {
        plan.error = OSC_TR("ntag", "The tag is not NDEF formatted (capability container %1).")
                         .arg(toHex(tag.cc))
                         .as(Text::Meaning::Stays);
        return plan;
    }
    if (size > tag.ndefCapacity()) {
        //: %1 = tag type, %2 = needed bytes, %3 = available bytes
        plan.error = OSC_TR("ntag", "The data does not fit on the %1: %2 bytes needed, %3 available.")
                         .arg(tag.type)
                         .arg(size)
                         .arg(tag.ndefCapacity())
                         .as(Text::Meaning::Stays);
        plan.bytes.clear();
    }
    return plan;
}

WritePlan planWrite(const TagInfo &tag, const Bytes &ndefMessage)
{
    const Bytes tlv = ndef::wrapTlv(ndefMessage);
    WritePlan plan = planArea(tag, int(tlv.size()));
    if (!plan.error.isEmpty())
        return plan;
    plan.bytes += tlv;
    while (plan.bytes.size() % 4)
        plan.bytes += '\0';
    return plan;
}

// "ntaglock": container first, static lock bytes last
bool lockStopped(const TagInfo &tag, const Bytes &ndefMessage)
{
    if (!tag.isValid() || !tag.isFormatted() || (std::uint8_t(tag.cc[3]) & 0x0F) != 0x0F
        || slice(tag.lock, 0, 2) != Bytes(2, '\0'))
        return false;
    bool found = false;
    return ndef::findTlvMessage(tag.data, &found) == ndefMessage && found;
}

bool Again::wants(const Reply &reply, bool limited, JsonObject *command)
{
    const std::string cmd = stringAt(*command, SP_KEY_CMD), code = reply.code();
    const bool refused = code == SP_ERR_AUTH_FAILED;
    const std::string pwd = stringAt(*command, SP_KEY_PWD), newPwd = stringAt(*command, SP_KEY_NEWPWD);
    const bool changes = cmd == SP_CMD_NTAG_PROTECT || cmd == SP_CMD_NTAG_UNPROTECT;
    if (reply.isOk())
        return false;
    if (m_tries > 0) {
        // "auth_failed" would mean nothing was written
        const auto written = [&](const std::string &c) {
            return (changes || cmd == SP_CMD_NTAG_WRITE) && (maybeWritten(c) || c == SP_ERR_READ_FAILED);
        };
        if (written(code) && !written(m_first.code()))
            m_first = reply;
        const bool tries = (refused || pwd.empty()) && !m_next.empty();
        if (tries)
            jsonInsert(command, SP_KEY_PWD, jsonString(m_next));
        osc::wipe(&m_next);
        return tries;
    }
    // Bits up to page 3 are final
    const bool writes = changes || (cmd == SP_CMD_NTAG_WRITE && intAt(*command, SP_KEY_PAGE) > 3 && !pwd.empty());
    const bool reads = changes || (cmd == SP_CMD_NTAG_READ && !pwd.empty());
    const bool fits = (writes && maybeWritten(code)) || ((writes || reads) && (refused || code == SP_ERR_TAG_LOST))
                      || (changes && code == SP_ERR_READ_FAILED);
    if (!fits || (limited && !pwd.empty() && !newPwd.empty() && !refused))
        return false;
    ++m_tries;
    m_first = reply;
    if (!limited && !newPwd.empty() && newPwd != pwd) {
        const bool likelyStored = !refused && !pwd.empty();
        m_next = likelyStored ? pwd : newPwd;
        if (likelyStored)
            jsonInsert(command, SP_KEY_PWD, jsonString(newPwd));
    }
    jsonInsert(command, SP_KEY_TIMEOUT, jsonNumber(type5::AgainMs));
    return true;
}

void Again::wipe()
{
    m_tries = 0;
    osc::wipe(&m_next);
    m_first = {};
}

#if OSC_FEATURE_TAG_REPORT
Text describe(const TagInfo &tag)
{
    Text protection = OSC_TR("ntag", "none");
    if (tag.isReadOnly())
        protection = OSC_TR("ntag", "locked (read-only)");
    else if (tag.isPasswordProtected())
        protection = (tag.access & 0x80)
                         ? OSC_TR("ntag", "password for reading and writing (from page %1)").arg(tag.auth0)
                         : OSC_TR("ntag", "password for writing (from page %1)").arg(tag.auth0);
    //: %1 = type, %2 = UID, %3 = bytes, %4 = protection
    return OSC_TR("ntag", "%1, UID %2, NDEF memory %3 bytes, protection: %4")
        .arg(tag.type)
        .arg(tag.uid)
        .arg(tag.ndefCapacity())
        .arg(protection);
}
#endif // OSC_FEATURE_TAG_REPORT

} // namespace osc::ntag

#ifndef OSC_NTAG_H
#define OSC_NTAG_H

#include "OscBytes.h"
#include "OscFeatures.h"
#include "OscReply.h"
#include "OscTagProtection.h"
#include "OscText.h"

#include <string>

// NTAG213/215/216: "ntagread" answer and write plan
namespace osc::ntag {

// First write-protected page with a password
inline constexpr int ProtectFromPage = 2;

struct TagInfo
{
    std::string uid;
    std::string type;
    int pages = 0;
    Bytes cc;   // page 3
    Bytes lock; // static (2) and dynamic (3)
    int auth0 = 0xFF;
    int access = 0;
    Bytes data; // user memory from page 4

    bool isValid() const;
    bool isFormatted() const;
    bool isPasswordProtected() const;
    bool isReadOnly() const;
    TagProtection protection() const;
    bool configLocked() const { return access & 0x40; }    // CFGLCK, for good
    bool limitsPasswords() const { return access & 0x07; } // AUTHLIM
    int ndefCapacity() const;
};

struct WritePlan
{
    int startPage = 4;
    Bytes bytes;
    Text error;
};

// "ntagread" answer; invalid unless status is ok
TagInfo fromReply(const Reply &reply);
// For an invalid one
Text unexpectedReply();
Bytes defaultCc(const std::string &type);
// May size bytes of NDEF data go there?
// bytes: the container it still needs
WritePlan planArea(const TagInfo &tag, int size);
WritePlan planWrite(const TagInfo &tag, const Bytes &ndefMessage);
// A lock stopped; the same data finishes it
bool lockStopped(const TagInfo &tag, const Bytes &ndefMessage);
// Commands with a password that fits: once more.
// "ntagprotect" may have stored the new one
class Again
{
public:
    void restart() { wipe(); }
    // limited: wrong passwords lock the tag for good
    // true: send command, which may be changed
    bool wants(const Reply &reply, bool limited, JsonObject *command);
    // Which one counts after wants()
    const Reply &counting(const Reply &reply) const { return m_tries > 0 && !reply.isOk() ? m_first : reply; }
    // After the end: it may hold a password
    void wipe();

private:
    int m_tries = 0;
    std::string m_next; // password to try then
    Reply m_first; // or a later one that may have written
};
#if OSC_FEATURE_TAG_REPORT
Text describe(const TagInfo &tag);
#endif

} // namespace osc::ntag

#endif // OSC_NTAG_H

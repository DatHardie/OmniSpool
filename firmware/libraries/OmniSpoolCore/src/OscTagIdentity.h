#ifndef OSC_TAGIDENTITY_H
#define OSC_TAGIDENTITY_H

#include "OscBytes.h"
#include "OscFeatures.h"
#include "OscNtagSig.h"
#include "OscReply.h"
#include "OscText.h"
#include "OscType5.h"

#include <string>
#include <vector>

// Tag identity from the "select" reply
namespace osc::tagid {

inline constexpr const char *TypeIso15693 = type5::SelectType;

// Reply fields as sent; missing strings empty
struct SelectReply
{
    std::string status, uid, atqa, sak, type, getver, ats, dsfid, sysinfo;
    bool hasSig = false; // sig is a string
    std::string sig;
    bool hasMagic = false; // magic is an array
    std::vector<std::string> magic; // its strings
};

struct Identity
{
    std::string uid;
    std::string atqa;
    std::string sak;
    std::string type;
    Bytes getver;
    Bytes sig;            // NTAG READ_SIG, SLIX2 READ SIGNATURE answer
    bool sigRead = false; // false: reader did not ask
    Bytes ats;
    std::vector<std::string> magic;
    bool magicChecked = false; // false: reader did not probe
    // NFC-V only
    Bytes dsfid;
    type5::SystemInfo system;

    bool isValid() const { return !uid.empty(); }
    int uidBytes() const { return int(uid.size() / 2); }
    bool hasMagic(const std::string &feature) const;
#if OSC_FEATURE_TAG_REPORT
    bool isClassic() const;
#endif
    bool isNfcV() const;
    // Blocks of a MIFARE Classic tag, 0 otherwise
    int classicBlocks() const;
    // NTAG213/215/216 from GET_VERSION, empty otherwise
    std::string ntagModel() const;
    // NTAG and ICODE SLIX2; Unknown otherwise
    ntagsig::Origin origin() const;
    Text chipName() const;
};

// 4, 7, 8 or 10 bytes as hex
bool isUid(const std::string &uid);
#if OSC_FEATURE_PC_EXTRAS
// Typed with separators or 0x; empty: invalid
std::string typedUid(const std::string &text);
Text invalidUidText();
#endif

enum class Mode { Spoolman, OpenSpool, OpenPrintTag, TigerTag, BambuRead, BambuClone };

struct ModeFit
{
    Mode mode;
    bool possible = false;
    Text note;
};

// Ways to write a Bambu clone
enum class ClonePath {
    None,    // not possible, see reason
    Unknown, // reader did not probe: try CUID write
    Cuid,    // Gen 2: bambuwrite
    Fuid,    // write-once UID: bambuwrite
    Ufuid,   // USCUID backdoor write, then seal
    Gen4Gtu, // CF backdoor write
};

// UID as upper-case hex, empty if invalid
std::string cleanUid(const std::string &uid);
SelectReply selectReply(const Reply &reply);
Identity fromReply(const SelectReply &reply);
#if OSC_FEATURE_TAG_REPORT
Text describe(const Identity &identity);
// For commands that need an NFC-V tag
Text notNfcV(const Identity &identity);
std::vector<Text> magicDescriptions(const Identity &identity);
#endif
#if OSC_FEATURE_PC_EXTRAS
// A select reply without a usable UID
Text unexpectedUid();
#endif
// Empty unless NTAG or SLIX2 fails the check
Text originWarning(const Identity &identity);
// Name of a write gate mode, else null
const char *gateName(Mode mode);
// May the mode handle this tag at all?
bool modePossible(const Identity &identity, Mode mode);
#if OSC_FEATURE_TAG_REPORT
Text modeName(Mode mode);
std::vector<ModeFit> modes(const Identity &identity);
#endif
// The BambuRead entry of modes()
ModeFit bambuReadFit(const Identity &identity);
ClonePath clonePath(const Identity &identity, Text *reason);
// Block 0 by ordinary write: Cuid, Fuid, None
ClonePath directPath(const Identity &identity, int probe = -1); // probe: Report::block0Writable

} // namespace osc::tagid

#endif // OSC_TAGIDENTITY_H

#include "OscTagIdentity.h"

#include "OscProtocol.h"
#include "OscSpoolman.h"
#include "OscStrings.h"

#include <algorithm>

namespace osc::tagid {

namespace {

// Hex pairs, plus one final \n (old regex)
bool isHex(const std::string &text)
{
    size_t n = text.size();
    if (n > 0 && text[n - 1] == '\n')
        --n;
    if (n == 0 || n % 2 != 0)
        return false;
    for (size_t i = 0; i < n; ++i) {
        const char c = text[i];
        if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f')))
            return false;
    }
    return true;
}

// Hex digits only, as QByteArray::fromHex reads them
Bytes bytesOf(const std::string &hex)
{
    Bytes out;
    fromHex(hex.substr(0, hex.size() - (!hex.empty() && hex.back() == '\n' ? 1 : 0)), &out);
    return out;
}

Bytes hexBytes(const std::string &text)
{
    return isHex(text) ? bytesOf(text) : Bytes();
}

// GET_VERSION byte 2 low nibble, AN10833 Table 1
int productType(const Bytes &getver)
{
    return getver.size() == 8 ? static_cast<unsigned char>(getver[2]) & 0x0F : -1;
}

Text literal(const std::string &text)
{
    return Text("", "%1").arg(text);
}

} // namespace

std::string cleanUid(const std::string &uid)
{
    return toHex(bytesOf(uid));
}

bool Identity::hasMagic(const std::string &feature) const
{
    return std::find(magic.begin(), magic.end(), feature) != magic.end();
}

#if OSC_FEATURE_TAG_REPORT
bool Identity::isClassic() const
{
    return classicBlocks() > 0;
}
#endif // OSC_FEATURE_TAG_REPORT

bool Identity::isNfcV() const
{
    return type == TypeIso15693;
}

int Identity::classicBlocks() const
{
    if (type == "MIFARE_MINI")
        return 20;
    if (type == "MIFARE_1K")
        return 64;
    if (type == "MIFARE_4K")
        return 256;
    return 0;
}

std::string Identity::ntagModel() const
{
    if (productType(getver) != 0x04)
        return {};
    // Storage byte, NTAG21x data sheet Table 28
    switch (static_cast<unsigned char>(getver[6])) {
    case 0x0F:
        return "NTAG213";
    case 0x11:
        return "NTAG215";
    case 0x13:
        return "NTAG216";
    default:
        return {};
    }
}

ntagsig::Origin Identity::origin() const
{
    if (isNfcV()) {
        if (!type5::isSlix2(cleanUid(uid)))
            return ntagsig::Origin::Unknown;
        // Signed UID: least significant byte first
        Bytes message = bytesOf(uid);
        std::reverse(message.begin(), message.end());
        return ntagsig::origin(message, sig, sigRead, ntagsig::Key::Icode);
    }
    if (ntagModel().empty())
        return ntagsig::Origin::Unknown;
    return ntagsig::origin(bytesOf(uid), sig, sigRead);
}

Text Identity::chipName() const
{
    if (isNfcV()) {
        const Text name = type5::chipName(cleanUid(uid), system.icRef);
        //: %1 = NTAG model or ICODE SLIX2
        return origin() == ntagsig::Origin::Other ? OSC_TR("tagid", "%1 clone").arg(name)
                                                   : name;
    }
    const std::string model = ntagModel();
    if (!model.empty()) {
        const auto vendor = static_cast<unsigned char>(getver[1]);
        if (vendor != 0x04) {
            //: %1 = NTAG model
            return OSC_TR("tagid", "%1 compatible").arg(model);
        }
        //: %1 = NTAG model or ICODE SLIX2
        return origin() == ntagsig::Origin::Other ? OSC_TR("tagid", "%1 clone").arg(model)
                                                   : literal(model);
    }
    if (productType(getver) == 0x03)
        return literal("MIFARE Ultralight EV1");
    if (productType(getver) == 0x04)
        return OSC_TR("tagid", "NTAG (unknown size)");
    const Text uid7 = uidBytes() == 7 ? OSC_TR("tagid", " (7-byte UID)") : Text();
    switch (classicBlocks()) {
    case 20:
        return Text("", "%1%2").arg("MIFARE Mini").arg(uid7);
    case 64:
        return Text("", "%1%2").arg("MIFARE Classic 1K").arg(uid7);
    case 256:
        return Text("", "%1%2").arg("MIFARE Classic 4K").arg(uid7);
    default:
        break;
    }
    if (type == "ULTRALIGHT_NTAG")
        return OSC_TR("tagid", "MIFARE Ultralight, Ultralight C or NTAG203");
    return OSC_TR("tagid", "Unknown tag (SAK %1)").arg(sak);
}

SelectReply selectReply(const Reply &reply)
{
    const JsonObject &m = reply.message;
    SelectReply r;
    r.status = stringAt(m, SP_KEY_STATUS);
    r.uid = stringAt(m, SP_KEY_UID);
    r.atqa = stringAt(m, SP_KEY_ATQA);
    r.sak = stringAt(m, SP_KEY_SAK);
    r.type = stringAt(m, SP_KEY_TYPE);
    r.getver = stringAt(m, SP_KEY_GETVER);
    r.ats = stringAt(m, SP_KEY_ATS);
    r.dsfid = stringAt(m, SP_KEY_DSFID);
    r.sysinfo = stringAt(m, type5::KeySystemInfo);
    r.hasSig = jsonValue(m, SP_KEY_SIG).kind == JsonValue::Kind::String;
    r.sig = stringAt(m, SP_KEY_SIG);
    r.hasMagic = reply.hasMagic;
    r.magic = reply.magic;
    return r;
}

Identity fromReply(const SelectReply &reply)
{
    Identity id;
    if (reply.status != SP_ST_OK || !isHex(reply.uid))
        return id;
    id.uid = upperAscii(reply.uid);
    id.atqa = upperAscii(reply.atqa);
    id.sak = upperAscii(reply.sak);
    id.type = reply.type;
    id.getver = hexBytes(reply.getver);
    id.sigRead = reply.hasSig; // empty: the tag did not answer
    id.sig = reply.hasSig ? hexBytes(reply.sig) : Bytes();
    id.ats = hexBytes(reply.ats);
    id.dsfid = hexBytes(reply.dsfid);
    id.system = type5::parseSystemInfo(hexBytes(reply.sysinfo), false);
    id.magicChecked = reply.hasMagic;
    if (reply.hasMagic)
        id.magic = reply.magic;
    return id;
}

#if OSC_FEATURE_TAG_REPORT
Text describe(const Identity &identity)
{
    if (identity.isNfcV()) {
        //: %1 = chip, %2 = UID, %3 = DSFID
        const Text text = OSC_TR("tagid", "%1, UID %2, DSFID %3")
                              .arg(identity.chipName())
                              .arg(identity.uid)
                              .arg(toHex(identity.dsfid));
        const Text afi = identity.system.afi.empty() ? Text()
                                                     : OSC_TR("tagid", ", AFI %1").arg(toHex(identity.system.afi));
        const Text blocks = identity.system.blocks <= 0
                                ? Text()
                                : OSC_TR("tagid", ", %1 blocks of %2 bytes")
                                      .arg(identity.system.blocks)
                                      .arg(identity.system.blockSize);
        return Text("", "%1%2%3").arg(text).arg(afi).arg(blocks);
    }
    //: %1 = chip, %2 = UID, %3 = ATQA, %4 = SAK
    const Text text = OSC_TR("tagid", "%1, UID %2, ATQA %3, SAK %4")
                          .arg(identity.chipName())
                          .arg(identity.uid)
                          .arg(identity.atqa)
                          .arg(identity.sak);
    const Text ats = identity.ats.empty() ? Text() : OSC_TR("tagid", ", ATS %1").arg(toHex(identity.ats));
    return Text("", "%1%2").arg(text).arg(ats);
}

Text notNfcV(const Identity &identity)
{
    //: %1 = what the tag is
    return OSC_TR("tagid", "This is no NFC-V tag (ISO 15693): %1").arg(describe(identity));
}
#endif // OSC_FEATURE_TAG_REPORT

#if OSC_FEATURE_PC_EXTRAS
Text unexpectedUid()
{
    return OSC_TR("tagid", "Unexpected answer from the reader (UID).");
}
#endif // OSC_FEATURE_PC_EXTRAS

Text originWarning(const Identity &identity)
{
    if (identity.origin() != ntagsig::Origin::Other)
        return {};
    return OSC_TR("tagid", "Not an NXP original: the tag may behave differently.");
}

#if OSC_FEATURE_TAG_REPORT
std::vector<Text> magicDescriptions(const Identity &identity)
{
    if (identity.isNfcV())
        return {};
    if (!identity.magicChecked)
        return {OSC_TR("tagid", "Magic card features not checked (the reader cannot probe).")};
    if (identity.magic.empty())
        return {OSC_TR("tagid", "No magic card features found.")};
    std::vector<Text> out;
    for (const std::string &m : identity.magic) {
        if (m == SP_MAGIC_GEN1A)
            out.push_back(OSC_TR("tagid", "Gen 1a: UID changeable through the backdoor commands 40/43."));
        else if (m == SP_MAGIC_GEN1B)
            out.push_back(OSC_TR("tagid", "Gen 1b: backdoor command 40 without 43."));
        else if (m == SP_MAGIC_USCUID)
            out.push_back(OSC_TR("tagid", "USCUID/UFUID: configuration readable through the backdoor (sealable)."));
        else if (m == SP_MAGIC_GDM)
            out.push_back(OSC_TR("tagid", "GDM: magic authentication (command 80)."));
        else if (m == SP_MAGIC_GEN2)
            out.push_back(OSC_TR("tagid", "Gen 2 (CUID): block 0 writable with normal write commands."));
        else if (m == SP_MAGIC_FUID)
            out.push_back(OSC_TR("tagid", "FUID: UID can be written once and is not written yet (AA55C396)."));
        else if (m == SP_MAGIC_GEN3)
            out.push_back(OSC_TR("tagid", "Gen 3: block 0 readable without authentication (APDU commands)."));
        else if (m == SP_MAGIC_GEN4GTU)
            out.push_back(OSC_TR("tagid", "Gen 4 GTU (Ultimate): CF commands with the default password."));
        else if (m == SP_MAGIC_NTAG21X)
            out.push_back(OSC_TR("tagid", "Magic NTAG21x: hidden configuration pages (F0h)."));
        else
            out.push_back(OSC_TR("tagid", "%1 (unknown feature).").arg(m));
    }
    return out;
}
#endif // OSC_FEATURE_TAG_REPORT

const char *gateName(Mode mode)
{
    switch (mode) {
    case Mode::Spoolman:
        return "Spoolman";
    case Mode::OpenSpool:
        return "OpenSpool";
    case Mode::OpenPrintTag:
        return "OpenPrintTag";
    case Mode::TigerTag:
        return "TigerTag";
    case Mode::BambuRead:
    case Mode::BambuClone:
        break;
    }
    return nullptr;
}

#if OSC_FEATURE_TAG_REPORT
Text modeName(Mode mode)
{
    if (const char *key = gateName(mode))
        return literal(key);
    return mode == Mode::BambuRead ? OSC_TR("tagid", "Bambu Lab: read original")
                                   : OSC_TR("tagid", "Bambu Lab: clone target");
}
#endif // OSC_FEATURE_TAG_REPORT

ClonePath directPath(const Identity &identity, int probe)
{
    if (identity.hasMagic(SP_MAGIC_FUID))
        return ClonePath::Fuid;
    if (identity.hasMagic(SP_MAGIC_GEN2))
        return ClonePath::Cuid;
    // Gen 3, GDM: OmniSpool cannot write them
    if (probe == 1 && !identity.hasMagic(SP_MAGIC_GEN3) && !identity.hasMagic(SP_MAGIC_GDM))
        return ClonePath::Cuid;
    return ClonePath::None;
}

ClonePath clonePath(const Identity &identity, Text *reason)
{
    const auto fail = [reason](const Text &text) {
        if (reason)
            *reason = text;
        return ClonePath::None;
    };
    if (identity.classicBlocks() != 64)
        return fail(OSC_TR("tagid", "A Bambu Lab clone needs a MIFARE Classic 1K card."));
    if (identity.uidBytes() != 4)
        return fail(OSC_TR("tagid", "A Bambu Lab clone needs a card with a 4-byte UID."));
    if (!identity.magicChecked)
        return ClonePath::Unknown;
    if (identity.hasMagic(SP_MAGIC_GEN4GTU))
        return ClonePath::Gen4Gtu;
    if (identity.hasMagic(SP_MAGIC_USCUID))
        return ClonePath::Ufuid;
    if (const ClonePath direct = directPath(identity); direct != ClonePath::None)
        return direct;
    if (identity.hasMagic(SP_MAGIC_GEN1A) || identity.hasMagic(SP_MAGIC_GEN1B)) {
        return fail(OSC_TR("tagid", "The AMS rejects Gen 1 tags.").as(Text::Meaning::Stays));
    }
    if (identity.hasMagic(SP_MAGIC_GEN3))
        return fail(OSC_TR("tagid", "OmniSpool cannot write Gen 3 tags.").as(Text::Meaning::Stays));
    if (identity.hasMagic(SP_MAGIC_GDM))
        return fail(OSC_TR("tagid", "OmniSpool cannot write GDM tags.").as(Text::Meaning::Stays));
    return fail(OSC_TR("tagid", "The UID of this tag cannot be changed at the moment. If it is a Gen 2 tag (CUID), "
                                "reset it first."));
}

ModeFit bambuReadFit(const Identity &identity)
{
    if (identity.classicBlocks() == 64)
        return {Mode::BambuRead, true, OSC_TR("tagid", "only genuine Bambu Lab tags (keys derived from the UID)")};
    return {Mode::BambuRead, false, OSC_TR("tagid", "Bambu Lab tags are MIFARE Classic 1K")};
}

bool modePossible(const Identity &identity, Mode mode)
{
    if (!identity.isValid())
        return false;
    switch (mode) {
    case Mode::Spoolman:
        return true;
    case Mode::OpenSpool:
        return !identity.ntagModel().empty() || identity.classicBlocks() == 64 || identity.classicBlocks() == 256;
    case Mode::OpenPrintTag:
        return identity.isNfcV();
    case Mode::TigerTag:
        return !identity.ntagModel().empty();
    case Mode::BambuRead:
        return bambuReadFit(identity).possible;
    case Mode::BambuClone: {
        Text reason;
        const ClonePath path = clonePath(identity, &reason);
        return path != ClonePath::None && path != ClonePath::Unknown;
    }
    }
    return false;
}

#if OSC_FEATURE_TAG_REPORT
std::vector<ModeFit> modes(const Identity &identity)
{
    std::vector<ModeFit> out;
    if (!identity.isValid())
        return out;

    out.push_back({Mode::Spoolman, true, OSC_TR("tagid", "links the UID only, nothing is written onto the tag")});

    ModeFit openSpool{Mode::OpenSpool, modePossible(identity, Mode::OpenSpool), Text()};
    const std::string model = identity.ntagModel();
    if (!model.empty()) {
        const Text base = model == "NTAG213" ? OSC_TR("tagid", "NDEF on NTAG213, only if the data fits (144 bytes)")
                                             : OSC_TR("tagid", "NDEF on %1").arg(model);
        const Text magic = identity.hasMagic(SP_MAGIC_NTAG21X)
                               ? OSC_TR("tagid", "; magic NTAG: whether it behaves like a genuine NTAG is not tested")
                               : Text();
        const Text clone = identity.origin() == ntagsig::Origin::Other
                               ? OSC_TR("tagid", "; not an NXP original, may behave differently")
                               : Text();
        openSpool.note = Text("", "%1%2%3").arg(base).arg(magic).arg(clone);
    } else if (identity.classicBlocks() == 64 || identity.classicBlocks() == 256) {
        const Text base = OSC_TR("tagid", "NDEF on MIFARE Classic (NXP AN1304); of the known readers only "
                                          "OpenSpool's ESPHome firmware reads it");
        const Text uid7 = identity.uidBytes() == 7
                              ? OSC_TR("tagid", "; with a 7-byte UID only if built with ESPHome 2026.10.0 or newer")
                              : Text();
        openSpool.note = Text("", "%1%2").arg(base).arg(uid7);
    } else if (identity.classicBlocks() == 20) {
        openSpool.note = OSC_TR("tagid", "OpenSpool needs a MIFARE Classic tag with 1K or 4K");
    } else if (identity.isNfcV()) {
        openSpool.note = OSC_TR("tagid", "needs an NTAG21x or a MIFARE Classic 1K/4K tag");
    } else if (identity.type == "ULTRALIGHT_NTAG") {
        openSpool.note = OSC_TR("tagid", "other NFC Forum Type 2 tags are planned (ROADMAP)");
    } else {
        openSpool.note = OSC_TR("tagid", "unknown chip");
    }
    out.push_back(openSpool);

    const bool openPrintTag = modePossible(identity, Mode::OpenPrintTag);
    if (!openPrintTag)
        out.push_back({Mode::OpenPrintTag, false,
                       OSC_TR("tagid", "needs an ISO 15693 (NFC-V) tag such as ICODE SLIX2")});
    else if (type5::isSlix2(cleanUid(identity.uid)))
        out.push_back({Mode::OpenPrintTag, true,
                       OSC_TR("tagid", "NDEF on ICODE SLIX2, with password protection or lock if wanted")});
    else
        out.push_back({Mode::OpenPrintTag, true, OSC_TR("tagid", "NDEF on NFC-V; protection only on ICODE SLIX2")});

    if (modePossible(identity, Mode::TigerTag))
        out.push_back({Mode::TigerTag, true, Text()});
    else
        out.push_back({Mode::TigerTag, false, OSC_TR("tagid", "needs an NTAG213, NTAG215 or NTAG216")});

    out.push_back(bambuReadFit(identity));

    Text reason;
    switch (clonePath(identity, &reason)) {
    case ClonePath::None:
        if (identity.classicBlocks() == 64 && identity.uidBytes() == 4 && reason.meaning() != Text::Meaning::Stays)
            reason = OSC_TR("tagid", "No magic tag found. A used Gen 2 tag (CUID) is only recognized when a clone is "
                                     "written.");
        out.push_back({Mode::BambuClone, false, reason});
        break;
    case ClonePath::Unknown:
        out.push_back({Mode::BambuClone, false, OSC_TR("tagid", "this reader cannot write clones yet")});
        break;
    case ClonePath::Cuid:
        out.push_back({Mode::BambuClone, true,
                       OSC_TR("tagid", "Gen 2 (CUID): the AMS can make the tag unusable")});
        break;
    case ClonePath::Fuid:
        out.push_back({Mode::BambuClone, true, OSC_TR("tagid", "FUID: the UID can be written only once")});
        break;
    case ClonePath::Ufuid:
        out.push_back({Mode::BambuClone, true,
                       OSC_TR("tagid", "UFUID/USCUID: written through the backdoor, then sealed for good")});
        break;
    case ClonePath::Gen4Gtu:
        out.push_back({Mode::BambuClone, true,
                       OSC_TR("tagid", "Gen 4 GTU: written through the backdoor with the default password")});
        break;
    }
    return out;
}
#endif // OSC_FEATURE_TAG_REPORT

bool isUid(const std::string &uid)
{
    Bytes bytes;
    const size_t digits = uid.size();
    return (digits == 8 || digits == 14 || digits == 16 || digits == 20) && fromHex(uid, &bytes);
}

#if OSC_FEATURE_PC_EXTRAS
std::string typedUid(const std::string &text)
{
    const std::string uid = spoolman::normalizeUid(text);
    return isUid(uid) ? uid : std::string();
}
#endif // OSC_FEATURE_PC_EXTRAS

} // namespace osc::tagid

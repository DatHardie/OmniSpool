#include "OscWriteCheck.h"

#include "OscMfc.h"
#include "OscNtag.h"
#include "OscOpenPrintTagPlan.h"
#include "OscTagReset.h"

#include <algorithm>

namespace osc::writecheck {

namespace {

using taganalysis::Content;
using taganalysis::Family;
using taganalysis::Report;
using taganalysis::Sector;
using taganalysis::SectorKind;

std::vector<Text> wrongFamily(const Report &report)
{
    if (report.family == Family::None)
        return {OSC_TR("writecheck", "No tag identified.")};
    return {OSC_TR("writecheck", "OpenSpool needs an NTAG21x or a MIFARE Classic 1K/4K tag.")};
}

std::vector<Text> classicNdef(const Report &report, const Bytes &message)
{
    const int blocks = report.identity.classicBlocks();
    if (blocks != 64 && blocks != 256)
        return {OSC_TR("writecheck", "OmniSpool writes NDEF only on MIFARE Classic 1K and 4K.")};
    if (report.content == Content::Bambu)
        return {OSC_TR("writecheck", "The tag holds Bambu Lab data.")};
    taganalysis::SectorReasons reasons;
    for (const Sector &s : report.sectors) {
        mfc::Conditions c;
        if (!s.opened()) {
            reasons.add(s.index, OSC_TR("writecheck", "no known key fits."));
        } else if (s.kind != SectorKind::Transport && s.kind != SectorKind::Mad && s.kind != SectorKind::Ndef) {
            reasons.add(s.index, OSC_TR("writecheck", "neither blank nor NDEF formatted."));
        } else if (s.kind == SectorKind::Ndef && mfc::decodeAccess(s.access, &c) && !mfc::dataWritable(c[0], true)) {
            reasons.add(s.index, OSC_TR("writecheck", "locked for good (access bits %1).").arg(toHex(s.access)));
        }
    }
    std::vector<Text> out = reasons.list();
    Text error;
    mfc::planNdef(blocks, message, mfc::Protection::None, {}, &error);
    if (!error.isEmpty())
        out.push_back(error);
    return out;
}

} // namespace

std::vector<Text> openSpool(const Report &report, const Bytes &ndefMessage, TagProtection protection)
{
    switch (report.family) {
    case Family::Ntag: {
        if (!report.ntag.isValid())
            return {OSC_TR("writecheck", "The NTAG memory could not be read, not even with the stored passwords.")};
        const Text error = ntag::planWrite(report.ntag, ndefMessage).error;
        if (!error.isEmpty())
            return {error};
        // Protection lives in the configuration pages
        const bool changes = protection == TagProtection::Password || protection == TagProtection::Lock
                             || (protection == TagProtection::None && report.ntag.isPasswordProtected());
        if (changes && report.ntag.configLocked())
            return {OSC_TR("writecheck", "The configuration is locked for good (CFGLCK); the protection of this tag "
                                         "cannot be changed.")};
        return {};
    }
    case Family::Classic:
        return classicNdef(report, ndefMessage);
    case Family::None:
    case Family::Type5:
    case Family::Other:
        break;
    }
    return wrongFamily(report);
}

Text noPassword()
{
    return OSC_TR("writecheck", "The tag has no password protection.").as(Text::Meaning::NotProtected);
}

Text unknownPassword()
{
    return OSC_TR("tagreset", "A password protects the tag, and OmniSpool does not know it.")
        .as(Text::Meaning::PasswordUnknown);
}

bool passwordUnknown(const Report &report)
{
    if (report.family == Family::Ntag)
        return report.ntag.isPasswordProtected() && report.ntagPassword.empty();
    if (report.family == Family::Type5)
        return report.type5.nxp.isProtected();
    // The job tries the transport key and the passwords
    return report.family == Family::Classic
           && std::any_of(report.sectors.begin(), report.sectors.end(), [](const Sector &s) {
                  return s.kind == SectorKind::Ndef && s.keyB.key != mfc::transportKey()
                         && s.keyB.source != tagkeys::Source::Password;
              });
}

bool countsPasswords(const Report &report)
{
    return report.family == Family::Ntag && report.ntag.limitsPasswords();
}

std::vector<Text> openSpoolUnprotect(const Report &report)
{
    if (report.family == Family::Ntag) {
        if (!report.ntag.isValid())
            return {OSC_TR("writecheck", "The NTAG memory could not be read, not even with the stored passwords.")};
        if (!report.ntag.isPasswordProtected())
            return {noPassword()};
        if (report.ntag.configLocked())
            return {OSC_TR("writecheck", "The configuration is locked for good (CFGLCK).")};
        return {};
    }
    if (report.family != Family::Classic)
        return wrongFamily(report);
    if (report.content == Content::Bambu)
        return {OSC_TR("writecheck", "The tag holds Bambu Lab data.")};
    bool password = false;
    bool locked = false;
    for (const Sector &s : report.sectors) {
        mfc::Protection protection;
        if (s.kind != SectorKind::Ndef || !mfc::protectionOf(s.access, &protection))
            continue;
        password = password || protection == mfc::Protection::Password;
        locked = locked || protection == mfc::Protection::Lock;
    }
    if (locked)
        return {OSC_TR("writecheck", "The tag is locked for good.")};
    if (!password)
        return {noPassword()};
    return {};
}

Question removesPassword(const std::string &name)
{
    const Text text =
        name.empty() ? OSC_TR("OsdMode", "A password protects this tag. Write protection is set to none: writing "
                                         "removes the password, then anyone can change the tag.")
                     : OSC_TR("OsdMode", "The password “%1” protects this tag. Write protection is set to none: "
                                         "writing removes the password, then anyone can change the tag.").arg(name);
    return {"protection-remove", Question::Kind::Warning, OSC_TR("OsdMode", "Remove password?"), text,
            OSC_TR("OpenSpoolTab", "Write tag"), {}};
}

std::vector<Text> bambuClone(const Report &report)
{
    Text reason;
    switch (tagid::clonePath(report.identity, &reason)) {
    case tagid::ClonePath::None:
        return {reason};
    case tagid::ClonePath::Ufuid:
    case tagid::ClonePath::Gen4Gtu:
        return {}; // backdoor writes need no keys
    case tagid::ClonePath::Unknown:
    case tagid::ClonePath::Cuid:
    case tagid::ClonePath::Fuid:
        break;
    }
    // Both clone paths need the transport key everywhere
    std::vector<int> used;
    for (const Sector &s : report.sectors) {
        if (s.kind != SectorKind::Transport)
            used.push_back(s.index);
    }
    if (used.empty())
        return {};
    //: %1 = sector list
    return {(used.size() == 1 ? OSC_TR("writecheck", "Sector %1 is not in the blank state (blank: keys "
                                                     "FFFFFFFFFFFF, access bits FF0780); a full clone needs a "
                                                     "blank card.")
                              : OSC_TR("writecheck", "Sectors %1 are not in the blank state (blank: keys "
                                                     "FFFFFFFFFFFF, access bits FF0780); a full clone needs a "
                                                     "blank card."))
                .arg(taganalysis::sectorList(used))};
}

std::vector<Text> reset(const Report &report)
{
    return tagreset::plan(report).blockers;
}

std::vector<Text> type5Block(const Report &report, int block, const Bytes &data)
{
    if (report.family == Family::None)
        return {OSC_TR("writecheck", "No tag identified.")};
    if (report.family != Family::Type5)
        return {OSC_TR("writecheck", "This needs an NFC-V tag (ISO 15693).")};
    const type5::Memory &memory = report.type5;
    if (!memory.isRead())
        return {OSC_TR("writecheck", "The memory of the tag could not be read.")};
    if (block < 0 || size_t(block) >= memory.blocks.size())
        //: %1 = block, %2 = last block of the tag
        return {OSC_TR("writecheck", "The tag has no block %1 (last block: %2).")
                    .arg(block)
                    .arg(static_cast<long long>(memory.blocks.size()) - 1)};
    // WRITE SINGLE BLOCK: one byte block number
    if (block > 0xFF)
        return {OSC_TR("writecheck", "Only blocks 0 to 255 can be written.")};
    if (data.size() != size_t(memory.blockSize))
        //: %1 = bytes given, %2 = bytes of a block
        return {OSC_TR("writecheck", "A block of this tag has %2 bytes, not %1.")
                    .arg(data.size())
                    .arg(memory.blockSize)};
    if (type5::isCounterBlock(tagid::cleanUid(report.identity.uid), block))
        return {OSC_TR("writecheck", "Block 79 of an ICODE SLIX2 holds a counter, not data.")};
    const type5::Block &b = memory.blocks[size_t(block)];
    if (b.locked == 1)
        return {OSC_TR("writecheck", "Block %1 is locked.").arg(block)};
    if (b.data.empty())
        return {OSC_TR("writecheck", "Block %1 is not readable (password protection); the result could not be "
                                     "checked.")
                    .arg(block)};
    if (b.locked < 0)
        return {OSC_TR("writecheck", "The tag does not tell whether block %1 is locked.").arg(block)};
    return {};
}

Text protectionUntold(const Report &report)
{
    if (report.type5.nxp.valid || !type5::isSlix2(tagid::cleanUid(report.identity.uid)))
        return {};
    return OSC_TR("writecheck", "The tag does not tell whether a password protects it.");
}

std::vector<Text> type5BlockOpen(const Report &report, int block, const Bytes &data)
{
    std::vector<Text> reasons = type5Block(report, block, data);
    if (!reasons.empty())
        return reasons;
    if (const Text untold = protectionUntold(report); !untold.isEmpty())
        return {untold};
    if (report.type5.nxp.writeProtected(block))
        return {OSC_TR("writecheck", "Block %1 is protected by a password.").arg(block)};
    return {};
}

std::vector<Text> openPrintTag(const opt::Spec &spec, const Report &report, const opt::Request &request)
{
    return opt::plan(spec, report, request).blockers;
}

std::vector<Text> openPrintTagUnprotect(const opt::Spec &spec, const Report &report)
{
    opt::Request request;
    request.unprotectOnly = true;
    return openPrintTag(spec, report, request);
}

} // namespace osc::writecheck

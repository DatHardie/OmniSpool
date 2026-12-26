#include "OscWriteCheck.h"

#include "OscBambu.h"
#include "OscMfc.h"
#include "OscNtag.h"
#include "OscOpenPrintTagPlan.h"
#include "OscStrings.h"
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

Text unchangeable()
{
    return OSC_TR("writecheck", "The protection of this tag can never be changed again.").as(Text::Meaning::Stays);
}

// Directory beside blank sectors: formatting writes it last
Text partlyFormatted(const Report &report)
{
    const std::vector<Sector> &all = report.sectors;
    if (all.empty() || all[0].kind != SectorKind::Mad
        || std::none_of(all.begin(), all.end(), [](const Sector &s) { return s.kind == SectorKind::Transport; }))
        return {};
    return OSC_TR("writecheck", "The tag is only partly formatted.");
}

// A lock stopped; the same data finishes it
bool lockStopped(const Report &report, const Bytes &message)
{
    bool found = false;
    if (taganalysis::ndefMessage(report, &found) != message || !found)
        return false;
    bool locked = false;
    bool open = false;
    bool first = true;
    for (const Sector &s : report.sectors) {
        mfc::Protection p = mfc::Protection::None;
        if (s.kind == SectorKind::Mad) {
            open = open || (mfc::writableWithKeyB(s.access) && !s.keyB.isEmpty());
        } else if (s.kind == SectorKind::Ndef) {
            if (!mfc::protectionOf(s.access, &p) || p == mfc::Protection::Password)
                return false;
            // Locking starts there, the job looks there
            if (first && p != mfc::Protection::Lock)
                return false;
            first = false;
            (p == mfc::Protection::Lock ? locked : open) = true;
        }
    }
    return locked && open;
}

std::vector<Text> classicNdef(const Report &report, const Bytes &message, TagProtection protection)
{
    const int blocks = report.identity.classicBlocks();
    if (blocks != 64 && blocks != 256)
        return {OSC_TR("writecheck", "OpenSpool needs a MIFARE Classic tag with 1K or 4K.")};
    if (report.content == Content::Bambu)
        return {OSC_TR("writecheck", "The tag holds Bambu Lab data.")};
    const bool resumes = protection == TagProtection::Lock && lockStopped(report, message);
    taganalysis::SectorReasons reasons;
    for (const Sector &s : report.sectors) {
        mfc::Conditions c;
        if (!s.opened()) {
            reasons.add(s.index, OSC_TR("writecheck", "no known key fits."));
        } else if (s.kind != SectorKind::Transport && s.kind != SectorKind::Mad && s.kind != SectorKind::Ndef) {
            reasons.add(s.index, OSC_TR("writecheck", "neither blank nor NDEF formatted."));
        } else if (!resumes && s.kind == SectorKind::Ndef && mfc::decodeAccess(s.access, &c)
                   && !mfc::dataWritable(c[0], true)) {
            reasons.add(s.index, OSC_TR("writecheck", "locked for good (access bits %1).").arg(toHex(s.access)));
        }
    }
    std::vector<Text> out = reasons.list();
    if (const Text partly = partlyFormatted(report); !partly.isEmpty())
        out.push_back(partly);
    Text error;
    mfc::planNdef(blocks, message, mfc::Protection::None, {}, &error);
    if (!error.isEmpty())
        out.push_back(error);
    return out;
}

Text fixedUid()
{
    return OSC_TR("tagid", "The UID of this tag cannot be changed.").as(Text::Meaning::Stays);
}

// The probe of block 0 got no answer
Text uidUntold()
{
    return OSC_TR("writecheck", "OmniSpool could not check whether the UID of this tag can be changed. Place the tag on "
                                "the reader again and repeat.")
        .as(Text::Meaning::Stays);
}

Text notEmpty()
{
    return OSC_TR("writecheck", "The tag is not empty; a clone needs an empty tag.");
}

// A FUID tag takes block 0 only once
bool keepsUidOf(const Report &report, const bambu::Dump &dump)
{
    Text reason;
    return clonePath(report, &reason) == tagid::ClonePath::None && reason.meaning() != Text::Meaning::Stays
           && dump.isValid() && equalNoCase(report.identity.uid, dump.uid) && report.sectors.size() == 16
           && slice(report.sectors[0].blocks, 0, 16) == slice(dump.data, 0, 16);
}

// Blank, or written before the clone stopped
bool takesDump(const Sector &s, const Bytes &want)
{
    for (size_t at = s.index == 0 ? 16 : 0; at < 48; at += 16) {
        const Bytes block = slice(s.blocks, at, 16);
        if (block != Bytes(16, '\0') && block != slice(want, at, 16))
            return false;
    }
    return s.kind == SectorKind::Transport;
}

} // namespace

std::vector<Text> openSpool(const Report &report, const Bytes &ndefMessage, TagProtection protection)
{
    switch (report.family) {
    case Family::Ntag: {
        if (!report.ntag.isValid())
            return {OSC_TR("writecheck", "The tag could not be read, not even with the saved passwords.")};
        const Text error = ntag::planWrite(report.ntag, ndefMessage).error;
        if (!error.isEmpty())
            return {error};
        // Protection lives in the configuration pages
        const bool changes = protection == TagProtection::Password || protection == TagProtection::Lock
                             || (protection == TagProtection::None && report.ntag.isPasswordProtected());
        if (changes && report.ntag.configLocked())
            return {unchangeable()};
        return {};
    }
    case Family::Classic:
        return classicNdef(report, ndefMessage, protection);
    case Family::None:
    case Family::Type5:
    case Family::Other:
        break;
    }
    return wrongFamily(report);
}

std::vector<Text> tigerTag(const Report &report)
{
    if (report.family == Family::None)
        return {OSC_TR("writecheck", "No tag identified.")};
    if (report.family != Family::Ntag)
        return {OSC_TR("writecheck", "TigerTag needs an NTAG213, NTAG215 or NTAG216.")};
    if (!report.ntag.isValid())
        return {OSC_TR("writecheck", "The tag could not be read, not even with the saved passwords.")};
    if (report.ntag.isReadOnly())
        return {OSC_TR("writecheck", "The tag is locked for good.")};
    if (!report.ntag.isPasswordProtected())
        return {};
    // Other programs write TigerTags, too
    if (report.ntag.configLocked())
        return {unchangeable()};
    if (passwordUnknown(report))
        return {unknownPassword()};
    return {OSC_TR("writecheck", "TigerTag works without a password only. Reset the tag first.")};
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
    // The job tries transport key and passwords
    return report.family == Family::Classic
           && std::any_of(report.sectors.begin(), report.sectors.end(), [](const Sector &s) {
                  return s.kind == SectorKind::Ndef && s.keyB.key != mfc::transportKey()
                         && s.keyB.source != tagkeys::Source::Password;
              });
}

bool directoryPasswordUnknown(const Report &report)
{
    // Same access bits with and without a password
    return taganalysis::protectionOf(report) == TagProtection::None
           && std::any_of(report.sectors.begin(), report.sectors.end(), [](const Sector &s) {
                  return s.kind == SectorKind::Mad && s.keyB.isEmpty() && mfc::writableWithKeyB(s.access);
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
            return {OSC_TR("writecheck", "The tag could not be read, not even with the saved passwords.")};
        if (!report.ntag.isPasswordProtected())
            return {noPassword()};
        if (report.ntag.configLocked())
            return {unchangeable()};
        return {};
    }
    if (report.family != Family::Classic)
        return wrongFamily(report);
    if (report.content == Content::Bambu)
        return {OSC_TR("writecheck", "The tag holds Bambu Lab data.")};
    const std::optional<TagProtection> protection = taganalysis::protectionOf(report);
    if (protection == TagProtection::Lock)
        return {OSC_TR("writecheck", "The tag is locked for good.")};
    if (directoryPasswordUnknown(report))
        return {OSC_TR("writecheck", "The directory of this tag has a key OmniSpool does not know, from an earlier "
                                     "password or another program. If you know the password, choose it and try again.")
                    .as(Text::Meaning::PasswordUnknown)};
    if (protection != TagProtection::Password)
        return {noPassword()};
    if (const Text partly = partlyFormatted(report); !partly.isEmpty())
        return {partly};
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

Question overwrites(const char *id, taganalysis::Content content, const Text &detail)
{
    Text name = taganalysis::contentName(content);
    if (!detail.isEmpty())
        name = Text("", "%1 (%2)").arg(name).arg(detail);
    //: %1 = content
    const Text text = OSC_TR("OpenPrintTagWrite", "The tag holds other data (%1). It will be lost.");
    return {id, Question::Kind::Warning, OSC_TR("OpenPrintTagWrite", "Overwrite tag"), Text(text).arg(name),
            OSC_TR("OpenPrintTagWrite", "Overwrite"), {}};
}

tagid::ClonePath clonePath(const Report &report, Text *reason)
{
    const tagid::ClonePath path = tagid::clonePath(report.identity, reason);
    const bool fits = report.identity.classicBlocks() == 64 && report.identity.uidBytes() == 4;
    if (path == tagid::ClonePath::None && fits && reason->meaning() != Text::Meaning::Stays)
        return tagid::directPath(report.identity, report.block0Writable);
    return path;
}

bool cloneNeedsReset(const Report &report)
{
    Text reason;
    const tagid::ClonePath path = clonePath(report, &reason);
    return (path == tagid::ClonePath::Cuid || path == tagid::ClonePath::Fuid)
           && std::any_of(report.sectors.begin(), report.sectors.end(),
                          [](const Sector &s) { return s.kind != SectorKind::Transport; });
}

std::vector<Text> bambuClone(const Report &report)
{
    Text reason;
    switch (clonePath(report, &reason)) {
    case tagid::ClonePath::None:
        if (report.sectors.empty() || report.sectors[0].kind != SectorKind::Transport)
            return {reason};
        // Open with the transport key: probed for good
        if (report.identity.classicBlocks() == 64 && report.identity.uidBytes() == 4
            && reason.meaning() != Text::Meaning::Stays)
            return {report.block0Writable == 0 ? fixedUid() : uidUntold()};
        return {std::move(reason).as(Text::Meaning::Stays)};
    case tagid::ClonePath::Ufuid:
    case tagid::ClonePath::Gen4Gtu:
        return {}; // backdoor writes need no keys
    case tagid::ClonePath::Unknown:
        return {}; // the flow refuses; no reset helps
    case tagid::ClonePath::Cuid:
    case tagid::ClonePath::Fuid:
        break;
    }
    if (!cloneNeedsReset(report))
        return {};
    // Open with the transport key, and still no
    if (report.block0Writable == 0 && report.sectors[0].kind == SectorKind::Transport)
        return {fixedUid()};
    const tagreset::Plan plan = tagreset::plan(report);
    // Backdoor tag: its reset is another one
    if (plan.blockers.empty() && plan.classic.keysA.empty())
        return {notEmpty()};
    return plan.blockers;
}

std::vector<Text> bambuClone(const Report &report, const bambu::Dump &dump)
{
    if (!cloneRest(report, dump).empty())
        return {};
    // Emptied, it takes the rest
    if (keepsUidOf(report, dump) && tagreset::plan(report).blockers.empty()
        && std::any_of(report.sectors.begin(), report.sectors.end(), [&dump](const Sector &s) {
               return s.kind == SectorKind::Transport && !takesDump(s, slice(dump.data, size_t(s.index) * 64, 64));
           }))
        return {notEmpty()};
    return bambuClone(report);
}

std::vector<bool> cloneRest(const Report &report, const bambu::Dump &dump)
{
    if (!keepsUidOf(report, dump))
        return {};
    std::vector<bool> rest;
    for (const Sector &s : report.sectors) {
        const Bytes want = slice(dump.data, rest.size() * 64, 64);
        if (s.blocks.size() != want.size())
            return {};
        // Keys never read back
        const bool written = s.keyA.key == slice(want, 48, 6) && slice(s.blocks, 0, 48) == slice(want, 0, 48)
                             && slice(s.blocks, 54, 4) == slice(want, 54, 4);
        if (!written && !takesDump(s, want))
            return {};
        rest.push_back(!written);
    }
    const bool isDone = std::find(rest.begin(), rest.end(), true) == rest.end();
    return isDone ? std::vector<bool>() : rest;
}

std::vector<Text> reset(const Report &report, bool passwordSaved)
{
    return tagreset::plan(report, passwordSaved).blockers;
}

std::vector<Text> type5Block(const Report &report, int block, const Bytes &data)
{
    if (report.family == Family::None)
        return {OSC_TR("writecheck", "No tag identified.")};
    if (report.family != Family::Type5) // no reset makes it one
        return {OSC_TR("writecheck", "This needs an NFC-V tag (ISO 15693).").as(Text::Meaning::Stays)};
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

#if OSC_FEATURE_BLOCK_WRITE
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
#endif // OSC_FEATURE_BLOCK_WRITE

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

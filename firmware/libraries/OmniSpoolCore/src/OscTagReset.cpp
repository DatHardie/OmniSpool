#include "OscTagReset.h"

#include "OscMagicClone.h"
#include "OscMfc.h"
#include "OscProtocol.h"

#include <algorithm>
#include <cstddef>

namespace osc::tagreset {

namespace {

using taganalysis::Report;
using taganalysis::Sector;

// Lower-case hex, at least 2 digits, as QString::arg
std::string hex2(int value)
{
    static const char digits[] = "0123456789abcdef";
    unsigned v = value < 0 ? 0u - unsigned(value) : unsigned(value);
    std::string out;
    do {
        out.insert(out.begin(), digits[v % 16]);
        v /= 16;
    } while (v);
    if (value < 0)
        out.insert(out.begin(), '-');
    while (out.size() < 2)
        out.insert(out.begin(), '0');
    return out;
}

// Same content as Proxmark3 cwipe, block 0 kept
void planBackdoor(const Report &report, Plan *p)
{
    const int blocks = report.identity.classicBlocks();
    const Bytes image = transportImage(blocks);
    if (report.identity.hasMagic(SP_MAGIC_GEN4GTU)) {
        p->strategy = Strategy::Gen4Gtu;
        p->sequence = magicclone::boundTo(report.identity.uid, magicclone::gtuWrite(image, Bytes(4, '\0'), 1));
        p->steps.push_back(OSC_TR("tagreset", "Gen 4 GTU: blocks 1 to %1 through the CF commands (password 00000000): "
                                              "keys FFFFFFFFFFFF, access bits FF0780, data 00. No key needed.")
                               .arg(blocks - 1));
    } else {
        p->strategy = Strategy::Gen1Backdoor;
        p->sequence = magicclone::boundTo(report.identity.uid, magicclone::ufuidWrite(image, 1));
        p->steps.push_back(OSC_TR("tagreset", "Gen 1a/UFUID: blocks 1 to %1 through the backdoor commands 40/43: keys "
                                              "FFFFFFFFFFFF, access bits FF0780, data 00. No key needed.")
                               .arg(blocks - 1));
    }
    p->keeps.push_back(OSC_TR("tagreset", "Block 0 with the UID and the manufacturer data stays."));
}

// Block 0 back to MIFARE Classic 1K
void planWrongType(const Report &report, Plan *p)
{
    Bytes b = report.wrongTypeBlock0;
    const auto u = [&b](size_t i) { return static_cast<unsigned char>(b[i]); };
    if (b.size() != 16 || (u(0) ^ u(1) ^ u(2) ^ u(3)) != u(4)) {
        p->blockers.push_back(OSC_TR("tagreset", "Block 0 has a wrong BCC; OmniSpool does not repair that."));
        return;
    }
    if (report.block0Writable != 1) {
        p->blockers.push_back(OSC_TR("tagreset", "Block 0 accepts no writes with the known keys, or the tag did not "
                                                 "answer the check; OmniSpool does not repair it."));
        return;
    }
    b[5] = char(0x08);
    b[6] = char(0x04);
    b[7] = char(0x00);
    JsonObject cmd{{SP_KEY_CMD, jsonString(SP_CMD_MFC_WRITE)},
                   {SP_KEY_BLOCK, jsonNumber(0)},
                   {SP_KEY_BLOCK0, jsonBool(true)},
                   {SP_KEY_ANYTYPE, jsonBool(true)},
                   {SP_KEY_KEY, jsonString(toHex(report.wrongTypeKeyB ? mfc::transportKey() : report.wrongTypeKey))},
                   {SP_KEY_UID, jsonString(report.identity.uid)},
                   {SP_KEY_DATA, jsonString(toHex(b))}};
    if (report.wrongTypeKeyB)
        jsonInsert(&cmd, SP_KEY_KEYB, jsonBool(true));
    p->strategy = Strategy::WrongType;
    p->sequence.push_back({cmd, {}, 0, OSC_TR("tagreset", "Write SAK and ATQA of block 0"), {}});
    p->steps.push_back(OSC_TR("tagreset", "Block 0 gets SAK 08 and ATQA 0004 (MIFARE Classic 1K) back. Then run "
                                          "the reset again for the sectors."));
    p->keeps.push_back(OSC_TR("tagreset", "UID, BCC and the manufacturer bytes of block 0 stay."));
}

void planClassic(const Report &report, Plan *p)
{
    mfcreset::Request &r = p->classic;
    r.uid = report.identity.uid;
    r.tagBlocks = report.identity.classicBlocks();
    std::vector<Text> reasons; // grouped over sectors
    std::vector<std::string> reasonKeys;
    std::vector<std::vector<int>> sectors;
    const auto block = [&](const Sector &s, const Text &reason) {
        const std::string key = reason.render();
        const auto it = std::find(reasonKeys.begin(), reasonKeys.end(), key);
        if (it != reasonKeys.end()) {
            sectors[size_t(it - reasonKeys.begin())].push_back(s.index);
            return;
        }
        reasons.push_back(reason);
        reasonKeys.push_back(key);
        sectors.push_back({s.index});
    };
    for (const Sector &s : report.sectors) {
        if (!s.opened()) {
            block(s, OSC_TR("tagreset", "no known key fits."));
            continue;
        }
        const int t = s.trailerCondition();
        if (t < 0) {
            block(s, OSC_TR("tagreset", "the access bits could not be read."));
            continue;
        }
        std::vector<Bytes> keysA{s.keyA.key};
        if (s.keyA.key != mfc::transportKey())
            keysA.push_back(mfc::transportKey()); // resume after a stop
        std::vector<Bytes> keysB;
        using Write = mfcreset::TrailerWrite;
        Write how = Write::KeyA;
        // Each trailer write risks the sector
        if (s.kind == taganalysis::SectorKind::Transport && s.keyB.key == mfc::transportKey() && s.gpb == 0x69)
            how = Write::Keep;
        if (!mfc::trailerRights(std::uint8_t(t), false).access) {
            // Only key B may change them
            const mfc::TrailerRights withB = mfc::trailerRights(std::uint8_t(t), true);
            if (!withB.access) {
                //: %1 = plain text of the access bits
                block(s, OSC_TR("tagreset", "the access bits can never be changed again (%1).")
                             .arg(mfc::trailerAccessText(std::uint8_t(t))));
                continue;
            }
            if (s.keyB.isEmpty() || s.keyBReadable) {
                block(s, OSC_TR("tagreset", "key B is needed and not known (a tag never returns it)."));
                continue;
            }
            keysB.push_back(s.keyB.key);
            how = withB.keyA && withB.keyB ? Write::KeyB : Write::KeyBThenKeyA;
        }
        r.keysA.push_back(keysA);
        r.keysB.push_back(keysB);
        r.trailers.push_back(how);
    }
    for (size_t i = 0; i < reasons.size(); ++i) {
        //: %1 = sector list, %2 = reason
        p->blockers.push_back((sectors[i].size() == 1 ? OSC_TR("tagreset", "Sector %1: %2")
                                                      : OSC_TR("tagreset", "Sectors %1: %2"))
                                  .arg(taganalysis::sectorList(sectors[i]))
                                  .arg(reasons[i]));
    }
    p->strategy = Strategy::Classic;
    p->steps.push_back(OSC_TR("tagreset", "All %1 sectors: keys FFFFFFFFFFFF, access bits FF0780, data blocks 00.")
                           .arg(report.sectors.size()));
    p->keeps.push_back(OSC_TR("tagreset", "Block 0 with the UID and the manufacturer data stays."));
    if (report.content == taganalysis::Content::Bambu && report.block0Writable != 1) {
        p->strongConfirm = true;
        p->keeps.push_back(OSC_TR("tagreset", "Block 0 is not writable (or not checked): this may be an original "
                                              "Bambu Lab tag or a sealed clone. OmniSpool cannot turn it back into "
                                              "a Bambu tag."));
    }
}

void planNtag(const Report &report, Plan *p)
{
    const ntag::TagInfo &tag = report.ntag;
    p->strategy = Strategy::Ntag;
    if (!tag.isValid()) {
        p->blockers.push_back(OSC_TR("tagreset", "The NTAG memory could not be read."));
        return;
    }
    // NXP data sheet Rev. 3.2, 8.5.2-8.5.4
    if (std::count(tag.lock.begin(), tag.lock.end(), '\0') != static_cast<std::ptrdiff_t>(tag.lock.size()))
        p->blockers.push_back(OSC_TR("tagreset", "Lock bits %1 are set; locked pages can never be written again.")
                                  .arg(toHex(tag.lock)));
    if (tag.cc.size() == 4 && tag.cc[3] != 0)
        p->blockers.push_back(OSC_TR("tagreset", "The capability container marks the tag read-only for good."));
    const bool cfgLocked = tag.access & 0x40;
    const bool protectedTag = tag.isPasswordProtected();
    if (protectedTag && report.ntagPassword.empty())
        p->blockers.push_back(OSC_TR("tagreset", "A password protects the tag, and OmniSpool does not know it."));
    if (protectedTag && cfgLocked)
        p->blockers.push_back(OSC_TR("tagreset", "The configuration is locked for good (CFGLCK), so the password "
                                                 "cannot be removed."));
    const Bytes data = taganalysis::ntagDeliveryData(tag.type, int(tag.data.size()));
    if (data.empty())
        p->blockers.push_back(OSC_TR("tagreset", "Unknown NTAG type %1.").arg(tag.type));
    if (!p->blockers.empty())
        return;

    const std::string pwd = protectedTag ? toHex(report.ntagPassword.substr(0, 4)) : std::string();
    const auto withAuth = [&](JsonObject cmd) {
        jsonInsert(&cmd, SP_KEY_UID, jsonString(report.identity.uid));
        if (!pwd.empty())
            jsonInsert(&cmd, SP_KEY_PWD, jsonString(pwd));
        return cmd;
    };
    p->sequence.push_back({withAuth({{SP_KEY_CMD, jsonString(SP_CMD_NTAG_WRITE)},
                                     {SP_KEY_PAGE, jsonNumber(4)},
                                     {SP_KEY_DATA, jsonString(toHex(data))}}),
                           {}, 0, Text(), {}});
    p->steps.push_back(OSC_TR("tagreset", "User memory from page 4: delivery content (empty NDEF message), the rest "
                                          "00."));
    if (cfgLocked) {
        p->keeps.push_back(OSC_TR("tagreset", "The configuration is locked for good (CFGLCK) and stays."));
    } else {
        // Else a stop leaves a protected tag with FFFFFFFF
        if (protectedTag)
            p->sequence.push_back({withAuth({{SP_KEY_CMD, jsonString(SP_CMD_NTAG_UNPROTECT)}}), {}, 0, Text(), {}});
        p->sequence.push_back({withAuth({{SP_KEY_CMD, jsonString(SP_CMD_NTAG_PROTECT)},
                                         {SP_KEY_NEWPWD, jsonString("FFFFFFFF")},
                                         {SP_KEY_PACK, jsonString("0000")},
                                         {SP_KEY_AUTH0, jsonNumber(255)}}),
                               {}, 0, Text(), {}});
        p->steps.push_back(OSC_TR("tagreset", "Password FFFFFFFF, PACK 0000, AUTH0 FF (no password), as delivered."));
    }
    const Bytes cc = ntag::defaultCc(tag.type);
    if (tag.cc != cc)
        p->keeps.push_back(OSC_TR("tagreset", "Capability container %1 stays (one-time programmable; delivered as %2).")
                               .arg(toHex(tag.cc))
                               .arg(toHex(cc)));
    if ((tag.access & 0x1F) != 0)
        p->keeps.push_back(OSC_TR("tagreset", "ACCESS byte %1: counter and limit bits stay.").arg(hex2(tag.access)));
    p->keeps.push_back(OSC_TR("tagreset", "UID, lock bits and the originality signature stay."));
}

} // namespace

Plan plan(const Report &report)
{
    Plan p;
    const tagid::Identity &id = report.identity;
    switch (report.family) {
    case taganalysis::Family::Classic:
        // Backdoor writes need no keys
        if (id.hasMagic(SP_MAGIC_GEN1A) || id.hasMagic(SP_MAGIC_USCUID) || id.hasMagic(SP_MAGIC_GEN4GTU))
            planBackdoor(report, &p);
        else
            planClassic(report, &p);
        break;
    case taganalysis::Family::Ntag:
        planNtag(report, &p);
        break;
    case taganalysis::Family::Type5:
        p.blockers.push_back(OSC_TR("tagreset", "Resetting is implemented for MIFARE Classic and NTAG213/215/216."));
        break;
    case taganalysis::Family::Other:
        if (report.wrongType() && !id.magicChecked)
            p.blockers.push_back(OSC_TR("tagreset", "The reader cannot check for magic cards; OmniSpool repairs "
                                                    "block 0 only after that check."));
        else if (report.wrongType())
            planWrongType(report, &p);
        else
            p.blockers.push_back(OSC_TR("tagreset", "Resetting is implemented for MIFARE Classic and NTAG213/215/216."));
        break;
    case taganalysis::Family::None:
        p.blockers.push_back(OSC_TR("tagreset", "No tag identified."));
        break;
    }
    return p;
}

Bytes transportImage(int tagBlocks)
{
    Bytes image;
    const Bytes ff = mfc::transportKey();
    for (int b = 1; b < tagBlocks; ++b)
        image += mfc::isTrailer(b) ? mfc::trailer(ff, Bytes("\xFF\x07\x80", 3), 0x69, ff) : Bytes(16, '\0');
    return image;
}

} // namespace osc::tagreset

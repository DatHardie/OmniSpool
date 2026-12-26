#include "OscTagClone.h"

#if OSC_FEATURE_TAG_CLONE

#include "OscGate.h"
#include "OscMagicClone.h"
#include "OscMfc.h"
#include "OscNdef.h"
#include "OscNtag.h"
#include "OscProtocol.h"
#include "OscReply.h"
#include "OscTigerTag.h"
#include "OscTigerTagFlow.h"
#include "OscWriteCheck.h"

#include <utility>

namespace osc::tagclone {

using taganalysis::Content;
using taganalysis::Family;
using taganalysis::Report;
using taganalysis::Sector;
using taganalysis::SectorKind;

namespace {

constexpr size_t BlockSize = 16;

// Access bits no key can change any more
bool frozen(std::uint8_t trailer)
{
    return !mfc::trailerRights(trailer, false).access && !mfc::trailerRights(trailer, true).access;
}

// The same sector, but writable again
Bytes unlocked(const mfc::Conditions &locked, bool ndef)
{
    mfc::Conditions c = locked;
    // Readable key B cannot write
    const bool keyB = !mfc::keyBReadable(c[3]);
    for (int i = 0; i < 3; ++i) {
        if (!keyB)
            c[i] = 0;
        else if (c[i] == 2)
            c[i] = ndef ? 0 : 4; // AN1304: MAD written with key B
        else if (c[i] == 1)
            c[i] = 6;
    }
    c[3] = keyB ? 3 : 1;
    return mfc::accessBytes(c);
}

void readClassic(const Report &report, Source *s)
{
    std::vector<int> closed, unread, noKeyB, locked;
    for (const Sector &sector : report.sectors) {
        mfc::Conditions c;
        if (!sector.opened()) {
            closed.push_back(sector.index);
            continue;
        }
        if (sector.blocks.empty() || !mfc::decodeAccess(sector.access, &c)) {
            unread.push_back(sector.index);
            continue;
        }
        Bytes access = sector.access;
        std::uint8_t gpb = sector.gpb;
        if (frozen(c[3])) {
            locked.push_back(sector.index);
            access = unlocked(c, sector.kind == SectorKind::Ndef);
            if (gpb == mfc::GpbNdefReadOnly)
                gpb = mfc::GpbNdefReadWrite;
        }
        if (sector.keyB.isEmpty())
            noKeyB.push_back(sector.index);
        const Bytes keyB = sector.keyB.isEmpty() ? Bytes(6, '\0') : sector.keyB.key;
        s->image += slice(sector.blocks, 0, sector.blocks.size() - BlockSize)
                    + mfc::trailer(sector.keyA.key, access, gpb, keyB);
        s->keys.classicA.push_back({sector.keyA});
        s->keys.classicB.push_back({tagkeys::Key{keyB, sector.keyB.source}});
    }
    if (!closed.empty())
        s->blockers.push_back(taganalysis::sectorText(closed, taganalysis::noKeyFitsText()));
    if (!unread.empty())
        s->blockers.push_back(taganalysis::sectorText(unread, OSC_TR("tagclone", "key A does not read the data.")));
    if (!noKeyB.empty())
        s->notes.push_back(taganalysis::sectorText(
            noKeyB, OSC_TR("tagclone", "key B is not known (a tag never returns it); the clone gets 000000000000.")));
    if (!locked.empty())
        s->notes.push_back(
            taganalysis::sectorText(locked, OSC_TR("tagclone", "locked for good; the clone stays writable.")));
}

void readNtag(const Report &report, Source *s)
{
    const ntag::TagInfo &tag = report.ntag;
    if (!tag.isValid()) {
        s->blockers.push_back(
            OSC_TR("writecheck", "The tag could not be read, not even with the saved passwords."));
        return;
    }
    s->cc = tag.cc;
    s->data = tag.data;
    if (tag.isPasswordProtected())
        s->notes.push_back(OSC_TR("tagclone", "The password protection is not copied (a tag never returns its "
                                              "password)."));
    if (tag.isReadOnly())
        s->notes.push_back(OSC_TR("tagclone", "The tag is locked for good; the clone stays writable."));
}

void readType5(const Report &report, Source *s)
{
    s->memory = report.type5;
    const std::vector<int> unread = s->memory.unreadableBlocks();
    if (!s->memory.isRead()) {
        s->blockers.push_back(OSC_TR("writecheck", "The memory of the tag could not be read."));
    } else if (!unread.empty()) {
        //: %1 = block list
        const Text text = OSC_TR("tagclone", "Blocks not readable (password protection): %1.");
        s->blockers.push_back(Text(text).arg(taganalysis::sectorList(unread)));
    }
    if (!s->memory.lockedBlocks().empty())
        s->notes.push_back(OSC_TR("tagclone", "Blocks are locked for good; the clone stays writable."));
    s->notes.push_back(OSC_TR("tagclone", "Only the blocks are copied, not AFI, DSFID or passwords."));
}

Step step(JsonObject command, const Text &text)
{
    Step s;
    s.command = std::move(command);
    s.text = text;
    return s;
}

// Steps of one sector, or why not
Text planSector(const Source &source, const Report &target, const Sector &s, bool withUid, std::vector<Step> *steps)
{
    const int first = mfc::firstBlock(s.index);
    const size_t count = size_t(mfc::blocksInSector(s.index));
    const size_t skip = s.index == 0 ? 1 : 0; // block 0 has its own step
    const Bytes want = slice(source.image, size_t(first) * BlockSize, count * BlockSize);
    const size_t trailerAt = (count - 1) * BlockSize;
    const Bytes trailer = slice(want, trailerAt);
    const bool sameData = s.blocks.size() == want.size()
                          && slice(s.blocks, skip * BlockSize, trailerAt - skip * BlockSize)
                                 == slice(want, skip * BlockSize, trailerAt - skip * BlockSize);
    const bool sameTrailer = s.keyA.key == slice(trailer, 0, 6) && s.access == slice(trailer, 6, 3)
                             && trailer.size() > 9 && s.gpb == std::uint8_t(trailer[9])
                             && s.keyB.key == slice(trailer, 10);
    const bool block0 = withUid && s.index == 0 && slice(s.blocks, 0, BlockSize) != slice(want, 0, BlockSize);
    if (!s.opened())
        return taganalysis::noKeyFitsText();
    mfc::Conditions c;
    if (!mfc::decodeAccess(s.access, &c))
        return OSC_TR("tagreset", "the access bits could not be read.");

    const bool keyBUsable = !s.keyB.isEmpty() && !mfc::keyBReadable(c[3]);
    // MF1S50YYX_V1 Tables 7 and 8
    const auto allowed = [&](bool b) {
        if (b && !keyBUsable)
            return false;
        for (size_t i = skip; !sameData && i < 3; ++i) {
            if (!mfc::dataWritable(c[i], b))
                return false;
        }
        const mfc::TrailerRights rights = mfc::trailerRights(c[3], b);
        return sameTrailer || (rights.keyA && rights.access && rights.keyB);
    };
    const Text bitsRefuse = OSC_TR("tagclone", "the access bits do not allow writing.");
    const bool useB = !allowed(false);
    if (useB && !allowed(true)) {
        if (frozen(c[3]))
            return OSC_TR("tagclone", "locked for good.");
        return !keyBUsable && !mfc::keyBReadable(c[3])
                   ? OSC_TR("tagreset", "key B is needed and not known (a tag never returns it).")
                   : bitsRefuse;
    }
    const auto write = [&](int block, const Bytes &data, bool b, const std::string &to) {
        JsonObject cmd{{SP_KEY_CMD, jsonString(SP_CMD_MFC_WRITE)},
                       {SP_KEY_BLOCK, jsonNumber(block)},
                       {SP_KEY_KEY, jsonString(toHex(b ? s.keyB.key : s.keyA.key))},
                       {SP_KEY_DATA, jsonString(toHex(data))},
                       {SP_KEY_UID, jsonString(to)}};
        if (b)
            jsonInsert(&cmd, SP_KEY_KEYB, jsonBool(true));
        return cmd;
    };
    if (block0) {
        const bool withB = !mfc::dataWritable(c[0], false) && keyBUsable;
        // Probe passed: the tag ignores its bits
        if (!mfc::dataWritable(c[0], withB) && target.block0Writable != 1)
            return target.block0Writable < 0 ? writecheck::uidUntold() : bitsRefuse;
        JsonObject cmd = write(0, slice(want, 0, BlockSize), withB, target.identity.uid);
        jsonInsert(&cmd, SP_KEY_BLOCK0, jsonBool(true));
        //: %1 = UID
        const Text text = OSC_TR("tagclone", "Block 0: write UID %1");
        steps->push_back(step(std::move(cmd), Text(text).arg(source.identity.uid)));
    }
    if (sameData && sameTrailer)
        return {};
    // Each trailer write risks the sector
    const size_t from = sameData ? count - 1 : skip;
    const size_t to = sameTrailer ? count - 1 : count;
    //: %1 = sector
    const Text text = OSC_TR("tagclone", "Write sector %1");
    steps->push_back(step(write(first + int(from), slice(want, from * BlockSize, (to - from) * BlockSize), useB,
                                block0 ? source.identity.uid : target.identity.uid),
                          Text(text).arg(s.index)));
    return {};
}

void planClassic(const Source &source, const Report &target, bool uidWanted, Plan *p)
{
    const tagid::Identity &id = target.identity;
    // Magic writes: 1K with 4-byte UID
    const Bytes block0 = slice(source.image, 0, BlockSize);
    const bool uidFits = uidWanted && source.identity.uidBytes() == 4 && id.uidBytes() == 4
                         && id.classicBlocks() == 64 && mfc::block0Valid(block0);
    const tagid::ClonePath direct = tagid::directPath(id, target.block0Writable);
    if (uidFits && id.hasMagic(SP_MAGIC_GEN4GTU))
        p->method = Method::Gen4Gtu;
    else if (uidFits && (id.hasMagic(SP_MAGIC_USCUID) || id.hasMagic(SP_MAGIC_GEN1A)))
        p->method = Method::Gen1;
    else if (uidFits && direct == tagid::ClonePath::Fuid)
        p->method = Method::Fuid;
    else if (uidFits && direct == tagid::ClonePath::Cuid)
        p->method = Method::Cuid;

    const bool withUid = p->writesUid();
    // Keys of another UID: nothing opens it later
    if (source.bambu && !withUid && id.uid != source.identity.uid) {
        p->blockers.push_back(OSC_TR("tagclone", "A Bambu Lab tag needs a tag that takes its UID: with another UID "
                                                 "neither the AMS nor OmniSpool could open the clone.")
                                  .as(Text::Meaning::Stays));
        return;
    }
    taganalysis::SectorReasons refused;
    Text untold; // about the tag, not a sector
    // Sector 0 last: directory and UID
    for (size_t i = 1; i <= target.sectors.size(); ++i) {
        const Sector &s = target.sectors[i % target.sectors.size()];
        const Text reason = planSector(source, target, s, withUid, &p->steps);
        if (reason.meaning() == Text::Meaning::Stays)
            untold = reason;
        else if (!reason.isEmpty())
            refused.add(s.index, reason);
    }
    const bool backdoor = p->method == Method::Gen1 || p->method == Method::Gen4Gtu;
    if (backdoor) {
        // No key needed; always the whole tag
        if (!p->steps.empty() || !refused.empty() || !untold.isEmpty())
            p->steps = magicclone::boundTo(id.uid,
                                           p->method == Method::Gen1 ? magicclone::ufuidWrite(source.image)
                                                                     : magicclone::gtuWrite(source.image),
                                           source.identity.uid);
        return;
    }
    if (!untold.isEmpty())
        p->blockers.push_back(untold);
    for (const Text &reason : refused.list())
        p->blockers.push_back(reason);
}

void planNtag(const Source &source, const Report &target, Plan *p)
{
    const ntag::TagInfo &tag = target.ntag;
    if (!tag.isValid()) {
        p->blockers.push_back(
            OSC_TR("writecheck", "The tag could not be read, not even with the saved passwords."));
        return;
    }
    Bytes data = source.data;
    const bool ndef = !source.cc.empty() && std::uint8_t(source.cc[0]) == 0xE1;
    // Lock control TLV: positions of another NTAG type
    if (ndef && source.identity.ntagModel() != tag.type && data.compare(0, 2, "\x01\x03") == 0)
        data.erase(0, 5);
    while (!data.empty() && data.back() == '\0')
        data.pop_back();
    if (data.size() > tag.data.size()) {
        //: %1 = tag type, %2 = needed bytes, %3 = available bytes
        const Text text = OSC_TR("tagclone", "The content does not fit on the %1: %2 bytes needed, %3 available.");
        p->blockers.push_back(Text(text).arg(tag.type).arg(data.size()).arg(tag.data.size()));
        return;
    }
    data.append(tag.data.size() - data.size(), '\0');
    const bool writeCc = ndef && tag.cc == Bytes(4, '\0');
    if (ndef && !writeCc && !tag.isFormatted()) {
        //: %1 = capability container, hex
        const Text text = OSC_TR("tagclone", "The capability container %1 cannot be changed any more.");
        p->blockers.push_back(Text(text).arg(toHex(tag.cc)));
        return;
    }
    if (data == tag.data && !writeCc)
        return;
    if (tag.isReadOnly()) {
        p->blockers.push_back(taganalysis::lockedForGoodText());
        return;
    }
    if (ndef) {
        bool found = false;
        size_t start = 0;
        const Bytes message = ndef::findTlvMessage(data, &found, &start);
        const Text error = ntag::planArea(tag, found ? int(start + message.size()) : 0).error;
        if (!error.isEmpty()) {
            p->blockers.push_back(error);
            return;
        }
    }
    if (tag.isPasswordProtected() && target.ntagPassword.empty()) {
        p->blockers.push_back(writecheck::unknownPassword());
        return;
    }
    // Pages that differ, in one piece
    size_t from = 0, to = data.size();
    while (from < to && data[from] == tag.data[from])
        ++from;
    while (to > from && data[to - 1] == tag.data[to - 1])
        --to;
    from = writeCc ? 0 : from / 4 * 4;
    to = (to + 3) / 4 * 4;
    const Bytes bytes = (writeCc ? ntag::defaultCc(tag.type) : Bytes()) + slice(data, from, to - from);
    JsonObject cmd{{SP_KEY_CMD, jsonString(SP_CMD_NTAG_WRITE)},
                   {SP_KEY_UID, jsonString(target.identity.uid)},
                   {SP_KEY_PAGE, jsonNumber(writeCc ? 3 : int(4 + from / 4))},
                   {SP_KEY_DATA, jsonString(toHex(bytes))}};
    if (tag.isPasswordProtected())
        jsonInsert(&cmd, SP_KEY_PWD, jsonString(toHex(slice(target.ntagPassword, 0, 4))));
    p->steps.push_back(step(std::move(cmd), OSC_TR("tagclone", "Write the NTAG memory")));
}

void planType5(const Source &source, const Report &target, Plan *p)
{
    const type5::Memory &memory = target.type5;
    const type5::Memory &wanted = source.memory;
    if (!memory.isRead()) {
        p->blockers.push_back(OSC_TR("writecheck", "The memory of the tag could not be read."));
        return;
    }
    if (memory.blockSize != wanted.blockSize || memory.blocks.size() < wanted.blocks.size()) {
        //: %1, %3 = blocks, %2, %4 = bytes per block
        const Text text = OSC_TR("tagclone", "The clone needs %1 blocks of %2 bytes; this tag has %3 blocks of %4 "
                                             "bytes.");
        p->blockers.push_back(Text(text)
                                  .arg(wanted.blocks.size())
                                  .arg(wanted.blockSize)
                                  .arg(memory.blocks.size())
                                  .arg(memory.blockSize));
        return;
    }
    std::vector<Text> reasons;
    std::vector<int> refused;
    for (size_t i = 0; i < memory.blocks.size(); ++i) {
        const int block = int(i);
        if (type5::isCounterBlock(target.identity.uid, block))
            continue;
        const bool copied = i < wanted.blocks.size() && !type5::isCounterBlock(source.identity.uid, block);
        const Bytes data = copied ? wanted.blocks[i].data : Bytes(size_t(memory.blockSize), '\0');
        if (memory.blocks[i].data == data)
            continue;
        const std::vector<Text> against = writecheck::type5BlockOpen(target, block, data);
        if (!against.empty()) {
            reasons.insert(reasons.end(), against.begin(), against.end());
            refused.push_back(block);
            continue;
        }
        //: %1 = block
        const Text text = OSC_TR("tagclone", "Write block %1");
        p->steps.push_back(step(type5::request(target.identity.uid,
                                               Bytes(1, char(type5::WriteSingle)) + char(block) + data, false),
                                Text(text).arg(block)));
    }
    if (!refused.empty()) {
        //: %1 = block list, %2 = first reason
        const Text text = OSC_TR("tagclone", "Blocks that cannot be written: %1. %2");
        p->blockers.push_back(Text(text).arg(taganalysis::sectorList(refused)).arg(reasons.front()));
    }
}

} // namespace

Source source(const Report &report)
{
    Source s;
    s.identity = report.identity;
    s.family = report.family;
    s.bambu = report.content == Content::Bambu;
    switch (report.family) {
    case Family::Classic:
        readClassic(report, &s);
        break;
    case Family::Ntag:
        readNtag(report, &s);
        break;
    case Family::Type5:
        readType5(report, &s);
        break;
    case Family::Other:
    case Family::None:
        s.blockers.push_back(
            OSC_TR("tagclone", "Only MIFARE Classic, NTAG213/215/216 and NFC-V tags can be cloned."));
        break;
    }
    return s;
}

Plan plan(const Source &source, const Report &target, bool withUid)
{
    Plan p;
    // An incomplete source is no source
    if (!source.blockers.empty()) {
        p.blockers = source.blockers;
        return p;
    }
    if (target.family == Family::None) {
        p.blockers.push_back(taganalysis::noTagText());
        return p;
    }
    if (target.family != source.family || target.identity.classicBlocks() != source.identity.classicBlocks()) {
        //: %1 = chip that was read, %2 = chip on the reader
        const Text text = OSC_TR("tagclone", "A clone of a %1 needs the same kind of tag, not a %2.");
        p.blockers.push_back(Text(text).arg(source.identity.chipName()).arg(target.identity.chipName()));
        return p;
    }
    if (source.family == Family::Classic)
        planClassic(source, target, withUid, &p);
    else if (source.family == Family::Ntag)
        planNtag(source, target, &p);
    else
        planType5(source, target, &p);
    if (!p.blockers.empty())
        p.steps.clear();
    return p;
}

Question question(const Source &source, const Plan &plan, const Report &target)
{
    //: %1 = tag that was read, %2 = tag on the reader
    std::vector<Text> text{OSC_TR("TagCloneFlow", "Write the clone of %1 onto tag %2?")
                               .arg(tagid::describe(source.identity))
                               .arg(target.identity.uid)};
    if (target.content != Content::Empty) {
        Text content = taganalysis::contentName(target.content);
        if (!target.contentDetail.isEmpty())
            content = Text("", "%1, %2").arg(content).arg(target.contentDetail);
        //: %1 = content, e.g. OpenSpool
        text.push_back(OSC_TR("TagCloneFlow", "The tag is not empty (content: %1); it is overwritten.").arg(content));
    }
    if (plan.writesUid())
        text.push_back(
            OSC_TR("TagCloneFlow", "The UID is copied, too: the tag gets UID %1.").arg(source.identity.uid));
    else if (target.identity.uid != source.identity.uid)
        text.push_back(OSC_TR("TagCloneFlow", "Only the content is copied: the tag keeps its UID %1.")
                           .arg(target.identity.uid));
    text.insert(text.end(), source.notes.begin(), source.notes.end());
    if (plan.method == Method::Fuid)
        text.push_back(OSC_TR("TagCloneFlow", "A FUID tag takes the UID only once and keeps it for good."));
    if (source.bambu && plan.method == Method::Cuid)
        text.push_back(OSC_TR("TagCloneFlow", "The AMS writes to block 0 of Gen 2 (CUID) tags and can make them "
                                              "unusable (Bambu Research Group RFID Tag Guide, issue #41)."));
    Question q;
    // A tag with it is no MIFARE Classic
    if (target.tigerSignature == tiger::Signature::Valid && !tiger::keepsSignature(target.ntag.data, source.data)) {
        q = tigertag::losesSignature();
        text.insert(text.begin(), q.text);
        q.text = joined(text, "%1\n\n%2");
        return q;
    }
    // The capability container takes one write only
    for (const Step &s : plan.steps) {
        if (stringAt(s.command, SP_KEY_CMD) == SP_CMD_NTAG_WRITE && intAt(s.command, SP_KEY_PAGE, -1) == 3) {
            text.push_back(formatsForGood());
            return asksFormat(joined(text, "%1\n\n%2"));
        }
    }
    q.id = plan.method == Method::Fuid ? "magic-fuid" : "tag-clone";
    q.kind = Question::Kind::Warning;
    q.title = OSC_TR("TagCloneFlow", "Clone tag");
    q.text = joined(text, "%1\n\n%2");
    q.acceptText = OSC_TR("TagCloneFlow", "Write");
    if (plan.method == Method::Fuid)
        q.checkText = OSC_TR("OsdMode", "I know that the tag keeps this UID for good.");
    return q;
}

FlowNext Flow::sourceRead(bool ok, const Report &report, const std::string &code, const Text &error)
{
    m_result = Result();
    m_source = Source();
    m_verifying = false;
    if (!ok)
        return fail(code, OSC_TR("TagCloneFlow", "The tag could not be read: %1").arg(error));
    m_source = tagclone::source(report);
    const Text tag = tagid::describe(m_source.identity);
    if (!m_source.blockers.empty()) {
        //: %1 = tag, %2 = reasons
        const Text text = OSC_TR("TagCloneFlow", "%1 cannot be cloned: %2");
        return fail("not_possible", Text(text).arg(tag).arg(joined(m_source.blockers)));
    }
    //: %1 = tag
    std::vector<Text> lines{OSC_TR("TagCloneFlow", "Ready to clone: %1.").arg(tag)};
    lines.insert(lines.end(), m_source.notes.begin(), m_source.notes.end());
    return succeed(joined(lines));
}

FlowNext Flow::begin()
{
    m_result = Result();
    m_verifying = false;
    if (m_source.isValid())
        return succeed({});
    return fail("no_data", OSC_TR("TagCloneFlow", "Read the tag to clone first."));
}

std::vector<Text> Flow::check(const Report &target) const
{
    return tagclone::plan(m_source, target).blockers;
}

bool Flow::resetHelps(const Report &target) const
{
    // A reset keeps the kind of tag
    const int blocks = m_source.identity.classicBlocks(); // 0: NTAG, NFC-V
    if (target.wrongType())
        return blocks == 64; // becomes a 1K tag
    return blocks > 0 && target.identity.classicBlocks() == blocks;
}

FlowNext Flow::cleared(const Report &target)
{
    m_result.target = target.identity;
    m_plan = tagclone::plan(m_source, target);
    m_result.method = m_plan.method;
    if (m_plan.isDone()) {
        m_result.verified = true;
        m_result.sameUid = target.identity.uid == m_source.identity.uid;
        //: %1 = UID
        return succeed(OSC_TR("TagCloneFlow", "Tag %1 already holds exactly this content; nothing written. Is the "
                                              "tag you cloned still on the reader?")
                           .arg(target.identity.uid));
    }
    FlowNext ask;
    ask.kind = FlowNext::Kind::Ask;
    ask.question = question(m_source, m_plan, target);
    return ask;
}

FlowNext Flow::answered(bool yes)
{
    if (!yes)
        return fail("declined", OSC_TR("TagCloneFlow", "Cancelled; nothing written."));
    m_result.written = true;
    FlowNext run;
    run.kind = FlowNext::Kind::Run;
    run.description = OSC_TR("TagCloneFlow", "Clone tag");
    run.logStarted = {OSC_TR("TagCloneFlow", "Writing the clone onto tag %1 ...").arg(m_result.target.uid),
                      gate::keepTagHint()};
    return run;
}

FlowNext Flow::notStarted()
{
    m_result.written = false;
    return fail(SP_ERR_BUSY, notAcceptedText());
}

FlowNext Flow::ended(bool ok, const Text &error, const std::string &code, int failedStep)
{
    if (!ok) {
        // No or another tag: nothing written yet.
        // Gen 1: the UID is compared before writing
        const bool checked = failedStep == 0 || (m_plan.method == Method::Gen1 && code == SP_ERR_TAG_MISMATCH);
        const bool busy = code == SP_ERR_BUSY;
        if (checked && (busy || notSentToTag(code))) {
            m_result.written = false;
            return fail(code, busy || code == SP_ERR_SEVERAL_TAGS ? errorText({{SP_KEY_CODE, jsonString(code)}})
                              : code == SP_ERR_NO_READER          ? error
                                                                  : gate::tagChanged());
        }
        return fail("write_failed", OSC_TR("TagCloneFlow", "Writing the clone stopped: %1 Place the tag again and "
                                                           "repeat writing to continue.")
                                        .arg(error));
    }
    m_verifying = true;
    FlowNext run;
    run.kind = FlowNext::Kind::Run;
    run.description = OSC_TR("TagCloneFlow", "Compare the clone");
    return run;
}

FlowNext Flow::verified(bool ok, const Report &report, const Text &error)
{
    m_verifying = false;
    const std::string &wanted = m_plan.writesUid() ? m_source.identity.uid : m_result.target.uid;
    if (ok && report.identity.uid == wanted && tagclone::plan(m_source, report, m_plan.writesUid()).isDone()) {
        m_result.verified = true;
        m_result.sameUid = report.identity.uid == m_source.identity.uid;
        // Only the Bambu clone seals
        const bool unsealed = m_plan.method == Method::Gen1 && m_source.bambu
                              && report.identity.hasMagic(SP_MAGIC_USCUID);
        //: %1 = UID
        return succeed(unsealed ? OSC_TR("TagCloneFlow", "OK: clone written and compared, UID %1. The tag is not "
                                                         "sealed, and the AMS ignores unsealed UFUID tags.")
                                      .arg(report.identity.uid)
                                : OSC_TR("TagCloneFlow", "OK: clone written and compared, UID %1.")
                                      .arg(report.identity.uid));
    }
    return fail("verify_failed",
                ok ? OSC_TR("TagCloneFlow", "The clone does not read back as written. Place the tag again and repeat "
                                            "writing; only what differs is written.")
                   : OSC_TR("TagCloneFlow", "The clone was written but could not be read back: %1").arg(error));
}

FlowNext Flow::succeed(const Text &message)
{
    m_result.message = message;
    FlowNext next;
    next.kind = FlowNext::Kind::Finished;
    next.message = message;
    return next;
}

FlowNext Flow::fail(const std::string &code, const Text &message)
{
    m_result.code = code.empty() ? "failed" : code;
    m_result.message = message;
    FlowNext next;
    next.code = m_result.code;
    next.message = message;
    return next;
}

} // namespace osc::tagclone

#endif // OSC_FEATURE_TAG_CLONE

#include "OscBambuFlow.h"

#include "OscGate.h"
#include "OscMagicClone.h"
#include "OscMfc.h"
#include "OscProtocol.h"
#include "OscSplitter.h"
#include "OscStrings.h"
#include "OscTagReset.h"
#include "OscWriteCheck.h"

#include <cstdint>

namespace osc::bambu {

using Kind = FlowNext::Kind;

namespace {

// Part of the bytes, shorter if they end
std::string hexAt(const Bytes &bytes, size_t at, size_t count)
{
    return bytes.size() > at ? toHex(bytes.substr(at, count)) : std::string();
}

} // namespace

#if OSC_FEATURE_READ_FLOWS
FlowNext ReadFlow::start()
{
    m_identity = tagid::Identity();
    m_dump = Dump();
    m_running = true;
    FlowNext next;
    next.kind = Kind::Send;
    next.description = OSC_TR("BambuRead", "Read Bambu tag");
    next.command = {{SP_KEY_CMD, jsonString(CmdBambuRead)}};
    next.logStarted = {OSC_TR("BambuRead", "Reading the Bambu tag ... (place it on the reader)")};
    return next;
}

FlowNext ReadFlow::reply(const Reply &reply)
{
    if (!m_running)
        return {}; // no command is out
    if (reply.isError()) {
        FlowNext next = fail(reply.code(), Text("", "%1").arg(stringAt(reply.message, SP_KEY_ERROR)));
        next.readerError = true;
        // Point to the analysis
        if (next.code == SP_ERR_READ_FAILED || next.code == "no_data")
            next.hint = FlowNext::Hint::Analyse;
        return next;
    }
    m_identity = tagid::fromReply(tagid::selectReply(reply));
    Dump dump = Dump::fromHexBlocks(stringAt(reply.message, SP_KEY_UID), reply.blocks);
    if (!reply.isOk() || !dump.isValid())
        return fail("unexpected_reply", OSC_TR("BambuRead", "Unexpected Bambu response (block data)."));
    FlowNext next;
    next.kind = Kind::Finished;
    // Keys read back as 00
    dump.addDerivedKeys(m_hmac);
    m_dump = std::move(dump);
    m_running = false;
    return next;
}

FlowNext ReadFlow::notSent()
{
    return m_running ? fail(SP_ERR_BUSY, {}) : FlowNext();
}

FlowNext ReadFlow::noAnswer()
{
    if (!m_running)
        return {};
    FlowNext next = fail(code::NoAnswer, noAnswerText());
    next.readerError = true; // the sender logged it
    return next;
}

FlowNext ReadFlow::fail(const std::string &code, const Text &error)
{
    m_running = false;
    FlowNext next;
    next.code = code.empty() ? code::Failed : code;
    next.message = error;
    return next;
}
#endif // OSC_FEATURE_READ_FLOWS

std::vector<Text> readCheck(const taganalysis::Report &report, std::vector<int> *unread)
{
    unread->clear();
    const tagid::ModeFit fit = tagid::bambuReadFit(report.identity);
    if (!fit.possible)
        return {fit.note};
    bool some = false;
    std::vector<int> failed;
    for (const taganalysis::Sector &s : report.sectors) {
        some = some || s.kind == taganalysis::SectorKind::Bambu;
        if (s.blocks.empty())
            failed.push_back(s.index);
    }
    if (some && !failed.empty()) {
        *unread = std::move(failed); // a read error, no other tag
        return {};
    }
    if (report.content != taganalysis::Content::Bambu)
        return {fit.note};
    return {};
}

bool CloneFlow::start(Dump dump, Text *error, OwnDump own)
{
    *this = CloneFlow(std::move(m_hooks), m_names);
    m_own = std::move(own);
    m_dump = std::move(dump);
    m_dump.addDerivedKeys(m_hooks.hmac);
    // Many Gen 2 cards answer from block 0
    const Bytes &b = m_dump.data;
    if (!mfc::block0TypeValid(b)) {
        *error = OSC_TR("BambuClone", "Block 0 saved for tag %1 does not describe a MIFARE Classic tag with a 4-byte UID "
                                      "(SAK %2, ATQA %3); writing it would make the tag unusable.")
                     .arg(m_dump.uid)
                     .arg(hexAt(b, 5, 1))
                     .arg(hexAt(b, 7, 1) + (b.size() < 8 ? std::string() : hexAt(b, 6, 1)));
        return false;
    }
    if (!m_dump.isValid() || osc::toHex(b.substr(0, 4)) != upperAscii(m_dump.uid)) {
        //: %1 = UID
        *error = OSC_TR("BambuClone", "The data saved for tag %1 is incomplete or belongs to another UID.").arg(m_dump.uid);
        return false;
    }
    if (!mfc::block0Valid(b.substr(0, 16))) {
        //: %1 = UID, BCC = check byte of the UID
        *error = OSC_TR("BambuClone", "Block 0 saved for tag %1 has a wrong check byte (BCC); writing it would make the tag "
                                      "unusable.").arg(m_dump.uid);
        return false;
    }
    // The reader would refuse it after block 0
    for (int sector = 0; sector < Dump::BlockCount / 4; ++sector) {
        if (!mfc::accessBytesValid(b.substr(size_t(sector * 4 + 3) * 16 + 6, 3))) {
            //: %1 = UID, %2 = sector number
            *error = OSC_TR("BambuClone", "The data saved for tag %1 has invalid access bits in sector %2; written to a "
                                          "tag, they would block that sector for good.")
                         .arg(m_dump.uid)
                         .arg(sector);
            return false;
        }
    }
    // Reading back needs exactly these keys
    const std::vector<Bytes> keys = Dump::deriveKeysA(b.substr(0, 4), m_hooks.hmac);
    for (size_t sector = 0; sector < 16; ++sector) {
        if (keys.size() == 16 && b.compare((sector * 4 + 3) * Dump::BlockSize, 6, keys[sector]) == 0)
            continue;
        //: %1 = UID
        *error = OSC_TR("OsdMode", "The keys saved for tag %1 do not belong to its UID; a clone of it could not be "
                                   "checked.")
                     .arg(m_dump.uid);
        return false;
    }
    m_state = State::Checking;
    return true;
}

#if OSC_FEATURE_AMS_CHECK
FlowNext CloneFlow::checkAms()
{
    *this = CloneFlow(std::move(m_hooks), m_names);
    if (!amsPossible()) {
        FlowNext out = next(Kind::Failed);
        out.message = m_last;
        return out;
    }
    m_amsAlone = true;
    return send(State::AmsSelect, OSC_STEP("BambuClone", "Check AMS safety"), {{SP_KEY_CMD, jsonString(SP_CMD_SELECT)}});
}

// Its keys follow from the UID
FlowNext CloneFlow::onAmsSelected(const Reply &reply, bool answer)
{
    if (!reply.isOk())
        return failReader(reply, answer);
    const tagid::Identity tag = tagid::fromReply(tagid::selectReply(reply));
    if (tag.classicBlocks() != 64 || tag.uidBytes() != 4)
        return fail(SP_ERR_WRONG_TAG, OSC_TR("BambuClone", "This is no Bambu Lab tag or clone."));
    Bytes uid;
    fromHex(tag.uid, &uid);
    m_amsUid = tag.uid;
    m_amsKeys[0] = Dump::deriveKeysA(uid, m_hooks.hmac).front();
    m_amsKeys[1] = Dump::deriveKeysB(uid, m_hooks.hmac).front();
    return probeBlock0(false);
}
#endif // OSC_FEATURE_AMS_CHECK

std::vector<Text> CloneFlow::check(const taganalysis::Report &report)
{
    if (m_state != State::Checking && m_state != State::Checked)
        return {}; // not started
    m_log.clear();
    if (m_chosen.isValid()) // another tag now
        m_dump = std::exchange(m_chosen, Dump());
    std::vector<Text> reasons = judge(report);
    if (reasons.empty() || !m_own)
        return reasons;
    CloneFlow own(m_hooks, m_names);
    Text error;
    if (!own.start(m_own(report.identity.uid), &error))
        return reasons;
    reasons = own.judge(report);
    if (reasons.empty()) {
        own.m_chosen = std::move(m_dump);
        own.m_own = std::move(m_own);
        *this = std::move(own);
        //: %1 = UID
        log(OSC_TR("BambuClone", "The tag holds a stopped clone with the UID %1, which is now completed.").arg(m_dump.uid));
    }
    return reasons;
}

std::vector<Text> CloneFlow::judge(const taganalysis::Report &report)
{
    m_checked = report.identity;
    m_isFilled = report.content != taganalysis::Content::Empty;
    Text reason;
    m_path = writecheck::clonePath(report, &reason);
    m_rest = writecheck::cloneRest(report, m_dump);
    if (!m_rest.empty())
        m_path = tagid::ClonePath::Fuid; // it has its UID already
    m_isInUse = writecheck::cloneNeedsReset(report);
    m_takesBlock0 = report.block0Writable == 1;
    const std::vector<Text> reasons = writecheck::bambuClone(report, m_dump);
    m_erase.wipeKeys();
    m_erase = m_isInUse && reasons.empty() ? tagreset::plan(report).classic : mfcreset::Request();
    m_erase.isClone = true; // or may be one
    m_state = reasons.empty() ? State::Checked : State::Checking;
    return reasons;
}

FlowNext CloneFlow::refused(const std::string &code, const Text &message)
{
    m_state = State::Idle;
    m_erase.wipeKeys();
    FlowNext end;
    end.code = code;
    end.message = message;
    return end;
}

FlowNext CloneFlow::cleared()
{
    if (m_state != State::Checked)
        return {};
    FlowNext out = send(State::Select, OSC_STEP("BambuClone", "Detect tag type"),
                        {{SP_KEY_CMD, jsonString(SP_CMD_SELECT)}});
    return out;
}

void CloneFlow::log(const Text &text)
{
    m_log.push_back(text);
    m_last = text;
}

FlowNext CloneFlow::next(Kind kind)
{
    FlowNext out;
    out.kind = kind;
    out.log = std::exchange(m_log, {});
    return out;
}

FlowNext CloneFlow::send(State state, const Text &description, JsonObject command)
{
    m_state = state;
    FlowNext out = next(Kind::Send);
    out.description = description;
    out.command = std::move(command);
    return out;
}

FlowNext CloneFlow::ask(Question question)
{
    m_state = State::Asking;
    FlowNext out = next(Kind::Ask);
    out.question = std::move(question);
    return out;
}

FlowNext CloneFlow::run(State state, const Text &description, std::vector<Step> steps, std::vector<Text> logStarted)
{
    m_state = state;
    m_steps = std::move(steps);
    FlowNext out = next(Kind::Run);
    out.description = description;
    out.logStarted = std::move(logStarted);
    return out;
}

FlowNext CloneFlow::reply(const Reply &reply)
{
    return handle(reply, true);
}

FlowNext CloneFlow::noAnswer()
{
    return handle(Reply(), false);
}

FlowNext CloneFlow::handle(const Reply &reply, bool answer)
{
    m_readerError = stringAt(reply.message, SP_KEY_ERROR);
    switch (m_state) {
    case State::Select:
        return onSelected(reply, answer);
    case State::Probe: {
        if (!m_takesBlock0) { // sent a select
            const tagid::Identity card = tagid::fromReply(tagid::selectReply(reply));
            if (!reply.isOk())
                return failReader(reply, answer);
            return equalNoCase(card.uid, m_checked.uid) && tagid::clonePath(card, nullptr) == m_path
                       ? empty()
                       : fail(SP_ERR_TAG_MISMATCH, gate::tagChanged());
        }
        const gate::Block0 block0 = gate::block0Answer(reply, &m_logins);
        if (block0 == gate::Block0::Again)
            return probeAgain();
        if (block0 == gate::Block0::Writable)
            return empty();
        if (block0 == gate::Block0::Fixed)
            return fail(SP_ERR_TAG_MISMATCH, gate::tagChanged());
        return failReader(reply, answer);
    }
    case State::Empty:
        return emptied(answer ? m_reset.reply(reply) : m_reset.noAnswer());
    case State::Verify:
        return onVerified(reply, answer);
    case State::SealCheck:
        return onSealChecked(reply);
#if OSC_FEATURE_AMS_CHECK
    case State::AmsSelect:
        return onAmsSelected(reply, answer);
#endif
    case State::AmsA:
    case State::AmsB:
        return onAmsProbe(m_state == State::AmsB, reply);
    default:
        return {}; // no command is out
    }
}

FlowNext CloneFlow::onSelected(const Reply &reply, bool answer)
{
    if (!reply.isOk())
        return failReader(reply, answer);
    m_result.card = tagid::fromReply(tagid::selectReply(reply));
    const tagid::Identity &card = m_result.card;
    if (!gate::isCheckedTag(m_checked, card.uid))
        return fail(SP_ERR_TAG_MISMATCH, gate::tagChanged());
    Text reason, text;
    m_result.path = tagid::clonePath(card, &reason);
    if (m_result.path == tagid::ClonePath::None && (m_isInUse || !m_rest.empty())
        && tagid::clonePath(m_checked, nullptr) == m_result.path)
        m_result.path = m_path; // only the check sees it
    const ReaderInfo reader = m_hooks.reader();
    const auto withData = [this](const Text &text) {
        return m_isFilled ? Text("", "%1\n\n%2").arg(replaces()).arg(text) : text;
    };
    switch (m_result.path) {
    case tagid::ClonePath::None:
        return fail("not_possible", OSC_TR("BambuClone", "No Bambu clone possible: %1").arg(reason),
                    reason.meaning() != Text::Meaning::Stays);
    case tagid::ClonePath::Unknown:
        // No probes: the reader lacks their frames
        //: %1 = reader chip, e.g. PN5180
        text = OSC_TR("BambuClone", "The %1 cannot write clones yet.");
        return fail(SP_ERR_NOT_SUPPORTED, Text(text).arg(reader.hasChip() ? reader.readers.front().chip : "reader"));
    case tagid::ClonePath::Cuid:
        return ask({"magic-cuid", Question::Kind::Warning, OSC_TR("BambuClone", "Gen 2 tag (CUID)"),
                    withData(OSC_TR("BambuClone", "The AMS can make Gen 2 (CUID) tags unusable. Gen 4, FUID and UFUID "
                                                  "tags work.\n\nWrite the clone anyway?")),
                    {}, {}});
    case tagid::ClonePath::Fuid:
        if (!m_rest.empty()) // nothing gets lost
            return writeCuid();
        return ask({"magic-fuid", Question::Kind::Warning, OSC_TR("BambuClone", "FUID tag"),
                    withData(OSC_TR("BambuClone", "A FUID tag takes a UID only once. After this write it keeps UID %1 "
                                                  "for good.\n\nWrite the clone?")
                                 .arg(m_dump.uid)),
                    OSC_TR("OpenSpoolTab", "Write tag"),
                    OSC_TR("OsdMode", "I know that the tag keeps this UID for good.")});
    case tagid::ClonePath::Ufuid:
        if (!reader.hasFullRaw())
            return fail(SP_ERR_NOT_SUPPORTED,
                        OSC_TR("BambuClone", "This reader cannot write UFUID tags."));
        text = OSC_TR("BambuClone", "After writing, the tag is sealed: its content and UID can then never be "
                                    "changed again. The AMS ignores unsealed tags.\n\nWrite and seal?");
        {
            Question seal{"magic-ufuid", Question::Kind::Warning, OSC_TR("BambuClone", "UFUID tag"), withData(text),
                          {}, {}};
            asksLock(&seal);
            return ask(seal);
        }
    case tagid::ClonePath::Gen4Gtu:
        break;
    }
    if (!m_isFilled)
        return writeGtu();
    return ask({"magic-overwrite", Question::Kind::Warning, OSC_TR("OsdMode", "Tag is not empty"), replaces(),
                OSC_TR("OpenSpoolTab", "Write tag"), {}});
}

FlowNext CloneFlow::answered(bool yes)
{
    if (m_state != State::Asking)
        return {};
    if (!yes)
        return fail(code::Declined, OSC_TR("BambuClone", "Cancelled."));
    switch (m_result.path) {
    case tagid::ClonePath::Ufuid:
        return writeUfuid();
    case tagid::ClonePath::Gen4Gtu:
        return writeGtu();
    default:
        return m_isInUse ? probeAgain() : writeCuid();
    }
}

Text CloneFlow::replaces() const
{
    if (!m_isFilled)
        return {};
    //: %1 = UID
    return OSC_TR("OsdMode", "The clone replaces all data and the UID of tag %1.").arg(m_checked.uid);
}

FlowNext CloneFlow::probeAgain()
{
    const Text same = OSC_STEP("magicclone", "Check that the same tag is on the reader");
    if (!m_takesBlock0) // its type tells it from the original
        return send(State::Probe, same, {{SP_KEY_CMD, jsonString(SP_CMD_SELECT)}});
    return send(State::Probe, same, gate::block0Probe(m_erase));
}

FlowNext CloneFlow::empty()
{
    FlowNext out = emptied(m_reset.start(std::exchange(m_erase, {})));
    out.logStarted = {gate::keepTagHint()};
    return out;
}

FlowNext CloneFlow::emptied(const JobNext &job)
{
    if (job.kind == JobNext::Kind::Send) {
        FlowNext out = send(State::Empty, job.step, job.command);
        out.quiet = job.quiet;
        if (job.total > 0) {
            m_sectorsDone = job.done;
            m_sectors = job.total;
        }
        out.done = m_sectorsDone;
        out.total = m_sectors;
        return out;
    }
    m_reset.wipeKeys();
    if (job.kind == JobNext::Kind::Finished) {
        if (m_names)
            m_names->clearUid(m_checked.uid);
        return writeCuid();
    }
    const bool nothing = job.code != SP_ERR_WRITE_FAILED;
    return fail(nothing ? job.code : SP_ERR_WRITE_FAILED,
                OSC_TR("BambuClone", "Writing the clone failed: %1").arg(job.error), !nothing);
}

FlowNext CloneFlow::writeUfuid()
{
    return run(State::Write, OSC_STEP("BambuClone", "Write Bambu clone (UFUID)"),
               magicclone::boundTo(m_result.card.uid, magicclone::ufuidWrite(m_dump.data)),
               {gate::keepTagHint()});
}

FlowNext CloneFlow::writeGtu()
{
    return run(State::Write, OSC_STEP("BambuClone", "Write Bambu clone (Gen 4)"),
               magicclone::boundTo(m_result.card.uid, magicclone::gtuWrite(m_dump.data), m_dump.uid),
               {gate::keepTagHint()});
}

// The reader checks and verifies every block
FlowNext CloneFlow::writeCuid()
{
    return run(State::Write, OSC_STEP("BambuClone", "Write Bambu clone"),
               magicclone::cuidWrite(m_dump.data, m_result.card.uid, m_hooks.reader().maxLine, m_rest),
               m_isInUse ? std::vector<Text>() : std::vector<Text>{gate::keepTagHint()});
}

FlowNext CloneFlow::notSent()
{
    // The clone is on the card already
    if (m_state == State::Verify || m_state == State::SealCheck || m_result.verified)
        return noAnswer();
    if (m_state == State::Empty)
        return emptied(m_reset.notSent());
    return m_state == State::Idle ? FlowNext() : fail(SP_ERR_BUSY, {}); // the sender told why
}

FlowNext CloneFlow::notStarted(const Text &error)
{
    // The clone is written, only not sealed
    if (m_state == State::Seal) {
        const Text why = error.isEmpty() ? notAcceptedText() : error;
        return fail("seal_failed", OSC_TR("BambuClone", "Sealing failed: %1").arg(why), true);
    }
    if (m_state != State::Write)
        return {};
    return fail(m_isInUse ? SP_ERR_WRITE_FAILED : SP_ERR_BUSY, {}, m_isInUse); // emptied already
}

FlowNext CloneFlow::ended(bool ok, const Text &error, const std::string &code, int failedStep)
{
    if (m_state == State::Seal) {
        // The last frame may have sealed it anyway
        if (!ok && failedStep < int(m_steps.size()) - 2)
            return fail("seal_failed", OSC_TR("BambuClone", "Sealing failed: %1").arg(error), true);
        return send(State::SealCheck, OSC_STEP("BambuClone", "Check sealing"),
                    {{SP_KEY_CMD, jsonString(SP_CMD_SELECT)}});
    }
    if (m_state != State::Write)
        return {};
    if (!ok) {
        // The first step writes at most block 0
        const bool refused = failedStep == 0 && code == SP_ERR_AUTH_FAILED;
        const bool nothing = !m_isInUse && m_rest.empty()
                             && (refused
                                 || magicclone::nothingWritten(m_result.path == tagid::ClonePath::Ufuid, failedStep, code));
        return fail(nothing ? code : SP_ERR_WRITE_FAILED,
                    OSC_TR("BambuClone", "Writing the clone failed: %1").arg(error), !nothing);
    }
    FlowNext out = send(State::Verify, OSC_STEP("BambuClone", "Verify Bambu clone"),
                        {{SP_KEY_CMD, jsonString(CmdBambuRead)}});
    return out;
}

FlowNext CloneFlow::onVerified(const Reply &reply, bool answer)
{
    if (!reply.isOk()) {
        // Not read: the clone may be right
        //: %1 = reason
        const Text text = OSC_TR("BambuClone", "The clone is written, but could not be checked: %1");
        return fail(SP_ERR_VERIFY_FAILED, Text(text).arg(answer ? errorText(reply.message) : noAnswerText()), false);
    }
    const Dump read = Dump::fromHexBlocks(stringAt(reply.message, SP_KEY_UID), reply.blocks);
    if (!read.isValid() || !Dump::sameClone(read, m_dump))
        return fail(SP_ERR_VERIFY_FAILED,
                    OSC_TR("BambuClone", "The clone was not written correctly."), true);
    if (m_result.path == tagid::ClonePath::Ufuid)
        return run(State::Seal, OSC_STEP("BambuClone", "Seal UFUID tag"),
                   magicclone::boundTo(m_dump.uid, magicclone::ufuidSeal()), {});
    m_result.verified = true;
    log(OSC_TR("BambuClone", "Bambu clone written and checked."));
    return finishWithAms();
}

FlowNext CloneFlow::onSealChecked(const Reply &reply)
{
    const tagid::Identity card = tagid::fromReply(tagid::selectReply(reply));
    if (!card.isValid() || !equalNoCase(card.uid, m_dump.uid))
        return fail("seal_unconfirmed",
                    OSC_TR("BambuClone", "No or another tag is on the reader; the clone may not be sealed."));
    if (card.hasMagic(SP_MAGIC_GEN1A) || card.hasMagic(SP_MAGIC_GEN1B)
        || card.hasMagic(SP_MAGIC_USCUID))
        return fail("seal_unconfirmed",
                    OSC_TR("BambuClone", "The tag may not be sealed."));
    m_result.verified = true;
    log(OSC_TR("BambuClone", "Bambu clone written, checked and sealed."));
    return finishWithAms();
}

FlowNext CloneFlow::finishWithAms()
{
    FlowNext out;
    return startAms(&out) ? out : succeed();
}

// Issue #41: the AMS overwrites writable block 0
bool CloneFlow::startAms(FlowNext *next)
{
    if (!amsPossible())
        return false;
    // Keys of the clone in sector 0
    m_amsUid = m_dump.uid;
    m_amsKeys[0] = m_dump.data.substr(3 * Dump::BlockSize, 6);
    m_amsKeys[1] = m_dump.data.substr(3 * Dump::BlockSize + 10, 6);
    *next = probeBlock0(false);
    return true;
}

bool CloneFlow::amsPossible()
{
    const Text blocked = m_hooks.blocked ? m_hooks.blocked() : Text();
    if (!blocked.isEmpty()) {
        log(blocked);
        return false;
    }
    if (!m_hooks.reader().hasFullRaw()) {
        m_result.ams = Ams::Skipped;
        log(OSC_TR("BambuClone", "This reader cannot check for AMS safety."));
        return false;
    }
    return true;
}

FlowNext CloneFlow::probeBlock0(bool keyB)
{
    JsonObject cmd{{SP_KEY_CMD, jsonString(SP_CMD_MFC_WPROBE)},
                   {SP_KEY_BLOCK, jsonNumber(0)},
                   {SP_KEY_KEY, jsonString(toHex(m_amsKeys[keyB ? 1 : 0]))},
                   {SP_KEY_UID, jsonString(m_amsUid)}};
    if (keyB)
        jsonInsert(&cmd, SP_KEY_KEYB, jsonBool(true));
    return send(keyB ? State::AmsB : State::AmsA, OSC_STEP("BambuClone", "Check AMS safety"), std::move(cmd));
}

FlowNext CloneFlow::onAmsProbe(bool keyB, const Reply &reply)
{
    if (reply.code() == SP_ERR_AUTH_FAILED && m_logins.refused())
        return probeBlock0(keyB);
    m_logins.restart();
    if (!reply.isOk()) {
        m_result.ams = Ams::NoResult;
#if OSC_FEATURE_AMS_CHECK
        // Any other tag: the keys do not fit
        if (m_amsAlone && !keyB && reply.code() == SP_ERR_AUTH_FAILED)
            return fail(SP_ERR_WRONG_TAG, OSC_TR("BambuClone", "This is no Bambu Lab tag or clone."));
#endif
        log(OSC_TR("BambuClone", "AMS check without result."));
        return succeed();
    }
    if (taganalysis::probeAnswer(reply) == 1) {
        m_result.ams = Ams::Writable;
        m_result.amsWarning = OSC_TR("BambuClone", "Do not put this tag into the AMS: it overwrites such tags and makes "
                                                   "them unusable.");
        log(OSC_TR("BambuClone", "Warning: %1").arg(m_result.amsWarning));
        return succeed();
    }
    if (!keyB)
        return probeBlock0(true);
    m_result.ams = Ams::Safe;
    log(OSC_TR("BambuClone", "The AMS cannot overwrite this tag."));
    return succeed();
}

FlowNext CloneFlow::succeed()
{
    m_state = State::Idle;
    FlowNext end = next(Kind::Finished);
    end.message = m_last;
    return end;
}

FlowNext CloneFlow::failReader(const Reply &reply, bool answer)
{
    FlowNext end = fail(answer ? reply.code() : code::NoAnswer, {}); // the sender logged it
    if (!answer)
        end.message = noAnswerText();
    return end;
}

FlowNext CloneFlow::fail(const std::string &code, const Text &text, bool resetHint)
{
    if (!text.isEmpty())
        log(text);
    m_state = State::Idle;
    m_erase.wipeKeys();
    FlowNext end = next(Kind::Failed);
    end.hint = resetHint ? FlowNext::Hint::Reset : FlowNext::Hint::None;
    end.uidMayDiffer = resetHint; // block 0 may be written
    end.code = code.empty() ? code::Failed : code;
    end.readerError = text.isEmpty() && !m_readerError.empty();
    end.message = end.readerError ? Text("", "%1").arg(m_readerError) : text;
    return end;
}

} // namespace osc::bambu

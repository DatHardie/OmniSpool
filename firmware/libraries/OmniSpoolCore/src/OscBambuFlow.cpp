#include "OscBambuFlow.h"

#include "OscGate.h"
#include "OscMagicClone.h"
#include "OscMfc.h"
#include "OscProtocol.h"
#include "OscSplitter.h"
#include "OscStrings.h"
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

FlowNext ReadFlow::start()
{
    m_identity = tagid::Identity();
    m_dump = Dump();
    m_running = true;
    FlowNext next;
    next.kind = Kind::Send;
    next.description = OSC_TR("BambuRead", "Read Bambu tag");
    next.command = {{SP_KEY_CMD, jsonString(CmdBambuRead)}};
    next.logStarted = {OSC_TR("BambuRead", "Reading original Bambu tag (keys are derived from the UID) ...")};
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
    if (const int filled = dump.addDerivedKeys(m_hmac); filled > 0)
        next.log = {OSC_TR("BambuRead", "Keys derived from the UID for %1 of 16 sectors (not readable from the tag).")
                        .arg(filled)};
    m_dump = std::move(dump);
    m_running = false;
    return next;
}

FlowNext ReadFlow::notSent()
{
    return m_running ? fail("busy", {}) : FlowNext();
}

FlowNext ReadFlow::noAnswer()
{
    return m_running ? fail("no_answer", {}) : FlowNext();
}

FlowNext ReadFlow::fail(const std::string &code, const Text &error)
{
    m_running = false;
    FlowNext next;
    next.code = code.empty() ? "failed" : code;
    next.message = error;
    return next;
}

bool CloneFlow::start(Dump dump, Text *error)
{
    *this = CloneFlow(std::move(m_hooks));
    m_dump = std::move(dump);
    m_dump.addDerivedKeys(m_hooks.hmac);
    // Many Gen 2 cards answer from block 0
    const Bytes &b = m_dump.data;
    if (!mfc::block0TypeValid(b)) {
        *error = OSC_TR("BambuClone", "Block 0 of dump %1 does not describe a MIFARE Classic tag with a 4-byte UID "
                                      "(SAK %2, ATQA %3); writing it would make the card unusable.")
                     .arg(m_dump.uid)
                     .arg(hexAt(b, 5, 1))
                     .arg(hexAt(b, 7, 1) + (b.size() < 8 ? std::string() : hexAt(b, 6, 1)));
        return false;
    }
    if (!m_dump.isValid() || osc::toHex(b.substr(0, 4)) != upperAscii(m_dump.uid)) {
        //: %1 = UID
        *error = OSC_TR("BambuClone", "Dump %1 is incomplete or belongs to another UID.").arg(m_dump.uid);
        return false;
    }
    if (!mfc::block0Valid(b.substr(0, 16))) {
        //: %1 = UID, BCC = check byte of the UID
        *error = OSC_TR("BambuClone", "Block 0 of dump %1 has a wrong check byte (BCC); writing it would make the card "
                                      "unusable.").arg(m_dump.uid);
        return false;
    }
    // The reader would refuse it after block 0
    for (int sector = 0; sector < Dump::BlockCount / 4; ++sector) {
        if (!mfc::accessBytesValid(b.substr(size_t(sector * 4 + 3) * 16 + 6, 3))) {
            //: %1 = UID, %2 = sector number
            *error = OSC_TR("BambuClone", "Dump %1 has invalid access bits in sector %2; written to a tag, they would "
                                          "block that sector for good.")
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
        *error = OSC_TR("OsdMode", "The keys in dump %1 do not belong to its UID; a clone of it could not be checked.")
                     .arg(m_dump.uid);
        return false;
    }
    m_state = State::Checking;
    return true;
}

FlowNext CloneFlow::checkAms(Dump dump)
{
    *this = CloneFlow(std::move(m_hooks));
    m_dump = std::move(dump);
    FlowNext out;
    if (!startAms(&out)) {
        out = next(Kind::Failed);
        out.message = m_last;
    }
    return out;
}

std::vector<Text> CloneFlow::check(const taganalysis::Report &report)
{
    if (m_state != State::Checking && m_state != State::Checked)
        return {}; // not started
    m_checked = report.identity;
    m_isFilled = report.content != taganalysis::Content::Empty;
    const std::vector<Text> reasons = writecheck::bambuClone(report);
    m_state = reasons.empty() ? State::Checked : State::Checking;
    return reasons;
}

FlowNext CloneFlow::refused(const std::string &code, const Text &message)
{
    m_state = State::Idle;
    FlowNext end;
    end.code = code;
    end.message = message;
    return end;
}

FlowNext CloneFlow::cleared()
{
    if (m_state != State::Checked)
        return {};
    FlowNext out = send(State::Select, OSC_TR("BambuClone", "Detect card type"),
                        {{SP_KEY_CMD, jsonString(SP_CMD_SELECT)}});
    out.logStarted = {OSC_TR("BambuClone", "Detecting the card type ...")};
    m_last = out.logStarted.back();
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
    m_last = out.logStarted.back();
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
    case State::Verify:
        return onVerified(reply);
    case State::SealCheck:
        return onSealChecked(reply);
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
        return fail(answer ? reply.code() : "no_answer", {});
    m_result.card = tagid::fromReply(tagid::selectReply(reply));
    const tagid::Identity &card = m_result.card;
    log(tagid::describe(card));
    if (!gate::isCheckedTag(m_checked, card.uid))
        return fail(SP_ERR_TAG_MISMATCH, gate::tagChanged());
    Text reason, text;
    m_result.path = tagid::clonePath(card, &reason);
    const ReaderInfo reader = m_hooks.reader();
    //: %1 = UID
    const Text replaces = OSC_TR("OsdMode", "The clone replaces all data and the UID of tag %1.").arg(card.uid);
    switch (m_result.path) {
    case tagid::ClonePath::None:
        return fail("not_possible", OSC_TR("BambuClone", "No Bambu clone possible: %1").arg(reason), true);
    case tagid::ClonePath::Unknown:
        // PN532: frames for the probes not tested yet
        if (!reader.hasFullRaw()) {
            //: %1 = reader chip, e.g. PN532
            text = OSC_TR("BambuClone", "The %1 cannot check for magic cards yet; no clone is written.");
            return fail("not_supported", Text(text).arg(reader.hasChip() ? reader.readers.front().chip : "reader"));
        }
        log(OSC_TR("BambuClone", "The reader did not check for magic features; writing as on a Magic CUID Gen 2 card."));
        return writeCuid();
    case tagid::ClonePath::Cuid:
        return ask({"magic-cuid", Question::Kind::Warning, OSC_TR("BambuClone", "Magic CUID Gen 2 card"),
                    OSC_TR("BambuClone", "The AMS writes to block 0 of Gen 2 (CUID) cards and can make them unusable "
                                         "(Bambu Research Group RFID Tag Guide, issue #41). Gen 4, FUID and UFUID cards "
                                         "work.\n\nWrite the clone anyway?"),
                    {}, {}});
    case tagid::ClonePath::Fuid:
        return ask({"magic-fuid", Question::Kind::Question, OSC_TR("BambuClone", "FUID card"),
                    OSC_TR("BambuClone", "A FUID card takes the UID only once. After this write the card keeps UID %1 "
                                         "for good.\n\nWrite the clone?")
                        .arg(m_dump.uid),
                    {}, {}});
    case tagid::ClonePath::Ufuid:
        if (!reader.hasFullRaw())
            return fail("not_supported",
                        OSC_TR("BambuClone", "The reader cannot send the short frames a UFUID card needs."));
        text = OSC_TR("BambuClone", "The clone is written through the Gen 1 backdoor, read back and then the card "
                                    "is sealed: afterwards it no longer accepts magic commands, and its content "
                                    "and UID stay as written for good. The AMS ignores unsealed cards.\n\nWrite "
                                    "and seal?");
        return ask({"magic-ufuid", Question::Kind::Question, OSC_TR("BambuClone", "UFUID card"),
                    m_isFilled ? Text("", "%1\n\n%2").arg(replaces).arg(text) : text, {}, {}});
    case tagid::ClonePath::Gen4Gtu:
        break;
    }
    if (!m_isFilled)
        return writeGtu();
    return ask({"magic-overwrite", Question::Kind::Warning, OSC_TR("OsdMode", "Tag is not empty"), replaces,
                OSC_TR("OpenSpoolTab", "Write tag"), {}});
}

FlowNext CloneFlow::answered(bool yes)
{
    if (m_state != State::Asking)
        return {};
    if (!yes)
        return fail("declined", OSC_TR("BambuClone", "Cancelled."));
    switch (m_result.path) {
    case tagid::ClonePath::Ufuid:
        return writeUfuid();
    case tagid::ClonePath::Gen4Gtu:
        return writeGtu();
    default:
        return writeCuid();
    }
}

FlowNext CloneFlow::writeUfuid()
{
    return run(State::Write, OSC_TR("BambuClone", "Write Bambu clone (UFUID)"),
               magicclone::boundTo(m_result.card.uid, magicclone::ufuidWrite(m_dump.data)),
               {OSC_TR("BambuClone", "Writing a full clone of UID %1 onto the UFUID card ...").arg(m_dump.uid),
                gate::keepTagHint()});
}

FlowNext CloneFlow::writeGtu()
{
    return run(State::Write, OSC_TR("BambuClone", "Write Bambu clone (Gen 4)"),
               magicclone::boundTo(m_result.card.uid, magicclone::gtuWrite(m_dump.data), m_dump.uid),
               {OSC_TR("BambuClone", "Writing a full clone of UID %1 onto the Gen 4 card ...").arg(m_dump.uid),
                gate::keepTagHint()});
}

// The reader checks and verifies every block
FlowNext CloneFlow::writeCuid()
{
    return run(State::Write, OSC_TR("BambuClone", "Write Bambu clone"),
               magicclone::cuidWrite(m_dump.data, m_result.card.uid, m_hooks.reader().maxLine),
               {OSC_TR("BambuClone", "Writing a full clone of UID %1 (including the UID) ...").arg(m_dump.uid),
                gate::keepTagHint()});
}

FlowNext CloneFlow::notSent()
{
    // The clone is on the card already
    if (m_state == State::Verify || m_state == State::SealCheck || m_result.verified)
        return noAnswer();
    return m_state == State::Idle ? FlowNext() : fail("busy", {}); // the sender told why
}

FlowNext CloneFlow::notStarted()
{
    return m_state == State::Write || m_state == State::Seal ? fail("busy", {}) : FlowNext();
}

FlowNext CloneFlow::ended(bool ok, const Text &error, const std::string &code, int failedStep)
{
    if (m_state == State::Seal) {
        if (!ok)
            return fail("seal_failed", OSC_TR("BambuClone", "Sealing failed: %1").arg(error), true);
        return send(State::SealCheck, OSC_TR("BambuClone", "Check sealing"),
                    {{SP_KEY_CMD, jsonString(SP_CMD_SELECT)}});
    }
    if (m_state != State::Write)
        return {};
    if (!ok) {
        // No or another tag: nothing written yet
        const bool nothing = failedStep == 0 && (code == SP_ERR_NO_TAG || code == SP_ERR_TAG_MISMATCH);
        return fail(nothing ? code : "write_failed", OSC_TR("BambuClone", "Writing the clone failed: %1").arg(error),
                    !nothing);
    }
    FlowNext out = send(State::Verify, OSC_TR("BambuClone", "Verify Bambu clone"),
                        {{SP_KEY_CMD, jsonString(CmdBambuRead)}});
    out.logStarted = {OSC_TR("BambuClone", "Reading the clone back ...")};
    m_last = out.logStarted.back();
    return out;
}

FlowNext CloneFlow::onVerified(const Reply &reply)
{
    const Dump read = Dump::fromHexBlocks(stringAt(reply.message, SP_KEY_UID), reply.blocks);
    if (!reply.isOk() || !read.isValid() || !Dump::sameClone(read, m_dump))
        return fail("verify_failed",
                    OSC_TR("BambuClone", "Verification failed: the card does not read back as the dump."), true);
    if (m_result.path == tagid::ClonePath::Ufuid)
        return run(State::Seal, OSC_TR("BambuClone", "Seal UFUID card"),
                   magicclone::boundTo(m_dump.uid, magicclone::ufuidSeal()),
                   {OSC_TR("BambuClone", "Clone verified, sealing the UFUID card ...")});
    m_result.verified = true;
    log(OSC_TR("BambuClone", "OK: Bambu clone written and verified (UID %1).").arg(read.uid));
    return finishWithAms();
}

FlowNext CloneFlow::onSealChecked(const Reply &reply)
{
    const tagid::Identity card = tagid::fromReply(tagid::selectReply(reply));
    if (!card.isValid() || !equalNoCase(card.uid, m_dump.uid))
        return fail("seal_unconfirmed",
                    OSC_TR("BambuClone", "No or another tag is on the reader: sealing is not confirmed."));
    if (card.hasMagic(SP_MAGIC_GEN1A) || card.hasMagic(SP_MAGIC_GEN1B)
        || card.hasMagic(SP_MAGIC_USCUID))
        return fail("seal_unconfirmed",
                    OSC_TR("BambuClone", "The card still answers magic commands: sealing is not confirmed."));
    m_result.verified = true;
    log(OSC_TR("BambuClone", "OK: Bambu clone written, verified and sealed (UID %1).").arg(card.uid));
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
    const Text blocked = m_hooks.blocked ? m_hooks.blocked() : Text();
    if (!blocked.isEmpty()) {
        log(blocked);
        return false;
    }
    if (!m_dump.isValid()) {
        log(OSC_TR("BambuClone", "No dump loaded: the AMS check uses the keys of the cloned dump."));
        return false;
    }
    if (!m_hooks.reader().hasFullRaw()) {
        m_result.ams = Ams::Skipped;
        log(OSC_TR("BambuClone", "AMS check skipped: this reader chip cannot test block 0 yet."));
        return false;
    }
    log(OSC_TR("BambuClone", "Checking whether the AMS can overwrite block 0 of UID %1 ...").arg(m_dump.uid));
    *next = probeBlock0(false);
    return true;
}

// Keys of the clone in sector 0
FlowNext CloneFlow::probeBlock0(bool keyB)
{
    const Bytes key = m_dump.data.substr(3 * Dump::BlockSize + (keyB ? 10 : 0), 6);
    JsonObject cmd{{SP_KEY_CMD, jsonString(SP_CMD_MFC_WPROBE)},
                   {SP_KEY_BLOCK, jsonNumber(0)},
                   {SP_KEY_KEY, jsonString(toHex(key))},
                   {SP_KEY_UID, jsonString(m_dump.uid)}};
    if (keyB)
        jsonInsert(&cmd, SP_KEY_KEYB, jsonBool(true));
    return send(keyB ? State::AmsB : State::AmsA, OSC_TR("BambuClone", "Check AMS safety"), std::move(cmd));
}

FlowNext CloneFlow::onAmsProbe(bool keyB, const Reply &reply)
{
    const char *key = keyB ? "B" : "A";
    if (!reply.isOk()) {
        m_result.ams = Ams::NoResult;
        log(OSC_TR("BambuClone", "AMS check without result (key %1); the card was not changed.").arg(key));
        return succeed();
    }
    const JsonValue writable = jsonValue(reply.message, SP_KEY_WRITABLE);
    if (writable.kind == JsonValue::Kind::Bool && writable.text == "true") {
        m_result.ams = Ams::Writable;
        m_result.amsWarning = OSC_TR("BambuClone", "Block 0 accepts writes with key %1. The AMS overwrites block 0 of "
                                                   "such cards and makes them unusable (Bambu Research Group RFID Tag "
                                                   "Guide, issue #41). Do not put this card into the AMS.")
                                  .arg(key);
        log(OSC_TR("BambuClone", "Warning: %1").arg(m_result.amsWarning));
        return succeed();
    }
    if (!keyB)
        return probeBlock0(true);
    m_result.ams = Ams::Safe;
    log(OSC_TR("BambuClone", "OK: block 0 refuses writes with key A and key B. Cards like this survive the AMS (RFID "
                             "Tag Guide, issue #41)."));
    return succeed();
}

FlowNext CloneFlow::succeed()
{
    m_state = State::Idle;
    FlowNext end = next(Kind::Finished);
    end.message = m_last;
    return end;
}

FlowNext CloneFlow::fail(const std::string &code, const Text &text, bool resetHint)
{
    if (!text.isEmpty())
        log(text);
    m_state = State::Idle;
    FlowNext end = next(Kind::Failed);
    end.hint = resetHint ? FlowNext::Hint::Reset : FlowNext::Hint::None;
    end.code = code.empty() ? "failed" : code;
    end.readerError = text.isEmpty() && !m_readerError.empty();
    end.message = end.readerError ? Text("", "%1").arg(m_readerError) : text;
    return end;
}

} // namespace osc::bambu

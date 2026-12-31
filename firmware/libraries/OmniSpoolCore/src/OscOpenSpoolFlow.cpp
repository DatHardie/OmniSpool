#include "OscOpenSpoolFlow.h"

#include "OscGate.h"
#include "OscNdef.h"
#include "OscProtocol.h"
#include "OscStrings.h"
#include "OscTagReset.h"
#include "OscTigerTagFlow.h"
#include "OscWriteCheck.h"

#include <algorithm>

namespace osc::openspool {

using Kind = FlowNext::Kind;

namespace {

// One of the passwords opened a sector
bool knowsKeyB(const taganalysis::Report &report)
{
    return std::any_of(report.sectors.begin(), report.sectors.end(), [](const taganalysis::Sector &s) {
        return (s.kind == taganalysis::SectorKind::Ndef || s.kind == taganalysis::SectorKind::Mad)
               && s.keyB.source == tagkeys::Source::Password;
    });
}

} // namespace

#if OSC_FEATURE_READ_FLOWS
FlowNext ReadFlow::start()
{
    m_result = Result();
    m_log.clear();
    m_state = State::Select;
    FlowNext next;
    next.kind = Kind::Send;
    next.description = OSC_TR("OpenSpoolRead", "Identify tag");
    next.command = {{SP_KEY_CMD, jsonString(SP_CMD_SELECT)}};
    next.logStarted = {OSC_TR("OpenSpoolRead", "Checking the tag ... (place the tag on the reader)")};
    return next;
}

FlowNext ReadFlow::reply(const Reply &reply)
{
    if (m_state != State::Select && m_state != State::Ntag)
        return {}; // no command is out
    if (m_state == State::Select) {
        if (!reply.isOk())
            return failReader(reply);
        m_result.identity = tagid::fromReply(tagid::selectReply(reply));
        return onSelected();
    }
    if (reply.code() == SP_ERR_WRONG_TAG && m_result.identity.ntagModel().empty())
        return otherTag();
    const ntag::TagInfo tag = ntag::fromReply(reply);
    if (!tag.isValid())
        return reply.isOk() ? fail("unexpected_reply", ntag::unexpectedReply()) : failReader(reply);
    m_result.ntag = tag;
    if (tag.isReadOnly())
        m_log.push_back(OSC_TR("OpenSpoolRead", "Locked for good."));
    else if (tag.isPasswordProtected())
        m_log.push_back(OSC_TR("OpenPrintTagTab", "Protected with a password."));
    bool found = false;
    const Bytes message = ndef::findTlvMessage(tag.data, &found);
    if (!found)
        return fail("no_data", OSC_TR("OpenSpoolRead", "The tag holds no OpenSpool data."));
    return decode(message);
}

FlowNext ReadFlow::onSelected()
{
    const tagid::Identity &id = m_result.identity;
    if (id.sak == "00") {
        // Type 2: NTAG flow
        m_state = State::Ntag;
        FlowNext next;
        next.kind = Kind::Send;
        next.log = std::exchange(m_log, {});
        next.description = OSC_TR("OpenSpoolRead", "Read OpenSpool tag");
        next.command = {{SP_KEY_CMD, jsonString(SP_CMD_NTAG_READ)}, {SP_KEY_UID, jsonString(id.uid)}};
        if (id.ntagModel().empty())
            next.quiet = {SP_ERR_WRONG_TAG};
        return next;
    }
    const int blocks = id.classicBlocks();
    if (blocks == 64 || blocks == 256) {
        m_state = State::Mfc;
        FlowNext next;
        next.kind = Kind::Run;
        next.log = std::exchange(m_log, {});
        return next;
    }
    return otherTag();
}

FlowNext ReadFlow::otherTag()
{
    return fail(SP_ERR_WRONG_TAG,
                m_result.identity.classicBlocks() == 20
                    ? OSC_TR("OpenSpoolRead", "OpenSpool needs a MIFARE Classic tag with 1K or 4K.")
                    : OSC_TR("OpenSpoolRead", "OpenSpool needs an NTAG21x or a MIFARE Classic 1K/4K tag."));
}

mfcndef::Request ReadFlow::request() const
{
    mfcndef::Request request;
    request.uid = m_result.identity.uid;
    request.tagBlocks = m_result.identity.classicBlocks();
    return request;
}

FlowNext ReadFlow::notStarted(const Text &error)
{
    return m_state == State::Mfc ? fail(SP_ERR_BUSY, error) : FlowNext();
}

FlowNext ReadFlow::ended(const mfcndef::Outcome &outcome)
{
    if (m_state != State::Mfc)
        return {};
    if (!outcome.ok) {
        FlowNext next = fail(outcome.code, outcome.error);
        next.readerError = outcome.silent;
        return next;
    }
    m_result.protectionKnown = outcome.protectionKnown;
    m_result.protection = outcome.protection;
    if (outcome.protectionKnown) {
        switch (outcome.protection) {
        case mfc::Protection::None:
            break;
        case mfc::Protection::Password:
            m_log.push_back(OSC_TR("OpenPrintTagTab", "Protected with a password."));
            break;
        case mfc::Protection::Lock:
            m_log.push_back(OSC_TR("OpenSpoolRead", "Locked for good."));
            break;
        }
    }
    return decode(outcome.message);
}

FlowNext ReadFlow::decode(const Bytes &message)
{
    // Formatted for NDEF, nothing in it
    if (message.empty())
        return fail("no_data", OSC_TR("OpenSpoolRead", "The tag holds no OpenSpool data."));
    Data data;
    Text error;
    if (!fromNdefMessage(message, m_parse, &data, &error))
        return fail("invalid_data", error);
    m_result.message = message;
    m_result.data = data;
    m_state = State::Idle;
    FlowNext next;
    next.kind = Kind::Finished;
    next.log = std::exchange(m_log, {});
    next.log.push_back(OSC_TR("OpenSpoolRead", "OpenSpool data read."));
    return next;
}

FlowNext ReadFlow::notSent()
{
    return m_state == State::Idle ? FlowNext() : fail(SP_ERR_BUSY, {});
}

FlowNext ReadFlow::noAnswer()
{
    if (m_state == State::Idle)
        return {};
    FlowNext next = fail(code::NoAnswer, noAnswerText());
    next.readerError = true; // the sender logged it
    return next;
}

FlowNext ReadFlow::fail(const std::string &code, const Text &error)
{
    m_state = State::Idle;
    FlowNext next;
    next.log = std::exchange(m_log, {});
    next.code = code.empty() ? code::Failed : code;
    next.message = error;
    return next;
}

FlowNext ReadFlow::failReader(const Reply &reply)
{
    FlowNext next = fail(reply.code(), Text("", "%1").arg(stringAt(reply.message, SP_KEY_ERROR)));
    next.readerError = true;
    return next;
}
#endif // OSC_FEATURE_READ_FLOWS

bool WriteFlow::start(WriteRequest request, Text *error)
{
    WriteFlow fresh(m_names);
#if OSC_FEATURE_PC_EXTRAS
    fresh.m_othersUid = std::move(m_othersUid);
    fresh.m_others = std::move(m_others);
#endif
    *this = std::move(fresh);
    const std::vector<Text> errors = request.removeOnly ? std::vector<Text>() : validate(request.data);
    if (!errors.empty()) {
        *error = joined(errors);
        return false;
    }
    if (!request.removeOnly && request.protection == TagProtection::Password && request.passwordName.empty()) {
        *error = OSC_TR("OpenSpoolWrite", "Choose or create a password first.");
        return false;
    }
    m_request = std::move(request);
    if (!m_request.removeOnly)
        m_message = toNdefMessage(m_request.data);
    m_state = State::Checking;
    return true;
}

std::vector<Text> WriteFlow::check(const taganalysis::Report &report)
{
    if (m_state != State::Checking && m_state != State::Checked)
        return {}; // not started
    m_checked = report.identity;
    m_verified = report.ntagPassword;
    m_refused = report.ntagRefused;
#if OSC_FEATURE_PC_EXTRAS
    if (!m_request.removeOnly && m_request.keepsOthers)
        keepOthers(report);
#endif
    const bool isNtag = report.family == taganalysis::Family::Ntag;
    m_isProtected = isNtag && report.ntag.isPasswordProtected() && m_verified != tagkeys::factoryPassword();
    m_isKnown = isNtag ? !m_verified.empty() : knowsKeyB(report);
    m_lacksKeyB = !isNtag && writecheck::passwordUnknown(report) && writecheck::openSpoolUnprotect(report).empty();
    m_newCc = isNtag && !m_request.removeOnly && ntag::planWrite(report.ntag, m_message).startPage == 3;
    m_removes = m_request.protection == TagProtection::None
                && (isNtag ? m_isProtected : writecheck::openSpoolUnprotect(report).empty());
    m_block0Writable = report.block0Writable == 1;
    m_isCertified = report.tigerSignature == tiger::Signature::Valid;
    // A stopped own write is no other data
    bool found = false;
    const Bytes old = taganalysis::ndefMessage(report, &found);
    const bool other = report.content == taganalysis::Content::TigerTag
                       || (report.content == taganalysis::Content::Ndef && found && hasForeignRecords(old));
    m_other = other ? report.content : taganalysis::Content::Empty;
    m_otherDetail = report.contentDetail;
    const tagreset::Plan reset = tagreset::plan(report);
    m_resetHelps = reset.possible();
    const bool getsPassword = !m_request.removeOnly && m_request.protection == TagProtection::Password;
    m_resetNeedsName = isNtag ? m_isProtected || getsPassword
                              : reset.strategy == tagreset::Strategy::Classic && (m_isKnown || getsPassword);
    const std::vector<Text> reasons =
        m_request.removeOnly ? writecheck::openSpoolUnprotect(report)
                             : writecheck::openSpool(report, m_message, m_request.protection);
    m_reason = reasons.size() == 1 ? reasons.front() : Text();
    m_state = reasons.empty() ? State::Checked : State::Checking;
    return reasons;
}

#if OSC_FEATURE_PC_EXTRAS
void WriteFlow::keepOthers(const taganalysis::Report &report)
{
    using taganalysis::Content;
    const std::string uid = tagid::cleanUid(report.identity.uid);
    bool found = false;
    const Bytes message = taganalysis::ndefMessage(report, &found);
    // Cut off while writing: as it was before
    const bool cut = uid == m_othersUid
        && (report.content == Content::Unknown || (report.content == Content::Ndef && found && !hasForeignRecords(message)));
    if (!cut) {
        Text ignored;
        m_others = {};
        m_othersUid.clear();
        if (report.content == Content::OpenSpool && fromNdefMessage(message, m_request.keepsOthers, &m_others, &ignored))
            m_othersUid = uid;
    }
    const bool read = tagid::cleanUid(m_request.readUid) == uid;
    const bool same = !m_othersUid.empty() && sameFilament(m_request.data, m_others, read || cut);
    m_request.data.others = same ? m_others.others : decltype(m_others.others)();
    m_dropped.clear();
    for (const auto &other : m_others.others) {
        if (!same)
            m_dropped.push_back(other.first);
    }
    if (!same)
        m_othersUid.clear();
    m_message = toNdefMessage(m_request.data);
}
#endif

FlowNext WriteFlow::refused(const std::string &code, const Text &message)
{
    m_state = State::Idle;
    FlowNext end;
    const Text::Meaning why = code == gate::Refused ? m_reason.meaning() : Text::Meaning::None;
    const bool noPassword = why == Text::Meaning::NotProtected;
    const bool unknown = why == Text::Meaning::PasswordUnknown;
    end.code = noPassword ? "not_protected" : unknown ? "password_needed" : code;
    end.message = noPassword || unknown ? m_reason : message;
    return end;
}

FlowNext WriteFlow::cleared()
{
    if (m_state != State::Checked)
        return {};
    const std::vector<std::string> names = m_names->namesForTag(m_checked.uid, m_request.passwordName);
    // Nobody confirms a write that cannot start
    if ((m_isProtected || m_lacksKeyB) && names.empty())
        return failNoPassword();
    if ((m_lacksKeyB || (m_isProtected && !m_isKnown)) && m_refused.size() >= names.size())
        return failWrongPassword();
    Question first = question(names);
    if (first.id.empty())
        return select();
    m_state = State::Asking;
    FlowNext ask = next(Kind::Ask);
    ask.question = std::move(first);
    return ask;
}

// At most one, naming everything; none: no ID
Question WriteFlow::question(const std::vector<std::string> &names) const
{
    if (m_request.removeOnly)
        return {};
    const auto both = [](const Text &first, const Text &second) {
        return Text("", "%1\n\n%2").arg(first).arg(second);
    };
    const Text cc = formatsForGood();
    if (m_request.protection == TagProtection::Lock) {
        Text text = OSC_TR("OpenSpoolWrite", "After writing, the tag is locked permanently and can never be changed "
                                             "again. Continue?");
        // Names a writable block 0
        if (m_block0Writable)
            text = both(text, OSC_TR("OpenSpoolWrite", "This is a magic tag: its UID can still be changed "
                                                       "after locking."));
        if (m_newCc)
            text = both(text, cc);
        if (m_isCertified)
            text = both(tigertag::losesSignature().text, text);
        else if (m_other != taganalysis::Content::Empty)
            text = both(writecheck::overwrites("", m_other, m_otherDetail).text, text);
        Question lock{"lock-permanent", Question::Kind::Warning, OSC_TR("OpenSpoolWrite", "Lock tag permanently"),
                      text, {}, {}};
        asksLock(&lock);
        return lock;
    }
    Question q;
    if (m_removes && !names.empty()) {
        const bool isSure = m_isKnown && names.size() == 1 && m_names->contains(names.front());
        q = writecheck::removesPassword(isSure ? names.front() : std::string());
    }
    if (m_isCertified || m_other != taganalysis::Content::Empty) {
        const Text password = q.text;
        const bool removes = !q.id.empty();
        q = m_isCertified ? tigertag::losesSignature()
                          : writecheck::overwrites("openspool-overwrite", m_other, m_otherDetail);
        if (removes)
            q.text = both(password, q.text);
    }
    if (m_newCc)
        q = asksFormat(q.id.empty() ? cc : both(q.text, cc));
    return q;
}

FlowNext WriteFlow::answered(bool yes)
{
    if (m_state != State::Asking)
        return {};
    if (yes)
        return select();
    m_state = State::Idle;
    FlowNext end;
    end.code = code::Declined;
    end.message = OSC_TR("OpenSpoolWrite", "Cancelled.");
    return end;
}

FlowNext WriteFlow::select()
{
#if OSC_FEATURE_PC_EXTRAS
    std::string names;
    for (const std::string &name : m_dropped)
        names += (names.empty() ? "" : ", ") + name;
    if (!names.empty())
        //: %1 = names of fields
        m_log.push_back(OSC_TR("OpenSpoolWrite", "Fields of other programs are left out: %1").arg(names));
#endif
    FlowNext out = send(State::Select, OSC_STEP("OpenSpoolWrite", "Identify tag"),
                        {{SP_KEY_CMD, jsonString(SP_CMD_SELECT)}});
    return out;
}

void WriteFlow::log(const Text &text)
{
    m_log.push_back(text);
    m_last = text;
}

FlowNext WriteFlow::next(Kind kind)
{
    FlowNext out;
    out.kind = kind;
    out.log = std::exchange(m_log, {});
    return out;
}

FlowNext WriteFlow::send(State state, const Text &description, JsonObject command)
{
    m_state = state;
    m_again.restart();
    m_sent = {};
    m_sent.kind = Kind::Send;
    m_sent.description = description;
    m_sent.command = std::move(command);
    if (state != State::Select) {
        // Read, write, change the protection
        const bool changes = m_request.removeOnly || m_request.protection == TagProtection::Password
                             || m_request.protection == TagProtection::Lock || m_removes
                             || (m_request.protection == TagProtection::None && !m_verified.empty());
        m_sent.total = 1 + (m_request.removeOnly ? 0 : 1) + (changes ? 1 : 0);
        m_sent.done = state == State::Inspect ? 0 : state == State::Write ? 1 : m_sent.total - 1;
        m_sent.part = 1;
    }
    FlowNext out = m_sent;
    out.log = std::exchange(m_log, {});
    return out;
}

FlowNext WriteFlow::fetch(State state, const std::string &name)
{
    m_state = state;
    FlowNext out = next(Kind::Fetch);
    out.password = name;
    return out;
}

FlowNext WriteFlow::notSent()
{
    FlowNext end;
    if (m_state == State::Idle)
        return end;
    // The data is on the tag already
    if (m_state == State::Protect || m_state == State::Lock || (m_state == State::Unprotect && !m_request.removeOnly))
        return failProtection(notAcceptedText(), false);
    m_state = State::Idle;
    end.code = SP_ERR_BUSY; // the sender told why
    return end;
}

FlowNext WriteFlow::noAnswer()
{
    return handle(Reply(), false);
}

void WriteFlow::wipePasswords()
{
    wipe(&m_verified);
    for (Bytes &password : m_refused)
        wipe(&password);
    m_refused.clear();
    wipe(&m_tagPwd);
    for (auto &key : m_keys)
        wipe(&key.second);
    m_keys.clear();
    m_job.wipeKeys();
    wipe(&m_sent.command);
    m_sent = {};
    m_again.wipe();
}

FlowNext WriteFlow::reply(const Reply &reply)
{
    // Some tags count passwords that do not fit
    const bool limited = m_tag.limitsPasswords();
    const bool untried = m_verified.empty() && m_state != State::Protect
                         && (reply.code() == SP_ERR_AUTH_FAILED || reply.code() == SP_ERR_TAG_LOST);
    const bool mayRepeat = m_state == State::Inspect || m_state == State::Write || m_state == State::Protect
                           || m_state == State::Unprotect;
    if (mayRepeat && !(limited && untried) && m_again.wants(reply, limited, &m_sent.command))
        return m_sent;
    return handle(m_again.counting(reply), true);
}

FlowNext WriteFlow::handle(const Reply &reply, bool answer)
{
    const bool ok = answer && reply.isOk();
    const std::string code = answer ? reply.code() : code::NoAnswer;
    const Text silent = noAnswerText();
    const Text error = answer ? errorText(reply.message) : silent;
    const bool notSent = notSentToTag(code) || code == SP_ERR_BUSY;
    m_readerError = stringAt(reply.message, SP_KEY_ERROR);
    switch (m_state) {
    case State::Select:
        return ok ? onSelected(reply) : failReader(code, answer);
    case State::Inspect: {
        const ntag::TagInfo tag = ntag::fromReply(reply);
        if (tag.isValid())
            return onInspected(tag);
        if (code == SP_ERR_TAG_MISMATCH)
            return fail(code, gate::tagChanged());
        return ok ? fail("unexpected_reply", ntag::unexpectedReply()) : failReader(code, answer);
    }
    case State::Write:
        if (ok) {
            log(OSC_TR("OpenSpoolWrite", "OpenSpool data written.").as(Text::Meaning::Written));
            return sendProtectionStep();
        }
        if (code == SP_ERR_AUTH_FAILED)
            return failWrongPassword();
        if (notSent)
            return fail(code, error); // nothing written
        return fail(code == SP_ERR_VERIFY_FAILED ? code : SP_ERR_WRITE_FAILED,
                    OSC_TR("OpenSpoolWrite", "Writing failed. The tag may be partly written; write it again."), true);
    case State::Protect:
        if (!ok)
            return failProtection(error, !notSent);
        protectedWith(m_tag.uid);
        m_protection = TagProtection::Password;
        break;
    case State::Unprotect:
    case State::Lock:
        if (!ok && m_state == State::Lock && !notSent) {
            const int page = intAt(reply.message, SP_KEY_PAGE, 3);
            // Locked, but other bits: repeating is refused
            if (code == SP_ERR_VERIFY_FAILED) {
                //: %1 = reason
                const Text text = OSC_TR("OpenSpoolWrite", "The data is written and the tag is read-only from now on, "
                                                           "but its lock could not be confirmed: %1 Analyse the tag "
                                                           "to check it.");
                return fail("lock_incomplete", Text(text).arg(error));
            }
            // Page 2 comes last: it may be done
            if (page == 2) {
                //: %1 = reason
                const Text text = OSC_TR("OpenSpoolWrite", "The data is written and the tag is read-only from now on, "
                                                           "but its lock could not be confirmed: %1 Write the same "
                                                           "data with the permanent lock again to finish it. If it is "
                                                           "then refused as locked, the lock is complete.");
                return fail("lock_incomplete", Text(text).arg(error));
            }
            // ntaglock past page 3: read-only already
            if (page != 3)
                return failLock(error);
        }
        // No page named: any step may be done
        if (!ok && m_state == State::Lock && !notSent && (!answer || code == SP_ERR_TAG_LOST)
            && jsonValue(reply.message, SP_KEY_PAGE).kind == JsonValue::Kind::Missing) {
            //: %1 = reason
            const Text text = OSC_TR("OpenSpoolWrite", "The data is written, but the tag left while it was locked: "
                                                       "%1 It may be locked partly or completely. Write the same "
                                                       "data with the permanent lock again to finish it. If it is "
                                                       "then refused as locked, the lock is complete.");
            return fail("lock_incomplete", Text(text).arg(error));
        }
        if (!ok && !m_request.removeOnly) // maybe locked for good
            return failProtection(error, !notSent && m_state == State::Unprotect);
        if (!ok && code == SP_ERR_AUTH_FAILED)
            return failWrongPassword();
        if (!ok) {
            // Sent: the tag may be half changed
            const bool open = !answer || code == SP_ERR_TAG_LOST;
            // Locked: refused before the first write
            return failReader(open ? SP_ERR_WRITE_FAILED : code, answer, !notSent && code != SP_ERR_LOCKED);
        }
        m_names->clearUid(m_tag.uid);
        m_protection = m_state == State::Lock ? TagProtection::Lock : TagProtection::None;
        log(m_state == State::Lock ? OSC_TR("OpenSpoolWrite", "Tag locked permanently.")
                                   : OSC_TR("OpenSpoolWrite", "Password protection removed from the tag."));
        break;
    default:
        return {}; // no command is out
    }
    m_state = State::Idle;
    FlowNext end = next(Kind::Finished);
    end.message = m_last;
    return end;
}

FlowNext WriteFlow::onSelected(const Reply &reply)
{
    m_identity = tagid::fromReply(tagid::selectReply(reply));
    const tagid::Identity &id = m_identity;
    if (!gate::isCheckedTag(m_checked, id.uid))
        return fail(SP_ERR_TAG_MISMATCH, gate::tagChanged());
    if (id.sak == "00") {
        // Type 2: NTAG flow
        JsonObject read{{SP_KEY_CMD, jsonString(SP_CMD_NTAG_READ)}, {SP_KEY_UID, jsonString(id.uid)}};
        if (!m_verified.empty()) // may be needed for reading
            jsonInsert(&read, SP_KEY_PWD, jsonString(toHex(m_verified.substr(0, 4))));
        return send(State::Inspect,
                    m_request.removeOnly ? OSC_STEP("OpenSpoolWrite", "Remove tag password")
                                         : OSC_STEP("OpenSpoolWrite", "Write OpenSpool tag"),
                    std::move(read));
    }
    const int blocks = id.classicBlocks();
    if (blocks == 64 || blocks == 256) {
        if (id.uidBytes() == 7 && !m_request.removeOnly)
            log(OSC_TR("OpenSpoolWrite", "Note: this tag has a 7-byte UID. OpenSpool's firmware reads such MIFARE "
                                         "Classic tags only if it is built with ESPHome 2026.10.0 or newer."));
        // Key B is PWD plus PACK
        m_toFetch = m_names->namesForTag(id.uid, m_request.passwordName);
        return fetchKeys();
    }
    return fail(SP_ERR_WRONG_TAG,
                blocks == 20 ? OSC_TR("OpenSpoolWrite", "OpenSpool needs a MIFARE Classic tag with 1K or 4K.")
                             : OSC_TR("OpenSpoolWrite", "OpenSpool needs an NTAG21x or a MIFARE Classic 1K/4K tag."));
}

FlowNext WriteFlow::fetchKeys()
{
    return m_toFetch.empty() ? runMfc() : fetch(State::FetchKeys, m_toFetch.front());
}

FlowNext WriteFlow::runMfc()
{
    const std::string &name = m_request.passwordName;
    m_job = mfcndef::Request();
    m_job.uid = m_identity.uid;
    m_job.tagBlocks = m_identity.classicBlocks();
    for (const auto &key : m_keys)
        m_job.keyBCandidates.push_back(key.second);
    if (m_request.removeOnly) {
        m_job.kind = mfcndef::Kind::Protect;
    } else {
        m_job.kind = mfcndef::Kind::Write;
        m_job.message = m_message;
        switch (m_request.protection) {
        case TagProtection::Keep:
            m_job.keepProtection = true;
            break;
        case TagProtection::None:
            break;
        case TagProtection::Password:
            m_job.protection = mfc::Protection::Password;
            m_job.newKeyB = m_keys[name];
            if (!notePassword(m_job.uid))
                return failNote();
            break;
        case TagProtection::Lock:
            m_job.protection = mfc::Protection::Lock;
            break;
        }
    }
    m_state = State::Mfc;
    FlowNext out = next(Kind::Run);
    out.logStarted = {gate::keepTagHint()};
    m_last = out.logStarted.back();
    return out;
}

FlowNext WriteFlow::fetched(const Bytes &pwd, const Bytes &pack)
{
    switch (m_state) {
    case State::FetchKeys:
        m_keys[m_toFetch.front()] = pwd + pack;
        m_toFetch.erase(m_toFetch.begin());
        return fetchKeys();
    case State::FetchCurrent: {
        const std::string name = m_toFetch.front();
        m_toFetch.erase(m_toFetch.begin());
        // Refused before, or another one fitted
        const bool skip = m_verified.empty()
                              ? std::find(m_refused.begin(), m_refused.end(), pwd + pack) != m_refused.end()
                              : !m_toFetch.empty() && pwd + pack != m_verified;
        if (skip && m_toFetch.empty())
            return failWrongPassword();
        if (skip)
            return fetch(State::FetchCurrent, m_toFetch.front());
        m_tagPwd = pwd;
        return afterTagPassword();
    }
    case State::FetchNew: {
        JsonObject cmd{{SP_KEY_CMD, jsonString(SP_CMD_NTAG_PROTECT)},
                       {SP_KEY_UID, jsonString(m_tag.uid)},
                       {SP_KEY_NEWPWD, jsonString(toHex(pwd))},
                       {SP_KEY_PACK, jsonString(toHex(pack))},
                       {SP_KEY_AUTH0, jsonNumber(ntag::ProtectFromPage)}};
        if (!m_tagPwd.empty())
            jsonInsert(&cmd, SP_KEY_PWD, jsonString(toHex(m_tagPwd)));
        return send(State::Protect, OSC_STEP("OpenSpoolWrite", "Protect tag with password"), std::move(cmd));
    }
    default:
        return {}; // nothing asked for
    }
}

FlowNext WriteFlow::notFetched(const Text &error)
{
    if (m_state == State::FetchNew)
        return failProtection(error, false); // the tag is fine
    return m_state == State::FetchKeys || m_state == State::FetchCurrent ? fail("password", error) : FlowNext();
}

FlowNext WriteFlow::notStarted(const Text &error)
{
    return m_state == State::Mfc ? fail(SP_ERR_BUSY, error) : FlowNext();
}

FlowNext WriteFlow::ended(const mfcndef::Outcome &outcome)
{
    if (m_state != State::Mfc)
        return {};
    if (!outcome.ok) {
        // A reset cannot undo locked sectors
        if (outcome.lockIncomplete)
            return fail("lock_incomplete", outcome.error);
        if (outcome.notLocked)
            return failProtection(outcome.error, false);
        // Once a write was sent: write_failed
        const std::string &code = outcome.code;
        // A reset may lift the last two
        const bool resetHint = code == SP_ERR_WRITE_FAILED || code == "not_possible" || code == "password_needed";
        return outcome.silent ? failReader(code, false, resetHint) : fail(code, outcome.error, resetHint);
    }
    // Directory kept: a hidden linked password stays
    const bool untried = !outcome.keptMad.empty() && m_names->namesForTag(m_identity.uid).empty();
    const Text kept = OSC_TR("OpenSpoolWrite", "Password removed. The directory of the tag could not be changed and "
                                               "keeps its key.");
    const std::string &uid = m_identity.uid;
    m_protection = mfc::tagProtection(outcome.protection);
    if (m_request.removeOnly) {
        if (!untried)
            m_names->clearUid(uid);
        log(outcome.keptMad.empty() ? OSC_TR("OpenSpoolWrite", "Password protection removed from the tag.") : kept);
    } else {
        log(OSC_TR("OpenSpoolWrite", "OpenSpool data written.").as(Text::Meaning::Written));
        switch (m_request.protection) {
        case TagProtection::Keep:
            break;
        case TagProtection::None:
            if (!untried)
                m_names->clearUid(uid);
            if (m_removes && !outcome.keptMad.empty())
                log(kept);
            break;
        case TagProtection::Lock:
            m_names->clearUid(uid);
            log(outcome.keptMad.empty()
                    ? OSC_TR("OpenSpoolWrite", "Tag locked permanently.")
                    : OSC_TR("OpenSpoolWrite", "Data sectors locked permanently. The directory (MAD) is not locked: "
                                               "its key B is not known."));
            break;
        case TagProtection::Password:
            protectedWith(uid);
            break;
        }
    }
    m_state = State::Idle;
    FlowNext end = next(Kind::Finished);
    end.message = m_last;
    return end;
}

FlowNext WriteFlow::onInspected(const ntag::TagInfo &tag)
{
    m_tag = tag;
    if (!gate::isCheckedTag(m_checked, upperAscii(tag.uid)))
        return fail(SP_ERR_TAG_MISMATCH, gate::tagChanged());
    if (m_request.removeOnly)
        return tag.isPasswordProtected() ? withTagPassword() : fail("not_protected", writecheck::noPassword());
    m_resumesLock = m_request.protection == TagProtection::Lock && ntag::lockStopped(tag, m_message);
    if (m_resumesLock)
        return withTagPassword();
    const ntag::WritePlan plan = ntag::planWrite(tag, m_message);
    if (!plan.error.isEmpty())
        return fail("not_possible", plan.error); // a reset helps with none
    return withTagPassword();
}

FlowNext WriteFlow::withTagPassword()
{
    if (!m_tag.isPasswordProtected())
        return afterTagPassword();
    // Left by a stopped reset
    if (m_verified == tagkeys::factoryPassword()) {
        m_tagPwd = m_verified.substr(0, 4);
        return afterTagPassword();
    }
    m_toFetch = m_names->namesForTag(m_tag.uid, m_request.passwordName);
    if (m_toFetch.empty())
        return failNoPassword();
    // One more try, the chosen one first
    if (m_verified.empty()) {
        const auto chosen = std::find(m_toFetch.begin(), m_toFetch.end(), m_request.passwordName);
        if (chosen != m_toFetch.end())
            std::rotate(m_toFetch.begin(), chosen, chosen + 1);
    }
    return fetch(State::FetchCurrent, m_toFetch.front());
}

// Known even if this write stops half way
bool WriteFlow::notePassword(const std::string &uid)
{
    return m_request.protection != TagProtection::Password || !m_names->contains(m_request.passwordName)
        || m_names->addPendingForUid(uid, m_request.passwordName);
}

FlowNext WriteFlow::failNoPassword()
{
    return fail("password_needed",
                OSC_TR("OpenSpoolWrite", "The tag is password-protected. Choose its password and try again."));
}

FlowNext WriteFlow::failWrongPassword()
{
    return fail("password_needed", OSC_TR("OpenSpoolWrite", "The password does not fit this tag; nothing written."));
}

FlowNext WriteFlow::failNote()
{
    return fail("save_failed", OSC_TR("OpenSpoolWrite", "It could not be saved which password the tag gets; nothing "
                                                        "written."));
}

// Unprotect, or write the data
FlowNext WriteFlow::afterTagPassword()
{
    if (m_request.removeOnly)
        return send(State::Unprotect, OSC_STEP("OpenSpoolWrite", "Remove tag password"),
                    {{SP_KEY_CMD, jsonString(SP_CMD_NTAG_UNPROTECT)},
                     {SP_KEY_UID, jsonString(m_tag.uid)},
                     {SP_KEY_PWD, jsonString(toHex(m_tagPwd))}});
    if (m_resumesLock)
        return sendProtectionStep();
    if (!notePassword(m_tag.uid))
        return failNote();
    const ntag::WritePlan plan = ntag::planWrite(m_tag, m_message);
    JsonObject cmd{{SP_KEY_CMD, jsonString(SP_CMD_NTAG_WRITE)},
                   {SP_KEY_UID, jsonString(m_tag.uid)},
                   {SP_KEY_PAGE, jsonNumber(plan.startPage)},
                   {SP_KEY_DATA, jsonString(toHex(plan.bytes))}};
    if (!m_tagPwd.empty())
        jsonInsert(&cmd, SP_KEY_PWD, jsonString(toHex(m_tagPwd)));
    FlowNext out = send(State::Write, OSC_STEP("OpenSpoolWrite", "Write OpenSpool tag"), std::move(cmd));
    out.logStarted = {gate::keepTagHint(false)};
    m_last = out.logStarted.back();
    return out;
}

FlowNext WriteFlow::sendProtectionStep()
{
    const bool isProtected = m_tag.isPasswordProtected();
    JsonObject cmd{{SP_KEY_UID, jsonString(m_tag.uid)}};
    if (!m_tagPwd.empty())
        jsonInsert(&cmd, SP_KEY_PWD, jsonString(toHex(m_tagPwd)));
    if (m_request.protection == TagProtection::Password)
        return fetch(State::FetchNew, m_request.passwordName);
    if (m_request.protection == TagProtection::Lock) {
        jsonInsert(&cmd, SP_KEY_CMD, jsonString(SP_CMD_NTAG_LOCK));
        return send(State::Lock, OSC_STEP("OpenSpoolWrite", "Lock tag permanently"), std::move(cmd));
    }
    if (m_request.protection == TagProtection::None && isProtected) {
        jsonInsert(&cmd, SP_KEY_CMD, jsonString(SP_CMD_NTAG_UNPROTECT));
        return send(State::Unprotect, OSC_STEP("OpenSpoolWrite", "Remove tag password"), std::move(cmd));
    }
    m_protection = isProtected ? TagProtection::Password : TagProtection::None;
    m_state = State::Idle;
    FlowNext end = next(Kind::Finished);
    end.message = m_last;
    return end;
}

void WriteFlow::protectedWith(const std::string &uid)
{
    const std::string &name = m_request.passwordName;
    if (m_names->contains(name)) {
        m_names->setForUid(uid, name);
        log(OSC_TR("OpenSpoolWrite", "Tag protected with password \"%1\" (saved).").arg(name));
    } else {
        m_names->clearUid(uid);
        log(OSC_TR("OpenSpoolWrite", "Tag protected with password \"%1\". It is not saved: write down all 12 digits.")
                .arg(name));
    }
}

FlowNext WriteFlow::failLock(const Text &reason)
{
    //: %1 = reason
    const Text text = OSC_TR("OpenSpoolWrite", "The data is written, but locking stopped half way: %1 The tag is "
                                               "read-only from now on, but its lock is not complete. Write the same "
                                               "data with the permanent lock again to finish it.");
    return fail("lock_incomplete", Text(text).arg(reason));
}

FlowNext WriteFlow::failProtection(const Text &reason, bool resetHint)
{
    if (m_resumesLock) // half locked from before
        return failLock(reason);
    //: %1 = reason
    const Text text = OSC_TR("OpenSpoolWrite", "The data is written, but the protection could not be changed: %1");
    return fail("protect_failed", Text(text).arg(reason), resetHint);
}

FlowNext WriteFlow::failReader(const std::string &code, bool answer, bool resetHint)
{
    FlowNext end = fail(code, {}, resetHint); // the sender logged it
    if (!answer)
        end.message = noAnswerText();
    return end;
}

FlowNext WriteFlow::fail(const std::string &code, const Text &text, bool resetHint)
{
    if (!text.isEmpty())
        log(text);
    m_state = State::Idle;
    FlowNext end = next(Kind::Failed);
    // The reset tries only its saved passwords
    const std::vector<std::string> names = m_names->namesForTag(m_checked.uid);
    const std::string &given = m_request.passwordName;
    const bool saved = given.empty() ? !names.empty() : std::find(names.begin(), names.end(), given) != names.end();
    const bool canReset = m_resetHelps && (saved || !m_resetNeedsName);
    end.hint = resetHint && canReset ? FlowNext::Hint::Reset : FlowNext::Hint::None;
    end.code = code.empty() ? code::Failed : code;
    end.readerError = text.isEmpty() && !m_readerError.empty();
    end.message = end.readerError ? Text("", "%1").arg(m_readerError) : text;
    return end;
}

} // namespace osc::openspool

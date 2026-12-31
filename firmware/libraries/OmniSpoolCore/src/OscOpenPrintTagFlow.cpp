#include "OscOpenPrintTagFlow.h"
#include "OscFeatures.h"

#include "OscGate.h"
#include "OscProtocol.h"
#include "OscSplitter.h"
#include "OscType5.h"
#include "OscWriteCheck.h"

#include <algorithm>
#include <utility>

namespace osc::opt {

using Kind = FlowNext::Kind;
using type5::nxpRequest;

namespace {

// At most 100 bytes, whole characters
std::string shortened(std::string text)
{
    std::size_t end = 100;
    if (text.size() <= end)
        return text;
    while (end > 0 && (text[end] & 0xC0) == 0x80)
        --end;
    return text.substr(0, end) + "...";
}

// Names the records in front of the data
Text withOthers(const Plan &plan, const Text &others, const Text &question)
{
    if (!plan.others)
        return question;
    const std::string uri = shortened(plan.othersUri);
    return Text("", "%1\n\n%2").arg(uri.empty() ? others : Text("", "%1\n%2").arg(others).arg(uri)).arg(question);
}

// Factory passwords: SL2S2602 9.2.3
Bytes factoryReadWrite()
{
    return Bytes(4, '\0');
}

Bytes factoryPrivacy()
{
    return Bytes(4, '\x0F');
}

std::uint8_t codeOf(const Bytes &request)
{
    return request.empty() ? 0 : static_cast<std::uint8_t>(request[0]);
}

Text stoppedHalfWay(const Text &reason)
{
    return OSC_TR("OpenPrintTagWrite", "Preparing the tag stopped half way; run it again. %1").arg(reason);
}

Text notProtected(const Text &reason)
{
    return OSC_TR("OpenPrintTagWrite", "The data is written, the protection is not: %1 Write the tag again.")
        .arg(reason);
}

bool isReadWrite(std::uint8_t id)
{
    return id == type5::ReadPassword || id == type5::WritePasswordId;
}

template <typename T>
bool contains(const std::vector<T> &list, const T &value)
{
    return std::find(list.begin(), list.end(), value) != list.end();
}

template <typename T>
void addOnce(std::vector<T> *list, const T &value)
{
    if (!contains(*list, value))
        list->push_back(value);
}

// Request code and parameter bytes
Bytes request(std::uint8_t code, const Bytes &parameters = {})
{
    return Bytes(1, static_cast<char>(code)) + parameters;
}

Bytes byte(int value)
{
    return Bytes(1, static_cast<char>(value));
}

} // namespace

bool WriteFlow::start(Request request, std::string passwordName, Text *error)
{
    *this = WriteFlow(m_spec, m_names);
    m_request = std::move(request);
    m_passwordName = std::move(passwordName);
    const std::vector<Text> errors = inputErrors(*m_spec, m_request);
    if (!errors.empty()) {
        *error = joined(errors);
        return false;
    }
    if (!m_request.unprotectOnly && m_request.protection == TagProtection::Password && m_passwordName.empty()) {
        *error = OSC_TR("OpenPrintTagWrite", "Choose or create a password first.");
        return false;
    }
    m_state = State::Checking;
    return true;
}

std::vector<Text> WriteFlow::check(const taganalysis::Report &report)
{
    if (m_state != State::Checking && m_state != State::Checked)
        return {}; // not started
    m_state = State::Checking;
    m_plan = plan(*m_spec, report, m_request);
    if (m_plan.blockers.empty()) {
        m_report = report;
        m_state = State::Checked;
    }
    m_hasNoPassword = m_request.unprotectOnly && m_plan.blockers.size() == 1
                      && m_plan.blockers.front().meaning() == Text::Meaning::NotProtected;
    return m_plan.blockers;
}

FlowNext WriteFlow::refused(const std::string &code, const Text &message)
{
    m_state = State::Idle;
    FlowNext end;
    end.code = code;
    end.message = message;
    if (code == gate::Refused && m_hasNoPassword) {
        end.code = "not_protected";
        end.message = writecheck::noPassword();
    }
    return end;
}

FlowNext WriteFlow::cleared()
{
    if (m_state != State::Checked)
        return {};
    m_uid = m_report.identity.uid;
    m_result.identity = m_report.identity;
    m_result.main = m_plan.main;
    m_result.aux = m_plan.aux;
    m_result.warnings = m_plan.warnings;
    // Nobody confirms a write that cannot start
    const Plan &p = m_plan;
    m_oldNames = m_names->namesForTag(m_uid);
    // Left by a write or reset that stopped
    m_restores = m_request.erase && !p.unprotect && !m_oldNames.empty()
                 && type5::isSlix2(tagid::cleanUid(m_uid)) && !m_report.type5.nxp.protectionLocked();
    m_toFetch = m_names->namesForTag(m_uid, m_passwordName);
    if (p.wasProtected && (p.needsPassword || p.unprotect || p.protect || p.lock) && m_toFetch.empty())
        return fail("password_needed", OSC_TR("OpenPrintTagWrite", "The tag is password-protected. Choose its "
                                                                   "password and try again."));
    Question first;
    if (p.overwrite) {
        first = writecheck::overwrites("openprinttag-overwrite", m_report.content, m_report.contentDetail);
#if OSC_FEATURE_PC_EXTRAS // displays always clear
        if (p.keepsMain)
            first.text = OSC_TR("OpenPrintTagWrite", "The tag is set up anew. Its OpenPrintTag data stays, all other "
                                                     "data on it is lost.");
#endif
    } else if (p.replace) {
        const Text text = OSC_TR("OpenPrintTagWrite", "Writing replaces all OpenPrintTag data on the tag. What the new "
                                                      "data does not contain is lost.");
        first = {"openprinttag-replace", Question::Kind::Warning, OSC_TR("OsdMode", "Replace data"),
                 withOthers(p, OSC_TR("OsdMode", "In front of the OpenPrintTag data the tag holds other data; it "
                                                 "stays."), text),
                 OSC_TR("OsdMode", "Replace"), {}};
    }
    if (p.unprotect && !m_request.unprotectOnly && !m_request.erase) {
        const Question removes = writecheck::removesPassword({});
        if (first.id.empty())
            first = removes;
        else
            first.text = Text("", "%1\n\n%2").arg(removes.text).arg(first.text);
    }
    return first.id.empty() ? askLock() : ask(State::AskFirst, std::move(first));
}

FlowNext WriteFlow::askLock()
{
    if (!m_plan.lock)
        return fetchPasswords();
    const Text text = OSC_TR("OpenPrintTagWrite", "After writing, the material data can never be changed again. Only "
                                                  "usage data such as the used weight stays writable. Continue?");
    return ask(State::AskLock,
               {"lock-permanent", Question::Kind::Warning, OSC_TR("OpenPrintTagWrite", "Lock tag permanently"),
                withOthers(m_plan, OSC_TR("OsdMode", "In front of the OpenPrintTag data the tag holds other data; it "
                                                     "stays and is locked too."), text),
                OSC_TR("OsdMode", "Write and lock"),
                OSC_TR("OsdMode", "I know that this data can never be changed again.")});
}

FlowNext WriteFlow::answered(bool yes)
{
    if (m_state != State::AskFirst && m_state != State::AskLock)
        return {};
    if (!yes)
        return fail(code::Declined, cancelledText());
    return m_state == State::AskFirst ? askLock() : fetchPasswords();
}

// Linked, pending, chosen, factory: as for MIFARE Classic
FlowNext WriteFlow::fetchPasswords()
{
    const Plan &p = m_plan;
    const bool setsNew = (p.protect || p.lock) && !m_passwordName.empty();
    if (!p.unprotect && !p.protect && !setsNew && !m_restores && !(p.wasProtected && p.needsPassword))
        return buildSteps();
    return fetchNext();
}

FlowNext WriteFlow::fetchNext()
{
    if (!m_toFetch.empty()) {
        m_state = State::Fetch;
        FlowNext out = next(Kind::Fetch);
        out.password = m_toFetch.front();
        return out;
    }
    const auto ordered = [this](const Bytes &factory) {
        std::vector<Bytes> all;
        if (!m_plan.wasProtected)
            all.push_back(factory);
        for (const Bytes &k : m_fetched)
            addOnce(&all, k);
        addOnce(&all, factory);
        return all;
    };
    m_readWriteKnown = ordered(factoryReadWrite());
    m_privacyKnown = ordered(factoryPrivacy());
    if (!m_plan.protect && !m_plan.lock)
        m_new.clear();
    // Known even if this write stops half way
    if (!m_new.empty() && m_names->contains(m_passwordName) && !m_names->addPendingForUid(m_uid, m_passwordName))
        return fail("save_failed", OSC_TR("OpenPrintTagWrite", "It could not be saved which password the tag gets; "
                                                               "nothing written."));
    return buildSteps();
}

FlowNext WriteFlow::fetched(const Bytes &pwd, const Bytes &)
{
    if (m_state != State::Fetch)
        return {};
    if (m_toFetch.front() == m_passwordName)
        m_new = pwd;
    m_fetched.push_back(pwd);
    m_toFetch.erase(m_toFetch.begin());
    return fetchNext();
}

FlowNext WriteFlow::notFetched(const Text &error)
{
    if (m_state == State::Fetch && m_restores) { // others may fit
        m_toFetch.erase(m_toFetch.begin());
        return fetchNext();
    }
    return m_state == State::Fetch ? fail("password", error) : FlowNext();
}

void WriteFlow::wipePasswords()
{
    m_state = State::Idle;
    for (std::vector<Bytes> *list : {&m_fetched, &m_readWriteKnown, &m_privacyKnown}) {
        for (Bytes &password : *list)
            wipe(&password);
        list->clear();
    }
    forgetAll();
    wipe(&m_new);
    for (Step &step : m_steps) {
        wipe(&step.data);
        wipe(&step.password);
    }
    m_steps.clear();
}

void WriteFlow::forget(std::uint8_t id)
{
    wipe(&m_given[id]);
    m_given.erase(id);
}

void WriteFlow::forgetAll()
{
    for (auto &given : m_given)
        wipe(&given.second);
    m_given.clear();
}

void WriteFlow::addStep(const Text &text, Bytes data, Stage stage)
{
    Step s;
    s.text = text;
    s.data = std::move(data);
    s.stage = stage;
    m_steps.push_back(std::move(s));
}

void WriteFlow::addFieldOff(std::size_t at)
{
    Step off;
    off.text = OSC_TR("OpenPrintTagWrite", "Switch the RF field off");
    off.stage = Stage::Optional;
    off.fieldOff = true;
    m_steps.insert(m_steps.begin() + static_cast<std::ptrdiff_t>(at), std::move(off));
}

void WriteFlow::addAuth(std::uint8_t id, const Bytes &password, Stage stage)
{
    addStep(OSC_TR("OpenPrintTagWrite", "Get a random number"), nxpRequest(type5::GetRandomNumber, {}), stage);
    addStep(OSC_TR("OpenPrintTagWrite", "Send the password"), {}, stage);
    m_steps.back().passwordId = id;
    m_steps.back().password = password;
}

void WriteFlow::addKnownAuth(std::uint8_t id, Stage stage)
{
    addAuth(id, {}, stage);
    m_steps.back().knownPassword = true;
}

const std::vector<Bytes> &WriteFlow::candidates(std::uint8_t id) const
{
    return isReadWrite(id) ? m_readWriteKnown : m_privacyKnown;
}

void WriteFlow::addWritePassword(std::uint8_t id, const Bytes &password, Stage stage)
{
    addStep(OSC_TR("OpenPrintTagWrite", "Write a new password"),
            nxpRequest(type5::WritePassword, byte(id) + password), stage);
}

// Consecutive blocks, one request each
void WriteFlow::addVerify()
{
    std::vector<int> blocks = m_plan.blocks;
    std::sort(blocks.begin(), blocks.end());
    const type5::Memory &memory = m_report.type5;
    for (std::size_t i = 0; i < blocks.size();) {
        std::size_t k = i;
        while (memory.multiple && k + 1 < blocks.size() && blocks[k + 1] == blocks[k] + 1
               && static_cast<int>(k + 2 - i) * memory.blockSize <= type5::MaxReadBytes)
            ++k;
        const int count = static_cast<int>(k - i) + 1;
        addStep(OSC_TR("OpenPrintTagWrite", "Read back"), type5::readRequest(blocks[i], count, k > i, false),
                Stage::Data);
        m_steps.back().verifyFirst = blocks[i];
        m_steps.back().verifyCount = count;
        i = k + 1;
    }
}

FlowNext WriteFlow::buildSteps()
{
    using namespace type5;
    const Plan &p = m_plan;
    const NxpInfo &nxp = m_report.type5.nxp;
    if (p.unprotect) {
        addKnownAuth(ReadPassword, Stage::Prepare);
        addKnownAuth(WritePasswordId, Stage::Prepare);
        addStep(OSC_TR("OpenPrintTagWrite", "Remove the page protection"),
                nxpRequest(ProtectPage, byte(nxp.pointer) + '\0'), Stage::Prepare);
        addWritePassword(ReadPassword, factoryReadWrite(), Stage::Prepare);
        addWritePassword(WritePasswordId, factoryReadWrite(), Stage::Prepare);
    } else if (p.wasProtected && (p.needsPassword || p.protect)) {
        // Writing needs only the write password: Table 30
        if (p.protect || nxp.readProtectedL() || nxp.readProtectedH())
            addKnownAuth(ReadPassword, Stage::Prepare);
        addKnownAuth(WritePasswordId, Stage::Prepare);
    }
    // AFI and DSFID 0 before locking them
    if (p.initialize || p.lock) {
        // AFI and DSFID 0: technical details 3.3
        const auto isSet = [](const Bytes &value) { return value.size() == 1 && value[0] != 0; };
        if (isSet(m_report.identity.system.afi))
            addStep(OSC_TR("OpenPrintTagWrite", "Set AFI to 0"), request(WriteAfi, byte(0)), Stage::Optional);
        if (isSet(m_report.identity.dsfid))
            addStep(OSC_TR("OpenPrintTagWrite", "Set DSFID to 0"), request(WriteDsfid, byte(0)),
                    Stage::Optional);
    }
    const std::size_t size = static_cast<std::size_t>(m_report.type5.blockSize);
    const auto addWrite = [this](int block, const Bytes &data) {
        addStep(OSC_TR("OpenPrintTagWrite", "Write block %1").arg(block),
                request(WriteSingle, byte(block) + data), Stage::Data);
    };
    if (p.invalidateCc)
        addWrite(0, Bytes(size, '\0'));
    for (const int block : p.blocks)
        addWrite(block, p.image.substr(static_cast<std::size_t>(block) * size, size));
    addVerify();
    const bool hasNew = !m_new.empty();
    if (p.protect) {
        if (!p.wasProtected) {
            addKnownAuth(ReadPassword, Stage::Protect);
            addKnownAuth(WritePasswordId, Stage::Protect);
        }
        // Always: the tag may hold another one
        if (hasNew) {
            addWritePassword(ReadPassword, m_new, Stage::Protect);
            addWritePassword(WritePasswordId, m_new, Stage::Protect);
            addAuth(ReadPassword, m_new, Stage::Protect);
            addAuth(WritePasswordId, m_new, Stage::Protect);
        }
        // A locked page protection refuses even the same
        if (nxp.pointer != p.auxBlock || nxp.conditions != 0x02)
            addStep(OSC_TR("OpenPrintTagWrite", "Protect blocks 0 to %1 against writing").arg(p.auxBlock - 1),
                    nxpRequest(ProtectPage, byte(p.auxBlock) + '\x02'), Stage::Protect);
        addStep(OSC_TR("OpenPrintTagWrite", "Check the page protection"), nxpRequest(NxpSystemInformation, {}),
                Stage::Protect);
        m_steps.back().checkPages = true;
    }
    if (p.lock) {
        for (const int block : p.lockBlocks)
            addStep(OSC_TR("OpenPrintTagWrite", "Lock block %1").arg(block), request(LockBlock, byte(block)),
                    Stage::Protect);
        if (!nxp.afiLocked())
            addStep(OSC_TR("OpenPrintTagWrite", "Lock AFI"), request(LockAfi), Stage::Optional);
        if (!nxp.dsfidLocked())
            addStep(OSC_TR("OpenPrintTagWrite", "Lock DSFID"), request(LockDsfid), Stage::Optional);
        if (!nxp.easLocked()) {
            addStep(OSC_TR("OpenPrintTagWrite", "Switch EAS off"), nxpRequest(ResetEas, {}), Stage::Optional);
            addStep(OSC_TR("OpenPrintTagWrite", "Lock EAS"), nxpRequest(LockEas, {}), Stage::Optional);
        }
    }
    // Privacy and destroy last: wrong ones mute
    // Always: a stopped run may have left any
    if (m_restores) {
        for (const std::uint8_t id : {ReadPassword, WritePasswordId}) {
            addKnownAuth(id, Stage::Last);
            addWritePassword(id, factoryReadWrite(), Stage::Last);
        }
    }
    if (p.unprotect || m_restores || ((p.protect || p.lock) && hasNew)) {
        for (const std::uint8_t id : {PrivacyPassword, DestroyPassword}) {
            addKnownAuth(id, Stage::Last);
            addWritePassword(id, hasNew ? m_new : factoryPrivacy(), Stage::Last);
        }
    }
    if (p.lock && !hasNew)
        m_result.warnings.push_back(OSC_TR("OpenPrintTagWrite", "The privacy and destroy passwords stay as they "
                                                                "are; choose a password to change them."));
    m_state = State::Steps;
    if (m_steps.empty()) {
        return succeed(); // the tag holds this data already
    }
    log(OSC_TR("OpenPrintTagWrite", "Keep the tag on the reader until writing is done."));
    return nextStep();
}

Text WriteFlow::stageText(const Step &step) const
{
#if OSC_FEATURE_STEP_TEXTS
    if (step.passwordId || step.stage == Stage::Prepare)
        return OSC_TR("OpenPrintTagWrite", "Checking the password");
    if (step.stage == Stage::Protect || step.stage == Stage::Last)
        return m_plan.lock ? OSC_TR("OpenPrintTagWrite", "Locking the tag")
                           : OSC_TR("OpenPrintTagWrite", "Changing the protection");
    if (step.verifyCount > 0)
        return OSC_TR("OpenPrintTagWrite", "Checking the data");
    return m_request.erase ? OSC_TR("OpenPrintTagWrite", "Erasing the data") : OSC_TR("OpenPrintTagWrite", "Writing the data");
#else
    (void)step;
    return {};
#endif
}

FlowNext WriteFlow::nextStep()
{
    while (m_step < m_steps.size()) {
        Step &s = m_steps[m_step++];
        if (m_skipLast && s.stage == Stage::Last)
            continue;
        FlowNext out = next(Kind::Send);
        out.description = stageText(s);
        out.done = int(m_step) - 1;
        out.total = int(m_steps.size());
        out.quiet = tagErrors(); // failStep() names them
        if (s.fieldOff) {
            out.command = {{SP_KEY_CMD, jsonString(SP_CMD_FIELD)}, {SP_KEY_ON, jsonBool(false)}};
            return out;
        }
        if (s.passwordId) {
            // XOR with the random number twice: 9.5.3.2
            Bytes x = s.knownPassword ? candidates(s.passwordId)[m_try[s.passwordId]] : s.password;
            for (std::size_t i = 0; i < x.size() && m_random.size() == 2; ++i)
                x[i] = static_cast<char>(x[i] ^ m_random[i % 2]);
            s.data = nxpRequest(type5::SetPassword, byte(s.passwordId) + x);
        }
        out.command = type5::request(m_uid, s.data, s.checkLock >= 0);
        // A lost tag forgot them: loginAgain()
        if (!m_given.empty() || s.lost)
            jsonInsert(&out.command, SP_KEY_TIMEOUT, jsonNumber(s.lost ? type5::SlipMs : Splitter::TagWaitMs));
        return out;
    }
    return succeed();
}

FlowNext WriteFlow::reply(const Reply &reply)
{
    return handle(reply, {});
}

FlowNext WriteFlow::noAnswer()
{
    return handle(Reply(), code::NoAnswer);
}

FlowNext WriteFlow::notSent()
{
    if (m_state != State::Steps)
        return {};
    if (m_written) // the tag is changed already
        return handle(Reply(), SP_ERR_BUSY);
    FlowNext end = fail(SP_ERR_BUSY, {}); // the sender told why
    end.message = m_endText;
    return end;
}

FlowNext WriteFlow::handle(const Reply &reply, const std::string &failure)
{
    if (m_state != State::Steps)
        return {}; // no command is out
    const Step s = m_steps[m_step - 1];
    if (s.fieldOff) {
        forgetAll();
        m_isMute = false;
        return nextStep();
    }
    const std::uint8_t code = codeOf(s.data);
    const Bytes data = looseHex(stringAt(reply.message, SP_KEY_DATA));
    if (failure.empty() && (loginAgain(s, reply) || askWhatHappened(s, reply.code())))
        return nextStep();
    const bool isMute = s.passwordId && (reply.code() == SP_ERR_TAG_LOST || reply.code() == SP_ERR_TAG_ERROR);
    if (failure.empty() && s.lost && (isMute || notSentToTag(reply.code()))) { // the tag is still gone
        m_isMute = isMute;
        // No further logins of the repetition
        const auto from = m_steps.begin() + static_cast<std::ptrdiff_t>(m_step);
        m_steps.erase(from, std::find_if(from, m_steps.end(), [](const Step &step) { return !step.lost; }));
        if (isMute)
            addFieldOff(m_step);
        return failStep(m_lostStep, m_lost, m_lost.code());
    }
    if (!failure.empty() || !reply.isOk() || (code == type5::GetRandomNumber && data.size() != 2))
        return failStep(s, reply, failure.empty() ? reply.code() : failure);
    if (code == type5::GetRandomNumber)
        m_random = data;
    if (s.passwordId)
        m_given[s.passwordId] = s.knownPassword ? candidates(s.passwordId)[m_try[s.passwordId]] : s.password;
    if (code == type5::WritePassword) // now the new one
        forget(static_cast<std::uint8_t>(s.data[2]));
    m_written = m_written || type5::changesTag(code);
    if (code == type5::WriteSingle)
        ++m_result.blocksWritten;
    if (code == type5::LockBlock)
        ++m_locked;
    if (s.checkLock >= 0) {
        const std::vector<type5::Block> blocks = type5::parseBlocks(data, 1, m_report.type5.blockSize, true);
        if (blocks.size() == 1 && blocks[0].locked == 1) {
            ++m_locked;
        } else if (!lockAgain(s)) {
            Reply failed;
            failed.message = {{SP_KEY_CODE, jsonString(SP_ERR_WRITE_FAILED)}};
            return failStep(s, failed, SP_ERR_WRITE_FAILED);
        }
    }
    if (s.verifyFirst >= 0) {
        const std::size_t size = static_cast<std::size_t>(m_report.type5.blockSize);
        if (data != m_plan.image.substr(static_cast<std::size_t>(s.verifyFirst) * size,
                                        static_cast<std::size_t>(s.verifyCount) * size)) {
            //: %1 = first block
            const Text text = OSC_TR("OpenPrintTagWrite", "Block %1 and the following read back other data than "
                                                          "written; write the tag again.");
            //: %1 = first block
            const Text kept = OSC_TR("OpenPrintTagWrite", "Block %1 and the following are not erased.");
            return fail(SP_ERR_VERIFY_FAILED, Text(m_request.erase ? kept : text).arg(s.verifyFirst), true);
        }
    }
    if (s.checkPages) {
        const type5::NxpInfo info = type5::parseNxpInfo(data);
        if (info.pointer != m_plan.auxBlock || info.conditions != 0x02)
            return fail("protect_failed", OSC_TR("OpenPrintTagWrite", "The data is written, but the tag does not "
                                                                      "report the page protection."));
    }
    return nextStep();
}

// Answer garbled, tag still there: ask the tag
bool WriteFlow::askWhatHappened(const Step &step, const std::string &error)
{
    const std::uint8_t code = codeOf(step.data);
    if (step.verifyFirst >= 0 && error == SP_ERR_READ_FAILED && !step.again) {
        m_steps.insert(m_steps.begin() + static_cast<std::ptrdiff_t>(m_step), step);
        m_steps[m_step].again = true;
        return true;
    }
    // Once written, the tag refuses it again (measured)
    if (error != SP_ERR_WRITE_FAILED && !(step.again && error == SP_ERR_TAG_ERROR))
        return false;
    if (code == type5::WriteAfi || code == type5::WriteDsfid) {
        if (step.again)
            return false;
        m_steps.insert(m_steps.begin() + static_cast<std::ptrdiff_t>(m_step), step);
        m_steps[m_step].again = true;
        return true;
    }
    if (step.knownPassword) // without power all are forgotten
        return !m_twice.count({step.passwordId, m_try[step.passwordId]}) && tryNextPassword(step);
    const bool setAgain = code == type5::SetPassword && !step.again;
    const std::vector<Step> rest = takeRest();
    if (setAgain) {
        addStep(OSC_TR("OpenPrintTagWrite", "Get a random number"), nxpRequest(type5::GetRandomNumber, {}),
                step.stage);
        m_steps.push_back(step);
        m_steps.back().again = true;
    } else if (code == type5::WritePassword && !step.again) {
        m_steps.push_back(step);
        m_steps.back().again = true;
    } else if (code == type5::WritePassword) {
        // The new password fits only if written
        const std::uint8_t id = static_cast<std::uint8_t>(step.data[2]);
        forget(id); // which one is unknown now
        addAuth(id, step.data.substr(3), step.stage);
        m_steps.back().afterWrite = true;
    } else if (code == type5::LockBlock) {
        addStep(step.text, type5::readRequest(static_cast<std::uint8_t>(step.data[1]), 1, false, false),
                step.stage);
        m_steps.back().checkLock = static_cast<std::uint8_t>(step.data[1]);
    }
    m_steps.insert(m_steps.end(), rest.begin(), rest.end());
    m_written = m_written || code == type5::WritePassword || code == type5::LockBlock;
    return setAgain || code == type5::WritePassword || code == type5::LockBlock;
}

// LOCK BLOCK did not reach the tag
bool WriteFlow::lockAgain(const Step &check)
{
    if (++m_lockAgain > 3)
        return false;
    const std::vector<Step> rest = takeRest();
    addStep(check.text, request(type5::LockBlock, byte(check.checkLock)), check.stage);
    m_steps.insert(m_steps.end(), rest.begin(), rest.end());
    return true;
}

// Without power the tag forgot the passwords given
bool WriteFlow::loginAgain(const Step &step, const Reply &reply)
{
    const std::uint8_t code = codeOf(step.data);
    const bool same = code == type5::GetRandomNumber || code == type5::NxpSystemInformation || code == type5::ProtectPage
                      || code == type5::WriteSingle || code == type5::WriteAfi || code == type5::WriteDsfid
                      || step.verifyFirst >= 0;
    if (!same || step.lost || reply.code() != SP_ERR_TAG_LOST)
        return false;
    m_lost = reply;
    m_lostStep = step;
    m_written = m_written || type5::changesTag(code);
    const std::vector<Step> rest = takeRest();
    const std::size_t from = m_steps.size();
    addFieldOff(from);
    for (const auto &[id, password] : m_given)
        addAuth(id, password, step.stage);
    m_steps.push_back(step);
    for (std::size_t i = from; i < m_steps.size(); ++i)
        m_steps[i].lost = true;
    m_steps.insert(m_steps.end(), rest.begin(), rest.end());
    return true;
}

// Steps still to come, to be added again
std::vector<WriteFlow::Step> WriteFlow::takeRest()
{
    const auto from = m_steps.begin() + static_cast<std::ptrdiff_t>(m_step);
    std::vector<Step> rest(from, m_steps.end());
    m_steps.erase(from, m_steps.end());
    return rest;
}

// After a wrong password: field off, next candidate
bool WriteFlow::tryNextPassword(const Step &step)
{
    const std::uint8_t id = step.passwordId;
    if (!step.knownPassword)
        return false;
    // Measured: unpowered, the random number is gone
    // So every password is sent twice
    const bool same = m_twice.emplace(id, m_try[id]).second;
    if (!same && m_try[id] + 1 >= candidates(id).size())
        return false;
    if (!same)
        ++m_try[id];
    const std::vector<Step> rest = takeRest();
    addFieldOff(m_step);
    // The field reset forgets all passwords given
    for (const auto &[one, password] : m_given) {
        const std::vector<Bytes> &known = candidates(one);
        if (one == id)
            continue;
        if (m_try[one] < known.size() && known[m_try[one]] == password)
            addKnownAuth(one, step.stage); // may be tried twice
        else
            addAuth(one, password, step.stage);
    }
    addKnownAuth(id, step.stage);
    m_steps.insert(m_steps.end(), rest.begin(), rest.end());
    if (!same)
        log(OSC_TR("OpenPrintTagWrite", "The password does not fit; trying the next known one."));
    return true;
}

// Never lock an unset value for good
void WriteFlow::skipLock(std::uint8_t code)
{
    const std::uint8_t lock = code == type5::WriteAfi     ? type5::LockAfi
                              : code == type5::WriteDsfid ? type5::LockDsfid
                              : code == type5::ResetEas   ? type5::LockEas
                                                          : 0;
    const auto found = std::find_if(m_steps.begin() + static_cast<std::ptrdiff_t>(m_step), m_steps.end(),
                                    [lock](const Step &s) { return lock && codeOf(s.data) == lock; });
    if (found == m_steps.end())
        return;
    //: %1 = step, e.g. "Lock EAS"
    const Text text = OSC_TR("OpenPrintTagWrite", "%1: left out, or the present value would stay for good.");
    warn(Text(text).arg(found->text));
    m_steps.erase(found);
}

FlowNext WriteFlow::failStep(const Step &step, const Reply &reply, const std::string &code)
{
    Text reason = errorText(reply.message);
    if (code == SP_ERR_TAG_ERROR) {
        //: %1 = error code of the tag, hex
        const Text text = OSC_TR("OpenPrintTagWrite", "The tag refused (error %1).");
        reason = Text(text).arg(stringAt(reply.message, SP_KEY_TAGCODE));
    }
    if (code == SP_ERR_BUSY)
        reason = notAcceptedText();
    if (code == code::NoAnswer)
        reason = noAnswerText();
    const bool notSent = notSentToTag(code) || code == SP_ERR_BUSY;
    // Wrong password: error 0Fh, then mute (measured)
    if (step.passwordId && (code == SP_ERR_TAG_ERROR || code == SP_ERR_TAG_LOST)) {
        if (tryNextPassword(step))
            return nextStep();
        addFieldOff(m_step);
        if (step.stage == Stage::Last) {
            m_skipLast = true;
            const Text kept = OSC_TR("OpenPrintTagWrite", "The old password of the tag could not be removed.");
            warn(m_request.erase ? kept : OSC_TR("OpenPrintTagWrite", "The privacy and destroy passwords could not be "
                                                                      "changed."));
            return nextStep();
        }
        m_steps.resize(m_step + 1);
        m_endCode = m_written || step.stage == Stage::Protect ? "protect_failed" : "password_needed";
        m_endText = OSC_TR("OpenPrintTagWrite", "The password does not fit this tag.");
        if (step.afterWrite) {
            const bool prepare = step.stage == Stage::Prepare;
            m_endCode = prepare ? SP_ERR_WRITE_FAILED : "protect_failed";
            m_endText = m_request.erase ? reason : prepare ? stoppedHalfWay(reason) : notProtected(reason);
            m_endAnalyse = prepare;
        }
        return nextStep(); // switches the field off, then ends
    }
    if (m_request.erase) {
        // Only the tag may keep AFI or DSFID
        const bool skips = code == SP_ERR_TAG_ERROR ? step.stage == Stage::Optional || step.stage == Stage::Last
                                                    : step.stage == Stage::Last && m_written;
        if (!skips)
            return fail(!m_written && notSent ? code : SP_ERR_WRITE_FAILED, reason);
    }
    switch (step.stage) {
    case Stage::Optional:
    case Stage::Last: {
        //: %1 = step, %2 = reason
        const Text text = OSC_TR("OpenPrintTagWrite", "%1 failed: %2");
        warn(Text(text).arg(step.text).arg(reason));
        m_skipLast = m_skipLast || step.stage == Stage::Last;
        skipLock(codeOf(step.data));
        return nextStep();
    }
    case Stage::Prepare:
        if (m_written)
            return fail(SP_ERR_WRITE_FAILED, stoppedHalfWay(reason), true);
        if (notSent)
            return fail(code, reason);
        return fail(SP_ERR_WRITE_FAILED, OSC_TR("OpenPrintTagWrite", "Preparing the tag failed; no data written. %1")
                                        .arg(reason));
    case Stage::Data:
        if (!m_written && notSent)
            return fail(code, reason);
        return fail(SP_ERR_WRITE_FAILED, OSC_TR("OpenPrintTagWrite", "Writing failed; the tag may be partly written, "
                                                                "write it again. %1").arg(reason), true);
    case Stage::Protect:
        break;
    }
    // Sent LOCK BLOCK may have locked
    if (m_plan.lock
        && (m_locked > 0 || step.checkLock >= 0 || (codeOf(step.data) == type5::LockBlock && !notSent)))
        return fail("lock_incomplete", OSC_TR("OpenPrintTagWrite", "The data is written; the permanent lock "
                                                                   "stopped half way: %1").arg(reason), true);
    return fail("protect_failed", notProtected(reason));
}

FlowNext WriteFlow::succeed()
{
    // A failed password ends here
    if (!m_endCode.empty())
        return fail(m_endCode, m_endText, m_endAnalyse);
    const Plan &p = m_plan;
    m_result.initialized = p.initialize;
    if ((p.protect || p.lock) && !m_new.empty()) {
        if (m_names->contains(m_passwordName)) {
            m_names->setForUid(m_uid, m_passwordName);
            log(OSC_TR("OpenPrintTagWrite", "Tag protected with password \"%1\" (saved).").arg(m_passwordName));
        } else {
            m_names->clearUid(m_uid);
            log(OSC_TR("OpenPrintTagWrite", "Tag protected with password \"%1\". It is not saved: write down its "
                                            "first 8 digits.").arg(m_passwordName));
        }
    } else if (p.unprotect || m_restores) {
        m_names->clearUid(m_uid);
    }
    // Privacy and destroy unchanged: old name stays known
    if (m_skipLast) {
        for (const std::string &name : m_oldNames) {
            if (name != m_passwordName && m_names->contains(name))
                m_names->addPendingForUid(m_uid, name);
        }
    }
    m_result.protection = p.protect     ? TagProtection::Password
                          : p.lock      ? TagProtection::Lock
                          : p.unprotect ? TagProtection::None
                                        : protectionOf(m_report).value_or(TagProtection::None);
    const Text removed = OSC_TR("OpenSpoolWrite", "Password protection removed from the tag.");
    Text message = m_request.unprotectOnly ? removed
                   : m_plan.resumesLock ? OSC_TR("OsdMode", "The data on the tag is now locked permanently.")
                   : m_steps.empty()
                       ? OSC_TR("OpenPrintTagWrite", "The tag already holds this data; nothing written.")
                       : OSC_TR("OpenPrintTagWrite", "OpenPrintTag data written.").as(Text::Meaning::Written);
    log(message);
    if (p.unprotect && !m_request.unprotectOnly) {
        log(removed);
        message = Text("", "%1\n%2").arg(message).arg(removed);
    }
    m_state = State::Idle;
    FlowNext end = next(Kind::Finished);
    end.message = message;
    return end;
}

FlowNext WriteFlow::fail(const std::string &code, const Text &text, bool analyse)
{
    if (std::exchange(m_isMute, false)) {
        m_steps.resize(m_step + 1); // the field goes off
        m_endCode = code;
        m_endText = text;
        m_endAnalyse = analyse;
        return nextStep();
    }
    m_state = State::Idle;
    if (!text.isEmpty())
        log(text);
    FlowNext end = next(Kind::Failed);
    end.code = code.empty() ? code::Failed : code;
    end.message = text;
    if (analyse)
        end.hint = FlowNext::Hint::Analyse;
    return end;
}

FlowNext WriteFlow::ask(State state, Question question)
{
    m_state = state;
    FlowNext out = next(Kind::Ask);
    out.question = std::move(question);
    return out;
}

FlowNext WriteFlow::next(Kind kind)
{
    FlowNext out;
    out.kind = kind;
    out.log = std::exchange(m_log, {});
    return out;
}

void WriteFlow::log(const Text &text)
{
    m_log.push_back(text);
}

// For the command line; GUIs need nothing
void WriteFlow::warn(const Text &text)
{
    m_result.warnings.push_back(text);
}

} // namespace osc::opt

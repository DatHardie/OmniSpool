#include "OscAnalyzer.h"
#include "OscFeatures.h"

#include "OscGate.h"
#include "OscMfc.h"
#include "OscNtag.h"
#include "OscProtocol.h"
#include "OscSplitter.h"
#include "OscStrings.h"
#include "OscTagIdentity.h"
#include "OscType5.h"

#include <algorithm>
#include <iterator>
#include <utility>

namespace osc {

namespace {

using taganalysis::Family;
using taganalysis::Report;
using taganalysis::Sector;

// Sector 0 keys, magic tag with wrong SAK
struct TypeProbe
{
    const char *key;
    bool keyB;
};
const TypeProbe TypeProbes[] = {{"FFFFFFFFFFFF", false}, {"A0A1A2A3A4A5", false}, {"FFFFFFFFFFFF", true}};

constexpr int Type5MaxBlocks = 256; // size not reported
constexpr int SigTries = 3;         // as the firmware repeats reads

constexpr std::size_t Type2Frame = 18; // four pages and CRC_A

// 14443-3 annex B; 0 over data plus CRC
std::uint16_t crcA(const Bytes &data)
{
    std::uint16_t crc = 0x6363;
    for (const char c : data) {
        std::uint8_t b = std::uint8_t(std::uint8_t(c) ^ crc);
        b = std::uint8_t(b ^ (b << 4));
        crc = std::uint16_t((crc >> 8) ^ (b << 8) ^ (b << 3) ^ (b >> 4));
    }
    return crc;
}

bool isLost(const std::string &code)
{
    return code == SP_ERR_TAG_LOST || code == SP_ERR_NO_TAG || code == SP_ERR_TAG_MISMATCH;
}

Text lostText(const std::string &code)
{
    return errorText({{SP_KEY_CODE, jsonString(code)}});
}

} // namespace

void Analyzer::wipePasswords()
{
    const auto wipeAll = [](std::vector<tagkeys::Key> *keys) {
        for (tagkeys::Key &k : *keys) {
            if (k.source == tagkeys::Source::Password)
                wipe(&k.key);
        }
    };
    for (Bytes &password : m_keys.ntagPasswords)
        wipe(&password);
    for (std::vector<tagkeys::Key> &keys : m_keys.classicB)
        wipeAll(&keys);
    wipeAll(&m_candidates);
    for (taganalysis::Sector &s : m_report.sectors) {
        if (s.keyB.source == tagkeys::Source::Password) {
            wipe(&s.keyB.key);
            s.keyB.key.assign(6, '\0');
        }
    }
    for (Bytes &password : m_report.ntagRefused)
        wipe(&password);
    if (!m_report.ntagPassword.empty()) {
        wipe(&m_report.ntagPassword);
        m_report.ntagPassword.assign(6, '\0');
    }
}

Analyzer::Next Analyzer::start(const tagkeys::Keys &moreKeys)
{
    m_moreKeys = moreKeys;
    wipePasswords(); // of the last tag
    m_report = Report();
    m_keys = tagkeys::Keys();
    m_done = m_total = 0;
    m_readTries = 0;
    m_logins.restart();
    m_reads.restart();
    m_lost.clear();
    return send(State::Select, {{SP_KEY_CMD, jsonString(SP_CMD_SELECT)}});
}

Analyzer::Next Analyzer::send(State state, JsonObject command)
{
    Next next;
    next.kind = Next::Kind::Send;
    if (state != State::Select && state != State::Type2Read) // raw takes no UID
        jsonInsert(&command, SP_KEY_UID, jsonString(m_report.identity.uid));
    if (isType5(state)) { // readAgain() repeats them, not osc::Repeat
        if (jsonValue(command, SP_KEY_TIMEOUT).kind == JsonValue::Kind::Missing)
            jsonInsert(&command, SP_KEY_TIMEOUT, jsonNumber(Splitter::TagWaitMs));
        m_sent = command;
    }
    next.command = std::move(command);
    m_state = state;
    next.step = stepText(state);
    // The caller shows the error that ends it
    next.quiet = tagErrors();
    next.done = m_done;
    next.total = m_total;
    m_done = m_total = 0;
    return next;
}

Text Analyzer::stepText(State state) const
{
#if OSC_FEATURE_STEP_TEXTS
    switch (state) {
    case State::Select:
        return OSC_TR("TagAnalyzer", "Identify the tag");
    case State::ReadSector:
    case State::CheckKeyB: {
        //: %1 = sector, %2 = key number, %3 = number of keys, %4 = A or B
        const Text key = OSC_TR("TagAnalyzer", "Sector %1: try key %4 %2 of %3")
                             .arg(m_sector)
                             .arg(m_candidate + 1)
                             .arg(m_candidates.size())
                             .arg(state == State::ReadSector ? "A" : "B");
        return key;
    }
    case State::ReadTrailer: {
        //: %1 = sector
        const Text trailer = OSC_TR("TagAnalyzer", "Sector %1: read the access bits").arg(m_sector);
        return trailer;
    }
    case State::ProbeBlock0:
        return OSC_TR("TagAnalyzer", "Check whether block 0 is writable (nothing is written)");
    case State::ProbeType:
        return OSC_TR("TagAnalyzer", "Check for a MIFARE Classic magic tag with a wrong SAK (nothing is written)");
    case State::NtagRead: {
        if (m_password < 0)
            return OSC_TR("TagAnalyzer", "Read the NTAG memory");
        //: %1 = password number, %2 = number of passwords
        const Text password = OSC_TR("TagAnalyzer", "Read the NTAG memory with password %1 of %2")
                                  .arg(m_password + 1)
                                  .arg(m_keys.ntagPasswords.size());
        return password;
    }
    case State::Type5Info:
    case State::Type5Size:
    case State::Type5Read:
        return OSC_TR("TagAnalyzer", "Read the NFC-V memory");
    case State::Type2Read:
        return OSC_TR("TagAnalyzer", "Read the tag memory");
    case State::Type5Nxp:
        return OSC_TR("TagAnalyzer", "Read the page protection (ICODE SLIX2)");
    case State::Type5Sig:
        return OSC_TR("TagAnalyzer", "Read the NXP signature (ICODE SLIX2)");
    case State::Idle:
    case State::Keys:
        break;
    }
    return {};
#else
    (void)state;
    return {};
#endif
}

Analyzer::Next Analyzer::notSent()
{
    if (!m_lost.empty())
        return fail(lostText(m_lost), m_lost);
    return fail(notAcceptedText(), SP_ERR_BUSY); // as the flows
}

Analyzer::Next Analyzer::noAnswer()
{
    return fail(noAnswerText(), code::NoAnswer);
}

Analyzer::Next Analyzer::reply(const Reply &reply)
{
    const bool ok = reply.isOk();
    const std::string code = reply.code();
    const bool refused = code == SP_ERR_AUTH_FAILED || code == SP_ERR_READ_FAILED || code == SP_ERR_TAG_ERROR;
    const Bytes data = looseHex(stringAt(reply.message, SP_KEY_DATA));
    const auto failed = [&] { return fail(errorText(reply.message), code); };

    if (isType5(m_state)) {
        const std::string lost = std::exchange(m_lost, {});
        // Reading the blocks counts its own
        const bool failedRead = code == SP_ERR_READ_FAILED && m_state != State::Type5Read;
        if (lost.empty() && (code == SP_ERR_TAG_LOST || failedRead))
            return readAgain(code);
        if (!lost.empty() && code == SP_ERR_NO_TAG)
            return fail(lostText(lost), lost);
    }
    if (code == SP_ERR_READ_FAILED && readsClassic(m_state) && m_reads.refused())
        return m_state == State::ReadSector    ? readSector()
               : m_state == State::ReadTrailer ? readTrailer()
               : m_state == State::CheckKeyB   ? checkKeyB()
                                               : probeType();
    m_reads.restart();

    switch (m_state) {
    case State::Idle:
    case State::Keys:
        break; // no command is out
    case State::Select:
        return ok ? onSelected(reply) : failed();
    case State::ReadSector: {
        Sector &s = m_report.sectors[size_t(m_sector)];
        if (ok && data.size() == size_t(mfc::blocksInSector(m_sector)) * 16) {
            s.keyA = m_candidates[size_t(m_candidate)];
            s.blocks = data;
            return takeTrailer(data.substr(data.size() - 16));
        }
        if (code == SP_ERR_READ_FAILED) {
            // Key opens, data blocks refuse key A
            s.keyA = m_candidates[size_t(m_candidate)];
            return readTrailer();
        }
        if (code == SP_ERR_AUTH_FAILED)
            return ++m_candidate < int(m_candidates.size()) ? readSector() : nextSector();
        return failed();
    }
    case State::ReadTrailer:
        if (ok && data.size() == 16)
            return takeTrailer(data);
        return refused ? nextSector() : failed();
    case State::CheckKeyB:
        if (ok) {
            m_report.sectors[size_t(m_sector)].keyB = m_candidates[size_t(m_candidate)];
            m_preferB = m_candidates[size_t(m_candidate)].source;
            return nextSector();
        }
        if (refused) {
            ++m_candidate;
            return checkKeyB();
        }
        return failed();
    case State::ProbeBlock0:
        if (code == SP_ERR_AUTH_FAILED && m_logins.refused())
            return probeBlock0();
        m_logins.restart();
        if (const int answer = taganalysis::probeAnswer(reply); answer >= 0)
            m_report.block0Writable = answer;
        // Key A may only read
        if (m_report.wrongType() && m_report.block0Writable != 1 && !m_report.wrongTypeKeyB) {
            m_report.wrongTypeKeyB = true;
            return probeBlock0();
        }
        return finish();
    case State::NtagRead:
        return onNtag(reply);
    case State::ProbeType:
        if (code == SP_ERR_AUTH_FAILED && m_logins.refused())
            return probeType();
        m_logins.restart();
        if (ok && data.size() == 16) {
            m_report.wrongTypeBlock0 = data;
            m_report.wrongTypeKey = looseHex(TypeProbes[m_typeProbe].key);
            m_report.wrongTypeKeyB = TypeProbes[m_typeProbe].keyB;
            return probeBlock0();
        }
        if (refused) {
            ++m_typeProbe;
            return probeType();
        }
        return finish(); // only a probe
    case State::Type2Read:
        return onType2(reply, data);
    case State::Type5Info:
    case State::Type5Size:
        return ok || refused ? onType5(data) : failed();
    case State::Type5Read:
        // Noise is no lock; silent tags end it
        if (code == SP_ERR_READ_FAILED && m_readTries < SigTries) {
            ++m_readTries;
            return readType5();
        }
        if (ok)
            m_readTries = 0;
        return ok || refused ? onType5(data) : failed();
    case State::Type5Nxp:
        if (isLost(code))
            return failed();
        if (code == SP_ERR_WRITE_FAILED && m_sigTries < SigTries)
            return readNxpInfo();
        // Unknown if the tag refuses
        if (ok)
            m_report.type5.nxp = type5::parseNxpInfo(data);
        m_sigTries = 0;
        return readSignature();
    case State::Type5Sig:
        if (isLost(code))
            return failed();
        // Genuine tags fall silent only on errors (9.6)
        if (code == SP_ERR_WRITE_FAILED && m_sigTries < SigTries)
            return readSignature();
        // Refused or silent: no signature, as with NTAG
        if (ok || code == SP_ERR_TAG_ERROR || code == SP_ERR_WRITE_FAILED) {
            m_report.identity.sig = ok ? data : Bytes();
            m_report.identity.sigRead = true;
        }
        return finish();
    }
    return failed();
}

Analyzer::Next Analyzer::onSelected(const Reply &reply)
{
    const std::string before = m_report.identity.uid;
    m_report.identity = tagid::fromReply(tagid::selectReply(reply));
    const tagid::Identity &id = m_report.identity;
    // The caller may want the first one only
    if (!before.empty() && !equalNoCase(before, id.uid))
        return fail(gate::tagChanged(), SP_ERR_TAG_MISMATCH);
    const int blocks = id.classicBlocks();
    // One lost GET_VERSION answer hides an NTAG
    if (id.type == "ULTRALIGHT_NTAG" && id.uid.size() == 14 && id.getver.empty() && ++m_readTries < SigTries)
        return send(State::Select, {{SP_KEY_CMD, jsonString(SP_CMD_SELECT)}});
    m_readTries = 0;
    if (id.isNfcV()) {
        m_report.family = Family::Type5;
        return startType5();
    }
    if (blocks > 0)
        m_report.family = Family::Classic;
    else if (!id.ntagModel().empty())
        m_report.family = Family::Ntag;
    else
        m_report.family = Family::Other;
    if (m_report.family == Family::Other) {
        // Magic Classic with a wrong SAK
        if (id.uid.size() == 8) {
            m_typeProbe = 0;
            return probeType();
        }
        if (id.uid.size() == 14 && id.type == "ULTRALIGHT_NTAG") {
            m_readTries = 0;
            return readType2();
        }
        return finish();
    }
    const int sectors = blocks > 0 ? mfc::sectorCount(blocks) : 0;
    const bambu::Dump dump = sectors == 16 && m_hooks.dump ? m_hooks.dump(id.uid) : bambu::Dump();
    m_keys = tagkeys::forUid(id.uid, sectors, dump, m_hooks.hmac);
    tagkeys::addKeys(&m_keys, m_moreKeys);
    m_state = State::Keys;
    Next next;
    next.kind = Next::Kind::Passwords;
    return next;
}

Analyzer::Next Analyzer::passwords(const std::vector<Bytes> &saved, bool tryLimited)
{
    m_tryLimited = tryLimited;
    if (m_state != State::Keys)
        return fail({}, {}); // not asked for
    for (const Bytes &password : saved)
        tagkeys::addPassword(&m_keys, password);
    if (m_report.family == Family::Ntag) {
        // A stopped reset leaves the factory password active
        m_saved = m_keys.ntagPasswords.size();
        tagkeys::addPassword(&m_keys, tagkeys::factoryPassword());
        m_password = -1;
        return readNtag();
    }
    const int sectors = int(m_keys.classicA.size());
    for (int s = 0; s < sectors; ++s) {
        Sector sector;
        sector.index = s;
        m_report.sectors.push_back(sector);
    }
    m_sector = 0;
    m_again = false;
    progress(0, sectors);
    firstCandidate(m_keys.classicA[0], m_preferA);
    return readSector();
}

// Keys of the preferred source first
void Analyzer::firstCandidate(const std::vector<tagkeys::Key> &keys, tagkeys::Source preferred)
{
    m_candidates = keys;
    std::stable_partition(m_candidates.begin(), m_candidates.end(),
                          [preferred](const tagkeys::Key &k) { return k.source == preferred; });
    m_candidate = 0;
}

JsonObject Analyzer::readCommand(int block, int count) const
{
    return {{SP_KEY_CMD, jsonString(SP_CMD_MFC_READ)},
            {SP_KEY_BLOCK, jsonNumber(block)},
            {SP_KEY_COUNT, jsonNumber(count)},
            {SP_KEY_KEY, jsonString(toHex(m_candidates[size_t(m_candidate)].key))}};
}

Analyzer::Next Analyzer::readSector()
{
    return send(State::ReadSector, readCommand(mfc::firstBlock(m_sector), mfc::blocksInSector(m_sector)));
}

Analyzer::Next Analyzer::readTrailer()
{
    return send(State::ReadTrailer, readCommand(mfc::trailerBlock(m_sector), 1));
}

Analyzer::Next Analyzer::takeTrailer(const Bytes &trailer)
{
    Sector &s = m_report.sectors[size_t(m_sector)];
    m_preferA = s.keyA.source;
    s.access = trailer.substr(6, 3);
    s.gpb = std::uint8_t(trailer[9]);
    const int t = s.trailerCondition();
    if (t >= 0 && mfc::keyBReadable(std::uint8_t(t))) {
        // Readable key B cannot authenticate
        s.keyBReadable = true;
        s.keyB = {trailer.substr(10, 6), tagkeys::Source::Read};
        return nextSector();
    }
    firstCandidate(m_keys.classicB[size_t(m_sector)], m_preferB);
    return checkKeyB();
}

Analyzer::Next Analyzer::checkKeyB()
{
    if (m_candidate >= int(m_candidates.size()))
        return nextSector();
    JsonObject command = readCommand(mfc::trailerBlock(m_sector), 1);
    jsonInsert(&command, SP_KEY_KEYB, jsonBool(true));
    return send(State::CheckKeyB, std::move(command));
}

Analyzer::Next Analyzer::nextSector()
{
    const std::vector<Sector> &sectors = m_report.sectors;
    if (!m_again)
        progress(m_sector + 1, int(sectors.size()));
    const bool opened = std::any_of(sectors.begin(), sectors.end(), [](const Sector &s) { return s.opened(); });
    const bool keyBFits = std::any_of(sectors.begin(), sectors.end(),
                                      [](const Sector &s) { return !s.keyB.isEmpty() && !s.keyBReadable; });
    while (++m_sector < int(sectors.size())) {
        const Sector &s = sectors[size_t(m_sector)];
        if (!m_again || (opened && s.access.empty())) {
            firstCandidate(m_keys.classicA[size_t(m_sector)], m_preferA);
            return readSector();
        }
        if (keyBFits && !s.access.empty() && s.keyB.isEmpty()) {
            firstCandidate(m_keys.classicB[size_t(m_sector)], m_preferB);
            return checkKeyB();
        }
    }
    // One failed login is no wrong key
    if (!m_again) {
        m_again = true;
        m_sector = -1;
        return nextSector();
    }
    if (std::any_of(sectors.begin(), sectors.end(),
                    [](const Sector &s) { return !s.access.empty() && s.keyB.isEmpty(); }))
        m_report.ntagRefused = m_keys.ntagPasswords;
    return sectors[0].opened() ? probeBlock0() : finish();
}

Analyzer::Next Analyzer::probeBlock0()
{
    if (!m_hooks.fullRaw || !m_hooks.fullRaw())
        return finish();
    const Bytes key = m_report.wrongTypeKeyB ? mfc::transportKey()
                      : m_report.wrongType() ? m_report.wrongTypeKey
                                             : m_report.sectors[0].keyA.key;
    // Half write probe, nothing is written
    JsonObject command{{SP_KEY_CMD, jsonString(SP_CMD_MFC_WPROBE)},
                       {SP_KEY_BLOCK, jsonNumber(0)},
                       {SP_KEY_KEY, jsonString(toHex(key))}};
    if (m_report.wrongType())
        jsonInsert(&command, SP_KEY_ANYTYPE, jsonBool(true));
    if (m_report.wrongTypeKeyB)
        jsonInsert(&command, SP_KEY_KEYB, jsonBool(true));
    return send(State::ProbeBlock0, std::move(command));
}

Analyzer::Next Analyzer::readNtag()
{
    JsonObject command{{SP_KEY_CMD, jsonString(SP_CMD_NTAG_READ)}};
    if (m_password >= 0)
        jsonInsert(&command, SP_KEY_PWD, jsonString(toHex(m_keys.ntagPasswords[size_t(m_password)].substr(0, 4))));
    Next next = send(State::NtagRead, std::move(command));
    next.quiet.push_back(SP_ERR_WRONG_TAG); // asked again
    return next;
}

Analyzer::Next Analyzer::onNtag(const Reply &reply)
{
    const bool ok = reply.isOk();
    // Its model is known: the answer got lost
    if (reply.code() == SP_ERR_WRONG_TAG && ++m_readTries < SigTries)
        return readNtag();
    m_readTries = 0;
    const bool unlimited = m_password >= 0 && m_report.ntag.isValid() && !m_report.ntag.limitsPasswords();
    if (unlimited && reply.code() == SP_ERR_TAG_LOST && m_logins.refused()) {
        Next next = readNtag();
        jsonInsert(&next.command, SP_KEY_TIMEOUT, jsonNumber(type5::AgainMs)); // or it is gone
        return next;
    }
    // Taken away: no password is wrong
    if (isLost(reply.code()))
        return fail(errorText(reply.message), reply.code());
    if (ok && m_password >= 0) {
        // PWD_AUTH passed: password fits
        m_report.ntagPassword = m_keys.ntagPasswords[size_t(m_password)];
        if (!m_report.ntag.isValid())
            m_report.ntag = ntag::fromReply(reply);
        return finish();
    }
    // The factory password comes after the saved ones
    if (m_password >= 0 && size_t(m_password) < m_saved && reply.code() == SP_ERR_AUTH_FAILED)
        m_report.ntagRefused.push_back(m_keys.ntagPasswords[size_t(m_password)]);
    if (ok)
        m_report.ntag = ntag::fromReply(reply);
    // AUTHLIM: too many wrong passwords lock for good
    if (m_password < 0 && (!ok || m_report.ntag.limitsPasswords())) // or not readable
        m_keys.ntagPasswords.resize(std::min<size_t>(m_saved, m_tryLimited ? 1 : 0));
    const bool tryPassword = !ok || m_report.ntag.isPasswordProtected();
    if (tryPassword && m_password + 1 < int(m_keys.ntagPasswords.size())) {
        ++m_password;
        return readNtag();
    }
    // One failed login is no wrong password
    if (unlimited && reply.code() == SP_ERR_AUTH_FAILED && m_logins.refused()) {
        m_report.ntagRefused.clear();
        m_password = 0;
        return readNtag();
    }
    if (!ok && !m_report.ntag.isValid())
        return fail(errorText(reply.message), reply.code());
    return finish();
}

// READ of four pages; ntagread refuses these tags
Analyzer::Next Analyzer::readType2()
{
    const int page = int(m_report.type2.size()) / tiger::PageBytes;
    Next next = send(State::Type2Read, {{SP_KEY_CMD, jsonString(SP_CMD_RAW)},
                                        {SP_KEY_DATA, jsonString("30" + toHex(Bytes(1, char(page))))},
                                        {SP_KEY_CRC, jsonBool(true)},
                                        {SP_KEY_WUPA, jsonBool(true)}});
    next.quiet.push_back(SP_ERR_NOT_SUPPORTED); // reader without raw frames
    return next;
}

Analyzer::Next Analyzer::onType2(const Reply &reply, const Bytes &frame)
{
    if (!reply.isOk() && reply.code() != SP_ERR_READ_FAILED) {
        if (isLost(reply.code()))
            return fail(errorText(reply.message), reply.code());
        return finish(); // reader without raw frames
    }
    if (reply.isOk() && !equalNoCase(stringAt(reply.message, SP_KEY_UID), m_report.identity.uid))
        return fail(gate::tagChanged(), SP_ERR_TAG_MISMATCH);
    if (reply.isOk() && frame.size() == 1)
        return finish(); // NAK: end of the memory
    if (!reply.isOk() || frame.size() != Type2Frame || crcA(frame) != 0) {
        if (++m_readTries < SigTries)
            return readType2();
        return finish();
    }
    m_readTries = 0;
    m_report.type2 += frame.substr(0, Type2Frame - 2);
    // Capability container: NFC Forum Type 2 Tag, 6.1
    const Bytes cc = m_report.type2.substr(12, 4);
    const std::size_t size = std::uint8_t(cc[0]) == 0xE1 ? 16 + 8 * std::size_t(std::uint8_t(cc[2])) : 0;
    const std::size_t wanted = std::min(size, tiger::FirstPage * tiger::PageBytes + tiger::TagBytes);
    if (m_report.type2.size() >= wanted)
        return finish();
    progress(int(m_report.type2.size()), int(wanted));
    return readType2();
}

Analyzer::Next Analyzer::probeType()
{
    if (m_typeProbe >= int(std::size(TypeProbes)))
        return finish();
    const TypeProbe &p = TypeProbes[m_typeProbe];
    JsonObject command{{SP_KEY_CMD, jsonString(SP_CMD_MFC_READ)},
                       {SP_KEY_BLOCK, jsonNumber(0)},
                       {SP_KEY_COUNT, jsonNumber(1)},
                       {SP_KEY_KEY, jsonString(p.key)},
                       {SP_KEY_ANYTYPE, jsonBool(true)}};
    if (p.keyB)
        jsonInsert(&command, SP_KEY_KEYB, jsonBool(true));
    return send(State::ProbeType, std::move(command));
}

// Memory size not in the short system information
Analyzer::Next Analyzer::startType5()
{
    const type5::SystemInfo &info = m_report.identity.system;
    m_report.type5.blockSize = info.blockSize;
    m_singles = 0;
    m_sigTries = 0;
    m_readTries = 0;
    m_multiple = true;
    m_option = true;
    m_optionWorks = m_plainWorks = false;
    if (info.blocks > 0)
        return readType5();
    // DSFID, AFI, memory size, IC reference
    const Bytes ask{char(type5::ExtSystemInformation), char(0x0F)};
    return send(State::Type5Info, type5::request(m_report.identity.uid, ask, false));
}

Analyzer::Next Analyzer::readAgain(const std::string &code)
{
    m_lost = code;
    JsonObject command = m_sent;
    jsonInsert(&command, SP_KEY_TIMEOUT, jsonNumber(type5::AgainMs));
    return send(m_state, std::move(command));
}

Analyzer::Next Analyzer::readType5()
{
    const int total = m_report.identity.system.blocks;
    const int first = int(m_report.type5.blocks.size());
    if (m_hooks.type5MaxBlocks > 0 && total > m_hooks.type5MaxBlocks) {
        //: %1 = blocks of the tag, %2 = limit
        const Text text = OSC_TR("TagAnalyzer", "The tag reports %1 blocks; this device reads at most %2.");
        return fail(Text(text).arg(total).arg(m_hooks.type5MaxBlocks), {});
    }
    if (first >= (total > 0 ? total : Type5MaxBlocks))
        return readNxpInfo();
    if (total > 0)
        progress(first, total);
    const bool multiple = m_multiple && m_singles == 0 && total > 0;
    m_count = multiple ? std::max(1, std::min(type5::MaxReadBytes / (m_report.type5.blockSize + 1), total - first)) : 1;
    return send(State::Type5Read, type5::request(m_report.identity.uid,
                                                 type5::readRequest(first, m_count, multiple, total > 256), m_option));
}

// data empty: the tag refused the request
Analyzer::Next Analyzer::onType5(const Bytes &data)
{
    tagid::Identity &id = m_report.identity;
    type5::Memory &memory = m_report.type5;
    if (m_state == State::Type5Info) {
        const type5::SystemInfo info = type5::parseSystemInfo(data, true);
        if (info.blocks > 0) {
            id.system = info;
            memory.blockSize = info.blockSize;
            return readType5();
        }
        // Block 0 alone tells the block size
        return send(State::Type5Size, type5::request(id.uid, type5::readRequest(0, 1, false, false), false));
    }
    if (m_state == State::Type5Size) {
        memory.blockSize = int(data.size());
        return data.empty() ? finish() : readType5();
    }
    const bool known = id.system.blocks > 0;
    const std::vector<type5::Block> blocks = type5::parseBlocks(data, m_count, memory.blockSize, m_option);
    if (blocks.empty() && m_count > 1) {
        m_singles = m_count; // one block may be protected
        m_singleFailed = false;
        return readType5();
    }
    if (blocks.empty() && m_option && !m_optionWorks) {
        m_option = false; // perhaps only the lock status fails
        return readType5();
    }
    if (blocks.empty()) {
        if (!known)
            return readNxpInfo(); // end of the memory
        m_singleFailed = true;
        memory.blocks.emplace_back();
        m_option = m_option || !m_plainWorks;
    } else {
        memory.blocks.insert(memory.blocks.end(), blocks.begin(), blocks.end());
        (m_option ? m_optionWorks : m_plainWorks) = true;
        memory.multiple = memory.multiple || blocks.size() > 1;
    }
    if (m_singles > 0 && --m_singles == 0 && !m_singleFailed)
        m_multiple = false; // not supported by this tag
    return readType5();
}

Analyzer::Next Analyzer::readNxpInfo()
{
    const std::string &uid = m_report.identity.uid;
    if (!type5::isSlix2(tagid::cleanUid(uid)))
        return finish();
    ++m_sigTries;
    return send(State::Type5Nxp, type5::request(uid, type5::nxpRequest(type5::NxpSystemInformation, {}), false));
}

// READ SIGNATURE: SL2S2602 9.5.3.20
Analyzer::Next Analyzer::readSignature()
{
    ++m_sigTries;
    return send(State::Type5Sig,
                type5::request(m_report.identity.uid, type5::nxpRequest(type5::ReadSignature, {}), false));
}

void Analyzer::progress(int done, int total)
{
    m_done = done;
    m_total = total;
}

Analyzer::Next Analyzer::finish()
{
    taganalysis::evaluate(&m_report, m_hooks.parseJson, m_hooks.openPrintTag);
    m_state = State::Idle;
    Next next;
    next.done = m_done;
    next.total = m_total;
    return next;
}

Analyzer::Next Analyzer::fail(const Text &error, const std::string &code)
{
    m_state = State::Idle;
    Next next;
    next.kind = Next::Kind::Failed;
    next.error = error;
    next.code = code.empty() ? code::Failed : code;
    return next;
}

} // namespace osc

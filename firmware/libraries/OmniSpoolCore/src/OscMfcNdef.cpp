#include "OscMfcNdef.h"
#include "OscFeatures.h"

#include "OscNdef.h"
#include "OscProtocol.h"
#include "OscType5.h"

#include <algorithm>
#include <utility>

namespace osc::mfcndef {

namespace {

template <typename T>
bool contains(const std::vector<T> &list, const T &value)
{
    return std::find(list.begin(), list.end(), value) != list.end();
}

int sectorsIn(int block, size_t count)
{
    return count == 0 ? 0 : mfc::sectorOf(block + int(count) - 1) - mfc::sectorOf(block) + 1;
}

int sectorsFrom(const std::vector<mfc::Write> &writes, size_t from)
{
    int sectors = 0;
    for (; from < writes.size(); ++from)
        sectors += sectorsIn(writes[from].block, writes[from].data.size() / 16);
    return sectors;
}

// Access bits of a trailer
Bytes accessOf(const Bytes &blocks, size_t at = 0)
{
    return blocks.size() > at + 6 ? blocks.substr(at + 6, 3) : Bytes();
}

Text lockedForGood()
{
    return OSC_TR("MfcNdefJob", "The tag is locked (read-only) for good.");
}

} // namespace

JobNext Job::start(Request request)
{
    *this = Job();
    m_request = std::move(request);
    m_layout = mfc::ndefLayout(m_request.tagBlocks);
    const auto invalid = [](const Text &error) {
        JobNext next;
        next.error = error;
        return next;
    };
    if (!m_layout.isValid())
        return invalid(OSC_TR("MfcNdefJob", "NDEF needs a MIFARE Classic 1K or 4K tag."));
    if (m_request.kind == Kind::Write) {
        // Lock: everything first, final trailers in startLock()
        const mfc::Protection first = m_request.keepProtection || m_request.protection == mfc::Protection::Lock
                                          ? mfc::Protection::None
                                          : m_request.protection;
        Text error;
        m_writes = mfc::planNdef(m_request.tagBlocks, m_request.message, first, m_request.newKeyB, &error);
        if (m_writes.empty())
            return invalid(error);
    } else if (m_request.kind == Kind::Protect) {
        m_writes = mfc::planTrailers(m_request.tagBlocks, m_request.protection, m_request.newKeyB);
        if (m_writes.empty())
            return invalid(OSC_TR("MfcNdefJob", "Key B must have 6 bytes."));
    }
    m_sectors = sectorsFrom(m_writes, 0);
    return read(State::ReadMad, 1, 2, mfc::madKeyA());
}

JobNext Job::send(State state, JsonObject command)
{
    if (!m_request.uid.empty())
        jsonInsert(&command, SP_KEY_UID, jsonString(m_request.uid));
    m_state = state;
    JobNext next;
    next.kind = JobNext::Kind::Send;
    next.log = std::exchange(m_log, {});
    next.step = stepText(state, command);
    next.command = std::move(command);
    // Every state reports auth_failed itself
    next.quiet = {SP_ERR_AUTH_FAILED};
    if (state != State::Write)
        next.quiet.push_back(SP_ERR_READ_FAILED); // read again
    if (state == State::Write && !m_locking && !m_repeated)
        next.quiet.insert(next.quiet.end(), {SP_ERR_WRITE_FAILED, SP_ERR_VERIFY_FAILED, SP_ERR_TAG_LOST});
    count(&next);
    return next;
}

void Job::count(JobNext *next) const
{
    int checks = 0, checked = 0;
    for (size_t i = 0; i < m_ranges.size(); ++i) {
        const int sectors = sectorsIn(m_ranges[i].block, size_t(m_ranges[i].count));
        checks += sectors;
        checked += i < m_range ? sectors : 0;
    }
    const int locked = locks() ? int(m_layout.sectors.size()) + (m_request.tagBlocks == 256 ? 2 : 1) : 0;
    const int total = checks + int(m_keySectors.size()) + m_sectors + locked;
    next->part = 1;
    switch (m_state) {
    case State::CheckBlank:
    case State::CheckFormatted:
    case State::ReadNdef:
        next->done = checked;
        next->part = sectorsIn(m_ranges[m_range].block, size_t(m_ranges[m_range].count));
        break;
    case State::FindKeyB:
        next->done = checks + int(m_keySector);
        break;
    case State::Write:
        next->done = total - sectorsFrom(m_writes, m_write) - (m_locking ? 0 : locked);
        next->part = sectorsIn(m_writes[m_write].block, m_writes[m_write].data.size() / 16);
        break;
    default:
        return; // one block each
    }
    next->total = total;
}

Text Job::stepText(State state, const JsonObject &command) const
{
#if OSC_FEATURE_STEP_TEXTS
    const int block = intAt(command, SP_KEY_BLOCK);
    const int count = state == State::Write ? int(stringAt(command, SP_KEY_DATA).size() / 32)
                                            : intAt(command, SP_KEY_COUNT);
    const int first = mfc::sectorOf(block);
    const int last = mfc::sectorOf(block + std::max(count, 1) - 1);
    //: %1 = first sector, %2 = last sector
    Text sectors = OSC_TR("MfcNdefJob", "Sectors %1–%2").arg(first).arg(last);
    if (first == last) {
        //: %1 = sector
        sectors = OSC_TR("MfcNdefJob", "Sector %1").arg(first);
    }
    switch (state) {
    case State::ReadMad:
        return OSC_TR("MfcNdefJob", "Read the application directory (MAD)");
    case State::ReadMad2:
        return OSC_TR("MfcNdefJob", "Read the second application directory (MAD2)");
    case State::CheckBlank:
        //: %1 = "Sector 1" or "Sectors 1–15"
        return OSC_TR("MfcNdefJob", "%1: check whether the tag is blank").arg(sectors);
    case State::CheckFormatted:
        //: %1 = "Sector 1" or "Sectors 1–15"
        return OSC_TR("MfcNdefJob", "%1: check the format").arg(sectors);
    case State::ReadNdef:
        //: %1 = "Sector 1" or "Sectors 1–15"
        return OSC_TR("MfcNdefJob", "%1: read the NDEF data").arg(sectors);
    case State::CheckLock:
    case State::ReadMadLock:
        return OSC_TR("MfcNdefJob", "Read the access bits");
    case State::FindKeyB:
        //: %1 = key number, %2 = number of keys
        return OSC_TR("MfcNdefJob", "Find key B: try key %1 of %2").arg(m_candidate + 1).arg(m_candidates.size());
    case State::Write:
        //: %1 = "Sector 1" or "Sectors 1–15"
        return (m_locking ? OSC_TR("MfcNdefJob", "%1: lock") : OSC_TR("MfcNdefJob", "%1: write")).arg(sectors);
    case State::Idle:
        break;
    }
    return {};
#else
    (void)state;
    (void)command;
    return {};
#endif
}

JobNext Job::read(State state, int block, int count, const Bytes &key, bool keyB)
{
    JsonObject cmd{{SP_KEY_CMD, jsonString(SP_CMD_MFC_READ)},
                   {SP_KEY_BLOCK, jsonNumber(block)},
                   {SP_KEY_COUNT, jsonNumber(count)},
                   {SP_KEY_KEY, jsonString(toHex(key))}};
    if (keyB)
        jsonInsert(&cmd, SP_KEY_KEYB, jsonBool(true));
    m_asked = {block, count};
    m_askedKey = key;
    return send(state, std::move(cmd));
}

JobNext Job::notSent()
{
    if (m_state == State::Idle)
        return {}; // no command is out
    const Text error = notAcceptedText();
    return m_state == State::Write && (m_written || m_locking) ? writeFailed(error) : fail(error, SP_ERR_BUSY);
}

JobNext Job::noAnswer()
{
    if (m_state == State::Idle)
        return {}; // no command is out
    m_replyCode = code::NoAnswer;
    m_out.silent = true;
    if (m_state == State::Write)
        sent(); // it may have reached the tag
    return writeFailed(noAnswerText());
}

void Request::wipeKeys()
{
    wipe(&newKeyB);
    wipe(&keyBCandidates);
}

void Job::wipeKeys()
{
    m_request.wipeKeys();
    wipe(&m_candidates);
    wipe(&m_firstKey);
    wipe(&m_passwordKey);
    wipe(&m_askedKey);
    for (mfc::Write &write : m_writes) // trailers
        wipe(&write.data);
    m_writes.clear();
    for (Key &key : m_keys)
        wipe(&key.key);
    m_keys.clear();
}

JobNext Job::reply(const Reply &reply)
{
    const bool ok = reply.isOk();
    m_replyCode = reply.code();
    const bool authFailed = m_replyCode == SP_ERR_AUTH_FAILED;
    const Bytes data = looseHex(stringAt(reply.message, SP_KEY_DATA));
    const int block = intAt(reply.message, SP_KEY_BLOCK, -1);

    if (m_state != State::Idle && m_state != State::Write) {
        if (m_replyCode == SP_ERR_READ_FAILED && m_reads.refused()) {
            JobNext next = read(m_state, m_asked.block, m_asked.count, Bytes(m_askedKey), m_state == State::FindKeyB);
            next.quiet = {SP_ERR_AUTH_FAILED};
            return next;
        }
        m_reads.restart();
    }
    // These two count per key
    if (m_state != State::Idle && m_state != State::FindKeyB && m_state != State::Write) {
        if (authFailed && m_logins.refused())
            return read(m_state, m_asked.block, m_asked.count, Bytes(m_askedKey));
        m_logins.restart();
    }

    switch (m_state) {
    case State::Idle:
        break; // no command is out
    case State::ReadMad:
        if (ok) {
            m_mad1 = data;
            return m_request.tagBlocks == 256 ? read(State::ReadMad2, 64, 3, mfc::madKeyA()) : afterMad();
        }
        if (authFailed && m_request.kind == Kind::Write) {
            for (int b = 0; b < m_request.tagBlocks; b += mfc::MaxBlocks)
                m_ranges.push_back({b, std::min(mfc::MaxBlocks, m_request.tagBlocks - b)});
            return readNextRange();
        }
        if (authFailed)
            return fail(OSC_TR("MfcNdefJob", "The tag holds no OpenSpool data."), "no_data");
        return fail(errorText(reply.message));
    case State::ReadMad2:
        if (!ok)
            return fail(authFailed ? OSC_TR("MfcNdefJob", "MAD2 (sector 16) does not accept the MAD key.")
                                   : errorText(reply.message));
        m_mad2 = data;
        return afterMad();
    case State::CheckBlank:
        if (ok)
            return checkBlank(m_ranges[m_range].block, data);
        return authFailed ? onBlankAuthFailed() : fail(errorText(reply.message));
    case State::CheckFormatted: {
        const int sector = mfc::sectorOf(m_ranges[m_range].block);
        if (ok)
            return checkFormatted(sector, data);
        return authFailed ? failNotBlank(sector) : fail(errorText(reply.message));
    }
    case State::ReadNdef:
        if (ok)
            return takeNdef(data);
        if (!authFailed)
            return fail(errorText(reply.message));
        if (block >= 0)
            return fail(OSC_TR("MfcNdefJob", "Sector %1 does not accept the NDEF key.").arg(mfc::sectorOf(block)));
        return fail(OSC_TR("MfcNdefJob", "An NDEF sector does not accept the NDEF key."));
    case State::CheckLock:
        if (!ok)
            return fail(authFailed ? OSC_TR("MfcNdefJob", "OmniSpool cannot read this tag: it uses other keys.")
                                   : errorText(reply.message));
        return checkWritable(data);
    case State::ReadMadLock:
        return ok ? onMadTrailer(data) : fail(errorText(reply.message));
    case State::FindKeyB:
        return ok || authFailed ? onKeyB(ok, data) : fail(errorText(reply.message));
    case State::Write:
        // Busy or no tag: nothing reached it
        // A login refused at its first block neither
        if (ok || !(notSentToTag(m_replyCode) || m_replyCode == SP_ERR_BUSY
                    || (authFailed && block == m_writes[m_write].block)))
            sent();
        if (ok) {
            ++m_write;
            m_key = 0;
            m_tried = 0;
            m_logins.restart();
            m_repeated = false;
            return writeNext();
        }
        if (block >= 0 && (authFailed || maybeWritten(m_replyCode)) && !isWriting(block))
            return writeFailed(OSC_TR("MfcNdefJob", "The reader reported an unexpected block."));
        // The job never repeats a final trailer
        if (maybeWritten(m_replyCode) && !m_locking && !m_repeated)
            return writeAgain(block);
        return authFailed && block >= 0 ? onWriteAuthFailed(block) : writeFailed(errorText(reply.message));
    }
    return {};
}

JobNext Job::takeNdef(const Bytes &data)
{
    const int first = m_ranges[m_range].block;
    // The strongest one counts, sectors may differ
    if (m_range == 0 && !m_resume)
        m_out.protectionKnown = true;
    for (size_t i = 0; i + 16 <= data.size(); i += 16) {
        mfc::Protection p = mfc::Protection::None;
        const int block = first + int(i / 16);
        if (!mfc::isTrailer(block))
            continue;
        const bool known = mfc::protectionOf(accessOf(data, i), &p);
        if (m_resume) {
            // Another protection: nothing to finish
            if (!known || p == mfc::Protection::Password)
                return fail(lockedForGood(), "not_possible");
            if (p == mfc::Protection::None)
                m_toLock.push_back(mfc::sectorOf(block));
        } else if (known) {
            m_out.protection = std::max(m_out.protection, p);
        } else {
            m_out.protectionKnown = false;
        }
    }
    m_area += mfc::dataArea(data, first);
    if (++m_range < m_ranges.size())
        return readNextRange();
    bool found = false;
    const Bytes message = ndef::findTlvMessage(m_area, &found);
    if (m_resume)
        return afterLockedData(found, message);
    m_out.message = message;
    return found ? succeed() : fail(OSC_TR("MfcNdefJob", "No NDEF message on the tag."), "no_data");
}

JobNext Job::afterMad()
{
    const mfc::Mad mad = mfc::parseMad(m_mad1, m_mad2);
    if (m_request.kind == Kind::Read) {
        if (!mad.ok)
            return fail(mad.error, "invalid_data");
        ndefRanges(mad.ndefSectors);
        return readNextRange();
    }
    if (const Text blocker = mfc::madBlocker(mad, m_request.tagBlocks); !blocker.isEmpty())
        return fail(blocker, "not_possible");
    return read(State::CheckLock, mfc::trailerBlock(m_layout.sectors.front()), 1, mfc::ndefKeyA());
}

void Job::ndefRanges(const std::vector<int> &sectors)
{
    m_ranges.clear();
    m_range = 0;
    for (const int s : sectors) {
        const int first = mfc::firstBlock(s);
        const int count = mfc::blocksInSector(s);
        if (!m_ranges.empty() && m_ranges.back().block + m_ranges.back().count == first
            && m_ranges.back().count + count <= mfc::MaxBlocks)
            m_ranges.back().count += count;
        else
            m_ranges.push_back({first, count});
    }
}

JobNext Job::readNextRange()
{
    const Range r = m_ranges[m_range];
    const bool blank = m_mad1.empty();
    return read(blank ? State::CheckBlank : State::ReadNdef, r.block, r.count,
                blank ? mfc::transportKey() : mfc::ndefKeyA());
}

JobNext Job::checkBlank(int block, const Bytes &data)
{
    for (size_t i = 0; i + 16 <= data.size(); i += 16) {
        const int b = block + int(i / 16);
        if (mfc::isTrailer(b) && !mfc::writableWithKeyA(accessOf(data, i))) {
            //: %1 = sector number
            const Text error = OSC_TR("MfcNdefJob", "OmniSpool cannot format this tag: sector %1 is in use.");
            return fail(Text(error).arg(mfc::sectorOf(b)), "not_possible");
        }
    }
    return nextBlankRange();
}

JobNext Job::nextBlankRange()
{
    if (++m_range < m_ranges.size())
        return readNextRange();
    if (m_formatted.empty()) {
        return startWrites({{mfc::transportKey(), false}});
    }
    // An earlier run stopped before the MAD
    return findKeysB(m_formatted);
}

JobNext Job::onBlankAuthFailed()
{
    const Range r = m_ranges[m_range];
    const int first = mfc::sectorOf(r.block);
    const int last = mfc::sectorOf(r.block + r.count - 1);
    if (first != last) {
        // Again, sector by sector
        std::vector<Range> sectors;
        for (int s = first; s <= last; ++s)
            sectors.push_back({mfc::firstBlock(s), mfc::blocksInSector(s)});
        const auto at = m_ranges.erase(m_ranges.begin() + std::ptrdiff_t(m_range));
        m_ranges.insert(at, sectors.begin(), sectors.end());
        return readNextRange();
    }
    if (first == 0)
        return failNotBlank(first); // neither MAD nor transport key
    return read(State::CheckFormatted, mfc::trailerBlock(first), 1, first == 16 ? mfc::madKeyA() : mfc::ndefKeyA());
}

JobNext Job::checkFormatted(int sector, const Bytes &trailer)
{
    const Bytes access = accessOf(trailer);
    mfc::Protection current;
    if (mfc::protectionOf(access, &current) && current == mfc::Protection::Lock)
        return fail(lockedForGood(), "not_possible");
    if (!mfc::writableWithKeyB(access))
        return failNotBlank(sector);
    m_formatted.push_back(sector);
    return nextBlankRange();
}

JobNext Job::failNotBlank(int sector)
{
    //: %1 = sector number
    const Text error = OSC_TR("MfcNdefJob", "OmniSpool cannot format this tag: sector %1 has an unknown key.");
    return fail(Text(error).arg(sector), "not_possible");
}

JobNext Job::checkWritable(const Bytes &trailer)
{
    const Bytes access = accessOf(trailer);
    mfc::Protection current;
    if (mfc::protectionOf(access, &current) && current == mfc::Protection::Lock) {
        return locks() ? resumeLock() : fail(lockedForGood(), "not_possible");
    }
    if (!mfc::writableWithKeyB(access))
        return fail(OSC_TR("MfcNdefJob", "This tag is write-protected and cannot be written."),
                    "not_possible");
    std::vector<int> sectors = m_layout.sectors;
    sectors.push_back(0);
    if (!m_mad2.empty())
        sectors.push_back(16);
    return findKeysB(std::move(sectors));
}

// The same data again finishes the lock
JobNext Job::resumeLock()
{
    m_resume = true;
    m_writes.clear();
    m_sectors = 0;
    m_area.clear();
    ndefRanges(m_layout.sectors);
    return readNextRange();
}

JobNext Job::afterLockedData(bool found, const Bytes &message)
{
    // Other data stays as it is
    if (!found || message != m_request.message)
        return fail(lockedForGood(), "not_possible");
    return read(State::ReadMadLock, mfc::trailerBlock(0), 1, mfc::madKeyA());
}

JobNext Job::onMadTrailer(const Bytes &trailer)
{
    mfc::Protection p = mfc::Protection::None;
    if (!mfc::protectionOf(accessOf(trailer), &p) || p != mfc::Protection::Lock)
        m_toLock.push_back(m_madTrailer == 0 ? 0 : 16);
    if (m_madTrailer++ == 0 && !m_mad2.empty())
        return read(State::ReadMadLock, mfc::trailerBlock(16), 1, mfc::madKeyA());
    if (m_toLock.empty())
        return fail(lockedForGood(), "not_possible");
    std::vector<int> mad;
    for (const int s : m_toLock) {
        if (s == 0 || s == 16)
            mad.push_back(s);
    }
    if (mad.empty())
        return startWrites({{mfc::transportKey(), true}});
    return findKeysB(std::move(mad)); // their key B may differ
}

JobNext Job::findKeysB(std::vector<int> sectors)
{
    std::vector<Bytes> keys = m_request.keyBCandidates;
    keys.push_back(m_request.newKeyB);
    m_candidates = {mfc::transportKey()};
    for (const Bytes &k : keys) {
        if (k.size() == 6 && !contains(m_candidates, k))
            m_candidates.push_back(k);
    }
    m_keySectors = std::move(sectors);
    return tryNextKeyB();
}

JobNext Job::tryNextKeyB()
{
    return read(State::FindKeyB, mfc::trailerBlock(m_keySectors[m_keySector]), 1, m_candidates[m_candidate], true);
}

JobNext Job::onKeyB(bool accepted, const Bytes &trailer)
{
    const int sector = m_keySectors[m_keySector];
    if (!accepted && m_logins.refused(m_candidates.size())) {
        m_candidate = (m_candidate + 1) % m_candidates.size();
        return tryNextKeyB();
    }
    if (accepted && mfc::writableWithKeyB(accessOf(trailer))) {
        const Bytes &key = m_candidates[m_candidate];
        if (m_firstKey.empty())
            m_firstKey = key;
        if (m_passwordKey.empty() && key != mfc::transportKey())
            m_passwordKey = key;
    } else if ((sector == 0 && !m_mad1.empty()) || (sector == 16 && !m_mad2.empty())) {
        m_out.keptMad.push_back(sector); // other tools set their own key
    } else if (accepted) {
        return fail(OSC_TR("MfcNdefJob", "This tag is write-protected and cannot be written."),
                    "not_possible");
    } else {
        return fail(OSC_TR("MfcNdefJob", "The tag is protected with a password that is not known. Enter the tag "
                                         "password."),
                    "password_needed");
    }
    m_logins.restart();
    return ++m_keySector < m_keySectors.size() ? tryNextKeyB() : keysFound();
}

JobNext Job::keysFound()
{
    if (m_request.keepProtection && !m_passwordKey.empty()) {
        // Same key B again, data stays password protected
        m_out.protection = mfc::Protection::Password;
        m_writes = mfc::planNdef(m_request.tagBlocks, m_request.message, m_out.protection, m_passwordKey, nullptr);
    }
    for (const int sector : m_out.keptMad) {
        const Bytes &mad = sector == 0 ? m_mad1 : m_mad2;
        for (size_t i = m_writes.size(); i-- > 0;) {
            const mfc::Write &w = m_writes[i];
            if (mfc::sectorOf(w.block) != sector)
                continue;
            if (w.data.size() > 16 && w.data.compare(0, mad.size(), mad) != 0) {
                //: %1 = sector number
                const Text error = OSC_TR("MfcNdefJob", "OmniSpool cannot write this tag: a key of sector %1 "
                                                        "is not known.");
                return fail(Text(error).arg(sector), "not_possible");
            }
            m_writes.erase(m_writes.begin() + std::ptrdiff_t(i));
        }
    }
    std::vector<Key> keys;
    if (m_mad1.empty()) {
        keys.push_back({mfc::transportKey(), false}); // partly blank
        splitAtBlankSectors();
    }
    keys.push_back({m_firstKey, true});
    for (const Bytes &k : m_candidates)
        keys.push_back({k, true});
    return startWrites(keys);
}

// Blank sectors accept key B, then refuse writing
void Job::splitAtBlankSectors()
{
    std::vector<mfc::Write> parts;
    for (const mfc::Write &w : m_writes) {
        for (size_t i = 0; i < w.data.size() / 16; ++i) {
            const int block = w.block + int(i);
            if (i == 0
                || contains(m_formatted, mfc::sectorOf(block)) != contains(m_formatted, mfc::sectorOf(block - 1)))
                parts.push_back({block, {}});
            parts.back().data += w.data.substr(i * 16, 16);
        }
    }
    m_writes = std::move(parts);
}

JobNext Job::startWrites(const std::vector<Key> &keys)
{
    m_keys.clear();
    for (const Key &k : keys) {
        if (k.key.size() == 6 && !contains(m_keys, k))
            m_keys.push_back(k);
    }
    m_key = 0;
    m_tried = 0;
    m_logins.restart();
    m_repeated = false;
    m_write = 0;
    return writeNext();
}

bool Job::locks() const
{
    return m_request.kind == Kind::Write && !m_request.keepProtection && m_request.protection == mfc::Protection::Lock;
}

// Data is written and read back by now
JobNext Job::startLock()
{
    m_locking = true;
    m_writes.clear();
    for (mfc::Write &w : mfc::planTrailers(m_request.tagBlocks, mfc::Protection::Lock, {})) {
        const int sector = mfc::sectorOf(w.block);
        if (!contains(m_out.keptMad, sector) && (!m_resume || contains(m_toLock, sector)))
            m_writes.push_back(std::move(w));
    }
    std::vector<Key> keys;
    if (m_resume) { // the directory may hold another key
        keys.push_back({m_firstKey, true});
        for (const Bytes &k : m_candidates)
            keys.push_back({k, true});
    }
    keys.push_back({mfc::transportKey(), true});
    return startWrites(keys);
}

JobNext Job::writeNext()
{
    if (m_write >= m_writes.size()) {
        if (locks() && !m_locking)
            return startLock();
        if (!m_request.keepProtection)
            m_out.protection = m_request.protection;
        m_out.protectionKnown = true;
        return succeed();
    }
    const mfc::Write &w = m_writes[m_write];
    JsonObject cmd{{SP_KEY_CMD, jsonString(SP_CMD_MFC_WRITE)},
                   {SP_KEY_BLOCK, jsonNumber(w.block)},
                   {SP_KEY_DATA, jsonString(toHex(w.data))},
                   {SP_KEY_KEY, jsonString(toHex(m_keys[m_key].key))}};
    if (m_keys[m_key].b)
        jsonInsert(&cmd, SP_KEY_KEYB, jsonBool(true));
    return send(State::Write, std::move(cmd));
}

void Job::sent()
{
    m_written = true;
    m_lockSent = m_locking;
}

JobNext Job::writeFailed(const Text &error)
{
    if (!m_locking)
        return fail(error);
    // Resumed: sectors are locked from before
    if (!m_lockSent && !m_resume) {
        m_out.notLocked = true; // nothing is locked yet
        return fail(error);
    }
    m_out.lockIncomplete = true;
    //: %1 = sector number, %2 = reason
    const Text text = OSC_TR("MfcNdefJob", "The data is written completely, but locking stopped at sector %1: %2 "
                                           "Sectors locked before it stay locked for good, the others are still "
                                           "writable. The tag stays readable. Write the same data with the "
                                           "permanent lock again to finish it.");
    return fail(Text(text).arg(mfc::sectorOf(m_writes[m_write].block)).arg(error));
}

JobNext Job::failSectorKey(int sector)
{
    if (m_locking || !m_written)
        return writeFailed(OSC_TR("MfcNdefJob", "The sector does not accept the key."));
    //: %1 = sector number
    const Text error = OSC_TR("MfcNdefJob", "Sector %1 does not accept the key. The tag may be partly written; write it "
                                            "again.");
    return fail(Text(error).arg(sector));
}

bool Job::isWriting(int block) const
{
    const mfc::Write &w = m_writes[m_write];
    return block >= w.block && size_t(block - w.block) < w.data.size() / 16;
}

JobNext Job::onWriteAuthFailed(int block)
{
    // Sectors before the failed one are written
    mfc::Write &w = m_writes[m_write];
    if (block > w.block) {
        m_tried = 0;
        m_logins.restart();
    }
    mfc::startAt(&w, block);
    // Another key may log in without writing
    if (m_logins.refused())
        return writeNext();
    m_logins.restart();
    // Every sector tries all keys, sectors may differ
    m_key = (m_key + 1) % m_keys.size();
    return ++m_tried < m_keys.size() ? writeNext() : failSectorKey(mfc::sectorOf(block));
}

JobNext Job::writeAgain(int block)
{
    m_repeated = true;
    m_key = 0;
    m_tried = 0;
    m_logins.restart();
    const auto at = m_writes.begin() + std::ptrdiff_t(m_write);
    std::vector<mfc::Write> parts{std::move(*at)};
    mfc::startAt(&parts.back(), std::max(parts.back().block, mfc::firstBlock(mfc::sectorOf(std::max(block, 0)))));
    // The sectors behind it keep their old key
    for (mfc::Write rest = parts.back(); mfc::startAt(&rest, mfc::trailerBlock(mfc::sectorOf(rest.block)) + 1)
                                         && !rest.data.empty();) {
        parts.back().data.resize(parts.back().data.size() - rest.data.size());
        parts.push_back(rest);
        if (block >= 0)
            break; // else any of them may
    }
    const mfc::Write w = parts.front();
    m_writes.insert(m_writes.erase(at), parts.begin(), parts.end());
    // Stored after all: its new key B fits
    const Key stored{w.data.substr(w.data.size() - 6), true};
    if (mfc::isTrailer(w.block + int(w.data.size() / 16) - 1) && !contains(m_keys, stored))
        m_keys.push_back(stored);
    JobNext next = writeNext();
    if (m_replyCode == SP_ERR_TAG_LOST) // or it is gone
        jsonInsert(&next.command, SP_KEY_TIMEOUT, jsonNumber(type5::SlipMs));
    return next;
}

JobNext Job::fail(const Text &error, const std::string &code)
{
    m_state = State::Idle;
    m_out.error = error;
    m_out.code = m_written              ? SP_ERR_WRITE_FAILED
                 : !code.empty()        ? code
                 : !m_replyCode.empty() ? m_replyCode
                                        : code::Failed;
    JobNext next;
    next.log = std::exchange(m_log, {});
    next.error = error;
    next.code = m_out.code;
    return next;
}

JobNext Job::succeed()
{
    m_state = State::Idle;
    m_out.ok = true;
    JobNext next;
    next.kind = JobNext::Kind::Finished;
    next.log = std::exchange(m_log, {});
    return next;
}

} // namespace osc::mfcndef

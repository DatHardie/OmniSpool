#include "OscMfcReset.h"
#include "OscFeatures.h"

#include "OscGate.h"
#include "OscMfc.h"
#include "OscProtocol.h"
#include "OscStrings.h"
#include "OscType5.h"

#include <utility>

namespace osc::mfcreset {

namespace {

constexpr int CloneMs = 300; // for the tag, per command; osc::Repeat leaves it

bool validKeys(const std::vector<std::vector<Bytes>> &keys, int sectors, bool allowEmpty)
{
    if (keys.size() != size_t(sectors))
        return false;
    for (const std::vector<Bytes> &list : keys) {
        if (list.empty() && !allowEmpty)
            return false;
        for (const Bytes &key : list) {
            if (key.size() != 6)
                return false;
        }
    }
    return true;
}

// The trailer, read with key A
bool isTransport(const Reply &reply)
{
    const Bytes trailer = looseHex(stringAt(reply.message, SP_KEY_DATA));
    const Bytes ff = mfc::transportKey();
    return reply.isOk() && trailer.size() >= 16
           && trailer.compare(6, 10, mfc::transportTrailer(ff, ff), 6, 10) == 0;
}

} // namespace

JobNext Job::start(Request request)
{
    m_written = false;
    m_code.clear();
    const int sectors = request.tagBlocks > 0 ? mfc::sectorCount(request.tagBlocks) : 0;
    if (request.uid.empty() || sectors <= 0 || !validKeys(request.keysA, sectors, false)
        || !validKeys(request.keysB, sectors, true)
        || (!request.trailers.empty() && request.trailers.size() != size_t(sectors)))
        return fail(OSC_TR("MfcResetJob", "Invalid reset request (UID or keys)."));
    m_request = std::move(request);
    m_sector = 0;
    m_logins.restart();
    JobNext next = startSector();
    next.total = sectors;
    return next;
}

JobNext Job::send(State state, JsonObject command)
{
    m_state = state;
    JobNext next;
    next.kind = JobNext::Kind::Send;
    next.command = std::move(command);
    jsonInsert(&next.command, SP_KEY_UID, jsonString(m_request.uid));
    // Lifted: end before the original lies there
    if (m_request.isClone)
        jsonInsert(&next.command, SP_KEY_TIMEOUT, jsonNumber(CloneMs));
    // Refused keys are tried in turn
    next.quiet = {SP_ERR_AUTH_FAILED, SP_ERR_WRITE_FAILED, SP_ERR_TAG_LOST, SP_ERR_VERIFY_FAILED};
    if (m_request.isClone) // probe() follows
        next.quiet.push_back(SP_ERR_NO_TAG);
    next.step = stepText(state);
    return next;
}

Text Job::stepText(State state) const
{
#if OSC_FEATURE_STEP_TEXTS
    switch (state) {
    case State::Trailer: {
        //: %1 = sector, %2 = key number, %3 = number of keys
        const Text text = OSC_TR("MfcResetJob", "Sector %1: reset keys and access bits with key A %2 of %3");
        return Text(text).arg(m_sector).arg(m_keyA + 1).arg(m_request.keysA[size_t(m_sector)].size());
    }
    case State::Bits: {
        //: %1 = sector, %2 = key number, %3 = number of keys
        const Text text = OSC_TR("MfcResetJob", "Sector %1: reset the access bits with key B %2 of %3");
        return Text(text).arg(m_sector).arg(m_keyB + 1).arg(m_request.keysB[size_t(m_sector)].size());
    }
    case State::Unlock:
        //: %1 = sector
        return OSC_TR("MfcResetJob", "Sector %1: reset the keys").arg(m_sector);
    case State::Data:
        //: %1 = sector
        return OSC_TR("MfcResetJob", "Sector %1: clear the data blocks").arg(m_sector);
    case State::Look:
    case State::Check:
        //: %1 = sector
        return OSC_TR("MfcResetJob", "Sector %1: check the transport state").arg(m_sector);
    case State::Present:
    case State::Probe:
        return OSC_TR("MfcResetJob", "Check whether the tag is still on the reader");
    case State::Idle:
        break;
    }
    return {};
#else
    (void)state;
    return {};
#endif
}

JobNext Job::write(State state, int block, const Bytes &data, const Bytes &key, bool keyB)
{
    JsonObject cmd{{SP_KEY_CMD, jsonString(SP_CMD_MFC_WRITE)},
                   {SP_KEY_BLOCK, jsonNumber(block)},
                   {SP_KEY_DATA, jsonString(toHex(data))},
                   {SP_KEY_KEY, jsonString(toHex(key))}};
    if (keyB)
        jsonInsert(&cmd, SP_KEY_KEYB, jsonBool(true));
    m_repeated = m_wasProbed = false;
    return send(state, std::move(cmd));
}

JobNext Job::again(bool repeated)
{
    const bool wasProbed = m_wasProbed;
    JobNext next = m_state == State::Trailer  ? writeTrailer()
                   : m_state == State::Bits   ? writeKeyB()
                   : m_state == State::Unlock ? writeKeys()
                   : m_state == State::Data   ? writeDataBlocks()
                                              : readTrailer(m_state);
    m_repeated = repeated;
    m_wasProbed = wasProbed;
    return next;
}

// Its original looks alike, but refuses block 0
JobNext Job::probe()
{
    const std::vector<Bytes> &keysA = m_request.keysA.front();
    const bool isOpen = m_sector > 0 || m_probeKey >= keysA.size(); // sector 0 is reset
    mfcreset::Request clone;
    clone.uid = m_request.uid;
    clone.keysA = {{isOpen ? mfc::transportKey() : keysA[m_probeKey]}};
    JobNext next = send(State::Probe, gate::block0Probe(clone));
    clone.wipeKeys();
    return next;
}

JobNext Job::onProbe(const Reply &reply)
{
    const gate::Block0 block0 = gate::block0Answer(reply, &m_logins);
    if (block0 == gate::Block0::Again)
        return probe();
    if (reply.code() == SP_ERR_AUTH_FAILED && m_sector == 0 && m_probeKey < m_request.keysA.front().size()) {
        ++m_probeKey;
        return probe();
    }
    m_state = m_probed;
    if (block0 == gate::Block0::Writable)
        return again(m_repeated || m_gone.code() == SP_ERR_TAG_LOST);
    const Text error = errorText(m_gone.message);
    return m_state == State::Check ? fail(error) : failChecked(error);
}

JobNext Job::readTrailer(State state)
{
    m_wasProbed = false;
    return send(state, {{SP_KEY_CMD, jsonString(SP_CMD_MFC_READ)},
                        {SP_KEY_BLOCK, jsonNumber(mfc::trailerBlock(m_sector))},
                        {SP_KEY_COUNT, jsonNumber(1)},
                        {SP_KEY_KEY, jsonString(toHex(mfc::transportKey()))}});
}

TrailerWrite Job::trailerWrite() const
{
    return m_request.trailers.empty() ? TrailerWrite::KeyA : m_request.trailers[size_t(m_sector)];
}

// Fewest trailer writes: each risks the sector
JobNext Job::startSector()
{
    m_keyA = 0;
    m_keyB = 0;
    m_unsure = false;
    switch (trailerWrite()) {
    case TrailerWrite::Keep:
        return writeDataBlocks();
    case TrailerWrite::KeyB:
    case TrailerWrite::KeyBThenKeyA:
        return writeKeyB();
    case TrailerWrite::KeyA:
        break;
    }
    return writeTrailer();
}

// Works when the access bits allow key A
JobNext Job::writeTrailer()
{
    const Bytes ff = mfc::transportKey();
    return write(State::Trailer, mfc::trailerBlock(m_sector), mfc::transportTrailer(ff, ff),
                 m_request.keysA[size_t(m_sector)][m_keyA]);
}

JobNext Job::writeDataBlocks()
{
    // Block 0 holds the UID
    const int first = mfc::firstBlock(m_sector) + (m_sector == 0 ? 1 : 0);
    const int count = mfc::trailerBlock(m_sector) - first;
    return write(State::Data, first, Bytes(size_t(count) * 16, '\0'), mfc::transportKey());
}

// KeyB: whole transport trailer; else only the bits
JobNext Job::writeKeyB()
{
    const std::vector<Bytes> &keysB = m_request.keysB[size_t(m_sector)];
    if (m_keyB >= keysB.size())
        return fail(notAcceptedText());
    const Bytes &keyB = keysB[m_keyB];
    const Bytes ff = mfc::transportKey();
    const Bytes data = trailerWrite() == TrailerWrite::KeyB
                           ? mfc::transportTrailer(ff, ff)
                           : mfc::transportTrailer(m_request.keysA[size_t(m_sector)][m_keyA], keyB);
    return write(State::Bits, mfc::trailerBlock(m_sector), data, keyB, true);
}

// After writeKeyB() set the bits
JobNext Job::writeKeys()
{
    const Bytes ff = mfc::transportKey();
    return write(State::Unlock, mfc::trailerBlock(m_sector), mfc::transportTrailer(ff, ff),
                 m_request.keysA[size_t(m_sector)][m_keyA]);
}

JobNext Job::nextKeyB(const Reply &last)
{
    m_unsure = false;
    ++m_keyB;
    return tryKeyB(last);
}

// Key B may change access bits (Bambu 878787)
JobNext Job::tryKeyB(const Reply &last)
{
    if (m_keyB >= m_request.keysB[size_t(m_sector)].size()) {
        if (maybeWritten(last.code())) // the key opened the sector
            return failChecked(errorText(last.message));
        //: %1 = sector number
        const Text error = OSC_TR("MfcResetJob", "Sector %1: the key for changing the protection is not known. A tag "
                                                 "never returns it; it has to come from saved tag data.");
        return failChecked(Text(error).arg(m_sector));
    }
    return writeKeyB();
}

JobNext Job::reply(const Reply &reply)
{
    if (m_state == State::Probe)
        return onProbe(reply);
    const bool ok = reply.isOk();
    const std::string code = reply.code();
    const bool authFailed = code == SP_ERR_AUTH_FAILED;
    const bool writes = m_state == State::Data || (m_state > State::Idle && m_state < State::Look);
    const bool writeFailed = writes && maybeWritten(code);
    if (m_state != State::Idle && m_state != State::Present) {
        m_code = code;
        // Refused keys and a missing tag change nothing
        m_written = m_written || !(authFailed || notSentToTag(code) || code == SP_ERR_BUSY);
    }
    const bool readFailed = code == SP_ERR_READ_FAILED && (m_state == State::Look || m_state == State::Check);
    if ((authFailed || readFailed) && m_state != State::Idle && m_state != State::Present && m_logins.refused())
        return again(m_repeated);
    m_logins.restart();
    if (m_request.isClone && !m_wasProbed && (code == SP_ERR_NO_TAG || code == SP_ERR_TAG_LOST)
        && m_state != State::Idle && m_state != State::Present) {
        m_gone = reply;
        if (writeFailed)
            m_refusal = reply;
        m_probed = m_state;
        m_probeKey = 0;
        m_wasProbed = true;
        return probe();
    }
    // A lost answer is no refusal
    if (writeFailed) {
        m_refusal = reply;
        const bool isLost = code == SP_ERR_TAG_LOST;
        if (!m_repeated && !(isLost && m_request.isClone)) {
            JobNext next = again(true);
            if (isLost) // or it is gone
                jsonInsert(&next.command, SP_KEY_TIMEOUT, jsonNumber(type5::AgainMs));
            return next;
        }
        if (isLost)
            return failChecked(errorText(reply.message));
    }

    switch (m_state) {
    case State::Idle:
        break; // no command is out
    case State::Trailer:
        if (ok)
            return writeDataBlocks();
        if (authFailed && ++m_keyA < m_request.keysA[size_t(m_sector)].size())
            return writeTrailer();
        if (authFailed) {
            //: %1 = sector number
            const Text error = OSC_TR("MfcResetJob", "Sector %1 opens with none of the known keys A.");
            return failChecked(Text(error).arg(m_sector));
        }
        if (writeFailed && m_request.keysB[size_t(m_sector)].empty())
            return readTrailer(State::Look);
        if (writeFailed) {
            m_keyB = 0;
            return tryKeyB(reply);
        }
        return failChecked(errorText(reply.message));
    case State::Bits:
        if (ok && trailerWrite() == TrailerWrite::KeyB)
            return writeDataBlocks();
        if (ok)
            return writeKeys();
        if ((authFailed || writeFailed) && m_repeated) {
            m_unsure = true; // the next write shows it
            return trailerWrite() == TrailerWrite::KeyB ? writeDataBlocks() : writeKeys();
        }
        return authFailed ? nextKeyB(reply) : failChecked(errorText(reply.message));
    case State::Unlock:
        if (ok || (authFailed && m_repeated)) // stored: key A is new
            return writeDataBlocks();
        if (m_unsure && authFailed)
            return nextKeyB(m_refusal);
        return writeFailed ? readTrailer(State::Look) : failChecked(errorText(reply.message));
    case State::Look: // the second write may be stored
        if (isTransport(reply))
            return writeDataBlocks();
        // Other failures tell nothing about the trailer
        return m_unsure && (ok || authFailed) ? nextKeyB(m_refusal) : failChecked(errorText(m_refusal.message));
    case State::Data:
        if (m_unsure && authFailed)
            return nextKeyB(m_refusal);
        if (!ok)
            return failChecked(errorText(reply.message));
        return readTrailer(State::Check);
    case State::Check: {
        if (!ok)
            return fail(errorText(reply.message));
        if (!isTransport(reply)) {
            //: %1 = sector number
            const Text error = OSC_TR("MfcResetJob", "Sector %1 does not read back in the transport state.");
            return fail(Text(error).arg(m_sector));
        }
        const int sectors = mfc::sectorCount(m_request.tagBlocks);
        ++m_sector;
        JobNext next;
        if (m_sector < sectors) {
            next = startSector();
        } else {
            m_state = State::Idle;
            next.kind = JobNext::Kind::Finished;
        }
        next.done = m_sector;
        next.total = sectors;
        return next;
    }
    case State::Probe: // answered above
        break;
    case State::Present: {
        if (ok && equalNoCase(stringAt(reply.message, SP_KEY_UID), m_request.uid))
            return fail(m_pendingError);
        m_code = ok ? SP_ERR_TAG_MISMATCH : code;
        if (code == SP_ERR_SEVERAL_TAGS || code == SP_ERR_NO_READER || code == SP_ERR_BUSY)
            return fail(errorText(reply.message));
        //: %1 = tag UID
        const Text error = OSC_TR("MfcResetJob", "Tag %1 was removed during the reset.");
        return fail(Text(error).arg(m_request.uid));
    }
    }
    return {};
}

JobNext Job::notSent()
{
    if (m_state == State::Idle)
        return {}; // no command is out
    m_code = SP_ERR_BUSY;
    return fail(notAcceptedText());
}

JobNext Job::noAnswer()
{
    if (m_state == State::Idle)
        return {}; // no command is out
    // Select and probe write nothing
    m_written = m_written || (m_state != State::Present && m_state != State::Probe);
    m_code = code::NoAnswer;
    return fail(noAnswerText());
}

void Request::wipeKeys()
{
    for (std::vector<std::vector<Bytes>> *keys : {&keysA, &keysB}) {
        for (std::vector<Bytes> &sector : *keys)
            wipe(&sector);
    }
}

JobNext Job::failChecked(const Text &error)
{
    m_pendingError = error;
    return send(State::Present, {{SP_KEY_CMD, jsonString(SP_CMD_SELECT)}});
}

JobNext Job::fail(const Text &error)
{
    m_state = State::Idle;
    JobNext next;
    next.error = error;
    next.code = m_written ? SP_ERR_WRITE_FAILED : m_code;
    return next;
}

} // namespace osc::mfcreset

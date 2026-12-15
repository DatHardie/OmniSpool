#include "mfcndefjob.h"

#include "ndef.h"
#include "protocol.h"
#include "readerconnection.h"

#include <QTimer>

using namespace Qt::StringLiterals;

namespace {

const QString ActionId = QStringLiteral("mfcndef");
constexpr int MaxBlocks = 64; // mfcread/mfcwrite limit, PROTOCOL.md

QString errorText(const QJsonObject &response)
{
    return ReaderConnection::errorText(response);
}

int responseBlock(const QJsonObject &response)
{
    return response.value(proto::str(SP_KEY_BLOCK)).toInt(-1);
}

} // namespace

MfcNdefJob::MfcNdefJob(ReaderConnection *connection, QObject *parent)
    : QObject(parent)
    , m_connection(connection)
{
    connect(m_connection, &ReaderConnection::actionFinished, this, &MfcNdefJob::onActionFinished);
    connect(m_connection, &ReaderConnection::busyChanged, this, &MfcNdefJob::onBusyChanged);
}

bool MfcNdefJob::start(const Request &request, QString *error)
{
    if (isRunning()) {
        *error = tr("Another MIFARE Classic action is still running.");
        return false;
    }
    m_request = request;
    m_layout = mfc::ndefLayout(request.tagBlocks);
    m_mad1.clear();
    m_mad2.clear();
    m_ranges.clear();
    m_area.clear();
    m_writes.clear();
    m_protectionKnown = false;
    m_protection = mfc::Protection::None;
    m_formatted.clear();
    m_firstKey.clear();
    m_passwordKey.clear();
    m_locking = false;
    m_lockIncomplete = false;
    m_replyCode.clear();
    m_errorCode.clear();
    m_written = false;
    m_keptMad.clear();
    if (!m_layout.isValid()) {
        *error = tr("NDEF needs a MIFARE Classic 1K or 4K tag.");
        return false;
    }
    if (request.kind == Kind::Write) {
        // Lock: everything first, final trailers in startLock()
        const mfc::Protection first = request.keepProtection
                                              || request.protection == mfc::Protection::Lock
                                          ? mfc::Protection::None
                                          : request.protection;
        m_writes = mfc::planNdef(request.tagBlocks, request.message, first, request.newKeyB, error);
    } else if (request.kind == Kind::Protect) {
        m_writes = mfc::planTrailers(request.tagBlocks, request.protection, request.newKeyB);
        if (m_writes.isEmpty())
            *error = tr("Key B must have 6 bytes.");
    }
    if (request.kind != Kind::Read && m_writes.isEmpty())
        return false;
    m_process = m_connection->processes()->begin(description());
    if (!read(State::ReadMad, 1, 2, mfc::madKeyA())) {
        m_connection->processes()->end(m_process);
        *error = tr("The reader did not accept the command.");
        return false;
    }
    return true;
}

QString MfcNdefJob::description() const
{
    switch (m_request.kind) {
    case Kind::Read:
        return tr("Read MIFARE Classic tag");
    case Kind::Write:
        return tr("Write MIFARE Classic tag");
    case Kind::Protect:
        return tr("Change MIFARE Classic protection");
    }
    return {};
}

bool MfcNdefJob::send(State state, const QJsonObject &command)
{
    QJsonObject cmd = command;
    if (!m_request.uid.isEmpty())
        cmd.insert(proto::str(SP_KEY_UID), m_request.uid);
    m_state = state;
    ++m_step;
    m_answered = false;
    m_connection->processes()->setStep(m_process, stepText(state, cmd));
    // Every state reports auth_failed itself
    if (m_connection->startAction(ActionId, description(), cmd, 0,
                                  {proto::str(SP_ERR_AUTH_FAILED)}))
        return true;
    m_state = State::Idle;
    return false;
}

QString MfcNdefJob::stepText(State state, const QJsonObject &command) const
{
    const int block = command.value(proto::str(SP_KEY_BLOCK)).toInt();
    const int count = state == State::Write
                        ? int(command.value(proto::str(SP_KEY_DATA)).toString().size() / 32)
                        : command.value(proto::str(SP_KEY_COUNT)).toInt();
    const int first = mfc::sectorOf(block);
    const int last = mfc::sectorOf(block + qMax(count, 1) - 1);
    //: %1 = first sector, %2 = last sector
    QString sectors = tr("Sectors %1–%2").arg(first).arg(last);
    if (first == last) {
        //: %1 = sector
        sectors = tr("Sector %1").arg(first);
    }
    switch (state) {
    case State::ReadMad:
        return tr("Read the application directory (MAD)");
    case State::ReadMad2:
        return tr("Read the second application directory (MAD2)");
    case State::CheckBlank:
        //: %1 = "Sector 1" or "Sectors 1–15"
        return tr("%1: check whether the tag is blank").arg(sectors);
    case State::CheckFormatted:
        //: %1 = "Sector 1" or "Sectors 1–15"
        return tr("%1: check the format").arg(sectors);
    case State::ReadNdef:
        //: %1 = "Sector 1" or "Sectors 1–15"
        return tr("%1: read the NDEF data").arg(sectors);
    case State::CheckLock:
        return tr("Read the access bits");
    case State::FindKeyB:
        //: %1 = key number, %2 = number of keys
        return tr("Find key B: try key %1 of %2").arg(m_candidate + 1).arg(m_candidates.size());
    case State::Write:
        //: %1 = "Sector 1" or "Sectors 1–15"
        return m_locking ? tr("%1: lock").arg(sectors) : tr("%1: write").arg(sectors);
    case State::Idle:
        break;
    }
    return {};
}

bool MfcNdefJob::read(State state, int block, int count, const QByteArray &key, bool keyB)
{
    QJsonObject cmd{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_MFC_READ)},
                    {proto::str(SP_KEY_BLOCK), block},
                    {proto::str(SP_KEY_COUNT), count},
                    {proto::str(SP_KEY_KEY), QString::fromLatin1(key.toHex().toUpper())}};
    if (keyB)
        cmd.insert(proto::str(SP_KEY_KEYB), true);
    return send(state, cmd);
}

void MfcNdefJob::onBusyChanged(bool busy)
{
    if (busy || m_state == State::Idle)
        return;
    // Timeout or close: no reply follows
    const int step = m_step;
    QTimer::singleShot(0, this, [this, step] {
        if (m_state == State::Idle || m_step != step || m_answered)
            return;
        m_replyCode = u"no_answer"_s;
        writeFailed(tr("The reader did not answer."));
    });
}

void MfcNdefJob::onActionFinished(const QString &actionId, const QJsonObject &response)
{
    if (actionId != ActionId || m_state == State::Idle)
        return;
    m_answered = true;
    const bool ok = response.value(proto::str(SP_KEY_STATUS)).toString() == proto::str(SP_ST_OK);
    m_replyCode = ReaderConnection::errorCode(response);
    const bool authFailed = m_replyCode == proto::str(SP_ERR_AUTH_FAILED);
    const QByteArray data = QByteArray::fromHex(response.value(proto::str(SP_KEY_DATA)).toString().toLatin1());

    switch (m_state) {
    case State::Idle:
        return;
    case State::ReadMad:
        if (ok) {
            m_mad1 = data;
            if (m_request.tagBlocks == 256) {
                if (!read(State::ReadMad2, 64, 3, mfc::madKeyA()))
                    fail(tr("The reader did not accept the command."), u"busy"_s);
            } else {
                afterMad();
            }
        } else if (authFailed && m_request.kind == Kind::Write) {
            emit logMessage(tr("No MAD found, checking for a blank tag."));
            for (int b = 0; b < m_request.tagBlocks; b += MaxBlocks)
                m_ranges.append({b, qMin(MaxBlocks, m_request.tagBlocks - b)});
            m_range = 0;
            readNextRange();
        } else if (authFailed) {
            fail(tr("The tag is not NDEF formatted (the MAD key was not accepted)."), u"no_data"_s);
        } else {
            fail(errorText(response));
        }
        return;
    case State::ReadMad2:
        if (!ok) {
            fail(authFailed ? tr("MAD2 (sector 16) does not accept the MAD key.") : errorText(response));
            return;
        }
        m_mad2 = data;
        afterMad();
        return;
    case State::CheckBlank:
        if (ok)
            checkBlank(m_ranges.at(m_range).block, data);
        else if (authFailed)
            onBlankAuthFailed();
        else
            fail(errorText(response));
        return;
    case State::CheckFormatted: {
        const int sector = mfc::sectorOf(m_ranges.at(m_range).block);
        if (ok)
            checkFormatted(sector, data.left(16));
        else if (authFailed)
            failNotBlank(sector);
        else
            fail(errorText(response));
        return;
    }
    case State::ReadNdef: {
        if (!ok) {
            const int block = responseBlock(response);
            if (!authFailed)
                fail(errorText(response));
            else if (block >= 0)
                fail(tr("Sector %1 does not accept the NDEF key.").arg(mfc::sectorOf(block)));
            else
                fail(tr("An NDEF sector does not accept the NDEF key."));
            return;
        }
        // The strongest one counts, sectors may differ
        if (m_range == 0)
            m_protectionKnown = true;
        for (qsizetype i = 0; i + 16 <= data.size(); i += 16) {
            mfc::Protection p = mfc::Protection::None;
            if (!mfc::isTrailer(m_ranges.at(m_range).block + int(i / 16)))
                continue;
            if (mfc::protectionOf(data.mid(i + 6, 3), &p))
                m_protection = qMax(m_protection, p);
            else
                m_protectionKnown = false;
        }
        m_area.append(mfc::dataArea(data, m_ranges.at(m_range).block));
        ++m_range;
        if (m_range < m_ranges.size()) {
            readNextRange();
        } else {
            bool found = false;
            const QByteArray message = ndef::findTlvMessage(m_area, &found);
            if (found)
                succeed(message);
            else
                fail(tr("No NDEF message on the tag."), u"no_data"_s);
        }
        return;
    }
    case State::CheckLock:
        if (!ok) {
            fail(authFailed ? tr("The NDEF sectors do not accept the NDEF key A.") : errorText(response));
            return;
        }
        checkWritable(data.left(16));
        return;
    case State::FindKeyB:
        if (ok || authFailed)
            onKeyB(ok, data.left(16));
        else
            fail(errorText(response));
        return;
    case State::Write:
        if (ok) {
            ++m_write;
            m_key = 0;
            m_tried = 0;
            writeNext();
        } else if (authFailed && responseBlock(response) >= 0) {
            onWriteAuthFailed(responseBlock(response));
        } else {
            writeFailed(errorText(response));
        }
        return;
    }
}

void MfcNdefJob::afterMad()
{
    const mfc::Mad mad = mfc::parseMad(m_mad1, m_mad2);
    if (!mad.ok) {
        fail(mad.error, m_request.kind == Kind::Read ? u"invalid_data"_s : u"not_possible"_s);
        return;
    }
    if (m_request.kind == Kind::Read) {
        for (int s : mad.ndefSectors) {
            const int first = mfc::firstBlock(s);
            const int count = mfc::blocksInSector(s);
            if (!m_ranges.isEmpty() && m_ranges.last().block + m_ranges.last().count == first
                && m_ranges.last().count + count <= MaxBlocks)
                m_ranges.last().count += count;
            else
                m_ranges.append({first, count});
        }
        m_range = 0;
        readNextRange();
        return;
    }
    if (mad.otherApplications) {
        fail(tr("The MAD lists other applications. OmniSpool does not overwrite them."), u"not_possible"_s);
        return;
    }
    if (mad.ndefSectors != m_layout.sectors) {
        fail(tr("The tag uses a different NDEF sector layout. OmniSpool needs every sector "
                "for NDEF."),
             u"not_possible"_s);
        return;
    }
    if (!read(State::CheckLock, mfc::trailerBlock(m_layout.sectors.first()), 1, mfc::ndefKeyA()))
        fail(tr("The reader did not accept the command."), u"busy"_s);
}

void MfcNdefJob::readNextRange()
{
    const Range r = m_ranges.at(m_range);
    const bool blank = m_mad1.isEmpty();
    const State state = blank ? State::CheckBlank : State::ReadNdef;
    if (!read(state, r.block, r.count, blank ? mfc::transportKey() : mfc::ndefKeyA()))
        fail(tr("The reader did not accept the command."), u"busy"_s);
}

void MfcNdefJob::checkBlank(int block, const QByteArray &data)
{
    for (qsizetype i = 0; i + 16 <= data.size(); i += 16) {
        const int b = block + int(i / 16);
        if (mfc::isTrailer(b) && !mfc::writableWithKeyA(data.mid(i + 6, 3))) {
            //: %1 = sector number
            fail(tr("Sector %1 is not in transport configuration; OmniSpool cannot format it.")
                     .arg(mfc::sectorOf(b)),
                 u"not_possible"_s);
            return;
        }
    }
    nextBlankRange();
}

void MfcNdefJob::nextBlankRange()
{
    ++m_range;
    if (m_range < m_ranges.size()) {
        readNextRange();
        return;
    }
    if (m_formatted.isEmpty()) {
        emit logMessage(tr("Blank tag, formatting it for NDEF."));
        startWrites({{mfc::transportKey(), false}});
        return;
    }
    // An earlier run stopped before the MAD
    emit logMessage(tr("The tag is only partly formatted; writing it completely."));
    findKeysB(m_formatted);
}

void MfcNdefJob::onBlankAuthFailed()
{
    const Range r = m_ranges.at(m_range);
    const int first = mfc::sectorOf(r.block);
    const int last = mfc::sectorOf(r.block + r.count - 1);
    if (first != last) {
        // Again, sector by sector
        m_ranges.removeAt(m_range);
        for (int s = last; s >= first; --s)
            m_ranges.insert(m_range, {mfc::firstBlock(s), mfc::blocksInSector(s)});
        readNextRange();
        return;
    }
    if (first == 0) {
        failNotBlank(first); // neither MAD nor transport key
        return;
    }
    if (!read(State::CheckFormatted, mfc::trailerBlock(first), 1,
              first == 16 ? mfc::madKeyA() : mfc::ndefKeyA()))
        fail(tr("The reader did not accept the command."), u"busy"_s);
}

void MfcNdefJob::checkFormatted(int sector, const QByteArray &trailer)
{
    const QByteArray access = trailer.mid(6, 3);
    mfc::Protection current;
    if (mfc::protectionOf(access, &current) && current == mfc::Protection::Lock) {
        fail(tr("The tag is locked (read-only) for good."), u"not_possible"_s);
        return;
    }
    if (!mfc::writableWithKeyB(access)) {
        failNotBlank(sector);
        return;
    }
    m_formatted.append(sector);
    nextBlankRange();
}

void MfcNdefJob::failNotBlank(int sector)
{
    //: %1 = sector number
    fail(tr("The tag is neither blank nor NDEF formatted: sector %1 does not accept the "
            "transport key.")
             .arg(sector),
         u"not_possible"_s);
}

void MfcNdefJob::checkWritable(const QByteArray &trailer)
{
    const QByteArray access = trailer.mid(6, 3);
    mfc::Protection current;
    if (mfc::protectionOf(access, &current) && current == mfc::Protection::Lock) {
        fail(tr("The tag is locked (read-only) for good."), u"not_possible"_s);
        return;
    }
    if (!mfc::writableWithKeyB(access)) {
        fail(tr("The access bits of the NDEF sectors do not allow writing with key B."),
             u"not_possible"_s);
        return;
    }
    QList<int> sectors = m_layout.sectors;
    sectors.append(0);
    if (!m_mad2.isEmpty())
        sectors.append(16);
    findKeysB(sectors);
}

void MfcNdefJob::findKeysB(const QList<int> &sectors)
{
    m_candidates = {mfc::transportKey()};
    for (const QByteArray &k : m_request.keyBCandidates + QList<QByteArray>{m_request.newKeyB}) {
        if (k.size() == 6 && !m_candidates.contains(k))
            m_candidates.append(k);
    }
    m_keySectors = sectors;
    m_keySector = 0;
    m_candidate = 0;
    m_tried = 0;
    tryNextKeyB();
}

void MfcNdefJob::tryNextKeyB()
{
    if (!read(State::FindKeyB, mfc::trailerBlock(m_keySectors.at(m_keySector)), 1,
              m_candidates.at(m_candidate), true))
        fail(tr("The reader did not accept the command."), u"busy"_s);
}

void MfcNdefJob::onKeyB(bool accepted, const QByteArray &trailer)
{
    const int sector = m_keySectors.at(m_keySector);
    if (!accepted && ++m_tried < m_candidates.size()) {
        m_candidate = (m_candidate + 1) % int(m_candidates.size());
        tryNextKeyB();
        return;
    }
    const bool usable = accepted && mfc::writableWithKeyB(trailer.mid(6, 3));
    if (usable) {
        const QByteArray &key = m_candidates.at(m_candidate);
        if (m_firstKey.isEmpty())
            m_firstKey = key;
        if (m_passwordKey.isEmpty() && key != mfc::transportKey())
            m_passwordKey = key;
    } else if ((sector == 0 && !m_mad1.isEmpty()) || (sector == 16 && !m_mad2.isEmpty())) {
        m_keptMad.append(sector); // other tools set their own key
    } else if (accepted) {
        fail(tr("The access bits of the NDEF sectors do not allow writing with key B."),
             u"not_possible"_s);
        return;
    } else {
        fail(tr("The tag is protected with a password that is not known. Enter the tag "
                "password."),
             u"password_needed"_s);
        return;
    }
    m_tried = 0;
    if (++m_keySector < m_keySectors.size())
        tryNextKeyB();
    else
        keysFound();
}

void MfcNdefJob::keysFound()
{
    emit logMessage(tr("Key B found."));
    if (m_request.keepProtection && !m_passwordKey.isEmpty()) {
        // Same key B again, data stays password protected
        m_protection = mfc::Protection::Password;
        m_writes = mfc::planNdef(m_request.tagBlocks, m_request.message, m_protection, m_passwordKey,
                                 nullptr);
    }
    for (const int sector : std::as_const(m_keptMad)) {
        const QByteArray &mad = sector == 0 ? m_mad1 : m_mad2;
        for (qsizetype i = m_writes.size() - 1; i >= 0; --i) {
            const mfc::Write &w = m_writes.at(i);
            if (mfc::sectorOf(w.block) != sector)
                continue;
            if (w.data.size() > 16 && w.data.left(mad.size()) != mad) {
                //: %1 = sector number
                fail(tr("MAD sector %1 needs a change, but its key B is not known.").arg(sector),
                     u"not_possible"_s);
                return;
            }
            m_writes.removeAt(i);
        }
        //: %1 = sector number
        emit logMessage(tr("MAD sector %1 is already correct; it keeps its keys and access bits "
                           "(its key B is not known).")
                            .arg(sector));
    }
    QList<Key> keys{{m_firstKey, true}};
    if (m_mad1.isEmpty()) {
        keys.prepend({mfc::transportKey(), false}); // partly blank
        splitAtBlankSectors();
    }
    for (const QByteArray &k : std::as_const(m_candidates))
        keys.append({k, true});
    startWrites(keys);
}

// Blank sectors accept key B, then refuse writing
void MfcNdefJob::splitAtBlankSectors()
{
    QList<mfc::Write> parts;
    for (const mfc::Write &w : std::as_const(m_writes)) {
        const int count = int(w.data.size() / 16);
        for (int i = 0; i < count; ++i) {
            const int sector = mfc::sectorOf(w.block + i);
            if (i == 0
                || m_formatted.contains(sector)
                       != m_formatted.contains(mfc::sectorOf(w.block + i - 1)))
                parts.append(mfc::Write{w.block + i, {}});
            parts.last().data += w.data.mid(i * 16, 16);
        }
    }
    m_writes = parts;
}

void MfcNdefJob::startWrites(const QList<Key> &keys)
{
    m_keys.clear();
    for (const Key &k : keys) {
        if (k.key.size() == 6 && !m_keys.contains(k))
            m_keys.append(k);
    }
    m_key = 0;
    m_tried = 0;
    m_write = 0;
    writeNext();
}

// Data is written and read back by now
void MfcNdefJob::startLock()
{
    m_locking = true;
    m_writes = mfc::planTrailers(m_request.tagBlocks, mfc::Protection::Lock, {});
    m_writes.removeIf([this](const mfc::Write &w) {
        return m_keptMad.contains(mfc::sectorOf(w.block));
    });
    startWrites({{mfc::transportKey(), true}});
}

void MfcNdefJob::writeNext()
{
    if (m_write >= m_writes.size()) {
        if (m_request.kind == Kind::Write && !m_request.keepProtection
            && m_request.protection == mfc::Protection::Lock && !m_locking) {
            startLock();
            return;
        }
        if (!m_request.keepProtection)
            m_protection = m_request.protection;
        m_protectionKnown = true;
        succeed();
        return;
    }
    const mfc::Write &w = m_writes.at(m_write);
    QJsonObject cmd{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_MFC_WRITE)},
                    {proto::str(SP_KEY_BLOCK), w.block},
                    {proto::str(SP_KEY_DATA), QString::fromLatin1(w.data.toHex().toUpper())},
                    {proto::str(SP_KEY_KEY),
                     QString::fromLatin1(m_keys.at(m_key).key.toHex().toUpper())}};
    if (m_keys.at(m_key).b)
        cmd.insert(proto::str(SP_KEY_KEYB), true);
    m_written = true;
    if (!send(State::Write, cmd))
        writeFailed(tr("The reader did not accept the command."));
}

void MfcNdefJob::writeFailed(const QString &error)
{
    if (!m_locking) {
        fail(error);
        return;
    }
    m_lockIncomplete = true;
    //: %1 = sector number, %2 = reason
    fail(tr("The data is written completely, but locking stopped at sector %1: %2 Sectors locked "
            "before it stay locked for good, the others are still writable. The tag stays readable.")
             .arg(mfc::sectorOf(m_writes.at(m_write).block))
             .arg(error));
}

void MfcNdefJob::failSectorKey(int sector)
{
    if (m_locking) {
        writeFailed(tr("The sector does not accept the key."));
        return;
    }
    //: %1 = sector number
    fail(tr("Sector %1 does not accept the key. The tag may be partly written; write it "
            "again.")
             .arg(sector));
}

void MfcNdefJob::onWriteAuthFailed(int block)
{
    // Sectors before the failed one are written
    mfc::Write &w = m_writes[m_write];
    const int done = block - w.block;
    if (done < 0 || done * 16 > w.data.size()) {
        fail(tr("The reader reported an unexpected block."));
        return;
    }
    w.data = w.data.mid(done * 16);
    w.block = block;
    // Every sector tries all keys, sectors may differ
    m_tried = done > 0 ? 1 : m_tried + 1;
    m_key = (m_key + 1) % int(m_keys.size());
    if (m_tried < m_keys.size()) {
        writeNext();
        return;
    }
    failSectorKey(mfc::sectorOf(block));
}

void MfcNdefJob::fail(const QString &error, const QString &code)
{
    m_errorCode = m_written          ? u"write_failed"_s
                  : !code.isEmpty()  ? code
                  : !m_replyCode.isEmpty() ? m_replyCode : u"failed"_s;
    m_state = State::Idle;
    m_connection->processes()->end(m_process);
    emit finished(false, error, {});
}

void MfcNdefJob::succeed(const QByteArray &message)
{
    m_state = State::Idle;
    m_connection->processes()->end(m_process);
    emit finished(true, {}, message);
}

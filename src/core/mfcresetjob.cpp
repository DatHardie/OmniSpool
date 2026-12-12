#include "mfcresetjob.h"

#include "mfc.h"
#include "protocol.h"
#include "readerconnection.h"

#include <QTimer>

namespace {

const QString ActionId = QStringLiteral("mfcreset");

// Transport access bits FF0780, GPB 69
QByteArray transportTrailer(const QByteArray &keyA, const QByteArray &keyB)
{
    return mfc::trailer(keyA, QByteArray::fromHex("FF0780"), 0x69, keyB);
}

QString errorText(const QJsonObject &response)
{
    return ReaderConnection::errorText(response);
}

bool validKeys(const QList<QList<QByteArray>> &keys, int sectors, bool allowEmpty)
{
    if (keys.size() != sectors)
        return false;
    for (const QList<QByteArray> &list : keys) {
        if (list.isEmpty() && !allowEmpty)
            return false;
        for (const QByteArray &key : list) {
            if (key.size() != 6)
                return false;
        }
    }
    return true;
}

} // namespace

MfcResetJob::MfcResetJob(ReaderConnection *connection, QObject *parent)
    : QObject(parent)
    , m_connection(connection)
{
    connect(m_connection, &ReaderConnection::actionFinished, this, &MfcResetJob::onActionFinished);
    connect(m_connection, &ReaderConnection::busyChanged, this, &MfcResetJob::onBusyChanged);
}

bool MfcResetJob::start(const Request &request, QString *error)
{
    if (isRunning()) {
        *error = tr("Another MIFARE Classic action is still running.");
        return false;
    }
    const int sectors = request.tagBlocks > 0 ? mfc::sectorCount(request.tagBlocks) : 0;
    if (request.uid.isEmpty() || sectors <= 0 || !validKeys(request.keysA, sectors, false)
        || !validKeys(request.keysB, sectors, true)
        || (!request.trailers.isEmpty() && request.trailers.size() != sectors)) {
        *error = tr("Invalid reset request (UID or keys).");
        return false;
    }
    m_request = request;
    m_sector = 0;
    m_keyA = 0;
    m_process = m_connection->processes()->begin(tr("Reset tag"));
    m_connection->processes()->progress(m_process, 0, sectors);
    if (!startSector()) {
        m_connection->processes()->end(m_process);
        *error = tr("The reader did not accept the command.");
        return false;
    }
    return true;
}

bool MfcResetJob::send(State state, const QJsonObject &command)
{
    QJsonObject cmd = command;
    cmd.insert(proto::str(SP_KEY_UID), m_request.uid);
    m_state = state;
    ++m_step;
    m_answered = false;
    m_connection->processes()->setStep(m_process, stepText(state));
    // Refused keys are tried in turn
    if (m_connection->startAction(ActionId, tr("Reset MIFARE Classic tag"), cmd, 0,
                                  {proto::str(SP_ERR_AUTH_FAILED),
                                   proto::str(SP_ERR_WRITE_FAILED)}))
        return true;
    m_state = State::Idle;
    return false;
}

QString MfcResetJob::stepText(State state) const
{
    switch (state) {
    case State::Trailer:
        //: %1 = sector, %2 = key number, %3 = number of keys
        return tr("Sector %1: reset keys and access bits with key A %2 of %3")
            .arg(m_sector)
            .arg(m_keyA + 1)
            .arg(m_request.keysA.at(m_sector).size());
    case State::Bits:
        //: %1 = sector, %2 = key number, %3 = number of keys
        return tr("Sector %1: reset the access bits with key B %2 of %3")
            .arg(m_sector)
            .arg(m_keyB + 1)
            .arg(m_request.keysB.at(m_sector).size());
    case State::Unlock:
        //: %1 = sector
        return tr("Sector %1: reset the keys").arg(m_sector);
    case State::Data:
        //: %1 = sector
        return tr("Sector %1: clear the data blocks").arg(m_sector);
    case State::Check:
        //: %1 = sector
        return tr("Sector %1: check the transport state").arg(m_sector);
    case State::Present:
        return tr("Check whether the tag is still on the reader");
    case State::Idle:
        break;
    }
    return {};
}

bool MfcResetJob::write(State state, int block, const QByteArray &data, const QByteArray &key,
                        bool keyB)
{
    QJsonObject cmd{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_MFC_WRITE)},
                    {proto::str(SP_KEY_BLOCK), block},
                    {proto::str(SP_KEY_DATA), QString::fromLatin1(data.toHex().toUpper())},
                    {proto::str(SP_KEY_KEY), QString::fromLatin1(key.toHex().toUpper())}};
    if (keyB)
        cmd.insert(proto::str(SP_KEY_KEYB), true);
    return send(state, cmd);
}

MfcResetJob::TrailerWrite MfcResetJob::trailerWrite() const
{
    return m_request.trailers.isEmpty() ? TrailerWrite::KeyA : m_request.trailers.at(m_sector);
}

// Fewest trailer writes: each risks the sector
bool MfcResetJob::startSector()
{
    m_keyA = 0;
    m_keyB = 0;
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
bool MfcResetJob::writeTrailer()
{
    const QByteArray ff = mfc::transportKey();
    return write(State::Trailer, mfc::trailerBlock(m_sector), transportTrailer(ff, ff),
                 m_request.keysA.at(m_sector).at(m_keyA));
}

bool MfcResetJob::writeDataBlocks()
{
    // Block 0 holds the UID
    const int first = mfc::firstBlock(m_sector) + (m_sector == 0 ? 1 : 0);
    const int count = mfc::trailerBlock(m_sector) - first;
    return write(State::Data, first, QByteArray(count * 16, '\0'), mfc::transportKey());
}

void MfcResetJob::writeData()
{
    proceed(writeDataBlocks());
}

// KeyB: whole transport trailer; else only the bits
bool MfcResetJob::writeKeyB()
{
    const QList<QByteArray> &keysB = m_request.keysB.at(m_sector);
    if (m_keyB >= keysB.size())
        return false;
    const QByteArray &keyB = keysB.at(m_keyB);
    const QByteArray ff = mfc::transportKey();
    const QByteArray data = trailerWrite() == TrailerWrite::KeyB
                                ? transportTrailer(ff, ff)
                                : transportTrailer(m_request.keysA.at(m_sector).at(m_keyA), keyB);
    return write(State::Bits, mfc::trailerBlock(m_sector), data, keyB, true);
}

// Key B may change access bits (Bambu 878787)
void MfcResetJob::tryKeyB()
{
    if (m_keyB >= m_request.keysB.at(m_sector).size()) {
        //: %1 = sector number
        failChecked(tr("Sector %1: no known key B may change the access bits. A tag never "
                       "returns key B; it has to come from a dump.")
                        .arg(m_sector));
        return;
    }
    proceed(writeKeyB());
}

void MfcResetJob::proceed(bool sent)
{
    if (!sent)
        fail(tr("The reader did not accept the command."));
}

void MfcResetJob::onBusyChanged(bool busy)
{
    if (busy || m_state == State::Idle)
        return;
    // Timeout or close: no reply follows
    const int step = m_step;
    QTimer::singleShot(0, this, [this, step] {
        if (m_state != State::Idle && m_step == step && !m_answered)
            fail(tr("The reader did not answer."));
    });
}

void MfcResetJob::onActionFinished(const QString &actionId, const QJsonObject &response)
{
    if (actionId != ActionId || m_state == State::Idle)
        return;
    m_answered = true;
    const bool ok = response.value(proto::str(SP_KEY_STATUS)).toString() == proto::str(SP_ST_OK);
    const QString code = ReaderConnection::errorCode(response);
    const bool authFailed = code == proto::str(SP_ERR_AUTH_FAILED);
    const bool writeFailed = code == proto::str(SP_ERR_WRITE_FAILED);
    const QByteArray ff = mfc::transportKey();
    const int sectors = mfc::sectorCount(m_request.tagBlocks);

    switch (m_state) {
    case State::Idle:
        return;
    case State::Trailer:
        if (ok) {
            writeData();
        } else if (authFailed && ++m_keyA < m_request.keysA.at(m_sector).size()) {
            proceed(writeTrailer());
        } else if (authFailed) {
            //: %1 = sector number
            failChecked(tr("Sector %1 opens with none of the known keys A.").arg(m_sector));
        } else if (writeFailed) {
            m_keyB = 0;
            tryKeyB();
        } else {
            failChecked(errorText(response));
        }
        return;
    case State::Bits:
        if (ok && trailerWrite() == TrailerWrite::KeyB) {
            writeData();
        } else if (ok) {
            proceed(write(State::Unlock, mfc::trailerBlock(m_sector), transportTrailer(ff, ff),
                          m_request.keysA.at(m_sector).at(m_keyA)));
        } else if (authFailed || writeFailed) {
            ++m_keyB;
            tryKeyB();
        } else {
            failChecked(errorText(response));
        }
        return;
    case State::Unlock:
        if (ok)
            writeData();
        else
            failChecked(errorText(response));
        return;
    case State::Data:
        if (!ok) {
            failChecked(errorText(response));
            return;
        }
        proceed(send(State::Check, {{proto::str(SP_KEY_CMD), proto::str(SP_CMD_MFC_READ)},
                                    {proto::str(SP_KEY_BLOCK), mfc::trailerBlock(m_sector)},
                                    {proto::str(SP_KEY_COUNT), 1},
                                    {proto::str(SP_KEY_KEY),
                                     QString::fromLatin1(ff.toHex().toUpper())}}));
        return;
    case State::Check: {
        if (!ok) {
            fail(errorText(response));
            return;
        }
        const QByteArray trailer = QByteArray::fromHex(
            response.value(proto::str(SP_KEY_DATA)).toString().toLatin1());
        if (trailer.mid(6, 4) != QByteArray::fromHex("FF078069") || trailer.mid(10, 6) != ff) {
            //: %1 = sector number
            fail(tr("Sector %1 does not read back in the transport state.").arg(m_sector));
            return;
        }
        emit progress(m_sector + 1, sectors);
        m_connection->processes()->progress(m_process, m_sector + 1, sectors);
        if (++m_sector >= sectors) {
            m_state = State::Idle;
            m_connection->processes()->end(m_process);
            emit finished(true, {});
            return;
        }
        proceed(startSector());
        return;
    }
    case State::Present: {
        const bool here = ok
                          && response.value(proto::str(SP_KEY_UID)).toString().compare(
                                 m_request.uid, Qt::CaseInsensitive) == 0;
        //: %1 = tag UID
        fail(here ? m_pendingError
                  : tr("Tag %1 was removed during the reset. Put it back on the reader and reset "
                       "again.")
                        .arg(m_request.uid));
        return;
    }
    }
}

void MfcResetJob::failChecked(const QString &error)
{
    m_pendingError = error;
    proceed(send(State::Present, {{proto::str(SP_KEY_CMD), proto::str(SP_CMD_SELECT)}}));
}

void MfcResetJob::fail(const QString &error)
{
    m_state = State::Idle;
    m_connection->processes()->end(m_process);
    emit finished(false, error);
}

#include "taganalyzer.h"

#include "bambudumpstore.h"
#include "mfc.h"
#include "passwordstore.h"
#include "protocol.h"
#include "readerconnection.h"

#include <QPointer>
#include <QTimer>

using namespace taganalysis;

namespace {

const QString ActionId = QStringLiteral("taganalysis");

// Sector 0 keys of a magic tag with a wrong SAK
struct TypeProbe
{
    const char *key;
    bool keyB;
};
const TypeProbe TypeProbes[] = {{"FFFFFFFFFFFF", false}, {"A0A1A2A3A4A5", false},
                                {"FFFFFFFFFFFF", true}};

// Answer with lock status fits one reply
constexpr int Type5MaxBytes = 160;
constexpr int Type5MaxBlocks = 256; // size not reported
constexpr int SigTries = 3;         // as the firmware repeats reads

QString errorText(const QJsonObject &response)
{
    return ReaderConnection::errorText(response);
}

QString keyHex(const QByteArray &key)
{
    return QString::fromLatin1(key.toHex().toUpper());
}

} // namespace

TagAnalyzer::TagAnalyzer(ReaderConnection *connection, PasswordStore *passwords, QObject *parent)
    : QObject(parent)
    , m_connection(connection)
    , m_passwords(passwords)
{
    connect(m_connection, &ReaderConnection::actionFinished, this, &TagAnalyzer::onActionFinished);
    connect(m_connection, &ReaderConnection::busyChanged, this, &TagAnalyzer::onBusyChanged);
}

bool TagAnalyzer::start(QString *error)
{
    if (isRunning()) {
        *error = tr("Another tag analysis is still running.");
        return false;
    }
    if (const QString reason = m_connection->notReadyMessage();
        m_connection->isOpen() && !reason.isEmpty()) {
        *error = reason;
        return false;
    }
    m_report = Report();
    m_keys = tagkeys::Keys();
    m_replyCode.clear();
    m_errorCode.clear();
    ++m_run;
    m_process = m_connection->processes()->begin(m_processName.isEmpty() ? tr("Analyse tag")
                                                                           : m_processName);
    if (!send(State::Select, {{proto::str(SP_KEY_CMD), proto::str(SP_CMD_SELECT)}})) {
        m_connection->processes()->end(m_process);
        *error = tr("The reader did not accept the command.");
        return false;
    }
    return true;
}

void TagAnalyzer::setProcessName(const QString &name)
{
    m_processName = name;
}

bool TagAnalyzer::send(State state, QJsonObject command)
{
    if (state != State::Select)
        command.insert(proto::str(SP_KEY_UID), m_report.identity.uid);
    m_state = state;
    ++m_step;
    m_answered = false;
    m_connection->processes()->setStep(m_process, stepText(state));
    // Wrong keys are expected while probing
    QStringList quiet{proto::str(SP_ERR_AUTH_FAILED), proto::str(SP_ERR_READ_FAILED),
                      proto::str(SP_ERR_TAG_ERROR)};
    // No answer to NXP commands: firmware says write_failed
    if (state == State::Type5Nxp || state == State::Type5Sig)
        quiet << proto::str(SP_ERR_WRITE_FAILED);
    if (m_connection->startAction(ActionId, tr("Analyse tag"), command, 0, quiet))
        return true;
    m_state = State::Idle;
    return false;
}

QString TagAnalyzer::stepText(State state) const
{
    //: %1 = sector, %2 = key number, %3 = number of keys, %4 = A or B
    const QString key = tr("Sector %1: try key %4 %2 of %3")
                            .arg(m_sector)
                            .arg(m_candidate + 1)
                            .arg(m_candidates.size());
    switch (state) {
    case State::Select:
        return tr("Identify the tag");
    case State::ReadSector:
        return key.arg(QStringLiteral("A"));
    case State::ReadTrailer:
        //: %1 = sector
        return tr("Sector %1: read the access bits").arg(m_sector);
    case State::CheckKeyB:
        return key.arg(QStringLiteral("B"));
    case State::ProbeBlock0:
        return tr("Check whether block 0 is writable (nothing is written)");
    case State::ProbeType:
        return tr("Check for a MIFARE Classic magic tag with a wrong SAK (nothing is written)");
    case State::NtagRead:
        if (m_password < 0)
            return tr("Read the NTAG memory");
        //: %1 = password number, %2 = number of passwords
        return tr("Read the NTAG memory with password %1 of %2")
            .arg(m_password + 1)
            .arg(m_keys.ntagPasswords.size());
    case State::Type5Info:
    case State::Type5Size:
    case State::Type5Read:
        return tr("Read the NFC-V memory");
    case State::Type5Nxp:
        return tr("Read the page protection (ICODE SLIX2)");
    case State::Type5Sig:
        return tr("Read the NXP signature (ICODE SLIX2)");
    case State::Idle:
    case State::Keys:
        break;
    }
    return {};
}

void TagAnalyzer::proceed(bool sent)
{
    if (!sent)
        fail(tr("The reader did not accept the command."));
}

void TagAnalyzer::onBusyChanged(bool busy)
{
    if (busy || m_state == State::Idle || m_state == State::Keys)
        return;
    // Timeout or close: no reply follows
    const int step = m_step;
    QTimer::singleShot(0, this, [this, step] {
        if (m_state != State::Idle && m_state != State::Keys && m_step == step && !m_answered)
            fail(tr("The reader did not answer."));
    });
}

void TagAnalyzer::onActionFinished(const QString &actionId, const QJsonObject &response)
{
    if (actionId != ActionId || m_state == State::Idle || m_state == State::Keys)
        return;
    m_answered = true;
    const bool ok = response.value(proto::str(SP_KEY_STATUS)).toString() == proto::str(SP_ST_OK);
    const QString code = ReaderConnection::errorCode(response);
    m_replyCode = code;
    const bool refused = code == proto::str(SP_ERR_AUTH_FAILED)
                      || code == proto::str(SP_ERR_READ_FAILED)
                      || code == proto::str(SP_ERR_TAG_ERROR);
    const QByteArray data = QByteArray::fromHex(
        response.value(proto::str(SP_KEY_DATA)).toString().toLatin1());

    switch (m_state) {
    case State::Idle:
    case State::Keys:
        return;
    case State::Select:
        if (ok)
            onSelected(response);
        else
            fail(errorText(response));
        return;
    case State::ReadSector: {
        Sector &s = m_report.sectors[m_sector];
        if (ok && data.size() == mfc::blocksInSector(m_sector) * 16) {
            s.keyA = m_candidates.at(m_candidate);
            s.blocks = data;
            takeTrailer(data.right(16));
        } else if (code == proto::str(SP_ERR_READ_FAILED)) {
            // Key opens, data blocks refuse key A
            s.keyA = m_candidates.at(m_candidate);
            readTrailer();
        } else if (code == proto::str(SP_ERR_AUTH_FAILED)) {
            if (++m_candidate < m_candidates.size())
                readSector();
            else
                nextSector();
        } else {
            fail(errorText(response));
        }
        return;
    }
    case State::ReadTrailer:
        if (ok && data.size() == 16)
            takeTrailer(data);
        else if (refused)
            nextSector();
        else
            fail(errorText(response));
        return;
    case State::CheckKeyB:
        if (ok) {
            m_report.sectors[m_sector].keyB = m_candidates.at(m_candidate);
            m_preferB = m_candidates.at(m_candidate).source;
            nextSector();
        } else if (refused) {
            ++m_candidate;
            checkKeyB();
        } else {
            fail(errorText(response));
        }
        return;
    case State::ProbeBlock0:
        if (ok)
            m_report.block0Writable = response.value(proto::str(SP_KEY_WRITABLE)).toBool() ? 1 : 0;
        finish();
        return;
    case State::NtagRead:
        onNtag(response.value(proto::str(SP_KEY_STATUS)).toString() == proto::str(SP_ST_OK),
               response);
        return;
    case State::ProbeType:
        if (ok && data.size() == 16) {
            m_report.wrongTypeBlock0 = data;
            m_report.wrongTypeKey = QByteArray::fromHex(TypeProbes[m_typeProbe].key);
            m_report.wrongTypeKeyB = TypeProbes[m_typeProbe].keyB;
            finish();
        } else if (refused) {
            ++m_typeProbe;
            probeType();
        } else {
            finish(); // only a probe
        }
        return;
    case State::Type5Info:
    case State::Type5Size:
    case State::Type5Read:
        if (ok || refused)
            onType5(data);
        else
            fail(errorText(response));
        return;
    case State::Type5Nxp:
        if (code == proto::str(SP_ERR_TAG_LOST) || code == proto::str(SP_ERR_NO_TAG)
            || code == proto::str(SP_ERR_TAG_MISMATCH)) {
            fail(errorText(response));
            return;
        }
        // Unknown if the tag refuses
        if (ok)
            m_report.type5.nxp = type5::parseNxpInfo(data);
        m_sigTries = 0;
        readSignature();
        return;
    case State::Type5Sig:
        if (code == proto::str(SP_ERR_TAG_LOST) || code == proto::str(SP_ERR_NO_TAG)
            || code == proto::str(SP_ERR_TAG_MISMATCH)) {
            fail(errorText(response));
            return;
        }
        // Genuine tags fall silent only on errors (9.6)
        if (code == proto::str(SP_ERR_WRITE_FAILED) && m_sigTries < SigTries) {
            readSignature();
            return;
        }
        // Refused or silent: no signature, as with NTAG
        if (ok || code == proto::str(SP_ERR_TAG_ERROR) || code == proto::str(SP_ERR_WRITE_FAILED)) {
            m_report.identity.sig = ok ? data : QByteArray();
            m_report.identity.sigRead = true;
        }
        finish();
        return;
    }
}

// Memory size not in the short system information
void TagAnalyzer::startType5()
{
    const type5::SystemInfo &info = m_report.identity.system;
    m_report.type5.blockSize = info.blockSize;
    m_singles = 0;
    m_multiple = true;
    m_option = true;
    m_optionWorks = m_plainWorks = false;
    if (info.blocks > 0) {
        readType5();
        return;
    }
    // DSFID, AFI, memory size, IC reference
    const QByteArray ask = QByteArray(1, char(type5::ExtSystemInformation)) + char(0x0F);
    proceed(send(State::Type5Info, type5::request(m_report.identity.uid, ask)));
}

void TagAnalyzer::readType5()
{
    const int total = m_report.identity.system.blocks;
    const int first = int(m_report.type5.blocks.size());
    if (first >= (total > 0 ? total : Type5MaxBlocks)) {
        readNxpInfo();
        return;
    }
    if (total > 0)
        m_connection->processes()->progress(m_process, first, total);
    const bool multiple = m_multiple && m_singles == 0 && total > 0;
    m_count = multiple ? qBound(1, Type5MaxBytes / (m_report.type5.blockSize + 1), total - first) : 1;
    proceed(send(State::Type5Read,
                 type5::request(m_report.identity.uid,
                                type5::readRequest(first, m_count, multiple, total > 256), m_option)));
}

// data empty: the tag refused the request
void TagAnalyzer::onType5(const QByteArray &data)
{
    tagid::Identity &id = m_report.identity;
    type5::Memory &memory = m_report.type5;
    if (m_state == State::Type5Info) {
        const type5::SystemInfo info = type5::parseSystemInfo(data, true);
        if (info.blocks > 0) {
            id.system = info;
            memory.blockSize = info.blockSize;
            readType5();
            return;
        }
        // Block 0 alone tells the block size
        proceed(send(State::Type5Size,
                     type5::request(id.uid, type5::readRequest(0, 1, false, false))));
        return;
    }
    if (m_state == State::Type5Size) {
        memory.blockSize = int(data.size());
        if (data.isEmpty())
            finish();
        else
            readType5();
        return;
    }
    const bool known = id.system.blocks > 0;
    const QList<type5::Block> blocks =
        type5::parseBlocks(data, m_count, memory.blockSize, m_option);
    if (blocks.isEmpty() && m_count > 1) {
        m_singles = m_count; // one block may be protected
        m_singleFailed = false;
        readType5();
        return;
    }
    if (blocks.isEmpty() && m_option && !m_optionWorks) {
        m_option = false; // perhaps only the lock status fails
        readType5();
        return;
    }
    if (blocks.isEmpty()) {
        if (!known) {
            readNxpInfo(); // end of the memory
            return;
        }
        m_singleFailed = true;
        memory.blocks += type5::Block();
        m_option = m_option || !m_plainWorks;
    } else {
        memory.blocks += blocks;
        (m_option ? m_optionWorks : m_plainWorks) = true;
        memory.multiple = memory.multiple || blocks.size() > 1;
    }
    if (m_singles > 0 && --m_singles == 0 && !m_singleFailed)
        m_multiple = false; // not supported by this tag
    readType5();
}

void TagAnalyzer::readNxpInfo()
{
    if (!type5::isSlix2(m_report.identity.uid)) {
        finish();
        return;
    }
    proceed(send(State::Type5Nxp, type5::request(m_report.identity.uid,
                                                 type5::nxpRequest(type5::NxpSystemInformation))));
}

// READ SIGNATURE: SL2S2602 9.5.3.20
void TagAnalyzer::readSignature()
{
    ++m_sigTries;
    proceed(send(State::Type5Sig, type5::request(m_report.identity.uid,
                                                 type5::nxpRequest(type5::ReadSignature))));
}

void TagAnalyzer::probeType()
{
    if (m_typeProbe >= int(std::size(TypeProbes))) {
        finish();
        return;
    }
    const TypeProbe &p = TypeProbes[m_typeProbe];
    QJsonObject cmd{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_MFC_READ)},
                    {proto::str(SP_KEY_BLOCK), 0},
                    {proto::str(SP_KEY_COUNT), 1},
                    {proto::str(SP_KEY_KEY), QString::fromLatin1(p.key)},
                    {proto::str(SP_KEY_ANYTYPE), true}};
    if (p.keyB)
        cmd.insert(proto::str(SP_KEY_KEYB), true);
    proceed(send(State::ProbeType, cmd));
}

void TagAnalyzer::onSelected(const QJsonObject &response)
{
    m_report.identity = tagid::fromResponse(response);
    const int blocks = m_report.identity.classicBlocks();
    if (m_report.identity.isNfcV()) {
        m_report.family = Family::Type5;
        startType5();
        return;
    }
    if (blocks > 0)
        m_report.family = Family::Classic;
    else if (!m_report.identity.ntagModel().isEmpty())
        m_report.family = Family::Ntag;
    else
        m_report.family = Family::Other;
    if (m_report.family == Family::Other) {
        // Magic Classic with a wrong SAK
        if (m_report.identity.uid.size() == 8) {
            m_typeProbe = 0;
            probeType();
            return;
        }
        finish();
        return;
    }
    const QString uid = m_report.identity.uid;
    const int sectors = blocks > 0 ? mfc::sectorCount(blocks) : 0;
    const BambuDump dump = sectors == 16 ? BambuDumpStore().readDump(uid) : BambuDump();
    m_keys = tagkeys::forUid(uid, sectors, dump);
    tagkeys::addKeys(&m_keys, m_moreKeys);
    // Stored passwords, also of a stopped write
    QStringList names;
    if (m_passwords)
        names = {m_passwords->passwordForUid(uid), m_passwords->pendingPasswordForUid(uid)};
    names.removeAll(QString());
    names.removeDuplicates();
    fetchPasswords(names);
}

void TagAnalyzer::fetchPasswords(QStringList names)
{
    if (names.isEmpty()) {
        startMemory();
        return;
    }
    const QString name = names.takeFirst();
    m_state = State::Keys;
    m_connection->processes()->setStep(m_process, tr("Fetch the stored tag password"));
    QPointer<TagAnalyzer> self(this);
    const int run = m_run;
    m_passwords->fetch(name, [self, run, names](bool ok, const NtagPassword &pw, const QString &) {
        if (!self || self->m_run != run || self->m_state != State::Keys)
            return;
        if (ok)
            tagkeys::addPassword(&self->m_keys, pw.pwd + pw.pack);
        self->fetchPasswords(names);
    });
}

void TagAnalyzer::startMemory()
{
    if (m_report.family == Family::Ntag) {
        m_password = -1;
        readNtag();
        return;
    }
    const int sectors = int(m_keys.classicA.size());
    for (int s = 0; s < sectors; ++s) {
        Sector sector;
        sector.index = s;
        m_report.sectors.append(sector);
    }
    m_sector = 0;
    m_connection->processes()->progress(m_process, 0, sectors);
    m_candidates = ordered(m_keys.classicA.at(0), m_preferA);
    m_candidate = 0;
    readSector();
}

QList<tagkeys::Key> TagAnalyzer::ordered(const QList<tagkeys::Key> &keys,
                                        tagkeys::Source preferred) const
{
    QList<tagkeys::Key> first;
    QList<tagkeys::Key> rest;
    for (const tagkeys::Key &k : keys)
        (k.source == preferred ? first : rest).append(k);
    return first + rest;
}

void TagAnalyzer::readSector()
{
    proceed(send(State::ReadSector,
                 {{proto::str(SP_KEY_CMD), proto::str(SP_CMD_MFC_READ)},
                  {proto::str(SP_KEY_BLOCK), mfc::firstBlock(m_sector)},
                  {proto::str(SP_KEY_COUNT), mfc::blocksInSector(m_sector)},
                  {proto::str(SP_KEY_KEY), keyHex(m_candidates.at(m_candidate).key)}}));
}

void TagAnalyzer::readTrailer()
{
    proceed(send(State::ReadTrailer,
                 {{proto::str(SP_KEY_CMD), proto::str(SP_CMD_MFC_READ)},
                  {proto::str(SP_KEY_BLOCK), mfc::trailerBlock(m_sector)},
                  {proto::str(SP_KEY_COUNT), 1},
                  {proto::str(SP_KEY_KEY), keyHex(m_candidates.at(m_candidate).key)}}));
}

void TagAnalyzer::takeTrailer(const QByteArray &trailer)
{
    Sector &s = m_report.sectors[m_sector];
    m_preferA = s.keyA.source;
    s.access = trailer.mid(6, 3);
    s.gpb = quint8(trailer.at(9));
    const int t = s.trailerCondition();
    if (t >= 0 && mfc::keyBReadable(quint8(t))) {
        // Readable key B cannot authenticate
        s.keyBReadable = true;
        s.keyB = {trailer.mid(10, 6), tagkeys::Source::Read};
        nextSector();
        return;
    }
    m_candidates = ordered(m_keys.classicB.at(m_sector), m_preferB);
    m_candidate = 0;
    checkKeyB();
}

void TagAnalyzer::checkKeyB()
{
    if (m_candidate >= m_candidates.size()) {
        nextSector();
        return;
    }
    proceed(send(State::CheckKeyB,
                 {{proto::str(SP_KEY_CMD), proto::str(SP_CMD_MFC_READ)},
                  {proto::str(SP_KEY_BLOCK), mfc::trailerBlock(m_sector)},
                  {proto::str(SP_KEY_COUNT), 1},
                  {proto::str(SP_KEY_KEY), keyHex(m_candidates.at(m_candidate).key)},
                  {proto::str(SP_KEY_KEYB), true}}));
}

void TagAnalyzer::nextSector()
{
    m_connection->processes()->progress(m_process, m_sector + 1, int(m_report.sectors.size()));
    if (++m_sector < m_report.sectors.size()) {
        m_candidates = ordered(m_keys.classicA.at(m_sector), m_preferA);
        m_candidate = 0;
        readSector();
        return;
    }
    const Sector &first = m_report.sectors.at(0);
    if (!first.opened() || !m_connection->readerInfo().hasFullRaw()) {
        finish();
        return;
    }
    // Half write probe, nothing is written
    proceed(send(State::ProbeBlock0, {{proto::str(SP_KEY_CMD), proto::str(SP_CMD_MFC_WPROBE)},
                                      {proto::str(SP_KEY_BLOCK), 0},
                                      {proto::str(SP_KEY_KEY), keyHex(first.keyA.key)}}));
}

void TagAnalyzer::readNtag()
{
    QJsonObject cmd{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_NTAG_READ)}};
    if (m_password >= 0)
        cmd.insert(proto::str(SP_KEY_PWD), keyHex(m_keys.ntagPasswords.at(m_password).left(4)));
    proceed(send(State::NtagRead, cmd));
}

void TagAnalyzer::onNtag(bool ok, const QJsonObject &response)
{
    if (ok && m_password >= 0) {
        // PWD_AUTH passed: password fits
        m_report.ntagPassword = m_keys.ntagPasswords.at(m_password);
        if (!m_report.ntag.isValid())
            m_report.ntag = ntag::fromResponse(response);
        finish();
        return;
    }
    if (ok)
        m_report.ntag = ntag::fromResponse(response);
    const bool tryPassword = !ok || m_report.ntag.isPasswordProtected();
    if (tryPassword && m_password + 1 < m_keys.ntagPasswords.size()) {
        ++m_password;
        readNtag();
        return;
    }
    if (!ok && !m_report.ntag.isValid()) {
        fail(errorText(response));
        return;
    }
    finish();
}

void TagAnalyzer::finish()
{
    evaluate(&m_report);
    m_state = State::Idle;
    m_connection->processes()->end(m_process);
    emit finished(true, {});
}

void TagAnalyzer::fail(const QString &error)
{
    m_errorCode = !m_answered ? QStringLiteral("no_answer")
                  : m_replyCode.isEmpty() ? QStringLiteral("failed") : m_replyCode;
    m_state = State::Idle;
    m_connection->processes()->end(m_process);
    emit finished(false, error);
}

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
    if (m_connection->isOpen() && !m_connection->readerInfo().isValid()) {
        *error = ReaderConnection::notIdentifiedMessage();
        return false;
    }
    if (m_connection->isOpen()
        && !m_connection->readerInfo().supports(proto::str(SP_CMD_SELECT))) {
        *error = tr("The tag analysis needs reader firmware 12 or newer.");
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
    if (m_connection->startAction(ActionId, tr("Analyse tag"), command, 0,
                                  {proto::str(SP_ERR_AUTH_FAILED),
                                   proto::str(SP_ERR_READ_FAILED)}))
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
                      || code == proto::str(SP_ERR_READ_FAILED);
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
        onNtag(response.value(proto::str(SP_KEY_STATUS)).toString() == proto::str(SP_ST_NTAG),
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
    }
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
    if (blocks > 0)
        m_report.family = Family::Classic;
    else if (!m_report.identity.ntagModel().isEmpty())
        m_report.family = Family::Ntag;
    else
        m_report.family = Family::Other;
    if (m_report.family == Family::Other) {
        // Protocol 9: magic Classic with a wrong SAK
        if (m_report.identity.uid.size() == 8
            && m_connection->readerInfo().hasOption(proto::str(SP_KEY_ANYTYPE))) {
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
    if (!first.opened() || !m_connection->readerInfo().supports(proto::str(SP_CMD_MFC_WPROBE))) {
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

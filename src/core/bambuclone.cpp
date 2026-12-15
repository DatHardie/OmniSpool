#include "bambuclone.h"

#include "commandsequence.h"
#include "magicclone.h"
#include "protocol.h"
#include "readeraction.h"
#include "readerconnection.h"
#include "writecheck.h"
#include "writegate.h"

#include <QJsonArray>
#include <QPointer>

using namespace Qt::StringLiterals;

namespace {

QString status(const QJsonObject &response)
{
    return response.value(proto::str(SP_KEY_STATUS)).toString();
}

} // namespace

BambuClone::BambuClone(ReaderConnection *connection, Asker *asker, QObject *parent)
    : QObject(parent)
    , m_connection(connection)
    , m_asker(asker)
    , m_gate(new WriteGate(connection, nullptr, this))
    , m_sequence(new CommandSequence(connection, this))
    , m_action(new ReaderAction(connection, u"bambu-clone"_s, this))
{
    connect(m_gate, &WriteGate::logMessage, this, &BambuClone::logMessage);
    connect(m_gate, &WriteGate::hint, this, &BambuClone::hint);
    connect(m_gate, &WriteGate::refused, this, [this](const QString &text) {
        if (!m_running)
            return;
        m_result.code = m_gate->code();
        m_result.message = text;
        m_running = false;
        emit finished(false);
    });
    connect(m_sequence, &CommandSequence::finished, this, &BambuClone::onSequenceFinished);
    connect(m_action, &ReaderAction::finished, this, &BambuClone::onReply);
    // Remember the last text for the CLI
    connect(this, &BambuClone::logMessage, this,
            [this](const QString &text) { m_result.message = text; });
}

bool BambuClone::start(const BambuDump &dump)
{
    if (m_running)
        return false;
    m_result = Result();
    m_result.dump = dump;
    m_sealing = false;
    m_readerError.clear();
    // Many Gen 2 cards answer with SAK/ATQA of block 0
    const QByteArray &b = dump.data;
    if (b.size() < 8 || (quint8(b.at(5)) & 0x08) == 0 || (quint8(b.at(6)) & 0xC0) != 0) {
        m_result.code = u"invalid_argument"_s;
        m_result.message = tr("Block 0 of dump %1 does not describe a MIFARE Classic tag with a "
                              "4-byte UID (SAK %2, ATQA %3); writing it would make the card "
                              "unusable.")
                               .arg(dump.uid, QString::fromLatin1(b.mid(5, 1).toHex().toUpper()),
                                    b.size() < 8 ? QString()
                                                 : QString::fromLatin1(QByteArray().append(b.at(7)).append(b.at(6))
                                                                           .toHex()
                                                                           .toUpper()));
        emit logMessage(m_result.message);
        return false;
    }
    m_running = true;
    const bool started = m_gate->start(u"Bambu Lab"_s, writecheck::bambuClone, [this] {
        if (send(Step::Select, tr("Detect card type"),
                 {{proto::str(SP_KEY_CMD), proto::str(SP_CMD_SELECT)}}))
            emit logMessage(tr("Detecting the card type ..."));
    });
    if (!started) {
        m_result.code = u"not_ready"_s; // the gate logged why
        m_running = false;
    }
    return started;
}

bool BambuClone::checkAms(const BambuDump &dump)
{
    if (m_running)
        return false;
    m_result = Result();
    m_result.dump = dump;
    if (!startAms())
        return false;
    m_running = true;
    return true;
}

bool BambuClone::send(Step step, const QString &description, const QJsonObject &command)
{
    m_step = step;
    if (m_action->start(description, command))
        return true;
    m_result.code = u"busy"_s; // the connection logged why
    m_running = false;
    emit finished(false);
    return false;
}

void BambuClone::onReply(const QJsonObject &response)
{
    if (!m_running)
        return;
    m_readerError = response.value(proto::str(SP_KEY_ERROR)).toString();
    switch (m_step) {
    case Step::Select:
        onSelected(response);
        return;
    case Step::Verify:
        onVerified(response);
        return;
    case Step::SealCheck: {
        const tagid::Identity identity = tagid::fromResponse(response);
        if (!identity.isValid() || identity.hasMagic(proto::str(SP_MAGIC_GEN1A))
            || identity.hasMagic(proto::str(SP_MAGIC_GEN1B))
            || identity.hasMagic(proto::str(SP_MAGIC_USCUID))) {
            fail(u"seal_unconfirmed"_s,
                 tr("The card still answers magic commands: sealing is not confirmed."));
            return;
        }
        m_result.verified = true;
        emit logMessage(tr("OK: Bambu clone written, verified and sealed (UID %1).")
                            .arg(identity.uid));
        if (!startAms())
            succeed();
        return;
    }
    case Step::AmsA:
    case Step::AmsB:
        onAmsProbe(m_step == Step::AmsB, response);
        return;
    case Step::Clone: {
        if (status(response) == proto::str(SP_ST_OK)) {
            emit logMessage(tr("OK: Bambu clone written (UID %1).")
                                .arg(response.value(proto::str(SP_KEY_UID)).toString()));
            if (!startAms())
                succeed();
            return;
        }
        // Point to the analysis and reset
        const QString code = response.isEmpty() ? u"no_answer"_s
                                                : ReaderConnection::errorCode(response);
        fail(code, {}, !code.isEmpty() && code != proto::str(SP_ERR_NO_TAG)
                           && code != u"no_answer"_s);
        return;
    }
    }
}

void BambuClone::onSelected(const QJsonObject &response)
{
    if (status(response) != proto::str(SP_ST_OK)) {
        fail(response.isEmpty() ? u"no_answer"_s : ReaderConnection::errorCode(response), {});
        return; // ReaderConnection logs the error
    }
    const tagid::Identity identity = tagid::fromResponse(response);
    m_result.card = identity;
    emit logMessage(tagid::describe(identity));
    if (!m_gate->isCheckedTag(identity.uid)) {
        fail(u"tag_changed"_s, {});
        return;
    }
    QString reason;
    m_result.path = tagid::clonePath(identity, &reason);
    const ReaderInfo info = m_connection->readerInfo();
    const BambuDump &dump = m_result.dump;
    switch (m_result.path) {
    case tagid::ClonePath::None:
        fail(u"not_possible"_s, tr("No Bambu clone possible: %1").arg(reason), true);
        return;
    case tagid::ClonePath::Unknown:
        // PN532: frames for the probes not tested yet
        if (!info.hasRaw(proto::str(SP_RAW_BITS)) || !info.hasRaw(proto::str(SP_RAW_NOCRC))) {
            //: %1 = reader chip, e.g. PN532
            fail(u"not_supported"_s,
                 tr("The %1 cannot check for magic cards yet; no clone is written.")
                     .arg(info.readers().isEmpty() ? u"reader"_s : info.readers().first().chip));
            return;
        }
        emit logMessage(tr("The reader did not check for magic features; writing as on a "
                           "Magic CUID Gen 2 card."));
        writeCuid(identity.uid);
        return;
    case tagid::ClonePath::Cuid:
        confirm({u"magic-cuid"_s, Question::Kind::Warning, tr("Magic CUID Gen 2 card"),
                 tr("The AMS writes to block 0 of Gen 2 (CUID) cards and can make "
                    "them unusable (Bambu Research Group RFID Tag Guide, issue "
                    "#41). Gen 4, FUID and UFUID cards work.\n\nWrite the clone "
                    "anyway?"),
                 {}, {}},
                [this, uid = identity.uid] { writeCuid(uid); });
        return;
    case tagid::ClonePath::Fuid:
        confirm({u"magic-fuid"_s, Question::Kind::Question, tr("FUID card"),
                 tr("A FUID card takes the UID only once. After this write the "
                    "card keeps UID %1 for good.\n\nWrite the clone?")
                     .arg(dump.uid),
                 {}, {}},
                [this, uid = identity.uid] { writeCuid(uid); });
        return;
    case tagid::ClonePath::Ufuid:
        if (!info.hasRaw(proto::str(SP_RAW_BITS)) || !info.hasRaw(proto::str(SP_RAW_NOCRC))) {
            fail(u"not_supported"_s,
                 tr("The reader cannot send the short frames a UFUID card needs."));
            return;
        }
        confirm({u"magic-ufuid"_s, Question::Kind::Question, tr("UFUID card"),
                 tr("The clone is written through the Gen 1 backdoor, read back "
                    "and then the card is sealed: afterwards it no longer accepts "
                    "magic commands, and its content and UID stay as written for "
                    "good. The AMS ignores unsealed cards.\n\nWrite and seal?"),
                 {}, {}},
                [this, uid = identity.uid] {
                    m_sealing = false;
                    if (!m_sequence->start(
                            tr("Write Bambu clone (UFUID)"),
                            magicclone::boundTo(uid, magicclone::ufuidWrite(m_result.dump.data)))) {
                        fail(u"busy"_s, {});
                        return;
                    }
                    emit logMessage(tr("Writing a full clone of UID %1 onto the UFUID card ...")
                                        .arg(m_result.dump.uid));
                    emit logMessage(WriteGate::keepTagHint());
                });
        return;
    case tagid::ClonePath::Gen4Gtu:
        if (!m_sequence->start(tr("Write Bambu clone (Gen 4)"),
                               magicclone::boundTo(identity.uid, magicclone::gtuWrite(dump.data),
                                                   dump.uid))) {
            fail(u"busy"_s, {});
            return;
        }
        emit logMessage(tr("Writing a full clone of UID %1 onto the Gen 4 card ...")
                            .arg(dump.uid));
        emit logMessage(WriteGate::keepTagHint());
        return;
    }
}

void BambuClone::confirm(const Question &question, std::function<void()> next)
{
    QPointer<BambuClone> self(this);
    m_asker->ask(question, [self, next](bool yes) {
        if (!self)
            return;
        if (!yes) {
            self->fail(u"declined"_s, tr("Cancelled."));
            return;
        }
        next();
    });
}

void BambuClone::writeCuid(const QString &targetUid)
{
    const ReaderInfo info = m_connection->readerInfo();
    const BambuDump &dump = m_result.dump;
    // Protocol 6: checks BCC, reads every block back
    if (info.hasOption(proto::str(SP_KEY_BLOCK0))) {
        m_sealing = false;
        if (!m_sequence->start(tr("Write Bambu clone"),
                               magicclone::cuidWrite(dump.data, targetUid, info.maxLine()))) {
            fail(u"busy"_s, {});
            return;
        }
        emit logMessage(tr("Writing a full clone of UID %1 (including the UID) ...").arg(dump.uid));
        emit logMessage(WriteGate::keepTagHint());
        return;
    }
    if (send(Step::Clone, tr("Write Bambu clone"),
             {{proto::str(SP_KEY_CMD), proto::str(SP_CMD_BAMBU_WRITE)},
              {proto::str(SP_KEY_BLOCKS), dump.toHex()},
              {proto::str(SP_KEY_KEEPUID), false}})) {
        emit logMessage(tr("Writing a full clone of UID %1 (including the UID) ...").arg(dump.uid));
        emit logMessage(WriteGate::keepTagHint());
    }
}

void BambuClone::onSequenceFinished(bool ok, const QString &error)
{
    if (!m_running)
        return;
    if (!ok) {
        fail(m_sealing ? u"seal_failed"_s : u"write_failed"_s,
             m_sealing ? tr("Sealing failed: %1").arg(error)
                       : tr("Writing the clone failed: %1").arg(error),
             true);
        return;
    }
    if (m_sealing) {
        send(Step::SealCheck, tr("Check sealing"),
             {{proto::str(SP_KEY_CMD), proto::str(SP_CMD_SELECT)}});
        return;
    }
    if (send(Step::Verify, tr("Verify Bambu clone"),
             {{proto::str(SP_KEY_CMD), proto::str(SP_CMD_BAMBU_READ)}}))
        emit logMessage(tr("Reading the clone back ..."));
}

void BambuClone::onVerified(const QJsonObject &response)
{
    const BambuDump read = BambuDump::fromJsonBlocks(
        response.value(proto::str(SP_KEY_UID)).toString(),
        response.value(proto::str(SP_KEY_BLOCKS)).toArray());
    if (status(response) != proto::str(SP_ST_BAMBU) || !read.isValid()
        || !BambuDump::sameClone(read, m_result.dump)) {
        fail(u"verify_failed"_s,
             tr("Verification failed: the card does not read back as the dump."), true);
        return;
    }
    if (m_result.path != tagid::ClonePath::Ufuid) {
        m_result.verified = true;
        emit logMessage(tr("OK: Bambu clone written and verified (UID %1).").arg(read.uid));
        if (!startAms())
            succeed();
        return;
    }
    m_sealing = true;
    if (!m_sequence->start(tr("Seal UFUID card"),
                           magicclone::boundTo(m_result.dump.uid, magicclone::ufuidSeal()))) {
        fail(u"busy"_s, {});
        return;
    }
    emit logMessage(tr("Clone verified, sealing the UFUID card ..."));
}

// Issue #41: the AMS overwrites writable block 0
bool BambuClone::startAms()
{
    if (!m_connection->isOpen()) {
        emit logMessage(tr("Connect to the reader first."));
        return false;
    }
    if (m_connection->isBusy()) {
        emit logMessage(tr("Another action is still running (%1).")
                            .arg(m_connection->currentAction()));
        return false;
    }
    if (!m_result.dump.isValid()) {
        emit logMessage(tr("No dump loaded: the AMS check uses the keys of the cloned dump."));
        return false;
    }
    if (!m_connection->readerInfo().isValid()) {
        emit logMessage(ReaderConnection::notIdentifiedMessage());
        return false;
    }
    if (!m_connection->readerInfo().supports(proto::str(SP_CMD_MFC_WPROBE))) {
        m_result.ams = Ams::Skipped;
        emit logMessage(tr("AMS check skipped: the reader firmware cannot test block 0 "
                           "(firmware 14 and newer can)."));
        return false;
    }
    emit logMessage(tr("Checking whether the AMS can overwrite block 0 of UID %1 ...")
                        .arg(m_result.dump.uid));
    probeBlock0(false);
    return true;
}

// Keys as bambuwrite put them into sector 0
void BambuClone::probeBlock0(bool keyB)
{
    const BambuDump &dump = m_result.dump;
    const QByteArray trailer = dump.data.mid(3 * BambuDump::BlockSize, BambuDump::BlockSize);
    const QByteArray key = keyB ? trailer.mid(10, 6) : trailer.left(6);
    QJsonObject cmd{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_MFC_WPROBE)},
                    {proto::str(SP_KEY_BLOCK), 0},
                    {proto::str(SP_KEY_KEY), QString::fromLatin1(key.toHex().toUpper())},
                    {proto::str(SP_KEY_UID), dump.uid}};
    if (keyB)
        cmd.insert(proto::str(SP_KEY_KEYB), true);
    m_running = true;
    send(keyB ? Step::AmsB : Step::AmsA, tr("Check AMS safety"), cmd);
}

void BambuClone::onAmsProbe(bool keyB, const QJsonObject &response)
{
    const QString key = keyB ? u"B"_s : u"A"_s;
    if (status(response) != proto::str(SP_ST_OK)) {
        m_result.ams = Ams::NoResult;
        emit logMessage(tr("AMS check without result (key %1); the card was not changed.")
                            .arg(key));
        succeed();
        return;
    }
    if (response.value(proto::str(SP_KEY_WRITABLE)).toBool()) {
        const QString text = tr("Block 0 accepts writes with key %1. The AMS overwrites block 0 "
                                "of such cards and makes them unusable (Bambu Research Group "
                                "RFID Tag Guide, issue #41). Do not put this card into the AMS.")
                                 .arg(key);
        m_result.ams = Ams::Writable;
        emit logMessage(tr("Warning: %1").arg(text));
        emit amsWarning(text);
        succeed();
        return;
    }
    if (!keyB) {
        probeBlock0(true);
        return;
    }
    m_result.ams = Ams::Safe;
    emit logMessage(tr("OK: block 0 refuses writes with key A and key B. Cards like this "
                       "survive the AMS (RFID Tag Guide, issue #41)."));
    succeed();
}

void BambuClone::succeed()
{
    m_running = false;
    emit finished(true);
}

void BambuClone::fail(const QString &code, const QString &text, bool resetHint)
{
    if (!text.isEmpty())
        emit logMessage(text);
    if (resetHint)
        emit hint({Hint::Kind::Reset, m_gate->report().identity.uid});
    // Reader error instead of an older log line
    if (text.isEmpty() && !m_readerError.isEmpty())
        m_result.message = m_readerError;
    m_result.code = code.isEmpty() ? u"failed"_s : code;
    m_running = false;
    emit finished(false);
}

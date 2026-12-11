#include "bambutab.h"

#include "core/commandsequence.h"
#include "core/magicclone.h"
#include "core/protocol.h"
#include "core/readerconnection.h"
#include "core/writecheck.h"
#include "uihelpers.h"
#include "writegate.h"

#include <QBuffer>
#include <QColor>
#include <QComboBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QJsonObject>
#include <QLabel>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QRandomGenerator>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace {
const auto ActionRead = "bambu_read"_L1;
const auto ActionClone = "bambu_clone"_L1;
const auto ActionSelect = "bambu_select"_L1;
const auto ActionVerify = "bambu_verify"_L1;
const auto ActionSealCheck = "bambu_sealcheck"_L1;
const auto ActionAmsA = "bambu_ams_a"_L1;
const auto ActionAmsB = "bambu_ams_b"_L1;

// "#RRGGBBAA" from block 5, else invalid
QColor rgbaColor(const QString &rgba)
{
    bool ok = false;
    const uint v = rgba.mid(1).toUInt(&ok, 16);
    if (rgba.size() != 9 || !rgba.startsWith(u'#') || !ok)
        return {};
    return QColor(int(v >> 24), int((v >> 16) & 0xFF), int((v >> 8) & 0xFF), int(v & 0xFF));
}

// Framed color box as inline rich text image
QString swatchHtml(const QColor &color, int size)
{
    QPixmap box(size, size);
    box.fill(Qt::white);
    QPainter painter(&box);
    painter.fillRect(box.rect(), color);
    painter.setPen(Qt::gray);
    painter.drawRect(box.rect().adjusted(0, 0, -1, -1));
    painter.end();
    QByteArray png;
    QBuffer buffer(&png);
    box.save(&buffer, "PNG");
    return u"<img src=\"data:image/png;base64,%1\">"_s.arg(QString::fromLatin1(png.toBase64()));
}

// Trailers: compare access bits, keys read 00
bool sameClone(const BambuDump &a, const BambuDump &b)
{
    if (a.uid.compare(b.uid, Qt::CaseInsensitive) != 0 || a.data.size() != b.data.size())
        return false;
    for (int blk = 0; blk < BambuDump::BlockCount; ++blk) {
        const qsizetype at = qsizetype(blk) * BambuDump::BlockSize;
        const bool trailer = blk % 4 == 3;
        const qsizetype from = trailer ? at + 6 : at;
        const qsizetype len = trailer ? 4 : BambuDump::BlockSize;
        if (a.data.mid(from, len) != b.data.mid(from, len))
            return false;
    }
    return true;
}
}

BambuTab::BambuTab(ReaderConnection *connection, QWidget *parent)
    : QWidget(parent)
    , m_connection(connection)
{
    auto *root = new QVBoxLayout(this);

    // Originals are read-only: full clone onto magic cards
    auto *box = new QGroupBox(tr("Read original tags, clone onto a magic card"), this);
    auto *form = new QFormLayout(box);
    m_material = new QComboBox(box);
    m_material->setObjectName(u"bambuMaterial"_s);
    m_variant = new QComboBox(box);
    m_variant->setObjectName(u"bambuVariant"_s);
    m_count = new QLabel(box);
    m_count->setObjectName(u"bambuCount"_s);
    m_dumpInfo = new QLabel(tr("No dump loaded"), box);
    m_dumpInfo->setObjectName(u"bambuDumpInfo"_s);
    m_dumpInfo->setTextFormat(Qt::RichText);
    m_dumpInfo->setWordWrap(true);
    form->addRow(tr("Material:"), m_material);
    form->addRow(tr("Filament / color:"), m_variant);
    form->addRow(tr("Available dumps:"), m_count);
    form->addRow(tr("Loaded dump:"), m_dumpInfo);
    root->addWidget(box);

    auto *buttons = new QHBoxLayout;
    m_read = new QPushButton(tr("Read Bambu tag"), this);
    m_read->setObjectName(u"bambuRead"_s);
    m_clone = new QPushButton(tr("Write clone to magic card"), this);
    m_clone->setObjectName(u"bambuClone"_s);
    m_clone->setDefault(true);
    m_amsCheck = new QPushButton(tr("Check AMS safety"), this);
    m_amsCheck->setObjectName(u"bambuAmsCheck"_s);
    m_amsCheck->setToolTip(tr("Checks whether block 0 of the clone accepts writes; "
                              "the AMS makes such cards unusable."));
    buttons->addWidget(m_read);
    buttons->addWidget(m_clone);
    buttons->addWidget(m_amsCheck);
    buttons->addStretch(1);
    root->addLayout(buttons);

    m_dbInfo = new QLabel(this);
    m_dbInfo->setObjectName(u"bambuDbInfo"_s);
    m_dbInfo->setWordWrap(true);
    root->addWidget(m_dbInfo);
    root->addStretch(1);

    connect(m_material, &QComboBox::currentIndexChanged, this, &BambuTab::refreshVariants);
    connect(m_variant, &QComboBox::currentIndexChanged, this, &BambuTab::updateCount);
    connect(m_read, &QPushButton::clicked, this, &BambuTab::readTag);
    connect(m_clone, &QPushButton::clicked, this, &BambuTab::writeClone);
    connect(m_amsCheck, &QPushButton::clicked, this, &BambuTab::checkAms);
    for (QPushButton *b : {m_read, m_clone, m_amsCheck})
        ui::needsReader(b, m_connection);
    connect(m_connection, &ReaderConnection::actionFinished, this, &BambuTab::onActionFinished);
    m_sequence = new CommandSequence(m_connection, this);
    m_gate = new WriteGate(m_connection, nullptr, this);
    connect(m_gate, &WriteGate::logMessage, this, &BambuTab::logMessage);
    connect(m_gate, &WriteGate::logLink, this, &BambuTab::logLink);
    connect(m_sequence, &CommandSequence::finished, this, &BambuTab::onSequenceFinished);

    reloadStore();
}

void BambuTab::reloadStore()
{
    m_store = BambuDumpStore();
    m_store.load();
    refreshMaterials();
    updateDatabaseInfo();
}

void BambuTab::refreshMaterials()
{
    const QSignalBlocker blocker(m_material);
    const QString current = m_material->currentText();
    m_material->clear();
    m_material->addItem(QString());
    m_material->addItems(m_store.materials());
    m_material->setCurrentIndex(qMax(0, m_material->findText(current)));
    refreshVariants();
}

void BambuTab::refreshVariants()
{
    const QSignalBlocker blocker(m_variant);
    m_variant->clear();
    m_variant->addItem(QString());
    const QString material = m_material->currentText();
    for (const QString &variant : m_store.variants(material)) {
        m_variant->addItem(variant);
        // Color box from the first dump
        const QStringList uids = m_store.uids(material, variant);
        const QColor color = uids.isEmpty() ? QColor()
                                            : rgbaColor(m_store.readDump(uids.first()).colorRgba());
        if (color.isValid())
            m_variant->setItemData(m_variant->count() - 1, color, Qt::DecorationRole);
    }
    updateCount();
}

void BambuTab::updateCount()
{
    // Dumps der gewaehlten Sorte, sonst des Materials
    const QString variant = m_variant->currentIndex() > 0 ? m_variant->currentText() : QString();
    const int n = m_store.dumpCount(m_material->currentText(), variant);
    m_count->setText(n > 0 ? tr("%1 dumps").arg(n) : tr("No dumps"));
}

void BambuTab::updateDatabaseInfo()
{
    const QString date = m_store.collectionDate();
    m_dbInfo->setText(date.isEmpty()
                          ? tr("Dump database: %1 dumps.").arg(m_store.totalDumps())
                          : tr("Dump database: %1 dumps, collection as of %2.")
                                .arg(m_store.totalDumps())
                                .arg(date));
}

void BambuTab::showDump()
{
    if (!m_dump.isValid()) {
        m_dumpInfo->setText(tr("No dump loaded"));
        return;
    }
    const QString hex = m_dump.colorRgba().toHtmlEscaped();
    const QColor color = rgbaColor(m_dump.colorRgba());
    const int box = m_dumpInfo->fontMetrics().ascent();
    const QString colorText = color.isValid() ? swatchHtml(color, box) + u' ' + hex : hex;
    m_dumpInfo->setText(tr("UID %1 | %2 | %3 | color %4 | variant %5 | %6")
                            .arg(m_dump.uid.toHtmlEscaped(), m_dump.filamentName().toHtmlEscaped(),
                                 m_dump.material().toHtmlEscaped(), colorText,
                                 m_dump.variantId().toHtmlEscaped(),
                                 m_dump.productionDate().toHtmlEscaped()));
}

bool BambuTab::pickRandomDump()
{
    const QStringList uids = m_store.uids(m_material->currentText(), m_variant->currentText());
    if (uids.isEmpty()) {
        emit logMessage(tr("No dump available for this material and filament/color."));
        return false;
    }
    const int idx = int(QRandomGenerator::global()->bounded(uids.size()));
    const BambuDump dump = m_store.readDump(uids.at(idx));
    if (!dump.isValid()) {
        emit logMessage(tr("Bambu dump could not be loaded: %1").arg(uids.at(idx)));
        return false;
    }
    m_dump = dump;
    showDump();
    emit logMessage(tr("Randomly chosen dump: UID %1 (%2 / %3, %4 of %5)")
                        .arg(dump.uid, m_material->currentText(), m_variant->currentText())
                        .arg(idx + 1)
                        .arg(uids.size()));
    return true;
}

void BambuTab::readTag()
{
    const QJsonObject cmd{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_BAMBU_READ)}};
    if (m_connection->startAction(ActionRead, tr("Read Bambu tag"), cmd))
        emit logMessage(tr("Reading original Bambu tag (keys are derived from the UID) ..."));
}

void BambuTab::writeClone()
{
    if (!m_connection->isOpen()) {
        emit logMessage(tr("Connect to the reader first."));
        return;
    }
    if (m_connection->isBusy()) {
        emit logMessage(tr("Another action is still running (%1).")
                            .arg(m_connection->currentAction()));
        return;
    }
    if (m_material->currentIndex() <= 0 || m_variant->currentIndex() <= 0) {
        emit logMessage(tr("Select material and filament/color first."));
        return;
    }
    if (!pickRandomDump())
        return;
    m_gate->start(u"Bambu Lab"_s, writecheck::bambuClone, [this] {
        const QJsonObject cmd{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_SELECT)}};
        if (m_connection->startAction(ActionSelect, tr("Detect card type"), cmd))
            emit logMessage(tr("Detecting the card type ..."));
    });
}

void BambuTab::writeCuid(const QString &targetUid)
{
    const ReaderInfo info = m_connection->readerInfo();
    // Protocol 6: checks BCC, reads every block back
    if (info.hasOption(proto::str(SP_KEY_BLOCK0))) {
        m_sealing = false;
        if (m_sequence->start(tr("Write Bambu clone"),
                              magicclone::cuidWrite(m_dump.data, targetUid, info.maxLine())))
            emit logMessage(tr("Writing a full clone of UID %1 (including the UID) ...")
                                .arg(m_dump.uid));
        return;
    }
    const QJsonObject cmd{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_BAMBU_WRITE)},
                          {proto::str(SP_KEY_BLOCKS), m_dump.toHex()},
                          {proto::str(SP_KEY_KEEPUID), false}};
    if (m_connection->startAction(ActionClone, tr("Write Bambu clone"), cmd)) {
        emit logMessage(tr("Writing a full clone of UID %1 (including the UID) ...")
                            .arg(m_dump.uid));
    }
}

void BambuTab::onSelected(const QJsonObject &response)
{
    if (response.value(proto::str(SP_KEY_STATUS)).toString() != proto::str(SP_ST_OK))
        return; // ReaderConnection logs the error
    const tagid::Identity identity = tagid::fromResponse(response);
    emit logMessage(tagid::describe(identity));
    if (!m_gate->isCheckedTag(identity.uid))
        return;
    QString reason;
    m_path = tagid::clonePath(identity, &reason);
    const ReaderInfo info = m_connection->readerInfo();
    switch (m_path) {
    case tagid::ClonePath::None:
        emit logMessage(tr("No Bambu clone possible: %1").arg(reason));
        emit logLink(ui::resetHint(m_gate->report().identity.uid));
        return;
    case tagid::ClonePath::Unknown:
        emit logMessage(tr("The reader did not check for magic features; writing as on a "
                           "Magic CUID Gen 2 card."));
        writeCuid(identity.uid);
        return;
    case tagid::ClonePath::Cuid:
        if (QMessageBox::warning(this, tr("Magic CUID Gen 2 card"),
                                 tr("The AMS writes to block 0 of Gen 2 (CUID) cards and can make "
                                    "them unusable (Bambu Research Group RFID Tag Guide, issue "
                                    "#41). Gen 4, FUID and UFUID cards work.\n\nWrite the clone "
                                    "anyway?"),
                                 QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
            != QMessageBox::Yes) {
            emit logMessage(tr("Cancelled."));
            return;
        }
        writeCuid(identity.uid);
        return;
    case tagid::ClonePath::Fuid:
        if (QMessageBox::question(this, tr("FUID card"),
                                  tr("A FUID card takes the UID only once. After this write the "
                                     "card keeps UID %1 for good.\n\nWrite the clone?")
                                      .arg(m_dump.uid),
                                  QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
            != QMessageBox::Yes) {
            emit logMessage(tr("Cancelled."));
            return;
        }
        writeCuid(identity.uid);
        return;
    case tagid::ClonePath::Ufuid:
        if (!info.hasRaw(proto::str(SP_RAW_BITS)) || !info.hasRaw(proto::str(SP_RAW_NOCRC))) {
            emit logMessage(tr("The reader cannot send the short frames a UFUID card needs."));
            return;
        }
        if (QMessageBox::question(this, tr("UFUID card"),
                                  tr("The clone is written through the Gen 1 backdoor, read back "
                                     "and then the card is sealed: afterwards it no longer accepts "
                                     "magic commands, and its content and UID stay as written for "
                                     "good. The AMS ignores unsealed cards.\n\nWrite and seal?"),
                                  QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
            != QMessageBox::Yes) {
            emit logMessage(tr("Cancelled."));
            return;
        }
        m_sealing = false;
        if (m_sequence->start(tr("Write Bambu clone (UFUID)"), magicclone::ufuidWrite(m_dump.data)))
            emit logMessage(tr("Writing a full clone of UID %1 onto the UFUID card ...")
                                .arg(m_dump.uid));
        return;
    case tagid::ClonePath::Gen4Gtu:
        if (m_sequence->start(tr("Write Bambu clone (Gen 4)"), magicclone::gtuWrite(m_dump.data)))
            emit logMessage(tr("Writing a full clone of UID %1 onto the Gen 4 card ...")
                                .arg(m_dump.uid));
        return;
    }
}

void BambuTab::onSequenceFinished(bool ok, const QString &error)
{
    if (!ok) {
        emit logMessage(m_sealing ? tr("Sealing failed: %1").arg(error)
                                  : tr("Writing the clone failed: %1").arg(error));
        emit logLink(ui::resetHint(m_gate->report().identity.uid));
        return;
    }
    const QJsonObject cmd{{proto::str(SP_KEY_CMD), proto::str(m_sealing ? SP_CMD_SELECT
                                                                         : SP_CMD_BAMBU_READ)}};
    if (m_sealing)
        m_connection->startAction(ActionSealCheck, tr("Check sealing"), cmd);
    else if (m_connection->startAction(ActionVerify, tr("Verify Bambu clone"), cmd))
        emit logMessage(tr("Reading the clone back ..."));
}

void BambuTab::onVerified(const QJsonObject &response)
{
    const BambuDump read = BambuDump::fromJsonBlocks(
        response.value(proto::str(SP_KEY_UID)).toString(),
        response.value(proto::str(SP_KEY_BLOCKS)).toArray());
    if (response.value(proto::str(SP_KEY_STATUS)).toString() != proto::str(SP_ST_BAMBU)
        || !read.isValid() || !sameClone(read, m_dump)) {
        emit logMessage(tr("Verification failed: the card does not read back as the dump."));
        emit logLink(ui::resetHint(m_gate->report().identity.uid));
        return;
    }
    if (m_path != tagid::ClonePath::Ufuid) {
        emit logMessage(tr("OK: Bambu clone written and verified (UID %1).").arg(read.uid));
        checkAms();
        return;
    }
    m_sealing = true;
    if (m_sequence->start(tr("Seal UFUID card"), magicclone::ufuidSeal()))
        emit logMessage(tr("Clone verified, sealing the UFUID card ..."));
}

void BambuTab::onActionFinished(const QString &actionId, const QJsonObject &response)
{
    if (actionId == ActionSelect) {
        onSelected(response);
        return;
    }
    if (actionId == ActionVerify) {
        onVerified(response);
        return;
    }
    if (actionId == ActionSealCheck) {
        const tagid::Identity identity = tagid::fromResponse(response);
        if (!identity.isValid() || identity.hasMagic(proto::str(SP_MAGIC_GEN1A))
            || identity.hasMagic(proto::str(SP_MAGIC_GEN1B))
            || identity.hasMagic(proto::str(SP_MAGIC_USCUID))) {
            emit logMessage(tr("The card still answers magic commands: sealing is not confirmed."));
        } else {
            emit logMessage(tr("OK: Bambu clone written, verified and sealed (UID %1).")
                                .arg(identity.uid));
            checkAms();
        }
        return;
    }
    if (actionId == ActionAmsA || actionId == ActionAmsB) {
        onAmsProbe(actionId == ActionAmsB, response);
        return;
    }
    const QString status = response.value(proto::str(SP_KEY_STATUS)).toString();
    if (actionId == ActionClone && status == proto::str(SP_ST_OK)) {
        emit logMessage(tr("OK: Bambu clone written (UID %1).")
                            .arg(response.value(proto::str(SP_KEY_UID)).toString()));
        checkAms();
        return;
    }
    // Point to the analysis and reset
    const QString code = ReaderConnection::errorCode(response);
    if (actionId == ActionClone && !code.isEmpty() && code != proto::str(SP_ERR_NO_TAG)) {
        emit logLink(ui::resetHint(m_gate->report().identity.uid));
        return;
    }
    if (actionId == ActionRead && code == proto::str(SP_ERR_READ_FAILED)) {
        emit logLink(ui::analysisHint());
        return;
    }
    if (actionId != ActionRead || status != proto::str(SP_ST_BAMBU))
        return;

    BambuDump dump = BambuDump::fromJsonBlocks(
        response.value(proto::str(SP_KEY_UID)).toString(),
        response.value(proto::str(SP_KEY_BLOCKS)).toArray());
    if (!dump.isValid()) {
        emit logMessage(tr("Unexpected Bambu response (block data)."));
        return;
    }
    // Key A reads back as 00
    if (const int filled = dump.addDerivedKeys(); filled > 0)
        emit logMessage(tr("Key A derived from the UID for %1 of 16 sectors (not readable "
                           "from the tag).")
                            .arg(filled));
    // Never overwrite a valid stored dump
    const BambuDump stored = m_store.readDump(dump.uid);
    if (stored.isValid()) {
        const bool same = sameClone(stored, dump);
        m_dump = same ? stored : dump; // stored file keeps key B
        showDump();
        emit logMessage(same ? tr("Dump %1 is already stored; the stored file with all keys "
                                  "is used.")
                                   .arg(dump.uid)
                             : tr("Warning: the tag differs from the stored dump %1; the "
                                  "stored file is kept.")
                                   .arg(dump.uid));
        return;
    }
    m_dump = dump;
    showDump();
    QString path;
    if (!m_store.saveScan(dump, &path)) {
        emit logMessage(tr("Dump could not be saved in %1.").arg(m_store.scanDir()));
        return;
    }
    emit logMessage(tr("Dump saved: %1").arg(path));
    refreshMaterials();
    updateDatabaseInfo();
}

// Issue #41: the AMS overwrites writable block 0
void BambuTab::checkAms()
{
    if (!m_connection->isOpen()) {
        emit logMessage(tr("Connect to the reader first."));
        return;
    }
    if (m_connection->isBusy()) {
        emit logMessage(tr("Another action is still running (%1).")
                            .arg(m_connection->currentAction()));
        return;
    }
    if (!m_dump.isValid()) {
        emit logMessage(tr("No dump loaded: the AMS check uses the keys of the cloned dump."));
        return;
    }
    if (!m_connection->readerInfo().isValid()) {
        emit logMessage(ReaderConnection::notIdentifiedMessage());
        return;
    }
    if (!m_connection->readerInfo().supports(proto::str(SP_CMD_MFC_WPROBE))) {
        emit logMessage(tr("AMS check skipped: the reader firmware cannot test block 0 "
                           "(firmware 14 and newer can)."));
        return;
    }
    emit logMessage(tr("Checking whether the AMS can overwrite block 0 of UID %1 ...")
                        .arg(m_dump.uid));
    probeBlock0(false);
}

// Keys as bambuwrite put them into sector 0
void BambuTab::probeBlock0(bool keyB)
{
    const QByteArray trailer = m_dump.data.mid(3 * BambuDump::BlockSize, BambuDump::BlockSize);
    const QByteArray key = keyB ? trailer.mid(10, 6) : trailer.left(6);
    QJsonObject cmd{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_MFC_WPROBE)},
                    {proto::str(SP_KEY_BLOCK), 0},
                    {proto::str(SP_KEY_KEY), QString::fromLatin1(key.toHex().toUpper())},
                    {proto::str(SP_KEY_UID), m_dump.uid}};
    if (keyB)
        cmd.insert(proto::str(SP_KEY_KEYB), true);
    m_connection->startAction(keyB ? ActionAmsB : ActionAmsA, tr("Check AMS safety"), cmd);
}

void BambuTab::onAmsProbe(bool keyB, const QJsonObject &response)
{
    const QString key = keyB ? u"B"_s : u"A"_s;
    if (response.value(proto::str(SP_KEY_STATUS)).toString() != proto::str(SP_ST_OK)) {
        emit logMessage(tr("AMS check without result (key %1); the card was not changed.")
                            .arg(key));
        return;
    }
    if (response.value(proto::str(SP_KEY_WRITABLE)).toBool()) {
        const QString text = tr("Block 0 accepts writes with key %1. The AMS overwrites block 0 "
                                "of such cards and makes them unusable (Bambu Research Group "
                                "RFID Tag Guide, issue #41). Do not put this card into the AMS.")
                                 .arg(key);
        emit logMessage(tr("Warning: %1").arg(text));
        QMessageBox::warning(this, tr("AMS check"), text);
        return;
    }
    if (!keyB) {
        probeBlock0(true);
        return;
    }
    emit logMessage(tr("OK: block 0 refuses writes with key A and key B. Cards like this "
                       "survive the AMS (RFID Tag Guide, issue #41)."));
}

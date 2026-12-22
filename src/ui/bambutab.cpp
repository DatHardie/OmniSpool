#include "bambutab.h"

#include "core/bambuclone.h"
#include "core/bamburead.h"
#include "core/readerconnection.h"
#include "uihelpers.h"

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

}

BambuTab::BambuTab(ReaderConnection *connection, PasswordStore *passwords, QWidget *parent)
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
    connect(m_amsCheck, &QPushButton::clicked, this, [this] { m_cloner->checkAms(m_dump); });
    for (QPushButton *b : {m_read, m_clone, m_amsCheck})
        ui::needsReader(b, m_connection);
    m_cloner = new BambuClone(m_connection, passwords, &m_asker, this);
    connect(m_cloner, &BambuClone::logMessage, this, &BambuTab::logMessage);
    connect(m_cloner, &BambuClone::hint, this, [this](const Hint &h) { emit logLink(ui::linkFor(h)); });
    connect(m_cloner, &BambuClone::amsWarning, this,
            [this](const QString &text) { QMessageBox::warning(this, tr("AMS check"), text); });
    m_reader = new BambuRead(m_connection, &m_store, this);
    connect(m_reader, &BambuRead::logMessage, this, &BambuTab::logMessage);
    connect(m_reader, &BambuRead::hint, this, [this](const Hint &h) { emit logLink(ui::linkFor(h)); });
    connect(m_reader, &BambuRead::finished, this, &BambuTab::onReadFinished);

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
    m_reader->start();
}

void BambuTab::onReadFinished(bool ok, const QString &error)
{
    if (!ok) {
        if (!error.isEmpty())
            emit logMessage(error);
        return;
    }
    const BambuRead::Result &r = m_reader->result();
    m_dump = r.dump;
    showDump();
    if (r.stored == BambuRead::Stored::Saved) {
        refreshMaterials();
        updateDatabaseInfo();
    }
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
    m_cloner->start(m_dump);
}

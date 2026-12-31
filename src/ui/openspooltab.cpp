#include "openspooltab.h"

#include "core/filamentdb.h"
#include "core/openspoolread.h"
#include "core/openspoolwrite.h"
#include "core/readerconnection.h"
#include "core/spooltag.h"
#include "colorboard.h"
#include "databaserow.h"
#include "filamentchecks.h"
#include "spoolbanner.h"
#include "spoolcard.h"
#include "uihelpers.h"

#include <OscFilamentTag.h>

#include <QComboBox>
#include <QCoreApplication>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QToolButton>
#include <QVBoxLayout>

#include <utility>

using namespace Qt::StringLiterals;

namespace {

QComboBox *editableCombo(QWidget *parent, const QString &objectName)
{
    auto *combo = new QComboBox(parent);
    combo->setObjectName(objectName);
    combo->setEditable(true);
    combo->setInsertPolicy(QComboBox::NoInsert);
    ui::showStart(combo);
    combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    combo->setMinimumContentsLength(6);
    return combo;
}

QSpinBox *tempSpin(QWidget *parent, const QString &objectName)
{
    auto *spin = new QSpinBox(parent);
    spin->setObjectName(objectName);
    spin->setRange(0, openspool::MaxTemp);
    spin->setSuffix(u" °C"_s);
    spin->setButtonSymbols(QAbstractSpinBox::NoButtons);
    spin->setSpecialValueText(QCoreApplication::translate("OpenSpoolTab", "not set"));
    return spin;
}

} // namespace

OpenSpoolTab::OpenSpoolTab(FilamentDb *database, ReaderConnection *connection,
                           PasswordStore *store, QWidget *parent)
    : QWidget(parent)
    , m_db(database)
    , m_connection(connection)
    , m_store(store)
{
    const TagPage page = tagPage(this, u"OpenSpool"_s);
    m_card = page.card;
    m_banner = new SpoolBanner(this);
    page.choice->addWidget(m_banner);
    auto *missing = new DatabaseRow(u"filament"_s, this);
    page.choice->addWidget(missing);

    auto *choice = new ui::Card(this);
    m_brand = editableCombo(choice, u"brandCombo"_s);
    m_type = editableCombo(choice, u"typeCombo"_s);
    m_type->addItems(openspool::filamentTypes());
    m_type->setCurrentIndex(-1);
    m_type->setToolTip(tr("Tag readers choose the printer profile by it."));
    m_material = editableCombo(choice, u"materialCombo"_s);
    QGridLayout *grid = ui::fieldGrid(3);
    grid->addWidget(ui::labelled(tr("Brand"), m_brand, choice), 0, 0);
    grid->addWidget(ui::labelled(tr("Material"), m_material, choice), 0, 1);
    grid->addWidget(ui::labelled(tr("Filament type"), m_type, choice), 0, 2);
    choice->setLayout(grid);
    page.choice->addWidget(choice);

    m_board = new ColorBoard(this);
    m_board->setObjectName(u"colorBoard"_s);
    m_board->setAccessibleName(tr("Color"));
    m_board->setExtra(tr("Own color"));
    page.choice->addWidget(m_board);
    m_hint = ui::mutedLabel(tr("Choose brand and material to see their colors."), this);
    m_hint->setWordWrap(true);
    page.choice->addWidget(m_hint);

    auto *own = new ui::Card(this);
    m_own = own;
    m_color = editableCombo(own, u"colorCombo"_s);
    m_deleteColor = ui::iconButton(ui::Icon::Delete, tr("Delete own color"), own);
    m_deleteColor->setObjectName(u"deleteColor"_s);
    auto *nameRow = new QHBoxLayout;
    nameRow->addWidget(m_color, 1);
    nameRow->addWidget(m_deleteColor);
    m_hex = new QLineEdit(own);
    m_hex->setObjectName(u"colorHex"_s);
    m_hex->setPlaceholderText(tr("e.g. FF8800"));
    auto *hexRow = new QHBoxLayout;
    hexRow->addWidget(m_hex, 1);
    hexRow->addWidget(ui::colorButton(m_hex));
    QGridLayout *ownGrid = ui::fieldGrid(2);
    ownGrid->addWidget(ui::labelled(tr("Name of the color"), nameRow, own), 0, 0);
    ownGrid->addWidget(ui::labelled(tr("Color code"), hexRow, own), 0, 1);
    own->setLayout(ownGrid);
    page.left->addWidget(own);

    auto *details = new ui::Card(this);
    m_minTemp = tempSpin(details, u"minTemp"_s);
    m_maxTemp = tempSpin(details, u"maxTemp"_s);
    m_weight = editableCombo(details, u"weightCombo"_s);
    m_diameter = editableCombo(details, u"diameterCombo"_s);
    m_note = new QLineEdit(details);
    m_note->setObjectName(u"noteEdit"_s);
    for (QLineEdit *edit : {m_weight->lineEdit(), m_diameter->lineEdit(), m_note})
        edit->setPlaceholderText(tr("optional"));
    QGridLayout *values = ui::fieldGrid(4);
    values->addWidget(ui::labelled(tr("Nozzle temperature"), ui::rangeRow(m_minTemp, m_maxTemp), details), 0, 0, 1, 2);
    values->addWidget(ui::labelled(tr("Weight in g"), m_weight, details), 0, 2);
    values->addWidget(ui::labelled(tr("Diameter in mm"), m_diameter, details), 0, 3);
    values->addWidget(ui::labelled(tr("Note"), m_note, details), 1, 0, 1, 4);
    details->setLayout(values);
    page.left->addWidget(details);
    m_size = new QLabel(this);
    m_size->setObjectName(u"payloadSize"_s);
    m_size->setWordWrap(true);
    page.left->addWidget(m_size);
    page.left->addStretch(1);

    m_protection = new NtagProtectionBox(m_store, m_card);
    m_protection->setObjectName(u"protectionBox"_s);
    m_card->addSection(m_protection);
    m_write = new QPushButton(ui::icon(ui::Icon::Write), tr("Write tag"), m_card);
    m_write->setObjectName(u"openSpoolWrite"_s);
    m_write->setToolTip(tr("On NTAG215, NTAG216 or MIFARE Classic 1K/4K."));
    m_read = new QPushButton(ui::icon(ui::Icon::Read), tr("Read tag"), m_card);
    m_read->setObjectName(u"openSpoolRead"_s);
    m_card->addButton(m_write, true);
    m_card->addButton(m_read);

    m_board->follow(m_color);
    connect(m_board, &ColorBoard::picked, this, [this](int index) {
        m_ownOpen = index == m_board->extra();
        showChoice();
        if (m_ownOpen) {
            m_color->setFocus();
            m_color->lineEdit()->selectAll();
        }
    });
    connect(m_brand, &QComboBox::currentTextChanged, this, &OpenSpoolTab::onBrandChanged);
    connect(m_material, &QComboBox::currentTextChanged, this, &OpenSpoolTab::onMaterialChanged);
    connect(m_type, &QComboBox::currentTextChanged, this, &OpenSpoolTab::onTypeChanged);
    connect(m_color, &QComboBox::currentTextChanged, this, &OpenSpoolTab::onColorChanged);
    m_checks = new FilamentChecks(m_db, {m_brand, m_type, m_material, m_color, m_hex, m_deleteColor},
                                  this);
    connect(m_checks, &FilamentChecks::logMessage, this, &OpenSpoolTab::logMessage);
    connect(m_checks, &FilamentChecks::formChanged, this, &OpenSpoolTab::updateStatus);
    for (QComboBox *combo : {m_weight, m_diameter})
        connect(combo, &QComboBox::currentTextChanged, this, &OpenSpoolTab::updateStatus);
    for (QLineEdit *edit : {m_hex, m_note})
        connect(edit, &QLineEdit::textChanged, this, &OpenSpoolTab::updateStatus);
    for (QSpinBox *spin : {m_minTemp, m_maxTemp})
        connect(spin, &QSpinBox::valueChanged, this, &OpenSpoolTab::updateStatus);
    connect(m_write, &QPushButton::clicked, this, &OpenSpoolTab::writeTag);
    connect(m_read, &QPushButton::clicked, this, &OpenSpoolTab::readTag);
    connect(m_protection, &NtagProtectionBox::removeProtectionRequested, this,
            &OpenSpoolTab::removeProtection);
    connect(m_protection, &NtagProtectionBox::logMessage, this, &OpenSpoolTab::logMessage);
    // Remove would reset a running write
    for (QPushButton *b : {m_write, m_read, m_protection->removeButton()})
        ui::needsReader(b, m_connection);
    m_writer = new OpenSpoolWrite(m_connection, m_store, &m_asker, this);
    // Session passwords of the box first
    m_writer->setFetch([this](const QString &name, PasswordStore::Fetched done) {
        m_protection->fetch(name, std::move(done));
    });
    connect(m_writer, &OpenSpoolWrite::logMessage, this, &OpenSpoolTab::logMessage);
    connect(m_writer, &OpenSpoolWrite::hint, this, [this](const Hint &h) { emit logLink(ui::linkFor(h)); });
    m_reader = new OpenSpoolRead(m_connection, this);
    connect(m_reader, &OpenSpoolRead::logMessage, this, &OpenSpoolTab::logMessage);
    connect(m_reader, &OpenSpoolRead::finished, this, &OpenSpoolTab::onReadFinished);
    connect(m_writer, &OpenSpoolWrite::finished, this, [this](bool ok) {
        m_checks->written(ok);
        const ui::Outcome outcome = ui::outcomeOf(ok, m_writer->result().code);
        m_card->setOutcome(outcome);
        if (outcome != ui::Outcome::None)
            emit finished(ok);
        if (const int spool = m_banner->writeEnded(ok))
            emit written(spool, m_writer->result().identity.uid);
    });
    connect(m_reader, &OpenSpoolRead::finished, this, &OpenSpoolTab::finished);
    connect(missing, &DatabaseRow::wanted, this, &OpenSpoolTab::databaseWanted);
    const auto showData = [this, missing] {
        populateBrands();
        missing->showDate(m_db->date());
    };
    connect(m_db, &FilamentDb::loaded, this, showData);
    showData();
    m_blank = payload();
    updateStatus();
}

// ---------------------------------------------------------------------------
// Form
// ---------------------------------------------------------------------------
OpenSpoolData OpenSpoolTab::data() const
{
    OpenSpoolData d;
    d.type = m_type->currentText().trimmed();
    d.brand = m_brand->currentText().trimmed();
    d.colorHex = m_hex->text().trimmed();
    d.minTemp = m_minTemp->value();
    d.maxTemp = m_maxTemp->value();
    d.colorName = m_color->currentText().trimmed();
    d.material = m_material->currentText().trimmed();
    d.weight = m_weight->currentText().trimmed();
    d.diameter = m_diameter->currentText().trimmed();
    d.note = m_note->text().trimmed();
    return d;
}

void OpenSpoolTab::setData(const OpenSpoolData &d)
{
    // Tag content as is, nothing from the database
    m_readUid.clear();
    m_ofSpool = false;
    for (QWidget *w : std::initializer_list<QWidget *>{m_brand, m_material, m_type, m_color})
        w->blockSignals(true);
    m_brand->setEditText(d.brand);
    m_material->setEditText(d.material);
    m_type->setEditText(d.type);
    m_color->setEditText(d.colorName);
    for (QWidget *w : std::initializer_list<QWidget *>{m_brand, m_material, m_type, m_color})
        w->blockSignals(false);
    fillLists(d.material, d.colorName);
    m_hex->setText(d.colorHex);
    m_filledMin = m_filledMax = 0; // values of the tag, not filled in
    m_minTemp->setValue(d.minTemp);
    m_maxTemp->setValue(d.maxTemp);
    m_weight->setEditText(d.weight);
    m_diameter->setEditText(d.diameter);
    m_note->setText(d.note);
    m_checks->accept();
    m_ownOpen = false;
    updateStatus();
    m_board->reveal(m_board->current());
}

void OpenSpoolTab::fillFrom(const SpoolmanSpool &spool)
{
    m_card->startOver();
    setData(spooltag::openSpool(spool, *m_db));
    m_ofSpool = true;
    m_ownTemps = osc::filamenttag::valuesOf(spool.core).nozzle > 0;
    m_banner->setSpool(spool.id, filamentNames());
}

QStringList OpenSpoolTab::filamentNames() const
{
    return {m_brand->currentText().trimmed(), m_material->currentText().trimmed(), m_color->currentText().trimmed()};
}

void OpenSpoolTab::endSpool()
{
    m_banner->end();
}

QString OpenSpoolTab::payload() const
{
    return QString::fromUtf8(QJsonDocument(openspool::toJson(data())).toJson(QJsonDocument::Compact));
}

void OpenSpoolTab::populateBrands()
{
    const QSignalBlocker blocker(m_brand);
    const QString brand = m_brand->currentText();
    const QString material = m_material->currentText();
    const QString color = m_color->currentText();
    m_brand->clear();
    for (const Manufacturer &m : m_db->manufacturers())
        m_brand->addItem(m.name);
    m_brand->setCurrentIndex(-1);
    m_brand->setEditText(brand);
    fillLists(material, color);
    updateStatus();
}

// What the chosen brand has; the texts stay
void OpenSpoolTab::fillLists(const QString &material, const QString &color)
{
    const QSignalBlocker b1(m_material);
    const QSignalBlocker b2(m_color);
    m_material->clear();
    m_material->addItems(m_db->materialsOf(m_brand->currentText().trimmed()));
    m_material->setCurrentIndex(-1);
    m_material->setEditText(material);
    m_checks->fillColors(color);
}

void OpenSpoolTab::onBrandChanged()
{
    m_ownOpen = false;
    const QSignalBlocker b1(m_material);
    const QSignalBlocker b2(m_color);
    m_material->clear();
    m_color->clear();
    m_material->addItems(m_db->materialsOf(m_brand->currentText().trimmed()));
    m_material->setCurrentIndex(-1);
    onColorChanged();
}

void OpenSpoolTab::onMaterialChanged()
{
    m_ownOpen = false;
    m_checks->fillColors();
    onColorChanged(); // type follows in FilamentChecks
}

const ColorEntry *OpenSpoolTab::selectedEntry() const
{
    const QString material = m_material->currentText().trimmed();
    if (material.isEmpty())
        return nullptr;
    return m_db->find(m_brand->currentText().trimmed(), material, m_color->currentText().trimmed());
}

void OpenSpoolTab::onColorChanged()
{
    if (m_banner->replacedBy(filamentNames()))
        m_ofSpool = false;
    const ColorEntry *entry = selectedEntry();
    if (entry) {
        // Color code follows in FilamentChecks
        const auto fill = [this](QComboBox *combo, const QStringList &values) {
            const QSignalBlocker blocker(combo);
            const QString kept = m_ofSpool ? combo->currentText() : QString();
            combo->clear();
            combo->addItems(values);
            // Preselect only if there is one value
            combo->setCurrentIndex(values.size() == 1 ? 0 : -1);
            if (!kept.isEmpty())
                combo->setEditText(kept);
        };
        QStringList weights, diameters;
        for (int w : entry->weights)
            weights << QString::number(w);
        for (double d : entry->diameters)
            diameters << QString::number(d);
        fill(m_weight, weights);
        fill(m_diameter, diameters);
    }
    // A free color name keeps typed, read values
    if (entry || (m_minTemp->value() == m_filledMin && m_maxTemp->value() == m_filledMax))
        onTypeChanged();
    else
        updateStatus();
}

void OpenSpoolTab::onTypeChanged()
{
    if (m_ofSpool && m_ownTemps)
        return updateStatus(); // only a gap was filled
    // SpoolmanDB value before the type's default
    const ColorEntry *entry = selectedEntry();
    m_filledMin = entry ? entry->minTemp : 0;
    m_filledMax = entry ? entry->maxTemp : 0;
    openspool::fillTemperatures(m_type->currentText(), &m_filledMin, &m_filledMax);
    const QSignalBlocker b1(m_minTemp);
    const QSignalBlocker b2(m_maxTemp);
    m_minTemp->setValue(m_filledMin);
    m_maxTemp->setValue(m_filledMax);
    updateStatus();
}

void OpenSpoolTab::updateStatus()
{
    const OpenSpoolData d = data();
    const QStringList errors = openspool::validate(d);
    if (payload() == m_blank) // nothing entered yet
        m_size->clear();
    else
        m_size->setText(errors.isEmpty() ? openspool::sizeText(d) : errors.join(u'\n'));
    m_size->setHidden(m_size->text().isEmpty());
    showChoice();
}

// Listed colors are tiles, others need fields
void OpenSpoolTab::showChoice()
{
    const QString name = m_color->currentText().trimmed();
    const QString hex = openspool::normalizeHex(m_hex->text());
    const int tile = m_board->indexOf(name);
    const ColorBoard::Tile listed = m_board->tiles().value(tile);
    const bool same = tile >= 0 && listed.note.isEmpty() && !listed.colors.isEmpty()
                      && hex == listed.colors.first().name().mid(1).toUpper();
    const bool filled = !name.isEmpty() || !m_hex->text().trimmed().isEmpty();
    const bool unlisted = m_board->tiles().isEmpty() && !m_material->currentText().trimmed().isEmpty();
    const bool own = m_ownOpen || (filled && !same) || unlisted;
    m_own->setVisible(own);
    m_hint->setVisible(!own && m_board->tiles().isEmpty());
    m_board->setCurrent(tile >= 0 ? tile : own ? m_board->extra() : -1);
    const QString type = m_type->currentText().trimmed();
    const QString material = m_material->currentText().trimmed();
    m_card->showSpool(m_brand->currentText().trimmed(), material.isEmpty() ? type : material, name,
                      hex.isEmpty() ? QList<QColor>() : QList<QColor>{ui::codeColor(hex)});
}

// ---------------------------------------------------------------------------
// Tag actions
// ---------------------------------------------------------------------------
void OpenSpoolTab::readTag()
{
    m_card->beginAction();
    m_reader->start();
}

void OpenSpoolTab::onReadFinished(bool ok, const QString &error)
{
    const OpenSpoolRead::Result &r = m_reader->result();
    m_protection->selectForTag(r.identity.isValid() ? r.identity.uid : r.ntag.uid);
    if (!ok) {
        if (!error.isEmpty())
            emit logMessage(error);
        return;
    }
    setData(r.data);
    endSpool();
    m_checks->checkRead();
    m_readUid = r.identity.isValid() ? r.identity.uid : r.ntag.uid;
    if (!r.data.others.isEmpty())
        //: %1 = names of fields
        emit logMessage(tr("The tag has fields of other programs. They stay when you write the same filament to it "
                           "again: %1").arg(r.data.others.join(u", "_s)));
}

void OpenSpoolTab::writeTag()
{
    m_card->beginAction();
    // Typed values not yet checked
    if (!m_checks->checkAll()) {
        emit logMessage(tr("A check changed the form; check it and write again."));
        return;
    }
    m_card->beginAction(); // a check may change the card
    m_checks->writing();
    OpenSpoolWrite::Request request;
    request.data = data();
    request.keepsOthers = true;
    request.readUid = m_readUid;
    request.passwordName = m_protection->selectedName();
    request.protection = m_protection->mode();
    m_banner->writeStarted();
    if (!m_writer->start(request)) {
        m_banner->writeEnded(false);
        m_checks->written(false);
    }
}

void OpenSpoolTab::removeProtection()
{
    m_card->beginAction();
    OpenSpoolWrite::Request request;
    request.removeOnly = true;
    request.passwordName = m_protection->selectedName();
    m_writer->start(request);
}

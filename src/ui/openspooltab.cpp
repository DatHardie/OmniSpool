#include "openspooltab.h"

#include "core/filamentdb.h"
#include "core/ndef.h"
#include "core/openspoolread.h"
#include "core/openspoolwrite.h"
#include "core/readerconnection.h"
#include "filamentchecks.h"
#include "uihelpers.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QFontDatabase>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QIcon>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QStyle>
#include <QToolButton>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace {

QComboBox *editableCombo(QWidget *parent, const QString &objectName)
{
    auto *combo = new QComboBox(parent);
    combo->setObjectName(objectName);
    combo->setEditable(true);
    combo->setInsertPolicy(QComboBox::NoInsert);
    return combo;
}

QSpinBox *tempSpin(QWidget *parent, const QString &objectName)
{
    auto *spin = new QSpinBox(parent);
    spin->setObjectName(objectName);
    spin->setRange(0, openspool::MaxTemp);
    spin->setSuffix(u" °C"_s);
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
    auto *root = new QVBoxLayout(this);

    auto *intro = new QLabel(tr("OpenSpool stores the filament data as JSON (NDEF record) on "
                                "an NTAG215/216 tag, readable without any server. OmniSpool also "
                                "writes it onto MIFARE Classic 1K/4K tags (NXP AN1304)."), this);
    intro->setWordWrap(true);
    root->addWidget(intro);

    auto *columns = new QHBoxLayout;
    auto *dataBox = new QGroupBox(tr("Filament data (pick from the database or type freely)"),
                                  this);
    auto *form = new QFormLayout(dataBox);
    m_brand = editableCombo(dataBox, u"brandCombo"_s);
    m_type = editableCombo(dataBox, u"typeCombo"_s);
    m_type->addItems(openspool::filamentTypes());
    m_type->setCurrentIndex(-1);
    m_type->setToolTip(tr("Material type as used by Bambu Studio (OpenSpool field \"type\")."));
    m_material = editableCombo(dataBox, u"materialCombo"_s);
    m_color = editableCombo(dataBox, u"colorCombo"_s);
    m_deleteColor = new QToolButton(dataBox);
    m_deleteColor->setObjectName(u"deleteColor"_s);
    m_deleteColor->setIcon(QIcon::fromTheme(u"edit-delete"_s,
                                            style()->standardIcon(QStyle::SP_TrashIcon)));
    m_deleteColor->setToolTip(tr("Delete own color"));
    m_deleteColor->setAccessibleName(tr("Delete own color"));
    auto *colorRow = new QHBoxLayout;
    colorRow->addWidget(m_color, 1);
    colorRow->addWidget(m_deleteColor);
    m_hex = new QLineEdit(dataBox);
    m_hex->setObjectName(u"colorHex"_s);
    m_hex->setPlaceholderText(tr("e.g. FF8800 (RRGGBB)"));
    m_minTemp = tempSpin(dataBox, u"minTemp"_s);
    m_maxTemp = tempSpin(dataBox, u"maxTemp"_s);
    auto *temps = new QHBoxLayout;
    temps->addWidget(m_minTemp);
    temps->addWidget(new QLabel(u"–"_s, dataBox));
    temps->addWidget(m_maxTemp);
    m_weight = editableCombo(dataBox, u"weightCombo"_s);
    m_diameter = editableCombo(dataBox, u"diameterCombo"_s);
    m_note = new QLineEdit(dataBox);
    m_note->setObjectName(u"noteEdit"_s);
    // Long JSON must wrap, not widen the window
    m_preview = new QPlainTextEdit(dataBox);
    m_preview->setObjectName(u"payloadPreview"_s);
    m_preview->setReadOnly(true);
    m_preview->setWordWrapMode(QTextOption::WrapAnywhere);
    m_preview->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_preview->setFixedHeight(m_preview->fontMetrics().lineSpacing() * 4
                              + 2 * m_preview->frameWidth()
                              + int(2 * m_preview->document()->documentMargin()));
    form->addRow(tr("Brand:"), m_brand);
    form->addRow(tr("Filament type:"), m_type);
    form->addRow(tr("Material (SpoolmanDB):"), m_material);
    form->addRow(tr("Color:"), colorRow);
    form->addRow(tr("Color code (hex):"), m_hex);
    form->addRow(tr("Nozzle temperature:"), temps);
    form->addRow(tr("Weight in g (optional):"), m_weight);
    form->addRow(tr("Diameter in mm (optional):"), m_diameter);
    form->addRow(tr("Note (optional):"), m_note);
    form->addRow(tr("Data for the tag:"), m_preview);
    columns->addWidget(dataBox, 3);

    auto *side = new QVBoxLayout;
    m_protection = new NtagProtectionBox(m_store, this);
    m_protection->setObjectName(u"protectionBox"_s);
    side->addWidget(m_protection);
    auto *actions = new QHBoxLayout;
    m_write = new QPushButton(tr("Write tag"), this);
    m_write->setObjectName(u"openSpoolWrite"_s);
    m_read = new QPushButton(tr("Read tag"), this);
    m_read->setObjectName(u"openSpoolRead"_s);
    actions->addWidget(m_write);
    actions->addWidget(m_read);
    actions->addStretch(1);
    side->addLayout(actions);
    // Here is room for several lines
    m_size = new QLabel(this);
    m_size->setObjectName(u"payloadSize"_s);
    m_size->setWordWrap(true);
    side->addWidget(m_size);
    side->addStretch(1);
    columns->addLayout(side, 2);
    root->addLayout(columns);

    auto *dbBox = new QGroupBox(tr("Filament database"), this);
    auto *dbLayout = new QHBoxLayout(dbBox);
    m_dbInfo = new QLabel(dbBox);
    m_dbInfo->setObjectName(u"filamentDbInfo"_s);
    m_dbInfo->setWordWrap(true);
    m_dbRefresh = new QPushButton(tr("Load SpoolmanDB from the web"), dbBox);
    m_dbRefresh->setObjectName(u"filamentDbRefresh"_s);
    dbLayout->addWidget(m_dbInfo, 1);
    dbLayout->addWidget(m_dbRefresh);
    root->addWidget(dbBox);
    root->addStretch(1);

    connect(m_brand, &QComboBox::currentTextChanged, this, &OpenSpoolTab::onBrandChanged);
    connect(m_material, &QComboBox::currentTextChanged, this, &OpenSpoolTab::onMaterialChanged);
    connect(m_type, &QComboBox::currentTextChanged, this, &OpenSpoolTab::onTypeChanged);
    connect(m_color, &QComboBox::currentTextChanged, this, &OpenSpoolTab::onColorChanged);
    m_checks = new FilamentChecks(m_db, {m_brand, m_type, m_material, m_color, m_hex, m_deleteColor},
                                  this);
    connect(m_checks, &FilamentChecks::logMessage, this, &OpenSpoolTab::logMessage);
    connect(m_checks, &FilamentChecks::formChanged, this, &OpenSpoolTab::updatePreview);
    for (QComboBox *combo : {m_weight, m_diameter})
        connect(combo, &QComboBox::currentTextChanged, this, &OpenSpoolTab::updatePreview);
    for (QLineEdit *edit : {m_hex, m_note})
        connect(edit, &QLineEdit::textChanged, this, &OpenSpoolTab::updatePreview);
    for (QSpinBox *spin : {m_minTemp, m_maxTemp})
        connect(spin, &QSpinBox::valueChanged, this, &OpenSpoolTab::updatePreview);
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
    connect(m_dbRefresh, &QPushButton::clicked, this, [this] {
        emit logMessage(tr("Loading the filament database from SpoolmanDB ..."));
        m_dbRefresh->setEnabled(false);
        m_db->refreshFromInternet();
    });
    connect(m_db, &FilamentDb::refreshed, this, [this](bool ok, const QString &message) {
        emit logMessage(message);
        m_dbRefresh->setEnabled(true);
        if (ok)
            populateBrands();
        updateDatabaseInfo();
    });

    populateBrands();
    updateDatabaseInfo();
}

// ---------------------------------------------------------------------------
// Formular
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
    // Tag-Inhalt ohne Datenbank-Automatik uebernehmen
    for (QWidget *w : std::initializer_list<QWidget *>{m_brand, m_material, m_type, m_color})
        w->blockSignals(true);
    m_brand->setEditText(d.brand);
    m_material->setEditText(d.material);
    m_type->setEditText(d.type);
    m_color->setEditText(d.colorName);
    for (QWidget *w : std::initializer_list<QWidget *>{m_brand, m_material, m_type, m_color})
        w->blockSignals(false);
    m_hex->setText(d.colorHex);
    m_minTemp->setValue(d.minTemp);
    m_maxTemp->setValue(d.maxTemp);
    m_weight->setEditText(d.weight);
    m_diameter->setEditText(d.diameter);
    m_note->setText(d.note);
    m_checks->accept();
    updatePreview();
}

QString OpenSpoolTab::payload() const
{
    return QString::fromUtf8(QJsonDocument(openspool::toJson(data())).toJson(QJsonDocument::Compact));
}

void OpenSpoolTab::populateBrands()
{
    const QSignalBlocker b1(m_brand);
    const QSignalBlocker b2(m_material);
    const QSignalBlocker b3(m_color);
    m_brand->clear();
    for (const Manufacturer &m : m_db->manufacturers())
        m_brand->addItem(m.name);
    m_brand->setCurrentIndex(-1);
    m_material->clear();
    m_color->clear();
    updatePreview();
}

void OpenSpoolTab::onBrandChanged()
{
    const QSignalBlocker b1(m_material);
    const QSignalBlocker b2(m_color);
    m_material->clear();
    m_color->clear();
    for (const Manufacturer &m : m_db->manufacturers()) {
        if (m.name == m_brand->currentText()) {
            m_material->addItems(m.materials);
            break;
        }
    }
    m_material->setCurrentIndex(-1);
    updatePreview();
}

void OpenSpoolTab::onMaterialChanged()
{
    m_checks->fillColors();
    updatePreview(); // type follows in FilamentChecks
}

const ColorEntry *OpenSpoolTab::selectedEntry() const
{
    for (const Manufacturer &m : m_db->manufacturers()) {
        if (m.name != m_brand->currentText())
            continue;
        for (const ColorEntry &c : m.colors) {
            if (c.name == m_color->currentText()
                && c.material.compare(m_material->currentText(), Qt::CaseInsensitive) == 0)
                return &c;
        }
    }
    return nullptr;
}

void OpenSpoolTab::onColorChanged()
{
    const ColorEntry *entry = selectedEntry();
    if (entry) {
        // Color code follows in FilamentChecks
        const auto fill = [](QComboBox *combo, const QStringList &values) {
            const QSignalBlocker blocker(combo);
            combo->clear();
            combo->addItems(values);
            // Nur eindeutige Werte vorbelegen
            combo->setCurrentIndex(values.size() == 1 ? 0 : -1);
        };
        QStringList weights, diameters;
        for (int w : entry->weights)
            weights << QString::number(w);
        for (double d : entry->diameters)
            diameters << QString::number(d);
        fill(m_weight, weights);
        fill(m_diameter, diameters);
    }
    onTypeChanged();
}

void OpenSpoolTab::onTypeChanged()
{
    // SpoolmanDB-Wert vor Standard je Typ
    const ColorEntry *entry = selectedEntry();
    int lo = 0, hi = 0;
    if (entry && entry->minTemp > 0) {
        lo = entry->minTemp;
        hi = entry->maxTemp;
    } else if (!openspool::defaultTemperatures(m_type->currentText(), &lo, &hi)) {
        updatePreview();
        return;
    }
    const QSignalBlocker b1(m_minTemp);
    const QSignalBlocker b2(m_maxTemp);
    m_minTemp->setValue(lo);
    m_maxTemp->setValue(hi);
    updatePreview();
}

void OpenSpoolTab::updatePreview()
{
    const OpenSpoolData d = data();
    m_preview->setPlainText(payload());
    const QStringList errors = openspool::validate(d);
    if (!errors.isEmpty()) {
        m_size->setText(errors.join(u'\n'));
        return;
    }
    const qsizetype size = ndef::wrapTlv(openspool::toNdefMessage(d)).size();
    QStringList fits;
    for (const auto &[type, capacity] : {std::pair{"NTAG213"_L1, 144}, std::pair{"NTAG215"_L1, 496},
                                         std::pair{"NTAG216"_L1, 872}}) {
        if (size <= capacity)
            fits << type;
    }
    // Terminator TLV is optional on MIFARE Classic
    for (int blocks : {64, 256}) {
        if (size - 1 <= mfc::ndefLayout(blocks).capacity)
            fits << (blocks == 64 ? u"MIFARE Classic 1K"_s : u"MIFARE Classic 4K"_s);
    }
    //: %1 = bytes, %2 = list of tag types
    m_size->setText(fits.isEmpty() ? tr("%1 bytes on the tag: too large for every NTAG.").arg(size)
                                   : tr("%1 bytes on the tag, fits %2.").arg(size).arg(fits.join(u", "_s)));
}

void OpenSpoolTab::updateDatabaseInfo()
{
    if (m_db->manufacturers().isEmpty()) {
        m_dbInfo->setText(tr("Not loaded. Use the button to load it from the web."));
        return;
    }
    m_dbInfo->setText(tr("%1 manufacturers, as of %2\nSource: %3")
                          .arg(m_db->manufacturers().size())
                          .arg(m_db->updated(), m_db->source()));
}

// ---------------------------------------------------------------------------
// Tag-Ablaeufe
// ---------------------------------------------------------------------------
void OpenSpoolTab::readTag()
{
    m_reader->start();
}

void OpenSpoolTab::onReadFinished(bool ok, const QString &error)
{
    const OpenSpoolRead::Result &r = m_reader->result();
    // Tag read: preselect its saved password
    const bool tagRead = ok || r.code == u"no_data"_s || r.code == u"invalid_data"_s;
    const QString uid = r.identity.isValid() ? r.identity.uid : r.ntag.uid;
    const QString saved = tagRead && !uid.isEmpty() ? m_store->passwordForUid(uid) : QString();
    if (!saved.isEmpty()) {
        m_protection->selectName(saved);
        emit logMessage(tr("Saved password for this tag: \"%1\".").arg(saved));
    }
    if (!ok) {
        if (!error.isEmpty())
            emit logMessage(error);
        return;
    }
    setData(r.data);
    m_checks->checkRead();
}

void OpenSpoolTab::writeTag()
{
    // Typed values not yet checked
    if (!m_checks->checkAll()) {
        emit logMessage(tr("A check changed the form; check it and write again."));
        return;
    }
    const OpenSpoolData d = data();
    const QStringList errors = openspool::validate(d);
    if (!errors.isEmpty()) {
        for (const QString &e : errors)
            emit logMessage(e);
        return;
    }
    OpenSpoolWrite::Request request;
    request.message = openspool::toNdefMessage(d);
    request.passwordName = m_protection->selectedName();
    switch (m_protection->mode()) {
    case NtagProtectionBox::Mode::None:
        request.protection = OpenSpoolWrite::Protection::None;
        break;
    case NtagProtectionBox::Mode::Password:
        request.protection = OpenSpoolWrite::Protection::Password;
        break;
    case NtagProtectionBox::Mode::Lock:
        request.protection = OpenSpoolWrite::Protection::Lock;
        break;
    }
    m_writer->start(request);
}

void OpenSpoolTab::removeProtection()
{
    OpenSpoolWrite::Request request;
    request.removeOnly = true;
    request.passwordName = m_protection->selectedName();
    m_writer->start(request);
}

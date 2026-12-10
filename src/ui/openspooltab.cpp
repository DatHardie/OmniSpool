#include "openspooltab.h"

#include "core/filamentdb.h"
#include "core/mfcndefjob.h"
#include "core/ndef.h"
#include "core/protocol.h"
#include "core/readerconnection.h"
#include "core/writecheck.h"
#include "filamentchecks.h"
#include "uihelpers.h"
#include "writegate.h"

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
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QSpinBox>
#include <QStyle>
#include <QToolButton>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace {

const auto ActionRead = "openspool_read"_L1;
const auto ActionInspect = "openspool_inspect"_L1;
const auto ActionWrite = "openspool_write"_L1;
const auto ActionProtect = "openspool_protect"_L1;
const auto ActionUnprotect = "openspool_unprotect"_L1;
const auto ActionLock = "openspool_lock"_L1;
const auto ActionSelect = "openspool_select"_L1;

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

QString hex(const QByteArray &bytes)
{
    return QString::fromLatin1(bytes.toHex().toUpper());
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
    m_size = new QLabel(dataBox);
    m_size->setObjectName(u"payloadSize"_s);
    m_size->setWordWrap(true);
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
    form->addRow(QString(), m_size);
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
    connect(m_connection, &ReaderConnection::busyChanged, this, [this](bool busy) {
        m_write->setEnabled(!busy);
        m_read->setEnabled(!busy);
    });
    connect(m_connection, &ReaderConnection::actionFinished, this,
            &OpenSpoolTab::onActionFinished);
    m_mfc = new MfcNdefJob(m_connection, this);
    m_gate = new WriteGate(m_connection, m_store, this);
    connect(m_gate, &WriteGate::logMessage, this, &OpenSpoolTab::logMessage);
    connect(m_gate, &WriteGate::logLink, this, &OpenSpoolTab::logLink);
    connect(m_mfc, &MfcNdefJob::logMessage, this, &OpenSpoolTab::logMessage);
    connect(m_mfc, &MfcNdefJob::finished, this, &OpenSpoolTab::onMfcFinished);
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
    if (startSelect(Flow::Read))
        return;
    const QJsonObject cmd{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_NTAG_READ)}};
    if (m_connection->startAction(ActionRead, tr("Read OpenSpool tag"), cmd))
        emit logMessage(tr("Reading the NTAG ... (place the tag on the reader)"));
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
    const NtagProtectionBox::Mode mode = m_protection->mode();
    if (mode == NtagProtectionBox::Mode::Password && m_protection->selectedName().isEmpty()) {
        emit logMessage(tr("Choose or create a password first."));
        return;
    }
    if (mode == NtagProtectionBox::Mode::Lock
        && QMessageBox::warning(this, tr("Lock tag permanently"),
                                tr("After writing, the tag is locked permanently and can never "
                                   "be changed again. Continue?"),
                                QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
               != QMessageBox::Yes) {
        return;
    }
    m_pending = Pending();
    m_pending.mode = mode;
    m_pending.protectName = m_protection->selectedName();
    m_pending.message = openspool::toNdefMessage(d);
    const QByteArray message = m_pending.message;
    m_gate->start(u"OpenSpool"_s,
                  [message](const taganalysis::Report &r) { return writecheck::openSpool(r, message); },
                  [this] { startSelect(Flow::Write); });
}

void OpenSpoolTab::removeProtection()
{
    m_pending = Pending();
    m_pending.removeOnly = true;
    m_gate->start(u"OpenSpool"_s, writecheck::openSpoolUnprotect,
                  [this] { startSelect(Flow::Remove); });
}

bool OpenSpoolTab::startSelect(Flow flow)
{
    // Older firmware: NTAG only, as before
    if (!m_connection->isOpen() || !m_connection->readerInfo().supports(proto::str(SP_CMD_SELECT)))
        return false;
    m_flow = flow;
    const QJsonObject cmd{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_SELECT)}};
    if (m_connection->startAction(ActionSelect, tr("Identify tag"), cmd))
        emit logMessage(tr("Checking the tag ... (place the tag on the reader)"));
    return true;
}

void OpenSpoolTab::onSelected(const QJsonObject &response)
{
    if (response.value(proto::str(SP_KEY_STATUS)).toString() != proto::str(SP_ST_OK))
        return; // ReaderConnection logs the error
    m_identity = tagid::fromResponse(response);
    emit logMessage(tagid::describe(m_identity));
    if (m_flow != Flow::Read && !m_gate->isCheckedTag(m_identity.uid))
        return;
    if (m_identity.sak == u"00"_s) {
        // Type 2: NTAG flow
        const QJsonObject cmd{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_NTAG_READ)}};
        if (m_flow == Flow::Read)
            m_connection->startAction(ActionRead, tr("Read OpenSpool tag"), cmd);
        else
            m_connection->startAction(ActionInspect, m_flow == Flow::Write ? tr("Write OpenSpool tag")
                                                                         : tr("Remove tag password"),
                                      cmd);
        return;
    }
    const int blocks = m_identity.classicBlocks();
    if (blocks == 64 || blocks == 256) {
        if (m_identity.uidBytes() == 7 && m_flow == Flow::Write) {
            emit logMessage(tr("Note: this tag has a 7-byte UID. OpenSpool's firmware reads such "
                               "MIFARE Classic tags only if it is built with ESPHome 2026.10.0 "
                               "or newer."));
        }
        startMfc();
        return;
    }
    if (blocks == 20)
        emit logMessage(tr("OmniSpool writes NDEF only on MIFARE Classic 1K and 4K."));
    else
        emit logMessage(tr("OpenSpool needs an NTAG21x or a MIFARE Classic 1K/4K tag."));
    if (m_flow != Flow::Read)
        emit logLink(ui::resetHint(m_identity.uid));
}

void OpenSpoolTab::startMfc()
{
    MfcNdefJob::Request request;
    request.uid = m_identity.uid;
    request.tagBlocks = m_identity.classicBlocks();
    QString error;
    if (m_flow == Flow::Read) {
        if (!m_mfc->start(request, &error))
            emit logMessage(error);
        return;
    }
    // Key B is PWD plus PACK
    QStringList names;
    for (const QString &n : {m_store->passwordForUid(m_identity.uid), m_protection->selectedName()}) {
        if (!n.isEmpty() && !names.contains(n))
            names << n;
    }
    QPointer<OpenSpoolTab> self(this);
    fetchKeys(names, {}, [self, request](const QMap<QString, QByteArray> &keys) mutable {
        if (!self)
            return;
        request.keyBCandidates = keys.values();
        if (self->m_flow == Flow::Remove) {
            request.kind = MfcNdefJob::Kind::Protect;
            request.protection = mfc::Protection::None;
        } else {
            request.kind = MfcNdefJob::Kind::Write;
            request.message = self->m_pending.message;
            switch (self->m_pending.mode) {
            case NtagProtectionBox::Mode::None:
                request.protection = mfc::Protection::None;
                break;
            case NtagProtectionBox::Mode::Password:
                request.protection = mfc::Protection::Password;
                request.newKeyB = keys.value(self->m_pending.protectName);
                break;
            case NtagProtectionBox::Mode::Lock:
                request.protection = mfc::Protection::Lock;
                break;
            }
        }
        QString error;
        if (!self->m_mfc->start(request, &error))
            emit self->logMessage(error);
    });
}

void OpenSpoolTab::fetchKeys(QStringList names, QMap<QString, QByteArray> keys, KeysFetched done)
{
    if (names.isEmpty()) {
        done(keys);
        return;
    }
    const QString name = names.takeFirst();
    QPointer<OpenSpoolTab> self(this);
    m_protection->fetch(name, [self, name, names, keys, done](bool ok, const NtagPassword &pw,
                                                              const QString &error) mutable {
        if (!self)
            return;
        if (!ok) {
            emit self->logMessage(error);
            return;
        }
        keys.insert(name, pw.pwd + pw.pack);
        self->fetchKeys(names, keys, done);
    });
}

void OpenSpoolTab::onMfcFinished(bool ok, const QString &error, const QByteArray &message)
{
    if (!ok) {
        emit logMessage(error);
        if (m_flow != Flow::Read)
            emit logLink(ui::resetHint(m_identity.uid));
        return;
    }
    const QString uid = m_identity.uid;
    if (m_flow == Flow::Read) {
        if (m_mfc->protectionKnown()) {
            switch (m_mfc->protection()) {
            case mfc::Protection::None:
                emit logMessage(tr("Protection: none."));
                break;
            case mfc::Protection::Password:
                emit logMessage(tr("Protection: password (key B)."));
                break;
            case mfc::Protection::Lock:
                emit logMessage(tr("Protection: locked (read-only)."));
                break;
            }
        }
        const QString saved = m_store->passwordForUid(uid);
        if (!saved.isEmpty()) {
            m_protection->selectName(saved);
            emit logMessage(tr("Saved password for this tag: \"%1\".").arg(saved));
        }
        showMessage(message);
        return;
    }
    if (m_flow == Flow::Remove) {
        m_store->clearUid(uid);
        emit logMessage(tr("Password protection removed from the tag."));
        return;
    }
    emit logMessage(tr("OpenSpool data written to the MIFARE Classic tag (UID %1).").arg(uid));
    const QString name = m_pending.protectName;
    switch (m_pending.mode) {
    case NtagProtectionBox::Mode::None:
        m_store->clearUid(uid);
        break;
    case NtagProtectionBox::Mode::Lock:
        m_store->clearUid(uid);
        emit logMessage(tr("Tag locked permanently."));
        break;
    case NtagProtectionBox::Mode::Password:
        if (m_protection->isRemembered(name)) {
            m_store->setPasswordForUid(uid, name);
            emit logMessage(tr("Tag protected with password \"%1\" (saved).").arg(name));
        } else {
            m_store->clearUid(uid);
            emit logMessage(tr("Tag protected with password \"%1\". It is not saved: "
                               "write it down.").arg(name));
        }
        break;
    }
}

void OpenSpoolTab::onActionFinished(const QString &actionId, const QJsonObject &response)
{
    const bool ok = response.value(proto::str(SP_KEY_STATUS)).toString() == proto::str(SP_ST_OK);
    if (actionId == ActionSelect) {
        onSelected(response);
        return;
    }
    if (actionId == ActionRead) {
        const ntag::TagInfo tag = ntag::fromResponse(response);
        if (tag.isValid())
            showTag(tag);
    } else if (actionId == ActionInspect) {
        const ntag::TagInfo tag = ntag::fromResponse(response);
        if (tag.isValid())
            onInspected(tag);
        else if (response.value(proto::str(SP_KEY_STATUS)).toString() == proto::str(SP_ST_NTAG))
            emit logMessage(tr("Unexpected answer from the reader (NTAG data)."));
    } else if (actionId == ActionWrite && ok) {
        emit logMessage(tr("OpenSpool data written (%1 bytes, UID %2).")
                            .arg(response.value(proto::str(SP_KEY_BYTES)).toInt())
                            .arg(m_pending.tag.uid));
        sendProtectionStep();
    } else if (actionId == ActionWrite) {
        emit logMessage(tr("Writing failed. The tag may be partly written; write it again."));
        emit logLink(ui::resetHint(m_identity.uid));
    } else if (actionId == ActionProtect && ok) {
        const QString name = m_pending.protectName;
        if (m_protection->isRemembered(name)) {
            m_store->setPasswordForUid(m_pending.tag.uid, name);
            emit logMessage(tr("Tag protected with password \"%1\" (saved).").arg(name));
        } else {
            m_store->clearUid(m_pending.tag.uid);
            emit logMessage(tr("Tag protected with password \"%1\". It is not saved: "
                               "write it down.").arg(name));
        }
    } else if (actionId == ActionUnprotect && ok) {
        m_store->clearUid(m_pending.tag.uid);
        emit logMessage(tr("Password protection removed from the tag."));
    } else if (actionId == ActionLock && ok) {
        m_store->clearUid(m_pending.tag.uid);
        emit logMessage(tr("Tag locked permanently."));
    } else if (actionId == ActionProtect || actionId == ActionUnprotect || actionId == ActionLock) {
        emit logLink(ui::resetHint(m_identity.uid));
    }
}

void OpenSpoolTab::onInspected(const ntag::TagInfo &tag)
{
    m_pending.tag = tag;
    emit logMessage(ntag::describe(tag));
    if (m_pending.removeOnly) {
        if (!tag.isPasswordProtected()) {
            emit logMessage(tr("The tag has no password protection."));
            return;
        }
        withTagPassword(tag, [this] {
            const QJsonObject cmd{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_NTAG_UNPROTECT)},
                                  {proto::str(SP_KEY_UID), m_pending.tag.uid},
                                  {proto::str(SP_KEY_PWD), hex(m_pending.tagPwd)}};
            m_connection->startAction(ActionUnprotect, tr("Remove tag password"), cmd);
        });
        return;
    }
    const ntag::WritePlan plan = ntag::planWrite(tag, m_pending.message);
    if (!plan.error.isEmpty()) {
        emit logMessage(plan.error);
        emit logLink(ui::resetHint(m_identity.uid));
        return;
    }
    if (plan.startPage == 3) {
        emit logMessage(tr("The tag is not NDEF formatted yet: writing the capability container "
                           "(one-time programmable) for the %1.").arg(tag.type));
    }
    withTagPassword(tag, [this] { sendWrite(); });
}

void OpenSpoolTab::withTagPassword(const ntag::TagInfo &tag, std::function<void()> next)
{
    if (!tag.isPasswordProtected()) {
        next();
        return;
    }
    // Gespeicherte Zuordnung vor Auswahl
    QString name = m_store->passwordForUid(tag.uid);
    if (name.isEmpty())
        name = m_protection->selectedName();
    if (name.isEmpty()) {
        emit logMessage(tr("The tag is password-protected. Choose its password and try again."));
        return;
    }
    emit logMessage(tr("The tag is password-protected, using password \"%1\".").arg(name));
    QPointer<OpenSpoolTab> self(this);
    m_protection->fetch(name, [self, next](bool ok, const NtagPassword &pw, const QString &error) {
        if (!self)
            return;
        if (!ok) {
            emit self->logMessage(error);
            return;
        }
        self->m_pending.tagPwd = pw.pwd;
        next();
    });
}

void OpenSpoolTab::sendWrite()
{
    const ntag::WritePlan plan = ntag::planWrite(m_pending.tag, m_pending.message);
    QJsonObject cmd{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_NTAG_WRITE)},
                    {proto::str(SP_KEY_UID), m_pending.tag.uid},
                    {proto::str(SP_KEY_PAGE), plan.startPage},
                    {proto::str(SP_KEY_DATA), hex(plan.bytes)}};
    if (!m_pending.tagPwd.isEmpty())
        cmd.insert(proto::str(SP_KEY_PWD), hex(m_pending.tagPwd));
    m_connection->startAction(ActionWrite, tr("Write OpenSpool tag"), cmd);
}

void OpenSpoolTab::sendProtectionStep()
{
    QJsonObject cmd{{proto::str(SP_KEY_UID), m_pending.tag.uid}};
    if (!m_pending.tagPwd.isEmpty())
        cmd.insert(proto::str(SP_KEY_PWD), hex(m_pending.tagPwd));
    switch (m_pending.mode) {
    case NtagProtectionBox::Mode::None:
        if (!m_pending.tag.isPasswordProtected())
            return;
        cmd.insert(proto::str(SP_KEY_CMD), proto::str(SP_CMD_NTAG_UNPROTECT));
        m_connection->startAction(ActionUnprotect, tr("Remove tag password"), cmd);
        return;
    case NtagProtectionBox::Mode::Lock:
        cmd.insert(proto::str(SP_KEY_CMD), proto::str(SP_CMD_NTAG_LOCK));
        m_connection->startAction(ActionLock, tr("Lock tag permanently"), cmd);
        return;
    case NtagProtectionBox::Mode::Password:
        break;
    }
    QPointer<OpenSpoolTab> self(this);
    m_protection->fetch(m_pending.protectName, [self, cmd](bool ok, const NtagPassword &pw,
                                                           const QString &error) {
        if (!self)
            return;
        if (!ok) {
            emit self->logMessage(error);
            return;
        }
        QJsonObject protect = cmd;
        protect.insert(proto::str(SP_KEY_CMD), proto::str(SP_CMD_NTAG_PROTECT));
        protect.insert(proto::str(SP_KEY_NEWPWD), hex(pw.pwd));
        protect.insert(proto::str(SP_KEY_PACK), hex(pw.pack));
        protect.insert(proto::str(SP_KEY_AUTH0), ntag::ProtectFromPage);
        self->m_connection->startAction(ActionProtect, tr("Protect tag with password"), protect);
    });
}

void OpenSpoolTab::showTag(const ntag::TagInfo &tag)
{
    emit logMessage(ntag::describe(tag));
    const QString saved = m_store->passwordForUid(tag.uid);
    if (!saved.isEmpty()) {
        m_protection->selectName(saved);
        emit logMessage(tr("Saved password for this tag: \"%1\".").arg(saved));
    }
    bool found = false;
    const QByteArray message = ndef::findTlvMessage(tag.data, &found);
    if (!found || message.isEmpty()) {
        emit logMessage(tr("No NDEF data on the tag (empty or not formatted)."));
        return;
    }
    showMessage(message);
}

void OpenSpoolTab::showMessage(const QByteArray &message)
{
    OpenSpoolData d;
    QString error;
    if (!openspool::fromNdefMessage(message, &d, &error)) {
        emit logMessage(error);
        return;
    }
    setData(d);
    emit logMessage(tr("OpenSpool data read: %1 %2, #%3, %4-%5 °C.")
                        .arg(d.brand, d.type, d.colorHex)
                        .arg(d.minTemp)
                        .arg(d.maxTemp));
    m_checks->checkRead();
}

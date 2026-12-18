#include "openprinttagtab.h"

#include "core/filamentdb.h"
#include "core/openprinttag.h"
#include "core/openprinttagread.h"
#include "core/openspool.h"
#include "core/readerconnection.h"
#include "filamentchecks.h"
#include "ntagprotectionbox.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QDateTime>
#include <QFontDatabase>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QTableWidget>
#include <QTimeZone>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace {

const opt::Spec &spec()
{
    return opt::Spec::shipped();
}

// Form fields besides the line edits
const QStringList &formFields()
{
    static const QStringList names{u"brand_name"_s, u"material_name"_s, u"primary_color"_s,
                                   u"material_class"_s, u"material_type"_s, u"tags"_s};
    return names;
}

QString itemText(const opt::Item &item)
{
    return item.display.isEmpty() ? item.name : item.name + u" – "_s + item.display;
}

// A value as text for a line edit
QString valueText(const opt::Field &f, const QJsonValue &v)
{
    if (f.type == opt::Type::Timestamp && v.isDouble()) {
        const QDateTime t = QDateTime::fromSecsSinceEpoch(v.toInteger(), QTimeZone::UTC);
        return t.toString(Qt::ISODate);
    }
    if (v.isString())
        return v.toString();
    if (v.isBool())
        return v.toBool() ? u"true"_s : u"false"_s;
    if (v.isArray()) {
        QStringList parts;
        for (const QJsonValue &x : v.toArray())
            parts << (x.isString() ? x.toString() : QString::number(x.toDouble(), 'g', 15));
        return parts.join(u", "_s);
    }
    return v.isDouble() ? QString::number(v.toDouble(), 'g', 15) : QString();
}

// Text to a value; empty: null
QJsonValue textValue(const opt::Field &f, const QString &text, QStringList *errors)
{
    const QString t = text.trimmed();
    if (t.isEmpty())
        return QJsonValue::Null;
    const auto number = [](const QString &s, bool *ok) {
        return QLocale::c().toDouble(QString(s).replace(u',', u'.'), ok);
    };
    bool ok = false;
    switch (f.type) {
    case opt::Type::Timestamp: {
        const qint64 secs = t.toLongLong(&ok);
        if (ok)
            return secs;
        QDateTime when = QDateTime::fromString(t, Qt::ISODate);
        if (!when.isValid()) {
            const QDate day = QDate::fromString(t, Qt::ISODate);
            if (day.isValid())
                when = QDateTime(day, QTime(0, 0), QTimeZone::UTC);
        } else if (when.timeSpec() == Qt::LocalTime) {
            when.setTimeZone(QTimeZone::UTC); // no zone given: UTC
        }
        if (when.isValid())
            return when.toSecsSinceEpoch();
        //: %1 = field
        *errors << QCoreApplication::translate("OpenPrintTagTab", "%1: not a date (YYYY-MM-DD).").arg(f.name);
        return QJsonValue::Undefined;
    }
    case opt::Type::Int: {
        const qint64 i = t.toLongLong(&ok);
        return ok ? QJsonValue(i) : QJsonValue(t);
    }
    case opt::Type::Number: {
        const double d = number(t, &ok);
        return ok ? QJsonValue(d) : QJsonValue(t);
    }
    case opt::Type::Enum: {
        const int i = t.toInt(&ok);
        return ok ? QJsonValue(i) : QJsonValue(t);
    }
    case opt::Type::EnumArray: {
        QJsonArray out;
        for (const QString &part : t.split(u',', Qt::SkipEmptyParts)) {
            const int i = part.trimmed().toInt(&ok);
            out << (ok ? QJsonValue(i) : QJsonValue(part.trimmed()));
        }
        return out;
    }
    case opt::Type::ColorLab: {
        QJsonArray out;
        for (const QString &part : t.split(u',')) {
            const double d = number(part.trimmed(), &ok);
            out << (ok ? QJsonValue(d) : QJsonValue(part.trimmed()));
        }
        return out;
    }
    case opt::Type::Bool:
        return t == u"true"_s ? QJsonValue(true) : t == u"false"_s ? QJsonValue(false) : QJsonValue(t);
    case opt::Type::String:
    case opt::Type::ColorRgba:
    case opt::Type::Uuid:
        break;
    }
    return t;
}

// Main region per chip, for the size note
QList<std::pair<QString, int>> mainCapacities()
{
    static const QList<std::pair<QString, int>> out = [] {
        QList<std::pair<QString, int>> list;
        for (const auto &[chip, usable] : {std::pair{u"ICODE SLIX2"_s, 316},
                                           std::pair{u"ST25DV04KC"_s, 512},
                                           std::pair{u"ICODE SLIX"_s, 112}}) {
            QString error;
            const opt::Record r = opt::parseTag(opt::initialize(opt::layoutFor(usable, 4, true), &error));
            list << std::pair{chip, r.main.size};
        }
        return list;
    }();
    return out;
}

} // namespace

OpenPrintTagTab::OpenPrintTagTab(FilamentDb *database, ReaderConnection *connection,
                                 PasswordStore *store, QWidget *parent)
    : QWidget(parent)
    , m_db(database)
    , m_connection(connection)
    , m_store(store)
{
    auto *root = new QVBoxLayout(this);
    auto *intro = new QLabel(this);
    intro->setWordWrap(true);
    intro->setTextFormat(Qt::RichText);
    intro->setOpenExternalLinks(true);
    intro->setText(tr("<a href=\"https://openprinttag.org\">OpenPrintTag</a> stores the material "
                      "data as CBOR on an NFC-V tag (ISO 15693), made for the ICODE SLIX2. It "
                      "needs a reader chip with NFC-V: PN5180, CLRC663, PN7150 or PN7160."));
    root->addWidget(intro);

    auto *columns = new QHBoxLayout;
    auto *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto *dataBox = new QGroupBox(tr("Material data (pick from the database or type freely)"));
    scroll->setWidget(dataBox);
    auto *form = new QFormLayout(dataBox);
    form->setRowWrapPolicy(QFormLayout::WrapLongRows); // narrow windows
    const auto combo = [dataBox](const QString &name, bool editable) {
        auto *c = new QComboBox(dataBox);
        c->setObjectName(name);
        // Long list texts must not widen the form
        c->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        c->setMinimumContentsLength(8);
        c->setEditable(editable);
        if (editable)
            c->setInsertPolicy(QComboBox::NoInsert);
        return c;
    };
    const auto edit = [this, dataBox](const QString &field, const QString &placeholder = {}) {
        auto *e = new QLineEdit(dataBox);
        e->setObjectName(u"opt_"_s + field);
        e->setPlaceholderText(placeholder.isEmpty() ? tr("not set") : placeholder);
        m_edits.insert(field, e);
        return e;
    };
    const auto pair = [dataBox](QWidget *a, QWidget *b) {
        auto *row = new QHBoxLayout;
        row->addWidget(a);
        row->addWidget(new QLabel(u"–"_s, dataBox));
        row->addWidget(b);
        return row;
    };
    m_brand = combo(u"optBrand"_s, true);
    m_dbMaterial = combo(u"optDbMaterial"_s, true);
    m_dbMaterial->setToolTip(tr("Only to pick from the database; OpenPrintTag stores the "
                                "material type below."));
    m_name = combo(u"optName"_s, true);
    m_hex = new QLineEdit(dataBox);
    m_hex->setObjectName(u"optColor"_s);
    m_hex->setPlaceholderText(tr("e.g. FF8800 (RRGGBB or RRGGBBAA)"));
    m_class = combo(u"optClass"_s, false);
    for (const opt::Item &i : spec().items(u"material_class"_s))
        m_class->addItem(itemText(i), i.name);
    m_type = combo(u"optType"_s, false);
    m_type->addItem(tr("not set"), QJsonValue(QJsonValue::Null).toVariant());
    for (const opt::Item &i : spec().items(u"material_type"_s))
        m_type->addItem(itemText(i), i.name);
    m_tags = new QListWidget(dataBox);
    m_tags->setObjectName(u"optTags"_s);
    for (const opt::Item &i : spec().items(u"tags"_s)) {
        auto *item = new QListWidgetItem(i.display.isEmpty() ? i.name : i.display, m_tags);
        item->setData(Qt::UserRole, i.name);
        item->setFlags(Qt::ItemIsUserCheckable | Qt::ItemIsEnabled);
        item->setCheckState(Qt::Unchecked);
    }
    m_tags->setFixedHeight(m_tags->fontMetrics().lineSpacing() * 5);

    form->addRow(tr("Brand:"), m_brand);
    form->addRow(tr("Material in the database:"), m_dbMaterial);
    form->addRow(tr("Material name:"), m_name);
    form->addRow(tr("Color code (hex):"), m_hex);
    form->addRow(tr("Material class:"), m_class);
    form->addRow(tr("Material type:"), m_type);
    form->addRow(tr("Material tags:"), m_tags);
    form->addRow(tr("Nozzle temperature in °C:"),
                 pair(edit(u"min_print_temperature"_s, tr("min")), edit(u"max_print_temperature"_s, tr("max"))));
    form->addRow(tr("Preheat temperature in °C:"), edit(u"preheat_temperature"_s));
    form->addRow(tr("Bed temperature in °C:"),
                 pair(edit(u"min_bed_temperature"_s, tr("min")), edit(u"max_bed_temperature"_s, tr("max"))));
    form->addRow(tr("Density in g/cm³:"), edit(u"density"_s));
    form->addRow(tr("Diameter in mm:"), edit(u"filament_diameter"_s, tr("not set (1.75)")));
    form->addRow(tr("Net weight in g:"),
                 pair(edit(u"nominal_netto_full_weight"_s, tr("nominal")),
                      edit(u"actual_netto_full_weight"_s, tr("actual"))));
    form->addRow(tr("Length in mm:"), pair(edit(u"nominal_full_length"_s, tr("nominal")),
                                           edit(u"actual_full_length"_s, tr("actual"))));
    form->addRow(tr("Empty spool in g:"), edit(u"empty_container_weight"_s));
    form->addRow(tr("GTIN:"), edit(u"gtin"_s));
    form->addRow(tr("Manufactured (UTC):"), edit(u"manufactured_date"_s, tr("YYYY-MM-DD, not set")));
    m_used = new QLineEdit(dataBox);
    m_used->setObjectName(u"optUsed"_s);
    m_used->setPlaceholderText(tr("not set"));
    m_remaining = new QLabel(dataBox);
    auto *usedRow = new QHBoxLayout;
    usedRow->addWidget(m_used);
    usedRow->addWidget(m_remaining, 1);
    form->addRow(tr("Used in g (aux):"), usedRow);

    m_other = new QTableWidget(0, 2, dataBox);
    m_other->setObjectName(u"optOther"_s);
    m_other->setHorizontalHeaderLabels({tr("Field"), tr("Value")});
    m_other->horizontalHeader()->setStretchLastSection(true);
    m_other->verticalHeader()->hide();
    m_other->setFixedHeight(m_other->fontMetrics().lineSpacing() * 7);
    m_otherField = combo(u"optOtherField"_s, false);
    for (opt::Region region : {opt::Region::Main, opt::Region::Aux}) {
        for (const opt::Field &f : spec().fields(region)) {
            const bool inForm = formFields().contains(f.name) || m_edits.contains(f.name)
                                || f.name == u"consumed_weight"_s;
            if (!inForm || region == opt::Region::Aux)
                m_otherField->addItem(region == opt::Region::Aux ? u"aux."_s + f.name : f.name);
        }
    }
    m_otherField->removeItem(m_otherField->findText(u"aux.consumed_weight"_s));
    auto *addOther = new QPushButton(tr("Add field"), dataBox);
    addOther->setObjectName(u"optOtherAdd"_s);
    auto *removeOther = new QPushButton(tr("Remove field"), dataBox);
    removeOther->setObjectName(u"optOtherRemove"_s);
    auto *otherRow = new QHBoxLayout;
    otherRow->addWidget(m_otherField, 1);
    otherRow->addWidget(addOther);
    otherRow->addWidget(removeOther);
    form->addRow(tr("Other fields:"), m_other);
    form->addRow(QString(), otherRow);
    columns->addWidget(scroll, 3);

    auto *side = new QVBoxLayout;
    auto *modeBox = new QGroupBox(tr("Writing"), this);
    auto *modeLayout = new QVBoxLayout(modeBox);
    m_change = new QRadioButton(tr("Change these fields, keep the others"), modeBox);
    m_change->setObjectName(u"optChange"_s);
    m_change->setChecked(true);
    m_newSpool = new QRadioButton(tr("New spool: remove all other data first"), modeBox);
    m_newSpool->setObjectName(u"optNewSpool"_s);
    modeLayout->addWidget(m_change);
    modeLayout->addWidget(m_newSpool);
    side->addWidget(modeBox);
    m_protection = new NtagProtectionBox(m_store, this, u"opt_"_s);
    m_protection->setObjectName(u"optProtection"_s);
    m_protection->setToolTip(tr("Password and lock work on ICODE SLIX2 tags; the aux region "
                                "always stays writable."));
    side->addWidget(m_protection);
    auto *actions = new QHBoxLayout;
    m_write = new QPushButton(tr("Write tag"), this);
    m_write->setObjectName(u"optWrite"_s);
    m_read = new QPushButton(tr("Read tag"), this);
    m_read->setObjectName(u"optRead"_s);
    actions->addWidget(m_write);
    actions->addWidget(m_read);
    actions->addStretch(1);
    side->addLayout(actions);
    m_status = new QLabel(this);
    m_status->setObjectName(u"optStatus"_s);
    m_status->setWordWrap(true);
    side->addWidget(m_status);
    m_preview = new QPlainTextEdit(this);
    m_preview->setObjectName(u"optPreview"_s);
    m_preview->setReadOnly(true);
    m_preview->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    side->addWidget(m_preview, 1);
    columns->addLayout(side, 2);
    root->addLayout(columns, 1);

    m_dbInfo = new QLabel(this);
    m_dbInfo->setObjectName(u"optDbInfo"_s);
    m_dbInfo->setWordWrap(true);
    root->addWidget(m_dbInfo);

    connect(m_brand, &QComboBox::currentTextChanged, this, &OpenPrintTagTab::onBrandChanged);
    connect(m_dbMaterial, &QComboBox::currentTextChanged, this, &OpenPrintTagTab::onMaterialChanged);
    connect(m_name, &QComboBox::currentTextChanged, this, &OpenPrintTagTab::onNameChanged);
    m_checks = new FilamentChecks(m_db, {m_brand, nullptr, m_dbMaterial, m_name, m_hex, nullptr}, this);
    connect(m_checks, &FilamentChecks::logMessage, this, &OpenPrintTagTab::logMessage);
    connect(m_checks, &FilamentChecks::formChanged, this, &OpenPrintTagTab::updatePreview);
    for (QLineEdit *e : m_edits.values() + QList<QLineEdit *>{m_hex, m_used})
        connect(e, &QLineEdit::textChanged, this, &OpenPrintTagTab::updatePreview);
    for (QComboBox *c : {m_class, m_type})
        connect(c, &QComboBox::currentIndexChanged, this, &OpenPrintTagTab::updatePreview);
    connect(m_tags, &QListWidget::itemChanged, this, &OpenPrintTagTab::updatePreview);
    connect(m_other, &QTableWidget::itemChanged, this, &OpenPrintTagTab::updatePreview);
    connect(addOther, &QPushButton::clicked, this, &OpenPrintTagTab::addOtherField);
    connect(removeOther, &QPushButton::clicked, this, [this] {
        m_other->removeRow(m_other->currentRow());
        updatePreview();
    });
    connect(m_write, &QPushButton::clicked, this, &OpenPrintTagTab::writeTag);
    connect(m_read, &QPushButton::clicked, this, &OpenPrintTagTab::readTag);
    connect(m_protection, &NtagProtectionBox::removeProtectionRequested, this,
            &OpenPrintTagTab::removeProtection);
    connect(m_protection, &NtagProtectionBox::logMessage, this, &OpenPrintTagTab::logMessage);
    for (QPushButton *b : {m_write, m_read, m_protection->removeButton()})
        ui::needsReader(b, m_connection);
    m_writer = new OpenPrintTagWrite(m_connection, m_store, &m_asker, this);
    // Session passwords of the box first
    m_writer->setFetch([this](const QString &name, PasswordStore::Fetched done) {
        m_protection->fetch(name, std::move(done));
    });
    connect(m_writer, &OpenPrintTagWrite::logMessage, this, &OpenPrintTagTab::logMessage);
    connect(m_writer, &OpenPrintTagWrite::hint, this,
            [this](const Hint &h) { emit logLink(ui::linkFor(h)); });
    m_reader = new OpenPrintTagRead(m_connection, this);
    connect(m_reader, &OpenPrintTagRead::logMessage, this, &OpenPrintTagTab::logMessage);
    connect(m_reader, &OpenPrintTagRead::finished, this, &OpenPrintTagTab::onReadFinished);
    connect(m_db, &FilamentDb::refreshed, this, [this](bool ok) {
        if (ok)
            populateBrands();
        updateDatabaseInfo();
    });
    populateBrands();
    updateDatabaseInfo();
}

opt::Request OpenPrintTagTab::request(QStringList *errors) const
{
    QStringList none;
    QStringList &out = errors ? *errors : none;
    opt::Request r;
    const auto text = [](const QString &t) { return t.trimmed().isEmpty() ? QJsonValue(QJsonValue::Null)
                                                                          : QJsonValue(t.trimmed()); };
    r.main.insert(u"brand_name"_s, text(m_brand->currentText()));
    r.main.insert(u"material_name"_s, text(m_name->currentText()));
    const QString hex = openspool::normalizeHex(m_hex->text());
    if (!m_hex->text().trimmed().isEmpty() && hex.isEmpty())
        out << tr("primary_color: use RRGGBB or RRGGBBAA in hex.");
    r.main.insert(u"primary_color"_s, hex.isEmpty() ? QJsonValue(QJsonValue::Null)
                                                    : QJsonValue(u'#' + hex.toLower()));
    r.main.insert(u"material_class"_s, QJsonValue::fromVariant(m_class->currentData()));
    r.main.insert(u"material_type"_s, QJsonValue::fromVariant(m_type->currentData()));
    QJsonArray tags = m_unknownTags;
    for (int i = 0; i < m_tags->count(); ++i) {
        if (m_tags->item(i)->checkState() == Qt::Checked)
            tags << m_tags->item(i)->data(Qt::UserRole).toString();
    }
    r.main.insert(u"tags"_s, tags.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(tags));
    for (auto it = m_edits.begin(); it != m_edits.end(); ++it)
        r.main.insert(it.key(), textValue(*spec().field(opt::Region::Main, it.key()), it.value()->text(), &out));
    r.aux.insert(u"consumed_weight"_s,
                 textValue(*spec().field(opt::Region::Aux, u"consumed_weight"_s), m_used->text(), &out));
    QStringList inTable;
    for (int row = 0; row < m_other->rowCount(); ++row) {
        const QString name = m_other->item(row, 0)->text();
        const bool aux = name.startsWith(u"aux."_s);
        const QString field = aux ? name.mid(4) : name;
        const opt::Field *f = spec().field(aux ? opt::Region::Aux : opt::Region::Main, field);
        const QTableWidgetItem *value = m_other->item(row, 1);
        if (f)
            (aux ? r.aux : r.main).insert(field, textValue(*f, value ? value->text() : QString(), &out));
        inTable << name;
    }
    // Removed from the table: removed from the tag
    for (const QString &name : m_readOther) {
        if (!inTable.contains(name))
            (name.startsWith(u"aux."_s) ? r.aux : r.main).insert(name.startsWith(u"aux."_s) ? name.mid(4) : name,
                                                               QJsonValue::Null);
    }
    for (QJsonObject *o : {&r.main, &r.aux}) {
        for (const QString &k : o->keys()) {
            if (o->value(k).isUndefined())
                o->remove(k);
        }
    }
    // Invalid on the read tag, empty here: kept
    r.keepInvalid = m_keptRaw;
    r.readUid = m_readUid;
    r.clear = m_newSpool->isChecked();
    if (r.clear) {
        // New spool: new ID, nothing used
        r.main.remove(u"instance_uuid"_s);
        r.aux.remove(u"consumed_weight"_s);
    }
    switch (m_protection->mode()) {
    case NtagProtectionBox::Mode::None:
        r.protection = TagProtection::None;
        break;
    case NtagProtectionBox::Mode::Password:
        r.protection = TagProtection::Password;
        break;
    case NtagProtectionBox::Mode::Lock:
        r.protection = TagProtection::Lock;
        break;
    }
    out << opt::inputErrors(r);
    return r;
}

void OpenPrintTagTab::setFields(const QJsonObject &main, const QJsonObject &aux)
{
    m_keptRaw.clear();
    m_readUid.clear();
    m_fromDb.clear();
    for (QWidget *w : std::initializer_list<QWidget *>{m_brand, m_dbMaterial, m_name})
        w->blockSignals(true);
    m_brand->setEditText(main.value(u"brand_name"_s).toString());
    m_dbMaterial->setEditText(QString());
    m_name->setEditText(main.value(u"material_name"_s).toString());
    for (QWidget *w : std::initializer_list<QWidget *>{m_brand, m_dbMaterial, m_name})
        w->blockSignals(false);
    m_hex->setText(main.value(u"primary_color"_s).toString().remove(u'#').toUpper());
    const auto select = [](QComboBox *c, const QJsonValue &v) {
        int i = c->findData(v.toVariant());
        if (i < 0 && !v.isNull() && !v.isUndefined()) {
            c->addItem(valueText(opt::Field(), v), v.toVariant()); // unknown item: kept
            i = c->count() - 1;
        }
        c->setCurrentIndex(std::max(0, i));
    };
    select(m_class, main.value(u"material_class"_s));
    select(m_type, main.value(u"material_type"_s));
    m_unknownTags = {};
    QStringList tags;
    for (const QJsonValue &t : main.value(u"tags"_s).toArray()) {
        if (t.isString())
            tags << t.toString();
        else
            m_unknownTags << t;
    }
    const QSignalBlocker blocker(m_tags);
    for (int i = 0; i < m_tags->count(); ++i)
        m_tags->item(i)->setCheckState(tags.contains(m_tags->item(i)->data(Qt::UserRole).toString())
                                           ? Qt::Checked : Qt::Unchecked);
    for (auto it = m_edits.begin(); it != m_edits.end(); ++it)
        it.value()->setText(valueText(*spec().field(opt::Region::Main, it.key()), main.value(it.key())));
    m_used->setText(valueText(opt::Field(), aux.value(u"consumed_weight"_s)));
    {
        const QSignalBlocker tableBlocker(m_other);
        m_other->setRowCount(0);
        m_readOther.clear();
        for (const auto &[region, data] : {std::pair{opt::Region::Main, &main},
                                           std::pair{opt::Region::Aux, &aux}}) {
            for (auto it = data->begin(); it != data->end(); ++it) {
                const bool inForm = region == opt::Region::Main
                                        ? formFields().contains(it.key()) || m_edits.contains(it.key())
                                        : it.key() == u"consumed_weight"_s;
                if (inForm)
                    continue;
                const QString name = region == opt::Region::Aux ? u"aux."_s + it.key() : it.key();
                setOther(name, it.value());
                m_readOther << name;
            }
        }
    }
    m_checks->accept();
    updatePreview();
}

void OpenPrintTagTab::setOther(const QString &name, const QJsonValue &value)
{
    const bool aux = name.startsWith(u"aux."_s);
    const opt::Field *f = spec().field(aux ? opt::Region::Aux : opt::Region::Main, aux ? name.mid(4) : name);
    int row = 0;
    while (row < m_other->rowCount() && m_other->item(row, 0)->text() != name)
        ++row;
    if (row == m_other->rowCount())
        m_other->insertRow(row);
    auto *key = new QTableWidgetItem(name);
    key->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    if (f && !f->unit.isEmpty())
        key->setToolTip(f->unit);
    m_other->setItem(row, 0, key);
    m_other->setItem(row, 1, new QTableWidgetItem(f ? valueText(*f, value) : QString()));
}

void OpenPrintTagTab::addOtherField()
{
    const QString name = m_otherField->currentText();
    if (name.isEmpty())
        return;
    setOther(name, QJsonValue::Null);
    m_other->setCurrentCell(m_other->rowCount() - 1, 1);
    m_other->editItem(m_other->currentItem());
}

void OpenPrintTagTab::populateBrands()
{
    const QSignalBlocker b1(m_brand);
    const QSignalBlocker b2(m_dbMaterial);
    const QSignalBlocker b3(m_name);
    const QString brand = m_brand->currentText();
    m_brand->clear();
    for (const Manufacturer &m : m_db->manufacturers())
        m_brand->addItem(m.name);
    m_brand->setCurrentIndex(-1);
    m_brand->setEditText(brand);
    updatePreview();
}

void OpenPrintTagTab::onBrandChanged()
{
    const QSignalBlocker b1(m_dbMaterial);
    const QSignalBlocker b2(m_name);
    m_dbMaterial->clear();
    m_name->clear();
    for (const Manufacturer &m : m_db->manufacturers()) {
        if (m.name == m_brand->currentText()) {
            m_dbMaterial->addItems(m.materials);
            break;
        }
    }
    m_dbMaterial->setCurrentIndex(-1);
    updatePreview();
}

void OpenPrintTagTab::onMaterialChanged()
{
    m_checks->fillColors();
    // Only an exact match with the list
    const int i = m_type->findData(m_dbMaterial->currentText().trimmed(), Qt::UserRole,
                                   Qt::MatchFixedString);
    if (i > 0)
        m_type->setCurrentIndex(i);
    updatePreview();
}

const ColorEntry *OpenPrintTagTab::selectedEntry() const
{
    for (const Manufacturer &m : m_db->manufacturers()) {
        if (m.name != m_brand->currentText())
            continue;
        for (const ColorEntry &c : m.colors) {
            if (c.name == m_name->currentText()
                && c.material.compare(m_dbMaterial->currentText(), Qt::CaseInsensitive) == 0)
                return &c;
        }
    }
    return nullptr;
}

// SpoolmanDB values; only unique ones
void OpenPrintTagTab::onNameChanged()
{
    // Values of the last pick go, unless edited
    for (auto it = m_fromDb.begin(); it != m_fromDb.end(); ++it) {
        if (m_edits.value(it.key())->text() == it.value())
            m_edits.value(it.key())->clear();
    }
    m_fromDb.clear();
    const ColorEntry *e = selectedEntry();
    if (!e) {
        updatePreview();
        return;
    }
    const auto set = [this](const QString &field, double value) {
        if (value <= 0)
            return;
        const QString text = QString::number(value, 'g', 15);
        m_edits.value(field)->setText(text);
        m_fromDb.insert(field, text);
    };
    set(u"min_print_temperature"_s, e->minTemp);
    set(u"max_print_temperature"_s, e->maxTemp);
    set(u"min_bed_temperature"_s, e->minBed);
    set(u"max_bed_temperature"_s, e->maxBed);
    set(u"density"_s, e->density);
    if (e->diameters.size() == 1)
        set(u"filament_diameter"_s, e->diameters.first());
    if (e->weights.size() == 1) {
        set(u"nominal_netto_full_weight"_s, e->weights.first());
        if (e->spoolWeights.contains(e->weights.first()))
            set(u"empty_container_weight"_s, e->spoolWeights.value(e->weights.first()));
    }
    updatePreview();
}

void OpenPrintTagTab::updatePreview()
{
    QStringList errors;
    const opt::Request r = request(&errors);
    QJsonObject main, aux;
    for (auto it = r.main.begin(); it != r.main.end(); ++it) {
        if (!it->isNull())
            main.insert(it.key(), *it);
    }
    for (auto it = r.aux.begin(); it != r.aux.end(); ++it) {
        if (!it->isNull())
            aux.insert(it.key(), *it);
    }
    m_preview->setPlainText(QString::fromUtf8(
        QJsonDocument(QJsonObject{{u"main"_s, main}, {u"aux"_s, aux}}).toJson(QJsonDocument::Indented)));
    const QJsonValue used = aux.value(u"consumed_weight"_s);
    const QJsonValue full = main.contains(u"actual_netto_full_weight"_s)
                                ? main.value(u"actual_netto_full_weight"_s)
                                : main.value(u"nominal_netto_full_weight"_s);
    m_remaining->setText(used.isDouble() && full.isDouble()
                             //: %1 = grams
                             ? tr("remaining %1 g").arg(full.toDouble() - used.toDouble())
                             : QString());
    if (!errors.isEmpty()) {
        m_status->setText(errors.join(u'\n'));
        return;
    }
    QList<opt::Entry> entries;
    opt::apply(spec(), opt::Region::Main, main, {}, &entries, &errors);
    const qsizetype size = opt::encodeSection(entries, true).size();
    QStringList room;
    for (const auto &[chip, capacity] : mainCapacities())
        room << (size <= capacity
                     //: %1 = chip, %2 = bytes
                     ? tr("%1 (%2)")
                     //: %1 = chip, %2 = bytes; the main data does not fit
                     : tr("%1 (%2, too small)"))
                    .arg(chip)
                    .arg(capacity);
    //: %1 = bytes, %2 = chips with the bytes of their main region
    m_status->setText(tr("Main section: %1 bytes. Room on a new tag: %2. On a tag that holds "
                         "OpenPrintTag already, the room it has counts.")
                          .arg(size)
                          .arg(room.join(u", "_s)));
}

void OpenPrintTagTab::updateDatabaseInfo()
{
    if (m_db->manufacturers().isEmpty()) {
        m_dbInfo->setText(tr("Filament database: not loaded (the OpenSpool tab loads it from the web)."));
        return;
    }
    //: %1 = number, %2 = date, %3 = source; %4, %5: same for the lists
    m_dbInfo->setText(tr("Filament database: %1 manufacturers, as of %2 (%3). OpenPrintTag lists: %4, "
                         "as of %5.")
                          .arg(m_db->manufacturers().size())
                          .arg(m_db->updated(), m_db->source(), spec().source(), spec().updated()));
}

void OpenPrintTagTab::readTag()
{
    m_reader->start();
}

void OpenPrintTagTab::onReadFinished(bool ok)
{
    const OpenPrintTagRead::Result &r = m_reader->result();
    const QString uid = r.report.identity.uid;
    const QString saved = uid.isEmpty() ? QString() : m_store->passwordForUid(uid);
    if (!saved.isEmpty()) {
        m_protection->selectName(saved);
        emit logMessage(tr("Saved password for this tag: \"%1\".").arg(saved));
    }
    if (!ok)
        return;
    setFields(r.data.value(u"main"_s).toObject(), r.data.value(u"aux"_s).toObject());
    m_readUid = uid;
    for (opt::Region region : {opt::Region::Main, opt::Region::Aux}) {
        const QString prefix = region == opt::Region::Aux ? u"aux."_s : u"main."_s;
        const QJsonObject raw = r.unknown.value(opt::regionName(region)).toObject();
        const QJsonObject shown = r.data.value(opt::regionName(region)).toObject();
        for (const QString &hexKey : raw.keys()) {
            const int key = opt::intKey(QByteArray::fromHex(hexKey.toLatin1()));
            for (const opt::Field &f : spec().fields(region)) {
                // Second copy of a shown field: not kept
                if (f.key == key && !shown.contains(f.name))
                    m_keptRaw << prefix + f.name;
            }
        }
    }
    if (!r.unknown.isEmpty())
        emit logMessage(tr("The tag holds fields unknown to OmniSpool; writing keeps them."));
    const QString protection = r.protection.toString();
    if (protection == u"password"_s)
        emit logMessage(tr("Protection: password (ICODE SLIX2 page protection)."));
    else if (protection == u"lock"_s)
        emit logMessage(tr("Protection: locked for good; only the aux region can be written."));
    m_checks->checkRead();
}

void OpenPrintTagTab::writeTag()
{
    if (!m_checks->checkAll()) {
        emit logMessage(tr("A check changed the form; check it and write again."));
        return;
    }
    QStringList errors;
    const opt::Request r = request(&errors);
    if (!errors.isEmpty()) {
        for (const QString &e : errors)
            emit logMessage(e);
        return;
    }
    m_writer->start(r, m_protection->selectedName());
}

void OpenPrintTagTab::removeProtection()
{
    opt::Request r;
    r.unprotectOnly = true;
    m_writer->start(r, m_protection->selectedName());
}

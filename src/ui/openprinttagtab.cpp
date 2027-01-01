#include "openprinttagtab.h"

#include "core/filamentdb.h"
#include "core/openprinttag.h"
#include "core/openprinttagread.h"
#include "core/openspool.h"
#include "core/protocol.h"
#include "core/readerconnection.h"
#include "core/spooltag.h"
#include "colorboard.h"
#include "databaserow.h"
#include "filamentchecks.h"
#include "ntagprotectionbox.h"
#include "spoolbanner.h"
#include "spoolcard.h"
#include "uihelpers.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QDateTime>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QPushButton>
#include <QRadioButton>
#include <QTableWidget>
#include <QToolButton>
#include <QTimeZone>
#include <QVBoxLayout>

#include <tuple>
#include <utility>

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

// Field of a row; "aux." before aux fields
QString otherField(const QTableWidget *table, int row)
{
    return table->item(row, 0)->data(Qt::UserRole).toString();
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
        *errors << QCoreApplication::translate("OpenPrintTagTab", "%1: not a date (YYYY-MM-DD).").arg(opt::fieldLabel(f.name));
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

} // namespace

OpenPrintTagTab::OpenPrintTagTab(FilamentDb *database, ReaderConnection *connection,
                                 PasswordStore *store, QWidget *parent)
    : QWidget(parent)
    , m_db(database)
    , m_connection(connection)
    , m_store(store)
{
    const TagPage page = tagPage(this, u"OpenPrintTag"_s, true);
    m_card = page.card;
    m_banner = new SpoolBanner(this);
    page.choice->addWidget(m_banner);
    auto *missing = new DatabaseRow(u"opt"_s, this);
    page.choice->addWidget(missing);

    const auto combo = [](const QString &name, bool editable, QWidget *parent) {
        auto *c = editable ? new QComboBox(parent) : ui::cutCombo(parent);
        c->setObjectName(name);
        // Long list texts must not widen the form
        c->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        c->setMinimumContentsLength(8);
        c->setEditable(editable);
        if (editable) {
            c->setInsertPolicy(QComboBox::NoInsert);
            ui::showStart(c);
        }
        return c;
    };
    auto *choice = new ui::Card(this);
    m_brand = combo(u"optBrand"_s, true, choice);
    m_dbMaterial = combo(u"optDbMaterial"_s, true, choice);
    QGridLayout *grid = ui::fieldGrid(2);
    grid->addWidget(ui::labelled(tr("Brand"), m_brand, choice), 0, 0);
    grid->addWidget(ui::labelled(tr("Material"), m_dbMaterial, choice), 0, 1);
    choice->setLayout(grid);
    page.choice->addWidget(choice);
    m_board = new ColorBoard(this);
    m_board->setObjectName(u"optBoard"_s);
    m_board->setAccessibleName(tr("Color"));
    m_board->setExtra(tr("Own color"));
    page.choice->addWidget(m_board);
    m_hint = ui::mutedLabel(tr("Choose brand and material to see their colors."), this);
    m_hint->setWordWrap(true);
    page.choice->addWidget(m_hint);

    auto *folds = new ui::Card(this);
    folds->setContentsMargins(18, 4, 18, 4);
    auto *rows = new QVBoxLayout(folds);
    rows->setSpacing(0);
    const auto fold = [folds, rows](const QString &title, const QString &name, int columns) {
        auto *f = new ui::Fold(title, name, folds);
        QGridLayout *fields = ui::fieldGrid(columns);
        f->body()->setLayout(fields);
        rows->addWidget(f);
        return std::pair(f, fields);
    };
    const auto edit = [this](const QString &field, QWidget *parent, const QString &placeholder = {}) {
        auto *e = new QLineEdit(parent);
        e->setObjectName(u"opt_"_s + field);
        e->setPlaceholderText(placeholder);
        m_edits.insert(field, e);
        return e;
    };

    QGridLayout *fields = nullptr;
    std::tie(m_materialFold, fields) = fold(tr("Material"), u"optFoldMaterial"_s, 3);
    QWidget *box = m_materialFold->body();
    m_name = combo(u"optName"_s, true, box);
    QAbstractButton *deleteColor = ui::iconButton(ui::Icon::Delete, tr("Delete own color"), box);
    deleteColor->setObjectName(u"optDeleteColor"_s);
    auto *nameRow = new QHBoxLayout;
    nameRow->addWidget(m_name, 1);
    nameRow->addWidget(deleteColor);
    m_hex = new QLineEdit(box);
    m_hex->setObjectName(u"optColor"_s);
    m_hex->setPlaceholderText(tr("e.g. FF8800 or FF8800CC"));
    auto *hexRow = new QHBoxLayout;
    hexRow->addWidget(m_hex, 1);
    hexRow->addWidget(ui::colorButton(m_hex, true));
    m_type = combo(u"optType"_s, false, box);
    m_type->addItem(tr("not set"), QJsonValue(QJsonValue::Null).toVariant());
    for (const opt::Item &i : spec().items(u"material_type"_s))
        m_type->addItem(itemText(i), i.name);
    m_class = combo(u"optClass"_s, false, box);
    for (const opt::Item &i : spec().items(u"material_class"_s))
        m_class->addItem(itemText(i), i.name);
    fields->addWidget(ui::labelled(tr("Name"), nameRow, box), 0, 0, 1, 2);
    fields->addWidget(ui::labelled(tr("Color code"), hexRow, box), 0, 2);
    fields->addWidget(ui::labelled(tr("Material type"), m_type, box), 1, 0, 1, 3); // long names
    fields->addWidget(ui::labelled(tr("Material class"), m_class, box), 2, 0, 1, 2);

    std::tie(m_temperatureFold, fields) = fold(tr("Temperatures"), u"optFoldTemperatures"_s, 3);
    box = m_temperatureFold->body();
    fields->addWidget(ui::labelled(tr("Nozzle in °C"),
                                   ui::rangeRow(edit(u"min_print_temperature"_s, box, tr("min")),
                                                edit(u"max_print_temperature"_s, box, tr("max"))),
                                   box), 0, 0);
    fields->addWidget(ui::labelled(tr("Bed in °C"),
                                   ui::rangeRow(edit(u"min_bed_temperature"_s, box, tr("min")),
                                                edit(u"max_bed_temperature"_s, box, tr("max"))),
                                   box), 0, 1);
    fields->addWidget(ui::labelled(tr("Preheating in °C"), edit(u"preheat_temperature"_s, box), box), 0, 2);

    std::tie(m_amountFold, fields) = fold(tr("Amount"), u"optFoldAmount"_s, 2);
    box = m_amountFold->body();
    fields->addWidget(ui::labelled(tr("Net weight in g"),
                                   ui::rangeRow(edit(u"nominal_netto_full_weight"_s, box, tr("nominal")),
                                                edit(u"actual_netto_full_weight"_s, box, tr("actual"))),
                                   box), 0, 0);
    fields->addWidget(ui::labelled(tr("Length in mm"),
                                   ui::rangeRow(edit(u"nominal_full_length"_s, box, tr("nominal")),
                                                edit(u"actual_full_length"_s, box, tr("actual"))),
                                   box), 0, 1);
    fields->addWidget(ui::labelled(tr("Empty spool in g"), edit(u"empty_container_weight"_s, box), box), 1, 0);
    m_used = new QLineEdit(box);
    m_used->setObjectName(u"optUsed"_s);
    m_remaining = ui::mutedLabel({}, box);
    m_remaining->setObjectName(u"optRemaining"_s);
    auto *usedRow = new QHBoxLayout;
    usedRow->addWidget(m_used, 1);
    usedRow->addWidget(m_remaining);
    fields->addWidget(ui::labelled(tr("Used in g"), usedRow, box), 1, 1);

    std::tie(m_propertyFold, fields) = fold(tr("Properties"), u"optFoldProperties"_s, 1);
    m_tags = new QListWidget(m_propertyFold->body());
    m_tags->setObjectName(u"optTags"_s);
    m_tags->setAccessibleName(tr("Properties"));
    for (const opt::Item &i : spec().items(u"tags"_s)) {
        auto *item = new QListWidgetItem(i.display.isEmpty() ? i.name : i.display, m_tags);
        item->setData(Qt::UserRole, i.name);
        item->setFlags(Qt::ItemIsUserCheckable | Qt::ItemIsEnabled);
        item->setCheckState(Qt::Unchecked);
    }
    // Six and a half: the list goes on
    m_tags->setFixedHeight(m_tags->sizeHintForRow(0) * 13 / 2 + 2 * m_tags->frameWidth());
    fields->addWidget(m_tags, 0, 0);

    std::tie(m_makingFold, fields) = fold(tr("Manufacture and size"), u"optFoldMaking"_s, 2);
    box = m_makingFold->body();
    fields->addWidget(ui::labelled(tr("Density in g/cm³"), edit(u"density"_s, box), box), 0, 0);
    fields->addWidget(ui::labelled(tr("Diameter in mm"), edit(u"filament_diameter"_s, box, tr("not set (1.75)")), box), 0, 1);
    fields->addWidget(ui::labelled(tr("GTIN"), edit(u"gtin"_s, box), box), 1, 0);
    fields->addWidget(ui::labelled(tr("Manufactured"), edit(u"manufactured_date"_s, box, tr("YYYY-MM-DD")), box), 1, 1);

    std::tie(m_otherFold, fields) = fold(tr("Other fields"), u"optFoldOther"_s, 1);
    box = m_otherFold->body();
    m_other = new QTableWidget(0, 2, box);
    m_other->setObjectName(u"optOther"_s);
    m_other->setHorizontalHeaderLabels({tr("Field"), tr("Value")});
    m_other->horizontalHeader()->setStretchLastSection(true);
    m_other->verticalHeader()->hide();
    m_other->setFixedHeight(m_other->fontMetrics().lineSpacing() * 8);
    m_otherField = combo(u"optOtherField"_s, false, box);
    for (opt::Region region : {opt::Region::Main, opt::Region::Aux}) {
        for (const opt::Field &f : spec().fields(region)) {
            const bool inForm = formFields().contains(f.name) || m_edits.contains(f.name)
                                || f.name == u"consumed_weight"_s;
            if (!inForm || region == opt::Region::Aux)
                m_otherField->addItem(opt::fieldLabel(f.name), region == opt::Region::Aux ? u"aux."_s + f.name : f.name);
        }
    }
    m_otherField->removeItem(m_otherField->findData(u"aux.consumed_weight"_s));
    m_otherField->setAccessibleName(tr("Field"));
    QPushButton *addOther = ui::button(tr("Add field"), box);
    addOther->setObjectName(u"optOtherAdd"_s);
    QPushButton *removeOther = ui::button(tr("Remove field"), box);
    removeOther->setObjectName(u"optOtherRemove"_s);
    auto *otherRow = new QHBoxLayout;
    otherRow->addWidget(addOther);
    otherRow->addWidget(removeOther);
    otherRow->addStretch(1);
    fields->addWidget(m_other, 0, 0);
    fields->addWidget(m_otherField, 1, 0);
    fields->addLayout(otherRow, 2, 0);

    std::tie(m_writingFold, fields) = fold(tr("When writing"), u"optFoldWriting"_s, 1);
    box = m_writingFold->body();
    m_change = new QRadioButton(tr("Change these fields, keep the others"), box);
    m_change->setObjectName(u"optChange"_s);
    m_change->setChecked(true);
    m_newSpool = new QRadioButton(tr("New spool: remove all other data first"), box);
    m_newSpool->setObjectName(u"optNewSpool"_s);
    fields->addWidget(m_change, 0, 0);
    fields->addWidget(m_newSpool, 1, 0);
    page.choice->addWidget(folds);
    page.choice->addStretch(1);
    m_status = new QLabel(this);
    m_status->setObjectName(u"optStatus"_s);
    m_status->setWordWrap(true);
    page.left->addWidget(m_status);

    m_protection = new NtagProtectionBox(m_store, m_card, u"opt_"_s);
    m_protection->setObjectName(u"optProtection"_s);
    m_protection->setToolTip(tr("Only on ICODE SLIX2 tags. The used amount stays writable."));
    m_card->addSection(m_protection);
    m_write = new QPushButton(ui::icon(ui::Icon::Write), tr("Write tag"), m_card);
    m_write->setObjectName(u"optWrite"_s);
    m_write->setToolTip(tr("On an NFC-V tag such as ICODE SLIX2, with a PN5180, CLRC663, PN7150 or PN7160."));
    m_read = new QPushButton(ui::icon(ui::Icon::Read), tr("Read tag"), m_card);
    m_read->setObjectName(u"optRead"_s);
    m_card->addButton(m_write, true);
    m_card->addButton(m_read);

    m_board->follow(m_name);
    connect(m_board, &ColorBoard::picked, this, [this](int index) {
        const bool own = index == m_board->extra();
        if (!own && !m_board->tiles().at(index).colors.isEmpty())
            return;
        m_materialFold->setOpen(true); // the list has no code
        if (!own)
            return;
        m_name->setFocus();
        m_name->lineEdit()->selectAll();
    });
    for (QRadioButton *mode : {m_change, m_newSpool})
        connect(mode, &QRadioButton::toggled, this, &OpenPrintTagTab::updateStatus);
    connect(m_brand, &QComboBox::currentTextChanged, this, &OpenPrintTagTab::onBrandChanged);
    connect(m_dbMaterial, &QComboBox::currentTextChanged, this, &OpenPrintTagTab::onMaterialChanged);
    connect(m_name, &QComboBox::currentTextChanged, this, &OpenPrintTagTab::onNameChanged);
    m_checks = new FilamentChecks(m_db, {m_brand, nullptr, m_dbMaterial, m_name, m_hex, deleteColor, true}, this);
    connect(m_checks, &FilamentChecks::logMessage, this, &OpenPrintTagTab::logMessage);
    connect(m_checks, &FilamentChecks::formChanged, this, &OpenPrintTagTab::updateStatus);
    for (QLineEdit *e : m_edits.values() + QList<QLineEdit *>{m_hex, m_used})
        connect(e, &QLineEdit::textChanged, this, &OpenPrintTagTab::updateStatus);
    connect(m_edits.value(u"nominal_netto_full_weight"_s), &QLineEdit::textChanged, this,
            [this] {
                if (m_fromDb.contains(QLatin1StringView(osc::opt::EmptySpoolField))) // not for a tag just read
                    fillEmptySpool();
            });
    for (QComboBox *c : {m_class, m_type})
        connect(c, &QComboBox::currentIndexChanged, this, &OpenPrintTagTab::updateStatus);
    connect(m_tags, &QListWidget::itemChanged, this, &OpenPrintTagTab::updateStatus);
    connect(m_other, &QTableWidget::itemChanged, this, &OpenPrintTagTab::updateStatus);
    connect(addOther, &QPushButton::clicked, this, &OpenPrintTagTab::addOtherField);
    const auto offerRemove = [removeOther](const QModelIndex &row) {
        removeOther->setEnabled(row.isValid());
        removeOther->setToolTip(row.isValid() ? QString() : tr("Select a field in the table first."));
    };
    offerRemove({});
    // Not of the table: setFields() blocks its signals
    connect(m_other->selectionModel(), &QItemSelectionModel::currentRowChanged, removeOther, offerRemove);
    connect(removeOther, &QPushButton::clicked, this, [this] {
        m_other->removeRow(m_other->currentRow());
        updateStatus();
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
    connect(m_reader, &OpenPrintTagRead::finished, this, &OpenPrintTagTab::finished);
    connect(m_writer, &OpenPrintTagWrite::finished, this, [this](bool ok) {
        m_checks->written(ok);
        const ui::Outcome outcome = ui::outcomeOf(ok, m_writer->result().code);
        m_card->setOutcome(outcome);
        if (outcome != ui::Outcome::None)
            emit finished(ok);
        if (const int spool = m_banner->writeEnded(ok))
            emit written(spool, m_writer->result().identity.uid);
    });
    connect(m_banner, &SpoolBanner::changed, this, [this] {
        if (!m_banner->spool() && std::exchange(m_changeAgain, false))
            m_change->setChecked(true);
        updateStatus();
    });
    connect(missing, &DatabaseRow::wanted, this, &OpenPrintTagTab::databaseWanted);
    const auto showData = [this, missing] {
        populateBrands();
        missing->showDate(m_db->date());
    };
    connect(m_db, &FilamentDb::loaded, this, showData);
    showData();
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
        out << tr("Color code: 6 or 8 hex digits, e.g. FF8800.");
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
        const QString name = otherField(m_other, row);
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
        if (!m_banner->spool() || r.aux.value(u"consumed_weight"_s).isNull())
            r.aux.remove(u"consumed_weight"_s);
    }
    r.protection = m_protection->mode();
    out << opt::inputErrors(r, true);
    return r;
}

void OpenPrintTagTab::setFields(const QJsonObject &main, const QJsonObject &aux)
{
    m_keptRaw.clear();
    m_readUid.clear();
    m_fromDb.clear();
    m_fromSpool.clear();
    m_usedOfSpool.clear();
    for (QWidget *w : std::initializer_list<QWidget *>{m_brand, m_dbMaterial, m_name})
        w->blockSignals(true);
    const QString brand = main.value(u"brand_name"_s).toString();
    const QString name = main.value(u"material_name"_s).toString();
    const QStringList materials = m_db->materialsOf(brand.trimmed());
    // The tag lacks the material of the list
    QStringList with;
    for (const QString &material : materials) {
        if (m_db->find(brand.trimmed(), material, name.trimmed()))
            with << material;
    }
    m_brand->setEditText(brand);
    m_dbMaterial->clear();
    m_dbMaterial->addItems(materials);
    m_dbMaterial->setCurrentIndex(-1);
    m_dbMaterial->setEditText(with.size() == 1 ? with.first() : QString());
    m_name->clear();
    m_name->setEditText(name);
    for (QWidget *w : std::initializer_list<QWidget *>{m_brand, m_dbMaterial, m_name})
        w->blockSignals(false);
    if (with.size() == 1)
        m_checks->fillColors(name);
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
    updateStatus();
    m_board->reveal(m_board->current());
}

void OpenPrintTagTab::fillFrom(const SpoolmanSpool &spool)
{
    m_card->startOver();
    const spooltag::OpenPrintTagFields fields = spooltag::openPrintTag(spool, *m_db);
    setFields(fields.main, fields.aux);
    {
        // Known here, unlike for a tag
        const QSignalBlocker blocker(m_dbMaterial);
        m_dbMaterial->setEditText(spool.material.trimmed());
        m_checks->fillColors(m_name->currentText());
        m_checks->accept();
    }
    for (auto it = m_edits.cbegin(); it != m_edits.cend(); ++it) {
        if (!it.value()->text().isEmpty())
            m_fromSpool.insert(it.key(), it.value()->text());
    }
    m_usedOfSpool = m_used->text();
    if (m_change->isChecked()) {
        m_changeAgain = true; // only for this spool
        m_newSpool->setChecked(true);
    }
    m_banner->setSpool(spool.id, filamentNames());
    updateStatus();
}

QStringList OpenPrintTagTab::filamentNames() const
{
    return {m_brand->currentText().trimmed(), m_dbMaterial->currentText().trimmed(), m_name->currentText().trimmed()};
}

void OpenPrintTagTab::endSpool()
{
    m_banner->end();
}

void OpenPrintTagTab::setOther(const QString &name, const QJsonValue &value)
{
    const bool aux = name.startsWith(u"aux."_s);
    const opt::Field *f = spec().field(aux ? opt::Region::Aux : opt::Region::Main, aux ? name.mid(4) : name);
    int row = 0;
    while (row < m_other->rowCount() && otherField(m_other, row) != name)
        ++row;
    if (row == m_other->rowCount())
        m_other->insertRow(row);
    auto *key = new QTableWidgetItem(opt::fieldLabel(aux ? name.mid(4) : name));
    key->setData(Qt::UserRole, name);
    key->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    if (f && !f->unit.isEmpty())
        key->setToolTip(f->unit);
    m_other->setItem(row, 0, key);
    m_other->setItem(row, 1, new QTableWidgetItem(f ? valueText(*f, value) : QString()));
}

void OpenPrintTagTab::addOtherField()
{
    const QString name = m_otherField->currentData().toString();
    if (name.isEmpty())
        return;
    // A field in the table keeps its value
    int row = 0;
    while (row < m_other->rowCount() && otherField(m_other, row) != name)
        ++row;
    if (row == m_other->rowCount())
        setOther(name, QJsonValue::Null);
    m_other->setCurrentCell(row, 1);
    m_other->editItem(m_other->currentItem());
}

void OpenPrintTagTab::populateBrands()
{
    const QSignalBlocker b1(m_brand);
    const QSignalBlocker b2(m_dbMaterial);
    const QSignalBlocker b3(m_name);
    const QString brand = m_brand->currentText();
    const QString material = m_dbMaterial->currentText();
    const QString name = m_name->currentText();
    m_brand->clear();
    for (const Manufacturer &m : m_db->manufacturers())
        m_brand->addItem(m.name);
    m_brand->setCurrentIndex(-1);
    m_brand->setEditText(brand);
    m_dbMaterial->clear();
    m_dbMaterial->addItems(m_db->materialsOf(brand.trimmed()));
    m_dbMaterial->setCurrentIndex(-1);
    m_dbMaterial->setEditText(material);
    m_checks->fillColors(name);
    updateStatus();
}

void OpenPrintTagTab::onBrandChanged()
{
    const QSignalBlocker b1(m_dbMaterial);
    const QSignalBlocker b2(m_name);
    // Its type goes, too, unless changed
    const QString type = opt::materialTypeFor(spec(), m_dbMaterial->currentText());
    if (!type.isEmpty() && m_type->currentData().toString() == type)
        m_type->setCurrentIndex(0);
    m_dbMaterial->clear();
    m_name->clear();
    m_dbMaterial->addItems(m_db->materialsOf(m_brand->currentText().trimmed()));
    m_dbMaterial->setCurrentIndex(-1);
    onNameChanged();
}

void OpenPrintTagTab::onMaterialChanged()
{
    m_checks->fillColors();
    const int i = m_type->findData(opt::materialTypeFor(spec(), m_dbMaterial->currentText()));
    m_type->setCurrentIndex(std::max(0, i));
    onNameChanged();
}

const ColorEntry *OpenPrintTagTab::selectedEntry() const
{
    const QString material = m_dbMaterial->currentText().trimmed();
    if (material.isEmpty())
        return nullptr;
    return m_db->find(m_brand->currentText().trimmed(), material, m_name->currentText().trimmed());
}

// Values of the product; only unique ones
void OpenPrintTagTab::onNameChanged()
{
    // Values of the last pick go, unless edited
    QMap<QString, QString> last = std::exchange(m_fromDb, {});
    if (m_banner->replacedBy(filamentNames())) {
        last.insert(std::exchange(m_fromSpool, {}));
        if (m_used->text() == m_usedOfSpool)
            m_used->clear();
    }
    for (auto it = last.begin(); it != last.end(); ++it) {
        if (m_edits.value(it.key())->text() == it.value())
            m_edits.value(it.key())->clear();
    }
    if (const ColorEntry *e = selectedEntry()) {
        osc::opt::DbValues v;
        v.minPrint = e->minTemp;
        v.maxPrint = e->maxTemp;
        v.minBed = e->minBed;
        v.maxBed = e->maxBed;
        v.density = e->density;
        if (e->diameters.size() == 1)
            v.diameter = e->diameters.first();
        if (e->weights.size() == 1)
            v.weight = e->weights.first();
        for (const auto &[field, value] : osc::opt::dbFields(v)) {
            if (!m_fromSpool.contains(QLatin1StringView(field))) // else only a gap was filled
                setFromDb(QLatin1StringView(field), value);
        }
    }
    fillEmptySpool();
    updateStatus();
}

void OpenPrintTagTab::fillEmptySpool()
{
    const QString field = QLatin1StringView(osc::opt::EmptySpoolField);
    if (m_edits.value(field)->text() != m_fromDb.value(field))
        return;
    const ColorEntry *e = selectedEntry();
    const int weight = m_edits.value(QLatin1StringView(osc::opt::WeightField))->text().toInt();
    setFromDb(field, e ? e->spoolWeights.value(weight) : 0);
}

void OpenPrintTagTab::setFromDb(const QString &field, double value)
{
    const QString text = value > 0 ? QString::number(value, 'g', 15) : QString();
    m_fromDb.insert(field, text);
    m_edits.value(field)->setText(text);
}

void OpenPrintTagTab::updateStatus()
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
    const std::optional<double> left = osc::opt::remainingWeight(opt::toCore(main), opt::toCore(aux));
    // Silent while the form has errors
    //: %1 = grams
    m_remaining->setText(errors.isEmpty() && left ? tr("remaining %1 g").arg(*left) : QString());
    m_status->setText(errors.isEmpty() ? opt::sizeText(spec(), main) : errors.join(u'\n'));
    m_status->setHidden(m_status->text().isEmpty());
    showChoice(main, aux);
}

// What the closed rows and the card tell
void OpenPrintTagTab::showChoice(const QJsonObject &main, const QJsonObject &aux)
{
    const QString name = m_name->currentText().trimmed();
    const QString material = m_dbMaterial->currentText().trimmed();
    m_board->setPrefix(material);
    const int tile = m_board->indexOf(name);
    const QColor color = ui::codeColor(m_hex->text());
    m_board->setCurrent(tile >= 0 ? tile : name.isEmpty() && !color.isValid() ? -1 : m_board->extra());
    m_hint->setVisible(m_board->tiles().isEmpty() && name.isEmpty());
    const auto text = [this](const char *field, const QString &unit = {}) {
        const QString value = m_edits.value(QLatin1StringView(field))->text().trimmed();
        return value.isEmpty() ? QString() : value + unit;
    };
    const auto range = [&text](const char *from, const char *to) {
        const QString low = text(from), high = text(to);
        return low.isEmpty() || high.isEmpty() ? (low.isEmpty() && high.isEmpty() ? QString() : low + high + u" °C"_s)
                                               : low + u'–' + high + u" °C"_s;
    };
    const auto join = [](QStringList parts, const QString &none) {
        parts.removeAll(QString());
        return parts.isEmpty() ? none : parts.join(u", "_s);
    };
    const auto labelled = [](const QString &label, const QString &value) {
        return value.isEmpty() ? QString() : label.arg(value);
    };
    const QString nozzle = range("min_print_temperature", "max_print_temperature");
    const QString bed = range("min_bed_temperature", "max_bed_temperature");
    const QString type = m_type->currentIndex() > 0 ? m_type->currentData().toString() : QString();
    const bool noCode = tile >= 0 && m_hex->text().trimmed().isEmpty();
    m_materialFold->setSummary(join({m_class->currentText(), type, noCode ? tr("color code missing") : QString()}, {}));
    //: %1 = temperature or range, as the next two
    m_temperatureFold->setSummary(join({labelled(tr("nozzle %1"), nozzle), labelled(tr("bed %1"), bed),
                                        labelled(tr("preheating %1"), text("preheat_temperature", u" °C"_s))},
                                       tr("not set")));
    const double full = osc::opt::fullWeight(opt::toCore(main));
    const QString weight = full > 0 ? u"%1 g"_s.arg(full) : QString();
    const QString used = m_used->text().trimmed();
    //: %1 = grams
    const QString usedText = labelled(tr("%1 g used"), used);
    const QString length = text("actual_full_length", u" mm"_s);
    m_amountFold->setSummary(join({weight, usedText, length.isEmpty() ? text("nominal_full_length", u" mm"_s) : length,
                                   //: %1 = weight with its unit
                                   labelled(tr("empty spool %1"), text("empty_container_weight", u" g"_s))},
                                  tr("not set")));
    QStringList chosen;
    for (int i = 0; i < m_tags->count(); ++i) {
        if (m_tags->item(i)->checkState() == Qt::Checked)
            chosen << m_tags->item(i)->text();
    }
    m_propertyFold->setSummary(join(chosen, tr("none chosen")));
    m_makingFold->setSummary(join({text("density", u" g/cm³"_s), text("filament_diameter", u" mm"_s), text("gtin"),
                                   text("manufactured_date")},
                                  tr("not set")));
    QStringList others;
    for (int row = 0; row < m_other->rowCount(); ++row)
        others << m_other->item(row, 0)->text();
    m_otherFold->setSummary(join(others, tr("none")));
    m_writingFold->setSummary((m_change->isChecked() ? m_change : m_newSpool)->text());
    m_card->showSpool(m_brand->currentText().trimmed(), material.isEmpty() ? type : material, m_board->shownName(name),
                      color.isValid() ? QList<QColor>{color} : QList<QColor>());
    const std::optional<double> left = osc::opt::remainingWeight(opt::toCore(main), opt::toCore(aux));
    m_card->showFacts({{tr("Nozzle"), nozzle},
                       {tr("Bed"), bed},
                       //: grams
                       {tr("Weight"), left ? tr("%1 of %2 g").arg(*left).arg(full) : weight}});
}

void OpenPrintTagTab::readTag()
{
    m_card->beginAction();
    // Other reasons are logged by the reader
    if (!m_reader->start() && m_reader->result().code == proto::str(SP_ERR_BUSY))
        emit logMessage(m_reader->result().message);
}

void OpenPrintTagTab::onReadFinished(bool ok)
{
    const OpenPrintTagRead::Result &r = m_reader->result();
    const QString uid = r.report.identity.uid;
    m_protection->selectForTag(uid);
    if (!ok)
        return;
    setFields(r.data.value(u"main"_s).toObject(), r.data.value(u"aux"_s).toObject());
    endSpool();
    m_readUid = uid;
    m_keptRaw = r.invalid;
    const QString protection = r.protection.toString();
    if (protection == u"password"_s)
        emit logMessage(tr("Protected with a password."));
    else if (protection == u"lock"_s)
        emit logMessage(tr("Locked for good. The used amount can still be changed."));
    m_checks->checkRead();
}

void OpenPrintTagTab::writeTag()
{
    m_card->beginAction();
    if (!m_checks->checkAll()) {
        emit logMessage(tr("A check changed the form; check it and write again."));
        return;
    }
    m_card->beginAction(); // a check may change the card
    QStringList errors;
    const opt::Request r = request(&errors);
    if (!errors.isEmpty()) {
        for (const QString &e : errors)
            emit logMessage(e);
        return;
    }
    m_checks->writing();
    m_banner->writeStarted();
    if (!m_writer->start(r, m_protection->selectedName())) {
        m_banner->writeEnded(false);
        m_checks->written(false);
    }
}

void OpenPrintTagTab::removeProtection()
{
    m_card->beginAction();
    opt::Request r;
    r.unprotectOnly = true;
    m_writer->start(r, m_protection->selectedName());
}

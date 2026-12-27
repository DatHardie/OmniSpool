#include "tigertagtab.h"

#include "core/corebridge.h"
#include "core/readerconnection.h"
#include "core/tigertagdb.h"
#include "core/tigertagread.h"
#include "core/tigertagwrite.h"
#include "uihelpers.h"

#include <OscTigerTagFlow.h>

#include <QAbstractItemView>
#include <QComboBox>
#include <QCompleter>
#include <QCoreApplication>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <limits>

using namespace Qt::StringLiterals;
namespace tiger = osc::tiger;
namespace tigerdb = osc::tigerdb;

namespace {

// Only listed entries; typing searches them
QComboBox *searchCombo(QWidget *parent, const QString &objectName)
{
    auto *combo = new QComboBox(parent);
    combo->setObjectName(objectName);
    combo->setEditable(true);
    combo->setInsertPolicy(QComboBox::NoInsert);
    ui::showStart(combo);
    combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    combo->setMinimumContentsLength(20);
    combo->completer()->setFilterMode(Qt::MatchContains);
    combo->completer()->setCompletionMode(QCompleter::PopupCompletion);
    QObject::connect(combo->lineEdit(), &QLineEdit::editingFinished, combo, [combo] {
        // Several products may have the same text
        const QString text = combo->currentText().trimmed();
        const bool chosen = combo->itemText(combo->currentIndex()).trimmed().compare(text, Qt::CaseInsensitive) == 0;
        const int found = chosen ? -1 : combo->findText(text, Qt::MatchFixedString);
        if (found >= 0)
            combo->setCurrentIndex(found);
        combo->setEditText(combo->itemText(combo->currentIndex()));
        combo->lineEdit()->setCursorPosition(0);
    });
    // Long names: the start, not the end
    QObject::connect(combo, &QComboBox::currentIndexChanged, combo->lineEdit(),
                     [edit = combo->lineEdit()] { edit->setCursorPosition(0); });
    return combo;
}

// Largest value the tag holds there
template <typename T>
int largest(T tiger::Data::*)
{
    return std::numeric_limits<T>::max();
}

QSpinBox *spin(QWidget *parent, const QString &objectName, int max, const QString &suffix, const QString &zero)
{
    auto *box = new QSpinBox(parent);
    box->setObjectName(objectName);
    box->setRange(0, max);
    box->setSuffix(suffix);
    box->setSpecialValueText(zero);
    return box;
}

QString productText(const tigerdb::Product &p)
{
    QString text = corebridge::fromStd(p.series) + u" – "_s + corebridge::fromStd(p.name);
    if (p.data.measure)
        text += u", %1 g"_s.arg(p.data.measure);
    if (const double mm = tigertag::diameter(p.data); mm > 0)
        text += u", %1 mm"_s.arg(mm);
    if (!p.sku.empty())
        text += u", "_s + corebridge::fromStd(p.sku);
    return text;
}

void select(QComboBox *combo, int id)
{
    const int index = combo->findData(id);
    combo->setCurrentIndex(index);
    if (index < 0)
        combo->setEditText({});
}

} // namespace

TigerTagTab::TigerTagTab(TigerTagDb *database, ReaderConnection *connection, PasswordStore *store, QWidget *parent)
    : QWidget(parent)
    , m_db(database)
{
    const QString unset = QCoreApplication::translate("OpenSpoolTab", "not set");
    auto *root = new QVBoxLayout(this);
    auto *intro = new QLabel(tr("TigerTag stores the filament data on an NTAG213, NTAG215 or NTAG216."), this);
    intro->setWordWrap(true);
    root->addWidget(intro);

    auto *columns = new QHBoxLayout;
    auto *dataBox = new QGroupBox(QCoreApplication::translate("OpenSpoolTab", "Filament data"), this);
    auto *form = new QFormLayout(dataBox);
    m_brand = searchCombo(dataBox, u"tigerBrand"_s);
    m_product = searchCombo(dataBox, u"tigerProduct"_s);
    m_material = searchCombo(dataBox, u"tigerMaterial"_s);
    m_aspect = new QComboBox(dataBox);
    m_aspect->setObjectName(u"tigerAspect"_s);
    m_aspect2 = new QComboBox(dataBox);
    m_aspect2->setObjectName(u"tigerAspect2"_s);
    auto *aspects = new QHBoxLayout;
    aspects->addWidget(m_aspect, 1);
    aspects->addWidget(m_aspect2, 1);
    auto *colors = new QHBoxLayout;
    for (int i = 0; i < 3; ++i) {
        auto *edit = new QLineEdit(dataBox);
        edit->setObjectName(u"tigerColor%1"_s.arg(i + 1));
        edit->setPlaceholderText(QCoreApplication::translate("OpenSpoolTab", "e.g. FF8800"));
        edit->setMaxLength(7);
        colors->addWidget(edit, 1);
        m_colors << edit;
        m_colorButtons << ui::colorButton(edit);
        colors->addWidget(m_colorButtons.last());
    }
    m_minTemp = spin(dataBox, u"tigerMinTemp"_s, largest(&tiger::Data::nozzleMin), u" °C"_s, unset);
    m_maxTemp = spin(dataBox, u"tigerMaxTemp"_s, largest(&tiger::Data::nozzleMax), u" °C"_s, unset);
    m_bedMin = spin(dataBox, u"tigerBedMin"_s, largest(&tiger::Data::bedMin), u" °C"_s, unset);
    m_bedMax = spin(dataBox, u"tigerBedMax"_s, largest(&tiger::Data::bedMax), u" °C"_s, unset);
    m_dryTemp = spin(dataBox, u"tigerDryTemp"_s, largest(&tiger::Data::dryTemp), u" °C"_s, unset);
    m_dryTime = spin(dataBox, u"tigerDryTime"_s, largest(&tiger::Data::dryTime), u" h"_s, unset);
    auto *drying = new QHBoxLayout;
    drying->addWidget(m_dryTemp, 1);
    drying->addWidget(m_dryTime, 1);
    m_weight = spin(dataBox, u"tigerWeight"_s, int(tiger::MaxMeasure), u" g"_s, unset);
    m_remaining = spin(dataBox, u"tigerRemaining"_s, int(tiger::MaxMeasure), u" g"_s, tr("full spool"));
    m_diameter = new QComboBox(dataBox);
    m_diameter->setObjectName(u"tigerDiameter"_s);
    for (const quint8 code : tiger::Diameters)
        m_diameter->addItem(QString::fromLatin1(tiger::diameterMm(code)), int(code));
    m_diameter->setCurrentIndex(m_diameter->findData(int(tiger::ownData().diameter)));
    m_td = new QDoubleSpinBox(dataBox);
    m_td->setObjectName(u"tigerTd"_s);
    m_td->setDecimals(1);
    m_td->setRange(0, tiger::TdMax / 10.0); // 0: not given
    m_td->setSingleStep(0.1);
    m_td->setSpecialValueText(unset);
    m_message = new QLineEdit(dataBox);
    m_message->setObjectName(u"tigerMessage"_s);
    form->addRow(QCoreApplication::translate("OpenSpoolTab", "Brand:"), m_brand);
    form->addRow(tr("Product:"), m_product);
    form->addRow(QCoreApplication::translate("OpenSpoolTab", "Material:"), m_material);
    form->addRow(tr("Finish:"), aspects);
    form->addRow(tr("Color codes:"), colors);
    form->addRow(QCoreApplication::translate("OpenSpoolTab", "Nozzle temperature:"), ui::rangeRow(m_minTemp, m_maxTemp));
    form->addRow(tr("Bed temperature:"), ui::rangeRow(m_bedMin, m_bedMax));
    form->addRow(tr("Drying:"), drying);
    form->addRow(tr("Diameter in mm:"), m_diameter);
    form->addRow(tr("Weight:"), m_weight);
    form->addRow(tr("Remaining:"), m_remaining);
    form->addRow(tr("Transmission distance (TD):"), m_td);
    form->addRow(tr("Message (optional):"), m_message);
    columns->addWidget(ui::scrollArea(dataBox), 1);

    auto *side = new QVBoxLayout;
    auto *actions = new QHBoxLayout;
    m_write = new QPushButton(QCoreApplication::translate("OpenSpoolTab", "Write tag"), this);
    m_write->setObjectName(u"tigerWrite"_s);
    m_read = new QPushButton(QCoreApplication::translate("OpenSpoolTab", "Read tag"), this);
    m_read->setObjectName(u"tigerRead"_s);
    actions->addWidget(m_write);
    actions->addWidget(m_read);
    actions->addStretch(1);
    side->addLayout(actions);
    m_state = new QLabel(this);
    m_state->setObjectName(u"tigerState"_s);
    m_state->setWordWrap(true);
    // As wide as the buttons
    QSizePolicy narrow = m_state->sizePolicy();
    narrow.setHorizontalPolicy(QSizePolicy::Ignored);
    m_state->setSizePolicy(narrow);
    side->addWidget(m_state);
    side->addStretch(1);
    columns->addLayout(side);
    root->addLayout(columns);

    auto *dbBox = new QGroupBox(tr("TigerTag products"), this);
    auto *dbLayout = new QHBoxLayout(dbBox);
    m_dbInfo = new QLabel(dbBox);
    m_dbInfo->setObjectName(u"tigerDbInfo"_s);
    m_dbInfo->setWordWrap(true);
    m_dbUpdate = new QPushButton(dbBox);
    m_dbUpdate->setObjectName(u"tigerDbUpdate"_s);
    dbLayout->addWidget(m_dbInfo, 1);
    dbLayout->addWidget(m_dbUpdate);
    root->addWidget(dbBox);
    root->addStretch(1);

    connect(m_brand, &QComboBox::currentIndexChanged, this, &TigerTagTab::onBrandChanged);
    connect(m_product, &QComboBox::currentIndexChanged, this, &TigerTagTab::onProductChanged);
    connect(m_material, &QComboBox::currentIndexChanged, this, &TigerTagTab::onMaterialChanged);
    for (QComboBox *combo : {m_aspect, m_aspect2, m_diameter})
        connect(combo, &QComboBox::currentIndexChanged, this, &TigerTagTab::updateStatus);
    for (QSpinBox *box : {m_minTemp, m_maxTemp, m_bedMin, m_bedMax, m_dryTemp, m_dryTime, m_weight, m_remaining})
        connect(box, &QSpinBox::valueChanged, this, &TigerTagTab::updateStatus);
    connect(m_td, &QDoubleSpinBox::valueChanged, this, &TigerTagTab::updateStatus);
    for (QLineEdit *edit : std::as_const(m_colors))
        connect(edit, &QLineEdit::textChanged, this, &TigerTagTab::updateStatus);
    connect(m_colors.first(), &QLineEdit::textEdited, this, [this] { m_alpha = 255; });
    connect(m_message, &QLineEdit::textChanged, this, &TigerTagTab::updateStatus);

    for (QPushButton *b : {m_write, m_read})
        ui::needsReader(b, connection);
    m_reader = new TigerTagRead(connection, this);
    connect(m_reader, &TigerTagRead::logMessage, this, &TigerTagTab::logMessage);
    connect(m_reader, &TigerTagRead::finished, this, &TigerTagTab::onRead);
    m_writer = new TigerTagWrite(connection, store, &m_asker, this);
    connect(m_writer, &TigerTagWrite::logMessage, this, &TigerTagTab::logMessage);
    connect(m_writer, &TigerTagWrite::hint, this, [this](const Hint &h) { emit logLink(ui::linkFor(h)); });
    connect(m_read, &QPushButton::clicked, this, [this] {
        if (!m_reader->start())
            emit logMessage(m_reader->result().message);
    });
    connect(m_write, &QPushButton::clicked, this, &TigerTagTab::writeTag);
    connect(m_dbUpdate, &QPushButton::clicked, this, &TigerTagTab::updateDatabase);
    connect(m_db, &TigerTagDb::progress, this, [this](qint64 done, qint64 total) {
        const auto mb = [](qint64 bytes) { return QString::number(double(bytes) / 1e6, 'f', 1); };
        if (total > 0)
            //: %1 = loaded, %2 = all, in megabytes
            m_dbInfo->setText(tr("Loading ... %1 of %2 MB").arg(mb(done), mb(total)));
    });
    connect(m_db, &TigerTagDb::updated, this, [this](bool ok, bool changed, const QString &, const QString &message) {
        emit logMessage(message);
        // A stopped update keeps the brands loaded
        if (changed || !ok)
            refillLists();
        updateDatabaseInfo();
    });

    fillLists();
    updateDatabaseInfo();
}

// ---------------------------------------------------------------------------
// Form
// ---------------------------------------------------------------------------
void TigerTagTab::fillLists()
{
    const tigerdb::Tables &t = m_db->tables();
    const auto fill = [](QComboBox *combo, QList<std::pair<QString, int>> entries) {
        std::sort(entries.begin(), entries.end(), [](const auto &a, const auto &b) {
            return a.first.compare(b.first, Qt::CaseInsensitive) < 0;
        });
        const QSignalBlocker blocker(combo);
        combo->clear();
        for (const auto &[name, id] : std::as_const(entries))
            combo->addItem(name, id);
    };
    QList<std::pair<QString, int>> brands, materials, aspects;
    for (const tigerdb::Brand &b : t.brands) {
        if (tigerdb::offered(b))
            brands.append({corebridge::fromStd(b.name), b.id});
    }
    for (const tigerdb::Material &m : t.materials) {
        if (tigerdb::offered(m))
            materials.append({corebridge::fromStd(m.name), m.id});
    }
    for (const tigerdb::Aspect &a : t.aspects) {
        if (tigerdb::offered(a))
            aspects.append({corebridge::fromStd(a.name), a.id});
    }
    fill(m_brand, brands);
    fill(m_material, materials);
    fill(m_aspect, aspects);
    fill(m_aspect2, aspects);
    {
        const QSignalBlocker blocker(m_aspect2);
        m_aspect2->insertItem(0, tr("no second finish"), 0);
        m_aspect2->setCurrentIndex(0);
    }
    const QSignalBlocker b1(m_material);
    select(m_material, -1);
    select(m_aspect, tiger::BasicAspect);
    select(m_brand, tiger::ownData().brand);
    onBrandChanged();
    m_alpha = tigertag::Data().alpha;
    m_blank = data();
    updateStatus();
}

// New lists, same form
void TigerTagTab::refillLists()
{
    const tigertag::Data kept = data();
    const bool blank = kept == m_blank;
    QStringList typed; // also unfinished ones
    for (const QLineEdit *edit : std::as_const(m_colors))
        typed << edit->text();
    // Entered values are not the new blank form
    if (!blank)
        setData(m_blank);
    fillLists();
    if (!blank)
        setData(kept);
    for (qsizetype i = 0; i < m_colors.size() && !blank && !product(); ++i)
        m_colors.at(i)->setText(typed.at(i));
}

const tigerdb::Product *TigerTagTab::product() const
{
    const int index = m_product->currentData().toInt();
    return index > 0 && index <= m_products.size() ? &m_products.at(index - 1) : nullptr;
}

void TigerTagTab::onBrandChanged()
{
    m_products = m_db->products(quint16(m_brand->currentData().toInt()));
    std::sort(m_products.begin(), m_products.end(), [](const tigerdb::Product &a, const tigerdb::Product &b) {
        const int series = corebridge::fromStd(a.series).compare(corebridge::fromStd(b.series), Qt::CaseInsensitive);
        return series != 0 ? series < 0
                           : corebridge::fromStd(a.name).compare(corebridge::fromStd(b.name), Qt::CaseInsensitive) < 0;
    });
    {
        const QSignalBlocker blocker(m_product);
        m_product->clear();
        m_product->addItem(tr("own values"), 0);
        for (qsizetype i = 0; i < m_products.size(); ++i)
            m_product->addItem(productText(m_products.at(i)), int(i + 1));
        m_product->setCurrentIndex(0);
    }
    m_product->setEnabled(!m_products.isEmpty());
    m_product->view()->setMinimumWidth(m_product->view()->sizeHintForColumn(0) + 30); // whole names
    onProductChanged();
}

// The product number stands for these values
void TigerTagTab::onProductChanged()
{
    m_tagIndex = 0; // another spool
    const tigerdb::Product *p = product();
    m_product->setToolTip(p ? m_product->currentText() : QString()); // may be cut
    if (p)
        showValues(p->data);
    for (QWidget *w : std::initializer_list<QWidget *>{m_material, m_aspect, m_aspect2, m_minTemp, m_maxTemp, m_bedMin,
                                                       m_bedMax, m_dryTemp, m_dryTime, m_weight, m_diameter})
        w->setEnabled(!p);
    updateStatus();
}

// Recommended values of the source, for own values
void TigerTagTab::onMaterialChanged()
{
    const tigerdb::Material *m = m_db->tables().material(quint16(m_material->currentData().toInt()));
    if (m && !product()) {
        tigertag::Data d;
        tigerdb::fillFromMaterial(&d, *m);
        showTemperatures(d);
    }
    updateStatus();
}

void TigerTagTab::showTemperatures(const tigertag::Data &d)
{
    m_minTemp->setValue(d.nozzleMin);
    m_maxTemp->setValue(d.nozzleMax);
    m_bedMin->setValue(d.bedMin);
    m_bedMax->setValue(d.bedMax);
    m_dryTemp->setValue(d.dryTemp);
    m_dryTime->setValue(d.dryTime);
}

void TigerTagTab::showValues(const tigertag::Data &d)
{
    m_alpha = d.alpha;
    {
        const QSignalBlocker blocker(m_material); // keep the temperatures
        select(m_material, d.material);
    }
    select(m_aspect, d.aspect1);
    m_aspect2->setCurrentIndex(std::max(m_aspect2->findData(int(d.aspect2)), 0));
    const QStringList colors = tigertag::colors(d, *m_db);
    for (qsizetype i = 0; i < m_colors.size(); ++i)
        m_colors.at(i)->setText(colors.value(i).mid(1));
    showTemperatures(d);
    m_weight->setValue(int(tiger::grams(d)));
    m_diameter->setCurrentIndex(std::max(m_diameter->findData(int(d.diameter)), 0));
}

tigertag::Data TigerTagTab::data() const
{
    tigertag::Data d;
    if (const tigerdb::Product *p = product()) {
        d = p->data;
    } else {
        d = tiger::ownData();
        d.brand = quint16(m_brand->currentData().toInt());
        d.alpha = m_alpha;
        d.material = quint16(m_material->currentData().toInt());
        d.aspect1 = quint8(m_aspect->currentData().toInt());
        d.aspect2 = quint8(m_aspect2->currentData().toInt());
        d.diameter = quint8(m_diameter->currentData().toInt());
        d.nozzleMin = quint16(m_minTemp->value());
        d.nozzleMax = quint16(m_maxTemp->value());
        d.bedMin = quint8(m_bedMin->value());
        d.bedMax = quint8(m_bedMax->value());
        d.dryTemp = quint8(m_dryTemp->value());
        d.dryTime = quint8(m_dryTime->value());
        d.measure = quint32(m_weight->value());
        tiger::Rgb *const target[] = {&d.color, &d.color2, &d.color3};
        for (int i = 0; i < m_db->tables().colorCount(d) && i < 3; ++i)
            tigertag::parseColor(m_colors.at(i)->text(), target[i]);
    }
    if (m_remaining->value())
        d.available = quint32(m_remaining->value());
    else
        tiger::setFull(&d);
    d.td = quint16(qRound(m_td->value() * 10));
    d.tagIndex = m_tagIndex;
    d.message = corebridge::toStd(m_message->text().trimmed());
    return d;
}

void TigerTagTab::setData(const tigertag::Data &d)
{
    const int brand = d.brand ? d.brand : tiger::GenericBrand;
    if (m_brand->findData(brand) < 0) {
        const QSignalBlocker blocker(m_brand);
        const QString name = tigertag::brandName(d, *m_db);
        m_brand->addItem(name.isEmpty() ? QString::number(brand) : name, brand);
    }
    select(m_brand, brand);
    int index = 0;
    for (qsizetype i = 0; i < m_products.size() && d.kind == tiger::Kind::Plus; ++i) {
        if (m_products.at(i).id == d.product)
            index = int(i + 1);
    }
    m_product->setCurrentIndex(m_product->findData(index));
    if (!index)
        showValues(d);
    m_tagIndex = d.tagIndex;
    tigertag::Data left = d;
    left.measure = d.available;
    m_remaining->setValue(d.available == d.measure ? 0 : int(tiger::grams(left)));
    m_td->setValue(d.td / 10.0);
    m_message->setText(corebridge::fromStd(d.message));
    updateStatus();
}

QStringList TigerTagTab::errors() const
{
    const tigertag::Data d = data();
    const int colors = m_db->tables().colorCount(d);
    QStringList errors = corebridge::toQStringList(osc::tigertag::inputErrors(d));
    for (int i = 0; i < m_colors.size() && i < colors && !product(); ++i) {
        tiger::Rgb rgb;
        if (!tigertag::parseColor(m_colors.at(i)->text(), &rgb))
            errors << tr("Enter the color as 6 hex digits, e.g. FF8800.");
    }
    errors.removeDuplicates();
    return errors;
}

void TigerTagTab::updateStatus()
{
    const tigertag::Data d = data();
    const int colors = m_db->tables().colorCount(d);
    for (int i = 0; i < m_colors.size(); ++i) {
        for (QWidget *w : std::initializer_list<QWidget *>{m_colors.at(i), m_colorButtons.at(i)}) {
            w->setVisible(i == 0 || i < colors);
            w->setEnabled(!product());
        }
    }
    m_state->setText(d == m_blank ? QString() : errors().join(u'\n')); // blank: nothing entered yet
}

// ---------------------------------------------------------------------------
// Tag and database
// ---------------------------------------------------------------------------
void TigerTagTab::writeTag()
{
    if (const QStringList wrong = errors(); !wrong.isEmpty()) {
        m_state->setText(wrong.join(u'\n'));
        emit logMessage(wrong.first());
        return;
    }
    updateStatus(); // what was read is replaced
    m_writer->start(data());
}

void TigerTagTab::onRead(bool ok)
{
    if (!ok)
        return updateStatus();
    const taganalysis::Report &r = m_reader->result().report;
    const tigertag::Data &d = r.tiger;
    if (d.type != tiger::TypeFilament) {
        //: %1 = material, %2 = brand
        m_state->setText(tr("No filament: %1, %2").arg(tigertag::materialName(d, *m_db), tigertag::brandName(d, *m_db)));
        return;
    }
    setData(d);
    QStringList lines;
    if (d.kind == tiger::Kind::Init)
        m_state->setText(tr("The tag is prepared for TigerTag, but holds no data yet."));
    else if (d.kind == tiger::Kind::Plus && !product())
        lines << tr("This product is not in the list. Update the TigerTag products below.");
    if (r.tigerSignature == tiger::Signature::Valid)
        lines << tr("Certified by the manufacturer.");
    if (!lines.isEmpty())
        m_state->setText(lines.join(u'\n'));
}

void TigerTagTab::updateDatabase()
{
    if (m_db->isUpdating()) {
        m_db->cancel();
        refillLists();
        emit logMessage(tr("Update cancelled."));
    } else {
        m_db->update();
        if (m_db->isUpdating())
            m_dbInfo->setText(tr("Loading ..."));
    }
    if (m_db->isUpdating())
        m_dbUpdate->setText(tr("Cancel"));
    else
        updateDatabaseInfo();
}

void TigerTagTab::updateDatabaseInfo()
{
    m_dbUpdate->setText(tr("Update"));
    m_dbInfo->setText(m_db->tables().isValid()
                          //: %1 = number, %2 = date
                          ? tr("%1 products, as of %2").arg(QString::number(m_db->productCount()), m_db->date())
                          : QCoreApplication::translate("OpenSpoolTab", "Not loaded."));
}

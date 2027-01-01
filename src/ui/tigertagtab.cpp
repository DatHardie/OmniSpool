#include "tigertagtab.h"

#include "core/corebridge.h"
#include "core/readerconnection.h"
#include "core/spooltag.h"
#include "core/tigertagdb.h"
#include "core/tigertagread.h"
#include "core/tigertagwrite.h"
#include "colorboard.h"
#include "databaserow.h"
#include "spoolbanner.h"
#include "spoolcard.h"
#include "uihelpers.h"

#include <OscFilamentTag.h>
#include <OscTigerTagFlow.h>

#include <QComboBox>
#include <QCompleter>
#include <QCoreApplication>
#include <QDoubleSpinBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHash>
#include <QSet>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPushButton>
#include <QRegularExpression>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <limits>
#include <utility>

using namespace Qt::StringLiterals;
namespace tiger = osc::tiger;
namespace tigerdb = osc::tigerdb;

namespace {

// What differs from the others: "...S175..."
QString differingPart(const QString &text, const QSet<QString> &all)
{
    static const QRegularExpression separator(u"[-._/ ]"_s);
    const QStringList parts = text.split(separator);
    qsizetype shortest = parts.size();
    for (const QString &other : all)
        shortest = std::min(shortest, other.split(separator).size());
    // One part stays, also in the shortest
    qsizetype start = shortest - 1, end = shortest - 1;
    for (const QString &other : all) {
        const QStringList with = other.split(separator);
        qsizetype i = 0;
        while (i < start && with.at(i) == parts.at(i))
            ++i;
        start = i;
    }
    end -= start;
    for (const QString &other : all) {
        const QStringList with = other.split(separator);
        qsizetype i = 0;
        while (i < end && with.at(with.size() - 1 - i) == parts.at(parts.size() - 1 - i))
            ++i;
        end = i;
    }
    const auto length = [](const QStringList &list) { return list.join(u' ').size() + (list.isEmpty() ? 0 : 1); };
    qsizetype from = length(parts.first(start)), after = length(parts.last(end));
    for (const QString &other : all) { // separators count, too
        from = std::min<qsizetype>(from, std::mismatch(text.begin(), text.end(), other.begin(), other.end()).first - text.begin());
        after = std::min<qsizetype>(after, std::mismatch(text.rbegin(), text.rend(), other.rbegin(), other.rend()).first - text.rbegin());
    }
    return (from ? u"…"_s : QString()) + text.sliced(from, text.size() - from - after) + (after ? u"…"_s : QString());
}

// Only listed entries; typing searches them
QComboBox *searchCombo(QWidget *parent, const QString &objectName)
{
    auto *combo = new QComboBox(parent);
    combo->setObjectName(objectName);
    combo->setEditable(true);
    combo->setInsertPolicy(QComboBox::NoInsert);
    ui::showStart(combo);
    combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    combo->setMinimumContentsLength(8);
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
    box->setButtonSymbols(QAbstractSpinBox::NoButtons);
    return box;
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
    const TagPage page = tagPage(this, u"TigerTag"_s);
    m_card = page.card;
    m_banner = new SpoolBanner(this);
    page.choice->addWidget(m_banner);
    auto *missing = new DatabaseRow(u"tiger"_s, this);
    page.choice->addWidget(missing);

    auto *choice = new ui::Card(this);
    m_brand = searchCombo(choice, u"tigerBrand"_s);
    m_series = new QComboBox(choice);
    m_series->setObjectName(u"tigerSeries"_s);
    m_series->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_series->setMinimumContentsLength(8);
    QGridLayout *grid = ui::fieldGrid(2);
    grid->addWidget(ui::labelled(QCoreApplication::translate("OpenSpoolTab", "Brand"), m_brand, choice), 0, 0);
    grid->addWidget(ui::labelled(tr("Series"), m_series, choice), 0, 1);
    choice->setLayout(grid);
    page.choice->addWidget(choice);
    m_board = new ColorBoard(this);
    m_board->setObjectName(u"tigerBoard"_s);
    m_board->setAccessibleName(tr("Product"));
    m_board->setExtra(tr("Own values"));
    page.choice->addWidget(m_board);
    m_hint = ui::mutedLabel(tr("Choose a brand to see its products, or enter your own values."), this);
    m_hint->setWordWrap(true);
    page.choice->addWidget(m_hint);

    auto *own = new ui::Card(this);
    m_own = own;
    m_material = searchCombo(own, u"tigerMaterial"_s);
    m_aspect = new QComboBox(own);
    m_aspect->setObjectName(u"tigerAspect"_s);
    m_aspect2 = new QComboBox(own);
    m_aspect2->setObjectName(u"tigerAspect2"_s);
    for (QComboBox *combo : {m_aspect, m_aspect2}) {
        combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        combo->setMinimumContentsLength(6);
    }
    auto *colors = new QHBoxLayout;
    for (int i = 0; i < 3; ++i) {
        auto *edit = new QLineEdit(own);
        edit->setObjectName(u"tigerColor%1"_s.arg(i + 1));
        edit->setPlaceholderText(QCoreApplication::translate("OpenSpoolTab", "e.g. FF8800"));
        edit->setMaxLength(7);
        colors->addWidget(edit, 1);
        m_colors << edit;
        m_colorButtons << ui::colorButton(edit);
        colors->addWidget(m_colorButtons.last());
    }
    m_minTemp = spin(own, u"tigerMinTemp"_s, largest(&tiger::Data::nozzleMin), u" °C"_s, unset);
    m_maxTemp = spin(own, u"tigerMaxTemp"_s, largest(&tiger::Data::nozzleMax), u" °C"_s, unset);
    m_bedMin = spin(own, u"tigerBedMin"_s, largest(&tiger::Data::bedMin), u" °C"_s, unset);
    m_bedMax = spin(own, u"tigerBedMax"_s, largest(&tiger::Data::bedMax), u" °C"_s, unset);
    m_dryTemp = spin(own, u"tigerDryTemp"_s, largest(&tiger::Data::dryTemp), u" °C"_s, unset);
    m_dryTime = spin(own, u"tigerDryTime"_s, largest(&tiger::Data::dryTime), u" h"_s, unset);
    auto *drying = new QHBoxLayout;
    drying->addWidget(m_dryTemp, 1);
    drying->addWidget(m_dryTime, 1);
    m_weight = spin(own, u"tigerWeight"_s, int(tiger::MaxMeasure), u" g"_s, unset);
    m_diameter = new QComboBox(own);
    m_diameter->setObjectName(u"tigerDiameter"_s);
    for (const quint8 code : tiger::Diameters)
        m_diameter->addItem(QString::fromLatin1(tiger::diameterMm(code)), int(code));
    m_diameter->setCurrentIndex(m_diameter->findData(int(tiger::ownData().diameter)));
    QGridLayout *values = ui::fieldGrid(12);
    const auto place = [own, values](const QString &label, auto *field, int row, int column, int span) {
        values->addWidget(ui::labelled(label, field, own), row, column, 1, span);
    };
    place(QCoreApplication::translate("OpenSpoolTab", "Material"), m_material, 0, 0, 4);
    place(tr("Finish"), m_aspect, 0, 4, 4);
    place(tr("Second finish"), m_aspect2, 0, 8, 4);
    place(tr("Color codes"), colors, 1, 0, 12);
    place(QCoreApplication::translate("OpenSpoolTab", "Nozzle temperature"), ui::rangeRow(m_minTemp, m_maxTemp), 2, 0, 6);
    place(tr("Bed temperature"), ui::rangeRow(m_bedMin, m_bedMax), 2, 6, 6);
    place(tr("Drying"), drying, 3, 0, 6);
    place(tr("Weight"), m_weight, 3, 6, 3);
    place(tr("Diameter in mm"), m_diameter, 3, 9, 3);
    own->setLayout(values);
    page.choice->addWidget(own);

    // Of every spool, own values or not
    auto *spool = new ui::Card(this);
    m_remaining = spin(spool, u"tigerRemaining"_s, int(tiger::MaxMeasure), u" g"_s, tr("full spool"));
    m_td = new QDoubleSpinBox(spool);
    m_td->setObjectName(u"tigerTd"_s);
    m_td->setButtonSymbols(QAbstractSpinBox::NoButtons);
    m_td->setDecimals(1);
    m_td->setRange(0, tiger::TdMax / 10.0); // 0: not given
    m_td->setSingleStep(0.1);
    m_td->setSpecialValueText(unset);
    m_message = new QLineEdit(spool);
    m_message->setObjectName(u"tigerMessage"_s);
    m_message->setPlaceholderText(QCoreApplication::translate("OpenSpoolTab", "optional"));
    QGridLayout *rest = ui::fieldGrid(3);
    rest->addWidget(ui::labelled(tr("Remaining"), m_remaining, spool), 0, 0);
    rest->addWidget(ui::labelled(tr("Transmission distance (TD)"), m_td, spool), 0, 1);
    rest->addWidget(ui::labelled(tr("Message"), m_message, spool), 0, 2);
    spool->setLayout(rest);
    page.left->addWidget(spool);
    m_state = new QLabel(this);
    m_state->setObjectName(u"tigerState"_s);
    m_state->setWordWrap(true);
    page.left->addWidget(m_state);
    page.left->addStretch(1);

    m_write = new QPushButton(ui::icon(ui::Icon::Write), QCoreApplication::translate("OpenSpoolTab", "Write tag"), m_card);
    m_write->setObjectName(u"tigerWrite"_s);
    m_write->setToolTip(tr("On NTAG213, NTAG215 or NTAG216."));
    m_read = new QPushButton(ui::icon(ui::Icon::Read), QCoreApplication::translate("OpenSpoolTab", "Read tag"), m_card);
    m_read->setObjectName(u"tigerRead"_s);
    m_card->addButton(m_write, true);
    m_card->addButton(m_read);

    connect(m_board, &ColorBoard::picked, this, [this](int index) {
        m_ownOpen = index == m_board->extra();
        selectProduct(m_ownOpen ? -1 : m_board->tiles().at(index).id);
    });
    connect(m_brand, &QComboBox::currentIndexChanged, this, &TigerTagTab::onBrandChanged);
    connect(m_series, &QComboBox::currentIndexChanged, this, &TigerTagTab::onSeriesChanged);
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
        m_card->beginAction();
        if (!m_reader->start())
            emit logMessage(m_reader->result().message);
    });
    connect(m_write, &QPushButton::clicked, this, &TigerTagTab::writeTag);
    connect(m_reader, &TigerTagRead::finished, this, &TigerTagTab::finished);
    connect(m_writer, &TigerTagWrite::finished, this, [this](bool ok) {
        const ui::Outcome outcome = ui::outcomeOf(ok, m_writer->result().code);
        m_card->setOutcome(outcome);
        if (outcome != ui::Outcome::None)
            emit finished(ok);
        if (const int spool = m_banner->writeEnded(ok))
            emit written(spool, m_writer->result().identity.uid);
    });
    connect(missing, &DatabaseRow::wanted, this, &TigerTagTab::databaseWanted);
    connect(m_db, &TigerTagDb::loaded, this, [this, missing] {
        refillLists();
        missing->showDate(m_db->date());
    });

    fillLists();
    missing->showDate(m_db->date());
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
        m_aspect2->insertItem(0, tr("none"), 0);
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
    const QString series = m_series->currentText();
    const bool ownOpen = m_ownOpen;
    // Entered values are not the new blank form
    if (!blank)
        setData(m_blank);
    fillLists();
    if (!blank)
        setData(kept);
    for (qsizetype i = 0; i < m_colors.size() && !blank && !product(); ++i)
        m_colors.at(i)->setText(typed.at(i));
    // The series of a product stands already
    if (!product() && m_series->findText(series) >= 0) {
        const QSignalBlocker blocker(m_series);
        m_series->setCurrentIndex(m_series->findText(series));
        m_ownOpen = ownOpen;
        showProducts();
        updateStatus();
    }
}

const tigerdb::Product *TigerTagTab::product() const
{
    return m_product >= 0 && m_product < m_products.size() ? &m_products.at(m_product) : nullptr;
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
        const QSignalBlocker blocker(m_series);
        m_series->clear();
        for (const tigerdb::Product &p : std::as_const(m_products)) {
            const QString series = corebridge::fromStd(p.series);
            if (m_series->findText(series) < 0)
                m_series->addItem(series);
        }
        m_series->setCurrentIndex(m_series->count() ? 0 : -1);
    }
    m_series->setEnabled(m_series->count() > 0);
    onSeriesChanged();
}

void TigerTagTab::onSeriesChanged()
{
    showProducts();
    // Values of a product are no own ones
    if (std::exchange(m_product, -1) >= 0)
        showValues(m_blank);
    selectProduct(-1);
}

// Tiles of the chosen series
void TigerTagTab::showProducts()
{
    QList<ColorBoard::Tile> tiles;
    const QString series = m_series->currentText();
    for (qsizetype i = 0; i < m_products.size(); ++i) {
        const tigerdb::Product &p = m_products.at(i);
        if (corebridge::fromStd(p.series) != series)
            continue;
        QList<QColor> colors;
        for (const QString &code : tigertag::colors(p.data, *m_db))
            colors << QColor::fromString(code);
        tiles.append({corebridge::fromStd(p.name), colors, {}, int(i), {}});
    }
    // Same name in other sizes: what differs
    using Detail = QString (*)(const tigerdb::Product &);
    const auto distinguish = [this, &tiles](Detail detail) {
        QHash<std::pair<QString, QString>, QSet<QString>> details; // by what is shown
        for (const ColorBoard::Tile &tile : std::as_const(tiles))
            details[{tile.name, tile.detail}] << detail(m_products.at(tile.id));
        for (ColorBoard::Tile &tile : tiles) {
            const QString text = detail(m_products.at(tile.id));
            if (details.value({tile.name, tile.detail}).size() > 1 && !text.isEmpty())
                tile.detail += (tile.detail.isEmpty() ? QString() : u", "_s) + text;
        }
    };
    distinguish([](const tigerdb::Product &p) { return p.data.measure ? u"%1 g"_s.arg(p.data.measure) : QString(); });
    distinguish([](const tigerdb::Product &p) {
        const double mm = tigertag::diameter(p.data);
        return mm > 0 ? u"%1 mm"_s.arg(QLocale().toString(mm)) : QString();
    });
    const QList<ColorBoard::Tile> sizes = tiles;
    distinguish([](const tigerdb::Product &p) { return corebridge::fromStd(p.sku); });
    // Long numbers often differ in few characters
    QHash<std::pair<QString, QString>, QSet<QString>> skus;
    const auto sku = [this](const ColorBoard::Tile &tile) { return corebridge::fromStd(m_products.at(tile.id).sku); };
    for (const ColorBoard::Tile &tile : sizes) {
        if (!sku(tile).isEmpty())
            skus[{tile.name, tile.detail}] << sku(tile);
    }
    for (qsizetype i = 0; i < tiles.size(); ++i) {
        const QSet<QString> all = skus.value({sizes.at(i).name, sizes.at(i).detail});
        if (all.size() > 1 && !sku(tiles.at(i)).isEmpty())
            tiles[i].shortDetail = sizes.at(i).detail + (sizes.at(i).detail.isEmpty() ? QString() : u", "_s)
                                   + differingPart(sku(tiles.at(i)), all);
    }
    m_board->setTiles(tiles);
}

// The product number stands for these values
void TigerTagTab::selectProduct(int index)
{
    m_product = index;
    if (const tigerdb::Product *p = product()) {
        m_ownOpen = false;
        showValues(p->data);
    }
    checkSpool();
    updateStatus();
}

// Recommended values of the source, for own values
void TigerTagTab::onMaterialChanged()
{
    const tigerdb::Material *m = m_db->tables().material(quint16(m_material->currentData().toInt()));
    if (m && !product()) {
        tigertag::Data d;
        tigerdb::fillFromMaterial(&d, *m);
        if (m_ownNozzle) {
            d.nozzleMin = quint16(m_minTemp->value());
            d.nozzleMax = quint16(m_maxTemp->value());
        }
        if (m_ownBed) {
            d.bedMin = quint8(m_bedMin->value());
            d.bedMax = quint8(m_bedMax->value());
        }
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
    d.message = corebridge::toStd(m_message->text().trimmed());
    return d;
}

void TigerTagTab::setData(const tigertag::Data &d)
{
    m_leftOfSpool = 0;
    m_ownNozzle = m_ownBed = false;
    const int brand = d.brand ? d.brand : tiger::GenericBrand;
    if (m_brand->findData(brand) < 0) {
        const QSignalBlocker blocker(m_brand);
        const QString name = tigertag::brandName(d, *m_db);
        m_brand->addItem(name.isEmpty() ? QString::number(brand) : name, brand);
    }
    select(m_brand, brand);
    int index = -1;
    for (qsizetype i = 0; i < m_products.size() && d.kind == tiger::Kind::Plus; ++i) {
        if (m_products.at(i).id == d.product)
            index = int(i);
    }
    if (index >= 0)
        m_series->setCurrentIndex(m_series->findText(corebridge::fromStd(m_products.at(index).series)));
    m_ownOpen = false;
    selectProduct(index);
    if (index < 0)
        showValues(d);
    m_remaining->setValue(tiger::isUsed(d) ? int(tiger::gramsLeft(d)) : 0);
    m_td->setValue(d.td / 10.0);
    m_message->setText(corebridge::fromStd(d.message));
    updateStatus();
    m_board->reveal(m_board->current());
}

void TigerTagTab::fillFrom(const SpoolmanSpool &spool)
{
    m_card->startOver();
    const tigertag::Data d = spooltag::tigerTag(spool, *m_db);
    setData(d);
    // Missing values are asked for
    if (!d.diameter)
        m_diameter->setCurrentIndex(-1);
    if (spool.firstColor.isEmpty())
        m_colors.first()->clear();
    m_leftOfSpool = m_remaining->value();
    const osc::filamenttag::SpoolValues known = osc::filamenttag::valuesOf(spool.core);
    m_ownNozzle = known.nozzle > 0;
    m_ownBed = known.bed > 0 && d.bedMax == known.bed;
    m_banner->setSpool(spool.id, filamentNames());
}

QStringList TigerTagTab::filamentNames() const
{
    const tigerdb::Product *p = product();
    // Generic: Spoolman's brand is not in the list
    const bool generic = m_brand->currentData().toInt() == tiger::GenericBrand;
    return {generic ? QString() : m_brand->currentText(), p ? corebridge::fromStd(p->name) : u"-"_s};
}

void TigerTagTab::checkSpool()
{
    if (!m_banner->replacedBy(filamentNames()))
        return;
    m_ownNozzle = m_ownBed = false;
    if (m_remaining->value() == m_leftOfSpool)
        m_remaining->setValue(0);
}

void TigerTagTab::endSpool()
{
    m_banner->end();
}

bool TigerTagTab::isBlank(const tigertag::Data &data) const
{
    tigertag::Data own = data;
    own.brand = m_blank.brand;
    own.available = m_blank.available;
    own.td = m_blank.td;
    own.message = m_blank.message;
    return own == m_blank;
}

void TigerTagTab::showChoice()
{
    const tigertag::Data d = data();
    const tigerdb::Product *p = product();
    const bool own = !p && (m_ownOpen || !isBlank(d));
    m_own->setVisible(own);
    m_hint->setVisible(!own && m_products.isEmpty());
    int tile = own ? m_board->extra() : -1;
    for (qsizetype i = 0; i < m_board->tiles().size() && p; ++i) {
        if (m_board->tiles().at(i).id == m_product)
            tile = int(i);
    }
    m_board->setCurrent(tile);
    // Only where nothing else tells two apart
    QString sku = p ? corebridge::fromStd(p->sku) : QString();
    if (sku.isEmpty() || !m_board->tiles().value(tile).detail.endsWith(sku))
        sku.clear();
    QList<QColor> colors;
    for (const QString &code : p || !m_colors.first()->text().isEmpty() ? tigertag::colors(d, *m_db) : QStringList())
        colors << QColor::fromString(code);
    m_card->showSpool(m_brand->currentText().trimmed(),
                      p ? corebridge::fromStd(p->series) : tigertag::materialName(d, *m_db),
                      p ? corebridge::fromStd(p->name) : QString(), colors);
    const auto range = [](int from, int to) {
        return from && to ? u"%1–%2 °C"_s.arg(from).arg(to) : from || to ? u"%1 °C"_s.arg(from + to) : QString();
    };
    const double mm = tigertag::diameter(d);
    m_card->showFacts({{tr("Nozzle"), range(d.nozzleMin, d.nozzleMax)},
                       {tr("Bed"), range(d.bedMin, d.bedMax)},
                       {tr("Drying"), d.dryTemp && d.dryTime ? u"%1 °C, %2 h"_s.arg(d.dryTemp).arg(d.dryTime) : QString()},
                       {tr("Diameter"), mm > 0 && (p || own) ? u"%1 mm"_s.arg(QLocale().toString(mm)) : QString()},
                       {tr("Weight"), d.measure ? u"%1 g"_s.arg(tiger::grams(d)) : QString()},
                       {tr("SKU"), sku}});
}

void TigerTagTab::showState(const QString &text)
{
    m_state->setText(text);
    m_state->setHidden(text.isEmpty());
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
        }
    }
    showState(isBlank(d) ? QString() : errors().join(u'\n')); // blank: nothing entered yet
    showChoice();
}

// ---------------------------------------------------------------------------
// Tag
// ---------------------------------------------------------------------------
void TigerTagTab::writeTag()
{
    m_card->beginAction();
    if (const QStringList wrong = errors(); !wrong.isEmpty()) {
        showState(wrong.join(u'\n'));
        emit logMessage(wrong.first());
        return;
    }
    updateStatus(); // what was read is replaced
    m_banner->writeStarted();
    if (!m_writer->start(data(), true))
        m_banner->writeEnded(false);
}

void TigerTagTab::onRead(bool ok)
{
    if (!ok)
        return updateStatus();
    const taganalysis::Report &r = m_reader->result().report;
    const tigertag::Data &d = r.tiger;
    if (d.type != tiger::TypeFilament) {
        //: %1 = material, %2 = brand
        showState(tr("No filament: %1, %2").arg(tigertag::materialName(d, *m_db), tigertag::brandName(d, *m_db)));
        return;
    }
    setData(d);
    endSpool();
    QStringList lines;
    if (d.kind == tiger::Kind::Init)
        showState(tr("The tag is prepared for TigerTag, but holds no data yet."));
    else if (d.kind == tiger::Kind::Plus && !product())
        lines << tr("This product is not in the list. Update the databases in the settings.");
    if (r.tigerSignature == tiger::Signature::Valid)
        lines << tr("Certified by the manufacturer.");
    if (!lines.isEmpty())
        showState(lines.join(u'\n'));
}

#include "bambutab.h"

#include "core/bambuclone.h"
#include "core/bamburead.h"
#include "core/readerconnection.h"
#include "colorboard.h"
#include "databaserow.h"
#include "spoolcard.h"
#include "uihelpers.h"

#include <QColor>
#include <QComboBox>
#include <QGridLayout>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

#include <utility>

using namespace Qt::StringLiterals;

namespace {

const auto Between = " / "_L1;

// Of a variant "name / color"
QString typeOf(const QString &variant)
{
    return variant.left(variant.lastIndexOf(Between));
}

QString colorOf(const QString &variant)
{
    return variant.mid(variant.lastIndexOf(Between) + Between.size());
}

// "#RRGGBBAA" from block 5, else invalid
QColor rgbaColor(const QString &rgba)
{
    bool ok = false;
    const uint v = rgba.mid(1).toUInt(&ok, 16);
    if (rgba.size() != 9 || !rgba.startsWith(u'#') || !ok)
        return {};
    return QColor(int(v >> 24), int((v >> 16) & 0xFF), int((v >> 8) & 0xFF), int(v & 0xFF));
}

// "190–230 °C", one value or nothing
QString range(int from, int to)
{
    if (from <= 0 || to <= 0 || from == to)
        return from <= 0 && to <= 0 ? QString() : u"%1 °C"_s.arg(qMax(from, to));
    return u"%1–%2 °C"_s.arg(from).arg(to);
}

} // namespace

BambuTab::BambuTab(ReaderConnection *connection, PasswordStore *passwords, QWidget *parent)
    : QWidget(parent)
    , m_connection(connection)
{
    const TagPage page = tagPage(this, u"Bambu Lab"_s);
    m_card = page.card;
    m_database = new DatabaseRow(u"bambu"_s, this);
    page.choice->addWidget(m_database);

    auto *choice = new ui::Card(this);
    m_material = new QComboBox(choice);
    m_material->setObjectName(u"bambuMaterial"_s);
    m_type = new QComboBox(choice);
    m_type->setObjectName(u"bambuType"_s);
    for (QComboBox *combo : {m_material, m_type}) {
        combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        combo->setMinimumContentsLength(8);
    }
    QGridLayout *grid = ui::fieldGrid(2);
    grid->addWidget(ui::labelled(tr("Material"), m_material, choice), 0, 0);
    grid->addWidget(ui::labelled(tr("Type"), m_type, choice), 0, 1);
    choice->setLayout(grid);
    page.choice->addWidget(choice);
    m_board = new ColorBoard(this);
    m_board->setObjectName(u"bambuBoard"_s);
    m_board->setAccessibleName(tr("Color"));
    page.choice->addWidget(m_board);
    page.left->addStretch(1);

    // Originals are read-only: full clone onto magic tags
    m_clone = new QPushButton(ui::icon(ui::Icon::Write), tr("Write clone"), m_card);
    m_clone->setObjectName(u"bambuClone"_s);
    m_clone->setToolTip(tr("Onto a magic tag: an original cannot be changed."));
    m_read = new QPushButton(ui::icon(ui::Icon::Read), tr("Read tag"), m_card);
    m_read->setObjectName(u"bambuRead"_s);
    m_amsCheck = new QPushButton(ui::icon(ui::Icon::Shield), tr("Check AMS safety"), m_card);
    m_amsCheck->setObjectName(u"bambuAmsCheck"_s);
    m_amsCheck->setToolTip(tr("Checks whether the AMS could make the clone unusable."));
    m_card->addButton(m_clone, true);
    m_card->addButton(m_read);
    m_card->addButton(m_amsCheck);

    connect(m_material, &QComboBox::currentIndexChanged, this, [this] {
        m_dump = {};
        refreshTypes();
    });
    connect(m_type, &QComboBox::currentIndexChanged, this, [this] {
        m_dump = {};
        refreshColors();
    });
    connect(m_board, &ColorBoard::picked, this, [this] {
        m_dump = {}; // another filament
        showDump();
    });
    connect(m_database, &DatabaseRow::wanted, this, &BambuTab::databaseWanted);
    connect(m_read, &QPushButton::clicked, this, &BambuTab::readTag);
    connect(m_clone, &QPushButton::clicked, this, &BambuTab::writeClone);
    connect(m_amsCheck, &QPushButton::clicked, this, [this] {
        m_card->beginAction();
        m_cloning = false;
        m_cloner->checkAms();
    });
    for (QPushButton *b : {m_read, m_amsCheck})
        ui::needsReader(b, m_connection);
    m_offerClone = ui::needsReader(m_clone, m_connection, [this] { return m_board->current() >= 0; },
                                   tr("Select material, type and color first."));
    m_cloner = new BambuClone(m_connection, passwords, &m_asker, this);
    connect(m_cloner, &BambuClone::logMessage, this, &BambuTab::logMessage);
    connect(m_cloner, &BambuClone::hint, this, [this](const Hint &h) { emit logLink(ui::linkFor(h)); });
    connect(m_cloner, &BambuClone::amsWarning, this,
            [this](const QString &text) { QMessageBox::warning(this, tr("AMS check"), text); });
    connect(m_cloner, &BambuClone::finished, this, [this](bool ok) {
        const BambuClone::Result &r = m_cloner->result();
        keepDump(r.dump); // a stopped clone keeps its own
        const ui::Outcome outcome = ui::outcomeOf(ok, r.code);
        if (m_cloning)
            m_card->setOutcome(outcome);
        if (outcome != ui::Outcome::None)
            emit finished(ok);
    });
    m_reader = new BambuRead(m_connection, &m_store, this);
    connect(m_reader, &BambuRead::logMessage, this, &BambuTab::logMessage);
    connect(m_reader, &BambuRead::hint, this, [this](const Hint &h) { emit logLink(ui::linkFor(h)); });
    connect(m_reader, &BambuRead::finished, this, &BambuTab::onReadFinished);
    connect(m_reader, &BambuRead::finished, this, &BambuTab::finished);

    reloadStore();
}

void BambuTab::reloadStore()
{
    m_store = BambuDumpStore();
    m_store.load();
    refreshMaterials();
    m_database->showDate(m_store.date());
}

void BambuTab::refreshMaterials()
{
    const QString current = m_material->currentText();
    const QStringList materials = m_store.materials();
    if (materials != std::exchange(m_materials, materials)) {
        const QSignalBlocker blocker(m_material);
        m_material->clear();
        m_material->addItems(materials);
        // The usual one first
        const int kept = m_material->findText(current);
        m_material->setCurrentIndex(kept >= 0 ? kept : qMax(0, m_material->findText(u"PLA"_s)));
    }
    refreshTypes();
}

void BambuTab::refreshTypes()
{
    const QString current = m_type->currentText();
    QStringList types;
    for (const QString &variant : m_store.variants(m_material->currentText())) {
        const QString type = typeOf(variant);
        if (!types.contains(type))
            types << type;
    }
    {
        const QSignalBlocker blocker(m_type);
        m_type->clear();
        m_type->addItems(types);
        m_type->setCurrentIndex(types.isEmpty() ? -1 : qMax(0, m_type->findText(current)));
    }
    refreshColors();
}

void BambuTab::refreshColors()
{
    const QString material = m_material->currentText();
    const QString before = variant();
    QList<ColorBoard::Tile> tiles;
    for (const QString &variant : m_store.variants(material)) {
        if (typeOf(variant) != m_type->currentText())
            continue;
        const QStringList uids = m_store.uids(material, variant);
        const QColor color = uids.isEmpty() ? QColor() : rgbaColor(m_store.readDump(uids.first()).colorRgba());
        tiles.append({colorOf(variant), color.isValid() ? QList<QColor>{color} : QList<QColor>()});
    }
    m_board->setTiles(tiles);
    m_shownType = m_type->currentText();
    if (!before.isEmpty() && typeOf(before) == m_shownType)
        m_board->setCurrent(m_board->indexOf(colorOf(before)));
    showDump();
}

// The lists follow the tag just read
void BambuTab::selectFilament(const BambuDump &dump)
{
    QString material, variant;
    if (!m_store.place(dump, &material, &variant)) {
        m_board->setCurrent(-1);
        return;
    }
    const QSignalBlocker b1(m_material);
    const QSignalBlocker b2(m_type);
    m_material->setCurrentIndex(m_material->findText(material));
    refreshTypes();
    m_type->setCurrentIndex(m_type->findText(typeOf(variant)));
    refreshColors();
    m_board->setCurrent(m_board->indexOf(colorOf(variant)));
    m_board->reveal(m_board->current());
}

QString BambuTab::variant() const
{
    const int index = m_board->current();
    return index < 0 ? QString() : m_shownType + Between + m_board->tiles().at(index).name;
}

// The last tag, else the first stored
void BambuTab::showDump()
{
    const QStringList uids = m_store.uids(m_material->currentText(), variant());
    const BambuDump dump = m_dump.isValid() || uids.isEmpty() ? m_dump : m_store.readDump(uids.first());
    const QColor color = rgbaColor(dump.colorRgba());
    const int index = m_board->current();
    const QString name = index >= 0 ? m_board->tiles().at(index).name : QString();
    m_card->showSpool(u"Bambu Lab"_s, dump.isValid() ? dump.filamentName() : m_type->currentText(), name,
                      color.isValid() ? QList<QColor>{color} : QList<QColor>());
    const osc::bambu::Values v = dump.values();
    m_card->showFacts({{tr("Nozzle"), range(v.nozzleMin, v.nozzleMax)},
                       {tr("Drying"), v.dryTemp && v.dryTime ? u"%1 °C, %2 h"_s.arg(v.dryTemp).arg(v.dryTime) : QString()},
                       {tr("Weight"), v.weight ? u"%1 g"_s.arg(v.weight) : QString()},
                       {tr("Diameter"), v.diameter > 0 ? u"%1 mm"_s.arg(QLocale().toString(v.diameter)) : QString()}});
    m_offerClone();
}

void BambuTab::keepDump(const BambuDump &dump)
{
    m_dump = dump;
    if (dump.isValid())
        m_lastUid = dump.uid;
}

bool BambuTab::pickRandomDump()
{
    const BambuDumpStore::Pick pick = m_store.pickRandom(m_material->currentText(), variant(), m_lastUid);
    if (pick.code.isEmpty()) {
        keepDump(pick.dump);
        showDump();
    } else {
        emit logMessage(pick.message);
    }
    return pick.code.isEmpty();
}

void BambuTab::readTag()
{
    m_card->beginAction();
    m_reader->start();
}

void BambuTab::onReadFinished(bool ok)
{
    if (!ok)
        return;
    const BambuRead::Result &r = m_reader->result();
    if (r.stored == BambuRead::Stored::Saved)
        refreshMaterials();
    keepDump(r.dump);
    selectFilament(m_dump);
    showDump();
}

void BambuTab::writeClone()
{
    const bool picked = pickRandomDump(); // may change the card
    m_card->beginAction();
    if (!picked)
        return;
    m_cloning = true;
    const QStringList uids = m_store.uids(m_material->currentText(), variant());
    m_cloner->start(m_dump, [this, uids](const QString &uid) {
        return uids.contains(uid) ? m_store.readDump(uid) : BambuDump();
    });
}

#include "spoolmantab.h"

#include "core/corebridge.h"
#include "core/protocol.h"
#include "core/readeraction.h"
#include "core/readerconnection.h"
#include "core/spoolmantransfer.h"
#include "core/taganalyzer.h"
#include "core/tagidentity.h"
#include "core/usedtags.h"
#include "locationdialog.h"
#include "newspooldialog.h"
#include "spoolcard.h"
#include "theme.h"
#include "uihelpers.h"
#include "weighdialog.h"

#include <QCheckBox>
#include <QColor>
#include <QComboBox>
#include <QCoreApplication>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QHideEvent>
#include <QItemSelectionModel>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMenu>
#include <QPainter>
#include <QPointer>
#include <QPushButton>
#include <QSettings>
#include <QShowEvent>
#include <QStyledItemDelegate>
#include <QTableWidget>
#include <QToolTip>
#include <QVBoxLayout>

#include <algorithm>

using namespace Qt::StringLiterals;
namespace spoolman = osc::spoolman;

namespace {
const QString UrlKey = SpoolmanLink::urlKey();
const QString UserKey = SpoolmanLink::userKey();
const QString PasswordKey = SpoolmanLink::passwordKey();
const QString PasswordServerKey = SpoolmanLink::passwordServerKey();
const auto OrderKey = "spoolman/order"_L1;

enum Column { Id, Filament, Material, Color, Remaining, Tags, Columns };
constexpr int NameRole = Qt::UserRole;      // of Filament: name and what it is
constexpr int DetailRole = Qt::UserRole + 1;
constexpr int ColorsRole = Qt::UserRole + 2; // of Color
constexpr int PartRole = Qt::UserRole + 3;   // of Remaining: 0 to 1, else unknown
constexpr int Gap = 7;
constexpr int Circle = 42;

QList<QColor> colorsOf(const SpoolmanSpool &spool)
{
    QList<QColor> out;
    for (const QString &code : spool.colorHex.split(u',', Qt::SkipEmptyParts)) {
        const QColor color = ui::codeColor(code);
        if (color.isValid())
            out << color;
    }
    return out;
}

std::vector<spoolman::Spool> coresOf(const QList<SpoolmanSpool> &spools)
{
    std::vector<spoolman::Spool> out;
    out.reserve(size_t(spools.size()));
    for (const SpoolmanSpool &s : spools)
        out.push_back(s.core);
    return out;
}

using osc::database::Kind;

// Tag types to write, as in the sidebar
QList<Kind> writeKinds()
{
    QList<Kind> kinds;
    for (const Kind kind : {Kind::OpenSpool, Kind::OpenPrintTag, Kind::TigerTag}) {
        if (usedtags::isUsed(usedtags::id(kind)))
            kinds << kind;
    }
    return kinds;
}

// Rows as boxes across all columns
class SpoolDelegate : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        const theme::Colors &c = theme::colors();
        const auto *table = static_cast<const QTableWidget *>(option.widget);
        const bool chosen = option.state & QStyle::State_Selected;
        painter->save();
        painter->setClipRect(option.rect);
        painter->fillRect(option.rect, c.page); // no marker of the table
        painter->setRenderHint(QPainter::Antialiasing);
        const QRectF row(0, option.rect.top(), table->viewport()->width(), option.rect.height() - Gap);
        painter->setPen(chosen ? QPen(c.accent, 2) : QPen(Qt::NoPen));
        painter->setBrush(chosen ? c.selected : c.card);
        painter->drawRoundedRect(chosen ? row.adjusted(1, 1, -1, -1) : row, 11, 11);
        if (index.row() == table->currentIndex().row() && table->hasFocus()
            && table->window()->testAttribute(Qt::WA_KeyboardFocusChange))
            ui::paintRing(painter, chosen ? row.adjusted(4, 4, -4, -4) : row, chosen ? 8 : 11);
        const QRect box = option.rect.adjusted(0, 0, 0, -Gap);
        const QFont font = option.font;
        QFont small = font;
        small.setPointSizeF(font.pointSizeF() * 0.93);
        const QString text = index.data().toString();
        switch (index.column()) {
        case Id:
            painter->setFont(small);
            painter->setPen(c.muted);
            painter->drawText(box.adjusted(16, 0, 0, 0), Qt::AlignLeft | Qt::AlignVCenter, text);
            break;
        case Filament: {
            const QModelIndex color = index.siblingAtColumn(Color);
            const QRectF circle(box.left() + 4, box.center().y() - Circle / 2.0, Circle, Circle);
            ui::paintColors(painter, circle, color.data(ColorsRole).value<QList<QColor>>());
            QRect lines = box.adjusted(NameLeft, 0, -NameRight, 0);
            painter->setFont(font);
            painter->setPen(index.data(Qt::ForegroundRole).isValid() ? c.muted : c.text);
            const int height = option.fontMetrics.height();
            lines.setTop(box.center().y() - height);
            painter->drawText(lines, Qt::AlignLeft | Qt::AlignTop,
                              option.fontMetrics.elidedText(index.data(NameRole).toString(), Qt::ElideRight, lines.width()));
            painter->setFont(small);
            painter->setPen(c.muted);
            lines.setTop(box.center().y() + 2);
            painter->drawText(lines, Qt::AlignLeft | Qt::AlignTop,
                              painter->fontMetrics().elidedText(index.data(DetailRole).toString(), Qt::ElideRight, lines.width()));
            break;
        }
        case Remaining: {
            const QVariant part = index.data(PartRole);
            const int room = option.fontMetrics.horizontalAdvance(u"00000 g"_s);
            if (part.isValid()) {
                QRectF bar(box.left(), box.center().y() - 3, box.width() - room - 12, 7);
                painter->setPen(Qt::NoPen);
                painter->setBrush(chosen ? c.line : c.raised);
                painter->drawRoundedRect(bar, 3.5, 3.5);
                bar.setWidth(bar.width() * qBound(0.0, part.toDouble(), 1.0));
                painter->setBrush(c.accent);
                if (bar.width() >= 1)
                    painter->drawRoundedRect(bar, 3.5, 3.5);
            }
            painter->setPen(c.text);
            painter->drawText(box, Qt::AlignRight | Qt::AlignVCenter, text);
            break;
        }
        case Tags:
            if (!text.isEmpty())
                ui::paintIcon(painter, ui::Icon::Tag, QRectF(box.left() + 14, box.center().y() - 9, 19, 19), c.accent);
            break;
        }
        painter->restore();
    }

    // Cut names in full
    bool helpEvent(QHelpEvent *event, QAbstractItemView *view, const QStyleOptionViewItem &option,
                   const QModelIndex &index) override
    {
        if (event->type() != QEvent::ToolTip || index.column() != Filament)
            return QStyledItemDelegate::helpEvent(event, view, option, index);
        const int room = option.rect.width() - NameLeft - NameRight;
        const QString name = index.data(NameRole).toString(), detail = index.data(DetailRole).toString();
        if (qMax(option.fontMetrics.horizontalAdvance(name), option.fontMetrics.horizontalAdvance(detail)) > room)
            QToolTip::showText(event->globalPos(), name + u'\n' + detail, view);
        else
            QToolTip::hideText();
        return true;
    }

private:
    static constexpr int NameLeft = Circle + 18, NameRight = 10;
};

class SpoolTable : public QTableWidget
{
public:
    explicit SpoolTable(QWidget *parent)
        : QTableWidget(0, Columns, parent)
    {
        setObjectName(u"spoolTable"_s);
        setFrameShape(QFrame::NoFrame);
        viewport()->setAutoFillBackground(false);
        setShowGrid(false);
        setItemDelegate(new SpoolDelegate(this));
        horizontalHeader()->hide();
        verticalHeader()->hide();
        setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setEditTriggers(QAbstractItemView::NoEditTriggers);
        setSelectionBehavior(QAbstractItemView::SelectRows);
        setSelectionMode(QAbstractItemView::SingleSelection);
        setTabKeyNavigation(false);
        setContextMenuPolicy(Qt::CustomContextMenu);
        const int text = fontMetrics().height();
        verticalHeader()->setMinimumSectionSize(20);
        verticalHeader()->setDefaultSectionSize(qMax(Circle, 2 * text) + 24 + Gap);
        setColumnHidden(Material, true);
        setColumnHidden(Color, true);
        horizontalHeader()->setMinimumSectionSize(20);
        horizontalHeader()->setSectionResizeMode(Filament, QHeaderView::Stretch);
        setColumnWidth(Id, fontMetrics().horizontalAdvance(u"0000"_s) + 26);
        setColumnWidth(Remaining, 170 + fontMetrics().horizontalAdvance(u"00000 g"_s));
        setColumnWidth(Tags, 48);
        // The ring goes around the whole row
        connect(this, &QTableWidget::currentCellChanged, viewport(), qOverload<>(&QWidget::update));
    }
};

} // namespace

SpoolmanTab::SpoolmanTab(ReaderConnection *connection, QWidget *parent)
    : QWidget(parent)
    , m_connection(connection)
    , m_uidReader(new ReaderAction(connection, u"spoolman-uid"_s, this))
    , m_tagReader(new TagAnalyzer(connection, nullptr, this))
    , m_spoolman(new SpoolmanLink(&m_asker, this))
    , m_transfer(new SpoolmanTransfer(connection, m_spoolman, &m_asker, this))
    , m_secrets(SecretBackend::createSystemBackend())
{
    m_spoolman->setCredentials(
        [this](std::function<void()> next) { withCredentials(std::move(next)); });
    const ui::PageLayout page = ui::pageLayout(this, u"Spoolman"_s);
    m_search = new QLineEdit(this);
    m_search->setObjectName(u"spoolmanSearch"_s);
    m_search->setPlaceholderText(tr("Search"));
    m_search->setClearButtonEnabled(true);
    m_search->setMinimumWidth(160);
    m_search->setMaximumWidth(220);
    m_order = new QComboBox(this);
    m_order->setObjectName(u"spoolmanOrder"_s);
    m_order->setToolTip(tr("Order"));
    m_order->setAccessibleName(tr("Order"));
    for (const spoolman::Order order : spoolman::Orders)
        m_order->addItem(corebridge::toQString(spoolman::orderText(order)),
                         QString::fromLatin1(spoolman::orderId(order)));
    const spoolman::Order stored = spoolman::orderOf(corebridge::toStd(QSettings().value(OrderKey).toString()));
    m_order->setCurrentIndex(m_order->findData(QString::fromLatin1(spoolman::orderId(stored))));
    ui::scrollWithWheel(this);
    m_withoutTag = new ui::Switch(tr("Without tag"), this);
    m_withoutTag->setObjectName(u"spoolmanWithoutTag"_s);
    m_showArchived = new ui::Switch(tr("Archived spools"), this);
    m_showArchived->setObjectName(u"spoolmanShowArchived"_s);
    m_refresh = ui::iconButton(ui::Icon::Update, tr("Refresh"), this);
    m_refresh->setObjectName(u"spoolmanRefresh"_s);
    page.head->addWidget(m_search, 10); // before the gap grows
    page.head->addWidget(m_order);
    page.head->addWidget(m_withoutTag);
    page.head->addWidget(m_showArchived);
    page.head->addWidget(m_refresh);

    auto *columns = new QHBoxLayout;
    columns->setSpacing(16);
    auto *left = new QVBoxLayout;
    auto *noServer = new ui::Card(this);
    m_noServer = noServer;
    auto *text = new QLabel(tr("Links a tag to a spool in Spoolman. Nothing is written onto the tag, so any "
                               "tag works."),
                            noServer);
    text->setWordWrap(true);
    QPushButton *enter = ui::makePrimary(ui::button(tr("Enter server..."), noServer));
    enter->setObjectName(u"spoolmanEnterServer"_s);
    auto *noServerRow = new QHBoxLayout(noServer);
    noServerRow->addWidget(text, 1);
    noServerRow->addWidget(enter);
    left->addWidget(noServer);
    m_nothing = ui::mutedLabel({}, this);
    m_nothing->setObjectName(u"spoolmanNothing"_s);
    m_nothing->hide();
    left->addWidget(m_nothing);
    m_spools = new SpoolTable(this);
    left->addWidget(m_spools, 1);
    columns->addLayout(left, 1);

    m_card = new SpoolCard(this);
    m_relocate = ui::iconButton(ui::Icon::Write, tr("Change location"), m_card);
    m_relocate->setObjectName(u"spoolmanLocation"_s);
    m_relocate->setFlat(true);
    m_relocate->setCursor(Qt::PointingHandCursor);
    m_relocate->setFixedWidth(20); // its icon ends with the values
    m_card->setFactButton(tr("Location"), m_relocate);
    m_write = new QPushButton(ui::icon(ui::Icon::Write), tr("Write tag"), m_card);
    m_write->setObjectName(u"spoolmanWrite"_s);
    m_link = new QPushButton(tr("Link tag"), m_card); // no icons: too wide in German
    m_link->setObjectName(u"spoolmanLink"_s);
    m_new = new QPushButton(tr("New spool..."), m_card);
    m_new->setObjectName(u"spoolmanNew"_s);
    m_unlink = new QPushButton(tr("Unlink tag"), m_card);
    m_unlink->setObjectName(u"spoolmanUnlink"_s);
    m_find = new QPushButton(ui::icon(ui::Icon::Search), tr("Find by tag"), m_card);
    m_find->setObjectName(u"spoolmanFind"_s);
    m_weigh = new QPushButton(ui::icon(ui::Icon::Scale), tr("Weigh..."), m_card);
    m_weigh->setObjectName(u"spoolmanWeigh"_s);
    m_retire = new QPushButton(ui::icon(ui::Icon::Archive), tr("Spool empty..."), m_card);
    m_retire->setObjectName(u"spoolmanEmpty"_s);
    m_card->addButton(m_write, true);
    m_card->addButtons(m_link, m_new);
    m_card->addButtons(m_weigh, m_retire);
    m_card->addButtonLine();
    m_card->addButtons(m_find, m_unlink);
    columns->addWidget(m_card);
    page.content->addLayout(columns, 1);

    buildServerDialog();
    // Stands in the settings
    m_send = ui::button(tr("Spoolman server"), ui::Icon::Display, this);
    m_send->setObjectName(u"spoolmanSend"_s);
    m_send->hide();

    connect(enter, &QPushButton::clicked, this, &SpoolmanTab::editServer);
    const auto filterAnew = [this] {
        m_keptSpool = 0;
        filterSpools();
    };
    connect(m_search, &QLineEdit::textChanged, this, filterAnew);
    connect(m_withoutTag, &QCheckBox::toggled, this, filterAnew);
    connect(m_order, &QComboBox::currentIndexChanged, this, [this] {
        QSettings().setValue(OrderKey, m_order->currentData());
        showSpools(m_spoolList);
        if (selectedRow() < 0)
            m_spools->scrollToTop();
    });
    connect(m_spools, &QTableWidget::itemSelectionChanged, this, &SpoolmanTab::showSpool);
    connect(m_serverUrl, &QLineEdit::editingFinished, this, &SpoolmanTab::saveUrl);
    connect(m_serverUrl, &QLineEdit::textChanged, this, &SpoolmanTab::updateButtons);
    connect(m_user, &QLineEdit::editingFinished, this, &SpoolmanTab::onUserEdited);
    connect(m_password, &QLineEdit::editingFinished, this, [this] {
        // Waits in its field for a valid address
        if (!m_password->text().isEmpty() && !SpoolmanLink::origin(m_serverUrl->text()).isEmpty())
            savePassword();
    });
    connect(m_send, &QPushButton::clicked, this, &SpoolmanTab::sendToDevice);
    connect(m_transfer, &SpoolmanTransfer::logMessage, this, &SpoolmanTab::logMessage);
    connect(m_refresh, &QPushButton::clicked, this, [this] { loadSpools(); });
    connect(m_showArchived, &QCheckBox::toggled, this, [this] { loadSpools(); });
    connect(m_spools, &QTableWidget::itemSelectionChanged, this, &SpoolmanTab::updateButtons);
    connect(m_spools, &QTableWidget::customContextMenuRequested, this, &SpoolmanTab::showSpoolMenu);
    connect(m_link, &QPushButton::clicked, this, [this] { readUid(TagAction::Link); });
    connect(m_new, &QPushButton::clicked, this, &SpoolmanTab::newSpool);
    connect(m_write, &QPushButton::clicked, this, &SpoolmanTab::offerWriting);
    connect(m_weigh, &QPushButton::clicked, this, &SpoolmanTab::weighSpool);
    connect(m_retire, &QPushButton::clicked, this, &SpoolmanTab::retireSpool);
    connect(m_relocate, &QPushButton::clicked, this, &SpoolmanTab::changeLocation);
    connect(m_unlink, &QPushButton::clicked, this, [this] { readUid(TagAction::Unlink); });
    connect(m_find, &QPushButton::clicked, this, [this] { readUid(TagAction::Find); });
    connect(m_spoolman, &SpoolmanLink::logMessage, this, &SpoolmanTab::logMessage);
    connect(m_connection, &ReaderConnection::busyChanged, this, &SpoolmanTab::updateButtons);
    connect(m_connection, &ReaderConnection::connectionChanged, this, &SpoolmanTab::updateButtons);
    connect(m_connection, &ReaderConnection::readerReady, this, &SpoolmanTab::updateButtons);
    connect(m_connection->processes(), &ProcessTracker::changed, this, &SpoolmanTab::updateButtons);
    updateButtons();
    showSpool();
    connect(m_uidReader, &ReaderAction::finished, this, &SpoolmanTab::onUidRead);
    m_tagReader->setProcessName(tr("Read tag"));
    connect(m_tagReader, &TagAnalyzer::finished, this, &SpoolmanTab::onTagRead);
}

void SpoolmanTab::buildServerDialog()
{
    m_serverDialog = new QDialog(this);
    m_serverDialog->setObjectName(u"spoolmanServerDialog"_s);
    m_serverDialog->setWindowTitle(tr("Spoolman server"));
    m_serverDialog->setMinimumWidth(460);
    QSettings settings;
    m_serverUrl = new QLineEdit(settings.value(UrlKey).toString(), m_serverDialog);
    m_serverUrl->setObjectName(u"spoolmanUrl"_s);
    m_serverUrl->setPlaceholderText(tr("e.g. http://spoolman.local:7912"));
    m_user = new QLineEdit(settings.value(UserKey).toString(), m_serverDialog);
    m_user->setObjectName(u"spoolmanUser"_s);
    m_user->setPlaceholderText(tr("only if the server asks for a login"));
    m_user->setToolTip(tr("Clearing the user name also deletes the saved password."));
    m_password = new QLineEdit(m_serverDialog);
    m_password->setObjectName(u"spoolmanPassword"_s);
    m_password->setEchoMode(QLineEdit::Password);
    m_password->setToolTip(m_secrets->isPersistent()
                               ? tr("Saved in the system keychain and never shown.")
                               : tr("Kept only until OmniSpool closes (no system keychain)."));
    auto *root = new QVBoxLayout(m_serverDialog);
    root->setSpacing(14);
    root->addWidget(ui::labelled(tr("Address"), m_serverUrl, m_serverDialog));
    QGridLayout *login = ui::fieldGrid(2);
    login->addWidget(ui::labelled(tr("User name"), m_user, m_serverDialog), 0, 0);
    login->addWidget(ui::labelled(tr("Password"), m_password, m_serverDialog), 0, 1);
    root->addLayout(login);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, m_serverDialog);
    root->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::rejected, m_serverDialog, &QDialog::reject);
    connect(m_serverDialog, &QDialog::finished, this, [this] {
        // Escape ends no input; one message is enough
        QString error;
        if (server().isEmpty() || SpoolmanClient::serverUrl(server(), &error).isValid())
            saveUrl();
        onUserEdited();
        emit serverEntered();
        if (m_listServer != m_serverUrl->text()) {
            // Other spools have these numbers there
            m_writtenUid.clear();
            m_tagSpool = 0;
            m_listServer.clear();
            setMark(0, ui::Outcome::None);
            emit serverChanged();
            showSpools({});
        }
        if (!m_serverUrl->text().trimmed().isEmpty())
            loadSpools();
    });
}

void SpoolmanTab::editServer()
{
    m_serverDialog->open();
    m_serverUrl->setFocus();
}

QString SpoolmanTab::server() const
{
    return m_serverUrl->text().trimmed();
}

void SpoolmanTab::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    updateButtons(); // the tag types may differ now
    // Tab switch, not restoring a minimized window
    if (!event->spontaneous() && !m_serverUrl->text().trimmed().isEmpty())
        loadSpools();
}

void SpoolmanTab::hideEvent(QHideEvent *event)
{
    QWidget::hideEvent(event);
    if (!event->spontaneous()) // as OutcomeMark
        setMark(0, ui::Outcome::None);
}

// ---------------------------------------------------------------------------
// Server access
// ---------------------------------------------------------------------------
void SpoolmanTab::saveUrl()
{
    const QString text = m_serverUrl->text().trimmed();
    QString error;
    // Never store an address with credentials
    if (!text.isEmpty() && !SpoolmanClient::serverUrl(text, &error).isValid()) {
        emit logMessage(error);
        return;
    }
    QSettings().setValue(UrlKey, text);
}

void SpoolmanTab::onUserEdited()
{
    const QString user = m_user->text().trimmed();
    QSettings settings;
    const bool cleared = user.isEmpty() && !settings.value(UserKey).toString().isEmpty();
    settings.setValue(UserKey, user);
    if (!cleared)
        return;
    m_spoolman->setPassword({});
    settings.remove(PasswordServerKey);
    QPointer<SpoolmanTab> self(this);
    m_secrets->remove(PasswordKey, [self](bool ok, const QByteArray &, const QString &error) {
        if (!self)
            return;
        emit self->logMessage(ok ? tr("Saved Spoolman password deleted.")
                                 : tr("Deleting the saved Spoolman password failed: %1")
                                       .arg(error));
    });
}

void SpoolmanTab::savePassword()
{
    const QString password = m_password->text();
    m_password->clear();
    m_spoolman->setPassword(password);
    QSettings().setValue(PasswordServerKey, SpoolmanLink::origin(m_serverUrl->text()));
    QPointer<SpoolmanTab> self(this);
    m_secrets->write(PasswordKey, password.toUtf8(),
                     [self](bool ok, const QByteArray &, const QString &error) {
        if (!self)
            return;
        if (!ok) {
            emit self->logMessage(tr("Saving the Spoolman password failed: %1").arg(error));
        } else if (self->m_secrets->isPersistent()) {
            emit self->logMessage(tr("Spoolman password saved."));
        } else {
            emit self->logMessage(tr("The Spoolman password is kept only until OmniSpool "
                                     "closes (no system keychain)."));
        }
    });
}

bool SpoolmanTab::beginNet()
{
    if (m_spoolman->isBusy())
        return false;
    m_spoolman->setServer(m_serverUrl->text());
    m_spoolman->setUser(m_user->text());
    m_spoolman->setPasswordTyped(!m_password->text().isEmpty());
    setNetBusy(true);
    return true;
}

bool SpoolmanTab::beginNetOrTell()
{
    const bool begun = beginNet();
    if (!begun)
        emit logMessage(tr("Another Spoolman request is still running; try again afterwards."));
    return begun;
}

void SpoolmanTab::withCredentials(std::function<void()> next)
{
    // Use a typed password without focus change
    if (!m_password->text().isEmpty())
        savePassword();
    m_spoolman->login(m_secrets.get(), {}, tr("If it needs one, enter it in the settings under Spoolman server."), std::move(next));
}

void SpoolmanTab::setNetBusy(bool busy)
{
    m_netBusy = busy;
    updateButtons();
    if (!busy && !m_writtenUid.isEmpty())
        QMetaObject::invokeMethod(this, [this] { linkWritten(m_tagSpool, std::exchange(m_writtenUid, {})); },
                                  Qt::QueuedConnection);
    else if (!busy && std::exchange(m_reload, false))
        QMetaObject::invokeMethod(this, [this] { loadSpools(); }, Qt::QueuedConnection);
}

void SpoolmanTab::updateButtons()
{
    for (QWidget *w : std::initializer_list<QWidget *>{m_refresh, m_showArchived})
        w->setEnabled(!m_netBusy);
    m_noServer->setVisible(m_serverUrl->text().trimmed().isEmpty());
    const bool free = ui::readerFree(m_connection) && !m_netBusy;
    const bool chosen = selectedRow() >= 0;
    const QString reason = m_connection->inUseMessage(true);
    m_link->setEnabled(free && chosen);
    const QString choose = chosen ? QString() : tr("Select a spool in the list first.");
    m_link->setToolTip(!reason.isEmpty() ? reason : choose);
    m_unlink->setToolTip(reason);
    m_find->setToolTip(!reason.isEmpty() ? reason : tr("Shows the spool the tag is linked to."));
    // These need no reader
    m_write->setVisible(!writeKinds().isEmpty());
    m_write->setEnabled(chosen);
    m_write->setToolTip(choose);
    const bool archived = chosen && m_spoolList.at(selectedRow()).archived;
    m_weigh->setEnabled(chosen && !m_netBusy);
    m_weigh->setToolTip(choose);
    m_relocate->setEnabled(chosen && !m_netBusy);
    m_retire->setEnabled(chosen && !archived && !m_netBusy);
    m_retire->setToolTip(archived ? tr("The spool is in the archive already.") : choose);
    m_unlink->setEnabled(free);
    m_find->setEnabled(free);
    const bool possible = SpoolmanTransfer::isSupported(m_connection->readerInfo());
    const bool any = !m_serverUrl->text().trimmed().isEmpty();
    m_new->setEnabled(free && any);
    m_new->setToolTip(!reason.isEmpty() ? reason
                      : any             ? tr("Creates the spool of the tag on the reader in Spoolman.")
                                        : SpoolmanTransfer::addressProblem({}));
    m_send->setEnabled(free && possible && any);
    m_send->setToolTip(!reason.isEmpty() ? reason
                       : !possible       ? SpoolmanTransfer::notSupportedMessage()
                       : any             ? QString()
                                         : SpoolmanTransfer::addressProblem({}));
}

void SpoolmanTab::sendToDevice()
{
    if (!beginNet())
        return;
    m_transfer->start([this](const SpoolmanTransfer::Result &r) {
        setNetBusy(false);
        if (r.ok())
            emit logMessage(SpoolmanTransfer::savedText());
        else if (!r.logged && !r.message.isEmpty())
            emit logMessage(r.message);
    });
}

// ---------------------------------------------------------------------------
// Spool list
// ---------------------------------------------------------------------------
void SpoolmanTab::loadSpools(std::function<void()> then)
{
    if (!beginNet()) {
        m_reload = m_spoolman->server() != m_serverUrl->text();
        return;
    }
    QPointer<SpoolmanTab> self(this);
    if (m_checkedServer != m_spoolman->server()) {
        // Tells the version once per server
        m_spoolman->check([self, then, server = m_spoolman->server()](const SpoolmanLink::Result &r) {
            if (!self)
                return;
            self->setNetBusy(false);
            if (!r.ok())
                return;
            self->m_checkedServer = server;
            self->loadSpools(then);
        });
        return;
    }
    m_spoolman->spools(m_showArchived->isChecked(), [self, then](const SpoolmanLink::Result &r) {
        if (!self)
            return;
        self->setNetBusy(false);
        if (!r.ok() || self->m_spoolman->server() != self->m_serverUrl->text())
            return;
        self->m_listServer = self->m_spoolman->server();
        self->showSpools(r.spools);
        if (then)
            then();
    });
}

void SpoolmanTab::showSpools(const QList<SpoolmanSpool> &spools)
{
    const int chosen = selectedRow() >= 0 ? m_spoolList.at(selectedRow()).id : 0;
    const spoolman::Order order = spoolman::orderOf(corebridge::toStd(m_order->currentData().toString()));
    std::vector<spoolman::Spool> sorted = coresOf(spools);
    spoolman::sortSpools(&sorted, order);
    m_spoolList = SpoolmanClient::fromCore(sorted);
    m_spools->clearSelection();
    m_spools->clearContents();
    m_spools->setRowCount(int(m_spoolList.size()));
    const QLocale locale;
    const QColor archivedColor = palette().color(QPalette::Disabled, QPalette::Text);
    for (int row = 0; row < int(m_spoolList.size()); ++row) {
        const SpoolmanSpool &s = m_spoolList.at(row);
        QStringList name{s.vendor, s.filament};
        name.removeAll(QString());
        const QString remaining = s.remainingWeight
            ? tr("%1 g").arg(locale.toString(*s.remainingWeight, 'f', 0))
            : QString();
        const QStringList cells{QString::number(s.id), name.join(" - "_L1), s.material,
                                s.colorHex, remaining, s.tags.join(", "_L1)};
        for (int col = 0; col < int(cells.size()); ++col) {
            auto *item = new QTableWidgetItem(cells.at(col));
            if (s.archived) {
                item->setForeground(archivedColor);
                item->setToolTip(tr("Archived"));
            }
            m_spools->setItem(row, col, item);
        }
        QStringList product{s.vendor, s.material};
        product.removeAll(QString());
        const QDateTime used = order == spoolman::Order::LastUsed
            ? QDateTime::fromString(corebridge::fromStd(s.core.lastUsed), Qt::ISODate).toLocalTime()
            : QDateTime();
        //: %1 = date
        const QString usedText = used.isValid() ? tr("used %1").arg(ui::dateText(used.date())) : QString();
        QStringList detail{product.join(u' '), corebridge::fromStd(s.core.location), usedText,
                           s.archived ? tr("archived") : QString()};
        detail.removeAll(QString());
        m_spools->item(row, Filament)->setData(NameRole, s.filament);
        m_spools->item(row, Filament)->setData(DetailRole, detail.join(", "_L1));
        if (!s.tags.isEmpty())
            m_spools->item(row, Tags)->setToolTip(s.tags.join(u'\n'));
        if (s.remainingWeight && s.fullWeight > 0)
            m_spools->item(row, Remaining)->setData(PartRole, *s.remainingWeight / s.fullWeight);
        const QList<QColor> colors = colorsOf(s);
        m_spools->item(row, Color)->setData(ColorsRole, QVariant::fromValue(colors));
        if (!colors.isEmpty())
            m_spools->item(row, Color)->setData(Qt::DecorationRole, colors.first());
    }
    m_keptSpool = chosen;
    filterSpools();
    selectSpool(chosen);
    showSpool();
    updateButtons();
}

// Rows with every typed word
void SpoolmanTab::filterSpools()
{
    const std::vector<int> fitting =
        spoolman::searchSpools(coresOf(m_spoolList), corebridge::toStd(m_search->text()), m_withoutTag->isChecked());
    bool any = false;
    for (int row = 0; row < int(m_spoolList.size()); ++row) {
        const bool found = std::binary_search(fitting.begin(), fitting.end(), row) || m_spoolList.at(row).id == m_keptSpool;
        any = any || found;
        m_spools->setRowHidden(row, !found);
        // What is not in view is not linked
        if (!found && row == selectedRow())
            m_spools->clearSelection();
    }
    m_nothing->setText(corebridge::toQString(
        spoolman::nothingText(size_t(m_spoolList.size()), m_withoutTag->isChecked(),
                              !m_search->text().trimmed().isEmpty())));
    m_nothing->setVisible(!any && !m_listServer.isEmpty());
}

void SpoolmanTab::showSpool()
{
    const int row = selectedRow();
    if (row < 0) {
        m_card->showSpool({}, {}, {}, {});
        m_card->showFacts({});
        return;
    }
    const SpoolmanSpool &s = m_spoolList.at(row);
    m_card->showSpool(s.vendor, s.material, s.filament, colorsOf(s));
    const QLocale locale;
    const QString remaining = s.remainingWeight && s.fullWeight > 0
        //: grams
        ? tr("%1 of %2 g").arg(locale.toString(*s.remainingWeight, 'f', 0), locale.toString(s.fullWeight, 'f', 0))
        : m_spools->item(row, Remaining)->text();
    m_card->showFacts({{tr("Remaining"), remaining},
                       {tr("Tag"), s.tags.isEmpty() ? tr("none") : tr("linked")},
                       {tr("Location"), s.core.location.empty() ? tr("none", "location")
                                                                : corebridge::fromStd(s.core.location)}});
    showMark();
}

int SpoolmanTab::selectedRow() const
{
    const QModelIndexList rows = m_spools->selectionModel()->selectedRows();
    if (rows.isEmpty() || rows.first().row() >= m_spoolList.size())
        return -1;
    return rows.first().row();
}

bool SpoolmanTab::selectSpool(int id)
{
    for (int row = 0; row < int(m_spoolList.size()); ++row) {
        if (m_spoolList.at(row).id == id) {
            if (m_spools->isRowHidden(row)) {
                m_keptSpool = id;
                filterSpools();
            }
            m_spools->selectRow(row);
            m_spools->scrollToItem(m_spools->item(row, 0));
            return true;
        }
    }
    return false;
}

// Kept here: a new list shows it again
void SpoolmanTab::setMark(int spoolId, ui::Outcome outcome)
{
    m_markSpool = spoolId;
    m_mark = outcome;
    showMark();
}

void SpoolmanTab::showMark()
{
    const int row = selectedRow();
    m_card->beginAction();
    if (row >= 0 && m_spoolList.at(row).id == m_markSpool)
        m_card->setOutcome(m_mark);
}

void SpoolmanTab::end(bool ok, const QString &code, int spoolId)
{
    const ui::Outcome outcome = ui::outcomeOf(ok, code);
    // No list yet: the answer's server counts
    const QString &server = m_listServer.isEmpty() ? m_spoolman->server() : m_listServer;
    setMark(server == m_serverUrl->text() ? spoolId : 0, outcome); // else of another server
    if (outcome != ui::Outcome::None)
        emit finished(ok);
}

// ---------------------------------------------------------------------------
// The chosen spool
// ---------------------------------------------------------------------------
void SpoolmanTab::offerWriting()
{
    const SpoolmanSpool spool = m_spoolList.at(selectedRow());
    const QList<Kind> kinds = writeKinds();
    if (kinds.size() == 1) {
        emit writeWanted(kinds.first(), spool);
        return;
    }
    auto *menu = new QMenu(this);
    menu->setObjectName(u"spoolWriteMenu"_s);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    for (const Kind kind : kinds)
        menu->addAction(ui::icon(ui::Icon::Tag), QString::fromUtf8(osc::database::title(kind)), this,
                        [this, kind, spool] { emit writeWanted(kind, spool); });
    menu->setMinimumWidth(m_write->width());
    // Above the button, its card ends below
    menu->popup(m_write->mapToGlobal(QPoint(0, -menu->sizeHint().height() - 4)));
}

void SpoolmanTab::weighSpool()
{
    const SpoolmanSpool spool = m_spoolList.at(selectedRow());
    setMark(spool.id, ui::Outcome::None);
    auto *dialog = new WeighDialog(spool, this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(dialog, &QDialog::accepted, this, [this, dialog, spool] {
        if (!beginNetOrTell())
            return;
        QPointer<SpoolmanTab> self(this);
        m_spoolman->weigh(spool, dialog->scale(), dialog->emptySpool(),
                          [self, id = spool.id](const SpoolmanLink::Result &r) {
            if (self)
                self->changed(r, id);
        });
    });
    dialog->open();
}

void SpoolmanTab::retireSpool()
{
    const SpoolmanSpool spool = m_spoolList.at(selectedRow());
    setMark(spool.id, ui::Outcome::None);
    if (!beginNet())
        return;
    QPointer<SpoolmanTab> self(this);
    m_spoolman->retire(spool, [self, id = spool.id](const SpoolmanLink::Result &r) {
        if (self)
            self->changed(r, id);
    });
}

void SpoolmanTab::changeLocation()
{
    const SpoolmanSpool spool = m_spoolList.at(selectedRow());
    setMark(spool.id, ui::Outcome::None);
    if (!beginNet())
        return;
    QPointer<SpoolmanTab> self(this);
    m_spoolman->locations([self, spool](const SpoolmanLink::Result &places) {
        if (!self)
            return;
        self->setNetBusy(false);
        if (!places.ok()) {
            self->end(false, places.code, spool.id);
            return;
        }
        if (self->m_spoolman->server() != self->m_serverUrl->text())
            return;
        // Another spool is shown by now
        if (const int row = self->selectedRow(); row < 0 || self->m_spoolList.at(row).id != spool.id)
            return;
        const std::vector<std::string> known =
            spoolman::knownLocations(corebridge::toStrings(places.locations), coresOf(self->m_spoolList));
        auto *dialog = new LocationDialog(spool, corebridge::toQStringList(known), self);
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        connect(dialog, &QDialog::accepted, self, [self, dialog, id = spool.id] {
            if (!self->beginNetOrTell())
                return;
            self->m_spoolman->relocate(id, dialog->location(), [self, id](const SpoolmanLink::Result &r) {
                if (self)
                    self->changed(r, id);
            });
        });
        dialog->open();
    });
}

// A change in Spoolman ended
void SpoolmanTab::changed(const SpoolmanLink::Result &result, int spoolId)
{
    setNetBusy(false);
    end(result.ok(), result.code, spoolId);
    if (result.sent)
        loadSpools();
}

// ---------------------------------------------------------------------------
// Tags
// ---------------------------------------------------------------------------
bool SpoolmanTab::readyToRead()
{
    QString problem = m_connection->blockedMessage();
    if (problem.isEmpty() && SpoolmanClient::serverUrl(m_serverUrl->text(), &problem).isValid())
        return true;
    emit logMessage(problem);
    return false;
}

void SpoolmanTab::readUid(TagAction action)
{
    const int row = action == TagAction::Find ? -1 : selectedRow();
    m_tagSpool = row < 0 ? 0 : m_spoolList.at(row).id;
    setMark(m_tagSpool, ui::Outcome::None);
    if (!readyToRead())
        return;
    const QJsonObject cmd{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_SELECT)}};
    m_tagAction = action;
    if (m_uidReader->start(tr("Read tag UID"), cmd))
        emit logMessage(tr("Place the tag on the reader ..."));
}

void SpoolmanTab::onUidRead(const QJsonObject &response)
{
    // ReaderConnection told why
    if (response.value(proto::str(SP_KEY_STATUS)).toString() != proto::str(SP_ST_OK))
        return end(false, {}, m_tagSpool);
    const QString uid =
        SpoolmanClient::normalizeUid(response.value(proto::str(SP_KEY_UID)).toString());
    if (uid.isEmpty()) {
        emit logMessage(tagid::unexpectedUidText());
        return end(false, {}, m_tagSpool);
    }
    emit logMessage(QCoreApplication::translate("Cli", "Tag UID read: %1").arg(uid));
    // The server changed: another spool has its number
    if (m_tagAction == TagAction::Link && !m_tagSpool)
        return end(false, {}, 0);
    // A reload may start while the reader reads
    if (!beginNetOrTell())
        return end(false, {}, m_tagSpool);
    switch (m_tagAction) {
    case TagAction::Link:
        return linkTag(uid, false);
    case TagAction::Unlink:
        return unlinkTag(uid);
    case TagAction::Find:
        return findSpool(uid);
    }
}

void SpoolmanTab::linkWritten(int spoolId, const QString &uid)
{
    m_tagSpool = spoolId;
    setMark(spoolId, ui::Outcome::None);
    if (beginNet())
        linkTag(SpoolmanClient::normalizeUid(uid), true);
    else
        m_writtenUid = uid;
}

void SpoolmanTab::linkTag(const QString &uid, bool written)
{
    const int spoolId = m_tagSpool;
    QString name;
    for (const SpoolmanSpool &s : std::as_const(m_spoolList)) {
        if (s.id == spoolId)
            name = s.productName();
    }
    QPointer<SpoolmanTab> self(this);
    m_spoolman->link(spoolId, uid, [self, spoolId, written](const SpoolmanLink::Result &r) {
        if (!self)
            return;
        self->setNetBusy(false);
        if (written && !r.ok()) { // also when declined
            if (r.code != "timeout"_L1) // else it may be
                emit self->logMessage(tr("The tag is written, but not linked to spool %1.").arg(spoolId));
            self->selectSpool(spoolId);
            self->end(false, {}, spoolId);
        } else {
            self->end(r.ok(), r.code, spoolId);
        }
        // A new server's list comes by itself
        if ((!r.ok() && !r.sent) || self->m_listServer != self->m_serverUrl->text())
            return;
        self->loadSpools([self, spoolId, written] {
            // Another one chosen meanwhile stays
            if (self && (written || self->selectedRow() < 0))
                self->selectSpool(spoolId);
        });
    }, name);
}

// Only this tag, from the spool holding it
void SpoolmanTab::unlinkTag(const QString &uid)
{
    QPointer<SpoolmanTab> self(this);
    m_spoolman->find(uid, [self, uid, chosen = m_tagSpool](const SpoolmanLink::Result &found) {
        if (!self)
            return;
        if (!found.ok() || found.spools.isEmpty()) {
            self->setNetBusy(false);
            if (!found.filaments.isEmpty())
                emit self->logMessage(tr("Only links to spools can be removed here; this link stays."));
            self->end(false, found.code, chosen);
            return;
        }
        SpoolmanSpool spool = found.spools.first();
        spool.tags = QStringList{uid};
        self->unlinkSpool(spool);
    });
}

void SpoolmanTab::unlinkSpool(const SpoolmanSpool &spool)
{
    QPointer<SpoolmanTab> self(this);
    m_spoolman->unlink(spool, [self, id = spool.id](const SpoolmanLink::Result &r) {
        if (self)
            self->changed(r, id);
    });
}

// For lost or broken tags: needs no reader
void SpoolmanTab::showSpoolMenu(const QPoint &pos)
{
    const int row = m_spools->indexAt(pos).row();
    if (row < 0 || row >= m_spoolList.size())
        return;
    const SpoolmanSpool spool = m_spoolList.at(row);
    auto *menu = new QMenu(this);
    menu->setObjectName(u"spoolMenu"_s);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    menu->setToolTipsVisible(true);
    QAction *unlink = menu->addAction(tr("Unlink the tags of this spool..."), this, [this, spool] {
        setMark(spool.id, ui::Outcome::None);
        if (beginNet())
            unlinkSpool(spool);
    });
    unlink->setEnabled(!m_netBusy && !spool.tags.isEmpty());
    if (spool.tags.isEmpty())
        unlink->setToolTip(tr("No tag is linked to this spool."));
    menu->popup(m_spools->viewport()->mapToGlobal(pos));
}

void SpoolmanTab::findSpool(const QString &uid)
{
    QPointer<SpoolmanTab> self(this);
    m_spoolman->find(uid, [self](const SpoolmanLink::Result &r) {
        if (!self)
            return;
        self->setNetBusy(false);
        self->end(r.ok() && !r.spools.isEmpty(), r.code, 0);
        if (!r.ok() || r.spools.isEmpty())
            return;
        self->showFound(r.spools.first());
    });
}

void SpoolmanTab::showFound(const SpoolmanSpool &spool)
{
    if (selectSpool(spool.id))
        return;
    if (spool.archived) {
        const QSignalBlocker once(m_showArchived); // loaded below
        m_showArchived->setChecked(true);
    }
    loadSpools([self = QPointer<SpoolmanTab>(this), id = spool.id] {
        if (self)
            self->selectSpool(id);
    });
}

// ---------------------------------------------------------------------------
// A new spool from its tag
// ---------------------------------------------------------------------------
void SpoolmanTab::newSpool()
{
    setMark(0, ui::Outcome::None);
    if (!readyToRead())
        return;
    QString error;
    emit logMessage(m_tagReader->start(&error) ? tr("Place the tag on the reader ...") : error);
}

void SpoolmanTab::onTagRead(bool ok, const QString &error)
{
    if (!ok) {
        if (!error.isEmpty())
            emit logMessage(error);
        return end(false, {}, 0);
    }
    const taganalysis::Report &tag = m_tagReader->report();
    emit logMessage(QCoreApplication::translate("Cli", "Tag UID read: %1").arg(tag.identity.uid));
    if (!beginNetOrTell())
        return end(false, {}, 0);
    QPointer<SpoolmanTab> self(this);
    m_spoolman->offer(tag, [self](const SpoolmanLink::Result &r) {
        if (!self)
            return;
        self->setNetBusy(false);
        if (!r.ok())
            return self->end(false, r.code, 0);
        // Its numbers belong to the former server
        if (self->m_spoolman->server() != self->m_serverUrl->text())
            return;
        if (r.spools.isEmpty() && r.filaments.isEmpty())
            return self->openNewSpool(r.offer);
        self->end(false, {}, 0); // it has an owner
        if (!r.spools.isEmpty())
            self->showFound(r.spools.first());
    });
}

void SpoolmanTab::openNewSpool(const spoolman::Offer &offer)
{
    auto *dialog = new NewSpoolDialog(offer, this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    const auto sameServer = [this, server = m_serverUrl->text()] { return server == m_serverUrl->text(); };
    connect(dialog, &NewSpoolDialog::createWanted, this, [this, dialog, sameServer] {
        if (sameServer())
            createSpool(dialog);
        else
            dialog->reject();
    });
    connect(dialog, &QDialog::finished, this, [this, dialog, sameServer] {
        if (!dialog->isChanged() || !sameServer())
            return;
        const auto chosen = [this] { return selectedRow() < 0 ? 0 : m_spoolList.at(selectedRow()).id; };
        loadSpools([self = QPointer<SpoolmanTab>(this), chosen, before = chosen(), id = dialog->spoolId()] {
            // Another one chosen meanwhile stays
            if (self && (chosen() == before || chosen() == 0))
                self->selectSpool(id);
        });
    });
    dialog->open();
}

void SpoolmanTab::createSpool(NewSpoolDialog *dialog)
{
    if (!beginNetOrTell())
        return;
    dialog->begin();
    QPointer<SpoolmanTab> self(this);
    const int linked = dialog->choice().spool.id; // 0: a new one
    m_spoolman->create(dialog->offer(), dialog->choice(), dialog->weight(),
                       [self, dialog = QPointer<NewSpoolDialog>(dialog), linked](const SpoolmanLink::Result &r) {
        if (!self)
            return;
        const int id = r.spoolId > 0 ? r.spoolId : linked;
        self->setNetBusy(false);
        self->end(r.ok(), r.code, id);
        if (dialog)
            dialog->end(r, id);
    });
}

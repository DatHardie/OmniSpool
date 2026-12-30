#include "spoolmantab.h"

#include "core/protocol.h"
#include "core/readerconnection.h"
#include "core/spoolmantransfer.h"
#include "core/tagidentity.h"
#include "core/usedtags.h"
#include "spoolcard.h"
#include "theme.h"
#include "uihelpers.h"
#include "weighdialog.h"

#include <QCheckBox>
#include <QColor>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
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

namespace {
const auto ActionLink = "spoolman_link"_L1;
const auto ActionUnlink = "spoolman_unlink"_L1;
const auto ActionFind = "spoolman_find"_L1;
const QString UrlKey = SpoolmanLink::urlKey();
const QString UserKey = SpoolmanLink::userKey();
const QString PasswordKey = SpoolmanLink::passwordKey();
const QString PasswordServerKey = SpoolmanLink::passwordServerKey();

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
    m_search->setFixedWidth(220);
    m_showArchived = new ui::Switch(tr("Archived spools"), this);
    m_showArchived->setObjectName(u"spoolmanShowArchived"_s);
    m_refresh = ui::iconButton(ui::Icon::Update, tr("Refresh"), this);
    m_refresh->setObjectName(u"spoolmanRefresh"_s);
    page.head->addWidget(m_search);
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
    m_spools = new SpoolTable(this);
    left->addWidget(m_spools, 1);
    columns->addLayout(left, 1);

    m_card = new SpoolCard(this);
    m_write = new QPushButton(ui::icon(ui::Icon::Write), tr("Write tag"), m_card);
    m_write->setObjectName(u"spoolmanWrite"_s);
    m_link = new QPushButton(ui::icon(ui::Icon::Link), tr("Link tag"), m_card);
    m_link->setObjectName(u"spoolmanLink"_s);
    m_unlink = new QPushButton(tr("Unlink tag"), m_card);
    m_unlink->setObjectName(u"spoolmanUnlink"_s);
    m_find = new QPushButton(ui::icon(ui::Icon::Search), tr("Find by tag"), m_card);
    m_find->setObjectName(u"spoolmanFind"_s);
    m_weigh = new QPushButton(ui::icon(ui::Icon::Scale), tr("Weigh..."), m_card);
    m_weigh->setObjectName(u"spoolmanWeigh"_s);
    m_retire = new QPushButton(ui::icon(ui::Icon::Archive), tr("Spool empty..."), m_card);
    m_retire->setObjectName(u"spoolmanEmpty"_s);
    m_card->addButton(m_write, true);
    m_card->addButton(m_link);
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
    connect(m_search, &QLineEdit::textChanged, this, &SpoolmanTab::filterSpools);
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
    connect(m_link, &QPushButton::clicked, this, [this] {
        m_linkSpool = m_spoolList.at(selectedRow()).id;
        readUid(ActionLink);
    });
    connect(m_write, &QPushButton::clicked, this, &SpoolmanTab::offerWriting);
    connect(m_weigh, &QPushButton::clicked, this, &SpoolmanTab::weighSpool);
    connect(m_retire, &QPushButton::clicked, this, &SpoolmanTab::retireSpool);
    connect(m_unlink, &QPushButton::clicked, this, [this] { readUid(ActionUnlink); });
    connect(m_find, &QPushButton::clicked, this, [this] { readUid(ActionFind); });
    connect(m_spoolman, &SpoolmanLink::logMessage, this, &SpoolmanTab::logMessage);
    connect(m_connection, &ReaderConnection::busyChanged, this, &SpoolmanTab::updateButtons);
    connect(m_connection, &ReaderConnection::connectionChanged, this, &SpoolmanTab::updateButtons);
    connect(m_connection, &ReaderConnection::readerReady, this, &SpoolmanTab::updateButtons);
    connect(m_connection->processes(), &ProcessTracker::changed, this, &SpoolmanTab::updateButtons);
    updateButtons();
    showSpool();
    connect(m_connection, &ReaderConnection::actionFinished, this,
            &SpoolmanTab::onActionFinished);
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
        QMetaObject::invokeMethod(this, [this] { linkWritten(m_linkSpool, std::exchange(m_writtenUid, {})); },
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
    m_retire->setEnabled(chosen && !archived && !m_netBusy);
    m_retire->setToolTip(archived ? tr("The spool is in the archive already.") : choose);
    m_unlink->setEnabled(free);
    m_find->setEnabled(free);
    const bool possible = SpoolmanTransfer::isSupported(m_connection->readerInfo());
    const bool any = !m_serverUrl->text().trimmed().isEmpty();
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
    m_spoolList = spools;
    m_spools->clearSelection();
    m_spools->clearContents();
    m_spools->setRowCount(int(spools.size()));
    const QLocale locale;
    const QColor archivedColor = palette().color(QPalette::Disabled, QPalette::Text);
    for (int row = 0; row < int(spools.size()); ++row) {
        const SpoolmanSpool &s = spools.at(row);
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
        QStringList detail{s.vendor, s.material};
        detail.removeAll(QString());
        m_spools->item(row, Filament)->setData(NameRole, s.filament);
        m_spools->item(row, Filament)->setData(DetailRole, detail.join(u' ') + (s.archived ? u", "_s + tr("archived") : QString()));
        if (!s.tags.isEmpty())
            m_spools->item(row, Tags)->setToolTip(s.tags.join(u'\n'));
        if (s.remainingWeight && s.fullWeight > 0)
            m_spools->item(row, Remaining)->setData(PartRole, *s.remainingWeight / s.fullWeight);
        const QList<QColor> colors = colorsOf(s);
        m_spools->item(row, Color)->setData(ColorsRole, QVariant::fromValue(colors));
        if (!colors.isEmpty())
            m_spools->item(row, Color)->setData(Qt::DecorationRole, colors.first());
    }
    filterSpools();
    selectSpool(chosen);
    showSpool();
    updateButtons();
}

// Rows with every typed word
void SpoolmanTab::filterSpools()
{
    const QStringList words = m_search->text().split(u' ', Qt::SkipEmptyParts);
    for (int row = 0; row < int(m_spoolList.size()); ++row) {
        const SpoolmanSpool &s = m_spoolList.at(row);
        const QString text = QStringList{QString::number(s.id), s.vendor, s.filament, s.material}.join(u' ');
        const bool found = std::all_of(words.cbegin(), words.cend(), [&text](const QString &word) {
            return text.contains(word, Qt::CaseInsensitive);
        });
        m_spools->setRowHidden(row, !found);
        // What is not in view is not linked
        if (!found && row == selectedRow())
            m_spools->clearSelection();
    }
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
                       {tr("Tag"), s.tags.isEmpty() ? tr("none") : tr("linked")}});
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
            if (m_spools->isRowHidden(row))
                m_search->clear();
            m_spools->selectRow(row);
            m_spools->scrollToItem(m_spools->item(row, 0));
            return true;
        }
    }
    return false;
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
    auto *dialog = new WeighDialog(spool, this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(dialog, &QDialog::accepted, this, [this, dialog, spool] {
        if (!beginNet()) {
            emit logMessage(tr("Another Spoolman request is still running; try again afterwards."));
            return;
        }
        QPointer<SpoolmanTab> self(this);
        m_spoolman->weigh(spool, dialog->scale(), dialog->emptySpool(), [self](const SpoolmanLink::Result &r) {
            if (self)
                self->changed(r);
        });
    });
    dialog->open();
}

void SpoolmanTab::retireSpool()
{
    const SpoolmanSpool spool = m_spoolList.at(selectedRow());
    if (!beginNet())
        return;
    QPointer<SpoolmanTab> self(this);
    m_spoolman->retire(spool, [self](const SpoolmanLink::Result &r) {
        if (self)
            self->changed(r);
    });
}

// A change in Spoolman ended
void SpoolmanTab::changed(const SpoolmanLink::Result &result)
{
    setNetBusy(false);
    emit finished(result.ok());
    if (result.sent)
        loadSpools();
}

// ---------------------------------------------------------------------------
// Tags
// ---------------------------------------------------------------------------
void SpoolmanTab::readUid(const QString &actionId)
{
    if (const QString reason = m_connection->blockedMessage(); !reason.isEmpty()) {
        emit logMessage(reason);
        return;
    }
    QString error;
    if (!SpoolmanClient::serverUrl(m_serverUrl->text(), &error).isValid()) {
        emit logMessage(error);
        return;
    }
    const QJsonObject cmd{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_SELECT)}};
    if (m_connection->startAction(actionId, tr("Read tag UID"), cmd))
        emit logMessage(tr("Place the tag on the reader ..."));
}

void SpoolmanTab::onActionFinished(const QString &actionId, const QJsonObject &response)
{
    if (actionId != ActionLink && actionId != ActionUnlink && actionId != ActionFind)
        return;
    // Error replies are logged by ReaderConnection
    if (response.value(proto::str(SP_KEY_STATUS)).toString() != proto::str(SP_ST_OK))
        return;
    const QString uid =
        SpoolmanClient::normalizeUid(response.value(proto::str(SP_KEY_UID)).toString());
    if (uid.isEmpty()) {
        emit logMessage(tagid::unexpectedUidText());
        return;
    }
    emit logMessage(QCoreApplication::translate("Cli", "Tag UID read: %1").arg(uid));
    // A reload may start while the reader reads
    if (!beginNet()) {
        emit logMessage(tr("Another Spoolman request is still running; try again afterwards."));
        return;
    }
    if (actionId == ActionLink)
        linkTag(uid);
    else if (actionId == ActionUnlink)
        unlinkTag(uid);
    else
        findSpool(uid);
}

void SpoolmanTab::linkWritten(int spoolId, const QString &uid)
{
    m_linkSpool = spoolId;
    if (beginNet())
        linkTag(SpoolmanClient::normalizeUid(uid));
    else
        m_writtenUid = uid;
}

void SpoolmanTab::linkTag(const QString &uid)
{
    const int spoolId = m_linkSpool;
    QString name;
    for (const SpoolmanSpool &s : std::as_const(m_spoolList)) {
        if (s.id == spoolId)
            name = s.productName();
    }
    QPointer<SpoolmanTab> self(this);
    m_spoolman->link(spoolId, uid, [self, spoolId](const SpoolmanLink::Result &r) {
        if (!self)
            return;
        self->setNetBusy(false);
        emit self->finished(r.ok());
        if (!r.ok() && !r.moveTried)
            return;
        self->loadSpools([self, spoolId] {
            if (self)
                self->selectSpool(spoolId);
        });
    }, name);
}

// Only this tag, from the spool holding it
void SpoolmanTab::unlinkTag(const QString &uid)
{
    QPointer<SpoolmanTab> self(this);
    m_spoolman->find(uid, [self, uid](const SpoolmanLink::Result &found) {
        if (!self)
            return;
        if (!found.ok() || found.spools.isEmpty()) {
            self->setNetBusy(false);
            if (!found.filaments.isEmpty())
                emit self->logMessage(tr("Only links to spools can be removed here; this link stays."));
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
    m_spoolman->unlink(spool, [self](const SpoolmanLink::Result &r) {
        if (self)
            self->changed(r);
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
        emit self->finished(r.ok() && !r.spools.isEmpty());
        if (!r.ok() || r.spools.isEmpty())
            return;
        const SpoolmanSpool spool = r.spools.first();
        if (self->selectSpool(spool.id))
            return;
        if (spool.archived) {
            const QSignalBlocker once(self->m_showArchived); // loaded below
            self->m_showArchived->setChecked(true);
        }
        self->loadSpools([self, id = spool.id] {
            if (self)
                self->selectSpool(id);
        });
    });
}

#include "spoolmantab.h"

#include "core/protocol.h"
#include "core/readerconnection.h"
#include "core/spoolmantransfer.h"
#include "core/tagidentity.h"
#include "uihelpers.h"

#include <QCheckBox>
#include <QColor>
#include <QCoreApplication>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMenu>
#include <QPointer>
#include <QPushButton>
#include <QSettings>
#include <QShowEvent>
#include <QTableWidget>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace {
const auto ActionLink = "spoolman_link"_L1;
const auto ActionUnlink = "spoolman_unlink"_L1;
const auto ActionFind = "spoolman_find"_L1;
const QString UrlKey = SpoolmanLink::urlKey();
const QString UserKey = SpoolmanLink::userKey();
const QString PasswordKey = SpoolmanLink::passwordKey();
const QString PasswordServerKey = SpoolmanLink::passwordServerKey();
}

SpoolmanTab::SpoolmanTab(ReaderConnection *connection, QWidget *parent)
    : QWidget(parent)
    , m_connection(connection)
    , m_spoolman(new SpoolmanLink(&m_asker, this))
    , m_transfer(new SpoolmanTransfer(connection, m_spoolman, &m_asker, this))
    , m_secrets(SecretBackend::createSystemBackend())
{
    m_spoolman->setCredentials(
        [this](std::function<void()> next) { withCredentials(std::move(next)); });
    auto *root = new QVBoxLayout(this);

    auto *intro = new QLabel(tr("Links a tag to a spool in Spoolman. Nothing is written onto the tag, so any "
                                "tag works."),
                             this);
    intro->setWordWrap(true);
    root->addWidget(intro);

    QSettings settings;
    auto *form = new QFormLayout;
    m_serverUrl = new QLineEdit(settings.value(UrlKey).toString(), this);
    m_serverUrl->setObjectName(u"spoolmanUrl"_s);
    m_serverUrl->setPlaceholderText(tr("e.g. http://spoolman.local:7912"));
    form->addRow(tr("Spoolman server:"), m_serverUrl);

    m_user = new QLineEdit(settings.value(UserKey).toString(), this);
    m_user->setObjectName(u"spoolmanUser"_s);
    m_user->setPlaceholderText(tr("only if the server asks for a login"));
    m_user->setToolTip(tr("Clearing the user name also deletes the saved password."));
    m_password = new QLineEdit(this);
    m_password->setObjectName(u"spoolmanPassword"_s);
    m_password->setEchoMode(QLineEdit::Password);
    m_password->setToolTip(m_secrets->isPersistent()
                               ? tr("Saved in the system keychain and never shown.")
                               : tr("Kept only until OmniSpool closes (no system keychain)."));
    auto *loginRow = new QHBoxLayout;
    loginRow->addWidget(m_user, 1);
    loginRow->addWidget(new QLabel(tr("Password:"), this));
    loginRow->addWidget(m_password, 1);
    form->addRow(tr("User name:"), loginRow);
    root->addLayout(form);

    auto *listRow = new QHBoxLayout;
    m_showArchived = new QCheckBox(tr("Show archived spools"), this);
    m_showArchived->setObjectName(u"spoolmanShowArchived"_s);
    m_send = new QPushButton(tr("Send server to the display device..."), this);
    m_send->setObjectName(u"spoolmanSend"_s);
    m_refresh = new QPushButton(tr("Refresh"), this);
    m_refresh->setObjectName(u"spoolmanRefresh"_s);
    listRow->addWidget(m_showArchived);
    listRow->addStretch(1);
    listRow->addWidget(m_send);
    listRow->addWidget(m_refresh);
    root->addLayout(listRow);

    m_spools = new QTableWidget(0, 6, this);
    m_spools->setObjectName(u"spoolTable"_s);
    m_spools->setHorizontalHeaderLabels({tr("ID"), tr("Filament"), tr("Material"),
                                         tr("Color"), tr("Remaining"), tr("Tags")});
    m_spools->horizontalHeader()->setStretchLastSection(true);
    m_spools->verticalHeader()->setVisible(false);
    m_spools->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_spools->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_spools->setSelectionMode(QAbstractItemView::SingleSelection);
    m_spools->setContextMenuPolicy(Qt::CustomContextMenu);
    root->addWidget(m_spools, 1);

    auto *buttons = new QHBoxLayout;
    m_link = new QPushButton(tr("Link the tag on the reader"), this);
    m_link->setObjectName(u"spoolmanLink"_s);
    m_unlink = new QPushButton(tr("Unlink the tag on the reader"), this);
    m_unlink->setObjectName(u"spoolmanUnlink"_s);
    m_find = new QPushButton(tr("Find the spool of the tag"), this);
    m_find->setObjectName(u"spoolmanFind"_s);
    for (QPushButton *b : {m_link, m_unlink, m_find})
        buttons->addWidget(b);
    buttons->addStretch(1);
    root->addLayout(buttons);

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
    connect(m_unlink, &QPushButton::clicked, this, [this] { readUid(ActionUnlink); });
    connect(m_find, &QPushButton::clicked, this, [this] { readUid(ActionFind); });
    connect(m_spoolman, &SpoolmanLink::logMessage, this, &SpoolmanTab::logMessage);
    connect(m_connection, &ReaderConnection::busyChanged, this, &SpoolmanTab::updateButtons);
    connect(m_connection, &ReaderConnection::connectionChanged, this, &SpoolmanTab::updateButtons);
    connect(m_connection, &ReaderConnection::readerReady, this, &SpoolmanTab::updateButtons);
    connect(m_connection->processes(), &ProcessTracker::changed, this, &SpoolmanTab::updateButtons);
    updateButtons();
    connect(m_connection, &ReaderConnection::actionFinished, this,
            &SpoolmanTab::onActionFinished);
}

void SpoolmanTab::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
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
    m_spoolman->login(m_secrets.get(), {}, tr("Enter the password here if it needs one."), std::move(next));
}

void SpoolmanTab::setNetBusy(bool busy)
{
    m_netBusy = busy;
    updateButtons();
}

void SpoolmanTab::updateButtons()
{
    for (QWidget *w : std::initializer_list<QWidget *>{m_refresh, m_showArchived})
        w->setEnabled(!m_netBusy);
    const bool free = ui::readerFree(m_connection) && !m_netBusy;
    const bool chosen = selectedRow() >= 0;
    const QString reason = m_connection->inUseMessage(true);
    m_link->setEnabled(free && chosen);
    m_link->setToolTip(!reason.isEmpty() || chosen ? reason : tr("Select a spool in the list first."));
    m_unlink->setToolTip(reason);
    m_find->setToolTip(reason);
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
    if (!beginNet())
        return;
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
        if (!r.ok())
            return;
        self->showSpools(r.spools);
        if (then)
            then();
    });
}

void SpoolmanTab::showSpools(const QList<SpoolmanSpool> &spools)
{
    m_spoolList = spools;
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
        const QColor color = QColor::fromString(u'#' + s.firstColor);
        if (color.isValid())
            m_spools->item(row, 3)->setData(Qt::DecorationRole, color);
    }
    m_spools->resizeColumnsToContents();
    updateButtons();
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
            m_spools->selectRow(row);
            m_spools->scrollToItem(m_spools->item(row, 0));
            return true;
        }
    }
    return false;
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

void SpoolmanTab::linkTag(const QString &uid)
{
    const int spoolId = m_linkSpool;
    QPointer<SpoolmanTab> self(this);
    m_spoolman->link(spoolId, uid, [self, spoolId](const SpoolmanLink::Result &r) {
        if (!self)
            return;
        self->setNetBusy(false);
        if (!r.ok() && !r.moveTried)
            return;
        self->loadSpools([self, spoolId] {
            if (self)
                self->selectSpool(spoolId);
        });
    });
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
        if (!self)
            return;
        self->setNetBusy(false);
        if (r.sent)
            self->loadSpools();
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
        if (!r.ok() || r.spools.isEmpty())
            return;
        const SpoolmanSpool spool = r.spools.first();
        if (self->selectSpool(spool.id))
            return;
        if (spool.archived && !self->m_showArchived->isChecked()) {
            emit self->logMessage(tr("Spool %1 is archived. Tick \"Show archived spools\" "
                                     "to see it.")
                                      .arg(spool.id));
            return;
        }
        self->loadSpools([self, id = spool.id] {
            if (self)
                self->selectSpool(id);
        });
    });
}

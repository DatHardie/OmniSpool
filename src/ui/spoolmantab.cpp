#include "spoolmantab.h"

#include "core/protocol.h"
#include "core/readerconnection.h"
#include "uihelpers.h"

#include <QCheckBox>
#include <QColor>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPointer>
#include <QPushButton>
#include <QSettings>
#include <QShowEvent>
#include <QTableWidget>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace {
const auto ActionReadUid = "spoolman_uid"_L1;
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
    , m_secrets(SecretBackend::createSystemBackend())
{
    m_spoolman->setCredentials(
        [this](std::function<void()> next) { withCredentials(std::move(next)); });
    auto *root = new QVBoxLayout(this);

    auto *intro = new QLabel(tr("Spoolman identifies a tag only by its hardware UID and "
                                "links it to a spool on the Spoolman server. Nothing is "
                                "written onto the tag, so any tag the reader can detect "
                                "works, including a tag that also carries OpenSpool data."),
                             this);
    intro->setWordWrap(true);
    root->addWidget(intro);

    QSettings settings;
    // Fixed before the address can change
    if (!settings.contains(PasswordServerKey))
        settings.setValue(PasswordServerKey, SpoolmanLink::passwordServer());
    auto *form = new QFormLayout;
    m_serverUrl = new QLineEdit(settings.value(UrlKey).toString(), this);
    m_serverUrl->setObjectName(u"spoolmanUrl"_s);
    m_serverUrl->setPlaceholderText(tr("e.g. http://spoolman.local:7912"));
    m_test = new QPushButton(tr("Test connection"), this);
    m_test->setObjectName(u"spoolmanTest"_s);
    auto *urlRow = new QHBoxLayout;
    urlRow->addWidget(m_serverUrl, 1);
    urlRow->addWidget(m_test);
    form->addRow(tr("Spoolman server:"), urlRow);

    m_user = new QLineEdit(settings.value(UserKey).toString(), this);
    m_user->setObjectName(u"spoolmanUser"_s);
    m_user->setPlaceholderText(tr("only if the server asks for a login"));
    m_user->setToolTip(tr("HTTP basic authentication, e.g. of a reverse proxy. Clearing the "
                          "user name also deletes the saved password."));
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
    m_refresh = new QPushButton(tr("Refresh"), this);
    m_refresh->setObjectName(u"spoolmanRefresh"_s);
    listRow->addWidget(m_showArchived);
    listRow->addStretch(1);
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
    root->addWidget(m_spools, 1);

    auto *uidRow = new QHBoxLayout;
    m_uidLabel = new QLabel(tr("No tag read yet"), this);
    m_uidLabel->setObjectName(u"spoolmanUid"_s);
    m_uidLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    uidRow->addWidget(new QLabel(tr("Tag UID:"), this));
    uidRow->addWidget(m_uidLabel, 1);
    root->addLayout(uidRow);

    auto *buttons = new QHBoxLayout;
    m_readUid = new QPushButton(tr("Read tag UID"), this);
    m_readUid->setObjectName(u"spoolmanReadUid"_s);
    m_link = new QPushButton(tr("Link tag to selected spool"), this);
    m_link->setObjectName(u"spoolmanLink"_s);
    m_unlink = new QPushButton(tr("Unlink tag"), this);
    m_unlink->setObjectName(u"spoolmanUnlink"_s);
    m_find = new QPushButton(tr("Find spool by tag"), this);
    m_find->setObjectName(u"spoolmanFind"_s);
    for (QPushButton *b : {m_readUid, m_link, m_unlink, m_find})
        buttons->addWidget(b);
    buttons->addStretch(1);
    root->addLayout(buttons);

    connect(m_serverUrl, &QLineEdit::editingFinished, this, &SpoolmanTab::saveUrl);
    connect(m_user, &QLineEdit::editingFinished, this, &SpoolmanTab::onUserEdited);
    connect(m_password, &QLineEdit::editingFinished, this, [this] {
        // Waits in its field for a valid address
        if (!m_password->text().isEmpty() && !SpoolmanLink::origin(m_serverUrl->text()).isEmpty())
            savePassword();
    });
    connect(m_test, &QPushButton::clicked, this, &SpoolmanTab::testConnection);
    connect(m_refresh, &QPushButton::clicked, this, [this] { loadSpools(); });
    connect(m_showArchived, &QCheckBox::toggled, this, [this] { loadSpools(); });
    connect(m_readUid, &QPushButton::clicked, this, [this] { readUid(ActionReadUid); });
    connect(m_link, &QPushButton::clicked, this, &SpoolmanTab::linkTag);
    connect(m_unlink, &QPushButton::clicked, this, &SpoolmanTab::unlinkTag);
    connect(m_find, &QPushButton::clicked, this, [this] { readUid(ActionFind); });
    connect(m_spoolman, &SpoolmanLink::logMessage, this, &SpoolmanTab::logMessage);
    connect(m_connection, &ReaderConnection::busyChanged, this, &SpoolmanTab::updateButtons);
    connect(m_connection, &ReaderConnection::connectionChanged, this, &SpoolmanTab::updateButtons);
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
    m_spoolman->client()->setPassword({});
    m_passwordKnown = true;
    settings.setValue(PasswordServerKey, QString());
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
    m_spoolman->client()->setPassword(password);
    m_passwordKnown = true;
    QSettings().setValue(PasswordServerKey, SpoolmanLink::origin(m_serverUrl->text()));
    QPointer<SpoolmanTab> self(this);
    m_secrets->write(PasswordKey, password.toUtf8(),
                     [self](bool ok, const QByteArray &, const QString &error) {
        if (!self)
            return;
        if (!ok) {
            emit self->logMessage(tr("Saving the Spoolman password failed: %1").arg(error));
        } else if (self->m_secrets->isPersistent()) {
            emit self->logMessage(tr("Spoolman password saved in the system keychain."));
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
    setNetBusy(true);
    return true;
}

void SpoolmanTab::withCredentials(std::function<void()> next)
{
    const QString user = m_user->text().trimmed();
    // Use a typed password without focus change
    if (!m_password->text().isEmpty())
        savePassword();
    // Another server gets neither user name nor password
    const QString server = m_serverUrl->text();
    const bool fits = SpoolmanLink::passwordFits(server);
    m_spoolman->client()->setUser(fits ? user : QString());
    const QString hintFor = fits || user.isEmpty() ? QString() : SpoolmanLink::origin(server);
    if (!hintFor.isEmpty() && hintFor != m_hintedServer)
        emit logMessage(SpoolmanLink::otherServerHint() + u' '
                        + tr("Enter the password here if it needs one."));
    m_hintedServer = hintFor;
    if (user.isEmpty() || !fits || m_passwordKnown) {
        next();
        return;
    }
    QPointer<SpoolmanTab> self(this);
    m_secrets->read(PasswordKey, [self, next](bool ok, const QByteArray &data, const QString &) {
        if (!self)
            return;
        self->m_spoolman->client()->setPassword(ok ? QString::fromUtf8(data) : QString());
        self->m_passwordKnown = true;
        next();
    });
}

void SpoolmanTab::setNetBusy(bool busy)
{
    m_netBusy = busy;
    updateButtons();
}

void SpoolmanTab::updateButtons()
{
    for (QWidget *w : std::initializer_list<QWidget *>{m_test, m_refresh, m_showArchived,
                                                        m_link, m_unlink}) {
        w->setEnabled(!m_netBusy);
    }
    m_readUid->setEnabled(ui::readerFree(m_connection));
    m_find->setEnabled(ui::readerFree(m_connection) && !m_netBusy);
}

void SpoolmanTab::testConnection()
{
    if (!beginNet())
        return;
    QPointer<SpoolmanTab> self(this);
    m_spoolman->check([self](const SpoolmanLink::Result &r) {
        if (!self)
            return;
        self->setNetBusy(false);
        if (r.ok())
            self->loadSpools();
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
        // Spoolman sends RRGGBB or RRGGBBAA, no "#"
        const QColor color = QColor::fromString(u'#' + s.colorHex.left(6));
        if (s.colorHex.size() >= 6 && color.isValid())
            m_spools->item(row, 3)->setData(Qt::DecorationRole, color);
    }
    m_spools->resizeColumnsToContents();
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
    if (!m_connection->isOpen()) {
        emit logMessage(tr("Connect to the reader first."));
        return;
    }
    if (const QString reason = m_connection->notReadyMessage(); !reason.isEmpty()) {
        emit logMessage(reason);
        return;
    }
    const QJsonObject cmd{{proto::str(SP_KEY_CMD), proto::str(SP_CMD_SELECT)}};
    if (m_connection->startAction(actionId, tr("Read tag UID"), cmd))
        emit logMessage(tr("Reading the tag UID ... (place the tag on the reader)"));
}

void SpoolmanTab::onActionFinished(const QString &actionId, const QJsonObject &response)
{
    if (actionId != ActionReadUid && actionId != ActionFind)
        return;
    // Error replies are logged by ReaderConnection
    if (response.value(proto::str(SP_KEY_STATUS)).toString() != proto::str(SP_ST_OK))
        return;
    const QString uid =
        SpoolmanClient::normalizeUid(response.value(proto::str(SP_KEY_UID)).toString());
    if (uid.isEmpty()) {
        emit logMessage(tr("Unexpected answer from the reader (UID)."));
        return;
    }
    m_uid = uid;
    m_uidLabel->setText(uid);
    emit logMessage(tr("Tag UID read: %1").arg(uid));
    if (actionId == ActionFind)
        findSpool(uid);
}

void SpoolmanTab::linkTag()
{
    const int row = selectedRow();
    if (row < 0) {
        emit logMessage(tr("Select a spool in the list first."));
        return;
    }
    if (m_uid.isEmpty()) {
        emit logMessage(tr("Read the tag UID first."));
        return;
    }
    const int spoolId = m_spoolList.at(row).id;
    if (!beginNet())
        return;
    QPointer<SpoolmanTab> self(this);
    m_spoolman->link(spoolId, m_uid, [self, spoolId](const SpoolmanLink::Result &r) {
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

void SpoolmanTab::unlinkTag()
{
    const int row = selectedRow();
    if (row < 0) {
        emit logMessage(tr("Select a spool in the list first."));
        return;
    }
    if (!beginNet())
        return;
    QPointer<SpoolmanTab> self(this);
    m_spoolman->unlink(m_spoolList.at(row), [self](const SpoolmanLink::Result &r) {
        if (!self)
            return;
        self->setNetBusy(false);
        if (r.sent)
            self->loadSpools();
    });
}

void SpoolmanTab::findSpool(const QString &uid)
{
    // A reload may start while the reader reads
    if (!beginNet()) {
        emit logMessage(tr("Another Spoolman request is still running; find the spool again "
                           "afterwards."));
        return;
    }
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

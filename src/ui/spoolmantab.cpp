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
const auto UrlKey = "spoolman/url"_L1;
const auto UserKey = "spoolman/user"_L1;
const auto PasswordKey = "spoolman-password"_L1;
}

SpoolmanTab::SpoolmanTab(ReaderConnection *connection, QWidget *parent)
    : QWidget(parent)
    , m_connection(connection)
    , m_client(new SpoolmanClient(this))
    , m_secrets(SecretBackend::createSystemBackend())
{
    auto *root = new QVBoxLayout(this);

    auto *intro = new QLabel(tr("Spoolman identifies a tag only by its hardware UID and "
                                "links it to a spool on the Spoolman server. Nothing is "
                                "written onto the tag, so any tag the reader can detect "
                                "works, including a tag that also carries OpenSpool data."),
                             this);
    intro->setWordWrap(true);
    root->addWidget(intro);

    const QSettings settings;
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
        if (!m_password->text().isEmpty())
            savePassword();
    });
    connect(m_test, &QPushButton::clicked, this, &SpoolmanTab::testConnection);
    connect(m_refresh, &QPushButton::clicked, this, [this] { loadSpools(); });
    connect(m_showArchived, &QCheckBox::toggled, this, [this] { loadSpools(); });
    connect(m_readUid, &QPushButton::clicked, this, [this] { readUid(ActionReadUid); });
    connect(m_link, &QPushButton::clicked, this, &SpoolmanTab::linkTag);
    connect(m_unlink, &QPushButton::clicked, this, &SpoolmanTab::unlinkTag);
    connect(m_find, &QPushButton::clicked, this, [this] { readUid(ActionFind); });
    connect(m_client, &SpoolmanClient::logMessage, this, &SpoolmanTab::logMessage);
    connect(m_connection, &ReaderConnection::busyChanged, this, &SpoolmanTab::updateButtons);
    connect(m_connection, &ReaderConnection::connectionChanged, this, &SpoolmanTab::updateButtons);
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
    m_client->setPassword({});
    m_passwordKnown = true;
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
    m_client->setPassword(password);
    m_passwordKnown = true;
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

void SpoolmanTab::run(std::function<void()> request)
{
    if (m_netBusy)
        return;
    QString error;
    if (!m_client->setServer(m_serverUrl->text(), &error)) {
        emit logMessage(error);
        return;
    }
    setNetBusy(true);
    const QUrl server = m_client->server();
    if (m_user->text().trimmed().isEmpty() || server.scheme() != "http"_L1
        || m_plainHttpAllowed.contains(server.toString())) {
        withCredentials(std::move(request));
        return;
    }
    // Ask outside button and network callbacks
    QPointer<SpoolmanTab> self(this);
    QMetaObject::invokeMethod(this, [self, server, request] {
        if (self)
            self->askPlainHttp(server.toString(), request);
    }, Qt::QueuedConnection);
}

void SpoolmanTab::askPlainHttp(const QString &server, std::function<void()> request)
{
    QPointer<SpoolmanTab> self(this);
    m_asker.ask({u"plain-http"_s, Question::Kind::Warning, tr("Unencrypted connection"),
                 tr("%1 uses http:// without encryption. The user name and "
                    "password can be read on the way to the server.\n\n"
                    "Send them anyway? An https:// address (e.g. through a "
                    "reverse proxy) avoids this.")
                     .arg(server),
                 {}, {}},
                [self, server, request](bool yes) {
                    if (!self)
                        return;
                    if (!yes) {
                        self->setNetBusy(false);
                        emit self->logMessage(tr("Nothing sent: the password goes over http:// "
                                                 "only after you confirm the warning."));
                        return;
                    }
                    self->m_plainHttpAllowed.append(server);
                    self->withCredentials(request);
                });
}

void SpoolmanTab::withCredentials(std::function<void()> next)
{
    const QString user = m_user->text().trimmed();
    m_client->setUser(user);
    // Use a typed password without focus change
    if (!m_password->text().isEmpty())
        savePassword();
    if (user.isEmpty() || m_passwordKnown) {
        next();
        return;
    }
    QPointer<SpoolmanTab> self(this);
    m_secrets->read(PasswordKey, [self, next](bool ok, const QByteArray &data, const QString &) {
        if (!self)
            return;
        self->m_client->setPassword(ok ? QString::fromUtf8(data) : QString());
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
    run([this] {
        QPointer<SpoolmanTab> self(this);
        m_client->checkServer([self](const SpoolmanClient::Result &r, const QString &version) {
            if (!self)
                return;
            self->setNetBusy(false);
            if (!r.ok()) {
                emit self->logMessage(r.message);
                return;
            }
            if (SpoolmanClient::supportsTags(version)) {
                emit self->logMessage(tr("Connected to Spoolman %1.").arg(version));
            } else {
                emit self->logMessage(tr("Connected to Spoolman %1. Linking tags needs Spoolman "
                                         "%2 or newer.")
                                          .arg(version, SpoolmanClient::minimumVersion()));
            }
            self->loadSpools();
        });
    });
}

// ---------------------------------------------------------------------------
// Spool list
// ---------------------------------------------------------------------------
void SpoolmanTab::loadSpools(std::function<void()> then)
{
    run([this, then] {
        QPointer<SpoolmanTab> self(this);
        m_client->fetchSpools(m_showArchived->isChecked(),
                              [self, then](const SpoolmanClient::Result &r,
                                           const QList<SpoolmanSpool> &spools) {
            if (!self)
                return;
            self->setNetBusy(false);
            if (!r.ok()) {
                emit self->logMessage(r.message);
                return;
            }
            self->showSpools(spools);
            if (then)
                then();
        });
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
    if (!m_connection->readerInfo().isValid()) {
        emit logMessage(ReaderConnection::notIdentifiedMessage());
        return;
    }
    if (!m_connection->readerInfo().supports(proto::str(SP_CMD_SELECT))) {
        emit logMessage(tr("This needs reader firmware 12 or newer."));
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
    const QString uid = m_uid;
    run([this, spoolId, uid] {
        QPointer<SpoolmanTab> self(this);
        m_client->linkTag(spoolId, uid, {}, [self, spoolId, uid](const SpoolmanClient::Result &r) {
            if (!self)
                return;
            self->setNetBusy(false);
            if (r.ok()) {
                emit self->logMessage(tr("Tag %1 linked to spool %2.")
                                          .arg(uid, QString::number(spoolId)));
                self->loadSpools([self, spoolId] {
                    if (self)
                        self->selectSpool(spoolId);
                });
                return;
            }
            emit self->logMessage(r.message);
            if (r.error != SpoolmanClient::Error::Conflict || !r.holder.isValid())
                return;
            // Ask outside the network callback
            const SpoolmanClient::Holder holder = r.holder;
            QMetaObject::invokeMethod(self.data(), [self, holder, spoolId, uid] {
                self->offerMove(holder, spoolId, uid);
            }, Qt::QueuedConnection);
        });
    });
}

void SpoolmanTab::offerMove(const SpoolmanClient::Holder &holder, int spoolId,
                            const QString &uid)
{
    const QString source = holder.spoolId > 0 ? tr("spool %1").arg(holder.spoolId)
                                              : tr("filament %1").arg(holder.filamentId);
    QPointer<SpoolmanTab> guard(this);
    m_asker.ask({u"spoolman-move"_s, Question::Kind::Question, tr("Move tag"),
                 tr("Tag %1 is linked to %2. Unlink it there and link it to "
                    "spool %3?")
                     .arg(uid, source, QString::number(spoolId)),
                 {}, {}},
                [guard, holder, spoolId, uid](bool yes) {
                    if (guard && yes)
                        guard->moveTag(holder, spoolId, uid);
                });
}

void SpoolmanTab::moveTag(const SpoolmanClient::Holder &holder, int spoolId, const QString &uid)
{
    run([this, holder, spoolId, uid] {
        QPointer<SpoolmanTab> self(this);
        m_client->moveTag(holder, spoolId, uid, {},
                          [self, spoolId](const SpoolmanClient::Result &r) {
            if (!self)
                return;
            self->setNetBusy(false);
            if (!r.ok())
                emit self->logMessage(r.message);
            self->loadSpools([self, spoolId] {
                if (self)
                    self->selectSpool(spoolId);
            });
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
    const SpoolmanSpool spool = m_spoolList.at(row);
    if (spool.tags.isEmpty()) {
        emit logMessage(tr("Spool %1 has no linked tag.").arg(spool.id));
        return;
    }
    QPointer<SpoolmanTab> guard(this);
    m_asker.ask({u"spoolman-unlink"_s, Question::Kind::Question, tr("Unlink tag"),
                 tr("Unlink %n tag(s) from spool %1?", nullptr, int(spool.tags.size()))
                         .arg(spool.id)
                     + u"\n\n"_s + spool.tags.join(u'\n'),
                 {}, {}},
                [guard, spool](bool yes) {
                    if (guard && yes)
                        guard->unlinkSpool(spool);
                });
}

void SpoolmanTab::unlinkSpool(const SpoolmanSpool &spool)
{
    run([this, spool] {
        QPointer<SpoolmanTab> self(this);
        m_client->unlinkTags(spool.id, spool.tags, [self](const SpoolmanClient::Result &r) {
            if (!self)
                return;
            self->setNetBusy(false);
            if (!r.ok())
                emit self->logMessage(r.message);
            self->loadSpools();
        });
    });
}

void SpoolmanTab::findSpool(const QString &uid)
{
    run([this, uid] {
        QPointer<SpoolmanTab> self(this);
        m_client->findSpoolsByTag(uid, [self, uid](const SpoolmanClient::Result &r,
                                                   const QList<SpoolmanSpool> &spools) {
            if (!self)
                return;
            if (r.ok() && spools.isEmpty()) {
                // A tag can also identify a filament
                self->findFilament(uid);
                return;
            }
            self->setNetBusy(false);
            if (!r.ok()) {
                emit self->logMessage(r.message);
                return;
            }
            const SpoolmanSpool spool = spools.first();
            emit self->logMessage(tr("Tag %1 belongs to spool %2.")
                                      .arg(uid, QString::number(spool.id)));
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
    });
}

void SpoolmanTab::findFilament(const QString &uid)
{
    QPointer<SpoolmanTab> self(this);
    m_client->findFilamentsByTag(uid, [self, uid](const SpoolmanClient::Result &r,
                                                  const QList<SpoolmanFilament> &filaments) {
        if (!self)
            return;
        self->setNetBusy(false);
        if (!r.ok()) {
            emit self->logMessage(r.message);
            return;
        }
        if (filaments.isEmpty()) {
            emit self->logMessage(tr("No spool or filament is linked to tag %1.").arg(uid));
            return;
        }
        const SpoolmanFilament &filament = filaments.first();
        QStringList name{filament.vendor, filament.name};
        name.removeAll(QString());
        const QString id = QString::number(filament.id);
        emit self->logMessage(name.isEmpty()
                                  ? tr("Tag %1 belongs to filament %2.").arg(uid, id)
                                  : tr("Tag %1 belongs to filament %2 (%3).")
                                        .arg(uid, id, name.join(" - "_L1)));
    });
}

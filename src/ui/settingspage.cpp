#include "settingspage.h"

#include "core/databases.h"
#include "core/databasesender.h"
#include "core/databaseupdate.h"
#include "core/exportcrypto.h"
#include "core/language.h"
#include "core/passwordstore.h"
#include "core/passwordtransfer.h"
#include "core/processtracker.h"
#include "core/readerconnection.h"
#include "core/usedtags.h"
#include "passworddialogs.h"
#include "spoolmantab.h"
#include "theme.h"
#include "uihelpers.h"
#include "widgets.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QDate>
#include <QDesktopServices>
#include <QFileDialog>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

#include <utility>

using namespace Qt::StringLiterals;
namespace database = osc::database;

namespace {

// Short, but with the whole year
QString dateText(const QString &iso)
{
    const QLocale locale;
    QString format = locale.dateFormat(QLocale::ShortFormat);
    if (!format.contains("yyyy"_L1))
        format.replace("yy"_L1, "yyyy"_L1);
    return locale.toString(QDate::fromString(iso, Qt::ISODate), format);
}

// Row in a box: text, then its fields
QHBoxLayout *boxRow(ui::Card *card)
{
    card->setContentsMargins(18, 8, 14, 8);
    auto *row = new QHBoxLayout(card);
    row->setSpacing(12);
    return row;
}

QVBoxLayout *twoLines(const QString &title, QLabel *note, QWidget *parent)
{
    auto *lines = new QVBoxLayout;
    lines->setSpacing(1);
    lines->addWidget(new QLabel(title, parent));
    lines->addWidget(note);
    return lines;
}

template <class Label = QLabel>
Label *noteLabel(QWidget *parent)
{
    auto *label = new Label(parent);
    label->setForegroundRole(QPalette::PlaceholderText);
    label->setTextFormat(Qt::PlainText);
    ui::scaleFont(label, 0.86);
    return label;
}

QLabel *sectionLabel(const QString &text, QWidget *parent)
{
    QLabel *label = ui::mutedLabel(text, parent);
    ui::scaleFont(label, 1, QFont::DemiBold);
    return label;
}

QHBoxLayout *buttonRow(std::initializer_list<QPushButton *> buttons)
{
    auto *row = new QHBoxLayout;
    row->setSpacing(8);
    for (QPushButton *b : buttons)
        row->addWidget(b);
    row->addStretch(1);
    return row;
}

} // namespace

SettingsPage::SettingsPage(Databases *databases, ReaderConnection *connection, PasswordStore *passwords,
                           SpoolmanTab *spoolman, QWidget *parent)
    : QWidget(parent)
    , m_databases(databases)
    , m_connection(connection)
    , m_passwords(passwords)
    , m_spoolman(spoolman)
    , m_update(new DatabaseUpdate(this))
    , m_sender(new DatabaseSender(connection, this))
    , m_passwordTransfer(new PasswordTransfer(connection, passwords, this))
    , m_release(new ReleaseCheck(this))
{
    const ui::PageLayout page = ui::pageLayout(this, tr("Settings"));
    auto *content = new QWidget(this);
    auto *columns = new QHBoxLayout(content);
    columns->setContentsMargins(0, 0, 0, 0);
    columns->setSpacing(20);
    QVBoxLayout *sides[2];
    for (QVBoxLayout *&side : sides) {
        side = new QVBoxLayout;
        side->setSpacing(8);
        columns->addLayout(side, 1);
    }
    buildTags(sides[0]);
    buildDisplay(sides[0]);
    buildProgram(sides[1]);
    buildPasswords(sides[1]);
    for (QVBoxLayout *side : sides)
        side->addStretch(1);
    QScrollArea *scroll = ui::pageScroll(content);
    scroll->setObjectName(u"settingsScroll"_s);
    page.content->addWidget(scroll, 1);

    watch(m_update);
    watch(m_sender);
    connect(m_databases, &Databases::loaded, this, &SettingsPage::showDates);
    connect(m_connection, &ReaderConnection::busyChanged, this, &SettingsPage::updateControls);
    connect(m_connection->processes(), &ProcessTracker::changed, this, &SettingsPage::updateControls);
    connect(m_connection, &ReaderConnection::readerReady, this, &SettingsPage::updateControls);
    connect(m_connection, &ReaderConnection::connectionChanged, this, &SettingsPage::updateControls);
    connect(m_passwords, &PasswordStore::changed, this, &SettingsPage::showPasswords);
    connect(m_spoolman, &SpoolmanTab::serverEntered, this, &SettingsPage::updateControls);
    connect(m_release, &ReleaseCheck::finished, this, &SettingsPage::onVersion);
    connect(m_passwordTransfer, &PasswordTransfer::finished, this, [this](bool ok) {
        const PasswordTransfer::Result &r = m_passwordTransfer->result();
        if (ok)
            emit logMessage(PasswordTransfer::savedText(r.added, r.renamed));
        else if (!r.logged)
            emit logMessage(r.message);
        emit finished(ok);
    });
    showDates();
    showPasswords();
}

void SettingsPage::addTag(QVBoxLayout *column, const QString &id, const QString &name, QLabel *note)
{
    auto *card = static_cast<ui::Card *>(note->parentWidget());
    QHBoxLayout *row = boxRow(card);
    row->addLayout(twoLines(name, note, card), 1);
    auto *used = new ui::Switch({}, card);
    used->setObjectName(u"useTag_"_s + id);
    used->setAccessibleName(name);
    used->setChecked(usedtags::isUsed(id));
    row->addWidget(used);
    column->addWidget(card);
    connect(used, &QCheckBox::toggled, this, [this, id](bool on) { onUsed(id, on); });
}

void SettingsPage::buildTags(QVBoxLayout *column)
{
    column->addWidget(sectionLabel(tr("Tags I use"), this));
    for (const Kind kind : database::Kinds) {
        QLabel *date = noteLabel(new ui::Card(this));
        date->setObjectName(u"databaseDate_"_s + usedtags::id(kind));
        m_dates.insert(kind, date);
        addTag(column, usedtags::id(kind), QLatin1StringView(database::title(kind)), date);
    }
    QLabel *spools = noteLabel(new ui::Card(this));
    spools->setText(tr("Spools from your server"));
    addTag(column, usedtags::Spoolman, u"Spoolman"_s, spools);
    m_load = ui::button(tr("Update databases"), ui::Icon::Update, this);
    m_load->setObjectName(u"databasesLoad"_s);
    column->addLayout(buttonRow({m_load}));
    connect(m_load, &QPushButton::clicked, this, [this] { loadDatabases(usedtags::kinds()); });
}

void SettingsPage::buildDisplay(QVBoxLayout *column)
{
    column->addSpacing(10);
    column->addWidget(sectionLabel(tr("Send to the display"), this));
    m_send = ui::button(tr("Databases"), ui::Icon::Display, this);
    m_send->setObjectName(u"databasesSend"_s);
    m_sendPasswords = ui::button(tr("Passwords"), ui::Icon::Display, this);
    m_sendPasswords->setObjectName(u"sendPasswords"_s);
    column->addLayout(buttonRow({m_send, m_spoolman->sendButton(), m_sendPasswords}));
    connect(m_send, &QPushButton::clicked, this, [this] {
        QString error;
        if (!m_sender->start(usedtags::kinds(), &error, true))
            emit logMessage(error);
        updateControls();
    });
    connect(m_sendPasswords, &QPushButton::clicked, this, &SettingsPage::sendPasswords);
}

void SettingsPage::buildProgram(QVBoxLayout *column)
{
    column->addWidget(sectionLabel(tr("Program"), this));
    auto *look = new ui::Card(this);
    QHBoxLayout *row = boxRow(look);
    auto *modes = new ui::Segments({tr("System"), tr("Light"), tr("Dark")}, look);
    modes->setObjectName(u"appearance"_s);
    modes->setCurrent(int(theme::setting()));
    row->addWidget(new QLabel(tr("Appearance"), look), 1);
    row->addWidget(modes);
    column->addWidget(look);
    connect(modes, &ui::Segments::chosen, this, [](int index) { theme::setSetting(theme::Mode(index)); });

    auto *speech = new ui::Card(this);
    row = boxRow(speech);
    auto *languages = new QComboBox(speech);
    languages->setObjectName(u"languageCombo"_s);
    languages->setAccessibleName(tr("Language"));
    languages->addItem(tr("System language"), u"system"_s);
    languages->addItem(u"English"_s, u"en"_s); // in their own language
    languages->addItem(u"Deutsch"_s, u"de"_s);
    languages->setCurrentIndex(languages->findData(language::setting()));
    row->addWidget(new QLabel(tr("Language"), speech), 1);
    row->addWidget(languages);
    column->addWidget(speech);
    connect(languages, &QComboBox::activated, this, [this, languages] {
        const QString chosen = languages->currentData().toString();
        if (chosen == language::setting())
            return;
        language::setSetting(chosen);
        QMessageBox::information(this, tr("Language"), tr("The new language is used after restarting OmniSpool."));
    });

    m_serverCard = new ui::Card(this);
    row = boxRow(m_serverCard);
    m_server = noteLabel<ui::ElidedLabel>(m_serverCard);
    m_server->setObjectName(u"spoolmanServer"_s);
    m_server->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred); // long addresses
    QPushButton *change = ui::button(tr("Change"), m_serverCard);
    change->setObjectName(u"spoolmanChange"_s);
    row->addLayout(twoLines(tr("Spoolman server"), m_server, m_serverCard), 1);
    row->addWidget(change);
    column->addWidget(m_serverCard);
    connect(change, &QPushButton::clicked, m_spoolman, &SpoolmanTab::editServer);

    auto *program = new ui::Card(this);
    row = boxRow(program);
    m_version = ui::button(tr("Check for new version"), program);
    m_version->setObjectName(u"versionCheck"_s);
    //: %1 = version number, e.g. 0.0.1
    row->addWidget(new QLabel(tr("Version %1").arg(QCoreApplication::applicationVersion()), program), 1);
    row->addWidget(m_version);
    column->addWidget(program);
    connect(m_version, &QPushButton::clicked, this, &SettingsPage::checkVersion);
}

void SettingsPage::buildPasswords(QVBoxLayout *column)
{
    column->addSpacing(10);
    column->addWidget(sectionLabel(tr("Tag passwords"), this));
    m_passwordRows = new QVBoxLayout;
    m_passwordRows->setSpacing(6);
    column->addLayout(m_passwordRows);
    QPushButton *add = ui::button(tr("New..."), ui::Icon::Add, this);
    add->setObjectName(u"addPassword"_s);
    m_export = ui::button(tr("Export"), this);
    m_export->setObjectName(u"exportPasswords"_s);
    QPushButton *import = ui::button(tr("Import"), this);
    import->setObjectName(u"importPasswords"_s);
    column->addLayout(buttonRow({add, m_export, import}));
    connect(add, &QPushButton::clicked, this, [this] {
        askNewPassword(m_passwords, this, [](const QString &) {},
                       [this](const QString &error) { emit logMessage(error); });
    });
    connect(m_export, &QPushButton::clicked, this, &SettingsPage::exportPasswords);
    connect(import, &QPushButton::clicked, this, &SettingsPage::importPasswords);
    if (!exportcrypto::available()) { // only encrypted
        import->setEnabled(false);
        import->setToolTip(tr("Not available: built without libsodium."));
        m_export->setToolTip(import->toolTip());
    }
}

void SettingsPage::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    m_databases->loadChanged(); // another program may have
    showDates();
    showPasswords();
}

void SettingsPage::onUsed(const QString &id, bool used)
{
    usedtags::setUsed(id, used);
    emit usedChanged(id, used);
    showDates();
    updateControls();
    if (!used)
        return;
    for (const Kind kind : database::Kinds) {
        if (usedtags::id(kind) != id || !m_databases->date(kind).isEmpty())
            continue;
        const Question question{u"database-load"_s, Question::Kind::Question, tr("Load now?"),
                                //: %1 = tag type, e.g. TigerTag
                                tr("The database of %1 is not loaded yet.").arg(QLatin1StringView(database::title(kind))),
                                tr("Load"), {}};
        m_asker.ask(question, [this, kind](bool yes) {
            if (yes)
                loadDatabases({kind});
        });
    }
}

void SettingsPage::loadDatabases(const QList<Kind> &kinds)
{
    if (kinds.isEmpty())
        return;
    if (isRunning()) {
        for (const Kind kind : kinds) {
            if (!m_waiting.contains(kind))
                m_waiting << kind;
        }
        return;
    }
    QString error;
    if (!m_update->start(kinds, &error)) {
        emit task({}, 0, 0, false);
        emit finished(false);
        emit logMessage(error);
    }
    updateControls();
}

void SettingsPage::watch(DatabaseTransfer *transfer)
{
    connect(transfer, &DatabaseTransfer::logMessage, this, &SettingsPage::stepDone);
    connect(transfer, &DatabaseTransfer::loaded, m_databases, qOverload<Kind>(&Databases::load));
    connect(transfer, &DatabaseTransfer::progress, this, [this, transfer](qint64 done, qint64 total) {
        emit task(transfer->progressText(), int(done), int(total), transfer == m_update);
    });
    connect(transfer, &DatabaseTransfer::finished, this, [this, transfer] { onFinished(transfer); });
}

void SettingsPage::onFinished(const DatabaseTransfer *transfer)
{
    const DatabaseTransfer::Result &r = transfer->result();
    const bool sent = transfer == m_sender;
    if (r.code == "cancelled"_L1)
        m_waiting.clear();
    m_databases->loadChanged();
    updateControls();
    // The next download continues this task
    const bool more = !m_waiting.isEmpty();
    if (!more)
        emit task({}, 0, 0, false);
    if (!r.code.isEmpty()) {
        emit finished(false);
        if (!r.logged)
            emit logMessage(r.message);
    } else {
        QString text = sent ? tr("The display is up to date.") : tr("The databases are up to date.");
        if (!r.changed.isEmpty())
            //: %1 = tag types, e.g. OpenSpool, Bambu Lab
            text = (sent ? tr("Databases sent: %1") : tr("Databases loaded: %1")).arg(Databases::titles(r.changed));
        if (more) {
            emit stepDone(text);
        } else {
            emit finished(true);
            emit logMessage(text);
        }
    }
    // Its files are locked until this returns
    QMetaObject::invokeMethod(this, [this] { loadDatabases(std::exchange(m_waiting, {})); }, Qt::QueuedConnection);
}

bool SettingsPage::isRunning() const
{
    return m_update->isRunning() || m_sender->isRunning();
}

void SettingsPage::showDates()
{
    for (auto it = m_dates.begin(); it != m_dates.end(); ++it) {
        const QString date = m_databases->date(it.key());
        //: %1 = date
        const QString of = tr("Database of %1");
        it.value()->setText(date.isEmpty() ? tr("Database not loaded") : of.arg(dateText(date)));
    }
}

void SettingsPage::showPasswords()
{
    while (QLayoutItem *item = m_passwordRows->takeAt(0)) {
        item->widget()->hide();
        item->widget()->deleteLater(); // its button may be running
        delete item;
    }
    const QStringList names = m_passwords->names();
    const auto addRow = [this](const QString &name, QWidget *end) {
        auto *card = new ui::Card(this);
        QHBoxLayout *row = boxRow(card);
        auto *text = new ui::ElidedLabel(card);
        text->setObjectName(u"passwordName"_s);
        text->setTextFormat(Qt::PlainText);
        text->setFullText(name);
        row->addWidget(text, 1);
        row->addWidget(end);
        m_passwordRows->addWidget(card);
    };
    for (const QString &name : names) {
        QPushButton *remove = ui::iconButton(ui::Icon::Delete, tr("Delete password"), this);
        remove->setObjectName(u"passwordDelete"_s);
        addRow(name, remove);
        connect(remove, &QPushButton::clicked, this, [this, name] { deletePassword(name); });
    }
    const QStringList unsaved = m_passwords->unsavedNames();
    for (const QString &name : unsaved) {
        QLabel *note = noteLabel(this);
        note->setText(tr("Only until OmniSpool closes"));
        addRow(name, note);
    }
    if (names.isEmpty() && unsaved.isEmpty())
        m_passwordRows->addWidget(ui::mutedLabel(tr("None saved yet."), this));
    updateControls();
}

void SettingsPage::updateControls()
{
    const bool idle = !isRunning();
    const bool any = !usedtags::kinds().isEmpty();
    m_load->setEnabled(idle && any);
    const bool display = DatabaseSender::isSupported(m_connection->readerInfo());
    m_send->setEnabled(idle && any && display && ui::readerFree(m_connection));
    m_send->setToolTip(!display                               ? DatabaseSender::notSupportedMessage()
                       : idle && any && !m_send->isEnabled() ? m_connection->inUseMessage(true)
                                                              : QString());
    const bool spoolman = usedtags::isUsed(usedtags::Spoolman);
    m_spoolman->sendButton()->setVisible(spoolman);
    m_serverCard->setVisible(spoolman);
    const QString server = m_spoolman->server();
    m_server->setFullText(server.isEmpty() ? tr("Not entered yet") : server);

    const bool saved = !m_passwords->names().isEmpty();
    if (exportcrypto::available()) {
        m_export->setEnabled(saved);
        m_export->setToolTip(saved ? QString() : PasswordStore::nothingToExportText());
    } else {
        m_export->setEnabled(false);
    }
    const bool possible = PasswordTransfer::isSupported(m_connection->readerInfo());
    m_sendPasswords->setEnabled(possible && saved);
    m_sendPasswords->setToolTip(!possible ? PasswordTransfer::notSupportedMessage()
                                : saved   ? QString()
                                          : PasswordTransfer::nothingToSendText());
    if (idle)
        emit cancelOffered({}, false);
    else
        emit cancelOffered([this] {
            m_waiting.clear();
            m_update->isRunning() ? m_update->cancel() : m_sender->cancel();
        }, m_update->isRunning());
}

void SettingsPage::checkVersion()
{
    if (!m_pageOffered) {
        m_version->setEnabled(false);
        emit logMessage(tr("Asking GitHub for the latest release ..."));
        m_release->start();
        return;
    }
    const QUrl page = ReleaseCheck::page();
    if (QDesktopServices::openUrl(page))
        return;
    emit finished(false);
    //: %1 = address
    emit logMessage(tr("The browser did not open: %1").arg(page.toString()));
}

void SettingsPage::onVersion(ReleaseCheck::Outcome outcome, const QString &message)
{
    using Outcome = ReleaseCheck::Outcome;
    m_version->setEnabled(true);
    if (outcome == Outcome::Newer || outcome == Outcome::NoVersion) {
        m_pageOffered = true;
        ui::makePrimary(m_version)->setText(tr("Open download page"));
    }
    if (outcome == Outcome::Failed)
        emit finished(false);
    else if (outcome == Outcome::Newer || outcome == Outcome::Current)
        emit finished(true);
    emit logMessage(message);
}

void SettingsPage::exportPasswords()
{
    const QString path = QFileDialog::getSaveFileName(this, tr("Export tag passwords"), u"omnispool-passwords.json"_s,
                                                      tr("Password export (*.json)"));
    if (path.isEmpty())
        return;
    PassphraseDialog dialog(PassphraseDialog::Purpose::Export, this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    QGuiApplication::setOverrideCursor(Qt::WaitCursor);
    m_passwords->exportTo(path, dialog.passphrase(), [this, path](bool ok, const QString &error) {
        QGuiApplication::restoreOverrideCursor();
        emit finished(ok);
        emit logMessage(ok ? PasswordStore::exportedText(path) : error);
    }, dialog.forDevice());
}

void SettingsPage::importPasswords()
{
    const QString path = QFileDialog::getOpenFileName(this, tr("Import tag passwords"), QString(),
                                                      tr("Password export (*.json)"));
    if (path.isEmpty())
        return;
    PassphraseDialog dialog(PassphraseDialog::Purpose::Import, this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    QGuiApplication::setOverrideCursor(Qt::WaitCursor);
    m_passwords->importFrom(path, dialog.passphrase(), [this](bool ok, int added, int renamed, const QString &error) {
        QGuiApplication::restoreOverrideCursor();
        emit finished(ok);
        emit logMessage(ok ? PasswordStore::importedText(added, renamed) : error);
    });
}

void SettingsPage::sendPasswords()
{
    SendPasswordsDialog dialog(m_passwords->names(), this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    QString error;
    emit logMessage(m_passwordTransfer->start(dialog.selected(), &error) ? PasswordTransfer::confirmText() : error);
}

void SettingsPage::deletePassword(const QString &name)
{
    m_asker.ask(PasswordStore::removeQuestion(name), [this, name](bool yes) {
        if (!yes)
            return;
        m_passwords->remove(name, [this](bool ok, const QString &error) {
            if (!ok)
                emit logMessage(error);
        });
    });
}

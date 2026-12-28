#include "mainwindow.h"

#include "core/databases.h"
#include "core/exportcrypto.h"
#include "core/language.h"
#include "core/networklink.h"
#include "core/passwordstore.h"
#include "core/passwordtransfer.h"
#include "core/processtracker.h"
#include "core/protocol.h"
#include "core/readerconnection.h"
#include "ui/bambutab.h"
#include "ui/databasesdialog.h"
#include "ui/diagnosticstab.h"
#include "ui/logview.h"
#include "ui/openprinttagtab.h"
#include "ui/openspooltab.h"
#include "ui/passworddialogs.h"
#include "ui/processstatus.h"
#include "ui/readerpanel.h"
#include "ui/spoolmantab.h"
#include "ui/tigertagtab.h"

#include <QActionGroup>
#include <QCloseEvent>
#include <QCoreApplication>
#include <QDateTime>
#include <QFileDialog>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QScreen>
#include <QSplitter>
#include <QStatusBar>
#include <QTabWidget>
#include <QUrl>
#include <QUrlQuery>

using namespace Qt::StringLiterals;

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_connection(new ReaderConnection(this))
    , m_databases(new Databases(this))
    , m_passwords(new PasswordStore(SecretBackend::createSystemBackend(), this))
    , m_passwordTransfer(new PasswordTransfer(m_connection, m_passwords, this))
{
    connect(m_passwordTransfer, &PasswordTransfer::finished, this, [this](bool ok) {
        const PasswordTransfer::Result &r = m_passwordTransfer->result();
        if (ok)
            appendLog(PasswordTransfer::savedText(r.added, r.renamed));
        else if (!r.logged)
            appendLog(r.message);
    });
    //: %1 = version number, e.g. 0.0.1
    setWindowTitle(tr("OmniSpool %1").arg(QCoreApplication::applicationVersion()));
    resize(StartSize.boundedTo(screen()->availableSize()));

    m_databases->load();

    auto *central = new QWidget(this);
    auto *root = new QHBoxLayout(central);
    m_connection->network()->setSecrets(SecretBackend::createSystemBackend());
    m_readerPanel = new ReaderPanel(m_connection, central);
    m_readerPanel->setObjectName(u"readerPanel"_s);
    root->addWidget(m_readerPanel);

    auto *splitter = new QSplitter(Qt::Vertical, central);
    m_tabs = new QTabWidget(splitter);
    m_tabs->setObjectName(u"formatTabs"_s);
    auto *spoolman = new SpoolmanTab(m_connection, m_tabs);
    auto *openSpool = new OpenSpoolTab(m_databases->openSpool(), m_connection, m_passwords, m_tabs);
    auto *openPrintTag = new OpenPrintTagTab(m_databases->openPrintTag(), m_connection, m_passwords, m_tabs);
    auto *tigerTag = new TigerTagTab(m_databases->tigerTag(), m_connection, m_passwords, m_tabs);
    auto *bambu = new BambuTab(m_connection, m_passwords, m_tabs);
    auto *diagnostics = new DiagnosticsTab(m_connection, m_passwords, m_tabs);
    m_diagnostics = diagnostics;
    m_tabs->addTab(spoolman, u"Spoolman"_s);
    m_tabs->addTab(openSpool, u"OpenSpool"_s);
    m_tabs->addTab(openPrintTag, u"OpenPrintTag"_s);
    m_tabs->addTab(tigerTag, u"TigerTag"_s);
    m_tabs->addTab(bambu, u"Bambu Lab"_s);
    m_tabs->addTab(diagnostics, tr("Diagnostics"));

    m_log = new LogView(splitter);
    m_log->setObjectName(u"log"_s);
    connect(m_log, &LogView::linkActivated, this, &MainWindow::openLogLink);
    splitter->addWidget(m_tabs);
    splitter->addWidget(m_log);
    splitter->setStretchFactor(0, 3);
    splitter->setStretchFactor(1, 1);
    root->addWidget(splitter, 1);
    setCentralWidget(central);

    buildMenu();

    connect(m_connection, &ReaderConnection::logMessage, this, &MainWindow::appendLog);
    connect(m_connection, &ReaderConnection::connectionChanged, this, [this](bool open) {
        m_readyTold = false;
        if (!open && !m_connection->isLossTold())
            appendLog(tr("Reader disconnected."));
    });
    connect(m_connection, &ReaderConnection::readerReady, this, [this] {
        if (!std::exchange(m_readyTold, true)) // again after every setting
            appendLog(tr("Reader ready."));
    });
    // Running process of every tab
    statusBar()->setObjectName(u"statusBar"_s);
    statusBar()->addWidget(new ProcessStatus(m_connection, statusBar()), 1);
    connect(spoolman, &SpoolmanTab::logMessage, this, &MainWindow::appendLog);
    connect(openSpool, &OpenSpoolTab::logMessage, this, &MainWindow::appendLog);
    connect(openSpool, &OpenSpoolTab::logLink, this, &MainWindow::appendLogLink);
    connect(openPrintTag, &OpenPrintTagTab::logMessage, this, &MainWindow::appendLog);
    connect(openPrintTag, &OpenPrintTagTab::logLink, this, &MainWindow::appendLogLink);
    connect(tigerTag, &TigerTagTab::logMessage, this, &MainWindow::appendLog);
    connect(tigerTag, &TigerTagTab::logLink, this, &MainWindow::appendLogLink);
    connect(bambu, &BambuTab::logMessage, this, &MainWindow::appendLog);
    connect(bambu, &BambuTab::logLink, this, &MainWindow::appendLogLink);
    connect(m_readerPanel, &ReaderPanel::logMessage, this, &MainWindow::appendLog);
    connect(diagnostics, &DiagnosticsTab::logMessage, this, &MainWindow::appendLog);
    connect(diagnostics, &DiagnosticsTab::logLink, this, &MainWindow::appendLogLink);

    connect(openSpool, &OpenSpoolTab::databasesRequested, this, &MainWindow::showDatabases);
    connect(openPrintTag, &OpenPrintTagTab::databasesRequested, this, &MainWindow::showDatabases);
    connect(tigerTag, &TigerTagTab::databasesRequested, this, &MainWindow::showDatabases);
    connect(bambu, &BambuTab::databasesRequested, this, &MainWindow::showDatabases);
    connect(m_databases, &Databases::loaded, bambu, [bambu](Databases::Kind kind) {
        if (kind == Databases::Kind::Bambu)
            bambu->reloadStore();
    });
}

void MainWindow::showDatabases()
{
    auto *dialog = new DatabasesDialog(m_databases, m_connection, this);
    dialog->setObjectName(u"databasesDialog"_s);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(dialog, &DatabasesDialog::logMessage, this, &MainWindow::appendLog);
    dialog->open();
}

void MainWindow::buildMenu()
{
    QMenu *languageMenu = menuBar()->addMenu(tr("&Language"));
    auto *group = new QActionGroup(languageMenu);
    const struct {
        QString id;
        QString text;
    } entries[] = {
        {u"system"_s, tr("&System language")},
        {u"en"_s, u"English"_s},  // language names in their own language
        {u"de"_s, u"Deutsch"_s},
    };
    const QString current = language::setting();
    for (const auto &e : entries) {
        QAction *action = languageMenu->addAction(e.text);
        action->setCheckable(true);
        action->setChecked(e.id == current);
        action->setData(e.id);
        group->addAction(action);
    }
    connect(group, &QActionGroup::triggered, this, [this](QAction *action) {
        language::setSetting(action->data().toString());
        QMessageBox::information(this, tr("Language"),
                                 tr("The new language is used after restarting OmniSpool."));
    });

    QMenu *passwordMenu = menuBar()->addMenu(tr("&Passwords"));
    const bool crypto = exportcrypto::available();
    QAction *exportAction = passwordMenu->addAction(tr("&Export tag passwords..."), this,
                                                    &MainWindow::exportPasswords);
    exportAction->setObjectName(u"exportPasswords"_s);
    QAction *importAction = passwordMenu->addAction(tr("&Import tag passwords..."), this,
                                                    &MainWindow::importPasswords);
    importAction->setObjectName(u"importPasswords"_s);
    QAction *sendAction = passwordMenu->addAction(tr("&Send to the display device..."), this,
                                                  &MainWindow::sendPasswords);
    sendAction->setObjectName(u"sendPasswords"_s);
    const auto offer = [this, crypto, exportAction, sendAction] {
        const bool any = !m_passwords->names().isEmpty();
        exportAction->setEnabled(crypto && any);
        exportAction->setToolTip(any ? QString() : PasswordStore::nothingToExportText());
        const bool possible = PasswordTransfer::isSupported(m_connection->readerInfo());
        sendAction->setEnabled(possible && any);
        sendAction->setToolTip(!possible ? PasswordTransfer::notSupportedMessage()
                               : any     ? QString()
                                         : PasswordTransfer::nothingToSendText());
    };
    passwordMenu->setToolTipsVisible(true);
    connect(m_connection, &ReaderConnection::readerReady, sendAction, offer);
    connect(m_connection, &ReaderConnection::connectionChanged, sendAction, offer);
    connect(m_passwords, &PasswordStore::changed, sendAction, offer);
    // Another program may have saved some
    connect(passwordMenu, &QMenu::aboutToShow, sendAction, offer);
    offer();
    // Export only encrypted
    importAction->setEnabled(crypto);
    if (!crypto) {
        for (QAction *action : {exportAction, importAction})
            action->setText(tr("%1 (not available: built without libsodium)").arg(action->text()));
    }
}

void MainWindow::exportPasswords()
{
    const QString path = QFileDialog::getSaveFileName(this, tr("Export tag passwords"),
                                                      u"omnispool-passwords.json"_s,
                                                      tr("Password export (*.json)"));
    if (path.isEmpty())
        return;
    PassphraseDialog dialog(PassphraseDialog::Purpose::Export, this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    QGuiApplication::setOverrideCursor(Qt::WaitCursor);
    m_passwords->exportTo(path, dialog.passphrase(), [this, path](bool ok, const QString &error) {
        QGuiApplication::restoreOverrideCursor();
        appendLog(ok ? PasswordStore::exportedText(path) : error);
    }, dialog.forDevice());
}

void MainWindow::importPasswords()
{
    const QString path = QFileDialog::getOpenFileName(this, tr("Import tag passwords"), QString(),
                                                      tr("Password export (*.json)"));
    if (path.isEmpty())
        return;
    PassphraseDialog dialog(PassphraseDialog::Purpose::Import, this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    QGuiApplication::setOverrideCursor(Qt::WaitCursor);
    m_passwords->importFrom(path, dialog.passphrase(),
                            [this](bool ok, int added, int renamed, const QString &error) {
                                QGuiApplication::restoreOverrideCursor();
                                if (!ok)
                                    appendLog(error);
                                else
                                    appendLog(PasswordStore::importedText(added, renamed));
                            });
}

void MainWindow::sendPasswords()
{
    SendPasswordsDialog dialog(m_passwords->names(), this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    QString error;
    appendLog(m_passwordTransfer->start(dialog.selected(), &error)
                  ? PasswordTransfer::confirmText()
                  : error);
}

// A stopped write or flash can leave damage
void MainWindow::closeEvent(QCloseEvent *event)
{
    const ProcessTracker *running = m_connection->processes();
    if (running->isActive()) {
        //: %1 = what runs, e.g. Flash firmware
        const QString text = tr("\"%1\" is still running. A tag or firmware it is writing stays incomplete if you "
                                "close now.\n\nClose anyway?").arg(running->name());
        if (QMessageBox::warning(this, tr("Close OmniSpool"), text, QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
            != QMessageBox::Yes) {
            event->ignore();
            return;
        }
    }
    QMainWindow::closeEvent(event);
}

void MainWindow::appendLog(const QString &text)
{
    m_log->appendLine(QDateTime::currentDateTime().toString(u"HH:mm:ss"_s) + u"  "_s + text);
}

void MainWindow::appendLogLink(const ui::LogLink &link)
{
    const QString stamp = QDateTime::currentDateTime().toString(u"HH:mm:ss"_s) + u"  "_s;
    m_log->appendLine(stamp + link.text, link.start < 0 ? -1 : stamp.size() + link.start,
                      link.length, link.href);
}

void MainWindow::openLogLink(const QString &href)
{
    const QUrl url(href);
    if (url.scheme() != QString::fromUtf16(ui::LinkScheme))
        return;
    m_tabs->setCurrentWidget(m_diagnostics);
    if (url.path() == QString::fromUtf16(ui::LinkReset))
        m_diagnostics->resetFromLink(QUrlQuery(url).queryItemValue(u"uid"_s));
    else if (url.path() == QString::fromUtf16(ui::LinkAnalyse))
        m_diagnostics->analyseFromLink();
}

#include "mainwindow.h"

#include "core/exportcrypto.h"
#include "core/filamentdb.h"
#include "core/language.h"
#include "core/passwordstore.h"
#include "core/passwordtransfer.h"
#include "core/protocol.h"
#include "core/readerconnection.h"
#include "ui/bambutab.h"
#include "ui/diagnosticstab.h"
#include "ui/logview.h"
#include "ui/openprinttagtab.h"
#include "ui/openspooltab.h"
#include "ui/passworddialogs.h"
#include "ui/processstatus.h"
#include "ui/readerpanel.h"
#include "ui/spoolmantab.h"

#include <QActionGroup>
#include <QCoreApplication>
#include <QDateTime>
#include <QFileDialog>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QMenuBar>
#include <QMessageBox>
#include <QSplitter>
#include <QStatusBar>
#include <QTabWidget>
#include <QUrl>
#include <QUrlQuery>

using namespace Qt::StringLiterals;

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_connection(new ReaderConnection(this))
    , m_filamentDb(new FilamentDb(this))
    , m_passwords(new PasswordStore(SecretBackend::createSystemBackend(), this))
    , m_passwordTransfer(new PasswordTransfer(m_connection, m_passwords, this))
{
    connect(m_passwordTransfer, &PasswordTransfer::finished, this, [this](bool ok) {
        const PasswordTransfer::Result &r = m_passwordTransfer->result();
        //: %1 = new entries, %2 = of them renamed
        appendLog(ok ? tr("Passwords saved on the device: %1 new, %2 of them renamed (name already used).")
                           .arg(r.added)
                           .arg(r.renamed)
                     : r.message);
    });
    //: %1 = version number, e.g. 0.0.1
    setWindowTitle(tr("OmniSpool %1 - RFID spool tags")
                       .arg(QCoreApplication::applicationVersion()));
    resize(1100, 720);

    const bool dbLoaded = m_filamentDb->load();

    auto *central = new QWidget(this);
    auto *root = new QHBoxLayout(central);
    m_readerPanel = new ReaderPanel(m_connection, central);
    m_readerPanel->setObjectName(u"readerPanel"_s);
    root->addWidget(m_readerPanel);

    auto *splitter = new QSplitter(Qt::Vertical, central);
    m_tabs = new QTabWidget(splitter);
    m_tabs->setObjectName(u"formatTabs"_s);
    auto *spoolman = new SpoolmanTab(m_connection, m_tabs);
    auto *openSpool = new OpenSpoolTab(m_filamentDb, m_connection, m_passwords, m_tabs);
    auto *openPrintTag = new OpenPrintTagTab(m_filamentDb, m_connection, m_passwords, m_tabs);
    auto *bambu = new BambuTab(m_connection, m_passwords, m_tabs);
    auto *diagnostics = new DiagnosticsTab(m_connection, m_passwords, m_tabs);
    m_diagnostics = diagnostics;
    m_tabs->addTab(spoolman, u"Spoolman"_s);
    m_tabs->addTab(openSpool, u"OpenSpool"_s);
    m_tabs->addTab(openPrintTag, u"OpenPrintTag"_s);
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
        appendLog(open ? tr("Reader connected.") : tr("Reader disconnected."));
    });
    connect(m_connection, &ReaderConnection::readerReady, this, [this](const QJsonObject &m) {
        appendLog(tr("Reader ready (%1, firmware v%2).")
                      .arg(m.value(proto::str(SP_KEY_DEVICE)).toString(),
                           m.value(proto::str(SP_KEY_FW)).toVariant().toString()));
        if (m.value(proto::str(SP_KEY_PROTO)).toInt(1) < SP_PROTOCOL_VERSION) {
            appendLog(tr("The reader firmware is older than this program (protocol %1, "
                         "needed %2). Please flash the current firmware.")
                          .arg(m.value(proto::str(SP_KEY_PROTO)).toInt(1))
                          .arg(SP_PROTOCOL_VERSION));
        }
    });
    // Running process of every tab
    statusBar()->setObjectName(u"statusBar"_s);
    statusBar()->addWidget(new ProcessStatus(m_connection, statusBar()), 1);
    connect(spoolman, &SpoolmanTab::logMessage, this, &MainWindow::appendLog);
    connect(openSpool, &OpenSpoolTab::logMessage, this, &MainWindow::appendLog);
    connect(openSpool, &OpenSpoolTab::logLink, this, &MainWindow::appendLogLink);
    connect(openPrintTag, &OpenPrintTagTab::logMessage, this, &MainWindow::appendLog);
    connect(openPrintTag, &OpenPrintTagTab::logLink, this, &MainWindow::appendLogLink);
    connect(bambu, &BambuTab::logMessage, this, &MainWindow::appendLog);
    connect(bambu, &BambuTab::logLink, this, &MainWindow::appendLogLink);
    connect(m_readerPanel, &ReaderPanel::logMessage, this, &MainWindow::appendLog);
    connect(diagnostics, &DiagnosticsTab::logMessage, this, &MainWindow::appendLog);
    connect(diagnostics, &DiagnosticsTab::logLink, this, &MainWindow::appendLogLink);

    appendLog(dbLoaded ? tr("Filament database loaded: %1 manufacturers, as of %2.")
                             .arg(m_filamentDb->manufacturers().size())
                             .arg(m_filamentDb->updated())
                       : tr("Filament database not found. Load it in the OpenSpool tab."));
    appendLog(tr("Bambu dump database: %1 dumps.").arg(bambu->store().totalDumps()));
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
        {u"en"_s, u"English"_s},  // Sprachnamen in eigener Sprache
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
    QAction *exportAction = passwordMenu->addAction(tr("&Export NTAG passwords..."), this,
                                                    &MainWindow::exportPasswords);
    exportAction->setObjectName(u"exportPasswords"_s);
    QAction *importAction = passwordMenu->addAction(tr("&Import NTAG passwords..."), this,
                                                    &MainWindow::importPasswords);
    importAction->setObjectName(u"importPasswords"_s);
    QAction *sendAction = passwordMenu->addAction(tr("&Send to the display device..."), this,
                                                  &MainWindow::sendPasswords);
    sendAction->setObjectName(u"sendPasswords"_s);
    const auto offerSend = [this, sendAction] {
        const bool possible = PasswordTransfer::isSupported(m_connection->readerInfo());
        sendAction->setEnabled(possible);
        sendAction->setToolTip(possible ? QString() : PasswordTransfer::notSupportedMessage());
    };
    passwordMenu->setToolTipsVisible(true);
    connect(m_connection, &ReaderConnection::readerReady, sendAction, offerSend);
    connect(m_connection, &ReaderConnection::connectionChanged, sendAction, offerSend);
    offerSend();
    // Export nur verschluesselt
    for (QAction *action : {exportAction, importAction}) {
        action->setEnabled(crypto);
        if (!crypto)
            action->setText(tr("%1 (not available: built without libsodium)").arg(action->text()));
    }
}

void MainWindow::exportPasswords()
{
    if (m_passwords->names().isEmpty()) {
        appendLog(tr("No saved passwords to export."));
        return;
    }
    const QString path = QFileDialog::getSaveFileName(this, tr("Export NTAG passwords"),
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
        appendLog(ok ? tr("NTAG passwords exported (encrypted): %1").arg(path) : error);
    }, dialog.forDevice());
}

void MainWindow::importPasswords()
{
    const QString path = QFileDialog::getOpenFileName(this, tr("Import NTAG passwords"), QString(),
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
                                //: %1 = new entries, %2 = of them renamed
                                appendLog(ok ? tr("NTAG passwords imported: %1 new, %2 of them "
                                                  "renamed (name already used).")
                                                   .arg(added)
                                                   .arg(renamed)
                                             : error);
                            });
}

void MainWindow::sendPasswords()
{
    if (m_passwords->names().isEmpty()) {
        appendLog(tr("No saved passwords to send."));
        return;
    }
    SendPasswordsDialog dialog(m_passwords->names(), this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    QString error;
    appendLog(m_passwordTransfer->start(dialog.selected(), &error)
                  ? tr("Sending the passwords. Confirm it on the screen of the device.")
                  : error);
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

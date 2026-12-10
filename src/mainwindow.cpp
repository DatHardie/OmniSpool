#include "mainwindow.h"

#include "core/exportcrypto.h"
#include "core/filamentdb.h"
#include "core/language.h"
#include "core/passwordstore.h"
#include "core/protocol.h"
#include "core/readerconnection.h"
#include "ui/bambutab.h"
#include "ui/diagnosticstab.h"
#include "ui/openprinttagtab.h"
#include "ui/openspooltab.h"
#include "ui/passworddialogs.h"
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
#include <QPlainTextEdit>
#include <QSplitter>
#include <QStatusBar>
#include <QTabWidget>

using namespace Qt::StringLiterals;

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_connection(new ReaderConnection(this))
    , m_filamentDb(new FilamentDb(this))
    , m_passwords(new PasswordStore(SecretBackend::createSystemBackend(), this))
{
    //: %1 = version number, e.g. 0.0.1
    setWindowTitle(tr("OmniSpool %1 - RFID spool tags")
                       .arg(QCoreApplication::applicationVersion()));
    resize(1100, 720);

    const bool dbLoaded = m_filamentDb->load();

    auto *central = new QWidget(this);
    auto *root = new QHBoxLayout(central);
    m_readerPanel = new ReaderPanel(m_connection, central);
    m_readerPanel->setObjectName(u"readerPanel"_s);
    m_readerPanel->setMaximumWidth(330);
    root->addWidget(m_readerPanel);

    auto *splitter = new QSplitter(Qt::Vertical, central);
    m_tabs = new QTabWidget(splitter);
    m_tabs->setObjectName(u"formatTabs"_s);
    auto *spoolman = new SpoolmanTab(m_connection, m_tabs);
    auto *openSpool = new OpenSpoolTab(m_filamentDb, m_connection, m_passwords, m_tabs);
    auto *openPrintTag = new OpenPrintTagTab(m_tabs);
    auto *bambu = new BambuTab(m_connection, m_tabs);
    auto *diagnostics = new DiagnosticsTab(m_connection, m_tabs);
    m_tabs->addTab(spoolman, u"Spoolman"_s);
    m_tabs->addTab(openSpool, u"OpenSpool"_s);
    m_tabs->addTab(openPrintTag, u"OpenPrintTag"_s);
    m_tabs->addTab(bambu, u"Bambu Lab"_s);
    m_tabs->addTab(diagnostics, tr("Diagnostics"));

    m_log = new QPlainTextEdit(splitter);
    m_log->setObjectName(u"log"_s);
    m_log->setReadOnly(true);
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
    // Progress events need protocol 3 and "subscribe"
    statusBar()->setObjectName(u"statusBar"_s);
    connect(m_connection, &ReaderConnection::readerEvent, this, [this](const QJsonObject &e) {
        if (e.value(proto::str(SP_KEY_EVENT)).toString() != proto::str(SP_EV_PROGRESS))
            return;
        const int done = e.value(proto::str(SP_KEY_DONE)).toInt(-1);
        const int total = e.value(proto::str(SP_KEY_TOTAL)).toInt(-1);
        if (!m_connection->isBusy() || total <= 0 || done < 0 || done > total)
            return;
        //: %1 = running action, %2 = finished steps, %3 = all steps
        statusBar()->showMessage(tr("%1: step %2 of %3")
                                     .arg(m_connection->currentAction())
                                     .arg(done)
                                     .arg(total));
    });
    connect(m_connection, &ReaderConnection::busyChanged, this, [this](bool busy) {
        if (!busy)
            statusBar()->clearMessage();
    });
    connect(spoolman, &SpoolmanTab::logMessage, this, &MainWindow::appendLog);
    connect(openSpool, &OpenSpoolTab::logMessage, this, &MainWindow::appendLog);
    connect(bambu, &BambuTab::logMessage, this, &MainWindow::appendLog);
    connect(m_readerPanel, &ReaderPanel::logMessage, this, &MainWindow::appendLog);
    connect(diagnostics, &DiagnosticsTab::logMessage, this, &MainWindow::appendLog);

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
    });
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

void MainWindow::appendLog(const QString &text)
{
    m_log->appendPlainText(QDateTime::currentDateTime().toString(u"HH:mm:ss"_s)
                           + u"  "_s + text);
}

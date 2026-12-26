#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "ui/uihelpers.h"

#include <QMainWindow>
#include <QSize>

class DiagnosticsTab;
class FilamentDb;
class LogView;
class PasswordStore;
class PasswordTransfer;
class QAction;
class QCloseEvent;
class QTabWidget;
class ReaderConnection;
class ReaderPanel;
class TigerTagDb;

// Main window: sidebar, format tabs, log
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

    // Smaller on a small screen
    static constexpr QSize StartSize{1280, 720};

    ReaderConnection *connection() const { return m_connection; }
    PasswordStore *passwordStore() const { return m_passwords; }

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void buildMenu();
    void appendLog(const QString &text);
    void appendLogLink(const ui::LogLink &link);
    void openLogLink(const QString &href);
    void exportPasswords();
    void importPasswords();
    void sendPasswords();

    ReaderConnection *m_connection;
    FilamentDb *m_filamentDb;
    TigerTagDb *m_tigerTagDb;
    PasswordStore *m_passwords;
    PasswordTransfer *m_passwordTransfer;
    ReaderPanel *m_readerPanel;
    QTabWidget *m_tabs;
    DiagnosticsTab *m_diagnostics;
    LogView *m_log;
    bool m_readyTold = false;
};

#endif // MAINWINDOW_H

#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>

class FilamentDb;
class PasswordStore;
class QPlainTextEdit;
class QTabWidget;
class ReaderConnection;
class ReaderPanel;

// Hauptfenster: Seitenleiste, Format-Tabs, Protokoll
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

    ReaderConnection *connection() const { return m_connection; }
    PasswordStore *passwordStore() const { return m_passwords; }

private:
    void buildMenu();
    void appendLog(const QString &text);
    void exportPasswords();
    void importPasswords();

    ReaderConnection *m_connection;
    FilamentDb *m_filamentDb;
    PasswordStore *m_passwords;
    ReaderPanel *m_readerPanel;
    QTabWidget *m_tabs;
    QPlainTextEdit *m_log;
};

#endif // MAINWINDOW_H

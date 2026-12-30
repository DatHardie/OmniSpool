#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QSize>

class Databases;
class DiagnosticsTab;
class MessageLine;
class PasswordStore;
class QCloseEvent;
class QStackedWidget;
class ReaderConnection;
class ReaderPanel;
class SettingsPage;
class SideBar;

namespace ui {
enum class Icon;
}

// Main window: sidebar, one page, last message
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    // As in the sidebar
    enum class Page { Spoolman, OpenSpool, OpenPrintTag, TigerTag, BambuLab, Tools, Settings, Reader };

    explicit MainWindow(QWidget *parent = nullptr);

    // Smaller on a small screen
    static constexpr QSize StartSize{1280, 760};

    ReaderConnection *connection() const { return m_connection; }
    PasswordStore *passwordStore() const { return m_passwords; }
    void showPage(Page page);

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void addPage(Page page, ui::Icon icon, const QString &name, QWidget *widget);
    // Messages and outcomes of a page
    template <class Widget>
    void watch(Widget *page);
    template <class Widget>
    void watchLinks(Widget *page);
    void turnPage(int step);
    void useTag(const QString &id, bool used);
    void showReader();
    void openLogLink(const QString &href);

    ReaderConnection *m_connection;
    Databases *m_databases;
    PasswordStore *m_passwords;
    SideBar *m_sideBar;
    QStackedWidget *m_pages;
    MessageLine *m_line;
    ReaderPanel *m_readerPanel;
    DiagnosticsTab *m_diagnostics;
    SettingsPage *m_settings;
    bool m_readyTold = false; // in this connection
    bool m_connectedTold = false;
};

#endif // MAINWINDOW_H

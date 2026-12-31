#include "mainwindow.h"

#include "core/databases.h"
#include "core/networklink.h"
#include "core/passwordstore.h"
#include "core/processtracker.h"
#include "core/readerconnection.h"
#include "core/usedtags.h"
#include "ui/bambutab.h"
#include "ui/diagnosticstab.h"
#include "ui/messageline.h"
#include "ui/openprinttagtab.h"
#include "ui/openspooltab.h"
#include "ui/readerpanel.h"
#include "ui/settingspage.h"
#include "ui/sidebar.h"
#include "ui/spoolmantab.h"
#include "ui/theme.h"
#include "ui/tigertagtab.h"

#include <QCloseEvent>
#include <QCoreApplication>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QScreen>
#include <QShortcut>
#include <QStackedWidget>
#include <QUrl>
#include <QUrlQuery>
#include <QVBoxLayout>

#include <utility>

using namespace Qt::StringLiterals;

namespace {

using Kind = osc::database::Kind;

// Setting of a tag type and its page
struct TagPageOf
{
    QString id;
    MainWindow::Page page;
};

QList<TagPageOf> tagPages()
{
    return {{usedtags::Spoolman, MainWindow::Page::Spoolman},
            {usedtags::id(Kind::OpenSpool), MainWindow::Page::OpenSpool},
            {usedtags::id(Kind::OpenPrintTag), MainWindow::Page::OpenPrintTag},
            {usedtags::id(Kind::TigerTag), MainWindow::Page::TigerTag},
            {usedtags::id(Kind::Bambu), MainWindow::Page::BambuLab}};
}

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_connection(new ReaderConnection(this))
    , m_databases(new Databases(this))
    , m_passwords(new PasswordStore(SecretBackend::createSystemBackend(), this))
{
    theme::install();
    //: %1 = version number, e.g. 0.0.1
    setWindowTitle(tr("OmniSpool %1").arg(QCoreApplication::applicationVersion()));
    resize(StartSize.boundedTo(screen()->availableSize()));
    m_databases->load(usedtags::kinds());
    m_connection->network()->setSecrets(SecretBackend::createSystemBackend());

    auto *central = new QWidget(this);
    auto *root = new QHBoxLayout(central);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    m_sideBar = new SideBar(central);
    m_sideBar->setObjectName(u"sideBar"_s);
    root->addWidget(m_sideBar);
    auto *column = new QVBoxLayout;
    column->setContentsMargins(22, 14, 22, 14);
    column->setSpacing(12);
    m_pages = new QStackedWidget(central);
    m_pages->setObjectName(u"pages"_s);
    m_line = new MessageLine(m_connection, central, central);
    column->addWidget(m_pages, 1);
    column->addWidget(m_line);
    root->addLayout(column, 1);
    setCentralWidget(central);

    // Before the pages: their messages come after it
    connect(m_connection, &ReaderConnection::readerReady, this, [this] {
        // Again after every setting: told once
        const ReaderInfo info = m_connection->readerInfo();
        const bool ready = info.isSupported() && info.hasChip();
        if (ready && !std::exchange(m_readyTold, true))
            m_line->addGood(tr("Reader ready."));
        else if (!ready && !std::exchange(m_connectedTold, true))
            m_line->add(tr("Reader connected."));
    });

    auto *spoolman = new SpoolmanTab(m_connection, m_pages);
    auto *openSpool = new OpenSpoolTab(m_databases->openSpool(), m_connection, m_passwords, m_pages);
    auto *openPrintTag = new OpenPrintTagTab(m_databases->openPrintTag(), m_connection, m_passwords, m_pages);
    auto *tigerTag = new TigerTagTab(m_databases->tigerTag(), m_connection, m_passwords, m_pages);
    auto *bambu = new BambuTab(m_connection, m_passwords, m_pages);
    m_diagnostics = new DiagnosticsTab(m_connection, m_passwords, m_pages);
    m_settings = new SettingsPage(m_databases, m_connection, m_passwords, spoolman, m_pages);
    m_readerPanel = new ReaderPanel(m_connection, m_pages);
    m_readerPanel->setObjectName(u"readerPanel"_s);
    addPage(Page::Spoolman, ui::Icon::Spool, u"Spoolman"_s, spoolman);
    addPage(Page::OpenSpool, ui::Icon::Tag, u"OpenSpool"_s, openSpool);
    addPage(Page::OpenPrintTag, ui::Icon::Tag, u"OpenPrintTag"_s, openPrintTag);
    addPage(Page::TigerTag, ui::Icon::Tag, u"TigerTag"_s, tigerTag);
    addPage(Page::BambuLab, ui::Icon::Tag, u"Bambu Lab"_s, bambu);
    m_sideBar->addLine();
    addPage(Page::Tools, ui::Icon::Tools, tr("Tools"), m_diagnostics);
    addPage(Page::Settings, ui::Icon::Settings, tr("Settings"), m_settings);
    m_pages->addWidget(m_readerPanel);
    m_sideBar->addReader(int(Page::Reader));
    for (const TagPageOf &tag : tagPages())
        m_sideBar->setPageVisible(int(tag.page), usedtags::isUsed(tag.id));
    showPage(Page(m_sideBar->pages().constFirst()));

    connect(m_sideBar, &SideBar::chosen, this, [this](int id) { showPage(Page(id)); });
    for (const int step : {1, -1}) {
        auto *next = new QShortcut(step > 0 ? QKeySequence::NextChild : QKeySequence::PreviousChild, this);
        connect(next, &QShortcut::activated, this, [this, step] { turnPage(step); });
    }

    connect(m_connection, &ReaderConnection::logMessage, m_line, qOverload<const QString &>(&MessageLine::add));
    connect(m_connection, &ReaderConnection::connectionChanged, this, [this](bool open) {
        m_readyTold = m_connectedTold = false;
        if (!open && !m_connection->isLossTold())
            m_line->add(tr("Reader disconnected."));
    });
    watch(spoolman);
    watchLinks(openSpool);
    watchLinks(openPrintTag);
    watchLinks(tigerTag);
    watchLinks(bambu);
    watchLinks(m_diagnostics);
    watch(m_settings);
    watch(m_readerPanel);
    connect(m_line, &MessageLine::linkActivated, this, &MainWindow::openLogLink);
    takeSpools(spoolman, openSpool, Page::OpenSpool, Kind::OpenSpool);
    takeSpools(spoolman, openPrintTag, Page::OpenPrintTag, Kind::OpenPrintTag);
    takeSpools(spoolman, tigerTag, Page::TigerTag, Kind::TigerTag);

    connect(m_readerPanel, &ReaderPanel::stateChanged, this, &MainWindow::showReader);
    connect(m_readerPanel, &ReaderPanel::flashingChanged, this, [this](bool running) {
        m_line->offerCancel(m_readerPanel, running ? [this] { m_readerPanel->cancelFlashing(); } : std::function<void()>());
    });
    showReader();

    connect(m_settings, &SettingsPage::usedChanged, this, &MainWindow::useTag);
    connect(m_settings, &SettingsPage::stepDone, m_line, &MessageLine::addStep);
    connect(m_settings, &SettingsPage::task, m_line, &MessageLine::setTask);
    connect(m_settings, &SettingsPage::cancelOffered, this,
            [this](const std::function<void()> &cancel, bool web) { m_line->offerCancel(m_settings, cancel, web); });
    const auto load = [this](Kind kind) { return [this, kind] { m_settings->loadDatabases({kind}); }; };
    connect(openSpool, &OpenSpoolTab::databaseWanted, this, load(Kind::OpenSpool));
    connect(openPrintTag, &OpenPrintTagTab::databaseWanted, this, load(Kind::OpenPrintTag));
    connect(tigerTag, &TigerTagTab::databaseWanted, this, load(Kind::TigerTag));
    connect(bambu, &BambuTab::databaseWanted, this, load(Kind::Bambu));
    connect(m_databases, &Databases::loaded, bambu, [bambu](Kind kind) {
        if (kind == Kind::Bambu)
            bambu->reloadStore();
    });
}

template <class Widget>
void MainWindow::watch(Widget *page)
{
    connect(page, &Widget::logMessage, m_line, qOverload<const QString &>(&MessageLine::add));
    connect(page, &Widget::finished, m_line, &MessageLine::setOutcome);
}

template <class Widget>
void MainWindow::watchLinks(Widget *page)
{
    watch(page);
    connect(page, &Widget::logLink, m_line, qOverload<const ui::LogLink &>(&MessageLine::add));
}

template <class Widget>
void MainWindow::takeSpools(SpoolmanTab *from, Widget *page, Page id, Kind kind)
{
    connect(from, &SpoolmanTab::writeWanted, page, [this, page, id, kind](Kind wanted, const SpoolmanSpool &spool) {
        if (wanted != kind)
            return;
        page->fillFrom(spool);
        showPage(id);
    });
    connect(page, &Widget::written, from, [this, from](int spool, const QString &uid) {
        from->linkWritten(spool, uid); // before the page reloads
        showPage(Page::Spoolman);
    });
    // Other spools have these numbers there
    connect(from, &SpoolmanTab::serverChanged, page, &Widget::endSpool);
}

void MainWindow::addPage(Page page, ui::Icon icon, const QString &name, QWidget *widget)
{
    m_pages->addWidget(widget);
    m_sideBar->addPage(int(page), icon, name);
}

// Both follow the order of Page
void MainWindow::showPage(Page page)
{
    m_pages->setCurrentIndex(int(page));
    m_sideBar->setCurrent(int(page));
}

void MainWindow::connectLastReader()
{
    m_readerPanel->connectLast();
}

void MainWindow::turnPage(int step)
{
    const QList<int> pages = m_sideBar->pages();
    const qsizetype at = pages.indexOf(m_sideBar->current());
    showPage(Page(pages.at((at + step + pages.size()) % pages.size())));
}

// Off: no page, its database stays
void MainWindow::useTag(const QString &id, bool used)
{
    for (const TagPageOf &tag : tagPages()) {
        if (tag.id == id)
            m_sideBar->setPageVisible(int(tag.page), used);
    }
    for (const Kind kind : usedtags::kinds()) {
        if (usedtags::id(kind) == id && !m_databases->isLoaded(kind))
            m_databases->load(kind);
    }
}

void MainWindow::showReader()
{
    QString title, detail;
    const ReaderPanel::State state = m_readerPanel->state(&title, &detail);
    m_sideBar->showReader(state == ReaderPanel::State::Ready  ? SideBar::Reader::Ready
                          : state == ReaderPanel::State::Busy ? SideBar::Reader::Busy
                                                              : SideBar::Reader::Off,
                          title, detail);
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

void MainWindow::openLogLink(const QString &href)
{
    const QUrl url(href);
    if (url.scheme() != QString::fromUtf16(ui::LinkScheme))
        return;
    m_line->showHistory(false); // it covers the result
    showPage(Page::Tools);
    if (url.path() == QString::fromUtf16(ui::LinkReset))
        m_diagnostics->resetFromLink(QUrlQuery(url).queryItemValue(u"uid"_s));
    else if (url.path() == QString::fromUtf16(ui::LinkAnalyse))
        m_diagnostics->analyseFromLink();
}

#include "core/passwordtransfer.h"
#include "core/bambuclone.h"
#include "core/bambudumpstore.h"
#include "core/corebridge.h"
#include "core/databases.h"
#include "core/databaseupdate.h"
#include "core/exportcrypto.h"
#include "core/filamentcolors.h"
#include "core/filamentdb.h"
#include "core/firmwareflasher.h"
#include "core/firmwareupdate.h"
#include "core/hardware.h"
#include "core/protocol.h"
#include "core/ndef.h"
#include "core/networklink.h"
#include "core/openprinttag.h"
#include "core/openspool.h"
#include "core/passwordstore.h"
#include "core/readerconnection.h"
#include "core/readersearch.h"
#include "core/spoolmanclient.h"
#include "core/spoolmanlink.h"
#include "certifiedtiger.h"
#include "desktopfont.h"
#include "barcheck.h"
#include "fakeclassic.h"
#include "fakenetreader.h"
#include "fakentag.h"
#include "fakeoriginals.h"
#include "fakereaderv.h"
#include "fakeserial.h"
#include "fakespoolman.h"
#include "loopbackdevice.h"
#include "core/tagreport.h"
#include "core/tigertagdb.h"
#include "mainwindow.h"
#include "core/usbreader.h"
#include "core/usedtags.h"
#include "ui/bambutab.h"
#include "ui/colorboard.h"
#include "ui/dialogasker.h"
#include "ui/diagnosticstab.h"
#include "ui/filamentchecks.h"
#include "ui/locationdialog.h"
#include "ui/messageline.h"
#include "ui/newspooldialog.h"
#include "ui/ntagprotectionbox.h"
#include "ui/openprinttagtab.h"
#include "ui/openspooltab.h"
#include "ui/processstatus.h"
#include "ui/passworddialogs.h"
#include "ui/readerpanel.h"
#include "ui/settingspage.h"
#include "ui/sidebar.h"
#include "ui/spoolbanner.h"
#include "ui/spoolcard.h"
#include "ui/spoolmantab.h"
#include "ui/theme.h"
#include "ui/tigertagtab.h"
#include "ui/uihelpers.h"
#include "ui/weighdialog.h"
#include "ui/wiringview.h"

#include <OscSectorScan.h>
#include <OscSpoolman.h>
#include <OscWriteCheck.h>

#include <QAbstractButton>
#include <QAbstractSpinBox>
#include <QApplication>
#include <QButtonGroup>
#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QCompleter>
#include <QDeadlineTimer>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHelpEvent>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QLayout>
#include <QListWidget>
#include <QLocale>
#include <QLockFile>
#include <QMessageBox>
#include <QMenu>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QPointer>
#include <QProgressBar>
#include <QPushButton>
#include <QRadioButton>
#include <QUuid>
#include <QScopeGuard>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QListView>
#include <QSettings>
#include <QSignalSpy>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStandardItemModel>
#include <QStyleOptionComboBox>
#include <QTableWidget>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>
#include <utility>
#include <QTimer>
#include <QtEndian>
#include <QToolButton>
#include <QToolTip>
#include <QTextBlock>
#include <functional>
#include <QTranslator>
#include <QWheelEvent>
#include <tuple>

using namespace Qt::StringLiterals;

// Keychain that answers only after release()
class SlowSecrets : public MemorySecretBackend
{
public:
    void read(const QString &key, Done done) override
    {
        if (!hold)
            MemorySecretBackend::read(key, done);
        else
            waiting << [this, key, done] { MemorySecretBackend::read(key, done); };
    }
    void release()
    {
        hold = false;
        for (const auto &next : std::exchange(waiting, {}))
            next();
    }
    bool hold = false;
    QList<std::function<void()>> waiting;
};

// The databases on the settings page
struct DatabasesPage
{
    explicit DatabasesPage(MainWindow *window)
    {
        window->show();
        window->showPage(MainWindow::Page::Settings);
        page = window->findChild<SettingsPage *>();
        load = page->findChild<QPushButton *>(u"databasesLoad"_s);
        send = page->findChild<QPushButton *>(u"databasesSend"_s);
        // In the message line, on every page
        cancel = window->findChild<QPushButton *>(u"cancelButton"_s);
        bar = window->findChild<QProgressBar *>(u"taskBar"_s);
        line = window->findChild<ui::ElidedLabel *>(u"lastMessage"_s);
    }
    QString status() const { return line->fullText(); }
    // OpenSpool, OpenPrintTag, TigerTag, Bambu Lab
    QStringList dates() const
    {
        QStringList out;
        for (const osc::database::Kind kind : osc::database::Kinds)
            out << page->findChild<QLabel *>(u"databaseDate_"_s + QLatin1StringView(osc::database::name(kind)))->text();
        return out;
    }

    SettingsPage *page;
    QPushButton *load, *send, *cancel;
    QProgressBar *bar;
    ui::ElidedLabel *line;
};

// No test opens a real one
class FakeBrowser : public QObject
{
    Q_OBJECT

public:
    explicit FakeBrowser(const char *slot = "open") { QDesktopServices::setUrlHandler(u"https"_s, this, slot); }
    ~FakeBrowser() override { QDesktopServices::unsetUrlHandler(u"https"_s); }
    QStringList opened;

public slots:
    void open(const QUrl &url) { opened << url.toString(); }
};

class TestMainWindow : public QObject
{
    Q_OBJECT

    using Kind = osc::database::Kind;
    static constexpr char Black[] = "PLA/PLA Basic/Black"; // folder of the usual dumps

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void cleanupTestCase();
    void pageOrder();
    void readerOnItsPage();
    void plannedEntriesDisabled();
    void vendorListFiltersChips();
    void toolheadBoards();
    void mcuFollowsReader();
    void mcuSearch();
    void mcuSearchByKeyboard();
    void defaultPinsAndBootPinNotes();
    void avrPinNote_data();
    void avrPinNote();
    void openSpoolFormFits_data();
    void openSpoolFormFits();
    void formsShowWholeNames_data();
    void formsShowWholeNames();
    void formsUseTheWidth_data();
    void formsUseTheWidth();
    void colorDialog();
    void esp32PinsAndConnections();
    void readerInNetwork();
    void networkOtherChip();
    void networkReaderLeaves();
    void networkNothingFound();
    void networkListStaysCurrent();
    void networkKeepsShownReader();
    void networkKeepsLostReader();
    void portsFollowPlugging();
    void portsNameReaders();
    void portForgetsReader();
    void portAfterWifi();
    void savedPortByDevice();
    void lastReaderAtStart_data();
    void lastReaderAtStart();
    void lastReaderNotAtStart_data();
    void lastReaderNotAtStart();
    void lastReaderOverWifi();
    void lastReaderUnavailable();
    void lastReaderSilent();
    void lastReaderTooOld();
    void longPortNames();
    void longEntries();
    void connectNeedsPort();
    void networkPassword();
    void networkFlash();
    void usbStaysUsb();
    void picoPinsAndConnections();
    void duplicatePinWarningAndPersistence();
    void readerSettingWhenNoneFound();
    void readerFollowsReportedBus();
    void readerSettingAfterPinChange();
    void readerSettingAfterRestart();
    void readerSettingAfterTimeout();
    void readerSettingEmptyPin();
    void cancelFlashButton();
    void diagnosticsEndWithoutReply();
    void noReaderSettingForOldFirmware();
    void rfid2Pins();
    void pn532Pins();
    void pn532Setting();
    void chipNotOnThisBoard_data();
    void chipNotOnThisBoard();
    void readerFollowsReportedPn532();
    void clrc663Setting();
    void readerFollowsReportedClrc663();
    void busNeedsPins();
    void choicePerBoard();
    void savedChoiceOutdated();
    void reportedChipBringsItsReader();
    void pn5180Setting();
    void pn71xxSetting();
    void readerFollowsReportedPn71xx();
    void st25rSetting();
    void readerFollowsReportedSt25r();
    void pn5180SupplyNotes_data();
    void pn5180SupplyNotes();
    void busSelection();
    void picoI2cPairNote();
    void plannedButtonsDisabled();
    void connectAndDeviceLabel();
    void busyDisablesActions();
    void sectorScanOutput();
    void kdfValidatesUid();
    void consoleSendsAndShowsLines();
    void bambuCloneFlow();
    void bambuReadSavesDump();
    void bambuReadKeepsStoredDump();
    void resetOpenSpoolCard();
    void resetWrongTypeKeepsPassword();
    void resetOriginalNeedsCheckBox();
    void resetRefusals();
    void resetFailuresInLog();
    void cloneTag();
    void nfcVBox();
    void nfcVOtherTabs();
    void openPrintTagNeedsNfcV();
    void openPrintTagTab();
    void openPrintTagTabModes();
    void openPrintTagFromDatabase();
    void openPrintTagRefreshKeepsForm();
    void tigerTagTabForm();
    void tigerTagTabWriteAndRead();
    void tigerTagKeepsPair();
    void tigerTagTabUpdate();
    void productWithoutColorCode();
    void databasesOpens();
    void usedTags();
    void usedTagAsksToLoad();
    void missingDatabaseLoads();
    void databasesLoads();
    void databasesBreaksOff();
    void databasesLocked();
    void databasesLoadedElsewhere();
    void databasesMissing();
    void databasesSends();
    void versionCheck();
    void colorCodeWithTransparency();
    void bambuErrorsPointToReset();
    void bambuCloneUsesSavedPassword();
    void bambuVariantShowsColor();
    void bambuCardShowsTag();
    void dataPathOverrides();
    void savedPasswordOfReadTag();
    void filamentDbRefreshKeepsForm();
    void bambuCloneGen4();
    void bambuCloneVerifyFails();
    void bambuCloneRefusesGen1();
    void bambuCloneCuidAsksFirst();
    void bambuCloneNeedsMagicProbes();
    void bambuCloneUfuidSeals();
    void bambuAmsCheckAfterClone();
    void bambuCloneMfcwrite();
    void bambuCloneMfcwriteShortLines();
    void bambuCloneFuidGoesOn();
    void bambuReadSplit();
    void openSpoolNtagShortLines();
    void openSpoolMfcShortLines();
    void bambuAmsCheckButton();
    void flashWithoutShippedFirmware();
    void flashFirmwareFlow();
    void boardChangesDuringFlashQuestion();
    void flashFirmwareErrors();
    void flashPicoFlow();
    void firmwareUpdateNotice();
    void firmwareUpdateNeeded();
    void firmwareUpdateToldOnce();
    void firmwareUpdateNamesBoard();
    void buttonsWaitForKeychain();
    void readerRestartDuringWrite();
    void openSpoolMfcWriteAndRead();
    void openSpoolMfcPasswordAndRemove();
    void openSpoolMfcSevenByteUid();
    void openSpoolMaterialRoundTrip();
    void openSpoolTypeAndMaterialCheck();
    void openSpoolTypeFollowsMaterial();
    void newColorKeptAfterWriting();
    void openSpoolKeepsForeignFields();
    void openSpoolColorCodeInput();
    void openSpoolColorAndCodeCheck();
    void openSpoolCorrectedThenWritten();
    void openSpoolDialogsWaitForMouseRelease();
    void openSpoolKeyboardEntry();
    void openSpoolTypedFieldsThenMouse();
    void openSpoolDeleteOwnColor();
    void buttonsWithoutInput();
    void buttonsWithoutReader();
    void disconnectDuringActions();
    void readerPanelShowsAllText();
    void tabsShowWrappedTextInFull();
    void formsScroll();
    void formsFitAtStart_data();
    void formsFitAtStart();
    void startSize_data();
    void startSize();
    void fitsFullHd_data();
    void fitsFullHd();
    void dialogsFitFullHd_data();
    void dialogsFitFullHd();
    void questionsFitFullHd_data();
    void questionsFitFullHd();
    void openSpoolWriteFailuresPointToReset();
    void logLinksStartResetAndAnalysis();
    void openSpoolSelectRoutesTags();
    void analysisErrors();
    void analysisModes();
    void openSpoolTemperatures();
    void openSpoolFormFromDatabase();
    void openSpoolWriteBlankTag();
    void writeMark_data();
    void writeMark();
    void bambuCloneMark();
    void toolsMark();
    void newPasswordDialog();
    void sessionPassword();
    void deletePassword();
    void exportPasswordDialog();
    void sendPasswordsDialog();
    void sendPasswords();
    void sendSpoolmanDisconnected();
    void wiringLockedDuringTasks();
    void openSpoolWriteWithSessionPassword();
    void openSpoolWriteWithSavedPassword();
    void openSpoolProtectedTagUsesSavedPassword();
    void openSpoolProtectedTagWithoutPassword();
    void openSpoolChosenPasswordReads();
    void openSpoolLockNeedsConfirmation();
    void openSpoolLockMagicNote();
    void openSpoolTooLargeForTag();
    void openSpoolReadFillsForm();
    void closingAsksWhileWorking();
    void openSpoolReadRejectsOtherContent();
    void removeProtectionFromUnprotectedTag();
    void ntagDiagnostics();
    void ntagDiagnosticsRefuses();
    void oldFirmwareWarning();
    void readerStateIsTold();
    void wiringOfFoundReader();
    void downloadBesideReader();
    void queuedDownloads();
    void otherServerMeanwhile();
    void noTilesOfTheWholeBrand();
    void opaqueCodeIsListed();
    void spoolmanServer();
    void spoolmanPageWidth_data();
    void spoolmanPageWidth();
    void spoolToTag_data();
    void spoolToTag();
    void spoolToTagEnds();
    void spoolMarkStartsOver();
    void spoolOfFormerServer();
    void spoolToTagGaps();
    void spoolToTagNames_data();
    void spoolToTagNames();
    void spoolToTagWhileWriting();
    void spoolToTagOther();
    void spoolToTagKeepsMode();
    void spoolToTagGapFromList();
    void newSpoolOfProduct();
    void spoolLinkAfterServerChange();
    void appearance();
    void settingsNewPassword();
    void toolsShowNewOutput();
    void readTagShowsItsColors();
    void openPrintTagRowsTellAll();
    void tigerTagSameNames();
    void bambuNextCloneIsAnother();
    void actionsBeforeIdentification();
    void progressInMessageLine();
    void processStatusFollowsWriteCheck();
    void passwordMenu();

private:
    // Inside the frame, beside the arrow
    static int textRoom(const QComboBox *combo)
    {
        QStyleOptionComboBox option;
        option.initFrom(combo);
        option.editable = combo->isEditable();
        return combo->style()->subControlRect(QStyle::CC_ComboBox, &option, QStyle::SC_ComboBoxEditField, combo).width();
    }
    static bool showsWholeEntry(const QComboBox *combo)
    {
        return textRoom(combo) >= combo->fontMetrics().horizontalAdvance(combo->currentText());
    }
    // Text in the closed field, maybe cut
    static QString shownText(const QComboBox *combo)
    {
        struct Access : QComboBox
        {
            using QComboBox::initStyleOption;
        };
        QStyleOptionComboBox option;
        (combo->*(&Access::initStyleOption))(&option);
        return option.currentText;
    }
    // Tooltip under the pointer
    static QString hoverText(QComboBox *combo)
    {
        const QPoint middle = combo->rect().center();
        QHelpEvent hover(QEvent::ToolTip, middle, combo->mapToGlobal(middle));
        QCoreApplication::sendEvent(combo, &hover);
        QToolTip::hideText();
        return combo->toolTip();
    }
    // The screen ctest simulates, else 1920x1080
    static QSize usableScreen()
    {
        const bool simulated = qEnvironmentVariableIsSet("OMNISPOOL_TEST_SCREEN");
        const QSize screen = simulated ? QGuiApplication::primaryScreen()->size() : QSize(1920, 1080);
        // Without frame, title bar and taskbar
        return {screen.width() - 16, screen.height() * 8 / 9};
    }
    static bool onScreen(const QWidget *window)
    {
        const QSize size = window->size().expandedTo(window->minimumSizeHint());
        return size.boundedTo(usableScreen()) == size;
    }
    static QString sizeText(const QWidget *window)
    {
        return u"%1: %2x%3"_s.arg(window->windowTitle()).arg(window->width()).arg(window->height());
    }
    // New sizes and wrapped texts take several rounds
    static void settle()
    {
        for (int i = 0; i < 5; ++i)
            QCoreApplication::processEvents();
    }
    // First visible text without enough room
    static QString cutText(const QWidget *area);
    void toldOnClose();
    template<typename T> T *child(const QString &name) const
    {
        T *w = m_window->findChild<T *>(name);
        if (!w)
            qFatal("Widget %s not found", qPrintable(name));
        return w;
    }
    static QJsonArray blocks(const char *material, const char *name,
                             const char *rgba = "000000FF", const QString &uid = {});
    // As the stored dump of that UID
    static QJsonArray storedBlocks(const char *material, const QString &uid)
    {
        return blocks(material, "PLA Basic", "000000FF", uid);
    }
    static QByteArray bytesOf(const QJsonArray &blocks)
    {
        QByteArray out;
        for (const QJsonValue &block : blocks)
            out += QByteArray::fromHex(block.toString().toLatin1());
        return out;
    }
    static osc::bambu::Dump dumpOf(const QString &uid, const QByteArray &data)
    {
        return {uid.toStdString(), data.toStdString()};
    }
    static FakeDumps usualDumps();
    // The projects as the program's databases have them
    static void fillProjects(FakeOriginals *web);
    static void changeProjects(FakeOriginals *web);
    // Entries only the changed ones have
    QStringList changedLists() const;
    // In all tabs with a list; the texts
    QStringList fillForms();
    QStringList formTexts() const;
    QString logText() const { return child<QPlainTextEdit>(u"log"_s)->toPlainText(); }
    // Link targets in the log, in order
    QStringList logLinks() const;
    // Viewport point inside the last link
    QPoint lastLogLink();
    void connectLoopback();
    void fillOpenSpoolForm();
    QJsonObject sent();
    // RC522, current firmware; limit: maxline and maxdata
    void feedReader(int limit = 8192);
    // The last firmware before protocol 16
    void feedOldFirmware();
    // With cfgget/cfgset; readers and chips as JSON
    void feedReaderSetting(const QByteArray &readers,
                           const QByteArray &chips = R"(["mfrc522","pn532","clrc663","pn5180",)"
                                                     R"("pn7150","pn7160","st25r3916"])");
    // Answers a Bambu read: select, then 16 sectors
    void answerBambuRead(const QString &uid, const QJsonArray &blocks, QJsonObject first = {});
    // Both keys refused, or key A accepted
    void answerAmsCheck(bool writable);
    // Every line sent since the last call
    QList<QJsonObject> sentLines();
    // Answers every command; returns the lines sent
    QList<QByteArray> answerAllLines(const std::function<QJsonObject(const QJsonObject &)> &tag);
    // Dump as collected: UID in block 0
    static QByteArray hexDump(const QString &uid);
    // Store with hex-UID dumps, new window
    void writeHexDumps();
    void reply(const QJsonObject &cmd, QJsonObject answer);
    // Also to its one repetition
    void failTwice(const QJsonObject &cmd, const QJsonObject &answer);
    void answerSelect(const char *uid, const char *type, const char *sak, const char *magic);
    // First the select with cardUid
    QJsonObject answerMagicSteps(int *answered, QString cardUid = {});
    QJsonObject answerFake(FakeClassic &tag);
    // Answers the tag check before writing
    void answerCheck(FakeClassic &tag);
    void answerCheck(FakeNtag &tag);
    void answerCheck(const std::function<QJsonObject(const QJsonObject &)> &tag);
    QString clonedUid() const;
    void selectBambuVariant();
    static QByteArray ntagLine(const char *type, const char *cc, int auth0,
                               const QByteArray &data, const char *lock = "0000000000");
    // Same tag as ntagLine, for the check
    static FakeNtag ntagFake(const char *type, const char *cc, int auth0,
                             const QByteArray &data, const char *lock = "0000000000");
    // Check, then the select of the write flow
    void passNtagCheck(FakeNtag &tag);
    static void answerNextMessageBox(QMessageBox::StandardButton button);
    // Clicks button in action's box; returns its text
    static QString dialogDuring(const std::function<void()> &action, const QString &button);
    // Answers name dialogs (null: both); label and suggestion
    static QStringList namesDuring(const std::function<void()> &action, const QStringList &names,
                                   int waitMs = 0);
    // Answers dialogs: button text, "name:<text>", "file:<path>", "key:Escape", "key:Return"
    // Else it cancels
    static QStringList dialogsDuring(const std::function<void()> &action, QStringList answers,
                                     int waitMs = 0);
    // Some dialog; each fits and is not cut
    // expected: part of the last dialog's text
    static void opens(const char *name, const std::function<void()> &action, const QStringList &answers = {},
                      const QString &expected = {});
    // The same for the question before a write
    void asks(const char *name, const QString &button, const QString &expected,
              const std::function<QJsonObject(const QJsonObject &)> &tag);
    // Translated text, its longest part without %1
    static QString said(const char *context, const char *text);
    // Shown and active, like for a user
    void showWindow(int tab);
    void showPage(MainWindow::Page page) { showWindow(int(page)); }
    // Clicks the tile whose name holds text
    static void pickTile(ColorBoard *board, const QString &text);
    // In any series of the chosen brand
    static void pickProduct(TigerTagTab *tab, const QString &text);
    void pickVariant(const QString &variant); // "name / color"
    static void openFold(const QWidget *window, const QString &name);
    // The form a field scrolls with
    static QScrollArea *scrollOf(const QWidget *field);
    QString variant() const { return m_window->findChild<BambuTab *>()->variant(); }
    // The log is only open for a while
    void openLog();
    // Connected reader with firmware 12, idle
    void connectReader();
    // Ends the running tag action: no tag
    void noTag();
    // Every command ends with this error
    static std::function<QJsonObject(const QJsonObject &)> failing(const char *code);
    // The tab's only one; None: no mark
    static ui::Outcome markIn(const QWidget *tab) { return tab->findChild<ui::OutcomeMark *>()->outcome(); }
    // The message line's, as screen readers say it
    QString lineMark() const;
    bool ping() // keeps the reader busy
    {
        return m_window->connection()->startAction(u"test"_s, u"Ping"_s, {{u"cmd"_s, u"ping"_s}});
    }
    // Buttons that send reader commands
    static QStringList readerActions();
    // What some of them need besides a reader
    void fillActionInputs();
    // Focus, select all, type keys
    static bool typeKeys(QWidget *widget, const QString &text);
    // Window manager's job after a dialog
    void reactivate();
    // Shows the stack and tab pages holding widget
    static void reveal(QWidget *widget);
    // Like the user: pick, or type and confirm
    static void pick(QComboBox *combo, const QString &text);
    static void typeIn(QComboBox *combo, const QString &text);
    static void answerDialogs(QStringList steps);
    void prepareFlash(const QTemporaryDir &dir);
    // Shipped image and version file for mcu
    static void shipFirmware(const QTemporaryDir &dir, const QString &mcu, int fw, int proto);
    static QStringList flashArgs(const QTemporaryDir &dir);
    QString lastMessage() const { return child<ui::ElidedLabel>(u"lastMessage"_s)->fullText(); }
    // Its list of USB devices, only these
    void listPorts(const QList<FirmwareFlasher::Port> &ports);
    // As it is after a connection before
    static void rememberReader(const FirmwareFlasher::Port &port, const QString &mcu = u"rp2040"_s);
    // "Firmware update needed" question
    bool updateBoxShown() const;
    bool answerUpdateBox(const QString &button);
    void makeBambuTag(FakeClassic &tag, bool saveDump);

    QString m_cardUid; // last answerSelect()
    QTemporaryDir m_settingsDir;
    QTemporaryDir m_dataDir;
    // Databases of the program, the user, made once
    QString m_shippedDir, m_ownDir, m_madeDir;
    FakeDumps m_dumps; // of the program
    QString m_scanDir;
    MainWindow *m_window = nullptr;
    LoopbackDevice *m_device = nullptr;
};

QString TestMainWindow::cutText(const QWidget *area)
{
    for (const QLabel *l : area->findChildren<QLabel *>()) {
        if (!l->isVisible() || l->text().isEmpty())
            continue;
        // Wrapped: also one word can be too long
        if (l->wordWrap() ? l->height() < l->heightForWidth(l->width()) || l->width() < l->minimumSizeHint().width()
                          : l->width() < l->sizeHint().width())
            return l->text();
    }
    for (const QComboBox *c : area->findChildren<QComboBox *>()) {
        // Editable: formsShowWholeNames()
        if (!c->isVisible() || c->isEditable())
            continue;
        if (shownText(c) != c->currentText()) {
            // Reader page: cut on purpose, see longEntries()
            bool onReaderPage = false;
            for (const QWidget *w = c; w && !onReaderPage; w = w->parentWidget())
                onReaderPage = qobject_cast<const ReaderPanel *>(w);
            if (!onReaderPage)
                return c->objectName() + u": "_s + c->currentText();
        } else if (!showsWholeEntry(c) && c->toolTip() != c->currentText()) {
            return u"%1 (%2 of %3, hint %4)"_s.arg(c->currentText()).arg(textRoom(c)).arg(
                c->fontMetrics().horizontalAdvance(c->currentText())).arg(c->sizeHint().width());
        }
    }
    for (const QAbstractSpinBox *s : area->findChildren<QAbstractSpinBox *>()) {
        if (s->isVisible() && s->width() < s->minimumSizeHint().width())
            return s->text();
    }
    for (const QAbstractButton *b : area->findChildren<QAbstractButton *>()) {
        if (b->isVisible() && !b->text().isEmpty() && !qobject_cast<const QToolButton *>(b)
            && b->width() < b->sizeHint().width())
            return b->text();
    }
    return {};
}

QJsonArray TestMainWindow::blocks(const char *material, const char *name, const char *rgba,
                                  const QString &uid)
{
    QByteArray data(64 * 16, 0);
    if (const QByteArray b = QByteArray::fromHex(uid.toLatin1()); b.size() == 4)
        data.replace(0, 5, b + char(b[0] ^ b[1] ^ b[2] ^ b[3])); // BCC
    data.replace(5, 3, QByteArray::fromHex("080400")); // SAK, ATQA as in real dumps
    data.replace(2 * 16, qstrlen(material), material);
    data.replace(4 * 16, qstrlen(name), name);
    data.replace(5 * 16, 4, QByteArray::fromHex(rgba));
    for (int s = 0; s < 16; ++s)
        data.replace((s * 4 + 3) * 16 + 6, 4, QByteArray::fromHex("87878769"));
    QJsonArray out;
    for (int i = 0; i < 64; ++i)
        out.append(QString::fromLatin1(data.mid(i * 16, 16).toHex().toUpper()));
    return out;
}

void TestMainWindow::initTestCase()
{
    // ctest names the simulated screen it needs
    if (const QString wanted = qEnvironmentVariable("OMNISPOOL_TEST_SCREEN"); !wanted.isEmpty()) {
        const QSize size = QGuiApplication::primaryScreen()->size();
        QCOMPARE(u"%1x%2"_s.arg(size.width()).arg(size.height()), wanted);
    }
    useDesktopFont();
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settingsDir.path());
    QCoreApplication::setOrganizationName(u"OmniSpoolTest"_s);
    QCoreApplication::setApplicationName(u"OmniSpoolTest"_s);
    QCoreApplication::setApplicationVersion(u"0.0.1"_s);
    QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedKingdom)); // for dates
    // Temporary data keeps the real collection untouched
    QVERIFY(m_dataDir.isValid());
    m_scanDir = m_dataDir.filePath(u"scans/bambu_dumps"_s);
    m_ownDir = m_dataDir.filePath(u"originals"_s);
    m_shippedDir = m_dataDir.filePath(u"shipped"_s);
    m_madeDir = m_dataDir.filePath(u"made"_s);
    qputenv("OMNISPOOL_BAMBU_SCANS_DIR", QDir::toNativeSeparators(m_scanDir).toUtf8());
    qputenv("OMNISPOOL_ORIGINALS_DIR", QDir::toNativeSeparators(m_ownDir).toUtf8());
    qputenv("OMNISPOOL_SHIPPED_ORIGINALS_DIR", QDir::toNativeSeparators(m_shippedDir).toUtf8());
    qputenv("OMNISPOOL_PROJECTS_URL", "http://127.0.0.1:9/"); // never the real sources
    FakeOriginals web;
    fillProjects(&web);
    for (const Kind kind : osc::database::Kinds)
        web.save(kind, m_madeDir);
    qputenv("OMNISPOOL_NO_KEYCHAIN", "1"); // never the real keychain
    ReaderSearch::setResponder(QHostAddress::LocalHost, 9); // nor the real network
}

void TestMainWindow::init()
{
    QSettings().clear();
    // No shipped firmware unless a test adds it
    qputenv("OMNISPOOL_FIRMWARE_DIR",
            QDir::toNativeSeparators(m_dataDir.filePath(u"no-firmware"_s)).toUtf8());
    for (const QString &folder : {m_scanDir, m_ownDir, m_shippedDir})
        QDir(folder).removeRecursively();
    QVERIFY(QDir().mkpath(m_shippedDir));
    const QStringList made = QDir(m_madeDir).entryList(QDir::Files);
    QCOMPARE(made.size(), 8);
    for (const QString &name : made)
        QVERIFY(QFile::copy(QDir(m_madeDir).filePath(name), QDir(m_shippedDir).filePath(name)));
    m_dumps = usualDumps();

    m_window = new MainWindow;
    m_device = new LoopbackDevice(m_window);
}

FakeDumps TestMainWindow::usualDumps()
{
    FakeDumps dumps;
    for (const QString &uid : {u"0A0B0C0D"_s, u"1A2B3C4D"_s})
        dumps[Black] << dumpOf(uid, bytesOf(storedBlocks("PLA", uid)));
    return dumps;
}

void TestMainWindow::fillProjects(FakeOriginals *web)
{
    const FakeMaker acme{"Acme",
                         {{"Basic Black", "PLA+", "000000", {200, 220}, {55, 65}, 1.24, {{1000, 230}}, {1.75}},
                          {"Basic White", "PLA+", "FFFFFF", {210, 210}, {}, 0, {{250, 90}, {1000, 219.2}}, {1.75, 2.85}},
                          {"Plain Red", "PETG", "FF0000"},
                          {"Hot", "PEEK", "AA5500", {370, 410}},
                          {"Clear", "PEEK", "FFFFFF00"},
                          {"Nameless", "PEEK", ""}}};
    for (const Kind kind : {Kind::OpenSpool, Kind::OpenPrintTag}) {
        web->git[kind].files = acme.files(kind);
        web->setDate(kind, u"2026-12-03T00:00:00Z"_s);
    }
    web->use(Kind::TigerTag, QStringLiteral(TIGERTAG_VECTORS "/source"));
    web->git[Kind::Bambu].files.clear();
    const FakeDumps dumps = usualDumps();
    for (const osc::bambu::Dump &dump : dumps[Black])
        web->addDump(Black, dump);
}

void TestMainWindow::cleanup()
{
    // A failed test may leave the button held
    if (QGuiApplication::mouseButtons() != Qt::NoButton)
        QTest::mouseRelease(m_window, Qt::LeftButton);
    delete m_window;
    m_window = nullptr;
}

void TestMainWindow::cleanupTestCase()
{
    // QTemporaryDir removes the test data
}

QStringList TestMainWindow::logLinks() const
{
    QStringList out;
    const QTextDocument *doc = child<QPlainTextEdit>(u"log"_s)->document();
    for (QTextBlock b = doc->begin(); b.isValid(); b = b.next()) {
        for (auto it = b.begin(); !it.atEnd(); ++it) {
            if (it.fragment().charFormat().isAnchor())
                out << it.fragment().charFormat().anchorHref();
        }
    }
    return out;
}

QPoint TestMainWindow::lastLogLink()
{
    auto *log = child<QPlainTextEdit>(u"log"_s);
    int position = -1;
    for (QTextBlock b = log->document()->begin(); b.isValid(); b = b.next()) {
        for (auto it = b.begin(); !it.atEnd(); ++it) {
            if (it.fragment().charFormat().isAnchor())
                position = it.fragment().position();
        }
    }
    if (position < 0)
        return {};
    QTextCursor c(log->document());
    c.setPosition(position + 2);
    log->setTextCursor(c);
    log->ensureCursorVisible();
    return log->cursorRect(c).center();
}

void TestMainWindow::connectLoopback()
{
    m_window->connection()->attachDevice(m_device);
}

void TestMainWindow::fillOpenSpoolForm()
{
    child<QComboBox>(u"brandCombo"_s)->setEditText(u"Acme"_s);
    typeIn(child<QComboBox>(u"typeCombo"_s), u"PLA"_s); // material follows: PLA+
    child<QLineEdit>(u"colorHex"_s)->setText(u"112233"_s);
}

QJsonObject TestMainWindow::sent()
{
    return QJsonDocument::fromJson(m_device->takeWritten()).object();
}

void TestMainWindow::feedReader(int limit)
{
    const qsizetype warnings = logText().count(u"older than this program"_s);
    const QByteArray n = QByteArray::number(limit);
    m_device->feed(R"({"status":"ready","device":"OmniSpool-ESP8266","fw":33,"proto":)" + QByteArray::number(SP_PROTOCOL_VERSION)
                   + R"(,"mcu":"ESP8266","cmds":["ping","scan","ntagread","ntagwrite","ntagprotect","ntagunprotect",)"
                   R"("ntaglock","select","mfcread","mfcwrite","raw","field","mfcwprobe"],)"
                   R"("readers":[{"chip":"MFRC522","ver":"92","rf":["14a"],"raw":["crc","bits","nocrc"]}],)"
                   R"("maxline":)" + n + R"(,"maxdata":)" + n + "}\n");
    QVERIFY(m_window->connection()->readerInfo().isSupported());
    QCOMPARE(logText().count(u"older than this program"_s), warnings);
}

void TestMainWindow::feedOldFirmware()
{
    const qsizetype warnings = logText().count(u"older than this program"_s);
    m_device->feed(R"({"status":"ready","device":"OmniSpool-ESP8266","fw":31,"proto":15,"mcu":"ESP8266",)"
                   R"("cmds":["ping","subscribe","scan","ntagread","select","mfcread","mfcwrite","cfgset"],)"
                   R"("readers":[],"maxline":300,"events":["progress"]})" "\n");
    QVERIFY(updateBoxShown() || logText().count(u"older than this program"_s) == warnings + 1); // the box or the log
}

void TestMainWindow::answerBambuRead(const QString &uid, const QJsonArray &blocks, QJsonObject first)
{
    if (first.isEmpty())
        first = sent();
    QCOMPARE(first.value(u"cmd"_s).toString(), u"select"_s);
    reply(first, {{u"status"_s, u"ok"_s}, {u"uid"_s, uid}, {u"type"_s, u"MIFARE_1K"_s}});
    for (int sector = 0; sector < 16; ++sector) {
        const QJsonObject cmd = sent();
        QCOMPARE(cmd.value(u"cmd"_s).toString(), u"mfcread"_s);
        QCOMPARE(cmd.value(u"block"_s).toInt(-1), sector * 4);
        QCOMPARE(cmd.value(u"uid"_s).toString(), uid);
        QString data;
        for (int b = 0; b < 4; ++b)
            data += blocks.at(sector * 4 + b).toString();
        reply(cmd, {{u"status"_s, u"ok"_s}, {u"data"_s, data}});
    }
}

void TestMainWindow::answerAmsCheck(bool writable)
{
    if (writable)
        answerNextMessageBox(QMessageBox::Ok);
    for (int key = 0; key < (writable ? 1 : 2); ++key) {
        const QJsonObject cmd = sent();
        QCOMPARE(cmd.value(u"cmd"_s).toString(), u"mfcwprobe"_s);
        QCOMPARE(cmd.value(u"keyb"_s).toBool(), key == 1);
        reply(cmd, {{u"status"_s, u"ok"_s}, {u"block"_s, 0}, {u"writable"_s, writable}});
    }
}

QList<QByteArray> TestMainWindow::answerAllLines(const std::function<QJsonObject(const QJsonObject &)> &tag)
{
    QList<QByteArray> lines;
    for (int guard = 0; guard < 500; ++guard) {
        const QByteArray line = m_device->takeWritten().trimmed();
        if (line.isEmpty())
            break;
        lines << line;
        m_device->feed(QJsonDocument(tag(QJsonDocument::fromJson(line).object()))
                           .toJson(QJsonDocument::Compact) + '\n');
    }
    return lines;
}

QByteArray TestMainWindow::hexDump(const QString &uid)
{
    QByteArray data;
    for (const QJsonValue &b : blocks("PLA", "PLA Basic"))
        data += QByteArray::fromHex(b.toString().toLatin1());
    QByteArray block0 = QByteArray::fromHex(uid.toLatin1());
    block0 += char(block0[0] ^ block0[1] ^ block0[2] ^ block0[3]); // BCC
    block0 += QByteArray::fromHex("0804006263646566676869");
    data.replace(0, 16, block0);
    // Valid access bits; key B as in bambuAmsCheckAfterClone
    const QList<QByteArray> keysA = BambuDump::deriveKeysA(QByteArray::fromHex(uid.toLatin1()));
    for (int s = 0; s < 16; ++s)
        data.replace((s * 4 + 3) * 16, 16, keysA.at(s) + QByteArray::fromHex("87878769B1B2B3B4B5B6"));
    return data;
}

void TestMainWindow::writeHexDumps()
{
    m_dumps.clear();
    for (const QString &uid : {u"0A0B0C0D"_s, u"1A2B3C4D"_s})
        m_dumps[Black] << dumpOf(uid, hexDump(uid));
    saveDumps(m_shippedDir, m_dumps);
    delete m_window;
    m_window = new MainWindow;
    m_device = new LoopbackDevice(m_window);
}

void TestMainWindow::reply(const QJsonObject &cmd, QJsonObject answer)
{
    answer.insert(u"id"_s, cmd.value(u"id"_s));
    m_device->feed(QJsonDocument(answer).toJson(QJsonDocument::Compact) + '\n');
}

void TestMainWindow::failTwice(const QJsonObject &cmd, const QJsonObject &answer)
{
    reply(cmd, answer);
    const QJsonObject again = sent();
    QCOMPARE(again.value(u"cmd"_s), cmd.value(u"cmd"_s));
    reply(again, answer);
}

void TestMainWindow::answerSelect(const char *uid, const char *type, const char *sak, const char *magic)
{
    const QJsonObject cmd = sent();
    QCOMPARE(cmd.value(u"cmd"_s).toString(), u"select"_s);
    m_cardUid = QLatin1StringView(uid);
    QJsonObject a{{u"status"_s, u"ok"_s}, {u"cmd"_s, u"select"_s}, {u"uid"_s, QLatin1StringView(uid)},
                  {u"atqa"_s, u"0004"_s}, {u"sak"_s, QLatin1StringView(sak)}, {u"type"_s, QLatin1StringView(type)}};
    if (magic)
        a.insert(u"magic"_s, QJsonDocument::fromJson(magic).array());
    reply(cmd, a);
}

// Magic card answers; returns next other command
QJsonObject TestMainWindow::answerMagicSteps(int *answered, QString cardUid)
{
    if (cardUid.isEmpty())
        cardUid = m_cardUid;
    *answered = 0;
    const QJsonObject bound = sent();
    if (bound.value(u"cmd"_s).toString() != u"select"_s)
        return {};
    reply(bound, {{u"status"_s, u"ok"_s}, {u"uid"_s, cardUid}});
    for (;;) {
        const QJsonObject cmd = sent();
        const QString name = cmd.value(u"cmd"_s).toString();
        if (name == u"field"_s) {
            reply(cmd, {{u"status"_s, u"ok"_s}, {u"on"_s, cmd.value(u"on"_s)}});
        } else if (name == u"raw"_s) {
            const bool gtu = cmd.value(u"data"_s).toString().startsWith(u"CF"_s);
            QJsonObject a{{u"status"_s, u"ok"_s}, {u"data"_s, gtu ? u"9000FD07"_s : u"0A"_s},
                          {u"bits"_s, gtu ? 0 : 4}};
            if (cmd.value(u"wupa"_s).toBool())
                a.insert(u"uid"_s, cardUid);
            if (cmd.value(u"data"_s).toString() == u"3000"_s) // block 0 and CRC_A
                a.insert(u"data"_s, cardUid.leftJustified(36, u'0'));
            reply(cmd, a);
        } else {
            return cmd;
        }
        ++*answered;
    }
}

// Fake tag answers; returns next other command
QJsonObject TestMainWindow::answerFake(FakeClassic &tag)
{
    for (;;) {
        const QJsonObject cmd = sent();
        const QString name = cmd.value(u"cmd"_s).toString();
        if (name != u"mfcread"_s && name != u"mfcwrite"_s && name != u"select"_s
            && name != u"mfcwprobe"_s)
            return cmd;
        m_device->feed(QJsonDocument(tag.handle(cmd)).toJson(QJsonDocument::Compact) + '\n');
    }
}

void TestMainWindow::answerCheck(FakeClassic &tag)
{
    answerCheck([&tag](const QJsonObject &c) { return tag.handle(c); });
}

void TestMainWindow::answerCheck(FakeNtag &tag)
{
    answerCheck([&tag](const QJsonObject &c) { return tag.handle(c); });
}

void TestMainWindow::answerCheck(const std::function<QJsonObject(const QJsonObject &)> &tag)
{
    // Runs while the check process is active
    const ProcessTracker *p = m_window->connection()->processes();
    for (int guard = 0; guard < 3000 && p->isActive() && p->name().endsWith(u"checking the tag"_s);
         ++guard) {
        const QJsonObject cmd = sent();
        if (cmd.isEmpty()) {
            QTest::qWait(1); // keychain answers later
            continue;
        }
        m_device->feed(QJsonDocument(tag(cmd)).toJson(QJsonDocument::Compact) + '\n');
    }
}

QString TestMainWindow::clonedUid() const
{
    const auto *cloner = m_window->findChild<BambuClone *>();
    return cloner ? cloner->result().dump.uid : QString();
}

void TestMainWindow::selectBambuVariant()
{
    auto *material = child<QComboBox>(u"bambuMaterial"_s);
    material->setCurrentIndex(material->findText(u"PLA"_s));
    pickVariant(u"PLA Basic / Black"_s);
}

void TestMainWindow::pickTile(ColorBoard *board, const QString &text)
{
    for (qsizetype i = 0; i < board->tiles().size(); ++i) {
        if (board->tiles().at(i).name.contains(text))
            return QTest::mouseClick(board, Qt::LeftButton, {}, board->tileRect(int(i)).center());
    }
    QFAIL(qPrintable(text));
}

void TestMainWindow::pickProduct(TigerTagTab *tab, const QString &text)
{
    auto *series = tab->findChild<QComboBox *>(u"tigerSeries"_s);
    auto *board = tab->findChild<ColorBoard *>();
    for (int i = 0; i < series->count(); ++i) {
        series->setCurrentIndex(i);
        for (const ColorBoard::Tile &tile : board->tiles()) {
            if (tile.name.contains(text))
                return pickTile(board, text);
        }
    }
    QFAIL(qPrintable(text));
}

void TestMainWindow::pickVariant(const QString &variant)
{
    const QStringList parts = variant.split(u" / "_s);
    auto *type = child<QComboBox>(u"bambuType"_s);
    type->setCurrentIndex(type->findText(parts.first()));
    pickTile(child<ColorBoard>(u"bambuBoard"_s), parts.last());
    QCOMPARE(this->variant(), variant);
}

void TestMainWindow::openFold(const QWidget *window, const QString &name)
{
    auto *fold = qobject_cast<ui::Fold *>(window->findChild<QAbstractButton *>(name)->parentWidget());
    QVERIFY2(fold, qPrintable(name));
    fold->setOpen(true);
    QVERIFY(fold->isOpen() && !fold->body()->isHidden());
    settle();
}

QScrollArea *TestMainWindow::scrollOf(const QWidget *field)
{
    for (QWidget *w = field->parentWidget(); w; w = w->parentWidget()) {
        if (auto *area = qobject_cast<QScrollArea *>(w))
            return area;
    }
    return nullptr;
}

void TestMainWindow::openLog()
{
    child<MessageLine>(u"messageLine"_s)->showHistory(true);
    settle();
}

QByteArray TestMainWindow::ntagLine(const char *type, const char *cc, int auth0,
                                    const QByteArray &data, const char *lock)
{
    const QString t = QString::fromLatin1(type);
    const int pages = t == "NTAG213"_L1 ? 45 : t == "NTAG215"_L1 ? 135 : 231;
    const QJsonObject o{{u"status"_s, u"ok"_s}, {u"uid"_s, u"04AABBCCDDEEFF"_s},
                        {u"type"_s, u"ULTRALIGHT_NTAG"_s}, {u"model"_s, t}, {u"pages"_s, pages},
                        {u"cc"_s, QString::fromLatin1(cc)}, {u"lock"_s, QString::fromLatin1(lock)},
                        {u"auth0"_s, auth0}, {u"access"_s, 0},
                        {u"data"_s, QString::fromLatin1(data.toHex().toUpper())}};
    return QJsonDocument(o).toJson(QJsonDocument::Compact) + '\n';
}

FakeNtag TestMainWindow::ntagFake(const char *type, const char *cc, int auth0,
                                  const QByteArray &data, const char *lock)
{
    FakeNtag tag(QString::fromLatin1(type));
    tag.uid = u"04AABBCCDDEEFF"_s;
    tag.cc = QByteArray::fromHex(cc);
    tag.auth0 = auth0;
    tag.data = data;
    tag.lock = QByteArray::fromHex(lock);
    return tag;
}

void TestMainWindow::passNtagCheck(FakeNtag &tag)
{
    answerCheck(tag);
    answerSelect("04AABBCCDDEEFF", "ULTRALIGHT_NTAG", "00", "[]");
}

QString TestMainWindow::dialogDuring(const std::function<void()> &action, const QString &button)
{
    QString text;
    QTimer::singleShot(0, [&text, button] {
        auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        if (!box)
            return;
        text = box->text();
        for (QAbstractButton *b : box->buttons()) {
            if (b->text() == button) {
                b->click();
                return;
            }
        }
        box->reject(); // unknown button: test fails on text
        text += u" [no button "_s + button + u']';
    });
    action();
    QCoreApplication::processEvents();
    return text;
}

QStringList TestMainWindow::namesDuring(const std::function<void()> &action,
                                        const QStringList &names, int waitMs)
{
    QStringList answers;
    for (const QString &name : names)
        answers << (name.isNull() ? u"cancel"_s : u"name:"_s + name);
    return dialogsDuring(action, answers, waitMs);
}

QStringList TestMainWindow::dialogsDuring(const std::function<void()> &action,
                                          QStringList answers, int waitMs)
{
    QStringList seen;
    QTimer poll; // fires in nested dialog loops too
    poll.setInterval(5);
    QPointer<QWidget> pressed; // macOS: a key closes it later
    QDeadlineTimer closes;
    QObject::connect(&poll, &QTimer::timeout, [&] {
        QWidget *modal = QApplication::activeModalWidget();
        if (!modal || !modal->isVisible() || (modal == pressed && !closes.hasExpired()))
            return;
        if (!onScreen(modal))
            seen << u"[too large] "_s + sizeText(modal);
        // The desktop's own dialog on a real screen
        const QString cut = qobject_cast<QFileDialog *>(modal) ? QString() : cutText(modal);
        if (!cut.isEmpty())
            seen << u"[cut] %1: %2"_s.arg(sizeText(modal), cut);
        const QString answer = answers.isEmpty() ? u"cancel"_s : answers.takeFirst();
        if (answer.startsWith(u"key:"_s)) {
            if (auto *input = qobject_cast<QInputDialog *>(modal))
                seen << input->labelText() + u" ["_s + input->textValue() + u']';
            else if (auto *box = qobject_cast<QMessageBox *>(modal))
                seen << box->text();
#ifdef Q_OS_MACOS
            pressed = modal;
            closes.setRemainingTime(1000);
#endif
            QTest::keyClick(modal, answer == u"key:Escape"_s ? Qt::Key_Escape : Qt::Key_Return);
        } else if (auto *file = qobject_cast<QFileDialog *>(modal); file && answer.startsWith(u"file:"_s)) {
            file->findChild<QLineEdit *>(u"fileNameEdit"_s)->setText(answer.mid(5));
            QMetaObject::invokeMethod(file, "accept");
        } else if (auto *input = qobject_cast<QInputDialog *>(modal)) {
            seen << input->labelText() + u" ["_s + input->textValue() + u']';
            if (answer.startsWith(u"name:"_s)) {
                input->setTextValue(answer.mid(5));
                input->accept();
            } else {
                input->reject();
            }
        } else if (auto *box = qobject_cast<QMessageBox *>(modal)) {
            seen << box->text();
            QAbstractButton *hit = nullptr;
            for (QAbstractButton *b : box->buttons()) {
                if (b->text() == answer)
                    hit = b;
            }
            if (hit)
                hit->click();
            else
                box->reject();
        } else if (auto *dialog = qobject_cast<QDialog *>(modal)) {
            seen << u"[dialog "_s + dialog->windowTitle() + u']';
            dialog->reject();
        }
    });
    poll.start();
    if (action)
        action();
    if (waitMs > 0)
        QTest::qWait(waitMs);
    QCoreApplication::processEvents();
    return seen;
}

QString TestMainWindow::said(const char *context, const char *text)
{
    static const QRegularExpression placeholder(u"%\\d"_s);
    QString longest;
    for (const QString &part : QCoreApplication::translate(context, text).split(placeholder)) {
        if (part.size() > longest.size())
            longest = part;
    }
    return longest;
}

void TestMainWindow::opens(const char *name, const std::function<void()> &action, const QStringList &answers,
                           const QString &expected)
{
    const QStringList dialogs = dialogsDuring(action, answers, 50);
    QVERIFY2(!dialogs.isEmpty(), name);
    for (const QString &text : dialogs)
        QVERIFY2(!text.startsWith(u"[too large]"_s) && !text.startsWith(u"[cut]"_s),
                 qPrintable(QLatin1StringView(name) + u' ' + text));
    QString last = dialogs.last();
    QVERIFY2(last.remove(QChar(0x200B)).contains(expected), qPrintable(QLatin1StringView(name) + u' ' + last));
}

void TestMainWindow::asks(const char *name, const QString &button, const QString &expected,
                          const std::function<QJsonObject(const QJsonObject &)> &tag)
{
    QTimer pump;
    pump.setInterval(1);
    connect(&pump, &QTimer::timeout, this, [&] { answerAllLines(tag); });
    pump.start();
    opens(name, [&] {
        child<QPushButton>(button)->click();
        QVERIFY2(QTest::qWaitFor([this] { return !m_window->connection()->isTaskRunning(); }, 20000), name);
    }, {}, expected);
}

bool TestMainWindow::typeKeys(QWidget *widget, const QString &text)
{
    QWidget *window = widget->window();
    if (!window->isActiveWindow()) { // as after a dialog
        window->activateWindow();
        if (!QTest::qWaitForWindowActive(window))
            return false;
    }
    widget->setFocus();
    if (!QTest::qWaitFor([widget] { return widget->hasFocus(); }))
        return false;
    if (auto *edit = qobject_cast<QLineEdit *>(widget))
        edit->selectAll();
    QTest::keyClicks(widget, text);
    return true;
}

void TestMainWindow::connectReader()
{
    connectLoopback();
    feedReader();
    m_device->takeWritten();
}

void TestMainWindow::noTag()
{
    reply(sent(), {{u"status"_s, u"error"_s}, {u"code"_s, u"no_tag"_s},
                   {u"message"_s, u"No tag detected"_s}});
}

std::function<QJsonObject(const QJsonObject &)> TestMainWindow::failing(const char *code)
{
    return [code](const QJsonObject &cmd) {
        return QJsonObject{{u"id"_s, cmd.value(u"id"_s)}, {u"status"_s, u"error"_s},
                           {u"code"_s, QLatin1StringView(code)}, {u"message"_s, QLatin1StringView(code)}};
    };
}

QString TestMainWindow::lineMark() const
{
    return child<MessageLine>(u"messageLine"_s)
        ->findChildren<QWidget *>(Qt::FindDirectChildrenOnly).first()->accessibleName();
}

QStringList TestMainWindow::readerActions()
{
    return {u"openSpoolWrite"_s, u"openSpoolRead"_s, u"removeProtection"_s, u"bambuRead"_s,
            u"bambuClone"_s, u"bambuAmsCheck"_s, u"spoolmanUnlink"_s, u"spoolmanFind"_s,
            u"scanButton"_s, u"analyseButton"_s, u"ntagButton"_s,
            u"resetTagButton"_s, u"cloneReadButton"_s, u"cloneWriteButton"_s, u"nfcVReadButton"_s,
            u"nfcVWriteButton"_s, u"consoleSend"_s, u"optWrite"_s,
            u"optRead"_s, u"opt_removeProtection"_s, u"tigerWrite"_s, u"tigerRead"_s};
}

void TestMainWindow::fillActionInputs()
{
    selectBambuVariant();
    child<QLineEdit>(u"nfcVHex"_s)->setText(u"01 02 03 04"_s);
    // Without a password there is none to remove
    child<NtagProtectionBox>(u"protectionBox"_s)
        ->addSessionPassword({u"Temp"_s, QByteArray::fromHex("11223344"), QByteArray::fromHex("AABB")});
}

void TestMainWindow::reactivate()
{
    m_window->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
}

void TestMainWindow::reveal(QWidget *widget)
{
    for (QWidget *w = widget; w && w->parentWidget(); w = w->parentWidget()) {
        auto *stack = qobject_cast<QStackedWidget *>(w->parentWidget());
        if (!stack)
            continue;
        stack->setCurrentWidget(w);
    }
}

void TestMainWindow::showWindow(int tab)
{
    m_window->showPage(MainWindow::Page(tab));
    m_window->show();
    QVERIFY(QTest::qWaitForWindowActive(m_window));
}

void TestMainWindow::pick(QComboBox *combo, const QString &text)
{
    combo->setCurrentIndex(combo->findText(text));
    emit combo->activated(combo->currentIndex());
}

void TestMainWindow::typeIn(QComboBox *combo, const QString &text)
{
    combo->setEditText(text);
    emit combo->lineEdit()->editingFinished();
}

void TestMainWindow::answerNextMessageBox(QMessageBox::StandardButton button)
{
    // Answers the modal dialog in its event loop
    QTimer::singleShot(0, [button] {
        auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        if (!box)
            return answerNextMessageBox(button);
        if (QAbstractButton *standard = box->button(button))
            return standard->click();
        // Final steps: own button behind a tick
        if (button != QMessageBox::Yes)
            return box->reject();
        if (box->checkBox())
            box->checkBox()->setChecked(true);
        for (QAbstractButton *b : box->buttons()) {
            if (box->buttonRole(b) == QMessageBox::AcceptRole)
                return b->click();
        }
        box->reject();
    });
}

// Button text, or "file:<path>" for QFileDialog
void TestMainWindow::answerDialogs(QStringList steps)
{
    if (steps.isEmpty())
        return;
    QTimer::singleShot(0, [steps]() mutable {
        QWidget *modal = QApplication::activeModalWidget();
        const QString step = steps.first();
        if (step.startsWith(u"check:"_s)) {
            auto *box = qobject_cast<QMessageBox *>(modal);
            if (!box)
                return answerDialogs(steps);
            if (box->checkBox() && box->checkBox()->text() == step.mid(6))
                box->checkBox()->setChecked(true);
        } else if (step.startsWith(u"file:"_s)) {
            auto *dialog = qobject_cast<QFileDialog *>(modal);
            if (!dialog)
                return answerDialogs(steps);
            dialog->selectFile(step.mid(5));
            QMetaObject::invokeMethod(dialog, "accept");
        } else {
            auto *box = qobject_cast<QMessageBox *>(modal);
            if (!box)
                return answerDialogs(steps);
            QAbstractButton *hit = nullptr;
            for (QAbstractButton *b : box->buttons()) {
                if (b->text() == step)
                    hit = b;
            }
            // Missing or disabled: cancel
            if (!hit || !hit->isEnabled()) {
                box->reject();
                return;
            }
            hit->click();
        }
        steps.removeFirst();
        answerDialogs(steps);
    });
}

// Fake esptool, shipped firmware v14, no real port
void TestMainWindow::prepareFlash(const QTemporaryDir &dir)
{
    QFile bin(dir.filePath(u"OmniSpool-esp8266_d1mini.bin"_s));
    QVERIFY(bin.open(QIODevice::WriteOnly));
    bin.write(QByteArray(16, '\xE9'));
    QFile json(dir.filePath(u"OmniSpool-esp8266_d1mini.json"_s));
    QVERIFY(json.open(QIODevice::WriteOnly));
    json.write(R"({"mcu":"esp8266_d1mini","fw":14,"proto":)" + QByteArray::number(SP_PROTOCOL_VERSION)
               + "}");
    qputenv("OMNISPOOL_FIRMWARE_DIR", QDir::toNativeSeparators(dir.path()).toUtf8());
    qputenv("OMNISPOOL_ESPTOOL", FAKE_ESPTOOL);
    qputenv("FAKE_ESPTOOL_ARGS", QDir::toNativeSeparators(dir.filePath(u"args.txt"_s)).toUtf8());
    qunsetenv("FAKE_ESPTOOL_MODE");
    auto *port = child<QComboBox>(u"portCombo"_s);
    port->clear();
    port->addItem(u"OMNISPOOL_TEST_NO_PORT"_s, u"OMNISPOOL_TEST_NO_PORT"_s);
}

void TestMainWindow::shipFirmware(const QTemporaryDir &dir, const QString &mcu, int fw, int proto)
{
    QFile bin(dir.filePath(u"OmniSpool-%1.bin"_s.arg(mcu)));
    QVERIFY(bin.open(QIODevice::WriteOnly));
    bin.write(QByteArray(16, '\xE9'));
    QFile json(dir.filePath(u"OmniSpool-%1.json"_s.arg(mcu)));
    QVERIFY(json.open(QIODevice::WriteOnly));
    json.write(QJsonDocument(QJsonObject{{u"mcu"_s, mcu}, {u"fw"_s, fw}, {u"proto"_s, proto}})
                   .toJson());
}

QStringList TestMainWindow::flashArgs(const QTemporaryDir &dir)
{
    QFile f(dir.filePath(u"args.txt"_s));
    return f.open(QIODevice::ReadOnly)
               ? QString::fromUtf8(f.readAll()).split(u'\n', Qt::SkipEmptyParts)
               : QStringList();
}

// Closed boxes linger until deleteLater runs
bool TestMainWindow::updateBoxShown() const
{
    for (const QMessageBox *box : m_window->findChildren<QMessageBox *>(u"updateNeededBox"_s)) {
        if (box->isVisible())
            return true;
    }
    return false;
}

bool TestMainWindow::answerUpdateBox(const QString &button)
{
    for (QMessageBox *box : m_window->findChildren<QMessageBox *>(u"updateNeededBox"_s)) {
        if (!box->isVisible())
            continue;
        for (QAbstractButton *b : box->buttons()) {
            if (b->text() == button) {
                b->click();
                return true;
            }
        }
    }
    return false;
}

void TestMainWindow::pageOrder()
{
    auto *bar = child<SideBar>(u"sideBar"_s);
    QStringList names;
    for (const int page : bar->pages()) {
        QAbstractButton *button = bar->findChild<QButtonGroup *>()->button(page);
        names << button->text();
        // Each opens its own page
        button->click();
        QCOMPARE(child<QStackedWidget>(u"pages"_s)->currentIndex(), page);
        QVERIFY(button->isChecked());
    }
    QCOMPARE(names, (QStringList{u"Spoolman"_s, u"OpenSpool"_s, u"OpenPrintTag"_s, u"TigerTag"_s, u"Bambu Lab"_s,
                                 u"Tools"_s, u"Settings"_s, u"Not connected"_s}));
    QCOMPARE(child<QStackedWidget>(u"pages"_s)->count(), names.size());
    // By keyboard, in both directions
    showPage(MainWindow::Page::Reader);
    QTest::keySequence(m_window, QKeySequence(QKeySequence::NextChild));
    QCOMPARE(bar->current(), int(MainWindow::Page::Spoolman));
    QTest::keySequence(m_window, QKeySequence(QKeySequence::PreviousChild));
    QCOMPARE(bar->current(), int(MainWindow::Page::Reader));
    QCOMPARE(m_window->windowTitle(), u"OmniSpool 0.0.1"_s);
}

void TestMainWindow::readerOnItsPage()
{
    auto *panel = child<ReaderPanel>(u"readerPanel"_s);
    for (const QString &name : {u"mcuSearch"_s, u"vendorCombo"_s, u"mcuCombo"_s, u"transportCombo"_s, u"portCombo"_s,
                                u"readerCombo"_s, u"pinsBox"_s, u"flashButton"_s,
                                u"connectButton"_s})
        QVERIFY2(panel->isAncestorOf(child<QWidget>(name)), qPrintable(name));
    QVERIFY(m_window->findChild<DiagnosticsTab *>()->isAncestorOf(child<QPushButton>(u"scanButton"_s)));
}

void TestMainWindow::vendorListFiltersChips()
{
    const auto enabled = [](QComboBox *combo, const QString &id) {
        const int idx = combo->findData(id);
        return idx >= 0 && (combo->model()->flags(combo->model()->index(idx, 0))
                            & Qt::ItemIsEnabled);
    };
    auto *vendor = child<QComboBox>(u"vendorCombo"_s);
    auto *mcu = child<QComboBox>(u"mcuCombo"_s);
    auto *view = qobject_cast<QListView *>(mcu->view());
    QVERIFY(view);
    // Makers with firmware
    QCOMPARE(vendor->count(), 3);
    QCOMPARE(vendor->itemText(0), u"Espressif"_s);
    QCOMPARE(vendor->itemText(1), u"Raspberry Pi"_s);
    QCOMPARE(vendor->itemText(2), u"Arduino"_s);
    for (const QString &id : {u"espressif"_s, u"raspberrypi"_s, u"arduino"_s})
        QVERIFY2(enabled(vendor, id), qPrintable(id));

    // Default: ESP8266, only Espressif chips shown
    QCOMPARE(mcu->currentData().toString(), u"esp8266_d1mini"_s);
    QCOMPARE(vendor->currentData().toString(), u"espressif"_s);
    QVERIFY(!view->isRowHidden(mcu->findData(u"esp32s3"_s)));
    for (const QString &id : {u"rp2040"_s, u"rp2350"_s, u"avr"_s, u"ra4m1"_s, u"ra4m1_wifi"_s})
        QVERIFY2(view->isRowHidden(mcu->findData(id)), qPrintable(id));

    // Another maker: its first chip
    vendor->setCurrentIndex(vendor->findData(u"raspberrypi"_s));
    QCOMPARE(mcu->currentData().toString(), u"rp2040"_s);
    QVERIFY(view->isRowHidden(mcu->findData(u"esp8266_d1mini"_s)));
    QVERIFY(!view->isRowHidden(mcu->findData(u"rp2350"_s)));
    QCOMPARE(QSettings().value(u"reader/mcu"_s).toString(), u"rp2040"_s);
    // A chip selects its maker
    mcu->setCurrentIndex(mcu->findData(u"esp32c3"_s));
    QCOMPARE(vendor->currentData().toString(), u"espressif"_s);
    QVERIFY(view->isRowHidden(mcu->findData(u"rp2040"_s)));
    // Same maker again: the chip stays
    vendor->setCurrentIndex(vendor->findData(u"espressif"_s));
    QCOMPARE(mcu->currentData().toString(), u"esp32c3"_s);

    // Restart: saved chip and its maker
    delete m_window;
    m_window = new MainWindow;
    m_device = new LoopbackDevice(m_window);
    QCOMPARE(child<QComboBox>(u"mcuCombo"_s)->currentData().toString(), u"esp32c3"_s);
    QCOMPARE(child<QComboBox>(u"vendorCombo"_s)->currentData().toString(), u"espressif"_s);
}

void TestMainWindow::mcuFollowsReader()
{
    auto *vendor = child<QComboBox>(u"vendorCombo"_s);
    auto *mcu = child<QComboBox>(u"mcuCombo"_s);
    QCOMPARE(mcu->currentData().toString(), u"esp8266_d1mini"_s);
    connectLoopback();
    QVERIFY(!vendor->isEnabled());
    QVERIFY(!mcu->isEnabled());
    // Reported chip: both lists follow
    m_device->feed(R"({"status":"ready","device":"OmniSpool-ESP32-S3","fw":32,"proto":16,"mcu":"ESP32-S3"})" "\n");
    QCOMPARE(mcu->currentData().toString(), u"esp32s3"_s);
    QCOMPARE(vendor->currentData().toString(), u"espressif"_s);
    m_device->feed(R"({"status":"ready","device":"OmniSpool-RP2040","fw":32,"proto":16,"mcu":"RP2040"})" "\n");
    QCOMPARE(mcu->currentData().toString(), u"rp2040"_s);
    QCOMPARE(vendor->currentData().toString(), u"raspberrypi"_s);
    QCOMPARE(QSettings().value(u"reader/mcu"_s).toString(), u"rp2040"_s);

    // Same, unknown or no chip: unchanged
    const char *keep[] = {
        R"({"status":"ready","device":"OmniSpool-RP2040","fw":32,"proto":16,"mcu":"RP2040"})",
        R"({"status":"ready","device":"X","fw":32,"proto":16,"mcu":"XYZ"})",
        R"({"status":"ready","device":"X","fw":32,"proto":16,"mcu":""})",
        R"({"status":"ready","device":"X","fw":32,"proto":16,"mcu":5})",
        R"({"status":"ready","device":"OmniSpool-ESP8266","fw":10,"proto":2})",
    };
    for (const char *line : keep) {
        m_device->feed(QByteArray(line) + '\n');
        QVERIFY2(mcu->currentData().toString() == u"rp2040"_s, line);
        QVERIFY2(vendor->currentData().toString() == u"raspberrypi"_s, line);
    }

    // Arduino chips; Uno R4 without USB IDs: Minima
    m_device->feed(R"({"status":"ready","device":"OmniSpool-AVR","fw":32,"proto":16,"mcu":"ATMEGA328P"})" "\n");
    QCOMPARE(mcu->currentData().toString(), u"avr"_s);
    QCOMPARE(vendor->currentData().toString(), u"arduino"_s);
    m_device->feed(R"({"status":"ready","device":"OmniSpool-RA4M1","fw":32,"proto":16,"mcu":"RA4M1"})" "\n");
    QCOMPARE(mcu->currentData().toString(), u"ra4m1"_s);
    QCOMPARE(vendor->currentData().toString(), u"arduino"_s);
    // Board image: the board, not the chip
    m_device->feed(R"({"status":"ready","device":"OmniSpool-ESP32-S3","fw":1001,"proto":19,"mcu":"ESP32-S3",)"
                   R"("board":"esp32s3_lcdwiki_es3c40p"})" "\n");
    QCOMPARE(mcu->currentData().toString(), u"esp32s3_lcdwiki_es3c40p"_s);
    QCOMPARE(vendor->currentData().toString(), u"espressif"_s);
    m_device->feed(R"({"status":"ready","device":"OmniSpool-ESP32-S3","fw":38,"proto":19,"mcu":"ESP32-S3"})" "\n");
    QCOMPARE(mcu->currentData().toString(), u"esp32s3"_s);

    // The ping answer counts as well
    m_window->connection()->scheduleGreeting(0);
    QTRY_VERIFY(m_window->connection()->isBusy());
    m_device->takeWritten();
    m_device->feedReply(R"({"status":"ok","device":"OmniSpool-ESP8266","fw":32,"proto":16,"mcu":"ESP8266"})" "\n");
    QCOMPARE(mcu->currentData().toString(), u"esp8266_d1mini"_s);
    QCOMPARE(vendor->currentData().toString(), u"espressif"_s);

    // After disconnecting the lists are free again
    m_window->connection()->close();
    QVERIFY(vendor->isEnabled());
    QVERIFY(mcu->isEnabled());
}

void TestMainWindow::mcuSearch()
{
    auto *search = child<QLineEdit>(u"mcuSearch"_s);
    auto *mcu = child<QComboBox>(u"mcuCombo"_s);
    auto *vendor = child<QComboBox>(u"vendorCombo"_s);
    QCompleter *completer = search->completer();
    QVERIFY(completer);
    const auto found = [completer](const QString &text) {
        completer->setCompletionPrefix(text);
        QStringList out;
        for (int i = 0; i < completer->completionCount(); ++i) {
            completer->setCurrentRow(i);
            out << completer->currentCompletion();
        }
        return out;
    };
    // Boards, chips and makers, any case
    QCOMPARE(found(u"uno"_s),
             (QStringList{u"ATmega328P (Arduino Uno / Nano) \u00b7 Arduino"_s,
                          u"RA4M1 (Arduino Uno R4 Minima) \u00b7 Arduino"_s,
                          u"RA4M1 (Arduino Uno R4 WiFi) \u00b7 Arduino"_s}));
    QCOMPARE(found(u"D1 MINI"_s), QStringList{u"ESP8266 (NodeMCU / D1 mini) \u00b7 Espressif"_s});
    QCOMPARE(found(u"nodemcu"_s), QStringList{u"ESP8266 (NodeMCU / D1 mini) \u00b7 Espressif"_s});
    QCOMPARE(found(u"pico 2"_s), QStringList{u"RP2350 (Pico 2 / Pico 2 W) \u00b7 Raspberry Pi"_s});
    QCOMPARE(found(u"raspberry"_s).size(), 8); // Pico, Pico 2, six toolhead boards
    QCOMPARE(found(u"esp32-s"_s).size(), 4); // S2, S3, S31, ES3C40P
    QCOMPARE(found(u"es3c40p"_s), QStringList{u"ESP32-S3 (LCDWIKI ES3C40P) \u00b7 Espressif"_s});
    QCOMPARE(found(u"lcdwiki"_s).size(), 1);
    QVERIFY(found(u"xyz"_s).isEmpty());
    // Words apart, in any order
    const QString nano = u"ATmega328P (Arduino Uno / Nano) \u00b7 Arduino"_s;
    const QString every = u"ATmega4809 (Arduino Nano Every) \u00b7 Arduino"_s;
    QCOMPARE(found(u"Arduino Nano"_s), (QStringList{nano, every}));
    QCOMPARE(found(u" nano  arduino "_s), (QStringList{nano, every}));
    QCOMPARE(found(u"nano every"_s), QStringList{every});
    QCOMPARE(found(u"MKS THR42"_s), QStringList{u"RP2040 (MKS THR36 / THR42) \u00b7 Raspberry Pi"_s});
    QCOMPARE(found(u"mellow sb2040"_s).size(), 2);
    QCOMPARE(found(u"ESP32 S3"_s).size(), 3); // S3, S31, ES3C40P
    QCOMPARE(found(u"2040 pico"_s), QStringList{u"RP2040 (Pico / Pico W) \u00b7 Raspberry Pi"_s});
    for (const QString &none : {u"arduino xyz"_s, u"nano esp32"_s, u"(["_s, u".*"_s})
        QVERIFY2(found(none).isEmpty(), qPrintable(none));

    // Choosing sets maker and chip, clears the field
    search->setText(u"pico 2"_s);
    completer->setCompletionPrefix(u"pico 2"_s);
    emit completer->activated(completer->completionModel()->index(0, 0));
    QCOMPARE(mcu->currentData().toString(), u"rp2350"_s);
    QCOMPARE(vendor->currentData().toString(), u"raspberrypi"_s);
    QTRY_VERIFY(search->text().isEmpty());
    // Arduino board of another maker
    completer->setCompletionPrefix(u"leonardo"_s);
    QCOMPARE(completer->completionCount(), 1);
    const QModelIndex leonardo = completer->completionModel()->index(0, 0);
    QVERIFY(leonardo.flags() & Qt::ItemIsEnabled);
    emit completer->activated(leonardo);
    QCOMPARE(mcu->currentData().toString(), u"atmega32u4"_s);
    QCOMPARE(vendor->currentData().toString(), u"arduino"_s);
    mcu->setCurrentIndex(mcu->findData(u"rp2350"_s));

    // Locked while connected
    connectLoopback();
    QVERIFY(!search->isEnabled());
    completer->setCompletionPrefix(u"d1"_s);
    emit completer->activated(completer->completionModel()->index(0, 0));
    QCOMPARE(mcu->currentData().toString(), u"rp2350"_s);
    m_window->connection()->close();
    QVERIFY(search->isEnabled());
}

// Enter: the exact name or the only match
void TestMainWindow::mcuSearchByKeyboard()
{
    showPage(MainWindow::Page::Reader);
    auto *search = child<QLineEdit>(u"mcuSearch"_s);
    auto *mcu = child<QComboBox>(u"mcuCombo"_s);
    const QString before = mcu->currentData().toString();
    for (const QString &text : {u"uno"_s, u"xyz"_s, u"ESP32-S"_s}) {
        QVERIFY(typeKeys(search, text));
        QTest::keyClick(search, Qt::Key_Return);
        QCoreApplication::processEvents();
        QCOMPARE(mcu->currentData().toString(), before);
        QCOMPARE(search->text(), text);
        search->completer()->popup()->hide();
    }
    QVERIFY(typeKeys(search, u"leonardo"_s));
    QTest::keyClick(search, Qt::Key_Return);
    QCOMPARE(mcu->currentData().toString(), u"atmega32u4"_s);
    QTRY_VERIFY(search->text().isEmpty());
    // Others hold the name, too
    for (const auto &[text, id] : {std::pair{u" esp32-s3 "_s, u"esp32s3"_s}, {u"ESP32"_s, u"esp32"_s}}) {
        QVERIFY(typeKeys(search, text));
        QVERIFY(search->completer()->completionCount() > 1);
        QTest::keyClick(search, Qt::Key_Return);
        QCOMPARE(mcu->currentData().toString(), id);
        QTRY_VERIFY(search->text().isEmpty());
    }
    // Empty again: the last match does not count
    mcu->setCurrentIndex(mcu->findData(before));
    QTest::keyClick(search, Qt::Key_Return);
    QCOMPARE(mcu->currentData().toString(), before);
}

void TestMainWindow::plannedEntriesDisabled()
{
    const auto enabled = [](QComboBox *combo, const QString &id) {
        const int idx = combo->findData(id);
        return idx >= 0 && (combo->model()->flags(combo->model()->index(idx, 0))
                            & Qt::ItemIsEnabled);
    };
    auto *mcu = child<QComboBox>(u"mcuCombo"_s);
    QCOMPARE(mcu->currentData().toString(), u"esp8266_d1mini"_s);
    QVERIFY(enabled(mcu, u"esp8266_d1mini"_s));
    // Tested with a reader and tags, docs/test-status.md
    const QStringList tested{u"esp8266_d1mini"_s, u"esp32"_s, u"esp32s3"_s, u"rp2040"_s,
                             u"esp32s3_lcdwiki_es3c40p"_s, u"avr"_s};
    const QStringList experimental{u"esp32s2"_s, u"esp32c3"_s,
                                   u"esp32c5"_s, u"esp32c6"_s, u"esp32h2"_s, u"esp32p4"_s,
                                   u"esp32s31"_s, u"rp2350"_s, u"atmega2560"_s,
                                   u"atmega32u4"_s, u"atmega4809"_s,
                                   u"ra4m1"_s, u"ra4m1_wifi"_s};
    for (const QString &id : tested + experimental)
        QVERIFY2(enabled(mcu, id), qPrintable(id));
    QCOMPARE(mcu->findData(u"picow"_s), -1); // one entry per chip
    // All others: experimental, with a tooltip
    for (const QString &id : experimental) {
        const int idx = mcu->findData(id);
        QVERIFY2(mcu->itemText(idx).endsWith(u" (experimental)"_s), qPrintable(id));
        QVERIFY2(mcu->itemData(idx, Qt::ToolTipRole).toString().contains(u"not tested on hardware"_s),
                 qPrintable(id));
    }
    QCOMPARE(mcu->itemText(mcu->findData(u"esp32s3"_s)), u"ESP32-S3"_s);
    QCOMPARE(mcu->itemText(mcu->findData(u"esp32s3_lcdwiki_es3c40p"_s)),
             u"ESP32-S3 (LCDWIKI ES3C40P)"_s);
    QCOMPARE(mcu->itemText(mcu->findData(u"rp2040"_s)), u"RP2040 (Pico / Pico W)"_s);
    QCOMPARE(mcu->itemText(mcu->findData(u"rp2350"_s)),
             u"RP2350 (Pico 2 / Pico 2 W) (experimental)"_s);
    QCOMPARE(mcu->itemText(mcu->findData(u"ra4m1_wifi"_s)),
             u"RA4M1 (Arduino Uno R4 WiFi) (experimental)"_s);
    for (const QString &id : tested) {
        const int idx = mcu->findData(id);
        QVERIFY2(!mcu->itemText(idx).contains(u"experimental"_s), qPrintable(id));
        QVERIFY2(mcu->itemData(idx, Qt::ToolTipRole).isNull(), qPrintable(id));
    }
    QCOMPARE(mcu->itemText(mcu->findData(u"esp8266_d1mini"_s)), u"ESP8266"_s);

    auto *reader = child<QComboBox>(u"readerCombo"_s);
    QVERIFY(enabled(reader, u"rc522"_s));
    QVERIFY(!reader->itemText(reader->findData(u"rc522"_s)).contains(u"experimental"_s));
    QVERIFY(enabled(reader, u"pn532"_s));
    QCOMPARE(reader->itemText(reader->findData(u"pn532"_s)), u"PN532"_s);
    QVERIFY(reader->itemText(reader->findData(u"rfid2"_s)).contains(u"experimental"_s));
    QVERIFY(reader->itemData(reader->findData(u"rfid2"_s), Qt::ToolTipRole)
                .toString()
                .contains(u"not tested on hardware"_s));
    QVERIFY(enabled(reader, u"clrc663"_s));
    QCOMPARE(reader->itemText(reader->findData(u"clrc663"_s)), u"CLRC663 / MFRC630"_s);
    QVERIFY(enabled(reader, u"pn5180"_s));
    QCOMPARE(reader->itemText(reader->findData(u"pn5180"_s)), u"PN5180 (experimental)"_s);
    QVERIFY(enabled(reader, u"pn7150"_s));
    QCOMPARE(reader->itemText(reader->findData(u"pn7150"_s)), u"PN7150 (experimental)"_s);
    QVERIFY(enabled(reader, u"pn7160"_s));
    QCOMPARE(reader->itemText(reader->findData(u"pn7160"_s)), u"PN7160 / PN7161 (experimental)"_s);
    QVERIFY(enabled(reader, u"st25r3916"_s));
    QCOMPARE(reader->itemText(reader->findData(u"st25r3916"_s)),
             u"ST25R3916 / ST25R3916B (experimental)"_s);
    for (int i = 0; i < reader->count(); ++i)
        QVERIFY2(enabled(reader, reader->itemData(i).toString()), qPrintable(reader->itemText(i)));

    auto *transport = child<QComboBox>(u"transportCombo"_s);
    QVERIFY(enabled(transport, u"usb"_s));
    QVERIFY(enabled(transport, u"wifi"_s));
    QCOMPARE(transport->count(), 2);
}

void TestMainWindow::defaultPinsAndBootPinNotes()
{
    auto *panel = child<ReaderPanel>(u"readerPanel"_s);
    QCOMPARE(panel->pinGpio(u"SDA / SS"_s), 15);
    QCOMPARE(panel->pinGpio(u"RST"_s), 0);
    QCOMPARE(panel->pinGpio(u"SCK"_s), 14);
    QCOMPARE(child<QComboBox>(u"pin_SDA / SS"_s)->currentText(), u"D8 (GPIO15)"_s);
    const QString note = panel->pinNote();
    QVERIFY2(note.isEmpty(), qPrintable(note)); // the usual module fits these boot pins
    auto *sda = child<QComboBox>(u"pin_SDA / SS"_s);
    sda->setCurrentIndex(sda->findData(2));
    QVERIFY(panel->pinNote().contains(u"D4 (GPIO2) is a boot pin and must be HIGH at power-up."_s));
    sda->setCurrentIndex(sda->findData(15));
    // Fixed SPI pins are not offered
    QCOMPARE(child<QComboBox>(u"pin_RST"_s)->findData(14), -1);
}

void TestMainWindow::avrPinNote_data()
{
    QTest::addColumn<QString>("mcu");
    QTest::addColumn<QString>("pins"); // empty: pins can be chosen
    QTest::newRow("Uno, Nano") << u"avr"_s << u"D10 D9"_s;
    QTest::newRow("Mega") << u"atmega2560"_s << u"D53 D5"_s;
    QTest::newRow("Leonardo") << u"atmega32u4"_s << u"D10 D9"_s;
    QTest::newRow("Nano Every") << u"atmega4809"_s << u"D10 D9"_s;
    for (const char *id : {"esp8266_d1mini", "esp32", "rp2040", "ra4m1", "rp2040_mks_thr"})
        QTest::newRow(id) << QString::fromLatin1(id) << QString();
}

void TestMainWindow::avrPinNote()
{
    QFETCH(QString, mcu);
    QFETCH(QString, pins);
    auto *combo = child<QComboBox>(u"mcuCombo"_s);
    QVERIFY(combo->findData(mcu) >= 0);
    combo->setCurrentIndex(combo->findData(mcu));
    auto *panel = child<ReaderPanel>(u"readerPanel"_s);
    // Fixed pins: plain text, nothing to choose
    QCOMPARE(panel->findChild<QComboBox *>(u"pin_SDA / SS"_s) != nullptr, pins.isEmpty());
    QCOMPARE(panel->findChild<QComboBox *>(u"pin_RST"_s) != nullptr, pins.isEmpty());
    QCOMPARE(child<QWidget>(u"pinsBox"_s)->isHidden(), !pins.isEmpty());
    QStringList texts;
    for (const WiringView::Wire &wire : child<WiringView>(u"wiring"_s)->wires())
        texts << wire.pin;
    for (const QString &pin : pins.split(u' ', Qt::SkipEmptyParts))
        QVERIFY2(texts.contains(pin), qPrintable(texts.join(u'|')));
}

void TestMainWindow::openSpoolFormFits_data()
{
    QTest::addColumn<bool>("german");
    QTest::addColumn<int>("height"); // 0: as opened
    QTest::addColumn<QString>("form");
    for (const bool de : {false, true}) {
        for (const int height : {0, 1, 1000}) {
            for (const char *form : {"empty", "valid", "all errors"}) {
                QTest::addRow("%s, %d, %s", de ? "de" : "en", height, form)
                    << de << height << QString::fromLatin1(form);
            }
        }
    }
}

// Size or errors: shown in full, no overlap
void TestMainWindow::openSpoolFormFits()
{
    QFETCH(bool, german);
    QFETCH(int, height);
    QFETCH(QString, form);
    QTranslator translator;
    if (german) {
        QVERIFY(translator.load(QDir(QStringLiteral(OMNISPOOL_QM_DIR)).filePath(u"OmniSpool_de.qm"_s)));
        QCoreApplication::installTranslator(&translator);
    }
    MainWindow window;
    window.findChild<QStackedWidget *>(u"pages"_s)->setCurrentIndex(1);
    window.show();
    const auto combo = [&window](const QString &name) { return window.findChild<QComboBox *>(name); };
    if (form == u"valid"_s) {
        combo(u"brandCombo"_s)->setEditText(u"Acme"_s);
        typeIn(combo(u"typeCombo"_s), u"PLA"_s);
        window.findChild<QLineEdit *>(u"colorHex"_s)->setText(u"112233"_s);
    } else if (form == u"all errors"_s) {
        combo(u"weightCombo"_s)->setEditText(u"-1"_s);
        combo(u"diameterCombo"_s)->setEditText(u"x"_s);
    }
    if (height > 0)
        window.resize(window.width(), height);
    QCoreApplication::processEvents();
    auto *text = window.findChild<QLabel *>(u"payloadSize"_s);
    QCOMPARE(text->text().isEmpty(), form != u"all errors"_s); // tells only what is wrong
    QVERIFY(text->isVisible() || text->text().isEmpty());
    // Its part in view: the forms scroll
    const auto area = [&window](const QWidget *w) {
        QRect seen(w->mapTo(&window, QPoint()), w->size());
        for (const QWidget *p = w->parentWidget(); p && p != &window; p = p->parentWidget())
            seen &= QRect(p->mapTo(&window, QPoint()), p->size());
        return seen;
    };
    const QString at = u"window %1, text from %2, %3 of %4 high"_s
                           .arg(window.height()).arg(area(text).top()).arg(text->height())
                           .arg(text->heightForWidth(text->width()));
    QVERIFY2(text->height() >= text->heightForWidth(text->width()), qPrintable(at));
    for (const QString &name : {u"noteEdit"_s, u"protectionBox"_s, u"openSpoolWrite"_s,
                                u"openSpoolRead"_s, u"messageLine"_s, u"historyButton"_s}) {
        auto *other = window.findChild<QWidget *>(name);
        QVERIFY2(other && other->isVisible(), qPrintable(name));
        for (QScrollArea *form : window.findChildren<QScrollArea *>()) {
            if (form->isAncestorOf(other))
                form->ensureWidgetVisible(other);
        }
        QVERIFY2(!area(other).isEmpty(), qPrintable(name + u": "_s + at));
        QVERIFY2(!text->isVisible() || !area(other).intersects(area(text)), qPrintable(name + u": "_s + at));
    }
}

void TestMainWindow::formsShowWholeNames_data()
{
    QTest::addColumn<bool>("german");
    QTest::addColumn<QSize>("size");
    for (const bool de : {false, true}) {
        QTest::addRow("%s, opened", de ? "de" : "en") << de << MainWindow::StartSize;
        QTest::addRow("%s, smallest", de ? "de" : "en") << de << QSize(1, 1);
    }
}

void TestMainWindow::formsShowWholeNames()
{
    QFETCH(bool, german);
    QFETCH(QSize, size);
    QTranslator translator;
    if (german) {
        QVERIFY(translator.load(QDir(QStringLiteral(OMNISPOOL_QM_DIR)).filePath(u"OmniSpool_de.qm"_s)));
        QCoreApplication::installTranslator(&translator);
    }
    MainWindow window;
    auto *tabs = window.findChild<QStackedWidget *>(u"pages"_s);
    window.show();
    window.resize(size);
    const auto fits = [](const QWidget *field, const QString &text) {
        return field->width() >= field->fontMetrics().horizontalAdvance(text);
    };
    tabs->setCurrentIndex(1);
    auto *board = window.findChild<ColorBoard *>(u"colorBoard"_s);
    settle();
    QTest::mouseClick(board, Qt::LeftButton, {}, board->tileRect(board->extra()).center()); // own color
    settle();
    auto *color = window.findChild<QComboBox *>(u"colorCombo"_s);
    QVERIFY(color->isVisible());
    QVERIFY2(fits(color->lineEdit(), u"Prusa Galaxy Black"_s), qPrintable(QString::number(color->width())));
    tabs->setCurrentIndex(2);
    openFold(&window, u"optFoldMaterial"_s);
    openFold(&window, u"optFoldProperties"_s);
    auto *type = window.findChild<QComboBox *>(u"optType"_s);
    for (const QString &name : {u"PETG"_s, u"PCTG"_s}) { // PCTG: the longest
        type->setCurrentIndex(type->findData(name));
        QVERIFY(type->currentIndex() > 0);
        settle();
        QVERIFY2(showsWholeEntry(type), qPrintable(name + u' ' + QString::number(textRoom(type))));
    }
    // Nothing beyond the right edge
    const auto *form = scrollOf(type);
    QVERIFY(form && form->widget()->width() <= form->viewport()->width());
    // As light as the other forms
    QVERIFY(!form->widget()->autoFillBackground() && !form->viewport()->autoFillBackground());
    auto *tags = window.findChild<QListWidget *>(u"optTags"_s);
    QCOMPARE(tags->horizontalScrollBar()->maximum(), 0);
    QVERIFY(tags->viewport()->height() >= 6 * tags->visualItemRect(tags->item(0)).height());
}

void TestMainWindow::formsUseTheWidth_data()
{
    formsShowWholeNames_data();
}

// Form on the left, the rest beside it
void TestMainWindow::formsUseTheWidth()
{
    QFETCH(bool, german);
    QFETCH(QSize, size);
    QTranslator translator;
    if (german) {
        QVERIFY(translator.load(QDir(QStringLiteral(OMNISPOOL_QM_DIR)).filePath(u"OmniSpool_de.qm"_s)));
        QCoreApplication::installTranslator(&translator);
    }
    MainWindow window;
    window.show();
    window.resize(size);
    auto *tabs = window.findChild<QStackedWidget *>(u"pages"_s);
    const auto show = [tabs](int tab) {
        tabs->setCurrentIndex(tab);
        settle();
    };
    const auto rect = [&window](const QString &name) {
        const auto *w = window.findChild<QWidget *>(name);
        return w ? QRect(w->mapTo(&window, QPoint()), w->size()) : QRect();
    };
    // Equally wide, only the dash between
    const auto even = [&](const QString &from, const QString &to) {
        const QRect a = rect(from), b = rect(to);
        const int gap = b.left() - a.right();
        return a.isValid() && a.top() == b.top() && qAbs(a.width() - b.width()) <= 1 && gap > 0 && gap < 40;
    };
    // The card beside the form
    const auto beside = [&](const QString &field, const QString &button) {
        const int gap = rect(button).left() - rect(field).right();
        return rect(field).isValid() && gap > 0 && gap < 80;
    };
    show(1);
    QVERIFY(even(u"brandCombo"_s, u"materialCombo"_s) && even(u"materialCombo"_s, u"typeCombo"_s));
    QVERIFY(even(u"minTemp"_s, u"maxTemp"_s));
    QVERIFY(beside(u"typeCombo"_s, u"openSpoolWrite"_s));
    QVERIFY(rect(u"openSpoolWrite"_s).top() > rect(u"protectionBox"_s).bottom());
    show(2);
    openFold(&window, u"optFoldTemperatures"_s);
    openFold(&window, u"optFoldAmount"_s);
    for (const auto &[from, to] : {std::pair{u"min_print_temperature"_s, u"max_print_temperature"_s},
                                   {u"min_bed_temperature"_s, u"max_bed_temperature"_s},
                                   {u"nominal_netto_full_weight"_s, u"actual_netto_full_weight"_s},
                                   {u"nominal_full_length"_s, u"actual_full_length"_s}})
        QVERIFY2(even(u"opt_"_s + from, u"opt_"_s + to), qPrintable(from));
    QVERIFY(beside(u"optDbMaterial"_s, u"optWrite"_s));
    QVERIFY(rect(u"optWrite"_s).top() > rect(u"optProtection"_s).bottom());
    show(3);
    auto *board = window.findChild<ColorBoard *>(u"tigerBoard"_s);
    QTest::mouseClick(board, Qt::LeftButton, {}, board->tileRect(board->extra()).center());
    settle();
    QVERIFY(even(u"tigerMinTemp"_s, u"tigerMaxTemp"_s) && even(u"tigerBedMin"_s, u"tigerBedMax"_s)
            && even(u"tigerDryTemp"_s, u"tigerDryTime"_s));
    QVERIFY(beside(u"tigerSeries"_s, u"tigerWrite"_s));
    // No tile beyond the edge
    for (int i = 0; i < board->tiles().size(); ++i)
        QVERIFY2(board->tileRect(i).right() < board->width(), qPrintable(board->tiles().at(i).name));
    // Tools: equally high tiles, buttons in rows
    show(5);
    const auto tileOf = [&window](const QString &button) { return window.findChild<QPushButton *>(button)->parentWidget(); };
    const QWidget *tile = tileOf(u"analyseButton"_s);
    for (const QString &name : {u"resetTagButton"_s, u"cloneReadButton"_s}) {
        QCOMPARE(tileOf(name)->y(), tile->y());
        QCOMPARE(tileOf(name)->height(), tile->height());
        QVERIFY2(tileOf(name)->x() > tile->x(), qPrintable(name));
    }
    for (const QString &name : {u"analyseButton"_s, u"scanButton"_s, u"ntagButton"_s}) {
        QCOMPARE(rect(name).top(), rect(u"analyseButton"_s).top());
        const auto *button = window.findChild<QPushButton *>(name);
        QVERIFY2(button->width() >= button->sizeHint().width(), qPrintable(name));
    }
}

// Beside every color code: shows it, sets it
void TestMainWindow::colorDialog()
{
    QColor offered;
    const auto choose = [&](const QString &button, const QColor &color) {
        QTimer::singleShot(0, [&offered, color] {
            auto *dialog = qobject_cast<QColorDialog *>(QApplication::activeModalWidget());
            if (!dialog)
                return;
            offered = dialog->currentColor();
            dialog->setCurrentColor(color);
            color.isValid() ? dialog->accept() : dialog->reject();
        });
        child<QToolButton>(button)->click();
    };
    const auto shown = [this](const QString &button) {
        const QIcon icon = child<QToolButton>(button)->icon();
        return icon.isNull() ? QColor() : icon.pixmap(16).toImage().pixelColor(8, 8);
    };
    const QString button = u"colorHexButton"_s;
    auto *hex = child<QLineEdit>(u"colorHex"_s);
    QVERIFY(!shown(button).isValid());
    hex->setText(u"FF880"_s); // no complete code
    QVERIFY(!shown(button).isValid());
    hex->setText(u"#ff8800"_s);
    QCOMPARE(shown(button), QColor(0xFF, 0x88, 0x00));
    choose(button, QColor()); // cancelled
    QCOMPARE(offered, QColor(0xFF, 0x88, 0x00));
    QCOMPARE(hex->text(), u"#ff8800"_s);
    choose(button, QColor(0x11, 0x22, 0xAB));
    QCOMPARE(hex->text(), u"1122AB"_s);
    QCOMPARE(shown(button), QColor(0x11, 0x22, 0xAB));

    // Only OpenPrintTag stores transparency
    auto *opt = child<QLineEdit>(u"optColor"_s);
    opt->setText(u"FF8800CC"_s);
    choose(u"optColorButton"_s, QColor(1, 2, 3, 0x0C));
    QCOMPARE(offered.alpha(), 0xCC);
    QCOMPARE(opt->text(), u"0102030C"_s);
    choose(u"optColorButton"_s, QColor(1, 2, 3));
    QCOMPARE(opt->text(), u"010203"_s);

    // As many as the finish has colors
    auto *aspect = child<QComboBox>(u"tigerAspect"_s);
    QVERIFY(child<QToolButton>(u"tigerColor3Button"_s)->isHidden());
    aspect->setCurrentIndex(aspect->findText(u"Tricolor"_s));
    QVERIFY(!child<QToolButton>(u"tigerColor3Button"_s)->isHidden());
    choose(u"tigerColor3Button"_s, QColor(4, 5, 6));
    QCOMPARE(child<QLineEdit>(u"tigerColor3"_s)->text(), u"040506"_s);
}

void TestMainWindow::esp32PinsAndConnections()
{
    auto *mcu = child<QComboBox>(u"mcuCombo"_s);
    auto *panel = child<ReaderPanel>(u"readerPanel"_s);
    auto *transport = child<QComboBox>(u"transportCombo"_s);
    const auto enabled = [](const QComboBox *combo, const QString &id) {
        const int row = combo->findData(id);
        return row >= 0 && combo->model()->flags(combo->model()->index(row, 0)).testFlag(Qt::ItemIsEnabled);
    };
    mcu->setCurrentIndex(mcu->findData(u"esp32s3"_s));
    QCOMPARE(panel->pinGpio(u"SDA / SS"_s), 10);
    QCOMPARE(panel->pinGpio(u"RST"_s), 4);
    QCOMPARE(panel->pinGpio(u"SCK"_s), 12);
    auto *rst = child<QComboBox>(u"pin_RST"_s);
    QCOMPARE(rst->currentText(), u"GPIO4"_s);
    QVERIFY(!panel->pinNote().contains(u"boot pin"_s));
    // SPI, USB, flash, UART0 pins are not offered
    for (int gpio : {12, 19, 20, 26, 33, 43})
        QVERIFY2(rst->findData(gpio) < 0, qPrintable(QString::number(gpio)));
    rst->setCurrentIndex(rst->findData(0));
    QVERIFY(panel->pinNote().contains(u"GPIO0 is a boot pin and must be HIGH at power-up."_s));
    rst->setCurrentIndex(rst->findData(45));
    QVERIFY(panel->pinNote().contains(u"GPIO45 is a boot pin and must be LOW at power-up."_s));
    QVERIFY(child<QPushButton>(u"flashButton"_s)->isEnabled());

    mcu->setCurrentIndex(mcu->findData(u"esp32c3"_s));
    QCOMPARE(panel->pinGpio(u"RST"_s), 3);
    QCOMPARE(panel->pinGpio(u"SCK"_s), 4);
    QVERIFY(child<QComboBox>(u"pin_RST"_s)->findData(4) < 0);
    mcu->setCurrentIndex(mcu->findData(u"esp32h2"_s));
    QCOMPARE(transport->findData(u"wifi"_s), -1);
    mcu->setCurrentIndex(mcu->findData(u"esp32p4"_s));
    QVERIFY(enabled(transport, u"wifi"_s)); // by the chip beside it
    // Has Wi-Fi, but not in this firmware
    mcu->setCurrentIndex(mcu->findData(u"ra4m1_wifi"_s));
    QCOMPARE(transport->count(), 1);
    mcu->setCurrentIndex(mcu->findData(u"rp2040"_s));
    QCOMPARE(transport->count(), 1);
    QCOMPARE(transport->currentData().toString(), u"usb"_s);
}

// Chip, Wi-Fi: the app finds the reader itself
void TestMainWindow::readerInNetwork()
{
    FakeNetReader net;
    auto *mcu = child<QComboBox>(u"mcuCombo"_s), *transport = child<QComboBox>(u"transportCombo"_s),
         *port = child<QComboBox>(u"portCombo"_s);
    auto *connect = child<QPushButton>(u"connectButton"_s);
    auto *note = child<QLabel>(u"networkNote"_s), *status = child<QLabel>(u"statusLabel"_s);
    auto *connection = m_window->findChild<ReaderConnection *>();
    m_window->show();
    mcu->setCurrentIndex(mcu->findData(u"esp32"_s));
    QVERIFY(!note->isVisible());
    transport->setCurrentIndex(transport->findData(u"wifi"_s));
    QTRY_COMPARE(port->count(), 1);
    QCOMPARE(port->currentText(), u"omnispool-1a2b3c - ESP32"_s);
    QCOMPARE(port->currentData().toString(), u"wifi:omnispool-1a2b3c"_s);
    QVERIFY(!note->isVisible());
    connect->click();
    QCOMPARE(connect->text(), u"Cancel"_s);
    QVERIFY(!port->isEnabled());
    QTRY_COMPARE(connect->text(), u"Disconnect"_s);
    QCOMPARE(status->text(), u"Connected to omnispool-1a2b3c"_s);
    QTRY_VERIFY(connection->readerInfo().isValid() && !connection->isTaskRunning());
    QCOMPARE(mcu->currentData().toString(), u"esp32"_s);
    connect->click();
    QCOMPARE(connect->text(), u"Connect"_s);
    QTRY_VERIFY(!net.hasClient());
    // Chosen again at the next start
    delete m_window;
    m_window = new MainWindow;
    m_window->show();
    port = child<QComboBox>(u"portCombo"_s);
    QCOMPARE(child<QComboBox>(u"transportCombo"_s)->currentData().toString(), u"wifi"_s);
    QTRY_COMPARE(port->currentData().toString(), u"wifi:omnispool-1a2b3c"_s);
    // A chip without it: serial ports again
    mcu = child<QComboBox>(u"mcuCombo"_s);
    mcu->setCurrentIndex(mcu->findData(u"rp2040"_s));
    QCOMPARE(port->findData(u"wifi:omnispool-1a2b3c"_s), -1);
    mcu->setCurrentIndex(mcu->findData(u"esp32"_s));
    QTRY_COMPARE(port->currentData().toString(), u"wifi:omnispool-1a2b3c"_s);
}

void TestMainWindow::networkOtherChip()
{
    FakeNetReader net;
    auto *mcu = child<QComboBox>(u"mcuCombo"_s), *transport = child<QComboBox>(u"transportCombo"_s),
         *port = child<QComboBox>(u"portCombo"_s);
    mcu->setCurrentIndex(mcu->findData(u"esp8266_d1mini"_s));
    transport->setCurrentIndex(transport->findData(u"wifi"_s));
    QTRY_COMPARE(port->count(), 1);
    child<QPushButton>(u"connectButton"_s)->click();
    QTRY_COMPARE(mcu->currentData().toString(), u"esp32"_s); // as reported
    auto *connection = m_window->findChild<ReaderConnection *>();
    QVERIFY(connection->isOpen());
    QTRY_VERIFY(!connection->isTaskRunning());
}

// The connection logs why, the window not again
void TestMainWindow::networkReaderLeaves()
{
    FakeNetReader net;
    auto *connection = m_window->findChild<ReaderConnection *>();
    QVERIFY(connection->open(u"wifi:omnispool-1a2b3c"_s));
    QTRY_VERIFY(connection->readerInfo().isValid() && !connection->isTaskRunning());
    const qsizetype before = logText().size();
    net.drop();
    QTRY_VERIFY(!connection->isOpen());
    const QString told = logText().mid(before);
    QVERIFY2(told.contains(u"Reader disconnected: "_s), qPrintable(told));
    QCOMPARE(told.count(u"Reader disconnected"_s), 1);
}

void TestMainWindow::networkNothingFound()
{
    auto *mcu = child<QComboBox>(u"mcuCombo"_s), *transport = child<QComboBox>(u"transportCombo"_s),
         *port = child<QComboBox>(u"portCombo"_s);
    auto *note = child<QLabel>(u"networkNote"_s), *status = child<QLabel>(u"statusLabel"_s);
    auto *connect = child<QPushButton>(u"connectButton"_s);
    auto *search = child<ReaderPanel>(u"readerPanel"_s)->findChild<ReaderSearch *>(Qt::FindDirectChildrenOnly);
    showPage(MainWindow::Page::Reader);
    mcu->setCurrentIndex(mcu->findData(u"esp32"_s));
    transport->setCurrentIndex(transport->findData(u"wifi"_s));
    QVERIFY(note->isVisible());
    QCOMPARE(note->text(), u"Looking for readers in the network ..."_s);
    QVERIFY(!connect->isEnabled());
    QCOMPARE(connect->toolTip(), u"No reader found in the network yet."_s);
    child<QPushButton>(u"flashButton"_s)->click();
    QCOMPARE(status->text(), u"No reader found in the network yet."_s);
    QTRY_VERIFY_WITH_TIMEOUT(note->text().startsWith(u"No reader found."_s), ReaderSearch::SearchMs + 1000);
    QCOMPARE(port->count(), 0);
    // The next search does not change the note
    child<QTimer>(u"searchAgain"_s)->start(0);
    QTRY_VERIFY(search->isRunning());
    QVERIFY(note->text().startsWith(u"No reader found."_s));
    transport->setCurrentIndex(transport->findData(u"usb"_s));
    QVERIFY(!note->isVisible());
}

// Searches again; the list keeps its readers meanwhile
void TestMainWindow::networkListStaysCurrent()
{
    FakeNetReader net;
    auto *mcu = child<QComboBox>(u"mcuCombo"_s), *transport = child<QComboBox>(u"transportCombo"_s),
         *port = child<QComboBox>(u"portCombo"_s);
    auto *search = child<ReaderPanel>(u"readerPanel"_s)->findChild<ReaderSearch *>(Qt::FindDirectChildrenOnly);
    auto *again = child<QTimer>(u"searchAgain"_s);
    mcu->setCurrentIndex(mcu->findData(u"esp32"_s));
    transport->setCurrentIndex(transport->findData(u"wifi"_s));
    QTRY_COMPARE(port->count(), 1);
    QTRY_VERIFY_WITH_TIMEOUT(again->isActive(), ReaderSearch::SearchMs + 1000);
    // It leaves: gone after the next search
    net.announces = false;
    again->start(0);
    QTRY_VERIFY(search->isRunning());
    QCOMPARE(port->count(), 1);
    QCOMPARE(port->currentData().toString(), u"wifi:omnispool-1a2b3c"_s);
    QTRY_COMPARE_WITH_TIMEOUT(port->count(), 0, ReaderSearch::SearchMs + 1000);
}

// Another reader answers: the shown one stays
void TestMainWindow::networkKeepsShownReader()
{
    FakeNetReader net;
    auto *mcu = child<QComboBox>(u"mcuCombo"_s), *transport = child<QComboBox>(u"transportCombo"_s),
         *port = child<QComboBox>(u"portCombo"_s);
    auto *search = child<ReaderPanel>(u"readerPanel"_s)->findChild<ReaderSearch *>(Qt::FindDirectChildrenOnly);
    mcu->setCurrentIndex(mcu->findData(u"esp32"_s));
    transport->setCurrentIndex(transport->findData(u"wifi"_s));
    QTRY_COMPARE(port->count(), 1);
    const QString shown = u"wifi:omnispool-1a2b3c"_s;
    QCOMPARE(port->currentData().toString(), shown);
    // Sorted before it, nothing saved
    net.others = {"omnispool-0a0a0a"};
    search->start();
    QTRY_COMPARE(port->count(), 2);
    QCOMPARE(port->itemData(0).toString(), u"wifi:omnispool-0a0a0a"_s);
    QCOMPARE(port->currentData().toString(), shown);
    // The saved one is away, then comes back
    const QString saved = u"wifi:omnispool-9f9f9f"_s;
    QSettings().setValue(u"reader/network"_s, saved);
    search->start();
    QCOMPARE(port->currentData().toString(), shown);
    net.others << "omnispool-9f9f9f";
    search->start();
    QTRY_COMPARE(port->count(), 3);
    QCOMPARE(port->currentData().toString(), saved);
}

// Not found any more: nothing chosen instead
void TestMainWindow::networkKeepsLostReader()
{
    FakeNetReader net;
    net.others = {"omnispool-0a0a0a"};
    auto *mcu = child<QComboBox>(u"mcuCombo"_s), *transport = child<QComboBox>(u"transportCombo"_s),
         *port = child<QComboBox>(u"portCombo"_s);
    auto *connect = child<QPushButton>(u"connectButton"_s);
    auto *search = child<ReaderPanel>(u"readerPanel"_s)->findChild<ReaderSearch *>(Qt::FindDirectChildrenOnly);
    mcu->setCurrentIndex(mcu->findData(u"esp32"_s));
    transport->setCurrentIndex(transport->findData(u"wifi"_s));
    QTRY_COMPARE(port->count(), 2);
    const QString shown = u"wifi:omnispool-0a0a0a"_s;
    port->setCurrentIndex(port->findData(shown));
    net.others.clear();
    search->start();
    QTRY_COMPARE_WITH_TIMEOUT(port->count(), 1, ReaderSearch::SearchMs + 1000);
    QCOMPARE(port->currentIndex(), -1);
    QVERIFY(!connect->isEnabled());
    QCOMPARE(connect->toolTip(), u"No reader selected."_s);
    // Back: chosen again
    net.others = {"omnispool-0a0a0a"};
    search->start();
    QTRY_COMPARE(port->count(), 2);
    QCOMPARE(port->currentData().toString(), shown);
    QVERIFY(connect->isEnabled());
    // Gone again: the user's choice counts
    net.others.clear();
    search->start();
    QTRY_COMPARE_WITH_TIMEOUT(port->count(), 1, ReaderSearch::SearchMs + 1000);
    port->setCurrentIndex(0);
    emit port->activated(0);
    const QString chosen = port->currentData().toString();
    net.others = {"omnispool-0a0a0a"};
    search->start();
    QTRY_COMPARE(port->count(), 2);
    QCOMPARE(port->currentData().toString(), chosen);
}

// Off without a port; the tooltip tells why
void TestMainWindow::connectNeedsPort()
{
    auto *panel = child<ReaderPanel>(u"readerPanel"_s);
    auto *connect = child<QPushButton>(u"connectButton"_s);
    panel->showPorts({});
    QVERIFY(!connect->isEnabled());
    QCOMPARE(connect->toolTip(), u"No serial port selected."_s);
    const std::pair port{u"ttyA"_s, u"ttyA"_s};
    panel->showPorts({port});
    QVERIFY(connect->isEnabled());
    QVERIFY(connect->toolTip().isEmpty());
    // An open reader can always be disconnected
    connectLoopback();
    child<QComboBox>(u"portCombo"_s)->clear();
    QVERIFY(connect->isEnabled());
    m_window->connection()->close();
    QVERIFY(!connect->isEnabled());
}

void TestMainWindow::portsFollowPlugging()
{
    auto *panel = child<ReaderPanel>(u"readerPanel"_s);
    auto *port = child<QComboBox>(u"portCombo"_s);
    const std::pair a{u"ttyA"_s, u"ttyA - Board"_s}, b{u"ttyB"_s, u"ttyB"_s}, c{u"ttyC"_s, u"ttyC"_s},
        d{u"ttyD"_s, u"ttyD"_s}, e{u"ttyE"_s, u"ttyE"_s}, f{u"ttyF"_s, u"ttyF"_s};
    const auto now = [port] { return port->currentData().toString(); };
    panel->showPorts({});
    QCOMPARE(port->count(), 0);
    panel->showPorts({a});
    QCOMPARE(port->currentText(), a.second);
    // Another board: the choice stays
    panel->showPorts({b, a});
    QCOMPARE(port->count(), 2);
    QCOMPARE(now(), a.first);
    // Unplugged: no other board in its place
    panel->showPorts({b});
    QCOMPARE(port->count(), 1);
    QCOMPARE(port->currentIndex(), -1);
    // Back: chosen again
    panel->showPorts({a, b});
    QCOMPARE(now(), a.first);
    // Back under another name, at once or later
    panel->showPorts({b, c});
    QCOMPARE(now(), c.first);
    panel->showPorts({b});
    QCOMPARE(port->currentIndex(), -1);
    panel->showPorts({b, d});
    QCOMPARE(now(), d.first);
    // Two new ones: the user chooses
    panel->showPorts({b});
    panel->showPorts({b, e, f});
    QCOMPARE(port->currentIndex(), -1);
    // The user's choice stays when it returns
    port->setCurrentIndex(port->findData(b.first));
    emit port->activated(port->currentIndex());
    panel->showPorts({b, d, e, f});
    QCOMPARE(now(), b.first);
}

static QByteArray readyFrom(const char *mcu, const char *readers)
{
    return QByteArray(R"({"status":"ready","device":"OmniSpool","fw":64,"proto":)") + QByteArray::number(SP_PROTOCOL_VERSION)
           + R"(,"mcu":")" + mcu + R"(","cmds":["ping"],"readers":[)" + readers + "]}\n";
}

using DescribedPorts = QList<QPair<FirmwareFlasher::Port, QString>>;

static QStringList portTexts(const DescribedPorts &ports)
{
    QStringList out;
    for (const auto &[name, text] : ReaderPanel::portEntries(ports))
        out << text;
    return out;
}

// Named once it has answered
void TestMainWindow::portsNameReaders()
{
    using Port = FirmwareFlasher::Port;
    const Port board{u"ttyT0"_s, u"/dev/ttyT0"_s, 0, 0, {}}, bridge{u"ttyT1"_s, u"/dev/ttyT1"_s, 0x10c4, 0xea60, u"0001"_s},
        pico{u"ttyT2"_s, u"/dev/ttyT2"_s, 0x2e8a, 0x000a, u"0123456789ABCDEF"_s},
        toolhead{u"ttyT3"_s, u"/dev/ttyT3"_s, 0x2e8a, 0xf00a, u"FEDCBA9876543210"_s};
    FirmwareFlasher::setPortSource([=] { return QList<Port>{board, bridge, pico, toolhead}; });
    const auto restore = qScopeGuard([] { FirmwareFlasher::setPortSource({}); });
    const DescribedPorts all{{board, {}}, {bridge, u"CP2102"_s}, {pico, u"Pico"_s}, {toolhead, u"Head"_s}};
    const QString plainBridge = u"ttyT1 - CP2102"_s, plainPico = u"ttyT2 - Pico"_s, plainHead = u"ttyT3 - Head"_s;
    QCOMPARE(portTexts(all), (QStringList{plainBridge, plainPico, plainHead, u"ttyT0"_s}));

    auto *panel = child<ReaderPanel>(u"readerPanel"_s);
    child<QTimer>(u"portTimer"_s)->stop(); // it lists the real ports
    auto *port = child<QComboBox>(u"portCombo"_s);
    panel->showPorts(ReaderPanel::portEntries(all));
    QSignalSpy removed(port->model(), &QAbstractItemModel::rowsRemoved), reset(port->model(), &QAbstractItemModel::modelReset);
    const auto answer = [&](const Port &on, const QByteArray &ready) {
        m_window->connection()->close();
        panel->showPorts(ReaderPanel::portEntries(all)); // as the timer does
        port->setCurrentIndex(port->findData(on.name));
        connectLoopback();
        m_device->feed(ready);
        return port->currentText();
    };
    const char *pn532 = R"({"chip":"PN532","rf":["14a"],"bus":"i2c"})", *spi = R"({"chip":"MFRC522","rf":["14a"],"bus":"spi"})",
               *i2c = R"({"chip":"MFRC522","rf":["14a"],"bus":"i2c"})";
    const QString picoText = u"RP2040 (Pico / Pico W) · MFRC522 - ttyT2"_s;
    QCOMPARE(answer(pico, readyFrom("RP2040", spi)), picoText);
    QCOMPARE(port->currentData(Qt::ToolTipRole).toString(), picoText);
    QCOMPARE(answer(bridge, readyFrom("ESP32", pn532)), u"ESP32 · PN532 - ttyT1"_s);
    // Rows stay; a new list starts with them
    QCOMPARE(removed.size() + reset.size(), 0);
    QCOMPARE(port->findText(picoText), 1);
    QCOMPARE(portTexts(all), (QStringList{u"ESP32 · PN532 - ttyT1"_s, picoText, plainHead, u"ttyT0"_s}));
    // Whatever module the page has
    auto *module = child<QComboBox>(u"readerCombo"_s);
    for (const QString &id : {u"rfid2"_s, u"rc522"_s}) {
        m_window->connection()->close();
        module->setCurrentIndex(module->findData(id));
        QCOMPARE(answer(bridge, readyFrom("ESP32", i2c)), u"ESP32 · MFRC522 - ttyT1"_s);
    }
#ifdef Q_OS_LINUX
    // Own serial number: known on every port
    Port moved = pico;
    moved.name = u"ttyT9"_s;
    QCOMPARE(portTexts({{moved, u"Pico"_s}}), QStringList{u"RP2040 (Pico / Pico W) · MFRC522 - ttyT9"_s});
    Port second = pico;
    second.serial = u"0123456789ABCDE0"_s;
    QCOMPARE(portTexts({{second, u"Pico"_s}}), QStringList{plainPico});
#endif
    // Without one: only where it was
    Port other = bridge;
    other.name = u"ttyT9"_s;
    QCOMPARE(portTexts({{other, u"CP2102"_s}}), QStringList{u"ttyT9 - CP2102"_s});
    // Another board there, without a reader chip
    QCOMPARE(answer(bridge, readyFrom("ESP32-C3", R"({"chip":""})")), u"ESP32-C3 - ttyT1"_s);
    // No USB device; an unknown controller
    QCOMPARE(answer(board, readyFrom("ESP32", pn532)), u"ttyT0"_s);
    QCOMPARE(answer(toolhead, readyFrom("XY99", spi)), plainHead);
    // Six boards fit, chosen or not
    QCOMPARE(answer(toolhead, readyFrom("RP2040", spi)), plainHead);
    auto *mcu = child<QComboBox>(u"mcuCombo"_s);
    m_window->connection()->close();
    mcu->setCurrentIndex(mcu->findData(u"rp2040_mks_thr"_s));
    QCOMPARE(answer(toolhead, readyFrom("RP2040", spi)), plainHead);
    QCOMPARE(answer(toolhead, readyFrom(R"(RP2040","board":"rp2040_btt_sb2209_usb)", spi)),
             u"RP2040 (BTT EBB SB2209 USB) · MFRC522 - ttyT3"_s);
    QCOMPARE(removed.size() + reset.size(), 0);
    // Settings of another program version
    m_window->connection()->close();
    QSettings settings;
    settings.beginGroup(u"reader/usb"_s);
    const QStringList keys = settings.childKeys();
    QCOMPARE(keys.size(), 3);
    for (const QVariant &value : {QVariant(QStringList{u"nothing"_s, u"PN532"_s}), QVariant(u"esp32"_s), QVariant()}) {
        for (const QString &key : keys)
            settings.setValue(key, value);
        QCOMPARE(portTexts(all), (QStringList{plainBridge, plainPico, plainHead, u"ttyT0"_s}));
    }
}

// Something else is plugged in there now
void TestMainWindow::portForgetsReader()
{
    const FirmwareFlasher::Port bridge{u"ttyT0"_s, u"/dev/ttyT0"_s, 0x1a86, 0x7523, {}};
    FirmwareFlasher::setPortSource([=] { return QList<FirmwareFlasher::Port>{bridge}; });
    const auto restore = qScopeGuard([] { FirmwareFlasher::setPortSource({}); });
    auto *panel = child<ReaderPanel>(u"readerPanel"_s);
    auto *port = child<QComboBox>(u"portCombo"_s);
    child<QTimer>(u"portTimer"_s)->stop();
    const QString plain = u"ttyT0 - USB Serial"_s, named = u"ATmega328P (Arduino Uno / Nano) · MFRC522 - ttyT0"_s;
    const auto list = [&] {
        panel->showPorts(ReaderPanel::portEntries({{bridge, u"USB Serial"_s}}));
        return port->currentText();
    };
    QCOMPARE(list(), plain);
    connectLoopback();
    const QByteArray ready = readyFrom("ATMEGA328P", R"({"chip":"MFRC522","rf":["14a"],"bus":"spi"})");
    m_device->feed(ready);
    QCOMPARE(port->currentText(), named);
    // A command without reply later on
    QVERIFY(m_window->connection()->startAction(u"test"_s, u"Test"_s, {{u"cmd"_s, u"ping"_s}}, 20));
    QTRY_VERIFY(!m_window->connection()->isBusy());
    m_window->connection()->close();
    QCOMPARE(list(), named);
    // Disconnected before an answer was due
    connectLoopback();
    m_window->connection()->scheduleGreeting(0);
    QTRY_VERIFY(m_window->connection()->isBusy());
    m_window->connection()->close();
    QCOMPARE(list(), named);
    // No answer at all
    connectLoopback();
    m_window->connection()->scheduleGreeting(0, 50);
    QTRY_VERIFY(m_window->connection()->isBusy());
    QTRY_VERIFY(!m_window->connection()->isBusy());
    m_window->connection()->close();
    QCOMPARE(list(), plain);
}

// Wi-Fi in between: USB starts afresh
void TestMainWindow::portAfterWifi()
{
    QSettings().setValue(u"reader/port"_s, u"ttyGone"_s);
    auto *panel = child<ReaderPanel>(u"readerPanel"_s);
    auto *port = child<QComboBox>(u"portCombo"_s), *transport = child<QComboBox>(u"transportCombo"_s);
    port->clear();
    const std::pair a{u"ttyA"_s, u"ttyA"_s};
    panel->showPorts({a}); // the saved one is missing
    transport->setCurrentIndex(transport->findData(u"wifi"_s));
    QCOMPARE(port->count(), 0);
    panel->showPorts({a});
    QCOMPARE(port->currentData().toString(), a.first);
    // The chosen reader is gone, another is listed
    QSettings().setValue(u"reader/port"_s, u"ttyC"_s);
    const std::pair b{u"ttyB"_s, u"ttyB"_s}, c{u"ttyC"_s, u"ttyC"_s};
    FakeNetReader net;
    net.others = {"omnispool-0a0a0a"};
    auto *mcu = child<QComboBox>(u"mcuCombo"_s);
    mcu->setCurrentIndex(mcu->findData(u"esp32"_s));
    transport->setCurrentIndex(transport->findData(u"usb"_s));
    transport->setCurrentIndex(transport->findData(u"wifi"_s));
    QTRY_COMPARE(port->count(), 2);
    port->setCurrentIndex(port->findData(u"wifi:omnispool-0a0a0a"_s));
    net.others.clear();
    panel->findChild<ReaderSearch *>(Qt::FindDirectChildrenOnly)->start();
    QTRY_COMPARE_WITH_TIMEOUT(port->count(), 1, ReaderSearch::SearchMs + 1000);
    QCOMPARE(port->currentIndex(), -1);
    panel->showPorts({a, b, c});
    QCOMPARE(port->currentData().toString(), c.first);
    QVERIFY(child<QPushButton>(u"connectButton"_s)->isEnabled());
}

// Two boards got each other's port name
void TestMainWindow::savedPortByDevice()
{
    using Port = FirmwareFlasher::Port;
    const Port pico{u"ttyT0"_s, u"/dev/ttyT0"_s, 0x2e8a, 0x000a, u"0123456789ABCDEF"_s},
        display{u"ttyT1"_s, u"/dev/ttyT1"_s, 0x303a, 0x1001, u"AABBCCDDEEFF"_s};
    QList<Port> now{pico, display};
    FirmwareFlasher::setPortSource([&now] { return now; });
    const auto restore = qScopeGuard([] { FirmwareFlasher::setPortSource({}); });
    auto *panel = child<ReaderPanel>(u"readerPanel"_s);
    auto *port = child<QComboBox>(u"portCombo"_s);
    child<QTimer>(u"portTimer"_s)->stop(); // it lists the real ports
    const auto list = [&](const QList<Port> &ports) {
        now = ports;
        DescribedPorts described;
        for (const Port &p : ports)
            described.append({p, u"Board"_s});
        panel->showPorts(ReaderPanel::portEntries(described));
        return port->currentData().toString();
    };
    const auto start = [&](const QList<Port> &ports) {
        port->clear();
        return list(ports);
    };
    const auto named = [](Port p, const QString &name) {
        p.name = name;
        return p;
    };
    QSettings().setValue(u"reader/port"_s, display.name);
    QSettings().setValue(u"reader/portDevice"_s, UsbReader::device(display));
    QCOMPARE(start({pico, display}), display.name);
#ifdef Q_OS_LINUX
    QCOMPARE(start({named(display, u"ttyT0"_s), named(pico, u"ttyT1"_s)}), u"ttyT0"_s);
    // Plugged in later: chosen by its device
    QCOMPARE(start({named(pico, u"ttyT1"_s)}), u"ttyT1"_s);
    QCOMPARE(list({named(pico, u"ttyT1"_s), named(display, u"ttyT7"_s)}), u"ttyT7"_s);
    // Two come back in another order
    list({});
    QCOMPARE(list({named(pico, u"ttyT7"_s), named(display, u"ttyT1"_s)}), u"ttyT1"_s);
    // Names changed hands between two looks
    QCOMPARE(list({named(pico, u"ttyT1"_s), named(display, u"ttyT7"_s)}), u"ttyT7"_s);
    QCOMPARE(list({named(pico, u"ttyT7"_s), named(display, u"ttyT8"_s)}), u"ttyT8"_s);
    // Its name went to the other board
    QCOMPARE(list({named(pico, u"ttyT8"_s)}), QString());
    QCOMPARE(list({named(pico, u"ttyT8"_s), named(display, u"ttyT7"_s)}), u"ttyT7"_s);
    // Another firmware, another USB identity
    Port flashed = named(display, u"ttyT7"_s);
    flashed.pid = 0x8000;
    QCOMPARE(list({named(pico, u"ttyT8"_s), flashed}), u"ttyT7"_s);
    // Sockets instead of serial numbers
    const auto ch340 = [](const QString &name, const QString &socket) {
        return Port{name, u"/dev/"_s + name, 0x1a86, 0x7523, socket + u":1.0"_s};
    };
    const Port here = ch340(u"ttyU0"_s, u"1-9.2"_s), moved = ch340(u"ttyU0"_s, u"3-1.4"_s);
    QSettings().setValue(u"reader/port"_s, here.name);
    QSettings().setValue(u"reader/portDevice"_s, UsbReader::device(here));
    QCOMPARE(start({pico, moved}), moved.name);
    list({pico, here});
    QCOMPARE(start({pico}), pico.name);
    QCOMPARE(list({pico, moved}), moved.name); // plugged in later
    list({pico, here});
    list({});
    QCOMPARE(list({pico, moved}), moved.name); // with its hub
    // Another one took its name: still looked for
    const Port second = ch340(u"ttyU1"_s, u"1-9.3"_s);
    QCOMPARE(start({here, second}), here.name);
    list({});
    QCOMPARE(list({named(second, u"ttyU0"_s)}), u"ttyU0"_s);
    QCOMPARE(list({named(second, u"ttyU0"_s), named(here, u"ttyU1"_s)}), u"ttyU1"_s);
    // Chosen by hand: stays
    list({});
    list({named(second, u"ttyU0"_s)});
    list({named(second, u"ttyU0"_s), pico});
    port->setCurrentIndex(port->findData(pico.name));
    emit port->activated(port->currentIndex());
    QCOMPARE(list({named(second, u"ttyU0"_s), pico, named(here, u"ttyU1"_s)}), pico.name);
    QSettings().setValue(u"reader/port"_s, display.name);
#endif
    // Without a serial number the socket counts
    const QString socket = u"1a86-7523-1-9.2%3A1.0"_s;
    QVERIFY(UsbReader::mayBe(socket, u"1a86-7523-3-1%3A1.0"_s));
    for (const QString &other : {u"10c4-ea60-3-1%3A1.0"_s, u"1a86-7523-AABBCCDDEEFF%3A1.0"_s, u"1a86-7523-ttyT3"_s, QString()}) {
        QVERIFY(!UsbReader::mayBe(socket, other));
        QVERIFY(!UsbReader::mayBe(other, socket));
    }
    // Same serial number twice: by name
    const Port twin = named(pico, u"ttyT9"_s);
    QSettings().setValue(u"reader/port"_s, twin.name);
    QSettings().setValue(u"reader/portDevice"_s, UsbReader::device(twin));
    QCOMPARE(start({pico, twin}), twin.name);
    QCOMPARE(list({pico, twin, display}), twin.name);
    QSettings().setValue(u"reader/port"_s, display.name);
    // Older setting or no USB: by name
    QSettings().remove(u"reader/portDevice"_s);
    QCOMPARE(start({pico, display}), display.name);
    QSettings().setValue(u"reader/port"_s, u"ttyT5"_s);
    QSettings().setValue(u"reader/portDevice"_s, QString());
    QCOMPARE(start({pico, display, {u"ttyT5"_s, u"/dev/ttyT5"_s, 0, 0, {}}}), u"ttyT5"_s);
}

void TestMainWindow::listPorts(const QList<FirmwareFlasher::Port> &ports)
{
    FirmwareFlasher::setPortSource([ports] { return ports; });
    child<QTimer>(u"portTimer"_s)->stop(); // it lists the real ports
    child<QComboBox>(u"portCombo"_s)->clear();
    DescribedPorts described;
    for (const FirmwareFlasher::Port &p : ports)
        described.append({p, u"Board"_s});
    child<ReaderPanel>(u"readerPanel"_s)->showPorts(ReaderPanel::portEntries(described));
}

void TestMainWindow::rememberReader(const FirmwareFlasher::Port &port, const QString &mcu)
{
    QSettings().setValue(u"reader/port"_s, port.name);
    QSettings().setValue(u"reader/portDevice"_s, UsbReader::device(port));
    UsbReader{mcu, u"MFRC522"_s}.remember(port);
}

static FirmwareFlasher::Port picoOn(const QString &name)
{
    return {name, name, 0x2e8a, 0x000a, u"0123456789ABCDEF"_s};
}

void TestMainWindow::lastReaderAtStart_data()
{
    QTest::addColumn<bool>("renamed"); // since the last time
    QTest::addColumn<bool>("late");    // misses the first ping
    QTest::newRow("same port") << false << false;
    QTest::newRow("other port name") << true << false;
    QTest::newRow("second ping") << false << true;
}

void TestMainWindow::lastReaderAtStart()
{
#ifdef Q_OS_LINUX
    QFETCH(bool, renamed);
    QFETCH(bool, late);
    const auto restore = qScopeGuard([] { FirmwareFlasher::setPortSource({}); });
    FakeSerial serial;
    const FirmwareFlasher::Port pico = picoOn(serial.name());
    rememberReader(pico);
    if (renamed)
        QSettings().setValue(u"reader/port"_s, u"ttyT0"_s);
    listPorts({{u"ttyT1"_s, u"/dev/ttyT1"_s, 0x303a, 0x1001, u"AABBCCDDEEFF"_s}, pico});
    ReaderConnection *connection = m_window->connection();
    settle();
    QVERIFY(!connection->isOpen()); // the list alone connects nothing
    m_window->connectLastReader();
    QVERIFY(connection->isOpen());
    QString title, detail;
    const auto *panel = child<ReaderPanel>(u"readerPanel"_s);
    QCOMPARE(panel->state(&title, &detail), ReaderPanel::State::Busy);
    QCOMPARE(title, u"Connecting ..."_s);
    QByteArray sent;
    QTRY_COMPARE((sent += serial.takeWritten()).count("ping"), late ? 2 : 1);
    QByteArray ready = readyFrom("RP2040", R"({"chip":"MFRC522","rf":["14a"],"bus":"spi"})");
    QVERIFY(serial.feed(late ? ready.replace("ready", "ok") : ready));
    QTRY_COMPARE(panel->state(&title, &detail), ReaderPanel::State::Ready);
    QCOMPARE(title, u"Reader ready"_s);
    QCOMPARE(lastMessage(), u"Reader ready."_s);
    QCOMPARE(child<QStackedWidget>(u"pages"_s)->currentIndex(), int(MainWindow::Page::Spoolman)); // the first page
    QCOMPARE(QSettings().value(u"reader/port"_s).toString(), pico.name);
    connection->close();
#else
    QSKIP("Needs a pseudo terminal");
#endif
}

void TestMainWindow::lastReaderNotAtStart_data()
{
    QTest::addColumn<QString>("saved");  // instead of its device
    QTest::addColumn<QVariant>("known"); // instead of its board and chip
    QTest::addColumn<bool>("plugged");
    const QVariant reader = QStringList{u"rp2040"_s, u"MFRC522"_s};
    const QString device = UsbReader::device(picoOn({}));
    QTest::newRow("nothing saved") << QString() << reader << true;
    QTest::newRow("other device") << u"303a-1001-AABBCCDDEEFF%3A"_s << reader << true;
    QTest::newRow("may be, in another socket") << u"1a86-7523-1-9.2%3A1.0"_s << reader << true;
    QTest::newRow("never answered") << device << QVariant() << true;
    QTest::newRow("damaged") << device << QVariant(u"rp2040"_s) << true;
    QTest::newRow("unknown board") << device << QVariant(QStringList{u"nothing"_s, u"MFRC522"_s}) << true;
    QTest::newRow("unplugged") << device << reader << false;
}

// Nothing is opened, nothing said
void TestMainWindow::lastReaderNotAtStart()
{
#ifdef Q_OS_LINUX
    QFETCH(QString, saved);
    QFETCH(QVariant, known);
    QFETCH(bool, plugged);
    const auto restore = qScopeGuard([] { FirmwareFlasher::setPortSource({}); });
    FakeSerial serial;
    FirmwareFlasher::Port port = picoOn(serial.name());
    if (saved.startsWith(u"1a86"_s))
        port = {serial.name(), serial.name(), 0x1a86, 0x7523, u"3-1.4:1.0"_s};
    QSettings().setValue(u"reader/port"_s, port.name);
    QSettings().setValue(u"reader/portDevice"_s, saved);
    QSettings().setValue(u"reader/usb/"_s + UsbReader::device(port), known);
    if (plugged)
        listPorts({port});
    else
        listPorts({});
    QCOMPARE(child<QComboBox>(u"portCombo"_s)->currentData().toString(), plugged ? port.name : QString());
    const QString before = logText();
    m_window->connectLastReader();
    settle();
    QVERIFY(!m_window->connection()->isOpen());
    QCOMPARE(serial.takeWritten(), QByteArray());
    QCOMPARE(logText(), before);
    QVERIFY(child<QLabel>(u"statusLabel"_s)->isHidden());
#else
    QSKIP("Needs a pseudo terminal");
#endif
}

// There the user connects
void TestMainWindow::lastReaderOverWifi()
{
    const auto restore = qScopeGuard([] { FirmwareFlasher::setPortSource({}); });
    const FirmwareFlasher::Port board{u"OMNISPOOL_TEST_NO_PORT"_s, u"OMNISPOOL_TEST_NO_PORT"_s, 0x303a, 0x1001,
                                      u"AABBCCDDEEFF"_s};
    rememberReader(board, u"esp32"_s);
    listPorts({board});
    auto *mcu = child<QComboBox>(u"mcuCombo"_s), *transport = child<QComboBox>(u"transportCombo"_s);
    mcu->setCurrentIndex(mcu->findData(u"esp32"_s));
    transport->setCurrentIndex(transport->findData(u"wifi"_s));
    const QString before = logText();
    m_window->connectLastReader();
    settle();
    QVERIFY(!m_window->connection()->isOpen() && !m_window->connection()->isOpening());
    QCOMPARE(logText(), before);
    QVERIFY(!child<QLabel>(u"statusLabel"_s)->text().contains(u"Could not open"_s));
}

// E.g. used by another program
void TestMainWindow::lastReaderUnavailable()
{
    const auto restore = qScopeGuard([] { FirmwareFlasher::setPortSource({}); });
    const FirmwareFlasher::Port pico = picoOn(u"OMNISPOOL_TEST_NO_PORT"_s);
    rememberReader(pico);
    listPorts({pico});
    const QString before = logText();
    m_window->connectLastReader();
    QVERIFY(!m_window->connection()->isOpen());
    // Only its page tells why
    const QString status = child<QLabel>(u"statusLabel"_s)->text();
    QVERIFY2(status.startsWith(u"Could not open OMNISPOOL_TEST_NO_PORT: "_s), qPrintable(status));
    QCOMPARE(logText(), before);
    QVERIFY(!QApplication::activeModalWidget());
    QVERIFY(!UsbReader::known(pico).name().isEmpty()); // tried again next time
}

// Released again, and not tried next time
void TestMainWindow::lastReaderSilent()
{
#ifdef Q_OS_LINUX
    const auto restore = qScopeGuard([] { FirmwareFlasher::setPortSource({}); });
    FakeSerial serial;
    const FirmwareFlasher::Port pico = picoOn(serial.name());
    rememberReader(pico);
    listPorts({pico});
    ReaderConnection *connection = m_window->connection();
    const auto waitInVain = [&] {
        QVERIFY(connection->isOpen());
        connection->scheduleGreeting(0, 50); // sooner than usual
        QTRY_VERIFY(!connection->isOpen() || (!connection->isBusy() && !connection->isGreetingDue()));
    };
    m_window->connectLastReader();
    waitInVain();
    QVERIFY(!connection->isOpen());
    QCOMPARE(lastMessage(), u"The reader did not answer."_s);
    QVERIFY(logText().contains(u"Timeout: "_s) && logText().contains(u"Reader disconnected."_s));
    QVERIFY(UsbReader::known(pico).name().isEmpty());
    serial.takeWritten();
    m_window->connectLastReader();
    QVERIFY(!connection->isOpen() && serial.takeWritten().isEmpty());
    // Connected by hand: stays open
    child<QPushButton>(u"connectButton"_s)->click();
    waitInVain();
    QVERIFY(connection->isOpen());
    connection->close();
#else
    QSKIP("Needs a pseudo terminal");
#endif
}

// Nobody asked for this question
void TestMainWindow::lastReaderTooOld()
{
#ifdef Q_OS_LINUX
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    shipFirmware(dir, u"rp2040"_s, 35, SP_PROTOCOL_VERSION);
    QVERIFY(QFile::rename(dir.filePath(u"OmniSpool-rp2040.bin"_s), dir.filePath(u"OmniSpool-rp2040.uf2"_s)));
    qputenv("OMNISPOOL_FIRMWARE_DIR", QDir::toNativeSeparators(dir.path()).toUtf8()); // init() resets it
    const auto restore = qScopeGuard([] { FirmwareFlasher::setPortSource({}); });
    FakeSerial serial;
    const FirmwareFlasher::Port pico = picoOn(serial.name());
    rememberReader(pico);
    listPorts({pico});
    ReaderConnection *connection = m_window->connection();
    const auto defaultButton = [&]() -> QString {
        if (!connection->isOpen()
            || !serial.feed(R"({"status":"ready","device":"OmniSpool","fw":31,"proto":15,"mcu":"RP2040","cmds":["ping"]})" "\n")
            || !QTest::qWaitFor([this] { return updateBoxShown(); }))
            return u"no question"_s;
        for (const QMessageBox *box : m_window->findChildren<QMessageBox *>(u"updateNeededBox"_s)) {
            if (box->isVisible())
                return box->defaultButton()->text();
        }
        return {};
    };
    m_window->connectLastReader();
    QCOMPARE(defaultButton(), u"Later"_s);
    connection->close();
    QTRY_VERIFY(!updateBoxShown());
    child<QPushButton>(u"connectButton"_s)->click();
    QCOMPARE(defaultButton(), u"Update now"_s);
    connection->close();
#else
    QSKIP("Needs a pseudo terminal");
#endif
}

// Cut in the middle, whole in the tooltip
void TestMainWindow::longPortNames()
{
    auto *panel = child<ReaderPanel>(u"readerPanel"_s);
    auto *port = child<QComboBox>(u"portCombo"_s);
    m_window->show();
    const auto shown = [&](const QString &text) {
        panel->showPorts({std::pair{u"ttyA"_s, text}});
        settle();
        return port->grab().toImage();
    };
    const QString fill(40, u'x');
    const QImage narrow = shown(u"ttyA"_s);
    const int width = panel->width(), least = m_window->minimumSizeHint().width();
    const QString name = u"ttyA - "_s + fill + fill + u" one"_s;
    const QImage one = shown(name);
    QCOMPARE(port->currentText(), name);
    QCOMPARE(hoverText(port), name);
    QCOMPARE(port->itemData(0, Qt::ToolTipRole).toString(), name);
    QVERIFY(!showsWholeEntry(port));
    QCOMPARE(panel->width(), width);
    QCOMPARE(m_window->minimumSizeHint().width(), least);
    QVERIFY(one != narrow);
    QVERIFY(one != shown(u"ttyA - "_s + fill + fill + u" two"_s)); // the end is visible
    QVERIFY(one != shown(u"ttyB - "_s + fill + fill + u" one"_s)); // the start, too
    QVERIFY(one == shown(u"ttyA - "_s + fill + u'y' + fill.mid(1) + u" one"_s));
    shown(u"ttyA"_s);
    QVERIFY(hoverText(port).isEmpty()); // whole again
    panel->showPorts({});
    QVERIFY(hoverText(port).isEmpty());
}

void TestMainWindow::longEntries()
{
    auto *panel = child<ReaderPanel>(u"readerPanel"_s);
    auto *mcu = child<QComboBox>(u"mcuCombo"_s);
    m_window->showPage(MainWindow::Page::Reader);
    m_window->show();
    m_window->resize(1, 1);
    settle();
    const int width = panel->width();
    const int most = child<QLineEdit>(u"mcuSearch"_s)->parentWidget()->parentWidget()->width();
    int usual = 0, shortened = 0;
    for (QComboBox *combo : {child<QComboBox>(u"vendorCombo"_s), mcu, child<QComboBox>(u"readerCombo"_s)}) {
        for (int i = 0; i < combo->count(); ++i) {
            combo->setCurrentIndex(i);
            settle();
            const QString name = combo->currentText();
            QVERIFY2(panel->width() == width, qPrintable(name));
            for (const QComboBox *c : panel->findChildren<QComboBox *>())
                QVERIFY2(!c->isVisible() || c->width() <= most, qPrintable(name + u": "_s + c->objectName()));
            const QString shown = shownText(combo), note = u" (experimental)"_s;
            if (name.size() < 32) {
                ++usual;
                QCOMPARE(shown, name);
            }
            // The note goes first, then the middle
            if (shown != name && name.endsWith(note)) {
                ++shortened;
                const QString own = name.chopped(note.size());
                QVERIFY2(shown == own || own.size() >= 32, qPrintable(shown));
                QVERIFY2(!shown.contains(u"experimental"_s), qPrintable(shown));
            }
            QCOMPARE(hoverText(combo), shownText(combo) == name ? QString() : name);
        }
    }
    QVERIFY(usual > 10 && shortened > 0);
    // In a narrow field
    mcu->setFixedWidth(ui::entryWidth(mcu, {QString(32, u'n')}));
    for (const auto &[id, own] : {std::pair{u"atmega4809"_s, u"ATmega4809 (Arduino Nano Every)"_s},
                                  {u"atmega2560"_s, u"ATmega2560 (Arduino Mega 2560)"_s}}) {
        mcu->setCurrentIndex(mcu->findData(id));
        settle();
        QCOMPARE(shownText(mcu), own);
        QCOMPARE(mcu->currentText(), own + u" (experimental)"_s);
        QCOMPARE(hoverText(mcu), mcu->currentText());
    }
    // Longer still: cut here, whole in the list
    const QString own = u"RP2040 ("_s + QString(60, u'x') + u" V1)"_s, name = own + u" (experimental)"_s;
    mcu->setItemText(mcu->currentIndex(), name);
    mcu->setItemData(mcu->currentIndex(), own, ui::NameRole);
    settle();
    const QString shown = shownText(mcu);
    QVERIFY2(shown.size() < own.size() && shown.contains(u'\u2026'), qPrintable(shown));
    QVERIFY(shown.startsWith(u"RP2040 ("_s) && shown.endsWith(u" V1)"_s));
    QCOMPARE(hoverText(mcu), name);
    mcu->showPopup();
    settle();
    const QAbstractItemView *list = mcu->view();
    QVERIFY(list->isVisible());
    QVERIFY(list->viewport()->width() >= list->sizeHintForIndex(list->currentIndex()).width());
    QVERIFY(list->viewport()->width() >= list->fontMetrics().horizontalAdvance(name));
    QVERIFY(mcu->screen()->geometry().contains(QRect(list->mapToGlobal(QPoint()), list->size())));
    mcu->hidePopup();
    QCOMPARE(panel->width(), width);
}

void TestMainWindow::networkPassword()
{
    FakeNetReader net;
    net.setPassword("wegwerf password");
    auto *mcu = child<QComboBox>(u"mcuCombo"_s), *transport = child<QComboBox>(u"transportCombo"_s);
    auto *connect = child<QPushButton>(u"connectButton"_s);
    auto *connection = m_window->findChild<ReaderConnection *>();
    m_window->show();
    mcu->setCurrentIndex(mcu->findData(u"esp32"_s));
    transport->setCurrentIndex(transport->findData(u"wifi"_s));
    QTRY_COMPARE(child<QComboBox>(u"portCombo"_s)->count(), 1);
    const auto box = [this] { return m_window->findChild<QInputDialog *>(u"accessPasswordBox"_s); };
    connect->click();
    QTRY_VERIFY(box());
    QCOMPARE(box()->textEchoMode(), QLineEdit::Password);
    QCOMPARE(connect->text(), u"Connect"_s);
    box()->setTextValue(u"another one"_s);
    box()->accept();
    QTRY_VERIFY(box() && box()->labelText().startsWith(u"The password is wrong."_s));
    box()->reject();
    QTRY_VERIFY(!box());
    QVERIFY(!connection->isOpen() && !connection->isOpening());
    connect->click();
    QTRY_VERIFY(box());
    box()->setTextValue(u"wegwerf password"_s);
    box()->accept();
    QTRY_VERIFY(connection->readerInfo().isValid());
    QVERIFY(!child<QPlainTextEdit>(u"log"_s)->toPlainText().contains(u"wegwerf"_s));
    QTRY_VERIFY(!connection->isTaskRunning());
}

// Flash without cable: connects first, then asks
void TestMainWindow::networkFlash()
{
    FakeNetReader net;
    net.restartMs = 2500; // found, but not there yet
    net.reader.subscribeMs = 400; // confirmed before its checks end
    const QString dir = m_dataDir.filePath(u"firmware"_s);
    QVERIFY(QDir().mkpath(dir));
    qputenv("OMNISPOOL_FIRMWARE_DIR", QDir::toNativeSeparators(dir).toUtf8());
    const auto removed = qScopeGuard([&dir] { QDir(dir).removeRecursively(); });
    const QByteArray app = fakeApp(20000);
    for (const auto &[name, data] : {std::pair{u"OmniSpool-esp32.bin"_s, fakeImage(app)},
                                     std::pair{u"OmniSpool-esp32.json"_s, QByteArray(R"({"mcu":"esp32","fw":43,"proto":22})")}}) {
        QFile f(QDir(dir).filePath(name));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(data);
    }
    auto *mcu = child<QComboBox>(u"mcuCombo"_s), *transport = child<QComboBox>(u"transportCombo"_s);
    mcu->setCurrentIndex(mcu->findData(u"esp32"_s));
    transport->setCurrentIndex(transport->findData(u"wifi"_s));
    QTRY_COMPARE(child<QComboBox>(u"portCombo"_s)->count(), 1);
    QString question;
    QTimer answers;
    connect(&answers, &QTimer::timeout, this, [&question] {
        auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        if (!box)
            return;
        question = box->text();
        box->defaultButton()->click();
    });
    answers.start(50);
    child<QPushButton>(u"flashButton"_s)->click();
    auto *update = m_window->findChild<FirmwareUpdate *>();
    const auto told = [this] { return child<QPlainTextEdit>(u"log"_s)->toPlainText(); };
    QTRY_VERIFY2_WITH_TIMEOUT(update->result().readerFw == 43 && !update->isRunning(), qPrintable(told()), 20000);
    QVERIFY2(question.contains(u"v43"_s), qPrintable(question));
    QCOMPARE(net.reader.written, app);
    QVERIFY(m_window->findChild<ReaderConnection *>()->isOpen());
    const QString log = told();
    QVERIFY2(!log.contains(u"Could not connect"_s), qPrintable(log));
}

// The reader reports a Wi-Fi chip, used before
void TestMainWindow::usbStaysUsb()
{
    auto *mcu = child<QComboBox>(u"mcuCombo"_s), *transport = child<QComboBox>(u"transportCombo"_s);
    mcu->setCurrentIndex(mcu->findData(u"rp2040"_s));
    QSettings().setValue(u"reader/connection"_s, u"wifi"_s);
    FakeFwReader reader;
    auto *device = new ReaderDevice(&reader);
    device->setParent(m_window);
    auto *connection = m_window->findChild<ReaderConnection *>();
    connection->attachDevice(device);
    connection->scheduleGreeting(0);
    QTRY_COMPARE(mcu->currentData().toString(), u"esp32"_s);
    QCOMPARE(transport->currentData().toString(), u"usb"_s);
    QTRY_VERIFY(!connection->isTaskRunning());
    connection->close();
}

void TestMainWindow::picoPinsAndConnections()
{
    auto *mcu = child<QComboBox>(u"mcuCombo"_s);
    auto *panel = child<ReaderPanel>(u"readerPanel"_s);
    for (const QString &id : {u"rp2040"_s, u"rp2350"_s}) {
        mcu->setCurrentIndex(mcu->findData(id));
        // SPI0 of the core, RST on GP20
        QCOMPARE(panel->pinGpio(u"SDA / SS"_s), 17);
        QCOMPARE(panel->pinGpio(u"RST"_s), 20);
        QCOMPARE(panel->pinGpio(u"SCK"_s), 18);
        QCOMPARE(panel->pinGpio(u"MOSI"_s), 19);
        QCOMPARE(panel->pinGpio(u"MISO"_s), 16);
        auto *rst = child<QComboBox>(u"pin_RST"_s);
        QCOMPARE(rst->currentText(), u"GPIO20"_s);
        // Board-internal pins and SPI are not offered
        for (int gpio : {16, 18, 19, 23, 24, 25, 29, 30})
            QVERIFY2(rst->findData(gpio) < 0, qPrintable(id + QString::number(gpio)));
        for (int gpio : {0, 15, 22, 26, 28})
            QVERIFY2(rst->findData(gpio) >= 0, qPrintable(id + QString::number(gpio)));
        QVERIFY(!panel->pinNote().contains(u"boot pin"_s));
        QVERIFY(child<QPushButton>(u"flashButton"_s)->isEnabled());
        QCOMPARE(child<QComboBox>(u"transportCombo"_s)->count(), 1); // USB
    }
}

void TestMainWindow::toolheadBoards()
{
    auto *mcu = child<QComboBox>(u"mcuCombo"_s);
    auto *vendor = child<QComboBox>(u"vendorCombo"_s);
    auto *reader = child<QComboBox>(u"readerCombo"_s);
    auto *panel = child<ReaderPanel>(u"readerPanel"_s);
    reader->setCurrentIndex(reader->findData(u"rc522"_s));
    // SB2040 V1: I2C on fan header, 5 V
    mcu->setCurrentIndex(mcu->findData(u"rp2040_mellow_sb2040_v1"_s));
    QCOMPARE(vendor->currentData().toString(), u"raspberrypi"_s);
    QCOMPARE(panel->pinGpio(u"SDA"_s), 16);
    QCOMPARE(panel->pinGpio(u"SCL"_s), 17);
    QVERIFY(!child<QComboBox>(u"busCombo"_s)->isVisibleTo(panel)); // I2C only
    QVERIFY(!panel->findChild<QComboBox *>(u"pin_RST"_s));
    QString note = panel->pinNote();
    QVERIFY(note.contains(u"supplies 5 V"_s));
    QVERIFY(note.contains(u"fan board"_s));
    QVERIFY(child<QPushButton>(u"flashButton"_s)->isEnabled());
    // SB2209 USB: 24 V and a level shifter
    mcu->setCurrentIndex(mcu->findData(u"rp2040_btt_sb2209_usb"_s));
    note = panel->pinNote();
    QVERIFY(note.contains(u"only with 24 V"_s));
    QVERIFY(note.contains(u"5 V signals"_s));
    // MKS THR: SPI on pads, RST free
    mcu->setCurrentIndex(mcu->findData(u"rp2040_mks_thr"_s));
    QVERIFY(child<QComboBox>(u"busCombo"_s)->isVisibleTo(panel));
    child<QComboBox>(u"busCombo"_s)->setCurrentIndex(child<QComboBox>(u"busCombo"_s)->findData(hw::BusSpi));
    QCOMPARE(panel->pinGpio(u"SDA / SS"_s), 17);
    QCOMPARE(child<QComboBox>(u"pin_RST"_s)->currentText(), u"T5"_s);
    QVERIFY(child<QComboBox>(u"pin_RST"_s)->findData(18) < 0); // SCK, fixed
    mcu->setCurrentIndex(mcu->findData(u"rp2040_mks_thr"_s));
    QCOMPARE(vendor->currentData().toString(), u"raspberrypi"_s);
    note = panel->pinNote();
    QVERIFY(note.contains(u"carry no supply voltage"_s));
    QVERIFY(note.contains(u"solder pads"_s));
    QVERIFY(note.contains(u"jumper J1 USBPWR"_s));
    // ES3C40P: I2C on IIC, SPI on the other
    mcu->setCurrentIndex(mcu->findData(u"esp32s3_lcdwiki_es3c40p"_s));
    QCOMPARE(vendor->currentData().toString(), u"espressif"_s);
    auto *bus = child<QComboBox>(u"busCombo"_s);
    QVERIFY(bus->isVisibleTo(panel));
    bus->setCurrentIndex(bus->findData(int(hw::BusSpi)));
    QCOMPARE(panel->pinGpio(u"SDA / SS"_s), 21);
    QCOMPARE(panel->pinGpio(u"MISO"_s), 3);
    QVERIFY(!panel->findChild<QComboBox *>(u"pin_SDA / SS"_s)); // no other pin
    QVERIFY(!panel->findChild<QComboBox *>(u"pin_RST"_s));
    note = panel->pinNote();
    QVERIFY(note.contains(u"GND and 3.3 V are on the IIC"_s));
    const QString rst = u"Connect RST of the RC522 to 3.3 V."_s;
    QCOMPARE(note.contains(rst), child<QComboBox>(u"readerCombo"_s)->currentData() == u"rc522"_s);
    bus->setCurrentIndex(bus->findData(int(hw::BusI2c)));
    QCOMPARE(panel->pinGpio(u"SDA"_s), 16);
    QCOMPARE(panel->pinGpio(u"SCL"_s), 15);
    note = panel->pinNote();
    QVERIFY(!note.contains(u"only signals"_s));
    QCOMPARE(note.contains(rst), child<QComboBox>(u"readerCombo"_s)->currentData() == u"rc522"_s);
    QVERIFY(!note.contains(u"supplies"_s));
    QVERIFY(child<QPushButton>(u"flashButton"_s)->isEnabled());
    // Plain boards: no such notes
    mcu->setCurrentIndex(mcu->findData(u"esp32"_s));
    QVERIFY(!panel->pinNote().contains(u"supplies"_s));
    QVERIFY(!panel->pinNote().contains(u"only signals"_s));
}

void TestMainWindow::feedReaderSetting(const QByteArray &readers, const QByteArray &chips)
{
    m_device->feed(R"({"status":"ready","device":"OmniSpool-ESP8266","fw":32,"proto":16,"mcu":"ESP8266",)"
                   R"("cmds":["ping","subscribe","scan","ntagread","ntagwrite","ntagprotect",)"
                   R"("ntagunprotect","ntaglock","select","mfcread","mfcwrite","raw","field",)"
                   R"("mfcwprobe","cfgget","cfgset"],"maxline":300,"maxdata":300,"readers":)"
                   + readers + R"(,"chips":)" + chips + R"(,"events":["progress"]})" "\n");
}

QList<QJsonObject> TestMainWindow::sentLines()
{
    QCoreApplication::processEvents(); // a waiting reader setting
    QList<QJsonObject> lines;
    for (const QByteArray &line : m_device->takeWritten().split('\n')) {
        if (!line.trimmed().isEmpty())
            lines << QJsonDocument::fromJson(line).object();
    }
    return lines;
}

void TestMainWindow::readerSettingWhenNoneFound()
{
    connectLoopback();
    feedReaderSetting("[{}]");
    QList<QJsonObject> lines = sentLines();
    QCOMPARE(lines.size(), 1); // subscribe waits
    QCOMPARE(lines[0].value(u"cmd"_s).toString(), u"cfgset"_s);
    QCOMPARE(lines[0].value(u"name"_s).toString(), u"reader"_s);
    QCOMPARE(lines[0].value(u"value"_s).toString(), u"mfrc522,spi,ss=15,rst=0"_s);
    m_device->feed(u"{\"status\":\"ok\",\"cmd\":\"cfgset\",\"id\":%1,\"name\":\"reader\","
                   "\"value\":\"mfrc522,spi,ss=15,rst=0\"}\n"_s.arg(lines[0].value(u"id"_s).toInt()).toUtf8());
    QVERIFY(!logText().contains(u"mfrc522,"_s));
    // A ping fetches the reader found
    lines = sentLines();
    QCOMPARE(lines.size(), 1);
    QCOMPARE(lines[0].value(u"cmd"_s).toString(), u"ping"_s);
    m_device->feed(u"{\"status\":\"ok\",\"cmd\":\"ping\",\"id\":%1,\"device\":\"OmniSpool-ESP8266\","
                   "\"fw\":32,\"proto\":16,\"mcu\":\"ESP8266\",\"cmds\":[\"ping\",\"subscribe\","
                   "\"cfgget\",\"cfgset\"],\"readers\":[{\"chip\":\"MFRC522\",\"ver\":\"92\","
                   "\"rf\":[\"14a\"],\"bus\":\"spi\"}],\"events\":[\"progress\"]}\n"_s
                       .arg(lines[0].value(u"id"_s).toInt())
                       .toUtf8());
    QCOMPARE(m_window->connection()->readerInfo().readers().size(), 1);
    // No second cfgset, only the subscription
    lines = sentLines();
    QCOMPARE(lines.size(), 1);
    QCOMPARE(lines[0].value(u"cmd"_s).toString(), u"subscribe"_s);
}

void TestMainWindow::readerFollowsReportedBus()
{
    auto *reader = child<QComboBox>(u"readerCombo"_s);
    auto *bus = child<QComboBox>(u"busCombo"_s);
    QCOMPARE(reader->currentData().toString(), u"rc522"_s);
    QCOMPARE(bus->currentText(), u"SPI"_s);
    connectLoopback();
    // RC522 offers I2C: only the bus follows
    feedReaderSetting(R"([{"chip":"MFRC522","ver":"92","rf":["14a"],"raw":["crc","bits","nocrc"],"bus":"i2c"}])");
    QCOMPARE(reader->currentData().toString(), u"rc522"_s);
    QCOMPARE(bus->currentText(), u"I\u00B2C"_s);
    QList<QJsonObject> lines = sentLines();
    QCOMPARE(lines.size(), 1); // no cfgset
    QCOMPARE(lines[0].value(u"cmd"_s).toString(), u"subscribe"_s);
    // RFID2 has no SPI: the reader follows
    reader->setCurrentIndex(reader->findData(u"rfid2"_s));
    sentLines();
    feedReaderSetting(R"([{"chip":"MFRC522","ver":"92","rf":["14a"],"bus":"spi"}])");
    QCOMPARE(reader->currentData().toString(), u"rc522"_s);
    QCOMPARE(bus->currentText(), u"SPI"_s);
}

void TestMainWindow::readerSettingAfterPinChange()
{
    connectLoopback();
    feedReaderSetting(R"([{"chip":"MFRC522","ver":"92","rf":["14a"],"bus":"spi"}])");
    QList<QJsonObject> lines = sentLines();
    QCOMPARE(lines.size(), 1); // found: no cfgset
    QCOMPARE(lines[0].value(u"cmd"_s).toString(), u"subscribe"_s);
    m_device->feed(u"{\"status\":\"ok\",\"cmd\":\"subscribe\",\"id\":%1,\"events\":[\"progress\"]}\n"_s
                       .arg(lines[0].value(u"id"_s).toInt())
                       .toUtf8());
    auto *rst = child<QComboBox>(u"pin_RST"_s);
    rst->setCurrentIndex(rst->findData(5));
    lines = sentLines();
    QCOMPARE(lines.size(), 1);
    QCOMPARE(lines[0].value(u"cmd"_s).toString(), u"cfgset"_s);
    QCOMPARE(lines[0].value(u"value"_s).toString(), u"mfrc522,spi,ss=15,rst=5"_s);
    m_device->feed(u"{\"status\":\"error\",\"cmd\":\"cfgset\",\"id\":%1,\"code\":\"no_reader\","
                   "\"message\":\"No reader chip answers with this setting\"}\n"_s
                       .arg(lines[0].value(u"id"_s).toInt())
                       .toUtf8());
    QVERIFY(logText().contains(u"Reader error: No reader chip answers with this setting"_s));
    QVERIFY(sentLines().isEmpty()); // no ping, no retry
}

void TestMainWindow::readerSettingAfterRestart()
{
    // Answers ping and subscribe, returns the cfgset
    const auto takeSetting = [this] {
        for (;;) {
            const QList<QJsonObject> lines = sentLines();
            if (lines.isEmpty())
                return QJsonObject();
            for (const QJsonObject &line : lines) {
                if (line.value(u"cmd"_s) == u"cfgset"_s)
                    return line;
                m_device->feedReply(R"({"status":"error","code":"no_tag"})");
            }
        }
    };
    const auto answer = [&](const QJsonObject &cmd, const char *rest) {
        m_device->feed(QByteArray(R"({"cmd":"cfgset","id":)")
                       + QByteArray::number(cmd.value(u"id"_s).toInt()) + "," + rest + "}\n");
        QCOMPARE(takeSetting(), QJsonObject()); // never at once again
    };
    // No chip found: setting sent
    connectLoopback();
    feedReaderSetting("[{}]");
    QJsonObject setting = takeSetting();
    QCOMPARE(setting.value(u"value"_s).toString(), u"mfrc522,spi,ss=15,rst=0"_s);
    // Restart before the reply: ended, not again
    feedReaderSetting("[{}]");
    QVERIFY(takeSetting().isEmpty());
    QVERIFY(!m_window->connection()->isBusy());
    QVERIFY(logText().contains(u"The reader restarted; stopped: Reader setting"_s));
    answer(setting, R"("status":"ok","name":"reader","value":"mfrc522,spi,ss=15,rst=0")"); // too late
    feedReaderSetting("[{}]");
    QVERIFY(takeSetting().isEmpty());
    // New connection: sent again
    m_window->connection()->close();
    connectLoopback();
    feedReaderSetting("[{}]");
    setting = takeSetting();
    QCOMPARE(setting.value(u"value"_s).toString(), u"mfrc522,spi,ss=15,rst=0"_s);
    answer(setting, R"("status":"error","code":"no_reader","message":"No reader chip")");
    // Restart later: the firmware has forgotten it
    feedReaderSetting("[{}]");
    setting = takeSetting();
    QCOMPARE(setting.value(u"value"_s).toString(), u"mfrc522,spi,ss=15,rst=0"_s);
    answer(setting, R"("status":"ok","name":"reader","value":"mfrc522,spi,ss=15,rst=0")");
    // Own pins: sent again despite a chip
    m_window->connection()->close();
    connectLoopback();
    const QByteArray found = R"([{"chip":"MFRC522","ver":"92","rf":["14a"],"bus":"spi"}])";
    feedReaderSetting(found);
    QVERIFY(takeSetting().isEmpty());
    feedReaderSetting(found); // restart, nothing was ever sent
    QVERIFY(takeSetting().isEmpty());
    auto *rst = child<QComboBox>(u"pin_RST"_s);
    rst->setCurrentIndex(rst->findData(5));
    setting = takeSetting();
    QCOMPARE(setting.value(u"value"_s).toString(), u"mfrc522,spi,ss=15,rst=5"_s);
    answer(setting, R"("status":"ok","name":"reader","value":"mfrc522,spi,ss=15,rst=5")");
    feedReaderSetting(found);
    QCOMPARE(takeSetting().value(u"value"_s).toString(), u"mfrc522,spi,ss=15,rst=5"_s);
}

// No answer in time: sent again later
void TestMainWindow::readerSettingAfterTimeout()
{
    connectLoopback();
    m_window->connection()->setTimeout(50);
    feedReaderSetting("[{}]");
    QList<QJsonObject> lines = sentLines();
    QCOMPARE(lines.size(), 1);
    QCOMPARE(lines.first().value(u"cmd"_s).toString(), u"cfgset"_s);
    QTRY_VERIFY(logText().contains(u"Timeout: Reader setting"_s));
    for (const QJsonObject &line : sentLines()) // subscribe after the timeout
        QVERIFY2(line.value(u"cmd"_s) != u"cfgset"_s, "at once again");
    QTRY_VERIFY(!m_window->connection()->isBusy());
    // Next report without a chip: sent again
    m_device->feed(R"({"status":"ok","cmd":"ping","fw":32,"proto":16,"readers":[{}]})" "\n");
    m_window->connection()->refreshIdentity();
    bool again = false;
    QTRY_VERIFY([&] {
        for (const QJsonObject &line : sentLines()) {
            again |= line.value(u"cmd"_s) == u"cfgset"_s;
            if (line.value(u"cmd"_s) == u"ping"_s)
                feedReaderSetting("[{}]");
        }
        return again;
    }());
}

// No selection: no pin, not GPIO 0
void TestMainWindow::readerSettingEmptyPin()
{
    connectLoopback();
    feedReaderSetting("[{}]");
    QList<QJsonObject> lines = sentLines();
    QCOMPARE(lines.size(), 1);
    QCOMPARE(lines.first().value(u"value"_s).toString(), u"mfrc522,spi,ss=15,rst=0"_s);
    m_device->feed(QByteArray(R"({"cmd":"cfgset","id":)")
                   + QByteArray::number(lines.first().value(u"id"_s).toInt())
                   + R"(,"status":"ok","name":"reader","value":"mfrc522,spi,ss=15,rst=0"})" "\n");
    // Answers everything but cfgset
    const auto takeSetting = [this] {
        for (;;) {
            const QList<QJsonObject> sent = sentLines();
            if (sent.isEmpty())
                return QJsonObject();
            for (const QJsonObject &line : sent) {
                if (line.value(u"cmd"_s) == u"cfgset"_s)
                    return line;
                m_device->feedReply(R"({"status":"error","code":"no_tag"})");
            }
        }
    };
    QVERIFY(takeSetting().isEmpty());
    auto *rst = child<QComboBox>(u"pin_RST"_s);
    rst->setCurrentIndex(-1);
    QCOMPARE(takeSetting().value(u"value"_s).toString(), u"mfrc522,spi,ss=15,rst=-1"_s);
    QCOMPARE(QSettings().value(u"reader/pins/esp8266_d1mini/rc522/RST"_s, 99).toInt(), -1);
}

// Only while flashing; ends a stuck tool
void TestMainWindow::cancelFlashButton()
{
    auto *cancel = child<QPushButton>(u"cancelButton"_s);
    auto *connect = child<QPushButton>(u"connectButton"_s);
    QVERIFY(cancel->isHidden());
    const std::pair port{u"ttyA"_s, u"ttyA"_s};
    child<ReaderPanel>(u"readerPanel"_s)->showPorts({port}); // else it stays off
    auto *flasher = m_window->findChild<FirmwareFlasher *>();
    QVERIFY(flasher);
    QSignalSpy finished(flasher, &FirmwareFlasher::finished);
    qputenv("FAKE_ESPTOOL_MODE", "hang");
    const auto restore = qScopeGuard([] { qunsetenv("FAKE_ESPTOOL_MODE"); });
    QVERIFY(flasher->start(QString::fromUtf8(FAKE_ESPTOOL), {u"write-flash"_s}));
    QVERIFY(!cancel->isHidden());
    QVERIFY(!connect->isEnabled());
    QTest::qWait(200); // the tool runs
    cancel->click();
    QTRY_COMPARE(finished.count(), 1);
    QCOMPARE(finished.at(0).at(1).toString(), u"Cancelled."_s);
    QVERIFY(logText().contains(u"Flashing cancelled. The board may have no working firmware"_s));
    QVERIFY(cancel->isHidden());
    child<ReaderPanel>(u"readerPanel"_s)->showPorts({port}); // the port timer may have run
    QVERIFY(connect->isEnabled());
}

// Timeout or disconnect: the output says so
void TestMainWindow::diagnosticsEndWithoutReply()
{
    connectLoopback();
    feedReader();
    m_window->connection()->setTimeout(50);
    auto *out = child<QPlainTextEdit>(u"toolsOutput"_s);
    child<QPushButton>(u"ntagButton"_s)->click();
    QVERIFY(out->toPlainText().endsWith(u"Reading NTAG ..."_s));
    QTRY_VERIFY(out->toPlainText().endsWith(u"No answer from the reader; see the history."_s));
    child<QPushButton>(u"ntagButton"_s)->click();
    QVERIFY(out->toPlainText().endsWith(u"Reading NTAG ..."_s));
    m_window->connection()->close();
    QTRY_VERIFY(out->toPlainText().endsWith(u"Error: The connection to the reader was lost."_s));
    connectLoopback();
    feedReader();
    child<QPushButton>(u"analyseButton"_s)->click();
    QVERIFY(out->toPlainText().endsWith(u"Analysing tag ..."_s));
    QTRY_VERIFY(out->toPlainText().endsWith(u"Error: The reader did not answer."_s));
    child<QPushButton>(u"analyseButton"_s)->click();
    m_window->connection()->close();
    QTRY_VERIFY(out->toPlainText().endsWith(u"Error: The connection to the reader was lost."_s));
    // Another tag than an NTAG
    connectLoopback();
    feedReader();
    m_window->connection()->setTimeout(120000);
    m_device->takeWritten(); // of the stopped analysis
    FakeClassic other(64);
    child<QPushButton>(u"ntagButton"_s)->click();
    const auto answer = [&other](const QJsonObject &c) {
        return c.value(u"cmd"_s) == u"ntagread"_s
                   ? QJsonObject{{u"status"_s, u"error"_s}, {u"code"_s, u"wrong_tag"_s},
                                 {u"message"_s, u"Not an NTAG213/215/216 tag"_s}, {u"id"_s, c.value(u"id"_s)}}
                   : other.handle(c);
    };
    QTRY_VERIFY2((answerAllLines(answer),
                  out->toPlainText().contains(u"Error: This is no NTAG213/215/216 tag: MIFARE Classic 1K"_s)),
                 qPrintable(out->toPlainText()));
    QVERIFY(!logText().contains(u"Not an NTAG"_s));
    m_window->connection()->close();
    // A reply ends it without the note
    connectLoopback();
    feedReader();
    m_window->connection()->setTimeout(120000);
    out->clear();
    child<QPushButton>(u"ntagButton"_s)->click();
    m_device->feedReply(R"({"status":"error","code":"no_tag","error":"No tag"})");
    QTest::qWait(50);
    QVERIFY2(!out->toPlainText().contains(u"No answer"_s), qPrintable(out->toPlainText()));
}

void TestMainWindow::noReaderSettingForOldFirmware()
{
    connectLoopback();
    feedOldFirmware();
    for (const QJsonObject &line : sentLines())
        QVERIFY(line.value(u"cmd"_s).toString() != u"cfgset"_s);
    auto *rst = child<QComboBox>(u"pin_RST"_s);
    rst->setCurrentIndex(rst->findData(5));
    QVERIFY(sentLines().isEmpty());
    QVERIFY(!logText().contains(u"OmniSpool needs version"_s)); // not even tried
    QVERIFY(!logText().contains(u"This board cannot use"_s));
}

void TestMainWindow::rfid2Pins()
{
    auto *reader = child<QComboBox>(u"readerCombo"_s);
    auto *panel = child<ReaderPanel>(u"readerPanel"_s);
    reader->setCurrentIndex(reader->findData(u"rfid2"_s));
    QVERIFY(!child<QComboBox>(u"busCombo"_s)->isVisibleTo(panel)); // I2C only
    // 0x28 only: nothing to choose, not shown
    auto *address = child<QComboBox>(u"i2cAddressCombo"_s);
    QVERIFY(!address->isVisibleTo(panel));
    QCOMPARE(address->count(), 1);
    QCOMPARE(address->currentData().toInt(), 0x28);
    QCOMPARE(panel->selectedBus(), int(hw::BusI2c));
    QCOMPARE(panel->pinGpio(u"SDA"_s), 4);
    QCOMPARE(panel->pinGpio(u"SCL"_s), 5);
    QCOMPARE(panel->pinGpio(u"RST"_s), -1);
    QCOMPARE(child<QComboBox>(u"pin_SDA"_s)->currentText(), u"D2 (GPIO4)"_s); // ESP8266 moves it
    auto *mcu = child<QComboBox>(u"mcuCombo"_s);
    mcu->setCurrentIndex(mcu->findData(u"esp32s3"_s));
    QCOMPARE(panel->pinGpio(u"SDA"_s), 8);
    QCOMPARE(panel->pinGpio(u"SCL"_s), 9);
    // Uno R4: the core's pins, fixed
    mcu->setCurrentIndex(mcu->findData(u"ra4m1"_s));
    QVERIFY(!m_window->findChild<QComboBox *>(u"pin_SDA"_s));
    const QList<WiringView::Wire> wires = child<WiringView>(u"wiring"_s)->wires();
    QVERIFY(std::any_of(wires.begin(), wires.end(), [](const WiringView::Wire &w) {
        return w.pin == hw::pinLabel(u"ra4m1"_s, 18);
    }));
    // 8-bit AVR firmware has no I2C reader
    mcu->setCurrentIndex(mcu->findData(u"avr"_s));
    QCOMPARE(panel->pinGpio(u"SDA"_s), -1);
}

// No bus without pins for it
void TestMainWindow::busNeedsPins()
{
    auto *mcu = child<QComboBox>(u"mcuCombo"_s);
    auto *reader = child<QComboBox>(u"readerCombo"_s);
    auto *panel = child<ReaderPanel>(u"readerPanel"_s);
    auto *bus = child<QComboBox>(u"busCombo"_s);
    int oneBus = 0, twoBuses = 0;
    for (const int saved : {int(hw::BusI2c), int(hw::BusSpi)}) {
        for (const hw::Reader &r : hw::readers()) {
            for (const hw::Mcu &m : hw::mcus()) {
                mcu->setCurrentIndex(mcu->findData(m.id));
                reader->setCurrentIndex(reader->findData(r.id == u"pn532"_s ? u"rc522"_s : u"pn532"_s));
                QSettings().setValue(u"reader/bus/%1/%2"_s.arg(m.id, r.id), saved);
                reader->setCurrentIndex(reader->findData(r.id));
                QCOMPARE(panel->selectedMcu(), m.id);
                QCOMPARE(panel->selectedReader(), r.id);
                const QString where = m.id + u' ' + r.id;
                const bool spi = !hw::readerPins(m.id, r.id, hw::BusSpi).isEmpty();
                const bool i2c = !hw::readerPins(m.id, r.id, hw::BusI2c).isEmpty();
                QVERIFY2(bus->isVisibleTo(panel) == (spi && i2c), qPrintable(where));
                if (!spi && !i2c)
                    continue;
                (spi && i2c ? twoBuses : oneBus) += 1;
                const int wanted = spi && i2c ? saved : spi ? int(hw::BusSpi) : int(hw::BusI2c);
                QVERIFY2(panel->selectedBus() == wanted, qPrintable(where));
                QVERIFY2(!panel->pinNote().contains(u"does not work with this microcontroller"_s), qPrintable(where));
                const QString role = wanted == hw::BusSpi ? u"SCK"_s : u"SCL"_s;
                QVERIFY2(panel->pinGpio(role) >= 0, qPrintable(where));
            }
        }
    }
    QVERIFY(oneBus > 0 && twoBuses > 0);
    // Uno, Nano: I2C from another board stays unused
    mcu->setCurrentIndex(mcu->findData(u"rp2040"_s));
    reader->setCurrentIndex(reader->findData(u"rc522"_s));
    bus->setCurrentIndex(bus->findData(int(hw::BusI2c)));
    mcu->setCurrentIndex(mcu->findData(u"avr"_s));
    QCOMPARE(panel->selectedReader(), u"rc522"_s);
    QVERIFY(!bus->isVisibleTo(panel));
    QCOMPARE(panel->pinGpio(u"SCK"_s), 13);
    // and is back on a board with both
    mcu->setCurrentIndex(mcu->findData(u"rp2040"_s));
    QVERIFY(bus->isVisibleTo(panel));
    QCOMPARE(panel->selectedBus(), int(hw::BusI2c));
}

// Maker: its chip; chip: its reader and bus
void TestMainWindow::choicePerBoard()
{
    const auto choose = [this](const QString &combo, const QVariant &data) {
        auto *c = child<QComboBox>(combo);
        QVERIFY2(c->findData(data) >= 0, qPrintable(combo + u' ' + data.toString()));
        c->setCurrentIndex(c->findData(data));
    };
    const auto panel = [this] { return child<ReaderPanel>(u"readerPanel"_s); };
    // The user's boards, one after another
    choose(u"mcuCombo"_s, u"esp32"_s);
    choose(u"readerCombo"_s, u"pn532"_s);
    choose(u"busCombo"_s, int(hw::BusI2c));
    choose(u"vendorCombo"_s, u"arduino"_s);
    QCOMPARE(panel()->selectedMcu(), u"avr"_s);
    QCOMPARE(panel()->selectedReader(), u"rc522"_s); // the PN532 does not work here
    choose(u"vendorCombo"_s, u"raspberrypi"_s);
    choose(u"mcuCombo"_s, u"rp2350"_s);
    choose(u"readerCombo"_s, u"pn532"_s);
    choose(u"busCombo"_s, int(hw::BusSpi));
    const auto check = [&] {
        choose(u"vendorCombo"_s, u"espressif"_s);
        QCOMPARE(panel()->selectedMcu(), u"esp32"_s);
        QCOMPARE(panel()->selectedReader(), u"pn532"_s);
        QCOMPARE(panel()->selectedBus(), int(hw::BusI2c));
        choose(u"vendorCombo"_s, u"arduino"_s);
        QCOMPARE(panel()->selectedReader(), u"rc522"_s);
        choose(u"vendorCombo"_s, u"raspberrypi"_s);
        QCOMPARE(panel()->selectedMcu(), u"rp2350"_s);
        QCOMPARE(panel()->selectedReader(), u"pn532"_s);
        QCOMPARE(panel()->selectedBus(), int(hw::BusSpi));
    };
    check();
    const auto restart = [this] {
        delete m_window;
        m_window = new MainWindow;
        m_device = new LoopbackDevice(m_window);
    };
    restart();
    QCOMPARE(child<QComboBox>(u"vendorCombo"_s)->currentData().toString(), u"raspberrypi"_s);
    QCOMPARE(panel()->selectedMcu(), u"rp2350"_s);
    QCOMPARE(panel()->selectedReader(), u"pn532"_s);
    QCOMPARE(panel()->selectedBus(), int(hw::BusSpi));
    check();

    // Every chip with another reader and bus
    struct Choice
    {
        QString mcu, reader;
        int bus;
    };
    QList<Choice> all;
    for (const hw::Mcu &m : hw::mcus()) {
        for (const hw::Reader &r : hw::readers()) {
            for (const int bus : {hw::BusSpi, hw::BusI2c}) {
                if (!hw::readerPins(m.id, r.id, bus).isEmpty())
                    all << Choice{m.id, r.id, bus};
            }
        }
    }
    for (int turn = 0; turn < 3; ++turn) {
        QHash<QString, Choice> last;
        for (qsizetype i = turn; i < all.size(); i += 3)
            last.insert(all[i].mcu, all[i]);
        for (const Choice &c : std::as_const(last)) {
            choose(u"mcuCombo"_s, c.mcu);
            choose(u"readerCombo"_s, c.reader);
            if (child<QComboBox>(u"busCombo"_s)->isVisibleTo(panel()))
                choose(u"busCombo"_s, c.bus);
        }
        restart();
        for (const Choice &c : std::as_const(last)) {
            choose(u"mcuCombo"_s, c.mcu);
            QCOMPARE(panel()->selectedReader(), c.reader);
            QVERIFY2(panel()->selectedBus() == c.bus, qPrintable(c.mcu + u' ' + c.reader));
        }
    }
}

// Chip of another maker, unknown names, unusable reader
void TestMainWindow::savedChoiceOutdated()
{
    QSettings().setValue(u"reader/mcu/arduino"_s, u"rp2040"_s);
    QSettings().setValue(u"reader/mcu/raspberrypi"_s, u"gone"_s);
    QSettings().setValue(u"reader/device/avr"_s, u"pn532"_s);
    QSettings().setValue(u"reader/device/rp2040"_s, u"gone"_s);
    QSettings().setValue(u"reader/bus/rp2040/rc522"_s, 77);
    auto *vendor = child<QComboBox>(u"vendorCombo"_s);
    auto *panel = child<ReaderPanel>(u"readerPanel"_s);
    vendor->setCurrentIndex(vendor->findData(u"arduino"_s));
    QCOMPARE(vendor->currentData().toString(), u"arduino"_s);
    QCOMPARE(panel->selectedMcu(), u"avr"_s);
    QCOMPARE(panel->selectedReader(), u"rc522"_s);
    vendor->setCurrentIndex(vendor->findData(u"raspberrypi"_s));
    QCOMPARE(panel->selectedMcu(), u"rp2040"_s);
    QCOMPARE(panel->selectedReader(), u"rc522"_s);
    QCOMPARE(panel->selectedBus(), int(hw::BusSpi));
}

// Its own setting, never the last board's
void TestMainWindow::reportedChipBringsItsReader()
{
    const auto choose = [this](const QString &combo, const QVariant &data) {
        auto *c = child<QComboBox>(combo);
        c->setCurrentIndex(c->findData(data));
    };
    choose(u"readerCombo"_s, u"pn532"_s); // ESP8266
    choose(u"busCombo"_s, int(hw::BusI2c));
    choose(u"mcuCombo"_s, u"avr"_s);
    auto *panel = child<ReaderPanel>(u"readerPanel"_s);
    QCOMPARE(panel->selectedReader(), u"rc522"_s);
    connectLoopback();
    // Its reader answers: nothing to set
    feedReaderSetting(R"([{"chip":"PN532","ver":"16","rf":["14a"],"bus":"i2c"}])", R"(["mfrc522","pn532"])");
    QCOMPARE(panel->selectedMcu(), u"esp8266_d1mini"_s);
    QCOMPARE(panel->selectedReader(), u"pn532"_s);
    QCOMPARE(panel->selectedBus(), int(hw::BusI2c));
    for (const QJsonObject &line : sentLines())
        QVERIFY(line.value(u"cmd"_s).toString() != u"cfgset"_s);
    m_window->connection()->close();
    choose(u"mcuCombo"_s, u"avr"_s);
    QCOMPARE(panel->selectedReader(), u"rc522"_s);
    // None answers: only its own setting goes out
    connectLoopback();
    feedReaderSetting("[{}]", R"(["mfrc522","pn532"])");
    QStringList settings;
    for (const QJsonObject &line : sentLines()) {
        if (line.value(u"cmd"_s).toString() == u"cfgset"_s)
            settings << line.value(u"value"_s).toString();
    }
    QCOMPARE(settings.size(), 1);
    QVERIFY2(settings.first().startsWith(u"pn532,i2c"_s), qPrintable(settings.first()));
}

void TestMainWindow::pn532Pins()
{
    auto *reader = child<QComboBox>(u"readerCombo"_s);
    auto *panel = child<ReaderPanel>(u"readerPanel"_s);
    auto *bus = child<QComboBox>(u"busCombo"_s);
    auto *note = child<QLabel>(u"pinNote"_s);
    reader->setCurrentIndex(reader->findData(u"pn532"_s));
    QVERIFY(bus->isVisibleTo(panel)); // SPI or I2C
    bus->setCurrentIndex(bus->findData(int(hw::BusSpi)));
    QCOMPARE(panel->pinGpio(u"SDA / SS"_s), 15);
    QVERIFY(!m_window->findChild<QComboBox *>(u"pin_RST"_s)); // RSTPD_N not wired
    QVERIFY(note->text().contains(u"PN532 module switches: 1 OFF, 2 ON for SPI."_s));
    QVERIFY(note->text().contains(u"SET0 on L, SET1 on H for SPI."_s));
    QVERIFY(note->text().contains(u"supply the PN532 with 3.3 V"_s));
    QVERIFY(!note->text().contains(u"CMD, CLK"_s)); // ESP32 only
    bus->setCurrentIndex(bus->findData(int(hw::BusI2c)));
    QCOMPARE(panel->pinGpio(u"SDA"_s), 4);
    QCOMPARE(panel->pinGpio(u"SCL"_s), 5);
    QCOMPARE(panel->pinGpio(u"RST"_s), -1);
    auto *address = child<QComboBox>(u"i2cAddressCombo"_s);
    QVERIFY(!address->isVisibleTo(panel));
    QCOMPARE(address->currentData().toInt(), 0x24);
    QVERIFY(note->text().contains(u"PN532 module switches: 1 ON, 2 OFF for I\u00B2C."_s));
    QVERIFY(note->text().contains(u"SET0 on H, SET1 on L for I\u00B2C."_s));
    auto *board = child<QComboBox>(u"mcuCombo"_s);
    const int before = board->currentIndex();
    board->setCurrentIndex(board->findData(u"esp32"_s));
    QVERIFY(note->text().contains(u"Leave the pins CMD, CLK and SD0 to SD3"_s));
    board->setCurrentIndex(before);
    // 8-bit AVR firmware: MFRC522 only
    auto *mcu = child<QComboBox>(u"mcuCombo"_s);
    mcu->setCurrentIndex(mcu->findData(u"avr"_s));
    QCOMPARE(panel->selectedReader(), u"rc522"_s);
    reader->setCurrentIndex(reader->findData(u"pn532"_s));
    QCOMPARE(panel->pinGpio(u"SDA / SS"_s), -1);
    QCOMPARE(panel->pinGpio(u"SDA"_s), -1);
    QVERIFY(!note->text().contains(u"PN532 module switches"_s));
}

void TestMainWindow::pn532Setting()
{
    auto *reader = child<QComboBox>(u"readerCombo"_s);
    auto *bus = child<QComboBox>(u"busCombo"_s);
    reader->setCurrentIndex(reader->findData(u"pn532"_s));
    bus->setCurrentIndex(bus->findData(int(hw::BusSpi)));
    connectLoopback();
    feedReaderSetting("[{}]");
    QList<QJsonObject> lines = sentLines();
    QCOMPARE(lines.size(), 1);
    QCOMPARE(lines[0].value(u"cmd"_s).toString(), u"cfgset"_s);
    QCOMPARE(lines[0].value(u"value"_s).toString(), u"pn532,spi,ss=15,rst=-1"_s);
    m_device->feed(u"{\"status\":\"error\",\"cmd\":\"cfgset\",\"id\":%1,\"code\":\"no_reader\","
                   "\"message\":\"No reader chip answers with this setting\"}\n"_s
                       .arg(lines[0].value(u"id"_s).toInt())
                       .toUtf8());
    for (const QJsonObject &line : sentLines()) {
        QCOMPARE(line.value(u"cmd"_s).toString(), u"subscribe"_s); // no retry
        m_device->feed(u"{\"status\":\"ok\",\"cmd\":\"subscribe\",\"id\":%1,\"events\":[\"progress\"]}\n"_s
                           .arg(line.value(u"id"_s).toInt())
                           .toUtf8());
    }
    bus->setCurrentIndex(bus->findData(int(hw::BusI2c)));
    lines = sentLines();
    QCOMPARE(lines.size(), 1);
    QCOMPARE(lines[0].value(u"value"_s).toString(), u"pn532,i2c,addr=36"_s);
}

// The firmware names the chips its setting accepts
void TestMainWindow::chipNotOnThisBoard_data()
{
    QTest::addColumn<QString>("id");
    QTest::addColumn<QByteArray>("chips");
    QTest::addColumn<bool>("accepted");
    const QByteArray noSpi = R"(["mfrc522","pn532","clrc663","pn7150","pn7160","st25r3916"])";
    QTest::newRow("pn5180, board without SPI") << u"pn5180"_s << noSpi << false;
    QTest::newRow("pn7160, board without SPI") << u"pn7160"_s << noSpi << true;
    for (const char *id : {"pn532", "clrc663", "pn5180", "pn7150", "pn7160", "st25r3916"})
        QTest::addRow("%s, mfrc522 only", id) << QString::fromLatin1(id) << R"(["mfrc522"])"_ba << false;
    QTest::newRow("no list") << u"pn532"_s << "null"_ba << false;
    QTest::newRow("rc522") << u"rc522"_s << R"(["mfrc522"])"_ba << true;
}

void TestMainWindow::chipNotOnThisBoard()
{
    QFETCH(QString, id);
    QFETCH(QByteArray, chips);
    QFETCH(bool, accepted);
    auto *reader = child<QComboBox>(u"readerCombo"_s);
    reader->setCurrentIndex(reader->findData(id));
    const QString note = u"This board cannot use the %1."_s.arg(reader->currentText());
    connectLoopback();
    // Said once per connection
    for (int i = 0; i < 2; ++i) {
        feedReaderSetting("[{}]", chips);
        bool setting = false;
        for (const QJsonObject &line : sentLines()) {
            setting = setting || line.value(u"cmd"_s).toString() == u"cfgset"_s;
            reply(line, {{u"status"_s, u"error"_s}, {u"code"_s, u"no_reader"_s}});
        }
        if (i == 0)
            QCOMPARE(setting, accepted);
        QCOMPARE(logText().count(note), accepted ? 0 : 1);
    }
}

void TestMainWindow::readerFollowsReportedPn532()
{
    auto *reader = child<QComboBox>(u"readerCombo"_s);
    auto *bus = child<QComboBox>(u"busCombo"_s);
    QCOMPARE(reader->currentData().toString(), u"rc522"_s);
    connectLoopback();
    feedReaderSetting(R"([{"chip":"PN532","ver":"16","rf":["14a"],"bus":"i2c"}])");
    QCOMPARE(reader->currentData().toString(), u"pn532"_s);
    QCOMPARE(bus->currentText(), u"I\u00B2C"_s);
    QList<QJsonObject> lines = sentLines();
    QCOMPARE(lines.size(), 1); // found: no cfgset
    QCOMPARE(lines[0].value(u"cmd"_s).toString(), u"subscribe"_s);
    // Back to an MFRC522 on SPI
    feedReaderSetting(R"([{"chip":"MFRC522","ver":"92","rf":["14a"],"raw":["crc","bits","nocrc"],"bus":"spi"}])");
    QCOMPARE(reader->currentData().toString(), u"rc522"_s);
    QCOMPARE(bus->currentText(), u"SPI"_s);
}

void TestMainWindow::clrc663Setting()
{
    auto *reader = child<QComboBox>(u"readerCombo"_s);
    auto *bus = child<QComboBox>(u"busCombo"_s);
    auto *note = child<QLabel>(u"pinNote"_s);
    reader->setCurrentIndex(reader->findData(u"clrc663"_s));
    bus->setCurrentIndex(bus->findData(int(hw::BusSpi)));
    QVERIFY(!m_window->findChild<QComboBox *>(u"pin_RST"_s)); // PDOWN pulled low on the module
    QVERIFY(note->text().contains(u"CLRC663 module switches: 1 OFF, 2 OFF for SPI."_s));
    QVERIFY(note->text().contains(u"Pin 3V3"_s));
    connectLoopback();
    feedReaderSetting("[{}]");
    QList<QJsonObject> lines = sentLines();
    QCOMPARE(lines.size(), 1);
    QCOMPARE(lines[0].value(u"value"_s).toString(), u"clrc663,spi,ss=15,rst=-1"_s);
    m_device->feed(u"{\"status\":\"error\",\"cmd\":\"cfgset\",\"id\":%1,\"code\":\"no_reader\","
                   "\"message\":\"No reader chip answers with this setting\"}\n"_s
                       .arg(lines[0].value(u"id"_s).toInt())
                       .toUtf8());
    for (const QJsonObject &line : sentLines()) {
        QCOMPARE(line.value(u"cmd"_s).toString(), u"subscribe"_s); // no retry
        m_device->feed(u"{\"status\":\"ok\",\"cmd\":\"subscribe\",\"id\":%1,\"events\":[\"progress\"]}\n"_s
                           .arg(line.value(u"id"_s).toInt())
                           .toUtf8());
    }
    // I2C: 01010xx, the module default 0x2B first
    bus->setCurrentIndex(bus->findData(int(hw::BusI2c)));
    auto *address = child<QComboBox>(u"i2cAddressCombo"_s);
    QVERIFY(!address->isEnabled()); // the setting is on its way
    QCOMPARE(address->count(), 4);
    QCOMPARE(address->currentData().toInt(), 0x2B);
    QVERIFY(note->text().contains(u"1 ON, 2 ON for I\u00B2C; address 0x2B"_s));
    lines = sentLines();
    QCOMPARE(lines.size(), 1);
    QCOMPARE(lines[0].value(u"value"_s).toString(), u"clrc663,i2c,addr=43"_s);
    m_device->feed(u"{\"status\":\"error\",\"cmd\":\"cfgset\",\"id\":%1,\"code\":\"no_reader\","
                   "\"message\":\"No reader chip answers with this setting\"}\n"_s
                       .arg(lines[0].value(u"id"_s).toInt())
                       .toUtf8());
    QVERIFY(address->isEnabled());
    address->setCurrentIndex(address->findData(0x28));
    lines = sentLines();
    QCOMPARE(lines.size(), 1);
    QCOMPARE(lines[0].value(u"value"_s).toString(), u"clrc663,i2c,addr=40"_s);
}

void TestMainWindow::readerFollowsReportedClrc663()
{
    auto *reader = child<QComboBox>(u"readerCombo"_s);
    auto *bus = child<QComboBox>(u"busCombo"_s);
    QCOMPARE(reader->currentData().toString(), u"rc522"_s);
    connectLoopback();
    feedReaderSetting(R"([{"chip":"MFRC630","ver":"1A","rf":["14a"],"bus":"i2c"}])");
    QCOMPARE(reader->currentData().toString(), u"clrc663"_s);
    QCOMPARE(bus->currentText(), u"I\u00B2C"_s);
    // An MFRC522 while the CLRC663 is chosen
    feedReaderSetting(R"([{"chip":"MFRC522","ver":"92","rf":["14a"],"raw":["crc","bits","nocrc"],"bus":"spi"}])");
    QCOMPARE(reader->currentData().toString(), u"rc522"_s);
    QCOMPARE(bus->currentText(), u"SPI"_s);
    // Unknown chip: the choice stays
    feedReaderSetting(R"([{"chip":"TRF7970A","rf":["14a"],"bus":"spi"}])");
    QCOMPARE(reader->currentData().toString(), u"rc522"_s);
}

void TestMainWindow::pn5180Setting()
{
    auto *reader = child<QComboBox>(u"readerCombo"_s);
    auto *panel = child<ReaderPanel>(u"readerPanel"_s);
    auto *note = child<QLabel>(u"pinNote"_s);
    reader->setCurrentIndex(reader->findData(u"pn5180"_s));
    QVERIFY(!child<QComboBox>(u"busCombo"_s)->isVisibleTo(panel)); // SPI only
    QCOMPARE(panel->pinGpio(u"BUSY"_s), 16); // D0, first free pin
    QCOMPARE(panel->pinGpio(u"RST"_s), 0);
    QVERIFY(note->text().contains(u"needs 5 V (up to 250 mA) and 3.3 V"_s));
    connectLoopback();
    feedReaderSetting("[{}]");
    QList<QJsonObject> lines = sentLines();
    QCOMPARE(lines.size(), 1);
    QCOMPARE(lines[0].value(u"value"_s).toString(), u"pn5180,spi,ss=15,busy=16,rst=0"_s);
    m_device->feed(u"{\"status\":\"error\",\"cmd\":\"cfgset\",\"id\":%1,\"code\":\"no_reader\","
                   "\"message\":\"No reader chip answers with this setting\"}\n"_s
                       .arg(lines[0].value(u"id"_s).toInt())
                       .toUtf8());
    for (const QJsonObject &line : sentLines())
        m_device->feed(u"{\"status\":\"ok\",\"cmd\":\"subscribe\",\"id\":%1,\"events\":[\"progress\"]}\n"_s
                           .arg(line.value(u"id"_s).toInt())
                           .toUtf8());
    // Another BUSY pin goes out at once
    auto *busy = child<QComboBox>(u"pin_BUSY"_s);
    busy->setCurrentIndex(busy->findData(5));
    lines = sentLines();
    QCOMPARE(lines.size(), 1);
    QCOMPARE(lines[0].value(u"value"_s).toString(), u"pn5180,spi,ss=15,busy=5,rst=0"_s);
    // Reported by the reader, RC522 chosen
    reader->setCurrentIndex(reader->findData(u"rc522"_s));
    sentLines();
    feedReaderSetting(R"([{"chip":"PN5180","ver":"41","rf":["14a"],"bus":"spi"}])");
    QCOMPARE(reader->currentData().toString(), u"pn5180"_s);
}

void TestMainWindow::pn71xxSetting()
{
    auto *reader = child<QComboBox>(u"readerCombo"_s);
    auto *panel = child<ReaderPanel>(u"readerPanel"_s);
    auto *bus = child<QComboBox>(u"busCombo"_s);
    auto *note = child<QLabel>(u"pinNote"_s);
    reader->setCurrentIndex(reader->findData(u"pn7160"_s));
    QVERIFY(bus->isVisibleTo(panel));
    QCOMPARE(panel->selectedBus(), int(hw::BusI2c)); // the usual module
    QCOMPARE(panel->pinGpio(u"IRQ"_s), 16); // D0, first free pin
    QCOMPARE(panel->pinGpio(u"VEN"_s), 0);  // the reset pin
    auto *address = child<QComboBox>(u"i2cAddressCombo"_s);
    QCOMPARE(address->count(), 4);
    QCOMPARE(address->currentData().toInt(), 0x28);
    QVERIFY(note->text().contains(u"IRQ and VEN must both be connected"_s));
    QVERIFY(note->text().contains(u"no I\u00B2C pull-ups"_s));
    connectLoopback();
    feedReaderSetting("[{}]");
    QList<QJsonObject> lines = sentLines();
    QCOMPARE(lines.size(), 1);
    QCOMPARE(lines[0].value(u"value"_s).toString(), u"pn7160,i2c,addr=40,irq=16,rst=0"_s);
    const auto refuse = [this](const QJsonObject &line) {
        m_device->feed(u"{\"status\":\"error\",\"cmd\":\"cfgset\",\"id\":%1,\"code\":\"no_reader\","
                       "\"message\":\"No reader chip answers with this setting\"}\n"_s
                           .arg(line.value(u"id"_s).toInt())
                           .toUtf8());
        for (const QJsonObject &l : sentLines())
            m_device->feed(u"{\"status\":\"ok\",\"cmd\":\"subscribe\",\"id\":%1,\"events\":[\"progress\"]}\n"_s
                               .arg(l.value(u"id"_s).toInt())
                               .toUtf8());
    };
    refuse(lines[0]);
    // PN7160B on SPI
    bus->setCurrentIndex(bus->findData(int(hw::BusSpi)));
    lines = sentLines();
    QCOMPARE(lines.size(), 1);
    QCOMPARE(lines[0].value(u"value"_s).toString(), u"pn7160,spi,ss=15,irq=16,rst=0"_s);
    QVERIFY(!note->text().contains(u"no I\u00B2C pull-ups"_s));
    refuse(lines[0]);
    // The PN7150 has I2C only
    reader->setCurrentIndex(reader->findData(u"pn7150"_s));
    QVERIFY(!bus->isVisibleTo(panel));
    lines = sentLines();
    QCOMPARE(lines.size(), 1);
    QCOMPARE(lines[0].value(u"value"_s).toString(), u"pn7150,i2c,addr=40,irq=16,rst=0"_s);
    QVERIFY(note->text().contains(u"PN7150 module: VBAT 3 to 5 V"_s));
}

void TestMainWindow::readerFollowsReportedPn71xx()
{
    auto *reader = child<QComboBox>(u"readerCombo"_s);
    connectLoopback();
    feedReaderSetting(R"([{"chip":"PN7161","ver":"05","rf":["14a"],"bus":"i2c"}])");
    QCOMPARE(reader->currentData().toString(), u"pn7160"_s);
    feedReaderSetting(R"([{"chip":"PN7150","ver":"A0","rf":["14a"],"bus":"i2c"}])");
    QCOMPARE(reader->currentData().toString(), u"pn7150"_s);
    feedReaderSetting(R"([{"chip":"PN7160","ver":"11","rf":["14a"],"bus":"spi"}])");
    QCOMPARE(reader->currentData().toString(), u"pn7160"_s);
    QCOMPARE(child<QComboBox>(u"busCombo"_s)->currentText(), u"SPI"_s);
}

void TestMainWindow::st25rSetting()
{
    auto *reader = child<QComboBox>(u"readerCombo"_s);
    auto *panel = child<ReaderPanel>(u"readerPanel"_s);
    auto *bus = child<QComboBox>(u"busCombo"_s);
    auto *note = child<QLabel>(u"pinNote"_s);
    reader->setCurrentIndex(reader->findData(u"st25r3916"_s));
    QVERIFY(bus->isVisibleTo(panel));
    QCOMPARE(panel->selectedBus(), int(hw::BusSpi));
    // IRQ: offered, not used unless chosen
    auto *irq = child<QComboBox>(u"pin_IRQ"_s);
    QCOMPARE(irq->itemData(0).toInt(), -1);
    QCOMPARE(irq->itemText(0), u"not used"_s);
    QCOMPARE(irq->currentIndex(), 0);
    QCOMPARE(panel->pinGpio(u"IRQ"_s), -1);
    QVERIFY(child<QComboBox>(u"pin_SDA / SS"_s)->findData(-1) < 0); // other pins: no such entry
    QVERIFY(note->text().contains(u"IRQ may stay unconnected."_s));
    QVERIFY(note->text().contains(u"ST25R3916 on SPI: the Elechouse module as delivered."_s));
    QVERIFY(note->text().contains(u"The Elechouse module needs 5 V"_s));
    QVERIFY(!note->text().contains(u"use the same pin"_s));
    QVERIFY(!note->text().contains(u"IRQ ="_s)); // no default pin to fall back to
    connectLoopback();
    feedReaderSetting("[{}]");
    QList<QJsonObject> lines = sentLines();
    QCOMPARE(lines.size(), 1);
    QCOMPARE(lines[0].value(u"value"_s).toString(), u"st25r3916,spi,ss=15,rst=-1"_s);
    const auto refuse = [this](const QJsonObject &line) {
        m_device->feed(u"{\"status\":\"error\",\"cmd\":\"cfgset\",\"id\":%1,\"code\":\"no_reader\","
                       "\"message\":\"No reader chip answers with this setting\"}\n"_s
                           .arg(line.value(u"id"_s).toInt())
                           .toUtf8());
        for (const QJsonObject &l : sentLines())
            m_device->feed(u"{\"status\":\"ok\",\"cmd\":\"subscribe\",\"id\":%1,\"events\":[\"progress\"]}\n"_s
                               .arg(l.value(u"id"_s).toInt())
                               .toUtf8());
    };
    refuse(lines[0]);
    // With the IRQ line on D0
    irq->setCurrentIndex(irq->findData(16));
    QCOMPARE(panel->pinGpio(u"IRQ"_s), 16);
    lines = sentLines();
    QCOMPARE(lines.size(), 1);
    QCOMPARE(lines[0].value(u"value"_s).toString(), u"st25r3916,spi,ss=15,irq=16,rst=-1"_s);
    refuse(lines[0]);
    // IRQ on the SS pin: note
    irq->setCurrentIndex(irq->findData(15));
    QVERIFY(note->text().contains(u"SDA / SS and IRQ use the same pin."_s));
    lines = sentLines();
    QCOMPARE(lines.size(), 1);
    refuse(lines[0]);
    irq->setCurrentIndex(0);
    QVERIFY(!note->text().contains(u"use the same pin"_s));
    lines = sentLines();
    QCOMPARE(lines.size(), 1);
    QCOMPARE(lines[0].value(u"value"_s).toString(), u"st25r3916,spi,ss=15,rst=-1"_s);
    refuse(lines[0]);
    // I2C: one address (M5Stack NFC Unit)
    bus->setCurrentIndex(bus->findData(int(hw::BusI2c)));
    lines = sentLines();
    QCOMPARE(lines.size(), 1);
    QCOMPARE(lines[0].value(u"value"_s).toString(), u"st25r3916,i2c,addr=80"_s);
    auto *address = child<QComboBox>(u"i2cAddressCombo"_s);
    QCOMPARE(address->count(), 1);
    QCOMPARE(address->currentData().toInt(), 0x50);
    QCOMPARE(panel->pinGpio(u"IRQ"_s), -1);
    QVERIFY(note->text().contains(u"M5Stack NFC Unit (5 V, no IRQ pin)"_s));
}

void TestMainWindow::readerFollowsReportedSt25r()
{
    auto *reader = child<QComboBox>(u"readerCombo"_s);
    auto *bus = child<QComboBox>(u"busCombo"_s);
    connectLoopback();
    feedReaderSetting(R"([{"chip":"ST25R3916B","ver":"31","rf":["14a"],"bus":"i2c"}])");
    QCOMPARE(reader->currentData().toString(), u"st25r3916"_s);
    QCOMPARE(bus->currentText(), u"I\u00B2C"_s);
    feedReaderSetting(R"([{"chip":"MFRC522","ver":"92","rf":["14a"],"raw":["crc","bits","nocrc"],"bus":"spi"}])");
    QCOMPARE(reader->currentData().toString(), u"rc522"_s);
    feedReaderSetting(R"([{"chip":"ST25R3916","ver":"2A","rf":["14a"],"bus":"spi"}])");
    QCOMPARE(reader->currentData().toString(), u"st25r3916"_s);
    QCOMPARE(bus->currentText(), u"SPI"_s);
    // Another chip of the family: unknown
    feedReaderSetting(R"([{"chip":"MFRC522","ver":"92","rf":["14a"],"raw":["crc","bits","nocrc"],"bus":"spi"}])");
    feedReaderSetting(R"([{"chip":"ST25R3917","rf":["14a"],"bus":"spi"}])");
    QCOMPARE(reader->currentData().toString(), u"rc522"_s);
}

void TestMainWindow::pn5180SupplyNotes_data()
{
    QTest::addColumn<QString>("mcu");
    QTest::addColumn<QString>("text");
    QTest::newRow("ESP32") << u"esp32"_s << u"The PN5180 module needs 5 V"_s;
    QTest::newRow("Pico") << u"rp2040"_s << u"The PN5180 module needs 5 V"_s;
}
void TestMainWindow::pn5180SupplyNotes()
{
    QFETCH(QString, mcu);
    QFETCH(QString, text);
    auto *reader = child<QComboBox>(u"readerCombo"_s);
    auto *mcuCombo = child<QComboBox>(u"mcuCombo"_s);
    auto *note = child<QLabel>(u"pinNote"_s);
    mcuCombo->setCurrentIndex(mcuCombo->findData(mcu));
    reader->setCurrentIndex(reader->findData(u"pn5180"_s));
    QVERIFY2(note->text().contains(text), qPrintable(note->text()));
    // Only for the PN5180
    reader->setCurrentIndex(reader->findData(u"rc522"_s));
    QVERIFY(!note->text().contains(u"PN5180"_s));
}

void TestMainWindow::busSelection()
{
    auto *panel = child<ReaderPanel>(u"readerPanel"_s);
    auto *bus = child<QComboBox>(u"busCombo"_s);
    auto *address = child<QComboBox>(u"i2cAddressCombo"_s);
    QVERIFY(bus->isVisibleTo(panel)); // RC522: SPI or I2C
    QVERIFY(!address->isVisibleTo(panel));
    QVERIFY(m_window->findChild<QComboBox *>(u"pin_SDA / SS"_s));
    bus->setCurrentIndex(bus->findData(int(hw::BusI2c)));
    QCOMPARE(panel->selectedBus(), int(hw::BusI2c));
    QVERIFY(!m_window->findChild<QComboBox *>(u"pin_SDA / SS"_s));
    QCOMPARE(panel->pinGpio(u"SDA"_s), 4);
    QCOMPARE(panel->pinGpio(u"RST"_s), 0);
    QVERIFY(address->isVisibleTo(panel));
    QCOMPARE(address->count(), 8);
    QCOMPARE(address->itemText(0), u"0x28"_s);
    QCOMPARE(address->itemText(7), u"0x2F"_s);
    QVERIFY(panel->pinNote().contains(u"I\u00B2C needs changes on the module"_s));
    {
        // Kept per reader
        ReaderPanel second(m_window->connection());
        QCOMPARE(second.selectedBus(), int(hw::BusI2c));
    }

    // Connected: every change goes to the reader
    connectLoopback();
    feedReaderSetting(R"([{"chip":"MFRC522","ver":"92","rf":["14a"],"bus":"i2c"}])");
    QList<QJsonObject> lines = sentLines();
    m_device->feed(u"{\"status\":\"ok\",\"cmd\":\"subscribe\",\"id\":%1,\"events\":[\"progress\"]}\n"_s
                       .arg(lines.last().value(u"id"_s).toInt())
                       .toUtf8());
    address->setCurrentIndex(address->findData(0x29));
    lines = sentLines();
    QCOMPARE(lines.size(), 1);
    QCOMPARE(lines[0].value(u"value"_s).toString(), u"mfrc522,i2c,addr=41,rst=0"_s);
    m_device->feed(u"{\"status\":\"ok\",\"cmd\":\"cfgset\",\"id\":%1,\"name\":\"reader\","
                   "\"value\":\"mfrc522,i2c,addr=41,rst=0\"}\n"_s
                       .arg(lines[0].value(u"id"_s).toInt())
                       .toUtf8());
    lines = sentLines(); // the ping after cfgset
    QCOMPARE(lines.size(), 1);
    QCOMPARE(lines[0].value(u"cmd"_s).toString(), u"ping"_s);
    m_device->feed(u"{\"status\":\"ok\",\"cmd\":\"ping\",\"id\":%1,\"device\":\"OmniSpool-ESP8266\","
                   "\"fw\":32,\"proto\":16,\"mcu\":\"ESP8266\",\"cmds\":[\"ping\",\"subscribe\","
                   "\"cfgset\"],\"events\":[\"progress\"],\"chips\":[\"mfrc522\"],"
                   "\"readers\":[{\"chip\":\"MFRC522\","
                   "\"rf\":[\"14a\"],\"bus\":\"i2c\"}]}\n"_s
                       .arg(lines[0].value(u"id"_s).toInt())
                       .toUtf8());
    // Changed during the new subscription: sent afterwards
    lines = sentLines();
    QCOMPARE(lines.size(), 1);
    QCOMPARE(lines[0].value(u"cmd"_s).toString(), u"subscribe"_s);
    auto *sda = child<QComboBox>(u"pin_SDA"_s);
    sda->setCurrentIndex(sda->findData(12));
    QVERIFY(sentLines().isEmpty());
    m_device->feed(u"{\"status\":\"ok\",\"cmd\":\"subscribe\",\"id\":%1,\"events\":[\"progress\"]}\n"_s
                       .arg(lines[0].value(u"id"_s).toInt())
                       .toUtf8());
    lines = sentLines();
    QCOMPARE(lines.size(), 1);
    QCOMPARE(lines[0].value(u"value"_s).toString(), u"mfrc522,i2c,sda=12,scl=5,addr=41,rst=0"_s);
}

void TestMainWindow::picoI2cPairNote()
{
    auto *mcu = child<QComboBox>(u"mcuCombo"_s);
    auto *panel = child<ReaderPanel>(u"readerPanel"_s);
    auto *reader = child<QComboBox>(u"readerCombo"_s);
    mcu->setCurrentIndex(mcu->findData(u"rp2040"_s));
    reader->setCurrentIndex(reader->findData(u"rfid2"_s));
    QCOMPARE(panel->pinGpio(u"SDA"_s), 4);
    QVERIFY(!panel->pinNote().contains(u"same I\u00B2C block"_s));
    auto *sda = child<QComboBox>(u"pin_SDA"_s);
    sda->setCurrentIndex(sda->findData(6)); // I2C1 SDA with I2C0 SCL
    QVERIFY(panel->pinNote().contains(u"same I\u00B2C block"_s));
    auto *scl = child<QComboBox>(u"pin_SCL"_s);
    scl->setCurrentIndex(scl->findData(7));
    QVERIFY(!panel->pinNote().contains(u"same I\u00B2C block"_s));
}

void TestMainWindow::duplicatePinWarningAndPersistence()
{
    auto *rst = child<QComboBox>(u"pin_RST"_s);
    rst->setCurrentIndex(rst->findData(15));
    auto *panel = child<ReaderPanel>(u"readerPanel"_s);
    QVERIFY(panel->pinNote().contains(u"SDA / SS and RST use the same pin."_s));
    rst->setCurrentIndex(rst->findData(5));
    QVERIFY(!panel->pinNote().contains(u"same pin"_s));
    ReaderPanel second(m_window->connection());
    QCOMPARE(second.pinGpio(u"RST"_s), 5);
}

void TestMainWindow::plannedButtonsDisabled()
{
    // Flashing is implemented for the ESP8266
    auto *flash = child<QPushButton>(u"flashButton"_s);
    QVERIFY(flash->isEnabled());
    QCOMPARE(flash->text(), u"Flash firmware"_s);
    // Not planned, only waiting for a reader
    QVERIFY(!child<QPushButton>(u"openSpoolWrite"_s)->isEnabled());
    connectLoopback();
    QVERIFY(child<QPushButton>(u"openSpoolWrite"_s)->isEnabled());
    QVERIFY(child<QPushButton>(u"openSpoolRead"_s)->isEnabled());
}

void TestMainWindow::connectAndDeviceLabel()
{
    auto *device = child<QLabel>(u"deviceLabel"_s);
    auto *connectButton = child<QPushButton>(u"connectButton"_s);
    connectLoopback();
    QCOMPARE(connectButton->text(), u"Disconnect"_s);
    QVERIFY(!child<QComboBox>(u"mcuCombo"_s)->isEnabled());
    m_device->feed(R"({"status":"ready","device":"OmniSpool-ESP8266","fw":9})" "\n");
    QCOMPARE(device->text(), u"Firmware: v9"_s);
    QVERIFY(logText().contains(u"Reader connected."_s) && !logText().contains(u"Reader ready."_s));
    m_window->connection()->close();
    QCOMPARE(connectButton->text(), u"Connect"_s);
    QVERIFY(!device->isVisibleTo(m_window));
    QVERIFY(child<QComboBox>(u"mcuCombo"_s)->isEnabled());
}

void TestMainWindow::busyDisablesActions()
{
    fillActionInputs();
    connectLoopback();
    QVERIFY(ping());
    const QStringList actions = readerActions();
    for (const QString &name : actions)
        QVERIFY2(!child<QPushButton>(name)->isEnabled(), qPrintable(name));
    m_device->feedReply(R"({"status":"ok","device":"D","fw":9})" "\n");
    for (const QString &name : actions)
        QVERIFY2(child<QPushButton>(name)->isEnabled(), qPrintable(name));
}

void TestMainWindow::sectorScanOutput()
{
    QVERIFY(!child<QPushButton>(u"scanButton"_s)->isEnabled()); // needs a reader
    connectLoopback();
    feedReader();
    FakeClassic tag(64);
    // Declined: nothing is sent
    QTest::mouseClick(child<QPushButton>(u"scanButton"_s), Qt::LeftButton);
    const QStringList asked = dialogsDuring([&] { answerCheck(tag); }, {u"Cancel"_s});
    QCOMPARE(asked.size(), 1);
    QVERIFY2(asked.first().contains(u"writes the first block of each sector back unchanged"_s), qPrintable(asked.first()));
    QVERIFY(m_device->takeWritten().isEmpty());
    QVERIFY(child<QPlainTextEdit>(u"toolsOutput"_s)->toPlainText().endsWith(u"\nCancelled."_s));
    // Another tag: refused without a question
    FakeNtag ntag = ntagFake("NTAG215", "E1103E00", 255, QByteArray(504, '\0'));
    QTest::mouseClick(child<QPushButton>(u"scanButton"_s), Qt::LeftButton);
    QVERIFY(dialogsDuring([&] { answerCheck(ntag); }, {}).isEmpty());
    QVERIFY(m_device->takeWritten().isEmpty());

    QTest::mouseClick(child<QPushButton>(u"scanButton"_s), Qt::LeftButton);
    QCOMPARE(dialogsDuring([&] { answerCheck(tag); }, {u"Start scan"_s}).size(), 1);
    QCOMPARE(tag.writes, 0);
    const QJsonObject scan = sent();
    QCOMPARE(scan.value(u"cmd"_s).toString(), u"scan"_s);
    m_device->feedReply(R"({"status":"ok","uid":"AA","type":"MIFARE_1K","sectors":[)"
                   R"({"s":1,"key":"FFFFFFFFFFFF","slot":"A","read":true,"write":true},)"
                   R"({"s":2,"key":"-","slot":"-","read":false,"write":false}]})" "\n");
    const QString out = child<QPlainTextEdit>(u"toolsOutput"_s)->toPlainText();
    QVERIFY(out.contains(u"Scan of tag UID AA, type MIFARE_1K:"_s));
    QVERIFY(out.contains(u"Sector  1: key FFFFFFFFFFFF (A), read: yes, write: yes"_s));
    QVERIFY(out.contains(u"Sector  2: key            - (-), read: NO, write: NO"_s));
    QVERIFY(out.contains(u"1 of 2 sectors writable."_s));

    // Disconnected during the scan
    QTest::mouseClick(child<QPushButton>(u"scanButton"_s), Qt::LeftButton);
    QCOMPARE(dialogsDuring([&] { answerCheck(tag); }, {u"Start scan"_s}).size(), 1);
    QCOMPARE(sent().value(u"cmd"_s).toString(), u"scan"_s);
    m_window->connection()->close();
    QTRY_VERIFY(child<QPlainTextEdit>(u"toolsOutput"_s)
                    ->toPlainText().endsWith(u"Error: The connection to the reader was lost."_s));
}

void TestMainWindow::kdfValidatesUid()
{
    auto *uid = child<QLineEdit>(u"kdfUid"_s);
    auto *out = child<QPlainTextEdit>(u"toolsOutput"_s);
    auto *button = child<QPushButton>(u"kdfButton"_s);
    // Works without a reader
    QVERIFY(button->isEnabled());
    for (const auto &bad : {u"12345"_s, u"0011223344"_s, QString()}) {
        out->clear();
        uid->setText(bad);
        button->click();
        QVERIFY2(out->toPlainText().contains(u"Invalid UID"_s), qPrintable(bad));
    }
    const QByteArray key1 = BambuDump::deriveKeysA(QByteArray::fromHex("4DD364F4")).at(1);
    const QString line = u"Sector  1: "_s + QString::fromLatin1(key1.toHex().toUpper());
    uid->setText(u"4d:d3:64:f4"_s);
    button->click();
    QVERIFY(out->toPlainText().contains(line));
    // Nothing is sent to a connected one
    connectLoopback();
    feedReader();
    out->clear();
    button->click();
    QVERIFY(out->toPlainText().contains(line));
    QVERIFY(m_device->takeWritten().isEmpty());
}

void TestMainWindow::consoleSendsAndShowsLines()
{
    connectLoopback();
    auto *input = child<QLineEdit>(u"consoleInput"_s);
    auto *out = child<QPlainTextEdit>(u"consoleOutput"_s);
    input->setText(u"not json"_s);
    QTest::mouseClick(child<QPushButton>(u"consoleSend"_s), Qt::LeftButton);
    QVERIFY(out->toPlainText().contains(u"Not a JSON object"_s));
    QVERIFY(m_device->takeWritten().isEmpty());
    const auto send = [&](const QString &line) {
        input->setText(line);
        QTest::mouseClick(child<QPushButton>(u"consoleSend"_s), Qt::LeftButton);
        return m_device->takeWritten();
    };
    const QString ping = u"{\"cmd\":\"ping\"}"_s;
    const QByteArray sentPing = R"({"cmd":"ping"})" "\n";
    // Asks before the first one, without passwords
    const QString secret = u"{\"cmd\":\"ntagread\",\"pwd\":\"5A6B7C8D\"}"_s;
    const QString asked = dialogDuring([&] { QVERIFY(send(secret).isEmpty()); }, u"No"_s);
    QVERIFY2(asked.contains(u"skip every check"_s) && asked.contains(u"***"_s), qPrintable(asked));
    QVERIFY(!asked.contains(u"5A6B7C8D"_s));
    QCOMPARE(input->text(), secret);
    answerNextMessageBox(QMessageBox::Yes);
    QCOMPARE(send(ping), sentPing);
    QVERIFY(input->text().isEmpty());
    QCOMPARE(send(ping), sentPing); // asked only once
    m_device->feed("hello\n");
    QVERIFY(out->toPlainText().contains(u"> {\"cmd\":\"ping\"}"_s));
    QVERIFY(out->toPlainText().contains(u"< hello"_s));
    // A new connection asks again
    m_window->connection()->close();
    QVERIFY(!child<QPushButton>(u"consoleSend"_s)->isEnabled());
    connectLoopback();
    answerNextMessageBox(QMessageBox::No);
    QVERIFY(send(ping).isEmpty());
    answerNextMessageBox(QMessageBox::Yes);
    QCOMPARE(send(ping), sentPing);
}

void TestMainWindow::bambuCloneFlow()
{
    selectBambuVariant();

    QVERIFY(!child<QPushButton>(u"bambuClone"_s)->isEnabled()); // needs a reader
    // Not identified yet: no check, no write
    connectLoopback();
    QTest::mouseClick(child<QPushButton>(u"bambuClone"_s), Qt::LeftButton);
    QVERIFY(logText().contains(u"The reader has not identified itself yet"_s));
    QVERIFY(!logText().contains(u"OmniSpool needs version 32"_s));
    QVERIFY(m_device->takeWritten().isEmpty());
    // Old firmware: no check, no write
    feedOldFirmware();
    QTest::mouseClick(child<QPushButton>(u"bambuClone"_s), Qt::LeftButton);
    QVERIFY(logText().contains(u"OmniSpool needs version 32 or newer"_s));
    QVERIFY(m_device->takeWritten().isEmpty());

    feedReader();
    FakeClassic card(64);
    card.block0Writable = true;
    QTest::mouseClick(child<QPushButton>(u"bambuClone"_s), Qt::LeftButton);
    answerNextMessageBox(QMessageBox::No);
    answerCheck(card);
    QVERIFY(logText().contains(u"Cancelled."_s)); // check passed
    QCOMPARE(card.writes, 0);
}

void TestMainWindow::bambuCloneGen4()
{
    selectBambuVariant();
    connectLoopback();
    feedReader();
    FakeClassic card(64);
    card.gen4 = true;
    QTest::mouseClick(child<QPushButton>(u"bambuClone"_s), Qt::LeftButton);
    answerCheck(card);
    m_cardUid = u"3A1C6DAE"_s;
    int steps = 0;
    BarCheck bar(m_window->connection()->processes());
    const QJsonObject verify = answerMagicSteps(&steps);
    QCOMPARE(steps, 65);
    // Writing and comparing share one bar
    QVERIFY(bar.steps.size() > 25 && bar.steps.last() == 50);
    const QString uid = clonedUid();
    QVERIFY(!uid.isEmpty());
    answerBambuRead(uid, storedBlocks("PLA", uid), verify);
    QCOMPARE(bar.last, u"Write Bambu clone"_s);
    QVERIFY(bar.steps.size() > 40 && bar.steps.last() >= 95);
    QVERIFY(logText().contains(u"Bambu clone written and checked."_s));
    answerAmsCheck(false);
    QVERIFY(m_device->takeWritten().isEmpty());

    // Not empty: only after a yes
    card.memory.replace(16, 4, "data");
    QString before = uid;
    for (const bool yes : {false, true}) {
        QTest::mouseClick(child<QPushButton>(u"bambuClone"_s), Qt::LeftButton);
        // Another dump each time
        const QString picked = clonedUid();
        QVERIFY2(!picked.isEmpty() && picked != before, qPrintable(picked));
        before = picked;
        answerDialogs({yes ? u"Write tag"_s : u"Cancel"_s});
        answerCheck(card);
        m_cardUid = u"3A1C6DAE"_s;
        QTRY_VERIFY(!QApplication::activeModalWidget());
        QCOMPARE(sent().value(u"cmd"_s).toString(), yes ? u"select"_s : QString());
    }
    QCOMPARE(card.writes, 0);
}

void TestMainWindow::bambuCloneVerifyFails()
{
    selectBambuVariant();
    connectLoopback();
    feedReader();
    FakeClassic card(64);
    card.gen4 = true;
    QTest::mouseClick(child<QPushButton>(u"bambuClone"_s), Qt::LeftButton);
    answerCheck(card);
    m_cardUid = u"3A1C6DAE"_s;
    int steps = 0;
    QJsonObject verify = answerMagicSteps(&steps);
    answerBambuRead(clonedUid(), storedBlocks("PETG", clonedUid()), verify);
    QVERIFY(logText().contains(u"The clone was not written correctly."_s));

    // Two repeats, found again five times
    QTest::mouseClick(child<QPushButton>(u"bambuClone"_s), Qt::LeftButton);
    answerCheck(card);
    m_cardUid = u"3A1C6DAE"_s;
    reply(sent(), {{u"status"_s, u"ok"_s}, {u"uid"_s, u"3A1C6DAE"_s}});
    QString data;
    for (int i = 0; i < 3 * 6; ++i) {
        if (i > 0 && i % 3 == 0) {
            const QJsonObject check = sent();
            QCOMPARE(check.value(u"cmd"_s).toString(), u"select"_s);
            QCOMPARE(check.value(u"timeout"_s).toInt(), 5000);
            reply(check, {{u"status"_s, u"ok"_s}, {u"uid"_s, u"3A1C6DAE"_s}});
        }
        const QJsonObject block0 = sent();
        QVERIFY(i == 0 || block0.value(u"data"_s).toString() == data);
        data = block0.value(u"data"_s).toString();
        QVERIFY(!logText().contains(u"Writing the clone failed"_s) && !logText().contains(u"Reader error"_s));
        if (i == 0)
            reply(block0, {{u"status"_s, u"error"_s}, {u"code"_s, u"read_failed"_s}, {u"message"_s, u"Receive error"_s}});
        else
            reply(block0, {{u"status"_s, u"ok"_s}, {u"uid"_s, u"3A1C6DAE"_s}, {u"data"_s, u""_s}, {u"bits"_s, 0}});
    }
    QVERIFY(logText().contains(u"Writing the clone failed: The tag gave an unexpected answer."_s));
    QVERIFY(m_device->takeWritten().isEmpty());

    // Another card after the check: nothing written
    QTest::mouseClick(child<QPushButton>(u"bambuClone"_s), Qt::LeftButton);
    answerCheck(card);
    m_cardUid = u"3A1C6DAE"_s;
    const QJsonObject bound = sent();
    QCOMPARE(bound.value(u"cmd"_s).toString(), u"select"_s);
    reply(bound, {{u"status"_s, u"ok"_s}, {u"uid"_s, u"11223344"_s}});
    QVERIFY(logText().contains(
        u"Tag 11223344 is on the reader instead of tag 3A1C6DAE; nothing written."_s));
    QVERIFY(m_device->takeWritten().isEmpty());
}

void TestMainWindow::bambuCloneRefusesGen1()
{
    selectBambuVariant();
    connectLoopback();
    feedReader();
    // The check refuses before writing
    FakeClassic gen1(64);
    gen1.gen1a = true;
    QTest::mouseClick(child<QPushButton>(u"bambuClone"_s), Qt::LeftButton);
    answerCheck(gen1);
    QVERIFY(logText().contains(u"Bambu Lab: nothing written. The AMS rejects Gen 1 tags."_s));
    QVERIFY(m_device->takeWritten().isEmpty());
    QCOMPARE(gen1.writes, 0);
    FakeClassic longUid(64);
    longUid.uid = u"04AABBCCDDEEFF"_s;
    longUid.block0Writable = true;
    QTest::mouseClick(child<QPushButton>(u"bambuClone"_s), Qt::LeftButton);
    answerCheck(longUid);
    QVERIFY(logText().contains(u"4-byte UID"_s));
    QVERIFY(m_device->takeWritten().isEmpty());

    // Gen 2 card that cannot be emptied
    FakeClassic used(64);
    used.block0Writable = true;
    used.setTrailer(5, QByteArray::fromHex("123456789ABC"), QByteArray::fromHex("7F0788"), 0x40,
                    mfc::transportKey());
    QTest::mouseClick(child<QPushButton>(u"bambuClone"_s), Qt::LeftButton);
    answerCheck(used);
    QVERIFY(logText().contains(u"Bambu Lab: nothing written. Sector 5: no known key fits."_s));
    QVERIFY(m_device->takeWritten().isEmpty());
    QCOMPARE(used.writes, 0);
}

void TestMainWindow::bambuCloneCuidAsksFirst()
{
    writeHexDumps();
    selectBambuVariant();
    connectLoopback();
    feedReader();
    FakeClassic card(64);
    card.block0Writable = true;
    QTest::mouseClick(child<QPushButton>(u"bambuClone"_s), Qt::LeftButton);
    answerNextMessageBox(QMessageBox::No);
    answerCheck(card);
    QVERIFY(logText().contains(u"Cancelled."_s));
    QVERIFY(m_device->takeWritten().isEmpty());

    QTest::mouseClick(child<QPushButton>(u"bambuClone"_s), Qt::LeftButton);
    answerNextMessageBox(QMessageBox::Yes);
    answerCheck(card);
    const QJsonObject write = sent();
    QCOMPARE(write.value(u"cmd"_s).toString(), u"mfcwrite"_s);
    QCOMPARE(write.value(u"block0"_s).toBool(), true);
    reply(write, {{u"status"_s, u"error"_s}, {u"code"_s, u"tag_lost"_s}, {u"block"_s, 0}});
    const QJsonObject look = sent(); // its UID tells whether it is written
    QCOMPARE(look.value(u"cmd"_s).toString(), u"select"_s);
    reply(look, {{u"status"_s, u"error"_s}, {u"code"_s, u"no_tag"_s}});
    QVERIFY(m_device->takeWritten().isEmpty());

    // No "magic": not probed, nothing is written
    card.probesMagic = false;
    QTest::mouseClick(child<QPushButton>(u"bambuClone"_s), Qt::LeftButton);
    answerCheck(card);
    QVERIFY(logText().contains(u"cannot write clones yet"_s));
    QVERIFY(m_device->takeWritten().isEmpty());
}

void TestMainWindow::bambuCloneNeedsMagicProbes()
{
    selectBambuVariant();
    connectLoopback();
    feedReaderSetting(R"([{"chip":"PN532","ver":"16","rf":["14a"],"raw":["crc"],"bus":"spi"}])");
    for (const QJsonObject &line : sentLines())
        m_device->feed(u"{\"status\":\"ok\",\"cmd\":\"subscribe\",\"id\":%1,\"events\":[\"progress\"]}\n"_s
                           .arg(line.value(u"id"_s).toInt())
                           .toUtf8());
    FakeClassic card(64);
    card.block0Writable = true;
    card.probesMagic = false;
    QTest::mouseClick(child<QPushButton>(u"bambuClone"_s), Qt::LeftButton);
    answerCheck(card);
    QVERIFY(logText().contains(u"The PN532 cannot write clones yet."_s));
    QVERIFY(sent().isEmpty());
    QCOMPARE(card.writes, 0);
}

void TestMainWindow::bambuCloneUfuidSeals()
{
    selectBambuVariant();
    connectLoopback();
    feedReader();
    FakeClassic card(64);
    card.extraMagic = {u"gen1a"_s, u"uscuid"_s};
    // Without the tick the button stays off
    QTest::mouseClick(child<QPushButton>(u"bambuClone"_s), Qt::LeftButton);
    answerDialogs({u"Write and lock"_s});
    answerCheck(card);
    m_cardUid = u"3A1C6DAE"_s;
    QVERIFY(logText().contains(u"Cancelled."_s));
    QVERIFY(sent().isEmpty());
    QTest::mouseClick(child<QPushButton>(u"bambuClone"_s), Qt::LeftButton);
    answerNextMessageBox(QMessageBox::Yes);
    answerCheck(card);
    m_cardUid = u"3A1C6DAE"_s;
    int steps = 0;
    const QJsonObject verify = answerMagicSteps(&steps);
    QCOMPARE(steps, 5 + 128 + 1);
    const QString uid = clonedUid();
    answerBambuRead(uid, storedBlocks("PLA", uid), verify);
    const QJsonObject check = answerMagicSteps(&steps, uid);
    QCOMPARE(steps, 8);
    reply(check, {{u"status"_s, u"ok"_s}, {u"uid"_s, uid}, {u"type"_s, u"MIFARE_1K"_s},
                  {u"magic"_s, QJsonArray{u"gen1a"_s}}});
    QVERIFY(logText().contains(u"The tag may not be sealed."_s));
    QVERIFY(m_device->takeWritten().isEmpty());

    // Second card: seal confirmed
    card.extraMagic = {u"uscuid"_s};
    QTest::mouseClick(child<QPushButton>(u"bambuClone"_s), Qt::LeftButton);
    answerNextMessageBox(QMessageBox::Yes);
    answerCheck(card);
    m_cardUid = u"3A1C6DAE"_s;
    const QJsonObject verify2 = answerMagicSteps(&steps);
    answerBambuRead(clonedUid(), storedBlocks("PLA", clonedUid()), verify2);
    const QJsonObject check2 = answerMagicSteps(&steps, clonedUid());
    reply(check2, {{u"status"_s, u"ok"_s}, {u"uid"_s, clonedUid()}, {u"type"_s, u"MIFARE_1K"_s},
                   {u"magic"_s, QJsonArray{}}});
    QVERIFY(logText().contains(u"Bambu clone written, checked and sealed."_s));
}

// 64 blocks as a reader returns them
static QJsonArray readBack(const FakeClassic &card)
{
    QJsonArray read;
    for (int b = 0; b < 64; ++b) {
        QByteArray block = card.block(b);
        if (b % 4 == 3)
            block.replace(0, 6, QByteArray(6, '\0')); // key A reads 00
        read.append(QString::fromLatin1(block.toHex().toUpper()));
    }
    return read;
}

void TestMainWindow::bambuCloneMfcwrite()
{
    writeHexDumps();
    selectBambuVariant();
    connectLoopback();
    feedReader();
    FakeClassic card(64);
    card.block0Writable = true;
    QTest::mouseClick(child<QPushButton>(u"bambuClone"_s), Qt::LeftButton);
    answerNextMessageBox(QMessageBox::Yes);
    answerCheck(card);
    // Block 0 alone, on the checked card
    const QJsonObject first = sent();
    QCOMPARE(first.value(u"cmd"_s).toString(), u"mfcwrite"_s);
    QCOMPARE(first.value(u"block"_s).toInt(-1), 0);
    QCOMPARE(first.value(u"block0"_s).toBool(), true);
    QCOMPARE(first.value(u"key"_s).toString(), u"FFFFFFFFFFFF"_s);
    QCOMPARE(first.value(u"uid"_s).toString(), u"3A1C6DAE"_s);
    QCOMPARE(first.value(u"data"_s).toString().size(), 32);
    m_device->feed(QJsonDocument(card.handle(first)).toJson(QJsonDocument::Compact) + '\n');
    const QString uid = card.uid;
    QVERIFY(uid == u"0A0B0C0D"_s || uid == u"1A2B3C4D"_s);
    QCOMPARE(clonedUid(), uid);
    // Then blocks 1-63 in one line, new UID
    const QJsonObject rest = sent();
    QCOMPARE(rest.value(u"cmd"_s).toString(), u"mfcwrite"_s);
    QCOMPARE(rest.value(u"block"_s).toInt(), 1);
    QCOMPARE(rest.value(u"data"_s).toString().size(), 63 * 32);
    QCOMPARE(rest.value(u"uid"_s).toString(), uid);
    QVERIFY(!rest.contains(u"block0"_s));
    m_device->feed(QJsonDocument(card.handle(rest)).toJson(QJsonDocument::Compact) + '\n');
    QCOMPARE(card.memory, hexDump(uid));

    // Read back, then the AMS check
    const QJsonObject verify = sent();
    answerBambuRead(uid, readBack(card), verify);
    QVERIFY(logText().contains(u"Bambu clone written and checked."_s));
    const QJsonObject probe = sent();
    QCOMPARE(probe.value(u"cmd"_s).toString(), u"mfcwprobe"_s);
    answerNextMessageBox(QMessageBox::Ok);
    m_device->feed(QJsonDocument(card.handle(probe)).toJson(QJsonDocument::Compact) + '\n');
    QVERIFY(logText().contains(u"Warning: Do not put this tag into the AMS"_s));
    QVERIFY(m_device->takeWritten().isEmpty());
}

void TestMainWindow::bambuCloneMfcwriteShortLines()
{
    writeHexDumps();
    selectBambuVariant();
    connectLoopback();
    feedReader(650);
    // Block 0 refused: nothing else is sent
    FakeClassic refusing(64);
    refusing.extraMagic = {u"fuid"_s};
    QTest::mouseClick(child<QPushButton>(u"bambuClone"_s), Qt::LeftButton);
    answerNextMessageBox(QMessageBox::Yes);
    answerCheck(refusing);
    QJsonObject cmd = sent();
    QCOMPARE(cmd.value(u"block"_s).toInt(-1), 0);
    m_device->feed(QJsonDocument(refusing.handle(cmd)).toJson(QJsonDocument::Compact) + '\n');
    QVERIFY(logText().contains(u"Writing the clone failed: write_failed"_s));
    QVERIFY(m_device->takeWritten().isEmpty());
    QCOMPARE(refusing.memory, FakeClassic(64).memory);

    // Short lines: whole sectors per mfcwrite
    FakeClassic card(64);
    card.extraMagic = {u"fuid"_s};
    card.block0Writable = true;
    QTest::mouseClick(child<QPushButton>(u"bambuClone"_s), Qt::LeftButton);
    answerNextMessageBox(QMessageBox::Yes);
    answerCheck(card);
    cmd = sent();
    QCOMPARE(cmd.value(u"block0"_s).toBool(), true);
    m_device->feed(QJsonDocument(card.handle(cmd)).toJson(QJsonDocument::Compact) + '\n');
    int next = 1;
    int lines = 0;
    for (;;) {
        const QByteArray line = m_device->takeWritten();
        cmd = QJsonDocument::fromJson(line).object();
        if (cmd.value(u"cmd"_s).toString() != u"mfcwrite"_s)
            break;
        QVERIFY2(line.trimmed().size() <= 650, line.left(60).constData());
        QCOMPARE(cmd.value(u"block"_s).toInt(), next);
        next += int(cmd.value(u"data"_s).toString().size() / 32);
        QCOMPARE(next % 4, 0);
        ++lines;
        m_device->feed(QJsonDocument(card.handle(cmd)).toJson(QJsonDocument::Compact) + '\n');
    }
    QCOMPARE(next, 64);
    QCOMPARE(lines, 4);
    QCOMPARE(cmd.value(u"cmd"_s).toString(), u"select"_s); // read back
    QCOMPARE(card.memory, hexDump(card.uid));
}

// Another dump is picked; the tag keeps its
void TestMainWindow::bambuCloneFuidGoesOn()
{
    writeHexDumps();
    selectBambuVariant();
    connectLoopback();
    feedReader();
    FakeClassic card(64);
    card.extraMagic = {u"fuid"_s};
    card.block0Writable = true;
    QTest::mouseClick(child<QPushButton>(u"bambuClone"_s), Qt::LeftButton);
    answerNextMessageBox(QMessageBox::Yes);
    answerCheck(card);
    m_device->feed(QJsonDocument(card.handle(sent())).toJson(QJsonDocument::Compact) + '\n');
    const QString uid = card.uid;
    QCOMPARE(clonedUid(), uid);
    failTwice(sent(), {{u"status"_s, u"error"_s}, {u"code"_s, u"no_tag"_s}, {u"message"_s, u"No tag detected"_s}});
    QVERIFY(m_device->takeWritten().isEmpty());
    // From now on it looks like any tag
    card.extraMagic.clear();
    card.block0Writable = false;
    QTest::mouseClick(child<QPushButton>(u"bambuClone"_s), Qt::LeftButton);
    QVERIFY(clonedUid() != uid);
    answerCheck(card);
    QCOMPARE(clonedUid(), uid);
    const QJsonObject rest = sent();
    QCOMPARE(rest.value(u"cmd"_s).toString(), u"mfcwrite"_s);
    QCOMPARE(rest.value(u"block"_s).toInt(-1), 1);
    QCOMPARE(rest.value(u"uid"_s).toString(), uid);
    QVERIFY(!rest.contains(u"block0"_s));
    m_device->feed(QJsonDocument(card.handle(rest)).toJson(QJsonDocument::Compact) + '\n');
    QCOMPARE(card.memory, hexDump(uid));
}

void TestMainWindow::bambuReadSplit()
{
    connectLoopback();
    feedReader(300);
    FakeClassic tag(64);
    makeBambuTag(tag, false);
    QTest::mouseClick(child<QPushButton>(u"bambuRead"_s), Qt::LeftButton);
    // select, then mfcread with keys from the UID
    const QList<QByteArray> lines = answerAllLines([&tag](const QJsonObject &c) { return tag.handle(c); });
    QCOMPARE(lines.size(), 17);
    QVERIFY(lines.first().contains(R"("cmd":"select")"));
    for (const QByteArray &l : lines.mid(1))
        QVERIFY2(l.contains(R"("cmd":"mfcread")") && l.size() <= 300, l.constData());
    QVERIFY(logText().contains(u"Tag saved:"_s));
    const BambuDump dump = BambuDumpStore().readDump(u"C0FFEE01"_s);
    QVERIFY(dump.isValid());
    for (int b = 0; b < 64; ++b) {
        const QByteArray want = tag.block(b);
        const QByteArray got = dump.data.mid(b * 16, 16);
        // Trailers: key A derived, key B unreadable
        QVERIFY2(b % 4 == 3 ? got.left(10) == want.left(10) : got == want, qPrintable(QString::number(b)));
    }
    QVERIFY(!m_window->connection()->isBusy());

    // Not a Bambu tag: analysis hint
    FakeClassic other(64);
    QTest::mouseClick(child<QPushButton>(u"bambuRead"_s), Qt::LeftButton);
    answerAllLines([&other](const QJsonObject &c) { return other.handle(c); });
    QVERIFY(logText().contains(u"This is no Bambu Lab tag or clone."_s));
    QVERIFY(!logText().contains(u"Bambu key not accepted"_s));
    QVERIFY(!m_window->connection()->isBusy());
}

void TestMainWindow::openSpoolNtagShortLines()
{
    connectLoopback();
    feedReader(300);
    fillOpenSpoolForm();
    FakeNtag tag = ntagFake("NTAG216", "00000000", 255, QByteArray(888, '\0'));
    tag.replyLimit = 301;
    child<QPushButton>(u"openSpoolWrite"_s)->click();
    answerDialogs({u"check:I know that this cannot be undone."_s, u"Write tag"_s});
    passNtagCheck(tag);
    const QList<QByteArray> lines = answerAllLines([&tag](const QJsonObject &c) { return tag.handle(c); });
    QVERIFY(!lines.isEmpty());
    for (const QByteArray &l : lines)
        QVERIFY2(l.size() <= 300, l.left(60).constData());
    QVERIFY(tag.rangedReads > 0);
    QVERIFY(logText().contains(u"OpenSpool data written."_s));
    QCOMPARE(tag.cc, QByteArray::fromHex("E1106D00"));
    bool found = false;
    OpenSpoolData d;
    QString error;
    QVERIFY(openspool::fromNdefMessage(ndef::findTlvMessage(tag.data, &found), &d, &error));
    QCOMPARE(d.colorHex, u"112233"_s);

    // Read back in ranges
    child<QLineEdit>(u"colorHex"_s)->setText(u"445566"_s);
    child<QPushButton>(u"openSpoolRead"_s)->click();
    answerAllLines([&tag](const QJsonObject &c) {
        QJsonObject r = tag.handle(c);
        if (c.value(u"cmd"_s).toString() == u"select"_s)
            r.insert(u"type"_s, u"ULTRALIGHT_NTAG"_s);
        return r;
    });
    QCOMPARE(child<QLineEdit>(u"colorHex"_s)->text(), u"112233"_s);
    QVERIFY(!m_window->connection()->isBusy());
}

void TestMainWindow::openSpoolMfcShortLines()
{
    connectLoopback();
    feedReader(300);
    fillOpenSpoolForm();
    FakeClassic tag(64);
    child<QPushButton>(u"openSpoolWrite"_s)->click();
    answerSelect("3A1C6DAE", "MIFARE_1K", "08", "[]");
    const QList<QByteArray> lines = answerAllLines([&tag](const QJsonObject &c) { return tag.handle(c); });
    for (const QByteArray &l : lines)
        QVERIFY2(l.size() <= 300, l.left(60).constData());
    QVERIFY(logText().contains(u"OpenSpool data written."_s));
    QCOMPARE(tag.block(7), QByteArray::fromHex("D3F7D3F7D3F77F078840FFFFFFFFFFFF"));
    child<QLineEdit>(u"colorHex"_s)->setText(u"445566"_s);
    child<QPushButton>(u"openSpoolRead"_s)->click();
    answerSelect("3A1C6DAE", "MIFARE_1K", "08", "[]");
    answerAllLines([&tag](const QJsonObject &c) { return tag.handle(c); });
    QCOMPARE(child<QLineEdit>(u"colorHex"_s)->text(), u"112233"_s);
}

void TestMainWindow::bambuAmsCheckAfterClone()
{
    // Dumps with known sector 0 keys
    writeHexDumps();
    selectBambuVariant();
    connectLoopback();
    feedReader();
    // Clones, returns the first write probe
    const auto clone = [this](FakeClassic &card) {
        QTest::mouseClick(child<QPushButton>(u"bambuClone"_s), Qt::LeftButton);
        answerNextMessageBox(QMessageBox::Yes);
        answerCheck(card);
        QJsonObject cmd = sent();
        for (; cmd.value(u"cmd"_s).toString() == u"mfcwrite"_s; cmd = sent())
            m_device->feed(QJsonDocument(card.handle(cmd)).toJson(QJsonDocument::Compact) + '\n');
        answerBambuRead(card.uid, readBack(card), cmd);
        return sent();
    };
    FakeClassic card(64);
    card.block0Writable = true;

    // Key A, then key B: both refused
    const QJsonObject probeA = clone(card);
    QCOMPARE(probeA.value(u"cmd"_s).toString(), u"mfcwprobe"_s);
    QCOMPARE(probeA.value(u"block"_s).toInt(-1), 0);
    QCOMPARE(probeA.value(u"key"_s).toString(),
             QString::fromLatin1(BambuDump::deriveKeysA(QByteArray::fromHex(card.uid.toLatin1())).at(0).toHex().toUpper()));
    QCOMPARE(probeA.value(u"uid"_s).toString(), card.uid);
    QVERIFY(!probeA.contains(u"keyb"_s));
    reply(probeA, {{u"status"_s, u"ok"_s}, {u"block"_s, 0}, {u"writable"_s, false}});
    const QJsonObject probeB = sent();
    QCOMPARE(probeB.value(u"key"_s).toString(), u"B1B2B3B4B5B6"_s);
    QCOMPARE(probeB.value(u"keyb"_s).toBool(), true);
    reply(probeB, {{u"status"_s, u"ok"_s}, {u"block"_s, 0}, {u"writable"_s, false}});
    QVERIFY(logText().contains(u"The AMS cannot overwrite this tag."_s));
    QVERIFY(m_device->takeWritten().isEmpty());

    // Second card: key A may write block 0
    FakeClassic second(64);
    second.block0Writable = true;
    const QJsonObject probe2 = clone(second);
    QCOMPARE(probe2.value(u"cmd"_s).toString(), u"mfcwprobe"_s);
    answerNextMessageBox(QMessageBox::Ok);
    reply(probe2, {{u"status"_s, u"ok"_s}, {u"block"_s, 0}, {u"writable"_s, true}});
    QVERIFY(logText().contains(u"Warning: Do not put this tag into the AMS"_s));
    QVERIFY(m_device->takeWritten().isEmpty());
}

void TestMainWindow::bambuAmsCheckButton()
{
    auto *check = child<QPushButton>(u"bambuAmsCheck"_s);
    QVERIFY(!check->isEnabled()); // needs a reader
    connectLoopback();
    feedReader();

    // Nothing read or chosen: it reads the tag
    const QString keyA = QString::fromLatin1(
        BambuDump::deriveKeysA(QByteArray::fromHex("C0FFEE01")).at(0).toHex().toUpper());
    QTest::mouseClick(check, Qt::LeftButton);
    answerSelect("C0FFEE01", "MIFARE_1K", "08", "[]");
    const QJsonObject probe = sent();
    QCOMPARE(probe.value(u"cmd"_s).toString(), u"mfcwprobe"_s);
    QCOMPARE(probe.value(u"key"_s).toString(), keyA);
    QCOMPARE(probe.value(u"uid"_s).toString(), u"C0FFEE01"_s);
    // Another tag: its keys do not fit
    const QJsonObject refused{{u"status"_s, u"error"_s}, {u"code"_s, u"auth_failed"_s},
                              {u"message"_s, u"Authentication failed"_s}, {u"block"_s, 0}};
    reply(probe, refused);
    const QJsonObject again = sent(); // once more
    QCOMPARE(again.value(u"cmd"_s).toString(), u"mfcwprobe"_s);
    QCOMPARE(again.value(u"key"_s).toString(), keyA);
    QVERIFY(!logText().contains(u"This is no Bambu Lab tag or clone."_s));
    reply(again, refused);
    QVERIFY(logText().contains(u"This is no Bambu Lab tag or clone."_s));
    QVERIFY(m_device->takeWritten().isEmpty());

    // Key B without valid answer
    QTest::mouseClick(check, Qt::LeftButton);
    answerSelect("C0FFEE01", "MIFARE_1K", "08", "[]");
    reply(sent(), {{u"status"_s, u"ok"_s}, {u"block"_s, 0}, {u"writable"_s, false}});
    const QJsonObject probeB = sent();
    QVERIFY(probeB.value(u"keyb"_s).toBool());
    failTwice(probeB, {{u"status"_s, u"error"_s}, {u"code"_s, u"tag_lost"_s},
                       {u"message"_s, u"No valid answer to the write probe"_s}, {u"block"_s, 0}});
    QVERIFY(logText().contains(u"AMS check without result."_s));
    QVERIFY(!logText().contains(u"The AMS cannot overwrite this tag."_s));

    // No MIFARE Classic 1K: no probe
    QTest::mouseClick(check, Qt::LeftButton);
    answerSelect("04AABBCCDDEEFF", "ULTRALIGHT_NTAG", "00", "[]");
    QVERIFY(m_device->takeWritten().isEmpty());

    // Chip without write probe: nothing is sent
    feedReaderSetting(R"([{"chip":"PN532","ver":"16","rf":["14a"],"raw":["crc"],"bus":"spi"}])");
    for (const QJsonObject &line : sentLines())
        reply(line, {{u"status"_s, u"ok"_s}});
    QTest::mouseClick(check, Qt::LeftButton);
    QVERIFY(logText().contains(u"This reader cannot check for AMS safety."_s));
    QVERIFY(m_device->takeWritten().isEmpty());
}

// Names the missing files before asking
void TestMainWindow::flashWithoutShippedFirmware()
{
    QTemporaryDir dir, own;
    prepareFlash(own);
    const auto restore = qScopeGuard([] {
        for (const char *name : {"OMNISPOOL_FIRMWARE_DIR", "OMNISPOOL_ESPTOOL", "FAKE_ESPTOOL_ARGS"})
            qunsetenv(name);
    });
    qputenv("OMNISPOOL_FIRMWARE_DIR", QDir::toNativeSeparators(dir.path()).toUtf8());
    const QString missing = u"This program has no firmware for the ESP8266."_s;
    connectLoopback();
    feedReader(); // current enough: no word about it
    QVERIFY(!logText().contains(missing));
    feedOldFirmware();
    QVERIFY2(logText().contains(missing), qPrintable(logText()));
    QVERIFY(!updateBoxShown());

    auto *flash = child<QPushButton>(u"flashButton"_s);
    QString text;
    QTimer::singleShot(0, this, [&text] {
        auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        if (!box)
            return;
        text = box->text();
        box->reject();
    });
    const qsizetype named = logText().count(missing);
    flash->click();
    QVERIFY2(text.contains(missing) && text.contains(u"ESP8266"_s), qPrintable(text));
    QCOMPARE(logText().count(missing), named); // the box tells it
    QVERIFY(m_window->connection()->isOpen());

    // The dialog starts in the firmware folder
    QString folder;
    answerDialogs({u"Choose file..."_s});
    QTimer::singleShot(50, this, [&folder] {
        auto *dialog = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
        if (!dialog)
            return;
        folder = dialog->directory().absolutePath();
        dialog->reject();
    });
    flash->click();
    QCOMPARE(QDir(folder), QDir(dir.path()));
    QVERIFY(!QFile::exists(own.filePath(u"args.txt"_s)));

    // Own file: flashed after the usual question
    const QString file = own.filePath(u"OmniSpool-esp8266_d1mini.bin"_s);
    answerDialogs({u"Choose file..."_s, u"file:"_s + file, u"Flash"_s});
    flash->click();
    QTRY_VERIFY(logText().contains(u"Firmware written."_s));
    QCOMPARE(flashArgs(own).last(), file);

    // Shipped: only the update is offered
    qputenv("OMNISPOOL_FIRMWARE_DIR", QDir::toNativeSeparators(own.path()).toUtf8());
    const qsizetype none = logText().count(u"has no firmware for"_s);
    connectLoopback();
    feedOldFirmware();
    QCOMPARE(logText().count(u"has no firmware for"_s), none);
}

void TestMainWindow::flashFirmwareFlow()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    prepareFlash(dir);
    const auto restore = qScopeGuard([] {
        for (const char *name : {"OMNISPOOL_FIRMWARE_DIR", "OMNISPOOL_ESPTOOL", "FAKE_ESPTOOL_ARGS"})
            qunsetenv(name);
    });
    const QString argsFile = dir.filePath(u"args.txt"_s);
    const auto writtenArgs = [&argsFile] {
        QFile f(argsFile);
        return f.open(QIODevice::ReadOnly)
                   ? QString::fromUtf8(f.readAll()).split(u'\n', Qt::SkipEmptyParts)
                   : QStringList();
    };
    auto *flash = child<QPushButton>(u"flashButton"_s);
    QVERIFY(flash->isEnabled());
    connectLoopback();
    feedReader();

    // Cancel: nothing runs
    answerNextMessageBox(QMessageBox::Cancel);
    QTest::mouseClick(flash, Qt::LeftButton);
    QVERIFY(!QFile::exists(argsFile));
    QVERIFY(m_window->connection()->isOpen());

    // Shipped firmware: reader closed, written, reopened
    answerDialogs({u"Flash"_s});
    auto *status = m_window->findChild<ProcessStatus *>(u"processStatus"_s);
    QSignalSpy statusChanged(m_window->connection()->processes(), &ProcessTracker::changed);
    QStringList flashSteps;
    const ProcessTracker *tracker = m_window->connection()->processes();
    const QMetaObject::Connection stepWatch = connect(tracker, &ProcessTracker::changed, this,
                                                      [&flashSteps, tracker] {
        const QString step = tracker->step();
        if (!step.isEmpty() && (flashSteps.isEmpty() || flashSteps.last() != step))
            flashSteps.append(step);
    });
    QTest::mouseClick(flash, Qt::LeftButton);
    QVERIFY(!m_window->connection()->isOpen());
    QVERIFY(!flash->isEnabled());
    QVERIFY(!child<QPushButton>(u"connectButton"_s)->isEnabled());
    QCOMPARE(status->text(), u"Flash firmware"_s);
    QTRY_VERIFY(logText().contains(u"Firmware written. Connecting to OMNISPOOL_TEST_NO_PORT ..."_s));
    // begin, progress 0/50/100, end
    QVERIFY2(statusChanged.size() >= 4, qPrintable(QString::number(statusChanged.size())));
    QVERIFY(!m_window->connection()->processes()->isActive());
    disconnect(stepWatch);
    // esptool phases of the fake run
    QCOMPARE(flashSteps, (QStringList{u"Connect to the controller"_s, u"Write the firmware"_s,
                                      u"Restart the controller"_s}));
    QTRY_COMPARE(status->percent(), -1);
    QCOMPARE(status->step(), QString());
    QVERIFY(!logText().contains(u"esptool: "_s)); // only after a failure
    QVERIFY(!logText().contains(u"esptool: Writing at"_s));
    QVERIFY(logText().contains(u"Could not open OMNISPOOL_TEST_NO_PORT"_s));
    QVERIFY(flash->isEnabled());
    QStringList args = writtenArgs();
    QCOMPARE(args.mid(args.size() - 3),
             (QStringList{u"write-flash"_s, u"0x0"_s,
                          QDir(dir.path()).filePath(u"OmniSpool-esp8266_d1mini.bin"_s)}));
    QVERIFY(args.contains(u"esp8266"_s));
    connectLoopback();
    m_device->feed(R"({"status":"ready","device":"OmniSpool-ESP8266","fw":14,"proto":)"
                   + QByteArray::number(SP_PROTOCOL_VERSION) + "}\n");
    QVERIFY(logText().contains(u"OK: the reader runs the new firmware v14."_s));
    // Only the first identification counts
    m_device->feed(R"({"status":"ready","device":"OmniSpool-ESP8266","fw":12,"proto":15})" "\n");
    QVERIFY(!logText().contains(u"Warning: the reader reports"_s));
    QVERIFY(answerUpdateBox(u"Later"_s)); // protocol 15 is too old

    // Different version after flashing
    answerDialogs({u"Flash"_s});
    QTest::mouseClick(flash, Qt::LeftButton);
    QTRY_COMPARE(logText().count(u"Firmware written."_s), 2);
    connectLoopback();
    m_device->feed(R"({"status":"ready","device":"OmniSpool-ESP8266","fw":12,"proto":15})" "\n");
    QVERIFY(logText().contains(u"Warning: the reader reports firmware v12, expected v14."_s));
    QVERIFY(answerUpdateBox(u"Later"_s));

    // Own file: no version check
    const QString own = dir.filePath(u"own.bin"_s);
    QFile ownFile(own);
    QVERIFY(ownFile.open(QIODevice::WriteOnly));
    ownFile.write(QByteArray(16, '\xE9'));
    ownFile.close();
    answerDialogs({u"Other file..."_s, u"file:"_s + own, u"Flash"_s});
    QTest::mouseClick(flash, Qt::LeftButton);
    QTRY_COMPARE(logText().count(u"Firmware written."_s), 3);
    args = writtenArgs();
    QCOMPARE(QFileInfo(args.last()).canonicalFilePath(), QFileInfo(own).canonicalFilePath());
    connectLoopback();
    m_device->feed(R"({"status":"ready","device":"OmniSpool-ESP8266","fw":13,"proto":15})" "\n");
    QCOMPARE(logText().count(u"runs the new firmware"_s), 1);
    QCOMPARE(logText().count(u"Warning: the reader reports"_s), 1);
    QVERIFY(answerUpdateBox(u"Later"_s));
}

// One UF2 block, pico-sdk boot/uf2.h
static QByteArray uf2Block(quint32 family)
{
    QByteArray b(512, '\0');
    qToLittleEndian(0x0A324655u, b.data());
    qToLittleEndian(0x9E5D5157u, b.data() + 4);
    qToLittleEndian(0x00002000u, b.data() + 8);
    qToLittleEndian(family, b.data() + 28);
    qToLittleEndian(0x0AB16F30u, b.data() + 508);
    return b;
}

void TestMainWindow::flashPicoFlow()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    prepareFlash(dir);
    const QString drive = dir.filePath(u"RPI-RP2"_s);
    QVERIFY(QDir().mkpath(drive));
    QFile info(QDir(drive).filePath(u"INFO_UF2.TXT"_s));
    QVERIFY(info.open(QIODevice::WriteOnly));
    info.write("UF2 Bootloader v3.0\nModel: Raspberry Pi RP2\nBoard-ID: RPI-RP2\n");
    info.close();
    qputenv("OMNISPOOL_UF2_DRIVES", QDir::toNativeSeparators(drive).toUtf8());
    const auto restore = qScopeGuard([] {
        for (const char *name : {"OMNISPOOL_FIRMWARE_DIR", "OMNISPOOL_ESPTOOL", "FAKE_ESPTOOL_ARGS",
                                 "OMNISPOOL_UF2_DRIVES"})
            qunsetenv(name);
    });
    const QByteArray image = uf2Block(0xe48bff56u) + uf2Block(0xe48bff56u);
    QFile uf2(dir.filePath(u"OmniSpool-rp2040.uf2"_s));
    QVERIFY(uf2.open(QIODevice::WriteOnly));
    uf2.write(image);
    uf2.close();
    QFile json(dir.filePath(u"OmniSpool-rp2040.json"_s));
    QVERIFY(json.open(QIODevice::WriteOnly));
    json.write(R"({"mcu":"rp2040","fw":33,"proto":16})");
    json.close();
    m_window->findChild<FirmwareFlasher *>()->setUf2Timeout(300);
    auto *mcu = child<QComboBox>(u"mcuCombo"_s);
    mcu->setCurrentIndex(mcu->findData(u"rp2040"_s));
    auto *flash = child<QPushButton>(u"flashButton"_s);
    QVERIFY(flash->isEnabled());

    // Question names the drive, not the port
    QString question;
    QTimer::singleShot(0, [&question] {
        auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        QVERIFY(box);
        question = box->text();
        for (QAbstractButton *b : box->buttons()) {
            if (b->text() == u"Flash"_s)
                b->click();
        }
    });
    QTest::mouseClick(flash, Qt::LeftButton);
    QVERIFY(question.startsWith(u"Write the OmniSpool firmware v33 to the RP2040 (Pico / Pico W)?"_s));
    QVERIFY(question.contains(u"Hold BOOTSEL"_s));
    QVERIFY(!question.contains(u"OMNISPOOL_TEST_NO_PORT"_s));
    QTRY_VERIFY_WITH_TIMEOUT(logText().contains(u"Firmware written."_s), 5000);
    QFile written(QDir(drive).filePath(u"OmniSpool.uf2"_s));
    QVERIFY(written.open(QIODevice::ReadOnly));
    QCOMPARE(written.readAll(), image);
    written.close();
    QVERIFY(!logText().contains(u"UF2: "_s)); // only after a failure
    QVERIFY(!QFile::exists(dir.filePath(u"args.txt"_s))); // no esptool
    QVERIFY(!m_window->connection()->processes()->isActive());

    // Wrong chip: refused, nothing written
    QVERIFY(QFile::remove(QDir(drive).filePath(u"OmniSpool.uf2"_s)));
    const QString other = dir.filePath(u"pico2.uf2"_s);
    QFile otherFile(other);
    QVERIFY(otherFile.open(QIODevice::WriteOnly));
    otherFile.write(uf2Block(0xe48bff57u) + uf2Block(0xe48bff59u));
    otherFile.close();
    answerDialogs({u"Other file..."_s, u"file:"_s + other, u"Flash"_s});
    QTest::mouseClick(flash, Qt::LeftButton);
    QTRY_VERIFY(logText().contains(
        u"Flashing failed: The UF2 file is not for the RP2040."_s));
    QVERIFY(!QFile::exists(QDir(drive).filePath(u"OmniSpool.uf2"_s)));

    // Reader reports RP2040 with older firmware: offer
    connectLoopback();
    m_device->feed(R"({"status":"ready","device":"OmniSpool-RP2040","fw":32,"proto":16,"mcu":"RP2040"})" "\n");
    QCOMPARE(flash->text(), u"Update firmware: v32 → v33"_s);
    m_device->feed(R"({"status":"ready","device":"OmniSpool-RP2350","fw":32,"proto":16,"mcu":"RP2350"})" "\n");
    QCOMPARE(flash->text(), u"Flash firmware"_s); // nothing shipped for it
}

void TestMainWindow::firmwareUpdateNotice()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    prepareFlash(dir);
    const auto restore = qScopeGuard([] {
        for (const char *name : {"OMNISPOOL_FIRMWARE_DIR", "OMNISPOOL_ESPTOOL", "FAKE_ESPTOOL_ARGS"})
            qunsetenv(name);
    });
    shipFirmware(dir, u"esp8266_d1mini"_s, 34, SP_PROTOCOL_VERSION);
    auto *update = child<QPushButton>(u"flashButton"_s);
    const QString plain = u"Flash firmware"_s, offered = u"Update firmware: v33 → v34"_s;
    QCOMPARE(update->text(), plain);

    // Older firmware, current protocol: notice, no question
    connectLoopback();
    feedReader();
    QCOMPARE(update->text(), offered);
    QVERIFY(update->isDefault());
    QVERIFY(update->isEnabled());
    QVERIFY(!updateBoxShown());

    // Same, newer, unknown chip, bad version: none
    const char *noOffer[] = {
        R"({"status":"ready","device":"OmniSpool-ESP8266","fw":34,"proto":19,"mcu":"ESP8266"})",
        R"({"status":"ready","device":"OmniSpool-ESP8266","fw":35,"proto":19})",
        R"({"status":"ready","device":"Other","fw":3,"proto":19,"mcu":"RP2040"})",
        R"({"status":"ready","device":"Other","fw":3,"proto":19,"mcu":""})",
        R"({"status":"ready","device":"OmniSpool-ESP8266","proto":19})",
        R"({"status":"ready","device":"OmniSpool-ESP8266","fw":"33","proto":19})",
        R"({"status":"ready","device":"OmniSpool-ESP8266","fw":-1,"proto":19})",
    };
    for (const char *line : noOffer) {
        feedReader();
        QCOMPARE(update->text(), offered);
        m_device->feed(QByteArray(line) + '\n');
        QVERIFY2(update->text() == plain, line);
        QVERIFY2(!update->isDefault(), line);
    }

    // Disconnecting ends the offer
    feedReader();
    m_window->connection()->close();
    QCOMPARE(update->text(), plain);

    // It asks first; cancel writes nothing
    connectLoopback();
    feedReader();
    answerNextMessageBox(QMessageBox::Cancel);
    QTest::mouseClick(update, Qt::LeftButton);
    QVERIFY(!QFile::exists(dir.filePath(u"args.txt"_s)));
    QVERIFY(m_window->connection()->isOpen());

    answerDialogs({u"Flash"_s});
    QTest::mouseClick(update, Qt::LeftButton);
    QTRY_VERIFY(logText().contains(u"Firmware written."_s));
    QCOMPARE(update->text(), plain);
    QStringList args = flashArgs(dir);
    QVERIFY(args.contains(u"esp8266"_s));
    QCOMPARE(args.last(), QDir(dir.path()).filePath(u"OmniSpool-esp8266_d1mini.bin"_s));
    connectLoopback();
    m_device->feed(R"({"status":"ready","device":"OmniSpool-ESP8266","fw":34,"proto":19,"mcu":"ESP8266"})" "\n");
    QVERIFY(logText().contains(u"OK: the reader runs the new firmware v34."_s));
    QCOMPARE(update->text(), plain);

    // Reader reports another chip: its firmware, its MCU
    shipFirmware(dir, u"esp32s3"_s, 34, SP_PROTOCOL_VERSION);
    auto *mcu = child<QComboBox>(u"mcuCombo"_s);
    QCOMPARE(mcu->currentData().toString(), u"esp8266_d1mini"_s);
    m_device->feed(R"({"status":"ready","device":"OmniSpool-ESP32-S3","fw":33,"proto":19,"mcu":"ESP32-S3"})" "\n");
    QCOMPARE(update->text(), offered);
    answerDialogs({u"Flash"_s});
    QTest::mouseClick(update, Qt::LeftButton);
    QCOMPARE(mcu->currentData().toString(), u"esp32s3"_s);
    QTRY_COMPARE(logText().count(u"Firmware written."_s), 2);
    args = flashArgs(dir);
    QVERIFY(args.contains(u"esp32s3"_s));
    QCOMPARE(args.last(), QDir(dir.path()).filePath(u"OmniSpool-esp32s3.bin"_s));

    // Unknown board image: no offer, sidebar unchanged
    connectLoopback();
    mcu->setCurrentIndex(mcu->findData(u"esp8266_d1mini"_s));
    m_device->feed(R"({"status":"ready","device":"OmniSpool-ESP32-S3","fw":33,"proto":19,"mcu":"ESP32-S3",)"
                   R"("board":"esp32s3_unknown_board"})" "\n");
    QCOMPARE(update->text(), plain);
    QVERIFY(!updateBoxShown());
    const QString unknownText = FirmwareUpdate::unknownBoard(u"esp32s3_unknown_board"_s);
    QCOMPARE(logText().count(unknownText), 1); // says why
    QCOMPARE(mcu->currentData().toString(), u"esp8266_d1mini"_s);
    // Known board image: chosen, its own firmware offered
    shipFirmware(dir, u"rp2040_mks_thr"_s, 34, SP_PROTOCOL_VERSION);
    QVERIFY(QFile::rename(dir.filePath(u"OmniSpool-rp2040_mks_thr.bin"_s),
                          dir.filePath(u"OmniSpool-rp2040_mks_thr.uf2"_s)));
    m_device->feed(R"({"status":"ready","device":"OmniSpool-RP2040","fw":33,"proto":19,"mcu":"RP2040",)"
                   R"("board":"rp2040_mks_thr"})" "\n");
    QCOMPARE(mcu->currentData().toString(), u"rp2040_mks_thr"_s);
    QCOMPARE(update->text(), offered);
    // Board without mcu: the board decides
    mcu->setCurrentIndex(mcu->findData(u"esp8266_d1mini"_s));
    m_device->feed(R"({"status":"ready","device":"OmniSpool-RP2040","fw":33,"proto":19,"board":"rp2040_mks_thr"})" "\n");
    QCOMPARE(mcu->currentData().toString(), u"rp2040_mks_thr"_s);
    QCOMPARE(update->text(), offered);
    // Unknown board, sidebar on its chip: no offer
    mcu->setCurrentIndex(mcu->findData(u"esp32s3"_s));
    m_device->feed(R"({"status":"ready","device":"OmniSpool-ESP32-S3","fw":33,"proto":19,"mcu":"ESP32-S3",)"
                   R"("board":"esp32s3_unknown_board"})" "\n");
    QCOMPARE(update->text(), plain);
    QCOMPARE(mcu->currentData().toString(), u"esp32s3"_s);
    // The button refuses, nothing written
    QFile::remove(dir.filePath(u"args.txt"_s));
    QCOMPARE(logText().count(unknownText + u" Nothing written."_s), 0);
    QTest::mouseClick(update, Qt::LeftButton);
    QCOMPARE(logText().count(unknownText + u" Nothing written."_s), 1);
    QVERIFY(flashArgs(dir).isEmpty());
    // ES3C40P image: only its own firmware offered
    shipFirmware(dir, u"esp32s3"_s, 1003, SP_PROTOCOL_VERSION); // newer general image
    const QByteArray es3c40p = R"({"status":"ready","device":"OmniSpool-ESP32-S3","fw":1001,"proto":19,)"
                               R"("mcu":"ESP32-S3","board":"esp32s3_lcdwiki_es3c40p"})" "\n";
    m_device->feed(es3c40p);
    QCOMPARE(mcu->currentData().toString(), u"esp32s3_lcdwiki_es3c40p"_s);
    QCOMPARE(update->text(), plain);
    shipFirmware(dir, u"esp32s3_lcdwiki_es3c40p"_s, 1002, SP_PROTOCOL_VERSION);
    m_device->feed(es3c40p);
    QCOMPARE(update->text(), u"Update firmware: v1001 → v1002"_s);
    answerDialogs({u"Flash"_s});
    QTest::mouseClick(update, Qt::LeftButton);
    QTRY_COMPARE(logText().count(u"Firmware written."_s), 3);
    args = flashArgs(dir);
    QCOMPARE(args.mid(0, 2), (QStringList{u"--chip"_s, u"esp32s3"_s}));
    QCOMPARE(args.last(), QDir(dir.path()).filePath(u"OmniSpool-esp32s3_lcdwiki_es3c40p.bin"_s));
}

void TestMainWindow::firmwareUpdateNeeded()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    prepareFlash(dir);
    const auto restore = qScopeGuard([] {
        for (const char *name : {"OMNISPOOL_FIRMWARE_DIR", "OMNISPOOL_ESPTOOL", "FAKE_ESPTOOL_ARGS"})
            qunsetenv(name);
    });
    shipFirmware(dir, u"esp8266_d1mini"_s, 33, SP_PROTOCOL_VERSION);
    auto *flash = child<QPushButton>(u"flashButton"_s);
    const QString offered = u"Update firmware: v31 → v33"_s;

    // Protocol 15: question; later writes nothing
    connectLoopback();
    feedOldFirmware();
    QVERIFY(updateBoxShown());
    QCOMPARE(flash->text(), offered);
    QVERIFY(answerUpdateBox(u"Later"_s));
    QTRY_VERIFY(!updateBoxShown());
    QVERIFY(!QFile::exists(dir.filePath(u"args.txt"_s)));
    QCOMPARE(flash->text(), offered);
    QVERIFY(m_window->connection()->isOpen());

    // Shipped firmware no newer in protocol: notice only
    shipFirmware(dir, u"esp8266_d1mini"_s, 33, 15);
    feedOldFirmware();
    QVERIFY(!updateBoxShown());
    QCOMPARE(flash->text(), offered);

    // Disconnecting closes the question
    shipFirmware(dir, u"esp8266_d1mini"_s, 34, SP_PROTOCOL_VERSION);
    feedOldFirmware();
    QVERIFY(updateBoxShown());
    m_window->connection()->close();
    QVERIFY(!updateBoxShown());

    // Update now: flashes without a second question
    connectLoopback();
    feedOldFirmware();
    QVERIFY(answerUpdateBox(u"Update now"_s));
    QVERIFY(!m_window->connection()->isOpen());
    QTRY_VERIFY(logText().contains(u"Firmware written."_s));
    const QStringList args = flashArgs(dir);
    QVERIFY(args.contains(u"esp8266"_s));
    QCOMPARE(args.last(), QDir(dir.path()).filePath(u"OmniSpool-esp8266_d1mini.bin"_s));
    connectLoopback();
    m_device->feed(R"({"status":"ready","device":"OmniSpool-ESP8266","fw":34,"proto":)"
                   + QByteArray::number(SP_PROTOCOL_VERSION) + R"(,"mcu":"ESP8266"})" "\n");
    QVERIFY(logText().contains(u"OK: the reader runs the new firmware v34."_s));
    QVERIFY(!updateBoxShown());
    QCOMPARE(flash->text(), u"Flash firmware"_s);

    // Tool missing: said, nothing written
    QVERIFY(QFile::remove(dir.filePath(u"args.txt"_s)));
    qputenv("OMNISPOOL_ESPTOOL", dir.filePath(u"none"_s).toUtf8());
    feedOldFirmware();
    QVERIFY(answerUpdateBox(u"Update now"_s));
    QTRY_VERIFY(logText().contains(u"esptool not found."_s));
    QVERIFY(!QFile::exists(dir.filePath(u"args.txt"_s)));
    QVERIFY(m_window->connection()->isOpen());
}

// The reader reports again after every setting
void TestMainWindow::firmwareUpdateToldOnce()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    prepareFlash(dir);
    const auto restore = qScopeGuard([] {
        for (const char *name : {"OMNISPOOL_FIRMWARE_DIR", "OMNISPOOL_ESPTOOL", "FAKE_ESPTOOL_ARGS"})
            qunsetenv(name);
    });
    const QByteArray old = R"({"status":"ready","device":"OmniSpool-ESP8266","fw":31,"proto":15,"mcu":"ESP8266",)"
                           R"("cmds":["ping"]})" "\n";
    const auto warnings = [this] { return logText().count(u"older than this program"_s); };
    auto *flash = child<QPushButton>(u"flashButton"_s);

    // A line in the log
    connectLoopback();
    m_device->feed(old);
    QCOMPARE(warnings(), 1);
    m_device->feed(old);
    QCOMPARE(warnings(), 1);
    m_window->connection()->close();
    connectLoopback();
    m_device->feed(old);
    QCOMPARE(warnings(), 2); // another connection
    m_window->connection()->close();

    // The question: not again after "Later"
    shipFirmware(dir, u"esp8266_d1mini"_s, 33, SP_PROTOCOL_VERSION);
    connectLoopback();
    m_device->feed(old);
    QVERIFY(updateBoxShown());
    m_device->feed(old);
    QVERIFY(updateBoxShown()); // still the open one
    QVERIFY(answerUpdateBox(u"Later"_s));
    QTRY_VERIFY(!updateBoxShown());
    m_device->feed(old);
    QVERIFY(!updateBoxShown());
    QCOMPARE(flash->text(), u"Update firmware: v31 → v33"_s);
    // Nor in the next connection
    m_window->connection()->close();
    connectLoopback();
    m_device->feed(old);
    QVERIFY(!updateBoxShown());
    QCOMPARE(flash->text(), u"Update firmware: v31 → v33"_s);
    m_window->connection()->close();
    // Another board in between
    shipFirmware(dir, u"esp32"_s, 33, SP_PROTOCOL_VERSION);
    connectLoopback();
    m_device->feed(QByteArray(old).replace("ESP8266", "ESP32"));
    QVERIFY(updateBoxShown());
    for (QMessageBox *box : m_window->findChildren<QMessageBox *>(u"updateNeededBox"_s))
        box->close(); // same as "Later"
    QTRY_VERIFY(!updateBoxShown());
    m_window->connection()->close();
    for (const char *mcu : {"ESP8266", "ESP32"}) {
        connectLoopback();
        m_device->feed(QByteArray(old).replace("ESP8266", mcu));
        QVERIFY2(!updateBoxShown(), mcu);
        m_window->connection()->close();
    }
    // Newer firmware: asked again
    shipFirmware(dir, u"esp8266_d1mini"_s, 34, SP_PROTOCOL_VERSION);
    connectLoopback();
    m_device->feed(old);
    QVERIFY(updateBoxShown());
    // Closed by the lost connection, not answered
    m_window->connection()->close();
    QTRY_VERIFY(!updateBoxShown());
    connectLoopback();
    m_device->feed(old);
    QVERIFY(updateBoxShown());
    QVERIFY(answerUpdateBox(u"Later"_s));
}

// Boards with one chip look alike
void TestMainWindow::firmwareUpdateNamesBoard()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    prepareFlash(dir);
    const auto restore = qScopeGuard([] {
        for (const char *name : {"OMNISPOOL_FIRMWARE_DIR", "OMNISPOOL_ESPTOOL", "FAKE_ESPTOOL_ARGS"})
            qunsetenv(name);
    });
    const auto box = [this]() -> QMessageBox * {
        for (QMessageBox *b : m_window->findChildren<QMessageBox *>(u"updateNeededBox"_s)) {
            if (b->isVisible())
                return b;
        }
        return nullptr;
    };
    const auto old = [this](const char *mcu) {
        m_device->feed(R"({"status":"ready","device":"OmniSpool","fw":31,"proto":15,"cmds":["ping"],"mcu":")"
                       + QByteArray(mcu) + "\"}\n");
    };
    auto *mcu = child<QComboBox>(u"mcuCombo"_s);
    shipFirmware(dir, u"esp8266_d1mini"_s, 35, SP_PROTOCOL_VERSION);
    shipFirmware(dir, u"rp2040_mks_thr"_s, 35, SP_PROTOCOL_VERSION);
    QVERIFY(QFile::rename(dir.filePath(u"OmniSpool-rp2040_mks_thr.bin"_s),
                          dir.filePath(u"OmniSpool-rp2040_mks_thr.uf2"_s)));

    // One board fits: named, no warning
    connectLoopback();
    old("ESP8266");
    QVERIFY(box());
    QVERIFY2(box()->text().contains(u"ESP8266"_s), qPrintable(box()->text()));
    QVERIFY(!box()->text().contains(u"other boards"_s));
    QVERIFY(!box()->text().contains(u"file manager"_s)); // flashed over the port
    QCOMPARE(box()->defaultButton()->text(), u"Update now"_s);
    m_window->connection()->close();

    // Several fit: warning, "Later" is the default
    FirmwareFlasher::setPortSource(
        [] { return QList<FirmwareFlasher::Port>{{u"ttyACM7"_s, u"/dev/ttyACM7"_s, 0x2e8a, 0xf00a, {}}}; });
    const auto noPorts = qScopeGuard([] { FirmwareFlasher::setPortSource({}); });
    auto *port = child<QComboBox>(u"portCombo"_s);
    mcu->setCurrentIndex(mcu->findData(u"rp2040_mks_thr"_s));
    port->clear();
    port->addItem(u"ttyACM7"_s, u"ttyACM7"_s);
    connectLoopback();
    old("RP2040");
    QVERIFY(box());
    QVERIFY2(box()->text().contains(u"MKS THR"_s), qPrintable(box()->text()));
    QVERIFY(box()->text().contains(u"other boards"_s));
    QVERIFY(box()->text().contains(u"heater"_s));
    QCOMPARE(box()->defaultButton()->text(), u"Later"_s);
    QVERIFY(answerUpdateBox(u"Later"_s));
    QVERIFY(!QFile::exists(dir.filePath(u"args.txt"_s)));
    QVERIFY(m_window->connection()->isOpen());
    m_window->connection()->close();
    port->clear();

    // Boot loader drive: the desktop may open it
    shipFirmware(dir, u"rp2040"_s, 35, SP_PROTOCOL_VERSION);
    QVERIFY(QFile::rename(dir.filePath(u"OmniSpool-rp2040.bin"_s), dir.filePath(u"OmniSpool-rp2040.uf2"_s)));
    mcu->setCurrentIndex(mcu->findData(u"rp2040"_s));
    connectLoopback();
    old("RP2040");
    QVERIFY(box());
    QVERIFY2(box()->text().contains(FirmwareUpdate::driveNote(u"rp2040"_s)), qPrintable(box()->text()));
    QVERIFY(answerUpdateBox(u"Later"_s));
}

// Nothing slips in between write and protect
void TestMainWindow::buttonsWaitForKeychain()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    prepareFlash(dir);
    const auto restore = qScopeGuard([] {
        for (const char *name : {"OMNISPOOL_FIRMWARE_DIR", "OMNISPOOL_ESPTOOL", "FAKE_ESPTOOL_ARGS"})
            qunsetenv(name);
    });
    auto *secrets = new SlowSecrets;
    PasswordStore store{std::unique_ptr<SecretBackend>(secrets)};
    store.add({u"Shelf"_s, QByteArray::fromHex("11223344"), QByteArray::fromHex("AABB")},
              [](bool, const QString &) {});
    ReaderConnection *connection = m_window->connection();
    FilamentDb db;
    OpenSpoolTab tab(&db, connection, &store);
    QStringList log;
    connect(&tab, &OpenSpoolTab::logMessage, this, [&log](const QString &t) { log << t; });
    connectLoopback();
    feedReader();
    tab.findChild<QComboBox *>(u"brandCombo"_s)->setEditText(u"Acme"_s);
    typeIn(tab.findChild<QComboBox *>(u"typeCombo"_s), u"PLA"_s);
    tab.findChild<QLineEdit *>(u"colorHex"_s)->setText(u"112233"_s);
    QVERIFY(tab.findChild<NtagProtectionBox *>(u"protectionBox"_s)->selectName(u"Shelf"_s));
    tab.findChild<NtagProtectionBox *>()->setMode(TagProtection::Password);
    const QList<QPushButton *> buttons{
        tab.findChild<QPushButton *>(u"openSpoolWrite"_s), child<QPushButton>(u"openSpoolRead"_s),
        child<QPushButton>(u"analyseButton"_s), child<QPushButton>(u"spoolmanFind"_s),
        child<QPushButton>(u"flashButton"_s)};
    for (QPushButton *b : buttons)
        QVERIFY2(b && b->isEnabled(), b ? qPrintable(b->objectName()) : "missing");

    FakeNtag tag = ntagFake("NTAG215", "E1103E00", 255, QByteArray(504, '\0'));
    buttons.first()->click();
    passNtagCheck(tag);
    QCOMPARE(sent().value(u"cmd").toString(), u"ntagread"_s);
    m_device->feedReply(ntagLine("NTAG215", "E1103E00", 255, QByteArray(504, '\0')));
    QCOMPARE(sent().value(u"cmd").toString(), u"ntagwrite"_s);
    // Read, a quarter written, the protection to come
    auto *status = m_window->findChild<ProcessStatus *>(u"processStatus"_s);
    m_device->feed(R"({"status":"event","event":"progress","cmd":"ntagwrite","done":1,"total":4})" "\n");
    QCOMPARE(status->percent(), (4 + 1) * 100 / 12);
    secrets->hold = true;
    m_device->feedReply(R"({"status":"ok","uid":"04AABBCCDDEEFF","type":"ULTRALIGHT_NTAG","model":"NTAG215","bytes":140})" "\n");
    QCOMPARE(secrets->waiting.size(), 1);
    QVERIFY(!connection->isBusy());
    for (QPushButton *b : buttons)
        QVERIFY2(!b->isEnabled(), qPrintable(b->objectName()));
    QVERIFY(!connection->sendRaw(R"({"cmd":"ping"})"));
    // Nor a confirmed firmware update
    FirmwareUpdate update(connection, nullptr);
    QVERIFY(update.start({u"esp8266_d1mini"_s, u"ESP8266"_s, u"OMNISPOOL_TEST_NO_PORT"_s,
                          FirmwareFlasher::bundledFirmware(u"esp8266_d1mini"_s), true}));
    QCOMPARE(update.result().code, u"busy"_s);
    QVERIFY(update.result().message.contains(u"Write OpenSpool tag"_s));
    QVERIFY(connection->isOpen());
    QVERIFY(!QFile::exists(dir.filePath(u"args.txt"_s)));

    secrets->release();
    const QJsonObject p = sent();
    QCOMPARE(p.value(u"cmd").toString(), u"ntagprotect"_s);
    QCOMPARE(p.value(u"newpwd").toString(), u"11223344"_s);
    for (QPushButton *b : buttons)
        QVERIFY2(!b->isEnabled(), qPrintable(b->objectName()));
    m_device->feedReply(R"({"status":"ok","uid":"04AABBCCDDEEFF","type":"ULTRALIGHT_NTAG","model":"NTAG215"})" "\n");
    QVERIFY(log.contains(u"Tag protected with password \"Shelf\" (saved)."_s));
    for (QPushButton *b : buttons)
        QVERIFY2(b->isEnabled(), qPrintable(b->objectName()));

    // Refused, stopped or cut off: free again
    buttons.first()->click();
    QVERIFY(!buttons.at(1)->isEnabled());
    reply(sent(), {{u"status"_s, u"error"_s}, {u"code"_s, u"no_tag"_s}});
    QTRY_VERIFY(buttons.at(1)->isEnabled());
    buttons.first()->click();
    connection->close();
    QTRY_VERIFY(!connection->processes()->isActive());
}

// Reset button while a sector is written
void TestMainWindow::readerRestartDuringWrite()
{
    connectLoopback();
    feedReader();
    fillOpenSpoolForm();
    FakeClassic card(64);
    auto *write = child<QPushButton>(u"openSpoolWrite"_s);
    write->click();
    answerCheck(card);
    int writes = 0;
    QJsonObject cmd;
    for (int guard = 0; guard < 500 && writes < 2; ++guard) {
        cmd = sent();
        writes += cmd.value(u"cmd"_s).toString() == u"mfcwrite"_s;
        if (writes < 2 && !cmd.isEmpty())
            m_device->feed(QJsonDocument(card.handle(cmd)).toJson(QJsonDocument::Compact) + '\n');
    }
    QCOMPARE(writes, 2);
    QVERIFY(!write->isEnabled());
    feedReader(); // "ready" instead of the reply
    QTRY_VERIFY(write->isEnabled());
    QVERIFY(!m_window->connection()->processes()->isActive());
    QVERIFY(logText().contains(u"The reader restarted"_s));
    QVERIFY(!logText().contains(u"OpenSpool data written"_s));
    while (!(cmd = sent()).isEmpty())
        QVERIFY2(cmd.value(u"cmd"_s).toString() != u"mfcwrite"_s, "wrote after the restart");
}

// The reader reports during the question
void TestMainWindow::boardChangesDuringFlashQuestion()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    prepareFlash(dir);
    const auto restore = qScopeGuard([] {
        for (const char *name : {"OMNISPOOL_FIRMWARE_DIR", "OMNISPOOL_ESPTOOL", "FAKE_ESPTOOL_ARGS"})
            qunsetenv(name);
    });
    shipFirmware(dir, u"esp32s3"_s, 16, 5);
    auto *mcu = child<QComboBox>(u"mcuCombo"_s);
    mcu->setCurrentIndex(mcu->findData(u"esp32s3"_s));
    connectLoopback();
    QStringList questions;
    const auto click = [&questions](const QString &button) {
        auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        QVERIFY(box);
        questions << box->text();
        for (QAbstractButton *b : box->buttons()) {
            if (b->text() == button) {
                b->click();
                return;
            }
        }
        QFAIL("button missing");
    };
    QTimer::singleShot(0, this, [&] {
        feedReader(); // an ESP8266
        QTimer::singleShot(0, this, [&] { click(u"Cancel"_s); });
        click(u"Flash"_s);
    });
    QTest::mouseClick(child<QPushButton>(u"flashButton"_s), Qt::LeftButton);
    QCOMPARE(questions.size(), 2);
    QVERIFY(questions.at(0).contains(u"v16"_s) && questions.at(0).contains(u"ESP32-S3"_s));
    QVERIFY(questions.at(1).contains(u"v14"_s) && questions.at(1).contains(u"ESP8266"_s));
    QVERIFY(logText().contains(u"please confirm again"_s));
    QVERIFY(!QFile::exists(dir.filePath(u"args.txt"_s)));
    QVERIFY(m_window->connection()->isOpen());
}

void TestMainWindow::flashFirmwareErrors()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    prepareFlash(dir);
    const auto restore = qScopeGuard([] {
        for (const char *name : {"OMNISPOOL_FIRMWARE_DIR", "OMNISPOOL_ESPTOOL", "FAKE_ESPTOOL_ARGS",
                                 "FAKE_ESPTOOL_MODE"})
            qunsetenv(name);
    });
    auto *flash = child<QPushButton>(u"flashButton"_s);

    // esptool reports an error
    qputenv("FAKE_ESPTOOL_MODE", "fail");
    answerDialogs({u"Flash"_s});
    QTest::mouseClick(flash, Qt::LeftButton);
    QTRY_VERIFY(logText().contains(u"Flashing failed: ERROR: A fatal error occurred: Could not "
                                   "open /dev/OMNISPOOL_TEST_NO_PORT"_s));
    QVERIFY(logText().contains(u"esptool: Hint: Check if the port is correct"_s));
    QCOMPARE(child<QLabel>(u"statusLabel"_s)->text(), u"Flashing failed."_s);
    QVERIFY(!logText().contains(u"Firmware written."_s));
    QVERIFY(!m_window->connection()->isOpen());

    // No esptool: no dialog, nothing runs
    qputenv("OMNISPOOL_ESPTOOL", QDir::toNativeSeparators(dir.filePath(u"missing"_s)).toUtf8());
    QFile::remove(dir.filePath(u"args.txt"_s));
    QTest::mouseClick(flash, Qt::LeftButton);
    QVERIFY(logText().contains(u"esptool not found."_s));
    QVERIFY(!QFile::exists(dir.filePath(u"args.txt"_s)));

    // No port selected
    qputenv("OMNISPOOL_ESPTOOL", FAKE_ESPTOOL);
    child<QComboBox>(u"portCombo"_s)->clear();
    QTest::mouseClick(flash, Qt::LeftButton);
    QCOMPARE(child<QLabel>(u"statusLabel"_s)->text(), u"No serial port selected."_s);
    QVERIFY(!QFile::exists(dir.filePath(u"args.txt"_s)));
}

void TestMainWindow::openSpoolMfcWriteAndRead()
{
    connectLoopback();
    feedReader();
    fillOpenSpoolForm();
    FakeClassic tag(64);
    child<QPushButton>(u"openSpoolWrite"_s)->click();
    answerSelect("3A1C6DAE", "MIFARE_1K", "08", "[]");
    QVERIFY(answerFake(tag).isEmpty());
    QVERIFY(logText().contains(u"OpenSpool data written."_s));
    QCOMPARE(tag.block(7), QByteArray::fromHex("D3F7D3F7D3F77F078840FFFFFFFFFFFF"));

    child<QLineEdit>(u"colorHex"_s)->setText(u"445566"_s);
    child<QPushButton>(u"openSpoolRead"_s)->click();
    answerSelect("3A1C6DAE", "MIFARE_1K", "08", "[]");
    QVERIFY(answerFake(tag).isEmpty());
    QCOMPARE(child<QLineEdit>(u"colorHex"_s)->text(), u"112233"_s);
    QVERIFY(!logText().contains(u"Protected"_s) && !logText().contains(u"Locked"_s));
    QVERIFY(child<QLabel>(u"payloadSize"_s)->text().isEmpty());
}

void TestMainWindow::openSpoolMfcPasswordAndRemove()
{
    connectLoopback();
    feedReader();
    fillOpenSpoolForm();
    FakeClassic tag(64);
    auto *box = child<NtagProtectionBox>(u"protectionBox"_s);
    box->addSessionPassword({u"Temp"_s, QByteArray::fromHex("11223344"), QByteArray::fromHex("AABB")});
    child<NtagProtectionBox>(u"protectionBox"_s)->setMode(TagProtection::Password);
    child<QPushButton>(u"openSpoolWrite"_s)->click();
    answerSelect("3A1C6DAE", "MIFARE_1K", "08", "[]");
    QVERIFY(answerFake(tag).isEmpty());
    QCOMPARE(tag.keyB(1), QByteArray::fromHex("11223344AABB"));
    QCOMPARE(tag.access(1), QByteArray::fromHex("787788"));
    QVERIFY(logText().contains(u"Tag protected with password \"Temp\". It is not saved"_s));

    child<QPushButton>(u"removeProtection"_s)->click();
    answerSelect("3A1C6DAE", "MIFARE_1K", "08", "[]");
    QVERIFY(answerFake(tag).isEmpty());
    QVERIFY(logText().contains(u"Password protection removed from the tag."_s));
    QCOMPARE(tag.keyB(1), mfc::transportKey());
    QCOMPARE(tag.access(1), QByteArray::fromHex("7F0788"));
}

void TestMainWindow::openSpoolMfcSevenByteUid()
{
    connectLoopback();
    feedReader();
    fillOpenSpoolForm();
    FakeClassic tag(64);
    tag.uid = u"04AABBCCDDEEFF"_s;
    child<QPushButton>(u"openSpoolWrite"_s)->click();
    answerSelect("04AABBCCDDEEFF", "MIFARE_1K", "08", "[]");
    QVERIFY(answerFake(tag).isEmpty());
    QVERIFY(logText().contains(u"7-byte UID"_s));
    QVERIFY(logText().contains(u"OpenSpool data written."_s));
}

void TestMainWindow::readerPanelShowsAllText()
{
    // German texts are longer
    for (const bool de : {false, true}) {
        QTranslator german;
        if (de) {
            QVERIFY(german.load(QDir(QStringLiteral(OMNISPOOL_QM_DIR)).filePath(u"OmniSpool_de.qm"_s)));
            QCoreApplication::installTranslator(&german);
        }
        MainWindow window;
        window.showPage(MainWindow::Page::Reader);
        window.show();
        window.resize(1, 1);
        auto *panel = window.findChild<ReaderPanel *>(u"readerPanel"_s);
        QVERIFY(panel);
        const std::pair port{u"ttyUSB0"_s, QString(80, u'x')};
        panel->showPorts({port});
        settle();
        const int width = panel->width();
        // Only long entries are cut, see longEntries()
        const auto whole = [](const QComboBox *c) {
            return !c->isVisible()
                   || (shownText(c) == c->currentText() ? showsWholeEntry(c) : c->currentText().size() > 31);
        };
        for (QPushButton *b : panel->findChildren<QPushButton *>()) {
            if (b->isVisible())
                QVERIFY2(b->width() >= b->sizeHint().width(), qPrintable(b->text()));
        }
        for (QLabel *l : panel->findChildren<QLabel *>()) {
            if (l->isVisible() && !l->wordWrap())
                QVERIFY2(l->width() >= l->sizeHint().width(), qPrintable(l->text()));
        }
        for (QComboBox *c : panel->findChildren<QComboBox *>())
            QVERIFY2(whole(c), qPrintable(c->objectName()));
        window.findChild<QPushButton *>(u"changePins"_s)->click(); // shows the pins
        // Every wiring: note in full, buttons in view
        auto *mcu = window.findChild<QComboBox *>(u"mcuCombo"_s);
        auto *reader = window.findChild<QComboBox *>(u"readerCombo"_s);
        auto *bus = window.findChild<QComboBox *>(u"busCombo"_s);
        auto *note = window.findChild<QLabel *>(u"pinNote"_s);
        auto *area = window.findChild<QScrollArea *>(u"readerSettings"_s);
        int scrolled = 0, notes = 0;
        for (int m = 0; m < mcu->count(); ++m) {
            mcu->setCurrentIndex(m);
            for (int r = 0; r < reader->count(); ++r) {
                reader->setCurrentIndex(r);
                for (int b = 0; b < bus->count(); ++b) {
                    bus->setCurrentIndex(b);
                    settle();
                    const QString name = mcu->currentText() + u" / "_s + reader->currentText() + u" / "_s + bus->currentText();
                    if (note->isVisible() && !note->text().isEmpty()) {
                        ++notes;
                        QVERIFY2(note->height() >= note->heightForWidth(note->width()), qPrintable(name));
                    }
                    for (const QComboBox *c : panel->findChildren<QComboBox *>())
                        QVERIFY2(whole(c), qPrintable(name + u": "_s + c->currentText()));
                    QVERIFY2(panel->width() == width, qPrintable(name));
                    scrolled += area->verticalScrollBar()->maximum() > 0;
                    QVERIFY2(area->verticalScrollBar()->maximum() == 0
                                 || area->height() < area->widget()->minimumSizeHint().height(),
                             qPrintable(name));
                    for (QPushButton *button : panel->findChildren<QPushButton *>()) {
                        if (button->isVisible() && !area->isAncestorOf(button))
                            QVERIFY2(panel->rect().contains(button->geometry()), qPrintable(name));
                    }
                }
            }
        }
        QVERIFY(notes > 100 && scrolled > 0);
        // Any connection, any pin
        mcu->setCurrentIndex(mcu->findData(u"esp32"_s));
        auto *transport = window.findChild<QComboBox *>(u"transportCombo"_s);
        QCOMPARE(transport->count(), 2);
        for (const QString &kind : {u"wifi"_s, u"usb"_s}) {
            transport->setCurrentIndex(transport->findData(kind));
            settle();
            QVERIFY2(panel->width() == width, qPrintable(kind));
        }
        for (QComboBox *pin : panel->findChildren<QComboBox *>(QRegularExpression(u"^pin_"_s))) {
            for (int i = 0; i < pin->count(); ++i) {
                pin->setCurrentIndex(i);
                settle();
                QVERIFY2(panel->width() == width, qPrintable(pin->currentText()));
            }
        }
        // A high window needs no scroll bar
        window.resize(1480, 1400);
        for (int m = 0; m < mcu->count(); ++m) {
            mcu->setCurrentIndex(m);
            settle();
            QCOMPARE(area->verticalScrollBar()->maximum(), 0);
        }
        QCoreApplication::removeTranslator(&german);
    }
}

void TestMainWindow::tabsShowWrappedTextInFull()
{
    for (const bool de : {false, true}) {
        QTranslator german;
        if (de) {
            QVERIFY(german.load(QDir(QStringLiteral(OMNISPOOL_QM_DIR)).filePath(u"OmniSpool_de.qm"_s)));
            QCoreApplication::installTranslator(&german);
        }
        MainWindow window;
        window.show();
        auto *tabs = window.findChild<QStackedWidget *>(u"pages"_s);
        // The note about a password not saved
        const QList<NtagProtectionBox *> boxes = window.findChildren<NtagProtectionBox *>();
        QCOMPARE(boxes.size(), 2);
        for (NtagProtectionBox *box : boxes)
            box->addSessionPassword({u"Temp"_s, QByteArray::fromHex("11223344"), QByteArray::fromHex("AABB")});
        int notes = 0;
        for (int tab = 0; tab < tabs->count(); ++tab) {
            tabs->setCurrentIndex(tab);
            for (const QSize size : {usableScreen(), MainWindow::StartSize.boundedTo(usableScreen()), QSize(1, 1)}) {
                window.resize(size);
                settle();
                QVERIFY(window.height() >= window.minimumSizeHint().height());
                QVERIFY2(onScreen(&window), qPrintable(sizeText(&window)));
                QVERIFY2(size.width() > 1 || window.width() < 1280 * window.logicalDpiX() / 96, qPrintable(sizeText(&window)));
                for (const QLabel *l : tabs->currentWidget()->findChildren<QLabel *>()) {
                    if (!l->isVisible() || !l->wordWrap())
                        continue;
                    notes += l->objectName().endsWith(u"protectionNote"_s);
                    QVERIFY2(l->height() >= l->heightForWidth(l->width()), qPrintable(l->text()));
                }
            }
        }
        QCOMPARE(notes, 6); // two tabs, three sizes
        QCoreApplication::removeTranslator(&german);
    }
}

// Smallest window: the buttons stay, the forms scroll
void TestMainWindow::formsScroll()
{
    MainWindow window;
    window.show();
    window.resize(1, 1);
    auto *tabs = window.findChild<QStackedWidget *>(u"pages"_s);
    const std::tuple<int, QString, QString> forms[] = {{1, u"noteEdit"_s, u"openSpoolWrite"_s},
                                                       {2, u"optOtherAdd"_s, u"optWrite"_s},
                                                       {3, u"tigerMessage"_s, u"tigerWrite"_s}};
    openFold(&window, u"optFoldOther"_s);
    auto *tiles = window.findChild<ColorBoard *>(u"tigerBoard"_s);
    tabs->setCurrentIndex(3);
    settle();
    QTest::mouseClick(tiles, Qt::LeftButton, {}, tiles->tileRect(tiles->extra()).center()); // its fields
    for (const auto &[tab, last, button] : forms) {
        tabs->setCurrentIndex(tab);
        settle();
        auto *field = window.findChild<QWidget *>(last), *write = window.findChild<QWidget *>(button);
        QVERIFY2(!write->visibleRegion().isEmpty(), qPrintable(button));
        QCOMPARE(write->visibleRegion().boundingRect(), write->rect());
        for (QScrollArea *area : tabs->currentWidget()->findChildren<QScrollArea *>())
            QVERIFY2(area->widget()->width() <= area->viewport()->width(), qPrintable(last));
        QScrollArea *form = scrollOf(field);
        if (tab != 2) { // below the colors, never cut
            QVERIFY(!form);
            QCOMPARE(field->visibleRegion().boundingRect(), field->rect());
            continue;
        }
        QVERIFY2(form && !form->isAncestorOf(write), qPrintable(last));
        QVERIFY2(field->visibleRegion().boundingRect() != field->rect(), qPrintable(last)); // cut off
        form->verticalScrollBar()->setValue(form->verticalScrollBar()->maximum());
        QCOMPARE(field->visibleRegion().boundingRect(), field->rect());
    }

    // The wheel changes only the field in focus
    window.findChild<QPushButton *>(u"changePins"_s)->click();
    const auto takesWheel = [](QWidget *field) {
        const QPointF at = field->rect().center();
        QWheelEvent event(at, field->mapToGlobal(at), {}, {0, -120}, Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(field, &event);
        return event.isAccepted(); // else the form scrolls
    };
    window.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&window));
    window.findChild<QLineEdit *>(u"tigerMessage"_s)->setFocus();
    auto *temp = window.findChild<QSpinBox *>(u"tigerMinTemp"_s);
    temp->setValue(200);
    for (const QString &name : {u"tigerMinTemp"_s, u"tigerAspect"_s, u"typeCombo"_s, u"optClass"_s, u"mcuCombo"_s, u"pin_RST"_s,
                                u"minTemp"_s, u"weightCombo"_s, u"diameterCombo"_s, u"tigerRemaining"_s, u"tigerTd"_s,
                                u"languageCombo"_s, u"spoolmanOrder"_s}) {
        auto *field = window.findChild<QWidget *>(name);
        const auto *combo = qobject_cast<QComboBox *>(field);
        const auto *spin = qobject_cast<QAbstractSpinBox *>(field);
        const auto value = [&] { return combo ? QString::number(combo->currentIndex()) : spin->text(); };
        const QString chosen = value();
        QVERIFY2(!takesWheel(field), qPrintable(name));
        QCOMPARE(value(), chosen);
        // No wheel focus; macOS: lists only by Tab
#ifdef Q_OS_MACOS
        QCOMPARE(field->focusPolicy(), combo && !combo->isEditable() ? Qt::TabFocus : Qt::StrongFocus);
#else
        QCOMPARE(field->focusPolicy(), Qt::StrongFocus);
#endif
    }
    temp->setFocus();
    QTRY_VERIFY(temp->hasFocus());
    QVERIFY(takesWheel(temp));
    QVERIFY(temp->value() < 200);
}

void TestMainWindow::formsFitAtStart_data()
{
    fitsFullHd_data();
}

// Start size: every page in view as opened
void TestMainWindow::formsFitAtStart()
{
    QFETCH(bool, german);
    QTranslator translator;
    if (german) {
        QVERIFY(translator.load(QDir(QStringLiteral(OMNISPOOL_QM_DIR)).filePath(u"OmniSpool_de.qm"_s)));
        QCoreApplication::installTranslator(&translator);
    }
    MainWindow window;
    window.show();
    window.resize(MainWindow::StartSize);
    auto *tabs = window.findChild<QStackedWidget *>(u"pages"_s);
    int forms = 0;
    for (int tab = 0; tab < tabs->count(); ++tab) {
        tabs->setCurrentIndex(tab);
        settle();
        QCOMPARE(window.size(), MainWindow::StartSize);
        int hidden = 0;
        for (const QScrollArea *area : tabs->currentWidget()->findChildren<QScrollArea *>()) {
            hidden += area->verticalScrollBar()->maximum();
            ++forms;
        }
        QVERIFY2(hidden == 0, qPrintable(u"page %1: %2 pixels hidden"_s.arg(tab).arg(hidden)));
    }
    QVERIFY(forms >= 3);
}

void TestMainWindow::startSize_data()
{
    fitsFullHd_data();
}

// Never below the smallest size
void TestMainWindow::startSize()
{
    QFETCH(bool, german);
    QTranslator translator;
    if (german) {
        QVERIFY(translator.load(QDir(QStringLiteral(OMNISPOOL_QM_DIR)).filePath(u"OmniSpool_de.qm"_s)));
        QCoreApplication::installTranslator(&translator);
    }
    MainWindow window;
    window.show();
    settle();
    const QSize least = window.minimumSizeHint(), room = window.screen()->availableSize();
    qInfo("start %dx%d, smallest %dx%d, sidebar %d", window.width(), window.height(), least.width(), least.height(),
          window.findChild<SideBar *>(u"sideBar"_s)->width());
    QCOMPARE(window.size(), MainWindow::StartSize.boundedTo(room).expandedTo(least));
}

void TestMainWindow::fitsFullHd_data()
{
    QTest::addColumn<bool>("german");
    QTest::newRow("en") << false;
    QTest::newRow("de") << true;
}

// Every page usable on a 1080p screen
void TestMainWindow::fitsFullHd()
{
    QFETCH(bool, german);
    QTranslator translator;
    if (german) {
        QVERIFY(translator.load(QDir(QStringLiteral(OMNISPOOL_QM_DIR)).filePath(u"OmniSpool_de.qm"_s)));
        QCoreApplication::installTranslator(&translator);
        delete m_window;
        m_window = new MainWindow;
        m_device = new LoopbackDevice(m_window);
    }
    m_window->show();
    settle();
    // Opened no larger than the screen
    const QSize room = m_window->screen()->availableSize().expandedTo(m_window->minimumSizeHint());
    QVERIFY2(m_window->width() <= room.width() && m_window->height() <= room.height(), qPrintable(sizeText(m_window)));

    auto *tabs = child<QStackedWidget>(u"pages"_s);
    auto *panel = child<ReaderPanel>(u"readerPanel"_s);
    // Everything that opens, open
    const QList<ui::Fold *> folds = m_window->findChildren<ui::Fold *>();
    QVERIFY(folds.size() >= 7);
    for (ui::Fold *fold : folds)
        fold->setOpen(true);
    child<QPushButton>(u"changePins"_s)->click();
    m_window->showPage(MainWindow::Page::TigerTag);
    settle();
    auto *tiles = child<ColorBoard>(u"tigerBoard"_s);
    QTest::mouseClick(tiles, Qt::LeftButton, {}, tiles->tileRect(tiles->extra()).center());
    const auto check = [&] {
        for (int tab = 0; tab < tabs->count(); ++tab) {
            m_window->showPage(MainWindow::Page(tab));
            for (const QSize size : {usableScreen(), MainWindow::StartSize.boundedTo(usableScreen()), QSize(1, 1)}) {
                m_window->resize(size);
                settle();
                const QString at = u"page %1, %2"_s.arg(tab).arg(sizeText(m_window));
                QVERIFY2(onScreen(m_window), qPrintable(at));
                const QString cut = cutText(m_window->centralWidget());
                QVERIFY2(cut.isEmpty(), qPrintable(at + u": "_s + cut));
            }
        }
    };
    // Longest entries, long port name
    const auto pickLongest = [](QComboBox *combo) {
        int longest = 0;
        for (int i = 1; i < combo->count(); ++i) {
            const QFontMetrics metrics = combo->fontMetrics();
            if (metrics.horizontalAdvance(combo->itemText(i)) > metrics.horizontalAdvance(combo->itemText(longest)))
                longest = i;
        }
        combo->setCurrentIndex(longest);
    };
    pickLongest(child<QComboBox>(u"mcuCombo"_s));
    pickLongest(child<QComboBox>(u"readerCombo"_s));
    for (QComboBox *combo : panel->findChildren<QComboBox *>(QRegularExpression(u"^pin_"_s)))
        pickLongest(combo);
    const std::pair port{u"ttyUSB0"_s, QString(80, u'x')};
    panel->showPorts({port});
    for (QComboBox *combo : tabs->findChildren<QComboBox *>()) {
        if (!combo->isEditable())
            pickLongest(combo);
    }
    // Notes and errors below the forms
    for (NtagProtectionBox *box : m_window->findChildren<NtagProtectionBox *>())
        box->addSessionPassword({u"Temp"_s, QByteArray::fromHex("11223344"), QByteArray::fromHex("AABB")});
    child<QComboBox>(u"weightCombo"_s)->setEditText(u"-1"_s);
    child<QComboBox>(u"diameterCombo"_s)->setEditText(u"x"_s);
    child<QLineEdit>(u"optColor"_s)->setText(u"12"_s);
    check();
    if (QTest::currentTestFailed())
        return;

    // Connected: Wi-Fi button and NFC-V tools, too
    connectLoopback();
    QJsonObject ready = QJsonDocument::fromJson(FakeReaderV::identity()).object();
    ready.insert(u"status"_s, u"ready"_s);
    ready.insert(u"proto"_s, SP_PROTOCOL_VERSION);
    QJsonArray commands = ready.value(u"cmds"_s).toArray();
    commands << u"wifiget"_s;
    ready.insert(u"cmds"_s, commands);
    m_device->feed(QJsonDocument(ready).toJson(QJsonDocument::Compact) + '\n');
    QVERIFY(!child<QWidget>(u"nfcVBox"_s)->isHidden());
    QVERIFY(!child<QPushButton>(u"wifiButton"_s)->isHidden());
    check();
}

void TestMainWindow::dialogsFitFullHd_data()
{
    fitsFullHd_data();
}

// dialogsDuring() measures each
void TestMainWindow::dialogsFitFullHd()
{
    QFETCH(bool, german);
    QTranslator translator;
    if (german) {
        QVERIFY(translator.load(QDir(QStringLiteral(OMNISPOOL_QM_DIR)).filePath(u"OmniSpool_de.qm"_s)));
        QCoreApplication::installTranslator(&translator);
        delete m_window;
        m_window = new MainWindow;
        m_device = new LoopbackDevice(m_window);
    }
    showWindow(1);

    // Flashing: question, no firmware, update needed
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    prepareFlash(dir);
    const auto restore = qScopeGuard([] {
        for (const char *name : {"OMNISPOOL_FIRMWARE_DIR", "OMNISPOOL_ESPTOOL", "FAKE_ESPTOOL_ARGS"})
            qunsetenv(name);
    });
    auto *flash = child<QPushButton>(u"flashButton"_s);
    opens("flash", [flash] { flash->click(); });
    const QString own = dir.filePath(QString(200, u'x') + u".bin"_s);
    QVERIFY(QFile::copy(dir.filePath(u"OmniSpool-esp8266_d1mini.bin"_s), own));
    const QString otherFile = QCoreApplication::translate("ReaderPanel", "Other file...");
    const auto flashOwn = [flash] { flash->click(); };
    opens("flash own file", flashOwn, {otherFile, u"file:"_s + own});
    QString asked = dialogsDuring(flashOwn, {otherFile, u"file:"_s + own}, 50).last();
    QVERIFY2(asked.remove(QChar(0x200B)).contains(QFileInfo(own).fileName()), qPrintable(asked));
    qputenv("OMNISPOOL_FIRMWARE_DIR", QDir::toNativeSeparators(dir.filePath(u"none"_s)).toUtf8());
    opens("no firmware", [flash] { flash->click(); });
    qputenv("OMNISPOOL_FIRMWARE_DIR", QDir::toNativeSeparators(dir.path()).toUtf8());
    shipFirmware(dir, u"rp2040_mks_thr"_s, 35, SP_PROTOCOL_VERSION);
    QVERIFY(QFile::rename(dir.filePath(u"OmniSpool-rp2040_mks_thr.bin"_s),
                          dir.filePath(u"OmniSpool-rp2040_mks_thr.uf2"_s)));
    FirmwareFlasher::setPortSource(
        [] { return QList<FirmwareFlasher::Port>{{u"ttyACM7"_s, u"/dev/ttyACM7"_s, 0x2e8a, 0xf00a, {}}}; });
    const auto noPorts = qScopeGuard([] { FirmwareFlasher::setPortSource({}); });
    auto *mcu = child<QComboBox>(u"mcuCombo"_s), *port = child<QComboBox>(u"portCombo"_s);
    mcu->setCurrentIndex(mcu->findData(u"rp2040_mks_thr"_s));
    port->clear();
    port->addItem(u"ttyACM7"_s, u"ttyACM7"_s);
    opens("update needed", [this] {
        connectLoopback();
        m_device->feed(R"({"status":"ready","device":"OmniSpool","fw":31,"proto":15,"cmds":["ping"],"mcu":"RP2040"})" "\n");
    });
    m_window->connection()->close();

    // Wi-Fi, raw command
    connectLoopback();
    m_device->feed(R"({"status":"ready","device":"OmniSpool-ESP32","fw":54,"proto":)"
                   + QByteArray::number(SP_PROTOCOL_VERSION)
                   + R"(,"mcu":"ESP32","cmds":["ping","select","wifiget","wifiset","wifipwd","fwload"]})" "\n");
    m_device->takeWritten();
    child<QLineEdit>(u"consoleInput"_s)->setText(u"{\"cmd\":\"raw\",\"data\":\""_s + QString(400, u'0') + u"\"}"_s);
    opens("raw", [this] { child<QPushButton>(u"consoleSend"_s)->click(); });
    // In a network or not; asks before updating
    for (const bool joined : {true, false}) {
        child<QPushButton>(u"wifiButton"_s)->click();
        QCoreApplication::processEvents(); // the dialog asks now
        QJsonObject network{{u"status"_s, u"ok"_s}, {u"ssid"_s, QString(32, u'W')}, {u"protected"_s, joined}};
        if (joined) {
            network.insert(u"address"_s, u"192.168.100.100"_s);
            network.insert(u"name"_s, u"omnispool-1a2b3c"_s);
        }
        QJsonObject cmd = sent();
        QCOMPARE(cmd.value(u"cmd"_s).toString(), u"wifiget"_s);
        reply(cmd, network);
        auto *dialog = m_window->findChild<QDialog *>(u"wifiDialog"_s);
        QVERIFY(dialog && dialog->findChild<QLabel *>(u"wifiNetwork"_s)->text().contains(QString(32, u'W')));
        dialog->findChild<QPushButton *>(u"wifiLook"_s)->click();
        cmd = sent();
        QCOMPARE(cmd.value(u"cmd"_s).toString(), u"fwcheck"_s);
        reply(cmd, {{u"status"_s, u"ok"_s}, {u"fw"_s, 55}, {u"size"_s, 1400000}});
        const QStringList shown = dialogsDuring([dialog] {
            dialog->findChild<QPushButton *>(u"wifiInstall"_s)->click();
        }, {}, 100);
        QVERIFY2(shown.size() == 2 && shown.first().contains(u"v55"_s) && shown.last().startsWith(u"[dialog"_s),
                 qPrintable(shown.join(u'\n')));
    }
    m_window->connection()->close(); // closes a dialog still asking
    QTRY_VERIFY(!QApplication::activeModalWidget());
    opens("access password",
         [this] { emit m_window->connection()->network()->passwordNeeded(QString(63, u'x'), true); });

    // A spool with long names
    const auto longSpool = SpoolmanClient::parser();
    std::vector<osc::spoolman::Spool> spools;
    longSpool.spools(corebridge::toBytes(R"([{"id":99999,"remaining_weight":99999,"tags":[{"uid":"04A1B2C3D4E5F6"}],"filament":)"
                                         R"({"id":1,"name":")" + QByteArray(64, 'W') + R"(","vendor":{"name":")"
                                         + QByteArray(64, 'x') + R"("}}}])"), &spools);
    QCOMPARE(spools.size(), std::size_t(1));
    const SpoolmanSpool heavy = SpoolmanClient::fromCore(spools).constFirst();
    opens("weigh", [this, heavy] {
        WeighDialog dialog(heavy, m_window);
        dialog.findChild<QDoubleSpinBox *>(u"weighScale"_s)->setValue(99999);
        dialog.findChild<QDoubleSpinBox *>(u"weighEmpty"_s)->setValue(99999);
        dialog.exec();
    });
    opens("location", [this, heavy] {
        LocationDialog dialog(heavy, {QString(64, u'W')}, m_window);
        dialog.findChild<QComboBox *>(u"locationPlace"_s)->setCurrentIndex(0);
        dialog.exec();
    });
    // More rows than shown, very long names
    osc::spoolman::Offer offer;
    offer.uid = "04A1B2C3D4E5F6";
    offer.tag.brand = offer.tag.material = offer.tag.color = std::string(64, 'W');
    offer.tag.weight = "50000";
    osc::spoolman::Filament wide;
    wide.id = 1;
    wide.vendor = wide.material = wide.name = std::string(64, 'W');
    for (int i = 0; i < 4; ++i) {
        offer.choices.push_back({osc::spoolman::Choice::Kind::Filament, wide, {}, {}});
        offer.choices.push_back({osc::spoolman::Choice::Kind::Spool, wide, heavy.core, {}});
        offer.choices.push_back({osc::spoolman::Choice::Kind::New, wide, {}, {}});
    }
    offer.filaments.assign(100, wide);
    opens("new spool", [this, &offer] { NewSpoolDialog(offer, m_window).exec(); });
    offer.chosen = 11;
    opens("new spool, failed", [this, &offer] {
        NewSpoolDialog dialog(offer, m_window);
        dialog.begin();
        SpoolmanLink::Result failed;
        failed.code = u"http"_s;
        failed.message = u"Spool #99999 was created, but the tag is not linked: "_s.repeated(4);
        dialog.end(failed, 0);
        dialog.exec();
    });
    opens("other filament", [this, &offer] {
        NewSpoolDialog dialog(offer, m_window);
        dialog.open();
        dialog.findChild<QAbstractButton *>(u"newSpoolOther"_s)->click();
        QVERIFY(dialog.findChild<QDialog *>(u"filamentDialog"_s)->isVisible());
        QTRY_VERIFY(!dialog.isVisible()); // closed one by one
    });
    opens("empty spool", [this, heavy] {
        DialogAsker asker(m_window);
        SpoolmanLink link(&asker);
        link.setServer(u"http://127.0.0.1:9"_s);
        bool done = false;
        link.retire(heavy, [&done](const SpoolmanLink::Result &) { done = true; });
        QTRY_VERIFY(done);
    }, {}, u"99999"_s);

    // Passwords
    const QString longName(64, u'x');
    opens("new password", [this] { child<QPushButton>(u"passwordNew"_s)->click(); });
    PasswordStore *store = m_window->passwordStore();
    store->add(NtagPassword::fromHex(longName, u"11223344AABB"_s), [](bool, const QString &) {});
    QTRY_VERIFY(store->contains(longName));
    QVERIFY(child<NtagProtectionBox>(u"protectionBox"_s)->selectName(longName));
    opens("delete password", [this] { child<QPushButton>(u"passwordDelete"_s)->click(); });
    for (const QString &name : {u"exportPasswords"_s, u"importPasswords"_s}) {
        auto *button = child<QPushButton>(name);
        QVERIFY(button->isEnabled());
        opens("file dialog", [button] { button->click(); });
    }
    for (const auto purpose : {PassphraseDialog::Purpose::Export, PassphraseDialog::Purpose::Import}) {
        PassphraseDialog dialog(purpose, m_window);
        if (auto *device = dialog.findChild<QCheckBox *>(u"exportForDevice"_s)) {
            device->setChecked(true);
            for (const QString &name : {u"passphrase"_s, u"passphraseRepeat"_s})
                dialog.findChild<QLineEdit *>(name)->setText(u"twelve chars"_s);
        }
        opens("export password", [&dialog] { dialog.exec(); });
    }
    SendPasswordsDialog send(QStringList(100, longName), m_window);
    opens("send passwords", [&send] { send.exec(); });

    // Form: colors and what does not fit
    auto *color = child<QComboBox>(u"colorCombo"_s), *type = child<QComboBox>(u"typeCombo"_s);
    auto *hex = child<QLineEdit>(u"colorHex"_s);
    opens("color", [this] { child<QToolButton>(u"colorHexButton"_s)->click(); });
    opens("color with alpha", [this] { child<QToolButton>(u"optColorButton"_s)->click(); });
    child<QComboBox>(u"brandCombo"_s)->setEditText(u"Acme"_s);
    pick(child<QComboBox>(u"materialCombo"_s), u"PLA+"_s);
    pick(color, u"Basic Black"_s);
    hex->setText(u"000001"_s);
    opens("other color", [color] { pick(color, u"Basic White"_s); });
    opens("color name", [hex] {
        hex->setText(u"112233"_s);
        emit hex->editingFinished();
    }, {u"name:Night"_s});
    opens("delete color", [this] { child<QPushButton>(u"deleteColor"_s)->click(); });
    opens("type", [type] { pick(type, u"PETG"_s); });
    // Names without a space
    const QString endless(200, u'W');
    hex->clear();
    pick(color, u"Basic White"_s); // fills in its code
    const auto setHex = [hex](const QString &code) {
        hex->setText(code);
        emit hex->editingFinished();
    };
    opens("long new name", [&] { setHex(u"445566"_s); }, {u"name:"_s + endless});
    QCOMPARE(color->currentText(), endless);
    opens("long color name", [&] { setHex(u"778899"_s); });
    setHex(u"445566"_s);
    opens("delete long color", [this] { child<QPushButton>(u"deleteColor"_s)->click(); });
    child<QComboBox>(u"materialCombo"_s)->setEditText(u"PLA "_s + endless);
    opens("long material", [type] { pick(type, u"PETG"_s); });

    // Questions of the core, longest texts
    DialogAsker asker(m_window);
    const auto ask = [&](const char *name, const Question &question) {
        opens(name, [&] { asker.ask(question, [](bool) {}); }, {}, question.text);
    };
    for (const hw::Mcu &board : hw::mcus()) {
        FirmwareUpdate::Request request;
        request.mcu = board.id;
        request.mcuName = board.name;
        request.port = u"ttyUSB0"_s;
        request.firmware.fw = 54;
        ask("flash question", FirmwareUpdate::flashQuestion(request));
        request.overWifi = true;
        ask("flash question over Wi-Fi", FirmwareUpdate::flashQuestion(request));
    }
    ask("send question", PasswordTransfer::question(100));
    ask("remove password", corebridge::toQuestion(osc::writecheck::removesPassword(std::string(64, 'x'))));
    ask("sector scan", corebridge::toQuestion(osc::sectorscan::question()));
    const QString words = u"A tag with several words. "_s.repeated(30);
    ask("long question", {u"test"_s, Question::Kind::Warning, u"Title"_s, words, u"Write anyway"_s,
                          u"I know that this cannot be undone"_s});
    opens("AMS", [this, &words] { emit m_window->findChild<BambuClone *>()->amsWarning(words); });

    // Window: language, closing
    opens("language", [this] { pick(child<QComboBox>(u"languageCombo"_s), u"English"_s); });
    const int task = m_window->connection()->processes()->begin(u"Other"_s);
    opens("closing", [this] { m_window->close(); });
    m_window->connection()->processes()->end(task);
    QVERIFY(m_window->isVisible());
}

void TestMainWindow::questionsFitFullHd_data()
{
    fitsFullHd_data();
}

// Each write that asks, onto a fitting tag
void TestMainWindow::questionsFitFullHd()
{
    QFETCH(bool, german);
    QTranslator translator;
    if (german) {
        QVERIFY(translator.load(QDir(QStringLiteral(OMNISPOOL_QM_DIR)).filePath(u"OmniSpool_de.qm"_s)));
        QCoreApplication::installTranslator(&translator);
        delete m_window;
        m_window = new MainWindow;
        m_device = new LoopbackDevice(m_window);
    }
    const auto on = [](auto &tag) {
        return [&tag](const QJsonObject &cmd) { return tag.handle(cmd); };
    };
    const QByteArray junk = QByteArray::fromHex("DEADBEEF");
    showWindow(1);
    connectLoopback();
    feedReader();

    const QString otherData = said("OpenPrintTagWrite", "The tag holds other data (%1). It will be lost.");
    const QString unformatted = said("OsdMode", "This tag is not formatted yet. Writing formats it; this cannot be undone.");
    const QString isCertified = said("TigerTagWrite", "This is a certified TigerTag+ of the manufacturer. Writing "
                                                      "deletes its signature, and it cannot be restored.");
    osc::tiger::setSignatureKey(certifiedtiger::key());
    const auto ownKey = qScopeGuard([] { osc::tiger::setSignatureKey({}); });
    FakeNtag certified = certifiedtiger::tag();

    // OpenSpool: other data, password, format, locking for good
    fillOpenSpoolForm();
    const QByteArray uri = QByteArray::fromHex("0310D1010C5504") + "example.org\xFE";
    FakeNtag ntag = ntagFake("NTAG215", "E1103E00", 255, uri.leftJustified(504, '\0'));
    asks("OpenSpool", u"openSpoolWrite"_s, otherData, on(ntag));
    asks("OpenSpool, certified", u"openSpoolWrite"_s, isCertified, on(certified));
    FakeNtag blank = ntagFake("NTAG215", "00000000", 255, QByteArray(504, '\0'));
    asks("OpenSpool, not formatted", u"openSpoolWrite"_s, unformatted, on(blank));
    PasswordStore *store = m_window->passwordStore();
    store->add(NtagPassword::fromHex(u"Shelf"_s, u"11223344AABB"_s), [](bool, const QString &) {});
    QTRY_VERIFY(store->contains(u"Shelf"_s));
    FakeNtag closed = ntagFake("NTAG215", "E1103E00", 2, QByteArray(504, '\0'));
    closed.uid = u"04112233445566"_s;
    closed.pwd = QByteArray::fromHex("11223344");
    closed.pack = QByteArray::fromHex("AABB");
    store->setPasswordForUid(closed.uid, u"Shelf"_s);
    asks("OpenSpool, protected", u"openSpoolWrite"_s,
         said("OsdMode", "The password “%1” protects this tag. Write protection is set to none: writing removes the "
                         "password, then anyone can change the tag."), on(closed));
    child<NtagProtectionBox>(u"protectionBox"_s)->setMode(TagProtection::Lock);
    const QString locks = said("OpenSpoolWrite", "After writing, the tag is locked permanently and can never be changed "
                                                 "again. Continue?");
    asks("OpenSpool, lock", u"openSpoolWrite"_s, locks, on(ntag));
    FakeClassic used(64);
    used.memory.replace(0, 16, QByteArray::fromHex("3A1C6DAEE50804006263646566676869"));
    used.memory.replace(16, 16, QByteArray(16, '\x11'));
    used.memory.replace(64, 16, QByteArray(16, '\x11'));
    asks("OpenSpool, MIFARE Classic", u"openSpoolWrite"_s, locks, on(used));

    // Reset, also of an original tag
    FakeClassic bambu(64);
    makeBambuTag(bambu, true);
    asks("reset", u"resetTagButton"_s,
         said("tagreset", "Erases all data on the tag and sets its keys back to delivery state."), on(used));
    asks("reset Bambu Lab", u"resetTagButton"_s,
         said("tagreset", "If this is an original Bambu Lab tag or a clone on a FUID or UFUID tag, only its own saved "
                          "data can turn it back into a Bambu tag."), on(bambu));

    // Clone
    child<QPushButton>(u"cloneReadButton"_s)->click();
    answerAllLines(on(used));
    FakeClassic target(64);
    target.uid = u"C0FFEE01"_s;
    target.memory.replace(0, 5, QByteArray::fromHex("C0FFEE01D0"));
    target.memory.replace(64, 16, QByteArray(16, '\x22'));
    asks("clone", u"cloneWriteButton"_s, said("TagCloneFlow", "Write the clone of %1 onto tag %2?"), on(target));
    target.block0Writable = true;
    target.extraMagic = {u"fuid"_s};
    asks("clone onto FUID", u"cloneWriteButton"_s,
         said("TagCloneFlow", "A FUID tag takes the UID only once and keeps it for good."), on(target));
    child<QPushButton>(u"cloneReadButton"_s)->click();
    answerAllLines(on(ntag));
    blank.uid = u"04665544332211"_s;
    asks("clone, not formatted", u"cloneWriteButton"_s, unformatted, on(blank));
    asks("clone, certified", u"cloneWriteButton"_s, isCertified, on(certified));
    selectBambuVariant();
    const std::tuple<QStringList, QString> kinds[] = {
        {{u"gen2"_s}, said("BambuClone", "The AMS can make Gen 2 (CUID) tags unusable. Gen 4, FUID and UFUID tags "
                                         "work.\n\nWrite the clone anyway?")},
        {{u"fuid"_s}, said("BambuClone", "A FUID tag takes a UID only once. After this write it keeps UID %1 for "
                                         "good.\n\nWrite the clone?")},
        {{u"gen1a"_s, u"uscuid"_s}, said("BambuClone", "After writing, the tag is sealed: its content and UID can then "
                                                      "never be changed again. The AMS ignores unsealed tags.\n\n"
                                                      "Write and seal?")}};
    for (const auto &[magic, expected] : kinds) {
        FakeClassic empty(64);
        empty.block0Writable = true;
        empty.extraMagic = magic;
        asks(qPrintable(u"Bambu clone, "_s + magic.join(u' ')), u"bambuClone"_s, expected, on(empty));
    }
    FakeClassic filled(64);
    filled.gen4 = true;
    filled.memory.replace(16, 4, "data");
    asks("Bambu clone, Gen 4 with data", u"bambuClone"_s,
         said("OsdMode", "The clone replaces all data and the UID of tag %1."), on(filled));

    // Tools
    asks("sector scan", u"scanButton"_s,
         said("SectorScan", "The scan tries keys on every sector and writes the first block of each sector back "
                            "unchanged to see whether writing works."), on(used));

    // TigerTag
    auto *tiger = m_window->findChild<TigerTagTab *>();
    auto *tigerBrand = tiger->findChild<QComboBox *>(u"tigerBrand"_s);
    tigerBrand->setCurrentIndex(tigerBrand->findText(u"Acme 3D"_s));
    pickProduct(tiger, u"Three colours"_s);
    FakeNtag small = ntagFake("NTAG213", "E1101200", 255, junk + QByteArray(140, '\0'));
    asks("TigerTag", u"tigerWrite"_s, otherData, on(small));
    asks("TigerTag, certified", u"tigerWrite"_s, isCertified, on(certified));
    QCOMPARE(ntag.writes + certified.writes + blank.writes + closed.writes + small.writes, 0);
    QCOMPARE(used.writes + bambu.writes + target.writes + filled.writes, 0);

    // NFC-V: OpenPrintTag, one block
    m_window->connection()->close();
    connectLoopback();
    auto slix2 = fake::slix2();
    slix2->blocks[0] = slix2->blocks[1] = {1, 2, 3, 4};
    FakeReaderV reader({slix2});
    QJsonObject ready = QJsonDocument::fromJson(FakeReaderV::identity()).object();
    ready.insert(u"status"_s, u"ready"_s);
    m_device->feed(QJsonDocument(ready).toJson(QJsonDocument::Compact) + '\n');
    answerAllLines(on(reader)); // subscribe
    child<QComboBox>(u"optBrand"_s)->setEditText(u"Acme"_s);
    auto *type = child<QComboBox>(u"optType"_s);
    type->setCurrentIndex(type->findData(u"PLA"_s));
    asks("OpenPrintTag", u"optWrite"_s, otherData, on(reader));
    child<QLineEdit>(u"nfcVHex"_s)->setText(u"CAFE0001"_s);
    asks("one block", u"nfcVWriteButton"_s, said("Type5Write", "Write block %1 of tag %2?\n\nNow: %3\nNew: %4"), on(reader));
    // OpenPrintTag data: new spool, locking for good
    QString error;
    const QByteArray image = opt::initialize(opt::Layout{312, 4, 32, true, {}}, &error);
    QVERIFY2(!image.isEmpty(), qPrintable(error));
    for (qsizetype i = 0; i < image.size(); ++i)
        slix2->blocks[size_t(i / 4)][size_t(i % 4)] = uint8_t(image.at(i));
    child<NtagProtectionBox>(u"optProtection"_s)->setMode(TagProtection::Lock);
    asks("OpenPrintTag, lock", u"optWrite"_s,
         said("OpenPrintTagWrite", "After writing, the material data can never be changed again. Only usage data such as "
                                   "the used weight stays writable. Continue?"), on(reader));
    child<NtagProtectionBox>(u"optProtection"_s)->setMode(TagProtection::None);
    child<QRadioButton>(u"optNewSpool"_s)->setChecked(true);
    asks("OpenPrintTag, new spool", u"optWrite"_s,
         said("OpenPrintTagWrite", "Writing replaces all OpenPrintTag data on the tag. What the new data does not "
                                   "contain is lost."), on(reader));
    QCOMPARE(slix2->writes, 0);
    m_window->connection()->close();

    // Spoolman: to the display, moving, unlinking, http://
    connectLoopback();
    m_device->feed(R"({"status":"ready","device":"OmniSpool","fw":1042,"proto":23,"mcu":"ESP32-S3",)"
                   R"("cmds":["ping","select","spoolsave"]})" "\n");
    const QString server = u"http://"_s + QString(60, u'x') + u".example:7912"_s;
    child<QLineEdit>(u"spoolmanUrl"_s)->setText(server);
    opens("send the server", [this] { child<QPushButton>(u"spoolmanSend"_s)->click(); }, {},
          said("SpoolmanTransfer", "Save the Spoolman server %1 on the display device? It replaces the server and login "
                                   "saved there."));
    DialogAsker asker(m_window);
    const auto ask = [&asker](const char *name, const osc::spoolman::Flow::Next &next) {
        QCOMPARE(next.kind, osc::spoolman::Flow::Next::Kind::Ask);
        const Question question = corebridge::toQuestion(next.question);
        opens(name, [&] { asker.ask(question, [](bool) {}); }, {}, question.text);
    };
    osc::spoolman::Flow flow(SpoolmanClient::parser());
    const std::vector<std::string> uids(10, "04A1B2C3D4E5F6");
    flow.unlink(12345, uids);
    ask("unlink", flow.begin({}));
    flow.link(12345, uids.front());
    ask("http", flow.begin(server.toStdString()));
    flow.answer(true);
    flow.loggedIn();
    const auto answer = [](int status, const char *body) {
        return osc::spoolman::Response{osc::spoolman::Response::Kind::Answer, status, body, {}, {}};
    };
    flow.answered(answer(200, R"({"version":"0.27.1"})"));
    flow.answered(answer(409, R"({"message":"x","spool_id":54321})"));
    const QByteArray name(64, 'x'); // Spoolman's longest
    ask("move", flow.answered(answer(200, "[{\"id\":54321,\"tags\":[{\"uid\":\"04A1B2C3D4E5F6\"}],\"filament\":{\"name\":\""
                                              + name + "\"}}]")));
}

void TestMainWindow::openSpoolMaterialRoundTrip()
{
    connectLoopback();
    feedReader();
    fillOpenSpoolForm();
    QCOMPARE(child<QComboBox>(u"materialCombo"_s)->currentText(), u"PLA+"_s);
    QVERIFY(dialogDuring([this] { typeIn(child<QComboBox>(u"materialCombo"_s), u"TPU-95A"_s); },
                         u"Use filament type TPU"_s)
                .startsWith(u"The material TPU-95A does not fit the filament type PLA."_s));
    QCOMPARE(child<QComboBox>(u"typeCombo"_s)->currentText(), u"TPU"_s);
    auto *tab = m_window->findChild<OpenSpoolTab *>();
    QVERIFY(tab->payload().contains(u"\"material\":\"TPU-95A\""_s));
    FakeClassic tag(64);
    child<QPushButton>(u"openSpoolWrite"_s)->click();
    answerSelect("3A1C6DAE", "MIFARE_1K", "08", "[]");
    QVERIFY(answerFake(tag).isEmpty());

    child<QComboBox>(u"materialCombo"_s)->setEditText(u"PLA"_s);
    child<QPushButton>(u"openSpoolRead"_s)->click();
    answerSelect("3A1C6DAE", "MIFARE_1K", "08", "[]");
    QVERIFY(answerFake(tag).isEmpty());
    QCOMPARE(child<QComboBox>(u"materialCombo"_s)->currentText(), u"TPU-95A"_s);
    QCOMPARE(child<QComboBox>(u"typeCombo"_s)->currentText(), u"TPU"_s);
}

void TestMainWindow::openSpoolTypeAndMaterialCheck()
{
    auto *brand = child<QComboBox>(u"brandCombo"_s);
    auto *type = child<QComboBox>(u"typeCombo"_s);
    auto *material = child<QComboBox>(u"materialCombo"_s);
    auto *tab = m_window->findChild<OpenSpoolTab *>();
    // Side by side, the type last
    showPage(MainWindow::Page::OpenSpool);
    const auto at = [this](const QWidget *w) { return w->mapTo(m_window, QPoint()); };
    QCOMPARE(at(type).y(), at(material).y());
    QVERIFY(at(brand).x() < at(material).x() && at(material).x() < at(type).x());

    // Other field empty: filled without a question
    brand->setEditText(u"Acme"_s); // PLA+, PETG, PEEK
    QVERIFY(dialogDuring([type] { pick(type, u"PETG"_s); }, {}).isEmpty());
    QCOMPARE(material->currentText(), u"PETG"_s);

    // Material against a set type: keep both
    QCOMPARE(dialogDuring([material] { pick(material, u"PLA+"_s); }, u"Keep both"_s),
             u"The material PLA+ does not fit the filament type PETG.\n\nTag readers choose "
             "the printer profile by the filament type."_s);
    QCOMPARE(type->currentText(), u"PETG"_s);
    QCOMPARE(material->currentText(), u"PLA+"_s);
    QVERIFY(tab->payload().contains(u"\"type\":\"PETG\""_s));
    QVERIFY(tab->payload().contains(u"\"material\":\"PLA+\""_s));
    // Checked once: no second question
    QVERIFY(dialogDuring([type] { pick(type, u"PETG"_s); }, {}).isEmpty());
    // Type that fits: no question
    QVERIFY(dialogDuring([type] { typeIn(type, u"PLA"_s); }, {}).isEmpty());

    // Material against a set type: adjust the type
    QVERIFY(!dialogDuring([material] { pick(material, u"PETG"_s); }, u"Use filament type PETG"_s)
                 .isEmpty());
    QCOMPARE(type->currentText(), u"PETG"_s);

    // Type against a set material, no list match
    const QString text = dialogDuring([type] { pick(type, u"ABS"_s); }, u"Use material ABS"_s);
    QVERIFY2(text.startsWith(u"The filament type ABS does not fit the material PETG.\n\n"
                             "SpoolmanDB lists no material of Acme that fits the filament type "
                             "ABS."_s),
             qPrintable(text));
    QCOMPARE(material->currentText(), u"ABS"_s);
    // Fitting material from the brand's list
    QVERIFY(!dialogDuring([type] { pick(type, u"PLA"_s); }, u"Use material PLA+"_s).isEmpty());
    QCOMPARE(material->currentText(), u"PLA+"_s);

    // Same base material: no question
    QVERIFY(dialogDuring([type] { typeIn(type, u"PLA-AERO"_s); }, {}).isEmpty());
    QVERIFY(!dialogDuring([material] { typeIn(material, u"TPU-95A"_s); }, u"Use filament type TPU"_s)
                 .isEmpty());
    QCOMPARE(type->currentText(), u"TPU"_s);
    QVERIFY(dialogDuring([type] { typeIn(type, u"TPU-AMS"_s); }, {}).isEmpty());
    QCOMPARE(type->currentText(), u"TPU-AMS"_s);
    // Unknown material: no question, type stays
    QVERIFY(dialogDuring([material] { typeIn(material, u"PEEK"_s); }, {}).isEmpty());
    QCOMPARE(type->currentText(), u"TPU-AMS"_s);
    typeIn(type, QString());
    typeIn(material, u"PEKK"_s);
    QVERIFY(logText().endsWith(u"No filament type known for \"PEKK\": choose one."_s));
    QVERIFY(type->currentText().isEmpty());

    // Cleared field, then the same pick again
    pick(type, u"PETG"_s);
    pick(material, u"PETG"_s);
    typeIn(material, QString());
    QVERIFY(dialogDuring([type] { pick(type, u"PETG"_s); }, {}).isEmpty());
    QCOMPARE(material->currentText(), u"PETG"_s);
    typeIn(type, QString());
    QVERIFY(dialogDuring([material] { pick(material, u"PETG"_s); }, {}).isEmpty());
    QCOMPARE(type->currentText(), u"PETG"_s);
    // Cleared without leaving the field
    material->setEditText(QString());
    pick(type, u"PETG"_s);
    QCOMPARE(material->currentText(), u"PETG"_s);
    // Writing does not refill a cleared field
    typeIn(material, QString());
    child<QPushButton>(u"openSpoolWrite"_s)->click();
    QVERIFY(material->currentText().isEmpty());
    pick(material, u"PETG"_s);

    // No brand: no list, the type name counts
    brand->setEditText(QString());
    QVERIFY(material->currentText().isEmpty());
    QVERIFY(dialogDuring([type] { pick(type, u"PETG"_s); }, {}).isEmpty());
    QCOMPARE(material->currentText(), u"PETG"_s);

    // Typed without confirming, then Write
    connectLoopback();
    QVERIFY(!dialogDuring([this, type] {
        type->setEditText(u"ABS"_s);
        child<QPushButton>(u"openSpoolWrite"_s)->click();
    }, u"Keep both"_s).isEmpty());
    // Writing went on to the form check
    QVERIFY(logText().contains(u"Brand is missing."_s));
    QCOMPARE(material->currentText(), u"PETG"_s);
    const qsizetype formChecks = logText().count(u"Brand is missing."_s);
    QVERIFY(!dialogDuring([this, type] {
        type->setEditText(u"PLA"_s);
        child<QPushButton>(u"openSpoolWrite"_s)->click();
    }, u"Use material PLA"_s).isEmpty());
    QCOMPARE(material->currentText(), u"PLA"_s);
    // The corrected form is checked, too
    QCOMPARE(logText().count(u"Brand is missing."_s), formChecks + 1);

    // Reading: the tag's type wins
    OpenSpoolData d;
    d.brand = u"Acme"_s;
    d.type = u"PETG"_s;
    d.material = u"PLA"_s;
    d.colorHex = u"AABBCC"_s;
    d.minTemp = 230;
    d.maxTemp = 250;
    QByteArray data = ndef::wrapTlv(openspool::toNdefMessage(d));
    data.resize(504, '\0');
    QVERIFY(dialogDuring([this, &data] {
        child<QPushButton>(u"openSpoolRead"_s)->click();
        answerSelect("04AABBCCDDEEFF", "ULTRALIGHT_NTAG", "00", "[]");
        m_device->takeWritten();
        m_device->feedReply(ntagLine("NTAG215", "E1103E00", 255, data));
    }, {}).isEmpty());
    QCOMPARE(type->currentText(), u"PETG"_s);
    QVERIFY(material->currentText().isEmpty());
    QVERIFY(logText().contains(u"Material PLA left out: it does not fit the filament type PETG."_s));
    // Its colors go with it
    d.material = u"PLA+"_s;
    d.colorName = u"Basic Black"_s;
    data = ndef::wrapTlv(openspool::toNdefMessage(d));
    data.resize(504, '\0');
    child<QPushButton>(u"openSpoolRead"_s)->click();
    answerSelect("04AABBCCDDEEFF", "ULTRALIGHT_NTAG", "00", "[]");
    m_device->takeWritten();
    m_device->feedReply(ntagLine("NTAG215", "E1103E00", 255, data));
    settle();
    QVERIFY(material->currentText().isEmpty());
    QCOMPARE(child<QComboBox>(u"colorCombo"_s)->currentText(), u"Basic Black"_s);
    QVERIFY(child<ColorBoard>(u"colorBoard"_s)->tiles().isEmpty());
    d.colorName.clear();
    // Fitting values stay, no question afterwards
    d.material = u"PETG-CF"_s;
    data = ndef::wrapTlv(openspool::toNdefMessage(d));
    data.resize(504, '\0');
    child<QPushButton>(u"openSpoolRead"_s)->click();
    answerSelect("04AABBCCDDEEFF", "ULTRALIGHT_NTAG", "00", "[]");
    m_device->takeWritten();
    m_device->feedReply(ntagLine("NTAG215", "E1103E00", 255, data));
    QCOMPARE(material->currentText(), u"PETG-CF"_s);
    QCOMPARE(type->currentText(), u"PETG"_s);
    QVERIFY(dialogDuring([type] { emit type->lineEdit()->editingFinished(); }, {}).isEmpty());
}

void TestMainWindow::openSpoolColorCodeInput()
{
    auto *color = child<QComboBox>(u"colorCombo"_s);
    auto *hex = child<QLineEdit>(u"colorHex"_s);
    auto *size = child<QLabel>(u"payloadSize"_s);
    auto *tab = m_window->findChild<OpenSpoolTab *>();
    fillOpenSpoolForm();

    // Code in the color field moves over
    typeIn(color, u"FF8800"_s);
    QVERIFY(color->currentText().isEmpty());
    QCOMPARE(hex->text(), u"FF8800"_s);
    QVERIFY(logText().endsWith(u"\"FF8800\" is a color code; it was moved to the color code "
                               "field."_s));
    typeIn(color, u"#00ff88"_s);
    QCOMPARE(hex->text(), u"00FF88"_s);
    typeIn(color, u"#0f8"_s); // no short form
    QCOMPARE(color->currentText(), u"#0f8"_s);
    QCOMPARE(hex->text(), u"00FF88"_s);
    // Names stay names
    typeIn(color, u"Bee"_s);
    QCOMPARE(color->currentText(), u"Bee"_s);
    QCOMPARE(hex->text(), u"00FF88"_s);
    color->addItem(u"C0FFEE"_s); // SpoolmanDB name wins
    typeIn(color, u"C0FFEE"_s);
    QCOMPARE(color->currentText(), u"C0FFEE"_s);
    QCOMPARE(hex->text(), u"00FF88"_s);

    // Invalid code stays visible
    hex->setText(u"123"_s);
    QVERIFY(tab->payload().contains(u"\"color_hex\":\"123\""_s));
    QVERIFY(size->text().contains(u"Color code must have 6 hex digits (RRGGBB, e.g. FF8800)."_s));
    hex->setText(u"#ff8800"_s);
    QVERIFY(tab->payload().contains(u"\"color_hex\":\"FF8800\""_s));
    QVERIFY(!size->text().contains(u"Color code"_s));

    // Typed without confirming, then Write
    connectReader();
    color->setEditText(u"#ABCDEF"_s);
    child<QPushButton>(u"openSpoolWrite"_s)->click();
    QCOMPARE(hex->text(), u"ABCDEF"_s);
    QVERIFY(color->currentText().isEmpty());
    QVERIFY(logText().endsWith(u"OpenSpool: checking the tag ... (place it on the reader)"_s));
}

void TestMainWindow::openSpoolColorAndCodeCheck()
{
    auto *color = child<QComboBox>(u"colorCombo"_s);
    auto *hex = child<QLineEdit>(u"colorHex"_s);
    auto *minTemp = child<QSpinBox>(u"minTemp"_s);
    auto *tab = m_window->findChild<OpenSpoolTab *>();
    const auto typeHex = [hex](const QString &code) {
        hex->setText(code);
        emit hex->editingFinished();
    };
    child<QComboBox>(u"brandCombo"_s)->setEditText(u"Acme"_s);
    pick(child<QComboBox>(u"materialCombo"_s), u"PLA+"_s);

    // Empty code: filled without a question
    QVERIFY(dialogDuring([this, color] { pick(color, u"Basic Black"_s); }, {}).isEmpty());
    QCOMPARE(hex->text(), u"000000"_s);
    // The code follows the picked color
    QVERIFY(dialogDuring([this, color] { pick(color, u"Basic White"_s); }, {}).isEmpty());
    QCOMPARE(hex->text(), u"FFFFFF"_s);
    QVERIFY(dialogDuring([this, color] { pick(color, u"Basic Black"_s); }, {}).isEmpty());
    // Other code: keep both or adjust
    hex->setText(u"000001"_s);
    QCOMPARE(dialogDuring([this, color] { pick(color, u"Basic White"_s); }, u"Keep both"_s),
             u"The color code 000001 does not fit the color Basic White (FFFFFF)."_s);
    QCOMPARE(hex->text(), u"000001"_s);
    QVERIFY(dialogDuring([this, color] { pick(color, u"Basic White"_s); }, {}).isEmpty());
    QVERIFY(!dialogDuring([this, color] { pick(color, u"Basic Black"_s); }, u"Keep both"_s).isEmpty());
    QVERIFY(!dialogDuring([this, color] { pick(color, u"Basic White"_s); },
                          u"Use color code FFFFFF"_s)
                 .isEmpty());
    QCOMPARE(hex->text(), u"FFFFFF"_s);
    QCOMPARE(minTemp->value(), 210);

    // Own code for a list color: new color
    const QString question = u"The color code 112233 does not fit the color Basic White (FFFFFF)."
                             "\n\nName of the new color:"_s;
    const QStringList asked = namesDuring([&] { typeHex(u"112233"_s); },
                                          {u"basic black"_s, u"  "_s, u"Night"_s});
    QCOMPARE(asked.size(), 3);
    QCOMPARE(asked.at(0), question + u" ["_s + filamentcolors::nearestName(u"112233"_s) + u']');
    QVERIFY(!filamentcolors::nearestName(u"112233"_s).isEmpty());
    QVERIFY(asked.at(1).startsWith(question + u"\n\nbasic black is already in the list; choose "
                                              "another name."_s));
    QVERIFY(asked.at(2).startsWith(question + u"\n\nEnter a name."_s));
    QCOMPARE(color->currentText(), u"Night"_s);
    QCOMPARE(hex->text(), u"112233"_s);
    QCOMPARE(minTemp->value(), 210); // base color temperatures stay
    QVERIFY(tab->payload().contains(u"\"color_name\":\"Night\""_s));
    QCOMPARE(filamentcolors::ownColors(u"Acme"_s, u"PLA+"_s).size(), 1);
    const int own = color->findText(u"Night"_s);
    QVERIFY(own > 0);
    QCOMPARE(color->itemData(own, Qt::ToolTipRole).toString(),
             u"Own color, saved on this computer"_s);
    QVERIFY(color->itemText(own - 1).isEmpty()); // separator

    // Own colors are checked like list colors
    QVERIFY(dialogDuring([this, color] { pick(color, u"Basic Black"_s); }, {}).isEmpty());
    QCOMPARE(hex->text(), u"000000"_s);
    QVERIFY(dialogDuring([this, color] { pick(color, u"Night"_s); }, {}).isEmpty());
    QCOMPARE(hex->text(), u"112233"_s);
    pick(color, u"Basic Black"_s);
    hex->setText(u"000001"_s);
    QCOMPARE(dialogDuring([this, color] { pick(color, u"Night"_s); }, u"Use color code 112233"_s),
             u"The color code 000001 does not fit the color Night (112233)."_s);
    QCOMPARE(hex->text(), u"112233"_s);
    // Keep both: nothing saved
    QCOMPARE(namesDuring([&] { typeHex(u"445566"_s); }, {QString()}).size(), 1);
    QCOMPARE(color->currentText(), u"Night"_s);
    QCOMPARE(hex->text(), u"445566"_s);
    QCOMPARE(filamentcolors::ownColors(u"Acme"_s, u"PLA+"_s).first().hex, u"112233"_s);
    // No question for invalid codes or free names
    QVERIFY(namesDuring([&] { typeHex(u"12"_s); }, {u"X"_s}).isEmpty());
    QVERIFY(namesDuring([&] { typeHex(u"11223344"_s); }, {u"X"_s}).isEmpty());
    typeIn(color, u"Custom"_s);
    QVERIFY(namesDuring([&] { typeHex(u"778899"_s); }, {u"X"_s}).isEmpty());
    QCOMPARE(filamentcolors::ownColors(u"Acme"_s, u"PLA+"_s).size(), 1);

    // Unconfirmed code: Write asks first
    connectReader();
    QVERIFY(!dialogDuring([this, color] { pick(color, u"Basic White"_s); },
                          u"Use color code FFFFFF"_s)
                 .isEmpty());
    hex->setText(u"FEFEFE"_s);
    QCOMPARE(namesDuring([this] { child<QPushButton>(u"openSpoolWrite"_s)->click(); },
                         {u"Snow"_s})
                 .size(),
             1);
    QCOMPARE(color->currentText(), u"Snow"_s);
    QVERIFY(logText().endsWith(u"OpenSpool: checking the tag ... (place it on the reader)"_s));
    FakeClassic tag(64);
    answerSelect("3A1C6DAE", "MIFARE_1K", "08", "[]");
    QVERIFY(answerFake(tag).isEmpty());
    const QString written = tab->payload();
    QVERIFY(written.contains(u"\"color_name\":\"Snow\""_s) && written.contains(u"\"color_hex\":\"FEFEFE\""_s));
    color->setEditText(QString());
    child<QPushButton>(u"openSpoolRead"_s)->click();
    answerSelect("3A1C6DAE", "MIFARE_1K", "08", "[]");
    QVERIFY(answerFake(tag).isEmpty());
    QCOMPARE(tab->payload(), written);

    // Reading: name and code as on the tag
    pick(color, u"Basic White"_s);
    hex->setText(u"FEFEFE"_s);
    QVERIFY(dialogDuring([this, color] { pick(color, u"Basic White"_s); }, u"Keep both"_s)
                .startsWith(u"The color code FEFEFE does not fit"_s));
    child<QPushButton>(u"openSpoolWrite"_s)->click();
    answerSelect("3A1C6DAE", "MIFARE_1K", "08", "[]");
    QVERIFY(answerFake(tag).isEmpty());
    hex->setText(QString());
    child<QPushButton>(u"openSpoolRead"_s)->click();
    answerSelect("3A1C6DAE", "MIFARE_1K", "08", "[]");
    QVERIFY(answerFake(tag).isEmpty());
    QCOMPARE(color->currentText(), u"Basic White"_s);
    QCOMPARE(hex->text(), u"FEFEFE"_s);
    QVERIFY(logText().endsWith(u"The tag has the color code FEFEFE for Basic White; the color "
                               "list has FFFFFF."_s));
    // Read values count as checked
    QVERIFY(namesDuring([&] { emit hex->editingFinished(); }, {u"X"_s}).isEmpty());
}

// All checks, then the corrected form
void TestMainWindow::openSpoolCorrectedThenWritten()
{
    auto *type = child<QComboBox>(u"typeCombo"_s);
    auto *material = child<QComboBox>(u"materialCombo"_s);
    auto *color = child<QComboBox>(u"colorCombo"_s);
    auto *hex = child<QLineEdit>(u"colorHex"_s);
    auto *weight = child<QComboBox>(u"weightCombo"_s);
    auto *write = child<QPushButton>(u"openSpoolWrite"_s);
    auto *tab = m_window->findChild<OpenSpoolTab *>();
    connectReader();
    FakeClassic tag(64);
    const auto writtenAsShown = [&] {
        answerSelect("3A1C6DAE", "MIFARE_1K", "08", "[]");
        QVERIFY(answerFake(tag).isEmpty());
        const QString shown = tab->payload();
        tab->setData({});
        child<QPushButton>(u"openSpoolRead"_s)->click();
        answerSelect("3A1C6DAE", "MIFARE_1K", "08", "[]");
        QVERIFY(answerFake(tag).isEmpty());
        QCOMPARE(tab->payload(), shown);
    };
    // Typed without confirming: type, color and code
    child<QComboBox>(u"brandCombo"_s)->setEditText(u"Acme"_s);
    pick(material, u"PETG"_s);
    color->setEditText(u"Basic White"_s);
    hex->setText(u"112233"_s);
    weight->setEditText(u"750"_s);
    type->setEditText(u"PLA"_s);
    QStringList seen = dialogsDuring([write] { write->click(); },
                                     {u"Use material PLA+"_s, u"Use color code FFFFFF"_s});
    QCOMPARE(seen.size(), 2);
    QVERIFY(seen.at(1).startsWith(u"The color code 112233 does not fit the color Basic White"_s));
    QCOMPARE(type->currentText(), u"PLA"_s);
    QCOMPARE(material->currentText(), u"PLA+"_s);
    QCOMPARE(color->currentText(), u"Basic White"_s);
    QCOMPARE(hex->text(), u"FFFFFF"_s);
    QCOMPARE(weight->currentText(), u"750"_s);
    writtenAsShown();
    // The type follows the material
    material->setEditText(u"PETG"_s);
    color->setEditText(u"Plain Red"_s);
    seen = dialogsDuring([write] { write->click(); },
                         {u"Use filament type PETG"_s, u"Use color code FF0000"_s});
    QCOMPARE(seen.size(), 2);
    QCOMPARE(type->currentText(), u"PETG"_s);
    QCOMPARE(hex->text(), u"FF0000"_s);
    writtenAsShown();
    // Code cleared without an answer: not written
    material->setEditText(u"PEEK"_s);
    type->setEditText(QString());
    color->setEditText(u"Hot"_s);
    hex->clear();
    emit color->lineEdit()->editingFinished();
    QCoreApplication::processEvents();
    QCOMPARE(hex->text(), u"AA5500"_s);
    color->setEditText(u"Clear"_s);
    m_device->takeWritten();
    write->click();
    QCOMPARE(hex->text(), QString());
    QVERIFY(m_device->takeWritten().isEmpty());
    QVERIFY(logText().endsWith(u"A check changed the form; check it and write again."_s));
}

void TestMainWindow::openSpoolDialogsWaitForMouseRelease()
{
    showWindow(1);
    connectReader();
    auto *color = child<QComboBox>(u"colorCombo"_s);
    auto *hex = child<QLineEdit>(u"colorHex"_s);
    auto *write = child<QPushButton>(u"openSpoolWrite"_s);
    child<QComboBox>(u"brandCombo"_s)->setEditText(u"Acme"_s);
    pick(child<QComboBox>(u"materialCombo"_s), u"PLA+"_s);
    pick(color, u"Basic White"_s);
    hex->setFocus();
    QTRY_VERIFY(hex->hasFocus());
    hex->selectAll();
    QTest::keyClicks(hex, u"112233"_s);

    // Focus moves on press: no dialog yet
    QVERIFY(dialogsDuring([write] { QTest::mousePress(write, Qt::LeftButton); },
                          {u"name:Night"_s})
                .isEmpty());
    QVERIFY(write->isDown());
    const QStringList seen = dialogsDuring(
        [write] { QTest::mouseRelease(write, Qt::LeftButton); }, {u"name:Night"_s});
    QCOMPARE(seen.size(), 1);
    QVERIFY(seen.first().startsWith(u"The color code 112233 does not fit the color Basic White"_s));
    QVERIFY(!write->isDown());
    QCOMPARE(color->currentText(), u"Night"_s);
    QVERIFY(logText().endsWith(u"OpenSpool: checking the tag ... (place it on the reader)"_s));
}

void TestMainWindow::openSpoolKeyboardEntry()
{
    showWindow(1);
    auto *brand = child<QComboBox>(u"brandCombo"_s);
    auto *type = child<QComboBox>(u"typeCombo"_s);
    auto *material = child<QComboBox>(u"materialCombo"_s);
    auto *color = child<QComboBox>(u"colorCombo"_s);
    auto *hex = child<QLineEdit>(u"colorHex"_s);
    auto *size = child<QLabel>(u"payloadSize"_s);
    const int pause = FilamentChecks::HexPauseMs + 400;
    QVERIFY(typeKeys(brand->lineEdit(), u"Acme"_s));
    QTest::keyClick(brand->lineEdit(), Qt::Key_Tab);
    QCOMPARE(brand->currentText(), u"Acme"_s);

    // Material by keyboard: the type follows
    QVERIFY(typeKeys(material->lineEdit(), u"PLA+"_s));
    QVERIFY(dialogsDuring([material] { QTest::keyClick(material->lineEdit(), Qt::Key_Tab); }, {})
                .isEmpty());
    QCOMPARE(material->currentText(), u"PLA+"_s);
    QCOMPARE(type->currentText(), u"PLA"_s);
    // Color by keyboard: the code follows
    QVERIFY(typeKeys(color->lineEdit(), u"Basic White"_s));
    QVERIFY(dialogsDuring([color] { QTest::keyClick(color->lineEdit(), Qt::Key_Tab); }, {})
                .isEmpty());
    QCOMPARE(hex->text(), u"FFFFFF"_s);
    QCOMPARE(child<QSpinBox>(u"minTemp"_s)->value(), 210);

    // Incomplete code: no question after the pause
    QVERIFY(typeKeys(hex, u"1122"_s));
    QVERIFY(dialogsDuring({}, {}, pause).isEmpty());
    // Complete code: asked after the pause, in field
    QStringList seen = dialogsDuring([hex] { QTest::keyClicks(hex, u"33"_s); },
                                     {u"key:Escape"_s}, pause);
    QCOMPARE(seen.size(), 1);
    QVERIFY(seen.first().startsWith(u"The color code 112233 does not fit the color Basic White "
                                    "(FFFFFF)."_s));
    QCOMPARE(color->currentText(), u"Basic White"_s);
    QCOMPARE(hex->text(), u"112233"_s);
    QVERIFY(filamentcolors::ownColors(u"Acme"_s, u"PLA+"_s).isEmpty());
    QCOMPARE(m_window->focusWidget(), hex);
    reactivate();
    QTRY_VERIFY(hex->hasFocus());
    // Leaving the field asks no more
    QVERIFY(dialogsDuring([hex] { QTest::keyClick(hex, Qt::Key_Tab); }, {}, pause).isEmpty());

    // Enter asks at once; Return takes the suggestion
    QVERIFY(typeKeys(hex, u"445566"_s));
    seen = dialogsDuring([hex] { QTest::keyClick(hex, Qt::Key_Return); }, {u"key:Return"_s});
    QCOMPARE(seen.size(), 1);
    const QString suggested = filamentcolors::nearestName(u"445566"_s);
    QVERIFY(seen.first().endsWith(u" ["_s + suggested + u']'));
    QCOMPARE(color->currentText(), suggested);
    QCOMPARE(filamentcolors::ownColors(u"Acme"_s, u"PLA+"_s).size(), 1);
    QVERIFY(dialogsDuring({}, {}, pause).isEmpty()); // no second question

    // Eight digits: no question, the form shows why
    QVERIFY(typeKeys(hex, u"11223344"_s));
    QVERIFY(dialogsDuring({}, {}, pause).isEmpty());
    QVERIFY(size->text().contains(u"Color code must have 6 hex digits"_s));
    // A code typed as color moves over
    QVERIFY(typeKeys(color->lineEdit(), u"#00ff88"_s));
    QVERIFY(dialogsDuring([color] { QTest::keyClick(color->lineEdit(), Qt::Key_Tab); }, {})
                .isEmpty());
    QCOMPARE(hex->text(), u"00FF88"_s);
    QVERIFY(color->currentText().isEmpty());
}

void TestMainWindow::openSpoolTypedFieldsThenMouse()
{
    showWindow(1);
    auto *type = child<QComboBox>(u"typeCombo"_s);
    auto *material = child<QComboBox>(u"materialCombo"_s);
    auto *write = child<QPushButton>(u"openSpoolWrite"_s);
    auto *read = child<QPushButton>(u"openSpoolRead"_s);
    child<QComboBox>(u"brandCombo"_s)->setEditText(u"Acme"_s);
    pick(material, u"PLA+"_s);
    pick(child<QComboBox>(u"colorCombo"_s), u"Basic White"_s);
    connectReader();
    const QString checking = u"OpenSpool: checking the tag ... (place it on the reader)"_s;

    // Typed type, mouse on Write: asked after release
    QVERIFY(typeKeys(type->lineEdit(), u"ABS"_s));
    QVERIFY(dialogsDuring([write] { QTest::mousePress(write, Qt::LeftButton); }, {}).isEmpty());
    QStringList seen = dialogsDuring([write] { QTest::mouseRelease(write, Qt::LeftButton); },
                                     {u"Keep both"_s});
    QCOMPARE(seen.size(), 1);
    QVERIFY(seen.first().startsWith(u"The filament type ABS does not fit the material PLA+."_s));
    QVERIFY(!write->isDown());
    QVERIFY(logText().endsWith(checking));
    noTag();
    // Clicked again: straight on
    const qsizetype count = logText().count(checking);
    QVERIFY(dialogsDuring([write] { QTest::mouseClick(write, Qt::LeftButton); }, {}).isEmpty());
    QVERIFY(!write->isDown());
    QCOMPARE(logText().count(checking), count + 1);
    noTag();

    // Typed material, Read clicked: Read runs, then asks
    QVERIFY(typeKeys(material->lineEdit(), u"PETG"_s));
    seen = dialogsDuring([read] { QTest::mouseClick(read, Qt::LeftButton); }, {u"key:Escape"_s});
    QCOMPARE(seen, QStringList{u"The material PETG does not fit the filament type ABS.\n\nTag "
                               "readers choose the printer profile by the filament type."_s});
    QVERIFY(!read->isDown());
    QVERIFY(logText().contains(u"Checking the tag ... (place the tag on the reader)"_s));
    noTag();
    QCOMPARE(type->currentText(), u"ABS"_s);

    // Focus left to another tab: no question there
    QVERIFY(typeKeys(type->lineEdit(), u"TPU"_s));
    auto *tabs = child<QStackedWidget>(u"pages"_s);
    auto *toolsButton = child<SideBar>(u"sideBar"_s)->findChild<QButtonGroup *>()->button(int(MainWindow::Page::Tools));
    seen = dialogsDuring([toolsButton] { QTest::mouseClick(toolsButton, Qt::LeftButton); }, {}, 300);
    QCOMPARE(tabs->currentIndex(), 5);
    QVERIFY(seen.isEmpty());
    // Writing still checks it
    tabs->setCurrentIndex(1);
    seen = dialogsDuring([write] { QTest::mouseClick(write, Qt::LeftButton); }, {u"Keep both"_s});
    QCOMPARE(seen.size(), 1);
    QVERIFY(seen.first().startsWith(u"The filament type TPU does not fit the material PETG."_s));
}

void TestMainWindow::openSpoolDeleteOwnColor()
{
    filamentcolors::saveOwnColor(u"Acme"_s, u"PLA+"_s, u"Night"_s, u"112233"_s);
    filamentcolors::saveOwnColor(u"Acme"_s, u"PETG"_s, u"Sky"_s, u"88CCFF"_s);
    showWindow(1);
    auto *material = child<QComboBox>(u"materialCombo"_s);
    auto *color = child<QComboBox>(u"colorCombo"_s);
    auto *hex = child<QLineEdit>(u"colorHex"_s);
    auto *remove = child<QPushButton>(u"deleteColor"_s);
    QVERIFY(!remove->isEnabled());
    child<QComboBox>(u"brandCombo"_s)->setEditText(u"Acme"_s);
    pick(material, u"PLA+"_s);
    QCOMPARE(color->count(), 4); // two, separator, Night
    QVERIFY(!remove->isEnabled());
    pick(color, u"Basic White"_s);
    QVERIFY(!remove->isEnabled());
    typeIn(color, u"Free"_s);
    QVERIFY(!remove->isEnabled());
    QCOMPARE(remove->toolTip(), u"Only own colors can be deleted."_s);
    QVERIFY(dialogDuring([this, color] { pick(color, u"Night"_s); }, {}).isEmpty());
    QCOMPARE(hex->text(), u"112233"_s);
    QVERIFY(remove->isEnabled());

    // Cancel and Escape keep it
    const QString question = u"Delete the own color Night of Acme PLA+?"_s;
    QCOMPARE(dialogsDuring([remove] { QTest::mouseClick(remove, Qt::LeftButton); },
                           {u"Cancel"_s}),
             QStringList{question});
    QCOMPARE(dialogsDuring([remove] { QTest::mouseClick(remove, Qt::LeftButton); },
                           {u"key:Escape"_s}),
             QStringList{question});
    QCOMPARE(filamentcolors::ownColors(u"Acme"_s, u"PLA+"_s).size(), 1);
    QVERIFY(color->findText(u"Night"_s) >= 0);
    // Delete: gone from list and settings, form kept
    QCOMPARE(dialogsDuring([remove] { QTest::mouseClick(remove, Qt::LeftButton); },
                           {u"Delete"_s}),
             QStringList{question});
    QVERIFY(filamentcolors::ownColors(u"Acme"_s, u"PLA+"_s).isEmpty());
    QCOMPARE(color->findText(u"Night"_s), -1);
    QCOMPARE(color->count(), 2); // no separator left
    QCOMPARE(color->currentText(), u"Night"_s);
    QCOMPARE(hex->text(), u"112233"_s);
    QVERIFY(!remove->isEnabled());
    QCOMPARE(filamentcolors::ownColors(u"Acme"_s, u"PETG"_s).size(), 1);
    // Now a free name: no questions on Write
    connectReader();
    QVERIFY(dialogsDuring([this] { child<QPushButton>(u"openSpoolWrite"_s)->click(); }, {})
                .isEmpty());
    QVERIFY(logText().endsWith(u"OpenSpool: checking the tag ... (place it on the reader)"_s));
    noTag();
    // The other material still lists its own color
    QVERIFY(dialogsDuring([this, material] { pick(material, u"PETG"_s); }, {}).isEmpty());
    QVERIFY(color->findText(u"Sky"_s) > 0);
    QVERIFY(!dialogDuring([this, color] { pick(color, u"Sky"_s); }, u"Keep both"_s).isEmpty());
    QVERIFY(remove->isEnabled());
    QCOMPARE(remove->toolTip(), u"Delete own color"_s);
    child<QComboBox>(u"brandCombo"_s)->setEditText(u"Other"_s);
    QVERIFY(!remove->isEnabled());
}

// Off until there is something to write
void TestMainWindow::buttonsWithoutInput()
{
    auto *clone = child<QPushButton>(u"bambuClone"_s);
    auto *material = child<QComboBox>(u"bambuMaterial"_s);
    auto *analyse = child<QPushButton>(u"analyseButton"_s);
    QCOMPARE(clone->toolTip(), ReaderConnection::notConnectedMessage());
    QCOMPARE(analyse->toolTip(), ReaderConnection::notConnectedMessage());
    connectReader();
    QVERIFY(analyse->toolTip().startsWith(u"Reads the tag with the known keys"_s));
    const int task = m_window->connection()->processes()->begin(u"Other"_s);
    QCOMPARE(analyse->toolTip(), m_window->connection()->busyMessage());
    auto *flash = child<QPushButton>(u"flashButton"_s), *wifi = child<QPushButton>(u"wifiButton"_s);
    for (const QPushButton *b : {flash, wifi}) {
        QVERIFY(!b->isEnabled());
        QCOMPARE(b->toolTip(), m_window->connection()->busyMessage());
    }
    m_window->connection()->processes()->end(task);
    QVERIFY(flash->isEnabled() && flash->toolTip().isEmpty());
    QVERIFY(wifi->toolTip().startsWith(u"Network of the reader"_s));
    QVERIFY(!clone->isEnabled());
    QCOMPARE(clone->toolTip(), u"Select material, type and color first."_s);
    material->setCurrentIndex(material->findText(u"PLA"_s));
    QVERIFY(!clone->isEnabled()); // no color yet
    selectBambuVariant();
    QVERIFY(clone->isEnabled());
    QCOMPARE(clone->toolTip(), u"Onto a magic tag: an original cannot be changed."_s);
    material->setCurrentIndex(-1);
    QVERIFY(!clone->isEnabled());

    auto *write = child<QPushButton>(u"nfcVWriteButton"_s);
    auto *hex = child<QLineEdit>(u"nfcVHex"_s);
    for (const auto &[text, on] : {std::pair("", false), {"01020304", true}, {"0102030", false}, {"01 02", true}, {"", false}}) {
        hex->setText(QString::fromLatin1(text));
        QCOMPARE(write->isEnabled(), on);
        QCOMPARE(write->toolTip() == hex->toolTip(), !on);
    }

    auto *other = child<QTableWidget>(u"optOther"_s);
    auto *remove = child<QPushButton>(u"optOtherRemove"_s);
    auto *field = child<QComboBox>(u"optOtherField"_s);
    QVERIFY(!remove->isEnabled());
    for (const QString &name : {u"country_of_origin"_s, u"aux.workgroup"_s}) {
        field->setCurrentIndex(field->findData(name));
        child<QPushButton>(u"optOtherAdd"_s)->click();
    }
    QCOMPARE(other->rowCount(), 2);
    other->selectRow(0);
    QVERIFY(remove->isEnabled());
    remove->click();
    QCOMPARE(other->rowCount(), 1);
    QCOMPARE(other->currentRow(), 0); // the next can go at once
    QVERIFY(remove->isEnabled());
    remove->click();
    QCOMPARE(other->rowCount(), 0);
    QVERIFY(!remove->isEnabled());
    // Emptied by reading a tag
    child<QPushButton>(u"optOtherAdd"_s)->click();
    QVERIFY(remove->isEnabled());
    QVERIFY(remove->toolTip().isEmpty());
    m_window->findChild<OpenPrintTagTab *>()->setFields({}, {});
    QCOMPARE(other->rowCount(), 0);
    QVERIFY(!remove->isEnabled());
    QCOMPARE(remove->toolTip(), u"Select a field in the table first."_s);
}

void TestMainWindow::buttonsWithoutReader()
{
    fillActionInputs();
    showWindow(0);
    const auto states = [this] {
        QList<bool> enabled;
        for (const QString &name : readerActions())
            enabled << child<QPushButton>(name)->isEnabled();
        return enabled;
    };
    const QList<bool> allOff(readerActions().size(), false);
    const QList<bool> allOn(readerActions().size(), true);
    QCOMPARE(states(), allOff);
    // Clicks do nothing
    for (const QString &name : readerActions()) {
        auto *button = child<QPushButton>(name);
        if (name.startsWith(u"nfcV"_s)) // box hidden without a reader
            continue;
        reveal(button);
        QVERIFY2(button->isVisible(), qPrintable(name));
        const QString before = logText();
        QVERIFY(dialogsDuring([button] { QTest::mouseClick(button, Qt::LeftButton); }, {})
                    .isEmpty());
        QVERIFY2(!button->isDown(), qPrintable(name));
        QCOMPARE(logText(), before);
    }
    connectLoopback();
    QCOMPARE(states(), allOn);
    m_window->connection()->close();
    QCOMPARE(states(), allOff);
}

void TestMainWindow::disconnectDuringActions()
{
    showWindow(0);
    auto *status = m_window->findChild<ProcessStatus *>(u"processStatus"_s);
    fillOpenSpoolForm();
    fillActionInputs();
    for (const QString &name : readerActions()) {
        connectLoopback();
        feedReader();
        m_device->takeWritten();
        auto *button = child<QPushButton>(name);
        reveal(button);
        const qsizetype before = logText().size();
        dialogsDuring([button] { QTest::mouseClick(button, Qt::LeftButton); }, {}, 20);
        const bool sentCommand = !m_device->takeWritten().isEmpty();
        // Reader gone mid-action
        m_window->connection()->close();
        QTRY_COMPARE(status->percent(), -1);
        QVERIFY2(!button->isEnabled(), qPrintable(name));
        QVERIFY2(!QApplication::activeModalWidget(), qPrintable(name));
        QVERIFY2(!sentCommand || logText().mid(before).contains(u"Reader disconnected."_s),
                 qPrintable(name));
        // A new action starts normally
        connectLoopback();
        feedReader();
        m_device->takeWritten();
        QVERIFY2(ping(), qPrintable(name));
        QVERIFY2(!m_device->takeWritten().isEmpty(), qPrintable(name + u": stuck"_s));
        QVERIFY2(!button->isEnabled(), qPrintable(name)); // ping running
        m_window->connection()->close();
    }
}

void TestMainWindow::openSpoolWriteFailuresPointToReset()
{
    const QString hint = u"Reset the tag if possible: Tools → Reset tag"_s;
    const QString analysis = u"What is on the tag: Tools → Analyse tag"_s;
    const QString toAnalysis = u"omnispool:analyse"_s;
    connectLoopback();
    feedReader();
    fillOpenSpoolForm();

    // MIFARE Classic with a foreign key
    FakeClassic foreign(64);
    foreign.setTrailer(0, QByteArray::fromHex("112233445566"), QByteArray::fromHex("FF0780"), 0x69,
                       mfc::transportKey());
    child<QPushButton>(u"openSpoolWrite"_s)->click();
    answerCheck(foreign);
    QVERIFY(logText().contains(u"OpenSpool: nothing written. Sector 0: no known key fits."_s));
    // No reset possible: link to the analysis
    QVERIFY(logText().contains(u"OpenSpool: nothing written. Sector 0: no known key fits."_s));
    QCOMPARE(logText().count(analysis), 1);
    QCOMPARE(logText().count(hint), 0);
    QCOMPARE(logLinks(), QStringList{toAnalysis});
    QCOMPARE(foreign.writes, 0);
    QVERIFY(m_device->takeWritten().isEmpty());

    // Bambu Lab tag
    FakeClassic bambu(64);
    makeBambuTag(bambu, false);
    child<QPushButton>(u"openSpoolWrite"_s)->click();
    answerCheck(bambu);
    QVERIFY(logText().contains(u"nothing written. The tag holds Bambu Lab data."_s));
    QCOMPARE(logText().count(analysis), 2);
    QCOMPARE(logLinks(), (QStringList{toAnalysis, toAnalysis}));

    // NTAG locked for good
    FakeNtag locked = ntagFake("NTAG215", "E1103E0F", 255, QByteArray(504, '\0'));
    child<QPushButton>(u"openSpoolWrite"_s)->click();
    answerCheck(locked);
    QVERIFY(logText().contains(u"locked (read-only)"_s));
    QCOMPARE(logText().count(analysis), 3);
    QCOMPARE(logText().count(hint), 0);

    // Reader refuses the write
    FakeNtag blank = ntagFake("NTAG215", "E1103E00", 255, QByteArray(504, '\0'));
    child<QPushButton>(u"openSpoolWrite"_s)->click();
    passNtagCheck(blank);
    QCOMPARE(sent().value(u"cmd"_s).toString(), u"ntagread"_s);
    m_device->feedReply(ntagLine("NTAG215", "E1103E00", 255, QByteArray(504, '\0')));
    const QJsonObject write = sent();
    QCOMPARE(write.value(u"cmd"_s).toString(), u"ntagwrite"_s);
    failTwice(write, {{u"status"_s, u"error"_s}, {u"code"_s, u"write_failed"_s},
                      {u"message"_s, u"Write failed at page 4"_s}});
    QVERIFY(logText().contains(u"Writing failed."_s));
    QCOMPARE(logText().count(hint), 1);
    QCOMPARE(logLinks().last(), u"omnispool:reset?uid=04AABBCCDDEEFF"_s);

    // Wrong tag type
    FakeClassic mini(20);
    child<QPushButton>(u"openSpoolWrite"_s)->click();
    answerCheck(mini);
    QVERIFY(logText().contains(u"nothing written. OpenSpool needs a MIFARE Classic tag with 1K or 4K."_s));
    // A reset would not help
    QCOMPARE(logText().count(hint), 1);
    QCOMPARE(logText().count(analysis), 4);
    QCOMPARE(logLinks().last(), toAnalysis);

    // Reading never shows it
    const qsizetype links = logLinks().size();
    child<QPushButton>(u"openSpoolRead"_s)->click();
    answerSelect("3A1C6DAE", "MIFARE_MINI", "09", "[]");
    QCOMPARE(logText().count(hint), 1);
    QCOMPARE(logLinks().size(), links);
}

void TestMainWindow::logLinksStartResetAndAnalysis()
{
    m_window->show();
    QVERIFY(QTest::qWaitForWindowExposed(m_window));
    auto *log = child<QPlainTextEdit>(u"log"_s);
    auto *tabs = child<QStackedWidget>(u"pages"_s);
    auto *tools = child<QPlainTextEdit>(u"toolsOutput"_s);
    connectLoopback();
    feedReader();
    fillOpenSpoolForm();

    // Readable foreign data: reset possible
    FakeClassic card(64);
    card.setTrailer(2, mfc::transportKey(), QByteArray::fromHex("7F0788"), 0x69,
                    mfc::transportKey());
    tabs->setCurrentIndex(1);
    child<QPushButton>(u"openSpoolWrite"_s)->click();
    answerCheck(card);
    QCOMPARE(logLinks(), QStringList{u"omnispool:reset?uid=3A1C6DAE"_s});
    const QPoint link = lastLogLink();
    QCOMPARE(log->anchorAt(link), u"omnispool:reset?uid=3A1C6DAE"_s);

    // Hand cursor only over the link
    const Qt::CursorShape plain = log->viewport()->cursor().shape();
    QMouseEvent over(QEvent::MouseMove, link, log->viewport()->mapToGlobal(link), Qt::NoButton,
                     Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(log->viewport(), &over);
    QCOMPARE(log->viewport()->cursor().shape(), Qt::PointingHandCursor);
    const QPoint stamp(4, link.y());
    QVERIFY(log->anchorAt(stamp).isEmpty());
    QMouseEvent away(QEvent::MouseMove, stamp, log->viewport()->mapToGlobal(stamp), Qt::NoButton,
                     Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(log->viewport(), &away);
    QCOMPARE(log->viewport()->cursor().shape(), plain);
    // Click beside the link: nothing happens
    QTest::mouseClick(log->viewport(), Qt::LeftButton, {}, stamp);
    QCOMPARE(tabs->currentIndex(), 1);
    QVERIFY(m_device->takeWritten().isEmpty());

    // Link: analysis, then the usual confirmation
    answerNextMessageBox(QMessageBox::Cancel);
    QTest::mouseClick(log->viewport(), Qt::LeftButton, {}, lastLogLink());
    QCOMPARE(tabs->currentIndex(), 5);
    QVERIFY(tools->isVisible());
    QVERIFY(answerFake(card).isEmpty());
    QVERIFY(tools->toPlainText().contains(u"Reset cancelled; the tag was not changed."_s));
    QCOMPARE(card.writes, 0);
    // Later lines are no links
    QCOMPARE(logLinks().size(), 1);

    // Another tag on the reader: no dialog
    FakeClassic other(64);
    other.uid = u"11223344"_s;
    tabs->setCurrentIndex(1);
    QTest::mouseClick(log->viewport(), Qt::LeftButton, {}, lastLogLink());
    QVERIFY(answerFake(other).isEmpty());
    QVERIFY(logText().contains(u"nothing was reset"_s));
    QCOMPARE(other.writes, 0);

    // Confirmed: the tag is reset
    answerDialogs({u"Reset"_s});
    QTest::mouseClick(log->viewport(), Qt::LeftButton, {}, lastLogLink());
    QVERIFY(answerFake(card).isEmpty());
    QVERIFY(logText().contains(u"Tag reset."_s));
    QVERIFY(card.writes > 0);

    // Reset impossible: link to the analysis
    FakeClassic foreign(64);
    foreign.setTrailer(0, QByteArray::fromHex("112233445566"), QByteArray::fromHex("FF0780"), 0x69,
                       mfc::transportKey());
    tabs->setCurrentIndex(1);
    child<QPushButton>(u"openSpoolWrite"_s)->click();
    answerCheck(foreign);
    QCOMPARE(logLinks().last(), u"omnispool:analyse"_s);
    QTest::mouseClick(log->viewport(), Qt::LeftButton, {}, lastLogLink());
    QCOMPARE(tabs->currentIndex(), 5);
    QVERIFY(child<QPlainTextEdit>(u"toolsOutput"_s)->isVisible());
    QVERIFY(answerFake(foreign).isEmpty());
    QVERIFY(child<QPlainTextEdit>(u"toolsOutput"_s)->toPlainText().contains(u"0       no known key fits"_s));
    QCOMPARE(foreign.writes, 0);

    // Without a reader: only a message
    m_window->connection()->close();
    QTest::mouseClick(log->viewport(), Qt::LeftButton, {}, lastLogLink());
    QVERIFY(logText().endsWith(u"Connect to the reader first."_s));
    QVERIFY(m_device->takeWritten().isEmpty());
}

void TestMainWindow::openSpoolSelectRoutesTags()
{
    connectLoopback();
    feedReader();
    child<QPushButton>(u"openSpoolRead"_s)->click();
    answerSelect("04AABBCCDDEEFF", "ULTRALIGHT_NTAG", "00", "[]");
    QCOMPARE(sent().value(u"cmd"_s).toString(), u"ntagread"_s);
    m_device->feedReply(ntagLine("NTAG215", "E1103E00", 255, QByteArray(504, '\0')));

    child<QPushButton>(u"openSpoolRead"_s)->click();
    answerSelect("3A1C6DAE", "MIFARE_MINI", "09", "[]");
    QVERIFY(logText().contains(u"needs a MIFARE Classic tag with 1K or 4K"_s));
    QVERIFY(m_device->takeWritten().isEmpty());

    child<QPushButton>(u"openSpoolRead"_s)->click();
    answerSelect("3A1C6DAE", "UNKNOWN", "20", "[]");
    QVERIFY(logText().contains(u"needs an NTAG21x or a MIFARE Classic 1K/4K tag"_s));
    QVERIFY(m_device->takeWritten().isEmpty());

    // Blank tag: nothing to read
    FakeClassic tag(64);
    child<QPushButton>(u"openSpoolRead"_s)->click();
    answerSelect("3A1C6DAE", "MIFARE_1K", "08", "[]");
    QVERIFY(answerFake(tag).isEmpty());
    QVERIFY(logText().contains(u"The tag holds no OpenSpool data."_s));
}

void TestMainWindow::analysisErrors()
{
    auto *out = child<QPlainTextEdit>(u"toolsOutput"_s);
    connectLoopback();
    feedOldFirmware();
    QTest::mouseClick(child<QPushButton>(u"analyseButton"_s), Qt::LeftButton);
    QVERIFY(out->toPlainText().contains(u"OmniSpool needs version 32 or newer"_s));
    QVERIFY(m_device->takeWritten().isEmpty());

    feedReader();
    QTest::mouseClick(child<QPushButton>(u"analyseButton"_s), Qt::LeftButton);
    reply(sent(), {{u"status"_s, u"error"_s}, {u"code"_s, u"no_tag"_s}, {u"message"_s, u"No tag detected (timeout)"_s}});
    QVERIFY(out->toPlainText().contains(u"Error: No tag on the reader."_s));
}

// The same list as "tag info"
void TestMainWindow::analysisModes()
{
    auto *out = child<QPlainTextEdit>(u"toolsOutput"_s);
    connectLoopback();
    feedReader();
    FakeClassic tag(64);
    QTest::mouseClick(child<QPushButton>(u"analyseButton"_s), Qt::LeftButton);
    QVERIFY(!out->toPlainText().contains(u"Modes:"_s));
    QVERIFY(answerFake(tag).isEmpty());
    const QString text = out->toPlainText();
    QCOMPARE(text.count(u"Modes:"_s), 1);
    QVERIFY2(text.contains(u"OpenSpool: possible (NDEF on MIFARE Classic"_s), qPrintable(text));
    QVERIFY2(text.contains(u"TigerTag: not possible (needs an NTAG213, NTAG215 or NTAG216)"_s), qPrintable(text));
    tagid::Identity identity;
    identity.uid = tag.uid;
    identity.type = u"MIFARE_1K"_s;
    identity.sak = u"08"_s;
    identity.magicChecked = true;
    const QStringList info = tagreport::tagInfoLines(identity);
    const qsizetype modes = info.indexOf(u"Modes:"_s);
    QVERIFY(modes > 0 && modes < info.size() - 1);
    for (const QString &line : info.mid(modes + 1))
        QVERIFY2(text.contains(line.trimmed()), qPrintable(line + u'\n' + text));
    // Before the reset, and not without a tag
    QVERIFY(text.indexOf(u"Modes:"_s) < text.indexOf(u"Reset:"_s));
    out->clear();
    QTest::mouseClick(child<QPushButton>(u"analyseButton"_s), Qt::LeftButton);
    reply(sent(), {{u"status"_s, u"error"_s}, {u"code"_s, u"no_tag"_s}, {u"message"_s, u"No tag"_s}});
    QVERIFY(!out->toPlainText().contains(u"Modes:"_s));
}

void TestMainWindow::bambuReadSavesDump()
{
    connectLoopback();
    QTest::mouseClick(child<QPushButton>(u"bambuRead"_s), Qt::LeftButton);
    const auto collection = [this] { return FakeOriginals::saved(Kind::Bambu, m_shippedDir); };
    const QByteArray before = collection();
    answerBambuRead(u"C0FFEE01"_s, blocks("PETG", "PETG HF"));
    // Own scans: own folder, collection untouched
    QVERIFY(QFile::exists(QDir(m_scanDir).filePath(u"C0FFEE01.json"_s)));
    QVERIFY(QFile::exists(QDir(m_scanDir).filePath(u"index.json"_s)));
    QVERIFY(!before.isEmpty());
    QCOMPARE(collection(), before);
    QVERIFY(!QDir(m_ownDir).exists());
    // Saved with the derived key A
    const QByteArray keyA = BambuDump::deriveKeysA(QByteArray::fromHex("C0FFEE01")).at(0);
    QCOMPARE(BambuDumpStore().readDump(u"C0FFEE01"_s).data.mid(3 * 16, 6), keyA);
    QFile saved(QDir(m_scanDir).filePath(u"C0FFEE01.json"_s));
    QVERIFY(saved.open(QIODevice::ReadOnly));
    QCOMPARE(QJsonDocument::fromJson(saved.readAll()).object().value(u"blocks"_s).toArray().at(3)
                 .toString().left(12),
             QString::fromLatin1(keyA.toHex().toUpper()));
    QVERIFY(logText().contains(u"Tag saved:"_s));
    auto *material = child<QComboBox>(u"bambuMaterial"_s);
    QVERIFY(material->findText(u"PETG"_s) >= 0);
    // The lists follow the tag
    QCOMPARE(material->currentText(), u"PETG"_s);
}

void TestMainWindow::bambuReadKeepsStoredDump()
{
    // Stored dump with key B, as the collection
    QJsonArray stored = blocks("PLA", "PLA Basic");
    stored[0] = u"0E8976BB"_s + stored.at(0).toString().mid(8);
    stored[3] = u"000000000000878787690A0B0C0D0E0F"_s;
    m_dumps[Black] << dumpOf(u"0E8976BB"_s, bytesOf(stored));
    saveDumps(m_shippedDir, m_dumps);
    m_window->findChild<BambuTab *>()->reloadStore();
    const auto fileBytes = [this] { return FakeOriginals::saved(Kind::Bambu, m_shippedDir); };
    const QByteArray before = fileBytes();
    connectLoopback();
    feedReader();

    // Same tag, key B not readable
    QJsonArray scan = stored;
    scan[3] = u"00000000000087878769000000000000"_s;
    QTest::mouseClick(child<QPushButton>(u"bambuRead"_s), Qt::LeftButton);
    answerBambuRead(u"0E8976BB"_s, scan);
    QVERIFY(logText().contains(u"This tag is already saved."_s));
    QVERIFY(!logText().contains(u"Tag saved:"_s));
    QCOMPARE(fileBytes(), before);
    // AMS check: both keys follow from the UID
    QTest::mouseClick(child<QPushButton>(u"bambuAmsCheck"_s), Qt::LeftButton);
    answerSelect("0E8976BB", "MIFARE_1K", "08", "[]");
    reply(sent(), {{u"status"_s, u"ok"_s}, {u"block"_s, 0}, {u"writable"_s, false}});
    const QJsonObject probeB = sent();
    QVERIFY(probeB.value(u"keyb"_s).toBool() && probeB.value(u"key"_s).toString() != u"000000000000"_s);
    reply(probeB, {{u"status"_s, u"ok"_s}, {u"block"_s, 0}, {u"writable"_s, false}});
    QVERIFY(logText().contains(u"The AMS cannot overwrite this tag."_s));

    // Different content: stored file kept
    QTest::mouseClick(child<QPushButton>(u"bambuRead"_s), Qt::LeftButton);
    answerBambuRead(u"0E8976BB"_s, blocks("PETG", "PETG HF"));
    QVERIFY(logText().contains(u"Warning: the tag differs from the saved data of tag 0E8976BB"_s));
    QCOMPARE(fileBytes(), before);
    QVERIFY(m_window->findChild<BambuTab *>()->findChild<SpoolCard *>()->text().contains(u"PETG HF"_s));

    // Own scan broken: replaced
    m_dumps[Black].removeLast();
    saveDumps(m_shippedDir, m_dumps);
    m_window->findChild<BambuTab *>()->reloadStore();
    QVERIFY(QDir().mkpath(m_scanDir));
    QFile f(QDir(m_scanDir).filePath(u"0E8976BB.json"_s));
    QVERIFY(f.open(QIODevice::WriteOnly) && f.write("{\"uid\":") > 0);
    f.close();
    QTest::mouseClick(child<QPushButton>(u"bambuRead"_s), Qt::LeftButton);
    answerBambuRead(u"0E8976BB"_s, scan);
    QVERIFY(logText().contains(u"Tag saved:"_s));
    QVERIFY(BambuDumpStore().readDump(u"0E8976BB"_s).isValid());

    // Own scan of another tag: unused, not replaced
    QFile foreign(QDir(m_scanDir).filePath(u"0E8976BB.json"_s));
    QVERIFY(foreign.open(QIODevice::ReadWrite));
    const QByteArray other = foreign.readAll().replace("\"0E8976BB\"", "\"0E8976BC\"");
    QVERIFY(foreign.resize(0) && foreign.seek(0) && foreign.write(other) == other.size());
    foreign.close();
    child<QPlainTextEdit>(u"log"_s)->clear();
    QTest::mouseClick(child<QPushButton>(u"bambuRead"_s), Qt::LeftButton);
    answerBambuRead(u"0E8976BB"_s, scan);
    QVERIFY2(logText().contains(u"cannot be read or belongs to another tag"_s), qPrintable(logText()));
    QVERIFY(!logText().contains(u"Tag saved:"_s));
    QVERIFY(foreign.open(QIODevice::ReadOnly));
    QCOMPARE(foreign.readAll(), other);
    QVERIFY(!BambuDumpStore().readDump(u"0E8976BB"_s).isValid());
}

// Bambu clone of UID C0FFEE01, dump optional
void TestMainWindow::makeBambuTag(FakeClassic &tag, bool saveDump)
{
    tag.uid = u"C0FFEE01"_s;
    tag.memory.replace(0, 4, QByteArray::fromHex("C0FFEE01"));
    const QList<QByteArray> keysA = BambuDump::deriveKeysA(QByteArray::fromHex("C0FFEE01"));
    for (int s = 0; s < 16; ++s) {
        tag.setTrailer(s, keysA.at(s), QByteArray::fromHex("878787"), 0x69,
                       QByteArray(6, char(0xB0 + s)));
        for (int b = qMax(1, s * 4); b < s * 4 + 3; ++b)
            tag.memory.replace(b * 16, 16, QByteArray(16, char(0x11)));
    }
    if (!saveDump)
        return;
    QByteArray data;
    for (int b = 0; b < 64; ++b)
        data += tag.block(b);
    m_dumps[Black] << dumpOf(u"C0FFEE01"_s, data);
    saveDumps(m_shippedDir, m_dumps);
    m_window->findChild<BambuTab *>()->reloadStore();
}

void TestMainWindow::resetOpenSpoolCard()
{
    // OpenSpool card as OmniSpool writes it
    FakeClassic tag(64);
    QString error;
    OpenSpoolData d;
    d.type = u"PLA"_s;
    d.brand = u"Acme"_s;
    d.colorHex = u"112233"_s;
    d.minTemp = 190;
    d.maxTemp = 220;
    for (const mfc::Write &w : mfc::planNdef(64, openspool::toNdefMessage(d), mfc::Protection::None,
                                             {}, &error)) {
        tag.handle({{u"cmd"_s, u"mfcwrite"_s}, {u"uid"_s, tag.uid}, {u"block"_s, w.block},
                    {u"data"_s, QString::fromLatin1(w.data.toHex())}, {u"key"_s, u"FFFFFFFFFFFF"_s}});
    }
    connectLoopback();
    feedReader();

    // Analysis only: nothing written
    auto *view = child<QPlainTextEdit>(u"toolsOutput"_s);
    m_window->showPage(MainWindow::Page::Tools);
    m_window->show();
    view->setFixedHeight(150); // shorter than the analysis
    for (int i = 0; i < 200; ++i)
        view->appendPlainText(u"earlier output %1"_s.arg(i));
    QTest::mouseClick(child<QPushButton>(u"analyseButton"_s), Qt::LeftButton);
    QVERIFY(answerFake(tag).isEmpty());
    // Summary visible without scrolling
    QCoreApplication::processEvents();
    const QTextBlock title = view->document()->findBlockByNumber(201);
    QCOMPARE(title.text(), u"── Tag 3A1C6DAE ────────────────────────────"_s);
    const QRect area = view->viewport()->rect();
    QVERIFY(view->cursorForPosition(area.topLeft()).blockNumber() <= 201);
    QVERIFY(view->cursorForPosition(area.bottomLeft()).blockNumber() > 201);
    const QString analysis = view->toPlainText();
    QVERIFY2(analysis.contains(u"Content:  OpenSpool (PLA, Acme, #112233)"_s), qPrintable(analysis));
    QVERIFY(analysis.contains(u"\n0       A0A1A2A3A4A5 (MAD)   FFFFFFFFFFFF (transport)  787788\n"_s));
    QVERIFY(analysis.contains(u"\n1–15    D3F7D3F7D3F7 (NDEF)  FFFFFFFFFFFF (transport)  7F0788\n"_s));
    QVERIFY(analysis.contains(u"Reset:    possible"_s));
    const int writes = tag.writes;
    PasswordStore *store = m_window->passwordStore();
    store->add(NtagPassword::fromHex(u"Shelf"_s, u"11223344AABB"_s), [](bool, const QString &) {});
    QTRY_VERIFY(store->contains(u"Shelf"_s));
    store->setPasswordForUid(tag.uid, u"Shelf"_s);

    answerDialogs({u"Cancel"_s});
    QTest::mouseClick(child<QPushButton>(u"resetTagButton"_s), Qt::LeftButton);
    QVERIFY(answerFake(tag).isEmpty());
    QCOMPARE(tag.writes, writes);
    QCOMPARE(store->passwordForUid(tag.uid), u"Shelf"_s);
    answerDialogs({u"Reset"_s});
    QTest::mouseClick(child<QPushButton>(u"resetTagButton"_s), Qt::LeftButton);
    QVERIFY(answerFake(tag).isEmpty());
    QVERIFY(store->passwordForUid(tag.uid).isEmpty()); // no password left on it
    QVERIFY(tag.writes > writes);
    const QString out = child<QPlainTextEdit>(u"toolsOutput"_s)->toPlainText();
    QVERIFY2(out.contains(u"Tag reset."_s), qPrintable(out));
    QVERIFY(logText().contains(u"Tag reset."_s));
    const QByteArray ff = mfc::transportKey();
    for (int s = 0; s < 16; ++s) {
        QCOMPARE(tag.block(s * 4 + 3), mfc::trailer(ff, QByteArray::fromHex("FF0780"), 0x69, ff));
        for (int b = qMax(1, s * 4); b < s * 4 + 3; ++b)
            QCOMPARE(tag.block(b), QByteArray(16, '\0'));
    }
    QVERIFY(!logText().contains(u"Reader error"_s));
}

// Block 0 repaired: the sectors keep their password
void TestMainWindow::resetWrongTypeKeepsPassword()
{
    FakeClassic tag(64);
    tag.block0Writable = true;
    tag.sakFromBlock0 = true;
    tag.memory.replace(0, 16, QByteArray::fromHex("3A1C6DAEE500440003EF37C33A19A090"));
    PasswordStore *store = m_window->passwordStore();
    store->add(NtagPassword::fromHex(u"Shelf"_s, u"11223344AABB"_s), [](bool, const QString &) {});
    QTRY_VERIFY(store->contains(u"Shelf"_s));
    store->setPasswordForUid(tag.uid, u"Shelf"_s);
    connectLoopback();
    feedReader();
    answerDialogs({u"Reset"_s});
    QTest::mouseClick(child<QPushButton>(u"resetTagButton"_s), Qt::LeftButton);
    QVERIFY(answerFake(tag).isEmpty());
    QCOMPARE(tag.block(0), QByteArray::fromHex("3A1C6DAEE508040003EF37C33A19A090"));
    QCOMPARE(store->passwordForUid(tag.uid), u"Shelf"_s);
}

void TestMainWindow::resetOriginalNeedsCheckBox()
{
    FakeClassic tag(64);
    makeBambuTag(tag, true);
    const QByteArray before = tag.memory;
    connectLoopback();
    feedReader();
    auto *out = child<QPlainTextEdit>(u"toolsOutput"_s);

    // Reset stays disabled without the check box
    answerDialogs({u"Reset"_s});
    QTest::mouseClick(child<QPushButton>(u"resetTagButton"_s), Qt::LeftButton);
    QVERIFY(answerFake(tag).isEmpty());
    QVERIFY(out->toPlainText().contains(u"Content:  Bambu Lab"_s));
    QVERIFY(out->toPlainText().contains(u"Reset cancelled; the tag was not changed."_s));
    QCOMPARE(tag.memory, before);

    answerDialogs({u"check:I know what I am doing and want to erase this tag."_s, u"Reset"_s});
    QTest::mouseClick(child<QPushButton>(u"resetTagButton"_s), Qt::LeftButton);
    QVERIFY(answerFake(tag).isEmpty());
    QVERIFY2(out->toPlainText().contains(u"Tag reset."_s), qPrintable(out->toPlainText()));
    QCOMPARE(tag.keyB(5), mfc::transportKey());
}

void TestMainWindow::cloneTag()
{
    auto *out = child<QPlainTextEdit>(u"toolsOutput"_s);
    auto *source = child<QLabel>(u"cloneSource"_s);
    auto *readButton = child<QPushButton>(u"cloneReadButton"_s);
    auto *writeButton = child<QPushButton>(u"cloneWriteButton"_s);
    QVERIFY(source->text().startsWith(u"Only between tags of the same kind"_s));
    connectLoopback();
    feedReader();
    // Nothing read yet
    writeButton->click();
    QVERIFY(sent().isEmpty());
    QCOMPARE(out->toPlainText(), u"Read the tag to clone first."_s);

    FakeClassic from(64);
    makeBambuTag(from, true);
    from.memory.replace(0, 8, QByteArray::fromHex("C0FFEE01D0080400")); // BCC, SAK, ATQA
    const QByteArray original = from.memory;
    readButton->click();
    QVERIFY(!writeButton->isEnabled()); // while reading
    QVERIFY(answerFake(from).isEmpty());
    QVERIFY(writeButton->isEnabled());
    QCOMPARE(from.writes, 0);
    QVERIFY2(source->text().startsWith(u"Source: MIFARE Classic 1K, UID C0FFEE01"_s), qPrintable(source->text()));
    QVERIFY(out->toPlainText().contains(u"Ready to clone: MIFARE Classic 1K, UID C0FFEE01"_s));
    // Only the result, no analysis
    QVERIFY(!out->toPlainText().contains(u"Content:"_s) && !out->toPlainText().contains(u"Access bits"_s));

    FakeClassic to(64);
    to.block0Writable = true;
    answerDialogs({u"Cancel"_s});
    writeButton->click();
    QVERIFY(answerFake(to).isEmpty());
    QVERIFY(out->toPlainText().contains(u"Cancelled; nothing written."_s));
    QCOMPARE(to.writes, 0);
    answerDialogs({u"Write"_s});
    writeButton->click();
    QVERIFY(answerFake(to).isEmpty());
    QVERIFY2(logText().contains(u"OK: clone written and compared, UID C0FFEE01."_s), qPrintable(logText()));
    for (int b = 0; b < 64; ++b)
        QCOMPARE(to.block(b).left(10), original.mid(b * 16, 10));

    // Refused without a question; source stays
    FakeClassic locked(64);
    makeBambuTag(locked, false);
    locked.memory.replace(16, 16, QByteArray(16, 'x'));
    writeButton->click();
    QVERIFY(answerFake(locked).isEmpty());
    QCOMPARE(locked.writes, 0);
    QVERIFY2(out->toPlainText().contains(u"Clone: nothing written. Sector 0"_s),
             qPrintable(out->toPlainText()));
    QCOMPARE(logLinks().size(), 1);
    QVERIFY(source->text().startsWith(u"Source: "_s));
    // A source that cannot be read replaces it
    readButton->click();
    FakeClassic foreign(64);
    foreign.setTrailer(3, QByteArray::fromHex("112233445566"), QByteArray::fromHex("FF0780"), 0x69,
                       mfc::transportKey());
    QVERIFY(answerFake(foreign).isEmpty());
    QVERIFY(out->toPlainText().contains(u"cannot be cloned: Sector 3: no known key fits."_s));
    QVERIFY(source->text().startsWith(u"Only between tags of the same kind"_s));
}

void TestMainWindow::nfcVBox()
{
    auto *box = child<QWidget>(u"nfcVBox"_s);
    auto *out = child<QPlainTextEdit>(u"toolsOutput"_s);
    QVERIFY(box->isHidden());
    connectLoopback();
    feedReader(); // RC522
    QVERIFY(box->isHidden());
    auto tag = fake::slix2();
    tag->locked = {1};
    FakeReaderV reader({tag});
    QJsonObject ready = QJsonDocument::fromJson(FakeReaderV::identity()).object();
    ready.insert(u"status"_s, u"ready"_s);
    m_device->feed(QJsonDocument(ready).toJson(QJsonDocument::Compact) + '\n');
    QVERIFY(!box->isHidden());
    const auto answer = [&] {
        answerAllLines([&](const QJsonObject &cmd) { return reader.handle(cmd); });
    };
    answer(); // subscribe

    child<QPushButton>(u"nfcVReadButton"_s)->click();
    QVERIFY(!child<QPushButton>(u"nfcVWriteButton"_s)->isEnabled());
    answer();
    // The fake has no NXP signature
    QVERIFY(out->toPlainText().contains(u"ICODE SLIX2 clone, UID E0040108662F6FBC"_s));
    QVERIFY(out->toPlainText().contains(u"\n    1: 00 00 00 00 (locked)"_s));
    QCOMPARE(tag->writes, 0);

    // Reset: locked, then with a question
    auto *reset = child<QPushButton>(u"resetTagButton"_s);
    reset->click();
    answer();
    QVERIFY(logText().contains(u"The tag is locked for good."_s));
    tag->locked.clear();
    tag->blocks[4] = {1, 2, 3, 4};
    out->clear();
    reset->click();
    QCOMPARE(dialogDuring(answer, u"Reset"_s), u"Erases all data on the tag.\n\nThe UID stays."_s);
    answer();
    QVERIFY(out->toPlainText().endsWith(u"Tag reset."_s));
    QCOMPARE(tag->blocks[4], fake::Bytes(4, 0));
    tag->locked = {1};
    tag->writes = 0;

    auto *block = child<QSpinBox>(u"nfcVBlock"_s);
    auto *hex = child<QLineEdit>(u"nfcVHex"_s);
    auto *write = child<QPushButton>(u"nfcVWriteButton"_s);
    for (const char *bad : {"", "CAFE000"}) {
        out->clear();
        hex->setText(QString::fromLatin1(bad));
        QVERIFY(!write->isEnabled());
        write->click();
        QVERIFY(out->toPlainText().isEmpty());
        QVERIFY(sent().isEmpty());
    }
    QTest::keyClicks(hex, u"xyz"_s); // only hex and separators
    QCOMPARE(hex->text(), u"CAFE000"_s);
    // No, then yes
    block->setValue(5);
    hex->setText(u"CA FE 00 01"_s);
    answerDialogs({u"Cancel"_s});
    write->click();
    answer();
    QCOMPARE(tag->writes, 0);
    QVERIFY(out->toPlainText().contains(u"Cancelled; nothing written."_s));
    answerDialogs({u"Write"_s});
    write->click();
    answer();
    QCOMPARE(tag->writes, 1);
    QVERIFY(tag->blocks[5] == (fake::Bytes{0xCA, 0xFE, 0x00, 0x01}));
    const QString done = u"Block 5 of tag E0040108662F6FBC written and read back: CA FE 00 01."_s;
    QVERIFY(out->toPlainText().contains(done));
    QVERIFY(logText().contains(done));
    // Once more with the same widgets
    block->setValue(6);
    answerDialogs({u"Write"_s});
    write->click();
    answer();
    QVERIFY(tag->blocks[6] == tag->blocks[5]);
    // Refused without a question
    block->setValue(1);
    write->click();
    answer();
    QCOMPARE(tag->writes, 2);
    QVERIFY(out->toPlainText().contains(u"Block 1 is locked."_s));
    QVERIFY(write->isEnabled());
    // Refused by the tag: link to the analysis
    tag->writeProtected = {8};
    block->setValue(8);
    answerDialogs({u"Write"_s});
    write->click();
    answer();
    QVERIFY(out->toPlainText().contains(u"The tag refused to write block 8"_s));
    QCOMPARE(logLinks().last(), u"omnispool:analyse"_s);

    m_window->connection()->close();
    QVERIFY(box->isHidden());
}

// Other tabs: a reason, no write
void TestMainWindow::nfcVOtherTabs()
{
    auto tag = fake::slix2();
    FakeReaderV reader({tag});
    connectLoopback();
    QJsonObject ready = QJsonDocument::fromJson(FakeReaderV::identity()).object();
    ready.insert(u"status"_s, u"ready"_s);
    m_device->feed(QJsonDocument(ready).toJson(QJsonDocument::Compact) + '\n');
    const auto click = [&](const QString &button) {
        child<QPlainTextEdit>(u"log"_s)->clear();
        child<QPushButton>(button)->click();
        answerAllLines([&](const QJsonObject &cmd) { return reader.handle(cmd); });
        return logText();
    };
    answerAllLines([&](const QJsonObject &cmd) { return reader.handle(cmd); }); // subscribe
    fillOpenSpoolForm();
    const QString needs = u"OpenSpool needs an NTAG21x or a MIFARE Classic 1K/4K tag."_s;
    QVERIFY2(click(u"openSpoolRead"_s).contains(needs), qPrintable(logText()));
    QVERIFY2(click(u"openSpoolWrite"_s).contains(needs), qPrintable(logText()));
    QVERIFY2(click(u"bambuRead"_s).contains(u"This is no Bambu Lab tag or clone."_s), qPrintable(logText()));
    QVERIFY(!logText().contains(u"Not a MIFARE"_s));
    child<QLineEdit>(u"spoolmanUrl"_s)->setText(u"http://127.0.0.1:9"_s);
    QVERIFY2(click(u"spoolmanFind"_s).contains(u"Tag UID read: E0040108662F6FBC"_s), qPrintable(logText()));
    auto *out = child<QPlainTextEdit>(u"toolsOutput"_s);
    click(u"analyseButton"_s);
    QVERIFY2(out->toPlainText().contains(u"UID E0040108662F6FBC"_s), qPrintable(out->toPlainText()));
    QVERIFY2(out->toPlainText().contains(u"empty"_s), qPrintable(out->toPlainText()));
    QCOMPARE(tag->writes + tag->others, 0);
}

// Told at once, nothing is sent
void TestMainWindow::openPrintTagNeedsNfcV()
{
    connectLoopback();
    feedReader();
    child<QPushButton>(u"optRead"_s)->click();
    QVERIFY(logText().contains(u"The reader chip MFRC522 has no NFC-V support"_s));
    QVERIFY(m_device->takeWritten().isEmpty());
    QVERIFY(!m_window->connection()->isBusy());
}

// Write, read back, other fields, invalid values
void TestMainWindow::openPrintTagTab()
{
    auto *tab = m_window->findChild<OpenPrintTagTab *>();
    QVERIFY(tab);
    auto *brand = tab->findChild<QComboBox *>(u"optBrand"_s);
    auto *name = tab->findChild<QComboBox *>(u"optName"_s);
    auto *type = tab->findChild<QComboBox *>(u"optType"_s);
    auto *color = tab->findChild<QLineEdit *>(u"optColor"_s);
    auto *used = tab->findChild<QLineEdit *>(u"optUsed"_s);
    auto *diameter = tab->findChild<QLineEdit *>(u"opt_filament_diameter"_s);
    auto *weight = tab->findChild<QLineEdit *>(u"opt_nominal_netto_full_weight"_s);
    auto *minTemp = tab->findChild<QLineEdit *>(u"opt_min_print_temperature"_s);
    auto *tags = tab->findChild<QListWidget *>(u"optTags"_s);
    auto *other = tab->findChild<QTableWidget *>(u"optOther"_s);
    auto *write = tab->findChild<QPushButton *>(u"optWrite"_s);
    auto *read = tab->findChild<QPushButton *>(u"optRead"_s);
    auto *status = tab->findChild<QLabel *>(u"optStatus"_s);
    QVERIFY(brand && name && type && color && used && diameter && weight && minTemp && tags && other);
    QVERIFY(!write->isEnabled());

    auto tag = fake::slix2();
    FakeReaderV reader({tag});
    connectLoopback();
    QJsonObject ready = QJsonDocument::fromJson(FakeReaderV::identity()).object();
    ready.insert(u"status"_s, u"ready"_s);
    m_device->feed(QJsonDocument(ready).toJson(QJsonDocument::Compact) + '\n');
    const auto answer = [&] { answerAllLines([&](const QJsonObject &cmd) { return reader.handle(cmd); }); };
    answer();
    QVERIFY(write->isEnabled());

    brand->setEditText(u"Acme"_s);
    name->setEditText(u"PLA Red"_s);
    color->setText(u"ff0000"_s);
    type->setCurrentIndex(type->findData(u"PLA"_s));
    tags->item(0)->setCheckState(Qt::Checked); // filtration_recommended
    minTemp->setText(u"205"_s);
    diameter->setText(u"1,75"_s); // comma is fine
    weight->setText(u"1000"_s);
    used->setText(u"120"_s);
    QVERIFY2(status->text().isEmpty(), qPrintable(status->text())); // fits
    // What is left: the measured weight counts first
    auto *remaining = tab->findChild<QLabel *>(u"optRemaining"_s);
    auto *actual = tab->findChild<QLineEdit *>(u"opt_actual_netto_full_weight"_s);
    QVERIFY(remaining && actual);
    QCOMPARE(remaining->text(), u"remaining 880 g"_s);
    actual->setText(u"987"_s);
    QCOMPARE(remaining->text(), u"remaining 867 g"_s);
    actual->setText(u"0"_s); // an error: no hint beside it
    QVERIFY2(!status->text().isEmpty(), "0 g is no weight");
    QVERIFY(remaining->text().isEmpty());
    actual->clear();
    QCOMPARE(remaining->text(), u"remaining 880 g"_s);
    weight->setText(u"0"_s);
    QVERIFY(remaining->text().isEmpty());
    weight->clear();
    QVERIFY(remaining->text().isEmpty());
    weight->setText(u"1000"_s);
    QCOMPARE(remaining->text(), u"remaining 880 g"_s);
    QVERIFY2(status->text().isEmpty(), qPrintable(status->text()));
    write->click();
    answer();
    QVERIFY2(logText().contains(u"OpenPrintTag data written"_s), qPrintable(logText()));
    QByteArray memory;
    for (int i = 0; i < 79; i++)
        memory += QByteArray(reinterpret_cast<const char *>(tag->blocks[size_t(i)].data()), 4);
    const opt::Record record = opt::parseTag(memory);
    QVERIFY(record.found);
    QJsonObject unknown;
    QCOMPARE(opt::toJson(opt::Spec::shipped(), opt::Region::Main, record.main.section, &unknown),
             (QJsonObject{{u"brand_name"_s, u"Acme"_s}, {u"material_name"_s, u"PLA Red"_s},
                          {u"primary_color"_s, u"#ff0000"_s}, {u"material_class"_s, u"FFF"_s},
                          {u"material_type"_s, u"PLA"_s},
                          {u"tags"_s, QJsonArray{u"filtration_recommended"_s}},
                          {u"min_print_temperature"_s, 205}, {u"filament_diameter"_s, 1.75},
                          {u"nominal_netto_full_weight"_s, 1000}}));
    QCOMPARE(opt::toJson(opt::Spec::shipped(), opt::Region::Aux, record.aux.section, &unknown),
             (QJsonObject{{u"consumed_weight"_s, 120}}));

    // Another field through the table, then read back
    auto *field = tab->findChild<QComboBox *>(u"optOtherField"_s);
    for (int i = 0; i < field->count(); ++i) // names, not keys
        QVERIFY2(!field->itemText(i).contains(u'_') && !field->itemText(i).startsWith(u"aux."_s),
                 qPrintable(field->itemText(i)));
    QVERIFY(field->findData(u"aux.workgroup"_s) >= 0 && field->findData(u"aux.consumed_weight"_s) < 0);
    field->setCurrentIndex(field->findData(u"country_of_origin"_s));
    tab->findChild<QPushButton *>(u"optOtherAdd"_s)->click();
    QCOMPARE(other->item(0, 0)->text(), u"Country of origin"_s);
    other->item(0, 1)->setText(u"CZ"_s);
    // Added again: the value stays
    tab->findChild<QPushButton *>(u"optOtherAdd"_s)->click();
    QCOMPARE(other->rowCount(), 1);
    QCOMPARE(other->item(0, 1)->text(), u"CZ"_s);
    write->click();
    answer();
    tab->setFields({}, {});
    QCOMPARE(brand->currentText(), QString());
    read->click();
    answer();
    QCOMPARE(brand->currentText(), u"Acme"_s);
    QCOMPARE(type->currentData().toString(), u"PLA"_s);
    QCOMPARE(used->text(), u"120"_s);
    QCOMPARE(tags->item(0)->checkState(), Qt::Checked);
    QCOMPARE(other->rowCount(), 1);
    QCOMPARE(other->item(0, 1)->text(), u"CZ"_s);
    QVERIFY(tab->findChildren<QLabel *>().size() > 0);
    // Removed from the table: removed from the tag
    other->selectRow(0);
    tab->findChild<QPushButton *>(u"optOtherRemove"_s)->click();
    QCOMPARE(tab->request().main.value(u"country_of_origin"_s), QJsonValue(QJsonValue::Null));
    write->click();
    answer();
    QVERIFY(!opt::find(opt::parseTag([&] {
                QByteArray m;
                for (int i = 0; i < 79; i++)
                    m += QByteArray(reinterpret_cast<const char *>(tag->blocks[size_t(i)].data()), 4);
                return m;
            }()).main.section, 55));

    // Invalid values: a reason, no write
    const int writes = tag->writes;
    for (const auto &[edit, text, reason] :
         {std::tuple{diameter, u"1750"_s, u"Diameter: 1750 is outside"_s},
          std::tuple{minTemp, u"hot"_s, u"Nozzle temperature (min) expects a whole number"_s},
          std::tuple{color, u"red"_s, u"Color code: 6 or 8 hex digits"_s},
          std::tuple{tab->findChild<QLineEdit *>(u"opt_manufactured_date"_s), u"yesterday"_s,
                     u"Manufactured: not a date"_s}}) {
        const QString before = edit->text();
        edit->setText(text);
        QVERIFY2(status->text().contains(reason), qPrintable(status->text()));
        child<QPlainTextEdit>(u"log"_s)->clear();
        write->click();
        answer();
        QVERIFY2(logText().contains(reason), qPrintable(logText()));
        edit->setText(before);
    }
    QCOMPARE(tag->writes, writes);
    m_window->connection()->close();
}

// New spool, password, kept invalid fields
void TestMainWindow::openPrintTagTabModes()
{
    auto *tab = m_window->findChild<OpenPrintTagTab *>();
    auto *write = tab->findChild<QPushButton *>(u"optWrite"_s);
    auto *read = tab->findChild<QPushButton *>(u"optRead"_s);
    auto tag = fake::slix2();
    FakeReaderV reader({tag});
    connectLoopback();
    QJsonObject ready = QJsonDocument::fromJson(FakeReaderV::identity()).object();
    ready.insert(u"status"_s, u"ready"_s);
    m_device->feed(QJsonDocument(ready).toJson(QJsonDocument::Compact) + '\n');
    const auto answer = [&] { answerAllLines([&](const QJsonObject &cmd) { return reader.handle(cmd); }); };
    answer();
    const auto record = [&] {
        QByteArray m;
        for (int i = 0; i < 79; i++)
            m += QByteArray(reinterpret_cast<const char *>(tag->blocks[size_t(i)].data()), 4);
        return opt::parseTag(m);
    };
    const auto mainOnTag = [&] {
        QJsonObject unknown;
        return opt::toJson(opt::Spec::shipped(), opt::Region::Main, record().main.section, &unknown);
    };
    const QString id = u"473bb8cd-e129-45b8-9fcf-da1c3add9c47"_s;
    tab->setFields({{u"material_class"_s, u"FFF"_s}, {u"brand_name"_s, u"Acme"_s}, {u"instance_uuid"_s, id}},
                   {{u"consumed_weight"_s, 50}});
    write->click();
    answer();
    QCOMPARE(mainOnTag().value(u"instance_uuid"_s).toString(), id);
    // New spool: new ID, nothing used
    read->click();
    answer();
    tab->findChild<QRadioButton *>(u"optNewSpool"_s)->setChecked(true);
    const opt::Request fresh = tab->request();
    QVERIFY(fresh.clear);
    QVERIFY(!fresh.main.contains(u"instance_uuid"_s));
    QVERIFY(!fresh.aux.contains(u"consumed_weight"_s));
    answerDialogs({u"Cancel"_s});
    write->click();
    answer();
    QCOMPARE(mainOnTag().value(u"instance_uuid"_s).toString(), id);
    answerDialogs({u"Replace"_s});
    write->click();
    answer();
    const QString newId = mainOnTag().value(u"instance_uuid"_s).toString();
    QVERIFY(!QUuid::fromString(newId).isNull() && newId != id);
    QVERIFY(record().aux.section.entries.isEmpty());
    tab->findChild<QRadioButton *>(u"optChange"_s)->setChecked(true);

    // Password, then removed with the button
    auto *box = tab->findChild<NtagProtectionBox *>();
    box->addSessionPassword({u"Temp"_s, QByteArray::fromHex("11223344"), QByteArray::fromHex("AABB")});
    box->setMode(TagProtection::Password);
    QCOMPARE(tab->request().protection, TagProtection::Password);
    write->click();
    answer();
    QCOMPARE(tag->conditions, 0x02);
    QVERIFY(logText().contains(u"Tag protected with password \"Temp\""_s));
    tag->powerOff(); // a new session
    tag->powerOn();
    tab->findChild<QPushButton *>(u"opt_removeProtection"_s)->click();
    answer();
    QCOMPARE(tag->conditions, 0);
    QVERIFY2(logText().contains(u"Password protection removed from the tag."_s), qPrintable(logText()));
    box->setMode(TagProtection::Lock);
    QCOMPARE(tab->request().protection, TagProtection::Lock);
    box->setMode(TagProtection::None);
    QCOMPARE(tab->request().protection, TagProtection::None);

    // A known field with an invalid value stays
    QString error;
    QByteArray image = opt::initialize(opt::Layout{312, 4, 32, true, {}}, &error);
    QVERIFY(opt::writeArea(&image, opt::parseTag(image), opt::Region::Main, QByteArray::fromHex("bf0800"
                                                                                                "0b05ff"),
                           &error));
    for (int i = 0; i < image.size(); i++)
        tag->blocks[size_t(i / 4)][size_t(i % 4)] = uint8_t(image.at(i));
    read->click();
    answer();
    QCOMPARE(tab->request().keepInvalid, QStringList{u"main.brand_name"_s});
    QCOMPARE(tab->request().readUid, u"E0040108662F6FBC"_s);
    tab->findChild<QLineEdit *>(u"opt_min_print_temperature"_s)->setText(u"200"_s);
    write->click();
    answer();
    QCOMPARE(opt::find(record().main.section, 11)->value, QByteArray::fromHex("05"));
    QCOMPARE(mainOnTag().value(u"min_print_temperature"_s), QJsonValue(200));
    // Second copy of a valid field: removed
    image = opt::initialize(opt::Layout{312, 4, 32, true, {}}, &error);
    QVERIFY(opt::writeArea(&image, opt::parseTag(image), opt::Region::Main,
                           QByteArray::fromHex("bf08000b61410b05ff"), &error));
    for (int i = 0; i < image.size(); i++)
        tag->blocks[size_t(i / 4)][size_t(i % 4)] = uint8_t(image.at(i));
    read->click();
    answer();
    QCOMPARE(tab->findChild<QComboBox *>(u"optBrand"_s)->currentText(), u"A"_s);
    QVERIFY(tab->request().keepInvalid.isEmpty());
    tab->findChild<QComboBox *>(u"optBrand"_s)->setEditText(QString());
    write->click();
    answer();
    QVERIFY(!opt::find(record().main.section, 11));

    // Corrected before writing: the tag gets it
    auto *name = tab->findChild<QComboBox *>(u"optName"_s);
    auto *hex = tab->findChild<QLineEdit *>(u"optColor"_s);
    tab->setFields({{u"material_class"_s, u"FFF"_s}, {u"brand_name"_s, u"Acme"_s}}, {});
    tab->findChild<QComboBox *>(u"optDbMaterial"_s)->setCurrentText(u"PLA+"_s);
    name->setEditText(u"Basic White"_s);
    hex->setText(u"112233"_s);
    QCOMPARE(dialogsDuring([write] { write->click(); }, {u"Use color code FFFFFF"_s}).size(), 1);
    answer();
    QCOMPARE(mainOnTag().value(u"material_name"_s).toString(), u"Basic White"_s);
    QCOMPARE(mainOnTag().value(u"primary_color"_s).toString(), u"#ffffff"_s);
    hex->setText(u"112233"_s);
    QCOMPARE(namesDuring([write] { write->click(); }, {u"Night"_s}).size(), 1);
    answer();
    QCOMPARE(mainOnTag().value(u"material_name"_s).toString(), u"Night"_s);
    QCOMPARE(mainOnTag().value(u"primary_color"_s).toString(), u"#112233"_s);
    m_window->connection()->close();
}

// SpoolmanDB values fill the form
void TestMainWindow::openPrintTagFromDatabase()
{
    auto *tab = m_window->findChild<OpenPrintTagTab *>();
    auto *brand = tab->findChild<QComboBox *>(u"optBrand"_s);
    auto *material = tab->findChild<QComboBox *>(u"optDbMaterial"_s);
    auto *name = tab->findChild<QComboBox *>(u"optName"_s);
    auto *type = tab->findChild<QComboBox *>(u"optType"_s);
    const auto text = [tab](const char *field) {
        return tab->findChild<QLineEdit *>(u"opt_"_s + QLatin1StringView(field))->text();
    };
    brand->setCurrentText(u"Acme"_s);
    material->setCurrentText(u"PLA+"_s);
    QCOMPARE(type->currentData().toString(), u"PLA"_s);
    pick(name, u"Basic Black"_s);
    QCOMPARE(text("min_print_temperature"), u"200"_s);
    QCOMPARE(text("max_print_temperature"), u"220"_s);
    QCOMPARE(text("min_bed_temperature"), u"55"_s);
    QCOMPARE(text("max_bed_temperature"), u"65"_s);
    QCOMPARE(text("density"), u"1.24"_s);
    QCOMPARE(text("filament_diameter"), u"1.75"_s);
    QCOMPARE(text("nominal_netto_full_weight"), u"1000"_s);
    QCOMPARE(text("empty_container_weight"), u"230"_s);
    QCOMPARE(tab->findChild<QLineEdit *>(u"optColor"_s)->text(), u"000000"_s);
    // Another pick: old values go, own edits stay
    tab->findChild<QLineEdit *>(u"opt_density"_s)->setText(u"1.25"_s);
    QVERIFY(dialogDuring([&] { pick(name, u"Basic White"_s); }, {}).isEmpty());
    QCOMPARE(tab->findChild<QLineEdit *>(u"optColor"_s)->text(), u"FFFFFF"_s);
    QCOMPARE(text("min_print_temperature"), u"210"_s);
    QCOMPARE(text("max_print_temperature"), u"210"_s);
    QCOMPARE(text("density"), u"1.25"_s);
    for (const char *field : {"min_bed_temperature", "max_bed_temperature", "filament_diameter",
                              "nominal_netto_full_weight", "empty_container_weight"})
        QVERIFY2(text(field).isEmpty(), field);
    // The empty spool follows the net weight
    auto *weight = tab->findChild<QLineEdit *>(u"opt_nominal_netto_full_weight"_s);
    auto *spool = tab->findChild<QLineEdit *>(u"opt_empty_container_weight"_s);
    const auto spoolFor = [&](const QString &grams) {
        weight->setText(grams);
        return spool->text();
    };
    QCOMPARE(spoolFor(u"1000"_s), u"219.2"_s);
    QCOMPARE(spoolFor(u"250"_s), u"90"_s);
    for (const QString &other : {u"750"_s, QString(), u"0"_s, u"abc"_s, u"1000.5"_s})
        QCOMPARE(spoolFor(other), QString());
    QCOMPARE(spoolFor(u"1000"_s), u"219.2"_s);
    spool->setText(u"200"_s);
    QCOMPARE(spoolFor(u"250"_s), u"200"_s); // own value stays
    spool->clear();
    weight->clear();
    name->setEditText(u"Other"_s);
    name->setEditText(u"Basic White"_s);
    QCOMPARE(spoolFor(u"1000"_s), u"219.2"_s);
    spool->clear(); // on purpose
    QCOMPARE(spoolFor(u"250"_s), QString());
    // Another material: values of the product go
    weight->clear();
    name->setEditText(u"Basic Black"_s);
    QCOMPARE(spool->text(), u"230"_s);
    tab->findChild<QLineEdit *>(u"opt_density"_s)->setText(u"1.25"_s);
    material->setCurrentText(u"PETG"_s);
    for (const char *field : {"max_print_temperature", "filament_diameter", "nominal_netto_full_weight",
                              "empty_container_weight"})
        QVERIFY2(text(field).isEmpty(), field);
    QCOMPARE(text("density"), u"1.25"_s);
    QCOMPARE(type->currentData().toString(), u"PETG"_s);
    material->setCurrentText(u"petg"_s);
    QCOMPARE(type->currentData().toString(), u"PETG"_s);
    // No match: not the previous material's type
    material->setCurrentText(u"PC+ABS"_s);
    QCOMPARE(type->currentData().toJsonValue(), QJsonValue(QJsonValue::Null));
    // Another brand: the type goes with its material
    const QJsonValue unset(QJsonValue::Null);
    material->setCurrentText(u"PETG"_s);
    brand->setCurrentText(u"Other"_s);
    QVERIFY(material->currentText().isEmpty());
    QCOMPARE(type->currentData().toJsonValue(), unset);
    // Chosen by hand: it stays
    type->setCurrentIndex(type->findData(u"PLA"_s));
    brand->setCurrentText(u"Acme"_s);
    QCOMPARE(type->currentData().toString(), u"PLA"_s);
    material->setCurrentText(u"PETG"_s);
    type->setCurrentIndex(type->findData(u"PLA"_s));
    brand->setCurrentText(u"Other"_s);
    QCOMPARE(type->currentData().toString(), u"PLA"_s);
    brand->setCurrentText(u"Acme"_s);
    // Data of a tag: nothing is added
    tab->setFields({{u"brand_name"_s, u"Acme"_s}, {u"material_name"_s, u"Basic White"_s},
                    {u"nominal_netto_full_weight"_s, 1000}}, {});
    QCOMPARE(spool->text(), QString());
    QCOMPARE(spoolFor(u"250"_s), QString());
    tab->setFields({{u"nominal_netto_full_weight"_s, 1000}, {u"empty_container_weight"_s, 230}}, {});
    QCOMPARE(spoolFor(u"250"_s), u"230"_s);
    // Brand in another case, blank after the name
    brand->setCurrentText(u"ACME"_s);
    QCOMPARE(material->count(), 3);
    material->setCurrentText(u"PLA+"_s);
    name->setEditText(u"Basic Black "_s);
    QCOMPARE(text("min_print_temperature"), u"200"_s);
}

// SpoolmanDB does not tell where alpha digits stand
void TestMainWindow::colorCodeWithTransparency()
{
    const QString told = u"Enter the color code for Clear yourself"_s;
    auto *tab = m_window->findChild<OpenPrintTagTab *>();
    auto *optName = tab->findChild<QComboBox *>(u"optName"_s);
    auto *optColor = tab->findChild<QLineEdit *>(u"optColor"_s);
    tab->findChild<QComboBox *>(u"optBrand"_s)->setCurrentText(u"Acme"_s);
    tab->findChild<QComboBox *>(u"optDbMaterial"_s)->setCurrentText(u"PEEK"_s);
    pick(optName, u"Hot"_s);
    QCOMPARE(optColor->text(), u"AA5500"_s);
    QVERIFY(dialogDuring([&] { pick(optName, u"Clear"_s); }, {}).isEmpty());
    QCOMPARE(optColor->text(), QString()); // not the code of Hot
    QVERIFY2(logText().contains(told), qPrintable(logText()));

    auto *color = child<QComboBox>(u"colorCombo"_s);
    auto *hex = child<QLineEdit>(u"colorHex"_s);
    child<QComboBox>(u"brandCombo"_s)->setEditText(u"Acme"_s);
    pick(child<QComboBox>(u"materialCombo"_s), u"PEEK"_s);
    pick(color, u"Clear"_s);
    QCOMPARE(hex->text(), QString());
    QVERIFY(!color->itemData(color->currentIndex(), Qt::DecorationRole).isValid());
    QCOMPARE(logText().count(told), 2);
    // Own code: no question, stays
    hex->setText(u"FEFEFE"_s);
    QVERIFY(namesDuring([&] { emit hex->editingFinished(); }, {u"X"_s}).isEmpty());
    QCOMPARE(hex->text(), u"FEFEFE"_s);
    QVERIFY(!dialogDuring([&] { pick(color, u"Hot"_s); }, u"Keep both"_s).isEmpty());
    QVERIFY(dialogDuring([&] { pick(color, u"Clear"_s); }, {}).isEmpty());
    QCOMPARE(hex->text(), u"FEFEFE"_s);
    // Typed, although filled in before: stays
    hex->clear();
    pick(color, u"Hot"_s);
    QCOMPARE(hex->text(), u"AA5500"_s);
    hex->clear();
    QTest::keyClicks(hex, u"AA5500"_s);
    pick(color, u"Clear"_s);
    QCOMPARE(hex->text(), u"AA5500"_s);

    // Read from a tag: stays; 8 digits valid
    for (const QString &code : {u"FFFFFF00"_s, u"AA5500"_s}) {
        tab->setFields({{u"brand_name"_s, u"Acme"_s}, {u"material_name"_s, u"Clear"_s},
                        {u"primary_color"_s, QString(u'#' + code.toLower())}}, {});
        // Found by its name; chosen again
        auto *material = tab->findChild<QComboBox *>(u"optDbMaterial"_s);
        QCOMPARE(material->currentText(), u"PEEK"_s);
        material->setCurrentText({});
        material->setCurrentText(u"PEEK"_s);
        const qsizetype before = logText().count(told);
        pick(optName, u"Clear"_s);
        QCOMPARE(optColor->text(), code);
        QCOMPARE(logText().count(told), before + (code == u"AA5500"_s));
    }
    // Cleared by the check before writing: writing stops
    connectReader();
    optColor->clear();
    pick(optName, u"Hot"_s);
    QCOMPARE(optColor->text(), u"AA5500"_s);
    optName->setEditText(u"Clear"_s);
    m_device->takeWritten();
    tab->findChild<QPushButton *>(u"optWrite"_s)->click();
    QCOMPARE(optColor->text(), QString());
    QVERIFY(m_device->takeWritten().isEmpty());
    QVERIFY(logText().endsWith(u"A check changed the form; check it and write again."_s));
}

void TestMainWindow::resetRefusals()
{
    auto *out = child<QPlainTextEdit>(u"toolsOutput"_s);
    auto *button = child<QPushButton>(u"resetTagButton"_s);
    connectLoopback();
    feedReader();

    // Original without key B: no dialog
    FakeClassic original(64);
    makeBambuTag(original, false);
    QTest::mouseClick(button, Qt::LeftButton);
    QVERIFY(answerFake(original).isEmpty());
    QVERIFY(out->toPlainText().contains(u"Reset:    not possible"_s));
    QVERIFY(out->toPlainText().contains(u"Sectors 0–15: the key for changing the protection is not known"_s));
    QVERIFY(logText().contains(u"Reset not possible:"_s));

    // Unknown key in one sector
    FakeClassic foreign(64);
    foreign.setTrailer(3, QByteArray::fromHex("112233445566"), QByteArray::fromHex("FF0780"), 0x69,
                       mfc::transportKey());
    QTest::mouseClick(button, Qt::LeftButton);
    QVERIFY(answerFake(foreign).isEmpty());
    QVERIFY(out->toPlainText().contains(u"Sector 3: no known key fits."_s));
    QCOMPARE(original.writes + foreign.writes, 0);
}

// Stopped before writing: told in the log, too
void TestMainWindow::resetFailuresInLog()
{
    auto *out = child<QPlainTextEdit>(u"toolsOutput"_s);
    connectLoopback();
    feedReader();
    FakeClassic tag(64);
    tag.memory.replace(16, 16, QByteArray(16, 'x'));
    const QByteArray before = tag.memory;
    const auto reset = [&](const QString &answer, bool gone) {
        out->clear();
        child<QPlainTextEdit>(u"log"_s)->clear();
        answerDialogs({answer});
        child<QPushButton>(u"resetTagButton"_s)->click();
        // Taken away once the question is answered
        bool asked = false;
        answerAllLines([&](const QJsonObject &cmd) {
            asked = asked || out->toPlainText().contains(u"Reset:"_s);
            QJsonObject line = asked && gone ? QJsonObject{{u"status"_s, u"error"_s}, {u"code"_s, u"no_tag"_s},
                                                            {u"message"_s, u"No tag detected"_s}}
                                              : tag.handle(cmd);
            line.insert(u"id"_s, cmd.value(u"id"_s));
            return line;
        });
        return out->toPlainText().section(u'\n', -1);
    };
    const QString failed = reset(u"Reset"_s, true);
    QVERIFY(!failed.isEmpty());
    QVERIFY2(logText().contains(failed), qPrintable(failed + u" | "_s + logText()));
    const QString declined = reset(u"Cancel"_s, false);
    QCOMPARE(declined, u"Reset cancelled; the tag was not changed."_s);
    QVERIFY(!logText().contains(declined));
    QCOMPARE(tag.memory, before);
}

void TestMainWindow::bambuErrorsPointToReset()
{
    writeHexDumps();
    connectLoopback();
    feedReader();
    QTest::mouseClick(child<QPushButton>(u"bambuRead"_s), Qt::LeftButton);
    reply(sent(), {{u"status"_s, u"ok"_s}, {u"uid"_s, u"0E8976BB"_s}, {u"type"_s, u"MIFARE_1K"_s}});
    for (int i = 0; i < 2; ++i) {
        QVERIFY(!logText().contains(u"no Bambu Lab tag"_s));
        reply(sent(), {{u"status"_s, u"error"_s}, {u"code"_s, u"auth_failed"_s},
                       {u"message"_s, u"Authentication failed"_s}, {u"block"_s, 0}});
    }
    QCOMPARE(logText().count(u"This is no Bambu Lab tag or clone."_s), 1);
    QVERIFY(!logText().contains(u"Reader error"_s));
    QVERIFY(!child<QLabel>(u"lastLink"_s)->isHidden()); // beside the message
    QVERIFY(logText().contains(u"What is on the tag: Tools → Analyse tag"_s));

    selectBambuVariant();
    const QString hint = u"Tools → Reset tag"_s;
    // Firmware refuses after the check
    FakeClassic card(64);
    card.uid = u"0E8976BB"_s;
    card.block0Writable = true;
    QTest::mouseClick(child<QPushButton>(u"bambuClone"_s), Qt::LeftButton);
    answerNextMessageBox(QMessageBox::Yes);
    answerCheck(card);
    const QJsonObject clone = sent();
    QCOMPARE(clone.value(u"cmd"_s).toString(), u"mfcwrite"_s);
    const QJsonObject refused{{u"status"_s, u"error"_s}, {u"code"_s, u"auth_failed"_s},
                              {u"message"_s, u"Authentication failed"_s}, {u"block"_s, 0}};
    reply(clone, refused);
    QJsonObject again = sent(); // once more
    QCOMPARE(again.value(u"data"_s), clone.value(u"data"_s));
    QCOMPARE(logText().count(hint), 0);
    reply(again, refused);
    QCOMPARE(logText().count(hint), 0); // nothing written
    // A failed write may have changed it
    QTest::mouseClick(child<QPushButton>(u"bambuClone"_s), Qt::LeftButton);
    answerNextMessageBox(QMessageBox::Yes);
    answerCheck(card);
    reply(sent(), {{u"status"_s, u"error"_s}, {u"code"_s, u"write_failed"_s},
                   {u"message"_s, u"Write failed"_s}, {u"block"_s, 0}});
    QCOMPARE(logText().count(hint), 1);

    // Empty and no magic tag: no reset helps
    FakeClassic plain(64);
    plain.uid = u"0E8976BB"_s;
    QTest::mouseClick(child<QPushButton>(u"bambuClone"_s), Qt::LeftButton);
    answerCheck(plain);
    QVERIFY(logText().contains(u"The UID of this tag cannot be changed."_s));
    QCOMPARE(logText().count(hint), 1);
    QVERIFY(m_device->takeWritten().isEmpty());

    // Other tag after the check
    QTest::mouseClick(child<QPushButton>(u"bambuClone"_s), Qt::LeftButton);
    answerNextMessageBox(QMessageBox::Yes);
    answerCheck(card);
    reply(sent(), {{u"status"_s, u"error"_s}, {u"code"_s, u"tag_mismatch"_s},
                   {u"message"_s, u"Another tag is on the reader"_s}, {u"uid"_s, u"11223344"_s}});
    QCOMPARE(logText().count(hint), 1); // nothing written
    QVERIFY(m_device->takeWritten().isEmpty());

    // Tag gone: no hint
    QTest::mouseClick(child<QPushButton>(u"bambuClone"_s), Qt::LeftButton);
    answerNextMessageBox(QMessageBox::Yes);
    answerCheck(card);
    reply(sent(), {{u"status"_s, u"error"_s}, {u"code"_s, u"no_tag"_s},
                   {u"message"_s, u"No tag detected"_s}});
    QCOMPARE(logText().count(hint), 1);

    // Tag gone after block 0: half written, hint
    QTest::mouseClick(child<QPushButton>(u"bambuClone"_s), Qt::LeftButton);
    answerNextMessageBox(QMessageBox::Yes);
    answerCheck(card);
    reply(sent(), {{u"status"_s, u"ok"_s}, {u"bytes"_s, 16}});
    failTwice(sent(), {{u"status"_s, u"error"_s}, {u"code"_s, u"no_tag"_s},
                       {u"message"_s, u"No tag detected"_s}});
    QCOMPARE(logText().count(hint), 2);
    // UID of tag or dump: any tag
    QCOMPARE(logLinks().last(), u"omnispool:reset"_s);

    // Tag gone before the check
    QTest::mouseClick(child<QPushButton>(u"bambuClone"_s), Qt::LeftButton);
    answerCheck([](const QJsonObject &c) {
        return QJsonObject{{u"id"_s, c.value(u"id"_s)}, {u"status"_s, u"error"_s},
                           {u"code"_s, u"no_tag"_s}, {u"message"_s, u"No tag detected"_s}};
    });
    QVERIFY(logText().contains(u"Bambu Lab: nothing written. No tag on the reader."_s));
    QCOMPARE(logText().count(hint), 2);
    QVERIFY(m_device->takeWritten().isEmpty());
}

// Saved password: the tag can be emptied
void TestMainWindow::bambuCloneUsesSavedPassword()
{
    writeHexDumps();
    PasswordStore *store = m_window->passwordStore();
    store->add(NtagPassword::fromHex(u"Shelf"_s, u"11223344AABB"_s), [](bool, const QString &) {});
    QTRY_VERIFY(store->contains(u"Shelf"_s));
    FakeClassic card(64);
    card.block0Writable = true;
    card.setTrailer(1, QByteArray::fromHex("D3F7D3F7D3F7"), QByteArray::fromHex("787788"), 0x40,
                    QByteArray::fromHex("11223344AABB"));
    connectLoopback();
    feedReader();
    selectBambuVariant();
    QTest::mouseClick(child<QPushButton>(u"bambuClone"_s), Qt::LeftButton);
    answerCheck(card);
    QCOMPARE(logLinks(), QStringList{u"omnispool:analyse"_s});
    store->setPasswordForUid(card.uid, u"Shelf"_s);
    QTest::mouseClick(child<QPushButton>(u"bambuClone"_s), Qt::LeftButton);
    answerNextMessageBox(QMessageBox::Yes);
    answerCheck(card);
    QCOMPARE(card.writes, 0);
    answerNextMessageBox(QMessageBox::Ok); // AMS warning
    QVERIFY(answerFake(card).isEmpty());
    QVERIFY(logText().contains(u"Bambu clone written and checked."_s));
    QCOMPARE(card.uid, clonedUid());

    // NTAG that counts wrong passwords: none is sent
    FakeNtag ntag = ntagFake("NTAG216", "E1106D00", 4, QByteArray(888, '\0'));
    ntag.access = 0x01; // AUTHLIM 1
    store->setPasswordForUid(ntag.uid, u"Shelf"_s);
    QTest::mouseClick(child<QPushButton>(u"bambuClone"_s), Qt::LeftButton);
    int passwords = 0;
    answerCheck([&](const QJsonObject &c) {
        passwords += c.contains(u"pwd"_s);
        return ntag.handle(c);
    });
    QCOMPARE(passwords, 0);
    QVERIFY(logText().contains(u"needs a MIFARE Classic 1K tag"_s));
}

void TestMainWindow::bambuVariantShowsColor()
{
    // Translucent entry and one without a readable dump
    m_dumps["PLA/PLA Basic/Clear"] << dumpOf(u"0A000003"_s, bytesOf(blocks("PLA", "PLA Basic", "FFFFFF80", u"0A000003"_s)));
    m_dumps["PLA/PLA Basic/Gray"] << dumpOf(u"0A000004"_s, bytesOf(blocks("PLA", "PLA Basic", "808080FF", u"0A000005"_s)));
    saveDumps(m_shippedDir, m_dumps);
    delete m_window;
    m_window = new MainWindow;
    m_device = new LoopbackDevice(m_window);

    auto *material = child<QComboBox>(u"bambuMaterial"_s);
    material->setCurrentIndex(material->findText(u"PLA"_s));
    auto *board = child<ColorBoard>(u"bambuBoard"_s);
    const auto colorsOf = [board](const QString &name) { return board->tiles().value(board->indexOf(name)).colors; };
    QCOMPARE(board->tiles().size(), 3);
    QCOMPARE(colorsOf(u"Black"_s), QList<QColor>{QColor(0, 0, 0, 255)});
    QCOMPARE(colorsOf(u"Clear"_s), QList<QColor>{QColor(255, 255, 255, 128)});
    QVERIFY(board->indexOf(u"Gray"_s) >= 0 && colorsOf(u"Gray"_s).isEmpty());
}

void TestMainWindow::bambuCardShowsTag()
{
    connectLoopback();
    auto *card = m_window->findChild<BambuTab *>()->findChild<SpoolCard *>();
    showPage(MainWindow::Page::BambuLab);
    // Blocks 5 and 6 with print values
    QJsonArray tag = blocks("PETG", "PETG HF", "12AB34FF");
    tag[5] = u"12AB34FFE80300000000E03F00000000"_s;
    tag[6] = u"3700080001002D00E600BE0000000000"_s;
    QTest::mouseClick(child<QPushButton>(u"bambuRead"_s), Qt::LeftButton);
    answerBambuRead(u"C0FFEE02"_s, tag);
    QCOMPARE(card->text(), u"Bambu Lab\nPETG HF\n#12AB34FF\nNozzle: 190–230 °C\nDrying: 55 °C, 8 h\n"
                           "Weight: 1000 g\nDiameter: 1.75 mm"_s);
    const QImage image = card->grab().toImage();
    int pixels = 0;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x)
            pixels += image.pixelColor(x, y) == QColor(0x12, 0xAB, 0x34) ? 1 : 0;
    }
    QVERIFY2(pixels >= 1000, qPrintable(QString::number(pixels)));

    // Markup in tag text is shown, not interpreted
    QTest::mouseClick(child<QPushButton>(u"bambuRead"_s), Qt::LeftButton);
    answerBambuRead(u"C0FFEE03"_s, blocks("PETG", "A<b>&", "12AB34FF"));
    QVERIFY2(card->text().contains(u"A<b>&"_s), qPrintable(card->text()));
    QCOMPARE(card->findChild<QLabel *>(u"spoolMaterial"_s)->textFormat(), Qt::PlainText);
}

void TestMainWindow::dataPathOverrides()
{
    const QByteArray scans = qgetenv("OMNISPOOL_BAMBU_SCANS_DIR"), own = qgetenv("OMNISPOOL_ORIGINALS_DIR"),
                     shipped = qgetenv("OMNISPOOL_SHIPPED_ORIGINALS_DIR");
    const auto restore = qScopeGuard([&] {
        qputenv("OMNISPOOL_BAMBU_SCANS_DIR", scans);
        qputenv("OMNISPOOL_ORIGINALS_DIR", own);
        qputenv("OMNISPOOL_SHIPPED_ORIGINALS_DIR", shipped);
    });
    // Set: the test locations are used
    QCOMPARE(datafiles::userFolder(), QDir::toNativeSeparators(m_ownDir));
    QCOMPARE(datafiles::path(datafiles::userFolder(), "originals/bambu.data"), QString::fromUtf8(own) + u"/bambu.data"_s);
    QCOMPARE(datafiles::sets(Kind::OpenSpool).value(0).folder, QDir::toNativeSeparators(m_shippedDir));
    QCOMPARE(BambuDumpStore::defaultScanDir(), QDir::toNativeSeparators(m_scanDir));
    FilamentDb db;
    QVERIFY(db.load());
    QCOMPARE(db.manufacturers().first().name, u"Acme"_s);
    // Missing override folder: no working directory fallback
    QTemporaryDir cwd;
    QVERIFY(cwd.isValid());
    QVERIFY(QDir(cwd.path()).mkpath(u"data/originals"_s));
    for (const QString &name : {u"openspool.data"_s, u"openspool.index"_s})
        QVERIFY(QFile::copy(QDir(m_shippedDir).filePath(name), cwd.filePath(u"data/originals/"_s + name)));
    const QString oldCwd = QDir::currentPath();
    QVERIFY(QDir::setCurrent(cwd.path()));
    const auto back = qScopeGuard([oldCwd] { QDir::setCurrent(oldCwd); });
    qputenv("OMNISPOOL_SHIPPED_ORIGINALS_DIR", QDir::toNativeSeparators(m_dataDir.filePath(u"missing"_s)).toUtf8());
    QVERIFY(!FilamentDb().load());
    // Empty value: beside the program, on Windows some
    qputenv("OMNISPOOL_SHIPPED_ORIGINALS_DIR", QByteArray());
    QCOMPARE(FilamentDb().load(), QFile::exists(QCoreApplication::applicationDirPath()
                                                + u"/data/originals/openspool.data"_s));
    // Empty value: user data folder, not the program's
    qputenv("OMNISPOOL_BAMBU_SCANS_DIR", QByteArray());
    const QString userData = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QVERIFY(!userData.isEmpty());
    QCOMPARE(BambuDumpStore::defaultScanDir(), userData + u"/bambu_dumps"_s);
    QVERIFY(!BambuDumpStore::defaultScanDir().startsWith(QCoreApplication::applicationDirPath()));
    qputenv("OMNISPOOL_ORIGINALS_DIR", QByteArray());
    QCOMPARE(datafiles::path(datafiles::userFolder(), "originals/bambu.data"), userData + u"/originals/bambu.data"_s);
}

void TestMainWindow::savedPasswordOfReadTag()
{
    PasswordStore *store = m_window->passwordStore();
    int added = 0;
    for (const QString &name : {u"Box"_s, u"Shelf"_s})
        store->add({name, QByteArray::fromHex("11223344"), QByteArray(2, '\0')}, [&added](bool ok, const QString &) { added += ok; });
    QTRY_COMPARE(added, 2);
    const QString uid = u"04AABBCCDDEEFF"_s;
    store->setPasswordForUid(uid, u"Shelf"_s);
    auto *box = child<NtagProtectionBox>(u"protectionBox"_s);
    const QString told = u"Saved password for this tag: \"Shelf\"."_s;
    connectLoopback();
    const auto read = [&](const std::function<void()> &answer) {
        QVERIFY(box->selectName(u"Box"_s));
        child<QPlainTextEdit>(u"log"_s)->clear();
        child<QPushButton>(u"openSpoolRead"_s)->click();
        answer();
    };
    // Lost after it was identified
    read([&] {
        answerSelect("04AABBCCDDEEFF", "ULTRALIGHT_NTAG", "00", "[]");
        failTwice(sent(), {{u"status"_s, u"error"_s}, {u"code"_s, u"tag_lost"_s}});
    });
    QCOMPARE(box->selectedName(), u"Shelf"_s);
    QVERIFY2(logText().contains(told), qPrintable(logText()));
    // Without a tag, of another tag, name gone
    read([&] { noTag(); });
    QCOMPARE(box->selectedName(), u"Box"_s);
    QVERIFY(!logText().contains(u"Saved password"_s));
    store->setPasswordForUid(uid, u"Gone"_s);
    read([&] {
        answerSelect("04AABBCCDDEEFF", "ULTRALIGHT_NTAG", "00", "[]");
        failTwice(sent(), {{u"status"_s, u"error"_s}, {u"code"_s, u"tag_lost"_s}});
    });
    QCOMPARE(box->selectedName(), u"Box"_s);
    QVERIFY(!logText().contains(u"Saved password"_s));
    // The same in the OpenPrintTag tab
    auto tag = fake::slix2();
    FakeReaderV reader({tag});
    QJsonObject ready = QJsonDocument::fromJson(FakeReaderV::identity()).object();
    ready.insert(u"status"_s, u"ready"_s);
    m_device->feed(QJsonDocument(ready).toJson(QJsonDocument::Compact) + '\n');
    answerAllLines([&](const QJsonObject &cmd) { return reader.handle(cmd); }); // subscribe
    store->setPasswordForUid(u"E0040108662F6FBC"_s, u"Shelf"_s);
    auto *optBox = child<NtagProtectionBox>(u"optProtection"_s);
    QVERIFY(optBox->selectName(u"Box"_s));
    child<QPushButton>(u"optRead"_s)->click();
    answerAllLines([&](const QJsonObject &cmd) { return reader.handle(cmd); });
    QCOMPARE(optBox->selectedName(), u"Shelf"_s);
    QVERIFY(logText().contains(told));
}

void TestMainWindow::filamentDbRefreshKeepsForm()
{
    auto *brand = child<QComboBox>(u"brandCombo"_s);
    auto *material = child<QComboBox>(u"materialCombo"_s);
    auto *color = child<QComboBox>(u"colorCombo"_s);
    auto *db = m_window->findChild<Databases *>()->openSpool();
    // From the lists, then own names
    for (const QStringList &form : {QStringList{u"Acme"_s, u"PLA+"_s, u"Basic Black"_s},
                                    QStringList{u"Own"_s, u"Mix"_s, u"Mud"_s}}) {
        brand->setEditText(form.at(0));
        material->setEditText(form.at(1));
        color->setEditText(form.at(2));
        const OpenSpoolData before = m_window->findChild<OpenSpoolTab *>()->data();
        QVERIFY(db->load());
        const OpenSpoolData after = m_window->findChild<OpenSpoolTab *>()->data();
        QCOMPARE(after.brand, form.at(0));
        QCOMPARE(after.material, form.at(1));
        QCOMPARE(after.colorName, form.at(2));
        QCOMPARE(after.minTemp, before.minTemp);
        QCOMPARE(after.weight, before.weight);
        // The lists of the brand are there
        const bool known = form.at(0) == u"Acme"_s;
        QCOMPARE(material->findText(u"PETG"_s) >= 0, known);
        QCOMPARE(color->findText(u"Basic White"_s) >= 0, known);
    }
}

// Lists of a typed brand follow new data
void TestMainWindow::openPrintTagRefreshKeepsForm()
{
    auto *brand = child<QComboBox>(u"optBrand"_s);
    auto *material = child<QComboBox>(u"optDbMaterial"_s);
    auto *name = child<QComboBox>(u"optName"_s);
    auto *db = m_window->findChild<Databases *>()->openPrintTag();
    for (const QStringList &form : {QStringList{u"Acme"_s, u"PLA+"_s, u"Basic Black"_s},
                                    QStringList{u"Own"_s, u"Mix"_s, u"Mud"_s}}) {
        brand->setEditText(form.at(0));
        material->setEditText(form.at(1));
        name->setEditText(form.at(2));
        material->blockSignals(true);
        material->clear(); // as typed before the data came
        material->setEditText(form.at(1));
        material->blockSignals(false);
        QVERIFY(db->load());
        QCOMPARE(brand->currentText(), form.at(0));
        QCOMPARE(material->currentText(), form.at(1));
        QCOMPARE(name->currentText(), form.at(2));
        const bool known = form.at(0) == u"Acme"_s;
        QCOMPARE(material->findText(u"PETG"_s) >= 0, known);
        QCOMPARE(name->findText(u"Basic White"_s) >= 0, known);
    }
}

// Temperatures of the previous type or product go
void TestMainWindow::openSpoolTemperatures()
{
    auto *tab = m_window->findChild<OpenSpoolTab *>();
    auto *brand = child<QComboBox>(u"brandCombo"_s);
    auto *material = child<QComboBox>(u"materialCombo"_s);
    auto *type = child<QComboBox>(u"typeCombo"_s);
    auto *color = child<QComboBox>(u"colorCombo"_s);
    auto *low = child<QSpinBox>(u"minTemp"_s);
    auto *high = child<QSpinBox>(u"maxTemp"_s);
    const auto range = [&] { return std::make_pair(low->value(), high->value()); };
    using Range = std::pair<int, int>;
    brand->setEditText(u"Own"_s);
    child<QLineEdit>(u"colorHex"_s)->setText(u"112233"_s);
    for (const QString &none : {u"PET-CF"_s, u"PPA-CF"_s, u"PPA-GF"_s, u"PE"_s, u"PE-CF"_s, u"EVA"_s, u"PHA"_s,
                                u"BVOH"_s, u"abc"_s}) {
        type->setEditText(u"PLA"_s);
        QCOMPARE(range(), Range(190, 240));
        type->setEditText(none);
        QCOMPARE(range(), Range(0, 0));
        QVERIFY(child<QLabel>(u"payloadSize"_s)->text().contains(u"Enter both nozzle temperatures"_s));
    }
    type->setEditText(u"PA6-CF"_s);
    QCOMPARE(range(), Range(260, 300));
    // Typed, read values survive a free color name
    type->setEditText(u"PET-CF"_s);
    low->setValue(270);
    high->setValue(300);
    color->setEditText(u"Sky"_s);
    QCOMPARE(range(), Range(270, 300));
    type->setEditText(u"PHA"_s);
    QCOMPARE(range(), Range(0, 0));
    OpenSpoolData read;
    read.type = u"PET-CF"_s;
    read.brand = u"Own"_s;
    read.colorHex = u"112233"_s;
    read.minTemp = 280;
    read.maxTemp = 300;
    tab->setData(read);
    color->setEditText(u"Night"_s);
    QCOMPARE(range(), Range(280, 300));
    type->setEditText(u"EVA"_s);
    QCOMPARE(range(), Range(0, 0));
    // Of the listed color, also before the type
    tab->setData({});
    brand->setCurrentIndex(brand->findText(u"Acme"_s));
    pick(material, u"PLA+"_s);
    pick(color, u"Basic White"_s);
    QCOMPARE(range(), Range(210, 210));
    type->setEditText(u"EVA"_s);
    QCOMPARE(range(), Range(210, 210));
    type->setEditText(u"PLA"_s);
    // Another material: the color goes, its temperature too
    dialogDuring([type] { pick(type, u"PETG"_s); }, u"Use material PETG"_s);
    QVERIFY(color->currentText().isEmpty());
    QCOMPARE(range(), Range(220, 260));
    // Not written without
    connectReader();
    brand->setEditText(u"Own"_s);
    type->setEditText(u"PET-CF"_s);
    material->setEditText(QString());
    QCOMPARE(range(), Range(0, 0));
    child<QLineEdit>(u"colorHex"_s)->setText(u"112233"_s);
    child<QPushButton>(u"openSpoolWrite"_s)->click();
    QVERIFY2(logText().contains(u"Enter both nozzle temperatures"_s), qPrintable(logText()));
    QVERIFY(m_device->takeWritten().isEmpty());
}

// Told by the material, changes with it
void TestMainWindow::openSpoolTypeFollowsMaterial()
{
    auto *brand = child<QComboBox>(u"brandCombo"_s), *type = child<QComboBox>(u"typeCombo"_s);
    auto *material = child<QComboBox>(u"materialCombo"_s);
    auto *minTemp = child<QSpinBox>(u"minTemp"_s);
    const auto choose = [material](const QString &name) {
        return dialogsDuring([&] { pick(material, name); }, {}).size();
    };
    brand->setEditText(u"Acme"_s); // PLA+, PETG, PEEK
    QCOMPARE(choose(u"PLA+"_s), 0);
    QCOMPARE(type->currentText(), u"PLA"_s);
    QCOMPARE(choose(u"PETG"_s), 0);
    QCOMPARE(type->currentText(), u"PETG"_s);
    QCOMPARE(minTemp->value(), 220);
    // No type known: never the last one
    QCOMPARE(choose(u"PEEK"_s), 0);
    QCOMPARE(type->currentText(), QString());
    QCOMPARE(minTemp->value(), 0);
    QVERIFY(logText().endsWith(u"No filament type known for \"PEEK\": choose one."_s));
    QCOMPARE(choose(u"PETG"_s), 0);
    QCOMPARE(type->currentText(), u"PETG"_s);
    // Another brand: typed temperatures stay
    minTemp->setValue(225);
    brand->setEditText(u"Other"_s);
    QCOMPARE(type->currentText(), u"PETG"_s);
    QCOMPARE(minTemp->value(), 225);
    brand->setEditText(u"Acme"_s);
    QCOMPARE(choose(u"PETG"_s), 0);
    QCOMPARE(minTemp->value(), 225);
    QCOMPARE(choose(u"PLA+"_s), 0);
    QCOMPARE(type->currentText(), u"PLA"_s);
    // Chosen by hand: stays and is asked about
    brand->setEditText(u"Other"_s);
    brand->setEditText(u"Acme"_s);
    pick(type, u"PETG"_s);
    QVERIFY(!dialogDuring([material] { pick(material, u"PLA+"_s); }, u"Keep both"_s).isEmpty());
    QCOMPARE(type->currentText(), u"PETG"_s);
    brand->setEditText(u"Other"_s);
    QCOMPARE(type->currentText(), u"PETG"_s);
    // Dialog: taken from the material again
    brand->setEditText(u"Acme"_s);
    QVERIFY(!dialogDuring([material] { pick(material, u"PLA+"_s); }, u"Use filament type PLA"_s).isEmpty());
    QCOMPARE(choose(u"PETG"_s), 0);
    QCOMPARE(type->currentText(), u"PETG"_s);
}

// Not in the list: offered next time
void TestMainWindow::newColorKeptAfterWriting()
{
    using filamentcolors::ownColors;
    connectLoopback();
    feedReader();
    FakeNtag tag = ntagFake("NTAG215", "E1103E00", 255, QByteArray(504, '\0'));
    const auto answer = [&] { answerAllLines([&](const QJsonObject &cmd) { return tag.handle(cmd); }); };
    auto *color = child<QComboBox>(u"colorCombo"_s);
    auto *hex = child<QLineEdit>(u"colorHex"_s);
    auto *write = child<QPushButton>(u"openSpoolWrite"_s);
    child<QComboBox>(u"brandCombo"_s)->setEditText(u"Acme"_s);
    pick(child<QComboBox>(u"materialCombo"_s), u"PLA+"_s);
    typeIn(color, u"Moss"_s);
    hex->setText(u"445533"_s);
    child<QSpinBox>(u"minTemp"_s)->setValue(200);
    child<QSpinBox>(u"maxTemp"_s)->setValue(220);
    // Not written: not kept
    tag.lock = QByteArray::fromHex("0F00000000");
    write->click();
    answer();
    QVERIFY(ownColors(u"Acme"_s, u"PLA+"_s).isEmpty());
    tag.lock = QByteArray(5, '\0');
    write->click();
    answer();
    QVERIFY2(logText().contains(u"OpenSpool data written."_s), qPrintable(logText()));
    const QList<ColorEntry> own = ownColors(u"Acme"_s, u"PLA+"_s);
    QCOMPARE(own.size(), 1);
    QCOMPARE(own.first().name, u"Moss"_s);
    QCOMPARE(own.first().hex, u"445533"_s);
    QCOMPARE(color->currentText(), u"Moss"_s);
    QVERIFY(color->findText(u"Moss"_s) >= 0);
    QVERIFY(child<QAbstractButton>(u"deleteColor"_s)->isEnabled());
    // Listed colors and unnamed ones are not new
    pick(color, u"Basic Black"_s);
    write->click();
    answer();
    typeIn(color, QString());
    hex->setText(u"998877"_s);
    write->click();
    answer();
    QCOMPARE(ownColors(u"Acme"_s, u"PLA+"_s).size(), 1);

    // OpenPrintTag: the same, can be deleted
    m_window->connection()->close();
    auto *tab = m_window->findChild<OpenPrintTagTab *>();
    auto slix = fake::slix2();
    FakeReaderV reader({slix});
    connectLoopback();
    QJsonObject ready = QJsonDocument::fromJson(FakeReaderV::identity()).object();
    ready.insert(u"status"_s, u"ready"_s);
    m_device->feed(QJsonDocument(ready).toJson(QJsonDocument::Compact) + '\n');
    const auto answerV = [&] { answerAllLines([&](const QJsonObject &cmd) { return reader.handle(cmd); }); };
    answerV();
    auto *name = tab->findChild<QComboBox *>(u"optName"_s);
    auto *remove = tab->findChild<QAbstractButton *>(u"optDeleteColor"_s);
    tab->findChild<QComboBox *>(u"optBrand"_s)->setEditText(u"Acme"_s);
    pick(tab->findChild<QComboBox *>(u"optDbMaterial"_s), u"PETG"_s);
    typeIn(name, u"Fern"_s);
    tab->findChild<QLineEdit *>(u"optColor"_s)->setText(u"#336644FF"_s);
    QVERIFY(!remove->isEnabled());
    tab->findChild<QPushButton *>(u"optWrite"_s)->click();
    answerV();
    QCOMPARE(ownColors(u"Acme"_s, u"PETG"_s).size(), 1);
    QCOMPARE(ownColors(u"Acme"_s, u"PETG"_s).first().hex, u"336644"_s);
    QVERIFY(remove->isEnabled());
    QCOMPARE(dialogsDuring([remove] { remove->click(); }, {u"Delete"_s}).size(), 1);
    QVERIFY(ownColors(u"Acme"_s, u"PETG"_s).isEmpty());
    QCOMPARE(name->currentText(), u"Fern"_s);
    auto *board = tab->findChild<ColorBoard *>();
    QCOMPARE(board->current(), board->extra()); // no tile of its own any more
    // This tag takes translucent colors
    typeIn(name, u"Clear green"_s);
    tab->findChild<QLineEdit *>(u"optColor"_s)->setText(u"#336644CC"_s);
    tab->findChild<QPushButton *>(u"optWrite"_s)->click();
    answerV();
    QCOMPARE(ownColors(u"Acme"_s, u"PETG"_s).size(), 1);
    QCOMPARE(ownColors(u"Acme"_s, u"PETG"_s).first().hex, u"336644CC"_s);
    typeIn(name, QString());
    tab->findChild<QLineEdit *>(u"optColor"_s)->clear();
    pick(name, u"Clear green"_s);
    QCOMPARE(tab->findChild<QLineEdit *>(u"optColor"_s)->text(), u"336644CC"_s);
    // Both pages offer the same own colors
    pick(child<QComboBox>(u"materialCombo"_s), u"PETG"_s);
    QVERIFY(color->findText(u"Clear green"_s) >= 0);
    QCOMPARE(dialogsDuring([remove] { remove->click(); }, {u"Delete"_s}).size(), 1);
    QCOMPARE(color->findText(u"Clear green"_s), -1);
    m_window->connection()->close();
}

// Such as the variant a printer reads
void TestMainWindow::openSpoolKeepsForeignFields()
{
    connectLoopback();
    feedReader();
    FakeNtag tag = ntagFake("NTAG215", "E1103E00", 255, QByteArray(504, '\0')), other = tag;
    other.uid = u"04112233445566"_s;
    FakeNtag *on = &tag;
    const auto answer = [&] { answerAllLines([&](const QJsonObject &cmd) { return on->handle(cmd); }); };
    auto *write = child<QPushButton>(u"openSpoolWrite"_s), *read = child<QPushButton>(u"openSpoolRead"_s);
    auto *note = child<QLineEdit>(u"noteEdit"_s);
    const auto onTag = [](const FakeNtag &t) {
        const osc::Bytes area(t.data.constData(), size_t(t.data.size()));
        bool ok = false;
        const std::vector<osc::ndef::Record> records = osc::ndef::decodeMessage(osc::ndef::findTlvMessage(area, &ok), &ok);
        return records.empty() ? QJsonObject()
                               : QJsonDocument::fromJson(QByteArray::fromStdString(records.front().payload)).object();
    };
    const QJsonObject foreign{{u"subtype"_s, u"Silk"_s}, {u"bed_min_temp"_s, 50}, {u"alpha"_s, 0.5},
                              {u"additional_color_hexes"_s, QJsonArray{u"112233"_s, u"445566"_s}},
                              {u"x"_s, QJsonValue::Null}, {u"y"_s, true}};
    QJsonObject json{{u"protocol"_s, u"openspool"_s}, {u"version"_s, u"1.0"_s}, {u"type"_s, u"PLA"_s},
                     {u"color_hex"_s, u"ABCDEF"_s},   {u"brand"_s, u"Acme"_s},  {u"min_temp"_s, u"200"_s},
                     {u"max_temp"_s, u"220"_s}};
    for (auto it = foreign.begin(); it != foreign.end(); ++it)
        json.insert(it.key(), it.value());
    const osc::Bytes area = osc::ndef::wrapTlv(osc::ndef::encodeMessage(
        {{osc::ndef::TnfMimeMedia, "application/json", QJsonDocument(json).toJson(QJsonDocument::Compact).toStdString()}}));
    tag.data.replace(0, qsizetype(area.size()), QByteArray::fromStdString(area));
    read->click();
    answer();
    QVERIFY2(logText().contains(u"when you write the same filament to it again: additional_color_hexes, alpha, "
                                 "bed_min_temp, subtype, x, y"_s), qPrintable(logText()));
    // Another weight or note is the same filament
    note->setText(u"Shelf"_s);
    write->click();
    answer();
    QJsonObject expected = json;
    expected.insert(u"note"_s, u"Shelf"_s);
    QCOMPARE(onTag(tag), expected);
    // Filling in what was missing changes no filament
    typeIn(child<QComboBox>(u"colorCombo"_s), u"Pearl"_s);
    write->click();
    answer();
    expected.insert(u"color_name"_s, u"Pearl"_s);
    QCOMPARE(onTag(tag), expected);
    // Another tag may be on another spool
    on = &other;
    write->click();
    answer();
    QCOMPARE(onTag(other).value(u"note"_s).toString(), u"Shelf"_s);
    for (auto it = foreign.begin(); it != foreign.end(); ++it)
        QVERIFY2(!onTag(other).contains(it.key()), qPrintable(it.key()));
    // Another color is another filament
    on = &tag;
    child<QLineEdit>(u"colorHex"_s)->setText(u"123456"_s);
    write->click();
    answer();
    QCOMPARE(onTag(tag).value(u"color_hex"_s).toString(), u"123456"_s);
    QVERIFY(!onTag(tag).contains(u"subtype"_s));
    // Gone from the tag: not brought back
    child<QLineEdit>(u"colorHex"_s)->setText(u"ABCDEF"_s);
    write->click();
    answer();
    QVERIFY(!onTag(tag).contains(u"subtype"_s));
    // Read before: missing names are filled in
    tag.data.replace(0, qsizetype(area.size()), QByteArray::fromStdString(area));
    write->click();
    answer();
    QCOMPARE(onTag(tag), expected);
    // Never read: the names must match
    m_window->findChild<OpenSpoolTab *>()->setData({});
    child<QComboBox>(u"brandCombo"_s)->setEditText(u"Acme"_s);
    pick(child<QComboBox>(u"materialCombo"_s), u"PLA+"_s);
    child<QLineEdit>(u"colorHex"_s)->setText(u"ABCDEF"_s);
    child<QSpinBox>(u"minTemp"_s)->setValue(200);
    child<QSpinBox>(u"maxTemp"_s)->setValue(220);
    typeIn(child<QComboBox>(u"colorCombo"_s), u"Pearl"_s);
    QJsonObject named = json;
    named.insert(u"material"_s, u"PLA+"_s);
    named.insert(u"color_name"_s, u"Pearl"_s);
    const osc::Bytes full = osc::ndef::wrapTlv(osc::ndef::encodeMessage(
        {{osc::ndef::TnfMimeMedia, "application/json", QJsonDocument(named).toJson(QJsonDocument::Compact).toStdString()}}));
    tag.data.replace(0, qsizetype(full.size()), QByteArray::fromStdString(full));
    write->click();
    answer();
    QCOMPARE(onTag(tag), named);
    tag.data.replace(0, qsizetype(area.size()), QByteArray::fromStdString(area));
    write->click();
    answer();
    QVERIFY(!onTag(tag).contains(u"subtype"_s));
    QVERIFY2(logText().contains(u"Fields of other programs are left out: additional_color_hexes, alpha"_s), qPrintable(logText()));
    m_window->connection()->close();
}

void TestMainWindow::openSpoolFormFromDatabase()
{
    auto *brand = child<QComboBox>(u"brandCombo"_s);
    auto *material = child<QComboBox>(u"materialCombo"_s);
    auto *type = child<QComboBox>(u"typeCombo"_s);
    auto *color = child<QComboBox>(u"colorCombo"_s);
    auto *minTemp = child<QSpinBox>(u"minTemp"_s);
    auto *maxTemp = child<QSpinBox>(u"maxTemp"_s);
    auto *weight = child<QComboBox>(u"weightCombo"_s);
    brand->setCurrentIndex(brand->findText(u"Acme"_s));
    QCOMPARE(material->count(), 3);
    pick(material, u"PLA+"_s);
    QCOMPARE(type->currentText(), u"PLA"_s);
    pick(color, u"Basic Black"_s);
    QCOMPARE(child<QLineEdit>(u"colorHex"_s)->text(), u"000000"_s);
    QCOMPARE(minTemp->value(), 200);
    QCOMPARE(maxTemp->value(), 220);
    QCOMPARE(weight->currentText(), u"1000"_s);
    QCOMPARE(child<QComboBox>(u"diameterCombo"_s)->currentText(), u"1.75"_s);
    auto *tab = m_window->findChild<OpenSpoolTab *>();
    QVERIFY(tab->payload().contains(u"\"min_temp\":\"200\""_s));
    QVERIFY(tab->payload().contains(u"\"color_name\":\"Basic Black\""_s));
    QVERIFY2(child<QLabel>(u"payloadSize"_s)->text().isEmpty(), // fits
             qPrintable(child<QLabel>(u"payloadSize"_s)->text()));

    // Several weights: none preselected; one temperature: min=max
    color->setCurrentIndex(color->findText(u"Basic White"_s));
    QVERIFY(weight->currentText().isEmpty());
    QCOMPARE(weight->count(), 2);
    QCOMPARE(minTemp->value(), 210);
    QCOMPARE(maxTemp->value(), 210);

    // No temperature in the database: Bambu default
    QVERIFY(dialogDuring([material] { pick(material, u"PETG"_s); }, {}).isEmpty());
    color->setCurrentIndex(color->findText(u"Plain Red"_s));
    QCOMPARE(type->currentText(), u"PETG"_s);
    QCOMPARE(minTemp->value(), 220);
    QCOMPARE(maxTemp->value(), 260);

    // No Bambu type known
    typeIn(type, QString());
    pick(material, u"PEEK"_s);
    QVERIFY(type->currentText().isEmpty());
    QVERIFY(logText().contains(u"No filament type known for \"PEEK\""_s));
    QVERIFY(child<QLabel>(u"payloadSize"_s)->text().contains(u"Filament type is missing"_s));
    // Brand in another case, blank after the name
    brand->setEditText(u"acme"_s);
    QCOMPARE(material->count(), 3);
    pick(material, u"PLA+"_s);
    type->setEditText(u"PLA"_s);
    color->setEditText(u"Basic Blac"_s);
    QCOMPARE(minTemp->value(), 190);
    color->setEditText(u"Basic Black "_s);
    QCOMPARE(minTemp->value(), 200);
    QCOMPARE(maxTemp->value(), 220);
    QCOMPARE(weight->currentText(), u"1000"_s);
}

void TestMainWindow::openSpoolWriteBlankTag()
{
    connectLoopback();
    feedReader();
    fillOpenSpoolForm();
    FakeNtag tag = ntagFake("NTAG215", "00000000", 255, QByteArray(504, '\0'));
    // One-time programmable: not without a yes
    child<QPushButton>(u"openSpoolWrite"_s)->click();
    answerDialogs({u"Cancel"_s});
    answerCheck(tag);
    QTRY_VERIFY(!QApplication::activeModalWidget());
    QVERIFY(m_device->takeWritten().isEmpty());
    QCOMPARE(tag.writes, 0);
    QVERIFY(!m_window->connection()->isBusy());
    child<QPushButton>(u"openSpoolWrite"_s)->click();
    answerDialogs({u"check:I know that this cannot be undone."_s, u"Write tag"_s});
    passNtagCheck(tag);
    QCOMPARE(sent().value(u"cmd").toString(), u"ntagread"_s);
    m_device->feedReply(ntagLine("NTAG215", "00000000", 255, QByteArray(504, '\0')));
    const QJsonObject w = sent();
    QCOMPARE(w.value(u"cmd").toString(), u"ntagwrite"_s);
    QCOMPARE(w.value(u"page").toInt(), 3);
    QCOMPARE(w.value(u"uid").toString(), u"04AABBCCDDEEFF"_s);
    QVERIFY(!w.contains(u"pwd"_s));
    const QByteArray bytes = QByteArray::fromHex(w.value(u"data").toString().toLatin1());
    QCOMPARE(bytes.left(4), QByteArray::fromHex("E1103E00"));
    bool found = false;
    OpenSpoolData d;
    QString error;
    QVERIFY(openspool::fromNdefMessage(ndef::findTlvMessage(bytes.mid(4), &found), &d, &error));
    QCOMPARE(d.colorHex, u"112233"_s);
    QCOMPARE(d.minTemp, 190);
    QCOMPARE(d.maxTemp, 240);
    m_device->feedReply(R"({"status":"ok","uid":"04AABBCCDDEEFF","type":"ULTRALIGHT_NTAG","model":"NTAG215","bytes":140})" "\n");
    QVERIFY(logText().contains(u"OpenSpool data written."_s));
    QVERIFY(m_device->takeWritten().isEmpty());
    QVERIFY(!m_window->connection()->isBusy());
}

void TestMainWindow::writeMark_data()
{
    QTest::addColumn<MainWindow::Page>("page");
    QTest::addColumn<QString>("write");
    QTest::addColumn<QString>("read");
    QTest::addColumn<QString>("color");
    QTest::newRow("OpenSpool") << MainWindow::Page::OpenSpool << u"openSpoolWrite"_s << u"openSpoolRead"_s
                               << u"colorHex"_s;
    QTest::newRow("OpenPrintTag") << MainWindow::Page::OpenPrintTag << u"optWrite"_s << u"optRead"_s << u"optColor"_s;
    QTest::newRow("TigerTag") << MainWindow::Page::TigerTag << u"tigerWrite"_s << u"tigerRead"_s << u"tigerColor1"_s;
}

// Check mark, cross or nothing on the picture
void TestMainWindow::writeMark()
{
    using ui::Outcome;
    QFETCH(MainWindow::Page, page);
    QFETCH(QString, write);
    QFETCH(QString, read);
    QFETCH(QString, color);
    const bool nfcV = page == MainWindow::Page::OpenPrintTag;
    showWindow(int(page));
    QWidget *tab = child<QStackedWidget>(u"pages"_s)->currentWidget();
    QSignalSpy finished(tab, SIGNAL(finished(bool)));
    QVERIFY(finished.isValid());
    auto slix2 = fake::slix2();
    FakeReaderV readerV({slix2});
    const QByteArray empty(504, '\0');
    FakeNtag ntag = ntagFake("NTAG215", "E1103E00", 255, empty);
    const auto tag = [&](const QJsonObject &cmd) { return nfcV ? readerV.handle(cmd) : ntag.handle(cmd); };
    const auto connectAgain = [&] {
        connectLoopback();
        if (nfcV) {
            QJsonObject ready = QJsonDocument::fromJson(FakeReaderV::identity()).object();
            ready.insert(u"status"_s, u"ready"_s);
            m_device->feed(QJsonDocument(ready).toJson(QJsonDocument::Compact) + '\n');
        } else {
            feedReader();
        }
        answerAllLines(tag);
    };
    connectAgain();
    if (page == MainWindow::Page::OpenSpool) {
        fillOpenSpoolForm();
    } else if (nfcV) {
        child<QComboBox>(u"optBrand"_s)->setEditText(u"Acme"_s);
        auto *type = child<QComboBox>(u"optType"_s);
        type->setCurrentIndex(type->findData(u"PLA"_s));
    } else {
        auto *board = tab->findChild<ColorBoard *>();
        QTest::mouseClick(board, Qt::LeftButton, {}, board->tileRect(board->extra()).center());
        auto *material = child<QComboBox>(u"tigerMaterial"_s);
        material->setCurrentIndex(material->findText(u"PLA"_s));
    }
    child<QLineEdit>(color)->setText(u"112233"_s);

    const auto press = [&](const QString &name) {
        auto *button = child<QPushButton>(name);
        QVERIFY(button->isEnabled());
        button->click();
        QCOMPARE(markIn(tab), Outcome::None); // at once
        QVERIFY(m_window->connection()->isTaskRunning());
    };
    const auto ends = [&](bool ok) {
        QTRY_COMPARE(finished.count(), 1);
        QCOMPARE(finished.takeFirst(), QVariantList{ok});
        QCOMPARE(markIn(tab), ok ? Outcome::Done : Outcome::Failed);
        QTRY_COMPARE(lineMark(), ok ? u"Done"_s : u"Not done"_s);
    };
    const auto writes = [&] { return nfcV ? slix2->writes : ntag.writes; };
    QCOMPARE(markIn(tab), Outcome::None);

    // No tag; NFC-V looks for 10 s
    press(write);
    answerAllLines(failing(nfcV ? "no_reader" : "no_tag"));
    ends(false);
    // Refused by the check
    slix2->locked = {5};
    ntag.cc = QByteArray::fromHex("E1103E0F");
    ntag.lock = QByteArray(5, '\xFF');
    press(write);
    answerAllLines(tag);
    ends(false);
    slix2->locked.clear();
    ntag = ntagFake("NTAG215", "E1103E00", 255, empty);
    // Asked, and declined: neither
    const auto blocks = slix2->blocks;
    slix2->blocks[0] = slix2->blocks[1] = {1, 2, 3, 4};
    ntag.data = (QByteArray::fromHex("0310D1010C5504") + "example.org\xFE").leftJustified(504, '\0');
    const QStringList asked = dialogsDuring([&] {
        press(write);
        answerAllLines(tag);
    }, {u"Cancel"_s});
    QCOMPARE(asked.size(), 1);
    QTRY_COMPARE(m_window->findChild<ProcessStatus *>(u"processStatus"_s)->percent(), -1);
    QVERIFY2(lastMessage().startsWith(u"Cancelled"_s), qPrintable(lastMessage()));
    QCOMPARE(lineMark(), QString());
    QCOMPARE(markIn(tab), Outcome::None);
    QCOMPARE(finished.count(), 0);
    QCOMPARE(writes(), 0);
    slix2->blocks = blocks;
    ntag.data = empty;
    // Refused by the tag
    for (int i = 0; i < int(blocks.size()); ++i)
        slix2->writeProtected.insert(i);
    press(write);
    answerAllLines([&](const QJsonObject &cmd) {
        return cmd.value(u"cmd"_s).toString() == u"ntagwrite"_s ? failing("write_failed")(cmd) : tag(cmd);
    });
    ends(false);
    slix2->writeProtected.clear();
    // No answer, then unplugged
    const int usual = m_window->connection()->timeout();
    m_window->connection()->setTimeout(50);
    press(write);
    ends(false);
    m_window->connection()->setTimeout(usual);
    m_device->takeWritten();
    press(write);
    m_window->connection()->close();
    ends(false);
    m_device->takeWritten();
    connectAgain();

    const auto done = [&] {
        press(write);
        answerAllLines(tag);
        ends(true);
    };
    done();
    QVERIFY(writes() > 0);
    // The last check changes the card
    if (page != MainWindow::Page::TigerTag) {
        child<QComboBox>(nfcV ? u"optName"_s : u"colorCombo"_s)->setEditText(u"#556677"_s);
        done();
        QVERIFY(child<QLineEdit>(color)->text().contains(u"556677"_s));
    }
    // Another color, another page, reading
    child<QLineEdit>(color)->setText(u"445566"_s);
    QCOMPARE(markIn(tab), Outcome::None);
    done();
    m_window->showPage(MainWindow::Page::Tools);
    m_window->showPage(page);
    QCOMPARE(markIn(tab), Outcome::None);
    done();
    press(read);
    answerAllLines(tag);
    QTRY_COMPARE(finished.count(), 1);
    QCOMPARE(finished.takeFirst(), QVariantList{true});
    QCOMPARE(markIn(tab), Outcome::None);
}

void TestMainWindow::bambuCloneMark()
{
    using ui::Outcome;
    auto *tab = m_window->findChild<BambuTab *>();
    QSignalSpy finished(tab, &BambuTab::finished);
    selectBambuVariant();
    connectLoopback();
    feedReader();
    const auto press = [&](const QString &name) {
        child<QPushButton>(name)->click();
        QCOMPARE(markIn(tab), Outcome::None);
        QVERIFY(m_window->connection()->isTaskRunning());
    };
    const auto ends = [&](bool ok, Outcome outcome) {
        QTRY_COMPARE(finished.count(), 1);
        QCOMPARE(finished.takeFirst(), QVariantList{ok});
        QCOMPARE(markIn(tab), outcome);
    };
    // Refused by the check
    FakeClassic gen1(64);
    gen1.gen1a = true;
    press(u"bambuClone"_s);
    answerCheck(gen1);
    ends(false, Outcome::Failed);
    // Declined
    FakeClassic gen2(64);
    gen2.block0Writable = true;
    press(u"bambuClone"_s);
    answerNextMessageBox(QMessageBox::No);
    answerCheck(gen2);
    QTRY_VERIFY(!m_window->connection()->isTaskRunning());
    QCOMPARE(lastMessage(), u"Cancelled."_s);
    QCOMPARE(markIn(tab), Outcome::None);
    QCOMPARE(finished.count(), 0);
    // Written; the AMS check belongs to it
    FakeClassic card(64);
    card.gen4 = true;
    const auto written = [&] {
        press(u"bambuClone"_s);
        answerCheck(card);
        m_cardUid = u"3A1C6DAE"_s;
        int steps = 0;
        const QJsonObject verify = answerMagicSteps(&steps);
        const QString uid = clonedUid();
        answerBambuRead(uid, storedBlocks("PLA", uid), verify);
        QCOMPARE(markIn(tab), Outcome::None);
        answerAmsCheck(false);
        ends(true, Outcome::Done);
    };
    written();
    // Neither checking nor reading
    press(u"bambuAmsCheck"_s);
    answerAllLines(failing("no_tag"));
    ends(false, Outcome::None);
    written();
    press(u"bambuRead"_s);
    answerBambuRead(u"C0FFEE01"_s, blocks("PETG", "PETG HF"));
    ends(true, Outcome::None);
}

// Only of the tools that write
void TestMainWindow::toolsMark()
{
    using ui::Outcome;
    auto *tab = m_window->findChild<DiagnosticsTab *>();
    QSignalSpy finished(tab, &DiagnosticsTab::finished);
    connectLoopback();
    feedReader();
    const auto press = [&](const QString &name) {
        auto *button = child<QPushButton>(name);
        QVERIFY2(button->isEnabled(), qPrintable(name));
        button->click();
        QCOMPARE(markIn(tab), Outcome::None);
        QVERIFY2(m_window->connection()->isTaskRunning(), qPrintable(name));
    };
    const auto ends = [&](bool ok, Outcome outcome) {
        QTRY_COMPARE(finished.count(), 1);
        QCOMPARE(finished.takeFirst(), QVariantList{ok});
        QCOMPARE(markIn(tab), outcome);
    };
    const auto declined = [&](const QString &name, const std::function<QJsonObject(const QJsonObject &)> &tag) {
        const QStringList asked = dialogsDuring([&] {
            press(name);
            answerAllLines(tag);
        }, {u"Cancel"_s});
        QVERIFY2(asked.size() == 1, qPrintable(name));
        QTRY_VERIFY(!m_window->connection()->isTaskRunning());
        QCOMPARE(finished.count(), 0);
        QCOMPARE(markIn(tab), Outcome::None);
    };
    FakeClassic used(64);
    used.memory.replace(16, 16, QByteArray(16, '\x11'));
    const auto onUsed = [&](const QJsonObject &cmd) { return used.handle(cmd); };

    press(u"resetTagButton"_s);
    answerAllLines(failing("no_tag"));
    ends(false, Outcome::Failed);
    declined(u"resetTagButton"_s, onUsed);
    // The source is only read
    press(u"cloneReadButton"_s);
    answerAllLines(onUsed);
    ends(true, Outcome::None);
    answerDialogs({u"Reset"_s});
    press(u"resetTagButton"_s);
    answerAllLines(onUsed);
    ends(true, Outcome::Done);
    press(u"analyseButton"_s);
    answerAllLines(onUsed);
    ends(true, Outcome::None);

    FakeClassic target(64);
    target.block0Writable = true;
    target.uid = u"C0FFEE01"_s;
    target.memory.replace(0, 5, QByteArray::fromHex("C0FFEE01D0"));
    const auto onTarget = [&](const QJsonObject &cmd) { return target.handle(cmd); };
    declined(u"cloneWriteButton"_s, onTarget);
    QCOMPARE(target.writes, 0);
    answerDialogs({u"Write"_s});
    press(u"cloneWriteButton"_s);
    answerAllLines(onTarget);
    ends(true, Outcome::Done);
    declined(u"scanButton"_s, onUsed);
    press(u"cloneWriteButton"_s);
    answerAllLines(failing("no_tag"));
    ends(false, Outcome::Failed);
    press(u"cloneReadButton"_s);
    answerAllLines(failing("no_tag"));
    ends(false, Outcome::None);
    press(u"cloneReadButton"_s);
    m_window->connection()->close();
    ends(false, Outcome::None);

    // One block of an NFC-V tag
    m_device->takeWritten();
    connectLoopback();
    auto slix2 = fake::slix2();
    slix2->locked = {1};
    FakeReaderV reader({slix2});
    const auto onReader = [&](const QJsonObject &cmd) { return reader.handle(cmd); };
    QJsonObject ready = QJsonDocument::fromJson(FakeReaderV::identity()).object();
    ready.insert(u"status"_s, u"ready"_s);
    m_device->feed(QJsonDocument(ready).toJson(QJsonDocument::Compact) + '\n');
    answerAllLines(onReader);
    child<QLineEdit>(u"nfcVHex"_s)->setText(u"CAFE0001"_s);
    auto *block = child<QSpinBox>(u"nfcVBlock"_s);
    block->setValue(5);
    declined(u"nfcVWriteButton"_s, onReader);
    answerDialogs({u"Write"_s});
    press(u"nfcVWriteButton"_s);
    answerAllLines(onReader);
    ends(true, Outcome::Done);
    press(u"nfcVReadButton"_s);
    answerAllLines(onReader);
    ends(true, Outcome::None);
    block->setValue(1);
    press(u"nfcVWriteButton"_s);
    answerAllLines(onReader);
    ends(false, Outcome::Failed);
    // The console starts anew, too
    child<QLineEdit>(u"consoleInput"_s)->setText(u"{\"cmd\":\"ping\"}"_s);
    QCOMPARE(dialogsDuring([&] { child<QPushButton>(u"consoleSend"_s)->click(); }, {u"Cancel"_s}).size(), 1);
    QCOMPARE(markIn(tab), Outcome::None);
}

// The display device needs a longer password
void TestMainWindow::exportPasswordDialog()
{
    PassphraseDialog dialog(PassphraseDialog::Purpose::Export);
    auto *first = dialog.findChild<QLineEdit *>(u"passphrase"_s);
    auto *second = dialog.findChild<QLineEdit *>(u"passphraseRepeat"_s);
    auto *device = dialog.findChild<QCheckBox *>(u"exportForDevice"_s);
    auto *hint = dialog.findChild<QLabel *>(u"passphraseHint"_s);
    auto *ok = dialog.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok);
    QVERIFY(!ok->isEnabled());
    dialog.show();
    const auto enter = [&](const QString &text) {
        first->setText(text);
        second->setText(text);
    };
    const auto fits = [&] {
        QCoreApplication::processEvents();
        return hint->height() >= hint->heightForWidth(hint->width());
    };
    QVERIFY(fits());
    enter(u"1234567"_s);
    QVERIFY(!ok->isEnabled());
    enter(u"zwölf Zeichen"_s);
    QVERIFY(ok->isEnabled());
    QVERIFY(!dialog.forDevice());
    device->setChecked(true);
    QVERIFY(!ok->isEnabled());
    QVERIFY(hint->text().contains(u"12"_s));
    QVERIFY(fits());
    enter(u"eleven char"_s);
    QVERIFY(!ok->isEnabled());
    enter(u"twelve chars"_s);
    QVERIFY(ok->isEnabled());
    QVERIFY(dialog.forDevice());
    QVERIFY(hint->text().contains(u"OmniSpool/passwords"_s));
    QVERIFY(fits());
    second->setText(u"twelve char"_s);
    QVERIFY(!ok->isEnabled());
    PassphraseDialog import(PassphraseDialog::Purpose::Import);
    QVERIFY(!import.findChild<QCheckBox *>(u"exportForDevice"_s));
    QVERIFY(!import.forDevice());
    ok = import.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok);
    QVERIFY(!ok->isEnabled());
    QCOMPARE(ok->toolTip(), u"Enter the export password."_s);
    import.findChild<QLineEdit *>(u"passphrase"_s)->setText(u"1"_s);
    QVERIFY(ok->isEnabled());
    QVERIFY(ok->toolTip().isEmpty());
}

void TestMainWindow::sendPasswordsDialog()
{
    const QString tooLong(65, u'x');
    SendPasswordsDialog dialog({u"Shelf"_s, tooLong, u"Box"_s});
    // Says that they go in clear text
    const QList<QLabel *> labels = dialog.findChildren<QLabel *>();
    QVERIFY(std::any_of(labels.begin(), labels.end(), [](const QLabel *l) {
        return l->text() == PasswordTransfer::warningText() && l->text().contains(u"clear text"_s);
    }));
    auto *names = dialog.findChild<QListWidget *>(u"passwordList"_s);
    auto *all = dialog.findChild<QCheckBox *>(u"selectAll"_s);
    auto *ok = dialog.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok);
    QVERIFY(!ok->isEnabled());
    QCOMPARE(ok->toolTip(), u"Select a password in the list first."_s);
    QVERIFY(dialog.selected().isEmpty());
    QVERIFY(!(names->item(1)->flags() & Qt::ItemIsEnabled));
    QVERIFY(names->item(1)->toolTip().contains(tooLong));
    names->item(2)->setCheckState(Qt::Checked);
    QCOMPARE(dialog.selected(), QStringList{u"Box"_s});
    QVERIFY(ok->isEnabled());
    QVERIFY(!all->isChecked());
    names->item(0)->setCheckState(Qt::Checked);
    QVERIFY(all->isChecked()); // all that fit
    all->click();
    QVERIFY(dialog.selected().isEmpty());
    QVERIFY(!ok->isEnabled());
    all->click();
    QCOMPARE(dialog.selected(), (QStringList{u"Shelf"_s, u"Box"_s}));
    SendPasswordsDialog none({tooLong});
    QVERIFY(!none.findChild<QCheckBox *>(u"selectAll"_s)->isEnabled());
    QVERIFY(!none.findChild<QCheckBox *>(u"selectAll"_s)->isChecked());
}

void TestMainWindow::sendPasswords()
{
    auto *action = child<QPushButton>(u"sendPasswords"_s);
    QVERIFY(!action->isEnabled());
    QVERIFY(action->toolTip().contains(u"display device"_s));
    connectLoopback();
    m_device->feed(R"({"status":"ready","device":"OmniSpool","fw":1016,"proto":22,"mcu":"ESP32-S3",)"
                   R"("cmds":["ping","select","pwdsave"]})" "\n");
    QVERIFY(!action->isEnabled());
    QCOMPARE(action->toolTip(), u"No saved passwords to send."_s);
    m_window->passwordStore()->add(NtagPassword::fromHex(u"Shelf"_s, u"11223344AABB"_s), [](bool, const QString &) {});
    QTRY_VERIFY(m_window->passwordStore()->contains(u"Shelf"_s));
    QVERIFY(action->isEnabled());
    const auto send = [&](bool accept) {
        QTimer::singleShot(0, m_window, [accept] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            QVERIFY(dialog);
            dialog->findChild<QListWidget *>(u"passwordList"_s)->item(0)->setCheckState(Qt::Checked);
            accept ? dialog->accept() : dialog->reject();
        });
        m_device->takeWritten();
        action->click();
    };
    send(false);
    QCoreApplication::processEvents();
    QVERIFY(m_device->takeWritten().isEmpty());
    send(true);
    QByteArray written;
    QTRY_VERIFY((written += m_device->takeWritten()).contains("11223344"));
    QCOMPARE(m_window->findChild<ProcessStatus *>(u"processStatus"_s)->step(), u"Confirm on the screen of the device"_s);
    // Neither console nor log show it
    const QString console = child<QPlainTextEdit>(u"consoleOutput"_s)->toPlainText();
    QVERIFY(console.contains(u"\"pwd\":\"***\""_s) && console.contains(u"\"pack\":\"***\""_s));
    QVERIFY(console.contains(u"Shelf"_s));
    QVERIFY(!(console + logText()).contains(u"11223344"_s));
    QVERIFY(!(console + logText()).contains(u"AABB"_s, Qt::CaseInsensitive));
    m_device->feedReply(R"({"status":"ok","cmd":"pwdsave","added":1,"renamed":0})");
    QVERIFY(logText().contains(u"Passwords saved on the device: 1 new"_s));
    send(true);
    written.clear();
    QTRY_VERIFY((written += m_device->takeWritten()).contains("11223344"));
    const QString before = logText();
    m_device->feedReply(R"({"status":"error","cmd":"pwdsave","code":"not_accepted","message":"x"})");
    const QString told = logText().mid(before.size()).trimmed();
    QVERIFY2(told.endsWith(u"Not confirmed on the screen of the device; nothing was saved."_s), qPrintable(told));
    QVERIFY2(!told.contains(u'\n'), qPrintable(told));
    // Disconnected meanwhile: one line
    send(true);
    written.clear();
    QTRY_VERIFY((written += m_device->takeWritten()).contains("11223344"));
    toldOnClose();
    QVERIFY(!action->isEnabled());
}

// Disconnects during a transfer
void TestMainWindow::toldOnClose()
{
    const qsizetype before = logText().size();
    m_window->connection()->close();
    QTRY_VERIFY(!m_window->connection()->isTaskRunning());
    settle();
    const QString told = logText().mid(before).trimmed();
    QVERIFY2(told.endsWith(u"Reader disconnected."_s) && !told.contains(u'\n'), qPrintable(told));
}

void TestMainWindow::sendSpoolmanDisconnected()
{
    connectLoopback();
    m_device->feed(R"({"status":"ready","device":"OmniSpool","fw":1042,"proto":23,"mcu":"ESP32-S3",)"
                   R"("cmds":["ping","select","spoolsave"]})" "\n");
    child<QLineEdit>(u"spoolmanUrl"_s)->setText(u"http://192.168.1.5:7912"_s);
    auto *send = child<QPushButton>(u"spoolmanSend"_s);
    QVERIFY(send->isEnabled());
    m_device->takeWritten();
    QCOMPARE(dialogsDuring([send] { send->click(); }, {u"&Yes"_s}, 50).size(), 1);
    QVERIFY(m_device->takeWritten().contains("spoolsave"));
    toldOnClose();
}

// Written down digits give the same key
void TestMainWindow::newPasswordDialog()
{
    NewPasswordDialog dialog({u"Taken"_s}, true);
    auto *name = dialog.findChild<QLineEdit *>(u"newPasswordName"_s);
    auto *hex = dialog.findChild<QLineEdit *>(u"newPasswordHex"_s);
    auto *ok = dialog.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok);
    QCOMPARE(hex->text().size(), 12); // PWD and PACK
    QVERIFY(!ok->isEnabled()); // no name
    QCOMPARE(ok->toolTip(), PasswordStore::nameProblem(QString(), {}));
    name->setText(u"Shelf"_s);
    QVERIFY(ok->isEnabled());
    QVERIFY(ok->toolTip().isEmpty());
    QCOMPARE(dialog.password().digits(), hex->text());
    // Remembered unless the user says no
    auto *remember = dialog.findChild<QCheckBox *>(u"newPasswordRemember"_s);
    auto *hint = dialog.findChild<QLabel *>(u"newPasswordHint"_s);
    QVERIFY(dialog.remember() && hint->text().isEmpty());
    remember->setChecked(false);
    QVERIFY(hint->text().contains(u"write down all digits"_s));
    NewPasswordDialog noStore({}, false);
    QVERIFY(!noStore.remember() && !noStore.findChild<QCheckBox *>(u"newPasswordRemember"_s)->isEnabled());
    const QString before = hex->text();
    dialog.findChild<QPushButton *>(u"newPasswordRandom"_s)->click();
    QVERIFY(hex->text() != before);
    QCOMPARE(dialog.password().digits(), hex->text());
    const std::pair<const char *, const char *> typed[] = {
        {"A1B2C3D4E5F6", "A1B2C3D4E5F6"}, {"A1B2C3D4", "A1B2C3D40000"}, {"A1B2C3D", ""}, {"A1B2C3D4E5", ""},
        {"FFFFFFFF", ""}, {"FFFFFFFF1234", ""}, {"FFFFFFFE", "FFFFFFFE0000"}};
    for (const auto &[text, digits] : typed) {
        hex->setText(QLatin1StringView(text));
        QCOMPARE(ok->isEnabled(), *digits != '\0');
        if (*digits)
            QCOMPARE(dialog.password().digits(), QLatin1StringView(digits));
    }
    hex->setText(u"A1B2C3D4"_s);
    name->setText(u"Taken"_s);
    QVERIFY(!ok->isEnabled());
}

// Not saved: the digits can still be read
void TestMainWindow::sessionPassword()
{
    PasswordStore *store = m_window->passwordStore();
    auto *box = child<NtagProtectionBox>(u"protectionBox"_s);
    auto *combo = child<QComboBox>(u"passwordCombo"_s);
    auto *note = child<QLabel>(u"protectionNote"_s);
    const NtagPassword temp = NtagPassword::fromHex(u"Temp"_s, u"11223344AABB"_s);
    box->addSessionPassword(temp);
    QCOMPARE(combo->currentText(), u"Temp"_s);
    QVERIFY(!note->isHidden());
    QVERIFY(note->text().startsWith(u"This password is only kept until OmniSpool is closed."_s));
    QVERIFY(!note->text().contains(temp.digits()));
    emit note->linkActivated(u"digits"_s);
    QTRY_VERIFY(note->text().contains(temp.digits()));
    // Hidden again with another choice
    box->addSessionPassword(NtagPassword::fromHex(u"Second"_s, u"55667788CCDD"_s));
    QVERIFY(!note->text().contains(temp.digits()) && !note->text().contains(u"55667788CCDD"_s));
    QVERIFY(box->selectName(u"Temp"_s));
    QVERIFY(!note->text().contains(temp.digits()));

    // The other tab offers it, too
    auto *otherBox = child<NtagProtectionBox>(u"optProtection"_s);
    QVERIFY(!otherBox->selectName(u"Missing"_s));
    QVERIFY(otherBox->selectName(u"Temp"_s));
    auto *otherNote = child<QLabel>(u"opt_protectionNote"_s);
    emit otherNote->linkActivated(u"digits"_s);
    QTRY_VERIFY(otherNote->text().contains(temp.digits()));
    // Only saved ones are listed for deleting
    QVERIFY(!m_window->findChild<QPushButton *>(u"passwordDelete"_s));
    // and must not use the name again
    QVERIFY(store->takenNames().contains(u"Temp"_s));
    QVERIFY(!store->contains(u"Temp"_s));
    const auto digits = [box] {
        QString found;
        box->fetch(u"Temp"_s, [&found](bool ok, const NtagPassword &p, const QString &) { found = ok ? p.digits() : QString(); });
        return found;
    };
    QCOMPARE(digits(), temp.digits());
    // Saved under this name elsewhere: that one counts
    store->add(NtagPassword::fromHex(u"Temp"_s, u"99887766EEFF"_s), [](bool, const QString &) {});
    QTRY_VERIFY(store->contains(u"Temp"_s));
    QCOMPARE(digits(), u"99887766EEFF"_s);
    QCOMPARE(combo->count(), 2); // each name once
    QVERIFY(box->selectName(u"Temp"_s));
    QVERIFY(!note->text().contains(u"This password"_s));
}

void TestMainWindow::deletePassword()
{
    PasswordStore *store = m_window->passwordStore();
    bool added = false;
    store->add({u"Regal"_s, QByteArray::fromHex("11223344"), QByteArray::fromHex("AABB")},
               [&added](bool ok, const QString &) { added = ok; });
    QTRY_VERIFY(added);
    auto *box = child<NtagProtectionBox>(u"protectionBox"_s);
    QVERIFY(box->selectName(u"Regal"_s));
    QCOMPARE(child<ui::ElidedLabel>(u"passwordName"_s)->fullText(), u"Regal"_s);
    QPointer<QPushButton> remove = child<QPushButton>(u"passwordDelete"_s);
    answerNextMessageBox(QMessageBox::No);
    remove->click();
    QVERIFY(store->contains(u"Regal"_s));
    answerNextMessageBox(QMessageBox::Yes);
    remove->click();
    QTRY_VERIFY(!store->contains(u"Regal"_s));
    QTRY_VERIFY(!remove);
    QVERIFY(!m_window->findChild<QPushButton *>(u"passwordDelete"_s));
    QVERIFY(!box->selectName(u"Regal"_s));
}

// No reader setting between two steps
void TestMainWindow::wiringLockedDuringTasks()
{
    auto *bus = child<QComboBox>(u"busCombo"_s);
    auto *ss = child<QComboBox>(u"pin_SDA / SS"_s);
    connectLoopback();
    feedReaderSetting(R"([{"chip":"MFRC522","ver":"92","rf":["14a"],"raw":["crc","bits","nocrc"],"bus":"spi"}])");
    for (const QJsonObject &line : sentLines())
        reply(line, {{u"status"_s, u"ok"_s}});
    // It works: nothing to change
    QVERIFY(!bus->isEnabled());
    QVERIFY(!ss->isEnabled());
    feedReaderSetting("[{}]");
    for (QList<QJsonObject> lines = sentLines(); !lines.isEmpty(); lines = sentLines()) {
        for (const QJsonObject &line : std::as_const(lines))
            reply(line, line.value(u"cmd"_s).toString() == u"cfgset"_s
                            ? QJsonObject{{u"status"_s, u"error"_s}, {u"code"_s, u"no_reader"_s}}
                            : QJsonObject{{u"status"_s, u"ok"_s}});
    }
    QVERIFY(bus->isEnabled());
    QVERIFY(ss->isEnabled());
    ProcessTracker *tasks = m_window->connection()->processes();
    const int task = tasks->begin(u"Write tag"_s);
    QVERIFY(!bus->isEnabled());
    QVERIFY(!ss->isEnabled());
    // Changed anyway: waits for the task
    ss->setCurrentIndex(ss->findData(4));
    QVERIFY(sentLines().isEmpty());
    QVERIFY(m_window->connection()->startAction(u"step"_s, u"Step"_s, {{u"cmd"_s, u"select"_s}}));
    const QList<QJsonObject> step = sentLines();
    QCOMPARE(step.size(), 1);
    // The next step starts in actionFinished, after busyChanged
    bool second = false;
    const auto next = connect(m_window->connection(), &ReaderConnection::actionFinished, this, [&] {
        if (!std::exchange(second, true))
            QVERIFY(m_window->connection()->startAction(u"step"_s, u"Step"_s, {{u"cmd"_s, u"select"_s}}));
    });
    reply(step.first(), {{u"status"_s, u"ok"_s}});
    const QList<QJsonObject> follow = sentLines();
    disconnect(next);
    QCOMPARE(follow.size(), 1);
    QCOMPARE(follow.first().value(u"cmd"_s).toString(), u"select"_s);
    reply(follow.first(), {{u"status"_s, u"ok"_s}});
    QVERIFY(sentLines().isEmpty());
    tasks->end(task);
    const QList<QJsonObject> after = sentLines();
    QCOMPARE(after.size(), 1);
    QCOMPARE(after.first().value(u"cmd"_s).toString(), u"cfgset"_s);
    QVERIFY(after.first().value(u"value"_s).toString().contains(u"ss=4"_s));
    reply(after.first(), {{u"status"_s, u"error"_s}, {u"code"_s, u"no_reader"_s}});
    QVERIFY(ss->isEnabled());
}

void TestMainWindow::openSpoolWriteWithSessionPassword()
{
    connectLoopback();
    feedReader();
    fillOpenSpoolForm();
    auto *box = child<NtagProtectionBox>(u"protectionBox"_s);
    box->addSessionPassword({u"Temp"_s, QByteArray::fromHex("11223344"), QByteArray::fromHex("AABB")});
    child<NtagProtectionBox>(u"protectionBox"_s)->setMode(TagProtection::Password);
    FakeNtag tag = ntagFake("NTAG215", "E1103E00", 255, QByteArray(504, '\0'));
    child<QPushButton>(u"openSpoolWrite"_s)->click();
    passNtagCheck(tag);
    QCOMPARE(sent().value(u"cmd").toString(), u"ntagread"_s);
    m_device->feedReply(ntagLine("NTAG215", "E1103E00", 255, QByteArray(504, '\0')));
    const QJsonObject w = sent();
    QCOMPARE(w.value(u"page").toInt(), 4);
    QVERIFY(!w.contains(u"pwd"_s));
    m_device->feedReply(R"({"status":"ok","uid":"04AABBCCDDEEFF","type":"ULTRALIGHT_NTAG","model":"NTAG215","bytes":140})" "\n");
    const QJsonObject p = sent();
    QCOMPARE(p.value(u"cmd").toString(), u"ntagprotect"_s);
    QCOMPARE(p.value(u"newpwd").toString(), u"11223344"_s);
    QCOMPARE(p.value(u"pack").toString(), u"AABB"_s);
    QCOMPARE(p.value(u"auth0").toInt(), 2);
    QVERIFY(!p.contains(u"pwd"_s));
    m_device->feedReply(R"({"status":"ok","uid":"04AABBCCDDEEFF","type":"ULTRALIGHT_NTAG","model":"NTAG215"})" "\n");
    QVERIFY(logText().contains(u"It is not saved: write down all 12 digits."_s));
    QVERIFY(m_window->passwordStore()->passwordForUid(u"04AABBCCDDEEFF"_s).isEmpty());
    const QString console = child<QPlainTextEdit>(u"consoleOutput"_s)->toPlainText();
    QVERIFY(console.contains(u"***"_s) && !console.contains(u"11223344"_s) && !console.contains(u"AABB\""_s));
}

void TestMainWindow::openSpoolWriteWithSavedPassword()
{
    PasswordStore *store = m_window->passwordStore();
    bool added = false;
    store->add({u"Werkstatt"_s, QByteArray::fromHex("55667788"), QByteArray::fromHex("CCDD")},
               [&added](bool ok, const QString &) { added = ok; });
    QTRY_VERIFY(added);
    connectLoopback();
    feedReader();
    fillOpenSpoolForm();
    QVERIFY(child<NtagProtectionBox>(u"protectionBox"_s)->selectName(u"Werkstatt"_s));
    child<NtagProtectionBox>(u"protectionBox"_s)->setMode(TagProtection::Password);
    FakeNtag tag = ntagFake("NTAG216", "E1106D00", 255, QByteArray(888, '\0'));
    child<QPushButton>(u"openSpoolWrite"_s)->click();
    passNtagCheck(tag);
    QCOMPARE(sent().value(u"cmd").toString(), u"ntagread"_s);
    m_device->feedReply(ntagLine("NTAG216", "E1106D00", 255, QByteArray(888, '\0')));
    QCOMPARE(sent().value(u"cmd").toString(), u"ntagwrite"_s);
    m_device->feedReply(R"({"status":"ok","uid":"04AABBCCDDEEFF","type":"ULTRALIGHT_NTAG","model":"NTAG216","bytes":140})" "\n");
    const QJsonObject p = sent();
    QCOMPARE(p.value(u"newpwd").toString(), u"55667788"_s);
    m_device->feedReply(R"({"status":"ok","uid":"04AABBCCDDEEFF","type":"ULTRALIGHT_NTAG","model":"NTAG216"})" "\n");
    QVERIFY(logText().contains(u"Tag protected with password \"Werkstatt\" (saved)"_s));
    QCOMPARE(store->passwordForUid(u"04AABBCCDDEEFF"_s), u"Werkstatt"_s);
}

void TestMainWindow::openSpoolProtectedTagUsesSavedPassword()
{
    PasswordStore *store = m_window->passwordStore();
    bool added = false;
    store->add({u"Regal"_s, QByteArray::fromHex("11223344"), QByteArray::fromHex("AABB")},
               [&added](bool ok, const QString &) { added = ok; });
    QTRY_VERIFY(added);
    store->setPasswordForUid(u"04AABBCCDDEEFF"_s, u"Regal"_s);
    connectLoopback();
    feedReader();
    fillOpenSpoolForm(); // protection "none": removes what is there
    FakeNtag tag = ntagFake("NTAG215", "E1103E00", 2, QByteArray(504, '\0'));
    tag.pwd = QByteArray::fromHex("11223344");
    tag.pack = QByteArray::fromHex("AABB");
    child<QPushButton>(u"openSpoolWrite"_s)->click();
    answerDialogs({u"Write tag"_s}); // the password goes
    passNtagCheck(tag);
    QCOMPARE(sent().value(u"cmd").toString(), u"ntagread"_s);
    m_device->feedReply(ntagLine("NTAG215", "E1103E00", 2, QByteArray(504, '\0')));
    const QJsonObject w = sent();
    QCOMPARE(w.value(u"cmd").toString(), u"ntagwrite"_s);
    QCOMPARE(w.value(u"pwd").toString(), u"11223344"_s);
    m_device->feedReply(R"({"status":"ok","uid":"04AABBCCDDEEFF","type":"ULTRALIGHT_NTAG","model":"NTAG215","bytes":140})" "\n");
    const QJsonObject u = sent();
    QCOMPARE(u.value(u"cmd").toString(), u"ntagunprotect"_s);
    QCOMPARE(u.value(u"pwd").toString(), u"11223344"_s);
    m_device->feedReply(R"({"status":"ok","uid":"04AABBCCDDEEFF","type":"ULTRALIGHT_NTAG","model":"NTAG215"})" "\n");
    QVERIFY(logText().contains(u"Password protection removed"_s));
    QVERIFY(store->passwordForUid(u"04AABBCCDDEEFF"_s).isEmpty());
    const QString console = child<QPlainTextEdit>(u"consoleOutput"_s)->toPlainText();
    QVERIFY(console.contains(u"***"_s) && !console.contains(u"11223344"_s) && !console.contains(u"AABB\""_s));
}

void TestMainWindow::openSpoolProtectedTagWithoutPassword()
{
    connectLoopback();
    feedReader();
    fillOpenSpoolForm();
    FakeNtag tag = ntagFake("NTAG215", "E1103E00", 2, QByteArray(504, '\0'));
    tag.pwd = QByteArray::fromHex("11223344");
    child<QPushButton>(u"openSpoolWrite"_s)->click();
    // Ends after the check, without a question
    answerCheck(tag);
    QVERIFY(logText().contains(u"Choose its password"_s));
    QVERIFY(m_device->takeWritten().isEmpty());
}

// Typed for this session, not linked to tags
void TestMainWindow::openSpoolChosenPasswordReads()
{
    connectLoopback();
    feedReader();
    fillOpenSpoolForm();
    auto *box = child<NtagProtectionBox>(u"protectionBox"_s);
    box->addSessionPassword({u"Temp"_s, QByteArray::fromHex("11223344"), QByteArray::fromHex("AABB")});
    child<NtagProtectionBox>(u"protectionBox"_s)->setMode(TagProtection::Password);
    FakeNtag tag = ntagFake("NTAG215", "E1103E00", 2, QByteArray(504, '\0'));
    tag.pwd = QByteArray::fromHex("11223344");
    tag.access = 0x80; // reading needs it, too
    child<QPushButton>(u"openSpoolWrite"_s)->click();
    passNtagCheck(tag);
    const QList<QByteArray> lines = answerAllLines([&tag](const QJsonObject &c) { return tag.handle(c); });
    QVERIFY2(logText().contains(u"OpenSpool data written."_s), qPrintable(logText()));
    int wrong = 0;
    for (const QByteArray &line : lines)
        wrong += line.contains("ntagread") && !line.contains("11223344");
    QCOMPARE(wrong, 0);
}

void TestMainWindow::openSpoolLockNeedsConfirmation()
{
    connectLoopback();
    feedReader();
    fillOpenSpoolForm();
    child<NtagProtectionBox>(u"protectionBox"_s)->setMode(TagProtection::Lock);
    // Asked after the read-only check; no: nothing more
    FakeNtag tag = ntagFake("NTAG215", "E1103E00", 255, QByteArray(504, '\0'));
    answerNextMessageBox(QMessageBox::No);
    child<QPushButton>(u"openSpoolWrite"_s)->click();
    answerCheck(tag);
    QTRY_VERIFY(!QApplication::activeModalWidget());
    QTest::qWait(100); // a wrong command would show here
    QVERIFY(m_device->takeWritten().isEmpty());
    QCOMPARE(tag.writes, 0);
    // Without the tick the button stays off
    answerDialogs({u"Write and lock"_s});
    child<QPushButton>(u"openSpoolWrite"_s)->click();
    answerCheck(tag);
    QTRY_VERIFY(!QApplication::activeModalWidget());
    QTest::qWait(100);
    QVERIFY(m_device->takeWritten().isEmpty());
    QCOMPARE(tag.writes, 0);

    answerNextMessageBox(QMessageBox::Yes);
    child<QPushButton>(u"openSpoolWrite"_s)->click();
    passNtagCheck(tag);
    QCOMPARE(sent().value(u"cmd").toString(), u"ntagread"_s);
    m_device->feedReply(ntagLine("NTAG215", "E1103E00", 255, QByteArray(504, '\0')));
    QCOMPARE(sent().value(u"cmd").toString(), u"ntagwrite"_s);
    m_device->feedReply(R"({"status":"ok","uid":"04AABBCCDDEEFF","type":"ULTRALIGHT_NTAG","model":"NTAG215","bytes":140})" "\n");
    const QJsonObject l = sent();
    QCOMPARE(l.value(u"cmd").toString(), u"ntaglock"_s);
    QCOMPARE(l.value(u"uid").toString(), u"04AABBCCDDEEFF"_s);
    m_device->feedReply(R"({"status":"ok","uid":"04AABBCCDDEEFF","type":"ULTRALIGHT_NTAG","model":"NTAG215"})" "\n");
    QVERIFY(logText().contains(u"Tag locked permanently."_s));
}

// Magic tags keep a writable block 0
void TestMainWindow::openSpoolLockMagicNote()
{
    connectLoopback();
    feedReader();
    fillOpenSpoolForm();
    child<NtagProtectionBox>(u"protectionBox"_s)->setMode(TagProtection::Lock);
    QString question;
    QTimer watch;
    connect(&watch, &QTimer::timeout, this, [&question] {
        auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        if (!box)
            return;
        question = box->text();
        box->reject();
    });
    watch.start(5);
    for (const bool magic : {true, false}) {
        FakeClassic tag(64);
        tag.block0Writable = magic;
        question.clear();
        child<QPushButton>(u"openSpoolWrite"_s)->click();
        answerCheck(tag);
        QTRY_VERIFY(!question.isEmpty());
        QVERIFY(question.startsWith(u"After writing, the tag is locked permanently"_s));
        QCOMPARE(question.contains(u"its UID can still be changed after locking"_s), magic);
        QTRY_VERIFY(!QApplication::activeModalWidget());
        QTest::qWait(50);
        QVERIFY(m_device->takeWritten().isEmpty());
        QCOMPARE(tag.writes, 0);
    }
}

// Invented products of tests/tigertag
void TestMainWindow::tigerTagTabForm()
{
    auto *tab = m_window->findChild<TigerTagTab *>();
    QVERIFY(tab);
    auto *brand = tab->findChild<QComboBox *>(u"tigerBrand"_s);
    auto *series = tab->findChild<QComboBox *>(u"tigerSeries"_s);
    auto *board = tab->findChild<ColorBoard *>();
    auto *material = tab->findChild<QComboBox *>(u"tigerMaterial"_s);
    auto *aspect = tab->findChild<QComboBox *>(u"tigerAspect"_s);
    auto *state = tab->findChild<QLabel *>(u"tigerState"_s);
    const auto color = [tab](int i) { return tab->findChild<QLineEdit *>(u"tigerColor%1"_s.arg(i)); };
    QVERIFY(state->text().isEmpty());
    QCOMPARE(tab->data().kind, osc::tiger::Kind::Standard);
    // The fields appear with the tile
    QVERIFY(material->isHidden() || !material->isVisibleTo(tab));
    QTest::mouseClick(board, Qt::LeftButton, {}, board->tileRect(board->extra()).center());
    QVERIFY(material->isVisibleTo(tab));
    // Own values: recommended temperatures, one color
    material->setCurrentIndex(material->findText(u"PLA"_s));
    QVERIFY(tab->data().nozzleMax > 0);
    QVERIFY(color(1)->isEnabled() && !color(1)->isHidden() && color(2)->isHidden());
    QCOMPARE(state->text(), u"Enter the color as 6 hex digits, e.g. FF8800."_s);
    color(1)->setText(u"112233"_s);
    QVERIFY(state->text().isEmpty());
    aspect->setCurrentIndex(aspect->findText(u"Tricolor"_s));
    QVERIFY(color(3)->isEnabled() && !color(3)->isHidden());
    QVERIFY(!state->text().isEmpty());
    color(2)->setText(u"445566"_s);
    color(3)->setText(u"#778899"_s);
    QVERIFY(state->text().isEmpty());
    QCOMPARE(tab->data().color3, (osc::tiger::Rgb{0x77, 0x88, 0x99}));
    tab->findChild<QSpinBox *>(u"tigerMinTemp"_s)->setValue(300);
    QCOMPARE(state->text(), u"The lowest temperature is above the highest."_s);
    tab->findChild<QSpinBox *>(u"tigerMinTemp"_s)->setValue(200);
    tab->findChild<QSpinBox *>(u"tigerWeight"_s)->setValue(500);
    QCOMPARE(tab->data().available, 500U);
    tab->findChild<QSpinBox *>(u"tigerRemaining"_s)->setValue(501);
    QCOMPARE(state->text(), u"More is left than the spool weighs."_s);
    tab->findChild<QSpinBox *>(u"tigerRemaining"_s)->setValue(499);
    QCOMPARE(tab->data().available, 499U);
    tab->findChild<QDoubleSpinBox *>(u"tigerTd"_s)->setValue(0.5);
    QCOMPARE(state->text(), u"The TD must be between 1 and 100."_s);
    tab->findChild<QDoubleSpinBox *>(u"tigerTd"_s)->setValue(2.3);
    QCOMPARE(int(tab->data().td), 23);
    tab->findChild<QLineEdit *>(u"tigerMessage"_s)->setText(QString(29, u'x'));
    QVERIFY(!state->text().isEmpty());
    tab->findChild<QLineEdit *>(u"tigerMessage"_s)->setText(QString(28, u'x'));
    QVERIFY(state->text().isEmpty());
    // A product fixes its values
    brand->setCurrentIndex(brand->findText(u"Acme 3D"_s));
    QVERIFY(series->isEnabled() && series->count() >= 1);
    QCOMPARE(board->current(), board->extra()); // what was entered stays
    pickProduct(tab, u"Three colours"_s);
    QCOMPARE(tab->data().kind, osc::tiger::Kind::Plus);
    QCOMPARE(tab->data().product, 16U);
    QCOMPARE(tab->data().measure, 1000U);
    QVERIFY(!material->isVisibleTo(tab) && !color(1)->isVisibleTo(tab));
    QCOMPARE(color(3)->text().toUpper(), u"070809"_s);
    QCOMPARE(board->tiles().at(board->current()).colors.size(), 3);
    const QString card = tab->findChild<SpoolCard *>()->text();
    QVERIFY2(card.startsWith(u"Acme 3D\n"_s) && card.contains(u"Three colours"_s) && card.contains(u"Weight: 1000 g"_s),
             qPrintable(card));
    // Own values start with those of the product
    QTest::mouseClick(board, Qt::LeftButton, {}, board->tileRect(board->extra()).center());
    QCOMPARE(tab->data().kind, osc::tiger::Kind::Standard);
    QCOMPARE(int(tab->data().brand), 1);
    QCOMPARE(tab->data().measure, 1000U);
    QVERIFY(material->isVisibleTo(tab));
}

void TestMainWindow::tigerTagTabWriteAndRead()
{
    connectLoopback();
    feedReader();
    auto *tab = m_window->findChild<TigerTagTab *>();
    auto *brand = tab->findChild<QComboBox *>(u"tigerBrand"_s);
    auto *state = tab->findChild<QLabel *>(u"tigerState"_s);
    auto *write = tab->findChild<QPushButton *>(u"tigerWrite"_s);
    auto *read = tab->findChild<QPushButton *>(u"tigerRead"_s);
    FakeNtag tag = ntagFake("NTAG213", "E1101200", 255, QByteArray(144, '\0'));
    const auto answer = [&] { answerAllLines([&](const QJsonObject &cmd) { return tag.handle(cmd); }); };
    // Incomplete: nothing sent
    write->click();
    QVERIFY(!state->text().isEmpty());
    QVERIFY(m_device->takeWritten().isEmpty());
    // Empty tag
    read->click();
    answer();
    QVERIFY2(logText().contains(u"The tag holds no TigerTag data."_s), qPrintable(logText()));
    brand->setCurrentIndex(brand->findText(u"Acme 3D"_s));
    pickProduct(tab, u"Three colours"_s);
    tab->findChild<QLineEdit *>(u"tigerMessage"_s)->setText(u"Shelf 3"_s);
    write->click();
    answer();
    QVERIFY2(logText().contains(u"TigerTag written and checked."_s), qPrintable(logText()));
    QCOMPARE(tag.data.first(8).toHex().toUpper(), "BC0FCB9700000010"_ba);
    // Read back into another form
    brand->setCurrentIndex(brand->findText(u"Generic"_s));
    tab->findChild<QLineEdit *>(u"tigerMessage"_s)->clear();
    read->click();
    answer();
    QCOMPARE(tab->data().product, 16U);
    QCOMPARE(tab->data().message, std::string("Shelf 3"));
    QVERIFY(state->text().isEmpty());
    // A product the list does not know
    tag.data[4] = 1;
    read->click();
    answer();
    QCOMPARE(tab->data().kind, osc::tiger::Kind::Standard);
    QCOMPARE(tab->data().measure, 1000U);
    QVERIFY(state->text().contains(u"not in the list"_s));
    // Other content: asked first
    tag.data.replace(0, 21, QByteArray::fromHex("0312D1010E5402656E68656C6C6F20776F726C64FE"));
    const QByteArray before = tag.data;
    brand->setCurrentIndex(brand->findText(u"Generic"_s));
    auto *material = tab->findChild<QComboBox *>(u"tigerMaterial"_s);
    material->setCurrentIndex(material->findText(u"PLA"_s));
    answerDialogs({u"Cancel"_s});
    write->click();
    answer();
    QCOMPARE(tag.data, before);
    answerDialogs({u"Overwrite"_s});
    write->click();
    answer();
    QCOMPARE(tag.data.first(4).toHex().toUpper(), "5BF59264"_ba);
    // What the form does not show is kept
    osc::tiger::Data hidden;
    hidden.kind = osc::tiger::Kind::Standard;
    hidden.brand = 4711; // not in the list
    hidden.material = 100;
    hidden.aspect1 = 104;
    hidden.diameter = osc::tiger::Diameter175;
    hidden.color = {1, 2, 3};
    hidden.alpha = 128;
    hidden.measure = hidden.available = 1000;
    hidden.nozzleMin = 200;
    hidden.nozzleMax = 230;
    hidden.tagIndex = 0x12;
    const osc::Bytes bytes = osc::tiger::build(hidden);
    tag.data = QByteArray(bytes.data(), qsizetype(bytes.size()));
    read->click();
    answer();
    write->click();
    answer();
    osc::tiger::Data kept = osc::tiger::parse(tag.data.toStdString());
    QVERIFY(kept.timestamp != 0);
    kept.timestamp = 0;
    QVERIFY(kept == hidden);
    // Another color is opaque, another brand another spool
    QTest::keyClicks(tab->findChild<QLineEdit *>(u"tigerColor1"_s), u"\b4"_s);
    QCOMPARE(int(tab->data().alpha), 255);
    brand->setCurrentIndex(brand->findText(u"Acme 3D"_s));
    QCOMPARE(int(tab->data().tagIndex), 0);
    // With a password: refused, not one write
    tag.auth0 = 4;
    const int writes = tag.writes;
    write->click();
    answer();
    QCOMPARE(tag.writes, writes);
    QVERIFY(logText().contains(u"TigerTag works without a password only. Reset the tag first."_s));
}

// Both tags carry the same time
void TestMainWindow::tigerTagKeepsPair()
{
    connectLoopback();
    feedReader();
    auto *tab = m_window->findChild<TigerTagTab *>();
    osc::tiger::Data twin;
    twin.kind = osc::tiger::Kind::Standard;
    twin.brand = osc::tiger::GenericBrand;
    twin.material = 100;
    twin.aspect1 = 104;
    twin.diameter = osc::tiger::Diameter175;
    twin.color = {1, 2, 3};
    twin.measure = twin.available = 1000;
    twin.nozzleMin = 200;
    twin.nozzleMax = 230;
    twin.timestamp = 800000000;
    twin.tagIndex = 0x12;
    const osc::Bytes bytes = osc::tiger::build(twin);
    FakeNtag tag = ntagFake("NTAG213", "E1101200", 255, QByteArray(144, '\0')), other = tag;
    other.uid = u"04112233445566"_s;
    tag.data.replace(0, qsizetype(bytes.size()), QByteArray(bytes.data(), qsizetype(bytes.size())));
    FakeNtag *on = &tag;
    const auto run = [&](const QString &button) {
        tab->findChild<QPushButton *>(button)->click();
        answerAllLines([&](const QJsonObject &cmd) { return on->handle(cmd); });
        return osc::tiger::parse(on->data.toStdString());
    };
    run(u"tigerRead"_s);
    tab->findChild<QSpinBox *>(u"tigerRemaining"_s)->setValue(400);
    osc::tiger::Data written = run(u"tigerWrite"_s);
    QCOMPARE(written.available, 400U);
    QCOMPARE(written.timestamp, twin.timestamp);
    QCOMPARE(int(written.tagIndex), 0x12);
    // Never read before writing: they stay, too
    tab->findChild<QSpinBox *>(u"tigerRemaining"_s)->setValue(300);
    tag.data.replace(0, qsizetype(bytes.size()), QByteArray(bytes.data(), qsizetype(bytes.size())));
    written = run(u"tigerWrite"_s);
    QCOMPARE(written.available, 300U);
    QCOMPARE(written.timestamp, twin.timestamp);
    tab->findChild<QSpinBox *>(u"tigerRemaining"_s)->setValue(400);
    // Another tag is no half of this pair
    on = &other;
    written = run(u"tigerWrite"_s);
    QCOMPARE(written.available, 400U);
    QVERIFY(written.timestamp > twin.timestamp);
    QCOMPARE(int(written.tagIndex), 0);
    // Nor is another filament on the same tag
    on = &tag;
    tab->findChild<QLineEdit *>(u"tigerColor1"_s)->setText(u"040506"_s);
    written = run(u"tigerWrite"_s);
    QCOMPARE(int(written.color[0]), 4);
    QVERIFY(written.timestamp > twin.timestamp);
    QCOMPARE(int(written.tagIndex), 0);
    m_window->connection()->close();
}

void TestMainWindow::tigerTagTabUpdate()
{
    auto *tab = m_window->findChild<TigerTagTab *>();
    auto *db = m_window->findChild<TigerTagDb *>();
    // A weight alone is no blank form
    auto *weight = tab->findChild<QSpinBox *>(u"tigerWeight"_s);
    auto *state = tab->findChild<QLabel *>(u"tigerState"_s);
    QVERIFY(state->text().isEmpty());
    weight->setValue(500);
    QVERIFY2(state->text().contains(u"Choose a material."_s), qPrintable(state->text()));
    QVERIFY(db->load());
    QCOMPARE(weight->value(), 500);
    QVERIFY2(state->text().contains(u"Choose a material."_s), qPrintable(state->text()));
    weight->setValue(0);
    QVERIFY(state->text().isEmpty());
    // New data leaves a color half typed
    auto *color = tab->findChild<QLineEdit *>(u"tigerColor1"_s);
    auto *material = tab->findChild<QComboBox *>(u"tigerMaterial"_s);
    material->setCurrentIndex(material->findText(u"PLA"_s));
    color->setText(u"12"_s);
    QVERIFY(state->text().contains(u"6 hex digits"_s));
    QVERIFY(db->load());
    QCOMPARE(color->text(), u"12"_s);
    QVERIFY(state->text().contains(u"6 hex digits"_s));
    // Stopped or failed: the lists stay
    FakeOriginals web;
    fillProjects(&web);
    web.git[Kind::TigerTag].files["database/id_brand.json"].replace("Acme  3D", "Acme Two");
    web.setDate(Kind::TigerTag, u"2026-12-09T00:00:00Z"_s);
    web.mute = QString::fromLatin1(FakeProjects::repository(Kind::TigerTag)) + u"/git-upload-pack"_s;
    qputenv("OMNISPOOL_PROJECTS_URL", web.url().toUtf8());
    const auto restore = qScopeGuard([] { qputenv("OMNISPOOL_PROJECTS_URL", "http://127.0.0.1:9/"); });
    auto *brand = tab->findChild<QComboBox *>(u"tigerBrand"_s);
    const auto isOld = [&] {
        return brand->findText(u"Acme 3D"_s) >= 0 && brand->findText(u"Acme Two"_s) < 0
               && db->date() == u"2026-01-02"_s && color->text() == u"12"_s;
    };
    DatabasesPage shown(m_window);
    shown.load->click();
    QTRY_VERIFY(web.requests.contains(web.mute));
    shown.cancel->click();
    QVERIFY(shown.load->isEnabled() && isOld());
    web.mute.clear();
    web.status = 500;
    shown.load->click();
    QTRY_VERIFY(shown.load->isEnabled());
    QCOMPARE(shown.status(), u"OpenSpool: Download failed: HTTP 500"_s);
    QVERIFY(isOld());
    // Whole: they follow, what is typed stays
    web.status = 200;
    shown.load->click();
    QTRY_VERIFY(shown.load->isEnabled());
    QCOMPARE(shown.status(), u"Databases loaded: TigerTag"_s);
    QVERIFY(brand->findText(u"Acme Two"_s) >= 0 && brand->findText(u"Acme 3D"_s) < 0);
    QCOMPARE(color->text(), u"12"_s);
    QCOMPARE(material->currentText(), u"PLA"_s);
    QCOMPARE(db->date(), u"2026-12-09"_s);
}

// The user enters it
void TestMainWindow::productWithoutColorCode()
{
    const QString told = u"Enter the color code for Nameless yourself: the list has none."_s;
    auto *tab = m_window->findChild<OpenPrintTagTab *>();
    auto *name = tab->findChild<QComboBox *>(u"optName"_s);
    auto *color = tab->findChild<QLineEdit *>(u"optColor"_s);
    tab->findChild<QComboBox *>(u"optBrand"_s)->setCurrentText(u"Acme"_s);
    tab->findChild<QComboBox *>(u"optDbMaterial"_s)->setCurrentText(u"PEEK"_s);
    // Not the code of the product before
    pick(name, u"Hot"_s);
    QCOMPARE(color->text(), u"AA5500"_s);
    QVERIFY(dialogDuring([&] { pick(name, u"Nameless"_s); }, {}).isEmpty());
    QCOMPARE(color->text(), QString());
    QVERIFY(!name->itemData(name->currentIndex(), Qt::DecorationRole).isValid());
    QCOMPARE(logText().count(told), 1);
    // A typed one stays, unasked
    color->setText(u"FEFEFE"_s);
    QVERIFY(namesDuring([&] { emit color->editingFinished(); }, {u"X"_s}).isEmpty());
    QVERIFY(dialogDuring([&] { pick(name, u"Clear"_s); pick(name, u"Nameless"_s); }, {}).isEmpty());
    QCOMPARE(color->text(), u"FEFEFE"_s);
    QCOMPARE(logText().count(told), 1);
    // That of a tag: only its own color
    const auto read = [tab](const QString &name) {
        tab->setFields({{u"material_class"_s, u"FFF"_s}, {u"brand_name"_s, u"Acme"_s}, {u"material_name"_s, name},
                        {u"primary_color"_s, u"#ff0000ff"_s}}, {});
        tab->findChild<FilamentChecks *>()->checkRead();
        tab->findChild<QComboBox *>(u"optDbMaterial"_s)->setCurrentText(u"PEEK"_s);
    };
    read(u"Red one"_s);
    QCOMPARE(color->text(), u"FF0000FF"_s);
    QVERIFY(dialogDuring([&] { pick(name, u"Nameless"_s); }, {}).isEmpty());
    QCOMPARE(color->text(), QString());
    QCOMPARE(logText().count(told), 2);
    read(u"Nameless"_s);
    QVERIFY(dialogDuring([&] { pick(name, u"Nameless"_s); }, {}).isEmpty());
    QCOMPARE(color->text(), u"FF0000FF"_s);
    QCOMPARE(logText().count(told), 2);
    // The check before writing clears it, too
    connectReader();
    color->clear();
    pick(name, u"Hot"_s);
    name->setEditText(u"Nameless"_s);
    m_device->takeWritten();
    tab->findChild<QPushButton *>(u"optWrite"_s)->click();
    QCOMPARE(color->text(), QString());
    QVERIFY(m_device->takeWritten().isEmpty());
}

void TestMainWindow::databasesOpens()
{
    DatabasesPage shown(m_window);
    const QString old = u"Database of 02/01/2026"_s, newer = u"Database of 03/12/2026"_s;
    QCOMPARE(shown.dates(), (QStringList{newer, newer, old, old}));
    QVERIFY(shown.load->isEnabled() && !shown.send->isEnabled());
    QCOMPARE(shown.send->toolTip(), u"Connect a display with current firmware first."_s);
    QVERIFY(shown.bar->isHidden() && shown.cancel->isHidden());
    const QStringList missing{u"filamentDbMissing"_s, u"optDbMissing"_s, u"tigerDbMissing"_s, u"bambuDbMissing"_s};
    for (const QString &name : missing)
        QVERIFY2(child<QWidget>(name)->isHidden(), qPrintable(name));
    // A reader without screen takes none
    connectReader();
    QVERIFY(!shown.send->isEnabled());
    // Missing ones
    QVERIFY(QFile::remove(QDir(m_shippedDir).filePath(u"bambu.index"_s)));
    m_window->findChild<Databases *>()->load(Kind::Bambu);
    QCOMPARE(shown.dates().last(), u"Database not loaded"_s);
    for (const QString &name : missing)
        QCOMPARE(child<QWidget>(name)->isHidden(), name != missing.last());
    QCOMPARE(child<QComboBox>(u"bambuMaterial"_s)->count(), 0);
}

// Off: no page, its database is left alone
void TestMainWindow::usedTags()
{
    FakeOriginals web;
    changeProjects(&web);
    qputenv("OMNISPOOL_PROJECTS_URL", web.url().toUtf8());
    const auto restore = qScopeGuard([] { qputenv("OMNISPOOL_PROJECTS_URL", "http://127.0.0.1:9/"); });
    DatabasesPage shown(m_window);
    auto *bar = child<SideBar>(u"sideBar"_s);
    const auto use = [this](const QString &id) { return child<QCheckBox>(u"useTag_"_s + id); };
    const std::pair<QString, MainWindow::Page> tags[] = {{u"spoolman"_s, MainWindow::Page::Spoolman},
                                                         {u"openspool"_s, MainWindow::Page::OpenSpool},
                                                         {u"openprinttag"_s, MainWindow::Page::OpenPrintTag},
                                                         {u"tigertag"_s, MainWindow::Page::TigerTag},
                                                         {u"bambu"_s, MainWindow::Page::BambuLab}};
    for (const auto &[id, page] : tags) {
        QVERIFY2(use(id)->isChecked() && bar->isPageVisible(int(page)), qPrintable(id));
        QCOMPARE(use(id)->accessibleName(), bar->findChild<QButtonGroup *>()->button(int(page))->text());
        use(id)->click();
        QVERIFY2(!use(id)->isChecked() && !bar->isPageVisible(int(page)), qPrintable(id));
        QCOMPARE(bar->current(), int(MainWindow::Page::Settings));
    }
    // None left: nothing to load, no server
    QVERIFY(!shown.load->isEnabled());
    QVERIFY(child<QPushButton>(u"spoolmanChange"_s)->parentWidget()->isHidden());
    QVERIFY(child<QPushButton>(u"spoolmanSend"_s)->isHidden());
    use(u"openspool"_s)->click();
    use(u"tigertag"_s)->click();
    QVERIFY(shown.load->isEnabled());
    shown.load->click();
    QTRY_VERIFY(shown.load->isEnabled());
    QCOMPARE(shown.status(), u"Databases loaded: OpenSpool, TigerTag"_s);
    for (const Kind kind : {Kind::OpenPrintTag, Kind::Bambu}) {
        const QString repository = QString::fromLatin1(FakeProjects::repository(kind));
        for (const QString &request : web.requests)
            QVERIFY2(!request.contains(repository), qPrintable(request));
    }
    QCOMPARE(changedLists(), (QStringList{u"Spool"_s, u"Gamma"_s}));

    // The next start: the first page in use
    delete m_window;
    m_window = new MainWindow;
    m_device = new LoopbackDevice(m_window);
    bar = child<SideBar>(u"sideBar"_s);
    QCOMPARE(bar->pages(), (QList<int>{int(MainWindow::Page::OpenSpool), int(MainWindow::Page::TigerTag),
                                       int(MainWindow::Page::Tools), int(MainWindow::Page::Settings),
                                       int(MainWindow::Page::Reader)}));
    QCOMPARE(bar->current(), int(MainWindow::Page::OpenSpool));
    // Not read at the start, read when wanted
    QCOMPARE(child<QComboBox>(u"optBrand"_s)->count(), 0);
    QCOMPARE(DatabasesPage(m_window).dates().at(1), u"Database of 03/12/2026"_s);
    QVERIFY(dialogDuring([&] { use(u"openprinttag"_s)->click(); }, {}).isEmpty());
    QVERIFY(child<QComboBox>(u"optBrand"_s)->count() > 0);
    QVERIFY(bar->isPageVisible(int(MainWindow::Page::OpenPrintTag)));
}

// Turned on later without a database: asks first
void TestMainWindow::usedTagAsksToLoad()
{
    FakeOriginals web;
    fillProjects(&web);
    qputenv("OMNISPOOL_PROJECTS_URL", web.url().toUtf8());
    const auto restore = qScopeGuard([] { qputenv("OMNISPOOL_PROJECTS_URL", "http://127.0.0.1:9/"); });
    usedtags::setUsed(u"tigertag"_s, false);
    for (const char *name : {"tigertag.index", "tigertag.data"})
        QVERIFY(QFile::remove(QDir(m_shippedDir).filePath(QLatin1StringView(name))));
    delete m_window;
    m_window = new MainWindow;
    m_device = new LoopbackDevice(m_window);
    DatabasesPage shown(m_window);
    auto *use = child<QCheckBox>(u"useTag_tigertag"_s);
    QCOMPARE(shown.dates().at(2), u"Database not loaded"_s);
    const auto turnOn = [use] { use->click(); };
    QCOMPARE(dialogDuring(turnOn, u"Cancel"_s), u"The database of TigerTag is not loaded yet."_s);
    QVERIFY(use->isChecked() && web.requests.isEmpty() && shown.load->isEnabled());
    // Its page offers it, too
    QVERIFY(!child<QWidget>(u"tigerDbMissing"_s)->isHidden());
    use->click();
    QCOMPARE(dialogDuring(turnOn, u"Load"_s), u"The database of TigerTag is not loaded yet."_s);
    QVERIFY(!shown.bar->isHidden() && !shown.cancel->isHidden());
    QTRY_VERIFY(shown.load->isEnabled());
    QCOMPARE(shown.status(), u"Databases loaded: TigerTag"_s);
    QCOMPARE(shown.dates().at(2), u"Database of 02/01/2026"_s);
    QVERIFY(child<QWidget>(u"tigerDbMissing"_s)->isHidden());
    QVERIFY(child<QComboBox>(u"tigerBrand"_s)->count() > 0);
    // There already: no question
    use->click();
    QVERIFY(dialogDuring(turnOn, {}).isEmpty());
}

// The button on a tag page
void TestMainWindow::missingDatabaseLoads()
{
    FakeOriginals web;
    fillProjects(&web);
    qputenv("OMNISPOOL_PROJECTS_URL", web.url().toUtf8());
    const auto restore = qScopeGuard([] { qputenv("OMNISPOOL_PROJECTS_URL", "http://127.0.0.1:9/"); });
    QVERIFY(QDir(m_shippedDir).removeRecursively());
    delete m_window;
    m_window = new MainWindow;
    m_device = new LoopbackDevice(m_window);
    web.mute = QString::fromLatin1(FakeProjects::repository(Kind::OpenSpool)) + u"/tar.gz/refs/heads/main"_s;
    DatabasesPage shown(m_window);
    child<QPushButton>(u"filamentDbLoad"_s)->click();
    QTRY_VERIFY2(web.requests.contains(web.mute), qPrintable(web.requests.join(u' ')));
    // One after the other
    child<QPushButton>(u"bambuDbLoad"_s)->click();
    child<QPushButton>(u"bambuDbLoad"_s)->click();
    shown.cancel->click(); // ends both
    QTRY_VERIFY(shown.load->isEnabled());
    QCOMPARE(shown.status(), u"Cancelled."_s);
    web.mute.clear();
    child<QPushButton>(u"filamentDbLoad"_s)->click();
    child<QPushButton>(u"bambuDbLoad"_s)->click();
    QTRY_COMPARE(shown.status(), u"Databases loaded: Bambu Lab"_s);
    QCOMPARE(shown.dates(), (QStringList{u"Database of 03/12/2026"_s, u"Database not loaded"_s, u"Database not loaded"_s,
                                         u"Database of 02/01/2026"_s}));
    child<QPushButton>(u"optDbLoad"_s)->click();
    QTRY_COMPARE(shown.status(), u"Databases loaded: OpenPrintTag"_s);
    child<QPushButton>(u"tigerDbLoad"_s)->click();
    QTRY_COMPARE(shown.status(), u"Databases loaded: TigerTag"_s);
}

// What a tag says stays during a download
void TestMainWindow::downloadBesideReader()
{
    FakeOriginals web;
    fillProjects(&web);
    qputenv("OMNISPOOL_PROJECTS_URL", web.url().toUtf8());
    const auto restore = qScopeGuard([] { qputenv("OMNISPOOL_PROJECTS_URL", "http://127.0.0.1:9/"); });
    web.setDate(Kind::Bambu, u"2026-12-09T00:00:00Z"_s);
    web.mute = QString::fromLatin1(FakeProjects::repository(Kind::Bambu)) + u"/git-upload-pack"_s;
    connectReader();
    DatabasesPage shown(m_window);
    shown.load->click();
    QTRY_VERIFY(web.requests.contains(web.mute));
    child<QPushButton>(u"openSpoolRead"_s)->click();
    QVERIFY(shown.bar->isHidden() && shown.cancel->isHidden());
    QVERIFY2(shown.status().contains(u"on the reader"_s), qPrintable(shown.status()));
    noTag();
    const QString result = shown.status();
    QVERIFY(!result.startsWith(u"Loading"_s));
    QTRY_VERIFY(!shown.cancel->isHidden() && !shown.bar->isHidden());
    QCOMPARE(shown.status(), result);
    shown.cancel->click();
    QTRY_VERIFY(shown.load->isEnabled());
}

// The next download hides no failure before it
void TestMainWindow::queuedDownloads()
{
    FakeOriginals web;
    fillProjects(&web);
    qputenv("OMNISPOOL_PROJECTS_URL", web.url().toUtf8());
    const auto restore = qScopeGuard([] { qputenv("OMNISPOOL_PROJECTS_URL", "http://127.0.0.1:9/"); });
    const auto start = [&] {
        for (const QString &folder : {m_shippedDir, m_ownDir})
            QDir(folder).removeRecursively();
        delete m_window;
        m_window = new MainWindow;
        m_device = new LoopbackDevice(m_window);
    };
    const QString first = QString::fromLatin1(FakeProjects::repository(Kind::OpenSpool)) + u"/tar.gz/refs/heads/main"_s;

    // A tag fails during the first
    start();
    web.mute = first;
    connectReader();
    {
        DatabasesPage shown(m_window);
        child<QPushButton>(u"filamentDbLoad"_s)->click();
        QTRY_VERIFY(web.requests.contains(first));
        child<QPushButton>(u"bambuDbLoad"_s)->click();
        child<QPushButton>(u"openSpoolRead"_s)->click();
        noTag();
        const QString failure = shown.status();
        QVERIFY(!failure.startsWith(u"Loading"_s));
        web.answerMuted();
        QTRY_VERIFY(logText().contains(u"Databases loaded: Bambu Lab"_s));
        QVERIFY(logText().contains(u"Databases loaded: OpenSpool"_s));
        QTRY_VERIFY(shown.load->isEnabled() && shown.bar->isHidden());
        QCOMPARE(shown.status(), failure);
    }

    // Sending fails, then a download
    web.mute.clear();
    start();
    FakeDataCard card;
    card.there = false;
    FakeFwReader reader;
    reader.card = &card;
    ReaderDevice device(&reader);
    m_window->connection()->attachDevice(&device);
    device.feed(QJsonDocument(reader.identity("ready")).toJson(QJsonDocument::Compact) + '\n');
    DatabasesPage shown(m_window);
    QTRY_VERIFY(shown.send->isEnabled());
    shown.send->click();
    child<QPushButton>(u"bambuDbLoad"_s)->click();
    QTRY_VERIFY(logText().contains(u"Databases loaded: Bambu Lab"_s));
    QTRY_VERIFY(shown.load->isEnabled() && shown.bar->isHidden());
    QVERIFY2(shown.status().contains(u"microSD"_s), qPrintable(shown.status()));
    delete m_window; // before its device
    m_window = nullptr;
}

// The list belongs to the server entered now
void TestMainWindow::otherServerMeanwhile()
{
    FakeSpoolman slow, fake;
    QVERIFY(slow.isListening() && fake.isListening());
    DatabasesPage shown(m_window);
    auto *dialog = child<QDialog>(u"spoolmanServerDialog"_s);
    auto *address = child<QLineEdit>(u"spoolmanUrl"_s);
    auto *table = child<QTableWidget>(u"spoolTable"_s);
    const auto enter = [&](const FakeSpoolman &server) {
        child<QPushButton>(u"spoolmanChange"_s)->click();
        address->setText(server.url());
        dialog->reject();
    };
    // Never answered: dropped with the time limit
    slow.hang();
    enter(slow);
    QTRY_COMPARE(slow.requests.size(), 1);
    fake.reply(200, R"({"version":"0.27.1"})");
    fake.reply(200, R"([{"id":3,"archived":false,"remaining_weight":500,"filament":{"id":1,"name":"Sky","material":"PLA"}}])");
    enter(fake);
    QVERIFY(fake.requests.isEmpty());
    QTRY_COMPARE_WITH_TIMEOUT(table->rowCount(), 1, 15000);
    QCOMPARE(fake.requests.size(), 2);
    // Another server: its spools have other numbers
    slow.hang();
    enter(slow);
    QCOMPARE(table->rowCount(), 0);
}

void TestMainWindow::spoolmanServer()
{
    FakeSpoolman fake;
    QVERIFY(fake.isListening());
    DatabasesPage shown(m_window);
    auto *dialog = child<QDialog>(u"spoolmanServerDialog"_s);
    auto *address = child<QLineEdit>(u"spoolmanUrl"_s);
    auto *told = child<ui::ElidedLabel>(u"spoolmanServer"_s);
    QCOMPARE(told->fullText(), u"Not entered yet"_s);
    for (const auto &[button, path] : {std::pair{u"spoolmanEnterServer"_s, QString()}, std::pair{u"spoolmanChange"_s, u"/base"_s}}) {
        child<QPushButton>(button)->click();
        QVERIFY(dialog->isVisible());
        fake.requests.clear();
        fake.reply(200, R"({"version":"0.27.1"})");
        fake.reply(200, "[]");
        address->setText(fake.url(path));
        dialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Close)->click();
        QVERIFY(!dialog->isVisible());
        QCOMPARE(told->fullText(), fake.url(path));
        QCOMPARE(QSettings().value(SpoolmanLink::urlKey()).toString(), fake.url(path));
        QTRY_COMPARE(fake.requests.size(), 2);
        QVERIFY2(fake.lines().last().startsWith("GET " + path.toLatin1() + "/api/v1/spool"), fake.lines().last().constData());
        QTRY_VERIFY(child<QPushButton>(u"spoolmanRefresh"_s)->isEnabled());
    }
    // Emptied: nothing is asked for
    fake.requests.clear();
    child<QPushButton>(u"spoolmanChange"_s)->click();
    address->clear();
    dialog->reject();
    QCOMPARE(told->fullText(), u"Not entered yet"_s);
    QCoreApplication::processEvents();
    QVERIFY(fake.requests.isEmpty());
    // Back to the one before
    fake.reply(200, "[]");
    child<QPushButton>(u"spoolmanChange"_s)->click();
    address->setText(fake.url(u"/base"_s));
    dialog->reject();
    QCOMPARE(told->fullText(), fake.url(u"/base"_s));
    // One without an answer, then none
    for (const QString &text : {u"http://127.0.0.1:9"_s, QString()}) {
        child<QPushButton>(u"spoolmanChange"_s)->click();
        address->setText(text);
        dialog->reject();
        QCOMPARE(told->fullText(), text.isEmpty() ? u"Not entered yet"_s : text);
    }
    child<QPushButton>(u"spoolmanEnterServer"_s)->click();
    address->setText(u"http://127.0.0.1:9"_s);
    dialog->reject();
    child<QPushButton>(u"spoolmanChange"_s)->click();
    address->clear();
    dialog->reject();
    QCOMPARE(told->fullText(), u"Not entered yet"_s);
}

void TestMainWindow::spoolmanPageWidth_data()
{
    fitsFullHd_data();
}

// Never the page that makes the window wider
void TestMainWindow::spoolmanPageWidth()
{
    QFETCH(bool, german);
    QTranslator translator;
    if (german) {
        QVERIFY(translator.load(QDir(QStringLiteral(OMNISPOOL_QM_DIR)).filePath(u"OmniSpool_de.qm"_s)));
        QCoreApplication::installTranslator(&translator);
        delete m_window;
        m_window = new MainWindow;
    }
    m_window->show();
    auto *pages = child<QStackedWidget>(u"pages"_s);
    int widest = 0;
    for (int page = 1; page < pages->count(); ++page) {
        m_window->showPage(MainWindow::Page(page));
        settle();
        widest = qMax(widest, pages->currentWidget()->minimumSizeHint().width());
    }
    FakeSpoolman fake;
    fake.reply(200, R"({"version":"0.27.1"})");
    fake.reply(200, R"([{"id":3,"location":")" + QByteArray(64, 'W') + R"(","remaining_weight":500,"filament":{"id":1,)"
                    + R"("name":"Sky","material":"PLA"}}])");
    child<QLineEdit>(u"spoolmanUrl"_s)->setText(fake.url());
    m_window->showPage(MainWindow::Page::Spoolman);
    settle();
    const int least = m_window->minimumSizeHint().width();
    auto *table = child<QTableWidget>(u"spoolTable"_s);
    QTRY_COMPARE(table->rowCount(), 1);
    for (const bool chosen : {false, true}) {
        if (chosen)
            table->selectRow(0);
        settle();
        const int width = pages->currentWidget()->minimumSizeHint().width();
        QVERIFY2(width <= widest, qPrintable(u"%1 of %2"_s.arg(width).arg(widest)));
        QCOMPARE(m_window->minimumSizeHint().width(), least);
        m_window->resize(1, 1);
        settle();
        const QString cut = cutText(pages->currentWidget());
        QVERIFY2(cut.isEmpty(), qPrintable(cut));
    }
    QVERIFY(child<QPushButton>(u"spoolmanLocation"_s)->isVisible());
}

namespace {

// 640 of 1000 g left
const QByteArray ToWrite = R"({"id":14,"archived":false,"initial_weight":1000,"remaining_weight":640,"spool_weight":193,)"
                           R"("filament":{"id":2,"name":"Basic Black","material":"PLA+","diameter":1.75,"density":1.24,)"
                           R"("vendor":{"id":1,"name":"Acme"}},"tags":[]})"_ba;

SpoolmanSpool spoolOf(const QByteArray &json)
{
    std::vector<osc::spoolman::Spool> list;
    SpoolmanClient::parser().spools(corebridge::toBytes('[' + json + ']'), &list);
    return list.size() == 1 ? SpoolmanClient::fromCore(list).first() : SpoolmanSpool();
}

} // namespace

void TestMainWindow::spoolToTag_data()
{
    QTest::addColumn<QString>("kind");
    QTest::addColumn<MainWindow::Page>("page");
    QTest::addColumn<QString>("write");
    QTest::addColumn<QByteArray>("uid");
    QTest::newRow("OpenSpool") << u"OpenSpool"_s << MainWindow::Page::OpenSpool << u"openSpoolWrite"_s << "04AABBCCDDEEFF"_ba;
    QTest::newRow("OpenPrintTag") << u"OpenPrintTag"_s << MainWindow::Page::OpenPrintTag << u"optWrite"_s
                                  << "E0040108662F6FBC"_ba;
    QTest::newRow("TigerTag") << u"TigerTag"_s << MainWindow::Page::TigerTag << u"tigerWrite"_s << "04AABBCCDDEEFF"_ba;
}

// Choose, write, linked, back to the list
void TestMainWindow::spoolToTag()
{
    QFETCH(QString, kind);
    QFETCH(MainWindow::Page, page);
    QFETCH(QString, write);
    QFETCH(QByteArray, uid);
    FakeSpoolman fake;
    QVERIFY(fake.isListening());
    fake.reply(200, R"({"version":"0.27.1"})");
    fake.reply(200, '[' + ToWrite + ']');
    child<QLineEdit>(u"spoolmanUrl"_s)->setText(fake.url());
    m_window->show();
    m_window->showPage(MainWindow::Page::Spoolman);
    child<QPushButton>(u"spoolmanRefresh"_s)->click();
    auto *table = child<QTableWidget>(u"spoolTable"_s);
    QTRY_COMPARE(table->rowCount(), 1);
    QTRY_VERIFY(child<QPushButton>(u"spoolmanRefresh"_s)->isEnabled());
    // Needs a spool, no reader
    auto *offer = child<QPushButton>(u"spoolmanWrite"_s);
    QVERIFY(!offer->isEnabled());
    QCOMPARE(offer->toolTip(), u"Select a spool in the list first."_s);
    table->selectRow(0);
    QVERIFY(offer->isEnabled());
    offer->click();
    auto *menu = child<QMenu>(u"spoolWriteMenu"_s);
    QVERIFY(menu && menu->isVisible());
    QStringList kinds;
    for (const QAction *a : menu->actions())
        kinds << a->text();
    QCOMPARE(kinds, (QStringList{u"OpenSpool"_s, u"OpenPrintTag"_s, u"TigerTag"_s}));
    menu->actions().at(kinds.indexOf(kind))->trigger();
    menu->close();
    auto *pages = child<QStackedWidget>(u"pages"_s);
    QCOMPARE(pages->currentIndex(), int(page));
    auto *banner = pages->currentWidget()->findChild<SpoolBanner *>();
    QVERIFY(banner->isVisible());
    QCOMPARE(banner->spool(), 14);
    QCOMPARE(banner->findChild<QLabel *>()->text(), u"For spool 14. The tag is linked to it after writing."_s);
    settle();
    QVERIFY(!banner->visibleRegion().isEmpty()); // not scrolled away

    // Values of the spool, gaps from the database
    auto tag = fake::slix2();
    FakeReaderV readerV({tag});
    FakeNtag ntag = ntagFake("NTAG215", "E1103E00", 255, QByteArray(504, '\0'));
    const bool nfcV = page == MainWindow::Page::OpenPrintTag;
    connectLoopback();
    if (nfcV) {
        QJsonObject ready = QJsonDocument::fromJson(FakeReaderV::identity()).object();
        ready.insert(u"status"_s, u"ready"_s);
        m_device->feed(QJsonDocument(ready).toJson(QJsonDocument::Compact) + '\n');
    } else {
        feedReader();
    }
    const auto answer = [&] {
        answerAllLines([&](const QJsonObject &cmd) { return nfcV ? readerV.handle(cmd) : ntag.handle(cmd); });
    };
    answer();
    const QString card = pages->currentWidget()->findChild<SpoolCard *>()->text();
    if (nfcV) {
        const opt::Request r = child<OpenPrintTagTab>({})->request();
        QVERIFY(r.clear);
        QCOMPARE(r.aux, (QJsonObject{{u"consumed_weight"_s, 360}}));
        QCOMPARE(r.main.value(u"empty_container_weight"_s), QJsonValue(193));
        QCOMPARE(r.main.value(u"density"_s), QJsonValue(1.24));
        QCOMPARE(r.main.value(u"material_type"_s), QJsonValue(u"PLA"_s));
        QVERIFY2(card.contains(u"Weight: 640 of 1000 g"_s), qPrintable(card));
        QCOMPARE(child<QComboBox>(u"optDbMaterial"_s)->currentText(), u"PLA+"_s);
    } else if (page == MainWindow::Page::OpenSpool) {
        const OpenSpoolData d = child<OpenSpoolTab>({})->data();
        QCOMPARE(d.brand + u'|' + d.material + u'|' + d.type + u'|' + d.colorName, u"Acme|PLA+|PLA|Basic Black"_s);
        QCOMPARE(d.colorHex, u"000000"_s); // the server gave none
        QCOMPARE(d.weight + u'|' + d.diameter, u"1000|1.75"_s);
        QVERIFY(d.minTemp > 0 && d.maxTemp >= d.minTemp);
    } else {
        const tigertag::Data d = child<TigerTagTab>({})->data();
        QCOMPARE(d.measure, 1000U);
        QCOMPARE(d.available, 640U);
        QVERIFY(child<QLineEdit>(u"tigerColor1"_s)->text().isEmpty()); // not black: asked for
        child<QLineEdit>(u"tigerColor1"_s)->setText(u"FF0000"_s);
        child<QComboBox>(u"tigerMaterial"_s)->setCurrentIndex(0);
    }

    fake.requests.clear();
    fake.reply(200, R"({"version":"0.27.1"})");
    fake.reply(201, "{}");
    fake.reply(200, '[' + QByteArray(ToWrite).replace("\"tags\":[]", "\"tags\":[{\"uid\":\"" + uid + "\"}]") + ']');
    const auto writeTag = [&] {
        child<QPushButton>(write)->click();
        answer();
    };
    writeTag();
    QTRY_COMPARE(fake.requests.size(), 3);
    QCOMPARE(fake.lines(), (QByteArrayList{"GET /api/v1/info"_ba, "POST /api/v1/spool/14/tag"_ba, "GET /api/v1/spool"_ba}));
    QCOMPARE(QJsonDocument::fromJson(fake.requests.at(1).body).object().value(u"uid"_s).toString(), QString::fromLatin1(uid));
    QCOMPARE(pages->currentIndex(), int(MainWindow::Page::Spoolman));
    QTRY_VERIFY(child<QPushButton>(u"spoolmanRefresh"_s)->isEnabled());
    QCOMPARE(table->selectionModel()->selectedRows().value(0).row(), 0);
    QCOMPARE(markIn(m_window->findChild<SpoolmanTab *>()), ui::Outcome::Done); // written and linked
    QVERIFY2(logText().contains(u"Tag %1 linked to spool 14."_s.arg(QString::fromLatin1(uid))), qPrintable(logText()));
    // Only this once
    QCOMPARE(banner->spool(), 0);
    m_window->showPage(page);
    QVERIFY(!banner->isVisible());
    fake.requests.clear();
    if (nfcV)
        dialogsDuring(writeTag, {u"Replace"_s}); // holds data now
    else
        writeTag();
    QTest::qWait(50);
    QVERIFY(fake.requests.isEmpty());
    QCOMPARE(pages->currentIndex(), int(page));

    // And back: enough data for a new spool
    for (const char *answer : {R"({"version":"0.27.1"})", "[]", "[]"})
        fake.reply(200, answer);
    child<QPushButton>(u"spoolmanNew"_s)->click();
    answer();
    QTRY_VERIFY(m_window->findChild<NewSpoolDialog *>());
    auto *made = m_window->findChild<NewSpoolDialog *>();
    QVERIFY(!made->offer().tag.material.empty());
    QCOMPARE(QString::fromStdString(made->offer().uid), QString::fromLatin1(uid));
    made->reject();
}

// The database knows the product's name
void TestMainWindow::newSpoolOfProduct()
{
    auto *tiger = child<TigerTagTab>({});
    auto *brand = child<QComboBox>(u"tigerBrand"_s);
    brand->setCurrentIndex(brand->findText(u"Acme 3D"_s));
    pickProduct(tiger, u"Three colours"_s);
    QCOMPARE(tiger->data().kind, osc::tiger::Kind::Plus);
    const QByteArray content = QByteArray::fromStdString(osc::tiger::build(tiger->data()));
    FakeNtag tag = ntagFake("NTAG215", "E1103E00", 255, content.leftJustified(504, '\0'));
    FakeSpoolman fake;
    QVERIFY(fake.isListening());
    for (const char *answer : {R"({"version":"0.27.1"})", "[]", "[]"})
        fake.reply(200, answer);
    child<QLineEdit>(u"spoolmanUrl"_s)->setText(fake.url());
    connectLoopback();
    feedReader();
    child<QPushButton>(u"spoolmanNew"_s)->click();
    answerAllLines([&tag](const QJsonObject &cmd) { return tag.handle(cmd); });
    QTRY_VERIFY(m_window->findChild<NewSpoolDialog *>());
    auto *dialog = m_window->findChild<NewSpoolDialog *>();
    QCOMPARE(QString::fromStdString(dialog->offer().tag.brand), u"Acme 3D"_s);
    QCOMPARE(QString::fromStdString(dialog->offer().tag.color), u"Three colours"_s);
    dialog->reject();
}

// The mark belongs to the spool before
void TestMainWindow::spoolMarkStartsOver()
{
    using ui::Outcome;
    const SpoolmanSpool spool = spoolOf(ToWrite);
    const auto check = [&](auto *tab) {
        tab->fillFrom(spool);
        auto *card = tab->template findChild<SpoolCard *>();
        card->beginAction();
        card->setOutcome(Outcome::Done);
        QCOMPARE(markIn(tab), Outcome::Done);
        tab->fillFrom(spool); // the next one, same filament
        QCOMPARE(markIn(tab), Outcome::None);
        card->setOutcome(Outcome::Failed); // late
        QCOMPARE(markIn(tab), Outcome::None);
    };
    check(child<OpenSpoolTab>({}));
    check(child<OpenPrintTagTab>({}));
    check(child<TigerTagTab>({}));
}

// The server changes while something runs
void TestMainWindow::spoolOfFormerServer()
{
    using ui::Outcome;
    FakeSpoolman old, other;
    QVERIFY(old.isListening() && other.isListening());
    auto *tab = child<SpoolmanTab>({});
    auto *table = child<QTableWidget>(u"spoolTable"_s);
    auto *refresh = child<QPushButton>(u"spoolmanRefresh"_s);
    QSignalSpy finished(tab, &SpoolmanTab::finished);
    const auto changeTo = [&](const FakeSpoolman &server) {
        child<QDialog>(u"spoolmanServerDialog"_s)->open();
        child<QLineEdit>(u"spoolmanUrl"_s)->setText(server.url());
        child<QDialog>(u"spoolmanServerDialog"_s)->reject();
    };
    const auto listed = [&](FakeSpoolman *server) {
        server->reply(200, R"({"version":"0.27.1"})");
        server->reply(200, '[' + ToWrite + ']');
    };
    connectLoopback();
    feedReader();
    m_window->show();
    m_window->showPage(MainWindow::Page::Spoolman);
    listed(&old);
    changeTo(old);
    QTRY_COMPARE(table->rowCount(), 1);
    QTRY_VERIFY(refresh->isEnabled());
    // The reader still waits for the tag
    table->selectRow(0);
    child<QPushButton>(u"spoolmanLink"_s)->click();
    listed(&other);
    changeTo(other);
    QTRY_COMPARE(table->rowCount(), 1);
    QTRY_VERIFY(refresh->isEnabled());
    table->selectRow(0);
    FakeNtag tag = ntagFake("NTAG215", "E1103E00", 255, QByteArray(504, '\0'));
    answerAllLines([&tag](const QJsonObject &cmd) { return tag.handle(cmd); });
    QTRY_COMPARE(finished.count(), 1);
    QCOMPARE(finished.takeFirst(), QVariantList{false});
    QTest::qWait(50);
    QCOMPARE(other.requests.size(), 2);
    QCOMPARE(markIn(tab), Outcome::None);
    // A late failure of the former server
    other.hang();
    tab->linkWritten(14, u"04AABBCCDDEEFF"_s);
    QTRY_COMPARE(other.requests.size(), 3);
    listed(&old);
    changeTo(old);
    QCOMPARE(table->rowCount(), 0);
    other.dropAll();
    QTRY_COMPARE(table->rowCount(), 1);
    QTRY_VERIFY(refresh->isEnabled());
    table->selectRow(0);
    QCOMPARE(markIn(tab), Outcome::None);
    for (const QByteArray &line : old.lines())
        QVERIFY2(!line.startsWith("POST"), line.constData());
}

// Given up, or the form holds another tag
void TestMainWindow::spoolToTagEnds()
{
    const QList<SpoolmanSpool> spools{spoolOf(ToWrite)};
    connectLoopback();
    feedReader();
    m_window->show();
    m_window->showPage(MainWindow::Page::OpenSpool);
    auto *tab = child<OpenSpoolTab>({});
    auto *banner = tab->findChild<SpoolBanner *>();
    QSignalSpy written(tab, &OpenSpoolTab::written);
    QVERIFY(!banner->isVisible());
    tab->fillFrom(spools.first());
    QVERIFY(banner->isVisible());
    // The cross: the values stay
    tab->findChild<QPushButton *>(u"spoolBannerClose"_s)->click();
    QVERIFY(!banner->isVisible());
    QCOMPARE(tab->data().colorName, u"Basic Black"_s);
    FakeNtag ntag = ntagFake("NTAG215", "E1103E00", 255, QByteArray(504, '\0'));
    const auto answer = [&] { answerAllLines([&](const QJsonObject &cmd) { return ntag.handle(cmd); }); };
    child<QPushButton>(u"openSpoolWrite"_s)->click();
    answer();
    QVERIFY2(logText().contains(u"OpenSpool data written."_s), qPrintable(logText()));
    QCOMPARE(written.count(), 0);
    // Reading fills in another one
    tab->fillFrom(spools.first());
    child<QPushButton>(u"openSpoolRead"_s)->click();
    answer();
    QCOMPARE(banner->spool(), 0);
    // A write that failed keeps it
    tab->fillFrom(spools.first());
    child<QPushButton>(u"openSpoolWrite"_s)->click();
    answerAllLines([](const QJsonObject &) { return QJsonObject{{u"status"_s, u"error"_s}, {u"code"_s, u"no_card"_s}}; });
    QCOMPARE(banner->spool(), 14);
    QCOMPARE(written.count(), 0);
    // The same server keeps it, another does not
    child<QDialog>(u"spoolmanServerDialog"_s)->open();
    child<QDialog>(u"spoolmanServerDialog"_s)->reject();
    QCOMPARE(banner->spool(), 14);
    child<QDialog>(u"spoolmanServerDialog"_s)->open();
    child<QLineEdit>(u"spoolmanUrl"_s)->setText(u"http://127.0.0.1:9"_s);
    child<QDialog>(u"spoolmanServerDialog"_s)->reject();
    QCOMPARE(banner->spool(), 0);
}

void TestMainWindow::spoolToTagNames_data()
{
    QTest::addColumn<QByteArray>("brand");
    QTest::addColumn<QByteArray>("material");
    QTest::addColumn<QByteArray>("name");
    QTest::addColumn<bool>("found");
    QTest::newRow("as listed") << "Acme"_ba << "PLA+"_ba << "Basic Black"_ba << true;
    QTest::newRow("capitals") << "ACME"_ba << "pla+"_ba << "basic black"_ba << true;
    QTest::newRow("accent") << "Acm\u00e9"_ba << "PLA+"_ba << "Basic Black"_ba << true;
    QTest::newRow("another name") << "Acme"_ba << "PLA+"_ba << "Black"_ba << false;
    QTest::newRow("another material") << "Acme"_ba << "PETG"_ba << "Basic Black"_ba << false;
    QTest::newRow("no material") << "Acme"_ba << ""_ba << "Basic Black"_ba << false;
    QTest::newRow("no name") << "Acme"_ba << "PLA+"_ba << ""_ba << false;
}

// Found alike as on the display
void TestMainWindow::spoolToTagNames()
{
    QFETCH(QByteArray, brand);
    QFETCH(QByteArray, material);
    QFETCH(QByteArray, name);
    QFETCH(bool, found);
    const SpoolmanSpool spool = spoolOf(QByteArray(ToWrite).replace("Basic Black", name).replace("PLA+", material)
                                            .replace("Acme", brand));
    auto *tab = child<OpenSpoolTab>({});
    tab->fillFrom(spool);
    const OpenSpoolData d = tab->data();
    QCOMPARE(d.colorHex, found ? u"000000"_s : QString());
    if (found)
        QCOMPARE(d.brand + u'|' + d.material + u'|' + d.colorName, u"Acme|PLA+|Basic Black"_s);
    auto *print = child<OpenPrintTagTab>({});
    print->fillFrom(spool);
    QCOMPARE(print->request().main.value(u"min_bed_temperature"_s).isDouble(), found);
}

// Given up or replaced before the tag comes
void TestMainWindow::spoolToTagWhileWriting()
{
    connectLoopback();
    feedReader();
    m_window->show();
    m_window->showPage(MainWindow::Page::OpenSpool);
    auto *tab = child<OpenSpoolTab>({});
    auto *banner = tab->findChild<SpoolBanner *>();
    QSignalSpy written(tab, &OpenSpoolTab::written), ended(tab, &OpenSpoolTab::finished);
    const auto writes = [&](const std::function<void()> &meanwhile) {
        FakeNtag ntag = ntagFake("NTAG215", "E1103E00", 255, QByteArray(504, '\0'));
        tab->fillFrom(spoolOf(ToWrite));
        written.clear();
        ended.clear();
        child<QPushButton>(u"openSpoolWrite"_s)->click();
        meanwhile();
        answerAllLines([&](const QJsonObject &cmd) { return ntag.handle(cmd); });
        QCOMPARE(ended.count(), 1);
        QVERIFY(ended.first().first().toBool());
        QVERIFY(ntag.writes > 0);
    };
    writes([] {});
    QCOMPARE(written.count(), 1);
    QCOMPARE(written.first().first().toInt(), 14);
    writes([&] { tab->findChild<QPushButton *>(u"spoolBannerClose"_s)->click(); });
    QCOMPARE(written.count(), 0);
    writes([&] {
        child<QDialog>(u"spoolmanServerDialog"_s)->open();
        child<QLineEdit>(u"spoolmanUrl"_s)->setText(u"http://127.0.0.1:9"_s);
        child<QDialog>(u"spoolmanServerDialog"_s)->reject();
    });
    QCOMPARE(written.count(), 0);
    // The next spool stays, this one is linked
    writes([&] { tab->fillFrom(spoolOf(QByteArray(ToWrite).replace("\"id\":14", "\"id\":6"))); });
    QCOMPARE(written.count(), 1);
    QCOMPARE(written.first().first().toInt(), 14);
    QCOMPARE(banner->spool(), 6);
    // The next one closed: this one is linked
    writes([&] {
        tab->fillFrom(spoolOf(QByteArray(ToWrite).replace("\"id\":14", "\"id\":6")));
        tab->findChild<QPushButton *>(u"spoolBannerClose"_s)->click();
    });
    QCOMPARE(written.count(), 1);
    QCOMPARE(banner->spool(), 0);
    // Another filament: the tag has the spool's data
    writes([&] { child<QComboBox>(u"brandCombo"_s)->setEditText(u"Nobody"_s); });
    QCOMPARE(written.count(), 1);
    QCOMPARE(banner->spool(), 0);
}

// Another filament is no longer this spool
void TestMainWindow::spoolToTagOther()
{
    m_window->show();
    const SpoolmanSpool spool = spoolOf(QByteArray(ToWrite).replace("\"diameter\"", "\"settings_bed_temp\":57,\"diameter\""));
    auto *open = child<OpenSpoolTab>({});
    auto *banner = open->findChild<SpoolBanner *>();
    const auto combo = [this](const QString &name) { return child<QComboBox>(name); };
    for (const auto &[field, value] : {std::pair{u"brandCombo"_s, u"Nobody"_s}, std::pair{u"materialCombo"_s, u"PETG"_s},
                                       std::pair{u"colorCombo"_s, u"Basic White"_s}}) {
        open->fillFrom(spool);
        combo(field)->setEditText(combo(field)->currentText().toUpper());
        QCOMPARE(banner->spool(), 14); // only written otherwise
        combo(field)->setEditText(value);
        QVERIFY2(!banner->spool(), qPrintable(field));
    }
    // Gap, weight and code: the same filament
    open->fillFrom(spoolOf(QByteArray(ToWrite).replace("Basic Black", "")));
    combo(u"colorCombo"_s)->setEditText(u"Basic White"_s);
    child<QLineEdit>(u"colorHex"_s)->setText(u"FEFEFE"_s);
    combo(u"weightCombo"_s)->setEditText(u"750"_s);
    QCOMPARE(banner->spool(), 14);

    // Its numbers go, too, also without the link
    auto *print = child<OpenPrintTagTab>({});
    banner = print->findChild<SpoolBanner *>();
    enum End { Linked, Closed, OtherServer };
    for (const End end : {Linked, Closed, OtherServer}) {
        child<QRadioButton>(u"optChange"_s)->setChecked(true);
        print->fillFrom(spool);
        QCOMPARE(print->request().aux.value(u"consumed_weight"_s), QJsonValue(360));
        QCOMPARE(print->request().main.value(u"min_bed_temperature"_s), QJsonValue(57));
        if (end == Closed)
            print->findChild<QPushButton *>(u"spoolBannerClose"_s)->click();
        else if (end == OtherServer)
            print->endSpool();
        combo(u"optName"_s)->setEditText(u"Basic White"_s);
        QCOMPARE(banner->spool(), 0);
        child<QRadioButton>(u"optChange"_s)->setChecked(true);
        const opt::Request r = print->request();
        QVERIFY(!r.aux.value(u"consumed_weight"_s).isDouble());
        for (const QString &field : {u"density"_s, u"min_bed_temperature"_s, u"empty_container_weight"_s})
            QVERIFY2(!r.main.value(field).isDouble(), qPrintable(field));
        child<QLineEdit>(u"opt_nominal_netto_full_weight"_s)->setText(u"250"_s);
        QCOMPARE(print->request().main.value(u"empty_container_weight"_s), QJsonValue(90)); // of the list
    }

    auto *tiger = child<TigerTagTab>({});
    banner = tiger->findChild<SpoolBanner *>();
    tiger->fillFrom(spool);
    QCOMPARE(tiger->data().available, 640U);
    combo(u"tigerBrand"_s)->setCurrentIndex(combo(u"tigerBrand"_s)->findText(u"Acme 3D"_s)); // was unknown
    combo(u"tigerMaterial"_s)->setCurrentIndex(0); // another list than Spoolman's
    QCOMPARE(banner->spool(), 14);
    QCOMPARE(tiger->data().available, 640U);
    pickProduct(tiger, u"Three colours"_s);
    QCOMPARE(banner->spool(), 0);
    QVERIFY(!osc::tiger::isUsed(tiger->data()));
    // Entered by hand: stays
    tiger->fillFrom(spool);
    child<QSpinBox>(u"tigerRemaining"_s)->setValue(123);
    combo(u"tigerBrand"_s)->setCurrentIndex(combo(u"tigerBrand"_s)->findText(u"Acme 3D"_s));
    pickProduct(tiger, u"Three colours"_s);
    QCOMPARE(tiger->data().available, 123U);
    // Another server ended the link before
    tiger->fillFrom(spool);
    tiger->endSpool();
    combo(u"tigerBrand"_s)->setCurrentIndex(combo(u"tigerBrand"_s)->findText(u"Acme 3D"_s));
    pickProduct(tiger, u"Three colours"_s);
    QVERIFY(!osc::tiger::isUsed(tiger->data()));
}

// Only what Spoolman does not know
void TestMainWindow::spoolToTagGapFromList()
{
    m_window->show();
    m_window->showPage(MainWindow::Page::OpenSpool);
    const QByteArray unnamed = QByteArray(ToWrite).replace("Basic Black", "").replace("1000", "750").replace("640", "500");
    const SpoolmanSpool bare = spoolOf(unnamed),
                        warm = spoolOf(QByteArray(unnamed).replace("\"diameter\"", "\"settings_extruder_temp\":245,\"diameter\""));
    auto *open = child<OpenSpoolTab>({});
    auto *color = child<QComboBox>(u"colorCombo"_s);
    for (const auto &[known, ended] : {std::pair{true, false}, std::pair{false, false}, std::pair{true, true}}) {
        open->fillFrom(known ? warm : bare);
        color->setEditText(u"Basic Black"_s);
        QCOMPARE(open->findChild<SpoolBanner *>()->spool(), 14);
        const OpenSpoolData d = open->data();
        QCOMPARE(d.weight + u'|' + d.diameter, u"750|1.75"_s); // the list has 1000
        QCOMPARE(QString::number(d.minTemp) + u'-' + QString::number(d.maxTemp), known ? u"245-245"_s : u"200-220"_s);
        // Another filament takes all of the list
        if (ended)
            open->endSpool();
        child<QComboBox>(u"materialCombo"_s)->setEditText(u"PEEK"_s);
        color->setEditText(u"Hot"_s);
        QCOMPARE(open->findChild<SpoolBanner *>()->spool(), 0);
        QCOMPARE(open->data().minTemp, 370);
        QVERIFY(open->data().weight.isEmpty()); // unknown there
        // Also of an unlisted one
        open->fillFrom(known ? warm : bare);
        child<QComboBox>(u"materialCombo"_s)->setEditText(u"PETG"_s);
        child<QComboBox>(u"typeCombo"_s)->setEditText(u"PETG"_s);
        int min = 0, max = 0;
        openspool::fillTemperatures(u"PETG"_s, &min, &max);
        QCOMPARE(open->data().minTemp, min);
        QCOMPARE(open->data().maxTemp, max);
    }
    // Material or type unknown to Spoolman
    for (const QString &field : {u"materialCombo"_s, u"typeCombo"_s}) {
        SpoolmanSpool plain = warm;
        plain.material.clear();
        plain.core.material.clear();
        open->fillFrom(plain);
        QVERIFY(open->data().type.isEmpty());
        child<QComboBox>(field)->setEditText(field == u"typeCombo"_s ? u"PLA"_s : u"PLA+"_s);
        emit child<QComboBox>(field)->activated(0); // the other one follows
        QTRY_COMPARE(open->data().type, u"PLA"_s);
        color->setEditText(u"Basic Black"_s);
        QCOMPARE(open->findChild<SpoolBanner *>()->spool(), 14);
        QCOMPARE(QString::number(open->data().minTemp) + u'-' + QString::number(open->data().maxTemp), u"245-245"_s);
    }
    auto *tiger = child<TigerTagTab>({});
    auto *material = child<QComboBox>(u"tigerMaterial"_s);
    for (const bool known : {true, false}) {
        const QByteArray numbers = known ? R"("settings_extruder_temp":245,"settings_bed_temp":57,"diameter")" : "\"diameter\"";
        SpoolmanSpool plain = spoolOf(QByteArray(ToWrite).replace("PLA+", "Unheard").replace("\"diameter\"", numbers));
        tiger->fillFrom(plain);
        QCOMPARE(int(tiger->data().material), 0);
        material->setCurrentIndex(material->findText(u"PLA+"_s));
        const tigertag::Data d = tiger->data();
        QVERIFY(d.material && d.nozzleMax > 0 && d.dryTemp > 0);
        QCOMPARE(d.nozzleMin == 245 && d.nozzleMax == 245, known);
        QCOMPARE(d.bedMin == 57 && d.bedMax == 57, known);
        QCOMPARE(tiger->findChild<SpoolBanner *>()->spool(), 14);
        // Not of the next tag
        tiger->setData(osc::tiger::ownData());
        material->setCurrentIndex(material->findText(u"PLA+"_s));
        QVERIFY(tiger->data().nozzleMin != 245 && tiger->data().bedMin != 57);
    }
    auto *print = child<OpenPrintTagTab>({});
    auto *name = child<QComboBox>(u"optName"_s);
    print->fillFrom(warm);
    name->setEditText(u"Basic Black"_s);
    QCOMPARE(print->findChild<SpoolBanner *>()->spool(), 14);
    const auto number = [print](const QString &field) { return print->request().main.value(field).toDouble(); };
    QCOMPARE(number(u"nominal_netto_full_weight"_s), 750.);
    QCOMPARE(number(u"min_print_temperature"_s), 245.);
    QCOMPARE(number(u"min_bed_temperature"_s), 55.); // a gap, too
    QCOMPARE(number(u"empty_container_weight"_s), 193.);
    QCOMPARE(print->request().aux.value(u"consumed_weight"_s), QJsonValue(250));
    child<QComboBox>(u"optDbMaterial"_s)->setEditText(u"PEEK"_s);
    for (const QString &field : {u"nominal_netto_full_weight"_s, u"min_print_temperature"_s, u"min_bed_temperature"_s})
        QCOMPARE(number(field), 0.);
}

// "New spool" only for this one
void TestMainWindow::spoolToTagKeepsMode()
{
    m_window->show();
    auto *print = child<OpenPrintTagTab>({});
    auto *change = child<QRadioButton>(u"optChange"_s), *fresh = child<QRadioButton>(u"optNewSpool"_s);
    QVERIFY(change->isChecked());
    print->fillFrom(spoolOf(ToWrite));
    print->fillFrom(spoolOf(ToWrite)); // twice
    QVERIFY(fresh->isChecked());
    print->findChild<QPushButton *>(u"spoolBannerClose"_s)->click();
    QVERIFY(change->isChecked());
    QCOMPARE(print->request().aux.value(u"consumed_weight"_s), QJsonValue(360)); // the tag still tells it
    fresh->setChecked(true); // chosen by hand
    print->fillFrom(spoolOf(ToWrite));
    print->endSpool();
    QVERIFY(fresh->isChecked());
}

// Written while the old server is still asked
void TestMainWindow::spoolLinkAfterServerChange()
{
    FakeSpoolman old, other;
    QVERIFY(old.isListening() && other.isListening());
    old.reply(200, R"({"version":"0.27.1"})");
    old.reply(200, '[' + ToWrite + ']');
    child<QLineEdit>(u"spoolmanUrl"_s)->setText(old.url());
    m_window->show();
    m_window->showPage(MainWindow::Page::Spoolman);
    auto *refresh = child<QPushButton>(u"spoolmanRefresh"_s);
    refresh->click();
    QTRY_COMPARE(child<QTableWidget>(u"spoolTable"_s)->rowCount(), 1);
    QTRY_VERIFY(refresh->isEnabled());
    refresh->click(); // running
    QVERIFY(!refresh->isEnabled());
    child<SpoolmanTab>({})->linkWritten(14, u"04AABBCCDDEEFF"_s);
    for (int i = 0; i < 4; ++i)
        other.reply(200, i ? "[]" : R"({"version":"0.27.1"})");
    child<QDialog>(u"spoolmanServerDialog"_s)->open();
    child<QLineEdit>(u"spoolmanUrl"_s)->setText(other.url());
    child<QDialog>(u"spoolmanServerDialog"_s)->reject();
    old.reply(200, "[]");
    QTRY_VERIFY(!other.requests.isEmpty() && refresh->isEnabled());
    QTest::qWait(100);
    for (const QByteArray &line : other.lines() + old.lines())
        QVERIFY2(!line.startsWith("POST"), line.constData());
}

// Little known, unknown names, odd sizes
void TestMainWindow::spoolToTagGaps()
{
    SpoolmanSpool bare;
    bare.id = 3;
    bare.core.id = 3;
    m_window->show();
    auto *open = child<OpenSpoolTab>({});
    open->fillFrom(bare);
    QVERIFY(!openspool::validate(open->data()).isEmpty());
    auto *print = child<OpenPrintTagTab>({});
    print->fillFrom(bare);
    QVERIFY(!print->request().aux.contains(u"consumed_weight"_s));
    auto *tiger = child<TigerTagTab>({});
    tiger->fillFrom(bare);
    QCOMPARE(int(tiger->data().material), 0);
    QVERIFY(child<QLineEdit>(u"tigerColor1"_s)->text().isEmpty());

    SpoolmanSpool odd = bare;
    odd.core.vendor = "Nobody";
    odd.core.material = "PETG";
    odd.core.filament = "Sky";
    odd.core.colorHex = "0088FF";
    odd.firstColor = u"0088FF"_s;
    odd.core.fullWeight = 750;
    odd.core.values.diameter = 3;
    odd.core.values.extruderTemp = 245;
    odd.core.values.bedTemp = 85;
    odd.remainingWeight = odd.core.remainingWeight = 900; // more than full
    open->fillFrom(odd);
    const OpenSpoolData d = open->data();
    QCOMPARE(d.brand + u'|' + d.type + u'|' + d.colorHex + u'|' + d.weight + u'|' + d.diameter, u"Nobody|PETG|0088FF|750|3"_s);
    QCOMPARE(d.minTemp, 245);
    QCOMPARE(d.maxTemp, 245);
    print->fillFrom(odd);
    const opt::Request r = print->request();
    QCOMPARE(r.main.value(u"min_bed_temperature"_s), QJsonValue(85));
    QCOMPARE(r.main.value(u"filament_diameter"_s), QJsonValue(3));
    QVERIFY(!r.aux.contains(u"consumed_weight"_s));
    tiger->fillFrom(odd);
    QCOMPARE(int(tiger->data().diameter), 0); // 3 mm: not on a TigerTag
    QCOMPARE(tiger->data().color, (osc::tiger::Rgb{0, 0x88, 0xFF}));
    QCOMPARE(int(tiger->data().nozzleMin), 245);
}

void TestMainWindow::appearance()
{
    const theme::Mode before = theme::setting();
    const auto restore = qScopeGuard([before] { theme::setSetting(before); });
    auto *segments = child<ui::Segments>(u"appearance"_s);
    const QList<QAbstractButton *> buttons = segments->findChildren<QAbstractButton *>();
    QCOMPARE(buttons.size(), 3);
    for (const auto &[text, mode] : {std::pair{u"Light"_s, theme::Mode::Light}, std::pair{u"Dark"_s, theme::Mode::Dark},
                                     std::pair{u"System"_s, theme::Mode::System}}) {
        for (QAbstractButton *button : buttons) {
            if (button->text() == text)
                button->click();
        }
        QVERIFY2(theme::setting() == mode, qPrintable(text));
        if (mode != theme::Mode::System)
            QTRY_COMPARE(m_window->palette().color(QPalette::Window).lightness() > 128, mode == theme::Mode::Light);
    }
}

void TestMainWindow::settingsNewPassword()
{
    auto *add = child<QPushButton>(u"addPassword"_s);
    PasswordStore *store = m_window->passwordStore();
    const auto names = [this] {
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QStringList out;
        for (const auto *label : m_window->findChildren<ui::ElidedLabel *>(u"passwordName"_s))
            out << label->fullText();
        return out;
    };
    const auto enter = [add](const QString &name, bool remember) {
        QTimer::singleShot(0, add, [name, remember] {
            auto *dialog = qobject_cast<NewPasswordDialog *>(QApplication::activeModalWidget());
            QVERIFY(dialog);
            dialog->findChild<QLineEdit *>(u"newPasswordName"_s)->setText(name);
            dialog->findChild<QCheckBox *>(u"newPasswordRemember"_s)->setChecked(remember);
            dialog->accept();
        });
        add->click();
    };
    enter(u"Shelf"_s, true);
    QTRY_VERIFY(store->contains(u"Shelf"_s));
    QCOMPARE(names(), QStringList{u"Shelf"_s});
    // Not saved: listed, too, but nothing to delete
    enter(u"Box"_s, false);
    QVERIFY(!store->names().contains(u"Box"_s));
    QCOMPARE(names(), (QStringList{u"Shelf"_s, u"Box"_s}));
    QCOMPARE(m_window->findChildren<QPushButton *>(u"passwordDelete"_s).size(), 1);
}

// After a long report, too
void TestMainWindow::toolsShowNewOutput()
{
    showPage(MainWindow::Page::Tools);
    auto *out = child<QPlainTextEdit>(u"toolsOutput"_s);
    out->setPlainText(QString(200, u'\n') + u"end"_s);
    out->moveCursor(QTextCursor::Start);
    QCOMPARE(out->verticalScrollBar()->value(), 0);
    child<QLineEdit>(u"kdfUid"_s)->setText(u"4DD364F4"_s);
    child<QPushButton>(u"kdfButton"_s)->click();
    QVERIFY(out->toPlainText().size() > 300);
    QCOMPARE(out->verticalScrollBar()->value(), out->verticalScrollBar()->maximum());
}

// The tiles belong to brand and material read
void TestMainWindow::readTagShowsItsColors()
{
    const auto names = [](const ColorBoard *board) {
        QStringList out;
        for (const ColorBoard::Tile &tile : board->tiles())
            out << tile.name;
        out.sort();
        return out;
    };
    auto *open = m_window->findChild<OpenSpoolTab *>();
    auto *board = child<ColorBoard>(u"colorBoard"_s);
    child<QComboBox>(u"brandCombo"_s)->setEditText(u"Acme"_s);
    pick(child<QComboBox>(u"materialCombo"_s), u"PETG"_s);
    settle();
    QCOMPARE(names(board), QStringList{u"Plain Red"_s});
    OpenSpoolData data;
    data.brand = u"Acme"_s;
    data.material = u"PLA+"_s;
    data.colorName = u"Basic White"_s;
    data.colorHex = u"FFFFFF"_s;
    open->setData(data);
    settle();
    QCOMPARE(names(board), (QStringList{u"Basic Black"_s, u"Basic White"_s}));
    QCOMPARE(board->current(), board->indexOf(u"Basic White"_s));
    QCOMPARE(child<QComboBox>(u"materialCombo"_s)->count(), 3);
    // Unknown brand or no material: no tiles
    data.material.clear();
    open->setData(data);
    settle();
    QVERIFY(board->tiles().isEmpty());
    data.brand = u"Nobody"_s;
    data.material = u"PLA+"_s;
    open->setData(data);
    settle();
    QVERIFY(board->tiles().isEmpty());
    QCOMPARE(board->current(), board->extra());

    auto *print = m_window->findChild<OpenPrintTagTab *>();
    auto *printBoard = print->findChild<ColorBoard *>();
    auto *material = print->findChild<QComboBox *>(u"optDbMaterial"_s);
    print->setFields({{u"brand_name"_s, u"Acme"_s}, {u"material_name"_s, u"Plain Red"_s}}, {});
    settle();
    QCOMPARE(material->currentText(), u"PETG"_s);
    QCOMPARE(names(printBoard), QStringList{u"Plain Red"_s});
    print->setFields({{u"brand_name"_s, u"Acme"_s}, {u"material_name"_s, u"Own Blue"_s}}, {});
    settle();
    QVERIFY(material->currentText().isEmpty() && printBoard->tiles().isEmpty());
    QCOMPARE(material->count(), 3);
}

// Without a material: also after new data
void TestMainWindow::noTilesOfTheWholeBrand()
{
    auto *databases = m_window->findChild<Databases *>();
    for (const auto &[page, brand, material, db] :
         {std::tuple{static_cast<QWidget *>(m_window->findChild<OpenSpoolTab *>()), u"brandCombo"_s, u"materialCombo"_s, databases->openSpool()},
          std::tuple{static_cast<QWidget *>(m_window->findChild<OpenPrintTagTab *>()), u"optBrand"_s, u"optDbMaterial"_s, databases->openPrintTag()}}) {
        const auto *board = page->findChild<ColorBoard *>();
        child<QComboBox>(brand)->setEditText(u"Acme"_s);
        settle();
        QVERIFY(board->tiles().isEmpty());
        QVERIFY(db->load());
        settle();
        QVERIFY(board->tiles().isEmpty());
        pick(child<QComboBox>(material), u"PLA+"_s);
        settle();
        QCOMPARE(board->tiles().size(), 2);
        child<QComboBox>(material)->setEditText(QString());
        settle();
        QVERIFY(board->tiles().isEmpty());
    }
}

// "#ffffffff" is the white of the list
void TestMainWindow::opaqueCodeIsListed()
{
    auto *tab = m_window->findChild<OpenPrintTagTab *>();
    auto *color = tab->findChild<QLineEdit *>(u"optColor"_s);
    auto *name = tab->findChild<QComboBox *>(u"optName"_s);
    auto *material = tab->findChild<QComboBox *>(u"optDbMaterial"_s);
    auto tag = fake::slix2();
    FakeReaderV reader({tag});
    connectLoopback();
    QJsonObject ready = QJsonDocument::fromJson(FakeReaderV::identity()).object();
    ready.insert(u"status"_s, u"ready"_s);
    m_device->feed(QJsonDocument(ready).toJson(QJsonDocument::Compact) + '\n');
    const auto answer = [&] { answerAllLines([&](const QJsonObject &cmd) { return reader.handle(cmd); }); };
    answer();
    for (const auto &[code, listed] : {std::pair{u"#ffffffff"_s, true}, std::pair{u"#ffffff80"_s, false}}) {
        tab->setFields({{u"brand_name"_s, u"Acme"_s}, {u"material_name"_s, u"Basic White"_s}, {u"material_type"_s, u"PLA"_s},
                        {u"primary_color"_s, code}}, {});
        tab->findChild<QPushButton *>(u"optWrite"_s)->click();
        answer();
        tab->setFields({}, {});
        tab->findChild<QPushButton *>(u"optRead"_s)->click();
        answer();
        QCOMPARE(color->text(), code.mid(1).toUpper());
        QCOMPARE(logText().contains(u"the color list has FFFFFF"_s), !listed);
        const QString asked = dialogDuring([name] { pick(name, u"Basic Black"_s); }, listed ? QString() : u"Keep both"_s);
        QCOMPARE(asked.isEmpty(), listed);
        QCOMPARE(color->text(), listed ? u"000000"_s : code.mid(1).toUpper());
        // Material again, then the same color
        tab->findChild<QPushButton *>(u"optRead"_s)->click();
        answer();
        material->setEditText(QString());
        pick(material, u"PLA+"_s);
        QCOMPARE(dialogDuring([name] { pick(name, u"Basic White"_s); }, listed ? QString() : u"Keep both"_s).isEmpty(), listed);
        QCOMPARE(color->text(), code.mid(1).toUpper());
    }
}

// What is written stands in the closed rows
void TestMainWindow::openPrintTagRowsTellAll()
{
    auto *tab = m_window->findChild<OpenPrintTagTab *>();
    const auto summary = [tab](const char *fold) {
        auto *head = tab->findChild<QAbstractButton *>(QLatin1StringView(fold));
        return qobject_cast<ui::Fold *>(head->parentWidget())->summary();
    };
    tab->setFields({}, {});
    QVERIFY2(summary("optFoldAmount").contains(u"not set"_s), qPrintable(summary("optFoldAmount")));
    for (const auto &[field, told] : {std::pair{u"actual_full_length"_s, u"330000 mm"_s},
                                      std::pair{u"nominal_full_length"_s, u"330000 mm"_s},
                                      std::pair{u"empty_container_weight"_s, u"empty spool 330000 g"_s}}) {
        tab->setFields({{field, 330000}}, {});
        QVERIFY2(summary("optFoldAmount").contains(told) && !summary("optFoldAmount").contains(u"not set"_s),
                 qPrintable(summary("optFoldAmount")));
    }
    // No code in the list: field shown
    showPage(MainWindow::Page::OpenPrintTag);
    tab->findChild<QComboBox *>(u"optBrand"_s)->setCurrentText(u"Acme"_s);
    tab->findChild<QComboBox *>(u"optDbMaterial"_s)->setCurrentText(u"PEEK"_s);
    settle();
    auto *color = tab->findChild<QLineEdit *>(u"optColor"_s);
    auto *board = tab->findChild<ColorBoard *>();
    pickTile(board, u"Hot"_s);
    settle();
    QVERIFY(!color->isVisible() && !summary("optFoldMaterial").contains(u"missing"_s));
    pickTile(board, u"Nameless"_s);
    settle();
    QVERIFY(color->isVisible());
    QVERIFY2(summary("optFoldMaterial").contains(u"color code missing"_s), qPrintable(summary("optFoldMaterial")));
    color->setText(u"112233"_s);
    QVERIFY(!summary("optFoldMaterial").contains(u"missing"_s));
}

// Same name: every product has its own tile
void TestMainWindow::tigerTagSameNames()
{
    FakeOriginals web;
    fillProjects(&web);
    QByteArray &file = web.git[Kind::TigerTag].files["database/brands/id_acme.json"];
    QJsonArray products = QJsonDocument::fromJson(file).array();
    QJsonObject model;
    for (const QJsonValue &product : std::as_const(products)) {
        if (product[u"name"_s].toString() == u"Three colours"_s)
            model = product.toObject();
    }
    QVERIFY(!model.isEmpty());
    const auto add = [&](int id, int grams, int diameter, const QString &sku) {
        QJsonObject product = model, data = model.value(u"RFID_Data"_s).toObject();
        data[u"measure"_s] = grams;
        data[u"data1"_s] = diameter;
        product[u"RFID_Data"_s] = data;
        product[u"id"_s] = id;
        product[u"name"_s] = u"Twin"_s;
        product[u"series"_s] = id < 910 ? u"Twins"_s : u"Sheep"_s;
        product[u"sku"_s] = sku;
        product[u"measure"_s] = u"%1 g"_s.arg(grams);
        products.append(product);
    };
    add(901, 500, osc::tiger::Diameter175, u"T-1"_s);
    add(902, 1000, osc::tiger::Diameter175, u"T-2"_s);
    add(903, 1000, osc::tiger::Diameter175, u"T-2-REFILL"_s);
    add(911, 1000, osc::tiger::Diameter175, u"PLAX-S175-1000-FLSC"_s);
    add(912, 1000, osc::tiger::Diameter175, u"PLAX-R175-1000-FLSC"_s);
    add(913, 750, osc::tiger::Diameter175, u"SUB-PLA-SILVER-1.75-1000"_s);
    add(914, 750, osc::tiger::Diameter175, u"SUB-PLA-SILK-SILVER-1.75-1000"_s);
    add(918, 600, osc::tiger::Diameter175, u"PETG.S10.100.burgundy"_s);
    add(919, 600, osc::tiger::Diameter175, u"PETG.S10.100_burgundy"_s);
    add(915, 250, osc::tiger::Diameter175, u"X1"_s);
    add(916, 250, osc::tiger::Diameter175, u"Y2-A"_s);
    add(917, 250, osc::tiger::Diameter175, QString());
    file = QJsonDocument(products).toJson();
    web.setDate(Kind::TigerTag, u"2026-12-09T00:00:00Z"_s);
    qputenv("OMNISPOOL_PROJECTS_URL", web.url().toUtf8());
    const auto restore = qScopeGuard([] { qputenv("OMNISPOOL_PROJECTS_URL", "http://127.0.0.1:9/"); });
    DatabasesPage shown(m_window);
    shown.load->click();
    QTRY_VERIFY(shown.load->isEnabled());

    auto *tab = m_window->findChild<TigerTagTab *>();
    auto *board = tab->findChild<ColorBoard *>();
    auto *brand = tab->findChild<QComboBox *>(u"tigerBrand"_s);
    auto *series = tab->findChild<QComboBox *>(u"tigerSeries"_s);
    brand->setCurrentIndex(brand->findText(u"Acme 3D"_s));
    series->setCurrentIndex(series->findText(u"Twins"_s));
    QCOMPARE(board->tiles().size(), 3);
    const QHash<QString, uint> expected{{u"500 g"_s, 901}, {u"1000 g, T-2"_s, 902}, {u"1000 g, T-2-REFILL"_s, 903}};
    for (int i = 0; i < 3; ++i) {
        const ColorBoard::Tile tile = board->tiles().at(i);
        QCOMPARE(tile.name, u"Twin"_s);
        QVERIFY2(expected.contains(tile.detail), qPrintable(tile.detail));
        QTest::mouseClick(board, Qt::LeftButton, {}, board->tileRect(i).center());
        QCOMPARE(tab->data().product, expected.value(tile.detail));
        QCOMPARE(board->current(), i);
        // The card tells it if nothing else does
        const QString card = tab->findChild<SpoolCard *>()->text();
        QCOMPARE(card.contains(u"SKU: "_s), tile.detail.contains(u"T-2"_s));
    }

    // Long numbers: what differs is drawn
    const auto shortOf = [board](const QString &sku) {
        for (const ColorBoard::Tile &tile : board->tiles()) {
            if (tile.detail.endsWith(sku))
                return tile.shortDetail;
        }
        return QString();
    };
    series->setCurrentIndex(series->findText(u"Sheep"_s));
    QCOMPARE(board->tiles().size(), 9);
    QCOMPARE(shortOf(u"PLAX-S175-1000-FLSC"_s), u"1000 g, …S175…"_s);
    QCOMPARE(shortOf(u"PLAX-R175-1000-FLSC"_s), u"1000 g, …R175…"_s);
    QCOMPARE(shortOf(u"SUB-PLA-SILVER-1.75-1000"_s), u"750 g, …SILVER…"_s);
    QCOMPARE(shortOf(u"SUB-PLA-SILK-SILVER-1.75-1000"_s), u"750 g, …SILK-SILVER…"_s);
    QCOMPARE(shortOf(u"PETG.S10.100.burgundy"_s), u"600 g, ….burgundy"_s);
    QCOMPARE(shortOf(u"PETG.S10.100_burgundy"_s), u"600 g, …_burgundy"_s);
    QCOMPARE(shortOf(u"X1"_s), u"250 g, X1"_s);
    QCOMPARE(shortOf(u"Y2-A"_s), u"250 g, Y2-A"_s);
    series->setCurrentIndex(series->findText(u"Twins"_s));

    // New lists: the series stays, chosen or not
    brand->setCurrentIndex(brand->findText(u"Generic"_s));
    brand->setCurrentIndex(brand->findText(u"Acme 3D"_s));
    QVERIFY(series->currentText() != u"Twins"_s);
    series->setCurrentIndex(series->findText(u"Twins"_s));
    QVERIFY(m_window->findChild<TigerTagDb *>()->load());
    QCOMPARE(series->currentText(), u"Twins"_s);
    QCOMPARE(board->tiles().size(), 3);
    QTest::mouseClick(board, Qt::LeftButton, {}, board->tileRect(board->extra()).center());
    auto *weight = tab->findChild<QSpinBox *>(u"tigerWeight"_s);
    QVERIFY(!weight->isHidden() && !weight->parentWidget()->parentWidget()->isHidden());
    QVERIFY(m_window->findChild<TigerTagDb *>()->load());
    QCOMPARE(board->current(), board->extra());

    // Then a brand without products: no old values
    pickTile(board, u"Twin"_s);
    QTest::mouseClick(board, Qt::LeftButton, {}, board->tileRect(2).center());
    QVERIFY(tab->data().product >= 901);
    brand->setCurrentIndex(brand->findText(u"Generic"_s));
    QCOMPARE(weight->value(), 0);
    QCOMPARE(board->current(), -1);
}

// Two spools: two UIDs, also after a click
void TestMainWindow::bambuNextCloneIsAnother()
{
    connectLoopback();
    feedReader();
    selectBambuVariant();
    const auto *cloner = m_window->findChild<BambuClone *>();
    QString last;
    for (int i = 0; i < 8; ++i) {
        FakeClassic card(64);
        card.block0Writable = true;
        QTest::mouseClick(child<QPushButton>(u"bambuClone"_s), Qt::LeftButton);
        answerNextMessageBox(QMessageBox::No);
        answerCheck(card);
        QTRY_VERIFY(!cloner->result().dump.uid.isEmpty());
        QVERIFY2(clonedUid() != last, qPrintable(last));
        last = clonedUid();
        pickVariant(u"PLA Basic / Black"_s);
    }
}

// Newer than here, all four
void TestMainWindow::changeProjects(FakeOriginals *web)
{
    fillProjects(web);
    web->git[Kind::OpenSpool].files.insert(FakeMaker{"Spool", {{"Red"}}}.files(Kind::OpenSpool));
    web->git[Kind::OpenPrintTag].files.insert(FakeMaker{"Print", {{"Red"}}}.files(Kind::OpenPrintTag));
    web->git[Kind::TigerTag].files["database/id_brand.json"].replace("Beta", "Gamma");
    web->addDump("PETG/PETG HF/Red", dumpOf(u"0A000005"_s, bytesOf(blocks("PETG", "PETG HF", "FF0000FF", u"0A000005"_s))));
    for (const Kind kind : osc::database::Kinds)
        web->setDate(kind, u"2026-12-09T00:00:00Z"_s);
}

QStringList TestMainWindow::changedLists() const
{
    QStringList names;
    for (const auto &[list, entry] : {std::pair{u"brandCombo"_s, u"Spool"_s}, std::pair{u"optBrand"_s, u"Print"_s},
                                      std::pair{u"tigerBrand"_s, u"Gamma"_s}, std::pair{u"bambuMaterial"_s, u"PETG"_s}}) {
        if (child<QComboBox>(list)->findText(entry) >= 0)
            names << entry;
    }
    return names;
}

QStringList TestMainWindow::fillForms()
{
    child<QComboBox>(u"brandCombo"_s)->setEditText(u"Acme"_s);
    child<QComboBox>(u"materialCombo"_s)->setEditText(u"PLA+"_s);
    child<QComboBox>(u"colorCombo"_s)->setEditText(u"Mud"_s);
    child<QLineEdit>(u"colorHex"_s)->setText(u"112233"_s);
    child<QComboBox>(u"optBrand"_s)->setEditText(u"Own"_s);
    child<QComboBox>(u"optName"_s)->setEditText(u"Sky"_s);
    child<QSpinBox>(u"tigerWeight"_s)->setValue(500);
    child<QLineEdit>(u"tigerColor1"_s)->setText(u"12"_s); // half typed
    return formTexts();
}

QStringList TestMainWindow::formTexts() const
{
    QStringList texts;
    for (const QString &name : {u"brandCombo"_s, u"materialCombo"_s, u"colorCombo"_s, u"optBrand"_s, u"optName"_s, u"bambuMaterial"_s,
                                u"bambuType"_s, u"tigerSeries"_s, u"tigerMaterial"_s, u"tigerBrand"_s})
        texts << child<QComboBox>(name)->currentText();
    return texts << child<QLineEdit>(u"colorHex"_s)->text() << child<QLineEdit>(u"tigerColor1"_s)->text()
                 << child<QSpinBox>(u"tigerWeight"_s)->text();
}

void TestMainWindow::databasesLoads()
{
    FakeOriginals web;
    changeProjects(&web);
    const QString tiger = QString::fromLatin1(FakeProjects::repository(Kind::TigerTag)) + u"/git-upload-pack"_s;
    web.mute = tiger; // says nothing at first
    qputenv("OMNISPOOL_PROJECTS_URL", web.url().toUtf8());
    const auto restore = qScopeGuard([] { qputenv("OMNISPOOL_PROJECTS_URL", "http://127.0.0.1:9/"); });
    // The chosen variant stays chosen
    selectBambuVariant();
    auto *material = child<QComboBox>(u"tigerMaterial"_s);
    material->setCurrentIndex(material->findText(u"PLA"_s));
    const QStringList forms = fillForms();
    QVERIFY(changedLists().isEmpty());
    DatabasesPage shown(m_window);
    auto &[page, load, send, cancel, bar, line] = shown;
    const QString old = u"Database of 02/01/2026"_s, changed = u"Database of 09/12/2026"_s;
    QCOMPARE(shown.dates(), (QStringList{u"Database of 03/12/2026"_s, u"Database of 03/12/2026"_s, old, old}));
    const QSize size = m_window->size();
    load->click();
    QVERIFY(!load->isEnabled() && !cancel->isHidden() && !bar->isHidden());
    QTRY_VERIFY(web.requests.contains(web.mute));
    QCOMPARE(shown.status(), u"Loading TigerTag ..."_s);
    // Stopped; what came stays
    cancel->click();
    QCOMPARE(shown.status(), u"Cancelled."_s);
    QVERIFY(load->isEnabled() && cancel->isHidden() && bar->isHidden());
    QCOMPARE(shown.dates(), (QStringList{changed, changed, old, old}));
    QCOMPARE(m_window->size(), size);
    QCOMPARE(changedLists(), (QStringList{u"Spool"_s, u"Print"_s}));
    QVERIFY(child<QComboBox>(u"optBrand"_s)->findText(u"Spool"_s) < 0);
    QCOMPARE(formTexts(), forms);
    // The rest; TigerTag is not there
    web.mute.clear();
    const auto all = web.made;
    web.made = [&](const QString &name, const QByteArray &body) { return name == tiger ? QByteArray() : all(name, body); };
    load->click();
    QTRY_VERIFY(load->isEnabled());
    QCOMPARE(shown.status(), u"TigerTag: Download failed: HTTP 404"_s);
    QVERIFY(logText().contains(u"TigerTag: Download failed: "_s));
    QCOMPARE(shown.dates(), (QStringList{changed, changed, old, changed}));
    QCOMPARE(changedLists(), (QStringList{u"Spool"_s, u"Print"_s, u"PETG"_s}));
    QCOMPARE(variant(), u"PLA Basic / Black"_s);
    QCOMPARE(formTexts(), forms);
    // Everything there
    web.made = all;
    load->click();
    QTRY_VERIFY(load->isEnabled());
    QCOMPARE(shown.status(), u"Databases loaded: TigerTag"_s);
    QCOMPARE(shown.dates(), QStringList(4, changed));
    QCOMPARE(changedLists().size(), 4);
    QCOMPARE(formTexts(), forms);
    load->click();
    QTRY_VERIFY(load->isEnabled());
    QCOMPARE(shown.status(), u"The databases are up to date."_s);
    // The next start has them, too
    for (const Kind kind : osc::database::Kinds)
        QCOMPARE(datafiles::sets(kind).value(0).folder, QDir::toNativeSeparators(m_ownDir));
}

// One file is damaged: the old lists stay
void TestMainWindow::databasesBreaksOff()
{
    FakeOriginals web;
    changeProjects(&web);
    FakeGit &tiger = web.git[Kind::TigerTag];
    tiger.files["database/id_material.json"].replace("\"PLA+\"", "\"PLA Pro\""); // after the brands
    web.files[QString::fromLatin1(FakeProjects::repository(Kind::TigerTag) + '/' + tiger.commit()) + u"/database/id_material.json"_s] = "damaged";
    qputenv("OMNISPOOL_PROJECTS_URL", web.url().toUtf8());
    const auto restore = qScopeGuard([] { qputenv("OMNISPOOL_PROJECTS_URL", "http://127.0.0.1:9/"); });
    // Old ones in use
    const auto verifyOld = [this] {
        auto *brand = child<QComboBox>(u"tigerBrand"_s);
        brand->setCurrentIndex(brand->findText(u"Acme 3D"_s));
        auto *series = child<QComboBox>(u"tigerSeries"_s);
        qsizetype products = 0;
        for (int i = 0; i < series->count(); ++i) {
            series->setCurrentIndex(i);
            products += child<ColorBoard>(u"tigerBoard"_s)->tiles().size();
        }
        QCOMPARE(products, 10);
        QVERIFY(child<QComboBox>(u"tigerMaterial"_s)->findText(u"PLA+"_s) >= 0);
        QCOMPARE(m_window->findChild<TigerTagDb *>()->date(), u"2026-01-02"_s);
    };
    DatabasesPage shown(m_window);
    shown.load->click();
    QTRY_VERIFY(shown.load->isEnabled());
    QCOMPARE(shown.status(), u"TigerTag: The data on the internet is incomplete. Try again later."_s);
    QCOMPARE(changedLists(), (QStringList{u"Spool"_s, u"Print"_s, u"PETG"_s}));
    verifyOld();
    // After a restart, too
    delete m_window;
    m_window = new MainWindow;
    m_device = new LoopbackDevice(m_window);
    verifyOld();
    // Later the rest
    web.files.clear();
    DatabasesPage again(m_window);
    again.load->click();
    QTRY_VERIFY(again.load->isEnabled());
    QCOMPARE(again.status(), u"Databases loaded: TigerTag"_s);
    QCOMPARE(changedLists().size(), 4);
    QVERIFY(child<QComboBox>(u"tigerMaterial"_s)->findText(u"PLA Pro"_s) >= 0);
}

// The command line is at it
void TestMainWindow::databasesLocked()
{
    FakeOriginals web;
    changeProjects(&web);
    qputenv("OMNISPOOL_PROJECTS_URL", web.url().toUtf8());
    const auto restore = qScopeGuard([] { qputenv("OMNISPOOL_PROJECTS_URL", "http://127.0.0.1:9/"); });
    FakeDataCard card;
    FakeFwReader reader;
    reader.card = &card;
    ReaderDevice device(&reader);
    m_window->connection()->attachDevice(&device);
    device.feed(QJsonDocument(reader.identity("ready")).toJson(QJsonDocument::Compact) + '\n');
    QVERIFY(QDir().mkpath(m_ownDir));
    QLockFile other(QDir(m_ownDir).filePath(u"lock"_s));
    QVERIFY(other.tryLock());
    DatabasesPage shown(m_window);
    const QStringList before = shown.dates();
    QTRY_VERIFY(shown.send->isEnabled());
    for (QPushButton *button : {shown.load, shown.send}) {
        button->click();
        QTRY_VERIFY(button->isEnabled());
        QCOMPARE(shown.status(), u"Another OmniSpool program is loading or sending databases. Try again later."_s);
        QVERIFY(shown.bar->isHidden() && shown.cancel->isHidden());
        QCOMPARE(shown.dates(), before);
    }
    QVERIFY(web.requests.isEmpty() && card.starts == 0 && changedLists().isEmpty());
    other.unlock();
    shown.load->click();
    QTRY_VERIFY(shown.load->isEnabled());
    QCOMPARE(shown.status(), u"Databases loaded: OpenSpool, OpenPrintTag, TigerTag, Bambu Lab"_s);
    QCOMPARE(changedLists().size(), 4);
}

// By omnispool-cli, while the window is open
void TestMainWindow::databasesLoadedElsewhere()
{
    FakeOriginals web;
    changeProjects(&web);
    qputenv("OMNISPOOL_PROJECTS_URL", web.url().toUtf8());
    const auto restore = qScopeGuard([] { qputenv("OMNISPOOL_PROJECTS_URL", "http://127.0.0.1:9/"); });
    DatabasesPage shown(m_window);
    const QStringList before = shown.dates();
    DatabaseUpdate other;
    QSignalSpy finished(&other, &DatabaseTransfer::finished);
    QString error;
    const QList<osc::database::Kind> kinds(std::begin(osc::database::Kinds), std::end(osc::database::Kinds));
    QVERIFY(other.start(kinds, &error) && finished.wait(10000));
    QCOMPARE(other.result().changed.size(), 4);
    QCOMPARE(shown.dates(), before);
    shown.load->click();
    QTRY_VERIFY(shown.load->isEnabled());
    QCOMPARE(shown.status(), u"The databases are up to date."_s);
    QCOMPARE(changedLists().size(), 4);
    QVERIFY(shown.dates() != before);
}

// Built without internet, nothing loaded yet
void TestMainWindow::databasesMissing()
{
    QVERIFY(QDir(m_shippedDir).removeRecursively());
    delete m_window;
    m_window = new MainWindow;
    m_device = new LoopbackDevice(m_window);
    for (const QString &name : {u"filamentDbMissing"_s, u"optDbMissing"_s, u"tigerDbMissing"_s, u"bambuDbMissing"_s})
        QVERIFY2(!child<QWidget>(name)->isHidden(), qPrintable(name));
    for (const QString &list : {u"brandCombo"_s, u"optBrand"_s, u"tigerMaterial"_s})
        QCOMPARE(child<QComboBox>(list)->count(), 0);
    QCOMPARE(child<QComboBox>(u"bambuMaterial"_s)->count(), 0);
    // Own values do without it
    connectReader();
    QStringList forms = fillForms();
    child<QSpinBox>(u"minTemp"_s)->setValue(200);
    child<QSpinBox>(u"maxTemp"_s)->setValue(220);
    child<QComboBox>(u"typeCombo"_s)->setEditText(u"PLA"_s);
    QVERIFY(child<QPushButton>(u"openSpoolWrite"_s)->isEnabled());
    child<QPushButton>(u"tigerWrite"_s)->click();
    child<QPushButton>(u"bambuClone"_s)->click();
    QVERIFY(m_device->takeWritten().isEmpty());

    FakeOriginals web;
    fillProjects(&web);
    qputenv("OMNISPOOL_PROJECTS_URL", web.url().toUtf8());
    const auto restore = qScopeGuard([] { qputenv("OMNISPOOL_PROJECTS_URL", "http://127.0.0.1:9/"); });
    DatabasesPage shown(m_window);
    QCOMPARE(shown.dates(), QStringList(4, u"Database not loaded"_s));
    // No connection: still nothing
    web.status = 500;
    shown.load->click();
    QTRY_VERIFY(shown.load->isEnabled());
    QCOMPARE(shown.status(), u"OpenSpool: Download failed: HTTP 500"_s);
    QCOMPARE(shown.dates(), QStringList(4, u"Database not loaded"_s));
    web.status = 200;
    shown.load->click();
    QTRY_VERIFY(shown.load->isEnabled());
    QCOMPARE(shown.status(), u"Databases loaded: OpenSpool, OpenPrintTag, TigerTag, Bambu Lab"_s);
    QCOMPARE(shown.dates(), (QStringList{u"Database of 03/12/2026"_s, u"Database of 03/12/2026"_s, u"Database of 02/01/2026"_s, u"Database of 02/01/2026"_s}));
    for (const QString &list : {u"brandCombo"_s, u"optBrand"_s})
        QCOMPARE(child<QComboBox>(list)->count(), 1);
    // Only what the lists preset is new
    QVERIFY(forms.at(5).isEmpty() && forms.at(6).isEmpty() && forms.at(9).isEmpty());
    forms[5] = u"PLA"_s;
    forms[6] = u"PLA Basic"_s;
    forms[9] = u"Generic"_s;
    QCOMPARE(formTexts(), forms);
}

void TestMainWindow::databasesSends()
{
    FakeOriginals web;
    changeProjects(&web);
    qputenv("OMNISPOOL_PROJECTS_URL", web.url().toUtf8());
    const auto restore = qScopeGuard([] { qputenv("OMNISPOOL_PROJECTS_URL", "http://127.0.0.1:9/"); });
    web.mute = QString::fromLatin1(FakeProjects::repository(Kind::TigerTag)) + u"/git-upload-pack"_s; // at first
    FakeDataCard card;
    FakeFwReader reader;
    reader.card = &card;
    ReaderDevice device(&reader);
    ReaderConnection *connection = m_window->connection();
    connection->attachDevice(&device);
    device.feed(QJsonDocument(reader.identity("ready")).toJson(QJsonDocument::Compact) + '\n');
    const QStringList forms = fillForms();
    DatabasesPage shown(m_window);
    auto &[page, load, send, cancel, bar, line] = shown;
    const QString old = u"Database of 02/01/2026"_s, changed = u"Database of 09/12/2026"_s;
    QTRY_VERIFY(send->isEnabled());
    QVERIFY(send->toolTip().isEmpty());
    send->click();
    QVERIFY(!send->isEnabled() && !load->isEnabled());
    // Stopped while it loads, too
    QTRY_VERIFY(web.requests.contains(web.mute));
    QCOMPARE(shown.status(), u"Loading TigerTag ..."_s);
    cancel->click();
    QVERIFY(send->isEnabled());
    QCOMPARE(shown.status(), u"Cancelled."_s);
    QVERIFY(card.saved.isEmpty());
    QCOMPARE(shown.dates(), (QStringList{changed, changed, old, old}));
    web.mute.clear();
    send->click();
    QTRY_VERIFY(send->isEnabled());
    QCOMPARE(shown.status(), u"Databases sent: OpenSpool, OpenPrintTag, TigerTag, Bambu Lab"_s);
    QCOMPARE(card.saved.size(), 8);
    QCOMPARE(card.saved.last(), u"originals/bambu.index"_s);
    // The app's own databases are the same
    for (const Kind kind : osc::database::Kinds) {
        QCOMPARE(card.dateOf(kind), "2026-12-09T00:00:00Z");
        QCOMPARE(card.files.value(QString::fromStdString(osc::originals::dataName(kind)))
                     + card.files.value(QString::fromStdString(osc::originals::indexName(kind))),
                 FakeOriginals::saved(kind, m_ownDir));
    }
    QCOMPARE(shown.dates(), QStringList(4, changed));
    QCOMPARE(changedLists().size(), 4);
    QCOMPARE(formTexts(), forms);
    // Long lines stay out of the log
    for (const QString &line : logText().split(u'\n'))
        QVERIFY2(line.size() < 1000, qPrintable(line.left(200)));
    send->click();
    QTRY_VERIFY(send->isEnabled());
    QCOMPARE(shown.status(), u"The display is up to date."_s);
    // Only for the tags used here
    card.files.clear();
    card.saved.clear();
    usedtags::setUsed(u"tigertag"_s, false);
    usedtags::setUsed(u"bambu"_s, false);
    send->click();
    QTRY_VERIFY(send->isEnabled());
    QCOMPARE(shown.status(), u"Databases sent: OpenSpool, OpenPrintTag"_s);
    QCOMPARE(card.saved.size(), 4);
    usedtags::setUsed(u"tigertag"_s, true);
    usedtags::setUsed(u"bambu"_s, true);
    // Only for the tags the display uses
    card.files.clear();
    card.saved.clear();
    card.unused = {u"openspool"_s, u"openprinttag"_s, u"bambu"_s};
    send->click();
    QTRY_VERIFY(send->isEnabled());
    QCOMPARE(shown.status(), u"Databases sent: TigerTag"_s);
    QCOMPARE(card.saved.size(), 2);
    card.unused = {};
    // The index still follows: the click shows
    bool isTaken = false;
    card.files.clear();
    card.saved.clear();
    const auto once = connect(bar, &QProgressBar::valueChanged, page, [&] {
        if (card.saved.size() != 1 || isTaken)
            return;
        shown.cancel->click();
        isTaken = shown.cancel->isVisible() && !shown.cancel->isEnabled();
    });
    send->click();
    QVERIFY(cancel->isEnabled());
    QTRY_VERIFY(send->isEnabled());
    disconnect(once);
    QVERIFY(isTaken);
    QCOMPARE(shown.status(), u"Cancelled."_s);
    QCOMPARE(card.saved.size(), 2);
    QVERIFY(cancel->isEnabled()); // for the next time
    card.there = false;
    send->click();
    QTRY_VERIFY(send->isEnabled());
    QCOMPARE(shown.status(), u"The display has no usable microSD card."_s);
    // Unplugged
    connection->close();
    QTRY_VERIFY(!send->isEnabled());
    QCOMPARE(send->toolTip(), u"Connect a display with current firmware first."_s);
}

// Asks only on a click
void TestMainWindow::versionCheck()
{
    FakeOriginals web;
    fillProjects(&web);
    qputenv("OMNISPOOL_PROJECTS_URL", web.url().toUtf8());
    const auto restore = qScopeGuard([] { qputenv("OMNISPOOL_PROJECTS_URL", "http://127.0.0.1:9/"); });
    FakeBrowser browser;
    const QString latest = u"repos/DatHardie/OmniSpool/releases/latest"_s, idle = u"Check for new version"_s;
    DatabasesPage shown(m_window);
    auto *check = child<QPushButton>(u"versionCheck"_s);
    QSignalSpy finished(shown.page, &SettingsPage::finished);
    settle();
    QVERIFY(web.requests.isEmpty() && check->isEnabled());
    bool own = false;
    for (const QLabel *label : check->parentWidget()->findChildren<QLabel *>())
        own = own || label->text() == u"Version 0.0.1"_s;
    QVERIFY(own);
    const auto ask = [&] {
        web.requests.clear();
        finished.clear();
        check->click();
        QCOMPARE(shown.status(), u"Asking GitHub for the latest release ..."_s);
        QVERIFY(!check->isEnabled());
        check->click();
        QTRY_VERIFY(check->isEnabled());
        QCOMPARE(web.requests.count(latest), 1);
    };
    const auto outcome = [&] { return finished.isEmpty() ? QVariant() : finished.takeFirst().constFirst(); };
    ask();
    QCOMPARE(shown.status(), u"There is no release yet."_s);
    QCOMPARE(outcome(), QVariant()); // no failure
    QCOMPARE(check->text(), idle);
    web.files[latest] = R"({"tag_name":"v0.0.1"})";
    ask();
    QCOMPARE(shown.status(), u"The latest release is version 0.0.1: no update needed."_s);
    QCOMPARE(outcome(), QVariant(true));
    QCOMPARE(check->text(), idle);
    web.status = 403;
    ask();
    QCOMPARE(shown.status(), u"The server answered with code 403."_s);
    QCOMPARE(outcome(), QVariant(false));
    QCOMPARE(check->text(), idle);
    QVERIFY(!check->property("primary").toBool());
    QVERIFY(browser.opened.isEmpty());

    // Beside a download, which goes on
    web.status = 200;
    web.setDate(Kind::TigerTag, u"2026-12-09T00:00:00Z"_s);
    web.mute = QString::fromLatin1(FakeProjects::repository(Kind::TigerTag)) + u"/git-upload-pack"_s;
    shown.load->click();
    QTRY_VERIFY(web.requests.contains(web.mute));
    web.files[latest] = R"({"tag_name":"v0.1.0","html_url":"https://example.com/"})";
    ask();
    QCOMPARE(shown.status(), u"Version 0.1.0 is available."_s);
    QCOMPARE(outcome(), QVariant(true));
    QVERIFY(!shown.bar->isHidden() && !shown.cancel->isHidden() && !shown.load->isEnabled());
    shown.cancel->click();
    QTRY_VERIFY(shown.load->isEnabled());

    // Then the button opens our page
    QCOMPARE(check->text(), u"Open download page"_s);
    QVERIFY(check->property("primary").toBool());
    web.requests.clear();
    finished.clear();
    check->click();
    const QStringList page{u"https://github.com/DatHardie/OmniSpool/releases/latest"_s};
    QCOMPARE(browser.opened, page);
    settle();
    QVERIFY(web.requests.isEmpty() && finished.isEmpty() && check->isEnabled());
    const FakeBrowser broken("missing");
    check->click();
    QCOMPARE(shown.status(), u"The browser did not open: "_s + page.first());
    QCOMPARE(outcome(), QVariant(false));

    // The next start knows nothing of it
    delete m_window;
    m_window = new MainWindow;
    m_device = new LoopbackDevice(m_window);
    DatabasesPage again(m_window);
    check = child<QPushButton>(u"versionCheck"_s);
    QCOMPARE(check->text(), idle);
    // No number: the user looks himself
    web.files[latest] = R"({"tag_name":"nightly"})";
    check->click();
    QTRY_VERIFY(check->isEnabled());
    QCOMPARE(again.status(), u"The latest release tells no version."_s);
    QCOMPARE(check->text(), u"Open download page"_s);
}

void TestMainWindow::openSpoolTooLargeForTag()
{
    connectLoopback();
    feedReader();
    fillOpenSpoolForm();
    // The check refuses, nothing is written
    FakeNtag small = ntagFake("NTAG213", "E1101200", 255, QByteArray(144, '\0'));
    child<QPushButton>(u"openSpoolWrite"_s)->click();
    answerCheck(small);
    QVERIFY2(logText().contains(u"OpenSpool: nothing written. The data does not fit on the NTAG213"_s),
             qPrintable(logText()));
    QVERIFY(m_device->takeWritten().isEmpty());
    QCOMPARE(small.writes, 0);
    // Empty already: a reset would not help
    QCOMPARE(logLinks(), QStringList{u"omnispool:analyse"_s});

    // Locked tag
    FakeNtag locked = ntagFake("NTAG215", "E1103E0F", 255, QByteArray(504, '\0'), "FFFF000000");
    child<QPushButton>(u"openSpoolWrite"_s)->click();
    answerCheck(locked);
    QVERIFY(logText().contains(u"locked (read-only)"_s));
    QVERIFY(m_device->takeWritten().isEmpty());

    // Old firmware: no check, so no write
    feedOldFirmware();
    child<QPushButton>(u"openSpoolWrite"_s)->click();
    QVERIFY(logText().contains(u"OmniSpool needs version 32 or newer"_s));
    QVERIFY(m_device->takeWritten().isEmpty());

    // Invalid form data: no command at all
    child<QLineEdit>(u"colorHex"_s)->setText(u"12"_s);
    child<QPushButton>(u"openSpoolWrite"_s)->click();
    QVERIFY(m_device->takeWritten().isEmpty());
    QVERIFY(logText().contains(u"Color code must have 6 hex digits"_s));
}

void TestMainWindow::openSpoolReadFillsForm()
{
    connectLoopback();
    OpenSpoolData d;
    d.brand = u"Prusament"_s;
    d.type = u"PETG"_s;
    d.colorHex = u"AABBCC"_s;
    d.minTemp = 230;
    d.maxTemp = 250;
    d.note = u"Regal 3"_s;
    QByteArray data = ndef::wrapTlv(openspool::toNdefMessage(d));
    data.resize(504, '\0');
    child<QPushButton>(u"openSpoolRead"_s)->click();
    answerSelect("04AABBCCDDEEFF", "ULTRALIGHT_NTAG", "00", "[]");
    QCOMPARE(sent().value(u"cmd").toString(), u"ntagread"_s);
    m_device->feedReply(ntagLine("NTAG215", "E1103E00", 255, data));
    QCOMPARE(child<QComboBox>(u"brandCombo"_s)->currentText(), u"Prusament"_s);
    // A long name shows its start
    QCOMPARE(child<QComboBox>(u"brandCombo"_s)->lineEdit()->cursorPosition(), 0);
    QCOMPARE(child<QComboBox>(u"typeCombo"_s)->currentText(), u"PETG"_s);
    QCOMPARE(child<QLineEdit>(u"colorHex"_s)->text(), u"AABBCC"_s);
    QCOMPARE(child<QSpinBox>(u"minTemp"_s)->value(), 230);
    QCOMPARE(child<QSpinBox>(u"maxTemp"_s)->value(), 250);
    QCOMPARE(child<QLineEdit>(u"noteEdit"_s)->text(), u"Regal 3"_s);
    QVERIFY(logText().contains(u"OpenSpool data read."_s));
    QVERIFY(!logText().contains(u"Protected"_s) && !logText().contains(u"Locked"_s));
}

void TestMainWindow::closingAsksWhileWorking()
{
    const auto close = [this](QMessageBox::StandardButton button) {
        QString text;
        QTimer::singleShot(0, [&text, button] {
            if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                text = box->text();
                box->button(button)->click();
            }
        });
        m_window->close();
        QCoreApplication::processEvents();
        return text;
    };
    m_window->show();
    // Nothing runs: it closes at once
    QVERIFY(close(QMessageBox::No).isEmpty());
    QVERIFY(!m_window->isVisible());
    m_window->show();
    connectLoopback();
    feedReader();
    fillOpenSpoolForm();
    child<QPushButton>(u"openSpoolWrite"_s)->click();
    QVERIFY(m_window->connection()->processes()->isActive());
    const QString asked = close(QMessageBox::No);
    QVERIFY2(asked.contains(u"is still running"_s), qPrintable(asked));
    QVERIFY2(asked.contains(u"it is writing"_s), qPrintable(asked)); // it may only read
    QVERIFY(m_window->isVisible());
    QVERIFY(!close(QMessageBox::Yes).isEmpty());
    QVERIFY(!m_window->isVisible());
}

void TestMainWindow::openSpoolReadRejectsOtherContent()
{
    connectLoopback();
    child<QPushButton>(u"openSpoolRead"_s)->click();
    answerSelect("04AABBCCDDEEFF", "ULTRALIGHT_NTAG", "00", "[]");
    m_device->takeWritten();
    m_device->feedReply(ntagLine("NTAG215", "E1103E00", 255, QByteArray::fromHex("0300FE") + QByteArray(501, '\0')));
    QVERIFY(logText().contains(u"The tag holds no OpenSpool data."_s));

    QByteArray text = ndef::wrapTlv(ndef::encodeMessage({{0x01, "T"_ba, "\x02" "enHallo"_ba}}));
    text.resize(504, '\0');
    child<QPushButton>(u"openSpoolRead"_s)->click();
    answerSelect("04AABBCCDDEEFF", "ULTRALIGHT_NTAG", "00", "[]");
    m_device->takeWritten();
    m_device->feedReply(ntagLine("NTAG215", "E1103E00", 255, text));
    QVERIFY(logText().contains(u"not an OpenSpool tag"_s));
    QCOMPARE(child<QLineEdit>(u"colorHex"_s)->text(), QString());
}

void TestMainWindow::removeProtectionFromUnprotectedTag()
{
    connectLoopback();
    feedReader();
    FakeNtag tag = ntagFake("NTAG215", "E1103E00", 255, QByteArray(504, '\0'));
    child<QPushButton>(u"removeProtection"_s)->click();
    answerCheck(tag);
    QVERIFY(logText().contains(u"has no password protection"_s));
    QVERIFY(m_device->takeWritten().isEmpty());
    QCOMPARE(tag.writes, 0);
}

void TestMainWindow::ntagDiagnostics()
{
    connectLoopback();
    OpenSpoolData d;
    d.brand = u"X"_s;
    d.type = u"PLA"_s;
    d.colorHex = u"000000"_s;
    d.minTemp = d.maxTemp = 200;
    QByteArray data = ndef::wrapTlv(openspool::toNdefMessage(d));
    data.resize(504, '\0');
    child<QPushButton>(u"ntagButton"_s)->click();
    answerSelect("04AABBCCDDEEFF", "ULTRALIGHT_NTAG", "00", "[]");
    const QJsonObject read = sent();
    QCOMPARE(read.value(u"cmd").toString(), u"ntagread"_s);
    QCOMPARE(read.value(u"uid").toString(), u"04AABBCCDDEEFF"_s);
    m_device->feedReply(ntagLine("NTAG215", "E1103E00", 2, data));
    const QString out = child<QPlainTextEdit>(u"toolsOutput"_s)->toPlainText();
    QVERIFY2(out.contains(u"NTAG215, UID 04AABBCCDDEEFF"_s), qPrintable(out));
    QVERIFY(out.contains(u"password for writing (from page 2)"_s));
    QVERIFY(out.contains(u"type \"application/json\""_s));
    QVERIFY(out.contains(u"    4: "_s));
    QVERIFY(out.contains(u"  128: "_s));
}

void TestMainWindow::ntagDiagnosticsRefuses()
{
    connectLoopback();
    feedReader();
    m_device->takeWritten();
    auto *out = child<QPlainTextEdit>(u"toolsOutput"_s);
    auto *button = child<QPushButton>(u"ntagButton"_s);
    const auto fails = [&](const QJsonObject &cmd, const QString &code, const QString &message) {
        reply(cmd, {{u"status"_s, u"error"_s}, {u"code"_s, code}, {u"message"_s, message}});
    };
    button->click();
    fails(sent(), u"no_tag"_s, u"No tag detected (timeout)"_s);
    QVERIFY(out->toPlainText().endsWith(u"Error: No tag on the reader."_s));
    // Another tag was put on after the select
    button->click();
    answerSelect("04AABBCCDDEEFF", "ULTRALIGHT_NTAG", "00", "[]");
    fails(sent(), u"tag_mismatch"_s, u"Other tag"_s);
    QVERIFY2(out->toPlainText().endsWith(u"Error: Other tag"_s), qPrintable(out->toPlainText()));
    QVERIFY(!out->toPlainText().contains(u"NDEF memory"_s));
    // An NFC-V tag is not read
    button->click();
    answerSelect("E004010011223344", "ISO15693", "", nullptr);
    QVERIFY2(out->toPlainText().contains(u"Error: This is no NTAG213/215/216 tag"_s), qPrintable(out->toPlainText()));
    QVERIFY(m_device->takeWritten().isEmpty());
}

void TestMainWindow::oldFirmwareWarning()
{
    connectLoopback();
    m_device->feed(R"({"status":"ready","device":"OmniSpool-ESP8266","fw":9})" "\n");
    QCOMPARE(logText().count(u"older than this program"_s), 1);
    for (int protocol = 2; protocol < SP_PROTOCOL_VERSION; ++protocol) {
        m_device->feed(R"({"status":"ready","device":"OmniSpool-ESP8266","fw":10,"proto":)"
                       + QByteArray::number(protocol) + "}\n");
        QCOMPARE(logText().count(u"older than this program"_s), protocol);
    }
    const qsizetype warnings = SP_PROTOCOL_VERSION - 1;
    QCOMPARE(logText().count(u"older than this program"_s), warnings);
    m_device->feed(R"({"status":"ready","device":"OmniSpool-ESP8266","fw":32,"proto":)"
                   + QByteArray::number(SP_PROTOCOL_VERSION) + "}\n");
    m_device->feed(R"({"status":"ready","device":"OmniSpool-ESP8266","fw":40,"proto":)"
                   + QByteArray::number(SP_PROTOCOL_VERSION + 1) + "}\n");
    QCOMPARE(logText().count(u"older than this program"_s), warnings);
    // Same check via the automatic ping
    m_window->connection()->scheduleGreeting(0);
    QTRY_VERIFY(m_window->connection()->isBusy());
    m_device->feedReply(R"({"status":"ok","device":"OmniSpool-ESP8266","fw":9})" "\n");
    QCOMPARE(logText().count(u"older than this program"_s), warnings + 1);
    // Said once, ready only with a chip
    QCOMPARE(logText().count(u"Reader connected."_s), 1);
    QCOMPARE(logText().count(u"Reader ready."_s), 0);
}

void TestMainWindow::readerStateIsTold()
{
    const auto *last = child<ui::ElidedLabel>(u"lastMessage"_s);
    const auto state = [this] {
        QString title, detail;
        m_window->findChild<ReaderPanel *>()->state(&title, &detail);
        // The side bar has the same
        const auto *button = child<QAbstractButton>(u"readerButton"_s);
        return button->text() == title && button->toolTip() == detail ? title + u": "_s + detail : button->text();
    };
    connectLoopback();
    m_window->connection()->scheduleGreeting(0, 50);
    QTRY_VERIFY2(state().startsWith(u"Connecting ...: "_s), qPrintable(state()));
    // Another firmware, or none
    QTRY_COMPARE(state(), u"Connected: No answer from the reader"_s);
    // Without a chip; board without cfgset
    m_device->feed(R"({"status":"ready","device":"OmniSpool","fw":64,"proto":)" + QByteArray::number(SP_PROTOCOL_VERSION)
                   + R"(,"mcu":"ESP8266","readers":[{}],"cmds":["ping"]})" "\n");
    QCOMPARE(state(), u"Connected: No RFID reader found"_s);
    QCOMPARE(last->fullText(), u"Reader connected."_s);
    // The app's remark stays after it
    m_device->feed(R"({"status":"ready","device":"OmniSpool","fw":40,"proto":16,"mcu":"ESP8266","cmds":["ping"],)"
                   R"("readers":[{"chip":"MFRC522","ver":"92","rf":["14a"],"bus":"spi"}]})" "\n");
    QVERIFY(state().startsWith(u"Reader ready: "_s));
    QVERIFY(logText().contains(u"Reader ready."_s));
    QVERIFY(logText().contains(u"The reader firmware is older than this program."_s));
    QCOMPARE(last->fullText(), u"This program has no firmware for the ESP8266."_s);
    // Too old for this program
    m_device->feed(R"({"status":"ready","device":"OmniSpool","fw":31,"proto":15,"mcu":"ESP8266","cmds":["ping"]})" "\n");
    QCOMPARE(state(), u"Connected: Firmware too old"_s);
}

// No picture of pins perhaps not used
void TestMainWindow::wiringOfFoundReader()
{
    const QByteArray found = R"([{"chip":"MFRC522","ver":"92","rf":["14a"],"raw":["crc","bits","nocrc"],"bus":"spi"}])";
    auto *box = child<QWidget>(u"wiringBox"_s);
    auto *ss = child<QComboBox>(u"pin_SDA / SS"_s);
    const int usual = ss->currentData().toInt();
    QVERIFY(!box->isHidden());
    connectLoopback();
    feedReaderSetting(found);
    QVERIFY(!box->isHidden() && child<QWidget>(u"pinsBox"_s)->isHidden());
    m_window->connection()->close();
    ss->setCurrentIndex(ss->findData(usual == 4 ? 5 : 4));
    QVERIFY(!box->isHidden());
    connectLoopback();
    feedReaderSetting(found);
    QVERIFY(box->isHidden());
    // Sent by the app: these are its pins
    m_window->connection()->close();
    connectLoopback();
    feedReaderSetting("[{}]");
    QVERIFY(!box->isHidden());
    for (const QJsonObject &line : sentLines())
        reply(line, {{u"status"_s, u"ok"_s}});
    feedReaderSetting(found);
    QVERIFY(!box->isHidden());
}

void TestMainWindow::actionsBeforeIdentification()
{
    connectLoopback();
    // No "ready" yet: wait, not "old firmware"
    auto *tools = child<QPlainTextEdit>(u"toolsOutput"_s);
    auto *analysis = child<QPlainTextEdit>(u"toolsOutput"_s);
    child<QPushButton>(u"resetTagButton"_s)->click();
    QVERIFY(tools->toPlainText().contains(u"has not identified itself yet"_s));
    tools->clear();
    child<QPushButton>(u"analyseButton"_s)->click();
    QCOMPARE(analysis->toPlainText().count(u"has not identified itself yet"_s), 1);
    for (const QString &name : {u"tigerRead"_s, u"optRead"_s}) {
        child<QPlainTextEdit>(u"log"_s)->clear();
        child<QPushButton>(name)->click();
        QCOMPARE(logText().count(u"has not identified itself yet"_s), 1);
    }
    child<QPlainTextEdit>(u"log"_s)->clear();
    child<QPushButton>(u"spoolmanFind"_s)->click();
    QVERIFY(logText().contains(u"has not identified itself yet"_s));
    QVERIFY(!logText().contains(u"needs version"_s));
    QVERIFY(!tools->toPlainText().contains(u"needs version"_s));
    QVERIFY(!analysis->toPlainText().contains(u"needs version"_s));
    QVERIFY(m_device->takeWritten().isEmpty());

    // Old firmware: the firmware messages
    feedOldFirmware();
    child<QPushButton>(u"resetTagButton"_s)->click();
    QVERIFY(tools->toPlainText().contains(u"OmniSpool needs version 32 or newer"_s));
    child<QPushButton>(u"spoolmanFind"_s)->click();
    QVERIFY(logText().contains(u"OmniSpool needs version 32 or newer"_s));
    QVERIFY(m_device->takeWritten().isEmpty());

    // Current firmware: the reset starts with "select"
    feedReader();
    child<QPushButton>(u"resetTagButton"_s)->click();
    QCOMPARE(sent().value(u"cmd"_s).toString(), u"select"_s);
}

void TestMainWindow::progressInMessageLine()
{
    auto *status = child<MessageLine>(u"messageLine"_s)->findChild<ProcessStatus *>(u"processStatus"_s);
    QVERIFY(status);
    QCOMPARE(status->text(), QString()); // no reader
    QCOMPARE(status->percent(), -1);
    const int idleHeight = child<MessageLine>(u"messageLine"_s)->sizeHint().height();
    connectLoopback();
    m_device->feed(R"({"status":"ready","device":"D","fw":32,"proto":16,)"
                   R"("cmds":["ping","subscribe","scan","select","mfcread"],"events":["progress"]})" "\n");
    QCOMPARE(m_device->takeWritten(),
             QByteArray(R"({"cmd":"subscribe","events":["progress"],"id":1})" "\n"));
    m_device->feed(R"({"status":"ok","cmd":"subscribe","id":1,"events":["progress"]})" "\n");
    QVERIFY(!m_window->connection()->isBusy());
    QTRY_COMPARE(status->text(), QString());
    QVERIFY(status->isHidden());

    QTest::mouseClick(child<QPushButton>(u"scanButton"_s), Qt::LeftButton);
    FakeClassic tag(64);
    QCOMPARE(dialogsDuring([&] { answerCheck(tag); }, {u"Start scan"_s}).size(), 1);
    const QByteArray id = QByteArray::number(sent().value(u"id"_s).toInt());
    // Busy without known length
    QCOMPARE(status->text(), u"Sector scan"_s);
    QCOMPARE(status->percent(), 0);
    // Invalid progress values are ignored
    for (const char *bad : {R"({"status":"event","event":"progress","done":5,"total":3})",
                            R"({"status":"event","event":"progress","done":-1,"total":3})",
                            R"({"status":"event","event":"progress","done":1,"total":0})",
                            R"({"status":"event","event":"progress","done":"1","total":15})",
                            R"({"status":"event","event":"progress","done":1.5,"total":15})",
                            R"({"status":"event","event":"progress"})",
                            R"({"status":"event","event":"other","done":1,"total":15})"}) {
        m_device->feed(QByteArray(bad) + '\n');
        QVERIFY2(status->percent() == 0, bad);
    }
    m_device->feed(R"({"status":"event","event":"progress","cmd":"scan","id":)" + id
                   + R"(,"done":3,"total":15})" "\n");
    QVERIFY(m_window->connection()->isBusy());
    QCOMPARE(status->text(), u"Sector scan"_s);
    QCOMPARE(status->percent(), 20);
    // Same height with the bar shown
    QCOMPARE(child<MessageLine>(u"messageLine"_s)->sizeHint().height(), idleHeight);
    m_device->feed(R"({"status":"ok","cmd":"scan","id":)" + id
                   + R"(,"uid":"AA","type":"MIFARE_1K","sectors":[]})" "\n");
    QVERIFY(!m_window->connection()->isBusy());
    QTRY_COMPARE(status->text(), QString());
    QVERIFY(status->isHidden());
    QCOMPARE(status->percent(), -1);
    // Progress without a running action is ignored
    m_device->feed(R"({"status":"event","event":"progress","done":1,"total":15})" "\n");
    QCOMPARE(status->percent(), -1);

    // Processes of all tabs, newest on top
    ProcessTracker *p = m_window->connection()->processes();
    const int outer = p->begin(u"Outer"_s);
    p->progress(outer, 1, 4);
    QCOMPARE(status->text(), u"Outer"_s);
    QCOMPARE(status->percent(), 25);
    const int inner = p->begin(u"Inner"_s);
    QCOMPARE(status->text(), u"Inner"_s);
    QCOMPARE(status->percent(), 0);
    p->end(inner);
    QCOMPARE(status->text(), u"Outer"_s);
    p->end(outer);
    QTRY_COMPARE(status->text(), QString());
    QVERIFY(status->isHidden());

    // Name, step, then the bar at the right
    ProcessStatus own(m_window->connection());
    own.resize(900, own.sizeHint().height());
    own.show();
    QVERIFY(QTest::qWaitForWindowExposed(&own));
    auto *name = own.findChild<QLabel *>(u"processLabel"_s);
    auto *step = own.findChild<QLabel *>(u"processStep"_s);
    auto *progress = own.findChild<QProgressBar *>(u"processBar"_s);
    QVERIFY(name && step && progress);
    const int gap = own.layout()->spacing();
    const auto rightAligned = [&] {
        return progress->geometry().right() == own.contentsRect().right();
    };
    const auto adjacent = [&] {
        return step->geometry().left() == name->geometry().right() + 1 + gap
            && progress->geometry().left() == step->geometry().right() + 1 + gap;
    };
    QCOMPARE(own.step(), QString());
    QVERIFY(step->isHidden());
    const int job = p->begin(u"Analyse tag"_s);
    QCOMPARE(status->step(), QString());
    // Without a step: name next to the bar
    QTRY_VERIFY(rightAligned());
    QVERIFY(step->isHidden());
    QCOMPARE(progress->geometry().left(), name->geometry().right() + 1 + gap);
    const QString text = u"Sector 3: try key A 2 of 5"_s;
    p->setStep(job, text);
    QCOMPARE(status->step(), text);
    QCOMPARE(own.step(), text);
    QVERIFY(!step->isHidden());
    QTRY_VERIFY(adjacent());
    QVERIFY(rightAligned());
    QCOMPARE(name->y(), step->y());
    QCOMPARE(name->x(), 0);
    QVERIFY(step->width() >= step->sizeHint().width());
    QCOMPARE(step->text(), text);
    QCOMPARE(step->toolTip(), QString());
    // Fractional font sizes: short text stays whole
    const QFont font = own.font();
    for (const qreal size : {8.3, 9.7, 10.5, 11.3, 12.9, 14.6}) {
        QFont f = font;
        f.setPointSizeF(size);
        f.setHintingPreference(QFont::PreferNoHinting); // fractional advances
        own.setFont(f);
        QTRY_VERIFY(step->width() >= step->sizeHint().width());
        QVERIFY2(step->text() == text, qPrintable(u"%1 pt: %2"_s.arg(size).arg(step->text())));
        QVERIFY(adjacent());
    }
    own.setFont(font);
    QTRY_VERIFY(step->width() >= step->sizeHint().width());
    QCOMPARE(step->text(), text);
    QVERIFY(adjacent());
    const int barWidth = progress->width();
    // Long text elided, full text as tooltip
    const QString longText = u"Sector 3: "_s + u"x"_s.repeated(400);
    p->setStep(job, longText);
    QCOMPARE(own.step(), longText);
    QTRY_VERIFY(step->text() != longText);
    QCOMPARE(name->x(), 0);
    QVERIFY(adjacent());
    QVERIFY(rightAligned());
    QVERIFY(step->text().size() < longText.size());
    QCOMPARE(step->toolTip(), longText);
    QCOMPARE(progress->width(), barWidth);
    QVERIFY(own.sizeHint().width() > own.width());
    QVERIFY(own.minimumSizeHint().width() < 400); // never forces the window wider
    // Narrower: shorter, wider again: whole short text
    const qsizetype wide = step->text().size();
    own.resize(500, own.height());
    QTRY_VERIFY(step->text().size() < wide);
    QVERIFY(adjacent());
    QCOMPARE(progress->width(), barWidth);
    p->setStep(job, text);
    own.resize(900, own.height());
    QTRY_COMPARE(step->text(), text);
    QCOMPARE(name->x(), 0);
    QVERIFY(adjacent());
    QVERIFY(rightAligned());
    QCOMPARE(step->toolTip(), QString());
    // Empty step hides the label again
    p->setStep(job, QString());
    QVERIFY(step->isHidden());
    QTRY_COMPARE(progress->geometry().left(), name->geometry().right() + 1 + gap);
    // Step gone with the process
    p->setStep(job, text);
    p->end(job);
    QTRY_COMPARE(own.text(), QString());
    QCOMPARE(own.step(), QString());
    QVERIFY(step->isHidden());
    QCOMPARE(status->step(), QString());
    // Nor without a reader
    m_window->connection()->close();
    QTRY_COMPARE(own.text(), QString());
}

void TestMainWindow::processStatusFollowsWriteCheck()
{
    auto *status = m_window->findChild<ProcessStatus *>(u"processStatus"_s);
    QVERIFY(status);
    connectLoopback();
    feedReader();
    fillOpenSpoolForm();
    FakeClassic card(64);
    child<QPushButton>(u"openSpoolWrite"_s)->click();
    // Visible from every tab
    m_window->showPage(MainWindow::Page::Tools);
    QVERIFY(!child<QStackedWidget>(u"pages"_s)->isAncestorOf(status));
    QCOMPARE(status->text(), u"OpenSpool: checking the tag"_s);
    QCOMPARE(status->step(), u"Identify the tag"_s);
    QCOMPARE(status->percent(), 0);
    // select, keychain, then sector reads
    for (int i = 0; i < 200 && status->percent() <= 0; ++i) {
        const QJsonObject cmd = sent();
        if (cmd.isEmpty()) {
            QTest::qWait(1);
            continue;
        }
        m_device->feed(QJsonDocument(card.handle(cmd)).toJson(QJsonDocument::Compact) + '\n');
    }
    QCOMPARE(status->text(), u"OpenSpool: checking the tag"_s);
    QCOMPARE(status->percent(), 100 / 16);
    // Sector 0 done, sector 1 next
    QVERIFY2(status->step().startsWith(u"Sector 1: try key A 1 of "_s), qPrintable(status->step()));
    answerCheck(card);
    // The write flow follows
    QVERIFY(status->text() != u"OpenSpool: checking the tag"_s);
    answerSelect("3A1C6DAE", "MIFARE_1K", "08", "[]");
    QCOMPARE(status->text(), u"Write MIFARE Classic tag"_s);
    BarCheck bar(m_window->connection()->processes());
    QVERIFY(answerFake(card).isEmpty());
    QVERIFY(bar.steps.size() >= 3 && bar.steps.last() >= 80);
    QVERIFY(logText().contains(u"OpenSpool data written"_s));
    QTRY_COMPARE(status->text(), QString());

    // NTAG: one bar, no text twice
    FakeNtag ntag(u"NTAG215"_s);
    m_window->showPage(MainWindow::Page::OpenSpool);
    child<QPushButton>(u"openSpoolWrite"_s)->click();
    answerCheck(ntag);
    m_device->feed(QJsonDocument(ntag.handle(sent())).toJson(QJsonDocument::Compact) + '\n');
    for (int before = 0; m_window->connection()->isBusy(); before = status->percent()) {
        QCOMPARE(status->text(), u"Write OpenSpool tag"_s);
        QCOMPARE(status->step(), QString());
        QVERIFY(status->percent() >= before);
        m_device->feed(QJsonDocument(ntag.handle(sent())).toJson(QJsonDocument::Compact) + '\n');
    }
    QCOMPARE(logText().count(u"OpenSpool data written"_s), 2);
    QTRY_COMPARE(status->text(), QString());
}

void TestMainWindow::passwordMenu()
{
    auto *exportAction = child<QPushButton>(u"exportPasswords"_s);
    auto *importAction = child<QPushButton>(u"importPasswords"_s);
    QCOMPARE(importAction->isEnabled(), exportcrypto::available());
    // Nothing saved: nothing to export
    QVERIFY(!exportAction->isEnabled());
    PasswordStore *store = m_window->passwordStore();
    store->add(NtagPassword::fromHex(u"Shelf"_s, u"11223344AABB"_s), [](bool, const QString &) {});
    QTRY_VERIFY(store->contains(u"Shelf"_s));
    QCOMPARE(exportAction->isEnabled(), exportcrypto::available());
    store->remove(u"Shelf"_s, [](bool, const QString &) {});
    QTRY_VERIFY(!store->contains(u"Shelf"_s));
    QVERIFY(!exportAction->isEnabled());
}

QTEST_MAIN(TestMainWindow)
#include "tst_mainwindow.moc"

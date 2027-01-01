// Renders the README screenshots (docs/screenshots).
// Saves only with OMNISPOOL_UPDATE_SCREENSHOTS=1, see CONTRIBUTING.md.
#include "core/firmwareflasher.h"
#include "core/ndef.h"
#include "core/ntag.h"
#include "core/openspool.h"
#include "core/readerconnection.h"
#include "fakespoolman.h"
#include "loopbackdevice.h"
#include "mainwindow.h"
#include "qtcore.h"
#include "realoriginals.h"
#include "ui/colorboard.h"
#include "ui/ntagprotectionbox.h"
#include "ui/processstatus.h"
#include "ui/readerpanel.h"
#include "ui/theme.h"
#include "ui/wiringview.h"

#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPlainTextEdit>
#include <QScrollBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QSettings>
#include <QStackedWidget>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTest>
#include <QTextBlock>
#include <QTextCursor>
#include <QTimer>
#include <QTranslator>

using namespace Qt::StringLiterals;

class TestScreenshots : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void spoolman();
    void openSpool();
    void openPrintTag();
    void tigerTag();
    void bambu();
    void tools();
    void settings();
    void reader();

private:
    template<typename T>
    T *child(const QString &name) const
    {
        T *w = m_window->findChild<T *>(name);
        if (!w)
            qFatal("Widget %s not found", qPrintable(name));
        return w;
    }
    // The page's own widget
    QWidget *show(MainWindow::Page page);
    static void pick(QWidget *page, const QString &combo, const QString &text); // as a user
    static void pickTile(QWidget *page, const QString &name);
    // New rows and wrapped texts take several rounds
    static void settle();
    void save(const QString &name);
    // Reply to ntagread, also for page ranges
    static QByteArray ntagLine(const QJsonObject &cmd);

    QTemporaryDir m_settingsDir;
    QTranslator m_german;
    MainWindow *m_window = nullptr;
    LoopbackDevice *m_device = nullptr;
};

void TestScreenshots::initTestCase()
{
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settingsDir.path());
    QCoreApplication::setOrganizationName(u"OmniSpoolScreenshots"_s);
    QCoreApplication::setApplicationVersion(u"0.0.1"_s);
    if (qEnvironmentVariable("OMNISPOOL_SCREENSHOT_LANG") == u"de") {
        QVERIFY(m_german.load(QDir(QStringLiteral(OMNISPOOL_QM_DIR)).filePath(u"OmniSpool_de.qm"_s)));
        QCoreApplication::installTranslator(&m_german);
    }
    QLocale::setDefault(QLocale(m_german.isEmpty() ? QLocale::English : QLocale::German));
    // No update notice in the pictures
    qputenv("OMNISPOOL_FIRMWARE_DIR",
            QDir::toNativeSeparators(m_settingsDir.filePath(u"no-firmware"_s)).toUtf8());
    // No own scans or databases in the pictures
    qputenv("OMNISPOOL_BAMBU_SCANS_DIR",
            QDir::toNativeSeparators(m_settingsDir.filePath(u"no-scans"_s)).toUtf8());
    qputenv("OMNISPOOL_ORIGINALS_DIR",
            QDir::toNativeSeparators(m_settingsDir.filePath(u"no-originals"_s)).toUtf8());
    qunsetenv("OMNISPOOL_SHIPPED_ORIGINALS_DIR"); // the program's own, next to it
    NEED_ORIGINALS();
}

void TestScreenshots::init()
{
    QSettings().clear();
    theme::setSetting(qEnvironmentVariable("OMNISPOOL_SCREENSHOT_LOOK") == u"light" ? theme::Mode::Light : theme::Mode::Dark);
    m_window = new MainWindow;
    m_device = new LoopbackDevice(m_window);
    // No real ports in the pictures
    auto *port = child<QComboBox>(u"portCombo"_s);
    m_window->findChild<ReaderPanel *>()->findChild<QTimer *>(u"portTimer"_s)->stop();
    port->clear();
    child<ReaderPanel>(u"readerPanel"_s)->showPorts({std::pair{u"ttyUSB0"_s, u"ttyUSB0 - USB Serial"_s}});
    FirmwareFlasher::setPortSource([] {
        return QList<FirmwareFlasher::Port>{{u"ttyUSB0"_s, u"/dev/ttyUSB0"_s, 0x1a86, 0x7523, {}}};
    });
    m_window->connection()->attachDevice(m_device);
    // Same identification as firmware 42
    m_device->feed(R"({"status":"ready","device":"OmniSpool-ESP8266","fw":42,"proto":)"
                   + QByteArray::number(SP_PROTOCOL_VERSION) + R"(,"mcu":"ESP8266","cmds":["ping","subscribe","scan",)"
                   R"("ntagread","ntagwrite","ntagprotect","ntagunprotect",)"
                   R"("ntaglock","select","mfcread","mfcwrite","raw","field","mfcwprobe","cfgget","cfgset","i15inv","i15xfer"],)"
                   R"("readers":[{"chip":"MFRC522","ver":"92","rf":["14a"],"raw":["crc","bits","nocrc"],"bus":"spi"}],)"
                   R"("chips":["mfrc522","pn532","clrc663","pn5180","pn7150","pn7160","st25r3916"],)"
                   R"("maxline":300,"maxdata":300,"events":["progress"]})" "\n");
    QVERIFY(m_window->connection()->isBusy()); // automatic subscription
    m_device->feed(R"({"status":"ok","cmd":"subscribe","id":1,"events":["progress"]})" "\n");
    QVERIFY(!m_window->connection()->isBusy());
    // Message line back to idle
    auto *status = m_window->findChild<ProcessStatus *>(u"processStatus"_s);
    QVERIFY(status);
    QTRY_COMPARE(status->percent(), -1);
    m_window->show();
    m_window->resize(MainWindow::StartSize); // the same on every screen
    QVERIFY(QTest::qWaitForWindowExposed(m_window));
}

void TestScreenshots::cleanup()
{
    delete m_window;
    m_window = nullptr;
}

QWidget *TestScreenshots::show(MainWindow::Page page)
{
    m_window->showPage(page);
    return child<QStackedWidget>(u"pages"_s)->currentWidget();
}

void TestScreenshots::pick(QWidget *page, const QString &combo, const QString &text)
{
    auto *box = page->findChild<QComboBox *>(combo);
    QVERIFY2(box, qPrintable(combo));
    const int index = box->findText(text);
    QVERIFY2(index >= 0, qPrintable(text));
    box->setCurrentIndex(index);
    emit box->activated(index);
}

void TestScreenshots::pickTile(QWidget *page, const QString &name)
{
    auto *board = page->findChild<ColorBoard *>();
    QVERIFY(board);
    const int index = board->indexOf(name);
    QVERIFY2(index >= 0, qPrintable(name));
    board->reveal(index);
    settle();
    QTest::mouseClick(board, Qt::LeftButton, {}, board->tileRect(index).center());
}

void TestScreenshots::settle()
{
    for (int i = 0; i < 5; ++i)
        QCoreApplication::processEvents();
}

void TestScreenshots::save(const QString &name)
{
    QWidget *widget = m_window;
    // No frame around whatever has the focus
    if (QWidget *focus = QApplication::focusWidget())
        focus->clearFocus();
    settle();
    for (const QLabel *label : widget->findChildren<QLabel *>()) {
        if (label->isVisible() && label->wordWrap())
            QVERIFY2(label->height() >= label->heightForWidth(label->width()), qPrintable(label->text()));
    }
    // The same picture at any time of day
    static const QRegularExpression stamp(u"^\\d\\d:\\d\\d:\\d\\d  "_s);
    const QList<QPlainTextEdit *> logs = widget->findChildren<QPlainTextEdit *>();
    for (QPlainTextEdit *log : logs) {
        for (QTextBlock line = log->document()->begin(); line.isValid(); line = line.next()) {
            if (!stamp.match(line.text()).hasMatch())
                continue;
            QTextCursor time(line);
            time.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor, 8);
            time.insertText(u"12:00:00"_s);
        }
    }
    QVERIFY(!QApplication::focusWidget());
    for (const QPushButton *button : widget->findChildren<QPushButton *>())
        QVERIFY2(!button->isDefault(), qPrintable(button->text())); // framed, too
    const QImage image = widget->grab().toImage();
    QVERIFY(!image.isNull());
    QCOMPARE(image.size(), widget->size() * widget->devicePixelRatio());
    // Rendered content, not one flat color
    QVERIFY(image.pixel(5, 5) != image.pixel(image.width() / 2, image.height() / 2)
            || image.pixel(5, 5) != image.pixel(image.width() - 5, image.height() - 5));
    if (qEnvironmentVariableIntValue("OMNISPOOL_UPDATE_SCREENSHOTS") != 1)
        return;
    const QString dir = qEnvironmentVariable("OMNISPOOL_SCREENSHOT_DIR");
    QVERIFY2(!dir.isEmpty(), "OMNISPOOL_SCREENSHOT_DIR not set");
    QVERIFY(QDir().mkpath(dir));
    QVERIFY(image.save(QDir(dir).filePath(name + u".png"_s)));
    qInfo("Saved %s.png", qPrintable(name));
}

QByteArray TestScreenshots::ntagLine(const QJsonObject &cmd)
{
    OpenSpoolData d;
    d.type = u"PETG"_s;
    d.brand = u"Prusament"_s;
    d.colorHex = u"2B2B2E"_s;
    d.minTemp = 240;
    d.maxTemp = 260;
    d.colorName = u"Prusa Galaxy Black"_s;
    d.weight = u"1000"_s;
    d.diameter = u"1.75"_s;
    QByteArray data = ndef::wrapTlv(openspool::toNdefMessage(d));
    data.append(QByteArray(496 - data.size(), '\0'));
    if (cmd.contains(u"page"_s))
        data = data.mid((cmd.value(u"page"_s).toInt() - 4) * 4, cmd.value(u"count"_s).toInt() * 4);
    QJsonObject o{{u"status"_s, u"ok"_s}, {u"uid"_s, u"04A1B2C3D4E5F6"_s},
                        {u"type"_s, u"ULTRALIGHT_NTAG"_s}, {u"model"_s, u"NTAG215"_s}, {u"pages"_s, 135},
                        {u"cc"_s, QString::fromLatin1(ntag::defaultCc(u"NTAG215"_s).toHex().toUpper())},
                        {u"lock"_s, u"0000000000"_s}, {u"auth0"_s, 2}, {u"access"_s, 0},
                        {u"data"_s, QString::fromLatin1(data.toHex().toUpper())}};
    o.insert(u"id"_s, cmd.value(u"id"_s));
    return QJsonDocument(o).toJson(QJsonDocument::Compact) + '\n';
}

// Colors and weights as in SpoolmanDB
void TestScreenshots::spoolman()
{
    const struct {
        int id;
        const char *name;
        const char *color;
        double rest;
        bool tag;
        const char *location;
    } spools[] = {{12, "Jungle Green", "007850", 640, true, "Shelf 1"},   {14, "Prusa Orange", "F25A0C", 1000, false, "Shelf 2"},
                  {17, "Chalky Blue", "7A9FAE", 215, true, "Dry box"},    {18, "Mango Yellow", "F8BC0E", 870, true, "Shelf 1"},
                  {21, "Lipstick Red", "BE2A33", 90, true, ""},           {22, "Signal White", "ECE9E8", 1000, false, "Shelf 2"},
                  {23, "Prusa Galaxy Black", "4E4849", 455, true, "Shelf 2"}, {25, "Pistachio Green", "9AAA85", 730, false, ""}};
    QJsonArray list;
    for (const auto &s : spools) {
        QJsonArray tags;
        if (s.tag)
            tags.append(QJsonObject{{u"uid"_s, u"04A1B2C3D4E5%1"_s.arg(s.id)}, {u"format"_s, u"ntag"_s}});
        list.append(QJsonObject{{u"id"_s, s.id},
                                {u"filament"_s, QJsonObject{{u"id"_s, s.id}, {u"name"_s, QLatin1StringView(s.name)},
                                                            {u"material"_s, u"PETG"_s}, {u"weight"_s, 1000},
                                                            {u"color_hex"_s, QLatin1StringView(s.color)},
                                                            {u"vendor"_s, QJsonObject{{u"id"_s, 1}, {u"name"_s, u"Prusament"_s}}}}},
                                {u"remaining_weight"_s, s.rest}, {u"location"_s, QLatin1StringView(s.location)},
                                {u"tags"_s, tags}});
    }
    FakeSpoolman server;
    server.reply(200, R"({"version":"0.27.1"})");
    server.reply(200, QJsonDocument(list).toJson(QJsonDocument::Compact));
    QWidget *page = show(MainWindow::Page::Spoolman);
    auto *url = page->findChild<QLineEdit *>(u"spoolmanUrl"_s);
    url->setText(server.url());
    emit url->editingFinished();
    page->findChild<QPushButton *>(u"spoolmanRefresh"_s)->click();
    auto *table = page->findChild<QTableWidget *>(u"spoolTable"_s);
    QTRY_COMPARE(table->rowCount(), int(std::size(spools)));
    table->selectRow(2);
    save(u"spoolman"_s);
}

void TestScreenshots::openSpool()
{
    QWidget *page = show(MainWindow::Page::OpenSpool);
    pick(page, u"brandCombo"_s, u"Prusament"_s);
    pick(page, u"materialCombo"_s, u"PETG"_s);
    pickTile(page, u"Jungle Green"_s);
    auto *protection = page->findChild<NtagProtectionBox *>();
    protection->setMode(TagProtection::Password);
    protection->addSessionPassword(NtagPassword::generate(u"Filament shelf"_s));
    save(u"openspool"_s);
}

// Values from the shipped database
void TestScreenshots::openPrintTag()
{
    QWidget *page = show(MainWindow::Page::OpenPrintTag);
    pick(page, u"optBrand"_s, u"Prusament"_s);
    pick(page, u"optDbMaterial"_s, u"PETG"_s);
    pickTile(page, u"PETG Chalky Blue"_s);
    save(u"openprinttag"_s);
}

// A product of the shipped TigerTag data
void TestScreenshots::tigerTag()
{
    QWidget *page = show(MainWindow::Page::TigerTag);
    pick(page, u"tigerBrand"_s, u"Rosa3D"_s);
    pick(page, u"tigerSeries"_s, u"PLA Starter"_s);
    auto *board = page->findChild<ColorBoard *>();
    QVERIFY(board->tiles().size() > 6);
    pickTile(page, board->tiles().at(5).name);
    save(u"tigertag"_s);
}

void TestScreenshots::bambu()
{
    QWidget *page = show(MainWindow::Page::BambuLab);
    pick(page, u"bambuMaterial"_s, u"PLA"_s);
    pick(page, u"bambuType"_s, u"PLA Basic"_s);
    pickTile(page, u"Pumpkin Orange"_s);
    save(u"bambu"_s);
}

void TestScreenshots::tools()
{
    show(MainWindow::Page::Tools);
    m_device->takeWritten();
    child<QPushButton>(u"ntagButton"_s)->click();
    // Firmware 19 reads in page ranges
    int reads = 0;
    const QJsonObject select = QJsonDocument::fromJson(m_device->takeWritten()).object();
    QCOMPARE(select.value(u"cmd"_s).toString(), u"select"_s);
    m_device->feed(R"({"status":"ok","cmd":"select","uid":"04A1B2C3D4E5F6","atqa":"0044","sak":"00",)"
                   R"("type":"ULTRALIGHT_NTAG","id":)"
                   + QByteArray::number(select.value(u"id"_s).toInt()) + "}\n");
    for (QByteArray line = m_device->takeWritten(); !line.isEmpty(); line = m_device->takeWritten()) {
        QVERIFY(line.contains("ntagread"));
        m_device->feed(ntagLine(QJsonDocument::fromJson(line).object()));
        ++reads;
    }
    QVERIFY(reads > 1);
    QTRY_COMPARE(child<ProcessStatus>(u"processStatus"_s)->percent(), -1);
    child<QPlainTextEdit>(u"toolsOutput"_s)->verticalScrollBar()->setValue(0);
    save(u"tools"_s);
}

void TestScreenshots::settings()
{
    show(MainWindow::Page::Settings);
    save(u"settings"_s);
}

// Another board than in the other pictures
void TestScreenshots::reader()
{
    m_device->feed(R"({"status":"ready","device":"OmniSpool-ESP32","fw":42,"proto":)"
                   + QByteArray::number(SP_PROTOCOL_VERSION) + R"(,"mcu":"ESP32","cmds":["ping"],)"
                   R"("readers":[{"chip":"MFRC522","rf":["14a"],"bus":"spi"}]})" "\n");
    m_window->connection()->close();
    QWidget *page = show(MainWindow::Page::Reader);
    QCOMPARE(child<QComboBox>(u"portCombo"_s)->currentText(), u"ESP32 · MFRC522 - ttyUSB0"_s);
    QCOMPARE(page->findChild<WiringView *>()->wires().size(), 5);
    save(u"reader"_s);
}

QTEST_MAIN(TestScreenshots)
#include "tst_screenshots.moc"

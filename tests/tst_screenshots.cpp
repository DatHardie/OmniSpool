// Renders the README screenshots (docs/screenshots).
// Saves only with OMNISPOOL_UPDATE_SCREENSHOTS=1, see CONTRIBUTING.md.
#include "core/ndef.h"
#include "core/ntag.h"
#include "core/openspool.h"
#include "core/readerconnection.h"
#include "loopbackdevice.h"
#include "mainwindow.h"
#include "qtcore.h"
#include "ui/ntagprotectionbox.h"
#include "ui/openprinttagtab.h"
#include "ui/processstatus.h"

#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QGroupBox>
#include <QImage>
#include <QJsonDocument>
#include <QLabel>
#include <QPlainTextEdit>
#include <QScrollBar>
#include <QPushButton>
#include <QRadioButton>
#include <QRegularExpression>
#include <QSettings>
#include <QStyleFactory>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTest>
#include <QTextBlock>
#include <QTextCursor>
#include <QTranslator>

using namespace Qt::StringLiterals;

class TestScreenshots : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void mainWindow();
    void openSpool();
    void openPrintTag();
    void tigerTag();
    void bambu();
    void diagnostics();
    void readerWiring();

private:
    template<typename T>
    T *child(const QString &name) const
    {
        T *w = m_window->findChild<T *>(name);
        if (!w)
            qFatal("Widget %s not found", qPrintable(name));
        return w;
    }
    void selectTab(int index);
    void fillOpenSpool();
    // New rows and wrapped texts take several rounds
    static void settle();
    void save(QWidget *widget, const QString &name);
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
    // Same look on every platform
    QApplication::setStyle(QStyleFactory::create(u"Fusion"_s));
    QApplication::setPalette(QApplication::style()->standardPalette());
    // No update notice in the pictures
    qputenv("OMNISPOOL_FIRMWARE_DIR",
            QDir::toNativeSeparators(m_settingsDir.filePath(u"no-firmware"_s)).toUtf8());
    // No own scans in the pictures
    qputenv("OMNISPOOL_BAMBU_SCANS_DIR",
            QDir::toNativeSeparators(m_settingsDir.filePath(u"no-scans"_s)).toUtf8());
    if (!QFile::exists(QCoreApplication::applicationDirPath() + u"/data/filament_db.json"_s)) {
        const char *missing = "data/ is missing next to the test (build the omnispool_data_copy target)";
        // Asked for pictures: none is a failure
        if (qEnvironmentVariableIntValue("OMNISPOOL_UPDATE_SCREENSHOTS") == 1)
            QFAIL(missing);
        QSKIP(missing);
    }
}

void TestScreenshots::init()
{
    QSettings().clear();
    m_window = new MainWindow;
    m_device = new LoopbackDevice(m_window);
    // No real ports in the pictures
    auto *port = child<QComboBox>(u"portCombo"_s);
    port->clear();
    port->addItem(u"ttyUSB0 - USB Serial"_s, u"ttyUSB0"_s);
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
    // Status bar back to idle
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

void TestScreenshots::selectTab(int index)
{
    child<QTabWidget>(u"formatTabs"_s)->setCurrentIndex(index);
}

void TestScreenshots::fillOpenSpool()
{
    selectTab(1);
    auto *brand = child<QComboBox>(u"brandCombo"_s);
    brand->setCurrentIndex(brand->findText(u"Prusament"_s));
    auto *material = child<QComboBox>(u"materialCombo"_s);
    material->setCurrentIndex(material->findText(u"PETG"_s));
    emit material->activated(material->currentIndex()); // as a user pick
    auto *color = child<QComboBox>(u"colorCombo"_s);
    color->setCurrentIndex(qMax(0, color->findText(u"Prusa Galaxy Black"_s)));
    emit color->activated(color->currentIndex());
    child<QRadioButton>(u"protectPassword"_s)->setChecked(true);
    child<NtagProtectionBox>(u"protectionBox"_s)
        ->addSessionPassword(NtagPassword::generate(u"Filament shelf"_s));
}

void TestScreenshots::settle()
{
    for (int i = 0; i < 5; ++i)
        QCoreApplication::processEvents();
}

void TestScreenshots::save(QWidget *widget, const QString &name)
{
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

void TestScreenshots::mainWindow()
{
    fillOpenSpool();
    save(m_window, u"main-window"_s);
}

void TestScreenshots::openSpool()
{
    fillOpenSpool();
    save(child<QTabWidget>(u"formatTabs"_s), u"openspool"_s);
}

// Values from the shipped SpoolmanDB
void TestScreenshots::openPrintTag()
{
    selectTab(2);
    auto *tab = m_window->findChild<OpenPrintTagTab *>();
    QVERIFY(tab);
    auto *brand = tab->findChild<QComboBox *>(u"optBrand"_s);
    brand->setCurrentIndex(brand->findText(u"Prusament"_s));
    auto *material = tab->findChild<QComboBox *>(u"optDbMaterial"_s);
    material->setCurrentIndex(material->findText(u"PETG"_s));
    emit material->activated(material->currentIndex()); // as a user pick
    auto *name = tab->findChild<QComboBox *>(u"optName"_s);
    name->setCurrentIndex(qMax(0, name->findText(u"Prusa Galaxy Black"_s)));
    emit name->activated(name->currentIndex());
    tab->findChild<QRadioButton *>(u"opt_protectPassword"_s)->setChecked(true);
    tab->findChild<NtagProtectionBox *>(u"optProtection"_s)
        ->addSessionPassword(NtagPassword::generate(u"Filament shelf"_s));
    save(child<QTabWidget>(u"formatTabs"_s), u"openprinttag"_s);
}

// A product of the shipped TigerTag data
void TestScreenshots::tigerTag()
{
    selectTab(3);
    auto *brand = child<QComboBox>(u"tigerBrand"_s);
    brand->setCurrentIndex(brand->findText(u"Rosa3D"_s));
    auto *product = child<QComboBox>(u"tigerProduct"_s);
    product->setCurrentIndex(qMax(0, product->findText(u"PLA"_s, Qt::MatchContains)));
    save(child<QTabWidget>(u"formatTabs"_s), u"tigertag"_s);
}

void TestScreenshots::bambu()
{
    selectTab(4);
    auto *material = child<QComboBox>(u"bambuMaterial"_s);
    material->setCurrentIndex(qMax(0, material->findText(u"PLA"_s)));
    auto *variant = child<QComboBox>(u"bambuVariant"_s);
    variant->setCurrentIndex(qMax(0, variant->findText(u"PLA Basic / Black"_s, Qt::MatchStartsWith)));
    save(child<QTabWidget>(u"formatTabs"_s), u"bambu"_s);
}

void TestScreenshots::diagnostics()
{
    selectTab(5);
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
    auto *out = child<QPlainTextEdit>(u"analysisOutput"_s);
    out->verticalScrollBar()->setValue(0);
    save(child<QTabWidget>(u"formatTabs"_s), u"diagnostics"_s);
}

// Another board than in the other pictures
void TestScreenshots::readerWiring()
{
    m_window->connection()->close();
    auto *mcu = child<QComboBox>(u"mcuCombo"_s);
    mcu->setCurrentIndex(mcu->findData(u"esp32"_s));
    auto *reader = child<QComboBox>(u"readerCombo"_s);
    reader->setCurrentIndex(reader->findData(u"rc522"_s));
    auto *box = child<QGroupBox>(u"pinsBox"_s);
    settle();
    const auto whole = [box] {
        int shown = 0;
        for (const QComboBox *combo : box->findChildren<QComboBox *>()) {
            if (!combo->isVisible())
                continue;
            if (combo->height() < combo->minimumSizeHint().height())
                return false;
            ++shown;
        }
        return shown == 3; // bus, SDA / SS, RST
    };
    QTRY_VERIFY(whole());
    save(box, u"reader-wiring"_s);
}

QTEST_MAIN(TestScreenshots)
#include "tst_screenshots.moc"

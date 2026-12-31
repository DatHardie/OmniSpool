#include "fakedata.h"
#include "fakedevice.h"
#include "fakehttp.h"
#include "fakeoriginals.h"
#include "fakepasswords.h"
#include "fakeupdate.h"
#include "fakewifi.h"

#include <OsdFonts.h>
#include <OsdList.h>
#include <OsdScroll.h>
#include <OsdSent.h>
#include <OsdTigerTag.h>
#include <OsdUi.h>
#include <OsdWidgets.h>

#include <QDir>
#include <QImage>
#include <QRegularExpression>
#include <QTest>

#include <memory>

using namespace Qt::StringLiterals;
using namespace fakedevice;
using namespace std::string_literals;

namespace {

using Tag = osd::View::Tag;
using State = osd::View::State;
using Page = osd::ui::Ui::Page;
using osd::texts::Language;

constexpr int Width = 320, Height = 480;
QImage g_panel(Width, Height, QImage::Format_RGB16);
std::uint32_t g_ms = 0;
lv_point_t g_finger = {};
bool g_down = false;

// Panel memory; the picture shifts it (VSCRDEF, VSCSAD)
QImage g_memory(Width, Height, QImage::Format_RGB16);
osd::ui::scroll::Shift g_shift;
QImage g_whole(Width, Height, QImage::Format_RGB16); // if everything was sent
QImage g_copy(Width, Height, QImage::Format_RGB16);
osd::ui::Sent g_differs(reinterpret_cast<std::uint16_t *>(g_copy.bits()), Width, Height);
int g_sent = 0; // pixels

void show()
{
    for (int y = 0; y < Height; ++y) {
        const int in = y - g_shift.top;
        const bool shifted = in >= 0 && in < g_shift.height;
        const int row = shifted ? g_shift.top + (in + g_shift.offset) % g_shift.height : y;
        memcpy(g_panel.scanLine(y), g_memory.constScanLine(row), size_t(g_panel.bytesPerLine()));
    }
}

void sendRows(int x1, int x2, int from, int count, std::uint16_t *pixels)
{
    const int width = x2 - x1 + 1;
    for (int row = from; row < from + count; row += osd::ui::Sent::MaxRows, pixels += width * osd::ui::Sent::MaxRows) {
        const int rows = std::min(from + count - row, osd::ui::Sent::MaxRows);
        for (int k = 0; k < rows; ++k)
            memcpy(g_whole.scanLine(row + k) + x1 * 2, pixels + k * width, size_t(width * 2));
        osd::ui::Sent::Window w;
        if (!g_differs.changed(x1, x2, row, rows, pixels, &w))
            continue;
        const int across = w.x2 - w.x1 + 1;
        for (int k = 0; k < w.rows; ++k)
            memcpy(g_memory.scanLine(w.row + k) + w.x1 * 2, w.pixels + k * across, size_t(across * 2));
        g_sent += across * w.rows;
    }
}

void flush(lv_display_t *display, const lv_area_t *area, std::uint8_t *bytes)
{
    auto *pixels = reinterpret_cast<std::uint16_t *>(bytes);
    osd::ui::scroll::Part parts[osd::ui::scroll::MaxParts];
    const int n = osd::ui::scroll::split(area->y1, area->y2, parts);
    for (int i = 0; i < n; ++i) {
        const int rows = parts[i].y2 - parts[i].y1 + 1;
        sendRows(area->x1, area->x2, parts[i].row, rows, pixels);
        pixels += rows * lv_area_get_width(area);
    }
    lv_display_flush_ready(display);
}

void blank(const osd::ui::scroll::Shift &rows, lv_color_t color)
{
    std::vector<std::uint16_t> pixels(size_t(Width * rows.height), lv_color_to_u16(color));
    sendRows(0, Width - 1, rows.top, rows.height, pixels.data());
}

bool g_flashed = false; // rows were seen in a wrong place

void shift(const osd::ui::scroll::Shift &now)
{
    // No list step: all rows must look alike
    if (now.top != g_shift.top || now.height != g_shift.height) {
        for (int i = 1; i < g_shift.height && g_shift.offset != 0; ++i)
            g_flashed |= memcmp(g_memory.constScanLine(g_shift.top), g_memory.constScanLine(g_shift.top + i), Width * 2) != 0;
    }
    g_shift = now;
}

void lvgl(int ms = 100)
{
    for (; ms > 0; ms -= 10) {
        g_ms += 10;
        lv_timer_handler();
    }
}

// The screens with an emulated reader
// No real reader; offers all modes
constexpr char EveryMode[] =
    R"({"chip":"CLRC663","ver":"1A","rf":["14a","15693"],"raw":["crc","bits","nocrc"],"bus":"spi"})";

class Screens
{
public:
    explicit Screens(Language language = Language::English, const char *reader = Rc522, bool saved = false,
                     bool withSpoolman = false, osd::FirmwareNote note = osd::FirmwareNote::None, bool withTiger = false,
                     std::uint32_t hiddenModes = 0, int light = osd::ui::MaxBrightness)
        : tiger(card.originals(), osd::tigertag::shippedNames()), lists(card.originals()),
          databases(dataPort.port(), card.storage(), &lists, &tiger),
          device(std::make_unique<Device>(reader, 300, &tiger))
    {
        const osd::Secrets secrets(card.storage(), vault.hooks());
        if (saved)
            secrets.write("wifi", {{1, "Heimnetz"}, {2, "correct horse"}}, true);
        wifi = std::make_unique<osd::Wifi>(radio.radio(), secrets);
        wifi->begin(0);
        spoolman = std::make_unique<osd::Spoolman>(server.http(), secrets, card.storage());
        spoolman->begin();
        passwords = std::make_unique<osd::Passwords>(secrets);
        passwordFiles = std::make_unique<osd::PasswordFiles>(
            card.storage(), osd::PasswordFiles::Hooks{kdf.hooks(), vault.hooks(), corebridge::parseJsonObject,
                                                      fakepasswords::readContent}, passwords.get());
        transfer = std::make_unique<osd::Transfer>(passwords.get(), spoolman.get());
        update = std::make_unique<osd::Update>(releases.port(), fakeupdate::Board);
        osd::texts::setLanguage(language);
        device->render = osd::texts::render;
        osd::ui::Settings settings;
        settings.firmware = 1005;
        settings.offSeconds = 30;
        settings.brightness = light;
        settings.firmwareNote = note;
        settings.hiddenModes = hiddenModes;
        settings.networkName = "omnispool-1a2b3c";
        ui = std::make_unique<osd::ui::Ui>(device->session, settings,
                                           osd::ui::Hooks{[this] { return device->now; },
                                                          [this](std::uint32_t s) { offSeconds = s; },
                                                          [this](Language l) { stored = l; },
                                                          [this](const std::vector<std::string> &m) { makers = m; },
                                                          fakeRandom,
                                                          [this] {
                                                              return osd::bambuReadMode(corebridge::hmacSha256,
                                                                                        device->dumps);
                                                          },
                                                          wifi.get(), withSpoolman ? spoolman.get() : nullptr,
                                                          [this](std::uint32_t modes) { hidden = modes; }, card.dumps(),
                                                          [this](const osc::bambu::Dump &dump, bool once, osc::bambu::CloneFlow::OwnDump own) {
                                                              return osd::bambuCloneMode(
                                                                  dump, corebridge::hmacSha256,
                                                                  [this] { return device->session.readerInfo(); }, passwords.get(),
                                                                  once, std::move(own));
                                                          },
                                                          passwords.get(),
                                                          passwordFiles.get(), transfer.get(), update.get(),
                                                          [this](const osd::SoundSettings &s) { sounds = s; },
                                                          [this](int tone, int volume) {
                                                              played.push_back({tone, volume});
                                                          },
                                                          [this](int sound, int volume) {
                                                              tried.push_back({sound, volume});
                                                          },
                                                          withTiger ? &tiger : nullptr, &lists, &databases,
                                                          [this] { ++setupsEnded; }, [this] { return card.state; },
                                                          [this] { return osd::formatCard(card.storage(), &heldKey); },
                                                          [this](int level) { brightness = level; },
                                                          [this](osc::spoolman::Order o) { order = o; }});
        device->dumps = card.dumps();
        device->passwords = passwords.get();
        ui->create(lv_screen_active());
        show();
    }

    void show()
    {
        ui->update();
        lvgl();
    }
    // Wi-Fi goes on, too
    void air(long long ms = 0)
    {
        device->now += ms;
        wifi->tick(device->now);
        show();
    }
    // Requests and replies until nothing changes
    void net(bool online = true)
    {
        for (int i = 0; i < 20; ++i)
            spoolman->tick(online, 0);
        show();
    }
    // The key derivation ends
    void derived()
    {
        passwordFiles->tick(0);
        show();
    }
    void refuse(int reason)
    {
        for (int i = 0; i < 2; ++i) { // tried twice
            radio.lost(reason);
            air();
        }
    }
    // Until the card has been read
    void read()
    {
        const QString reading = QString::fromStdString(osd::texts::render(OSC_TR("OsdUi", "Reading the card ...")));
        for (int i = 0; i < 500 && (i == 0 || ui->page() == Page::Reading || find(reading)); ++i) {
            device->now += 100;
            show();
        }
        show();
    }
    template <typename Until>
    bool until(Until reached)
    {
        const bool ok = device->until(reached);
        show();
        return ok;
    }
    // Finger on a point; nothing done yet
    void press(int x, int y)
    {
        device->now += 500; // not a double tap
        g_finger = {x, y};
        g_down = true;
        lvgl();
        g_down = false;
        lvgl();
    }
    void tap(int x, int y)
    {
        press(x, y);
        show();
    }
    // A second tap without a pause
    void tapTwice(int x, int y)
    {
        tap(x, y);
        device->now -= 300;
        tap(x, y);
    }
    // On the label with this text
    bool tap(const osc::Text &text)
    {
        lv_obj_t *label = find(QString::fromStdString(osd::texts::render(text)));
        if (!label)
            return false;
        lv_area_t a;
        lv_obj_get_coords(label, &a);
        tap((a.x1 + a.x2) / 2, (a.y1 + a.y2) / 2);
        return true;
    }
    static QList<lv_obj_t *> labels(lv_obj_t *parent = lv_screen_active())
    {
        QList<lv_obj_t *> list;
        for (std::uint32_t i = 0; i < lv_obj_get_child_count(parent); ++i) {
            lv_obj_t *child = lv_obj_get_child(parent, std::int32_t(i));
            if (lv_obj_check_type(child, &lv_label_class))
                list << child;
            list << labels(child);
        }
        return list;
    }
    static QString text(lv_obj_t *label) { return QString::fromUtf8(lv_label_get_text(label)); }
    static lv_obj_t *find(const QString &wanted)
    {
        for (lv_obj_t *label : labels()) {
            if (text(label) == wanted)
                return label;
        }
        return nullptr;
    }
    static bool shows(const char *wanted) { return find(QString::fromUtf8(wanted)); }
    static bool contains(const char *wanted)
    {
        for (lv_obj_t *label : labels()) {
            if (text(label).contains(QString::fromUtf8(wanted)))
                return true;
        }
        return false;
    }
    // Keys: last object of the screen
    bool key(const QString &wanted)
    {
        for (lv_obj_t *label : labels(lv_obj_get_child(lv_screen_active(), -1))) {
            if (text(label) != wanted)
                continue;
            lv_area_t a;
            lv_obj_get_coords(label, &a);
            tap((a.x1 + a.x2) / 2, (a.y1 + a.y2) / 2);
            return true;
        }
        return false;
    }
    bool type(const QString &letters)
    {
        for (const QChar c : letters) {
            if (!key(QString(c)))
                return false;
        }
        return true;
    }
    // Finger from one height to another
    void drag(int from, int to, int step = 8)
    {
        g_down = true;
        for (int y = from; from > to ? y > to : y < to; y += from > to ? -step : step) {
            g_finger = {160, y};
            lvgl(20);
        }
        g_down = false;
        lvgl(40); // one reading of the touch
        ui->update();
    }

    FakeCard card;
    fakewifi::FakeVault vault;
    fakewifi::FakeRadio radio;
    fakehttp::FakeServer server;
    std::unique_ptr<osd::Wifi> wifi;
    std::unique_ptr<osd::Spoolman> spoolman;
    fakepasswords::FakeKdf kdf;
    std::unique_ptr<osd::Passwords> passwords;
    std::unique_ptr<osd::PasswordFiles> passwordFiles;
    std::unique_ptr<osd::Transfer> transfer;
    fakedata::FakePort dataPort;
    osd::TigerData tiger;
    osd::Lists lists;
    osd::Databases databases;
    int setupsEnded = 0;
    osd::Secret heldKey;
    fakeupdate::FakeUpdate releases;
    std::unique_ptr<osd::Update> update;
    osd::SoundSettings sounds; // stored
    std::vector<std::pair<int, int>> played; // tone, volume
    std::vector<std::pair<int, int>> tried;  // running sound, volume
    std::unique_ptr<Device> device;
    std::unique_ptr<osd::ui::Ui> ui;
    std::uint32_t offSeconds = 12345, hidden = 12345;
    int brightness = 0; // stored
    std::optional<osc::spoolman::Order> order; // stored
    Language stored = Language::English;
    std::vector<std::string> makers;
};

osc::Text plain(const char *text)
{
    return osc::Text("", "%1").arg(text);
}

// Every text lies inside screen and parent
QString misplaced(bool mayShorten = false)
{
    QStringList bad;
    for (lv_obj_t *label : Screens::labels()) {
        lv_area_t a, p;
        lv_obj_update_layout(label);
        lv_obj_get_coords(label, &a);
        lv_obj_t *parent = lv_obj_get_parent(label);
        lv_obj_get_coords(parent, &p);
        const bool scrolls = lv_obj_is_scrollable(parent);
        if (a.x1 < p.x1 || a.x2 > p.x2 || a.x2 >= Width || (!scrolls && (a.y1 < p.y1 || a.y2 > p.y2)))
            bad << u"%1 (%2,%3)-(%4,%5) in (%6,%7)-(%8,%9)"_s.arg(Screens::text(label)).arg(a.x1).arg(a.y1).arg(a.x2)
                       .arg(a.y2).arg(p.x1).arg(p.y1).arg(p.x2).arg(p.y2);
        // Shortened by LVGL, unlike "Other ..."
        const QString shown = Screens::text(label);
        if (!mayShorten && shown.endsWith("..."_L1) && !shown.endsWith(" ..."_L1))
            bad << shown;
        // Higher than its own fixed height or cut
        lv_point_t size;
        const bool dots = lv_label_get_long_mode(label) == LV_LABEL_LONG_MODE_DOTS;
        lv_text_get_size(&size, lv_label_get_text(label), lv_obj_get_style_text_font(label, LV_PART_MAIN), 0, 0,
                         dots ? LV_COORD_MAX : lv_obj_get_width(label), LV_TEXT_FLAG_NONE);
        if (size.x > lv_obj_get_width(label) || size.y > lv_obj_get_height(label))
            bad << u"%1 cut: %2x%3 in %4x%5"_s.arg(Screens::text(label)).arg(size.x).arg(size.y)
                       .arg(lv_obj_get_width(label)).arg(lv_obj_get_height(label));
    }
    return bad.join(u'\n');
}

// Every character has a glyph
QString missingGlyphs()
{
    QStringList bad;
    for (lv_obj_t *label : Screens::labels()) {
        const lv_font_t *font = lv_obj_get_style_text_font(label, LV_PART_MAIN);
        for (const char32_t c : Screens::text(label).toUcs4()) {
            lv_font_glyph_dsc_t glyph = {};
            if (c >= 0x20 && !lv_font_get_glyph_dsc(font, &glyph, c, 0))
                bad << u"U+%1 in %2"_s.arg(uint(c), 4, 16, u'0').arg(Screens::text(label));
        }
    }
    return bad.join(u'\n');
}

} // namespace

class TestDeviceUi : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void screens_data();
    void screens();
    void resetByTouch();
    void cancelAndDecline();
    void longTexts();
    void settingsByTouch();
    void brightness_data();
    void brightness();
    void lastTag_data();
    void lastTag();
    void stepInPlace();
    void openSpoolScreens_data();
    void openSpoolScreens();
    void bambuReadScreens_data();
    void bambuReadScreens();
    void bambuCloneScreens_data();
    void bambuCloneScreens();
    void bambuCloneByTouch();
    void bambuCloneFinishes();
    void bambuCloneCollection();
    void bambuCloneScans();
    void bambuCloneDots();
    void bambuCloneDotsScrolled();
    void bambuCloneDotsMissing();
    void bambuCloneAfterRead();
    void openPrintTagScreens_data();
    void openPrintTagScreens();
    void openPrintTagTile();
    void writeByTouch();
    void longList();
    void searchByKeys();
    void ownFilament();
    void palette();
    void nameLimits();
    void statusOnce();
    void values();
    void inputStays();
    void lockByTouch();
    void colors();
    void wifiScreens_data();
    void wifiScreens();
    void wifiByTouch();
    void wifiAllCharacters();
    void wifiBack();
    void wifiBackAfterFailure();
    void wifiDoubleTap();
    void wifiAgain();
    void wifiProtection();
    void wifiLongNames();
    void wifiListChanges();
    void spoolmanScreens_data();
    void spoolmanScreens();
    void spoolmanHttps();
    void spoolmanSetUp();
    void spoolmanRefused();
    void spoolmanPassword();
    void spoolmanLink();
    void spoolmanDoubleTap();
    void spoolmanAgain();
    void spoolmanListStays();
    void restArrivesLate();
    void restOfOtherServer();
    void linkWhileLoading();
    void usedSpool_data();
    void usedSpool();
    void spoolWrite_data();
    void spoolWrite();
    void spoolFormats_data();
    void spoolFormats();
    void spoolWriteNotLinked();
    void spoolWriteUnbound();
    void spoolOfOldServer();
    void spoolWriteUnprotected();
    void spoolPageFollowsTag();
    void spoolWeighNoSearch();
    void spoolWeigh_data();
    void spoolWeigh();
    void spoolWeighValues_data();
    void spoolWeighValues();
    void spoolWeighFails();
    void spoolEmpty_data();
    void spoolEmpty();
    void spoolmanCardInserted();
    void spoolmanForm();
    void spoolmanWithoutCard();
    void spoolmanOffline();
    void spoolTile_data();
    void spoolTile();
    void spoolTileAsks();
    void spoolTileQuiet();
    void spoolTileOpens();
    void spoolOrder_data();
    void spoolOrder();
    void spoolsWithoutTag_data();
    void spoolsWithoutTag();
    void spoolLocation_data();
    void spoolLocation();
    void spoolLocationTyped();
    void spoolLocationFails();
    void passwordScreens_data();
    void passwordScreens();
    void passwordImport();
    void passwordExport();
    void passwordDelete();
    void passwordsLocked();
    void passwordHint();
    void transferScreens_data();
    void transferScreens();
    void transferKeepsPage();
    void transferTooEarly();
    void transferLateTap();
    void transferPagesBelow();
    void serverScreens_data();
    void serverScreens();
    void serverPagesBelow();
    void updateScreens_data();
    void updateScreens();
    void scrolledByPanel_data();
    void scrolledByPanel();
    void updateTried();
    void updateFromPc_data();
    void updateFromPc();
    void soundScreens_data();
    void soundScreens();
    void protectionScreens_data();
    void protectionScreens();
    void protectionByTouch();
    void protectionNoCard();
    void protectionCardLater();
    void protectionLater();
    void modesAnyChoice_data();
    void modesAnyChoice();
    void formatsAlike();
    void modesOff();
    void tigerTagScreens_data();
    void tigerTagScreens();
    void tigerTagProducts();
    void tigerTagOwnValues();
    void newTagScreens_data();
    void newTagScreens();
    void newTagFormats_data();
    void newTagFormats();
    void newTagSparesTheOld();
    void newTagResets();
    void newTagFromStartTile();
    void newTagTigerProduct();
    void newTagLinked_data();
    void newTagLinked();
    void newTagNotLinked_data();
    void newTagNotLinked();
    void newSpoolButton();
    void newSpoolScreens_data();
    void newSpoolScreens();
    void newSpoolStates_data();
    void newSpoolStates();
    void newSpoolLifted();
    void newSpoolNoneChosen();
    void newSpoolWeights_data();
    void newSpoolWeights();
    void newSpoolLinks();
    void newSpoolSecondTag_data();
    void newSpoolSecondTag();
    void newSpoolUsed();
    void newSpoolOther();
    void newSpoolNew();
    void newSpoolLeft();
    void newSpoolSaving();
    void newSpoolAgain();
    void newSpoolNotLinked();
    void newSpoolOtherServer();
    void newSpoolLateTap();
    void setupScreens_data();
    void setupScreens();
    void setupCard_data();
    void setupCard();
    void setupSteps();
    void addedTags_data();
    void addedTags();
    void databasesScreens_data();
    void databasesScreens();
    void databasesUpdate();
    void databasesFromPc();
    void databasesSetting();
    void listsOfCard();
    void listsOfCardWithSpool();
    void placedInTheDark();
    void placedWhileBusy();
    void placedOnModes();
    void placedOnNetwork();
    void placedOnServer_data();
    void placedOnServer();
    void placedOnDatabases();
    void placedOnFirmware();
    void cleanupTestCase();

private:
    // Checks the screen; PNG with OMNISPOOL_DEVICE_SCREENSHOT_DIR
    void check(const QString &name, bool mayShorten = false);
    QString m_dir = qEnvironmentVariable("OMNISPOOL_DEVICE_SCREENSHOT_DIR");
};

void TestDeviceUi::initTestCase()
{
    lv_init();
    lv_tick_set_cb([] { return g_ms; });
    lv_display_t *display = lv_display_create(Width, Height);
    static QByteArray buffer(Width * 48 * 2, '\0'); // like the board
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, buffer.data(), nullptr, std::uint32_t(buffer.size()), LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, flush);
    osd::ui::scroll::begin(display, {shift, blank});
    lv_display_add_event_cb(display, [](lv_event_t *) {
        show();
        QCOMPARE(g_memory, g_whole);
        QVERIFY(!g_flashed);
    }, LV_EVENT_REFR_READY, nullptr);
    lv_indev_t *touch = lv_indev_create();
    lv_indev_set_type(touch, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(touch, [](lv_indev_t *, lv_indev_data_t *data) {
        data->point = g_finger;
        data->state = g_down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    });
    QVERIFY(osd::fonts::begin());
}

void TestDeviceUi::scrolledByPanel_data()
{
    QTest::addColumn<int>("y");
    QTest::addColumn<int>("height");
    QTest::addColumn<int>("change"); // 0: only scrolled
    QTest::newRow("whole page") << 92 << 388 << 0;
    QTest::newRow("part of the page") << 148 << 200 << 0;
    QTest::newRow("a row changes") << 92 << 388 << 1;
    QTest::newRow("something above the rows") << 92 << 388 << 2;
    QTest::newRow("jump") << 92 << 388 << 3;
    QTest::newRow("other rows") << 92 << 388 << 4;
}

// Same picture as drawn whole, less to send
void TestDeviceUi::scrolledByPanel()
{
    QFETCH(int, y);
    QFETCH(int, height);
    QFETCH(int, change);
    lv_obj_t *old = lv_screen_active(), *screen = lv_obj_create(nullptr);
    lv_obj_remove_style_all(screen);
    lv_obj_set_style_bg_color(screen, lv_color_hex(osd::ui::color::Background), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_screen_load(screen);
    osd::ui::label(screen, 12, 20, 0, "Title", osd::ui::Size::Medium, osd::ui::color::Text);
    int fills = 0, search = 0;
    {
        osd::ui::List list(screen, y, height, [&](int i, osd::ui::List::Row *row) {
            row->name = "Row " + std::to_string(i + search * 1000) + (++fills % 2 && change == 1 ? "+" : "");
            row->detail = std::to_string(i * 7919);
            row->dot = (i + search) % 3 == 0;
            row->colorHex = (i + search) % 2 ? "FF0000" : "00FF00";
            row->selected = i % 5 == search % 5;
        }, [](int) {});
        list.setCount(200, 0);
        lvgl();
        if (change == 2)
            osd::ui::box(screen, 100, y + 50, 60, 40, osd::ui::color::Primary);
        lvgl();
        g_sent = 0;
        int drawn = 0;
        for (int step = 0; step < 60; ++step) {
            const int by = change == 3 ? (step % 2 ? 4000 : -3900) : (step % 7 - 2) * 9;
            g_ms += 40;
            lv_obj_scroll_by(lv_obj_get_child(screen, 1), 0, -by, LV_ANIM_OFF);
            if (step % 3 == 0) // twice before the next picture
                lv_obj_scroll_by(lv_obj_get_child(screen, 1), 0, -5, LV_ANIM_OFF);
            if (change == 1)
                list.renew();
            if (change == 4) { // as typing in a search
                search = step;
                list.setCount(step % 3 ? 200 : 2, step % 4 ? list.scrollY() - 100 : 0);
            }
            lv_refr_now(nullptr);
            drawn += g_sent;
            const QImage seen = g_panel.copy();
            lv_obj_invalidate(screen);
            lv_refr_now(nullptr);
            QVERIFY2(seen == g_panel, qPrintable(QString::number(step)));
            g_sent = 0;
        }
        const int whole = 60 * 304 * height;
        if (change == 0)
            QVERIFY2(drawn < whole / 6, qPrintable(QString::number(drawn) + u'/' + QString::number(whole)));
        lv_obj_clean(screen);
    }
    // The next page, drawn over shifted rows
    const int offset = g_shift.offset;
    QVERIFY(offset != 0 || change > 1);
    const auto sameAsWhole = [&] {
        lv_refr_now(nullptr);
        const QImage seen = g_panel.copy();
        lv_obj_invalidate(screen);
        lv_refr_now(nullptr);
        return seen == g_panel;
    };
    osd::ui::label(screen, 12, 200, 0, "Other page", osd::ui::Size::Medium, osd::ui::color::Text);
    QVERIFY(sameAsWhole());
    QCOMPARE(g_shift.offset, offset); // nothing scrolls there
    const auto page = [&](int top, int size) {
        lv_obj_clean(screen);
        lv_obj_t *area = osd::ui::scrollArea(screen, 12, top, 304, size);
        for (int i = 0; i < 30; ++i)
            osd::ui::label(area, 12, i * 30, 0, "Line " + std::to_string(i), osd::ui::Size::Medium, osd::ui::color::Text);
        return area;
    };
    lv_obj_t *area = page(y, height);
    QVERIFY(sameAsWhole());
    QCOMPARE(g_shift.offset, offset); // same rows
    for (int i = 0; i < 5; ++i) {
        lv_obj_scroll_by(area, 0, -7, LV_ANIM_OFF);
        QVERIFY(sameAsWhole());
    }
    area = page(y + 20, height - 40);
    QVERIFY(sameAsWhole());
    QCOMPARE(g_shift.offset, 0);
    lv_obj_scroll_by(area, 0, -9, LV_ANIM_OFF);
    QVERIFY(sameAsWhole());
    QCOMPARE(g_shift.offset, 9);
    // Two areas on one page
    lv_obj_t *other = osd::ui::scrollArea(screen, 12, y - 40, 304, 30);
    osd::ui::label(other, 0, 0, 0, "1\n2\n3\n4", osd::ui::Size::Medium, osd::ui::color::Text);
    QVERIFY(sameAsWhole());
    lv_obj_scroll_by(other, 0, -5, LV_ANIM_OFF);
    QVERIFY(sameAsWhole());
    QCOMPARE(g_shift.offset, 0);
    lv_obj_scroll_by(other, 0, -5, LV_ANIM_OFF);
    lv_obj_scroll_by(area, 0, -5, LV_ANIM_OFF);
    QVERIFY(sameAsWhole());
    lv_screen_load(old);
    lv_obj_delete(screen);
}

void TestDeviceUi::check(const QString &name, bool mayShorten)
{
    lvgl();
    if (!m_dir.isEmpty()) {
        QVERIFY(QDir().mkpath(m_dir));
        QVERIFY(g_panel.save(m_dir + u'/' + name + u".png"_s));
    }
    QVERIFY2(misplaced(mayShorten).isEmpty(), qPrintable(name + u":\n"_s + misplaced(mayShorten)));
    QVERIFY2(missingGlyphs().isEmpty(), qPrintable(name + u":\n"_s + missingGlyphs()));
}

void TestDeviceUi::screens_data()
{
    QTest::addColumn<Language>("language");
    QTest::newRow("en") << Language::English;
    QTest::newRow("de") << Language::German;
}

void TestDeviceUi::screens()
{
    QFETCH(Language, language);
    const QString suffix = u"-"_s + QString::fromUtf8(QTest::currentDataTag());
    const osc::Text reset = osc::tagreset::Flow::title();
    const auto shot = [&](const char *name) { check(QString::fromUtf8(name) + suffix); };
    {
        Screens s(language, "{}");
        shot("start-looking");
        QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::NoReader; }));
        shot("start-noreader");
    }
    {
        Screens s(language);
        FakeNtag tag(u"NTAG215"_s);
        writeOpenSpool(&tag);
        QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::None; }));
        shot("start-notag");
        s.device->place(&tag);
        s.device->events = true;
        QVERIFY(s.until([&] { return s.device->session.view().total > 0; }));
        shot("start-checking");
        QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
        shot("start-openspool");
        s.tap(160, 140);
        shot("tag-openspool");
        s.ui->open(Page::Start);
        s.show();
        s.device->pc = true;
        QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::PcBusy; }));
        shot("start-pc");
        s.device->pc = false;
        QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
        QVERIFY(s.tap(reset));
        shot("reset-check");
        QVERIFY(s.until([&] { return s.device->session.view().state == State::Ask; }));
        shot("reset-question");
        s.tap(160, 368);
        QVERIFY(s.until([&] { return s.device->session.view().total > 0; }));
        shot("reset-writing");
        QVERIFY(s.until([&] { return s.device->session.view().state == State::Done; }));
        shot("reset-done");
        s.device->noTag();
        s.tap(160, 440);
        s.device->session.begin(osd::resetMode({}, nullptr), s.device->now);
        s.show();
        shot("reset-wait");
        s.tap(160, 440);
        FakeNtag locked(u"NTAG215"_s);
        locked.lock = QByteArray::fromHex("FFFFFF0FBD");
        s.device->place(&locked);
        s.device->session.begin(osd::resetMode({}, nullptr), s.device->now);
        QVERIFY(s.until([&] { return s.device->session.view().state == State::Refused; }));
        shot("reset-locked");
        QVERIFY(s.tap(OSC_TR("OsdUi", "Try again")));
        QVERIFY(s.until([&] { return s.device->session.view().state == State::Check; }));
        QVERIFY(s.until([&] { return s.device->session.view().state == State::Refused; }));
        s.device->noTag();
        // Another tag than the one asked for
        s.device->place(&tag);
        s.tap(160, 440);
        s.device->session.begin(osd::resetMode("00112233445566", nullptr), s.device->now);
        QVERIFY(s.until([&] { return s.device->session.view().state == State::Refused; }));
        shot("reset-refused");
        s.tap(80, 440);
        s.device->tag = [&](const QJsonObject &o) {
            return o.value(u"cmd"_s) == "select"_L1 ? tag.handle(o) : error("read_failed");
        };
        s.device->session.begin(osd::resetMode({}, nullptr), s.device->now);
        QVERIFY(s.until([&] { return s.device->session.view().state == State::Failed; }));
        shot("reset-failed");
        s.tap(80, 440);
        s.device->noTag();
        QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::None; }));
        s.device->tag = [&](const QJsonObject &o) {
            return o.value(u"cmd"_s) == "select"_L1 ? tag.handle(o) : error("read_failed");
        };
        QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Failed; }));
        shot("start-failed");
    }
    {
        // As delivered, with a reader for all modes
        Screens s(language, EveryMode, false, true, osd::FirmwareNote::None, true);
        FakeNtag tag(u"NTAG215"_s);
        writeOpenSpool(&tag);
        s.device->place(&tag);
        QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
        shot("start-all-modes");
    }
    {
        Screens s(language);
        FakeClassic bambu = bambuTag();
        s.device->place(&bambu);
        QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
        shot("start-bambu");
        // Not possible: the tile tells why
        s.tap(237, 270);
        QCOMPARE(s.device->session.view().state, State::None);
        QVERIFY(!s.device->session.view().card.resetBlockers.empty());
        if (language == Language::English)
            QVERIFY(s.shows("Protected by Bambu Lab.") && !s.contains("key B"));
        shot("tag-bambu");
    }
    {
        Screens s(language);
        s.ui->open(Page::Settings);
        s.show();
        shot("settings");
        s.ui->open(Page::Timeout);
        s.show();
        shot("settings-timeout");
        s.ui->open(Page::Language);
        s.show();
        shot("settings-language");
    }
}

void TestDeviceUi::resetByTouch()
{
    Screens s;
    FakeNtag tag(u"NTAG215"_s);
    writeOpenSpool(&tag);
    s.device->place(&tag);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    QVERIFY(s.shows("PLA Silk · Pink"));
    QVERIFY(s.tap(osc::tagreset::Flow::title()));
    QVERIFY(s.until([&] { return s.device->session.view().state == State::Ask; }));
    const QByteArray before = tag.data;
    // No answer besides the buttons
    s.tap(160, 200);
    QCOMPARE(s.device->session.view().state, State::Ask);
    QCOMPARE(tag.data, before);
    s.tap(160, 368);
    QVERIFY(s.until([&] { return s.device->session.view().state == State::Done; }));
    QVERIFY(tag.data != before);
    QVERIFY(s.tap(osc::Text("", "OK")));
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    QVERIFY(s.shows("Empty tag"));
}

void TestDeviceUi::cancelAndDecline()
{
    Screens s;
    FakeNtag tag(u"NTAG215"_s);
    writeOpenSpool(&tag);
    const QByteArray before = tag.data;
    s.device->place(&tag);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    // While checking
    QVERIFY(s.tap(osc::tagreset::Flow::title()));
    QVERIFY(s.until([&] { return s.device->session.view().state == State::Check; }));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Cancel")));
    QCOMPARE(s.device->session.view().state, State::None);
    // At the question
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    QVERIFY(s.tap(osc::tagreset::Flow::title()));
    QVERIFY(s.until([&] { return s.device->session.view().state == State::Ask; }));
    // Late tap for "Cancel" of the check
    s.tap(240, 440);
    QCOMPARE(s.device->session.view().state, State::None);
    s.device->run(5000);
    QCOMPARE(tag.data, before);
}

void TestDeviceUi::longTexts()
{
    Screens s;
    // A long chip name
    FakeNtag clone(u"NTAG215"_s);
    clone.sig = QString(64, u'0');
    s.device->place(&clone);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    QVERIFY(!s.device->session.view().card.warning.isEmpty());
    QVERIFY(s.contains("NTAG215 clone") && !s.contains(clone.uid.toLatin1().constData()));
    QVERIFY2(misplaced(true).isEmpty(), qPrintable(misplaced(true)));
    // Only a bar inside the card tells progress
    FakeClassic classic(64);
    classic.block0Writable = true;
    s.device->place(&classic);
    int bars = 0;
    while (s.device->session.view().tag != Tag::Present || s.device->session.view().card.uid != "3A1C6DAE") {
        s.device->turn();
        s.show();
        if (s.device->session.view().tag != Tag::Checking)
            continue;
        const lv_obj_t *screen = lv_screen_active();
        for (uint32_t i = 0; i < lv_obj_get_child_count(screen); ++i) {
            lv_obj_t *child = lv_obj_get_child(screen, int32_t(i));
            if (lv_obj_check_type(child, &lv_bar_class) && !lv_obj_is_hidden(child) && ++bars)
                QVERIFY(lv_obj_get_y(child) > 130 && lv_obj_get_y(child) + lv_obj_get_height(child) <= 196);
            QVERIFY(!lv_obj_check_type(child, &lv_label_class) || lv_obj_get_y(child) < 92 || lv_obj_get_y(child) > 196);
        }
    }
    QVERIFY(bars > 0);
    // PC at work before a reader was found
    Screens none;
    none.device->chip = "{}";
    QVERIFY(none.until([&] { return none.device->session.view().tag == Tag::NoReader; }));
    none.device->pc = true;
    QVERIFY(none.until([&] { return none.device->session.view().tag == Tag::PcBusy; }));
    QVERIFY(none.shows("The PC is using the reader"));
}

void TestDeviceUi::settingsByTouch()
{
    Screens s;
    // A finger that slid off picks nothing
    g_finger = {292, 56};
    g_down = true;
    lvgl(20);
    g_finger = {292, 200};
    lvgl(20);
    g_down = false;
    lvgl(40);
    s.show();
    QVERIFY(!s.shows("Display off after"));
    s.tap(292, 56);
    QVERIFY(s.shows("Display off after"));
    QVERIFY(s.shows("30 s"));
    QVERIFY(s.shows("v1005"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Display off after")));
    QVERIFY(s.tap(OSC_TR("OsdUi", "%1 min").arg(5)));
    QCOMPARE(s.offSeconds, 300u);
    QVERIFY(s.shows("5 min"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Display off after")));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Never")));
    QCOMPARE(s.offSeconds, 0u);
    s.drag(400, 190);
    lvgl(1000);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Language")));
    QVERIFY(s.tap(osc::Text("", "Deutsch")));
    QCOMPARE(s.stored, Language::German);
    QVERIFY(s.shows("Sprache"));
    s.tap(28, 56);
    QVERIFY(s.shows("OmniSpool"));
}

void TestDeviceUi::brightness_data()
{
    screens_data();
}

void TestDeviceUi::brightness()
{
    QFETCH(Language, language);
    const osc::Text title = OSC_TR("OsdUi", "Brightness");
    const auto marked = [] {
        QStringList rows;
        for (lv_obj_t *label : Screens::labels()) {
            if (Screens::text(label) == QString::fromUtf8(LV_SYMBOL_OK))
                rows << Screens::text(lv_obj_get_child(lv_obj_get_parent(label), 0));
        }
        return rows;
    };
    Screens s(language);
    s.tap(292, 56);
    QVERIFY(s.shows("100 %")); // as delivered
    QVERIFY(s.tap(title));
    QCOMPARE(s.ui->page(), Page::Brightness);
    QCOMPARE(marked(), QStringList{u"100 %"_s});
    check(u"settings-brightness-"_s + QString::fromUtf8(QTest::currentDataTag()));
    int level = 0;
    for (const char *step : {"20 %", "40 %", "60 %", "80 %", "100 %"}) {
        QVERIFY(s.tap(plain(step)));
        QCOMPARE(s.brightness, ++level);
        QCOMPARE(s.ui->page(), Page::Brightness); // to compare them
        QCOMPARE(marked(), QStringList{QString::fromLatin1(step)});
    }
    QVERIFY(s.tap(plain("40 %")));
    s.tap(28, 56);
    QCOMPARE(s.ui->page(), Page::Settings);
    QVERIFY(s.shows("40 %") && !s.shows("100 %"));
    QCOMPARE(s.brightness, 2);
    // Stored before the start
    Screens dark(language, Rc522, false, false, osd::FirmwareNote::None, false, 0, 1);
    dark.tap(292, 56);
    QVERIFY(dark.shows("20 %"));
    QVERIFY(dark.tap(title));
    QCOMPARE(marked(), QStringList{u"20 %"_s});
    QCOMPARE(dark.brightness, 0); // nothing stored again
}

void TestDeviceUi::lastTag_data()
{
    screens_data();
}

// What was read stays without the tag
void TestDeviceUi::lastTag()
{
    QFETCH(Language, language);
    const QString suffix = u"-"_s + QString::fromUtf8(QTest::currentDataTag());
    const auto shot = [&](const char *name) { check(u"last-"_s + QString::fromUtf8(name) + suffix); };
    const osc::Text band = OSC_TR("OsdUi", "No longer on the reader"), small = OSC_TR("OsdUi", "no longer on the reader"),
                    place = OSC_TR("OsdUi", "Place a tag on the reader"), save = OSC_TR("OsdUi", "Save scan");
    const auto shows = [](const osc::Text &text) { return Screens::shows(osd::texts::render(text).c_str()); };
    Screens s(language);
    const osd::View &view = s.device->session.view();
    const auto present = [&](auto *tag) {
        s.device->place(tag);
        QVERIFY(s.until([&] { return view.tag == Tag::Present; }));
    };
    const auto lift = [&] {
        s.device->noTag();
        QVERIFY(s.until([&] { return view.lifted; }));
    };
    FakeNtag tag(u"NTAG215"_s);
    writeOpenSpool(&tag);
    present(&tag);
    QVERIFY(!shows(small) && s.shows("NTAG215"));
    s.tap(290, 112); // no clearing while it lies there
    QCOMPARE(s.ui->page(), Page::Tag);
    QVERIFY(!shows(band));
    // Its page stays, too
    lift();
    QCOMPARE(s.ui->page(), Page::Tag);
    QVERIFY(shows(band) && s.shows("Acme"));
    shot("tag");
    s.tap(28, 56);
    QVERIFY(shows(small) && s.shows("Acme") && !s.shows("NTAG215") && !shows(place));
    shot("start");
    // No action takes it for present
    QVERIFY(s.tap(osc::tagreset::Flow::title()));
    QCOMPARE(view.state, State::None);
    QCOMPARE(s.ui->page(), Page::Start);
    QVERIFY(s.tap(plain("Acme")));
    QCOMPARE(s.ui->page(), Page::Tag);
    s.tap(28, 56);
    // Cleared
    for (const QPoint at : {QPoint(284, 108), QPoint(300, 98), QPoint(258, 122)}) {
        present(&tag);
        lift();
        QVERIFY(shows(small));
        s.tap(at.x(), at.y());
        QVERIFY(shows(place) && !shows(small));
        QCOMPARE(s.ui->page(), Page::Start);
    }
    s.tap(160, 140);
    QCOMPARE(s.ui->page(), Page::Start);
    // Empty tag, then one without a signature
    FakeNtag empty(u"NTAG215"_s);
    present(&empty);
    lift();
    shot("start-empty");
    FakeNtag clone(u"NTAG215"_s);
    clone.uid = u"04AABBCCDDEE80"_s;
    clone.sig = QString(64, u'0');
    osc::openspool::Data data = openSpoolData();
    data.brand = "Manufacturer with a long name";
    writeOpenSpool(&clone, data);
    present(&clone);
    QVERIFY(!view.card.warning.isEmpty());
    lift();
    check(u"last-start-warning"_s + suffix, true);
    s.tap(284, 108);
    QVERIFY(shows(place));
    // Without the tag there is nothing to save
    FakeClassic bambu = bambuTag();
    present(&bambu);
    s.tap(160, 144);
    QVERIFY(shows(save));
    lift();
    QCOMPARE(s.ui->page(), Page::Tag);
    QVERIFY(shows(band) && !shows(save));
    shot("tag-bambu");
    // The next tag closes the page
    s.device->place(&tag);
    QVERIFY(s.until([&] { return view.tag == Tag::Checking; }));
    QCOMPARE(s.ui->page(), Page::Start);
    QVERIFY(s.until([&] { return view.tag == Tag::Present; }));
    // Written data stays after the result
    osc::openspool::Data red = openSpoolData();
    red.brand = "Kelly";
    s.device->session.begin(osd::openSpoolMode(red, osc::TagProtection::None, nullptr), s.device->now);
    QVERIFY(s.until([&] { return view.state == State::Done; }));
    s.device->run(2000);
    s.device->noTag();
    s.device->run(1000);
    s.show();
    QCOMPARE(view.state, State::Done);
    QVERIFY(s.tap(plain("OK")));
    QVERIFY(s.shows("Kelly") && shows(small) && !s.shows("Acme"));
}

void TestDeviceUi::stepInPlace()
{
    Screens s;
    FakeClassic tag(64);
    writeOpenSpool(&tag);
    s.device->place(&tag);
    s.device->events = true;
    QVERIFY(s.until([&] { return s.device->session.view().total > 0; }));
    lv_obj_t *first = lv_obj_get_child(lv_screen_active(), 0);
    const unsigned revision = s.device->session.revision();
    while (s.device->session.revision() == revision && s.device->session.view().tag == Tag::Checking) {
        QCOMPARE(lv_obj_get_child(lv_screen_active(), 0), first);
        s.device->turn();
        if (s.device->session.revision() == revision)
            s.show();
    }
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
}

namespace {

// On every form
osc::Text writeButton()
{
    return osc::Text("", LV_SYMBOL_UPLOAD "  %1").arg(osd::texts::render(OSC_TR("OpenSpoolTab", "Write tag")));
}

// Bambu Lab, PLA, Jade White through the lists
void pickJadeWhite(Screens *s)
{
    s->ui->open(Page::Form);
    s->show();
    s->tap(160, 130);
    s->tap(160, 116); // search field
    QVERIFY(s->type(u"bambu"_s));
    QVERIFY(s->tap(plain("Bambu Lab")));
    QVERIFY(s->tap(plain("PLA")));
    s->tap(160, 116);
    QVERIFY(s->type(u"jade"_s));
    QVERIFY(s->tap(plain("Jade White")));
    QCOMPARE(s->ui->filament().data.colorName, "Jade White");
}

} // namespace

void TestDeviceUi::openSpoolScreens_data()
{
    screens_data();
}

void TestDeviceUi::openSpoolScreens()
{
    QFETCH(Language, language);
    const QString suffix = u"-"_s + QString::fromUtf8(QTest::currentDataTag());
    const auto shot = [&](const char *name) { check(QString::fromUtf8(name) + suffix); };
    Screens s(language);
    FakeNtag tag(u"NTAG215"_s);
    s.device->place(&tag);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    shot("start-empty");
    s.tap(83, 270);
    shot("form-empty");
    s.tap(160, 130);
    shot("makers");
    s.tap(160, 116);
    shot("makers-keys");
    QVERIFY(s.type(u"bam"_s));
    shot("makers-search");
    QVERIFY(s.tap(plain("Bambu Lab")));
    shot("materials");
    QVERIFY(s.tap(plain("PLA")));
    shot("colors");
    s.tap(160, 116);
    QVERIFY(s.type(u"jade"_s));
    shot("colors-search");
    QVERIFY(s.key(u"OK"_s));
    shot("colors-found");
    QVERIFY(s.tap(plain("Jade White")));
    shot("form");
    s.drag(380, 200);
    lvgl(1000);
    shot("form-end");
    // A range beside the longest name
    s.drag(200, 400);
    lvgl(1000);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Filament type")));
    shot("types");
    QVERIFY(s.tap(plain("ABS")));
    s.ui->open(Page::Temperature);
    s.show();
    for (int i = 0; i < 4; ++i)
        s.tap(280, 284); // plus, "to"
    QVERIFY(s.tap(plain("OK")));
    s.drag(200, 400);
    lvgl(1000);
    shot("form-range");
    s.ui->open(Page::Temperature);
    s.show();
    shot("temperature");
    s.ui->open(Page::Weight);
    s.show();
    shot("weight");
    QVERIFY(s.tap(OSC_TR("OsdUi", "Other weight ...")));
    shot("weight-own");
    s.ui->open(Page::Diameter);
    s.show();
    shot("diameter");
    s.ui->open(Page::Protection);
    s.show();
    shot("protection");
    // Own color of the same material
    s.ui->open(Page::Form);
    s.show();
    s.tap(160, 130);
    QVERIFY(s.tap(plain("Bambu Lab"))); // last used
    QVERIFY(s.tap(plain("PLA")));
    s.tap(160, 116);
    QVERIFY(s.type(u"zzz"_s));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Other color ...")));
    shot("palette");
    QVERIFY(s.tap(OSC_TR("OsdUi", "Other color (hex code)")));
    shot("hex-empty");
    QVERIFY(s.type(u"64B5F6"_s));
    shot("hex");
    QVERIFY(s.key(u"OK"_s));
    s.drag(380, 200);
    lvgl(1000);
    shot("form-own");
    QVERIFY(s.tap(OSC_TR("OsdUi", "Color name")));
    shot("color-name");
    QVERIFY(s.key(u"123"_s));
    shot("keys-digits");
    QVERIFY(s.key(u"#+="_s));
    shot("keys-symbols");
    s.ui->open(Page::Start);
    s.show();
    shot("start-fits");
    // Process
    s.tap(83, 270);
    s.device->noTag();
    s.tap(160, 440);
    shot("write-wait");
    s.device->place(&tag);
    // Slips away while it is checked and written
    const osc::Text hold = OSC_TR("OsdUi", "Hold the tag to the reader again");
    const auto slip = [&](State state, const char *name) {
        QVERIFY(s.until([&] { return s.device->session.view().state == state && s.device->session.view().total > 0; }));
        QVERIFY(!s.shows(osd::texts::render(hold).c_str()));
        s.device->now += 1000;
        s.device->session.searches(1000, s.device->now);
        s.show();
        QVERIFY(s.shows(osd::texts::render(hold).c_str()));
        shot(name);
        s.device->session.searches(0, s.device->now);
        s.show();
        QVERIFY(!s.shows(osd::texts::render(hold).c_str()));
    };
    s.device->events = true; // with the bar
    s.device->session.searches(0, s.device->now);
    slip(State::Check, "check-lost");
    slip(State::Write, "write-lost");
    s.device->events = false;
    shot("write-running");
    QVERIFY(s.until([&] { return s.device->session.view().state == State::Done; }));
    shot("write-done");
    QVERIFY(s.tap(OSC_TR("OsdUi", "Next tag")));
    shot("write-next");
    FakeClassic bambu = bambuTag();
    s.device->place(&bambu);
    QVERIFY(s.until([&] { return s.device->session.view().state == State::Refused; }));
    shot("write-refused");
    s.tap(80, 440);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    s.drag(380, 200);
    lvgl(1000);
    shot("form-not-fitting");
    s.ui->open(Page::Protection);
    s.show();
    QVERIFY(s.tap(OSC_TR("NtagProtectionBox", "Lock permanently (can never be changed again)")));
    s.device->place(&tag);
    s.tap(160, 440);
    QVERIFY(s.until([&] { return s.device->session.view().state == State::Ask; }));
    shot("write-lock");
    s.tap(160, 440);
    // Blank tag without capability container
    tag.cc = QByteArray(4, '\0');
    s.ui->open(Page::Protection);
    s.show();
    QVERIFY(s.tap(OSC_TR("NtagProtectionBox", "None")));
    s.tap(160, 440);
    QVERIFY(s.until([&] { return s.device->session.view().state == State::Ask; }));
    shot("write-format");
}

void TestDeviceUi::bambuReadScreens_data()
{
    screens_data();
}

void TestDeviceUi::bambuReadScreens()
{
    using Card = osd::Storage::State;
    using Written = osd::Storage::Written;
    QFETCH(Language, language);
    const bool english = language == Language::English;
    const QString suffix = u"-"_s + QString::fromUtf8(QTest::currentDataTag());
    const auto shot = [&](const char *name) { check(u"bambu-"_s + QString::fromUtf8(name) + suffix); };
    Screens s(language);
    const auto state = [&] { return s.device->session.view().state; };
    const auto ended = [&] { return state() == State::Done || state() == State::Failed || state() == State::Refused; };
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::None; }));
    shot("start-none");
    FakeNtag ntag(u"NTAG215"_s);
    s.device->place(&ntag);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    shot("start-other");
    // Nothing to save
    s.tap(160, 144);
    QCOMPARE(s.ui->page(), Page::Tag);
    QVERIFY(!s.shows(english ? "Save scan" : "Scan speichern"));
    s.tap(28, 56);
    // No card
    FakeClassic a = bambuTag(), b = bambuTag("5A2B3C4D"), c = bambuTag("0A2B3C4D");
    s.card.state = Card::NoCard;
    s.device->place(&a);
    QVERIFY(s.until([&] { return s.device->session.view().card.content == osc::taganalysis::Content::Bambu; }));
    s.tap(160, 144);
    QVERIFY(s.contains("#112233") && !s.contains("#112233FF"));
    shot("tag");
    QVERIFY(s.tap(OSC_TR("OsdUi", "Save scan")));
    QCOMPARE(state(), State::Failed);
    shot("no-card");
    s.card.state = Card::NoFileSystem;
    QVERIFY(s.tap(OSC_TR("OsdUi", "Try again")));
    QCOMPARE(state(), State::Failed);
    shot("no-file-system");
    s.card.state = Card::Ready;
    // Another tag
    s.device->place(&ntag);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Try again")));
    QVERIFY(s.until(ended));
    QCOMPARE(state(), State::Refused);
    if (english)
        QVERIFY(s.shows("Not saved"));
    shot("refused");
    s.device->place(&a);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Try again")));
    QVERIFY(s.until([&] { return state() == State::Check; }));
    if (english)
        QVERIFY(s.contains("Reading the tag"));
    shot("reading");
    QVERIFY(s.until(ended));
    QCOMPARE(state(), State::Done);
    shot("saved");
    QVERIFY(s.tap(OSC_TR("OsdUi", "Next tag")));
    s.device->run(2000);
    s.show();
    QCOMPARE(state(), State::Wait);
    shot("next");
    // Faults of the card
    s.card.fault = Written::Full;
    s.device->place(&b);
    QVERIFY(s.until(ended));
    QCOMPARE(state(), State::Failed);
    shot("full");
    s.card.fault = Written::Failed;
    QVERIFY(s.tap(OSC_TR("OsdUi", "Try again")));
    QVERIFY(s.until(ended));
    shot("save-failed");
    s.card.fault = Written::Ok;
    // A file that is not readable now
    s.card.readFaults = 4;
    QVERIFY(s.tap(OSC_TR("OsdUi", "Try again")));
    QVERIFY(s.until(ended));
    QCOMPARE(state(), State::Failed);
    shot("kept");
    s.card.readFaults = 0;
    // Sectors that do not read
    s.device->tag = [&](const QJsonObject &o) {
        const int block = o.value(u"block"_s).toInt();
        const bool all = o.value(u"cmd"_s) == "mfcread"_L1 && o.value(u"count"_s).toInt() == 4;
        return all && block % 8 == 4 ? error("read_failed") : c.handle(o);
    };
    QVERIFY(s.tap(OSC_TR("OsdUi", "Try again")));
    QVERIFY(s.until(ended));
    QCOMPARE(s.device->session.view().code, "read_failed");
    shot("sectors");
    // Known already
    s.device->place(&a);
    s.device->session.leave(s.device->now);
    s.ui->open(Page::Start);
    QVERIFY(s.until([&] { return s.device->session.view().card.content == osc::taganalysis::Content::Bambu; }));
    shot("start-bambu");
    s.tap(160, 144);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Save scan")));
    QVERIFY(s.until(ended));
    QCOMPARE(state(), State::Done);
    shot("known");
    QCOMPARE(s.card.files.size(), size_t(1));
    QVERIFY(!s.device->commands.contains(u"mfcwrite"_s) && !s.device->commands.contains(u"ntagwrite"_s));

    // Also with a reader that writes no clones
    Screens other(language, Pn5180);
    other.device->place(&a);
    QVERIFY(other.until([&] { return other.device->session.view().tag == Tag::Present; }));
    if (english)
        QVERIFY(other.shows("Write OpenPrintTag") && !other.shows("Write Bambu Lab"));
    shot("start-three");
    other.tap(160, 144);
    QVERIFY(other.tap(OSC_TR("OsdUi", "Save scan")));
    QVERIFY(other.until([&] { return other.device->session.view().state == State::Done; }));
    QCOMPARE(other.card.files.size(), size_t(1));
}

namespace {

// The app's dump, key B from the UID
osc::Bytes dumpFile(const QByteArray &uid, const char *name = "PLA Basic", const char *color = "FEC600FF")
{
    FakeClassic tag = bambuTag(uid);
    tag.memory.replace(4 * 16, 16, QByteArray(name).leftJustified(16, '\0'));
    tag.memory.replace(5 * 16, 4, QByteArray::fromHex(color));
    tag.memory.replace(12 * 16, 16, "2024_07_15_09_30");
    osc::bambu::Dump dump{uid.toStdString(), corebridge::toBytes(tag.memory)};
    for (int s = 0; s < 16; ++s)
        dump.data.replace(size_t(s * 64 + 58), 6, 6, '\0');
    dump.addDerivedKeys(corebridge::hmacSha256);
    return dump.toJson();
}

const std::string Scans = "/OmniSpool/bambu_scans/";

osc::bambu::Dump packed(const QByteArray &uid, const char *type = "PLA Basic", const char *hex = "FEC600FF")
{
    return parseDump(dumpFile(uid, type, hex));
}

const std::string BambuIndex = osd::dataPath(osc::originals::indexName(osd::DataKind::Bambu)),
                  BambuData = osd::dataPath(osc::originals::dataName(osd::DataKind::Bambu));

// Made up, long names as in the collection
void fillCollection(FakeCard *card)
{
    static const FakeOriginals::Files All = [] {
        const QMap<QByteArray, QByteArrayList> types{
            {"ABS", {"ABS", "ABS-GF"}},
            {"ASA", {"ASA", "ASA Aero", "ASA-CF"}},
            {"PC", {"PC", "PC FR"}},
            {"PETG", {"PETG Basic", "PETG CF", "PETG HF", "PETG Matte", "PETG Translucent"}},
            {"PLA", {"PLA Aero", "PLA Basic", "PLA Basic Gradient", "PLA Galaxy", "PLA Matte", "PLA Metal",
                     "PLA Silk Multi-Color", "PLA Silk+", "PLA Tough+", "PLA Translucent", "PLA-CF"}},
            {"Support Material", {"PVA", "Support for ABS", "Support for PA-PET", "Support for PLA (New Version)",
                                  "Support for PLA-PETG"}},
            {"TPU", {"TPU 75A (2.85mm)", "TPU for AMS"}}};
        FakeOriginals web;
        web.git[osd::DataKind::Bambu].files.clear();
        quint32 uid = 0x0A000000;
        const auto add = [&](const QByteArray &folder) {
            web.addDump(folder, packed(QByteArray::number(++uid, 16).rightJustified(8, '0').toUpper()));
        };
        for (auto it = types.begin(); it != types.end(); ++it) {
            for (const QByteArray &type : it.value()) {
                if (type != "PLA Basic")
                    add(it.key() + '/' + type + "/Black");
            }
        }
        for (const char *color : {"Bambu Green", "Beige", "Black", "Blue Grey", "Cocoa Brown", "Dark Gray", "Gold",
                                  "Indigo Purple", "Jade White", "Mistletoe Green", "Orange", "Pumpkin Orange", "Red",
                                  "Silver", "Sunflower Yellow", "Turquoise", "Yellow"}) {
            for (int i = 0; i < 2; ++i) // another one for the next clone
                add("PLA/PLA Basic/" + QByteArray(color));
        }
        FakeOriginals::Files files;
        web.put(osd::DataKind::Bambu, &files);
        return files;
    }();
    for (const auto &[path, content] : All)
        card->files[path] = content;
}

// A small one: one dump a color
void smallCollection(FakeCard *card, const QByteArrayList &unusable = {})
{
    FakeOriginals web;
    web.git[osd::DataKind::Bambu].files.clear();
    const auto add = [&](const char *folder, const char *uid, const char *hex = "FEC600FF") {
        osc::bambu::Dump dump = packed(uid, "PLA Basic", hex);
        if (unusable.contains(uid))
            dump.data.replace(3 * 16 + 6, 4, 4, '\0'); // access bits
        web.addDump(folder, dump);
    };
    for (const char *uid : {"0A000001", "0A000002", "0A000003", "0A000004"})
        add("ABS/ABS/Red", uid);
    add("PLA/PLA Basic/Blue", "0B000001");
    add("PLA/PLA Basic/Clear", "0C000001", "00000000");
    add("PLA/PLA Silk/Gold", "0D000001");
    web.put(osd::DataKind::Bambu, &card->files);
}

} // namespace

void TestDeviceUi::bambuCloneScreens_data()
{
    screens_data();
}

void TestDeviceUi::bambuCloneScreens()
{
    QFETCH(Language, language);
    const QString suffix = u"-"_s + QString::fromUtf8(QTest::currentDataTag());
    const auto shot = [&](const char *name) { check(u"clone-"_s + QString::fromUtf8(name) + suffix); };
    Screens s(language, Rc522, false, true);
    const auto state = [&] { return s.device->session.view().state; };
    const auto ended = [&] {
        return state() == State::Done || state() == State::Failed || state() == State::Refused || state() == State::Ask;
    };
    fillCollection(&s.card);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::None; }));
    shot("start");
    QVERIFY(s.tap(OSC_TR("OsdUi", "Write Bambu Lab")));
    shot("loading");
    s.read();
    shot("materials");
    QVERIFY(s.tap(plain("PLA")));
    shot("types");
    QVERIFY(s.tap(plain("PLA Basic")));
    for (int i = 0; i < 10; ++i)
        s.show();
    shot("colors");
    // Every row is whole
    s.ui->open(Page::CloneMaterials);
    s.show();
    for (const char *material : {"ABS", "ASA", "PC", "PETG", "Support Material"}) {
        QVERIFY(s.tap(plain(material)));
        shot((QByteArray("types-") + QByteArray(material).left(4)).constData());
        s.tap(28, 56);
    }
    QVERIFY(s.tap(plain("PLA")));
    QVERIFY(s.tap(plain("PLA Basic")));
    for (int i = 0; i < 9 && !s.shows("Sunflower Yellow"); ++i)
        s.drag(420, 120);
    lvgl(1000);
    QVERIFY(s.tap(plain("Sunflower Yellow")));
    shot("source");
    // CUID: the AMS warning is visible at once
    FakeClassic cuid(64);
    cuid.block0Writable = true;
    QVERIFY(s.tap(writeButton()));
    shot("wait");
    s.device->place(&cuid);
    QVERIFY(s.until(ended));
    shot("cuid");
    s.tap(160, 368);
    QVERIFY(s.until([&] { return state() == State::Write && s.device->session.view().total > 0; }));
    shot("running");
    QVERIFY(s.until(ended));
    QCOMPARE(state(), State::Done);
    shot("done-warning");
    lv_area_t text, area;
    lv_obj_t *caution = s.find(QString::fromStdString(osd::texts::render(s.device->session.view().caution)));
    QVERIFY(caution);
    lv_obj_get_coords(caution, &text);
    lv_obj_get_coords(lv_obj_get_parent(caution), &area);
    QVERIFY(text.y1 >= area.y1 && text.y2 <= area.y2);
    s.tap(160, 440);
    // Same tag again: the question says data goes
    QVERIFY(s.tap(writeButton()));
    QVERIFY(s.until(ended));
    QCOMPARE(state(), State::Ask);
    QVERIFY(s.contains(cuid.uid.toLatin1().constData()));
    shot("cuid-used");
    s.tap(160, 368);
    // Half of the first of three stages
    QVERIFY(s.until([&] { return state() == State::Write && s.device->session.view().total == 3 * 16
                              && s.device->session.view().done == 8; }));
    shot("emptying");
    QVERIFY(s.until(ended));
    QCOMPARE(state(), State::Done);
    s.tap(160, 440);
    // A FUID tag in use
    FakeClassic used(64);
    used.block0Writable = true;
    used.extraMagic << u"fuid"_s;
    used.setTrailer(5, mfc::transportKey(), QByteArray::fromHex("7F0788"), 0x40, mfc::transportKey());
    s.device->place(&used);
    QVERIFY(s.tap(writeButton()));
    QVERIFY(s.until(ended));
    QCOMPARE(state(), State::Ask);
    shot("fuid-used");
    s.tap(160, 440);
    // FUID, UFUID and a filled Gen 4 tag
    FakeClassic fuid(64), ufuid = bambuTag(), gen4 = bambuTag("5A2B3C4D");
    fuid.block0Writable = true;
    fuid.extraMagic << u"fuid"_s;
    ufuid.gen1a = true;
    ufuid.extraMagic << u"uscuid"_s;
    gen4.gen4 = true;
    const std::pair<const char *, FakeClassic *> tags[] = {{"fuid", &fuid}, {"ufuid", &ufuid}, {"gen4", &gen4}};
    for (const auto &[name, tag] : tags) {
        s.device->place(tag);
        QVERIFY(s.tap(writeButton()));
        QVERIFY(s.until(ended));
        QCOMPARE(state(), State::Ask);
        shot(name);
        s.tap(160, 440);
        QCOMPARE(state(), State::None);
    }
    // A clone without a warning
    QVERIFY(s.tap(writeButton()));
    QVERIFY(s.until(ended));
    s.tap(160, 368);
    QVERIFY(s.until(ended));
    QCOMPARE(state(), State::Done);
    shot("done");
    s.tap(160, 440);
    // Not a magic tag
    FakeClassic other(64);
    s.device->place(&other);
    QVERIFY(s.tap(writeButton()));
    QVERIFY(s.until(ended));
    shot("refused");
    s.tap(80, 440);
    // Broken off
    cuid = FakeClassic(64);
    cuid.block0Writable = true;
    cuid.sectorsLeft = 3;
    s.device->place(&cuid);
    QVERIFY(s.tap(writeButton()));
    QVERIFY(s.until(ended));
    s.tap(160, 368);
    QVERIFY(s.until(ended));
    QCOMPARE(state(), State::Failed);
    shot("broken");
    const QByteArray broken = cuid.uid.toLatin1();
    s.tap(80, 440);
    QVERIFY(!s.contains(broken.constData())); // that UID is on a tag now
    s.device->noTag();
    // Own scans
    s.ui->open(Page::CloneMaterials);
    s.show();
    s.drag(420, 120);
    lvgl(1000);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Own scans")));
    shot("scans-none");
    QVERIFY(s.shows(language == Language::English ? "None saved" : "Keine gespeichert"));
    s.tap(28, 56);
    s.drag(420, 120);
    lvgl(1000);
    s.card.state = osd::Storage::State::NoCard;
    QVERIFY(s.tap(OSC_TR("OsdUi", "Own scans")));
    QVERIFY(s.shows(language == Language::English ? "Not available" : "Nicht verfügbar"));
    s.card.state = osd::Storage::State::Ready;
    s.tap(28, 56);
    QVERIFY(s.shows("ABS") && !s.contains("microSD"));
    s.card.files[Scans + "3A1C6DAE.json"] = dumpFile("3A1C6DAE");
    s.card.files[Scans + "3B1C6DAE.json"] = "broken";
    s.card.files[Scans + "3C1C6DAE.json"] = dumpFile("3C1C6DAE", "Support for PLA", "00000000");
    s.drag(420, 120);
    lvgl(1000);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Own scans")));
    for (int i = 0; i < 6; ++i)
        s.show();
    shot("scans");
    QVERIFY(s.tap(plain("PLA Basic")));
    shot("scan");
    s.tap(28, 56);
    QVERIFY(s.tap(plain("3B1C6DAE")));
    shot("scan-broken");
    // Problems with the card
    for (const auto card : {osd::Storage::State::NoCard, osd::Storage::State::NoFileSystem, osd::Storage::State::Ready}) {
        s.card.state = card;
        if (card == osd::Storage::State::Ready)
            s.card.files.erase(BambuIndex);
        s.ui->open(Page::Start);
        s.show();
        QVERIFY(s.tap(OSC_TR("OsdUi", "Write Bambu Lab")));
        s.read();
        shot(card == osd::Storage::State::NoCard ? "no-card" : card == osd::Storage::State::Ready ? "no-index" : "no-fat");
    }
    s.card.files[BambuIndex] = "{}";
    // Back from there reads the card again
    QVERIFY(s.tap(OSC_TR("OsdUi", "Load")));
    QCOMPARE(s.ui->page(), Page::Databases);
    s.tap(28, 56);
    QCOMPARE(s.ui->page(), Page::CloneMaterials);
    s.read();
    shot("bad-index");
}

// Every clone gets another UID
void TestDeviceUi::bambuCloneByTouch()
{
    Screens s;
    smallCollection(&s.card);
    const auto state = [&] { return s.device->session.view().state; };
    const auto ended = [&] { return state() == State::Done || state() == State::Failed || state() == State::Refused; };
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::None; }));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Write Bambu Lab")));
    s.read();
    QVERIFY(s.tap(plain("ABS"))); // one type and one color
    QCOMPARE(s.ui->page(), Page::CloneSource);
    QStringList uids;
    for (int i = 0; i < 6; ++i) {
        FakeClassic tag(64);
        tag.gen4 = true;
        s.device->place(&tag);
        QVERIFY(s.tap(writeButton()));
        QVERIFY(s.until(ended));
        QCOMPARE(state(), State::Done);
        QVERIFY(!s.shows("Next tag"));
        QVERIFY(tag.uid.startsWith(u"0A00000"_s));
        QVERIFY(uids.isEmpty() || uids.last() != tag.uid);
        uids << tag.uid;
        s.tap(160, 440);
        QCOMPARE(state(), State::None);
        QCOMPARE(s.ui->page(), Page::CloneSource);
        QVERIFY(!s.contains(tag.uid.toLatin1().constData()));
        s.device->noTag();
        s.device->run(1000);
        s.show();
    }
    // The tag taken away instead of "OK"
    FakeClassic tag(64), next(64);
    tag.gen4 = next.gen4 = true;
    next.uid = u"01020304"_s;
    s.device->place(&tag);
    QVERIFY(s.tap(writeButton()));
    QVERIFY(s.until(ended));
    s.device->noTag();
    s.device->run(2000);
    s.device->place(&next);
    QVERIFY(s.until([&] { return state() == State::None; }));
    s.device->run(3000);
    s.show();
    QCOMPARE(next.uid, u"01020304"_s); // nothing without a tap
    QVERIFY(!s.contains(tag.uid.toLatin1().constData()));
    // Refused: the same dump again
    next.sectorsLeft = 0;
    FakeClassic plainTag(64);
    s.device->place(&plainTag);
    QVERIFY(s.tap(writeButton()));
    QVERIFY(s.until(ended));
    QCOMPARE(state(), State::Refused);
    s.device->place(&next);
    next.sectorsLeft = -1;
    s.tap(237, 440); // "Try again"
    QVERIFY(s.until(ended));
    QCOMPARE(state(), State::Done);
    s.tap(160, 440);
    // Stopped after block 0: another tag, another UID
    for (const bool single : {false, true}) { // ABS, PLA Silk
        FakeClassic first(64), second(64);
        first.gen4 = second.gen4 = true;
        second.uid = u"01020304"_s;
        s.tap(28, 56);
        if (single) {
            s.device->noTag();
            QVERIFY(s.tap(plain("PLA")));
            QVERIFY(s.tap(plain("PLA Silk")));
        } else {
            QVERIFY(s.tap(plain("ABS")));
        }
        QCOMPARE(s.ui->page(), Page::CloneSource);
        s.device->tag = [&](const QJsonObject &o) {
            return o.value(u"data"_s).toString().startsWith(u"CF00000000CD01"_s) ? error("no_tag") : first.handle(o);
        };
        QVERIFY(s.tap(writeButton()));
        QVERIFY(s.until(ended));
        QCOMPARE(state(), State::Failed);
        QVERIFY(first.uid.startsWith(u'0'));
        s.device->place(&second);
        s.tap(237, 440); // "Try again"
        QVERIFY(s.until(ended));
        QCOMPARE(state(), single ? State::Done : State::Refused);
        QCOMPARE(second.uid == first.uid, single);
        s.tap(single ? 160 : 83, 440); // "Back", "OK"
        QCOMPARE(state(), State::None);
        if (single)
            break;
        QVERIFY(s.tap(writeButton()));
        QVERIFY(s.until(ended));
        QCOMPARE(state(), State::Done);
        QVERIFY(second.uid != first.uid);
        s.tap(160, 440);
    }
    s.tap(28, 56);
    // Back to start; a double tap opens nothing
    s.tap(28, 56);
    QCOMPARE(s.ui->page(), Page::CloneMaterials);
    s.device->noTag();
    s.tapTwice(160, 176); // PLA, below it the second type
    QCOMPARE(s.ui->page(), Page::CloneTypes);
    s.tap(28, 56);
    s.tap(28, 56);
    QCOMPARE(s.ui->page(), Page::Start);
}

// Unusable dumps, and the way back
// Any draw: a stopped FUID clone gets its
void TestDeviceUi::bambuCloneFinishes()
{
    Screens s;
    smallCollection(&s.card);
    const auto state = [&] { return s.device->session.view().state; };
    const auto ended = [&] { return state() == State::Done || state() == State::Failed || state() == State::Refused; };
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::None; }));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Write Bambu Lab")));
    s.read();
    QVERIFY(s.tap(plain("ABS")));
    for (const char *uid : {"0A000001", "0A000002", "0A000003", "0A000004", "0B000001"}) {
        osc::bambu::Dump dump;
        QVERIFY(s.card.dumps()->find(uid, &dump) == osd::Dumps::Found::Dump);
        const QByteArray data = corebridge::toQByteArray(dump.data);
        FakeClassic tag(64);
        tag.uid = QString::fromLatin1(uid);
        tag.memory.replace(0, 64, data.left(64)); // stopped after sector 0
        const QByteArray half = tag.memory;
        s.device->place(&tag);
        QVERIFY(s.tap(writeButton()));
        QVERIFY(s.until(ended));
        const bool isAbs = uid[1] == 'A';
        QCOMPARE(state(), isAbs ? State::Done : State::Refused);
        QCOMPARE(tag.memory, isAbs ? data : half);
        s.tap(160, 440);
        s.device->noTag();
        s.device->run(1000);
        s.show();
    }
}

void TestDeviceUi::bambuCloneCollection()
{
    Screens s;
    // Three of four are of no use
    smallCollection(&s.card, {"0A000001", "0A000002", "0A000003"});
    const auto openIt = [&] {
        s.ui->open(Page::Start);
        s.show();
        const bool tapped = s.tap(OSC_TR("OsdUi", "Write Bambu Lab"));
        s.read();
        return tapped;
    };
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::None; }));
    // Given up while read: memory free
    const long users = s.card.inUse.use_count();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Write Bambu Lab")));
    s.device->now += 100;
    s.show();
    QVERIFY(s.contains("Reading the card") && s.card.inUse.use_count() > users);
    s.tap(28, 56);
    QCOMPARE(s.ui->page(), Page::Start);
    QCOMPARE(s.card.inUse.use_count(), users);
    int found = 0;
    for (int i = 0; i < 12; ++i) {
        QVERIFY(openIt());
        QVERIFY(s.tap(plain("ABS")));
        const bool usable = s.shows(LV_SYMBOL_UPLOAD "  Write tag");
        QVERIFY(s.shows("Not possible") != usable);
        found += usable;
    }
    QVERIFY(found >= 6); // three are tried
    // Not readable: to the page that loads it
    smallCollection(&s.card);
    osc::Bytes &data = s.card.files[BambuData];
    data.replace(data.find("\x0B\0\0\x01"s), 4, 4, 'x');
    QVERIFY(openIt());
    QVERIFY(s.tap(plain("PLA")));
    QVERIFY(s.tap(plain("PLA Basic")));
    QVERIFY(s.tap(plain("Blue")));
    QVERIFY(s.contains("The Bambu Lab data on the microSD card is damaged."));
    s.tapTwice(160, 440); // "Load", then the same at this place
    QCOMPARE(s.ui->page(), Page::Databases);
    QVERIFY(s.databases.entry(osd::DataKind::Bambu).date.empty());
    QCOMPARE(s.databases.view().state, osd::DataView::State::Idle);
    smallCollection(&s.card);
    s.tap(28, 56);
    s.read();
    QVERIFY(s.tap(plain("PLA")));
    QVERIFY(s.tap(plain("PLA Basic")));
    QVERIFY(s.tap(plain("Blue")));
    QVERIFY(s.shows("PLA Basic") && s.shows(LV_SYMBOL_UPLOAD "  Write tag"));
    // Card pulled out
    s.card.state = osd::Storage::State::NoCard;
    s.tap(28, 56);
    QCOMPARE(s.ui->page(), Page::CloneColors);
    QVERIFY(s.tap(plain("Clear")));
    QVERIFY(s.contains("No microSD card found"));
    s.card.state = osd::Storage::State::Ready;
    s.tapTwice(160, 440); // "Try again", then at this place "Write tag"
    QVERIFY(s.shows(LV_SYMBOL_UPLOAD "  Write tag"));
    QCOMPARE(s.device->session.view().state, State::None);
    // The way back: colors, types, materials
    s.tap(28, 56);
    s.tap(28, 56);
    QCOMPARE(s.ui->page(), Page::CloneTypes);
    QVERIFY(s.tap(plain("PLA Silk"))); // one color
    QCOMPARE(s.ui->page(), Page::CloneSource);
    s.tap(28, 56);
    QCOMPARE(s.ui->page(), Page::CloneTypes);
    // Another reader without magic tags
    Screens other(Language::English, St25r3916);
    QVERIFY(other.until([&] { return other.device->session.view().tag == Tag::None; }));
    QVERIFY(!other.contains("Bambu"));
    // Everything off that this reader can do
    other.ui->open(Page::Modes);
    other.show();
    for (const char *name : {"Write OpenSpool", "Reset tag", "Spoolman"})
        other.tap(plain(name));
    other.ui->open(Page::Start);
    other.show();
    QVERIFY(other.contains("This reader does not support the modes"));
}

// Reads only the files of visible rows
void TestDeviceUi::bambuCloneScans()
{
    Screens s;
    for (int i = 0; i < 40; ++i) {
        const QByteArray uid = "0A0000" + QByteArray::number(16 + i, 16).toUpper();
        s.card.files[Scans + uid.toStdString() + ".json"] = dumpFile(uid, ("Type " + QByteArray::number(i)).constData());
    }
    int reads = 0;
    s.card.onRead = [&] { ++reads; };
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::None; }));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Write Bambu Lab")));
    s.read();
    QVERIFY(s.contains("not on the microSD card yet"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Own scans")));
    for (int i = 0; i < 30; ++i)
        s.show();
    QVERIFY(s.shows("Type 39") && s.shows("Type 33"));
    QVERIFY(reads > 0 && reads <= 9);
    // Scrolling reads on, nothing twice
    for (int n = 0; n < 12; ++n) {
        s.drag(420, 120);
        lvgl(1000);
        for (int i = 0; i < 12; ++i)
            s.show();
    }
    QVERIFY(s.shows("Type 0"));
    QCOMPARE(reads, 40);
    QVERIFY(s.tap(plain("Type 0")));
    QVERIFY(s.shows("0A000010") && s.shows(LV_SYMBOL_UPLOAD "  Write tag"));
    // The same dump again for a scan
    FakeClassic tag(64);
    tag.gen4 = true;
    s.device->place(&tag);
    QVERIFY(s.tap(writeButton()));
    QVERIFY(s.until([&] { return s.device->session.view().state == State::Done; }));
    s.tap(160, 440);
    QVERIFY(s.shows("0A000010"));
    s.tap(28, 56);
    QCOMPARE(s.ui->page(), Page::CloneScans);
    s.tap(28, 56);
    s.read();
    QVERIFY(s.contains("not on the microSD card yet"));
}

namespace {

constexpr std::uint32_t Ring = osd::ui::color::Background; // no color

// Of the row with this name; empty: none
std::optional<std::uint32_t> dotOf(const char *name)
{
    lv_obj_t *label = Screens::find(QString::fromUtf8(name));
    lv_obj_t *row = label ? lv_obj_get_parent(label) : nullptr;
    lv_obj_t *dot = row ? lv_obj_get_child(row, 0) : nullptr;
    if (!dot || dot == label || lv_obj_is_hidden(row) || lv_obj_is_hidden(dot))
        return {};
    return lv_color_to_u32(lv_obj_get_style_bg_color(dot, LV_PART_MAIN)) & 0xFFFFFF;
}

// Its only material and type is PLA Basic
void openColorList(Screens *s, FakeOriginals *web)
{
    web->put(osd::DataKind::Bambu, &s->card.files);
    QVERIFY(s->until([&] { return s->device->session.view().tag == Tag::None; }));
    QVERIFY(s->tap(OSC_TR("OsdUi", "Write Bambu Lab")));
    s->read();
    QVERIFY(s->tap(plain("PLA")));
    QCOMPARE(s->ui->page(), Page::CloneColors);
}

} // namespace

// Names at once, then one dot after another
void TestDeviceUi::bambuCloneDots()
{
    Screens s;
    FakeOriginals web;
    web.git[osd::DataKind::Bambu].files.clear();
    const auto add = [&web](const char *color, const char *uid, const char *hex) {
        web.addDump("PLA/PLA Basic/" + QByteArray(color), packed(uid, "PLA Basic", hex));
    };
    add("Black", "0A000001", "000000FF");
    add("Clear", "0B000001", "FEC60000");
    add("Half", "0C000001", "FEC60080");
    add("Two", "0D000001", "00FF00FF"); // the first one counts
    add("Two", "0D000002", "FF0000FF");
    openColorList(&s, &web);
    const auto dots = [] {
        std::vector<std::uint32_t> all;
        for (const char *name : {"Black", "Clear", "Half", "Two"})
            all.push_back(dotOf(name).value_or(1));
        return all;
    };
    const std::vector<std::uint32_t> known = {0x000000, Ring, 0xFEC600, 0x00FF00};
    QCOMPARE(dots(), (std::vector<std::uint32_t>{Ring, Ring, Ring, Ring}));
    s.show();
    QCOMPARE(dots(), (std::vector<std::uint32_t>{0x000000, Ring, Ring, Ring}));
    for (int i = 0; i < 3; ++i)
        s.show();
    QCOMPARE(dots(), known);
    int parts = s.card.parts;
    for (int i = 0; i < 5; ++i)
        s.show();
    QCOMPARE(s.card.parts, parts);
    // Back from a color: nothing is read again
    QVERIFY(s.tap(plain("Half")));
    QCOMPARE(s.ui->page(), Page::CloneSource);
    parts = s.card.parts;
    s.tap(28, 56);
    QCOMPARE(dots(), known);
    for (int i = 0; i < 5; ++i)
        s.show();
    QCOMPARE(s.card.parts, parts);
    // Opened anew, tapped before the dot is there
    s.tap(28, 56);
    QVERIFY(s.tap(plain("PLA")));
    QCOMPARE(dots(), (std::vector<std::uint32_t>{Ring, Ring, Ring, Ring}));
    QVERIFY(s.tap(plain("Two")));
    QCOMPARE(s.ui->page(), Page::CloneSource);
    QVERIFY(s.shows("Two"));
    s.tap(28, 56);
    for (int i = 0; i < 4; ++i)
        s.show();
    QCOMPARE(dots(), known);
}

// Reads only the dumps of visible rows
void TestDeviceUi::bambuCloneDotsScrolled()
{
    constexpr int Count = 32;
    FakeOriginals web;
    web.git[osd::DataKind::Bambu].files.clear();
    std::vector<std::pair<std::string, std::uint32_t>> colors;
    for (int i = 0; i < Count; ++i) {
        const QByteArray number = QByteArray::number(16 + i, 16).toUpper();
        colors.push_back({"Color " + number.toStdString(), std::uint32_t(0x00FF00 + 16 + i)});
        const QByteArray hex = "00FF" + number + "FF";
        web.addDump("PLA/PLA Basic/Color " + number, packed("0A0000" + number, "PLA Basic", hex.constData()));
    }
    const auto scroll = [](Screens *s, int from, int to) {
        for (int n = 0; n < 12; ++n) {
            s->drag(from, to);
            lvgl(1000);
            for (int i = 0; i < 12; ++i)
                s->show();
        }
    };
    // Rows on the screen, all colored or empty
    const auto showAll = [&colors](bool colored) {
        int rows = 0;
        for (const auto &[name, color] : colors) {
            const std::optional<std::uint32_t> dot = dotOf(name.c_str());
            if (dot && *dot != (colored ? color : Ring))
                return false;
            rows += dot.has_value();
        }
        return rows >= 7;
    };
    for (const bool pulled : {false, true}) {
        Screens s;
        openColorList(&s, &web);
        for (int i = 0; i < 12; ++i)
            s.show();
        QVERIFY(showAll(true));
        const int before = s.card.parts;
        // Without the card the others stay empty
        if (pulled)
            s.card.state = osd::Storage::State::NoCard;
        scroll(&s, 420, 120);
        QCOMPARE(s.ui->page(), Page::CloneColors);
        QVERIFY(dotOf(colors.back().first.c_str()).has_value());
        QVERIFY(showAll(!pulled));
        QCOMPARE(s.card.parts > before, !pulled);
        // Nothing twice
        s.card.state = osd::Storage::State::Ready;
        const int parts = s.card.parts;
        scroll(&s, 120, 420);
        QVERIFY(dotOf(colors.front().first.c_str()).has_value());
        QVERIFY(showAll(true));
        scroll(&s, 420, 120);
        QVERIFY(showAll(!pulled));
        QCOMPARE(s.card.parts, parts);
    }
}

// Only the next page says what is wrong
void TestDeviceUi::bambuCloneDotsMissing()
{
    Screens s;
    smallCollection(&s.card);
    osc::Bytes &data = s.card.files[BambuData];
    data.replace(data.find("\x0B\0\0\x01"s), 4, 4, 'x');
    s.databases.look();
    QVERIFY(!s.databases.entry(osd::DataKind::Bambu).date.empty());
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::None; }));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Write Bambu Lab")));
    s.read();
    QVERIFY(s.tap(plain("PLA")));
    QVERIFY(s.tap(plain("PLA Basic")));
    for (int i = 0; i < 4; ++i)
        s.show();
    QCOMPARE(s.ui->page(), Page::CloneColors);
    QCOMPARE(dotOf("Blue"), std::optional<std::uint32_t>(Ring));
    QVERIFY(!s.contains("damaged"));
    s.databases.look();
    QVERIFY(!s.databases.entry(osd::DataKind::Bambu).date.empty());
    QVERIFY(s.tap(plain("Blue")));
    QVERIFY(s.contains("The Bambu Lab data on the microSD card is damaged."));
    QVERIFY(s.databases.entry(osd::DataKind::Bambu).date.empty());
}

void TestDeviceUi::bambuCloneAfterRead()
{
    Screens s;
    FakeClassic original = bambuTag(), blank(64);
    blank.gen4 = true;
    blank.uid = u"01020304"_s;
    const QByteArray before = original.memory;
    const auto state = [&] { return s.device->session.view().state; };
    s.device->place(&original);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    s.tap(160, 144);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Save scan")));
    QVERIFY(s.until([&] { return state() == State::Done; }));
    check(u"clone-after-read"_s);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Clone this tag")));
    QCOMPARE(state(), State::Wait);
    QVERIFY(s.shows("Place another tag"));
    s.device->run(4000);
    s.show();
    QCOMPARE(state(), State::Wait);
    s.device->place(&blank);
    QVERIFY(s.until([&] { return state() == State::Done; }));
    QCOMPARE(blank.uid, u"3A1C6DAE"_s);
    QCOMPARE(original.memory, before);
    s.tap(160, 440);
    QVERIFY(s.shows("3A1C6DAE") && s.shows(LV_SYMBOL_UPLOAD "  Write tag"));
    s.tap(28, 56);
    QCOMPARE(s.ui->page(), Page::Start);
    // Not where clones are turned off
    s.ui->open(Page::Modes);
    s.show();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Write Bambu Lab")));
    s.ui->open(Page::Start);
    s.show();
    s.device->place(&original);
    s.device->run(2000);
    s.show();
    QVERIFY(!s.contains("Write Bambu Lab"));
    s.tap(160, 144);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Save scan")));
    QVERIFY(s.until([&] { return state() == State::Done; }));
    QVERIFY(!s.shows("Clone this tag"));
}

void storePasswords(Screens *s, bool backedUp = true);

void TestDeviceUi::openPrintTagScreens_data()
{
    screens_data();
}

void TestDeviceUi::openPrintTagScreens()
{
    QFETCH(Language, language);
    const QString suffix = u"-"_s + QString::fromUtf8(QTest::currentDataTag());
    const auto shot = [&](const char *name) { check(u"opt-"_s + QString::fromUtf8(name) + suffix); };
    Screens s(language, Pn5180);
    const std::shared_ptr<fake::TagV> tag = fake::slix2Genuine();
    FakeReaderV reader({tag});
    s.device->place(&reader);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    shot("start-empty");
    s.tap(83, 400);
    shot("form-empty");
    pickJadeWhite(&s);
    shot("form");
    s.drag(400, 190);
    lvgl(1000);
    shot("form-end");
    for (int i = 0; i < 2; ++i) {
        s.drag(190, 400);
        lvgl(1000);
    }
    QVERIFY(s.tap(OSC_TR("OsdUi", "Filament type")));
    shot("types");
    QVERIFY(s.tap(OSC_TR("OpenSpoolTab", "not set")));
    s.drag(400, 190);
    lvgl(1000);
    shot("form-no-type");
    for (int i = 0; i < 2; ++i) {
        s.drag(190, 400);
        lvgl(1000);
    }
    QVERIFY(s.tap(OSC_TR("OsdUi", "Filament type")));
    QVERIFY(s.tap(plain("PLA")));
    s.ui->open(Page::Start);
    s.show();
    shot("start-fits");
    if (language == Language::English)
        QVERIFY(s.shows("fits") && s.shows("does not fit")); // OpenSpool does not
    // Process
    s.tap(83, 400);
    s.tap(160, 440);
    QVERIFY(s.until([&] { return s.device->session.view().state == State::Write; }));
    shot("write-running");
    QVERIFY(s.until([&] { return s.device->session.view().state == State::Done; }));
    shot("write-done");
    QVERIFY(s.tap(plain("OK")));
    s.ui->open(Page::Start);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    shot("start-card");
    s.ui->open(Page::Tag);
    s.show();
    shot("tag");
    for (const int conditions : {0x02, 0x00}) {
        tag->conditions = uint8_t(conditions);
        tag->pointer = 69;
        s.device->noTag();
        QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::None; }));
        s.device->place(&reader);
        QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
        s.ui->open(Page::Tag);
        s.show();
        if (language == Language::English)
            QCOMPARE(s.shows("Write protection"), conditions != 0);
        if (conditions)
            shot("tag-protected");
    }
    s.ui->open(Page::Start);
    s.show();
    s.tap(83, 400);
    s.tap(160, 440);
    QVERIFY(s.until([&] { return s.device->session.view().state == State::Ask; }));
    shot("write-replace");
    s.tap(80, 440);
    s.ui->open(Page::Protection);
    s.show();
    QVERIFY(s.tap(OSC_TR("NtagProtectionBox", "Lock permanently (can never be changed again)")));
    s.tap(160, 440);
    QVERIFY(s.until([&] { return s.device->session.view().state == State::Ask; }));
    QVERIFY(s.tap(OSC_TR("OsdMode", "Replace")));
    QVERIFY(s.until([&] { return s.device->session.view().question.id == "lock-permanent"; }));
    shot("write-lock");
    s.tap(80, 440);
    FakeNtag ntag(u"NTAG215"_s);
    s.device->place(&ntag);
    s.ui->open(Page::Form);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    s.drag(400, 190);
    lvgl(1000);
    shot("form-not-fitting");
    if (language == Language::English)
        QVERIFY(s.contains("needs an NFC-V tag"));

    // Records in front of the data
    const std::shared_ptr<fake::TagV> other = fake::slix2Genuine();
    initializeBehind(other.get(), "U", std::string(1, '\4') + "example.com/spools/4711");
    FakeReaderV otherReader({other});
    s.device->place(&otherReader);
    QVERIFY(s.until([&] { return s.device->session.view().card.content == osc::taganalysis::Content::OpenPrintTag; }));
    s.tap(160, 440);
    QVERIFY(s.until([&] { return s.device->session.view().state == State::Ask; }));
    QCOMPARE(s.device->session.view().question.id, "openprinttag-replace");
    shot("write-replace-others");
    QVERIFY(s.tap(OSC_TR("OsdMode", "Replace")));
    QVERIFY(s.until([&] { return s.device->session.view().question.id == "lock-permanent"; }));
    // A quick second tap answers no next question
    s.device->now -= 300;
    QVERIFY(s.tap(OSC_TR("OsdUi", "Cancel")));
    QCOMPARE(s.device->session.view().question.id, "lock-permanent");
    QVERIFY(s.device->session.view().state == State::Ask);
    shot("write-lock-others");
    QVERIFY(s.tap(OSC_TR("OsdUi", "Cancel")));
    QVERIFY(s.device->session.view().state != State::Ask);

    // With a saved password
    storePasswords(&s, false);
    s.ui->open(Page::Protection);
    s.show();
    QVERIFY(s.tap(OSC_TR("NtagProtectionBox", "Password (reversible)")));
    QVERIFY(s.tap(plain("Regal")));
    s.tap(160, 440);
    QVERIFY(s.until([&] { return s.device->session.view().state == State::Ask; }));
    QVERIFY(s.tap(OSC_TR("OsdMode", "Replace")));
    QVERIFY(s.until([&] { return s.device->session.view().state == State::Done; }));
    QVERIFY(other->passwords[0x02] == fake::Bytes({0x11, 0x22, 0x33, 0x44}));
    shot("write-done-password");
    QVERIFY(s.tap(plain("OK")));
    s.ui->open(Page::Protection);
    s.show();
    QVERIFY(s.tap(OSC_TR("NtagProtectionBox", "None")));
    s.tap(160, 440);
    QVERIFY(s.until([&] { return s.device->session.view().state == State::Ask; }));
    shot("write-replace-remove");
    s.tap(80, 440);
}

// Only with a reader for ISO 15693
void TestDeviceUi::openPrintTagTile()
{
    Screens without;
    QVERIFY(without.until([&] { return without.device->session.view().tag == Tag::None; }));
    QVERIFY(!without.shows("Write OpenPrintTag"));
    Screens s(Language::English, Pn5180);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::None; }));
    QVERIFY(s.shows("Write OpenPrintTag"));
    s.device->pc = true; // stays while the PC reads
    s.device->run(3000);
    s.show();
    QVERIFY(s.shows("Write OpenPrintTag"));
    s.device->pc = false;

    // One selection for both formats
    pickJadeWhite(&s);
    QVERIFY(s.shows("OpenSpool"));
    s.tap(28, 56);
    s.tap(83, 400);
    QVERIFY(s.shows("OpenPrintTag"));
    QVERIFY(s.shows("PLA · Jade White"));
    // Only what can be changed here
    for (const char *fixed : {"Bed temp.", "Density", "Empty spool"})
        QVERIFY(!s.shows(fixed));
    s.tap(28, 56);
    s.tap(83, 270);

    // The other form starts at the top
    s.drag(400, 190);
    lvgl(1000);
    s.tap(28, 56);
    s.tap(83, 400);
    QVERIFY(s.shows("Filament type"));
    // A listed product keeps its material
    QVERIFY(s.tap(OSC_TR("OsdUi", "Filament type")));
    QVERIFY(s.tap(plain("PETG")));
    QCOMPARE(s.ui->filament().materialType, "PETG");
    QCOMPARE(s.ui->filament().data.type, "PLA");
    QCOMPARE(s.ui->filament().product(), "PLA");

    // Room for the data, not a UUID
    const osc::opt::Request noUuid =
        osd::openPrintTagRequest(s.ui->filament(), osc::TagProtection::None);
    int blocks = 20;
    for (bool present = false; blocks < 60; ++blocks) {
        const std::shared_ptr<fake::TagV> small = fake::slix2();
        small->blocks.resize(size_t(blocks));
        initializeBehind(small.get(), "T", "x");
        FakeReaderV reader({small});
        s.device->noTag();
        QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::None; }));
        s.device->place(&reader);
        QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
        if (!s.device->session.openPrintTagReasons(noUuid, &present).empty())
            continue;
        s.ui->open(Page::Start);
        s.show();
        QVERIFY(!s.shows("fits"));
        QVERIFY(s.shows("does not fit"));
        break;
    }
    QVERIFY(blocks < 60);
    s.device->noTag();
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::None; }));
    s.tap(83, 400);

    // Own product: typical temperatures count once taken over
    s.tap(160, 130);
    s.tap(160, 116);
    QVERIFY(s.type(u"zzz"_s));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Other brand ...")));
    QVERIFY(s.key(u"OK"_s));
    QVERIFY(s.tap(plain("PETG")));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Other color (hex code)")));
    QVERIFY(s.type(u"64B5F6"_s));
    QVERIFY(s.key(u"OK"_s));
    QCOMPARE(s.ui->page(), Page::Form);
    QCOMPARE(s.ui->filament().materialType, "PETG");
    QVERIFY(s.ui->filament().data.minTemp > 0);
    QVERIFY(s.ui->filament().typicalTemps);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Nozzle temp.")));
    s.tap(28, 56); // back takes nothing over
    QVERIFY(s.ui->filament().typicalTemps);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Nozzle temp.")));
    QVERIFY(s.tap(plain("OK")));
    QVERIFY(!s.ui->filament().typicalTemps);
}

void TestDeviceUi::writeByTouch()
{
    Screens s;
    FakeNtag a(u"NTAG215"_s);
    FakeNtag b(u"NTAG215"_s);
    b.uid = u"04AABBCCDDEE80"_s;
    s.device->place(&a);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    QVERIFY(!s.shows("fits"));
    pickJadeWhite(&s);
    const osc::openspool::Data &d = s.ui->filament().data;
    QCOMPARE(d.brand, "Bambu Lab");
    QCOMPARE(d.material, "PLA");
    QCOMPARE(d.type, "PLA");
    QCOMPARE(d.colorHex, "FFFFFF");
    QCOMPARE(s.makers, std::vector<std::string>{"Bambu Lab"});
    s.tap(28, 56);
    QVERIFY(s.shows("fits"));
    s.tap(83, 270);
    QVERIFY(s.tap(plain(LV_SYMBOL_UPLOAD "  Write tag")));
    QVERIFY(s.until([&] { return s.device->session.view().state == State::Done; }));
    QVERIFY(!s.contains("written"));
    const int once = a.writes;
    QVERIFY(s.tap(OSC_TR("OsdUi", "Next tag")));
    s.device->run(2000);
    s.show();
    QVERIFY(s.shows("Place another tag"));
    s.device->place(&b);
    QVERIFY(s.until([&] { return s.device->session.view().state == State::Done; }));
    QCOMPARE(a.writes, once);
    QVERIFY(b.writes > 0);
    // Back to the form with its data
    QVERIFY(s.tap(plain("OK")));
    QVERIFY(s.shows("PLA · Jade White"));
    // Not at all without data
    Screens empty;
    empty.ui->open(Page::Form);
    empty.show();
    empty.tap(160, 440);
    QCOMPARE(empty.device->session.view().state, State::None);
}

void TestDeviceUi::longList()
{
    Screens s;
    s.ui->open(Page::Form);
    s.show();
    s.tap(160, 130);
    // Few objects, whatever the length
    QVERIFY2(s.labels().size() < 50, qPrintable(QString::number(s.labels().size())));
    QVERIFY(s.shows("3D Printing Canada"));
    // Dragging is no tap
    s.drag(460, 200);
    lvgl(2000);
    s.show();
    QVERIFY(s.shows("Brand"));
    // To the end and back
    for (int i = 0; i < 40; ++i)
        s.drag(470, 180, 40);
    lvgl(3000);
    s.show();
    QVERIFY(s.shows("Other brand ..."));
    QVERIFY2(misplaced().isEmpty(), qPrintable(misplaced()));
    for (int i = 0; i < 60; ++i)
        s.drag(180, 470, 40);
    lvgl(3000);
    s.show();
    QVERIFY(s.shows("3D Printing Canada"));
    // Stopping the moving list picks nothing
    s.drag(470, 180, 40);
    s.tap(160, 300);
    QVERIFY(s.shows("Brand"));
    lvgl(2000);
    // The row under the finger
    QString wanted;
    for (lv_obj_t *l : s.labels()) {
        lv_area_t a;
        lv_obj_get_coords(l, &a);
        if (a.y1 > 250 && a.y2 < 330 && !lv_obj_is_hidden(lv_obj_get_parent(l)) && !s.text(l).isEmpty()
            && s.text(l) != QString::fromUtf8(LV_SYMBOL_OK)) {
            wanted = s.text(l);
            s.tap(160, (a.y1 + a.y2) / 2);
            break;
        }
    }
    QVERIFY(!wanted.isEmpty());
    QVERIFY(!s.shows("Brand"));
    QVERIFY2(s.contains(qPrintable(wanted)), qPrintable(wanted));
}

void TestDeviceUi::searchByKeys()
{
    Screens s;
    s.ui->open(Page::Form);
    s.show();
    s.tap(160, 130);
    s.tap(160, 116);
    QVERIFY(s.type(u"zzz"_s));
    QVERIFY(!s.shows("Bambu Lab"));
    QVERIFY(s.shows("Other brand ..."));
    // Erase one by one, then held
    QVERIFY(s.key(QString::fromUtf8(LV_SYMBOL_BACKSPACE)));
    QVERIFY(s.shows("zz"));
    g_finger = {296, 388};
    g_down = true;
    lvgl(2000);
    g_down = false;
    lvgl();
    s.show();
    QVERIFY(s.shows("Search"));
    // Capitals for one letter, found all the same
    QVERIFY(s.key(QString::fromUtf8(LV_SYMBOL_UP)));
    QVERIFY(s.key(u"B"_s));
    QVERIFY(s.type(u"ambu"_s));
    QVERIFY(s.shows("Bambu"));
    QVERIFY(s.shows("Bambu Lab"));
    // OK keeps the text and closes the keys
    QVERIFY(s.key(u"OK"_s));
    QVERIFY(s.shows("Brand"));
    QVERIFY(s.shows("Bambu"));
    // The typed text becomes the own name
    QVERIFY(s.tap(OSC_TR("OsdUi", "Other brand ...")));
    QVERIFY(s.key(u"q"_s));
    QVERIFY(s.shows("Bambuq"));
}

void TestDeviceUi::ownFilament()
{
    Screens s(Language::German);
    s.ui->open(Page::Form);
    s.show();
    s.tap(160, 130);
    s.ui->open(Page::OwnMaker);
    s.show();
    // OK without a name does nothing
    QVERIFY(s.key(u"OK"_s));
    QVERIFY(s.shows("Marke"));
    QVERIFY(s.key(u"Ü"_s));
    QVERIFY(s.type(u"x"_s));
    QVERIFY(s.key(u" "_s));
    QVERIFY(s.key(u"OK"_s));
    QVERIFY(s.shows("Üx"));
    QVERIFY(s.tap(plain("ABS")));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Other color (hex code)")));
    QVERIFY(s.type(u"12AB3"_s));
    QVERIFY(s.key(u"OK"_s));
    QVERIFY(s.shows("#12AB3")); // too short
    QVERIFY(s.type(u"4F"_s));    // the seventh is ignored
    QVERIFY(s.key(u"OK"_s));
    const osd::Filament &f = s.ui->filament();
    QVERIFY(!f.listed);
    QCOMPARE(f.data.brand, "Üx");
    QCOMPARE(f.data.type, "ABS");
    QCOMPARE(f.data.colorHex, "12AB34");
    QCOMPARE(s.makers, std::vector<std::string>{"Üx"});
    // A known name leads to its list
    s.tap(160, 130);
    s.tap(160, 116);
    QVERIFY(s.type(u"sunlux"_s));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Other brand ...")));
    QCOMPARE(s.ui->page(), Page::OwnMaker);
    QVERIFY(s.key(QString::fromUtf8(LV_SYMBOL_BACKSPACE)));
    QVERIFY(s.key(u"OK"_s));
    QCOMPARE(s.ui->page(), Page::Materials);
    QVERIFY(s.shows("Sunlu"));
    s.ui->open(Page::Form);
    s.show();
    s.tap(160, 130);
    QVERIFY(s.shows("Üx")); // last used
}

namespace {

// Through the lists to own values
void pickOwnRed(Screens *s)
{
    s->ui->open(Page::Form);
    s->show();
    s->tap(160, 130);
    s->ui->open(Page::OwnMaker);
    s->show();
    QVERIFY(s->type(u"Me"_s));
    QVERIFY(s->key(u"OK"_s));
    QVERIFY(s->tap(plain("ABS")));
    QCOMPARE(s->ui->page(), Page::Palette);
    QVERIFY(s->tap(OSC_TR("OsdUi", "Red")));
    QCOMPARE(s->ui->page(), Page::Form);
}

} // namespace

void TestDeviceUi::palette()
{
    Screens s;
    pickOwnRed(&s);
    const osd::Filament &f = s.ui->filament();
    QVERIFY(!f.listed);
    QCOMPARE(f.data.brand, "Me");
    QCOMPARE(f.data.colorHex, "D32F2F");
    // The current color of the form is marked
    const auto openPalette = [&s] {
        s.drag(380, 200);
        lvgl(1000);
        return s.tap(OSC_TR("OsdUi", "Color code")) && s.ui->page() == Page::Palette;
    };
    QVERIFY(openPalette());
    lv_obj_t *blue = s.find(u"Blue"_s), *red = s.find(u"Red"_s);
    QVERIFY(blue && red);
    const auto shade = [](lv_obj_t *l) { return lv_color_to_u32(lv_obj_get_style_text_color(l, LV_PART_MAIN)) & 0xFFFFFFu; };
    QVERIFY(shade(red) == osd::ui::color::Text);
    QVERIFY(shade(blue) == osd::ui::color::Muted);
    s.tap(50, 324); // the dot, not its name
    QCOMPARE(s.ui->page(), Page::Form);
    QCOMPARE(f.data.colorHex, "1976D2");
    QCOMPARE(f.data.brand, "Me");
    // Back changes nothing; the code starts with it
    QVERIFY(openPalette());
    s.tap(28, 56);
    QCOMPARE(s.ui->page(), Page::Form);
    QCOMPARE(f.data.colorHex, "1976D2");
    QVERIFY(openPalette());
    QVERIFY(s.tap(OSC_TR("OsdUi", "Other color (hex code)")));
    QVERIFY(s.shows("#1976D2"));
    s.tap(28, 56);
    QCOMPARE(s.ui->page(), Page::Palette);
}

// OpenPrintTag has 31 bytes for the brand
void TestDeviceUi::nameLimits()
{
    using Format = osd::ui::Ui::Format;
    Screens s(Language::English, Pn5180);
    pickOwnRed(&s);
    for (const auto &[format, limit] : {std::pair(Format::OpenPrintTag, size_t(31)), std::pair(Format::OpenSpool, size_t(40))}) {
        s.ui->openForm(format);
        s.show();
        QVERIFY(s.tap(OSC_TR("OsdUi", "Brand")));
        QCOMPARE(s.ui->page(), Page::OwnMaker);
        for (int i = 0; i < 40; ++i)
            QVERIFY(s.key(QString::fromUtf8(LV_SYMBOL_BACKSPACE)));
        for (int i = 0; i < 45; ++i)
            QVERIFY(s.key(u"x"_s) || s.key(u"X"_s));
        QVERIFY(s.key(u"OK"_s));
        QCOMPARE(s.ui->filament().data.brand.size(), limit);
    }
    // The message names the line of the form
    s.ui->openForm(Format::OpenPrintTag);
    s.show();
    QVERIFY(s.shows("Brand"));
    QVERIFY(s.contains("Brand is too long"));
    // Bytes count, and no letter is cut
    Screens g(Language::German, Pn5180);
    pickOwnRed(&g);
    const auto fill = [&g](const osc::Text &row) {
        lv_obj_t *label = g.find(QString::fromStdString(osd::texts::render(row)));
        QVERIFY(label);
        lv_obj_scroll_to_view_recursive(label, LV_ANIM_OFF);
        lvgl(1000);
        QVERIFY(g.tap(row));
        for (int i = 0; i < 40; ++i)
            QVERIFY(g.key(QString::fromUtf8(LV_SYMBOL_BACKSPACE)));
        for (int i = 0; i < 45; ++i)
            QVERIFY(g.key(u"ü"_s) || g.key(u"Ü"_s));
        QVERIFY(g.key(u"OK"_s));
        QCOMPARE(g.ui->page(), Page::Form);
    };
    for (const bool openPrintTag : {true, false}) {
        g.ui->openForm(openPrintTag ? Format::OpenPrintTag : Format::OpenSpool);
        g.show();
        fill(OSC_TR("OsdUi", "Brand"));
        QCOMPARE(g.ui->filament().data.brand.size(), size_t(openPrintTag ? 30 : 80));
        fill(OSC_TR("OsdUi", "Color name")); // 63 bytes
        QCOMPARE(g.ui->filament().data.colorName.size(), size_t(openPrintTag ? 62 : 80));
    }
}

// The start screen tells its state once
void TestDeviceUi::statusOnce()
{
    Screens s;
    const auto count = [&s](const char *text) {
        int n = 0;
        for (lv_obj_t *label : s.labels())
            n += s.text(label) == QString::fromUtf8(text);
        return n;
    };
    QCOMPARE(count("Looking for the reader"), 1);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::None; }));
    QCOMPARE(count("Reader ready"), 0);
    s.device->pc = true;
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::PcBusy; }));
    QCOMPARE(count("The PC is using the reader"), 1);
    // Other pages have only the bar
    s.ui->open(Page::Settings);
    s.show();
    QCOMPARE(count("The PC is using the reader"), 1);
}

void TestDeviceUi::values()
{
    Screens s;
    pickJadeWhite(&s);
    const osc::openspool::Data &d = s.ui->filament().data;
    const int from = d.minTemp;
    QVERIFY(s.tap(OSC_TR("OsdUi", "Nozzle temp.")));
    s.device->now -= 300; // second tap for the page before
    s.tap(40, 164);
    QCOMPARE(d.minTemp, from);
    s.tap(40, 164); // minus, "from"
    QCOMPARE(d.minTemp, from - 5);
    // Back discards
    s.tap(28, 56);
    QCOMPARE(s.ui->page(), Page::Form);
    QCOMPARE(d.minTemp, from);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Nozzle temp.")));
    s.tap(40, 164);
    s.tap(280, 284); // plus, "to"
    QCOMPARE(d.maxTemp, from + 5);
    // Held: to the end, both stay in order
    g_finger = {40, 284};
    g_down = true;
    lvgl(20000);
    g_down = false;
    lvgl();
    QCOMPARE(d.maxTemp, 5);
    QCOMPARE(d.minTemp, 5);
    g_finger = {280, 164};
    g_down = true;
    lvgl(20000);
    g_down = false;
    lvgl();
    QCOMPARE(d.minTemp, 500);
    QCOMPARE(d.maxTemp, 500);
    QVERIFY(s.tap(plain("OK")));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Weight")));
    QVERIFY(s.tap(OSC_TR("OpenSpoolTab", "not set")));
    QCOMPARE(d.weight, "");
    QVERIFY(s.tap(OSC_TR("OsdUi", "Weight")));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Other weight ...")));
    QVERIFY(s.type(u"00"_s));
    QVERIFY(s.key(u"OK"_s)); // zero is no weight
    QCOMPARE(d.weight, "");
    QVERIFY(s.type(u"7501"_s)); // five digits at most
    QVERIFY(s.key(u"OK"_s));
    QCOMPARE(d.weight, "750");
    QVERIFY(s.tap(OSC_TR("OsdUi", "Diameter")));
    QVERIFY(s.tap(plain("2.85 mm")));
    QCOMPARE(d.diameter, "2.85");
    // The checked type changes nothing
    QVERIFY(s.tap(OSC_TR("OsdUi", "Filament type")));
    QCOMPARE(s.ui->page(), Page::Types);
    QVERIFY(s.tap(plain("PLA")));
    QCOMPARE(s.ui->page(), Page::Form);
    QCOMPARE(d.minTemp, 500);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Filament type")));
    QVERIFY(s.tap(plain("PETG")));
    QCOMPARE(s.ui->page(), Page::Form);
    QCOMPARE(d.type, "PETG");
    QCOMPARE(d.minTemp, from); // of the color
    QVERIFY(s.contains("does not fit the material PLA"));
}

// Laying down a tag must not disturb typing
void TestDeviceUi::inputStays()
{
    Screens s;
    s.ui->open(Page::Form);
    s.show();
    s.tap(160, 130);
    s.tap(160, 116);
    QVERIFY(s.type(u"ba"_s));
    lv_obj_t *keys = lv_obj_get_child(lv_screen_active(), -1);
    FakeNtag tag(u"NTAG215"_s);
    s.device->place(&tag);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    QCOMPARE(lv_obj_get_child(lv_screen_active(), -1), keys);
    QVERIFY(s.type(u"mbu"_s));
    QVERIFY(s.shows("bambu"));
    s.device->pc = true;
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::PcBusy; }));
    QVERIFY(s.contains("The PC is using the reader"));
    QCOMPARE(lv_obj_get_child(lv_screen_active(), -1), keys);
}

void TestDeviceUi::lockByTouch()
{
    Screens s;
    FakeNtag tag(u"NTAG215"_s);
    s.device->place(&tag);
    pickJadeWhite(&s);
    QVERIFY(s.tap(OSC_TR("NtagProtectionBox", "Write protection")));
    QVERIFY(s.tap(OSC_TR("NtagProtectionBox", "Lock permanently (can never be changed again)")));
    QVERIFY(s.shows("permanent"));
    s.tap(160, 440);
    QVERIFY(s.until([&] { return s.device->session.view().state == State::Ask; }));
    // Not by a tap before the question
    s.device->now -= 300;
    s.tap(160, 300);
    // Not without the check mark
    s.tap(160, 368);
    QCOMPARE(s.device->session.view().state, State::Ask);
    QCOMPARE(tag.writes, 0);
    s.tap(160, 300);
    s.tap(160, 368);
    QVERIFY(s.until([&] { return s.device->session.view().state == State::Done; }));
    QVERIFY(s.contains("Tag locked permanently."));
    QVERIFY(tag.access & 0x40);
    // Leaving the page forgets the lock
    QVERIFY(s.tap(plain("OK")));
    s.tap(28, 56);
    s.tap(83, 270);
    QVERIFY(!s.shows("permanent"));
}

void TestDeviceUi::colors()
{
    using osd::ui::parseColor;
    QCOMPARE(parseColor("FF00AA", 1), 0xFF00AAu);
    QCOMPARE(parseColor("ff00aa80", 1), 0xFF00AAu);
    for (const char *bad : {"", "FF00A", "FF00AA8", "GG0000", "FF 0AA", "-1FFFF", "#FF00AA"})
        QCOMPARE(parseColor(bad, 1), 1u);
}

// ---- Wi-Fi

namespace {

const std::vector<osd::Network> Networks = {{"Heimnetz", "WPA2", -48},   {"Werkstatt", "WPA2/WPA3", -63},
                                            {"Café am Markt", "", -71},  {"Gäste 2.4", "WPA3", -80},
                                            {"Drucker", "WPA2", -90}};

const osc::Text WifiTitle = OSC_TR("OsdUi", "Wi-Fi");

// Settings, "Wi-Fi", search done
void openList(Screens *s, const std::vector<osd::Network> &networks = Networks)
{
    s->radio.networks = networks;
    s->ui->open(Page::Settings);
    s->show();
    QVERIFY(s->tap(WifiTitle));
    s->radio.done();
    s->air();
}

bool tapText(Screens *s, const char *text)
{
    return s->tap(osc::Text("", text));
}

// Last row of the settings
bool tapFirmware(Screens *s)
{
    s->drag(400, 190);
    lvgl(1000);
    return tapText(s, "Firmware");
}

// Rows of the spool list: "#7 · ..."
int spoolRows()
{
    const QList<lv_obj_t *> labels = Screens::labels();
    return int(std::count_if(labels.begin(), labels.end(), [](lv_obj_t *label) {
        return Screens::text(label).startsWith(u'#');
    }));
}

// Rows in sight, from the top
QStringList spoolNames()
{
    QMap<int, QString> rows;
    for (lv_obj_t *label : Screens::labels()) {
        lv_area_t a;
        lv_obj_get_coords(label, &a);
        if (a.y1 >= 196 && lv_obj_is_visible(label) && Screens::text(label).startsWith(u'#'))
            rows[a.y1] = Screens::text(label);
    }
    return rows.values();
}

// Only their numbers
QStringList spoolNumbers()
{
    QStringList numbers;
    for (const QString &name : spoolNames())
        numbers << name.section(u' ', 0, 0);
    return numbers;
}

// Long texts end with "..."
bool tapStart(Screens *s, const char *start)
{
    for (lv_obj_t *label : Screens::labels()) {
        if (Screens::text(label).startsWith(QString::fromUtf8(start)))
            return tapText(s, lv_label_get_text(label));
    }
    return false;
}

// Any printable character, from its layout
bool typeExact(Screens *s, const QString &text)
{
    for (const QChar c : text) {
        const bool capital = c >= u'A' && c <= u'Z';
        const QString wanted = capital ? c.toLower() : c;
        bool done = false;
        for (int i = 0; i < 4 && !done; ++i) {
            if (capital && s->key(QString::fromUtf8(LV_SYMBOL_UP)))
                done = s->key(c);
            else if (!capital)
                done = s->key(wanted);
            if (done)
                break;
            // 123 -> #+= -> ABC
            if (!s->key(u"#+="_s) && !s->key(u"ABC"_s) && !s->key(u"123"_s))
                return false;
        }
        if (!done)
            return false;
    }
    return true;
}

} // namespace

void TestDeviceUi::wifiScreens_data()
{
    screens_data();
}

void TestDeviceUi::wifiScreens()
{
    QFETCH(Language, language);
    const QString suffix = u"-"_s + QString::fromUtf8(QTest::currentDataTag());
    const auto shot = [&](const char *name) { check(u"wifi-"_s + QString::fromUtf8(name) + suffix); };
    const osc::Text again = OSC_TR("OsdUi", "Try again");
    {
        Screens s(language);
        s.ui->open(Page::Settings);
        s.show();
        shot("settings-off");
        QVERIFY(s.tap(WifiTitle));
        shot("searching");
        s.radio.done(false);
        s.air();
        shot("search-failed");
        openList(&s);
        shot("list");
        QVERIFY(s.tap(OSC_TR("OsdUi", "Hidden network ...")));
        shot("name");
        QVERIFY(s.type(u"kel"_s));
        shot("name-typed");
        QVERIFY(s.key(u"OK"_s));
        shot("password-hidden-network");
        s.tap(28, 56);
        QVERIFY(tapText(&s, "Heimnetz"));
        shot("password");
        QVERIFY(typeExact(&s, u"Blau-Wal 7"_s));
        shot("password-typed");
        s.tap(284, 116);
        shot("password-visible");
        QVERIFY(s.key(u"#+="_s));
        shot("password-symbols");
        QVERIFY(s.key(u"OK"_s) || (s.key(u"ABC"_s) && s.key(u"OK"_s)));
        shot("joining");
        s.radio.address();
        s.air();
        shot("question");
        QVERIFY(s.tap(OSC_TR("OsdUi", "No")));
        shot("connected-not-saved");
        QVERIFY(s.tap(OSC_TR("OsdUi", "Save")));
        QVERIFY(s.tap(OSC_TR("OsdUi", "Yes")));
        shot("connected");
        s.ui->open(Page::Settings);
        s.show();
        shot("settings-connected");
        openList(&s);
        shot("list-connected");
        s.ui->open(Page::Start);
        s.show();
        shot("start-connected");
        s.radio.lost(200);
        s.air();
        shot("start-lost");
    }
    {
        Screens s(language, Rc522, true);
        s.ui->open(Page::WifiNetwork);
        s.show();
        shot("joining-saved");
        s.refuse(201);
        shot("not-found");
        QVERIFY(s.tap(again));
        s.refuse(2);
        shot("refused");
        QVERIFY(s.tap(again));
        s.refuse(202);
        shot("wrong-password");
        s.ui->open(Page::WifiNetwork);
        s.wifi->retry(s.device->now);
        s.refuse(211);
        shot("protection");
    }
    // Every state of the key file
    const QByteArray other = "OmniSpool device key 1\nkey=" + QByteArray(64, '0') + "\nid=";
    const osc::Bytes id = corebridge::hmacSha256(osc::Bytes(32, '\0'), "omnispool-device-key/1").substr(0, 8);
    const std::pair<const char *, std::string> files[] = {
        {"no-card", {}}, {"damaged-key", "x"}, {"other-key", other.toStdString() + osc::toHex(id)}};
    for (const auto &[name, file] : files) {
        Screens s(language, Rc522, true);
        s.card.files[osd::Secrets::KeyPath] = file;
        if (file.empty())
            s.card.state = osd::Storage::State::NoCard;
        s.refuse(201);
        s.wifi->begin(s.device->now); // as after a restart
        s.ui->open(Page::WifiNetwork);
        s.show();
        shot(name);
        QCOMPARE(s.wifi->view().error, osd::WifiView::Error::Secret);
        if (!file.empty())
            continue;
        openList(&s);
        shot("list-no-card");
        QVERIFY(tapText(&s, "Heimnetz"));
        shot("password-no-card");
    }
}

void TestDeviceUi::wifiByTouch()
{
    Screens s;
    s.tap(292, 56); // gear
    QVERIFY(s.shows("not set up"));
    QCOMPARE(s.radio.calls(), "");
    QVERIFY(s.tap(WifiTitle));
    QCOMPARE(s.radio.calls(), "start, search");
    QVERIFY(s.shows("Searching for networks ..."));
    s.radio.networks = Networks;
    s.radio.done();
    s.air();
    QVERIFY(s.shows("Only 2.4 GHz networks"));
    s.tap(292, 56); // again
    QCOMPARE(s.radio.calls(), "start, search");
    s.radio.done();
    s.air();
    QVERIFY(tapText(&s, "Heimnetz"));
    QVERIFY(s.shows("8 to 63 characters"));
    // Too short: "OK" does nothing
    QVERIFY(s.type(u"geheim7"_s.first(6)));
    QVERIFY(s.shows("••••••"));
    QVERIFY(s.key(u"OK"_s));
    QCOMPARE(s.radio.calls(), "");
    QVERIFY(s.type(u"xy"_s));
    s.tap(284, 116); // eye
    QVERIFY(s.shows("geheimxy"));
    s.tap(284, 116);
    QVERIFY(!s.contains("geheim"));
    QVERIFY(s.key(u"OK"_s));
    QCOMPARE(s.radio.calls(), "start, join Heimnetz");
    QCOMPARE(s.radio.lastPassword, "geheimxy");
    QVERIFY(s.shows("Connecting ..."));
    QVERIFY(!s.shows("Forget network"));
    s.radio.address();
    s.air();
    QVERIFY(s.shows("Save this network?"));
    QVERIFY(s.card.files.empty());
    QVERIFY(s.tap(OSC_TR("OsdUi", "Yes")));
    QCOMPARE(s.card.files.size(), size_t(1));
    QCOMPARE(s.vault.records.size(), size_t(1));
    QVERIFY(s.shows("Connected") && s.contains("192.0.2.7\nName in the app: omnispool-1a2b3c"));
    QVERIFY(!s.shows("Save"));
    QVERIFY(s.tap(osc::Text("", "OK")));
    QVERIFY(s.shows("Heimnetz")); // in the settings
    // An open network joins at once
    openList(&s);
    s.radio.calls();
    QVERIFY(tapText(&s, "Café am Markt"));
    s.air();
    QCOMPARE(s.radio.calls(), "leave, start, join Café am Markt");
    QCOMPARE(s.radio.lastPassword, "");
    s.radio.address();
    s.air();
    QVERIFY(s.shows("Connected"));
    QCOMPARE(s.card.files.size(), size_t(1)); // same key, no question
    // Forget: only from the list
    QVERIFY(!s.shows("Forget network"));
    openList(&s);
    QVERIFY(tapText(&s, "Café am Markt"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Forget network")));
    s.air();
    QVERIFY(s.vault.records.empty());
    QCOMPARE(s.wifi->view().state, osd::WifiView::State::Off);
    s.tap(28, 56);
    QVERIFY(s.shows("not set up"));
}

void TestDeviceUi::wifiAllCharacters()
{
    QString all;
    for (char c = 0x20; c < 0x7F; ++c)
        all += QLatin1Char(c);
    QCOMPARE(all.size(), 95);
    for (const Language language : {Language::English, Language::German}) {
        for (const QString &part : {all.first(63), all.last(63)}) {
            Screens s(language);
            openList(&s);
            QVERIFY(tapText(&s, "Heimnetz"));
            QVERIFY2(typeExact(&s, part), qPrintable(part));
            QVERIFY(typeExact(&s, u"x"_s)); // no 64th one
            s.tap(284, 116);
            QVERIFY(s.contains(part.last(10).toUtf8().constData()));
            QVERIFY(s.key(u"OK"_s) || (s.key(u"ABC"_s) && s.key(u"OK"_s)));
            QCOMPARE(QString::fromStdString(s.radio.lastPassword), part);
        }
        // No key gives another character than ASCII
        Screens s(language);
        openList(&s);
        QVERIFY(tapText(&s, "Heimnetz"));
        for (int i = 0; i < 3; ++i) {
            for (lv_obj_t *label : s.labels(lv_obj_get_child(lv_screen_active(), -1))) {
                const QString key = s.text(label);
                QVERIFY2(key.size() > 1 || key.at(0).unicode() < 0x7F || key.at(0).unicode() >= 0xF000, qPrintable(key));
            }
            QVERIFY(s.key(u"#+="_s) || s.key(u"ABC"_s) || s.key(u"123"_s));
        }
    }
    // Names may have umlauts, up to 32 bytes
    Screens s(Language::German);
    openList(&s);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Hidden network ...")));
    QVERIFY(s.key(u"OK"_s)); // empty: nothing happens
    QVERIFY(s.shows("Netzname"));
    QVERIFY(s.type(QString(16, u'ä')));
    QVERIFY(s.key(u"a"_s));
    s.radio.calls();
    QVERIFY(s.key(u"OK"_s));
    QVERIFY(!s.shows("Passwort")); // 33 bytes
    QVERIFY(s.key(QString::fromUtf8(LV_SYMBOL_BACKSPACE)));
    QVERIFY(s.key(u"OK"_s));
    QVERIFY(s.shows("Passwort"));
    QVERIFY(s.key(u"OK"_s)); // maybe an open one
    QCOMPARE(QString::fromStdString(s.radio.calls()), u"start, join "_s + QString(16, u'ä'));
}

void TestDeviceUi::wifiBack()
{
    Screens s(Language::English, Rc522, true);
    s.radio.address();
    s.air();
    openList(&s);
    QVERIFY(tapText(&s, "Werkstatt"));
    QVERIFY(s.type(u"abcdefgh"_s));
    // Leaving forgets the input
    s.radio.calls();
    s.tap(28, 56);
    s.radio.done();
    s.air();
    QVERIFY(tapText(&s, "Werkstatt"));
    QVERIFY(!s.contains("•"));
    QVERIFY(s.type(u"abcdefgh"_s));
    s.radio.calls();
    QVERIFY(s.key(u"OK"_s));
    s.air();
    QCOMPARE(s.radio.calls(), "leave, start, join Werkstatt");
    // Cancel: back to the stored one
    QVERIFY(s.tap(OSC_TR("OsdUi", "Cancel")));
    s.air();
    QCOMPARE(QString::fromStdString(s.radio.calls()), u"leave, start, join Heimnetz"_s);
    QCOMPARE(s.wifi->view().ssid, "Heimnetz");
    s.radio.address();
    s.air();
    // Its page changes nothing
    QVERIFY(tapText(&s, "Heimnetz"));
    s.radio.calls();
    s.tap(28, 56);
    QCOMPARE(s.wifi->view().state, osd::WifiView::State::Connected);
    QVERIFY(!QString::fromStdString(s.radio.calls()).contains("leave"_L1));
}

void TestDeviceUi::wifiBackAfterFailure()
{
    // Wrong password, then away from the password page
    Screens s(Language::English, Rc522, true);
    s.radio.address();
    s.air();
    openList(&s);
    QVERIFY(tapText(&s, "Werkstatt"));
    QVERIFY(s.type(u"abcdefgh"_s));
    QVERIFY(s.key(u"OK"_s));
    s.air();
    s.refuse(202);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Enter password")));
    s.radio.calls();
    s.tap(28, 56);
    s.air();
    QCOMPARE(QString::fromStdString(s.radio.calls()), u"start, join Heimnetz"_s);
    // A lost one that is not stored stays
    Screens t;
    t.card.state = osd::Storage::State::NoCard;
    openList(&t);
    QVERIFY(tapText(&t, "Heimnetz"));
    QVERIFY(t.type(u"abcdefgh"_s));
    QVERIFY(t.key(u"OK"_s));
    t.radio.address();
    t.air();
    t.radio.lost(200);
    t.air();
    QVERIFY(t.tap(OSC_TR("OsdUi", "Try again")));
    QVERIFY(!t.shows("Cancel"));
    QVERIFY(t.tap(OSC_TR("OsdUi", "Back")));
    QCOMPARE(t.wifi->view().ssid, "Heimnetz");
    QCOMPARE(t.wifi->view().state, osd::WifiView::State::Joining);
    t.radio.address();
    t.air();
    QCOMPARE(t.wifi->view().state, osd::WifiView::State::Connected);
}

void TestDeviceUi::wifiDoubleTap()
{
    // A second tap on a network types nothing
    Screens u;
    openList(&u);
    QVERIFY(tapText(&u, "Heimnetz"));
    u.device->now -= 300;
    QVERIFY(u.key(u"x"_s));
    // Nor does it show the password
    u.device->now -= 500;
    u.tap(284, 116);
    QVERIFY(u.shows(LV_SYMBOL_EYE_OPEN) && !u.shows(LV_SYMBOL_EYE_CLOSE));
    u.tap(284, 116);
    QVERIFY(u.shows(LV_SYMBOL_EYE_CLOSE));
    QVERIFY(u.type(u"abcdefgh"_s));
    QVERIFY(u.key(u"OK"_s));
    u.radio.address();
    u.air();
    QCOMPARE(u.radio.lastPassword, std::string("abcdefgh"));
    // "Yes" twice: the network stays
    Screens s;
    openList(&s);
    QVERIFY(tapText(&s, "Heimnetz"));
    QVERIFY(s.type(u"abcdefgh"_s));
    QVERIFY(s.key(u"OK"_s));
    s.radio.address();
    s.air();
    QVERIFY(s.shows("Save this network?"));
    s.tap(160, 368);
    s.tap(160, 368);
    s.air();
    QCOMPARE(s.vault.records.size(), size_t(1));
    QCOMPARE(s.wifi->view().state, osd::WifiView::State::Connected);
    // "Save" later, opened from the list
    Screens t;
    t.card.state = osd::Storage::State::NoCard;
    openList(&t);
    QVERIFY(tapText(&t, "Heimnetz"));
    QVERIFY(t.type(u"abcdefgh"_s));
    QVERIFY(t.key(u"OK"_s));
    t.radio.address();
    t.air();
    openList(&t);
    QVERIFY(tapText(&t, "Heimnetz"));
    QVERIFY(t.shows("Forget network"));
    t.card.state = osd::Storage::State::Ready;
    QVERIFY(t.tap(OSC_TR("OsdUi", "Save")));
    t.tap(160, 368);
    t.tap(160, 368);
    t.air();
    QCOMPARE(t.vault.records.size(), size_t(1));
    QCOMPARE(t.wifi->view().state, osd::WifiView::State::Connected);
}

void TestDeviceUi::wifiProtection()
{
    // Hidden network without its password
    Screens s;
    openList(&s);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Hidden network ...")));
    QVERIFY(s.type(u"keller"_s));
    QVERIFY(s.key(u"OK"_s));
    QVERIFY(s.key(u"OK"_s));
    s.refuse(210);
    QVERIFY(s.contains("its protection does not match"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Enter password")));
    QVERIFY(s.type(u"abcdefgh"_s));
    QVERIFY(s.key(u"OK"_s));
    QCOMPARE(s.radio.lastPassword, "abcdefgh");
    // The stored one is open now
    for (const bool found : {true, false}) {
        Screens t(Language::English, Rc522, true);
        t.refuse(211);
        t.radio.networks.clear();
        if (found)
            t.radio.networks.push_back({"Heimnetz", {}, -50});
        t.wifi->search(t.device->now);
        t.radio.done();
        t.air();
        t.ui->open(Page::WifiNetwork);
        t.show();
        t.radio.calls();
        QVERIFY(t.tap(OSC_TR("OsdUi", "Enter password")));
        if (!found) {
            QVERIFY(t.shows("8 to 63 characters, empty for an open network"));
            QVERIFY(t.key(u"OK"_s));
        }
        t.air();
        QCOMPARE(QString::fromStdString(t.radio.calls()), u"start, join Heimnetz"_s);
        QCOMPARE(t.radio.lastPassword, "");
    }
}

void TestDeviceUi::wifiAgain()
{
    // Entered wrongly: the input is still there
    Screens s;
    openList(&s);
    QVERIFY(tapText(&s, "Heimnetz"));
    QVERIFY(s.type(u"abcdefgh"_s));
    QVERIFY(s.key(u"OK"_s));
    s.refuse(202);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Enter password")));
    QVERIFY(s.shows("••••••••"));
    QVERIFY(s.type(u"i"_s));
    QVERIFY(s.key(u"OK"_s));
    QCOMPARE(s.radio.lastPassword, "abcdefghi");
    s.refuse(201);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Try again")));
    QCOMPARE(s.radio.calls().substr(0, 5), "start");
    s.radio.address();
    s.air();
    QVERIFY(s.tap(OSC_TR("OsdUi", "No")));
    QVERIFY(s.contains("is not saved"));
    QVERIFY(s.vault.records.empty());
    // The password of a stored network changed
    Screens t(Language::English, Rc522, true);
    t.refuse(202);
    t.ui->open(Page::WifiNetwork);
    t.show();
    QVERIFY(t.tap(OSC_TR("OsdUi", "Enter password")));
    QVERIFY(t.shows("Heimnetz"));
    QVERIFY(!t.contains("•"));
    QVERIFY(t.type(u"newsecret"_s));
    QVERIFY(t.key(u"OK"_s));
    t.air();
    t.radio.address();
    t.air();
    QVERIFY(t.wifi->view().stored);
    osd::Secrets::Fields fields;
    QCOMPARE(osd::Secrets(t.card.storage(), t.vault.hooks()).read("wifi", &fields), osd::Secrets::State::Ok);
    QCOMPARE(fields.at(1).second, "newsecret");
    // Card inserted after the start
    Screens u(Language::English, Rc522, true);
    u.radio.lost(201);
    u.air();
    u.card.state = osd::Storage::State::NoCard;
    u.wifi->begin(u.device->now);
    u.ui->open(Page::WifiNetwork);
    u.show();
    QVERIFY(u.shows("Saved network"));
    u.card.state = osd::Storage::State::Ready;
    u.radio.calls();
    QVERIFY(u.tap(OSC_TR("OsdUi", "Try again")));
    QVERIFY(u.shows("Heimnetz"));
    QVERIFY(u.shows("Connecting ..."));
}

void TestDeviceUi::wifiLongNames()
{
    const std::string wide(32, 'W'), odd("a\nb\xFF\x01", 5);
    Screens s;
    openList(&s, {{wide, "WPA2/WPA3", -40}, {odd, "WPA2", -50}});
    QVERIFY(s.shows("a?b??"));
    QVERIFY2(misplaced(true).isEmpty(), qPrintable(misplaced(true)));
    s.tap(100, 140);
    QVERIFY2(misplaced(true).isEmpty(), qPrintable(misplaced(true)));
    QVERIFY(typeExact(&s, QString(63, u'W')));
    s.tap(284, 116);
    QVERIFY(s.key(u"OK"_s));
    QVERIFY2(misplaced(true).isEmpty(), qPrintable(misplaced(true)));
    s.radio.address("192.168.100.200");
    s.air();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Yes")));
    QVERIFY2(misplaced(true).isEmpty(), qPrintable(misplaced(true)));
    s.ui->open(Page::Settings);
    s.show();
    QVERIFY2(misplaced(true).isEmpty(), qPrintable(misplaced(true)));
    // The raw name goes to the radio
    openList(&s, {{odd, "WPA2", -50}});
    QVERIFY(tapText(&s, "a?b??"));
    QVERIFY(s.type(u"abcdefgh"_s));
    s.radio.calls();
    QVERIFY(s.key(u"OK"_s));
    s.air();
    QCOMPARE(s.radio.calls(), "leave, start, join " + odd);
}

void TestDeviceUi::wifiListChanges()
{
    // New rows under the finger: no wrong network
    Screens s;
    openList(&s, {{"First", "", -40}, {"Second", "", -50}});
    lv_area_t a;
    lv_obj_get_coords(s.find(u"First"_s), &a);
    g_finger = {a.x1 + 5, a.y1 + 5};
    s.wifi->search(s.device->now);
    s.show();
    g_down = true;
    lvgl();
    s.radio.networks = {{"Second", "", -40}, {"First", "", -50}};
    s.radio.done();
    s.air();
    s.radio.calls();
    g_down = false;
    lvgl();
    s.show();
    QCOMPARE(s.radio.calls(), "");
    QVERIFY(s.shows("Second"));
    // Many networks scroll
    std::vector<osd::Network> many;
    for (int i = 0; i < 40; ++i)
        many.push_back({"Net " + std::to_string(i), "WPA2", -40 - i});
    openList(&s, many);
    for (int i = 0; i < 12; ++i)
        s.drag(440, 200);
    lvgl(1500);
    QVERIFY(s.shows("Hidden network ..."));
    QVERIFY(s.shows("Net 39"));
}

void TestDeviceUi::cleanupTestCase()
{
    osd::texts::setLanguage(Language::English);
}

// ---- Spoolman

namespace {

constexpr char Address[] = "http://spoolman.local:7912";
constexpr char Uid[] = "04A1B2C3D4E580";

void fillServer(fakehttp::FakeServer *server)
{
    server->spools = {
        {7, R"("name":"Jade White","material":"PLA Basic","color_hex":"FFFFFF","vendor":{"name":"Bambu Lab"})", false,
         {}, R"("remaining_weight":812.4)"},
        {12, R"("name":"Galaxy Black with a very long name","material":"PETG","color_hex":"1A1A1D80",)"
             R"("vendor":{"name":"Manufacturer with a long name"},"settings_extruder_temp":240,"weight":1000,)"
             R"("diameter":1.75)", false, {}, R"("remaining_weight":1000)"},
        {31, R"("material":"PLA","multi_color_hexes":"FF0000,00FF00")", false, {}, {}},
        {40, R"("name":"Blue","material":"PLA","color_hex":"0000FF","vendor":{"name":"Acme"})", true, {},
         R"("remaining_weight":0)"},
    };
    server->filaments = {{101, R"("name":"Blue","material":"PLA")", false, {}, {}}};
}

// A server stored before
void storeServer(Screens *s, const std::string &user = {}, const std::string &password = {},
                 const std::string &address = Address)
{
    const osd::Secrets secrets(s->card.storage(), s->vault.hooks());
    QCOMPARE(secrets.write("spoolman", {{1, address}, {2, user}, {3, password}}, true), osd::Secrets::State::Ok);
    s->spoolman->begin();
    s->show();
}

// From the start screen, past the tag's spool
void openSpools(Screens *s)
{
    QVERIFY(tapText(s, "Spoolman"));
    if (s->ui->page() == Page::Spool)
        s->tap(28, 56);
    QCOMPARE(s->ui->page(), Page::Spools);
}

} // namespace

void TestDeviceUi::spoolmanScreens_data()
{
    wifiScreens_data();
}

void TestDeviceUi::spoolmanScreens()
{
    QFETCH(Language, language);
    const QString suffix = u"-"_s + QString::fromUtf8(QTest::currentDataTag());
    const auto shot = [&](const char *name, bool mayShorten = false) {
        check(u"spoolman-"_s + QString::fromUtf8(name) + suffix, mayShorten);
    };
    const osc::Text title("", "Spoolman"), yes = OSC_TR("OsdUi", "Yes"), again = OSC_TR("OsdUi", "Try again");
    FakeNtag tag(u"NTAG215"_s);
    tag.uid = QString::fromUtf8(Uid);
    {
        Screens five(language, Pn5180, false, true);
        QVERIFY(five.until([&] { return five.device->session.view().tag == Tag::None; }));
        shot("start-five");
        five.device->place(&tag);
        QVERIFY(five.until([&] { return five.device->session.view().tag == Tag::Present; }));
        shot("start-five-tag");
    }
    {
        Screens s(language, Rc522, false, true);
        fillServer(&s.server);
        QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::None; }));
        shot("start-new");
        QVERIFY(s.tap(title));
        shot("setup-empty");
        QVERIFY(s.tap(OSC_TR("OsdUi", "Address")));
        shot("address");
        QVERIFY(typeExact(&s, u"spoolman.local:7912"_s));
        shot("address-typed");
        QVERIFY(s.key(u"OK"_s) || (s.key(u"ABC"_s) && s.key(u"OK"_s)));
        QVERIFY(s.tap(OSC_TR("OsdUi", "User name")));
        shot("user");
        QVERIFY(typeExact(&s, u"hans"_s));
        QVERIFY(s.key(u"OK"_s));
        QVERIFY(s.tap(OSC_TR("OsdUi", "Password")));
        shot("password");
        QVERIFY(typeExact(&s, u"Blau-Wal 7"_s));
        s.tap(284, 116);
        shot("password-visible");
        QVERIFY(s.key(u"OK"_s) || (s.key(u"ABC"_s) && s.key(u"OK"_s)));
        shot("setup-filled");
        s.server.needsPassword = "other";
        s.net();
        QVERIFY(s.tap(OSC_TR("OsdUi", "Connect")));
        shot("plain-http");
        s.server.silent = true;
        QVERIFY(s.tap(yes));
        shot("checking");
        s.server.silent = false;
        s.net();
        shot("check-failed");
        s.server.needsPassword.clear();
        QVERIFY(s.tap(again));
        s.net();
        QCOMPARE(s.server.password, "Blau-Wal 7");
        shot("key-question");
        QVERIFY(s.tap(OSC_TR("OsdUi", "No")));
        shot("connected-not-saved");
        QVERIFY(s.tap(OSC_TR("OsdUi", "Save")));
        QVERIFY(s.tap(yes));
        shot("connected");
        s.server.silent = true;
        QVERIFY(s.tap(osc::Text("", "OK")));
        shot("loading");
        s.server.silent = false;
        s.net();
        shot("list-no-tag", true);
        s.device->place(&tag);
        QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
        shot("list-checking-tag", true);
        s.net();
        shot("list-tag", true);
        s.tap(160, 116);
        QVERIFY(s.type(u"pl"_s));
        shot("search");
        QVERIFY(s.key(u"OK"_s));
        QVERIFY(s.contains("Bambu Lab PLA Basic"));
        QVERIFY(tapStart(&s, "#7 ·"));
        shot("spool");
        s.server.silent = true;
        QVERIFY(s.tap(OSC_TR("OsdUi", "Link")));
        s.net();
        shot("linking");
        s.server.silent = false;
        s.net();
        shot("linked");
        QVERIFY(s.tap(osc::Text("", "OK")));
        shot("list-linked", true);
        QVERIFY(tapStart(&s, "#7 ·"));
        shot("spool-linked");
        QVERIFY(s.tap(OSC_TR("OsdUi", "Unlink")));
        shot("unlink");
        QVERIFY(s.tap(OSC_TR("OsdUi", "No")));
        s.tap(28, 56);
        // The search is still there
        QVERIFY(!s.contains("Manufacturer with a"));
        s.tap(160, 116);
        for (int i = 0; i < 2; ++i)
            QVERIFY(s.key(QString::fromUtf8(LV_SYMBOL_BACKSPACE)));
        QVERIFY(s.key(u"OK"_s));
        QVERIFY(tapStart(&s, "#12 ·"));
        shot("spool-long");
        QVERIFY(s.tap(OSC_TR("OsdUi", "Link")));
        s.net();
        shot("move");
        QVERIFY(s.tap(yes));
        s.net();
        shot("moved");
        QVERIFY(s.tap(osc::Text("", "OK")));
        QVERIFY(s.tap(OSC_TR("OsdUi", "Archived spools, too")));
        s.net();
        shot("list-archived", true);
        QVERIFY(tapStart(&s, "#40 ·"));
        shot("spool-archived");
        s.server.failAt = 2;
        QVERIFY(s.tap(OSC_TR("OsdUi", "Link")));
        s.net();
        shot("link-failed");
        QVERIFY(s.tap(OSC_TR("OsdUi", "Back")));
        s.tap(28, 56);
        s.ui->open(Page::Settings);
        s.show();
        shot("settings");
        QVERIFY(s.tap(title));
        shot("setup-stored");
        // Longer: below the name
        const osd::Secrets secrets(s.card.storage(), s.vault.hooks());
        QCOMPARE(secrets.write("spoolman", {{1, "https://spoolman.local:7912"}, {2, ""}, {3, ""}}, false),
                 osd::Secrets::State::Ok);
        s.spoolman->begin();
        s.ui->open(Page::Settings);
        s.show();
        shot("settings-https");
        QVERIFY(s.tap(title));
        shot("setup-https");
        storeServer(&s);
        // The list cannot be loaded
        s.ui->open(Page::Start);
        s.show();
        s.server.kind = osc::spoolman::Response::Kind::Timeout;
        QVERIFY(s.tap(title));
        s.tap(292, 56); // refresh
        s.net();
        shot("timeout");
        s.spoolman->tick(false, 0);
        QVERIFY(s.tap(again));
        shot("offline");
    }
    {
        Screens s(language, Rc522, false, true);
        s.card.state = osd::Storage::State::NoCard;
        s.ui->open(Page::Settings);
        s.show();
        QVERIFY(s.tap(title));
        shot("setup-no-card");
        s.card.state = osd::Storage::State::Ready;
        storeServer(&s);
        s.card.state = osd::Storage::State::NoCard;
        s.spoolman->begin(); // as after a restart
        s.ui->open(Page::Start);
        s.show();
        QVERIFY(s.tap(title));
        shot("stored-no-card");
        s.tap(28, 56);
        s.ui->open(Page::Settings);
        s.show();
        shot("settings-no-card");
        QVERIFY(s.tap(title));
        shot("setup-stored-no-card");
    }
}

// Encrypted: no question about the login
void TestDeviceUi::spoolmanHttps()
{
    Screens s(Language::English, Rc522, false, true);
    fillServer(&s.server);
    s.net();
    QVERIFY(tapText(&s, "Spoolman"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Address")));
    for (int i = 0; i < 3; ++i)
        QVERIFY(s.key(QString::fromUtf8(LV_SYMBOL_BACKSPACE)));
    QVERIFY(typeExact(&s, u"s://spoolman.local"_s));
    QVERIFY(s.key(u"OK"_s) || (s.key(u"ABC"_s) && s.key(u"OK"_s)));
    QVERIFY(s.shows("https://spoolman.local"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "User name")));
    QVERIFY(typeExact(&s, u"hans"_s));
    QVERIFY(s.key(u"OK"_s));
    s.card.files[osd::Spoolman::CaPath] = "made up";
    QVERIFY(s.tap(OSC_TR("OsdUi", "Connect")));
    s.net();
    QCOMPARE(s.server.calls(), "GET /api/v1/info");
    QCOMPARE(s.server.server, "https://spoolman.local");
    QCOMPARE(s.server.ca, "made up");
    QVERIFY(s.shows("Save this server?"));
    // The authority cannot be read
    QVERIFY(s.tap(OSC_TR("OsdUi", "Yes")));
    s.card.readFaults = 1;
    QVERIFY(tapText(&s, "OK"));
    s.net();
    QCOMPARE(s.server.calls(), "");
    QVERIFY(s.contains("It may have up to 8 KB."));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Try again")));
    s.net();
    QCOMPARE(s.server.calls(), "GET /api/v1/spool");
}

// From the empty start screen to the list
void TestDeviceUi::spoolmanSetUp()
{
    Screens s(Language::English, Rc522, false, true);
    fillServer(&s.server);
    s.net();
    QVERIFY(s.shows("not set up"));
    QVERIFY(tapText(&s, "Spoolman"));
    QVERIFY(!s.shows("Connect") && !s.shows("Password") && !s.shows("Forget server"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Address")));
    // Not without a host
    QVERIFY(s.key(u"OK"_s));
    QVERIFY(s.shows("Address") && !s.shows("User name"));
    QVERIFY(typeExact(&s, u"10.0.0.7:7912/"_s));
    QVERIFY(s.key(u"OK"_s) || (s.key(u"ABC"_s) && s.key(u"OK"_s)));
    QVERIFY(s.shows("10.0.0.7:7912"));
    QCOMPARE(s.server.calls(), "");
    QVERIFY(s.tap(OSC_TR("OsdUi", "Connect")));
    s.net();
    QCOMPARE(s.server.calls(), "GET /api/v1/info");
    QCOMPARE(s.server.server, "http://10.0.0.7:7912");
    QVERIFY(s.shows("Save this server?"));
    QVERIFY(s.card.files.empty());
    QVERIFY(s.tap(OSC_TR("OsdUi", "Yes")));
    QCOMPARE(s.card.files.size(), size_t(1));
    QVERIFY(s.vault.records.count("spoolman"));
    QVERIFY(!s.shows("Save"));
    QVERIFY(tapText(&s, "OK"));
    s.net();
    QCOMPARE(s.server.calls(), "GET /api/v1/spool");
    QVERIFY(spoolRows() == 3 && s.shows("no tag"));
    s.tap(28, 56);
    QVERIFY(!s.shows("not set up"));
    // Loaded again each time it is opened
    QVERIFY(tapText(&s, "Spoolman"));
    s.net();
    QCOMPARE(s.server.calls(), "GET /api/v1/spool");
    s.tap(292, 56);
    s.net();
    QCOMPARE(s.server.calls(), "GET /api/v1/spool");
    // From the settings back to the settings
    s.ui->open(Page::Settings);
    s.show();
    QVERIFY(s.shows("10.0.0.7:7912"));
    QVERIFY(tapText(&s, "Spoolman"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Connect")));
    s.net();
    QVERIFY(s.shows("Done"));
    QVERIFY(tapText(&s, "OK"));
    QVERIFY(s.shows("Settings"));
    QVERIFY(tapText(&s, "Spoolman"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Forget server")));
    QVERIFY(s.shows("Forget server?"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Cancel")));
    QVERIFY(s.shows("10.0.0.7:7912") && s.vault.records.count("spoolman"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Forget server")));
    check(u"spoolman-forget-en"_s);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Forget server")));
    QVERIFY(!s.shows("10.0.0.7:7912") && !s.shows("Connect"));
    QVERIFY(!s.vault.records.count("spoolman"));
}

// "Try again" only checks the new address
void TestDeviceUi::spoolmanRefused()
{
    const auto done = [](Screens *s) { return s->key(u"OK"_s) || (s->key(u"ABC"_s) && s->key(u"OK"_s)); };
    const osc::Text address = OSC_TR("OsdUi", "Address"), connect = OSC_TR("OsdUi", "Connect");
    for (const bool stored : {false, true}) {
        Screens s(Language::English, Rc522, false, true);
        fillServer(&s.server);
        if (stored)
            storeServer(&s, {}, {}, "http://10.0.0.7:7912");
        s.net();
        s.ui->open(Page::Settings);
        s.show();
        QVERIFY(tapText(&s, "Spoolman"));
        QVERIFY(s.tap(address));
        for (int i = 0; stored && i < 13; ++i)
            QVERIFY(s.key(QString::fromUtf8(LV_SYMBOL_BACKSPACE)));
        QVERIFY(typeExact(&s, u"localhost:7912"_s) && done(&s));
        QVERIFY(s.shows("localhost:7912"));
        QVERIFY(s.tap(connect));
        s.net();
        QCOMPARE(s.ui->page(), Page::SpoolmanResult);
        QVERIFY(s.contains("only works on the computer itself"));
        QVERIFY(!s.shows("Try again"));
        QVERIFY(s.tap(OSC_TR("OsdUi", "Back")));
        s.net();
        QCOMPARE(s.ui->page(), Page::SpoolmanSettings);
        QCOMPARE(s.server.calls(), "");
        QCOMPARE(s.spoolman->view().server, std::string(stored ? "http://10.0.0.7:7912" : ""));
        QCOMPARE(s.spoolman->hasRecord(), stored);
    }
    // The card with the password is missing
    Screens s(Language::English, Rc522, false, true);
    storeServer(&s, "hans", "Blau-Wal 7");
    s.net();
    s.ui->open(Page::Settings);
    s.show();
    QVERIFY(tapText(&s, "Spoolman"));
    QVERIFY(s.tap(address));
    QVERIFY(typeExact(&s, u"/a"_s) && done(&s));
    s.card.state = osd::Storage::State::NoCard;
    QVERIFY(s.tap(connect));
    QVERIFY(s.contains("Insert the card"));
    s.card.state = osd::Storage::State::Ready;
    QVERIFY(s.tap(OSC_TR("OsdUi", "Try again")));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Yes")));
    s.net();
    QCOMPARE(s.server.server, "http://spoolman.local:7912/a");
    QCOMPARE(s.server.password, "Blau-Wal 7");
}

// Kept only for the same server and user
void TestDeviceUi::spoolmanPassword()
{
    const auto done = [](Screens *s) { return s->key(u"OK"_s) || (s->key(u"ABC"_s) && s->key(u"OK"_s)); };
    const osc::Text user = OSC_TR("OsdUi", "User name"), password = OSC_TR("OsdUi", "Password");
    Screens s(Language::English, Rc522, false, true);
    storeServer(&s, "hans", "Blau-Wal 7");
    s.net();
    const auto open = [&s] {
        s.ui->open(Page::Settings);
        s.show();
        QVERIFY(tapText(&s, "Spoolman"));
    };
    open();
    QVERIFY(s.shows("hans") && s.shows("••••••"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Connect")));
    QVERIFY(s.contains("http://")); // asks first
    QCOMPARE(s.server.calls(), "");
    QVERIFY(s.tap(OSC_TR("OsdUi", "Yes")));
    s.net();
    QCOMPARE(s.server.password, "Blau-Wal 7");
    QVERIFY(tapText(&s, "OK"));
    // The field never shows it
    open();
    QVERIFY(s.tap(password));
    s.tap(284, 116); // eye
    QVERIFY(!s.contains("Blau") && !s.contains("•"));
    s.tap(28, 56);
    QVERIFY(s.shows("••••••"));
    // Another user: gone
    QVERIFY(s.tap(user));
    QVERIFY(typeExact(&s, u"x"_s) && done(&s));
    QVERIFY(s.shows("hansx") && !s.shows("••••••"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Connect")));
    s.net();
    QCOMPARE(s.server.user, "hansx");
    QCOMPARE(s.server.password, "");
    s.spoolman->begin();
    // Another path, then another server
    storeServer(&s, "hans", "Blau-Wal 7");
    open();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Address")));
    QVERIFY(typeExact(&s, u"/a"_s) && done(&s));
    QVERIFY(s.shows("spoolman.local:7912/a") && s.shows("••••••")); // same server
    QVERIFY(s.tap(OSC_TR("OsdUi", "Connect")));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Yes")));
    s.net();
    QCOMPARE(s.server.server, "http://spoolman.local:7912/a");
    QCOMPARE(s.server.password, "Blau-Wal 7");
    storeServer(&s, "hans", "Blau-Wal 7", "http://spoolman.local");
    open();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Address")));
    QVERIFY(typeExact(&s, u"x"_s) && done(&s));
    QVERIFY(s.shows("spoolman.localx") && !s.shows("••••••"));
    QVERIFY(s.tap(password));
    QVERIFY(typeExact(&s, u"New 1"_s) && done(&s));
    QVERIFY(s.shows("••••••"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Connect")));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Yes")));
    s.net();
    QCOMPARE(s.server.server, "http://spoolman.localx");
    QCOMPARE(s.server.password, "New 1");
}

void TestDeviceUi::spoolmanLink()
{
    Screens s(Language::English, Rc522, false, true);
    fillServer(&s.server);
    storeServer(&s);
    s.net();
    FakeNtag tag(u"NTAG215"_s);
    tag.uid = QString::fromUtf8(Uid);
    QVERIFY(tapText(&s, "Spoolman"));
    s.net();
    QVERIFY(tapStart(&s, "#7 ·"));
    QVERIFY(s.shows("no tag"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Link"))); // is off
    QCOMPARE(s.ui->page(), Page::Spool);
    s.server.calls();
    s.device->place(&tag);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    s.net();
    QVERIFY(s.shows("Link") && s.shows("not linked"));
    s.server.calls();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Link")));
    s.net();
    QVERIFY(s.shows("Done"));
    QCOMPARE(s.server.spools[0].tags, std::vector<std::string>{Uid});
    QVERIFY(tapText(&s, "OK"));
    QVERIFY(s.shows("Tag: spool #7"));
    // Moving asks; "No" returns to the spool
    QVERIFY(tapStart(&s, "#31 ·"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Link")));
    s.net();
    QVERIFY(s.tap(OSC_TR("OsdUi", "No")));
    s.net();
    QVERIFY(s.shows("Link") && s.shows("#31"));
    QCOMPARE(s.server.spools[0].tags.size(), size_t(1));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Link")));
    s.net();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Yes")));
    s.net();
    QVERIFY(s.server.spools[0].tags.empty());
    QCOMPARE(s.server.spools[2].tags.size(), size_t(1));
    QVERIFY(tapText(&s, "OK"));
    // Unlink, one question
    QVERIFY(tapStart(&s, "#31 ·"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Unlink")));
    QVERIFY(s.tap(OSC_TR("OsdUi", "No")));
    s.net();
    QVERIFY(s.shows("Unlink") && s.shows("#31")); // back to the spool
    QVERIFY(s.tap(OSC_TR("OsdUi", "Unlink")));
    QCOMPARE(s.server.spools[2].tags.size(), size_t(1));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Yes")));
    s.net();
    QVERIFY(s.server.spools[2].tags.empty());
    QVERIFY(tapText(&s, "OK"));
    QVERIFY(s.shows("Tag: not linked"));
    // The search stays while the tag goes
    s.tap(160, 116);
    QVERIFY(s.type(u"jade"_s));
    s.device->noTag();
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::None; }));
    QVERIFY(s.shows("jade"));
    QVERIFY(s.key(u"OK"_s));
    QVERIFY(s.shows("no tag"));
}

// A second tap must not link the tag
void TestDeviceUi::spoolmanDoubleTap()
{
    Screens s(Language::English, Rc522, false, true);
    fillServer(&s.server);
    for (int i = 0; i < 4; ++i)
        s.server.spools.push_back({50 + i, R"("name":"Red","material":"PLA")", false, {}, {}});
    storeServer(&s);
    s.net();
    FakeNtag tag(u"NTAG215"_s);
    tag.uid = QString::fromUtf8(Uid);
    s.device->place(&tag);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    QVERIFY(tapText(&s, "Spoolman"));
    s.net();
    s.server.calls();
    s.tapTwice(237, 368);
    s.net();
    QVERIFY(s.shows("Link") && s.shows("not linked"));
    QCOMPARE(s.server.calls(), "");
    s.tap(237, 368);
    s.net();
    QVERIFY(s.server.calls().find("POST /api/v1/spool/") != std::string::npos);
}

void TestDeviceUi::spoolmanAgain()
{
    Screens s(Language::English, Rc522, false, true);
    fillServer(&s.server);
    s.server.spools[2].tags = {Uid};
    storeServer(&s);
    s.net();
    QVERIFY(tapText(&s, "Spoolman"));
    s.net();
    // Again with archived spools
    const osc::Text again = OSC_TR("OsdUi", "Try again");
    s.server.failAt = 1;
    s.spoolman->load(true);
    s.net();
    s.server.calls();
    QVERIFY(s.tap(again));
    s.net();
    QCOMPARE(s.server.calls(), "GET /api/v1/spool?allow_archived=true");
    // Failed, again, not moved: the list is loaded
    FakeNtag tag(u"NTAG215"_s);
    tag.uid = QString::fromUtf8(Uid);
    s.device->place(&tag);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    s.net();
    QVERIFY(tapStart(&s, "#7 ·"));
    s.server.failAt = 1;
    QVERIFY(s.tap(OSC_TR("OsdUi", "Link")));
    s.net();
    QVERIFY(s.tap(again));
    s.net();
    QVERIFY(s.tap(OSC_TR("OsdUi", "No")));
    s.net();
    QVERIFY(s.shows("#7"));
    s.server.calls();
    s.tap(28, 56);
    s.net();
    QVERIFY(s.server.calls().find("GET /api/v1/spool") == 0);
    QVERIFY(s.shows("Tag: spool #31"));
    // A cancelled search starts again
    s.server.spools[2].tags.clear();
    s.server.silent = true;
    s.spoolman->load(false);
    s.net();
    s.tap(28, 56);
    s.server.silent = false;
    openSpools(&s);
    s.net();
    QVERIFY(s.shows("Tag: not linked"));
}

// The old list stays while loading
void TestDeviceUi::spoolmanListStays()
{
    Screens s(Language::English, Rc522, false, true);
    fillServer(&s.server);
    for (int id = 50; id < 70; ++id)
        s.server.spools.push_back({id, R"("name":"N)" + std::to_string(id) + R"(","material":"ABS","vendor":{"name":"Row"})",
                                   false, {}, R"("remaining_weight":)" + std::to_string(id)});
    storeServer(&s);
    s.net();
    QVERIFY(tapText(&s, "Spoolman"));
    s.net();
    QVERIFY(s.contains("812 g") && s.shows("no tag"));
    s.tap(28, 56);
    // Used meanwhile; no answer yet: the old one
    s.server.spools[0].rest = R"("remaining_weight":640)";
    s.server.silent = true;
    QVERIFY(tapText(&s, "Spoolman"));
    s.net();
    QVERIFY(s.contains("812 g") && s.shows("Loading spools ..."));
    check(u"spoolman-list-again-en"_s, true);
    // The place stays when it arrives
    s.drag(400, 190);
    lvgl(1000);
    const int rows = spoolRows();
    QVERIFY(rows > 0 && !s.contains("Bambu Lab PLA Basic"));
    s.server.silent = false;
    s.net();
    QVERIFY(!s.contains("Bambu Lab PLA Basic") && s.shows("no tag"));
    // And after a look at a spool
    const QString top = spoolNames().value(0);
    QVERIFY(tapStart(&s, top.toUtf8().constData()));
    QCOMPARE(s.ui->page(), Page::Spool);
    s.server.calls();
    s.tap(28, 56);
    s.net();
    QCOMPARE(spoolNames().value(0), top);
    // Or at the orders
    QVERIFY(s.tap(osc::spoolman::orderText(osc::spoolman::Order::Number)));
    s.tap(28, 56);
    QCOMPARE(spoolNames().value(0), top);
    QCOMPARE(s.server.calls(), "");
    // A typed number is no search
    s.tap(160, 116);
    QVERIFY(s.type(u"jade"_s));
    QVERIFY(s.key(u"OK"_s));
    QVERIFY(s.contains("640 g"));
    QVERIFY(tapStart(&s, "#7 ·"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Write")));
    lv_obj_scroll_to_view_recursive(s.find(u"Weight"_s), LV_ANIM_OFF);
    lvgl(200); // a tap while scrolling only stops it
    QVERIFY(s.tap(OSC_TR("OsdUi", "Weight")));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Other weight ...")));
    QVERIFY(typeExact(&s, u"750"_s));
    QVERIFY(s.key(u"OK"_s));
    s.tap(28, 56);
    s.tap(28, 56);
    QCOMPARE(s.ui->page(), Page::Spools);
    QVERIFY(s.shows("jade"));
    QCOMPARE(spoolRows(), 1);
    // From the start screen: everything
    s.tap(28, 56);
    QVERIFY(tapText(&s, "Spoolman"));
    s.net();
    QVERIFY(!s.shows("jade") && spoolRows() > 1);
    // The new list comes between tap and action
    s.tap(28, 56);
    s.server.silent = true;
    QVERIFY(tapText(&s, "Spoolman"));
    s.net();
    s.press(160, 270); // second row
    s.server.silent = false;
    const auto all = s.server.spools;
    s.server.spools.resize(1);
    for (int i = 0; i < 20; ++i)
        s.spoolman->tick(true, 0);
    s.show();
    QCOMPARE(s.ui->page(), Page::Spools);
    QVERIFY(s.shows("Archived spools, too"));
    s.server.spools = all;
    // Linking stops the loading: loaded afterwards
    FakeNtag tag(u"NTAG215"_s);
    tag.uid = QString::fromUtf8(Uid);
    s.device->place(&tag);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    s.net();
    s.tap(28, 56);
    s.server.silent = true;
    QVERIFY(tapText(&s, "Spoolman"));
    s.net();
    QVERIFY(tapStart(&s, "#7 ·"));
    s.server.calls();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Link")));
    s.server.silent = false;
    s.net();
    QVERIFY(s.shows("Done"));
    s.server.spools[0].rest = R"("remaining_weight":500)";
    s.server.calls();
    QVERIFY(tapText(&s, "OK"));
    s.net();
    QCOMPARE(s.server.calls(), "GET /api/v1/spool");
    QVERIFY(s.contains("500 g") && s.shows("Tag: spool #7"));
    // Same values: its page stays
    s.server.silent = true;
    s.tap(28, 56);
    openSpools(&s);
    s.net();
    QVERIFY(tapStart(&s, "#7 ·"));
    lv_obj_t *drawn = s.find(u"#7"_s);
    s.server.silent = false;
    s.net();
    QVERIFY(drawn && drawn == s.find(u"#7"_s));
    s.spoolman->load(false);
    s.server.spools[0].rest = R"("remaining_weight":450)";
    s.net();
    QVERIFY(s.shows("450 g"));
    s.tap(28, 56);
    // No connection: old list, and told
    s.device->noTag();
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::None; }));
    s.tap(28, 56);
    s.net(false);
    openSpools(&s);
    s.net(false);
    QVERIFY(s.shows("No connection") && s.contains("450 g"));
    check(u"spoolman-list-offline-en"_s, true);
    // Its tag is still known
    s.server.calls();
    s.device->place(&tag);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    s.net(false);
    QVERIFY(s.shows("No connection"));
    QVERIFY(tapStart(&s, "#7 ·"));
    QVERIFY(s.shows("Unlink"));
    QCOMPARE(s.server.calls(), "");
    s.tap(28, 56);
    s.net(false);
    s.device->noTag();
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::None; }));
    // Loaded by hand: the reason in full
    s.tap(292, 56);
    s.net(false);
    QVERIFY(s.shows("No connection") && s.shows("Try again") && !s.contains("450 g"));
    s.net();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Try again")));
    s.net();
    QVERIFY(!s.shows("No connection") && s.shows("no tag"));
    // Another reason is told in full
    s.tap(28, 56);
    s.server.failAt = 1;
    QVERIFY(tapText(&s, "Spoolman"));
    s.net();
    QVERIFY(s.shows("Not done") && spoolRows() == 0);
}

// The card comes while the settings are open
namespace {

// One spool; rest: more of its JSON
void oneSpool(Screens *s, const std::string &rest = R"(,"spool_weight":193)", bool archived = false)
{
    s->server.spools = {{17, R"("name":"Chalky Blue","material":"PETG","color_hex":"6F9AA9","weight":1000,"density":1.27,)"
                             R"("vendor":{"name":"Prusament"},"settings_extruder_temp":250,"diameter":1.75)", archived, {},
                         R"("remaining_weight":640,"initial_weight":1000)" + rest},
                        {5, R"("name":"Grey","material":"PLA","vendor":{"name":"Acme"})", false, {}, {}}};
    storeServer(s);
    s->net();
}

// Its page, from the start screen
void openSpool(Screens *s)
{
    s->ui->open(Page::Start);
    s->show();
    openSpools(s);
    s->net();
    QVERIFY(tapStart(s, "#17 ·"));
    s->net();
    QCOMPARE(s->ui->page(), Page::Spool);
}

void placed(Screens *s, FakeNtag *tag)
{
    s->device->place(tag);
    QVERIFY(s->until([&] { return s->device->session.view().tag == Tag::Present; }));
    s->net();
}

// Writes the filled form; no server yet
void writeForm(Screens *s)
{
    QCOMPARE(s->ui->page(), Page::Form);
    s->tap(160, 440);
    QVERIFY(s->until([&] { return s->device->session.view().state == State::Done; }));
}

bool showsText(const osc::Text &text)
{
    return Screens::shows(osd::texts::render(text).c_str());
}

osc::Text spoolNumber(int id)
{
    return OSC_TR("OsdUi", "spool %1").arg("#" + std::to_string(id));
}

} // namespace

void TestDeviceUi::spoolWrite_data()
{
    screens_data();
}

void TestDeviceUi::spoolWrite()
{
    QFETCH(Language, language);
    const QString suffix = u"-"_s + QString::fromUtf8(QTest::currentDataTag());
    const auto shot = [&](const char *name) { check(u"write-"_s + QString::fromUtf8(name) + suffix); };
    const osc::Text write = OSC_TR("OsdUi", "Write"), linked = OSC_TR("OsdUi", "linked to this spool"),
                    line = OSC_TR("OsdUi", "Will be linked to %1").arg(spoolNumber(17));
    Screens s(language, EveryMode, false, true, osd::FirmwareNote::None, true);
    oneSpool(&s);
    openSpool(&s);
    QVERIFY(s.contains("640") && s.contains("1000 g"));
    shot("spool-no-tag");
    FakeNtag tag(u"NTAG215"_s);
    tag.uid = QString::fromUtf8(Uid);
    placed(&s, &tag);
    shot("spool");
    QVERIFY(s.tap(write));
    QCOMPARE(s.ui->page(), Page::WriteSpool);
    QVERIFY(s.shows("OpenSpool") && s.shows("TigerTag") && !s.shows("OpenPrintTag"));
    shot("choice");
    s.tap(28, 56);
    QCOMPARE(s.ui->page(), Page::Spool);
    QVERIFY(s.tap(write));
    QVERIFY(s.tap(plain("TigerTag")));
    QCOMPARE(s.ui->page(), Page::Form);
    QVERIFY(showsText(line) && s.contains("PETG"));
    shot("form-tigertag");
    // Back to the spool, not to the choice
    s.tap(28, 56);
    QCOMPARE(s.ui->page(), Page::Spool);
    QVERIFY(s.tap(write));
    QVERIFY(s.tap(plain("OpenSpool")));
    QVERIFY(showsText(line));
    shot("form-openspool");
    s.server.silent = true;
    s.server.calls();
    writeForm(&s);
    s.net();
    QVERIFY(s.spoolman->isWriting() && !s.shows("OK"));
    shot("linking");
    s.server.silent = false;
    s.net();
    QVERIFY(showsText(OSC_TR("OsdUi", "Tag linked to %1.").arg(spoolNumber(17))));
    shot("linked");
    QCOMPARE(s.server.spools[0].tags, std::vector<std::string>{Uid});
    QCOMPARE(s.server.calls(), "GET /api/v1/info, POST /api/v1/spool/17/tag");
    QCOMPARE(s.device->session.view().state, State::Done); // still the result
    QVERIFY(s.tap(plain("OK")));
    QCOMPARE(s.ui->page(), Page::Spool);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    s.net();
    QVERIFY(showsText(linked));
    shot("spool-linked");
    // Once more, the tag is lifted at once
    QVERIFY(s.tap(write));
    QVERIFY(s.tap(plain("OpenSpool")));
    s.tap(160, 440);
    QVERIFY(s.device->until(State::Done));
    s.device->noTag();
    s.device->run(1000);
    s.show();
    s.net();
    QCOMPARE(s.server.spools[0].tags, std::vector<std::string>{Uid});
    QVERIFY(s.tap(plain("OK")));
    QCOMPARE(s.ui->page(), Page::Spool);
    QVERIFY(!showsText(linked));
    // NFC-V: only one kind fits
    const std::shared_ptr<fake::TagV> slix = fake::slix2Genuine();
    FakeReaderV reader({slix});
    s.device->place(&reader);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    s.net();
    QVERIFY(s.tap(write));
    QCOMPARE(s.ui->page(), Page::Form);
    QVERIFY(s.shows("OpenPrintTag") && showsText(line));
    shot("form-openprinttag");
    writeForm(&s);
    s.net();
    shot("linked-openprinttag");
    QCOMPARE(s.server.spools[0].tags.size(), size_t(2));
}

void TestDeviceUi::spoolFormats_data()
{
    QTest::addColumn<QByteArray>("reader");
    QTest::addColumn<bool>("tiger");
    QTest::addColumn<int>("hidden");
    QTest::addColumn<QString>("tag");
    QTest::addColumn<QStringList>("formats");
    namespace mode = osd::ui::mode;
    const QByteArray all = EveryMode, nfcA = Rc522;
    const QString o = u"OpenSpool"_s, t = u"TigerTag"_s, p = u"OpenPrintTag"_s;
    QTest::newRow("no tag") << all << true << 0 << QString() << QStringList{o, t, p};
    QTest::newRow("no tag, NFC-A reader") << nfcA << true << 0 << QString() << QStringList{o, t};
    QTest::newRow("no tag, no TigerTag") << nfcA << false << 0 << QString() << QStringList{o};
    QTest::newRow("NTAG") << all << true << 0 << u"ntag"_s << QStringList{o, t};
    QTest::newRow("NTAG, only TigerTag") << all << true << int(mode::OpenSpool) << u"ntag"_s << QStringList{t};
    QTest::newRow("NTAG, only OpenPrintTag") << all << true << int(mode::OpenSpool | mode::TigerTag) << u"ntag"_s << QStringList();
    QTest::newRow("Classic") << all << true << 0 << u"classic"_s << QStringList{o};
    QTest::newRow("Classic, only TigerTag") << all << true << int(mode::OpenSpool) << u"classic"_s << QStringList();
    QTest::newRow("NFC-V") << all << true << 0 << u"slix"_s << QStringList{p};
    QTest::newRow("NFC-V, no OpenPrintTag") << all << true << int(mode::OpenPrintTag) << u"slix"_s << QStringList();
}

void TestDeviceUi::spoolFormats()
{
    QFETCH(QByteArray, reader);
    QFETCH(bool, tiger);
    QFETCH(int, hidden);
    QFETCH(QString, tag);
    QFETCH(QStringList, formats);
    Screens s(Language::English, reader.constData(), false, true, osd::FirmwareNote::None, tiger, std::uint32_t(hidden));
    oneSpool(&s);
    FakeNtag ntag(u"NTAG215"_s);
    FakeClassic classic(64);
    FakeReaderV slix({fake::slix2Genuine()});
    if (tag == "ntag"_L1)
        s.device->place(&ntag);
    else if (tag == "classic"_L1)
        s.device->place(&classic);
    else if (tag == "slix"_L1)
        s.device->place(&slix);
    QVERIFY(s.until([&] { return s.device->session.view().tag == (tag.isEmpty() ? Tag::None : Tag::Present); }));
    openSpool(&s);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Write")));
    QCOMPARE(s.ui->page(), formats.isEmpty() ? Page::Spool : formats.size() == 1 ? Page::Form : Page::WriteSpool);
    if (formats.isEmpty())
        return;
    for (const char *name : {"OpenSpool", "TigerTag", "OpenPrintTag"})
        QCOMPARE(s.shows(name), formats.contains(QLatin1StringView(name)));
}

// The tag is written, only linking fails
void TestDeviceUi::spoolWriteNotLinked()
{
    Screens s(Language::English, Rc522, false, true);
    oneSpool(&s);
    s.server.spools[1].tags = {Uid};
    FakeNtag tag(u"NTAG215"_s);
    tag.uid = QString::fromUtf8(Uid);
    const osc::Text write = OSC_TR("OsdUi", "Write"), back = OSC_TR("OsdUi", "Back"), again = OSC_TR("OsdUi", "Try again");
    const auto written = [&] {
        placed(&s, &tag);
        openSpool(&s);
        QVERIFY(s.tap(write));
        const int before = tag.writes;
        writeForm(&s);
        QVERIFY(tag.writes > before);
        s.net();
    };
    // Linked elsewhere: asks, "No" leaves it
    written();
    QCOMPARE(s.spoolman->view().question.id, "spoolman-move");
    QVERIFY(s.shows("Move tag"));
    check(u"write-move-en"_s);
    QVERIFY(s.tap(OSC_TR("OsdUi", "No")));
    QVERIFY(s.shows("Done") && s.shows("Tag not linked to spool #17.") && s.shows("OpenSpool written and verified."));
    check(u"write-not-moved-en"_s);
    QVERIFY(s.tap(plain("OK")));
    QCOMPARE(s.ui->page(), Page::Spool);
    QCOMPARE(s.server.spools[1].tags.size(), size_t(1));
    // Moved
    written();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Yes")));
    s.net();
    QVERIFY(s.shows("Tag linked to spool #17."));
    QVERIFY(s.server.spools[1].tags.empty() && s.server.spools[0].tags.size() == 1);
    QVERIFY(s.tap(plain("OK")));
    // Laid on after the page: looked up now
    s.device->noTag();
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::None; }));
    s.server.spools[0].tags.clear();
    s.server.spools[1].tags = {Uid};
    openSpool(&s);
    QVERIFY(s.shows("no tag"));
    QVERIFY(s.tap(write));
    s.device->place(&tag);
    writeForm(&s);
    s.device->run(3000);
    s.net();
    QVERIFY(s.tap(OSC_TR("OsdUi", "No")));
    QVERIFY(s.tap(plain("OK")));
    QCOMPARE(s.ui->page(), Page::Spool);
    s.net();
    QVERIFY(s.shows("spool #5"));
    s.server.spools[1].tags.clear();
    // The server fails, then answers
    s.server.spools[0].tags.clear();
    placed(&s, &tag);
    openSpool(&s);
    QVERIFY(s.tap(write));
    s.server.failAt = 2;
    writeForm(&s);
    s.net();
    QVERIFY(s.shows("Not linked") && s.shows("OpenSpool written and verified.") && s.contains("HTTP 500"));
    check(u"write-link-failed-en"_s);
    const int writes = tag.writes;
    QVERIFY(s.tap(again));
    s.net();
    QVERIFY(s.shows("Tag linked to spool #17."));
    QCOMPARE(tag.writes, writes);
    QVERIFY(s.tap(plain("OK")));
    // Offline, then back to the spool
    s.server.spools[0].tags.clear();
    openSpool(&s);
    QVERIFY(s.tap(write));
    s.spoolman->tick(false, 0);
    writeForm(&s);
    s.net(false);
    QVERIFY(s.shows("Not linked"));
    QVERIFY(s.tap(back));
    QCOMPARE(s.ui->page(), Page::Spool);
    QCOMPARE(s.device->session.view().state, State::None);
    QVERIFY(s.server.spools[0].tags.empty());
    // Next tag laid meanwhile: links the first
    s.net();
    openSpool(&s);
    QVERIFY(s.tap(write));
    s.server.failAt = 2;
    writeForm(&s);
    s.net();
    QVERIFY(s.shows("Not linked"));
    s.device->run(2000);
    FakeNtag next(u"NTAG215"_s);
    next.uid = u"04AABBCCDDEE80"_s;
    s.device->place(&next);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    QCOMPARE(s.ui->page(), Page::SpoolmanResult);
    QVERIFY(s.tap(again));
    s.net();
    QCOMPARE(s.server.spools[0].tags, std::vector<std::string>{Uid});
    QCOMPARE(next.writes, 0);
}

// No link once the data is another's
void TestDeviceUi::spoolWriteUnbound()
{
    Screens s(Language::English, Rc522, false, true);
    oneSpool(&s);
    const osc::Text write = OSC_TR("OsdUi", "Write");
    const char *line = "Will be linked to spool #17";
    FakeNtag tag(u"NTAG215"_s);
    tag.uid = QString::fromUtf8(Uid);
    placed(&s, &tag);
    // A changed value is still the same spool
    openSpool(&s);
    QVERIFY(s.tap(write));
    s.ui->open(Page::Weight);
    s.show();
    QVERIFY(tapText(&s, "1000 g"));
    QVERIFY(s.shows(line));
    // Another filament is not
    pickJadeWhite(&s);
    QVERIFY(!s.shows(line));
    s.server.calls();
    writeForm(&s);
    s.net();
    QVERIFY(s.server.calls().find("POST /api/v1/spool/") == std::string::npos);
    QVERIFY(s.shows("Next tag"));
    QVERIFY(s.tap(plain("OK")));
    // Nor the same form from its tile
    openSpool(&s);
    QVERIFY(s.tap(write));
    QVERIFY(s.shows(line));
    s.ui->open(Page::Start);
    s.show();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Write OpenSpool")));
    QVERIFY(s.contains("Chalky Blue") && !s.shows(line));
    // Another server has other spools
    openSpool(&s);
    QVERIFY(s.tap(write));
    storeServer(&s, {}, {}, "http://10.0.0.7:7912");
    s.ui->open(Page::Form);
    s.show();
    QVERIFY(!s.shows(line));
    // A tag that is reset instead stays empty
    storeServer(&s);
    s.net();
    openSpool(&s);
    FakeClassic classic(64);
    int left = 2; // lost while writing
    s.device->tag = [&](const QJsonObject &o) {
        return o.value(u"cmd"_s) == "mfcwrite"_L1 && left-- <= 0 ? error("tag_lost") : classic.handle(o);
    };
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    s.net();
    QVERIFY(s.tap(write));
    QVERIFY(s.shows(line));
    s.server.calls();
    s.tap(160, 440);
    QVERIFY(s.until([&] { return s.device->session.view().state == State::Failed; }));
    s.device->place(&classic);
    QVERIFY(s.tap(osc::tagreset::Flow::title()));
    QVERIFY(s.until([&] { return s.device->session.view().state == State::Ask; }));
    s.tap(160, 368);
    QVERIFY(s.until([&] { return s.device->session.view().state == State::Done; }));
    s.net();
    QVERIFY(s.server.calls().find("POST /api/v1/spool/") == std::string::npos);
    // The form is still there for it
    QVERIFY(s.tap(plain("OK")));
    QCOMPARE(s.ui->page(), Page::Form);
    QVERIFY(s.shows(line));
    writeForm(&s);
    s.net();
    QVERIFY(s.server.calls().find("POST /api/v1/spool/") != std::string::npos);
}

// Protection chosen for one spool only
void TestDeviceUi::spoolWriteUnprotected()
{
    Screens s(Language::English, Rc522, false, true);
    oneSpool(&s);
    openSpool(&s);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Write")));
    s.ui->open(Page::Protection);
    s.show();
    QVERIFY(s.tap(OSC_TR("NtagProtectionBox", "Lock permanently (can never be changed again)")));
    QCOMPARE(s.ui->page(), Page::Form);
    QVERIFY(s.shows("permanent"));
    openSpool(&s); // not by the form's arrow
    QVERIFY(s.tap(OSC_TR("OsdUi", "Write")));
    QCOMPARE(s.ui->page(), Page::Form);
    QVERIFY(!s.shows("permanent"));
    // Written and linked, then the tile
    s.ui->open(Page::Protection);
    s.show();
    QVERIFY(s.tap(OSC_TR("NtagProtectionBox", "Lock permanently (can never be changed again)")));
    FakeNtag tag(u"NTAG215"_s);
    s.device->place(&tag);
    s.tap(160, 440);
    QVERIFY(s.until([&] { return s.device->session.view().question.id == "lock-permanent"; }));
    s.show();
    s.tap(160, 300); // the check mark
    s.tap(160, 368);
    QVERIFY(s.until([&] { return s.device->session.view().state == State::Done; }));
    s.net();
    QVERIFY(s.tap(plain("OK")));
    QCOMPARE(s.ui->page(), Page::Spool);
    s.ui->open(Page::Start);
    s.show();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Write OpenSpool")));
    QCOMPARE(s.ui->page(), Page::Form);
    QVERIFY(!s.shows("permanent"));
}

// Its buttons fit the tag laid on now
void TestDeviceUi::spoolPageFollowsTag()
{
    namespace mode = osd::ui::mode;
    Screens s(Language::English, EveryMode, false, true, osd::FirmwareNote::None, true, std::uint32_t(mode::OpenSpool));
    oneSpool(&s);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::None; }));
    openSpool(&s);
    const auto writable = [] {
        for (lv_obj_t *l : Screens::labels()) {
            if (Screens::text(l) == "Write"_L1)
                return lv_obj_is_clickable(lv_obj_get_parent(l));
        }
        return false;
    };
    QVERIFY(writable());
    const auto place = [&](auto *tag) {
        s.device->place(tag);
        QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Checking; }));
        s.net(); // looked up before its kind is known
        QVERIFY(s.until([&] { return s.device->session.view().card.uid == tag->uid.toStdString(); }));
        s.show();
    };
    FakeClassic classic(64);
    place(&classic);
    QCOMPARE(s.ui->page(), Page::Spool);
    QVERIFY(!writable());
    FakeNtag ntag(u"NTAG215"_s);
    place(&ntag);
    QVERIFY(writable());
    // The choice, too
    Screens all(Language::English, EveryMode, false, true, osd::FirmwareNote::None, true);
    oneSpool(&all);
    all.device->place(&ntag);
    QVERIFY(all.until([&] { return all.device->session.view().tag == Tag::Present; }));
    openSpool(&all);
    QVERIFY(all.tap(OSC_TR("OsdUi", "Write")));
    QVERIFY(all.shows("OpenSpool") && all.shows("TigerTag") && !all.shows("OpenPrintTag"));
    FakeReaderV slix({fake::slix2Genuine()});
    all.device->place(&slix);
    QVERIFY(all.until([&] { return all.device->session.view().uid.rfind("E0", 0) == 0; }));
    QVERIFY(all.until([&] { return all.device->session.view().tag == Tag::Present; }));
    all.net();
    QCOMPARE(all.ui->page(), Page::WriteSpool);
    QVERIFY(!all.shows("OpenSpool") && !all.shows("TigerTag") && all.shows("OpenPrintTag"));
}

// The tag is not looked up meanwhile
void TestDeviceUi::spoolWeighNoSearch()
{
    Screens s(Language::English, Rc522, false, true);
    oneSpool(&s);
    openSpool(&s);
    s.ui->open(Page::Start);
    s.show();
    s.server.silent = true;
    QVERIFY(tapText(&s, "Spoolman")); // the last list, a new one loads
    s.net();
    QVERIFY(tapStart(&s, "#17 ·"));
    FakeNtag tag(u"NTAG215"_s);
    s.device->place(&tag);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Weigh")));
    QVERIFY(s.type(u"300"_s));
    s.server.silent = false;
    QVERIFY(s.key(u"OK"_s));
    s.net();
    s.net();
    QCOMPARE(s.ui->page(), Page::SpoolmanResult);
    QVERIFY(s.shows("Done") && s.contains("g left."));
    QVERIFY(s.tap(plain("OK")));
    QCOMPARE(s.ui->page(), Page::Spool);
    s.net();
    QVERIFY(s.shows("not linked")); // but now
}

void TestDeviceUi::spoolWeigh_data()
{
    screens_data();
}

void TestDeviceUi::spoolWeigh()
{
    QFETCH(Language, language);
    const QString suffix = u"-"_s + QString::fromUtf8(QTest::currentDataTag());
    const auto shot = [&](const char *name) { check(u"weigh-"_s + QString::fromUtf8(name) + suffix); };
    const osc::Text weigh = OSC_TR("OsdUi", "Weigh"), empty = OSC_TR("OsdUi", "Empty spool");
    Screens s(language, Rc522, false, true);
    oneSpool(&s);
    openSpool(&s);
    QVERIFY(s.tap(weigh));
    QCOMPARE(s.ui->page(), Page::Weigh);
    QVERIFY(s.shows("193 g") && showsText(OSC_TR("OsdUi", "Remaining so far: %1 g").arg(640)));
    shot("start");
    QVERIFY(s.type(u"100"_s));
    QVERIFY(showsText(OSC_TR("SpoolmanLink", "Lighter than the empty spool")));
    shot("lighter");
    s.server.calls();
    QVERIFY(s.key(u"OK"_s)); // is off
    s.net();
    QCOMPARE(s.ui->page(), Page::Weigh);
    QCOMPARE(s.server.calls(), "");
    for (int i = 0; i < 3; ++i)
        QVERIFY(s.key(QString::fromUtf8(LV_SYMBOL_BACKSPACE)));
    QVERIFY(s.type(u"408"_s));
    QVERIFY(showsText(OSC_TR("OsdUi", "Remaining: %1 g, before %2 g").arg(215).arg(640)));
    shot("typed");
    // Another reel, the number stays
    QVERIFY(s.tap(empty));
    QCOMPARE(s.ui->page(), Page::EmptySpool);
    shot("reel");
    s.tap(28, 56);
    QVERIFY(s.shows("408") && s.shows("193 g"));
    QVERIFY(s.tap(empty));
    QVERIFY(s.type(u"250"_s));
    QVERIFY(s.key(u"OK"_s));
    QVERIFY(s.shows("408") && s.shows("250 g"));
    QVERIFY(showsText(OSC_TR("OsdUi", "Remaining: %1 g, before %2 g").arg(158).arg(640)));
    s.server.measured = 158;
    s.server.silent = true;
    QVERIFY(s.key(u"OK"_s));
    s.net();
    shot("saving");
    s.server.silent = false;
    s.net();
    shot("done");
    QCOMPARE(s.server.bodies, (std::vector<std::string>{"{\"spool_weight\":250}", "{\"weight\":408}"}));
    QVERIFY(s.tap(plain("OK")));
    QCOMPARE(s.ui->page(), Page::Spool);
    QVERIFY(showsText(OSC_TR("OsdUi", "%1 of %2 g").arg(158).arg(1000)));
    // Kept for the next time
    QVERIFY(s.tap(weigh));
    QVERIFY(s.shows("250 g") && !s.shows("408"));
}

void TestDeviceUi::spoolWeighValues_data()
{
    QTest::addColumn<QString>("reel"); // typed; empty: known, 193 g
    QTest::addColumn<QString>("scale");
    QTest::addColumn<QString>("sent"); // empty: not possible
    QTest::newRow("reel unknown") << u"200"_s << u"408"_s << u"{\"spool_weight\":200}{\"weight\":408}"_s;
    QTest::newRow("no reel") << u"0"_s << u"408"_s << u"{\"initial_weight\":1000,\"remaining_weight\":408,\"spool_weight\":0}"_s;
    QTest::newRow("as light as the reel") << QString() << u"193"_s << u"{\"weight\":193}"_s;
    QTest::newRow("one gram less") << QString() << u"192"_s << QString();
    QTest::newRow("zero") << QString() << u"0"_s << QString();
    QTest::newRow("nothing") << QString() << QString() << QString();
    QTest::newRow("leading zeros") << QString() << u"00408"_s << u"{\"weight\":408}"_s;
    QTest::newRow("five digits at most") << QString() << u"123456"_s << u"{\"weight\":12345}"_s;
}

void TestDeviceUi::spoolWeighValues()
{
    QFETCH(QString, reel);
    QFETCH(QString, scale);
    QFETCH(QString, sent);
    Screens s(Language::English, Rc522, false, true);
    reel.isEmpty() ? oneSpool(&s) : oneSpool(&s, {});
    openSpool(&s);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Weigh")));
    if (!reel.isEmpty()) { // asked for first
        QCOMPARE(s.ui->page(), Page::EmptySpool);
        QVERIFY(s.key(u"OK"_s)); // is off
        QCOMPARE(s.ui->page(), Page::EmptySpool);
        s.tap(28, 56);
        QCOMPARE(s.ui->page(), Page::Spool);
        QVERIFY(s.tap(OSC_TR("OsdUi", "Weigh")));
        QVERIFY(s.type(reel));
        QVERIFY(s.key(u"OK"_s));
    }
    QCOMPARE(s.ui->page(), Page::Weigh);
    QVERIFY(s.type(scale));
    QVERIFY(s.key(u"OK"_s));
    s.net();
    QCOMPARE(s.ui->page(), sent.isEmpty() ? Page::Weigh : Page::SpoolmanResult);
    QString bodies;
    for (const std::string &body : s.server.bodies)
        bodies += QString::fromStdString(body);
    QCOMPARE(bodies, sent);
}

void TestDeviceUi::spoolWeighFails()
{
    Screens s(Language::English, Rc522, false, true);
    oneSpool(&s);
    openSpool(&s);
    const auto weigh = [&] {
        QVERIFY(s.tap(OSC_TR("OsdUi", "Weigh")));
        QVERIFY(s.type(u"408"_s));
        s.server.failAt = 1;
        QVERIFY(s.key(u"OK"_s));
        s.net();
        QVERIFY(s.shows("Not done") && s.contains("HTTP 500"));
    };
    weigh();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Back")));
    s.net();
    QCOMPARE(s.ui->page(), Page::Spool);
    QVERIFY(s.shows("640 of 1000 g"));
    weigh();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Try again")));
    s.net();
    QVERIFY(s.shows("Done"));
    QVERIFY(s.tap(plain("OK")));
    QVERIFY(s.shows("215 of 1000 g"));
    // Saved in part: the list is loaded again
    s.server.spools[0].rest.replace(s.server.spools[0].rest.find("193"), 3, "250");
    s.server.calls();
    weigh();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Back")));
    s.net();
    QVERIFY(s.server.calls().find("GET /api/v1/spool") != std::string::npos);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Weigh")));
    QVERIFY(s.shows("250 g"));
    // While the list is still loading: loaded afterwards
    s.ui->open(Page::Start);
    s.show();
    s.server.silent = true;
    QVERIFY(tapText(&s, "Spoolman"));
    s.net();
    QVERIFY(tapStart(&s, "#17 ·"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Weigh")));
    QVERIFY(s.type(u"300"_s));
    QVERIFY(s.key(u"OK"_s));
    s.server.silent = false;
    s.net();
    QVERIFY(s.shows("Done"));
    s.server.calls();
    QVERIFY(s.tap(plain("OK")));
    s.net();
    QVERIFY(s.server.calls().find("GET /api/v1/spool") != std::string::npos);
    QCOMPARE(s.ui->page(), Page::Spool);
}

void TestDeviceUi::spoolEmpty_data()
{
    screens_data();
}

void TestDeviceUi::spoolEmpty()
{
    QFETCH(Language, language);
    const QString suffix = u"-"_s + QString::fromUtf8(QTest::currentDataTag());
    const auto shot = [&](const char *name) { check(u"empty-"_s + QString::fromUtf8(name) + suffix); };
    const osc::Text empty = OSC_TR("OsdUi", "Spool empty"), yes = OSC_TR("SpoolmanLink", "Spool is empty");
    Screens s(language, Rc522, false, true);
    oneSpool(&s);
    s.server.spools[0].tags = {Uid, "04AABBCCDDEE80"};
    openSpool(&s);
    s.server.calls();
    QVERIFY(s.tap(empty));
    shot("question");
    QVERIFY(s.tap(OSC_TR("OsdUi", "Cancel")));
    s.net();
    QCOMPARE(s.ui->page(), Page::Spool);
    QCOMPARE(s.server.calls(), "");
    QVERIFY(s.tap(empty));
    QVERIFY(s.tap(yes));
    s.net();
    shot("done");
    QVERIFY(s.server.spools[0].archived && s.server.spools[0].tags.empty());
    QCOMPARE(s.server.bodies.size(), size_t(1));
    QVERIFY(s.server.bodies[0].find("\"used_weight\":1000") != std::string::npos);
    // No longer in the list
    QVERIFY(s.tap(plain("OK")));
    s.net();
    QCOMPARE(s.ui->page(), Page::Spools);
    QVERIFY(!s.contains("Prusament PETG") && s.contains("Acme PLA"));
    // Not twice
    QVERIFY(s.tap(OSC_TR("OsdUi", "Archived spools, too")));
    s.net();
    QVERIFY(tapStart(&s, "#17 ·"));
    shot("archived");
    QVERIFY(s.tap(empty));
    QCOMPARE(s.ui->page(), Page::Spool);
}

void TestDeviceUi::spoolmanCardInserted()
{
    Screens s(Language::English, Rc522, false, true);
    fillServer(&s.server);
    storeServer(&s, "hans", "Blau-Wal 7");
    s.card.state = osd::Storage::State::NoCard;
    s.spoolman->begin(); // as after a restart
    s.ui->open(Page::Settings);
    s.show();
    QVERIFY(tapText(&s, "Spoolman"));
    QVERIFY(s.contains("Insert the card") && !s.contains("until the next start"));
    s.tap(28, 56);
    s.card.state = osd::Storage::State::Ready;
    QVERIFY(tapText(&s, "Spoolman"));
    QVERIFY(s.shows("spoolman.local:7912") && s.shows("hans"));
    QVERIFY(s.shows("Forget server"));
}

// Shown before anything is written
void TestDeviceUi::spoolmanForm()
{
    Screens s(Language::English, Rc522, false, true);
    fillServer(&s.server);
    storeServer(&s);
    s.net();
    QVERIFY(tapText(&s, "Spoolman"));
    s.net();
    QVERIFY(tapStart(&s, "#12 ·"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Write")));
    check(u"spoolman-form-en"_s, true);
    QVERIFY(s.contains("Manufacturer with a") && s.contains("240 °C"));
    // Back to its spool, to link the tag
    s.tap(28, 56);
    QCOMPARE(s.ui->page(), Page::Spool);
    QVERIFY(s.shows("#12"));
    // From the tile back to the start
    s.ui->open(Page::Start);
    s.show();
    s.ui->openForm(osd::ui::Ui::Format::OpenSpool);
    s.show();
    s.tap(28, 56);
    QCOMPARE(s.ui->page(), Page::Start);
    // A spool without a brand
    s.ui->open(Page::Spools);
    s.show();
    QVERIFY(tapStart(&s, "#31 ·"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Write")));
    check(u"spoolman-form-no-maker-en"_s);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Brand")));
    QVERIFY(s.type(u"Kel"_s));
    QVERIFY(s.key(u"OK"_s));
    QVERIFY(s.shows("Kel"));
    // Back keeps the name
    QVERIFY(s.tap(OSC_TR("OsdUi", "Brand")));
    s.tap(28, 56);
    QVERIFY(s.shows("Kel"));
}

// Picked while the list is loading
void TestDeviceUi::restArrivesLate()
{
    Screens s(Language::English, Pn5180, false, true);
    const auto rest = [&s](int grams) {
        s.server.spools = {{7, R"("name":"Jade White","material":"PLA Basic","color_hex":"FFFFFF","weight":1000,)"
                               R"("vendor":{"name":"Bambu Lab"},"settings_extruder_temp":220,"diameter":1.75)", false, {},
                            R"("remaining_weight":)" + std::to_string(grams)}};
    };
    rest(812);
    storeServer(&s);
    s.net();
    const std::shared_ptr<fake::TagV> tag = fake::slix2Genuine();
    FakeReaderV reader({tag});
    s.device->place(&reader);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    const auto form = [&] {
        s.server.silent = true;
        s.ui->open(Page::Start);
        s.show();
        QVERIFY(tapText(&s, "Spoolman"));
        s.net();
        QVERIFY(tapStart(&s, "#7 ·"));
        QVERIFY(s.tap(OSC_TR("OsdUi", "Write")));
        QVERIFY(s.tap(plain("OpenPrintTag")));
    };
    QVERIFY(tapText(&s, "Spoolman"));
    s.net();
    rest(640);
    form();
    QVERIFY(s.shows("812 of 1000 g"));
    s.server.silent = false;
    s.net();
    QCOMPARE(s.ui->page(), Page::Form);
    QVERIFY(s.shows("640 of 1000 g"));
    // Chosen by hand: stays
    rest(500);
    form();
    s.ui->open(Page::Weight);
    s.show();
    QVERIFY(tapText(&s, "1000 g"));
    s.server.silent = false;
    s.net();
    QVERIFY(s.shows("1000 g") && !s.contains(" of 1000 g"));
    // Not unlinked: the stopped list is loaded again
    s.server.spools[0].tags = {s.device->session.view().uid};
    s.ui->open(Page::Start);
    s.show();
    QVERIFY(tapText(&s, "Spoolman"));
    s.net();
    rest(400);
    s.server.silent = true;
    s.tap(28, 56);
    openSpools(&s);
    s.net();
    QVERIFY(tapStart(&s, "#7 ·"));
    s.server.calls();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Unlink")));
    s.server.silent = false;
    QVERIFY(s.tap(OSC_TR("OsdUi", "No")));
    s.net();
    QVERIFY(s.server.calls().find("GET /api/v1/spool") != std::string::npos);
    QCOMPARE(s.ui->page(), Page::Spool);
    QVERIFY(s.shows("400 of 1000 g"));
}

// No search behind the result
void TestDeviceUi::linkWhileLoading()
{
    Screens s(Language::English, Rc522, false, true);
    fillServer(&s.server);
    storeServer(&s);
    s.net();
    QVERIFY(tapText(&s, "Spoolman"));
    s.net();
    s.tap(28, 56);
    s.server.spools[2].tags = {Uid}; // linked meanwhile
    s.server.silent = true;
    FakeNtag tag(u"NTAG215"_s);
    tag.uid = QString::fromUtf8(Uid);
    s.device->place(&tag);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    QVERIFY(tapText(&s, "Spoolman"));
    s.net();
    QVERIFY(tapStart(&s, "#7 ·"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Link")));
    s.server.silent = false;
    s.net();
    QCOMPARE(s.ui->page(), Page::SpoolmanResult);
    QCOMPARE(s.spoolman->view().question.id, "spoolman-move");
    s.spoolman->tick(true, 1);
    s.spoolman->tick(true, 1000000);
    s.show();
    QCOMPARE(s.ui->page(), Page::Spool);
    s.net();
    QVERIFY(s.shows("Link") && s.shows("spool #31"));
    QCOMPARE(s.server.spools[0].tags.size(), size_t(0));
}

void TestDeviceUi::usedSpool_data()
{
    wifiScreens_data();
}

// The rest in form, tag and choice
void TestDeviceUi::usedSpool()
{
    QFETCH(Language, language);
    const QString suffix = u"-"_s + QString::fromUtf8(QTest::currentDataTag());
    const bool en = language == Language::English;
    const char *left = en ? "215 of 1000 g" : "215 von 1000 g";
    Screens s(language, Pn5180, false, true, osd::FirmwareNote::None, true);
    s.server.spools = {{7, R"("name":"Jade White","material":"PLA Basic","color_hex":"FFFFFF","weight":1000,"density":1.24,)"
                           R"("vendor":{"name":"Bambu Lab"},"settings_extruder_temp":220,"diameter":1.75)", false, {},
                        R"("remaining_weight":214.6)"}};
    storeServer(&s);
    s.net();
    const std::shared_ptr<fake::TagV> tag = fake::slix2Genuine();
    FakeReaderV reader({tag});
    s.device->place(&reader);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    QVERIFY(tapText(&s, "Spoolman"));
    s.net();
    QVERIFY(tapStart(&s, "#7 ·"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Write")));
    QCOMPARE(s.ui->page(), Page::Form);
    lv_obj_t *weight = s.find(QString::fromUtf8(left));
    QVERIFY(weight);
    lv_obj_scroll_to_view_recursive(weight, LV_ANIM_OFF);
    check(u"used-openprinttag"_s + suffix);
    s.tap(160, 440);
    QVERIFY(s.until([&] { return s.device->session.view().state == State::Done; }));
    s.net();
    QVERIFY(s.tap(plain("OK")));
    s.ui->open(Page::Start);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    QVERIFY(s.contains(left));
    check(u"used-start"_s + suffix);
    s.ui->open(Page::Tag);
    s.show();
    QVERIFY(s.shows(left));
    check(u"used-tag"_s + suffix);
    // The same filament for TigerTag
    s.ui->openForm(osd::ui::Ui::Format::TigerTag);
    s.show();
    QVERIFY(s.shows(left));
    check(u"used-tigertag"_s + suffix);
    // OpenSpool has no field for it
    s.ui->openForm(osd::ui::Ui::Format::OpenSpool);
    s.show();
    QVERIFY(s.shows("1000 g") && !s.shows(left));
    // A chosen weight is a full spool
    s.ui->open(Page::Weight);
    s.show();
    QVERIFY(tapText(&s, "1000 g"));
    s.ui->openForm(osd::ui::Ui::Format::OpenPrintTag);
    s.show();
    QVERIFY(s.shows("1000 g") && !s.shows(left));
}

void TestDeviceUi::spoolmanWithoutCard()
{
    Screens s(Language::English, Rc522, false, true);
    fillServer(&s.server);
    storeServer(&s, "hans", "Blau-Wal 7");
    s.card.state = osd::Storage::State::NoCard;
    s.spoolman->begin(); // as after a restart
    s.net();
    QVERIFY(tapText(&s, "Spoolman"));
    QVERIFY(s.contains("microSD"));
    s.card.state = osd::Storage::State::Ready;
    QVERIFY(s.tap(OSC_TR("OsdUi", "Try again")));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Yes")));
    s.net();
    QVERIFY(spoolRows() == 3);
    QCOMPARE(s.server.password, "Blau-Wal 7");
}

void TestDeviceUi::spoolmanOffline()
{
    Screens s(Language::English, Rc522, false, true);
    fillServer(&s.server);
    storeServer(&s);
    s.net(false);
    QVERIFY(tapText(&s, "Spoolman"));
    s.net(false);
    QVERIFY(s.shows("No connection"));
    QCOMPARE(s.server.calls(), "");
    s.net();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Try again")));
    s.net();
    QVERIFY(spoolRows() == 3);
    // Back while it loads: no reply any more
    s.server.silent = true;
    s.tap(292, 56);
    s.net();
    s.tap(28, 56);
    QCOMPARE(s.server.abandoned, 1);
    s.server.silent = false;
    s.net();
    QCOMPARE(s.ui->page(), Page::Start);
}

// ---- The tag's spool on the start screen

namespace {

// In its color
bool isGreen(const QString &text)
{
    lv_obj_t *label = Screens::find(text);
    return label
        && lv_color_eq(lv_obj_get_style_text_color(label, LV_PART_MAIN), lv_color_hex(osd::ui::color::GoodLight));
}

QString rendered(const osc::Text &text)
{
    return QString::fromStdString(osd::texts::render(text));
}

} // namespace

void TestDeviceUi::spoolTile_data()
{
    QTest::addColumn<Language>("language");
    QTest::addColumn<int>("id");
    QTest::addColumn<QString>("kind"); // of the owner, empty: none
    QTest::addColumn<QString>("rest"); // more JSON
    QTest::addColumn<QString>("text");
    for (const Language language : {Language::English, Language::German}) {
        osd::texts::setLanguage(language);
        const char *code = language == Language::German ? "de" : "en";
        const auto row = [&](const char *name, int id, const char *kind, const char *rest, const QString &text) {
            QTest::addRow("%s-%s", name, code) << language << id << QString::fromUtf8(kind) << QString::fromUtf8(rest)
                                               << text;
        };
        row("rest", 17, "spool", "\"remaining_weight\":214.6", u"#17 · 215 g"_s);
        row("long", 1234, "spool", "\"remaining_weight\":1000", u"#1234 · 1000 g"_s);
        row("nothing-left", 17, "spool", "\"remaining_weight\":0", u"#17 · 0 g"_s);
        row("unknown", 42, "spool", "", u"#42"_s);
        row("archived", 1234, "archived", "\"remaining_weight\":0",
            u"#1234 · "_s + rendered(OSC_TR("OsdUi", "archived")));
        row("filament", 1234, "filament", "", rendered(OSC_TR("OsdUi", "filament %1").arg("#1234")));
        row("not-linked", 17, "", "", rendered(OSC_TR("OsdUi", "not linked")));
    }
    osd::texts::setLanguage(Language::English);
}

void TestDeviceUi::spoolTile()
{
    QFETCH(Language, language);
    QFETCH(int, id);
    QFETCH(QString, kind);
    QFETCH(QString, rest);
    QFETCH(QString, text);
    // On two and on three rows of tiles
    for (const char *reader : {Rc522, EveryMode}) {
        Screens s(language, reader, false, true, osd::FirmwareNote::None, reader == EveryMode);
        s.server.spools = {{id, R"("name":"Blue","material":"PLA")", kind == "archived"_L1, {}, rest.toStdString()}};
        s.server.filaments = {{id, R"("name":"Blue","material":"PLA")", false, {}, {}}};
        if (!kind.isEmpty())
            (kind == "filament"_L1 ? s.server.filaments : s.server.spools)[0].tags = {Uid};
        storeServer(&s);
        s.net();
        QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::None; }));
        s.net();
        QCOMPARE(s.server.calls(), "");
        QVERIFY(!s.shows("not set up") && !s.find(text));
        FakeNtag tag(u"NTAG215"_s);
        tag.uid = QString::fromUtf8(Uid);
        s.device->place(&tag);
        QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
        QVERIFY(!s.find(text));
        s.net();
        QCOMPARE(s.server.calls(), "POST /api/v1/tag/scan");
        QVERIFY2(s.find(text), qPrintable(text));
        QCOMPARE(isGreen(text), kind == "spool"_L1);
        const QString tiles = reader == EveryMode ? u"-6"_s : u"-4"_s;
        check(u"start-spool-"_s + QString::fromUtf8(QTest::currentDataTag()) + tiles);
        // A linked spool, else the list
        QVERIFY(tapText(&s, "Spoolman"));
        const bool opens = kind == "spool"_L1 || kind == "archived"_L1;
        QCOMPARE(s.ui->page(), opens ? Page::Spool : Page::Spools);
        s.net();
        if (opens)
            QVERIFY(s.find(u'#' + QString::number(id)));
    }
}

// One request per tag
void TestDeviceUi::spoolTileAsks()
{
    Screens s(Language::English, Rc522, false, true);
    fillServer(&s.server);
    s.server.spools[0].tags = {Uid};
    storeServer(&s);
    s.net();
    FakeNtag tag(u"NTAG215"_s), other(u"NTAG215"_s);
    tag.uid = QString::fromUtf8(Uid);
    other.uid = u"04AABBCCDDEE80"_s;
    const auto present = [&](FakeNtag *next) {
        s.device->place(next);
        QVERIFY(s.until([&] {
            const osd::View &view = s.device->session.view();
            return view.tag == Tag::Present && view.card.uid == next->uid.toStdString();
        }));
    };
    const std::string asked = "POST /api/v1/tag/scan";
    // Nothing is drawn again while it waits
    s.server.silent = true;
    present(&tag);
    lv_obj_t *drawn = s.find(u"Spoolman"_s);
    s.net();
    QVERIFY(drawn && drawn == s.find(u"Spoolman"_s));
    QVERIFY(!s.contains("#7") && !s.shows("not linked"));
    s.server.silent = false;
    s.net();
    s.net();
    QVERIFY(s.shows("#7 · 812 g"));
    QCOMPARE(s.server.calls(), asked);
    // Lifted: stays until the next one
    s.device->noTag();
    QVERIFY(s.until([&] { return s.device->session.view().lifted; }));
    s.net();
    QVERIFY(s.shows("#7 · 812 g"));
    QCOMPARE(s.server.calls(), "");
    // Laid on again: it may have changed
    s.server.spools[0].rest = "\"remaining_weight\":640";
    s.device->place(&tag);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Checking; }));
    QVERIFY(!s.contains("#7"));
    QCOMPARE(s.server.calls(), ""); // not while reading
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    s.net();
    QVERIFY(s.shows("#7 · 640 g"));
    QCOMPARE(s.server.calls(), asked);
    // Cleared
    s.device->noTag();
    QVERIFY(s.until([&] { return s.device->session.view().lifted; }));
    s.tap(284, 108);
    QVERIFY(s.shows("Place a tag on the reader") && !s.contains("#7"));
    s.net();
    QCOMPARE(s.server.calls(), "");
    present(&other);
    s.net();
    QVERIFY(s.shows("not linked") && !s.contains("#7"));
    QCOMPARE(s.server.calls(), asked);
    // Without Wi-Fi not at all, later once
    s.net(false);
    present(&tag);
    s.net(false);
    QVERIFY(!s.contains("#7") && !s.shows("not linked"));
    QCOMPARE(s.server.calls(), "");
    s.net();
    s.net();
    QVERIFY(s.shows("#7 · 640 g"));
    QCOMPARE(s.server.calls(), asked);
    // The page of the spools knows it, too
    openSpools(&s);
    s.net();
    s.tap(28, 56);
    s.server.calls();
    s.net();
    QVERIFY(s.shows("#7 · 640 g"));
    QCOMPARE(s.server.calls(), "");
}

// No message, no question, no second try
void TestDeviceUi::spoolTileQuiet()
{
    FakeNtag tag(u"NTAG215"_s), other(u"NTAG215"_s);
    tag.uid = QString::fromUtf8(Uid);
    other.uid = u"04AABBCCDDEE80"_s;
    const auto present = [](Screens *s, FakeNtag *next) {
        s->device->place(next);
        QVERIFY(s->until([&] {
            const osd::View &view = s->device->session.view();
            return view.tag == Tag::Present && view.card.uid == next->uid.toStdString();
        }));
    };
    {
        Screens s(Language::English, Rc522, false, true);
        fillServer(&s.server);
        s.server.spools[0].tags = {Uid};
        storeServer(&s);
        s.net();
        s.server.kind = osc::spoolman::Response::Kind::Unreachable;
        present(&s, &other);
        s.net();
        QCOMPARE(s.server.calls(), "POST /api/v1/tag/scan");
        QCOMPARE(s.ui->page(), Page::Start);
        QVERIFY(!s.shows("not linked") && !s.shows("No connection") && !s.contains("#"));
        check(u"start-spool-failed-en"_s);
        s.server.kind = osc::spoolman::Response::Kind::Answer;
        s.net();
        s.net();
        QCOMPARE(s.server.calls(), "");
        present(&s, &tag); // within 60 s
        s.net();
        s.net();
        QCOMPARE(s.server.calls(), "");
        QVERIFY(!s.contains("#7"));
        for (int i = 0; i < 3; ++i) {
            s.spoolman->tick(true, 60000);
            s.show();
        }
        QCOMPARE(s.server.calls(), "");
        present(&s, &other);
        s.net();
        QCOMPARE(s.server.calls(), "POST /api/v1/tag/scan");
        QVERIFY(s.shows("not linked"));
    }
    // A tap asks at once, with the reason
    {
        Screens s(Language::English, Rc522, false, true);
        storeServer(&s);
        s.net();
        s.server.kind = osc::spoolman::Response::Kind::Unreachable;
        present(&s, &tag);
        s.net();
        QVERIFY(tapText(&s, "Spoolman"));
        s.net();
        QVERIFY(s.shows("No connection") && s.shows("Try again"));
    }
    // A login over http:// waits for its question
    {
        Screens s(Language::English, Rc522, false, true);
        fillServer(&s.server);
        s.server.spools[0].tags = {Uid};
        storeServer(&s, "hans", "Blau-Wal 7");
        s.net();
        present(&s, &tag);
        s.net();
        QCOMPARE(s.ui->page(), Page::Start);
        QCOMPARE(s.spoolman->view().state, osd::SpoolmanView::State::Idle);
        QCOMPARE(s.server.calls(), "");
        QVERIFY(tapText(&s, "Spoolman"));
        QVERIFY(s.tap(OSC_TR("OsdUi", "Yes")));
        s.net();
        s.tap(28, 56);
        QVERIFY(s.shows("#7 · 812 g"));
    }
    // Neither without a server nor without its tile
    {
        Screens s(Language::English, Rc522, false, true);
        s.net();
        present(&s, &tag);
        s.net();
        QVERIFY(s.shows("not set up"));
        QCOMPARE(s.server.calls(), "");
    }
    Screens s(Language::English, Rc522, false, true, osd::FirmwareNote::None, false, osd::ui::mode::Spoolman);
    storeServer(&s);
    s.net();
    present(&s, &tag);
    s.net();
    QVERIFY(!s.shows("Spoolman"));
    QCOMPARE(s.server.calls(), "");
}

// To the spool, its list, then back
void TestDeviceUi::spoolTileOpens()
{
    Screens s(Language::English, Rc522, false, true);
    fillServer(&s.server);
    s.server.spools[0].tags = {Uid};
    storeServer(&s);
    s.net();
    // Searched and filtered before
    openSpools(&s);
    s.net();
    s.tap(160, 116);
    QVERIFY(s.type(u"pla"_s));
    QVERIFY(s.key(u"OK"_s));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Without tag")));
    QCOMPARE(spoolNumbers(), QStringList{u"#31"_s});
    QVERIFY(tapStart(&s, "#31 ·"));
    s.tap(28, 56);
    QCOMPARE(spoolNumbers(), QStringList{u"#31"_s}); // both stay
    s.tap(28, 56);
    FakeNtag tag(u"NTAG215"_s);
    tag.uid = QString::fromUtf8(Uid);
    s.device->place(&tag);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    s.net();
    s.server.calls();
    s.server.silent = true;
    QVERIFY(tapText(&s, "Spoolman"));
    QCOMPARE(s.ui->page(), Page::Spool);
    QVERIFY(s.shows("#7") && s.shows("linked to this spool") && s.shows("812 g"));
    s.server.silent = false;
    s.net();
    QCOMPARE(s.server.calls(), "GET /api/v1/spool");
    QVERIFY(s.shows("#7") && s.shows("linked to this spool"));
    s.tap(28, 56);
    QCOMPARE(s.ui->page(), Page::Spools);
    QVERIFY(!s.shows("pla"));
    QCOMPARE(spoolNumbers(), (QStringList{u"#7"_s, u"#12"_s, u"#31"_s}));
    s.tap(28, 56);
    s.net();
    QVERIFY(s.shows("#7 · 812 g"));
    QCOMPARE(s.server.calls(), "");
    // Lifted: its page works without the tag
    s.device->noTag();
    QVERIFY(s.until([&] { return s.device->session.view().lifted; }));
    QVERIFY(tapText(&s, "Spoolman"));
    QCOMPARE(s.ui->page(), Page::Spool);
    s.net();
    QVERIFY(s.shows("#7") && s.shows("no tag"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Weigh")));
    QCOMPARE(s.ui->page(), Page::EmptySpool);
    s.tap(28, 56);
    s.tap(28, 56);
    s.server.calls();
    s.tap(28, 56);
    s.net();
    QCOMPARE(s.ui->page(), Page::Start);
    QVERIFY(s.shows("#7 · 812 g")); // asked once more
    QCOMPARE(s.server.calls(), "POST /api/v1/tag/scan");
    // In the archive: not in the list
    s.server.spools[0].tags.clear();
    s.server.spools[3].tags = {Uid};
    s.server.spools[3].location = "Attic";
    s.device->place(&tag);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Checking; }));
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    s.net();
    QVERIFY(s.shows("#40 · archived"));
    QVERIFY(tapText(&s, "Spoolman"));
    s.net();
    QVERIFY(s.shows("#40") && s.shows("archived") && s.shows("Attic") && s.shows("linked to this spool"));
    lv_obj_scroll_to_view_recursive(s.find(u"Attic"_s), LV_ANIM_OFF);
    lvgl(200); // a tap while scrolling only stops it
    QVERIFY(s.tap(OSC_TR("OsdUi", "Location")));
    s.net();
    QCOMPARE(s.ui->page(), Page::Locations);
    QVERIFY(s.shows("Attic")); // no other spool has it
}

// ---- Order, filter and location of the spools

void TestDeviceUi::spoolOrder_data()
{
    screens_data();
}

void TestDeviceUi::spoolOrder()
{
    using osc::spoolman::Order;
    QFETCH(Language, language);
    const QString suffix = u"-"_s + QString::fromUtf8(QTest::currentDataTag());
    Screens s(language, Rc522, false, true);
    fillServer(&s.server);
    s.server.spools[0].rest += R"(,"last_used":"2026-11-02T08:00:00Z")";
    s.server.spools[1].rest += R"(,"last_used":"2026-12-30T17:05:09Z")";
    s.server.spools[0].location = "Shelf 2";
    storeServer(&s);
    s.net();
    openSpools(&s);
    s.net();
    QCOMPARE(spoolNumbers(), (QStringList{u"#7"_s, u"#12"_s, u"#31"_s}));
    QVERIFY(s.contains("812 g · Jade White") && !s.contains("2026"));
    check(u"spoolman-list"_s + suffix, true);
    s.server.calls();
    QVERIFY(s.tap(osc::spoolman::orderText(Order::Number)));
    QCOMPARE(s.ui->page(), Page::SpoolOrder);
    for (const Order order : osc::spoolman::Orders)
        QVERIFY(s.find(rendered(osc::spoolman::orderText(order))));
    check(u"spoolman-order"_s + suffix);
    QVERIFY(s.tap(osc::spoolman::orderText(Order::LastUsed)));
    QCOMPARE(s.ui->page(), Page::Spools);
    QCOMPARE(s.order, std::optional(Order::LastUsed));
    QCOMPARE(spoolNumbers(), (QStringList{u"#12"_s, u"#7"_s, u"#31"_s}));
    QVERIFY(s.contains("2026-12-30 · 1000 g") && s.contains("2026-11-02 · 812 g"));
    check(u"spoolman-list-last-used"_s + suffix, true);
    // The way back changes nothing
    s.order.reset();
    QVERIFY(s.tap(osc::spoolman::orderText(Order::LastUsed)));
    s.tap(28, 56);
    QCOMPARE(s.ui->page(), Page::Spools);
    QVERIFY(!s.order);
    QCOMPARE(spoolNumbers(), (QStringList{u"#12"_s, u"#7"_s, u"#31"_s}));
    // Search and filter stay
    s.tap(160, 116);
    QVERIFY(s.type(u"pla"_s));
    QVERIFY(s.key(u"OK"_s));
    QCOMPARE(spoolNumbers(), (QStringList{u"#7"_s, u"#31"_s}));
    QVERIFY(s.tap(osc::spoolman::orderText(Order::LastUsed)));
    QVERIFY(s.tap(osc::spoolman::orderText(Order::Newest)));
    QCOMPARE(spoolNumbers(), (QStringList{u"#31"_s, u"#7"_s}));
    QVERIFY(s.shows("pla") && !s.contains("2026"));
    // Nothing was loaded for it
    s.net();
    QCOMPARE(s.server.calls(), "");
    // The next list, too
    s.tap(28, 56);
    openSpools(&s);
    s.net();
    QCOMPARE(spoolNumbers(), (QStringList{u"#31"_s, u"#12"_s, u"#7"_s}));
    // Chosen while one is loading
    s.server.spools.push_back({3, R"("name":"Red","material":"PLA")", false, {}, {}});
    s.server.silent = true;
    s.tap(292, 56);
    QVERIFY(s.tap(osc::spoolman::orderText(Order::Newest)));
    QVERIFY(s.tap(osc::spoolman::orderText(Order::Number)));
    QCOMPARE(spoolNumbers(), (QStringList{u"#7"_s, u"#12"_s, u"#31"_s}));
    s.server.silent = false;
    s.server.calls();
    s.net();
    QCOMPARE(spoolNumbers(), (QStringList{u"#3"_s, u"#7"_s, u"#12"_s, u"#31"_s}));
    QCOMPARE(s.server.calls(), "");
}

void TestDeviceUi::spoolsWithoutTag_data()
{
    screens_data();
}

void TestDeviceUi::spoolsWithoutTag()
{
    QFETCH(Language, language);
    const QString suffix = u"-"_s + QString::fromUtf8(QTest::currentDataTag());
    const osc::Text filter = OSC_TR("OsdUi", "Without tag");
    Screens s(language, Rc522, false, true);
    fillServer(&s.server);
    s.server.spools[0].tags = {Uid};
    storeServer(&s);
    s.net();
    openSpools(&s);
    s.net();
    const auto isOn = [&] {
        return lv_color_eq(lv_obj_get_style_bg_color(lv_obj_get_parent(s.find(rendered(filter))), LV_PART_MAIN),
                           lv_color_hex(osd::ui::color::Primary));
    };
    const auto nothing = [](std::size_t loaded, bool withoutTag, bool searched) {
        return rendered(osc::spoolman::nothingText(loaded, withoutTag, searched));
    };
    const QStringList all{u"#7"_s, u"#12"_s, u"#31"_s}, open{u"#12"_s, u"#31"_s};
    QCOMPARE(spoolNumbers(), all);
    QVERIFY(!isOn());
    s.server.calls();
    QVERIFY(s.tap(filter));
    QVERIFY(isOn());
    QCOMPARE(spoolNumbers(), open);
    check(u"spoolman-without-tag"_s + suffix, true);
    // Stays while spools are looked at
    QVERIFY(tapStart(&s, "#31 ·"));
    s.tap(28, 56);
    QVERIFY(isOn());
    QCOMPARE(spoolNumbers(), open);
    // With a search
    s.tap(160, 116);
    QVERIFY(s.type(u"jade"_s));
    QVERIFY(s.find(nothing(3, true, true)));
    QVERIFY(s.key(u"OK"_s));
    QVERIFY(spoolNumbers().isEmpty());
    check(u"spoolman-without-tag-found"_s + suffix);
    lv_area_t row;
    lv_obj_get_coords(s.find(nothing(3, true, true)), &row);
    s.tap(row.x1 + 10, (row.y1 + row.y2) / 2); // only a text
    QCOMPARE(s.ui->page(), Page::Spools);
    QCOMPARE(s.server.calls(), "");
    QVERIFY(s.tap(filter));
    QVERIFY(!isOn());
    QCOMPARE(spoolNumbers(), QStringList{u"#7"_s});
    s.tap(160, 116);
    QVERIFY(s.type(u"x"_s));
    QVERIFY(s.find(nothing(3, false, true)));
    for (int i = 0; i < 5; ++i)
        QVERIFY(s.key(QString::fromUtf8(LV_SYMBOL_BACKSPACE)));
    QVERIFY(s.key(u"OK"_s));
    QVERIFY(s.tap(filter));
    // All of them have one
    s.server.spools[1].tags = {"04AABBCCDDEE80"};
    s.server.spools[2].tags = {"04AABBCCDDEE81"};
    s.tap(292, 56);
    s.net();
    QVERIFY(spoolNumbers().isEmpty() && s.find(nothing(3, true, false)));
    check(u"spoolman-without-tag-none"_s + suffix, true);
    // Off when opened from the start screen
    s.tap(28, 56);
    openSpools(&s);
    s.net();
    QVERIFY(!isOn());
    QCOMPARE(spoolNumbers(), all);
    // Linked now: gone from the list
    s.server.spools[2].tags.clear();
    s.tap(292, 56);
    s.net();
    QVERIFY(s.tap(filter));
    QCOMPARE(spoolNumbers(), QStringList{u"#31"_s});
    FakeNtag tag(u"NTAG215"_s);
    s.device->place(&tag);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    s.net();
    QVERIFY(tapStart(&s, "#31 ·"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Link")));
    s.net();
    QVERIFY(s.tap(plain("OK")));
    QVERIFY(isOn() && spoolNumbers().isEmpty());
    // No spool at all
    QVERIFY(s.tap(filter));
    s.server.spools.clear();
    s.tap(292, 56);
    s.net();
    QVERIFY(spoolNumbers().isEmpty() && s.find(nothing(0, false, false)));
}

void TestDeviceUi::spoolLocation_data()
{
    screens_data();
}

void TestDeviceUi::spoolLocation()
{
    QFETCH(Language, language);
    const QString suffix = u"-"_s + QString::fromUtf8(QTest::currentDataTag());
    const auto shot = [&](const char *name) { check(u"location-"_s + QString::fromUtf8(name) + suffix); };
    const osc::Text location = OSC_TR("OsdUi", "Location"), none = OSC_TR("OsdUi", "none");
    Screens s(language, Rc522, false, true);
    oneSpool(&s);
    s.server.spools[1].location = "Shelf 1";
    s.server.locations = {"Shelf 2", "Drybox"};
    openSpool(&s);
    QVERIFY(showsText(location) && showsText(none));
    shot("spool-none");
    s.server.calls();
    // Of the spools at once, Spoolman's own later
    s.server.silent = true;
    QVERIFY(s.tap(location));
    QCOMPARE(s.ui->page(), Page::Locations);
    s.net();
    QVERIFY(s.shows("Shelf 1") && !s.shows("Shelf 2"));
    QVERIFY(showsText(none) && showsText(OSC_TR("OsdUi", "Other location ...")));
    s.server.silent = false;
    s.net();
    QVERIFY(s.shows("Shelf 2") && s.shows("Drybox") && s.shows("Shelf 1"));
    QCOMPARE(s.server.calls(), "GET /api/v1/setting/locations");
    shot("choice");
    // Nothing is written for the present one
    QVERIFY(s.tap(none));
    s.net();
    QCOMPARE(s.ui->page(), Page::Spool);
    QCOMPARE(s.server.calls(), "");
    QVERIFY(s.tap(location));
    s.net();
    s.server.calls();
    QVERIFY(s.tap(plain("Shelf 2")));
    s.net();
    QCOMPARE(s.ui->page(), Page::SpoolmanResult);
    QVERIFY(s.contains("Shelf 2"));
    shot("done");
    QCOMPARE(s.server.bodies, std::vector<std::string>{R"({"location":"Shelf 2"})"});
    QVERIFY(s.tap(plain("OK")));
    s.net();
    QCOMPARE(s.ui->page(), Page::Spool);
    QVERIFY(s.shows("Shelf 2") && !showsText(none));
    shot("spool");
    QCOMPARE(s.server.calls(), "PATCH /api/v1/spool/17"); // nothing loaded for it
    s.tap(28, 56);
    QVERIFY(s.contains("640 g · Chalky Blue · Shelf 2"));
    // Moved meanwhile: the newest list counts
    QVERIFY(tapStart(&s, "#17 ·"));
    s.server.silent = true;
    s.spoolman->load(false);
    QVERIFY(s.tap(location));
    s.net();
    for (auto &spool : s.server.spools) {
        if (spool.id == 17)
            spool.location = "Drybox";
    }
    s.server.silent = false;
    s.net();
    s.net();
    s.server.calls();
    QVERIFY(s.tap(plain("Shelf 2")));
    s.net();
    QCOMPARE(s.server.calls(), "PATCH /api/v1/spool/17");
    QVERIFY(s.tap(plain("OK")));
    s.net();
    s.tap(28, 56);
    // Found by it
    s.tap(160, 116);
    QVERIFY(s.type(u"shelf"_s));
    QVERIFY(s.key(u"OK"_s));
    QCOMPARE(spoolNumbers().size(), 2);
    // And none again
    QVERIFY(tapStart(&s, "#17 ·"));
    QVERIFY(s.tap(location));
    s.net();
    QVERIFY(s.tap(none));
    s.net();
    shot("removed");
    QCOMPARE(s.server.bodies.back(), R"({"location":""})");
    QVERIFY(s.tap(plain("OK")));
    QVERIFY(showsText(none) && !s.shows("Shelf 2"));
}

void TestDeviceUi::spoolLocationTyped()
{
    const osc::Text location = OSC_TR("OsdUi", "Location"), other = OSC_TR("OsdUi", "Other location ...");
    const auto done = [](Screens *s) { return s->key(u"OK"_s) || (s->key(u"ABC"_s) && s->key(u"OK"_s)); };
    Screens s(Language::English, Rc522, false, true);
    oneSpool(&s);
    openSpool(&s);
    QVERIFY(s.tap(location));
    s.net();
    s.server.calls();
    QVERIFY(s.tap(other));
    QCOMPARE(s.ui->page(), Page::Location);
    check(u"location-typing-en"_s);
    // Not without a name
    QVERIFY(s.key(u"OK"_s));
    QCOMPARE(s.ui->page(), Page::Location);
    s.tap(28, 56);
    QCOMPARE(s.ui->page(), Page::Locations);
    QVERIFY(s.tap(other));
    QVERIFY(s.type(u"Box"_s) && typeExact(&s, u" 7"_s) && done(&s)); // starts with a capital
    s.net();
    QVERIFY(s.shows("Done") && s.contains("Box 7"));
    QCOMPARE(s.server.calls(), "PATCH /api/v1/spool/17");
    QVERIFY(s.tap(plain("OK")));
    QVERIFY(s.shows("Box 7"));
    // Known now; the present one closes the page
    QVERIFY(s.tap(location));
    s.net();
    s.server.calls();
    QVERIFY(tapText(&s, "Box 7"));
    QCOMPARE(s.ui->page(), Page::Spool);
    // Typed once more: nothing to write
    QVERIFY(s.tap(location));
    s.net();
    s.server.calls();
    QVERIFY(s.tap(other));
    QVERIFY(s.type(u"Box"_s) && typeExact(&s, u" 7"_s) && done(&s)); // starts with a capital
    s.net();
    QCOMPARE(s.ui->page(), Page::Spool);
    QCOMPARE(s.server.calls(), "");
    // As long as Spoolman allows
    QVERIFY(s.tap(location));
    s.net();
    QVERIFY(s.tap(other));
    QVERIFY(s.type(u"W"_s) && typeExact(&s, QString(69, u'w')));
    // Only the typed text, its end shows
    const QString off = misplaced(true);
    QVERIFY2(off.startsWith("Www"_L1) && off.contains(")-(293,"_L1) && !off.contains(u'\n'), qPrintable(off));
    QVERIFY(done(&s));
    s.net();
    QCOMPARE(s.server.bodies.back(), R"({"location":"W)" + std::string(63, 'w') + "\"}");
    QVERIFY2(misplaced(true).isEmpty(), qPrintable(misplaced(true)));
    QVERIFY(s.tap(plain("OK")));
    QVERIFY2(misplaced(true).isEmpty(), qPrintable(misplaced(true)));
    QVERIFY(s.tap(location));
    s.net();
    QVERIFY2(misplaced(true).isEmpty(), qPrintable(misplaced(true)));
}

void TestDeviceUi::spoolLocationFails()
{
    const osc::Text location = OSC_TR("OsdUi", "Location");
    Screens s(Language::English, Rc522, false, true);
    oneSpool(&s);
    s.server.spools[1].location = "Shelf 1";
    openSpool(&s);
    // Spoolman's own do not come: not told
    s.server.failAt = 1;
    QVERIFY(s.tap(location));
    s.net();
    QCOMPARE(s.ui->page(), Page::Locations);
    QVERIFY(s.shows("Shelf 1") && !s.contains("HTTP"));
    s.server.failAt = 1;
    QVERIFY(tapText(&s, "Shelf 1"));
    s.net();
    QVERIFY(s.shows("Not done") && s.contains("HTTP 500"));
    s.server.calls();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Back")));
    s.net();
    QCOMPARE(s.ui->page(), Page::Spool);
    QVERIFY(s.shows("none"));
    QCOMPARE(s.server.calls(), "GET /api/v1/spool"); // maybe saved
    // Again, then it works
    QVERIFY(s.tap(location));
    s.net();
    s.server.failAt = 1;
    QVERIFY(tapText(&s, "Shelf 1"));
    s.net();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Try again")));
    s.net();
    QVERIFY(s.shows("Done"));
    QCOMPARE(s.server.spools[0].location, "Shelf 1");
    QVERIFY(s.tap(plain("OK")));
    s.net();
    QVERIFY(s.shows("Shelf 1") && !s.shows("none"));
    // Without Wi-Fi
    s.net(false);
    QVERIFY(s.tap(location));
    s.net(false);
    QVERIFY(s.shows("Shelf 1") && !s.shows("No connection"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "none")));
    s.net(false);
    QVERIFY(s.shows("Not done"));
    QCOMPARE(s.server.spools[0].location, "Shelf 1");
}

// ---- Modes on the start screen

// ---- Tag passwords

// Made up
osc::pwexport::Content somePasswords()
{
    return {{{"Regal", "\x11\x22\x33\x44", "\xAA\xBB"},
             {"A long name with 64 characters, as many as this device accepts..", "\x55\x66\x77\x88", "\xCC\xDD"},
             {"Werkstatt", std::string(4, '\1'), std::string(2, '\2')}},
            {{"04A1B2C3D4E5F6", "Regal"}, {"04A1B2C3D4E5F7", "Regal"}},
            {{"04A1B2C3D4E5F8", "Werkstatt"}}};
}

const std::string ExportDir = std::string(osd::PasswordFiles::Dir) + '/', ExportFile = "omnispool-passwords-001.json";

// Export file of another device
void addExport(Screens *s, const std::string &name = ExportFile)
{
    FakeCard card;
    fakewifi::FakeVault vault;
    vault.drawn = 500;
    fakepasswords::FakeKdf kdf;
    osd::Passwords passwords(osd::Secrets(card.storage(), vault.hooks()));
    osd::PasswordFiles files(card.storage(), {kdf.hooks(), vault.hooks(), corebridge::parseJsonObject,
                                              fakepasswords::readContent}, &passwords);
    osd::Passwords::Merged merged;
    passwords.open();
    passwords.merge(somePasswords(), true, &merged);
    files.exportAll("correct horse");
    files.tick(0);
    s->card.files[ExportDir + name] = card.files[ExportDir + ExportFile];
}

void storePasswords(Screens *s, bool backedUp)
{
    osd::Passwords::Merged merged;
    s->passwords->open();
    QCOMPARE(s->passwords->merge(somePasswords(), true, &merged), osd::Secrets::State::Ok);
    s->passwords->close();
    if (backedUp)
        return;
    // As created on the device
    const osd::Secrets secrets(s->card.storage(), s->vault.hooks());
    osd::Secrets::Fields fields;
    QCOMPARE(secrets.read("tags", &fields), osd::Secrets::State::Ok);
    fields[2].second[1] = 0;
    QCOMPARE(secrets.write("tags", fields, false), osd::Secrets::State::Ok);
}

void TestDeviceUi::passwordScreens_data()
{
    wifiScreens_data();
}

void TestDeviceUi::passwordScreens()
{
    QFETCH(Language, language);
    const QString suffix = u"-"_s + QString::fromUtf8(QTest::currentDataTag());
    const auto shot = [&](const char *name, bool mayShorten = false) {
        check(u"passwords-"_s + QString::fromUtf8(name) + suffix, mayShorten);
    };
    const osc::Text title = OSC_TR("OsdUi", "Tag passwords"), importText = OSC_TR("OsdUi", "Import"),
                    exportText = OSC_TR("OsdUi", "Export"), yes = OSC_TR("OsdUi", "Yes"), ok("", "OK"),
                    remove = OSC_TR("OsdUi", "Delete"), again = OSC_TR("OsdUi", "Try again");
    {
        Screens s(language);
        s.ui->open(Page::Settings);
        s.show();
        shot("settings");
        QVERIFY(s.tap(title));
        shot("empty");
        // The short way comes first, not the file
        QVERIFY(s.contains(language == Language::English ? "USB cable" : "USB-Kabel") && !s.contains(osd::PasswordFiles::Dir));
        QVERIFY(s.tap(importText));
        shot("no-files");
        s.card.state = osd::Storage::State::NoCard;
        QVERIFY(s.tap(again));
        shot("no-card");
        s.card.state = osd::Storage::State::Ready;
        addExport(&s);
        addExport(&s, "a file name that is longer than its row.json");
        QVERIFY(s.tap(again));
        shot("files", true);
        s.tap(160, 116);
        shot("import", true);
        QVERIFY(typeExact(&s, u"correct horsf"_s));
        QVERIFY(s.key(u"OK"_s));
        shot("decrypting");
        s.derived();
        shot("wrong");
        QVERIFY(s.tap(OSC_TR("OsdUi", "Enter again")));
        QVERIFY(typeExact(&s, u"correct horse"_s));
        QVERIFY(s.key(u"OK"_s));
        s.derived();
        shot("key-question");
        QVERIFY(s.tap(yes));
        shot("imported");
        QVERIFY(s.tap(OSC_TR("OsdUi", "Delete the file")));
        shot("file-deleted");
        QVERIFY(s.tap(ok));
        shot("list", true);
    }
    {
        Screens s(language);
        storePasswords(&s, false);
        s.ui->open(Page::Settings);
        s.show();
        QVERIFY(s.tap(title));
        shot("list-not-exported", true);
        s.tap(160, 116 + 2 * 56);
        shot("password");
        QVERIFY(s.tap(remove));
        shot("delete-not-exported");
        QVERIFY(s.tap(OSC_TR("OsdUi", "Cancel")));
        s.tap(28, 56);
        s.tap(160, 116 + 56);
        shot("password-long", true);
        QVERIFY(s.tap(remove));
        shot("delete");
        QVERIFY(s.tap(OSC_TR("OsdUi", "Cancel")));
        s.tap(28, 56);
        QVERIFY(s.tap(exportText));
        shot("export");
        QVERIFY(s.tap(OSC_TR("OsdUi", "Suggest one to write down")));
        shot("suggestion");
        QVERIFY(s.key(u"OK"_s));
        shot("repeat");
        QVERIFY(typeExact(&s, u"something else"_s));
        QVERIFY(s.key(u"OK"_s));
        shot("mismatch");
        s.tap(28, 56);
        QVERIFY(typeExact(&s, u"correct horse"_s));
        QVERIFY(s.key(u"OK"_s));
        QVERIFY(typeExact(&s, u"correct horse"_s));
        QVERIFY(s.key(u"OK"_s));
        shot("encrypting");
        s.derived();
        shot("exported");
        s.passwordFiles->importFile("omnispool-passwords-009.json", "x");
        s.show();
        shot("not-readable");
        QVERIFY(s.tap(ok));
        s.card.files[osd::Secrets::KeyPath] = "damaged";
        s.ui->open(Page::Settings);
        s.show();
        QVERIFY(s.tap(title));
        shot("bad-key");
        QVERIFY(s.tap(OSC_TR("OsdUi", "Delete all")));
        shot("delete-all");
        QVERIFY(s.tap(OSC_TR("OsdUi", "Cancel")));
        s.card.files.erase(osd::Secrets::KeyPath);
        QVERIFY(s.tap(again));
        shot("no-key");
        s.vault.records["tags"][0] = 2;
        QVERIFY(s.tap(again));
        shot("newer");
        s.card.state = osd::Storage::State::NoFileSystem;
        s.vault.records["tags"][0] = 1;
        QVERIFY(s.tap(again));
        shot("no-file-system");
    }
}

void TestDeviceUi::passwordImport()
{
    Screens s;
    addExport(&s);
    s.ui->open(Page::Settings);
    s.show();
    QVERIFY(s.shows("none saved"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Tag passwords")));
    QVERIFY(s.shows("None saved"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Import")));
    s.tap(160, 116);
    QCOMPARE(s.ui->page(), Page::PasswordImport);
    QVERIFY(s.type(u"correct"_s)); // too short
    s.key(u"OK"_s);
    QCOMPARE(s.ui->page(), Page::PasswordImport);
    QVERIFY(typeExact(&s, u" horse"_s));
    QVERIFY(!s.contains("horse")); // hidden
    QVERIFY(s.key(u"OK"_s));
    QCOMPARE(s.ui->page(), Page::PasswordWork);
    QVERIFY(s.shows("Decrypting ..."));
    s.tap(28, 56); // no way out now
    QCOMPARE(s.ui->page(), Page::PasswordWork);
    s.derived();
    QVERIFY(s.contains("Save tag passwords?"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "No")));
    QVERIFY(s.shows("None saved"));
    QVERIFY(!s.passwords->stored());
    // Again, now with a key
    QVERIFY(s.tap(OSC_TR("OsdUi", "Import")));
    s.tap(160, 116);
    QVERIFY(typeExact(&s, u"correct horse"_s));
    QVERIFY(s.key(u"OK"_s));
    s.derived();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Yes")));
    QVERIFY(s.contains("New passwords: 3"));
    QVERIFY(s.card.files.count(ExportDir + ExportFile));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Delete the file")));
    QVERIFY(s.contains("The file is deleted."));
    QVERIFY(!s.card.files.count(ExportDir + ExportFile));
    QVERIFY(!s.shows("Delete the file"));
    QVERIFY(s.tap(osc::Text("", "OK")));
    QCOMPARE(s.ui->page(), Page::TagPasswords);
    QVERIFY(s.shows("Regal"));
    QVERIFY(s.shows("Tags: 2"));
    s.tap(28, 56);
    QVERIFY(s.shows("saved"));
    // The next result lacks the deleted file
    addExport(&s);
    s.passwordFiles->importFile(ExportFile, "correct horse");
    s.ui->open(Page::PasswordWork);
    s.derived();
    QVERIFY(s.contains("New passwords: 0"));
    QVERIFY(s.shows("Delete the file"));
    QVERIFY(!s.contains("The file is deleted."));
}

void TestDeviceUi::passwordExport()
{
    Screens s;
    storePasswords(&s, false);
    s.ui->open(Page::Settings);
    s.show();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Tag passwords")));
    QVERIFY(s.shows("Tags: 1 · not exported yet"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Export")));
    QVERIFY(s.type(u"elevenchars"_s));
    s.key(u"OK"_s);
    QCOMPARE(s.ui->page(), Page::PasswordExport);
    // No random numbers: nothing happens
    s.vault.radio = false;
    QVERIFY(s.tap(OSC_TR("OsdUi", "Suggest one to write down")));
    QVERIFY(s.key(u"OK"_s)); // still too short
    QCOMPARE(s.ui->page(), Page::PasswordExport);
    s.vault.radio = true;
    QVERIFY(s.tap(OSC_TR("OsdUi", "Suggest one to write down")));
    QString suggested;
    for (lv_obj_t *label : Screens::labels()) {
        const QString text = Screens::text(label);
        if (QRegularExpression(u"^([a-z]{4} ){3}[a-z]{4}$"_s).match(text).hasMatch())
            suggested = text;
    }
    QVERIFY(!suggested.isEmpty()); // shown
    QVERIFY(s.key(u"OK"_s));
    QCOMPARE(s.ui->page(), Page::PasswordRepeat);
    QVERIFY(!s.contains(suggested.toUtf8().constData()));
    QVERIFY(typeExact(&s, suggested.chopped(1)));
    QVERIFY(s.key(u"OK"_s));
    QCOMPARE(s.ui->page(), Page::PasswordRepeat);
    QVERIFY(s.contains("Not the same export password."));
    QVERIFY(typeExact(&s, suggested.last(1)));
    QVERIFY(s.key(u"OK"_s));
    QCOMPARE(s.ui->page(), Page::PasswordWork);
    QVERIFY(s.shows("Encrypting ..."));
    s.derived();
    QVERIFY(s.contains("/OmniSpool/passwords/omnispool-passwords-001.json"));
    QVERIFY(!s.shows("Delete the file"));
    QVERIFY(s.tap(osc::Text("", "OK")));
    QVERIFY(s.shows("Tags: 1"));
    // Opens with the suggested one
    s.passwordFiles->importFile(ExportFile, suggested.toStdString());
    s.passwordFiles->tick(0);
    QCOMPARE(s.passwordFiles->view().state, osd::PasswordFilesView::State::Done);
}

void TestDeviceUi::passwordDelete()
{
    Screens s;
    storePasswords(&s);
    s.ui->open(Page::Settings);
    s.show();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Tag passwords")));
    QVERIFY(s.tap(osc::Text("", "Regal")));
    QCOMPARE(s.ui->page(), Page::TagPassword);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Delete")));
    QVERIFY(s.contains("“Regal”, known tags: 2."));
    s.tap(160, 368); // without the check mark
    QCOMPARE(s.ui->page(), Page::TagPasswordDelete);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Cancel")));
    QCOMPARE(s.ui->page(), Page::TagPassword);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Delete")));
    s.tap(160, 300);
    s.vault.full = true;
    s.tap(160, 368);
    QCOMPARE(s.ui->page(), Page::TagPasswords);
    QVERIFY(s.contains("could not be saved in the device"));
    s.vault.full = false;
    QVERIFY(s.tap(OSC_TR("OsdUi", "Try again")));
    QVERIFY(s.tap(osc::Text("", "Regal")));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Delete")));
    s.tap(160, 300);
    s.tap(160, 368);
    QCOMPARE(s.ui->page(), Page::TagPasswords);
    QVERIFY(!s.shows("Regal"));
    QVERIFY(s.shows("Werkstatt"));
    QCOMPARE(s.passwords->open(), osd::Secrets::State::Ok);
    QCOMPARE(s.passwords->entries().size(), size_t(2));
}

void TestDeviceUi::passwordsLocked()
{
    Screens s;
    storePasswords(&s);
    s.ui->open(Page::Settings);
    s.show();
    s.card.state = osd::Storage::State::NoCard;
    QVERIFY(s.tap(OSC_TR("OsdUi", "Tag passwords")));
    QVERIFY(s.shows("Not available"));
    QVERIFY(!s.shows("Delete all")); // maybe only the card is missing
    s.card.state = osd::Storage::State::Ready;
    s.vault.loadFails = true;
    QVERIFY(s.tap(OSC_TR("OsdUi", "Try again")));
    QVERIFY(!s.shows("Delete all"));
    s.vault.loadFails = false;
    // One failed read: the key is not lost
    s.card.readFaults = 1;
    QVERIFY(s.tap(OSC_TR("OsdUi", "Try again")));
    QVERIFY(s.contains("could not be read"));
    QVERIFY(!s.shows("Delete all"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Try again")));
    QVERIFY(s.shows("Regal"));
    const osc::Bytes key = s.card.files[osd::Secrets::KeyPath];
    s.card.files.erase(osd::Secrets::KeyPath);
    s.tap(28, 56);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Tag passwords")));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Delete all")));
    s.tap(160, 300);
    s.tap(160, 440);
    QVERIFY(s.passwords->stored());
    s.card.files[osd::Secrets::KeyPath] = key;
    QVERIFY(s.tap(OSC_TR("OsdUi", "Try again")));
    QVERIFY(s.shows("Regal"));
    s.card.files.erase(osd::Secrets::KeyPath);
    s.tap(28, 56);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Tag passwords")));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Delete all")));
    s.tap(160, 300);
    s.tap(160, 368);
    QVERIFY(!s.passwords->stored());
    QVERIFY(s.shows("None saved"));
}

// New Wi-Fi key: the old card stays needed
void TestDeviceUi::passwordHint()
{
    for (const bool stored : {false, true}) {
        Screens s;
        if (stored)
            storePasswords(&s);
        s.card.files.clear();
        s.wifi->join("Heimnetz", "correct horse", s.device->now);
        s.ui->open(Page::WifiNetwork);
        s.radio.address();
        s.air();
        QVERIFY(s.contains("Save this network?"));
        QCOMPARE(s.contains("still need the card used so far"), stored);
    }
    // The other way round
    for (const bool stored : {false, true}) {
        Screens s;
        if (stored) {
            s.wifi->join("Heimnetz", "correct horse", s.device->now);
            s.radio.address();
            s.wifi->tick(s.device->now);
            s.wifi->answerKey(true);
            QVERIFY(s.wifi->hasRecord());
        }
        s.card.files.clear();
        addExport(&s);
        if (stored) { // another network, not saved
            s.wifi->join("Heimnetz", "other horse", s.device->now);
            s.radio.address();
            s.wifi->tick(s.device->now);
            s.wifi->answerKey(false);
            QVERIFY(!s.wifi->view().stored);
        }
        s.passwordFiles->importFile(ExportFile, "correct horse");
        s.ui->open(Page::PasswordWork);
        s.derived();
        QVERIFY(s.contains("Save tag passwords?"));
        QCOMPARE(s.contains("Saved Wi-Fi and Spoolman data still need"), stored);
    }
}

namespace {

const osc::Text ProtectionRow = OSC_TR("NtagProtectionBox", "Write protection"),
                PasswordRow = OSC_TR("NtagProtectionBox", "Password (reversible)"),
                NewRow = OSC_TR("OsdUi", "New random password ...");

// From the PC, all lines
void addTransfer(Screens *s, const osc::pwexport::Content &content)
{
    int index = 0;
    const int count = static_cast<int>(content.passwords.size());
    osd::Transfer::Answer answer;
    for (const osc::pwexport::Password &password : content.passwords) {
        osd::Transfer::Line line{index++, count, password, {}, 60000};
        s->transfer->add(&line, s->device->now);
        QCOMPARE(s->transfer->takeAnswer(&answer), index < count);
    }
    s->show();
    s->device->now += 500; // two taps earlier than on other pages
}

} // namespace

void TestDeviceUi::transferScreens_data()
{
    wifiScreens_data();
}

void TestDeviceUi::transferScreens()
{
    QFETCH(Language, language);
    const QString suffix = u"-"_s + QString::fromUtf8(QTest::currentDataTag());
    const auto shot = [&](const char *name, bool mayShorten = false) {
        check(u"transfer-"_s + QString::fromUtf8(name) + suffix, mayShorten);
    };
    Screens s(language);
    s.ui->open(Page::Settings);
    s.show();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Tag passwords")));
    addTransfer(&s, somePasswords());
    shot("question");
    QVERIFY(s.tap(OSC_TR("OsdUi", "Save")));
    shot("key"); // the card has none
    QVERIFY(!s.passwords->stored());
    s.device->now += 500;
    QVERIFY(s.tap(OSC_TR("OsdUi", "Yes")));
    shot("saved", true);
    osd::Transfer::Answer answer;
    QVERIFY(s.transfer->takeAnswer(&answer));
    QVERIFY(answer.saved);
    QCOMPARE(s.ui->page(), Page::TagPasswords);
    QVERIFY(s.shows("Regal")); // read again
    osc::pwexport::Content one = somePasswords();
    one.passwords.resize(1);
    addTransfer(&s, one);
    shot("one");
    QVERIFY(s.tap(OSC_TR("OsdUi", "Cancel")));
    QVERIFY(s.shows("Werkstatt"));
    QVERIFY(s.transfer->takeAnswer(&answer));
    QCOMPARE(answer.code, std::string("not_accepted"));
    // Many: the list scrolls
    osc::pwexport::Content many;
    for (int i = 0; i < osc::pwexport::MaxTransferLines; ++i)
        many.passwords.push_back({"Regal " + std::to_string(i), somePasswords().passwords[0].pwd, "ab"});
    addTransfer(&s, many);
    shot("many");
    QVERIFY(s.tap(OSC_TR("OsdUi", "Save")));
    QVERIFY(s.transfer->takeAnswer(&answer));
    QCOMPARE(answer.code, std::string("no_storage"));
}

// Over any page; its input stays
void TestDeviceUi::transferKeepsPage()
{
    Screens s;
    storePasswords(&s);
    pickJadeWhite(&s);
    QVERIFY(s.tap(ProtectionRow));
    QVERIFY(s.tap(PasswordRow));
    QVERIFY(s.tap(NewRow));
    QCOMPARE(s.ui->page(), Page::PasswordName);
    QVERIFY(typeExact(&s, u"x"_s));
    const QString typed = u"Password 1x"_s;
    QVERIFY(s.contains(qPrintable(typed)));
    addTransfer(&s, {{{"Neu", "abcd", "ef"}}, {}, {}});
    QVERIFY(s.contains("Save this tag password on the device?"));
    QVERIFY(!s.contains(qPrintable(typed)));
    // A tag comes and goes below it
    FakeNtag tag(u"NTAG215"_s);
    s.device->place(&tag);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    QVERIFY(s.contains("Save this tag password on the device?"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Save")));
    QCOMPARE(s.ui->page(), Page::PasswordName);
    QVERIFY(s.contains(qPrintable(typed)));
    osd::Transfer::Answer answer;
    QVERIFY(s.transfer->takeAnswer(&answer));
    // Time over: back without a tap
    addTransfer(&s, {{{"Neu", "abcd", "ef"}}, {}, {}});
    s.device->now += 60000;
    s.transfer->tick(s.device->now);
    s.show();
    QVERIFY(s.contains(qPrintable(typed)));
    // A choice made before names the same password
    s.tap(28, 56);
    QVERIFY(s.shows("Neu"));
}

namespace {

void addServer(Screens *s, const std::string &address = Address, const std::string &user = "hans")
{
    osd::Transfer::Server server{address, user, "Blau-Wal 7", 60000};
    s->transfer->add(&server, s->device->now);
    osd::Transfer::Answer answer;
    QVERIFY(!s->transfer->takeAnswer(&answer));
    s->show();
    s->device->now += 500; // two taps earlier than on other pages
}

} // namespace

// Same number there, but another spool
void TestDeviceUi::spoolOfOldServer()
{
    const std::string other = "http://10.0.0.7:7912";
    for (const Page page : {Page::Weigh, Page::EmptySpool, Page::WriteSpool, Page::Locations, Page::SpoolOrder}) {
        for (const bool save : {true, false}) {
            Screens s(Language::English, EveryMode, false, true, osd::FirmwareNote::None, true);
            page == Page::EmptySpool ? oneSpool(&s, {}) : oneSpool(&s);
            openSpool(&s);
            if (page == Page::SpoolOrder)
                s.tap(28, 56); // of the list
            QVERIFY(s.tap(page == Page::WriteSpool    ? OSC_TR("OsdUi", "Write")
                          : page == Page::Locations  ? OSC_TR("OsdUi", "Location")
                          : page == Page::SpoolOrder ? osc::spoolman::orderText(osc::spoolman::Order::Number)
                                                     : OSC_TR("OsdUi", "Weigh")));
            QCOMPARE(s.ui->page(), page);
            addServer(&s, other, {});
            QVERIFY(s.tap(save ? OSC_TR("OsdUi", "Save") : OSC_TR("OsdUi", "Cancel")));
            QCOMPARE(s.spoolman->view().server, save ? other : std::string(Address));
            QCOMPARE(s.ui->page(), save ? Page::Spools : page);
        }
    }
    // By way of the databases the PC sends
    for (const Page page : {Page::Spool, Page::Weigh, Page::Spools}) {
        Screens s(Language::English, Rc522, false, true);
        oneSpool(&s);
        openSpool(&s);
        if (page == Page::Weigh)
            QVERIFY(s.tap(OSC_TR("OsdUi", "Weigh")));
        else if (page == Page::Spools)
            s.tap(28, 56);
        QCOMPARE(s.ui->page(), page);
        s.dataPort.pc = {true, 1, 0, {osd::DataKind::OpenSpool, 0, 100000}};
        s.databases.tick(100);
        s.show();
        QCOMPARE(s.ui->page(), Page::Databases);
        addServer(&s, other, {});
        QVERIFY(s.tap(OSC_TR("OsdUi", "Save")));
        QCOMPARE(s.ui->page(), Page::Databases);
        s.tap(28, 56);
        s.show();
        QCOMPARE(s.ui->page(), page == Page::Spools ? Page::Start : Page::Spools);
    }
    // After the written tag could not be linked
    Screens s(Language::English, Rc522, false, true);
    oneSpool(&s);
    FakeNtag tag(u"NTAG215"_s);
    placed(&s, &tag);
    openSpool(&s);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Write")));
    s.server.failAt = 2;
    writeForm(&s);
    s.net();
    QVERIFY(s.shows("Not linked"));
    addServer(&s, other, {});
    QVERIFY(s.tap(OSC_TR("OsdUi", "Save")));
    QCOMPARE(s.spoolman->view().server, other);
    s.show();
    s.server.calls();
    QVERIFY(s.tap(plain("OK")));
    s.net();
    QCOMPARE(s.ui->page(), Page::Spools);
    QVERIFY(s.server.calls().find("POST /api/v1/spool/") == std::string::npos);
}

void TestDeviceUi::serverScreens_data()
{
    wifiScreens_data();
}

void TestDeviceUi::serverScreens()
{
    QFETCH(Language, language);
    const QString suffix = u"-"_s + QString::fromUtf8(QTest::currentDataTag());
    const auto shot = [&](const char *name) { check(u"transfer-server-"_s + QString::fromUtf8(name) + suffix); };
    Screens s(language, Rc522, false, true);
    fillServer(&s.server);
    s.net();
    osd::Transfer::Answer answer;
    addServer(&s, "http://" + std::string(60, 'a') + ".local:7912/" + std::string(100, 'b'), std::string(64, 'u'));
    shot("long");
    QVERIFY(s.tap(OSC_TR("OsdUi", "Cancel")));
    QVERIFY(s.transfer->takeAnswer(&answer));
    QCOMPARE(answer.code, std::string("not_accepted"));
    QVERIFY(!s.spoolman->hasRecord());
    addServer(&s);
    shot("question");
    QVERIFY(s.contains(Address) && s.contains("hans"));
    QVERIFY(!s.contains("Blau-Wal 7")); // never shown
    QVERIFY(s.tap(OSC_TR("OsdUi", "Save")));
    shot("key"); // the card has none
    QVERIFY(!s.spoolman->hasRecord());
    s.device->now += 500;
    QVERIFY(s.tap(OSC_TR("OsdUi", "Yes")));
    QVERIFY(s.transfer->takeAnswer(&answer));
    QVERIFY(answer.saved);
    // As after typing: the tile opens the spools
    QCOMPARE(s.ui->page(), Page::Start);
    QVERIFY(tapText(&s, "Spoolman"));
    QCOMPARE(s.ui->page(), Page::Spools);
}

// No page keeps anything of the old server
// Same number on another server: another spool
void TestDeviceUi::restOfOtherServer()
{
    Screens s(Language::English, Pn5180, false, true);
    const auto rest = [&s](int grams) {
        s.server.spools = {{7, R"("name":"Jade White","material":"PLA Basic","color_hex":"FFFFFF","weight":1000,)"
                               R"("vendor":{"name":"Bambu Lab"},"settings_extruder_temp":220,"diameter":1.75)", false, {},
                            R"("remaining_weight":)" + std::to_string(grams)}};
    };
    const auto list = [&s] {
        s.ui->open(Page::Start);
        s.show();
        QVERIFY(tapText(&s, "Spoolman"));
        s.net();
    };
    rest(500);
    storeServer(&s);
    s.net();
    const std::shared_ptr<fake::TagV> tag = fake::slix2Genuine();
    FakeReaderV reader({tag});
    s.device->place(&reader);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    list();
    QVERIFY(tapStart(&s, "#7 ·"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Write")));
    QVERIFY(s.shows("500 of 1000 g"));
    addServer(&s, "http://10.0.0.7:7912", {});
    QVERIFY(s.tap(OSC_TR("OsdUi", "Save")));
    s.net();
    rest(120);
    list();
    QCOMPARE(s.spoolman->view().spools.at(0).remainingWeight, std::optional<double>(120));
    s.ui->open(Page::Form);
    s.show();
    QVERIFY(s.shows("500 of 1000 g"));
}

void TestDeviceUi::serverPagesBelow()
{
    osd::Transfer::Answer answer;
    for (const bool save : {true, false}) {
        const osc::Text button = save ? OSC_TR("OsdUi", "Save") : OSC_TR("OsdUi", "Cancel");
        const std::string other = "http://10.0.0.7:7912";
        {
            Screens s(Language::English, Rc522, false, true); // a spool of the old server
            fillServer(&s.server);
            storeServer(&s);
            s.net();
            QVERIFY(tapText(&s, "Spoolman"));
            s.net();
            QVERIFY(tapStart(&s, "#7 ·"));
            QCOMPARE(s.ui->page(), Page::Spool);
            addServer(&s, other, {});
            QVERIFY(s.tap(button));
            QCOMPARE(s.ui->page(), save ? Page::Spools : Page::Spool);
            QCOMPARE(s.spoolman->view().server, save ? other : std::string(Address));
            s.net();
            QCOMPARE(s.server.server, save ? other : std::string(Address));
        }
        {
            Screens s(Language::English, Rc522, false, true); // the form of such a spool
            fillServer(&s.server);
            storeServer(&s);
            s.net();
            QVERIFY(tapText(&s, "Spoolman"));
            s.net();
            QVERIFY(tapStart(&s, "#7 ·"));
            QVERIFY(s.tap(OSC_TR("OsdUi", "Write")));
            QCOMPARE(s.ui->page(), Page::Form);
            addServer(&s, other, {});
            QVERIFY(s.tap(button));
            QCOMPARE(s.ui->page(), Page::Form);
            s.tap(28, 56);
            QCOMPARE(s.ui->page(), save ? Page::Start : Page::Spool);
        }
        for (const bool fromSettings : {true, false}) { // while it is typed
            Screens s(Language::English, Rc522, false, true);
            fillServer(&s.server);
            s.net();
            QCOMPARE(osd::Secrets(s.card.storage(), s.vault.hooks()).write("other", {{1, "x"}}, true),
                     osd::Secrets::State::Ok); // the card has a key
            if (fromSettings) {
                s.ui->open(Page::Settings);
                s.show();
            }
            QVERIFY(tapText(&s, "Spoolman"));
            QVERIFY(s.tap(OSC_TR("OsdUi", "Address")));
            QCOMPARE(s.ui->page(), Page::SpoolmanServer);
            addServer(&s, other, {});
            QVERIFY(s.tap(button));
            QCOMPARE(s.ui->page(), !save         ? Page::SpoolmanServer
                                   : fromSettings ? Page::Settings
                                                  : Page::Spools);
            QCOMPARE(s.spoolman->hasRecord(), save);
        }
        {
            Screens s(Language::English, Rc522, false, true); // the card is pulled out
            storeServer(&s);
            s.ui->open(Page::Settings);
            s.show();
            QVERIFY(tapText(&s, "Spoolman"));
            addServer(&s, other, {});
            s.card.state = osd::Storage::State::NoCard;
            QVERIFY(s.tap(button));
            QVERIFY(s.transfer->takeAnswer(&answer));
            QCOMPARE(answer.code, std::string(save ? "no_storage" : "not_accepted"));
            QCOMPARE(s.ui->page(), Page::SpoolmanSettings);
            QCOMPARE(s.spoolman->view().server, std::string(Address));
        }
    }
}

// Appears unasked: an ongoing tap is none
void TestDeviceUi::transferTooEarly()
{
    Screens s;
    addTransfer(&s, somePasswords());
    s.device->now -= 500;
    QVERIFY(s.tap(OSC_TR("OsdUi", "Save"))); // 500 ms after it appeared
    QCOMPARE(s.transfer->asks(), osd::Transfer::Asks::Save);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Save"))); // 1000 ms
    QCOMPARE(s.transfer->asks(), osd::Transfer::Asks::Key);
}

// A tap just before the question starts nothing
void TestDeviceUi::transferLateTap()
{
    Screens s(Language::English, Rc522, false, true);
    fillServer(&s.server);
    storeServer(&s);
    s.net();
    FakeNtag tag(u"NTAG215"_s);
    tag.uid = QString::fromUtf8(Uid);
    s.device->place(&tag);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    QVERIFY(tapText(&s, "Spoolman"));
    s.net();
    QVERIFY(tapStart(&s, "#7 ·"));
    s.net();
    QVERIFY(s.shows("Link") && s.shows("not linked"));
    s.server.calls();
    s.device->now += 1000; // the page is no surprise
    s.press(237, 368);
    addServer(&s, "http://10.0.0.7:7912", {});
    QCOMPARE(s.ui->page(), Page::Spool);
    QVERIFY(!s.spoolman->isWriting());
    s.net();
    QCOMPARE(s.server.calls(), "");
    // "Save" was for the question before
    s.press(160, 368);
    s.transfer->cancel();
    osd::Transfer::Answer answer;
    QVERIFY(s.transfer->takeAnswer(&answer));
    addServer(&s, "http://10.0.0.8:7912", {});
    QCOMPARE(s.transfer->asks(), osd::Transfer::Asks::Save);
    QVERIFY(s.contains("http://10.0.0.8:7912"));
    QCOMPARE(s.spoolman->view().server, std::string(Address));
    s.device->now += 500;
    s.tap(160, 368);
    QCOMPARE(s.spoolman->view().server, "http://10.0.0.8:7912");
}

// The page below changes under the question
void TestDeviceUi::transferPagesBelow()
{
    const osc::pwexport::Content one = {{{"Neu", "abcd", "ef"}}, {}, {}};
    for (const bool save : {true, false}) {
        const osc::Text button = save ? OSC_TR("OsdUi", "Save") : OSC_TR("OsdUi", "Cancel");
        {
            Screens s; // the search ends
            storePasswords(&s);
            s.ui->open(Page::Settings);
            s.show();
            QVERIFY(s.tap(WifiTitle));
            QCOMPARE(s.ui->page(), Page::Wifi);
            addTransfer(&s, one);
            s.radio.done(true);
            s.air();
            QVERIFY(s.contains("Save this tag password on the device?"));
            QVERIFY(s.tap(button));
            QCOMPARE(s.ui->page(), Page::Wifi);
            QVERIFY(s.shows("Hidden network ..."));
        }
        for (const bool deleting : {false, true}) { // the card is pulled out
            Screens s;
            storePasswords(&s);
            s.ui->open(Page::Settings);
            s.show();
            QVERIFY(s.tap(OSC_TR("OsdUi", "Tag passwords")));
            QVERIFY(s.tap(osc::Text("", "Regal")));
            if (deleting)
                QVERIFY(s.tap(OSC_TR("OsdUi", "Delete")));
            addTransfer(&s, one);
            s.card.state = osd::Storage::State::NoCard;
            QVERIFY(s.tap(button));
            QCOMPARE(s.ui->page(), Page::TagPasswords);
            QVERIFY(s.contains("No microSD card found."));
        }
    }
    Screens s; // the question brings the key a password awaits
    pickJadeWhite(&s);
    QVERIFY(s.tap(ProtectionRow));
    QVERIFY(s.tap(PasswordRow));
    QVERIFY(s.tap(NewRow));
    QVERIFY(s.key(u"OK"_s));
    QCOMPARE(s.ui->page(), Page::PasswordCreate);
    addTransfer(&s, one);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Save")));
    s.device->now += 500;
    QVERIFY(s.tap(OSC_TR("OsdUi", "Yes")));
    QCOMPARE(s.ui->page(), Page::PasswordName);
    QVERIFY(s.shows("Password 1"));
    QVERIFY(s.key(u"OK"_s));
    QCOMPARE(s.ui->page(), Page::Form);
}

void TestDeviceUi::updateScreens_data()
{
    wifiScreens_data();
}

void TestDeviceUi::updateScreens()
{
    QFETCH(Language, language);
    const QString suffix = u"-"_s + QString::fromUtf8(QTest::currentDataTag());
    const auto shot = [&](const char *name) { check(u"update-"_s + QString::fromUtf8(name) + suffix); };
    const osc::Text cancel = OSC_TR("OsdUi", "Cancel");
    Screens s(language, Rc522, true);
    const auto next = [&s] {
        s.update->tick(s.device->now);
        s.show();
    };
    s.ui->open(Page::Settings);
    s.show();
    QVERIFY(tapFirmware(&s));
    QCOMPARE(s.ui->page(), Page::Firmware);
    shot("offline"); // looks at once
    QVERIFY(s.releases.asked.empty());
    s.radio.address();
    s.air();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Try again")));
    shot("looking");
    QCOMPARE(s.releases.asked.size(), size_t(1));
    s.releases.offers(1005);
    next();
    shot("same");
    QVERIFY(!s.tap(OSC_TR("OsdUi", "Install")));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Look again")));
    s.releases.offers(1004);
    next();
    shot("older");
    QVERIFY(!s.tap(OSC_TR("OsdUi", "Install")));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Look again")));
    s.releases.offers(0);
    next();
    shot("untold");
    QVERIFY(s.tap(cancel));
    QCOMPARE(s.ui->page(), Page::Settings);
    const size_t asked = s.releases.asked.size();
    QVERIFY(tapFirmware(&s));
    QCOMPARE(s.releases.asked.size(), asked + 1);
    // Cancelling the search leaves the page
    QVERIFY(s.tap(cancel));
    QCOMPARE(s.ui->page(), Page::Settings);
    QCOMPARE(s.releases.abandoned, 1);
    QVERIFY(tapFirmware(&s));
    s.releases.offers(1006);
    next();
    shot("found");
    QVERIFY(s.tap(OSC_TR("OsdUi", "Install")));
    shot("loading-0");
    s.releases.loaded = 1520176;
    next();
    shot("loading-half");
    QVERIFY(s.contains(language == Language::German ? "1,6 von 3,1 MB" : "1.6 of 3.1 MB"));
    s.tap(28, 56); // no way back now
    QCOMPARE(s.ui->page(), Page::Firmware);
    QVERIFY(s.tap(cancel));
    QCOMPARE(s.releases.abandoned, 2);
    QCOMPARE(s.update->view().state, osd::UpdateView::State::Idle);
    QCOMPARE(s.ui->page(), Page::Settings);
    QVERIFY(tapFirmware(&s));
    s.releases.offers(1006);
    next();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Install")));
    s.releases.reply = osd::UpdatePort::Reply{200, {}, osc::onlineText(osc::Online::Damaged), {}};
    next();
    shot("damaged");
    QVERIFY(s.tap(OSC_TR("OsdUi", "Try again")));
    s.releases.offers(1006);
    next();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Install")));
    s.releases.reply = osd::UpdatePort::Reply{200, {}, {}, {}};
    next();
    shot("done");
    s.tap(28, 56);
    QCOMPARE(s.ui->page(), Page::Firmware);
}

// First start after an update
void TestDeviceUi::updateTried()
{
    using Note = osd::FirmwareNote;
    for (const bool worked : {true, false}) {
        Screens s(Language::English, Rc522, false, false, worked ? Note::Checking : Note::WentBack);
        s.ui->open(Page::Firmware);
        s.show();
        if (worked) {
            // It may still go back
            check(u"update-checking"_s);
            QVERIFY(s.contains("Checking the new version. Leave the device switched on."));
            QVERIFY(!s.contains("The update worked."));
            QVERIFY(!s.shows("OK"));
            QCOMPARE(s.update->view().state, osd::UpdateView::State::Idle);
            s.tap(28, 56);
            QVERIFY(tapFirmware(&s)); // not read yet
            QVERIFY(s.contains("Checking the new version."));
        }
        s.ui->confirmed();
        s.show();
        check(worked ? u"update-worked"_s : u"update-went-back"_s);
        QCOMPARE(s.contains("The update worked."), worked);
        QCOMPARE(s.contains("The new firmware did not finish its first start. The device went back to v1005."), !worked);
        QVERIFY(s.tap(osc::Text("", "OK")));
        QCOMPARE(s.ui->page(), Page::Settings);
        QVERIFY(tapFirmware(&s)); // told once
        QVERIFY(!s.contains("The update worked."));
        QVERIFY(!s.contains("first start"));
    }
}

void TestDeviceUi::updateFromPc_data()
{
    wifiScreens_data();
}

void TestDeviceUi::updateFromPc()
{
    QFETCH(Language, language);
    const QString suffix = u"-"_s + QString::fromUtf8(QTest::currentDataTag());
    Screens s(language, Rc522, true);
    // Shown wherever the user is
    s.ui->open(Page::Settings);
    s.show();
    s.update->fromPc(1048576, 3040352);
    s.show();
    QCOMPARE(s.ui->page(), Page::Firmware);
    check(u"update-from-pc"_s + suffix);
    QVERIFY(s.contains(language == Language::German ? "1,1 von 3,1 MB" : "1.1 of 3.1 MB"));
    QVERIFY(!s.tap(OSC_TR("OsdUi", "Cancel")));
    s.tap(28, 56); // no way back now
    QCOMPARE(s.ui->page(), Page::Firmware);
    s.update->fromPc(2080000, 3040352);
    s.show();
    QVERIFY(s.contains(language == Language::German ? "2,1 von 3,1 MB" : "2.1 of 3.1 MB"));
    s.update->fromPc(0, 0);
    s.show();
    check(u"update-from-pc-broken"_s + suffix);
    s.tap(28, 56);
    QCOMPARE(s.ui->page(), Page::Settings);
}

void TestDeviceUi::soundScreens_data()
{
    wifiScreens_data();
}

void TestDeviceUi::soundScreens()
{
    QFETCH(Language, language);
    const QString suffix = u"-"_s + QString::fromUtf8(QTest::currentDataTag());
    const std::vector<std::uint8_t> before = osd::SoundSettings().save();
    Screens s(language);
    s.tap(292, 56);
    QVERIFY(s.shows("60 %"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Tones")));
    check(u"tones"_s + suffix);
    // Each event has its tone; tapping plays it
    QVERIFY(s.tap(OSC_TR("OsdUi", "Refused or error")));
    check(u"tones-choice"_s + suffix);
    QVERIFY(s.find(QString::fromStdString(osd::texts::render(OSC_TR("OsdUi", "Refused or error"))))); // not shortened
    // The list keeps its place
    lv_obj_t *last = s.find(QString::fromStdString(osd::texts::render(OSC_TR("OsdUi", "Double beep"))));
    QVERIFY(last);
    lv_obj_scroll_to_view_recursive(last, LV_ANIM_OFF);
    s.show();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Double beep")));
    QCOMPARE(s.played.back(), (std::pair<int, int>{7, 3}));
    last = s.find(QString::fromStdString(osd::texts::render(OSC_TR("OsdUi", "Double beep"))));
    lv_area_t place;
    lv_obj_get_coords(last, &place);
    QVERIFY2(place.y2 < 480, qPrintable(QString::number(place.y2)));
    s.played.clear();
    lv_obj_scroll_to_view_recursive(s.find(QString::fromStdString(osd::texts::render(OSC_TR("OsdUi", "Off")))), LV_ANIM_OFF);
    s.show();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Falling")));
    QCOMPARE(s.played, (std::vector<std::pair<int, int>>{{5, 3}}));
    QCOMPARE(s.sounds.tones, (std::array<std::uint8_t, 5>{1, 2, 5, 4, 7}));
    QCOMPARE(s.ui->page(), Page::Sound); // to compare them
    QVERIFY(s.tap(OSC_TR("OsdUi", "Off")));
    QCOMPARE(s.played.size(), size_t(1));
    QCOMPARE(s.sounds.tones[2], 0);
    s.tap(28, 56);
    QCOMPARE(s.ui->page(), Page::Sounds);
    // The volume plays the tone for success
    QVERIFY(s.tap(OSC_TR("OsdUi", "Volume")));
    check(u"tones-volume"_s + suffix);
    QVERIFY(s.tap(osc::Text("", "100 %")));
    QCOMPARE(s.played.back(), (std::pair<int, int>{2, 5}));
    QCOMPARE(s.sounds.volume, 5);
    // Off for all; each keeps its tone
    const std::array<std::uint8_t, 5> chosen = s.sounds.tones;
    s.played.clear();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Off")));
    QVERIFY(s.played.empty());
    QVERIFY(s.sounds.isSilent());
    QCOMPARE(s.sounds.tones, chosen);
    s.tap(28, 56);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Success")));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Rising")));
    QVERIFY(s.played.empty());
    s.tap(28, 56);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Volume")));
    QVERIFY(s.tap(osc::Text("", "100 %")));
    QVERIFY(!s.sounds.isSilent());
    s.tap(28, 56);
    for (const osc::Text &event : {OSC_TR("OsdUi", "Tag placed"), OSC_TR("OsdUi", "Success"), OSC_TR("OsdUi", "Question"),
                                   OSC_TR("OsdUi", "Contact lost")}) {
        QVERIFY(s.tap(event));
        QVERIFY(s.tap(OSC_TR("OsdUi", "Off")));
        s.tap(28, 56);
    }
    // The sound during it, played for a moment
    QVERIFY(!s.sounds.isSilent());
    s.played.clear();
    QVERIFY(s.tap(OSC_TR("OsdUi", "In progress")));
    check(u"tones-running"_s + suffix);
    for (const auto &[name, number] : {std::pair(OSC_TR("OsdUi", "Crackling"), 4), std::pair(OSC_TR("OsdUi", "Electric arc"), 1),
                                       std::pair(OSC_TR("OsdUi", "Off"), 0)}) {
        QVERIFY(s.tap(name));
        QCOMPARE(s.tried.back(), (std::pair<int, int>{number, 5}));
        QCOMPARE(s.sounds.running, number);
        QCOMPARE(s.ui->page(), Page::Sound);
    }
    QCOMPARE(s.tried.size(), size_t(3));
    QVERIFY(s.played.empty());
    s.tap(28, 56);
    QVERIFY(s.sounds.isSilent());
    // Without a success tone the volume still sounds
    QVERIFY(s.tap(OSC_TR("OsdUi", "Volume")));
    QVERIFY(s.tap(osc::Text("", "20 %")));
    QCOMPARE(s.played.back(), (std::pair<int, int>{2, 1}));
    s.tap(28, 56);
    s.tap(28, 56);
    QCOMPARE(s.ui->page(), Page::Settings);
    QVERIFY(!s.contains("20 %")); // the row says "Off"
    QCOMPARE(osd::SoundSettings().save(), before);
}

void TestDeviceUi::protectionScreens_data()
{
    wifiScreens_data();
}

void TestDeviceUi::protectionScreens()
{
    QFETCH(Language, language);
    const QString suffix = u"-"_s + QString::fromUtf8(QTest::currentDataTag());
    const auto shot = [&](const char *name, bool mayShorten = false) {
        check(u"protection-"_s + QString::fromUtf8(name) + suffix, mayShorten);
    };
    const osc::Text yes = OSC_TR("OsdUi", "Yes"), again = OSC_TR("OsdUi", "Try again");
    Screens s(language, Rc522, true);
    FakeNtag tag(u"NTAG215"_s);
    pickJadeWhite(&s);
    QVERIFY(s.tap(ProtectionRow));
    shot("page");
    QVERIFY(s.tap(PasswordRow));
    shot("choice-empty");
    QVERIFY(s.tap(NewRow));
    shot("name");
    s.card.files.clear(); // the key of the Wi-Fi
    QVERIFY(s.key(u"OK"_s));
    shot("key-question");
    s.card.fault = osd::Storage::Written::Failed;
    QVERIFY(s.tap(yes));
    shot("key-not-saved");
    s.card.fault = osd::Storage::Written::Ok;
    QVERIFY(s.tap(again));
    QVERIFY(s.tap(yes));
    shot("form");
    storePasswords(&s, false);
    QVERIFY(s.tap(ProtectionRow));
    shot("page-password");
    QVERIFY(s.tap(PasswordRow));
    shot("choice", true);
    s.tap(160, 116 + 56 * 3);
    shot("form-long", true);
    QVERIFY(s.tap(ProtectionRow));
    QVERIFY(s.tap(PasswordRow));
    QVERIFY(s.tap(NewRow));
    QVERIFY(typeExact(&s, u"x"_s));
    s.key(QString::fromUtf8(LV_SYMBOL_BACKSPACE));
    shot("name-2");
    s.tap(28, 56);
    s.tap(160, 116 + 56);
    s.device->place(&tag);
    s.tap(160, 440);
    QVERIFY(s.until([&] { return s.device->session.view().state == State::Done; }));
    shot("done");
    QVERIFY(s.tap(plain("OK")));
    s.tap(28, 56);
    s.ui->openForm(osd::ui::Ui::Format::OpenSpool);
    s.show();
    s.tap(160, 440);
    QVERIFY(s.until([&] { return s.device->session.view().state == State::Ask; }));
    shot("remove-question");
    QVERIFY(s.tap(OSC_TR("OsdUi", "Cancel")));
    s.card.state = osd::Storage::State::NoCard;
    s.tap(160, 440);
    QVERIFY(s.until([&] { return s.device->session.view().state == State::Refused; }));
    shot("refused-no-card");
    QVERIFY(s.tap(OSC_TR("OsdUi", "Cancel")) || s.tap(plain("OK")) || (s.tap(80, 440), true));
    s.ui->openForm(osd::ui::Ui::Format::OpenSpool);
    s.show();
    QVERIFY(s.tap(ProtectionRow));
    QVERIFY(s.tap(PasswordRow));
    shot("choice-no-card");
}

void TestDeviceUi::protectionByTouch()
{
    Screens s;
    FakeNtag tag(u"NTAG215"_s);
    s.device->place(&tag);
    pickJadeWhite(&s);
    QVERIFY(s.tap(ProtectionRow));
    QVERIFY(s.tap(PasswordRow));
    QVERIFY(s.tap(NewRow));
    QVERIFY(s.shows("Password 1"));
    for (int i = 0; i < 10; ++i)
        s.key(QString::fromUtf8(LV_SYMBOL_BACKSPACE));
    QVERIFY(s.key(u"OK"_s)); // empty
    QCOMPARE(s.ui->page(), Page::PasswordName);
    QVERIFY(typeExact(&s, u"Shelf "_s));
    QVERIFY(s.key(u"OK"_s)); // blank at the end
    QCOMPARE(s.ui->page(), Page::PasswordName);
    QVERIFY(typeExact(&s, u"3"_s));
    QVERIFY(s.key(u"OK"_s));
    // No: nothing is saved, the name stays
    QVERIFY(s.contains("Save tag passwords?"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "No")));
    QCOMPARE(s.ui->page(), Page::PasswordName);
    QVERIFY(s.shows("Shelf 3"));
    QVERIFY(!s.passwords->stored() && s.card.files.empty());
    QVERIFY(s.key(u"OK"_s));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Yes")));
    QCOMPARE(s.ui->page(), Page::Form);
    QVERIFY(s.shows("“Shelf 3”"));
    QVERIFY(!s.passwords->isOpen());
    s.tap(160, 440);
    QVERIFY(s.until([&] { return s.device->session.view().state == State::Done; }));
    QVERIFY(s.contains("(saved)"));
    QCOMPARE(tag.auth0, int(osc::ntag::ProtectFromPage));
    QVERIFY(tag.pwd != QByteArray(4, char(0xFF)));
    const QByteArray digits = tag.pwd;
    // Leaving the page forgets the choice
    QVERIFY(s.tap(plain("OK")));
    QVERIFY(s.shows("“Shelf 3”"));
    s.tap(28, 56);
    s.ui->openForm(osd::ui::Ui::Format::OpenSpool);
    s.show();
    QVERIFY(!s.shows("“Shelf 3”"));
    FakeNtag other(u"NTAG215"_s);
    other.uid = u"04A1B2C3D4E5FF"_s;
    s.device->place(&other);
    s.tap(160, 440);
    QVERIFY(s.until([&] { return s.device->session.view().state == State::Done; }));
    QVERIFY(!s.contains("Shelf 3"));
    QVERIFY(s.tap(plain("OK")));
    s.device->place(&tag);
    // The name is taken
    QVERIFY(s.tap(ProtectionRow));
    QVERIFY(s.tap(PasswordRow));
    QVERIFY(s.contains("Tags: 1 · not exported yet"));
    QVERIFY(s.tap(NewRow));
    for (int i = 0; i < 10; ++i)
        s.key(QString::fromUtf8(LV_SYMBOL_BACKSPACE));
    QVERIFY(typeExact(&s, u"Shelf 3"_s));
    QVERIFY(s.key(u"OK"_s));
    QCOMPARE(s.ui->page(), Page::PasswordName);
    QVERIFY(s.shows("This name is taken."));
    QVERIFY(typeExact(&s, u"b"_s));
    QVERIFY(s.key(u"OK"_s));
    QCOMPARE(s.ui->page(), Page::Form);
    s.tap(160, 440);
    QVERIFY(s.until([&] { return s.device->session.view().state == State::Done; }));
    QVERIFY(tag.pwd != digits);
    // The reset tile knows it
    QVERIFY(s.tap(plain("OK")));
    s.tap(28, 56);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    QVERIFY(s.device->session.view().card.canReset);
    QVERIFY(s.tap(osc::tagreset::Flow::title()));
    QVERIFY(s.until([&] { return s.device->session.view().state == State::Ask; }));
    QVERIFY(!s.device->session.view().question.text.isEmpty());
    s.device->session.answer(true, s.device->now);
    QVERIFY(s.until([&] { return s.device->session.view().state == State::Done; }));
    QCOMPARE(tag.auth0, 0xFF);
}

// The tag lies while card or password comes
void TestDeviceUi::protectionLater()
{
    Screens s;
    storePasswords(&s, true);
    FakeNtag tag(u"NTAG215"_s);
    tag.uid = u"04A1B2C3D4E5F6"_s;
    tag.auth0 = 4;
    tag.pwd = QByteArray::fromHex("11223344");
    s.card.state = osd::Storage::State::NoCard;
    s.device->place(&tag);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    const osc::Text reset = osc::tagreset::Flow::title();
    QVERIFY(s.tap(reset));
    QVERIFY(s.until([&] { return s.device->session.view().state == State::Refused; }));
    QVERIFY(s.contains("No microSD card found."));
    s.tap(80, 440);
    QCOMPARE(s.ui->page(), Page::Start);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    s.card.state = osd::Storage::State::Ready;
    QVERIFY(!s.device->session.view().card.canReset);
    QVERIFY(s.tap(reset));
    QVERIFY(s.until([&] { return s.device->session.view().state == State::Ask; }));
    s.tap(160, 440);
    QCOMPARE(s.ui->page(), Page::Start);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    QVERIFY(s.device->session.view().card.canReset);
    // Deleted meanwhile, then imported again
    for (const bool stored : {false, true}) {
        s.passwords->eraseAll();
        if (stored)
            storePasswords(&s, true);
        s.ui->open(Page::Settings);
        s.show();
        QVERIFY(s.tap(OSC_TR("OsdUi", "Tag passwords")));
        s.tap(28, 56);
        s.tap(28, 56);
        QCOMPARE(s.ui->page(), Page::Start);
        s.device->run(3000);
        s.show();
        QCOMPARE(s.device->session.view().card.canReset, stored);
    }
}

void TestDeviceUi::protectionNoCard()
{
    Screens s;
    s.card.state = osd::Storage::State::NoCard;
    pickJadeWhite(&s);
    QVERIFY(s.tap(ProtectionRow));
    QVERIFY(s.tap(PasswordRow));
    QVERIFY(s.tap(NewRow)); // nothing saved: no card needed yet
    QVERIFY(s.key(u"OK"_s));
    QCOMPARE(s.ui->page(), Page::PasswordCreate);
    QVERIFY(s.contains("No microSD card found."));
    s.card.state = osd::Storage::State::Ready;
    QVERIFY(s.tap(OSC_TR("OsdUi", "Try again")));
    QVERIFY(s.contains("Save tag passwords?"));
    s.vault.radio = false;
    QVERIFY(s.tap(OSC_TR("OsdUi", "Yes")));
    QVERIFY(s.contains("No secure random numbers."));
    s.tap(28, 56);
    QCOMPARE(s.ui->page(), Page::PasswordName);
    QVERIFY(s.shows("Password 1"));
    s.vault.radio = true;
    QVERIFY(s.key(u"OK"_s));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Yes")));
    QCOMPARE(s.ui->page(), Page::Form);
    // Double tap: no password from the list
    for (int i = 0; i < 6; ++i) {
        s.passwords->open();
        QCOMPARE(s.passwords->create("More " + std::to_string(i), true), osd::Secrets::State::Ok);
        s.passwords->close();
    }
    s.card.state = osd::Storage::State::NoCard;
    QVERIFY(s.tap(ProtectionRow));
    QVERIFY(s.tap(PasswordRow));
    s.card.state = osd::Storage::State::Ready;
    s.tapTwice(160, 440);
    QCOMPARE(s.ui->page(), Page::PasswordChoice);
    s.tap(28, 56);
    s.tap(28, 56);
    QCOMPARE(s.ui->page(), Page::Form);
    // Saved ones need it
    s.card.state = osd::Storage::State::NoCard;
    QVERIFY(s.tap(ProtectionRow));
    QVERIFY(s.tap(PasswordRow));
    QVERIFY(s.contains("No microSD card found."));
    s.card.state = osd::Storage::State::Ready;
    QVERIFY(s.tap(OSC_TR("OsdUi", "Try again")));
    QVERIFY(s.contains("Tags: 0 · not exported yet"));
    s.tap(28, 56);
    QCOMPARE(s.ui->page(), Page::Protection);
    QVERIFY(s.tap(OSC_TR("NtagProtectionBox", "None")));
    QVERIFY(s.shows("none"));
}

// The form names the card until read
void TestDeviceUi::protectionCardLater()
{
    Screens s;
    storePasswords(&s, true);
    FakeNtag tag(u"NTAG215"_s);
    tag.uid = u"04A1B2C3D4E5F6"_s;
    tag.auth0 = 4;
    tag.pwd = QByteArray::fromHex("11223344");
    pickJadeWhite(&s);
    s.card.state = osd::Storage::State::NoCard;
    s.device->place(&tag);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    QVERIFY(s.contains("No microSD card found."));
    s.card.state = osd::Storage::State::Ready;
    QVERIFY(s.tap(ProtectionRow));
    QVERIFY(s.tap(PasswordRow));
    s.tap(28, 56);
    s.tap(28, 56);
    QCOMPARE(s.ui->page(), Page::Form);
    s.device->run(3000);
    s.show();
    QVERIFY(!s.contains("No microSD card found."));
    QVERIFY(!s.contains("Not for the tag"));
}

void TestDeviceUi::modesAnyChoice_data()
{
    wifiScreens_data();
}

void TestDeviceUi::modesAnyChoice()
{
    QFETCH(Language, language);
    const QString suffix = u"-"_s + QString::fromUtf8(QTest::currentDataTag());
    const osc::Text names[] = {OSC_TR("OsdUi", "Write OpenSpool"), osc::tagreset::Flow::title(),
                               OSC_TR("OsdUi", "Write OpenPrintTag"), osc::Text(), // used up
                               osc::Text("", "Spoolman"), OSC_TR("OsdUi", "Write Bambu Lab"),
                               OSC_TR("OsdUi", "Write TigerTag")};
    FakeNtag tag(u"NTAG215"_s);
    Screens s(language, EveryMode, false, true, osd::FirmwareNote::None, true);
    s.hidden = 0;
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::None; }));
    for (const bool present : {false, true}) {
        if (present) {
            s.device->place(&tag);
            QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
        }
        for (std::uint32_t modes = 0; modes < 128; ++modes) {
            if (modes & 8)
                continue;
            s.ui->open(Page::Modes);
            s.show();
            for (int i = 0; i < 7; ++i) {
                if (i != 3 && (modes >> i & 1) == (s.hidden >> i & 1))
                    QVERIFY(s.tap(names[i]));
            }
            QCOMPARE(s.hidden, ~modes & 119);
            s.ui->open(Page::Start);
            s.show();
            check(u"modes-%1%2"_s.arg(modes, 3, 10, u'0').arg(present ? u"-tag"_s : QString()) + suffix);
            QCOMPARE(s.shows("Spoolman"), (modes & 16) != 0);
            const osc::Text off = OSC_TR("OsdUi", "All modes are turned off in the settings.");
            QCOMPARE(s.find(QString::fromStdString(osd::texts::render(off))) != nullptr, modes == 0);
        }
    }
    s.ui->open(Page::Modes);
    s.show();
    check(u"modes-page"_s + suffix);
    s.tap(28, 56);
    check(u"modes-settings"_s + suffix);
}

// Every format: one tile, its name, way back
void TestDeviceUi::formatsAlike()
{
    Screens s(Language::English, EveryMode, false, true, osd::FirmwareNote::None, true);
    smallCollection(&s.card);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::None; }));
    s.ui->open(Page::Modes);
    s.show();
    for (const char *format : {"OpenSpool", "OpenPrintTag", "TigerTag", "Bambu Lab"}) {
        int entries = 0;
        for (lv_obj_t *label : s.labels())
            entries += s.text(label).contains(QString::fromUtf8(format));
        QCOMPARE(entries, 1);
        QVERIFY(s.shows((QByteArray("Write ") + format).constData()));
    }
    for (const char *format : {"OpenSpool", "OpenPrintTag", "TigerTag", "Bambu Lab"}) {
        s.ui->open(Page::Start);
        s.show();
        int tiles = 0;
        for (lv_obj_t *label : s.labels())
            tiles += s.text(label).contains(QString::fromUtf8(format));
        QCOMPARE(tiles, 1);
        QVERIFY(s.tap(plain(format)));
        s.read();
        QVERIFY(s.ui->page() != Page::Start);
        QVERIFY(s.shows(format)); // header
        s.tap(28, 56);
        QCOMPARE(s.ui->page(), Page::Start);
    }
}

// Turned off: offered nowhere
void TestDeviceUi::modesOff()
{
    Screens s(Language::English, Rc522, false, true);
    fillServer(&s.server);
    storeServer(&s);
    s.net();
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::None; }));
    s.ui->open(Page::Settings);
    s.show();
    QVERIFY(s.shows("4 of 4")); // without OpenPrintTag
    QVERIFY(s.tap(OSC_TR("OsdUi", "Start screen")));
    QVERIFY(!s.shows("Write OpenPrintTag"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Write OpenSpool")));
    QVERIFY(s.tap(osc::tagreset::Flow::title()));
    QCOMPARE(s.hidden, 3u);
    s.tap(28, 56);
    QVERIFY(s.shows("2 of 4"));
    s.tap(28, 56);
    QVERIFY(!s.shows("Write OpenSpool") && !s.shows("Reset tag") && s.shows("Write Bambu Lab"));
    QVERIFY(tapText(&s, "Spoolman"));
    s.net();
    QVERIFY(tapStart(&s, "#7 ·"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Write"))); // is off
    QCOMPARE(s.ui->page(), Page::Spool);
    // And on again
    s.ui->open(Page::Modes);
    s.show();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Write OpenSpool")));
    QCOMPARE(s.hidden, 2u);
    s.ui->open(Page::Spool);
    s.show();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Write")));
    QCOMPARE(s.ui->page(), Page::Form);
}

namespace {

// Card with the invented products of tests/tigertag
// Newer than the built-in names, which lack them
void fillTiger(FakeCard *card, const std::function<void(QMap<QByteArray, QByteArray> *files)> &change = {})
{
    FakeOriginals web;
    web.use(osd::DataKind::TigerTag, QStringLiteral(TIGERTAG_VECTORS "/source"));
    web.setDate(osd::DataKind::TigerTag, u"2099-01-02T03:04:05Z"_s);
    if (change)
        change(&web.git[osd::DataKind::TigerTag].files);
    web.put(osd::DataKind::TigerTag, &card->files);
}

// A maker's products are read after drawing
void loaded(Screens *s)
{
    s->device->now += 500;
    s->show();
    s->show();
}

// Asks as for a certified, unforgeable tag
class CertifiedMode : public osd::Mode
{
public:
    osc::Text title() const override { return OSC_TR("OsdMode", "Write"); }
    osc::Text subtitle() const override { return gateName(); }
    osc::Text gateName() const override { return osc::Text("", "TigerTag"); }
    osd::Subject subject() const override { return {"Acme 3D PLA · Black", "010203"}; }
    bool start(osc::Text *error) override
    {
        osc::tiger::Data d;
        d.kind = osc::tiger::Kind::Plus;
        d.product = 10;
        d.material = 100;
        d.diameter = osc::tiger::Diameter175;
        d.measure = 1000;
        d.unit = osc::tiger::UnitGram;
        return m_flow.start(d, error);
    }
    std::vector<osc::Text> check(const osc::taganalysis::Report &report) override
    {
        osc::taganalysis::Report certified = report;
        certified.tigerSignature = osc::tiger::Signature::Valid;
        return m_flow.check(certified);
    }
    osc::FlowNext refused(const std::string &code, const osc::Text &text) override { return m_flow.refused(code, text); }
    osc::FlowNext cleared() override { return m_flow.cleared(); }
    osc::FlowNext answered(bool yes) override { return m_flow.answered(yes); }

private:
    osc::tigertag::WriteFlow m_flow;
};

std::unique_ptr<Screens> tigerScreens(Language language, bool withProducts)
{
    auto s = std::make_unique<Screens>(language, Rc522, false, false, osd::FirmwareNote::None, true);
    // One name has a character no font has
    const auto change = [](QMap<QByteArray, QByteArray> *files) {
        (*files)["database/brands/id_acme.json"].replace("\xE8\xB5\xA4", "\xE2\x84\xA2"); // but this one
    };
    if (withProducts)
        fillTiger(&s->card, change);
    s->tiger.load();
    return s;
}

} // namespace

void TestDeviceUi::tigerTagScreens_data()
{
    wifiScreens_data();
}

void TestDeviceUi::tigerTagScreens()
{
    QFETCH(Language, language);
    const QString suffix = u"-"_s + QString::fromUtf8(QTest::currentDataTag());
    const auto shot = [&](const char *name) { check(u"tiger-"_s + QString::fromUtf8(name) + suffix); };
    const std::unique_ptr<Screens> own = tigerScreens(language, false);
    Screens &s = *own;
    FakeNtag tag(u"NTAG213"_s);
    s.device->place(&tag);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Write TigerTag")));
    shot("form-empty");
    QVERIFY(s.tap(OSC_TR("OsdUi", "not loaded")));
    QCOMPARE(s.ui->page(), Page::Databases);
    s.tap(28, 56);
    QCOMPARE(s.ui->page(), Page::Form);
    pickJadeWhite(&s);
    shot("form-own");
    s.drag(400, 190);
    lvgl(1000);
    shot("form-own-end");
    s.drag(190, 400);
    lvgl(1000);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Material")));
    shot("materials");
    s.ui->open(Page::Form);
    s.show();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Finish")));
    shot("finishes");
    // Stopping the rolling list picks nothing
    s.drag(440, 150, 40);
    s.tap(160, 300);
    QVERIFY(s.ui->page() == Page::TigerFinishes);
    s.ui->open(Page::Diameter);
    s.show();
    shot("diameter");
    s.ui->open(Page::Start);
    s.show();
    shot("start-fits");
    s.ui->open(Page::Form);
    s.show();
    s.tap(160, 440);
    QVERIFY(s.until([&] { return s.device->session.view().state == State::Done; }));
    shot("done");
    QVERIFY(s.tap(plain("OK")));
    s.ui->open(Page::Start);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    shot("start-card");
    s.ui->open(Page::Tag);
    s.show();
    shot("tag-own");
    s.device->session.begin(std::make_shared<CertifiedMode>(), s.device->now);
    QVERIFY(s.until([&] { return s.device->session.view().state == State::Ask; }));
    shot("certified");
    const int before = tag.writes;
    s.tap(160, 367); // not without the tick
    QCOMPARE(s.device->session.view().state, State::Ask);
    s.tap(80, 440);
    QCOMPARE(tag.writes, before);
    QCOMPARE(s.device->session.view().state, State::None);

    // With products
    const std::unique_ptr<Screens> full = tigerScreens(language, true);
    Screens &p = *full;
    p.device->place(&tag);
    QVERIFY(p.until([&] { return p.device->session.view().tag == Tag::Present; }));
    p.tap(80, 340); // the card says TigerTag, too
    p.tap(160, 130);
    check(u"tiger-brands"_s + suffix, true);
    QVERIFY(p.tap(plain("Acme 3D")));
    check(u"tiger-reading"_s + suffix);
    loaded(&p);
    check(u"tiger-products"_s + suffix, true);
    QVERIFY(p.tap(plain("Black")));
    check(u"tiger-form-product"_s + suffix, true);
    p.tap(160, 440);
    QVERIFY(p.until([&] { return p.device->session.view().state == State::Done; }));
    check(u"tiger-done-product"_s + suffix);
    QVERIFY(p.tap(plain("OK")));
    QVERIFY(!p.shows(osd::texts::render(OSC_TR("OsdUi", "Products")).c_str()));
    QVERIFY(p.until([&] { return p.device->session.view().tag == Tag::Present; }));
    p.ui->open(Page::Settings);
    p.show();
    check(u"tiger-settings"_s + suffix);
    QVERIFY(p.tap(OSC_TR("OsdUi", "Databases")));
    QCOMPARE(p.ui->page(), Page::Databases);
    p.tap(28, 56);
    QCOMPARE(p.ui->page(), Page::Settings);
    p.ui->open(Page::Tag);
    p.show();
    check(u"tiger-tag-product"_s + suffix, true);
}

// Products of the card, by touch
void TestDeviceUi::tigerTagProducts()
{
    const std::unique_ptr<Screens> screens = tigerScreens(Language::English, true);
    Screens &s = *screens;
    FakeNtag tag(u"NTAG213"_s);
    s.device->place(&tag);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Write TigerTag")));
    s.tap(160, 130);
    QCOMPARE(s.ui->page(), Page::TigerBrands);
    QVERIFY(s.shows("Acme 3D") && s.shows("Own values ..."));
    s.tap(160, 116);
    QVERIFY(s.type(u"acm"_s));
    QVERIFY(s.tap(plain("Acme 3D")));
    loaded(&s);
    QCOMPARE(s.ui->page(), Page::TigerProducts);
    s.tap(160, 116);
    QVERIFY(s.type(u"three"_s));
    QVERIFY(s.tap(plain("Three colours")));
    QCOMPARE(s.ui->page(), Page::Form);
    QVERIFY(s.contains("Three colours"));
    // The product fixes its values
    QVERIFY(s.tap(OSC_TR("OsdUi", "Material")));
    QCOMPARE(s.ui->page(), Page::Form);
    s.tap(28, 56);
    QVERIFY(s.shows("fits"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Write TigerTag")));
    s.tap(160, 440);
    QVERIFY(s.until([&] { return s.device->session.view().state == State::Done; }));
    QVERIFY(tag.writes > 0);
    QVERIFY(s.tap(plain("OK")));
    // The names come from the card
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    s.ui->open(Page::Tag);
    s.show();
    QVERIFY(s.contains("Three colours"));
    // Two diameters of one product look different
    s.ui->open(Page::Form);
    s.show();
    s.tap(160, 130);
    QVERIFY(s.tap(plain("Beta")));
    loaded(&s);
    QVERIFY(s.contains("2.85 mm"));
    // Same text: the article numbers, too
    QVERIFY(!s.contains("A-1"));
    fillTiger(&s.card, [](QMap<QByteArray, QByteArray> *files) {
        QByteArray &beta = (*files)["database/brands/id_beta-2.json"];
        const QByteArray one = beta.sliced(beta.indexOf('{'), beta.lastIndexOf('}') + 1 - beta.indexOf('{'));
        beta = '[' + one + ',' + QByteArray(one).replace("A-1", "B-2").replace("\"id\": 30", "\"id\": 90") + ']';
    });
    s.ui->openForm(osd::ui::Ui::Format::TigerTag);
    s.show();
    s.tap(160, 130);
    QVERIFY(s.tap(plain("Beta")));
    loaded(&s);
    QVERIFY(s.contains("A-1 · PLA") && s.contains("B-2 · PLA"));
    check(u"tiger-twins"_s);
    // Own values forget the product
    s.ui->open(Page::Form);
    s.show();
    s.tap(160, 130);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Own values ...")));
    QCOMPARE(s.ui->page(), Page::Makers);
    // Card pulled while the list is open
    s.ui->open(Page::Form);
    s.show();
    s.tap(160, 130);
    QVERIFY(s.tap(plain("Acme 3D")));
    loaded(&s);
    s.card.state = osd::Storage::State::NoCard;
    QVERIFY(s.tap(plain("Black")));
    s.show();
    QVERIFY(s.shows("Not possible"));
}

void TestDeviceUi::tigerTagOwnValues()
{
    const std::unique_ptr<Screens> screens = tigerScreens(Language::English, false);
    Screens &s = *screens;
    FakeNtag tag(u"NTAG213"_s);
    s.device->place(&tag);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Write TigerTag")));
    s.tap(160, 440); // nothing chosen, no button
    QCOMPARE(s.device->session.view().state, State::None);
    pickJadeWhite(&s);
    QVERIFY(s.shows("PLA · Jade White"));
    // The chosen material is the one shown
    QVERIFY(s.tap(OSC_TR("OsdUi", "Material")));
    QVERIFY(s.tap(plain("PLA Marble")));
    QCOMPARE(s.ui->page(), Page::Form);
    QVERIFY(s.contains("PLA Marble · Jade"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Material")));
    s.drag(400, 190);
    lvgl(1000);
    s.ui->open(Page::Form);
    s.show();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Finish")));
    QVERIFY(s.tap(plain("Glitter")));
    QVERIFY(s.shows("Glitter"));
    s.drag(400, 190);
    lvgl(1000);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Diameter")));
    QVERIFY(!s.shows("not set"));
    QVERIFY(s.tap(plain("2.85 mm")));
    s.tap(160, 440);
    QVERIFY(s.until([&] { return s.device->session.view().state == State::Done; }));
    QVERIFY(s.contains("TigerTag"));
}

// ---- Values of a read tag onto another

namespace {

const osc::Text ToNewTag = OSC_TR("OsdUi", "To a new tag"),
                StillThere = OSC_TR("OsdUi", "The tag the values come from is still on the reader.");

// Among the other lines of the form
bool isUnfit()
{
    return Screens::contains(osd::texts::render(OSC_TR("OsdUi", "Not for the tag on the reader:")).c_str());
}

// The page of the tag, lying there
template <typename Fake>
void openTag(Screens *s, Fake *tag)
{
    s->device->place(tag);
    QVERIFY(s->until([&] { return s->device->session.view().tag == Tag::Present; }));
    s->ui->open(Page::Start);
    s->show();
    s->net(); // its owner
    s->ui->open(Page::Tag);
    s->show();
    QCOMPARE(s->ui->page(), Page::Tag);
}

// "Write tag" waits for another one
void writeWithOld(Screens *s)
{
    s->tap(160, 440);
    const osd::View &view = s->device->session.view();
    QVERIFY(view.state == State::Wait && view.otherTag && view.sparedTag);
    QVERIFY(showsText(OSC_TR("OsdUi", "Place another tag")) && showsText(StillThere));
}

} // namespace

void TestDeviceUi::newTagScreens_data()
{
    screens_data();
}

// From a Bambu Lab tag to an empty
void TestDeviceUi::newTagScreens()
{
    QFETCH(Language, language);
    const QString suffix = u"-"_s + QString::fromUtf8(QTest::currentDataTag());
    const auto shot = [&](const char *name) { check(u"newtag-"_s + QString::fromUtf8(name) + suffix); };
    const osc::Text save = OSC_TR("OsdUi", "Save scan");
    Screens s(language, EveryMode, false, false, osd::FirmwareNote::None, true);
    const osd::View &view = s.device->session.view();
    FakeClassic bambu = bambuTag();
    openTag(&s, &bambu);
    QVERIFY(showsText(save) && showsText(ToNewTag));
    shot("tag-two-buttons");
    // The values are enough, without the tag
    s.device->noTag();
    QVERIFY(s.until([&] { return view.lifted; }));
    QVERIFY(!showsText(save) && showsText(ToNewTag));
    shot("tag-lifted");
    QVERIFY(s.tap(ToNewTag));
    QCOMPARE(s.ui->page(), Page::TagFormats);
    QVERIFY(s.shows("Bambu Lab · PLA Basic"));
    s.tap(28, 56);
    QCOMPARE(s.ui->page(), Page::Tag);
    openTag(&s, &bambu);
    QVERIFY(s.tap(ToNewTag));
    QVERIFY(s.shows("OpenSpool") && s.shows("TigerTag") && s.shows("OpenPrintTag"));
    shot("formats");
    // Every format has the values
    for (const char *format : {"OpenPrintTag", "TigerTag", "OpenSpool"}) {
        QVERIFY(s.tap(plain(format)));
        QCOMPARE(s.ui->page(), Page::Form);
        const osc::openspool::Data &data = s.ui->filament().data;
        QCOMPARE(data.brand, "Bambu Lab");
        QCOMPARE(data.type, "PLA");
        QCOMPARE(data.colorHex, "112233");
        QVERIFY(!isUnfit()); // another one comes
        check(u"newtag-form-"_s + QString::fromUtf8(format).toLower() + suffix);
        s.tap(28, 56);
        QCOMPARE(s.ui->page(), Page::Tag);
        QVERIFY(s.tap(ToNewTag));
    }
    QVERIFY(s.tap(plain("OpenSpool")));
    writeWithOld(&s);
    shot("wait-old");
    // Nobody comes: back to the form
    const long long start = s.device->now;
    QVERIFY(s.until([&] { return view.state == State::None; }));
    QVERIFY(s.device->now - start < 62000);
    QCOMPARE(s.ui->page(), Page::Form);
    QCOMPARE(s.ui->filament().data.brand, "Bambu Lab");
    writeWithOld(&s);
    s.device->noTag();
    QVERIFY(s.until([&] { return !view.otherTag; }));
    QVERIFY(!showsText(StillThere) && showsText(OSC_TR("OsdUi", "Place the tag")));
    shot("wait-new");
    FakeNtag tag(u"NTAG215"_s);
    s.device->place(&tag);
    QVERIFY(s.until([&] { return view.state == State::Done; }));
    QVERIFY(tag.writes > 0);
    shot("done");
    // The old one is no next tag
    QVERIFY(s.tap(OSC_TR("OsdUi", "Next tag")));
    QVERIFY(!showsText(StillThere)); // the one just written
    s.device->place(&bambu);
    QVERIFY(s.until([&] { return view.sparedTag; }));
    QVERIFY(showsText(StillThere));
    FakeNtag next(u"NTAG215"_s);
    next.uid = u"04AABBCCDDEE80"_s;
    s.device->place(&next);
    QVERIFY(s.until([&] { return view.state == State::Done; }));
    QVERIFY(next.writes > 0);
    QCOMPARE(bambu.blockWrites, 0);
    QVERIFY(s.tap(plain("OK")));
    QCOMPARE(s.ui->page(), Page::Form);
    // The last tag has the same values
    s.ui->open(Page::Start);
    QVERIFY(s.until([&] { return view.tag == Tag::Present; }));
    QCOMPARE(view.card.brand, "Bambu Lab");
    QCOMPARE(view.card.colorHex, "112233");
}

void TestDeviceUi::newTagFormats_data()
{
    QTest::addColumn<QByteArray>("reader");
    QTest::addColumn<bool>("tiger");
    QTest::addColumn<int>("hidden");
    QTest::addColumn<QString>("tag");
    QTest::addColumn<QStringList>("formats"); // empty: no button
    namespace mode = osd::ui::mode;
    const QByteArray all = EveryMode, nfcA = Rc522;
    const QString o = u"OpenSpool"_s, t = u"TigerTag"_s, p = u"OpenPrintTag"_s;
    QTest::newRow("all") << all << true << 0 << o << QStringList{o, t, p};
    QTest::newRow("NFC-A reader") << nfcA << true << 0 << o << QStringList{o, t};
    QTest::newRow("only OpenSpool") << nfcA << false << 0 << o << QStringList{o};
    QTest::newRow("only TigerTag") << nfcA << true << int(mode::OpenSpool) << o << QStringList{t};
    QTest::newRow("only OpenPrintTag") << all << true << int(mode::OpenSpool | mode::TigerTag) << o << QStringList{p};
    QTest::newRow("all off") << nfcA << true << int(mode::OpenSpool | mode::TigerTag) << o << QStringList();
    QTest::newRow("Bambu Lab") << nfcA << false << 0 << u"bambu"_s << QStringList{o};
    QTest::newRow("empty tag") << all << true << 0 << u"empty"_s << QStringList();
    QTest::newRow("unknown data") << all << true << 0 << u"unknown"_s << QStringList();
    QTest::newRow("only a brand") << all << true << 0 << u"brand"_s << QStringList();
}

// Which tags have the button, and for what
void TestDeviceUi::newTagFormats()
{
    QFETCH(QByteArray, reader);
    QFETCH(bool, tiger);
    QFETCH(int, hidden);
    QFETCH(QString, tag);
    QFETCH(QStringList, formats);
    Screens s(Language::English, reader.constData(), false, false, osd::FirmwareNote::None, tiger,
              std::uint32_t(hidden));
    FakeNtag ntag(u"NTAG215"_s);
    FakeClassic bambu = bambuTag();
    if (tag == "OpenSpool"_L1)
        writeOpenSpool(&ntag);
    else if (tag == "unknown"_L1)
        ntag.data.replace(0, 8, QByteArray::fromHex("1234567890ABCDEF"));
    else if (tag == "brand"_L1) {
        osc::openspool::Data data;
        data.brand = "Acme";
        writeOpenSpool(&ntag, data);
    }
    tag == "bambu"_L1 ? openTag(&s, &bambu) : openTag(&s, &ntag);
    QCOMPARE(showsText(ToNewTag), !formats.isEmpty());
    if (formats.isEmpty())
        return;
    QVERIFY(s.tap(ToNewTag));
    // A single one needs no choice
    QCOMPARE(s.ui->page(), formats.size() == 1 ? Page::Form : Page::TagFormats);
    for (const char *name : {"OpenSpool", "TigerTag", "OpenPrintTag"}) {
        if (formats.size() > 1)
            QCOMPARE(s.shows(name), formats.contains(QLatin1StringView(name)));
    }
    if (formats.size() > 1)
        QVERIFY(s.tap(plain(formats.first().toUtf8().constData())));
    QCOMPARE(s.ui->page(), Page::Form);
    s.tap(28, 56);
    QCOMPARE(s.ui->page(), Page::Tag);
    // Lifted and put away meanwhile
    QVERIFY(s.tap(ToNewTag));
    s.device->noTag();
    QVERIFY(s.until([&] { return s.device->session.view().lifted; }));
    QCOMPARE(s.ui->page(), formats.size() == 1 ? Page::Form : Page::TagFormats);
    s.tap(28, 56);
    QCOMPARE(s.ui->page(), Page::Tag);
}

// Whatever lies there, its values stay
void TestDeviceUi::newTagSparesTheOld()
{
    Screens s(Language::English, Rc522, false, false, osd::FirmwareNote::None, true);
    const osd::View &view = s.device->session.view();
    FakeNtag old(u"NTAG215"_s), other(u"NTAG215"_s), locked(u"NTAG215"_s);
    writeOpenSpool(&old);
    osc::openspool::Data data = openSpoolData();
    data.brand = "Kelly";
    other.uid = u"04AABBCCDDEE80"_s;
    writeOpenSpool(&other, data);
    locked.uid = u"04AABBCCDDEE81"_s;
    locked.lock = QByteArray::fromHex("FFFFFF0FBD");
    const auto present = [&](FakeNtag *tag) {
        s.device->place(tag);
        QVERIFY(s.until([&] { return view.card.uid == tag->uid.toStdString(); }));
    };
    openTag(&s, &old);
    QVERIFY(s.tap(ToNewTag));
    present(&other);
    QCOMPARE(s.ui->page(), Page::TagFormats);
    QVERIFY(s.shows("Acme · PLA Silk"));
    QVERIFY(s.tap(plain("OpenSpool")));
    QCOMPARE(s.ui->filament().data.brand, "Acme");
    QCOMPARE(s.ui->filament().data.colorName, "Pink");
    // Of the new tag the form tells
    present(&locked);
    QCOMPARE(s.ui->page(), Page::Form);
    QVERIFY(isUnfit());
    present(&old);
    QVERIFY(!isUnfit());
    // Stopped and begun again
    for (int i = 0; i < 3; ++i) {
        writeWithOld(&s);
        s.device->run(3000);
        s.show();
        QVERIFY(s.tap(OSC_TR("OsdUi", "Cancel")));
        QCOMPARE(s.ui->page(), Page::Form);
        QVERIFY(s.until([&] { return view.tag == Tag::Present; }));
    }
    // Refused, then the old one instead
    present(&locked);
    s.tap(160, 440);
    QVERIFY(s.until([&] { return view.state == State::Refused; }));
    s.device->place(&old);
    s.device->run(2000);
    s.show();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Try again")));
    s.device->run(2000);
    s.show();
    QVERIFY(view.state == State::Wait && showsText(StillThere));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Cancel")));
    // Another filament in the form: still spared
    pickJadeWhite(&s);
    QVERIFY(s.until([&] { return view.tag == Tag::Present; }));
    writeWithOld(&s);
    s.device->place(&other);
    QVERIFY(s.until([&] { return view.state == State::Done; }));
    QVERIFY(other.writes > 0);
    QCOMPARE(old.writes + locked.writes, 0);
}

// Resetting the new one spares it, too
void TestDeviceUi::newTagResets()
{
    Screens s;
    const osd::View &view = s.device->session.view();
    FakeNtag old(u"NTAG215"_s);
    writeOpenSpool(&old);
    openTag(&s, &old);
    QVERIFY(s.tap(ToNewTag));
    writeWithOld(&s);
    FakeClassic lost(64);
    int left = 2;
    s.device->tag = [&](const QJsonObject &o) {
        return o.value(u"cmd"_s) == "mfcwrite"_L1 && left-- <= 0 ? error("tag_lost") : lost.handle(o);
    };
    QVERIFY(s.until([&] { return view.state == State::Failed; }));
    QVERIFY(!view.resetUid.empty());
    s.device->place(&old);
    QVERIFY(s.tap(osc::tagreset::Flow::title()));
    s.device->run(3000);
    s.show();
    QVERIFY(view.state == State::Wait && view.sparedTag);
    QCOMPARE(old.writes, 0);
    s.device->place(&lost);
    while (s.until([&] { return view.state == State::Ask || view.state == State::Done || view.state == State::Failed; })
           && view.state == State::Ask) {
        s.device->session.answer(true, s.device->now);
    }
    QVERIFY2(view.state == State::Done, view.message.render().c_str());
    QCOMPARE(old.writes, 0);
    QVERIFY(s.tap(plain("OK")));
    QCOMPARE(s.ui->page(), Page::Form);
}

// Opened from the start screen, on purpose
void TestDeviceUi::newTagFromStartTile()
{
    Screens s;
    const osd::View &view = s.device->session.view();
    FakeNtag old(u"NTAG215"_s);
    writeOpenSpool(&old);
    openTag(&s, &old);
    QVERIFY(s.tap(ToNewTag));
    QCOMPARE(s.ui->page(), Page::Form);
    s.ui->openForm(osd::ui::Ui::Format::OpenSpool);
    s.show();
    s.tap(160, 440);
    QVERIFY(!view.otherTag);
    QVERIFY(s.until([&] { return view.state == State::Done; }));
    QVERIFY(s.tap(plain("OK")));
    // Its arrow leads there again
    QCOMPARE(s.ui->page(), Page::Form);
    s.tap(28, 56);
    QCOMPARE(s.ui->page(), Page::Start);
}

// A product stays the product, unless used
void TestDeviceUi::newTagTigerProduct()
{
    const std::unique_ptr<Screens> screens = tigerScreens(Language::English, true);
    Screens &s = *screens;
    const osd::View &view = s.device->session.view();
    FakeNtag old(u"NTAG213"_s), other(u"NTAG213"_s);
    other.uid = u"04AABBCCDDEE80"_s;
    s.device->place(&old);
    QVERIFY(s.until([&] { return view.tag == Tag::Present; }));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Write TigerTag")));
    s.tap(160, 130);
    QVERIFY(s.tap(plain("Acme 3D")));
    loaded(&s);
    QVERIFY(s.tap(plain("Black")));
    writeForm(&s);
    QVERIFY(s.tap(plain("OK")));
    // The form forgets it
    s.ui->openForm(osd::ui::Ui::Format::OpenSpool);
    pickJadeWhite(&s);
    const auto fill = [&] {
        openTag(&s, &old);
        QVERIFY(s.tap(ToNewTag));
        QVERIFY(s.tap(plain("TigerTag")));
        s.read();
        QCOMPARE(s.ui->page(), Page::Form);
        QVERIFY(s.contains("Black"));
    };
    fill();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Material")));
    QCOMPARE(s.ui->page(), Page::Form); // the product fixes it
    const int before = old.writes;
    writeWithOld(&s);
    s.device->place(&other);
    QVERIFY(s.until([&] { return view.state == State::Done; }));
    QCOMPARE(other.data.first(16).toHex(), old.data.first(16).toHex()); // kind, product, material, brand
    QVERIFY(s.tap(plain("OK")));
    // 500 of 1000 g left
    old.data.replace(76, 3, QByteArray::fromHex("0001F4"));
    s.device->noTag();
    QVERIFY(s.until([&] { return view.tag == Tag::None; }));
    fill();
    QVERIFY(s.ui->filament().remaining.has_value());
    QVERIFY(s.tap(OSC_TR("OsdUi", "Material")));
    QCOMPARE(s.ui->page(), Page::TigerMaterials);
    QCOMPARE(old.writes, before);
}

void TestDeviceUi::newTagLinked_data()
{
    screens_data();
}

// The new tag of the same spool
void TestDeviceUi::newTagLinked()
{
    QFETCH(Language, language);
    const QString suffix = u"-"_s + QString::fromUtf8(QTest::currentDataTag());
    const osc::Text link = OSC_TR("OsdUi", "Link to %1").arg(spoolNumber(17));
    Screens s(language, Rc522, false, true);
    const osd::View &view = s.device->session.view();
    oneSpool(&s);
    s.server.spools[0].tags = {Uid};
    FakeNtag old(u"NTAG215"_s), tag(u"NTAG215"_s);
    old.uid = QString::fromUtf8(Uid);
    writeOpenSpool(&old);
    tag.uid = u"04AABBCCDDEE80"_s;
    openTag(&s, &old);
    QVERIFY(s.tap(ToNewTag));
    writeWithOld(&s);
    s.device->place(&tag);
    QVERIFY(s.until([&] { return view.state == State::Done; }));
    QVERIFY(showsText(link));
    check(u"newtag-link"_s + suffix);
    // Also when it is away already
    s.device->noTag();
    s.device->run(2000);
    s.show();
    s.server.calls();
    QVERIFY(s.tap(link));
    s.net();
    QCOMPARE(s.ui->page(), Page::SpoolmanResult);
    QCOMPARE(view.state, State::None);
    check(u"newtag-linked"_s + suffix);
    const std::vector<std::string> both = {Uid, "04AABBCCDDEE80"};
    QCOMPARE(s.server.spools[0].tags, both);
    QVERIFY(s.tap(plain("OK")));
    s.net();
    QCOMPARE(s.server.spools[0].tags, both);
    QCOMPARE(old.writes, 0);
}

void TestDeviceUi::newTagNotLinked_data()
{
    QTest::addColumn<QString>("why");
    for (const char *why : {"no spoolman", "unknown", "archived", "filament", "another filament", "from the start"})
        QTest::newRow(why) << QString::fromUtf8(why);
}

// Only with the old tag's known spool
void TestDeviceUi::newTagNotLinked()
{
    QFETCH(QString, why);
    Screens s(Language::English, Rc522, false, why != "no spoolman"_L1);
    const osd::View &view = s.device->session.view();
    oneSpool(&s, {}, why == "archived"_L1);
    s.server.filaments = {{17, R"("name":"Blue","material":"PLA")", false, {}, {}}};
    if (why == "filament"_L1)
        s.server.filaments[0].tags = {Uid};
    else if (why != "unknown"_L1)
        s.server.spools[0].tags = {Uid};
    FakeNtag old(u"NTAG215"_s), tag(u"NTAG215"_s);
    old.uid = QString::fromUtf8(Uid);
    writeOpenSpool(&old);
    tag.uid = u"04AABBCCDDEE80"_s;
    openTag(&s, &old);
    QVERIFY(s.tap(ToNewTag));
    if (why == "another filament"_L1)
        pickJadeWhite(&s);
    if (why == "from the start"_L1)
        s.ui->openForm(osd::ui::Ui::Format::OpenSpool);
    s.show();
    s.device->place(&tag);
    QVERIFY(s.until([&] { return view.card.uid == "04AABBCCDDEE80"; }));
    writeForm(&s);
    QVERIFY(!s.contains("Link to"));
    QCOMPARE(old.writes, 0);
}

// ---- New spool for a read tag

namespace {

const osc::Text NewSpool = OSC_TR("OsdUi", "New spool"), Create = OSC_TR("OsdUi", "Create"),
                Link = OSC_TR("OsdUi", "Link"), InSpoolman = OSC_TR("OsdUi", "in Spoolman"),
                CreateNew = OSC_TR("OsdUi", "create new"), OnlyLink = OSC_TR("OsdUi", "only link"),
                Other = OSC_TR("OsdUi", "Other filament ..."), Choose = OSC_TR("OsdUi", "Choose filament"),
                WeightRow = OSC_TR("OsdUi", "Weight");
constexpr char InServer[] = "Filament in Spoolman"; // the row

constexpr char Pink[] = R"("name":"Pink","material":"PLA","color_hex":"FF00AA","weight":1000,"diameter":1.75,)"
                        R"("vendor":{"name":"Acme"})";
constexpr char Blue[] = R"("name":"Blue","material":"PETG","color_hex":"0000FF","weight":1000,)"
                        R"("vendor":{"name":"Other"})";
constexpr char PinkEntry[] = R"({"id":"pink","manufacturer":"Acme","name":"Pink","material":"PLA","density":1.24,)"
                             R"("weight":1000,"diameter":1.75,"color_hex":"FF00AA"})";

FakeNtag pinkTag(const QString &weight = u"1000"_s)
{
    FakeNtag tag(u"NTAG215"_s);
    tag.uid = QString::fromUtf8(Uid);
    osc::openspool::Data data = openSpoolData();
    data.material.clear();
    data.weight = weight.toStdString();
    writeOpenSpool(&tag, data);
    return tag;
}

// known: the tag's filament, with a free spool
void pinkServer(Screens *s, bool known = true)
{
    s->server.filaments = {{14, Blue, false, {}, {}}, {15, R"("name":"Green","material":"PLA")", false, {}, {}}};
    s->server.spools = {{33, Blue, false, {}, R"("remaining_weight":500)", {}, 14}};
    if (known) {
        s->server.filaments.push_back({8, Pink, false, {}, {}});
        s->server.spools.push_back({31, Pink, false, {}, R"("remaining_weight":812.4)", {}, 8});
    }
    storeServer(s);
    s->net();
}

osc::Text freeSpool(int id)
{
    return OSC_TR("OsdUi", "Spool %1 without a tag").arg("#" + std::to_string(id));
}

QString leftToLink(const char *grams)
{
    return rendered(OSC_TR("OsdUi", "%1 g left").arg(grams)) + u", "_s + rendered(OnlyLink);
}

// From the start screen to its values
template <typename Fake>
void openNewSpool(Screens *s, Fake *tag)
{
    openTag(s, tag);
    QVERIFY(s->tap(NewSpool));
    s->net();
    QCOMPARE(s->ui->page(), Page::NewSpool);
    s->server.calls();
}

// One of its pages
void openNewSpoolPage(Screens *s, FakeNtag *tag, Page page)
{
    openNewSpool(s, tag);
    if (page == Page::NewSpoolWeight)
        QVERIFY(s->tap(WeightRow));
    if (page == Page::NewSpoolFilament || page == Page::OtherFilaments || page == Page::OtherFilament)
        QVERIFY(s->tap(plain(InServer)));
    if (page == Page::OtherFilaments || page == Page::OtherFilament)
        QVERIFY(s->tap(Other));
    if (page == Page::OtherFilament)
        QVERIFY(tapStart(s, "#14 ·"));
    if (page == Page::SpoolmanResult) {
        s->server.failAt = 1;
        QVERIFY(s->tap(Create));
        s->net();
    }
    QCOMPARE(s->ui->page(), page);
}

// "#14 · ..." in sight, from the top
QStringList filamentRows()
{
    QMap<int, QString> rows;
    for (lv_obj_t *label : Screens::labels()) {
        lv_area_t a;
        lv_obj_get_coords(label, &a);
        if (lv_obj_is_visible(label) && Screens::text(label).startsWith(u'#'))
            rows[a.y1] = Screens::text(label).section(u' ', 0, 0);
    }
    return rows.values();
}

} // namespace

// Only where it can do something
void TestDeviceUi::newSpoolButton()
{
    FakeNtag tag = pinkTag();
    {
        Screens s; // no Spoolman
        openTag(&s, &tag);
        QVERIFY(showsText(ToNewTag) && !showsText(NewSpool));
    }
    {
        Screens s(Language::English, Rc522, false, true); // no server
        openTag(&s, &tag);
        QVERIFY(showsText(ToNewTag) && !showsText(NewSpool));
    }
    {
        Screens s(Language::English, Rc522, false, true, osd::FirmwareNote::None, false, osd::ui::mode::Spoolman);
        pinkServer(&s);
        openTag(&s, &tag);
        QVERIFY(!showsText(NewSpool));
    }
    {
        Screens s(Language::English, Rc522, false, true);
        pinkServer(&s);
        FakeNtag empty(u"NTAG215"_s);
        openTag(&s, &empty);
        QVERIFY(!showsText(NewSpool));
        s.device->noTag();
        QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::None; }));
        openTag(&s, &tag);
        QVERIFY(showsText(NewSpool));
        s.device->noTag();
        QVERIFY(s.until([&] { return s.device->session.view().lifted; }));
        QCOMPARE(s.ui->page(), Page::Tag);
        QVERIFY(showsText(NewSpool));
    }
    for (const char *owner : {"spool", "archived", "filament"}) {
        Screens s(Language::English, Rc522, false, true);
        pinkServer(&s);
        (owner == "filament"s ? s.server.filaments : s.server.spools)[0].tags = {Uid};
        s.server.spools[0].archived = owner == "archived"s;
        openTag(&s, &tag);
        QVERIFY2(showsText(ToNewTag) && !showsText(NewSpool), owner);
    }
    // Its owner comes while the page is open
    Screens s(Language::English, Rc522, false, true);
    pinkServer(&s);
    s.server.spools[0].tags = {Uid};
    s.server.silent = true;
    s.device->place(&tag);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    s.net();
    s.ui->open(Page::Tag);
    s.show();
    QVERIFY(showsText(NewSpool));
    s.server.silent = false;
    s.net();
    QCOMPARE(s.ui->page(), Page::Tag);
    QVERIFY(!showsText(NewSpool) && showsText(ToNewTag));
}

void TestDeviceUi::newSpoolScreens_data()
{
    screens_data();
}

// The usual way, then every other choice
void TestDeviceUi::newSpoolScreens()
{
    QFETCH(Language, language);
    const QString suffix = u"-"_s + QString::fromUtf8(QTest::currentDataTag());
    const auto shot = [&](const char *name) { check(u"newspool-"_s + QString::fromUtf8(name) + suffix); };
    Screens s(language, Rc522, false, true);
    pinkServer(&s);
    FakeNtag tag = pinkTag();
    openTag(&s, &tag);
    shot("tag");
    s.server.calls();
    s.server.silent = true;
    QVERIFY(s.tap(NewSpool));
    s.net();
    QCOMPARE(s.ui->page(), Page::NewSpool);
    QVERIFY(showsText(OSC_TR("OsdUi", "Looking in Spoolman ...")) && !showsText(Create));
    shot("looking");
    s.server.silent = false;
    s.net();
    QVERIFY(s.shows("Acme") && s.shows("PLA · Pink") && s.shows("#FF00AA"));
    QVERIFY(s.shows(InServer) && s.shows("Pink") && isGreen(rendered(InSpoolman)));
    QVERIFY(s.shows("1000 g") && showsText(Create) && !showsText(Link));
    shot("form");
    QVERIFY(s.tap(plain(InServer)));
    QCOMPARE(s.ui->page(), Page::NewSpoolFilament);
    QVERIFY(s.shows("Pink") && isGreen(rendered(InSpoolman)));
    QVERIFY(showsText(freeSpool(31)) && s.find(leftToLink("812")) && !isGreen(leftToLink("812")));
    QVERIFY(showsText(Other) && showsText(OSC_TR("OsdUi", "search in Spoolman")));
    shot("filaments");
    QVERIFY(s.tap(Other));
    QCOMPARE(s.ui->page(), Page::OtherFilaments);
    QCOMPARE(filamentRows(), QStringList({u"#8"_s, u"#14"_s, u"#15"_s}));
    shot("others");
    QVERIFY(tapStart(&s, "#14 ·"));
    QCOMPARE(s.ui->page(), Page::OtherFilament);
    QVERIFY(s.shows("Other PETG Blue") && showsText(freeSpool(33)) && s.find(leftToLink("500")));
    shot("other");
    s.tap(28, 56);
    QCOMPARE(s.ui->page(), Page::OtherFilaments);
    s.tap(28, 56);
    QCOMPARE(s.ui->page(), Page::NewSpoolFilament);
    QVERIFY(s.tap(freeSpool(31)));
    QCOMPARE(s.ui->page(), Page::NewSpool);
    QVERIFY(showsText(freeSpool(31)) && showsText(Link) && !showsText(Create) && !showsText(WeightRow));
    shot("link");
    QVERIFY(s.tap(plain(InServer)));
    QVERIFY(s.tap(plain("Pink")));
    QVERIFY(s.tap(WeightRow));
    QCOMPARE(s.ui->page(), Page::NewSpoolWeight);
    shot("weight");
    s.tap(28, 56);
    QVERIFY(s.shows("1000 g"));
    // Up to here it only asked
    QVERIFY(s.server.posted.empty() && s.server.spools.size() == 2);
    s.server.silent = true;
    QVERIFY(s.tap(Create));
    s.net();
    QCOMPARE(s.ui->page(), Page::SpoolmanResult);
    shot("saving");
    s.server.silent = false;
    s.net();
    QVERIFY(showsText(OSC_TR("SpoolmanLink", "Spool #%1 created and linked to the tag.").arg(34)));
    shot("created");
    QCOMPARE(s.server.posted.size(), size_t(1));
    QCOMPARE(s.server.spools.back().tags, std::vector<std::string>{Uid});
    QVERIFY(s.tap(plain("OK")));
    QCOMPARE(s.ui->page(), Page::Spool);
    QVERIFY(s.shows("#34"));
    s.net();
    QCOMPARE(s.ui->page(), Page::Spool);
    QVERIFY(s.shows("#34") && showsText(OSC_TR("OsdUi", "Unlink")));
    shot("spool");
}

void TestDeviceUi::newSpoolStates_data()
{
    screens_data();
}

// What else may come instead
void TestDeviceUi::newSpoolStates()
{
    QFETCH(Language, language);
    const QString suffix = u"-"_s + QString::fromUtf8(QTest::currentDataTag());
    const auto shot = [&](const char *name) { check(u"newspool-"_s + QString::fromUtf8(name) + suffix); };
    const osc::Text again = OSC_TR("OsdUi", "Try again"), known = OSC_TR("OsdUi", "Already in Spoolman");
    FakeNtag tag = pinkTag();
    {
        Screens s(language, EveryMode, false, true, osd::FirmwareNote::None, true);
        pinkServer(&s);
        FakeClassic bambu = bambuTag();
        openTag(&s, &bambu);
        QVERIFY(showsText(OSC_TR("OsdUi", "Save scan")) && showsText(ToNewTag) && showsText(NewSpool));
        shot("tag-bambu");
        s.device->noTag();
        QVERIFY(s.until([&] { return s.device->session.view().lifted; }));
        QVERIFY(showsText(NewSpool));
        shot("tag-lifted");
    }
    {
        Screens s(language, Rc522, false, true); // the filament is not there
        pinkServer(&s, false);
        openNewSpool(&s, &tag);
        QVERIFY(showsText(Choose) && !showsText(WeightRow));
        QVERIFY(showsText(s.spoolman->view().offer.problem) && !s.spoolman->view().offer.problem.isEmpty());
        shot("none");
        s.server.filaments.clear();
        s.server.spools.clear();
        s.tap(28, 56);
        openNewSpool(&s, &tag);
        QVERIFY(!s.shows(InServer) && !showsText(Create));
        shot("impossible");
        QVERIFY(s.tap(OSC_TR("OsdUi", "Cancel")));
        QCOMPARE(s.ui->page(), Page::Tag);
        // The server fails
        s.server.kind = osc::spoolman::Response::Kind::Timeout;
        openNewSpool(&s, &tag);
        QVERIFY(showsText(again) && showsText(OSC_TR("OsdUi", "No connection")));
        shot("failed");
        QVERIFY(s.tap(OSC_TR("OsdUi", "Settings")));
        QCOMPARE(s.ui->page(), Page::SpoolmanSettings);
        s.tap(28, 56);
        QCOMPARE(s.ui->page(), Page::Tag);
        s.server.kind = osc::spoolman::Response::Kind::Answer;
        s.net(false);
        QVERIFY(s.tap(NewSpool));
        s.net(false);
        QVERIFY(showsText(OSC_TR("OsdUi", "Wi-Fi")));
        shot("offline");
        s.net();
        QVERIFY(s.tap(again));
        s.net();
        QCOMPARE(s.ui->page(), Page::NewSpool);
        QVERIFY(!showsText(again));
    }
    // Linked by another client since
    for (const bool toSpool : {true, false}) {
        Screens s(language, Rc522, false, true);
        pinkServer(&s);
        openTag(&s, &tag);
        (toSpool ? s.server.spools : s.server.filaments)[0].tags = {Uid};
        QVERIFY(s.tap(NewSpool));
        s.net();
        QVERIFY(showsText(known) && !showsText(Create) && !s.shows(InServer));
        shot(toSpool ? "owner" : "owner-filament");
        QVERIFY(s.tap(toSpool ? plain("OK") : OSC_TR("OsdUi", "Back")));
        QCOMPARE(s.ui->page(), toSpool ? Page::Spool : Page::Tag);
        if (toSpool)
            QVERIFY(s.shows("#33"));
        else
            QVERIFY(!showsText(NewSpool));
    }
    Screens s(language, Rc522, false, true);
    pinkServer(&s);
    openNewSpoolPage(&s, &tag, Page::SpoolmanResult);
    QVERIFY(showsText(again) && showsText(OSC_TR("OsdUi", "Back")));
    shot("create-failed");
}

// Tag and values of the tap
void TestDeviceUi::newSpoolLifted()
{
    Screens s(Language::English, Rc522, false, true);
    pinkServer(&s);
    FakeNtag tag = pinkTag(), other(u"NTAG215"_s);
    other.uid = u"04AABBCCDDEE80"_s;
    openTag(&s, &tag);
    s.device->noTag();
    QVERIFY(s.until([&] { return s.device->session.view().lifted; }));
    QVERIFY(s.tap(NewSpool));
    s.net();
    s.device->place(&other);
    QVERIFY(s.until([&] { return s.device->session.view().card.uid == "04AABBCCDDEE80"; }));
    s.net();
    QCOMPARE(s.ui->page(), Page::NewSpool);
    QVERIFY(s.shows("PLA · Pink"));
    QCOMPARE(s.spoolman->view().offer.uid, Uid);
    QVERIFY(s.tap(Create));
    s.net();
    QCOMPARE(s.server.spools.back().id, 34);
    QCOMPARE(s.server.spools.back().tags, std::vector<std::string>{Uid});
}

void TestDeviceUi::newSpoolNoneChosen()
{
    Screens s(Language::English, Rc522, false, true);
    pinkServer(&s, false);
    FakeNtag tag = pinkTag();
    openNewSpool(&s, &tag);
    QVERIFY(s.tap(Create)); // is off
    s.net();
    QCOMPARE(s.ui->page(), Page::NewSpool);
    QCOMPARE(s.server.calls(), "");
    // No rows of its own: all filaments
    QVERIFY(s.tap(plain(InServer)));
    QCOMPARE(s.ui->page(), Page::OtherFilaments);
    s.tap(28, 56);
    QCOMPARE(s.ui->page(), Page::NewSpool);
    // One that only looks like it
    s.server.filaments.push_back(
        {9, R"("name":"Rose","material":"PLA","color_hex":"FF00AA","vendor":{"name":"Acme"})", false, {}, {}});
    openNewSpool(&s, &tag);
    QVERIFY(showsText(Choose));
    QVERIFY(s.tap(plain(InServer)));
    QCOMPARE(s.ui->page(), Page::NewSpoolFilament);
    QVERIFY(s.tap(plain("Rose")));
    QCOMPARE(s.ui->page(), Page::NewSpool);
    QVERIFY(s.shows("Rose") && !showsText(Choose) && showsText(WeightRow));
    QVERIFY(!showsText(s.spoolman->view().offer.problem));
    QVERIFY(s.tap(Create));
    s.net();
    QVERIFY(s.shows("Done"));
    QCOMPARE(s.server.spools.back().filamentId, 9);
}

void TestDeviceUi::newSpoolWeights_data()
{
    QTest::addColumn<QString>("onTag");
    QTest::addColumn<QString>("typed"); // empty: not opened
    QTest::addColumn<QString>("shown"); // empty: not possible
    QTest::addColumn<QString>("body");
    const auto body = [](const char *weight) {
        return u"\"initial_weight\":"_s + QString::fromUtf8(weight) + u'}';
    };
    QTest::newRow("of the tag") << u"999"_s << QString() << u"999 g"_s << body("999");
    QTest::newRow("of the filament") << QString() << QString() << u"1000 g"_s << body("1000");
    QTest::newRow("typed") << u"1000"_s << u"250"_s << u"250 g"_s << body("250");
    QTest::newRow("least") << u"1000"_s << u"1"_s << u"1 g"_s << body("1");
    QTest::newRow("most") << u"1000"_s << u"50000"_s << u"50000 g"_s << body("50000");
    QTest::newRow("too much") << u"1000"_s << u"50001"_s << QString() << body("1000");
    QTest::newRow("zero") << u"1000"_s << u"0"_s << QString() << body("1000");
    QTest::newRow("leading zeros") << u"1000"_s << u"00250"_s << u"250 g"_s << body("250");
    QTest::newRow("five digits at most") << u"1000"_s << u"123456"_s << u"12345 g"_s << body("12345");
}

void TestDeviceUi::newSpoolWeights()
{
    QFETCH(QString, onTag);
    QFETCH(QString, typed);
    QFETCH(QString, shown);
    QFETCH(QString, body);
    Screens s(Language::English, Rc522, false, true);
    pinkServer(&s);
    FakeNtag tag = pinkTag(onTag);
    openNewSpool(&s, &tag);
    if (!typed.isEmpty()) {
        QVERIFY(s.tap(WeightRow));
        QVERIFY(s.key(u"OK"_s)); // is off
        QCOMPARE(s.ui->page(), Page::NewSpoolWeight);
        QVERIFY(s.type(typed));
        QVERIFY(s.key(u"OK"_s));
        QCOMPARE(s.ui->page(), shown.isEmpty() ? Page::NewSpoolWeight : Page::NewSpool);
        if (shown.isEmpty())
            s.tap(28, 56); // keeps the old one
    }
    QCOMPARE(s.ui->page(), Page::NewSpool);
    QVERIFY(s.find(shown.isEmpty() ? u"1000 g"_s : shown));
    QVERIFY(s.tap(Create));
    s.net();
    QCOMPARE(s.server.posted.size(), size_t(1));
    const QString posted = QString::fromStdString(s.server.posted.front());
    QVERIFY2(posted.contains(body) || posted.contains(body.chopped(1) + u','), qPrintable(posted));
}

// Nothing new, only the tag
void TestDeviceUi::newSpoolLinks()
{
    Screens s(Language::English, Rc522, false, true);
    pinkServer(&s);
    FakeNtag tag = pinkTag();
    openNewSpool(&s, &tag);
    QVERIFY(s.tap(plain(InServer)));
    QVERIFY(s.tap(freeSpool(31)));
    // Taken by another one since: asks
    s.server.spools[0].tags = {Uid};
    QVERIFY(s.tap(Link));
    s.net();
    QCOMPARE(s.spoolman->view().question.id, "spoolman-move");
    QVERIFY(s.tap(OSC_TR("OsdUi", "No")));
    s.net();
    QCOMPARE(s.ui->page(), Page::NewSpool);
    QVERIFY(showsText(freeSpool(31)) && showsText(Link));
    QVERIFY(s.tap(Link));
    s.net();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Yes")));
    s.net();
    QVERIFY(s.shows("Done"));
    QVERIFY(s.server.posted.empty() && s.server.spools[0].tags.empty());
    QCOMPARE(s.server.spools.size(), size_t(2));
    QCOMPARE(s.server.spools[1].tags, std::vector<std::string>{Uid});
    QVERIFY(s.tap(plain("OK")));
    QCOMPARE(s.ui->page(), Page::Spool);
    QVERIFY(s.shows("#31"));
}

void TestDeviceUi::newSpoolSecondTag_data()
{
    screens_data();
}

// Of a known Bambu Lab spool
void TestDeviceUi::newSpoolSecondTag()
{
    QFETCH(Language, language);
    const QString suffix = u"-"_s + QString::fromUtf8(QTest::currentDataTag());
    Screens s(language, Rc522, false, true);
    const char *black = R"("name":"Black","material":"PLA","color_hex":"112233","vendor":{"name":"Bambu Lab"})";
    s.server.filaments = {{5, black, false, {}, {}}};
    s.server.spools = {{42, black, false, {"AABBCCDD"}, R"("remaining_weight":812.4)", {}, 5}};
    storeServer(&s);
    s.net();
    FakeClassic bambu = bambuTag();
    openNewSpool(&s, &bambu);
    QVERIFY(showsText(Choose) && showsText(s.spoolman->view().offer.problem));
    check(u"newspool-second"_s + suffix);
    QVERIFY(s.tap(plain(InServer)));
    const osc::Text spool = OSC_TR("OsdUi", "Spool %1").arg("#42");
    QVERIFY(showsText(spool));
    QVERIFY(s.find(rendered(OSC_TR("OsdUi", "%1 g left").arg("812")) + u", "_s + rendered(OSC_TR("OsdUi", "second tag"))));
    check(u"newspool-second-rows"_s + suffix);
    QVERIFY(s.tap(spool));
    QVERIFY(s.tap(Link));
    s.net();
    QVERIFY(s.server.posted.empty());
    QCOMPARE(s.server.spools.size(), size_t(1));
    QCOMPARE(s.server.spools[0].tags, (std::vector<std::string>{"AABBCCDD", "3A1C6DAE"}));
}

// The rest on the tag
void TestDeviceUi::newSpoolUsed()
{
    Screens s(Language::English, Rc522, false, true);
    pinkServer(&s);
    FakeNtag tag = pinkTag();
    openNewSpool(&s, &tag);
    osc::filamenttag::TagValues used = s.spoolman->view().offer.tag;
    used.remaining = 400;
    s.spoolman->offer(Uid, used);
    s.net();
    QVERIFY(s.shows("400 of 1000 g"));
    QVERIFY(s.tap(Create));
    s.net();
    QCOMPARE(s.server.posted.size(), size_t(1));
    QVERIFY(s.server.posted.front().find("\"remaining_weight\":400") != std::string::npos);
}

// Free spools before a new one
void TestDeviceUi::newSpoolOther()
{
    Screens s(Language::English, Rc522, false, true);
    pinkServer(&s);
    FakeNtag tag = pinkTag();
    openNewSpoolPage(&s, &tag, Page::OtherFilaments);
    // Searched as the spools
    s.tap(160, 116);
    QVERIFY(s.type(u"pe"_s));
    QCOMPARE(filamentRows(), QStringList{u"#14"_s});
    QVERIFY(s.type(u"x"_s));
    QVERIFY(filamentRows().isEmpty() && s.shows("No filament found"));
    QVERIFY(s.key(u"OK"_s));
    QVERIFY(s.tap(plain("No filament found"))); // only a text
    QCOMPARE(s.ui->page(), Page::OtherFilaments);
    s.tap(28, 56);
    QVERIFY(s.tap(Other));
    QCOMPARE(filamentRows().size(), 3); // a new search
    // Offered before: with its free spool
    QVERIFY(tapStart(&s, "#8 ·"));
    QCOMPARE(s.ui->page(), Page::OtherFilament);
    QVERIFY(s.shows("Acme PLA Pink") && showsText(freeSpool(31)));
    s.tap(28, 56);
    // No free spool: nothing to choose
    QVERIFY(tapStart(&s, "#15 ·"));
    QCOMPARE(s.ui->page(), Page::NewSpool);
    QVERIFY(s.shows("PLA Green") && isGreen(rendered(InSpoolman)));
    QVERIFY(s.tap(plain(InServer)));
    QVERIFY(s.tap(Other));
    QVERIFY(tapStart(&s, "#14 ·"));
    QVERIFY(s.tap(freeSpool(33)));
    QCOMPARE(s.ui->page(), Page::NewSpool);
    QVERIFY(showsText(freeSpool(33)) && s.contains("Other PETG Blue") && showsText(Link));
    QVERIFY(s.tap(Link));
    s.net();
    QVERIFY(s.shows("Done") && s.server.posted.empty());
    QCOMPARE(s.server.spools[0].tags, std::vector<std::string>{Uid});
}

// With maker and filament
void TestDeviceUi::newSpoolNew()
{
    Screens s(Language::English, Rc522, false, true);
    pinkServer(&s, false);
    s.server.catalog = {PinkEntry};
    FakeNtag tag = pinkTag();
    openNewSpool(&s, &tag);
    QVERIFY(s.shows("Pink") && showsText(CreateNew) && !isGreen(rendered(CreateNew)));
    QVERIFY(s.tap(Create));
    s.net();
    QVERIFY(s.shows("Done"));
    QCOMPARE(s.server.posted.size(), size_t(3));
    QCOMPARE(s.server.vendors, std::vector<std::string>{"Acme"});
    QCOMPARE(s.server.filaments.back().id, 16);
    QCOMPARE(s.server.spools.back().filamentId, 16);
    QCOMPARE(s.server.spools.back().tags, std::vector<std::string>{Uid});
    QVERIFY(s.tap(plain("OK")));
    s.net();
    QCOMPARE(s.ui->page(), Page::Spool);
    QVERIFY(s.shows("#34"));
}

// Before anything is saved
void TestDeviceUi::newSpoolLeft()
{
    Screens s(Language::English, Rc522, false, true);
    pinkServer(&s);
    FakeNtag tag = pinkTag();
    const auto leave = [&s](bool byButton) {
        if (byButton)
            QVERIFY(s.tap(OSC_TR("OsdUi", "Cancel")));
        else
            s.tap(28, 56);
    };
    openTag(&s, &tag);
    for (const bool byButton : {true, false}) {
        s.server.silent = true;
        QVERIFY(s.tap(NewSpool));
        s.net();
        const int before = s.server.abandoned;
        leave(byButton);
        QCOMPARE(s.ui->page(), Page::Tag);
        QCOMPARE(s.server.abandoned, before + 1);
        s.server.silent = false;
        s.server.calls();
        s.net();
        QCOMPARE(s.server.calls(), "");
        QVERIFY(showsText(NewSpool));
        openNewSpool(&s, &tag);
        leave(byButton);
        QCOMPARE(s.ui->page(), Page::Tag);
        QVERIFY(s.spoolman->view().offer.uid.empty()); // only takes memory
    }
    QVERIFY(s.server.posted.empty() && s.server.spools.size() == 2);
}

void TestDeviceUi::newSpoolSaving()
{
    Screens s(Language::English, Rc522, false, true);
    pinkServer(&s);
    FakeNtag tag = pinkTag();
    openNewSpool(&s, &tag);
    s.server.silent = true;
    QVERIFY(s.tap(Create));
    s.net();
    QVERIFY(s.shows("Saving in Spoolman ...") && s.spoolman->isWriting());
    for (const QPoint at : {QPoint(28, 56), QPoint(80, 440), QPoint(240, 440), QPoint(160, 440)}) {
        s.tap(at.x(), at.y());
        QCOMPARE(s.ui->page(), Page::SpoolmanResult);
    }
    QVERIFY(!s.ui->placedInTheDark());
    QVERIFY(s.spoolman->isWriting() && s.server.abandoned == 0);
    s.server.silent = false;
    s.net();
    QVERIFY(s.shows("Done"));
    QCOMPARE(s.server.spools.size(), size_t(3));
}

// The values stay, the spool comes once
void TestDeviceUi::newSpoolAgain()
{
    for (int at = 1; at <= 3; ++at) {
        for (const bool lost : {false, true}) {
            const QByteArray name = u"request %1, lost %2"_s.arg(at).arg(lost).toUtf8();
            Screens s(Language::English, Rc522, false, true);
            pinkServer(&s);
            FakeNtag tag = pinkTag();
            openNewSpool(&s, &tag);
            s.server.failAt = at;
            s.server.isLost = lost;
            QVERIFY(s.tap(Create));
            s.net();
            QVERIFY2(s.shows("Not done"), name.constData());
            s.tap(28, 56); // no way to other values
            QCOMPARE(s.ui->page(), Page::SpoolmanResult);
            QVERIFY(s.tap(OSC_TR("OsdUi", "Try again")));
            s.net();
            QVERIFY2(s.shows("Done"), name.constData());
            QCOMPARE(s.server.spools.size(), size_t(3));
            QCOMPARE(s.server.spools.back().tags, std::vector<std::string>{Uid});
            QVERIFY(s.tap(plain("OK")));
            QCOMPARE(s.ui->page(), Page::Spool);
            QVERIFY(s.shows("#34"));
        }
    }
}

void TestDeviceUi::newSpoolNotLinked()
{
    const osc::Text back = OSC_TR("OsdUi", "Back");
    FakeNtag tag = pinkTag();
    {
        Screens s(Language::English, Rc522, false, true);
        pinkServer(&s);
        openNewSpool(&s, &tag);
        s.server.failAt = 3; // the spool is there
        QVERIFY(s.tap(Create));
        s.net();
        QVERIFY(s.contains("Spool #34 was created"));
        QVERIFY(s.tap(back));
        s.net();
        QCOMPARE(s.ui->page(), Page::Spool);
        QVERIFY(s.shows("#34") && showsText(Link));
        QVERIFY(s.server.spools.back().tags.empty());
    }
    Screens s(Language::English, Rc522, false, true);
    pinkServer(&s);
    openNewSpoolPage(&s, &tag, Page::SpoolmanResult); // nothing is there
    QVERIFY(s.tap(back));
    QCOMPARE(s.ui->page(), Page::Tag);
    QVERIFY(s.spoolman->view().offer.uid.empty() && showsText(NewSpool));
    QCOMPARE(s.server.spools.size(), size_t(2));
}

// The PC sends it: other numbers there
void TestDeviceUi::newSpoolOtherServer()
{
    const std::string other = "http://10.0.0.7:7912";
    for (const Page page : {Page::NewSpool, Page::NewSpoolFilament, Page::OtherFilaments, Page::OtherFilament,
                            Page::NewSpoolWeight, Page::SpoolmanResult}) {
        for (const bool save : {true, false}) {
            Screens s(Language::English, Rc522, false, true);
            pinkServer(&s);
            FakeNtag tag = pinkTag();
            openNewSpoolPage(&s, &tag, page);
            addServer(&s, other, {});
            QVERIFY(s.tap(save ? OSC_TR("OsdUi", "Save") : OSC_TR("OsdUi", "Cancel")));
            QCOMPARE(s.spoolman->view().server, save ? other : std::string(Address));
            QCOMPARE(s.ui->page(), save ? Page::Spools : page);
            QCOMPARE(s.spoolman->view().offer.uid, save ? "" : Uid);
            QVERIFY(s.server.posted.empty());
        }
    }
    // The same one, by way of the databases
    for (const Page page : {Page::NewSpool, Page::NewSpoolFilament, Page::OtherFilaments, Page::OtherFilament,
                            Page::NewSpoolWeight}) {
        Screens s(Language::English, Rc522, false, true);
        pinkServer(&s);
        FakeNtag tag = pinkTag();
        openNewSpoolPage(&s, &tag, page);
        s.dataPort.pc = {true, 1, 0, {osd::DataKind::OpenSpool, 0, 100000}};
        s.databases.tick(100);
        s.show();
        QCOMPARE(s.ui->page(), Page::Databases);
        addServer(&s, Address, {});
        QVERIFY(s.tap(OSC_TR("OsdUi", "Save")));
        s.tap(28, 56);
        s.show();
        QCOMPARE(s.ui->page(), Page::Start); // no form without an offer
    }
}

// The offer goes between tap and action
void TestDeviceUi::newSpoolLateTap()
{
    for (const Page page : {Page::NewSpool, Page::NewSpoolFilament, Page::OtherFilaments, Page::OtherFilament}) {
        Screens s(Language::English, Rc522, false, true);
        pinkServer(&s);
        FakeNtag tag = pinkTag();
        openNewSpoolPage(&s, &tag, page);
        if (page == Page::NewSpool)
            s.press(237, 440); // "Create"
        else
            s.press(100, page == Page::OtherFilaments ? 176 : 120); // first row
        s.spoolman->begin();
        s.show();
        s.net();
        QCOMPARE(s.ui->page(), page);
        QVERIFY(s.server.posted.empty() && s.server.calls().empty());
        QVERIFY(misplaced().isEmpty());
    }
}

namespace {

// Newer data on the card, made up
void fillData(FakeCard *card)
{
    using Kind = osd::DataKind;
    fillTiger(card);
    FakeOriginals web;
    for (const Kind kind : {Kind::OpenSpool, Kind::OpenPrintTag})
        web.setDate(kind, u"2099-01-02T03:04:05Z"_s);
    web.setDate(Kind::Bambu, u"2098-01-02T03:04:05Z"_s);
    web.git[Kind::OpenSpool].files = {
        {"filaments/acme.json", R"({"manufacturer":"Acme","filaments":[{"name":"{color_name}","material":"PLA","density":1.24,)"
                                R"("weights":[{"weight":1000}],"diameters":[1.75],"colors":[{"name":"Sky","hex":"0000FF"}]}]})"}};
    auto &files = web.git[Kind::OpenPrintTag].files;
    files = {{"data/brands/prusament.yaml", "slug: prusament\nname: Prusament\n"},
             {"data/material-containers/card.yaml", "slug: card\nname: card\nempty_weight: 201.5\nclass: FFF\n"}};
    const auto material = [&files](const QByteArray &slug, const QByteArray &name, const QByteArray &type, const QByteArray &hex,
                                   const QByteArray &properties = {}) {
        files["data/materials/prusament/" + slug + ".yaml"] = "slug: " + slug + "\nbrand:\n  slug: prusament\nname: " + name + "\nclass: FFF\ntype: "
            + type + '\n' + (hex.isEmpty() ? QByteArray() : "primary_color:\n  color_rgba: '#" + hex + "'\n") + properties;
    };
    const auto package = [&files](const QByteArray &slug, const QByteArray &weight, const QByteArray &more = {}) {
        files["data/material-packages/prusament/" + slug + '-' + weight + ".yaml"] =
            "material:\n  slug: " + slug + "\nclass: FFF\nnominal_netto_full_weight: " + weight + '\n' + more;
    };
    material("seven", "Seven", "PLA", "ff8000ff", "properties:\n  min_print_temperature: 205\n  max_print_temperature: 225\n");
    for (int weight = 1; weight < 7; ++weight)
        package("seven", QByteArray::number(weight));
    package("seven", "7", "container:\n  slug: card\n");
    material("uncoded", "Uncoded", "PLA", {});
    package("uncoded", "1000");
    material("glass", "Glass", "PLA", "ff80003c");
    package("glass", "1000", "filament_diameter: 1.75\n");
    material("jet", "Jet", "PETG", "101010ff");
    material("long", QByteArray(64, 'x'), "PETG", "202020ff",
             "properties:\n  min_print_temperature: 230\n  max_print_temperature: 250\n");
    web.git[Kind::Bambu].files.clear();
    web.addDump("PLA/PLA/Red", packed("0A000001"));
    for (const Kind kind : {Kind::OpenSpool, Kind::OpenPrintTag, Kind::Bambu})
        web.put(kind, &card->files);
}

// As broken off on the way
void setIncomplete(FakeCard *card, osd::DataKind kind)
{
    card->files[osd::dataPath(osc::originals::indexName(kind))][64] = 0; // flags, see IndexHead
}

} // namespace

void TestDeviceUi::setupScreens_data()
{
    wifiScreens_data();
}

void TestDeviceUi::setupScreens()
{
    using Kind = osd::DataKind;
    QFETCH(Language, language);
    const QString suffix = u"-"_s + QString::fromUtf8(QTest::currentDataTag());
    const auto shot = [&](const char *name) { check(u"setup-"_s + QString::fromUtf8(name) + suffix); };
    Screens s(Language::English, EveryMode, false, false, osd::FirmwareNote::None, true);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::None; }));
    s.ui->startSetup();
    s.show();
    shot("language");
    QVERIFY(tapText(&s, language == Language::German ? "Deutsch" : "English"));
    QCOMPARE(osd::texts::language(), language);
    QCOMPARE(s.stored, language);
    QCOMPARE(s.ui->page(), Page::SetupCard);
    shot("card");
    QVERIFY(s.tap(OSC_TR("OsdUi", "Next")));
    QCOMPARE(s.ui->page(), Page::Wifi);
    s.radio.networks = Networks;
    s.radio.done();
    s.air();
    shot("wifi");
    QVERIFY(tapText(&s, "Heimnetz"));
    QVERIFY(typeExact(&s, u"Blau-Wal 7"_s));
    QVERIFY(s.key(u"OK"_s) || (s.key(u"ABC"_s) && s.key(u"OK"_s)));
    s.radio.address();
    s.air();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Yes")));
    shot("wifi-connected");
    QVERIFY(tapText(&s, "OK"));
    QCOMPARE(s.ui->page(), Page::SetupTags);
    shot("tags");
    QVERIFY(tapText(&s, "TigerTag"));
    s.show();
    shot("tags-one");
    QVERIFY(s.tap(OSC_TR("OsdUi", "Next")));
    QCOMPARE(s.hidden, osd::ui::mode::OpenSpool | osd::ui::mode::OpenPrintTag | osd::ui::mode::BambuClone);
    shot("load");
    QVERIFY(!s.shows("OpenSpool") && !s.shows("OpenPrintTag") && !s.shows("Bambu Lab"));
    QCOMPARE(s.dataPort.starts, 0); // only when asked
    QVERIFY(s.tap(OSC_TR("OsdUi", "Load")));
    QCOMPARE(s.dataPort.job, osd::DataJob{Kind::TigerTag});
    s.dataPort.progress = {Kind::TigerTag, 100000, 2550000};
    s.databases.tick(0);
    s.dataPort.progress.done = 1190000;
    s.databases.tick(9000);
    s.show();
    shot("loading");
    fillData(&s.card);
    s.dataPort.reply = osd::DataReply{true, {}};
    s.databases.tick(25000);
    s.show();
    shot("loaded");
    QCOMPARE(s.setupsEnded, 0);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Start screen")));
    QCOMPARE(s.setupsEnded, 1);
    QCOMPARE(s.ui->page(), Page::Start);
    shot("start");
    QVERIFY(s.contains("TigerTag") && !s.contains("OpenSpool") && !s.contains("Bambu"));
    // Later: updates only when asked
    s.ui->open(Page::Settings);
    s.show();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Databases")));
    shot("databases");
    QCOMPARE(s.dataPort.starts, 1);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Update")));
    QCOMPARE(s.dataPort.starts, 2);
    QCOMPARE(s.dataPort.job, osd::DataJob{Kind::TigerTag});
}

void TestDeviceUi::setupCard_data()
{
    setupScreens_data();
}

void TestDeviceUi::setupCard()
{
    QFETCH(Language, language);
    const QString suffix = u"-"_s + QString::fromUtf8(QTest::currentDataTag());
    const auto shot = [&](const char *name) { check(u"setup-card-"_s + QString::fromUtf8(name) + suffix); };
    Screens s(language, EveryMode, false, false, osd::FirmwareNote::None, true);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::None; }));
    const osc::Text format = OSC_TR("OsdUi", "Format"), again = OSC_TR("OsdUi", "Try again");
    s.card.state = osd::Storage::State::NoCard;
    s.ui->startSetup();
    s.show();
    QVERIFY(tapText(&s, language == Language::German ? "Deutsch" : "English"));
    shot("none");
    QVERIFY(!s.tap(format));
    QVERIFY(s.tap(again));
    QCOMPARE(s.ui->page(), Page::SetupCard);
    // Inserted, with exFAT
    s.card.state = osd::Storage::State::NoFileSystem;
    QVERIFY(s.tap(again));
    shot("exfat");
    QVERIFY(s.tap(format));
    shot("question");
    QVERIFY(s.tap(OSC_TR("OsdUi", "Cancel")));
    QCOMPARE(s.card.formats, 0);
    // The card refuses
    s.card.fault = osd::Storage::Written::Failed;
    QVERIFY(s.tap(format));
    QVERIFY(s.tap(format)); // yes
    shot("formatting");
    s.show();
    QCOMPARE(s.card.formats, 0); // first drawn
    s.device->now += 100;
    s.show();
    QCOMPARE(s.card.formats, 1);
    s.show();
    shot("failed");
    s.card.fault = osd::Storage::Written::Ok;
    QVERIFY(s.tap(again));
    s.tapTwice(237, 440); // "Cancel" comes there
    QVERIFY(s.tap(format));
    s.device->now += 100;
    s.show();
    QCOMPARE(s.card.formats, 2);
    QCOMPARE(s.card.state, osd::Storage::State::Ready);
    // Ready: only on request
    s.card.files["/photo.jpg"] = "x";
    s.show();
    QVERIFY(s.tap(format));
    s.tap(28, 56); // no way back there
    QVERIFY(s.tap(OSC_TR("OsdUi", "Cancel")));
    QCOMPARE(s.card.files.size(), std::size_t(1));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Next")));
    QCOMPARE(s.ui->page(), Page::Wifi);
}

// Steps left out or taken back
void TestDeviceUi::setupSteps()
{
    using Kind = osd::DataKind;
    const auto begin = [](Screens *s) {
        s->ui->startSetup();
        s->show();
        QVERIFY(tapText(s, "English"));
        QVERIFY(s->tap(OSC_TR("OsdUi", "Next")));
        QCOMPARE(s->ui->page(), Page::Wifi);
    };
    {
        // Nothing chosen: all stay
        Screens s(Language::English, EveryMode, false, false, osd::FirmwareNote::None, true);
        QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::None; }));
        begin(&s);
        QVERIFY(s.tap(OSC_TR("OsdUi", "Skip")));
        QCOMPARE(s.ui->page(), Page::SetupTags);
        QVERIFY(tapText(&s, "Bambu Lab"));
        s.show();
        QVERIFY(tapText(&s, "Bambu Lab")); // not after all
        s.show();
        QVERIFY(s.tap(OSC_TR("OsdUi", "Skip")));
        QCOMPARE(s.ui->page(), Page::Start);
        QCOMPARE(s.setupsEnded, 1);
        QCOMPARE(s.hidden, 0U);
        QCOMPARE(s.dataPort.starts, 0);
    }
    {
        // Without Wi-Fi nothing to load
        Screens s(Language::English, EveryMode, false, false, osd::FirmwareNote::None, true);
        QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::None; }));
        begin(&s);
        QVERIFY(s.tap(OSC_TR("OsdUi", "Skip")));
        QVERIFY(tapText(&s, "OpenSpool"));
        s.show();
        s.tap(28, 56); // back twice
        QCOMPARE(s.ui->page(), Page::Wifi);
        s.tap(28, 56);
        QCOMPARE(s.ui->page(), Page::SetupCard);
        s.tap(28, 56);
        QCOMPARE(s.ui->page(), Page::SetupLanguage);
        QVERIFY(tapText(&s, "English"));
        QVERIFY(s.tap(OSC_TR("OsdUi", "Next")));
        QVERIFY(s.tap(OSC_TR("OsdUi", "Skip")));
        QVERIFY(s.tap(OSC_TR("OsdUi", "Next"))); // still chosen
        QCOMPARE(s.ui->page(), Page::Start);
        QCOMPARE(s.setupsEnded, 1);
    }
    {
        // A saved network, a reader that comes later
        Screens s(Language::English, EveryMode, true, false, osd::FirmwareNote::None, true);
        begin(&s);
        QVERIFY(s.tap(OSC_TR("OsdUi", "Next")));
        for (const char *name : {"OpenSpool", "OpenPrintTag", "TigerTag", "Bambu Lab"})
            QVERIFY2(s.shows(name), name);
        QVERIFY(tapText(&s, "OpenPrintTag"));
        s.show();
        QVERIFY(tapText(&s, "Bambu Lab"));
        s.show();
        QVERIFY(s.tap(OSC_TR("OsdUi", "Next")));
        check(u"setup-load-two-en"_s);
        QVERIFY(s.tap(OSC_TR("OsdUi", "Load")));
        QCOMPARE(s.dataPort.starts, 0); // not connected yet
        s.radio.address();
        s.air();
        s.databases.tick(0);
        s.show();
        QVERIFY(s.tap(OSC_TR("OsdUi", "Load")));
        QCOMPARE(s.dataPort.job, (osd::DataJob{Kind::OpenPrintTag, Kind::Bambu}));
        s.dataPort.progress = {Kind::OpenPrintTag, 200000, 3300000};
        s.databases.tick(0);
        s.dataPort.progress.done = 2100000;
        s.databases.tick(20000);
        s.show();
        check(u"setup-loading-two-en"_s);
        // Back ends it: other tags maybe
        s.tap(28, 56);
        QCOMPARE(s.ui->page(), Page::SetupTags);
        QCOMPARE(s.databases.view().state, osd::DataView::State::Idle);
        QVERIFY(s.tap(OSC_TR("OsdUi", "Next")));
        QVERIFY(s.tap(OSC_TR("OsdUi", "Later")));
        QCOMPARE(s.ui->page(), Page::Start);
        QCOMPARE(s.setupsEnded, 1);
    }
    {
        // The PC does not end the setup
        Screens s(Language::English, EveryMode, false, false, osd::FirmwareNote::None, true);
        QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::None; }));
        begin(&s);
        s.dataPort.pc = {true, 1, 0, {Kind::OpenPrintTag, 0, 265331}};
        s.databases.tick(0);
        s.show();
        QCOMPARE(s.ui->page(), Page::Wifi);
        s.update->fromPc(1000, 3000000);
        s.show();
        QCOMPARE(s.ui->page(), Page::Firmware);
        s.update->fromPc(0, 0);
        s.show();
        s.tap(28, 56);
        QCOMPARE(s.ui->page(), Page::SetupLanguage);
        QCOMPARE(s.setupsEnded, 0);
    }
    {
        // Chosen before the power was lost
        Screens s(Language::English, EveryMode, false, false, osd::FirmwareNote::None, true,
                  osd::ui::mode::OpenSpool | osd::ui::mode::OpenPrintTag | osd::ui::mode::BambuClone);
        QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::None; }));
        begin(&s);
        QVERIFY(s.tap(OSC_TR("OsdUi", "Skip")));
        QVERIFY(s.tap(OSC_TR("OsdUi", "Next")));
        QCOMPARE(s.hidden, osd::ui::mode::OpenSpool | osd::ui::mode::OpenPrintTag | osd::ui::mode::BambuClone);
    }
    {
        // No tag type in use
        Screens s(Language::English, EveryMode, false, false, osd::FirmwareNote::None, true,
                  osd::ui::mode::OpenSpool | osd::ui::mode::OpenPrintTag | osd::ui::mode::TigerTag | osd::ui::mode::BambuClone);
        QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::None; }));
        QVERIFY(s.ui->usedKinds().empty());
        s.ui->open(Page::Settings);
        s.show();
        QVERIFY(!s.shows("Databases"));
        s.ui->open(Page::Databases);
        s.show();
        QVERIFY(!s.shows("Load") && !s.shows("Update"));
    }
    {
        // The PC takes the reader: still not known
        Screens s(Language::English, EveryMode, false, false, osd::FirmwareNote::None, true);
        s.device->chip = "{}";
        QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::NoReader; }));
        QCOMPARE(s.ui->usedKinds().size(), std::size_t(4));
        s.device->pc = true;
        QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::PcBusy; }));
        QCOMPARE(s.ui->usedKinds().size(), std::size_t(4));
    }
    {
        // This reader knows no OpenPrintTag
        Screens s(Language::English, Rc522, false, false, osd::FirmwareNote::None, true);
        begin(&s);
        QVERIFY(s.tap(OSC_TR("OsdUi", "Skip")));
        QVERIFY(s.shows("OpenPrintTag"));
        QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::None; }));
        QVERIFY(!s.shows("OpenPrintTag") && s.shows("TigerTag"));
    }
    {
        // It is found when only that was chosen
        Screens s(Language::English, Rc522, true, false, osd::FirmwareNote::None, true);
        begin(&s);
        QVERIFY(s.tap(OSC_TR("OsdUi", "Next")));
        QVERIFY(tapText(&s, "OpenPrintTag"));
        s.show();
        QVERIFY(s.tap(OSC_TR("OsdUi", "Next")));
        QVERIFY(s.shows("OpenPrintTag") && s.shows("Load"));
        QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::None; }));
        QVERIFY(!s.shows("OpenPrintTag") && !s.shows("Load"));
        QVERIFY(s.tap(OSC_TR("OsdUi", "Start screen")));
        QCOMPARE(s.setupsEnded, 1);
    }
}

void TestDeviceUi::addedTags_data()
{
    screens_data();
}

// Turned on later: the first download is offered
void TestDeviceUi::addedTags()
{
    using Kind = osd::DataKind;
    namespace mode = osd::ui::mode;
    QFETCH(Language, language);
    const QString suffix = u"-"_s + QString::fromUtf8(QTest::currentDataTag());
    const auto visit = [](Screens *s, const std::vector<osc::Text> &taps) {
        s->ui->open(Page::Settings);
        s->show();
        QVERIFY(s->tap(OSC_TR("OsdUi", "Start screen")));
        QCOMPARE(s->ui->page(), Page::Modes);
        for (const osc::Text &tap : taps) {
            QVERIFY2(s->tap(tap), osd::texts::render(tap).c_str());
            s->show();
        }
        s->tap(28, 56);
    };
    const osc::Text tiger = OSC_TR("OsdUi", "Write TigerTag"), bambu = OSC_TR("OsdUi", "Write Bambu Lab"),
                    openSpool = OSC_TR("OsdUi", "Write OpenSpool"), reset = OSC_TR("TagResetFlow", "Reset tag");
    const osc::Text yes = OSC_TR("OsdUi", "Yes"), no = OSC_TR("OsdUi", "No");
    constexpr std::uint32_t Off = mode::OpenSpool | mode::OpenPrintTag | mode::TigerTag | mode::BambuClone | mode::Reset;
    {
        Screens s(language, EveryMode, true, false, osd::FirmwareNote::None, true, Off);
        QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::None; }));
        s.radio.address();
        s.air();
        // Several: one question
        visit(&s, {tiger, bambu});
        QCOMPARE(s.ui->page(), Page::AskLoad);
        QVERIFY(s.contains("TigerTag, Bambu Lab") && !s.contains("OpenPrintTag"));
        check(u"added-tags"_s + suffix);
        QVERIFY(s.tap(no));
        QCOMPARE(s.ui->page(), Page::Settings);
        QCOMPARE(s.dataPort.starts, 0);
        // Not again, and not for the others
        visit(&s, {});
        QCOMPARE(s.ui->page(), Page::Settings);
        visit(&s, {openSpool, reset}); // built in
        QCOMPARE(s.ui->page(), Page::Settings);
        visit(&s, {tiger});
        QCOMPARE(s.ui->page(), Page::Settings);
        visit(&s, {tiger, tiger});
        QCOMPARE(s.ui->page(), Page::Settings);
        // Only this one, goes on without the page
        visit(&s, {tiger});
        QVERIFY(s.contains("TigerTag") && !s.contains("Bambu Lab"));
        QVERIFY(s.tap(yes));
        QCOMPARE(s.ui->page(), Page::Databases);
        QCOMPARE(s.dataPort.starts, 1);
        QCOMPARE(s.dataPort.job, osd::DataJob{Kind::TigerTag});
        s.tap(28, 56);
        QCOMPARE(s.ui->page(), Page::Settings);
        QCOMPARE(s.dataPort.abandoned, 0);
        // The next one waits
        visit(&s, {bambu});
        visit(&s, {bambu});
        QVERIFY(s.tap(yes));
        QCOMPARE(s.dataPort.starts, 1);
        s.dataPort.reply = osd::DataReply{true, {}};
        s.databases.tick(0);
        s.show();
        QCOMPARE(s.dataPort.starts, 2);
        QCOMPARE(s.dataPort.job, osd::DataJob{Kind::Bambu});
        // Not after "Cancel"
        s.tap(28, 56);
        visit(&s, {tiger});
        visit(&s, {tiger});
        QVERIFY(s.tap(yes));
        QVERIFY(s.tap(OSC_TR("OsdUi", "Cancel")));
        s.show();
        QCOMPARE(s.dataPort.starts, 2);
        QCOMPARE(s.dataPort.abandoned, 1);
        // The PC sends it: no question any more
        visit(&s, {tiger});
        visit(&s, {tiger});
        QCOMPARE(s.ui->page(), Page::AskLoad);
        s.dataPort.pc = {true, 1, 0, {Kind::TigerTag, 0, 265331}};
        s.databases.tick(0);
        s.show();
        QCOMPARE(s.ui->page(), Page::Databases);
        fillData(&s.card);
        s.dataPort.pc.runs = false;
        s.dataPort.pc.saved = 1;
        s.databases.tick(60000);
        s.show();
        QCOMPARE(s.databases.view().state, osd::DataView::State::Done);
        s.tap(28, 56);
        QCOMPARE(s.ui->page(), Page::Settings);
        QCOMPARE(s.dataPort.starts, 2);
        // There already
        visit(&s, {tiger, bambu});
        visit(&s, {tiger, bambu});
        QCOMPARE(s.ui->page(), Page::Settings);
        // The card is gone
        s.card.files.clear();
        visit(&s, {tiger});
        visit(&s, {tiger});
        QCOMPARE(s.ui->page(), Page::AskLoad);
    }
    {
        // Nothing to load without Wi-Fi
        Screens s(language, EveryMode, false, false, osd::FirmwareNote::None, true, Off);
        QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::None; }));
        visit(&s, {tiger});
        QCOMPARE(s.ui->page(), Page::Settings);
    }
}

void TestDeviceUi::databasesScreens_data()
{
    wifiScreens_data();
}

void TestDeviceUi::databasesScreens()
{
    using Kind = osd::DataKind;
    QFETCH(Language, language);
    const QString suffix = u"-"_s + QString::fromUtf8(QTest::currentDataTag());
    const auto shot = [&](const char *name) { check(u"data-"_s + QString::fromUtf8(name) + suffix); };
    const std::unique_ptr<Screens> screens = tigerScreens(language, false);
    Screens &s = *screens;
    s.ui->open(Page::Settings);
    s.show();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Databases")));
    shot("none");
    s.databases.start({std::begin(osc::database::Kinds), std::end(osc::database::Kinds)}, true);
    s.show();
    shot("looking");
    s.dataPort.progress = {Kind::Bambu, 100000, 3044433};
    s.databases.tick(0);
    s.dataPort.progress.done = 1190000;
    s.databases.tick(4000);
    s.show();
    shot("loading");
    fillData(&s.card);
    s.dataPort.reply = osd::DataReply{true, {}};
    s.databases.tick(9000);
    s.show();
    shot("loaded");
    // What failed, each reason once
    s.databases.start({Kind::OpenSpool}, true);
    s.dataPort.reply = osd::DataReply{true,
                                      {{{Kind::OpenSpool, Kind::OpenPrintTag, Kind::Bambu}, OSC_TR("OsdTiger", "The microSD card is full.")},
                                       {{Kind::TigerTag}, osc::Text("", "HTTP 404")}}};
    s.databases.tick(9000);
    s.show();
    shot("failed");
    // Two were not loaded to their end
    setIncomplete(&s.card, Kind::TigerTag);
    setIncomplete(&s.card, Kind::Bambu);
    s.databases.cancel();
    s.databases.start({Kind::OpenSpool}, false);
    s.ui->open(Page::Settings);
    s.show();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Databases")));
    shot("offline");
    s.databases.cancel();
    s.card.state = osd::Storage::State::NoCard;
    s.databases.start({Kind::OpenSpool}, true);
    s.show();
    shot("no-card");
    s.card.state = osd::Storage::State::Ready;
    // From the PC
    s.dataPort.pc = {true, 1, 0, {Kind::OpenPrintTag, 0, 265331}};
    s.databases.tick(10000);
    s.dataPort.pc.progress.done = 100000;
    s.databases.tick(13000);
    s.show();
    shot("pc");
}

void TestDeviceUi::databasesUpdate()
{
    using Kind = osd::DataKind;
    const std::unique_ptr<Screens> screens = tigerScreens(Language::English, false);
    Screens &s = *screens;
    s.ui->open(Page::Settings);
    s.show();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Databases")));
    QVERIFY(s.shows("built in") && s.shows("not loaded"));
    // Without Wi-Fi
    QVERIFY(s.tap(OSC_TR("OsdUi", "Load")));
    QCOMPARE(s.dataPort.starts, 0);
    QCOMPARE(s.databases.view().state, osd::DataView::State::Failed);
    openList(&s);
    QVERIFY(tapText(&s, "Heimnetz"));
    QVERIFY(s.type(u"abcdefgh"_s));
    QVERIFY(s.key(u"OK"_s));
    s.radio.address();
    s.air();
    s.ui->open(Page::Settings);
    s.show();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Databases")));
    QCOMPARE(s.wifi->view().state, osd::WifiView::State::Connected);
    // One type by its row
    QVERIFY(s.tap(plain("Bambu Lab")));
    QCOMPARE(s.dataPort.starts, 1);
    QCOMPARE(s.dataPort.job, osd::DataJob{Kind::Bambu});
    QVERIFY(s.contains("Bambu Lab ..."));
    // Its row and the others do nothing now
    QVERIFY(s.tap(plain("TigerTag")));
    QCOMPARE(s.dataPort.starts, 1);
    s.dataPort.progress = {Kind::Bambu, 0, 3000000};
    s.databases.tick(0);
    s.dataPort.progress.done = 1000000;
    s.databases.tick(5000);
    s.show();
    QVERIFY(s.contains("Bambu Lab: 1.0 of 3.0 MB"));
    QVERIFY(s.contains("about 10 s left"));
    // Goes on without the page
    s.tap(28, 56);
    QCOMPARE(s.ui->page(), Page::Settings);
    QCOMPARE(s.dataPort.abandoned, 0);
    fillData(&s.card);
    s.dataPort.reply = osd::DataReply{true, {}};
    s.databases.tick(6000);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Databases")));
    QVERIFY(s.shows("Loaded.") && s.shows("2098-01-02") && !s.shows("built in"));
    // All, given up
    QVERIFY(s.tap(OSC_TR("OsdUi", "Update")));
    QCOMPARE(s.dataPort.job.size(), std::size(osc::database::Kinds));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Cancel")));
    QCOMPARE(s.dataPort.abandoned, 1);
    QVERIFY(s.shows("Update"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Update")));
    s.dataPort.reply = osd::DataReply{false, {}};
    s.databases.tick(7000);
    s.show();
    QVERIFY(s.shows("No update needed."));
    // A result is seen once
    s.tap(28, 56);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Databases")));
    QVERIFY(!s.shows("No update needed."));
}

// The page comes by itself, but only once
void TestDeviceUi::databasesFromPc()
{
    using Kind = osd::DataKind;
    using State = osd::DataView::State;
    const std::unique_ptr<Screens> screens = tigerScreens(Language::English, false);
    Screens &s = *screens;
    s.ui->open(Page::Language);
    s.show();
    s.databases.tick(0);
    s.show();
    QCOMPARE(s.ui->page(), Page::Language);
    s.dataPort.pc = {true, 1, 0, {Kind::OpenSpool, 0, 100000}};
    s.databases.tick(100);
    s.show();
    QCOMPARE(s.ui->page(), Page::Databases);
    QVERIFY(s.shows("From the PC") && s.contains("OpenSpool: 0.0 of 0.1 MB") && !s.shows("Cancel") && !s.shows("Load") && !s.shows("Update"));
    s.databases.start({Kind::Bambu}, true); // not now
    QCOMPARE(s.dataPort.starts, 0);
    s.tap(28, 56);
    QCOMPARE(s.ui->page(), Page::Language);
    s.databases.tick(200);
    s.show();
    QCOMPARE(s.ui->page(), Page::Language);
    // Between two files it stays
    fillData(&s.card);
    s.dataPort.pc = {false, 1, 1, {Kind::OpenSpool, 100000, 100000}};
    s.databases.tick(1000);
    s.databases.tick(2100);
    QCOMPARE(s.databases.view().state, State::FromPc);
    s.dataPort.pc = {true, 2, 1, {Kind::TigerTag, 0, 2600000}};
    s.databases.tick(2150);
    s.dataPort.pc.begun = 3;
    s.databases.tick(2200);
    s.ui->open(Page::Databases);
    s.show();
    QVERIFY(s.contains("TigerTag: 0.0 of 2.6 MB"));
    // Then it says how it went
    s.dataPort.pc = {false, 3, 3, {Kind::TigerTag, 500, 500}};
    s.databases.tick(2300);
    s.databases.tick(4300);
    s.show();
    QCOMPARE(s.databases.view().state, State::Done);
    QVERIFY(s.shows("Loaded.") && s.shows("2099-01-02"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Databases")));
    // A file that did not arrive changes nothing
    s.dataPort.pc = {true, 4, 3, {Kind::Bambu, 0, 500}};
    s.databases.tick(5000);
    s.dataPort.pc.runs = false;
    s.databases.tick(5100);
    s.databases.tick(7100);
    QCOMPARE(s.databases.view().state, State::Idle);
    // Given up between the data and its index
    s.dataPort.pc = {true, 5, 3, {Kind::OpenPrintTag, 0, 500}};
    s.databases.tick(8000);
    s.card.files[osd::dataPath(osc::originals::dataName(Kind::OpenPrintTag))][10] ^= 1;
    s.dataPort.pc = {false, 5, 4, {Kind::OpenPrintTag, 500, 500}};
    s.databases.tick(8100);
    s.databases.tick(10100);
    s.show();
    QVERIFY(s.shows("not loaded") && !s.shows("Loaded."));
    QCOMPARE(s.databases.view().state, State::Idle);
}

// The card changes after the start
void TestDeviceUi::databasesSetting()
{
    const std::unique_ptr<Screens> screens = tigerScreens(Language::English, false);
    Screens &s = *screens;
    const auto open = [&s] {
        s.ui->open(Page::Settings);
        s.show();
        QVERIFY(s.tap(OSC_TR("OsdUi", "Databases")));
    };
    open();
    QVERIFY(s.shows("not loaded") && s.shows("built in"));
    fillData(&s.card);
    open();
    QVERIFY(!s.shows("not loaded") && !s.shows("built in") && !s.shows("incomplete"));
    for (const osd::DataKind kind : osc::database::Kinds) {
        setIncomplete(&s.card, kind);
        open();
        QVERIFY2(s.shows("incomplete"), osc::database::name(kind));
        fillData(&s.card);
    }
    s.card.state = osd::Storage::State::NoCard;
    open();
    QVERIFY(s.shows("not loaded") && s.shows("built in"));
}

// Large lists come from the card, when needed
void TestDeviceUi::listsOfCard()
{
    Screens s(Language::English, EveryMode, false, false, osd::FirmwareNote::None, true);
    fillData(&s.card);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::None; }));
    int readings = 0;
    const auto reading = [&s, &readings] {
        readings += s.ui->page() == Page::Reading;
        s.read();
    };
    const auto filament = [&s, &reading] {
        s.tap(160, 130);
        reading();
        QCOMPARE(s.ui->page(), Page::Makers);
    };
    const auto maker = [&s, &reading](const char *name) {
        const bool tapped = s.tap(plain(name));
        reading();
        return tapped;
    };
    // OpenPrintTag has its own one
    s.ui->openForm(osd::ui::Ui::Format::OpenPrintTag);
    s.show();
    s.tap(160, 130);
    QCOMPARE(s.ui->page(), Page::Reading);
    QVERIFY(s.contains("Reading the card"));
    check(u"list-reading"_s);
    s.tap(28, 56); // back while it is read
    QCOMPARE(s.ui->page(), Page::Form);
    filament();
    QVERIFY(s.shows("Prusament") && !s.shows("Bambu Lab") && !s.shows("Acme"));
    // Its materials only now
    QVERIFY(s.tap(plain("Prusament")));
    QCOMPARE(s.ui->page(), Page::Reading);
    check(u"list-reading-maker"_s);
    s.tap(28, 56);
    QCOMPARE(s.ui->page(), Page::Makers);
    QVERIFY(maker("Prusament"));
    QCOMPARE(s.ui->page(), Page::Materials);
    QVERIFY(s.tap(plain("PLA")));
    QVERIFY(s.contains("#FF8000"));
    check(u"list-colors"_s);
    // Seven weights, each with its own spool
    QVERIFY(s.tap(plain("Seven")));
    QCOMPARE(s.ui->page(), Page::Form);
    QCOMPARE(int(s.ui->filament().values.weights[6]), 7);
    QCOMPARE(int(s.ui->filament().values.spools[6]), 2015);
    QCOMPARE(int(s.ui->filament().values.spools[5]), 0);
    QVERIFY(!s.shows("Color code"));
    // Without a code the user picks one
    for (const char *name : {"Uncoded", "Glass"}) {
        filament();
        QVERIFY(maker("Prusament"));
        QVERIFY(s.tap(plain("PLA")));
        QVERIFY(s.tap(plain(name)));
        QCOMPARE(s.ui->page(), Page::Form);
        QVERIFY(s.ui->filament().data.colorHex.empty());
        check(u"list-form-"_s + QString::fromLatin1(name));
        s.drag(400, 190);
        lvgl(1000);
        QVERIFY(s.tap(OSC_TR("OsdUi", "Color code")));
        QCOMPARE(s.ui->page(), Page::Palette);
        QVERIFY(s.tap(OSC_TR("OsdUi", "Green")));
        QCOMPARE(s.ui->filament().data.colorHex, "388E3C");
        QVERIFY(s.shows("Color code"));
        s.drag(190, 400);
        lvgl(1000);
    }
    // A listed name may be too long
    QVERIFY(!s.shows("Color name"));
    readings = 0;
    filament();
    QVERIFY(maker("Prusament"));
    QCOMPARE(readings, 0); // in memory: at once
    QVERIFY(s.tap(plain("PETG")));
    const QList<lv_obj_t *> labels = s.labels();
    const auto cut = std::find_if(labels.begin(), labels.end(), [&s](lv_obj_t *l) { return s.text(l).startsWith(u"xxxx"_s); });
    QVERIFY(cut != labels.end());
    lv_area_t place;
    lv_obj_get_coords(*cut, &place);
    s.tap(place.x1 + 20, (place.y1 + place.y2) / 2);
    QCOMPARE(s.ui->page(), Page::Form);
    s.drag(400, 190);
    lvgl(1000);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Color name")));
    QVERIFY(s.key(QString::fromUtf8(LV_SYMBOL_BACKSPACE)));
    QVERIFY(s.key(u"OK"_s));
    QCOMPARE(s.ui->filament().data.colorName, std::string(63, 'x'));
    QCOMPARE(s.ui->filament().data.maxTemp, 250);
    QVERIFY(s.ui->filament().listed && !s.shows("Color name"));
    // Others: the filament list
    s.ui->openForm(osd::ui::Ui::Format::OpenSpool);
    s.show();
    filament();
    QVERIFY(s.shows("Acme"));
    // Without its own list as before
    s.card.files.erase(osd::dataPath(osc::originals::indexName(osd::DataKind::OpenPrintTag)));
    s.ui->openForm(osd::ui::Ui::Format::OpenPrintTag);
    s.show();
    filament();
    QVERIFY(s.shows("Acme"));
    // Card pulled out: the built-in one, with materials
    s.card.state = osd::Storage::State::NoCard;
    s.tap(28, 56);
    filament();
    QVERIFY(!s.shows("Acme") && maker("3D-Fuel"));
    QVERIFY(s.ui->page() == Page::Materials || s.ui->page() == Page::Colors);
    s.card.state = osd::Storage::State::Ready;
    // Damaged: the built-in one
    s.card.files[osd::dataPath(osc::originals::dataName(osd::DataKind::OpenSpool))].resize(50);
    s.lists.changed();
    s.ui->openForm(osd::ui::Ui::Format::OpenSpool);
    s.show();
    filament();
    QVERIFY(!s.shows("Acme"));
    QCOMPARE(&s.lists.table(osd::DataKind::OpenSpool), &osd::filaments::shipped());
}

void TestDeviceUi::listsOfCardWithSpool()
{
    Screens s(Language::English, Rc522, false, true);
    fillData(&s.card);
    s.server.spools = {{1, R"("name":"Sky","material":"PLA","vendor":{"name":"Acme"})", false, {}, {}}};
    storeServer(&s);
    s.net();
    QVERIFY(tapText(&s, "Spoolman"));
    s.net();
    QVERIFY(tapStart(&s, "#1 ·"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Write")));
    QCOMPARE(s.ui->page(), Page::Reading);
    s.read();
    QCOMPARE(s.ui->page(), Page::Form);
    QCOMPARE(s.ui->filament().data.colorHex, "0000FF"); // only the list has it
    QCOMPARE(s.ui->filament().data.weight, "1000");
    s.tap(28, 56);
    QCOMPARE(s.ui->page(), Page::Spool);
}

// ---- A tag wakes the dark display

namespace {

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic error "-Wswitch" // every page must be listed
#endif

// As it opens, nothing typed; empty: no page
std::optional<bool> givesWay(Page page)
{
    switch (page) {
    case Page::Settings:
    case Page::Brightness:
    case Page::Timeout:
    case Page::Language:
    case Page::Modes:
    case Page::Sounds:
    case Page::Sound:
    case Page::Volume:
    case Page::Wifi:
    case Page::SpoolmanSettings:
    case Page::TagPasswords:
    case Page::TagPassword:
    case Page::PasswordFiles:
    case Page::Databases:
        return true;
    case Page::Start: // is there already
    case Page::Tag:   // leaves by itself
    case Page::Form:
    case Page::Makers:
    case Page::Materials:
    case Page::Colors:
    case Page::OwnMaker:
    case Page::Types:
    case Page::Palette:
    case Page::Hex:
    case Page::ColorName:
    case Page::Temperature:
    case Page::Weight:
    case Page::OwnWeight:
    case Page::Diameter:
    case Page::Protection:
    case Page::WifiName:
    case Page::WifiPassword:
    case Page::WifiNetwork: // not connected
    case Page::Spools:
    case Page::Spool:
    case Page::SpoolmanResult:
    case Page::SpoolmanServer:
    case Page::SpoolmanUser:
    case Page::SpoolmanPassword:
    case Page::SpoolmanForget:
    case Page::CloneMaterials:
    case Page::CloneTypes:
    case Page::CloneColors:
    case Page::CloneScans:
    case Page::CloneSource:
    case Page::TagPasswordDelete:
    case Page::PasswordImport:
    case Page::PasswordExport:
    case Page::PasswordRepeat:
    case Page::PasswordWork:
    case Page::PasswordChoice:
    case Page::PasswordName:
    case Page::PasswordCreate:
    case Page::Firmware: // no update worked
    case Page::TigerBrands:
    case Page::TigerProducts:
    case Page::TigerMaterials:
    case Page::TigerFinishes:
    case Page::AskLoad:
    case Page::Reading:
    case Page::SetupLanguage:
    case Page::SetupCard:
    case Page::SetupTags:
    case Page::WriteSpool:
    case Page::Weigh:
    case Page::EmptySpool:
    case Page::SpoolOrder:
    case Page::Locations:
    case Page::Location:
    case Page::TagFormats:
    case Page::NewSpool:
    case Page::NewSpoolFilament:
    case Page::OtherFilaments:
    case Page::OtherFilament:
    case Page::NewSpoolWeight:
        return false;
    }
    return {};
}

#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

// First page that gives way, -1: none
int firstToGive(Screens *s)
{
    for (int i = 0; givesWay(Page(i)).has_value(); ++i) {
        s->ui->open(Page(i));
        if (s->ui->placedInTheDark() || s->ui->page() != Page(i))
            return i;
    }
    s->ui->open(Page::Start);
    return -1;
}

// true: the start screen shows
bool placed(Screens *s)
{
    const Page before = s->ui->page();
    const bool gives = s->ui->placedInTheDark();
    s->show();
    if (s->ui->page() != (gives ? Page::Start : before))
        QTest::qFail("wrong page", __FILE__, __LINE__);
    return gives;
}

} // namespace

void TestDeviceUi::placedInTheDark()
{
    Screens s(Language::English, EveryMode, false, true, osd::FirmwareNote::None, true);
    int count = 0;
    while (const std::optional<bool> gives = givesWay(Page(count))) {
        const QByteArray number = QByteArray::number(count);
        s.ui->open(Page(count));
        QVERIFY2(s.ui->placedInTheDark() == *gives, number.constData());
        QVERIFY2(s.ui->page() == (*gives ? Page::Start : Page(count)), number.constData());
        ++count;
    }
    QVERIFY(count > int(Page::NewSpoolWeight));
    // Never during the first start
    s.ui->startSetup();
    QCOMPARE(firstToGive(&s), -1);
}

void TestDeviceUi::placedWhileBusy()
{
    Screens s(Language::English, Rc522, false, true, osd::FirmwareNote::None, true);
    const auto state = [&] { return s.device->session.view().state; };
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::None; }));
    FakeNtag tag(u"NTAG215"_s), locked(u"NTAG215"_s);
    writeOpenSpool(&tag);
    locked.lock = QByteArray::fromHex("FFFFFF0FBD");
    s.device->session.begin(osd::resetMode({}, nullptr), s.device->now);
    for (const State wanted : {State::Wait, State::Check, State::Ask, State::Write, State::Done}) {
        if (wanted == State::Check)
            s.device->place(&tag);
        if (wanted == State::Write)
            s.device->session.answer(true, s.device->now);
        QVERIFY(s.device->until(wanted));
        QCOMPARE(firstToGive(&s), -1);
        QCOMPARE(state(), wanted);
    }
    s.device->session.leave(s.device->now);
    s.device->noTag();
    QVERIFY(s.device->until(Tag::None));
    s.device->place(&locked);
    s.device->session.begin(osd::resetMode({}, nullptr), s.device->now);
    QVERIFY(s.device->until(State::Refused));
    QCOMPARE(firstToGive(&s), -1);
    s.device->session.leave(s.device->now);
    s.show();
    // Questions from the PC
    addTransfer(&s, somePasswords());
    QCOMPARE(firstToGive(&s), -1);
    QCOMPARE(s.transfer->asks(), osd::Transfer::Asks::Save);
    s.show();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Save")));
    QCOMPARE(s.transfer->asks(), osd::Transfer::Asks::Key);
    QCOMPARE(firstToGive(&s), -1);
    s.device->now += 500;
    QVERIFY(s.tap(OSC_TR("OsdUi", "Yes")));
    s.ui->open(Page::Settings);
    s.show();
    QVERIFY(placed(&s));
}

// Still offers the data of a new type
void TestDeviceUi::placedOnModes()
{
    namespace mode = osd::ui::mode;
    Screens s(Language::English, EveryMode, true, false, osd::FirmwareNote::None, true, mode::TigerTag | mode::Reset);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::None; }));
    const auto open = [&s](const osc::Text &turnedOn) {
        s.ui->open(Page::Modes);
        s.show();
        QVERIFY(s.tap(turnedOn));
        QCOMPARE(s.ui->page(), Page::Modes);
    };
    open(osc::tagreset::Flow::title());
    QCOMPARE(s.hidden, mode::TigerTag);
    QVERIFY(placed(&s));
    open(OSC_TR("OsdUi", "Write TigerTag"));
    QCOMPARE(s.hidden, 0u);
    QVERIFY(!placed(&s));
    s.tap(28, 56);
    QCOMPARE(s.ui->page(), Page::AskLoad);
    QVERIFY(!placed(&s));
    QVERIFY(s.contains("TigerTag"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "No")));
    QCOMPARE(s.ui->page(), Page::Settings);
    QVERIFY(placed(&s));
}

void TestDeviceUi::placedOnNetwork()
{
    using State = osd::WifiView::State;
    const auto connected = [](const Screens &s) { return s.wifi->view().state == State::Connected; };
    {
        Screens s(Language::English, Rc522, true);
        s.ui->open(Page::WifiNetwork);
        s.show();
        QCOMPARE(s.wifi->view().state, State::Joining);
        QVERIFY(!placed(&s));
        s.radio.address();
        s.air();
        QVERIFY(connected(s) && s.wifi->view().stored);
        QVERIFY(placed(&s));
    }
    {
        Screens s(Language::English, Rc522, true);
        s.ui->open(Page::WifiNetwork);
        s.show();
        s.refuse(201);
        QCOMPARE(s.wifi->view().state, State::Failed);
        QVERIFY(!placed(&s));
    }
    Screens s;
    openList(&s);
    QVERIFY(tapText(&s, "Heimnetz"));
    QVERIFY(s.type(u"abcd"_s));
    QVERIFY(!placed(&s));
    QVERIFY(s.type(u"efgh"_s));
    QVERIFY(s.key(u"OK"_s));
    s.radio.address();
    s.air();
    QCOMPARE(s.radio.lastPassword, "abcdefgh");
    QVERIFY(s.wifi->view().askKey);
    QVERIFY(!placed(&s));
    QVERIFY(s.tap(OSC_TR("OsdUi", "No")));
    QVERIFY(connected(s) && !s.wifi->view().stored);
    QVERIFY(!placed(&s));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Save")));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Yes")));
    QVERIFY(connected(s) && s.wifi->view().stored);
    QVERIFY(placed(&s));
}

void TestDeviceUi::placedOnServer_data()
{
    QTest::addColumn<QByteArray>("row"); // opened, empty: none
    QTest::addColumn<QString>("typed");
    QTest::newRow("untouched") << QByteArray() << QString();
    QTest::newRow("address") << "Address"_ba << u"/a"_s;
    QTest::newRow("address, same") << "Address"_ba << QString();
    QTest::newRow("user") << "User name"_ba << u"/a"_s;
    QTest::newRow("password") << "Password"_ba << u"/a"_s;
    QTest::newRow("no password any more") << "Password"_ba << QString();
}

void TestDeviceUi::placedOnServer()
{
    QFETCH(const QByteArray, row);
    QFETCH(const QString, typed);
    Screens s(Language::English, Rc522, false, true);
    storeServer(&s, "hans", "Blau-Wal 7");
    s.net();
    s.ui->open(Page::Settings);
    s.show();
    QVERIFY(tapText(&s, "Spoolman"));
    if (!row.isEmpty()) {
        QVERIFY(tapText(&s, row.constData()));
        QVERIFY(typeExact(&s, typed));
        QVERIFY(!placed(&s));
        QVERIFY(s.key(u"OK"_s) || (s.key(u"ABC"_s) && s.key(u"OK"_s)));
    }
    QCOMPARE(s.ui->page(), Page::SpoolmanSettings);
    QCOMPARE(placed(&s), typed.isEmpty() && row != "Password");
    // Not saved, so it is still there
    if (row != "Password")
        QCOMPARE(s.contains("/a"), !typed.isEmpty());
}

void TestDeviceUi::placedOnDatabases()
{
    using Kind = osd::DataKind;
    using State = osd::DataView::State;
    Screens s(Language::English, EveryMode, false, false, osd::FirmwareNote::None, true);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::None; }));
    pickJadeWhite(&s);
    QCOMPARE(s.ui->page(), Page::Form);
    QVERIFY(!placed(&s));
    const auto open = [&s] {
        s.ui->open(Page::Settings);
        s.show();
        QVERIFY(s.tap(OSC_TR("OsdUi", "Databases")));
        QCOMPARE(s.ui->page(), Page::Databases);
    };
    open();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Load"))); // no Wi-Fi
    QCOMPARE(s.databases.view().state, State::Failed);
    QVERIFY(!placed(&s));
    QCOMPARE(s.databases.view().state, State::Failed);
    s.tap(28, 56);
    // A result is seen once
    open();
    s.databases.start({Kind::OpenSpool}, true);
    s.dataPort.reply = osd::DataReply{false, {}};
    s.databases.tick(0);
    s.show();
    QVERIFY(s.shows("No update needed."));
    QVERIFY(placed(&s));
    open();
    QVERIFY(!s.shows("No update needed."));
    // Sent by the PC over another page
    long long now = 0;
    const auto fromPc = [&] {
        s.dataPort.pc = {true, s.dataPort.pc.begun + 1, 0, {Kind::OpenSpool, 0, 100000}};
        s.databases.tick(now += 100);
        s.show();
        s.dataPort.pc.runs = false;
        s.databases.tick(now += 60000);
        s.show();
        QCOMPARE(s.databases.view().state, State::Idle);
        QCOMPARE(s.ui->page(), Page::Databases);
    };
    for (const Page below : {Page::Start, Page::Language}) {
        s.ui->open(below);
        s.show();
        fromPc();
        QVERIFY(placed(&s));
    }
    s.ui->openForm(osd::ui::Ui::Format::OpenSpool);
    s.show();
    fromPc();
    QVERIFY(!placed(&s));
    s.tap(28, 56);
    QCOMPARE(s.ui->page(), Page::Form);
    QCOMPARE(s.ui->filament().data.colorName, "Jade White");
}

void TestDeviceUi::placedOnFirmware()
{
    using Note = osd::FirmwareNote;
    using State = osd::UpdateView::State;
    {
        Screens s(Language::English, Rc522, false, false, Note::Checking);
        s.ui->open(Page::Firmware);
        s.show();
        QVERIFY(!placed(&s));
        s.ui->confirmed();
        s.show();
        QVERIFY(s.contains("The update worked."));
        QVERIFY(placed(&s));
        // Not read yet
        s.ui->open(Page::Settings);
        s.show();
        QVERIFY(tapFirmware(&s));
        QVERIFY(s.contains("The update worked."));
    }
    {
        Screens s(Language::English, Rc522, false, false, Note::WentBack);
        s.ui->open(Page::Firmware);
        s.show();
        QVERIFY(!placed(&s));
        QVERIFY(s.contains("The device went back to v1005."));
    }
    Screens s(Language::English, Rc522, true);
    s.ui->open(Page::Settings);
    s.show();
    QVERIFY(tapFirmware(&s));
    QCOMPARE(s.update->view().state, State::Failed); // no Wi-Fi
    QVERIFY(!placed(&s));
    s.radio.address();
    s.air();
    QVERIFY(s.tap(OSC_TR("OsdUi", "Try again")));
    QCOMPARE(s.update->view().state, State::Looking);
    QVERIFY(!placed(&s));
    s.releases.offers(1006);
    s.update->tick(s.device->now);
    s.show();
    QVERIFY(!placed(&s));
    QVERIFY(s.shows("Install"));
}

QTEST_GUILESS_MAIN(TestDeviceUi)
#include "tst_deviceui.moc"

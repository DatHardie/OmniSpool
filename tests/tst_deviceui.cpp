#include "fakedevice.h"

#include <OsdFonts.h>
#include <OsdUi.h>
#include <OsdWidgets.h>

#include <QDir>
#include <QImage>
#include <QTest>

#include <memory>

using namespace Qt::StringLiterals;
using namespace fakedevice;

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

void flush(lv_display_t *display, const lv_area_t *area, std::uint8_t *pixels)
{
    const int bytes = lv_area_get_width(area) * 2;
    for (int y = area->y1; y <= area->y2; ++y, pixels += bytes)
        memcpy(g_panel.scanLine(y) + area->x1 * 2, pixels, size_t(bytes));
    lv_display_flush_ready(display);
}

void lvgl(int ms = 100)
{
    for (; ms > 0; ms -= 10) {
        g_ms += 10;
        lv_timer_handler();
    }
}

// The screens with an emulated reader
class Screens
{
public:
    explicit Screens(Language language = Language::English, const char *reader = Rc522)
        : device(std::make_unique<Device>(reader))
    {
        osd::texts::setLanguage(language);
        device->render = osd::texts::render;
        osd::ui::Settings settings;
        settings.firmware = 1004;
        settings.offSeconds = 30;
        ui = std::make_unique<osd::ui::Ui>(device->session, settings,
                                           osd::ui::Hooks{[this] { return device->now; },
                                                          [this](std::uint32_t s) { offSeconds = s; },
                                                          [this](Language l) { stored = l; }});
        ui->create(lv_screen_active());
        show();
    }

    void show()
    {
        ui->update();
        lvgl();
    }
    template <typename Until>
    bool until(Until reached)
    {
        const bool ok = device->until(reached);
        show();
        return ok;
    }
    // Finger on a point
    void tap(int x, int y)
    {
        g_finger = {x, y};
        g_down = true;
        lvgl();
        g_down = false;
        lvgl();
        show();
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

    std::unique_ptr<Device> device;
    std::unique_ptr<osd::ui::Ui> ui;
    std::uint32_t offSeconds = 12345;
    Language stored = Language::English;
};

// Every text lies inside screen and parent
QString misplaced()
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
    void tagPageCloses();
    void stepInPlace();
    void colors();
    void cleanupTestCase();

private:
    // Checks the screen; PNG with OMNISPOOL_DEVICE_SCREENSHOT_DIR
    void check(const QString &name);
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
    lv_indev_t *touch = lv_indev_create();
    lv_indev_set_type(touch, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(touch, [](lv_indev_t *, lv_indev_data_t *data) {
        data->point = g_finger;
        data->state = g_down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    });
    QVERIFY(osd::fonts::begin());
}

void TestDeviceUi::check(const QString &name)
{
    lvgl();
    if (!m_dir.isEmpty()) {
        QVERIFY(QDir().mkpath(m_dir));
        QVERIFY(g_panel.save(m_dir + u'/' + name + u".png"_s));
    }
    QVERIFY2(misplaced().isEmpty(), qPrintable(name + u":\n"_s + misplaced()));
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
    const osc::Text reset = OSC_TR("OsdUi", "Reset tag");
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
        s.device->session.begin(osd::resetMode({}), s.device->now);
        s.show();
        shot("reset-wait");
        s.tap(160, 440);
        // The refused tag still lies there
        FakeNtag locked(u"NTAG215"_s);
        locked.lock = QByteArray::fromHex("FFFFFF0FBD");
        s.device->place(&locked);
        s.device->session.begin(osd::resetMode({}), s.device->now);
        QVERIFY(s.until([&] { return s.device->session.view().state == State::Refused; }));
        shot("reset-locked");
        QVERIFY(s.tap(OSC_TR("OsdUi", "Other tag")));
        s.device->run(2000);
        s.show();
        QVERIFY(s.shows(osd::texts::render(OSC_TR("OsdUi", "Place another tag")).c_str()));
        shot("reset-wait-other");
        s.device->noTag();
        // Another tag than the one asked for
        s.device->place(&tag);
        s.tap(160, 440);
        s.device->session.begin(osd::resetMode("00112233445566"), s.device->now);
        QVERIFY(s.until([&] { return s.device->session.view().state == State::Refused; }));
        shot("reset-refused");
        s.tap(80, 440);
        s.device->tag = [&](const QJsonObject &o) {
            return o.value(u"cmd"_s) == "select"_L1 ? tag.handle(o) : error("read_failed");
        };
        s.device->session.begin(osd::resetMode({}), s.device->now);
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
        Screens s(language);
        FakeClassic bambu = bambuTag();
        s.device->place(&bambu);
        QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
        shot("start-bambu");
        // Not possible: the tile tells why
        s.tap(83, 270);
        QCOMPARE(s.device->session.view().state, State::None);
        QVERIFY(!s.device->session.view().card.resetBlockers.empty());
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
    QVERIFY(s.tap(OSC_TR("OsdUi", "Reset tag")));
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
    QVERIFY(s.tap(OSC_TR("OsdUi", "Reset tag")));
    QVERIFY(s.until([&] { return s.device->session.view().state == State::Check; }));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Cancel")));
    QCOMPARE(s.device->session.view().state, State::None);
    // At the question
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Reset tag")));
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
    // UID in full beside a long chip name
    FakeNtag clone(u"NTAG215"_s);
    clone.sig = QString(64, u'0');
    s.device->place(&clone);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    QVERIFY(!s.device->session.view().card.warning.isEmpty());
    QVERIFY(s.shows(clone.uid.toLatin1().constData()));
    QVERIFY2(misplaced().isEmpty(), qPrintable(misplaced()));
    // The longest step stays inside the card
    FakeClassic classic(64);
    classic.block0Writable = true;
    s.device->place(&classic);
    int longest = 0;
    while (s.device->session.view().tag != Tag::Present || s.device->session.view().card.uid != "3A1C6DAE") {
        s.device->turn();
        s.show();
        if (s.device->session.view().tag != Tag::Checking)
            continue;
        const lv_obj_t *screen = lv_screen_active();
        for (uint32_t i = 0; i < lv_obj_get_child_count(screen); ++i) {
            lv_obj_t *child = lv_obj_get_child(screen, int32_t(i));
            if (!lv_obj_check_type(child, &lv_label_class) || lv_obj_get_y(child) < 150 || lv_obj_get_y(child) > 195)
                continue;
            longest = std::max(longest, int(strlen(lv_label_get_text(child))));
            QVERIFY(lv_obj_get_y(child) + lv_obj_get_height(child) <= 196);
        }
    }
    QVERIFY(longest > 20);
    // PC at work before a reader was found
    Screens none;
    none.device->chip = "{}";
    QVERIFY(none.until([&] { return none.device->session.view().tag == Tag::NoReader; }));
    none.device->pc = true;
    QVERIFY(none.until([&] { return none.device->session.view().tag == Tag::PcBusy; }));
    QVERIFY(!none.shows(" used by the PC"));
}

void TestDeviceUi::settingsByTouch()
{
    Screens s;
    s.tap(292, 56);
    QVERIFY(s.shows("Display off after"));
    QVERIFY(s.shows("30 s"));
    QVERIFY(s.shows("v1004"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Display off after")));
    QVERIFY(s.tap(OSC_TR("OsdUi", "%1 min").arg(5)));
    QCOMPARE(s.offSeconds, 300u);
    QVERIFY(s.shows("5 min"));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Display off after")));
    QVERIFY(s.tap(OSC_TR("OsdUi", "Never")));
    QCOMPARE(s.offSeconds, 0u);
    QVERIFY(s.tap(OSC_TR("OsdUi", "Language")));
    QVERIFY(s.tap(osc::Text("", "Deutsch")));
    QCOMPARE(s.stored, Language::German);
    QVERIFY(s.shows("Sprache"));
    s.tap(28, 56);
    QVERIFY(s.shows("OmniSpool"));
}

void TestDeviceUi::tagPageCloses()
{
    Screens s;
    FakeNtag tag(u"NTAG215"_s);
    s.device->place(&tag);
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::Present; }));
    s.tap(160, 140);
    QVERIFY(s.shows("Chip"));
    s.device->noTag();
    QVERIFY(s.until([&] { return s.device->session.view().tag == Tag::None; }));
    QVERIFY(s.shows("Place a tag on the reader"));
    // The tile without a tag does nothing
    QVERIFY(s.tap(OSC_TR("OsdUi", "Reset tag")));
    QCOMPARE(s.device->session.view().state, State::None);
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

void TestDeviceUi::colors()
{
    using osd::ui::parseColor;
    QCOMPARE(parseColor("FF00AA", 1), 0xFF00AAu);
    QCOMPARE(parseColor("ff00aa80", 1), 0xFF00AAu);
    for (const char *bad : {"", "FF00A", "FF00AA8", "GG0000", "FF 0AA", "-1FFFF", "#FF00AA"})
        QCOMPARE(parseColor(bad, 1), 1u);
}

void TestDeviceUi::cleanupTestCase()
{
    osd::texts::setLanguage(Language::English);
}

QTEST_GUILESS_MAIN(TestDeviceUi)
#include "tst_deviceui.moc"

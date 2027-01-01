// Look and building blocks of the window
#include "core/processtracker.h"
#include "core/readerconnection.h"
#include "core/usedtags.h"
#include "desktopfont.h"
#include "ui/colorboard.h"
#include "ui/messageline.h"
#include "ui/sidebar.h"
#include "ui/spoolcard.h"
#include "ui/theme.h"
#include "ui/uihelpers.h"
#include "ui/widgets.h"
#include "ui/wiringview.h"

#include <QApplication>
#include <QButtonGroup>
#include <QComboBox>
#include <QHelpEvent>
#include <QHideEvent>
#include <QImage>
#include <QLabel>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPointer>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTextBlock>
#include <QToolTip>
#include <QVBoxLayout>

#include <cmath>

using namespace Qt::StringLiterals;

// WCAG 2: text needs 4.5, a mark 3
double contrast(const QColor &a, const QColor &b)
{
    const auto luminance = [](const QColor &color) {
        const auto part = [](double c) { return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4); };
        return 0.2126 * part(color.redF()) + 0.7152 * part(color.greenF()) + 0.0722 * part(color.blueF());
    };
    const double x = luminance(a), y = luminance(b);
    return (qMax(x, y) + 0.05) / (qMin(x, y) + 0.05);
}

class TestWidgets : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void appearance_data();
    void appearance();
    void appearanceChanges();
    void readableColors_data();
    void readableColors();
    void boardOrder();
    void boardPicks();
    void boardKeyboard();
    void boardFollowsList();
    void boardFitsWidth_data();
    void boardFitsWidth();
    void boardReveals();
    void boardNames();
    void sideBar();
    void outcomeOf();
    void outcomeMark_data();
    void outcomeMark();
    void outcomeMarkGoes();
    void messageOutcome();
    void messageTask();
    void messageDownload();
    void focusIsSeen_data();
    void focusIsSeen();
    void linksFollowTheLook();
    void cutComboTooltip();
    void checkOnClearColor();
    void boardTellsItsMark();
    void boardDetails();
    void messageCancel();
    void messageLinks();
    void messageHistory();
    void spoolCard();
    void switches();
    void folds();
    void wiring();
    void usedTags();

private:
    static QList<ColorBoard::Tile> tiles(const QStringList &names);
    static void click(ColorBoard *board, int from, int to);
    static bool shows(const QImage &image, const QColor &color);

    QTemporaryDir m_settings;
};

void TestWidgets::initTestCase()
{
    QVERIFY(m_settings.isValid());
    useDesktopFont();
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settings.path());
    QCoreApplication::setOrganizationName(u"OmniSpoolTest"_s);
    QCoreApplication::setApplicationName(u"tst_widgets"_s);
}

void TestWidgets::init()
{
    QSettings().clear();
    theme::install();
}

QList<ColorBoard::Tile> TestWidgets::tiles(const QStringList &names)
{
    QList<ColorBoard::Tile> out;
    for (const QString &name : names)
        out << ColorBoard::Tile{name, {QColor(Qt::gray)}, {}, int(out.size())};
    return out;
}

void TestWidgets::click(ColorBoard *board, int from, int to)
{
    QTest::mousePress(board, Qt::LeftButton, {}, board->tileRect(from).center());
    QTest::mouseRelease(board, Qt::LeftButton, {}, board->tileRect(to).center());
}

bool TestWidgets::shows(const QImage &image, const QColor &color)
{
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            if (image.pixelColor(x, y).rgb() == color.rgb())
                return true;
        }
    }
    return false;
}

void TestWidgets::appearance_data()
{
    QTest::addColumn<QVariant>("saved");
    QTest::addColumn<theme::Mode>("mode");
    QTest::newRow("nothing") << QVariant() << theme::Mode::System;
    QTest::newRow("system") << QVariant(u"system"_s) << theme::Mode::System;
    QTest::newRow("light") << QVariant(u"light"_s) << theme::Mode::Light;
    QTest::newRow("dark") << QVariant(u"dark"_s) << theme::Mode::Dark;
    QTest::newRow("unknown") << QVariant(u"pink"_s) << theme::Mode::System;
    QTest::newRow("a list") << QVariant(QStringList{u"dark"_s, u"light"_s}) << theme::Mode::System;
}

void TestWidgets::appearance()
{
    QFETCH(QVariant, saved);
    QFETCH(theme::Mode, mode);
    if (saved.isValid())
        QSettings().setValue(u"ui/appearance"_s, saved);
    QCOMPARE(theme::setting(), mode);
    theme::install();
    if (mode != theme::Mode::System)
        QCOMPARE(theme::isDark(), mode == theme::Mode::Dark);
    const QColor page = QApplication::palette().color(QPalette::Window);
    QCOMPARE(page, theme::colors().page);
    QCOMPARE(page.lightness() < 128, theme::isDark());
}

// Open windows change at once
void TestWidgets::appearanceChanges()
{
    ui::Card card;
    card.resize(60, 60);
    theme::setSetting(theme::Mode::Light);
    QVERIFY(!theme::isDark());
    const QColor light = theme::colors().card;
    QCOMPARE(card.grab().toImage().pixelColor(30, 30), light);
    theme::setSetting(theme::Mode::Dark);
    QVERIFY(theme::isDark());
    QVERIFY(theme::colors().card != light);
    QCOMPARE(card.grab().toImage().pixelColor(30, 30), theme::colors().card);
    QCOMPARE(theme::setting(), theme::Mode::Dark);
    theme::setSetting(theme::Mode::System);
    QCOMPARE(theme::setting(), theme::Mode::System);
}

void TestWidgets::readableColors_data()
{
    QTest::addColumn<theme::Mode>("mode");
    QTest::newRow("dark") << theme::Mode::Dark;
    QTest::newRow("light") << theme::Mode::Light;
}

void TestWidgets::readableColors()
{
    QFETCH(theme::Mode, mode);
    theme::setSetting(mode);
    const theme::Colors &c = theme::colors();
    for (const QColor &ground : {c.page, c.side, c.card, c.raised, c.selected}) {
        QVERIFY2(contrast(c.text, ground) >= 4.5, qPrintable(ground.name()));
        QVERIFY2(contrast(c.muted, ground) >= 4.5, qPrintable(ground.name()));
    }
    for (const QColor &ground : {c.page, c.card})
        QVERIFY2(contrast(c.accent, ground) >= 4.5, qPrintable(ground.name()));
    QVERIFY(contrast(Qt::white, c.primary) >= 4.5);
    for (const QColor &color : {QColor(Qt::black), QColor(Qt::white), QColor(Qt::yellow), QColor(Qt::blue), QColor(Qt::red)})
        QVERIFY2(contrast(theme::readableOn(color), color) >= 4.5 || color == QColor(Qt::red), qPrintable(color.name()));
}

// Grays, hues, unknown ones, noted ones
void TestWidgets::boardOrder()
{
    ColorBoard board;
    board.setTiles({{u"Blue"_s, {QColor(0, 0, 255)}, {}, 1},
                    {u"Retired"_s, {QColor(0, 0, 0)}, u"No longer sold"_s, 2},
                    {u"Unknown"_s, {}, {}, 3},
                    {u"Black"_s, {QColor(0, 0, 0)}, {}, 4},
                    {u"Red"_s, {QColor(255, 0, 0)}, {}, 5},
                    {u"Pinkish red"_s, {QColor(255, 0, 20)}, {}, 6},
                    {u"White"_s, {QColor(255, 255, 255)}, {}, 7}});
    QStringList names;
    QList<int> ids;
    for (const ColorBoard::Tile &tile : board.tiles()) {
        names << tile.name;
        ids << tile.id;
    }
    QCOMPARE(names, (QStringList{u"White"_s, u"Black"_s, u"Red"_s, u"Pinkish red"_s, u"Blue"_s, u"Unknown"_s, u"Retired"_s}));
    QCOMPARE(ids, (QList<int>{7, 4, 5, 6, 1, 3, 2}));
    QCOMPARE(board.current(), -1);
}

void TestWidgets::boardPicks()
{
    ColorBoard board;
    board.resize(700, 300);
    QSignalSpy picked(&board, &ColorBoard::picked);
    click(&board, 0, 0); // nothing there
    QCOMPARE(picked.count(), 0);
    board.setTiles(tiles({u"A"_s, u"B"_s, u"C"_s}));
    QCOMPARE(board.extra(), -1);
    board.setExtra(u"Own color"_s);
    QCOMPARE(board.extra(), 3);
    click(&board, 1, 1);
    QCOMPARE(board.current(), 1);
    QCOMPARE(picked.takeFirst().first().toInt(), 1);
    QCOMPARE(board.accessibleDescription(), u"B"_s);
    // Let go elsewhere, right button, beside a tile
    click(&board, 0, 2);
    QTest::mouseClick(&board, Qt::RightButton, {}, board.tileRect(0).center());
    QTest::mouseClick(&board, Qt::LeftButton, {}, QPoint(350, 295));
    QCOMPARE(picked.count(), 0);
    QCOMPARE(board.current(), 1);
    click(&board, 3, 3);
    QCOMPARE(picked.takeFirst().first().toInt(), 3);
    QCOMPARE(board.accessibleDescription(), u"Own color"_s);
    // By the program: no signal
    board.setCurrent(0);
    board.setCurrent(-1);
    QCOMPARE(picked.count(), 0);
    // New tiles: nothing is chosen
    board.setCurrent(2);
    board.setTiles(tiles({u"D"_s}));
    QCOMPARE(board.current(), -1);
    for (const int outside : {-1, 2, 99})
        QVERIFY(!board.tileRect(outside).isValid());
}

void TestWidgets::boardKeyboard()
{
    ColorBoard board;
    board.resize(700, 300);
    QTest::keyClick(&board, Qt::Key_Right); // empty
    QCOMPARE(board.current(), -1);
    board.setTiles(tiles({u"A"_s, u"B"_s, u"C"_s, u"D"_s, u"E"_s, u"F"_s}));
    board.setExtra(u"Own"_s);
    int across = 1;
    while (board.tileRect(across).top() == board.tileRect(0).top())
        ++across;
    QVERIFY(across > 1 && across < 6);
    const auto press = [&board](Qt::Key key) {
        QTest::keyClick(&board, key);
        return board.current();
    };
    // The arrows only move, Enter and Space pick
    QSignalSpy picked(&board, &ColorBoard::picked);
    const auto at = [&](Qt::Key key) {
        const int before = board.current();
        return press(key) == before ? board.accessibleDescription() : u"picked"_s;
    };
    QCOMPARE(at(Qt::Key_Right), u"B"_s);
    QCOMPARE(at(Qt::Key_Left), u"A"_s);
    QCOMPARE(at(Qt::Key_Left), u"A"_s);
    QCOMPARE(at(Qt::Key_Down), board.tiles().at(across).name);
    QCOMPARE(at(Qt::Key_Up), u"A"_s);
    QCOMPARE(at(Qt::Key_Up), u"A"_s);
    QCOMPARE(at(Qt::Key_End), u"Own"_s);
    QCOMPARE(at(Qt::Key_Right), u"Own"_s);
    QCOMPARE(at(Qt::Key_Down), u"Own"_s);
    QCOMPARE(at(Qt::Key_Home), u"A"_s);
    QCOMPARE(board.current(), -1);
    QCOMPARE(picked.count(), 0);
    QCOMPARE(press(Qt::Key_Return), 0);
    QCOMPARE(at(Qt::Key_Right), u"B"_s);
    QCOMPARE(press(Qt::Key_Space), 1);
    QCOMPARE(picked.count(), 2);
    QCOMPARE(press(Qt::Key_A), 1); // not taken
    // The mark starts at the chosen one again
    QCOMPARE(at(Qt::Key_End), u"Own"_s);
    board.setCurrent(2);
    QCOMPARE(at(Qt::Key_Right), u"D"_s);
    QCOMPARE(picked.count(), 2);

    // Clicked, then the arrows: the mark is seen
    QWidget window;
    board.setParent(&window);
    window.resize(720, 320);
    window.show();
    window.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&window));
    click(&board, 0, 0);
    QVERIFY(board.hasFocus() && !window.testAttribute(Qt::WA_KeyboardFocusChange));
    const auto look = [&board](int tile) { return board.grab(board.tileRect(tile)).toImage(); };
    const QImage plain = look(1), chosen = look(0);
    QCOMPARE(at(Qt::Key_Right), u"B"_s);
    QVERIFY(look(1) != plain);
    QCOMPARE(look(0), chosen);
    // The chosen one again: the mark returns
    click(&board, 0, 0);
    QCOMPARE(look(1), plain);
    QCOMPARE(board.accessibleDescription(), u"A"_s);
    QCOMPARE(press(Qt::Key_Return), 0);
    board.setParent(nullptr);
}

void TestWidgets::focusIsSeen_data()
{
    readableColors_data();
}

// Also on the primary color
void TestWidgets::focusIsSeen()
{
    QFETCH(theme::Mode, mode);
    theme::setSetting(mode);
    QWidget window;
    auto *root = new QVBoxLayout(&window);
    auto *plain = ui::button(u"Plain"_s, &window);
    auto *strong = new QPushButton(u"Strong"_s, &window);
    ui::makeBig(strong, true);
    auto *on = new ui::Switch(u"On"_s, &window), *off = new ui::Switch(u"Off"_s, &window);
    on->setChecked(true);
    auto *segments = new ui::Segments({u"One"_s, u"Two"_s}, &window);
    segments->setCurrent(0);
    auto *bar = new SideBar(&window);
    bar->addPage(0, ui::Icon::Tag, u"Page"_s);
    bar->addPage(1, ui::Icon::Tag, u"Other"_s);
    bar->addReader(2);
    bar->showReader(SideBar::Reader::Ready, u"Ready"_s, u"Here"_s);
    auto *board = new ColorBoard(&window);
    board->setTiles(tiles({u"A"_s, u"B"_s}));
    board->setCurrent(1);
    auto *none = new QPushButton(&window); // has the focus otherwise
    for (QWidget *w : std::initializer_list<QWidget *>{plain, strong, on, off, segments, bar, board, none})
        root->addWidget(w);
    window.show();
    window.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&window));
    const QList<QAbstractButton *> parts = segments->findChildren<QAbstractButton *>();
    const auto *group = bar->findChild<QButtonGroup *>();
    for (const int page : {0, 2}) {
        bar->setCurrent(page);
        for (QWidget *w : std::initializer_list<QWidget *>{plain, strong, on, off, parts.at(0), parts.at(1), group->button(0),
                                                           group->button(1), group->button(2), board}) {
            none->setFocus(Qt::ShortcutFocusReason);
            const QImage before = w->grab().toImage();
            w->setFocus(Qt::ShortcutFocusReason); // marks it like the Tab key
            QVERIFY(w->hasFocus() && window.testAttribute(Qt::WA_KeyboardFocusChange));
            const QImage after = w->grab().toImage();
            int seen = 0;
            for (int y = 0; y < after.height(); ++y) {
                for (int x = 0; x < after.width(); ++x)
                    seen += contrast(before.pixelColor(x, y), after.pixelColor(x, y)) >= 3 ? 1 : 0;
            }
            const auto *button = qobject_cast<QAbstractButton *>(w);
            QVERIFY2(seen >= 40, qPrintable(u"%1 on page %2: %3"_s.arg(button ? button->text() : u"board"_s).arg(page).arg(seen)));
        }
    }
}

void TestWidgets::linksFollowTheLook()
{
    ReaderConnection connection;
    QWidget area;
    area.resize(800, 400);
    theme::setSetting(theme::Mode::Light);
    MessageLine line(&connection, &area, &area);
    area.show();
    line.add(ui::LogLink{u"Reset it: Tools"_s, 10, 5, u"omnispool:reset"_s});
    line.add(ui::LogLink{u"Again: Tools, Tools"_s, 14, 5, u"omnispool:reset"_s});
    auto *log = area.findChild<QPlainTextEdit *>(u"log"_s);
    const auto colors = [log] {
        QList<QColor> out;
        for (QTextBlock block = log->document()->begin(); block.isValid(); block = block.next()) {
            for (auto it = block.begin(); !it.atEnd(); ++it) {
                if (it.fragment().charFormat().isAnchor())
                    out << it.fragment().charFormat().foreground().color();
            }
        }
        return out;
    };
    const QColor light = log->palette().link().color();
    QCOMPARE(colors(), QList<QColor>(2, light));
    theme::setSetting(theme::Mode::Dark);
    QCoreApplication::processEvents();
    const QColor dark = log->palette().link().color();
    QVERIFY(dark != light);
    QCOMPARE(colors(), QList<QColor>(2, dark));
    // Beside the message: with the keyboard, too
    QVERIFY(line.findChild<QLabel *>(u"lastLink"_s)->focusPolicy() & Qt::TabFocus);
}

// Its own hint, or the cut entry
void TestWidgets::cutComboTooltip()
{
    QWidget window;
    QComboBox *combo = ui::cutCombo(&window);
    combo->addItems({u"A"_s, QString(80, u'x')});
    combo->resize(120, 30);
    combo->setToolTip(u"What it is for"_s);
    const auto hover = [combo] {
        QHelpEvent event(QEvent::ToolTip, {5, 5}, combo->mapToGlobal(QPoint(5, 5)));
        QCoreApplication::sendEvent(combo, &event);
        QToolTip::hideText();
        return combo->toolTip();
    };
    QCOMPARE(hover(), u"What it is for"_s);
    combo->setCurrentIndex(1);
    QCOMPARE(hover(), QString(80, u'x'));
    QCOMPARE(hover(), QString(80, u'x'));
    combo->setCurrentIndex(0);
    QCOMPARE(hover(), u"What it is for"_s);
}

// Black without opacity is no dark ground
void TestWidgets::checkOnClearColor()
{
    theme::setSetting(theme::Mode::Light);
    const auto marks = [](const QColor &color) {
        QImage image(60, 60, QImage::Format_ARGB32_Premultiplied);
        image.fill(theme::colors().selected);
        QPainter painter(&image);
        ui::paintColors(&painter, QRectF(5, 5, 50, 50), {color}, true);
        painter.end();
        int black = 0, white = 0;
        for (int y = 15; y < 45; ++y) {
            for (int x = 15; x < 45; ++x) {
                black += image.pixelColor(x, y) == QColor(Qt::black) ? 1 : 0;
                white += image.pixelColor(x, y) == QColor(Qt::white) ? 1 : 0;
            }
        }
        return black > 10 ? u"black"_s : white > 10 ? u"white"_s : u"none"_s;
    };
    QCOMPARE(marks(QColor(0, 0, 0, 0)), u"black"_s);
    QCOMPARE(marks(QColor(0, 0, 40)), u"white"_s);
    QCOMPARE(marks(QColor(255, 255, 0)), u"black"_s);
}

void TestWidgets::boardTellsItsMark()
{
    ColorBoard board;
    board.setExtra(u"Own"_s);
    board.setTiles(tiles({u"A"_s, u"B"_s}));
    QCOMPARE(board.accessibleDescription(), u"A"_s); // Enter picks it
    board.setCurrent(1);
    QCOMPARE(board.accessibleDescription(), u"B"_s);
    board.setTiles(tiles({u"C"_s}));
    board.setCurrent(-1);
    QCOMPARE(board.accessibleDescription(), u"C"_s);
    board.setTiles({});
    QCOMPARE(board.accessibleDescription(), u"Own"_s);
}

// What tells two products apart is always shown
void TestWidgets::boardDetails()
{
    ColorBoard board;
    board.resize(320, 300);
    const auto draw = [&board](const QString &detail) {
        ColorBoard::Tile tile{u"Flammrot Transparent and a very long name"_s, {Qt::red}, {}, 0, detail};
        board.setTiles({tile});
        return board.grab(board.tileRect(0)).toImage();
    };
    QCOMPARE(draw(u"1000 g"_s), draw(u"1000 g"_s));
    QVERIFY(draw(u"1000 g"_s) != draw(u"2000 g"_s));
    // Too long: its end stays
    QVERIFY(draw(u"BF-PETG-TRANSPARENT-1000G"_s) != draw(u"BF-PETG-TRANSPARENT-1000G-REFILL"_s));
    // Several parts: each is seen
    QVERIFY(draw(u"1000 g, PWB-3D-F0228"_s) != draw(u"3000 g, PWB-3D-F0228"_s));
    QVERIFY(draw(u"1000 g, PWB-3D-F0228"_s) != draw(u"1000 g, PWB-3D-F0576"_s));
    QVERIFY(draw(u"1000 g, 1.75 mm, PWB-3D-F0228"_s) != draw(u"1000 g, 2.85 mm, PWB-3D-F0228"_s));
    // Shorter only where the detail is too long
    const auto drawShort = [&board](const QString &detail, const QString &shortDetail) {
        board.setTiles({{u"Red"_s, {Qt::red}, {}, 0, detail, shortDetail}});
        return board.grab(board.tileRect(0)).toImage();
    };
    QCOMPARE(drawShort(u"1000 g, A-1"_s, u"1000 g, B"_s), drawShort(u"1000 g, A-1"_s, {}));
    const QString lengthy = u"1000 g, "_s + QString(60, u'x');
    QCOMPARE(drawShort(lengthy, u"1000 g, B"_s), drawShort(u"1000 g, B"_s, {}));
    drawShort(lengthy, u"1000 g, B"_s);
    board.setCurrent(0);
    QVERIFY(board.accessibleDescription().endsWith(u'x')); // the whole one is told
    draw(u"T-1000G-REFILL"_s);
    board.setCurrent(0);
    QVERIFY(board.accessibleDescription().endsWith(u"-REFILL"_s));
    // Three lines fit, also with big letters
    QFont font = board.font();
    font.setPointSizeF(font.pointSizeF() * 1.5);
    board.setFont(font);
    QVERIFY(board.tileRect(0).height() >= 3 * board.fontMetrics().height() + 8);
}

void TestWidgets::boardFollowsList()
{
    QComboBox combo;
    combo.setEditable(true);
    ColorBoard board;
    board.resize(700, 300);
    board.follow(&combo);
    combo.addItem(u"Black"_s);
    combo.setItemData(0, QColor(Qt::black), Qt::DecorationRole);
    combo.insertSeparator(1);
    combo.addItem(u"Night"_s);
    QCOMPARE(board.indexOf(u"night"_s), 1); // already read
    QCOMPARE(board.tiles().size(), 2);
    QCOMPARE(board.tiles().first().colors, QList<QColor>{QColor(Qt::black)});
    QVERIFY(board.tiles().last().colors.isEmpty());
    for (const QString &none : {QString(), u"Nigh"_s, u"Nights"_s})
        QCOMPARE(board.indexOf(none), -1);
    // A pick is one in the list
    QSignalSpy activated(&combo, &QComboBox::activated);
    combo.setEditText(u"Free"_s);
    click(&board, 1, 1);
    QCOMPARE(combo.currentText(), u"Night"_s);
    QCOMPARE(activated.takeFirst().first().toInt(), 2);
    // Filled anew without signals
    {
        const QSignalBlocker blocker(&combo);
        combo.clear();
        combo.addItems({u"X"_s, u"Y"_s, u"Z"_s});
    }
    QTRY_COMPARE(board.tiles().size(), 3);
    QCOMPARE(board.current(), -1);
}

void TestWidgets::boardFitsWidth_data()
{
    QTest::addColumn<int>("width");
    for (const int width : {1, 120, 303, 304, 699, 1500})
        QTest::addRow("%d", width) << width;
}

// Whole tiles, none on another, none outside
void TestWidgets::boardFitsWidth()
{
    QFETCH(int, width);
    ColorBoard board;
    QCOMPARE(board.heightForWidth(width), 0);
    board.setTiles(tiles({u"A"_s, u"B"_s, u"C"_s, u"D"_s, u"E"_s, u"F"_s, u"G"_s}));
    board.setExtra(u"Own"_s);
    board.resize(width, board.heightForWidth(width));
    int right = 0;
    for (int i = 0; i < 8; ++i) {
        const QRect rect = board.tileRect(i);
        QVERIFY2(board.rect().contains(rect), qPrintable(QString::number(i)));
        for (int j = 0; j < i; ++j)
            QVERIFY(!rect.intersects(board.tileRect(j)));
        right = qMax(right, rect.right());
    }
    // A full row leaves no rest
    if (board.tileRect(7).top() > 0)
        QCOMPARE(right, width - 1);
}

void TestWidgets::boardReveals()
{
    QScrollArea area;
    auto *content = new QWidget;
    auto *layout = new QVBoxLayout(content);
    auto *board = new ColorBoard(content);
    layout->addWidget(board);
    QStringList names;
    for (int i = 0; i < 60; ++i)
        names << u"Color %1"_s.arg(i);
    board->setTiles(tiles(names));
    area.setWidget(content);
    area.setWidgetResizable(true);
    area.resize(500, 200);
    area.show();
    QVERIFY(QTest::qWaitForWindowExposed(&area));
    QCOMPARE(area.verticalScrollBar()->value(), 0);
    board->reveal(59);
    QTRY_VERIFY(area.verticalScrollBar()->value() > 0);
    const QRect seen = board->visibleRegion().boundingRect(), tile = board->tileRect(59);
    QVERIFY2(seen.contains(tile), qPrintable(u"%1-%2 in %3-%4, board %5, content %6"_s.arg(tile.top()).arg(tile.bottom()).arg(seen.top())
                                                 .arg(seen.bottom()).arg(board->height()).arg(content->height())));
    const int value = area.verticalScrollBar()->value();
    board->reveal(-1);
    QTest::qWait(20);
    QCOMPARE(area.verticalScrollBar()->value(), value);
}

// "PLA Black" of the material PLA is "Black"
void TestWidgets::boardNames()
{
    ColorBoard board;
    QCOMPARE(board.shownName(u"PLA Black"_s), u"PLA Black"_s);
    board.setPrefix(u"PLA"_s);
    QCOMPARE(board.shownName(u"PLA Black"_s), u"Black"_s);
    QCOMPARE(board.shownName(u"pla black"_s), u"black"_s);
    for (const QString &whole : {u"PLA"_s, u"PLA "_s, u"PLA+ Black"_s, u"Black PLA"_s, QString()})
        QCOMPARE(board.shownName(whole), whole);
    board.setPrefix({});
    QCOMPARE(board.shownName(u"PLA Black"_s), u"PLA Black"_s);
}

void TestWidgets::sideBar()
{
    SideBar bar;
    bar.addPage(3, ui::Icon::Tag, u"First"_s);
    bar.addPage(1, ui::Icon::Spool, u"Second"_s);
    bar.addLine();
    bar.addPage(2, ui::Icon::Settings, u"Third"_s);
    bar.addReader(9);
    QCOMPARE(bar.pages(), (QList<int>{3, 1, 2, 9}));
    QSignalSpy chosen(&bar, &SideBar::chosen);
    bar.setCurrent(1); // by the program: silent
    QCOMPARE(bar.current(), 1);
    QCOMPARE(chosen.count(), 0);
    auto *group = bar.findChild<QButtonGroup *>();
    group->button(2)->click();
    QCOMPARE(chosen.takeFirst().first().toInt(), 2);
    QCOMPARE(bar.current(), 2);
    bar.setPageVisible(1, false);
    QVERIFY(!bar.isPageVisible(1) && bar.isPageVisible(3));
    QCOMPARE(bar.pages(), (QList<int>{3, 2, 9}));
    bar.setPageVisible(1, true);
    QCOMPARE(bar.pages(), (QList<int>{3, 1, 2, 9}));
    // Long texts of a reader never widen it
    const int width = bar.sizeHint().width();
    bar.showReader(SideBar::Reader::Ready, QString(80, u'x'), QString(80, u'y'));
    QCOMPARE(bar.sizeHint().width(), width);
    QCOMPARE(group->button(9)->text(), QString(80, u'x'));
}

void TestWidgets::outcomeOf()
{
    using ui::Outcome;
    QCOMPARE(ui::outcomeOf(true, {}), Outcome::Done);
    QCOMPARE(ui::outcomeOf(false, {}), Outcome::Failed);
    QCOMPARE(ui::outcomeOf(false, u"no_answer"_s), Outcome::Failed);
    QCOMPARE(ui::outcomeOf(false, u"Declined"_s), Outcome::Failed);
    QCOMPARE(ui::outcomeOf(false, u"declined"_s), Outcome::None);
}

void TestWidgets::outcomeMark_data()
{
    readableColors_data();
}

// On a filament of the same color, too
void TestWidgets::outcomeMark()
{
    using ui::Outcome;
    QFETCH(theme::Mode, mode);
    theme::setSetting(mode);
    const theme::Colors &c = theme::colors();
    SpoolCard card;
    auto *picture = card.findChild<ui::OutcomeMark *>();
    QVERIFY(picture);
    // Upwards from the middle, in hundredths
    const auto above = [picture](int part) {
        const QImage image = picture->grab().toImage();
        const double side = qMin(112, qMin(image.width(), image.height()));
        return image.pixelColor(image.width() / 2, int(image.height() / 2.0 - side * part / 100));
    };
    const auto symbol = [picture](const QColor &color) {
        const QImage image = picture->grab().toImage();
        const int part = qMin(112, qMin(image.width(), image.height())) * 18 / 100;
        QList<QPoint> points;
        for (int y = -part; y < part; ++y) {
            for (int x = -part; x < part; ++x) {
                if (image.pixelColor(image.width() / 2 + x, image.height() / 2 + y).rgb() == color.rgb())
                    points << QPoint(x, y);
            }
        }
        return points;
    };
    QList<QList<QPoint>> symbols;
    for (const auto &[outcome, color, name] : {std::tuple{Outcome::Done, c.ok, u"Done"_s},
                                               std::tuple{Outcome::Failed, c.danger, u"Not done"_s}}) {
        card.showSpool(u"Acme"_s, u"PLA"_s, u"Same"_s, {color});
        card.grab(); // fonts are set now
        const QSize wanted = card.sizeHint(), least = card.minimumSizeHint();
        for (const QSize size : {least, wanted}) {
            card.resize(size);
            card.beginAction();
            const QImage plain = picture->grab().toImage();
            QCOMPARE(picture->accessibleName(), QString());
            card.setOutcome(outcome);
            QCOMPARE(picture->outcome(), outcome);
            QCOMPARE(picture->accessibleName(), name);
            QCOMPARE(card.sizeHint(), wanted);
            QCOMPARE(card.minimumSizeHint(), least);
            QCOMPARE(above(22), color);
            QCOMPARE(picture->grab().toImage().size(), plain.size());
            QVERIFY(picture->grab().toImage() != plain);
        }
        QCOMPARE(above(30), c.card); // the ring
        const QColor around = above(36);
        card.beginAction();
        QCOMPARE(above(36), around); // the filament
        card.setOutcome(outcome);
        const QColor front = theme::readableOn(color);
        QVERIFY(contrast(front, color) >= 3 && contrast(color, c.card) >= 3);
        symbols << symbol(front);
        QVERIFY(!symbols.last().isEmpty());
    }
    QVERIFY(symbols.first() != symbols.last()); // not only another color
}

void TestWidgets::outcomeMarkGoes()
{
    using ui::Outcome;
    SpoolCard card;
    auto *picture = card.findChild<ui::OutcomeMark *>();
    const QString brand(200, u'W');
    const QList<QColor> colors{QColor(Qt::red), QColor(Qt::blue)};
    const auto mark = [&] {
        card.showSpool(brand, u"PLA"_s, u"Two"_s, colors);
        card.beginAction();
        card.setOutcome(Outcome::Done);
    };
    mark();
    card.showSpool(brand, u"PLA"_s, u"Two"_s, colors);
    card.showFacts({{u"Tag"_s, u"linked"_s}});
    QCOMPARE(picture->outcome(), Outcome::Done);
    // Another spool
    card.showSpool(u"Acme"_s, u"PLA"_s, u"Two"_s, colors);
    QCOMPARE(picture->outcome(), Outcome::None);
    mark();
    card.showSpool(brand, u"PETG"_s, u"Two"_s, colors);
    QCOMPARE(picture->outcome(), Outcome::None);
    mark();
    card.showSpool(brand, u"PLA"_s, {}, colors);
    QCOMPARE(picture->outcome(), Outcome::None);
    mark();
    card.showSpool(brand, u"PLA"_s, u"Two"_s, {QColor(Qt::red)});
    QCOMPARE(picture->outcome(), Outcome::None);
    // Chosen while the tag is written
    mark();
    card.beginAction();
    QCOMPARE(picture->outcome(), Outcome::None);
    card.showSpool(u"Acme"_s, u"PLA"_s, u"Two"_s, colors);
    card.setOutcome(Outcome::Done);
    QCOMPARE(picture->outcome(), Outcome::None);
    card.beginAction();
    card.setOutcome(Outcome::Failed);
    QCOMPARE(picture->outcome(), Outcome::Failed);
    // Another page, but not a minimized window
    mark();
    card.show();
    QCOMPARE(picture->outcome(), Outcome::Done);
    QHideEvent minimized;
    QSpontaneKeyEvent::setSpontaneous(&minimized);
    static_cast<QObject *>(picture)->event(&minimized);
    QCOMPARE(picture->outcome(), Outcome::Done);
    card.hide();
    QCOMPARE(picture->outcome(), Outcome::None);
}

void TestWidgets::messageOutcome()
{
    ReaderConnection connection;
    QWidget area;
    area.resize(800, 400);
    MessageLine line(&connection, &area, &area);
    line.resize(800, line.minimumHeight());
    line.show();
    const theme::Colors &c = theme::colors();
    auto *mark = line.findChildren<QWidget *>(Qt::FindDirectChildrenOnly).first();
    const auto dot = [mark] {
        QCoreApplication::processEvents(); // the moment is over
        return mark->grab().toImage().pixelColor(9, 5); // beside check mark and cross
    };
    auto *text = line.findChild<ui::ElidedLabel *>(u"lastMessage"_s);
    const QSize size = line.sizeHint();
    QCOMPARE(dot(), c.muted);
    QCOMPARE(mark->accessibleName(), QString());
    line.add(u"Read."_s);
    line.setOutcome(true);
    QCOMPARE(dot(), c.ok);
    QVERIFY(shows(mark->grab().toImage(), theme::readableOn(c.ok)));
    QCOMPARE(mark->accessibleName(), u"Done"_s);
    QCOMPARE(line.sizeHint().height(), size.height());
    QCOMPARE(text->fullText(), u"Read."_s);
    // The other way round
    line.setOutcome(false);
    line.add(u"No tag."_s);
    QCOMPARE(dot(), c.danger);
    QCOMPARE(mark->accessibleName(), u"Not done"_s);
    // Later ones have none
    line.add(u"Connected."_s);
    QCOMPARE(dot(), c.muted);
    line.setOutcome(true);
    QCOMPARE(dot(), c.muted);
    // A timeout ends its action just afterwards
    const auto failSoon = [&line] {
        QMetaObject::invokeMethod(&line, [&line] { line.setOutcome(false); }, Qt::QueuedConnection);
    };
    line.add(u"Timeout."_s);
    failSoon();
    QCOMPARE(dot(), c.danger);
    // "Reader ready." after its restart stays good
    line.addGood(u"Reader ready."_s);
    failSoon();
    QCOMPARE(dot(), c.ok);
    // While something runs: a plain dot
    line.setTask(u"Loading ..."_s, 1, 2);
    QCOMPARE(dot(), c.accent);
    QCOMPARE(mark->accessibleName(), QString());
    line.setTask({});
    QCOMPARE(dot(), c.ok);
    QCOMPARE(line.sizeHint().height(), size.height());
    // From outside: neither markup nor lines
    line.add(u"<b>a</b>\nb"_s);
    QCOMPARE(text->fullText(), u"<b>a</b> b"_s);
    QCOMPARE(text->textFormat(), Qt::PlainText);
}

void TestWidgets::messageTask()
{
    ReaderConnection connection;
    QWidget area;
    area.resize(800, 400);
    MessageLine line(&connection, &area, &area);
    auto *text = line.findChild<ui::ElidedLabel *>(u"lastMessage"_s);
    auto *bar = line.findChild<QProgressBar *>(u"taskBar"_s);
    const int height = line.sizeHint().height();
    line.add(u"Before"_s);
    QVERIFY(bar->isHidden());
    line.setTask(u"Loading ..."_s, 3, 10);
    QVERIFY(!bar->isHidden());
    QCOMPARE(bar->value(), 3);
    QCOMPARE(bar->maximum(), 10);
    QCOMPARE(text->fullText(), u"Loading ..."_s);
    QCOMPARE(line.sizeHint().height(), height);
    // A step only goes into the history
    line.addStep(u"One loaded"_s);
    QCOMPARE(text->fullText(), u"Loading ..."_s);
    QVERIFY(area.findChild<QPlainTextEdit *>(u"log"_s)->toPlainText().endsWith(u"One loaded"_s));
    // A message stands beside the bar
    line.add(u"Beside it"_s);
    QCOMPARE(text->fullText(), u"Beside it"_s);
    QVERIFY(!bar->isHidden());
    line.setTask(u"Loading ..."_s); // length unknown
    QCOMPARE(bar->maximum(), 0);
    line.setTask({});
    QVERIFY(bar->isHidden());
    QCOMPARE(text->fullText(), u"Beside it"_s);
    // The next task shows its own text again
    line.setTask(u"Loading ..."_s, 1, 2);
    QCOMPARE(text->fullText(), u"Loading ..."_s);
    line.setTask({});
    line.setOutcome(true);
    line.add(u"Loaded"_s);
    QCOMPARE(text->fullText(), u"Loaded"_s);
}

// A download never hides what the reader does
void TestWidgets::messageDownload()
{
    ReaderConnection connection;
    QWidget area, web, flash;
    area.resize(800, 400);
    MessageLine line(&connection, &area, &area);
    auto *text = line.findChild<ui::ElidedLabel *>(u"lastMessage"_s);
    auto *bar = line.findChild<QProgressBar *>(u"taskBar"_s);
    auto *process = line.findChild<QWidget *>(u"processStatus"_s);
    auto *cancel = line.findChild<QPushButton *>(u"cancelButton"_s);
    auto *log = area.findChild<QPlainTextEdit *>(u"log"_s);
    QStringList stopped;
    line.setTask(u"Loading ..."_s, 1, 10, true);
    line.offerCancel(&web, [&] { stopped << u"web"_s; }, true);
    QVERIFY(!bar->isHidden() && !cancel->isHidden());

    // Reading a tag: no button beside it
    int task = connection.processes()->begin(u"Read tag"_s);
    line.add(u"Place the tag on the reader ..."_s);
    line.setTask(u"Loading ..."_s, 2, 10, true);
    QVERIFY(bar->isHidden() && cancel->isHidden() && !process->parentWidget()->isHidden());
    QCOMPARE(text->fullText(), u"Place the tag on the reader ..."_s);
    line.setOutcome(false);
    line.add(u"Writing failed"_s);
    connection.processes()->end(task);
    QTRY_VERIFY(!bar->isHidden());
    QVERIFY(!cancel->isHidden());
    QCOMPARE(text->fullText(), u"Writing failed"_s);

    // Flashing: the button stops the flashing
    task = connection.processes()->begin(u"Flash firmware"_s);
    line.offerCancel(&flash, [&] { stopped << u"flash"_s; });
    QVERIFY(!cancel->isHidden());
    cancel->click();
    QCOMPARE(stopped, QStringList{u"flash"_s});
    line.offerCancel(&flash, {});
    QVERIFY(cancel->isHidden());
    connection.processes()->end(task);
    QTRY_VERIFY(!cancel->isHidden());
    cancel->click();
    QCOMPARE(stopped, (QStringList{u"flash"_s, u"web"_s}));

    // A good end hides nothing, failures do
    line.setTask({});
    line.setOutcome(true);
    line.add(u"Loaded"_s);
    QCOMPARE(text->fullText(), u"Writing failed"_s);
    QVERIFY(log->toPlainText().endsWith(u"Loaded"_s));
    QCoreApplication::processEvents();
    line.add(u"Later"_s);
    QCOMPARE(text->fullText(), u"Later"_s);
    line.setTask(u"Loading ..."_s, 1, 10, true);
    line.add(u"Tag read"_s);
    line.setTask({});
    line.setOutcome(false);
    line.add(u"No connection"_s);
    QCOMPARE(text->fullText(), u"No connection"_s);
}

void TestWidgets::messageCancel()
{
    ReaderConnection connection;
    QWidget area;
    MessageLine line(&connection, &area, &area);
    auto *cancel = line.findChild<QPushButton *>(u"cancelButton"_s);
    QObject first, second;
    QStringList stopped;
    QVERIFY(cancel->isHidden());
    line.offerCancel(&first, [&] { stopped << u"first"_s; });
    line.offerCancel(&first, [&] { stopped << u"again"_s; }); // known already
    line.offerCancel(&second, [&] { stopped << u"second"_s; });
    QVERIFY(!cancel->isHidden() && cancel->isEnabled());
    cancel->click(); // the newest
    QVERIFY(!cancel->isEnabled());
    cancel->click();
    QCOMPARE(stopped, QStringList{u"second"_s});
    line.offerCancel(&second, {});
    QVERIFY(!cancel->isHidden() && cancel->isEnabled());
    cancel->click();
    QCOMPARE(stopped, (QStringList{u"second"_s, u"first"_s}));
    line.offerCancel(&second, {}); // over already
    line.offerCancel(&first, {});
    QVERIFY(cancel->isHidden());
    // It ends while it is stopped
    line.offerCancel(&first, [&] { line.offerCancel(&first, {}); });
    cancel->click();
    QVERIFY(cancel->isHidden() && cancel->isEnabled());
}

void TestWidgets::messageLinks()
{
    ReaderConnection connection;
    QWidget area;
    MessageLine line(&connection, &area, &area);
    auto *link = line.findChild<QLabel *>(u"lastLink"_s);
    QSignalSpy activated(&line, &MessageLine::linkActivated);
    line.add(u"Not written."_s);
    line.add(ui::LogLink{u"Help: <here> & now"_s, 6, 6, u"omnispool:reset?uid=\"1\""_s});
    QVERIFY(!link->isHidden());
    QCOMPARE(link->text(), u"Help: <a href=\"omnispool:reset?uid=&quot;1&quot;\">&lt;here&gt;</a> &amp; now"_s);
    emit link->linkActivated(u"omnispool:x"_s);
    QCOMPARE(activated.count(), 1);
    // Only beside its own message
    line.setTask(u"Loading ..."_s, 1, 2, true);
    QVERIFY(link->isHidden());
    const int reading = connection.processes()->begin(u"Read tag"_s);
    QVERIFY(!link->isHidden());
    connection.processes()->end(reading);
    QTRY_VERIFY(link->isHidden());
    line.setTask({});
    QVERIFY(!link->isHidden());
    // Gone with the next message
    line.add(u"Written."_s);
    QVERIFY(link->isHidden());
    // Without a link: only in the history
    line.add(ui::LogLink{u"Just text"_s, -1, 0, {}});
    QVERIFY(link->isHidden());
    const QString log = area.findChild<QPlainTextEdit *>(u"log"_s)->toPlainText();
    QCOMPARE(log.count(u'\n'), 3);
    QVERIFY2(log.contains(u"  Help: <here> & now\n"_s) && log.endsWith(u"  Just text"_s), qPrintable(log));
}

// Above the line, never over it
void TestWidgets::messageHistory()
{
    ReaderConnection connection;
    QWidget area;
    auto *layout = new QVBoxLayout(&area);
    auto *line = new MessageLine(&connection, &area);
    layout->addStretch(1);
    layout->addWidget(line);
    area.resize(800, 500);
    area.show();
    QVERIFY(QTest::qWaitForWindowActive(&area));
    auto *history = area.findChild<QWidget *>(u"history"_s);
    auto *open = line->findChild<QPushButton *>(u"historyButton"_s);
    QVERIFY(!history->isVisible());
    open->click();
    QVERIFY(history->isVisible() && open->isChecked());
    for (const QSize size : {QSize(800, 500), QSize(1400, 900), QSize(500, 300)}) {
        area.resize(size);
        QTest::qWait(20);
        const QRect at = history->geometry();
        QVERIFY(area.rect().contains(at));
        QVERIFY(at.bottom() < line->y());
        QCOMPARE(at.width(), line->width());
    }
    QTest::keyClick(area.findChild<QPlainTextEdit *>(u"log"_s), Qt::Key_Escape);
    QVERIFY(!history->isVisible() && !open->isChecked());
}

void TestWidgets::spoolCard()
{
    SpoolCard card;
    card.showSpool(u"Acme"_s, u"<b>PLA</b>"_s, {}, {QColor(1, 200, 3), QColor(200, 1, 3)});
    card.showFacts({{u"Nozzle"_s, u"200 °C"_s}, {u"Weight"_s, {}}, {u"Diameter"_s, u"1.75 mm"_s}});
    QCOMPARE(card.text(), u"Acme\n<b>PLA</b>\nNozzle: 200 °C\nDiameter: 1.75 mm"_s);
    card.resize(card.sizeHint());
    const QImage image = card.grab().toImage();
    QVERIFY(shows(image, QColor(1, 200, 3)) && shows(image, QColor(200, 1, 3)));
    // Long names: no wider
    const int width = card.sizeHint().width();
    card.showSpool(QString(200, u'W'), QString(200, u'W'), QString(200, u'W'), {});
    card.showFacts({{u"Note"_s, QString(200, u'W')}});
    QCOMPARE(card.sizeHint().width(), width);
    QVERIFY(card.minimumSizeHint().width() <= width);
    QCOMPARE(card.text().count(QString(200, u'W')), 4);
    QVERIFY(!shows(card.grab().toImage(), QColor(1, 200, 3)));
    card.showSpool({}, {}, {}, {});
    card.showFacts({});
    QCOMPARE(card.text(), QString());
    // The button stays beside its value
    const QPointer<QPushButton> change = new QPushButton(&card);
    card.setFactButton(u"Place"_s, change);
    card.show();
    for (const QString &place : {u"Shelf 1"_s, QString(64, u'W')}) {
        card.showFacts({{u"Tag"_s, u"none"_s}, {u"Place"_s, place}, {u"Weight"_s, u"1 g"_s}});
        QVERIFY(change && change->isVisible());
        QCOMPARE(card.text(), u"Tag: none\nPlace: %1\nWeight: 1 g"_s.arg(place));
        for (int i = 0; i < 5; ++i) // wrapped texts take several rounds
            QCoreApplication::processEvents();
        const auto valueOf = [&card](const QString &text) {
            for (const QLabel *label : card.findChildren<QLabel *>()) {
                if (label->text().remove(u'\u200B') == text)
                    return label->geometry();
            }
            return QRect();
        };
        QVERIFY(valueOf(place).isValid());
        QVERIFY(change->x() > valueOf(place).right());
        QVERIFY(valueOf(place).top() <= change->y() && change->geometry().bottom() <= valueOf(place).bottom());
        QCOMPARE(valueOf(u"none"_s).right(), change->geometry().right());
    }
    card.showFacts({{u"Tag"_s, u"none"_s}});
    QVERIFY(change && !change->isVisible());
    card.showFacts({});
    QVERIFY(change && !change->isVisible());
}

void TestWidgets::switches()
{
    ui::Switch use(u"OpenSpool"_s);
    use.resize(300, use.sizeHint().height());
    QSignalSpy toggled(&use, &QCheckBox::toggled);
    QVERIFY(!use.isChecked());
    // Anywhere on its row, also by keyboard
    QTest::mouseClick(&use, Qt::LeftButton, {}, QPoint(150, use.height() / 2));
    QVERIFY(use.isChecked());
    QTest::mouseClick(&use, Qt::LeftButton, {}, QPoint(295, use.height() / 2));
    QVERIFY(!use.isChecked());
    QTest::keyClick(&use, Qt::Key_Space);
    QVERIFY(use.isChecked());
    QCOMPARE(toggled.count(), 3);

    ui::Segments choice({u"System"_s, u"Light"_s, u"Dark"_s});
    QSignalSpy chosen(&choice, &ui::Segments::chosen);
    choice.setCurrent(2); // silent
    QCOMPARE(choice.current(), 2);
    QCOMPARE(chosen.count(), 0);
    choice.findChild<QButtonGroup *>()->button(1)->click();
    QCOMPARE(chosen.takeFirst().first().toInt(), 1);
    QCOMPARE(choice.current(), 1);
}

void TestWidgets::folds()
{
    QWidget parent;
    ui::Fold fold(u"Amount"_s, u"fold"_s, &parent);
    auto *head = fold.findChild<QAbstractButton *>(u"fold"_s);
    QVERIFY(!fold.isOpen() && fold.body()->isHidden());
    fold.setSummary(u"1000 g"_s);
    QCOMPARE(fold.summary(), u"1000 g"_s);
    // Screen readers hear both
    QVERIFY(head->accessibleName().contains(u"Amount"_s) || head->text().contains(u"Amount"_s));
    head->click();
    QVERIFY(fold.isOpen() && !fold.body()->isHidden());
    fold.setOpen(false);
    QVERIFY(!fold.isOpen() && fold.body()->isHidden());
}

void TestWidgets::wiring()
{
    WiringView view;
    const int empty = view.sizeHint().height();
    QList<WiringView::Wire> wires;
    int last = empty;
    for (int i = 0; i < 8; ++i) {
        wires << WiringView::Wire{u"D%1 (GPIO%1)"_s.arg(i), u"PIN%1"_s.arg(i)};
        view.show(u"Board"_s, u"Reader"_s, wires);
        QVERIFY(view.sizeHint().height() > last); // each its own row
        last = view.sizeHint().height();
    }
    QCOMPARE(view.wires().size(), 8);
    // The names shown are read aloud
    QVERIFY(view.accessibleName().contains(u"D3 (GPIO3) – PIN3"_s));
    for (const theme::Mode mode : {theme::Mode::Dark, theme::Mode::Light}) {
        theme::setSetting(mode);
        view.resize(view.sizeHint());
        QVERIFY(shows(view.grab().toImage(), theme::colors().text));
    }
    view.show({}, {}, {});
    QVERIFY(view.wires().isEmpty());
    view.grab();
}

void TestWidgets::usedTags()
{
    using osc::database::Kind;
    const QList<Kind> all(std::begin(osc::database::Kinds), std::end(osc::database::Kinds));
    QCOMPARE(usedtags::kinds(), all);
    QVERIFY(usedtags::isUsed(usedtags::Spoolman));
    usedtags::setUsed(u"tigertag"_s, false);
    usedtags::setUsed(u"tigertag"_s, false); // twice: off once
    usedtags::setUsed(usedtags::Spoolman, false);
    QVERIFY(!usedtags::isUsed(u"tigertag"_s) && !usedtags::isUsed(usedtags::Spoolman));
    QCOMPARE(usedtags::kinds(), (QList<Kind>{Kind::OpenSpool, Kind::OpenPrintTag, Kind::Bambu}));
    usedtags::setUsed(u"tigertag"_s, true);
    QCOMPARE(usedtags::kinds(), all);
    QVERIFY(!usedtags::isUsed(usedtags::Spoolman));
    // Unknown types stay off
    QSettings().setValue(u"tags/unused"_s, QStringList{u"newtag"_s});
    usedtags::setUsed(u"bambu"_s, false);
    QVERIFY(!usedtags::isUsed(u"newtag"_s));
    QCOMPARE(QSettings().value(u"tags/unused"_s).toStringList(), (QStringList{u"newtag"_s, u"bambu"_s}));
}

QTEST_MAIN(TestWidgets)
#include "tst_widgets.moc"

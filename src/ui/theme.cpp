#include "theme.h"

#include "appstyle.h"
#include "widgets.h"

#include <QApplication>
#include <QGroupBox>
#include <QPalette>
#include <QSettings>
#include <QStyleHints>
#include <QToolTip>

using namespace Qt::StringLiterals;

namespace theme {

namespace {

const auto SettingKey = "ui/appearance"_L1;

// The colors of the display
const Colors Dark{0x101418, 0x0b0e12, 0x1c232b, 0x2a3440, 0x3a4756, 0xf2f5f7, 0xa9b4bf,
                  0x1565c0, 0x64b5f6, 0x17395f, 0x3a4756, 0x66bb6a, 0xf9a825, 0xef5350};
const Colors Light{0xeef2f6, 0xe1e7ed, 0xffffff, 0xe6ecf2, 0xcfd8e1, 0x14191f, 0x52606d,
                   0x1565c0, 0x1565c0, 0xd8e8fa, 0xc4ced8, 0x2e7d32, 0xb26a00, 0xc62828};

bool dark = true;

bool systemDark()
{
    // Before the first change: the system's own palette
    static const bool darkPalette = QApplication::palette().color(QPalette::Window).lightness() < 128;
    const Qt::ColorScheme scheme = QGuiApplication::styleHints()->colorScheme();
    return scheme == Qt::ColorScheme::Unknown ? darkPalette : scheme == Qt::ColorScheme::Dark;
}

QPalette palette(const Colors &c)
{
    QPalette p(c.text, c.raised, c.line, c.side, c.line, c.text, Qt::white, c.raised, c.page);
    p.setColor(QPalette::Button, c.raised);
    p.setColor(QPalette::AlternateBase, c.card);
    p.setColor(QPalette::Highlight, c.primary);
    p.setColor(QPalette::HighlightedText, Qt::white);
    p.setColor(QPalette::Accent, c.primary);
    p.setColor(QPalette::Link, c.accent);
    p.setColor(QPalette::LinkVisited, c.accent);
    p.setColor(QPalette::PlaceholderText, c.muted);
    p.setColor(QPalette::ToolTipBase, c.raised);
    p.setColor(QPalette::ToolTipText, c.text);
    p.setColor(QPalette::Light, c.line);
    p.setColor(QPalette::Shadow, c.side);
    const QColor off = mixed(c.muted, c.card, 0.45);
    for (const QPalette::ColorRole role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText})
        p.setColor(QPalette::Disabled, role, off);
    p.setColor(QPalette::Disabled, QPalette::Highlight, c.line);
    return p;
}

void apply()
{
    const Mode mode = setting();
    dark = mode == Mode::System ? systemDark() : mode == Mode::Dark;
    const QPalette p = palette(colors());
    QApplication::setPalette(p);
    QToolTip::setPalette(p);
    // Drawn by hand, without the palette
    for (QWidget *widget : QApplication::allWidgets())
        widget->update();
}

} // namespace

const Colors &colors()
{
    return dark ? Dark : Light;
}

bool isDark()
{
    return dark;
}

Mode setting()
{
    const QString value = QSettings().value(SettingKey).toString();
    return value == "light"_L1 ? Mode::Light : value == "dark"_L1 ? Mode::Dark : Mode::System;
}

void setSetting(Mode mode)
{
    QSettings().setValue(SettingKey, mode == Mode::Light  ? "light"_L1
                                     : mode == Mode::Dark ? "dark"_L1
                                                          : "system"_L1);
    apply();
}

void install()
{
    if (!qobject_cast<AppStyle *>(QApplication::style())) {
        systemDark(); // remembers the palette
        QApplication::setStyle(new AppStyle);
        QObject::connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, qApp, [] { apply(); });
    }
    apply();
}

QColor mixed(const QColor &a, const QColor &b, qreal part)
{
    const auto mix = [part](int x, int y) { return qRound(x + (y - x) * part); };
    return {mix(a.red(), b.red()), mix(a.green(), b.green()), mix(a.blue(), b.blue())};
}

QColor readableOn(const QColor &color)
{
    return qGray(color.rgb()) > 140 ? Qt::black : Qt::white;
}

QColor fieldColor(const QWidget *widget)
{
    for (const QWidget *w = widget ? widget->parentWidget() : nullptr; w && !w->isWindow(); w = w->parentWidget()) {
        if (qobject_cast<const ui::Card *>(w) || qobject_cast<const QGroupBox *>(w))
            return colors().raised;
    }
    return widget ? colors().card : colors().raised;
}

} // namespace theme

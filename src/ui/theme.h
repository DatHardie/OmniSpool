#ifndef THEME_H
#define THEME_H

#include <QColor>

class QWidget;

// Look: dark, light or as the system
namespace theme {

enum class Mode { System, Light, Dark };

struct Colors
{
    QColor page;     // background of a page
    QColor side;     // sidebar
    QColor card;     // boxes on a page
    QColor raised;   // fields and buttons in a box
    QColor line;
    QColor text;
    QColor muted;    // labels, hints
    QColor primary;  // main button, chosen page
    QColor accent;   // icons, links, outlines
    QColor selected; // chosen tile or row
    QColor rim;      // spools, rings around colors
    QColor ok;
    QColor warning;
    QColor danger;
};

const Colors &colors();
bool isDark();
Mode setting();
void setSetting(Mode mode); // shown at once
// Style and colors of the application, once
void install();
// Part 0: a, 1: b
QColor mixed(const QColor &a, const QColor &b, qreal part);
// White or black, whichever is readable on it
QColor readableOn(const QColor &color);
// Fill of a field or button there
QColor fieldColor(const QWidget *widget);

} // namespace theme

#endif // THEME_H

#ifndef ICONS_H
#define ICONS_H

#include <QIcon>

class QPainter;

// Line icons in the color of their text
namespace ui {

enum class Icon {
    Spool, Tag, Tools, Settings, Read, Write, Usb, Down, Up, Right, Check, Shield, Scan,
    Reset, Copy, Chip, Key, Console, Link, Search, Update, Delete, Add, Wifi, Display,
    Scale, Archive, Close,
};

QIcon icon(Icon icon);
void paintIcon(QPainter *painter, Icon icon, const QRectF &rect, const QColor &color, qreal width = 1.8);

} // namespace ui

#endif // ICONS_H

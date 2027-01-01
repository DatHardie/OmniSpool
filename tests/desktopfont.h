#ifndef DESKTOPFONT_H
#define DESKTOPFONT_H

#include <QApplication>
#include <QFont>

// The offscreen plugin lacks Windows' own font
inline void useDesktopFont()
{
#ifdef Q_OS_WIN
    QApplication::setFont(QFont(QStringLiteral("Segoe UI"), 9));
#endif
}

#endif // DESKTOPFONT_H

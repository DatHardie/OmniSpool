#include "core/language.h"
#include "mainwindow.h"

#include <QApplication>
#include <QIcon>
#include <QTimer>

using namespace Qt::StringLiterals;

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(u"OmniSpool"_s);
    QApplication::setOrganizationName(u"OmniSpool"_s);
    QApplication::setApplicationVersion(QStringLiteral(OMNISPOOL_VERSION));
#ifndef Q_OS_MACOS // there from the bundle
    QIcon icon;
    for (const int size : {16, 24, 32, 48, 64, 128, 256})
        icon.addFile(u":/icons/omnispool-%1.png"_s.arg(size));
    QApplication::setWindowIcon(icon);
#endif
    QApplication::setDesktopFileName(QStringLiteral(OMNISPOOL_APP_ID)); // Wayland finds the icon with it
    language::installTranslators(app);

    MainWindow window;
    window.show();
    // Only here: tests never open real ports
    QTimer::singleShot(0, &window, &MainWindow::connectLastReader);
    return QApplication::exec();
}

#include "core/language.h"
#include "mainwindow.h"

#include <QApplication>

using namespace Qt::StringLiterals;

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(u"OmniSpool"_s);
    QApplication::setOrganizationName(u"OmniSpool"_s);
    QApplication::setApplicationVersion(QStringLiteral(OMNISPOOL_VERSION));
    language::installTranslators(app);

    MainWindow window;
    window.show();
    return QApplication::exec();
}

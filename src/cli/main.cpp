#include "cli.h"
#include "core/language.h"

#include <QCoreApplication>
#include <QTextStream>

#include <cstdio>

using namespace Qt::StringLiterals;

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    // Same settings and data as the GUI
    QCoreApplication::setApplicationName(u"OmniSpool"_s);
    QCoreApplication::setOrganizationName(u"OmniSpool"_s);
    QCoreApplication::setApplicationVersion(QStringLiteral(OMNISPOOL_VERSION));
    language::installTranslators(app);
    QTextStream out(stdout);
    QTextStream err(stderr);
    return cli::run(QCoreApplication::arguments(), out, err);
}

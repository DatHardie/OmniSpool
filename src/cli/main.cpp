#include "cli.h"
#include "core/language.h"

#include <QCoreApplication>
#include <QSettings>
#include <QTextStream>

#include <csignal>
#include <cstdio>

using namespace Qt::StringLiterals;

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    // Same settings and data as the GUI
    QCoreApplication::setApplicationName(u"OmniSpool"_s);
    QCoreApplication::setOrganizationName(u"OmniSpool"_s);
    QCoreApplication::setApplicationVersion(QStringLiteral(OMNISPOOL_VERSION));
    // Tests keep the real settings untouched
    if (const QString folder = qEnvironmentVariable("OMNISPOOL_SETTINGS_DIR"); !folder.isEmpty()) {
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, folder);
    }
    language::installTranslators(app);
    QTextStream out(stdout);
    QTextStream err(stderr);
    const int code = cli::run(QCoreApplication::arguments(), out, err);
#ifdef Q_OS_UNIX
    // As unhandled: a shell script stops, too
    if (const int number = cli::stopSignal())
        std::raise(number);
#endif
    return code;
}

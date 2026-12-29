// Loads the databases a list names
// See cmake/originals.cmake
#include "core/databaseupdate.h"

#include <OscOriginalsUpdate.h>

#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTextStream>
#include <QTimer>

#include <csignal>

using namespace Qt::StringLiterals;
using osc::database::Kind;

namespace {

volatile std::sig_atomic_t stopped = 0;

// Empty: see error
QMap<Kind, QString> commitsIn(const QString &list, QString *error)
{
    QFile file(list);
    const QJsonObject projects =
        file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
    QMap<Kind, QString> commits;
    for (const Kind kind : osc::database::Kinds) {
        const QString repository = QString::fromLatin1(osc::originals::repository(kind));
        for (const QJsonValue project : projects) {
            if (project["repo"_L1].toString() == repository)
                commits.insert(kind, project["commit"_L1].toString());
        }
        if (commits.value(kind).isEmpty()) {
            *error = u"%1 names no commit of %2"_s.arg(list, repository);
            return {};
        }
    }
    return commits;
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QTextStream out(stdout), err(stderr);
    const QStringList arguments = QCoreApplication::arguments();
    if (arguments.size() != 3) {
        err << "Usage: omnispool_load_originals <list> <folder>\n";
        return 1;
    }
    QString error;
    const QMap<Kind, QString> commits = commitsIn(arguments.at(1), &error);
    if (commits.isEmpty()) {
        err << error << '\n';
        return 1;
    }
    DatabaseUpdate update;
    update.setTarget(arguments.at(2), commits);
    QObject::connect(&update, &DatabaseTransfer::logMessage, [&out](const QString &text) { out << text << Qt::endl; });
    QObject::connect(&update, &DatabaseTransfer::finished, &app, [](bool ok) { QCoreApplication::exit(ok ? 0 : 1); },
                     Qt::QueuedConnection);
    // Ctrl+C: the next run goes on from here
    for (const int number : {SIGINT, SIGTERM})
        std::signal(number, [](int) { stopped = 1; });
    QTimer watch;
    QObject::connect(&watch, &QTimer::timeout, [&update] {
        if (stopped)
            update.cancel();
    });
    watch.start(100);
    if (!update.start(commits.keys(), &error)) {
        err << error << '\n';
        return 1;
    }
    const int code = QCoreApplication::exec();
    for (const DatabaseUpdate::Failure &failure : update.failures())
        err << failure.message << '\n';
    return code;
}

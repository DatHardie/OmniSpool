#ifndef REALORIGINALS_H
#define REALORIGINALS_H

#include "core/datafiles.h"

#include <OscOriginalsUpdate.h>

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QProcessEnvironment>
#include <QTest>

// Databases the build loaded, see cmake/originals.cmake
namespace realoriginals {

inline QString folder()
{
    return QStringLiteral(OMNISPOOL_ORIGINALS);
}

// Commits a list like data/sources.json names
inline QMap<osc::database::Kind, QString> commitsIn(const QString &path)
{
    QMap<osc::database::Kind, QString> commits;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return commits;
    const QJsonObject projects = QJsonDocument::fromJson(file.readAll()).object();
    for (const osc::database::Kind kind : osc::database::Kinds) {
        for (const QJsonValue project : projects) {
            if (project[QLatin1StringView("repo")].toString() == QLatin1StringView(osc::originals::repository(kind)))
                commits[kind] = project[QLatin1StringView("commit")].toString();
        }
    }
    return commits;
}

inline bool areThere()
{
    return QFile::exists(folder() + QStringLiteral("/sources.json"));
}

inline bool areCurrent()
{
    return commitsIn(folder() + QStringLiteral("/sources.json")) == commitsIn(QStringLiteral(OMNISPOOL_SOURCES_JSON));
}

// Asked for new files: none is a failure
inline bool areAskedFor()
{
    const QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    for (const QString &name : environment.keys()) {
        if (name.startsWith(QStringLiteral("OMNISPOOL_UPDATE_")) && environment.value(name) == QStringLiteral("1"))
            return true;
    }
    return false;
}

} // namespace realoriginals

// First in a test that reads them
#define NEED_ORIGINALS() \
    do { \
        if (!realoriginals::areThere()) { \
            if (realoriginals::areAskedFor()) \
                QFAIL("The build has no databases (target omnispool_originals)"); \
            QSKIP("The build has no databases (target omnispool_originals)"); \
        } \
        QVERIFY2(realoriginals::areCurrent(), "Databases of other commits than in data/sources.json, build again"); \
    } while (false)

#endif // REALORIGINALS_H

#include "datafiles.h"

#include "corebridge.h"

#include <QCoreApplication>
#include <QFile>
#include <QStandardPaths>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace datafiles {
namespace {

using osc::database::Kind;

// Tests: this file instead of both
QString otherFile(Kind kind)
{
    switch (kind) {
    case Kind::OpenSpool:
        return qEnvironmentVariable("OMNISPOOL_FILAMENT_DB");
    case Kind::OpenPrintTag:
        return qEnvironmentVariable("OMNISPOOL_OPENPRINTTAG_DB");
    case Kind::Bambu:
        return qEnvironmentVariable("OMNISPOOL_BAMBU_DUMPS");
    case Kind::TigerTag:
        break;
    }
    return {};
}

QString shippedPath(Kind kind)
{
    const QString name = u"data/"_s + QLatin1StringView(osc::database::fileName(kind));
    const QString beside = QCoreApplication::applicationDirPath() + u'/' + name;
    return QFile::exists(beside) ? beside : name; // started from the source folder
}

} // namespace

QString updatePath(Kind kind)
{
    if (const QString other = otherFile(kind); !other.isEmpty())
        return other;
    const QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return base.isEmpty() ? QString() : base + u'/' + QLatin1StringView(osc::database::fileName(kind));
}

QList<File> files(Kind kind)
{
    QStringList paths{otherFile(kind)};
    if (paths.first().isEmpty())
        paths = {shippedPath(kind), updatePath(kind)};
    QList<File> found;
    for (const QString &path : std::as_const(paths)) {
        QFile file(path);
        if (path.isEmpty() || !file.open(QIODevice::ReadOnly))
            continue;
        const std::string head = file.read(osc::database::HeadBytes).toStdString();
        found.append({path, corebridge::fromStd(osc::database::dateFrom(kind, head))});
    }
    std::stable_sort(found.begin(), found.end(), [](const File &a, const File &b) { return a.date > b.date; });
    return found;
}

} // namespace datafiles

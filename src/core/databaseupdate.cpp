#include "databaseupdate.h"

#include "corebridge.h"
#include "databases.h"
#include "tigertagdb.h"

#include <QDir>
#include <QFileInfo>
#include <QPointer>
#include <QSaveFile>

using namespace Qt::StringLiterals;
namespace database = osc::database;

DatabaseUpdate::DatabaseUpdate(Databases *databases, QObject *parent)
    : WebUpdate(parent)
    , m_databases(databases)
{
    // Tests: never the real sources
    if (const QString branch = qEnvironmentVariable("OMNISPOOL_DATA_URL"); !branch.isEmpty())
        setSource(branch, timeoutMs(), Origin::Branch);
    else if (const QString projects = qEnvironmentVariable("OMNISPOOL_PROJECTS_URL"); !projects.isEmpty())
        setSource(projects, timeoutMs(), Origin::Projects);
}

void DatabaseUpdate::setSource(const QString &baseUrl, int timeoutMs, Origin origin)
{
    setServer(baseUrl, timeoutMs);
    m_origin = origin;
}

std::unique_ptr<DatabaseUpdate::Loader> DatabaseUpdate::newLoader(Kind kind, QString *error)
{
    struct Saving
    {
        QString name; // of the TigerTag file
        QByteArray content;
        std::unique_ptr<QSaveFile> file;
    };
    const auto saving = std::make_shared<Saving>();
    const QPointer<TigerTagDb> tiger = m_databases->tigerTag();
    Loader::Store store;
    store.exists = [tiger](const std::string &name) { return QFile::exists(tiger->filePath(corebridge::fromStd(name))); };
    store.begin = [saving, kind](const std::string &name) {
        saving->name = corebridge::fromStd(name);
        saving->content.clear();
        const QString path = kind == Kind::TigerTag ? TigerTagDb::updatePath(saving->name) : datafiles::updatePath(kind);
        saving->file = std::make_unique<QSaveFile>(path);
        return !path.isEmpty() && QDir().mkpath(QFileInfo(path).absolutePath()) && saving->file->open(QIODevice::WriteOnly);
    };
    store.write = [saving, kind](std::string_view data) {
        if (kind == Kind::TigerTag)
            saving->content.append(data.data(), qsizetype(data.size()));
        return saving->file->write(data.data(), qint64(data.size())) == qint64(data.size());
    };
    store.commit = [saving, kind, tiger] {
        bool same = false;
        if (kind == Kind::TigerTag && tiger) { // gone as the program ends
            // The package brings all brands, most unchanged
            QFile old(tiger->filePath(saving->name));
            same = old.open(QIODevice::ReadOnly) && old.readAll() == saving->content;
        }
        const bool ok = same || saving->file->commit();
        saving->file.reset();
        return ok;
    };
    auto loader = database::makeLoader(kind, corebridge::parseJsonObject, std::move(store),
                                       corebridge::toStd(m_databases->file(kind).date), tiger->tables(), m_origin);
    if (kind == Kind::TigerTag && !tiger->beginUpdate()) {
        *error = QCoreApplication::translate("TigerDb", "The TigerTag data could not be saved.");
        return {};
    }
    return loader;
}

QString DatabaseUpdate::ended(Kind kind, const Loader &loader)
{
    const bool changed = loader.changed();
    if (changed)
        m_databases->load(kind);
    if (kind == Kind::TigerTag)
        return m_databases->tigerTag()->updateMessage(changed);
    //: %1 = tag type, %2 = date
    return (changed ? tr("%1 data updated, as of %2.") : tr("The %1 data is up to date, as of %2."))
        .arg(QLatin1StringView(database::title(kind)), corebridge::fromStd(loader.date()).left(10));
}

void DatabaseUpdate::brokenOff(Kind kind)
{
    if (kind == Kind::TigerTag)
        m_databases->load(kind);
}

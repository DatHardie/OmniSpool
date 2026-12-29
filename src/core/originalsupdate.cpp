#include "originalsupdate.h"

#include "corebridge.h"
#include "datafiles.h"

#include <OscInflate.h>
#include <OscOriginals.h>

#include <QDir>
#include <QFileInfo>
#include <QRandomGenerator>
#include <QSaveFile>

using namespace Qt::StringLiterals;
namespace originals = osc::originals;

namespace {

bool readPart(const std::string &name, std::size_t at, std::size_t size, osc::Bytes *out)
{
    QFile file(datafiles::originalPath(name));
    if (!file.open(QIODevice::ReadOnly) || !file.seek(qint64(at)))
        return false;
    out->resize(size);
    return file.read(out->data(), qint64(size)) == qint64(size);
}

osc::database::Loader::Store newStore()
{
    const auto file = std::make_shared<std::unique_ptr<QFileDevice>>();
    osc::database::Loader::Store store;
    store.read = readPart;
    store.begin = [file](const std::string &name) {
        const QString path = datafiles::originalPath(name);
        *file = std::make_unique<QSaveFile>(path);
        return !path.isEmpty() && QDir().mkpath(QFileInfo(path).absolutePath()) && (*file)->open(QIODevice::WriteOnly);
    };
    store.extend = [file](const std::string &name, std::size_t at) {
        *file = std::make_unique<QFile>(datafiles::originalPath(name));
        // Behind it: rest of a crash
        return (*file)->open(QIODevice::ReadWrite) && (*file)->size() >= qint64(at) && (*file)->resize(qint64(at))
               && (*file)->seek(qint64(at));
    };
    store.write = [file](std::string_view data) {
        return (*file)->write(data.data(), qint64(data.size())) == qint64(data.size());
    };
    store.commit = [file] {
        const std::unique_ptr<QFileDevice> written = std::move(*file);
        auto *whole = qobject_cast<QSaveFile *>(written.get());
        return whole ? whole->commit() : written->flush();
    };
    return store;
}

} // namespace

OriginalsUpdate::OriginalsUpdate(QObject *parent)
    : WebUpdate(parent)
{
    // Tests: never the real sources
    if (const QString projects = qEnvironmentVariable("OMNISPOOL_PROJECTS_URL"); !projects.isEmpty())
        setServer(projects, timeoutMs());
}

void OriginalsUpdate::start(const QMap<Kind, QString> &have)
{
    if (isRunning())
        return;
    m_have = have;
    WebUpdate::start(have.keys());
}

QString OriginalsUpdate::partName(Kind kind) const
{
    //: %1 = tag type
    return tr("Loading %1").arg(WebUpdate::partName(kind));
}

std::unique_ptr<OriginalsUpdate::Loader> OriginalsUpdate::newLoader(Kind kind, QString *)
{
    osc::Bytes id(originals::DataHead::IdSize, '\0');
    for (char &c : id)
        c = char(QRandomGenerator::system()->bounded(256));
    return osc::database::makeOriginalsLoader(kind, newStore(), std::make_unique<osc::Inflate>(),
                                              corebridge::toStd(m_have.value(kind)), std::move(id));
}

OriginalsUpdate::Files OriginalsUpdate::files(Kind kind)
{
    originals::Index index(kind, readPart);
    // An interrupted update keeps the old files
    if (!index.open() || index.head().date == originals::PartialDate)
        return {};
    const auto file = [](const std::string &name, std::size_t size) {
        return File{corebridge::fromStd(name), datafiles::originalPath(name), qint64(size)};
    };
    return {corebridge::fromStd(index.head().date),
            {file(originals::dataName(kind), index.head().used),
             file(originals::indexName(kind), index.head().sumAt() + std::tuple_size<osc::Sha1::Sum>::value)}};
}

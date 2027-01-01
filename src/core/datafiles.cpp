#include "datafiles.h"

#include "corebridge.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QStandardPaths>

#include <algorithm>
#include <map>

using namespace Qt::StringLiterals;
namespace originals = osc::originals;

namespace datafiles {
namespace {

QString shippedFolder()
{
    const QString other = qEnvironmentVariable("OMNISPOOL_SHIPPED_ORIGINALS_DIR"); // tests
    return other.isEmpty() ? shipped(u"data/originals"_s) : other;
}

bool readFrom(QFile *file, std::size_t at, std::size_t size, osc::Bytes *out)
{
    if ((!file->isOpen() && !file->open(QIODevice::ReadOnly)) || !file->seek(qint64(at)))
        return false;
    out->resize(size);
    return file->read(out->data(), qint64(size)) == qint64(size);
}

} // namespace

QString shipped(const QString &name, const QString &programFolder)
{
    const QDir program(programFolder.isEmpty() ? QCoreApplication::applicationDirPath() : programFolder);
    // Build folder and Windows, macOS bundle, Linux
    for (const QLatin1StringView place : {""_L1, "../Resources/"_L1, "../Helpers/"_L1, "../share/omnispool/"_L1,
                                          "../libexec/omnispool/"_L1}) {
        const QString path = QDir::cleanPath(program.filePath(place + name));
        if (QFileInfo::exists(path))
            return path;
    }
    return program.filePath(name);
}

QString userFolder()
{
    if (const QString other = qEnvironmentVariable("OMNISPOOL_ORIGINALS_DIR"); !other.isEmpty()) // tests
        return other;
    const QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return base.isEmpty() ? QString() : base + u"/originals"_s;
}

QString path(const QString &folder, const std::string &name)
{
    return folder.isEmpty() ? QString() : folder + corebridge::fromStd(name.substr(name.rfind('/')));
}

bool readPart(const QString &folder, const std::string &name, std::size_t at, std::size_t size, osc::Bytes *out)
{
    QFile file(path(folder, name));
    return readFrom(&file, at, size, out);
}

std::unique_ptr<originals::Reader> open(Kind kind, const QString &folder)
{
    const auto files = std::make_shared<std::map<std::string, QFile>>();
    const auto read = [folder, files](const std::string &name, std::size_t at, std::size_t size, osc::Bytes *out) {
        return readFrom(&files->try_emplace(name, path(folder, name)).first->second, at, size, out);
    };
    auto reader = std::make_unique<originals::Reader>(kind, read, [] { return std::make_unique<osc::Inflate>(); });
    return reader->open() && reader->date() != originals::PartialDate ? std::move(reader) : nullptr;
}

QList<Set> sets(Kind kind)
{
    QList<Set> found;
    for (const QString &folder : {userFolder(), shippedFolder()}) {
        if (const auto files = open(kind, folder))
            found.append({folder, corebridge::fromStd(files->date())});
    }
    std::stable_sort(found.begin(), found.end(), [](const Set &a, const Set &b) { return a.date > b.date; });
    return found;
}

bool takeShipped(Kind kind)
{
    const QList<Set> all = sets(kind);
    const QString to = userFolder();
    if (all.isEmpty() || all.first().folder == to)
        return true;
    // The old index may fit the new data
    const std::string index = originals::indexName(kind);
    if (to.isEmpty() || !QDir().mkpath(to) || (QFile::exists(path(to, index)) && !QFile::remove(path(to, index))))
        return false;
    for (const std::string &name : {originals::dataName(kind), index}) {
        QFile from(path(all.first().folder, name));
        QSaveFile file(path(to, name));
        if (!from.open(QIODevice::ReadOnly) || !file.open(QIODevice::WriteOnly))
            return false;
        const QByteArray content = from.readAll();
        if (file.write(content) != content.size() || !file.commit())
            return false;
    }
    return true;
}

} // namespace datafiles

#ifndef FAKEORIGINALS_H
#define FAKEORIGINALS_H

#include "fakeprojects.h"

#include <OscBambu.h>
#include <OscDatabase.h>
#include <OscInflate.h>
#include <OscOriginals.h>

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>

#include <map>
#include <memory>
#include <string>
#include <vector>

// The projects, with files on card or disk
class FakeOriginals : public FakeProjects
{
public:
    using Files = std::map<std::string, osc::Bytes>;

    // Instead of the ones made up, see tests/
    void use(Kind kind, const QString &folder) { git[kind].files = FakeArchive(folder).files; }
    void setDate(Kind kind, const QString &date) { git[kind].time = QDateTime::fromString(date, Qt::ISODate).toSecsSinceEpoch(); }
    using FakeProjects::addDump;
    void addDump(const QByteArray &folder, const osc::bambu::Dump &dump)
    {
        const QByteArray uid = QByteArray::fromStdString(dump.uid);
        git[Kind::Bambu].files.insert(folder + '/' + uid + "/hf-mf-" + uid + "-dump.bin", QByteArray::fromStdString(dump.data));
    }

    // null: not there
    QByteArray answer(const std::string &url, const std::string &body)
    {
        return made(QString::fromStdString(url.substr(url.find('/', 8) + 1)), QByteArray::fromStdString(body));
    }

    // Loaded anew, as a display keeps them
    void put(Kind kind, Files *files, const std::string &folder = "/OmniSpool/")
    {
        using osc::database::Loader;
        using Next = Loader::Next;
        std::string path;
        Loader::Store store;
        store.begin = [&](const std::string &name) {
            path = folder + name;
            (*files)[path].clear();
            return true;
        };
        store.extend = [&](const std::string &name, std::size_t at) {
            path = folder + name;
            (*files)[path].resize(at);
            return true;
        };
        store.write = [&](std::string_view data) {
            (*files)[path] += data;
            return true;
        };
        store.commit = [] { return true; };
        store.read = [files, folder](const std::string &name, std::size_t at, std::size_t size, osc::Bytes *out) {
            const auto file = files->find(folder + name);
            if (file == files->end() || at + size > file->second.size())
                return false;
            *out = file->second.substr(at, size);
            return true;
        };
        files->erase(folder + osc::originals::indexName(kind));
        static int count = 0;
        std::string id = std::to_string(++count);
        id.resize(16, 'x');
        const std::unique_ptr<Loader> loader = osc::database::makeOriginalsLoader(kind, store, std::make_unique<osc::Inflate>(), {}, id);
        Next next = loader->start();
        while (next.kind == Next::Kind::Fetch || next.kind == Next::Kind::Work) {
            if (next.kind == Next::Kind::Fetch) {
                const std::string body = answer(next.url, next.body).toStdString();
                osc::Inflate unpacker([&loader](const char *data, std::size_t size) { return loader->data(data, size); });
                next.packed == Next::Packed::Gzip ? unpacker.feed(body.data(), body.size()) : loader->data(body.data(), body.size());
            }
            next = loader->fetched();
        }
        if (next.kind != Next::Kind::Finished)
            qFatal("not loaded: %s", next.message.render().c_str());
    }

    // As app and CLI keep them, see datafiles
    void save(Kind kind, const QString &folder)
    {
        Files files;
        put(kind, &files, {});
        for (const auto &[name, content] : files)
            write(path(folder, name), QByteArray::fromStdString(content));
    }
    // Both files together; empty: not there
    static QByteArray saved(Kind kind, const QString &folder)
    {
        return read(path(folder, osc::originals::dataName(kind))) + read(path(folder, osc::originals::indexName(kind)));
    }
    // As after a first load that broke off
    static void makeIncomplete(Kind kind, const QString &folder)
    {
        const QString file = path(folder, osc::originals::indexName(kind));
        const QByteArray old = read(file);
        osc::originals::IndexHead head;
        if (!osc::originals::parseIndexHead(old.toStdString(), &head))
            qFatal("no index");
        head.isComplete = false;
        head.date = osc::originals::PartialDate;
        const QByteArray text = QByteArray::fromStdString(head.text()) + old.sliced(head.Size).chopped(20);
        write(file, text + QCryptographicHash::hash(text, QCryptographicHash::Sha1));
    }
    enum class Damage { Data, Index, Contents, Id }; // Id: data of another load
    static void damage(Kind kind, const QString &folder, Damage what)
    {
        const bool isData = what == Damage::Data || what == Damage::Id;
        const QString file = path(folder, isData ? osc::originals::dataName(kind) : osc::originals::indexName(kind));
        QByteArray content = read(file);
        if (what == Damage::Contents)
            content.replace(osc::originals::IndexHead::Size, 100, QByteArray(100, '\xFF'));
        else if (what == Damage::Id)
            content[osc::originals::DataHead::IdSize] = '?'; // within the id
        else
            content.chop(1);
        write(file, content);
    }

private:
    static QString path(const QString &folder, const std::string &name)
    {
        return folder + QString::fromStdString(name.substr(name.rfind('/')));
    }
    static QByteArray read(const QString &path)
    {
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    }
    static void write(const QString &path, const QByteArray &content)
    {
        QFile file(path);
        if (!QDir().mkpath(QFileInfo(path).path()) || !file.open(QIODevice::WriteOnly) || file.write(content) != content.size())
            qFatal("not written: %s", qPrintable(path));
    }
};

// Dumps of a set; another UID's data: unreadable
using FakeDumps = QMap<QByteArray, QList<osc::bambu::Dump>>; // by folder

inline void saveDumps(const QString &folder, const FakeDumps &dumps, const QString &date = QStringLiteral("2026-01-02T03:04:05Z"))
{
    FakeOriginals web;
    web.git[osc::database::Kind::Bambu].files.clear();
    for (auto it = dumps.begin(); it != dumps.end(); ++it) {
        for (const osc::bambu::Dump &dump : it.value())
            web.addDump(it.key(), dump);
    }
    web.setDate(osc::database::Kind::Bambu, date);
    web.save(osc::database::Kind::Bambu, folder);
}

// The Bambu Lab dumps on a card
inline void putDumps(FakeOriginals::Files *files, const std::vector<osc::bambu::Dump> &dumps,
                     const QByteArray &folder = "PLA/PLA Basic/Black")
{
    FakeOriginals web;
    web.git[osc::database::Kind::Bambu].files.clear();
    for (const osc::bambu::Dump &dump : dumps)
        web.addDump(folder, dump);
    web.put(osc::database::Kind::Bambu, files);
}

#endif // FAKEORIGINALS_H

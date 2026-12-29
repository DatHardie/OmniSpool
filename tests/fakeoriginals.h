#ifndef FAKEORIGINALS_H
#define FAKEORIGINALS_H

#include "fakeprojects.h"

#include <OscBambu.h>
#include <OscDatabase.h>
#include <OscInflate.h>

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <map>
#include <memory>
#include <string>
#include <vector>

// The projects, and their files on a card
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
};

// The dumps of data/bambu_dumps.bin, by what it offers
inline QJsonObject useShipped(FakeOriginals *web, const QByteArray &pack)
{
    const std::string file = pack.toStdString();
    osc::bambu::PackHead head;
    if (!osc::bambu::parsePackHead(file, &head))
        qFatal("no pack");
    const QByteArray json = QByteArray::fromStdString(file.substr(head.indexAt(), head.indexSize));
    const QJsonObject offered = QJsonDocument::fromJson(json).object().value(QStringLiteral("materials")).toObject();
    std::map<std::string, osc::Bytes> all; // by UID
    for (std::size_t at = head.indexAt() + head.indexSize; at < file.size(); at += 1024)
        all[osc::toHex(file.substr(at, 4))] = file.substr(at, 1024);
    web->git[osc::database::Kind::Bambu].files.clear();
    for (auto m = offered.begin(); m != offered.end(); ++m) {
        const QJsonObject types = m->toObject();
        for (auto t = types.begin(); t != types.end(); ++t) {
            const QByteArray folder = (m.key() + u'/' + QString(t.key()).replace(QStringLiteral(" / "), QStringLiteral("/"))).toUtf8();
            for (const QJsonValue uid : t->toArray())
                web->addDump(folder, {uid.toString().toStdString(), all.at(uid.toString().toStdString())});
        }
    }
    return offered;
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

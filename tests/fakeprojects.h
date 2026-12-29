#ifndef FAKEPROJECTS_H
#define FAKEPROJECTS_H

#include "fakefiles.h"
#include "fakegit.h"

#include <OscDatabase.h>

#include <QList>
#include <QMap>
#include <QtEndian>

// The original projects on one server, made up
class FakeProjects : public FakeFiles
{
public:
    using Kind = osc::database::Kind;

    QMap<Kind, FakeGit> git;

    FakeProjects()
    {
        git[Kind::OpenSpool].files = {{"filaments/acme.json", R"({"manufacturer": "Acme"})"}, {"README.md", "no"}};
        git[Kind::OpenPrintTag].files = {{"data/brands/acme.yaml", "name: Acme\n"}, {"data/materials/acme/red.yaml", "name: Red\n"}};
        git[Kind::TigerTag].files = {{"database/id_brand.json", "[]"}};
        for (int i = 0; i < 20; ++i) // more than at the same time
            git[Kind::TigerTag].files.insert("database/brands/id_" + QByteArray::number(i) + ".json",
                                             "[" + QByteArray::number(i).repeated(500) + "]");
        for (const char *uid : {"0A000001", "0A000002"})
            addDump(uid);
        made = [this](const QString &name, const QByteArray &body) { return answer(name, body); };
    }

    static QByteArray repository(Kind kind)
    {
        return kind == Kind::OpenSpool      ? "Donkie/SpoolmanDB"
               : kind == Kind::OpenPrintTag ? "OpenPrintTag/openprinttag-database"
               : kind == Kind::TigerTag     ? "TigerTag-Project/TigerTag-RFID-Guide"
                                            : "queengooborg/Bambu-Lab-RFID-Library";
    }

    // Hashes, which do not pack
    void addDump(const QByteArray &uid)
    {
        QByteArray dump = QByteArray::fromHex(uid);
        while (dump.size() < 1024)
            dump += QCryptographicHash::hash(dump, QCryptographicHash::Sha256);
        git[Kind::Bambu].files.insert("PLA/PLA Basic/Black/" + uid + "/hf-mf-" + uid + "-dump.bin", dump.first(1024));
    }

    // Requests of a kind since the last look
    QStringList asked(Kind kind)
    {
        const QString start = QString::fromLatin1(repository(kind)) + u'/';
        QStringList names;
        for (const QString &name : std::as_const(requests)) {
            if (name.startsWith(start))
                names << name.sliced(start.size());
        }
        requests.removeIf([&start](const QString &name) { return name.startsWith(start); });
        return names;
    }

private:
    QByteArray answer(const QString &name, const QByteArray &body)
    {
        for (auto it = git.begin(); it != git.end(); ++it) {
            const QString start = QString::fromLatin1(repository(it.key())) + u'/';
            if (!name.startsWith(start))
                continue;
            const QByteArray path = name.sliced(start.size()).toUtf8();
            if (path == "git-upload-pack")
                return it->answer(body);
            if (path == "tar.gz/refs/heads/main")
                return FakeArchive::gzip(it->archive());
            const QByteArray commit = it->commit() + '/';
            if (!path.startsWith(commit) || !it->files.contains(path.sliced(commit.size())))
                return {};
            const QByteArray file = it->files.value(path.sliced(commit.size()));
            headers[name] = "Content-Encoding: gzip\r\n";
            QByteArray packed = FakeArchive::gzip(file);
            qToLittleEndian(quint32(file.size()), packed.data() + packed.size() - 4);
            return packed;
        }
        return {};
    }
};

#endif // FAKEPROJECTS_H

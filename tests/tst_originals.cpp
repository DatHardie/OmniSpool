#include "fakegit.h"

#include <OscDatabase.h>
#include <OscGit.h>
#include <OscOriginals.h>
#include <OscOriginalsUpdate.h>
#include <OscSha1.h>

#include <QRandomGenerator>
#include <QTest>

#include <algorithm>

using namespace Qt::StringLiterals;
namespace database = osc::database;
namespace git = osc::git;
namespace originals = osc::originals;
using database::Kind;
using database::Loader;
using Next = Loader::Next;

namespace {

using Contents = QMap<QByteArray, QByteArray>; // by path

QByteArray bytes(std::string_view text)
{
    return QByteArray(text.data(), qsizetype(text.size()));
}

std::string hexOf(const git::Id &id)
{
    return git::toHex({id.data(), id.size()});
}

// No real one: hashes, which do not pack
QByteArray dump(const QByteArray &uid, char kind = 'x')
{
    QByteArray out = QByteArray::fromHex(uid);
    while (out.size() < 1024)
        out += QCryptographicHash::hash(out + kind, QCryptographicHash::Sha256);
    return out.first(1024);
}

// Made up, among them files nobody wants
Contents project(Kind kind)
{
    Contents files{{"README.md", "Made up"}, {".github/x.json", "{}"}};
    switch (kind) {
    case Kind::OpenSpool:
        for (const char *name : {"alpha", "beta", "gamma", "delta"})
            files.insert(QByteArray("filaments/") + name + ".json", QByteArray(R"({"manufacturer": ")") + name + "\"}" + QByteArray(900, ' '));
        files.insert("filaments/notes.txt", "no");
        files.insert("filaments/more/below.json", "no");
        files.insert("materials.json", "no");
        break;
    case Kind::OpenPrintTag:
        files.insert("data/manifest.yaml", "no");
        files.insert("data/wash-media/a/b.yaml", "no");
        files.insert("data/material-containers/box.yaml", "class: FFF\n");
        for (const char *brand : {"alpha", "alpha one", "alpha-two", "beta"}) {
            const QByteArray name(brand);
            files.insert("data/brands/" + name + ".yaml", "name: " + name + '\n');
            for (int i = 0; i < 6; ++i) {
                const QByteArray number = QByteArray::number(i);
                files.insert("data/materials/" + name + "/m" + number + ".yaml", "name: " + name + ' ' + number + '\n');
                files.insert("data/material-packages/" + name + "/p" + number + ".yaml", "gtin: " + name + number + '\n');
            }
        }
        break;
    case Kind::TigerTag:
        for (const char *name : {"id_brand", "id_material", "id_aspect"})
            files.insert(QByteArray("database/") + name + ".json", QByteArray("[\"") + name + "\"]");
        files.insert("database/id_catalog.json", "no");
        files.insert("database/printer_profiles/x.json", "no");
        for (const char *name : {"index", "id_a", "id_b", "id_c d", "id_e"})
            files.insert(QByteArray("database/brands/") + name + ".json", QByteArray(name).repeated(300));
        break;
    case Kind::Bambu:
        files.insert("PLA/Basic/x-dump.bin", dump("00000001")); // not deep enough
        files.insert("PLA/Basic/Red/01020304/hf-mf-01020304-key.bin", "no");
        files.insert("PLA/Basic/Red/01020304/hf-mf-01020304-dump.json", "no");
        for (const char *uid : {"01020304", "F1020304", "A1020304"})
            files.insert(QByteArray("PLA/Basic/Red/") + uid + "/hf-mf-" + uid + "-dump.bin", dump(uid));
        // Twice: Red comes before "Red - 250g"
        files.insert("PLA/Basic/Red - 250g/01020304/hf-mf-01020304-dump.bin", dump("01020304", 'y'));
        files.insert("PLA/Basic/Blue/direct-dump.bin", dump("0B020304"));
        files.insert("ABS/GF/Black/0C020304/copy-dump.bin", dump("0C020304"));
        files.insert("ABS/GF/Black/0C020304/same-dump.bin", dump("0C020304"));
        files.insert("ABS/GF/Black/0D020304/short-dump.bin", dump("0D020304").chopped(1)); // left out
        break;
    }
    return files;
}

Contents wanted(Kind kind, const Contents &files)
{
    static const QRegularExpression All[] = {
        QRegularExpression(uR"(^filaments/[^/]+\.json$)"_s),
        QRegularExpression(uR"(^data/(brands|materials|material-packages|material-containers)/.+\.yaml$)"_s),
        QRegularExpression(uR"(^database/(brands/[^/]+\.json|id_(brand|material|aspect)\.json)$)"_s),
        QRegularExpression(uR"(^[^./][^/]*/[^/]+/[^/]+/(.*/)?[^/]+-dump\.bin$)"_s),
    };
    Contents out;
    for (auto it = files.begin(); it != files.end(); ++it) {
        if (All[int(kind)].match(QString::fromUtf8(it.key())).hasMatch() && (kind != Kind::Bambu || it->size() == 1024))
            out.insert(it.key(), it.value());
    }
    return out;
}

// Files as display and PC keep them
struct Card
{
    QMap<QByteArray, QByteArray> files;
    QByteArray name, begun;
    bool isNew = false, isOpen = false;
    int calls = 0, failAt = -1; // from this one on nothing is written
    qsizetype written = 0;

    bool works() { return failAt < 0 || calls++ < failAt; }
    osc::originals::ReadPart reader() const
    {
        return [this](const std::string &n, std::size_t at, std::size_t size, osc::Bytes *out) {
            const auto file = files.constFind(bytes(n));
            if (file == files.constEnd() || at > std::size_t(file->size()) || size > std::size_t(file->size()) - at)
                return false;
            *out = file->sliced(qsizetype(at), qsizetype(size)).toStdString();
            return true;
        };
    }
    Loader::Store store()
    {
        Loader::Store store;
        store.read = reader();
        store.begin = [this](const std::string &n) {
            name = bytes(n);
            begun.clear();
            isNew = isOpen = works();
            return isOpen;
        };
        store.extend = [this](const std::string &n, std::size_t at) {
            name = bytes(n);
            isNew = false;
            isOpen = works() && std::size_t(files.value(name).size()) >= at;
            if (isOpen)
                files[name].truncate(qsizetype(at));
            return isOpen;
        };
        store.write = [this](std::string_view data) {
            if (!isOpen)
                qFatal("nothing open");
            if (!works())
                return false;
            written += qsizetype(data.size());
            (isNew ? begun : files[name]) += bytes(data);
            return true;
        };
        store.commit = [this] {
            if (!isOpen)
                qFatal("nothing open");
            isOpen = false;
            if (!works())
                return false;
            if (isNew)
                files[name] = begun;
            return true;
        };
        return store;
    }
    QByteArray &data(Kind kind) { return files[bytes(originals::dataName(kind))]; }
    QByteArray &index(Kind kind) { return files[bytes(originals::indexName(kind))]; }
};

struct Run
{
    Next last;
    bool changed = false;
    std::string date;
    int requests = 0, archives = 0, singles = 0;
    qsizetype got = 0;
};

// The servers, and the loop of the caller
struct Web
{
    FakeGit project;
    Kind kind;
    qsizetype piece = 700;       // of what data() gets
    qsizetype cutAfter = -1;     // bytes, then the connection is gone
    bool packed = true;          // single files
    bool steady = false;         // the bar never goes back
    std::function<void(QByteArray *)> spoil; // each answer to a fetch
    std::string have;
    std::string pin; // the only commit to load
    char id = 'a';   // of a new data file

    explicit Web(Kind k) : kind(k) { project.files = ::project(k); }

    QByteArray answer(const Next &next)
    {
        if (!pin.empty() && (next.packed == Next::Packed::Gzip || next.body.find("ls-refs") != std::string::npos))
            qFatal("not for a pinned commit");
        const QByteArray url = bytes(next.url), repository = url.sliced(url.indexOf('/', 8)).split('/').mid(1, 2).join('/');
        if (!next.body.empty()) {
            if (url != "https://github.com/" + repository + "/git-upload-pack")
                qFatal("wrong address %s", url.constData());
            QByteArray answer = project.answer(bytes(next.body));
            if (spoil && !next.body.empty() && next.body.find("ls-refs") == std::string::npos)
                spoil(&answer);
            return answer;
        }
        if (next.packed == Next::Packed::Gzip) {
            if (url != "https://codeload.github.com/" + repository + "/tar.gz/refs/heads/main")
                qFatal("wrong address %s", url.constData());
            return project.archive();
        }
        const QByteArray commit = pin.empty() ? project.commit() : bytes(pin).toLower();
        const QByteArray start = "https://raw.githubusercontent.com/" + repository + '/' + commit + '/';
        if (!next.asSent || !url.startsWith(start))
            qFatal("wrong address %s", url.constData());
        QByteArray file = project.versions.value(commit).value(QByteArray::fromPercentEncoding(url.sliced(start.size())));
        if (packed) {
            const qsizetype size = file.size();
            file = FakeArchive::gzip(file);
            qToLittleEndian(quint32(size), file.data() + file.size() - 4);
        }
        if (spoil)
            spoil(&file);
        return file;
    }

    Run run(Card *card)
    {
        Run run;
        const std::unique_ptr<Loader> loader = database::makeOriginalsLoader(kind, card->store(), std::make_unique<osc::Inflate>(),
                                                                            have, std::string(16, id), pin);
        Next next = loader->start();
        std::size_t done = 0, total = 0;
        while (next.kind == Next::Kind::Fetch || next.kind == Next::Kind::Work) {
            if (next.done > next.total && next.total > 0)
                qFatal("bar too long");
            if (steady && next.total > 0 && next.total == total && next.done < done)
                qFatal("bar goes back");
            total = next.total;
            done = next.doneAt(next.kind == Next::Kind::Fetch ? next.bytes : 0);
            if (next.kind == Next::Kind::Work) {
                next = loader->fetched();
                continue;
            }
            ++run.requests;
            run.archives += next.packed == Next::Packed::Gzip;
            run.singles += next.asSent;
            if (run.requests > 500)
                qFatal("no end");
            const QByteArray answer = this->answer(next);
            bool more = true;
            for (qsizetype at = 0; at < answer.size() && more; at += piece) {
                const QByteArray part = answer.mid(at, piece);
                run.got += part.size();
                if (cutAfter >= 0 && run.got > cutAfter) {
                    loader->keep();
                    run.last = {};
                    run.last.code = "cut";
                    return run;
                }
                more = loader->data(part.constData(), std::size_t(part.size()));
            }
            next = loader->fetched();
        }
        run.last = next;
        run.changed = loader->changed();
        run.date = loader->date();
        if (next.kind == Next::Kind::Failed)
            loader->keep();
        return run;
    }
};

// All through Files, and each one through read()
struct Found
{
    bool isOpen = false, isComplete = false, isGood = true;
    std::string date;
    Contents files;
};
Found found(const Card &card, Kind kind)
{
    originals::Reader reader(kind, card.reader(), [] { return std::make_unique<osc::Inflate>(); });
    Found out;
    out.isOpen = reader.open();
    if (!out.isOpen)
        return out;
    out.isComplete = reader.isComplete();
    out.date = reader.date();
    out.isGood = std::is_sorted(reader.folders().begin(), reader.folders().end(), originals::isBefore);
    for (const std::string &folder : reader.folders()) {
        QByteArray last;
        out.isGood = reader.each(folder, [&](std::string_view name, std::string *content) {
            const QByteArray path = bytes(folder) + '/' + bytes(name);
            QByteArray again;
            const bool good = reader.read(path.toStdString(), [&again](const char *data, std::size_t size) {
                again.append(data, qsizetype(size));
                return true;
            });
            out.isGood = out.isGood && good && again == bytes(*content) && last < bytes(name);
            last = bytes(name);
            out.files.insert(path, bytes(*content));
            return true;
        }) && out.isGood;
    }
    return out;
}

} // namespace

#define COMPARE_ALL(card, web)                                                                                                    \
    do {                                                                                                                         \
        const Found is = found(card, (web).kind);                                                                                 \
        QVERIFY(is.isOpen && is.isComplete && is.isGood);                                                                         \
        QCOMPARE(is.files, wanted((web).kind, (web).project.files));                                                              \
    } while (false)

// The commit in the index, too
#define COMPARE_PINNED(card, web)                                                                                                 \
    do {                                                                                                                         \
        const Found is = found(card, (web).kind);                                                                                 \
        QVERIFY(is.isOpen && is.isComplete && is.isGood);                                                                         \
        QCOMPARE(is.files, wanted((web).kind, (web).project.versions.value(bytes((web).pin))));                                   \
        originals::IndexHead head;                                                                                               \
        QVERIFY(originals::parseIndexHead((card).index((web).kind).toStdString(), &head));                                        \
        QCOMPARE(git::toHex(head.commit), (web).pin);                                                                             \
    } while (false)

class TestOriginals : public QObject
{
    Q_OBJECT

private slots:
    void sha1();
    void gitTexts();
    void deltas();
    void deltasRefused();
    void answers();
    void answersRefused();
    void unpacks();

    void names();
    void loads_data() { kinds(); }
    void loads();
    void nothingNew_data() { kinds(); }
    void nothingNew();
    void updates_data() { kinds(); }
    void updates();
    void otherServerOrders_data() { kinds(); }
    void otherServerOrders();
    void onlyIfNewer_data() { kinds(); }
    void onlyIfNewer();
    void interrupted_data() { kinds(); }
    void interrupted();
    void interruptedUpdate_data() { kinds(); }
    void interruptedUpdate();
    void startsAgain_data() { kinds(); }
    void startsAgain();
    void damagedIndex_data() { kinds(); }
    void damagedIndex();
    void damagedAnswers_data() { kinds(); }
    void damagedAnswers();
    void hostileTrees();
    void hostileSizes();
    void notSaved_data() { kinds(); }
    void notSaved();
    void pinned_data() { kinds(); }
    void pinned();
    void pinnedMoves_data() { kinds(); }
    void pinnedMoves();
    void pinnedOtherFiles_data() { kinds(); }
    void pinnedOtherFiles();
    void pinnedInterrupted_data() { kinds(); }
    void pinnedInterrupted();
    void pinnedRefused_data() { kinds(); }
    void pinnedRefused();
    void pinnedDamaged_data() { kinds(); }
    void pinnedDamaged();
    void fetchesAhead();
    void requestsAhead();
    void largeRequests();
    void manyFolders();
    void bambuUids();
    void reads();

private:
    static void kinds()
    {
        QTest::addColumn<Kind>("kind");
        for (const Kind kind : database::Kinds)
            QTest::newRow(database::name(kind)) << kind;
    }
};

// ---- Parts

// FIPS 180-4, examples of NIST
void TestOriginals::sha1()
{
    const auto of = [](const QByteArray &text, qsizetype piece) {
        osc::Sha1 sum;
        for (qsizetype at = 0; at < text.size(); at += piece)
            sum.add(std::string_view(text.constData() + at, std::size_t(std::min(piece, text.size() - at))));
        const osc::Sha1::Sum result = sum.result();
        return QByteArray(result.data(), qsizetype(result.size())).toHex();
    };
    QCOMPARE(of("", 1), QByteArray("da39a3ee5e6b4b0d3255bfef95601890afd80709"));
    QCOMPARE(of("abc", 3), QByteArray("a9993e364706816aba3e25717850c26c9cd0d89d"));
    QCOMPARE(of("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 5), QByteArray("84983e441c3bd26ebaae4aa1f95129e5e54670f1"));
    QCOMPARE(of(QByteArray(1000000, 'a'), 999), QByteArray("34aa973cd4c4daa4f61eeb2bdbad27316534016f"));
    for (int size = 0; size < 200; ++size) {
        const QByteArray text(size, 'b');
        QCOMPARE(of(text, 7), QCryptographicHash::hash(text, QCryptographicHash::Sha1).toHex());
    }
}

void TestOriginals::gitTexts()
{
    // As git hash-object says; the empty tree
    QCOMPARE(hexOf(git::idOf(git::Type::Blob, "hello\n")), std::string("ce013625030ba8dba906f756967f9e9ca394464a"));
    QCOMPARE(hexOf(git::idOf(git::Type::Tree, "")), std::string("4b825dc642cb6eb9a060e54bf8d69288fbee4904"));

    QCOMPARE(git::mainRequest(), std::string("0013command=ls-refs0001001eref-prefix refs/heads/main0000"));
    const std::string id(20, '\x12'), hex(git::toHex(id));
    QCOMPARE(git::fetchRequest({id}, git::Without::Nothing),
             "0011command=fetch0001000fno-progress0032want " + hex + "\n0009done\n0000");
    QCOMPARE(git::fetchRequest({id, id}, git::Without::Trees),
             "0011command=fetch0001000fno-progress000cdeepen 10011filter tree:00032want " + hex + "\n0032want " + hex
                 + "\n0009done\n0000");
    QVERIFY(git::fetchRequest({id}, git::Without::Blobs).find("0014filter blob:none") != std::string::npos);

    git::Id main{};
    const std::string other = "0042" + std::string(40, '3') + " refs/heads/main-other", good = "003d" + hex + " refs/heads/main\n";
    QVERIFY(git::mainFrom(good + "0000", &main) && hexOf(main) == hex);
    main = {};
    QVERIFY(git::mainFrom(other + good + "0000", &main) && hexOf(main) == hex);
    for (const std::string &bad : {std::string(), std::string("0000"), other + "0000", good.substr(0, 40), "0002" + good, "zzzz" + good,
                                   "003d" + std::string(40, 'g') + " refs/heads/main\n", std::string("0004"), std::string("ffff")})
        QVERIFY2(!git::mainFrom(bad, &main), bad.c_str());

    git::Commit commit;
    const std::string tree = "tree " + hex + "\n", author = "author A <a@example.org> 5 +0000\n";
    QVERIFY(git::parseCommit(tree + author + "committer B> <b@example.org> 1767323045 +0100\n\nText\ncommitter C <c> 7 +0000\n", &commit));
    QCOMPARE(commit.date, std::string("2026-01-02T03:04:05Z"));
    QCOMPARE(hexOf(commit.tree), hex);
    for (const std::string &bad : {std::string(), tree, "tree 12\n" + author, author + tree, tree + author + "\ncommitter B <b> 5 +0000",
                                   tree + "committer B 5 +0000\n\n", tree + "committer B <b> x +0000\n\n", tree + "committer B <b> 5",
                                   tree + "committer B <b> 123456789012 +0000\n\n"})
        QVERIFY2(!git::parseCommit(bad, &commit), bad.c_str());

    const std::string end = std::string(1, '\0') + id;
    QByteArrayList seen;
    const auto take = [&seen](const git::TreeEntry &entry) {
        seen << (entry.isFolder ? "/" : "") + bytes(entry.name) + ':' + QByteArray::number(entry.id.size());
    };
    // A link and another repository are left out
    QVERIFY(git::eachEntry("100644 a b" + end + "40000 c" + end + "120000 l" + end + "160000 m" + end + "100755 x" + end, take));
    QCOMPARE(seen, (QByteArrayList{"a b:20", "/c:20", "x:20"}));
    QVERIFY(git::eachEntry("", take));
    for (const std::string &bad : {std::string("100644"), std::string("100644 a"), "100644 a" + end.substr(0, 20), "100644" + end,
                                   "100644 a" + end + "x"})
        QVERIFY(!git::eachEntry(bad, take));
}

void TestOriginals::deltas()
{
    std::string out;
    const std::string base = "0123456789";
    // Bytes 2 to 5, new text, all
    QVERIFY(git::applyDelta(base, std::string("\x0A\x10\x91\x02\x04\x02xy\x90\x0A", 10), 100, &out));
    QCOMPARE(out, std::string("2345xy0123456789"));
    // No size: 64 KB
    const std::string large(70000, 'z'), changes = std::string("\xF0\xA2\x04\x80\x80\x04\x80", 7);
    QVERIFY(git::applyDelta(large, changes, 70000, &out));
    QCOMPARE(out, large.substr(0, 0x10000));
    QVERIFY(git::applyDelta("", std::string("\0\0", 2), 100, &out) && out.empty());
    for (const QByteArray &text : {QByteArray("0123"), QByteArray("x"), QByteArray(), QByteArray("0123456789").repeated(50)}) {
        QVERIFY(git::applyDelta(base, FakeGit::delta(bytes(base), text).toStdString(), 1000, &out));
        QCOMPARE(bytes(out), text);
    }
}

void TestOriginals::deltasRefused()
{
    std::string out;
    const std::string base = "0123456789";
    for (const std::string &bad : {
             std::string(), std::string("\x0A"),              // no sizes
             std::string("\x0B\x01\x90\x01"),                 // another base
             std::string("\x0A\x04\x90\x0B"),                 // past its end
             std::string("\x0A\x04\x91\x0B\x01"),             // starts there
             std::string("\x0A\x04\x90\x03"),                 // too short
             std::string("\x0A\x02\x90\x04"),                 // too long
             std::string("\x0A\x02\x04xy"),                   // cut off
             std::string("\x0A\x02\x91\x01"),                 // the same
             std::string("\x0A\x01\0\x01x", 5),               // reserved
             std::string("\x0A\x65\x90\x0A"),                 // more than allowed
             std::string("\x0A\xFF\xFF\xFF\xFF\x7F\x90\x0A"), // huge
             std::string("\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF"),
         })
        QVERIFY2(!git::applyDelta(base, bad, 100, &out), QByteArray::fromStdString(bad).toHex());
}

namespace {

// Types and contents; damaged: ends with "bad"
QByteArrayList objectsOf(const QByteArray &answer, qsizetype piece, std::size_t most = 5000)
{
    QByteArrayList seen;
    osc::Inflate inflate;
    git::Answer reader(&inflate, most, [&seen](git::Answer::Object *object) {
        seen << QByteArray::number(int(object->type)) + ':' + bytes(object->content);
        return object->content != "stop";
    });
    bool good = true;
    for (qsizetype at = 0; at < answer.size() && good; at += piece) {
        const QByteArray part = answer.mid(at, piece);
        good = reader.feed(part.constData(), std::size_t(part.size()));
    }
    if (!good || !reader.isComplete())
        seen << "bad";
    return seen;
}

} // namespace

void TestOriginals::answers()
{
    const QByteArray base(20, 'b'), long1 = QByteArray("0123456789").repeated(400);
    const QByteArray pack = FakeGit::packHead(4) + FakeGit::objectHead(FakeGit::Blob, 3) + FakeGit::zlib("abc")
                            + FakeGit::objectHead(FakeGit::Tree, 0) + FakeGit::zlib("") + FakeGit::objectHead(FakeGit::Delta, 2) + base
                            + FakeGit::zlib("de") + FakeGit::objectHead(FakeGit::Blob, 4000) + FakeGit::zlib(long1) + QByteArray(20, 's');
    const QByteArrayList all{"3:abc", "2:", "7:de", "3:" + long1};
    FakeGit server;
    for (const int band : {1, 3, 1000}) {
        server.piece = band;
        const QByteArray start = FakeGit::packet("shallow-info\n") + FakeGit::packet("shallow 12") + "0001000dpackfile\n";
        for (const qsizetype piece : {1, 2, 13, 100000})
            QCOMPARE(objectsOf(start + server.sideBand(pack) + "0000", piece), all);
    }
    QCOMPARE(objectsOf("000dpackfile\n" + server.sideBand(FakeGit::packHead(0)) + "0000", 5), QByteArrayList());
}

void TestOriginals::answersRefused()
{
    const FakeGit server;
    const auto answer = [&server](const QByteArray &pack) { return "000dpackfile\n" + server.sideBand(pack) + "0000"; };
    const QByteArray one = FakeGit::packHead(1), blob = FakeGit::objectHead(FakeGit::Blob, 3), abc = FakeGit::zlib("abc");
    QCOMPARE(objectsOf(answer(one + blob + abc), 9), QByteArrayList{"3:abc"});
    for (const QByteArray &bad : {
             QByteArray(), QByteArray("0000"), QByteArray("zzzz"), QByteArray("000dpackfile\n"),
             FakeGit::packet("ERR upload-pack: not our ref"),
             QByteArray("000dpackfile\n") + FakeGit::packet("\x03" "error") + "0000",      // told by the server
             QByteArray("000dpackfile\n") + FakeGit::packet("\x07" "x") + "0000",          // unknown band
             answer(one),                                                                  // nothing follows
             answer("JACK" + one.sliced(4) + blob + abc),
             answer(one + blob + abc.chopped(1)),
             answer(one + blob + "\x78\x9C\xFF\xFF\xFF\xFF"),                              // no zlib
             answer(one + FakeGit::objectHead(FakeGit::Blob, 2) + abc),                    // longer than told
             answer(one + FakeGit::objectHead(FakeGit::Blob, 5001) + abc),                 // over the limit
             answer(one + FakeGit::objectHead(FakeGit::Blob, ~quint64(0)) + abc),
             answer(one + QByteArray(30, '\xFF') + abc),
             answer(one + FakeGit::objectHead(4, 3) + abc), answer(one + FakeGit::objectHead(6, 3) + abc),
             answer(one + FakeGit::objectHead(0, 3) + abc),
         })
        QCOMPARE(objectsOf(bad, 9), QByteArrayList{"bad"});
    // Shorter than told; one of several refused
    QCOMPARE(objectsOf(answer(one + FakeGit::objectHead(FakeGit::Blob, 4) + abc), 9), QByteArrayList{"bad"});
    QCOMPARE(objectsOf(answer(FakeGit::packHead(2) + FakeGit::objectHead(FakeGit::Blob, 4) + FakeGit::zlib("stop") + blob + abc), 9),
             (QByteArrayList{"3:stop", "bad"}));
}

// Streams one after another, as in a pack
void TestOriginals::unpacks()
{
    using Format = osc::Unpacker::Format;
    QByteArray noise(70000, '\0');
    for (char &c : noise)
        c = char(QRandomGenerator::global()->bounded(256));
    const auto gzipOf = [](const QByteArray &text) { // of the same stream
        return QByteArray("\x1F\x8B\x08\0\0\0\0\0\0\x03", 10) + FakeGit::zlib(text).sliced(2).chopped(4) + QByteArray(8, '\0');
    };
    const QByteArrayList texts{"", "x", QByteArray(50000, 'y'), noise, "end"};
    osc::Inflate inflate;
    for (const Format format : {Format::Zlib, Format::Gzip}) {
        QByteArray all;
        for (const QByteArray &text : texts)
            all += format == Format::Zlib ? FakeGit::zlib(text) : gzipOf(text);
        for (const qsizetype piece : {qsizetype(1), qsizetype(777), all.size()}) {
            qsizetype at = 0;
            for (const QByteArray &text : texts) {
                QByteArray out;
                inflate.start(format, [&out](const char *data, std::size_t size) {
                    out.append(data, qsizetype(size));
                    return true;
                });
                QCOMPARE(inflate.isComplete(), false);
                while (!inflate.isComplete()) {
                    QVERIFY(at < all.size());
                    const qsizetype size = std::min(piece, all.size() - at);
                    QVERIFY(inflate.feed(all.constData() + at, std::size_t(size)));
                    QVERIFY(inflate.isComplete() || inflate.used() == std::size_t(size));
                    at += qsizetype(inflate.used());
                }
                QCOMPARE(out, text);
                QVERIFY(inflate.feed("more", 4) && inflate.used() == 0);
            }
            QCOMPARE(at, all.size());
        }
        // The other format; usable again afterwards
        const QByteArray wrong = format == Format::Zlib ? gzipOf("x") : FakeGit::zlib("x");
        inflate.start(format, [](const char *, std::size_t) { return true; });
        QVERIFY(!inflate.feed(wrong.constData(), std::size_t(wrong.size())) && !inflate.isComplete());
        QVERIFY(!inflate.feed(all.constData(), std::size_t(all.size())));
    }
}

// ---- Loading

void TestOriginals::names()
{
    for (const Kind kind : database::Kinds) {
        QVERIFY(database::isDataFile(originals::dataName(kind)) && database::isDataFile(originals::indexName(kind)));
        QCOMPARE(bytes(originals::dataName(kind)), QByteArray("originals/") + database::name(kind) + ".data");
    }
    QCOMPARE(originals::repository(Kind::OpenSpool), "Donkie/SpoolmanDB");
    QCOMPARE(originals::repository(Kind::OpenPrintTag), "OpenPrintTag/openprinttag-database");
    QCOMPARE(originals::repository(Kind::TigerTag), "TigerTag-Project/TigerTag-RFID-Guide");
    QCOMPARE(originals::repository(Kind::Bambu), "queengooborg/Bambu-Lab-RFID-Library");
    QVERIFY(originals::isBefore("a/b", "a b") && !originals::isBefore("a b", "a/b"));
    QVERIFY(originals::isBefore("a", "a/b") && !originals::isBefore("a", "a"));
}

void TestOriginals::loads()
{
    QFETCH(Kind, kind);
    Web web(kind);
    web.steady = true;
    Card card;
    const Run run = web.run(&card);
    QCOMPARE(run.last.kind, Next::Kind::Finished);
    QCOMPARE(run.last.done, run.last.total);
    QVERIFY(run.changed);
    QCOMPARE(run.date, std::string("2026-01-02T03:04:05Z"));
    COMPARE_ALL(card, web);
    QCOMPARE(found(card, kind).date, run.date);
    QCOMPARE(card.files.size(), 2);
    const bool hasArchive = kind == Kind::OpenSpool || kind == Kind::OpenPrintTag;
    QCOMPARE(run.archives, hasArchive ? 1 : 0);
    QCOMPARE(run.singles, kind == Kind::TigerTag ? 8 : 0);
    QVERIFY(!hasArchive || run.requests == 1);
    // As sent, byte for byte
    if (kind == Kind::TigerTag)
        QVERIFY(card.data(kind).size() < 2000);
    // A server that packs nothing
    web.packed = false;
    Card plain;
    QCOMPARE(web.run(&plain).last.kind, Next::Kind::Finished);
    COMPARE_ALL(plain, web);
}

void TestOriginals::nothingNew()
{
    QFETCH(Kind, kind);
    Web web(kind);
    Card card;
    web.run(&card);
    const auto before = card.files;
    card.written = 0;
    Run run = web.run(&card);
    QCOMPARE(run.last.kind, Next::Kind::Finished);
    QVERIFY(!run.changed && run.requests == 1 && card.written == 0);
    QCOMPARE(run.date, std::string("2026-01-02T03:04:05Z"));
    // Only other files changed
    web.project.files["README.md"] = "New";
    web.project.time += 60;
    web.project.asked.clear();
    run = web.run(&card);
    QCOMPARE(run.last.kind, Next::Kind::Finished);
    QVERIFY(!run.changed && web.project.asked.isEmpty() && run.archives == 0);
    QCOMPARE(card.files, before);
}

void TestOriginals::updates()
{
    QFETCH(Kind, kind);
    Web web(kind);
    Card card;
    web.run(&card);
    const QList<QByteArray> paths = wanted(kind, web.project.files).keys();
    // One changed, gone, moved and added
    const QByteArray old = web.project.files.value(paths[0]);
    QByteArray other = old;
    other.replace(4, 4, "4444");
    web.project.files[paths[0]] = other;
    web.project.files.remove(paths[1]);
    const QByteArray moved = QByteArray(paths[2]).insert(paths[2].lastIndexOf('/') + 1, 'z');
    web.project.files[moved] = web.project.files.take(paths[2]);
    const QByteArray added = QByteArray(paths[3]).insert(paths[3].lastIndexOf('/') + 1, "new ");
    QByteArray fresh = web.project.files.value(paths[3]);
    fresh.replace(4, 4, "5555");
    web.project.files[added] = fresh;
    web.project.time += 3600;
    web.project.asked.clear();
    const QByteArray data = card.data(kind);
    Run run = web.run(&card);
    QCOMPARE(run.last.kind, Next::Kind::Finished);
    QVERIFY(run.changed);
    QCOMPARE(run.date, std::string("2026-01-02T04:04:05Z"));
    COMPARE_ALL(card, web);
    // Only the two new contents are added
    QCOMPARE(run.archives, 0);
    if (kind == Kind::TigerTag) {
        QCOMPARE(run.singles, 2);
    } else {
        QCOMPARE(QSet<QByteArray>(web.project.asked.begin(), web.project.asked.end()),
                 (QSet<QByteArray>{FakeGit::idOf(FakeGit::Blob, other), FakeGit::idOf(FakeGit::Blob, fresh)}));
        QCOMPARE(card.data(kind).size(), data.size() + other.size() + fresh.size());
    }
    QVERIFY(card.data(kind).startsWith(data));
    // The old content again: still in the file
    web.project.files[paths[0]] = old;
    web.project.time += 3600;
    run = web.run(&card);
    QCOMPARE(run.last.kind, Next::Kind::Finished);
    COMPARE_ALL(card, web);
}

// Deltas, other orders, one missing at first
void TestOriginals::otherServerOrders()
{
    QFETCH(Kind, kind);
    for (int way = 0; way < 8; ++way) {
        Web web(kind);
        web.project.blobDeltas = way & 1;
        web.project.treeDeltas = way & 2;
        web.project.reversed = way & 4;
        web.piece = way ? 11 : 100000;
        Card card;
        QCOMPARE(web.run(&card).last.kind, Next::Kind::Finished);
        COMPARE_ALL(card, web);
        for (const QByteArray &path : wanted(kind, web.project.files).keys().first(3))
            web.project.files[path].replace(5, 3, "new");
        QCOMPARE(web.run(&card).last.kind, Next::Kind::Finished);
        COMPARE_ALL(card, web);
    }
}

// The list of the firmware may be newer
void TestOriginals::onlyIfNewer()
{
    QFETCH(Kind, kind);
    for (const char *have : {"2026-01-02T03:04:05Z", "2026-02-01T00:00:00Z"}) {
        Web web(kind);
        web.have = have;
        Card card;
        const Run run = web.run(&card);
        QCOMPARE(run.last.kind, Next::Kind::Finished);
        QVERIFY(!run.changed && run.singles == 0);
        QCOMPARE(run.date, std::string(have));
        QVERIFY(card.files.isEmpty());
    }
    Web web(kind);
    web.have = "2026-01-02T03:04:04Z";
    Card card;
    QVERIFY(web.run(&card).changed);
    COMPARE_ALL(card, web);
}

void TestOriginals::interrupted()
{
    QFETCH(Kind, kind);
    Web web(kind);
    Card whole;
    const qsizetype all = web.run(&whole).got;
    const Contents files = wanted(kind, web.project.files);
    const bool hasArchive = kind == Kind::OpenSpool || kind == Kind::OpenPrintTag;
    int parts = 0;
    for (qsizetype cut = 0; cut < all; cut += all / 60 + 1) {
        web.piece = 40;
        web.cutAfter = cut;
        web.project.asked.clear();
        Card card;
        const Run first = web.run(&card);
        QCOMPARE(first.last.code, std::string("cut"));
        const Found part = found(card, kind);
        // The archive leaves nothing
        QVERIFY(!hasArchive || card.files.isEmpty());
        if (part.isOpen) {
            ++parts;
            QVERIFY(!part.isComplete && part.isGood && !part.files.isEmpty() && part.files.size() <= files.size());
            QCOMPARE(part.date, std::string("1970-01-01T00:00:00Z"));
            for (auto it = part.files.begin(); it != part.files.end(); ++it)
                QCOMPARE(it.value(), files.value(it.key()));
        }
        const QByteArray data = card.data(kind);
        web.cutAfter = -1;
        web.project.asked.clear();
        const Run second = web.run(&card);
        QCOMPARE(second.last.kind, Next::Kind::Finished);
        QCOMPARE(second.date, std::string("2026-01-02T03:04:05Z"));
        COMPARE_ALL(card, web);
        // Nothing twice
        QVERIFY(card.data(kind).startsWith(data));
        for (const QByteArray &content : std::as_const(part.files))
            QVERIFY(!web.project.asked.contains(FakeGit::idOf(FakeGit::Blob, content)));
        if (kind == Kind::TigerTag)
            QCOMPARE(second.singles, 8 - part.files.size());
    }
    QVERIFY(hasArchive || parts > 10);
}

// Old contents stay until new ones are there
void TestOriginals::interruptedUpdate()
{
    QFETCH(Kind, kind);
    Web web(kind);
    Card old;
    web.run(&old);
    const Contents before = wanted(kind, web.project.files);
    const QList<QByteArray> paths = before.keys();
    for (int i = 0; i < (kind == Kind::OpenSpool ? 2 : 3); ++i) // more: the archive
        web.project.files[paths[i]].replace(8, 3, "new");
    web.project.time += 3600;
    const Contents after = wanted(kind, web.project.files);
    Card whole = old;
    const qsizetype all = web.run(&whole).got;
    COMPARE_ALL(whole, web);
    bool wasMixed = false;
    for (const bool moreCame : {false, true}) {
        for (qsizetype cut = 0; cut < all; cut += all / 60 + 1) {
            Web now = web;
            now.piece = 20;
            now.cutAfter = cut;
            Card card = old;
            QCOMPARE(now.run(&card).last.code, std::string("cut"));
            const Found part = found(card, kind);
            QVERIFY(part.isOpen && part.isGood);
            QCOMPARE(part.date, std::string("2026-01-02T03:04:05Z")); // still the old one
            QCOMPARE(part.files.size(), before.size());
            for (auto it = part.files.begin(); it != part.files.end(); ++it)
                QVERIFY(it.value() == before.value(it.key()) || it.value() == after.value(it.key()));
            wasMixed = wasMixed || (part.files != before && part.files != after);
            QCOMPARE(part.isComplete, part.files == before);
            now.cutAfter = -1;
            if (moreCame) { // another commit meanwhile
                now.project.files[paths[0]].replace(12, 3, "yet");
                now.project.time += 3600;
            }
            QCOMPARE(now.run(&card).last.kind, Next::Kind::Finished);
            COMPARE_ALL(card, now);
        }
    }
    QVERIFY(wasMixed);
}

// Mostly replaced contents: a new data file
void TestOriginals::startsAgain()
{
    QFETCH(Kind, kind);
    Web web(kind);
    Card card;
    web.run(&card);
    const QByteArray path = wanted(kind, web.project.files).firstKey();
    int fresh = 0;
    for (int i = 0; i < 150 && fresh < 2; ++i) {
        web.project.files[path].replace(8, 4, QByteArray::number(1000 + i));
        web.project.time += 60;
        web.id = char('b' + i);
        const Contents before = found(card, kind).files;
        const QByteArray old = card.data(kind);
        Card cut = card;
        const Run run = web.run(&card);
        QCOMPARE(run.last.kind, Next::Kind::Finished);
        COMPARE_ALL(card, web);
        QVERIFY(card.data(kind).size() < 3 * old.first(old.size()).size());
        if (card.data(kind).startsWith(old))
            continue;
        ++fresh;
        QVERIFY(card.data(kind).size() < old.size());
        // Interrupted, the old files stay
        for (qsizetype at = 0; at < run.got; at += run.got / 20 + 1) {
            web.cutAfter = at;
            QCOMPARE(web.run(&cut).last.code, std::string("cut"));
            QCOMPARE(found(cut, kind).files, before);
            QCOMPARE(cut.data(kind), old);
        }
        web.cutAfter = -1;
        QCOMPARE(web.run(&cut).last.kind, Next::Kind::Finished);
        COMPARE_ALL(cut, web);
    }
    QCOMPARE(fresh, 2);
}

// ---- Damaged and hostile

void TestOriginals::damagedIndex()
{
    QFETCH(Kind, kind);
    Web web(kind);
    Card good;
    web.run(&good);
    Web same = web, other = web;
    other.project.files[wanted(kind, web.project.files).lastKey()].replace(8, 3, "new");
    other.project.time += 60;
    const auto check = [&](const Card &damaged) {
        found(damaged, kind); // no crash
        for (Web *now : {&same, &other}) {
            now->id = 'b';
            Card card = damaged;
            const Run run = now->run(&card);
            QCOMPARE(run.last.kind, Next::Kind::Finished);
            COMPARE_ALL(card, *now);
        }
    };
    const qsizetype size = good.index(kind).size();
    for (qsizetype at = 0; at < size; at += size / 250 + 1) {
        Card card = good;
        card.index(kind)[at] = char(card.index(kind)[at] ^ (1 << at % 8));
        check(card);
        if (QTest::currentTestFailed())
            qFatal("byte %d", int(at));
    }
    for (const qsizetype left : {qsizetype(0), qsizetype(1), qsizetype(91), qsizetype(92), size / 2, size - 1}) {
        Card card = good;
        card.index(kind).truncate(left);
        check(card);
    }
    // Another data file, a short one, none
    Card card = good;
    card.data(kind)[10] = 'x';
    QVERIFY(!found(card, kind).isOpen);
    check(card);
    card = good;
    card.data(kind).chop(1);
    QVERIFY(!found(card, kind).isOpen);
    check(card);
    card = good;
    card.files.remove(bytes(originals::dataName(kind)));
    QVERIFY(!found(card, kind).isOpen);
    check(card);
}

void TestOriginals::damagedAnswers()
{
    QFETCH(Kind, kind);
    Web web(kind);
    Card old;
    web.run(&old);
    const Contents before = wanted(kind, web.project.files);
    web.project.files[before.firstKey()].replace(8, 3, "new");
    web.project.files[before.lastKey()].replace(8, 3, "new");
    web.project.time += 60;
    const Contents after = wanted(kind, web.project.files);
    // One answer is spoilt, all others are right
    for (int number = 1; number < 6; ++number) {
        for (int way = 0; way < 40; ++way) {
            Web now = web;
            int count = 0;
            now.spoil = [&](QByteArray *answer) {
                if (++count != number || answer->isEmpty())
                    return;
                const qsizetype at = answer->size() * way / 40;
                if (way % 4 == 0)
                    answer->truncate(at);
                else if (way % 4 == 1)
                    answer->insert(at, "0000");
                else
                    (*answer)[at] = char((*answer)[at] ^ (way % 4 == 2 ? 1 : 0x80));
            };
            Card card = old;
            const Run run = now.run(&card);
            QVERIFY(run.last.kind == Next::Kind::Finished || run.last.code == "bad_reply");
            const Found is = found(card, kind);
            QVERIFY(is.isOpen && is.isGood && is.files.size() == before.size());
            for (auto it = is.files.begin(); it != is.files.end(); ++it)
                QVERIFY(it.value() == before.value(it.key()) || it.value() == after.value(it.key()));
            if (run.last.kind == Next::Kind::Finished)
                QCOMPARE(is.files, after);
            now.spoil = nullptr;
            QCOMPARE(now.run(&card).last.kind, Next::Kind::Finished);
            COMPARE_ALL(card, now);
        }
    }
    // A content the server never sends
    web.project.lost = FakeGit::idOf(FakeGit::Blob, after.first());
    Card card = old;
    if (kind != Kind::TigerTag)
        QCOMPARE(web.run(&card).last.code, std::string("bad_reply"));
    // Another layout: replaces nothing
    web.project.files = {{"other/file.json", "{}"}};
    card = old;
    const Run run = web.run(&card);
    QCOMPARE(run.last.code, std::string("bad_reply"));
    QCOMPARE(card.files, old.files);
}

// Few objects, billions of paths
void TestOriginals::hostileTrees()
{
    const auto entry = [](const char *name, const QByteArray &id) { return "40000 " + QByteArray(name) + '\0' + QByteArray::fromHex(id); };
    QByteArrayList trees{QByteArray("100644 a-dump.bin\0", 18) + QByteArray(20, 'i')};
    for (int i = 0; i < 40; ++i) {
        const QByteArray id = FakeGit::idOf(FakeGit::Tree, trees.last());
        trees << entry("a", id) + entry("b", id);
    }
    const QByteArray commit = "tree " + FakeGit::idOf(FakeGit::Tree, trees.last()) + "\ncommitter A <a> 1767323045 +0000\n\n";
    QByteArray pack = FakeGit::packHead(quint32(trees.size() + 1)) + FakeGit::objectHead(FakeGit::Commit, quint64(commit.size())) + FakeGit::zlib(commit);
    for (const QByteArray &tree : std::as_const(trees))
        pack += FakeGit::objectHead(FakeGit::Tree, quint64(tree.size())) + FakeGit::zlib(tree);
    const QByteArray answer = "000dpackfile\n" + FakeGit().sideBand(pack) + "0000";
    Card card;
    const auto loader = database::makeOriginalsLoader(Kind::Bambu, card.store(), std::make_unique<osc::Inflate>(), {}, std::string(16, 'a'));
    Next next = loader->start();
    const QByteArray main = FakeGit::packet(FakeGit::idOf(FakeGit::Commit, commit) + " refs/heads/main\n");
    QVERIFY(loader->data(main.constData(), std::size_t(main.size())));
    next = loader->fetched();
    QCOMPARE(next.kind, Next::Kind::Fetch);
    QVERIFY(loader->data(answer.constData(), std::size_t(answer.size())));
    next = loader->fetched();
    QCOMPARE(next.code, std::string("no_memory"));
    loader->keep();
    QVERIFY(card.files.isEmpty());

    // Names that lead elsewhere are left out
    Web web(Kind::Bambu);
    const Contents files = wanted(web.kind, web.project.files);
    for (const char *path : {"PLA/../x/y/a-dump.bin", "PLA/./x/y/a-dump.bin", "PLA/x/y/z/.a-dump.bin", ".git/x/y/z/a-dump.bin",
                             "PLA/x/y\n/z/a-dump.bin"})
        web.project.files.insert(path, dump("0E020304"));
    QCOMPARE(web.run(&card).last.kind, Next::Kind::Finished);
    QCOMPARE(found(card, web.kind).files, files);
}

void TestOriginals::hostileSizes()
{
    // More than an answer about the branch
    Card card;
    auto loader = database::makeOriginalsLoader(Kind::Bambu, card.store(), std::make_unique<osc::Inflate>(), {}, std::string(16, 'a'));
    loader->start();
    const std::string much(40000, '0');
    QVERIFY(loader->data(much.data(), much.size()));
    QVERIFY(!loader->data(much.data(), much.size()));
    QCOMPARE(loader->fetched().code, std::string("bad_reply"));
    QCOMPARE(loader->fetched().kind, Next::Kind::Failed); // ended

    // A size that is wrong; no end
    Web web(Kind::TigerTag);
    web.spoil = [](QByteArray *answer) {
        if (answer->startsWith("\x1F\x8B"))
            answer->replace(answer->size() - 4, 4, "\xFF\xFF\xFF\xFF");
    };
    QCOMPARE(web.run(&card).last.code, std::string("bad_reply"));
    web.spoil = [](QByteArray *answer) {
        if (answer->startsWith("\x1F\x8B"))
            *answer = QByteArray(5 * 1024 * 1024, 'x');
    };
    QCOMPARE(web.run(&card).last.code, std::string("bad_reply"));
    QVERIFY(card.files.isEmpty());

    // A content over the limit
    web = Web(Kind::Bambu);
    web.project.files.insert("PLA/Basic/Red/z/z-dump.bin", QByteArray(600 * 1024, 'x'));
    Run run = web.run(&card);
    QCOMPARE(run.last.code, std::string("bad_reply"));
    QVERIFY(run.requests < 20);
}

// Whatever cannot be written: the old files stay
void TestOriginals::notSaved()
{
    QFETCH(Kind, kind);
    Web web(kind);
    Card old;
    web.run(&old);
    const Contents before = wanted(kind, web.project.files);
    web.project.files[before.firstKey()].replace(8, 3, "new");
    web.project.time += 60;
    for (const bool isFirst : {true, false}) {
        for (int at = 0;; ++at) {
            QVERIFY(at < 200);
            Card card = isFirst ? Card() : old;
            card.failAt = at;
            const Run run = web.run(&card);
            if (run.last.kind == Next::Kind::Finished)
                break;
            QCOMPARE(run.last.code, std::string("save_failed"));
            QVERIFY(!run.last.message.isEmpty());
            if (!isFirst)
                QCOMPARE(found(card, kind).files, before);
            card.failAt = -1;
            QCOMPARE(web.run(&card).last.kind, Next::Kind::Finished);
            COMPARE_ALL(card, web);
        }
    }
}

// ---- Only a certain commit

void TestOriginals::pinned()
{
    QFETCH(Kind, kind);
    Web web(kind);
    web.steady = true;
    web.pin = web.project.commit().toStdString();
    // The branch went on; no date counts
    for (const QByteArray &path : wanted(kind, web.project.files).keys())
        web.project.files[path].replace(8, 3, "new");
    web.project.time += 3600;
    web.have = "2026-02-01T00:00:00Z";
    Card card;
    Run run = web.run(&card);
    QCOMPARE(run.last.kind, Next::Kind::Finished);
    QCOMPARE(run.last.done, run.last.total);
    QVERIFY(run.changed);
    QCOMPARE(run.date, std::string("2026-01-02T03:04:05Z"));
    QCOMPARE(run.singles, kind == Kind::TigerTag ? 8 : 0);
    COMPARE_PINNED(card, web);
    // Again: no request
    const auto before = card.files;
    card.written = 0;
    run = web.run(&card);
    QCOMPARE(run.last.kind, Next::Kind::Finished);
    QVERIFY(!run.changed && run.requests == 0 && card.written == 0);
    QCOMPARE(run.date, std::string("2026-01-02T03:04:05Z"));
    QCOMPARE(card.files, before);
    // A damaged index: all again
    card.index(kind)[originals::IndexHead::Size + 9] ^= 1;
    web.id = 'b';
    QCOMPARE(web.run(&card).last.kind, Next::Kind::Finished);
    COMPARE_PINNED(card, web);
    // Without it the newest one, as an update
    Web newest = web;
    newest.pin.clear();
    newest.have.clear();
    Card updated = card;
    QCOMPARE(newest.run(&updated).last.kind, Next::Kind::Finished);
    COMPARE_ALL(updated, newest);
    // Moved there: all replaced, a new data file
    web.pin = web.project.commit().toStdString();
    web.id = 'c';
    QCOMPARE(web.run(&card).last.kind, Next::Kind::Finished);
    COMPARE_PINNED(card, web);
    QVERIFY(card.data(kind).startsWith(bytes(originals::DataHead::text(std::string(16, 'c')))));
}

void TestOriginals::pinnedMoves()
{
    QFETCH(Kind, kind);
    Web web(kind);
    for (int i = 0; kind == Kind::OpenSpool && i < 4; ++i) // enough stay
        web.project.files.insert("filaments/more" + QByteArray::number(i) + ".json", QByteArray::number(i).repeated(900));
    const std::string older = web.project.commit().toStdString();
    const QList<QByteArray> paths = wanted(kind, web.project.files).keys();
    const QByteArray old = web.project.files.value(paths[0]);
    web.project.files[paths[0]].replace(8, 3, "new");
    web.project.files.remove(paths[1]);
    const QByteArray fresh = web.project.files.value(paths[0]);
    web.project.time += 3600;
    const std::string newer = web.project.commit().toStdString();
    Card card;
    for (const std::string &pin : {older, newer, older}) {
        const bool isFirst = card.files.isEmpty();
        web.pin = pin;
        web.project.asked.clear();
        Run run = web.run(&card);
        QCOMPARE(run.last.kind, Next::Kind::Finished);
        QVERIFY(run.changed);
        QCOMPARE(run.date, std::string(pin == older ? "2026-01-02T03:04:05Z" : "2026-01-02T04:04:05Z"));
        COMPARE_PINNED(card, web);
        QCOMPARE(found(card, kind).date, run.date);
        // Only what the other one lacks
        const QByteArray lacks = FakeGit::idOf(FakeGit::Blob, pin == older ? old : fresh);
        if (!isFirst && kind == Kind::TigerTag)
            QCOMPARE(run.singles, pin == older ? 2 : 1);
        else if (!isFirst)
            QVERIFY(web.project.asked.contains(lacks) && web.project.asked.size() <= 2);
        run = web.run(&card);
        QVERIFY(run.last.kind == Next::Kind::Finished && !run.changed && run.requests == 0);
    }
}

// Nothing of the database changed: only the index
void TestOriginals::pinnedOtherFiles()
{
    QFETCH(Kind, kind);
    Web web(kind);
    const std::string older = web.project.commit().toStdString();
    web.project.files["README.md"] = "New";
    web.project.time += 3600;
    const std::string newer = web.project.commit().toStdString();
    Card card;
    web.pin = older;
    web.run(&card);
    const QByteArray data = card.data(kind);
    for (const std::string &pin : {newer, older}) {
        const Card before = card;
        web.pin = pin;
        web.project.asked.clear();
        Run run = web.run(&card);
        QCOMPARE(run.last.kind, Next::Kind::Finished);
        QCOMPARE(run.date, std::string(pin == older ? "2026-01-02T03:04:05Z" : "2026-01-02T04:04:05Z"));
        QVERIFY(web.project.asked.isEmpty() && run.singles == 0);
        COMPARE_PINNED(card, web);
        QCOMPARE(found(card, kind).date, run.date);
        QCOMPARE(card.data(kind), data);
        run = web.run(&card);
        QVERIFY(run.last.kind == Next::Kind::Finished && !run.changed && run.requests == 0);
        // Index not written: the old one stays
        Card full = before;
        full.failAt = 1;
        QCOMPARE(web.run(&full).last.code, std::string("save_failed"));
        QCOMPARE(full.files, before.files);
    }
}

void TestOriginals::pinnedInterrupted()
{
    QFETCH(Kind, kind);
    Web web(kind);
    const std::string older = web.project.commit().toStdString();
    const Contents files = wanted(kind, web.project.files);
    web.project.files[files.firstKey()].replace(8, 3, "new");
    web.project.time += 3600;
    const std::string newer = web.project.commit().toStdString();
    web.pin = older;
    Card whole;
    const qsizetype all = web.run(&whole).got;
    int parts = 0;
    for (const std::string &then : {older, newer}) {
        for (qsizetype cut = 0; cut < all; cut += all / 60 + 1) {
            web.pin = older;
            web.piece = 40;
            web.cutAfter = cut;
            Card card;
            QCOMPARE(web.run(&card).last.code, std::string("cut"));
            const Found part = found(card, kind);
            if (part.isOpen) {
                ++parts;
                QVERIFY(!part.isComplete && part.isGood && !part.files.isEmpty());
                QCOMPARE(part.date, std::string("1970-01-01T00:00:00Z"));
                for (auto it = part.files.begin(); it != part.files.end(); ++it)
                    QCOMPARE(it.value(), files.value(it.key()));
            }
            const QByteArray data = card.data(kind);
            web.pin = then;
            web.cutAfter = -1;
            web.project.asked.clear();
            Run run = web.run(&card);
            QCOMPARE(run.last.kind, Next::Kind::Finished);
            QCOMPARE(run.date, std::string(then == older ? "2026-01-02T03:04:05Z" : "2026-01-02T04:04:05Z"));
            COMPARE_PINNED(card, web);
            if (then == older) { // nothing twice
                QVERIFY(card.data(kind).startsWith(data));
                for (const QByteArray &content : std::as_const(part.files))
                    QVERIFY(!web.project.asked.contains(FakeGit::idOf(FakeGit::Blob, content)));
            }
            run = web.run(&card);
            QVERIFY(run.last.kind == Next::Kind::Finished && !run.changed && run.requests == 0);
        }
    }
    QVERIFY2(parts > 10, QByteArray::number(parts));
}

void TestOriginals::pinnedRefused()
{
    QFETCH(Kind, kind);
    Web web(kind);
    Card old;
    web.run(&old);
    const std::string good = web.project.commit().toStdString();
    for (const Card &before : {Card(), old}) {
        for (const std::string &pin : {std::string("main"), std::string(" "), good.substr(1), good + "0", good + "00", good.substr(1) + "g",
                                       good.substr(1) + " ", std::string(40, '-'), good.substr(0, 20)}) {
            web.pin = pin;
            Card card = before;
            const Run run = web.run(&card);
            QCOMPARE(run.last.code, std::string("bad_reply"));
            QVERIFY(!run.last.message.isEmpty() && run.requests == 0 && !run.changed);
            QCOMPARE(card.files, before.files);
        }
        // One the server does not know
        web.pin = std::string(40, '1');
        Card card = before;
        const Run run = web.run(&card);
        QCOMPARE(run.last.code, std::string("bad_reply"));
        QCOMPARE(run.requests, 1);
        QCOMPARE(card.files, before.files);
    }
}

// Each content is checked, without the archive, too
void TestOriginals::pinnedDamaged()
{
    QFETCH(Kind, kind);
    Web web(kind);
    web.pin = web.project.commit().toStdString();
    const Contents files = wanted(kind, web.project.files);
    const QByteArray content = files.last();
    web.project.wrong = FakeGit::idOf(FakeGit::Blob, content);
    if (kind == Kind::TigerTag) {
        web.packed = false;
        web.spoil = [&content](QByteArray *answer) {
            if (*answer == content)
                answer->replace(0, 1, "?");
        };
    }
    Card card;
    QCOMPARE(web.run(&card).last.code, std::string("bad_reply"));
    const Found part = found(card, kind);
    QVERIFY(part.isOpen && !part.isComplete && part.isGood);
    QVERIFY(!part.files.isEmpty() && !part.files.contains(files.lastKey()));
    for (auto it = part.files.begin(); it != part.files.end(); ++it)
        QCOMPARE(it.value(), files.value(it.key()));
    web.project.wrong.clear();
    web.spoil = nullptr;
    QCOMPARE(web.run(&card).last.kind, Next::Kind::Finished);
    COMPARE_PINNED(card, web);
    // Any byte of any answer
    for (int number = 1; number < 4; ++number) {
        for (int way = 0; way < 40; ++way) {
            Web now = web;
            int count = 0;
            now.spoil = [&](QByteArray *answer) {
                if (++count == number && !answer->isEmpty())
                    (*answer)[answer->size() * way / 40] ^= char(1 << way % 8);
            };
            Card damaged;
            const Run run = now.run(&damaged);
            QVERIFY(run.last.kind == Next::Kind::Finished || run.last.code == "bad_reply");
            const Found is = found(damaged, kind);
            for (auto it = is.files.begin(); it != is.files.end(); ++it)
                QCOMPARE(it.value(), files.value(it.key()));
            now.spoil = nullptr;
            QCOMPARE(now.run(&damaged).last.kind, Next::Kind::Finished);
            COMPARE_PINNED(damaged, now);
        }
    }
}

// ---- Details

// The caller may load several at once
void TestOriginals::fetchesAhead()
{
    Web web(Kind::TigerTag);
    Card card;
    const auto loader = database::makeOriginalsLoader(web.kind, card.store(), std::make_unique<osc::Inflate>(), {}, std::string(16, 'a'));
    QVERIFY(loader->ahead(3).empty());
    Next next = loader->start();
    QStringList urls, told;
    while (next.kind == Next::Kind::Fetch || next.kind == Next::Kind::Work) {
        const std::vector<Next> ahead = loader->ahead(2);
        if (next.asSent) {
            urls << QString::fromStdString(next.url);
            if (told.isEmpty())
                told << urls.first();
            QCOMPARE(told.value(urls.size() - 1), urls.last());
            QCOMPARE(ahead.size(), std::size_t(std::min<qsizetype>(2, 8 - urls.size())));
            for (std::size_t i = 0; i < ahead.size(); ++i) {
                QVERIFY(ahead[i].asSent && ahead[i].kind == Next::Kind::Fetch);
                if (told.size() == urls.size() + qsizetype(i))
                    told << QString::fromStdString(ahead[i].url);
            }
        } else {
            QVERIFY(ahead.empty());
        }
        if (next.kind == Next::Kind::Fetch) {
            const QByteArray answer = web.answer(next);
            QVERIFY(loader->data(answer.constData(), std::size_t(answer.size())));
        }
        next = loader->fetched();
    }
    QCOMPARE(next.kind, Next::Kind::Finished);
    QCOMPARE(told, urls);
    QVERIFY(urls.filter(u"id_c%20d.json"_s).size() == 1);
    COMPARE_ALL(card, web);
}

// Packs, too: two more, in this order
void TestOriginals::requestsAhead()
{
    Web web(Kind::Bambu);
    for (int i = 0; i < 4000; ++i) {
        const QByteArray uid = QByteArray::number(0x20000000 + i, 16).toUpper();
        web.project.files.insert("PLA/Basic/Green/" + uid + "/hf-mf-" + uid + "-dump.bin", dump(uid));
    }
    Card card;
    const auto loader = database::makeOriginalsLoader(web.kind, card.store(), std::make_unique<osc::Inflate>(), {}, std::string(16, 'a'));
    std::vector<std::string> asked, told;
    std::vector<std::size_t> counts;
    Next next = loader->start();
    while (next.kind == Next::Kind::Fetch || next.kind == Next::Kind::Work) {
        const std::vector<Next> ahead = loader->ahead(8);
        if (!ahead.empty() && told.empty())
            told.push_back(next.body);
        if (!told.empty() && next.kind == Next::Kind::Fetch) {
            asked.push_back(next.body);
            counts.push_back(ahead.size());
        }
        for (std::size_t i = 0; i < ahead.size(); ++i) {
            QCOMPARE(ahead[i].url, next.url);
            if (told.size() == asked.size() + i)
                told.push_back(ahead[i].body);
            QVERIFY(told.at(asked.size() + i) == ahead[i].body);
        }
        if (next.kind == Next::Kind::Fetch) {
            const QByteArray answer = web.answer(next);
            QVERIFY(loader->data(answer.constData(), std::size_t(answer.size())));
        }
        next = loader->fetched();
    }
    QCOMPARE(next.kind, Next::Kind::Finished);
    QCOMPARE(counts, (std::vector<std::size_t>{2, 2, 1, 0}));
    QVERIFY(told == asked);
    COMPARE_ALL(card, web);
}

// Contents larger than expected: fewer at once
void TestOriginals::largeRequests()
{
    Web web(Kind::OpenSpool);
    Card card;
    web.run(&card);
    for (int i = 0; i < 30; ++i) {
        const QByteArray name = QByteArray::number(i);
        web.project.files.insert("filaments/more" + name + ".json", name + QByteArray(180 * 1024, 'x') + name);
        web.project.files.insert("filaments/few" + name + ".json", "{}");
    }
    web.project.files.insert("filaments/old.json", "{}");
    for (int i = 0; i < 200; ++i)
        web.project.files.insert("filaments/same" + QByteArray::number(i) + ".json", web.project.files.value("filaments/alpha.json"));
    for (const bool deltas : {false, true}) {
        web.project.blobDeltas = deltas;
        Card now = card;
        const Run run = web.run(&now);
        QCOMPARE(run.last.kind, Next::Kind::Finished);
        QCOMPARE(run.archives, 0);
        QVERIFY(run.requests > 4 && run.requests < 15);
        COMPARE_ALL(now, web);
    }
}

// New files in most folders: the archive
void TestOriginals::manyFolders()
{
    Web web(Kind::OpenPrintTag);
    for (int folder = 0; folder < 80; ++folder) {
        for (int i = 0; i < 100; ++i)
            web.project.files.insert("data/materials/maker " + QByteArray::number(folder) + '/' + QByteArray::number(i).rightJustified(200, 'n') + ".yaml",
                                     "name: " + QByteArray::number(i) + '\n');
    }
    Card card;
    web.run(&card);
    COMPARE_ALL(card, web);
    for (const int folders : {1, 80}) {
        for (int folder = 0; folder < folders; ++folder)
            web.project.files["data/materials/maker " + QByteArray::number(folder) + "/new.yaml"] = "name: " + QByteArray::number(folders);
        web.project.time += 60;
        const Run run = web.run(&card);
        QCOMPARE(run.last.kind, Next::Kind::Finished);
        QCOMPARE(run.archives, folders == 1 ? 0 : 1);
        COMPARE_ALL(card, web);
    }
}

void TestOriginals::bambuUids()
{
    Web web(Kind::Bambu);
    Card card;
    web.run(&card);
    originals::Reader reader(web.kind, card.reader(), [] { return std::make_unique<osc::Inflate>(); });
    osc::bambu::Dump dump;
    QCOMPARE(reader.find("01020304", &dump), osc::bambu::Found::None); // not opened
    QVERIFY(reader.open());
    const auto contentOf = [&](const char *uid) {
        dump = {};
        return reader.find(uid, &dump) == osc::bambu::Found::Dump && dump.uid == uid ? bytes(dump.data) : QByteArray();
    };
    for (const char *uid : {"F1020304", "A1020304", "0B020304", "0C020304"})
        QCOMPARE(contentOf(uid), ::dump(uid));
    QCOMPARE(contentOf("01020304"), ::dump("01020304", 'x')); // of Red
    dump = {};
    QCOMPARE(reader.find("a1020304", &dump), osc::bambu::Found::Dump);
    QCOMPARE(bytes(dump.data), ::dump("A1020304"));
    QCOMPARE(dump.uid, std::string("A1020304"));
    for (const char *uid : {"00000001", "0D020304", "FFFFFFFF", "00000000", "", "0102", "0102030405060708", "nonsense"})
        QCOMPARE(reader.find(uid, &dump), osc::bambu::Found::None);
    // The first one gone: the other one counts
    web.project.files.remove("PLA/Basic/Red/01020304/hf-mf-01020304-dump.bin");
    QCOMPARE(web.run(&card).last.kind, Next::Kind::Finished);
    QVERIFY(reader.open());
    QCOMPARE(contentOf("01020304"), ::dump("01020304", 'y'));
    // Damaged contents are told
    card.data(web.kind).replace(::dump("F1020304"), ::dump("F1020305"));
    QCOMPARE(reader.find("F1020304", &dump), osc::bambu::Found::Kept);
}

void TestOriginals::reads()
{
    Web web(Kind::OpenPrintTag);
    for (int i = 100; i < 300; ++i)
        web.project.files.insert("data/materials/large/" + QByteArray::number(i) + ".yaml", QByteArray::number(i).repeated(300));
    Card card;
    web.run(&card);
    int parts = 0;
    qsizetype size = 0; // of the contents
    const originals::ReadPart read = card.reader();
    originals::Reader reader(web.kind,
                             [&](const std::string &name, std::size_t at, std::size_t count, osc::Bytes *out) {
                                 ++parts;
                                 size += name == originals::dataName(web.kind) ? qsizetype(count) : 0;
                                 return read(name, at, count, out);
                             },
                             [] { return std::make_unique<osc::Inflate>(); });
    QVERIFY(reader.open());
    // One folder: few parts, not all files
    QStringList names;
    const auto take = [&names](std::string_view name, std::string *) {
        names << QString::fromUtf8(bytes(name));
        return names.size() < 3;
    };
    QVERIFY(reader.each("data/materials/alpha one", take));
    QCOMPARE(names, (QStringList{u"m0.yaml"_s, u"m1.yaml"_s, u"m2.yaml"_s}));
    QVERIFY2(parts <= 9, QByteArray::number(parts));
    // Little for the first, few parts for all
    for (const int most : {1, 200}) {
        parts = 0;
        size = 0;
        int count = 0;
        QVERIFY(reader.each("data/materials/large", [&](std::string_view name, std::string *content) {
            return bytes(*content) == bytes(name).first(3).repeated(300) && ++count < most;
        }));
        QCOMPARE(count, most);
        QVERIFY2(size <= (most == 1 ? 4096 : 200 * 900 + 8192), QByteArray::number(size));
        QVERIFY2(parts <= 8, QByteArray::number(parts));
    }
    names.clear();
    QVERIFY(reader.each("data/materials/none", take) && names.isEmpty());
    const auto any = [](const char *, std::size_t) { return true; };
    QVERIFY(reader.read("data/brands/beta.yaml", any));
    for (const char *path : {"", "beta.yaml", "data/brands", "data/brands/", "data/brands/none.yaml", "/data/brands/beta.yaml"})
        QVERIFY2(!reader.read(path, any), path);
    // Gone meanwhile
    card.files.clear();
    QVERIFY(!reader.each("data/materials/beta", take) || names.isEmpty());
    QVERIFY(!reader.open());
}

QTEST_GUILESS_MAIN(TestOriginals)
#include "tst_originals.moc"

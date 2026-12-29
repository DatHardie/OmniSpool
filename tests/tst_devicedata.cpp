#include "fakedata.h"
#include "fakedevice.h"
#include "fakeoriginals.h"

#include <OmniSpoolProtocol.h>
#include <OsdDataInbox.h>
#include <OsdDatabases.h>
#include <OsdLists.h>

#include <QCryptographicHash>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtTest>

using namespace Qt::StringLiterals;
using fakedata::FakePort;
using fakedata::pack;
using fakedevice::FakeCard;
using fakedevice::newUnpacker;
using osc::tigerdb::Product;
using osd::DataInbox;
using osd::DataKind;
using osd::DataView;
using osd::TigerData;
using State = osd::Storage::State;
using Written = osd::Storage::Written;
namespace fil = osd::filaments;
namespace originals = osc::originals;

// Tag type data of a display board
class TestDeviceData : public QObject
{
    Q_OBJECT

private slots:
    void lists_data();
    void lists();
    void listChoice();
    void listMaker();
    void listReplaced();
    void listOtherData();
    void listLeavesOut();
    void listDamaged_data();
    void listDamaged();
    void listTooLarge();
    void load_data() { kinds(); }
    void load();
    void loadUpdates_data() { kinds(); }
    void loadUpdates();
    void loadBreaksOff_data() { kinds(); }
    void loadBreaksOff();
    void loadUpdateBreaksOff_data() { kinds(); }
    void loadUpdateBreaksOff();
    void loadFails_data();
    void loadFails();
    void loadAhead();
    void loadAll();
    void powerLost();
    void tigerDamaged();
    void update();
    void updateIncomplete();
    void updateRefused();
    void cardInsertedLater();
    void timeLeft();
    void damagedAgain();
    void inbox();
    void inboxOriginals();
    void inboxOrder();
    void inboxRefuses_data();
    void inboxRefuses();
    void inboxDamaged_data();
    void inboxDamaged();
    void inboxCardFaults();
    void inboxAndDownload();
    void inboxOldIndex_data() { kinds(); }
    void inboxOldIndex();

private:
    static void kinds()
    {
        QTest::addColumn<DataKind>("kind");
        for (const DataKind kind : osc::database::Kinds)
            QTest::newRow(osc::database::name(kind)) << kind;
    }
};

namespace {

constexpr char Newer[] = "2099-01-02T03:04:05Z"; // than what is built in
constexpr char Date[] = "2026-01-02T03:04:05Z";  // of FakeGit

QByteArray contents(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

std::string dataFile(DataKind kind)
{
    return osd::dataPath(originals::dataName(kind));
}
std::string indexFile(DataKind kind)
{
    return osd::dataPath(originals::indexName(kind));
}

// Does not pack well
std::string bigFile()
{
    QByteArray out;
    while (out.size() < 40000)
        out += QCryptographicHash::hash(out, QCryptographicHash::Sha256);
    return out.toStdString();
}

// One file of SpoolmanDB
QByteArray acme(const QByteArray &maker, const QByteArray &color = "Red")
{
    return R"({"manufacturer": ")" + maker + R"(", "filaments": [{"name": "{color_name}", "material": "PLA", "density": 1.24,)"
           R"( "weights": [{"weight": 1000}], "diameters": [1.75], "colors": [{"name": ")" + color + R"(", "hex": "FF0000"}]}]})";
}

// One maker of the OpenPrintTag database, one product
QMap<QByteArray, QByteArray> printMaker(const QByteArray &maker)
{
    const QByteArray slug = maker.toLower().replace(' ', '-');
    return {{"data/brands/" + slug + ".yaml", "slug: " + slug + "\nname: " + maker + '\n'},
            {"data/materials/" + slug + "/red.yaml",
             "slug: " + slug + "-red\nbrand:\n  slug: " + slug + "\nname: Red\nclass: FFF\ntype: PLA\n"}};
}

// Until the list is there; number of pieces
int readAll(osd::Lists *lists, DataKind kind, const std::string &maker = {})
{
    int pieces = 0;
    for (bool ready = lists->prepare(kind, maker); !ready; ready = lists->isReady(), ++pieces)
        lists->tick();
    return pieces;
}

QStringList names(const fil::Table &table)
{
    QStringList out;
    for (int i = 0; i < table.makerCount; ++i)
        out << QString::fromUtf8(table.makers[i].name);
    return out;
}

std::string sha256(const std::string &data)
{
    return osc::toHex(osc::sha256(data));
}

// Imitated download from the projects
struct FakeSource
{
    FakeOriginals web;
    std::vector<std::string> asked;
    std::vector<std::vector<std::string>> soon;
    int rests = 0;
    std::string failing; // part of an address
    int status = 200;    // of it
    osc::Text error;     // of it, after its first half
    bool stopped = false, stops = false; // while it loads
    std::vector<osd::DataProgress> progress;

    osd::DataSource source()
    {
        osd::DataSource s;
        s.unpacker = newUnpacker;
        s.random = [this](std::size_t count) { return osc::Bytes(count, char('a' + m_ids++)); };
        s.soon = [this](const std::vector<osd::DataSource::Next> &files) {
            soon.emplace_back();
            for (const osd::DataSource::Next &file : files)
                soon.back().push_back(file.url);
        };
        s.get = [this](const osd::DataSource::Next &file, const osd::DataSource::Take &take,
                       const std::function<void(std::size_t)> &got, int *code) {
            asked.push_back(file.url);
            const bool fails = !failing.empty() && file.url.find(failing) != std::string::npos;
            const QByteArray answer = web.answer(file.url, file.body);
            *code = fails ? status : answer.isNull() ? 404 : 200;
            if (*code != 200)
                return osc::Text();
            const std::string body = answer.toStdString();
            const bool packed = file.packed == osd::DataSource::Next::Packed::Gzip;
            osc::Inflate unpacker(take);
            const std::size_t piece = std::clamp<std::size_t>(body.size() / 3, 1, 100);
            for (std::size_t at = 0; at < body.size(); at += piece) {
                if (fails && at >= body.size() / 2) {
                    stopped = stops;
                    return error;
                }
                const std::size_t size = std::min(piece, body.size() - at);
                got(size);
                if (!(packed ? unpacker.feed(body.data() + at, size) : take(body.data() + at, size)))
                    break;
            }
            return osc::Text();
        };
        s.stop = [this] { return stopped; };
        s.rest = [this] { ++rests; };
        s.loaded = [this](const osd::DataProgress &p) { progress.push_back(p); };
        return s;
    }
    osd::DataReply load(FakeCard *card, const osd::DataJob &job)
    {
        asked.clear();
        return osd::loadData(card->storage(), job, source());
    }

private:
    int m_ids = 0;
};

std::string errorOf(const osd::DataReply &reply)
{
    return reply.failed.empty() ? std::string() : reply.failed.front().error.render();
}

// What the files on the card hold
QMap<QByteArray, QByteArray> found(FakeCard *card, DataKind kind)
{
    QMap<QByteArray, QByteArray> out;
    const std::unique_ptr<originals::Reader> files = card->originals().open(kind);
    if (!files)
        return out;
    for (const std::string &folder : files->folders()) {
        files->each(folder, [&](std::string_view name, std::string *content) {
            out.insert(QByteArray::fromStdString(folder + '/').append(name.data(), qsizetype(name.size())),
                       QByteArray::fromStdString(*content));
            return true;
        });
    }
    return out;
}

// Those of a project that a display needs
QMap<QByteArray, QByteArray> wanted(const FakeSource &from, DataKind kind)
{
    QMap<QByteArray, QByteArray> files = from.web.git[kind].files;
    files.remove("README.md");
    return files;
}

constexpr char NoNames[] = "";

} // namespace

// ---- Lists

void TestDeviceData::lists_data()
{
    QTest::addColumn<DataKind>("kind");
    QTest::addColumn<QString>("folder");
    QTest::newRow("OpenSpool") << DataKind::OpenSpool << u"/spoolmandb"_s;
    QTest::newRow("OpenPrintTag") << DataKind::OpenPrintTag << u"/openprinttagdb"_s;
}

// Compared with the reference file
void TestDeviceData::lists()
{
    QFETCH(DataKind, kind);
    QFETCH(QString, folder);
    const DataKind list = kind;
    const QByteArray file = contents(QStringLiteral(PROJECT_VECTORS "/expected") + folder + u".json"_s);
    FakeOriginals web;
    web.use(kind, QStringLiteral(PROJECT_VECTORS) + folder);
    web.setDate(kind, QString::fromLatin1(Newer));
    FakeCard card;
    web.put(kind, &card.files);
    osd::Lists lists(card.originals());
    QVERIFY(readAll(&lists, kind) > 0);

    const QJsonArray makers = QJsonDocument::fromJson(file).array();
    QVERIFY(!makers.isEmpty());
    QCOMPARE(int(lists.table(list).makerCount), int(makers.size()));
    int seen = 0;
    for (int m = 0; m < makers.size(); ++m) {
        const QJsonObject maker = makers[m].toObject();
        readAll(&lists, list, maker.value(u"name"_s).toString().toStdString());
        const fil::Table &t = lists.table(list);
        QCOMPARE(int(t.makerCount), int(makers.size()));
        for (int other = 0; other < t.makerCount; ++other)
            QVERIFY(other == m || fil::materials(t, other).count == 0);
        const int before = seen;
        QCOMPARE(QString::fromUtf8(t.makers[m].name), maker.value(u"name"_s).toString());
        const QJsonArray materials = maker.value(u"materials"_s).toArray();
        const fil::Range range = fil::materials(t, m);
        QCOMPARE(int(range.count), int(materials.size()));
        QHash<QString, QList<QJsonObject>> wanted;
        for (const QJsonValue c : maker.value(u"colors"_s).toArray())
            wanted[c[u"material"_s].toString()].append(c.toObject());
        for (int i = 0; i < range.count; ++i) {
            const QList<QJsonObject> of = wanted.value(materials[i].toString());
            const fil::Range colors = fil::colors(t, range.first + i);
            QCOMPARE(int(colors.count), int(of.size()));
            for (int k = 0; k < colors.count; ++k, ++seen) {
                const QJsonObject &w = of[k];
                const fil::Color &c = t.colors[colors.first + k];
                QCOMPARE(QString::fromUtf8(c.name), w.value(u"name"_s).toString());
                QCOMPARE(QString::fromStdString(fil::hex(c)), w.value(u"hex"_s).toString().toUpper());
                const fil::Values *v = fil::values(t, colors.first + k);
                QVERIFY(v);
                QCOMPARE(int(v->minTemp), w.value(u"temp"_s)[0].toInt());
                QCOMPARE(int(v->maxTemp), w.value(u"temp"_s)[1].toInt());
                QCOMPARE(int(v->maxBed), w.value(u"bed_temp"_s)[1].toInt());
                QCOMPARE(v->density / 10000.0, w.value(u"density"_s).toDouble());
                const QJsonArray weights = w.value(u"weights"_s).toArray();
                QVERIFY(weights.size() <= fil::Values::MaxWeights); // none is left out
                for (int n = 0; n < fil::Values::MaxWeights; ++n) {
                    const int weight = weights[n].toInt();
                    QCOMPARE(int(v->weights[n]), weight);
                    QCOMPARE(v->spools[n] / 10.0, w.value(u"spool_weights"_s)[QString::number(weight)].toDouble());
                }
                for (int n = 0; n < fil::Values::MaxDiameters; ++n)
                    QCOMPARE(v->diameters[n] / 100.0, w.value(u"diameters"_s)[n].toDouble());
            }
        }
        QCOMPARE(seen - before, int(t.colorCount));
    }
    QVERIFY(seen > 0);
}

void TestDeviceData::listChoice()
{
    constexpr DataKind Spool = DataKind::OpenSpool, Print = DataKind::OpenPrintTag;
    FakeCard card;
    osd::Lists lists(card.originals());
    FakeOriginals web;
    const auto put = [&](DataKind kind, const QByteArray &maker, const char *date) {
        web.git[kind].files = kind == Spool ? QMap<QByteArray, QByteArray>{{"filaments/a.json", acme(maker)}} : printMaker(maker);
        web.setDate(kind, QString::fromLatin1(date));
        web.put(kind, &card.files);
    };
    const auto first = [&](DataKind kind) { return names(lists.table(kind)).value(0); };
    // None, or older than built in
    QVERIFY(lists.prepare(Spool) && lists.prepare(Print));
    QCOMPARE(&lists.table(Print), &fil::shipped());
    put(Spool, "Old", "2020-01-02T03:04:05Z");
    QVERIFY(lists.prepare(Spool));
    QCOMPARE(lists.state(Spool).date, "2020-01-02T03:04:05Z");
    put(Spool, "Same", fil::shippedDate());
    QVERIFY(lists.prepare(Spool));
    QCOMPARE(&lists.table(Spool), &fil::shipped());
    // Newer; OpenPrintTag has no own one yet
    put(Spool, "New", Newer);
    QVERIFY(!lists.prepare(Print) && !lists.isReady());
    QCOMPARE(&lists.table(Spool), &fil::shipped()); // until it is whole
    readAll(&lists, Print);
    QCOMPARE(first(Print), u"New"_s);
    // Its own one; both stay in memory
    put(Print, "Own", "2020-01-02T03:04:05Z");
    readAll(&lists, Print);
    QCOMPARE(first(Print), u"Own"_s);
    QCOMPARE(first(Spool), u"New"_s);
    QVERIFY(lists.prepare(Spool) && lists.prepare(Print));
    // Another file, or told so
    put(Print, "Next", "2020-01-02T03:04:05Z");
    QVERIFY(readAll(&lists, Print) > 0);
    QCOMPARE(first(Print), u"Next"_s);
    lists.changed();
    QVERIFY(readAll(&lists, Print) > 0);
    // No card: the built-in one has all
    readAll(&lists, Spool);
    card.state = State::NoCard;
    QVERIFY(lists.prepare(Print, "Next"));
    QCOMPARE(&lists.table(Print), &fil::shipped());
    QCOMPARE(&lists.table(Spool), &fil::shipped());
    QVERIFY(lists.state(Print).date.empty());
    card.state = State::Ready;
    readAll(&lists, Print);
    QCOMPARE(first(Print), u"Next"_s);
    // The files are gone
    card.files.clear();
    QVERIFY(lists.prepare(Print) && lists.prepare(Spool));
    QCOMPARE(&lists.table(Print), &fil::shipped());
}

// Names of all, materials of one
void TestDeviceData::listMaker()
{
    constexpr DataKind Spool = DataKind::OpenSpool;
    FakeCard card;
    FakeOriginals web;
    web.setDate(Spool, QString::fromLatin1(Newer));
    const QByteArray rest = QByteArray::fromStdString(bigFile()).toHex(); // more than one read
    web.git[Spool].files = {{"filaments/a.json", acme("Acme", "Red")}, {"filaments/c.json", acme("Beta", "Blue")},
                            {"filaments/b.json", R"({"filaments": [], "manufacturer": "Gamma", "x": ")" + rest + "\"}"}};
    web.put(Spool, &card.files);
    osd::Lists lists(card.originals());
    const auto colors = [&](const char *maker) {
        const fil::Table &t = lists.table(Spool);
        QStringList out;
        const fil::Range materials = fil::materials(t, fil::findMaker(t, maker));
        for (int i = 0; i < materials.count; ++i) {
            const fil::Range of = fil::colors(t, materials.first + i);
            for (int k = 0; k < of.count; ++k)
                out << QString::fromUtf8(t.colors[of.first + k].name);
        }
        return out;
    };
    // At once from the start
    readAll(&lists, Spool, "Beta");
    QCOMPARE(names(lists.table(Spool)), (QStringList{u"Acme"_s, u"Beta"_s, u"Gamma"_s}));
    QCOMPARE(colors("Beta"), QStringList{u"Blue"_s});
    QVERIFY(colors("Acme").isEmpty());
    QVERIFY(lists.prepare(Spool, "Beta") && lists.prepare(Spool)); // still there
    QCOMPARE(colors("Beta"), QStringList{u"Blue"_s});
    // Another one; case does not matter
    QVERIFY(readAll(&lists, Spool, "acme") > 0);
    QCOMPARE(colors("Acme"), QStringList{u"Red"_s});
    QVERIFY(colors("Beta").isEmpty());
    // None of this name
    QVERIFY(lists.prepare(Spool, "Nobody"));
    QCOMPARE(names(lists.table(Spool)).size(), 3);
    // Unreadable file: names may be wrong, too
    osc::Bytes &data = card.files[dataFile(Spool)];
    const osc::Bytes good = data;
    readAll(&lists, Spool, "Acme");
    data.resize(originals::DataHead::Size);
    readAll(&lists, Spool, "Beta");
    QCOMPARE(&lists.table(Spool), &fil::shipped());
    QVERIFY(lists.state(Spool).date.empty());
    data = good;
    lists.changed();
    readAll(&lists, Spool, "Beta");
    QCOMPARE(colors("Beta"), QStringList{u"Blue"_s});
}

// Loaded anew while a form reads it
void TestDeviceData::listReplaced()
{
    constexpr DataKind Print = DataKind::OpenPrintTag;
    FakeOriginals web;
    const auto files = [&](int from, const char *date) {
        web.git[Print].files.clear();
        for (int i = from; i < 60; ++i)
            web.git[Print].files.insert(printMaker("Maker " + QByteArray::number(i)));
        web.setDate(Print, QString::fromLatin1(date));
        FakeOriginals::Files out;
        web.put(Print, &out);
        return out;
    };
    const FakeOriginals::Files before = files(5, Newer), after = files(0, "2099-01-03T03:04:05Z");
    FakeCard whole;
    whole.files = before;
    osd::Lists counted(whole.originals());
    const int pieces = readAll(&counted, Print);
    QVERIFY(pieces > 0);
    for (int at = 0; at < pieces; ++at) {
        for (const bool told : {true, false}) {
            for (const bool gone : {false, true}) {
                FakeCard card;
                card.files = before;
                osd::Lists lists(card.originals());
                QVERIFY(!lists.prepare(Print));
                for (int i = 0; i < at; ++i)
                    lists.tick();
                QVERIFY(!lists.isReady());
                card.files = gone ? FakeOriginals::Files() : after;
                if (told)
                    lists.changed();
                while (!lists.isReady())
                    lists.tick();
                const fil::Table &t = lists.table(Print);
                if (gone) {
                    QCOMPARE(&t, &fil::shipped());
                    continue;
                }
                QCOMPARE(int(t.makerCount), 60);
                QCOMPARE(lists.state(Print).date, "2099-01-03T03:04:05Z");
                for (int m = 0; m < 60; ++m)
                    QVERIFY(fil::findMaker(t, "Maker " + std::to_string(m)) >= 0);
            }
        }
    }
}

// The PC sent the data, no index yet
void TestDeviceData::listOtherData()
{
    for (const DataKind kind : {DataKind::OpenSpool, DataKind::OpenPrintTag}) {
        FakeOriginals web;
        const auto files = [&](std::initializer_list<const char *> makers) {
            web.git[kind].files.clear();
            for (const char *maker : makers) {
                if (kind == DataKind::OpenSpool)
                    web.git[kind].files.insert("filaments/" + QByteArray(maker) + ".json", acme(maker, maker + "'s"_ba));
                else
                    web.git[kind].files.insert(printMaker(maker));
            }
            web.setDate(kind, QString::fromLatin1(Newer));
            FakeOriginals::Files out;
            web.put(kind, &out);
            return out;
        };
        // Another maker of its size there
        const FakeOriginals::Files before = files({"Acme", "Beta", "Cusp"}), after = files({"Acme", "Bold", "Cusp"});
        QCOMPARE(before.at(dataFile(kind)).size(), after.at(dataFile(kind)).size());
        FakeCard card;
        card.files = before;
        osd::Lists lists(card.originals());
        readAll(&lists, kind);
        QCOMPARE(names(lists.table(kind)), (QStringList{u"Acme"_s, u"Beta"_s, u"Cusp"_s}));
        card.files[dataFile(kind)] = after.at(dataFile(kind));
        readAll(&lists, kind, "Beta");
        QCOMPARE(&lists.table(kind), &fil::shipped());
        card.files = after;
        readAll(&lists, kind, "Bold");
        QCOMPARE(int(lists.table(kind).colorCount), 1);
        QCOMPARE(names(lists.table(kind)), (QStringList{u"Acme"_s, u"Bold"_s, u"Cusp"_s}));
    }
}

// A bad value takes only itself along
void TestDeviceData::listLeavesOut()
{
    fil::Brand brand;
    brand.name = "Acme";
    brand.materials = {"PLA"};
    const auto add = [&brand](const char *name, const char *material, const char *hex) {
        fil::Product p;
        p.name = name;
        p.material = material;
        p.hex = hex;
        brand.products.push_back(p);
        return &brand.products.back();
    };
    fil::Product *p = add("Nine", "PLA", "FF0000");
    p->weights = {1, 2, 3, 4, 5, 6, 7, 8, 9};
    p->spools = {{8, 20}, {9, 30}};
    p = add("Odd", "PLA", "red");
    p->minTemp = -1;
    p->maxTemp = 99999;
    p->weights = {70000, 500};
    p->spools = {{500, 0.05}};
    p->diameters = {1.755, 1.75};
    p->density = 99;
    add("Other", "ABS", "00FF00");
    add("", "PLA", "");
    fil::Builder builder;
    QVERIFY(builder.add(brand));
    const fil::Table t = builder.table();
    QCOMPARE(int(t.colorCount), 3); // none without a listed material
    const fil::Values &nine = *fil::values(t, 0), &odd = *fil::values(t, 1);
    QCOMPARE(int(nine.weights[7]), 8);
    QCOMPARE(int(nine.spools[7]), 200);
    QCOMPARE(QString::fromStdString(fil::hex(t.colors[1])), QString());
    QCOMPARE(int(odd.minTemp) + odd.maxTemp + odd.density, 0);
    QCOMPARE(int(odd.weights[0]), 500);
    QCOMPARE(int(odd.weights[1]), 0);
    QCOMPARE(int(odd.spools[0]), 0);
    QCOMPARE(int(odd.diameters[0]), 175);
    QCOMPARE(t.colors[2].name, "");
}

void TestDeviceData::listDamaged_data()
{
    QTest::addColumn<QString>("fault");
    for (const char *fault : {"no makers", "content", "data cut", "index cut", "index", "head", "data of another", "no data"})
        QTest::newRow(fault) << QString::fromLatin1(fault);
}

// Counts as not loaded: can be loaded again
void TestDeviceData::listDamaged()
{
    QFETCH(QString, fault);
    for (const DataKind kind : {DataKind::OpenSpool, DataKind::OpenPrintTag}) {
        FakeOriginals web;
        web.setDate(kind, QString::fromLatin1(Newer));
        const auto good = kind == DataKind::OpenSpool ? QMap<QByteArray, QByteArray>{{"filaments/acme.json", acme("Acme")}} : printMaker("Acme");
        auto &files = web.git[kind].files;
        files = good;
        if (fault == "no makers"_L1) {
            for (QByteArray &file : files)
                file = "[";
        }
        FakeCard card;
        web.put(kind, &card.files);
        osc::Bytes &data = card.files[dataFile(kind)], &index = card.files[indexFile(kind)];
        if (fault == "content"_L1)
            data.replace(originals::DataHead::Size, std::string::npos, std::string(data.size() - originals::DataHead::Size, 'x'));
        else if (fault == "data cut"_L1)
            data.resize(data.size() / 2);
        else if (fault == "index cut"_L1)
            index.resize(originals::IndexHead::Size + 3);
        else if (fault == "index"_L1)
            index[originals::IndexHead::Size + 6] ^= 0x7F;
        else if (fault == "head"_L1)
            index[0] ^= 1;
        else if (fault == "data of another"_L1)
            data[10] ^= 1;
        else if (fault == "no data"_L1)
            card.files.erase(dataFile(kind));
        osd::Lists lists(card.originals());
        readAll(&lists, kind);
        QCOMPARE(&lists.table(kind), &fil::shipped());
        QVERIFY(lists.state(kind).date.empty());
        QCOMPARE(readAll(&lists, kind), 0); // once
        files = good;
        web.put(kind, &card.files);
        lists.changed();
        QCOMPARE(lists.state(kind).date, Newer);
        readAll(&lists, kind);
        QCOMPARE(int(lists.table(kind).makerCount), 1);
        // Card pulled out on the way: no damage
        lists.changed();
        QVERIFY(!lists.prepare(kind));
        card.state = State::NoCard;
        lists.tick();
        QVERIFY(lists.isReady());
        card.state = State::Ready;
        QCOMPARE(lists.state(kind).date, Newer);
    }
}

// Table numbers have 16 bits
void TestDeviceData::listTooLarge()
{
    fil::Brand brand;
    brand.name = "M";
    brand.materials = {"PLA"};
    fil::Product red;
    red.name = "R";
    red.material = "PLA";
    brand.products.assign(65535, red);
    QVERIFY(fil::Builder().add(brand));
    brand.products.push_back(red);
    QVERIFY(!fil::Builder().add(brand));
    // In a file: not usable
    FakeOriginals web;
    web.git[DataKind::OpenSpool].files.clear();
    int number = 0;
    for (int i = 0; i < 5; ++i) { // 65540
        QByteArrayList colors;
        for (int k = 0; k < 13108; ++k)
            colors << R"({"name":"R)" + QByteArray::number(number++) + R"(","hex":"010203"})";
        web.git[DataKind::OpenSpool].files.insert(
            "filaments/m" + QByteArray::number(i) + ".json",
            R"({"manufacturer":"M","filaments":[{"name":"{color_name}","material":"PLA","density":1,"weights":[{"weight":1}],)"
            R"("diameters":[1.75],"colors":[)" + colors.join(',') + "]}]}");
    }
    web.setDate(DataKind::OpenSpool, QString::fromLatin1(Newer));
    FakeCard card;
    web.put(DataKind::OpenSpool, &card.files);
    osd::Lists lists(card.originals());
    readAll(&lists, DataKind::OpenSpool);
    QCOMPARE(names(lists.table(DataKind::OpenSpool)), QStringList{u"M"_s});
    readAll(&lists, DataKind::OpenSpool, "M");
    QCOMPARE(&lists.table(DataKind::OpenSpool), &fil::shipped());
}

// ---- Download

void TestDeviceData::load()
{
    QFETCH(DataKind, kind);
    FakeCard card;
    FakeSource web;
    if (kind == DataKind::OpenSpool)
        web.web.setDate(kind, QString::fromLatin1(Newer));
    osd::DataReply reply = web.load(&card, {kind});
    QVERIFY2(reply.failed.empty(), errorOf(reply).c_str());
    QVERIFY(reply.changed);
    QCOMPARE(found(&card, kind), wanted(web, kind));
    const osd::DataState state = osd::dataState(card.storage(), kind);
    QCOMPARE(state.date, kind == DataKind::OpenSpool ? Newer : Date);
    QVERIFY(state.isComplete);
    QVERIFY(!web.progress.empty());
    std::size_t done = 0;
    for (const osd::DataProgress &p : web.progress) {
        QCOMPARE(p.kind, kind);
        QVERIFY(p.total == 0 || p.done <= p.total);
        done = std::max(done, p.done);
    }
    QVERIFY(done > 0);
    // Nothing new: one small request
    const auto before = card.files;
    reply = web.load(&card, {kind});
    QVERIFY(reply.failed.empty() && !reply.changed);
    QCOMPARE(web.asked.size(), 1U);
    QCOMPARE(card.files, before);
}

// Only what is new comes, behind the old
void TestDeviceData::loadUpdates()
{
    QFETCH(DataKind, kind);
    FakeCard card;
    FakeSource web;
    web.web.setDate(kind, QString::fromLatin1(Newer));
    QVERIFY(web.load(&card, {kind}).failed.empty());
    const osc::Bytes before = card.files[dataFile(kind)];
    auto &files = web.web.git[kind].files;
    if (kind == DataKind::Bambu)
        web.web.addDump("0A000003");
    else
        files.insert(kind == DataKind::OpenSpool ? "filaments/new.json"
                     : kind == DataKind::OpenPrintTag ? "data/brands/new.yaml" : "database/brands/id_new.json", "[7]");
    web.web.setDate(kind, u"2099-01-03T03:04:05Z"_s);
    const osd::DataReply reply = web.load(&card, {kind});
    QVERIFY2(reply.failed.empty() && reply.changed, errorOf(reply).c_str());
    QCOMPARE(found(&card, kind), wanted(web, kind));
    QCOMPARE(osd::dataState(card.storage(), kind).date, "2099-01-03T03:04:05Z");
    const osc::Bytes &after = card.files[dataFile(kind)];
    QVERIFY(after.size() > before.size());
    QVERIFY(after.compare(0, before.size(), before) == 0);
    for (const std::string &url : web.asked)
        QVERIFY2(url.find("tar.gz") == std::string::npos, url.c_str());
}

// The next time only the rest
void TestDeviceData::loadBreaksOff()
{
    QFETCH(DataKind, kind);
    FakeSource whole;
    whole.web.setDate(kind, QString::fromLatin1(Newer));
    FakeCard other;
    QVERIFY(whole.load(&other, {kind}).failed.empty());
    for (const bool stops : {false, true}) {
        for (const std::string &url : whole.asked) {
            FakeCard card;
            FakeSource web;
            web.web.setDate(kind, QString::fromLatin1(Newer));
            web.failing = url;
            web.error = osc::onlineText(osc::Online::Lost);
            web.stops = stops;
            const osd::DataReply reply = web.load(&card, {kind, DataKind::OpenSpool});
            QCOMPARE(reply.failed.empty(), stops); // nobody asks any more
            if (stops)
                QCOMPARE(web.asked.back(), url); // nothing after it
            else
                QCOMPARE(errorOf(reply), "Download failed: connection lost");
            const osd::DataState state = osd::dataState(card.storage(), kind);
            QVERIFY(!state.isComplete || state.date.empty());
            const bool kept = !state.date.empty();
            web.failing.clear();
            web.stopped = false;
            const std::size_t asked = whole.asked.size();
            const osd::DataReply again = web.load(&card, {kind});
            QVERIFY2(again.failed.empty() && again.changed, errorOf(again).c_str());
            QCOMPARE(found(&card, kind), wanted(web, kind));
            QVERIFY(osd::dataState(card.storage(), kind).isComplete);
            if (kept && kind == DataKind::TigerTag)
                QVERIFY(web.asked.size() < asked);
        }
    }
}

// The data before it stays readable
void TestDeviceData::loadUpdateBreaksOff()
{
    QFETCH(DataKind, kind);
    FakeCard card;
    FakeSource web;
    web.web.setDate(kind, QString::fromLatin1(Newer));
    QVERIFY(web.load(&card, {kind}).failed.empty());
    const auto before = found(&card, kind);
    auto &files = web.web.git[kind].files;
    const QByteArray start = kind == DataKind::OpenSpool ? "filaments/new"
                             : kind == DataKind::OpenPrintTag ? "data/brands/new" : "database/brands/id_new";
    for (int i = 0; i < 5; ++i) {
        if (kind == DataKind::Bambu)
            web.web.addDump("0A00001" + QByteArray::number(i));
        else
            files.insert(start + QByteArray::number(i) + (kind == DataKind::OpenPrintTag ? ".yaml" : ".json"), QByteArray(300, 'x'));
    }
    web.web.setDate(kind, u"2099-01-03T03:04:05Z"_s);
    const auto card1 = card.files;
    FakeSource whole;
    whole.web.git = web.web.git;
    QVERIFY(whole.load(&card, {kind}).failed.empty());
    const std::vector<std::string> all = whole.asked;
    QVERIFY(all.size() > 1);
    for (const std::string &url : all) {
        for (const char *fault : {"lost", "full", "broken", "pulled out"}) {
            const std::string is = fault;
            card.files = card1;
            card.room = is == "full" ? card1.at(dataFile(kind)).size() + 10 : SIZE_MAX;
            card.fault = is == "broken" ? Written::Failed : Written::Ok;
            web.failing = is == "lost" ? url : "";
            web.error = osc::onlineText(osc::Online::Lost);
            osd::DataSource source = web.source();
            if (is == "pulled out") {
                source.get = [&card, &url, real = source.get](const auto &file, const auto &take, const auto &got, int *status) {
                    const osc::Text error = real(file, take, got, status);
                    if (file.url == url)
                        card.state = State::NoCard;
                    return error;
                };
            }
            const osd::DataReply reply = osd::loadData(card.storage(), {kind}, source);
            card.state = State::Ready;
            card.room = SIZE_MAX;
            card.fault = Written::Ok;
            QVERIFY2(!reply.failed.empty(), fault);
            const osd::DataState state = osd::dataState(card.storage(), kind);
            QVERIFY2(!state.date.empty(), fault);
            auto now = found(&card, kind);
            for (auto it = before.begin(); it != before.end(); ++it)
                QCOMPARE(now.value(it.key()), it.value());
        }
    }
}

void TestDeviceData::loadFails_data()
{
    QTest::addColumn<DataKind>("kind");
    QTest::addColumn<QString>("fault");
    QTest::addColumn<QString>("error");
    const QString saved = u"The data could not be saved."_s;
    for (const DataKind kind : osc::database::Kinds) {
        const auto row = [kind](const char *fault, const QString &error) {
            QTest::addRow("%s %s", osc::database::name(kind), fault) << kind << QString::fromLatin1(fault) << error;
        };
        row("missing", u"Download failed: HTTP 404"_s);
        row("server broken", u"Download failed: HTTP 500"_s);
        row("card full", u"The microSD card is full."_s);
        row("card broken", saved);
        row("card pulled out", saved);
    }
}

void TestDeviceData::loadFails()
{
    QFETCH(DataKind, kind);
    QFETCH(QString, fault);
    QFETCH(QString, error);
    FakeCard card;
    FakeSource web;
    web.web.setDate(kind, QString::fromLatin1(Newer));
    if (fault == "missing"_L1)
        web.web.git.remove(kind);
    else if (fault == "server broken"_L1)
        web.failing = "github";
    else if (fault == "card full"_L1)
        card.room = 20;
    else if (fault == "card broken"_L1)
        card.fault = Written::Failed;
    web.status = fault == "server broken"_L1 ? 500 : 200;
    osd::DataSource source = web.source();
    if (fault == "card pulled out"_L1)
        source.random = [&card](std::size_t count) {
            card.state = State::NoCard;
            return osc::Bytes(count, 'a');
        };
    const osd::DataReply reply = osd::loadData(card.storage(), {kind}, source);
    QVERIFY(!reply.changed);
    QCOMPARE(QString::fromStdString(errorOf(reply)), error);
    QVERIFY(osd::dataState(card.storage(), kind).date.empty());
    QVERIFY(found(&card, kind).isEmpty());
}

// Single files: told before they are needed
void TestDeviceData::loadAhead()
{
    FakeCard card;
    FakeSource web;
    QVERIFY(web.load(&card, {DataKind::TigerTag}).failed.empty());
    std::vector<std::string> single;
    for (const std::string &url : web.asked) {
        if (url.rfind(originals::FilesUrl, 0) == 0)
            single.push_back(url);
    }
    QCOMPARE(single.size(), std::size_t(wanted(web, DataKind::TigerTag).size()));
    web.soon.erase(std::remove_if(web.soon.begin(), web.soon.end(),
                                  [](const auto &urls) { return urls.front().rfind(originals::FilesUrl, 0) != 0; }),
                   web.soon.end());
    QCOMPARE(web.soon.size(), single.size());
    for (std::size_t i = 0; i < single.size(); ++i) {
        const std::vector<std::string> next(single.begin() + std::ptrdiff_t(i),
                                            single.begin() + std::ptrdiff_t(std::min(single.size(), i + 9)));
        QCOMPARE(web.soon[i], next);
    }
    // Nobody has to listen
    FakeCard other;
    osd::DataSource source = web.source();
    source.soon = {};
    QVERIFY(osd::loadData(other.storage(), {DataKind::TigerTag}, source).failed.empty());
    QCOMPARE(found(&other, DataKind::TigerTag), found(&card, DataKind::TigerTag));
}

// One after another; a failure stops none
void TestDeviceData::loadAll()
{
    FakeCard card;
    FakeSource web;
    web.web.setDate(DataKind::OpenSpool, QString::fromLatin1(Newer));
    const osd::DataJob all(std::begin(osc::database::Kinds), std::end(osc::database::Kinds));
    osd::DataReply reply = web.load(&card, all);
    QVERIFY2(reply.failed.empty() && reply.changed, errorOf(reply).c_str());
    osd::DataJob order;
    for (const osd::DataProgress &p : web.progress) {
        if (order.empty() || order.back() != p.kind)
            order.push_back(p.kind);
    }
    QCOMPARE(order, all);
    QCOMPARE(card.files.size(), 8U);
    for (const auto &[path, content] : card.files)
        QVERIFY2(osc::database::isDataFile(path.substr(11)), path.c_str());
    QCOMPARE(card.drops, 0);
    // Nothing new
    reply = web.load(&card, all);
    QVERIFY(reply.failed.empty() && !reply.changed);
    QCOMPARE(web.asked.size(), 4U);
    // Same reason: said once
    card.files.clear();
    web.web.git.remove(DataKind::OpenSpool);
    web.web.git.remove(DataKind::Bambu);
    web.failing = "TigerTag-RFID-Guide";
    web.status = 500;
    reply = web.load(&card, all);
    QVERIFY(reply.changed);
    QCOMPARE(reply.failed.size(), 2U);
    QCOMPARE(reply.failed[0].kinds, (osd::DataJob{DataKind::OpenSpool, DataKind::Bambu}));
    QCOMPARE(reply.failed[1].kinds, osd::DataJob{DataKind::TigerTag});
}

// While a file was replaced
void TestDeviceData::powerLost()
{
    FakeCard card;
    FakeOriginals web;
    web.use(DataKind::TigerTag, QStringLiteral(TIGERTAG_VECTORS "/source"));
    web.put(DataKind::TigerTag, &card.files);
    const auto before = card.files;
    for (const std::string &path : {indexFile(DataKind::TigerTag), dataFile(DataKind::TigerTag)}) {
        card.files[path + ".old"] = card.files[path];
        card.files.erase(path);
        TigerData data(card.originals(), NoNames);
        data.load();
        Product p;
        QVERIFY(data.hasProducts() && data.find(1, 16, &p));
        QCOMPARE(card.files, before);
    }
}

// Loaded, but nothing to use
void TestDeviceData::tigerDamaged()
{
    FakeCard card;
    FakeOriginals web;
    web.git[DataKind::TigerTag].files = {{"database/id_brand.json", "{}"}, {"database/brands/id_1.json", "x"}};
    web.put(DataKind::TigerTag, &card.files);
    TigerData tiger(card.originals(), NoNames);
    osd::Lists lists(card.originals());
    FakePort port;
    osd::Databases data(port.port(), card.storage(), &lists, &tiger);
    data.look();
    QVERIFY(!tiger.hasProducts());
    QVERIFY(data.entry(DataKind::TigerTag).date.empty());
}

void TestDeviceData::update()
{
    FakeCard card;
    TigerData tiger(card.originals(), NoNames);
    osd::Lists lists(card.originals());
    FakePort port;
    osd::Databases data(port.port(), card.storage(), &lists, &tiger);
    FakeOriginals web;
    web.use(DataKind::TigerTag, QStringLiteral(TIGERTAG_VECTORS "/source"));
    data.tick(0);
    QCOMPARE(data.view().state, DataView::State::Idle);
    data.start({DataKind::TigerTag, DataKind::Bambu}, true);
    QCOMPARE(data.view().state, DataView::State::Loading);
    data.start({DataKind::Bambu}, true); // once
    QCOMPARE(port.starts, 1);
    QCOMPARE(port.job, (osd::DataJob{DataKind::TigerTag, DataKind::Bambu}));
    const unsigned revision = data.revision();
    port.progress = {DataKind::TigerTag, 5, 10};
    data.tick(0);
    QCOMPARE(data.view().progress.done, 5U);
    QCOMPARE(data.view().progress.total, 10U);
    QCOMPARE(data.revision(), revision);
    // Next one: the first has its date
    web.put(DataKind::TigerTag, &card.files);
    port.progress = {DataKind::Bambu, 0, 0};
    data.tick(0);
    QVERIFY(data.revision() != revision);
    QCOMPARE(data.entry(DataKind::TigerTag).date, Date);
    web.put(DataKind::Bambu, &card.files);
    port.reply = osd::DataReply{true, {}};
    data.tick(0);
    QCOMPARE(data.view().state, DataView::State::Done);
    QVERIFY(data.view().changed);
    QCOMPARE(data.entry(DataKind::Bambu).date, Date);
    QVERIFY(tiger.hasProducts());
    // Built in until there is a newer one
    QVERIFY(data.entry(DataKind::OpenSpool).builtIn);
    for (const char *date : {"2020-01-02T03:04:05Z", Newer}) {
        web.setDate(DataKind::OpenSpool, QString::fromLatin1(date));
        web.put(DataKind::OpenSpool, &card.files);
        data.look();
        QCOMPARE(data.entry(DataKind::OpenSpool).builtIn, date != Newer);
        QCOMPARE(data.entry(DataKind::OpenSpool).date, date == Newer ? Newer : fil::shippedDate());
    }
    // Again, given up
    data.start({DataKind::TigerTag}, true);
    data.cancel();
    QCOMPARE(port.abandoned, 1);
    QCOMPARE(data.view().state, DataView::State::Idle);
    // What it left counts once it has ended
    port.ends = true;
    card.files.clear();
    data.tick(0);
    QVERIFY(tiger.hasProducts());
    port.ends = false;
    data.tick(0);
    QVERIFY(!tiger.hasProducts() && data.entry(DataKind::Bambu).date.empty());
    port.ends = true;
    data.start({DataKind::TigerTag}, true);
    QCOMPARE(data.view().state, DataView::State::Failed);
    QCOMPARE(port.starts, 2);
    data.cancel();
    QCOMPARE(data.view().state, DataView::State::Idle);
}

// Broken off: said, usable part used
void TestDeviceData::updateIncomplete()
{
    FakeCard card;
    FakeSource web;
    web.web.use(DataKind::TigerTag, QStringLiteral(TIGERTAG_VECTORS "/source"));
    web.web.setDate(DataKind::OpenSpool, QString::fromLatin1(Newer));
    web.error = osc::onlineText(osc::Online::Lost);
    TigerData tiger(card.originals(), NoNames);
    osd::Lists lists(card.originals());
    FakePort port;
    osd::Databases data(port.port(), card.storage(), &lists, &tiger);
    for (const DataKind kind : osc::database::Kinds) {
        FakeSource whole;
        whole.web.git = web.web.git;
        FakeCard other;
        QVERIFY(whole.load(&other, {kind}).failed.empty());
        web.failing = whole.asked.back();
        QVERIFY(!web.load(&card, {kind}).failed.empty());
        data.look();
        const osd::Databases::Entry &entry = data.entry(kind);
        QVERIFY2(entry.date.empty() || entry.builtIn || !entry.isComplete, osc::database::name(kind));
        if (kind == DataKind::TigerTag)
            QVERIFY(!entry.date.empty() && !entry.isComplete && !tiger.hasProducts()); // no list of brands yet
        web.failing.clear();
        QVERIFY(web.load(&card, {kind}).failed.empty());
        data.look();
        QVERIFY(entry.isComplete && !entry.date.empty() && !entry.builtIn);
    }
    // An update leaves all products usable
    web.web.git[DataKind::TigerTag].files["database/brands/id_beta-2.json"] += '\n';
    web.web.git[DataKind::TigerTag].files["database/brands/index.json"] += '\n';
    web.failing = "brands/index.json"; // the last one
    QVERIFY(!web.load(&card, {DataKind::TigerTag}).failed.empty());
    data.look();
    const osd::Databases::Entry &entry = data.entry(DataKind::TigerTag);
    QVERIFY(!entry.date.empty() && !entry.isComplete);
    Product p;
    QVERIFY(tiger.hasProducts() && tiger.find(1, 16, &p));
}

void TestDeviceData::updateRefused()
{
    FakeCard card;
    TigerData tiger(card.originals(), NoNames);
    osd::Lists lists(card.originals());
    FakePort port;
    osd::Databases data(port.port(), card.storage(), &lists, &tiger);
    const auto message = [&data] { return data.view().failed.front().error.render(); };
    data.start({DataKind::Bambu}, false);
    QCOMPARE(data.view().state, DataView::State::Failed);
    QCOMPARE(message(), osc::onlineText(osc::Online::NotConnected).render());
    QVERIFY(data.view().failed.front().kinds.empty());
    card.state = osd::Storage::State::NoCard;
    data.start({DataKind::Bambu}, true);
    QCOMPARE(data.view().state, DataView::State::Failed);
    QCOMPARE(message(), osd::cardError(osd::Storage::State::NoCard).render());
    QCOMPARE(port.starts, 0);
    card.state = osd::Storage::State::Ready;
    data.start({DataKind::Bambu}, true);
    port.reply = osd::DataReply{false, {{{DataKind::Bambu}, osc::Text("", "x")}}};
    data.tick(0);
    QCOMPARE(data.view().state, DataView::State::Failed);
    QCOMPARE(message(), std::string("x"));
}

// Its complete data stays
void TestDeviceData::cardInsertedLater()
{
    FakeCard card;
    FakeSource web;
    web.web.use(DataKind::TigerTag, QStringLiteral(TIGERTAG_VECTORS "/source"));
    const std::vector<DataKind> kinds(std::begin(osc::database::Kinds), std::end(osc::database::Kinds));
    QVERIFY(web.load(&card, kinds).failed.empty());
    const auto files = card.files;
    card.state = osd::Storage::State::NoCard;
    TigerData tiger(card.originals(), NoNames);
    osd::Lists lists(card.originals());
    FakePort port;
    osd::Databases data(port.port(), card.storage(), &lists, &tiger);
    data.look();
    QVERIFY(data.entry(DataKind::Bambu).date.empty());
    data.start(kinds, true);
    QCOMPARE(data.view().state, DataView::State::Failed);
    card.state = osd::Storage::State::Ready;
    data.start(kinds, true);
    QCOMPARE(port.starts, 1);
    QVERIFY(card.files == files);
}

// Anew for each file
void TestDeviceData::timeLeft()
{
    FakeCard card;
    TigerData tiger(card.originals(), NoNames);
    osd::Lists lists(card.originals());
    FakePort port;
    osd::Databases data(port.port(), card.storage(), &lists, &tiger);
    data.start({DataKind::OpenSpool, DataKind::Bambu}, true);
    data.tick(0);
    port.progress = {DataKind::OpenSpool, 0, 1000};
    data.tick(10000); // the index took that long
    port.progress.done = 500;
    data.tick(11000);
    QVERIFY(data.view().left.isEmpty()); // too early
    data.tick(20000);
    QCOMPARE(data.view().left.render(), "about 10 s left");
    port.progress = {DataKind::Bambu, 0, 0};
    data.tick(21000);
    QVERIFY(data.view().left.isEmpty());
    port.progress = {DataKind::Bambu, 100, 3100};
    data.tick(30000);
    port.progress.done = 200;
    data.tick(40000);
    QCOMPARE(data.view().left.render(), "about 2 min left");
    // The size is known before the server answers
    port.progress = {DataKind::OpenPrintTag, 0, 3100};
    data.tick(50000);
    data.tick(70000);
    port.progress.done = 100;
    data.tick(71000);
    QVERIFY(data.view().left.isEmpty());
    port.progress.done = 200;
    data.tick(81000);
    QCOMPARE(data.view().left.render(), "about 3 min left");
}

// ---- From the PC

namespace {

constexpr char DataName[] = "originals/openspool.data", IndexName[] = "originals/openspool.index";

// All at once; null: saved
const char *send(DataInbox *inbox, const std::string &name, const std::string &content)
{
    const std::string packed = pack(content);
    const DataInbox::Answer begun = inbox->begin(name, content.size(), packed.size(), sha256(content));
    return begun.code ? begun.code : inbox->add(0, packed.data(), packed.size()).code;
}

} // namespace

// Nothing newer, still it comes again
void TestDeviceData::damagedAgain()
{
    FakeCard card;
    FakeSource web;
    web.web.use(DataKind::TigerTag, QStringLiteral(TIGERTAG_VECTORS "/source"));
    for (const DataKind kind : {DataKind::Bambu, DataKind::TigerTag}) {
        QVERIFY(web.load(&card, {kind}).failed.empty());
        const auto good = found(&card, kind);
        const std::string index = osd::dataPath(originals::indexName(kind));
        for (const bool isDamaged : {false, true}) {
            if (isDamaged) {
                osc::Bytes &content = card.files[osd::dataPath(originals::dataName(kind))];
                std::fill(content.begin() + originals::DataHead::Size, content.end(), 'x');
            }
            TigerData tiger(card.originals(), NoNames); // reads it when created
            osd::Lists lists(card.originals());
            FakePort port;
            osd::Databases data(port.port(), card.storage(), &lists, &tiger);
            data.look();
            if (isDamaged && kind == DataKind::Bambu)
                data.setDamaged(kind); // by the page that clones
            QCOMPARE(data.entry(kind).date.empty(), isDamaged);
            QCOMPARE(data.isDamaged(kind), isDamaged); // for the PC
            data.start({kind}, true);
            QCOMPARE(card.files.count(index), std::size_t(isDamaged ? 0 : 1));
            QVERIFY(web.load(&card, {kind}).failed.empty());
            port.reply = osd::DataReply{isDamaged, {}};
            data.tick(0);
            QVERIFY(!data.entry(kind).date.empty() && !data.isDamaged(kind));
        }
        QCOMPARE(found(&card, kind), good);
    }
}

void TestDeviceData::inbox()
{
    FakeCard card;
    osd::DataClaim claim;
    DataInbox inbox(card.storage(), newUnpacker, &claim);
    const std::string content = bigFile(), packed = pack(content);
    unsigned count = 0;
    for (const DataKind kind : osc::database::Kinds) {
        for (const std::string &name : {originals::dataName(kind), originals::indexName(kind)}) {
            ++count;
            const DataInbox::Answer begun = inbox.begin(name, content.size(), packed.size(), sha256(content));
            QVERIFY2(!begun.code, begun.message.c_str());
            QVERIFY(inbox.runs() && claim.isTaken());
            QCOMPARE(inbox.progress().begun, count);
            QCOMPARE(inbox.progress().progress.kind, kind);
            QCOMPARE(inbox.progress().progress.total, packed.size());
            for (std::size_t at = 0; at < packed.size(); at += 2048) {
                const DataInbox::Answer answer = inbox.add(at, packed.data() + at, std::min<std::size_t>(2048, packed.size() - at));
                QVERIFY2(!answer.code, answer.message.c_str());
                QCOMPARE(inbox.offset(), std::min<std::size_t>(at + 2048, packed.size()));
                QCOMPARE(inbox.progress().progress.done, inbox.offset());
            }
            QVERIFY(!inbox.runs() && !claim.isTaken());
            QCOMPARE(inbox.progress().saved, count);
            QVERIFY(card.files[osd::dataPath(name)] == content);
        }
    }
    QCOMPARE(card.files.size(), 8U);
}

// The same files as from the internet
void TestDeviceData::inboxOriginals()
{
    FakeOriginals web;
    FakeCard card;
    osd::DataClaim claim;
    DataInbox inbox(card.storage(), newUnpacker, &claim);
    for (const DataKind kind : osc::database::Kinds) {
        FakeOriginals::Files first, second;
        web.put(kind, &first);
        web.setDate(kind, QString::fromLatin1(Newer));
        web.put(kind, &second);
        const auto now = [&] { return osd::dataState(card.storage(), kind).date; };
        QVERIFY(!send(&inbox, originals::dataName(kind), first[dataFile(kind)]));
        QVERIFY(now().empty()); // the index makes it usable
        QVERIFY(!send(&inbox, originals::indexName(kind), first[indexFile(kind)]));
        QCOMPARE(now(), Date);
        QVERIFY(!found(&card, kind).isEmpty());
        // The old index does not fit any more
        QVERIFY(!send(&inbox, originals::dataName(kind), second[dataFile(kind)]));
        QVERIFY(now().empty());
        QCOMPARE(card.files.count(osd::dataPath(originals::indexName(kind))), std::size_t(0));
        QVERIFY(!send(&inbox, originals::indexName(kind), second[indexFile(kind)]));
        QCOMPARE(now(), Newer);
        // Here the display goes on by itself
        FakeSource source;
        source.web.git = web.git;
        QVERIFY(source.load(&card, {kind}).failed.empty());
        QCOMPARE(source.asked.size(), 1U);
    }
}

// Twice, too early, none begun
void TestDeviceData::inboxOrder()
{
    FakeCard card;
    osd::DataClaim claim;
    DataInbox inbox(card.storage(), newUnpacker, &claim);
    const std::string data = osd::dataPath(DataName), index = osd::dataPath(IndexName);
    QCOMPARE(inbox.add(0, "x", 1).code, SP_ERR_INVALID_ARGUMENT);
    const std::string content = "0123456789", packed = pack(content);
    const auto begin = [&](const char *name) { return inbox.begin(name, content.size(), packed.size(), sha256(content)).code; };
    QVERIFY(!begin(DataName));
    QVERIFY(!inbox.add(0, packed.data(), 4).code);
    QVERIFY(!inbox.add(0, packed.data(), 4).code);
    QCOMPARE(inbox.offset(), 4U);
    QVERIFY(!inbox.add(8, packed.data() + 8, 3).code);
    QCOMPARE(inbox.offset(), 4U);
    // More than announced, or nothing: refused, goes on
    QCOMPARE(inbox.add(4, packed.data(), packed.size()).code, SP_ERR_INVALID_ARGUMENT);
    QCOMPARE(inbox.add(4, packed.data(), 0).code, SP_ERR_INVALID_ARGUMENT);
    QVERIFY(inbox.runs());
    QVERIFY(!inbox.add(4, packed.data() + 4, packed.size() - 4).code);
    QCOMPARE(card.files[data], content);
    // Another start gives up the one before
    QVERIFY(!begin(DataName));
    QVERIFY(!send(&inbox, IndexName, "new"));
    QCOMPARE(card.files[data], content);
    QCOMPARE(card.files[index], "new");
    // The PC gives up
    QVERIFY(!begin(IndexName));
    QVERIFY(!inbox.add(0, packed.data(), 2).code);
    inbox.drop();
    QVERIFY(!inbox.runs() && !claim.isTaken() && !inbox.progress().runs);
    QCOMPARE(inbox.add(2, packed.data() + 2, 2).code, SP_ERR_INVALID_ARGUMENT);
    QCOMPARE(card.files[index], "new");
}

void TestDeviceData::inboxRefuses_data()
{
    QTest::addColumn<QString>("name");
    QTest::addColumn<qint64>("size");
    QTest::addColumn<qint64>("packed");
    QTest::addColumn<QString>("hash");
    const QString hash(64, u'a');
    for (const char *name : {"", "device-key.txt", "ca.pem", "openspool.data", "originals/", "originals/../ca.pem", "originals/x.data",
                             "../originals/openspool.data", "/OmniSpool/originals/openspool.data", "Originals/openspool.data",
                             "originals/openspool.data.old", "originals/openspool.data/", "bambu_scans/3A1C6DAE.json"})
        QTest::newRow(name) << QString::fromLatin1(name) << qint64(3) << qint64(4) << hash;
    const QString good = QString::fromLatin1(DataName);
    QTest::newRow("no size") << good << qint64(0) << qint64(4) << hash;
    QTest::newRow("nothing packed") << good << qint64(3) << qint64(0) << hash;
    QTest::newRow("too large") << good << qint64(64 * 1024 * 1024 + 1) << qint64(4) << hash;
    QTest::newRow("too large packed") << good << qint64(3) << qint64(64 * 1024 * 1024 + 1) << hash;
    QTest::newRow("short hash") << good << qint64(3) << qint64(4) << hash.chopped(2);
    QTest::newRow("no hash") << good << qint64(3) << qint64(4) << QString();
    QTest::newRow("hash not hex") << good << qint64(3) << qint64(4) << QString(64, u'x');
}

void TestDeviceData::inboxRefuses()
{
    QFETCH(QString, name);
    QFETCH(qint64, size);
    QFETCH(qint64, packed);
    QFETCH(QString, hash);
    FakeCard card;
    osd::DataClaim claim;
    DataInbox inbox(card.storage(), newUnpacker, &claim);
    QCOMPARE(inbox.begin(name.toStdString(), std::size_t(size), std::size_t(packed), hash.toStdString()).code, SP_ERR_INVALID_ARGUMENT);
    QVERIFY(!inbox.runs() && !claim.isTaken() && card.files.empty());
    QCOMPARE(inbox.progress().begun, 0U);
}

void TestDeviceData::inboxDamaged_data()
{
    QTest::addColumn<QByteArray>("packed");
    const auto of = [](const char *content) { return QByteArray::fromStdString(pack(content)); };
    QTest::newRow("no zlib stream") << QByteArray("x12345");
    QTest::newRow("other content") << of("12344");
    QTest::newRow("too short") << of("1234");
    QTest::newRow("too long") << of("123456");
    QTest::newRow("cut") << of("12345").chopped(7);
}

void TestDeviceData::inboxDamaged()
{
    QFETCH(QByteArray, packed);
    FakeCard card;
    osc::Bytes &old = card.files[osd::dataPath(DataName)];
    old = "old";
    osd::DataClaim claim;
    DataInbox inbox(card.storage(), newUnpacker, &claim);
    QVERIFY(!inbox.begin(DataName, 5, std::size_t(packed.size()), sha256("12345")).code);
    const char *code = nullptr;
    for (qsizetype at = 0; at < packed.size() && !code; at += 3)
        code = inbox.add(std::size_t(at), packed.constData() + at, std::size_t(std::min<qsizetype>(3, packed.size() - at))).code;
    QCOMPARE(code, SP_ERR_VERIFY_FAILED);
    QVERIFY(!inbox.runs() && !claim.isTaken());
    QCOMPARE(old, "old");
    QCOMPARE(inbox.progress().saved, 0U);
}

void TestDeviceData::inboxCardFaults()
{
    FakeCard card;
    osc::Bytes &old = card.files[osd::dataPath(DataName)];
    old = "old";
    osd::DataClaim claim;
    DataInbox inbox(card.storage(), newUnpacker, &claim);
    const std::string content = bigFile(), packed = pack(content);
    const auto begin = [&] { return inbox.begin(DataName, content.size(), packed.size(), sha256(content)); };
    card.state = State::NoCard;
    DataInbox::Answer answer = begin();
    QCOMPARE(answer.code, SP_ERR_NO_STORAGE);
    QCOMPARE(answer.message, osd::cardError(card.state).render());
    card.state = State::Ready;
    card.fault = Written::Failed;
    QCOMPARE(begin().code, SP_ERR_WRITE_FAILED);
    QVERIFY(!claim.isTaken());
    card.fault = Written::Ok;
    // Full, then pulled out on the way
    card.room = 5000;
    QVERIFY(!begin().code);
    answer = inbox.add(0, packed.data(), packed.size());
    QCOMPARE(answer.code, SP_ERR_WRITE_FAILED);
    QVERIFY(answer.message.find("full") != std::string::npos);
    card.room = SIZE_MAX;
    QVERIFY(!begin().code);
    QVERIFY(!inbox.add(0, packed.data(), 5000).code);
    card.state = State::NoCard;
    QCOMPARE(inbox.add(5000, packed.data() + 5000, packed.size() - 5000).code, SP_ERR_WRITE_FAILED);
    card.state = State::Ready;
    // Only when it is saved
    QVERIFY(!begin().code);
    QVERIFY(!inbox.add(0, packed.data(), packed.size() - 1).code);
    card.fault = Written::Failed;
    QCOMPARE(inbox.add(packed.size() - 1, &packed.back(), 1).code, SP_ERR_WRITE_FAILED);
    QVERIFY(!inbox.runs() && !claim.isTaken());
    QCOMPARE(old, "old");
}

void TestDeviceData::inboxAndDownload()
{
    FakeCard card;
    osd::DataClaim claim;
    DataInbox inbox(card.storage(), newUnpacker, &claim);
    QVERIFY(claim.take()); // from the internet
    QCOMPARE(send(&inbox, DataName, "new"), SP_ERR_BUSY);
    inbox.drop();
    QVERIFY(claim.isTaken()); // not its own one
    claim.free();
    QVERIFY(!inbox.begin(DataName, 3, 4, sha256("new")).code);
    QVERIFY(!claim.take());
}

// Same id, other contents: no old index
void TestDeviceData::inboxOldIndex()
{
    QFETCH(DataKind, kind);
    FakeOriginals web;
    FakeCard card;
    web.put(kind, &card.files);
    const auto before = card.files;
    QVERIFY(!osd::dataState(card.storage(), kind).date.empty());
    osc::Bytes other = before.at(dataFile(kind));
    std::fill(other.begin() + originals::DataHead::Size, other.end(), 'x');
    osd::Storage storage = card.storage();
    std::vector<std::map<std::string, osc::Bytes>> powerLost; // the card then
    storage.commit = [&, commit = storage.commit] {
        powerLost.push_back(card.files);
        const Written written = commit();
        powerLost.push_back(card.files);
        return written;
    };
    osd::DataClaim claim;
    DataInbox inbox(storage, newUnpacker, &claim);
    for (const bool fits : {false, true}) {
        card.files = before;
        card.room = fits ? SIZE_MAX : other.size() - 1;
        powerLost.clear();
        const char *const code = send(&inbox, originals::dataName(kind), other);
        QCOMPARE(code ? code : "", fits ? "" : SP_ERR_WRITE_FAILED);
        QCOMPARE(powerLost.size(), 2U);
        QCOMPARE(card.files.at(dataFile(kind)), fits ? other : before.at(dataFile(kind)));
        for (const auto &files : powerLost) {
            FakeCard now;
            now.files = files;
            QCOMPARE(now.files.count(indexFile(kind)), std::size_t(0));
            QVERIFY(osd::dataState(now.storage(), kind).date.empty());
        }
    }
    // Damaged on the way: the old set stays
    card.files = before;
    const std::string packed = pack(other);
    QVERIFY(!inbox.begin(originals::dataName(kind), other.size(), packed.size(), sha256("wrong")).code);
    QCOMPARE(inbox.add(0, packed.data(), packed.size()).code, SP_ERR_VERIFY_FAILED);
    QCOMPARE(card.files, before);
}

QTEST_GUILESS_MAIN(TestDeviceData)
#include "tst_devicedata.moc"

#include "fakearchive.h"
#include "fakedata.h"
#include "fakedevice.h"

#include <OmniSpoolProtocol.h>
#include <OsdDataInbox.h>
#include <OsdDatabases.h>
#include <OsdLists.h>

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtTest>

using namespace Qt::StringLiterals;
using fakedata::FakePort;
using fakedata::listFile;
using fakedata::pack;
using fakedata::unpack;
using fakedevice::FakeCard;
using osc::tigerdb::Product;
using osd::DataInbox;
using osd::DataKind;
using osd::DataView;
using osd::TigerData;
namespace fil = osd::filaments;

// Tag type data of a display board
class TestDeviceData : public QObject
{
    Q_OBJECT

private slots:
    void listsShipped_data();
    void listsShipped();
    void brands();
    void listChoice();
    void listReplaced();
    void listLeavesOut();
    void listDamaged_data();
    void listDamaged();
    void listTooLarge();
    void load();
    void loadBreaksOff();
    void loadFails();
    void loadPacked_data();
    void loadPacked();
    void loadAll();
    void loadProjects();
    void loadProject_data();
    void loadProject();
    void loadProjectStopped();
    void loadPackage();
    void otherOrigin();
    void update();
    void updateRefused();
    void timeLeft();
    void inbox();
    void inboxOrder();
    void inboxRefuses_data();
    void inboxRefuses();
    void inboxDamaged_data();
    void inboxDamaged();
    void inboxCardFaults();
    void inboxAndDownload();
};

namespace {

QByteArray contents(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

QByteArray shipped(const char *name)
{
    return contents(QStringLiteral(OMNISPOOL_SOURCE_DATA "/") + QLatin1StringView(name));
}

QString vectors(const QString &name)
{
    return QStringLiteral(TIGERTAG_VECTORS "/") + name;
}

std::string onCard(const QString &name)
{
    return TigerData::Dir + ("/" + name.toStdString());
}

void fill(FakeCard *card)
{
    for (const QString &name : QDir(vectors(u"expected"_s)).entryList(QDir::Files))
        card->files[onCard(name)] = contents(vectors(u"expected/"_s + name)).toStdString();
}

bool isAsExpected(const FakeCard &card)
{
    FakeCard expected;
    fill(&expected);
    return card.files == expected.files;
}

// Until the list is there; number of pieces
int readAll(osd::Lists *lists, DataKind kind)
{
    int pieces = 0;
    for (bool ready = lists->prepare(kind); !ready; ready = lists->isReady(), ++pieces)
        lists->tick();
    return pieces;
}

std::string sha256(const std::string &data)
{
    return osc::toHex(osc::sha256(data));
}

using osc::database::Origin;
constexpr DataKind Archives[] = {DataKind::OpenSpool, DataKind::OpenPrintTag, DataKind::Bambu};
constexpr char ArchiveDate[] = "2026-01-02T03:04:05Z"; // of FakeArchive

std::string fileOf(DataKind kind)
{
    return osd::dataPath(osc::database::fileName(kind));
}

// What tools/parsers makes of tests/projects
std::string converted(DataKind kind)
{
    return contents(QStringLiteral(PROJECT_VECTORS "/expected/") + QLatin1StringView(osc::database::fileName(kind))).toStdString();
}

osd::DataJob jobFor(std::vector<DataKind> kinds, Origin origin)
{
    osd::DataJob job;
    job.kinds = std::move(kinds);
    job.origin = origin;
    return job;
}

// All TigerTag files as tools/pack_data.py packs them
std::string tigerPackage()
{
    std::string out = std::string("OSTIGER1") + ArchiveDate;
    QStringList names = QDir(vectors(u"expected"_s)).entryList(QDir::Files);
    names.removeOne(u"index.tsv"_s);
    names << u"index.tsv"_s;
    for (const QString &name : std::as_const(names)) {
        const QByteArray content = contents(vectors(u"expected/"_s + name));
        out += name.toStdString() + '\t' + std::to_string(content.size()) + '\n' + content.toStdString();
    }
    return out;
}

// All sources: tests/tigertag, tests/projects, branch "data"
struct FakeSource
{
    std::vector<std::string> asked;
    std::map<std::string, std::string> packed; // of the branch, by name
    std::map<std::string, std::string> archives; // by a part of their address
    std::size_t received = 0; // bytes, packed
    int rests = 0, stopsAtRest = -1; // steps without a download
    std::string failing; // part of an address
    int status = 200;    // of it
    osc::Text error;     // of it, after its first half
    bool stopped = false, stops = false; // while it loads
    std::vector<osd::DataProgress> progress;

    // Adds a file and its line of index.json
    void add(DataKind kind, const std::string &content, const std::string &date = "2099-01-02T03:04:05Z")
    {
        const std::string file = std::string(osc::database::name(kind)) + ".z";
        packed[file] = pack(content);
        m_index.insert(QLatin1StringView(osc::database::name(kind)),
                       QJsonObject{{u"file"_s, QString::fromStdString(file)}, {u"date"_s, QString::fromStdString(date)},
                                   {u"size"_s, qint64(content.size())}, {u"packed"_s, qint64(content.size() + 1)},
                                   {u"sha256"_s, QString::fromStdString(sha256(content))}});
        packed["index.json"] = QJsonDocument(m_index).toJson().toStdString();
    }

    // Its archive, to be changed
    std::string &addArchive(DataKind kind)
    {
        const bool spool = kind == DataKind::OpenSpool, print = kind == DataKind::OpenPrintTag;
        const QString folder = spool ? u"spoolmandb"_s : print ? u"openprinttagdb"_s : u"bambu"_s;
        FakeArchive archive(QStringLiteral(PROJECT_VECTORS "/") + folder);
        if (spool) // larger than the known size
            archive.files["LICENSE"] = QByteArray(300000, 'x');
        std::string &file = archives[spool ? "/SpoolmanDB/" : print ? "/openprinttag-database/" : "/Bambu-Lab-RFID-Library/"];
        file = pack(archive.tar().toStdString());
        return file;
    }

    osd::DataSource source()
    {
        osd::DataSource s;
        s.parse = corebridge::parseJsonObject;
        s.get = [this](const osc::tigerdb::Update::Next &file, const osd::DataSource::Take &take,
                       const std::function<void(std::size_t)> &got, int *code) {
            asked.push_back(file.url);
            const bool fails = !failing.empty() && file.url.find(failing) != std::string::npos;
            *code = fails ? status : 200;
            if (*code != 200)
                return osc::Text();
            std::string body;
            const std::string tiger = osc::tigerdb::SourceUrl, data = osc::database::SourceUrl;
            if (file.url.rfind(tiger, 0) == 0) {
                body = contents(vectors(u"source/database/"_s + QString::fromStdString(file.url.substr(tiger.size())))).toStdString();
            } else if (const auto it = packed.find(file.url.substr(std::min(data.size(), file.url.size()))); it != packed.end()) {
                body = it->second;
            } else if (const auto of = std::find_if(archives.begin(), archives.end(),
                                                    [&file](const auto &a) { return file.url.find(a.first) != std::string::npos; });
                       of != archives.end() && file.url.rfind(osc::database::ProjectsUrl, 0) == 0) {
                body = of->second;
            } else {
                *code = 404;
                return osc::Text();
            }
            const osd::DataSource::Take use = file.packed == osc::database::Loader::Next::Packed::None ? take : unpack(take);
            for (std::size_t at = 0; at < body.size(); at += 100) {
                if (fails && at > body.size() / 2) {
                    stopped = stops;
                    return error;
                }
                const std::size_t size = std::min<std::size_t>(100, body.size() - at);
                got(size);
                received += size;
                if (!use(body.data() + at, size))
                    break;
            }
            return osc::Text();
        };
        s.stop = [this] { return stopped; };
        s.rest = [this] { stopped = stopped || rests++ == stopsAtRest; };
        s.loaded = [this](const osd::DataProgress &p) { progress.push_back(p); };
        return s;
    }

private:
    QJsonObject m_index;
};

osd::DataReply loadTiger(FakeCard *card, const osc::tigerdb::Tables &current, FakeSource *web)
{
    return osd::loadData(card->storage(), {{DataKind::TigerTag}, {}, current, Origin::Projects}, web->source());
}

std::string errorOf(const osd::DataReply &reply)
{
    return reply.failed.empty() ? std::string() : reply.failed.front().error.render();
}

constexpr char NoNames[] = "";

} // namespace

// ---- Lists

void TestDeviceData::listsShipped_data()
{
    QTest::addColumn<int>("kind");
    QTest::newRow("OpenSpool") << int(DataKind::OpenSpool);
    QTest::newRow("OpenPrintTag") << int(DataKind::OpenPrintTag);
}

// Every entry of the files in data/, compared
void TestDeviceData::listsShipped()
{
    QFETCH(int, kind);
    const auto list = DataKind(kind);
    QByteArray file = shipped(osc::database::fileName(list));
    const qsizetype date = file.indexOf("\"updated\"");
    QVERIFY(date > 0 && date < 400);
    file.replace(file.indexOf('2', date), 4, "2099"); // newer than built in
    FakeCard card;
    card.files[osd::dataPath(osc::database::fileName(list))] = file.toStdString();
    osd::Lists lists(card.storage());
    QVERIFY(readAll(&lists, list) > 1);
    const fil::Table &t = lists.table(list);
    QVERIFY(&t != &fil::shipped());

    const QJsonArray makers = QJsonDocument::fromJson(file).object().value(u"manufacturers"_s).toArray();
    QCOMPARE(int(t.makerCount), int(makers.size()));
    int seen = 0;
    for (int m = 0; m < t.makerCount; ++m) {
        const QJsonObject maker = makers[m].toObject();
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
    }
    QCOMPARE(seen, int(t.colorCount));
}

// Read in place, without a JSON library
void TestDeviceData::brands()
{
    const std::string good =
        "{ \"name\" : \"A \\\"b\\\" \\\\ \\u00e9\\u20ac\\ud83c\\udfa8\\n\" , \"other\":{\"x\":[1,{}],\"y\":\"]}\"},\n"
        "\"materials\":[ \"PLA\" ,\"\"],\"colors\":[{},7,{\"material\":\"PLA\",\"temp\":[190,230.0],\"bed_temp\":[1,2,3],"
        "\"density\":1.24,\"weights\":[ ],\"diameters\":[1.75,2.85e0,12345678901],\"spool_weights\":{\"1000\":245.5},"
        "\"hex\":null,\"name\":true}]} ";
    fil::Brand brand;
    QVERIFY(fil::parseBrand(good, &brand));
    QCOMPARE(QString::fromStdString(brand.name), u"A \"b\" \\ \u00e9\u20ac\U0001f3a8\n"_s);
    QCOMPARE(brand.materials, (std::vector<std::string>{"PLA", ""}));
    QCOMPARE(int(brand.products.size()), 3);
    const fil::Product &p = brand.products[2];
    QCOMPARE(p.material, "PLA");
    QVERIFY(p.name.empty() && p.hex.empty() && p.weights.empty());
    QCOMPARE(p.minTemp + p.maxTemp, 420);
    QCOMPARE(p.minBed + p.maxBed, 0); // no pair
    QCOMPARE(p.density, 1.24);
    QCOMPARE(p.diameters, (std::vector<double>{1.75, 2.85, 12345678901.0}));
    QCOMPARE(p.spools, (std::vector<std::pair<int, double>>{{1000, 245.5}}));
    // Cut off anywhere
    for (std::size_t size = 0; size + 2 < good.size(); ++size) {
        fil::Brand cut;
        QVERIFY2(!fil::parseBrand(good.substr(0, size), &cut), good.substr(0, size).c_str());
    }
    for (const char *bad :
         {"[]", "7", "{}x", "{\"name\"}", "{\"name\" \"x\"}", "{name:\"x\"}", "{\"name\":\"x\",}", "{\"name\":\"x\"]",
          "{\"name\":x}", "{\"name\":\"\\x\"}", "{\"name\":\"\\u12\"}", "{\"name\":\"\\ud83c\"}", "{\"name\":\"\\udfa8\"}",
          "{\"name\":\"\xff\"}", "{\"colors\":[{\"density\":1x2}]}", "{\"colors\":[{\"density\":1-}]}",
          "{\"materials\":[\"a\" \"b\"]}", "{\"materials\":[,]}", "{\"colors\":[{\"name\":\"x\"]}"}) {
        fil::Brand none;
        QVERIFY2(!fil::parseBrand(bad, &none), bad);
    }
}

void TestDeviceData::listChoice()
{
    const std::string filaments = "/OmniSpool/filament_db.json", own = "/OmniSpool/openprinttag_db.json";
    const std::string maker = R"({"name":"%","materials":["PLA"],"colors":[{"name":"Red","material":"PLA","hex":"FF0000"}]})";
    const auto named = [&maker](const char *name) { return std::string(maker).replace(maker.find('%'), 1, name); };
    FakeCard card;
    osd::Lists lists(card.storage());
    const auto first = [&](DataKind kind) { return std::string(lists.table(kind).makers[0].name); };
    // None, or older than built in
    QVERIFY(lists.prepare(DataKind::OpenSpool) && lists.prepare(DataKind::OpenPrintTag));
    QCOMPARE(&lists.table(DataKind::OpenPrintTag), &fil::shipped());
    card.files[filaments] = listFile(named("Old"), "2020-01-02T03:04:05Z");
    QVERIFY(lists.prepare(DataKind::OpenSpool));
    QCOMPARE(lists.date(DataKind::OpenSpool), "2020-01-02T03:04:05Z");
    card.files[filaments] = listFile(named("Same"), fil::shippedDate());
    QVERIFY(lists.prepare(DataKind::OpenSpool));
    // Newer; OpenPrintTag has no own one yet
    card.files[filaments] = listFile(named("New"));
    QVERIFY(!lists.prepare(DataKind::OpenPrintTag) && !lists.isReady());
    QCOMPARE(&lists.table(DataKind::OpenSpool), &fil::shipped()); // until it is whole
    QCOMPARE(readAll(&lists, DataKind::OpenPrintTag), 1);
    QCOMPARE(first(DataKind::OpenPrintTag), "New");
    // Its own one; both stay in memory
    card.files[own] = listFile(named("Own"), "2020-01-02T03:04:05Z");
    QCOMPARE(readAll(&lists, DataKind::OpenPrintTag), 1);
    QCOMPARE(first(DataKind::OpenPrintTag), "Own");
    QCOMPARE(first(DataKind::OpenSpool), "New");
    QVERIFY(lists.prepare(DataKind::OpenSpool) && lists.prepare(DataKind::OpenPrintTag));
    // Another file, or told so
    card.files[own] = listFile(named("Next"), "2021-01-02T03:04:05Z");
    QCOMPARE(readAll(&lists, DataKind::OpenPrintTag), 1);
    QCOMPARE(first(DataKind::OpenPrintTag), "Next");
    lists.changed();
    QCOMPARE(readAll(&lists, DataKind::OpenPrintTag), 1);
    // Without the card what was read stays
    card.state = osd::Storage::State::NoCard;
    QVERIFY(lists.prepare(DataKind::OpenPrintTag));
    QCOMPARE(first(DataKind::OpenPrintTag), "Next");
    QVERIFY(lists.date(DataKind::OpenPrintTag).empty());
    card.state = osd::Storage::State::Ready;
    // The file is gone
    card.files.erase(own);
    card.files.erase(filaments);
    QVERIFY(lists.prepare(DataKind::OpenPrintTag) && lists.prepare(DataKind::OpenSpool));
    QCOMPARE(&lists.table(DataKind::OpenPrintTag), &fil::shipped());
}

// Loaded anew while a form reads it
void TestDeviceData::listReplaced()
{
    const auto file = [](int from, const char *date) {
        std::string makers;
        for (int i = from; i < 900; ++i)
            makers += std::string(i > from ? "," : "") + R"({"name":"Maker )" + std::to_string(i)
                      + R"(","materials":["PLA"],"colors":[{"name":"Red )" + std::to_string(i)
                      + R"(","material":"PLA","hex":"FF0000","temp":[190,230]}]})";
        return listFile(makers, date);
    };
    const std::string path = "/OmniSpool/openprinttag_db.json", before = file(5, "2099-01-02T03:04:05Z"),
                      after = file(0, "2099-01-03T03:04:05Z");
    const int pieces = int(before.size() / (32 * 1024)) + 1;
    QVERIFY(pieces > 2);
    for (int at = 1; at < pieces; ++at) {
        for (const bool told : {true, false}) {
            for (const bool gone : {false, true}) {
                FakeCard card;
                card.files[path] = before;
                osd::Lists lists(card.storage());
                QVERIFY(!lists.prepare(DataKind::OpenPrintTag));
                for (int i = 0; i < at; ++i)
                    lists.tick();
                QVERIFY(!lists.isReady());
                card.files[path] = after;
                if (gone)
                    card.files.erase(path);
                if (told)
                    lists.changed();
                while (!lists.isReady())
                    lists.tick();
                const fil::Table &t = lists.table(DataKind::OpenPrintTag);
                if (gone) {
                    QCOMPARE(&t, &fil::shipped());
                    continue;
                }
                QCOMPARE(int(t.makerCount), 900);
                QCOMPARE(lists.date(DataKind::OpenPrintTag), "2099-01-03T03:04:05Z");
                for (int m = 0; m < 900; ++m)
                    QCOMPARE(t.makers[m].name, "Maker " + std::to_string(m));
            }
        }
    }
}

// A bad value takes only itself along
void TestDeviceData::listLeavesOut()
{
    FakeCard card;
    card.files["/OmniSpool/openprinttag_db.json"] = listFile(
        R"({"name":"Acme","materials":["PLA"],"colors":[)"
        R"({"name":"Nine","material":"PLA","hex":"FF0000","weights":[1,2,3,4,5,6,7,8,9],"spool_weights":{"8":20,"9":30}},)"
        R"({"name":"Odd","material":"PLA","hex":"red","temp":[-1,99999],"weights":[70000,500],"spool_weights":{"500":0.05},)"
        R"("diameters":[1.755,1.75],"density":99},)"
        R"({"name":"Other","material":"ABS","hex":"00FF00"},)"
        R"({"name":7,"material":"PLA","hex":null,"weights":"x","spool_weights":[],"temp":[190]},"x"]})");
    osd::Lists lists(card.storage());
    readAll(&lists, DataKind::OpenPrintTag);
    const fil::Table &t = lists.table(DataKind::OpenPrintTag);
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
    QTest::addColumn<QByteArray>("file");
    const QByteArray good = QByteArray::fromStdString(
        listFile(R"({"name":"Acme","materials":["PLA"],"colors":[{"name":"Red","material":"PLA","hex":"FF0000"}]})"));
    QTest::newRow("cut") << good.chopped(5);
    QTest::newRow("cut early") << good.left(60);
    QTest::newRow("no makers") << QByteArray::fromStdString(listFile({}));
    QTest::newRow("no list") << QByteArray(R"({"updated":"2099-01-02T03:04:05Z","manufacturers":{}})");
    QTest::newRow("makers no objects") << QByteArray::fromStdString(listFile("1,2"));
    QTest::newRow("comma") << QByteArray(good).replace("]}]}", "]},]}");
    QTest::newRow("web page") << QByteArray("<html>\"updated\":\"2099-01-02T03:04:05Z\"</html>");
}

// Counts as not loaded: can be loaded again
void TestDeviceData::listDamaged()
{
    QFETCH(QByteArray, file);
    for (const DataKind kind : {DataKind::OpenSpool, DataKind::OpenPrintTag}) {
        FakeCard card;
        osc::Bytes &content = card.files[osd::dataPath(osc::database::fileName(kind))];
        content = file.toStdString();
        osd::Lists lists(card.storage());
        QVERIFY(!lists.date(kind).empty());
        readAll(&lists, kind);
        QCOMPARE(&lists.table(kind), &fil::shipped());
        QVERIFY(lists.date(kind).empty());
        QCOMPARE(readAll(&lists, kind), 0); // once
        content = listFile(R"({"name":"Acme","materials":["PLA"],"colors":[{"name":"Red","material":"PLA","hex":"FF0000"}]})");
        lists.changed();
        QVERIFY(!lists.date(kind).empty());
        readAll(&lists, kind);
        QCOMPARE(int(lists.table(kind).makerCount), 1);
        // Card pulled out on the way: no damage
        lists.changed();
        QVERIFY(!lists.prepare(kind));
        card.state = osd::Storage::State::NoCard;
        lists.tick();
        QVERIFY(lists.isReady());
        card.state = osd::Storage::State::Ready;
        QVERIFY(!lists.date(kind).empty());
    }
}

// Table numbers have 16 bits
void TestDeviceData::listTooLarge()
{
    FakeCard card;
    osd::Lists lists(card.storage());
    osc::Bytes &file = card.files["/OmniSpool/openprinttag_db.json"];
    const auto fillWith = [&file](int colors) {
        std::string makers;
        for (int left = colors; left > 0; left -= 1000) {
            makers += makers.empty() ? "" : ",";
            makers += R"({"name":"M","materials":["PLA"],"colors":[)";
            for (int i = 0; i < std::min(left, 1000); ++i)
                makers += std::string(i ? "," : "") + R"({"name":"R","material":"PLA"})";
            makers += "]}";
        }
        file = listFile(makers);
    };
    fillWith(65535);
    readAll(&lists, DataKind::OpenPrintTag);
    QCOMPARE(int(lists.table(DataKind::OpenPrintTag).colorCount), 65535);
    lists.changed();
    fillWith(65536);
    readAll(&lists, DataKind::OpenPrintTag);
    QVERIFY(lists.date(DataKind::OpenPrintTag).empty());
    // A maker longer than any
    file = listFile(R"({"name":")" + std::string(600000, 'x') + R"(","materials":[],"colors":[]})");
    lists.changed();
    readAll(&lists, DataKind::OpenPrintTag);
    QVERIFY(lists.date(DataKind::OpenPrintTag).empty());
}

// ---- Download

void TestDeviceData::load()
{
    FakeCard card;
    FakeSource web;
    osd::DataReply reply = loadTiger(&card, {}, &web);
    QVERIFY2(reply.failed.empty(), errorOf(reply).c_str());
    QVERIFY(reply.changed);
    QVERIFY(isAsExpected(card));
    QCOMPARE(web.asked.size(), 7U); // manifest, list, 3 tables, 2 brands
    QVERIFY(web.progress.back().total > 0 && web.progress.back().done == web.progress.back().total);
    // Nothing new: only the manifest
    TigerData data(card.storage(), NoNames);
    data.load();
    web.asked.clear();
    reply = loadTiger(&card, data.card(), &web);
    QVERIFY(reply.failed.empty() && !reply.changed);
    QCOMPARE(web.asked.size(), 1U);
    // Power lost while a file was replaced
    for (const QString &name : {u"index.tsv"_s, u"1.tsv"_s}) {
        card.files[onCard(name) + ".old"] = card.files[onCard(name)];
        card.files.erase(onCard(name));
        data.load();
        Product p;
        QVERIFY(data.hasProducts() && data.find(1, 16, &p));
        QVERIFY(isAsExpected(card));
    }
    // A file is gone
    card.files.erase(onCard(u"2.tsv"_s));
    reply = loadTiger(&card, data.card(), &web);
    QVERIFY(reply.failed.empty());
    QVERIFY(isAsExpected(card));
}

void TestDeviceData::loadBreaksOff()
{
    FakeCard card;
    FakeSource web;
    web.failing = "id_beta-2.json";
    web.error = osc::onlineText(osc::Online::Lost);
    for (const bool stops : {false, true}) {
        card.files.clear();
        web.stops = stops;
        web.stopped = false;
        const osd::DataReply reply = loadTiger(&card, {}, &web);
        QCOMPARE(reply.failed.empty(), stops); // nobody asks any more
        QVERIFY(!reply.changed);
        QCOMPARE(std::exchange(card.drops, 0), 1); // no file stays open
        // The first brand stays, the second is hidden
        TigerData data(card.storage(), NoNames);
        data.load();
        QVERIFY(data.hasProducts());
        QCOMPARE(data.card().files.size(), 1U);
        QCOMPARE(data.card().date, std::string(osc::tigerdb::PartialDate));
        Product p;
        QVERIFY(data.find(1, 16, &p));
        // The next time only the rest
        FakeSource rest;
        QVERIFY(loadTiger(&card, data.card(), &rest).failed.empty());
        QCOMPARE(rest.asked.size(), 6U);
        QVERIFY(isAsExpected(card));
    }
    // An update that breaks off keeps the brand
    TigerData data(card.storage(), NoNames);
    osc::Bytes &index = card.files[onCard(u"index.tsv"_s)];
    index.replace(index.find("2026-01-02"), 10, "2025-01-02");
    for (std::size_t at = 0; (at = index.find("file\t", at)) != std::string::npos; ++at) {
        const std::size_t sha = index.find('\t', index.find('\t', index.find('\t', at + 5) + 1) + 1) + 1;
        index[sha] = index[sha] == '0' ? '1' : '0';
    }
    data.load();
    web.stopped = web.stops = false;
    QVERIFY(!loadTiger(&card, data.card(), &web).failed.empty());
    const osc::tigerdb::Tables before = data.card();
    data.load();
    QCOMPARE(data.card().date, std::string("2025-01-02T03:04:05Z"));
    QCOMPARE(data.card().files.size(), 2U);
    QVERIFY(data.card().files[0].sha256 != before.files[0].sha256);
    QCOMPARE(data.card().files[1].sha256, before.files[1].sha256);
}

void TestDeviceData::loadFails()
{
    FakeSource web;
    web.failing = "manifest.json";
    web.status = 404;
    FakeCard card;
    QCOMPARE(errorOf(loadTiger(&card, {}, &web)), std::string("Download failed: HTTP 404"));
    QVERIFY(card.files.empty());
    web.failing.clear();
    card.room = 200;
    QCOMPARE(errorOf(loadTiger(&card, {}, &web)), std::string("The microSD card is full."));
    QVERIFY(card.files.empty());
    card.room = SIZE_MAX;
    card.fault = osd::Storage::Written::Failed;
    QCOMPARE(errorOf(loadTiger(&card, {}, &web)), std::string("The TigerTag data could not be saved."));
    QVERIFY(card.files.empty());
}

void TestDeviceData::loadPacked_data()
{
    QTest::addColumn<QString>("fault");
    QTest::addColumn<QString>("error"); // empty: loaded
    const QString bad = u"The data on the internet is incomplete. Try again later."_s;
    QTest::newRow("good") << QString() << QString();
    QTest::newRow("half") << u"half"_s << bad;
    QTest::newRow("other content") << u"flip"_s << bad;
    QTest::newRow("no zlib stream") << u"plain"_s << bad;
    QTest::newRow("too long") << u"long"_s << bad;
    QTest::newRow("no index") << u"index"_s << u"Download failed: HTTP 404"_s;
    QTest::newRow("bad index") << u"badindex"_s << bad;
    QTest::newRow("connection lost") << u"lost"_s << u"Download failed: connection lost"_s;
    QTest::newRow("stopped") << u"stop"_s << QString();
    QTest::newRow("card full") << u"full"_s << u"The microSD card is full."_s;
    QTest::newRow("card broken") << u"broken"_s << u"The data could not be saved."_s;
    QTest::newRow("card pulled out") << u"pulled"_s << u"The data could not be saved."_s;
}

// The old file stays until then
void TestDeviceData::loadPacked()
{
    QFETCH(QString, fault);
    QFETCH(QString, error);
    const std::string path = fakedevice::PackPath, old = "old", content(20000, 'x');
    FakeCard card;
    card.files[path] = old;
    FakeSource web;
    web.add(DataKind::Bambu, content);
    std::string &file = web.packed["bambu.z"];
    if (fault == "half"_L1)
        file.resize(file.size() / 2);
    else if (fault == "flip"_L1)
        file[9000] = 'y';
    else if (fault == "plain"_L1)
        file[0] = 'x';
    else if (fault == "long"_L1)
        file += "more";
    else if (fault == "index"_L1)
        web.packed.erase("index.json");
    else if (fault == "badindex"_L1)
        web.packed["index.json"] = R"({"bambu":{"file":"../x"}})";
    else if (fault == "full"_L1)
        card.room = 10000;
    else if (fault == "broken"_L1)
        card.fault = osd::Storage::Written::Failed;
    if (fault == "lost"_L1 || fault == "stop"_L1) {
        web.failing = "bambu.z";
        web.error = osc::onlineText(osc::Online::Lost);
        web.stops = fault == "stop"_L1;
    }
    osd::DataSource source = web.source();
    if (fault == "pulled"_L1) {
        source.loaded = [&card](const osd::DataProgress &p) {
            if (p.done > 10000)
                card.state = osd::Storage::State::NoCard;
        };
    }
    const osd::DataReply reply = osd::loadData(card.storage(), jobFor({DataKind::Bambu}, Origin::Branch), source);
    if (error.isEmpty() && fault.isEmpty()) {
        QVERIFY2(reply.failed.empty() && reply.changed, errorOf(reply).c_str());
        QVERIFY(card.files[path] == content);
        QCOMPARE(web.progress.back().done, content.size() + 1); // packed bytes
        QCOMPARE(web.progress.back().total, content.size() + 1);
        QCOMPARE(web.progress.back().kind, DataKind::Bambu);
        return;
    }
    QVERIFY(!reply.changed);
    QCOMPARE(QString::fromStdString(errorOf(reply)), error);
    QVERIFY(card.files[path] == old);
    QCOMPARE(card.files.size(), size_t(1));
}

// One after another; a failure stops none
void TestDeviceData::loadAll()
{
    FakeCard card;
    FakeSource web;
    web.add(DataKind::OpenSpool, "one");
    web.add(DataKind::OpenPrintTag, "two");
    web.add(DataKind::Bambu, "three");
    web.add(DataKind::TigerTag, tigerPackage(), ArchiveDate);
    const std::vector<DataKind> all{std::begin(osc::database::Kinds), std::end(osc::database::Kinds)};
    osd::DataJob job = jobFor(all, Origin::Branch);
    osd::DataReply reply = osd::loadData(card.storage(), job, web.source());
    QVERIFY2(reply.failed.empty() && reply.changed, errorOf(reply).c_str());
    QCOMPARE(card.files["/OmniSpool/filament_db.json"], "one");
    QCOMPARE(card.files["/OmniSpool/openprinttag_db.json"], "two");
    QCOMPARE(card.files[fakedevice::PackPath], "three");
    QVERIFY(card.files.count(onCard(u"index.tsv"_s)));
    std::vector<DataKind> order;
    for (const osd::DataProgress &p : web.progress) {
        if (order.empty() || order.back() != p.kind)
            order.push_back(p.kind);
    }
    QCOMPARE(order, job.kinds);
    // Only what is newer
    const std::size_t asked = web.asked.size();
    job.dates[0] = job.dates[1] = job.dates[3] = "2099-01-02T03:04:05Z";
    TigerData tiger(card.storage(), NoNames);
    tiger.load();
    job.dates[2] = tiger.card().date;
    job.tiger = tiger.card();
    reply = osd::loadData(card.storage(), job, web.source());
    QVERIFY(reply.failed.empty() && !reply.changed);
    QCOMPARE(web.asked.size() - asked, 4U);
    // Same reason: said once
    job = jobFor(all, Origin::Branch);
    web.failing = "tigertag.z";
    web.status = 500;
    web.packed["openspool.z"] = "x";
    web.packed["bambu.z"] = "x";
    reply = osd::loadData(card.storage(), job, web.source());
    QVERIFY(reply.changed);
    QCOMPARE(reply.failed.size(), 2U);
    QCOMPARE(reply.failed[0].kinds, (std::vector<DataKind>{DataKind::OpenSpool, DataKind::Bambu}));
    QCOMPARE(reply.failed[1].kinds, std::vector<DataKind>{DataKind::TigerTag});
    // Given up: the rest is not asked for
    web.asked.clear();
    web.stops = true;
    web.failing = "index.json";
    web.status = 200;
    reply = osd::loadData(card.storage(), job, web.source());
    QCOMPARE(web.asked.size(), 1U);
}

// Straight from the projects, converted here
void TestDeviceData::loadProjects()
{
    FakeCard card;
    FakeSource web;
    for (const DataKind kind : Archives)
        web.addArchive(kind);
    osd::DataJob job = jobFor({std::begin(osc::database::Kinds), std::end(osc::database::Kinds)}, Origin::Projects);
    osd::DataReply reply = osd::loadData(card.storage(), job, web.source());
    QVERIFY2(reply.failed.empty() && reply.changed, errorOf(reply).c_str());
    for (const DataKind kind : Archives)
        QVERIFY2(card.files[fileOf(kind)] == converted(kind), osc::database::name(kind));
    TigerData tiger(card.storage(), NoNames);
    tiger.load();
    QVERIFY(tiger.hasProducts());
    for (const std::string &url : web.asked)
        QVERIFY2(url.rfind(osc::database::SourceUrl, 0) != 0, url.c_str());
    // The bar goes on until the work ends
    QVERIFY(web.rests >= 6);
    for (const DataKind kind : Archives) {
        std::size_t done = 0, total = 0;
        for (const osd::DataProgress &p : web.progress) {
            if (p.kind != kind)
                continue;
            QVERIFY(p.done >= done && p.done < p.total && (total == 0 || p.total == total));
            done = p.done;
            total = p.total;
        }
        QVERIFY(done > total / 2);
    }
    // Nothing newer: only the start of each
    for (const DataKind kind : osc::database::Kinds)
        job.dates[std::size_t(kind)] = kind == DataKind::TigerTag ? tiger.card().date : osd::dataDate(card.storage(), kind);
    QCOMPARE(job.dates[0], ArchiveDate);
    job.kinds = {std::begin(Archives), std::end(Archives)};
    web.received = 0;
    const auto before = card.files;
    reply = osd::loadData(card.storage(), job, web.source());
    QVERIFY(reply.failed.empty() && !reply.changed);
    QVERIFY(web.received <= 3 * 1600);
    QVERIFY(card.files == before);
}

void TestDeviceData::loadProject_data()
{
    QTest::addColumn<int>("kind");
    QTest::addColumn<QString>("fault");
    QTest::addColumn<QString>("error"); // empty: given up
    const QString bad = u"The data on the internet is incomplete. Try again later."_s;
    for (const DataKind kind : Archives) {
        const auto row = [kind](const char *fault, const QString &error) {
            QTest::addRow("%s %s", osc::database::name(kind), fault) << int(kind) << QString::fromLatin1(fault) << error;
        };
        row("half", bad);
        row("without its end", bad);
        row("damaged", bad);
        row("no gzip", bad);
        row("empty", bad);
        row("missing", u"Download failed: HTTP 404"_s);
        row("lost", u"Download failed: connection lost"_s);
        row("stopped", QString());
        row("card full", u"The microSD card is full."_s);
        row("card broken", u"The data could not be saved."_s);
        row("card pulled out", u"The data could not be saved."_s);
    }
}

// The old file stays
void TestDeviceData::loadProject()
{
    QFETCH(int, kind);
    QFETCH(QString, fault);
    QFETCH(QString, error);
    const auto of = DataKind(kind);
    FakeCard card;
    card.files[fileOf(of)] = "old";
    FakeSource web;
    std::string &file = web.addArchive(of);
    const std::string address = web.archives.begin()->first;
    if (fault == "half"_L1)
        file.resize(file.size() / 2);
    else if (fault == "without its end"_L1)
        file.resize(file.size() - 1024);
    else if (fault == "damaged"_L1)
        file[1541] ^= 1;
    else if (fault == "no gzip"_L1)
        file[0] = 'x';
    else if (fault == "empty"_L1)
        file.clear();
    else if (fault == "missing"_L1)
        web.archives.clear();
    else if (fault == "card full"_L1)
        card.room = 100;
    else if (fault == "card broken"_L1)
        card.fault = osd::Storage::Written::Failed;
    if (fault == "lost"_L1 || fault == "stopped"_L1) {
        web.failing = address;
        web.error = osc::onlineText(osc::Online::Lost);
        web.stops = fault == "stopped"_L1;
    }
    osd::DataSource source = web.source();
    if (fault == "card pulled out"_L1)
        source.rest = [&card] { card.state = osd::Storage::State::NoCard; };
    const osd::DataReply reply = osd::loadData(card.storage(), jobFor({of}, Origin::Projects), source);
    QVERIFY(!reply.changed);
    QCOMPARE(QString::fromStdString(errorOf(reply)), error);
    QCOMPARE(card.files, (std::map<std::string, osc::Bytes>{{fileOf(of), "old"}}));
}

// Before each step after the download
void TestDeviceData::loadProjectStopped()
{
    for (const DataKind kind : Archives) {
        int steps = 0;
        for (int stop = 0; stop <= steps; ++stop) {
            FakeCard card;
            card.files[fileOf(kind)] = "old";
            FakeSource web;
            web.addArchive(kind);
            web.stopsAtRest = stop;
            const osd::DataJob job = jobFor({kind, DataKind::TigerTag}, Origin::Projects);
            const osd::DataReply reply = osd::loadData(card.storage(), job, web.source());
            steps = web.rests;
            if (!web.stopped)
                break;
            QVERIFY(reply.failed.empty() && !reply.changed);
            QCOMPARE(card.drops, 1);
            QCOMPARE(web.asked.size(), 1U); // nothing after it
            QCOMPARE(card.files, (std::map<std::string, osc::Bytes>{{fileOf(kind), "old"}}));
        }
        QVERIFY(steps >= 2); // sorting and writing
    }
}

// TigerTag of the branch
void TestDeviceData::loadPackage()
{
    FakeCard card;
    FakeSource web;
    const std::string package = tigerPackage();
    web.add(DataKind::TigerTag, package, ArchiveDate);
    osd::DataJob job = jobFor({DataKind::TigerTag}, Origin::Branch);
    osd::DataReply reply = osd::loadData(card.storage(), job, web.source());
    QVERIFY2(reply.failed.empty() && reply.changed, errorOf(reply).c_str());
    QVERIFY(isAsExpected(card));
    QCOMPARE(web.asked.size(), 2U);
    TigerData tiger(card.storage(), NoNames);
    tiger.load();
    job.dates[std::size_t(DataKind::TigerTag)] = tiger.card().date;
    job.tiger = tiger.card();
    reply = osd::loadData(card.storage(), job, web.source());
    QVERIFY(reply.failed.empty() && !reply.changed);
    QCOMPARE(web.asked.size(), 3U);
    // Breaks off: the index stays the old one
    job.dates = {};
    std::string &file = web.packed["tigertag.z"];
    for (const char *fault : {"half", "stopped", "card full", "card broken"}) {
        const std::string is = fault;
        card.files = {{onCard(u"index.tsv"_s), "old"}};
        file = pack(is == "half" ? package.substr(0, package.size() / 2) : package);
        web.failing = is == "stopped" ? "tigertag.z" : "";
        web.stops = is == "stopped";
        web.stopped = false;
        card.room = is == "card full" ? 200 : SIZE_MAX;
        card.fault = is == "card broken" ? osd::Storage::Written::Failed : osd::Storage::Written::Ok;
        reply = osd::loadData(card.storage(), job, web.source());
        QVERIFY2(!reply.changed && reply.failed.empty() == web.stops, fault);
        QCOMPARE(card.files[onCard(u"index.tsv"_s)], "old");
    }
}

// What one loads the other goes on with
void TestDeviceData::otherOrigin()
{
    FakeCard card;
    FakeSource web;
    TigerData tiger(card.storage(), NoNames);
    const auto load = [&](DataKind kind, Origin origin) {
        tiger.load();
        osd::DataJob job = jobFor({kind}, origin);
        job.tiger = tiger.card();
        const std::string products = tiger.hasProducts() ? tiger.card().date : std::string();
        job.dates[std::size_t(kind)] = kind == DataKind::TigerTag ? products : osd::dataDate(card.storage(), kind);
        web.asked.clear();
        const osd::DataReply reply = osd::loadData(card.storage(), job, web.source());
        return reply.failed.empty() && reply.changed;
    };
    for (const DataKind kind : Archives) {
        web.addArchive(kind);
        web.add(kind, "", ArchiveDate); // empty: nobody asks for it
        QVERIFY(load(kind, Origin::Projects) && !load(kind, Origin::Branch));
        QCOMPARE(web.asked.size(), 1U);
        web.add(kind, kind == DataKind::Bambu ? fakedevice::packFile("{}", {}, "2099-01-02T03:04:05Z") : listFile(""));
        QVERIFY(load(kind, Origin::Branch) && !load(kind, Origin::Projects));
        QCOMPARE(osd::dataDate(card.storage(), kind), "2099-01-02T03:04:05Z");
    }
    web.add(DataKind::TigerTag, tigerPackage(), ArchiveDate);
    QVERIFY(load(DataKind::TigerTag, Origin::Branch) && !load(DataKind::TigerTag, Origin::Projects));
    QCOMPARE(web.asked.size(), 1U); // the manifest
    // Single files broken off: the package has all
    for (const QString &name : {u"index.tsv"_s, u"1.tsv"_s, u"2.tsv"_s})
        card.files.erase(onCard(name));
    web.failing = "id_beta-2.json";
    web.error = osc::onlineText(osc::Online::Lost);
    QVERIFY(!load(DataKind::TigerTag, Origin::Projects));
    QVERIFY(card.files.count(onCard(u"index.tsv"_s)) && !card.files.count(onCard(u"2.tsv"_s)));
    QVERIFY(load(DataKind::TigerTag, Origin::Branch));
    QCOMPARE(card.files[onCard(u"2.tsv"_s)], contents(vectors(u"expected/2.tsv"_s)).toStdString());
    tiger.load();
    QCOMPARE(tiger.card().date, ArchiveDate);
}

void TestDeviceData::update()
{
    FakeCard card;
    TigerData tiger(card.storage(), NoNames);
    osd::Lists lists(card.storage());
    FakePort port;
    osd::Databases data(port.port(), card.storage(), &lists, &tiger);
    data.tick(0);
    QCOMPARE(data.view().state, DataView::State::Idle);
    data.start({DataKind::TigerTag, DataKind::Bambu}, true);
    QCOMPARE(data.view().state, DataView::State::Loading);
    data.start({DataKind::Bambu}, true); // once
    QCOMPARE(port.starts, 1);
    QCOMPARE(port.job.kinds.size(), 2U);
    QVERIFY(port.job.tiger.date.empty() && port.job.dates[3].empty());
    QCOMPARE(port.job.dates[0], fil::shippedDate());
    const unsigned revision = data.revision();
    port.progress = {DataKind::TigerTag, 5, 10};
    data.tick(0);
    QCOMPARE(data.view().progress.done, 5U);
    QCOMPARE(data.view().progress.total, 10U);
    QCOMPARE(data.revision(), revision);
    // Next one: the first has its date
    fill(&card);
    port.progress = {DataKind::Bambu, 0, 0};
    data.tick(0);
    QVERIFY(data.revision() != revision);
    QCOMPARE(data.entry(DataKind::TigerTag).date, "2026-01-02T03:04:05Z");
    card.files[fakedevice::PackPath] = fakedevice::packFile("{}");
    port.reply = osd::DataReply{true, {}};
    data.tick(0);
    QCOMPARE(data.view().state, DataView::State::Done);
    QVERIFY(data.view().changed);
    QCOMPARE(data.entry(DataKind::Bambu).date, "2026-01-02T03:04:05Z");
    QVERIFY(tiger.hasProducts());
    // Again, given up
    data.start({DataKind::TigerTag}, true);
    QCOMPARE(port.job.tiger.date, std::string("2026-01-02T03:04:05Z"));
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

void TestDeviceData::updateRefused()
{
    FakeCard card;
    TigerData tiger(card.storage(), NoNames);
    osd::Lists lists(card.storage());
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
    // A damaged list is loaded again
    card.files["/OmniSpool/openprinttag_db.json"] = listFile("1");
    data.start({DataKind::OpenPrintTag}, true);
    QVERIFY(!port.job.dates[1].empty());
    data.cancel();
    readAll(&lists, DataKind::OpenPrintTag);
    data.start({DataKind::OpenPrintTag}, true);
    QVERIFY(port.job.dates[1].empty());
}

// Anew for each file
void TestDeviceData::timeLeft()
{
    FakeCard card;
    TigerData tiger(card.storage(), NoNames);
    osd::Lists lists(card.storage());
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

void TestDeviceData::inbox()
{
    FakeCard card;
    osd::DataClaim claim;
    DataInbox inbox(card.storage(), unpack, &claim);
    const std::string content(5000, 'c'), packed = pack(content);
    for (const char *name : {"bambu_dumps.bin", "filament_db.json", "openprinttag_db.json", "tigertag/12.tsv", "tigertag/index.tsv"}) {
        const DataInbox::Answer begun = inbox.begin(name, content.size(), packed.size(), sha256(content));
        QVERIFY2(!begun.code, begun.message.c_str());
        QVERIFY(inbox.runs() && claim.isTaken());
        QCOMPARE(inbox.progress().progress.total, packed.size());
        for (std::size_t at = 0; at < packed.size(); at += 2048) {
            const DataInbox::Answer answer = inbox.add(at, packed.data() + at, std::min<std::size_t>(2048, packed.size() - at));
            QVERIFY2(!answer.code, answer.message.c_str());
            QCOMPARE(inbox.offset(), std::min<std::size_t>(at + 2048, packed.size()));
            QCOMPARE(inbox.progress().progress.done, inbox.offset());
        }
        QVERIFY(!inbox.runs() && !claim.isTaken());
        QVERIFY(card.files["/OmniSpool/" + std::string(name)] == content);
    }
    QCOMPARE(inbox.progress().begun, 5U);
    QCOMPARE(inbox.progress().saved, 5U);
    QCOMPARE(inbox.progress().progress.kind, DataKind::TigerTag);
    QCOMPARE(card.files.size(), size_t(5));
}

// Twice, too early, none begun
void TestDeviceData::inboxOrder()
{
    FakeCard card;
    osd::DataClaim claim;
    DataInbox inbox(card.storage(), unpack, &claim);
    QCOMPARE(inbox.add(0, "Z", 1).code, SP_ERR_INVALID_ARGUMENT);
    const std::string content = "0123456789", packed = pack(content);
    QVERIFY(!inbox.begin("filament_db.json", content.size(), packed.size(), sha256(content)).code);
    QVERIFY(!inbox.add(0, packed.data(), 4).code);
    QVERIFY(!inbox.add(0, packed.data(), 4).code);
    QCOMPARE(inbox.offset(), 4U);
    QVERIFY(!inbox.add(8, packed.data() + 8, 3).code);
    QCOMPARE(inbox.offset(), 4U);
    // More than announced, or nothing: refused, goes on
    QCOMPARE(inbox.add(4, packed.data(), 8).code, SP_ERR_INVALID_ARGUMENT);
    QCOMPARE(inbox.add(4, packed.data(), 0).code, SP_ERR_INVALID_ARGUMENT);
    QVERIFY(inbox.runs());
    QVERIFY(!inbox.add(4, packed.data() + 4, 7).code);
    QCOMPARE(card.files["/OmniSpool/filament_db.json"], content);
    // Another start gives up the one before
    QVERIFY(!inbox.begin("filament_db.json", 3, 4, sha256("new")).code);
    QVERIFY(!inbox.begin("openprinttag_db.json", 3, 4, sha256("new")).code);
    QVERIFY(!inbox.add(0, "Znew", 4).code);
    QCOMPARE(card.files["/OmniSpool/filament_db.json"], content);
    QCOMPARE(card.files["/OmniSpool/openprinttag_db.json"], "new");
    // The PC gives up
    QVERIFY(!inbox.begin("filament_db.json", 3, 4, sha256("new")).code);
    QVERIFY(!inbox.add(0, "Zn", 2).code);
    inbox.drop();
    QVERIFY(!inbox.runs() && !claim.isTaken() && !inbox.progress().runs);
    QCOMPARE(inbox.add(2, "ew", 2).code, SP_ERR_INVALID_ARGUMENT);
    QCOMPARE(card.files["/OmniSpool/filament_db.json"], content);
}

void TestDeviceData::inboxRefuses_data()
{
    QTest::addColumn<QString>("name");
    QTest::addColumn<qint64>("size");
    QTest::addColumn<qint64>("packed");
    QTest::addColumn<QString>("hash");
    const QString hash(64, u'a');
    for (const char *name : {"", "device-key.txt", "ca.pem", "../filament_db.json", "/OmniSpool/filament_db.json", "tigertag/x.tsv",
                             "tigertag/../ca.pem", "bambu_scans/3A1C6DAE.json", "Filament_db.json", "tigertag/1.tsv.old"})
        QTest::newRow(name) << QString::fromLatin1(name) << qint64(3) << qint64(4) << hash;
    const QString good = u"filament_db.json"_s;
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
    DataInbox inbox(card.storage(), unpack, &claim);
    QCOMPARE(inbox.begin(name.toStdString(), std::size_t(size), std::size_t(packed), hash.toStdString()).code, SP_ERR_INVALID_ARGUMENT);
    QVERIFY(!inbox.runs() && !claim.isTaken() && card.files.empty());
    QCOMPARE(inbox.progress().begun, 0U);
}

void TestDeviceData::inboxDamaged_data()
{
    QTest::addColumn<QByteArray>("packed");
    QTest::addColumn<int>("size");
    QTest::newRow("no zlib stream") << QByteArray("x12345") << 5;
    QTest::newRow("other content") << QByteArray("Z12344") << 5;
    QTest::newRow("too short") << QByteArray("Z1234") << 5;
    QTest::newRow("too long") << QByteArray("Z123456") << 5;
}

void TestDeviceData::inboxDamaged()
{
    QFETCH(QByteArray, packed);
    QFETCH(int, size);
    FakeCard card;
    osc::Bytes &old = card.files["/OmniSpool/filament_db.json"];
    old = "old";
    osd::DataClaim claim;
    DataInbox inbox(card.storage(), unpack, &claim);
    QVERIFY(!inbox.begin("filament_db.json", std::size_t(size), std::size_t(packed.size()), sha256("12345")).code);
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
    using Written = osd::Storage::Written;
    FakeCard card;
    osc::Bytes &old = card.files["/OmniSpool/filament_db.json"];
    old = "old";
    osd::DataClaim claim;
    DataInbox inbox(card.storage(), unpack, &claim);
    const std::string content(10000, 'c'), packed = pack(content);
    const auto begin = [&] { return inbox.begin("filament_db.json", content.size(), packed.size(), sha256(content)); };
    card.state = osd::Storage::State::NoCard;
    DataInbox::Answer answer = begin();
    QCOMPARE(answer.code, SP_ERR_NO_STORAGE);
    QCOMPARE(answer.message, osd::cardError(card.state).render());
    card.state = osd::Storage::State::Ready;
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
    card.state = osd::Storage::State::NoCard;
    QCOMPARE(inbox.add(5000, packed.data() + 5000, packed.size() - 5000).code, SP_ERR_WRITE_FAILED);
    card.state = osd::Storage::State::Ready;
    // Only when it is saved
    QVERIFY(!begin().code);
    QVERIFY(!inbox.add(0, packed.data(), packed.size() - 1).code);
    card.fault = Written::Failed;
    QCOMPARE(inbox.add(packed.size() - 1, "c", 1).code, SP_ERR_WRITE_FAILED);
    QVERIFY(!inbox.runs() && !claim.isTaken());
    QCOMPARE(old, "old");
}

void TestDeviceData::inboxAndDownload()
{
    FakeCard card;
    osd::DataClaim claim;
    DataInbox inbox(card.storage(), unpack, &claim);
    QVERIFY(claim.take()); // from the internet
    QCOMPARE(inbox.begin("filament_db.json", 3, 4, sha256("new")).code, SP_ERR_BUSY);
    inbox.drop();
    QVERIFY(claim.isTaken()); // not its own one
    claim.free();
    QVERIFY(!inbox.begin("filament_db.json", 3, 4, sha256("new")).code);
    QVERIFY(!claim.take());
}

QTEST_GUILESS_MAIN(TestDeviceData)
#include "tst_devicedata.moc"

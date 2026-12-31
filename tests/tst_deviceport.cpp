#include "fakearchive.h"
#include "fakecard.h"
#include "fakecjson.h"
#include "fakeesp.h"
#include "fakeoriginals.h"
#include "fakeosu.h"

#include <OsdAudio.h>
#include <OsdDataLoad.h>
#include <OsdHttp.h>
#include <OsdJson.h>
#include <OsdKdf.h>
#include <OsdLink.h>
#include <OsdMemory.h>
#include <OsdOta.h>
#include <OsdPanel.h>
#include <OsdRadio.h>
#include <OsdScroll.h>
#include <OsdSd.h>
#include <OsdSounds.h>
#include <OsdUnpack.h>
#include <OsdVault.h>

#include <OscProtocol.h>
#include <OscTigerDb.h>

#include <lvgl.h>
#include <sodium.h>

#include <QDir>
#include <QFile>
#include <QMessageAuthenticationCode>
#include <QTemporaryDir>
#include <QtTest>

#include <algorithm>
#include <arpa/inet.h>
#include <cerrno>
#include <clocale>
#include <numeric>
#include <thread>

using namespace Qt::StringLiterals;
using osc::JsonValue;
using osc::spoolman::Response;
using osd::Storage;
using Read = Storage::Read;
using Written = Storage::Written;

Q_DECLARE_METATYPE(FakeAnswer)

// ESP32 layer of the display boards, on fakeesp.h
class TestDevicePort : public QObject
{
    Q_OBJECT

private slots:
    void init();

    void jsonObjects_data();
    void jsonObjects();
    void jsonMembers();
    void jsonDump();
    void jsonSpools();
    void jsonScan_data();
    void jsonScan();
    void jsonLines_data();
    void jsonLines();
    void jsonPasswords();

    void storage_data();
    void storage();
    void storageInPieces_data();
    void storageInPieces();
    void storageExtends_data();
    void storageExtends();
    void storageRecovers_data();
    void storageRecovers();
    void storageList_data();
    void storageList();
    void storageFaults_data();
    void storageFaults();
    void cardMounts();
    void cardFormats();
    void cardChecksFiles();
    void cardPulledWhileWriting();
    void cardFailsAtTheEnd();
    void cardBlocks();

    void vaultSeals();
    void vaultRandom();
    void vaultRecords();
    void kdf();

    void linkLines();
    void linkFull();
    void linkWithoutScreens();
    void listMemory();

    void httpNoTask(); // first: the task stays
    void httpAnswer();
    void httpSends();
    void httpBodyLimit();
    void httpLists_data();
    void httpLists();
    void httpCatalog_data();
    void httpCatalog();
    void httpNoList();
    void httpErrors_data();
    void httpErrors();
    void httpSlow_data();
    void httpSlow();
    void httpOwnAuthority();
    void httpGivenUp();

    void unpacks_data();
    void unpacks();
    void unpacksDamaged_data();
    void unpacksDamaged();
    void dataLoads_data();
    void dataLoads();
    void dataUpdates();
    void dataConnections();
    void dataSingles();
    void dataSinglesLimit();
    void dataMemory();
    void dataAgain();
    void dataSinglesFail_data();
    void dataSinglesFail();
    void dataFails_data();
    void dataFails();
    void dataEndedConnection();
    void dataNotSaved_data();
    void dataNotSaved();
    void dataAfterError();
    void dataGivenUp_data();
    void dataGivenUp();
    void dataRefused();
    void oneHandshake();
    void tlsMemory();

    void otaLooks();
    void otaInstalls();
    void otaGivenUp();
    void otaNote();

    void radioStarts();
    void radioEvents();
    void radioFinds();
    void radioJoins();

    void audio();

    void panelStarts();
    void panelDraws();
    void panelTouch();
    void panelSleeps();
    void panelBrightness();
    void panelScrolls();
};

int sdSync(int file); // of fakesdcard.h

namespace {

FakeEsp &esp()
{
    return fakeEsp();
}

QByteArray contents(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

osc::Bytes hmac(const osc::Bytes &key, const osc::Bytes &data)
{
    return QMessageAuthenticationCode::hash(QByteArray::fromStdString(data), QByteArray::fromStdString(key),
                                            QCryptographicHash::Sha256)
        .toStdString();
}

// OsdSd.cpp or the fake of other tests
struct Card
{
    explicit Card(bool real) : m_real(real)
    {
        if (real) {
            esp().sdDir = m_dir.path().toStdString();
            storage = osd::sdStorage();
        } else {
            storage = m_fake.storage();
        }
        if (storage.state() != Storage::State::Ready)
            qFatal("no card");
    }
    ~Card()
    {
        if (!m_real)
            return;
        storage.drop();
        esp().sdDir.clear();
    }
    QString disk(const std::string &path) const { return m_dir.path() + QString::fromStdString(path); }

    void put(const std::string &path, const osc::Bytes &content)
    {
        if (!m_real) {
            m_fake.files[path] = content;
            return;
        }
        QDir().mkpath(QFileInfo(disk(path)).path());
        QFile f(disk(path));
        QVERIFY(f.open(QIODevice::WriteOnly));
        QCOMPARE(f.write(content.data(), qint64(content.size())), qint64(content.size()));
    }
    bool has(const std::string &path) const
    {
        return m_real ? QFileInfo::exists(disk(path)) : m_fake.files.count(path) != 0;
    }
    osc::Bytes get(const std::string &path) const
    {
        return m_real ? contents(disk(path)).toStdString() : m_fake.files.at(path);
    }
    // Any write after count bytes fails
    void fail(Written how)
    {
        m_fake.fault = how;
        esp().sdRoom = how == Written::Full ? 10 : SIZE_MAX;
        esp().sdBroken = false;
        esp().sdFlips = how == Written::Failed;
    }
    void pull()
    {
        m_fake.state = Storage::State::NoCard;
        esp().sdGone = true;
    }

    Storage storage;

private:
    bool m_real;
    QTemporaryDir m_dir;
    fakedevice::CardFiles m_fake;
};

void bothCards()
{
    QTest::addColumn<bool>("real");
    QTest::newRow("OsdSd") << true;
    QTest::newRow("fake") << false;
}

bool until(const std::function<bool()> &reached)
{
    return QTest::qWaitFor(reached, 20000);
}

// Of a Spoolman request
std::unique_ptr<osd::Http::Call> call(const std::string &path = "/api/v1/info", bool secure = false)
{
    auto c = std::make_unique<osd::Http::Call>();
    c->server.secure = secure;
    c->server.host = "spool.example";
    c->request.verb = "GET";
    c->request.path = path;
    return c;
}

osd::Http::Reply ask(std::unique_ptr<osd::Http::Call> c)
{
    const osd::Http http = osd::httpClient();
    osd::Http::Reply reply;
    http.send(std::move(c));
    if (!until([&] { return http.next(&reply); }))
        qWarning("no reply");
    return reply;
}

FakeAnswer answer(std::vector<std::string> pieces, int status = 200)
{
    FakeAnswer a;
    a.status = status;
    a.pieces = std::move(pieces);
    return a;
}

osc::Bytes bigEndian(int value)
{
    return {char(value >> 8), char(value)};
}

constexpr char Certificate[] = "-----BEGIN CERTIFICATE-----\nmade up\n-----END CERTIFICATE-----\n";

} // namespace

void TestDevicePort::init()
{
    QVERIFY(until([] { return esp().openClients == 0; }));
    const std::lock_guard<std::recursive_mutex> lock(esp().lock);
    esp().noTasks = false;
    esp().sdMount = ESP_OK;
    esp().sdGone = esp().sdBroken = esp().sdFlips = false;
    esp().sdRoom = SIZE_MAX;
    esp().onSdWrite = {};
    esp().freePsram = 6800000;
    esp().sdZero = false;
    esp().sdSyncError = 0;
    esp().sdFailingRename = 0;
    esp().nvs.clear();
    esp().nvsOpened.clear();
    esp().nvsFails = esp().nvsFull = false;
    esp().preferences.clear();
    esp().wifi.clear();
    esp().wifiWorks = {};
    esp().hosts = {"spool.example"};
    esp().answers.clear();
    esp().requests.clear();
    esp().connections = 0;
    esp().server = {};
    esp().onRead = {};
    fakeJsonFreed = nullptr;
}

// ---- JSON

void TestDevicePort::jsonObjects_data()
{
    QTest::addColumn<QByteArray>("json");
    QTest::addColumn<bool>("good");
    const auto deep = [](int levels) {
        return "{\"a\":" + QByteArray(levels - 1, '[') + QByteArray(levels - 1, ']') + "}";
    };
    QTest::newRow("empty object") << "{}"_ba << true;
    QTest::newRow("white space behind") << "{\"a\":1} \r\n\t"_ba << true;
    QTest::newRow("16 levels") << deep(16) << true;
    QTest::newRow("17 levels") << deep(17) << false;
    QTest::newRow("brackets in a string") << "{\"a\":\"" + QByteArray(40, '[') + "\"}" << true;
    QTest::newRow("brackets behind a quote in a string") << "{\"a\":\"\\\"" + QByteArray(40, '{') + "\"}" << true;
    QTest::newRow("levels side by side") << "{\"a\":[" + QByteArray("[],").repeated(40) + "[]]}" << true;
    QTest::newRow("UTF-8") << "{\"a\":\"\xC3\xA4\"}"_ba << true;
    QTest::newRow("Latin-1") << "{\"a\":\"\xE4\"}"_ba << false;
    QTest::newRow("half a character") << "{\"a\":\"\xC3\"}"_ba << false;
    QTest::newRow("escaped pair") << "{\"a\":\"\\ud83d\\ude00\"}"_ba << true;
    QTest::newRow("first half of a pair") << "{\"a\":\"\\ud83d\"}"_ba << false;
    QTest::newRow("second half of a pair") << "{\"a\":\"\\ude00\"}"_ba << false;
    QTest::newRow("no pair") << "{\"a\":\"\\ud83d\\u00e4\"}"_ba << false;
    QTest::newRow("escape too short") << "{\"a\":\"\\u00e\"}"_ba << false;
    QTest::newRow("list") << "[1]"_ba << false;
    QTest::newRow("number") << "1"_ba << false;
    QTest::newRow("nothing") << ""_ba << false;
    QTest::newRow("cut off") << "{\"a\":1"_ba << false;
    QTest::newRow("text behind") << "{\"a\":1}x"_ba << false;
    QTest::newRow("second object") << "{\"a\":1}{}"_ba << false;
    QTest::newRow("zero behind") << QByteArray("{\"a\":1}\0", 8) << false;
}

void TestDevicePort::jsonObjects()
{
    QFETCH(const QByteArray, json);
    QFETCH(const bool, good);
    osc::JsonObject object = {{"before", osc::jsonBool(true)}};
    QCOMPARE(osd::json::parseObject(json.toStdString(), &object), good);
    if (!good)
        QCOMPARE(object.size(), std::size_t(1)); // unchanged
    else
        QVERIFY(object.empty() || object[0].first == "a");
    QCOMPARE(fakeJsonItems(), 0);
}

void TestDevicePort::jsonMembers()
{
    osc::JsonObject o;
    QVERIFY(osd::json::parseObject(R"({"s":"x\n","i":42,"n":-7,"f":0.1,"g":1.75,"e":1e3,"b":123456789012,"h":1e300,"huge":1e999,)"
                                   R"("t":true,"no":false,"z":null,"l":[1],"o":{},"u":"\u00e4\u20AC\ud83d\ude00"})", &o));
    const auto text = [&o](const char *key) { return osc::jsonValue(o, key).text; };
    const auto kind = [&o](const char *key) { return osc::jsonValue(o, key).kind; };
    QCOMPARE(text("s"), std::string("x\n"));
    QCOMPARE(text("u"), std::string("\xC3\xA4\xE2\x82\xAC\xF0\x9F\x98\x80"));
    QCOMPARE(text("i"), std::string("42"));
    QCOMPARE(text("n"), std::string("-7"));
    QCOMPARE(text("f"), std::string("0.1"));
    QCOMPARE(text("g"), std::string("1.75"));
    QCOMPARE(text("e"), std::string("1000"));
    QCOMPARE(text("b"), std::string("123456789012"));
    QCOMPARE(text("h"), std::string("1e+300"));
    QCOMPARE(text("t"), std::string("true"));
    QCOMPARE(text("no"), std::string("false"));
    for (const char *key : {"huge", "z", "l", "o"})
        QVERIFY2(kind(key) == JsonValue::Kind::Other, key);
    QVERIFY(kind("s") == JsonValue::Kind::String && kind("i") == JsonValue::Kind::Number);
    QVERIFY(kind("t") == JsonValue::Kind::Bool && kind("missing") == JsonValue::Kind::Missing);
}

void TestDevicePort::jsonDump()
{
    const osc::bambu::Dump dump{"3A1C6DAE", osc::Bytes(64 * 16, '\x5A')};
    const std::string json = dump.toJson();
    const osc::bambu::Dump read = osd::json::parseDump(json);
    QVERIFY(read.isValid());
    QCOMPARE(read.uid, dump.uid);
    QCOMPARE(read.data, dump.data);
    // One block is a number, one is missing
    const std::string block = '"' + osc::toHex(osc::Bytes(16, '\x5A')) + '"';
    std::string number = json, missing = json;
    const std::size_t at = json.find(block);
    QVERIFY(at != std::string::npos);
    number.replace(at, block.size(), "5");
    missing.erase(at, block.size() + 1);
    for (const std::string &bad : {number, missing, std::string("{}"), std::string("[]"), std::string("x")})
        QVERIFY(!osd::json::parseDump(bad).isValid());
    QCOMPARE(fakeJsonItems(), 0);
}

void TestDevicePort::jsonSpools()
{
    osc::spoolman::Spool spool;
    QVERIFY(osd::json::parseSpool(R"({"id":5,"filament":{"id":7,"name":"Blue","vendor":{"name":"Acme"}},"remaining_weight":12.5,)"
                                  R"("archived":true,"tags":[{"uid":"04A1"}]})", &spool));
    QCOMPARE(spool.id, 5);
    QCOMPARE(spool.filament, std::string("Blue"));
    QCOMPARE(spool.vendor, std::string("Acme"));
    QVERIFY(spool.archived && spool.remainingWeight == 12.5 && spool.tags.size() == 1);
    QVERIFY(spool.location.empty() && spool.lastUsed.empty());
    QVERIFY(osd::json::parseSpool(R"({"id":5,"location":"Shelf 2","last_used":"2026-12-30T17:05:09Z"})", &spool));
    QCOMPARE(spool.location, std::string("Shelf 2"));
    QCOMPARE(spool.lastUsed, std::string("2026-12-30T17:05:09Z"));
    osc::spoolman::Filament filament;
    QVERIFY(osd::json::parseFilament(R"({"id":7,"name":"Blue","color_hex":"0000FF"})", &filament));
    QCOMPARE(filament.colorHex, std::string("0000FF"));
    for (const char *bad : {"{}", "[]", "", "{\"id\":0}", "{\"id\":\"5\"}", "{\"id\":5,\"tags\":[1]}"}) {
        QVERIFY2(!osd::json::parseSpool(bad, &spool), bad);
        QVERIFY2(!osd::json::parseFilament(bad, &filament), bad);
    }
    // Of SpoolmanDB: its number is a text
    osc::spoolman::Filament entry;
    QVERIFY(osd::json::parseCatalog(R"({"id":"acme_dual","manufacturer":"Acme","name":"Dual","material":"PLA",)"
                                    R"("density":1.24,"weight":1000.0,"spool_weight":250.0,"diameter":1.75,)"
                                    R"("color_hexes":["ff0000","00FF00"],"multi_color_direction":"coaxial"})", &entry));
    QCOMPARE(entry.externalId, std::string("acme_dual"));
    QCOMPARE(entry.vendor, std::string("Acme"));
    QCOMPARE(entry.name, std::string("Dual"));
    QCOMPARE(entry.material, std::string("PLA"));
    QCOMPARE(entry.colorHex, std::string("FF0000,00FF00"));
    QCOMPARE(entry.colorDirection, std::string("coaxial"));
    QVERIFY(entry.id == 0 && entry.values.density == 1.24 && entry.values.weight == 1000);
    QVERIFY(entry.values.diameter == 1.75 && entry.values.emptySpool == 250.0);
    // Odd values are left out
    entry = {};
    QVERIFY(osd::json::parseCatalog(R"({"id":5,"name":null,"density":"1.2","weight":-1,"color_hex":"red"})", &entry));
    QVERIFY(entry.externalId.empty() && entry.name.empty() && entry.colorHex.empty());
    QVERIFY(entry.values.density == 0 && entry.values.weight == 0);
    for (const char *bad : {"[]", "", "1", "\"x\"", "null", "{\"id\""})
        QVERIFY2(!osd::json::parseCatalog(bad, &entry), bad);
    QCOMPARE(fakeJsonItems(), 0);
}

void TestDevicePort::jsonScan_data()
{
    QTest::addColumn<QByteArray>("json");
    QTest::addColumn<bool>("good");
    QTest::addColumn<int>("spool"); // 0: none
    QTest::addColumn<int>("filament");
    const QByteArray none = R"("matched_spool_id":null,"spool":null,"matched_filament_id":null,"filament":null)";
    QTest::newRow("spool") << R"({"uid":"04A1","matched_spool_id":5,"spool":{"id":5,"tags":[{"uid":"04A1"}]},)"
                              R"("matched_filament_id":null,"filament":null})"_ba << true << 5 << 0;
    QTest::newRow("filament") << R"({"uid":"04A1","matched_spool_id":null,"spool":null,"matched_filament_id":7,)"
                                 R"("filament":{"id":7,"name":"Blue"}})"_ba << true << 0 << 7;
    QTest::newRow("nothing") << "{\"uid\":\"04A1\"," + none + "}" << true << 0 << 0;
    QTest::newRow("only the UID") << R"({"uid":"04A1"})"_ba << true << 0 << 0;
    QTest::newRow("no UID") << "{" + none + "}" << false << 0 << 0;
    QTest::newRow("owner without data") << R"({"uid":"04A1","matched_spool_id":5,"spool":null})"_ba << false << 0 << 0;
    QTest::newRow("spool without number") << R"({"uid":"04A1","matched_spool_id":5,"spool":{}})"_ba << false << 0 << 0;
    QTest::newRow("list") << "[]"_ba << false << 0 << 0;
    QTest::newRow("cut off") << R"({"uid":"04A1")"_ba << false << 0 << 0;
    QTest::newRow("no JSON") << "<html>"_ba << false << 0 << 0;
    QTest::newRow("empty") << ""_ba << false << 0 << 0;
}

void TestDevicePort::jsonScan()
{
    QFETCH(const QByteArray, json);
    QFETCH(const bool, good);
    QFETCH(const int, spool);
    QFETCH(const int, filament);
    std::vector<osc::spoolman::Spool> spools(1);
    std::vector<osc::spoolman::Filament> filaments(1);
    QCOMPARE(osd::httpClient().scan(json.toStdString(), &spools, &filaments), good);
    if (good) {
        QCOMPARE(spools.empty() ? 0 : spools.front().id, spool);
        QCOMPARE(filaments.empty() ? 0 : filaments.front().id, filament);
    }
    QCOMPARE(fakeJsonItems(), 0);
}

void TestDevicePort::jsonLines_data()
{
    using Kind = osd::Incoming::Kind;
    QTest::addColumn<QByteArray>("line");
    QTest::addColumn<int>("kind");
    QTest::addColumn<int>("id");
    QTest::newRow("reply") << R"({"status":"ok","id":3,"uid":"04A1"})"_ba << int(Kind::Reply) << 3;
    QTest::newRow("error") << R"({"status":"error","id":4,"code":"no_tag"})"_ba << int(Kind::Reply) << 4;
    QTest::newRow("identity") << R"({"status":"ok","id":5,"cmds":["ping"],"fw":52})"_ba << int(Kind::Identity) << 5;
    QTest::newRow("commands as a text") << R"({"status":"ok","id":5,"cmds":"ping"})"_ba << int(Kind::Reply) << 5;
    QTest::newRow("progress") << R"({"status":"event","event":"progress","id":6,"done":2,"total":9})"_ba << int(Kind::Progress) << 6;
    QTest::newRow("other event") << R"({"status":"event","event":"ready","id":7})"_ba << int(Kind::Other) << 7;
    QTest::newRow("other status") << R"({"status":"new","id":8})"_ba << int(Kind::Other) << 8;
    QTest::newRow("no status") << R"({"id":9})"_ba << int(Kind::Other) << 9;
    QTest::newRow("id with a fraction") << R"({"status":"ok","id":1.5})"_ba << int(Kind::Reply) << 0;
    QTest::newRow("id too large") << R"({"status":"ok","id":1e10})"_ba << int(Kind::Reply) << 0;
    QTest::newRow("id as a text") << R"({"status":"ok","id":"3"})"_ba << int(Kind::Reply) << 0;
    QTest::newRow("cut off") << R"({"status":"ok","id":3)"_ba << int(Kind::Other) << 0;
    QTest::newRow("no JSON") << "boot"_ba << int(Kind::Other) << 0;
    QTest::newRow("empty") << ""_ba << int(Kind::Other) << 0;
}

void TestDevicePort::jsonLines()
{
    QFETCH(const QByteArray, line);
    QFETCH(const int, kind);
    QFETCH(const int, id);
    const osd::Incoming in = osd::json::parseLine(line.toStdString());
    QCOMPARE(int(in.kind), kind);
    QCOMPARE(in.id, id);
    const bool progress = in.kind == osd::Incoming::Kind::Progress;
    QCOMPARE(in.done, progress ? 2 : 0);
    QCOMPARE(in.total, progress ? 9 : 0);
    if (in.kind == osd::Incoming::Kind::Identity) {
        QCOMPARE(in.info.firmware, 52);
        QCOMPARE(in.info.commands, std::vector<std::string>{"ping"});
    }
    if (line.contains("no_tag"))
        QCOMPARE(in.reply.code(), std::string("no_tag"));
}

namespace {
std::vector<std::string> g_freed;
}

void TestDevicePort::jsonPasswords()
{
    fakeJsonFreed = [](const char *text, std::size_t size) { g_freed.emplace_back(text, size); };
    const std::string good = R"({"format":"omnispool-ntag-passwords","passwords":[{"name":"Shelf","pwd":"11223344","pack":"AABB"}]})";
    osc::pwexport::Content content;
    using State = osc::pwexport::State;
    QCOMPARE(osd::json::parsePasswords(good, &content), State::Ok);
    QCOMPARE(content.passwords.size(), std::size_t(1));
    QCOMPARE(content.passwords[0].pwd, osc::Bytes("\x11\x22\x33\x44"));
    // Parsed secrets are overwritten before they are freed
    QVERIFY(std::find(g_freed.begin(), g_freed.end(), "Shelf") != g_freed.end());
    for (const char *secret : {"11223344", "AABB"})
        QVERIFY(std::find(g_freed.begin(), g_freed.end(), secret) == g_freed.end());
    std::string damaged = good, foreign = good;
    damaged.replace(damaged.find("11223344"), 8, "1122334x");
    foreign.replace(foreign.find("omnispool"), 9, "something");
    QCOMPARE(osd::json::parsePasswords(damaged, &content), State::Damaged);
    QVERIFY(content.passwords.empty());
    QCOMPARE(osd::json::parsePasswords(foreign, &content), State::Foreign);
    QCOMPARE(osd::json::parsePasswords("x", &content), State::Foreign);
    QCOMPARE(fakeJsonItems(), 0);
    QCOMPARE(esp().smallBlocks.load(), std::size_t(CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL));
}

// ---- microSD card: OsdSd.cpp and the fake alike

void TestDevicePort::storage_data()
{
    bothCards();
}

void TestDevicePort::storage()
{
    QFETCH(const bool, real);
    Card card(real);
    const Storage &s = card.storage;
    osc::Bytes content = "before";
    QCOMPARE(s.read("/a/b/x.json", &content), Read::Missing);
    QCOMPARE(content, osc::Bytes("before"));
    QCOMPARE(s.write("/a/b/x.json", "one", false), Written::Ok); // makes the folders
    QCOMPARE(s.read("/a/b/x.json", &content), Read::Ok);
    QCOMPARE(content, osc::Bytes("one"));
    QCOMPARE(s.write("/a/b/x.json", "two", false), Written::Failed);
    QCOMPARE(card.get("/a/b/x.json"), osc::Bytes("one"));
    QCOMPARE(s.write("/a/b/x.json", "2", true), Written::Ok);
    QCOMPARE(card.get("/a/b/x.json"), osc::Bytes("2"));
    QCOMPARE(s.write("/empty", {}, false), Written::Ok);
    QCOMPARE(s.read("/empty", &content), Read::Ok);
    QVERIFY(content.empty());
    // Up to 8 KB, others only in pieces
    for (const std::size_t size : {std::size_t(8192), std::size_t(8193), std::size_t(20000)}) {
        const osc::Bytes large(size, 'x');
        QCOMPARE(s.write("/large", large, true), Written::Ok);
        QCOMPARE(s.read("/large", &content), size <= 8192 ? Read::Ok : Read::Failed);
        osc::Bytes all;
        std::vector<std::size_t> sizes;
        const auto take = [&](const char *data, std::size_t n) {
            all.append(data, n);
            sizes.push_back(n);
            return true;
        };
        QCOMPARE(s.pieces("/large", take), Read::Ok);
        QCOMPARE(all, large);
        QCOMPARE(sizes.front(), std::size_t(4096));
        QCOMPARE(sizes.size(), (size + 4095) / 4096);
    }
    // By position; short at the end
    const osc::Bytes digits = "0123456789";
    QCOMPARE(s.write("/part", digits, false), Written::Ok);
    for (const std::size_t at : {std::size_t(0), std::size_t(3), std::size_t(8), std::size_t(10), std::size_t(99)}) {
        content = "before";
        QCOMPARE(s.part("/part", at, 4, &content), Read::Ok);
        QCOMPARE(content, at < 10 ? digits.substr(at, 4) : osc::Bytes());
    }
    QCOMPARE(s.part("/none", 0, 4, &content), Read::Missing);
    QVERIFY(s.remove("/part"));
    int taken = 0;
    QCOMPARE(s.pieces("/large", [&](const char *, std::size_t) { return ++taken > 1; }), Read::Ok);
    QCOMPARE(taken, 1);
    QCOMPARE(s.pieces("/none", [&](const char *, std::size_t) { return ++taken > 0; }), Read::Missing);
    QCOMPARE(taken, 1);
    QVERIFY(s.remove("/large"));
    QVERIFY(!s.remove("/large"));
    QVERIFY(!card.has("/large"));
}

void TestDevicePort::storageInPieces_data()
{
    bothCards();
}

void TestDevicePort::storageInPieces()
{
    QFETCH(const bool, real);
    Card card(real);
    const Storage &s = card.storage;
    const auto writes = [&s](const osc::Bytes &content) {
        for (std::size_t at = 0; at < content.size(); at += 1000) {
            const osc::Bytes piece = content.substr(at, 1000);
            QCOMPARE(s.add(piece.data(), piece.size()), Written::Ok);
        }
    };
    // Nothing begun
    QCOMPARE(s.add("x", 1), Written::Failed);
    QCOMPARE(s.commit(), Written::Failed);
    for (const osc::Bytes &content : {osc::Bytes("small"), osc::Bytes(10000, 'a'), osc::Bytes()}) {
        QCOMPARE(s.begin("/t/1.tsv"), Written::Ok);
        writes(content);
        QCOMPARE(s.commit(), Written::Ok);
        QCOMPARE(card.get("/t/1.tsv"), content);
        QVERIFY(!card.has("/t/1.tsv.old"));
    }
    QVERIFY(!card.has("/t/1.tsv.new"));
    QCOMPARE(s.commit(), Written::Failed); // once
    // Given up or begun anew: old one stays
    card.put("/t/1.tsv", "old");
    QCOMPARE(s.begin("/t/1.tsv"), Written::Ok);
    writes(osc::Bytes(5000, 'b'));
    s.drop();
    QCOMPARE(s.add("x", 1), Written::Failed);
    QCOMPARE(s.commit(), Written::Failed);
    QCOMPARE(card.get("/t/1.tsv"), osc::Bytes("old"));
    QVERIFY(!card.has("/t/1.tsv.new"));
    QCOMPARE(s.begin("/t/1.tsv"), Written::Ok);
    writes("lost");
    QCOMPARE(s.begin("/t/2.tsv"), Written::Ok);
    writes("kept");
    QCOMPARE(s.commit(), Written::Ok);
    QCOMPARE(card.get("/t/1.tsv"), osc::Bytes("old"));
    QCOMPARE(card.get("/t/2.tsv"), osc::Bytes("kept"));
}

void TestDevicePort::storageExtends_data()
{
    bothCards();
}

// The start of the file always stays
void TestDevicePort::storageExtends()
{
    QFETCH(const bool, real);
    Card card(real);
    const Storage &s = card.storage;
    const std::string path = "/t/x.data";
    QCOMPARE(s.extend(path, 0), Written::Failed); // no file
    QVERIFY(!card.has(path));
    const osc::Bytes old(1000, 'a');
    const auto writes = [&s](std::size_t size) {
        Written written = Written::Ok;
        for (std::size_t at = 0; at < size && written == Written::Ok; at += 999)
            written = s.add(osc::Bytes(999, 'b').data(), std::min<std::size_t>(999, size - at));
        return written;
    };
    for (const std::size_t at : {std::size_t(1000), std::size_t(512), std::size_t(700), std::size_t(0)}) {
        for (const std::size_t size : {std::size_t(0), std::size_t(5), std::size_t(16384), std::size_t(50001)}) {
            card.put(path, old);
            QCOMPARE(s.extend(path, at), Written::Ok);
            QCOMPARE(writes(size), Written::Ok);
            QCOMPARE(s.commit(), Written::Ok);
            const osc::Bytes now = card.get(path);
            QCOMPARE(now.size(), std::max(at + size, old.size())); // the rest behind it stays
            QCOMPARE(now.substr(0, at), old.substr(0, at));
            QVERIFY(now.substr(at, size) == osc::Bytes(size, 'b'));
            QVERIFY(!card.has(path + ".new") && !card.has(path + ".old"));
        }
    }
    // Shorter than told: nothing is written
    card.put(path, old);
    QCOMPARE(s.extend(path, 1001), Written::Failed);
    QCOMPARE(s.add("x", 1), Written::Failed);
    QCOMPARE(s.commit(), Written::Failed);
    QCOMPARE(card.get(path), old);
    // Given up, or the next one begun
    for (const bool next : {false, true}) {
        card.put(path, old);
        QCOMPARE(s.extend(path, 1000), Written::Ok);
        QCOMPARE(writes(40000), Written::Ok);
        if (next)
            QCOMPARE(s.begin("/t/y"), Written::Ok);
        s.drop();
        QCOMPARE(s.commit(), Written::Failed);
        QCOMPARE(card.get(path).substr(0, 1000), old);
    }
    // Full, broken, pulled out
    for (const Written how : {Written::Full, Written::Failed}) {
        card.put(path, old);
        QCOMPARE(s.extend(path, 1000), Written::Ok);
        card.fail(how);
        const Written added = writes(40000);
        QCOMPARE(added == Written::Ok ? s.commit() : added, how);
        QCOMPARE(s.add("x", 1), Written::Failed);
        card.fail(Written::Ok);
        QCOMPARE(card.get(path).substr(0, 1000), old);
    }
    card.put(path, old);
    QCOMPARE(s.extend(path, 1000), Written::Ok);
    QCOMPARE(s.add("new", 3), Written::Ok);
    card.pull();
    QVERIFY(s.commit() != Written::Ok);
    QCOMPARE(card.get(path), old);
    QCOMPARE(s.extend(path, 1000), Written::Failed);
}

void TestDevicePort::storageRecovers_data()
{
    bothCards();
}

// Power lost between the two renames
void TestDevicePort::storageRecovers()
{
    QFETCH(const bool, real);
    Card card(real);
    const Storage &s = card.storage;
    QVERIFY(!s.recover("/1.tsv"));
    card.put("/1.tsv.old", "old");
    QVERIFY(s.recover("/1.tsv"));
    QCOMPARE(card.get("/1.tsv"), osc::Bytes("old"));
    QVERIFY(!card.has("/1.tsv.old"));
    // Both there: the new one counts
    card.put("/1.tsv.old", "older");
    QVERIFY(!s.recover("/1.tsv"));
    QCOMPARE(card.get("/1.tsv"), osc::Bytes("old"));
    // begin() recovers, too
    card.put("/2.tsv.old", "two");
    QCOMPARE(s.begin("/2.tsv"), Written::Ok);
    s.drop();
    QCOMPARE(card.get("/2.tsv"), osc::Bytes("two"));
}

void TestDevicePort::storageList_data()
{
    bothCards();
}

void TestDevicePort::storageList()
{
    QFETCH(const bool, real);
    Card card(real);
    const Storage &s = card.storage;
    std::vector<std::string> names;
    QCOMPARE(s.list("/d", 10, &names), Read::Missing);
    for (const char *name : {"/d/c.json", "/d/a.json", "/d/b.json", "/d/sub/x.json"})
        QCOMPARE(s.write(name, "{}", false), Written::Ok);
    QCOMPARE(s.list("/d", 10, &names), Read::Ok);
    const std::vector<std::string> last(names.end() - 2, names.end());
    std::sort(names.begin(), names.end()); // the order is the card's
    QCOMPARE(names, (std::vector<std::string>{"a.json", "b.json", "c.json"}));
    names.clear();
    QCOMPARE(s.list("/d", 2, &names), Read::Ok);
    QCOMPARE(names, last);
    // An empty folder is none that is missing
    names.clear();
    QVERIFY(s.remove("/d/sub/x.json"));
    QCOMPARE(s.list("/d/sub", 10, &names), Read::Ok);
    QVERIFY(names.empty());
}

void TestDevicePort::storageFaults_data()
{
    bothCards();
}

void TestDevicePort::storageFaults()
{
    QFETCH(const bool, real);
    Card card(real);
    const Storage &s = card.storage;
    for (const Written how : {Written::Full, Written::Failed}) {
        const osc::Bytes content(20000, 'x');
        card.fail(how);
        QCOMPARE(s.write("/new", content, false), how);
        QVERIFY(!card.has("/new"));
        // Replaced in one go: old one lost
        card.put("/old", "old");
        card.fail(how);
        QCOMPARE(s.write("/old", content, true), how);
        QVERIFY(!card.has("/old"));
        // In pieces it stays
        card.fail(Written::Ok);
        card.put("/old", "old");
        QCOMPARE(s.begin("/old"), Written::Ok);
        QCOMPARE(s.add("few", 3), Written::Ok); // still in memory
        card.fail(how);
        const Written added = s.add(content.data(), content.size());
        if (how == Written::Full) {
            QCOMPARE(added, how);
            QCOMPARE(s.add("x", 1), Written::Failed); // only begin() goes on
            QCOMPARE(s.commit(), Written::Failed);
        } else if (added == Written::Ok) {
            QCOMPARE(s.commit(), how);
        }
        card.fail(Written::Ok);
        QCOMPARE(card.get("/old"), osc::Bytes("old"));
        QVERIFY(!card.has("/old.new"));
    }
    // A broken card deletes nothing
    card.fail(Written::Failed);
    esp().sdBroken = true;
    QVERIFY(!s.remove("/old"));
    QVERIFY(card.has("/old"));
    // Deleting needs no room
    card.fail(Written::Full);
    QVERIFY(s.remove("/old"));
    QVERIFY(!card.has("/old"));
    card.fail(Written::Ok);
    card.put("/old", "old");
    QCOMPARE(s.write("/d/x", "x", false), Written::Ok);
    card.pull();
    osc::Bytes content;
    std::vector<std::string> names;
    QCOMPARE(s.read("/old", &content), Read::Failed);
    QCOMPARE(s.pieces("/old", [](const char *, std::size_t) { return true; }), Read::Failed);
    QCOMPARE(s.part("/old", 0, 1, &content), Read::Failed);
    QCOMPARE(s.list("/d", 10, &names), Read::Failed);
    QCOMPARE(s.write("/new", "x", true), Written::Failed);
    QVERIFY(!s.remove("/old"));
    QVERIFY(!s.recover("/old"));
    QCOMPARE(s.begin("/old"), Written::Failed);
    QCOMPARE(s.state(), Storage::State::NoCard);
}

void TestDevicePort::cardMounts()
{
    Card card(true);
    esp().sdMounts = 0;
    QCOMPARE(card.storage.state(), Storage::State::Ready);
    QCOMPARE(esp().sdMounts, 0); // still the same card
    card.pull();
    QCOMPARE(card.storage.state(), Storage::State::NoCard);
    QCOMPARE(esp().sdMounts, 1);
    // No file system: a second try, never formatted
    esp().sdGone = false;
    esp().sdMount = ESP_FAIL;
    QCOMPARE(card.storage.state(), Storage::State::NoFileSystem);
    QCOMPARE(esp().sdMounts, 3);
    esp().sdMount = ESP_OK;
    QCOMPARE(card.storage.state(), Storage::State::Ready);
}

void TestDevicePort::cardFormats()
{
    Card card(true);
    const Storage &s = card.storage;
    esp().sdFormats = 0;
    const auto restore = qScopeGuard([] {
        esp().sdFormats = -1;
        esp().sdFormat = esp().sdMount = ESP_OK;
        esp().sdGone = false;
    });
    // In use, one file begun
    card.put("/a/old", "old");
    QCOMPARE(s.begin("/a/new"), Written::Ok);
    QVERIFY(s.format());
    QCOMPARE(esp().sdFormats, 1);
    QVERIFY(!card.has("/a/old") && !card.has("/a"));
    QCOMPARE(s.commit(), Written::Failed);
    QCOMPARE(s.write("/a/new", "new", false), Written::Ok);
    // exFAT
    s.drop();
    esp().sdGone = true;
    QCOMPARE(s.state(), Storage::State::NoCard);
    QVERIFY(!s.format());
    esp().sdGone = false;
    esp().sdMount = ESP_FAIL;
    QCOMPARE(s.state(), Storage::State::NoFileSystem);
    QCOMPARE(esp().sdFormats, 1); // only when asked
    QVERIFY(s.format());
    QCOMPARE(esp().sdFormats, 2);
    QVERIFY(!card.has("/a/new"));
    QCOMPARE(s.state(), Storage::State::Ready);
    // The card refuses
    esp().sdFormat = ESP_FAIL;
    QVERIFY(!s.format());
    esp().sdMount = ESP_FAIL;
    QVERIFY(!s.format());
    QCOMPARE(s.state(), Storage::State::NoFileSystem);
    QCOMPARE(esp().sdFormats, 2);
}

// What is read back decides
void TestDevicePort::cardChecksFiles()
{
    Card card(true);
    const Storage &s = card.storage;
    card.put("/old", "old");
    QCOMPARE(s.begin("/old"), Written::Ok);
    QCOMPARE(s.add("new", 3), Written::Ok);
    esp().sdFlips = true;
    QCOMPARE(s.commit(), Written::Failed);
    QCOMPARE(s.write("/x", "new", false), Written::Failed);
    esp().sdFlips = false;
    QCOMPARE(card.get("/old"), osc::Bytes("old"));
    QVERIFY(!card.has("/x") && !card.has("/old.new"));
    // Nothing can be changed, the new file stays
    QCOMPARE(s.begin("/old"), Written::Ok);
    QCOMPARE(s.add(osc::Bytes(5000, 'n').data(), 5000), Written::Ok);
    QCOMPARE(sdSync(-1), 0);
    esp().sdBroken = true;
    QCOMPARE(sdSync(-1), -1);
    QCOMPARE(s.commit(), Written::Failed);
    QCOMPARE(card.get("/old"), osc::Bytes("old"));
    QVERIFY(card.has("/old.new"));
    esp().sdBroken = false;
    // The old file cannot be moved away
    QCOMPARE(s.begin("/old"), Written::Ok);
    QCOMPARE(s.add("new", 3), Written::Ok);
    esp().sdFailingRename = 1;
    QCOMPARE(s.commit(), Written::Failed);
    QCOMPARE(esp().sdFailingRename, 0);
    QCOMPARE(card.get("/old"), osc::Bytes("old"));
    QVERIFY(!card.has("/old.old") && !card.has("/old.new"));
    // Only the second: the old file comes back
    QCOMPARE(s.begin("/old"), Written::Ok);
    QCOMPARE(s.add("new", 3), Written::Ok);
    esp().sdFailingRename = 2;
    QCOMPARE(s.commit(), Written::Failed);
    QCOMPARE(esp().sdFailingRename, 0);
    QVERIFY(card.has("/old"));
    QCOMPARE(card.get("/old"), osc::Bytes("old"));
    QVERIFY(!card.has("/old.old") && !card.has("/old.new"));
}

// Another mount has closed the file
void TestDevicePort::cardPulledWhileWriting()
{
    Card card(true);
    const Storage &s = card.storage;
    card.put("/old", "old");
    QCOMPARE(s.begin("/old"), Written::Ok);
    QCOMPARE(s.add("new", 3), Written::Ok);
    esp().sdGone = true;
    QCOMPARE(s.state(), Storage::State::NoCard);
    esp().sdGone = false;
    QCOMPARE(s.state(), Storage::State::Ready);
    QCOMPARE(s.commit(), Written::Failed);
    QCOMPARE(card.get("/old"), osc::Bytes("old"));
    QCOMPARE(s.begin("/old"), Written::Ok);
    QCOMPARE(s.add("new", 3), Written::Ok);
    QCOMPARE(s.commit(), Written::Ok);
    QCOMPARE(card.get("/old"), osc::Bytes("new"));
}

// Full cards may write nothing without an error
void TestDevicePort::cardFailsAtTheEnd()
{
    Card card(true);
    const Storage &s = card.storage;
    card.put("/old", "old");
    const auto rewrite = [&s] {
        return s.begin("/old") == Written::Ok && s.add("new", 3) == Written::Ok ? s.commit() : Written::Ok;
    };
    for (const bool zero : {false, true}) {
        esp().sdZero = zero;
        esp().sdRoom = 2;
        QCOMPARE(s.write("/x", "new", false), Written::Full);
        esp().sdRoom = 2;
        QCOMPARE(rewrite(), Written::Full);
    }
    esp().sdRoom = SIZE_MAX;
    // Not all of it reaches the card
    esp().sdSyncError = ENOSPC;
    QCOMPARE(rewrite(), Written::Full);
    QCOMPARE(s.write("/x", "new", false), Written::Full);
    QVERIFY(!card.has("/x"));
    esp().sdSyncError = EIO;
    QCOMPARE(rewrite(), Written::Failed);
    QCOMPARE(s.write("/x", "new", false), Written::Failed);
    QCOMPARE(card.get("/old"), osc::Bytes("old"));
    QVERIFY(!card.has("/x") && !card.has("/old.new"));
    esp().sdSyncError = 0;
    QCOMPARE(rewrite(), Written::Ok);
    QCOMPARE(card.get("/old"), osc::Bytes("new"));
}

// ---- Encrypted records

void TestDevicePort::vaultSeals()
{
    const osd::Secrets::Hooks h = osd::vaultHooks(hmac);
    const osc::Bytes key(32, 'k'), nonce(24, 'n'), plain("secret");
    const osc::Bytes sealed = h.seal(key, nonce, "ad", plain);
    QCOMPARE(sealed.size(), plain.size() + 16);
    osc::Bytes out;
    QVERIFY(h.open(key, nonce, "ad", sealed, &out));
    QCOMPARE(out, plain);
    osc::Bytes changed = sealed;
    changed[2] ^= 1;
    QVERIFY(!h.open(key, nonce, "ad", changed, &out));
    QVERIFY(out.empty());
    QVERIFY(!h.open(key, nonce, "other", sealed, &out));
    QVERIFY(!h.open(osc::Bytes(32, 'x'), nonce, "ad", sealed, &out));
    QVERIFY(!h.open(key, nonce, "ad", sealed.substr(0, 15), &out));
    for (const std::size_t size : {0, 31, 33}) {
        QVERIFY(h.seal(osc::Bytes(size, 'k'), nonce, "ad", plain).empty());
        QVERIFY(!h.open(osc::Bytes(size, 'k'), nonce, "ad", sealed, &out));
    }
    QVERIFY(h.seal(key, "short", "ad", plain).empty());
    QVERIFY(!h.open(key, "short", "ad", sealed, &out));
    QVERIFY(h.open(key, nonce, "", h.seal(key, nonce, "", ""), &out) && out.empty());
}

void TestDevicePort::vaultRandom()
{
    const osd::Secrets::Hooks h = osd::vaultHooks(hmac);
    QCOMPARE(h.random(32).size(), std::size_t(32));
    QVERIFY(h.random(32) != h.random(32));
    esp().wifiWorks = [](const std::string &) { return false; }; // radio off
    QVERIFY(h.random(32).empty());
}

void TestDevicePort::vaultRecords()
{
    const osd::Secrets::Hooks h = osd::vaultHooks(hmac);
    osc::Bytes record;
    QCOMPARE(h.load("wifi", &record), Read::Missing); // no name space yet
    const osc::Bytes bytes("a\0b", 3);
    QVERIFY(h.store("wifi", bytes));
    QCOMPARE(h.load("wifi", &record), Read::Ok);
    QCOMPARE(record, bytes);
    QCOMPARE(h.load("tags", &record), Read::Missing);
    QVERIFY(h.store("wifi", "c"));
    QCOMPARE(h.load("wifi", &record), Read::Ok);
    QCOMPARE(record, osc::Bytes("c"));
    esp().nvsFull = true;
    QVERIFY(!h.store("wifi", "d"));
    esp().nvsFull = false;
    QVERIFY(h.erase("wifi"));
    QVERIFY(!h.erase("wifi"));
    QCOMPARE(h.load("wifi", &record), Read::Missing);
    // Old values are wiped
    for (const nvs_open_mode_t mode : esp().nvsOpened)
        QVERIFY(mode != NVS_READWRITE);
    esp().nvsFails = true;
    QCOMPARE(h.load("wifi", &record), Read::Failed);
    QVERIFY(!h.store("wifi", "e") && !h.erase("wifi"));
}

void TestDevicePort::kdf()
{
    const osd::Kdf kdf = osd::backgroundKdf();
    const osc::pwexport::Cost cost = {1, 64 * 1024};
    const osc::Bytes salt(crypto_pwhash_SALTBYTES, 's');
    osc::Bytes key;
    QVERIFY(!kdf.done(&key)); // nothing asked
    QVERIFY(kdf.start("passphrase", salt, cost));
    QVERIFY(!kdf.start("other", salt, cost)); // one at a time
    QVERIFY(until([&] { return kdf.done(&key); }));
    osc::Bytes expected(osc::pwexport::KeyBytes, '\0');
    QCOMPARE(crypto_pwhash(reinterpret_cast<unsigned char *>(expected.data()), expected.size(), "passphrase", 10,
                           reinterpret_cast<const unsigned char *>(salt.data()), 1, cost.memory,
                           crypto_pwhash_ALG_ARGON2ID13), 0);
    QCOMPARE(key, expected);
    QVERIFY(!kdf.done(&key)); // once
    QVERIFY(kdf.start("passphrase", "short", cost));
    QVERIFY(until([&] { return kdf.done(&key); }));
    QVERIFY(key.empty());
    // No memory for the task
    key = "x";
    esp().noTasks = true;
    QVERIFY(kdf.start("passphrase", salt, cost));
    QVERIFY(kdf.done(&key));
    QVERIFY(key.empty());
}

// ---- Between reader part and screens

void TestDevicePort::linkLines()
{
    osd::Link link;
    QVERIFY(link.begin());
    std::string line;
    QCOMPARE(link.available(), 0);
    QCOMPARE(link.read(), -1);
    QCOMPARE(link.peek(), -1);
    QVERIFY(!link.receive(&line));
    QVERIFY(link.send("ab"));
    QCOMPARE(link.available(), 3);
    QCOMPARE(link.peek(), int('a'));
    QCOMPARE(link.available(), 3);
    for (const char c : {'a', 'b', '\n'})
        QCOMPARE(link.read(), int(c));
    QCOMPARE(link.available(), 0);
    // Replies in pieces of any size
    link.print("{\"a\"");
    QVERIFY(!link.receive(&line));
    link.print(":1}\n{}\n\nrest");
    for (const char *expected : {"{\"a\":1}", "{}", ""}) {
        QVERIFY(link.receive(&line));
        QCOMPARE(line, std::string(expected));
    }
    QVERIFY(!link.receive(&line));
    link.print('\n');
    QVERIFY(link.receive(&line));
    QCOMPARE(line, std::string("rest"));
}

void TestDevicePort::linkFull()
{
    osd::Link link;
    QVERIFY(link.begin());
    // Whole requests only, never a part
    const std::string request(600, 'r');
    QVERIFY(link.send(request));
    QVERIFY(!link.send(request));
    QCOMPARE(link.available(), 601);
    QVERIFY(link.send(std::string(422, 'r'))); // 1024 bytes
    // A reply without an end is dropped
    std::string line;
    const std::string part(4000, 'x');
    for (int i = 0; i < 5; ++i) {
        QCOMPARE(link.print(part.c_str()), part.size());
        QVERIFY(!link.receive(&line));
    }
    link.print("\n{}\n");
    QVERIFY(link.receive(&line));
    QVERIFY(line.size() < 16384);
    QVERIFY(link.receive(&line));
    QCOMPARE(line, std::string("{}"));
}

void TestDevicePort::linkWithoutScreens()
{
    osd::Link link;
    std::string line;
    QVERIFY(!link.send("x") && !link.receive(&line));
    QCOMPARE(link.print("x"), std::size_t(0));
    QVERIFY(link.begin() && link.send("x"));
    link.end();
    QCOMPARE(link.available(), 0);
    QCOMPARE(link.read(), -1);
    QCOMPARE(link.print("x"), std::size_t(0));
    QVERIFY(!link.send("x") && !link.receive(&line));
}

// Fast only in whole blocks, sector aligned
void TestDevicePort::cardBlocks()
{
    Card card(true);
    const Storage &s = card.storage;
    const auto sizes = [&s](std::size_t from, std::size_t size) {
        esp().sdWrites.clear();
        const Written begun = from ? s.extend("/x", from) : s.begin("/x");
        for (std::size_t at = 0; begun == Written::Ok && at < size; at += 700)
            s.add(osc::Bytes(700, 'x').data(), std::min<std::size_t>(700, size - at));
        return s.commit() == Written::Ok ? esp().sdWrites : std::vector<std::size_t>();
    };
    QCOMPARE(sizes(0, 40000), (std::vector<std::size_t>{16384, 16384, 7232}));
    QCOMPARE(sizes(1000, 40000), (std::vector<std::size_t>{24, 16384, 16384, 7208}));
    QCOMPARE(sizes(1024, 100), (std::vector<std::size_t>{100}));
    // Large parts, from any place
    osc::Bytes content;
    for (int i = 0; i < 20000; ++i)
        content += bigEndian(i);
    card.put("/x", content);
    for (const std::size_t at : {std::size_t(0), std::size_t(1), std::size_t(512), std::size_t(30001)}) {
        for (const std::size_t size : {std::size_t(4095), std::size_t(4096), std::size_t(39999), std::size_t(99999)}) {
            osc::Bytes part;
            QCOMPARE(s.part("/x", at, size, &part), Read::Ok);
            QVERIFY(part == content.substr(at, size));
        }
    }
}

void TestDevicePort::listMemory()
{
    const std::size_t usual = CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL;
    QCOMPARE(esp().smallBlocks.load(), usual);
    {
        const osd::ListMemory first;
        QCOMPARE(esp().smallBlocks.load(), std::size_t(0));
        {
            const osd::ListMemory second;
        }
        QCOMPARE(esp().smallBlocks.load(), std::size_t(0)); // until the last one
    }
    QCOMPARE(esp().smallBlocks.load(), usual);
}

// ---- Requests to Spoolman

void TestDevicePort::httpNoTask()
{
    esp().noTasks = true;
    esp().answers = {answer({"{}"})};
    const osd::Http::Reply reply = ask(call());
    QCOMPARE(reply.response.kind, Response::Kind::Unreachable);
    QCOMPARE(reply.response.detail.render(), osc::onlineText(osc::Online::NoMemory).render());
    QVERIFY(esp().requests.empty());
    // The next request tries again
    esp().noTasks = false;
    QCOMPARE(ask(call()).response.kind, Response::Kind::Answer);
    // One task for all requests
    esp().noTasks = true;
    esp().answers = {answer({"{}"})};
    QCOMPARE(ask(call()).response.kind, Response::Kind::Answer);
}

void TestDevicePort::httpAnswer()
{
    FakeAnswer a = answer({"{\"version\":", "\"0.27.1\"}"});
    a.headers = {{"Server", "x"}, {"location", "/elsewhere"}};
    esp().answers = {a};
    auto c = call();
    c->server.path = "/sub";
    c->server.port = 7912;
    c->request.query = "a=1";
    const osd::Http::Reply reply = ask(std::move(c));
    QCOMPARE(reply.response.kind, Response::Kind::Answer);
    QCOMPARE(reply.response.status, 200);
    QCOMPARE(reply.response.body, osc::Bytes("{\"version\":\"0.27.1\"}"));
    QCOMPARE(reply.response.location, std::string("/elsewhere")); // not followed
    QVERIFY(!reply.goodList);
    QCOMPARE(esp().requests.size(), std::size_t(1));
    const FakeRequest &r = esp().requests[0];
    QCOMPARE(r.host, std::string("spool.example"));
    QCOMPARE(r.path, std::string("/sub/api/v1/info"));
    QCOMPARE(r.query, std::string("a=1"));
    QCOMPARE(r.verb, std::string("GET"));
    QCOMPARE(r.port, 7912);
    QVERIFY(!r.secure && r.headers.empty());
    QCOMPARE(esp().openClients, 0);
    // Without power saving, then with it again
    QCOMPARE(esp().wifi, (std::vector<std::string>{"awake", "asleep"}));
    osd::Http::Reply none;
    QVERIFY(!osd::httpClient().next(&none)); // once
}

void TestDevicePort::httpSends()
{
    for (const bool secure : {false, true}) {
        esp().requests.clear();
        esp().answers = {answer({}, 201)};
        auto c = call("/api/v1/spool/5/tag", secure);
        c->request.verb = "POST";
        c->request.body = "{\"uid\":\"04A1\"}";
        c->user = "Aladdin";
        c->password = "open sesame";
        const osd::Http::Reply reply = ask(std::move(c));
        QCOMPARE(reply.response.status, 201);
        const FakeRequest &r = esp().requests.at(0);
        QCOMPARE(r.port, secure ? 443 : 80);
        QCOMPARE(r.secure, secure);
        QCOMPARE(r.verb, std::string("POST"));
        QCOMPARE(r.body, std::string("{\"uid\":\"04A1\"}"));
        QCOMPARE(r.announced, int(r.body.size()));
        QCOMPARE(r.headers.at("Content-Type"), std::string("application/json"));
        // RFC 7617, section 2
        const std::string login = r.headers.at("Authorization").c_str();
        QCOMPARE(login, std::string("Basic QWxhZGRpbjpvcGVuIHNlc2FtZQ=="));
    }
    // The answer is one spool, no list
    for (const char *verb : {"PUT", "PATCH", "DELETE"}) {
        esp().requests.clear();
        esp().answers = {answer({"{\"id\":5,\"remaining_weight\":215}"})};
        auto c = call("/api/v1/spool/5/measure");
        c->request.verb = verb;
        c->request.body = "{\"weight\":408}";
        const osd::Http::Reply reply = ask(std::move(c));
        QCOMPARE(reply.response.status, 200);
        QCOMPARE(reply.response.body, std::string("{\"id\":5,\"remaining_weight\":215}"));
        QCOMPARE(esp().requests.at(0).verb, std::string(verb));
        QCOMPARE(esp().requests.at(0).body, std::string("{\"weight\":408}"));
    }
    // Nor is that of a scan
    esp().requests.clear();
    esp().answers = {answer({"{\"uid\":\"04A1\"}"})};
    auto scan = call("/api/v1/tag/scan");
    scan->request.verb = "POST";
    scan->request.body = "{\"uid\":\"04A1\"}";
    const osd::Http::Reply scanned = ask(std::move(scan));
    QCOMPARE(scanned.response.body, std::string("{\"uid\":\"04A1\"}"));
    QCOMPARE(esp().requests.at(0).body, std::string("{\"uid\":\"04A1\"}"));
    // The connection ends while sending
    FakeAnswer ended = answer({"{}"});
    ended.error = ECONNRESET;
    esp().answers = {ended};
    auto c = call("/api/v1/spool/5/tag");
    c->request.verb = "POST";
    c->request.body = "{}";
    const osd::Http::Reply reply = ask(std::move(c));
    QCOMPARE(reply.response.kind, Response::Kind::Unreachable);
    QCOMPARE(reply.response.detail.render(), osc::onlineText(osc::Online::Lost).render());
    QCOMPARE(reply.response.status, 0);
}

void TestDevicePort::httpBodyLimit()
{
    const std::string piece(2000, 'x');
    esp().answers = {answer(std::vector<std::string>(50, piece))};
    const osd::Http::Reply reply = ask(call());
    QCOMPARE(reply.response.kind, Response::Kind::Answer);
    QCOMPARE(reply.response.body.size(), std::size_t(65536));
}

void TestDevicePort::httpLists_data()
{
    QTest::addColumn<QByteArray>("body");
    QTest::addColumn<int>("spools"); // -1: bad list
    const auto many = [](int count) {
        QByteArray list = "[";
        for (int i = 1; i <= count; ++i)
            list += (i > 1 ? ",{\"id\":" : "{\"id\":") + QByteArray::number(i) + "}";
        return list + "]";
    };
    const auto element = [](qsizetype size) {
        const QByteArray start = "{\"id\":1,\"x\":\"";
        return "[" + start + QByteArray(size - start.size() - 2, 'x') + "\"}]";
    };
    QTest::newRow("empty") << "[]"_ba << 0;
    QTest::newRow("two") << R"([{"id":1}, {"id":2}])"_ba << 2;
    QTest::newRow("5000") << many(5000) << 5000;
    QTest::newRow("5001") << many(5001) << -1;
    QTest::newRow("element of 64 KB") << element(65536) << 1;
    QTest::newRow("larger element") << element(65537) << -1;
    QTest::newRow("texts over 1 MB")
        << "[" + QByteArray("{\"id\":1,\"filament\":{\"id\":1,\"name\":\"" + QByteArray(60000, 'n') + "\"}},").repeated(18)
            + "{\"id\":2}]" << -1;
    QTest::newRow("locations over 1 MB")
        << "[" + QByteArray("{\"id\":1,\"location\":\"" + QByteArray(60000, 'n') + "\"},").repeated(18)
            + "{\"id\":2}]" << -1;
    QTest::newRow("no id") << R"([{"id":1},{}])"_ba << -1;
    QTest::newRow("cut off") << R"([{"id":1})"_ba << -1;
    QTest::newRow("object") << R"({"id":1})"_ba << -1;
    QTest::newRow("nothing") << ""_ba << -1;
}

void TestDevicePort::httpLists()
{
    QFETCH(const QByteArray, body);
    QFETCH(const int, spools);
    std::vector<std::string> pieces;
    for (qsizetype at = 0; at < body.size(); at += 1500)
        pieces.push_back(body.mid(at, 1500).toStdString());
    esp().answers = {answer(pieces)};
    osd::Http::Reply reply = ask(call("/api/v1/spool"));
    QCOMPARE(reply.response.kind, Response::Kind::Answer);
    QVERIFY(reply.response.body.empty());
    QCOMPARE(reply.goodList, spools >= 0);
    if (spools >= 0)
        QCOMPARE(int(reply.spools.size()), spools);
    QCOMPARE(esp().smallBlocks.load(), std::size_t(CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL));
    // An error page is no list
    esp().answers = {answer(pieces, 500)};
    reply = ask(call("/api/v1/spool"));
    QCOMPARE(reply.response.status, 500);
    QVERIFY(!reply.goodList && reply.spools.empty());
    QCOMPARE(reply.response.body, body.left(65536).toStdString());
}

void TestDevicePort::httpCatalog_data()
{
    QTest::addColumn<QByteArray>("body");
    QTest::addColumn<int>("entries"); // -1: bad list
    const auto many = [](int count) { return "[" + QByteArray("{},").repeated(count - 1) + "{}]"; };
    const auto element = [](qsizetype size) {
        const QByteArray start = "{\"id\":\"a\",\"x\":\"";
        return "[" + start + QByteArray(size - start.size() - 2, 'x') + "\"}]";
    };
    const auto large = [](const QByteArray &start) {
        return "[" + QByteArray(start + QByteArray(60000, 'n') + "\"},").repeated(18) + "{}]";
    };
    QTest::newRow("empty") << "[]"_ba << 0;
    QTest::newRow("two") << R"([{"id":"a","name":"Blue"}, {"id":"b"}])"_ba << 2;
    QTest::newRow("no id") << R"([{"id":"a"},{}])"_ba << 2;
    QTest::newRow("5000") << many(5000) << 5000;
    QTest::newRow("5001") << many(5001) << -1;
    QTest::newRow("element of 64 KB") << element(65536) << 1;
    QTest::newRow("larger element") << element(65537) << -1;
    QTest::newRow("names over 1 MB") << large("{\"name\":\"") << -1;
    QTest::newRow("ids over 1 MB") << large("{\"id\":\"") << -1;
    QTest::newRow("directions over 1 MB")
        << large("{\"color_hexes\":[\"ff0000\",\"00ff00\"],\"multi_color_direction\":\"") << -1;
    QTest::newRow("unused texts over 1 MB") << large("{\"finish\":\"") << 19;
    QTest::newRow("no object") << R"([{"id":"a"},5])"_ba << -1;
    QTest::newRow("cut off") << R"([{"id":"a"})"_ba << -1;
    QTest::newRow("object") << R"({"id":"a"})"_ba << -1;
    QTest::newRow("nothing") << ""_ba << -1;
}

// Entry by entry, as the spools
void TestDevicePort::httpCatalog()
{
    QFETCH(const QByteArray, body);
    QFETCH(const int, entries);
    std::vector<std::string> pieces;
    for (qsizetype at = 0; at < body.size(); at += 1500)
        pieces.push_back(body.mid(at, 1500).toStdString());
    esp().answers = {answer(pieces)};
    osd::Http::Reply reply = ask(call("/api/v1/external/filament/search"));
    QCOMPARE(reply.response.kind, Response::Kind::Answer);
    QVERIFY(reply.response.body.empty() && reply.spools.empty());
    QCOMPARE(reply.goodList, entries >= 0);
    if (entries >= 0)
        QCOMPARE(int(reply.filaments.size()), entries);
    if (entries == 2)
        QCOMPARE(reply.filaments.front().externalId, std::string("a"));
    QCOMPARE(esp().smallBlocks.load(), std::size_t(CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL));
    // A server without it
    esp().answers = {answer(pieces, 404)};
    reply = ask(call("/api/v1/external/filament/search"));
    QCOMPARE(reply.response.status, 404);
    QVERIFY(!reply.goodList && reply.filaments.empty());
}

// Read by the core itself
void TestDevicePort::httpNoList()
{
    const std::string list = R"([{"id":1,"name":"Acme"}])", made = R"({"id":43})";
    for (const char *path : {"/api/v1/vendor", "/api/v1/external/material"}) {
        esp().answers = {answer({list})};
        const osd::Http::Reply reply = ask(call(path));
        QCOMPARE(reply.response.body, list);
        QVERIFY(!reply.goodList && reply.filaments.empty() && reply.spools.empty());
    }
    for (const char *path : {"/api/v1/vendor", "/api/v1/filament", "/api/v1/spool"}) {
        esp().requests.clear();
        esp().answers = {answer({made})};
        auto c = call(path);
        c->request.verb = "POST";
        c->request.body = R"({"name":"Acme"})";
        const osd::Http::Reply reply = ask(std::move(c));
        QCOMPARE(reply.response.body, made);
        QVERIFY(!reply.goodList);
        QCOMPARE(esp().requests.at(0).body, std::string(R"({"name":"Acme"})"));
    }
}

void TestDevicePort::httpErrors_data()
{
    using Kind = Response::Kind;
    QTest::addColumn<FakeAnswer>("answer");
    QTest::addColumn<bool>("secure");
    QTest::addColumn<int>("kind");
    QTest::addColumn<QString>("text");
    const auto open = [](esp_err_t opened, int error, int tls = 0) {
        FakeAnswer a;
        a.opened = opened;
        a.error = error;
        a.tls = tls;
        return a;
    };
    const auto online = [](osc::Online what) { return QString::fromStdString(osc::onlineText(what).render()); };
    const int no = int(Kind::Unreachable), late = int(Kind::Timeout);
    QTest::newRow("refused") << open(ESP_ERR_HTTP_CONNECT, ECONNREFUSED) << false << no << u"connection refused"_s;
    QTest::newRow("closed port") << open(ESP_ERR_HTTP_CONNECT, ECONNRESET) << false << no << u"connection refused"_s;
    QTest::newRow("no way") << open(ESP_ERR_HTTP_CONNECT, EHOSTUNREACH) << false << no << online(osc::Online::NotReachable);
    QTest::newRow("other") << open(ESP_ERR_HTTP_CONNECT, EPIPE) << false << no << u"no connection (code %1)"_s.arg(EPIPE);
    QTest::newRow("connecting") << open(ESP_ERR_HTTP_CONNECTING, 0) << false << late << u"10"_s;
    QTest::newRow("timed out") << open(ESP_ERR_HTTP_CONNECT, ETIMEDOUT) << false << late << u"10"_s;
    QTest::newRow("unknown authority") << open(ESP_ERR_HTTP_CONNECT, 0, 0x3000) << true << no
                                       << u"its certificate is not trusted. With an authority of your own, save its "
                                          "certificate as /OmniSpool/ca.pem on the microSD card"_s;
    QTest::newRow("other name") << open(ESP_ERR_HTTP_CONNECT, 0, 0x2700) << true << no
                                << u"its certificate is for another address or not accepted"_s;
    QTest::newRow("no encryption") << open(ESP_ERR_HTTP_CONNECT, 0, 0x7180) << true << no
                                   << online(osc::Online::NotEncrypted).replace(u"%1"_s, QString::number(0x7180));
    FakeAnswer a;
    a.headerResult = -1;
    QTest::newRow("no answer") << a << false << no << online(osc::Online::NoAnswer);
    a = answer({"{\"a\""});
    a.complete = false;
    QTest::newRow("lost") << a << false << no << online(osc::Online::Lost);
}

void TestDevicePort::httpErrors()
{
    QFETCH(const FakeAnswer, answer);
    QFETCH(const bool, secure);
    QFETCH(const int, kind);
    QFETCH(const QString, text);
    esp().answers = {answer};
    const osd::Http::Reply reply = ask(call("/api/v1/info", secure));
    QCOMPARE(int(reply.response.kind), kind);
    QCOMPARE(QString::fromStdString(reply.response.detail.render()), text);
    QCOMPARE(reply.response.status, 0);
    QVERIFY(reply.response.body.empty());
    QCOMPARE(esp().openClients, 0);
}

void TestDevicePort::httpSlow_data()
{
    QTest::addColumn<QString>("path");
    QTest::addColumn<int>("pauses"); // of 500 ms before each piece
    QTest::addColumn<int>("pieceMs");
    QTest::addColumn<int>("pieces");
    QTest::addColumn<QString>("limit"); // empty: in time
    QTest::newRow("pauses") << u"/api/v1/info"_s << 10 << 0 << 3 << QString();
    QTest::newRow("silent") << u"/api/v1/info"_s << 25 << 0 << 1 << u"10"_s;
    QTest::newRow("object too slow") << u"/api/v1/info"_s << 0 << 2500 << 10 << u"20"_s;
    QTest::newRow("list may take longer") << u"/api/v1/spool"_s << 1 << 2500 << 10 << QString();
    QTest::newRow("list too slow") << u"/api/v1/spool"_s << 0 << 2500 << 30 << u"60"_s;
}

void TestDevicePort::httpSlow()
{
    QFETCH(const QString, path);
    QFETCH(const int, pauses);
    QFETCH(const int, pieceMs);
    QFETCH(const int, pieces);
    QFETCH(const QString, limit);
    FakeAnswer a;
    a.pieceMs = pieceMs;
    a.pieces.push_back("[");
    for (int i = 0; i < pieces; ++i) {
        a.pieces.insert(a.pieces.end(), std::size_t(pauses), "");
        a.pieces.push_back(i + 1 < pieces ? " " : "]");
    }
    esp().answers = {a};
    const osd::Http::Reply reply = ask(call(path.toStdString()));
    QCOMPARE(reply.response.kind, limit.isEmpty() ? Response::Kind::Answer : Response::Kind::Timeout);
    if (!limit.isEmpty())
        QCOMPARE(QString::fromStdString(reply.response.detail.render()), limit);
    QCOMPARE(reply.goodList, limit.isEmpty() && path.endsWith(u"spool"_s));
    // No header at all
    a = {};
    a.headerResult = -ESP_ERR_HTTP_EAGAIN;
    esp().answers = {a};
    QCOMPARE(ask(call()).response.kind, Response::Kind::Timeout);
}

void TestDevicePort::httpOwnAuthority()
{
    // Trusted besides the known ones
    esp().answers = {answer({"{}"})};
    auto c = call("/api/v1/info", true);
    c->ca = Certificate;
    QCOMPARE(ask(std::move(c)).response.kind, Response::Kind::Answer);
    QVERIFY(esp().trustsOwn);
    // Not for the next request
    esp().answers = {answer({"{}"})};
    QCOMPARE(ask(call("/api/v1/info", true)).response.kind, Response::Kind::Answer);
    QVERIFY(!esp().trustsOwn);
    // No match: again with the known ones alone
    FakeAnswer unknown;
    unknown.opened = ESP_ERR_HTTP_CONNECT;
    unknown.tls = 0x3000;
    esp().requests.clear();
    esp().answers = {unknown, answer({"{}"})};
    c = call("/api/v1/info", true);
    c->ca = Certificate;
    QCOMPARE(ask(std::move(c)).response.kind, Response::Kind::Answer);
    QCOMPARE(esp().requests.size(), std::size_t(2));
    QVERIFY(!esp().trustsOwn);
    // No own one: no second try
    esp().requests.clear();
    esp().answers = {unknown, answer({"{}"})};
    QCOMPARE(ask(call("/api/v1/info", true)).response.kind, Response::Kind::Unreachable);
    QCOMPARE(esp().requests.size(), std::size_t(1));
    // Not a certificate
    esp().requests.clear();
    c = call("/api/v1/info", true);
    c->ca = "made up";
    const osd::Http::Reply reply = ask(std::move(c));
    QCOMPARE(reply.response.kind, Response::Kind::Unreachable);
    QCOMPARE(reply.response.detail.render(), std::string("the file /OmniSpool/ca.pem on the microSD card is not a certificate"));
    QVERIFY(esp().requests.empty());
    // Unknown name: nobody is asked
    c = call();
    c->server.host = "none.example";
    QCOMPARE(ask(std::move(c)).response.detail.render(), osc::onlineText(osc::Online::HostNotFound).render());
    QVERIFY(esp().requests.empty());
}

void TestDevicePort::httpGivenUp()
{
    const osd::Http http = osd::httpClient();
    std::atomic<int> reads{0};
    std::atomic<bool> goOn{false};
    esp().answers = {answer({"first"}), answer({"second"})};
    esp().onRead = [&] {
        if (reads++ == 0) {
            while (!goOn)
                vTaskDelay(1);
        }
    };
    http.send(call());
    QVERIFY(until([&] { return reads == 1; }));
    http.abandon();
    osd::Http::Reply reply;
    QVERIFY(!http.next(&reply));
    http.send(call()); // waits for the end of the first
    goOn = true;
    QVERIFY(until([&] { return http.next(&reply); }));
    QCOMPARE(reply.response.body, osc::Bytes("second"));
    QVERIFY(!http.next(&reply));
    esp().onRead = {};
}

// ---- Data of the tag types

namespace {

// Stored blocks of RFC 1951
std::string stored(const std::string &text)
{
    std::string out;
    for (std::size_t at = 0; at == 0 || at < text.size(); at += 3000) {
        const std::string part = text.substr(at, 3000);
        const auto size = unsigned(part.size());
        out += char(at + 3000 >= text.size());
        out += char(size);
        out += char(size >> 8);
        out += char(~size);
        out += char(~size >> 8);
        out += part;
    }
    return out;
}

// RFC 1952 around them
std::string packed(const std::string &text, int flags)
{
    std::string out("\x1F\x8B\x08", 3);
    out += char(flags) + std::string(6, '\0');
    if (flags & 4)
        out += std::string("\x03\0abc", 5);
    if (flags & 8)
        out += std::string("name\0", 5);
    if (flags & 16)
        out += std::string("comment\0", 8);
    if (flags & 2)
        out += "cs";
    return out + stored(text) + "checksum";
}

// First 100 bytes in pieces of this size
std::vector<std::string> cut(const std::string &text, std::size_t size)
{
    std::vector<std::string> pieces;
    for (std::size_t at = 0; at < text.size(); at += pieces.back().size())
        pieces.push_back(text.substr(at, at < 100 ? size : 700));
    return pieces;
}

// RFC 1950
std::string zlib(const std::string &text)
{
    std::uint32_t low = 1, high = 0;
    for (const char c : text) {
        low = (low + std::uint8_t(c)) % 65521;
        high = (high + low) % 65521;
    }
    return "\x78\xDA" + stored(text) + bigEndian(int(high)) + bigEndian(int(low));
}

using osd::DataKind;
using osd::DataJob;

// As from a buffer: other bytes around it
bool feed(osc::Unpacker *unpacker, std::string_view piece)
{
    const std::string buffer = std::string(3, '\xFF').append(piece).append(3, '\xFF');
    return unpacker->feed(buffer.data() + 3, piece.size());
}

// The projects, for the imitated decoder
struct Projects
{
    FakeOriginals web;
    std::size_t size = 2048; // of the first pieces

    Projects()
    {
        FakeGit::level = 0;
        web.setDate(DataKind::OpenSpool, u"2099-01-02T03:04:05Z"_s); // newer than built in
        esp().server = [this](const FakeRequest &r) { return answerTo(r); };
    }
    ~Projects() { FakeGit::level = -1; }

    FakeAnswer answerTo(const FakeRequest &r)
    {
        const std::optional<DataKind> kind = kindOf(r);
        if (!kind)
            return answer({}, 404);
        FakeGit &git = web.git[*kind];
        std::string body;
        if (r.verb == "POST") {
            body = git.answer(QByteArray::fromStdString(r.body)).toStdString();
        } else if (r.url.find("/tar.gz/refs/heads/main") != std::string::npos) {
            body = packed(git.archive().toStdString(), 0);
        } else {
            const std::string start = "/" + git.commit().toStdString() + "/";
            const std::size_t at = r.url.find(start);
            const auto file = git.files.constFind(QByteArray::fromStdString(at == std::string::npos ? "" : r.url.substr(at + start.size())));
            if (file == git.files.constEnd())
                return answer({"404: Not Found"}, 404);
            body = packed(file->toStdString(), 0);
            for (int i = 0; i < 4; ++i) // its size, RFC 1952
                body[body.size() - 4 + std::size_t(i)] = char(file->size() >> 8 * i);
        }
        return answer(cut(body, size));
    }
    std::optional<DataKind> kindOf(const FakeRequest &r) const
    {
        for (auto it = web.git.keyBegin(); it != web.git.keyEnd(); ++it) {
            if (r.url.find("/" + FakeProjects::repository(*it).toStdString() + "/") != std::string::npos)
                return *it;
        }
        return {};
    }
    QMap<QByteArray, QByteArray> wanted(DataKind kind) const
    {
        QMap<QByteArray, QByteArray> files = web.git[kind].files;
        files.remove("README.md");
        return files;
    }
};

osd::DataReply load(const osd::DataPort &port, const DataJob &job)
{
    osd::DataReply reply;
    port.start(job);
    if (!until([&] { return port.next(&reply); }))
        qWarning("no reply");
    if (!until([&] { return !port.busy(); }))
        qWarning("still busy");
    return reply;
}

std::string errorOf(const osd::DataReply &reply)
{
    return reply.failed.empty() ? std::string() : reply.failed.front().error.render();
}

// What the files on the card hold
QMap<QByteArray, QByteArray> found(const Card &card, DataKind kind)
{
    QMap<QByteArray, QByteArray> out;
    const std::unique_ptr<osd::Originals::Reader> files = osd::Originals{card.storage, osd::newUnpacker, {}}.open(kind);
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

const DataJob All{std::begin(osc::database::Kinds), std::end(osc::database::Kinds)};

void kinds()
{
    QTest::addColumn<DataKind>("kind");
    for (const DataKind kind : All)
        QTest::newRow(osc::database::name(kind)) << kind;
}

int count(const std::string &part = {})
{
    const std::lock_guard<std::recursive_mutex> lock(esp().lock); // tasks may still run
    int n = 0;
    for (const FakeRequest &r : esp().requests)
        n += r.url.find(part) != std::string::npos;
    return n;
}

constexpr char Raw[] = "raw.githubusercontent.com";

} // namespace

void TestDevicePort::unpacks_data()
{
    QTest::addColumn<int>("flags"); // -1: zlib
    QTest::newRow("zlib") << -1;
    for (const int flags : {0, 8, 18, 30})
        QTest::addRow("gzip, flags %d", flags) << flags;
}

// One after another; what follows stays unread
void TestDevicePort::unpacks()
{
    QFETCH(const int, flags);
    const auto format = flags < 0 ? osc::Unpacker::Format::Zlib : osc::Unpacker::Format::Gzip;
    const std::unique_ptr<osc::Unpacker> unpacker = osd::newUnpacker();
    // Also across the end of its window
    for (const std::size_t length : {std::size_t(0), std::size_t(5), std::size_t(TINFL_LZ_DICT_SIZE), std::size_t(70000)}) {
        std::string content;
        while (content.size() < length)
            content += std::to_string(content.size() * 7919);
        content.resize(length);
        const std::string file = flags < 0 ? zlib(content) : packed(content, flags), all = file + "PACK and more";
        for (const std::size_t size : {std::size_t(1), std::size_t(7), std::size_t(2048), all.size()}) {
            std::string out;
            unpacker->start(format, [&out](const char *data, std::size_t n) {
                out.append(data, n);
                return true;
            });
            std::size_t at = 0;
            while (at < all.size() && !unpacker->isComplete()) {
                QVERIFY(feed(unpacker.get(), std::string_view(all).substr(at, size)));
                QVERIFY(unpacker->used() > 0);
                at += unpacker->used();
            }
            QVERIFY(unpacker->isComplete());
            QVERIFY(out == content);
            QCOMPARE(at, file.size());
        }
        // Refused by who gets it
        unpacker->start(format, [](const char *, std::size_t) { return false; });
        QCOMPARE(unpacker->feed(file.data(), file.size()), length == 0);
    }
}

void TestDevicePort::unpacksDamaged_data()
{
    QTest::addColumn<bool>("isZlib");
    QTest::addColumn<QByteArray>("file");
    QTest::addColumn<bool>("refused"); // else only never complete
    const std::string gzip = packed("{}", 0), named = std::string("\x1F\x8B\x08\x08", 4) + std::string(6000, 'n'), good = zlib("content");
    const auto row = [](const char *name, bool isZlib, const std::string &file, bool refused) {
        QTest::newRow(name) << isZlib << QByteArray::fromStdString(file) << refused;
    };
    row("not gzip", false, std::string(40, 'x'), true);
    row("zlib as gzip", false, good, true);
    row("other method", false, std::string("\x1F\x8B\x07", 3) + gzip.substr(3), true);
    row("endless name", false, named, true);
    row("broken block", false, gzip.substr(0, 11) + "xxxx" + gzip.substr(15), true);
    row("only a head", false, gzip.substr(0, 9), false);
    row("without its sum", false, gzip.substr(0, gzip.size() - 8), false);
    row("half of its sum", false, gzip.substr(0, gzip.size() - 3), false);
    row("empty", true, {}, false);
    row("gzip as zlib", true, gzip, true);
    row("no zlib head", true, "content", true);
    row("cut", true, good.substr(0, good.size() - 7), false);
    row("no sum", true, good.substr(0, good.size() - 4), false);
    std::string wrong = good;
    wrong.back() ^= 1;
    row("wrong sum", true, wrong, true);
    wrong = good;
    wrong[3] ^= 1; // size of the block
    row("other size", true, wrong, true);
}

void TestDevicePort::unpacksDamaged()
{
    QFETCH(const bool, isZlib);
    QFETCH(const QByteArray, file);
    QFETCH(const bool, refused);
    const std::unique_ptr<osc::Unpacker> unpacker = osd::newUnpacker();
    for (const qsizetype size : {qsizetype(1), qsizetype(4096)}) {
        unpacker->start(isZlib ? osc::Unpacker::Format::Zlib : osc::Unpacker::Format::Gzip,
                        [](const char *, std::size_t) { return true; });
        bool good = true;
        for (qsizetype at = 0; at < file.size() && good; at += size)
            good = feed(unpacker.get(), std::string_view(file).substr(std::size_t(at), std::size_t(size)));
        QCOMPARE(good, !refused);
        QVERIFY(!unpacker->isComplete());
        // The next one is not concerned
        const std::string next = zlib("next");
        unpacker->start(osc::Unpacker::Format::Zlib, [](const char *, std::size_t) { return true; });
        QVERIFY(unpacker->feed(next.data(), next.size()) && unpacker->isComplete());
    }
}

void TestDevicePort::dataLoads_data()
{
    QTest::addColumn<DataKind>("kind");
    QTest::addColumn<int>("size");
    for (const DataKind kind : All) {
        for (const int size : {1, 2048})
            QTest::addRow("%s in %d", osc::database::name(kind), size) << kind << size;
    }
}

void TestDevicePort::dataLoads()
{
    QFETCH(const DataKind, kind);
    QFETCH(const int, size);
    Projects projects;
    projects.size = std::size_t(size);
    Card card(true);
    osd::DataClaim claim;
    std::atomic<bool> external{true};
    esp().onRead = [&external] { external = external && esp().smallBlocks == 0; };
    const osd::DataPort port = osd::dataPort(card.storage, &claim);
    osd::DataReply reply = load(port, {kind});
    QVERIFY2(reply.failed.empty() && reply.changed, errorOf(reply).c_str());
    QVERIFY(external); // thousands of small blocks
    QCOMPARE(found(card, kind), projects.wanted(kind));
    QVERIFY(osd::dataState(card.storage, kind).isComplete);
    QCOMPARE(QDir(card.disk("/OmniSpool/originals")).entryList(QDir::Files).size(), 2); // nothing else stays
    const osd::DataProgress progress = port.progress();
    QVERIFY(progress.kind == kind && progress.total > 0 && progress.done <= progress.total);
    for (const FakeRequest &r : esp().requests) {
        const bool post = r.verb == "POST", raw = r.url.find(Raw) != std::string::npos;
        QVERIFY(r.secure);
        QCOMPARE(r.headers.at("Accept-Encoding"), std::string(raw ? "gzip" : "identity"));
        QCOMPARE(r.announced, int(r.body.size()));
        QCOMPARE(!r.body.empty(), post);
        for (const auto &[name, value] : osc::database::GitHeaders)
            QCOMPARE(r.headers.count(name) ? r.headers.at(name) : std::string(), std::string(post ? value : ""));
    }
    // Nothing newer: one request
    esp().requests.clear();
    esp().connections = 0;
    reply = load(port, {kind});
    QVERIFY(reply.failed.empty() && !reply.changed);
    QCOMPARE(esp().requests.size(), std::size_t(1));
    QCOMPARE(esp().openClients, 0);
    QVERIFY(!claim.isTaken());
    esp().onRead = {};
}

// Requests larger than one write, too
void TestDevicePort::dataUpdates()
{
    Projects projects;
    auto &files = projects.web.git[DataKind::OpenPrintTag].files;
    const auto add = [&files](const char *name, int count) {
        for (int i = 0; i < count; ++i)
            files.insert("data/materials/acme/" + (name + QByteArray::number(i)) + ".yaml", name + QByteArray::number(i) + '\n');
    };
    add("old", 600); // else the archive is faster
    Card card(true);
    osd::DataClaim claim;
    const osd::DataPort port = osd::dataPort(card.storage, &claim);
    QVERIFY(load(port, {DataKind::OpenPrintTag}).failed.empty());
    add("new", 400);
    projects.web.setDate(DataKind::OpenPrintTag, u"2026-01-03T03:04:05Z"_s);
    esp().requests.clear();
    esp().connections = 0;
    const osd::DataReply reply = load(port, {DataKind::OpenPrintTag});
    QVERIFY2(reply.failed.empty() && reply.changed, errorOf(reply).c_str());
    QCOMPARE(found(card, DataKind::OpenPrintTag), projects.wanted(DataKind::OpenPrintTag));
    std::size_t longest = 0;
    for (const FakeRequest &r : esp().requests) {
        QCOMPARE(r.verb, std::string("POST"));
        longest = std::max(longest, r.body.size());
    }
    QVERIFY(longest > 16384);
    QCOMPARE(esp().connections, 1);
}

// github.com stays open over all kinds
void TestDevicePort::dataConnections()
{
    Projects projects;
    Card card(true);
    osd::DataClaim claim;
    const osd::DataPort port = osd::dataPort(card.storage, &claim);
    osd::DataReply reply = load(port, All);
    QVERIFY2(reply.failed.empty() && reply.changed, errorOf(reply).c_str());
    for (const DataKind kind : All)
        QCOMPARE(found(card, kind), projects.wanted(kind));
    esp().requests.clear();
    esp().connections = 0;
    esp().mostHandshakes = 0;
    reply = load(port, All);
    QVERIFY(reply.failed.empty() && !reply.changed);
    QCOMPARE(esp().requests.size(), All.size());
    QCOMPARE(esp().connections, 1);
    // An answer read only in part ends it
    esp().connections = 0;
    card.put(osd::dataPath(osc::originals::indexName(DataKind::Bambu)), "x");
    reply = load(port, {DataKind::Bambu, DataKind::OpenSpool});
    QVERIFY2(reply.failed.empty() && reply.changed, errorOf(reply).c_str());
    QCOMPARE(esp().connections, 1);
}

// Four at once, one handshake at a time
void TestDevicePort::dataSingles()
{
    Projects projects;
    Card card(true);
    osd::DataClaim claim;
    std::atomic<int> reads{0}, most{0};
    esp().handshakeMs = 5;
    esp().mostHandshakes = 0;
    esp().onRead = [&] {
        const int now = ++reads;
        if (now > most)
            most = now;
        vTaskDelay(10);
        --reads;
    };
    const osd::DataPort port = osd::dataPort(card.storage, &claim);
    const osd::DataReply reply = load(port, {DataKind::TigerTag});
    esp().onRead = {};
    esp().handshakeMs = 0;
    QVERIFY2(reply.failed.empty() && reply.changed, errorOf(reply).c_str());
    QCOMPARE(most.load(), 4);
    QCOMPARE(esp().mostHandshakes.load(), 1);
    QCOMPARE(esp().stackCaps.at("download"), UBaseType_t(MALLOC_CAP_SPIRAM));
    const int singles = count(Raw);
    QCOMPARE(singles, int(projects.wanted(DataKind::TigerTag).size())); // each once
    QCOMPARE(esp().connections, 1 + 4);
    QCOMPARE(found(card, DataKind::TigerTag), projects.wanted(DataKind::TigerTag));
    QCOMPARE(esp().openClients, 0);
}

// First file slow: not all others come
void TestDevicePort::dataSinglesLimit()
{
    Projects projects;
    auto &files = projects.web.git[DataKind::TigerTag].files;
    files = {{"database/id_brand.json", "[]"}};
    for (int i = 0; i < 8; ++i)
        files["database/brands/id_" + QByteArray::number(i) + ".json"] = QByteArray(700 * 1024, char('a' + i));
    Card card(true);
    osd::DataClaim claim;
    std::atomic<bool> goOn{false};
    std::atomic<std::thread::id> first{};
    esp().server = [&](const FakeRequest &r) {
        if (r.url.find("id_brand.json") != std::string::npos)
            first = std::this_thread::get_id();
        FakeAnswer a = projects.answerTo(r);
        a.pieces = {std::accumulate(a.pieces.begin(), a.pieces.end(), std::string())}; // faster
        return a;
    };
    esp().onRead = [&] {
        while (!goOn && first.load() == std::this_thread::get_id())
            vTaskDelay(1);
    };
    const osd::DataPort port = osd::dataPort(card.storage, &claim);
    port.start({DataKind::TigerTag});
    QVERIFY(until([] { return count(Raw) >= 4; }));
    QTest::qWait(300);
    QVERIFY(count(Raw) <= 1 + 3 + 3); // 2 MB, and those that run
    goOn = true;
    osd::DataReply reply;
    QVERIFY(until([&] { return port.next(&reply); }));
    QVERIFY2(reply.failed.empty(), errorOf(reply).c_str());
    QCOMPARE(found(card, DataKind::TigerTag), projects.wanted(DataKind::TigerTag));
    QVERIFY(until([&] { return !port.busy(); }));
    esp().onRead = {};
}

// Little: one after another; none: an error
void TestDevicePort::dataMemory()
{
    Projects projects;
    Card card(true);
    osd::DataClaim claim;
    const std::size_t all = esp().freePsram;
    const auto restore = qScopeGuard([all] {
        esp().freePsram = all;
        esp().onRead = {};
    });
    esp().freePsram = 2 * 1024 * 1024;
    osd::DataReply reply = load(osd::dataPort(card.storage, &claim), {DataKind::TigerTag});
    QVERIFY2(reply.failed.empty(), errorOf(reply).c_str());
    QCOMPARE(found(card, DataKind::TigerTag), projects.wanted(DataKind::TigerTag));
    // The others hold it all
    Card other(true);
    esp().freePsram = all;
    esp().requests.clear();
    std::atomic<std::thread::id> first{};
    esp().server = [&](const FakeRequest &r) {
        if (first.load() == std::thread::id() && r.url.find(Raw) != std::string::npos)
            first = std::this_thread::get_id();
        return projects.answerTo(r);
    };
    esp().onRead = [&] {
        if (first.load() != std::this_thread::get_id())
            return;
        while (count(Raw) < 6)
            vTaskDelay(1);
        esp().freePsram = 500000;
    };
    reply = load(osd::dataPort(other.storage, &claim), {DataKind::TigerTag});
    QCOMPARE(QString::fromStdString(errorOf(reply)), u"Download failed: out of memory"_s);
}

// Lost while others were first: once more
void TestDevicePort::dataAgain()
{
    Projects projects;
    Card card(true);
    osd::DataClaim claim;
    std::string lost;
    std::atomic<int> asked{0};
    std::atomic<bool> again{false};
    std::atomic<std::thread::id> first{};
    esp().server = [&](const FakeRequest &r) { // one at a time
        FakeAnswer a = projects.answerTo(r);
        // Under load they come in any order
        if (r.url.find("/id_aspect.json") != std::string::npos)
            first = std::this_thread::get_id();
        else if (lost.empty() && r.url.find(Raw) != std::string::npos)
            lost = r.url;
        if (r.url == lost) {
            a.complete = ++asked > 1;
            again = again || asked > 1;
        }
        return a;
    };
    esp().onRead = [&] {
        while (!again && first.load() == std::this_thread::get_id())
            vTaskDelay(1);
    };
    const osd::DataReply reply = load(osd::dataPort(card.storage, &claim), {DataKind::TigerTag});
    esp().onRead = {};
    QVERIFY2(reply.failed.empty(), errorOf(reply).c_str());
    QCOMPARE(asked.load(), 2);
    QCOMPARE(found(card, DataKind::TigerTag), projects.wanted(DataKind::TigerTag));
}

void TestDevicePort::dataSinglesFail_data()
{
    QTest::addColumn<FakeAnswer>("answer");
    QTest::addColumn<QString>("text");
    const auto online = [](osc::Online what) { return u"Download failed: "_s + QString::fromStdString(osc::onlineText(what).render()); };
    FakeAnswer a;
    a.headerResult = -ESP_ERR_HTTP_EAGAIN;
    QTest::newRow("silent") << a << online(osc::Online::TimedOut).replace(u"%1"_s, u"10"_s);
    a = answer({"{\"a"});
    a.complete = false;
    QTest::newRow("cut off") << a << online(osc::Online::Lost);
    QTest::newRow("missing") << answer({}, 404) << u"Download failed: HTTP 404"_s;
    QTest::newRow("too many") << answer({}, 429) << u"Download failed: too many downloads, try again later"_s;
    QTest::newRow("other content") << answer({packed("other", 0)}) << u"The data on the internet is incomplete. Try again later."_s;
    QTest::newRow("not packed") << answer({"other"}) << u"The data on the internet is incomplete. Try again later."_s;
}

// Files before it stay for next time
void TestDevicePort::dataSinglesFail()
{
    QFETCH(const FakeAnswer, answer);
    QFETCH(const QString, text);
    Projects projects;
    Card card(true);
    osd::DataClaim claim;
    esp().server = [&](const FakeRequest &r) {
        return r.url.find("brands/id_15.json") == std::string::npos ? projects.answerTo(r) : answer;
    };
    const osd::DataPort port = osd::dataPort(card.storage, &claim);
    osd::DataReply reply = load(port, {DataKind::TigerTag});
    QCOMPARE(QString::fromStdString(errorOf(reply)), text);
    const osd::DataState state = osd::dataState(card.storage, DataKind::TigerTag);
    QVERIFY(!state.date.empty() && !state.isComplete);
    esp().requests.clear();
    esp().server = [&](const FakeRequest &r) { return projects.answerTo(r); };
    reply = load(port, {DataKind::TigerTag});
    QVERIFY2(reply.failed.empty() && reply.changed, errorOf(reply).c_str());
    QVERIFY(count(Raw) < 20);
    QCOMPARE(found(card, DataKind::TigerTag), projects.wanted(DataKind::TigerTag));
    // Without its tasks
    Card other(true);
    esp().noTask = "download";
    reply = load(osd::dataPort(other.storage, &claim), {DataKind::TigerTag});
    esp().noTask.clear();
    QCOMPARE(QString::fromStdString(errorOf(reply)), u"Download failed: out of memory"_s);
}

void TestDevicePort::dataFails_data()
{
    QTest::addColumn<FakeAnswer>("answer");
    QTest::addColumn<QString>("text");
    const auto online = [](osc::Online what) { return u"Download failed: "_s + QString::fromStdString(osc::onlineText(what).render()); };
    const QString bad = u"The data on the internet is incomplete. Try again later."_s;
    FakeAnswer a;
    a.opened = ESP_ERR_HTTP_CONNECT;
    QTest::newRow("not reachable") << a << online(osc::Online::NotReachable);
    a.tls = 0x2700;
    QTest::newRow("not encrypted") << a << online(osc::Online::NotEncrypted).replace(u"%1"_s, QString::number(0x2700));
    a = {};
    a.headerResult = -ESP_ERR_HTTP_EAGAIN;
    QTest::newRow("silent") << a << online(osc::Online::TimedOut);
    a.headerResult = -1;
    QTest::newRow("lost") << a << online(osc::Online::Lost);
    a = answer({"003d"});
    a.complete = false;
    QTest::newRow("cut off") << a << online(osc::Online::Lost);
    a = answer(std::vector<std::string>(50, ""));
    QTest::newRow("silent in the middle") << a << online(osc::Online::TimedOut);
    QTest::newRow("moved") << answer({}, 302) << u"Download failed: HTTP 302"_s;
    QTest::newRow("web page") << answer({"<html></html>"}) << bad;
    QTest::newRow("empty") << answer({}) << bad;
}

void TestDevicePort::dataFails()
{
    QFETCH(const FakeAnswer, answer);
    QFETCH(QString, text);
    const QString limit = text;
    for (const DataKind kind : All) {
        Card card(true);
        osd::DataClaim claim;
        esp().requests.clear();
        esp().answers = {answer};
        const osd::DataReply reply = load(osd::dataPort(card.storage, &claim), {kind});
        QVERIFY(reply.failed.size() == 1 && !reply.changed);
        // Git collects the files first
        text = QString(limit).replace(u"%1"_s, esp().requests[0].verb == "POST" ? u"20"_s : u"10"_s);
        QCOMPARE(QString::fromStdString(errorOf(reply)), text);
        QCOMPARE(esp().requests.size(), std::size_t(1));
        QVERIFY(!QFileInfo::exists(card.disk("/OmniSpool/originals")) || QDir(card.disk("/OmniSpool/originals")).isEmpty());
        QCOMPARE(esp().openClients, 0);
    }
}

// The server closed it meanwhile: once more
void TestDevicePort::dataEndedConnection()
{
    Projects projects;
    Card card(true);
    osd::DataClaim claim;
    int asked = 0;
    esp().server = [&](const FakeRequest &r) {
        FakeAnswer closed;
        closed.headerResult = -1;
        return ++asked == 2 ? closed : projects.answerTo(r);
    };
    const osd::DataPort port = osd::dataPort(card.storage, &claim);
    const osd::DataReply reply = load(port, {DataKind::Bambu});
    QVERIFY2(reply.failed.empty(), errorOf(reply).c_str());
    QCOMPARE(esp().requests[1].body, esp().requests[2].body); // sent again
    QVERIFY(!esp().requests[1].body.empty());
    QCOMPARE(esp().connections, 2);
}

void TestDevicePort::dataNotSaved_data()
{
    QTest::addColumn<DataKind>("kind");
    QTest::addColumn<QString>("fault");
    QTest::addColumn<QString>("text");
    for (const DataKind kind : All) {
        const auto row = [kind](const char *fault, const QString &text) {
            QTest::addRow("%s %s", osc::database::name(kind), fault) << kind << QString::fromLatin1(fault) << text;
        };
        row("no memory", u"Download failed: out of memory"_s);
        row("full", u"The microSD card is full."_s);
        row("not written", u"The data could not be saved."_s);
        row("read back differs", u"The data could not be saved."_s);
    }
}

// Old files stay readable, nothing else left
void TestDevicePort::dataNotSaved()
{
    QFETCH(const DataKind, kind);
    QFETCH(const QString, fault);
    QFETCH(const QString, text);
    Projects projects;
    for (const bool withOld : {false, true}) {
        Card card(true);
        osd::DataClaim claim;
        const osd::DataPort port = osd::dataPort(card.storage, &claim);
        projects.web.setDate(kind, u"2099-01-02T03:04:05Z"_s);
        if (withOld)
            QVERIFY(load(port, {kind}).failed.empty());
        const auto before = found(card, kind);
        const char *const name = kind == DataKind::OpenSpool  ? "filaments/new.json"
            : kind == DataKind::OpenPrintTag ? "data/brands/new.yaml"
            : kind == DataKind::TigerTag     ? "database/brands/id_new.json"
                                             : "ABS/ABS/Red/0B000001/new-dump.bin";
        projects.web.git[kind].files.insert(name, QByteArray(1024, withOld ? 'x' : 'y'));
        projects.web.setDate(kind, u"2099-01-03T03:04:05Z"_s);
        if (fault == u"no memory")
            esp().freePsram = 900000;
        if (fault == u"full")
            esp().sdRoom = 10;
        esp().sdBroken = fault == u"not written";
        esp().sdFlips = fault == u"read back differs";
        const osd::DataReply reply = load(port, {kind});
        esp().freePsram = 6800000;
        esp().sdRoom = SIZE_MAX;
        esp().sdBroken = esp().sdFlips = false;
        QVERIFY(!reply.changed);
        QCOMPARE(QString::fromStdString(errorOf(reply)), text);
        QCOMPARE(found(card, kind), before);
        const QStringList left = QDir(card.disk("/OmniSpool/originals")).entryList(QDir::Files);
        QCOMPARE(left.size(), withOld ? 2 : 0);
    }
}

// The page of an error ends with it
void TestDevicePort::dataAfterError()
{
    Projects projects;
    Card card(true);
    osd::DataClaim claim;
    projects.web.git.remove(DataKind::OpenSpool);
    projects.web.git.remove(DataKind::TigerTag);
    esp().server = [&projects](const FakeRequest &r) {
        return projects.kindOf(r) ? projects.answerTo(r) : answer({"404: Not Found"}, 404);
    };
    const osd::DataReply reply = load(osd::dataPort(card.storage, &claim), All);
    QCOMPARE(reply.failed.size(), std::size_t(1));
    QCOMPARE(reply.failed[0].kinds, (DataJob{DataKind::OpenSpool, DataKind::TigerTag}));
    QCOMPARE(errorOf(reply), std::string("Download failed: HTTP 404"));
    for (const DataKind kind : {DataKind::OpenPrintTag, DataKind::Bambu})
        QCOMPARE(found(card, kind), projects.wanted(kind));
}

void TestDevicePort::dataGivenUp_data()
{
    kinds();
}

// While it loads, and between two writes
void TestDevicePort::dataGivenUp()
{
    QFETCH(const DataKind, kind);
    Projects projects;
    for (int from = 0; from < 12; ++from) {
        for (const bool writes : {false, true}) {
            Card card(true);
            osd::DataClaim claim;
            std::atomic<int> times{0};
            std::atomic<bool> waits{false}, goOn{false};
            esp().requests.clear();
            (writes ? esp().onSdWrite : esp().onRead) = [&] {
                if (times++ < from)
                    return;
                waits = true;
                while (!goOn)
                    vTaskDelay(1);
            };
            const osd::DataPort port = osd::dataPort(card.storage, &claim);
            port.start({kind, DataKind::OpenSpool});
            osd::DataReply reply;
            bool ended = false;
            QVERIFY(until([&] { return waits || (ended = ended || port.next(&reply)); }));
            const bool given = waits;
            const int asked = count();
            if (given) {
                QVERIFY(!claim.take()); // nor the PC now
                port.abandon();
                QVERIFY(port.busy());
                // One at a time
                port.start({kind});
                QVERIFY(port.next(&reply));
                QCOMPARE(errorOf(reply), osd::downloadStillEnds().render());
            }
            goOn = true;
            QVERIFY(until([&] { return !port.busy(); }));
            if (given) {
                QVERIFY(!port.next(&reply)); // nobody waits for it
                QVERIFY(count() <= asked + 2); // the other two that ran
            }
            esp().onRead = esp().onSdWrite = {};
            QVERIFY(!claim.isTaken());
            QCOMPARE(esp().openClients, 0);
            // The next time the rest
            reply = load(port, {kind});
            QVERIFY2(reply.failed.empty(), errorOf(reply).c_str());
            QCOMPARE(found(card, kind), projects.wanted(kind));
        }
    }
}

void TestDevicePort::dataRefused()
{
    Projects projects;
    Card card(true);
    osd::DataClaim claim;
    const osd::DataPort port = osd::dataPort(card.storage, &claim);
    osd::DataReply reply;
    // Not while the PC sends
    QVERIFY(claim.take());
    port.start({DataKind::TigerTag});
    QVERIFY(port.next(&reply) && !reply.failed.empty());
    QVERIFY(claim.isTaken());
    claim.free();
    esp().noTasks = true;
    port.start({DataKind::TigerTag});
    QVERIFY(port.next(&reply) && !port.busy());
    QCOMPARE(errorOf(reply), osc::onlineText(osc::Online::NoMemory).render());
    QVERIFY(!claim.isTaken());
}

// Two at once restarted the display
void TestDevicePort::oneHandshake()
{
    Projects projects;
    Card card(true);
    osd::DataClaim claim;
    esp().handshakeMs = 20;
    esp().mostHandshakes = 0;
    const osd::DataPort port = osd::dataPort(card.storage, &claim);
    const osd::Http http = osd::httpClient();
    const auto server = esp().server;
    esp().server = [server](const FakeRequest &r) { return r.host.empty() ? server(r) : answer({"{}"}); };
    port.start(All);
    osd::DataReply reply;
    osd::Http::Reply other;
    int asked = 0;
    while (!port.next(&reply)) {
        http.send(call("/api/v1/info", true));
        QVERIFY(until([&] { return http.next(&other); }));
        QCOMPARE(other.response.kind, Response::Kind::Answer);
        ++asked;
    }
    QVERIFY2(reply.failed.empty(), errorOf(reply).c_str());
    QVERIFY(asked > 3);
    QCOMPARE(esp().mostHandshakes.load(), 1);
    // An update opens its connection itself
    std::atomic<bool> looks{false}, goOn{false};
    const auto waits = [&] {
        looks = true;
        while (!goOn)
            vTaskDelay(1);
    };
    fakeosu::onLook = [&](const std::string &, const std::string &, const std::function<bool()> &, osc::release::Offer *) {
        waits();
        return osu::Answer{200, {}, {}};
    };
    fakeosu::onInstall = [&](const osu::Firmware &f) {
        waits();
        f.loaded(1, 1000);
        f.loaded(2, 1000);
        bool isFree = false; // the abandoned request may take it briefly
        for (int i = 0; i < 2000 && !isFree; ++i) {
            isFree = osd::handshake().try_lock();
            vTaskDelay(isFree ? 0 : 1);
        }
        if (isFree)
            osd::handshake().unlock();
        return osu::Answer{isFree ? 200 : 500, {}, {}};
    };
    const osd::UpdatePort update = osd::updatePort("board");
    for (const bool installs : {false, true}) {
        looks = goOn = false;
        installs ? update.install("a", {}) : update.look("a");
        QVERIFY(until([&] { return looks.load(); }));
        const int before = count();
        http.send(call("/api/v1/info", true));
        QTest::qWait(50);
        QCOMPARE(count(), before);
        // Without TLS nothing has to wait
        http.abandon();
        goOn = true;
        osd::UpdatePort::Reply done;
        QVERIFY(until([&] { return update.next(&done); }));
        QCOMPARE(done.status, 200);
        QVERIFY(until([&] { return !update.busy(); }));
        http.send(call("/api/v1/info", true));
        QVERIFY(until([&] { return http.next(&other); }));
    }
    esp().handshakeMs = 0;
}

void TestDevicePort::tlsMemory()
{
    osd::moveTls();
    QVERIFY(esp().tlsMalloc);
    auto *const block = static_cast<char *>(esp().tlsMalloc(100, 3));
    QVERIFY(std::all_of(block, block + 300, [](char c) { return c == 0; }));
    heap_caps_free(block);
}

// ---- Firmware updates

void TestDevicePort::otaLooks()
{
    const osd::UpdatePort port = osd::updatePort("board");
    osd::UpdatePort::Reply reply;
    QVERIFY(!port.next(&reply) && !port.busy());
    fakeosu::onLook = [](const std::string &address, const std::string &board, const std::function<bool()> &,
                         osc::release::Offer *offer) {
        *offer = {1041, 3000000, osc::Bytes(32, 'h')};
        return osu::Answer{address == "a" && board == "board" ? 200 : 0, osc::Text("", "network"), {}};
    };
    port.look("a");
    QVERIFY(until([&] { return port.next(&reply); }));
    QCOMPARE(reply.status, 200);
    QCOMPARE(reply.offer.version, 1041);
    QCOMPARE(reply.network.render(), std::string("network"));
    QVERIFY(reply.error.isEmpty());
    QVERIFY(!port.next(&reply));
    QVERIFY(until([&] { return !port.busy(); }));
    esp().noTasks = true;
    port.look("a");
    QVERIFY(port.next(&reply));
    QCOMPARE(reply.network.render(), osc::onlineText(osc::Online::NoMemory).render());
    QVERIFY(!port.busy());
}

void TestDevicePort::otaInstalls()
{
    const osd::UpdatePort port = osd::updatePort("board");
    osd::UpdatePort::Reply reply;
    bool good = true, keeps = true, kept = false;
    fakeosu::onInstall = [&](const osu::Firmware &f) {
        f.loaded(500, 1000);
        kept = keeps && f.keep();
        return osu::Answer{200, {}, good ? osc::Text() : osc::onlineText(osc::Online::Damaged)};
    };
    // Fails before and after it was final, works
    for (const auto &[final, works] : {std::pair(false, false), std::pair(true, false), std::pair(true, true)}) {
        keeps = final;
        good = works;
        port.install("a", {1041, 1000, {}});
        // Read only once it has ended
        QVERIFY(until([&] { return !port.busy(); }));
        std::uint32_t all = 0;
        QCOMPARE(port.loaded(&all), 500U);
        QCOMPARE(all, 1000U);
        QVERIFY(!port.abandon()); // the reply is there
        QVERIFY(port.next(&reply));
        QCOMPARE(reply.error.isEmpty(), works);
        QCOMPARE(kept, final);
        // The next start tells how it went
        QCOMPARE(esp().preferences["osd-update"].count("tried"), std::size_t(works));
    }
    const int before = esp().restarts;
    port.restart();
    QCOMPARE(esp().restarts.load(), before + 1);
}

void TestDevicePort::otaGivenUp()
{
    const osd::UpdatePort port = osd::updatePort("board");
    osd::UpdatePort::Reply reply;
    std::atomic<bool> runs{false}, goOn{false}, stopped{false}, kept{false};
    fakeosu::onInstall = [&](const osu::Firmware &f) {
        runs = true;
        while (!goOn)
            vTaskDelay(1);
        stopped = f.stop();
        kept = f.keep();
        return osu::Answer{200, {}, {}};
    };
    port.install("a", {});
    QVERIFY(until([&] { return runs.load(); }));
    QVERIFY(port.busy() && port.abandon());
    port.look("a"); // the first one still ends
    QVERIFY(port.next(&reply));
    QCOMPARE(reply.error.render(), osd::downloadStillEnds().render());
    goOn = true;
    QVERIFY(until([&] { return !port.busy(); }));
    QVERIFY(stopped && !kept);
    QVERIFY(!port.next(&reply));
    QVERIFY(!esp().preferences["osd-update"].count("tried"));
    // Too late: it is the next start already
    std::atomic<bool> final{false};
    goOn = false;
    fakeosu::onInstall = [&](const osu::Firmware &f) {
        final = f.keep();
        while (!goOn)
            vTaskDelay(1);
        return osu::Answer{200, {}, {}};
    };
    port.install("a", {});
    QVERIFY(until([&] { return final.load(); }));
    QVERIFY(!port.abandon());
    goOn = true;
    QVERIFY(until([&] { return port.next(&reply); }));
    QVERIFY(until([&] { return !port.busy(); }));
    // A search ends, too
    runs = false;
    goOn = false;
    stopped = false;
    fakeosu::onLook = [&](const std::string &, const std::string &, const std::function<bool()> &stop, osc::release::Offer *) {
        const bool before = stop();
        runs = true;
        while (!goOn)
            vTaskDelay(1);
        stopped = !before && stop();
        return osu::Answer{200, {}, {}};
    };
    port.look("a");
    QVERIFY(until([&] { return runs.load(); }));
    QVERIFY(port.busy() && port.abandon());
    goOn = true;
    QVERIFY(until([&] { return !port.busy(); }));
    QVERIFY(stopped);
    QVERIFY(!port.next(&reply));
}

void TestDevicePort::otaNote()
{
    using Note = osd::FirmwareNote;
    esp().wentBack = false;
    esp().imageState = ESP_OTA_IMG_VALID;
    QCOMPARE(osd::updateNote(), Note::None);
    osd::rememberUpdate();
    QCOMPARE(osd::updateNote(), Note::None); // flashed from the PC since then
    esp().imageState = ESP_OTA_IMG_PENDING_VERIFY;
    QCOMPARE(osd::updateNote(), Note::Checking);
    esp().imageState = ESP_OTA_IMG_VALID;
    esp().wentBack = true;
    QCOMPARE(osd::updateNote(), Note::WentBack);
    const int before = fakeosu::confirmed;
    osd::confirmFirmware();
    QCOMPARE(fakeosu::confirmed.load(), before + 1);
    QCOMPARE(osd::updateNote(), Note::None); // an old invalid slot says nothing
    esp().wentBack = false;
    esp().imageState = ESP_OTA_IMG_UNDEFINED;
}

// ---- Wi-Fi

void TestDevicePort::radioStarts()
{
    const osd::Radio radio = osd::wifiRadio();
    osd::Radio::Event event;
    QVERIFY(!radio.next(&event));
    // Each failing step undoes all, then again
    for (const std::string step : {"init", "storage", "mode", "start"}) {
        esp().wifiWorks = [step](const std::string &call) { return call != step; };
        esp().wifi.clear();
        QVERIFY(!radio.start());
        QCOMPARE(esp().wifi.back(), std::string("deinit"));
        fakeEvent(IP_EVENT, IP_EVENT_STA_LOST_IP, nullptr);
        QVERIFY(!radio.next(&event)); // no handler is left
    }
    esp().wifiWorks = {};
    esp().wifi.clear();
    QVERIFY(radio.start());
    QCOMPARE(esp().wifi, (std::vector<std::string>{"init", "storage", "mode", "start"})); // nothing in the flash
    QCOMPARE(esp().hostName, std::string("omnispool-1a2b3c"));
    QVERIFY(radio.start()); // again: no effect
    QCOMPARE(esp().wifi.size(), std::size_t(4));
}

void TestDevicePort::radioEvents()
{
    using Kind = osd::Radio::Event::Kind;
    const osd::Radio radio = osd::wifiRadio();
    QVERIFY(radio.start());
    ip_event_got_ip_t got = {};
    got.ip_info.ip.addr = inet_addr("192.0.2.7");
    wifi_event_sta_disconnected_t lost = {15};
    wifi_event_sta_scan_done_t good = {0}, bad = {1};
    fakeEvent(WIFI_EVENT, WIFI_EVENT_STA_CONNECTED, nullptr);
    fakeEvent(IP_EVENT, IP_EVENT_STA_GOT_IP, &got);
    fakeEvent(IP_EVENT, IP_EVENT_STA_LOST_IP, nullptr);
    fakeEvent(WIFI_EVENT, 99, nullptr); // of no interest
    fakeEvent(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, &lost);
    fakeEvent(WIFI_EVENT, WIFI_EVENT_SCAN_DONE, &good);
    fakeEvent(WIFI_EVENT, WIFI_EVENT_SCAN_DONE, &bad);
    const std::vector<Kind> expected = {Kind::Joined, Kind::Address, Kind::AddressLost, Kind::Lost, Kind::Found,
                                        Kind::SearchFailed};
    osd::Radio::Event event;
    for (const Kind kind : expected) {
        QVERIFY(radio.next(&event));
        QCOMPARE(int(event.kind), int(kind));
        QCOMPARE(event.address, std::string(kind == Kind::Address ? "192.0.2.7" : ""));
        QCOMPARE(event.reason, kind == Kind::Lost ? 15 : 0);
    }
    QVERIFY(!radio.next(&event));
}

void TestDevicePort::radioFinds()
{
    const osd::Radio radio = osd::wifiRadio();
    QVERIFY(radio.search());
    const auto network = [](const char *name, wifi_auth_mode_t mode, int rssi) {
        wifi_ap_record_t record = {};
        qstrncpy(reinterpret_cast<char *>(record.ssid), name, sizeof record.ssid);
        record.authmode = mode;
        record.rssi = std::int8_t(rssi);
        return record;
    };
    esp().networks = {network("Open", WIFI_AUTH_OPEN, -40),        network("Old", WIFI_AUTH_WEP, -41),
                      network("WPA", WIFI_AUTH_WPA_PSK, -42),      network("Two", WIFI_AUTH_WPA2_PSK, -43),
                      network("Mixed", WIFI_AUTH_WPA_WPA2_PSK, -44), network("Office", WIFI_AUTH_ENTERPRISE, -45),
                      network("Three", WIFI_AUTH_WPA3_PSK, -46),   network("Both", WIFI_AUTH_WPA2_WPA3_PSK, -90)};
    std::string all;
    for (const osd::Network &n : radio.found())
        all += n.ssid + '=' + n.protection + std::to_string(n.rssi) + ' ';
    QCOMPARE(all, std::string("Open=-40 Two=WPA2-43 Mixed=WPA2-44 Three=WPA3-46 Both=WPA2/WPA3-90 "));
    QCOMPARE(esp().wifi.back(), std::string("clear"));
    QVERIFY(radio.found().empty());
    esp().wifiWorks = [](const std::string &) { return false; };
    QVERIFY(!radio.search());
}

void TestDevicePort::radioJoins()
{
    const osd::Radio radio = osd::wifiRadio();
    const std::string longName(32, 's'), longPassword(63, 'p');
    QVERIFY(radio.join(longName, longPassword));
    QCOMPARE(esp().wifi, (std::vector<std::string>{"config", "connect"}));
    const auto &sta = esp().wifiConfig.sta;
    QCOMPARE(std::string(reinterpret_cast<const char *>(sta.ssid), 32), longName);
    QCOMPARE(std::string(reinterpret_cast<const char *>(sta.password)), longPassword);
    QCOMPARE(sta.threshold.authmode, WIFI_AUTH_WPA2_PSK);
    // The password does not stay in memory
    const std::uint8_t *kept = esp().wifiSource->sta.password;
    QVERIFY(std::all_of(kept, kept + 64, [](std::uint8_t b) { return b == 0; }));
    QVERIFY(radio.join("Cafe", ""));
    QCOMPARE(sta.threshold.authmode, WIFI_AUTH_OPEN);
    esp().wifi.clear();
    QVERIFY(!radio.join(std::string(33, 's'), "12345678"));
    QVERIFY(!radio.join("Cafe", std::string(64, 'p')));
    QVERIFY(esp().wifi.empty());
    esp().wifiWorks = [](const std::string &call) { return call != "config"; };
    QVERIFY(!radio.join("Cafe", "12345678"));
    QCOMPARE(esp().wifi, std::vector<std::string>{"config"});
    esp().wifiWorks = {};
    QVERIFY(radio.rejoin());
    radio.leave();
    QCOMPARE(esp().wifi.back(), std::string("disconnect"));
}

// ---- Speaker

void TestDevicePort::audio()
{
    constexpr int Amplifier = 1, Codec = 0x18;
    const auto pin = [&] {
        const std::lock_guard<std::recursive_mutex> lock(esp().lock);
        return esp().pins[Amplifier];
    };
    const auto quiet = [&] {
        const std::lock_guard<std::recursive_mutex> lock(esp().lock);
        return !esp().soundOn && esp().pins[Amplifier] == HIGH;
    };
    const auto taken = [] {
        const std::lock_guard<std::recursive_mutex> lock(esp().lock);
        return std::exchange(esp().samples, {});
    };
    const auto loud = [](const std::vector<std::int16_t> &samples) {
        return std::count_if(samples.begin(), samples.end(), [](std::int16_t s) { return s != 0; });
    };
    esp().i2c = {};
    QVERIFY(!osd::audio::begin()); // no codec
    osd::audio::play(1, 3);
    osd::audio::run(1, 3, 100);
    std::vector<std::vector<std::uint8_t>> sent;
    bool ready = false;
    int refused = 0;
    esp().i2c = [&](int address, const std::vector<std::uint8_t> &bytes, std::vector<std::uint8_t> *) {
        if (address != Codec || bytes.empty())
            return address == Codec;
        if (!ready) {
            ++refused;
            return false;
        }
        sent.push_back(bytes);
        return true;
    };
    QVERIFY(osd::audio::begin());
    QCOMPARE(refused, 1);
    QVERIFY(quiet());
    QCOMPARE(pin(), HIGH); // amplifier off
    // The codec is asked again with each tone
    osd::audio::play(1, 3);
    QVERIFY(until([&] {
        const std::lock_guard<std::recursive_mutex> lock(esp().lock);
        ready = refused == 2;
        return ready;
    }));
    QVERIFY(until(quiet));
    QVERIFY(taken().empty());
    // One tone, with silence around it
    osd::audio::play(1, 5);
    QVERIFY(until([] {
        const std::lock_guard<std::recursive_mutex> lock(esp().lock);
        return !esp().samples.empty();
    }));
    QVERIFY(until(quiet));
    QCOMPARE(sent.front(), (std::vector<std::uint8_t>{0x00, 0x1F})); // reset first
    QCOMPARE(sent.back(), (std::vector<std::uint8_t>{0x32, 0xBF}));
    const std::vector<std::int16_t> tone = taken();
    osd::Synth synth(1, 5);
    std::vector<std::int16_t> expected(200000);
    expected.resize(synth.fill(expected.data(), expected.size()));
    const auto at = std::search(tone.begin(), tone.end(), expected.begin(), expected.end());
    QVERIFY(at != tone.end());
    QVERIFY(at - tone.begin() >= 5 * 256 - 1); // the amplifier starts
    QCOMPARE(loud(tone), loud(expected));
    // A sound that ends by itself
    osd::audio::run(1, 5, 300);
    QVERIFY(until([] {
        const std::lock_guard<std::recursive_mutex> lock(esp().lock);
        return esp().samples.size() > 5 * 256;
    }));
    QVERIFY(until(quiet));
    const std::vector<std::int16_t> timed = taken();
    const auto length = std::ptrdiff_t(timed.size());
    QVERIFY2(length >= osd::Synth::Rate * 3 / 10 && length <= osd::Synth::Rate * 3 / 10 + 20 * 256, qPrintable(QString::number(length)));
    // Endless until told otherwise; a tone in between
    osd::audio::run(2, 5);
    QVERIFY(until([] {
        const std::lock_guard<std::recursive_mutex> lock(esp().lock);
        return esp().samples.size() > std::size_t(osd::Synth::Rate);
    }));
    QCOMPARE(pin(), LOW);
    osd::audio::play(1, 5);
    QVERIFY(until([&] {
        const std::lock_guard<std::recursive_mutex> lock(esp().lock);
        return std::search(esp().samples.begin(), esp().samples.end(), expected.begin(), expected.end()) != esp().samples.end();
    }));
    osd::audio::run(0, 0);
    QVERIFY(until(quiet));
    taken();
}

// ---- Screen and touch

namespace {

constexpr int Width = 320, Height = 480;
std::vector<std::uint16_t> g_shown(Width * Height, 0x1234); // memory of the panel
int g_top = 0, g_height = Height, g_start = 0; // rows shown shifted
std::vector<std::uint16_t> g_before; // memory when these rows changed
std::vector<int> g_commands;
std::vector<std::uint8_t> g_finger = {0, 0, 0, 0, 0}; // registers from 02h
bool g_touchFails = false;
int g_touchLate = 3; // readings until the chip answers

void panelTakes(int command, const std::vector<std::uint8_t> &data)
{
    static int x1 = 0, x2 = 0, y1 = 0;
    const auto number = [&data](std::size_t at) { return data[at] << 8 | data[at + 1]; };
    if (command == 0x2A) {
        x1 = number(0);
        x2 = number(2);
    } else if (command == 0x2B) {
        y1 = number(0);
    } else if (command == 0x2C) {
        for (std::size_t i = 0; i + 1 < data.size(); i += 2) {
            const int column = x1 + int(i / 2) % (x2 - x1 + 1), row = y1 + int(i / 2) / (x2 - x1 + 1);
            g_shown.at(std::size_t(row * Width + column)) = std::uint16_t(number(i));
        }
    } else if (command == 0x33) {
        g_before = g_shown;
        g_top = number(0);
        g_height = number(2);
        QCOMPARE(g_top + g_height + number(4), Height); // else the chip ignores it
    } else if (command == 0x37) {
        g_start = number(0);
    } else {
        g_commands.push_back(command);
    }
}

void touchAt(int x, int y, int points = 1)
{
    const osc::Bytes xs = bigEndian(x | 0x8000), ys = bigEndian(y | 0x1000); // event and finger number
    const std::lock_guard<std::recursive_mutex> lock(esp().lock);
    g_finger = {std::uint8_t(points), std::uint8_t(xs[0]), std::uint8_t(xs[1]), std::uint8_t(ys[0]), std::uint8_t(ys[1])};
}

// One round of the UI task
void draw(int rounds = 5)
{
    for (int i = 0; i < rounds; ++i) {
        esp().skippedUs += 40000;
        lv_timer_handler();
        vTaskDelay(1);
    }
    lv_refr_now(nullptr);
}

std::uint16_t shownAt(int x, int y)
{
    const std::lock_guard<std::recursive_mutex> lock(esp().lock);
    const int in = y - g_top;
    const bool shifted = in >= 0 && in < g_height;
    const int row = shifted ? g_top + (in + g_start - g_top + g_height) % g_height : y;
    return g_shown.at(std::size_t(row * Width + x));
}

int g_clicks = 0;

// Duty of the backlight, 256: always on
int light()
{
    const std::lock_guard<std::recursive_mutex> lock(esp().lock);
    return esp().pins[45];
}

} // namespace

void TestDevicePort::panelStarts()
{
    constexpr int Touch = 0x38;
    esp().lcd = panelTakes;
    esp().i2c = [](int address, const std::vector<std::uint8_t> &sent, std::vector<std::uint8_t> *read) {
        if (address != Touch || g_touchFails || sent != std::vector<std::uint8_t>{0x02})
            return false;
        if (g_touchLate > 0) {
            --g_touchLate;
            return false;
        }
        std::copy_n(g_finger.begin(), std::min(read->size(), g_finger.size()), read->begin());
        return true;
    };
    lv_init();
    QVERIFY(osd::panel::begin());
    QVERIFY(osd::panel::hasTouch());
    QCOMPARE(g_touchLate, 0);
    QCOMPARE(light(), 0); // until something is drawn
    osd::panel::setBrightness(1);
    QCOMPARE(light(), 0);
    osd::panel::wake();
    QCOMPARE(light(), 26);
    osd::panel::setBrightness(5);
    QCOMPARE(light(), 256);
}

void TestDevicePort::panelDraws()
{
    lv_obj_t *screen = lv_screen_active();
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_t *box = lv_obj_create(screen);
    lv_obj_remove_style_all(box);
    lv_obj_set_pos(box, 20, 100);
    lv_obj_set_size(box, 50, 60);
    lv_obj_set_style_bg_color(box, lv_color_hex(0xFF0000), 0);
    lv_obj_set_style_bg_opa(box, LV_OPA_COVER, 0);
    lv_obj_add_event_cb(box, [](lv_event_t *) { ++g_clicks; }, LV_EVENT_CLICKED, nullptr);
    draw();
    // Every pixel, high byte first
    const auto right = [](int left, int top) {
        for (int y = 0; y < Height; ++y) {
            for (int x = 0; x < Width; ++x) {
                const bool inside = x >= left && x < left + 50 && y >= top && y < top + 60;
                if (shownAt(x, y) != (inside ? 0xF800 : 0x0000))
                    return false;
            }
        }
        return true;
    };
    QVERIFY(until([&] { return right(20, 100); }));
    lv_obj_set_pos(box, 200, 400);
    draw();
    QVERIFY(until([&] { return right(200, 400); }));
}

void TestDevicePort::panelTouch()
{
    g_clicks = 0;
    touchAt(210, 410);
    draw();
    touchAt(0, 0, 0);
    draw();
    QCOMPARE(g_clicks, 1);
    touchAt(20, 100); // beside the box
    draw();
    touchAt(0, 0, 0);
    draw();
    QCOMPARE(g_clicks, 1);
    // Not a number of fingers this chip knows
    for (const int points : {3, 15}) {
        touchAt(210, 410, points);
        draw();
        touchAt(0, 0, 0);
        draw();
    }
    QCOMPARE(g_clicks, 1);
    // A failed read keeps the finger
    touchAt(210, 410, 2);
    draw();
    g_touchFails = true;
    draw();
    QCOMPARE(g_clicks, 1);
    g_touchFails = false;
    touchAt(0, 0, 0);
    draw();
    QCOMPARE(g_clicks, 2);
}

void TestDevicePort::panelSleeps()
{
    osd::panel::turnOffAfter(0); // never
    osd::panel::wake();
    osd::panel::turnOffAfter(30000);
    QCOMPARE(light(), 256);
    esp().skippedUs += 31 * 1000000LL;
    osd::panel::turnOffAfter(0);
    QCOMPARE(light(), 256);
    QVERIFY(osd::panel::isOn());
    g_commands.clear();
    osd::panel::turnOffAfter(30000);
    QCOMPARE(light(), 0);
    QVERIFY(!osd::panel::isOn());
    QCOMPARE(g_commands, (std::vector<int>{0x28, 0x10})); // display off, sleep
    // The finger that wakes it clicks nothing
    g_clicks = 0;
    g_commands.clear();
    touchAt(210, 410);
    draw();
    QCOMPARE(light(), 256);
    QVERIFY(osd::panel::isOn());
    QCOMPARE(g_commands, (std::vector<int>{0x11, 0x29}));
    touchAt(0, 0, 0);
    draw();
    QCOMPARE(g_clicks, 0);
    touchAt(210, 410);
    draw();
    touchAt(0, 0, 0);
    draw();
    QCOMPARE(g_clicks, 1);
}

void TestDevicePort::panelBrightness()
{
    const auto sleep = [] {
        esp().skippedUs += 31 * 1000000LL;
        osd::panel::turnOffAfter(30000);
        return !osd::panel::isOn() && light() == 0;
    };
    osd::panel::wake();
    int level = 0;
    for (const int duty : {26, 55, 100, 167, 256}) {
        osd::panel::setBrightness(++level);
        QCOMPARE(light(), duty); // at once
        // Kept in the dark, for tag and finger
        QVERIFY(sleep());
        osd::panel::setBrightness(level % 5 + 1);
        QCOMPARE(light(), 0);
        osd::panel::setBrightness(level);
        QCOMPARE(light(), 0);
        osd::panel::wake();
        QCOMPARE(light(), duty);
        QVERIFY(sleep());
        touchAt(210, 410);
        draw();
        touchAt(0, 0, 0);
        draw();
        QCOMPARE(light(), duty);
    }
    // The UI task wakes it all the time
    const int writes = esp().dutyWrites;
    for (int i = 0; i < 100; ++i)
        osd::panel::wake();
    osd::panel::setBrightness(5);
    QCOMPARE(esp().dutyWrites, writes);
}

// The panel shifts rows, new ones are sent
void TestDevicePort::panelScrolls()
{
    static constexpr int Step = 48, Count = 20;
    static constexpr std::uint16_t Green = 0x07E0;
    static constexpr std::pair<std::uint32_t, std::uint16_t> Shades[] = {
        {0x0000FF, 0x001F}, {0xFF0000, 0xF800}, {0xFFFF00, 0xFFE0}, {0x00FFFF, 0x07FF}, {0xFF00FF, 0xF81F}};
    lv_obj_t *screen = lv_screen_active();
    const auto list = [screen](int top, int height) {
        lv_obj_clean(screen);
        lv_obj_t *area = lv_obj_create(screen);
        lv_obj_remove_style_all(area);
        lv_obj_set_style_width(area, 4, LV_PART_SCROLLBAR);
        lv_obj_set_pos(area, 0, top);
        lv_obj_set_size(area, Width, height);
        osd::ui::scroll::watch(area);
        for (int i = 0; i < Count; ++i) {
            lv_obj_t *row = lv_obj_create(area);
            lv_obj_remove_style_all(row);
            lv_obj_set_pos(row, 0, i * Step);
            lv_obj_set_size(row, Width, Step);
            lv_obj_set_style_bg_color(row, lv_color_hex(Shades[i % 5].first), 0);
            lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
        }
        return area;
    };
    const auto right = [](int top, int height, int scrolled) {
        for (int y = 0; y < Height; ++y) {
            const int in = y - top;
            const std::uint16_t wanted = in >= 0 && in < height ? Shades[(in + scrolled) / Step % 5].second : Green;
            for (int x = 0; x < Width; ++x) {
                if (shownAt(x, y) != wanted)
                    return false;
            }
        }
        return true;
    };
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x00FF00), 0);
    lv_obj_t *area = list(100, 240);
    draw();
    QVERIFY(until([&] { return right(100, 240, 0); }));
    for (const int to : {100, 300, 140}) {
        lv_obj_scroll_to_y(area, to, LV_ANIM_OFF);
        draw();
        QVERIFY2(until([&] { return right(100, 240, to); }), qPrintable(QString::number(to)));
        QCOMPARE(g_top, 100);
        QCOMPARE(g_height, 240);
        QCOMPARE(g_start, 100 + to % 240);
    }
    // Another list: these rows go back, blank
    list(60, 200);
    g_before.clear();
    draw();
    QVERIFY(until([&] { return right(60, 200, 0); }));
    QCOMPARE(g_height, Height);
    QCOMPARE(g_start, 0);
    QCOMPARE(g_before.size(), g_shown.size());
    QVERIFY(std::all_of(g_before.begin() + 100 * Width, g_before.begin() + 340 * Width,
                        [](std::uint16_t pixel) { return pixel == Green; }));
}

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    std::setlocale(LC_NUMERIC, "C"); // the board has no other
    if (sodium_init() < 0)
        return 1;
    TestDevicePort test;
    const int result = QTest::qExec(&test, argc, argv);
    std::fflush(nullptr);
    std::_Exit(result); // tasks of the board never end
}

#include "tst_deviceport.moc"

#include "fakecard.h"
#include "fakeesp.h"
#include "fakeoriginals.h"
#include "fakeosu.h"
#include "fakentag.h"

#include <OmniSpoolCore.h>
#include <OmniSpoolDevice.h>
#include <OsdDatabases.h>
#include <OsdFilaments.h>
#include <OsdUi.h>
#include <OscProtocol.h>

#include <sodium.h>

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QtTest>

#include <atomic>
#include <clocale>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <set>
#include <termios.h>
#include <unistd.h>

using namespace Qt::StringLiterals;

// Test build of a display board, without it
// OsdDevice.cpp and OsdScript.inc run as on it
class TestDeviceScript : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();

    void starts();
    void withoutScreens_data();
    void withoutScreens();
    void firstStart_data();
    void firstStart();
    void storedBrightness_data();
    void storedBrightness();
    void storedOrder_data();
    void storedOrder();
    void commands_data();
    void commands();
    void touch();
    void card();
    void dataFiles();
    void cardFaults();
    void readerOnPc();
    void tagAway();
    void searchSound();
    void tagInTheDark_data();
    void tagInTheDark();
    void sharesReader();
    void savesPasswords();
    void passwordsRefused();
    void savesServer();
    void serverRefused_data();
    void serverRefused();
    void serverNotSaved();
    void updateServer_data();
    void updateServer();
    void pcScript_data();
    void pcScript();
    void pcScriptReader();
    void pcScriptStopped_data();
    void pcScriptStopped();
    void stops(); // last: the screens end
};

namespace {

// USB port of the board
class Pc : public Stream
{
public:
    std::size_t write(std::uint8_t byte) override
    {
        text += char(byte);
        return 1;
    }
    using Print::write;
    int available() override { return waiting; }
    int read() override { return -1; }
    int peek() override { return -1; }

    QByteArray text;
    int waiting = 0;
};
Pc g_pc;

constexpr char Identity[] = R"({"status":"ok","cmd":"ping","id":%1,"device":"OmniSpool-ESP32S3","fw":52,"proto":19,)"
                            R"("cmds":["ping","select","ntagread","mfcread"],"readers":[{"chip":"MFRC522","ver":"92",)"
                            R"("rf":["14a"],"raw":["crc","bits","nocrc"],"bus":"spi"}],"maxline":300,"maxdata":300})";

FakeNtag *g_tag = nullptr; // on the reader

QByteArray answerTo(const QByteArray &line)
{
    const QJsonObject o = QJsonDocument::fromJson(line).object();
    const QString id = QString::number(o.value(u"id"_s).toInt());
    if (o.value(u"cmd"_s) == "ping"_L1)
        return QString::fromLatin1(Identity).arg(id).toLatin1();
    if (g_tag)
        return QJsonDocument(g_tag->handle(o)).toJson(QJsonDocument::Compact);
    return R"({"status":"error","code":"no_tag","message":"No tag","id":%1})"_L1.toString().arg(id).toLatin1();
}

// loop() of the sketch: requests of the screens
int g_requests = 0;
bool g_held = false; // only a search is answered

void loopOnce()
{
    static QByteArray line;
    Stream &link = osd::link();
    while (link.available() > 0) {
        const char c = char(link.read());
        if (c != '\n') {
            line += c;
            continue;
        }
        const QByteArray request = std::exchange(line, {});
        if (osd::script(request.constData(), &link, g_pc))
            continue;
        ++g_requests;
        if (g_held && !request.contains("select"))
            continue;
        if (!request.contains("ping") && !osd::admit(&link))
            link.print("{\"status\":\"error\",\"code\":\"busy\"}\n");
        else
            link.print(answerTo(request).append('\n').constData());
        osd::done(&link);
    }
}

bool until(const std::function<bool()> &reached, int ms = 20000)
{
    return QTest::qWaitFor([&] {
        loopOnce();
        return reached();
    }, ms);
}

QByteArray script(const QByteArray &line)
{
    g_pc.text.clear();
    if (!osd::script(line.constData(), &g_pc, g_pc))
        return "not a command";
    return g_pc.text.trimmed();
}

// Value of a key in an answer
QByteArray value(const QByteArray &answer, const char *key)
{
    for (const QByteArray &part : answer.split(' ')) {
        if (part.startsWith(QByteArray(key) + '='))
            return part.mid(qstrlen(key) + 1);
    }
    return "?";
}

bool untilState(const char *key, const QByteArray &wanted)
{
    return until([&] { return value(script("!state"), key) == wanted; });
}

// The first tap only wakes it
bool lit()
{
    return value(script("!state"), "on") != "0" || (script("!tap 160 20") == "!ok" && untilState("on", "1"));
}

// A tap is lost while drawing
bool drawn()
{
    QByteArray frames;
    QElapsedTimer still;
    const bool done = until([&] {
        const QByteArray now = value(script("!state"), "frames");
        if (!still.isValid() || now != frames)
            still.start();
        frames = now;
        return still.elapsed() > 300;
    });
    fakeEsp().skippedUs += 1000000LL; // no tap right after a new screen
    return done;
}

QTemporaryDir *g_card = nullptr;
std::set<int> g_scrollStarts; // first rows sent to the panel
std::atomic<std::size_t> g_drawnDark = 0; // bytes, backlight off

QByteArray onCard(const QString &name)
{
    QFile f(g_card->path() + u'/' + name);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

osd::SaveReply save(int index, int count, const char *name, const char *uid = "", std::uint32_t waitMs = 15000)
{
    const std::uint8_t pwd[4] = {0x11, 0x22, 0x33, 0x44}, pack[2] = {0xAA, 0xBB};
    return osd::savePassword(index, count, name, pwd, pack, uid, waitMs, g_pc);
}

osd::SaveReply saveServer(const char *address, const char *user = "", const char *password = "",
                          std::uint32_t waitMs = 15000)
{
    return osd::saveServer(address, user, password, waitMs, g_pc);
}

constexpr char Folder[] = "OmniSpool/passwords/";

} // namespace

void TestDeviceScript::initTestCase()
{
    g_card = new QTemporaryDir;
    QVERIFY(g_card->isValid());
    QVERIFY(QDir(g_card->path()).mkdir(u"OmniSpool"_s)); // as copied by the user
    fakeEsp().sdDir = g_card->path().toStdString();
    // As an earlier start stored; damaged sounds
    fakeEsp().preferences["omnispool"] = {{"lang", "de"}, {"makers", "Acme\n\nBeta\nno end"}, {"tones", "x"}};
    fakeEsp().i2c = [](int address, const std::vector<std::uint8_t> &, std::vector<std::uint8_t> *read) {
        std::fill(read->begin(), read->end(), std::uint8_t(0)); // no finger
        return address == 0x38 || address == 0x18; // touch, codec
    };
    fakeEsp().lcd = [](int command, const std::vector<std::uint8_t> &data) {
        if (command == 0x37) // ST7796S: vertical scroll start
            g_scrollStarts.insert(data.at(0) << 8 | data.at(1));
        else if (command == 0x2C && fakeEsp().pins[45] == 0) // picture
            g_drawnDark += data.size();
    };
    fakeEsp().hasCoreDump = true;
    QVERIFY(osd::begin(1041, "esp32s3_lcdwiki_es3c40p"));
    QVERIFY(!fakeEsp().hasCoreDump); // it may hold passwords
    // Computing for certificates takes 3 to 5 s
    QCOMPARE(fakeEsp().watchdog.timeout_ms, 20000U);
    QCOMPARE(fakeEsp().watchdog.idle_core_mask, 1U);
    QVERIFY(fakeEsp().watchdog.trigger_panic);
    QVERIFY(fakeEsp().tlsMalloc);
}

void TestDeviceScript::init()
{
    g_pc.waiting = 0;
    script("!sd fault none");
}

void TestDeviceScript::starts()
{
    // Asks for the reader, then for a tag
    QVERIFY(until([] { return g_requests >= 2; }));
    QVERIFY(untilState("on", "1"));
    const QByteArray state = script("!state");
    QVERIFY(state.startsWith("!state tag="));
    QCOMPARE(value(state, "page"), "0"_ba);
    QCOMPARE(value(state, "uid"), QByteArray());
    // Joined to nothing yet
    QVERIFY(!osd::isJoined());
    QVERIFY(osd::joined().address.empty());
    // Works for 10 seconds: the firmware stays
    QCOMPARE(fakeosu::confirmed.load(), 0);
    fakeEsp().skippedUs += 11 * 1000000LL;
    QVERIFY(until([] { return fakeosu::confirmed == 1; }));
}

void TestDeviceScript::withoutScreens_data()
{
    QTest::addColumn<QString>("task"); // cannot be started
    QTest::addColumn<int>("code");
    QTest::newRow("all run") << u"none"_s << 3;
    QTest::newRow("no screens") << u"ui"_s << 0;
}

// The reader part goes on, without waiting
void TestDeviceScript::withoutScreens()
{
    QFETCH(const QString, task);
    QFETCH(const int, code);
    QProcess board;
    board.start(QCoreApplication::applicationFilePath(), {u"--begin"_s, task});
    QVERIFY(board.waitForFinished(60000));
    QCOMPARE(board.exitStatus(), QProcess::NormalExit);
    QCOMPARE(board.exitCode(), code);
}

void TestDeviceScript::firstStart_data()
{
    QTest::addColumn<QString>("stored"); // settings, as key=value
    QTest::addColumn<bool>("opens");     // the setup
    QTest::addColumn<QString>("used");   // databases
    const QString all = u"openspool openprinttag tigertag bambu"_s;
    QTest::newRow("new") << QString() << true << all;
    QTest::newRow("power lost during the setup") << u"setup=1,lang=de"_s << true << all;
    QTest::newRow("done") << u"setup=0"_s << false << all;
    QTest::newRow("done, with settings") << u"setup=0,lang=de,modes_off=4"_s << false << u"openspool tigertag bambu"_s;
    QTest::newRow("only TigerTag") << u"setup=0,modes_off=37"_s << false << u"tigertag"_s;
    QTest::newRow("none") << u"setup=0,modes_off=101"_s << false << QString();
    for (const char *key : {"disp_off_s", "lang", "makers", "modes_off", "tones"}) // before there was a setup
        QTest::addRow("only %s", key) << QString::fromLatin1(key) + u"=1"_s << false
                                                     << (QLatin1StringView(key) == "modes_off"_L1 ? u"openprinttag tigertag bambu"_s : all);
}

void TestDeviceScript::firstStart()
{
    QFETCH(const QString, stored);
    QFETCH(const bool, opens);
    QFETCH(const QString, used);
    const QString expected = QString((opens ? u"opens stored; "_s : u"stays; "_s) + used).trimmed();
    QString seen;
    // Without a reader OpenPrintTag goes, sometimes first
    for (int run = 0; run < 3 && seen != expected; ++run) {
        QProcess board;
        board.start(QCoreApplication::applicationFilePath(), {u"--first"_s, stored});
        QVERIFY(board.waitForFinished(60000));
        QCOMPARE(board.exitStatus(), QProcess::NormalExit);
        seen = QString::fromLatin1(board.readAllStandardOutput()).trimmed();
    }
    QCOMPARE(seen, expected);
}

void TestDeviceScript::storedBrightness_data()
{
    QTest::addColumn<QString>("stored");
    QTest::addColumn<int>("duty"); // of 256
    QTest::newRow("none") << u"setup=0"_s << 256;
    QTest::newRow("lowest") << u"setup=0,disp_light=1"_s << 26;
    QTest::newRow("third") << u"setup=0,disp_light=3"_s << 100;
    QTest::newRow("highest") << u"setup=0,disp_light=5"_s << 256;
    for (const char *bad : {"0", "6", "4294967295"})
        QTest::newRow(bad) << u"setup=0,disp_light="_s + QString::fromLatin1(bad) << 256;
}

void TestDeviceScript::storedBrightness()
{
    QFETCH(const QString, stored);
    QFETCH(const int, duty);
    QProcess board;
    board.start(QCoreApplication::applicationFilePath(), {u"--light"_s, stored});
    QVERIFY(board.waitForFinished(60000));
    QCOMPARE(board.exitStatus(), QProcess::NormalExit);
    QCOMPARE(board.readAllStandardOutput().trimmed(), QByteArray::number(duty));
}

void TestDeviceScript::storedOrder_data()
{
    QTest::addColumn<QString>("stored");
    QTest::addColumn<QByteArray>("order"); // of the spools
    QTest::newRow("none") << u"setup=0"_s << "number"_ba;
    for (const osc::spoolman::Order order : osc::spoolman::Orders) {
        const QString id = QString::fromLatin1(osc::spoolman::orderId(order));
        QTest::addRow("%s", qPrintable(id)) << u"setup=0,spool_order="_s + id << id.toLatin1();
    }
    QTest::newRow("unknown") << u"setup=0,spool_order=weight"_s << "number"_ba;
    QTest::newRow("empty") << u"setup=0,spool_order="_s << "number"_ba;
}

void TestDeviceScript::storedOrder()
{
    QFETCH(const QString, stored);
    QFETCH(const QByteArray, order);
    QProcess board;
    board.start(QCoreApplication::applicationFilePath(), {u"--order"_s, stored});
    QVERIFY(board.waitForFinished(60000));
    QCOMPARE(board.exitStatus(), QProcess::NormalExit);
    // Before and after "fresh"
    QCOMPARE(board.readAllStandardOutput().trimmed(), order + (stored.contains(u',') ? " 2 0"_ba : " 1 0"_ba));
}

void TestDeviceScript::commands_data()
{
    QTest::addColumn<QByteArray>("line");
    QTest::addColumn<QByteArray>("answer"); // regular expression
    const auto row = [](const char *line, const char *answer) { QTest::newRow(line) << QByteArray(line) << QByteArray(answer); };
    row("{\"cmd\":\"ping\"}", "not a command");
    row("!", "!error");
    row("!tapp 1 2", "!error");
    row("!tap 1", "!error");
    row("!drag 160 400 100 0", "!error");
    row("!away 5", "!error");
    row("!answer", "!error");
    row("!reader", "!error");
    row("!answer 0", "!ok");
    row("!sd state", "!sd state=0 ms=\\d+");
    row("!sd nothing", "!sd unknown");
    row("!sd all /OmniSpool", "!sd count=\\d+ names=.*");
    row("!setup state", "!net stored=3 open=0 used=1[35]"); // 13: this reader is known
    row("!sd find 3A1C6DAE", "!sd found=\\d ms=\\d+ trailer=");
    row("!sd file 3A1C6DAE 0", "!sd ok=0 size=0 part=");
    row("!sd remove 3A1C6DAE", "!sd ok=0");
    row("!sd index", "!sd read=2 ms=\\d+ slowest=\\d+ materials=0 types=0 colors=0 uids=0 psram=\\d+");
    row("!sd scans", "!sd read=1 ms=\\d+ uids=0 first=");
    row("!sd ca none", "!sd ok=0 size=0");
    row("!sd view", "!sd state=\\d ask= open=0 text=.*");
    row("!sd names", "!sd count=0.*");
    row("!sd pw", "!sd state=0 exporting=0 .*count=0 .*");
    row("!net state", "!net state=\\d error=\\d stored=0 .*");
    row("!net drop", "!net dropped");
    row("!web state", "!net state=0 action=0 .*stored=0 .*");
    row("!web cancel", "!net state=0 .*");
    row("!data state", "!net ok=1 state=0 kind=openspool loaded=0 size=0 left=- changed=0 busy=0 ms=0/0/0/0 clearing=0 cleared=0/0 stack=.*");
    row("!data dates", "!net openspool=\\d{4}-.+\\* openprinttag= tigertag= bambu=");
    row("!data start bambu", "!net ok=1 state=4 .*text=.+"); // no network
    row("!data start nothing", "!net ok=0 .*");
    row("!data cancel", "!net ok=1 state=0 .*");
    row("!data list openspool", "!net ms=\\d+ slowest=\\d+ makers=\\d\\d+ .*builtin=1 .*");
    row("!data list openspool Acme", "!net ms=\\d+ slowest=\\d+ makers=\\d\\d+ .*builtin=1 .*");
    row("!data list", "!net ok=0 .*");
    row("!data clear old", "!net ok=0 .*"); // before firmware 1056
    row("!data nothing", "!net ok=0 .*");
    row("!tiger find 1 16", "!net found=0 ms=\\d+ name=");
    row("!tiger each 1", "!net read=0 ms=\\d+ count=0");
    row("!tone state", "!net played=0 .*");
    row("!ota state", "!net state=0 version=0 .*running=app0 .*");
    row("!ota nothing", "!net unknown");
}

void TestDeviceScript::commands()
{
    QFETCH(const QByteArray, line);
    QFETCH(const QByteArray, answer);
    const QByteArray got = script(line);
    const QRegularExpression expected(QRegularExpression::anchoredPattern(QString::fromLatin1(answer)));
    QVERIFY2(expected.match(QString::fromUtf8(got)).hasMatch(), got.constData());
    // Longer than its buffer
    if (line == "!sd state")
        QCOMPARE(script("!sd " + QByteArray(600, 'x')), "!error"_ba);
}

void TestDeviceScript::touch()
{
    QVERIFY(untilState("page", "0") && lit() && drawn());
    // The gear opens the settings
    QCOMPARE(script("!tap 292 56"), "!ok"_ba);
    QVERIFY(untilState("page", "2"));
    {
        const std::lock_guard<std::recursive_mutex> lock(fakeEsp().lock);
        g_scrollStarts.clear();
    }
    // Scrolls, no click
    QCOMPARE(script("!drag 160 400 100 10"), "!ok"_ba);
    until([] { return false; }, 3000); // a tap would only stop the scrolling
    QCOMPARE(value(script("!state"), "page"), "2"_ba);
    {
        const std::lock_guard<std::recursive_mutex> lock(fakeEsp().lock);
        QVERIFY(g_scrollStarts.size() > 1); // moved step by step
    }
    QCOMPARE(script("!tap 28 56"), "!ok"_ba); // back
    QVERIFY(untilState("page", "0"));
}

void TestDeviceScript::card()
{
    QCOMPARE(script("!sd put a.json 7B22"), "!sd ok=1"_ba);
    QCOMPARE(script("!sd put a.json 7D"), "!sd ok=1"_ba); // appends
    QCOMPARE(script("!sd put a.json 7"), "!sd ok=0"_ba);
    QCOMPARE(onCard(QLatin1StringView(Folder) + u"a.json"_s), "{\"}"_ba);
    QCOMPARE(script("!sd get a.json 0"), "!sd size=3 part={\"}"_ba);
    QCOMPARE(script("!sd get a.json 2"), "!sd size=3 part=}"_ba);
    QCOMPARE(script("!sd get b.json 0"), "!sd size=0 part="_ba);
    QCOMPARE(value(script("!sd names"), "count"), "1"_ba);
    const QByteArray path = QByteArray("/") + Folder + "a.json";
    QCOMPARE(script("!sd old " + path), "!sd ok=1"_ba);
    QCOMPARE(script("!sd cut a.json"), "!sd ok=0"_ba);
    QCOMPARE(script("!sd cut " + path + ".old"), "!sd ok=1"_ba);
    QCOMPARE(value(script("!sd names"), "count"), "0"_ba);
    // Another authority; one that is missing leaves none
    QFile own(g_card->path() + u"/OmniSpool/ca-own.pem"_s);
    QVERIFY(own.open(QIODevice::WriteOnly) && own.write("made up") == 7);
    own.close();
    QCOMPARE(script("!sd ca own"), "!sd ok=1 size=7"_ba);
    QCOMPARE(onCard(u"OmniSpool/ca.pem"_s), "made up"_ba);
    QCOMPARE(script("!sd ca none"), "!sd ok=0 size=0"_ba);
    QVERIFY(!QFile::exists(g_card->path() + u"/OmniSpool/ca.pem"_s));
}

// Empties the places of the data, nothing else
void TestDeviceScript::dataFiles()
{
    using osd::DataKind;
    FakeOriginals web;
    FakeOriginals::Files files;
    web.git[DataKind::OpenSpool].files = {
        {"filaments/a.json", R"({"manufacturer":"Acme Two","filaments":[{"name":"{color_name}","material":"PLA","density":1.24,)"
                             R"("weights":[{"weight":1000}],"diameters":[1.75],"colors":[{"name":"Red","hex":"FF0000"}]}]})"},
        {"filaments/b.json", R"({"manufacturer":"Beta","filaments":[]})"}};
    QStringList data;
    for (const DataKind kind : osc::database::Kinds) {
        web.setDate(kind, u"2099-01-02T03:04:05Z"_s);
        web.put(kind, &files, "");
        for (const std::string &name : {osc::originals::dataName(kind), osc::originals::indexName(kind)}) {
            for (const char *end : {"", ".old", ".new"}) {
                files.emplace(name + end, "x");
                data << QString::fromStdString(name + end);
            }
        }
    }
    const QStringList own = {u"bambu_scans/3A1C6DAE.json"_s, u"device-key.txt"_s, u"ca.pem"_s, u"tag-passwords.json"_s,
                             u"originals/openspool.data.mine"_s};
    const QDir dir(g_card->path() + u"/OmniSpool"_s);
    const auto write = [&](const QStringList &names) {
        for (const QString &name : names) {
            QVERIFY(QDir().mkpath(QFileInfo(dir.filePath(name)).path()));
            const auto file = files.find(name.toStdString());
            const QByteArray content = file == files.end() ? "x"_ba : QByteArray::fromStdString(file->second);
            QFile f(dir.filePath(name));
            QVERIFY(f.open(QIODevice::WriteOnly) && f.write(content) == content.size());
        }
    };
    write(own);
    QCOMPARE(script("!data dates"), QByteArray("!net openspool=") + osd::filaments::shippedDate() + "* openprinttag= tigertag= bambu=");
    write(data);
    QCOMPARE(script("!data dates"), "!net openspool=2099-01-02T03:04:05Z openprinttag=2099-01-02T03:04:05Z "
                                    "tigertag= bambu=2099-01-02T03:04:05Z"_ba); // made-up TigerTag files
    QVERIFY(script("!data list openspool").contains("makers=2 materials=0 colors=0 values=0 builtin=0"));
    QVERIFY(script("!data list openspool Acme Two").contains("makers=2 materials=1 colors=1 values=1 builtin=0"));
    QVERIFY(script("!sd index").contains("read=1 ") && script("!sd index").contains("materials=1 types=1 colors=1 uids=2"));
    // Broken off on the way
    QFile index(dir.filePath(QString::fromStdString(osc::originals::indexName(DataKind::Bambu))));
    QVERIFY(index.open(QIODevice::ReadWrite) && index.seek(64) && index.write("\0", 1) == 1); // see IndexHead
    index.close();
    QVERIFY(script("!data dates").endsWith(" bambu=2099-01-02T03:04:05Z?"));
    QCOMPARE(value(script("!data clear"), "ok"), "1"_ba);
    QVERIFY(until([] { return value(script("!data state"), "clearing") == "0"; }));
    const QByteArray cleared = script("!data state");
    QVERIFY2(value(cleared, "cleared").startsWith(QByteArray::number(data.size()) + '/'), cleared.constData());
    for (const QString &name : data)
        QVERIFY2(!QFile::exists(dir.filePath(name)), qPrintable(name));
    // The app sends nothing older than built in
    osd::DataDate dates[osd::DataKinds];
    std::string noCard;
    QVERIFY(osd::dataDates(dates, &noCard));
    QCOMPARE(dates[0].date, osd::filaments::shippedDate());
    QCOMPARE(dates[1].date, "");
    for (const QString &name : own) {
        QVERIFY2(QFile::exists(dir.filePath(name)), qPrintable(name));
        QVERIFY(QFile::remove(dir.filePath(name)));
    }
    QVERIFY(dir.rmdir(u"bambu_scans"_s) && dir.rmdir(u"originals"_s));
    QVERIFY(script("!data list openprinttag").contains("builtin=1"));
}

void TestDeviceScript::cardFaults()
{
    QCOMPARE(script("!sd fault format"), "!sd fault=format"_ba);
    // Only the screens see the fault
    QVERIFY(script("!sd state").startsWith("!sd state=0"));
    QCOMPARE(value(script("!sd scans"), "read"), "2"_ba);
    QCOMPARE(value(script("!sd find 3A1C6DAE"), "found"), QByteArray::number(int(osc::bambu::Found::Kept)));
    script("!sd fault none");
    QCOMPARE(value(script("!sd scans"), "read"), "1"_ba);
}

void TestDeviceScript::readerOnPc()
{
    QCOMPARE(script("!reader 1"), "!ok"_ba);
    g_pc.text.clear();
    const int before = g_requests;
    QVERIFY(until([] { return g_pc.text.contains("\n"); }));
    QVERIFY(g_pc.text.startsWith("!request {"));
    QCOMPARE(g_requests, before); // not for the board
    const QByteArray request = g_pc.text.left(g_pc.text.indexOf("\r")).mid(9);
    // A tag, told in two parts
    const QJsonObject o = QJsonDocument::fromJson(request).object();
    QCOMPARE(o.value(u"cmd"_s).toString(), u"select"_s);
    QCOMPARE(script("!reply+ {\"status\":\"ok\",\"cmd\":\"select\",\"uid\":\"3A1C"), "!more"_ba);
    QCOMPARE(script("!reply 6DAE\",\"sak\":\"08\",\"atqa\":\"0400\",\"type\":\"MIFARE Classic 1K\",\"id\":"
                    + QByteArray::number(o.value(u"id"_s).toInt()) + "}"), "!more"_ba);
    QVERIFY(until([] { return g_pc.text.contains("!request {"); })); // goes on with it
    // Cut short: spoils no later answer
    QCOMPARE(script("!reply+ {"), "!more"_ba);
    QCOMPARE(script("!reader 0"), "!ok"_ba);
    // The request nobody answered times out
    fakeEsp().skippedUs += 130 * 1000000LL;
    QVERIFY(until([before] { return g_requests > before + 1; }));
}

void TestDeviceScript::tagAway()
{
    QVERIFY(!osd::isTagAway());
    QCOMPARE(script("!away 5000 3000"), "!ok"_ba);
    QVERIFY(!osd::isTagAway());
    fakeEsp().skippedUs += 6 * 1000000LL;
    QVERIFY(osd::isTagAway());
    fakeEsp().skippedUs += 3 * 1000000LL;
    QVERIFY(!osd::isTagAway());
}

// Silent while the reader searches the tag
void TestDeviceScript::searchSound()
{
    const auto sounds = [](const char *number) {
        return until([number] { return value(script("!tone state"), "running") == number; });
    };
    FakeNtag tag(u"NTAG215"_s);
    const auto lift = qScopeGuard([] {
        g_tag = nullptr;
        g_held = false;
        osd::waitsForTag(false);
    });
    g_tag = &tag;
    QVERIFY(untilState("tag", "5"));
    QVERIFY(untilState("on", "1"));
    // Reset: its check does not end
    g_held = true;
    QVERIFY(drawn());
    QCOMPARE(script("!tap 237 246"), "!ok"_ba);
    QVERIFY(untilState("state", "2"));
    QVERIFY(sounds("1"));
    // Told again: the time goes on
    QVERIFY(until([] {
        osd::waitsForTag(true);
        return value(script("!tone state"), "running") == "0";
    }));
    // Away for longer: its own tone
    QVERIFY(value(script("!tone state"), "last") != "7");
    QVERIFY(until([] {
        osd::waitsForTag(true);
        return value(script("!tone state"), "last") == "7";
    }));
    const QByteArray played = value(script("!tone state"), "played");
    osd::waitsForTag(false);
    QVERIFY(sounds("1"));
    QCOMPARE(value(script("!tone state"), "played"), played);
    g_tag = nullptr;
    g_held = false;
    QVERIFY(drawn());
    QCOMPARE(script("!tap 160 440"), "!ok"_ba); // cancel
    QVERIFY(untilState("state", "0"));
    QVERIFY(sounds("0"));
    QVERIFY(untilState("tag", "3"));
}

void TestDeviceScript::tagInTheDark_data()
{
    QTest::addColumn<QByteArray>("tap"); // on the start screen
    QTest::addColumn<bool>("dark");
    QTest::addColumn<int>("before");
    QTest::addColumn<int>("after");
    using Page = osd::ui::Ui::Page;
    QTest::newRow("settings") << "!tap 292 56"_ba << true << int(Page::Settings) << int(Page::Start);
    QTest::newRow("settings, lit") << "!tap 292 56"_ba << false << int(Page::Settings) << int(Page::Settings);
    QTest::newRow("form") << "!tap 83 246"_ba << true << int(Page::Form) << int(Page::Form);
    QTest::newRow("start") << QByteArray() << true << int(Page::Start) << int(Page::Start);
}

// The start screen comes before the light
void TestDeviceScript::tagInTheDark()
{
    QFETCH(const QByteArray, tap);
    QFETCH(const bool, dark);
    QFETCH(const int, before);
    QFETCH(const int, after);
    using Page = osd::ui::Ui::Page;
    FakeNtag tag(u"NTAG215"_s);
    const auto lift = qScopeGuard([] { g_tag = nullptr; });
    QVERIFY(untilState("page", "0"));
    QVERIFY(lit() && drawn());
    QVERIFY(tap.isEmpty() || script(tap) == "!ok");
    QVERIFY(untilState("page", QByteArray::number(before)));
    if (dark) {
        fakeEsp().skippedUs += 31 * 1000000LL;
        QVERIFY(untilState("on", "0"));
        QCOMPARE(value(script("!state"), "page"), QByteArray::number(before));
    }
    g_drawnDark = 0;
    g_tag = &tag;
    QVERIFY(untilState("tag", "5"));
    QVERIFY(untilState("on", "1"));
    QCOMPARE(value(script("!state"), "page"), QByteArray::number(after));
    // At least the card, 2 bytes each
    QVERIFY2(!dark || after != int(Page::Start) || g_drawnDark > 290 * 90 * 2, QByteArray::number(qulonglong(g_drawnDark)));
    g_tag = nullptr;
    QVERIFY(untilState("tag", "3"));
    if (after != 0) {
        QVERIFY(drawn());
        QCOMPARE(script("!tap 28 56"), "!ok"_ba); // back
    }
    QVERIFY(untilState("page", "0"));
}

void TestDeviceScript::sharesReader()
{
    fakeEsp().skippedUs += 10 * 1000000LL;
    QVERIFY(osd::admit(&osd::link()));
    QVERIFY(osd::admit(&g_pc)); // no process on the screens
    QVERIFY(!osd::admit(&osd::link()));
    osd::done(&g_pc);
    QVERIFY(!osd::admit(&osd::link())); // not between two commands of the PC
    fakeEsp().skippedUs += 4 * 1000000LL;
    QVERIFY(osd::admit(&osd::link()));
    // The screens search in parts
    QCOMPARE(osd::searchMs(&osd::link(), 5000), 1000U);
    QCOMPARE(osd::searchMs(&osd::link(), 200), 200U);
    QCOMPARE(osd::searchMs(&g_pc, 5000), 5000U);
}

void TestDeviceScript::savesPasswords()
{
    constexpr int Yes = 368;
    script("!sd pw clear");
    // One line of two needs no answer yet
    osd::SaveReply reply = save(0, 2, "Shelf", "04A1B2C3D4E5F6");
    QVERIFY2(reply.code.empty(), reply.message.c_str());
    QVERIFY(!reply.saved);
    QCOMPARE(script("!answer " + QByteArray::number(Yes) + ' ' + QByteArray::number(Yes)), "!ok"_ba); // passwords, key file
    reply = save(1, 2, "Box");
    QVERIFY2(reply.code.empty(), reply.message.c_str());
    QVERIFY(reply.saved);
    QCOMPARE(reply.added, 2);
    QCOMPARE(reply.renamed, 0);
    QVERIFY(onCard(u"OmniSpool/device-key.txt"_s).startsWith("OmniSpool"));
    const QByteArray stored = script("!sd pw");
    QCOMPARE(value(stored, "count"), "2"_ba);
    QCOMPARE(value(stored, "links"), "1"_ba);
    // Encrypted in the flash memory
    QCOMPARE(fakeEsp().nvs["osd_secrets"].size(), std::size_t(1));
    for (const auto &[name, record] : fakeEsp().nvs["osd_secrets"]) {
        QVERIFY(record.find("Shelf") == std::string::npos);
        QVERIFY(record.find("\x11\x22\x33\x44") == std::string::npos);
    }
}

void TestDeviceScript::passwordsRefused()
{
    // Wrong order, wrong UID
    QCOMPARE(save(1, 2, "Late").code, std::string(SP_ERR_INVALID_ARGUMENT));
    QCOMPARE(save(0, 1, "Shelf", "xyz").code, std::string(SP_ERR_INVALID_ARGUMENT));
    // First line dropped: the second fails
    QVERIFY(save(0, 2, "First").code.empty());
    osd::dropPasswords();
    QCOMPARE(save(1, 2, "Second").code, std::string(SP_ERR_INVALID_ARGUMENT));
    // Declined
    script("!answer 440");
    osd::SaveReply reply = save(0, 1, "No");
    QCOMPARE(reply.code, std::string(SP_ERR_NOT_ACCEPTED));
    QVERIFY(!reply.saved);
    // Nobody answers
    QCOMPARE(save(0, 1, "Late", "", 200).code, std::string(SP_ERR_NOT_ACCEPTED));
    // The PC sends more bytes
    g_pc.waiting = 1;
    QCOMPARE(save(0, 1, "Away").code, std::string(SP_ERR_CANCELLED));
    g_pc.waiting = 0;
    script("!sd fault card");
    QCOMPARE(save(0, 1, "Card").code, std::string(SP_ERR_NO_STORAGE));
    script("!sd fault none");
    QCOMPARE(value(script("!sd pw"), "count"), "2"_ba);
}

void TestDeviceScript::savesServer()
{
    const auto &records = fakeEsp().nvs["osd_secrets"];
    const std::size_t before = records.size();
    script("!answer 368"); // the key is there
    const osd::SaveReply reply = saveServer("http://spoolman.test:7912", "Shelfuser", "Shelfsecret");
    QVERIFY2(reply.code.empty(), reply.message.c_str());
    QVERIFY(reply.saved);
    // Encrypted in the flash memory
    QCOMPARE(records.size(), before + 1);
    for (const auto &[name, record] : records) {
        QVERIFY(record.find("spoolman.test") == std::string::npos);
        QVERIFY(record.find("Shelf") == std::string::npos);
    }
}

void TestDeviceScript::serverRefused_data()
{
    QTest::addColumn<QByteArray>("address");
    QTest::addColumn<QByteArray>("user");
    QTest::addColumn<QByteArray>("password");
    const QByteArray good = "http://spoolman.test:7912", none;
    QTest::newRow("empty") << none << none << none;
    QTest::newRow("no scheme") << "spoolman.test:7912"_ba << none << none;
    QTest::newRow("port 0") << "http://spoolman.test:0"_ba << none << none;
    QTest::newRow("login in it") << "http://a:b@spoolman.test"_ba << none << none;
    QTest::newRow("the PC itself") << "http://localhost:7912"_ba << none << none;
    QTest::newRow("address too long") << "http://spoolman.test/" + QByteArray(200, 'x') << none << none;
    QTest::newRow("user too long") << good << QByteArray(65, 'x') << none;
    QTest::newRow("password too long") << good << "a"_ba << QByteArray(129, 'x');
}

void TestDeviceScript::serverRefused()
{
    QFETCH(QByteArray, address);
    QFETCH(QByteArray, user);
    QFETCH(QByteArray, password);
    const auto before = fakeEsp().nvs["osd_secrets"];
    const osd::SaveReply reply = saveServer(address.constData(), user.constData(), password.constData());
    QCOMPARE(reply.code, std::string(SP_ERR_INVALID_ARGUMENT));
    QVERIFY(!reply.message.empty());
    QVERIFY(!reply.saved);
    QVERIFY(fakeEsp().nvs["osd_secrets"] == before);
}

void TestDeviceScript::serverNotSaved()
{
    constexpr char Other[] = "http://other.test:7912";
    const auto before = fakeEsp().nvs["osd_secrets"];
    script("!answer 440"); // declined
    QCOMPARE(saveServer(Other).code, std::string(SP_ERR_NOT_ACCEPTED));
    // Nobody answers
    QCOMPARE(saveServer(Other, "", "", 200).code, std::string(SP_ERR_NOT_ACCEPTED));
    // The PC sends more bytes
    g_pc.waiting = 1;
    QCOMPARE(saveServer(Other).code, std::string(SP_ERR_CANCELLED));
    g_pc.waiting = 0;
    script("!sd fault card");
    QCOMPARE(saveServer(Other).code, std::string(SP_ERR_NO_STORAGE));
    script("!sd fault none");
    QVERIFY(fakeEsp().nvs["osd_secrets"] == before);
}

void TestDeviceScript::updateServer_data()
{
    QTest::addColumn<QByteArray>("fault");
    QTest::addColumn<QByteArray>("path");
    QTest::addColumn<QByteArray>("head"); // starts with, holds
    QTest::addColumn<QByteArray>("location");
    QTest::addColumn<int>("size"); // of the body
    const int image = 10000;
    QTest::newRow("image") << "none"_ba << "/fix.bin"_ba << "200 OK"_ba << QByteArray() << image;
    QTest::newRow("description") << "none"_ba << "/fix.json"_ba << "200 OK"_ba << QByteArray() << 2;
    QTest::newRow("404") << "404"_ba << "/fix.bin"_ba << "404"_ba << QByteArray() << 0;
    QTest::newRow("503") << "503"_ba << "/fix.bin"_ba << "503"_ba << QByteArray() << 0;
    QTest::newRow("hop") << "hop"_ba << "/fix.bin"_ba << "302"_ba << "http://127.0.0.1:8080/hop/fix.bin"_ba << 0;
    QTest::newRow("hop, second") << "hop"_ba << "/hop/fix.bin"_ba << "200 OK"_ba << QByteArray() << image;
    QTest::newRow("rel") << "rel"_ba << "/fix.json"_ba << "302"_ba << "/hop/fix.json"_ba << 0;
    QTest::newRow("loop") << "loop"_ba << "/hop/fix.bin"_ba << "302"_ba << "http://127.0.0.1:8080/hop/fix.bin"_ba << 0;
    QTest::newRow("away") << "away"_ba << "/fix.bin"_ba << "302"_ba << "http://127.0.0.2:8080/hop/fix.bin"_ba << 0;
    QTest::newRow("flip") << "flip"_ba << "/fix.bin"_ba << "200 OK"_ba << QByteArray() << image;
    QTest::newRow("cut") << "cut"_ba << "/fix.bin"_ba << "200 OK"_ba << QByteArray() << 8192;
    QTest::newRow("long") << "long"_ba << "/fix.bin"_ba << "200 OK"_ba << QByteArray() << image + 4096;
    QTest::newRow("slow") << "slow"_ba << "/fix.bin"_ba << "200 OK"_ba << QByteArray() << image;
    // Last: the server is busy for 20 s
    QTest::newRow("stall") << "stall"_ba << "/fix.bin"_ba << "200 OK"_ba << QByteArray() << 8192;
}

// The server that stands in for GitHub
void TestDeviceScript::updateServer()
{
    QFETCH(const QByteArray, fault);
    QFETCH(const QByteArray, path);
    QFETCH(const QByteArray, head);
    QFETCH(const QByteArray, location);
    QFETCH(const int, size);
    script("!ota clear");
    script("!ota add 7B");
    QCOMPARE(value(script("!ota add 7D"), "file"), "2"_ba);
    script("!ota size 10000");
    script("!ota fault " + fault);
    QVERIFY(until([] { return fakeEsp().serverPort != 0; }));
    QTcpSocket socket;
    socket.connectToHost(QHostAddress::LocalHost, quint16(fakeEsp().serverPort));
    QVERIFY(socket.waitForConnected());
    socket.write("GET " + path + " HTTP/1.1\r\n\r\n");
    QByteArray answer;
    const bool stalls = fault == "stall";
    const auto whole = [&] { return stalls && answer.size() - answer.indexOf("\r\n\r\n") - 4 >= size; };
    while (!whole() && socket.state() == QAbstractSocket::ConnectedState && socket.waitForReadyRead())
        answer += socket.readAll();
    answer += socket.readAll();
    // Nothing more comes, but it stays connected
    QVERIFY(!stalls || (!socket.waitForReadyRead(500) && socket.state() == QAbstractSocket::ConnectedState));
    const qsizetype end = answer.indexOf("\r\n\r\n");
    QVERIFY2(answer.startsWith("HTTP/1.1 " + head), answer.left(100).constData());
    const QByteArray body = answer.mid(end + 4);
    QCOMPARE(body.size(), size);
    QCOMPARE(answer.left(end).contains("Location: "), !location.isEmpty());
    QVERIFY(location.isEmpty() || answer.contains("Location: " + location + "\r\n"));
    // The fake partition is erased flash memory
    if (path.endsWith(".bin") && size)
        QCOMPARE(body.count('\xFF'), size - (fault == "flip" ? 1 : 0));
    script("!ota fault none");
}

// ---- device_script.py on a pseudo terminal

#ifdef PYTHON
constexpr bool HasPython = true;
#else
constexpr bool HasPython = false;
#define PYTHON ""
#endif

namespace {

// Both ends of a serial port
struct Terminal
{
    Terminal()
    {
        fd = ::posix_openpt(O_RDWR | O_NOCTTY);
        if (fd < 0 || ::grantpt(fd) != 0 || ::unlockpt(fd) != 0)
            qFatal("no terminal");
        name = QString::fromLocal8Bit(::ptsname(fd));
        keep = ::open(name.toLocal8Bit().constData(), O_RDWR | O_NOCTTY); // stays open between programs
        termios mode = {};
        ::tcgetattr(keep, &mode);
        ::cfmakeraw(&mode);
        ::tcsetattr(keep, TCSANOW, &mode);
        ::fcntl(fd, F_SETFL, O_NONBLOCK);
    }
    ~Terminal()
    {
        ::close(keep);
        ::close(fd);
    }
    QList<QByteArray> lines()
    {
        char data[512];
        for (ssize_t n = 0; (n = ::read(fd, data, sizeof data)) > 0;)
            rest.append(data, n);
        QList<QByteArray> all = rest.split('\n');
        rest = all.takeLast();
        return all;
    }
    void send(const QByteArray &text)
    {
        for (qsizetype at = 0; at < text.size();) {
            const ssize_t n = ::write(fd, text.constData() + at, size_t(text.size() - at));
            at += n > 0 ? n : 0;
        }
    }

    int fd = -1, keep = -1;
    QString name;
    QByteArray rest;
};

struct Ended
{
    int code = -1;
    QString out, error;
};

// reader: answers on a second port
// signal: sent at the first state, left unanswered
Ended runPython(const QStringList &commands, const std::function<QByteArray(const QByteArray &)> &reader = {},
                const QByteArray &input = {}, int signal = 0)
{
    Terminal board, second;
    QStringList arguments{QStringLiteral(DEVICE_SCRIPT), board.name};
    if (reader)
        arguments << u"--reader"_s << second.name;
    QProcess python;
    python.setUnixProcessParameters(QProcess::UnixProcessFlag::ResetSignalHandlers); // none ignored
    python.start(QStringLiteral(PYTHON), arguments + commands);
    python.write(input);
    python.closeWriteChannel();
    g_pc.text.clear();
    until([&] {
        for (const QByteArray &line : board.lines()) {
            if (line.size() > 300)
                qFatal("line too long for the board");
            if (signal && line.trimmed() == "!state") {
                ::kill(pid_t(python.processId()), std::exchange(signal, 0));
                continue;
            }
            osd::script(line.trimmed().constData(), &g_pc, g_pc);
        }
        board.send(std::exchange(g_pc.text, {}));
        for (const QByteArray &line : second.lines())
            second.send(reader(line) + "\r\n");
        return python.state() == QProcess::NotRunning;
    }, 60000);
    return {python.exitStatus() == QProcess::NormalExit ? python.exitCode() : -1,
            QString::fromUtf8(python.readAllStandardOutput()), QString::fromUtf8(python.readAllStandardError())};
}

// The screens ask their own reader
bool ownAnswers()
{
    const int before = g_requests;
    fakeEsp().skippedUs += 130 * 1000000LL;
    return until([before] { return g_requests > before; });
}

} // namespace

void TestDeviceScript::pcScript_data()
{
    if (!HasPython)
        QSKIP("no Python 3.12 or newer");
    QTest::addColumn<QStringList>("commands");
    QTest::addColumn<int>("code");
    QTest::addColumn<QString>("text"); // regular expression of the output or error
    QTest::newRow("state") << QStringList{u"state"_s} << 0 << u"state: tag=\\d.*page=0.*\n"_s;
    QTest::newRow("with its mark") << QStringList{u"!sd state"_s} << 0 << u"sd state: state=0 ms=\\d+\n"_s;
    QTest::newRow("tap and wait") << QStringList{u"tap 292 56"_s, u"wait 20 page=2"_s, u"pause 1"_s, u"tap 28 56"_s, u"wait 20 page=0"_s}
                                  << 0 << u"tap 292 56: !ok\nwait 20 page=2: .*page=2.*\npause 1: done\ntap 28 56: !ok\nwait 20 page=0: .*\n"_s;
    QTest::newRow("wait for another command") << QStringList{u"wait 5 state=0 data state"_s} << 0 << u".*state=0 kind.*\n"_s;
    QTest::newRow("waits in vain") << QStringList{u"wait 0.3 page=77"_s} << 1 << u"no page=77 within 0.3 s: .*\n"_s;
    QTest::newRow("pause") << QStringList{u"pause 0.1"_s} << 0 << u"pause 0.1: done\n"_s;
    QTest::newRow("unknown") << QStringList{u"nothing"_s, u"state"_s} << 1 << u"!nothing: !error\n"_s;
    QTest::newRow("unknown on the card") << QStringList{u"sd nothing"_s} << 1 << u"!sd nothing: !sd unknown\n"_s;
    QTest::newRow("no value") << QStringList{u"wait 5"_s} << 1 << u"wait 5: arguments missing or wrong\n"_s;
    QTest::newRow("no number") << QStringList{u"pause x"_s} << 1 << u"pause x: arguments missing or wrong\n"_s;
    QTest::newRow("no file") << QStringList{u"put /none/a.json"_s} << 1 << u"put /none/a.json: .+\n"_s;
    QTest::newRow("no serial port") << QStringList{u"--reader"_s, u"/dev/null"_s} << 1 << u"/dev/null: not a serial port\n"_s;
    QTest::newRow("too long") << QStringList{u"sd "_s + QString(300, u'x')} << 1 << u"command too long\n"_s;
}

void TestDeviceScript::pcScript()
{
    QFETCH(const QStringList, commands);
    QFETCH(const int, code);
    QFETCH(const QString, text);
    const Ended ended = runPython(commands);
    QVERIFY2(ended.code == code, qPrintable(ended.out + ended.error));
    const QRegularExpression expected(QRegularExpression::anchoredPattern(text));
    QVERIFY2(expected.match(code ? ended.error : ended.out).hasMatch(), qPrintable(ended.out + ended.error));
}

void TestDeviceScript::pcScriptReader()
{
    if (!HasPython)
        QSKIP("no Python 3.12 or newer");
    // File in parts, commands from standard input
    QTemporaryDir dir;
    QFile file(dir.filePath(u"a.json"_s));
    QVERIFY(file.open(QIODevice::WriteOnly));
    const QByteArray content = "{" + QByteArray(1000, 'x') + "}\r\n";
    file.write(content);
    file.close();
    const QByteArray put = "put " + file.fileName().toUtf8();
    Ended ended = runPython({}, {}, "# a comment\n\n" + put + '\n' + put + "\nsd names\n"); // replaces it
    QVERIFY2(ended.code == 0, qPrintable(ended.out + ended.error));
    QVERIFY2(ended.out.contains(u"\nsd names: count=1 a.json"_s), qPrintable(ended.out));
    QCOMPARE(onCard(QLatin1StringView(Folder) + u"a.json"_s), content);
    // Another reader answers, longer than a line
    // Before and after, the own one answers
    QList<int> own;
    ended = runPython({u"wait 20 uid=04A1B2C3D4E5F6"_s}, [&own](const QByteArray &line) {
        own << g_requests;
        const QJsonObject o = QJsonDocument::fromJson(line).object();
        const QByteArray id = QByteArray::number(o.value(u"id"_s).toInt());
        if (o.value(u"cmd"_s) != "select"_L1)
            return answerTo(line);
        return "{\"status\":\"ok\",\"id\":" + id + ",\"x\":\"" + QByteArray("a  b").repeated(200)
            + "\",\"uid\":\"04A1B2C3D4E5F6\",\"sak\":\"00\",\"atqa\":\"4400\",\"type\":\"NTAG215\"}";
    });
    QVERIFY2(ended.code == 0, qPrintable(ended.out + ended.error));
    QVERIFY(!own.isEmpty());
    QCOMPARE(own.last(), own.first());
    QVERIFY(ownAnswers());
    // Ends while the reader works
    int searches = 0;
    ended = runPython({u"wait 20 uid=04A1B2C3D4E5F7"_s, u"pause 1"_s}, [&searches](const QByteArray &line) {
        const QJsonObject o = QJsonDocument::fromJson(line).object();
        if (o.value(u"cmd"_s) != "select"_L1)
            return answerTo(line);
        if (++searches > 2)
            QThread::msleep(2000);
        return R"({"status":"ok","id":%1,"uid":"04A1B2C3D4E5F7","sak":"00","atqa":"4400","type":"NTAG215"})"_L1.toString()
            .arg(o.value(u"id"_s).toInt()).toLatin1();
    });
    QVERIFY2(ended.code == 0, qPrintable(ended.out + ended.error));
    QVERIFY(searches > 2);
    const int before = g_requests;
    QVERIFY(until([before] { return g_requests > before; }));
    // Also after a failure
    ended = runPython({u"wait 0.3 uid=X"_s}, answerTo);
    QVERIFY2(ended.code == 1, qPrintable(ended.out + ended.error));
    QVERIFY2(ended.error.startsWith(u"no uid=X within"_s), qPrintable(ended.error));
    QVERIFY(ownAnswers());
}

void TestDeviceScript::pcScriptStopped_data()
{
    if (!HasPython)
        QSKIP("no Python 3.12 or newer");
    QTest::addColumn<int>("number");
    QTest::newRow("Ctrl+C") << int(SIGINT);
    QTest::newRow("kill") << int(SIGTERM);
    QTest::newRow("terminal closed") << int(SIGHUP);
}

// While a command has no answer yet
void TestDeviceScript::pcScriptStopped()
{
    QFETCH(const int, number);
    const Ended ended = runPython({u"state"_s}, answerTo, {}, number);
    QVERIFY2(ended.code == 128 + number, qPrintable(ended.out + ended.error));
    QVERIFY(ownAnswers());
}

// ---- Before a restart

void TestDeviceScript::stops()
{
    osd::showUpdate(1000, 3000000); // from the PC
    QVERIFY(until([] { return value(script("!ota state"), "loaded") == "1000"; }));
    osd::showUpdate(0, 0);
    osd::holdRadio(true);
    QCOMPARE(fakeEsp().wifi.back(), std::string("awake"));
    osd::holdRadio(false);
    QCOMPARE(fakeEsp().wifi.back(), std::string("asleep"));
    osd::prepareRestart();
    QCOMPARE(fakeEsp().preferences["osd-update"].count("tried"), std::size_t(1));
    // The screens have ended
    const osd::SaveReply reply = save(0, 1, "Shelf", "", 0);
    QCOMPARE(reply.code, std::string(SP_ERR_INTERNAL));
}

// Own process: begin() runs once
// 1: screens run, 2: their port takes text
int beginWithout(const char *task)
{
    fakeEsp().sdGone = true;
    fakeEsp().noTask = task;
    const bool begun = osd::begin(1041, "esp32s3_lcdwiki_es3c40p");
    return (begun ? 1 : 0) + (osd::link().print("x") ? 2 : 0);
}

// Settings as key=value; true: the screens run
bool beginStored(const QString &stored)
{
    static QTemporaryDir card;
    fakeEsp().sdDir = card.path().toStdString();
    fakeEsp().i2c = [](int address, const std::vector<std::uint8_t> &, std::vector<std::uint8_t> *read) {
        std::fill(read->begin(), read->end(), std::uint8_t(0));
        return address == 0x38 || address == 0x18;
    };
    fakeEsp().lcd = [](int, const std::vector<std::uint8_t> &) {};
    for (const QString &entry : stored.split(u',', Qt::SkipEmptyParts)) {
        const QStringList parts = entry.split(u'=');
        Preferences prefs;
        prefs.begin("omnispool", false);
        parts.first() == u"lang" || parts.first() == u"makers" || parts.first() == u"spool_order"
            ? prefs.putString(parts.first().toLatin1().constData(), parts.last().toLatin1().constData())
            : prefs.putUInt(parts.first().toLatin1().constData(), parts.last().toUInt());
        prefs.end();
    }
    return osd::begin(1041, "esp32s3_lcdwiki_es3c40p") && untilState("on", "1");
}

int backlight()
{
    const std::lock_guard<std::recursive_mutex> lock(fakeEsp().lock);
    return fakeEsp().pins[45];
}

// Order, stored settings, those after "fresh"
void beginOrder(const QString &stored)
{
    if (!beginStored(stored))
        return void(std::puts("failed"));
    const QByteArray order = value(script("!web state"), "order"), before = value(script("!setup state"), "stored");
    std::puts((order + ' ' + before + ' ' + value(script("!setup fresh"), "stored")).constData());
}

// Does the setup open, and stay open?
void beginFirst(const QString &stored)
{
    if (!beginStored(stored))
        return void(std::puts("failed"));
    const bool opens = value(script("!state"), "page").toInt() == int(osd::ui::Ui::Page::SetupLanguage);
    Preferences prefs;
    const bool open = prefs.begin("omnispool", true) && prefs.getBool("setup", false);
    std::string text = std::string(opens ? "opens" : "stays") + (open ? " stored;" : ";");
    osd::DataDate dates[osd::DataKinds];
    std::string noCard;
    osd::dataDates(dates, &noCard);
    for (const osd::DataDate &date : dates)
        text += date.isUsed ? std::string(" ") + date.key : std::string();
    std::puts(text.c_str());
}

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    std::setlocale(LC_NUMERIC, "C"); // the board has no other
    if (sodium_init() < 0)
        return 1;
    if (argc == 3 && std::strcmp(argv[1], "--begin") == 0)
        std::_Exit(beginWithout(argv[2]));
    if (argc == 3 && std::strcmp(argv[1], "--light") == 0) {
        std::puts(beginStored(QString::fromLatin1(argv[2])) ? std::to_string(backlight()).c_str() : "failed");
        std::fflush(nullptr);
        std::_Exit(0);
    }
    if (argc == 3 && std::strcmp(argv[1], "--order") == 0) {
        beginOrder(QString::fromLatin1(argv[2]));
        std::fflush(nullptr);
        std::_Exit(0);
    }
    if (argc == 3 && std::strcmp(argv[1], "--first") == 0) {
        beginFirst(QString::fromLatin1(argv[2]));
        std::fflush(nullptr);
        std::_Exit(0);
    }
    TestDeviceScript test;
    const int result = QTest::qExec(&test, argc, argv);
    std::fflush(nullptr);
    delete g_card;
    std::_Exit(result); // tasks of the board never end
}

#include "tst_devicescript.moc"

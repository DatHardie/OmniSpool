// The unchanged display firmware, saving for the PC
// Behind imitated screens: the real Transfer
#include "fakecard.h"
#include "fakewifi.h"
#include "fakehttp.h"
#include "sketchesp.h"

#include <OmniSpoolDevice.h>
#include <OsdArbiter.h>
#include <OsdPasswords.h>
#include <OsdTransfer.h>

namespace {

// Who sits in front of the screen
enum class User { Away, Accepts, Declines };

struct Screens
{
    osd::Secrets secrets() { return osd::Secrets(card.storage(), vault.hooks()); }

    fakedevice::CardFiles card;
    fakewifi::FakeVault vault;
    fakehttp::FakeServer server;
    osd::Passwords passwords{secrets()};
    osd::Spoolman spoolman{server.http(), secrets(), card.storage()};
    osd::Transfer transfer{&passwords, &spoolman};
    osd::Arbiter arbiter;
    User user = User::Away;
    int asked = 0;
};
std::unique_ptr<Screens> g_screens;
bool g_joined = false;

// As port/OsdDevice.cpp, the screens in the same task
template<typename T>
osd::SaveReply await(T *what, uint32_t waitMs, Stream &port)
{
    osd::Transfer &transfer = g_screens->transfer;
    osd::Transfer::Answer answer;
    transfer.add(what, sim::ms());
    g_screens->asked += transfer.asks() != osd::Transfer::Asks::Nothing;
    for (const uint32_t start = sim::ms(); sim::ms() - start < waitMs + 10000; delay(5)) {
        transfer.tick(sim::ms());
        if (transfer.takeAnswer(&answer))
            return {answer.code, answer.message.render(), answer.saved, answer.added, answer.renamed};
        if (port.available() > 0)
            transfer.cancel();
        else if (g_screens->user != User::Away)
            transfer.answer(g_screens->user == User::Accepts);
    }
    return {SP_ERR_INTERNAL, "The screens do not answer"};
}

// Port of the screens; they ask nothing here
class Link : public Stream
{
public:
    int available() override { return 0; }
    int read() override { return -1; }
    int peek() override { return -1; }
    size_t write(uint8_t) override { return 1; }
};

} // namespace

namespace osd {
bool begin(int, const char *) { return true; }
Stream &link()
{
    static Link link;
    return link;
}
bool admit(const Stream *port)
{
    return port == &link() ? g_screens->arbiter.admitScreens(sim::ms()) : g_screens->arbiter.admitPc();
}
void done(const Stream *port)
{
    if (port != &link())
        g_screens->arbiter.pcDone(sim::ms());
}
std::uint32_t searchMs(const Stream *, std::uint32_t waitMs) { return waitMs; }
Joined joined() { return g_joined ? Joined{sim::ssid, "192.0.2.7"} : Joined(); }
bool isJoined() { return g_joined; }
void holdRadio(bool) {}
void showUpdate(std::uint32_t, std::uint32_t) {}
void prepareRestart() {}
void waitsForTag(bool) {}
SaveReply savePassword(int index, int count, const char *name, const std::uint8_t pwd[4], const std::uint8_t pack[2],
                       const char *uid, std::uint32_t waitMs, Stream &port)
{
    Transfer::Line line{index, count,
                        {name, std::string(reinterpret_cast<const char *>(pwd), 4),
                         std::string(reinterpret_cast<const char *>(pack), 2)},
                        uid, waitMs};
    return await(&line, waitMs, port);
}
void dropPasswords() { g_screens->transfer.drop(); }
SaveReply saveServer(const char *address, const char *user, const char *password, std::uint32_t waitMs, Stream &port)
{
    Transfer::Server server{address, user, password, waitMs};
    return await(&server, waitMs, port);
}
} // namespace osd

namespace {

const QString Url = u"http://spoolman.test:7912"_s, Secret = u"correct horse"_s;
const QJsonObject Password{{u"name"_s, u"Shelf"_s}, {u"pwd"_s, u"11223344"_s}, {u"pack"_s, u"AABB"_s}};
const QJsonObject Server{{u"url"_s, Url}, {u"user"_s, u"hans"_s}, {u"password"_s, Secret}};

} // namespace

// Over the USB port, as the app
class TestSketchDisplay : public QObject, private UsbApp
{
    Q_OBJECT

private:
    bool nothingSaved() const
    {
        return g_screens->vault.records.empty() && g_screens->card.files.empty() && !g_screens->spoolman.hasRecord();
    }
    void join()
    {
        g_joined = true;
        talk({});
        QVERIFY(sim::listens);
    }

    fake::Rc522Spi m_rc;

private slots:
    void init()
    {
        sim::us += 60000000;
        sim::reset();
        sim::resetNet();
        sim::usb = {};
        g_stored = {};
        g_joined = false;
        g_screens = std::make_unique<Screens>();
        m_rc = fake::Rc522Spi();
        sim::spi[21] = &m_rc; // SS_PIN
        setup();
        QCOMPARE(code(QJsonDocument::fromJson(talk({}).value(0)).object()), u"ready"_s);
    }
    void cleanup()
    {
        osu::net::end();
        QCOMPARE(sim::errors, 0);
    }

    void identity()
    {
        const QJsonObject r = request(u"ping"_s);
        QCOMPARE(r["board"_L1].toString(), u"esp32s3_lcdwiki_es3c40p"_s);
        QCOMPARE(r["readers"_L1].toArray().size(), 1);
        for (const QString &cmd : {u"pwdsave"_s, u"spoolsave"_s})
            QVERIFY(r["cmds"_L1].toArray().contains(cmd));
    }

    void savesPasswords()
    {
        g_screens->user = User::Accepts;
        QJsonObject line = merged(Password, {{u"index"_s, 0}, {u"count"_s, 2}, {u"uid"_s, u"04A1B2C3D4E5F6"_s}});
        QCOMPARE(request(u"pwdsave"_s, line), (QJsonObject{{u"status"_s, u"ok"_s}, {u"index"_s, 0}}));
        QCOMPARE(g_screens->asked, 0);
        QVERIFY(nothingSaved() && lineIsWiped());
        line = {{u"index"_s, 1}, {u"count"_s, 2}, {u"name"_s, u"Kiste Ä"_s}, {u"pwd"_s, u"aabbccdd"_s}, {u"pack"_s, u"0102"_s}};
        QCOMPARE(request(u"pwdsave"_s, line), (QJsonObject{{u"status"_s, u"ok"_s}, {u"added"_s, 2}, {u"renamed"_s, 0}}));
        QCOMPARE(g_screens->asked, 1);
        QVERIFY(lineIsWiped());
        QCOMPARE(g_screens->passwords.open(), osd::Secrets::State::Ok);
        const auto &entries = g_screens->passwords.entries();
        QCOMPARE(entries.size(), size_t(2));
        std::map<std::string, std::string> saved;
        for (const auto &entry : entries)
            saved[entry.password.name] = osc::toHex(entry.password.pwd) + osc::toHex(entry.password.pack);
        QCOMPARE(saved["Shelf"], std::string("11223344AABB"));
        QCOMPARE(saved["Kiste Ä"], std::string("AABBCCDD0102"));
        g_screens->passwords.close();
        // Alone, index and count left out
        QCOMPARE(request(u"pwdsave"_s, merged(Password, {{u"pwd"_s, u"55667788"_s}})),
                 (QJsonObject{{u"status"_s, u"ok"_s}, {u"added"_s, 1}, {u"renamed"_s, 1}}));
    }

    void passwordRefused_data()
    {
        QTest::addColumn<QString>("key");
        QTest::addColumn<QJsonValue>("value"); // undefined: left out
        QTest::addColumn<QString>("error");
        const QString invalid = u"invalid_argument"_s, missing = u"missing_argument"_s;
        const QJsonValue none(QJsonValue::Undefined), null(QJsonValue::Null);
        for (const char *key : {"name", "pwd", "pack"}) {
            const QString k = QLatin1StringView(key);
            QTest::addRow("%s missing", key) << k << none << missing;
            QTest::addRow("%s null", key) << k << null << missing;
            QTest::addRow("%s empty", key) << k << QJsonValue(QString()) << invalid;
            QTest::addRow("%s a number", key) << k << QJsonValue(11223344) << invalid;
            QTest::addRow("%s a bool", key) << k << QJsonValue(true) << invalid;
            QTest::addRow("%s a list", key) << k << QJsonValue(QJsonArray{u"11223344"_s}) << invalid;
            QTest::addRow("%s an object", key) << k << QJsonValue(QJsonObject{{u"a"_s, 1}}) << invalid;
            QTest::addRow("%s too long", key) << k << QJsonValue(QString(65, u'1')) << invalid;
        }
        QTest::newRow("pwd one byte short") << u"pwd"_s << QJsonValue(u"112233"_s) << invalid;
        QTest::newRow("pwd one byte long") << u"pwd"_s << QJsonValue(u"1122334455"_s) << invalid;
        QTest::newRow("pwd no hex") << u"pwd"_s << QJsonValue(u"1122334G"_s) << invalid;
        QTest::newRow("pack one byte long") << u"pack"_s << QJsonValue(u"AABBCC"_s) << invalid;
        QTest::newRow("name with a line break") << u"name"_s << QJsonValue(u"a\nb"_s) << invalid;
        QTest::newRow("uid empty") << u"uid"_s << QJsonValue(QString()) << invalid;
        QTest::newRow("uid a number") << u"uid"_s << QJsonValue(4) << invalid;
        QTest::newRow("uid no hex") << u"uid"_s << QJsonValue(u"04A1B2CX"_s) << invalid;
        QTest::newRow("uid too long") << u"uid"_s << QJsonValue(QString(22, u'0')) << invalid;
        QTest::newRow("index a text") << u"index"_s << QJsonValue(u"0"_s) << invalid;
        QTest::newRow("index a fraction") << u"index"_s << QJsonValue(0.5) << invalid;
        QTest::newRow("index not the first") << u"index"_s << QJsonValue(1) << invalid;
        QTest::newRow("count a text") << u"count"_s << QJsonValue(u"1"_s) << invalid;
        QTest::newRow("count 0") << u"count"_s << QJsonValue(0) << invalid;
        QTest::newRow("count too large") << u"count"_s << QJsonValue(512) << invalid;
        QTest::newRow("timeout a text") << u"timeout"_s << QJsonValue(u"1000"_s) << invalid;
        QTest::newRow("timeout too long") << u"timeout"_s << QJsonValue(60001) << invalid;
    }
    void passwordRefused()
    {
        QFETCH(QString, key);
        QFETCH(QJsonValue, value);
        QFETCH(QString, error);
        g_screens->user = User::Accepts;
        QJsonObject line = Password;
        line.insert(key, value);
        const QJsonObject r = request(u"pwdsave"_s, line);
        QCOMPARE(code(r), error);
        QVERIFY(!r["message"_L1].toString().isEmpty());
        QCOMPARE(g_screens->asked, 0);
        QVERIFY(nothingSaved());
        QVERIFY(lineIsWiped());
        QCOMPARE(code(request(u"pwdsave"_s, Password)), u"ok"_s);
    }

    // The sketch refuses these before the screens
    void invalidLineForgetsTheOnesBefore()
    {
        g_screens->user = User::Accepts;
        const QJsonObject first = merged(Password, {{u"index"_s, 0}, {u"count"_s, 2}});
        const QJsonObject second = merged(first, {{u"index"_s, 1}, {u"name"_s, u"Box"_s}});
        for (const auto &[key, value] : {std::pair{u"name"_s, QJsonValue()}, {u"name"_s, QJsonValue(1)},
                                         {u"pwd"_s, QJsonValue(u"11"_s)}, {u"uid"_s, QJsonValue(QString())}}) {
            QCOMPARE(code(request(u"pwdsave"_s, first)), u"ok"_s);
            QVERIFY(code(request(u"pwdsave"_s, merged(second, {{key, value}}))) != u"ok"_s);
            QCOMPARE(code(request(u"pwdsave"_s, second)), u"invalid_argument"_s);
        }
        QVERIFY(nothingSaved());
    }

    void savesServer()
    {
        g_screens->user = User::Accepts;
        QCOMPARE(request(u"spoolsave"_s, Server), (QJsonObject{{u"status"_s, u"ok"_s}}));
        QCOMPARE(g_screens->asked, 1);
        QVERIFY(lineIsWiped());
        const osd::SpoolmanView &view = g_screens->spoolman.view();
        QVERIFY(view.stored && view.hasPassword);
        QCOMPARE(QString::fromStdString(view.server), Url);
        QCOMPARE(view.user, std::string("hans"));
        // Without a login, left out or null
        for (const QJsonValue &none : {QJsonValue(QJsonValue::Undefined), QJsonValue(QJsonValue::Null)}) {
            QCOMPARE(code(request(u"spoolsave"_s, {{u"url"_s, Url}, {u"user"_s, none}, {u"password"_s, none}})), u"ok"_s);
            QVERIFY(view.stored && !view.hasPassword);
            QCOMPARE(view.user, std::string());
        }
    }

    void serverRefused_data()
    {
        QTest::addColumn<QString>("key");
        QTest::addColumn<QJsonValue>("value"); // undefined: left out
        QTest::addColumn<QString>("error");
        const QString invalid = u"invalid_argument"_s, missing = u"missing_argument"_s;
        QTest::newRow("url missing") << u"url"_s << QJsonValue(QJsonValue::Undefined) << missing;
        QTest::newRow("url null") << u"url"_s << QJsonValue(QJsonValue::Null) << missing;
        QTest::newRow("url empty") << u"url"_s << QJsonValue(QString()) << invalid;
        QTest::newRow("url without scheme") << u"url"_s << QJsonValue(u"spoolman.test:7912"_s) << invalid;
        QTest::newRow("url of the PC itself") << u"url"_s << QJsonValue(u"http://localhost:7912"_s) << invalid;
        QTest::newRow("url too long") << u"url"_s << QJsonValue(u"http://a.test/"_s + QString(187, u'x')) << invalid;
        QTest::newRow("user too long") << u"user"_s << QJsonValue(QString(65, u'x')) << invalid;
        QTest::newRow("password too long") << u"password"_s << QJsonValue(QString(129, u'x')) << invalid;
        for (const char *key : {"url", "user", "password"}) {
            const QString k = QLatin1StringView(key);
            QTest::addRow("%s a number", key) << k << QJsonValue(7912) << invalid;
            QTest::addRow("%s a bool", key) << k << QJsonValue(false) << invalid;
            QTest::addRow("%s a list", key) << k << QJsonValue(QJsonArray{Url}) << invalid;
            QTest::addRow("%s an object", key) << k << QJsonValue(QJsonObject{{u"a"_s, Url}}) << invalid;
        }
        QTest::newRow("timeout a text") << u"timeout"_s << QJsonValue(u"1000"_s) << invalid;
        QTest::newRow("timeout too short") << u"timeout"_s << QJsonValue(99) << invalid;
    }
    void serverRefused()
    {
        QFETCH(QString, key);
        QFETCH(QJsonValue, value);
        QFETCH(QString, error);
        g_screens->user = User::Accepts;
        QJsonObject line = Server;
        line.insert(key, value);
        const QJsonObject r = request(u"spoolsave"_s, line);
        QCOMPARE(code(r), error);
        QVERIFY(!r["message"_L1].toString().isEmpty());
        QCOMPARE(g_screens->asked, 0);
        QVERIFY(nothingSaved());
        QVERIFY(lineIsWiped());
        QCOMPARE(code(request(u"spoolsave"_s, Server)), u"ok"_s);
    }

    void notSaved_data()
    {
        QTest::addColumn<QString>("cmd");
        QTest::addColumn<QJsonObject>("args");
        QTest::newRow("pwdsave") << u"pwdsave"_s << Password;
        QTest::newRow("spoolsave") << u"spoolsave"_s << Server;
    }
    void notSaved()
    {
        QFETCH(QString, cmd);
        QFETCH(QJsonObject, args);
        g_screens->user = User::Declines;
        QCOMPARE(code(request(cmd, args)), u"not_accepted"_s);
        QVERIFY(lineIsWiped());
        // Nobody there: as long as the PC says
        g_screens->user = User::Away;
        for (const int wait : {200, 60000}) {
            const uint32_t start = sim::ms();
            QCOMPARE(code(request(cmd, merged(args, {{u"timeout"_s, wait}}))), u"not_accepted"_s);
            QVERIFY(int(sim::ms() - start) >= wait && int(sim::ms() - start) < wait + 100);
            QVERIFY(lineIsWiped());
        }
        QCOMPARE(g_screens->asked, 3);
        // Nothing asked without a card
        g_screens->user = User::Accepts;
        g_screens->card.state = osd::Storage::State::NoCard;
        const QJsonObject r = request(cmd, args);
        QCOMPARE(code(r), u"no_storage"_s);
        QVERIFY(!r["message"_L1].toString().isEmpty());
        QCOMPARE(g_screens->asked, 3);
        QVERIFY(lineIsWiped());
        QVERIFY(nothingSaved());
    }

    // Any byte from the app ends the question
    void withdrawn_data() { notSaved_data(); }
    void withdrawn()
    {
        QFETCH(QString, cmd);
        QFETCH(QJsonObject, args);
        const QByteArray line = QJsonDocument(merged(args, {{u"cmd"_s, cmd}})).toJson(QJsonDocument::Compact) + '\n';
        const uint32_t start = sim::ms();
        for (const QByteArray &next : {"\n"_ba, "{\"cmd\":\"ping\"}\n"_ba}) {
            const QList<QByteArray> lines = talk(line + next);
            QCOMPARE(lines.size(), next.size() > 1 ? 2 : 1);
            QCOMPARE(code(QJsonDocument::fromJson(lines[0]).object()), u"cancelled"_s);
            QCOMPARE(code(QJsonDocument::fromJson(lines.last()).object()), next.size() > 1 ? u"ok"_s : u"cancelled"_s);
            QVERIFY(lineIsWiped());
        }
        QVERIFY(sim::ms() - start < 1000);
        QCOMPARE(g_screens->asked, 2);
        QVERIFY(nothingSaved());
    }

    void onlyOverUsb_data() { notSaved_data(); }
    void onlyOverUsb()
    {
        QFETCH(QString, cmd);
        QFETCH(QJsonObject, args);
        g_screens->user = User::Accepts;
        join();
        NetApp app;
        const QJsonObject ready = app.firstLine();
        QCOMPARE(code(ready), u"ready"_s);
        QVERIFY(!ready["cmds"_L1].toArray().contains(cmd));
        QCOMPARE(code(app.request(cmd, args)), u"not_supported"_s);
        QVERIFY(lineIsWiped());
        QCOMPARE(g_screens->asked, 0);
        QVERIFY(nothingSaved());
        QCOMPARE(code(request(cmd, args)), u"ok"_s);
    }

    void inUse_data() { notSaved_data(); }
    void inUse()
    {
        QFETCH(QString, cmd);
        QFETCH(QJsonObject, args);
        g_screens->user = User::Accepts;
        // A process on the screens
        QVERIFY(g_screens->arbiter.claim(sim::ms()));
        QCOMPARE(code(request(cmd, args)), u"busy"_s);
        QVERIFY(lineIsWiped());
        g_screens->arbiter.release();
        // An app in the network
        join();
        NetApp app;
        QCOMPARE(code(app.firstLine()), u"ready"_s);
        sim::us += 5000000;
        QCOMPARE(code(app.request(u"select"_s, {{u"timeout"_s, 100}})), u"no_tag"_s);
        QCOMPARE(code(request(cmd, args)), u"busy"_s);
        QVERIFY(lineIsWiped());
        sim::us += 5000000;
        // Its update
        const std::string firmware(3000, 'x');
        QCOMPARE(code(app.request(u"fwupdate"_s, {{u"size"_s, 3000}, {u"md5"_s, QString::fromStdString(sim::md5(firmware))}})), u"ok"_s);
        sim::us += 5000000;
        QCOMPARE(code(request(cmd, args)), u"busy"_s);
        QCOMPARE(code(app.request(u"fwupdate"_s, {{u"size"_s, 0}})), u"ok"_s);
        QCOMPARE(g_screens->asked, 0);
        QVERIFY(nothingSaved());
        sim::us += 5000000;
        QCOMPARE(code(request(cmd, args)), u"ok"_s);
    }

    void lineIsWipedAfterwards_data()
    {
        QTest::addColumn<QByteArray>("line");
        QTest::addColumn<QString>("result");
        const QByteArray start = "{\"cmd\":\"spoolsave\",\"url\":\"" + Url.toLatin1() + "\",\"user\":\"hans\",\"password\":";
        const QByteArray secret = '"' + Secret.toLatin1() + '"';
        QTest::newRow("saved") << start + secret + "}" << u"ok"_s;
        // Shorter in place than as sent
        QTest::newRow("escapes") << start + "\"\\u0063\\u006f\\u0072\\u0072\\u0065\\u0063\\u0074 horse\"}" << u"ok"_s;
        QTest::newRow("password twice") << start + secret + ",\"password\":\"x\"}" << u"ok"_s;
        QTest::newRow("cut") << start + secret << u"invalid_json"_s;
        QTest::newRow("bad id") << start + secret + ",\"id\":-1}" << u"invalid_argument"_s;
        QTest::newRow("too long") << start + secret + ",\"x\":\"" + QByteArray(MaxLine, 'x') + "\"}" << u"line_too_long"_s;
    }
    void lineIsWipedAfterwards()
    {
        QFETCH(QByteArray, line);
        QFETCH(QString, result);
        g_screens->user = User::Accepts;
        // The core drops a long line's end
        const auto answered = [&] {
            if (line.size() <= MaxLine)
                return code(reply(line));
            const bool early = !talk(line + '\n').isEmpty();
            sim::us += 600000;
            const QList<QByteArray> lines = talk({});
            return early || lines.size() != 1 ? QString() : code(QJsonDocument::fromJson(lines[0]).object());
        };
        QCOMPARE(answered(), result);
        QVERIFY(lineIsWiped());
        // Another port keeps its unfinished line
        const QByteArray ping = "{\"cmd\":\"ping\"}\n";
        sim::serial.toBoard.insert(sim::serial.toBoard.end(), ping.begin(), ping.begin() + 5);
        QCOMPARE(answered(), result);
        sim::serial.toBoard.insert(sim::serial.toBoard.end(), ping.begin() + 5, ping.end());
        takeLines();
        talk({});
        QCOMPARE(code(QJsonDocument::fromJson(takeLines().value(0)).object()), u"ok"_s);
    }
};

QTEST_GUILESS_MAIN(TestSketchDisplay)
#include "tst_sketchdisplay.moc"

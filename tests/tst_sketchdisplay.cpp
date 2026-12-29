// The unchanged display firmware, saving for the PC
// Behind imitated screens: the real Transfer
#include "fakecard.h"
#include "fakewifi.h"
#include "fakedata.h"
#include "fakehttp.h"
#include "fakeoriginals.h"
#include "sketchesp.h"

#include <OmniSpoolDevice.h>
#include <OsdArbiter.h>
#include <OsdDataInbox.h>
#include <OsdDumps.h>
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
    osd::DataClaim claim;
    QList<osc::database::Kind> unused; // off the start screen
    osd::DataInbox inbox{card.storage(), fakedevice::newUnpacker, &claim};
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
bool dataDates(DataDate dates[DataKinds], std::string *noCard)
{
    const Storage card = g_screens->card.storage();
    *noCard = cardError(card.state()).render();
    for (const osc::database::Kind kind : osc::database::Kinds)
        *dates++ = {osc::database::name(kind), dataState(card, kind).date, !g_screens->unused.contains(kind)};
    return noCard->empty();
}
DataAnswer beginData(const char *name, std::uint32_t size, std::uint32_t packed, const char *sha256)
{
    const DataInbox::Answer answer = g_screens->inbox.begin(name, size, packed, sha256);
    return {answer.code ? answer.code : "", answer.message};
}
DataAnswer addData(std::uint32_t offset, const std::uint8_t *data, std::size_t size)
{
    const DataInbox::Answer answer = g_screens->inbox.add(offset, reinterpret_cast<const char *>(data), size);
    return {answer.code ? answer.code : "", answer.message};
}
std::uint32_t dataOffset() { return g_screens->inbox.offset(); }
bool isTakingData() { return g_screens->inbox.runs(); }
void dropData() { g_screens->inbox.drop(); }
} // namespace osd

namespace {

const QString Url = u"http://spoolman.test:7912"_s, Secret = u"correct horse"_s;
const QJsonObject Password{{u"name"_s, u"Shelf"_s}, {u"pwd"_s, u"11223344"_s}, {u"pack"_s, u"AABB"_s}};
const QJsonObject Server{{u"url"_s, Url}, {u"user"_s, u"hans"_s}, {u"password"_s, Secret}};

constexpr int BlockBytes = 2048, UsualRoom = MaxLine + 2;
const std::string ListPath = "/OmniSpool/originals/openspool.data";

// Not compressible: longer than one block
std::string noise(int size)
{
    std::string out;
    while (int(out.size()) < size)
        out += osc::sha256(std::to_string(out.size()));
    return out.substr(0, size_t(size));
}

// "datasave" without data
QJsonObject startOf(const std::string &content, const QString &name = u"originals/openspool.data"_s)
{
    return {{u"name"_s, name}, {u"size"_s, int(content.size())}, {u"packed"_s, int(fakedata::pack(content).size())},
            {u"sha256"_s, QString::fromStdString(osc::toHex(osc::sha256(content)))}};
}

QJsonObject block(const std::string &content, int offset, int size = BlockBytes)
{
    const std::string packed = fakedata::pack(content);
    return {{u"offset"_s, offset}, {u"data"_s, QString::fromStdString(osc::toHex(packed.substr(size_t(offset), size_t(size))))}};
}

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

    // Nothing left of a transfer, short lines again
    bool isOver()
    {
        return !g_screens->inbox.runs() && !g_screens->claim.isTaken() && sim::usb.room == UsualRoom
            && g_screens->arbiter.admitScreens(sim::ms() + osd::Arbiter::HoldMs) && code(request(u"ping"_s)) == "ok"_L1;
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
        for (const QString &cmd : {u"pwdsave"_s, u"spoolsave"_s, u"dataget"_s, u"datasave"_s})
            QVERIFY(r["cmds"_L1].toArray().contains(cmd));
    }

    // First: the long buffer is kept
    void dataWithoutMemory()
    {
        sim::psram = false;
        QCOMPARE(code(request(u"datasave"_s, startOf("new"))), u"internal"_s);
        QVERIFY(isOver());
        QVERIFY(g_screens->card.files.empty());
    }

    void dataGet()
    {
        const QJsonObject none{{u"status"_s, u"ok"_s}, {u"openspool"_s, QString()}, {u"openprinttag"_s, QString()},
                               {u"tigertag"_s, QString()}, {u"bambu"_s, QString()}};
        QCOMPARE(request(u"dataget"_s), none);
        FakeOriginals web;
        web.setDate(osc::database::Kind::OpenSpool, u"2099-01-02T03:04:05Z"_s);
        web.setDate(osc::database::Kind::Bambu, u"2026-01-02T03:04:05Z"_s);
        for (const auto kind : {osc::database::Kind::OpenSpool, osc::database::Kind::Bambu})
            web.put(kind, &g_screens->card.files);
        QCOMPARE(request(u"dataget"_s), merged(none, {{u"openspool"_s, u"2099-01-02T03:04:05Z"_s}, {u"bambu"_s, u"2026-01-02T03:04:05Z"_s}}));
        // Only named if there are some
        g_screens->unused = {osc::database::Kind::OpenPrintTag, osc::database::Kind::Bambu};
        QCOMPARE(request(u"dataget"_s)["unused"_L1].toArray(), (QJsonArray{u"openprinttag"_s, u"bambu"_s}));
        g_screens->unused.clear();
        QVERIFY(!request(u"dataget"_s).contains("unused"_L1));
        g_screens->card.files.erase(ListPath); // only half of it
        QCOMPARE(request(u"dataget"_s), merged(none, {{u"bambu"_s, u"2026-01-02T03:04:05Z"_s}}));
        g_screens->card.state = osd::Storage::State::NoCard;
        const QJsonObject r = request(u"dataget"_s);
        QCOMPARE(code(r), u"no_storage"_s);
        QVERIFY(!r["message"_L1].toString().isEmpty());
    }

    void dataSave_data()
    {
        QTest::addColumn<bool>("net");
        QTest::newRow("USB") << false;
        QTest::newRow("Wi-Fi") << true;
    }
    void dataSave()
    {
        QFETCH(bool, net);
        std::unique_ptr<NetApp> app;
        SketchLine *line = this;
        if (net) {
            join();
            app = std::make_unique<NetApp>();
            QVERIFY(app->firstLine()["cmds"_L1].toArray().contains(u"datasave"_s));
            line = app.get();
        }
        g_screens->card.files[ListPath] = "old";
        const std::string content = noise(10000);
        const int packed = int(fakedata::pack(content).size());
        QCOMPARE(line->request(u"datasave"_s, startOf(content)),
                 (QJsonObject{{u"status"_s, u"ok"_s}, {u"offset"_s, 0}, {u"maxline"_s, 4236}}));
        QVERIFY(!g_screens->arbiter.admitScreens(sim::ms() + osd::Arbiter::HoldMs));
        for (int at = 0; at < packed; at += BlockBytes) {
            const int next = std::min(at + BlockBytes, packed);
            QCOMPARE(line->request(u"datasave"_s, block(content, at)), (QJsonObject{{u"status"_s, u"ok"_s}, {u"offset"_s, next}}));
            // Sent again: nothing twice
            if (next < packed) {
                QCOMPARE(line->request(u"datasave"_s, block(content, at)), (QJsonObject{{u"status"_s, u"ok"_s}, {u"offset"_s, next}}));
                QCOMPARE(g_screens->card.files[ListPath], "old");
            }
        }
        QVERIFY(g_screens->card.files[ListPath] == content);
        QVERIFY(isOver());
        QCOMPARE(code(line->request(u"datasave"_s, block(content, 0, 100))), u"invalid_argument"_s);
        // The next file at once
        QCOMPARE(code(line->request(u"datasave"_s, startOf("new", u"originals/tigertag.index"_s))), u"ok"_s);
        QCOMPARE(line->request(u"datasave"_s, block("new", 0))["offset"_L1].toInt(), int(fakedata::pack("new").size()));
        QCOMPARE(g_screens->card.files["/OmniSpool/originals/tigertag.index"], "new");
        QVERIFY(isOver());
    }

    void dataRefused_data()
    {
        QTest::addColumn<QString>("key");
        QTest::addColumn<QJsonValue>("value"); // undefined: left out
        QTest::addColumn<QString>("error");
        const QString invalid = u"invalid_argument"_s, missing = u"missing_argument"_s;
        for (const char *key : {"name", "size", "packed", "sha256"}) {
            const QString k = QLatin1StringView(key);
            QTest::addRow("%s missing", key) << k << QJsonValue(QJsonValue::Undefined) << missing;
            QTest::addRow("%s null", key) << k << QJsonValue(QJsonValue::Null) << missing;
            QTest::addRow("%s empty", key) << k << QJsonValue(QString()) << invalid;
            QTest::addRow("%s a bool", key) << k << QJsonValue(true) << invalid;
            QTest::addRow("%s a list", key) << k << QJsonValue(QJsonArray{1}) << invalid;
        }
        for (const char *key : {"size", "packed"}) {
            const QString k = QLatin1StringView(key);
            QTest::addRow("%s negative", key) << k << QJsonValue(-1) << invalid;
            QTest::addRow("%s a fraction", key) << k << QJsonValue(1.5) << invalid;
            QTest::addRow("%s too large", key) << k << QJsonValue(64 * 1024 * 1024 + 1) << invalid;
            QTest::addRow("%s beyond 32 bits", key) << k << QJsonValue(4294967299.0) << invalid;
        }
        QTest::newRow("size 0") << u"size"_s << QJsonValue(0) << invalid;
        for (const char *name : {"device-key.txt", "originals/../device-key.txt", "originals/openspool.old", "originals/other.data",
                                 "openspool.data", "bambu_scans/3A1C6DAE.json"})
            QTest::newRow(name) << u"name"_s << QJsonValue(QString::fromLatin1(name)) << invalid;
        QTest::newRow("name a number") << u"name"_s << QJsonValue(7) << invalid;
        QTest::newRow("short hash") << u"sha256"_s << QJsonValue(u"aabb"_s) << invalid;
        QTest::newRow("no hash") << u"sha256"_s << QJsonValue(QString(64, u'x')) << invalid;
    }
    void dataRefused()
    {
        QFETCH(QString, key);
        QFETCH(QJsonValue, value);
        QFETCH(QString, error);
        QJsonObject line = startOf("new");
        line.insert(key, value);
        const QJsonObject r = request(u"datasave"_s, line);
        QCOMPARE(code(r), error);
        QVERIFY(!r["message"_L1].toString().isEmpty());
        QVERIFY(isOver());
        QVERIFY(g_screens->card.files.empty());
    }

    void dataBlockRefused_data()
    {
        QTest::addColumn<QJsonObject>("line");
        QTest::addColumn<QString>("error");
        const QJsonObject good = block("new", 0);
        const QString invalid = u"invalid_argument"_s;
        QTest::newRow("no offset") << QJsonObject{{u"data"_s, good["data"_L1]}} << u"missing_argument"_s;
        for (const QJsonValue &offset : {QJsonValue(u"0"_s), QJsonValue(-1), QJsonValue(0.5), QJsonValue(4294967296.0)})
            QTest::newRow(("offset " + offset.toVariant().toByteArray()).constData()) << merged(good, {{u"offset"_s, offset}}) << invalid;
        for (const QJsonValue &data : {QJsonValue(QString()), QJsonValue(u"5"_s), QJsonValue(u"5A6"_s), QJsonValue(u"5AXX"_s),
                                       QJsonValue(7), QJsonValue(true), QJsonValue(QString(2 * 12, u'5'))})
            QTest::newRow(("data " + data.toVariant().toByteArray()).constData()) << merged(good, {{u"data"_s, data}}) << invalid;
        QTest::newRow("too long") << merged(good, {{u"data"_s, QString(2 * BlockBytes + 2, u'5')}}) << invalid;
    }
    // Refused, but the file goes on
    void dataBlockRefused()
    {
        QFETCH(QJsonObject, line);
        QFETCH(QString, error);
        QCOMPARE(code(request(u"datasave"_s, startOf("new"))), u"ok"_s);
        QCOMPARE(code(request(u"datasave"_s, line)), error);
        QCOMPARE(request(u"datasave"_s, block("new", 0))["offset"_L1].toInt(), int(fakedata::pack("new").size()));
        QCOMPARE(g_screens->card.files[ListPath], "new");
        QVERIFY(isOver());
    }

    void dataFails_data()
    {
        QTest::addColumn<QString>("fault");
        QTest::addColumn<QString>("error");
        QTest::newRow("other content") << u"content"_s << u"verify_failed"_s;
        QTest::newRow("no zlib stream") << u"zlib"_s << u"verify_failed"_s;
        QTest::newRow("card full") << u"full"_s << u"write_failed"_s;
        QTest::newRow("card pulled out") << u"pulled"_s << u"write_failed"_s;
        QTest::newRow("no card") << u"none"_s << u"no_storage"_s;
        QTest::newRow("download from the internet") << u"claim"_s << u"busy"_s;
    }
    void dataFails()
    {
        QFETCH(QString, fault);
        QFETCH(QString, error);
        Screens &s = *g_screens;
        s.card.files[ListPath] = "old";
        const std::string content = noise(3000);
        const std::string other = "x" + content.substr(1); // as long
        QCOMPARE(fakedata::pack(other).size(), fakedata::pack(content).size());
        if (fault == "none"_L1)
            s.card.state = osd::Storage::State::NoCard;
        if (fault == "claim"_L1)
            QVERIFY(s.claim.take());
        QJsonObject r = request(u"datasave"_s, startOf(content));
        if (code(r) == "ok"_L1) {
            QJsonObject first = block(content, 0);
            if (fault == "zlib"_L1)
                first = merged(first, {{u"data"_s, u"00"_s + first["data"_L1].toString().mid(2)}});
            if (fault == "content"_L1)
                first = block(other, 0);
            if (fault == "full"_L1)
                s.card.room = 1000;
            r = request(u"datasave"_s, first);
        }
        if (code(r) == "ok"_L1) {
            if (fault == "pulled"_L1)
                s.card.state = osd::Storage::State::NoCard;
            r = request(u"datasave"_s, block(fault == "content"_L1 ? other : content, BlockBytes));
        }
        QCOMPARE(code(r), error);
        QVERIFY(!r["message"_L1].toString().isEmpty());
        if (fault == "claim"_L1) {
            QVERIFY(s.claim.isTaken()); // still the other's
            s.claim.free();
        }
        QVERIFY(isOver());
        QCOMPARE(s.card.files.size(), size_t(1));
        QCOMPARE(s.card.files[ListPath], "old");
    }

    void dataGivenUp_data()
    {
        QTest::addColumn<QString>("how");
        for (const char *how : {"by the app", "silence", "connection", "update"})
            QTest::newRow(how) << QString::fromLatin1(how);
    }
    void dataGivenUp()
    {
        QFETCH(QString, how);
        g_screens->card.files[ListPath] = "old";
        const std::string content = noise(3000), firmware(3000, 'x');
        join();
        NetApp app;
        QCOMPARE(code(app.firstLine()), u"ready"_s);
        SketchLine &line = how == "connection"_L1 || how == "update"_L1 ? static_cast<SketchLine &>(app) : *this;
        QCOMPARE(code(line.request(u"datasave"_s, startOf(content))), u"ok"_s);
        QCOMPARE(code(line.request(u"datasave"_s, block(content, 0))), u"ok"_s);
        if (how == "by the app"_L1) {
            QCOMPARE(request(u"datasave"_s, {{u"packed"_s, 0}}), (QJsonObject{{u"status"_s, u"ok"_s}}));
        } else if (how == "silence"_L1) {
            sim::us += 9000000;
            talk({});
            QVERIFY(g_screens->inbox.runs());
            talk(QByteArray(2500, '{')); // breaks off within a line
            sim::us += 10100000;
            talk({});
            QVERIFY(talk("\n").isEmpty());
        } else if (how == "connection"_L1) {
            app.socket->open = false;
            talk({});
        } else {
            QCOMPARE(code(app.request(u"fwupdate"_s, {{u"size"_s, 3000}, {u"md5"_s, QString::fromStdString(sim::md5(firmware))}})), u"ok"_s);
            QVERIFY(!g_screens->inbox.runs() && !g_screens->claim.isTaken());
            QCOMPARE(code(app.request(u"datasave"_s, startOf(content))), u"busy"_s);
            QCOMPARE(code(app.request(u"fwupdate"_s, {{u"size"_s, 0}})), u"ok"_s);
        }
        QVERIFY(isOver());
        QCOMPARE(g_screens->card.files.size(), size_t(1));
        QCOMPARE(g_screens->card.files[ListPath], "old");
        sim::us += 5000000; // the reader is free again
        QCOMPARE(code(request(u"datasave"_s, block(content, BlockBytes, 100))), u"invalid_argument"_s);
        QCOMPARE(code(request(u"datasave"_s, startOf("new"))), u"ok"_s);
        QCOMPARE(code(request(u"datasave"_s, block("new", 0))), u"ok"_s);
        QCOMPARE(g_screens->card.files[ListPath], "new");
    }

    // One app sends, another only looks
    void dataFromTwoApps()
    {
        join();
        NetApp app;
        QCOMPARE(code(app.firstLine()), u"ready"_s);
        const std::string content = noise(3000);
        QCOMPARE(code(app.request(u"datasave"_s, startOf(content))), u"ok"_s);
        sim::us += 5000000; // longer than a reader is kept
        for (const QJsonObject &line : {startOf("new"), block(content, 0, 100), QJsonObject{{u"packed"_s, 0}}})
            QCOMPARE(code(request(u"datasave"_s, line)), u"busy"_s);
        QCOMPARE(code(request(u"select"_s, {{u"timeout"_s, 100}})), u"busy"_s);
        QCOMPARE(code(request(u"dataget"_s)), u"ok"_s);
        QCOMPARE(sim::usb.room, size_t(UsualRoom));
        QCOMPARE(app.request(u"datasave"_s, block(content, 0))["offset"_L1].toInt(), BlockBytes);
        QCOMPARE(app.request(u"datasave"_s, block(content, BlockBytes))["offset"_L1].toInt(), int(fakedata::pack(content).size()));
        QVERIFY(g_screens->card.files[ListPath] == content);
        QVERIFY(isOver());
        // A process on the screens comes first
        sim::us += 5000000;
        QVERIFY(g_screens->arbiter.claim(sim::ms()));
        QCOMPARE(code(request(u"datasave"_s, startOf("new"))), u"busy"_s);
        g_screens->arbiter.release();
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

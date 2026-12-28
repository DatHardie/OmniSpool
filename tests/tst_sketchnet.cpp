// The unchanged ESP32 firmware: updates and network
// Router, web server, flash and apps are simulated
#include "sketchesp.h"

#include <QProcess>
#include <SPI.h>

#include <cstdlib>
#include <new>

#include <OscOnline.h>
#include <OsuRelease.h>
#undef F

using osc::Online;

namespace {
const char *g_watched = nullptr; // the next one to be freed
std::string g_freed;             // what was still in it
} // namespace

// Looks into the memory given back
void *operator new[](std::size_t size)
{
    if (void *data = std::malloc(size ? size : 1))
        return data;
    throw std::bad_alloc();
}
void operator delete[](void *data) noexcept
{
    if (data && data == g_watched) {
        g_watched = nullptr;
        g_freed.assign(static_cast<const char *>(data), MaxLine);
    }
    std::free(data);
}
void operator delete[](void *data, std::size_t) noexcept
{
    operator delete[](data);
}

namespace {

const std::string File = "https://example.org/fw/my.bin", Description = "https://example.org/fw/my.json";
const QString Url = u"https://example.org/fw/my.bin"_s;
const QString Name = u"omnispool-1a2b3c"_s;
constexpr const char *NoApp = "OMNISPOOL_TEST_NO_APP"; // for a second process

// Start of an app image, then a pattern
std::string app(size_t size, uint16_t chip = CONFIG_IDF_FIRMWARE_CHIP_ID, uint8_t magic = ESP_IMAGE_HEADER_MAGIC)
{
    std::string data(size, '\0');
    for (size_t i = 0; i < size; i++)
        data[i] = char(i * 31 + i / 251);
    data[0] = char(magic);
    data[12] = char(chip);
    data[13] = char(chip >> 8);
    const uint32_t word = ESP_APP_DESC_MAGIC_WORD;
    memcpy(&data[32], &word, 4);
    return data;
}
// As in firmware/images: boot loader and tables first
std::string cable(const std::string &firmware)
{
    return std::string(0x10000, '\xFF') + firmware;
}
sim::WebAnswer answer(const std::string &body, int status = 200)
{
    sim::WebAnswer a;
    a.status = status;
    a.body = body;
    return a;
}
sim::WebAnswer sentOn(const std::string &location)
{
    sim::WebAnswer a = answer("", 302);
    a.location = location;
    return a;
}
QString text(const osc::Text &t) { return QString::fromStdString(t.render()); }
QString text(Online what) { return text(osc::onlineText(what)); }
QByteArray hexOf(const std::string &data) { return QByteArray::fromStdString(data).toHex(); }

} // namespace

Q_DECLARE_METATYPE(sim::WebAnswer)
Q_DECLARE_METATYPE(osc::release::Offer)

class TestSketchNet : public QObject, private SketchLine
{
    Q_OBJECT

private:
    fake::Rc522Spi m_rc;

    void join()
    {
        g_stored.ssid = sim::ssid;
        g_stored.password = sim::wifiPassword;
        boot();
        talk({});
        QVERIFY(sim::listens);
        sim::us += 5000000; // the cable no longer has the reader
    }
    QJsonObject boot()
    {
        sim::usb.begun = false;
        setup();
        const QList<QByteArray> lines = takeLines();
        // A restart ends updates and connections
        request(u"fwupdate"_s, {{u"size"_s, 0}});
        osu::net::end();
        return QJsonDocument::fromJson(lines.value(0)).object();
    }
    static void run(int ms)
    {
        for (const uint32_t start = sim::ms(); sim::ms() - start < uint32_t(ms);)
            loop();
    }
    // millis() starts over so much later
    static void beforeOverflow(int ms)
    {
        sim::us = ((((sim::us / 1000) >> 32) + 1) << 32) * 1000 - uint64_t(ms) * 1000;
    }
    // Between the tries to join
    static void checkPauses(uint32_t before, const QList<int> &pauses, const std::vector<uint32_t> &tries = sim::tries)
    {
        QCOMPARE(qsizetype(tries.size()), pauses.size());
        for (qsizetype i = 0; i < pauses.size(); i++) {
            const uint32_t at = tries[size_t(i)];
            QVERIFY2(qAbs(int(at - before) - pauses[i]) <= 50, qPrintable(u"pause %1: %2 ms"_s.arg(i).arg(at - before)));
            before = at;
        }
    }
    static QJsonObject workshop()
    {
        return {{u"ssid"_s, QString::fromStdString(sim::ssid)}, {u"password"_s, QString::fromStdString(sim::wifiPassword)}};
    }
    bool hasAddress() { return request(u"wifiget"_s).contains("address"_L1); }
    // VersionReg of the MFRC522, 0xFF: silent
    static int chipVersion(uint32_t hz)
    {
        SPI.beginTransaction(SPISettings(hz, MSBFIRST, SPI_MODE0));
        digitalWrite(SS, LOW);
        SPI.transfer(0xEE);
        const int version = SPI.transfer(0);
        digitalWrite(SS, HIGH);
        SPI.endTransaction();
        return version;
    }
    // Password key of an app
    static std::string key() { return sim::sha256("key"); }
    static std::string salt() { return key().substr(0, 16); }
    QJsonObject protect(int rounds = 600000)
    {
        return request(u"wifipwd"_s, {{u"key"_s, QString::fromLatin1(hexOf(key()))}, {u"salt"_s, QString::fromLatin1(hexOf(salt()))},
                                      {u"rounds"_s, rounds}});
    }
    static QString proof(const QJsonObject &challenge, const std::string &with = key())
    {
        const QByteArray nonce = QByteArray::fromHex(challenge["nonce"_L1].toString().toLatin1());
        return QString::fromLatin1(hexOf(sim::hmacSha256(with, "OmniSpool login" + nonce.toStdString())));
    }

    QJsonObject startUpdate(const std::string &firmware, int baud = 115200)
    {
        return request(u"fwupdate"_s, {{u"size"_s, int(firmware.size())}, {u"md5"_s, QString::fromStdString(sim::md5(firmware))}, {u"baud"_s, baud}});
    }
    QJsonObject block(const std::string &data, size_t offset)
    {
        return request(u"fwupdate"_s, {{u"offset"_s, int(offset)}, {u"data"_s, QString::fromLatin1(hexOf(data).toUpper())},
                                       {u"md5"_s, QString::fromStdString(sim::md5(data))}});
    }

private slots:
    // The firmware confirms itself once per process
    void initTestCase()
    {
        sim::spi[SS] = &m_rc;
        setup();
        takeLines();
        loop();
        QVERIFY(sim::ms() < 9000);
        QCOMPARE(sim::confirmed, 0);
        if (qEnvironmentVariableIsSet(NoApp)) {
            sim::us = 9900000;
            loop();
            QCOMPARE(sim::confirmed, 0);
            sim::us = 10100000;
            loop();
        } else {
            QCOMPARE(code(request(u"ping"_s)), u"ok"_s);
        }
        QCOMPARE(sim::confirmed, 1);
    }
    void init()
    {
        sim::us += 60000000;
        sim::reset();
        sim::resetNet();
        sim::usb = {};
        g_stored = {};
        g_saves = true;
        m_rc = fake::Rc522Spi();
        sim::spi[SS] = &m_rc;
        boot();
        sim::usb.fromBoard.clear();
    }
    void cleanup() { QCOMPARE(sim::errors, 0); }

    void confirmsWithoutAnApp()
    {
        if (qEnvironmentVariableIsSet(NoApp))
            return; // initTestCase() has checked it
        QProcess test;
        QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
        environment.insert(QString::fromLatin1(NoApp), u"1"_s);
        test.setProcessEnvironment(environment);
        test.start(QCoreApplication::applicationFilePath(), {u"confirmsWithoutAnApp"_s});
        QVERIFY(test.waitForFinished());
        QVERIFY2(test.exitStatus() == QProcess::NormalExit && test.exitCode() == 0, test.readAllStandardOutput().constData());
    }

    // --- Wires of the reader chip --------------------------------------

    void spiClock()
    {
        QCOMPARE(chipVersion(4000000), 0x92);
        QCOMPARE(chipVersion(10000000), 0x92);
        QCOMPARE(chipVersion(10000001), 0xFF);
    }

    void resetLine_data()
    {
        QTest::addColumn<bool>("pullUp");
        QTest::newRow("the board switches the chip on") << false;
        QTest::newRow("the module keeps it on") << true;
    }
    void resetLine()
    {
        QFETCH(bool, pullUp);
        constexpr int Rst = 4;
        sim::reset();
        sim::spi[SS] = &m_rc;
        m_rc.connect(Rst, pullUp);
        boot();
        QCOMPARE(request(u"cfgget"_s, {{u"name"_s, u"reader"_s}})["value"_L1].toString(), u"mfrc522,spi,ss=5,rst=4"_s);
        QCOMPARE(sim::pins[Rst].output, !pullUp); // never against the module
        QCOMPARE(sim::pins[Rst].pullUp, pullUp);
        QCOMPARE(sim::level(Rst), 1);
        QCOMPARE(code(request(u"select"_s, {{u"timeout"_s, 100}})), u"no_tag"_s);
        // Held low, the chip is off
        pinMode(Rst, OUTPUT);
        digitalWrite(Rst, LOW);
        QCOMPARE(chipVersion(4000000), 0xFF);
    }

    // --- Release from the web (OsuRelease.cpp) -------------------------

    void install_data()
    {
        QTest::addColumn<sim::WebAnswer>("file");
        QTest::addColumn<osc::release::Offer>("offer");
        QTest::addColumn<QString>("error");   // empty: none
        QTest::addColumn<QString>("network"); // the same
        QTest::addColumn<std::string>("written");
        const std::string firmware = app(300000), large = app(sim::SlotSize), tooLarge = app(sim::SlotSize + 1);
        const auto told = [](size_t size, const std::string &sha = {}) { return osc::release::Offer{53, uint32_t(size), sha}; };
        const auto hash = [](const std::string &file) { return sim::sha256(file); };
        sim::WebAnswer file = answer(firmware), noSize = file;
        noSize.tellsSize = false;
        const QString none;

        QTest::newRow("app") << file << told(0) << none << none << firmware;
        QTest::newRow("app, size and hash fit") << file << told(300000, hash(firmware)) << none << none << firmware;
        QTest::newRow("cable file") << answer(cable(firmware)) << told(0) << none << none << firmware;
        QTest::newRow("cable file, hash of all of it") << answer(cable(firmware)) << told(365536, hash(cable(firmware))) << none << none << firmware;
        QTest::newRow("cable file, hash of the app") << answer(cable(firmware)) << told(0, hash(firmware)) << text(Online::Damaged) << none << std::string();
        QTest::newRow("only the description tells the size") << noSize << told(300000) << none << none << firmware;
        QTest::newRow("nobody tells the size") << noSize << told(0) << text(Online::Damaged) << none << std::string();
        QTest::newRow("another size than described") << file << told(300001) << text(Online::Damaged) << none << std::string();
        QTest::newRow("longer than described") << noSize << told(299999) << text(Online::Damaged) << none << std::string();
        QTest::newRow("shorter than described") << noSize << told(300001) << text(Online::Damaged) << none << std::string();
        QTest::newRow("wrong hash") << file << told(300000, hash("x")) << text(Online::Damaged) << none << std::string();
        QTest::newRow("another chip") << answer(app(300000, 9)) << told(0) << text(Online::NotUsable) << none << std::string();
        QTest::newRow("another chip, cable file") << answer(cable(app(300000, 9))) << told(0) << text(Online::NotUsable) << none << std::string();
        QTest::newRow("no firmware") << answer(app(300000, 0, 0x00)) << told(0) << text(Online::NotUsable) << none << std::string();
        QTest::newRow("only what comes before the app") << answer(std::string(0x10000, '\xFF')) << told(0) << text(Online::Damaged) << none << std::string();
        QTest::newRow("a short text") << answer("hello") << told(0) << text(Online::Damaged) << none << std::string();
        QTest::newRow("fills the slot") << answer(large) << told(0) << none << none << large;
        QTest::newRow("fills the slot, cable file") << answer(cable(large)) << told(0) << none << none << large;
        QTest::newRow("one byte too large") << answer(tooLarge) << told(0) << text(Online::NoRoom) << none << std::string();
        QTest::newRow("not there") << answer("<html>", 404) << told(0) << none << none << std::string();
        sim::WebAnswer broken = file;
        broken.sends = 200000;
        QTest::newRow("connection breaks") << broken << told(0) << none << text(Online::Lost) << std::string();
        broken.stalls = true;
        QTest::newRow("server falls silent") << broken << told(0) << none << text(osc::onlineText(Online::TimedOut).arg(10)) << std::string();
        sim::WebAnswer slow = file;
        slow.msPerPiece = 9000;
        QTest::newRow("too slow") << slow << told(0) << none << text(osc::onlineText(Online::TimedOut).arg(900)) << std::string();
    }
    void install()
    {
        QFETCH(sim::WebAnswer, file);
        QFETCH(osc::release::Offer, offer);
        QFETCH(QString, error);
        QFETCH(QString, network);
        QFETCH(std::string, written);
        sim::web[File] = file;
        osu::Firmware firmware;
        firmware.address = File;
        firmware.offer = offer;
        uint32_t last = 0, all = 0;
        firmware.loaded = [&](uint32_t bytes, uint32_t of) {
            QVERIFY(bytes > last && bytes <= of);
            last = bytes;
            all = of;
        };
        int kept = 0;
        firmware.keep = [&] { return ++kept > 0; };
        const osu::Answer a = osu::install(firmware);
        QCOMPARE(a.status, file.status);
        QCOMPARE(text(a.error), error);
        QCOMPARE(text(a.network), network);
        QVERIFY(sim::next == written);
        QCOMPARE(sim::slotSize, 0u); // nothing left running
        QCOMPARE(kept, written.empty() ? 0 : 1);
        if (!written.empty()) {
            QCOMPARE(last, all);
            QCOMPARE(all, uint32_t(file.body.size()));
        }
    }

    void installGivenUp_data()
    {
        QTest::addColumn<uint32_t>("stopAt"); // bytes loaded
        QTest::addColumn<bool>("keeps");
        QTest::addColumn<bool>("done");
        QTest::newRow("at the start") << 0u << true << false;
        QTest::newRow("half way") << 150000u << true << false;
        QTest::newRow("with the last byte") << 300000u << true << false;
        QTest::newRow("at the last question") << 300001u << false << false;
        QTest::newRow("not at all") << 300001u << true << true;
    }
    void installGivenUp()
    {
        QFETCH(uint32_t, stopAt);
        QFETCH(bool, keeps);
        QFETCH(bool, done);
        sim::web[File] = answer(app(300000));
        uint32_t loaded = 0;
        osu::Firmware firmware;
        firmware.address = File;
        firmware.stop = [&] { return loaded >= stopAt; };
        firmware.loaded = [&](uint32_t bytes, uint32_t) { loaded = bytes; };
        firmware.keep = [&] { return keeps; };
        const osu::Answer a = osu::install(firmware);
        QCOMPARE(text(a.error), QString()); // the user knows why
        QCOMPARE(!sim::next.empty(), done);
        QCOMPARE(sim::slotSize, 0u);
    }

    void installOnBadFlash()
    {
        sim::web[File] = answer(app(300000));
        sim::flashFails = true;
        osu::Firmware firmware;
        firmware.address = File;
        firmware.loaded = [](uint32_t, uint32_t) {};
        firmware.keep = [] { return true; };
        QCOMPARE(text(osu::install(firmware).error), text(Online::WriteFailed));
        QCOMPARE(sim::slotSize, 0u);
    }

    void look_data()
    {
        QTest::addColumn<std::string>("description"); // empty: 404
        QTest::addColumn<sim::WebAnswer>("file");     // status 0: not reachable
        QTest::addColumn<QString>("error");
        QTest::addColumn<int>("status");
        QTest::addColumn<int>("version");
        QTest::addColumn<int>("size");
        QTest::addColumn<int>("asks"); // the server
        const sim::WebAnswer file = answer(app(5000));
        sim::WebAnswer noSize = file;
        noSize.tellsSize = false;
        const QString none;
        const std::string both = R"({"mcu":"esp32","fw":54,"size":5000})";
        QTest::newRow("all described") << both << answer("", 0) << none << 200 << 54 << 5000 << 1;
        QTest::newRow("no description") << std::string() << file << none << 200 << 0 << 5000 << 2;
        QTest::newRow("description without size") << std::string(R"({"fw":54})") << file << none << 200 << 54 << 5000 << 2;
        QTest::newRow("description without version") << std::string(R"({"size":4000})") << file << none << 200 << 0 << 4000 << 2;
        QTest::newRow("a page instead") << std::string("<html>") << file << none << 200 << 0 << 5000 << 2;
        QTest::newRow("another board") << std::string(R"({"mcu":"esp32s3","fw":54,"size":5000})") << file << text(Online::OtherBoard) << 200 << 54 << 5000 << 1;
        QTest::newRow("described too large") << std::string(R"({"fw":54,"size":2031617})") << file << text(Online::TooLarge) << 200 << 54 << 2031617 << 1;
        QTest::newRow("described as large as the room") << std::string(R"({"fw":54,"size":2031616})") << file << none << 200 << 54 << 2031616 << 1;
        QTest::newRow("too large") << std::string() << answer(std::string(sim::SlotSize + 0x10001, 'x')) << text(Online::TooLarge) << 200 << 0 << 2031617 << 2;
        QTest::newRow("size unknown") << std::string() << noSize << text(Online::NoSize) << 200 << 0 << 0 << 2;
        QTest::newRow("no file") << std::string() << answer("", 404) << none << 404 << 0 << 0 << 2;
        QTest::newRow("server fails") << std::string() << answer("", 500) << none << 500 << 0 << 0 << 2;
    }
    void look()
    {
        QFETCH(std::string, description);
        QFETCH(sim::WebAnswer, file);
        QFETCH(QString, error);
        QFETCH(int, status);
        sim::web[Description] = description.empty() ? answer("Not found", 404) : answer(description);
        if (file.status)
            sim::web[File] = file;
        osc::release::Offer offer;
        const osu::Answer a = osu::look(File, "esp32", {}, &offer);
        QCOMPARE(text(a.error), error);
        QCOMPARE(text(a.network), QString());
        QCOMPARE(a.status, status);
        QTEST(offer.version, "version");
        QTEST(int(offer.size), "size");
        QTEST(int(sim::asked.size()), "asks");
    }

    void lookFails()
    {
        osc::release::Offer offer;
        QCOMPARE(text(osu::look("ftp://example.org/my.bin", "esp32", {}, &offer).error), text(Online::BadAddress));
        QVERIFY(sim::asked.empty());
        QCOMPARE(text(osu::look(File, "esp32", {}, &offer).network), text(Online::NotReachable));
        QCOMPARE(int(sim::asked.size()), 1);
        sim::dns = false;
        QCOMPARE(text(osu::look(File, "esp32", {}, &offer).network), text(Online::HostNotFound));
        sim::dns = true;
        // Given up before the file is asked for
        sim::web[Description] = answer("Not found", 404);
        sim::web[File] = answer(app(5000));
        sim::asked.clear();
        osu::look(File, "esp32", [] { return true; }, &offer);
        QCOMPARE(int(sim::asked.size()), 1);
    }

    void lookErrors_data()
    {
        QTest::addColumn<QString>("url");
        QTest::addColumn<int>("error");
        QTest::addColumn<int>("tls");
        QTest::addColumn<QString>("network");
        QTest::addColumn<int>("ms");
        const int refused = HTTPC_ERROR_CONNECTION_REFUSED;
        QTest::newRow("encryption fails") << Url << refused << -9984 << text(osc::onlineText(Online::NotEncrypted).arg(-9984)) << 0;
        QTest::newRow("fails before the encryption") << Url << refused << -1 << text(Online::NotReachable) << 0;
        QTest::newRow("http") << u"http://example.org/fw/my.bin"_s << refused << 0 << text(Online::NotReachable) << 0;
        QTest::newRow("no memory") << Url << HTTPC_ERROR_TOO_LESS_RAM << 0 << text(Online::NoMemory) << 0;
        QTest::newRow("no answer in time") << Url << HTTPC_ERROR_READ_TIMEOUT << 0 << text(osc::onlineText(Online::TimedOut).arg(10)) << 10000;
        QTest::newRow("connection lost") << Url << HTTPC_ERROR_CONNECTION_LOST << 0 << text(Online::NoAnswer) << 0;
        QTest::newRow("no web server") << Url << HTTPC_ERROR_NO_HTTP_SERVER << 0 << text(Online::NoAnswer) << 0;
    }
    void lookErrors()
    {
        QFETCH(QString, url);
        QFETCH(int, error);
        QFETCH(int, tls);
        QFETCH(QString, network);
        QFETCH(int, ms);
        sim::WebAnswer a;
        a.error = error;
        a.tls = tls;
        sim::web[QString(url).replace(u".bin"_s, u".json"_s).toStdString()] = a;
        osc::release::Offer offer;
        const uint32_t start = sim::ms();
        const osu::Answer got = osu::look(url.toStdString(), "esp32", {}, &offer);
        QCOMPARE(text(got.network), network);
        QCOMPARE(text(got.error), QString());
        QCOMPARE(got.status, 0);
        QCOMPARE(int(sim::asked.size()), 1);
        QVERIFY(int(sim::ms() - start) >= ms && int(sim::ms() - start) < ms + 100);
    }

    void redirects_data()
    {
        QTest::addColumn<QStringList>("way");
        QTest::addColumn<bool>("arrives");
        const auto hops = [](int n) {
            QStringList way{Url};
            for (int i = 1; i <= n; i++)
                way << u"https://cdn.example.org/%1"_s.arg(i);
            return way;
        };
        QTest::newRow("none") << hops(0) << true;
        QTest::newRow("five") << hops(5) << true;
        QTest::newRow("six") << hops(6) << false;
        QTest::newRow("to a path") << QStringList{Url, u"/other/x"_s} << true;
        QTest::newRow("to http") << QStringList{Url, u"http://example.org/x"_s} << false;
        QTest::newRow("to another host without scheme") << QStringList{Url, u"//example.org/x"_s} << false;
        QTest::newRow("nowhere") << QStringList{Url, QString()} << false;
    }
    void redirects()
    {
        QFETCH(QStringList, way);
        QFETCH(bool, arrives);
        const std::string firmware = app(5000);
        for (int i = 0; i < way.size(); i++) {
            const std::string at = (way[i].startsWith("/other"_L1) ? u"https://example.org"_s + way[i] : way[i]).toStdString();
            sim::web[at] = i + 1 < way.size() ? sentOn(way[i + 1].toStdString()) : answer(firmware);
        }
        std::string got;
        osu::Download d;
        d.url = File;
        d.take = [&](uint8_t *data, size_t size) {
            got.append(reinterpret_cast<char *>(data), size);
            return true;
        };
        int status = 0;
        const osc::Text error = osu::download(&d, &status);
        QCOMPARE(text(error), arrives ? QString() : text(Online::SentOn));
        QVERIFY(got == (arrives ? firmware : std::string()));
    }

    // --- fwcheck, fwload, wifiset over the cable -----------------------

    void loadsFromTheWeb()
    {
        join();
        const std::string firmware = app(300000);
        sim::web[File] = answer(cable(firmware));
        sim::web[Description] = answer("{\"mcu\":\"esp32\",\"fw\":54,\"size\":365536,\"sha256\":\""
                                       + hexOf(sim::sha256(cable(firmware))).toStdString() + "\"}");
        QJsonObject r = request(u"fwcheck"_s, {{u"url"_s, Url}});
        QCOMPARE(r, (QJsonObject{{u"status"_s, u"ok"_s}, {u"fw"_s, 54}, {u"size"_s, 365536}}));
        QCOMPARE(sim::restarts, 0);
        r = request(u"fwload"_s, {{u"url"_s, Url}, {u"fw"_s, 55}});
        QCOMPARE(code(r), u"update_refused"_s);
        QCOMPARE(r["message"_L1].toString(), text(Online::OtherVersion));
        QVERIFY(sim::next.empty());
        QCOMPARE(code(request(u"subscribe"_s, {{u"events"_s, QJsonArray{u"progress"_s}}})), u"ok"_s);
        r = request(u"fwload"_s, {{u"url"_s, Url}, {u"fw"_s, 54}});
        QCOMPARE(r, (QJsonObject{{u"status"_s, u"ok"_s}, {u"fw"_s, 54}, {u"size"_s, 365536}}));
        QVERIFY(m_events.size() >= 100 && m_events.size() <= 101); // one per percent
        QCOMPARE(m_events.last()["done"_L1].toInt(), 365536);
        QCOMPARE(m_events.last()["total"_L1].toInt(), 365536);
        QVERIFY(sim::next == firmware);
        QCOMPARE(sim::restarts, 1);
        request(u"subscribe"_s, {{u"events"_s, QJsonArray{}}});
        // Without an address: the newest release
        sim::asked.clear();
        QCOMPARE(code(request(u"fwcheck"_s)), u"download_failed"_s);
        QCOMPARE(QString::fromStdString(sim::asked.at(0)),
                 u"https://github.com/DatHardie/OmniSpool/releases/latest/download/OmniSpool-esp32.json"_s);
    }

    void webErrors()
    {
        QCOMPARE(code(request(u"fwcheck"_s, {{u"url"_s, Url}})), u"wifi_failed"_s); // no network stored
        join();
        QCOMPARE(code(request(u"fwcheck"_s, {{u"url"_s, Url}})), u"download_failed"_s);
        sim::web[Description] = sim::web[File] = answer("", 404);
        QCOMPARE(code(request(u"fwcheck"_s, {{u"url"_s, Url}})), u"update_refused"_s);
        sim::web[File] = answer(app(5000, 9));
        QCOMPARE(code(request(u"fwload"_s, {{u"url"_s, Url}})), u"update_refused"_s);
        QCOMPARE(sim::restarts, 0);
        QCOMPARE(sim::slotSize, 0u);
        // An empty line withdraws it
        sim::web[File] = answer(app(5000));
        const QList<QByteArray> lines = talk("{\"cmd\":\"fwload\",\"id\":5,\"url\":\"" + QByteArray::fromStdString(File) + "\"}\n\n");
        QCOMPARE(lines.size(), 1);
        QCOMPARE(code(QJsonDocument::fromJson(lines[0]).object()), u"cancelled"_s);
        QVERIFY(sim::next.empty());
    }

    void joinsANetwork()
    {
        QCOMPARE(request(u"wifiget"_s), (QJsonObject{{u"status"_s, u"ok"_s}, {u"ssid"_s, QString()}, {u"name"_s, Name}, {u"protected"_s, false}}));
        const QJsonObject good{{u"ssid"_s, u"Workshop"_s}, {u"password"_s, u"12345678"_s}};
        const QJsonObject joined{{u"status"_s, u"ok"_s}, {u"ssid"_s, u"Workshop"_s}, {u"name"_s, Name}, {u"address"_s, u"192.0.2.7"_s},
                                 {u"protected"_s, false}};
        QCOMPARE(request(u"wifiset"_s, good), joined);
        QCOMPARE(g_stored.password, std::string("12345678"));
        // A failed try keeps the network before
        for (const QJsonObject &bad : {merged(good, {{u"password"_s, u"87654321"_s}}), merged(good, {{u"ssid"_s, u"Elsewhere"_s}})}) {
            const QJsonObject r = request(u"wifiset"_s, bad);
            QCOMPARE(code(r), u"wifi_failed"_s);
            QCOMPARE(r["message"_L1].toString(), text(bad["ssid"_L1] == "Elsewhere"_L1 ? Online::NoSuchNetwork : Online::WrongPassword));
            QCOMPARE(request(u"wifiget"_s), joined);
        }
        g_saves = false;
        QCOMPARE(code(request(u"wifiset"_s, good)), u"wifi_failed"_s);
        g_saves = true;
        sim::radio = false;
        QCOMPARE(request(u"wifiset"_s, good)["message"_L1].toString(), text(Online::NotStarted));
        sim::radio = true;
        QCOMPARE(request(u"wifiset"_s, {{u"ssid"_s, QString()}})["ssid"_L1].toString(), QString());
        QVERIFY(g_stored.ssid.empty() && g_stored.password.empty());
        QVERIFY(!request(u"wifiget"_s).contains("address"_L1));
    }

    // No password stays in the buffer
    void passwordsLeaveTheBuffer_data()
    {
        QTest::addColumn<QByteArray>("line");
        QTest::addColumn<QString>("expected");
        const QString invalid = u"invalid_argument"_s, missing = u"missing_argument"_s, json = u"invalid_json"_s;
        const auto text = [](const char *k, const QByteArray &value) { return QByteArray("\"") + k + "\":\"" + value + "\","; };
        const QByteArray wifi = "{\"cmd\":\"wifiset\"," + text("password", "12345678"), good = "\"ssid\":\"Workshop\"}";
        const QByteArray wifiKey = "{\"cmd\":\"wifipwd\",", rounds = "\"rounds\":600000}", tooLong = text("x", QByteArray(MaxLine, 'x')) + rounds;
        const QByteArray key64 = text("key", hexOf(key())), salt32 = text("salt", hexOf(salt()));
        QTest::newRow("saved") << wifi + good << u"ok"_s;
        // Shorter once decoded
        QTest::newRow("wrong password") << "{\"cmd\":\"wifiset\"," + text("password", "\\u0061\\u0062\\u0063\\u0064secret") + good << u"wifi_failed"_s;
        QTest::newRow("no network name") << wifi + "\"x\":1}" << missing;
        QTest::newRow("name of another type") << wifi + "\"ssid\":5}" << invalid;
        QTest::newRow("name too long") << wifi + text("ssid", QByteArray(33, 'x')) + "\"x\":1}" << invalid;
        QTest::newRow("password of another type") << QByteArray("{\"cmd\":\"wifiset\",\"password\":[\"12345678\"],") + good << invalid;
        QTest::newRow("wrong option") << wifi + "\"reader\":1," + good << invalid;
        QTest::newRow("no JSON") << wifi + "x}" << json;
        QTest::newRow("too long") << wifi + tooLong << u"line_too_long"_s;
        QTest::newRow("key saved") << wifiKey + key64 + salt32 + rounds << u"ok"_s;
        QTest::newRow("key without rounds") << wifiKey + key64 + salt32 + "\"x\":1}" << invalid;
        QTest::newRow("key of another type") << wifiKey + "\"key\":[\"" + hexOf(key()) + "\"]," + salt32 + rounds << invalid;
        QTest::newRow("key without salt") << wifiKey + key64 + rounds << invalid;
        QTest::newRow("key, no JSON") << wifiKey + key64 + salt32 + "x}" << json;
        QTest::newRow("key, too long") << wifiKey + key64 + salt32 + tooLong << u"line_too_long"_s;
        QTest::newRow("unknown command") << "{\"cmd\":\"wifikey\"," + key64 + rounds << u"unknown_command"_s;
    }
    void passwordsLeaveTheBuffer()
    {
        QFETCH(QByteArray, line);
        QFETCH(QString, expected);
        QCOMPARE(code(reply(line)), expected);
        QVERIFY(lineIsWiped());
        sim::us += 5000000; // now the reader is free
        UsbApp usb;
        QCOMPARE(code(usb.reply(line)), expected);
        QVERIFY(lineIsWiped());
    }

    void passwordsLeaveTheNetworkBuffer()
    {
        join();
        NetApp app;
        QCOMPARE(code(app.firstLine()), u"ready"_s);
        // Refused while the app has the reader
        QCOMPARE(code(app.request(u"select"_s, {{u"timeout"_s, 100}})), u"no_tag"_s);
        QVERIFY(lineIsWiped());
        QCOMPARE(code(request(u"wifiset"_s, workshop())), u"busy"_s);
        QVERIFY(lineIsWiped());
        // Not allowed there, or not readable
        QCOMPARE(code(app.request(u"wifiset"_s, workshop())), u"not_supported"_s);
        QVERIFY(lineIsWiped());
        QCOMPARE(code(app.reply(R"({"cmd":"wifiset","password":"12345678",x})")), u"invalid_json"_s);
        QVERIFY(lineIsWiped());
        QCOMPARE(code(app.reply("{\"cmd\":\"wifiset\",\"password\":\"12345678\",\"x\":\"" + QByteArray(MaxLine, 'x') + "\"}")),
                 u"line_too_long"_s);
        QVERIFY(lineIsWiped());
        // The connection ends before the line
        QCOMPARE(app.talk("{\"cmd\":\"wifiset\",\"password\":\"12345678\"").size(), 0);
        QVERIFY(!lineIsWiped());
        g_watched = osu::net::lineBuffer();
        app.socket->open = false;
        loop();
        QVERIFY(!osu::net::lineBuffer() && !g_watched);
        QCOMPARE(g_freed, std::string(MaxLine, '\0'));
        QVERIFY(lineIsWiped());
    }

    // After a wrong proof the rest waits
    void unreadPasswordsAreWiped()
    {
        join();
        QCOMPARE(protect()["protected"_L1], QJsonValue(true));
        NetApp app;
        QCOMPARE(code(app.firstLine()), u"login_needed"_s);
        QCOMPARE(code(app.request(u"ping"_s)), u"login_needed"_s);
        QVERIFY(lineIsWiped());
        QCOMPARE(app.talk("{\"cmd\":\"login\",\"proof\":\"\"}\n{\"cmd\":\"ntagprotect\",\"newpwd\":\"11223344\"}\n").size(), 1);
        QVERIFY(!lineIsWiped());
        app.socket->open = false;
        loop();
        QVERIFY(!osu::net::lineBuffer());
        QVERIFY(lineIsWiped());
    }

    // --- Native USB port -------------------------------------------------

    void bothPortsAnswer()
    {
        sim::usb = {};
        const QJsonObject ready = boot();
        QCOMPARE(ready["status"_L1].toString(), u"ready"_s);
        const QList<QByteArray> lines = linesOf(&sim::usb.fromBoard);
        QCOMPARE(lines.size(), 1);
        QCOMPARE(QJsonDocument::fromJson(lines[0]).object(), ready);
        // Half a line there leaves this one alone
        UsbApp usb;
        QCOMPARE(usb.talk("{\"cmd\":\"pi").size(), 0);
        QCOMPARE(code(request(u"ping"_s)), u"ok"_s);
        QVERIFY(sim::usb.fromBoard.empty());
        QCOMPARE(code(usb.reply("ng\"}")), u"ok"_s);
        QVERIFY(sim::serial.fromBoard.empty());
    }

    // An early packet would block the port
    void usbPacketBeforeTheStart()
    {
        sim::usb = {};
        sim::usb.early = "{\"cmd\":\"ping\"}\n";
        boot();
        sim::usb.fromBoard.clear();
        UsbApp usb;
        QCOMPARE(code(usb.request(u"ping"_s)), u"ok"_s);
    }

    // The core drops the line's end
    void longUsbLineWithoutEnd()
    {
        UsbApp usb;
        QCOMPARE(usb.talk(QByteArray(9000, 'x') + '\n').size(), 0);
        sim::us += 400000;
        QCOMPARE(usb.talk({}).size(), 0);
        QVERIFY(!lineIsWiped());
        sim::us += 200000;
        const QList<QByteArray> lines = usb.talk({});
        QCOMPARE(lines.size(), 1);
        QCOMPARE(code(QJsonDocument::fromJson(lines[0]).object()), u"line_too_long"_s);
        QVERIFY(lineIsWiped());
        QCOMPARE(code(usb.request(u"ping"_s)), u"ok"_s);
        // UART0 loses nothing: it waits for the end
        QCOMPARE(talk(QByteArray(9000, 'x')).size(), 0);
        sim::us += 600000;
        QCOMPARE(talk({}).size(), 0);
        QCOMPARE(code(reply({})), u"line_too_long"_s);
    }

    // --- Reader setting --------------------------------------------------

    void settings_data()
    {
        QTest::addColumn<QString>("value");
        QTest::addColumn<QString>("applied"); // empty: refused
        const QString none;
        const auto add = [](const char *value, const QString &applied) { QTest::newRow(value) << QString::fromLatin1(value) << applied; };
        add("mfrc522,spi", u"mfrc522,spi,ss=5,rst=4"_s);
        add("mfrc522,spi,ss=5,rst=-1", u"mfrc522,spi,ss=5,rst=-1"_s);
        add("mfrc522,i2c,sda=32,scl=33", u"mfrc522,i2c,sda=32,scl=33,addr=40,rst=-1"_s);
        // Pins of the SPI bus: free with I2C
        add("mfrc522,i2c,sda=18,scl=19", u"mfrc522,i2c,sda=18,scl=19,addr=40,rst=-1"_s);
        for (const char *flash : {"mfrc522,spi,ss=6", "mfrc522,spi,rst=11", "mfrc522,i2c,sda=6,scl=7"})
            add(flash, none);
        for (const char *psram : {"mfrc522,spi,ss=16", "mfrc522,spi,rst=17"})
            add(psram, none);
        for (const char *uart0 : {"mfrc522,spi,ss=1", "mfrc522,spi,rst=3", "mfrc522,i2c,sda=1,scl=2"})
            add(uart0, none);
        for (const char *inputOnly : {"mfrc522,spi,ss=34", "mfrc522,spi,rst=39", "mfrc522,i2c,sda=33,scl=34"})
            add(inputOnly, none);
        for (const char *missing : {"mfrc522,spi,ss=20", "mfrc522,spi,ss=24", "mfrc522,spi,ss=40", "mfrc522,spi,ss=64"})
            add(missing, none);
        for (const char *spiBus : {"mfrc522,spi,ss=18", "mfrc522,spi,rst=19", "mfrc522,spi,ss=23"})
            add(spiBus, none);
        add("mfrc522,i2c,sda=21,scl=21", none);
    }
    void settings()
    {
        QFETCH(QString, value);
        QFETCH(QString, applied);
        fake::RegisterI2c<fake::Rc522Bus> onI2c;
        sim::i2c[{32, 0x28}] = sim::i2c[{18, 0x28}] = &onI2c;
        const QString fitted = u"mfrc522,spi,ss=5,rst=4"_s;
        const auto set = [this](const QString &to) { return request(u"cfgset"_s, {{u"name"_s, u"reader"_s}, {u"value"_s, to}}); };
        const QJsonObject r = set(value);
        QCOMPARE(code(r), applied.isEmpty() ? u"invalid_argument"_s : u"ok"_s);
        QCOMPARE(r["value"_L1].toString(), applied);
        const QJsonObject now = request(u"cfgget"_s, {{u"name"_s, u"reader"_s}});
        QCOMPARE(now["value"_L1].toString(), applied.isEmpty() ? fitted : applied);
        QCOMPARE(code(request(u"select"_s, {{u"timeout"_s, 100}})), u"no_tag"_s);
        // And back to the SPI bus
        QCOMPARE(set(u"auto"_s)["value"_L1].toString(), fitted);
        QCOMPARE(code(request(u"select"_s, {{u"timeout"_s, 100}})), u"no_tag"_s);
        sim::i2c.clear();
    }

    void joinTries_data()
    {
        QTest::addColumn<QList<int>>("refusals");
        QTest::addColumn<int>("leaveReason");
        QTest::addColumn<int>("tries");
        QTest::addColumn<QString>("error");
        // Leaving the old network is no failed try
        QTest::newRow("refused once") << QList<int>{2} << 8 << 2 << QString();
        QTest::newRow("refused once, leaving told as 36") << QList<int>{2} << 36 << 2 << QString();
        QTest::newRow("refused twice") << QList<int>{2, 2} << 8 << 2 << text(Online::Refused);
        QTest::newRow("too many devices") << QList<int>{5, 5} << 8 << 2 << text(Online::Full);
        QTest::newRow("another protection") << QList<int>{210} << 8 << 1 << text(Online::OtherProtection);
    }
    void joinTries()
    {
        QFETCH(QList<int>, refusals);
        QFETCH(int, leaveReason);
        QFETCH(int, tries);
        QFETCH(QString, error);
        join();
        sim::refusals.assign(refusals.begin(), refusals.end());
        sim::leaveReason = leaveReason;
        sim::joinMs = 1000;
        sim::tries.clear();
        const QJsonObject r = request(u"wifiset"_s, workshop());
        QCOMPARE(code(r), error.isEmpty() ? u"ok"_s : u"wifi_failed"_s);
        QCOMPARE(r["message"_L1].toString(), error);
        // After a failure: back to the stored network
        QCOMPARE(int(sim::tries.size()), tries + (error.isEmpty() ? 0 : 1));
        run(1100);
        QVERIFY(hasAddress());
    }

    void noAddress()
    {
        join();
        sim::dhcp = false;
        const uint32_t start = sim::ms();
        const QJsonObject r = request(u"wifiset"_s, workshop());
        QCOMPARE(code(r), u"wifi_failed"_s);
        QCOMPARE(r["message"_L1].toString(), text(Online::NoAddress));
        QVERIFY(sim::ms() - start >= 30000 && sim::ms() - start < 31000);
        QVERIFY(!hasAddress());
        sim::dhcp = true;
        QVERIFY(hasAddress());
    }

    void joinWithdrawn()
    {
        join();
        sim::joinMs = 5000;
        const uint32_t start = sim::ms();
        const QList<QByteArray> lines = talk("{\"cmd\":\"wifiset\",\"id\":5,\"ssid\":\"Elsewhere\",\"password\":\"12345678\"}\n\n");
        QCOMPARE(lines.size(), 1);
        QCOMPARE(code(QJsonDocument::fromJson(lines[0]).object()), u"cancelled"_s);
        QVERIFY(sim::ms() - start < 1000);
        QCOMPARE(g_stored.ssid, sim::ssid);
        run(5100);
        QVERIFY(hasAddress());
    }

    void joinsAgainAfterALoss()
    {
        join();
        run(100);
        sim::tries.clear();
        uint32_t lost = sim::ms();
        sim::router = false;
        run(155000);
        checkPauses(lost, {2000, 30000, 60000, 60000});
        QVERIFY(!hasAddress());
        sim::router = true;
        run(60000);
        QVERIFY(hasAddress());
        NetApp app;
        QCOMPARE(code(app.firstLine()), u"ready"_s);
        // The next loss starts with the short pause
        sim::tries.clear();
        lost = sim::ms();
        sim::router = false;
        run(2100);
        checkPauses(lost, {2000});
    }

    void startsBeforeTheRouter()
    {
        join();
        sim::router = false;
        sim::tries.clear();
        boot();
        QVERIFY(!sim::tries.empty());
        const uint32_t first = sim::tries[0];
        run(110000);
        checkPauses(first, {0, 15000, 30000, 60000});
        sim::router = true;
        run(60000);
        QVERIFY(hasAddress());
    }

    // The same pauses if the radio fails
    void radioDoesNotStart()
    {
        join();
        sim::radio = false;
        sim::tries.clear();
        sim::radioStarts.clear();
        boot();
        QVERIFY(!sim::radioStarts.empty());
        const uint32_t first = sim::radioStarts[0];
        run(230000);
        checkPauses(first, {0, 15000, 30000, 60000, 60000, 60000}, sim::radioStarts);
        QVERIFY(sim::tries.empty());
        sim::radio = true;
        run(60000);
        QVERIFY(hasAddress());
    }

    void noMemoryForDownloads()
    {
        join();
        sim::web[Description] = answer(R"({"mcu":"esp32","fw":54,"size":5000})");
        sim::web[File] = answer(app(5000));
        sim::taskMemory = false;
        for (const QString &cmd : {u"fwcheck"_s, u"fwload"_s}) {
            const QJsonObject r = request(cmd, {{u"url"_s, Url}});
            QCOMPARE(code(r), u"download_failed"_s);
            QCOMPARE(r["message"_L1].toString(), text(osc::onlineText(Online::NoServer).arg(osc::onlineText(Online::NoMemory))));
        }
        QVERIFY(sim::asked.empty());
        QCOMPARE(sim::restarts, 0);
        sim::taskMemory = true;
        QCOMPARE(code(request(u"fwcheck"_s, {{u"url"_s, Url}})), u"ok"_s);
    }

    void arguments_data()
    {
        QTest::addColumn<QString>("cmd");
        QTest::addColumn<QJsonObject>("args");
        QTest::addColumn<QString>("expected");
        const QString invalid = u"invalid_argument"_s, missing = u"missing_argument"_s, null = u"null"_s;
        int row = 0;
        const auto add = [&row](const QString &cmd, const QJsonObject &args, const QString &expected) {
            QTest::addRow("%s %s #%d", qPrintable(cmd), QJsonDocument(args).toJson(QJsonDocument::Compact).left(70).constData(), row++)
                << cmd << args << expected;
        };
        const QString md5(32, u'a'), key(64, u'a'), salt(32, u'b');
        const QJsonObject update{{u"size"_s, 1000}, {u"md5"_s, md5}}, access{{u"key"_s, key}, {u"salt"_s, salt}, {u"rounds"_s, 100000}};
        const QJsonArray wrong{5, true, QJsonArray{}, QJsonObject{}, 1.5};
        const auto each = [&](const QString &cmd, const QJsonObject &good, const QString &k, const QJsonArray &values) {
            for (const QJsonValue &v : values)
                add(cmd, merged(good, {{k, v}}), invalid);
        };

        add(u"fwupdate"_s, update, u"ok"_s);
        add(u"fwupdate"_s, merged(update, {{u"baud"_s, 921600}}), u"ok"_s);
        add(u"fwupdate"_s, {{u"size"_s, 0}}, u"ok"_s);
        add(u"fwupdate"_s, {}, missing);
        add(u"fwupdate"_s, {{u"size"_s, 1000}}, missing);
        add(u"fwupdate"_s, {{u"md5"_s, md5}}, missing);
        add(u"fwupdate"_s, merged(update, {{u"size"_s, QJsonValue::Null}}), missing);
        add(u"fwupdate"_s, merged(update, {{u"md5"_s, QJsonValue::Null}}), missing);
        each(u"fwupdate"_s, update, u"size"_s, {-1, u"1000"_s, true, 1.5, QJsonArray{}});
        each(u"fwupdate"_s, update, u"md5"_s, wrong);
        each(u"fwupdate"_s, update, u"md5"_s, {md5.left(30), md5 + u"aa"_s, md5.left(31) + u'x', QString()});
        each(u"fwupdate"_s, update, u"baud"_s, {115199, 921601, 0, u"115200"_s, true});
        add(u"fwupdate"_s, merged(update, {{u"size"_s, int(sim::SlotSize) + 1}}), u"no_storage"_s);
        // No update is running
        add(u"fwupdate"_s, {{u"offset"_s, 0}, {u"data"_s, u"E9"_s}, {u"md5"_s, md5}}, invalid);

        for (const QString &cmd : {u"fwcheck"_s, u"fwload"_s}) {
            add(cmd, {{u"url"_s, Url}}, u"wifi_failed"_s); // accepted, but no network
            each(cmd, {}, u"url"_s, wrong);
            each(cmd, {}, u"url"_s, {u"ftp://example.org/x.bin"_s, u"https://example.org/x.txt"_s, u"example.org/x.bin"_s,
                                     u"https://user@example.org/x.bin"_s, u"https://example.org/a b.bin"_s,
                                     u"https://example.org/"_s + QString(177, u'x') + u".bin"_s});
            add(cmd, {{u"url"_s, u"https://example.org/"_s + QString(176, u'x') + u".bin"_s}}, u"wifi_failed"_s); // 200 bytes
            add(cmd, {{u"url"_s, u"https://.bin\0"_s}}, u"invalid_json"_s);
            each(cmd, {{u"url"_s, Url}}, u"fw"_s, {0, -1, u"54"_s, true, 1.5});
        }

        add(u"wifiset"_s, {}, missing);
        add(u"wifiset"_s, {{u"ssid"_s, QJsonValue::Null}}, missing);
        add(u"wifiset"_s, {{u"ssid"_s, QString()}}, u"ok"_s);
        add(u"wifiset"_s, {{u"ssid"_s, QString(32, u'x')}}, u"wifi_failed"_s);
        each(u"wifiset"_s, {}, u"ssid"_s, wrong);
        each(u"wifiset"_s, {}, u"ssid"_s, {QString(33, u'x'), QString(17, u'\u00E4')});
        add(u"wifiset"_s, {{u"ssid"_s, u"a\0b"_s}}, u"invalid_json"_s);
        each(u"wifiset"_s, {{u"ssid"_s, u"x"_s}}, u"password"_s, wrong);
        each(u"wifiset"_s, {{u"ssid"_s, u"x"_s}}, u"password"_s, {QString(7, u'x'), QString(64, u'x')});
        add(u"wifiset"_s, {{u"ssid"_s, u"x"_s}, {u"password"_s, u"12345678\0"_s + u"9"_s}}, u"invalid_json"_s);

        add(u"wifiget"_s, {}, u"ok"_s);
        add(u"wifipwd"_s, {}, u"ok"_s);
        add(u"wifipwd"_s, access, u"ok"_s);
        add(u"wifipwd"_s, merged(access, {{u"rounds"_s, 5000000}}), u"ok"_s);
        add(u"wifipwd"_s, {{u"key"_s, key}}, invalid);
        each(u"wifipwd"_s, access, u"rounds"_s, {99999, 5000001, 0, -1, u"100000"_s, true, 1.5, QJsonValue::Null});
        each(u"wifipwd"_s, access, u"key"_s, {5, true, QString(), key.left(62), key + u"aa"_s, key.left(63) + u'x'});
        each(u"wifipwd"_s, access, u"salt"_s, {5, true, QString(), salt.left(30), salt + u"bb"_s, QJsonValue::Null});
        // Only in the network
        add(u"login"_s, {{u"proof"_s, key}}, u"unknown_command"_s);
        for (const QString &cmd : {u"fwupdate"_s, u"fwcheck"_s, u"fwload"_s, u"wifiget"_s, u"wifiset"_s, u"wifipwd"_s}) {
            add(cmd, {{u"timeout"_s, 99}}, invalid);
            add(cmd, {{u"reader"_s, 1}}, invalid);
        }
    }
    void arguments()
    {
        QFETCH(QString, cmd);
        QFETCH(QJsonObject, args);
        const QJsonObject r = request(cmd, args);
        QTEST(code(r), "expected");
        const bool unread = code(r) == "invalid_json"_L1;
        QCOMPARE(r.contains("echo"_L1), unread);
        if (unread || code(r) == "invalid_argument"_L1 || code(r) == "missing_argument"_L1) {
            QVERIFY(g_stored.ssid.empty() && !g_stored.access.isSet());
            QCOMPARE(sim::slotSize, 0u);
            QVERIFY(sim::asked.empty());
        }
    }

    // --- fwupdate ------------------------------------------------------

    void update_data()
    {
        QTest::addColumn<int>("baud");
        QTest::newRow("115200") << 115200;
        QTest::newRow("921600") << 921600;
    }
    void update()
    {
        QFETCH(int, baud);
        const std::string firmware = app(5000);
        QJsonObject r = startUpdate(firmware, baud);
        QCOMPARE(code(r), u"ok"_s);
        QCOMPARE(r["offset"_L1].toInt(), 0);
        QCOMPARE(r.contains("baud"_L1), baud != 115200);
        QCOMPARE(int(sim::serial.baud), baud);
        QCOMPARE(sim::serial.speeds.back(), 115200u); // the reply came before
        const int line = r["maxline"_L1].toInt();
        QVERIFY(line > 4096);
        QVERIFY(sim::serial.rxSize > size_t(line)); // with the end of line
        QCOMPARE(code(reply("{\"cmd\":\"ping\",\"x\":\"" + QByteArray(line - 21, 'x') + "\"}")), u"ok"_s);

        QCOMPARE(block(firmware.substr(0, 2048), 0)["offset"_L1].toInt(), 2048);
        // Twice, or one missing: the reply says where
        QCOMPARE(block(firmware.substr(0, 2048), 0)["offset"_L1].toInt(), 2048);
        QCOMPARE(block(firmware.substr(4096), 4096)["offset"_L1].toInt(), 2048);
        QCOMPARE(sim::slot.size(), size_t(2048));
        const QString data = QString::fromLatin1(hexOf(firmware.substr(2048, 2048)));
        const QJsonObject args{{u"offset"_s, 2048}, {u"data"_s, data}, {u"md5"_s, QString::fromStdString(sim::md5(firmware.substr(2048, 2048)))}};
        const auto refused = [&](const QString &key, const QJsonValue &value, const QString &expected) {
            QCOMPARE(code(request(u"fwupdate"_s, merged(args, {{key, value}}))), expected);
            QCOMPARE(sim::slot.size(), size_t(2048));
        };
        refused(u"data"_s, u"00"_s + data.mid(2), u"invalid_argument"_s); // damaged on the way
        refused(u"data"_s, data.mid(1), u"invalid_argument"_s);
        refused(u"data"_s, u"XX"_s, u"invalid_argument"_s);
        refused(u"data"_s, 5, u"invalid_argument"_s);
        refused(u"md5"_s, QJsonValue::Null, u"missing_argument"_s);
        refused(u"md5"_s, 5, u"invalid_argument"_s);
        refused(u"offset"_s, QJsonValue::Null, u"missing_argument"_s);
        for (const QJsonValue &wrong : {QJsonValue(u"2048"_s), QJsonValue(2048.5), QJsonValue(true), QJsonValue(QJsonArray{2048})})
            refused(u"offset"_s, wrong, u"invalid_argument"_s);
        QCOMPARE(code(request(u"fwupdate"_s, args)), u"ok"_s);
        QCOMPARE(sim::restarts, 0);
        r = block(firmware.substr(4096), 4096);
        QCOMPARE(code(r), u"ok"_s);
        QCOMPARE(r["offset"_L1].toInt(), 5000);
        QCOMPARE(int(sim::serial.speeds.back()), baud);
        QVERIFY(sim::next == firmware);
        QCOMPARE(sim::restarts, 1);
    }

    void updateEnds_data()
    {
        QTest::addColumn<QString>("how");
        for (const char *how : {"size 0", "10 seconds", "other chip", "bad flash", "damaged", "too much"})
            QTest::newRow(how) << QString::fromLatin1(how);
    }
    void updateEnds()
    {
        QFETCH(QString, how);
        std::string firmware = app(3000, how == "other chip"_L1 ? 9 : 0);
        QCOMPARE(code(startUpdate(firmware, 460800)), u"ok"_s);
        QCOMPARE(int(sim::serial.baud), 460800);
        if (how == "size 0"_L1) {
            QCOMPARE(code(request(u"fwupdate"_s, {{u"size"_s, 0}})), u"ok"_s);
        } else if (how == "10 seconds"_L1) {
            sim::us += 9900000;
            loop();
            QCOMPARE(sim::slotSize, 3000u);
            sim::us += 200000;
            loop();
        } else if (how == "other chip"_L1) {
            QCOMPARE(code(block(firmware.substr(0, 2048), 0)), u"not_supported"_s);
        } else if (how == "bad flash"_L1) {
            sim::flashFails = true;
            QCOMPARE(code(block(firmware.substr(0, 2048), 0)), u"write_failed"_s);
        } else if (how == "damaged"_L1) {
            firmware[2999] ^= 1; // another file than announced
            QCOMPARE(code(block(firmware.substr(0, 2048), 0)), u"ok"_s);
            QCOMPARE(code(block(firmware.substr(2048), 2048)), u"verify_failed"_s);
        } else {
            QCOMPARE(code(block(firmware.substr(0, 2048), 0)), u"ok"_s);
            QCOMPARE(code(block(firmware.substr(0, 953), 2048)), u"invalid_argument"_s);
            QCOMPARE(sim::slotSize, 3000u); // the app sends the line again
            return;
        }
        QCOMPARE(sim::slotSize, 0u);
        QVERIFY(sim::next.empty());
        QCOMPARE(sim::restarts, 0);
        QCOMPARE(int(sim::serial.baud), 115200);
        if (how != "10 seconds"_L1) // else there is no reply
            QCOMPARE(sim::serial.speeds.back(), 460800u);
        QCOMPARE(code(reply("{\"cmd\":\"ping\",\"x\":\"" + QByteArray(400, 'x') + "\"}")), u"line_too_long"_s);
        QCOMPARE(code(block(firmware.substr(0, 100), 0)), u"invalid_argument"_s);
    }

    // --- Apps in the network (OsuNet.cpp) ------------------------------

    void openReader()
    {
        join();
        QCOMPARE(sim::announced, (std::map<std::string, std::string>{{"name", Name.toStdString()}, {"mcu", "ESP32"},
                                  {"fw", sim::announced["fw"]}, {"proto", sim::announced["proto"]}, {"pw", "0"}}));
        NetApp app;
        const QJsonObject ready = app.firstLine();
        QCOMPARE(ready["status"_L1].toString(), u"ready"_s);
        QCOMPARE(ready["name"_L1].toString(), Name);
        QCOMPARE(ready["address"_L1].toString(), u"192.0.2.7"_s);
        const QStringList sent = keys(ready);
        const QSet<QString> elsewhere{u"board"_s, u"opts"_s};
        QCOMPARE(QSet<QString>(sent.begin(), sent.end()), documentedKeys() - elsewhere);
        const QJsonObject ping = app.request(u"ping"_s);
        QCOMPARE(merged(ping, {{u"status"_s, u"ready"_s}}), ready);
        // Not encrypted: no secrets that way
        const QJsonObject usb = request(u"ping"_s);
        for (const QString &cmd : {u"wifiset"_s, u"wifipwd"_s}) {
            QVERIFY(usb["cmds"_L1].toArray().contains(cmd));
            QVERIFY(!ready["cmds"_L1].toArray().contains(cmd));
            QCOMPARE(code(app.request(cmd, {{u"ssid"_s, u"x"_s}})), u"not_supported"_s);
        }
        QCOMPARE(g_stored.ssid, sim::ssid);
        QCOMPARE(code(app.request(u"wifiget"_s)), u"ok"_s);
    }

    void onlyWithAScreen()
    {
        join();
        NetApp app;
        QCOMPARE(code(app.firstLine()), u"ready"_s);
        for (const QString &cmd : {u"pwdsave"_s, u"spoolsave"_s}) {
            QVERIFY(!request(u"ping"_s)["cmds"_L1].toArray().contains(cmd));
            QCOMPARE(code(request(cmd, {{u"url"_s, u"http://a.test"_s}})), u"unknown_command"_s);
            QCOMPARE(code(app.request(cmd, {{u"url"_s, u"http://a.test"_s}})), u"unknown_command"_s);
        }
    }

    void oneAppAtATime()
    {
        join();
        NetApp first;
        QCOMPARE(code(first.firstLine()), u"ready"_s);
        NetApp second;
        const QJsonObject refused = second.firstLine();
        QCOMPARE(code(refused), u"busy"_s);
        QCOMPARE(refused["name"_L1].toString(), Name);
        QVERIFY(!second.socket->open);
        QCOMPARE(code(first.request(u"ping"_s)), u"ok"_s);
        first.socket->open = false;
        loop();
        NetApp third;
        QCOMPARE(code(third.firstLine()), u"ready"_s);
    }

    void cableAndNetworkShareTheReader()
    {
        join();
        const QJsonObject select{{u"timeout"_s, 100}};
        NetApp app;
        QCOMPARE(code(app.firstLine()), u"ready"_s);
        QCOMPARE(code(app.request(u"select"_s, select)), u"no_tag"_s);
        QCOMPARE(code(request(u"select"_s, select)), u"busy"_s);
        QCOMPARE(code(request(u"fwupdate"_s, {{u"size"_s, 0}})), u"busy"_s);
        QCOMPARE(code(request(u"ping"_s)), u"ok"_s);
        sim::us += 3000000;
        QCOMPARE(code(request(u"select"_s, select)), u"no_tag"_s);
        QCOMPARE(code(app.request(u"select"_s, select)), u"busy"_s);
    }

    void updateEndsWithTheConnection()
    {
        join();
        const std::string firmware = ::app(3000);
        NetApp app;
        QCOMPARE(code(app.firstLine()), u"ready"_s);
        const QJsonObject r = app.request(u"fwupdate"_s, {{u"size"_s, 3000}, {u"md5"_s, QString::fromStdString(sim::md5(firmware))}, {u"baud"_s, 921600}});
        QCOMPARE(code(r), u"ok"_s);
        QVERIFY(!r.contains("baud"_L1)); // no speed of its own
        QCOMPARE(int(sim::serial.baud), 115200);
        QCOMPARE(sim::slotSize, 3000u);
        app.socket->open = false;
        loop();
        loop();
        QCOMPARE(sim::slotSize, 0u);
    }

    void login()
    {
        join();
        QCOMPARE(protect()["protected"_L1], QJsonValue(true));
        talk({});
        QCOMPARE(sim::announced["pw"], std::string("1"));
        NetApp app;
        const QJsonObject asked = app.firstLine();
        QCOMPARE(code(asked), u"login_needed"_s);
        QCOMPARE(keys(asked), (QStringList{u"address"_s, u"code"_s, u"message"_s, u"name"_s, u"nonce"_s, u"rounds"_s, u"salt"_s}));
        QCOMPARE(asked["salt"_L1].toString().toLower().toLatin1(), hexOf(salt()));
        QCOMPARE(asked["rounds"_L1].toInt(), 600000);
        QCOMPARE(asked["nonce"_L1].toString().size(), 32);
        for (const QString &cmd : {u"ping"_s, u"select"_s, u"wifiget"_s, u"wifipwd"_s, u"fwupdate"_s})
            QCOMPARE(code(app.request(cmd)), u"login_needed"_s);

        // A wrong proof brings a new nonce
        const QJsonObject before = app.request(u"ping"_s);
        QJsonObject again = app.request(u"login"_s, {{u"proof"_s, proof(before, sim::sha256("guess"))}});
        QCOMPARE(code(again), u"login_needed"_s);
        QVERIFY(again["nonce"_L1] != before["nonce"_L1]);
        again = app.request(u"login"_s, {{u"proof"_s, proof(before)}});
        QCOMPARE(code(again), u"login_needed"_s);
        for (const QJsonValue &bad : QJsonArray{QString(), 5, QJsonValue::Null, proof(again).left(62), QString(64, u'x')}) {
            again = app.request(u"login"_s, {{u"proof"_s, bad}});
            QCOMPARE(code(again), u"login_needed"_s);
        }
        const QJsonObject in = app.request(u"login"_s, {{u"proof"_s, proof(again)}});
        QCOMPARE(in["status"_L1].toString(), u"ready"_s);
        QVERIFY(in.contains("cmds"_L1));
        QCOMPARE(code(app.request(u"select"_s, {{u"timeout"_s, 100}})), u"no_tag"_s);
        // The cable needs no password; without key: off
        sim::us += 3000000;
        QCOMPARE(request(u"wifipwd"_s)["protected"_L1], QJsonValue(false));
        QVERIFY(!app.socket->open);
        NetApp open;
        QCOMPARE(code(open.firstLine()), u"ready"_s);
    }

    // "Reads the next line only 1 s later"
    void wrongProofCostsASecond_data()
    {
        QTest::addColumn<int>("ms");
        QTest::newRow("at an odd millisecond") << 1;
        QTest::newRow("at an even millisecond") << 0;
    }
    void wrongProofCostsASecond()
    {
        QFETCH(int, ms);
        join();
        protect();
        NetApp app;
        QCOMPARE(code(app.firstLine()), u"login_needed"_s);
        sim::us = (sim::us / 2000 + 1) * 2000 + uint64_t(ms) * 1000;
        const uint32_t start = sim::ms();
        qsizetype lines = app.talk("{\"cmd\":\"login\",\"proof\":\"\"}\n{\"cmd\":\"ping\"}\n").size();
        while (lines < 2 && sim::ms() - start < 3000)
            lines += app.talk({}).size();
        QCOMPARE(lines, 2);
        QVERIFY(sim::ms() - start >= 999);
        QVERIFY(sim::ms() - start < 1100);
    }

    void loginTakesTooLong()
    {
        join();
        protect();
        NetApp app;
        QCOMPARE(code(app.firstLine()), u"login_needed"_s);
        sim::us += 14900000;
        loop();
        QVERIFY(app.socket->open);
        sim::us += 200000;
        loop();
        QVERIFY(!app.socket->open);
    }

    void accessNotStored()
    {
        join();
        g_saves = false;
        QCOMPARE(code(protect()), u"no_storage"_s);
        // Unreadable: nobody comes in
        g_saves = true;
        g_stored.readable = false;
        boot();
        QCOMPARE(request(u"wifiget"_s)["protected"_L1], QJsonValue(true));
        NetApp app;
        const QJsonObject r = app.firstLine();
        QCOMPARE(code(r), u"no_storage"_s);
        QCOMPARE(r["name"_L1].toString(), Name);
        QVERIFY(!app.socket->open);
        // Set again over USB, it works
        QCOMPARE(protect()["protected"_L1], QJsonValue(true));
        talk({});
        NetApp next;
        const QJsonObject asked = next.firstLine();
        QCOMPARE(code(asked), u"login_needed"_s);
        QCOMPARE(code(next.request(u"login"_s, {{u"proof"_s, proof(asked)}})), u"ready"_s);
    }

    void appTakesPieces_data()
    {
        QTest::addColumn<int>("pauseMs"); // after 100 bytes
        QTest::addColumn<int>("room");    // -1: for everything
        QTest::addColumn<bool>("arrives");
        QTest::newRow("small pieces") << 0 << -1 << true;
        QTest::newRow("slowly, but never 3 s without any") << 1000 << -1 << true;
        QTest::newRow("too slowly") << 4000 << -1 << false;
        QTest::newRow("nothing after some pieces") << 0 << 250 << false;
    }
    void appTakesPieces()
    {
        QFETCH(int, pauseMs);
        QFETCH(int, room);
        QFETCH(bool, arrives);
        join();
        NetApp app;
        const QJsonObject ready = app.firstLine();
        app.socket->piece = 100;
        app.socket->pauseMs = pauseMs;
        app.socket->room = size_t(room);
        const uint32_t start = sim::ms();
        const QJsonObject ping = app.request(u"ping"_s);
        QCOMPARE(app.socket->open, arrives);
        if (arrives)
            QCOMPARE(merged(ping, {{u"status"_s, u"ready"_s}}), ready);
        if (arrives && pauseMs)
            QVERIFY(sim::ms() - start > 3000); // all of it may take longer
    }

    void appTakesNothing()
    {
        join();
        NetApp app;
        QCOMPARE(code(app.firstLine()), u"ready"_s);
        app.socket->room = 0;
        const uint32_t start = sim::ms();
        app.talk("{\"cmd\":\"ping\"}\n");
        QVERIFY(!app.socket->open);
        QVERIFY(sim::ms() - start < 5000);
        NetApp next;
        QCOMPARE(code(next.firstLine()), u"ready"_s);
    }

    // After 49.7 days
    void clockStartsOver()
    {
        join();
        beforeOverflow(1000);
        uint32_t start = sim::ms();
        QCOMPARE(code(request(u"select"_s, {{u"timeout"_s, 5000}})), u"no_tag"_s);
        QVERIFY(sim::ms() - start >= 5000 && sim::ms() - start < 6000);

        sim::WebAnswer silent = answer(app(5000));
        silent.sends = 0;
        silent.stalls = true;
        sim::web[File] = silent;
        osu::Download d;
        d.url = File;
        d.take = [](uint8_t *, size_t) { return true; };
        int status = 0;
        beforeOverflow(5000);
        start = sim::ms();
        QCOMPARE(text(osu::download(&d, &status)), text(osc::onlineText(Online::TimedOut).arg(10)));
        QVERIFY(sim::ms() - start >= 10000 && sim::ms() - start < 10100);

        beforeOverflow(1000);
        run(100);
        sim::tries.clear();
        start = sim::ms();
        sim::router = false;
        run(33000);
        checkPauses(start, {2000, 30000});
    }
};

QTEST_GUILESS_MAIN(TestSketchNet)
#include "tst_sketchnet.moc"

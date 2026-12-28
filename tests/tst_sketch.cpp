// The unchanged reader firmware on a simulated board
// Lines in and out, chip models on wires
#include "fakewires.h"
#include "noise.h"
#include "readerchecks.h"
#include "sketchboard.h"

#include <QTest>
#include <SPI.h>

using fake::Bytes;

namespace {

const QString NtagUid = u"04112233445566"_s, MfcUid = u"DEADBEEF"_s, VUid = u"E0040108662F6FBC"_s;

// One reader module on the board
struct Module
{
    std::shared_ptr<void> wires;
    std::function<void(std::shared_ptr<fake::Tag14A>)> put, add;
    std::function<void()> comes; // the added one takes the place
    std::function<void(std::shared_ptr<fake::TagV>)> putV; // empty: no ISO 15693
    std::function<int()> faults = [] { return 0; };        // what the host must not do
    std::function<int()> searched = [] { return 0; };      // only the search at boot does
};

template <class Wires>
constexpr bool IsPn532 = std::is_same_v<Wires, fake::Pn532Spi> || std::is_same_v<Wires, fake::Pn532I2c>;
template <class Wires>
Module module14(std::shared_ptr<Wires> w)
{
    return {w, [w](std::shared_ptr<fake::Tag14A> t) { w->bus.chip.setTag(std::move(t)); },
            [w](std::shared_ptr<fake::Tag14A> t) {
                if constexpr (IsPn532<Wires>)
                    w->bus.chip.setOther(std::move(t));
                else
                    w->bus.chip.addTag(std::move(t));
            },
            [w] {
                if constexpr (IsPn532<Wires>)
                    w->bus.chip.swapTags();
            },
            {}, [] { return 0; }};
}
template <class Wires>
Module moduleV(std::shared_ptr<Wires> w)
{
    Module m = module14(w);
    m.putV = [w](std::shared_ptr<fake::TagV> t) { w->bus.chip.addTag(std::move(t)); };
    return m;
}
template <class Wires>
std::shared_ptr<Wires> onSpi(int ss = 17)
{
    auto w = std::make_shared<Wires>();
    sim::spi[ss] = w.get();
    return w;
}
template <class Wires>
std::shared_ptr<Wires> onI2c(int address, int sda = 4)
{
    auto w = std::make_shared<Wires>();
    sim::i2c[{sda, address}] = w.get();
    return w;
}
template <class Wires>
Module nci(std::shared_ptr<Wires> w, uint8_t model)
{
    w->connect(21, 20);
    fake::Pn71xx &chip = w->bus.chip;
    if (model != 0x50) {
        chip.nci2 = true;
        chip.modelId = model;
        chip.fwMinor = 0x05;
        chip.ackStatus = 0x14;
    }
    Module m = moduleV(w);
    // On SPI its frames are no packets
    static constexpr bool OnSpi = std::is_same_v<Wires, fake::Pn71xxSpi>;
    m.faults = [&chip] {
        return chip.eepromWrites + chip.configResets + chip.writesWhileIrq + chip.creditViolations + chip.unknownCommands
            + (OnSpi ? chip.incomplete : 0);
    };
    m.searched = [w, &chip] {
        if constexpr (OnSpi)
            return w->cutPackets + chip.idleReads;
        else
            return chip.incomplete + chip.idleReads;
    };
    return m;
}
template <class Wires>
Module st25(std::shared_ptr<Wires> w, bool line)
{
    if (line)
        w->connect(21);
    Module m = module14(w);
    m.faults = [w] {
        const fake::St25r3916 &c = w->bus.chip;
        return w->bus.badAccess + c.writesBeforeId + c.unknownCommands + c.badTestAccess + c.earlyStatusReads
            + c.fifoWithoutOsc + c.underflows + c.commandsWithoutEn + c.idleLineReads + c.statusDuringTx;
    };
    return m;
}

struct Wiring
{
    const char *setting; // as cfgset and cfgget write it
    const char *chip, *ver;
    bool isV, isAuto; // ISO 15693; found without cfgset
    size_t wireBuffer;
    Module (*make)();
};
// The smallest Wire buffer has 32 bytes
const Wiring Wirings[] = {
    {"mfrc522,spi,ss=17,rst=20", "MFRC522", "92", false, true, 256,
     [] {
         auto w = onSpi<fake::Rc522Spi>();
         w->connect(20, false);
         return module14(w);
     }},
    {"mfrc522,i2c,addr=40,rst=-1", "MFRC522", "92", false, true, 32,
     [] { return module14(onI2c<fake::RegisterI2c<fake::Rc522Bus>>(0x28)); }},
    {"pn532,spi,ss=17,rst=-1", "PN532", "16", false, true, 256, [] { return module14(onSpi<fake::Pn532Spi>()); }},
    {"pn532,i2c,addr=36,rst=-1", "PN532", "16", false, true, 256, [] { return module14(onI2c<fake::Pn532I2c>(0x24)); }},
    {"clrc663,spi,ss=17,rst=-1", "CLRC663", "1A", true, true, 256, [] { return moduleV(onSpi<fake::Clrc663Spi>()); }},
    {"clrc663,i2c,addr=43,rst=-1", "CLRC663", "1A", true, true, 32,
     [] { return moduleV(onI2c<fake::RegisterI2c<fake::Clrc663Bus>>(0x2B)); }},
    {"pn5180,spi,ss=17,busy=21,rst=20", "PN5180", "41", true, false, 256,
     [] {
         auto w = onSpi<fake::Pn5180Spi>();
         w->connect(21, 20);
         Module m = moduleV(w);
         m.faults = [w] { return w->bus.chip.earlySends; };
         m.searched = [w] { return w->cutFrames + w->bus.chip.forbidden; };
         return m;
     }},
    {"pn7150,i2c,addr=40,irq=21,rst=20", "PN7150", "A0", true, false, 32,
     [] { return nci(onI2c<fake::Pn71xxI2c>(0x28), 0x50); }},
    {"pn7160,i2c,sda=6,scl=7,addr=41,irq=21,rst=20", "PN7160", "05", true, false, 32,
     [] { return nci(onI2c<fake::Pn71xxI2c>(0x29, 6), 0x61); }},
    {"pn7160,spi,ss=17,irq=21,rst=20", "PN7161", "05", true, false, 256,
     [] { return nci(onSpi<fake::Pn71xxSpi>(), 0x71); }},
    {"st25r3916,spi,ss=17,rst=-1", "ST25R3916", "2A", false, true, 256,
     [] { return st25(onSpi<fake::St25rSpi>(), false); }},
    {"st25r3916,spi,ss=22,irq=21,rst=-1", "ST25R3916", "2A", false, false, 256,
     [] { return st25(onSpi<fake::St25rSpi>(22), true); }},
    {"st25r3916,i2c,addr=80,rst=-1", "ST25R3916", "2A", false, true, 32,
     [] { return st25(onI2c<fake::St25rI2c>(0x50), false); }},
};

// Bytes of a frame, or of its start
Bytes bytes(const QString &hex)
{
    const QByteArray b = QByteArray::fromHex(hex.toLatin1());
    return Bytes(b.begin(), b.end());
}

// Leaves or falls silent, answers unknown frames
template <class Tag>
class OddTag : public Tag
{
public:
    using Tag::Tag;
    fake::Reply handle(const Bytes &frame, uint8_t txBits, bool readerCrypto) override
    {
        if (gone)
            return std::nullopt;
        const auto it = this->state == Tag::Idle ? unselected.find(frame) : unselected.end();
        return it == unselected.end() ? Tag::handle(frame, txBits, readerCrypto) : fake::Frame{it->second, 0};
    }
    fake::Reply command(const Bytes &frame, bool authed) override
    {
        const auto isAt = [&frame](const Bytes &start) {
            return !start.empty() && frame.size() >= start.size() && std::equal(start.begin(), start.end(), frame.begin());
        };
        gone = gone || isAt(goneAt);
        if (gone || isAt(muteAt))
            return std::nullopt;
        const auto it = authed ? answers.end() : answers.find(frame);
        const fake::Reply r = it == answers.end() ? Tag::command(frame, authed) : fake::Frame{it->second, 0};
        if (!lostOnce.isEmpty() && isAt(lostOnce.first())) {
            lostOnce.removeFirst();
            return std::nullopt;
        }
        return isAt(lostAt) ? std::nullopt : r;
    }
    bool auth(const Bytes &data) override { return !gone && Tag::auth(data); }

    Bytes goneAt, muteAt; // does not hear this frame
    Bytes lostAt;         // hears it, the answer is lost
    QList<Bytes> lostOnce; // the same, one after another
    bool gone = false;
    std::map<Bytes, Bytes> answers, unselected; // as on the air
};

// Answers nothing until its field was off
template <class Tag>
class SilentTag : public Tag
{
public:
    using Tag::Tag;
    fake::Reply handle(const Bytes &frame, uint8_t txBits, bool readerCrypto) override
    {
        return silent ? std::nullopt : Tag::handle(frame, txBits, readerCrypto);
    }
    fake::Reply command(const Bytes &frame, bool authed) override
    {
        commands << frame;
        return Tag::command(frame, authed);
    }
    void onPower() override
    {
        Tag::onPower();
        powers++;
        silent = silent && dead;
    }

    bool silent = false;
    bool dead = false; // the field changes nothing
    int powers = 0;    // field switched on or off
    QList<Bytes> commands;
};

// Keys of one request as PROTOCOL.md lists them
struct Request
{
    QJsonObject required, optional;
    QString onEmptyReader; // code or "ok"
};
const QMap<QString, Request> &requests()
{
    static const QJsonObject anyUid{{u"uid"_s, MfcUid}};
    static const QString key(12, u'F'), noTag = u"no_tag"_s, ok = u"ok"_s;
    static const QMap<QString, Request> all{
        {u"ping"_s, {{}, {}, ok}},
        {u"subscribe"_s, {{{u"events"_s, QJsonArray{}}}, {}, ok}},
        {u"scan"_s, {anyUid, {{u"keys"_s, key}}, noTag}},
        {u"ntagread"_s, {{}, {{u"page"_s, 4}, {u"count"_s, 1}, {u"pwd"_s, u"11223344"_s}, {u"uid"_s, NtagUid}}, noTag}},
        {u"ntagwrite"_s,
         {{{u"uid"_s, NtagUid}, {u"page"_s, 4}, {u"data"_s, u"01020304"_s}}, {{u"end"_s, 9}, {u"pwd"_s, u"11223344"_s}}, noTag}},
        {u"ntagprotect"_s,
         {{{u"uid"_s, NtagUid}, {u"newpwd"_s, u"11223344"_s}, {u"pack"_s, u"AABB"_s}, {u"auth0"_s, 2}},
          {{u"pwd"_s, u"11223344"_s}},
          noTag}},
        {u"ntagunprotect"_s, {{{u"uid"_s, NtagUid}, {u"pwd"_s, u"11223344"_s}}, {}, noTag}},
        {u"ntaglock"_s, {{{u"uid"_s, NtagUid}}, {{u"pwd"_s, u"11223344"_s}}, noTag}},
        {u"select"_s, {{}, {}, noTag}},
        {u"mfcread"_s,
         {{{u"block"_s, 4}, {u"count"_s, 1}, {u"key"_s, key}}, {{u"keyb"_s, true}, {u"uid"_s, MfcUid}, {u"anytype"_s, true}}, noTag}},
        {u"mfcwrite"_s,
         {{{u"uid"_s, MfcUid}, {u"block"_s, 4}, {u"data"_s, u"00112233445566778899AABBCCDDEEFF"_s}, {u"key"_s, key}},
          {{u"keyb"_s, true}, {u"block0"_s, true}, {u"anytype"_s, true}, {u"end"_s, 5}},
          noTag}},
        {u"raw"_s, {{{u"data"_s, u"52"_s}}, {{u"bits"_s, 7}, {u"crc"_s, false}, {u"wupa"_s, false}}, ok}},
        {u"field"_s, {{{u"on"_s, true}}, {}, ok}},
        {u"mfcwprobe"_s,
         {{{u"block"_s, 4}, {u"key"_s, key}}, {{u"keyb"_s, true}, {u"uid"_s, MfcUid}, {u"anytype"_s, true}}, noTag}},
        {u"cfgget"_s, {{{u"name"_s, u"reader"_s}}, {}, ok}},
        {u"cfgset"_s, {{{u"name"_s, u"reader"_s}, {u"value"_s, u"auto"_s}}, {}, ok}},
        {u"i15inv"_s, {{}, {}, u"not_supported"_s}}, // the MFRC522 has no ISO 15693
        {u"i15xfer"_s, {{{u"data"_s, u"2105CAFE0001"_s}, {u"uid"_s, VUid}}, {{u"flags"_s, 0}}, u"not_supported"_s}},
    };
    return all;
}

} // namespace

class TestSketch : public QObject, private SketchLine
{
    Q_OBJECT

private:
    Module m_module;
    int m_probed = 0; // searched() at boot

    std::shared_ptr<fake::Rc522Spi> rc() const { return std::static_pointer_cast<fake::Rc522Spi>(m_module.wires); }

    // Power on with this module; its "ready"
    QJsonObject start(const Wiring &wiring)
    {
        sim::reset();
        m_module = wiring.make();
        m_probed = 0;
        sim::wireBuffer = wiring.wireBuffer;
        const QJsonObject ready = boot();
        if (isProbed(int(&wiring - Wirings)))
            m_probed = m_module.searched();
        return ready;
    }
    // The search meets them, but knows them not
    static bool isProbed(int index) { return index == 6 || index == 7 || index == 9; }
    QJsonObject boot()
    {
        setup();
        const QList<QByteArray> lines = takeLines();
        // Lines of the last start do not count
        request({{u"cmd"_s, u"subscribe"_s}, {u"events"_s, QJsonArray{}}});
        return lines.size() == 1 ? QJsonDocument::fromJson(lines[0]).object() : QJsonObject();
    }
    std::shared_ptr<fake::Ntag> ntag(uint8_t cfg0 = 0x83, uint8_t storage = 0x11)
    {
        auto t = std::make_shared<fake::Ntag>(Bytes{0x04, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66}, cfg0, storage);
        m_module.put(t);
        return t;
    }
    std::shared_ptr<fake::Mfc1k> classic(bool gen2 = false, uint8_t sak = 0x08)
    {
        auto t = std::make_shared<fake::Mfc1k>(Bytes{0xDE, 0xAD, 0xBE, 0xEF}, gen2, sak);
        m_module.put(t);
        return t;
    }

    // Only MFRC522, CLRC663 and PN532
    bool sendsAnyFrame()
    {
        const QJsonArray raw = request(u"ping"_s)["readers"_L1][0]["raw"_L1].toArray();
        return raw.contains(u"bits"_s) && raw.contains(u"nocrc"_s);
    }

    static void wirings(bool onlyV = false)
    {
        QTest::addColumn<int>("index");
        for (int i = 0; i < int(std::size(Wirings)); i++) {
            if (!onlyV || Wirings[i].isV)
                QTest::newRow(Wirings[i].setting) << i;
        }
    }
    // Is a byte at that clock heard?
    template <class Wires>
    static bool hears(uint32_t hz)
    {
        struct Counting : Wires
        {
            int bytes = 0;
            uint8_t transfer(uint8_t mosi) override
            {
                bytes++;
                return Wires::transfer(mosi);
            }
        } chip;
        const int nss = 5;
        sim::spi[nss] = &chip;
        pinMode(nss, OUTPUT);
        SPI.beginTransaction(SPISettings(hz, MSBFIRST, chip.mode ? SPI_MODE1 : SPI_MODE0));
        digitalWrite(nss, LOW);
        SPI.transfer(0);
        digitalWrite(nss, HIGH);
        SPI.endTransaction();
        sim::spi.erase(nss);
        return chip.bytes == 1;
    }
    // Setting of the row, sent with cfgset
    void startRow()
    {
        QFETCH(int, index);
        const Wiring &w = Wirings[index];
        start(w);
        const QString setting = QString::fromLatin1(w.setting);
        const QJsonObject r = request(u"cfgset"_s, {{u"name"_s, u"reader"_s}, {u"value"_s, setting}});
        QCOMPARE(code(r), u"ok"_s);
        QCOMPARE(r["value"_L1].toString(), setting);
    }

private slots:
    void init()
    {
        start(Wirings[0]);
        m_deaf = 0;
    }
    void cleanup()
    {
        // The app sends at once; AVR buffers little
        QVERIFY2(!m_deaf, qPrintable(u"%1 us after a reply"_s.arg(m_deaf)));
        QCOMPARE(sim::errors, 0);
        QCOMPARE(m_module.faults(), 0);
        QCOMPARE(m_module.searched(), m_probed);
    }

    // --- Lines ---------------------------------------------------------

    void lineLength_data()
    {
        QTest::addColumn<int>("size");
        QTest::addColumn<QByteArray>("end");
        QTest::addColumn<bool>("fits");
        QTest::newRow("299") << MaxLine - 1 << QByteArray("\n") << true;
        QTest::newRow("300") << MaxLine << QByteArray("\n") << true;
        QTest::newRow("300 and CR LF") << MaxLine << QByteArray("\r\n") << true;
        QTest::newRow("301") << MaxLine + 1 << QByteArray("\n") << false;
        QTest::newRow("5000") << 5000 << QByteArray("\n") << false;
    }
    void lineLength()
    {
        QFETCH(int, size);
        QFETCH(QByteArray, end);
        QFETCH(bool, fits);
        QByteArray line = "{\"cmd\":\"ping\",\"id\":7,\"x\":\"";
        line += QByteArray(size - line.size() - 2, 'a') + "\"}";
        QCOMPARE(line.size(), size);
        const QList<QByteArray> lines = talk(line + end + R"({"cmd":"ping","id":8})" + '\n');
        QCOMPARE(lines.size(), 2);
        const QJsonObject first = QJsonDocument::fromJson(lines[0]).object();
        QCOMPARE(code(first), fits ? u"ok"_s : u"line_too_long"_s);
        QCOMPARE(first.contains("id"_L1), fits); // nothing of the line was read
        // The next line is whole again
        const QJsonObject second = QJsonDocument::fromJson(lines[1]).object();
        QCOMPARE(code(second), u"ok"_s);
        QCOMPARE(second["id"_L1].toInt(), 8);
    }

    void lineEnds_data()
    {
        QTest::addColumn<QByteArray>("text");
        QTest::addColumn<int>("replies");
        const QByteArray ping = R"({"cmd":"ping"})";
        QTest::newRow("LF") << ping + "\n" << 1;
        QTest::newRow("CR LF") << ping + "\r\n" << 1;
        QTest::newRow("CR alone ends nothing") << ping + "\r" << 0;
        QTest::newRow("empty line") << QByteArray("\n") << 0;
        QTest::newRow("empty line, CR LF") << QByteArray("\r\n") << 0;
        QTest::newRow("spaces") << QByteArray(" \t \n") << 0;
        QTest::newRow("spaces around") << "  " + ping + " \t\n" << 1;
        QTest::newRow("three lines at once") << ping + "\n\r\n" + ping + "\n" + ping + "\n" << 3;
    }
    void lineEnds()
    {
        QFETCH(QByteArray, text);
        QFETCH(int, replies);
        const QList<QByteArray> lines = talk(text);
        QCOMPARE(lines.size(), replies);
        for (const QByteArray &l : lines)
            QCOMPARE(code(QJsonDocument::fromJson(l).object()), u"ok"_s);
        if (!replies) // nothing left over but the CR case
            QCOMPARE(talk("\n").size(), text.contains("ping") ? 1 : 0);
    }

    void lineInPieces()
    {
        QCOMPARE(talk("{\"cmd\":\"pi").size(), 0);
        QCOMPARE(talk("ng\",\"id\":3").size(), 0);
        const QJsonObject r = reply("}");
        QCOMPARE(code(r), u"ok"_s);
        QCOMPARE(r["id"_L1].toInt(), 3);
    }

    // --- JSON ----------------------------------------------------------

    void brokenJson_data()
    {
        QTest::addColumn<QByteArray>("line");
        const char *const lines[] = {"{", "}", "[]", "5", "null", "\"ping\"", "ping", "[{\"cmd\":\"ping\"}]",
            R"({"cmd"})", R"({"cmd":})", R"({"cmd":"ping")", R"({"cmd":"ping",})", R"({,"cmd":"ping"})",
            R"({"cmd" "ping"})", R"({"cmd":"ping" "id":1})", R"({"cmd":"ping"])", "{\"cmd\":\"ping", "{\"cmd\":\"ping\\",
            R"({"cmd":tru})", R"({"cmd":nul})", R"({"x":-})", R"({"x":1.2.3})", R"({"x":1e})", R"({"x":1e+})", R"({"x":--1})",
            R"({"x":[1,2})", R"({"x":[1 2]})", R"({"x":[1,]})", R"({"x":{"a"}})", R"({"x":"\x"})", R"({"x":"\u12"})",
            R"({"x":"\u12g4"})", R"({"cmd":"ping\u0000x"})", R"({"cmd":"ping\u0000"})", R"({"cmd":"ping","uid":"\u0000"})",
            R"({"cmd\u0000":"ping"})", R"({"cmd":"ping","x":["\u0000"]})",
            "{'cmd':\"ping\"}", "{\"cmd\":'ping'}", R"({cmd:"ping"})", "{\"cmd\":\"ping\",\"x\":\"\\'\"}", R"({"cmd":"ping","x":+1})",
            R"({"cmd":"ping"} x)", R"({"cmd":"ping"}{})"};
        for (const char *l : lines)
            QTest::newRow(l) << QByteArray(l);
        QTest::newRow("NUL in a text") << QByteArray("{\"cmd\":\"pi\0ng\"}", 15);
    }
    void brokenJson()
    {
        QFETCH(QByteArray, line);
        const QJsonObject r = reply(line);
        QCOMPARE(code(r), u"invalid_json"_s);
        QCOMPARE(keys(r), (QStringList{u"code"_s, u"message"_s})); // no id, no cmd
        QCOMPARE(code(request(u"ping"_s)), u"ok"_s);
    }

    void unusualJson()
    {
        QCOMPARE(code(reply(" { \"cmd\" : \"ping\" , \"x\" : [ -1.5e+2 , \"\\\"\\/\\u00e4\" ] } ")), u"ok"_s);
    }

    void depth_data()
    {
        QTest::addColumn<int>("arrays");
        QTest::addColumn<QString>("expected");
        QTest::newRow("1") << 1 << u"ok"_s;
        QTest::newRow("9 in the request") << 9 << u"ok"_s;
        QTest::newRow("10 in the request") << 10 << u"invalid_json"_s;
        QTest::newRow("140") << 140 << u"invalid_json"_s;
    }
    void depth()
    {
        QFETCH(int, arrays);
        QFETCH(QString, expected);
        QCOMPARE(code(reply(R"({"cmd":"ping","x":)" + QByteArray(arrays, '[') + QByteArray(arrays, ']') + '}')), expected);
    }

    // An unknown command comes back decoded
    void escapes_data()
    {
        QTest::addColumn<QByteArray>("sent");
        QTest::addColumn<QString>("read");
        QTest::newRow("quote, backslash, slash") << QByteArray("a\\\"b\\\\c\\/d") << u"a\"b\\c/d"_s;
        QTest::newRow("control characters") << QByteArray(R"(\b\f\n\r\t)") << u"\b\f\n\r\t"_s;
        QTest::newRow("other control character") << QByteArray(R"(\u0001\u001F)") << u"\u0001\u001F"_s;
        QTest::newRow("ASCII") << QByteArray(R"(\u0041\u007a)") << u"Az"_s;
        QTest::newRow("two bytes") << QByteArray(R"(\u00e4\u00DF)") << u"\u00E4\u00DF"_s;
        QTest::newRow("three bytes") << QByteArray(R"(\u20AC)") << u"\u20AC"_s;
        QTest::newRow("surrogate pair") << QByteArray(R"(\ud83d\ude00)") << u"\U0001F600"_s;
        QTest::newRow("UTF-8") << QByteArray("\xC3\xA4\xE2\x82\xAC") << u"\u00E4\u20AC"_s;
    }
    void escapes()
    {
        QFETCH(QByteArray, sent);
        QFETCH(QString, read);
        const QJsonObject r = reply("{\"cmd\":\"" + sent + "\"}");
        QCOMPARE(code(r), u"unknown_command"_s);
        QCOMPARE(r["cmd"_L1].toString(), read);
    }

    void requestNumbers_data()
    {
        QTest::addColumn<QByteArray>("id");
        QTest::addColumn<int>("echo"); // 0: none, -1: refused
        QTest::newRow("smallest") << QByteArray("1") << 1;
        QTest::newRow("largest") << QByteArray("2147483647") << 2147483647;
        QTest::newRow("null: none") << QByteArray("null") << 0;
        for (const char *bad : {"0", "-1", "2147483648", "4294967297", "99999999999999999999999", "1.5", "1.0", "1e3",
                                "\"1\"", "true", "[1]", "{}"})
            QTest::newRow(bad) << QByteArray(bad) << -1;
    }
    void requestNumbers()
    {
        QFETCH(QByteArray, id);
        QFETCH(int, echo);
        const QJsonObject r = reply(R"({"cmd":"ping","id":)" + id + '}');
        QCOMPARE(code(r), echo < 0 ? u"invalid_argument"_s : u"ok"_s);
        QCOMPARE(r["cmd"_L1].toString(), u"ping"_s);
        QCOMPARE(r.contains("id"_L1), echo > 0);
        QCOMPARE(r["id"_L1].toInt(), std::max(echo, 0));
    }

    void unknownCommand_data()
    {
        QTest::addColumn<QByteArray>("line");
        QTest::addColumn<QString>("cmd");
        QTest::newRow("not known") << QByteArray(R"({"id":5,"cmd":"nope"})") << u"nope"_s;
        QTest::newRow("missing") << QByteArray(R"({"id":5})") << QString();
        QTest::newRow("null") << QByteArray(R"({"id":5,"cmd":null})") << QString();
        QTest::newRow("number") << QByteArray(R"({"id":5,"cmd":3})") << QString();
        QTest::newRow("upper case") << QByteArray(R"({"id":5,"cmd":"PING"})") << u"PING"_s;
        QTest::newRow("another board's") << QByteArray(R"({"id":5,"cmd":"fwupdate"})") << u"fwupdate"_s;
        QTest::newRow("a display board's") << QByteArray(R"({"id":5,"cmd":"spoolsave","url":"a.test"})") << u"spoolsave"_s;
        QTest::newRow("15 characters") << QByteArray(R"({"id":5,"cmd":"abcdefghijklmno"})") << u"abcdefghijklmno"_s;
        QTest::newRow("16 characters") << QByteArray(R"({"id":5,"cmd":"abcdefghijklmnop"})") << u"abcdefghijklmno"_s;
        QTest::newRow("longest line") << "{\"id\":5,\"cmd\":\"" + QByteArray(281, 'x') + "\"}" << QString(15, u'x');
        QTest::newRow("cut before an umlaut") << QByteArray("{\"id\":5,\"cmd\":\"abcdefghijklmn\xC3\xA4\"}") << u"abcdefghijklmn"_s;
        QTest::newRow("cut before an emoji") << QByteArray(R"({"id":5,"cmd":"abcdefghijkl\ud83d\ude00"})") << u"abcdefghijkl"_s;
    }
    void unknownCommand()
    {
        QFETCH(QByteArray, line);
        QFETCH(QString, cmd);
        const QJsonObject r = reply(line);
        QCOMPARE(code(r), u"unknown_command"_s);
        QCOMPARE(r["id"_L1].toInt(), 5);
        QCOMPARE(r["cmd"_L1].toString(), cmd);
    }

    void lastKeyWins()
    {
        const QJsonObject r = reply(R"({"cmd":"nope","id":1,"cmd":"ping","id":2,"unknown":[{"cmd":"x"}]})");
        QCOMPARE(code(r), u"ok"_s);
        QCOMPARE(r["cmd"_L1].toString(), u"ping"_s);
        QCOMPARE(r["id"_L1].toInt(), 2);
    }

    // --- Identification ------------------------------------------------

    // The list of PROTOCOL.md, key by key
    void readyAndPing_data() { wirings(); }
    void readyAndPing()
    {
        QFETCH(int, index);
        const Wiring &w = Wirings[index];
        QJsonObject ready = start(w);
        QCOMPARE(ready["status"_L1].toString(), u"ready"_s);
        if (!w.isAuto) { // empty slot until the setting comes
            QCOMPARE(ready["readers"_L1].toArray(), (QJsonArray{QJsonObject()}));
            startRow();
            if (QTest::currentTestFailed())
                return;
        }
        const QJsonObject ping = request(u"ping"_s);
        QCOMPARE(ping["status"_L1].toString(), u"ok"_s);
        if (w.isAuto) {
            ready.insert(u"status"_s, u"ok"_s);
            QCOMPARE(ping, ready);
            const QJsonObject r = request(u"cfgget"_s, {{u"name"_s, u"reader"_s}});
            QCOMPARE(r["value"_L1].toString(), QString::fromLatin1(w.setting));
        }

        // Not on this board, or reserved
        const QStringList sent = keys(ping);
        const QSet<QString> elsewhere{u"board"_s, u"name"_s, u"address"_s, u"opts"_s};
        QCOMPARE(QSet<QString>(sent.begin(), sent.end()), documentedKeys() - elsewhere);
        const QString doc = protocol();

        QCOMPARE(ping["mcu"_L1].toString(), u"RP2040"_s);
        QCOMPARE(ping["device"_L1].toString(), u"OmniSpool-RP2040"_s);
        QVERIFY(ping["fw"_L1].toInt() > 0);
        QVERIFY2(doc.contains(u"**protocol %1**"_s.arg(ping["proto"_L1].toInt())), "proto differs from PROTOCOL.md");
        QCOMPARE(ping["maxline"_L1].toInt(), MaxLine);
        QCOMPARE(ping["maxdata"_L1].toInt(), 300);
        QCOMPARE(ping["events"_L1].toArray(), QJsonArray{u"progress"_s});
        QCOMPARE(ping["chips"_L1].toArray(), (QJsonArray{u"mfrc522"_s, u"pn532"_s, u"clrc663"_s, u"pn5180"_s, u"pn7150"_s,
                                                          u"pn7160"_s, u"st25r3916"_s}));
        QStringList cmds;
        for (const QJsonValue &c : ping["cmds"_L1].toArray()) {
            cmds << c.toString();
            QVERIFY2(doc.contains(u'`' + cmds.last() + u'`') || doc.contains(u"\"cmd\":\"%1\""_s.arg(cmds.last())),
                     qPrintable(cmds.last()));
        }
        cmds.sort();
        QCOMPARE(cmds, requests().keys()); // each has its tests below

        QCOMPARE(ping["readers"_L1].toArray().size(), 1);
        const QJsonObject reader = ping["readers"_L1][0].toObject();
        QCOMPARE(reader.keys(), (QStringList{u"bus"_s, u"chip"_s, u"raw"_s, u"rf"_s, u"ver"_s}));
        QCOMPARE(reader["chip"_L1].toString(), QString::fromLatin1(w.chip));
        QCOMPARE(reader["ver"_L1].toString(), QString::fromLatin1(w.ver));
        QCOMPARE(reader["bus"_L1].toString(), QString::fromLatin1(w.setting).section(u',', 1, 1));
        QCOMPARE(reader["rf"_L1].toArray(), w.isV ? (QJsonArray{u"14a"_s, u"15693"_s}) : (QJsonArray{u"14a"_s}));
        // "Only the MFRC522, the CLRC663 and the PN532"
        const bool anyFrame = reader["chip"_L1] == "MFRC522"_L1 || reader["chip"_L1] == "CLRC663"_L1 || reader["chip"_L1] == "PN532"_L1;
        QCOMPARE(reader["raw"_L1].toArray(), anyFrame ? (QJsonArray{u"crc"_s, u"bits"_s, u"nocrc"_s}) : (QJsonArray{u"crc"_s}));
    }

    // The search at boot also meets unknown chips
    void searchChangesNoOtherChip()
    {
        start(Wirings[6]);
        const auto &frames = std::static_pointer_cast<fake::Pn5180Spi>(m_module.wires)->bus.chip.frames;
        QVERIFY(!frames.empty());
        for (const Bytes &f : frames)
            QVERIFY2(f[0] != 0x06 && f[0] != 0x0B, qPrintable(hex(f))); // WRITE_EEPROM, SWITCH_MODE
        for (const int nci : {7, 8, 9}) {
            start(Wirings[nci]);
            const auto &chip = nci == 9 ? std::static_pointer_cast<fake::Pn71xxSpi>(m_module.wires)->bus.chip
                                        : std::static_pointer_cast<fake::Pn71xxI2c>(m_module.wires)->bus.chip;
            QCOMPARE(chip.eepromWrites + chip.configResets, 0);
        }
        // All others see no wrong access at all
        for (int i = 0; i < int(std::size(Wirings)); i++) {
            start(Wirings[i]);
            QVERIFY2(m_module.faults() == 0, Wirings[i].setting);
            QVERIFY2((m_module.searched() > 0) == isProbed(i), Wirings[i].setting);
        }
    }

    void noReader()
    {
        sim::reset();
        m_module = Module();
        const QJsonObject ready = boot();
        QCOMPARE(ready["readers"_L1].toArray(), (QJsonArray{QJsonObject()}));
        QCOMPARE(request(u"cfgget"_s, {{u"name"_s, u"reader"_s}})["value"_L1].toString(), u"auto"_s);
        for (auto it = requests().begin(); it != requests().end(); ++it) {
            const bool general = it.key() == "ping"_L1 || it.key() == "subscribe"_L1 || it.key() == "cfgget"_L1;
            const QJsonObject r = request(it.key(), it->required);
            QVERIFY2(code(r) == (general ? "ok"_L1 : "no_reader"_L1), qPrintable(it.key()));
            QVERIFY(!r.contains("echo"_L1));
        }
        // Found by the next command
        m_module = Wirings[1].make();
        ntag();
        QCOMPARE(code(request(u"select"_s)), u"ok"_s);
    }

    // --- Arguments -----------------------------------------------------

    void arguments_data()
    {
        QTest::addColumn<QString>("cmd");
        QTest::addColumn<QJsonObject>("args");
        QTest::addColumn<QString>("expected");
        const QString invalid = u"invalid_argument"_s, missing = u"missing_argument"_s;
        int row = 0; // long arguments look alike
        const auto add = [&row](const QString &name, const QString &cmd, const QJsonObject &args, const QString &expected) {
            QTest::addRow("%s: %s #%d", qPrintable(cmd), qPrintable(name), row++) << cmd << args << expected;
        };
        for (auto it = requests().begin(); it != requests().end(); ++it) {
            const QString &cmd = it.key();
            const Request &q = it.value();
            const QJsonObject all = merged(q.required, q.optional);
            add(u"complete"_s, cmd, q.required, q.onEmptyReader);
            if (!q.optional.isEmpty() && !q.optional.contains("block0"_L1))
                add(u"with all options"_s, cmd, all, q.onEmptyReader);
            // Options of every command
            for (const QJsonValue &v : QJsonArray{1, -1, u"0"_s, true, 0.5})
                add(u"reader "_s + QString::fromUtf8(QJsonDocument(QJsonArray{v}).toJson(QJsonDocument::Compact)), cmd,
                    merged(q.required, {{u"reader"_s, v}}), invalid);
            for (const QJsonValue &v : QJsonArray{99, 60001, -100, u"100"_s, true, 100.5})
                add(u"timeout "_s + QString::fromUtf8(QJsonDocument(QJsonArray{v}).toJson(QJsonDocument::Compact)), cmd,
                    merged(q.required, {{u"timeout"_s, v}}), invalid);
            add(u"reader 0, shortest timeout"_s, cmd, merged(q.required, {{u"reader"_s, 0}, {u"timeout"_s, 100}}), q.onEmptyReader);
            for (auto k = q.required.begin(); k != q.required.end(); ++k) {
                QJsonObject args = q.required;
                args.remove(k.key());
                add(u"no "_s + k.key(), cmd, args, missing);
                args.insert(k.key(), QJsonValue::Null);
                add(k.key() + u" null"_s, cmd, args, k.key() == "uid"_L1 ? invalid : missing);
            }
            // Any other JSON type
            for (auto k = all.begin(); k != all.end(); ++k) {
                for (const QJsonValue &v : QJsonArray{5, 1.5, true, u"x"_s, u""_s, QJsonArray{}, QJsonObject{}}) {
                    if (v.type() == k.value().type() && v != "x"_L1 && v != ""_L1 && v != 1.5)
                        continue;
                    add(k.key() + u" "_s + QString::fromUtf8(QJsonDocument(QJsonArray{v}).toJson(QJsonDocument::Compact)), cmd,
                        merged(cmd == "ntagread"_L1 && k.key() != "uid"_L1 && k.key() != "pwd"_L1 ? all : q.required, {{k.key(), v}}),
                        cmd == "cfgset"_L1 && k.key() == "value"_L1 && v == "x"_L1 ? u"not_supported"_s : invalid); // a chip "x"
                }
            }
        }

        const auto more = [&](const QString &cmd, const QJsonObject &args, const QString &expected) {
            add(QString::fromUtf8(QJsonDocument(args).toJson(QJsonDocument::Compact)).left(60), cmd,
                merged(requests()[cmd].required, args), expected);
        };
        for (const QString &uid : {u"DEADBEE"_s, u"DEADBEEF1"_s, u"DEADBEEG"_s, u"DEADBEEF11"_s, u"DE:AD:BE:EF"_s})
            for (const QString &cmd : {u"scan"_s, u"ntagread"_s, u"ntagwrite"_s, u"ntagprotect"_s, u"ntagunprotect"_s, u"ntaglock"_s,
                                       u"mfcread"_s, u"mfcwrite"_s, u"mfcwprobe"_s, u"i15xfer"_s})
                more(cmd, {{u"uid"_s, uid}}, invalid);
        for (const QString &pwd : {u"1122334"_s, u"1122334455"_s, u"1122334G"_s})
            for (const QString &cmd : {u"ntagread"_s, u"ntagwrite"_s, u"ntagprotect"_s, u"ntagunprotect"_s, u"ntaglock"_s})
                more(cmd, {{u"pwd"_s, pwd}}, invalid);
        more(u"scan"_s, {{u"keys"_s, QString(12 * 16, u'A')}}, u"no_tag"_s);
        more(u"scan"_s, {{u"keys"_s, QString(12 * 17, u'A')}}, invalid);
        more(u"scan"_s, {{u"keys"_s, QString(13, u'A')}}, invalid);
        more(u"scan"_s, {{u"keys"_s, QString(12, u'G')}}, invalid);
        more(u"ntagread"_s, {{u"page"_s, 4}}, missing);
        more(u"ntagread"_s, {{u"count"_s, 4}}, missing);
        more(u"ntagread"_s, {{u"page"_s, 4}, {u"count"_s, 75}}, u"no_tag"_s);
        more(u"ntagread"_s, {{u"page"_s, 4}, {u"count"_s, 76}}, invalid);
        more(u"ntagread"_s, {{u"page"_s, 4}, {u"count"_s, 0}}, invalid);
        more(u"ntagread"_s, {{u"page"_s, 3}, {u"count"_s, 1}}, invalid);
        more(u"ntagread"_s, {{u"page"_s, 260}, {u"count"_s, 1}}, invalid);
        more(u"ntagwrite"_s, {{u"page"_s, 3}}, u"no_tag"_s);
        more(u"ntagwrite"_s, {{u"page"_s, 2}}, invalid);
        more(u"ntagwrite"_s, {{u"page"_s, 256}}, invalid);
        for (const QString &data : {u"0102030"_s, u"010203"_s, u"0102030405"_s, u"0102030G"_s})
            more(u"ntagwrite"_s, {{u"data"_s, data}}, invalid);
        more(u"ntagwrite"_s, {{u"data"_s, u"0102030405060708"_s}, {u"end"_s, 5}}, u"no_tag"_s);
        more(u"ntagwrite"_s, {{u"data"_s, u"0102030405060708"_s}, {u"end"_s, 4}}, invalid);
        more(u"ntagwrite"_s, {{u"end"_s, 256}}, invalid);
        more(u"ntagprotect"_s, {{u"auth0"_s, 255}}, u"no_tag"_s);
        more(u"ntagprotect"_s, {{u"auth0"_s, 256}}, invalid);
        more(u"ntagprotect"_s, {{u"auth0"_s, -1}}, invalid);
        more(u"ntagprotect"_s, {{u"newpwd"_s, u"112233"_s}}, invalid);
        more(u"ntagprotect"_s, {{u"pack"_s, u"AABBCC"_s}}, invalid);
        for (const QString &cmd : {u"mfcread"_s, u"mfcwrite"_s, u"mfcwprobe"_s}) {
            more(cmd, {{u"block"_s, 256}}, invalid);
            more(cmd, {{u"block"_s, -1}}, invalid);
            more(cmd, {{u"key"_s, u"FFFFFFFFFF"_s}}, invalid);
            more(cmd, {{u"key"_s, u"FFFFFFFFFFFG"_s}}, invalid);
        }
        more(u"mfcread"_s, {{u"count"_s, 18}}, u"no_tag"_s);
        more(u"mfcread"_s, {{u"count"_s, 19}}, invalid);
        more(u"mfcread"_s, {{u"count"_s, 0}}, invalid);
        more(u"mfcwrite"_s, {{u"data"_s, QString(30, u'0')}}, invalid);
        more(u"mfcwrite"_s, {{u"data"_s, QString(33, u'0')}}, invalid);
        more(u"mfcwrite"_s, {{u"data"_s, QString(32, u'G')}}, invalid);
        more(u"mfcwrite"_s, {{u"data"_s, QString(64, u'0')}, {u"end"_s, 5}}, u"no_tag"_s);
        more(u"mfcwrite"_s, {{u"data"_s, QString(64, u'0')}, {u"end"_s, 4}}, invalid);
        const QString block0 = u"3A1C6DAEE50804006263646566676869"_s;
        more(u"mfcwrite"_s, {{u"block"_s, 0}, {u"data"_s, block0}}, invalid);
        more(u"mfcwrite"_s, {{u"block"_s, 0}, {u"data"_s, block0}, {u"block0"_s, false}}, invalid);
        more(u"mfcwrite"_s, {{u"block"_s, 0}, {u"data"_s, block0}, {u"block0"_s, true}}, u"no_tag"_s);
        more(u"mfcwrite"_s, {{u"block"_s, 0}, {u"data"_s, block0 + QString(32, u'0')}, {u"block0"_s, true}}, invalid);
        const auto badBlock0 = [&](const char *name, int at, const QString &value) {
            QString data = block0;
            add(QString::fromLatin1(name), u"mfcwrite"_s,
                merged(requests()[u"mfcwrite"_s].required, {{u"block"_s, 0}, {u"data"_s, data.replace(at, 2, value)}, {u"block0"_s, true}}),
                invalid);
        };
        badBlock0("block 0 with a wrong BCC", 8, u"E4"_s);
        badBlock0("block 0 with the SAK of an NTAG", 10, u"00"_s);
        badBlock0("block 0 with the ATQA of a 7-byte UID", 12, u"44"_s);
        // Access bits of a trailer: only consistent ones
        const auto trailer = [&](const QString &access, const QString &expected) {
            add(u"access bits "_s + access, u"mfcwrite"_s,
                merged(requests()[u"mfcwrite"_s].required,
                       {{u"block"_s, 7}, {u"data"_s, u"FFFFFFFFFFFF"_s + access + u"69FFFFFFFFFFFF"_s}}),
                expected);
        };
        trailer(u"FF0780"_s, u"no_tag"_s);
        trailer(u"787788"_s, u"no_tag"_s);
        trailer(u"FF0781"_s, invalid);
        trailer(u"000000"_s, invalid);
        trailer(u"FE0780"_s, invalid);
        more(u"raw"_s, {{u"data"_s, QString(124, u'0')}}, u"ok"_s);
        more(u"raw"_s, {{u"data"_s, QString(126, u'0')}}, invalid);
        more(u"raw"_s, {{u"data"_s, u"5"_s}}, invalid);
        more(u"raw"_s, {{u"bits"_s, 8}}, invalid);
        more(u"raw"_s, {{u"bits"_s, -1}}, invalid);
        more(u"raw"_s, {{u"bits"_s, 7}, {u"crc"_s, true}}, invalid);
        more(u"raw"_s, {{u"wupa"_s, true}, {u"timeout"_s, 100}}, u"no_tag"_s);
        more(u"cfgget"_s, {{u"name"_s, u"readers"_s}}, invalid);
        more(u"i15xfer"_s, {{u"data"_s, QString(106, u'2')}}, u"not_supported"_s);
        more(u"i15xfer"_s, {{u"data"_s, QString(108, u'2')}}, invalid);
        for (const QString &data : {u"00"_s, u"010000"_s, u"02"_s, u"A2"_s, u"2"_s})
            more(u"i15xfer"_s, {{u"data"_s, data}}, invalid);
        more(u"i15xfer"_s, {{u"data"_s, u"2005"_s}, {u"flags"_s, 64}}, u"not_supported"_s);
        more(u"i15xfer"_s, {{u"data"_s, u"2005"_s}, {u"flags"_s, 32}}, invalid);
        more(u"i15xfer"_s, {{u"flags"_s, 64}}, invalid); // it writes
        add(u"reading without uid"_s, u"i15xfer"_s, {{u"data"_s, u"2005"_s}}, u"not_supported"_s);
    }
    void arguments()
    {
        QFETCH(QString, cmd);
        QFETCH(QJsonObject, args);
        QFETCH(QString, expected);
        const int frames = rc()->bus.chip.frames;
        if (!args.contains("timeout"_L1) && expected == "no_tag"_L1)
            args.insert(u"timeout"_s, 100);
        const QJsonObject r = request(cmd, args);
        QCOMPARE(code(r), expected);
        QVERIFY(!r.contains("echo"_L1));
        if (expected != "invalid_argument"_L1 && expected != "missing_argument"_L1)
            return;
        QVERIFY(!r["message"_L1].toString().isEmpty());
        QCOMPARE(rc()->bus.chip.frames, frames); // refused before the tag is asked
    }

    void events_data()
    {
        QTest::addColumn<QByteArray>("list");
        QTest::addColumn<bool>("on");
        QTest::newRow("progress") << QByteArray(R"(["progress"])") << true;
        QTest::newRow("with unknown ones") << QByteArray(R"( [ "tag" , {"a":["x"]}, 5, "progress" ] )") << true;
        QTest::newRow("unknown only") << QByteArray(R"(["tag","log"])") << false;
        QTest::newRow("none") << QByteArray("[]") << false;
    }
    void events()
    {
        QFETCH(QByteArray, list);
        QFETCH(bool, on);
        classic();
        const QJsonObject r = reply(R"({"cmd":"subscribe","events":)" + list + '}');
        QCOMPARE(code(r), u"ok"_s);
        QCOMPARE(r["events"_L1].toArray(), on ? QJsonArray{u"progress"_s} : QJsonArray());
        QCOMPARE(code(request(u"mfcread"_s, {{u"block"_s, 4}, {u"count"_s, 8}, {u"key"_s, QString(12, u'F')}})), u"ok"_s);
        QCOMPARE(m_events.size(), on ? 2 : 0);
        for (int i = 0; i < m_events.size(); i++)
            QCOMPARE(m_events[i], (QJsonObject{{u"status"_s, u"event"_s}, {u"event"_s, u"progress"_s}, {u"cmd"_s, u"mfcread"_s},
                                               {u"id"_s, m_id}, {u"done"_s, i + 1}, {u"total"_s, 2}}));
    }

    // --- Reader setting ------------------------------------------------

    void settings_data()
    {
        QTest::addColumn<QString>("value");
        QTest::addColumn<QString>("expected"); // code, or the setting as applied
        const QString invalid = u"invalid_argument"_s, none = u"no_reader"_s, not_ = u"not_supported"_s;
        const auto add = [](const char *value, const QString &expected) { QTest::newRow(value) << QString::fromLatin1(value) << expected; };
        const QString fitted = u"mfrc522,spi,ss=17,rst=20"_s;
        add("auto", fitted);
        add("mfrc522,spi", fitted);
        add("mfrc522,spi,ss=17,rst=-1", u"mfrc522,spi,ss=17,rst=-1"_s);
        add("mfrc522,i2c", none);
        add("mfrc522,spi,ss=13", none);
        for (const char *bad : {"", ",", "mfrc522", "mfrc522,uart", "mfrc522,spi,ss", "mfrc522,spi,ss=", "mfrc522,spi,ss=a",
                                "mfrc522,spi,ss=17a", "mfrc522,spi,ss=30", "mfrc522,spi,ss=-1", "mfrc522,spi,ss=20,rst=20",
                                "mfrc522,spi,rst=-2", "mfrc522,spi,ss=18", "mfrc522,spi,rst=16", "mfrc522,spi,rst=19",
                                "mfrc522,spi,sda=4,scl=5", "mfrc522,spi,addr=40", "mfrc522,spi,foo=1", "mfrc522,spi,busy=21",
                                "mfrc522,spi,irq=21", "mfrc522,i2c,ss=17", "mfrc522,i2c,sda=4", "mfrc522,i2c,sda=5,scl=4",
                                "mfrc522,i2c,sda=4,scl=7", "mfrc522,i2c,addr=7", "mfrc522,i2c,addr=120", "mfrc522,i2c,sda=4,scl=5,rst=4",
                                "pn532,i2c,addr=37", "clrc663,i2c,addr=39", "clrc663,i2c,addr=44", "pn5180,i2c,busy=21",
                                "pn5180,spi", "pn5180,spi,busy=21,rst=-1", "pn5180,spi,busy=17", "pn5180,spi,busy=20",
                                "pn5180,spi,busy=16", "pn7150,spi,irq=21,rst=20", "pn7150,i2c,irq=21", "pn7150,i2c,rst=20",
                                "pn7160,i2c,irq=20,rst=20", "pn7160,i2c,sda=4,scl=5,irq=4,rst=20", "pn7160,spi,irq=17,rst=20",
                                "pn7160,i2c,addr=44,irq=21,rst=20", "st25r3916,spi,rst=20", "st25r3916,i2c,addr=81",
                                "st25r3916,spi,irq=17", "st25r3916,i2c,sda=4,scl=5,irq=5"})
            add(bad, invalid);
        for (const char *other : {"rc632,spi", "MFRC522,spi", "autos"})
            add(other, not_);
        for (const char *absent : {"pn532,i2c", "clrc663,i2c,addr=40", "pn5180,spi,ss=13,busy=21", "pn7150,i2c,irq=21,rst=22",
                                   "pn7160,spi,ss=13,irq=21,rst=22", "st25r3916,i2c,irq=21"})
            add(absent, none);
    }
    void settings()
    {
        QFETCH(QString, value);
        QFETCH(QString, expected);
        const QJsonObject r = request(u"cfgset"_s, {{u"name"_s, u"reader"_s}, {u"value"_s, value}});
        const QJsonObject now = request(u"cfgget"_s, {{u"name"_s, u"reader"_s}});
        QCOMPARE(code(now), u"ok"_s);
        if (expected.contains(u',')) {
            QCOMPARE(code(r), u"ok"_s);
            QCOMPARE(keys(r), (QStringList{u"name"_s, u"value"_s}));
            QCOMPARE(r["value"_L1].toString(), expected);
            QCOMPARE(now, r);
            return;
        }
        QCOMPARE(code(r), expected);
        if (expected != "no_reader"_L1) { // refused: the reader stays
            QCOMPARE(now["value"_L1].toString(), u"mfrc522,spi,ss=17,rst=20"_s);
            ntag();
            QCOMPARE(code(request(u"select"_s)), u"ok"_s);
            return;
        }
        QVERIFY(now["value"_L1].toString().startsWith(value.section(u',', 0, 1))); // sent last
        QCOMPARE(code(request(u"select"_s)), u"no_reader"_s);
        QCOMPARE(code(request(u"cfgset"_s, {{u"name"_s, u"reader"_s}, {u"value"_s, u"auto"_s}})), u"ok"_s);
    }

    // Limits of the data sheets, see fakewires.h
    void spiClockLimits()
    {
        QVERIFY(hears<fake::Pn532Spi>(1000000));
        QVERIFY(hears<fake::Pn532Spi>(5000000));
        QVERIFY(!hears<fake::Pn532Spi>(5000001));
        QVERIFY(hears<fake::Pn71xxSpi>(4000000));
        QVERIFY(hears<fake::Pn71xxSpi>(7042253));
        QVERIFY(!hears<fake::Pn71xxSpi>(7042254));
    }

    // Long wires: fast mode gets no answer
    void pn532OnSlowWires()
    {
        start(Wirings[3]);
        std::static_pointer_cast<fake::Pn532I2c>(m_module.wires)->maxHz = 100000;
        QCOMPARE(code(request(u"cfgset"_s, {{u"name"_s, u"reader"_s}, {u"value"_s, u"pn532,i2c"_s}})), u"ok"_s);
        ntag();
        QCOMPARE(code(request(u"select"_s)), u"ok"_s);
    }

    // --- Tags through every bus class ----------------------------------

    void ntagOnEveryBus_data() { wirings(); }
    void ntagOnEveryBus()
    {
        startRow();
        if (QTest::currentTestFailed())
            return;
        const auto tag = ntag();
        const QJsonObject found = request(u"select"_s);
        QCOMPARE(code(found), u"ok"_s);
        QCOMPARE(found["uid"_L1].toString(), NtagUid);
        QCOMPARE(found["atqa"_L1].toString(), u"0044"_s);
        QCOMPARE(found["sak"_L1].toString(), u"00"_s);
        QCOMPARE(found["type"_L1].toString(), u"ULTRALIGHT_NTAG"_s);
        QCOMPARE(found["getver"_L1].toString(), u"0004040201001103"_s);
        const bool anyFrame = sendsAnyFrame();
        QCOMPARE(found.contains("magic"_L1), anyFrame);
        const QString onlyThere = anyFrame ? u"ok"_s : u"not_supported"_s;
        QCOMPARE(code(request(u"raw"_s, {{u"data"_s, u"52"_s}, {u"bits"_s, 7}})), onlyThere);
        QCOMPARE(code(request(u"raw"_s, {{u"data"_s, u"3000"_s}})), onlyThere);
        const QJsonObject whole = request(u"raw"_s, {{u"data"_s, u"3000"_s}, {u"crc"_s, true}, {u"wupa"_s, true}});
        QCOMPARE(code(whole), u"ok"_s);
        QCOMPARE(whole["uid"_L1].toString(), NtagUid);
        QCOMPARE(whole["data"_L1].toString().size(), 36);

        // The whole user memory, last part first
        constexpr int First = 4, Last = 129, Part = 24;
        Bytes content(size_t(Last - First + 1) * 4);
        for (size_t i = 0; i < content.size(); i++)
            content[i] = uint8_t(i * 7 + i / 256 + 1);
        for (int from = First + (Last - First) / Part * Part; from >= First; from -= Part) {
            const int pages = std::min(Part, Last - from + 1);
            const QJsonObject r = request(u"ntagwrite"_s, {{u"uid"_s, NtagUid.toLower()}, {u"page"_s, from}, {u"end"_s, Last},
                                                           {u"data"_s, hex(content, size_t(from - First) * 4, size_t(pages) * 4)}});
            QCOMPARE(code(r), u"ok"_s);
            QCOMPARE(keys(r), (QStringList{u"bytes"_s, u"model"_s, u"type"_s, u"uid"_s}));
            QCOMPARE(r["bytes"_L1].toInt(), pages * 4);
            QCOMPARE(r["model"_L1].toString(), u"NTAG215"_s);
        }
        QCOMPARE(hex(tag->pages, First * 4, content.size()), hex(content));
        QString read;
        for (int from = First; from <= Last; from += 75) {
            const QJsonObject r = request(u"ntagread"_s, {{u"page"_s, from}, {u"count"_s, std::min(75, Last - from + 1)}});
            QCOMPARE(code(r), u"ok"_s);
            QCOMPARE(keys(r), (QStringList{u"access"_s, u"auth0"_s, u"cc"_s, u"data"_s, u"lock"_s, u"model"_s, u"page"_s,
                                           u"pages"_s, u"type"_s, u"uid"_s}));
            QCOMPARE(r["pages"_L1].toInt(), 135);
            QCOMPARE(r["cc"_L1].toString(), u"E1103E00"_s);
            QCOMPARE(r["lock"_L1].toString(), u"0000000000"_s);
            QCOMPARE(r["auth0"_L1].toInt(), 255);
            read += r["data"_L1].toString();
        }
        QCOMPARE(read, hex(content));

        // Password on, needed, off
        const QJsonObject pwd{{u"uid"_s, NtagUid}, {u"pwd"_s, u"11223344"_s}};
        const QJsonObject page{{u"uid"_s, NtagUid}, {u"page"_s, 10}, {u"data"_s, u"DEADBEEF"_s}};
        QCOMPARE(code(request(u"ntagprotect"_s, {{u"uid"_s, NtagUid}, {u"newpwd"_s, u"11223344"_s}, {u"pack"_s, u"AABB"_s}, {u"auth0"_s, 2}})),
                 u"ok"_s);
        const Bytes before = tag->pages;
        const QJsonObject refused = request(u"ntagwrite"_s, page);
        QCOMPARE(code(refused), u"write_failed"_s);
        QCOMPARE(refused["page"_L1].toInt(), 10);
        QCOMPARE(code(request(u"ntagwrite"_s, merged(page, {{u"pwd"_s, u"11223345"_s}}))), u"auth_failed"_s);
        QVERIFY(tag->pages == before);
        QCOMPARE(code(request(u"ntagwrite"_s, merged(page, pwd))), u"ok"_s);
        QCOMPARE(hex(tag->pages, 40, 4), u"DEADBEEF"_s);
        QCOMPARE(code(request(u"ntagunprotect"_s, pwd)), u"ok"_s);
        QCOMPARE(code(request(u"ntagwrite"_s, page)), u"ok"_s);
    }

    void classicOnEveryBus_data() { wirings(); }
    void classicOnEveryBus()
    {
        startRow();
        if (QTest::currentTestFailed())
            return;
        const auto tag = classic();
        const QString factory(12, u'F'), keyA = u"A1B2C3D4E5F6"_s, keyB = u"010203040506"_s;
        const bool anyFrame = sendsAnyFrame();
        const QJsonObject probe = request(u"mfcwprobe"_s, {{u"block"_s, 8}, {u"key"_s, factory}});
        QCOMPARE(code(probe), anyFrame ? u"ok"_s : u"not_supported"_s);
        QCOMPARE(probe["writable"_L1].toBool(), anyFrame);
        QCOMPARE(tag->dataWrites, 0);
        QString data;
        for (int i = 0; i < 48; i++)
            data += u"%1"_s.arg(i * 5 + 1, 2, 16, u'0').toUpper();
        data += keyA + u"FF078069"_s + keyB;
        // The longest line: a whole sector
        QJsonObject r = request(u"mfcwrite"_s, {{u"uid"_s, MfcUid}, {u"block"_s, 8}, {u"key"_s, factory}, {u"data"_s, data}});
        QCOMPARE(code(r), u"ok"_s);
        QCOMPARE(keys(r), (QStringList{u"bytes"_s, u"type"_s, u"uid"_s}));
        QCOMPARE(r["bytes"_L1].toInt(), 64);
        QCOMPARE(hex(tag->blocks, 8 * 16, 64), data);

        const QJsonObject read{{u"block"_s, 8}, {u"count"_s, 4}, {u"key"_s, keyA}};
        r = request(u"mfcread"_s, read);
        QCOMPARE(code(r), u"ok"_s);
        QCOMPARE(keys(r), (QStringList{u"block"_s, u"data"_s, u"type"_s, u"uid"_s}));
        QCOMPARE(r["type"_L1].toString(), u"MIFARE_1K"_s);
        QString expected = data;
        QCOMPARE(r["data"_L1].toString(), expected.replace(96, 12, QString(12, u'0'))); // key A stays hidden
        QCOMPARE(code(request(u"mfcread"_s, merged(read, {{u"key"_s, keyB}, {u"keyb"_s, true}}))), u"ok"_s);
        r = request(u"mfcread"_s, merged(read, {{u"key"_s, factory}}));
        QCOMPARE(code(r), u"auth_failed"_s);
        QCOMPARE(r["block"_L1].toInt(), 8);
        const Bytes before = tag->blocks;
        r = request(u"mfcwrite"_s, {{u"uid"_s, MfcUid}, {u"block"_s, 8}, {u"key"_s, factory}, {u"data"_s, QString(32, u'0')}});
        QCOMPARE(code(r), u"auth_failed"_s);
        QVERIFY(tag->blocks == before);
    }

    void nfcVOnEveryBus_data() { wirings(true); }
    void nfcVOnEveryBus()
    {
        startRow();
        if (QTest::currentTestFailed())
            return;
        const auto tag = std::make_shared<fake::TagV>(Bytes{0xE0, 0x04, 0x01, 0x08, 0x66, 0x2F, 0x6F, 0xBC}, fake::TagV::Kind::Slix2, 80);
        m_module.putV(tag);
        QJsonObject r = request(u"i15inv"_s);
        QCOMPARE(code(r), u"ok"_s);
        QCOMPARE(r["tags"_L1].toArray(), (QJsonArray{QJsonObject{{u"uid"_s, VUid}, {u"dsfid"_s, u"00"_s}}}));
        for (int block = 0; block < 79; block += 13) {
            const Bytes content{uint8_t(block), 0xCA, 0xFE, uint8_t(~block)};
            r = request(u"i15xfer"_s, {{u"uid"_s, VUid}, {u"data"_s, u"21"_s + hex({uint8_t(block)}) + hex(content)}});
            QCOMPARE(code(r), u"ok"_s);
            QCOMPARE(keys(r), (QStringList{u"data"_s, u"uid"_s}));
            QVERIFY(tag->blocks[size_t(block)] == content);
        }
        // All of it, up to 252 bytes
        QString all, expected;
        for (int from = 0; from < 79; from += 63) {
            r = request(u"i15xfer"_s, {{u"uid"_s, VUid}, {u"data"_s, u"23"_s + hex({uint8_t(from), uint8_t(std::min(63, 79 - from) - 1)})}});
            QCOMPARE(code(r), u"ok"_s);
            all += r["data"_L1].toString();
        }
        for (int i = 0; i < 79; i++)
            expected += hex(tag->blocks[size_t(i)]);
        QCOMPARE(all, expected);
        r = request(u"i15xfer"_s, {{u"uid"_s, VUid}, {u"data"_s, u"23003F"_s}}); // 256 bytes
        QCOMPARE(code(r), u"read_failed"_s);
        r = request(u"i15xfer"_s, {{u"uid"_s, VUid}, {u"data"_s, u"21F0CAFE0001"_s}}); // no such block
        QCOMPARE(code(r), u"tag_error"_s);
        QCOMPARE(r["tagcode"_L1].toString(), u"0F"_s);
        QCOMPARE(r["uid"_L1].toString(), VUid);
        r = request(u"i15xfer"_s, {{u"uid"_s, u"E0040108662F6FBD"_s}, {u"data"_s, u"2105CAFE0001"_s}, {u"timeout"_s, 100}});
        QCOMPARE(code(r), u"tag_mismatch"_s);
        QCOMPARE(tag->writes, 8);
        // Back to ISO 14443-A
        ntag();
        QCOMPARE(code(request(u"select"_s)), u"ok"_s);
    }

    // --- Tag commands --------------------------------------------------

    void selectFindsMagic()
    {
        classic(true);
        QJsonObject r = request(u"select"_s);
        QCOMPARE(keys(r), (QStringList{u"atqa"_s, u"magic"_s, u"sak"_s, u"type"_s, u"uid"_s}));
        QCOMPARE(r["magic"_L1].toArray(), QJsonArray{u"gen2"_s});
        const auto plain = classic();
        const Bytes before = plain->blocks;
        r = request(u"select"_s);
        QCOMPARE(r["magic"_L1].toArray(), QJsonArray());
        QVERIFY(plain->blocks == before);
        ntag()->signature = Bytes(32, 0x5A);
        r = request(u"select"_s);
        QCOMPARE(r["sig"_L1].toString(), QString(64, u'5').replace(QRegularExpression(u"(.)."_s), u"\\1A"_s));
    }

    // Key B is readable: only A works
    void magicDespiteALostLogin()
    {
        struct Deaf : fake::Mfc1k
        {
            using Mfc1k::Mfc1k;
            bool auth(const Bytes &data) override
            {
                if (data[0] == 0x60 && logins++ != lost)
                    return Mfc1k::auth(data);
                toIdle();
                return false;
            }
            int logins = 0, lost = 0;
        };
        for (int lost = 0; lost < 3; lost++) {
            const auto tag = std::make_shared<Deaf>(Bytes{0xDE, 0xAD, 0xBE, 0xEF}, true);
            tag->lost = lost;
            m_module.put(tag);
            QCOMPARE(request(u"select"_s)["magic"_L1].toArray(), QJsonArray{u"gen2"_s});
        }
    }

    void magicKinds_data()
    {
        QTest::addColumn<int>("doors"); // 40h, then 43h answered
        QTest::addColumn<QStringList>("probes");
        QTest::addColumn<QString>("ats");
        QTest::addColumn<QStringList>("magic");
        const QString none, gen2Ats = u"0978009102DABC1910"_s, otherAts = u"067577810280"_s;
        QTest::newRow("none") << 0 << QStringList() << none << QStringList();
        QTest::newRow("another ATS") << 0 << QStringList() << otherAts << QStringList();
        QTest::newRow("gen1a") << 2 << QStringList() << none << QStringList{u"gen1a"_s};
        QTest::newRow("gen1b") << 1 << QStringList() << none << QStringList{u"gen1b"_s};
        QTest::newRow("gen2 by its ATS") << 0 << QStringList() << gen2Ats << QStringList{u"gen2"_s};
        for (const QString &one : {u"gen4gtu"_s, u"fuid"_s, u"gen3"_s, u"gdm"_s})
            QTest::newRow(qPrintable(one)) << 0 << QStringList{one} << none << QStringList{one};
        QTest::newRow("uscuid without the door") << 0 << QStringList{u"uscuid"_s} << none << QStringList();
        QTest::newRow("uscuid") << 2 << QStringList{u"uscuid"_s} << none << QStringList{u"gen1a"_s, u"uscuid"_s};
        // Each probe starts with a tag not selected
        const QStringList all{u"uscuid"_s, u"gen4gtu"_s, u"fuid"_s, u"gen3"_s, u"gdm"_s};
        QTest::newRow("all") << 2 << all << gen2Ats << QStringList{u"gen1a"_s} + all + QStringList{u"gen2"_s};
    }
    void magicKinds()
    {
        QFETCH(int, doors);
        QFETCH(QStringList, probes);
        QFETCH(QString, ats);
        QFETCH(QStringList, magic);
        const Bytes uid = probes.contains(u"fuid"_s) ? Bytes{0xAA, 0x55, 0xC3, 0x96} : Bytes{0xDE, 0xAD, 0xBE, 0xEF};
        const auto tag = std::make_shared<OddTag<checks::BackdoorTag>>(uid);
        tag->doors = doors;
        const Bytes data = fake::withCrc(Bytes(16, 0x5A));
        if (probes.contains(u"uscuid"_s))
            tag->unselected[fake::withCrc({0xE0, 0x00})] = data;
        if (probes.contains(u"gen4gtu"_s))
            tag->answers[fake::withCrc({0xCF, 0x00, 0x00, 0x00, 0x00, 0xCC})] = fake::withCrc({0x00, 0x06});
        if (probes.contains(u"gen3"_s))
            tag->answers[fake::withCrc({0x30, 0x00})] = data;
        if (probes.contains(u"gdm"_s))
            tag->answers[fake::withCrc({0x80, 0x00})] = {0x01, 0x20, 0x01, 0x45};
        if (!ats.isEmpty())
            tag->answers[fake::withCrc({0xE0, 0x50})] = fake::withCrc(bytes(ats));
        m_module.put(tag);
        const Bytes before = tag->blocks;
        const QJsonObject r = request(u"select"_s);
        QCOMPARE(code(r), u"ok"_s);
        QCOMPARE(r["uid"_L1].toString(), hex(uid));
        QCOMPARE(r["magic"_L1].toArray(), QJsonArray::fromStringList(magic));
        QCOMPARE(r.contains("ats"_L1), !ats.isEmpty());
        QCOMPARE(r["ats"_L1].toString(), ats);
        QCOMPARE(tag->dataWrites, 0);
        QVERIFY(tag->blocks == before);
    }

    void magicNtag()
    {
        const auto tag = std::make_shared<OddTag<fake::Ntag>>(bytes(NtagUid), uint8_t(0x83), uint8_t(0x11));
        m_module.put(tag);
        QCOMPARE(request(u"select"_s)["magic"_L1].toArray(), QJsonArray());
        tag->answers[fake::withCrc({0x30, 0xF0})] = fake::withCrc(Bytes(16, 0x00));
        QCOMPARE(request(u"select"_s)["magic"_L1].toArray(), QJsonArray{u"ntag21x"_s});
        QCOMPARE(tag->writes, 0);
    }

    // Results overwrite the keys from sector 16
    void scan4K()
    {
        const auto tag = classic(false, 0x18);
        const Bytes known = bytes(u"A0A1A2A3A4A5"_s), secret{1, 1, 2, 3, 5, 8};
        QString keys(12, u'0');
        QStringList expected;
        for (int s = 1; s < 40; s++) {
            const Bytes own{uint8_t(s), 0xC1, 0xC2, 0xC3, 0xC4, uint8_t(0x80 + s)};
            if (s < 16) {
                tag->setKeyA(s, own);
                keys += hex(own);
            }
            expected << (s < 16 ? hex(own) : s == 32 ? hex(known) : s == 39 ? u"-"_s : QString(12, u'F'));
        }
        for (const auto &[sector, key] : {std::pair(32, known), std::pair(39, secret)}) {
            tag->setKeyA(sector, key);
            tag->setKeyB(sector, key);
        }
        const Bytes before = tag->blocks;
        const QJsonObject r = request(u"scan"_s, {{u"uid"_s, MfcUid}, {u"keys"_s, keys}});
        QCOMPARE(code(r), u"ok"_s);
        QCOMPARE(r["type"_L1].toString(), u"MIFARE_4K"_s);
        const QJsonArray sectors = r["sectors"_L1].toArray();
        QCOMPARE(sectors.size(), 39);
        for (int i = 0; i < 39; i++) {
            const bool fits = expected[i] != "-"_L1;
            QCOMPARE(sectors[i].toObject(), (QJsonObject{{u"s"_s, i + 1}, {u"key"_s, expected[i]}, {u"slot"_s, fits ? u"A"_s : u"-"_s},
                                                          {u"read"_s, fits}, {u"write"_s, fits}}));
        }
        QCOMPARE(tag->dataWrites, 38);
        QVERIFY(tag->blocks == before);
    }

    // Sector 32: 16 blocks, trailer 143
    void largeSectors()
    {
        const auto tag = classic(false, 0x18);
        const QString factory(12, u'F'), keyA = u"A1B2C3D4E5F6"_s, plain = u"00112233445566778899AABBCCDDEEFF"_s;
        const QString data = plain.repeated(3) + keyA + u"FF078069"_s + factory;
        const QJsonObject to{{u"uid"_s, MfcUid}, {u"key"_s, factory}};
        QJsonObject r = request(u"mfcwrite"_s, merged(to, {{u"block"_s, 143}, {u"data"_s, plain}}));
        QCOMPARE(code(r), u"invalid_argument"_s); // no access bits
        QCOMPARE(tag->writes, 0);
        QCOMPARE(code(request(u"mfcwrite"_s, merged(to, {{u"block"_s, 131}, {u"data"_s, plain}}))), u"ok"_s);
        r = request(u"mfcwrite"_s, merged(to, {{u"block"_s, 140}, {u"data"_s, data}}));
        QCOMPARE(code(r), u"ok"_s);
        QCOMPARE(r["bytes"_L1].toInt(), 64);
        QCOMPARE(hex(tag->blocks, 131 * 16, 16), plain);
        QCOMPARE(hex(tag->blocks, 140 * 16, 64), data);
        QCOMPARE(code(request(u"mfcwrite"_s, merged(to, {{u"block"_s, 128}, {u"data"_s, plain}}))), u"auth_failed"_s);
        // From a sector of 4 into this one
        tag->setKeyA(31, bytes(keyA));
        r = request(u"mfcread"_s, {{u"block"_s, 126}, {u"count"_s, 18}, {u"key"_s, keyA}});
        QCOMPARE(code(r), u"ok"_s);
        QString expected = hex(tag->blocks, 126 * 16, 18 * 16);
        for (const int trailer : {127, 143})
            expected.replace((trailer - 126) * 32, 12, QString(12, u'0')); // key A stays hidden
        QCOMPARE(r["data"_L1].toString(), expected);
        const QJsonObject last{{u"block"_s, 255}, {u"key"_s, factory}};
        QCOMPARE(code(request(u"mfcread"_s, merged(last, {{u"count"_s, 1}}))), u"ok"_s);
        QCOMPARE(code(request(u"mfcread"_s, merged(last, {{u"count"_s, 2}}))), u"invalid_argument"_s);
    }

    void classicMini()
    {
        const auto tag = classic(false, 0x09);
        const QJsonObject key{{u"key"_s, QString(12, u'F')}};
        QCOMPARE(code(request(u"mfcread"_s, merged(key, {{u"block"_s, 19}, {u"count"_s, 1}}))), u"ok"_s);
        QCOMPARE(code(request(u"mfcread"_s, merged(key, {{u"block"_s, 19}, {u"count"_s, 2}}))), u"invalid_argument"_s);
        QCOMPARE(code(request(u"mfcwrite"_s, merged(requests()[u"mfcwrite"_s].required, {{u"block"_s, 20}}))), u"invalid_argument"_s);
        QCOMPARE(tag->writes, 0);
        const QJsonObject r = request(u"scan"_s, {{u"uid"_s, MfcUid}});
        QCOMPARE(r["type"_L1].toString(), u"MIFARE_MINI"_s);
        QCOMPARE(r["sectors"_L1].toArray().size(), 4);
        QCOMPARE(tag->dataWrites, 4);
    }

    void scan()
    {
        const auto tag = classic();
        const Bytes secret{1, 1, 2, 3, 5, 8};
        std::copy(secret.begin(), secret.end(), tag->blocks.begin() + 2 * 64 + 48);
        tag->setKeyB(2, secret);
        const Bytes before = tag->blocks;
        QCOMPARE(code(request(u"subscribe"_s, {{u"events"_s, QJsonArray{u"progress"_s}}})), u"ok"_s);
        QJsonObject r = request(u"scan"_s, {{u"uid"_s, MfcUid}});
        QCOMPARE(code(r), u"ok"_s);
        QCOMPARE(m_events.size(), 15);
        QCOMPARE(m_events.last()["done"_L1].toInt(), 15);
        QCOMPARE(keys(r), (QStringList{u"sectors"_s, u"type"_s, u"uid"_s}));
        QCOMPARE(r["sectors"_L1].toArray().size(), 15);
        QCOMPARE(r["sectors"_L1][0].toObject(), (QJsonObject{{u"s"_s, 1}, {u"key"_s, QString(12, u'F')}, {u"slot"_s, u"A"_s},
                                                              {u"read"_s, true}, {u"write"_s, true}}));
        QCOMPARE(r["sectors"_L1][1].toObject(), (QJsonObject{{u"s"_s, 2}, {u"key"_s, u"-"_s}, {u"slot"_s, u"-"_s},
                                                              {u"read"_s, false}, {u"write"_s, false}}));
        r = request(u"scan"_s, {{u"uid"_s, MfcUid}, {u"keys"_s, QString(24, u'0') + hex(secret)}});
        QCOMPARE(r["sectors"_L1][1]["key"_L1].toString(), hex(secret));
        QVERIFY(tag->blocks == before); // the same data written back
    }

    void refusedWithoutWriting_data()
    {
        QTest::addColumn<bool>("onNtag");
        QTest::addColumn<QString>("cmd");
        QTest::addColumn<QJsonObject>("args");
        QTest::addColumn<QString>("expected");
        const QString zeros(32, u'0');
        for (auto it = requests().begin(); it != requests().end(); ++it) {
            const bool ntags = it.key().startsWith("ntag"_L1), mfc = it.key().startsWith("mfc"_L1) || it.key() == "scan"_L1;
            if (!ntags && !mfc)
                continue;
            QTest::newRow(qPrintable(it.key() + u": other kind"_s)) << !ntags << it.key() << merged(it->required, {{u"uid"_s, ntags ? MfcUid : NtagUid}}) << u"wrong_tag"_s;
            QTest::newRow(qPrintable(it.key() + u": other uid"_s)) << ntags << it.key() << merged(it->required, {{u"uid"_s, u"01020304"_s}}) << u"tag_mismatch"_s;
        }
        const QString invalid = u"invalid_argument"_s;
        QTest::newRow("ntagwrite: configuration") << true << u"ntagwrite"_s << QJsonObject{{u"uid"_s, NtagUid}, {u"page"_s, 129}, {u"data"_s, zeros.left(16)}} << invalid;
        QTest::newRow("ntagwrite: end behind the tag") << true << u"ntagwrite"_s << QJsonObject{{u"uid"_s, NtagUid}, {u"page"_s, 4}, {u"end"_s, 130}, {u"data"_s, zeros.left(8)}} << invalid;
        QTest::newRow("ntagread: behind the tag") << true << u"ntagread"_s << QJsonObject{{u"page"_s, 129}, {u"count"_s, 2}} << invalid;
        QTest::newRow("ntagread: too much") << true << u"ntagread"_s << QJsonObject{} << u"not_supported"_s;
        const QJsonObject key{{u"uid"_s, MfcUid}, {u"key"_s, QString(12, u'F')}};
        QTest::newRow("mfcwrite: behind the tag") << false << u"mfcwrite"_s << merged(key, {{u"block"_s, 64}, {u"data"_s, zeros}}) << invalid;
        QTest::newRow("mfcwrite: end behind the tag") << false << u"mfcwrite"_s << merged(key, {{u"block"_s, 60}, {u"end"_s, 64}, {u"data"_s, zeros}}) << invalid;
        QTest::newRow("mfcread: behind the tag") << false << u"mfcread"_s << merged(key, {{u"block"_s, 63}, {u"count"_s, 2}}) << invalid;
        QTest::newRow("mfcwprobe: behind the tag") << false << u"mfcwprobe"_s << merged(key, {{u"block"_s, 255}}) << invalid;
    }
    void refusedWithoutWriting()
    {
        QFETCH(bool, onNtag);
        QFETCH(QString, cmd);
        QFETCH(QJsonObject, args);
        QFETCH(QString, expected);
        const auto n = onNtag ? ntag() : nullptr;
        const auto c = onNtag ? nullptr : classic(true);
        const Bytes before = n ? n->pages : c->blocks;
        const QJsonObject r = request(cmd, args);
        QCOMPARE(code(r), expected);
        if (expected == "wrong_tag"_L1 || expected == "tag_mismatch"_L1)
            QCOMPARE(r["uid"_L1].toString(), onNtag ? NtagUid : MfcUid);
        QVERIFY((n ? n->pages : c->blocks) == before);
        QCOMPARE(n ? n->writes : c->writes + c->dataWrites, 0);
    }

    void ntagModels_data()
    {
        QTest::addColumn<int>("cfg0");
        QTest::addColumn<int>("storage");
        QTest::addColumn<QString>("model");
        QTest::addColumn<QString>("lock"); // data sheet 8.5.2, 8.5.3
        QTest::newRow("NTAG213") << 0x29 << 0x0F << u"NTAG213"_s << u"FFFFFF0F3F"_s;
        QTest::newRow("NTAG215") << 0x83 << 0x11 << u"NTAG215"_s << u"FFFFFF000F"_s;
        QTest::newRow("NTAG216") << 0xE3 << 0x13 << u"NTAG216"_s << u"FFFFFF3F7F"_s;
        QTest::newRow("unknown storage size") << 0x29 << 0x0B << QString() << QString();
    }
    void ntagModels()
    {
        QFETCH(int, cfg0);
        QFETCH(int, storage);
        QFETCH(QString, model);
        QFETCH(QString, lock);
        const auto tag = ntag(uint8_t(cfg0), uint8_t(storage));
        QJsonObject r = request(u"ntagread"_s, {{u"page"_s, 4}, {u"count"_s, 1}});
        if (model.isEmpty()) {
            QCOMPARE(code(r), u"wrong_tag"_s);
            return;
        }
        QCOMPARE(r["model"_L1].toString(), model);
        QCOMPARE(r["pages"_L1].toInt(), cfg0 + 4);
        if (cfg0 == 0x29) // all of it fits one reply
            QCOMPARE(request(u"ntagread"_s)["data"_L1].toString().size(), 144 * 2);
        QCOMPARE(code(request(u"ntaglock"_s, {{u"uid"_s, NtagUid}})), u"ok"_s);
        r = request(u"ntagread"_s, {{u"page"_s, 4}, {u"count"_s, 1}});
        QCOMPARE(r["lock"_L1].toString(), lock);
        QCOMPARE(r["cc"_L1].toString(), u"E1103E0F"_s);
        QCOMPARE(r["access"_L1].toInt() & 0x40, 0x40);
        QCOMPARE(code(request(u"ntagprotect"_s, requests()[u"ntagprotect"_s].required)), u"locked"_s);
        for (const int page : {4, 16, cfg0 - 2}) {
            r = request(u"ntagwrite"_s, merged(requests()[u"ntagwrite"_s].required, {{u"page"_s, page}}));
            QCOMPARE(code(r), u"write_failed"_s);
            QCOMPARE(r["page"_L1].toInt(), page);
        }
        r = request(u"ntaglock"_s, {{u"uid"_s, NtagUid}});
        QCOMPARE(code(r), u"write_failed"_s);
        QCOMPARE(r["page"_L1].toInt(), 3);
    }

    void ntagLockResumes_data()
    {
        QTest::addColumn<int>("steps"); // done before it stopped
        QTest::newRow("CC") << 1;
        QTest::newRow("CC, dynamic lock bytes") << 2;
        QTest::newRow("CC, dynamic lock bytes, CFGLCK") << 3;
    }
    void ntagLockResumes()
    {
        QFETCH(int, steps);
        const auto tag = std::make_shared<fake::Ntag>(bytes(NtagUid), uint8_t(0x83), uint8_t(0x11));
        tag->pages[3 * 4 + 3] = 0x0F;
        if (steps > 1) {
            tag->pages[0x82 * 4] = 0xFF;
            tag->pages[0x82 * 4 + 2] = 0x0F;
        }
        if (steps > 2)
            tag->pages[0x84 * 4] |= 0x40;
        m_module.put(tag);
        QCOMPARE(code(request(u"ntaglock"_s, {{u"uid"_s, NtagUid}})), u"ok"_s);
        const QJsonObject r = request(u"ntagread"_s, {{u"page"_s, 4}, {u"count"_s, 1}});
        QCOMPARE(r["lock"_L1].toString(), u"FFFFFF000F"_s);
        QCOMPARE(r["cc"_L1].toString(), u"E1103E0F"_s);
        QCOMPARE(r["access"_L1].toInt() & 0x40, 0x40);
    }

    // CC bits can only be set
    void ntagWritesTheCc()
    {
        const auto tag = ntag();
        const QJsonObject r = request(u"ntagwrite"_s, {{u"uid"_s, NtagUid}, {u"page"_s, 3}, {u"data"_s, u"E1106D0001020304"_s}});
        QCOMPARE(code(r), u"ok"_s);
        QCOMPARE(r["bytes"_L1].toInt(), 8);
        QCOMPARE(hex(tag->pages, 12, 8), u"E1107F0001020304"_s);
    }

    void ntagAppliesThePasswordLate_data() { wirings(); }
    void ntagAppliesThePasswordLate()
    {
        startRow();
        if (QTest::currentTestFailed())
            return;
        const auto tag = ntag();
        tag->appliesLate = true;
        const QJsonObject page = requests()[u"ntagwrite"_s].required;
        QCOMPARE(code(request(u"ntagprotect"_s, requests()[u"ntagprotect"_s].required)), u"ok"_s);
        QCOMPARE(code(request(u"ntagwrite"_s, page)), u"write_failed"_s);
        QCOMPARE(code(request(u"ntagunprotect"_s, requests()[u"ntagunprotect"_s].required)), u"ok"_s);
        QCOMPARE(code(request(u"ntagwrite"_s, page)), u"ok"_s);
    }

    // --- Tags that leave or store nothing --------------------------------

    void tagFails_data()
    {
        QTest::addColumn<QString>("cmd");
        QTest::addColumn<QJsonObject>("args");
        QTest::addColumn<QString>("how"); // gone, mute, lost: at this frame
        QTest::addColumn<QString>("frame");
        QTest::addColumn<int>("bad"); // page or block not stored
        QTest::addColumn<QString>("expected");
        QTest::addColumn<int>("at"); // -1: not told
        const QString gone = u"gone"_s, mute = u"mute"_s, lost = u"lost"_s;
        const QString tagLost = u"tag_lost"_s, unread = u"read_failed"_s, unwritten = u"write_failed"_s, differs = u"verify_failed"_s;
        const auto add = [](const char *name, const QString &cmd, const QJsonObject &args, const QString &how, const QString &frame,
                            int bad, const QString &expected, int at) {
            QTest::addRow("%s: %s", qPrintable(cmd), name) << cmd << args << how << frame << bad << expected << at;
        };

        const QJsonObject three{{u"uid"_s, NtagUid}, {u"page"_s, 8}, {u"data"_s, u"0102030405060708090A0B0C"_s}};
        add("gone", u"ntagwrite"_s, three, gone, u"A209"_s, -1, tagLost, 9);
        add("refused", u"ntagwrite"_s, three, mute, u"A209"_s, -1, unwritten, 9);
        add("not stored", u"ntagwrite"_s, three, {}, {}, 9, differs, 9);
        add("CC not stored", u"ntagwrite"_s, {{u"uid"_s, NtagUid}, {u"page"_s, 3}, {u"data"_s, u"0000000F"_s}}, {}, {}, 3, differs, 3);
        add("gone before the read-back", u"ntagwrite"_s, three, gone, u"3008"_s, -1, tagLost, 8);
        add("no read-back", u"ntagwrite"_s, three, mute, u"3008"_s, -1, unread, 8);
        const QJsonObject range{{u"page"_s, 8}, {u"count"_s, 4}};
        add("gone", u"ntagread"_s, range, gone, u"3008"_s, -1, tagLost, -1);
        add("no answer", u"ntagread"_s, range, mute, u"3008"_s, -1, unread, -1);
        // NTAG215: AUTH0 131, PWD 133, PACK 134
        const QJsonObject protect = requests()[u"ntagprotect"_s].required;
        add("gone", u"ntagprotect"_s, protect, gone, u"A285"_s, -1, tagLost, 133);
        add("no effect", u"ntagprotect"_s, protect, {}, {}, 131, differs, -1);
        add("PACK not stored", u"ntagprotect"_s, protect, {}, {}, 134, differs, -1);
        add("gone", u"ntagunprotect"_s, {{u"uid"_s, NtagUid}, {u"pwd"_s, u"FFFFFFFF"_s}}, gone, u"A283"_s, -1, tagLost, 131);
        const QJsonObject uid{{u"uid"_s, NtagUid}};
        add("gone", u"ntaglock"_s, uid, gone, u"A202"_s, -1, tagLost, 2);
        add("refused", u"ntaglock"_s, uid, mute, u"A202"_s, -1, unwritten, 2);
        add("not stored", u"ntaglock"_s, uid, {}, {}, 2, differs, -1);
        add("last answer lost", u"ntaglock"_s, uid, lost, u"A202"_s, -1, u"ok"_s, -1);

        const QString plain = u"00112233445566778899AABBCCDDEEFF"_s;
        const QJsonObject key{{u"uid"_s, MfcUid}, {u"key"_s, QString(12, u'F')}};
        const QJsonObject sector = merged(key, {{u"block"_s, 4}, {u"data"_s, plain.repeated(3) + u"A1B2C3D4E5F6FF078069010203040506"_s}});
        add("gone", u"mfcwrite"_s, sector, gone, u"A005"_s, -1, tagLost, 5);
        add("gone before the trailer", u"mfcwrite"_s, sector, gone, u"A007"_s, -1, tagLost, 7);
        add("refused", u"mfcwrite"_s, sector, mute, u"A004"_s, -1, unwritten, 4);
        add("trailer refused", u"mfcwrite"_s, sector, mute, u"A007"_s, -1, unwritten, 7);
        add("not stored", u"mfcwrite"_s, sector, {}, {}, 5, differs, 5);
        add("no read-back", u"mfcwrite"_s, sector, mute, u"3005"_s, -1, differs, 5);
        const QJsonObject two = merged(key, {{u"block"_s, 4}, {u"count"_s, 2}});
        add("gone", u"mfcread"_s, two, gone, u"3005"_s, -1, tagLost, 5);
        add("no answer", u"mfcread"_s, two, mute, u"3005"_s, -1, unread, 5);
        add("no answer", u"mfcwprobe"_s, merged(key, {{u"block"_s, 4}}), mute, u"A004"_s, -1, tagLost, 4);
        add("gone", u"scan"_s, {{u"uid"_s, MfcUid}}, gone, u"3008"_s, -1, tagLost, 8);
    }
    void tagFails()
    {
        QFETCH(QString, cmd);
        QFETCH(QJsonObject, args);
        QFETCH(QString, how);
        QFETCH(QString, frame);
        QFETCH(int, bad);
        QFETCH(QString, expected);
        QFETCH(int, at);
        const auto fails = [&](auto tag) {
            (how == "gone"_L1 ? tag->goneAt : how == "mute"_L1 ? tag->muteAt : tag->lostAt) = bytes(frame);
            m_module.put(tag);
        };
        const bool onNtag = cmd.startsWith("ntag"_L1);
        if (onNtag) {
            const auto tag = std::make_shared<OddTag<fake::Ntag>>(bytes(NtagUid), uint8_t(0x83), uint8_t(0x11));
            tag->badPage = bad;
            fails(tag);
        } else {
            const auto tag = std::make_shared<OddTag<fake::Mfc1k>>(bytes(MfcUid));
            tag->badBlock = bad;
            fails(tag);
        }
        const QJsonObject r = request(cmd, args);
        QCOMPARE(code(r), expected);
        QCOMPARE(r[onNtag ? "page"_L1 : "block"_L1].toInt(-1), at);
    }

    // First the command, then the repeated data
    void twoAnswersLost_data() { wirings(); }
    void twoAnswersLost()
    {
        startRow();
        if (QTest::currentTestFailed())
            return;
        const QString plain = u"00112233445566778899AABBCCDDEEFF"_s, trailer = u"A1B2C3D4E5F6FF078069010203040506"_s,
                      final = u"A1B2C3D4E5F6778F0869010203040506"_s;
        struct Case
        {
            int block;
            QString trailer;
            int commands; // lost answers to the command
            bool data;    // and one to the data
            bool good;
        };
        // Lost before the data: always tried again
        const bool oneStep = QByteArray(QTest::currentDataTag()).startsWith("pn532"); // cannot tell
        const Case cases[] = {{5, trailer, 1, true, true},  {5, trailer, 2, false, true}, {5, trailer, 6, false, false},
                              {7, trailer, 1, true, true},  {7, trailer, 2, false, true}, {7, trailer, 6, false, false},
                              {7, final, 1, true, true},    {7, final, 1, false, true},   {7, final, 2, false, !oneStep},
                              {7, final, oneStep ? 2 : 6, false, false}};
        const auto other = std::make_shared<fake::Mfc1k>(bytes(u"01020304"_s));
        QList<std::shared_ptr<fake::Tag14A>> used; // the chip may still know the last
        for (const Case &c : cases) {
            const auto tag = std::make_shared<OddTag<fake::Mfc1k>>(bytes(MfcUid));
            used << tag;
            const Bytes before = tag->blocks;
            const QString data = c.block == 7 ? c.trailer : plain;
            m_module.put(other); // good contact again
            request(u"select"_s);
            sim::us += 5000000; // PN71xx: a recent activation needs no check
            tag->lostOnce = QList<Bytes>(c.commands, bytes(c.block == 7 ? u"A007"_s : u"A005"_s));
            if (c.data)
                tag->lostOnce << bytes(data);
            m_module.put(tag);
            const QJsonObject r = request(u"mfcwrite"_s, {{u"uid"_s, MfcUid}, {u"block"_s, 4}, {u"key"_s, QString(12, u'F')},
                                                          {u"data"_s, plain.repeated(3) + c.trailer}});
            QCOMPARE(code(r), c.good ? u"ok"_s : u"write_failed"_s);
            QCOMPARE(r["block"_L1].toInt(-1), c.good ? -1 : c.block);
            QVERIFY(tag->lostOnce.isEmpty());
            QCOMPARE(hex(tag->blocks, size_t(c.block) * 16, 16), c.good ? data : hex(before, size_t(c.block) * 16, 16));
        }
    }

    void nfcVTagFails_data()
    {
        QTest::addColumn<QString>("data");
        QTest::addColumn<QString>("how");
        QTest::addColumn<QString>("expected");
        QTest::addColumn<bool>("stored");
        const QString read = u"2005"_s, write = u"2105CAFE0001"_s;
        QTest::newRow("read: gone") << read << u"gone"_s << u"tag_lost"_s << false;
        QTest::newRow("read: garbled once") << read << u"garbled"_s << u"ok"_s << false;
        QTest::newRow("read: no answer") << read << u"deaf"_s << u"read_failed"_s << false;
        QTest::newRow("write: gone") << write << u"gone"_s << u"tag_lost"_s << false;
        QTest::newRow("write: gone afterwards") << write << u"gone after"_s << u"tag_lost"_s << true;
        QTest::newRow("write: garbled") << write << u"garbled"_s << u"write_failed"_s << true;
        QTest::newRow("write: no answer") << write << u"deaf"_s << u"write_failed"_s << false;
    }
    void nfcVTagFails()
    {
        QFETCH(QString, data);
        QFETCH(QString, how);
        QFETCH(QString, expected);
        QFETCH(bool, stored);
        start(Wirings[4]);
        const auto tag = fake::slix2();
        // Request 0 looks for the tag
        if (how.startsWith("gone"_L1))
            tag->removeAt = 1;
        tag->removeAfterAction = how == "gone after"_L1;
        if (how == "garbled"_L1)
            tag->garbleAt = 1;
        if (how == "deaf"_L1)
            tag->deafTo = bytes(data)[0];
        m_module.putV(tag);
        const QJsonObject r = request(u"i15xfer"_s, {{u"uid"_s, VUid}, {u"data"_s, data}});
        QCOMPARE(code(r), expected);
        QCOMPARE(r["uid"_L1].toString(), VUid);
        QCOMPARE(hex(tag->blocks[5]), stored ? u"CAFE0001"_s : u"00000000"_s);
        QCOMPARE(tag->writes, stored ? 1 : 0); // never repeated
    }

    // Another field keeps the PN5180's off
    void nfcVFieldStaysOff()
    {
        start(Wirings[6]);
        QCOMPARE(code(request(u"cfgset"_s, {{u"name"_s, u"reader"_s}, {u"value"_s, QString::fromLatin1(Wirings[6].setting)}})), u"ok"_s);
        std::static_pointer_cast<fake::Pn5180Spi>(m_module.wires)->bus.chip.fieldBlocked = true;
        QCOMPARE(code(request(u"i15inv"_s)), u"internal"_s);
    }

    void block0OfAMagicTag()
    {
        const QJsonObject args{{u"uid"_s, MfcUid}, {u"block"_s, 0}, {u"key"_s, QString(12, u'F')}, {u"block0"_s, true},
                               {u"data"_s, u"3A1C6DAEE50804006263646566676869"_s}};
        const auto plain = classic();
        const Bytes before = plain->blocks;
        const QJsonObject probe{{u"block"_s, 0}, {u"key"_s, QString(12, u'F')}};
        QCOMPARE(request(u"mfcwprobe"_s, probe)["writable"_L1], QJsonValue(false));
        const QJsonObject refused = request(u"mfcwrite"_s, args);
        QCOMPARE(code(refused), u"write_failed"_s);
        QCOMPARE(refused["block"_L1].toInt(), 0);
        QVERIFY(plain->blocks == before);
        const auto magic = classic(true);
        const QJsonObject r = request(u"mfcwprobe"_s, probe);
        QCOMPARE(keys(r), (QStringList{u"block"_s, u"type"_s, u"uid"_s, u"writable"_s}));
        QCOMPARE(r["writable"_L1], QJsonValue(true));
        QCOMPARE(hex(magic->blocks, 0, 4), MfcUid); // the probe writes nothing
        QCOMPARE(code(request(u"mfcwrite"_s, args)), u"ok"_s);
        QCOMPARE(request(u"select"_s)["uid"_L1].toString(), u"3A1C6DAE"_s);
        // A 7-byte UID lays block 0 out differently
        const auto seven = std::make_shared<fake::Mfc1k>(bytes(NtagUid), true);
        m_module.put(seven);
        const Bytes whole = seven->blocks;
        const QJsonObject wrong = request(u"mfcwrite"_s, merged(args, {{u"uid"_s, NtagUid}}));
        QCOMPARE(code(wrong), u"wrong_tag"_s);
        QCOMPARE(wrong["uid"_L1].toString(), NtagUid);
        QCOMPARE(seven->writes + seven->dataWrites, 0);
        QVERIFY(seven->blocks == whole);
    }

    void rawFrames()
    {
        ntag();
        QJsonObject r = request(u"raw"_s, {{u"data"_s, u"52"_s}, {u"bits"_s, 7}});
        QCOMPARE(keys(r), (QStringList{u"bits"_s, u"data"_s}));
        QCOMPARE(r["data"_L1].toString(), u"4400"_s);
        r = request(u"raw"_s, {{u"data"_s, u"3000"_s}, {u"crc"_s, true}, {u"wupa"_s, true}});
        QCOMPARE(r["uid"_L1].toString(), NtagUid);
        QCOMPARE(r["data"_L1].toString().size(), 36); // CRC_A included
        r = request(u"raw"_s, {{u"data"_s, u"A20401020304"_s}, {u"crc"_s, true}});
        QCOMPARE(r["data"_L1].toString(), u"0A"_s);
        QCOMPARE(r["bits"_L1].toInt(), 4);
        for (const bool on : {false, true}) {
            QCOMPARE(request(u"field"_s, {{u"on"_s, on}})["on"_L1], QJsonValue(on));
            QCOMPARE(rc()->bus.chip.antenna(), on);
        }
        r = request(u"raw"_s, {{u"data"_s, u"3000"_s}, {u"crc"_s, true}}); // no longer selected
        QCOMPARE(code(r), u"ok"_s);
        QCOMPARE(r["data"_L1].toString(), QString());
    }

    void severalTags()
    {
        const auto tag = classic();
        const Bytes before = tag->blocks;
        const auto other = std::make_shared<fake::Mfc1k>(Bytes{0xDE, 0xAD, 0x11, 0x22});
        rc()->bus.chip.addTag(other);
        for (const QString &cmd : {u"select"_s, u"mfcwrite"_s, u"scan"_s})
            QCOMPARE(code(request(cmd, requests()[cmd].required)), u"several_tags"_s);
        QVERIFY(tag->blocks == before);
        QCOMPARE(tag->writes + tag->dataWrites + other->writes + other->dataWrites, 0);
    }

    // It answers cut too, each time elsewhere
    void badlyPlacedIsNotSeveral()
    {
        struct Cut : fake::Mfc1k
        {
            using Mfc1k::Mfc1k;
            fake::Reply handle(const Bytes &frame, uint8_t txBits, bool crypto) override
            {
                auto r = Mfc1k::handle(frame, txBits, crypto);
                if (r && r->bytes.size() > 1) {
                    r->bytes.resize(1);
                    r->lastBits = moves ? uint8_t(5 + n++ % 3) : uint8_t(6);
                }
                return r;
            }
            bool moves = true;
            int n = 0;
        };
        const auto tag = std::make_shared<Cut>(Bytes{0xDE, 0xAD, 0xBE, 0xEF}, false);
        m_module.put(tag);
        QCOMPARE(code(request(u"select"_s, {{u"timeout"_s, 3000}})), u"no_tag"_s);
        tag->moves = false; // as two tags with other ATQA
        QCOMPARE(code(request(u"select"_s, {{u"timeout"_s, 3000}})), u"several_tags"_s);
    }

    void waitsForTheTag()
    {
        const uint32_t start = sim::ms();
        QCOMPARE(code(request(u"select"_s, {{u"timeout"_s, 2000}})), u"no_tag"_s);
        QVERIFY(sim::ms() - start >= 2000 && sim::ms() - start < 2500);
        const uint32_t before = sim::ms();
        QCOMPARE(code(request(u"select"_s)), u"no_tag"_s);
        QVERIFY(sim::ms() - before >= 10000 && sim::ms() - before < 10500);
    }

    // --- Badly placed tags ---------------------------------------------

    void noise_data()
    {
        QTest::addColumn<int>("percent");
        QTest::addColumn<bool>("onNtag");
        for (const int percent : {10, 17, 25}) {
            QTest::addRow("%d %%, NTAG", percent) << percent << true;
            QTest::addRow("%d %%, MIFARE Classic", percent) << percent << false;
        }
    }
    void noise()
    {
        QFETCH(int, percent);
        QFETCH(bool, onNtag);
        struct Tags
        {
            fake::Noise noise;
            std::shared_ptr<fake::NoisyTag<fake::Ntag>> ntag;
            std::shared_ptr<fake::NoisyTag<fake::Mfc1k>> classic;
        } on;
        struct Case
        {
            const char *name, *cmd;
            QJsonObject args;
            std::function<void()> prepare;             // the tag before
            std::function<bool(const QJsonObject &)> good; // after "ok"
            double most;                               // failures in percent
        };
        const QString key(12, u'F'), pwd = u"11223344"_s;
        const QString plain = u"00112233445566778899AABBCCDDEEFF"_s, trailer = u"A1B2C3D4E5F6FF078069010203040506"_s,
                      final = u"A1B2C3D4E5F6778F0869010203040506"_s, block0 = u"01020304040804006263646566676869"_s;
        const QString pages = plain.repeated(6); // 24
        const auto none = [] {};
        const auto protect = [&on](uint8_t access) {
            const Bytes cfg{0x04, 0, 0, 0x04, access, 0x05, 0, 0, 0x11, 0x22, 0x33, 0x44, 0xAA, 0xBB, 0, 0};
            std::copy(cfg.begin(), cfg.end(), on.ntag->pages.begin() + 0x83 * 4);
        };
        const auto config = [&on](int page) { return hex(on.ntag->pages, size_t(page) * 4, 4); };
        const auto reads = [&on](int from, int count) {
            return [&on, from, count](const QJsonObject &r) {
                return r["data"_L1].toString() == hex(on.ntag->pages, size_t(from) * 4, size_t(count) * 4);
            };
        };
        const auto wrote = [&on, pages](const QJsonObject &) { return hex(on.ntag->pages, 16, 96) == pages; };
        const auto isProtected = [&](const QJsonObject &) {
            return config(0x83) == u"04000004"_s && config(0x85) == pwd && config(0x86) == u"AABB0000"_s
                && !(on.ntag->pages[0x84 * 4] & 0x80);
        };
        const auto blocks = [&on](int from, const QString &data) {
            return [&on, from, data](const QJsonObject &) {
                return hex(on.classic->blocks, size_t(from) * 16, size_t(data.size()) / 2) == data;
            };
        };
        const auto readsBlocks = [&on](int from, int count) {
            return [&on, from, count](const QJsonObject &r) {
                Bytes want(on.classic->blocks.begin() + from * 16, on.classic->blocks.begin() + (from + count) * 16);
                for (int b = from; b < from + count; b++) {
                    if (b % 4 == 3) // key A reads as zeros
                        std::fill_n(want.begin() + (b - from) * 16, 6, uint8_t(0));
                }
                return r["data"_L1].toString() == hex(want);
            };
        };
        const QJsonObject onUid{{u"uid"_s, onNtag ? NtagUid : MfcUid}};
        const auto write = [&](int block, const QString &data) {
            return merged(onUid, {{u"block"_s, block}, {u"key"_s, key}, {u"data"_s, data}});
        };
        const QJsonObject toProtect = merged(onUid, {{u"newpwd"_s, pwd}, {u"pack"_s, u"AABB"_s}, {u"auth0"_s, 4}});
        const QJsonObject toWrite = merged(onUid, {{u"page"_s, 4}, {u"data"_s, pages}});
        const QJsonObject withPwd = merged(toWrite, {{u"pwd"_s, pwd}});
        const auto late = [&on] { on.ntag->appliesLate = true; };
        const auto raw = [](const QJsonObject &) { return true; };
        // A counting tag gets an unproven password once
        const double once = percent + 4;
        // Mostly tag_lost, and a probe not heard
        const double few = percent > 10 ? 2 : 1;
        const QList<Case> ntagCases{
            {"select", "select", {}, none, [](const QJsonObject &r) {
                 return r["getver"_L1].toString() == u"0004040201001103"_s && r["magic"_L1].toArray().isEmpty();
             }, few},
            {"ntagread, 36 pages", "ntagread", {{u"page"_s, 4}, {u"count"_s, 36}}, none, reads(4, 36), few},
            {"ntagread, 75 pages", "ntagread", {{u"page"_s, 10}, {u"count"_s, 75}}, none, reads(10, 75), few},
            {"ntagread, read password", "ntagread", {{u"page"_s, 4}, {u"count"_s, 36}, {u"pwd"_s, pwd}},
             [&] { protect(0x80); }, reads(4, 36), once},
            {"ntagwrite", "ntagwrite", toWrite, none, wrote, few},
            {"ntagwrite, password", "ntagwrite", withPwd, [&] { protect(0); }, wrote, few},
            {"ntagwrite, password, AUTHLIM 1", "ntagwrite", withPwd, [&] { protect(1); }, wrote, once},
            {"ntagprotect", "ntagprotect", toProtect, none, isProtected, few},
            {"ntagprotect, applied late", "ntagprotect", toProtect, late, isProtected, few},
            {"ntagprotect, other password", "ntagprotect", merged(toProtect, {{u"pwd"_s, u"55667788"_s}}), [&] {
                 protect(0);
                 std::fill_n(on.ntag->pages.begin() + 0x85 * 4, 4, uint8_t(0x55));
                 const Bytes old{0x55, 0x66, 0x77, 0x88};
                 std::copy(old.begin(), old.end(), on.ntag->pages.begin() + 0x85 * 4);
             }, isProtected, few},
            {"ntagprotect, AUTHLIM 1", "ntagprotect", merged(toProtect, {{u"pwd"_s, pwd}}), [&] { protect(1); },
             isProtected, 2 * once},
            {"ntagunprotect", "ntagunprotect", merged(onUid, {{u"pwd"_s, pwd}}), [&] { protect(0); },
             [&](const QJsonObject &) { return config(0x83) == u"040000FF"_s; }, few},
            {"ntaglock", "ntaglock", onUid, none, [&](const QJsonObject &) {
                 return hex(on.ntag->pages, 10, 2) == u"FFFF"_s && (on.ntag->pages[15] & 0x0F) == 0x0F
                     && (on.ntag->pages[0x84 * 4] & 0x40);
             }, percent > 17 ? 8.0 : 5.0},
            {"raw READ", "raw", {{u"data"_s, u"3004"_s}, {u"crc"_s, true}, {u"wupa"_s, true}}, none, raw, double(percent)},
        };
        const QList<Case> classicCases{
            {"select", "select", {}, none, [](const QJsonObject &r) {
                 return r["magic"_L1].toArray() == QJsonArray{u"gen2"_s} || !r.contains("magic"_L1);
             }, few},
            {"scan", "scan", onUid, none, [](const QJsonObject &r) {
                 const QJsonArray sectors = r["sectors"_L1].toArray();
                 return sectors.size() == 15 && std::all_of(sectors.begin(), sectors.end(), [](const QJsonValue &s) {
                     return s["key"_L1] != "-"_L1;
                 });
             }, few},
            {"mfcwprobe", "mfcwprobe", {{u"block"_s, 0}, {u"key"_s, key}}, none,
             [](const QJsonObject &r) { return r["writable"_L1].toBool(); }, few},
            {"mfcread, 4 blocks", "mfcread", {{u"block"_s, 4}, {u"count"_s, 4}, {u"key"_s, key}}, none, readsBlocks(4, 4), few},
            {"mfcread, 16 blocks", "mfcread", {{u"block"_s, 0}, {u"count"_s, 16}, {u"key"_s, key}}, none,
             readsBlocks(0, 16), few},
            {"mfcwrite, data", "mfcwrite", write(4, plain.repeated(3)), none, blocks(4, plain.repeated(3)), few},
            {"mfcwrite, sector", "mfcwrite", write(4, plain.repeated(3) + trailer), none,
             blocks(4, plain.repeated(3) + trailer), few},
            {"mfcwrite, final trailer", "mfcwrite", write(7, final), none, blocks(7, final), 2.0 * percent},
            {"mfcwrite, block 0", "mfcwrite", merged(write(0, block0), {{u"block0"_s, true}}), none, blocks(0, block0),
             2.0 * percent},
        };
        constexpr int Runs = 60;
        QMap<QString, int> failed, sent;
        QMap<QString, QMap<QString, int>> codes;
        QStringList wrong;
        int opened = 0, unread = 0; // sectors of a scan
        uint32_t seed = 1;
        for (const Wiring &wiring : Wirings) {
            const bool isNci = QByteArray(wiring.chip).startsWith("PN71");
            QList<std::shared_ptr<fake::Tag14A>> used; // the chip may still know the last
            start(wiring);
            request(u"cfgset"_s, {{u"name"_s, u"reader"_s}, {u"value"_s, QString::fromLatin1(wiring.setting)}});
            for (const Case &c : onNtag ? ntagCases : classicCases) {
                for (int i = 0; i < Runs; i++) {
                    on.noise.stop();
                    if (onNtag) {
                        on.ntag = std::make_shared<fake::NoisyTag<fake::Ntag>>(&on.noise, bytes(NtagUid), uint8_t(0x83), uint8_t(0x11));
                        for (size_t b = 16; b < 0x82 * 4; b++)
                            on.ntag->pages[b] = uint8_t(b * 7 + b / 256);
                        c.prepare();
                        m_module.put(on.ntag);
                        used << on.ntag;
                    } else {
                        on.classic = std::make_shared<fake::NoisyTag<fake::Mfc1k>>(&on.noise, bytes(MfcUid), true);
                        m_module.put(on.classic);
                        used << on.classic;
                    }
                    sim::us += 5000000;
                    const Bytes before = onNtag ? on.ntag->pages : on.classic->blocks;
                    on.noise.start(percent, seed++);
                    const QJsonObject r = request(QString::fromLatin1(c.cmd), c.args);
                    on.noise.stop();
                    const QString name = (isNci ? u"PN71xx: "_s : QString()) + QString::fromLatin1(c.name), got = code(r);
                    const QString at = name + u" "_s + QString::fromLatin1(wiring.setting) + u" "_s + got;
                    if (got == u"not_supported"_s) // no write probe with this chip
                        continue;
                    sent[name]++;
                    if (got != u"ok"_s) {
                        failed[name]++;
                        codes[name][got + u' ' + QString::fromLatin1(wiring.chip)]++;
                    } else if (!c.good(r) && (name.endsWith(u"select"_s) || name.endsWith(u"probe"_s) || name.endsWith(u"scan"_s))) { // not heard
                        failed[name]++;
                        codes[name][u"incomplete "_s + QString::fromLatin1(wiring.chip)]++;
                    } else if (!c.good(r)) {
                        wrong << at + u' ' + QString::fromUtf8(QJsonDocument(r).toJson(QJsonDocument::Compact)).right(200);
                    }
                    // These codes say: nothing written
                    const QStringList clean{u"no_tag"_s, u"several_tags"_s, u"wrong_tag"_s, u"tag_mismatch"_s, u"auth_failed"_s};
                    if (clean.contains(got) && (onNtag ? on.ntag->pages : on.classic->blocks) != before)
                        wrong << at + u", but written"_s;
                    if (onNtag && on.ntag->refusedPwds)
                        wrong << at + u", password counted"_s;
                    // Scan: opened means read; two writes at most
                    if (got == "ok"_L1 && c.cmd == "scan"_ba) {
                        for (const QJsonValue &s : r["sectors"_L1].toArray()) {
                            opened += s["key"_L1] != "-"_L1;
                            unread += s["key"_L1] != "-"_L1 && !s["read"_L1].toBool();
                        }
                        if (on.classic->writes > 30 || on.classic->blocks != before)
                            wrong << at + u", written %1 times"_s.arg(on.classic->writes);
                    }
                    // Block 0 and final trailers: twice at most
                    if (!onNtag && (name.endsWith(u"0"_s) || name.contains(u"final"_s)) && on.classic->dataWrites > 2)
                        wrong << at + u", written again"_s;
                }
            }
        }
        qInfo("scan: %d of %d opened sectors not read", unread, opened);
        if (unread * 100 > opened)
            wrong << u"scan: sectors not read"_s;
        for (const bool isNci : {false, true}) {
            for (const Case &c : onNtag ? ntagCases : classicCases) {
                const QString name = (isNci ? u"PN71xx: "_s : QString()) + QString::fromLatin1(c.name);
                QString line = u"%1 of %2 failed: %3"_s.arg(failed[name]).arg(sent[name]).arg(name);
                for (auto it = codes[name].cbegin(); it != codes[name].cend(); ++it)
                    line += u", %1 %2"_s.arg(it.key()).arg(it.value());
                qInfo("%s", qPrintable(line));
                // PN71xx: a missed poll costs a second
                if (failed[name] * 100 > (c.most + (isNci ? percent > 17 ? 30 : percent : 0)) * sent[name])
                    wrong << line;
            }
        }
        QVERIFY2(wrong.isEmpty(), qPrintable(wrong.join(u'\n')));
    }

    // Never accepted, and no second guess counts
    void noiseWrongSecret_data() { wirings(); }
    void noiseWrongSecret()
    {
        startRow();
        if (QTest::currentTestFailed())
            return;
        fake::Noise noise;
        QList<std::shared_ptr<fake::Tag14A>> used;
        const QJsonObject ntagWrite{{u"uid"_s, NtagUid}, {u"page"_s, 4}, {u"data"_s, u"01020304"_s}, {u"pwd"_s, u"55667788"_s}};
        const QJsonObject ntagProtect{{u"uid"_s, NtagUid}, {u"newpwd"_s, u"01020304"_s}, {u"pack"_s, u"0102"_s},
                                      {u"auth0"_s, 4}, {u"pwd"_s, u"55667788"_s}};
        const QStringList refused{u"auth_failed"_s, u"tag_lost"_s, u"no_tag"_s};
        for (uint32_t seed = 1; seed <= 100; seed++) {
            for (const uint8_t access : {0x07, 0x81, 0x01, 0x00}) {
                const auto tag = std::make_shared<fake::NoisyTag<fake::Ntag>>(&noise, bytes(NtagUid), uint8_t(0x83), uint8_t(0x11));
                used << tag;
                const Bytes cfg{0x04, 0, 0, 0x04, access, 0x05, 0, 0, 0x11, 0x22, 0x33, 0x44, 0xAA, 0xBB, 0, 0};
                std::copy(cfg.begin(), cfg.end(), tag->pages.begin() + 0x83 * 4);
                m_module.put(tag);
                const Bytes before = tag->pages;
                const bool protects = seed % 2;
                noise.start(17, seed);
                const QString got = code(request(protects ? u"ntagprotect"_s : u"ntagwrite"_s, protects ? ntagProtect : ntagWrite));
                noise.stop();
                QVERIFY2(refused.contains(got), qPrintable(got));
                QVERIFY(tag->pages == before);
                QVERIFY(tag->refusedPwds <= 1); // as without noise
            }
            const auto tag = std::make_shared<fake::NoisyTag<fake::Mfc1k>>(&noise, bytes(MfcUid));
            used << tag;
            m_module.put(tag);
            const Bytes before = tag->blocks;
            noise.start(17, seed);
            const QString got = code(request(u"mfcwrite"_s, {{u"uid"_s, MfcUid}, {u"block"_s, 4}, {u"key"_s, u"010203040506"_s},
                                                             {u"data"_s, QString(32, u'A')}}));
            noise.stop();
            QVERIFY2(refused.contains(got), qPrintable(got));
            QVERIFY(tag->blocks == before);
        }
    }

    // Lifted at any frame, another one comes instead
    void noiseTagSwapped_data()
    {
        QTest::addColumn<int>("percent");
        QTest::addColumn<QString>("cmd");
        QTest::addColumn<bool>("another");
        for (const int percent : {0, 17}) {
            for (const QString &cmd : {u"ntagwrite"_s, u"ntagprotect"_s, u"ntagunprotect"_s, u"ntaglock"_s, u"mfcwrite"_s}) {
                for (const bool another : {false, true})
                    QTest::addRow("%s, %d %%, %s", qPrintable(cmd), percent, another ? "another" : "none")
                        << percent << cmd << another;
            }
        }
    }
    void noiseTagSwapped()
    {
        QFETCH(int, percent);
        QFETCH(QString, cmd);
        QFETCH(bool, another);
        const QString plain = u"00112233445566778899AABBCCDDEEFF"_s;
        const bool onNtag = cmd.startsWith(u"ntag"_s);
        QJsonObject args = requests()[cmd].required;
        if (cmd == "ntagwrite"_L1)
            args.insert(u"data"_s, plain.repeated(4));
        if (cmd == "mfcwrite"_L1)
            args.insert(u"data"_s, plain.repeated(3) + u"A1B2C3D4E5F6FF078069010203040506"_s);
        args.insert(u"timeout"_s, 300);
        // Appears when the first one is gone
        const auto fill = [&](auto tag, auto other, const auto &memory) {
            rc()->bus.chip.setTag(tag);
            rc()->bus.chip.addTag(other);
            return memory;
        };
        fake::Noise noise;
        for (int at = 0; at < 120; at++) {
            const auto run = [&](auto tag, auto other) {
                other->away = true;
                tag->awayAt = at;
                tag->onAway = [&, other] { other->away = !another; };
                fill(tag, other, 0);
                noise.start(percent, uint32_t(at + 1));
                const QString got = code(request(cmd, args));
                noise.stop();
                QCOMPARE(other->writes, 0);
                const QStringList known{u"ok"_s, u"tag_lost"_s, u"no_tag"_s, u"tag_mismatch"_s, u"wrong_tag"_s, u"several_tags"_s};
                // Lock bits are written twice at most
                QVERIFY2(known.contains(got) || (percent && got == u"write_failed"_s), qPrintable(QString::number(at) + got));
            };
            if (onNtag) {
                const auto tag = std::make_shared<fake::NoisyTag<fake::Ntag>>(&noise, bytes(NtagUid), uint8_t(0x83), uint8_t(0x11));
                const Bytes pwd{0x11, 0x22, 0x33, 0x44};
                std::copy(pwd.begin(), pwd.end(), tag->pages.begin() + 0x85 * 4);
                run(tag, std::make_shared<fake::NoisyTag<fake::Ntag>>(&noise, Bytes{4, 9, 9, 9, 9, 9, 9}, uint8_t(0x83), uint8_t(0x11)));
            } else {
                run(std::make_shared<fake::NoisyTag<fake::Mfc1k>>(&noise, bytes(MfcUid), true),
                    std::make_shared<fake::NoisyTag<fake::Mfc1k>>(&noise, Bytes{0xDE, 0xAD, 0x11, 0x22}, true));
            }
            if (QTest::currentTestFailed())
                return;
        }
    }

    // An intact NAK is a refusal: few repeats
    void refusalsAreFew_data() { wirings(); }
    void refusalsAreFew()
    {
        startRow();
        if (QTest::currentTestFailed())
            return;
        const auto classicTag = std::make_shared<fake::Mfc1k>(Bytes{0x61, 0x62, 0x63, 0x64});
        classicTag->deniedRead = 5;
        m_module.put(classicTag);
        QCOMPARE(code(request(u"mfcread"_s, {{u"block"_s, 5}, {u"count"_s, 1}, {u"key"_s, QString(12, u'F')}})), u"read_failed"_s);
        QCOMPARE(classicTag->reads, int(OSR_REFUSALS));
        for (const uint8_t access : {0x00, 0x01}) {
            const auto tag = std::make_shared<fake::Ntag>(bytes(NtagUid), uint8_t(0x83), uint8_t(0x11));
            const Bytes cfg{0x04, 0, 0, 0x04, access, 0x05, 0, 0, 0x11, 0x22, 0x33, 0x44, 0xAA, 0xBB, 0, 0};
            std::copy(cfg.begin(), cfg.end(), tag->pages.begin() + 0x83 * 4);
            m_module.put(tag);
            const QJsonObject read{{u"page"_s, 4}, {u"count"_s, 4}, {u"pwd"_s, u"55667788"_s}};
            QCOMPARE(code(request(u"ntagread"_s, read)), u"auth_failed"_s);
            QCOMPARE(tag->logins, access ? 1 : 2);
        }
        // Protected page without the password
        const auto tag = std::make_shared<fake::Ntag>(Bytes{4, 7, 7, 7, 7, 7, 7}, uint8_t(0x83), uint8_t(0x11));
        tag->pages[0x83 * 4 + 3] = 0x04;
        m_module.put(tag);
        QCOMPARE(code(request(u"ntagwrite"_s, {{u"uid"_s, u"04070707070707"_s}, {u"page"_s, 4}, {u"data"_s, u"01020304"_s}})),
                 u"write_failed"_s);
        QCOMPARE(tag->writes, 2);
        // Reading protected as well
        tag->pages[0x84 * 4] = 0x80;
        tag->reads = 0;
        QCOMPARE(code(request(u"ntagread"_s, {{u"page"_s, 4}, {u"count"_s, 4}})), u"read_failed"_s);
        QVERIFY2(tag->reads <= 6, qPrintable(QString::number(tag->reads))); // head, configuration, page
        // An Ultralight knows no GET_VERSION
        tag->noVersion = true;
        tag->versions = 0;
        QCOMPARE(code(request(u"select"_s)), u"ok"_s);
        QCOMPARE(tag->versions, 2);
    }

    // Another tag comes and misses every HLTA
    // It stays selected, but gets no write
    void otherTagStaysSelected_data() { wirings(); }
    void otherTagStaysSelected()
    {
        startRow();
        if (QTest::currentTestFailed())
            return;
        const QString plain = u"00112233445566778899AABBCCDDEEFF"_s, key(12, u'F'), pwd = u"11223344"_s;
        const QJsonObject onNtag{{u"uid"_s, NtagUid}, {u"timeout"_s, 300}}, onMfc{{u"uid"_s, MfcUid}, {u"timeout"_s, 300}};
        const QJsonObject protect{{u"newpwd"_s, u"A1A2A3A4"_s}, {u"pack"_s, u"AABB"_s}, {u"auth0"_s, 4}};
        const auto mfc = [&](int block, const QString &data) {
            return merged(onMfc, {{u"block"_s, block}, {u"key"_s, key}, {u"data"_s, data}});
        };
        struct Case
        {
            QString cmd;
            QJsonObject args;
            bool withPwd = false;
        };
        const QList<Case> cases{
            {u"ntagwrite"_s, merged(onNtag, {{u"page"_s, 4}, {u"data"_s, plain}})},
            {u"ntagwrite"_s, merged(onNtag, {{u"page"_s, 4}, {u"data"_s, plain}, {u"pwd"_s, pwd}}), true},
            {u"ntagprotect"_s, merged(onNtag, protect)},
            {u"ntagprotect"_s, merged(merged(onNtag, protect), {{u"pwd"_s, pwd}}), true},
            {u"ntagunprotect"_s, merged(onNtag, {{u"pwd"_s, pwd}}), true},
            {u"ntaglock"_s, onNtag},
            {u"mfcwrite"_s, mfc(4, plain.repeated(3) + u"A1B2C3D4E5F6FF078069010203040506"_s)},
            {u"mfcwrite"_s, mfc(7, u"A1B2C3D4E5F6778F0869010203040506"_s)},
            {u"mfcwrite"_s, merged(mfc(0, u"01020304040804006263646566676869"_s), {{u"block0"_s, true}})},
            {u"scan"_s, merged(requests()[u"scan"_s].required, {{u"timeout"_s, 300}})},
        };
        fake::Noise noise;
        QStringList wrong;
        int runs = 0;
        QList<std::shared_ptr<fake::Tag14A>> used;
        const auto check = [&](const Case &c, const auto &make, const auto &memory) {
            QByteArray done;
            // First without the other tag
            for (int at = -1; at < 150; at++) {
                // The first tag stays away, or comes back
                for (const int back : {0, 9, 14}) {
                    // Also when the field stays on
                    for (const auto &[percent, keeps] : {std::pair{0, false}, {0, true}, {17, false}, {17, true}}) {
                        const auto tag = make(false), other = make(true);
                        other->keepsPower = keeps;
                        used << tag << other;
                        other->away = true;
                        other->deafToHalt = true;
                        tag->awayAt = at;
                        tag->onAway = [this, tag = tag.get(), other = other.get()] {
                            m_module.comes();
                            tag->toIdle();
                            other->away = false;
                        };
                        other->onFrame = [tag = tag.get(), other = other.get(), back] {
                            if (back && other->frames == back)
                                tag->away = false;
                        };
                        m_module.put(tag);
                        m_module.add(other);
                        sim::us += 5000000;
                        const auto before = memory(*other);
                        if (at >= 0)
                            noise.start(percent, uint32_t(at + 1));
                        const QString got = code(request(c.cmd, c.args));
                        noise.stop();
                        tag->onAway = other->onFrame = nullptr;
                        const auto now = memory(*tag);
                        const QByteArray all(reinterpret_cast<const char *>(now.data()), qsizetype(now.size()));
                        if (at < 0) {
                            QCOMPARE(got, u"ok"_s);
                            done = all;
                            continue;
                        }
                        runs++;
                        QStringList bad;
                        if (memory(*other) != before)
                            bad << u"other tag changed"_s;
                        // GET_VERSION is 60h too, but not on MIFARE
                        for (const uint8_t b : other->heard) {
                            if (b == 0xA2 || b == 0xA0 || b == 0x1B || ((b == 0x60 || b == 0x61) && !c.cmd.startsWith(u"ntag"_s)))
                                bad << u"it got %1h"_s.arg(b, 2, 16, QChar(u'0'));
                        }
                        if (got == "ok"_L1 && c.cmd != "scan"_L1 && all != done)
                            bad << u"ok, but not done"_s;
                        if (!bad.isEmpty())
                            wrong << u"%1%2 frame %3, back %4, %5 %, %6: %7"_s.arg(c.cmd, c.withPwd ? u" with password"_s : QString())
                                         .arg(at).arg(back).arg(percent).arg(got, bad.join(u", "_s));
                    }
                }
            }
        };
        for (const Case &c : cases) {
            if (c.cmd.startsWith(u"ntag"_s)) {
                check(c, [&](bool other) {
                    const auto t = std::make_shared<fake::NoisyTag<fake::Ntag>>(
                        &noise, other ? Bytes{4, 9, 9, 9, 9, 9, 9} : bytes(NtagUid), uint8_t(0x83), uint8_t(0x11));
                    // The other one counts a wrong password
                    const Bytes cfg{0x04, 0, 0, uint8_t(c.withPwd ? 0x04 : 0xFF), uint8_t(other), 0x05, 0, 0,
                                    0x11, 0x22, 0x33, uint8_t(other ? 0x45 : 0x44)};
                    std::copy(cfg.begin(), cfg.end(), t->pages.begin() + 0x83 * 4);
                    return t;
                }, [](const fake::Ntag &t) {
                    Bytes all = t.pages;
                    all.push_back(uint8_t(t.refusedPwds));
                    return all;
                });
            } else {
                check(c, [&](bool other) {
                    return std::make_shared<fake::NoisyTag<fake::Mfc1k>>(
                        &noise, other ? Bytes{0xDE, 0xAD, 0x11, 0x22} : bytes(MfcUid), true);
                }, [](const fake::Mfc1k &t) { return t.blocks; });
            }
            if (QTest::currentTestFailed())
                return;
        }
        QMap<QString, int> each;
        for (const QString &line : std::as_const(wrong))
            each[line.section(u" frame"_s, 0, 0)]++;
        qInfo() << runs << "runs, wrong:" << each;
        QVERIFY2(wrong.isEmpty(), qPrintable(wrong.mid(0, 12).join(u'\n')));
    }

    // Answer to AUTH0 lost, then another tag
    // It stays selected, the field stays on
    void swappedAtAuth0_data() { wirings(); }
    void swappedAtAuth0()
    {
        startRow();
        if (QTest::currentTestFailed())
            return;
        fake::Noise noise;
        const auto make = [&noise](const Bytes &uid) {
            return std::make_shared<fake::NoisyTag<fake::Ntag>>(&noise, uid, uint8_t(0x83), uint8_t(0x11));
        };
        const auto tag = make(bytes(NtagUid)), other = make(Bytes{4, 9, 9, 9, 9, 9, 9});
        other->away = true;
        other->deafToHalt = other->keepsPower = true;
        bool isLost = false;
        tag->loses = [&isLost](const Bytes &f) { return !isLost && f[0] == 0xA2 && f[1] == 0x83 && f[5] == 0x04 && (isLost = true); };
        tag->leaves = [&isLost](const Bytes &f) { return isLost && f[0] == 0x30 && f[1] == 0x83; };
        tag->onAway = [&] {
            m_module.comes();
            tag->toIdle();
            other->away = false;
        };
        m_module.put(tag);
        m_module.add(other);
        const Bytes before = other->pages;
        const QJsonObject r = request(u"ntagprotect"_s, {{u"uid"_s, NtagUid}, {u"newpwd"_s, u"A1A2A3A4"_s}, {u"pack"_s, u"AABB"_s},
                                                         {u"auth0"_s, 4}});
        QVERIFY(isLost && tag->away);
        QCOMPARE(code(r), u"tag_lost"_s);
        QVERIFY(other->frames > 0);
        QVERIFY(other->pages == before);
        QCOMPARE(other->writes, 0);
        for (const uint8_t b : other->heard)
            QVERIFY(b != 0xA2 && b != 0x1B);
        tag->leaves = tag->loses = nullptr;
        tag->onAway = nullptr;
        m_module.put(nullptr);
    }

    // Noise is forgotten after a few good commands
    void contactRecovers_data() { wirings(); }
    void contactRecovers()
    {
        startRow();
        if (QTest::currentTestFailed())
            return;
        fake::Noise noise;
        const auto tag = std::make_shared<fake::NoisyTag<fake::Mfc1k>>(&noise, Bytes{0x71, 0x72, 0x73, 0x74});
        m_module.put(tag);
        const QJsonObject right{{u"block"_s, 4}, {u"count"_s, 1}, {u"key"_s, QString(12, u'F')}},
            wrong{{u"block"_s, 4}, {u"count"_s, 1}, {u"key"_s, u"010203040506"_s}};
        const auto logins = [&] {
            const int before = tag->authFails;
            return code(request(u"mfcread"_s, wrong)) == u"auth_failed"_s ? tag->authFails - before : -1;
        };
        QCOMPARE(logins(), 2);
        // One lost answer
        bool isLost = false;
        tag->loses = [&isLost](const Bytes &f) { return !isLost && f[0] == 0x30 && (isLost = true); };
        QCOMPARE(code(request(u"mfcread"_s, right)), u"ok"_s);
        QVERIFY(isLost);
        for (const int expected : {5, 5, 5, 2})
            QCOMPARE(logins(), expected);
        // A search with many tries counts once
        const uint32_t gone = sim::ms();
        bool isLate = false;
        tag->loses = [&](const Bytes &f) {
            isLate = isLate || f[0] == 0x30;
            return isLate && sim::ms() - gone < 200;
        };
        QCOMPARE(code(request(u"mfcread"_s, right)), u"ok"_s);
        QVERIFY(isLate);
        for (int i = 0; i < 7; i++) // the READ and one search
            QCOMPARE(logins(), 5);
        QCOMPARE(logins(), 2);
        // Much noise: twenty commands
        noise.start(17, 5);
        for (int i = 0; i < 10; i++)
            request(u"mfcread"_s, right);
        noise.stop();
        for (int i = 0; i < 20; i++)
            QCOMPARE(code(request(u"mfcread"_s, right)), u"ok"_s);
        QCOMPARE(logins(), 2);
    }

    // A refusal and a lifted tag show soon
    // First poll: one period late (UM10936 9.6.2)
    void missedPoll()
    {
        for (int i = 0; i < int(std::size(Wirings)); i++) {
            const QString setting = QString::fromLatin1(Wirings[i].setting);
            if (!setting.startsWith(u"pn71"_s))
                continue;
            start(Wirings[i]);
            QCOMPARE(code(request(u"cfgset"_s, {{u"name"_s, u"reader"_s}, {u"value"_s, setting}})), u"ok"_s);
            auto &chip = setting.contains(u"spi"_s) ? std::static_pointer_cast<fake::Pn71xxSpi>(m_module.wires)->bus.chip
                                                    : std::static_pointer_cast<fake::Pn71xxI2c>(m_module.wires)->bus.chip;
            fake::Noise noise;
            const auto tag = std::make_shared<fake::NoisyTag<fake::Ntag>>(&noise, bytes(NtagUid), uint8_t(0x83), uint8_t(0x11));
            m_module.put(tag);
            const QJsonObject args{{u"page"_s, 4}, {u"count"_s, 4}};
            QCOMPARE(code(request(u"ntagread"_s, args)), u"ok"_s);
            chip.firstPollMs = 1000;
            // A READ gets lost, then the first poll
            uint32_t since = 0;
            tag->loses = [&since](const Bytes &f) {
                if (!since && f[0] == 0x30)
                    since = sim::ms();
                return since && sim::ms() - since < 1500;
            };
            QCOMPARE(code(request(u"ntagread"_s, args)), u"ok"_s);
            QVERIFY(since && sim::ms() - since >= 1500);
        }
    }

    void refusalTimes_data() { wirings(); }
    void refusalTimes()
    {
        startRow();
        if (QTest::currentTestFailed())
            return;
        fake::Noise noise;
        const auto took = [this](const QString &cmd, const QJsonObject &args, const QString &expected) {
            sim::us += 5000000;
            const uint32_t start = sim::ms();
            const QString got = code(request(cmd, args));
            return got == expected ? int(sim::ms() - start) : -1;
        };
        // Its own UID: no memory of bad contact
        const auto classicTag = std::make_shared<fake::NoisyTag<fake::Mfc1k>>(&noise, Bytes{0x51, 0x52, 0x53, 0x54});
        m_module.put(classicTag);
        const QJsonObject read{{u"block"_s, 4}, {u"count"_s, 4}, {u"key"_s, u"010203040506"_s}};
        const int key = took(u"mfcread"_s, read, u"auth_failed"_s);
        // It opens the first sector, not the second
        const auto mixed = std::make_shared<fake::NoisyTag<fake::Mfc1k>>(&noise, Bytes{0x55, 0x52, 0x53, 0x54});
        mixed->setKeyA(2, Bytes{1, 2, 3, 4, 5, 6});
        m_module.put(mixed);
        const int second = took(u"mfcread"_s, {{u"block"_s, 4}, {u"count"_s, 8}, {u"key"_s, QString(12, u'F')}}, u"auth_failed"_s);
        qInfo("second sector %d ms", second);
        const auto ntagTag = std::make_shared<fake::NoisyTag<fake::Ntag>>(&noise, bytes(NtagUid), uint8_t(0x83), uint8_t(0x11));
        m_module.put(ntagTag);
        ntagTag->awayAt = 20;
        const int lifted = took(u"ntagread"_s, {{u"page"_s, 4}, {u"count"_s, 75}}, u"tag_lost"_s);
        // Also between the probes of a select
        const auto quick = std::make_shared<fake::NoisyTag<fake::Mfc1k>>(&noise, bytes(MfcUid));
        m_module.put(quick);
        const int whole = took(u"select"_s, {}, u"ok"_s);
        quick->awayAt = quick->frames + 8;
        const uint32_t start = sim::ms();
        const QJsonObject r = request(u"select"_s, {{u"timeout"_s, 300}});
        const int probed = int(sim::ms() - start);
        // Skipped probes are no empty list
        QVERIFY2(!r.contains("magic"_L1), qPrintable(code(r)));
        qInfo("wrong key %d ms, tag lifted %d ms, select %d ms, lifted %d ms", key, lifted, whole, probed);
        QVERIFY(whole > 0 && whole < 1000 && probed < 1800);
        // Times of firmware 56, 20 % more allowed
        static const QHash<QString, int> before{
            {u"mfrc522,spi,ss=17,rst=20"_s, 21}, {u"mfrc522,i2c,addr=40,rst=-1"_s, 92}, {u"pn532,spi,ss=17,rst=-1"_s, 52},
            {u"pn532,i2c,addr=36,rst=-1"_s, 66}, {u"clrc663,spi,ss=17,rst=-1"_s, 99}, {u"clrc663,i2c,addr=43,rst=-1"_s, 189},
            {u"pn5180,spi,ss=17,busy=21,rst=20"_s, 96}, {u"pn7150,i2c,addr=40,irq=21,rst=20"_s, 44},
            {u"pn7160,i2c,sda=6,scl=7,addr=41,irq=21,rst=20"_s, 52}, {u"pn7160,spi,ss=17,irq=21,rst=20"_s, 21},
            {u"st25r3916,spi,ss=17,rst=-1"_s, 169}, {u"st25r3916,spi,ss=22,irq=21,rst=-1"_s, 119}, {u"st25r3916,i2c,addr=80,rst=-1"_s, 225}};
        static const QHash<QString, int> beforeSecond{
            {u"mfrc522,spi,ss=17,rst=20"_s, 22}, {u"mfrc522,i2c,addr=40,rst=-1"_s, 149}, {u"pn532,spi,ss=17,rst=-1"_s, 51},
            {u"pn532,i2c,addr=36,rst=-1"_s, 71}, {u"clrc663,spi,ss=17,rst=-1"_s, 125}, {u"clrc663,i2c,addr=43,rst=-1"_s, 280},
            {u"pn5180,spi,ss=17,busy=21,rst=20"_s, 121}, {u"pn7150,i2c,addr=40,irq=21,rst=20"_s, 97}, {u"pn7160,i2c,sda=6,scl=7,addr=41,irq=21,rst=20"_s, 105},
            {u"pn7160,spi,ss=17,irq=21,rst=20"_s, 51}, {u"st25r3916,spi,ss=17,rst=-1"_s, 250},
            {u"st25r3916,spi,ss=22,irq=21,rst=-1"_s, 180}, {u"st25r3916,i2c,addr=80,rst=-1"_s, 353}};
        const QString row = QString::fromLatin1(QTest::currentDataTag());
        QVERIFY(before.contains(row));
        QVERIFY2(key > 0 && key * 10 <= before[row] * 12, qPrintable(QString::number(key)));
        // Second sector: the same with firmware 56
        QVERIFY2(second > 0 && second * 10 <= beforeSecond[row] * 12, qPrintable(QString::number(second)));
        // PN71xx: two discovery periods
        QVERIFY2(lifted > 0 && lifted < (row.startsWith(u"pn71"_s) ? 2500 : 1500), qPrintable(QString::number(lifted)));
    }

    // Two noisy tags: never one of them written
    void noiseSeveralTags()
    {
        fake::Noise noise;
        QMap<QString, int> codes;
        for (uint32_t seed = 1; seed <= 200; seed++) {
            const auto tag = std::make_shared<fake::NoisyTag<fake::Mfc1k>>(&noise, bytes(MfcUid), true);
            const auto other = std::make_shared<fake::NoisyTag<fake::Mfc1k>>(&noise, Bytes{0x12, 0x34, 0x56, 0x78}, true);
            rc()->bus.chip.setTag(tag);
            rc()->bus.chip.addTag(other);
            noise.start(17, seed);
            const QString got = code(request(u"mfcwrite"_s, requests()[u"mfcwrite"_s].required));
            noise.stop();
            QCOMPARE(other->writes, 0);
            codes[got]++;
        }
        qInfo() << "several_tags:" << codes;
    }

    void noiseNfcV_data() { wirings(true); }
    void noiseNfcV()
    {
        startRow();
        if (QTest::currentTestFailed())
            return;
        fake::Noise noise;
        const auto tag = std::make_shared<fake::NoisyTagV>(&noise, bytes(VUid), fake::TagV::Kind::St, 80);
        for (size_t i = 0; i < tag->blocks.size(); i++)
            tag->blocks[i] = {uint8_t(i), 1, 2, 3};
        m_module.putV(tag);
        for (const int percent : {10, 17}) {
            int failed[4] = {};
            uint32_t seed = 1;
            for (int i = 0; i < 300; i++) {
                noise.start(percent, seed++);
                const QJsonObject all = request(u"i15inv"_s);
                failed[0] += code(all) != u"ok"_s;
                QVERIFY(code(all) != u"ok"_s || all["tags"_L1][0]["uid"_L1].toString() == VUid);
                const QJsonObject one = request(u"i15xfer"_s, {{u"data"_s, u"2005"_s}, {u"uid"_s, VUid}});
                failed[1] += code(one) != u"ok"_s;
                QVERIFY(code(one) != u"ok"_s || one["data"_L1].toString() == u"05010203"_s);
                const QJsonObject many = request(u"i15xfer"_s, {{u"data"_s, u"230007"_s}, {u"uid"_s, VUid}});
                failed[2] += code(many) != u"ok"_s;
                QVERIFY(code(many) != u"ok"_s || many["data"_L1].toString().size() == 64);
                // Written once, whatever the answer
                const int writes = tag->writes;
                const QJsonObject write = request(u"i15xfer"_s, {{u"data"_s, u"2106CAFE0001"_s}, {u"uid"_s, VUid}});
                failed[3] += code(write) != u"ok"_s;
                QVERIFY(tag->writes <= writes + 1);
                noise.stop();
                QVERIFY2(QStringList({u"ok"_s, u"write_failed"_s, u"tag_lost"_s}).contains(code(write)), qPrintable(code(write)));
            }
            qInfo("%d %%, 300 each: i15inv %d, one block %d, eight blocks %d, write %d failed", percent, failed[0], failed[1],
                  failed[2], failed[3]);
            for (int i = 0; i < 3; i++)
                QVERIFY(failed[i] <= 3);
        }
    }

    // The search itself wakes it
    void silentTag_data() { wirings(); }
    void silentTag()
    {
        startRow();
        if (QTest::currentTestFailed())
            return;
        const auto tag = std::make_shared<SilentTag<fake::Mfc1k>>(bytes(MfcUid), true);
        m_module.put(tag);
        const QString plain = u"00112233445566778899AABBCCDDEEFF"_s, trailer = u"FFFFFFFFFFFFFF078069FFFFFFFFFFFF"_s;
        const QJsonObject base{{u"uid"_s, MfcUid}, {u"key"_s, QString(12, u'F')}};
        const auto with = [&base](QJsonObject more) {
            for (auto it = base.begin(); it != base.end(); ++it)
                more.insert(it.key(), it.value());
            return more;
        };
        const auto quick = [&](const QString &cmd, const QJsonObject &args) {
            sim::us += 5000000; // PN71xx: a recent activation needs no check
            tag->silent = true;
            const uint32_t before = sim::ms();
            const QString got = code(request(cmd, args));
            return sim::ms() - before < 3000 ? got : u"slow"_s;
        };
        QCOMPARE(quick(u"select"_s, {}), u"ok"_s);
        QCOMPARE(quick(u"mfcread"_s, with({{u"block"_s, 4}, {u"count"_s, 4}})), u"ok"_s);
        QCOMPARE(quick(u"mfcread"_s, with({{u"block"_s, 4}, {u"count"_s, 4}, {u"timeout"_s, 300}})), u"ok"_s);
        QCOMPARE(quick(u"mfcwrite"_s, with({{u"block"_s, 4}, {u"data"_s, plain.repeated(3) + trailer}})), u"ok"_s);
        QCOMPARE(hex(tag->blocks, 64, 64), plain.repeated(3) + trailer);
        QCOMPARE(quick(u"mfcwrite"_s, with({{u"block"_s, 0}, {u"block0"_s, true}, {u"data"_s, u"DEADBEEF220804006263646566676869"_s}})),
                 u"ok"_s);
        const auto ultra = std::make_shared<SilentTag<fake::Ntag>>(bytes(NtagUid), uint8_t(0x83), uint8_t(0x11));
        m_module.put(ultra);
        ultra->silent = true;
        QCOMPARE(code(request(u"ntagread"_s, {{u"page"_s, 4}, {u"count"_s, 4}})), u"ok"_s);
        sim::us += 5000000;
        ultra->silent = true;
        QCOMPARE(code(request(u"ntagwrite"_s, requests()[u"ntagwrite"_s].required)), u"ok"_s);
        QCOMPARE(hex(ultra->pages, 16, 4), u"01020304"_s);
        sim::us += 5000000;
        ultra->silent = true;
        ultra->commands.clear();
        const QJsonObject raw = request(u"raw"_s, {{u"data"_s, u"3000"_s}, {u"crc"_s, true}, {u"wupa"_s, true}});
        QCOMPARE(code(raw), u"ok"_s);
        QCOMPARE(raw["data"_L1].toString().size(), 36);
        QCOMPARE(ultra->commands.count(fake::withCrc({0x30, 0x00})), 1);
        // Silent for good: nothing sent, same wait
        m_module.put(tag);
        tag->dead = tag->silent = true;
        const Bytes stored = tag->blocks;
        const int writes = tag->writes;
        const uint32_t before = sim::ms();
        QCOMPARE(code(request(u"mfcwrite"_s, with({{u"block"_s, 4}, {u"data"_s, trailer}, {u"timeout"_s, 2000}}))), u"no_tag"_s);
        QVERIFY(sim::ms() - before >= 2000 && sim::ms() - before < 2600);
        const uint32_t start = sim::ms();
        QCOMPARE(code(request(u"raw"_s, {{u"data"_s, u"3000"_s}, {u"crc"_s, true}, {u"wupa"_s, true}})), u"no_tag"_s);
        QVERIFY2(sim::ms() - start < 2500, qPrintable(QString::number(sim::ms() - start)));
        QVERIFY(tag->blocks == stored && tag->writes == writes);
    }

    // Another tag may answer after the field change
    void silentTagSwapped()
    {
        const auto tag = std::make_shared<SilentTag<fake::Mfc1k>>(bytes(MfcUid));
        const auto other = std::make_shared<SilentTag<fake::Mfc1k>>(Bytes{0xDE, 0xAD, 0x11, 0x22});
        rc()->bus.chip.setTag(tag);
        rc()->bus.chip.addTag(other);
        const Bytes before = other->blocks;
        for (const bool both : {false, true}) {
            tag->silent = other->silent = true;
            tag->dead = !both;
            QCOMPARE(code(request(u"mfcwrite"_s, requests()[u"mfcwrite"_s].required)), both ? u"several_tags"_s : u"tag_mismatch"_s);
        }
        QVERIFY(other->blocks == before);
        QCOMPARE(tag->writes + other->writes, 0);
    }

    // Lost settings that no check covers
    void protocolLost()
    {
        start(Wirings[4]);
        classic();
        const QJsonObject read = requests()[u"mfcread"_s].required;
        QCOMPARE(code(request(u"mfcread"_s, read)), u"ok"_s);
        std::static_pointer_cast<fake::Clrc663Spi>(m_module.wires)->bus.chip.rxProto = 5;
        QCOMPARE(code(request(u"mfcread"_s, read)), u"ok"_s);
    }

    // An open session or password needs the field
    void fieldStaysOn()
    {
        // The regular chip check comes first
        QCOMPARE(code(request(u"select"_s, {{u"timeout"_s, 100}})), u"no_tag"_s);
        const auto tag = std::make_shared<SilentTag<fake::Mfc1k>>(bytes(MfcUid));
        m_module.put(tag);
        QCOMPARE(code(request(u"field"_s, {{u"on"_s, true}})), u"ok"_s);
        tag->silent = true;
        const int powers = tag->powers;
        for (int i = 0; i < 4; i++)
            QCOMPARE(request(u"raw"_s, {{u"data"_s, u"40"_s}, {u"bits"_s, 7}})["data"_L1].toString(), QString());
        QCOMPARE(tag->powers, powers);
        QVERIFY(tag->silent);
        start(Wirings[4]);
        const auto slix = fake::slix2();
        m_module.putV(slix);
        QCOMPARE(code(request(u"i15xfer"_s, {{u"uid"_s, VUid}, {u"data"_s, u"2005"_s}})), u"ok"_s);
        slix->authed.insert(1);
        slix->deafTo = 0x20;
        QCOMPARE(code(request(u"i15xfer"_s, {{u"uid"_s, VUid}, {u"data"_s, u"2005"_s}})), u"read_failed"_s);
        slix->gone = true;
        QCOMPARE(code(request(u"i15xfer"_s, {{u"uid"_s, VUid}, {u"data"_s, u"2005"_s}, {u"timeout"_s, 500}})), u"no_tag"_s);
        QVERIFY(slix->authed.count(1));
    }

    void chipDropsOut()
    {
        ntag();
        QCOMPARE(code(request(u"select"_s)), u"ok"_s);
        rc()->bus.absent = true;
        sim::us += 50000000;
        QCOMPARE(code(request(u"select"_s, {{u"timeout"_s, 500}})), u"no_reader"_s);
        QCOMPARE(request(u"ping"_s)["readers"_L1].toArray(), (QJsonArray{QJsonObject()}));
        rc()->bus.absent = false;
        QCOMPARE(code(request(u"select"_s)), u"ok"_s);
    }
};

QTEST_GUILESS_MAIN(TestSketch)
#include "tst_sketch.moc"

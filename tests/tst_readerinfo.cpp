#include "core/protocol.h"
#include "core/readerinfo.h"

#include <QJsonDocument>
#include <QTest>

#include <limits>

using namespace Qt::StringLiterals;

class TestReaderInfo : public QObject
{
    Q_OBJECT

private slots:
    void defaultIsInvalid();
    void allFields();
    void oldFirmware_data();
    void oldFirmware();
    void protocolValue_data();
    void protocolValue();
    void invalidLists();
    void limitValue_data();
    void limitValue();
    void boardValue_data();
    void boardValue();
    void readerEntries_data();
    void readerEntries();
    void hasRfChecksIndex();
    void noNfcV();
    void rawAbilities();
    void readerBus();

private:
    static QJsonObject json(const QByteArray &text);
};

QJsonObject TestReaderInfo::json(const QByteArray &text)
{
    return QJsonDocument::fromJson(text).object();
}

void TestReaderInfo::defaultIsInvalid()
{
    const ReaderInfo info;
    QVERIFY(!info.isValid());
    QVERIFY(!info.isSupported());
    QVERIFY(!info.hasChip());
    QCOMPARE(info.maxLine(), ReaderInfo::DefaultLimit);
    QCOMPARE(info.maxData(), ReaderInfo::DefaultLimit);
    QVERIFY(!info.supports(proto::str(SP_CMD_PING)));
    QVERIFY(info.board().isEmpty());
}

void TestReaderInfo::allFields()
{
    const ReaderInfo info = ReaderInfo::fromMessage(json(
        R"({"status":"ready","device":"OmniSpool-ESP8266","fw":32,"proto":16,"mcu":"ESP8266",)"
        R"("cmds":["ping","subscribe","scan"],)"
        R"("readers":[{"chip":"MFRC522","ver":"92","rf":["14a"]},)"
        R"({"chip":"PN5180","rf":["14a","15693"]}],"chips":["mfrc522","pn5180"],)"
        R"("maxline":4096,"maxdata":512,"events":["progress"]})"));
    QVERIFY(info.isValid());
    QVERIFY(info.isSupported());
    QCOMPARE(info.protocol(), 16);
    QCOMPARE(info.firmware(), 32);
    QCOMPARE(info.device(), u"OmniSpool-ESP8266"_s);
    QCOMPARE(info.mcu(), u"ESP8266"_s);
    QVERIFY(info.hasMcu());
    QVERIFY(ReaderInfo::fromMessage(json(R"({"proto":16,"mcu":""})")).hasMcu());
    QVERIFY(!ReaderInfo::fromMessage(json(R"({"proto":16,"mcu":5})")).hasMcu());
    QVERIFY(!ReaderInfo::fromMessage(json(R"({"proto":16})")).hasMcu());
    // General firmware: no board
    QVERIFY(info.board().isEmpty());
    QCOMPARE(info.commands(), QStringList({u"ping"_s, u"subscribe"_s, u"scan"_s}));
    QVERIFY(info.supports(proto::str(SP_CMD_SUBSCRIBE)));
    QVERIFY(!info.supports(proto::str(SP_CMD_NTAG_READ)));
    QCOMPARE(info.readers().size(), 2);
    QCOMPARE(info.readers().at(0).chip, u"MFRC522"_s);
    QCOMPARE(info.readers().at(0).version, u"92"_s);
    QVERIFY(info.hasRf(proto::str(SP_RF_14A)));
    QVERIFY(!info.hasRf(proto::str(SP_RF_15693)));
    QVERIFY(info.hasRf(proto::str(SP_RF_15693), 1));
    QCOMPARE(info.chips(), QStringList({u"mfrc522"_s, u"pn5180"_s}));
    QCOMPARE(info.maxLine(), 4096);
    QCOMPARE(info.maxData(), 512);
    QVERIFY(info.hasEvent(proto::str(SP_EV_PROGRESS)));
}

// Never released firmware: recognized, not used
void TestReaderInfo::oldFirmware_data()
{
    QTest::addColumn<QByteArray>("message");
    QTest::addColumn<bool>("supported");
    QTest::newRow("no proto") << QByteArray(R"({"status":"ready","fw":9})") << false;
    QTest::newRow("protocol 2") << QByteArray(R"({"status":"ok","fw":10,"proto":2})") << false;
    QTest::newRow("protocol 15") << QByteArray(R"({"status":"ok","fw":31,"proto":15})") << false;
    QTest::newRow("protocol 16") << QByteArray(R"({"status":"ok","fw":32,"proto":16})") << true;
    QTest::newRow("protocol 17") << QByteArray(R"({"status":"ok","fw":40,"proto":17})") << true;
}

void TestReaderInfo::oldFirmware()
{
    QFETCH(QByteArray, message);
    QFETCH(bool, supported);
    const ReaderInfo info = ReaderInfo::fromMessage(QJsonDocument::fromJson(message).object());
    QVERIFY(info.isValid());
    QVERIFY(info.firmware() > 0);
    QCOMPARE(info.isSupported(), supported);
    // Nothing is assumed about missing fields
    QVERIFY(info.commands().isEmpty());
    QVERIFY(info.readers().isEmpty());
    QVERIFY(!info.hasChip());
    QVERIFY(info.chips().isEmpty());
    QVERIFY(info.events().isEmpty());
}

void TestReaderInfo::protocolValue_data()
{
    QTest::addColumn<QByteArray>("message");
    QTest::addColumn<int>("protocol");
    QTest::newRow("3") << QByteArray(R"({"proto":3})") << 3;
    QTest::newRow("future 7") << QByteArray(R"({"proto":7})") << 7;
    QTest::newRow("string") << QByteArray(R"({"proto":"3"})") << 1;
    QTest::newRow("zero") << QByteArray(R"({"proto":0})") << 1;
    QTest::newRow("negative") << QByteArray(R"({"proto":-2})") << 1;
    QTest::newRow("fraction") << QByteArray(R"({"proto":2.5})") << 1;
}

void TestReaderInfo::protocolValue()
{
    QFETCH(QByteArray, message);
    QFETCH(int, protocol);
    QCOMPARE(ReaderInfo::fromMessage(QJsonDocument::fromJson(message).object()).protocol(),
             protocol);
}

void TestReaderInfo::invalidLists()
{
    // Wrong types are empty, wrong entries dropped
    const ReaderInfo info = ReaderInfo::fromMessage(
        json(R"({"proto":16,"cmds":"ping","chips":{"a":1},"events":[1,"progress",null]})"));
    QVERIFY(info.commands().isEmpty());
    QVERIFY(info.chips().isEmpty());
    QCOMPARE(info.events(), QStringList{u"progress"_s});

    const ReaderInfo mixed = ReaderInfo::fromMessage(
        json(R"({"proto":16,"cmds":["ping",5,"scan"],"chips":[null,"pn532"]})"));
    QCOMPARE(mixed.commands(), QStringList({u"ping"_s, u"scan"_s}));
    QCOMPARE(mixed.chips(), QStringList{u"pn532"_s});
}

void TestReaderInfo::limitValue_data()
{
    QTest::addColumn<QByteArray>("value");
    QTest::addColumn<int>("limit");
    QTest::newRow("valid") << "512"_ba << 512;
    QTest::newRow("one") << "1"_ba << 1;
    QTest::newRow("huge") << "1e12"_ba << std::numeric_limits<int>::max();
    QTest::newRow("over int") << "4294967296"_ba << std::numeric_limits<int>::max();
    QTest::newRow("no integer") << "1e300"_ba << ReaderInfo::DefaultLimit;
    QTest::newRow("zero") << "0"_ba << ReaderInfo::DefaultLimit;
    QTest::newRow("negative") << "-5"_ba << ReaderInfo::DefaultLimit;
    QTest::newRow("fraction") << "100.5"_ba << ReaderInfo::DefaultLimit;
    QTest::newRow("string") << "\"100\""_ba << ReaderInfo::DefaultLimit;
    QTest::newRow("null") << "null"_ba << ReaderInfo::DefaultLimit;
}

void TestReaderInfo::limitValue()
{
    QFETCH(QByteArray, value);
    QFETCH(int, limit);
    const ReaderInfo line = ReaderInfo::fromMessage(json("{\"maxline\":" + value + '}'));
    QCOMPARE(line.maxLine(), limit);
    QCOMPARE(line.maxData(), ReaderInfo::DefaultLimit);
    const ReaderInfo data = ReaderInfo::fromMessage(json("{\"maxdata\":" + value + '}'));
    QCOMPARE(data.maxData(), limit);
    QCOMPARE(data.maxLine(), ReaderInfo::DefaultLimit);
}

// Protocol 19: image id of one-board builds
void TestReaderInfo::boardValue_data()
{
    QTest::addColumn<QByteArray>("value");
    QTest::addColumn<QString>("board");
    QTest::newRow("board image") << "\"esp32s3_lcdwiki_es3c40p\""_ba << u"esp32s3_lcdwiki_es3c40p"_s;
    QTest::newRow("unknown, kept as sent") << "\"Some-Board\""_ba << u"Some-Board"_s;
    QTest::newRow("empty") << "\"\""_ba << QString();
    QTest::newRow("null") << "null"_ba << QString();
    QTest::newRow("number") << "5"_ba << QString();
    QTest::newRow("list") << "[\"x\"]"_ba << QString();
    QTest::newRow("object") << "{}"_ba << QString();
}

void TestReaderInfo::boardValue()
{
    QFETCH(QByteArray, value);
    QFETCH(QString, board);
    const ReaderInfo info = ReaderInfo::fromMessage(json("{\"mcu\":\"ESP32-S3\",\"board\":" + value + '}'));
    QCOMPARE(info.board(), board);
    QCOMPARE(info.mcu(), u"ESP32-S3"_s);
    QVERIFY(ReaderInfo::fromMessage(json(R"({"mcu":"ESP32-S3"})")).board().isEmpty());
}

// The index is the slot
void TestReaderInfo::readerEntries_data()
{
    QTest::addColumn<QByteArray>("message");
    QTest::addColumn<QStringList>("chips");
    QTest::addColumn<bool>("hasChip");
    QTest::newRow("missing") << QByteArray(R"({"proto":16})") << QStringList() << false;
    QTest::newRow("not a list") << QByteArray(R"({"readers":"PN532"})") << QStringList() << false;
    QTest::newRow("empty list") << QByteArray(R"({"readers":[]})") << QStringList() << false;
    QTest::newRow("no chip found") << QByteArray(R"({"readers":[{}]})") << QStringList{QString()}
                                   << false;
    QTest::newRow("second slot only") << QByteArray(R"({"readers":[{},{"chip":"PN532"}]})")
                                      << QStringList({QString(), u"PN532"_s}) << false;
    QTest::newRow("first slot only") << QByteArray(R"({"readers":[{"chip":"PN532"},{}]})")
                                     << QStringList({u"PN532"_s, QString()}) << true;
    QTest::newRow("bad entries keep their slot")
        << QByteArray(R"({"readers":[{"chip":5},"x",{"rf":["14a"]},{"chip":"PN532"}]})")
        << QStringList({QString(), QString(), QString(), u"PN532"_s}) << false;
}

void TestReaderInfo::readerEntries()
{
    QFETCH(QByteArray, message);
    QFETCH(QStringList, chips);
    QFETCH(bool, hasChip);
    const ReaderInfo info = ReaderInfo::fromMessage(QJsonDocument::fromJson(message).object());
    QStringList actual;
    for (const ReaderInfo::Frontend &f : info.readers())
        actual << f.chip;
    QCOMPARE(actual, chips);
    QCOMPARE(info.hasChip(), hasChip);
    QCOMPARE(info.hasChip(int(chips.size()) - 1), !chips.isEmpty() && !chips.last().isEmpty());
    QVERIFY(!info.hasChip(int(chips.size())));
    QVERIFY(!info.hasChip(-1));
}

void TestReaderInfo::hasRfChecksIndex()
{
    const ReaderInfo info = ReaderInfo::fromMessage(
        json(R"({"readers":[{"chip":"PN532","rf":"14a"},{"chip":"PN5180","rf":["15693"]}]})"));
    QVERIFY(!info.hasRf(proto::str(SP_RF_14A), 0)); // "rf" not a list
    QVERIFY(info.hasRf(proto::str(SP_RF_15693), 1));
    QVERIFY(!info.hasRf(proto::str(SP_RF_15693), 2));
    QVERIFY(!info.hasRf(proto::str(SP_RF_15693), -1));
}

// Optional, a string or nothing
void TestReaderInfo::readerBus()
{
    const ReaderInfo info = ReaderInfo::fromMessage(json(
        R"({"readers":[{"chip":"MFRC522","bus":"i2c"},{"chip":"MFRC522"},{"chip":"PN532","bus":3}]})"));
    QCOMPARE(info.readers().size(), 3);
    QCOMPARE(info.readers()[0].bus, u"i2c"_s);
    QVERIFY(info.readers()[1].bus.isEmpty());
    QVERIFY(info.readers()[2].bus.isEmpty());
}

void TestReaderInfo::noNfcV()
{
    const auto reason = [](const char *readers) {
        const QByteArray line = QByteArray(R"({"status":"ready","fw":39,"readers":)") + readers + '}';
        return ReaderInfo::fromMessage(QJsonDocument::fromJson(line).object()).noNfcV();
    };
    QVERIFY(ReaderInfo().noNfcV().isEmpty());
    QVERIFY(reason("[]").isEmpty());
    QVERIFY(reason(R"([{"chip":"PN5180","rf":["14a","15693"]}])").isEmpty());
    QVERIFY(reason(R"([{"chip":"MFRC522","rf":["14a"]}])").contains(u"MFRC522"_s));
}

void TestReaderInfo::rawAbilities()
{
    const ReaderInfo info = ReaderInfo::fromMessage(json(
        R"({"readers":[{"chip":"MFRC522","raw":["crc","bits","nocrc","future"]},)"
        R"({"chip":"PN532","raw":"bits"},{"chip":"PN5180","raw":[1,"nocrc"]},)"
        R"({"chip":"CLRC663","raw":["crc"]},{"chip":"X"}]})"));
    QVERIFY(info.hasRaw(proto::str(SP_RAW_CRC)));
    QVERIFY(info.hasRaw(proto::str(SP_RAW_BITS), 0));
    QVERIFY(info.hasRaw(proto::str(SP_RAW_NOCRC), 0));
    QVERIFY(info.hasRaw(QLatin1StringView("future"), 0));
    QVERIFY(!info.hasRaw(proto::str(SP_RAW_BITS), 1)); // "raw" not a list
    QVERIFY(!info.hasRaw(proto::str(SP_RAW_BITS), 2));
    QVERIFY(info.hasRaw(proto::str(SP_RAW_CRC), 3));
    QVERIFY(!info.hasRaw(proto::str(SP_RAW_CRC), 4)); // none named: none
    QVERIFY(!info.hasRaw(proto::str(SP_RAW_BITS), 5));
    QVERIFY(!info.hasRaw(proto::str(SP_RAW_BITS), -1));
    const QList<bool> full{true, false, false, false, false, false};
    for (int i = 0; i < full.size(); ++i)
        QCOMPARE(info.hasFullRaw(i), full.at(i));
}

QTEST_GUILESS_MAIN(TestReaderInfo)
#include "tst_readerinfo.moc"

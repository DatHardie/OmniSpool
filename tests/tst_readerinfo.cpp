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
    void protocol3Fields();
    void legacyDefaults_data();
    void legacyDefaults();
    void protocolValue_data();
    void protocolValue();
    void invalidLists();
    void maxLineValue_data();
    void maxLineValue();
    void readerEntries_data();
    void readerEntries();
    void hasRfChecksIndex();
    void rawAbilities();
    void readerBus();

private:
    static QJsonObject json(const char *text);
};

QJsonObject TestReaderInfo::json(const char *text)
{
    return QJsonDocument::fromJson(QByteArray(text)).object();
}

void TestReaderInfo::defaultIsInvalid()
{
    const ReaderInfo info;
    QVERIFY(!info.isValid());
    QCOMPARE(info.maxLine(), ReaderInfo::LegacyMaxLine);
    QVERIFY(!info.supports(proto::str(SP_CMD_PING)));
}

void TestReaderInfo::protocol3Fields()
{
    const ReaderInfo info = ReaderInfo::fromMessage(json(
        R"({"status":"ready","device":"OmniSpool-ESP8266","fw":11,"proto":3,"mcu":"ESP8266",)"
        R"("cmds":["ping","subscribe","scan"],)"
        R"("readers":[{"chip":"MFRC522","ver":"92","rf":["14a"]},)"
        R"({"chip":"PN5180","rf":["14a","15693"]}],)"
        R"("maxline":4096,"enc":["hex","b64"],"events":["progress"],"opts":["reader","timeout"]})"));
    QVERIFY(info.isValid());
    QCOMPARE(info.protocol(), 3);
    QCOMPARE(info.firmware(), 11);
    QCOMPARE(info.device(), u"OmniSpool-ESP8266"_s);
    QCOMPARE(info.mcu(), u"ESP8266"_s);
    QCOMPARE(info.commands(), QStringList({u"ping"_s, u"subscribe"_s, u"scan"_s}));
    QVERIFY(info.supports(proto::str(SP_CMD_SUBSCRIBE)));
    QVERIFY(!info.supports(proto::str(SP_CMD_NTAG_READ)));
    QCOMPARE(info.readers().size(), 2);
    QCOMPARE(info.readers().at(0).chip, u"MFRC522"_s);
    QCOMPARE(info.readers().at(0).version, u"92"_s);
    QVERIFY(info.hasRf(proto::str(SP_RF_14A)));
    QVERIFY(!info.hasRf(proto::str(SP_RF_15693)));
    QVERIFY(info.hasRf(proto::str(SP_RF_15693), 1));
    QCOMPARE(info.maxLine(), 4096);
    QVERIFY(info.hasEncoding(proto::str(SP_ENC_B64)));
    QVERIFY(info.hasEvent(proto::str(SP_EV_PROGRESS)));
    QVERIFY(info.hasOption(proto::str(SP_KEY_TIMEOUT)));
    QVERIFY(!info.hasOption(proto::str(SP_KEY_ENC)));
}

void TestReaderInfo::legacyDefaults_data()
{
    QTest::addColumn<QByteArray>("message");
    QTest::addColumn<int>("protocol");
    QTest::addColumn<bool>("ntag");
    QTest::newRow("no proto") << QByteArray(R"({"status":"ready","fw":9})") << 1 << false;
    QTest::newRow("protocol 2") << QByteArray(R"({"status":"ok","fw":10,"proto":2})") << 2
                                << true;
}

void TestReaderInfo::legacyDefaults()
{
    QFETCH(QByteArray, message);
    QFETCH(int, protocol);
    QFETCH(bool, ntag);
    const ReaderInfo info = ReaderInfo::fromMessage(QJsonDocument::fromJson(message).object());
    QVERIFY(info.isValid());
    QCOMPARE(info.protocol(), protocol);
    QVERIFY(info.supports(proto::str(SP_CMD_PING)));
    QVERIFY(info.supports(proto::str(SP_CMD_BAMBU_WRITE)));
    QCOMPARE(info.supports(proto::str(SP_CMD_NTAG_READ)), ntag);
    QVERIFY(!info.supports(proto::str(SP_CMD_SUBSCRIBE)));
    QCOMPARE(info.readers().size(), 1);
    QCOMPARE(info.readers().at(0).chip, u"MFRC522"_s);
    QVERIFY(info.hasRf(proto::str(SP_RF_14A)));
    QCOMPARE(info.maxLine(), ReaderInfo::LegacyMaxLine);
    QCOMPARE(info.encodings(), QStringList{u"hex"_s});
    QVERIFY(info.events().isEmpty());
    QVERIFY(info.options().isEmpty());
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
    // Wrong types fall back to defaults, wrong entries are dropped
    const ReaderInfo info = ReaderInfo::fromMessage(json(
        R"({"proto":3,"cmds":"ping","enc":"b64","events":[1,"progress",null],"opts":{"a":1}})"));
    QVERIFY(info.supports(proto::str(SP_CMD_NTAG_READ)));
    QVERIFY(!info.supports(proto::str(SP_CMD_SUBSCRIBE)));
    QCOMPARE(info.encodings(), QStringList{u"hex"_s});
    QCOMPARE(info.events(), QStringList{u"progress"_s});
    QVERIFY(info.options().isEmpty());

    const ReaderInfo mixed = ReaderInfo::fromMessage(
        json(R"({"proto":3,"cmds":["ping",5,"scan"],"enc":["b64"]})"));
    QCOMPARE(mixed.commands(), QStringList({u"ping"_s, u"scan"_s}));
    QCOMPARE(mixed.encodings(), QStringList({u"hex"_s, u"b64"_s}));
}

void TestReaderInfo::maxLineValue_data()
{
    QTest::addColumn<QByteArray>("message");
    QTest::addColumn<int>("maxLine");
    QTest::newRow("valid") << QByteArray(R"({"maxline":512})") << 512;
    QTest::newRow("one") << QByteArray(R"({"maxline":1})") << 1;
    QTest::newRow("huge") << QByteArray(R"({"maxline":1e12})") << std::numeric_limits<int>::max();
    QTest::newRow("zero") << QByteArray(R"({"maxline":0})") << ReaderInfo::LegacyMaxLine;
    QTest::newRow("negative") << QByteArray(R"({"maxline":-5})") << ReaderInfo::LegacyMaxLine;
    QTest::newRow("fraction") << QByteArray(R"({"maxline":100.5})") << ReaderInfo::LegacyMaxLine;
    QTest::newRow("string") << QByteArray(R"({"maxline":"100"})") << ReaderInfo::LegacyMaxLine;
    QTest::newRow("missing") << QByteArray(R"({"proto":3})") << ReaderInfo::LegacyMaxLine;
}

void TestReaderInfo::maxLineValue()
{
    QFETCH(QByteArray, message);
    QFETCH(int, maxLine);
    QCOMPARE(ReaderInfo::fromMessage(QJsonDocument::fromJson(message).object()).maxLine(),
             maxLine);
}

void TestReaderInfo::readerEntries_data()
{
    QTest::addColumn<QByteArray>("message");
    QTest::addColumn<QStringList>("chips");
    QTest::newRow("missing: one MFRC522") << QByteArray(R"({"proto":3})")
                                          << QStringList{u"MFRC522"_s};
    QTest::newRow("not a list: one MFRC522") << QByteArray(R"({"readers":"PN532"})")
                                             << QStringList{u"MFRC522"_s};
    QTest::newRow("empty list") << QByteArray(R"({"readers":[]})") << QStringList();
    QTest::newRow("bad entries dropped")
        << QByteArray(R"({"readers":[{"chip":5},"x",{"rf":["14a"]},{"chip":"PN532"}]})")
        << QStringList{u"PN532"_s};
}

void TestReaderInfo::readerEntries()
{
    QFETCH(QByteArray, message);
    QFETCH(QStringList, chips);
    const ReaderInfo info = ReaderInfo::fromMessage(QJsonDocument::fromJson(message).object());
    QStringList actual;
    for (const ReaderInfo::Frontend &f : info.readers())
        actual << f.chip;
    QCOMPARE(actual, chips);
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

// Protocol 10: optional, a string or nothing
void TestReaderInfo::readerBus()
{
    const ReaderInfo info = ReaderInfo::fromMessage(json(
        R"({"readers":[{"chip":"MFRC522","bus":"i2c"},{"chip":"MFRC522"},{"chip":"PN532","bus":3}]})"));
    QCOMPARE(info.readers().size(), 3);
    QCOMPARE(info.readers()[0].bus, u"i2c"_s);
    QVERIFY(info.readers()[1].bus.isEmpty());
    QVERIFY(info.readers()[2].bus.isEmpty());
}

void TestReaderInfo::rawAbilities()
{
    const ReaderInfo info = ReaderInfo::fromMessage(json(
        R"({"readers":[{"chip":"MFRC522","rf":["14a"],"raw":["bits","nocrc","future"]},)"
        R"({"chip":"PN532","rf":["14a"],"raw":"bits"},{"chip":"PN5180","rf":["15693"],"raw":[1,"nocrc"]}]})"));
    QVERIFY(info.hasRaw(proto::str(SP_RAW_BITS), 0));
    QVERIFY(info.hasRaw(proto::str(SP_RAW_NOCRC), 0));
    QVERIFY(info.hasRaw(QLatin1StringView("future"), 0));
    QVERIFY(!info.hasRaw(proto::str(SP_RAW_BITS), 1)); // "raw" not a list
    QVERIFY(!info.hasRaw(proto::str(SP_RAW_BITS), 2));
    QVERIFY(!info.hasRaw(proto::str(SP_RAW_BITS), 3));
    QVERIFY(!info.hasRaw(proto::str(SP_RAW_BITS), -1));
    // Older firmware: no raw abilities
    const ReaderInfo old = ReaderInfo::fromMessage(json(R"({"fw":11,"proto":3})"));
    QVERIFY(!old.hasRaw(proto::str(SP_RAW_BITS)));
    QCOMPARE(old.readers().size(), 1);
    QVERIFY(old.readers().at(0).raw.isEmpty());
}

QTEST_GUILESS_MAIN(TestReaderInfo)
#include "tst_readerinfo.moc"

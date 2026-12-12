#include "cli/cli.h"
#include "core/bambudumpstore.h"
#include "core/mfc.h"
#include "core/ndef.h"
#include "core/openspool.h"
#include "core/protocol.h"
#include "fakeclassic.h"
#include "fakentag.h"
#include "loopbackdevice.h"

#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>
#include <QTextStream>
#include <QTimer>

#include <functional>

using namespace Qt::StringLiterals;

namespace {

// Identification of the tested reader, firmware 19
const char *const Fw19 =
    R"({"device":"OmniSpool-ESP8266","fw":19,"proto":7,"mcu":"ESP8266",)"
    R"("cmds":["ping","subscribe","scan","ntagread","ntagwrite","ntagprotect","ntagunprotect",)"
    R"("ntaglock","select","mfcread","mfcwrite","raw","field","mfcwprobe"],)"
    R"("readers":[{"chip":"MFRC522","ver":"92","rf":["14a"],"raw":["bits","nocrc"]}],)"
    R"("maxline":300,"enc":["hex"],"events":["progress"],)"
    R"("opts":["reader","timeout","block0","page","count"]})";
// Protocol 8: scan takes keys
QJsonObject fw20()
{
    QJsonObject o = QJsonDocument::fromJson(Fw19).object();
    o.insert(u"fw"_s, 20);
    o.insert(u"proto"_s, 8);
    QJsonArray opts = o.value(u"opts"_s).toArray();
    opts.append(u"keys"_s);
    o.insert(u"opts"_s, opts);
    return o;
}
// Before select and scan
const char *const Fw11 = R"({"device":"OmniSpool","fw":11,"proto":2,"cmds":["ping","ntagread"]})";

QJsonObject object(const char *json)
{
    return QJsonDocument::fromJson(json).object();
}

} // namespace

// Answers reader commands like the firmware
class Responder : public QObject
{
public:
    Responder(LoopbackDevice *device, const QJsonObject &identity)
        : m_device(device)
        , identity(identity)
    {
        connect(&m_timer, &QTimer::timeout, this, &Responder::tick);
        m_timer.start(1);
    }

    QJsonObject identity;
    std::function<QJsonObject(const QJsonObject &)> tag; // empty: no tag
    QStringList commands;
    QList<QJsonObject> sent; // full commands, in order
    bool silent = false;

private:
    void feed(QJsonObject reply)
    {
        m_device->feed(QJsonDocument(reply).toJson(QJsonDocument::Compact) + '\n');
    }
    void tick()
    {
        const QByteArray written = m_device->takeWritten();
        if (silent)
            return;
        if (!m_greeted) {
            m_greeted = true;
            QJsonObject ready = identity;
            ready.insert(u"status"_s, u"ready"_s);
            feed(ready);
        }
        for (const QByteArray &line : written.split('\n')) {
            if (line.trimmed().isEmpty())
                continue;
            const QJsonObject cmd = QJsonDocument::fromJson(line).object();
            const QString name = cmd.value(u"cmd"_s).toString();
            commands << name;
            sent << cmd;
            QJsonObject reply;
            if (name == u"ping"_s) {
                reply = identity;
                reply.insert(u"status"_s, u"ok"_s);
            } else if (name == u"subscribe"_s) {
                reply = {{u"status"_s, u"ok"_s}};
            } else if (tag) {
                reply = tag(cmd);
            } else {
                reply = {{u"status"_s, u"error"_s}, {u"code"_s, u"no_tag"_s},
                         {u"message"_s, u"No tag found"_s}};
            }
            reply.insert(u"id"_s, cmd.value(u"id"_s));
            feed(reply);
        }
    }

    LoopbackDevice *m_device;
    QTimer m_timer;
    bool m_greeted = false;
};

class TestCli : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    void version();
    void capabilities();
    void usageErrors_data();
    void usageErrors();
    void readerCommandNeedsPort();
    void notIdentified();
    void bambuKeys_data();
    void bambuKeys();
    void info();
    void tagInfo();
    void tagInfoErrors();
    void tagScan();
    void tagScanErrors();
    void tagScanWithKeys();
    void tagScanKeysFallBack();
    void ntagDetails();
    void ntagDetailsSplitRead();
    void ntagDetailsErrors();
    void tagAnalyse();
    void openSpoolReadClassic();
    void openSpoolReadNtag();
    void openSpoolReadErrors();
    void bambuRead();
    void bambuReadErrors();
    void openSpoolWriteClassic();
    void openSpoolWriteData();
    void openSpoolWriteInvalid_data();
    void openSpoolWriteInvalid();
    void openSpoolWritePassword();
    void openSpoolWriteLock();
    void openSpoolWriteRefused();
    void openSpoolUnprotect();
    void tagResetQuestions();
    void tagResetOriginal();
    void bambuCloneCuid();
    void bambuCloneArguments();

private:
    struct Run
    {
        int exit = -1;
        QString out;
        QString err;
        QJsonObject json;
    };
    Run run(const QStringList &args, bool withDevice = true, const QString &input = {});
    static void verifyKeys(const QJsonObject &o, const QStringList &keys);
    static void verifyError(const Run &r, int exit, const QString &code);
    static FakeClassic openSpoolCard();
    static FakeClassic bambuCard();
    // Dump file of the Bambu card for the store
    void storeBambuDump(const FakeClassic &tag);

    QTemporaryDir m_dir;
    LoopbackDevice *m_device = nullptr;
    Responder *m_reader = nullptr;
};

void TestCli::initTestCase()
{
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_dir.filePath(u"settings"_s));
    QCoreApplication::setOrganizationName(u"OmniSpoolTest"_s);
    QCoreApplication::setApplicationName(u"OmniSpoolTest"_s);
    QCoreApplication::setApplicationVersion(u"0.0.1"_s);
    qputenv("OMNISPOOL_BAMBU_DUMPS_DIR", m_dir.filePath(u"dumps"_s).toUtf8());
    qputenv("OMNISPOOL_FIRMWARE_DIR", m_dir.filePath(u"no-firmware"_s).toUtf8());
}

void TestCli::init()
{
    QDir(m_dir.filePath(u"scans"_s)).removeRecursively();
    qputenv("OMNISPOOL_BAMBU_SCANS_DIR", m_dir.filePath(u"scans"_s).toUtf8());
    m_device = new LoopbackDevice;
    m_reader = new Responder(m_device, object(Fw19));
}

void TestCli::cleanup()
{
    delete m_reader;
    delete m_device;
}

TestCli::Run TestCli::run(const QStringList &args, bool withDevice, const QString &input)
{
    QString out;
    QString err;
    QString inText = input;
    QTextStream o(&out);
    QTextStream e(&err);
    QTextStream in(&inText);
    Run r;
    r.exit = cli::run(QStringList{u"omnispool-cli"_s} + args, o, e, withDevice ? m_device : nullptr,
                      &in);
    o.flush();
    e.flush();
    r.out = out;
    r.err = err;
    if (args.contains(u"--json"_s)) {
        QJsonParseError error{};
        r.json = QJsonDocument::fromJson(out.toUtf8(), &error).object();
        // Exactly one JSON object
        if (error.error != QJsonParseError::NoError || out.count(u'\n') != 1)
            qWarning().noquote() << "not one JSON line:" << out;
    }
    return r;
}

// Promised keys exist; new ones may follow
void TestCli::verifyKeys(const QJsonObject &o, const QStringList &keys)
{
    for (const QString &k : keys)
        QVERIFY2(o.contains(k), qPrintable(u"missing key "_s + k));
}

void TestCli::verifyError(const Run &r, int exit, const QString &code)
{
    QCOMPARE(r.exit, exit);
    verifyKeys(r.json, {u"cli"_s, u"command"_s, u"status"_s, u"code"_s, u"message"_s});
    QCOMPARE(r.json.value(u"cli"_s).toInt(), cli::Level);
    QCOMPARE(r.json.value(u"status"_s).toString(), u"error"_s);
    QCOMPARE(r.json.value(u"code"_s).toString(), code);
    QVERIFY(!r.json.contains(u"result"_s));
}

FakeClassic TestCli::openSpoolCard()
{
    FakeClassic tag(64);
    OpenSpoolData d;
    d.type = u"PLA"_s;
    d.brand = u"Acme"_s;
    d.colorHex = u"112233"_s;
    d.minTemp = 190;
    d.maxTemp = 220;
    d.weight = u"1000"_s;
    QString error;
    for (const mfc::Write &w : mfc::planNdef(64, openspool::toNdefMessage(d), mfc::Protection::None,
                                             {}, &error)) {
        tag.handle({{u"cmd"_s, u"mfcwrite"_s}, {u"block"_s, w.block},
                    {u"data"_s, QString::fromLatin1(w.data.toHex())}, {u"key"_s, u"FFFFFFFFFFFF"_s}});
    }
    return tag;
}

FakeClassic TestCli::bambuCard()
{
    FakeClassic tag(64);
    tag.uid = u"C0FFEE01"_s;
    // UID and its BCC
    tag.memory.replace(0, 5, QByteArray::fromHex("C0FFEE01D0"));
    const QList<QByteArray> keysA = BambuDump::deriveKeysA(QByteArray::fromHex("C0FFEE01"));
    for (int s = 0; s < 16; ++s) {
        tag.setTrailer(s, keysA.at(s), QByteArray::fromHex("878787"), 0x69,
                       QByteArray(6, char(0xB0 + s)));
        for (int b = qMax(1, s * 4); b < s * 4 + 3; ++b)
            tag.memory.replace(b * 16, 16, QByteArray(16, char(0x11)));
    }
    return tag;
}

void TestCli::version()
{
    Run r = run({u"version"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(r.out, u"OmniSpool 0.0.1, command-line interface level %1, reader protocol %2\n"_s
                        .arg(cli::Level)
                        .arg(SP_PROTOCOL_VERSION));
    r = run({u"--json"_s, u"version"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(r.json.value(u"status"_s).toString(), u"ok"_s);
    QCOMPARE(r.json.value(u"command"_s).toString(), u"version"_s);
    const QJsonObject res = r.json.value(u"result"_s).toObject();
    verifyKeys(res, {u"app"_s, u"cli"_s, u"protocol"_s});
    QCOMPARE(res.value(u"cli"_s).toInt(), cli::Level);
    QCOMPARE(res.value(u"protocol"_s).toInt(), SP_PROTOCOL_VERSION);
    // Options also after the command
    QCOMPARE(run({u"version"_s, u"--json"_s}).json.value(u"status"_s).toString(), u"ok"_s);
}

void TestCli::capabilities()
{
    const Run r = run({u"--json"_s, u"capabilities"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    const QJsonObject res = r.json.value(u"result"_s).toObject();
    verifyKeys(res, {u"cli"_s, u"commands"_s, u"options"_s, u"questions"_s, u"exit_codes"_s});
    // Never removed: compatibility rule
    QStringList commands;
    for (const QJsonValue &v : res.value(u"commands"_s).toArray())
        commands << v.toString();
    for (const QString &c : {u"version"_s, u"capabilities"_s, u"ports"_s, u"info"_s,
                             u"tag info"_s, u"tag analyse"_s, u"tag scan"_s, u"ntag details"_s,
                             u"openspool read"_s, u"bambu read"_s, u"bambu keys"_s})
        QVERIFY2(commands.contains(c), qPrintable(c));
    QStringList options;
    for (const QJsonValue &v : res.value(u"options"_s).toArray())
        options << v.toString();
    for (const QString &o : {u"help"_s, u"port"_s, u"json"_s, u"timeout"_s, u"uid"_s,
                             u"no-save"_s})
        QVERIFY2(options.contains(o), qPrintable(o));
    const QJsonObject exits = res.value(u"exit_codes"_s).toObject();
    QCOMPARE(exits.value(u"ok"_s).toInt(), 0);
    QCOMPARE(exits.value(u"failed"_s).toInt(), 1);
    QCOMPARE(exits.value(u"usage"_s).toInt(), 2);
    QCOMPARE(exits.value(u"refused"_s).toInt(), 3);
    QCOMPARE(exits.value(u"reader"_s).toInt(), 4);
    QVERIFY(run({u"capabilities"_s}).out.startsWith(u"cli: %1\n"_s.arg(cli::Level)));
    // Level 2: write commands and their questions
    for (const QString &c : {u"openspool write"_s, u"openspool unprotect"_s, u"tag reset"_s,
                             u"bambu clone"_s})
        QVERIFY2(commands.contains(c), qPrintable(c));
    for (const QString &o : {u"confirm"_s, u"data"_s, u"protect"_s, u"password"_s,
                             u"password-stdin"_s, u"dump"_s, u"variant"_s})
        QVERIFY2(options.contains(o), qPrintable(o));
    QStringList questions;
    for (const QJsonValue &v : res.value(u"questions"_s).toArray())
        questions << v.toString();
    QCOMPARE(questions, (QStringList{u"lock-permanent"_s, u"magic-cuid"_s, u"magic-fuid"_s,
                                     u"magic-ufuid"_s, u"reset"_s, u"reset-unrecoverable"_s}));
    QStringList always;
    for (const QJsonValue &v : res.value(u"confirm_required"_s).toArray())
        always << v.toString();
    QCOMPARE(always, (QStringList{u"lock-permanent"_s, u"magic-fuid"_s, u"magic-ufuid"_s,
                                  u"reset-unrecoverable"_s}));
}

void TestCli::usageErrors_data()
{
    QTest::addColumn<QStringList>("args");
    QTest::addColumn<QString>("code");
    QTest::newRow("no command") << QStringList{} << u"missing_argument"_s;
    QTest::newRow("unknown command") << QStringList{u"nonsense"_s} << u"unknown_command"_s;
    QTest::newRow("half command") << QStringList{u"tag"_s} << u"unknown_command"_s;
    QTest::newRow("wrong case") << QStringList{u"Version"_s} << u"unknown_command"_s;
    QTest::newRow("unknown option") << QStringList{u"--bogus"_s, u"version"_s}
                                    << u"unknown_option"_s;
    QTest::newRow("extra argument") << QStringList{u"version"_s, u"now"_s} << u"invalid_argument"_s;
    QTest::newRow("timeout text") << QStringList{u"--timeout"_s, u"abc"_s, u"version"_s}
                                  << u"invalid_argument"_s;
    QTest::newRow("timeout zero") << QStringList{u"--timeout"_s, u"0"_s, u"version"_s}
                                  << u"invalid_argument"_s;
    QTest::newRow("timeout negative") << QStringList{u"--timeout=-5"_s, u"version"_s}
                                      << u"invalid_argument"_s;
    QTest::newRow("port without value") << QStringList{u"version"_s, u"--port"_s}
                                        << u"invalid_argument"_s;
    QTest::newRow("unknown question") << QStringList{u"--confirm"_s, u"yes-to-all"_s, u"version"_s}
                                      << u"invalid_argument"_s;
}

void TestCli::usageErrors()
{
    QFETCH(QStringList, args);
    QFETCH(QString, code);
    const Run r = run(QStringList{u"--json"_s} + args);
    verifyError(r, cli::Usage, code);
    QVERIFY(m_reader->commands.isEmpty()); // nothing sent
    // Text mode: message on stderr only
    const Run t = run(args);
    QCOMPARE(t.exit, int(cli::Usage));
    QVERIFY(t.out.isEmpty());
    QVERIFY(t.err.startsWith(u"Error: "_s));
}

void TestCli::readerCommandNeedsPort()
{
    const Run r = run({u"--json"_s, u"tag"_s, u"info"_s}, false);
    verifyError(r, cli::Usage, u"missing_argument"_s);
    QCOMPARE(r.json.value(u"command"_s).toString(), u"tag info"_s);
    // A port that does not exist
    const Run bad = run({u"--json"_s, u"--port"_s, u"/dev/omnispool-no-such-port"_s, u"info"_s},
                        false);
    verifyError(bad, cli::ReaderProblem, u"connect_failed"_s);
}

void TestCli::notIdentified()
{
    m_reader->silent = true;
    const Run r = run({u"--json"_s, u"info"_s});
    verifyError(r, cli::ReaderProblem, u"not_identified"_s);
}

void TestCli::bambuKeys_data()
{
    QTest::addColumn<QString>("uid");
    QTest::addColumn<QString>("normalized"); // empty: invalid
    QTest::newRow("4 bytes") << u"1DB8FA93"_s << u"1DB8FA93"_s;
    QTest::newRow("lower case") << u"1db8fa93"_s << u"1DB8FA93"_s;
    QTest::newRow("colons") << u"1D:B8:FA:93"_s << u"1DB8FA93"_s;
    QTest::newRow("7 bytes") << u"04A1B2C3D4E5F6"_s << u"04A1B2C3D4E5F6"_s;
    QTest::newRow("10 bytes") << u"00112233445566778899"_s << u"00112233445566778899"_s;
    QTest::newRow("empty") << QString() << QString();
    QTest::newRow("3 bytes") << u"1DB8FA"_s << QString();
    QTest::newRow("odd length") << u"1DB8FA9"_s << QString();
    QTest::newRow("11 bytes") << u"0011223344556677889900"_s << QString();
    QTest::newRow("not hex") << u"1DB8FA9X"_s << QString();
}

void TestCli::bambuKeys()
{
    QFETCH(QString, uid);
    QFETCH(QString, normalized);
    const Run r = run({u"--json"_s, u"bambu"_s, u"keys"_s, u"--uid"_s, uid});
    if (normalized.isEmpty()) {
        verifyError(r, cli::Usage, u"invalid_argument"_s);
        return;
    }
    QCOMPARE(r.exit, int(cli::Ok));
    const QJsonObject res = r.json.value(u"result"_s).toObject();
    verifyKeys(res, {u"uid"_s, u"keys_a"_s});
    QCOMPARE(res.value(u"uid"_s).toString(), normalized);
    const QList<QByteArray> keys = BambuDump::deriveKeysA(QByteArray::fromHex(normalized.toLatin1()));
    const QJsonArray got = res.value(u"keys_a"_s).toArray();
    QCOMPARE(got.size(), 16);
    for (int i = 0; i < 16; ++i)
        QCOMPARE(got.at(i).toString(), QString::fromLatin1(keys.at(i).toHex().toUpper()));
    QVERIFY(m_reader->commands.isEmpty()); // no reader needed
}

void TestCli::info()
{
    Run r = run({u"--json"_s, u"info"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    const QJsonObject res = r.json.value(u"result"_s).toObject();
    const QJsonObject reader = res.value(u"reader"_s).toObject();
    verifyKeys(reader, {u"device"_s, u"firmware"_s, u"protocol"_s, u"mcu"_s, u"max_line"_s,
                        u"commands"_s, u"readers"_s, u"encodings"_s, u"events"_s, u"options"_s});
    QCOMPARE(reader.value(u"firmware"_s).toInt(), 19);
    QCOMPARE(reader.value(u"protocol"_s).toInt(), 7);
    QCOMPARE(reader.value(u"max_line"_s).toInt(), 300);
    QCOMPARE(reader.value(u"readers"_s).toArray().first().toObject().value(u"chip"_s).toString(),
             u"MFRC522"_s);
    // No shipped firmware: no update
    const QJsonObject update = res.value(u"update"_s).toObject();
    verifyKeys(update, {u"mcu_id"_s, u"shipped_firmware"_s, u"available"_s});
    QCOMPARE(update.value(u"available"_s).toBool(), false);
    // Unknown chip: no update block
    QJsonObject other = object(Fw19);
    other.insert(u"mcu"_s, u"Z80"_s);
    delete m_reader;
    m_reader = new Responder(m_device, other);
    r = run({u"--json"_s, u"info"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    QVERIFY(!r.json.value(u"result"_s).toObject().contains(u"update"_s));
    QVERIFY(run({u"info"_s}).out.startsWith(u"Reader OmniSpool-ESP8266, firmware v19"_s));
}

void TestCli::tagInfo()
{
    FakeClassic tag(64);
    tag.block0Writable = true;
    m_reader->tag = [&](const QJsonObject &cmd) { return tag.handle(cmd); };
    const Run r = run({u"--json"_s, u"tag"_s, u"info"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    const QJsonObject res = r.json.value(u"result"_s).toObject();
    verifyKeys(res, {u"uid"_s, u"type"_s, u"atqa"_s, u"sak"_s, u"chip"_s, u"magic"_s,
                     u"magic_checked"_s, u"modes"_s});
    QCOMPARE(res.value(u"uid"_s).toString(), u"3A1C6DAE"_s);
    QCOMPARE(res.value(u"magic"_s).toArray(), QJsonArray{u"gen2"_s});
    QStringList modes;
    for (const QJsonValue &m : res.value(u"modes"_s).toArray()) {
        verifyKeys(m.toObject(), {u"mode"_s, u"possible"_s, u"note"_s});
        modes << m.toObject().value(u"mode"_s).toString();
    }
    QCOMPARE(modes, (QStringList{u"spoolman"_s, u"openspool"_s, u"openprinttag"_s,
                                 u"bambu_read"_s, u"bambu_clone"_s}));
    QCOMPARE(m_reader->commands.count(u"select"_s), 1);
    const Run t = run({u"tag"_s, u"info"_s});
    QVERIFY(t.out.startsWith(u"MIFARE Classic 1K, UID 3A1C6DAE"_s));
    QVERIFY(t.out.contains(u"\nModes:\n"_s));
}

void TestCli::tagInfoErrors()
{
    // No tag: the reader's code and message
    Run r = run({u"--json"_s, u"tag"_s, u"info"_s});
    verifyError(r, cli::Failed, u"no_tag"_s);
    QCOMPARE(r.json.value(u"message"_s).toString(), u"No tag found"_s);
    QVERIFY(r.err.contains(u"Reader error: No tag found"_s));
    // Text mode: logged once, no second line
    r = run({u"tag"_s, u"info"_s});
    QCOMPARE(r.exit, int(cli::Failed));
    QCOMPARE(r.err.count(u"No tag found"_s), 1);
    // Firmware before select
    delete m_reader;
    m_reader = new Responder(m_device, object(Fw11));
    r = run({u"--json"_s, u"tag"_s, u"info"_s});
    verifyError(r, cli::ReaderProblem, u"not_supported"_s);
    QVERIFY(!m_reader->commands.contains(u"select"_s));
}

void TestCli::tagScan()
{
    // The firmware answers with status "scan"
    m_reader->tag = [](const QJsonObject &cmd) -> QJsonObject {
        if (cmd.value(u"cmd"_s).toString() != u"scan"_s)
            return {{u"status"_s, u"error"_s}, {u"code"_s, u"unknown_command"_s}};
        return QJsonDocument::fromJson(
                   R"({"status":"scan","uid":"3A1C6DAE","type":"MIFARE_1K","sectors":[)"
                   R"({"sector":1,"key":"FFFFFFFFFFFF","slot":"B","read":true,"write":true},)"
                   R"({"sector":2,"key":"D3F7D3F7D3F7","slot":"A","read":true,"write":false},)"
                   R"({"sector":3,"key":"-","slot":"-","read":false,"write":false}]})")
            .object();
    };
    const Run r = run({u"--json"_s, u"tag"_s, u"scan"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    const QJsonObject res = r.json.value(u"result"_s).toObject();
    verifyKeys(res, {u"uid"_s, u"type"_s, u"sectors"_s, u"writable"_s});
    QCOMPARE(res.value(u"writable"_s).toInt(), 1);
    QCOMPARE(res.value(u"sectors"_s).toArray().size(), 3);
    verifyKeys(res.value(u"sectors"_s).toArray().first().toObject(),
               {u"sector"_s, u"key"_s, u"slot"_s, u"read"_s, u"write"_s});
    const Run t = run({u"tag"_s, u"scan"_s});
    QCOMPARE(t.exit, int(cli::Ok));
    QVERIFY(t.out.endsWith(u"1 of 3 sectors writable.\n"_s));
}

void TestCli::tagScanErrors()
{
    Run r = run({u"--json"_s, u"tag"_s, u"scan"_s});
    verifyError(r, cli::Failed, u"no_tag"_s);
    delete m_reader;
    m_reader = new Responder(m_device, object(Fw11));
    r = run({u"--json"_s, u"tag"_s, u"scan"_s});
    verifyError(r, cli::ReaderProblem, u"not_supported"_s);
    QVERIFY(!m_reader->commands.contains(u"scan"_s));
}

void TestCli::tagScanWithKeys()
{
    delete m_reader;
    m_reader = new Responder(m_device, fw20());
    FakeClassic tag = bambuCard();
    m_reader->tag = [&](const QJsonObject &cmd) { return tag.handle(cmd); };
    Run r = run({u"--json"_s, u"tag"_s, u"scan"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    // UID first, then the scan with its keys
    const QStringList order = m_reader->commands.mid(m_reader->commands.indexOf(u"select"_s));
    QCOMPARE(order, (QStringList{u"select"_s, u"scan"_s}));
    const QList<QByteArray> keysA = BambuDump::deriveKeysA(QByteArray::fromHex("C0FFEE01"));
    QString expected;
    for (const QByteArray &k : keysA)
        expected += QString::fromLatin1(k.toHex().toUpper());
    QCOMPARE(tag.scanKeys, expected);
    QCOMPARE(m_reader->sent.last().value(u"keys"_s).toString(), expected);
    const QJsonArray sectors = r.json.value(u"result"_s).toObject().value(u"sectors"_s).toArray();
    QCOMPARE(sectors.size(), 15);
    for (int s = 1; s <= 15; ++s) {
        const QJsonObject e = sectors.at(s - 1).toObject();
        QCOMPARE(e.value(u"key"_s).toString(), QString::fromLatin1(keysA.at(s).toHex().toUpper()));
        QCOMPARE(e.value(u"slot"_s).toString(), u"A"_s);
        QCOMPARE(e.value(u"read"_s).toBool(), true);
        QCOMPARE(e.value(u"write"_s).toBool(), false);
    }
    QVERIFY(r.err.contains(u"Trying the Bambu keys derived from UID C0FFEE01 first."_s));
    const int withKeys = tag.scanAuths;
    // Firmware 19: no keys, nothing found
    tag.scanAuths = 0;
    delete m_reader;
    m_reader = new Responder(m_device, object(Fw19));
    m_reader->tag = [&](const QJsonObject &cmd) { return tag.handle(cmd); };
    r = run({u"--json"_s, u"tag"_s, u"scan"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    QVERIFY(!m_reader->commands.contains(u"select"_s));
    QVERIFY(!m_reader->sent.last().contains(u"keys"_s));
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"writable"_s).toInt(), 0);
    for (const QJsonValue &v : r.json.value(u"result"_s).toObject().value(u"sectors"_s).toArray())
        QCOMPARE(v.toObject().value(u"key"_s).toString(), u"-"_s);
    QVERIFY(tag.scanAuths > withKeys);
}

void TestCli::tagScanKeysFallBack()
{
    delete m_reader;
    m_reader = new Responder(m_device, fw20());
    // Wrong keys: the dictionary still finds the transport key
    FakeClassic plain(64);
    m_reader->tag = [&](const QJsonObject &cmd) { return plain.handle(cmd); };
    Run r = run({u"--json"_s, u"tag"_s, u"scan"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(plain.scanKeys.size(), 192);
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"writable"_s).toInt(), 15);
    for (const QJsonValue &v : r.json.value(u"result"_s).toObject().value(u"sectors"_s).toArray())
        QCOMPARE(v.toObject().value(u"key"_s).toString(), u"FFFFFFFFFFFF"_s);
    // 4K: keys for sectors 0-15 only
    FakeClassic big(256);
    m_reader->tag = [&](const QJsonObject &cmd) { return big.handle(cmd); };
    r = run({u"--json"_s, u"tag"_s, u"scan"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(big.scanKeys.size(), 192);
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"sectors"_s).toArray().size(), 39);
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"writable"_s).toInt(), 39);
    // NTAG: no keys; the reader's error stays
    FakeNtag ntag(u"NTAG213"_s);
    m_reader->tag = [&](const QJsonObject &cmd) { return ntag.handle(cmd); };
    r = run({u"--json"_s, u"tag"_s, u"scan"_s});
    QCOMPARE(r.exit, int(cli::Failed));
    QVERIFY(!m_reader->sent.last().contains(u"keys"_s));
    QCOMPARE(m_reader->sent.last().value(u"cmd"_s).toString(), u"scan"_s);
    // No tag: the error of select
    m_reader->tag = nullptr;
    verifyError(run({u"--json"_s, u"tag"_s, u"scan"_s}), cli::Failed, u"no_tag"_s);
}

void TestCli::ntagDetails()
{
    FakeNtag tag(u"NTAG213"_s);
    m_reader->tag = [&](const QJsonObject &cmd) { return tag.handle(cmd); };
    const Run r = run({u"--json"_s, u"ntag"_s, u"details"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    const QJsonObject res = r.json.value(u"result"_s).toObject();
    verifyKeys(res, {u"uid"_s, u"type"_s, u"pages"_s, u"cc"_s, u"lock"_s, u"auth0"_s, u"access"_s,
                     u"formatted"_s, u"password_protected"_s, u"read_only"_s, u"ndef_capacity"_s,
                     u"ndef"_s, u"data"_s});
    QCOMPARE(res.value(u"type"_s).toString(), u"NTAG213"_s);
    QCOMPARE(res.value(u"pages"_s).toInt(), 45);
    QCOMPARE(res.value(u"data"_s).toString().size(), 36 * 4 * 2);
    verifyKeys(res.value(u"ndef"_s).toObject(), {u"found"_s, u"valid"_s, u"size"_s, u"records"_s});
    QVERIFY(run({u"ntag"_s, u"details"_s}).out.contains(u"Capability container: "_s));
}

void TestCli::ntagDetailsSplitRead()
{
    // Firmware 19: NTAG216 only in page ranges
    FakeNtag tag(u"NTAG216"_s);
    tag.replyLimit = 300;
    m_reader->tag = [&](const QJsonObject &cmd) { return tag.handle(cmd); };
    const Run r = run({u"--json"_s, u"ntag"_s, u"details"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"data"_s).toString(),
             QString::fromLatin1(tag.data.toHex().toUpper()));
    QVERIFY(tag.rangedReads > 1);
}

void TestCli::ntagDetailsErrors()
{
    Run r = run({u"--json"_s, u"ntag"_s, u"details"_s});
    verifyError(r, cli::Failed, u"no_tag"_s);
    // A reply without NTAG data
    m_reader->tag = [](const QJsonObject &) -> QJsonObject {
        return {{u"status"_s, u"ntag"_s}, {u"uid"_s, u"04A1B2C3D4E5F6"_s}};
    };
    r = run({u"--json"_s, u"ntag"_s, u"details"_s});
    verifyError(r, cli::Failed, u"unexpected_reply"_s);
}

void TestCli::tagAnalyse()
{
    FakeClassic tag = openSpoolCard();
    m_reader->tag = [&](const QJsonObject &cmd) { return tag.handle(cmd); };
    const int writes = tag.writes;
    const Run r = run({u"--json"_s, u"tag"_s, u"analyse"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    const QJsonObject res = r.json.value(u"result"_s).toObject();
    verifyKeys(res, {u"tag"_s, u"family"_s, u"content"_s, u"content_detail"_s, u"reset"_s,
                     u"text"_s, u"sectors"_s, u"sectors_open"_s, u"block0_writable"_s});
    QCOMPARE(res.value(u"family"_s).toString(), u"classic"_s);
    QCOMPARE(res.value(u"content"_s).toString(), u"openspool"_s);
    QCOMPARE(res.value(u"sectors_open"_s).toInt(), 16);
    QCOMPARE(res.value(u"reset"_s).toObject().value(u"possible"_s).toBool(), true);
    QCOMPARE(tag.writes, writes); // analysis never writes
    const Run t = run({u"tag"_s, u"analyse"_s});
    QVERIFY(t.out.contains(u"Content:  OpenSpool (PLA, Acme, #112233)"_s));
    // No tag
    m_reader->tag = nullptr;
    verifyError(run({u"--json"_s, u"tag"_s, u"analyse"_s}), cli::Failed, u"failed"_s);
}

void TestCli::openSpoolReadClassic()
{
    FakeClassic tag = openSpoolCard();
    m_reader->tag = [&](const QJsonObject &cmd) { return tag.handle(cmd); };
    const Run r = run({u"--json"_s, u"openspool"_s, u"read"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    const QJsonObject res = r.json.value(u"result"_s).toObject();
    verifyKeys(res, {u"tag"_s, u"protection"_s, u"data"_s});
    QCOMPARE(res.value(u"protection"_s).toString(), u"none"_s);
    QCOMPARE(res.value(u"tag"_s).toObject().value(u"uid"_s).toString(), u"3A1C6DAE"_s);
    const QJsonObject data = res.value(u"data"_s).toObject();
    verifyKeys(data, {u"type"_s, u"brand"_s, u"color_hex"_s, u"min_temp"_s, u"max_temp"_s});
    QCOMPARE(data.value(u"type"_s).toString(), u"PLA"_s);
    QCOMPARE(data.value(u"brand"_s).toString(), u"Acme"_s);
    QCOMPARE(data.value(u"color_hex"_s).toString(), u"112233"_s);
    QCOMPARE(data.value(u"min_temp"_s).toInt(), 190);
    QCOMPARE(data.value(u"weight"_s).toString(), u"1000"_s);
    QVERIFY(!data.contains(u"note"_s)); // optional, not set
    const Run t = run({u"openspool"_s, u"read"_s});
    QVERIFY(t.out.contains(u"brand: Acme\n"_s));
    QVERIFY(t.err.contains(u"OpenSpool data read: Acme PLA, #112233, 190-220 °C."_s));
}

void TestCli::openSpoolReadNtag()
{
    OpenSpoolData d;
    d.type = u"PETG"_s;
    d.brand = u"Acme"_s;
    d.colorHex = u"A1B2C3"_s;
    d.minTemp = 230;
    d.maxTemp = 250;
    FakeNtag tag(u"NTAG215"_s);
    const QByteArray ndef = ndef::wrapTlv(openspool::toNdefMessage(d));
    tag.data.replace(0, ndef.size(), ndef);
    tag.replyLimit = 300;
    m_reader->tag = [&](const QJsonObject &cmd) { return tag.handle(cmd); };
    const Run r = run({u"--json"_s, u"openspool"_s, u"read"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    const QJsonObject res = r.json.value(u"result"_s).toObject();
    QCOMPARE(res.value(u"protection"_s).toString(), u"none"_s);
    QCOMPARE(res.value(u"data"_s).toObject().value(u"color_hex"_s).toString(), u"A1B2C3"_s);
}

void TestCli::openSpoolReadErrors()
{
    // No tag
    Run r = run({u"--json"_s, u"openspool"_s, u"read"_s});
    verifyError(r, cli::Failed, u"no_tag"_s);
    // MIFARE Mini
    FakeClassic mini(20);
    m_reader->tag = [&](const QJsonObject &cmd) { return mini.handle(cmd); };
    r = run({u"--json"_s, u"openspool"_s, u"read"_s});
    verifyError(r, cli::Failed, u"wrong_tag"_s);
    // Formatted NTAG without data
    FakeNtag empty(u"NTAG213"_s);
    m_reader->tag = [&](const QJsonObject &cmd) { return empty.handle(cmd); };
    r = run({u"--json"_s, u"openspool"_s, u"read"_s});
    verifyError(r, cli::Failed, u"no_data"_s);
    QVERIFY(r.json.value(u"message"_s).toString().startsWith(u"No NDEF data on the tag"_s));
    // NDEF that is not OpenSpool
    FakeNtag other(u"NTAG213"_s);
    const QByteArray text = ndef::wrapTlv(QByteArray::fromHex("D101045402656E"));
    other.data.replace(0, text.size(), text);
    m_reader->tag = [&](const QJsonObject &cmd) { return other.handle(cmd); };
    r = run({u"--json"_s, u"openspool"_s, u"read"_s});
    verifyError(r, cli::Failed, u"invalid_data"_s);
}

void TestCli::bambuRead()
{
    FakeClassic tag = bambuCard();
    m_reader->tag = [&](const QJsonObject &cmd) { return tag.handle(cmd); };
    // Firmware 19: select and mfcread with derived keys
    Run r = run({u"--json"_s, u"bambu"_s, u"read"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    QVERIFY(!m_reader->commands.contains(u"bamburead"_s));
    QCOMPARE(m_reader->commands.count(u"mfcread"_s), 16);
    QJsonObject res = r.json.value(u"result"_s).toObject();
    verifyKeys(res, {u"dump"_s, u"stored"_s, u"path"_s});
    QCOMPARE(res.value(u"stored"_s).toString(), u"saved"_s);
    QVERIFY(QFile::exists(res.value(u"path"_s).toString()));
    const QJsonObject dump = res.value(u"dump"_s).toObject();
    verifyKeys(dump, {u"uid"_s, u"material"_s, u"filament_name"_s, u"variant_id"_s,
                      u"color_rgba"_s, u"production_date"_s, u"blocks"_s});
    QCOMPARE(dump.value(u"uid"_s).toString(), u"C0FFEE01"_s);
    QCOMPARE(dump.value(u"blocks"_s).toArray().size(), 64);
    QCOMPARE(dump.value(u"blocks"_s).toArray().at(1).toString(), u"11"_s.repeated(16));
    // Second read: already stored, not saved again
    r = run({u"--json"_s, u"bambu"_s, u"read"_s});
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"stored"_s).toString(),
             u"already_stored"_s);
    // --no-save leaves the scans alone
    QDir(m_dir.filePath(u"scans"_s)).removeRecursively();
    r = run({u"--json"_s, u"--no-save"_s, u"bambu"_s, u"read"_s});
    res = r.json.value(u"result"_s).toObject();
    QCOMPARE(res.value(u"stored"_s).toString(), u"not_saved"_s);
    QCOMPARE(res.value(u"path"_s).toString(), QString());
    QVERIFY(!QDir(m_dir.filePath(u"scans"_s)).exists()
            || QDir(m_dir.filePath(u"scans"_s)).isEmpty());
}

void TestCli::bambuReadErrors()
{
    // Not a Bambu tag: key not accepted
    FakeClassic plain(64);
    m_reader->tag = [&](const QJsonObject &cmd) { return plain.handle(cmd); };
    Run r = run({u"--json"_s, u"bambu"_s, u"read"_s});
    verifyError(r, cli::Failed, u"read_failed"_s);
    QVERIFY(r.json.value(u"message"_s).toString().contains(u"Bambu key not accepted"_s));
    // No tag
    m_reader->tag = nullptr;
    r = run({u"--json"_s, u"bambu"_s, u"read"_s});
    verifyError(r, cli::Failed, u"no_tag"_s);
}

void TestCli::storeBambuDump(const FakeClassic &tag)
{
    QDir().mkpath(m_dir.filePath(u"dumps"_s));
    QJsonArray blocks;
    for (int b = 0; b < 64; ++b)
        blocks.append(QString::fromLatin1(tag.block(b).toHex().toUpper()));
    QFile f(m_dir.filePath(u"dumps/"_s + tag.uid + u".json"_s));
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(QJsonDocument(QJsonObject{{u"uid"_s, tag.uid}, {u"blocks"_s, blocks}}).toJson());
}

void TestCli::openSpoolWriteClassic()
{
    FakeClassic tag(64);
    m_reader->tag = [&](const QJsonObject &cmd) { return tag.handle(cmd); };
    Run r = run({u"--json"_s, u"openspool"_s, u"write"_s, u"--type"_s, u"PETG"_s, u"--brand"_s,
                 u"Acme"_s, u"--color"_s, u"a1b2c3"_s, u"--min-temp"_s, u"230"_s,
                 u"--max-temp"_s, u"250"_s, u"--weight"_s, u"1000"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    const QJsonObject res = r.json.value(u"result"_s).toObject();
    verifyKeys(res, {u"tag"_s, u"protection"_s, u"warnings"_s});
    QCOMPARE(res.value(u"protection"_s).toString(), u"none"_s);
    QCOMPARE(res.value(u"tag"_s).toObject().value(u"uid"_s).toString(), u"3A1C6DAE"_s);
    QVERIFY(r.err.contains(u"Blank tag, formatting it for NDEF."_s));
    QVERIFY(r.err.contains(u"OpenSpool data written to the MIFARE Classic tag (UID 3A1C6DAE)."_s));
    // Read back
    r = run({u"--json"_s, u"openspool"_s, u"read"_s});
    const QJsonObject data = r.json.value(u"result"_s).toObject().value(u"data"_s).toObject();
    QCOMPARE(data.value(u"type"_s).toString(), u"PETG"_s);
    QCOMPARE(data.value(u"color_hex"_s).toString(), u"A1B2C3"_s);
    QCOMPARE(data.value(u"min_temp"_s).toInt(), 230);
    QCOMPARE(data.value(u"weight"_s).toString(), u"1000"_s);
}

void TestCli::openSpoolWriteData()
{
    FakeClassic source = openSpoolCard();
    m_reader->tag = [&](const QJsonObject &cmd) { return source.handle(cmd); };
    const Run read = run({u"--json"_s, u"openspool"_s, u"read"_s});
    QCOMPARE(read.exit, int(cli::Ok));
    // Read output as input, from a file
    const QString file = m_dir.filePath(u"read.json"_s);
    QFile f(file);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(read.out.toUtf8());
    f.close();
    FakeClassic target(64);
    target.uid = u"11223344"_s;
    target.memory.replace(0, 4, QByteArray::fromHex("11223344"));
    m_reader->tag = [&](const QJsonObject &cmd) { return target.handle(cmd); };
    Run r = run({u"--json"_s, u"openspool"_s, u"write"_s, u"--data"_s, file, u"--brand"_s,
                 u"Other"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    r = run({u"--json"_s, u"openspool"_s, u"read"_s});
    QJsonObject data = r.json.value(u"result"_s).toObject().value(u"data"_s).toObject();
    QCOMPARE(data.value(u"brand"_s).toString(), u"Other"_s); // option wins
    QCOMPARE(data.value(u"color_hex"_s).toString(), u"112233"_s);
    QCOMPARE(data.value(u"weight"_s).toString(), u"1000"_s);
    // Plain data object from stdin
    r = run({u"--json"_s, u"openspool"_s, u"write"_s, u"--data"_s, u"-"_s}, true,
            uR"({"type":"PLA","brand":"Acme","color_hex":"00FF00","min_temp":190,"max_temp":210})"_s);
    QCOMPARE(r.exit, int(cli::Ok));
    r = run({u"--json"_s, u"openspool"_s, u"read"_s});
    data = r.json.value(u"result"_s).toObject().value(u"data"_s).toObject();
    QCOMPARE(data.value(u"color_hex"_s).toString(), u"00FF00"_s);
    QVERIFY(!data.contains(u"weight"_s));
}

void TestCli::openSpoolWriteInvalid_data()
{
    QTest::addColumn<QStringList>("args");
    QTest::addColumn<QString>("input");
    const QStringList ok{u"--type"_s, u"PLA"_s, u"--brand"_s, u"Acme"_s, u"--color"_s, u"112233"_s,
                         u"--min-temp"_s, u"190"_s, u"--max-temp"_s, u"220"_s};
    QTest::newRow("no data") << QStringList{} << QString();
    QTest::newRow("no type") << ok.mid(2) << QString();
    QTest::newRow("bad color") << QStringList{u"--color"_s, u"12345"_s} + ok.mid(0, 4) + ok.mid(6)
                               << QString();
    QTest::newRow("temp text") << ok + QStringList{u"--min-temp"_s, u"hot"_s} << QString();
    QTest::newRow("min above max") << ok.mid(0, 6) + QStringList{u"--min-temp"_s, u"250"_s,
                                                                 u"--max-temp"_s, u"200"_s}
                                   << QString();
    QTest::newRow("bad protect") << ok + QStringList{u"--protect"_s, u"maybe"_s} << QString();
    QTest::newRow("password without one") << ok + QStringList{u"--protect"_s, u"password"_s}
                                          << QString();
    QTest::newRow("unknown password") << ok + QStringList{u"--protect"_s, u"password"_s,
                                                          u"--password"_s, u"nope"_s}
                                      << QString();
    QTest::newRow("short stdin password") << ok + QStringList{u"--protect"_s, u"password"_s,
                                                              u"--password-stdin"_s}
                                          << u"11223344AA\n"_s;
    QTest::newRow("hex check") << ok + QStringList{u"--password-stdin"_s} << u"11223344AAGG\n"_s;
    QTest::newRow("data not json") << QStringList{u"--data"_s, u"-"_s} << u"type=PLA"_s;
    QTest::newRow("data missing file") << QStringList{u"--data"_s, u"/nonexistent/x.json"_s}
                                       << QString();
    QTest::newRow("two stdin readers") << QStringList{u"--data"_s, u"-"_s, u"--password-stdin"_s}
                                       << uR"({"type":"PLA","brand":"A","color_hex":"112233","min_temp":190,"max_temp":220})"_s;
}

void TestCli::openSpoolWriteInvalid()
{
    QFETCH(QStringList, args);
    QFETCH(QString, input);
    FakeClassic tag(64);
    m_reader->tag = [&](const QJsonObject &cmd) { return tag.handle(cmd); };
    const Run r = run(QStringList{u"--json"_s, u"openspool"_s, u"write"_s} + args, true, input);
    verifyError(r, cli::Usage, u"invalid_argument"_s);
    QCOMPARE(tag.writes, 0);
}

void TestCli::openSpoolWritePassword()
{
    FakeClassic tag(64);
    m_reader->tag = [&](const QJsonObject &cmd) { return tag.handle(cmd); };
    const QStringList data{u"--type"_s, u"PLA"_s, u"--brand"_s, u"Acme"_s, u"--color"_s,
                           u"112233"_s, u"--min-temp"_s, u"190"_s, u"--max-temp"_s, u"220"_s};
    Run r = run(QStringList{u"--json"_s, u"openspool"_s, u"write"_s, u"--protect"_s, u"password"_s,
                            u"--password-stdin"_s} + data,
                true, u"5A6B7C8DE1F2\n"_s);
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"protection"_s).toString(), u"password"_s);
    QCOMPARE(tag.keyB(1), QByteArray::fromHex("5A6B7C8DE1F2"));
    QVERIFY(r.err.contains(u"It is not saved: write it down."_s));
    // Without the password: stopped, data kept
    const QByteArray before = tag.memory;
    r = run(QStringList{u"--json"_s, u"openspool"_s, u"write"_s} + data);
    QCOMPARE(r.exit, int(cli::Failed));
    QCOMPARE(tag.memory, before);
}

void TestCli::openSpoolWriteLock()
{
    FakeNtag tag(u"NTAG215"_s);
    bool locked = false;
    // The fake has no ntaglock
    m_reader->tag = [&](const QJsonObject &cmd) -> QJsonObject {
        if (cmd.value(u"cmd"_s).toString() != u"ntaglock"_s)
            return tag.handle(cmd);
        locked = true;
        return {{u"status"_s, u"ok"_s}, {u"uid"_s, tag.uid}, {u"type"_s, tag.type}};
    };
    const QStringList args{u"--json"_s, u"openspool"_s, u"write"_s, u"--type"_s, u"PLA"_s,
                           u"--brand"_s, u"Acme"_s, u"--color"_s, u"112233"_s, u"--min-temp"_s,
                           u"190"_s, u"--max-temp"_s, u"220"_s, u"--protect"_s, u"lock"_s};
    // Permanent: only with its own --confirm
    Run r = run(args);
    verifyError(r, cli::Refused, u"declined"_s);
    QVERIFY(r.json.value(u"message"_s).toString().contains(u"--confirm lock-permanent"_s));
    QVERIFY(!m_reader->commands.contains(u"ntagwrite"_s));
    r = run(args + QStringList{u"--confirm"_s, u"magic-cuid"_s});
    verifyError(r, cli::Refused, u"declined"_s);
    r = run(args + QStringList{u"--confirm"_s, u"lock-permanent"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    QVERIFY(locked);
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"protection"_s).toString(), u"lock"_s);
}

void TestCli::openSpoolWriteRefused()
{
    FakeClassic tag = bambuCard();
    m_reader->tag = [&](const QJsonObject &cmd) { return tag.handle(cmd); };
    const QByteArray before = tag.memory;
    Run r = run({u"--json"_s, u"openspool"_s, u"write"_s, u"--type"_s, u"PLA"_s, u"--brand"_s,
                 u"Acme"_s, u"--color"_s, u"112233"_s, u"--min-temp"_s, u"190"_s,
                 u"--max-temp"_s, u"220"_s});
    verifyError(r, cli::Refused, u"refused"_s);
    QVERIFY(r.json.value(u"message"_s).toString().contains(u"nothing written"_s));
    QCOMPARE(tag.memory, before);
    // Type does not fit the material: warning only
    FakeClassic blank(64);
    m_reader->tag = [&](const QJsonObject &cmd) { return blank.handle(cmd); };
    r = run({u"--json"_s, u"openspool"_s, u"write"_s, u"--type"_s, u"PETG"_s, u"--material"_s,
             u"PLA"_s, u"--brand"_s, u"Acme"_s, u"--color"_s, u"112233"_s, u"--min-temp"_s,
             u"230"_s, u"--max-temp"_s, u"250"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    const QJsonArray warnings = r.json.value(u"result"_s).toObject().value(u"warnings"_s).toArray();
    QCOMPARE(warnings.size(), 1);
    QCOMPARE(warnings.first().toString(), u"The filament type PETG does not fit the material PLA."_s);
}

void TestCli::openSpoolUnprotect()
{
    FakeClassic tag(64);
    m_reader->tag = [&](const QJsonObject &cmd) { return tag.handle(cmd); };
    QCOMPARE(run({u"--json"_s, u"openspool"_s, u"write"_s, u"--type"_s, u"PLA"_s, u"--brand"_s,
                  u"Acme"_s, u"--color"_s, u"112233"_s, u"--min-temp"_s, u"190"_s,
                  u"--max-temp"_s, u"220"_s, u"--protect"_s, u"password"_s,
                  u"--password-stdin"_s},
                 true, u"5A6B7C8DE1F2\n"_s).exit,
             int(cli::Ok));
    Run r = run({u"--json"_s, u"openspool"_s, u"unprotect"_s, u"--password-stdin"_s}, true,
                u"5A6B7C8DE1F2\n"_s);
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(tag.keyB(1), mfc::transportKey());
    // No protection left: refused by the check
    r = run({u"--json"_s, u"openspool"_s, u"unprotect"_s});
    verifyError(r, cli::Refused, u"refused"_s);
}

void TestCli::tagResetQuestions()
{
    FakeClassic tag = openSpoolCard();
    m_reader->tag = [&](const QJsonObject &cmd) { return tag.handle(cmd); };
    const QByteArray before = tag.memory;
    // No terminal, no --confirm: nothing reset
    Run r = run({u"--json"_s, u"tag"_s, u"reset"_s});
    verifyError(r, cli::Refused, u"declined"_s);
    QVERIFY(r.json.value(u"message"_s).toString().contains(u"--confirm reset"_s));
    QCOMPARE(tag.memory, before);
    // Hint for another tag
    r = run({u"--json"_s, u"tag"_s, u"reset"_s, u"--uid"_s, u"01020304"_s, u"--confirm"_s, u"reset"_s});
    verifyError(r, cli::Refused, u"tag_mismatch"_s);
    QCOMPARE(tag.memory, before);
    r = run({u"--json"_s, u"tag"_s, u"reset"_s, u"--confirm"_s, u"reset"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    verifyKeys(r.json.value(u"result"_s).toObject(), {u"tag"_s, u"steps"_s, u"keeps"_s});
    const QByteArray ff = mfc::transportKey();
    for (int s = 0; s < 16; ++s)
        QCOMPARE(tag.block(s * 4 + 3), mfc::trailer(ff, QByteArray::fromHex("FF0780"), 0x69, ff));
    // Text mode ends with the result
    QVERIFY(run({u"tag"_s, u"reset"_s, u"--confirm"_s, u"reset"_s}).out.contains(u"Reset:"_s));
}

void TestCli::tagResetOriginal()
{
    // Keys B from the dump: cannot be recreated
    FakeClassic tag = bambuCard();
    storeBambuDump(tag);
    m_reader->tag = [&](const QJsonObject &cmd) { return tag.handle(cmd); };
    const QByteArray before = tag.memory;
    Run r = run({u"--json"_s, u"tag"_s, u"reset"_s, u"--confirm"_s, u"reset"_s});
    verifyError(r, cli::Refused, u"declined"_s);
    QVERIFY(r.json.value(u"message"_s).toString().contains(u"--confirm reset-unrecoverable"_s));
    QCOMPARE(tag.memory, before);
    r = run({u"--json"_s, u"tag"_s, u"reset"_s, u"--confirm"_s, u"reset-unrecoverable"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(tag.block(7).left(6), mfc::transportKey());
}

void TestCli::bambuCloneCuid()
{
    FakeClassic dumpTag = bambuCard();
    storeBambuDump(dumpTag);
    FakeClassic card(64);
    card.block0Writable = true;
    card.uid = u"11223344"_s;
    card.memory.replace(0, 4, QByteArray::fromHex("11223344"));
    m_reader->tag = [&](const QJsonObject &cmd) {
        const QJsonObject reply = card.handle(cmd);
        // After block 0 the card has the new UID
        card.uid = QString::fromLatin1(card.memory.left(4).toHex().toUpper());
        return reply;
    };
    const QStringList args{u"--json"_s, u"bambu"_s, u"clone"_s, u"--dump"_s, u"C0FFEE01"_s};
    Run r = run(args);
    verifyError(r, cli::Refused, u"declined"_s);
    QVERIFY(r.json.value(u"message"_s).toString().contains(u"--confirm magic-cuid"_s));
    QCOMPARE(card.block(1), QByteArray(16, '\0'));
    r = run(args + QStringList{u"--confirm"_s, u"magic-cuid"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    const QJsonObject res = r.json.value(u"result"_s).toObject();
    verifyKeys(res, {u"dump_uid"_s, u"card"_s, u"path"_s, u"verified"_s, u"ams"_s});
    QCOMPARE(res.value(u"path"_s).toString(), u"cuid"_s);
    QCOMPARE(res.value(u"verified"_s).toBool(), true);
    QCOMPARE(res.value(u"ams"_s).toString(), u"writable"_s);
    QCOMPARE(res.value(u"card"_s).toObject().value(u"uid"_s).toString(), u"11223344"_s);
    QCOMPARE(card.uid, u"C0FFEE01"_s);
    QCOMPARE(card.block(1), dumpTag.block(1));
}

void TestCli::bambuCloneArguments()
{
    verifyError(run({u"--json"_s, u"bambu"_s, u"clone"_s}), cli::Usage, u"missing_argument"_s);
    verifyError(run({u"--json"_s, u"bambu"_s, u"clone"_s, u"--material"_s, u"PLA"_s}), cli::Usage,
                u"missing_argument"_s);
    verifyError(run({u"--json"_s, u"bambu"_s, u"clone"_s, u"--dump"_s, u"DEADBEEF"_s}), cli::Usage,
                u"invalid_argument"_s);
    verifyError(run({u"--json"_s, u"bambu"_s, u"clone"_s, u"--material"_s, u"PLA"_s, u"--variant"_s,
                     u"Nothing / Here"_s}),
                cli::Usage, u"invalid_argument"_s);
    QVERIFY(!m_reader->commands.contains(u"mfcwrite"_s));
}

QTEST_GUILESS_MAIN(TestCli)
#include "tst_cli.moc"

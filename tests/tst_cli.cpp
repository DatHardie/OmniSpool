#include "cli/cli.h"
#include "core/passwordtransfer.h"
#include "core/spoolmantransfer.h"
#include "core/bambudumpstore.h"
#include "core/exportcrypto.h"
#include "core/firmwareflasher.h"
#include "core/hardware.h"
#include "core/mfc.h"
#include "core/ndef.h"
#include "core/openprinttag.h"
#include "core/openspool.h"
#include "core/passwordstore.h"
#include "core/protocol.h"
#include "core/readerconnection.h"
#include "core/secretbackend.h"
#include "certifiedtiger.h"
#include "fakeclassic.h"
#include "fakenetreader.h"
#include "fakentag.h"
#include "fakeoriginals.h"
#include "fakereaderv.h"
#include "fakespoolman.h"
#include "loopbackdevice.h"

#include <OscTigerTag.h>
#include <OsrReader.h>

#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QScopeGuard>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLockFile>
#include <QProcess>
#include <QRandomGenerator>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QSettings>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>
#include <QTextStream>
#include <QTimer>
#include <QTranslator>
#include <QUuid>

#include <csignal>
#include <functional>
#include <utility>

#ifdef Q_OS_UNIX
#include <signal.h>
#include <unistd.h>
#endif
#ifdef Q_OS_LINUX
#include <fcntl.h>
#include <poll.h>
#include <stdlib.h>
#include <termios.h>
#endif

using namespace Qt::StringLiterals;

namespace {

const QStringList ConfirmedScan{u"classic"_s, u"scan"_s, u"--confirm"_s, u"sector-scan"_s};

// Identification of firmware 32 with an RC522
const char *const Fw32 =
    R"({"device":"OmniSpool-ESP8266","fw":32,"proto":16,"mcu":"ESP8266",)"
    R"("cmds":["ping","subscribe","scan","ntagread","ntagwrite","ntagprotect","ntagunprotect",)"
    R"("ntaglock","select","mfcread","mfcwrite","raw","field","mfcwprobe"],)"
    R"("readers":[{"chip":"MFRC522","ver":"92","rf":["14a"],"raw":["crc","bits","nocrc"]}],)"
    R"("maxline":300,"maxdata":300,"events":["progress"]})";
// Never released: only recognized and updated
const char *const Fw11 = R"({"device":"OmniSpool","fw":11,"proto":2,"cmds":["ping","ntagread"]})";

QJsonObject object(const char *json)
{
    return QJsonDocument::fromJson(json).object();
}

const QByteArray SpoolmanInfo = R"({"version":"0.27.1"})"_ba;
// Spool 5 holds the tag, 6 is archived
const QByteArray SpoolmanSpools = R"([
 {"id":5,"filament":{"id":2,"name":"Test PLA","material":"PLA","color_hex":"FF8800",
  "vendor":{"id":1,"name":"Vendor A"}},"remaining_weight":742.5,"archived":false,
  "tags":[{"uid":"04A1B2C3D4E5F6"}]},
 {"id":6,"filament":{"id":3,"name":"Test Silk"},"archived":true,"tags":[]}
])"_ba;

// Keychain stand-in that keeps entries between runs
class SharedSecrets : public SecretBackend
{
public:
    explicit SharedSecrets(QHash<QString, QByteArray> *data)
        : m_data(data)
    {
    }
    bool isPersistent() const override { return true; }
    void read(const QString &key, Done done) override
    {
        if (onRead)
            onRead();
        if (broken)
            return done(false, {}, u"Keychain locked"_s);
        const auto it = m_data->constFind(key);
        if (it == m_data->cend())
            done(false, {}, u"Entry not found."_s);
        else
            done(true, *it, {});
    }
    void write(const QString &key, const QByteArray &data, Done done) override
    {
        if (broken)
            return done(false, {}, u"Keychain locked"_s);
        m_data->insert(key, data);
        done(true, {}, {});
    }
    void remove(const QString &key, Done done) override
    {
        if (broken)
            return done(false, {}, u"Keychain locked"_s);
        m_data->remove(key);
        done(true, {}, {});
    }
    bool broken = false;
    std::function<void()> onRead;

private:
    QHash<QString, QByteArray> *m_data;
};

// Another language's yes
class GermanYes : public QTranslator
{
public:
    bool isEmpty() const override { return false; }
    QString translate(const char *context, const char *source, const char *, int) const override
    {
        return qstrcmp(context, "Cli") == 0 && qstrcmp(source, "y") == 0 ? u"j"_s : QString();
    }
};

// Shipped firmware for the fake reader's chip
void shipFirmware(const QString &dir, int fw, int proto, const QString &id = u"esp8266_d1mini"_s)
{
    QFile bin(QDir(dir).filePath(u"OmniSpool-%1.bin"_s.arg(id)));
    QVERIFY(bin.open(QIODevice::WriteOnly));
    bin.write(QByteArray(16, '\xE9'));
    QFile json(QDir(dir).filePath(u"OmniSpool-%1.json"_s.arg(id)));
    QVERIFY(json.open(QIODevice::WriteOnly));
    json.write(QJsonDocument(QJsonObject{{u"mcu"_s, id}, {u"fw"_s, fw}, {u"proto"_s, proto}})
                   .toJson());
}

#ifdef Q_OS_UNIX
// omnispool-cli as its own program
void startProgram(QProcess *program, const QStringList &args, const QString &settings, std::function<void()> prepare = {})
{
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(u"OMNISPOOL_NO_KEYCHAIN"_s, u"1"_s);
    env.insert(u"OMNISPOOL_SETTINGS_DIR"_s, settings);
    env.insert(u"LC_ALL"_s, u"C"_s);
    program->setProcessEnvironment(env);
    program->setChildProcessModifier([prepare = std::move(prepare)] {
        // The test may run with them ignored
        ::signal(SIGINT, SIG_DFL);
        ::signal(SIGTERM, SIG_DFL);
        if (prepare)
            prepare();
    });
    program->start(QStringLiteral(OMNISPOOL_CLI), args);
}
#endif

#ifdef Q_OS_LINUX
// A person's terminal with omnispool-cli in it
class Terminal
{
public:
    Terminal()
        : m_person(::posix_openpt(O_RDWR | O_NOCTTY))
    {
        if (m_person >= 0 && ::grantpt(m_person) == 0 && ::unlockpt(m_person) == 0)
            m_program = ::open(::ptsname(m_person), O_RDWR | O_NOCTTY);
    }
    ~Terminal()
    {
        program.kill();
        program.waitForFinished();
        ::close(m_program);
        ::close(m_person);
    }
    Q_DISABLE_COPY_MOVE(Terminal)

    bool isOpen() const { return m_program >= 0; }
    // withErrors: stderr goes there, too
    void start(const QStringList &args, const QString &settings, bool withErrors)
    {
        startProgram(&program, args, settings, [terminal = m_program, withErrors] {
            ::dup2(terminal, STDIN_FILENO);
            if (withErrors)
                ::dup2(terminal, STDERR_FILENO);
        });
    }
    bool showsInput() const
    {
        termios mode{};
        return ::tcgetattr(m_program, &mode) == 0 && (mode.c_lflag & ECHO);
    }
    bool type(const QByteArray &text)
    {
        return ::write(m_person, text.constData(), size_t(text.size())) == text.size();
    }
    // Everything on the screen so far
    QByteArray screen()
    {
        pollfd p{m_person, POLLIN, 0};
        char data[256];
        while (::poll(&p, 1, 0) > 0 && (p.revents & POLLIN)) {
            const ssize_t n = ::read(m_person, data, sizeof data);
            if (n <= 0)
                break;
            m_screen.append(data, n);
        }
        return m_screen;
    }

    QProcess program;

private:
    int m_person = -1, m_program = -1;
    QByteArray m_screen;
};
#endif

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
    bool mute = false; // identifies itself, answers no tag command
    int delayMs = 0; // of replies to tag commands
    int subscribeDelayMs = 0;
    bool restarts = true; // when opened; else waits for ping
    // Next reply: 1 "ready" follows, 2 replaces it
    int restartAt = 0;

    void opened() { m_greeted = !restarts; }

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
            } else if (mute) {
                continue;
            } else if (tag) {
                reply = tag(cmd);
            } else {
                reply = {{u"status"_s, u"error"_s}, {u"code"_s, u"no_tag"_s},
                         {u"message"_s, u"No tag found"_s}};
            }
            reply.insert(u"id"_s, cmd.value(u"id"_s));
            if (const int restart = std::exchange(restartAt, 0)) {
                QJsonObject ready = identity;
                ready.insert(u"status"_s, u"ready"_s);
                const QByteArray greeting = QJsonDocument(ready).toJson(QJsonDocument::Compact) + '\n';
                // One chunk: no command comes between
                const QByteArray answer = QJsonDocument(reply).toJson(QJsonDocument::Compact) + '\n';
                m_device->feed(restart == 1 ? answer + greeting : greeting);
                continue;
            }
            const int wait = name == u"subscribe"_s ? subscribeDelayMs : name == u"ping"_s ? 0 : delayMs;
            if (wait > 0)
                QTimer::singleShot(wait, this, [this, reply] { feed(reply); });
            else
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

    using Kind = osc::database::Kind;

private slots:
    void initTestCase();
    void init();
    void cleanup();

    void version();
    void capabilities();
    void questionsAreListed();
    void questionsInTerminal();
    void openSpoolUnknownKeys();
    void secretsInTerminal();
    void newPasswordRepeated();
    void newPasswordHidden_data();
    void newPasswordHidden();
    void newPasswordPiped();
    void hiddenInputStopped_data();
    void hiddenInputStopped();
    void helpAndJson();
    void unusedOptions();
    void usageErrors_data();
    void usageErrors();
    void readerCommandNeedsPort();
    void notIdentified();
    void goneBeforeStart();
    void oneFailure_data();
    void oneFailure();
    void bambuKeys_data();
    void bambuKeys();
    void info();
    void oldFirmwareRefused_data();
    void oldFirmwareRefused();
    void readerSetting();
    void ports();
    void noTag_data();
    void noTag();
    void noAnswer_data();
    void noAnswer();
    void uidGuard_data();
    void uidGuard();
    void waitForTag();
    void ntagPassword();
    void ntagWriteStops_data();
    void ntagWriteStops();
    void ntagProtectFails_data();
    void ntagProtectFails();
    void tagInfo();
    void tagInfoErrors();
    void tagScan();
    void tagScanAsks();
    void tagScanErrors();
    void tagScanWithKeys();
    void tagScanKeysFallBack();
    void ntagDetails();
    void ntagDetailsSplitRead();
    void ntagDetailsErrors();
    void tagAnalyse();
    void type5TagInfo();
    void type5Details();
    void type5DetailsErrors();
    void type5Write();
    void type5WriteArguments_data();
    void type5WriteArguments();
    void type5WriteRefused_data();
    void type5WriteRefused();
    void type5WriteRefusedAfterLoss();
    void tigerTagWriteAndRead();
    void tigerTagQuestions();
    void tigerTagSigned();
    void tigerTagInvalid_data();
    void tigerTagInvalid();
    void tigerTagForeignChip();
    void tigerTagDatabase();
    void databaseStatus();
    void databaseStatusOfProgram();
    void databaseUpdate();
    void databaseUpdateStops();
    void databaseSend();
    void databaseSendStopped();
    void type5OtherCommands_data();
    void type5OtherCommands();
    void type5Reset();
    void type5OldPasswordStays();
    void openPrintTag();
    void openPrintTagInput_data();
    void openPrintTagInput();
    void openSpoolReadClassic();
    void openSpoolReadNtag();
    void openSpoolReadErrors();
    void bambuRead();
    void bambuReadFailsOnce();
    void bambuReadErrors();
    void openSpoolWriteClassic();
    void openSpoolWriteData();
    void openSpoolWriteOverOtherData();
    void openSpoolWriteInvalid_data();
    void openSpoolWriteInvalid();
    void openSpoolWritePassword();
    void openSpoolWriteNewCc();
    void openSpoolWriteStopped();
    void writeCancelled();
    void openSpoolWriteLock();
    void openSpoolWriteRefused();
    void openSpoolUnprotect();
    void openSpoolUnprotectStopped_data();
    void openSpoolUnprotectStopped();
    void openSpoolForeignDirectory();
    void openSpoolTooLarge();
    void openSpoolPasswordStopped_data();
    void openSpoolPasswordStopped();
    void passwordNamedStdin();
    void tagResetQuestions();
    void tagResetOriginal();
    void tagResetCloneSwapped();
    void tagClone();
    void tagCloneMethods_data();
    void tagCloneSourceMissed_data();
    void tagCloneSourceMissed();
    void tagCloneMethods();
    void tagCloneStops_data();
    void tagCloneStops();
    void bambuCloneCuid();
    void bambuCloneUfuid();
    void bambuCloneAms_data();
    void bambuCloneAms();
    void bambuCloneFinishes();
    void bambuCloneStops_data();
    void bambuCloneStops();
    void bambuCloneSealFails_data();
    void bambuCloneSealFails();
    void tagResetStops();
    void bambuCloneArguments();
    void bambuCloneDumpBlock0();
    void bambuCloneForeignKeys();
    void bambuCloneGen4Filled();
    void spoolmanCheck();
    void spoolmanSpools();
    void spoolmanLinkMove();
    void spoolmanLinkFromReader();
    void spoolmanUnlink();
    void spoolmanFind();
    void spoolmanArguments_data();
    void spoolmanArguments();
    void spoolmanSettings();
    void spoolmanPlainHttp();
    void spoolmanKeychain();
    void spoolmanSend();
    void spoolmanSendFails_data();
    void spoolmanSendFails();
    void spoolmanSendKeychainFails();
    void firmwareCheck();
    void firmwareFlash();
    void firmwareFlashArguments_data();
    void firmwareFlashArguments();
    void firmwareFlashStopped_data();
    void firmwareFlashStopped();
    void secondSignalEnds_data();
    void secondSignalEnds();
    void passwords();
    void passwordsExportImport();
    void passwordsKeychainFails();
    void wifi();
    void network();
    void wifiRefuses();
    void webFlash();
    void passwordsSend();
    void passwordsSendFails_data();
    void passwordsSendFails();
    void raw();

private:
    QString tigerFile(const QByteArray &json);
    struct Run
    {
        int exit = -1;
        QString out;
        QString err;
        QJsonObject json;
    };
    Run run(const QStringList &args, bool withDevice = true, const QString &input = {}, bool terminal = false);
    void tagCommands();
    static void verifyKeys(const QJsonObject &o, QStringList keys);
    static void verifyTag(const QJsonValue &value, const QString &uid, const QString &family,
                          const QString &type);
    static void verifyTagV(const QJsonValue &value, const QString &uid,
                           const QJsonValue &original = QJsonValue::Null);
    static void verifyError(const Run &r, int exit, const QString &code);
    // Rows of passwordsSendFails_data()
    void verifySendFails(const QString &command, const QStringList &args);
    // PN5180 with these NFC-V tags
    FakeReaderV *useNfcV(std::vector<std::shared_ptr<fake::TagV>> tags);
    std::unique_ptr<FakeReaderV> m_nfcV;
    static FakeClassic openSpoolCard();
    static FakeClassic bambuCard();
    // The only dump of the collection
    void storeBambuDump(const FakeClassic &tag);
    // A set with one product per name
    static void storeFilaments(Kind kind, const QString &folder, const QByteArrayList &names, const char *date);
    static QJsonObject databaseEntry(const char *name, const QString &date, int products);

    QTemporaryDir m_dir;
    // Databases of the program, of the user
    const QString m_shippedDir = m_dir.filePath(u"shipped"_s), m_ownDir = m_dir.filePath(u"originals"_s);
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
    qputenv("OMNISPOOL_ORIGINALS_DIR", m_ownDir.toUtf8());
    qputenv("OMNISPOOL_SHIPPED_ORIGINALS_DIR", m_shippedDir.toUtf8());
    qputenv("OMNISPOOL_FIRMWARE_DIR", m_dir.filePath(u"no-firmware"_s).toUtf8());
    FakeOriginals web;
    web.use(Kind::TigerTag, QStringLiteral(TIGERTAG_VECTORS "/source"));
    web.save(Kind::TigerTag, m_dir.filePath(u"made"_s));
    ReaderSearch::setResponder(QHostAddress::LocalHost, 9); // never the real network
}

void TestCli::init()
{
    for (const QString &folder : {m_dir.filePath(u"scans"_s), m_ownDir, m_shippedDir})
        QDir(folder).removeRecursively();
    qputenv("OMNISPOOL_BAMBU_SCANS_DIR", m_dir.filePath(u"scans"_s).toUtf8());
    qputenv("OMNISPOOL_PROJECTS_URL", "http://127.0.0.1:9/"); // never the real sources
    // Only TigerTag, else each test's own
    QVERIFY(QDir().mkpath(m_shippedDir));
    for (const QString &name : {u"tigertag.data"_s, u"tigertag.index"_s})
        QVERIFY(QFile::copy(m_dir.filePath(u"made/"_s + name), QDir(m_shippedDir).filePath(name)));
    m_device = new LoopbackDevice;
    m_reader = new Responder(m_device, object(Fw32));
}

void TestCli::cleanup()
{
    delete m_reader;
    delete m_device;
}

TestCli::Run TestCli::run(const QStringList &args, bool withDevice, const QString &input, bool terminal)
{
    QString out;
    QString err;
    QString inText = input;
    QTextStream o(&out);
    QTextStream e(&err);
    QTextStream in(&inText);
    Run r;
    if (withDevice)
        m_reader->opened();
    r.exit = cli::run(QStringList{u"omnispool-cli"_s} + args, o, e, withDevice ? m_device : nullptr,
                      &in, terminal);
    o.flush();
    e.flush();
    r.out = out;
    r.err = err;
    if (args.contains(u"--json"_s)) {
        QJsonParseError error{};
        r.json = QJsonDocument::fromJson(out.toUtf8(), &error).object();
        // Exactly one JSON object
        if (error.error != QJsonParseError::NoError || out.count(u'\n') != 1)
            QTest::qFail(qPrintable(u"not one JSON line: "_s + out), __FILE__, __LINE__);
    }
    return r;
}

// Exactly the documented keys: docs/CLI.md
void TestCli::verifyKeys(const QJsonObject &o, QStringList keys)
{
    keys.sort();
    QCOMPARE(o.keys(), keys);
}

// The same object in every result
void TestCli::verifyTag(const QJsonValue &value, const QString &uid, const QString &family,
                        const QString &type)
{
    const QJsonObject tag = value.toObject();
    verifyKeys(tag, {u"uid"_s, u"rf"_s, u"family"_s, u"type"_s, u"chip"_s, u"magic"_s,
                     u"magic_checked"_s, u"nxp_original"_s, u"iso14443a"_s});
    verifyKeys(tag.value(u"iso14443a"_s).toObject(), {u"atqa"_s, u"sak"_s, u"ats"_s, u"getver"_s, u"sig"_s});
    QCOMPARE(tag.value(u"uid"_s).toString(), uid);
    QCOMPARE(tag.value(u"rf"_s).toString(), u"14a"_s);
    QCOMPARE(tag.value(u"family"_s).toString(), family);
    QCOMPARE(tag.value(u"type"_s).toString(), type);
    QVERIFY(tag.value(u"iso14443a"_s).toObject().value(u"ats"_s).isNull());
}

// original: null without analysis, else SLIX2 signature check
void TestCli::verifyTagV(const QJsonValue &value, const QString &uid, const QJsonValue &original)
{
    const QJsonObject tag = value.toObject();
    verifyKeys(tag, {u"uid"_s, u"rf"_s, u"family"_s, u"type"_s, u"chip"_s, u"magic"_s,
                     u"magic_checked"_s, u"nxp_original"_s, u"iso15693"_s});
    QCOMPARE(tag.value(u"nxp_original"_s), original);
    const QJsonObject iso = tag.value(u"iso15693"_s).toObject();
    verifyKeys(iso, {u"dsfid"_s, u"afi"_s, u"ic_reference"_s, u"manufacturer"_s, u"block_count"_s,
                     u"block_size"_s, u"sig"_s});
    QCOMPARE(iso.value(u"sig"_s).isNull(), original.isNull());
    QCOMPARE(tag.value(u"chip"_s).toString().endsWith(u" clone"_s),
             original == QJsonValue(false));
    QCOMPARE(tag.value(u"uid"_s).toString(), uid);
    QCOMPARE(tag.value(u"rf"_s).toString(), u"15693"_s);
    QCOMPARE(tag.value(u"family"_s).toString(), u"type5"_s);
    QCOMPARE(tag.value(u"type"_s).toString(), u"ISO15693"_s);
    QCOMPARE(tag.value(u"magic"_s).toArray(), QJsonArray());
    QCOMPARE(tag.value(u"magic_checked"_s), QJsonValue(false));
}

FakeReaderV *TestCli::useNfcV(std::vector<std::shared_ptr<fake::TagV>> tags)
{
    m_nfcV = std::make_unique<FakeReaderV>(std::move(tags));
    m_reader->identity = QJsonDocument::fromJson(FakeReaderV::identity()).object();
    m_reader->tag = [this](const QJsonObject &cmd) { return m_nfcV->handle(cmd); };
    return m_nfcV.get();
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
        tag.handle({{u"cmd"_s, u"mfcwrite"_s}, {u"uid"_s, tag.uid}, {u"block"_s, w.block},
                    {u"data"_s, QString::fromLatin1(w.data.toHex())}, {u"key"_s, u"FFFFFFFFFFFF"_s}});
    }
    return tag;
}

FakeClassic TestCli::bambuCard()
{
    FakeClassic tag(64);
    tag.uid = u"C0FFEE01"_s;
    // UID, BCC, SAK 08, ATQA 0004 as real
    tag.memory.replace(0, 16, QByteArray::fromHex("C0FFEE01D00804006263646566676869"));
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

// --confirm takes only listed IDs
void TestCli::questionsAreListed()
{
    const QJsonObject res = run({u"--json"_s, u"capabilities"_s}).json.value(u"result"_s).toObject();
    QStringList listed;
    for (const QJsonValue &id : res.value(u"questions"_s).toArray())
        listed << id.toString();
    // {"id", Question::Kind::...}, x.id = "id", overwrites("id"
    static const QRegularExpression made(uR"re(\{\s*u?"([a-z0-9-]+)"(?:_s)?\s*,\s*Question::Kind::)re"_s);
    static const QRegularExpression set(uR"re(\b(?:q|question)\.id\s*=([^;]+);)re"_s);
    static const QRegularExpression passed(uR"re(\boverwrites\(\s*"([a-z0-9-]+)")re"_s);
    static const QRegularExpression literal(uR"re("([a-z0-9-]+)")re"_s);
    QStringList found;
    for (const char *dir : {"/firmware/libraries/OmniSpoolCore/src", "/src/core"}) {
        QDirIterator it(QStringLiteral(OMNISPOOL_SOURCE_DIR) + QLatin1StringView(dir), {u"*.cpp"_s, u"*.h"_s},
                        QDir::Files);
        while (it.hasNext()) {
            QFile f(it.next());
            QVERIFY(f.open(QIODevice::ReadOnly));
            const QString code = QString::fromUtf8(f.readAll());
            for (const QRegularExpression &form : {made, passed}) {
                for (auto m = form.globalMatch(code); m.hasNext();)
                    found << m.next().captured(1);
            }
            for (auto m = set.globalMatch(code); m.hasNext();) {
                const QString value = m.next().captured(1);
                for (auto id = literal.globalMatch(value); id.hasNext();)
                    found << id.next().captured(1);
            }
        }
    }
    found.removeDuplicates();
    // Only app and display ask it
    QCOMPARE(found.removeAll(u"spoolman-empty"_s), 1);
    QVERIFY2(found.size() >= 20, qPrintable(found.join(u' ')));
    for (const QString &id : std::as_const(found))
        QVERIFY2(listed.contains(id), qPrintable(id + u" is asked, but questionIds() lacks it"_s));
    for (const QString &id : listed)
        QVERIFY2(found.contains(id), qPrintable(id + u" is listed, but nothing asks it"_s));
}

// Only y, yes or its translation count
void TestCli::questionsInTerminal()
{
    const QStringList reset{u"--json"_s, u"tag"_s, u"reset"_s};
    const QString prompt = u"Answer y for yes: "_s;
    const auto answer = [&](const QString &input) {
        FakeClassic tag = openSpoolCard();
        const QByteArray before = tag.memory;
        m_reader->tag = [&tag](const QJsonObject &cmd) { return tag.handle(cmd); };
        Run r = run(reset, true, input, true);
        m_reader->tag = nullptr;
        if ((r.exit == cli::Ok) != (tag.memory != before))
            r.exit = -1; // answer and tag must agree
        return r;
    };
    for (const QString &yes : {u"y\n"_s, u"Y\n"_s, u"yes\n"_s, u" y \n"_s}) {
        const Run r = answer(yes);
        QVERIFY2(r.exit == cli::Ok, qPrintable(yes + r.err));
        QVERIFY(r.err.contains(prompt));
    }
    for (const QString &no : {u"\n"_s, u""_s, u"n\n"_s, u"j\n"_s, u"yy\n"_s}) {
        const Run r = answer(no);
        QVERIFY(r.err.contains(prompt));
        verifyError(r, cli::Refused, u"declined"_s);
    }
    GermanYes translator;
    QVERIFY(QCoreApplication::installTranslator(&translator));
    const int translated = answer(u"j\n"_s).exit;
    QCoreApplication::removeTranslator(&translator);
    QCOMPARE(translated, int(cli::Ok));
    // For good: no prompt, only --confirm
    FakeNtag tag(u"NTAG215"_s);
    m_reader->tag = [&](const QJsonObject &cmd) { return tag.handle(cmd); };
    const Run r = run({u"--json"_s, u"openspool"_s, u"write"_s, u"--type"_s, u"PLA"_s, u"--brand"_s, u"Acme"_s,
                       u"--color-hex"_s, u"112233"_s, u"--min-temp"_s, u"190"_s, u"--max-temp"_s, u"220"_s,
                       u"--protect"_s, u"lock"_s}, true, u"y\n"_s, true);
    verifyError(r, cli::Refused, u"declined"_s);
    QVERIFY(r.json.value(u"message"_s).toString().contains(u"--confirm lock-permanent"_s));
    QVERIFY(!r.err.contains(prompt));
    QCOMPARE(tag.writes, 0);
}

// Only the known keys are written
void TestCli::openSpoolUnknownKeys()
{
    const QByteArray known = R"("protocol":"openspool","version":"1.0","type":"PLA","brand":"Acme",)"
                             R"("color_hex":"112233","min_temp":"190","max_temp":"220")";
    const QString file = m_dir.filePath(u"unknown.json"_s);
    QFile f(file);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write('{' + known + R"(,"subtype":"Silk","list":[1,2]})");
    f.close();
    FakeNtag tag(u"NTAG215"_s);
    const osc::Bytes area = osc::ndef::wrapTlv(osc::ndef::encodeMessage(
        {{osc::ndef::TnfMimeMedia, "application/json", '{' + known.toStdString() + R"(,"subtype":"Matte"})"}}));
    tag.data.replace(0, qsizetype(area.size()), QByteArray::fromStdString(area));
    m_reader->tag = [&tag](const QJsonObject &cmd) { return tag.handle(cmd); };
    Run r = run({u"--json"_s, u"openspool"_s, u"read"_s});
    QVERIFY2(r.exit == int(cli::Ok), qPrintable(r.err));
    QVERIFY(!r.out.contains(u"subtype"_s) && !r.out.contains(u"others"_s));
    r = run({u"--json"_s, u"openspool"_s, u"write"_s, u"--data"_s, file});
    QVERIFY2(r.exit == int(cli::Ok), qPrintable(r.err));
    QVERIFY(tag.data.contains("112233"));
    QVERIFY(!tag.data.left(tag.data.indexOf('\xFE')).contains("subtype"));
}

void TestCli::secretsInTerminal()
{
    QHash<QString, QByteArray> secrets;
    cli::setSecretsFactory([&secrets] { return std::make_unique<SharedSecrets>(&secrets); });
    QSettings().remove(u"ntag"_s);
    const auto reset = qScopeGuard([] {
        cli::setSecretsFactory({});
        QSettings().remove(u"ntag"_s);
    });
    const QString prompt = u"Tag password (12 or 8 hex digits): "_s;
    for (const bool terminal : {true, false}) {
        const Run r = run({u"passwords"_s, u"add"_s, terminal ? u"Shelf"_s : u"Box"_s}, false,
                          terminal ? u"11223344\n11223344\n"_s : u"11223344\n"_s, terminal);
        QCOMPARE(r.exit, int(cli::Ok));
        QCOMPARE(r.err.contains(prompt), terminal);
        QCOMPARE(r.err.contains(u"Repeat the password: "_s), terminal);
        QVERIFY(!(r.out + r.err).contains(u"11223344"_s));
    }
    QCOMPARE(secrets.size(), 2);
    // Not the same twice
    const Run differs = run({u"--json"_s, u"passwords"_s, u"add"_s, u"Spare"_s}, false, u"11223344\n11223345\n"_s, true);
    verifyError(differs, cli::Usage, u"invalid_argument"_s);
    QCOMPARE(differs.json.value(u"message"_s).toString(), PasswordStore::noMatchText());
    QCOMPARE(secrets.size(), 2);
    // Nothing typed
    verifyError(run({u"--json"_s, u"passwords"_s, u"add"_s, u"Spare"_s}, false, u"\n"_s, true), cli::Usage,
                u"invalid_argument"_s);
}

// A typing mistake would lock the tag
void TestCli::newPasswordRepeated()
{
    const QString prompt = u"Repeat the password: "_s;
    FakeClassic tag(64);
    m_reader->tag = [&tag](const QJsonObject &cmd) { return tag.handle(cmd); };
    const QStringList write{u"--json"_s, u"openspool"_s, u"write"_s, u"--type"_s, u"PLA"_s, u"--brand"_s, u"Acme"_s,
                            u"--color-hex"_s, u"112233"_s, u"--min-temp"_s, u"190"_s, u"--max-temp"_s, u"220"_s,
                            u"--password-stdin"_s};
    const QStringList protect = write + QStringList{u"--protect"_s, u"password"_s};
    const QString file = m_dir.filePath(u"repeated.json"_s);
    QFile f(file);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(R"({"data":{"main":{"material_class":"FFF","material_type":"PLA"}}})");
    f.close();
    const QStringList openPrintTag{u"--json"_s, u"openprinttag"_s, u"write"_s, u"--data"_s, file,
                                   u"--password-stdin"_s, u"--protect"_s, u"password"_s};
    // Not the same, or nothing: before connecting
    for (const QStringList &args : {protect, openPrintTag}) {
        for (const QString &again : {u"5A6B7C8DE1F3\n"_s, u"5A6B7C8D\n"_s, u"\n"_s, u""_s}) {
            const Run r = run(args, true, u"5A6B7C8DE1F2\n"_s + again, true);
            verifyError(r, cli::Usage, u"invalid_argument"_s);
            QCOMPARE(r.json.value(u"message"_s).toString(), PasswordStore::noMatchText());
            QVERIFY(r.err.contains(prompt));
            QVERIFY(!(r.out + r.err).contains(u"5A6B7C8D"_s));
        }
    }
    // Refused at once: no second question
    Run r = run(protect, true, u"FFFFFFFF\n"_s, true);
    verifyError(r, cli::Usage, u"invalid_argument"_s);
    QVERIFY(!r.err.contains(prompt));
    QVERIFY(m_reader->commands.isEmpty());
    QCOMPARE(tag.writes, 0);
    // The same digits
    r = run(protect, true, u"5A6B7C8DE1F2\n5a6b7c8de1f2\n"_s, true);
    QVERIFY2(r.exit == int(cli::Ok), qPrintable(r.err));
    QCOMPARE(tag.keyB(1), QByteArray::fromHex("5A6B7C8DE1F2"));
    // The tag's own password is asked once
    r = run(write, true, u"5A6B7C8DE1F2\n"_s, true);
    QVERIFY2(r.exit == int(cli::Ok), qPrintable(r.err));
    QVERIFY(!r.err.contains(prompt));
    // Scripts give one line
    tag = FakeClassic(64);
    r = run(protect, true, u"5A6B7C8DE1F2\n"_s);
    QVERIFY2(r.exit == int(cli::Ok), qPrintable(r.err));
    QVERIFY(!r.err.contains(prompt));
    QCOMPARE(tag.keyB(1), QByteArray::fromHex("5A6B7C8DE1F2"));
}

void TestCli::newPasswordHidden_data()
{
    QTest::addColumn<QStringList>("args");
    QTest::addColumn<QByteArray>("prompt");
    QTest::addColumn<QByteArray>("typed");
    QTest::addColumn<QByteArray>("again");
    QTest::addColumn<bool>("withErrors");
    QTest::addColumn<int>("exit");
    QTest::addColumn<QString>("code");
    const QStringList port{u"--port"_s, u"OMNISPOOL_TEST_NO_PORT"_s};
    const QStringList protect = port + QStringList{u"openspool"_s, u"write"_s, u"--type"_s, u"PLA"_s, u"--brand"_s,
                                                   u"Acme"_s, u"--color-hex"_s, u"112233"_s, u"--min-temp"_s, u"190"_s,
                                                   u"--max-temp"_s, u"220"_s, u"--password-stdin"_s, u"--protect"_s,
                                                   u"password"_s};
    const QStringList wifi = port + QStringList{u"wifi"_s, u"protect"_s, u"--reader-password-stdin"_s};
    const QStringList add{u"passwords"_s, u"add"_s, u"Shelf"_s};
    for (const bool withErrors : {true, false}) {
        const char *where = withErrors ? "terminal" : "stderr redirected";
        const auto row = [&](const char *name, const QStringList &args, const QByteArray &prompt, const QByteArray &typed,
                             const QByteArray &other, int exit, const QString &code) {
            QTest::addRow("%s, not the same, %s", name, where)
                << args << prompt << typed << other << withErrors << int(cli::Usage) << u"invalid_argument"_s;
            // Goes on: no reader, no keychain
            QTest::addRow("%s, the same, %s", name, where)
                << args << prompt << typed << typed << withErrors << exit << code;
        };
        const QByteArray tagPassword = "Tag password (12 or 8 hex digits): ";
        row("write", protect, tagPassword, "5A6B7C8DE1F2", "5A6B7C8DE1F3", cli::ReaderProblem, u"connect_failed"_s);
        row("wifi protect", wifi, "Access password of the reader: ", "geheim 12", "geheim 13", cli::ReaderProblem, u"connect_failed"_s);
        row("passwords add", add, tagPassword, "11223344", "11223345", cli::Failed, u"no_keychain"_s);
    }
}

// What nobody sees is asked twice
void TestCli::newPasswordHidden()
{
#ifdef Q_OS_LINUX
    QFETCH(QStringList, args);
    QFETCH(QByteArray, prompt);
    QFETCH(QByteArray, typed);
    QFETCH(QByteArray, again);
    QFETCH(bool, withErrors);
    Terminal terminal;
    QVERIFY(terminal.isOpen() && terminal.showsInput());
    terminal.start(QStringList{u"--json"_s} + args, m_dir.filePath(u"program"_s), withErrors);
    QTRY_VERIFY_WITH_TIMEOUT(!terminal.showsInput(), 20000);
    QVERIFY(terminal.type(typed + '\n'));
    QTRY_VERIFY_WITH_TIMEOUT(terminal.screen().contains("Repeat the password: ") && !terminal.showsInput(), 20000);
    QVERIFY(terminal.type(again + '\n'));
    QTRY_COMPARE_WITH_TIMEOUT(terminal.program.state(), QProcess::NotRunning, 20000);
    QTEST(terminal.program.exitCode(), "exit");
    const QJsonObject answer = QJsonDocument::fromJson(terminal.program.readAllStandardOutput()).object();
    QTEST(answer.value(u"code"_s).toString(), "code");
    QCOMPARE(answer.value(u"message"_s).toString() == PasswordStore::noMatchText(), typed != again);
    QVERIFY2(!terminal.screen().contains(typed) && !terminal.screen().contains(again), terminal.screen().constData());
    QVERIFY2(terminal.screen().contains(prompt), terminal.screen().constData());
    const QByteArray errors = terminal.program.readAllStandardError();
    QVERIFY(!errors.contains("Repeat") && !errors.contains(prompt));
    QVERIFY(terminal.showsInput());
#else
    QSKIP("Needs a pseudo terminal");
#endif
}

// Scripts: one line, no prompt
void TestCli::newPasswordPiped()
{
#ifdef Q_OS_UNIX
    QProcess program;
    startProgram(&program, {u"--json"_s, u"passwords"_s, u"add"_s, u"Shelf"_s}, m_dir.filePath(u"program"_s));
    QVERIFY(program.waitForStarted());
    program.write("11223344\n");
    program.closeWriteChannel();
    QTRY_COMPARE_WITH_TIMEOUT(program.state(), QProcess::NotRunning, 20000);
    const QJsonObject answer = QJsonDocument::fromJson(program.readAllStandardOutput()).object();
    QCOMPARE(answer.value(u"code"_s).toString(), u"no_keychain"_s);
    QCOMPARE(program.exitCode(), int(cli::Failed));
    const QByteArray errors = program.readAllStandardError();
    QVERIFY2(!errors.contains("Tag password") && !errors.contains("Repeat"), errors.constData());
#else
    QSKIP("Unix only");
#endif
}

void TestCli::hiddenInputStopped_data()
{
    QTest::addColumn<int>("number");
    QTest::newRow("Ctrl+C") << int(SIGINT);
    QTest::newRow("kill") << int(SIGTERM);
#ifdef Q_OS_UNIX
    QTest::newRow("Ctrl+\\") << int(SIGQUIT);
#endif
}

// The terminal shows input again
void TestCli::hiddenInputStopped()
{
#ifdef Q_OS_LINUX
    QFETCH(int, number);
    Terminal terminal;
    QVERIFY(terminal.isOpen() && terminal.showsInput());
    terminal.start({u"passwords"_s, u"add"_s, u"Shelf"_s}, m_dir.filePath(u"program"_s), true);
    QTRY_VERIFY_WITH_TIMEOUT(!terminal.showsInput(), 20000);
    QCOMPARE(::kill(pid_t(terminal.program.processId()), number), 0);
    QTRY_COMPARE_WITH_TIMEOUT(terminal.program.state(), QProcess::NotRunning, 20000);
    QCOMPARE(terminal.program.exitStatus(), QProcess::CrashExit);
    QCOMPARE(terminal.program.exitCode(), number);
    QVERIFY(terminal.showsInput());
#else
    QSKIP("Needs a pseudo terminal");
#endif
}

void TestCli::helpAndJson()
{
    const auto text = [](const QStringList &args, int *exit) {
        QString out, err, in;
        QTextStream o(&out), e(&err), i(&in);
        *exit = cli::run(QStringList{u"omnispool-cli"_s} + args, o, e, nullptr, &i);
        o.flush();
        e.flush();
        return std::pair(out, err);
    };
    int exit = -1;
    // Help stays text
    for (const QStringList &args : {QStringList{u"--help"_s}, QStringList{u"-h"_s}, QStringList{u"--help"_s, u"--json"_s}}) {
        const auto [out, err] = text(args, &exit);
        QCOMPARE(exit, int(cli::Ok));
        QVERIFY(out.contains(u"--reply-timeout"_s) && out.contains(u"openspool write"_s));
        QVERIFY(err.isEmpty());
    }
    // "--json" as the value of another option
    const auto [out, err] = text({u"openspool"_s, u"write"_s, u"--note"_s, u"--json"_s}, &exit);
    QCOMPARE(exit, int(cli::Usage));
    QVERIFY2(out.isEmpty(), qPrintable(out));
    QVERIFY2(err.startsWith(u"Error: "_s), qPrintable(err));
}

void TestCli::capabilities()
{
    const Run r = run({u"--json"_s, u"capabilities"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    const QJsonObject res = r.json.value(u"result"_s).toObject();
    verifyKeys(res, {u"cli"_s, u"commands"_s, u"options"_s, u"command_options"_s, u"questions"_s,
                     u"confirm_required"_s, u"exit_codes"_s});
    const auto list = [](const QJsonValue &value) {
        QStringList texts;
        for (const QJsonValue &v : value.toArray())
            texts << v.toString();
        return texts;
    };
    // Never removed: compatibility rule
    const QStringList reader{u"reader-setting"_s};
    const QStringList tag{u"reader-setting"_s, u"uid"_s, u"wait"_s};
    const QStringList password{u"password"_s, u"password-stdin"_s};
    const QStringList server{u"server"_s, u"user"_s, u"spoolman-password-stdin"_s};
    const QList<std::pair<QString, QStringList>> interface{
        {u"version"_s, {}},
        {u"capabilities"_s, {}},
        {u"ports"_s, {}},
        {u"reader info"_s, reader},
        {u"reader send"_s, reader},
        {u"tag info"_s, tag},
        {u"tag analyse"_s, tag},
        {u"tag reset"_s, tag},
        {u"tag clone"_s, tag + QStringList{u"source-uid"_s}},
        {u"classic scan"_s, tag},
        {u"type2 details"_s, tag},
        {u"type5 details"_s, tag},
        {u"type5 write"_s, tag + QStringList{u"block"_s, u"hex"_s}},
        {u"openspool read"_s, tag},
        {u"openspool write"_s,
         tag + QStringList{u"data"_s, u"type"_s, u"brand"_s, u"color-hex"_s, u"min-temp"_s,
                           u"max-temp"_s, u"color-name"_s, u"material"_s, u"weight"_s,
                           u"diameter"_s, u"note"_s, u"protect"_s} + password},
        {u"openspool unprotect"_s, tag + password},
        {u"openprinttag read"_s, tag},
        {u"openprinttag write"_s, tag + QStringList{u"data"_s, u"clear"_s, u"protect"_s} + password},
        {u"openprinttag unprotect"_s, tag + password},
        {u"tigertag read"_s, tag},
        {u"tigertag write"_s, tag + QStringList{u"data"_s}},
        {u"tigertag products"_s, {u"brand"_s}},
        {u"tigertag lists"_s, {}},
        {u"database status"_s, {}},
        {u"database update"_s, {}},
        {u"database send"_s, {}},
        {u"bambu read"_s, tag + QStringList{u"no-save"_s}},
        {u"bambu clone"_s, tag + QStringList{u"dump"_s, u"material"_s, u"variant"_s}},
        {u"bambu keys"_s, {u"uid"_s}},
        {u"spoolman check"_s, server},
        {u"spoolman list"_s, server + QStringList{u"archived"_s}},
        {u"spoolman link"_s, server + tag + QStringList{u"spool"_s}},
        {u"spoolman unlink"_s, server + QStringList{u"spool"_s}},
        {u"spoolman find"_s, server + tag},
        {u"spoolman send"_s, server},
        {u"firmware check"_s, {u"board"_s, u"release"_s, u"url"_s}},
        {u"firmware flash"_s, {u"board"_s, u"file"_s, u"release"_s, u"url"_s}},
        {u"wifi status"_s, {}},
        {u"wifi join"_s, {u"ssid"_s, u"wifi-password-stdin"_s}},
        {u"wifi forget"_s, {}},
        {u"wifi search"_s, {}},
        {u"wifi protect"_s, {}},
        {u"wifi unprotect"_s, {}},
        {u"passwords list"_s, {}},
        {u"passwords add"_s, {u"generate"_s}},
        {u"passwords remove"_s, {}},
        {u"passwords export"_s, {u"passphrase-stdin"_s, u"for-device"_s}},
        {u"passwords import"_s, {u"passphrase-stdin"_s}},
        {u"passwords send"_s, {u"password"_s, u"all"_s}}};
    QStringList commands;
    QStringList options{u"help"_s, u"port"_s, u"json"_s, u"reply-timeout"_s, u"confirm"_s,
                              u"reader-password-stdin"_s};
    for (const auto &[name, names] : interface) {
        commands << name;
        options << names;
        QCOMPARE(list(res.value(u"command_options"_s).toObject().value(name)), names);
    }
    options.removeDuplicates();
    QCOMPARE(list(res.value(u"commands"_s)), commands);
    QCOMPARE(list(res.value(u"options"_s)), options);
    QCOMPARE(list(res.value(u"questions"_s)),
             (QStringList{u"lock-permanent"_s, u"magic-cuid"_s, u"magic-fuid"_s, u"magic-ufuid"_s,
                          u"reset"_s, u"reset-unrecoverable"_s, u"plain-http"_s,
                          u"spoolman-move"_s, u"spoolman-unlink"_s, u"firmware-flash"_s,
                          u"password-remove"_s, u"reader-send"_s, u"block-write"_s, u"tag-clone"_s,
                          u"openprinttag-overwrite"_s, u"password-send"_s, u"ntag-cc"_s, u"protection-remove"_s,
                          u"openprinttag-replace"_s, u"magic-overwrite"_s, u"tigertag-overwrite"_s,
                          u"tigertag-signed"_s, u"openspool-overwrite"_s, u"sector-scan"_s,
                          u"spoolman-send"_s}));
    QCOMPARE(list(res.value(u"confirm_required"_s)),
             (QStringList{u"lock-permanent"_s, u"magic-fuid"_s, u"magic-ufuid"_s,
                          u"reset-unrecoverable"_s, u"reader-send"_s, u"ntag-cc"_s,
                          u"tigertag-signed"_s}));
    QCOMPARE(res.value(u"exit_codes"_s).toObject(),
             (QJsonObject{{u"ok"_s, 0}, {u"failed"_s, 1}, {u"usage"_s, 2}, {u"refused"_s, 3},
                          {u"reader"_s, 4}}));
    QVERIFY(run({u"capabilities"_s}).out.startsWith(u"cli: %1\n"_s.arg(cli::Level)));
}

// An unused option is an error
void TestCli::unusedOptions()
{
    const QJsonObject res =
        run({u"--json"_s, u"capabilities"_s}).json.value(u"result"_s).toObject();
    const QJsonObject used = res.value(u"command_options"_s).toObject();
    const QStringList general{u"help"_s, u"port"_s, u"json"_s, u"reply-timeout"_s, u"confirm"_s,
                              u"reader-password-stdin"_s};
    const QStringList flags{u"no-save"_s, u"password-stdin"_s, u"spoolman-password-stdin"_s,
                            u"archived"_s, u"generate"_s, u"passphrase-stdin"_s, u"for-device"_s, u"all"_s, u"clear"_s};
    int refused = 0;
    for (auto it = used.begin(); it != used.end(); ++it) {
        for (const QJsonValue &v : res.value(u"options"_s).toArray()) {
            const QString option = v.toString();
            if (general.contains(option) || it->toArray().contains(option))
                continue;
            QStringList args = it.key().split(u' ');
            args << u"--"_s + option;
            if (!flags.contains(option))
                args << u"11223344"_s;
            const Run r = run(QStringList{u"--json"_s} + args);
            verifyError(r, cli::Usage, u"invalid_argument"_s);
            QCOMPARE(r.json.value(u"message"_s).toString(),
                     u"%1 does not use --%2."_s.arg(it.key(), option));
            ++refused;
        }
    }
    QVERIFY(refused > 500);
    QVERIFY(m_reader->commands.isEmpty()); // refused before connecting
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
    QTest::newRow("timeout text") << QStringList{u"--reply-timeout"_s, u"abc"_s, u"version"_s}
                                  << u"invalid_argument"_s;
    QTest::newRow("timeout zero") << QStringList{u"--reply-timeout"_s, u"0"_s, u"version"_s}
                                  << u"invalid_argument"_s;
    QTest::newRow("timeout negative") << QStringList{u"--reply-timeout=-5"_s, u"version"_s}
                                      << u"invalid_argument"_s;
    for (const char *ms : {"abc", "99", "60001", "-1", ""})
        QTest::addRow("wait \"%s\"", ms)
            << QStringList{u"tag"_s, u"info"_s, u"--wait="_s + QString::fromLatin1(ms)}
            << u"invalid_argument"_s;
    for (const char *uid : {"zz", "3A1C6D", "3A1C6DA", "3A1C6DAE5F3A1C6DAE5F3A"})
        QTest::addRow("uid %s", uid) << QStringList{u"tag"_s, u"reset"_s, u"--uid"_s,
                                                    QString::fromLatin1(uid)}
                                     << u"invalid_argument"_s;
    for (const char *old : {"info", "raw", "tag scan", "ntag details", "spoolman spools"})
        QTest::newRow(old) << QString::fromLatin1(old).split(u' ') << u"unknown_command"_s;
    for (const char *old : {"--timeout", "--mcu", "--color"})
        QTest::newRow(old) << QStringList{u"version"_s, QString::fromLatin1(old), u"1"_s}
                           << u"unknown_option"_s;
    // One of them would be ignored
    QTest::newRow("two passwords")
        << QStringList{u"openspool"_s, u"unprotect"_s, u"--password"_s, u"Shelf"_s,
                       u"--password-stdin"_s}
        << u"invalid_argument"_s;
    for (const char *other : {"--material", "--variant"})
        QTest::addRow("dump and %s", other)
            << QStringList{u"bambu"_s, u"clone"_s, u"--dump"_s, u"C0FFEE01"_s,
                           QString::fromLatin1(other), u"PLA Basic"_s}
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
    const Run bad = run({u"--json"_s, u"--port"_s, u"/dev/omnispool-no-such-port"_s, u"reader"_s,
                         u"info"_s},
                        false);
    verifyError(bad, cli::ReaderProblem, u"connect_failed"_s);
}

void TestCli::notIdentified()
{
    m_reader->silent = true;
    const Run r = run({u"--json"_s, u"reader"_s, u"info"_s});
    verifyError(r, cli::ReaderProblem, u"not_identified"_s);
}

void TestCli::oneFailure_data()
{
    QTest::addColumn<QStringList>("args");
    QTest::addColumn<bool>("nfcV");
    QTest::newRow("analysis") << QStringList{u"tag"_s, u"analyse"_s} << false;
    QTest::newRow("OpenSpool") << QStringList{u"openspool"_s, u"unprotect"_s} << false;
    QTest::newRow("reset") << QStringList{u"tag"_s, u"reset"_s, u"--confirm"_s, u"reset"_s} << false;
    QTest::newRow("scan") << QStringList{u"classic"_s, u"scan"_s, u"--confirm"_s, u"sector-scan"_s} << false;
    QTest::newRow("type 5") << QStringList{u"type5"_s, u"write"_s, u"--block"_s, u"5"_s, u"--hex"_s, u"CAFE0123"_s,
                                           u"--confirm"_s, u"block-write"_s} << true;
}

// tst_coreflow fails every command; here the connection
void TestCli::oneFailure()
{
    QFETCH(QStringList, args);
    QFETCH(bool, nfcV);
    const char *const codes[] = {"no_tag", "tag_lost"};
    int failAt = -1, sent = 0;
    const char *code = "";
    QByteArray content;
    const auto attempt = [&] {
        FakeClassic classic = openSpoolCard();
        const auto slix = fake::slix2();
        useNfcV({slix});
        const auto handle = m_reader->tag;
        sent = 0;
        m_reader->tag = [&](const QJsonObject &cmd) {
            const QString name = cmd.value(u"cmd"_s).toString();
            const bool looks = name == u"select"_s; // searches all the time itself
            const bool searches = name == u"i15inv"_s;
            if (sent++ == failAt && !looks && (!searches || code == codes[0]) && name != u"mfcwrite"_s)
                return QJsonObject{{u"status"_s, u"error"_s}, {u"code"_s, QString::fromLatin1(code)}, {u"message"_s, u"Once"_s}};
            return nfcV ? handle(cmd) : classic.handle(cmd);
        };
        if (!nfcV)
            m_reader->identity = object(Fw32);
        const Run r = run(QStringList{u"--json"_s} + args);
        content = classic.memory;
        for (const fake::Bytes &block : slix->blocks)
            content.append(reinterpret_cast<const char *>(block.data()), qsizetype(block.size()));
        return r;
    };
    const Run whole = attempt();
    const QByteArray expected = content;
    const int commands = sent;
    // Each command once, the codes in turn
    for (failAt = 0; failAt < commands; failAt += commands > 40 ? 5 : 1) {
        code = codes[failAt % 2];
        const Run r = attempt();
        const QByteArray where = QByteArray::number(failAt) + '/' + QByteArray::number(commands) + ' ' + code + ": " + r.out.toUtf8();
        QVERIFY2(r.exit == whole.exit && r.json == whole.json && content == expected, where.constData());
        QVERIFY2(!r.err.contains(u"Once"_s), qPrintable(r.err)); // nobody needs to know
    }
    // As it is: the reader's own answer
    failAt = 0;
    code = codes[0];
    args = {u"reader"_s, u"send"_s, uR"({"cmd":"ntagread"})"_s, u"--confirm"_s, u"reader-send"_s};
    const Run raw = attempt();
    QCOMPARE(raw.json.value(u"result"_s).toObject().value(u"reply"_s).toObject().value(u"code"_s).toString(), u"no_tag"_s);
    QCOMPARE(sent, 1);
}

// Gone after the greeting, before the first command
void TestCli::goneBeforeStart()
{
    const auto reset = qScopeGuard([] { cli::setSecretsFactory({}); });
    for (const bool gone : {true, false}) {
        for (const QString &command : {u"reset"_s, u"analyse"_s}) {
            cleanup();
            init();
            cli::setSecretsFactory([this, gone] {
                if (gone)
                    m_device->close();
                return std::make_unique<MemorySecretBackend>();
            });
            const Run r = run({u"--json"_s, u"--wait"_s, u"100"_s, u"tag"_s, command});
            if (!gone) {
                verifyError(r, cli::Failed, u"no_tag"_s);
                continue;
            }
            verifyError(r, cli::ReaderProblem, u"no_answer"_s);
            QCOMPARE(r.json.value(u"message"_s).toString(), ReaderConnection::lostText());
            // Told once
            cleanup();
            init();
            const QString err = run({u"tag"_s, command}).err;
            QVERIFY2(err.count(ReaderConnection::lostText()) == 1, qPrintable(err));
        }
    }
    // During the first command
    cli::setSecretsFactory({});
    for (const QStringList &args : {QStringList{u"tag"_s, u"analyse"_s}, {u"type2"_s, u"details"_s}, {u"tigertag"_s, u"read"_s},
                                    {u"bambu"_s, u"read"_s}}) {
        cleanup();
        init();
        m_reader->tag = [this](const QJsonObject &) {
            m_device->close();
            return QJsonObject();
        };
        const Run r = run(QStringList{u"--json"_s, u"--reply-timeout"_s, u"50"_s, u"--wait"_s, u"100"_s} + args);
        verifyError(r, cli::ReaderProblem, u"no_answer"_s);
        QCOMPARE(r.json.value(u"message"_s).toString(), ReaderConnection::lostText());
        QVERIFY2(!r.err.contains(u"did not answer"_s), qPrintable(r.err));
    }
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
    QTest::newRow("5 bytes") << u"1DB8FA9300"_s << QString();
    QTest::newRow("dashes") << u"1D-B8-FA-93"_s << u"1DB8FA93"_s;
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
    Run r = run({u"--json"_s, u"reader"_s, u"info"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    const QJsonObject res = r.json.value(u"result"_s).toObject();
    const QJsonObject reader = res.value(u"reader"_s).toObject();
    verifyKeys(reader, {u"device"_s, u"firmware"_s, u"protocol"_s, u"supported"_s, u"mcu"_s,
                        u"board"_s, u"max_line"_s, u"max_data"_s, u"commands"_s, u"readers"_s,
                        u"chips"_s, u"events"_s});
    // Level 16: general firmware names no board
    QVERIFY(reader.value(u"board"_s).isNull());
    QCOMPARE(reader.value(u"firmware"_s).toInt(), 32);
    QCOMPARE(reader.value(u"protocol"_s).toInt(), 16);
    QCOMPARE(reader.value(u"supported"_s).toBool(), true);
    QCOMPARE(reader.value(u"max_line"_s).toInt(), 300);
    QCOMPARE(reader.value(u"max_data"_s).toInt(), 300);
    QCOMPARE(reader.value(u"readers"_s).toArray().first().toObject().value(u"chip"_s).toString(),
             u"MFRC522"_s);
    verifyKeys(reader.value(u"readers"_s).toArray().first().toObject(),
               {u"chip"_s, u"version"_s, u"rf"_s, u"raw"_s, u"bus"_s});
    // No shipped firmware: no update
    verifyKeys(res, {u"reader"_s, u"board"_s, u"shipped_firmware"_s, u"update_available"_s});
    QCOMPARE(res.value(u"board"_s).toString(), u"esp8266_d1mini"_s);
    QVERIFY(res.value(u"shipped_firmware"_s).isNull());
    QCOMPARE(res.value(u"update_available"_s), QJsonValue(false));
    // Unknown chip: no board
    QJsonObject other = object(Fw32);
    other.insert(u"mcu"_s, u"Z80"_s);
    delete m_reader;
    m_reader = new Responder(m_device, other);
    r = run({u"--json"_s, u"reader"_s, u"info"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    QVERIFY(r.json.value(u"result"_s).toObject().value(u"board"_s).isNull());
    QVERIFY(run({u"reader"_s, u"info"_s}).out.startsWith(u"Reader OmniSpool-ESP8266, firmware v32"_s));
    // Unknown board image: shown, no board chosen
    other.insert(u"mcu"_s, u"ESP32-S3"_s);
    other.insert(u"board"_s, u"esp32s3_unknown_board"_s);
    m_reader->identity = other;
    r = run({u"--json"_s, u"reader"_s, u"info"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"reader"_s).toObject().value(u"board"_s),
             QJsonValue(u"esp32s3_unknown_board"_s));
    QVERIFY(r.json.value(u"result"_s).toObject().value(u"board"_s).isNull());
    // ES3C40P board image
    other.insert(u"board"_s, u"esp32s3_lcdwiki_es3c40p"_s);
    m_reader->identity = other;
    r = run({u"--json"_s, u"reader"_s, u"info"_s});
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"board"_s), QJsonValue(u"esp32s3_lcdwiki_es3c40p"_s));
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"reader"_s).toObject().value(u"board"_s),
             QJsonValue(u"esp32s3_lcdwiki_es3c40p"_s));
    // Known board image: that board, not the chip's
    other.insert(u"mcu"_s, u"RP2040"_s);
    other.insert(u"board"_s, u"rp2040_mellow_sb2040_v3"_s);
    m_reader->identity = other;
    r = run({u"--json"_s, u"reader"_s, u"info"_s});
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"board"_s), QJsonValue(u"rp2040_mellow_sb2040_v3"_s));
    other.insert(u"mcu"_s, u"ESP32-S3"_s);
    // Non-string board counts as missing
    other.insert(u"board"_s, 5);
    m_reader->identity = other;
    r = run({u"--json"_s, u"reader"_s, u"info"_s});
    QVERIFY(r.json.value(u"result"_s).toObject().value(u"reader"_s).toObject().value(u"board"_s).isNull());
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"board"_s), QJsonValue(u"esp32s3"_s));
    // Old firmware: shown, nothing else
    m_reader->identity = object(Fw11);
    r = run({u"--json"_s, u"reader"_s, u"info"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    const QJsonObject old = r.json.value(u"result"_s).toObject().value(u"reader"_s).toObject();
    QCOMPARE(old.value(u"firmware"_s).toInt(), 11);
    QCOMPARE(old.value(u"supported"_s).toBool(true), false);
}

// Only info and firmware work without firmware 32
void TestCli::oldFirmwareRefused_data()
{
    QTest::addColumn<QStringList>("args");
    for (const char *c : {"tag info", "tag analyse", "classic scan", "tag reset", "type2 details",
                          "openspool read", "openspool unprotect", "tigertag read", "bambu read"})
        QTest::newRow(c) << QString::fromLatin1(c).split(u' ');
    QTest::newRow("reader send") << QStringList{u"reader"_s, u"send"_s, u"{\"cmd\":\"ping\"}"_s,
                                                    u"--confirm"_s, u"reader-send"_s};
    QTest::newRow("reader setting")
        << QStringList{u"--reader-setting"_s, u"auto"_s, u"tag"_s, u"info"_s};
    QTest::newRow("reader info with a setting")
        << QStringList{u"--reader-setting"_s, u"auto"_s, u"reader"_s, u"info"_s};
}

void TestCli::oldFirmwareRefused()
{
    QFETCH(QStringList, args);
    // The last one never released
    QJsonObject fw31 = object(Fw32);
    fw31.insert(u"fw"_s, 31);
    fw31.insert(u"proto"_s, 15);
    for (const QJsonObject &identity : {object(Fw11), fw31}) {
        m_reader->identity = identity;
        m_reader->commands.clear();
        const Run r = run(QStringList{u"--json"_s} + args);
        verifyError(r, cli::ReaderProblem, u"firmware_too_old"_s);
        QVERIFY(r.json.value(u"message"_s).toString().contains(u"OmniSpool needs version 32"_s));
        for (const QString &command : std::as_const(m_reader->commands))
            QCOMPARE(command, u"ping"_s);
    }
}

// Level 6: cfgset before the command
void TestCli::readerSetting()
{
    const QStringList args{u"--json"_s, u"--reader-setting"_s, u"mfrc522,i2c,addr=40"_s,
                           u"reader"_s, u"info"_s};
    // 8-bit AVR: no cfgset
    Run r = run(args);
    verifyError(r, cli::ReaderProblem, u"not_supported"_s);
    QVERIFY(!m_reader->commands.contains(u"cfgset"_s));

    // No reader chip found; cfgset finds it
    const QJsonArray empty{QJsonObject()};
    QJsonObject identity = object(Fw32);
    QJsonArray cmds = identity.value(u"cmds"_s).toArray();
    cmds << u"cfgget"_s << u"cfgset"_s;
    identity.insert(u"cmds"_s, cmds);
    identity.insert(u"readers"_s, empty);
    delete m_reader;
    m_reader = new Responder(m_device, identity);
    Responder *reader = m_reader;
    reader->tag = [reader](const QJsonObject &cmd) -> QJsonObject {
        if (cmd.value(u"cmd"_s).toString() != u"cfgset"_s)
            return {{u"status"_s, u"error"_s}, {u"code"_s, u"no_tag"_s}};
        reader->identity.insert(u"readers"_s,
                                QJsonArray{QJsonObject{{u"chip"_s, u"MFRC522"_s},
                                                       {u"rf"_s, QJsonArray{u"14a"_s}},
                                                       {u"bus"_s, u"i2c"_s}}});
        return {{u"status"_s, u"ok"_s}, {u"name"_s, u"reader"_s}, {u"value"_s, cmd.value(u"value"_s)}};
    };
    r = run(args);
    QCOMPARE(r.exit, int(cli::Ok));
    const QJsonObject cfgset = reader->sent.at(reader->commands.indexOf(u"cfgset"_s));
    QCOMPARE(cfgset.value(u"name"_s).toString(), u"reader"_s);
    QCOMPARE(cfgset.value(u"value"_s).toString(), u"mfrc522,i2c,addr=40"_s);
    const QJsonArray readers = r.json.value(u"result"_s).toObject().value(u"reader"_s).toObject()
                                   .value(u"readers"_s).toArray();
    QCOMPARE(readers.size(), 1);
    QCOMPARE(readers.first().toObject().value(u"bus"_s).toString(), u"i2c"_s);

    // The firmware refuses: its code, no command
    reader->tag = [](const QJsonObject &) -> QJsonObject {
        return {{u"status"_s, u"error"_s}, {u"code"_s, u"no_reader"_s},
                {u"message"_s, u"No reader chip answers with this setting"_s}};
    };
    reader->identity.insert(u"readers"_s, empty);
    r = run(args);
    verifyError(r, cli::ReaderProblem, u"no_reader"_s);

    // Accepted, but still no chip
    reader->tag = [](const QJsonObject &) { return QJsonObject{{u"status"_s, u"ok"_s}}; };
    r = run(args);
    verifyError(r, cli::ReaderProblem, u"no_reader"_s);
    QCOMPARE(r.json.value(u"message"_s).toString(), u"No reader chip answers with this setting."_s);
}

void TestCli::ports()
{
    // The system's ports, perhaps none
    const Run r = run({u"--json"_s, u"ports"_s}, false);
    QCOMPARE(r.exit, int(cli::Ok));
    const QJsonObject res = r.json.value(u"result"_s).toObject();
    verifyKeys(res, {u"ports"_s});
    for (const QJsonValue &p : res.value(u"ports"_s).toArray()) {
        verifyKeys(p.toObject(), {u"name"_s, u"location"_s, u"description"_s, u"manufacturer"_s,
                                  u"vendor_id"_s, u"product_id"_s});
        for (const QString &key : p.toObject().keys())
            QVERIFY(p.toObject().value(key) != QJsonValue(QString()));
    }
    QCOMPARE(cli::portJson(u"ttyUSB0"_s, u"/dev/ttyUSB0"_s, u"CP2102"_s, u"Silicon Labs"_s, 0x10C4, 0x0001),
             (QJsonObject{{u"name"_s, u"ttyUSB0"_s}, {u"location"_s, u"/dev/ttyUSB0"_s},
                          {u"description"_s, u"CP2102"_s}, {u"manufacturer"_s, u"Silicon Labs"_s},
                          {u"vendor_id"_s, u"10C4"_s}, {u"product_id"_s, u"0001"_s}}));
    // Not told: null
    QCOMPARE(cli::portJson(u"COM3"_s, u"\\\\.\\COM3"_s, {}, {}, {}, {}),
             (QJsonObject{{u"name"_s, u"COM3"_s}, {u"location"_s, u"\\\\.\\COM3"_s},
                          {u"description"_s, QJsonValue()}, {u"manufacturer"_s, QJsonValue()},
                          {u"vendor_id"_s, QJsonValue()}, {u"product_id"_s, QJsonValue()}}));
}

// Every command that reads a tag
void TestCli::tagCommands()
{
    QTest::addColumn<QStringList>("args");
    const QStringList data{u"--type"_s, u"PLA"_s, u"--brand"_s, u"Acme"_s, u"--color-hex"_s,
                           u"112233"_s, u"--min-temp"_s, u"190"_s, u"--max-temp"_s, u"220"_s};
    for (const char *c : {"tag info", "tag analyse", "type2 details", "openspool read", "openspool unprotect",
                          "tigertag read", "bambu read"})
        QTest::newRow(c) << QString::fromLatin1(c).split(u' ');
    QTest::newRow("classic scan") << ConfirmedScan;
    QTest::newRow("tag reset") << QStringList{u"tag"_s, u"reset"_s, u"--confirm"_s, u"reset"_s};
    QTest::newRow("openspool write") << QStringList{u"openspool"_s, u"write"_s} + data;
    QTest::newRow("tigertag write") << QStringList{u"tigertag"_s, u"write"_s, u"--data"_s, tigerFile(R"({"material":"PLA"})")};
    QTest::newRow("bambu clone") << QStringList{u"bambu"_s, u"clone"_s, u"--dump"_s, u"C0FFEE01"_s,
                                                u"--confirm"_s, u"magic-cuid"_s};
}

void TestCli::noTag_data()
{
    tagCommands();
    QTest::newRow("spoolman find") << QStringList{u"spoolman"_s, u"find"_s};
    QTest::newRow("spoolman link") << QStringList{u"spoolman"_s, u"link"_s, u"--spool"_s, u"5"_s};
}

void TestCli::noTag()
{
    QFETCH(QStringList, args);
    storeBambuDump(bambuCard());
    const Run r = run(QStringList{u"--json"_s} + args);
    verifyError(r, cli::Failed, u"no_tag"_s);
    QCOMPARE(r.json.value(u"message"_s).toString(), u"No tag on the reader."_s);
}

void TestCli::noAnswer_data()
{
    noTag_data();
}

void TestCli::noAnswer()
{
    QFETCH(QStringList, args);
    storeBambuDump(bambuCard());
    m_reader->mute = true;
    const Run r = run(QStringList{u"--json"_s, u"--reply-timeout"_s, u"50"_s, u"--wait"_s, u"100"_s}
                      + args);
    verifyError(r, cli::ReaderProblem, u"no_answer"_s);
    QCOMPARE(r.json.value(u"message"_s).toString(), u"The reader did not answer."_s);
}

void TestCli::uidGuard_data()
{
    tagCommands();
}

// --uid: any other tag is refused untouched
void TestCli::uidGuard()
{
    QFETCH(QStringList, args);
    storeBambuDump(bambuCard());
    FakeClassic classic(64);
    classic.block0Writable = true;
    FakeNtag ntag(u"NTAG215"_s);
    const bool type2 = args.first() == u"type2"_s || args.first() == u"tigertag"_s;
    m_reader->tag = [&](const QJsonObject &cmd) {
        return type2 ? ntag.handle(cmd) : classic.handle(cmd);
    };
    Run r = run(QStringList{u"--json"_s, u"--uid"_s, u"01020304"_s} + args);
    verifyError(r, cli::Refused, u"tag_mismatch"_s);
    for (const QString &command : std::as_const(m_reader->commands))
        QVERIFY2(command == u"ping"_s || command == u"subscribe"_s || command == u"select"_s,
                 qPrintable(command));
    QCOMPARE(classic.memory, FakeClassic(64).memory);
    // This tag, as typed
    r = run(QStringList{u"--json"_s, u"--uid"_s, type2 ? u"04:a1:b2:c3:d4:e5:f6"_s : u"3a-1c-6d-ae"_s}
            + args);
    QVERIFY2(r.json.value(u"code"_s).toString() != u"tag_mismatch"_s, qPrintable(r.out));
    QVERIFY(m_reader->commands.count(u"select"_s) > 1);
}

void TestCli::waitForTag()
{
    FakeClassic tag(64);
    m_reader->tag = [&](const QJsonObject &cmd) { return tag.handle(cmd); };
    // The reply timeout starts after the wait
    m_reader->delayMs = 250;
    QCOMPARE(run({u"--reply-timeout"_s, u"100"_s, u"--wait"_s, u"1000"_s, u"tag"_s, u"info"_s}).exit,
             int(cli::Ok));
    QCOMPARE(run({u"--reply-timeout"_s, u"50"_s, u"--wait"_s, u"100"_s, u"tag"_s, u"info"_s}).exit,
             int(cli::ReaderProblem));
    m_reader->delayMs = 0;
    const auto selects = [this] {
        QList<QJsonValue> waits;
        for (const QJsonObject &cmd : std::as_const(m_reader->sent)) {
            if (cmd.value(u"cmd"_s).toString() == u"select"_s)
                waits << cmd.value(u"timeout"_s);
        }
        return waits;
    };
    for (const QStringList &args : {QStringList{u"tag"_s, u"info"_s}, QStringList{u"tag"_s, u"analyse"_s},
                                    QStringList{u"openspool"_s, u"read"_s},
                                    QStringList{u"bambu"_s, u"read"_s}}) {
        m_reader->sent.clear();
        run(QStringList{u"--wait"_s, u"1500"_s} + args);
        QCOMPARE(selects(), QList<QJsonValue>{1500});
        // Not given: the reader's own default
        m_reader->sent.clear();
        run(args);
        QCOMPARE(selects(), QList<QJsonValue>{QJsonValue(QJsonValue::Undefined)});
    }
}

void TestCli::ntagPassword()
{
    FakeNtag tag(u"NTAG215"_s);
    m_reader->tag = [&](const QJsonObject &cmd) { return tag.handle(cmd); };
    const QStringList write{u"--json"_s, u"openspool"_s, u"write"_s, u"--type"_s, u"PLA"_s,
                            u"--brand"_s, u"Acme"_s, u"--color-hex"_s, u"112233"_s, u"--min-temp"_s,
                            u"190"_s, u"--max-temp"_s, u"220"_s};
    const QStringList typed{u"--password-stdin"_s};
    QCOMPARE(run(write + typed + QStringList{u"--protect"_s, u"password"_s}, true,
                 u"5A6B7C8DE1F2\n"_s).exit,
             int(cli::Ok));
    const QByteArray before = tag.data;
    // Missing or wrong: the same code, nothing written
    verifyError(run(write + QStringList{u"--note"_s, u"x"_s}), cli::Refused, u"password_needed"_s);
    verifyError(run(write + QStringList{u"--note"_s, u"x"_s} + typed, true, u"99999999\n"_s),
                cli::Refused, u"password_needed"_s);
    const QStringList unprotect{u"--json"_s, u"openspool"_s, u"unprotect"_s};
    verifyError(run(unprotect), cli::Refused, u"password_needed"_s);
    verifyError(run(unprotect + typed, true, u"99999999\n"_s), cli::Refused, u"password_needed"_s);
    QCOMPARE(tag.data, before);
    QCOMPARE(tag.auth0, 2);
    // Not readable without the password either
    tag.access = 0x80;
    verifyError(run(unprotect), cli::Failed, u"read_failed"_s);
    verifyError(run(unprotect + typed, true, u"99999999\n"_s), cli::Failed, u"auth_failed"_s);
    QCOMPARE(tag.auth0, 2);
    QCOMPARE(run(unprotect + typed, true, u"5A6B7C8DE1F2\n"_s).exit, int(cli::Ok));
    QCOMPARE(tag.auth0, 0xFF);
    tag.auth0 = 2;
    tag.access = 0;
    // Sent, but the end is unknown
    for (const char *code : {"tag_lost", ""}) {
        m_reader->tag = [&](const QJsonObject &cmd) -> QJsonObject {
            if (cmd.value(u"cmd"_s).toString() != u"ntagunprotect"_s)
                return tag.handle(cmd);
            if (!*code)
                return {{u"status"_s, u"event"_s}, {u"event"_s, u"log"_s}};
            return {{u"status"_s, u"error"_s}, {u"code"_s, QString::fromLatin1(code)}};
        };
        verifyError(run(unprotect + typed
                            + QStringList{u"--reply-timeout"_s, u"100"_s, u"--wait"_s, u"100"_s},
                        true, u"5A6B7C8DE1F2\n"_s),
                    cli::Failed, u"write_failed"_s);
    }
    m_reader->tag = [&](const QJsonObject &cmd) { return tag.handle(cmd); };
    QCOMPARE(run(unprotect + typed, true, u"5A6B7C8DE1F2\n"_s).exit, int(cli::Ok));
    QCOMPARE(tag.auth0, 0xFF);
    // Nothing to remove, on both kinds of tags
    const Run none = run(unprotect);
    verifyError(none, cli::Refused, u"not_protected"_s);
    QCOMPARE(none.json.value(u"message"_s).toString(), u"The tag has no password protection."_s);
    FakeClassic classic = openSpoolCard();
    const int writes = classic.writes;
    m_reader->tag = [&](const QJsonObject &cmd) { return classic.handle(cmd); };
    verifyError(run(unprotect), cli::Refused, u"not_protected"_s);
    QCOMPARE(classic.writes, writes);
    // Other reasons keep their code
    FakeClassic bambu = bambuCard();
    m_reader->tag = [&](const QJsonObject &cmd) { return bambu.handle(cmd); };
    verifyError(run(unprotect), cli::Refused, u"refused"_s);
}

void TestCli::ntagWriteStops_data()
{
    QTest::addColumn<int>("goodParts");
    QTest::addColumn<QString>("reader");
    QTest::addColumn<QString>("code");
    for (const char *reader : {"no_tag", "tag_mismatch", "tag_lost", "write_failed"}) {
        const QString r = QString::fromLatin1(reader);
        QTest::addRow("%s later", reader) << 1 << r << u"write_failed"_s;
    }
    QTest::newRow("verify_failed later") << 1 << u"verify_failed"_s << u"verify_failed"_s;
    QTest::newRow("no_tag at once") << 0 << u"no_tag"_s << u"no_tag"_s;
    QTest::newRow("several_tags at once") << 0 << u"several_tags"_s << u"several_tags"_s;
    QTest::newRow("tag_mismatch at once") << 0 << u"tag_mismatch"_s << u"tag_mismatch"_s;
    QTest::newRow("tag_lost at once") << 0 << u"tag_lost"_s << u"write_failed"_s;
}

// The data needs several lines; one fails
void TestCli::ntagWriteStops()
{
    QFETCH(int, goodParts);
    QFETCH(QString, reader);
    QFETCH(QString, code);
    FakeNtag tag(u"NTAG215"_s);
    const QByteArray before = tag.data;
    int parts = 0;
    m_reader->tag = [&](const QJsonObject &cmd) -> QJsonObject {
        if (cmd.value(u"cmd"_s).toString() == u"ntagwrite"_s && ++parts > goodParts)
            return {{u"status"_s, u"error"_s}, {u"code"_s, reader}, {u"message"_s, reader}};
        return tag.handle(cmd);
    };
    const Run r = run({u"--json"_s, u"openspool"_s, u"write"_s, u"--type"_s, u"PLA"_s, u"--brand"_s,
                       u"Acme"_s, u"--color-hex"_s, u"112233"_s, u"--min-temp"_s, u"190"_s,
                       u"--max-temp"_s, u"220"_s, u"--note"_s, QString(u"n"_s).repeated(100)});
    verifyError(r, code == u"tag_mismatch"_s ? cli::Refused : cli::Failed, code);
    // Once more, unless that cannot help
    const bool again = QStringList{u"no_tag"_s, u"tag_lost"_s, u"write_failed"_s, u"verify_failed"_s}.contains(reader);
    QCOMPARE(parts, goodParts + (again ? 2 : 1));
    QCOMPARE(tag.data != before, goodParts > 0);
}

// The data is written: never "refused"
void TestCli::ntagProtectFails_data()
{
    QTest::addColumn<QString>("protect");
    QTest::addColumn<QString>("command");
    QTest::addColumn<QString>("code"); // empty: no answer
    for (const char *code : {"tag_mismatch", "no_tag", "locked", "auth_failed", ""}) {
        QTest::addRow("password, \"%s\"", code) << u"password"_s << u"ntagprotect"_s
                                                << QString::fromLatin1(code);
        QTest::addRow("lock, \"%s\"", code) << u"lock"_s << u"ntaglock"_s << QString::fromLatin1(code);
    }
}

void TestCli::ntagProtectFails()
{
    QFETCH(QString, protect);
    QFETCH(QString, command);
    QFETCH(QString, code);
    FakeNtag tag(u"NTAG215"_s);
    const QByteArray before = tag.data;
    m_reader->tag = [&](const QJsonObject &cmd) -> QJsonObject {
        if (cmd.value(u"cmd"_s).toString() != command)
            return tag.handle(cmd);
        if (code.isEmpty()) // the reply gets lost
            return {{u"status"_s, u"event"_s}, {u"event"_s, u"log"_s}};
        return {{u"status"_s, u"error"_s}, {u"code"_s, code}, {u"message"_s, code}};
    };
    QStringList args{u"--json"_s, u"openspool"_s, u"write"_s, u"--type"_s, u"PLA"_s, u"--brand"_s,
                     u"Acme"_s, u"--color-hex"_s, u"112233"_s, u"--min-temp"_s, u"190"_s,
                     u"--max-temp"_s, u"220"_s, u"--protect"_s, protect, u"--confirm"_s,
                     u"lock-permanent"_s, u"--reply-timeout"_s, u"100"_s, u"--wait"_s, u"100"_s};
    if (protect == u"password"_s)
        args << u"--password-stdin"_s;
    const Run r = run(args, true, u"5A6B7C8DE1F2\n"_s);
    // Lock unanswered: it may be done
    verifyError(r, cli::Failed, protect == u"lock"_s && code.isEmpty() ? u"lock_incomplete"_s : u"protect_failed"_s);
    QVERIFY(r.json.value(u"message"_s).toString().startsWith(u"The data is written, but"_s));
    QVERIFY(tag.data != before);
}

void TestCli::tagInfo()
{
    FakeClassic tag(64);
    tag.block0Writable = true;
    m_reader->tag = [&](const QJsonObject &cmd) { return tag.handle(cmd); };
    const Run r = run({u"--json"_s, u"tag"_s, u"info"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    const QJsonObject res = r.json.value(u"result"_s).toObject();
    verifyKeys(res, {u"tag"_s, u"modes"_s});
    verifyTag(res.value(u"tag"_s), u"3A1C6DAE"_s, u"classic"_s, u"MIFARE_1K"_s);
    const QJsonObject identity = res.value(u"tag"_s).toObject();
    QCOMPARE(identity.value(u"chip"_s).toString(), u"MIFARE Classic 1K"_s);
    QCOMPARE(identity.value(u"magic"_s).toArray(), QJsonArray{u"gen2"_s});
    QCOMPARE(identity.value(u"iso14443a"_s).toObject().value(u"atqa"_s).toString(), u"0004"_s);
    QCOMPARE(identity.value(u"iso14443a"_s).toObject().value(u"sak"_s).toString(), u"08"_s);
    QVERIFY(identity.value(u"iso14443a"_s).toObject().value(u"getver"_s).isNull());
    QVERIFY(identity.value(u"iso14443a"_s).toObject().value(u"sig"_s).isNull());
    QVERIFY(identity.value(u"nxp_original"_s).isNull());
    QStringList modes;
    for (const QJsonValue &m : res.value(u"modes"_s).toArray()) {
        verifyKeys(m.toObject(), {u"mode"_s, u"possible"_s, u"note"_s});
        modes << m.toObject().value(u"mode"_s).toString();
    }
    QCOMPARE(modes, (QStringList{u"spoolman_link"_s, u"openspool_write"_s,
                                 u"openprinttag_write"_s, u"tigertag_write"_s, u"bambu_read"_s,
                                 u"bambu_clone"_s}));
    QCOMPARE(m_reader->commands.count(u"select"_s), 1);
    const Run t = run({u"tag"_s, u"info"_s});
    QVERIFY(t.out.startsWith(u"MIFARE Classic 1K, UID 3A1C6DAE"_s));
    QVERIFY(t.out.contains(u"\nModes:\n"_s));
    // The model is the type of an NTAG
    FakeNtag ntag(u"NTAG215"_s);
    m_reader->tag = [&](const QJsonObject &cmd) { return ntag.handle(cmd); };
    const QJsonObject second =
        run({u"--json"_s, u"tag"_s, u"info"_s}).json.value(u"result"_s).toObject();
    verifyTag(second.value(u"tag"_s), u"04A1B2C3D4E5F6"_s, u"type2"_s, u"NTAG215"_s);
    QCOMPARE(second.value(u"tag"_s).toObject().value(u"iso14443a"_s).toObject().value(u"getver"_s)
                 .toString(),
             u"0004040201001103"_s);
    // Firmware before 36: origin not checked
    QVERIFY(second.value(u"tag"_s).toObject().value(u"nxp_original"_s).isNull());
    // No answer to READ_SIG: clone, with a warning
    ntag.sig = QString();
    const QJsonObject third = run({u"--json"_s, u"tag"_s, u"info"_s}).json.value(u"result"_s).toObject();
    const QJsonObject clone = third.value(u"tag"_s).toObject();
    QCOMPARE(clone.value(u"nxp_original"_s), QJsonValue(false));
    QCOMPARE(clone.value(u"iso14443a"_s).toObject().value(u"sig"_s), QJsonValue(u""_s));
    QCOMPARE(clone.value(u"chip"_s).toString(), u"NTAG215 clone"_s);
    QVERIFY(third.value(u"modes"_s).toArray().at(1).toObject().value(u"note"_s).toString()
                .contains(u"not an NXP original"_s));
    // The analysis names the reason
    QVERIFY(run({u"tag"_s, u"analyse"_s}).out.contains(u"Not an NXP original"_s));
    // Unknown chip: no family
    m_reader->tag = [](const QJsonObject &) -> QJsonObject {
        return {{u"status"_s, u"ok"_s}, {u"uid"_s, u"01020304"_s}, {u"type"_s, u"UNKNOWN"_s},
                {u"atqa"_s, u"0001"_s}, {u"sak"_s, u"20"_s}};
    };
    const QJsonObject unknown = run({u"--json"_s, u"tag"_s, u"info"_s}).json.value(u"result"_s)
                                    .toObject().value(u"tag"_s).toObject();
    QVERIFY(unknown.value(u"family"_s).isNull());
    QCOMPARE(unknown.value(u"magic_checked"_s), QJsonValue(false));
}

void TestCli::tagInfoErrors()
{
    // No tag: the reader's code, translated text
    Run r = run({u"--json"_s, u"tag"_s, u"info"_s});
    verifyError(r, cli::Failed, u"no_tag"_s);
    QCOMPARE(r.json.value(u"message"_s).toString(), u"No tag on the reader."_s);
    QVERIFY(r.err.contains(u"No tag on the reader."_s));
    // Text mode: logged once, no second line
    r = run({u"tag"_s, u"info"_s});
    QCOMPARE(r.exit, int(cli::Failed));
    QCOMPARE(r.err.count(u"No tag on the reader."_s), 1);
}

void TestCli::tagScan()
{
    FakeClassic tag(64);
    m_reader->tag = [&tag](const QJsonObject &cmd) -> QJsonObject {
        if (cmd.value(u"cmd"_s).toString() != u"scan"_s)
            return tag.handle(cmd);
        return QJsonDocument::fromJson(
                   R"({"status":"ok","uid":"3A1C6DAE","type":"MIFARE_1K","sectors":[)"
                   R"({"s":1,"key":"FFFFFFFFFFFF","slot":"B","read":true,"write":true},)"
                   R"({"s":2,"key":"D3F7D3F7D3F7","slot":"A","read":true,"write":false},)"
                   R"({"s":3,"key":"-","slot":"-","read":false,"write":false}]})")
            .object();
    };
    const Run r = run(QStringList{u"--json"_s} + ConfirmedScan);
    QCOMPARE(r.exit, int(cli::Ok));
    const QJsonObject res = r.json.value(u"result"_s).toObject();
    verifyKeys(res, {u"tag"_s, u"sectors"_s, u"sectors_writable"_s});
    verifyTag(res.value(u"tag"_s), u"3A1C6DAE"_s, u"classic"_s, u"MIFARE_1K"_s);
    QCOMPARE(res.value(u"sectors_writable"_s).toInt(), 1);
    const QJsonArray sectors = res.value(u"sectors"_s).toArray();
    QCOMPARE(sectors.size(), 3);
    QCOMPARE(sectors.at(1).toObject(),
             (QJsonObject{{u"sector"_s, 2}, {u"key"_s, u"D3F7D3F7D3F7"_s}, {u"slot"_s, u"A"_s},
                          {u"read"_s, true}, {u"write"_s, false}}));
    // No key fits: null
    QCOMPARE(sectors.at(2).toObject(),
             (QJsonObject{{u"sector"_s, 3}, {u"key"_s, QJsonValue()}, {u"slot"_s, QJsonValue()},
                          {u"read"_s, false}, {u"write"_s, false}}));
    const Run t = run(ConfirmedScan);
    QCOMPARE(t.exit, int(cli::Ok));
    QVERIFY(t.out.endsWith(u"1 of 3 sectors writable.\n"_s));
}

void TestCli::tagScanAsks()
{
    FakeClassic tag(64);
    m_reader->tag = [&tag](const QJsonObject &cmd) { return tag.handle(cmd); };
    const QByteArray before = tag.memory;
    m_reader->commands.clear();
    QCOMPARE(run({u"--json"_s, u"tag"_s, u"analyse"_s}).exit, int(cli::Ok));
    const QStringList analysis = std::exchange(m_reader->commands, {});
    const QString question = u"writes the first block of each sector back unchanged"_s;
    for (const QStringList &more : {QStringList{}, QStringList{u"--confirm"_s, u"reset"_s}}) {
        const Run r = run(QStringList{u"--json"_s, u"classic"_s, u"scan"_s} + more);
        verifyError(r, cli::Refused, u"declined"_s);
        QVERIFY(r.json.value(u"message"_s).toString().contains(u"--confirm sector-scan"_s));
        QVERIFY(r.err.contains(question));
        QCOMPARE(std::exchange(m_reader->commands, {}), analysis);
        QCOMPARE(tag.memory, before);
    }
    QCOMPARE(run(QStringList{u"--json"_s} + ConfirmedScan).exit, int(cli::Ok));
    QCOMPARE(m_reader->commands.count(u"scan"_s), 1);
    // Refused by the check: no question
    FakeNtag ntag(u"NTAG213"_s);
    m_reader->tag = [&ntag](const QJsonObject &cmd) { return ntag.handle(cmd); };
    const Run r = run({u"--json"_s, u"classic"_s, u"scan"_s});
    verifyError(r, cli::Refused, u"refused"_s);
    QVERIFY(!r.err.contains(question));
}

void TestCli::tagScanErrors()
{
    Run r = run(QStringList{u"--json"_s} + ConfirmedScan);
    verifyError(r, cli::Failed, u"no_tag"_s);
    QVERIFY(!m_reader->commands.contains(u"scan"_s));
}

void TestCli::tagScanWithKeys()
{
    delete m_reader;
    m_reader = new Responder(m_device, object(Fw32));
    FakeClassic tag = bambuCard();
    m_reader->tag = [&](const QJsonObject &cmd) { return tag.handle(cmd); };
    Run r = run(QStringList{u"--json"_s} + ConfirmedScan);
    QCOMPARE(r.exit, int(cli::Ok));
    // Checked first, then scanned with its keys
    const QStringList order = m_reader->commands.mid(m_reader->commands.indexOf(u"select"_s));
    QCOMPARE(order.last(), u"scan"_s);
    QCOMPARE(order.count(u"scan"_s), 1);
    QCOMPARE(tag.writes, 0);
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
    // Writes blocks back: only to the checked tag
    QCOMPARE(m_reader->sent.last().value(u"uid"_s).toString(), tag.uid);
}

void TestCli::tagScanKeysFallBack()
{
    delete m_reader;
    m_reader = new Responder(m_device, object(Fw32));
    // Wrong keys: the dictionary finds the transport key
    FakeClassic plain(64);
    m_reader->tag = [&](const QJsonObject &cmd) { return plain.handle(cmd); };
    Run r = run(QStringList{u"--json"_s} + ConfirmedScan);
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(plain.scanKeys.size(), 192);
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"sectors_writable"_s).toInt(), 15);
    for (const QJsonValue &v : r.json.value(u"result"_s).toObject().value(u"sectors"_s).toArray())
        QCOMPARE(v.toObject().value(u"key"_s).toString(), u"FFFFFFFFFFFF"_s);
    // 4K: no Bambu tag, no derived keys
    FakeClassic big(256);
    m_reader->tag = [&](const QJsonObject &cmd) { return big.handle(cmd); };
    r = run(QStringList{u"--json"_s} + ConfirmedScan);
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(big.scanKeys.size(), 0);
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"sectors"_s).toArray().size(), 39);
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"sectors_writable"_s).toInt(), 39);
    // NTAG: refused before the scan is sent
    FakeNtag ntag(u"NTAG213"_s);
    m_reader->tag = [&](const QJsonObject &cmd) { return ntag.handle(cmd); };
    m_reader->commands.clear();
    verifyError(run(QStringList{u"--json"_s} + ConfirmedScan), cli::Refused, u"refused"_s);
    QVERIFY(!m_reader->commands.contains(u"scan"_s));
    // No tag: the error of select
    m_reader->tag = nullptr;
    verifyError(run(QStringList{u"--json"_s} + ConfirmedScan), cli::Failed, u"no_tag"_s);
}

void TestCli::ntagDetails()
{
    FakeNtag tag(u"NTAG213"_s);
    m_reader->tag = [&](const QJsonObject &cmd) { return tag.handle(cmd); };
    const Run r = run({u"--json"_s, u"type2"_s, u"details"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    const QJsonObject res = r.json.value(u"result"_s).toObject();
    const QStringList keys{u"pages"_s, u"cc"_s, u"lock"_s, u"auth0"_s, u"access"_s, u"formatted"_s,
                           u"password_protected"_s, u"read_only"_s, u"ndef_capacity"_s, u"ndef"_s,
                           u"data"_s};
    verifyKeys(res, keys + QStringList{u"tag"_s});
    verifyTag(res.value(u"tag"_s), tag.uid, u"type2"_s, u"NTAG213"_s);
    QCOMPARE(res.value(u"access"_s).toString(), u"00"_s);
    // The same object in the analysis
    const QJsonObject analysis =
        run({u"--json"_s, u"tag"_s, u"analyse"_s}).json.value(u"result"_s).toObject();
    verifyKeys(analysis, {u"tag"_s, u"content"_s, u"content_detail"_s, u"type_mismatch"_s,
                          u"reset"_s, u"text"_s, u"type2"_s});
    verifyKeys(analysis.value(u"type2"_s).toObject(), keys);
    QCOMPARE(res.value(u"pages"_s).toInt(), 45);
    QCOMPARE(res.value(u"data"_s).toString().size(), 36 * 4 * 2);
    verifyKeys(res.value(u"ndef"_s).toObject(), {u"found"_s, u"valid"_s, u"size"_s, u"records"_s});
    QVERIFY(run({u"type2"_s, u"details"_s}).out.contains(u"Capability container: "_s));
}

void TestCli::ntagDetailsSplitRead()
{
    // NTAG216: only in page ranges
    FakeNtag tag(u"NTAG216"_s);
    tag.replyLimit = 300;
    m_reader->tag = [&](const QJsonObject &cmd) { return tag.handle(cmd); };
    const Run r = run({u"--json"_s, u"type2"_s, u"details"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"data"_s).toString(),
             QString::fromLatin1(tag.data.toHex().toUpper()));
    QVERIFY(tag.rangedReads > 1);
}

void TestCli::ntagDetailsErrors()
{
    Run r = run({u"--json"_s, u"type2"_s, u"details"_s});
    verifyError(r, cli::Failed, u"no_tag"_s);
    // A reply without NTAG data
    m_reader->tag = [](const QJsonObject &) -> QJsonObject {
        return {{u"status"_s, u"ok"_s}, {u"uid"_s, u"04A1B2C3D4E5F6"_s}};
    };
    r = run({u"--json"_s, u"type2"_s, u"details"_s});
    verifyError(r, cli::ReaderProblem, u"unexpected_reply"_s);
}

void TestCli::tagAnalyse()
{
    FakeClassic tag = openSpoolCard();
    m_reader->tag = [&](const QJsonObject &cmd) { return tag.handle(cmd); };
    const int writes = tag.writes;
    const Run r = run({u"--json"_s, u"tag"_s, u"analyse"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    const QJsonObject res = r.json.value(u"result"_s).toObject();
    verifyKeys(res, {u"tag"_s, u"content"_s, u"content_detail"_s, u"type_mismatch"_s, u"reset"_s,
                     u"text"_s, u"classic"_s});
    verifyTag(res.value(u"tag"_s), tag.uid, u"classic"_s, u"MIFARE_1K"_s);
    QCOMPARE(res.value(u"content"_s).toString(), u"openspool"_s);
    QVERIFY(res.value(u"type_mismatch"_s).isNull());
    verifyKeys(res.value(u"reset"_s).toObject(),
               {u"possible"_s, u"steps"_s, u"keeps"_s, u"blockers"_s});
    const QJsonObject classic = res.value(u"classic"_s).toObject();
    verifyKeys(classic, {u"sectors"_s, u"sectors_open"_s, u"block0_writable"_s});
    QCOMPARE(classic.value(u"sectors_open"_s).toInt(), 16);
    QCOMPARE(classic.value(u"block0_writable"_s), QJsonValue(false));
    QCOMPARE(classic.value(u"sectors"_s).toArray().at(1).toObject(),
             (QJsonObject{{u"sector"_s, 1}, {u"kind"_s, u"ndef"_s}, {u"key_a"_s, u"D3F7D3F7D3F7"_s},
                          {u"key_b"_s, u"FFFFFFFFFFFF"_s}, {u"key_b_from_password"_s, false},
                          {u"access_bits"_s, u"7F0788"_s}}));
    QCOMPARE(res.value(u"reset"_s).toObject().value(u"possible"_s).toBool(), true);
    QCOMPARE(tag.writes, writes); // analysis never writes
    const Run t = run({u"tag"_s, u"analyse"_s});
    QVERIFY(t.out.contains(u"Content:  OpenSpool (PLA, Acme, #112233)"_s));
    // No key fits: null
    tag.setTrailer(5, QByteArray::fromHex("112233445566"), QByteArray::fromHex("FF0780"), 0x69,
                   mfc::transportKey());
    const QJsonObject closed = run({u"--json"_s, u"tag"_s, u"analyse"_s}).json.value(u"result"_s)
                                   .toObject().value(u"classic"_s).toObject().value(u"sectors"_s)
                                   .toArray().at(5).toObject();
    for (const QString &key : {u"key_a"_s, u"key_b"_s, u"access_bits"_s})
        QVERIFY2(closed.value(key).isNull(), qPrintable(key));
}

void TestCli::type5TagInfo()
{
    auto tag = fake::slix2();
    tag->dsfid = 0xA5;
    useNfcV({tag});
    Run r = run({u"--json"_s, u"tag"_s, u"info"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(r.json.value(u"command"_s).toString(), u"tag info"_s);
    QJsonObject res = r.json.value(u"result"_s).toObject();
    verifyKeys(res, {u"tag"_s, u"modes"_s});
    verifyTagV(res.value(u"tag"_s), u"E0040108662F6FBC"_s);
    QCOMPARE(res.value(u"tag"_s).toObject().value(u"chip"_s).toString(), u"ICODE SLIX2"_s);
    QCOMPARE(res.value(u"tag"_s).toObject().value(u"iso15693"_s).toObject(),
             (QJsonObject{{u"dsfid"_s, u"A5"_s}, {u"afi"_s, u"00"_s}, {u"ic_reference"_s, u"01"_s},
                          {u"manufacturer"_s, u"NXP"_s}, {u"block_count"_s, 80},
                          {u"block_size"_s, 4}, {u"sig"_s, QJsonValue::Null}}));
    QHash<QString, bool> possible;
    for (const QJsonValue &m : res.value(u"modes"_s).toArray())
        possible.insert(m[u"mode"_s].toString(), m[u"possible"_s].toBool());
    QCOMPARE(possible, (QHash<QString, bool>{{u"spoolman_link"_s, true}, {u"openspool_write"_s, false},
                                             {u"openprinttag_write"_s, true}, {u"bambu_read"_s, false},
                                             {u"bambu_clone"_s, false}, {u"tigertag_write"_s, false}}));
    r = run({u"tag"_s, u"info"_s});
    QVERIFY(r.out.startsWith(u"ICODE SLIX2, UID E0040108662F6FBC, DSFID A5, AFI 00, 80 blocks of 4 bytes\n"_s));
    QVERIFY(!r.out.contains(u"Magic"_s));
    // Not reported: null
    tag->hasSystemInfo = false;
    res = run({u"--json"_s, u"tag"_s, u"info"_s}).json.value(u"result"_s).toObject();
    verifyTagV(res.value(u"tag"_s), u"E0040108662F6FBC"_s);
    const QJsonObject iso = res.value(u"tag"_s).toObject().value(u"iso15693"_s).toObject();
    for (const char *key : {"afi", "ic_reference", "block_count", "block_size"})
        QVERIFY2(iso.value(QLatin1StringView(key)).isNull(), key);
    QCOMPARE(tag->writes + tag->others, 0);
}

void TestCli::type5Details()
{
    auto tag = fake::slix2();
    tag->locked = {1};
    tag->readProtected = {60};
    const QByteArray data = QByteArray::fromHex("E1402701") + ndef::wrapTlv(ndef::encodeMessage(
        {{ndef::TnfMimeMedia, "application/vnd.openprinttag", QByteArray(20, char(0xA0))}}));
    for (int i = 0; i < data.size(); i++)
        tag->blocks[size_t(i / 4)][size_t(i % 4)] = uint8_t(data.at(i));
    useNfcV({tag});
    Run r = run({u"--json"_s, u"type5"_s, u"details"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    const QJsonObject res = r.json.value(u"result"_s).toObject();
    const QStringList keys{u"block_size"_s, u"blocks"_s, u"locked"_s, u"ndef"_s, u"page_protection"_s};
    verifyKeys(res, keys + QStringList{u"tag"_s});
    QCOMPARE(res.value(u"page_protection"_s).toObject(),
             (QJsonObject{{u"pointer"_s, 0}, {u"conditions"_s, u"00"_s}, {u"locked"_s, false}}));
    // The fake answers READ SIGNATURE with error 01h
    verifyTagV(res.value(u"tag"_s), u"E0040108662F6FBC"_s, false);
    QCOMPARE(res.value(u"tag"_s).toObject().value(u"iso15693"_s).toObject().value(u"sig"_s), QJsonValue(u""_s));
    QCOMPARE(res.value(u"block_size"_s).toInt(), 4);
    QCOMPARE(res.value(u"locked"_s).toArray(), QJsonArray{1});
    const QJsonArray blocks = res.value(u"blocks"_s).toArray();
    QCOMPARE(blocks.size(), 80);
    QCOMPARE(blocks.at(0).toString(), u"E1402701"_s);
    QVERIFY(blocks.at(60).isNull());
    QCOMPARE(blocks.at(61).toString(), u"00000000"_s);
    verifyKeys(res.value(u"ndef"_s).toObject(), {u"found"_s, u"valid"_s, u"size"_s, u"records"_s});
    QCOMPARE(res.value(u"ndef"_s).toObject().value(u"records"_s).toArray(),
             (QJsonArray{QJsonObject{{u"tnf"_s, 2}, {u"type"_s, u"application/vnd.openprinttag"_s},
                                     {u"size"_s, 20}}}));
    // The same object in the analysis
    r = run({u"--json"_s, u"tag"_s, u"analyse"_s});
    const QJsonObject analysis = r.json.value(u"result"_s).toObject();
    verifyKeys(analysis, {u"tag"_s, u"content"_s, u"content_detail"_s, u"type_mismatch"_s,
                          u"reset"_s, u"text"_s, u"type5"_s});
    QJsonObject same = res;
    same.remove(u"tag"_s);
    QCOMPARE(analysis.value(u"type5"_s).toObject(), same);
    QCOMPARE(analysis.value(u"content"_s).toString(), u"openprinttag"_s);
    QCOMPARE(analysis.value(u"reset"_s).toObject().value(u"possible"_s), QJsonValue(false));
    r = run({u"type5"_s, u"details"_s});
    QVERIFY(r.out.contains(u"\n    1: 00 00 00 00 (locked)\n"_s) || r.out.contains(u" (locked)\n"_s));
    QVERIFY(r.out.contains(u"\n   60: not readable\n"_s));
    QVERIFY(r.out.contains(u"\n   79: 00 00 00 00 (counter)\n"_s));
    r = run({u"tag"_s, u"analyse"_s});
    QVERIFY(r.out.contains(u"80 blocks of 4 bytes"_s));
    QVERIFY(r.out.contains(u"Locked: 1"_s));
    QVERIFY(r.out.contains(u"Not readable: 60"_s));
    // Lock status not known
    tag->hasOption = false;
    r = run({u"--json"_s, u"type5"_s, u"details"_s});
    QVERIFY(r.json.value(u"result"_s).toObject().value(u"locked"_s).isNull());
    QCOMPARE(tag->writes + tag->others, 0);
    // Genuine SLIX2
    auto genuine = fake::slix2Genuine();
    useNfcV({genuine});
    r = run({u"--json"_s, u"type5"_s, u"details"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    const QJsonObject nxp = r.json.value(u"result"_s).toObject().value(u"tag"_s).toObject();
    verifyTagV(nxp, u"E00401086FC2621F"_s, true);
    QCOMPARE(nxp.value(u"chip"_s).toString(), u"ICODE SLIX2"_s);
    QCOMPARE(nxp.value(u"iso15693"_s).toObject().value(u"sig"_s).toString(),
             u"9F47BF33D9ED62A62AFEF5685BC4006CFB290C344EAD5C5B49BF976804A9EE62"_s);
    QVERIFY(!run({u"tag"_s, u"analyse"_s}).out.contains(u"NXP original"_s));
    QCOMPARE(genuine->writes + genuine->others, 0);
}

void TestCli::type5DetailsErrors()
{
    // RC522: no ISO 15693
    QFile optData(m_dir.filePath(u"opt.json"_s));
    QVERIFY(optData.open(QIODevice::WriteOnly));
    optData.write(R"({"data":{"main":{"material_class":"FFF"}}})");
    optData.close();
    for (const QStringList &args : {QStringList{u"type5"_s, u"details"_s},
                                    QStringList{u"type5"_s, u"write"_s, u"--block"_s, u"5"_s, u"--hex"_s,
                                                u"CAFE0001"_s},
                                    QStringList{u"openprinttag"_s, u"read"_s},
                                    QStringList{u"openprinttag"_s, u"write"_s, u"--data"_s, optData.fileName()},
                                    QStringList{u"openprinttag"_s, u"unprotect"_s}}) {
        const Run r = run(QStringList{u"--json"_s} + args);
        verifyError(r, cli::ReaderProblem, u"not_supported"_s);
        QVERIFY(r.json.value(u"message"_s).toString().contains(u"MFRC522"_s));
        QVERIFY(!m_reader->commands.contains(u"select"_s));
    }
    // No tag, another tag, another kind
    useNfcV({});
    const QStringList details{u"--json"_s, u"--wait"_s, u"100"_s, u"type5"_s, u"details"_s};
    verifyError(run(details), cli::Failed, u"no_tag"_s);
    QVERIFY(m_reader->commands.contains(u"i15inv"_s));
    useNfcV({fake::slix2()});
    verifyError(run(details + QStringList{u"--uid"_s, u"E0040108662F6FBD"_s}), cli::Refused,
                u"tag_mismatch"_s);
    QCOMPARE(run(details + QStringList{u"--uid"_s, u"e0:04:01:08:66:2f:6f:bc"_s}).exit, int(cli::Ok));
    FakeClassic classic(64);
    m_reader->tag = [&](const QJsonObject &cmd) { return classic.handle(cmd); };
    verifyError(run(details), cli::Failed, u"wrong_tag"_s);
    verifyError(run({u"--json"_s, u"--wait"_s, u"100"_s, u"type5"_s, u"write"_s, u"--block"_s, u"5"_s,
                     u"--hex"_s, u"CAFE0001"_s, u"--confirm"_s, u"block-write"_s}),
                cli::Refused, u"refused"_s);
    QCOMPARE(classic.memory, FakeClassic(64).memory);
    // Memory closed
    auto closed = fake::slix2();
    closed->hasSystemInfo = false;
    for (int i = 0; i < 80; i++)
        closed->readProtected.insert(i);
    useNfcV({closed});
    verifyError(run(details), cli::Failed, u"read_failed"_s);
}

void TestCli::type5Write()
{
    auto tag = fake::slix2();
    tag->blocks[5] = {1, 2, 3, 4};
    useNfcV({tag});
    const QStringList write{u"--json"_s, u"type5"_s, u"write"_s, u"--block"_s, u"5"_s, u"--hex"_s,
                            u"ca:fe 00-01"_s};
    Run r = run(write);
    verifyError(r, cli::Refused, u"declined"_s);
    QVERIFY(r.json.value(u"message"_s).toString().contains(u"--confirm block-write"_s));
    QCOMPARE(tag->writes, 0);
    r = run(write + QStringList{u"--confirm"_s, u"block-write"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    const QJsonObject res = r.json.value(u"result"_s).toObject();
    verifyKeys(res, {u"tag"_s, u"block"_s, u"before"_s, u"data"_s});
    verifyTagV(res.value(u"tag"_s), u"E0040108662F6FBC"_s, false);
    QCOMPARE(res.value(u"block"_s).toInt(), 5);
    QCOMPARE(res.value(u"before"_s).toString(), u"01020304"_s);
    QCOMPARE(res.value(u"data"_s).toString(), u"CAFE0001"_s);
    QVERIFY(tag->blocks[5] == (fake::Bytes{0xCA, 0xFE, 0x00, 0x01}));
    QCOMPARE(tag->writes, 1);
    QCOMPARE(tag->others, 0);
    // Only WRITE SINGLE BLOCK may write
    for (const QJsonObject &cmd : std::as_const(m_reader->sent)) {
        if (cmd.value(u"cmd"_s).toString() == u"i15xfer"_s) {
            const QString code = cmd.value(u"data"_s).toString().left(2);
            // AB, BD: NXP system information, signature; read only
            QVERIFY2(QStringList({u"20"_s, u"21"_s, u"23"_s, u"2B"_s, u"AB"_s, u"BD"_s}).contains(code),
                     qPrintable(code));
        }
    }
    // Taken away while writing
    tag->removeAt = tag->requests + 11;
    r = run(write + QStringList{u"--confirm"_s, u"block-write"_s, u"--wait"_s, u"100"_s});
    QVERIFY(tag->gone);
    QCOMPARE(r.exit, int(cli::Failed));
}

void TestCli::type5WriteArguments_data()
{
    QTest::addColumn<QStringList>("args");
    QTest::addColumn<QString>("code");
    QTest::newRow("nothing") << QStringList{} << u"missing_argument"_s;
    QTest::newRow("no data") << QStringList{u"--block"_s, u"5"_s} << u"missing_argument"_s;
    QTest::newRow("no block") << QStringList{u"--hex"_s, u"CAFE0001"_s} << u"missing_argument"_s;
    for (const char *block : {"-1", "x", "", "5.5", "0x05", "99999999999"})
        QTest::addRow("block \"%s\"", block)
            << QStringList{u"--block="_s + QString::fromLatin1(block), u"--hex"_s, u"CAFE0001"_s}
            << u"invalid_argument"_s;
    for (const char *hex : {"", "CAFE000", "CAFE000G", "0xCAFE0001", "- -"})
        QTest::addRow("hex \"%s\"", hex)
            << QStringList{u"--block"_s, u"5"_s, u"--hex="_s + QString::fromLatin1(hex)}
            << u"invalid_argument"_s;
}

void TestCli::type5WriteArguments()
{
    QFETCH(QStringList, args);
    QFETCH(QString, code);
    useNfcV({fake::slix2()});
    verifyError(run(QStringList{u"--json"_s, u"type5"_s, u"write"_s, u"--confirm"_s, u"block-write"_s} + args),
                cli::Usage, code);
    QVERIFY(m_reader->commands.isEmpty());
}

void TestCli::type5WriteRefused_data()
{
    QTest::addColumn<QString>("block");
    QTest::addColumn<QString>("hex");
    QTest::newRow("locked") << u"1"_s << u"CAFE0001"_s;
    QTest::newRow("counter") << u"79"_s << u"CAFE0001"_s;
    QTest::newRow("behind the end") << u"80"_s << u"CAFE0001"_s;
    QTest::newRow("too short") << u"5"_s << u"CAFE"_s;
    QTest::newRow("too long") << u"5"_s << u"CAFE000102"_s;
    QTest::newRow("password") << u"20"_s << u"CAFE0001"_s;
    QTest::newRow("protection not told") << u"5"_s << u"CAFE0001"_s;
}

void TestCli::type5WriteRefused()
{
    QFETCH(QString, block);
    QFETCH(QString, hex);
    auto tag = fake::slix2();
    tag->locked = {1};
    tag->pointer = 16; // page H from block 16
    tag->conditions = 0x20;
    tag->noNxpInfo = QByteArray(QTest::currentDataTag()) == "protection not told";
    useNfcV({tag});
    verifyError(run({u"--json"_s, u"type5"_s, u"write"_s, u"--block"_s, block, u"--hex"_s, hex,
                     u"--confirm"_s, u"block-write"_s}),
                cli::Refused, u"refused"_s);
    QCOMPARE(tag->writes + tag->others, 0);
}

// The check outlives one lost answer
void TestCli::type5WriteRefusedAfterLoss()
{
    int sent = 0, lostAt = -1, times = 0;
    auto tag = fake::slix2();
    useNfcV({tag});
    m_reader->tag = [&](const QJsonObject &cmd) {
        if (cmd.value(u"cmd"_s) != u"i15xfer"_s)
            return m_nfcV->handle(cmd);
        const int at = sent++;
        if (lostAt < 0 || at < lostAt || at >= lostAt + times)
            return m_nfcV->handle(cmd);
        return QJsonObject{{u"id"_s, cmd.value(u"id"_s)}, {u"status"_s, u"error"_s}, {u"code"_s, u"tag_lost"_s},
                           {u"message"_s, u"Tag lost"_s}};
    };
    const QStringList write{u"--json"_s, u"type5"_s, u"write"_s, u"--block"_s, u"79"_s, u"--hex"_s, u"00000000"_s,
                            u"--confirm"_s, u"block-write"_s};
    verifyError(run(write), cli::Refused, u"refused"_s);
    const int whole = sent;
    QVERIFY(whole > 4);
    for (int k = 0; k < whole; ++k) {
        for (const int n : {1, 2}) {
            sent = 0;
            lostAt = k;
            times = n;
            const Run r = run(write);
            verifyError(r, n == 1 ? cli::Refused : cli::Failed, n == 1 ? u"refused"_s : u"tag_lost"_s);
        }
    }
    QCOMPARE(tag->writes + tag->others, 0);
}

// Write, read, protect and unprotect via omnispool-cli
void TestCli::openPrintTag()
{
    auto tag = fake::slix2();
    useNfcV({tag});
    const QString file = m_dir.filePath(u"pla.json"_s);
    QFile f(file);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(R"({"data":{"meta":{"aux_region_offset":1},"main":{"material_class":"FFF",
              "material_type":"PLA","brand_name":"Acme","primary_color":"FF0000"},
              "aux":{"consumed_weight":12}},"unknown_fields":{"main":{"19ffff":"6474657374"}}})");
    f.close();
    Run r = run({u"--json"_s, u"openprinttag"_s, u"read"_s});
    verifyError(r, cli::Failed, u"no_data"_s);
    r = run({u"--json"_s, u"openprinttag"_s, u"write"_s, u"--data"_s, file});
    QCOMPARE(r.exit, int(cli::Ok));
    QJsonObject res = r.json.value(u"result"_s).toObject();
    verifyKeys(res, {u"tag"_s, u"initialized"_s, u"blocks_written"_s, u"protection"_s, u"warnings"_s});
    verifyTagV(res.value(u"tag"_s), u"E0040108662F6FBC"_s, false);
    QCOMPARE(res.value(u"initialized"_s), QJsonValue(true));
    QVERIFY(res.value(u"blocks_written"_s).toInt() > 10);
    QCOMPARE(res.value(u"protection"_s).toString(), u"none"_s);
    const QString missing = res.value(u"warnings"_s).toArray().first().toString();
    QVERIFY(missing.contains(u"gtin"_s));
    QCOMPARE(r.err.count(u"Warning: "_s + missing), 1); // for people, too
    // No valid NXP signature: one warning, not stopped
    const auto originWarnings = [](const QJsonObject &result) {
        int n = 0;
        for (const QJsonValue &w : result.value(u"warnings"_s).toArray())
            n += w.toString().startsWith(u"Not an NXP original"_s);
        return n;
    };
    QVERIFY(res.value(u"warnings"_s).toArray().last().toString().startsWith(u"Not an NXP original"_s));
    QCOMPARE(originWarnings(res), 1);
    QVERIFY(r.err.contains(u"Not an NXP original"_s));
    QCOMPARE(tag->others, 0);

    r = run({u"--json"_s, u"openprinttag"_s, u"read"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    res = r.json.value(u"result"_s).toObject();
    verifyKeys(res, {u"tag"_s, u"data"_s, u"unknown_fields"_s, u"uuids"_s, u"uri"_s, u"regions"_s,
                     u"protection"_s});
    const QJsonObject data = res.value(u"data"_s).toObject();
    QCOMPARE(data.value(u"main"_s).toObject(),
             (QJsonObject{{u"material_class"_s, u"FFF"_s}, {u"material_type"_s, u"PLA"_s},
                          {u"brand_name"_s, u"Acme"_s}, {u"primary_color"_s, u"#ff0000"_s}}));
    QCOMPARE(data.value(u"aux"_s).toObject(), (QJsonObject{{u"consumed_weight"_s, 12}}));
    QCOMPARE(data.value(u"meta"_s).toObject(), (QJsonObject{{u"aux_region_offset"_s, 234}}));
    QCOMPARE(res.value(u"unknown_fields"_s).toObject(),
             (QJsonObject{{u"main"_s, QJsonObject{{u"19ffff"_s, u"6474657374"_s}}}}));
    verifyKeys(res.value(u"uuids"_s).toObject(),
               {u"brand_uuid"_s, u"material_uuid"_s, u"package_uuid"_s, u"instance_uuid"_s});
    QVERIFY(res.value(u"uuids"_s).toObject().value(u"package_uuid"_s).isNull());
    QVERIFY(res.value(u"uri"_s).isNull());
    verifyKeys(res.value(u"regions"_s).toObject(), {u"meta"_s, u"main"_s, u"aux"_s});
    verifyKeys(res.value(u"regions"_s).toObject().value(u"aux"_s).toObject(),
               {u"offset"_s, u"size"_s, u"used"_s});
    QCOMPARE(res.value(u"protection"_s).toString(), u"none"_s);
    QVERIFY(run({u"openprinttag"_s, u"read"_s}).out.contains(u"  brand_name: Acme\n"_s));

    // The whole read output goes back in unchanged
    QFile back(m_dir.filePath(u"back.json"_s));
    QVERIFY(back.open(QIODevice::WriteOnly));
    back.write(r.out.toUtf8());
    back.close();
    const int writes = tag->writes;
    r = run({u"--json"_s, u"openprinttag"_s, u"write"_s, u"--data"_s, back.fileName()});
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(tag->writes, writes);

    // Password protection, then remove it
    r = run({u"--json"_s, u"openprinttag"_s, u"write"_s, u"--data"_s, file, u"--protect"_s,
             u"password"_s},
            true, u"11223344\n"_s);
    verifyError(r, cli::Usage, u"invalid_argument"_s);
    r = run({u"--json"_s, u"openprinttag"_s, u"write"_s, u"--data"_s, file, u"--protect"_s,
             u"password"_s, u"--password-stdin"_s},
            true, u"FFFFFFFF\n"_s);
    verifyError(r, cli::Usage, u"invalid_argument"_s);
    QVERIFY(r.json.value(u"message"_s).toString().contains(u"protects nothing"_s));
    QCOMPARE(tag->writes, writes);
    r = run({u"--json"_s, u"openprinttag"_s, u"write"_s, u"--data"_s, file, u"--protect"_s,
             u"password"_s, u"--password-stdin"_s},
            true, u"11223344\n"_s);
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"protection"_s).toString(), u"password"_s);
    QCOMPARE(tag->conditions, 0x02);
    r = run({u"--json"_s, u"openprinttag"_s, u"read"_s});
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"protection"_s).toString(), u"password"_s);
    tag->powerOff();
    tag->powerOn();
    verifyError(run({u"--json"_s, u"openprinttag"_s, u"unprotect"_s}), cli::Refused,
                u"password_needed"_s);
    r = run({u"--json"_s, u"openprinttag"_s, u"unprotect"_s, u"--password-stdin"_s}, true,
            u"11223344\n"_s);
    QCOMPARE(r.exit, int(cli::Ok));
    verifyKeys(r.json.value(u"result"_s).toObject(), {u"tag"_s, u"warnings"_s});
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"warnings"_s).toArray(), QJsonArray());
    QCOMPARE(tag->conditions, 0);
    verifyError(run({u"--json"_s, u"openprinttag"_s, u"unprotect"_s}), cli::Refused,
                u"not_protected"_s);
    // Keep, then none: removed while writing
    QCOMPARE(run({u"--json"_s, u"openprinttag"_s, u"write"_s, u"--data"_s, file, u"--protect"_s,
                  u"password"_s, u"--password-stdin"_s}, true, u"11223344\n"_s).exit,
             int(cli::Ok));
    tag->powerOff();
    tag->powerOn();
    r = run({u"--json"_s, u"openprinttag"_s, u"write"_s, u"--data"_s, file, u"--protect"_s, u"keep"_s,
             u"--password-stdin"_s}, true, u"11223344\n"_s);
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"protection"_s).toString(), u"password"_s);
    tag->powerOff();
    tag->powerOn();
    const QStringList none{u"--json"_s, u"openprinttag"_s, u"write"_s, u"--data"_s, file, u"--protect"_s, u"none"_s,
                           u"--password-stdin"_s};
    r = run(none, true, u"11223344\n"_s);
    verifyError(r, cli::Refused, u"declined"_s);
    QVERIFY(r.json.value(u"message"_s).toString().contains(u"--confirm protection-remove"_s));
    QVERIFY(tag->conditions != 0);
    tag->powerOff();
    tag->powerOn();
    r = run(none + QStringList{u"--confirm"_s, u"protection-remove"_s}, true, u"11223344\n"_s);
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"protection"_s).toString(), u"none"_s);
    QCOMPARE(tag->conditions, 0);

    // Without aux region: null, not left out
    auto noAux = fake::slix2();
    QString error;
    QByteArray image = opt::initialize(opt::Layout{312, 4, 0, true, {}}, &error);
    for (int i = 0; i < image.size(); i++)
        noAux->blocks[size_t(i / 4)][size_t(i % 4)] = uint8_t(image.at(i));
    useNfcV({noAux});
    r = run({u"--json"_s, u"openprinttag"_s, u"read"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    res = r.json.value(u"result"_s).toObject();
    QVERIFY(res.value(u"data"_s).toObject().value(u"aux"_s).isNull());
    QVERIFY(res.value(u"regions"_s).toObject().value(u"aux"_s).isNull());
    // Written back: no new layout
    r = run({u"--json"_s, u"openprinttag"_s, u"write"_s, u"--data"_s, u"-"_s}, true,
            uR"({"data":{"main":{"material_class":"FFF"},"aux":{"consumed_weight":null}}})"_s);
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"initialized"_s), QJsonValue(false));

    // Another kind of content: asked first
    auto other = fake::slix2();
    const QByteArray uri = QByteArray::fromHex("E1402701") + ndef::wrapTlv(ndef::encodeMessage({{1, "U", "\x04x.org"}}));
    for (int i = 0; i < uri.size(); i++)
        other->blocks[size_t(i / 4)][size_t(i % 4)] = uint8_t(uri.at(i));
    useNfcV({other});
    r = run({u"--json"_s, u"openprinttag"_s, u"write"_s, u"--data"_s, file});
    verifyError(r, cli::Refused, u"declined"_s);
    QVERIFY(r.json.value(u"message"_s).toString().contains(u"--confirm openprinttag-overwrite"_s));
    QCOMPARE(other->writes, 0);
    r = run({u"--json"_s, u"openprinttag"_s, u"write"_s, u"--data"_s, file, u"--clear"_s,
             u"--confirm"_s, u"openprinttag-overwrite"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    // A reused tag: new instance_uuid (3.2.0.2)
    const auto main = [this] {
        return run({u"--json"_s, u"openprinttag"_s, u"read"_s}).json.value(u"result"_s).toObject()
            .value(u"data"_s).toObject().value(u"main"_s).toObject();
    };
    const QString id = main().value(u"instance_uuid"_s).toString();
    QVERIFY(!QUuid::fromString(id).isNull());
    // Its own data: asked, too
    const int before = other->writes;
    const QStringList clear{u"--json"_s, u"openprinttag"_s, u"write"_s, u"--data"_s, file, u"--clear"_s};
    r = run(clear);
    verifyError(r, cli::Refused, u"declined"_s);
    QVERIFY(r.json.value(u"message"_s).toString().contains(u"--confirm openprinttag-replace"_s));
    QCOMPARE(other->writes, before);
    QCOMPARE(run(clear + QStringList{u"--confirm"_s, u"openprinttag-replace"_s}).exit, int(cli::Ok));
    QVERIFY(main().value(u"instance_uuid"_s).toString() != id);
    // remove first, then data: as rec_update.py
    r = run({u"--json"_s, u"openprinttag"_s, u"write"_s, u"--data"_s, u"-"_s}, true,
            uR"({"data":{"main":{"brand_name":"Other"}},
                 "remove":{"main":["brand_name","primary_color"]}})"_s);
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(main().value(u"brand_name"_s).toString(), u"Other"_s);
    QVERIFY(!main().contains(u"primary_color"_s));
    // meta in every part: ignored, the layout stays
    r = run({u"--json"_s, u"openprinttag"_s, u"write"_s, u"--data"_s, u"-"_s}, true,
            uR"({"data":{"main":{"brand_name":"Third"}},"unknown_fields":{"meta":{"19ffff":"00"}},
                 "remove":{"meta":["main_region_size"]}})"_s);
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(main().value(u"brand_name"_s).toString(), u"Third"_s);
    // Locking needs its own confirmation
    r = run({u"--json"_s, u"openprinttag"_s, u"write"_s, u"--data"_s, file, u"--protect"_s, u"lock"_s});
    verifyError(r, cli::Refused, u"declined"_s);
    QVERIFY(other->locked.empty());

    // Genuine SLIX2: no origin warning
    auto genuine = fake::slix2Genuine();
    useNfcV({genuine});
    r = run({u"--json"_s, u"openprinttag"_s, u"write"_s, u"--data"_s, file});
    QCOMPARE(r.exit, int(cli::Ok));
    res = r.json.value(u"result"_s).toObject();
    verifyTagV(res.value(u"tag"_s), u"E00401086FC2621F"_s, true);
    QCOMPARE(originWarnings(res), 0);
    QVERIFY(!r.err.contains(u"Not an NXP original"_s));
    QCOMPARE(genuine->others, 0);
}

void TestCli::openPrintTagInput_data()
{
    QTest::addColumn<QByteArray>("json");
    QTest::addColumn<QString>("part");
    QTest::newRow("no object") << "[1]"_ba << u"JSON object"_s;
    QTest::newRow("not JSON") << "{"_ba << u"JSON object"_s;
    QTest::newRow("unknown key") << R"({"main":{"material_class":"FFF"}})"_ba << u"unknown key main"_s;
    QTest::newRow("output of a failed read")
        << R"({"cli":24,"command":"openprinttag read","status":"error","code":"no_tag","message":"x"})"_ba
        << u"unknown key"_s;
    QTest::newRow("unknown field") << R"({"data":{"main":{"colour":"red"}}})"_ba << u"main.colour"_s;
    QTest::newRow("wrong type") << R"({"data":{"main":{"brand_name":5}}})"_ba << u"brand_name"_s;
    QTest::newRow("out of range") << R"({"data":{"main":{"filament_diameter":1750}}})"_ba
                                  << u"filament_diameter"_s;
    QTest::newRow("bad unknown field") << R"({"unknown_fields":{"main":{"19ff":"00"}}})"_ba
                                       << u"unknown_fields.main.19ff"_s;
    QTest::newRow("aux field in main") << R"({"data":{"main":{"consumed_weight":1}}})"_ba
                                       << u"main.consumed_weight"_s;
    QTest::newRow("region name") << R"({"data":{"Aux":{"consumed_weight":1}}})"_ba << u"data.Aux"_s;
    QTest::newRow("data no object") << R"({"data":[]})"_ba << u"data must be an object"_s;
    QTest::newRow("main no object") << R"({"data":{"main":[]}})"_ba << u"data.main must be an object"_s;
    QTest::newRow("remove no list") << R"({"remove":{"main":"brand_name"}})"_ba << u"remove.main"_s;
    QTest::newRow("remove numbers") << R"({"remove":{"main":[11]}})"_ba << u"remove.main"_s;
}

void TestCli::openPrintTagInput()
{
    QFETCH(QByteArray, json);
    QFETCH(QString, part);
    auto tag = fake::slix2();
    useNfcV({tag});
    const Run r = run({u"--json"_s, u"openprinttag"_s, u"write"_s, u"--data"_s, u"-"_s}, true,
                      QString::fromUtf8(json));
    verifyError(r, cli::Usage, u"invalid_argument"_s);
    QVERIFY2(r.json.value(u"message"_s).toString().contains(part),
             qPrintable(r.json.value(u"message"_s).toString()));
    QVERIFY(!m_reader->commands.contains(u"select"_s)); // checked before the reader
    verifyError(run({u"--json"_s, u"openprinttag"_s, u"write"_s}), cli::Usage, u"missing_argument"_s);
    verifyError(run({u"--json"_s, u"openprinttag"_s, u"write"_s, u"--data"_s, u"-"_s,
                     u"--password-stdin"_s}, true, u"{\"data\":{}}\n11223344\n"_s),
                cli::Usage, u"invalid_argument"_s);
    verifyError(run({u"--json"_s, u"openprinttag"_s, u"write"_s, u"--data"_s, u"-"_s, u"--protect"_s,
                     u"always"_s}, true, u"{\"data\":{}}"_s),
                cli::Usage, u"invalid_argument"_s);
}

void TestCli::type5OtherCommands_data()
{
    QTest::addColumn<QStringList>("args");
    QTest::addColumn<int>("exit");
    QTest::addColumn<QString>("code");
    const QStringList data{u"--type"_s, u"PLA"_s, u"--brand"_s, u"Acme"_s, u"--color-hex"_s,
                           u"112233"_s, u"--min-temp"_s, u"190"_s, u"--max-temp"_s, u"220"_s};
    QTest::newRow("classic scan") << QStringList{u"classic"_s, u"scan"_s} << int(cli::Refused) << u"refused"_s;
    QTest::newRow("type2 details") << QStringList{u"type2"_s, u"details"_s} << int(cli::Failed) << u"wrong_tag"_s;
    QTest::newRow("openspool read") << QStringList{u"openspool"_s, u"read"_s} << int(cli::Failed) << u"wrong_tag"_s;
    QTest::newRow("openspool write") << QStringList{u"openspool"_s, u"write"_s} + data
                                     << int(cli::Refused) << u"refused"_s;
    QTest::newRow("openspool unprotect") << QStringList{u"openspool"_s, u"unprotect"_s}
                                         << int(cli::Refused) << u"refused"_s;
    QTest::newRow("tigertag read") << QStringList{u"tigertag"_s, u"read"_s} << int(cli::Failed) << u"wrong_tag"_s;
    QTest::newRow("tigertag write") << QStringList{u"tigertag"_s, u"write"_s, u"--data"_s, tigerFile(R"({"material":"PLA"})")}
                                    << int(cli::Refused) << u"refused"_s;
    QTest::newRow("bambu read") << QStringList{u"bambu"_s, u"read"_s} << int(cli::Failed) << u"wrong_tag"_s;
    QTest::newRow("bambu clone") << QStringList{u"bambu"_s, u"clone"_s, u"--dump"_s, u"C0FFEE01"_s,
                                                u"--confirm"_s, u"magic-cuid"_s}
                                 << int(cli::Refused) << u"refused"_s;
}

QString TestCli::tigerFile(const QByteArray &json)
{
    const QString path = m_dir.filePath(
        QString::fromLatin1(QCryptographicHash::hash(json, QCryptographicHash::Md5).toHex()) + u".json"_s);
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly) || f.write(json) != json.size())
        qFatal("no test file");
    return path;
}

void TestCli::tigerTagWriteAndRead()
{
    FakeNtag tag(u"NTAG213"_s);
    m_reader->tag = [&](const QJsonObject &cmd) { return tag.handle(cmd); };
    const auto write = [&](const QByteArray &json, const QStringList &more = {}) {
        return run(QStringList{u"--json"_s, u"tigertag"_s, u"write"_s, u"--data"_s, tigerFile(json)} + more);
    };
    const QStringList read{u"--json"_s, u"tigertag"_s, u"read"_s};
    verifyError(run(read), cli::Failed, u"no_data"_s);
    // A product of the database
    Run r = write(R"({"product":16,"message":"Shelf 3"})");
    QCOMPARE(r.exit, int(cli::Ok));
    QJsonObject res = r.json.value(u"result"_s).toObject();
    verifyKeys(res, {u"tag"_s, u"data"_s, u"warnings"_s});
    QJsonObject data = res.value(u"data"_s).toObject();
    verifyKeys(data, {u"kind"_s, u"product"_s, u"series"_s, u"name"_s, u"sku"_s, u"type"_s, u"material"_s,
                      u"material_id"_s, u"brand"_s, u"brand_id"_s, u"aspect"_s, u"aspect_id"_s, u"aspect2"_s,
                      u"aspect2_id"_s, u"colors"_s, u"alpha"_s, u"weight"_s, u"remaining"_s, u"date"_s,
                      u"tag_number"_s, u"tag_count"_s, u"message"_s, u"diameter"_s, u"min_temp"_s, u"max_temp"_s,
                      u"bed_min_temp"_s, u"bed_max_temp"_s, u"dry_temp"_s, u"dry_time"_s, u"td"_s});
    QCOMPARE(data.value(u"kind"_s).toString(), u"tigertag+"_s);
    QCOMPARE(data.value(u"name"_s).toString(), u"Three colours"_s);
    QCOMPARE(data.value(u"brand"_s).toString(), u"Acme 3D"_s);
    QCOMPARE(data.value(u"colors"_s).toArray(), (QJsonArray{u"#010203"_s, u"#040506"_s, u"#070809"_s}));
    QCOMPARE(data.value(u"weight"_s).toInt(), 1000);
    QVERIFY(QDateTime::fromString(data.value(u"date"_s).toString(), Qt::ISODate).secsTo(QDateTime::currentDateTimeUtc()) < 60);
    // Pages 04 to 27 only
    QCOMPARE(tag.data.first(8).toHex().toUpper(), "BC0FCB9700000010"_ba);
    QCOMPARE(tag.data.mid(80, 64), QByteArray(64, '\0'));
    QCOMPARE(tag.cc, ntag::defaultCc(u"NTAG213"_s));
    QCOMPARE(int(tag.auth0), 0xFF);
    r = run(read);
    QCOMPARE(r.exit, int(cli::Ok));
    res = r.json.value(u"result"_s).toObject();
    verifyKeys(res, {u"tag"_s, u"signature"_s, u"data"_s});
    QCOMPARE(res.value(u"data"_s).toObject(), data);
    QCOMPARE(res.value(u"signature"_s).toString(), u"none"_s);
    QCOMPARE(run({u"--json"_s, u"tag"_s, u"analyse"_s}).json[u"result"_s][u"content"_s].toString(), u"tigertag"_s);
    QVERIFY(run({u"tigertag"_s, u"read"_s}).out.contains(u"name: Three colours\n"_s));
    // The output of read is input again
    QCOMPARE(write(r.out.toUtf8()).exit, int(cli::Ok));
    QCOMPARE(run(read).json[u"result"_s][u"data"_s].toObject(), data);
    // Own values, by name and by number
    r = write(R"({"material":"pla+","brand":"beta","aspect":"basic","colors":["#AABBCC"],"weight":750,"remaining":500,
                  "min_temp":190,"max_temp":230,"diameter":2.85,"td":2.3,"tag_number":1,"tag_count":2,
                  "date":"2026-01-02T03:04:05Z"})");
    QCOMPARE(r.exit, int(cli::Ok));
    data = run(read).json[u"result"_s][u"data"_s].toObject();
    QCOMPARE(data, r.json[u"result"_s][u"data"_s].toObject());
    QCOMPARE(data.value(u"kind"_s).toString(), u"tigertag"_s);
    QVERIFY(data.value(u"product"_s).isNull());
    QCOMPARE(data.value(u"material_id"_s).toInt(), 300);
    QCOMPARE(data.value(u"brand_id"_s).toInt(), 2);
    QCOMPARE(data.value(u"remaining"_s).toInt(), 500);
    QCOMPARE(data.value(u"diameter"_s).toDouble(), 2.85);
    QCOMPARE(data.value(u"td"_s).toDouble(), 2.3);
    QCOMPARE(data.value(u"tag_count"_s).toInt(), 2);
    QCOMPARE(data.value(u"date"_s).toString(), u"2026-01-02T03:04:05Z"_s);
    r = write(R"({"material_id":999,"brand_id":4711,"aspect_id":7})"); // newer than the database
    QCOMPARE(r.exit, int(cli::Ok));
    data = r.json[u"result"_s][u"data"_s].toObject();
    QVERIFY(data.value(u"material"_s).isNull() && data.value(u"brand"_s).isNull());
    QCOMPARE(data.value(u"material_id"_s).toInt(), 999);
    // Left out: no maker, 1.75 mm, full
    r = write(R"({"material":"PLA","weight":750})");
    QCOMPARE(r.exit, int(cli::Ok));
    data = r.json[u"result"_s][u"data"_s].toObject();
    QCOMPARE(data.value(u"kind"_s).toString(), u"tigertag"_s);
    QCOMPARE(data.value(u"brand"_s).toString(), u"Generic"_s);
    QCOMPARE(data.value(u"brand_id"_s).toInt(), 65535);
    QCOMPARE(data.value(u"diameter"_s).toDouble(), 1.75);
    QCOMPARE(data.value(u"remaining"_s).toInt(), 750);
}

void TestCli::tigerTagQuestions()
{
    FakeNtag tag(u"NTAG215"_s);
    m_reader->tag = [&](const QJsonObject &cmd) { return tag.handle(cmd); };
    const QStringList write{u"--json"_s, u"tigertag"_s, u"write"_s, u"--data"_s, tigerFile(R"({"material":"PLA"})")};
    // Other content
    tag.data.replace(0, 21, QByteArray::fromHex("0312D1010E5402656E68656C6C6F20776F726C64FE"));
    const QByteArray before = tag.data;
    verifyError(run(write), cli::Refused, u"declined"_s);
    QCOMPARE(tag.data, before);
    QCOMPARE(run(write + QStringList{u"--confirm"_s, u"tigertag-overwrite"_s}).exit, int(cli::Ok));
    QCOMPARE(tag.data.mid(144), before.mid(144)); // behind the TigerTag
    // Locked, protected
    tag.lock[0] = 1;
    verifyError(run(write), cli::Refused, u"refused"_s);
    tag.lock[0] = 0;
    tag.auth0 = 4;
    verifyError(run(write), cli::Refused, u"refused"_s);
}

// Signed with an own key
void TestCli::tigerTagSigned()
{
    osc::tiger::setSignatureKey(certifiedtiger::key());
    const auto restore = qScopeGuard([] { osc::tiger::setSignatureKey({}); });
    FakeNtag tag(u"NTAG215"_s);
    const auto certified = [&tag] { tag = certifiedtiger::tag(); };
    m_reader->tag = [&](const QJsonObject &cmd) { return tag.handle(cmd); };
    const auto signature = [this] {
        return run({u"--json"_s, u"tigertag"_s, u"read"_s}).json[u"result"_s][u"signature"_s].toString();
    };
    const QStringList openSpool{u"--json"_s, u"openspool"_s, u"write"_s, u"--type"_s, u"PLA"_s, u"--brand"_s,
                                u"Acme"_s, u"--color-hex"_s, u"112233"_s, u"--min-temp"_s, u"190"_s,
                                u"--max-temp"_s, u"220"_s};
    const QStringList tigerTag{u"--json"_s, u"tigertag"_s, u"write"_s, u"--data"_s, tigerFile(R"({"material":"PLA"})")};
    const QString text = u"This is a certified TigerTag+"_s;
    for (const QStringList &write : {tigerTag, openSpool}) {
        certified();
        QCOMPARE(signature(), u"valid"_s);
        const QByteArray before = tag.data;
        // Neither a typed yes nor another ID
        for (const QStringList &confirm : {QStringList{}, QStringList{u"--confirm"_s, u"tigertag-overwrite"_s,
                                                                      u"--confirm"_s, u"openspool-overwrite"_s}}) {
            const Run r = run(write + confirm, true, u"y\n"_s, true);
            verifyError(r, cli::Refused, u"declined"_s);
            QVERIFY(r.json.value(u"message"_s).toString().contains(u"--confirm tigertag-signed"_s));
            QVERIFY2(r.err.contains(text), qPrintable(r.err));
            QVERIFY(!r.err.contains(u"Answer y for yes"_s));
            QCOMPARE(tag.data, before);
        }
        const Run r = run(write + QStringList{u"--confirm"_s, u"tigertag-signed"_s});
        QVERIFY2(r.exit == int(cli::Ok), qPrintable(r.err));
        QVERIFY(tag.data != before);
    }
    // Named by another question: shown although confirmed
    certified();
    const Run lock = run(openSpool + QStringList{u"--protect"_s, u"lock"_s, u"--confirm"_s, u"lock-permanent"_s});
    QVERIFY2(lock.exit == int(cli::Ok), qPrintable(lock.err));
    QVERIFY2(lock.err.contains(text), qPrintable(lock.err));
    // A clone, too
    certified();
    FakeNtag from(u"NTAG215"_s);
    from.data.replace(0, 21, QByteArray::fromHex("0312D1010E5402656E68656C6C6F20776F726C64FE"));
    int looks = 0;
    m_reader->tag = [&](const QJsonObject &cmd) {
        looks += cmd.value(u"cmd"_s).toString() == u"select"_s && cmd.value(u"timeout"_s).toInt() == 300;
        return looks == 0 ? from.handle(cmd) : tag.handle(cmd);
    };
    const QStringList clone{u"--json"_s, u"tag"_s, u"clone"_s};
    Run r = run(clone + QStringList{u"--confirm"_s, u"tag-clone"_s});
    verifyError(r, cli::Refused, u"declined"_s);
    QVERIFY(r.json.value(u"message"_s).toString().contains(u"--confirm tigertag-signed"_s));
    looks = 0;
    r = run(clone + QStringList{u"--confirm"_s, u"tigertag-signed"_s});
    QVERIFY2(r.exit == int(cli::Ok), qPrintable(r.err));
    // TigerTag's own key: not certified, no question
    osc::tiger::setSignatureKey({});
    m_reader->tag = [&](const QJsonObject &cmd) { return tag.handle(cmd); };
    certified();
    QCOMPARE(signature(), u"invalid"_s);
    QCOMPARE(run(tigerTag).exit, int(cli::Ok));
    // No program replaces the key
    int uses = 0;
    QDirIterator it(QStringLiteral(OMNISPOOL_SOURCE_DIR "/src"), {u"*.cpp"_s, u"*.h"_s}, QDir::Files,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        QFile f(it.next());
        QVERIFY(f.open(QIODevice::ReadOnly));
        uses += f.readAll().contains("setSignatureKey");
    }
    QCOMPARE(uses, 0);
}

void TestCli::tigerTagInvalid_data()
{
    QTest::addColumn<QByteArray>("json");
    for (const char *json :
         {"", "[]", "{}", "{\"material\":", R"({"material":"Wood"})", R"({"material":7})", R"({"material_id":65536})",
          R"({"material_id":1.5})", R"({"brand":"Acme 3D"})", R"({"material":"PLA","colour":"red"})",
          R"({"material":"PLA","colors":[]})", R"({"material":"PLA","colors":["#12345"]})",
          R"({"material":"PLA","colors":["#111111","#222222","#333333","#444444"]})",
          R"({"material":"PLA","weight":-1})", R"({"material":"PLA","weight":16777216})",
          R"({"material":"PLA","weight":100,"remaining":101})", R"({"material":"PLA","diameter":3})",
          R"({"material":"PLA","min_temp":230,"max_temp":200})", R"({"material":"PLA","bed_max_temp":256})",
          R"({"material":"PLA","td":0.9})", R"({"material":"PLA","td":101})", R"({"material":"PLA","date":"yesterday"})",
          R"({"material":"PLA","td":0})", R"({"material":"PLA","td":0.04})", R"({"material":"PLA","td":0.96})",
          R"({"material":"PLA","td":100.04})",
          R"({"material":"PLA","diameter":"1.75"})", R"({"material":"PLA","diameter":1.76})",
          R"({"material":"PLA","date":"1999-01-01T00:00:00Z"})", R"({"material":"PLA","tag_count":16})",
          R"({"material":"PLA","message":"12345678901234567890123456789"})", R"({"material":"PLA","type":"resin"})",
          R"({"material":"Castable Resin","type":"resin"})", R"({"product":1})", R"({"product":0})",
          R"({"product":"10"})", R"({"kind":"tigertag+","material":"PLA"})", R"({"kind":"init"})"})
        QTest::newRow(json) << QByteArray(json);
}

// Refused before the reader is touched
void TestCli::tigerTagInvalid()
{
    QFETCH(QByteArray, json);
    const Run r = run({u"--json"_s, u"tigertag"_s, u"write"_s, u"--data"_s, tigerFile(json)});
    verifyError(r, cli::Usage, u"invalid_argument"_s);
    QVERIFY(m_reader->commands.isEmpty());
}

// Factory tags may name no chip: read only
void TestCli::tigerTagForeignChip()
{
    QByteArray memory = QByteArray::fromHex("04A1B28FC3D4E5F60448000000000000");
    osc::tiger::Data d;
    d.kind = osc::tiger::Kind::Plus;
    d.product = 10;
    d.brand = 1;
    d.material = 100;
    d.diameter = osc::tiger::Diameter175;
    d.measure = 1000;
    memory.replace(12, 4, QByteArray::fromHex("E1101200"));
    memory += QByteArray::fromStdString(osc::tiger::build(d)) + QByteArray(16, '\0');
    int others = 0;
    m_reader->tag = [&](const QJsonObject &cmd) {
        const QString name = cmd.value(u"cmd"_s).toString();
        QJsonObject reply{{u"id"_s, cmd.value(u"id"_s)}, {u"status"_s, u"ok"_s}, {u"uid"_s, u"04A1B2C3D4E5F6"_s}};
        if (name == u"select"_s) {
            reply.insert(u"sak"_s, u"00"_s);
            reply.insert(u"atqa"_s, u"0044"_s);
            reply.insert(u"type"_s, u"ULTRALIGHT_NTAG"_s);
            reply.insert(u"getver"_s, u""_s);
        } else if (name == u"raw"_s && cmd.value(u"data"_s).toString().startsWith(u"30"_s)) {
            const int page = cmd.value(u"data"_s).toString().mid(2).toInt(nullptr, 16);
            QByteArray frame = memory.mid(page * 4, 16);
            uint8_t crc[2];
            osrCrcA(reinterpret_cast<const uint8_t *>(frame.constData()), 16, crc);
            frame.append(char(crc[0])).append(char(crc[1]));
            reply.insert(u"data"_s, QString::fromLatin1(frame.toHex().toUpper()));
        } else {
            ++others;
            reply.insert(u"status"_s, u"error"_s);
            reply.insert(u"code"_s, u"tag_error"_s);
        }
        return reply;
    };
    const Run r = run({u"--json"_s, u"tigertag"_s, u"read"_s});
    QVERIFY2(r.exit == int(cli::Ok), qPrintable(r.out));
    QCOMPARE(r.json[u"result"_s][u"data"_s][u"name"_s].toString(), u"Black"_s);
    QCOMPARE(others, 0);
    verifyError(run({u"--json"_s, u"tigertag"_s, u"write"_s, u"--data"_s, tigerFile(R"({"material":"PLA"})")}),
                cli::Refused, u"refused"_s);
    verifyError(run({u"--json"_s, u"tag"_s, u"reset"_s, u"--confirm"_s, u"reset"_s}), cli::Refused, u"not_possible"_s);
    QCOMPARE(others, 0);
}

void TestCli::tigerTagDatabase()
{
    Run r = run({u"--json"_s, u"database"_s, u"status"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(r.json[u"result"_s][u"databases"_s][2].toObject(),
             (QJsonObject{{u"name"_s, u"tigertag"_s}, {u"date"_s, u"2026-01-02"_s}, {u"products"_s, 19}}));
    r = run({u"--json"_s, u"tigertag"_s, u"products"_s, u"--brand"_s, u"BETA"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    const QJsonArray products = r.json[u"result"_s][u"products"_s].toArray();
    QCOMPARE(products.size(), 1);
    QCOMPARE(products.first()[u"product"_s].toInt(), 30);
    QVERIFY(run({u"tigertag"_s, u"products"_s, u"--brand"_s, u"Beta"_s}).out.contains(u"30  PLA  White  2850 g  2.85 mm"_s));
    r = run({u"--json"_s, u"tigertag"_s, u"lists"_s});
    verifyKeys(r.json.value(u"result"_s).toObject(), {u"materials"_s, u"aspects"_s, u"brands"_s});
    QCOMPARE(r.json[u"result"_s][u"materials"_s].toArray(), (QJsonArray{u"PLA"_s, u"PLA+"_s})); // no resin
    QCOMPARE(r.json[u"result"_s][u"brands"_s].toArray().size(), 3);
    verifyError(run({u"--json"_s, u"tigertag"_s, u"products"_s}), cli::Usage, u"missing_argument"_s);
    verifyError(run({u"--json"_s, u"tigertag"_s, u"products"_s, u"--brand"_s, u"No"_s}), cli::Usage, u"invalid_argument"_s);
    verifyError(run({u"--json"_s, u"database"_s, u"update"_s, u"other"_s}), cli::Usage, u"invalid_argument"_s);
    verifyError(run({u"--json"_s, u"database"_s, u"update"_s}), cli::Usage, u"missing_argument"_s);
    // None there, then loaded
    const QStringList update{u"--json"_s, u"database"_s, u"update"_s, u"tigertag"_s};
    verifyError(run(update), cli::Failed, u"network"_s);
    QVERIFY(QDir(m_shippedDir).removeRecursively() && QDir(m_ownDir).removeRecursively());
    for (const QStringList &args : {QStringList{u"lists"_s}, QStringList{u"products"_s, u"--brand"_s, u"Beta"_s},
                                    QStringList{u"write"_s, u"--data"_s, tigerFile(R"({"material":"PLA"})")}}) {
        r = run(QStringList{u"--json"_s, u"tigertag"_s} + args);
        verifyError(r, cli::Failed, u"no_database"_s);
        QCOMPARE(r.json[u"message"_s].toString(), u"The TigerTag data is missing. Load it with \"database update tigertag\"."_s);
    }
    QVERIFY(m_reader->commands.isEmpty());
    FakeOriginals web;
    web.use(Kind::TigerTag, QStringLiteral(TIGERTAG_VECTORS "/source"));
    qputenv("OMNISPOOL_PROJECTS_URL", web.url().toUtf8());
    for (const bool changed : {true, false}) {
        r = run(update);
        QVERIFY2(r.exit == int(cli::Ok), qPrintable(r.out));
        QCOMPARE(r.json[u"result"_s].toObject(),
                 (QJsonObject{{u"name"_s, u"tigertag"_s}, {u"date"_s, u"2026-01-02"_s}, {u"products"_s, 19},
                              {u"changed"_s, changed}}));
    }
    QCOMPARE(run({u"--json"_s, u"tigertag"_s, u"products"_s, u"--brand"_s, u"Beta"_s}).exit, int(cli::Ok));
}

void TestCli::storeFilaments(Kind kind, const QString &folder, const QByteArrayList &names, const char *date)
{
    FakeMaker acme{"Acme", {}};
    for (const QByteArray &name : names)
        acme.products.append({name});
    FakeOriginals web;
    web.git[kind].files = acme.files(kind);
    web.setDate(kind, QString::fromLatin1(date));
    web.save(kind, folder);
}

// As "database status" lists it; products -1: not told
QJsonObject TestCli::databaseEntry(const char *name, const QString &date, int products)
{
    QJsonObject out{{u"name"_s, QLatin1StringView(name)}, {u"date"_s, date.isEmpty() ? QJsonValue() : QJsonValue(date)}};
    if (products >= 0)
        out.insert(u"products"_s, products);
    return out;
}

void TestCli::databaseStatus()
{
    const QStringList status{u"--json"_s, u"database"_s, u"status"_s};
    storeFilaments(Kind::OpenSpool, m_shippedDir, {"Red"}, "2026-12-03T04:05:06Z");
    storeBambuDump(bambuCard());
    Run r = run(status);
    QCOMPARE(r.exit, int(cli::Ok));
    verifyKeys(r.json, {u"cli"_s, u"command"_s, u"status"_s, u"result"_s});
    QCOMPARE(r.json[u"result"_s].toObject(),
             (QJsonObject{{u"databases"_s, QJsonArray{databaseEntry("openspool", u"2026-12-03"_s, 1), databaseEntry("openprinttag", {}, 0),
                                                      databaseEntry("tigertag", u"2026-01-02"_s, 19),
                                                      databaseEntry("bambu", u"2026-01-02"_s, -1)}}}));
    r = run({u"database"_s, u"status"_s});
    QCOMPARE(r.out, u"openspool: 1 products, as of 2026-12-03\n"
                    "The OpenPrintTag data is missing. Load it with \"database update openprinttag\".\n"
                    "tigertag: 19 products, as of 2026-01-02\n"
                    "bambu: as of 2026-01-02\n"_s);
    // Nothing at all
    QVERIFY(QDir(m_shippedDir).removeRecursively());
    r = run(status);
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(r.json[u"result"_s][u"databases"_s].toArray(),
             (QJsonArray{databaseEntry("openspool", {}, 0), databaseEntry("openprinttag", {}, 0), databaseEntry("tigertag", {}, 0),
                         databaseEntry("bambu", {}, -1)}));
    r = run({u"database"_s, u"status"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    for (const char *name : {"openspool", "openprinttag", "tigertag", "bambu"})
        QVERIFY2(r.out.contains(u"Load it with \"database update %1\"."_s.arg(QLatin1StringView(name))), qPrintable(r.out));
    QVERIFY(!QDir(m_ownDir).exists());
}

// The program itself takes the newer set
void TestCli::databaseStatusOfProgram()
{
    const auto status = [this] {
        QProcess program;
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        env.insert(u"OMNISPOOL_SETTINGS_DIR"_s, m_dir.filePath(u"program"_s));
        program.setProcessEnvironment(env);
        program.start(QStringLiteral(OMNISPOOL_CLI), {u"--json"_s, u"database"_s, u"status"_s});
        if (!program.waitForFinished(20000) || program.exitCode() != cli::Ok)
            qWarning("%s", program.readAllStandardError().constData());
        return QJsonDocument::fromJson(program.readAllStandardOutput()).object()[u"result"_s][u"databases"_s].toArray();
    };
    const auto openPrintTag = [this](const char *own) {
        storeFilaments(Kind::OpenPrintTag, m_shippedDir, {"Red"}, "2026-12-07T11:08:22Z");
        storeFilaments(Kind::OpenPrintTag, m_ownDir, {"Red", "Blue"}, own);
    };
    // The user's: newer, a second older, none
    storeFilaments(Kind::OpenSpool, m_shippedDir, {"Red"}, "2026-12-07T11:08:22Z");
    storeFilaments(Kind::OpenSpool, m_ownDir, {"Red", "Blue"}, "2026-12-08T01:02:03Z");
    openPrintTag("2026-12-07T11:08:21Z");
    QCOMPARE(status(), (QJsonArray{databaseEntry("openspool", u"2026-12-08"_s, 2), databaseEntry("openprinttag", u"2026-12-07"_s, 1),
                                   databaseEntry("tigertag", u"2026-01-02"_s, 19), databaseEntry("bambu", {}, -1)}));
    // The user's: damaged, as old, the only one
    FakeOriginals::damage(Kind::OpenSpool, m_ownDir, FakeOriginals::Damage::Index);
    openPrintTag("2026-12-07T11:08:22Z");
    const osc::bambu::Dump dump{"C0FFEE01", bambuCard().memory.toStdString()};
    saveDumps(m_ownDir, {{"PLA/PLA Basic/Black", {dump}}});
    QCOMPARE(status(), (QJsonArray{databaseEntry("openspool", u"2026-12-07"_s, 1), databaseEntry("openprinttag", u"2026-12-07"_s, 2),
                                   databaseEntry("tigertag", u"2026-01-02"_s, 19), databaseEntry("bambu", u"2026-01-02"_s, -1)}));
}

void TestCli::databaseUpdate()
{
    storeFilaments(Kind::OpenSpool, m_shippedDir, {"Red"}, "2026-12-03T00:00:00Z");
    storeBambuDump(bambuCard());
    FakeOriginals web;
    for (const Kind kind : {Kind::OpenSpool, Kind::OpenPrintTag}) {
        web.git[kind].files = FakeMaker{"Acme", {{"Red"}, {"Blue"}}}.files(kind);
        web.setDate(kind, u"2026-12-09T01:02:03Z"_s);
    }
    web.use(Kind::TigerTag, QStringLiteral(TIGERTAG_VECTORS "/source"));
    web.git[Kind::Bambu].files.clear(); // the same as here
    web.addDump("PLA/PLA Basic/Black", {"C0FFEE01", bambuCard().memory.toStdString()});
    qputenv("OMNISPOOL_PROJECTS_URL", web.url().toUtf8());
    const auto updated = [](QJsonObject entry, bool changed) {
        entry.insert(u"changed"_s, changed);
        return entry;
    };
    Run r;
    for (const bool changed : {true, false}) {
        r = run({u"--json"_s, u"database"_s, u"update"_s, u"openspool"_s});
        QVERIFY2(r.exit == int(cli::Ok), qPrintable(r.err));
        verifyKeys(r.json, {u"cli"_s, u"command"_s, u"status"_s, u"result"_s});
        QCOMPARE(r.json[u"result"_s].toObject(), updated(databaseEntry("openspool", u"2026-12-09"_s, 2), changed));
    }
    r = run({u"--json"_s, u"database"_s, u"update"_s, u"bambu"_s});
    QCOMPARE(r.json[u"result"_s].toObject(), updated(databaseEntry("bambu", u"2026-01-02"_s, -1), false));
    // One fails: the others are there
    const auto all = web.made;
    web.made = [&](const QString &name, const QByteArray &body) { return name.startsWith(u"TigerTag-Project/"_s) ? QByteArray() : all(name, body); };
    r = run({u"--json"_s, u"database"_s, u"update"_s, u"all"_s});
    verifyError(r, cli::Failed, u"http"_s);
    QCOMPARE(r.json[u"message"_s].toString(), u"TigerTag: Download failed: HTTP 404"_s);
    QVERIFY2(r.err.contains(u"OpenPrintTag data updated, as of 2026-12-09."_s), qPrintable(r.err));
    web.made = all;
    r = run({u"--json"_s, u"database"_s, u"update"_s, u"all"_s});
    QVERIFY2(r.exit == int(cli::Ok), qPrintable(r.err));
    QCOMPARE(r.json[u"result"_s].toObject(),
             (QJsonObject{{u"databases"_s, QJsonArray{updated(databaseEntry("openspool", u"2026-12-09"_s, 2), false),
                                                      updated(databaseEntry("openprinttag", u"2026-12-09"_s, 2), false),
                                                      updated(databaseEntry("tigertag", u"2026-01-02"_s, 19), false),
                                                      updated(databaseEntry("bambu", u"2026-01-02"_s, -1), false)}}}));
    // From nothing; text for people
    QVERIFY(QDir(m_shippedDir).removeRecursively() && QDir(m_ownDir).removeRecursively());
    r = run({u"database"_s, u"update"_s, u"all"_s});
    QVERIFY2(r.exit == int(cli::Ok), qPrintable(r.err));
    QCOMPARE(r.out, u"OpenSpool data updated, as of 2026-12-09.\nOpenPrintTag data updated, as of 2026-12-09.\n"
                    "TigerTag data updated, as of 2026-01-02.\nBambu Lab data updated, as of 2026-01-02.\n"_s);
    QVERIFY(r.err.contains(u"Loading OpenSpool, OpenPrintTag, TigerTag, Bambu Lab ..."_s));
    QVERIFY(BambuDumpStore().readDump(u"C0FFEE01"_s).isValid());
}

// The old ones stay in use
void TestCli::databaseUpdateStops()
{
    FakeOriginals web;
    web.use(Kind::TigerTag, QStringLiteral(TIGERTAG_VECTORS "/source"));
    FakeGit &tiger = web.git[Kind::TigerTag];
    tiger.files["database/id_brand.json"].replace("Beta", "Gamma");
    tiger.files["database/id_material.json"].replace("\"PLA+\"", "\"PLA Pro\"");
    tiger.time += 24 * 3600;
    qputenv("OMNISPOOL_PROJECTS_URL", web.url().toUtf8());
    const QStringList update{u"--json"_s, u"database"_s, u"update"_s, u"tigertag"_s};
    const auto verifyOld = [this] {
        const Run r = run({u"--json"_s, u"tigertag"_s, u"lists"_s});
        QCOMPARE(r.json[u"result"_s][u"materials"_s].toArray(), (QJsonArray{u"PLA"_s, u"PLA+"_s}));
        QCOMPARE(run({u"--json"_s, u"database"_s, u"status"_s}).json[u"result"_s][u"databases"_s][2].toObject(),
                 databaseEntry("tigertag", u"2026-01-02"_s, 19));
    };
    // Another program is at it
    QVERIFY(QDir().mkpath(m_ownDir));
    QLockFile app(QDir(m_ownDir).filePath(u"lock"_s));
    QVERIFY(app.tryLock());
    Run r = run(update);
    verifyError(r, cli::ReaderProblem, u"busy"_s);
    QCOMPARE(r.exit, 4);
    QCOMPARE(r.json[u"message"_s].toString(), u"Another OmniSpool program is loading or sending databases. Try again later."_s);
    QVERIFY(web.requests.isEmpty());
    verifyOld();
    app.unlock();
    // One of two new files is damaged
    const QString damaged = QString::fromLatin1(FakeProjects::repository(Kind::TigerTag) + '/' + tiger.commit()) + u"/database/id_material.json"_s;
    web.files[damaged] = "damaged";
    verifyError(run(update), cli::Failed, u"bad_reply"_s);
    verifyOld();
    // Then the rest
    web.files.clear();
    r = run(update);
    QVERIFY2(r.exit == int(cli::Ok), qPrintable(r.err));
    QCOMPARE(r.json[u"result"_s][u"changed"_s], QJsonValue(true));
    QCOMPARE(run({u"--json"_s, u"tigertag"_s, u"lists"_s}).json[u"result"_s][u"materials"_s].toArray(), (QJsonArray{u"PLA"_s, u"PLA Pro"_s}));
    QCOMPARE(run({u"--json"_s, u"tigertag"_s, u"products"_s, u"--brand"_s, u"Gamma"_s}).exit, int(cli::Ok));
}

void TestCli::databaseSend()
{
    FakeProjects web;
    qputenv("OMNISPOOL_PROJECTS_URL", web.url().toUtf8());
    const auto clean = qScopeGuard([] {
        ReaderSearch::setResponder(QHostAddress::LocalHost, 9);
        QSettings().remove(u"network"_s);
    });
    FakeNetReader net;
    const auto send = [&](const QStringList &kinds, const QStringList &options = {u"--json"_s}) {
        const bool isFree = QTest::qWaitFor([&] { return !net.hasClient(); }); // of the run before
        return isFree ? run(options + QStringList{u"--port"_s, u"wifi:127.0.0.1:%1"_s.arg(net.port()), u"database"_s, u"send"_s} + kinds, false)
                      : Run();
    };
    // Before connecting
    verifyError(send({u"other"_s}), cli::Usage, u"invalid_argument"_s);
    verifyError(send({}), cli::Usage, u"missing_argument"_s);
    QCOMPARE(net.clients, 0);
    // A reader without screen
    const Run none = send({u"openspool"_s});
    verifyError(none, cli::ReaderProblem, u"not_supported"_s);
    QVERIFY(web.requests.isEmpty());
    FakeDataCard card;
    net.reader.card = &card;
    for (const bool sent : {true, false}) {
        const Run r = send({u"openspool"_s});
        QVERIFY2(r.exit == int(cli::Ok), qPrintable(r.out + r.err));
        QCOMPARE(r.json[u"result"_s][u"databases"_s].toArray(),
                 (QJsonArray{QJsonObject{{u"name"_s, u"openspool"_s}, {u"date"_s, u"2026-01-02"_s}, {u"sent"_s, sent}}}));
    }
    QCOMPARE(card.saved, (QStringList{u"originals/openspool.data"_s, u"originals/openspool.index"_s}));
    QCOMPARE(card.dateOf(Kind::OpenSpool), "2026-01-02T03:04:05Z");
    // This computer has them, too
    QCOMPARE(run({u"--json"_s, u"database"_s, u"status"_s}, false).json[u"result"_s][u"databases"_s][0].toObject(),
             databaseEntry("openspool", u"2026-01-02"_s, 1));
    Run r = send({u"tigertag"_s}, {});
    QVERIFY2(r.out.contains(u"Sent: TigerTag"_s), qPrintable(r.out + r.err));
    QCOMPARE(card.saved.last(), u"originals/tigertag.index"_s);
    // Those the display has are dated, too
    r = send({u"all"_s});
    QVERIFY2(r.exit == int(cli::Ok), qPrintable(r.err));
    const QJsonArray all = r.json[u"result"_s][u"databases"_s].toArray();
    QCOMPARE(all.size(), 4);
    for (const QJsonValue &one : all) {
        QCOMPARE(one[u"date"_s].toString(), u"2026-01-02"_s);
        QCOMPARE(one[u"sent"_s].toBool(), one[u"name"_s] == u"openprinttag"_s || one[u"name"_s] == u"bambu"_s);
    }
    // The app is at it
    QLockFile app(QDir(m_ownDir).filePath(u"lock"_s));
    QVERIFY(app.tryLock());
    const Run busy = send({u"all"_s});
    verifyError(busy, cli::ReaderProblem, u"busy"_s);
    QCOMPARE(busy.exit, 4);
    QCOMPARE(busy.json[u"message"_s].toString(), u"Another OmniSpool program is loading or sending databases. Try again later."_s);
    app.unlock();
    card.there = false;
    verifyError(send({u"bambu"_s}), cli::Failed, u"no_storage"_s);
    card.there = card.busy = true;
    card.files.clear();
    verifyError(send({u"bambu"_s}), cli::ReaderProblem, u"busy"_s);
    // No connection: those of this computer
    card.busy = false;
    web.close();
    r = send({u"bambu"_s});
    QVERIFY2(r.exit == int(cli::Ok), qPrintable(r.err));
    QVERIFY(r.json[u"result"_s][u"databases"_s][0][u"sent"_s].toBool());
    verifyError(send({u"bambu"_s}), cli::Failed, u"network"_s);
}

// Ctrl+C: the display gives up, too
void TestCli::databaseSendStopped()
{
    FakeProjects web;
    qputenv("OMNISPOOL_PROJECTS_URL", web.url().toUtf8());
    const auto clean = qScopeGuard([] {
        ReaderSearch::setResponder(QHostAddress::LocalHost, 9);
        QSettings().remove(u"network"_s);
    });
    for (int i = 3; i < 200; ++i)
        web.addDump("0A0000" + QByteArray::number(i, 16).rightJustified(2, '0').toUpper());
    FakeNetReader net;
    FakeDataCard card;
    card.maxLine = 300; // many small blocks
    net.reader.card = &card;
    QTimer watch;
    connect(&watch, &QTimer::timeout, this, [&] {
        if (card.blocks > 2) {
            watch.stop();
            std::raise(SIGINT);
        }
    });
    watch.start(0);
    const Run r = run({u"--json"_s, u"--port"_s, u"wifi:127.0.0.1:%1"_s.arg(net.port()), u"database"_s, u"send"_s, u"bambu"_s}, false);
    verifyError(r, cli::Failed, u"cancelled"_s);
    QCOMPARE(card.stops, 1);
    QVERIFY(card.saved.isEmpty());
}

// Refused with a reason, nothing written
void TestCli::type5OtherCommands()
{
    QFETCH(QStringList, args);
    QFETCH(int, exit);
    QFETCH(QString, code);
    storeBambuDump(bambuCard());
    auto tag = fake::slix2();
    useNfcV({tag});
    const Run r = run(QStringList{u"--json"_s} + args);
    verifyError(r, exit, code);
    QVERIFY(!r.json.value(u"message"_s).toString().isEmpty());
    QCOMPARE(tag->writes + tag->others, 0);
    for (const QString &c : std::as_const(m_reader->commands))
        QVERIFY2(QStringList({u"ping"_s, u"subscribe"_s, u"select"_s, u"i15inv"_s, u"i15xfer"_s}).contains(c),
                 qPrintable(c));
}

void TestCli::type5Reset()
{
    auto tag = fake::slix2();
    tag->blocks[4] = {1, 2, 3, 4};
    useNfcV({tag});
    const QStringList reset{u"--json"_s, u"tag"_s, u"reset"_s};
    verifyError(run(reset), cli::Refused, u"declined"_s);
    QCOMPARE(tag->writes + tag->others, 0);
    Run r = run(reset + QStringList{u"--confirm"_s, u"reset"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    const QJsonObject res = r.json.value(u"result"_s).toObject();
    verifyKeys(res, {u"tag"_s, u"steps"_s, u"keeps"_s, u"warnings"_s});
    QCOMPARE(res.value(u"warnings"_s).toArray(), QJsonArray());
    QCOMPARE(res.value(u"steps"_s).toArray(), QJsonArray{u"Erases all data on the tag."_s});
    QCOMPARE(tag->blocks[4], fake::Bytes(4, 0));
    QCOMPARE(tag->writes, 1); // only what is not empty
    // Password not saved: told by the analysis, too
    tag->conditions = 0x02;
    tag->pointer = 69;
    r = run({u"--json"_s, u"tag"_s, u"analyse"_s});
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"reset"_s).toObject().value(u"possible"_s), QJsonValue(false));
    verifyError(run(reset + QStringList{u"--confirm"_s, u"reset"_s}), cli::Refused, u"not_possible"_s);
    QCOMPARE(tag->writes, 1);
}

// Privacy and destroy password of another tool
void TestCli::type5OldPasswordStays()
{
    const fake::Bytes known{0x11, 0x22, 0x33, 0x44}, other{1, 2, 3, 4};
    const auto protectedTag = [&] {
        auto tag = fake::slix2();
        tag->blocks[4] = {1, 2, 3, 4};
        tag->conditions = 0x02;
        tag->pointer = 69;
        tag->passwords[0x01] = tag->passwords[0x02] = known;
        tag->passwords[0x04] = tag->passwords[0x08] = other;
        useNfcV({tag});
        return tag;
    };
    const auto warnings = [](const Run &r) {
        return r.json.value(u"result"_s).toObject().value(u"warnings"_s).toArray();
    };
    auto tag = protectedTag();
    Run r = run({u"--json"_s, u"openprinttag"_s, u"unprotect"_s, u"--password-stdin"_s}, true, u"11223344\n"_s);
    QCOMPARE(r.exit, int(cli::Ok));
    const QString kept = u"The privacy and destroy passwords could not be changed."_s;
    QCOMPARE(warnings(r), QJsonArray{kept});
    QVERIFY2(r.err.contains(u"Warning: "_s + kept), qPrintable(r.err));
    QCOMPARE(tag->conditions, 0);
    QCOMPARE(tag->passwords[0x02], fake::Bytes(4, 0));
    QCOMPARE(tag->passwords[0x04], other);
    // Reset with the saved password
    QHash<QString, QByteArray> secrets{{u"ntag-password/Shelf"_s, QByteArray::fromHex("11223344AABB")}};
    cli::setSecretsFactory([&secrets] { return std::make_unique<SharedSecrets>(&secrets); });
    const auto clean = qScopeGuard([] {
        cli::setSecretsFactory({});
        QSettings().remove(u"ntag"_s);
    });
    const auto save = [] {
        QSettings().setValue(u"ntag/passwordNames"_s, QStringList{u"Shelf"_s});
        QSettings().setValue(u"ntag/uidPassword/E0040108662F6FBC"_s, u"Shelf"_s);
    };
    tag = protectedTag();
    save();
    r = run({u"--json"_s, u"tag"_s, u"reset"_s, u"--confirm"_s, u"reset"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(warnings(r), QJsonArray{u"The old password of the tag could not be removed."_s});
    QCOMPARE(tag->conditions, 0);
    QCOMPARE(tag->blocks[4], fake::Bytes(4, 0));
    QCOMPARE(tag->passwords[0x04], other);
    // All fit: no warning
    tag = protectedTag();
    tag->passwords[0x04] = tag->passwords[0x08] = known;
    save();
    r = run({u"--json"_s, u"tag"_s, u"reset"_s, u"--confirm"_s, u"reset"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(warnings(r), QJsonArray());
    QCOMPARE(tag->passwords[0x04], fake::Bytes(4, 0x0F));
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
    verifyTag(res.value(u"tag"_s), u"3A1C6DAE"_s, u"classic"_s, u"MIFARE_1K"_s);
    const QJsonObject data = res.value(u"data"_s).toObject();
    verifyKeys(data, {u"type"_s, u"brand"_s, u"color_hex"_s, u"min_temp"_s, u"max_temp"_s,
                      u"color_name"_s, u"material"_s, u"weight"_s, u"diameter"_s, u"note"_s});
    QCOMPARE(data.value(u"type"_s).toString(), u"PLA"_s);
    QCOMPARE(data.value(u"brand"_s).toString(), u"Acme"_s);
    QCOMPARE(data.value(u"color_hex"_s).toString(), u"112233"_s);
    QCOMPARE(data.value(u"min_temp"_s).toInt(), 190);
    QCOMPARE(data.value(u"weight"_s), QJsonValue(1000));
    for (const QString &key : {u"color_name"_s, u"material"_s, u"diameter"_s, u"note"_s})
        QVERIFY2(data.value(key).isNull(), qPrintable(key)); // not set
    const Run t = run({u"openspool"_s, u"read"_s});
    QVERIFY(t.out.contains(u"brand: Acme\n"_s));
    QVERIFY(t.err.contains(u"OpenSpool data read."_s));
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
    const auto protection = [this] {
        return run({u"--json"_s, u"openspool"_s, u"read"_s}).json.value(u"result"_s).toObject()
            .value(u"protection"_s).toString();
    };
    tag.auth0 = 2;
    QCOMPARE(protection(), u"password"_s);
    tag.lock = QByteArray::fromHex("0F00000000");
    QCOMPARE(protection(), u"lock"_s);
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
    // NTAG memory missing in the reply
    FakeNtag half(u"NTAG213"_s);
    m_reader->tag = [&](const QJsonObject &cmd) -> QJsonObject {
        if (cmd.value(u"cmd"_s).toString() == u"ntagread"_s)
            return {{u"status"_s, u"ok"_s}, {u"uid"_s, half.uid}};
        return half.handle(cmd);
    };
    verifyError(run({u"--json"_s, u"openspool"_s, u"read"_s}), cli::ReaderProblem,
                u"unexpected_reply"_s);
    // Both reads name the tag
    for (const QStringList &args : {QStringList{u"openspool"_s, u"read"_s},
                                    QStringList{u"type2"_s, u"details"_s}}) {
        m_reader->sent.clear();
        run(args);
        QCOMPARE(m_reader->sent.last().value(u"cmd"_s).toString(), u"ntagread"_s);
        QCOMPARE(m_reader->sent.last().value(u"uid"_s).toString(), half.uid);
    }
    // Blank MIFARE Classic, then formatted without data
    FakeClassic blank(64);
    m_reader->tag = [&](const QJsonObject &cmd) { return blank.handle(cmd); };
    verifyError(run({u"--json"_s, u"openspool"_s, u"read"_s}), cli::Failed, u"no_data"_s);
    FakeClassic erased = openSpoolCard();
    for (int b = 4; b < 64; ++b) {
        if (!mfc::isTrailer(b))
            erased.memory.replace(b * 16, 16, QByteArray(16, '\0'));
    }
    m_reader->tag = [&](const QJsonObject &cmd) { return erased.handle(cmd); };
    verifyError(run({u"--json"_s, u"openspool"_s, u"read"_s}), cli::Failed, u"no_data"_s);
    // Formatted NTAG without data
    FakeNtag empty(u"NTAG213"_s);
    m_reader->tag = [&](const QJsonObject &cmd) { return empty.handle(cmd); };
    r = run({u"--json"_s, u"openspool"_s, u"read"_s});
    verifyError(r, cli::Failed, u"no_data"_s);
    QVERIFY(r.json.value(u"message"_s).toString().startsWith(u"The tag holds no OpenSpool data."_s));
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
    // select and mfcread with derived keys
    Run r = run({u"--json"_s, u"bambu"_s, u"read"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    QVERIFY(!m_reader->commands.contains(u"bamburead"_s));
    QCOMPARE(m_reader->commands.count(u"mfcread"_s), 16);
    QJsonObject res = r.json.value(u"result"_s).toObject();
    verifyKeys(res, {u"tag"_s, u"dump"_s, u"stored"_s, u"file"_s});
    verifyTag(res.value(u"tag"_s), u"C0FFEE01"_s, u"classic"_s, u"MIFARE_1K"_s);
    QCOMPARE(res.value(u"stored"_s).toString(), u"saved"_s);
    QVERIFY(QFile::exists(res.value(u"file"_s).toString()));
    const QJsonObject dump = res.value(u"dump"_s).toObject();
    verifyKeys(dump, {u"uid"_s, u"material"_s, u"filament_name"_s, u"variant_id"_s,
                      u"color_rgba"_s, u"production_date"_s, u"blocks"_s});
    QCOMPARE(dump.value(u"uid"_s).toString(), u"C0FFEE01"_s);
    QCOMPARE(dump.value(u"color_rgba"_s).toString(), u"11111111"_s);
    QCOMPARE(dump.value(u"blocks"_s).toArray().size(), 64);
    QCOMPARE(dump.value(u"blocks"_s).toArray().at(1).toString(), u"11"_s.repeated(16));
    // Second read: already stored, not saved again
    r = run({u"--json"_s, u"bambu"_s, u"read"_s});
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"stored"_s).toString(),
             u"already_stored"_s);
    // Another content than stored
    const QByteArray original = tag.memory;
    tag.memory.replace(16, 16, QByteArray(16, '\x22'));
    r = run({u"--json"_s, u"bambu"_s, u"read"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"stored"_s).toString(), u"differs"_s);
    tag.memory = original;
    // The file belongs to another tag: it stays
    QFile foreign(res.value(u"file"_s).toString());
    QVERIFY(foreign.open(QIODevice::ReadWrite));
    const QByteArray other = foreign.readAll().replace("\"C0FFEE01\"", "\"C0FFEE02\"");
    QVERIFY(foreign.resize(0) && foreign.seek(0) && foreign.write(other) == other.size());
    foreign.close();
    for (const bool save : {true, false}) {
        r = run(QStringList{u"--json"_s, u"bambu"_s, u"read"_s} + (save ? QStringList() : QStringList{u"--no-save"_s}));
        QCOMPARE(r.exit, int(cli::Ok));
        res = r.json.value(u"result"_s).toObject();
        QCOMPARE(res.value(u"stored"_s).toString(), save ? u"save_failed"_s : u"not_saved"_s);
        QVERIFY(res.value(u"file"_s).isNull());
        QCOMPARE(r.err.contains(u"belongs to another tag"_s), save);
    }
    QVERIFY(foreign.open(QIODevice::ReadOnly));
    QCOMPARE(foreign.readAll(), other);
    foreign.close();
    // --no-save leaves the scans alone
    QDir(m_dir.filePath(u"scans"_s)).removeRecursively();
    r = run({u"--json"_s, u"--no-save"_s, u"bambu"_s, u"read"_s});
    res = r.json.value(u"result"_s).toObject();
    QCOMPARE(res.value(u"stored"_s).toString(), u"not_saved"_s);
    QVERIFY(res.value(u"file"_s).isNull());
    QVERIFY(!QDir(m_dir.filePath(u"scans"_s)).exists()
            || QDir(m_dir.filePath(u"scans"_s)).isEmpty());
}

// One failed login or read in the middle
void TestCli::bambuReadFailsOnce()
{
    const auto read = [&](const QString &code, int times) {
        FakeClassic tag = bambuCard();
        m_reader->tag = [&, times](const QJsonObject &cmd) mutable {
            if (cmd.value(u"cmd"_s) != u"mfcread"_s || cmd.value(u"block"_s) != 32 || times-- <= 0)
                return tag.handle(cmd);
            return QJsonObject{{u"id"_s, cmd.value(u"id"_s)}, {u"status"_s, u"error"_s}, {u"code"_s, code},
                               {u"message"_s, u"Failed"_s}, {u"block"_s, 32}};
        };
        return run({u"--json"_s, u"--no-save"_s, u"bambu"_s, u"read"_s});
    };
    const Run whole = read(QString(), 0);
    QCOMPARE(whole.exit, int(cli::Ok));
    for (const QString &code : {u"auth_failed"_s, u"read_failed"_s}) {
        const Run once = read(code, 1);
        QCOMPARE(once.exit, int(cli::Ok));
        QCOMPARE(once.json, whole.json);
        verifyError(read(code, 2), cli::Failed, u"read_failed"_s);
    }
}

void TestCli::bambuReadErrors()
{
    // Not a Bambu tag: key not accepted
    FakeClassic plain(64);
    m_reader->tag = [&](const QJsonObject &cmd) { return plain.handle(cmd); };
    Run r = run({u"--json"_s, u"bambu"_s, u"read"_s});
    verifyError(r, cli::Failed, u"no_data"_s);
    QCOMPARE(r.json.value(u"message"_s).toString(), u"This is no Bambu Lab tag or clone."_s);
    QVERIFY2(r.err.contains(u"tag analyse"_s) && !r.err.contains(u"key"_s), qPrintable(r.err));
    r = run({u"bambu"_s, u"read"_s});
    QCOMPARE(r.err.count(u"This is no Bambu Lab tag or clone."_s), 1);
    QVERIFY2(r.err.indexOf(u"no Bambu Lab tag"_s) < r.err.indexOf(u"tag analyse"_s), qPrintable(r.err));
    // Stops half way: a damaged Bambu tag
    FakeClassic damaged = bambuCard();
    damaged.setTrailer(7, mfc::transportKey(), QByteArray::fromHex("FF0780"), 0x69,
                       mfc::transportKey());
    m_reader->tag = [&](const QJsonObject &cmd) { return damaged.handle(cmd); };
    r = run({u"--json"_s, u"bambu"_s, u"read"_s});
    verifyError(r, cli::Failed, u"read_failed"_s);
    QVERIFY2(r.err.contains(u"tag analyse"_s), qPrintable(r.err));
    QVERIFY(r.err.contains(u"Hint: \"tag analyse\" shows what is on the tag."_s));
    // No tag
    m_reader->tag = nullptr;
    r = run({u"--json"_s, u"bambu"_s, u"read"_s});
    verifyError(r, cli::Failed, u"no_tag"_s);
    QVERIFY(!r.err.contains(u"tag analyse"_s));
}

void TestCli::storeBambuDump(const FakeClassic &tag)
{
    saveDumps(m_shippedDir, {{"PLA/PLA Basic/Black", {{tag.uid.toStdString(), tag.memory.first(1024).toStdString()}}}});
}

void TestCli::openSpoolWriteClassic()
{
    FakeClassic tag(64);
    m_reader->tag = [&](const QJsonObject &cmd) { return tag.handle(cmd); };
    Run r = run({u"--json"_s, u"openspool"_s, u"write"_s, u"--type"_s, u"PETG"_s, u"--brand"_s,
                 u"Acme"_s, u"--color-hex"_s, u"a1b2c3"_s, u"--min-temp"_s, u"230"_s,
                 u"--max-temp"_s, u"250"_s, u"--weight"_s, u"1000"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    const QJsonObject res = r.json.value(u"result"_s).toObject();
    verifyKeys(res, {u"tag"_s, u"protection"_s, u"warnings"_s});
    QCOMPARE(res.value(u"protection"_s).toString(), u"none"_s);
    QCOMPARE(res.value(u"tag"_s).toObject().value(u"uid"_s).toString(), u"3A1C6DAE"_s);
    QVERIFY(r.err.contains(u"OpenSpool data written."_s));
    // Read back
    r = run({u"--json"_s, u"openspool"_s, u"read"_s});
    const QJsonObject data = r.json.value(u"result"_s).toObject().value(u"data"_s).toObject();
    QCOMPARE(data.value(u"type"_s).toString(), u"PETG"_s);
    QCOMPARE(data.value(u"color_hex"_s).toString(), u"A1B2C3"_s);
    QCOMPARE(data.value(u"min_temp"_s).toInt(), 230);
    QCOMPARE(data.value(u"weight"_s), QJsonValue(1000));
}

// Data of others goes only after a yes
void TestCli::openSpoolWriteOverOtherData()
{
    FakeNtag tag(u"NTAG215"_s);
    m_reader->tag = [&](const QJsonObject &cmd) { return tag.handle(cmd); };
    const QStringList write{u"--json"_s, u"openspool"_s, u"write"_s, u"--type"_s, u"PLA"_s, u"--brand"_s, u"Acme"_s,
                            u"--color-hex"_s, u"112233"_s, u"--min-temp"_s, u"190"_s, u"--max-temp"_s, u"210"_s};
    // A text record "hello world"
    tag.data.replace(0, 21, QByteArray::fromHex("0312D1010E5402656E68656C6C6F20776F726C64FE"));
    const QByteArray before = tag.data;
    const Run refused = run(write);
    verifyError(refused, cli::Refused, u"declined"_s);
    QCOMPARE(tag.data, before);
    QCOMPARE(run(write + QStringList{u"--confirm"_s, u"openspool-overwrite"_s}).exit, int(cli::Ok));
    QVERIFY(tag.data != before);
    // Its own data: no question
    QCOMPARE(run(write).exit, int(cli::Ok));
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
    QCOMPARE(data.value(u"weight"_s), QJsonValue(1000));
    // Plain data object from stdin
    r = run({u"--json"_s, u"openspool"_s, u"write"_s, u"--data"_s, u"-"_s}, true,
            uR"({"type":"PLA","brand":"Acme","color_hex":"00FF00","min_temp":190,"max_temp":210})"_s);
    QCOMPARE(r.exit, int(cli::Ok));
    r = run({u"--json"_s, u"openspool"_s, u"read"_s});
    data = r.json.value(u"result"_s).toObject().value(u"data"_s).toObject();
    QCOMPARE(data.value(u"color_hex"_s).toString(), u"00FF00"_s);
    QVERIFY(data.value(u"weight"_s).isNull());
}

void TestCli::openSpoolWriteInvalid_data()
{
    QTest::addColumn<QStringList>("args");
    QTest::addColumn<QString>("input");
    const QStringList ok{u"--type"_s, u"PLA"_s, u"--brand"_s, u"Acme"_s, u"--color-hex"_s, u"112233"_s,
                         u"--min-temp"_s, u"190"_s, u"--max-temp"_s, u"220"_s};
    QTest::newRow("no data") << QStringList{} << QString();
    QTest::newRow("no type") << ok.mid(2) << QString();
    QTest::newRow("bad color") << QStringList{u"--color-hex"_s, u"12345"_s} + ok.mid(0, 4) + ok.mid(6)
                               << QString();
    QTest::newRow("temp text") << ok + QStringList{u"--min-temp"_s, u"hot"_s} << QString();
    QTest::newRow("min above max") << ok.mid(0, 6) + QStringList{u"--min-temp"_s, u"250"_s,
                                                                 u"--max-temp"_s, u"200"_s}
                                   << QString();
    QTest::newRow("bad protect") << ok + QStringList{u"--protect"_s, u"maybe"_s} << QString();
    QTest::newRow("password without one") << ok + QStringList{u"--protect"_s, u"password"_s}
                                          << QString();
    QTest::newRow("short stdin password") << ok + QStringList{u"--protect"_s, u"password"_s,
                                                              u"--password-stdin"_s}
                                          << u"11223344AA\n"_s;
    QTest::newRow("password as delivered") << ok + QStringList{u"--protect"_s, u"password"_s,
                                                               u"--password-stdin"_s}
                                           << u"FFFFFFFF\n"_s;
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
    QVERIFY(m_reader->commands.isEmpty()); // found before connecting
}

void TestCli::openSpoolWritePassword()
{
    FakeClassic tag(64);
    m_reader->tag = [&](const QJsonObject &cmd) { return tag.handle(cmd); };
    const QStringList data{u"--type"_s, u"PLA"_s, u"--brand"_s, u"Acme"_s, u"--color-hex"_s,
                           u"112233"_s, u"--min-temp"_s, u"190"_s, u"--max-temp"_s, u"220"_s};
    Run r = run(QStringList{u"--json"_s, u"openspool"_s, u"write"_s, u"--protect"_s, u"password"_s,
                            u"--password-stdin"_s} + data,
                true, u"5A6B7C8DE1F2\n"_s);
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"protection"_s).toString(), u"password"_s);
    QCOMPARE(tag.keyB(1), QByteArray::fromHex("5A6B7C8DE1F2"));
    QVERIFY(r.err.contains(u"It is not saved: write down all 12 digits."_s));
    // Without the password: stopped, data kept
    const QByteArray before = tag.memory;
    r = run(QStringList{u"--json"_s, u"openspool"_s, u"write"_s} + data);
    verifyError(r, cli::Refused, u"password_needed"_s);
    QCOMPARE(tag.memory, before);
    r = run(QStringList{u"--json"_s, u"openspool"_s, u"write"_s, u"--password-stdin"_s} + data, true,
            u"999999999999\n"_s);
    verifyError(r, cli::Refused, u"password_needed"_s);
    QCOMPARE(tag.memory, before);
    // As delivered: no new password, but still tried
    r = run(QStringList{u"--json"_s, u"openspool"_s, u"write"_s, u"--password-stdin"_s} + data, true,
            u"FFFFFFFF\n"_s);
    verifyError(r, cli::Refused, u"password_needed"_s);
    QCOMPARE(tag.memory, before);
    // No such name
    verifyError(run(QStringList{u"--json"_s, u"openspool"_s, u"write"_s, u"--password"_s, u"nope"_s}
                    + data),
                cli::Failed, u"not_found"_s);
    // Default "keep": written, still protected
    r = run(QStringList{u"--json"_s, u"openspool"_s, u"write"_s, u"--password-stdin"_s, u"--note"_s,
                        u"new"_s} + data,
            true, u"5A6B7C8DE1F2\n"_s);
    QCOMPARE(r.exit, int(cli::Ok));
    QVERIFY(tag.memory != before);
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"protection"_s).toString(), u"password"_s);
    for (int s = 0; s < 16; ++s)
        QCOMPARE(tag.keyB(s), QByteArray::fromHex("5A6B7C8DE1F2"));
    // Only "none" removes it
    const QStringList none = QStringList{u"--json"_s, u"openspool"_s, u"write"_s, u"--protect"_s, u"none"_s,
                                         u"--password-stdin"_s} + data;
    const QByteArray isProtected = tag.memory;
    r = run(none, true, u"5A6B7C8DE1F2\n"_s);
    verifyError(r, cli::Refused, u"declined"_s);
    QVERIFY(r.json.value(u"message"_s).toString().contains(u"--confirm protection-remove"_s));
    QCOMPARE(tag.memory, isProtected);
    r = run(none + QStringList{u"--confirm"_s, u"protection-remove"_s}, true, u"5A6B7C8DE1F2\n"_s);
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"protection"_s).toString(), u"none"_s);
    QCOMPARE(tag.keyB(1), mfc::transportKey());
    // 8 digits: PACK 0000, always the same key
    for (int i = 0; i < 2; ++i) {
        r = run(QStringList{u"--json"_s, u"openspool"_s, u"write"_s, u"--protect"_s, u"password"_s,
                            u"--password-stdin"_s} + data,
                true, u"5A6B7C8D\n"_s);
        QCOMPARE(r.exit, int(cli::Ok));
        QCOMPARE(tag.keyB(9), QByteArray::fromHex("5A6B7C8D0000"));
    }
}

// The capability container is one-time programmable
void TestCli::openSpoolWriteNewCc()
{
    FakeNtag tag(u"NTAG215"_s);
    tag.cc = QByteArray(4, '\0');
    m_reader->tag = [&](const QJsonObject &cmd) { return tag.handle(cmd); };
    const QStringList write{u"--json"_s, u"openspool"_s, u"write"_s, u"--type"_s, u"PLA"_s, u"--brand"_s, u"Acme"_s,
                            u"--color-hex"_s, u"112233"_s, u"--min-temp"_s, u"190"_s, u"--max-temp"_s, u"220"_s};
    // A wrong ID is no yes either
    for (const QStringList &confirm : {QStringList{}, QStringList{u"--confirm"_s, u"protection-remove"_s}}) {
        const Run r = run(write + confirm);
        verifyError(r, cli::Refused, u"declined"_s);
        QVERIFY(r.json.value(u"message"_s).toString().contains(u"--confirm ntag-cc"_s));
        QCOMPARE(tag.writes, 0);
    }
    QCOMPARE(run(write + QStringList{u"--confirm"_s, u"ntag-cc"_s}).exit, int(cli::Ok));
    QCOMPARE(tag.cc, QByteArray::fromHex("E1103E00"));
    // Only once
    QCOMPARE(run(write).exit, int(cli::Ok));
}

// Ctrl+C or kill after the first write command
void TestCli::writeCancelled()
{
    // Data written, password step never sent
    FakeNtag tag(u"NTAG215"_s);
    const QByteArray before = tag.data;
    bool raised = false; // a second one ends the program
    m_reader->tag = [&](const QJsonObject &cmd) {
        if (cmd.value(u"cmd"_s).toString() == u"ntagwrite"_s && !std::exchange(raised, true))
            std::raise(SIGINT);
        return tag.handle(cmd);
    };
    Run r = run({u"--json"_s, u"openspool"_s, u"write"_s, u"--type"_s, u"PLA"_s, u"--brand"_s, u"Acme"_s,
                 u"--color-hex"_s, u"112233"_s, u"--min-temp"_s, u"190"_s, u"--max-temp"_s, u"220"_s,
                 u"--protect"_s, u"password"_s, u"--password-stdin"_s}, true, u"5A6B7C8DE1F2\n"_s);
    verifyError(r, cli::Failed, u"protect_failed"_s);
    QCOMPARE(cli::stopSignal(), int(SIGINT));
    QVERIFY(r.err.contains(u"Cancelled; no further command is sent."_s));
    QVERIFY(tag.data != before);
    QCOMPARE(int(tag.auth0), 0xFF);
    QVERIFY(!m_reader->commands.contains(u"ntagprotect"_s));
    // A clone of several steps
    storeBambuDump(bambuCard());
    FakeClassic card(64);
    card.block0Writable = true;
    m_reader->commands.clear();
    m_reader->tag = [&](const QJsonObject &cmd) {
        if (cmd.value(u"cmd"_s).toString() == u"mfcwrite"_s && card.writes == 0)
            std::raise(SIGTERM);
        return card.handle(cmd);
    };
    const QStringList clone{u"--json"_s, u"bambu"_s, u"clone"_s, u"--dump"_s, u"C0FFEE01"_s, u"--confirm"_s,
                            u"magic-cuid"_s};
    verifyError(run(clone), cli::Failed, u"write_failed"_s);
    QCOMPARE(cli::stopSignal(), int(SIGTERM));
    QCOMPARE(m_reader->commands.count(u"mfcwrite"_s), 1);
    // Too late: only the AMS check is missing
    card = FakeClassic(64);
    card.block0Writable = true;
    raised = false;
    m_reader->tag = [&](const QJsonObject &cmd) {
        if (cmd.value(u"cmd"_s).toString() == u"mfcread"_s && card.writes > 0 && !std::exchange(raised, true))
            std::raise(SIGINT);
        return card.handle(cmd);
    };
    r = run(clone);
    QVERIFY2(r.exit == int(cli::Ok), qPrintable(r.err));
    QCOMPARE(r.json[u"result"_s][u"verified"_s], QJsonValue(true));
    QCOMPARE(r.json[u"result"_s][u"ams"_s].toString(), u"not_checked"_s);
    // The next command runs as usual
    QCOMPARE(run({u"tag"_s, u"info"_s}).exit, int(cli::Ok));
}

// A stopped first format stays repairable
void TestCli::openSpoolWriteStopped()
{
    QHash<QString, QByteArray> secrets{{u"ntag-password/Shelf"_s, QByteArray::fromHex("5A6B7C8DE1F2")}};
    cli::setSecretsFactory([&secrets] { return std::make_unique<SharedSecrets>(&secrets); });
    QSettings().remove(u"ntag"_s);
    QSettings().setValue(u"ntag/passwordNames"_s, QStringList{u"Shelf"_s});
    const auto reset = qScopeGuard([] {
        cli::setSecretsFactory({});
        QSettings().remove(u"ntag"_s);
    });
    const QStringList data{u"--type"_s, u"PLA"_s, u"--brand"_s, u"Acme"_s, u"--color-hex"_s,
                           u"112233"_s, u"--min-temp"_s, u"190"_s, u"--max-temp"_s, u"220"_s};
    FakeClassic tag(64);
    tag.sectorsLeft = 9; // short lines: a sector takes several commands
    m_reader->tag = [&](const QJsonObject &cmd) { return tag.handle(cmd); };
    Run r = run(QStringList{u"--json"_s, u"openspool"_s, u"write"_s, u"--protect"_s, u"password"_s,
                            u"--password"_s, u"Shelf"_s} + data);
    verifyError(r, cli::Failed, u"write_failed"_s);
    tag.sectorsLeft = -1;
    int done = 0;
    while (tag.keyB(done + 1) == QByteArray::fromHex("5A6B7C8DE1F2"))
        ++done;
    QVERIFY(done > 0 && done < 14);
    QCOMPARE(tag.keyB(done + 1), mfc::transportKey());

    // Key B known, but not printed
    r = run({u"--json"_s, u"tag"_s, u"analyse"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    const QJsonArray sectors = r.json.value(u"result"_s).toObject().value(u"classic"_s).toObject()
                                   .value(u"sectors"_s).toArray();
    QVERIFY(sectors.at(done).toObject().value(u"key_b"_s).isNull());
    QCOMPARE(sectors.at(done).toObject().value(u"key_b_from_password"_s), QJsonValue(true));
    QCOMPARE(sectors.at(done + 1).toObject().value(u"key_b_from_password"_s), QJsonValue(false));
    QCOMPARE(sectors.at(done + 1).toObject().value(u"key_b"_s).toString(), u"FFFFFFFFFFFF"_s);
    QVERIFY(r.json.value(u"result"_s).toObject().value(u"reset"_s).toObject().value(u"possible"_s).toBool());
    const Run text = run({u"tag"_s, u"analyse"_s});
    QVERIFY(text.out.contains(u"password"_s));
    for (const QString &out : {r.out, r.err, text.out, text.err})
        QVERIFY(!out.contains(u"5A6B7C8D"_s, Qt::CaseInsensitive));

    // Reset with the UID as typed
    r = run({u"--json"_s, u"tag"_s, u"reset"_s, u"--uid"_s, u"3a1c6dae"_s, u"--confirm"_s, u"reset"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    QVERIFY(!r.err.contains(u"5A6B7C8D"_s, Qt::CaseInsensitive));
    for (int s = 0; s < 16; ++s)
        QCOMPARE(tag.keyB(s), mfc::transportKey());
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
                           u"--brand"_s, u"Acme"_s, u"--color-hex"_s, u"112233"_s, u"--min-temp"_s,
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
                 u"Acme"_s, u"--color-hex"_s, u"112233"_s, u"--min-temp"_s, u"190"_s,
                 u"--max-temp"_s, u"220"_s});
    verifyError(r, cli::Refused, u"refused"_s);
    QVERIFY(r.json.value(u"message"_s).toString().contains(u"nothing written"_s));
    QCOMPARE(tag.memory, before);
    // Type does not fit the material: warning only
    FakeClassic blank(64);
    m_reader->tag = [&](const QJsonObject &cmd) { return blank.handle(cmd); };
    r = run({u"--json"_s, u"openspool"_s, u"write"_s, u"--type"_s, u"PETG"_s, u"--material"_s,
             u"PLA"_s, u"--brand"_s, u"Acme"_s, u"--color-hex"_s, u"112233"_s, u"--min-temp"_s,
             u"230"_s, u"--max-temp"_s, u"250"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    const QJsonArray warnings = r.json.value(u"result"_s).toObject().value(u"warnings"_s).toArray();
    QCOMPARE(warnings.size(), 1);
    QCOMPARE(warnings.first().toString(), u"The filament type PETG does not fit the material PLA."_s);
    // No NXP original: written, with a warning
    FakeNtag clone(u"NTAG215"_s);
    clone.sig = QString();
    m_reader->tag = [&](const QJsonObject &cmd) { return clone.handle(cmd); };
    r = run({u"--json"_s, u"openspool"_s, u"write"_s, u"--type"_s, u"PLA"_s, u"--brand"_s, u"Acme"_s,
             u"--color-hex"_s, u"112233"_s, u"--min-temp"_s, u"190"_s, u"--max-temp"_s, u"220"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    const QJsonArray more = r.json.value(u"result"_s).toObject().value(u"warnings"_s).toArray();
    QCOMPARE(more.size(), 1);
    QVERIFY(more.first().toString().startsWith(u"Not an NXP original"_s));
    QVERIFY(r.err.contains(u"Not an NXP original"_s));
    QVERIFY(clone.writes > 0);
}

void TestCli::openSpoolUnprotect()
{
    FakeClassic tag(64);
    m_reader->tag = [&](const QJsonObject &cmd) { return tag.handle(cmd); };
    QCOMPARE(run({u"--json"_s, u"openspool"_s, u"write"_s, u"--type"_s, u"PLA"_s, u"--brand"_s,
                  u"Acme"_s, u"--color-hex"_s, u"112233"_s, u"--min-temp"_s, u"190"_s,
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
    verifyError(r, cli::Refused, u"not_protected"_s);
}

// Stopped half way: removed, reset and set again
void TestCli::openSpoolUnprotectStopped_data()
{
    QTest::addColumn<int>("blocks");
    QTest::addColumn<int>("sectors");
    for (int n : {1, 7, 14, 15}) // 15: only the directory is left
        QTest::addRow("1K, %d sectors", n) << 64 << n;
    for (int n : {1, 37, 38, 39}) // 38: both directories
        QTest::addRow("4K, %d sectors", n) << 256 << n;
}

void TestCli::openSpoolUnprotectStopped()
{
    QFETCH(int, blocks);
    QFETCH(int, sectors);
    const QStringList write{u"--json"_s, u"openspool"_s, u"write"_s, u"--type"_s, u"PLA"_s,
                            u"--brand"_s, u"Acme"_s, u"--color-hex"_s, u"112233"_s,
                            u"--min-temp"_s, u"190"_s, u"--max-temp"_s, u"220"_s};
    const QStringList typed{u"--password-stdin"_s};
    const QStringList unprotect{u"--json"_s, u"openspool"_s, u"unprotect"_s};
    const QStringList reset{u"--json"_s, u"tag"_s, u"reset"_s, u"--confirm"_s, u"reset"_s};
    const QString password = u"5A6B7C8DE1F2\n"_s;
    FakeClassic tag(blocks);
    m_reader->tag = [&](const QJsonObject &cmd) { return tag.handle(cmd); };
    QCOMPARE(run(write + typed + QStringList{u"--protect"_s, u"password"_s}, true, password).exit, int(cli::Ok));
    tag.sectorsLeft = sectors;
    verifyError(run(unprotect + typed, true, password), cli::Failed, u"write_failed"_s);
    tag.sectorsLeft = -1;
    QCOMPARE(tag.keyB(0), QByteArray::fromHex("5A6B7C8DE1F2"));
    const QByteArray half = tag.memory;
    // Missing or wrong: never "no password"
    verifyError(run(unprotect), cli::Refused, u"password_needed"_s);
    verifyError(run(unprotect + typed, true, u"112233445566\n"_s), cli::Refused, u"password_needed"_s);
    verifyError(run(reset), cli::Refused, u"not_possible"_s);
    QCOMPARE(tag.memory, half);
    // Set again: one password everywhere
    Run r = run(write + typed + QStringList{u"--protect"_s, u"keep"_s}, true, password);
    QVERIFY2(r.exit == cli::Ok, qPrintable(r.err));
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"protection"_s).toString(), u"password"_s);
    for (int s = 0; s < mfc::sectorCount(blocks); ++s)
        QCOMPARE(tag.keyB(s), QByteArray::fromHex("5A6B7C8DE1F2"));
    // Removed, then the reset works
    tag.memory = half;
    r = run(unprotect + typed, true, password);
    QVERIFY2(r.exit == cli::Ok, qPrintable(r.err));
    for (int s = 0; s < mfc::sectorCount(blocks); ++s)
        QCOMPARE(tag.keyB(s), mfc::transportKey());
    verifyError(run(unprotect), cli::Refused, u"not_protected"_s);
    r = run(reset);
    QVERIFY2(r.exit == cli::Ok, qPrintable(r.err));
    // Writing without protection removes it, asked before
    tag.memory = half;
    const QStringList none = write + typed + QStringList{u"--protect"_s, u"none"_s};
    verifyError(run(none, true, password), cli::Refused, u"declined"_s);
    QCOMPARE(tag.memory, half);
    r = run(none + QStringList{u"--confirm"_s, u"protection-remove"_s}, true, password);
    QVERIFY2(r.exit == cli::Ok, qPrintable(r.err));
    QCOMPARE(tag.keyB(0), mfc::transportKey());
}

// A directory key of another program stays
void TestCli::openSpoolForeignDirectory()
{
    FakeClassic tag(64);
    m_reader->tag = [&](const QJsonObject &cmd) { return tag.handle(cmd); };
    const QStringList write{u"--json"_s, u"openspool"_s, u"write"_s, u"--type"_s, u"PLA"_s,
                            u"--brand"_s, u"Acme"_s, u"--color-hex"_s, u"112233"_s,
                            u"--min-temp"_s, u"190"_s, u"--max-temp"_s, u"220"_s};
    QCOMPARE(run(write).exit, int(cli::Ok));
    const QByteArray foreign = QByteArray::fromHex("010203040506");
    tag.setTrailer(0, mfc::madKeyA(), QByteArray::fromHex("787788"), 0xC1, foreign);
    Run r = run(write);
    QVERIFY2(r.exit == cli::Ok, qPrintable(r.err));
    r = run(write + QStringList{u"--protect"_s, u"none"_s}); // asks nothing
    QVERIFY2(r.exit == cli::Ok, qPrintable(r.err));
    QCOMPARE(tag.keyB(0), foreign);
    const QStringList typed{u"--password-stdin"_s};
    const QString password = u"5A6B7C8DE1F2\n"_s;
    r = run(write + typed + QStringList{u"--protect"_s, u"password"_s}, true, password);
    QVERIFY2(r.exit == cli::Ok, qPrintable(r.err));
    r = run(QStringList{u"--json"_s, u"openspool"_s, u"unprotect"_s} + typed, true, password);
    QVERIFY2(r.exit == cli::Ok, qPrintable(r.err));
    QVERIFY2(r.err.contains(u"keeps its key"_s), qPrintable(r.err));
    QCOMPARE(tag.keyB(1), mfc::transportKey());
    QCOMPARE(tag.keyB(0), foreign);
    // The same once more
    r = run(QStringList{u"--json"_s, u"openspool"_s, u"unprotect"_s} + typed, true, password);
    verifyError(r, cli::Refused, u"password_needed"_s);
    QVERIFY2(r.json.value(u"message"_s).toString().startsWith(u"The directory of this tag"_s), qPrintable(r.err));
    QVERIFY2(!r.err.contains(u"\"tag reset\""_s), qPrintable(r.err));
    // Its key locks all data sectors, too
    for (int s = 1; s < 16; ++s)
        tag.setTrailer(s, mfc::ndefKeyA(), QByteArray::fromHex("7F0788"), 0x40, foreign);
    for (const bool backdoor : {false, true}) { // resets without keys
        tag.gen1a = backdoor;
        const QString hint = u"Hint: \"tag reset\" shows what is on tag %1 and resets it where possible."_s.arg(tag.uid);
        r = run(write);
        verifyError(r, cli::Refused, u"password_needed"_s);
        QCOMPARE(r.err.contains(u"\"tag reset\""_s), backdoor);
        QCOMPARE(r.err.contains(hint), backdoor);
        r = run({u"--json"_s, u"openspool"_s, u"unprotect"_s});
        verifyError(r, cli::Refused, u"password_needed"_s);
        QCOMPARE(r.err.contains(u"\"tag reset\""_s), backdoor);
        QCOMPARE(r.err.contains(hint), backdoor);
    }
}

// Too large even when empty: no reset
void TestCli::openSpoolTooLarge()
{
    const QStringList write{u"--json"_s, u"openspool"_s, u"write"_s, u"--type"_s, u"PLA"_s,
                            u"--brand"_s, QString(60, u'x'), u"--color-hex"_s, u"112233"_s,
                            u"--min-temp"_s, u"190"_s, u"--max-temp"_s, u"220"_s};
    const auto isRefused = [&](const QString &reason, bool reset) {
        const Run r = run(write);
        verifyError(r, cli::Refused, u"refused"_s);
        QVERIFY2(r.json.value(u"message"_s).toString().contains(reason), qPrintable(r.err));
        QCOMPARE(r.err.contains(u"\"tag reset\""_s), reset);
    };
    for (const char fill : {'\0', 'x'}) { // empty, and in use
        FakeNtag tag(u"NTAG213"_s);
        tag.data.fill(fill);
        m_reader->tag = [&](const QJsonObject &cmd) { return tag.handle(cmd); };
        isRefused(u"does not fit on the NTAG213"_s, false);
        QCOMPARE(tag.writes, 0);
    }
    FakeClassic bambu = bambuCard(); // here it helps
    bambu.block0Writable = true;
    for (int s = 0; s < 16; ++s) {
        if (s % 4 == 1) // not a Bambu tag any more
            bambu.setTrailer(s, mfc::transportKey(), QByteArray::fromHex("7F0788"), 0x69, mfc::transportKey());
        else
            bambu.setTrailer(s, mfc::transportKey(), QByteArray::fromHex("FF0780"), 0x69, mfc::transportKey());
    }
    m_reader->tag = [&](const QJsonObject &cmd) { return bambu.handle(cmd); };
    isRefused(u"neither blank nor NDEF formatted"_s, true);
    FakeClassic partly(64); // a directory beside a blank sector
    m_reader->tag = [&](const QJsonObject &cmd) { return partly.handle(cmd); };
    QCOMPARE(run(write).exit, int(cli::Ok));
    partly.setTrailer(5, mfc::transportKey(), QByteArray::fromHex("FF0780"), 0x69, mfc::transportKey());
    const int writes = partly.writes;
    isRefused(u"only partly formatted"_s, true);
    QCOMPARE(partly.writes, writes);
    // Nothing to remove: no reset either
    FakeNtag open(u"NTAG215"_s);
    m_reader->tag = [&](const QJsonObject &cmd) { return open.handle(cmd); };
    const Run r = run({u"--json"_s, u"openspool"_s, u"unprotect"_s});
    verifyError(r, cli::Refused, u"not_protected"_s);
    QVERIFY2(!r.err.contains(u"\"tag reset\""_s), qPrintable(r.err));
}

// Stopped half way: two different keys B
void TestCli::openSpoolPasswordStopped_data()
{
    QTest::addColumn<int>("sectors");
    for (int n : {1, 3, 4, 7, 14, 15})
        QTest::addRow("%d sectors", n) << n;
}

void TestCli::openSpoolPasswordStopped()
{
    QFETCH(int, sectors);
    const QStringList write{u"--json"_s, u"openspool"_s, u"write"_s, u"--type"_s, u"PLA"_s,
                            u"--brand"_s, u"Acme"_s, u"--color-hex"_s, u"112233"_s,
                            u"--min-temp"_s, u"190"_s, u"--max-temp"_s, u"220"_s};
    const QStringList typed{u"--password-stdin"_s};
    const QString password = u"5A6B7C8DE1F2\n"_s;
    FakeClassic tag(64);
    m_reader->tag = [&](const QJsonObject &cmd) { return tag.handle(cmd); };
    QCOMPARE(run(write).exit, int(cli::Ok));
    tag.sectorsLeft = sectors;
    verifyError(run(write + typed + QStringList{u"--protect"_s, u"password"_s}, true, password),
                cli::Failed, u"write_failed"_s);
    tag.sectorsLeft = -1;
    const Run r = run(write + typed, true, password);
    QVERIFY2(r.exit == cli::Ok, qPrintable(r.err));
    for (int s = 0; s < 16; ++s)
        QCOMPARE(tag.keyB(s), QByteArray::fromHex("5A6B7C8DE1F2"));
}

// A saved password may be named "stdin"
void TestCli::passwordNamedStdin()
{
    QHash<QString, QByteArray> secrets{{u"ntag-password/stdin"_s, QByteArray::fromHex("112233445566")}};
    cli::setSecretsFactory([&secrets] { return std::make_unique<SharedSecrets>(&secrets); });
    const auto reset = qScopeGuard([] { cli::setSecretsFactory({}); });
    QSettings().setValue(u"ntag/passwordNames"_s, QStringList{u"stdin"_s});
    const auto names = qScopeGuard([] { QSettings().remove(u"ntag"_s); });
    const QStringList write{u"--json"_s, u"openspool"_s, u"write"_s, u"--type"_s, u"PLA"_s,
                            u"--brand"_s, u"Acme"_s, u"--color-hex"_s, u"112233"_s,
                            u"--min-temp"_s, u"190"_s, u"--max-temp"_s, u"220"_s,
                            u"--protect"_s, u"password"_s};
    FakeClassic typed(64);
    m_reader->tag = [&](const QJsonObject &cmd) { return typed.handle(cmd); };
    const Run r = run(write + QStringList{u"--password-stdin"_s}, true, u"5A6B7C8DE1F2\n"_s);
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(typed.keyB(1), QByteArray::fromHex("5A6B7C8DE1F2"));
    QVERIFY(r.err.contains(u"It is not saved: write down all 12 digits."_s));
    FakeClassic saved(64);
    m_reader->tag = [&](const QJsonObject &cmd) { return saved.handle(cmd); };
    QCOMPARE(run(write + QStringList{u"--password"_s, u"stdin"_s}).exit, int(cli::Ok));
    QCOMPARE(saved.keyB(1), QByteArray::fromHex("112233445566"));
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
    verifyKeys(r.json.value(u"result"_s).toObject(), {u"tag"_s, u"steps"_s, u"keeps"_s, u"warnings"_s});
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

// Swapped during the question: the original stays
void TestCli::tagResetCloneSwapped()
{
    FakeClassic clone = bambuCard(), real = bambuCard();
    clone.block0Writable = true;
    storeBambuDump(clone);
    bool swaps = true;
    FakeClassic *tag = &clone;
    m_reader->tag = [&](const QJsonObject &cmd) {
        const QJsonObject reply = tag->handle(cmd);
        // The probe ends the analysis
        if (swaps && cmd.value(u"cmd"_s).toString() == u"mfcwprobe"_s)
            tag = &real;
        return reply;
    };
    const QStringList reset{u"--json"_s, u"tag"_s, u"reset"_s, u"--confirm"_s, u"reset"_s};
    const QByteArray before = real.memory;
    verifyError(run(reset), cli::Refused, u"tag_mismatch"_s);
    QCOMPARE(real.memory, before);
    QCOMPARE(clone.writes + real.writes, 0);
    // The clone itself
    swaps = false;
    tag = &clone;
    QCOMPARE(run(reset).exit, int(cli::Ok));
    QCOMPARE(clone.block(7).left(6), mfc::transportKey());
}

// Source, empty reader, target
void TestCli::tagClone()
{
    FakeClassic from = bambuCard(), to(64);
    to.block0Writable = true;
    int looks = 0; // selects after the source was read
    const auto swap = [&](const QJsonObject &cmd) {
        const bool look = cmd.value(u"cmd"_s).toString() == u"select"_s
                          && cmd.value(u"timeout"_s).toInt() == 300;
        looks += look;
        if (looks == 0 || (look && looks == 1))
            return from.handle(cmd);
        if (look && looks < 6)
            return QJsonObject{{u"status"_s, u"error"_s},
                               {u"code"_s, looks == 2 ? u"several_tags"_s : u"no_tag"_s}, // both at first
                               {u"message"_s, u"no tag"_s}};
        return to.handle(cmd);
    };
    m_reader->tag = swap;
    const QStringList args{u"--json"_s, u"tag"_s, u"clone"_s};
    const QByteArray original = from.memory, blank = to.memory;
    // The target is there before the source leaves
    m_reader->tag = [&](const QJsonObject &cmd) {
        const bool look = cmd.value(u"cmd"_s).toString() == u"select"_s
                          && cmd.value(u"timeout"_s).toInt() == 300;
        looks += look;
        if (look && looks == 2)
            return QJsonObject{{u"status"_s, u"error"_s}, {u"code"_s, u"several_tags"_s}};
        return looks < 2 ? from.handle(cmd) : to.handle(cmd);
    };
    verifyError(run(args), cli::Refused, u"declined"_s);
    QCOMPARE(looks, 3);
    looks = 0;
    m_reader->tag = swap;
    Run r = run(args);
    verifyError(r, cli::Refused, u"declined"_s);
    QVERIFY(r.json.value(u"message"_s).toString().contains(u"--confirm tag-clone"_s));
    QCOMPARE(to.memory, blank);
    QCOMPARE(looks, 6);
    QVERIFY2(r.err.contains(u"swap the tags"_s) && !r.err.contains(u"Reader error"_s), qPrintable(r.err));
    looks = 0;
    r = run(args + QStringList{u"--confirm"_s, u"tag-clone"_s, u"--source-uid"_s, u"c0:ff:ee:01"_s, u"--uid"_s,
                               u"3A1C6DAE"_s});
    QVERIFY2(r.exit == cli::Ok, qPrintable(r.out + r.err));
    QJsonObject res = r.json.value(u"result"_s).toObject();
    verifyKeys(res, {u"source"_s, u"tag"_s, u"method"_s, u"uid_cloned"_s, u"written"_s, u"verified"_s, u"notes"_s});
    verifyTag(res.value(u"source"_s), u"C0FFEE01"_s, u"classic"_s, u"MIFARE_1K"_s);
    verifyTag(res.value(u"tag"_s), u"3A1C6DAE"_s, u"classic"_s, u"MIFARE_1K"_s);
    QCOMPARE(res.value(u"method"_s).toString(), u"cuid"_s);
    QVERIFY(res.value(u"uid_cloned"_s).toBool() && res.value(u"written"_s).toBool()
            && res.value(u"verified"_s).toBool());
    QCOMPARE(from.memory, original);
    QCOMPARE(to.uid, u"C0FFEE01"_s);
    QCOMPARE(to.block(1), from.block(1));
    // The same again: nothing to write, no question
    looks = 0;
    const int writes = to.writes;
    r = run(args);
    QCOMPARE(r.exit, int(cli::Ok));
    res = r.json.value(u"result"_s).toObject();
    QVERIFY(!res.value(u"written"_s).toBool() && res.value(u"verified"_s).toBool());
    QCOMPARE(to.writes, writes);
    looks = 0;
    r = run({u"tag"_s, u"clone"_s});
    QVERIFY2(r.out.contains(u"nothing written"_s), qPrintable(r.out));
    // Reader restarts between two looks: it goes on
    FakeClassic fresh(64);
    fresh.block0Writable = true;
    looks = 0;
    m_reader->tag = [&](const QJsonObject &cmd) {
        const bool look = cmd.value(u"cmd"_s).toString() == u"select"_s
                          && cmd.value(u"timeout"_s).toInt() == 300;
        looks += look;
        if (look && looks == 2) {
            m_reader->restartAt = 1;
            return QJsonObject{{u"status"_s, u"error"_s}, {u"code"_s, u"no_tag"_s}, {u"message"_s, u"no tag"_s}};
        }
        return looks < 2 ? from.handle(cmd) : fresh.handle(cmd);
    };
    m_reader->subscribeDelayMs = 60; // still greeting at the next look
    r = run(args + QStringList{u"--confirm"_s, u"tag-clone"_s});
    m_reader->subscribeDelayMs = 0;
    QVERIFY2(r.exit == cli::Ok, qPrintable(r.out + r.err));
    QVERIFY(r.json.value(u"result"_s).toObject().value(u"written"_s).toBool());
    QCOMPARE(fresh.block(1), from.block(1));
    QVERIFY(looks >= 3);
}

void TestCli::tagCloneSourceMissed_data()
{
    // s source, - none, l lost, t target
    QTest::addColumn<QString>("order");
    QTest::addColumn<bool>("sameUid");
    QTest::addColumn<bool>("cloned");
    QTest::newRow("swap, same UID") << u"s---t"_s << true << true;
    QTest::newRow("swap, other UID") << u"s-t"_s << false << true;
    QTest::newRow("no gap, other UID") << u"st"_s << false << true;
    QTest::newRow("missed, then a swap, same UID") << u"s-s--s---t"_s << true << true;
    QTest::newRow("missed, then a swap, other UID") << u"s-s--st"_s << false << true;
    QTest::newRow("lifted while identified, same UID") << u"sl--t"_s << true << true;
    QTest::newRow("lifted while identified, other UID") << u"slt"_s << false << true;
    QTest::newRow("missed, never taken away") << u"-s--s-s"_s << true << false;
}

// A badly placed source is not the target
void TestCli::tagCloneSourceMissed()
{
    QFETCH(QString, order);
    QFETCH(bool, sameUid);
    QFETCH(bool, cloned);
    FakeClassic from = bambuCard(), to(64);
    to.block0Writable = true;
    if (sameUid)
        to.uid = from.uid;
    const QByteArray original = from.memory;
    qsizetype looks = 0;
    m_reader->tag = [&](const QJsonObject &cmd) {
        looks += cmd.value(u"cmd"_s).toString() == u"select"_s && cmd.value(u"timeout"_s).toInt() == 300;
        const QChar on = looks == 0 ? u's' : order.at(std::min(looks, order.size()) - 1);
        if (on == u'-' || on == u'l')
            return QJsonObject{{u"status"_s, u"error"_s}, {u"code"_s, on == u'l' ? u"tag_lost"_s : u"no_tag"_s}, {u"message"_s, u"no tag"_s}};
        return on == u's' ? from.handle(cmd) : to.handle(cmd);
    };
    const Run r = run({u"--json"_s, u"--confirm"_s, u"tag-clone"_s, u"--wait"_s, cloned ? u"5000"_s : u"400"_s,
                       u"tag"_s, u"clone"_s});
    QCOMPARE(from.memory, original);
    if (!cloned) {
        verifyError(r, cli::Failed, u"no_tag"_s);
        QVERIFY2(r.json.value(u"message"_s).toString().contains(u"still on the reader"_s), qPrintable(r.out));
        QCOMPARE(to.writes, 0);
        return;
    }
    QVERIFY2(r.exit == int(cli::Ok), qPrintable(r.out + r.err));
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"written"_s), QJsonValue(true));
    QCOMPARE(looks, order.size());
    QCOMPARE(to.block(1), from.block(1));
}

void TestCli::tagCloneMethods_data()
{
    QTest::addColumn<QString>("method");
    QTest::addColumn<QString>("question");
    QTest::newRow("NTAG") << u"memory"_s << u"tag-clone"_s;
    QTest::newRow("Gen 1") << u"gen1"_s << u"tag-clone"_s;
    QTest::newRow("Gen 4") << u"gen4"_s << u"tag-clone"_s;
    QTest::newRow("FUID") << u"fuid"_s << u"magic-fuid"_s;
}

// Each value of "method"
void TestCli::tagCloneMethods()
{
    QFETCH(QString, method);
    QFETCH(QString, question);
    const bool ntag = method == u"memory"_s;
    FakeClassic from = bambuCard(), to(64);
    to.gen1a = method == u"gen1"_s;
    to.gen4 = method == u"gen4"_s;
    to.block0Writable = method == u"fuid"_s;
    if (to.block0Writable)
        to.extraMagic << method;
    FakeNtag fromNtag(u"NTAG213"_s), toNtag(u"NTAG213"_s);
    fromNtag.data.replace(0, 21, QByteArray::fromHex("0312D1010E5402656E68656C6C6F20776F726C64FE"));
    toNtag.uid = u"04B1C2D3E4F506"_s;
    int looks = 0;
    m_reader->tag = [&](const QJsonObject &cmd) {
        looks += cmd.value(u"cmd"_s).toString() == u"select"_s && cmd.value(u"timeout"_s).toInt() == 300;
        if (ntag)
            return looks == 0 ? fromNtag.handle(cmd) : toNtag.handle(cmd);
        return looks == 0 ? from.handle(cmd) : to.handle(cmd);
    };
    const Run r = run({u"--json"_s, u"tag"_s, u"clone"_s, u"--confirm"_s, question});
    QVERIFY2(r.exit == int(cli::Ok), qPrintable(r.out + r.err));
    const QJsonObject res = r.json.value(u"result"_s).toObject();
    QCOMPARE(res.value(u"method"_s).toString(), method);
    QCOMPARE(res.value(u"uid_cloned"_s), QJsonValue(!ntag));
    QCOMPARE(res.value(u"verified"_s), QJsonValue(true));
    QCOMPARE(to.uid, ntag ? u"3A1C6DAE"_s : u"C0FFEE01"_s);
    QCOMPARE(toNtag.data == fromNtag.data, ntag);
}

void TestCli::tagCloneStops_data()
{
    QTest::addColumn<int>("kind");
    QTest::addColumn<QStringList>("args");
    QTest::addColumn<int>("exit");
    QTest::addColumn<QString>("code");
    QTest::newRow("invalid source UID") << 0 << QStringList{u"--source-uid"_s, u"12"_s} << int(cli::Usage)
                                        << u"invalid_argument"_s;
    QTest::newRow("other source") << 0 << QStringList{u"--source-uid"_s, u"01020304"_s} << int(cli::Refused)
                                  << u"tag_mismatch"_s;
    QTest::newRow("other target") << 0 << QStringList{u"--uid"_s, u"01020304"_s} << int(cli::Refused)
                                  << u"tag_mismatch"_s;
    QTest::newRow("no source") << 1 << QStringList{} << int(cli::Failed) << u"no_tag"_s;
    QTest::newRow("source stays") << 2 << QStringList{u"--wait"_s, u"400"_s} << int(cli::Failed) << u"no_tag"_s;
    QTest::newRow("no target") << 3 << QStringList{u"--wait"_s, u"400"_s} << int(cli::Failed) << u"no_tag"_s;
    QTest::newRow("both tags") << 7 << QStringList{u"--wait"_s, u"400"_s} << int(cli::Failed) << u"several_tags"_s;
    QTest::newRow("source not readable") << 4 << QStringList{} << int(cli::Refused) << u"not_possible"_s;
    QTest::newRow("target not writable") << 5 << QStringList{} << int(cli::Refused) << u"refused"_s;
    QTest::newRow("no answer") << 6 << QStringList{} << int(cli::ReaderProblem) << u"no_answer"_s;
    QTest::newRow("restart while looking") << 8 << QStringList{} << int(cli::ReaderProblem) << u"no_answer"_s;
}
void TestCli::tagCloneStops()
{
    QFETCH(int, kind);
    QFETCH(QStringList, args);
    QFETCH(int, exit);
    QFETCH(QString, code);
    FakeClassic from(64), to(64);
    from.memory.replace(16, 16, QByteArray(16, 'x'));
    to.uid = u"A1B2C3D4"_s;
    const QByteArray ff = mfc::transportKey();
    if (kind == 4)
        from.setTrailer(2, QByteArray::fromHex("010203040506"), QByteArray::fromHex("FF0780"), 0x69, ff);
    if (kind == 5)
        to.setTrailer(0, QByteArray::fromHex("010203040506"), QByteArray::fromHex("FF0780"), 0x69, ff);
    const QByteArray before = to.memory;
    const QJsonObject none{{u"status"_s, u"error"_s}, {u"code"_s, u"no_tag"_s}, {u"message"_s, u"no tag"_s}};
    int looks = 0;
    m_reader->tag = [&](const QJsonObject &cmd) {
        const bool look = cmd.value(u"cmd"_s).toString() == u"select"_s
                          && cmd.value(u"timeout"_s).toInt() == 300;
        looks += look;
        if (kind == 1)
            return none;
        if (looks == 0 || kind == 2)
            return from.handle(cmd);
        if (kind == 6)
            m_reader->silent = true;
        if (kind == 8 && look)
            m_reader->restartAt = 2;
        if (kind == 7)
            return QJsonObject{{u"status"_s, u"error"_s}, {u"code"_s, u"several_tags"_s}, {u"message"_s, u"two"_s}};
        return (look && looks < 2) || kind == 3 ? none : to.handle(cmd);
    };
    QStringList all{u"--json"_s, u"--confirm"_s, u"tag-clone"_s, u"--reply-timeout"_s, u"200"_s};
    if (!args.contains(u"--wait"_s))
        all << u"--wait"_s << u"1000"_s;
    const Run r = run(all + QStringList{u"tag"_s, u"clone"_s} + args);
    verifyError(r, exit, code);
    QCOMPARE(from.writes + to.writes, 0);
    QCOMPARE(to.memory, before);
    const QString message = r.json.value(u"message"_s).toString();
    if (kind == 2)
        QVERIFY2(message.contains(u"still on the reader"_s), qPrintable(message));
    if (kind == 7) { // also without --json, once
        all.removeAll(u"--json"_s);
        looks = 0;
        const Run plain = run(all + QStringList{u"tag"_s, u"clone"_s} + args);
        QCOMPARE(plain.exit, exit);
        QCOMPARE(plain.err.count(u"Several tags on the reader. Leave only one."_s), 1);
    }
    if (kind == 3)
        QVERIFY2(message.contains(u"No target tag"_s), qPrintable(message));
    if (kind == 5)
        QVERIFY2(message.contains(u"Sector 0: no known key fits."_s), qPrintable(message));
    else
        QVERIFY2(kind == 0 || !r.err.contains(u"before writing"_s), qPrintable(r.err));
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
        // After block 0 the card has its UID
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
    verifyKeys(res, {u"dump_uid"_s, u"tag"_s, u"method"_s, u"verified"_s, u"ams"_s});
    QCOMPARE(res.value(u"method"_s).toString(), u"cuid"_s);
    QCOMPARE(res.value(u"verified"_s).toBool(), true);
    QCOMPARE(res.value(u"ams"_s).toString(), u"writable"_s);
    verifyTag(res.value(u"tag"_s), u"11223344"_s, u"classic"_s, u"MIFARE_1K"_s);
    QCOMPARE(card.uid, u"C0FFEE01"_s);
    QCOMPARE(card.block(1), dumpTag.block(1));
    // A blank FUID tag: its own question, final
    FakeClassic once(64);
    once.block0Writable = true;
    once.extraMagic << u"fuid"_s;
    m_reader->tag = [&](const QJsonObject &cmd) {
        const QJsonObject reply = once.handle(cmd);
        once.uid = QString::fromLatin1(once.memory.left(4).toHex().toUpper());
        return reply;
    };
    r = run(args);
    verifyError(r, cli::Refused, u"declined"_s);
    QVERIFY(r.json.value(u"message"_s).toString().contains(u"--confirm magic-fuid"_s));
    QCOMPARE(once.block(1), QByteArray(16, '\0'));
    // The answer to another question does not count
    verifyError(run(args + QStringList{u"--confirm"_s, u"magic-cuid"_s}), cli::Refused, u"declined"_s);
    QCOMPARE(once.block(1), QByteArray(16, '\0'));
    r = run(args + QStringList{u"--confirm"_s, u"magic-fuid"_s});
    QVERIFY2(r.exit == int(cli::Ok), qPrintable(r.out + r.err));
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"method"_s).toString(), u"fuid"_s);
    QCOMPARE(once.uid, u"C0FFEE01"_s);
    QCOMPARE(once.block(1), dumpTag.block(1));
}

void TestCli::bambuCloneUfuid()
{
    const FakeClassic dumpTag = bambuCard();
    storeBambuDump(dumpTag);
    FakeClassic card(64);
    card.gen1a = true;
    card.extraMagic = {u"uscuid"_s};
    m_reader->tag = [&](const QJsonObject &cmd) {
        // Sealed: an ordinary tag from now on
        if (cmd.value(u"cmd"_s).toString() == u"raw"_s
            && cmd.value(u"data"_s).toString() == u"85000000000000000000000000000008"_s) {
            card.gen1a = false;
            card.extraMagic.clear();
        }
        return card.handle(cmd);
    };
    const Run r = run({u"--json"_s, u"bambu"_s, u"clone"_s, u"--dump"_s, u"C0FFEE01"_s, u"--confirm"_s,
                       u"magic-ufuid"_s});
    QVERIFY2(r.exit == int(cli::Ok), qPrintable(r.out + r.err));
    QCOMPARE(r.json[u"result"_s][u"method"_s].toString(), u"ufuid"_s);
    QCOMPARE(r.json[u"result"_s][u"ams"_s].toString(), u"safe"_s);
    QCOMPARE(card.uid, u"C0FFEE01"_s);
    QCOMPARE(card.block(1), dumpTag.block(1));
}

void TestCli::bambuCloneAms_data()
{
    QTest::addColumn<QString>("ams"); // empty: no clone
    QTest::newRow("no answer to the check") << u"no_result"_s;
    QTest::newRow("reader without raw frames") << u"skipped"_s;
    QTest::newRow("reader without magic probes") << QString();
}

// "safe", "writable" and "not_checked" are elsewhere
void TestCli::bambuCloneAms()
{
    QFETCH(QString, ams);
    storeBambuDump(bambuCard());
    FakeClassic card(64);
    card.block0Writable = true;
    card.probesMagic = !ams.isEmpty();
    if (ams == u"skipped"_s)
        m_reader->identity.insert(u"readers"_s, QJsonArray{QJsonObject{{u"chip"_s, u"MFRC522"_s},
                                                                       {u"rf"_s, QJsonArray{u"14a"_s}},
                                                                       {u"raw"_s, QJsonArray{u"crc"_s}}}});
    m_reader->tag = [&](const QJsonObject &cmd) {
        card.probeLost = ams == u"no_result"_s && card.writes > 0;
        return card.handle(cmd);
    };
    const Run r = run({u"--json"_s, u"bambu"_s, u"clone"_s, u"--dump"_s, u"C0FFEE01"_s, u"--confirm"_s,
                       u"magic-cuid"_s});
    if (ams.isEmpty()) {
        verifyError(r, cli::ReaderProblem, u"not_supported"_s);
        QCOMPARE(card.writes, 0);
        return;
    }
    QVERIFY2(r.exit == int(cli::Ok), qPrintable(r.out + r.err));
    QCOMPARE(r.json[u"result"_s][u"verified"_s], QJsonValue(true));
    QCOMPARE(r.json[u"result"_s][u"ams"_s].toString(), ams);
}

// Another random dump: a stopped clone keeps its
void TestCli::bambuCloneFinishes()
{
    const auto store = [this](const QByteArray &uid) {
        FakeClassic tag = bambuCard();
        const QByteArray id = QByteArray::fromHex(uid);
        tag.uid = QString::fromLatin1(uid);
        tag.memory.replace(0, 5, id + char(id[0] ^ id[1] ^ id[2] ^ id[3]));
        tag.memory.replace(16, 80, QByteArray(80, '\0'));
        tag.memory.replace(16, 6, "A00-K0");
        tag.memory.replace(32, 3, "PLA");
        tag.memory.replace(64, 9, "PLA Basic");
        tag.memory.replace(80, 4, QByteArray::fromHex("000000FF"));
        const QList<QByteArray> a = BambuDump::deriveKeysA(id);
        for (int s = 0; s < 16; ++s) // key B unread, it comes from the UID
            tag.setTrailer(s, a.at(s), QByteArray::fromHex("878787"), 0x69, QByteArray(6, '\0'));
        BambuDump dump{tag.uid, tag.memory};
        dump.addDerivedKeys();
        tag.memory = dump.data;
        BambuDumpStore scans(QString(), m_dir.filePath(u"scans"_s));
        if (!scans.saveScan(dump))
            qFatal("scan not saved");
        QFile::remove(m_dir.filePath(u"scans/index.json"_s)); // own scans need none
        return tag;
    };
    for (int i = 0; i < 8; ++i)
        store("5566778" + QByteArray::number(i));
    const FakeClassic mine = store("11223344");
    FakeClassic card(64);
    card.uid = mine.uid;
    card.memory.replace(0, 64, mine.memory.left(64)); // stopped after sector 0
    m_reader->tag = [&](const QJsonObject &cmd) { return card.handle(cmd); };
    BambuDumpStore dumps;
    dumps.load();
    const QString material = dumps.materials().value(0);
    QCOMPARE(dumps.uids(material, dumps.variants(material).value(0)).size(), 9);
    const QStringList color{u"--material"_s, material, u"--variant"_s, dumps.variants(material).value(0)};
    const Run r = run(QStringList{u"--json"_s, u"bambu"_s, u"clone"_s} + color);
    QVERIFY2(r.exit == int(cli::Ok), qPrintable(r.err));
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"dump_uid"_s).toString(), u"11223344"_s);
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"method"_s).toString(), u"fuid"_s);
    QCOMPARE(card.memory, mine.memory);
    // Chosen by UID: only this one
    card.memory.replace(64, 1024 - 64, FakeClassic(64).memory.mid(64));
    const QByteArray half = card.memory;
    verifyError(run({u"--json"_s, u"bambu"_s, u"clone"_s, u"--dump"_s, u"55667781"_s}), cli::Refused, u"refused"_s);
    QCOMPARE(card.memory, half);
}

void TestCli::bambuCloneStops_data()
{
    QTest::addColumn<int>("goodWrites");
    QTest::addColumn<QString>("reader");
    QTest::addColumn<QString>("code");
    for (const char *reader : {"no_tag", "tag_mismatch"}) {
        const QString r = QString::fromLatin1(reader);
        QTest::addRow("%s at once", reader) << 0 << r << r;
        QTest::addRow("%s later", reader) << 1 << r << u"write_failed"_s;
    }
    QTest::newRow("tag_lost at once") << 0 << u"tag_lost"_s << u"write_failed"_s;
}

void TestCli::bambuCloneStops()
{
    QFETCH(int, goodWrites);
    QFETCH(QString, reader);
    QFETCH(QString, code);
    storeBambuDump(bambuCard());
    FakeClassic card(64);
    card.block0Writable = true;
    const QByteArray before = card.memory;
    int writes = 0;
    m_reader->tag = [&](const QJsonObject &cmd) -> QJsonObject {
        if (cmd.value(u"cmd"_s).toString() == u"mfcwrite"_s && ++writes > goodWrites)
            return {{u"status"_s, u"error"_s}, {u"code"_s, reader}, {u"message"_s, reader}};
        return card.handle(cmd);
    };
    const Run r = run({u"--json"_s, u"bambu"_s, u"clone"_s, u"--dump"_s, u"C0FFEE01"_s,
                       u"--confirm"_s, u"magic-cuid"_s});
    verifyError(r, code == u"tag_mismatch"_s ? cli::Refused : cli::Failed, code);
    QCOMPARE(card.memory != before, goodWrites > 0);
    // Block 0 may be written: no UID named
    QCOMPARE(r.err.contains(u"Hint: \"tag reset\" shows what is on the tag and resets it where possible."_s),
             code == u"write_failed"_s);
    QVERIFY(!r.err.contains(u"shows what is on tag "_s));
}

// Sealing and a stopped reset: own codes
void TestCli::bambuCloneSealFails_data()
{
    QTest::addColumn<bool>("refused");
    QTest::addColumn<QString>("code");
    QTest::newRow("seal refused") << true << u"seal_failed"_s;
    QTest::newRow("still a UFUID tag") << false << u"seal_unconfirmed"_s;
}

void TestCli::bambuCloneSealFails()
{
    QFETCH(bool, refused);
    QFETCH(QString, code);
    storeBambuDump(bambuCard());
    FakeClassic card(64);
    card.gen1a = true;
    card.extraMagic = {u"uscuid"_s};
    m_reader->tag = [&](const QJsonObject &cmd) -> QJsonObject {
        const QString data = cmd.value(u"data"_s).toString();
        const bool raw = cmd.value(u"cmd"_s).toString() == u"raw"_s;
        if (raw && data == u"E100"_s && refused)
            return {{u"status"_s, u"error"_s}, {u"code"_s, u"tag_lost"_s}, {u"message"_s, u"tag_lost"_s}};
        // Answered, but the tag stays as it is
        if (raw && (data == u"E100"_s || data.startsWith(u"85"_s)))
            return {{u"status"_s, u"ok"_s}, {u"data"_s, u"0A"_s}};
        const QJsonObject reply = card.handle(cmd);
        card.uid = QString::fromLatin1(card.memory.left(4).toHex().toUpper());
        return reply;
    };
    const Run r = run({u"--json"_s, u"bambu"_s, u"clone"_s, u"--dump"_s, u"C0FFEE01"_s,
                       u"--confirm"_s, u"magic-ufuid"_s});
    verifyError(r, cli::Failed, code);
}

void TestCli::tagResetStops()
{
    FakeClassic clone = bambuCard();
    clone.block0Writable = true;
    storeBambuDump(clone);
    int writes = 0;
    m_reader->tag = [&](const QJsonObject &cmd) -> QJsonObject {
        if (cmd.value(u"cmd"_s).toString() == u"mfcwrite"_s && ++writes > 1)
            return {{u"status"_s, u"error"_s}, {u"code"_s, u"tag_lost"_s}, {u"message"_s, u"tag_lost"_s}};
        return clone.handle(cmd);
    };
    verifyError(run({u"--json"_s, u"tag"_s, u"reset"_s, u"--confirm"_s, u"reset"_s}), cli::Failed, u"reset_failed"_s);
}

void TestCli::bambuCloneArguments()
{
    verifyError(run({u"--json"_s, u"bambu"_s, u"clone"_s}), cli::Usage, u"missing_argument"_s);
    verifyError(run({u"--json"_s, u"bambu"_s, u"clone"_s, u"--material"_s, u"PLA"_s}), cli::Usage,
                u"missing_argument"_s);
    verifyError(run({u"--json"_s, u"bambu"_s, u"clone"_s, u"--dump"_s, u"DEADBEEF"_s}), cli::Failed,
                u"not_found"_s);
    for (const QString &bad : {u"/tmp/x"_s, u"../x"_s, u"zz"_s, u""_s})
        verifyError(run({u"--json"_s, u"bambu"_s, u"clone"_s, u"--dump"_s, bad}), cli::Usage,
                    u"invalid_argument"_s);
    verifyError(run({u"--json"_s, u"bambu"_s, u"clone"_s, u"--material"_s, u"PLA"_s, u"--variant"_s,
                     u"Nothing / Here"_s}),
                cli::Failed, u"not_found"_s);
    QVERIFY(m_reader->commands.isEmpty()); // found before connecting
}

// Block 0 sets SAK/ATQA on many Gen 2
void TestCli::bambuCloneDumpBlock0()
{
    FakeClassic dumpTag = bambuCard();
    dumpTag.memory.replace(5, 3, QByteArray::fromHex("004400"));
    storeBambuDump(dumpTag);
    FakeClassic card(64);
    card.block0Writable = true;
    m_reader->identity = object(Fw32);
    m_reader->tag = [&](const QJsonObject &cmd) { return card.handle(cmd); };
    const Run r = run({u"--json"_s, u"bambu"_s, u"clone"_s, u"--dump"_s, u"C0FFEE01"_s, u"--confirm"_s,
                       u"magic-cuid"_s});
    verifyError(r, cli::Usage, u"invalid_argument"_s);
    QVERIFY(r.json.value(u"message"_s).toString().contains(u"SAK 00, ATQA 0044"_s));
    QCOMPARE(card.writes, 0);
    QVERIFY(m_reader->commands.isEmpty() || !m_reader->commands.contains(u"mfcwrite"_s));
}

// Reading back would fail: nothing is written
void TestCli::bambuCloneForeignKeys()
{
    FakeClassic dumpTag = bambuCard();
    dumpTag.setTrailer(5, QByteArray::fromHex("112233445566"), QByteArray::fromHex("878787"), 0x69, QByteArray(6, char(0xB5)));
    storeBambuDump(dumpTag);
    FakeClassic card(64);
    card.block0Writable = true;
    m_reader->identity = object(Fw32);
    m_reader->tag = [&](const QJsonObject &cmd) { return card.handle(cmd); };
    const Run r = run({u"--json"_s, u"bambu"_s, u"clone"_s, u"--dump"_s, u"C0FFEE01"_s, u"--confirm"_s, u"magic-cuid"_s});
    verifyError(r, cli::Usage, u"invalid_argument"_s);
    QVERIFY(r.json.value(u"message"_s).toString().contains(u"do not belong to its UID"_s));
    QCOMPARE(card.writes, 0);
    QVERIFY(!m_reader->commands.contains(u"mfcwrite"_s));
}

// Rewritable, but its data goes
void TestCli::bambuCloneGen4Filled()
{
    const FakeClassic dumpTag = bambuCard();
    storeBambuDump(dumpTag);
    FakeClassic card(64);
    card.gen4 = true;
    m_reader->identity = object(Fw32);
    m_reader->tag = [&](const QJsonObject &cmd) { return card.handle(cmd); };
    const QStringList clone{u"--json"_s, u"bambu"_s, u"clone"_s, u"--dump"_s, u"C0FFEE01"_s};
    card.memory.replace(16, 4, "data");
    const QByteArray before = card.memory;
    Run r = run(clone);
    verifyError(r, cli::Refused, u"declined"_s);
    QVERIFY(r.json.value(u"message"_s).toString().contains(u"--confirm magic-overwrite"_s));
    QCOMPARE(card.memory, before);
    r = run(clone + QStringList{u"--confirm"_s, u"magic-overwrite"_s});
    QVERIFY2(r.exit == int(cli::Ok), qPrintable(r.out + r.err));
    QCOMPARE(card.memory.left(16), dumpTag.memory.left(16));
    // Blank: no question
    card = FakeClassic(64);
    card.gen4 = true;
    r = run(clone);
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"method"_s).toString(), u"gen4"_s);
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"ams"_s).toString(), u"safe"_s);
}

void TestCli::spoolmanCheck()
{
    FakeSpoolman server;
    server.reply(200, SpoolmanInfo);
    Run r = run({u"--json"_s, u"spoolman"_s, u"check"_s, u"--server"_s, server.url()}, false);
    QCOMPARE(r.exit, int(cli::Ok));
    QJsonObject res = r.json.value(u"result"_s).toObject();
    verifyKeys(res, {u"server"_s, u"version"_s, u"tags_supported"_s, u"minimum_version"_s});
    QCOMPARE(res.value(u"version"_s).toString(), u"0.27.1"_s);
    QCOMPARE(res.value(u"tags_supported"_s).toBool(), true);
    QCOMPARE(server.lines(), QByteArrayList{"GET /api/v1/info"_ba});
    // Old server: connected, no tag links
    server.reply(200, R"({"version":"0.26.1"})"_ba);
    r = run({u"--json"_s, u"spoolman"_s, u"check"_s, u"--server"_s, server.url()}, false);
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"tags_supported"_s).toBool(), false);
    QVERIFY(r.err.contains(u"needs Spoolman 0.27.0"_s));
    // Server error and closed port
    server.reply(500, R"({"message":"broken"})"_ba);
    verifyError(run({u"--json"_s, u"spoolman"_s, u"check"_s, u"--server"_s, server.url()}, false),
                cli::Failed, u"http"_s);
    verifyError(run({u"--json"_s, u"spoolman"_s, u"check"_s, u"--server"_s,
                     u"http://127.0.0.1:1"_s}, false),
                cli::Failed, u"network"_s);
}

void TestCli::spoolmanSpools()
{
    FakeSpoolman server;
    server.reply(200, SpoolmanSpools);
    Run r = run({u"--json"_s, u"spoolman"_s, u"list"_s, u"--server"_s, server.url(),
                 u"--archived"_s}, false);
    QCOMPARE(r.exit, int(cli::Ok));
    const QJsonArray spools = r.json.value(u"result"_s).toObject().value(u"spools"_s).toArray();
    QCOMPARE(spools.size(), 2);
    const QJsonObject first = spools.at(0).toObject();
    verifyKeys(first, {u"id"_s, u"filament"_s, u"remaining_weight"_s, u"archived"_s, u"tags"_s});
    QCOMPARE(first.value(u"filament"_s).toObject(),
             (QJsonObject{{u"id"_s, 2}, {u"name"_s, u"Test PLA"_s}, {u"vendor"_s, u"Vendor A"_s},
                          {u"material"_s, u"PLA"_s}, {u"color_hex"_s, u"FF8800"_s}}));
    // Not set: null
    QCOMPARE(spools.at(1).toObject().value(u"filament"_s).toObject(),
             (QJsonObject{{u"id"_s, 3}, {u"name"_s, u"Test Silk"_s}, {u"vendor"_s, QJsonValue()},
                          {u"material"_s, QJsonValue()}, {u"color_hex"_s, QJsonValue()}}));
    QCOMPARE(first.value(u"id"_s).toInt(), 5);
    QCOMPARE(first.value(u"remaining_weight"_s).toDouble(), 742.5);
    QCOMPARE(first.value(u"tags"_s).toArray(), QJsonArray{u"04A1B2C3D4E5F6"_s});
    QVERIFY(spools.at(1).toObject().value(u"remaining_weight"_s).isNull());
    QCOMPARE(spools.at(1).toObject().value(u"archived"_s).toBool(), true);
    QCOMPARE(server.lines(), QByteArrayList{"GET /api/v1/spool?allow_archived=true"_ba});
    // Text: one tab-separated line per spool
    server.reply(200, SpoolmanSpools);
    r = run({u"spoolman"_s, u"list"_s, u"--server"_s, server.url()}, false);
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(r.out.section(u'\n', 0, 0),
             u"5\tVendor A - Test PLA\tPLA\tFF8800\t743 g\t04A1B2C3D4E5F6"_s);
    QCOMPARE(server.lines().last(), "GET /api/v1/spool"_ba);
    server.reply(200, "[]"_ba);
    QCOMPARE(run({u"spoolman"_s, u"list"_s, u"--server"_s, server.url()}, false).out,
             u"No spools.\n"_s);
}

void TestCli::spoolmanLinkMove()
{
    FakeSpoolman server;
    const QStringList base{u"--json"_s, u"spoolman"_s, u"link"_s, u"--server"_s, server.url(),
                           u"--uid"_s, u"04:a1:b2:c3:d4:e5:f6"_s};
    server.reply(200, SpoolmanInfo);
    server.reply(201, R"({"uid":"04A1B2C3D4E5F6"})"_ba);
    Run r = run(base + QStringList{u"--spool"_s, u"6"_s}, false);
    QCOMPARE(r.exit, int(cli::Ok));
    QJsonObject res = r.json.value(u"result"_s).toObject();
    verifyKeys(res, {u"uid"_s, u"spool_id"_s, u"moved_from"_s});
    QCOMPARE(res.value(u"uid"_s).toString(), u"04A1B2C3D4E5F6"_s);
    QCOMPARE(res.value(u"spool_id"_s).toInt(), 6);
    QVERIFY(res.value(u"moved_from"_s).isNull());
    QCOMPARE(server.requests.last().body, R"({"uid":"04A1B2C3D4E5F6"})"_ba);
    // Held by spool 5: not moved without --confirm
    server.requests.clear();
    server.reply(200, SpoolmanInfo);
    server.reply(409, R"({"message":"m","spool_id":5,"filament_id":null})"_ba);
    server.reply(200, SpoolmanSpools);
    r = run(base + QStringList{u"--spool"_s, u"6"_s}, false);
    verifyError(r, cli::Refused, u"declined"_s);
    QVERIFY(r.json.value(u"message"_s).toString().contains(u"--confirm spoolman-move"_s));
    QVERIFY(r.err.contains(u"is linked to spool 5 (Vendor A Test PLA)"_s));
    const QByteArray query = "?tag=04A1B2C3D4E5F6"_ba;
    QCOMPARE(server.lines(), (QByteArrayList{"GET /api/v1/info"_ba, "POST /api/v1/spool/6/tag"_ba,
                                             "GET /api/v1/spool"_ba + query + "&allow_archived=true"_ba}));
    // Confirmed: unlink there, link here
    server.requests.clear();
    server.reply(200, SpoolmanInfo);
    server.reply(409, R"({"message":"m","spool_id":null,"filament_id":7})"_ba);
    server.reply(200, "[]"_ba);
    server.reply(200, SpoolmanInfo);
    server.reply(204);
    server.reply(201, R"({"uid":"04A1B2C3D4E5F6"})"_ba);
    r = run(base + QStringList{u"--spool"_s, u"6"_s, u"--confirm"_s, u"spoolman-move"_s}, false);
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"moved_from"_s).toObject(),
             (QJsonObject{{u"filament_id"_s, 7}}));
    QCOMPARE(server.lines(), (QByteArrayList{"GET /api/v1/info"_ba, "POST /api/v1/spool/6/tag"_ba,
                                             "GET /api/v1/filament"_ba + query, "GET /api/v1/info"_ba,
                                             "DELETE /api/v1/filament/7/tag/04A1B2C3D4E5F6"_ba,
                                             "POST /api/v1/spool/6/tag"_ba}));
    QVERIFY(r.err.contains(u"Tag 04A1B2C3D4E5F6 linked to spool 6."_s));
    // Old server: nothing sent after the version
    server.requests.clear();
    server.reply(200, R"({"version":"0.26.1"})"_ba);
    verifyError(run(base + QStringList{u"--spool"_s, u"6"_s}, false), cli::Failed, u"too_old"_s);
    QCOMPARE(server.lines(), QByteArrayList{"GET /api/v1/info"_ba});
    // Unknown spool
    server.requests.clear();
    server.reply(200, SpoolmanInfo);
    server.reply(404, R"({"message":"No spool with ID 99 found."})"_ba);
    server.reply(200, SpoolmanSpools);
    verifyError(run(base + QStringList{u"--spool"_s, u"99"_s}, false), cli::Failed, u"not_found"_s);
    QCOMPARE(server.lines(), (QByteArrayList{"GET /api/v1/info"_ba, "POST /api/v1/spool/99/tag"_ba,
                                             "GET /api/v1/spool?allow_archived=true"_ba}));
    // Another server at this address
    server.reply(404);
    server.reply(404);
    verifyError(run(base + QStringList{u"--spool"_s, u"6"_s}, false), cli::Failed, u"http"_s);
    // The spool is there, its link not
    server.reply(200, SpoolmanInfo);
    server.reply(404);
    server.reply(200, SpoolmanSpools);
    verifyError(run(base + QStringList{u"--spool"_s, u"5"_s}, false), cli::Failed, u"http"_s);
}

void TestCli::spoolmanLinkFromReader()
{
    FakeClassic tag(64);
    m_reader->tag = [&](const QJsonObject &cmd) { return tag.handle(cmd); };
    FakeSpoolman server;
    server.reply(200, SpoolmanInfo);
    server.reply(201, R"({"uid":"3A1C6DAE"})"_ba);
    const Run r = run({u"--json"_s, u"spoolman"_s, u"link"_s, u"--server"_s, server.url(),
                       u"--spool"_s, u"5"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"uid"_s).toString(), u"3A1C6DAE"_s);
    QCOMPARE(m_reader->commands.count(u"select"_s), 1);
    QCOMPARE(server.requests.last().body, R"({"uid":"3A1C6DAE"})"_ba);
    // No tag on the reader: nothing sent
    m_reader->tag = nullptr;
    server.requests.clear();
    const Run none = run({u"--json"_s, u"spoolman"_s, u"find"_s, u"--server"_s, server.url()});
    verifyError(none, cli::Failed, u"no_tag"_s);
    QVERIFY(server.requests.isEmpty());
    // Without --uid the reader is needed
    verifyError(run({u"--json"_s, u"spoolman"_s, u"find"_s, u"--server"_s, server.url()}, false),
                cli::Usage, u"missing_argument"_s);
}

void TestCli::spoolmanUnlink()
{
    FakeSpoolman server;
    const QStringList base{u"--json"_s, u"spoolman"_s, u"unlink"_s, u"--server"_s, server.url()};
    // Not confirmed: list read, nothing deleted
    server.reply(200, SpoolmanSpools);
    Run r = run(base + QStringList{u"--spool"_s, u"5"_s}, false);
    verifyError(r, cli::Refused, u"declined"_s);
    QVERIFY(r.json.value(u"message"_s).toString().contains(u"--confirm spoolman-unlink"_s));
    QCOMPARE(server.lines(), QByteArrayList{"GET /api/v1/spool?allow_archived=true"_ba});
    server.requests.clear();
    server.reply(200, SpoolmanSpools);
    server.reply(200, SpoolmanInfo);
    server.reply(204);
    r = run(base + QStringList{u"--spool"_s, u"5"_s, u"--confirm"_s, u"spoolman-unlink"_s}, false);
    QCOMPARE(r.exit, int(cli::Ok));
    QJsonObject res = r.json.value(u"result"_s).toObject();
    QCOMPARE(res.value(u"spool_id"_s).toInt(), 5);
    QCOMPARE(res.value(u"unlinked"_s).toArray(), QJsonArray{u"04A1B2C3D4E5F6"_s});
    QCOMPARE(server.lines(), (QByteArrayList{"GET /api/v1/spool?allow_archived=true"_ba,
                                             "GET /api/v1/info"_ba,
                                             "DELETE /api/v1/spool/5/tag/04A1B2C3D4E5F6"_ba}));
    // No tag, unknown spool
    server.requests.clear();
    server.reply(200, SpoolmanSpools);
    verifyError(run(base + QStringList{u"--spool"_s, u"6"_s, u"--confirm"_s, u"spoolman-unlink"_s},
                    false),
                cli::Refused, u"not_linked"_s);
    server.reply(200, SpoolmanSpools);
    verifyError(run(base + QStringList{u"--spool"_s, u"9"_s, u"--confirm"_s, u"spoolman-unlink"_s},
                    false),
                cli::Failed, u"not_found"_s);
    QCOMPARE(server.requests.size(), 2);
}

void TestCli::spoolmanFind()
{
    FakeSpoolman server;
    const QStringList base{u"--json"_s, u"spoolman"_s, u"find"_s, u"--server"_s, server.url(),
                           u"--uid"_s, u"04A1B2C3D4E5F6"_s};
    server.reply(200, SpoolmanInfo);
    server.reply(200, R"([{"id":5,"filament":{"id":2,"name":"Test PLA"},"archived":false,)"
                      R"("tags":[{"uid":"04A1B2C3D4E5F6"}]}])"_ba);
    Run r = run(base, false);
    QCOMPARE(r.exit, int(cli::Ok));
    QJsonObject res = r.json.value(u"result"_s).toObject();
    verifyKeys(res, {u"uid"_s, u"spool"_s, u"filament"_s});
    QCOMPARE(res.value(u"spool"_s).toObject().value(u"id"_s).toInt(), 5);
    QVERIFY(res.value(u"filament"_s).isNull());
    QCOMPARE(server.lines().last(),
             "GET /api/v1/spool?tag=04A1B2C3D4E5F6&allow_archived=true"_ba);
    // Filament holds it
    server.reply(200, SpoolmanInfo);
    server.reply(200, "[]"_ba);
    server.reply(200, SpoolmanInfo);
    server.reply(200, R"([{"id":7,"name":"Test Silk","material":"PLA","vendor":{"name":"Vendor A"},)"
                      R"("tags":[{"uid":"04A1B2C3D4E5F6"}]}])"_ba);
    r = run(base, false);
    QCOMPARE(r.exit, int(cli::Ok));
    res = r.json.value(u"result"_s).toObject();
    QVERIFY(res.value(u"spool"_s).isNull());
    const QJsonObject filament = res.value(u"filament"_s).toObject();
    verifyKeys(filament, {u"id"_s, u"name"_s, u"vendor"_s, u"material"_s, u"color_hex"_s, u"tags"_s});
    QVERIFY(filament.value(u"color_hex"_s).isNull());
    QCOMPARE(filament.value(u"id"_s).toInt(), 7);
    QVERIFY(r.err.contains(u"belongs to filament 7 (Vendor A - Test Silk)"_s));
    // Nothing linked: still a result
    server.reply(200, SpoolmanInfo);
    server.reply(200, "[]"_ba);
    server.reply(200, SpoolmanInfo);
    server.reply(200, "[]"_ba);
    r = run(base, false);
    QCOMPARE(r.exit, int(cli::Ok));
    QVERIFY(r.json.value(u"result"_s).toObject().value(u"spool"_s).isNull());
    QVERIFY(r.json.value(u"result"_s).toObject().value(u"filament"_s).isNull());
}

void TestCli::spoolmanArguments_data()
{
    QTest::addColumn<QStringList>("args");
    QTest::addColumn<QString>("code");
    QTest::newRow("link without spool")
        << QStringList{u"spoolman"_s, u"link"_s, u"--uid"_s, u"04A1B2C3"_s} << u"missing_argument"_s;
    QTest::newRow("spool not a number")
        << QStringList{u"spoolman"_s, u"link"_s, u"--spool"_s, u"x"_s, u"--uid"_s, u"04A1B2C3"_s}
        << u"invalid_argument"_s;
    QTest::newRow("spool zero")
        << QStringList{u"spoolman"_s, u"unlink"_s, u"--spool"_s, u"0"_s} << u"invalid_argument"_s;
    QTest::newRow("spool negative")
        << QStringList{u"spoolman"_s, u"unlink"_s, u"--spool"_s, u"-3"_s} << u"invalid_argument"_s;
    QTest::newRow("odd uid")
        << QStringList{u"spoolman"_s, u"find"_s, u"--uid"_s, u"ABC"_s} << u"invalid_argument"_s;
    QTest::newRow("uid not hex")
        << QStringList{u"spoolman"_s, u"find"_s, u"--uid"_s, u"XYZW"_s} << u"invalid_argument"_s;
    QTest::newRow("no server")
        << QStringList{u"spoolman"_s, u"check"_s} << u"invalid_argument"_s;
    QTest::newRow("ftp server")
        << QStringList{u"spoolman"_s, u"check"_s, u"--server"_s, u"ftp://host"_s}
        << u"invalid_argument"_s;
    QTest::newRow("server with password")
        << QStringList{u"spoolman"_s, u"check"_s, u"--server"_s, u"http://a:b@host"_s}
        << u"invalid_argument"_s;
    QTest::newRow("extra word")
        << QStringList{u"spoolman"_s, u"check"_s, u"now"_s} << u"invalid_argument"_s;
}

void TestCli::spoolmanArguments()
{
    QFETCH(QStringList, args);
    QFETCH(QString, code);
    QSettings().remove(u"spoolman"_s);
    verifyError(run(QStringList{u"--json"_s} + args, false), cli::Usage, code);
}

void TestCli::spoolmanSettings()
{
    FakeSpoolman server;
    QSettings().setValue(u"spoolman/url"_s, server.url());
    server.reply(200, SpoolmanInfo);
    QCOMPARE(run({u"spoolman"_s, u"check"_s}, false).exit, int(cli::Ok));
    // --server wins over the setting
    FakeSpoolman other;
    other.reply(200, SpoolmanInfo);
    QCOMPARE(run({u"spoolman"_s, u"check"_s, u"--server"_s, other.url()}, false).exit,
             int(cli::Ok));
    QCOMPARE(server.requests.size(), 1);
    QCOMPARE(other.requests.size(), 1);
    QSettings().remove(u"spoolman"_s);
}

void TestCli::spoolmanPlainHttp()
{
    FakeSpoolman server;
    const QStringList base{u"--json"_s, u"spoolman"_s, u"check"_s, u"--server"_s, server.url(),
                           u"--user"_s, u"bob"_s, u"--spoolman-password-stdin"_s};
    // User over http: nothing sent without --confirm
    Run r = run(base, false, u"secret\n"_s);
    verifyError(r, cli::Refused, u"declined"_s);
    QVERIFY(r.json.value(u"message"_s).toString().contains(u"--confirm plain-http"_s));
    QVERIFY(server.requests.isEmpty());
    server.reply(200, SpoolmanInfo);
    r = run(base + QStringList{u"--confirm"_s, u"plain-http"_s}, false, u"secret\n"_s);
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(server.requests.size(), 1);
    QCOMPARE(server.requests.first().headers.value("authorization"_ba),
             "Basic " + "bob:secret"_ba.toBase64());
    // Without a user no question
    server.reply(200, SpoolmanInfo);
    QCOMPARE(run({u"spoolman"_s, u"check"_s, u"--server"_s, server.url()}, false).exit,
             int(cli::Ok));
    QVERIFY(!server.requests.last().headers.contains("authorization"_ba));
}

void TestCli::spoolmanSend()
{
    QHash<QString, QByteArray> secrets{{u"spoolman-password"_s, "correct horse"_ba}};
    cli::setSecretsFactory([&secrets] { return std::make_unique<SharedSecrets>(&secrets); });
    QSettings().remove(u"spoolman"_s);
    const auto reset = qScopeGuard([] {
        cli::setSecretsFactory({});
        QSettings().remove(u"spoolman"_s);
    });
    const QString address = u"http://spoolman.local:7912"_s;
    const QStringList send{u"--json"_s, u"spoolman"_s, u"send"_s};
    const QStringList yes{u"--confirm"_s, u"spoolman-send"_s};
    const QJsonObject without = m_reader->identity;
    QJsonArray cmds = without.value(u"cmds"_s).toArray();
    cmds.append(u"spoolsave"_s);
    m_reader->identity.insert(u"cmds"_s, cmds);
    m_reader->tag = [](const QJsonObject &) { return QJsonObject{{u"status"_s, u"ok"_s}}; };
    const auto lines = [this] {
        QList<QJsonObject> list;
        for (QJsonObject cmd : std::as_const(m_reader->sent)) {
            cmd.remove(u"id"_s);
            if (cmd.value(u"cmd"_s) == u"spoolsave"_s)
                list << cmd;
        }
        m_reader->sent.clear();
        return list;
    };
    // Before connecting
    for (const QString &bad : {QString(), u"spoolman.local"_s, u"http://localhost:7912"_s, u"http://127.0.0.1"_s,
                               u"http://a:b@host"_s})
        verifyError(run(send + QStringList{u"--server"_s, bad} + yes), cli::Usage, u"invalid_argument"_s);
    QVERIFY(m_reader->commands.isEmpty());
    // Not without the OK
    QSettings().setValue(u"spoolman/url"_s, address);
    QSettings().setValue(u"spoolman/user"_s, u"alice"_s);
    QSettings().setValue(u"spoolman/passwordServer"_s, address);
    Run r = run(send);
    verifyError(r, cli::Refused, u"declined"_s);
    QVERIFY(r.json.value(u"message"_s).toString().contains(u"--confirm spoolman-send"_s));
    QVERIFY2(r.err.contains(address) && r.err.contains(SpoolmanTransfer::warningText()), qPrintable(r.err));
    QVERIFY(SpoolmanTransfer::warningText().contains(u"clear text"_s));
    QVERIFY(!r.err.contains(u"No login is sent."_s));
    QVERIFY(lines().isEmpty());
    // As the app saved it
    r = run(send + yes);
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(r.json.value(u"result"_s).toObject(),
             (QJsonObject{{u"server"_s, address}, {u"user"_s, u"alice"_s}, {u"password_sent"_s, true}}));
    QVERIFY(r.err.contains(PasswordTransfer::confirmText()));
    QVERIFY(!(r.out + r.err).contains(u"correct horse"_s));
    QCOMPARE(lines(), (QList<QJsonObject>() << QJsonObject{{u"cmd"_s, u"spoolsave"_s}, {u"url"_s, address}, {u"user"_s, u"alice"_s},
                                                           {u"password"_s, u"correct horse"_s}, {u"timeout"_s, 60000}}));
    // Another server gets no login
    const QStringList other{u"--server"_s, u"https://other/"_s};
    r = run(send + other + yes);
    QCOMPARE(r.json.value(u"result"_s).toObject(),
             (QJsonObject{{u"server"_s, u"https://other"_s}, {u"user"_s, QJsonValue::Null}, {u"password_sent"_s, false}}));
    QVERIFY(r.err.contains(u"belongs to "_s + address));
    QVERIFY(!r.err.contains(SpoolmanTransfer::warningText()));
    QVERIFY(r.err.contains(u"No login is sent."_s));
    QCOMPARE(lines(), (QList<QJsonObject>() << QJsonObject{{u"cmd"_s, u"spoolsave"_s}, {u"url"_s, u"https://other"_s},
                                                           {u"timeout"_s, 60000}}));
    // Unless it is given for it
    r = run(send + other + yes + QStringList{u"--user"_s, u"bob"_s, u"--spoolman-password-stdin"_s}, true,
            u"battery staple\n"_s);
    QCOMPARE(r.exit, int(cli::Ok));
    QVERIFY(!(r.out + r.err).contains(u"battery staple"_s));
    const QList<QJsonObject> sent = lines();
    QCOMPARE(sent.size(), 1);
    QCOMPARE(sent.first().value(u"user"_s).toString(), u"bob"_s);
    QCOMPARE(sent.first().value(u"password"_s).toString(), u"battery staple"_s);
    // Longer than the device takes
    r = run(send + yes + QStringList{u"--spoolman-password-stdin"_s}, true, QString(129, u'x') + u'\n');
    verifyError(r, cli::Usage, u"invalid_argument"_s);
    QVERIFY(lines().isEmpty());
    // Not listed, as in the network: no question
    m_reader->identity = without;
    r = run(send);
    verifyError(r, cli::ReaderProblem, u"not_supported"_s);
    QCOMPARE(r.json.value(u"message"_s).toString(), SpoolmanTransfer::notSupportedMessage());
    QVERIFY(lines().isEmpty());
}

void TestCli::spoolmanSendFails_data()
{
    passwordsSendFails_data();
}

void TestCli::spoolmanSendFails()
{
    verifySendFails(u"spoolsave"_s, {u"spoolman"_s, u"send"_s, u"--server"_s, u"http://spoolman.local:7912"_s,
                                     u"--confirm"_s, u"spoolman-send"_s});
}

// Else the device would lose its password
void TestCli::spoolmanSendKeychainFails()
{
    QHash<QString, QByteArray> secrets{{u"spoolman-password"_s, "correct horse"_ba}};
    cli::setSecretsFactory([&secrets] {
        auto backend = std::make_unique<SharedSecrets>(&secrets);
        backend->broken = true;
        return backend;
    });
    const QString address = u"http://spoolman.local:7912"_s;
    QSettings().setValue(u"spoolman/url"_s, address);
    QSettings().setValue(u"spoolman/user"_s, u"alice"_s);
    QSettings().setValue(u"spoolman/passwordServer"_s, address);
    const auto reset = qScopeGuard([] {
        cli::setSecretsFactory({});
        QSettings().remove(u"spoolman"_s);
    });
    QJsonArray cmds = m_reader->identity.value(u"cmds"_s).toArray();
    cmds.append(u"spoolsave"_s);
    m_reader->identity.insert(u"cmds"_s, cmds);
    m_reader->tag = [](const QJsonObject &) { return QJsonObject{{u"status"_s, u"ok"_s}}; };
    const QStringList send{u"--json"_s, u"spoolman"_s, u"send"_s, u"--confirm"_s, u"spoolman-send"_s};
    Run r = run(send);
    verifyError(r, cli::Failed, u"password"_s);
    QVERIFY2(r.json.value(u"message"_s).toString().contains(u"Keychain locked"_s), qPrintable(r.out));
    QVERIFY(!m_reader->commands.contains(u"spoolsave"_s));
    // A typed password needs no keychain
    r = run(send + QStringList{u"--spoolman-password-stdin"_s}, true, u"battery staple\n"_s);
    QVERIFY2(r.exit == int(cli::Ok), qPrintable(r.err));
    QCOMPARE(m_reader->sent.last().value(u"password"_s).toString(), u"battery staple"_s);
}

void TestCli::spoolmanKeychain()
{
    QHash<QString, QByteArray> secrets{{u"spoolman-password"_s, "saved"_ba}};
    cli::setSecretsFactory([&secrets] { return std::make_unique<SharedSecrets>(&secrets); });
    const auto reset = qScopeGuard([] { cli::setSecretsFactory({}); });
    const QByteArray login = "Basic " + "alice:saved"_ba.toBase64();
    FakeSpoolman server, other;
    // User from the setting, password from the keychain
    QSettings().setValue(u"spoolman/user"_s, u"alice"_s);
    QSettings().setValue(u"spoolman/url"_s, server.url());
    QSettings().setValue(u"spoolman/passwordServer"_s, server.url());
    const auto removeSettings = qScopeGuard([] { QSettings().remove(u"spoolman"_s); });
    const QStringList check{u"spoolman"_s, u"check"_s, u"--confirm"_s, u"plain-http"_s};
    server.reply(200, SpoolmanInfo);
    Run r = run(check, false);
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(server.requests.last().headers.value("authorization"_ba), login);
    // Never to another server
    const QStringList toOther = check + QStringList{u"--server"_s, other.url()};
    other.reply(200, SpoolmanInfo);
    r = run(toOther, false);
    QCOMPARE(r.exit, int(cli::Ok));
    QVERIFY(!other.requests.last().headers.contains("authorization"_ba));
    QVERIFY2(r.err.contains(u"belongs to "_s + server.url()), qPrintable(r.err));
    QVERIFY(!r.err.contains(u"saved\n"_s));
    // So there is nothing to confirm
    other.reply(200, SpoolmanInfo);
    QCOMPARE(run({u"spoolman"_s, u"check"_s, u"--server"_s, other.url()}, false).exit, int(cli::Ok));
    QVERIFY(!other.requests.last().headers.contains("authorization"_ba));
    // Here there is
    r = run({u"--json"_s, u"spoolman"_s, u"check"_s}, false);
    verifyError(r, cli::Refused, u"declined"_s);
    QVERIFY(r.json.value(u"message"_s).toString().contains(u"--confirm plain-http"_s));
    QCOMPARE(server.requests.size(), 1);
    // Unless it is given for it
    other.reply(200, SpoolmanInfo);
    r = run(toOther + QStringList{u"--spoolman-password-stdin"_s}, false, u"typed\n"_s);
    QCOMPARE(other.requests.last().headers.value("authorization"_ba),
             "Basic " + "alice:typed"_ba.toBase64());
    // The app saved it for another server since
    QSettings().setValue(u"spoolman/passwordServer"_s, other.url());
    server.reply(200, SpoolmanInfo);
    run(check, false);
    QVERIFY(!server.requests.last().headers.contains("authorization"_ba));
    other.reply(200, SpoolmanInfo);
    run(toOther, false);
    QCOMPARE(other.requests.last().headers.value("authorization"_ba), login);
}

void TestCli::firmwareCheck()
{
    QTemporaryDir dir;
    shipFirmware(dir.path(), 33, 16);
    qputenv("OMNISPOOL_FIRMWARE_DIR", dir.path().toUtf8());
    const auto restore = qScopeGuard([this] {
        qputenv("OMNISPOOL_FIRMWARE_DIR", m_dir.filePath(u"no-firmware"_s).toUtf8());
    });
    Run r = run({u"--json"_s, u"firmware"_s, u"check"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    QJsonObject res = r.json.value(u"result"_s).toObject();
    verifyKeys(res, {u"board"_s, u"reader_firmware"_s, u"reader_protocol"_s,
                     u"shipped_firmware"_s, u"shipped_protocol"_s, u"update_available"_s});
    QCOMPARE(res.value(u"board"_s).toString(), u"esp8266_d1mini"_s);
    QCOMPARE(res.value(u"reader_firmware"_s).toInt(), 32);
    QCOMPARE(res.value(u"shipped_firmware"_s).toInt(), 33);
    QCOMPARE(res.value(u"update_available"_s).toBool(), true);
    QCOMPARE(run({u"firmware"_s, u"check"_s}).out,
             u"Firmware update available: the reader runs v32, this program ships v33.\n"_s);
    // Same version: nothing to do
    shipFirmware(dir.path(), 32, 16);
    QCOMPARE(run({u"firmware"_s, u"check"_s}).out,
             u"The reader runs v32, this program ships v32: no update needed.\n"_s);
    // No version: maybe foreign firmware, no update
    const QJsonObject identity = m_reader->identity;
    for (const QJsonValue &fw : {QJsonValue(QJsonValue::Undefined), QJsonValue(0), QJsonValue(u"31"_s)}) {
        QJsonObject none = identity;
        none.insert(u"fw"_s, fw); // undefined removes it
        m_reader->identity = none;
        for (const QStringList &command : {QStringList{u"firmware"_s, u"check"_s}, QStringList{u"reader"_s, u"info"_s}}) {
            r = run(QStringList{u"--json"_s} + command);
            QCOMPARE(r.exit, int(cli::Ok));
            res = r.json.value(u"result"_s).toObject();
            QCOMPARE(res.value(u"shipped_firmware"_s), QJsonValue(32));
            QCOMPARE(res.value(u"update_available"_s), QJsonValue(false));
        }
        r = run({u"--json"_s, u"firmware"_s, u"check"_s});
        QVERIFY(r.json.value(u"result"_s).toObject().value(u"reader_firmware"_s).isNull());
        QCOMPARE(run({u"firmware"_s, u"check"_s}).out,
                 u"The reader does not report its firmware version; this program ships v32.\n"_s);
    }
    m_reader->identity = identity;
    // Nothing shipped
    qputenv("OMNISPOOL_FIRMWARE_DIR", m_dir.filePath(u"no-firmware"_s).toUtf8());
    r = run({u"--json"_s, u"firmware"_s, u"check"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    QVERIFY(r.json.value(u"result"_s).toObject().value(u"shipped_firmware"_s).isNull());
    QVERIFY(r.json.value(u"result"_s).toObject().value(u"shipped_protocol"_s).isNull());
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"update_available"_s).toBool(), false);
    // Reader without "mcu": --board needed
    m_reader->identity = object(Fw11);
    verifyError(run({u"--json"_s, u"firmware"_s, u"check"_s}), cli::Usage, u"missing_argument"_s);
    QCOMPARE(run({u"--json"_s, u"firmware"_s, u"check"_s, u"--board"_s, u"esp8266_d1mini"_s}).exit,
             int(cli::Ok));
    // The answer names every ID
    for (const QString &command : {u"check"_s, u"flash"_s}) {
        r = run({u"--json"_s, u"firmware"_s, command, u"--board"_s, u"bogus"_s});
        verifyError(r, cli::Usage, u"invalid_argument"_s);
        const QString message = r.json.value(u"message"_s).toString();
        QVERIFY2(message.startsWith(u"Unknown board: bogus. "_s), qPrintable(message));
        for (const hw::Mcu &mcu : hw::mcus())
            QVERIFY2(message.contains(mcu.id), qPrintable(mcu.id));
    }
    // A chip without a board
    QJsonObject samd = object(Fw11);
    samd.insert(u"mcu"_s, u"SAMD21"_s);
    m_reader->identity = samd;
    verifyError(run({u"--json"_s, u"firmware"_s, u"check"_s}), cli::Usage, u"missing_argument"_s);
    // Level 8: toolhead boards
    for (const QString &id : {u"rp2040_mellow_sb2040_v3"_s, u"rp2040_btt_sb2209_usb"_s, u"rp2040_mks_thr"_s}) {
        r = run({u"--json"_s, u"firmware"_s, u"check"_s, u"--board"_s, id});
        QCOMPARE(r.exit, int(cli::Ok));
        QCOMPARE(r.json.value(u"result"_s).toObject().value(u"board"_s).toString(), id);
    }
    // Six toolhead boards share chip and USB ID
    QJsonObject head = object(Fw11);
    head.insert(u"mcu"_s, u"RP2040"_s);
    m_reader->identity = head;
    FirmwareFlasher::setPortSource([] {
        return QList<FirmwareFlasher::Port>{
            {u"OMNISPOOL_TEST_NO_PORT"_s, u"OMNISPOOL_TEST_NO_PORT"_s, 0x2e8a, 0xf00a, {}}};
    });
    const auto ports = qScopeGuard([] { FirmwareFlasher::setPortSource({}); });
    const QStringList check{u"--json"_s, u"--port"_s, u"OMNISPOOL_TEST_NO_PORT"_s, u"firmware"_s, u"check"_s};
    r = run(check);
    verifyError(r, cli::Usage, u"missing_argument"_s);
    QVERIFY(r.json.value(u"message"_s).toString().contains(u"rp2040_mellow_sb2040_v1"_s));
    QCOMPARE(run(check + QStringList{u"--board"_s, u"rp2040_mks_thr"_s}).exit, int(cli::Ok));
    // Another USB ID: the Pico
    FirmwareFlasher::setPortSource({});
    r = run(check);
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"board"_s).toString(), u"rp2040"_s);
    // Level 16: unknown reported board
    QJsonObject image = object(Fw32);
    image.insert(u"mcu"_s, u"ESP32-S3"_s);
    image.insert(u"board"_s, u"esp32s3_unknown_board"_s);
    m_reader->identity = image;
    r = run({u"--json"_s, u"firmware"_s, u"check"_s});
    verifyError(r, cli::ReaderProblem, u"not_supported"_s);
    QVERIFY(r.json.value(u"message"_s).toString().contains(u"esp32s3_unknown_board"_s));
    verifyError(run({u"--json"_s, u"firmware"_s, u"check"_s, u"--board"_s, u"esp32s3"_s}),
                cli::ReaderProblem, u"not_supported"_s);
    // A known board image: chosen, another --board refused
    image.insert(u"mcu"_s, u"RP2040"_s);
    image.insert(u"board"_s, u"rp2040_mellow_sb2040_v3"_s);
    m_reader->identity = image;
    r = run({u"--json"_s, u"firmware"_s, u"check"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"board"_s).toString(), u"rp2040_mellow_sb2040_v3"_s);
    QCOMPARE(run({u"--json"_s, u"firmware"_s, u"check"_s, u"--board"_s, u"rp2040_mellow_sb2040_v3"_s}).exit,
             int(cli::Ok));
    r = run({u"--json"_s, u"firmware"_s, u"check"_s, u"--board"_s, u"rp2040"_s});
    verifyError(r, cli::Usage, u"invalid_argument"_s);
    QVERIFY(r.json.value(u"message"_s).toString().contains(u"Mellow"_s));
    // ES3C40P: compared with its own image only
    qputenv("OMNISPOOL_FIRMWARE_DIR", dir.path().toUtf8());
    shipFirmware(dir.path(), 38, 19, u"esp32s3"_s);
    image.insert(u"mcu"_s, u"ESP32-S3"_s);
    image.insert(u"fw"_s, 1001);
    image.insert(u"board"_s, u"esp32s3_lcdwiki_es3c40p"_s);
    m_reader->identity = image;
    r = run({u"--json"_s, u"firmware"_s, u"check"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    res = r.json.value(u"result"_s).toObject();
    QCOMPARE(res.value(u"board"_s).toString(), u"esp32s3_lcdwiki_es3c40p"_s);
    QVERIFY(res.value(u"shipped_firmware"_s).isNull());
    QCOMPARE(res.value(u"update_available"_s).toBool(), false);
    shipFirmware(dir.path(), 1002, 19, u"esp32s3_lcdwiki_es3c40p"_s);
    res = run({u"--json"_s, u"firmware"_s, u"check"_s}).json.value(u"result"_s).toObject();
    QCOMPARE(res.value(u"shipped_firmware"_s).toInt(), 1002);
    QCOMPARE(res.value(u"update_available"_s).toBool(), true);
    verifyError(run({u"--json"_s, u"firmware"_s, u"check"_s, u"--board"_s, u"esp32s3"_s}),
                cli::Usage, u"invalid_argument"_s);
}

void TestCli::firmwareFlash()
{
    QTemporaryDir dir;
    shipFirmware(dir.path(), 33, 16);
    const QString argsFile = dir.filePath(u"args.txt"_s);
    qputenv("OMNISPOOL_FIRMWARE_DIR", dir.path().toUtf8());
    qputenv("OMNISPOOL_ESPTOOL", FAKE_ESPTOOL);
    qputenv("FAKE_ESPTOOL_ARGS", argsFile.toUtf8());
    qunsetenv("FAKE_ESPTOOL_MODE");
    const auto restore = qScopeGuard([this] {
        qputenv("OMNISPOOL_FIRMWARE_DIR", m_dir.filePath(u"no-firmware"_s).toUtf8());
        for (const char *name : {"OMNISPOOL_ESPTOOL", "FAKE_ESPTOOL_ARGS", "FAKE_ESPTOOL_MODE"})
            qunsetenv(name);
    });
    const auto writtenArgs = [&argsFile] {
        QFile f(argsFile);
        return f.open(QIODevice::ReadOnly)
                   ? QString::fromUtf8(f.readAll()).split(u'\n', Qt::SkipEmptyParts)
                   : QStringList();
    };
    const QStringList base{u"--json"_s, u"firmware"_s, u"flash"_s, u"--port"_s,
                           u"OMNISPOOL_TEST_NO_PORT"_s, u"--board"_s, u"esp8266_d1mini"_s};
    // Not confirmed: esptool never runs
    Run r = run(base, false);
    verifyError(r, cli::Refused, u"declined"_s);
    QVERIFY(r.json.value(u"message"_s).toString().contains(u"--confirm firmware-flash"_s));
    QVERIFY(!QFile::exists(argsFile));
    // Firmware too old for tags names its chip
    QJsonObject fw31 = object(Fw32);
    fw31.insert(u"fw"_s, 31);
    fw31.insert(u"proto"_s, 15);
    m_reader->identity = fw31;
    r = run(base.mid(0, base.size() - 2));
    verifyError(r, cli::Refused, u"declined"_s);
    QVERIFY(!QFile::exists(argsFile));
    // Written; the test port cannot be opened
    r = run(base + QStringList{u"--confirm"_s, u"firmware-flash"_s}, false);
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(r.json.value(u"result"_s).toObject(),
             (QJsonObject{{u"board"_s, u"esp8266_d1mini"_s},
                          {u"file"_s, QDir(dir.path()).filePath(u"OmniSpool-esp8266_d1mini.bin"_s)},
                          {u"shipped_firmware"_s, 33},
                          {u"port"_s, u"OMNISPOOL_TEST_NO_PORT"_s},
                          {u"reader_firmware"_s, QJsonValue()},
                          {u"verified"_s, false}}));
    QStringList args = writtenArgs();
    QCOMPARE(args.mid(args.size() - 3),
             (QStringList{u"write-flash"_s, u"0x0"_s,
                          QDir(dir.path()).filePath(u"OmniSpool-esp8266_d1mini.bin"_s)}));
    QVERIFY(args.contains(u"esp8266"_s));
    QVERIFY(r.err.contains(u"esptool: Hash of data verified."_s));
    QVERIFY(r.err.contains(u"Firmware written. Connecting to OMNISPOOL_TEST_NO_PORT ..."_s));
    // Own file
    const QString own = dir.filePath(u"own.bin"_s);
    QFile ownFile(own);
    QVERIFY(ownFile.open(QIODevice::WriteOnly));
    ownFile.write(QByteArray(16, '\xE9'));
    ownFile.close();
    r = run(base + QStringList{u"--confirm"_s, u"firmware-flash"_s, u"--file"_s, own}, false);
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"file"_s).toString(), own);
    QVERIFY(r.json.value(u"result"_s).toObject().value(u"shipped_firmware"_s).isNull());
    QVERIFY(r.json.value(u"result"_s).toObject().value(u"verified"_s).isNull());
    QCOMPARE(writtenArgs().last(), own);
    // esptool reports an error
    qputenv("FAKE_ESPTOOL_MODE", "fail");
    verifyError(run(base + QStringList{u"--confirm"_s, u"firmware-flash"_s}, false), cli::Failed,
                u"flash_failed"_s);
    // Ctrl+C ends the tool, too
    qputenv("FAKE_ESPTOOL_MODE", "hang");
    QFile::remove(argsFile);
    QTimer watch;
    connect(&watch, &QTimer::timeout, this, [&] {
        if (QFile::exists(argsFile)) {
            watch.stop();
            std::raise(SIGINT);
        }
    });
    watch.start(10);
    r = run(base + QStringList{u"--confirm"_s, u"firmware-flash"_s}, false);
    verifyError(r, cli::Failed, u"cancelled"_s);
    QVERIFY(r.json.value(u"message"_s).toString().contains(u"may have no working firmware"_s));
#ifdef Q_OS_UNIX
    // The tool ends before the program cancels
    qputenv("FAKE_ESPTOOL_MODE", "ctrl-c");
    r = run(base + QStringList{u"--confirm"_s, u"firmware-flash"_s}, false);
    verifyError(r, cli::Failed, u"cancelled"_s);
    QVERIFY(r.json.value(u"message"_s).toString().contains(u"may have no working firmware"_s));
#endif
    qunsetenv("FAKE_ESPTOOL_MODE");
    // Nothing shipped, no esptool
    qputenv("OMNISPOOL_FIRMWARE_DIR", m_dir.filePath(u"no-firmware"_s).toUtf8());
    const Run none = run(base + QStringList{u"--confirm"_s, u"firmware-flash"_s}, false);
    verifyError(none, cli::Failed, u"no_firmware"_s);
    QVERIFY2(none.json.value(u"message"_s).toString().contains(
                 QDir::toNativeSeparators(m_dir.filePath(u"no-firmware/OmniSpool-esp8266_d1mini.bin"_s))),
             qPrintable(none.out));
    qputenv("OMNISPOOL_ESPTOOL", dir.filePath(u"missing-esptool"_s).toUtf8());
    verifyError(run(base + QStringList{u"--confirm"_s, u"firmware-flash"_s}, false), cli::Failed,
                u"no_esptool"_s);
    // Level 16: nothing to flash, so not asked
    QJsonObject foreign = object(Fw32);
    foreign.insert(u"board"_s, u"esp32s3"_s);
    m_reader->identity = foreign;
    m_reader->commands.clear();
    verifyError(run(base + QStringList{u"--confirm"_s, u"firmware-flash"_s}), cli::Failed, u"no_esptool"_s);
    qputenv("OMNISPOOL_ESPTOOL", FAKE_ESPTOOL);
    verifyError(run(base + QStringList{u"--confirm"_s, u"firmware-flash"_s}), cli::Failed, u"no_firmware"_s);
    QVERIFY(m_reader->commands.isEmpty());
    // Without esptool the reader may take it: asked
    shipFirmware(dir.path(), 33, 16);
    qputenv("OMNISPOOL_FIRMWARE_DIR", dir.path().toUtf8());
    qputenv("OMNISPOOL_ESPTOOL", dir.filePath(u"missing-esptool"_s).toUtf8());
    m_reader->identity = object(Fw32);
    verifyError(run(base + QStringList{u"--confirm"_s, u"firmware-flash"_s}), cli::Failed, u"no_esptool"_s);
    QVERIFY(!m_reader->commands.isEmpty());
    // Level 16: board image gets only itself
    shipFirmware(dir.path(), 33, 16);
    qputenv("OMNISPOOL_FIRMWARE_DIR", dir.path().toUtf8());
    qputenv("OMNISPOOL_ESPTOOL", FAKE_ESPTOOL);
    QFile::remove(argsFile);
    QJsonObject image = object(Fw32);
    image.insert(u"board"_s, u"esp32s3_unknown_board"_s);
    m_reader->identity = image;
    r = run(base + QStringList{u"--confirm"_s, u"firmware-flash"_s});
    verifyError(r, cli::ReaderProblem, u"not_supported"_s);
    QVERIFY(r.json.value(u"message"_s).toString().contains(u"esp32s3_unknown_board"_s));
    QVERIFY(!QFile::exists(argsFile));
    // Another known board's firmware on this port
    image.insert(u"board"_s, u"esp32s3"_s);
    m_reader->identity = image;
    r = run(base + QStringList{u"--confirm"_s, u"firmware-flash"_s});
    verifyError(r, cli::Usage, u"invalid_argument"_s);
    QVERIFY(r.json.value(u"message"_s).toString().contains(u"ESP32-S3"_s));
    QVERIFY(!QFile::exists(argsFile));
    image.insert(u"board"_s, u"esp32s3_unknown_board"_s);
    m_reader->identity = image;
    // Without --board: unknown board, nothing chosen
    r = run({u"--json"_s, u"firmware"_s, u"flash"_s, u"--confirm"_s, u"firmware-flash"_s});
    verifyError(r, cli::ReaderProblem, u"not_supported"_s);
    QVERIFY(!QFile::exists(argsFile));
    // General firmware: flashed
    m_reader->identity = object(Fw32);
    r = run(base + QStringList{u"--confirm"_s, u"firmware-flash"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    QVERIFY(QFile::exists(argsFile));
    // Its own board image: flashed, also without --board
    image = object(Fw32);
    image.insert(u"board"_s, u"esp8266_d1mini"_s);
    m_reader->identity = image;
    QFile::remove(argsFile);
    QCOMPARE(run(base + QStringList{u"--confirm"_s, u"firmware-flash"_s}).exit, int(cli::Ok));
    QVERIFY(QFile::exists(argsFile));
    QFile::remove(argsFile);
    r = run({u"--json"_s, u"firmware"_s, u"flash"_s, u"--port"_s, u"OMNISPOOL_TEST_NO_PORT"_s,
             u"--confirm"_s, u"firmware-flash"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"board"_s).toString(), u"esp8266_d1mini"_s);
    QVERIFY(QFile::exists(argsFile));
    // Without --board: the reported board image
    image.insert(u"mcu"_s, u"RP2040"_s);
    image.insert(u"board"_s, u"rp2040_mellow_sb2040_v3"_s);
    m_reader->identity = image;
    r = run({u"--json"_s, u"firmware"_s, u"flash"_s, u"--port"_s, u"OMNISPOOL_TEST_NO_PORT"_s,
             u"--confirm"_s, u"firmware-flash"_s});
    verifyError(r, cli::Failed, u"no_firmware"_s);
    QVERIFY(r.json.value(u"message"_s).toString().contains(u"Mellow"_s));
    image.insert(u"mcu"_s, u"ESP8266"_s);
    // UF2 board, foreign port: never asked
    image.insert(u"board"_s, u"esp32s3"_s);
    m_reader->identity = image;
    m_reader->commands.clear();
    const QString uf2 = dir.filePath(u"own.uf2"_s);
    QFile uf2File(uf2);
    QVERIFY(uf2File.open(QIODevice::WriteOnly));
    uf2File.write(QByteArray(512, '\0'));
    uf2File.close();
    const QStringList pico{u"--json"_s, u"firmware"_s, u"flash"_s, u"--port"_s, u"OMNISPOOL_TEST_NO_PORT"_s,
                           u"--board"_s, u"rp2040"_s, u"--file"_s, uf2};
    verifyError(run(pico), cli::Refused, u"declined"_s);
    QVERIFY(m_reader->commands.isEmpty());
    // Its own port: asked and refused
    FirmwareFlasher::setPortSource([] {
        return QList<FirmwareFlasher::Port>{
            {u"OMNISPOOL_TEST_NO_PORT"_s, u"OMNISPOOL_TEST_NO_PORT"_s, 0x2e8a, 0x000a, u"P"_s}};
    });
    const auto ports = qScopeGuard([] { FirmwareFlasher::setPortSource({}); });
    m_reader->restarts = false; // native USB
    r = run(pico);
    m_reader->restarts = true;
    verifyError(r, cli::Usage, u"invalid_argument"_s);
    QVERIFY(m_reader->commands.contains(u"ping"_s));
    // ES3C40P: its own image with esptool chip esp32s3
    FirmwareFlasher::setPortSource({});
    const QString es = u"esp32s3_lcdwiki_es3c40p"_s;
    shipFirmware(dir.path(), 38, 19, u"esp32s3"_s);
    shipFirmware(dir.path(), 1002, 19, es);
    image = object(Fw32);
    image.insert(u"mcu"_s, u"ESP32-S3"_s);
    image.insert(u"fw"_s, 1001);
    image.insert(u"proto"_s, 19);
    image.insert(u"board"_s, es);
    m_reader->identity = image;
    QFile::remove(argsFile);
    const QStringList esPort{u"--json"_s, u"firmware"_s, u"flash"_s, u"--port"_s,
                             u"OMNISPOOL_TEST_NO_PORT"_s, u"--confirm"_s, u"firmware-flash"_s};
    verifyError(run(esPort + QStringList{u"--board"_s, u"esp32s3"_s}), cli::Usage, u"invalid_argument"_s);
    QVERIFY(!QFile::exists(argsFile));
    r = run(esPort);
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"board"_s).toString(), es);
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"shipped_firmware"_s).toInt(), 1002);
    QCOMPARE(writtenArgs().mid(0, 2), (QStringList{u"--chip"_s, u"esp32s3"_s}));
    QCOMPARE(writtenArgs().last(), QDir(dir.path()).filePath(u"OmniSpool-esp32s3_lcdwiki_es3c40p.bin"_s));
}

void TestCli::firmwareFlashArguments_data()
{
    QTest::addColumn<QStringList>("args");
    QTest::addColumn<QString>("code");
    QTest::newRow("no mcu, no port") << QStringList{} << u"missing_argument"_s;
    QTest::newRow("unknown mcu")
        << QStringList{u"--board"_s, u"bogus"_s, u"--port"_s, u"X"_s} << u"invalid_argument"_s;
    QTest::newRow("missing file")
        << QStringList{u"--board"_s, u"esp8266_d1mini"_s, u"--port"_s, u"X"_s, u"--file"_s,
                       u"/nonexistent/fw.bin"_s}
        << u"invalid_argument"_s;
    QTest::newRow("no port")
        << QStringList{u"--board"_s, u"esp8266_d1mini"_s} << u"missing_argument"_s;
    // Nano Every, Leonardo: 1200-baud reset needs the port
    QTest::newRow("nano every without port")
        << QStringList{u"--board"_s, u"atmega4809"_s, u"--file"_s, QCoreApplication::applicationFilePath()}
        << u"missing_argument"_s;
    QTest::newRow("leonardo without port")
        << QStringList{u"--board"_s, u"atmega32u4"_s} << u"missing_argument"_s;
    QTest::newRow("extra word") << QStringList{u"now"_s} << u"invalid_argument"_s;
}

void TestCli::firmwareFlashArguments()
{
    QFETCH(QStringList, args);
    QFETCH(QString, code);
    qputenv("OMNISPOOL_ESPTOOL", FAKE_ESPTOOL);
    const auto restore = qScopeGuard([] { qunsetenv("OMNISPOOL_ESPTOOL"); });
    verifyError(run(QStringList{u"--json"_s, u"firmware"_s, u"flash"_s} + args, false), cli::Usage,
                code);
}

void TestCli::firmwareFlashStopped_data()
{
    QTest::addColumn<int>("number");
    QTest::addColumn<QString>("when");
    QTest::addColumn<int>("exit");
    QTest::newRow("Ctrl+C while sending") << int(SIGINT) << u"sending"_s << int(cli::Failed);
    QTest::newRow("kill while sending") << int(SIGTERM) << u"sending"_s << int(cli::Failed);
    QTest::newRow("Ctrl+C while the reader loads") << int(SIGINT) << u"loading"_s << int(cli::Failed);
    QTest::newRow("Ctrl+C too late") << int(SIGINT) << u"written"_s << int(cli::Ok);
    QTest::newRow("Ctrl+C ignored by the caller") << int(SIGINT) << u"ignored"_s << int(cli::Ok);
}

// Through the running firmware: the reader stays usable
void TestCli::firmwareFlashStopped()
{
    QFETCH(int, number);
    QFETCH(QString, when);
    QFETCH(int, exit);
    const bool ignored = when == u"ignored"_s, loading = when == u"loading"_s;
    FakeNetReader net;
    net.reader.maxLine = 300; // many small blocks
    const auto before = ignored ? std::signal(number, SIG_IGN) : SIG_DFL;
    const auto restore = qScopeGuard([&] {
        if (ignored)
            std::signal(number, before);
        ReaderSearch::setResponder(QHostAddress::LocalHost, 9);
        QSettings().remove(u"network"_s);
    });
    QTemporaryDir dir;
    QFile file(dir.filePath(u"fw.bin"_s));
    QVERIFY(file.open(QIODevice::WriteOnly));
    const QByteArray app = fakeApp(60000);
    file.write(fakeImage(app));
    file.close();
    QTimer watch;
    connect(&watch, &QTimer::timeout, this, [&] {
        net.reader.holds = loading && !net.reader.addresses.isEmpty(); // after fwcheck
        const bool now = loading ? net.reader.isHolding()
                         : when == u"written"_s ? !net.reader.written.isEmpty() : net.reader.dataLines > 2;
        if (now) {
            watch.stop();
            std::raise(number);
        }
    });
    watch.start(0);
    const QStringList source = loading ? QStringList{u"--release"_s} : QStringList{u"--file"_s, file.fileName()};
    const Run r = run(QStringList{u"--json"_s, u"--port"_s, u"wifi"_s, u"firmware"_s, u"flash"_s, u"--confirm"_s,
                                  u"firmware-flash"_s} + source, false);
    QVERIFY2(r.exit == exit, qPrintable(r.err));
    QCOMPARE(cli::stopSignal(), ignored ? 0 : number);
    QCOMPARE(net.reader.written, exit == int(cli::Ok) ? app : QByteArray());
    if (exit == int(cli::Ok))
        return;
    verifyError(r, exit, u"cancelled"_s);
    QCOMPARE(r.json.value(u"message"_s).toString(),
             loading ? u"Flashing cancelled."_s : u"Flashing cancelled. The reader keeps its firmware."_s);
    QCOMPARE(net.reader.stops, loading ? 0 : 1);
    QCOMPARE(net.reader.interrupts, loading ? 1 : 0);
    // The next command finds the reader
    QTRY_VERIFY(!net.hasClient());
    QCOMPARE(run({u"--json"_s, u"--port"_s, u"wifi"_s, u"reader"_s, u"info"_s}, false).exit, int(cli::Ok));
}

void TestCli::secondSignalEnds_data()
{
    QTest::addColumn<int>("first");
    QTest::addColumn<int>("second");
    QTest::newRow("Ctrl+C twice") << int(SIGINT) << int(SIGINT);
    QTest::newRow("Ctrl+C, then kill") << int(SIGINT) << int(SIGTERM);
    QTest::newRow("kill, then Ctrl+C") << int(SIGTERM) << int(SIGINT);
}

// Without waiting for the reader
void TestCli::secondSignalEnds()
{
#ifdef Q_OS_UNIX
    QFETCH(int, first);
    QFETCH(int, second);
    FakeNetReader net;
    const auto restore = qScopeGuard([] { ReaderSearch::setResponder(QHostAddress::LocalHost, 9); });
    QTimer watch;
    connect(&watch, &QTimer::timeout, this, [&net] { net.reader.holds = !net.reader.addresses.isEmpty(); }); // after fwcheck
    watch.start(0);
    QProcess program;
    const auto end = qScopeGuard([&program] {
        program.kill();
        program.waitForFinished();
    });
    startProgram(&program, {u"--json"_s, u"--port"_s, u"wifi:127.0.0.1:%1"_s.arg(net.port()), u"firmware"_s, u"flash"_s,
                            u"--release"_s, u"--confirm"_s, u"firmware-flash"_s}, m_dir.filePath(u"program"_s));
    QTRY_VERIFY_WITH_TIMEOUT(net.reader.isHolding(), 20000);
    net.reader.send = [](const QByteArray &) {}; // it hangs
    QCOMPARE(::kill(pid_t(program.processId()), first), 0);
    QTRY_COMPARE(net.reader.interrupts, 1);
    QCOMPARE(program.state(), QProcess::Running);
    QCOMPARE(::kill(pid_t(program.processId()), second), 0);
    QTRY_COMPARE(program.state(), QProcess::NotRunning);
    QCOMPARE(program.exitStatus(), QProcess::CrashExit);
    QCOMPARE(program.exitCode(), second);
    QCOMPARE(program.readAllStandardOutput(), QByteArray()); // no result
#else
    QSKIP("Needs signals from another program");
#endif
}

void TestCli::passwords()
{
    QHash<QString, QByteArray> secrets;
    cli::setSecretsFactory([&secrets] { return std::make_unique<SharedSecrets>(&secrets); });
    QSettings().remove(u"ntag"_s);
    const auto reset = qScopeGuard([] {
        cli::setSecretsFactory({});
        QSettings().remove(u"ntag"_s);
    });
    Run r = run({u"--json"_s, u"passwords"_s, u"list"_s}, false);
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"passwords"_s).toArray(), QJsonArray());
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"persistent"_s).toBool(), true);
    QCOMPARE(run({u"passwords"_s, u"list"_s}, false).out, u"No saved passwords.\n"_s);
    // PWD alone: PACK 0000
    r = run({u"--json"_s, u"passwords"_s, u"add"_s, u"Workshop"_s}, false, u"11223344\n"_s);
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"name"_s).toString(), u"Workshop"_s);
    QCOMPARE(secrets.value(u"ntag-password/Workshop"_s), QByteArray::fromHex("112233440000"));
    // PWD and PACK
    QCOMPARE(run({u"passwords"_s, u"add"_s, u"Shelf"_s}, false, u"aabbccddeeff\n"_s).exit,
             int(cli::Ok));
    QCOMPARE(secrets.value(u"ntag-password/Shelf"_s), QByteArray::fromHex("AABBCCDDEEFF"));
    QCOMPARE(run({u"passwords"_s, u"add"_s, u"Spare"_s, u"--generate"_s}, false).exit,
             int(cli::Ok));
    QCOMPARE(secrets.value(u"ntag-password/Spare"_s).size(), 6);
    r = run({u"--json"_s, u"passwords"_s, u"list"_s}, false);
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"passwords"_s).toArray(),
             (QJsonArray{u"Shelf"_s, u"Spare"_s, u"Workshop"_s}));
    // Names only, sorted, never values
    const QString text = run({u"passwords"_s, u"list"_s}, false).out;
    QCOMPARE(text, u"Shelf\nSpare\nWorkshop\n"_s);
    QVERIFY(!r.out.contains(u"11223344"_s));
    // Invalid entries
    for (const QString &input : {u"1122334\n"_s, u"GGHHIIJJ\n"_s, u""_s, u"11223344556\n"_s, u"FFFFFFFF\n"_s,
                                 u"ffffffff1234\n"_s}) {
        verifyError(run({u"--json"_s, u"passwords"_s, u"add"_s, u"Other"_s}, false, input),
                    cli::Usage, u"invalid_argument"_s);
    }
    verifyError(run({u"--json"_s, u"passwords"_s, u"add"_s, u"Workshop"_s}, false, u"11223344\n"_s),
                cli::Usage, u"invalid_argument"_s);
    // Reserved for the typed password
    for (const QString &name : {u"  "_s, u"--password-stdin"_s})
        verifyError(run({u"--json"_s, u"passwords"_s, u"add"_s, u"--"_s, name}, false, u"11223344\n"_s),
                    cli::Usage, u"invalid_argument"_s);
    verifyError(run({u"--json"_s, u"passwords"_s, u"add"_s}, false), cli::Usage,
                u"missing_argument"_s);
    QCOMPARE(secrets.size(), 3);
    // Remove: only after the question
    r = run({u"--json"_s, u"passwords"_s, u"remove"_s, u"Shelf"_s}, false);
    verifyError(r, cli::Refused, u"declined"_s);
    QVERIFY(r.json.value(u"message"_s).toString().contains(u"--confirm password-remove"_s));
    QCOMPARE(secrets.size(), 3);
    QCOMPARE(run({u"passwords"_s, u"remove"_s, u"Shelf"_s, u"--confirm"_s, u"password-remove"_s},
                 false).exit,
             int(cli::Ok));
    QVERIFY(!secrets.contains(u"ntag-password/Shelf"_s));
    verifyError(run({u"--json"_s, u"passwords"_s, u"remove"_s, u"Nope"_s, u"--confirm"_s,
                     u"password-remove"_s}, false),
                cli::Failed, u"not_found"_s);
    // No keychain: nothing saved
    cli::setSecretsFactory({});
    verifyError(run({u"--json"_s, u"passwords"_s, u"add"_s, u"Lost"_s}, false, u"11223344\n"_s),
                cli::Failed, u"no_keychain"_s);
}

// Reader that updates itself over Wi-Fi
static QJsonObject wifiIdentity()
{
    QJsonObject identity = object(Fw32);
    identity.insert(u"mcu"_s, u"ESP32"_s);
    QJsonArray cmds = identity.value(u"cmds"_s).toArray();
    for (const char *name : {"wifiget", "wifiset", "wifipwd", "fwcheck", "fwload"})
        cmds.append(QString::fromLatin1(name));
    identity.insert(u"cmds"_s, cmds);
    return identity;
}

void TestCli::wifi()
{
    QString ssid, password, key;
    const auto answer = [&](const QJsonObject &cmd) -> QJsonObject {
        QJsonObject reply{{u"status"_s, u"ok"_s}};
        if (cmd.value(u"cmd"_s) == u"wifiset"_s) {
            ssid = cmd.value(u"ssid"_s).toString();
            password = cmd.value(u"password"_s).toString();
            if (!ssid.isEmpty())
                reply.insert(u"address"_s, u"192.0.2.7"_s);
        }
        if (cmd.value(u"cmd"_s) == u"wifipwd"_s)
            key = cmd.value(u"key"_s).toString();
        reply.insert(u"ssid"_s, ssid);
        reply.insert(u"name"_s, u"omnispool-1a2b3c"_s);
        reply.insert(u"protected"_s, !key.isEmpty());
        return reply;
    };
    const auto network = [](const QJsonValue &name, const QJsonValue &address, bool isProtected = false) {
        return QJsonObject{{u"ssid"_s, name}, {u"address"_s, address}, {u"name"_s, u"omnispool-1a2b3c"_s},
                           {u"protected"_s, isProtected}};
    };
    const auto start = [&](const QStringList &args, const QString &input = {}, bool terminal = false) {
        m_reader->identity = wifiIdentity();
        m_reader->tag = answer;
        return run(args, true, input, terminal);
    };
    Run r = start({u"--json"_s, u"wifi"_s, u"status"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(r.json.value(u"result"_s).toObject(), network(QJsonValue::Null, QJsonValue::Null));
    r = start({u"--json"_s, u"wifi"_s, u"join"_s, u"--ssid"_s, u"K\u00fcche"_s, u"--wifi-password-stdin"_s},
              u"geheim 12\n"_s);
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(r.json.value(u"result"_s).toObject(),
             network(u"K\u00fcche"_s, u"192.0.2.7"_s));
    QCOMPARE(password, u"geheim 12"_s);
    QVERIFY(!r.err.contains(u"geheim"_s) && !r.out.contains(u"geheim"_s));
    r = start({u"wifi"_s, u"status"_s});
    QCOMPARE(r.out, u"Wi-Fi network of the reader: K\u00fcche\n"_s);
    // Without a password: open network
    r = start({u"--json"_s, u"wifi"_s, u"join"_s, u"--ssid"_s, u"Open"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    QVERIFY(password.isEmpty());
    r = start({u"--json"_s, u"wifi"_s, u"forget"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    QVERIFY(ssid.isEmpty());
    // Access password: the reader gets a key
    r = start({u"--json"_s, u"wifi"_s, u"protect"_s, u"--reader-password-stdin"_s}, u"geheim 12\n"_s);
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(r.json.value(u"result"_s).toObject(), network(QJsonValue::Null, QJsonValue::Null, true));
    QCOMPARE(key.size(), 64);
    QVERIFY(!r.err.contains(key) && !r.out.contains(key));
    r = start({u"--json"_s, u"wifi"_s, u"unprotect"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    QVERIFY(key.isEmpty());
    // In a terminal the new one twice
    const QStringList protect{u"--json"_s, u"wifi"_s, u"protect"_s, u"--reader-password-stdin"_s};
    r = start(protect, u"geheim 12\ngeheim 13\n"_s, true);
    verifyError(r, cli::Usage, u"invalid_argument"_s);
    QCOMPARE(r.json.value(u"message"_s).toString(), PasswordStore::noMatchText());
    QVERIFY(key.isEmpty());
    r = start(protect, u"geheim 12\ngeheim 12\n"_s, true);
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(key.size(), 64);
    QVERIFY(!(r.out + r.err).contains(u"geheim"_s));
}

// Without a cable, as with one
void TestCli::network()
{
    FakeNetReader net;
    const auto start = [this](QStringList args, const QString &input = {}) {
        args.prepend(u"--json"_s);
        return run(args, false, input);
    };
    const auto result = [](const Run &r) { return r.json.value(u"result"_s).toObject(); };
    Run r = start({u"wifi"_s, u"search"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(result(r).value(u"readers"_s).toArray(),
             (QJsonArray{QJsonObject{{u"port"_s, u"wifi:omnispool-1a2b3c"_s}, {u"name"_s, u"omnispool-1a2b3c"_s},
                                     {u"address"_s, u"127.0.0.1"_s}, {u"mcu"_s, u"ESP32"_s}, {u"board"_s, QJsonValue::Null},
                                     {u"firmware"_s, 42}, {u"protocol"_s, 22}, {u"protected"_s, false}}}));
    for (const QString &port : {u"wifi"_s, u"wifi:omnispool-1a2b3c"_s, u"wifi:127.0.0.1:%1"_s.arg(net.port())}) {
        r = start({u"--port"_s, port, u"reader"_s, u"info"_s});
        QCOMPARE(r.exit, int(cli::Ok));
        QCOMPARE(result(r).value(u"reader"_s).toObject().value(u"firmware"_s).toInt(), 42);
        QTRY_VERIFY(!net.hasClient());
    }
    // Access password
    net.setPassword("geheim 12");
    const QStringList status{u"--port"_s, u"wifi:omnispool-1a2b3c"_s, u"reader"_s, u"info"_s};
    r = start(status);
    verifyError(r, cli::ReaderProblem, u"login_needed"_s);
    QTRY_VERIFY(!net.hasClient());
    r = start(status + QStringList{u"--reader-password-stdin"_s}, u"wrong one\n"_s);
    verifyError(r, cli::ReaderProblem, u"login_needed"_s);
    QVERIFY(r.json.value(u"message"_s).toString().contains(u"is wrong"_s));
    QTRY_VERIFY(!net.hasClient());
    r = start(status + QStringList{u"--reader-password-stdin"_s}, u"geheim 12\n"_s);
    QCOMPARE(r.exit, int(cli::Ok));
    QVERIFY(!r.err.contains(u"geheim"_s) && !r.out.contains(u"geheim"_s));
    QTRY_VERIFY(!net.hasClient());
    // The new password does not log in
    const int logins = net.logins, clients = net.clients;
    for (const QString &port : {u"wifi"_s, u"wifi:omnispool-1a2b3c"_s})
        verifyError(start({u"--port"_s, port, u"wifi"_s, u"protect"_s, u"--reader-password-stdin"_s}, u"long enough\n"_s),
                    cli::ReaderProblem, u"not_supported"_s);
    QCOMPARE(net.logins, logins);
    QCOMPARE(net.clients, clients);
    net.access = {};
    // The running firmware takes it, never esptool
    QTemporaryDir dir;
    QFile file(dir.filePath(u"fw.bin"_s));
    QVERIFY(file.open(QIODevice::WriteOnly));
    const QByteArray app = fakeApp(20000);
    file.write(fakeImage(app));
    file.close();
    for (const QStringList &board : {QStringList(), QStringList{u"--board"_s, u"esp32"_s}}) {
        net.reader.written.clear();
        r = start(QStringList{u"--port"_s, u"wifi"_s, u"firmware"_s, u"flash"_s, u"--file"_s, file.fileName(), u"--confirm"_s,
                              u"firmware-flash"_s} + board);
        QVERIFY2(r.exit == int(cli::Ok), qPrintable(r.err));
        QCOMPARE(net.reader.written, app);
        QTRY_VERIFY(!net.hasClient());
    }
    // Only over USB, and nobody there
    net.reader.wifi = true;
    for (const QStringList &args : {QStringList{u"wifi"_s, u"forget"_s}, {u"wifi"_s, u"unprotect"_s}}) {
        r = start(QStringList{u"--port"_s, u"wifi:omnispool-1a2b3c"_s} + args);
        verifyError(r, cli::ReaderProblem, u"not_supported"_s);
        QTRY_VERIFY(!net.hasClient());
    }
    verifyError(start({u"--port"_s, u"wifi:127.0.0.1:9"_s, u"firmware"_s, u"flash"_s, u"--board"_s, u"esp32"_s, u"--file"_s,
                       file.fileName(), u"--confirm"_s, u"firmware-flash"_s}), cli::ReaderProblem, u"connect_failed"_s);
    ReaderSearch::setResponder(QHostAddress::LocalHost, 9);
    QSettings().remove(u"network"_s);
    verifyError(start({u"--port"_s, u"wifi"_s, u"reader"_s, u"info"_s}), cli::ReaderProblem, u"connect_failed"_s);
    r = start({u"wifi"_s, u"search"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    QVERIFY(result(r).value(u"readers"_s).toArray().isEmpty());
}

void TestCli::wifiRefuses()
{
    // Before the reader is asked
    verifyError(run({u"--json"_s, u"wifi"_s, u"join"_s}), cli::Usage, u"missing_argument"_s);
    verifyError(run({u"--json"_s, u"wifi"_s, u"protect"_s}), cli::Usage, u"missing_argument"_s);
    verifyError(run({u"--json"_s, u"wifi"_s, u"protect"_s, u"--reader-password-stdin"_s}, true, u"short\n"_s), cli::Usage,
                u"invalid_argument"_s);
    verifyError(run({u"--json"_s, u"wifi"_s, u"join"_s, u"--ssid"_s, u"Home"_s, u"--wifi-password-stdin"_s}, true,
                    u"short\n"_s), cli::Usage, u"invalid_argument"_s);
    verifyError(run({u"--json"_s, u"wifi"_s, u"join"_s, u"--ssid"_s, QString(33, u'a')}), cli::Usage,
                u"invalid_argument"_s);
    verifyError(run({u"--json"_s, u"firmware"_s, u"flash"_s, u"--release"_s, u"--file"_s, u"x"_s}), cli::Usage,
                u"invalid_argument"_s);
    verifyError(run({u"--json"_s, u"wifi"_s, u"status"_s, u"--release"_s}), cli::Usage, u"invalid_argument"_s);
    const QString own = u"http://192.0.2.9/fix.bin"_s;
    for (const QStringList &other : {QStringList{u"--release"_s}, {u"--file"_s, u"x"_s}, {u"--board"_s, u"esp32"_s}})
        verifyError(run(QStringList{u"--json"_s, u"firmware"_s, u"flash"_s, u"--url"_s, own} + other), cli::Usage,
                    u"invalid_argument"_s);
    for (const QString &wrong : {QString(), u"fix.bin"_s, u"ftp://192.0.2.9/fix.bin"_s, u"http://192.0.2.9/fix.uf2"_s,
                                 u"http://me@192.0.2.9/fix.bin"_s}) {
        for (const QString &step : {u"check"_s, u"flash"_s})
            verifyError(run({u"--json"_s, u"firmware"_s, step, u"--url"_s, wrong}), cli::Usage, u"invalid_argument"_s);
    }
    // A reader without it
    for (const QStringList &args : {QStringList{u"wifi"_s, u"status"_s}, {u"wifi"_s, u"forget"_s},
                                    {u"wifi"_s, u"join"_s, u"--ssid"_s, u"Home"_s}, {u"firmware"_s, u"flash"_s, u"--release"_s},
                                    {u"firmware"_s, u"check"_s, u"--release"_s}})
        verifyError(run(QStringList{u"--json"_s} + args), cli::ReaderProblem, u"not_supported"_s);
    // The reader's reason
    m_reader->identity = wifiIdentity();
    m_reader->tag = [](const QJsonObject &) -> QJsonObject {
        return {{u"status"_s, u"error"_s}, {u"code"_s, u"wifi_failed"_s},
                {u"message"_s, u"The password is probably wrong. A weak signal can cause this too."_s}};
    };
    const Run r = run({u"--json"_s, u"wifi"_s, u"join"_s, u"--ssid"_s, u"Home"_s});
    verifyError(r, cli::Failed, u"wifi_failed"_s);
    QVERIFY(r.json.value(u"message"_s).toString().startsWith(u"The password is probably wrong."_s));
}

void TestCli::webFlash()
{
    int offered = 32; // 0: tells no version
    bool starts = true;
    QJsonArray asked; // url and fw of each command
    const auto start = [&](const QStringList &args) {
        m_reader->identity = wifiIdentity();
        LoopbackDevice *device = m_device;
        Responder *reader = m_reader;
        m_reader->tag = [&offered, &starts, &asked, device, reader](const QJsonObject &cmd) -> QJsonObject {
            asked << QJsonObject{{u"url"_s, cmd.value(u"url"_s)}, {u"fw"_s, cmd.value(u"fw"_s)}};
            if (cmd.value(u"cmd"_s) == u"fwload"_s) {
                if (starts)
                    reader->identity.insert(u"fw"_s, offered ? offered : 7);
                QTimer::singleShot(20, reader, [device, reader] {
                    QJsonObject ready = reader->identity;
                    ready.insert(u"status"_s, u"ready"_s);
                    device->feed(QJsonDocument(ready).toJson(QJsonDocument::Compact) + '\n');
                });
            }
            QJsonObject answer{{u"status"_s, u"ok"_s}, {u"size"_s, 1234567}};
            if (offered)
                answer.insert(u"fw"_s, offered);
            return answer;
        };
        asked = {};
        return run(QStringList{u"--json"_s, u"firmware"_s} + args);
    };
    const auto result = [](const Run &r) { return r.json.value(u"result"_s).toObject(); };
    const QString own = u"http://192.0.2.9/fix.bin"_s;
    Run r = start({u"check"_s, u"--release"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(result(r).value(u"web_firmware"_s).toInt(), 32);
    QCOMPARE(result(r).value(u"web_bytes"_s).toInt(), 1234567);
    QVERIFY(asked.first().toObject().value(u"url"_s).isUndefined());
    offered = 0;
    r = start({u"check"_s, u"--url"_s, own});
    QCOMPARE(r.exit, int(cli::Ok));
    QVERIFY(result(r).value(u"web_firmware"_s).isNull());
    QCOMPARE(asked.first().toObject().value(u"url"_s).toString(), own);
    r = start({u"flash"_s, u"--release"_s});
    verifyError(r, cli::Refused, u"declined"_s);
    QVERIFY(r.json.value(u"message"_s).toString().contains(u"--confirm firmware-flash"_s));
    // Newer, the same again, older, no version
    for (const int fw : {33, 32, 31, 0}) {
        offered = fw;
        r = start({u"flash"_s, u"--url"_s, own, u"--confirm"_s, u"firmware-flash"_s});
        QCOMPARE(r.exit, int(cli::Ok));
        const QJsonValue none(QJsonValue::Null);
        QCOMPARE(result(r), (QJsonObject{{u"web_firmware"_s, fw ? QJsonValue(fw) : none},
                                         {u"reader_firmware"_s, fw ? fw : 7},
                                         {u"verified"_s, fw && fw != 32 ? QJsonValue(true) : none}}));
        QCOMPARE(asked.size(), 2);
        QCOMPARE(asked.last().toObject().value(u"url"_s).toString(), own);
        QCOMPARE(asked.last().toObject().value(u"fw"_s).toInt(), fw); // the one agreed to
    }
    // It fell back to the old one
    offered = 33;
    starts = false;
    r = start({u"flash"_s, u"--release"_s, u"--confirm"_s, u"firmware-flash"_s});
    verifyError(r, cli::Failed, u"version_mismatch"_s);
}

void TestCli::passwordsSend()
{
    QHash<QString, QByteArray> secrets;
    cli::setSecretsFactory([&secrets] { return std::make_unique<SharedSecrets>(&secrets); });
    QSettings().remove(u"ntag"_s);
    const auto reset = qScopeGuard([] {
        cli::setSecretsFactory({});
        QSettings().remove(u"ntag"_s);
    });
    const QStringList send{u"--json"_s, u"passwords"_s, u"send"_s};
    const QStringList yes{u"--confirm"_s, u"password-send"_s};
    QJsonArray cmds = m_reader->identity.value(u"cmds"_s).toArray();
    const QJsonObject without = m_reader->identity;
    cmds.append(u"pwdsave"_s);
    m_reader->identity.insert(u"cmds"_s, cmds);
    m_reader->tag = [](const QJsonObject &cmd) {
        const int index = cmd.value(u"index"_s).toInt();
        if (index + 1 < cmd.value(u"count"_s).toInt())
            return QJsonObject{{u"status"_s, u"ok"_s}, {u"index"_s, index}};
        return QJsonObject{{u"status"_s, u"ok"_s}, {u"added"_s, 1}, {u"renamed"_s, 1}};
    };
    const auto lines = [this] {
        QList<QJsonObject> list;
        for (const QJsonObject &cmd : std::as_const(m_reader->sent)) {
            if (cmd.value(u"cmd"_s) == u"pwdsave"_s)
                list << cmd;
        }
        m_reader->sent.clear();
        return list;
    };
    // Before connecting
    verifyError(run(send), cli::Usage, u"missing_argument"_s);
    verifyError(run(send + QStringList{u"--all"_s, u"--password"_s, u"Shelf"_s}), cli::Usage,
                u"invalid_argument"_s);
    verifyError(run(send + QStringList{u"--all"_s}), cli::Failed, u"no_passwords"_s);
    QCOMPARE(run({u"passwords"_s, u"add"_s, u"Shelf"_s}, false, u"11223344AABB\n"_s).exit, int(cli::Ok));
    QCOMPARE(run({u"passwords"_s, u"add"_s, u"Box"_s}, false, u"55667788CCDD\n"_s).exit, int(cli::Ok));
    verifyError(run(send + QStringList{u"--password"_s, u"Nope"_s}), cli::Failed, u"not_found"_s);
    QVERIFY(m_reader->commands.isEmpty());
    // Not without the OK
    Run r = run(send + QStringList{u"--all"_s});
    verifyError(r, cli::Refused, u"declined"_s);
    QVERIFY(lines().isEmpty());
    // The question names the clear text
    QVERIFY2(r.err.contains(PasswordTransfer::warningText()), qPrintable(r.err));
    r = run(send + QStringList{u"--password"_s, u"Shelf"_s} + yes);
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(r.json.value(u"result"_s).toObject(),
             (QJsonObject{{u"count"_s, 1}, {u"added"_s, 1}, {u"renamed"_s, 1}}));
    QVERIFY(r.err.contains(PasswordTransfer::confirmText()) && r.err.contains(u"(60 seconds)"_s));
    QVERIFY(!(r.out + r.err).contains(u"11223344"_s));
    QList<QJsonObject> sent = lines();
    QCOMPARE(sent.size(), 1);
    QCOMPARE(sent.first().value(u"pwd"_s).toString(), u"11223344"_s);
    r = run(send + QStringList{u"--all"_s} + yes);
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"count"_s).toInt(), 2);
    QCOMPARE(lines().size(), 2);
    // Another reader: said before the question
    m_reader->identity = without;
    verifyError(run(send + QStringList{u"--all"_s}), cli::ReaderProblem, u"not_supported"_s);
    QVERIFY(lines().isEmpty());
    // A name from another device
    const QString tooLong(65, u'x');
    QCOMPARE(run({u"passwords"_s, u"add"_s, tooLong}, false, u"11223344\n"_s).exit, int(cli::Ok));
    verifyError(run(send + QStringList{u"--all"_s} + yes), cli::Usage, u"invalid_argument"_s);
}

void TestCli::passwordsSendFails_data()
{
    QTest::addColumn<QString>("code"); // of the program
    QTest::addColumn<QString>("raw");  // text of the device
    QTest::addColumn<int>("exit");
    QTest::addColumn<QString>("shown"); // the only message
    const QString declined = u"Error: Not confirmed on the screen of the device; nothing was saved."_s;
    QTest::newRow("declined on the screen") << u"not_accepted"_s << u"Declined on the screen."_s << int(cli::Refused)
                                            << declined;
    QTest::newRow("not confirmed in time") << u"not_accepted"_s << u"Nobody confirmed it on the screen in time."_s
                                           << int(cli::Refused) << declined;
    QTest::newRow("in use") << u"busy"_s << u"In use"_s << int(cli::ReaderProblem)
                            << u"Error: The reader is in use on its own screen or by another program."_s;
    QTest::newRow("no card") << u"no_storage"_s << u"No card"_s << int(cli::Failed)
                             << u"Error: The device could not save it: No card"_s;
    QTest::newRow("withdrawn") << u"cancelled"_s << u"Cancelled by the PC."_s << int(cli::Failed)
                               << u"Reader error: Cancelled by the PC."_s;
    QTest::newRow("without a code") << u"failed"_s << u"Broken"_s << int(cli::Failed) << u"Reader error: Broken"_s;
    QTest::newRow("restarted") << u"no_answer"_s << QString() << int(cli::ReaderProblem)
                               << u"The reader restarted; stopped: "_s;
}

void TestCli::verifySendFails(const QString &command, const QStringList &args)
{
    QFETCH(QString, code);
    QFETCH(QString, raw);
    QFETCH(int, exit);
    QFETCH(QString, shown);
    QJsonArray cmds = m_reader->identity.value(u"cmds"_s).toArray();
    cmds.append(command);
    m_reader->identity.insert(u"cmds"_s, cmds);
    m_reader->tag = [this, code, raw](const QJsonObject &) {
        if (code == u"no_answer"_s)
            m_reader->restartAt = 2;
        QJsonObject reply{{u"status"_s, u"error"_s}, {u"message"_s, raw}};
        if (code != u"failed"_s)
            reply.insert(u"code"_s, code);
        return reply;
    };
    Run r = run(QStringList{u"--json"_s} + args);
    verifyError(r, exit, code);
    QVERIFY(!r.json.value(u"message"_s).toString().isEmpty());
    // Told once, not also in the device's words
    r = run(args);
    QCOMPARE(r.exit, exit);
    QVERIFY2(r.err.count(shown) == 1, qPrintable(r.err));
    QCOMPARE(r.err.count(u"rror: "_s), shown.count(u"rror: "_s));
    QVERIFY2(raw.isEmpty() || r.err.count(raw) == shown.count(raw), qPrintable(r.err));
    QVERIFY2(!r.err.contains(u"did not answer"_s), qPrintable(r.err));
}

void TestCli::passwordsSendFails()
{
    QHash<QString, QByteArray> secrets;
    cli::setSecretsFactory([&secrets] { return std::make_unique<SharedSecrets>(&secrets); });
    QSettings().remove(u"ntag"_s);
    const auto reset = qScopeGuard([] {
        cli::setSecretsFactory({});
        QSettings().remove(u"ntag"_s);
    });
    QCOMPARE(run({u"passwords"_s, u"add"_s, u"Shelf"_s}, false, u"11223344AABB\n"_s).exit, int(cli::Ok));
    verifySendFails(u"pwdsave"_s, {u"passwords"_s, u"send"_s, u"--all"_s, u"--confirm"_s, u"password-send"_s});
}

void TestCli::passwordsExportImport()
{
    if (!exportcrypto::available())
        QSKIP("Build without libsodium");
    QHash<QString, QByteArray> secrets;
    cli::setSecretsFactory([&secrets] { return std::make_unique<SharedSecrets>(&secrets); });
    QSettings().remove(u"ntag"_s);
    const auto reset = qScopeGuard([] {
        cli::setSecretsFactory({});
        QSettings().remove(u"ntag"_s);
    });
    const QString file = m_dir.filePath(u"passwords.json"_s);
    QFile::remove(file);
    verifyError(run({u"--json"_s, u"passwords"_s, u"export"_s, file, u"--passphrase-stdin"_s},
                    false, u"long enough phrase\n"_s),
                cli::Failed, u"no_passwords"_s);
    QCOMPARE(run({u"passwords"_s, u"add"_s, u"Workshop"_s}, false, u"11223344\n"_s).exit,
             int(cli::Ok));
    QCOMPARE(run({u"passwords"_s, u"add"_s, u"Shelf"_s}, false, u"AABBCCDDEEFF\n"_s).exit,
             int(cli::Ok));
    verifyError(run({u"--json"_s, u"passwords"_s, u"export"_s, file}, false), cli::Usage,
                u"missing_argument"_s);
    verifyError(run({u"--json"_s, u"passwords"_s, u"export"_s, file, u"--passphrase-stdin"_s},
                    false, u"short\n"_s),
                cli::Usage, u"invalid_argument"_s);
    QVERIFY(!QFile::exists(file));
    Run r = run({u"--json"_s, u"passwords"_s, u"export"_s, file, u"--passphrase-stdin"_s}, false,
                u"long enough phrase\n"_s);
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"count"_s).toInt(), 2);
    QFile exported(file);
    QVERIFY(exported.open(QIODevice::ReadOnly));
    const QByteArray content = exported.readAll();
    QVERIFY(!content.contains("11223344"));
    QVERIFY(!content.contains("AABBCCDDEEFF"));
    // Never overwritten
    verifyError(run({u"--json"_s, u"passwords"_s, u"export"_s, file, u"--passphrase-stdin"_s},
                    false, u"long enough phrase\n"_s),
                cli::Usage, u"invalid_argument"_s);
    // In a terminal asked twice, for import once
    const QString typed = m_dir.filePath(u"typed.json"_s);
    QFile::remove(typed);
    const QStringList exportTyped{u"--json"_s, u"passwords"_s, u"export"_s, typed, u"--passphrase-stdin"_s};
    r = run(exportTyped, false, u"long enough phrase\nlong enough phrasr\n"_s, true);
    verifyError(r, cli::Usage, u"invalid_argument"_s);
    QCOMPARE(r.json.value(u"message"_s).toString(), PasswordStore::noMatchText());
    QVERIFY(!QFile::exists(typed));
    r = run(exportTyped, false, u"long enough phrase\nlong enough phrase\n"_s, true);
    QCOMPARE(r.exit, int(cli::Ok));
    QVERIFY(QFile::exists(typed));
    QVERIFY(!(r.out + r.err).contains(u"long enough"_s));
    r = run({u"--json"_s, u"passwords"_s, u"import"_s, typed, u"--passphrase-stdin"_s}, false,
            u"long enough phrase\n"_s, true);
    QCOMPARE(r.exit, int(cli::Ok));
    QVERIFY(!r.err.contains(u"Repeat"_s));
    // For the display device: less memory, longer password
    const QString device = m_dir.filePath(u"device.json"_s);
    QFile::remove(device);
    const QStringList forDevice{u"--json"_s, u"passwords"_s, u"export"_s, device, u"--passphrase-stdin"_s,
                                u"--for-device"_s};
    verifyError(run(forDevice, false, u"eleven char\n"_s), cli::Usage, u"invalid_argument"_s);
    QVERIFY(!QFile::exists(device));
    QCOMPARE(run(forDevice, false, u"twelve chars\n"_s).exit, int(cli::Ok));
    QFile small(device);
    QVERIFY(small.open(QIODevice::ReadOnly));
    QCOMPARE(QJsonDocument::fromJson(small.readAll()).object().value(u"memlimit").toInt(), 7 * 1024 * 1024);
    small.close(); // Windows could not delete it
    // Into an empty store
    secrets.clear();
    QSettings().remove(u"ntag"_s);
    verifyError(run({u"--json"_s, u"passwords"_s, u"import"_s, file, u"--passphrase-stdin"_s},
                    false, u"wrong phrase here\n"_s),
                cli::Failed, u"failed"_s);
    verifyError(run({u"--json"_s, u"passwords"_s, u"import"_s, file}, false), cli::Usage,
                u"missing_argument"_s);
    r = run({u"--json"_s, u"passwords"_s, u"import"_s, file, u"--passphrase-stdin"_s}, false,
            u"long enough phrase\n"_s);
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"added"_s).toInt(), 2);
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"renamed"_s).toInt(), 0);
    QCOMPARE(secrets.value(u"ntag-password/Shelf"_s), QByteArray::fromHex("AABBCCDDEEFF"));
    verifyError(run({u"--json"_s, u"passwords"_s, u"import"_s, m_dir.filePath(u"none.json"_s),
                     u"--passphrase-stdin"_s}, false, u"long enough phrase\n"_s),
                cli::Usage, u"invalid_argument"_s);
    // The lines without --json
    const QString again = m_dir.filePath(u"again.json"_s);
    QFile::remove(again);
    r = run({u"passwords"_s, u"export"_s, again, u"--passphrase-stdin"_s}, false, u"long enough phrase\n"_s);
    QCOMPARE(r.exit, int(cli::Ok));
    QVERIFY2(r.out.contains(u"Tag passwords exported (encrypted): "_s + again), qPrintable(r.out + r.err));
    r = run({u"passwords"_s, u"import"_s, file, u"--passphrase-stdin"_s}, false, u"long enough phrase\n"_s);
    QCOMPARE(r.exit, int(cli::Ok));
    QVERIFY2(r.out.contains(u"Tag passwords imported: 0 new."_s), qPrintable(r.out + r.err));
    // Another password under a name of the file
    QCOMPARE(run({u"passwords"_s, u"remove"_s, u"Shelf"_s, u"--confirm"_s, u"password-remove"_s}, false).exit,
             int(cli::Ok));
    QCOMPARE(run({u"passwords"_s, u"add"_s, u"Shelf"_s}, false, u"010203040506\n"_s).exit, int(cli::Ok));
    r = run({u"passwords"_s, u"import"_s, file, u"--passphrase-stdin"_s}, false, u"long enough phrase\n"_s);
    QCOMPARE(r.exit, int(cli::Ok));
    QVERIFY2(r.out.contains(u"Tag passwords imported: 1 new, 1 of them renamed (name already used)."_s),
             qPrintable(r.out + r.err));
    QCOMPARE(secrets.value(u"ntag-password/Shelf"_s), QByteArray::fromHex("010203040506"));
    QCOMPARE(secrets.value(u"ntag-password/Shelf (2)"_s), QByteArray::fromHex("AABBCCDDEEFF"));
    // A name too long for the device
    QCOMPARE(run({u"passwords"_s, u"add"_s, QString(65, u'x')}, false, u"11223344\n"_s).exit, int(cli::Ok));
    QFile::remove(device);
    verifyError(run(forDevice, false, u"twelve chars\n"_s), cli::Usage, u"invalid_argument"_s);
    QVERIFY(!QFile::exists(device));
    // Another program creates the file meanwhile
    const QString raced = m_dir.filePath(u"raced.json"_s);
    QFile::remove(raced);
    cli::setSecretsFactory([&secrets, &raced] {
        auto backend = std::make_unique<SharedSecrets>(&secrets);
        backend->onRead = [&raced] {
            QFile f(raced);
            if (f.open(QIODevice::WriteOnly))
                f.write("theirs");
        };
        return backend;
    });
    verifyError(run({u"--json"_s, u"passwords"_s, u"export"_s, raced, u"--passphrase-stdin"_s}, false,
                    u"long enough phrase\n"_s),
                cli::Failed, u"failed"_s);
    QFile theirs(raced);
    QVERIFY(theirs.open(QIODevice::ReadOnly));
    QCOMPARE(theirs.readAll(), "theirs"_ba);
}

// Its own code, as for passwords send
void TestCli::passwordsKeychainFails()
{
    QHash<QString, QByteArray> secrets;
    bool broken = false;
    cli::setSecretsFactory([&secrets, &broken] {
        auto backend = std::make_unique<SharedSecrets>(&secrets);
        backend->broken = broken;
        return backend;
    });
    QSettings().remove(u"ntag"_s);
    const auto reset = qScopeGuard([] {
        cli::setSecretsFactory({});
        QSettings().remove(u"ntag"_s);
    });
    const QStringList cmd{u"--json"_s, u"passwords"_s};
    const QString phrase = u"long enough phrase\n"_s, file = m_dir.filePath(u"keychain.json"_s);
    QFile::remove(file);
    QCOMPARE(run(cmd + QStringList{u"add"_s, u"Shelf"_s}, false, u"11223344\n"_s).exit, int(cli::Ok));
    const bool crypto = exportcrypto::available();
    const QStringList exported = cmd + QStringList{u"export"_s, file, u"--passphrase-stdin"_s};
    const QStringList imported = cmd + QStringList{u"import"_s, file, u"--passphrase-stdin"_s};
    if (crypto)
        QCOMPARE(run(exported, false, phrase).exit, int(cli::Ok));
    broken = true;
    verifyError(run(cmd + QStringList{u"add"_s, u"Box"_s}, false, u"11223344\n"_s), cli::Failed, u"password"_s);
    verifyError(run(cmd + QStringList{u"remove"_s, u"Shelf"_s, u"--confirm"_s, u"password-remove"_s}, false),
                cli::Failed, u"password"_s);
    if (crypto) {
        verifyError(run(imported, false, phrase), cli::Failed, u"password"_s);
        QVERIFY(QFile::remove(file));
        verifyError(run(exported, false, phrase), cli::Failed, u"password"_s);
        QVERIFY(!QFile::exists(file));
    }
    QCOMPARE(secrets.size(), 1);
}

void TestCli::raw()
{
    FakeClassic tag(64);
    m_reader->tag = [&](const QJsonObject &cmd) { return tag.handle(cmd); };
    // Always needs its --confirm
    Run r = run({u"--json"_s, u"reader"_s, u"send"_s, uR"({"cmd":"select"})"_s});
    verifyError(r, cli::Refused, u"declined"_s);
    QVERIFY(r.json.value(u"message"_s).toString().contains(u"--confirm reader-send"_s));
    QCOMPARE(m_reader->commands.count(u"select"_s), 0);
    // Sent as given, first reply
    r = run({u"--json"_s, u"reader"_s, u"send"_s, uR"({"cmd":"select"})"_s, u"--confirm"_s, u"reader-send"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    const QJsonObject reply = r.json.value(u"result"_s).toObject().value(u"reply"_s).toObject();
    QCOMPARE(reply.value(u"status"_s).toString(), u"ok"_s);
    QCOMPARE(reply.value(u"uid"_s).toString(), u"3A1C6DAE"_s);
    QCOMPARE(m_reader->sent.last(), (QJsonObject{{u"cmd"_s, u"select"_s}}));
    // "-": from stdin
    r = run({u"--json"_s, u"reader"_s, u"send"_s, u"-"_s, u"--confirm"_s, u"reader-send"_s}, true,
            uR"({"cmd":"field","on":true})"_s + u'\n');
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(m_reader->sent.last().value(u"cmd"_s).toString(), u"field"_s);
    QVERIFY(!r.err.contains(u"JSON command"_s));
    // In a terminal it is asked for
    r = run({u"--json"_s, u"reader"_s, u"send"_s, u"-"_s, u"--confirm"_s, u"reader-send"_s}, true,
            uR"({"cmd":"field","on":false})"_s + u'\n', true);
    QCOMPARE(r.exit, int(cli::Ok));
    QVERIFY(r.err.contains(u"JSON command: "_s));
    QCOMPARE(m_reader->sent.last(), (QJsonObject{{u"cmd"_s, u"field"_s}, {u"on"_s, false}}));
    // A refusal never shows a password
    r = run({u"--json"_s, u"reader"_s, u"send"_s, u"-"_s}, true, uR"({"cmd":"ntagread","pwd":"5A6B7C8D"})"_s + u'\n');
    verifyError(r, cli::Refused, u"declined"_s);
    QVERIFY2(!r.err.contains(u"5A6B7C8D"_s) && !r.out.contains(u"5A6B7C8D"_s), qPrintable(r.err + r.out));
    // Error replies are results too
    m_reader->tag = nullptr;
    r = run({u"--json"_s, u"reader"_s, u"send"_s, uR"({"cmd":"select"})"_s, u"--confirm"_s, u"reader-send"_s});
    QCOMPARE(r.exit, int(cli::Ok));
    QCOMPARE(r.json.value(u"result"_s).toObject().value(u"reply"_s).toObject()
                 .value(u"code"_s).toString(),
             u"no_tag"_s);
    // Not a JSON object, missing argument
    for (const QString &bad : {u"not json"_s, u"[1,2]"_s, u""_s})
        verifyError(run({u"--json"_s, u"reader"_s, u"send"_s, bad, u"--confirm"_s, u"reader-send"_s}), cli::Usage,
                    u"invalid_argument"_s);
    verifyError(run({u"--json"_s, u"reader"_s, u"send"_s}), cli::Usage, u"missing_argument"_s);
}

QTEST_GUILESS_MAIN(TestCli)
#include "tst_cli.moc"

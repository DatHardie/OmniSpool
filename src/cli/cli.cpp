#include "cli.h"

#include "core/bambuclone.h"
#include "core/bamburead.h"
#include "core/corebridge.h"
#include "core/databases.h"
#include "core/databasesender.h"
#include "core/databaseupdate.h"
#include "core/exportcrypto.h"
#include "core/filamentcheck.h"
#include "core/filamentdb.h"
#include "core/firmwareflasher.h"
#include "core/firmwareupdate.h"
#include "core/hardware.h"
#include "core/networklink.h"
#include "core/networkreader.h"
#include "core/ntagread.h"
#include "core/openprinttagread.h"
#include "core/openprinttagwrite.h"
#include "core/openspoolread.h"
#include "core/openspoolwrite.h"
#include "core/passwordstore.h"
#include "core/passwordtransfer.h"
#include "core/processtracker.h"
#include "core/protocol.h"
#include "core/rawcommand.h"
#include "core/readeraction.h"
#include "core/readerconnection.h"
#include "core/readersearch.h"
#include "core/readerwifi.h"
#include "core/sectorscan.h"
#include "core/spoolmanlink.h"
#include "core/spoolmantransfer.h"
#include "core/taganalyzer.h"
#include "core/tagcloneflow.h"
#include "core/tagreport.h"
#include "core/tigertag.h"
#include "core/tigertagdb.h"
#include "core/tigertagread.h"
#include "core/tigertagwrite.h"
#include "core/tagreset.h"
#include "core/tagresetflow.h"
#include "core/type5write.h"

#include <QCommandLineParser>
#include <QFile>
#include <QFileInfo>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QJsonArray>
#include <QJsonDocument>
#include <QScopeGuard>
#include <QSettings>
#include <QSerialPortInfo>
#include <QTextStream>
#include <QTimer>

#include <atomic>
#include <csignal>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <utility>

#ifdef Q_OS_WIN
#include <qt_windows.h>
#include <io.h>
#define OMNISPOOL_ISATTY(fd) _isatty(fd)
#else
#include <fcntl.h>
#include <termios.h>
#include <unistd.h>
#define OMNISPOOL_ISATTY(fd) isatty(fd)
#endif
#include <cstdio>

using namespace Qt::StringLiterals;

namespace cli {

namespace {

// Longest one command may run
constexpr int FlowLimitMs = 30 * 60 * 1000;
// Between two lines of progress
constexpr int ProgressMs = 2000;
// Greeting, its timeout and the subscription
constexpr int ConnectLimitMs = ReaderConnection::GreetingDelayMs
                               + 2 * ReaderConnection::GreetingTimeoutMs + 2000;
constexpr int NetworkLimitMs = 60000; // the keychain may ask

// Wait for a tag unless told otherwise, PROTOCOL.md
constexpr int DefaultTagWaitMs = 10000;
// Time to swap two tags by hand
constexpr int SwapWaitMs = 60000;
// One look for the next tag
constexpr int SwapLookMs = 300;
// A badly placed source misses single looks
constexpr int SwapMisses = 3;
// Below the limit of a flow
constexpr int MaxReplyTimeoutMs = 10 * 60 * 1000;

struct Outcome
{
    int exit = Ok;
    QString code; // empty on success
    QString message;
    bool logged = false; // message already on stderr
    QJsonObject result;
    QStringList lines; // text output
};

std::function<std::unique_ptr<SecretBackend>()> &secretsFactory()
{
    static std::function<std::unique_ptr<SecretBackend>()> factory;
    return factory;
}

std::unique_ptr<SecretBackend> systemSecrets()
{
    return secretsFactory() ? secretsFactory()() : SecretBackend::createSystemBackend();
}

// Runs the event loop until done() or limit
bool waitUntil(const std::function<bool()> &done, int limitMs)
{
    if (done())
        return true;
    QEventLoop loop;
    QTimer poll;
    poll.setInterval(10);
    QObject::connect(&poll, &QTimer::timeout, &loop, [&] {
        if (done())
            loop.quit();
    });
    QTimer limit;
    limit.setSingleShot(true);
    QObject::connect(&limit, &QTimer::timeout, &loop, &QEventLoop::quit);
    poll.start();
    limit.start(limitMs);
    loop.exec();
    return done();
}

// Set by the handler, 0: none
std::atomic<int> g_stopSignal{0};

void noteSignal(int number)
{
    if (g_stopSignal.exchange(number) == 0)
        return;
    // The second one ends the program
    std::signal(number, SIG_DFL);
    std::raise(number);
}

// Own handler for Ctrl+C and kill
class StopHandler
{
public:
    explicit StopHandler(void (*handler)(int), std::initializer_list<int> numbers = {SIGINT, SIGTERM})
    {
        for (const int number : numbers) {
            m_before.append({number, std::signal(number, handler)});
            if (m_before.last().second == SIG_IGN) // the caller wants it so
                std::signal(number, SIG_IGN);
        }
    }
    ~StopHandler()
    {
        for (const auto &[number, handler] : std::as_const(m_before))
            std::signal(number, handler);
    }
    Q_DISABLE_COPY_MOVE(StopHandler)

private:
    QList<std::pair<int, void (*)(int)>> m_before;
};

// Whether the terminal shows what is typed
void setEcho(bool on)
{
#ifdef Q_OS_WIN
    const HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    DWORD mode = 0;
    if (GetConsoleMode(input, &mode))
        SetConsoleMode(input, on ? mode | ENABLE_ECHO_INPUT : mode & ~DWORD(ENABLE_ECHO_INPUT));
#else
    termios mode{};
    if (tcgetattr(STDIN_FILENO, &mode) != 0)
        return;
    if (on)
        mode.c_lflag |= tcflag_t(ECHO);
    else
        mode.c_lflag &= ~tcflag_t(ECHO);
    tcsetattr(STDIN_FILENO, TCSANOW, &mode);
#endif
}

// Seen also with stderr redirected
bool writeTerminal(const QString &text)
{
#ifdef Q_OS_WIN
    const HANDLE terminal = CreateFileW(L"CONOUT$", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                        nullptr, OPEN_EXISTING, 0, nullptr);
    if (terminal == INVALID_HANDLE_VALUE)
        return false;
    DWORD written = 0;
    const bool ok = WriteConsoleW(terminal, text.utf16(), DWORD(text.size()), &written, nullptr) != 0;
    CloseHandle(terminal);
    return ok;
#else
    const char *name = ttyname(STDIN_FILENO);
    const int terminal = name ? ::open(name, O_WRONLY | O_NOCTTY) : -1;
    if (terminal < 0)
        return false;
    const QByteArray bytes = text.toUtf8();
    const bool ok = ::write(terminal, bytes.constData(), size_t(bytes.size())) == bytes.size();
    ::close(terminal);
    return ok;
#endif
}

// Else the terminal would stay silent
void endHidden(int number)
{
    setEcho(true);
    std::signal(number, SIG_DFL);
    std::raise(number);
}

// Ctrl+C or kill cancels; the reader stays usable
template<typename Flow>
void waitForFlash(Flow &flow, const bool &done)
{
    g_stopSignal = 0;
    const StopHandler handler(noteSignal);
    bool cancelled = false;
    waitUntil([&] {
        if (g_stopSignal != 0 && !std::exchange(cancelled, true))
            flow.cancel();
        return done;
    }, FlowLimitMs);
}

Outcome failure(int exit, const QString &code, const QString &message, bool logged = false)
{
    Outcome o;
    o.exit = exit;
    o.code = code.isEmpty() ? proto::str(osc::code::Failed) : code; // empty means success
    o.message = message;
    o.logged = logged;
    return o;
}

// Board refusals: documented codes
Outcome boardFailure(const QString &code, const QString &message, bool logged = false)
{
    return code == u"wrong_board"_s ? failure(Usage, proto::str(SP_ERR_INVALID_ARGUMENT), message, logged)
                                    : failure(ReaderProblem, u"not_supported"_s, message, logged);
}

int exitFor(const QString &code)
{
    // The reader is the problem, not the tag
    static const QStringList reader{u"connect_failed"_s, u"not_identified"_s,
                                    u"firmware_too_old"_s, u"not_supported"_s, u"no_reader"_s,
                                    proto::str(osc::code::NoAnswer), u"unexpected_reply"_s, proto::str(SP_ERR_BUSY)};
    // Flows use these only before the first write
    static const QStringList refused{proto::str(osc::gate::Refused), proto::str(osc::code::Declined),
                                     u"tag_mismatch"_s, u"not_possible"_s, u"password_needed"_s,
                                     u"not_protected"_s, u"not_linked"_s, u"not_accepted"_s};
    if (refused.contains(code))
        return Refused;
    if (code == proto::str(SP_ERR_INVALID_ARGUMENT))
        return Usage;
    return reader.contains(code) ? ReaderProblem : Failed;
}

// All question IDs, part of the interface
const QStringList &questionIds()
{
    static const QStringList ids{u"lock-permanent"_s, u"magic-cuid"_s, u"magic-fuid"_s,
                                 u"magic-ufuid"_s, u"reset"_s, u"reset-unrecoverable"_s,
                                 u"plain-http"_s, u"spoolman-move"_s, u"spoolman-unlink"_s,
                                 u"firmware-flash"_s, u"password-remove"_s,
                                 u"reader-send"_s, u"block-write"_s, u"tag-clone"_s,
                                 u"openprinttag-overwrite"_s, u"password-send"_s, u"ntag-cc"_s,
                                 u"protection-remove"_s, u"openprinttag-replace"_s,
                                 u"magic-overwrite"_s, u"tigertag-overwrite"_s,
                                 u"tigertag-signed"_s, u"openspool-overwrite"_s,
                                 u"sector-scan"_s, u"spoolman-send"_s};
    return ids;
}

// Questions that never get a yes by prompt
const QStringList &alwaysConfirm()
{
    static const QStringList ids = [] {
        QStringList final;
        for (const QString &id : questionIds()) {
            // A raw frame can do anything
            if (osc::isFinal(id.toStdString()) || id == u"reader-send"_s)
                final << id;
        }
        return final;
    }();
    return ids;
}

// Answers from --confirm or the terminal
class CliAsker : public Asker
{
public:
    CliAsker(const QStringList &confirmed, QTextStream &err, QTextStream *terminal)
        : m_confirmed(confirmed)
        , m_err(err)
        , m_terminal(terminal)
    {
    }
    void ask(const Question &question, std::function<void(bool)> answer) override
    {
        // Unlisted: --confirm could never allow it
        if (!questionIds().contains(question.id)) {
            unlisted = true;
            declined << question.id;
            answer(false);
            return;
        }
        // Always: the text may name a second effect
        m_err << question.title << u"\n"_s << question.text << u"\n"_s;
        m_err.flush();
        if (m_confirmed.contains(question.id)) {
            answer(true);
            return;
        }
        if (m_terminal && !alwaysConfirm().contains(question.id)) {
            m_err << QCoreApplication::translate("Cli", "Answer y for yes: ");
            m_err.flush();
            const QString reply = m_terminal->readLine().trimmed().toLower();
            if (reply == u"y"_s || reply == u"yes"_s
                || reply == QCoreApplication::translate("Cli", "y")) {
                answer(true);
                return;
            }
        }
        declined << question.id;
        answer(false);
    }
    QStringList declined;
    bool unlisted = false; // the last declined ID is unknown

private:
    QStringList m_confirmed;
    QTextStream &m_err;
    QTextStream *m_terminal;
};

// No answer or an error status
bool isError(const QJsonObject &response)
{
    return response.isEmpty()
           || response.value(proto::str(SP_KEY_STATUS)).toString() == proto::str(SP_ST_ERROR);
}

// "key: value" lines of a flat JSON object
QStringList keyLines(const QJsonObject &o)
{
    QStringList lines;
    for (auto it = o.begin(); it != o.end(); ++it) {
        if (it->isObject() || it->isArray())
            continue;
        lines << u"%1: %2"_s.arg(it.key(), it->toVariant().toString());
    }
    return lines;
}

// null: nothing known
QJsonValue countJson(int value)
{
    return value > 0 ? QJsonValue(value) : QJsonValue(QJsonValue::Null);
}

QJsonObject filamentJson(int id, const QString &name, const QString &vendor, const QString &material,
                         const QString &colorHex)
{
    return {{u"id"_s, countJson(id)},
            {u"name"_s, tagreport::textJson(name)},
            {u"vendor"_s, tagreport::textJson(vendor)},
            {u"material"_s, tagreport::textJson(material)},
            {u"color_hex"_s, tagreport::textJson(colorHex)}};
}

QJsonObject spoolJson(const SpoolmanSpool &s)
{
    return {{u"id"_s, s.id},
            {u"filament"_s, filamentJson(s.filamentId, s.filament, s.vendor, s.material, s.colorHex)},
            {u"remaining_weight"_s, s.remainingWeight ? QJsonValue(*s.remainingWeight)
                                                      : QJsonValue(QJsonValue::Null)},
            {u"archived"_s, s.archived},
            {u"tags"_s, QJsonArray::fromStringList(s.tags)}};
}

QString spoolLine(const SpoolmanSpool &s)
{
    QStringList name{s.vendor, s.filament};
    name.removeAll(QString());
    const QString weight =
        s.remainingWeight ? u"%1 g"_s.arg(QString::number(*s.remainingWeight, 'f', 0)) : QString();
    return QStringList{QString::number(s.id), name.join(u" - "_s), s.material, s.colorHex, weight,
                       s.tags.join(u", "_s)}
        .join(u'\t');
}

QJsonValue holderJson(const SpoolmanClient::Holder &h)
{
    if (h.spoolId > 0)
        return QJsonObject{{u"spool_id"_s, h.spoolId}};
    if (h.filamentId > 0)
        return QJsonObject{{u"filament_id"_s, h.filamentId}};
    return QJsonValue::Null;
}

// Stable JSON names, never translated
QString storedKey(BambuRead::Stored stored)
{
    switch (stored) {
    case BambuRead::Stored::NotSaved:
        return u"not_saved"_s;
    case BambuRead::Stored::Saved:
        return u"saved"_s;
    case BambuRead::Stored::AlreadyStored:
        return u"already_stored"_s;
    case BambuRead::Stored::Differs:
        return u"differs"_s;
    case BambuRead::Stored::SaveFailed:
        return u"save_failed"_s;
    }
    return {};
}

QString methodKey(osc::tagclone::Method method)
{
    switch (method) {
    case osc::tagclone::Method::Memory:
        return u"memory"_s;
    case osc::tagclone::Method::Cuid:
        return u"cuid"_s;
    case osc::tagclone::Method::Fuid:
        return u"fuid"_s;
    case osc::tagclone::Method::Gen1:
        return u"gen1"_s;
    case osc::tagclone::Method::Gen4Gtu:
        return u"gen4"_s;
    }
    return {};
}

QString pathKey(osc::tagid::ClonePath path)
{
    using Path = osc::tagid::ClonePath;
    switch (path) {
    case Path::None:
        return u"none"_s;
    case Path::Unknown:
        return u"unknown"_s;
    case Path::Cuid:
        return u"cuid"_s;
    case Path::Fuid:
        return u"fuid"_s;
    case Path::Ufuid:
        return u"ufuid"_s;
    case Path::Gen4Gtu:
        return u"gen4"_s;
    }
    return {};
}

QString amsKey(osc::bambu::Ams ams)
{
    using Ams = osc::bambu::Ams;
    switch (ams) {
    case Ams::NotChecked:
        return u"not_checked"_s;
    case Ams::Safe:
        return u"safe"_s;
    case Ams::Writable:
        return u"writable"_s;
    case Ams::NoResult:
        return u"no_result"_s;
    case Ams::Skipped:
        return u"skipped"_s;
    }
    return {};
}

// The session password first, else the saved one
PasswordStore::Fetch sessionFirst(PasswordStore &store, const NtagPassword &session)
{
    return [&store, session](const QString &name, PasswordStore::Fetched done) {
        if (session.isValid() && name == session.name)
            done(true, session, {});
        else
            store.fetch(name, std::move(done));
    };
}

class Runner
{
    Q_DECLARE_TR_FUNCTIONS(Cli)

public:
    Runner(QTextStream &out, QTextStream &err, QIODevice *device, QTextStream *in, bool terminal)
        : m_out(out)
        , m_err(err)
        , m_device(device)
        , m_in(in)
        , m_tty(terminal)
    {
        QObject::connect(&m_conn, &ReaderConnection::logMessage, [this](const QString &t) { log(t); });
        // Prompts only if seen and answered
        if (!m_in) {
            m_stdin.reset(new QTextStream(stdin));
            m_in = m_stdin.get();
            m_hide = OMNISPOOL_ISATTY(fileno(stdin));
            m_tty = m_hide && OMNISPOOL_ISATTY(fileno(stderr));
        }
    }

    int run(const QStringList &arguments);

private:
    // No: the command connects itself, or never
    enum class Reader { No, Yes, AnyFirmware };
    struct Command
    {
        QString name;
        Reader reader;
        Outcome (Runner::*handler)();
        QStringList options; // besides generalOptions()
        QString argument;    // placeholder of the positional argument
    };
    static const QList<Command> &commands();
    // Valid for every command
    static const QStringList &generalOptions();
    static QStringList optionNames();

    void log(const QString &text)
    {
        m_err << text << '\n';
        m_err.flush();
    }
    int finish(const QString &command, const Outcome &outcome);
    Outcome connectReader(bool anyFirmware = false);
    Outcome connectNetwork();
    // For a person who types, else nothing
    void prompt(const QString &text);
    // Line from stdin; what: prompt in a terminal
    QString readSecret(const QString &what);
    // New password: typed again in a terminal
    Outcome repeatSecret(const std::function<bool(const QString &)> &same);
    // Ctrl+C or kill stops between two writes
    void waitForWrite(const bool &done);
    QJsonObject send(const QString &description, const QJsonObject &command);
    Outcome readerError(const QJsonObject &response);
    Outcome notSupported(const QString &message);
    // start() refused; the connection logged why
    // error: the flow told why instead
    Outcome notStarted(const QString &error = {});
    // Same text for the same situation
    static QString failureText(const QString &code, const QString &text);
    // error empty: the connection logged it
    Outcome flowFailure(const QString &code, const QString &message, const QString &error);
    // Not confirmed: which --confirm is missing
    Outcome declined(const CliAsker &asker, const QString &code, const QString &message);
    void logHint(const Hint &hint);
    bool readData(OpenSpoolData *data, QString *error);
    // --data as JSON object
    bool readJson(QJsonObject *in, QString *error);
    // --data for openprinttag write
    bool readOptData(opt::Request *request, QString *error);
    // Password from --password or --password-stdin
    Outcome readPassword(PasswordStore &store, NtagPassword *session, QString *name);
    // --protect password: given, and a typed one protects
    Outcome checkNewPassword(TagProtection protection, const NtagPassword &session, const QString &name);
    // Digits that fit, typed again in a terminal
    Outcome checkTyped(const NtagPassword &typed);
    // UID from --uid or the reader's tag
    QString tagUid(Outcome *failed);
    // Server, user, password as saved by the app
    void setUpSpoolman(SpoolmanLink &link, SecretBackend &secrets);
    Outcome spoolmanFailure(const CliAsker &asker, const SpoolmanLink::Result &r);
    SpoolmanLink::Result waitFor(const std::function<void(SpoolmanLink::Done)> &step);

    Outcome version();
    Outcome capabilities();
    Outcome ports();
    Outcome readerInfo();
    Outcome tagInfo();
    Outcome tagAnalyse();
    Outcome classicScan();
    Outcome type2Details();
    Outcome type5Details();
    Outcome type5Write();
    Outcome openSpoolRead();
    Outcome bambuRead();
    Outcome bambuKeys();
    Outcome readProtection(TagProtection *protection); // --protect
    Outcome openSpoolWrite();
    Outcome openSpoolUnprotect();
    Outcome openPrintTagRead();
    Outcome openPrintTagWrite();
    Outcome openPrintTagUnprotect();
    // Shared by write and unprotect
    Outcome runOpenPrintTagWrite(const opt::Request &request);
    Outcome tigerTagRead();
    Outcome tigerTagWrite();
    Outcome tigerTagProducts();
    Outcome tigerTagLists();
    Outcome databaseStatus();
    Outcome databaseUpdate();
    Outcome databaseSend();
    // Of the argument; empty: unknown, see failed
    QList<Databases::Kind> databaseKinds(Outcome *failed) const;
    // Waits for update or send, shows its progress
    Outcome runTransfer(DatabaseTransfer &transfer, const std::function<Outcome()> &start);
    static QJsonObject databaseJson(const Databases &all, Databases::Kind kind);
    static Outcome noDatabase(Databases::Kind kind);
    Outcome tagReset();
    Outcome tagClone();
    // Source gone, next tag there; empty code: yes
    Outcome waitForSwap(const QString &sourceUid);
    Outcome bambuClone();
    Outcome spoolmanCheck();
    Outcome spoolmanList();
    Outcome spoolmanLink();
    Outcome spoolmanUnlink();
    Outcome spoolmanFind();
    Outcome spoolmanSend();
    Outcome firmwareCheck();
    Outcome firmwareFlash();
    Outcome wifiStatus();
    Outcome wifiJoin();
    Outcome wifiForget();
    Outcome wifiSearch();
    Outcome wifiProtect();
    Outcome wifiUnprotect();
    struct WifiAnswer
    {
        ReaderWifi::Network network;
        int firmware = 0; // 0: not told
        qint64 bytes = 0;
    };
    // One reader step; can: its firmware offers it
    Outcome waitForWifi(bool (*can)(const ReaderInfo &), const std::function<bool(ReaderWifi &)> &step,
                        WifiAnswer *answer);
    static QJsonObject networkJson(const ReaderWifi::Network &network);
    Outcome askWeb(WifiAnswer *answer);
    Outcome webFlash();
    bool usesWeb() const { return m_values.contains(u"release"_s) || m_values.contains(u"url"_s); }
    Outcome unknownBoard(const QString &id);
    // Several or no board fits
    Outcome boardNeeded(const QStringList &ids);
    Outcome passwordsList();
    Outcome passwordsAdd();
    Outcome passwordsRemove();
    Outcome passwordsExport();
    Outcome passwordsImport();
    Outcome passwordsSend();
    Outcome readerSend();

    QTextStream &m_out;
    QTextStream &m_err;
    QIODevice *m_device;
    QTextStream *m_in;
    std::unique_ptr<QTextStream> m_stdin;
    bool m_tty = false;
    bool m_hide = false; // stdin shows what is typed
    ReaderConnection m_conn;
    bool m_json = false;
    QString m_port;
    std::optional<QString> m_readerPassword; // of a reader in the network
    QString m_uid; // normalized, empty: any tag
    int m_waitMs = 0; // --wait, 0: not given
    bool m_save = true;
    QStringList m_confirm;
    QMap<QString, QString> m_values; // other options by name
    QStringList m_args;              // positional arguments of the command
};

const QList<Runner::Command> &Runner::commands()
{
    static const QStringList reader{u"reader-setting"_s};
    static const QStringList tag = reader + QStringList{u"uid"_s, u"wait"_s};
    static const QStringList password{u"password"_s, u"password-stdin"_s};
    static const QStringList data{u"data"_s,     u"type"_s,     u"brand"_s,      u"color-hex"_s,
                                  u"min-temp"_s, u"max-temp"_s, u"color-name"_s, u"material"_s,
                                  u"weight"_s,   u"diameter"_s, u"note"_s,       u"protect"_s};
    static const QStringList server{u"server"_s, u"user"_s, u"spoolman-password-stdin"_s};
    static const QStringList passphrase{u"passphrase-stdin"_s};
    // Names are part of the interface
    static const QList<Command> list{
        {u"version"_s, Reader::No, &Runner::version, {}, {}},
        {u"capabilities"_s, Reader::No, &Runner::capabilities, {}, {}},
        {u"ports"_s, Reader::No, &Runner::ports, {}, {}},
        {u"reader info"_s, Reader::AnyFirmware, &Runner::readerInfo, reader, {}},
        {u"reader send"_s, Reader::No, &Runner::readerSend, reader, u"<json|->"_s},
        {u"tag info"_s, Reader::Yes, &Runner::tagInfo, tag, {}},
        {u"tag analyse"_s, Reader::Yes, &Runner::tagAnalyse, tag, {}},
        {u"tag reset"_s, Reader::Yes, &Runner::tagReset, tag, {}},
        {u"tag clone"_s, Reader::No, &Runner::tagClone, tag + QStringList{u"source-uid"_s}, {}},
        {u"classic scan"_s, Reader::Yes, &Runner::classicScan, tag, {}},
        {u"type2 details"_s, Reader::Yes, &Runner::type2Details, tag, {}},
        {u"type5 details"_s, Reader::Yes, &Runner::type5Details, tag, {}},
        {u"type5 write"_s, Reader::No, &Runner::type5Write,
         tag + QStringList{u"block"_s, u"hex"_s}, {}},
        {u"openspool read"_s, Reader::Yes, &Runner::openSpoolRead, tag, {}},
        {u"openspool write"_s, Reader::No, &Runner::openSpoolWrite, tag + data + password, {}},
        {u"openspool unprotect"_s, Reader::No, &Runner::openSpoolUnprotect, tag + password, {}},
        {u"openprinttag read"_s, Reader::Yes, &Runner::openPrintTagRead, tag, {}},
        {u"openprinttag write"_s, Reader::No, &Runner::openPrintTagWrite,
         tag + QStringList{u"data"_s, u"clear"_s, u"protect"_s} + password, {}},
        {u"openprinttag unprotect"_s, Reader::No, &Runner::openPrintTagUnprotect, tag + password, {}},
        {u"tigertag read"_s, Reader::Yes, &Runner::tigerTagRead, tag, {}},
        {u"tigertag write"_s, Reader::No, &Runner::tigerTagWrite, tag + QStringList{u"data"_s}, {}},
        {u"tigertag products"_s, Reader::No, &Runner::tigerTagProducts, {u"brand"_s}, {}},
        {u"tigertag lists"_s, Reader::No, &Runner::tigerTagLists, {}, {}},
        {u"database status"_s, Reader::No, &Runner::databaseStatus, {}, {}},
        {u"database update"_s, Reader::No, &Runner::databaseUpdate, {}, u"<name|all>"_s},
        {u"database send"_s, Reader::No, &Runner::databaseSend, {}, u"<name|all>"_s},
        {u"bambu read"_s, Reader::Yes, &Runner::bambuRead, tag + QStringList{u"no-save"_s}, {}},
        {u"bambu clone"_s, Reader::No, &Runner::bambuClone,
         tag + QStringList{u"dump"_s, u"material"_s, u"variant"_s}, {}},
        {u"bambu keys"_s, Reader::No, &Runner::bambuKeys, {u"uid"_s}, {}},
        {u"spoolman check"_s, Reader::No, &Runner::spoolmanCheck, server, {}},
        {u"spoolman list"_s, Reader::No, &Runner::spoolmanList,
         server + QStringList{u"archived"_s}, {}},
        {u"spoolman link"_s, Reader::No, &Runner::spoolmanLink,
         server + tag + QStringList{u"spool"_s}, {}},
        {u"spoolman unlink"_s, Reader::No, &Runner::spoolmanUnlink,
         server + QStringList{u"spool"_s}, {}},
        {u"spoolman find"_s, Reader::No, &Runner::spoolmanFind, server + tag, {}},
        {u"spoolman send"_s, Reader::No, &Runner::spoolmanSend, server, {}},
        {u"firmware check"_s, Reader::AnyFirmware, &Runner::firmwareCheck, {u"board"_s, u"release"_s, u"url"_s}, {}},
        {u"firmware flash"_s, Reader::No, &Runner::firmwareFlash, {u"board"_s, u"file"_s, u"release"_s, u"url"_s}, {}},
        {u"wifi status"_s, Reader::Yes, &Runner::wifiStatus, {}, {}},
        {u"wifi join"_s, Reader::No, &Runner::wifiJoin, {u"ssid"_s, u"wifi-password-stdin"_s}, {}},
        {u"wifi forget"_s, Reader::Yes, &Runner::wifiForget, {}, {}},
        {u"wifi search"_s, Reader::No, &Runner::wifiSearch, {}, {}},
        {u"wifi protect"_s, Reader::No, &Runner::wifiProtect, {}, {}},
        {u"wifi unprotect"_s, Reader::Yes, &Runner::wifiUnprotect, {}, {}},
        {u"passwords list"_s, Reader::No, &Runner::passwordsList, {}, {}},
        {u"passwords add"_s, Reader::No, &Runner::passwordsAdd, {u"generate"_s}, u"<name>"_s},
        {u"passwords remove"_s, Reader::No, &Runner::passwordsRemove, {}, u"<name>"_s},
        {u"passwords export"_s, Reader::No, &Runner::passwordsExport,
         passphrase + QStringList{u"for-device"_s}, u"<file>"_s},
        {u"passwords import"_s, Reader::No, &Runner::passwordsImport, passphrase, u"<file>"_s},
        {u"passwords send"_s, Reader::No, &Runner::passwordsSend, {u"password"_s, u"all"_s}, {}},
    };
    return list;
}

const QStringList &Runner::generalOptions()
{
    static const QStringList names{u"help"_s, u"port"_s, u"json"_s, u"reply-timeout"_s, u"confirm"_s,
                                   u"reader-password-stdin"_s};
    return names;
}

QStringList Runner::optionNames()
{
    QStringList names = generalOptions();
    for (const Command &c : commands())
        names << c.options;
    names.removeDuplicates();
    return names;
}

int Runner::run(const QStringList &arguments)
{
    m_json = arguments.contains(u"--json"_s);
    QCommandLineParser parser;
    parser.setApplicationDescription(tr("Command-line interface of OmniSpool. Commands:")
                                     + u"\n  "_s);
    const QCommandLineOption help({u"h"_s, u"help"_s}, tr("Show this help."));
    const QCommandLineOption port({u"p"_s, u"port"_s},
                                  tr("Serial port of the reader, e.g. /dev/ttyUSB0 or COM3; wifi, wifi:NAME or "
                                     "wifi:ADDRESS for a reader in the network."),
                                  tr("name"));
    const QCommandLineOption json(u"json"_s, tr("Print the result as one JSON object."));
    const QCommandLineOption timeout(u"reply-timeout"_s,
                                     tr("Milliseconds to wait for each reader reply, besides the "
                                        "wait for a tag (default 120000)."), tr("ms"));
    const QCommandLineOption wait(u"wait"_s, tr("Milliseconds to wait for a tag, 100 to 60000 "
                                                "(default 10000)."), tr("ms"));
    const QCommandLineOption uid(u"uid"_s, tr("UID in hex: only this tag, any other one is refused."),
                                 tr("hex"));
    const QCommandLineOption noSave(u"no-save"_s, tr("Do not save the dump (bambu read)."));
    const QCommandLineOption confirm(u"confirm"_s, tr("Answer yes to this question (ID, repeatable)."),
                                     tr("id"));
    const QCommandLineOption passwordStdin(u"password-stdin"_s,
                                           tr("Read a password from stdin (12 hex: PWD and "
                                              "PACK, or 8 with PACK 0000)."));
    const QCommandLineOption spoolmanPasswordStdin(
        u"spoolman-password-stdin"_s, tr("Read the Spoolman password from stdin."));
    const QCommandLineOption archived(u"archived"_s, tr("Include archived spools."));
    const QCommandLineOption generate(u"generate"_s, tr("Create a random password (passwords add)."));
    const QCommandLineOption passphraseStdin(
        u"passphrase-stdin"_s, tr("Read the export password from stdin (passwords export/import)."));
    const QCommandLineOption forDevice(
        u"for-device"_s, tr("A file the display device can import (passwords export)."));
    const QCommandLineOption all(u"all"_s, tr("Every saved password (passwords send)."));
    const QCommandLineOption clear(u"clear"_s, tr("New spool: empty main and aux first "
                                                  "(openprinttag write)."));
    const QCommandLineOption release(u"release"_s, tr("The firmware of the latest release on GitHub; the reader "
                                                      "loads it over Wi-Fi (firmware check/flash)."));
    const QCommandLineOption wifiPasswordStdin(
        u"wifi-password-stdin"_s, tr("Read the Wi-Fi password from stdin; without: an open network (wifi join)."));
    const QCommandLineOption readerPasswordStdin(
        u"reader-password-stdin"_s, tr("Read the access password of a reader in the network from the first line of "
                                       "stdin; for wifi protect the new one."));
    parser.addOptions({help, readerPasswordStdin, port, json, timeout, wait, uid, noSave, confirm, passwordStdin, spoolmanPasswordStdin,
                       archived, generate, passphraseStdin, forDevice, all, clear, release, wifiPasswordStdin});
    // Options with a value, kept by name
    const QList<std::pair<QString, QString>> valued{
        {u"data"_s, tr("OpenSpool, OpenPrintTag or TigerTag data as JSON file, - for stdin.")},
        {u"type"_s, tr("Filament type (OpenSpool \"type\").")},
        {u"brand"_s, tr("Brand; for tigertag products as listed by tigertag lists.")},
        {u"color-hex"_s, tr("Color code, 6 hex digits.")},
        {u"min-temp"_s, tr("Lowest nozzle temperature in °C.")},
        {u"max-temp"_s, tr("Highest nozzle temperature in °C.")},
        {u"color-name"_s, tr("Color name.")},
        {u"material"_s, tr("SpoolmanDB material (openspool write) or Bambu material (bambu clone).")},
        {u"weight"_s, tr("Weight in g.")},
        {u"diameter"_s, tr("Diameter in mm.")},
        {u"note"_s, tr("Note.")},
        {u"protect"_s, tr("keep (default), none, password or lock.")},
        {u"password"_s, tr("Name of a saved password.")},
        {u"variant"_s, tr("Bambu type and color as in the app, e.g. \"PLA Basic / Black\".")},
        {u"dump"_s, tr("UID of the Bambu dump to clone.")},
        {u"server"_s, tr("Spoolman server; default: as saved by the app.")},
        {u"user"_s, tr("Spoolman user name; default: as saved by the app.")},
        {u"spool"_s, tr("Spoolman spool ID.")},
        {u"board"_s, tr("Board ID, e.g. esp8266_d1mini; default: as the reader reports.")},
        {u"file"_s, tr("Firmware file instead of the shipped one.")},
        {u"url"_s, tr("Address of a firmware file (.bin); the reader loads it over Wi-Fi (firmware check/flash).")},
        {u"ssid"_s, tr("Name of the Wi-Fi network (wifi join).")},
        {u"source-uid"_s, tr("UID in hex: read only this tag as the source (tag clone).")},
        {u"block"_s, tr("Block number (type5 write).")},
        {u"hex"_s, tr("New bytes of the block in hex (type5 write).")},
        {u"reader-setting"_s, tr("Reader chip, bus and pins before the command, e.g. "
                                 "mfrc522,i2c,addr=40.")},
    };
    QList<QCommandLineOption> valueOptions;
    for (const auto &[name, text] : valued)
        valueOptions << QCommandLineOption(name, text, tr("value"));
    parser.addOptions(valueOptions);
    parser.addPositionalArgument(u"command"_s, tr("One of the commands above."));
    parser.addPositionalArgument(u"argument"_s, tr("Name, file or JSON command, if the command "
                                                   "takes one."), u"[argument]"_s);
    QStringList names;
    for (const Command &c : commands())
        names << (c.name + u' ' + c.argument).trimmed();
    parser.setApplicationDescription(parser.applicationDescription() + names.join(u"\n  "_s));

    if (!parser.parse(arguments)) {
        const bool unknown = !parser.unknownOptionNames().isEmpty();
        return finish({}, failure(Usage, unknown ? u"unknown_option"_s : proto::str(SP_ERR_INVALID_ARGUMENT),
                                  parser.errorText()));
    }
    if (parser.isSet(help)) {
        m_out << parser.helpText();
        m_out.flush();
        return Ok;
    }
    m_json = parser.isSet(json); // not as the value of another option
    // Two-word commands first
    const QStringList words = parser.positionalArguments();
    const Command *command = nullptr;
    qsizetype used = 0;
    for (const Command &c : commands()) {
        const qsizetype n = c.name.count(u' ') + 1;
        if (words.size() >= n && words.mid(0, n).join(u' ') == c.name && n > used) {
            command = &c;
            used = n;
        }
    }
    if (words.isEmpty())
        return finish({}, failure(Usage, u"missing_argument"_s, tr("No command given; see --help.")));
    if (!command)
        return finish({}, failure(Usage, u"unknown_command"_s,
                                  tr("Unknown command: %1").arg(words.join(u' '))));
    const auto invalid = [&](const QString &text) {
        return finish(command->name, failure(Usage, proto::str(SP_ERR_INVALID_ARGUMENT), text));
    };
    // Never ignored: a guard would seem to work
    for (const QString &name : optionNames()) {
        if (parser.isSet(name) && !generalOptions().contains(name) && !command->options.contains(name))
            //: %1 = command, %2 = option
            return invalid(tr("%1 does not use --%2.").arg(command->name, name));
    }
    const QList<std::pair<QString, QString>> exclusive{{u"password"_s, u"password-stdin"_s},
                                                       {u"password"_s, u"all"_s},
                                                       {u"release"_s, u"file"_s},
                                                       {u"release"_s, u"board"_s},
                                                       {u"release"_s, u"url"_s},
                                                       {u"url"_s, u"file"_s},
                                                       {u"url"_s, u"board"_s},
                                                       {u"dump"_s, u"material"_s},
                                                       {u"dump"_s, u"variant"_s}};
    for (const auto &[one, other] : exclusive) {
        if (parser.isSet(one) && parser.isSet(other))
            return invalid(tr("Give either --%1 or --%2.").arg(one, other));
    }
    const qsizetype count = command->argument.isEmpty() ? 0 : 1;
    if (words.size() > used + count)
        return invalid(tr("Unexpected argument: %1").arg(words.at(used + count)));
    if (words.size() < used + count)
        return finish(command->name, failure(Usage, u"missing_argument"_s,
                                             //: %1 = command, %2 = argument, e.g. <file>
                                             tr("%1 needs %2.").arg(command->name, command->argument)));
    m_args = words.mid(used);

    m_port = parser.value(port);
    m_save = !parser.isSet(noSave);
    m_confirm = parser.values(confirm);
    for (const QString &id : m_confirm) {
        if (!questionIds().contains(id))
            return invalid(tr("Unknown question ID: %1").arg(id));
    }
    if (parser.isSet(uid)) {
        m_uid = tagid::typedUid(parser.value(uid));
        if (m_uid.isEmpty())
            return invalid(tr("Invalid UID: %1").arg(parser.value(uid)));
        m_conn.setExpectedUid(m_uid);
    }
    for (const QCommandLineOption &o : valueOptions) {
        if (parser.isSet(o))
            m_values.insert(o.names().first(), parser.value(o));
    }
    for (const QCommandLineOption &o : {passwordStdin, spoolmanPasswordStdin, archived, generate,
                                        passphraseStdin, forDevice, all, clear, release, wifiPasswordStdin}) {
        if (parser.isSet(o))
            m_values.insert(o.names().first(), u"1"_s);
    }
    int replyMs = m_conn.timeout();
    int waitMs = DefaultTagWaitMs;
    bool ok = true;
    if (parser.isSet(timeout)) {
        replyMs = parser.value(timeout).toInt(&ok);
        if (!ok || replyMs <= 0 || replyMs > MaxReplyTimeoutMs)
            return invalid(tr("Invalid timeout: %1").arg(parser.value(timeout)));
    }
    if (parser.isSet(wait)) {
        waitMs = parser.value(wait).toInt(&ok);
        if (!ok || waitMs < 100 || waitMs > 60000) // PROTOCOL.md, "timeout"
            return invalid(tr("Invalid wait time (100 to 60000 ms): %1").arg(parser.value(wait)));
        m_conn.setTagWait(waitMs);
        m_waitMs = waitMs;
    }
    if (parser.isSet(readerPasswordStdin))
        m_readerPassword = readSecret(tr("Access password of the reader"));
    // The reader answers only after its wait
    m_conn.setTimeout(replyMs + waitMs);

    if (command->reader == Reader::Yes || command->reader == Reader::AnyFirmware) {
        const Outcome connected = connectReader(command->reader == Reader::AnyFirmware);
        if (!connected.code.isEmpty())
            return finish(command->name, connected);
    }
    const Outcome outcome = (this->*command->handler)();
    // A new access key goes to the keychain
    waitUntil([this] { return !m_conn.network()->isSaving(); }, NetworkLimitMs);
    m_conn.close();
    return finish(command->name, outcome);
}

int Runner::finish(const QString &command, const Outcome &outcome)
{
    if (m_json) {
        QJsonObject o{{u"cli"_s, Level}, {u"command"_s, command}};
        if (outcome.code.isEmpty()) {
            o.insert(u"status"_s, u"ok"_s);
            o.insert(u"result"_s, outcome.result);
        } else {
            o.insert(u"status"_s, u"error"_s);
            o.insert(u"code"_s, outcome.code);
            o.insert(u"message"_s, outcome.message);
        }
        m_out << QJsonDocument(o).toJson(QJsonDocument::Compact) << '\n';
    } else {
        for (const QString &line : outcome.lines)
            m_out << line << '\n';
        if (!outcome.code.isEmpty() && !outcome.logged && !outcome.message.isEmpty())
            log(tr("Error: %1").arg(outcome.message));
    }
    m_out.flush();
    return outcome.exit;
}

Outcome Runner::connectReader(bool anyFirmware)
{
    if (m_device) {
        m_conn.attachDevice(m_device);
        m_conn.scheduleGreeting();
    } else if (m_port == u"wifi"_s || NetworkReader::isPort(m_port)) {
        if (const Outcome connected = connectNetwork(); !connected.code.isEmpty())
            return connected;
    } else {
        if (m_port.isEmpty())
            return failure(Usage, u"missing_argument"_s,
                           tr("This command needs --port; \"ports\" lists the serial ports."));
        QString error;
        if (!m_conn.open(m_port, &error))
            return failure(ReaderProblem, u"connect_failed"_s,
                           ReaderConnection::openFailedText(m_port, error));
    }
    // Identified and the subscription answered
    if (!waitUntil([this] { return m_conn.readerInfo().isValid() && !m_conn.isBusy(); },
                   ConnectLimitMs))
        return failure(ReaderProblem, u"not_identified"_s, ReaderConnection::notIdentifiedMessage());
    if (!m_conn.readerInfo().isSupported()) {
        // The setting would not reach the reader
        if (anyFirmware && !m_values.contains(u"reader-setting"_s))
            return {};
        return failure(ReaderProblem, u"firmware_too_old"_s, m_conn.notReadyMessage());
    }
    if (!m_values.contains(u"reader-setting"_s))
        return {};
    if (!m_conn.readerInfo().supports(proto::str(SP_CMD_CFG_SET)))
        return notSupported(tr("This board takes no reader setting (8-bit AVR)."));
    const QJsonObject reply = send(tr("Reader setting"), hw::settingCommand(m_values.value(u"reader-setting"_s)));
    if (reply.value(proto::str(SP_KEY_STATUS)).toString() != proto::str(SP_ST_OK))
        return readerError(reply);
    // The ping brings the reader found
    m_conn.refreshIdentity();
    if (!waitUntil([this] { return !m_conn.isBusy() && m_conn.readerInfo().hasChip(); },
                   ConnectLimitMs))
        return failure(ReaderProblem, proto::str(SP_ERR_NO_READER),
                       tr("No reader chip answers with this setting."));
    return {};
}

Outcome Runner::connectNetwork()
{
    if (m_port == u"wifi"_s) {
        ReaderSearch search;
        search.start();
        waitUntil([&] { return !search.isRunning(); }, ConnectLimitMs);
        QStringList ports;
        for (const NetworkReader &reader : search.found())
            ports << NetworkReader::portOf(reader.name);
        if (ports.isEmpty())
            return failure(ReaderProblem, u"connect_failed"_s, tr("No reader found in the network."));
        if (ports.size() > 1)
            return failure(Usage, u"missing_argument"_s,
                           //: %1 = ports, e.g. wifi:omnispool-1a2b3c
                           tr("Several readers are in the network; give one as --port: %1").arg(ports.join(u", "_s)));
        search.found().first().remember(); // the way to it
        m_port = ports.first();
    }
    NetworkLink *link = m_conn.network();
    link->setSecrets(systemSecrets());
    Outcome failed;
    const auto typed = std::make_shared<std::optional<QString>>(m_readerPassword);
    const auto onFailed = QObject::connect(&m_conn, &ReaderConnection::openFailed, [&](const QString &text) {
        failed = failure(ReaderProblem, u"connect_failed"_s, text);
    });
    const auto onPassword = QObject::connect(link, &NetworkLink::passwordNeeded, [&](const QString &name, bool wrong) {
        if (const std::optional<QString> password = std::exchange(*typed, std::nullopt)) {
            link->usePassword(*password);
            return;
        }
        failed = failure(ReaderProblem, proto::str(SP_ERR_LOGIN_NEEDED),
                         wrong ? tr("The access password of %1 is wrong.").arg(name)
                               : tr("%1 needs its access password; give it with --reader-password-stdin.").arg(name));
    });
    m_conn.open(m_port);
    const bool ended = waitUntil([&] { return m_conn.isOpen() || !failed.code.isEmpty(); }, NetworkLimitMs);
    QObject::disconnect(onFailed);
    QObject::disconnect(onPassword);
    if (!ended)
        return failure(ReaderProblem, u"connect_failed"_s, ReaderConnection::noAnswerText());
    return failed;
}

void Runner::prompt(const QString &text)
{
    if (!m_tty && (!m_hide || writeTerminal(text)))
        return;
    m_err << text;
    m_err.flush();
}

QString Runner::readSecret(const QString &what)
{
    prompt(what + u": "_s);
    QString typed;
    if (m_hide) {
#ifdef Q_OS_WIN
        const StopHandler handler(endHidden);
#else
        const StopHandler handler(endHidden, {SIGINT, SIGTERM, SIGQUIT});
#endif
        setEcho(false);
        typed = m_in->readLine();
        setEcho(true);
    } else {
        typed = m_in->readLine();
    }
    prompt(u"\n"_s);
    return typed;
}

Outcome Runner::repeatSecret(const std::function<bool(const QString &)> &same)
{
    if ((!m_tty && !m_hide) || same(readSecret(tr("Repeat the password"))))
        return {};
    return failure(Usage, proto::str(SP_ERR_INVALID_ARGUMENT), PasswordStore::noMatchText());
}

void Runner::waitForWrite(const bool &done)
{
    g_stopSignal = 0;
    // Until the first write, signals end the program
    std::optional<StopHandler> handler;
    const auto onSent = QObject::connect(&m_conn, &ReaderConnection::lineSent, [&](const QByteArray &line) {
        if (!handler && osc::changesTag(corebridge::toJsonObject(QJsonDocument::fromJson(line).object())))
            handler.emplace(noteSignal);
    });
    const auto stop = [this] {
        if (g_stopSignal != 0)
            m_conn.stop();
    };
    // Before the flow sends the next command
    const auto onReply = QObject::connect(&m_conn, &ReaderConnection::messageReceived, stop);
    waitUntil([&] {
        stop();
        return done;
    }, FlowLimitMs);
    QObject::disconnect(onSent);
    QObject::disconnect(onReply);
}

QJsonObject Runner::send(const QString &description, const QJsonObject &command)
{
    ReaderAction action(&m_conn, u"cli"_s);
    QJsonObject reply;
    bool done = false;
    QObject::connect(&action, &ReaderAction::finished, [&](const QJsonObject &r) {
        reply = r;
        done = true;
    });
    if (!action.start(description, command))
        return {};
    waitUntil([&] { return done; }, FlowLimitMs);
    return reply;
}

QString Runner::failureText(const QString &code, const QString &text)
{
    if (code == proto::str(osc::code::NoAnswer))
        return ReaderConnection::noAnswerText();
    return ReaderConnection::shownError({{proto::str(SP_KEY_CODE), code}, {proto::str(SP_KEY_ERROR), text}});
}

Outcome Runner::readerError(const QJsonObject &response)
{
    const QString code = response.isEmpty() ? proto::str(osc::code::NoAnswer) : ReaderConnection::errorCode(response);
    return failure(exitFor(code), code,
                   failureText(code, response.value(proto::str(SP_KEY_ERROR)).toString()), true);
}

Outcome Runner::flowFailure(const QString &code, const QString &message, const QString &error)
{
    return failure(exitFor(code), code, failureText(code, message), error.isEmpty());
}

Outcome Runner::notSupported(const QString &message)
{
    return failure(ReaderProblem, u"not_supported"_s, message);
}

Outcome Runner::notStarted(const QString &error)
{
    const bool logged = error.isEmpty();
    if (!m_conn.isOpen())
        return failure(ReaderProblem, proto::str(osc::code::NoAnswer), ReaderConnection::lostText(),
                       logged || m_conn.isLossTold());
    if (m_conn.inUseMessage().isEmpty() && !m_conn.readerInfo().isValid())
        return failure(ReaderProblem, u"not_identified"_s, ReaderConnection::notIdentifiedMessage(), logged);
    return failure(ReaderProblem, proto::str(SP_ERR_BUSY), logged ? m_conn.blockedMessage() : error, logged);
}

Outcome Runner::version()
{
    Outcome o;
    o.result = {{u"app"_s, QCoreApplication::applicationVersion()},
                {u"cli"_s, Level},
                {u"protocol"_s, SP_PROTOCOL_VERSION}};
    o.lines << tr("OmniSpool %1, command-line interface level %2, reader protocol %3")
                   .arg(QCoreApplication::applicationVersion())
                   .arg(Level)
                   .arg(SP_PROTOCOL_VERSION);
    return o;
}

Outcome Runner::capabilities()
{
    QStringList names;
    QJsonObject options;
    for (const Command &c : commands()) {
        names << c.name;
        options.insert(c.name, QJsonArray::fromStringList(c.options));
    }
    const QJsonObject exits{{u"ok"_s, Ok},
                            {u"failed"_s, Failed},
                            {u"usage"_s, Usage},
                            {u"refused"_s, Refused},
                            {u"reader"_s, ReaderProblem}};
    Outcome o;
    o.result = {{u"cli"_s, Level},
                {u"commands"_s, QJsonArray::fromStringList(names)},
                {u"options"_s, QJsonArray::fromStringList(optionNames())},
                {u"command_options"_s, options},
                {u"questions"_s, QJsonArray::fromStringList(questionIds())},
                {u"confirm_required"_s, QJsonArray::fromStringList(alwaysConfirm())},
                {u"exit_codes"_s, exits}};
    o.lines << u"cli: %1"_s.arg(Level) << u"commands: %1"_s.arg(names.join(u", "_s))
            << u"options: %1"_s.arg(optionNames().join(u", "_s));
    return o;
}

Outcome Runner::ports()
{
    QJsonArray list;
    Outcome o;
    for (const QSerialPortInfo &p : ReaderConnection::usablePorts()) {
        list.append(portJson(p.portName(), p.systemLocation(), p.description(), p.manufacturer(),
                             p.hasVendorIdentifier() ? std::optional(p.vendorIdentifier()) : std::nullopt,
                             p.hasProductIdentifier() ? std::optional(p.productIdentifier()) : std::nullopt));
        o.lines << u"%1\t%2"_s.arg(p.systemLocation(), p.description());
    }
    if (list.isEmpty())
        o.lines << tr("No serial ports found.");
    o.result = {{u"ports"_s, list}};
    return o;
}

Outcome Runner::readerInfo()
{
    const ReaderInfo info = m_conn.readerInfo();
    Outcome o;
    o.lines << tr("Reader %1, firmware v%2, protocol %3, %4")
                   .arg(info.device())
                   .arg(info.firmware())
                   .arg(info.protocol())
                   .arg(info.mcu());
    const FirmwareUpdate::Offer offer = FirmwareUpdate::check(info, FirmwareUpdate::boards(info, m_port));
    o.result = {{u"reader"_s, tagreport::readerJson(info)},
                {u"board"_s, tagreport::textJson(offer.board)},
                {u"shipped_firmware"_s, countJson(offer.shipped.fw)},
                {u"update_available"_s, offer.newer}};
    if (offer.newer)
        o.lines << FirmwareUpdate::offerText(info, offer);
    return o;
}

Outcome Runner::tagInfo()
{
    const QJsonObject r = send(tr("Tag info"), {{proto::str(SP_KEY_CMD), proto::str(SP_CMD_SELECT)}});
    if (isError(r))
        return readerError(r);
    const tagid::Identity identity = tagid::fromResponse(r);
    Outcome o;
    o.result = tagreport::tagInfoJson(identity);
    o.lines = tagreport::tagInfoLines(identity);
    return o;
}

Outcome Runner::tagAnalyse()
{
    // Same keys as the reset
    PasswordStore store(systemSecrets());
    TagAnalyzer analyzer(&m_conn, &store);
    bool done = false;
    bool ok = false;
    QString error;
    QObject::connect(&analyzer, &TagAnalyzer::finished, [&](bool success, const QString &text) {
        ok = success;
        error = text;
        done = true;
    });
    QString startError;
    if (!analyzer.start(&startError))
        return notStarted(startError);
    log(tr("Analysing tag ..."));
    waitUntil([&] { return done; }, FlowLimitMs);
    if (!ok)
        return failure(exitFor(analyzer.errorCode()), analyzer.errorCode(),
                       failureText(analyzer.errorCode(), error));
    const taganalysis::Report &report = analyzer.report();
    Outcome o;
    o.result = tagreport::analysisJson(report, analyzer.passwordSaved());
    o.lines = taganalysis::describe(report, {tagreset::summary(tagreset::plan(report, analyzer.passwordSaved()))});
    return o;
}

Outcome Runner::classicScan()
{
    CliAsker asker(m_confirm, m_err, m_tty ? m_in : nullptr);
    SectorScan flow(&m_conn, &asker);
    QObject::connect(&flow, &SectorScan::logMessage, [this](const QString &t) { log(t); });
    bool done = false;
    bool ok = false;
    QObject::connect(&flow, &SectorScan::finished, [&](bool success) {
        ok = success;
        done = true;
    });
    if (!flow.start())
        return notStarted();
    waitUntil([&] { return done; }, FlowLimitMs);
    const SectorScan::Result &r = flow.result();
    if (r.code == proto::str(osc::code::Declined))
        return declined(asker, r.code, r.message);
    if (!ok)
        return flowFailure(r.code, r.message, {});
    Outcome o;
    o.result = tagreport::scanJson(r.identity, r.response);
    o.lines = tagreport::scanLines(r.response);
    return o;
}

Outcome Runner::type2Details()
{
    NtagRead flow(&m_conn);
    bool done = false;
    bool ok = false;
    QString error;
    QObject::connect(&flow, &NtagRead::finished, [&](bool success, const QString &text) {
        ok = success;
        error = text;
        done = true;
    });
    if (!flow.start())
        return notStarted();
    waitUntil([&] { return done; }, FlowLimitMs);
    const NtagRead::Result &r = flow.result();
    if (!ok)
        return flowFailure(r.code, r.message, error);
    Outcome o;
    o.result = tagreport::ntagJson(r.ntag);
    o.result.insert(u"tag"_s, tagreport::identityJson(r.identity));
    o.lines = tagreport::ntagLines(r.ntag);
    return o;
}

Outcome Runner::type5Details()
{
    if (const QString reason = m_conn.readerInfo().noNfcV(); !reason.isEmpty())
        return notSupported(reason);
    const QJsonObject selected =
        send(tr("Tag info"), {{proto::str(SP_KEY_CMD), proto::str(SP_CMD_SELECT)}});
    if (isError(selected))
        return readerError(selected);
    const tagid::Identity identity = tagid::fromResponse(selected);
    if (!identity.isNfcV())
        return failure(Failed, proto::str(SP_ERR_WRONG_TAG),
                       tagid::notNfcVText(identity));
    m_conn.setExpectedUid(identity.uid);
    TagAnalyzer analyzer(&m_conn, nullptr);
    bool done = false;
    bool ok = false;
    QString error;
    QObject::connect(&analyzer, &TagAnalyzer::finished, [&](bool success, const QString &text) {
        ok = success;
        error = text;
        done = true;
    });
    QString startError;
    if (!analyzer.start(&startError))
        return notStarted(startError);
    waitUntil([&] { return done; }, FlowLimitMs);
    if (!ok)
        return failure(exitFor(analyzer.errorCode()), analyzer.errorCode(),
                       failureText(analyzer.errorCode(), error));
    const taganalysis::Report &report = analyzer.report();
    const QJsonValue memory = tagreport::type5Json(report);
    if (memory.isNull())
        return failure(Failed, proto::str(SP_ERR_READ_FAILED),
                       corebridge::toQString(osc::taganalysis::memoryUnreadText()));
    Outcome o;
    o.result = memory.toObject();
    o.result.insert(u"tag"_s, tagreport::identityJson(report.identity));
    o.lines = tagreport::type5Lines(report);
    return o;
}

Outcome Runner::type5Write()
{
    if (!m_values.contains(u"block"_s) || !m_values.contains(u"hex"_s))
        return failure(Usage, u"missing_argument"_s, tr("type5 write needs --block and --hex."));
    bool number = false;
    const int block = m_values.value(u"block"_s).toInt(&number);
    if (!number || block < 0)
        return failure(Usage, proto::str(SP_ERR_INVALID_ARGUMENT),
                       tr("Invalid block: %1").arg(m_values.value(u"block"_s)));
    const QByteArray data = Type5Write::typedData(m_values.value(u"hex"_s));
    if (data.isEmpty())
        return failure(Usage, proto::str(SP_ERR_INVALID_ARGUMENT),
                       tr("--hex expects hex digits, two per byte: %1").arg(m_values.value(u"hex"_s)));
    const Outcome connected = connectReader();
    if (!connected.code.isEmpty())
        return connected;
    CliAsker asker(m_confirm, m_err, m_tty ? m_in : nullptr);
    Type5Write flow(&m_conn, &asker);
    QObject::connect(&flow, &Type5Write::logMessage, [this](const QString &t) { log(t); });
    QObject::connect(&flow, &Type5Write::hint, [this](const Hint &h) { logHint(h); });
    bool done = false;
    bool ok = false;
    QObject::connect(&flow, &Type5Write::finished, [&](bool success) {
        ok = success;
        done = true;
    });
    if (!flow.start(block, data))
        return failure(exitFor(flow.result().code), flow.result().code, flow.result().message, true);
    waitForWrite(done);
    const Type5Write::Result &r = flow.result();
    if (!ok)
        return declined(asker, r.code, r.message);
    const auto hexJson = [](const QByteArray &b) { return QString::fromLatin1(b.toHex().toUpper()); };
    Outcome o;
    o.result = {{u"tag"_s, tagreport::identityJson(r.identity)},
                {u"block"_s, block},
                {u"before"_s, hexJson(r.before)},
                {u"data"_s, hexJson(data)}};
    o.lines << r.message;
    return o;
}

Outcome Runner::openSpoolRead()
{
    OpenSpoolRead flow(&m_conn);
    QObject::connect(&flow, &OpenSpoolRead::logMessage, [this](const QString &t) { log(t); });
    bool done = false;
    bool ok = false;
    QString error;
    QObject::connect(&flow, &OpenSpoolRead::finished, [&](bool success, const QString &text) {
        ok = success;
        error = text;
        done = true;
    });
    if (!flow.start())
        return notStarted();
    waitUntil([&] { return done; }, FlowLimitMs);
    const OpenSpoolRead::Result &r = flow.result();
    if (!ok)
        return flowFailure(r.code, r.message, error);
    Outcome o;
    const QJsonObject data = tagreport::openSpoolJson(r.data);
    o.result = {{u"tag"_s, tagreport::identityJson(r.identity)},
                {u"protection"_s, opt::protectionJson(r.tagProtection())},
                {u"data"_s, data}};
    o.lines = keyLines(data);
    return o;
}

Outcome Runner::bambuRead()
{
    BambuDumpStore store;
    store.load();
    BambuRead flow(&m_conn, &store);
    QObject::connect(&flow, &BambuRead::logMessage, [this](const QString &t) { log(t); });
    QObject::connect(&flow, &BambuRead::hint, [this](const Hint &h) { logHint(h); });
    bool done = false;
    bool ok = false;
    QString error;
    QObject::connect(&flow, &BambuRead::finished, [&](bool success, const QString &text) {
        ok = success;
        error = text;
        done = true;
    });
    if (!flow.start(m_save))
        return notStarted();
    waitUntil([&] { return done; }, FlowLimitMs);
    const BambuRead::Result &r = flow.result();
    if (!ok)
        return flowFailure(r.code, r.message, error);
    const QJsonObject dump = tagreport::bambuJson(r.dump);
    Outcome o;
    o.result = {{u"tag"_s, tagreport::identityJson(r.identity)},
                {u"dump"_s, dump},
                {u"stored"_s, storedKey(r.stored)},
                {u"file"_s, tagreport::textJson(r.path)}};
    o.lines = keyLines(dump);
    o.lines << u"stored: %1"_s.arg(storedKey(r.stored));
    if (!r.path.isEmpty())
        o.lines << u"file: %1"_s.arg(r.path);
    return o;
}

Outcome Runner::bambuKeys()
{
    const QString uid = m_uid;
    if (uid.isEmpty())
        return failure(Usage, u"missing_argument"_s, tr("bambu keys needs --uid."));
    const QStringList keys = tagreport::bambuKeys(uid);
    Outcome o;
    o.result = {{u"uid"_s, uid}, {u"keys_a"_s, QJsonArray::fromStringList(keys)}};
    o.lines = tagreport::bambuKeyLines(uid, keys);
    return o;
}

Outcome Runner::declined(const CliAsker &asker, const QString &code, const QString &message)
{
    if (code == proto::str(osc::code::Declined) && !asker.declined.isEmpty()) {
        const QString id = asker.declined.last();
        if (asker.unlisted)
            return failure(Failed, proto::str(osc::code::Failed),
                           tr("Question ID \"%1\" is missing in questionIds().").arg(id));
        return failure(Refused, code, tr("Not confirmed: %1. Confirm with --confirm %1.").arg(id));
    }
    return failure(exitFor(code), code, failureText(code, message), true);
}

void Runner::logHint(const Hint &hint)
{
    if (hint.kind == Hint::Kind::Reset && hint.uid.isEmpty()) {
        log(tr("Hint: \"tag reset\" shows what is on the tag and resets it where possible."));
        return;
    }
    log(hint.kind == Hint::Kind::Reset
            ? tr("Hint: \"tag reset\" shows what is on tag %1 and resets it where possible.")
                  .arg(hint.uid)
            : tr("Hint: \"tag analyse\" shows what is on the tag."));
}

bool Runner::readData(OpenSpoolData *data, QString *error)
{
    QJsonObject o{{u"protocol"_s, u"openspool"_s}};
    if (m_values.contains(u"data"_s)) {
        QJsonObject in;
        if (!readJson(&in, error))
            return false;
        // Output of "openspool read --json" too
        if (in.value(u"result"_s).toObject().contains(u"data"_s))
            in = in.value(u"result"_s).toObject().value(u"data"_s).toObject();
        for (auto it = in.begin(); it != in.end(); ++it)
            o.insert(it.key(), it.value());
    }
    // Options win over --data
    const QList<std::pair<QString, QString>> keys{
        {u"type"_s, u"type"_s},         {u"brand"_s, u"brand"_s},
        {u"color-hex"_s, u"color_hex"_s}, {u"min-temp"_s, u"min_temp"_s},
        {u"max-temp"_s, u"max_temp"_s}, {u"color-name"_s, u"color_name"_s},
        {u"material"_s, u"material"_s}, {u"weight"_s, u"weight"_s},
        {u"diameter"_s, u"diameter"_s}, {u"note"_s, u"note"_s}};
    for (const auto &[option, key] : keys) {
        if (m_values.contains(option))
            o.insert(key, m_values.value(option));
    }
    return openspool::fromJson(o, data, error);
}

Outcome Runner::readPassword(PasswordStore &store, NtagPassword *session, QString *name)
{
    name->clear();
    if (m_values.contains(u"password-stdin"_s)) {
        *session = NtagPassword::fromHex(PasswordStore::typedName(),
                                         readSecret(tr("Tag password (12 or 8 hex digits)")).trimmed());
        if (!session->isValid())
            return failure(Usage, proto::str(SP_ERR_INVALID_ARGUMENT),
                           tr("--password-stdin expects 12 hex digits (PWD and PACK), or 8 with "
                              "PACK 0000."));
        *name = session->name;
    } else if (m_values.contains(u"password"_s)) {
        *name = m_values.value(u"password"_s);
        if (!store.contains(*name))
            return failure(Failed, u"not_found"_s, tr("Unknown password: %1").arg(*name));
    }
    return {};
}

Outcome Runner::checkNewPassword(TagProtection protection, const NtagPassword &session, const QString &name)
{
    if (protection != TagProtection::Password)
        return {};
    if (name.isEmpty())
        return failure(Usage, proto::str(SP_ERR_INVALID_ARGUMENT),
                       tr("--protect password needs --password or --password-stdin."));
    if (!session.isValid()) // a saved one
        return {};
    return checkTyped(session);
}

Outcome Runner::checkTyped(const NtagPassword &typed)
{
    if (const QString problem = PasswordStore::digitsProblem(typed.digits()); !problem.isEmpty())
        return failure(Usage, proto::str(SP_ERR_INVALID_ARGUMENT), problem);
    return repeatSecret([&typed](const QString &again) {
        return NtagPassword::fromHex(typed.name, again.trimmed()).digits() == typed.digits();
    });
}

Outcome Runner::readProtection(TagProtection *protection)
{
    const std::optional<TagProtection> named = protectionFromName(m_values.value(u"protect"_s, u"keep"_s));
    if (!named)
        return failure(Usage, proto::str(SP_ERR_INVALID_ARGUMENT),
                       tr("--protect must be keep, none, password or lock."));
    *protection = *named;
    return {};
}

Outcome Runner::openSpoolWrite()
{
    OpenSpoolData data;
    QString error;
    if (!readData(&data, &error))
        return failure(Usage, proto::str(SP_ERR_INVALID_ARGUMENT), error);
    // Before connecting
    const QStringList errors = openspool::validate(data);
    if (!errors.isEmpty())
        return failure(Usage, proto::str(SP_ERR_INVALID_ARGUMENT), errors.join(u' '));
    if (m_values.value(u"data"_s) == u"-"_s && m_values.contains(u"password-stdin"_s))
        return failure(Usage, proto::str(SP_ERR_INVALID_ARGUMENT),
                       tr("--data - and --password-stdin cannot both read stdin."));
    OpenSpoolWrite::Request request;
    const Outcome protect = readProtection(&request.protection);
    if (!protect.code.isEmpty())
        return protect;
    PasswordStore store(systemSecrets());
    NtagPassword session;
    const Outcome password = readPassword(store, &session, &request.passwordName);
    if (!password.code.isEmpty())
        return password;
    request.data = data;
    const Outcome chosen = checkNewPassword(request.protection, session, request.passwordName);
    if (!chosen.code.isEmpty())
        return chosen;
    FilamentDb db;
    db.load();
    const QStringList warnings = filamentcheck::warnings(data, db);
    for (const QString &w : warnings)
        log(tr("Warning: %1").arg(w));
    const Outcome connected = connectReader();
    if (!connected.code.isEmpty())
        return connected;

    CliAsker asker(m_confirm, m_err, m_tty ? m_in : nullptr);
    OpenSpoolWrite flow(&m_conn, &store, &asker);
    flow.setFetch(sessionFirst(store, session));
    QObject::connect(&flow, &OpenSpoolWrite::logMessage, [this](const QString &t) { log(t); });
    QObject::connect(&flow, &OpenSpoolWrite::hint, [this](const Hint &h) { logHint(h); });
    bool done = false;
    bool ok = false;
    QObject::connect(&flow, &OpenSpoolWrite::finished, [&](bool success) {
        ok = success;
        done = true;
    });
    if (!flow.start(request))
        return failure(exitFor(flow.result().code), flow.result().code, flow.result().message, true);
    waitForWrite(done);
    const OpenSpoolWrite::Result &r = flow.result();
    if (!ok)
        return declined(asker, r.code, r.message);
    QStringList all = warnings;
    const QString origin = tagid::originWarning(r.identity);
    if (!origin.isEmpty())
        all << origin;
    Outcome o;
    o.result = {{u"tag"_s, tagreport::identityJson(r.identity)},
                {u"protection"_s, protectionName(r.protection)},
                {u"warnings"_s, QJsonArray::fromStringList(all)}};
    o.lines << r.message;
    return o;
}

Outcome Runner::openSpoolUnprotect()
{
    PasswordStore store(systemSecrets());
    NtagPassword session;
    OpenSpoolWrite::Request request;
    request.removeOnly = true;
    const Outcome password = readPassword(store, &session, &request.passwordName);
    if (!password.code.isEmpty())
        return password;
    const Outcome connected = connectReader();
    if (!connected.code.isEmpty())
        return connected;
    CliAsker asker(m_confirm, m_err, m_tty ? m_in : nullptr);
    OpenSpoolWrite flow(&m_conn, &store, &asker);
    flow.setFetch(sessionFirst(store, session));
    QObject::connect(&flow, &OpenSpoolWrite::logMessage, [this](const QString &t) { log(t); });
    QObject::connect(&flow, &OpenSpoolWrite::hint, [this](const Hint &h) { logHint(h); });
    bool done = false;
    bool ok = false;
    QObject::connect(&flow, &OpenSpoolWrite::finished, [&](bool success) {
        ok = success;
        done = true;
    });
    if (!flow.start(request))
        return failure(exitFor(flow.result().code), flow.result().code, flow.result().message, true);
    waitForWrite(done);
    const OpenSpoolWrite::Result &r = flow.result();
    if (!ok)
        return declined(asker, r.code, r.message);
    Outcome o;
    o.result = {{u"tag"_s, tagreport::identityJson(r.identity)}};
    o.lines << r.message;
    return o;
}

Outcome Runner::openPrintTagRead()
{
    OpenPrintTagRead flow(&m_conn);
    QObject::connect(&flow, &OpenPrintTagRead::logMessage, [this](const QString &t) { log(t); });
    bool done = false;
    bool ok = false;
    QObject::connect(&flow, &OpenPrintTagRead::finished, [&](bool success) {
        ok = success;
        done = true;
    });
    if (!flow.start()) {
        const QString code = flow.result().code;
        return failure(exitFor(code), code, flow.result().message, code != proto::str(SP_ERR_BUSY));
    }
    waitUntil([&] { return done; }, FlowLimitMs);
    const OpenPrintTagRead::Result &r = flow.result();
    if (!ok)
        return failure(exitFor(r.code), r.code, failureText(r.code, r.message), true);
    Outcome o;
    o.result = OpenPrintTagRead::json(r);
    o.lines = OpenPrintTagRead::lines(r);
    return o;
}

bool Runner::readJson(QJsonObject *in, QString *error)
{
    const QString source = m_values.value(u"data"_s);
    QByteArray bytes;
    if (source == u"-"_s) {
        bytes = m_in->readAll().toUtf8();
    } else {
        QFile f(source);
        if (!f.open(QIODevice::ReadOnly)) {
            *error = tr("Cannot read %1: %2").arg(source, f.errorString());
            return false;
        }
        bytes = f.readAll();
    }
    QJsonParseError parseError{};
    const QJsonDocument document = QJsonDocument::fromJson(bytes, &parseError);
    *in = document.object();
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        *error = tr("--data is not a JSON object.");
        return false;
    }
    return true;
}

// The format of rec_update.py and "openprinttag read"
bool Runner::readOptData(opt::Request *request, QString *error)
{
    QJsonObject in;
    if (!readJson(&in, error))
        return false;
    if (in.value(u"result"_s).toObject().contains(u"data"_s))
        in = in.value(u"result"_s).toObject();
    static const QStringList known{u"data"_s, u"unknown_fields"_s, u"remove"_s};
    for (auto it = in.begin(); it != in.end(); ++it) {
        // A whole "openprinttag read" result names the tag
        if (!known.contains(it.key()) && !in.contains(u"tag"_s)) {
            //: %1 = key
            *error = tr("--data: unknown key %1 (expected data, unknown_fields, remove).").arg(it.key());
            return false;
        }
    }
    // Regions main and aux; meta is ignored
    QJsonObject parts[3];
    for (int i = 0; i < 3; ++i) {
        const QJsonValue part = in.value(known.at(i));
        if (part.isUndefined() || part.isNull())
            continue;
        if (!part.isObject()) {
            //: %1 = key
            *error = tr("--data: %1 must be an object.").arg(known.at(i));
            return false;
        }
        parts[i] = part.toObject();
        for (auto it = parts[i].begin(); it != parts[i].end(); ++it) {
            const QString where = known.at(i) + u'.' + it.key();
            const bool region = it.key() == u"main"_s || it.key() == u"aux"_s;
            if (!region && it.key() != u"meta"_s) {
                //: %1 = key.region
                *error = tr("--data: unknown region %1 (expected main or aux).").arg(where);
                return false;
            }
            const QJsonValue v = it.value();
            const bool list = i == 2;
            bool ok = v.isNull() || (list ? v.isArray() : v.isObject());
            for (const QJsonValue &name : v.toArray())
                ok = ok && name.isString();
            if (region && !ok) {
                //: %1 = key.region
                *error = list ? tr("--data: %1 must be a list of field names.").arg(where)
                              : tr("--data: %1 must be an object.").arg(where);
                return false;
            }
        }
    }
    // Removed first, then set: as rec_update.py
    for (const auto &[region, fields] : {std::pair{u"main"_s, &request->main},
                                         std::pair{u"aux"_s, &request->aux}}) {
        for (const QJsonValue &name : parts[2].value(region).toArray())
            fields->insert(name.toString(), QJsonValue::Null);
        const QJsonObject given = parts[0].value(region).toObject();
        for (auto it = given.begin(); it != given.end(); ++it)
            fields->insert(it.key(), it.value());
    }
    request->unknownMain = parts[1].value(u"main"_s).toObject();
    request->unknownAux = parts[1].value(u"aux"_s).toObject();
    const QStringList errors = opt::inputErrors(*request);
    if (!errors.isEmpty()) {
        *error = errors.join(u' ');
        return false;
    }
    return true;
}

Outcome Runner::openPrintTagWrite()
{
    if (!m_values.contains(u"data"_s))
        return failure(Usage, u"missing_argument"_s, tr("openprinttag write needs --data."));
    if (m_values.value(u"data"_s) == u"-"_s && m_values.contains(u"password-stdin"_s))
        return failure(Usage, proto::str(SP_ERR_INVALID_ARGUMENT),
                       tr("--data - and --password-stdin cannot both read stdin."));
    opt::Request request;
    QString error;
    if (!readOptData(&request, &error))
        return failure(Usage, proto::str(SP_ERR_INVALID_ARGUMENT), error);
    const Outcome protect = readProtection(&request.protection);
    if (!protect.code.isEmpty())
        return protect;
    request.clear = m_values.contains(u"clear"_s);
    return runOpenPrintTagWrite(request);
}

Outcome Runner::openPrintTagUnprotect()
{
    opt::Request request;
    request.unprotectOnly = true;
    return runOpenPrintTagWrite(request);
}

Outcome Runner::runOpenPrintTagWrite(const opt::Request &request)
{
    PasswordStore store(systemSecrets());
    NtagPassword session;
    QString passwordName;
    const Outcome password = readPassword(store, &session, &passwordName);
    if (!password.code.isEmpty())
        return password;
    const Outcome chosen = checkNewPassword(request.protection, session, passwordName);
    if (!chosen.code.isEmpty())
        return chosen;
    const Outcome connected = connectReader();
    if (!connected.code.isEmpty())
        return connected;
    CliAsker asker(m_confirm, m_err, m_tty ? m_in : nullptr);
    OpenPrintTagWrite flow(&m_conn, &store, &asker);
    flow.setFetch(sessionFirst(store, session));
    QObject::connect(&flow, &OpenPrintTagWrite::logMessage, [this](const QString &t) { log(t); });
    QObject::connect(&flow, &OpenPrintTagWrite::hint, [this](const Hint &h) { logHint(h); });
    bool done = false;
    bool ok = false;
    QObject::connect(&flow, &OpenPrintTagWrite::finished, [&](bool success) {
        ok = success;
        done = true;
    });
    if (!flow.start(request, passwordName))
        return failure(exitFor(flow.result().code), flow.result().code, flow.result().message, true);
    waitForWrite(done);
    const OpenPrintTagWrite::Result &r = flow.result();
    if (!ok)
        return declined(asker, r.code, r.message);
    Outcome o;
    o.lines << r.message;
    QStringList warnings = r.warnings;
    for (const QString &w : std::as_const(warnings))
        log(tr("Warning: %1").arg(w));
    if (request.unprotectOnly) {
        o.result = {{u"tag"_s, tagreport::identityJson(r.identity)},
                    {u"warnings"_s, QJsonArray::fromStringList(warnings)}};
        return o;
    }
    const QString origin = tagid::originWarning(r.identity);
    if (!origin.isEmpty())
        warnings << origin;
    o.result = {{u"tag"_s, tagreport::identityJson(r.identity)},
                {u"initialized"_s, r.initialized},
                {u"blocks_written"_s, r.blocksWritten},
                {u"protection"_s, protectionName(r.protection)},
                {u"warnings"_s, QJsonArray::fromStringList(warnings)}};
    return o;
}

Outcome Runner::tigerTagRead()
{
    TigerTagRead flow(&m_conn);
    QObject::connect(&flow, &TigerTagRead::logMessage, [this](const QString &t) { log(t); });
    bool done = false;
    bool ok = false;
    QObject::connect(&flow, &TigerTagRead::finished, [&](bool success) {
        ok = success;
        done = true;
    });
    if (!flow.start())
        return failure(exitFor(flow.result().code), flow.result().code, flow.result().message);
    waitUntil([&] { return done; }, FlowLimitMs);
    const TigerTagRead::Result &r = flow.result();
    if (!ok)
        return failure(exitFor(r.code), r.code, failureText(r.code, r.message), true);
    TigerTagDb db;
    db.load();
    const QJsonObject data = tigertag::json(r.report.tiger, db);
    const QString signature = tigertag::signatureName(r.report.tigerSignature);
    Outcome o;
    o.result = {{u"tag"_s, tagreport::identityJson(r.report.identity)},
                {u"signature"_s, signature},
                {u"data"_s, data}};
    o.lines = keyLines(data);
    QStringList colors;
    for (const QJsonValue &c : data.value(u"colors"_s).toArray())
        colors << c.toString();
    o.lines << u"colors: "_s + colors.join(u' ') << u"signature: "_s + signature;
    return o;
}

Outcome Runner::noDatabase(Databases::Kind kind)
{
    return failure(Failed, u"no_database"_s,
                   //: %1 = tag type, %2 = name of its database
                   tr("The %1 data is missing. Load it with \"database update %2\".")
                       .arg(QLatin1StringView(osc::database::title(kind)), QLatin1StringView(osc::database::name(kind))));
}

Outcome Runner::tigerTagWrite()
{
    if (!m_values.contains(u"data"_s))
        return failure(Usage, u"missing_argument"_s, tr("tigertag write needs --data."));
    QJsonObject in;
    QString error;
    if (!readJson(&in, &error))
        return failure(Usage, proto::str(SP_ERR_INVALID_ARGUMENT), error);
    // Output of "tigertag read --json" too
    if (const QJsonObject result = in.value(u"result"_s).toObject(); result.contains(u"data"_s))
        in = result.value(u"data"_s).toObject();
    TigerTagDb db;
    if (!db.load())
        return noDatabase(Databases::Kind::TigerTag);
    tigertag::Data data;
    if (!tigertag::fromJson(in, db, &data, &error))
        return failure(Usage, proto::str(SP_ERR_INVALID_ARGUMENT), error);
    // Before connecting
    const QStringList errors = corebridge::toQStringList(osc::tigertag::inputErrors(data));
    if (!errors.isEmpty())
        return failure(Usage, proto::str(SP_ERR_INVALID_ARGUMENT), errors.join(u' '));
    const Outcome connected = connectReader();
    if (!connected.code.isEmpty())
        return connected;
    PasswordStore store(systemSecrets());
    CliAsker asker(m_confirm, m_err, m_tty ? m_in : nullptr);
    TigerTagWrite flow(&m_conn, &store, &asker);
    QObject::connect(&flow, &TigerTagWrite::logMessage, [this](const QString &t) { log(t); });
    QObject::connect(&flow, &TigerTagWrite::hint, [this](const Hint &h) { logHint(h); });
    bool done = false;
    bool ok = false;
    QObject::connect(&flow, &TigerTagWrite::finished, [&](bool success) {
        ok = success;
        done = true;
    });
    if (!flow.start(data))
        return failure(exitFor(flow.result().code), flow.result().code, flow.result().message, true);
    waitForWrite(done);
    const TigerTagWrite::Result &r = flow.result();
    if (!ok)
        return declined(asker, r.code, r.message);
    QStringList warnings;
    if (const QString origin = tagid::originWarning(r.identity); !origin.isEmpty())
        warnings << origin;
    Outcome o;
    o.result = {{u"tag"_s, tagreport::identityJson(r.identity)},
                {u"data"_s, tigertag::json(r.data, db)},
                {u"warnings"_s, QJsonArray::fromStringList(warnings)}};
    o.lines << r.message;
    return o;
}

Outcome Runner::tigerTagProducts()
{
    const QString name = m_values.value(u"brand"_s);
    if (name.isEmpty())
        return failure(Usage, u"missing_argument"_s, tr("tigertag products needs --brand."));
    TigerTagDb db;
    if (!db.load())
        return noDatabase(Databases::Kind::TigerTag);
    const auto &brands = db.tables().brands;
    const auto brand = std::find_if(brands.begin(), brands.end(), [&](const osc::tigerdb::Brand &b) {
        return corebridge::fromStd(b.name).compare(name, Qt::CaseInsensitive) == 0;
    });
    if (brand == brands.end())
        return failure(Usage, proto::str(SP_ERR_INVALID_ARGUMENT), tr("Unknown brand %1.").arg(name));
    QJsonArray list;
    Outcome o;
    const QList<osc::tigerdb::Product> products = db.products(brand->id);
    for (const osc::tigerdb::Product &p : products) {
        const QJsonObject data = tigertag::json(p, db);
        list.append(data);
        QStringList line{QString::number(p.id), corebridge::fromStd(p.series), corebridge::fromStd(p.name)};
        if (p.data.measure)
            line << u"%1 g"_s.arg(p.data.measure);
        if (const double mm = tigertag::diameter(p.data); mm > 0)
            line << u"%1 mm"_s.arg(mm);
        o.lines << line.join(u"  "_s);
    }
    if (products.isEmpty())
        o.lines << tr("No products.");
    o.result = {{u"brand"_s, corebridge::fromStd(brand->name)}, {u"products"_s, list}};
    return o;
}

Outcome Runner::tigerTagLists()
{
    TigerTagDb db;
    if (!db.load())
        return noDatabase(Databases::Kind::TigerTag);
    const osc::tigerdb::Tables &t = db.tables();
    QJsonArray materials, aspects, brands;
    Outcome o;
    for (const osc::tigerdb::Material &m : t.materials) {
        if (osc::tigerdb::offered(m))
            materials.append(corebridge::fromStd(m.name));
    }
    for (const osc::tigerdb::Aspect &a : t.aspects) {
        if (osc::tigerdb::offered(a))
            aspects.append(corebridge::fromStd(a.name));
    }
    for (const osc::tigerdb::Brand &b : t.brands) {
        if (osc::tigerdb::offered(b))
            brands.append(QJsonObject{{u"name"_s, corebridge::fromStd(b.name)},
                                      {u"products"_s, t.file(b.id) ? t.file(b.id)->products : 0}});
    }
    const auto line = [&o](const QString &title, const QJsonArray &list) {
        QStringList names;
        for (const QJsonValue &v : list)
            names << (v.isObject() ? v.toObject().value(u"name"_s).toString() : v.toString());
        names.sort(Qt::CaseInsensitive);
        o.lines << title + u": "_s + names.join(u", "_s);
    };
    line(u"materials"_s, materials);
    line(u"aspects"_s, aspects);
    line(u"brands"_s, brands);
    o.result = {{u"materials"_s, materials}, {u"aspects"_s, aspects}, {u"brands"_s, brands}};
    return o;
}

QJsonObject Runner::databaseJson(const Databases &all, Databases::Kind kind)
{
    using Kind = Databases::Kind;
    QJsonObject o{{u"name"_s, QLatin1StringView(osc::database::name(kind))},
                  {u"date"_s, tagreport::textJson(all.date(kind))}};
    if (kind == Kind::TigerTag)
        o.insert(u"products"_s, all.tigerTag()->productCount());
    else if (kind != Kind::Bambu)
        o.insert(u"products"_s, (kind == Kind::OpenSpool ? all.openSpool() : all.openPrintTag())->productCount());
    return o;
}

Outcome Runner::databaseStatus()
{
    Databases all;
    all.load();
    Outcome o;
    QJsonArray list;
    for (const Databases::Kind kind : osc::database::Kinds) {
        const QJsonObject one = databaseJson(all, kind);
        list.append(one);
        const QString name = one.value(u"name").toString();
        if (all.date(kind).isEmpty())
            o.lines << noDatabase(kind).message;
        else if (one.contains(u"products"_s))
            //: %1 = name, %2 = number of products, %3 = date
            o.lines << tr("%1: %2 products, as of %3").arg(name, QString::number(one.value(u"products").toInt()), all.date(kind));
        else
            //: %1 = name, %2 = date
            o.lines << tr("%1: as of %2").arg(name, all.date(kind));
    }
    o.result = {{u"databases"_s, list}};
    return o;
}

QList<Databases::Kind> Runner::databaseKinds(Outcome *failed) const
{
    const QString name = m_args.value(0);
    if (name == u"all"_s)
        return {std::begin(osc::database::Kinds), std::end(osc::database::Kinds)};
    Databases::Kind kind;
    if (osc::database::kindFrom(corebridge::toStd(name), &kind))
        return {kind};
    QStringList names;
    for (const Databases::Kind one : osc::database::Kinds)
        names << QLatin1StringView(osc::database::name(one));
    *failed = failure(Usage, proto::str(SP_ERR_INVALID_ARGUMENT),
                      //: %2 = names, e.g. tigertag, all
                      tr("Unknown database %1; available: %2.").arg(name, (names << u"all"_s).join(u", "_s)));
    return {};
}

Outcome Runner::runTransfer(DatabaseTransfer &transfer, const std::function<Outcome()> &start)
{
    Outcome o;
    bool done = false;
    QElapsedTimer shown;
    shown.start();
    QObject::connect(&transfer, &DatabaseTransfer::finished, [&] { done = true; });
    QObject::connect(&transfer, &DatabaseTransfer::logMessage, [&](const QString &t) { o.lines << t; });
    QObject::connect(&transfer, &DatabaseTransfer::progress, [&](qint64, qint64 total) {
        if (total <= 0 || shown.elapsed() < ProgressMs)
            return;
        log(transfer.progressText());
        shown.restart();
    });
    if (const Outcome refused = start(); !refused.code.isEmpty())
        return refused;
    waitForFlash(transfer, done);
    const DatabaseTransfer::Result &r = transfer.result();
    if (!done)
        return failure(Failed, u"timeout"_s, tr("No answer within the time limit."));
    if (r.code.isEmpty())
        return o;
    for (const QString &line : std::as_const(o.lines)) // the ones that are there
        log(line);
    return failure(exitFor(r.code), r.code, r.message, r.logged);
}

Outcome Runner::databaseUpdate()
{
    Outcome failed;
    const QList<Databases::Kind> kinds = databaseKinds(&failed);
    if (kinds.isEmpty())
        return failed;
    Databases all;
    all.load();
    DatabaseUpdate update;
    QObject::connect(&update, &DatabaseTransfer::loaded, &all, qOverload<Databases::Kind>(&Databases::load));
    log(tr("Loading %1 ...").arg(Databases::titles(kinds)));
    Outcome o = runTransfer(update, [&]() -> Outcome {
        QString error;
        const QString busy = proto::str(SP_ERR_BUSY);
        return update.start(kinds, &error) ? Outcome() : failure(exitFor(busy), busy, error);
    });
    if (!o.code.isEmpty())
        return o;
    QJsonArray list;
    for (const Databases::Kind kind : kinds) {
        QJsonObject one = databaseJson(all, kind);
        one.insert(u"changed"_s, update.result().changed.contains(kind));
        list.append(one);
    }
    if (m_args.value(0) == u"all"_s)
        o.result = {{u"databases"_s, list}};
    else
        o.result = list.first().toObject();
    return o;
}

Outcome Runner::databaseSend()
{
    Outcome failed;
    const QList<Databases::Kind> kinds = databaseKinds(&failed);
    if (kinds.isEmpty())
        return failed;
    const Outcome connected = connectReader();
    if (!connected.code.isEmpty())
        return connected;
    if (!DatabaseSender::isSupported(m_conn.readerInfo()))
        return notSupported(DatabaseSender::notSupportedMessage());
    DatabaseSender sender(&m_conn);
    Outcome o = runTransfer(sender, [&]() -> Outcome {
        QString error;
        return sender.start(kinds, &error) ? Outcome() : notStarted(error);
    });
    if (!o.code.isEmpty())
        return o;
    const QList<Databases::Kind> &sent = sender.result().changed;
    QJsonArray list;
    for (const Databases::Kind kind : kinds) {
        list.append(QJsonObject{{u"name"_s, QLatin1StringView(osc::database::name(kind))},
                                {u"date"_s, sender.date(kind)},
                                {u"sent"_s, sent.contains(kind)}});
    }
    o.result = {{u"databases"_s, list}};
    //: %1 = tag types, e.g. OpenSpool, Bambu Lab
    o.lines << (sent.isEmpty() ? tr("The display is up to date.") : tr("Sent: %1").arg(Databases::titles(sent)));
    return o;
}

Outcome Runner::tagReset()
{
    PasswordStore store(systemSecrets());
    CliAsker asker(m_confirm, m_err, m_tty ? m_in : nullptr);
    TagResetFlow flow(&m_conn, &store, &asker);
    QStringList analysis;
    QObject::connect(&flow, &TagResetFlow::analysed,
                     [&](const taganalysis::Report &report, const tagreset::Plan &plan) {
                         analysis = taganalysis::describe(report, {tagreset::summary(plan)});
                     });
    QObject::connect(&flow, &TagResetFlow::stepMessage, [this](const QString &t) { log(t); });
    bool done = false;
    bool ok = false;
    QObject::connect(&flow, &TagResetFlow::finished, [&](bool success) {
        ok = success;
        done = true;
    });
    QString error;
    if (!flow.start(m_uid, &error))
        return notStarted(error);
    log(tr("Analysing tag before the reset ..."));
    waitForWrite(done);
    const TagResetFlow::Result &r = flow.result();
    if (!ok) {
        Outcome o = r.code == proto::str(osc::code::Declined) && !asker.declined.isEmpty()
                        ? declined(asker, r.code, r.message)
                        : failure(exitFor(r.code), r.code, failureText(r.code, r.message));
        o.lines = analysis;
        return o;
    }
    Outcome o;
    o.result = {{u"tag"_s, tagreport::identityJson(r.report.identity)},
                {u"steps"_s, QJsonArray::fromStringList(r.plan.steps)},
                {u"keeps"_s, QJsonArray::fromStringList(r.plan.keeps)},
                {u"warnings"_s, QJsonArray::fromStringList(r.warnings)}};
    o.lines = analysis;
    o.lines << r.message;
    return o;
}

Outcome Runner::waitForSwap(const QString &sourceUid)
{
    const int limit = m_waitMs > 0 ? m_waitMs : SwapWaitMs;
    log(tr("Now swap the tags: take the source away and place the target (waiting up to %1 s) ...")
            .arg((limit + 999) / 1000));
    ReaderAction look(&m_conn, u"cli"_s);
    QJsonObject reply;
    bool done = false;
    QObject::connect(&look, &ReaderAction::finished, [&](const QJsonObject &r) {
        reply = r;
        done = true;
    });
    QElapsedTimer since;
    since.start();
    int misses = 0; // in a row
    bool several = false;
    while (since.elapsed() < limit) {
        done = false;
        if (!look.start(tr("Wait for the target"),
                        {{proto::str(SP_KEY_CMD), proto::str(SP_CMD_SELECT)},
                         {proto::str(SP_KEY_TIMEOUT), SwapLookMs}},
                        0, {proto::str(SP_ERR_NO_TAG), proto::str(SP_ERR_TAG_LOST), proto::str(SP_ERR_SEVERAL_TAGS)})) {
            // A reader that just restarted greets first
            if (m_conn.isOpen() && waitUntil([&] { return m_conn.blockedMessage().isEmpty(); }, SwapLookMs))
                continue;
            return notStarted();
        }
        waitUntil([&] { return done; }, FlowLimitMs);
        // No look, no swap
        if (reply.isEmpty())
            return failure(ReaderProblem, proto::str(osc::code::NoAnswer), ReaderConnection::noAnswerText(), true);
        const QString code = ReaderConnection::errorCode(reply);
        several = code == proto::str(SP_ERR_SEVERAL_TAGS);
        if (several)
            continue; // both while swapping
        // Lost: lifted while the reader identified it
        const bool noTag = code == proto::str(SP_ERR_NO_TAG) || code == proto::str(SP_ERR_TAG_LOST);
        if (isError(reply) && !noTag)
            return readerError(reply);
        // 08: random UID, new at every look
        const QString uid = reply.value(proto::str(SP_KEY_UID)).toString();
        const bool other = !sourceUid.startsWith(u"08"_s) && uid.compare(sourceUid, Qt::CaseInsensitive) != 0;
        if (!noTag && (misses >= SwapMisses || other))
            return {};
        misses = noTag ? misses + 1 : 0;
    }
    if (several)
        return failure(Failed, proto::str(SP_ERR_SEVERAL_TAGS), ReaderConnection::shownError(reply));
    return failure(Failed, proto::str(SP_ERR_NO_TAG),
                   misses > 0 ? tr("No target tag was placed; nothing written.")
                              : tr("The source tag is still on the reader; nothing written."));
}

Outcome Runner::tagClone()
{
    QString sourceUid;
    if (m_values.contains(u"source-uid"_s)) {
        sourceUid = tagid::typedUid(m_values.value(u"source-uid"_s));
        if (sourceUid.isEmpty())
            return failure(Usage, proto::str(SP_ERR_INVALID_ARGUMENT),
                           tr("Invalid UID: %1").arg(m_values.value(u"source-uid"_s)));
    }
    m_conn.setExpectedUid(sourceUid); // --uid names the target
    const Outcome connected = connectReader();
    if (!connected.code.isEmpty())
        return connected;
    // Nothing else asks the reader between two looks
    const int hold = m_conn.processes()->begin(tr("Clone tag"), false);
    const auto released = qScopeGuard([&] { m_conn.processes()->end(hold); });
    PasswordStore store(systemSecrets());
    CliAsker asker(m_confirm, m_err, m_tty ? m_in : nullptr);
    TagCloneFlow flow(&m_conn, &store, &asker);
    QObject::connect(&flow, &TagCloneFlow::logMessage, [this](const QString &t) { log(t); });
    QObject::connect(&flow, &TagCloneFlow::hint, [this](const Hint &h) { logHint(h); });
    bool done = false;
    bool ok = false;
    QObject::connect(&flow, &TagCloneFlow::finished, [&](bool success) {
        ok = success;
        done = true;
    });
    log(tr("Reading the source tag ..."));
    if (!flow.readSource())
        return failure(ReaderProblem, flow.result().code, flow.result().message, true);
    waitUntil([&] { return done; }, FlowLimitMs);
    if (!ok)
        return declined(asker, flow.result().code, flow.result().message);
    const Outcome swapped = waitForSwap(corebridge::fromStd(flow.source().identity.uid));
    if (!swapped.code.isEmpty())
        return swapped;
    m_conn.setExpectedUid(m_uid);
    done = ok = false;
    if (!flow.writeClone())
        return failure(ReaderProblem, flow.result().code, flow.result().message, true);
    waitForWrite(done);
    const TagCloneFlow::Result &r = flow.result();
    if (!ok)
        return declined(asker, r.code, r.message);
    Outcome o;
    o.result = {{u"source"_s, tagreport::identityJson(tagid::fromCore(flow.source().identity))},
                {u"tag"_s, tagreport::identityJson(r.target)},
                {u"method"_s, methodKey(r.method)},
                {u"uid_cloned"_s, r.sameUid},
                {u"written"_s, r.written},
                {u"verified"_s, r.verified},
                {u"notes"_s, QJsonArray::fromStringList(corebridge::toQStringList(flow.source().notes))}};
    o.lines << r.message;
    return o;
}

Outcome Runner::bambuClone()
{
    BambuDumpStore store;
    store.load();
    BambuDump dump;
    QStringList uids; // of the same filament and color
    if (m_values.contains(u"dump"_s)) {
        const QString uid = tagid::typedUid(m_values.value(u"dump"_s));
        if (uid.isEmpty())
            return failure(Usage, proto::str(SP_ERR_INVALID_ARGUMENT),
                           tr("Invalid UID: %1").arg(m_values.value(u"dump"_s)));
        dump = store.readDump(uid);
        if (!dump.isValid())
            return failure(Failed, u"not_found"_s, tr("Unknown dump: %1").arg(uid));
    } else if (m_values.contains(u"material"_s) && m_values.contains(u"variant"_s)) {
        const BambuDumpStore::Pick pick = store.pickRandom(m_values.value(u"material"_s), m_values.value(u"variant"_s));
        if (!pick.code.isEmpty())
            return failure(Failed, pick.code, pick.message);
        dump = pick.dump;
        uids = store.uids(m_values.value(u"material"_s), m_values.value(u"variant"_s));
        log(pick.message);
    } else {
        return failure(Usage, u"missing_argument"_s,
                       tr("bambu clone needs --dump, or --material and --variant."));
    }
    const Outcome connected = connectReader();
    if (!connected.code.isEmpty())
        return connected;
    PasswordStore passwords(systemSecrets());
    CliAsker asker(m_confirm, m_err, m_tty ? m_in : nullptr);
    BambuClone flow(&m_conn, &passwords, &asker);
    QObject::connect(&flow, &BambuClone::logMessage, [this](const QString &t) { log(t); });
    QObject::connect(&flow, &BambuClone::hint, [this](const Hint &h) { logHint(h); });
    bool done = false;
    bool ok = false;
    QObject::connect(&flow, &BambuClone::finished, [&](bool success) {
        ok = success;
        done = true;
    });
    if (!flow.start(dump, [&](const QString &uid) { return uids.contains(uid) ? store.readDump(uid) : BambuDump(); }))
        return failure(exitFor(flow.result().code), flow.result().code, flow.result().message, true);
    waitForWrite(done);
    const BambuClone::Result &r = flow.result();
    if (!ok)
        return declined(asker, r.code, r.message);
    Outcome o;
    o.result = {{u"dump_uid"_s, r.dump.uid},
                {u"tag"_s, tagreport::identityJson(r.card)},
                {u"method"_s, pathKey(r.path)},
                {u"verified"_s, r.verified},
                {u"ams"_s, amsKey(r.ams)}};
    o.lines << r.message;
    return o;
}

QString Runner::tagUid(Outcome *failed)
{
    if (!m_uid.isEmpty())
        return m_uid;
    const Outcome connected = connectReader();
    if (!connected.code.isEmpty()) {
        *failed = connected;
        return {};
    }
    const QJsonObject r = send(tr("Read tag UID"), {{proto::str(SP_KEY_CMD), proto::str(SP_CMD_SELECT)}});
    if (isError(r)) {
        *failed = readerError(r);
        return {};
    }
    const QString uid = SpoolmanClient::normalizeUid(r.value(proto::str(SP_KEY_UID)).toString());
    if (uid.isEmpty())
        *failed = failure(ReaderProblem, u"unexpected_reply"_s,
                          tagid::unexpectedUidText());
    else
        log(tr("Tag UID read: %1").arg(uid));
    return uid;
}

void Runner::setUpSpoolman(SpoolmanLink &link, SecretBackend &secrets)
{
    const QSettings settings;
    link.setServer(m_values.value(u"server"_s, settings.value(SpoolmanLink::urlKey()).toString()));
    link.setUser(m_values.value(u"user"_s, settings.value(SpoolmanLink::userKey()).toString()));
    std::optional<QString> typed;
    if (m_values.contains(u"spoolman-password-stdin"_s))
        typed = readSecret(tr("Spoolman password"));
    link.setPasswordTyped(typed.has_value());
    QObject::connect(&link, &SpoolmanLink::logMessage, [this](const QString &t) { log(t); });
    link.setCredentials([&link, &secrets, typed](std::function<void()> next) {
        link.login(&secrets, typed, tr("Use --spoolman-password-stdin."), std::move(next));
    });
}

SpoolmanLink::Result Runner::waitFor(const std::function<void(SpoolmanLink::Done)> &step)
{
    SpoolmanLink::Result result;
    bool done = false;
    step([&](const SpoolmanLink::Result &r) {
        result = r;
        done = true;
    });
    if (!waitUntil([&] { return done; }, FlowLimitMs)) {
        result.code = u"timeout"_s;
        result.message = tr("No answer within the time limit.");
    }
    return result;
}

Outcome Runner::spoolmanFailure(const CliAsker &asker, const SpoolmanLink::Result &r)
{
    if (r.code == proto::str(osc::code::Declined))
        return declined(asker, r.code, r.message);
    return failure(exitFor(r.code), r.code, r.message, !r.message.isEmpty());
}

// Spool ID from --spool
bool spoolOption(const QMap<QString, QString> &values, const QString &command, int *id,
                 Outcome *failed)
{
    if (!values.contains(u"spool"_s)) {
        *failed = failure(Usage, u"missing_argument"_s,
                          QCoreApplication::translate("Cli", "%1 needs --spool.").arg(command));
        return false;
    }
    bool ok = false;
    *id = values.value(u"spool"_s).toInt(&ok);
    if (!ok || *id <= 0) {
        *failed = failure(Usage, proto::str(SP_ERR_INVALID_ARGUMENT),
                          QCoreApplication::translate("Cli", "Invalid spool ID: %1")
                              .arg(values.value(u"spool"_s)));
        return false;
    }
    return true;
}

Outcome Runner::spoolmanCheck()
{
    CliAsker asker(m_confirm, m_err, m_tty ? m_in : nullptr);
    const std::unique_ptr<SecretBackend> secrets = systemSecrets();
    SpoolmanLink link(&asker);
    setUpSpoolman(link, *secrets);
    const SpoolmanLink::Result r = waitFor([&](SpoolmanLink::Done d) { link.check(d); });
    if (!r.ok())
        return spoolmanFailure(asker, r);
    Outcome o;
    o.result = {{u"server"_s, link.client()->server().toString()},
                {u"version"_s, r.version},
                {u"tags_supported"_s, SpoolmanClient::supportsTags(r.version)},
                {u"minimum_version"_s, SpoolmanClient::minimumVersion()}};
    o.lines << r.message;
    return o;
}

Outcome Runner::spoolmanList()
{
    CliAsker asker(m_confirm, m_err, m_tty ? m_in : nullptr);
    const std::unique_ptr<SecretBackend> secrets = systemSecrets();
    SpoolmanLink link(&asker);
    setUpSpoolman(link, *secrets);
    const bool archived = m_values.contains(u"archived"_s);
    const SpoolmanLink::Result r =
        waitFor([&](SpoolmanLink::Done d) { link.spools(archived, d); });
    if (!r.ok())
        return spoolmanFailure(asker, r);
    QJsonArray list;
    Outcome o;
    for (const SpoolmanSpool &s : r.spools) {
        list.append(spoolJson(s));
        o.lines << spoolLine(s);
    }
    if (r.spools.isEmpty())
        o.lines << tr("No spools.");
    o.result = {{u"spools"_s, list}};
    return o;
}

Outcome Runner::spoolmanLink()
{
    int spoolId = 0;
    Outcome failed;
    if (!spoolOption(m_values, u"spoolman link"_s, &spoolId, &failed))
        return failed;
    const QString uid = tagUid(&failed);
    if (uid.isEmpty())
        return failed;
    CliAsker asker(m_confirm, m_err, m_tty ? m_in : nullptr);
    const std::unique_ptr<SecretBackend> secrets = systemSecrets();
    SpoolmanLink link(&asker);
    setUpSpoolman(link, *secrets);
    const SpoolmanLink::Result r =
        waitFor([&](SpoolmanLink::Done d) { link.link(spoolId, uid, d); });
    if (r.httpStatus == 404 && !r.moveTried) {
        // This spool, or no Spoolman at this address?
        const SpoolmanLink::Result list = waitFor([&](SpoolmanLink::Done d) { link.spools(true, d); });
        if (list.ok() && std::none_of(list.spools.cbegin(), list.spools.cend(),
                                      [spoolId](const SpoolmanSpool &s) { return s.id == spoolId; }))
            return failure(Failed, u"not_found"_s, tr("No spool with ID %1.").arg(spoolId));
    }
    if (!r.ok())
        return spoolmanFailure(asker, r);
    Outcome o;
    o.result = {{u"uid"_s, uid},
                {u"spool_id"_s, spoolId},
                {u"moved_from"_s, r.moveTried ? holderJson(r.holder) : QJsonValue(QJsonValue::Null)}};
    o.lines << r.message;
    return o;
}

Outcome Runner::spoolmanUnlink()
{
    int spoolId = 0;
    Outcome failed;
    if (!spoolOption(m_values, u"spoolman unlink"_s, &spoolId, &failed))
        return failed;
    CliAsker asker(m_confirm, m_err, m_tty ? m_in : nullptr);
    const std::unique_ptr<SecretBackend> secrets = systemSecrets();
    SpoolmanLink link(&asker);
    setUpSpoolman(link, *secrets);
    const SpoolmanLink::Result list = waitFor([&](SpoolmanLink::Done d) { link.spools(true, d); });
    if (!list.ok())
        return spoolmanFailure(asker, list);
    const auto it = std::find_if(list.spools.cbegin(), list.spools.cend(),
                                 [spoolId](const SpoolmanSpool &s) { return s.id == spoolId; });
    if (it == list.spools.cend())
        return failure(Failed, u"not_found"_s, tr("No spool with ID %1.").arg(spoolId));
    const SpoolmanSpool spool = *it;
    const SpoolmanLink::Result r = waitFor([&](SpoolmanLink::Done d) { link.unlink(spool, d); });
    if (!r.ok())
        return spoolmanFailure(asker, r);
    Outcome o;
    o.result = {{u"spool_id"_s, spoolId}, {u"unlinked"_s, QJsonArray::fromStringList(spool.tags)}};
    o.lines << r.message;
    return o;
}

Outcome Runner::spoolmanSend()
{
    CliAsker asker(m_confirm, m_err, m_tty ? m_in : nullptr);
    const std::unique_ptr<SecretBackend> secrets = systemSecrets();
    SpoolmanLink link(&asker);
    setUpSpoolman(link, *secrets);
    if (const QString problem = SpoolmanTransfer::addressProblem(link.server()); !problem.isEmpty())
        return failure(Usage, proto::str(SP_ERR_INVALID_ARGUMENT), problem);
    const Outcome connected = connectReader();
    if (!connected.code.isEmpty())
        return connected;
    SpoolmanTransfer::Result r;
    bool done = false;
    SpoolmanTransfer transfer(&m_conn, &link, &asker);
    QObject::connect(&transfer, &SpoolmanTransfer::logMessage, [this](const QString &t) { log(t); });
    transfer.start([&](const SpoolmanTransfer::Result &result) {
        r = result;
        done = true;
    });
    if (!waitUntil([&] { return done; }, FlowLimitMs))
        return failure(Failed, u"timeout"_s, tr("No answer within the time limit."));
    if (r.code == proto::str(osc::code::Declined))
        return declined(asker, r.code, r.message);
    if (!r.ok())
        return failure(exitFor(r.code), r.code, r.message, r.logged);
    Outcome o;
    o.result = {{u"server"_s, r.server},
                {u"user"_s, r.user.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(r.user)},
                {u"password_sent"_s, r.withPassword}};
    o.lines << SpoolmanTransfer::savedText();
    return o;
}

Outcome Runner::spoolmanFind()
{
    Outcome failed;
    const QString uid = tagUid(&failed);
    if (uid.isEmpty())
        return failed;
    CliAsker asker(m_confirm, m_err, m_tty ? m_in : nullptr);
    const std::unique_ptr<SecretBackend> secrets = systemSecrets();
    SpoolmanLink link(&asker);
    setUpSpoolman(link, *secrets);
    const SpoolmanLink::Result r = waitFor([&](SpoolmanLink::Done d) { link.find(uid, d); });
    if (!r.ok())
        return spoolmanFailure(asker, r);
    QJsonValue filament = QJsonValue::Null;
    if (!r.filaments.isEmpty()) {
        const SpoolmanFilament &f = r.filaments.first();
        QJsonObject found = filamentJson(f.id, f.name, f.vendor, f.material, f.colorHex);
        found.insert(u"tags"_s, QJsonArray::fromStringList(f.tags));
        filament = found;
    }
    Outcome o;
    o.result = {{u"uid"_s, uid},
                {u"spool"_s, r.spools.isEmpty() ? QJsonValue(QJsonValue::Null)
                                                : QJsonValue(spoolJson(r.spools.first()))},
                {u"filament"_s, filament}};
    o.lines << r.message;
    return o;
}

Outcome Runner::firmwareCheck()
{
    const ReaderInfo info = m_conn.readerInfo();
    const QString given = m_values.value(u"board"_s);
    if (!given.isEmpty() && !hw::findMcu(given))
        return unknownBoard(given);
    // Board image reader: only its own image
    if (const auto [code, text] = FirmwareUpdate::boardRefusal(info, given); !code.isEmpty())
        return boardFailure(code, text);
    const QStringList boards = given.isEmpty() ? FirmwareUpdate::boards(info, m_port) : QStringList{given};
    const FirmwareUpdate::Offer offer = FirmwareUpdate::check(info, boards);
    if (offer.board.isEmpty())
        return boardNeeded(boards);
    const FirmwareFlasher::Firmware &shipped = offer.shipped;
    Outcome o;
    o.result = {{u"board"_s, offer.board},
                {u"reader_firmware"_s, countJson(info.firmware())},
                {u"reader_protocol"_s, info.protocol()},
                {u"shipped_firmware"_s, countJson(shipped.fw)},
                {u"shipped_protocol"_s, countJson(shipped.proto)},
                {u"update_available"_s, offer.newer}};
    if (usesWeb()) {
        WifiAnswer answer;
        const Outcome asked = askWeb(&answer);
        if (!asked.code.isEmpty())
            return asked;
        o.result[u"web_firmware"_s] = countJson(answer.firmware);
        o.result[u"web_bytes"_s] = answer.bytes > 0 ? QJsonValue(answer.bytes) : QJsonValue(QJsonValue::Null);
        o.lines << (answer.firmware > 0 ? tr("The address has firmware v%1.").arg(answer.firmware)
                                        : tr("There is firmware at the address. It tells no version."));
    }
    if (shipped.fw <= 0)
        o.lines << FirmwareUpdate::noFirmware(offer.board, hw::findMcu(offer.board)->name);
    else if (offer.newer)
        o.lines << FirmwareUpdate::offerText(info, offer);
    else if (info.firmware() <= 0)
        o.lines << tr("The reader does not report its firmware version; this program ships v%1.").arg(shipped.fw);
    else
        o.lines << tr("The reader runs v%1, this program ships v%2: no update needed.")
                       .arg(info.firmware())
                       .arg(shipped.fw);
    return o;
}

Outcome Runner::waitForWifi(bool (*can)(const ReaderInfo &), const std::function<bool(ReaderWifi &)> &step,
                            WifiAnswer *answer)
{
    const ReaderInfo info = m_conn.readerInfo();
    if (!can(info))
        return notSupported(can == &ReaderWifi::canLoadFirmware ? FirmwareUpdate::noWifiUpdateText()
                            : can == &ReaderWifi::canProtect && ReaderWifi::isSupported(info)
                                ? tr("This works only over USB.")
                                : ReaderWifi::joinRefusal(info, m_port));
    ReaderWifi wifi(&m_conn);
    Outcome o;
    bool done = false;
    QObject::connect(&wifi, &ReaderWifi::network, [&](const ReaderWifi::Network &network) {
        answer->network = network;
        done = true;
    });
    QObject::connect(&wifi, &ReaderWifi::firmwareFound, [&](int version, qint64 bytes) {
        answer->firmware = version;
        answer->bytes = bytes;
        done = true;
    });
    QObject::connect(&wifi, &ReaderWifi::failed, [&](const QString &code, const QString &text) {
        o = failure(exitFor(code), code, text);
        done = true;
    });
    if (!step(wifi))
        return notStarted(tr("The reader is busy."));
    waitUntil([&] { return done; }, FlowLimitMs);
    return o;
}

QJsonObject Runner::networkJson(const ReaderWifi::Network &network)
{
    return {{u"ssid"_s, tagreport::textJson(network.ssid)},
            {u"address"_s, tagreport::textJson(network.address)},
            {u"name"_s, tagreport::textJson(network.name)},
            {u"protected"_s, network.isProtected}};
}

Outcome Runner::wifiStatus()
{
    WifiAnswer answer;
    Outcome o = waitForWifi(&ReaderWifi::isSupported, [](ReaderWifi &wifi) { return wifi.askNetwork(); }, &answer);
    if (!o.code.isEmpty())
        return o;
    const ReaderWifi::Network &now = answer.network;
    o.result = networkJson(now);
    o.lines << (now.ssid.isEmpty() ? tr("The reader has no Wi-Fi network.")
                                   : tr("Wi-Fi network of the reader: %1").arg(now.ssid));
    if (!now.address.isEmpty())
        //: %1 = name, %2 = address
        o.lines << tr("In the network it is %1 (%2).").arg(now.name, now.address);
    if (now.isProtected)
        o.lines << tr("Programs in the network need its access password.");
    return o;
}

Outcome Runner::wifiSearch()
{
    ReaderSearch search;
    search.start();
    waitUntil([&] { return !search.isRunning(); }, ConnectLimitMs);
    QJsonArray list;
    Outcome o;
    for (const NetworkReader &reader : search.found()) {
        const QString port = NetworkReader::portOf(reader.name);
        list.append(QJsonObject{{u"port"_s, port},
                                {u"name"_s, reader.name},
                                {u"address"_s, reader.address.toString()},
                                {u"mcu"_s, tagreport::textJson(reader.mcu)},
                                {u"board"_s, tagreport::textJson(reader.board)},
                                {u"firmware"_s, countJson(reader.firmware)},
                                {u"protocol"_s, countJson(reader.protocol)},
                                {u"protected"_s, reader.isProtected}});
        o.lines << u"%1\t%2\t%3"_s.arg(port, reader.address.toString(), reader.mcu);
    }
    if (list.isEmpty())
        o.lines << tr("No reader found in the network.");
    o.result = {{u"readers"_s, list}};
    return o;
}

Outcome Runner::wifiProtect()
{
    if (!m_readerPassword)
        return failure(Usage, u"missing_argument"_s, tr("wifi protect needs --reader-password-stdin."));
    if (const QString error = NetworkLink::passwordError(*m_readerPassword); !error.isEmpty())
        return failure(Usage, proto::str(SP_ERR_INVALID_ARGUMENT), error);
    if (m_port == u"wifi"_s || NetworkReader::isPort(m_port)) // no login with the new one
        return notSupported(tr("This works only over USB."));
    const Outcome repeated = repeatSecret([this](const QString &again) { return again == *m_readerPassword; });
    if (!repeated.code.isEmpty())
        return repeated;
    const Outcome connected = connectReader();
    if (!connected.code.isEmpty())
        return connected;
    m_conn.network()->setSecrets(systemSecrets());
    WifiAnswer answer;
    Outcome o = waitForWifi(&ReaderWifi::canProtect, [this](ReaderWifi &wifi) { return wifi.protect(*m_readerPassword); },
                            &answer);
    if (!o.code.isEmpty())
        return o;
    o.result = networkJson(answer.network);
    o.lines << tr("Programs in the network need the access password now.");
    return o;
}

Outcome Runner::wifiUnprotect()
{
    m_conn.network()->setSecrets(systemSecrets());
    WifiAnswer answer;
    Outcome o = waitForWifi(&ReaderWifi::canProtect, [](ReaderWifi &wifi) { return wifi.unprotect(); }, &answer);
    if (!o.code.isEmpty())
        return o;
    o.result = networkJson(answer.network);
    o.lines << tr("Every program in the network can use the reader now.");
    return o;
}

Outcome Runner::wifiJoin()
{
    const QString ssid = m_values.value(u"ssid"_s);
    if (ssid.isEmpty())
        return failure(Usage, u"missing_argument"_s, tr("wifi join needs --ssid."));
    const QString password = m_values.contains(u"wifi-password-stdin"_s) ? readSecret(tr("Wi-Fi password")) : QString();
    if (const QString error = ReaderWifi::entryError(ssid, password); !error.isEmpty())
        return failure(Usage, proto::str(SP_ERR_INVALID_ARGUMENT), error);
    const Outcome connected = connectReader();
    if (!connected.code.isEmpty())
        return connected;
    WifiAnswer answer;
    Outcome o = waitForWifi(&ReaderWifi::canJoin, [&](ReaderWifi &wifi) { return wifi.join(ssid, password); }, &answer);
    if (!o.code.isEmpty())
        return o;
    o.result = networkJson(answer.network);
    //: %1 = network, %2 = address
    o.lines << tr("Joined %1 as %2. The reader keeps the network and its password.")
                   .arg(answer.network.ssid, answer.network.address);
    return o;
}

Outcome Runner::wifiForget()
{
    m_conn.network()->setSecrets(systemSecrets());
    WifiAnswer answer;
    Outcome o = waitForWifi(&ReaderWifi::canJoin, [](ReaderWifi &wifi) { return wifi.forget(); }, &answer);
    if (o.code.isEmpty())
        o.lines << tr("The reader has no Wi-Fi network any more.");
    return o;
}

// --release or --url: what exists for this reader
Outcome Runner::askWeb(WifiAnswer *answer)
{
    const QString address = m_values.value(u"url"_s);
    if (const QString error = ReaderWifi::addressError(address); !error.isEmpty() || (m_values.contains(u"url"_s) && address.isEmpty()))
        return failure(Usage, proto::str(SP_ERR_INVALID_ARGUMENT), error.isEmpty() ? tr("--url needs an address.") : error);
    return waitForWifi(&ReaderWifi::canLoadFirmware,
                       [&address](ReaderWifi &wifi) { return wifi.lookForFirmware(address); }, answer);
}

// The reader loads it itself
Outcome Runner::webFlash()
{
    const Outcome connected = connectReader();
    if (!connected.code.isEmpty())
        return connected;
    const ReaderInfo info = m_conn.readerInfo();
    WifiAnswer answer;
    Outcome o = askWeb(&answer);
    if (!o.code.isEmpty())
        return o;
    o.result = {{u"web_firmware"_s, countJson(answer.firmware)}};
    CliAsker asker(m_confirm, m_err, m_tty ? m_in : nullptr);
    FirmwareUpdate flow(&m_conn, &asker);
    flow.setVerbose(true);
    QObject::connect(&flow, &FirmwareUpdate::logMessage, [this](const QString &t) { log(t); });
    bool done = false, ok = false;
    QObject::connect(&flow, &FirmwareUpdate::finished, [&](bool success) {
        ok = success;
        done = true;
    });
    FirmwareUpdate::Request request;
    const QStringList ids = FirmwareUpdate::boards(info, m_port);
    const hw::Mcu *chip = ids.size() == 1 ? hw::findMcu(ids.first()) : nullptr;
    request.mcu = chip ? chip->id : QString();
    request.mcuName = chip ? chip->name : info.mcu();
    request.port = m_port;
    request.firmware.fw = answer.firmware;
    request.overWifi = true;
    request.address = m_values.value(u"url"_s);
    const FirmwareUpdate::Result &r = flow.result();
    if (!flow.start(request))
        return failure(exitFor(r.code), r.code, r.message, true);
    waitForFlash(flow, done);
    if (!ok)
        return declined(asker, r.code, r.message);
    if (r.reopened && !g_stopSignal)
        waitUntil([&] { return r.readerFw >= 0; }, ConnectLimitMs);
    if (r.code == u"version_mismatch"_s)
        return failure(Failed, r.code, r.message, true);
    o.result[u"reader_firmware"_s] = r.readerFw >= 0 ? QJsonValue(r.readerFw) : QJsonValue(QJsonValue::Null);
    const bool tells = answer.firmware > 0 && answer.firmware != info.firmware(); // which one runs
    o.result[u"verified"_s] = tells ? QJsonValue(r.readerFw >= 0) : QJsonValue(QJsonValue::Null);
    o.lines << r.message;
    return o;
}

Outcome Runner::unknownBoard(const QString &id)
{
    QStringList ids;
    for (const hw::Mcu &mcu : hw::mcus())
        ids << mcu.id;
    return failure(Usage, proto::str(SP_ERR_INVALID_ARGUMENT),
                   //: %2 = board IDs, e.g. esp8266_d1mini
                   tr("Unknown board: %1. Possible: %2").arg(id, ids.join(u", "_s)));
}

Outcome Runner::boardNeeded(const QStringList &ids)
{
    return failure(Usage, u"missing_argument"_s,
                   ids.size() > 1
                       ? tr("Several boards fit (%1); give --board.").arg(ids.join(u", "_s))
                       : tr("The reader does not report its microcontroller; give --board."));
}

Outcome Runner::firmwareFlash()
{
    if (usesWeb())
        return webFlash();
    QString mcu = m_values.value(u"board"_s);
    if (mcu.isEmpty()) {
        if (m_port.isEmpty() && !m_device)
            return failure(Usage, u"missing_argument"_s,
                           tr("firmware flash needs --board, or --port of a reader that reports "
                              "its microcontroller."));
        const Outcome connected = connectReader(true);
        if (!connected.code.isEmpty())
            return connected;
        const ReaderInfo info = m_conn.readerInfo();
        if (const auto [code, text] = FirmwareUpdate::boardRefusal(info, {}); !code.isEmpty())
            return boardFailure(code, text);
        const QStringList ids = FirmwareUpdate::boards(info, m_port);
        if (ids.size() != 1)
            return boardNeeded(ids);
        mcu = ids.first();
    }
    const hw::Mcu *chip = hw::findMcu(mcu);
    if (!chip)
        return unknownBoard(mcu);
    if (!FirmwareFlasher::canFlash(mcu))
        return failure(Usage, proto::str(SP_ERR_INVALID_ARGUMENT),
                       tr("OmniSpool cannot flash the %1.").arg(chip->name));
    FirmwareFlasher::Firmware firmware;
    if (m_values.contains(u"file"_s)) {
        firmware.path = m_values.value(u"file"_s);
        if (!QFileInfo(firmware.path).isFile())
            return failure(Usage, proto::str(SP_ERR_INVALID_ARGUMENT), tr("Cannot read %1").arg(firmware.path));
    } else {
        firmware = FirmwareFlasher::bundledFirmware(mcu);
    }
    const FirmwareFlasher::Tool tool = FirmwareFlasher::tool(mcu);
    // --board, flashed through this port: ask its board
    if (!m_values.value(u"board"_s).isEmpty() && !firmware.path.isEmpty()
        && (tool == FirmwareFlasher::Tool::Uf2 || tool == FirmwareFlasher::Tool::Esptool // may do without
            || !FirmwareFlasher::findTool(tool).isEmpty())
        && !FirmwareFlasher::usablePort(mcu, m_port).isEmpty())
        connectReader(true); // no answer: flash anyway
    // Without a cable only its running firmware can
    if ((m_port == u"wifi"_s || NetworkReader::isPort(m_port)) && !m_conn.isOpen()) {
        if (const Outcome connected = connectReader(true); !connected.code.isEmpty())
            return connected;
    }
    CliAsker asker(m_confirm, m_err, m_tty ? m_in : nullptr);
    FirmwareUpdate flow(&m_conn, &asker);
    flow.setVerbose(true);
    QObject::connect(&flow, &FirmwareUpdate::logMessage, [this](const QString &t) { log(t); });
    bool done = false;
    bool ok = false;
    QObject::connect(&flow, &FirmwareUpdate::finished, [&](bool success) {
        ok = success;
        done = true;
    });
    const auto isBoardCode = [](const QString &code) {
        return code == u"wrong_board"_s || code == u"unknown_board"_s;
    };
    if (!flow.start({mcu, chip->name, m_port, firmware, false})) {
        const FirmwareUpdate::Result &r = flow.result();
        if (r.code == u"missing_port"_s)
            return failure(Usage, u"missing_argument"_s,
                           tr("This command needs --port; \"ports\" lists the serial ports."));
        if (isBoardCode(r.code))
            return boardFailure(r.code, r.message, true);
        return failure(exitFor(r.code), r.code, r.message, !r.message.isEmpty());
    }
    waitForFlash(flow, done);
    const FirmwareUpdate::Result &r = flow.result();
    if (!ok && isBoardCode(r.code))
        return boardFailure(r.code, r.message, true);
    // Ctrl+C reaches the flash tool, which may end
    if (!ok && g_stopSignal && r.code == u"flash_failed"_s)
        return failure(Failed, proto::str(SP_ERR_CANCELLED),
                       FirmwareUpdate::cancelledText());
    if (!ok)
        return declined(asker, r.code, r.message);
    // Written; an unreachable reader is only not verified
    if (r.reopened && !g_stopSignal)
        waitUntil([&] { return r.readerFw >= 0; }, ConnectLimitMs);
    const bool ownFile = firmware.fw <= 0;
    if (r.code == u"version_mismatch"_s)
        return failure(Failed, r.code, r.message, true);
    QJsonValue verified(r.readerFw >= 0);
    if (ownFile)
        verified = QJsonValue::Null; // its version is not known
    Outcome o;
    o.result = {{u"board"_s, mcu},
                {u"file"_s, firmware.path},
                {u"shipped_firmware"_s, countJson(firmware.fw)},
                {u"port"_s, tagreport::textJson(r.port)},
                {u"reader_firmware"_s, r.readerFw >= 0 ? QJsonValue(r.readerFw)
                                                       : QJsonValue(QJsonValue::Null)},
                {u"verified"_s, verified}};
    o.lines << r.message;
    return o;
}

// Waits for a PasswordStore callback
template<typename F>
bool waitStore(F start)
{
    bool done = false;
    start([&done] { done = true; });
    return waitUntil([&] { return done; }, FlowLimitMs);
}

Outcome Runner::passwordsList()
{
    PasswordStore store(systemSecrets());
    const QStringList names = store.names();
    Outcome o;
    o.result = {{u"passwords"_s, QJsonArray::fromStringList(names)},
                {u"persistent"_s, store.isPersistent()}};
    o.lines = names;
    if (names.isEmpty())
        o.lines << tr("No saved passwords.");
    return o;
}

Outcome Runner::passwordsAdd()
{
    const QString name = m_args.value(0).trimmed();
    PasswordStore store(systemSecrets());
    if (const QString problem = PasswordStore::nameProblem(name, store.names()); !problem.isEmpty())
        return failure(Usage, proto::str(SP_ERR_INVALID_ARGUMENT), problem);
    NtagPassword pw = NtagPassword::generate(name);
    if (!m_values.contains(u"generate"_s)) {
        pw = NtagPassword::fromHex(name, readSecret(tr("Tag password (12 or 8 hex digits)")).trimmed());
        if (!pw.isValid())
            return failure(Usage, proto::str(SP_ERR_INVALID_ARGUMENT),
                           tr("Expected on stdin: 12 hex digits (PWD and PACK), or 8 with PACK "
                              "0000; or use --generate."));
        if (const Outcome checked = checkTyped(pw); !checked.code.isEmpty())
            return checked;
    }
    if (!store.isPersistent())
        return failure(Failed, u"no_keychain"_s,
                       tr("No system password store available; the password cannot be saved."));
    bool ok = false;
    QString error;
    waitStore([&](const std::function<void()> &finished) {
        store.add(pw, [&, finished](bool success, const QString &text) {
            ok = success;
            error = text;
            finished();
        });
    });
    if (!ok)
        return failure(Failed, store.errorCode(), error);
    Outcome o;
    o.result = {{u"name"_s, name}};
    o.lines << tr("Password \"%1\" saved in the system password store.").arg(name);
    return o;
}

Outcome Runner::passwordsRemove()
{
    const QString name = m_args.value(0);
    PasswordStore store(systemSecrets());
    if (!store.contains(name))
        return failure(Failed, u"not_found"_s, tr("Unknown password: %1").arg(name));
    CliAsker asker(m_confirm, m_err, m_tty ? m_in : nullptr);
    bool yes = false;
    asker.ask(PasswordStore::removeQuestion(name), [&yes](bool answer) { yes = answer; });
    if (!yes)
        return declined(asker, proto::str(osc::code::Declined), {});
    bool ok = false;
    QString error;
    waitStore([&](const std::function<void()> &finished) {
        store.remove(name, [&, finished](bool success, const QString &text) {
            ok = success;
            error = text;
            finished();
        });
    });
    if (!ok)
        return failure(Failed, store.errorCode(), error);
    Outcome o;
    o.result = {{u"name"_s, name}};
    o.lines << tr("Password \"%1\" deleted.").arg(name);
    return o;
}

Outcome Runner::passwordsExport()
{
    const QString path = m_args.value(0);
    PasswordStore store(systemSecrets());
    if (store.names().isEmpty())
        return failure(Failed, u"no_passwords"_s, PasswordStore::nothingToExportText());
    if (QFileInfo::exists(path))
        return failure(Usage, proto::str(SP_ERR_INVALID_ARGUMENT), tr("%1 already exists.").arg(path));
    if (!m_values.contains(u"passphrase-stdin"_s))
        return failure(Usage, u"missing_argument"_s,
                       tr("passwords export needs --passphrase-stdin."));
    const bool forDevice = m_values.contains(u"for-device"_s);
    if (forDevice) {
        for (const QString &name : store.names()) {
            if (const QString problem = PasswordStore::deviceNameProblem(name); !problem.isEmpty())
                return failure(Usage, proto::str(SP_ERR_INVALID_ARGUMENT), problem);
        }
    }
    const QString passphrase = readSecret(tr("Export password"));
    if (const QString problem = exportcrypto::passphraseProblem(passphrase, forDevice); !problem.isEmpty())
        return failure(Usage, proto::str(SP_ERR_INVALID_ARGUMENT), problem);
    const Outcome repeated = repeatSecret([&passphrase](const QString &again) { return again == passphrase; });
    if (!repeated.code.isEmpty())
        return repeated;
    bool ok = false;
    QString error;
    waitStore([&](const std::function<void()> &finished) {
        store.exportTo(path, passphrase, [&, finished](bool success, const QString &text) {
            ok = success;
            error = text;
            finished();
        }, forDevice, false);
    });
    if (!ok)
        return failure(Failed, store.errorCode(), error);
    Outcome o;
    o.result = {{u"file"_s, path}, {u"count"_s, int(store.names().size())}};
    o.lines << PasswordStore::exportedText(path);
    return o;
}

Outcome Runner::passwordsImport()
{
    const QString path = m_args.value(0);
    if (!QFileInfo(path).isFile())
        return failure(Usage, proto::str(SP_ERR_INVALID_ARGUMENT), tr("Cannot read %1").arg(path));
    if (!m_values.contains(u"passphrase-stdin"_s))
        return failure(Usage, u"missing_argument"_s,
                       tr("passwords import needs --passphrase-stdin."));
    const QString passphrase = readSecret(tr("Export password"));
    PasswordStore store(systemSecrets());
    bool ok = false;
    int added = 0;
    int renamed = 0;
    QString error;
    waitStore([&](const std::function<void()> &finished) {
        store.importFrom(path, passphrase,
                         [&, finished](bool success, int a, int r, const QString &text) {
            ok = success;
            added = a;
            renamed = r;
            error = text;
            finished();
        });
    });
    if (!ok)
        return failure(Failed, store.errorCode(), error);
    Outcome o;
    o.result = {{u"added"_s, added}, {u"renamed"_s, renamed}};
    o.lines << PasswordStore::importedText(added, renamed);
    return o;
}

Outcome Runner::passwordsSend()
{
    if (!m_values.contains(u"password"_s) && !m_values.contains(u"all"_s))
        return failure(Usage, u"missing_argument"_s, tr("passwords send needs --password or --all."));
    PasswordStore store(systemSecrets());
    const QStringList names = m_values.contains(u"all"_s) ? store.names() : QStringList{m_values.value(u"password"_s)};
    if (names.isEmpty())
        return failure(Failed, u"no_passwords"_s, PasswordTransfer::nothingToSendText());
    for (const QString &name : names) {
        if (!store.contains(name))
            return failure(Failed, u"not_found"_s, tr("Unknown password: %1").arg(name));
        if (const QString problem = PasswordStore::deviceNameProblem(name); !problem.isEmpty())
            return failure(Usage, proto::str(SP_ERR_INVALID_ARGUMENT), problem);
    }
    const Outcome connected = connectReader();
    if (!connected.code.isEmpty())
        return connected;
    if (!PasswordTransfer::isSupported(m_conn.readerInfo()))
        return notSupported(PasswordTransfer::notSupportedMessage());
    CliAsker asker(m_confirm, m_err, m_tty ? m_in : nullptr);
    bool yes = false;
    asker.ask(PasswordTransfer::question(int(names.size())), [&yes](bool answer) { yes = answer; });
    if (!yes)
        return declined(asker, proto::str(osc::code::Declined), {});
    PasswordTransfer transfer(&m_conn, &store);
    bool ok = false, done = false;
    QObject::connect(&transfer, &PasswordTransfer::finished, [&](bool success) {
        ok = success;
        done = true;
    });
    QString error;
    if (!transfer.start(names, &error))
        return notStarted(error);
    log(PasswordTransfer::confirmText());
    waitUntil([&] { return done; }, FlowLimitMs);
    const PasswordTransfer::Result &r = transfer.result();
    if (!done)
        return failure(Failed, u"password"_s, tr("The password store did not answer."));
    if (!ok)
        return failure(exitFor(r.code), r.code, r.message, r.logged);
    Outcome o;
    o.result = {{u"count"_s, r.count}, {u"added"_s, r.added}, {u"renamed"_s, r.renamed}};
    o.lines << PasswordTransfer::savedText(r.added, r.renamed);
    return o;
}

Outcome Runner::readerSend()
{
    // "-": keeps passwords off the command line
    const QString text = m_args.value(0) == u"-"_s ? readSecret(tr("JSON command")) : m_args.value(0);
    const QByteArray line = text.trimmed().toUtf8();
    QString error;
    if (!rawcommand::check(line, &error))
        return failure(Usage, proto::str(SP_ERR_INVALID_ARGUMENT), error);
    CliAsker asker(m_confirm, m_err, m_tty ? m_in : nullptr);
    bool yes = false;
    asker.ask(rawcommand::question(line), [&yes](bool answer) { yes = answer; });
    if (!yes)
        return declined(asker, proto::str(osc::code::Declined), {});
    const Outcome connected = connectReader();
    if (!connected.code.isEmpty())
        return connected;
    // First reply, events skipped
    QJsonObject reply;
    const QMetaObject::Connection watch = QObject::connect(
        &m_conn, &ReaderConnection::messageReceived, [&reply](const QJsonObject &m) {
            const QString status = m.value(proto::str(SP_KEY_STATUS)).toString();
            if (reply.isEmpty() && !status.isEmpty() && status != proto::str(SP_ST_EVENT))
                reply = m;
        });
    const bool sent = m_conn.sendRaw(line);
    if (sent)
        waitUntil([&] { return !reply.isEmpty(); }, m_conn.timeout());
    QObject::disconnect(watch);
    if (reply.isEmpty())
        return failure(ReaderProblem, proto::str(osc::code::NoAnswer), ReaderConnection::noAnswerText());
    Outcome o;
    o.result = {{u"reply"_s, reply}};
    o.lines << QString::fromUtf8(QJsonDocument(reply).toJson(QJsonDocument::Compact));
    return o;
}

} // namespace

QJsonObject portJson(const QString &name, const QString &location, const QString &description,
                     const QString &manufacturer, std::optional<quint16> vendor, std::optional<quint16> product)
{
    const auto id = [](std::optional<quint16> v) {
        return v ? QJsonValue(u"%1"_s.arg(*v, 4, 16, QLatin1Char('0')).toUpper()) : QJsonValue(QJsonValue::Null);
    };
    return {{u"name"_s, name},
            {u"location"_s, location},
            {u"description"_s, tagreport::textJson(description)},
            {u"manufacturer"_s, tagreport::textJson(manufacturer)},
            {u"vendor_id"_s, id(vendor)},
            {u"product_id"_s, id(product)}};
}

int stopSignal()
{
    return g_stopSignal;
}

void setSecretsFactory(std::function<std::unique_ptr<SecretBackend>()> factory)
{
    secretsFactory() = std::move(factory);
}

int run(const QStringList &arguments, QTextStream &out, QTextStream &err, QIODevice *device,
        QTextStream *in, bool terminal)
{
    Runner runner(out, err, device, in, terminal);
    return runner.run(arguments);
}

} // namespace cli

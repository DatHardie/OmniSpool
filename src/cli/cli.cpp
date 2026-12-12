#include "cli.h"

#include "core/bamburead.h"
#include "core/firmwareflasher.h"
#include "core/hardware.h"
#include "core/openspoolread.h"
#include "core/protocol.h"
#include "core/readeraction.h"
#include "core/readerconnection.h"
#include "core/sectorscan.h"
#include "core/taganalyzer.h"
#include "core/tagreport.h"
#include "core/tagreset.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QEventLoop>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSerialPortInfo>
#include <QTextStream>
#include <QTimer>

#include <functional>

using namespace Qt::StringLiterals;

namespace cli {

namespace {

// Longest one command may run
constexpr int FlowLimitMs = 30 * 60 * 1000;
// Greeting, its timeout and the subscription
constexpr int ConnectLimitMs = ReaderConnection::GreetingDelayMs
                               + 2 * ReaderConnection::GreetingTimeoutMs + 2000;

struct Outcome
{
    int exit = Ok;
    QString code; // empty on success
    QString message;
    bool logged = false; // message already on stderr
    QJsonObject result;
    QStringList lines; // text output
};

// Runs the event loop until done() or the limit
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

Outcome failure(int exit, const QString &code, const QString &message, bool logged = false)
{
    Outcome o;
    o.exit = exit;
    o.code = code;
    o.message = message;
    o.logged = logged;
    return o;
}

// Codes that point at the reader, not the tag
int exitFor(const QString &code)
{
    static const QStringList reader{u"connect_failed"_s, u"not_identified"_s,
                                    u"not_supported"_s, u"no_answer"_s, u"busy"_s};
    return reader.contains(code) ? ReaderProblem : Failed;
}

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

class Runner
{
    Q_DECLARE_TR_FUNCTIONS(Cli)

public:
    Runner(QTextStream &out, QTextStream &err, QIODevice *device)
        : m_out(out)
        , m_err(err)
        , m_device(device)
    {
        QObject::connect(&m_conn, &ReaderConnection::logMessage, [this](const QString &t) { log(t); });
    }

    int run(const QStringList &arguments);

private:
    struct Command
    {
        QString name;
        bool reader;
        Outcome (Runner::*handler)();
    };
    static const QList<Command> &commands();
    static QStringList optionNames();

    void log(const QString &text)
    {
        m_err << text << '\n';
        m_err.flush();
    }
    int finish(const QString &command, const Outcome &outcome);
    Outcome connectReader();
    QJsonObject send(const QString &description, const QJsonObject &command);
    Outcome readerError(const QJsonObject &response);
    Outcome notSupported(const QString &message);
    // error empty: the connection logged it
    Outcome flowFailure(const QString &code, const QString &message, const QString &error);

    Outcome version();
    Outcome capabilities();
    Outcome ports();
    Outcome info();
    Outcome tagInfo();
    Outcome tagAnalyse();
    Outcome tagScan();
    Outcome ntagDetails();
    Outcome openSpoolRead();
    Outcome bambuRead();
    Outcome bambuKeys();

    QTextStream &m_out;
    QTextStream &m_err;
    QIODevice *m_device;
    ReaderConnection m_conn;
    bool m_json = false;
    QString m_port;
    QString m_uid;
    bool m_save = true;
};

const QList<Runner::Command> &Runner::commands()
{
    // Names are part of the interface
    static const QList<Command> list{
        {u"version"_s, false, &Runner::version},
        {u"capabilities"_s, false, &Runner::capabilities},
        {u"ports"_s, false, &Runner::ports},
        {u"info"_s, true, &Runner::info},
        {u"tag info"_s, true, &Runner::tagInfo},
        {u"tag analyse"_s, true, &Runner::tagAnalyse},
        {u"tag scan"_s, true, &Runner::tagScan},
        {u"ntag details"_s, true, &Runner::ntagDetails},
        {u"openspool read"_s, true, &Runner::openSpoolRead},
        {u"bambu read"_s, true, &Runner::bambuRead},
        {u"bambu keys"_s, false, &Runner::bambuKeys},
    };
    return list;
}

QStringList Runner::optionNames()
{
    return {u"help"_s, u"port"_s, u"json"_s, u"timeout"_s, u"uid"_s, u"no-save"_s};
}

int Runner::run(const QStringList &arguments)
{
    m_json = arguments.contains(u"--json"_s);
    QCommandLineParser parser;
    parser.setApplicationDescription(tr("Command-line interface of OmniSpool. Commands:")
                                     + u"\n  "_s);
    const QCommandLineOption help({u"h"_s, u"help"_s}, tr("Show this help."));
    const QCommandLineOption port({u"p"_s, u"port"_s},
                                  tr("Serial port of the reader, e.g. /dev/ttyUSB0 or COM3."),
                                  tr("name"));
    const QCommandLineOption json(u"json"_s, tr("Print the result as one JSON object."));
    const QCommandLineOption timeout(u"timeout"_s,
                                     tr("Milliseconds to wait for each reader reply."), tr("ms"));
    const QCommandLineOption uid(u"uid"_s, tr("Tag UID in hex (bambu keys)."), tr("hex"));
    const QCommandLineOption noSave(u"no-save"_s, tr("Do not save the dump (bambu read)."));
    parser.addOptions({help, port, json, timeout, uid, noSave});
    parser.addPositionalArgument(u"command"_s, tr("One of the commands above."));
    QStringList names;
    for (const Command &c : commands())
        names << c.name;
    parser.setApplicationDescription(parser.applicationDescription() + names.join(u"\n  "_s));

    if (!parser.parse(arguments)) {
        const bool unknown = !parser.unknownOptionNames().isEmpty();
        return finish({}, failure(Usage, unknown ? u"unknown_option"_s : u"invalid_argument"_s,
                                  parser.errorText()));
    }
    if (parser.isSet(help)) {
        m_out << parser.helpText();
        m_out.flush();
        return Ok;
    }
    m_port = parser.value(port);
    m_uid = parser.value(uid);
    m_save = !parser.isSet(noSave);
    if (parser.isSet(timeout)) {
        bool ok = false;
        const int ms = parser.value(timeout).toInt(&ok);
        if (!ok || ms <= 0)
            return finish({}, failure(Usage, u"invalid_argument"_s,
                                      tr("Invalid timeout: %1").arg(parser.value(timeout))));
        m_conn.setTimeout(ms);
    }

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
    if (words.size() > used)
        return finish(command->name, failure(Usage, u"invalid_argument"_s,
                                             tr("Unexpected argument: %1").arg(words.at(used))));
    if (command->reader) {
        const Outcome connected = connectReader();
        if (!connected.code.isEmpty())
            return finish(command->name, connected);
    }
    const Outcome outcome = (this->*command->handler)();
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

Outcome Runner::connectReader()
{
    if (m_device) {
        m_conn.attachDevice(m_device);
        m_conn.scheduleGreeting();
    } else {
        if (m_port.isEmpty())
            return failure(Usage, u"missing_argument"_s,
                           tr("This command needs --port; \"ports\" lists the serial ports."));
        QString error;
        if (!m_conn.openSerial(m_port, &error))
            return failure(ReaderProblem, u"connect_failed"_s,
                           tr("Could not open %1: %2").arg(m_port, error));
    }
    // Identified and the subscription answered
    if (!waitUntil([this] { return m_conn.readerInfo().isValid() && !m_conn.isBusy(); },
                   ConnectLimitMs))
        return failure(ReaderProblem, u"not_identified"_s, ReaderConnection::notIdentifiedMessage());
    return {};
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

Outcome Runner::readerError(const QJsonObject &response)
{
    if (response.isEmpty())
        return failure(ReaderProblem, u"no_answer"_s, tr("The reader did not answer."), true);
    const QString code = ReaderConnection::errorCode(response);
    return failure(exitFor(code), code.isEmpty() ? u"failed"_s : code,
                   response.value(proto::str(SP_KEY_ERROR)).toString(), true);
}

Outcome Runner::flowFailure(const QString &code, const QString &message, const QString &error)
{
    QString text = message;
    if (text.isEmpty() && code == u"no_answer"_s)
        text = tr("The reader did not answer.");
    return failure(exitFor(code), code, text, error.isEmpty());
}

Outcome Runner::notSupported(const QString &message)
{
    return failure(ReaderProblem, u"not_supported"_s, message);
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
    for (const Command &c : commands())
        names << c.name;
    const QJsonObject exits{{u"ok"_s, Ok},
                            {u"failed"_s, Failed},
                            {u"usage"_s, Usage},
                            {u"refused"_s, Refused},
                            {u"reader"_s, ReaderProblem}};
    Outcome o;
    o.result = {{u"cli"_s, Level},
                {u"commands"_s, QJsonArray::fromStringList(names)},
                {u"options"_s, QJsonArray::fromStringList(optionNames())},
                {u"questions"_s, QJsonArray()},
                {u"exit_codes"_s, exits}};
    o.lines << u"cli: %1"_s.arg(Level) << u"commands: %1"_s.arg(names.join(u", "_s))
            << u"options: %1"_s.arg(optionNames().join(u", "_s));
    return o;
}

Outcome Runner::ports()
{
    QJsonArray list;
    Outcome o;
    for (const QSerialPortInfo &p : QSerialPortInfo::availablePorts()) {
        const auto id = [](bool has, quint16 v) {
            return has ? QJsonValue(u"%1"_s.arg(v, 4, 16, QLatin1Char('0')).toUpper())
                       : QJsonValue(QJsonValue::Null);
        };
        list.append(QJsonObject{{u"name"_s, p.portName()},
                                {u"location"_s, p.systemLocation()},
                                {u"description"_s, p.description()},
                                {u"manufacturer"_s, p.manufacturer()},
                                {u"vendor_id"_s, id(p.hasVendorIdentifier(), p.vendorIdentifier())},
                                {u"product_id"_s, id(p.hasProductIdentifier(), p.productIdentifier())}});
        o.lines << u"%1\t%2"_s.arg(p.systemLocation(), p.description());
    }
    if (list.isEmpty())
        o.lines << tr("No serial ports found.");
    o.result = {{u"ports"_s, list}};
    return o;
}

Outcome Runner::info()
{
    const ReaderInfo info = m_conn.readerInfo();
    Outcome o;
    o.result = {{u"reader"_s, tagreport::readerJson(info)}};
    o.lines << tr("Reader %1, firmware v%2, protocol %3, %4")
                   .arg(info.device())
                   .arg(info.firmware())
                   .arg(info.protocol())
                   .arg(info.mcu());
    const QString mcu = hw::mcuForDevice(info.mcu());
    if (!mcu.isEmpty()) {
        const FirmwareFlasher::Firmware shipped = FirmwareFlasher::bundledFirmware(mcu);
        const bool newer = shipped.fw > info.firmware();
        o.result.insert(u"update"_s, QJsonObject{{u"mcu_id"_s, mcu},
                                                 {u"shipped_firmware"_s, shipped.fw},
                                                 {u"available"_s, newer}});
        if (newer)
            o.lines << tr("Firmware update available: the reader runs v%1, this program ships v%2.")
                           .arg(info.firmware())
                           .arg(shipped.fw);
    }
    return o;
}

Outcome Runner::tagInfo()
{
    if (!m_conn.readerInfo().supports(proto::str(SP_CMD_SELECT)))
        return notSupported(tr("The reader firmware cannot identify tags yet; "
                               "firmware 12 and newer can."));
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
    if (!m_conn.readerInfo().supports(proto::str(SP_CMD_SELECT)))
        return notSupported(tr("The reader firmware cannot identify tags yet; "
                               "firmware 12 and newer can."));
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
        return failure(ReaderProblem, u"busy"_s, startError);
    log(tr("Analysing tag (reads with the known keys, writes nothing) ..."));
    waitUntil([&] { return done; }, FlowLimitMs);
    if (!ok)
        return failure(Failed, u"failed"_s, error);
    const taganalysis::Report &report = analyzer.report();
    Outcome o;
    o.result = tagreport::analysisJson(report);
    o.lines = taganalysis::describe(report, {tagreset::summary(tagreset::plan(report))});
    return o;
}

Outcome Runner::tagScan()
{
    if (!m_conn.readerInfo().supports(proto::str(SP_CMD_SCAN)))
        return notSupported(tr("The reader firmware cannot scan sectors; please flash the "
                               "current firmware."));
    SectorScan flow(&m_conn);
    QObject::connect(&flow, &SectorScan::logMessage, [this](const QString &t) { log(t); });
    bool done = false;
    bool ok = false;
    QObject::connect(&flow, &SectorScan::finished, [&](bool success) {
        ok = success;
        done = true;
    });
    if (!flow.start())
        return failure(ReaderProblem, u"busy"_s, {}, true);
    waitUntil([&] { return done; }, FlowLimitMs);
    const SectorScan::Result &r = flow.result();
    if (!ok)
        return flowFailure(r.code, r.message, {});
    Outcome o;
    o.result = tagreport::scanJson(r.response);
    o.lines = tagreport::scanLines(r.response);
    return o;
}

Outcome Runner::ntagDetails()
{
    const QJsonObject r = send(tr("NTAG details"),
                               {{proto::str(SP_KEY_CMD), proto::str(SP_CMD_NTAG_READ)}});
    const ntag::TagInfo tag = ntag::fromResponse(r);
    if (!tag.isValid()) {
        if (r.value(proto::str(SP_KEY_STATUS)).toString() == proto::str(SP_ST_NTAG))
            return failure(Failed, u"unexpected_reply"_s,
                           tr("Unexpected answer from the reader (NTAG data)."));
        return readerError(r);
    }
    Outcome o;
    o.result = tagreport::ntagJson(tag);
    o.lines = tagreport::ntagLines(tag);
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
        return failure(ReaderProblem, u"busy"_s, {}, true);
    waitUntil([&] { return done; }, FlowLimitMs);
    const OpenSpoolRead::Result &r = flow.result();
    if (!ok)
        return flowFailure(r.code, r.message, error);
    Outcome o;
    QJsonObject tag;
    if (r.identity.isValid())
        tag = tagreport::identityJson(r.identity);
    else
        tag = {{u"uid"_s, r.ntag.uid}, {u"type"_s, r.ntag.type}};
    QJsonValue protection(QJsonValue::Null);
    if (r.ntag.isValid())
        protection = r.ntag.isReadOnly() ? u"lock"_s
                     : r.ntag.isPasswordProtected() ? u"password"_s : u"none"_s;
    else if (r.protectionKnown)
        protection = r.protection == mfc::Protection::Lock       ? u"lock"_s
                     : r.protection == mfc::Protection::Password ? u"password"_s
                                                                 : u"none"_s;
    const QJsonObject data = tagreport::openSpoolJson(r.data);
    o.result = {{u"tag"_s, tag}, {u"protection"_s, protection}, {u"data"_s, data}};
    o.lines = keyLines(data);
    return o;
}

Outcome Runner::bambuRead()
{
    BambuDumpStore store;
    store.load();
    BambuRead flow(&m_conn, &store);
    QObject::connect(&flow, &BambuRead::logMessage, [this](const QString &t) { log(t); });
    bool done = false;
    bool ok = false;
    QString error;
    QObject::connect(&flow, &BambuRead::finished, [&](bool success, const QString &text) {
        ok = success;
        error = text;
        done = true;
    });
    if (!flow.start(m_save))
        return failure(ReaderProblem, u"busy"_s, {}, true);
    waitUntil([&] { return done; }, FlowLimitMs);
    const BambuRead::Result &r = flow.result();
    if (!ok)
        return flowFailure(r.code, r.message, error);
    static const QStringList storedNames{u"not_saved"_s, u"saved"_s, u"already_stored"_s,
                                         u"differs"_s, u"save_failed"_s};
    const QJsonObject dump = tagreport::bambuJson(r.dump);
    Outcome o;
    o.result = {{u"dump"_s, dump},
                {u"stored"_s, storedNames.value(int(r.stored))},
                {u"path"_s, r.path}};
    o.lines = keyLines(dump);
    o.lines << u"stored: %1"_s.arg(storedNames.value(int(r.stored)));
    if (!r.path.isEmpty())
        o.lines << u"path: %1"_s.arg(r.path);
    return o;
}

Outcome Runner::bambuKeys()
{
    static const QRegularExpression hexUid(u"^([0-9A-Fa-f]{2}){4,10}$"_s);
    const QString uid = QString(m_uid).remove(u':').remove(u' ').toUpper();
    if (!hexUid.match(uid).hasMatch())
        return failure(Usage, u"invalid_argument"_s, tr("Invalid UID: enter 8 to 20 hex digits."));
    QStringList keys;
    for (const QByteArray &k : BambuDump::deriveKeysA(QByteArray::fromHex(uid.toLatin1())))
        keys << QString::fromLatin1(k.toHex().toUpper());
    Outcome o;
    o.result = {{u"uid"_s, uid}, {u"keys_a"_s, QJsonArray::fromStringList(keys)}};
    o.lines = tagreport::bambuKeyLines(uid, keys);
    return o;
}

} // namespace

int run(const QStringList &arguments, QTextStream &out, QTextStream &err, QIODevice *device)
{
    Runner runner(out, err, device);
    return runner.run(arguments);
}

} // namespace cli

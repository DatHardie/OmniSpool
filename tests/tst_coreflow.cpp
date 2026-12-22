#include "core/corebridge.h"
#include "core/mfc.h"
#include "core/ntag.h"
#include "fakeclassic.h"
#include "fakentag.h"

#include <OmniSpoolCore.h>

#include <QJsonDocument>
#include <QMessageAuthenticationCode>
#include <QTest>

#include <algorithm>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <vector>

using namespace Qt::StringLiterals;

namespace {

using Lines = std::vector<std::string>;
using Do = osc::FlowNext::Kind;
using JobDo = osc::JobNext::Kind;
using Protection = osc::TagProtection;

const char KeepTag[] = "log: Keep the tag on the reader until writing is done; removing it while a sector is written "
                       "can make that sector unusable for good.";

osc::Bytes hex(const char *text)
{
    osc::Bytes b;
    if (!osc::fromHex(text, &b))
        qFatal("bad test hex: %s", text);
    return b;
}

osc::Bytes hmac(const osc::Bytes &key, const osc::Bytes &message)
{
    return corebridge::toBytes(QMessageAuthenticationCode::hash(
        corebridge::toQByteArray(message), corebridge::toQByteArray(key), QCryptographicHash::Sha256));
}

osc::Bytes message(const char *type = "PLA")
{
    osc::openspool::Data d;
    d.type = type;
    d.brand = "Generic";
    d.colorHex = "FF00AA";
    d.minTemp = 190;
    d.maxTemp = 230;
    return osc::openspool::toNdefMessage(d);
}

osc::Text raw(const char *text)
{
    return osc::Text("", "%1").arg(text);
}

osc::Reply reply(const char *status, const char *code = "", const char *text = "")
{
    QJsonObject o{{u"status"_s, QString::fromUtf8(status)}};
    if (*code)
        o.insert(u"code"_s, QString::fromUtf8(code));
    if (*text)
        o.insert(u"message"_s, QString::fromUtf8(text));
    return corebridge::toReply(o);
}

// Password list of a device
class Names : public osc::PasswordNames
{
public:
    bool contains(const std::string &name) const override { return secrets.count(name) > 0 && !unsaved.count(name); }
    std::string forUid(const std::string &uid) const override { return get(saved, uid); }
    void setForUid(const std::string &uid, const std::string &name) override
    {
        saved[uid] = name;
        pending.erase(uid);
    }
    std::string pendingForUid(const std::string &uid) const override { return get(pending, uid); }
    void setPendingForUid(const std::string &uid, const std::string &name) override { pending[uid] = name; }
    void clearUid(const std::string &uid) override
    {
        saved.erase(uid);
        pending.erase(uid);
    }

    std::map<std::string, std::pair<osc::Bytes, osc::Bytes>> secrets{
        {"one", {hex("01020304"), hex("0506")}}, {"two", {hex("11223344"), hex("5566")}}};
    std::set<std::string> unsaved; // typed in, not in the list
    std::map<std::string, std::string> saved;
    std::map<std::string, std::string> pending;

private:
    static std::string get(const std::map<std::string, std::string> &map, const std::string &uid)
    {
        const auto it = map.find(uid);
        return it == map.end() ? std::string() : it->second;
    }
};

// Runs the flows like a device without Qt
class Device
{
public:
    using Handler = std::function<QJsonObject(const QJsonObject &)>;

    explicit Device(Handler tag) : m_tag(std::move(tag)) {}
    template <typename Fake>
    explicit Device(Fake *fake) : m_tag([fake](const QJsonObject &o) { return fake->handle(o); }) {}

    osc::taganalysis::Report analyze()
    {
        using A = osc::Analyzer::Next::Kind;
        osc::Analyzer a({hmac, corebridge::parseJsonObject, nullptr, nullptr, [] { return true; }});
        osc::Analyzer::Next n = a.start({});
        while (n.kind == A::Send || n.kind == A::Passwords) {
            if (n.kind == A::Send) {
                n = a.reply(corebridge::toReply(m_tag(corebridge::toQJsonObject(n.command))));
                continue;
            }
            std::vector<osc::Bytes> saved;
            for (const auto &s : names.secrets)
                saved.push_back(s.second.first + s.second.second);
            n = a.passwords(saved);
        }
        return a.report();
    }

    osc::mfcndef::Outcome run(const osc::mfcndef::Request &request)
    {
        osc::JobNext n = job.start(request);
        for (;;) {
            show(n.log);
            if (n.kind != JobDo::Send)
                break;
            lines.push_back("step: " + n.step.render());
            lines.push_back(command(n.command));
            n = failAt >= 0 && commands++ == failAt ? broken(&job) : job.reply(answer(n.command));
        }
        if (n.kind == JobDo::Failed)
            lines.push_back("job " + n.code + ": " + n.error.render());
        const osc::mfcndef::Outcome out = job.outcome();
        // Late replies change nothing
        const osc::JobNext late = job.reply(::reply("ok"));
        if (late.kind != JobDo::Failed || !late.code.empty() || job.outcome().ok != out.ok)
            lines.push_back("job still runs");
        return out;
    }

    osc::FlowNext read(osc::openspool::ReadFlow *reader)
    {
        return drive(reader, reader->start());
    }

    // Gate and flow; false: request refused
    bool write(osc::openspool::WriteRequest request)
    {
        osc::Text error;
        if (!flow.start(std::move(request), &error)) {
            lines.push_back("invalid: " + error.render());
            return false;
        }
        const std::vector<osc::Text> reasons = flow.check(analyze());
        if (afterCheck)
            afterCheck();
        end = drive(&flow, reasons.empty() ? flow.cleared() : flow.refused(osc::gate::Refused, reasons.front()));
        protection = flow.protection();
        const osc::FlowNext late = flow.reply(::reply("ok"));
        if (late.kind != Do::Failed || !late.code.empty())
            lines.push_back("flow still runs");
        return true;
    }

    Names names;
    osc::openspool::WriteFlow flow{&names}; // used again and again
    osc::mfcndef::Job job;
    std::string silent; // command without an answer
    Lines lines;
    bool yes = true;            // answer to questions
    int failAt = -1;            // job command without good answer
    std::function<osc::JobNext(osc::mfcndef::Job *)> broken;
    std::function<void()> afterCheck;
    osc::FlowNext end;
    Protection protection = Protection::Keep;
    int commands = 0;

private:
    osc::Reply answer(const osc::JsonObject &command) { return corebridge::toReply(m_tag(corebridge::toQJsonObject(command))); }

    void show(const std::vector<osc::Text> &log)
    {
        for (const osc::Text &text : log)
            lines.push_back("log: " + text.render());
    }

    static std::string command(const osc::JsonObject &c)
    {
        std::string out = "> " + osc::stringAt(c, "cmd");
        for (const char *key : {"block", "count", "page"}) {
            if (osc::jsonValue(c, key).kind == osc::JsonValue::Kind::Number)
                out += std::string(" ") + key + " " + osc::jsonValue(c, key).text;
        }
        for (const char *key : {"uid", "key", "pwd", "newpwd", "pack"}) {
            if (const std::string v = osc::stringAt(c, key); !v.empty())
                out += std::string(" ") + key + " " + v;
        }
        if (osc::jsonValue(c, "keyb").text == "true")
            out += " keyb";
        if (const std::string d = osc::stringAt(c, "data"); !d.empty())
            out += " data " + std::to_string(d.size() / 2);
        return out;
    }

    static osc::FlowNext missing(osc::openspool::WriteFlow *flow) { return flow->notFetched(raw("Password unknown.")); }
    static osc::FlowNext missing(osc::openspool::ReadFlow *) { return {}; }
    static osc::FlowNext got(osc::openspool::WriteFlow *flow, const std::pair<osc::Bytes, osc::Bytes> &s)
    {
        return flow->fetched(s.first, s.second);
    }
    static osc::FlowNext got(osc::openspool::ReadFlow *, const std::pair<osc::Bytes, osc::Bytes> &) { return {}; }
    static osc::FlowNext answered(osc::openspool::WriteFlow *flow, bool yes) { return flow->answered(yes); }
    static osc::FlowNext answered(osc::openspool::ReadFlow *, bool) { return {}; }

    template <typename Flow>
    osc::FlowNext drive(Flow *flow, osc::FlowNext n)
    {
        for (;;) {
            show(n.log);
            switch (n.kind) {
            case Do::Send:
                lines.push_back(command(n.command));
                show(n.logStarted);
                n = !silent.empty() && osc::stringAt(n.command, "cmd") == silent ? flow->noAnswer()
                                                                                 : flow->reply(answer(n.command));
                break;
            case Do::Ask:
                lines.push_back("ask " + n.question.id);
                n = answered(flow, yes);
                break;
            case Do::Fetch: {
                lines.push_back("fetch " + n.password);
                const auto it = names.secrets.find(n.password);
                n = it == names.secrets.end() ? missing(flow) : got(flow, it->second);
                break;
            }
            case Do::Run:
                show(n.logStarted);
                n = flow->ended(run(flow->request()));
                break;
            case Do::Finished:
                lines.push_back("finished: " + n.message.render());
                return n;
            case Do::Failed:
                lines.push_back("failed " + n.code + ": " + n.message.render());
                return n;
            }
        }
    }

    Handler m_tag;
};

// Compares line by line, for readable failures
void compare(const Lines &actual, const Lines &expected)
{
    for (size_t i = 0; i < std::min(actual.size(), expected.size()); ++i)
        QCOMPARE(QString::fromStdString(actual[i]), QString::fromStdString(expected[i]));
    QCOMPARE(actual.size(), expected.size());
}

bool contains(const Lines &lines, const std::string &line)
{
    return std::find(lines.begin(), lines.end(), line) != lines.end();
}

int count(const Lines &lines, const std::string &start)
{
    return int(std::count_if(lines.begin(), lines.end(), [&start](const std::string &l) { return l.rfind(start, 0) == 0; }));
}

osc::mfcndef::Request request(osc::mfcndef::Kind kind, int blocks = 64)
{
    osc::mfcndef::Request r;
    r.kind = kind;
    r.uid = "3A1C6DAE";
    r.tagBlocks = blocks;
    if (kind == osc::mfcndef::Kind::Write)
        r.message = message();
    return r;
}

// Changes the directory, keeps its checksum right
void setMad(FakeClassic *tag, int at, const QByteArray &bytes)
{
    tag->memory.replace(16 + at, bytes.size(), bytes);
    tag->memory[16] = char(osc::mfc::madCrc(corebridge::toBytes(tag->memory.mid(17, 31))));
}

const char KeyOne[] = "010203040506";
const char KeyTwo[] = "112233445566";

} // namespace

#define COMPARE_LINES(actual, ...) \
    do { \
        compare(actual, Lines __VA_ARGS__); \
        if (QTest::currentTestFailed()) \
            return; \
    } while (false)

class TestCoreFlow : public QObject
{
    Q_OBJECT

private slots:
    void ndefBlank();
    void ndefPassword();
    void ndefProtect();
    void ndefKeep();
    void ndefLock();
    void ndefLockStops();
    void ndefPartlyFormatted();
    void ndefRepairs();
    void ndefProtectionMixed();
    void ndefKeepsMad();
    void ndefInvalid();
    void ndefRefuses_data();
    void ndefRefuses();
    void ndefReaderErrors_data();
    void ndefReaderErrors();
    void ndefOutOfOrder();
    void readTags();
    void readFails_data();
    void readFails();
    void readOutOfOrder();
    void writeNtag();
    void writeNtagPassword();
    void writeNtagLock();
    void writeNtagFails_data();
    void writeNtagFails();
    void removeNtagPassword();
    void writeClassic();
    void writeClassicPassword();
    void writeClassicLock();
    void writeClassicFails();
    void writeWrongTag();
    void writeTagChanged();
    void writeOutOfOrder();
};

void TestCoreFlow::ndefBlank()
{
    FakeClassic tag(64);
    Device d(&tag);
    osc::mfcndef::Outcome o = d.run(request(osc::mfcndef::Kind::Write));
    QVERIFY(o.ok && o.protectionKnown && o.protection == osc::mfc::Protection::None);
    QVERIFY(o.code.empty() && o.error.isEmpty() && o.keptMad.empty() && !o.lockIncomplete);
    COMPARE_LINES(d.lines, {
        "step: Read the application directory (MAD)",
        "> mfcread block 1 count 2 uid 3A1C6DAE key A0A1A2A3A4A5",
        "log: No MAD found, checking for a blank tag.",
        "step: Sectors 0–15: check whether the tag is blank",
        "> mfcread block 0 count 64 uid 3A1C6DAE key FFFFFFFFFFFF",
        "log: Blank tag, formatting it for NDEF.",
        "step: Sectors 1–15: write",
        "> mfcwrite block 4 uid 3A1C6DAE key FFFFFFFFFFFF data 960",
        "step: Sector 0: write",
        "> mfcwrite block 1 uid 3A1C6DAE key FFFFFFFFFFFF data 48",
    });
    // And back
    d.lines.clear();
    o = d.run(request(osc::mfcndef::Kind::Read));
    QVERIFY(o.ok && o.protectionKnown && o.protection == osc::mfc::Protection::None);
    QCOMPARE(o.message, message());
    COMPARE_LINES(d.lines, {
        "step: Read the application directory (MAD)",
        "> mfcread block 1 count 2 uid 3A1C6DAE key A0A1A2A3A4A5",
        "step: Sectors 1–15: read the NDEF data",
        "> mfcread block 4 count 60 uid 3A1C6DAE key D3F7D3F7D3F7",
    });
    // 4K: second directory, several ranges
    FakeClassic big(256);
    Device b(&big);
    QVERIFY(b.run(request(osc::mfcndef::Kind::Write, 256)).ok);
    b.lines.clear();
    o = b.run(request(osc::mfcndef::Kind::Read, 256));
    QVERIFY(o.ok);
    QCOMPARE(o.message, message());
    QCOMPARE(b.lines[2], std::string("step: Read the second application directory (MAD2)"));
    QCOMPARE(b.lines[3], std::string("> mfcread block 64 count 3 uid 3A1C6DAE key A0A1A2A3A4A5"));
    QVERIFY(count(b.lines, "> mfcread") > 4);
    // Without uid the reader refuses writing
    osc::mfcndef::Request noUid = request(osc::mfcndef::Kind::Read);
    noUid.uid.clear();
    d.lines.clear();
    QVERIFY(d.run(noUid).ok);
    QCOMPARE(d.lines[1], std::string("> mfcread block 1 count 2 key A0A1A2A3A4A5"));
}

void TestCoreFlow::ndefPassword()
{
    FakeClassic tag(64);
    Device d(&tag);
    osc::mfcndef::Request r = request(osc::mfcndef::Kind::Write);
    r.protection = osc::mfc::Protection::Password;
    r.newKeyB = hex(KeyOne);
    osc::mfcndef::Outcome o = d.run(r);
    QVERIFY(o.ok && o.protection == osc::mfc::Protection::Password);
    for (int s = 0; s < 16; ++s)
        QCOMPARE(tag.keyB(s), QByteArray::fromHex(KeyOne));
    QVERIFY(d.run(request(osc::mfcndef::Kind::Read)).protection == osc::mfc::Protection::Password);
    // Unknown password: nothing sent
    d.lines.clear();
    const QByteArray before = tag.memory;
    r.newKeyB = hex(KeyTwo);
    o = d.run(r);
    QVERIFY(!o.ok);
    QCOMPARE(o.code, std::string("password_needed"));
    QCOMPARE(tag.memory, before);
    COMPARE_LINES(d.lines, {
        "step: Read the application directory (MAD)",
        "> mfcread block 1 count 2 uid 3A1C6DAE key A0A1A2A3A4A5",
        "step: Read the access bits",
        "> mfcread block 7 count 1 uid 3A1C6DAE key D3F7D3F7D3F7",
        "step: Find key B: try key 1 of 2",
        "> mfcread block 7 count 1 uid 3A1C6DAE key FFFFFFFFFFFF keyb",
        "step: Find key B: try key 2 of 2",
        "> mfcread block 7 count 1 uid 3A1C6DAE key 112233445566 keyb",
        "job password_needed: The tag is protected with a password that is not known. Enter the tag password.",
    });
    // Known: changed to the new one
    r.keyBCandidates = {hex("0102"), hex(KeyTwo), hex(KeyTwo), hex(KeyOne)};
    d.lines.clear();
    o = d.run(r);
    QVERIFY(o.ok);
    QVERIFY(contains(d.lines, "step: Find key B: try key 3 of 3"));
    for (int s = 0; s < 16; ++s)
        QCOMPARE(tag.keyB(s), QByteArray::fromHex(KeyTwo));
}

void TestCoreFlow::ndefProtect()
{
    FakeClassic tag(64);
    Device d(&tag);
    d.run(request(osc::mfcndef::Kind::Write));
    osc::mfcndef::Request r = request(osc::mfcndef::Kind::Protect);
    r.protection = osc::mfc::Protection::Password;
    r.newKeyB = hex(KeyOne);
    d.lines.clear();
    osc::mfcndef::Outcome o = d.run(r);
    QVERIFY(o.ok && o.protectionKnown && o.protection == osc::mfc::Protection::Password);
    QVERIFY(contains(d.lines, "log: Key B found."));
    QCOMPARE(tag.keyB(9), QByteArray::fromHex(KeyOne));
    o = d.run(request(osc::mfcndef::Kind::Read));
    QCOMPARE(o.message, message());
    // Back to no password
    r.protection = osc::mfc::Protection::None;
    r.newKeyB.clear();
    r.keyBCandidates = {hex(KeyOne)};
    o = d.run(r);
    QVERIFY(o.ok && o.protection == osc::mfc::Protection::None);
    QCOMPARE(tag.keyB(9), mfc::transportKey());
    // Blank tag: nothing to protect
    FakeClassic blank(64);
    Device b(&blank);
    o = b.run(r);
    QCOMPARE(o.code, std::string("no_data"));
    QCOMPARE(b.lines.back(), std::string("job no_data: The tag is not NDEF formatted (the MAD key was not accepted)."));
}

void TestCoreFlow::ndefKeep()
{
    FakeClassic tag(64);
    Device d(&tag);
    osc::mfcndef::Request r = request(osc::mfcndef::Kind::Write);
    r.protection = osc::mfc::Protection::Password;
    r.newKeyB = hex(KeyOne);
    d.run(r);
    // The password stays, new data
    r = request(osc::mfcndef::Kind::Write);
    r.keepProtection = true;
    r.message = message("PETG");
    r.keyBCandidates = {hex(KeyOne)};
    osc::mfcndef::Outcome o = d.run(r);
    QVERIFY(o.ok && o.protectionKnown && o.protection == osc::mfc::Protection::Password);
    QCOMPARE(tag.keyB(1), QByteArray::fromHex(KeyOne));
    QCOMPARE(d.run(request(osc::mfcndef::Kind::Read)).message, message("PETG"));
    // No password: the tag stays open
    FakeClassic open(64);
    Device e(&open);
    e.run(request(osc::mfcndef::Kind::Write));
    r.protection = osc::mfc::Protection::Lock;
    o = e.run(r);
    QVERIFY(o.ok && o.protection == osc::mfc::Protection::None);
    QCOMPARE(open.keyB(1), mfc::transportKey());
    QVERIFY(!contains(e.lines, "step: Sectors 1–15: lock"));
}

void TestCoreFlow::ndefLock()
{
    FakeClassic tag(64);
    Device d(&tag);
    osc::mfcndef::Request r = request(osc::mfcndef::Kind::Write);
    r.protection = osc::mfc::Protection::Lock;
    osc::mfcndef::Outcome o = d.run(r);
    QVERIFY(o.ok && o.protection == osc::mfc::Protection::Lock && !o.lockIncomplete);
    // Data first, then one trailer per sector
    QCOMPARE(count(d.lines, "> mfcwrite"), 2 + 16);
    QVERIFY(contains(d.lines, "step: Sector 1: lock"));
    QVERIFY(contains(d.lines, "> mfcwrite block 7 uid 3A1C6DAE key FFFFFFFFFFFF keyb data 16"));
    const osc::mfcndef::Outcome read = d.run(request(osc::mfcndef::Kind::Read));
    QVERIFY(read.protection == osc::mfc::Protection::Lock);
    QCOMPARE(read.message, message());
    // Refused from now on
    const QByteArray before = tag.memory;
    o = d.run(request(osc::mfcndef::Kind::Write));
    QCOMPARE(o.code, std::string("not_possible"));
    QCOMPARE(o.error.render(), std::string("The tag is locked (read-only) for good."));
    QCOMPARE(tag.memory, before);
}

void TestCoreFlow::ndefLockStops()
{
    // The tag goes away while locking
    FakeClassic tag(64);
    tag.sectorsLeft = 16 + 3;
    Device d(&tag);
    osc::mfcndef::Request r = request(osc::mfcndef::Kind::Write);
    r.protection = osc::mfc::Protection::Lock;
    osc::mfcndef::Outcome o = d.run(r);
    QVERIFY(!o.ok && o.lockIncomplete);
    QCOMPARE(o.code, std::string("write_failed"));
    const std::string text = o.error.render();
    QVERIFY2(text.rfind("The data is written completely, but locking stopped at sector ", 0) == 0, text.c_str());
    QVERIFY(text.find("Sectors locked before it stay locked for good") != std::string::npos);
    // No answer while locking
    FakeClassic silent(64);
    Device s(&silent);
    s.failAt = 5;
    s.broken = [](osc::mfcndef::Job *job) { return job->noAnswer(); };
    o = s.run(r);
    QVERIFY(o.lockIncomplete);
    QVERIFY(o.error.render().find(": The reader did not answer. Sectors") != std::string::npos);
    // Or the command is not accepted
    FakeClassic busy(64);
    Device b(&busy);
    b.failAt = 5;
    b.broken = [](osc::mfcndef::Job *job) { return job->notSent(); };
    o = b.run(r);
    QVERIFY(o.lockIncomplete);
    QCOMPARE(o.code, std::string("write_failed"));
    // A sector refuses the key while locking
    FakeClassic refusing(64);
    Device f(&refusing);
    f.failAt = 5;
    f.broken = [](osc::mfcndef::Job *job) {
        return job->reply(corebridge::toReply({{u"status"_s, u"error"_s}, {u"code"_s, u"auth_failed"_s}, {u"block"_s, 11}}));
    };
    o = f.run(r);
    QVERIFY(o.lockIncomplete);
    QVERIFY(o.error.render().find(": The sector does not accept the key. Sectors") != std::string::npos);
}

void TestCoreFlow::ndefPartlyFormatted()
{
    // Writing stopped before the directory
    FakeClassic tag(64);
    tag.sectorsLeft = 4;
    Device d(&tag);
    osc::mfcndef::Request r = request(osc::mfcndef::Kind::Write);
    r.protection = osc::mfc::Protection::Password;
    r.newKeyB = hex(KeyOne);
    osc::mfcndef::Outcome o = d.run(r);
    QVERIFY(!o.ok && !o.lockIncomplete);
    QCOMPARE(o.code, std::string("write_failed"));
    tag.sectorsLeft = -1;
    // Another password does not fit the written sectors
    r.newKeyB = hex(KeyTwo);
    QCOMPARE(d.run(r).code, std::string("password_needed"));
    r.keyBCandidates = {hex(KeyOne)};
    d.lines.clear();
    o = d.run(r);
    QVERIFY(o.ok);
    QVERIFY(contains(d.lines, "log: The tag is only partly formatted; writing it completely."));
    QVERIFY(contains(d.lines, "step: Sector 1: check the format"));
    QVERIFY(contains(d.lines, "step: Sector 5: check whether the tag is blank"));
    for (int s = 0; s < 16; ++s)
        QCOMPARE(tag.keyB(s), QByteArray::fromHex(KeyTwo));
    QCOMPARE(d.run(request(osc::mfcndef::Kind::Read)).message, message());
}

// Stopped anywhere, a second run repairs the tag
void TestCoreFlow::ndefRepairs()
{
    for (const int blocks : {64, 256}) {
        for (int stop = 1; stop < mfc::sectorCount(blocks); ++stop) {
            FakeClassic tag(blocks);
            Device d(&tag);
            osc::mfcndef::Request r = request(osc::mfcndef::Kind::Write, blocks);
            r.protection = osc::mfc::Protection::Password;
            r.newKeyB = hex(KeyOne);
            tag.sectorsLeft = stop;
            QCOMPARE(d.run(r).code, std::string("write_failed"));
            tag.sectorsLeft = -1;
            d.lines.clear();
            const osc::mfcndef::Outcome o = d.run(r);
            QVERIFY2(o.ok, qPrintable(u"%1 blocks, stop %2: "_s.arg(blocks).arg(stop) + corebridge::toQString(o.error)));
            QVERIFY(o.keptMad.empty());
            for (int s = 0; s < mfc::sectorCount(blocks); ++s)
                QCOMPARE(tag.keyB(s), QByteArray::fromHex(KeyOne));
            QCOMPARE(d.run(request(osc::mfcndef::Kind::Read, blocks)).message, message());
            // A formatted tag, half changed
            tag.sectorsLeft = stop;
            r.newKeyB = hex(KeyTwo);
            r.keyBCandidates = {hex(KeyOne)};
            QCOMPARE(d.run(r).code, std::string("write_failed"));
            tag.sectorsLeft = -1;
            QVERIFY(d.run(r).ok);
            for (int s = 0; s < mfc::sectorCount(blocks); ++s)
                QCOMPARE(tag.keyB(s), QByteArray::fromHex(KeyTwo));
        }
    }
    // The key changes from sector to sector
    FakeClassic tag(64);
    Device d(&tag);
    osc::mfcndef::Request r = request(osc::mfcndef::Kind::Write);
    r.protection = osc::mfc::Protection::Password;
    r.newKeyB = hex(KeyOne);
    QVERIFY(d.run(r).ok);
    for (int s = 0; s < 16; s += 2)
        tag.setTrailer(s, tag.keyA(s), tag.access(s), 0x40, QByteArray::fromHex(KeyTwo));
    r.keyBCandidates = {hex(KeyTwo)};
    const osc::mfcndef::Outcome o = d.run(r);
    QVERIFY(o.ok);
    for (int s = 0; s < 16; ++s)
        QCOMPARE(tag.keyB(s), QByteArray::fromHex(KeyOne));
}

// Sectors of one tag may differ
void TestCoreFlow::ndefProtectionMixed()
{
    FakeClassic tag(256);
    Device d(&tag);
    osc::mfcndef::Request r = request(osc::mfcndef::Kind::Write, 256);
    r.protection = osc::mfc::Protection::Password;
    r.newKeyB = hex(KeyOne);
    QVERIFY(d.run(r).ok);
    const QByteArray open = mfc::accessBytes({0, 0, 0, 3});
    tag.setTrailer(39, tag.keyA(39), open, 0x40, tag.keyB(39));
    osc::mfcndef::Outcome o = d.run(request(osc::mfcndef::Kind::Read, 256));
    QVERIFY(o.ok && o.protectionKnown);
    QVERIFY(o.protection == osc::mfc::Protection::Password);
    // Unknown bits in the first sector only
    tag.setTrailer(1, tag.keyA(1), mfc::accessBytes({0, 4, 0, 3}), 0x40, tag.keyB(1));
    o = d.run(request(osc::mfcndef::Kind::Read, 256));
    QVERIFY(o.ok && !o.protectionKnown);
}

void TestCoreFlow::ndefKeepsMad()
{
    // Another tool set key B of sector 0
    FakeClassic tag(64);
    Device d(&tag);
    d.run(request(osc::mfcndef::Kind::Write));
    tag.setTrailer(0, tag.keyA(0), tag.access(0), 0xC1, QByteArray::fromHex("A5A4A3A2A1A0"));
    osc::mfcndef::Request r = request(osc::mfcndef::Kind::Write);
    r.message = message("PETG");
    d.lines.clear();
    osc::mfcndef::Outcome o = d.run(r);
    QVERIFY(o.ok);
    QCOMPARE(o.keptMad, std::vector<int>{0});
    QVERIFY(contains(d.lines, "log: MAD sector 0 is already correct; it keeps its keys and access bits (its key B is not "
                              "known)."));
    QCOMPARE(count(d.lines, "> mfcwrite block 1 "), 0);
    // Locking leaves it alone as well
    r.protection = osc::mfc::Protection::Lock;
    o = d.run(r);
    QVERIFY(o.ok);
    QCOMPARE(o.keptMad, std::vector<int>{0});
    QCOMPARE(count(d.lines, "> mfcwrite block 3 "), 0);
    QCOMPARE(tag.keyB(0), QByteArray::fromHex("A5A4A3A2A1A0"));
    // 4K: the second directory
    FakeClassic big(256);
    Device b(&big);
    b.run(request(osc::mfcndef::Kind::Write, 256));
    big.setTrailer(16, big.keyA(16), big.access(16), 0xC1, QByteArray::fromHex("A5A4A3A2A1A0"));
    o = b.run(request(osc::mfcndef::Kind::Write, 256));
    QVERIFY(o.ok);
    QCOMPARE(o.keptMad, std::vector<int>{16});
    QCOMPARE(big.keyB(16), QByteArray::fromHex("A5A4A3A2A1A0"));
    // It would have to change
    FakeClassic info(64);
    Device i(&info);
    i.run(request(osc::mfcndef::Kind::Write));
    info.setTrailer(0, info.keyA(0), info.access(0), 0xC1, QByteArray::fromHex("A5A4A3A2A1A0"));
    setMad(&info, 1, QByteArray::fromHex("02"));
    const QByteArray before = info.memory;
    o = i.run(request(osc::mfcndef::Kind::Write));
    QCOMPARE(o.code, std::string("not_possible"));
    QCOMPARE(o.error.render(), std::string("MAD sector 0 needs a change, but its key B is not known."));
    QCOMPARE(info.memory, before);
}

void TestCoreFlow::ndefInvalid()
{
    osc::mfcndef::Job job;
    osc::mfcndef::Request r = request(osc::mfcndef::Kind::Read, 20);
    osc::JobNext n = job.start(r);
    QVERIFY(n.kind == JobDo::Failed);
    QCOMPARE(n.error.render(), std::string("NDEF needs a MIFARE Classic 1K or 4K tag."));
    r = request(osc::mfcndef::Kind::Write);
    r.message = osc::Bytes(800, 'x');
    n = job.start(r);
    QVERIFY(n.kind == JobDo::Failed && !n.error.isEmpty());
    // Checked for the real protection, not for Lock
    r.message = message();
    r.newKeyB = "abc";
    r.protection = osc::mfc::Protection::Password;
    QVERIFY(job.start(r).kind == JobDo::Failed);
    r.protection = osc::mfc::Protection::Lock;
    QVERIFY(job.start(r).kind == JobDo::Send);
    r.protection = osc::mfc::Protection::Password;
    r.keepProtection = true;
    QVERIFY(job.start(r).kind == JobDo::Send);
    r = request(osc::mfcndef::Kind::Protect);
    r.protection = osc::mfc::Protection::Password;
    r.newKeyB = "abc";
    n = job.start(r);
    QCOMPARE(n.error.render(), std::string("Key B must have 6 bytes."));
}

void TestCoreFlow::ndefRefuses_data()
{
    QTest::addColumn<int>("kind");
    QTest::addColumn<int>("change");
    QTest::addColumn<QString>("code");
    QTest::addColumn<QString>("text");
    const int read = int(osc::mfcndef::Kind::Read), write = int(osc::mfcndef::Kind::Write);
    QTest::newRow("read blank") << read << 0 << u"no_data"_s
                                << u"The tag is not NDEF formatted (the MAD key was not accepted)."_s;
    QTest::newRow("read empty") << read << 1 << u"no_data"_s << u"No NDEF message on the tag."_s;
    QTest::newRow("read bad directory") << read << 2 << u"invalid_data"_s << u"MAD: checksum wrong."_s;
    QTest::newRow("write bad directory") << write << 2 << u"not_possible"_s << u"MAD: checksum wrong."_s;
    QTest::newRow("read odd sector") << read << 3 << u"auth_failed"_s << u"Sector 5 does not accept the NDEF key."_s;
    QTest::newRow("write odd sector") << write << 3 << u"password_needed"_s
                                      << u"The tag is protected with a password that is not known. Enter the tag password."_s;
    QTest::newRow("write foreign blank") << write << 4 << u"not_possible"_s
                                         << u"The tag is neither blank nor NDEF formatted: sector 5 does not accept the transport key."_s;
    QTest::newRow("write odd access") << write << 5 << u"not_possible"_s
                                      << u"Sector 5 is not in transport configuration; OmniSpool cannot format it."_s;
    QTest::newRow("write odd NDEF access") << write << 6 << u"not_possible"_s
                                           << u"The access bits of the NDEF sectors do not allow writing with key B."_s;
    QTest::newRow("write no key") << write << 7 << u"not_possible"_s
                                  << u"The tag is neither blank nor NDEF formatted: sector 0 does not accept the transport key."_s;
    QTest::newRow("write other application")
        << write << 8 << u"not_possible"_s
        << u"The MAD lists other applications. OmniSpool does not overwrite them."_s;
    QTest::newRow("write other layout")
        << write << 9 << u"not_possible"_s
        << u"The tag uses a different NDEF sector layout. OmniSpool needs every sector for NDEF."_s;
    QTest::newRow("write one locked sector") << write << 10 << u"not_possible"_s
                                             << u"The access bits of the NDEF sectors do not allow writing with key B."_s;
    QTest::newRow("write no directory, locked sector") << write << 11 << u"not_possible"_s
                                                       << u"The tag is locked (read-only) for good."_s;
    QTest::newRow("write no directory, odd access")
        << write << 12 << u"not_possible"_s
        << u"The tag is neither blank nor NDEF formatted: sector 5 does not accept the transport key."_s;
}

void TestCoreFlow::ndefRefuses()
{
    QFETCH(int, kind);
    QFETCH(int, change);
    QFETCH(QString, code);
    QFETCH(QString, text);
    const QByteArray foreign = QByteArray::fromHex("A5A4A3A2A1A0");
    FakeClassic tag(64);
    Device d(&tag);
    if (change != 0 && change != 4 && change != 5 && change != 7 && change < 11)
        d.run(request(osc::mfcndef::Kind::Write));
    switch (change) {
    case 1:
        tag.memory.replace(4 * 16, 16, QByteArray(16, 0));
        break;
    case 2:
        tag.memory[20] = char(tag.memory[20] ^ 1);
        break;
    case 3:
    case 4:
        tag.setTrailer(5, foreign, tag.access(5), 0x69, foreign);
        break;
    case 5:
        tag.setTrailer(5, tag.keyA(5), QByteArray::fromHex("787788"), 0x69, tag.keyB(5));
        break;
    case 6:
        tag.setTrailer(1, tag.keyA(1), QByteArray::fromHex("FF0780"), 0x40, tag.keyB(1));
        break;
    case 7:
        tag.setTrailer(0, foreign, tag.access(0), 0x69, foreign);
        break;
    case 8:
        setMad(&tag, 2 + 2 * 4, QByteArray::fromHex("0148"));
        break;
    case 9:
        setMad(&tag, 2 + 2 * 14, QByteArray::fromHex("0000"));
        break;
    case 10:
        tag.setTrailer(5, tag.keyA(5), mfc::accessBytes({2, 2, 2, 6}), 0x40, tag.keyB(5));
        break;
    case 11:
        tag.setTrailer(5, mfc::ndefKeyA(), mfc::accessBytes({2, 2, 2, 6}), 0x40, tag.keyB(5));
        break;
    case 12:
        tag.setTrailer(5, mfc::ndefKeyA(), tag.access(5), 0x40, tag.keyB(5));
        break;
    }
    const QByteArray before = tag.memory;
    d.lines.clear();
    const osc::mfcndef::Outcome o = d.run(request(osc::mfcndef::Kind(kind)));
    QVERIFY(!o.ok && o.message.empty());
    QCOMPARE(QString::fromStdString(o.error.render()), text);
    QCOMPARE(QString::fromStdString(o.code), code);
    QCOMPARE(tag.memory, before); // never a write
    QCOMPARE(count(d.lines, "> mfcwrite"), 0);
    QVERIFY(!contains(d.lines, "step: Sector 0: check the format"));
}

void TestCoreFlow::ndefReaderErrors_data()
{
    QTest::addColumn<int>("at");
    QTest::addColumn<bool>("ndef");
    QTest::addColumn<int>("how"); // see ndefReaderErrors()
    QTest::addColumn<QString>("code");
    QTest::addColumn<QString>("text");
    const QString silent = u"The reader did not answer."_s, busy = u"The reader did not accept the command."_s;
    QTest::newRow("directory") << 0 << false << 0 << u"no_tag"_s << u"No tag on the reader."_s;
    QTest::newRow("directory, no code") << 0 << false << 1 << u"failed"_s << u"Odd %1"_s;
    QTest::newRow("directory, silent") << 0 << false << 2 << u"no_answer"_s << silent;
    QTest::newRow("blank check") << 1 << false << 0 << u"no_tag"_s << u"No tag on the reader."_s;
    QTest::newRow("blank check, busy") << 1 << false << 3 << u"busy"_s << busy;
    QTest::newRow("write") << 2 << false << 0 << u"write_failed"_s << u"No tag on the reader."_s;
    QTest::newRow("write, silent") << 2 << false << 2 << u"write_failed"_s << silent;
    QTest::newRow("write, busy") << 2 << false << 3 << u"write_failed"_s << busy;
    QTest::newRow("access bits") << 1 << true << 0 << u"no_tag"_s << u"No tag on the reader."_s;
    QTest::newRow("access bits, key") << 1 << true << 4 << u"auth_failed"_s << u"The NDEF sectors do not accept the NDEF key A."_s;
    QTest::newRow("key B") << 2 << true << 0 << u"no_tag"_s << u"No tag on the reader."_s;
    QTest::newRow("key B, silent") << 2 << true << 2 << u"no_answer"_s << silent;
}

void TestCoreFlow::ndefReaderErrors()
{
    QFETCH(int, at);
    QFETCH(bool, ndef);
    QFETCH(int, how);
    QFETCH(QString, code);
    QFETCH(QString, text);
    FakeClassic tag(64);
    Device d(&tag);
    if (ndef)
        d.run(request(osc::mfcndef::Kind::Write));
    d.commands = 0;
    d.failAt = at;
    d.broken = [how](osc::mfcndef::Job *job) {
        switch (how) {
        case 0:
            return job->reply(reply("error", "no_tag"));
        case 1:
            return job->reply(reply("error", "", "Odd %1"));
        case 2:
            return job->noAnswer();
        case 3:
            return job->notSent();
        }
        return job->reply(reply("error", "auth_failed"));
    };
    const osc::mfcndef::Outcome o = d.run(request(osc::mfcndef::Kind::Write));
    QVERIFY(!o.ok && !o.lockIncomplete);
    QCOMPARE(QString::fromStdString(o.code), code);
    QCOMPARE(QString::fromStdString(o.error.render()), text);
}

void TestCoreFlow::ndefOutOfOrder()
{
    osc::mfcndef::Job job;
    QVERIFY(job.reply(reply("ok")).kind == JobDo::Failed);
    // After the end nothing counts any more
    job.start(request(osc::mfcndef::Kind::Write));
    job.reply(reply("error", "no_tag"));
    QVERIFY(job.reply(reply("ok")).kind == JobDo::Failed);
    QVERIFY(!job.outcome().ok);
    QCOMPARE(job.outcome().code, std::string("no_tag"));
    // An unexpected block is no written sector
    job.start(request(osc::mfcndef::Kind::Write));
    job.reply(reply("error", "auth_failed"));
    FakeClassic tag(64);
    osc::JobNext n = job.reply(corebridge::toReply(
        tag.handle({{u"cmd"_s, u"mfcread"_s}, {u"block"_s, 0}, {u"count"_s, 64}, {u"key"_s, u"FFFFFFFFFFFF"_s}})));
    QCOMPARE(osc::stringAt(n.command, "cmd"), std::string("mfcwrite"));
    QCOMPARE(n.quiet, std::vector<std::string>{"auth_failed"});
    n = job.reply(corebridge::toReply({{u"status"_s, u"error"_s}, {u"code"_s, u"auth_failed"_s}, {u"block"_s, 2}}));
    QCOMPARE(n.error.render(), std::string("The reader reported an unexpected block."));
    QCOMPARE(n.code, std::string("write_failed"));
}

void TestCoreFlow::readTags()
{
    FakeNtag ntag(u"NTAG215"_s);
    Device d(&ntag);
    QVERIFY(d.write({message(), Protection::Keep, {}, false}));
    osc::openspool::ReadFlow flow(corebridge::parseJsonObject);
    d.lines.clear();
    osc::FlowNext n = d.read(&flow);
    QVERIFY(n.kind == Do::Finished && n.code.empty());
    QCOMPARE(d.lines[0], std::string("> select"));
    QCOMPARE(d.lines[1], std::string("log: Checking the tag ... (place the tag on the reader)"));
    QCOMPARE(d.lines[3], std::string("> ntagread uid 04A1B2C3D4E5F6"));
    QCOMPARE(d.lines[5], std::string("log: OpenSpool data read: Generic PLA, #FF00AA, 190-230 °C."));
    QCOMPARE(flow.result().data.type, std::string("PLA"));
    QCOMPARE(flow.result().data.maxTemp, 230);
    QCOMPARE(flow.result().message, message());
    QCOMPARE(flow.result().identity.uid, std::string("04A1B2C3D4E5F6"));
    QCOMPARE(flow.result().ntag.type, std::string("NTAG215"));
    QVERIFY(!flow.result().protectionKnown);
    // MIFARE Classic, each protection
    const std::vector<std::pair<Protection, const char *>> cases{
        {Protection::None, "log: Protection: none."},
        {Protection::Password, "log: Protection: password (key B)."},
        {Protection::Lock, "log: Protection: locked (read-only)."}};
    for (const auto &c : cases) {
        FakeClassic classic(64);
        Device e(&classic);
        QVERIFY(e.write({message("PETG"), c.first, "one", false}));
        e.lines.clear();
        n = e.read(&flow);
        QVERIFY(n.kind == Do::Finished);
        QVERIFY(contains(e.lines, c.second));
        QVERIFY(flow.result().protectionKnown);
        QCOMPARE(int(flow.result().protection), int(c.first == Protection::None       ? osc::mfc::Protection::None
                                                    : c.first == Protection::Password ? osc::mfc::Protection::Password
                                                                                      : osc::mfc::Protection::Lock));
        QCOMPARE(flow.result().data.type, std::string("PETG"));
        QVERIFY(flow.result().ntag.uid.empty()); // nothing left of the last read
    }
}

void TestCoreFlow::readFails_data()
{
    QTest::addColumn<QString>("cmd");
    QTest::addColumn<QByteArray>("answer");
    QTest::addColumn<QString>("code");
    QTest::addColumn<QString>("text");
    QTest::addColumn<bool>("readerError");
    const QByteArray select = R"({"status":"ok","uid":"%1","sak":"%2","atqa":"0044","type":"%3"})";
    const auto tag = [&select](const char *uid, const char *sak, const char *type) {
        return QByteArray(select).replace("%1", uid).replace("%2", sak).replace("%3", type);
    };
    QTest::newRow("select") << u"select"_s << R"({"status":"error","code":"no_tag","message":"none %1"})"_ba << u"no_tag"_s
                            << u"none %1"_s << true;
    QTest::newRow("no code") << u"select"_s << R"({"status":"error"})"_ba << u"failed"_s << QString() << true;
    QTest::newRow("Mini") << u"select"_s << tag("3A1C6DAE", "09", "MIFARE_MINI") << u"wrong_tag"_s
                          << u"OmniSpool writes NDEF only on MIFARE Classic 1K and 4K."_s << false;
    QTest::newRow("DESFire") << u"select"_s << tag("04112233445566", "20", "MIFARE_DESFIRE") << u"wrong_tag"_s
                             << u"OpenSpool needs an NTAG21x or a MIFARE Classic 1K/4K tag."_s << false;
    QTest::newRow("no NTAG data") << u"ntagread"_s << R"({"status":"ok"})"_ba << u"unexpected_reply"_s
                                  << u"Unexpected answer from the reader (NTAG data)."_s << false;
    QTest::newRow("NTAG error") << u"ntagread"_s << R"({"status":"error","code":"read_failed","message":"bad"})"_ba
                                << u"read_failed"_s << u"bad"_s << true;
    QTest::newRow("empty") << u""_s << QByteArray() << u"no_data"_s
                           << u"No NDEF data on the tag (empty or not formatted)."_s << false;
}

void TestCoreFlow::readFails()
{
    QFETCH(QString, cmd);
    QFETCH(QByteArray, answer);
    QFETCH(QString, code);
    QFETCH(QString, text);
    QFETCH(bool, readerError);
    FakeNtag tag(u"NTAG215"_s);
    Device d([&](const QJsonObject &o) {
        return o.value(u"cmd"_s).toString() == cmd ? QJsonDocument::fromJson(answer).object() : tag.handle(o);
    });
    osc::openspool::ReadFlow flow(corebridge::parseJsonObject);
    const osc::FlowNext n = d.read(&flow);
    QVERIFY(n.kind == Do::Failed);
    QCOMPARE(QString::fromStdString(n.code), code);
    QCOMPARE(QString::fromStdString(n.message.render()), text);
    QCOMPARE(n.readerError, readerError);
}

void TestCoreFlow::readOutOfOrder()
{
    osc::openspool::ReadFlow flow(corebridge::parseJsonObject);
    osc::mfcndef::Outcome good;
    good.ok = true;
    good.message = message();
    const auto idle = [&flow, &good] {
        for (const osc::FlowNext &n : {flow.reply(reply("ok")), flow.notSent(), flow.noAnswer(), flow.ended(good),
                                       flow.notStarted(raw("x"))}) {
            if (n.kind != Do::Failed || !n.code.empty())
                return false;
        }
        return true;
    };
    QVERIFY(idle());
    flow.start();
    QVERIFY(flow.ended(good).code.empty()); // no job yet
    QCOMPARE(flow.notSent().code, std::string("busy"));
    QVERIFY(idle());
    flow.start();
    QCOMPARE(flow.noAnswer().code, std::string("no_answer"));
    QVERIFY(idle());
    // Job of the flow
    FakeClassic tag(64);
    flow.start();
    osc::FlowNext n = flow.reply(corebridge::toReply(tag.handle({{u"cmd"_s, u"select"_s}})));
    QVERIFY(n.kind == Do::Run);
    QCOMPARE(flow.request().uid, std::string("3A1C6DAE"));
    QCOMPARE(flow.request().tagBlocks, 64);
    QVERIFY(flow.request().kind == osc::mfcndef::Kind::Read);
    QVERIFY(flow.reply(reply("ok")).kind == Do::Failed); // no command is out
    n = flow.notStarted(raw("Busy %1"));
    QCOMPARE(n.code, std::string("busy"));
    QCOMPARE(n.message.render(), std::string("Busy %1"));
    // Job fails, or holds something else
    for (const bool ok : {false, true}) {
        flow.start();
        flow.reply(corebridge::toReply(tag.handle({{u"cmd"_s, u"select"_s}})));
        osc::mfcndef::Outcome o;
        o.ok = ok;
        o.code = "no_data";
        o.error = raw("Nothing");
        o.message = osc::ndef::encodeMessage({{osc::ndef::TnfMimeMedia, "text/plain", "x"}});
        n = flow.ended(o);
        QVERIFY(n.kind == Do::Failed);
        QCOMPARE(n.code, std::string(ok ? "invalid_data" : "no_data"));
        QVERIFY(!n.message.isEmpty() && !n.readerError);
        QVERIFY(idle());
    }
}

void TestCoreFlow::writeNtag()
{
    FakeNtag tag(u"NTAG215"_s);
    Device d(&tag);
    QVERIFY(d.write({message(), Protection::Keep, {}, false}));
    COMPARE_LINES(d.lines, {
        "> select",
        "log: Checking the tag ... (place the tag on the reader)",
        d.lines[2],
        "> ntagread",
        d.lines[4],
        "> ntagwrite page 4 uid 04A1B2C3D4E5F6 data " + std::to_string((message().size() + 3 + 3) / 4 * 4),
        KeepTag,
        "log: OpenSpool data written (" + std::to_string((message().size() + 3 + 3) / 4 * 4) + " bytes, UID 04A1B2C3D4E5F6).",
        "finished: OpenSpool data written (" + std::to_string((message().size() + 3 + 3) / 4 * 4) + " bytes, UID 04A1B2C3D4E5F6).",
    });
    QVERIFY(d.protection == Protection::None && d.end.code.empty());
    // Nothing to remove
    d.lines.clear();
    QVERIFY(d.write({message(), Protection::None, {}, false}));
    QVERIFY(d.end.kind == Do::Finished && d.protection == Protection::None);
    QCOMPARE(count(d.lines, "> ntagunprotect"), 0);
    // Locked after the check
    d.afterCheck = [&tag] { tag.lock = QByteArray::fromHex("0F00000000"); };
    const int writes = tag.writes;
    QVERIFY(d.write({message(), Protection::Keep, {}, false}));
    QCOMPARE(d.end.code, std::string("not_possible"));
    QVERIFY(d.end.resetHint);
    QCOMPARE(tag.writes, writes);
    // Not formatted yet: with the capability container
    FakeNtag raw(u"NTAG215"_s);
    raw.cc = QByteArray(4, 0);
    Device e(&raw);
    QVERIFY(e.write({message(), Protection::Keep, {}, false}));
    QCOMPARE(raw.cc, QByteArray::fromHex("E1103E00"));
    QVERIFY(contains(e.lines, "log: The tag is not NDEF formatted yet: writing the capability container (one-time "
                              "programmable) for the NTAG215."));
}

void TestCoreFlow::writeNtagPassword()
{
    FakeNtag tag(u"NTAG215"_s);
    Device d(&tag);
    QVERIFY(!d.write({message(), Protection::Password, {}, false}));
    COMPARE_LINES(d.lines, {"invalid: Choose or create a password first."});
    d.lines.clear();
    QVERIFY(d.write({message(), Protection::Password, "one", false}));
    QVERIFY(d.protection == Protection::Password);
    QCOMPARE(tag.pwd, QByteArray::fromHex("01020304"));
    QCOMPARE(tag.auth0, 2);
    QVERIFY(contains(d.lines, "> ntagprotect uid 04A1B2C3D4E5F6 newpwd 01020304 pack 0506"));
    QCOMPARE(d.lines.back(), std::string("finished: Tag protected with password \"one\" (saved)."));
    QCOMPARE(d.names.saved["04A1B2C3D4E5F6"], std::string("one"));
    // Kept, with the saved one
    d.lines.clear();
    QVERIFY(d.write({message("ABS"), Protection::Keep, {}, false}));
    QVERIFY(d.protection == Protection::Password);
    QVERIFY(contains(d.lines, "log: The tag is password-protected, using password \"one\"."));
    QVERIFY(count(d.lines, "> ntagwrite page 4 uid 04A1B2C3D4E5F6 pwd 01020304 data ") == 1);
    // Changed: old one writes, new one protects
    d.lines.clear();
    QVERIFY(d.write({message(), Protection::Password, "two", false}));
    QVERIFY(contains(d.lines, "> ntagprotect uid 04A1B2C3D4E5F6 pwd 01020304 newpwd 11223344 pack 5566"));
    QCOMPARE(d.names.saved["04A1B2C3D4E5F6"], std::string("two"));
    // Unknown tag: the chosen one is tried
    d.names.saved.clear();
    d.lines.clear();
    QVERIFY(d.write({message(), Protection::Keep, "two", false}));
    QVERIFY(d.end.kind == Do::Finished);
    d.lines.clear();
    QVERIFY(d.write({message(), Protection::Keep, {}, false}));
    QCOMPARE(d.lines.back(), std::string("failed password_needed: The tag is password-protected. Choose its password and try again."));
    d.lines.clear();
    QVERIFY(d.write({message(), Protection::Keep, "one", false}));
    QCOMPARE(d.lines.back(), std::string("failed password_needed: The password does not fit this tag; nothing written."));
    QVERIFY(!d.end.resetHint);
    // Removed
    d.lines.clear();
    QVERIFY(d.write({message(), Protection::None, "two", false}));
    QVERIFY(d.protection == Protection::None);
    QVERIFY(contains(d.lines, "> ntagunprotect uid 04A1B2C3D4E5F6 pwd 11223344"));
    QCOMPARE(tag.auth0, 0xFF);
    QVERIFY(d.names.saved.empty());
    // Not saved: digits must be written down
    d.names.unsaved = {"one"};
    d.names.saved["04A1B2C3D4E5F6"] = "two";
    QVERIFY(d.write({message(), Protection::Password, "one", false}));
    QCOMPARE(d.lines.back(),
             std::string("finished: Tag protected with password \"one\". It is not saved: write down all 12 digits."));
    QVERIFY(d.names.saved.empty());
    // New password not available: data is written
    FakeNtag other(u"NTAG215"_s);
    Device e(&other);
    QVERIFY(e.write({message(), Protection::Password, "gone", false}));
    QCOMPARE(e.lines.back(), std::string("failed protect_failed: The data is written, but the protection could not be "
                                         "changed: Password unknown."));
    QCOMPARE(other.writes, 1);
}

void TestCoreFlow::writeNtagLock()
{
    FakeNtag tag(u"NTAG215"_s);
    Device d(&tag);
    d.yes = false;
    QVERIFY(d.write({message(), Protection::Lock, {}, false}));
    COMPARE_LINES(d.lines, {"ask lock-permanent", "failed declined: Cancelled."});
    QCOMPARE(tag.writes, 0);
    // Accepted: written, then locked
    Device e([&tag](const QJsonObject &o) {
        return o.value(u"cmd"_s) == u"ntaglock"_s ? QJsonObject{{u"status"_s, u"ok"_s}} : tag.handle(o);
    });
    e.names.saved["04A1B2C3D4E5F6"] = "one";
    QVERIFY(e.write({message(), Protection::Lock, {}, false}));
    QVERIFY(contains(e.lines, "> ntaglock uid 04A1B2C3D4E5F6"));
    QCOMPARE(e.lines.back(), std::string("finished: Tag locked permanently."));
    QVERIFY(e.protection == Protection::Lock);
    QVERIFY(e.names.saved.empty());
    // The question itself
    osc::openspool::WriteFlow flow(&e.names);
    osc::Text error;
    osc::taganalysis::Report report = e.analyze();
    QVERIFY(flow.start({message(), Protection::Lock, {}, false}, &error));
    flow.check(report);
    osc::FlowNext n = flow.cleared();
    QVERIFY(n.kind == Do::Ask && n.question.kind == osc::Question::Kind::Warning);
    QCOMPARE(n.question.title.render(), std::string("Lock tag permanently"));
    const std::string text = "After writing, the tag is locked permanently and can never be changed again. Continue?";
    QCOMPARE(n.question.text.render(), text);
    report.block0Writable = 1;
    QVERIFY(flow.start({message(), Protection::Lock, {}, false}, &error));
    flow.check(report);
    QCOMPARE(flow.cleared().question.text.render(),
             text + "\n\nThis is a magic tag: block 0 with the UID stays writable even after locking, so the UID can "
                    "still be changed.");
}

void TestCoreFlow::writeNtagFails_data()
{
    QTest::addColumn<QString>("cmd");
    QTest::addColumn<QByteArray>("answer");
    QTest::addColumn<int>("protection");
    QTest::addColumn<QString>("code");
    QTest::addColumn<QString>("text");
    QTest::addColumn<bool>("resetHint");
    const auto error = [](const char *code, const char *text = "") {
        return QByteArray(R"({"status":"error","code":"%1","message":"%2"})").replace("%1", code).replace("%2", text);
    };
    const int keep = int(Protection::Keep), password = int(Protection::Password), lock = int(Protection::Lock);
    const QString partly = u"Writing failed. The tag may be partly written; write it again."_s;
    QTest::newRow("select") << u"select"_s << error("no_tag", "gone") << keep << u"no_tag"_s << u"gone"_s << false;
    QTest::newRow("no code") << u"select"_s << R"({"status":"error"})"_ba << keep << u"failed"_s << QString() << false;
    QTest::newRow("read") << u"ntagread"_s << error("read_failed", "bad") << keep << u"read_failed"_s << u"bad"_s << false;
    QTest::newRow("odd read") << u"ntagread"_s << R"({"status":"ok"})"_ba << keep << u"unexpected_reply"_s
                              << u"Unexpected answer from the reader (NTAG data)."_s << false;
    QTest::newRow("write") << u"ntagwrite"_s << error("tag_lost") << keep << u"write_failed"_s << partly << true;
    QTest::newRow("verify") << u"ntagwrite"_s << error("verify_failed") << keep << u"verify_failed"_s << partly << true;
    QTest::newRow("no tag") << u"ntagwrite"_s << error("no_tag") << keep << u"no_tag"_s << u"No tag on the reader."_s << false;
    QTest::newRow("other tag") << u"ntagwrite"_s << error("tag_mismatch") << keep << u"tag_mismatch"_s
                               << u"Another tag is on the reader."_s << false;
    QTest::newRow("protect") << u"ntagprotect"_s << error("no_tag") << password << u"protect_failed"_s
                             << u"The data is written, but the protection could not be changed: No tag on the reader."_s << true;
    QTest::newRow("lock") << u"ntaglock"_s << error("no_tag") << lock << u"protect_failed"_s
                          << u"The data is written, but the protection could not be changed: No tag on the reader."_s << true;
}

void TestCoreFlow::writeNtagFails()
{
    QFETCH(QString, cmd);
    QFETCH(QByteArray, answer);
    QFETCH(int, protection);
    QFETCH(QString, code);
    QFETCH(QString, text);
    QFETCH(bool, resetHint);
    FakeNtag tag(u"NTAG215"_s);
    bool checked = false;
    Device d([&](const QJsonObject &o) {
        return checked && o.value(u"cmd"_s).toString() == cmd ? QJsonDocument::fromJson(answer).object() : tag.handle(o);
    });
    d.afterCheck = [&checked] { checked = true; };
    QVERIFY(d.write({message(), Protection(protection), "one", false}));
    QVERIFY(d.end.kind == Do::Failed);
    QCOMPARE(QString::fromStdString(d.end.code), code);
    QCOMPARE(QString::fromStdString(d.end.message.render()), text);
    QCOMPARE(d.end.resetHint, resetHint);
    QVERIFY(d.names.saved.empty());
}

void TestCoreFlow::removeNtagPassword()
{
    FakeNtag tag(u"NTAG215"_s);
    Device d(&tag);
    const osc::openspool::WriteRequest remove{{}, Protection::Keep, {}, true};
    QVERIFY(d.write(remove));
    COMPARE_LINES(d.lines, {"failed not_protected: The tag has no password protection."});
    QVERIFY(d.write({message(), Protection::Password, "one", false}));
    const QByteArray data = tag.data;
    d.lines.clear();
    QVERIFY(d.write(remove));
    QCOMPARE(d.lines.back(), std::string("finished: Password protection removed from the tag."));
    QVERIFY(d.protection == Protection::None && d.names.saved.empty());
    QCOMPARE(tag.data, data);
    QCOMPARE(count(d.lines, "> ntagwrite"), 0);
    // Protection gone after the check
    QVERIFY(d.write({message(), Protection::Password, "one", false}));
    d.afterCheck = [&tag] { tag.auth0 = 0xFF; };
    d.lines.clear();
    QVERIFY(d.write(remove));
    QCOMPARE(d.lines.back(), std::string("failed not_protected: The tag has no password protection."));
    // Silent: perhaps half done
    tag.auth0 = 2;
    d.afterCheck = nullptr;
    d.names.saved["04A1B2C3D4E5F6"] = "one";
    d.silent = "ntagunprotect";
    QVERIFY(d.write(remove));
    QCOMPARE(d.lines.back(), std::string("failed write_failed: The reader did not answer."));
    QVERIFY(d.end.resetHint);
    d.silent = "ntagwrite";
    QVERIFY(d.write({message(), Protection::Keep, {}, false}));
    QCOMPARE(d.lines.back(), std::string("failed write_failed: Writing failed. The tag may be partly written; write it again."));
    // Wrong password, locked, lost
    const std::vector<std::tuple<const char *, const char *, bool>> cases{
        {"auth_failed", "password_needed", false}, {"locked", "locked", true}, {"tag_lost", "write_failed", true}};
    for (const auto &c : cases) {
        tag.auth0 = 2;
        d.afterCheck = nullptr;
        d.names.saved["04A1B2C3D4E5F6"] = "one";
        Device e([&](const QJsonObject &o) {
            return o.value(u"cmd"_s) == u"ntagunprotect"_s
                       ? QJsonObject{{u"status"_s, u"error"_s}, {u"code"_s, QString::fromUtf8(std::get<0>(c))}, {u"message"_s, u"why"_s}}
                       : tag.handle(o);
        });
        e.names = d.names;
        QVERIFY(e.write(remove));
        QCOMPARE(e.end.code, std::string(std::get<1>(c)));
        QCOMPARE(e.end.resetHint, std::get<2>(c));
        QCOMPARE(e.end.message.render(), std::string(std::get<2>(c) ? "why" : "The password does not fit this tag; nothing written."));
        QCOMPARE(e.names.saved["04A1B2C3D4E5F6"], std::string("one")); // still protected
    }
}

void TestCoreFlow::writeClassic()
{
    FakeClassic tag(64);
    Device d(&tag);
    d.names.saved["3A1C6DAE"] = "gone";
    d.names.secrets["gone"] = {hex("0A0B0C0D"), hex("0E0F")};
    QVERIFY(d.write({message(), Protection::None, {}, false}));
    QCOMPARE(d.lines[3], std::string("fetch gone"));
    QCOMPARE(d.lines[4], std::string(KeepTag));
    QCOMPARE(d.lines.back(), std::string("finished: OpenSpool data written to the MIFARE Classic tag (UID 3A1C6DAE)."));
    QVERIFY(d.protection == Protection::None);
    QVERIFY(d.names.saved.empty()); // no password any more
    // 7-byte UID: a note, not for removing
    const char note[] = "log: Note: this tag has a 7-byte UID. OpenSpool's firmware reads such MIFARE Classic tags only if "
                        "it is built with ESPHome 2026.10.0 or newer.";
    FakeClassic seven(64);
    seven.uid = u"04112233445566"_s;
    Device e(&seven);
    QVERIFY(e.write({message(), Protection::Password, "one", false}));
    QVERIFY(contains(e.lines, note));
    e.lines.clear();
    QVERIFY(e.write({{}, Protection::Keep, {}, true}));
    QVERIFY(e.end.kind == Do::Finished);
    QVERIFY(!contains(e.lines, note));
}

void TestCoreFlow::writeClassicPassword()
{
    FakeClassic tag(64);
    Device d(&tag);
    QVERIFY(d.write({message(), Protection::Password, "one", false}));
    QCOMPARE(d.lines.back(), std::string("finished: Tag protected with password \"one\" (saved)."));
    QVERIFY(d.protection == Protection::Password);
    QCOMPARE(tag.keyB(1), QByteArray::fromHex(KeyOne));
    QCOMPARE(d.names.saved["3A1C6DAE"], std::string("one"));
    QVERIFY(d.names.pending.empty());
    // Keeps the saved name
    QVERIFY(d.write({message("ABS"), Protection::Keep, {}, false}));
    QVERIFY(d.protection == Protection::Password);
    QCOMPARE(d.names.saved["3A1C6DAE"], std::string("one"));
    // A change that stops leaves both known
    d.afterCheck = [&tag] { tag.sectorsLeft = 5; };
    QVERIFY(d.write({message(), Protection::Password, "two", false}));
    QCOMPARE(d.end.code, std::string("write_failed"));
    QVERIFY(d.end.resetHint);
    QCOMPARE(d.names.saved["3A1C6DAE"], std::string("one"));
    QCOMPARE(d.names.pending["3A1C6DAE"], std::string("two"));
    tag.sectorsLeft = -1;
    d.afterCheck = nullptr;
    d.lines.clear();
    QVERIFY(d.write({message(), Protection::Keep, {}, false}));
    QCOMPARE(d.lines[3], std::string("fetch one"));
    QCOMPARE(d.lines[4], std::string("fetch two"));
    QVERIFY(d.end.kind == Do::Finished);
    // Removed
    d.lines.clear();
    QVERIFY(d.write({{}, Protection::Keep, {}, true}));
    QCOMPARE(d.lines.back(), std::string("finished: Password protection removed from the tag."));
    QVERIFY(d.names.saved.empty() && d.names.pending.empty());
    QCOMPARE(tag.keyB(1), mfc::transportKey());
    QCOMPARE(d.run(request(osc::mfcndef::Kind::Read)).message, message()); // data stays
    d.lines.clear();
    QVERIFY(d.write({{}, Protection::Keep, {}, true}));
    COMPARE_LINES(d.lines, {"failed not_protected: The tag has no password protection."});
    // Unknown name: nothing written
    const QByteArray before = tag.memory;
    QVERIFY(d.write({message(), Protection::Password, "gone", false}));
    QCOMPARE(d.lines.back(), std::string("failed password: Password unknown."));
    QCOMPARE(tag.memory, before);
    QVERIFY(d.names.pending.empty());
    // Not in the list: no name to remember
    d.names.unsaved = {"two"};
    d.afterCheck = [&tag] { tag.sectorsLeft = 5; };
    QVERIFY(d.write({message(), Protection::Password, "two", false}));
    QCOMPARE(d.end.code, std::string("write_failed"));
    QVERIFY(d.names.pending.empty());
}

void TestCoreFlow::writeClassicLock()
{
    FakeClassic tag(64);
    Device d(&tag);
    QVERIFY(d.write({message(), Protection::Lock, {}, false}));
    QVERIFY(d.protection == Protection::Lock);
    QCOMPARE(d.lines.back(), std::string("finished: Tag locked permanently."));
    // Own key B: the directory stays
    FakeClassic other(64);
    Device e(&other);
    e.run(request(osc::mfcndef::Kind::Write));
    other.setTrailer(0, other.keyA(0), other.access(0), 0xC1, QByteArray::fromHex("A5A4A3A2A1A0"));
    e.names.saved["3A1C6DAE"] = "one";
    QVERIFY(e.write({message(), Protection::Lock, {}, false}));
    QCOMPARE(e.lines.back(), std::string("finished: Data sectors locked permanently. The directory (MAD) is not locked: its key B is not known."));
    QVERIFY(e.names.saved.empty());
    // Stopped while locking: a reset cannot help
    FakeClassic third(64);
    Device f(&third);
    f.afterCheck = [&third] { third.sectorsLeft = 16 + 3; };
    QVERIFY(f.write({message(), Protection::Lock, {}, false}));
    QCOMPARE(f.end.code, std::string("lock_incomplete"));
    QVERIFY(!f.end.resetHint);
}

void TestCoreFlow::writeClassicFails()
{
    osc::Text error;
    FakeClassic tag(64);
    Device d(&tag);
    osc::openspool::WriteFlow flow(&d.names);
    const auto run = [&] {
        QVERIFY(flow.start({message(), Protection::Keep, {}, false}, &error));
        flow.check(d.analyze());
        flow.cleared();
        QVERIFY(flow.reply(corebridge::toReply(tag.handle({{u"cmd"_s, u"select"_s}}))).kind == Do::Run);
    };
    run();
    osc::FlowNext n = flow.notStarted(raw("Another %1"));
    QCOMPARE(n.code, std::string("busy"));
    QCOMPARE(n.message.render(), std::string("Another %1"));
    QVERIFY(!n.resetHint);
    // Silence is no reason for a reset
    for (const bool silent : {true, false}) {
        run();
        osc::mfcndef::Outcome o;
        o.code = silent ? "no_answer" : "read_failed";
        o.error = raw("Why");
        n = flow.ended(o);
        QVERIFY(n.kind == Do::Failed);
        QCOMPARE(n.code, o.code);
        QCOMPARE(n.message.render(), std::string("Why"));
        QCOMPARE(n.resetHint, !silent);
    }
}

void TestCoreFlow::writeWrongTag()
{
    // Refused by the check
    FakeClassic mini(20);
    Device d(&mini);
    QVERIFY(d.write({message(), Protection::Keep, {}, false}));
    COMPARE_LINES(d.lines, {"failed refused: OmniSpool writes NDEF only on MIFARE Classic 1K and 4K."});
    QCOMPARE(mini.writes, 0);
    // And by the flow, should the check fail
    osc::openspool::WriteFlow flow(&d.names);
    osc::Text error;
    FakeClassic tag(64);
    Device e(&tag);
    const std::vector<std::tuple<const char *, const char *, const char *>> cases{
        {"09", "MIFARE_MINI", "OmniSpool writes NDEF only on MIFARE Classic 1K and 4K."},
        {"20", "MIFARE_DESFIRE", "OpenSpool needs an NTAG21x or a MIFARE Classic 1K/4K tag."}};
    for (const auto &c : cases) {
        QVERIFY(flow.start({message(), Protection::Keep, {}, false}, &error));
        QVERIFY(flow.check(e.analyze()).empty());
        flow.cleared();
        const osc::FlowNext n = flow.reply(corebridge::toReply({{u"status"_s, u"ok"_s},
                                                                {u"uid"_s, u"3A1C6DAE"_s},
                                                                {u"sak"_s, QString::fromUtf8(std::get<0>(c))},
                                                                {u"type"_s, QString::fromUtf8(std::get<1>(c))}}));
        QCOMPARE(n.code, std::string("wrong_tag"));
        QCOMPARE(n.message.render(), std::string(std::get<2>(c)));
        QVERIFY(n.resetHint);
    }
}

void TestCoreFlow::writeTagChanged()
{
    const std::string changed = "failed tag_mismatch: The tag changed after the check; nothing written.";
    FakeClassic tag(64);
    Device d(&tag);
    d.afterCheck = [&tag] { tag.uid = u"11223344"_s; };
    QVERIFY(d.write({message(), Protection::Keep, {}, false}));
    QCOMPARE(d.lines.back(), changed);
    QCOMPARE(tag.writes, 0);
    // Between select and reading the NTAG
    FakeNtag ntag(u"NTAG215"_s);
    bool checked = false;
    Device e([&](const QJsonObject &o) {
        if (checked && o.value(u"cmd"_s) == u"ntagread"_s)
            ntag.uid = u"04FFFFFFFFFFFF"_s;
        return ntag.handle(o);
    });
    e.afterCheck = [&checked] { checked = true; };
    QVERIFY(e.write({message(), Protection::Keep, {}, false}));
    QCOMPARE(e.lines.back(), changed);
    QCOMPARE(ntag.writes, 0);
    // Lower case is the same tag
    FakeNtag same(u"NTAG215"_s);
    Device f([&](const QJsonObject &o) {
        QJsonObject r = same.handle(o);
        if (o.value(u"cmd"_s) == u"ntagread"_s)
            r[u"uid"_s] = same.uid = same.uid.toLower();
        return r;
    });
    QVERIFY(f.write({message(), Protection::Keep, {}, false}));
    QVERIFY(f.end.kind == Do::Finished);
}

void TestCoreFlow::writeOutOfOrder()
{
    FakeClassic tag(64);
    Device d(&tag);
    const osc::taganalysis::Report report = d.analyze();
    osc::openspool::WriteFlow flow(&d.names);
    osc::Text error;
    osc::mfcndef::Outcome good;
    good.ok = true;
    // Nothing may write or look like success
    const auto idle = [&](bool withCleared) {
        std::vector<osc::FlowNext> all{flow.answered(true), flow.reply(reply("ok")), flow.noAnswer(),
                                       flow.fetched(hex("01020304"), hex("0506")), flow.notFetched(raw("x")),
                                       flow.notStarted(raw("x")), flow.ended(good)};
        if (withCleared)
            all.push_back(flow.cleared());
        return std::all_of(all.begin(), all.end(), [](const osc::FlowNext &n) { return n.kind == Do::Failed && n.code.empty(); });
    };
    QVERIFY(idle(true));
    QVERIFY(flow.notSent().code.empty());
    QVERIFY(flow.check(report).empty()); // not started
    QVERIFY(flow.cleared().kind == Do::Failed);
    // Without a check, or with reasons against it
    QVERIFY(flow.start({message(), Protection::Keep, {}, false}, &error));
    QVERIFY(idle(true));
    QVERIFY(!flow.check({}).empty());
    QVERIFY(idle(true));
    QCOMPARE(flow.refused("no_tag", raw("None")).code, std::string("no_tag"));
    // Only the missing password is no refusal
    QVERIFY(flow.start({{}, Protection::Keep, {}, true}, &error));
    QVERIFY(!flow.check({}).empty());
    osc::FlowNext n = flow.refused(osc::gate::Refused, raw("None"));
    QCOMPARE(n.code, std::string("refused"));
    QCOMPARE(n.message.render(), std::string("None"));
    FakeNtag ntag(u"NTAG215"_s);
    QVERIFY(flow.start({{}, Protection::Password, {}, true}, &error)); // no name needed
    QCOMPARE(flow.check(Device(&ntag).analyze()).size(), size_t(1));
    QCOMPARE(flow.refused("no_tag", raw("None")).code, std::string("no_tag"));
    // The question comes first
    QVERIFY(flow.start({message(), Protection::Lock, {}, false}, &error));
    QVERIFY(flow.check(report).empty());
    QVERIFY(idle(false));
    QVERIFY(flow.cleared().kind == Do::Ask);
    QVERIFY(flow.reply(reply("ok")).kind == Do::Failed);
    QVERIFY(flow.cleared().kind == Do::Failed);
    n = flow.answered(true);
    QVERIFY(n.kind == Do::Send);
    QCOMPARE(n.description.render(), std::string("Identify tag"));
    QCOMPARE(flow.notSent().code, std::string("busy"));
    QVERIFY(idle(true));
    // Silence while selecting
    QVERIFY(flow.start({message(), Protection::Keep, {}, false}, &error));
    flow.check(report);
    flow.cleared();
    n = flow.noAnswer();
    QCOMPARE(n.code, std::string("no_answer"));
    QVERIFY(!n.resetHint);
}

QTEST_GUILESS_MAIN(TestCoreFlow)
#include "tst_coreflow.moc"

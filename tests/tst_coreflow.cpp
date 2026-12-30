#include "core/corebridge.h"
#include "core/mfc.h"
#include "core/ntag.h"
#include "core/openprinttag.h"
#include "fakeclassic.h"
#include "fakentag.h"
#include "fakereaderv.h"
#include "noisyreader.h"

#include <OmniSpoolCore.h>

#include <QHash>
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

const char KeepTag[] = "log: Keep the tag on the reader until writing is done. Removed too early, it can "
                       "become unusable for good.";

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

osc::openspool::Data data(const char *type = "PLA")
{
    osc::openspool::Data d;
    d.type = type;
    d.brand = "Generic";
    d.colorHex = "FF00AA";
    d.minTemp = 190;
    d.maxTemp = 230;
    return d;
}

osc::Bytes message(const char *type = "PLA")
{
    return osc::openspool::toNdefMessage(data(type));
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
    std::string forUid(const std::string &uid) const override { return closed ? std::string() : get(saved, uid); }
    void setForUid(const std::string &uid, const std::string &name) override
    {
        saved[uid] = name;
        pending.erase(uid);
    }
    std::vector<std::string> pendingForUid(const std::string &uid) const override
    {
        const auto it = pending.find(uid);
        return it == pending.end() ? std::vector<std::string>() : it->second;
    }
    bool addPendingForUid(const std::string &uid, const std::string &name) override
    {
        std::vector<std::string> &all = pending[uid];
        if (!full && std::find(all.begin(), all.end(), name) == all.end())
            all.push_back(name);
        return !full;
    }
    void clearUid(const std::string &uid) override
    {
        saved.erase(uid);
        pending.erase(uid);
    }

    std::map<std::string, std::pair<osc::Bytes, osc::Bytes>> secrets{
        {"one", {hex("01020304"), hex("0506")}}, {"two", {hex("11223344"), hex("5566")}}};
    std::set<std::string> unsaved; // typed in, not in the list
    std::map<std::string, std::string> saved;
    std::map<std::string, std::vector<std::string>> pending;
    bool full = false; // nothing more can be saved
    bool closed = false; // no microSD card

private:
    static std::string get(const std::map<std::string, std::string> &map, const std::string &uid)
    {
        const auto it = map.find(uid);
        return it == map.end() ? std::string() : it->second;
    }
};

// Original tag: derived keys A, unreadable keys B
osc::bambu::Dump original(const char *uid = "3A1C6DAE")
{
    osc::bambu::Dump d;
    d.uid = uid;
    const osc::Bytes id = hex(uid);
    d.data = id + char(id[0] ^ id[1] ^ id[2] ^ id[3]) + hex("0804000102030405060708");
    const std::vector<osc::Bytes> keys = osc::bambu::Dump::deriveKeysA(id, hmac);
    for (int b = 1; b < 64; ++b)
        d.data += b % 4 == 3 ? keys[size_t(b / 4)] + hex("87878769") + hex("B0B1B2B3B4B5") : osc::Bytes(16, char(b));
    return d;
}

// The host splits "bamburead" for the reader
QJsonObject readBambu(FakeClassic *tag)
{
    QStringList blocks;
    const std::vector<osc::Bytes> keys =
        osc::bambu::Dump::deriveKeysA(corebridge::toBytes(QByteArray::fromHex(tag->uid.toLatin1())), hmac);
    for (int s = 0; s < 16; ++s) {
        const QJsonObject r = tag->handle({{u"cmd"_s, u"mfcread"_s},
                                           {u"block"_s, s * 4},
                                           {u"count"_s, 4},
                                           {u"key"_s, corebridge::fromStd(osc::toHex(keys[size_t(s)]))}});
        const QString data = r.value(u"data"_s).toString();
        if (data.size() != 128)
            return {{u"status"_s, u"error"_s}, {u"code"_s, u"no_data"_s}, {u"message"_s, u"No Bambu tag"_s}};
        for (int i = 0; i < 4; ++i)
            blocks << data.mid(i * 32, 32);
    }
    return {{u"status"_s, u"ok"_s}, {u"uid"_s, tag->uid}, {u"blocks"_s, QJsonArray::fromStringList(blocks)}};
}

osc::ReaderInfo fullReader()
{
    osc::ReaderInfo info;
    info.valid = true;
    info.maxLine = 8192;
    info.readers = {{"MFRC522", "92", {"14a"}, {SP_RAW_CRC, SP_RAW_BITS, SP_RAW_NOCRC}, "spi"}};
    return info;
}

// Runs the flows like a device without Qt
class Device
{
public:
    using Handler = std::function<QJsonObject(const QJsonObject &)>;

    explicit Device(Handler tag) : m_tag(std::move(tag)) {}
    template <typename Fake>
    explicit Device(Fake *fake) : m_tag([fake](const QJsonObject &o) { return fake->handle(o); }) {}

    QJsonObject handle(const QJsonObject &command) const { return m_tag(command); }

    osc::taganalysis::Report analyze()
    {
        using A = osc::Analyzer::Next::Kind;
        osc::Analyzer a({hmac, corebridge::parseJsonObject, nullptr, [this](const std::string &) { return saved; },
                         [] { return true; }});
        osc::Analyzer::Next n = a.start({});
        while (n.kind == A::Send || n.kind == A::Passwords) {
            if (n.kind == A::Send) {
                n = a.reply(hosted ? answer(n.command) : sendWhole(n.command));
                continue;
            }
            std::vector<osc::Bytes> passwords;
            const auto add = [&passwords](const std::pair<osc::Bytes, osc::Bytes> &secret) {
                passwords.push_back(secret.first + secret.second);
            };
            if (!linkedOnly) {
                for (const auto &s : names.secrets)
                    add(s.second);
            } else {
                for (const std::string &name : names.namesForTag(a.report().identity.uid, chosen))
                    add(names.secrets.at(name));
            }
            n = a.passwords(passwords, linkedOnly);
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
            const bool quiet = !silent.empty() && osc::stringAt(n.command, "cmd") == silent;
            n = failAt >= 0 && commands++ == failAt ? broken(&job)
                : quiet                             ? job.noAnswer()
                                                    : job.reply(answer(n.command));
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

    template <typename Flow>
    osc::FlowNext read(Flow *reader)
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

    void clone(const osc::bambu::Dump &dump, osc::bambu::CloneFlow::OwnDump own = {})
    {
        osc::Text error;
        if (!cloner.start(dump, &error, std::move(own))) {
            lines.push_back("invalid: " + error.render());
            return;
        }
        const std::vector<osc::Text> reasons = cloner.check(analyze());
        if (afterCheck)
            afterCheck();
        end = drive(&cloner, reasons.empty() ? cloner.cleared() : cloner.refused(osc::gate::Refused, reasons.front()));
        const osc::FlowNext late = cloner.reply(::reply("ok"));
        if (late.kind != Do::Failed || !late.code.empty())
            lines.push_back("flow still runs");
    }
    void checkAms() { end = drive(&cloner, cloner.checkAms()); }

    bool write(osc::opt::Request request, const std::string &password = {})
    {
        osc::Text error;
        if (!openPrintTag.start(std::move(request), password, &error)) {
            lines.push_back("invalid: " + error.render());
            return false;
        }
        gated(&openPrintTag);
        return true;
    }
    void writeBlock(int number, const osc::Bytes &data)
    {
        block.start(number, data);
        gated(&block);
    }

    Names names;
    osc::bambu::Dump saved; // dump of the tag on the reader
    osc::ReaderInfo reader = fullReader();
    osc::Text blocked;
    osc::bambu::CloneFlow cloner{{[this] { return reader; }, [this] { return blocked; }, hmac}, &names};
    osc::openspool::WriteFlow flow{&names}; // used again and again
    osc::opt::WriteFlow openPrintTag{&opt::Spec::shipped().core(), &names};
    osc::type5::WriteFlow block;
    osc::mfcndef::Job job;
    std::string silent; // command without an answer
    std::string cut;    // from this command on nothing is sent
    Lines lines;
    bool yes = true;            // answer to questions
    int failAt = -1;            // job command without good answer
    bool splits = false;        // long commands, as for real readers
    bool hosted = false;        // all as app, CLI and display send it
    bool linkedOnly = false;    // analysis as in the app
    std::string chosen;         // likewise: one more to try
    std::string uid;            // for tests that link passwords
    std::function<osc::JobNext(osc::mfcndef::Job *)> broken;
    std::function<void()> afterCheck;
    osc::FlowNext end;
    osc::Question asked; // the last one
    Protection protection = Protection::Keep;
    int commands = 0;

    // Gate, flow, and a late reply
    template <typename Flow>
    void gated(Flow *f)
    {
        const std::vector<osc::Text> reasons = f->check(analyze());
        if (afterCheck)
            afterCheck();
        end = drive(f, reasons.empty() ? f->cleared() : f->refused(osc::gate::Refused, reasons.front()));
        const osc::FlowNext late = f->reply(::reply("ok"));
        if (late.kind != Do::Failed || !late.code.empty())
            lines.push_back("flow still runs");
    }

    osc::Reply answer(const osc::JsonObject &command)
    {
        if (hosted)
            return hostAnswer(command);
        if (!splits)
            return sendWhole(command);
        osc::ReaderInfo info = fullReader();
        info.maxLine = 300; // OmniSpool.ino
        osc::Splitter splitter(hmac);
        osc::Text error;
        if (splitter.plan(command, info, 0, &error) != osc::Splitter::Plan::Split)
            return sendWhole(splitter.command());
        osc::Splitter::Next n = splitter.first(0);
        while (n.send)
            n = splitter.reply(sendWhole(n.command), {}, 0);
        return n.reply;
    }

private:
    osc::Reply sendWhole(const osc::JsonObject &command) { return corebridge::toReply(m_tag(corebridge::toQJsonObject(command))); }
    // ReaderConnection and osd::Reader without the wire
    osc::Reply hostAnswer(const osc::JsonObject &command)
    {
        osc::Splitter splitter(hmac);
        osc::Repeat repeat;
        osc::Text error;
        const auto send = [&](const osc::JsonObject &one) {
            repeat.sent(one, reader.maxLine);
            m_nowMs += 50;
            osc::Reply r = sendWhole(one);
            if (repeat.wants(r))
                r = sendWhole(repeat.command());
            return repeat.counting(r);
        };
        const osc::Splitter::Plan plan = splitter.plan(command, reader, 0, &error);
        if (plan == osc::Splitter::Plan::Refused)
            return ::reply("error", "too_long");
        if (plan == osc::Splitter::Plan::Whole)
            return send(splitter.command());
        osc::Splitter::Next n = splitter.first(m_nowMs);
        while (n.send)
            n = splitter.reply(send(n.command), {}, m_nowMs);
        if (!n.error.isEmpty())
            osc::jsonInsert(&n.reply.message, "message", osc::jsonString(n.error.render()));
        return n.reply;
    }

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
        const std::string d = osc::stringAt(c, "data");
        if (osc::stringAt(c, "cmd") == "i15xfer")
            out += " " + d;
        else if (!d.empty())
            out += " data " + std::to_string(d.size() / 2);
        return out;
    }

    // Only for flows that ask for it
    template <typename Flow>
    static osc::FlowNext missing(Flow *) { return {}; }
    static osc::FlowNext missing(osc::openspool::WriteFlow *flow) { return flow->notFetched(raw("Password unknown.")); }
    static osc::FlowNext missing(osc::opt::WriteFlow *flow) { return flow->notFetched(raw("Password unknown.")); }
    static osc::FlowNext missing(osc::tagreset::Flow *flow) { return flow->notFetched(raw("Password unknown.")); }
    static osc::FlowNext got(osc::tagreset::Flow *flow, const std::pair<osc::Bytes, osc::Bytes> &s)
    {
        return flow->fetched(s.first, s.second);
    }
    template <typename Flow>
    static osc::FlowNext got(Flow *, const std::pair<osc::Bytes, osc::Bytes> &) { return {}; }
    static osc::FlowNext got(osc::openspool::WriteFlow *flow, const std::pair<osc::Bytes, osc::Bytes> &s)
    {
        return flow->fetched(s.first, s.second);
    }
    static osc::FlowNext got(osc::opt::WriteFlow *flow, const std::pair<osc::Bytes, osc::Bytes> &s)
    {
        return flow->fetched(s.first, s.second);
    }
    template <typename Flow>
    static osc::FlowNext answered(Flow *, bool) { return {}; }
    static osc::FlowNext answered(osc::openspool::WriteFlow *flow, bool yes) { return flow->answered(yes); }
    static osc::FlowNext answered(osc::bambu::CloneFlow *flow, bool yes) { return flow->answered(yes); }
    static osc::FlowNext answered(osc::opt::WriteFlow *flow, bool yes) { return flow->answered(yes); }
    static osc::FlowNext answered(osc::type5::WriteFlow *flow, bool yes) { return flow->answered(yes); }
    static osc::FlowNext answered(osc::tigertag::WriteFlow *flow, bool yes) { return flow->answered(yes); }
    static osc::FlowNext answered(osc::tagreset::Flow *flow, bool yes) { return flow->answered(yes); }
    template <typename Flow>
    osc::FlowNext runJob(Flow *flow) { return flow->ended(run(flow->request())); }
    osc::FlowNext runJob(osc::bambu::ReadFlow *) { return {}; }
    osc::FlowNext runJob(osc::ntag::ReadFlow *) { return {}; }
    osc::FlowNext runJob(osc::opt::WriteFlow *) { return {}; }
    osc::FlowNext runJob(osc::type5::WriteFlow *) { return {}; }
    osc::FlowNext runJob(osc::tigertag::WriteFlow *) { return {}; }
    osc::FlowNext runJob(osc::tagreset::Flow *flow)
    {
        osc::tagreset::Job erase;
        osc::JobNext n = erase.start(flow->plan());
        while (n.kind == JobDo::Send) {
            lines.push_back(command(n.command));
            n = erase.reply(answer(n.command));
        }
        return flow->ended(n.kind == JobDo::Finished, n.error, n.code);
    }
    osc::FlowNext runJob(osc::bambu::CloneFlow *flow)
    {
        osc::Sequence sequence;
        osc::JobNext n = sequence.start(flow->steps());
        while (n.kind == JobDo::Send) {
            lines.push_back(command(n.command));
            n = sequence.reply(answer(n.command));
        }
        return flow->ended(n.kind == JobDo::Finished, n.error, n.code, sequence.failedStep());
    }

    template <typename Flow>
    osc::FlowNext drive(Flow *flow, osc::FlowNext n)
    {
        bool gone = false;
        asked = {};
        for (;;) {
            show(n.log);
            switch (n.kind) {
            case Do::Send:
                gone = gone || (!cut.empty() && command(n.command).find(cut) != std::string::npos);
                if (gone) {
                    n = flow->notSent();
                    break;
                }
                lines.push_back(command(n.command));
                show(n.logStarted);
                n = !silent.empty() && osc::stringAt(n.command, "cmd") == silent ? flow->noAnswer()
                                                                                 : flow->reply(answer(n.command));
                break;
            case Do::Ask:
                asked = n.question;
                lines.push_back("ask " + n.question.id);
                // A yes is not enough for final steps
                if (osc::isFinal(n.question.id) && (n.question.checkText.isEmpty() || n.question.acceptText.isEmpty()))
                    lines.push_back("no tick: " + n.question.id);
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
                n = runJob(flow);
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
    long long m_nowMs = 0;
};

QJsonObject loginFailed(int block)
{
    return {{u"status"_s, u"error"_s}, {u"code"_s, u"auth_failed"_s}, {u"block"_s, block}};
}

QJsonObject readFailed(int block)
{
    return {{u"status"_s, u"error"_s}, {u"code"_s, u"read_failed"_s}, {u"block"_s, block}};
}

// Magic tag, also sealed like a UFUID one
Device::Handler magicTag(FakeClassic *tag)
{
    return [tag](const QJsonObject &o) {
        if (o.value(u"cmd"_s) == u"bamburead"_s)
            return readBambu(tag);
        const QString data = o.value(u"data"_s).toString();
        if (o.value(u"cmd"_s) == u"raw"_s && (data == u"E100"_s || data == u"85000000000000000000000000000008"_s)) {
            tag->gen1a = data == u"E100"_s;
            if (!tag->gen1a)
                tag->extraMagic.clear();
            return QJsonObject{{u"status"_s, u"ok"_s}, {u"data"_s, u"0A"_s}};
        }
        return tag->handle(o);
    };
}
Device magicDevice(FakeClassic *tag) { return Device(magicTag(tag)); }

// Takes block 0 once, then looks plain
Device::Handler fuidTag(FakeClassic *tag)
{
    tag->block0Writable = true;
    tag->extraMagic = QStringList{u"fuid"_s};
    return [tag, blank = tag->uid](const QJsonObject &o) {
        if (o.value(u"cmd"_s) == u"bamburead"_s)
            return readBambu(tag);
        const QJsonObject r = tag->handle(o);
        if (tag->uid != blank) {
            tag->block0Writable = false;
            tag->extraMagic.clear();
        }
        return r;
    };
}

// Gen 4 tag: its analysis needs no keys
osc::taganalysis::Report blankReport(const char *uid)
{
    osc::taganalysis::Report r;
    r.family = osc::taganalysis::Family::Classic;
    r.identity.uid = uid;
    r.identity.type = "MIFARE_1K";
    r.identity.sak = "08";
    r.identity.magicChecked = true;
    r.identity.magic = {SP_MAGIC_GEN4GTU};
    r.content = osc::taganalysis::Content::Empty;
    return r;
}

using TagV = std::shared_ptr<fake::TagV>;

// The host splits "select" for the reader
Device nfcVDevice(FakeReaderV *reader)
{
    return Device([reader](const QJsonObject &o) {
        if (o.value(u"cmd"_s) != u"select"_s)
            return reader->handle(o);
        const QJsonObject found = reader->handle({{u"cmd"_s, u"i15inv"_s}});
        const QJsonObject tag = found.value(u"tags"_s).toArray().first().toObject();
        if (tag.isEmpty())
            return found;
        const QJsonObject info =
            reader->handle({{u"cmd"_s, u"i15xfer"_s}, {u"uid"_s, tag.value(u"uid"_s)}, {u"data"_s, u"2B"_s}});
        return QJsonObject{{u"status"_s, u"ok"_s}, {u"type"_s, u"ISO15693"_s}, {u"uid"_s, tag.value(u"uid"_s)},
                           {u"dsfid"_s, tag.value(u"dsfid"_s)}, {u"sysinfo"_s, info.value(u"data"_s)}};
    });
}

osc::opt::Request pla()
{
    osc::opt::Request r;
    r.main = {{"material_class", osc::opt::textValue("FFF")}, {"material_type", osc::opt::textValue("PLA")},
              {"brand_name", osc::opt::textValue("Acme")}};
    return r;
}

// Memory of a tag, without the counter block
osc::Bytes memory(const fake::TagV &tag, size_t blocks = 79)
{
    osc::Bytes out;
    for (size_t i = 0; i < std::min(blocks, tag.blocks.size()); ++i)
        out.append(tag.blocks[i].begin(), tag.blocks[i].end());
    return out;
}

// Compares line by line, for readable failures
void compare(const Lines &actual, const Lines &expected)
{
    for (size_t i = 0; i < std::min(actual.size(), expected.size()); ++i)
        QCOMPARE(QString::fromStdString(actual[i]), QString::fromStdString(expected[i]));
    QCOMPARE(actual.size(), expected.size());
}

Lines texts(const std::vector<osc::Text> &list)
{
    Lines out;
    for (const osc::Text &t : list)
        out.push_back(t.render());
    return out;
}

bool contains(const Lines &lines, const std::string &line)
{
    return std::find(lines.begin(), lines.end(), line) != lines.end();
}

bool resetHint(const osc::FlowNext &n)
{
    return n.hint == osc::FlowNext::Hint::Reset;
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

// One wrong reply of the reader
struct Failure
{
    QString code;        // "": answer without data (raw)
    bool stored = false; // the command was done all the same
    int at = -1;         // mfcwrite, ntagwrite: block or page
    QString text() const
    {
        return (code.isEmpty() ? u"no data"_s : code) + (stored ? u", stored"_s : QString())
               + (at < 0 ? QString() : u" at %1"_s.arg(at));
    }
};

quint8 requestCode(const QJsonObject &cmd)
{
    return quint8(QByteArray::fromHex(cmd.value(u"data"_s).toString().left(2).toLatin1()).append('\0').at(0));
}

// What the firmware can report for this command
QList<Failure> failuresOf(const QJsonObject &cmd)
{
    const QString name = cmd.value(u"cmd"_s).toString(), data = cmd.value(u"data"_s).toString();
    QList<Failure> out;
    const auto add = [&out](std::initializer_list<const char *> codes, bool stored = false, int at = -1) {
        for (const char *code : codes)
            out << Failure{QString::fromLatin1(code), stored, at};
    };
    if (name == u"field"_s)
        return out;
    if (name != u"raw"_s || cmd.value(u"wupa"_s).toBool())
        add({"no_tag"});
    if (name == u"mfcread"_s) {
        add({"auth_failed", "read_failed", "tag_lost"});
    } else if (name == u"mfcwprobe"_s) {
        add({"auth_failed", "tag_lost"});
    } else if (name == u"scan"_s) {
        add({"tag_lost"});
    } else if (name == u"mfcwrite"_s) {
        const int first = cmd.value(u"block"_s).toInt();
        for (int b = first; b < first + int(data.size()) / 32; ++b) {
            if (b == first || mfc::sectorOf(b) != mfc::sectorOf(b - 1))
                add({"auth_failed"}, false, b);
            for (const bool stored : {false, true})
                add({"write_failed", "tag_lost"}, stored, b);
            if (!mfc::isTrailer(b))
                add({"verify_failed"}, true, b);
        }
    } else if (name.startsWith(u"ntag"_s)) {
        add({"wrong_tag", "tag_lost", "read_failed"});
        if (cmd.contains(u"pwd"_s))
            add({"auth_failed"});
        const int first = cmd.value(u"page"_s).toInt(), last = first + int(data.size()) / 8 - 1;
        if (name == u"ntagwrite"_s) {
            for (const int p : std::set<int>{first, (first + last) / 2, last}) {
                for (const bool stored : {false, true})
                    add({"write_failed", "tag_lost"}, stored, p);
                add({"verify_failed", "read_failed"}, true, p);
            }
        } else if (name != u"ntagread"_s) {
            add({"write_failed"});
            add({"write_failed", "tag_lost", "verify_failed"}, true);
        }
    } else if (name == u"raw"_s) {
        add({"read_failed", ""});
        add({"read_failed", ""}, true);
    } else if (name == u"i15xfer"_s) {
        const quint8 code = requestCode(cmd);
        add({"tag_lost"});
        add({osrI15ReadOnly(code) ? "read_failed" : "write_failed"});
        if (!osrI15ReadOnly(code))
            add({"write_failed", "tag_lost"}, true);
    }
    return out;
}

// Final, block 0, NFC-V password: never sent twice.
// Except raw block 0, see cloneAnswerLost()
QString neverRepeated(const QJsonObject &cmd)
{
    const QString name = cmd.value(u"cmd"_s).toString(), data = cmd.value(u"data"_s).toString();
    const int first = cmd.value(u"block"_s).toInt();
    if (name == u"mfcwrite"_s) {
        if (first == 0)
            return u"block 0"_s;
        return osc::mfc::isFinal({first, corebridge::toBytes(QByteArray::fromHex(data.toLatin1()))}) ? u"lock"_s : QString();
    }
    if (name == u"ntaglock"_s)
        return u"lock"_s;
    if (name == u"ntagwrite"_s && cmd.value(u"page"_s).toInt() == 3)
        return u"container"_s;
    if (name == u"raw"_s && (data == u"E100"_s || data.startsWith(u"85000000"_s)))
        return u"seal"_s;
    if (name != u"i15xfer"_s)
        return {};
    const quint8 code = requestCode(cmd);
    if (code == 0xB3 || code == 0xB4)
        return u"password"_s;
    return QList<quint8>{0x22, 0x28, 0x2A, 0xA4}.contains(code) ? u"lock"_s : QString();
}

// Tag on the reader, some replies fail
struct Air
{
    Device::Handler tag;
    std::function<void()> powerLost = [] {};
    std::map<int, Failure> failures; // by command
    QList<QJsonObject> sent;

    QJsonObject handle(const QJsonObject &cmd)
    {
        const auto found = failures.find(int(sent.size()));
        sent << cmd;
        if (found == failures.end())
            return tag(cmd);
        const Failure &failure = found->second;
        if (failure.stored || failure.at >= 0) {
            if (const QJsonObject part = done(cmd, failure); !part.isEmpty())
                tag(part);
        }
        if (failure.code == u"tag_lost"_s)
            powerLost();
        if (failure.code.isEmpty())
            return {{u"status"_s, u"ok"_s}, {u"data"_s, QString()}, {u"uid"_s, cmd.value(u"wupa"_s).toBool() ? uid() : QString()}};
        QJsonObject r{{u"status"_s, u"error"_s}, {u"code"_s, failure.code}, {u"message"_s, failure.code}};
        const QString name = cmd.value(u"cmd"_s).toString();
        const bool named = failure.code != u"no_tag"_s && failure.code != u"wrong_tag"_s;
        if (named && name.startsWith(u"mfc"_s))
            r.insert(u"block"_s, failure.at >= 0 ? failure.at : cmd.value(u"block"_s).toInt());
        if (named && failure.at >= 0 && name.startsWith(u"ntag"_s))
            r.insert(u"page"_s, failure.at);
        return r;
    }

private:
    QString uid() { return tag({{u"cmd"_s, u"select"_s}}).value(u"uid"_s).toString(); }
    // Part of a write that reached the tag
    static QJsonObject done(const QJsonObject &cmd, const Failure &failure)
    {
        const bool classic = cmd.value(u"cmd"_s) == u"mfcwrite"_s;
        if (failure.at < 0)
            return cmd;
        const QString key = classic ? u"block"_s : u"page"_s;
        const int unit = classic ? 32 : 8, first = cmd.value(key).toInt();
        const int count = failure.at - first + (failure.stored ? 1 : 0);
        QJsonObject part = cmd;
        part.insert(u"data"_s, cmd.value(u"data"_s).toString().left(count * unit));
        return count > 0 ? part : QJsonObject();
    }
};

// Exit code 3 of omnispool-cli, or in words
bool saysUnchanged(const osc::FlowNext &end)
{
    if (end.kind != Do::Failed)
        return false;
    const QString text = QString::fromStdString(end.message.render());
    return QStringList{u"password_needed"_s, u"refused"_s, u"declined"_s, u"tag_mismatch"_s, u"not_possible"_s,
                       u"not_protected"_s}.contains(QString::fromStdString(end.code))
           || text.contains(u"nothing written"_s) || text.contains(u"nothing was"_s) || text.contains(u"not changed"_s);
}

// Repeating command k waits 10 s again
bool waitsLong(const QList<QJsonObject> &sent, int k, const Failure &f)
{
    if ((f.code != u"no_tag"_s && f.code != u"tag_lost"_s) || k + 1 >= int(sent.size()))
        return false;
    const auto bare = [](QJsonObject cmd) {
        cmd.remove(u"timeout"_s);
        return cmd;
    };
    const QJsonObject cmd = bare(sent.at(k)), next = sent.at(k + 1);
    const QString name = cmd.value(u"cmd"_s).toString();
    return name != u"raw"_s && name != u"i15inv"_s && bare(next) == cmd && next.value(u"timeout"_s).toInt(10000) > 5000;
}

// One mode, run on a fresh tag
struct Scene
{
    std::shared_ptr<void> tags;
    Air air;
    std::function<QString(Device *)> run; // result, as text
    std::function<QByteArray()> content;  // of the tag
    osc::ReaderInfo reader = fullReader();
    std::map<std::string, std::string> saved; // passwords linked to the tag
    std::map<std::string, std::vector<std::string>> pending; // or perhaps set by a stopped run

    QString go()
    {
        Device d([this](const QJsonObject &o) { return air.handle(o); });
        d.hosted = true;
        d.reader = reader;
        d.names.saved = saved;
        d.names.pending = pending;
        const QString out = run(&d);
        end = d.end;
        lines = d.lines;
        return out;
    }
    Lines lines;
    osc::FlowNext end;
};

QString ended(const Device &d)
{
    QString out = d.end.kind == Do::Finished ? u"finished "_s : u"failed "_s;
    out += QString::fromStdString(d.end.code + ": " + d.end.message.render());
    for (const auto &[uid, name] : d.names.saved)
        out += QString::fromStdString("; " + uid + " " + name);
    for (const auto &[uid, names] : d.names.pending)
        out += QString::fromStdString("; pending " + uid);
    return out;
}

QString described(const osc::taganalysis::Report &r)
{
    QStringList out;
    for (const std::string &line : osc::tagreport::describe(r, {}, {}))
        out << QString::fromStdString(line);
    return out.join(u'\n');
}

Scene classicScene(const std::shared_ptr<FakeClassic> &tag, std::function<QString(Device *)> run)
{
    Scene s;
    s.tags = tag;
    s.air.tag = magicTag(tag.get());
    s.reader.maxLine = s.reader.maxData = 300; // OmniSpool.ino
    s.run = std::move(run);
    s.content = [t = tag.get()] { return t->memory + t->uid.toLatin1(); };
    return s;
}

Scene ntagScene(const std::shared_ptr<FakeNtag> &tag, std::function<QString(Device *)> run)
{
    Scene s;
    s.tags = tag;
    s.air.tag = [t = tag.get()](const QJsonObject &o) { return t->handle(o); };
    s.reader.maxLine = s.reader.maxData = tag->replyLimit = 300;
    s.run = std::move(run);
    s.content = [t = tag.get()] {
        return t->data + '|' + t->cc + '|' + t->lock + '|' + QByteArray::number(t->auth0) + '|'
               + QByteArray::number(t->access) + '|' + t->pwd + t->pack;
    };
    return s;
}

Scene nfcVScene(const std::shared_ptr<fake::TagV> &tag, std::function<QString(Device *)> run)
{
    Scene s;
    const auto reader = std::make_shared<FakeReaderV>(std::vector<std::shared_ptr<fake::TagV>>{tag});
    s.tags = reader;
    s.air.tag = [r = reader.get()](const QJsonObject &o) { return r->handle(o); };
    s.air.powerLost = [r = reader.get()] {
        r->air.field(false);
        r->air.field(true);
    };
    s.reader = osc::json::readInfo(corebridge::Value(QJsonDocument::fromJson(FakeReaderV::identity()).object()));
    s.run = std::move(run);
    s.content = [tag] {
        QByteArray out = corebridge::toQByteArray(memory(*tag));
        for (const auto &[id, key] : tag->passwords)
            out += '|' + QByteArray(1, char(id)) + QByteArray(reinterpret_cast<const char *>(key.data()), qsizetype(key.size()));
        out += '|' + QByteArray::number(tag->pointer) + ',' + QByteArray::number(tag->conditions);
        for (const int block : tag->locked)
            out += ",L" + QByteArray::number(block);
        return out + ',' + QByteArray::number(tag->afi) + ',' + QByteArray::number(tag->dsfid)
               + (tag->afiLocked ? ",AFI" : "") + (tag->dsfidLocked ? ",DSFID" : "") + (tag->easLocked ? ",EAS" : "");
    };
    return s;
}

QString analysed(Device *d) { return described(d->analyze()); }

osc::openspool::WriteRequest spool(Protection protection, const char *password = "", const char *type = "PETG")
{
    osc::openspool::WriteRequest r;
    r.data = data(type);
    r.protection = protection;
    r.passwordName = password;
    return r;
}

osc::openspool::WriteRequest unprotect()
{
    osc::openspool::WriteRequest r;
    r.removeOnly = true;
    return r;
}

std::function<QString(Device *)> spoolWrite(const osc::openspool::WriteRequest &request)
{
    return [request](Device *d) { return d->write(request) ? ended(*d) : u"invalid"_s; };
}

std::function<QString(Device *)> bambuClone()
{
    return [](Device *d) {
        d->clone(original("11223344"));
        return ended(*d) + (d->cloner.result().verified ? u" verified"_s : QString());
    };
}

QString resetTag(Device *d)
{
    osc::tagreset::Flow flow(&d->names);
    flow.start({});
    d->gated(&flow);
    return ended(*d);
}

// As TagCloneFlow
std::function<QString(Device *)> cloneOf(const osc::taganalysis::Report &source)
{
    return [source](Device *d) {
        osc::tagclone::Flow flow;
        flow.sourceRead(true, source, {}, {});
        d->end = flow.begin();
        const osc::taganalysis::Report target = d->analyze();
        const std::vector<osc::Text> reasons = flow.check(target);
        if (!reasons.empty())
            return u"refused: "_s + QString::fromStdString(reasons.front().render());
        d->end = flow.cleared(target);
        if (d->end.kind == Do::Ask)
            d->end = flow.answered(true);
        if (d->end.kind == Do::Run && !flow.isVerifying()) {
            osc::Sequence sequence;
            osc::JobNext n = sequence.start(flow.steps());
            while (n.kind == JobDo::Send)
                n = sequence.reply(d->answer(n.command));
            d->end = flow.ended(n.kind == JobDo::Finished, n.error, n.code, sequence.failedStep());
        }
        if (d->end.kind == Do::Run)
            d->end = flow.verified(true, d->analyze(), {});
        return ended(*d) + (flow.result().verified ? u" verified"_s : QString());
    };
}

osc::tiger::Data tigerData()
{
    osc::tiger::Data d;
    d.kind = osc::tiger::Kind::Standard;
    d.material = 38219;
    d.diameter = osc::tiger::Diameter175;
    d.brand = 65535;
    d.color = {0x12, 0x34, 0x56};
    d.measure = d.available = 1000;
    return d;
}

QString tigerWrite(Device *d)
{
    osc::tigertag::WriteFlow flow;
    osc::Text error;
    if (!flow.start(tigerData(), &error))
        return QString::fromStdString(error.render());
    d->gated(&flow);
    return ended(*d);
}

QString tigerRead(Device *d)
{
    const osc::taganalysis::Report r = d->analyze();
    return QString::fromStdString(osc::tigertag::read(r).code) + described(r);
}

QString bambuRead(Device *d)
{
    osc::bambu::ReadFlow flow(hmac);
    d->end = d->read(&flow);
    return ended(*d) + QString::fromStdString(osc::toHex(flow.dump().data));
}

QString ntagRead(Device *d)
{
    osc::ntag::ReadFlow flow;
    d->end = d->read(&flow);
    return ended(*d) + QString::fromStdString(osc::toHex(flow.tag().data));
}

// As SectorScan
QString sectorScan(Device *d)
{
    const osc::taganalysis::Report r = d->analyze();
    if (!osc::sectorscan::check(r).empty())
        return u"refused"_s;
    const osc::Reply reply = d->answer(osc::sectorscan::start(r.identity, hmac).command);
    return QString::fromStdString(osc::compactJson(reply.message));
}

std::function<QString(Device *)> printTagWrite(const osc::opt::Request &request, const char *password = "")
{
    return [request, password](Device *d) {
        if (!d->write(request, password))
            return u"invalid"_s;
        QString out = ended(*d) + u" protection %1"_s.arg(int(d->openPrintTag.result().protection));
        for (const osc::Text &t : d->openPrintTag.result().warnings)
            out += u"; "_s + QString::fromStdString(t.render());
        return out;
    };
}

QString printTagRead(Device *d)
{
    const osc::taganalysis::Report r = d->analyze();
    return QString::fromStdString(osc::opt::read(opt::Spec::shipped().core(), r).code) + described(r);
}

QString blockWrite(Device *d)
{
    d->writeBlock(5, hex("CAFE0123"));
    return ended(*d);
}

// What an earlier run left on the tag
template <typename Prepare>
std::map<std::string, std::string> prepared(const Scene &scene, Prepare prepare)
{
    Device d(scene.air.tag);
    d.hosted = true;
    d.reader = scene.reader;
    prepare(&d);
    if (d.end.kind != Do::Finished)
        qFatal("scene not prepared: %s", d.lines.back().c_str());
    return d.names.saved;
}

struct Mode
{
    const char *name;
    std::function<Scene()> scene;
    bool countsPasswords = false; // AUTHLIM: a failed one may be the last
};

std::vector<Mode> allModes()
{
    using Run = std::function<QString(Device *)>;
    const auto classic = [](const Run &run, const std::function<void(FakeClassic *)> &setup = {}, const Run &before = {}) {
        return [=] {
            const auto tag = std::make_shared<FakeClassic>(64);
            if (setup)
                setup(tag.get());
            Scene s = classicScene(tag, run);
            if (before)
                s.saved = prepared(s, before);
            return s;
        };
    };
    const auto ntag = [](const char *type, const Run &run, const std::function<void(FakeNtag *)> &setup = {},
                         const Run &before = {}) {
        return [=] {
            const auto tag = std::make_shared<FakeNtag>(QString::fromLatin1(type));
            if (setup)
                setup(tag.get());
            Scene s = ntagScene(tag, run);
            if (before)
                s.saved = prepared(s, before);
            return s;
        };
    };
    const auto nfcV = [](const Run &run, const Run &before = {}, bool st = false) {
        return [=] {
            Scene s = nfcVScene(st ? fake::st25dv() : fake::slix2(), run);
            if (before)
                s.saved = prepared(s, before);
            return s;
        };
    };
    // Only the second saved password fits
    const auto secondFits = [nfcV](const Run &run, const Run &before) {
        return [=] {
            Scene s = nfcV(run, before)();
            for (auto &[uid, name] : s.saved) {
                s.pending[uid] = {name};
                name = "two";
            }
            return s;
        };
    };
    // The original's dump gives the keys
    const auto stoppedClone = [](const std::function<void(FakeClassic *)> &setup) {
        return [=] {
            const auto tag = std::make_shared<FakeClassic>(64);
            setup(tag.get());
            Scene s = classicScene(tag, [](Device *d) {
                d->saved = original("11223344");
                return resetTag(d);
            });
            prepared(s, bambuClone());
            return s;
        };
    };
    const auto cuid = [](FakeClassic *t) { t->block0Writable = true; };
    const auto gen1 = [](FakeClassic *t) { t->gen1a = true; };
    const auto ufuid = [](FakeClassic *t) {
        t->gen1a = true;
        t->extraMagic = QStringList{u"uscuid"_s};
    };
    const auto gen4 = [](FakeClassic *t) { t->gen4 = true; };
    const auto bambu = [](FakeClassic *t) { t->memory = corebridge::toQByteArray(original().data); };
    const auto counts = [](FakeNtag *t) { t->access = 0x07; };
    const auto blankCc = [](FakeNtag *t) { t->cc = QByteArray(4, '\0'); };
    osc::openspool::WriteRequest small = spool(Protection::Password, "one");
    small.data.brand = "Ab";
    const Run plain = spoolWrite(spool(Protection::Keep)), locks = spoolWrite(spool(Protection::Lock)),
              one = spoolWrite(spool(Protection::Password, "one")), two = spoolWrite(spool(Protection::Password, "two", "ABS")),
              open = spoolWrite(unprotect());
    osc::opt::Request withPassword = pla(), withLock = pla(), withoutPassword;
    osc::opt::Request changed = pla();
    changed.main["brand_name"] = osc::opt::textValue("Other");
    changed.main["material_type"] = osc::opt::textValue("PETG");
    osc::opt::Request changedPassword = changed;
    changedPassword.protection = Protection::Password;
    withPassword.protection = Protection::Password;
    withLock.protection = Protection::Lock;
    withoutPassword.unprotectOnly = true;
    const Run print = printTagWrite(pla()), printOne = printTagWrite(withPassword, "one"),
              printTwo = printTagWrite(changedPassword, "two"), printLock = printTagWrite(withLock),
              printOpen = printTagWrite(withoutPassword, "one");

    // Sources of the clones
    FakeClassic used(64);
    used.uid = u"11223344"_s;
    used.memory.replace(0, 5, QByteArray::fromHex("1122334444"));
    used.memory[5] = 0x08;
    used.memory.replace(16, 16, QByteArray(16, 'd'));
    used.memory.replace(40 * 16, 16, QByteArray(16, 'e'));
    const osc::taganalysis::Report classicSource = Device(&used).analyze();
    FakeNtag ntagUsed(u"NTAG215"_s);
    ntagUsed.uid = u"04112233445566"_s;
    ntagUsed.data.replace(0, 8, QByteArray::fromHex("0304D1010000FE00"));
    const osc::taganalysis::Report ntagSource = Device(&ntagUsed).analyze();
    const TagV slixUsed = fake::slix2({0xE0, 0x04, 0x01, 0x08, 0x11, 0x22, 0x33, 0x44});
    slixUsed->blocks[0] = {0xE1, 0x40, 0x27, 0x01};
    slixUsed->blocks[9] = {9, 8, 7, 6};
    FakeReaderV slixReader({slixUsed});
    const osc::taganalysis::Report slixSource = nfcVDevice(&slixReader).analyze();

    return {
        {"Classic, analysis", classic(analysed)},
        {"Classic, analysis with password", classic(analysed, {}, one)},
        {"Classic, analysis of a Bambu tag", classic(analysed, bambu)},
        {"CUID, analysis", classic(analysed, cuid)},
        {"Gen 1, analysis", classic(analysed, gen1)},
        {"UFUID, analysis", classic(analysed, ufuid)},
        {"Gen 4, analysis", classic(analysed, gen4)},
        {"Classic, OpenSpool write", classic(plain)},
        {"Classic, OpenSpool rewrite", classic(plain, {}, one)},
        {"Classic, OpenSpool password", classic(one)},
        {"Classic, OpenSpool new password", classic(two, {}, one)},
        {"Classic, OpenSpool unprotect", classic(open, {}, one)},
        {"Classic, OpenSpool lock", classic(locks)},
        {"Classic, Bambu read", classic(bambuRead, bambu)},
        {"CUID, Bambu clone", classic(bambuClone(), cuid)},
        {"CUID, Bambu clone of a used tag", classic(bambuClone(), cuid, one)},
        {"FUID, Bambu clone", [classic] {
            const auto tag = std::make_shared<FakeClassic>(64);
            Scene s = classicScene(tag, bambuClone());
            s.air.tag = fuidTag(tag.get());
            return s;
        }},
        {"UFUID, Bambu clone", classic(bambuClone(), ufuid)},
        {"Gen 4, Bambu clone", classic(bambuClone(), gen4)},
        {"Classic, reset", classic(resetTag, {}, one)},
        {"CUID, reset of a clone", stoppedClone(cuid)},
        {"Gen 4, reset of a clone", stoppedClone(gen4)},
        {"UFUID, tag clone", classic(cloneOf(classicSource), ufuid)},
        {"FUID, tag clone", [cloneOf = cloneOf(classicSource)] {
            const auto tag = std::make_shared<FakeClassic>(64);
            Scene s = classicScene(tag, cloneOf);
            s.air.tag = fuidTag(tag.get());
            return s;
        }},
        {"Classic, tag clone", classic(cloneOf(classicSource))},
        {"CUID, tag clone", classic(cloneOf(classicSource), cuid)},
        {"Gen 1, tag clone", classic(cloneOf(classicSource), gen1)},
        {"Gen 4, tag clone", classic(cloneOf(classicSource), gen4)},
        {"Classic, sector scan", classic(sectorScan)},
        {"NTAG, analysis", ntag("NTAG216", analysed)},
        {"NTAG, analysis with password", ntag("NTAG215", analysed, {}, one)},
        {"NTAG, read", ntag("NTAG216", ntagRead)},
        {"NTAG, OpenSpool write", ntag("NTAG215", plain)},
        {"NTAG, OpenSpool write, no container", ntag("NTAG215", plain, blankCc)},
        {"NTAG, OpenSpool rewrite", ntag("NTAG215", plain, {}, one)},
        {"NTAG, OpenSpool password", ntag("NTAG213", spoolWrite(small))},
        {"NTAG, OpenSpool new password", ntag("NTAG215", two, {}, one)},
        {"NTAG, OpenSpool unprotect", ntag("NTAG215", open, {}, one)},
        {"NTAG, OpenSpool lock", ntag("NTAG215", locks)},
        {"NTAG with limit, OpenSpool password", ntag("NTAG215", one, counts), true},
        {"NTAG with limit, OpenSpool rewrite", ntag("NTAG215", plain, counts, one), true},
        {"NTAG with limit, OpenSpool unprotect", ntag("NTAG215", open, counts, one), true},
        {"NTAG, reset", ntag("NTAG215", resetTag, {}, one)},
        {"NTAG, tag clone", ntag("NTAG215", cloneOf(ntagSource))},
        {"NTAG, TigerTag write", ntag("NTAG213", tigerWrite)},
        {"NTAG, TigerTag read", ntag("NTAG213", tigerRead, {}, tigerWrite)},
        {"NFC-V, analysis", nfcV(analysed)},
        {"NFC-V, block write", nfcV(blockWrite)},
        {"ST25DV, block write", nfcV(blockWrite, {}, true)},
        {"NFC-V, OpenPrintTag write", nfcV(print)},
        {"ST25DV, OpenPrintTag write", nfcV(print, {}, true)},
        {"NFC-V, OpenPrintTag read", nfcV(printTagRead, print)},
        {"NFC-V, OpenPrintTag password", nfcV(printOne)},
        {"NFC-V, OpenPrintTag rewrite", nfcV(printTagWrite(changed), printOne)},
        {"NFC-V, OpenPrintTag new password", nfcV(printTwo, printOne)},
        {"NFC-V, OpenPrintTag unprotect", nfcV(printOpen, printOne)},
        {"NFC-V, OpenPrintTag unprotect, two passwords", secondFits(printOpen, printOne)},
        {"NFC-V, OpenPrintTag new password, two passwords", secondFits(printTwo, printOne)},
        {"NFC-V, OpenPrintTag lock", nfcV(printLock)},
        {"NFC-V, reset", nfcV(resetTag, printOne)},
        {"NFC-V, tag clone", nfcV(cloneOf(slixSource))},
    };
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
    void ndefWriteFailsOnce_data();
    void ndefWriteFailsOnce();
    void ndefPartGetsNoTag_data();
    void ndefPartGetsNoTag();
    void ndefFirstLoginRefused();
    void ndefRepeatStartsWithFirstKey();
    void ndefWriteRefused();
    void ndefRepeatStops_data();
    void ndefRepeatStops();
    void ndefLoginFailsOnce();
    void ndefReadLoginFailsOnce_data();
    void ndefReadLoginFailsOnce();
    void ndefReadLoginRefused_data();
    void ndefReadLoginRefused();
    void ndefReadFails_data();
    void ndefReadFails();
    void ndefFindsKeyAfterFailedRead();
    void analysisLoginFailsOnce();
    void analysisReadFailsOnce();
    void analysisAsksOnce();
    void cloneWriteFailsOnce();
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
    void notSentAfterWriting();
    void readTags();
    void readFails_data();
    void readFails();
    void readOutOfOrder();
    void writeNtag();
    void writeNtagPassword();
    void wipesPasswords();
    void writeOverCertified();
    void writeQuestions();
    void writeInvalidData();
    void namesForTags();
    void limitedTries();
    void readProtectedNtag();
    void stoppedPasswordChanges();
    void factoryPasswordLeft();
    void passwordNotNoted();
    void writeNtagLock();
    void writeNtagFails_data();
    void writeNtagFails();
    void writeNtagLockSilent();
    void silentLoggedOnce();
    void writeNtagLockResumes();
    void writeNtagLockUnconfirmed();
    void writeRefusesDirectory_data();
    void writeRefusesDirectory();
    void writeClassicLockRefused();
    void writeClassicLockResumeStops();
    void typedPasswordNoReset();
    void resetHintHolds();
    void removeNtagPassword();
    void writeClassic();
    void writeClassicPassword();
    void writeClassicLock();
    void writeClassicFails();
    void directoryKept();
    void writeWrongTag();
    void writeTagChanged();
    void writeOutOfOrder();
    void bambuRead();
    void bambuReadFails_data();
    void bambuReadFails();
    void bambuSectorFails_data();
    void bambuSectorFails();
    void bambuEverySectorFailsOnce();
    void cloneCheckFailsOnce();
    void oneFailure_data();
    void oneFailure();
    void twoFailures_data() { oneFailure_data(); }
    void twoFailures();
    void twoFailuresTold_data();
    void twoFailuresTold();
    void noisyAir_data();
    void noisyAir();
    void ntagRead();
    void ntagReadFails_data();
    void ntagReadFails();
    void cloneCuid();
    void cloneFuid();
    void cloneFuidStopped_data();
    void cloneFuidStopped();
    void cloneFuidNotFinished();
    void cloneFuidOwnDump();
    void cloneUfuid();
    void cloneUfuidSealing_data();
    void cloneUfuidSealing();
    void cloneGen4();
    void cloneInUse_data();
    void cloneInUse();
    void cloneInUseRefused();
    void cloneInUseSwapped();
    void cloneInUseStopped();
    void cloneInUseUntouched();
    void cloneSilent();
    void cloneInUseNotStarted();
    void cloneUnknown();
    void cloneRefuses();
    void cloneFails_data();
    void cloneFails();
    void cloneAnswerLost_data();
    void cloneAnswerLost();
    void cloneOtherAfterSlip();
    void cloneAms_data();
    void cloneAms();
    void cloneAmsAlone();
    void cloneInvalid();
    void resetForgetsPassword();
    void resetCloneSwapped();
    void cloneOutOfOrder();
    void tagCloneOutOfOrder();
    void openPrintTagWrite();
    void resetNfcVReaderStops();
    void openPrintTagPassword();
    void openPrintTagLock();
    void openPrintTagLockResumed();
    void openPrintTagFails_data();
    void openPrintTagFails();
    void openPrintTagSetup();
    void openPrintTagStops();
    void openPrintTagProtectionIgnored();
    void openPrintTagPlans();
    void openPrintTagOverlap();
    void openPrintTagInvalid();
    void openSpoolKeepsOthers();
    void openPrintTagOutOfOrder();
    void blockWrite();
    void blockFails_data();
    void blockFails();
    void blockOutOfOrder();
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
        "step: Read the application directory (MAD)",
        "> mfcread block 1 count 2 uid 3A1C6DAE key A0A1A2A3A4A5",
        "step: Sectors 0–15: check whether the tag is blank",
        "> mfcread block 0 count 64 uid 3A1C6DAE key FFFFFFFFFFFF",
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
    QCOMPARE(b.lines.back(), std::string("job no_data: The tag holds no OpenSpool data."));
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
    s.failAt = 6;
    s.broken = [](osc::mfcndef::Job *job) { return job->noAnswer(); };
    o = s.run(r);
    QVERIFY(o.lockIncomplete);
    QVERIFY(o.error.render().find(": The reader did not answer. Sectors") != std::string::npos);
    // Or the command is not accepted
    FakeClassic busy(64);
    Device b(&busy);
    b.failAt = 6;
    b.broken = [](osc::mfcndef::Job *job) { return job->notSent(); };
    o = b.run(r);
    QVERIFY(o.lockIncomplete);
    QCOMPARE(o.code, std::string("write_failed"));
    // A sector refuses the key while locking
    for (const int times : {1, 2}) {
        FakeClassic refusing(64);
        int refused = 0;
        Device f([&](const QJsonObject &c) {
            const bool locks = c.value(u"cmd"_s) == u"mfcwrite"_s && c.value(u"block"_s).toInt() == 11;
            return locks && refused < times ? (++refused, loginFailed(11)) : refusing.handle(c);
        });
        o = f.run(r);
        QCOMPARE(refused, times);
        QCOMPARE(o.ok, times == 1); // nothing was sent
        QCOMPARE(o.lockIncomplete, times == 2);
        QCOMPARE(refusing.access(2) == QByteArray::fromHex("078F0F"), times == 1);
        QVERIFY(times == 1 || o.error.render().find(": The sector does not accept the key. Sectors") != std::string::npos);
    }
}

void TestCoreFlow::ndefWriteFailsOnce_data()
{
    QTest::addColumn<int>("blocks");
    QTest::addColumn<int>("before"); // -1: blank, else its protection
    QTest::addColumn<bool>("message");
    QTest::addColumn<int>("protection");
    const int none = int(osc::mfc::Protection::None), password = int(osc::mfc::Protection::Password),
              lock = int(osc::mfc::Protection::Lock);
    for (const int blocks : {64, 256}) {
        const auto row = [blocks](const char *name) -> QTestData & { return QTest::addRow("%d blocks: %s", blocks, name); };
        row("format") << blocks << -1 << true << none;
        row("format, password") << blocks << -1 << true << password;
        row("format, lock") << blocks << -1 << true << lock;
        row("write") << blocks << none << true << none;
        row("write, password") << blocks << none << true << password;
        row("write over a password") << blocks << password << true << none;
        row("set the password") << blocks << none << false << password;
        row("remove the password") << blocks << password << false << none;
    }
}

// Every block once reported as failed
void TestCoreFlow::ndefWriteFailsOnce()
{
    QFETCH(int, blocks);
    QFETCH(int, before);
    QFETCH(bool, message);
    QFETCH(int, protection);
    FakeClassic start(blocks);
    if (before >= 0) {
        osc::mfcndef::Request r = request(osc::mfcndef::Kind::Write, blocks);
        r.protection = osc::mfc::Protection(before);
        r.newKeyB = hex(KeyOne);
        QVERIFY(Device(&start).run(r).ok);
    }
    osc::mfcndef::Request r = request(message ? osc::mfcndef::Kind::Write : osc::mfcndef::Kind::Protect, blocks);
    if (message)
        r.message = ::message("PETG");
    r.protection = osc::mfc::Protection(protection);
    r.newKeyB = hex(KeyTwo);
    r.keyBCandidates = {hex(KeyOne)};
    const bool locks = r.protection == osc::mfc::Protection::Lock;
    FakeClassic whole = start;
    const int writes = start.writes;
    QVERIFY(Device(&whole).run(r).ok);
    int most = 0;
    for (int block = 1; block < blocks; ++block) {
        if (!message && !mfc::isTrailer(block))
            continue; // not written
        const std::tuple<const char *, bool, bool, bool> faults[] = {
            {"write_failed", false, false, false}, {"write_failed", true, false, false},
            {"write_failed", false, true, false},  {"write_failed", true, true, false},
            {"write_failed", false, false, true},  {"write_failed", true, true, true},
            {"verify_failed", true, false, false}, {"tag_lost", false, false, false},
            {"tag_lost", true, false, true}};
        for (const auto &[code, stored, deaf, splits] : faults) {
            FakeClassic tag = start;
            tag.failBlock = block;
            tag.failTimes = 1;
            tag.failCode = code;
            tag.failStores = stored;
            tag.failDeafens = deaf;
            Device d(&tag);
            d.splits = splits;
            const osc::mfcndef::Outcome o = d.run(r);
            const QByteArray where = QByteArray(code) + ", block " + QByteArray::number(block) + (stored ? ", stored" : "")
                                     + (splits ? ", split" : "") + (deaf ? ", login: " : ": ")
                                     + QByteArray::fromStdString(d.lines.back());
            QCOMPARE(tag.failTimes + tag.lostLogins, 0);
            QVERIFY2(o.ok && o.keptMad.empty(), where.constData());
            QVERIFY2(tag.memory == whole.memory, where.constData());
            if (!deaf && !splits)
                most = std::max(most, tag.writes - whole.writes);
        }
    }
    // Only the login fails
    for (int sector = 0; sector < mfc::sectorCount(blocks); ++sector) {
        FakeClassic tag = start;
        tag.deafWrite = sector;
        Device d(&tag);
        const osc::mfcndef::Outcome o = d.run(r);
        QCOMPARE(tag.deafWrite, -1);
        QVERIFY2(o.ok && o.keptMad.empty(), d.lines.back().c_str());
        QVERIFY2(tag.memory == whole.memory, qPrintable(QString::number(sector)));
    }
    // The sector again, its rest apart, keys twice
    QVERIFY2(most <= (locks ? 4 : 6), qPrintable(QString::number(most)));
    QVERIFY(whole.writes > writes);
}

void TestCoreFlow::ndefPartGetsNoTag_data()
{
    ndefWriteFailsOnce_data();
}

// Split command: later parts get no tag
void TestCoreFlow::ndefPartGetsNoTag()
{
    QFETCH(int, blocks);
    QFETCH(int, before);
    QFETCH(bool, message);
    QFETCH(int, protection);
    FakeClassic start(blocks);
    if (before >= 0) {
        osc::mfcndef::Request r = request(osc::mfcndef::Kind::Write, blocks);
        r.protection = osc::mfc::Protection(before);
        r.newKeyB = hex(KeyOne);
        QVERIFY(Device(&start).run(r).ok);
    }
    osc::mfcndef::Request r = request(message ? osc::mfcndef::Kind::Write : osc::mfcndef::Kind::Protect, blocks);
    if (message)
        r.message = ::message("PETG");
    r.protection = osc::mfc::Protection(protection);
    r.newKeyB = hex(KeyTwo);
    r.keyBCandidates = {hex(KeyOne)};
    FakeClassic whole = start;
    QVERIFY(Device(&whole).run(r).ok);
    int parts = 0;
    for (int at = 1, sent = at; sent >= at; ++at) {
        for (const bool forGood : {false, true}) {
            FakeClassic tag = start;
            bool part = false, gone = false;
            int end = -1; // of the command before
            sent = 0;
            Device d([&](const QJsonObject &o) {
                if (o.value(u"cmd"_s) == u"mfcwrite"_s) {
                    const int last = o.value(u"end"_s).toInt(-2);
                    if (++sent == at)
                        gone = part = last >= 0 && last == end;
                    else if (!forGood)
                        gone = false;
                    end = last;
                }
                return gone ? QJsonObject{{u"status"_s, u"error"_s}, {u"code"_s, u"no_tag"_s}} : tag.handle(o);
            });
            d.splits = true;
            const osc::mfcndef::Outcome o = d.run(r);
            const QByteArray where = "part " + QByteArray::number(at) + ": " + QByteArray::fromStdString(d.lines.back());
            QVERIFY2(o.ok == !(part && forGood), where.constData());
            QCOMPARE(o.code, std::string(o.ok ? "" : "write_failed"));
            QVERIFY2(!o.ok || tag.memory == whole.memory, where.constData());
            QVERIFY(o.ok || o.error.render() == "No tag on the reader.");
            parts += part ? 1 : 0;
        }
    }
    QCOMPARE(parts > 0, message); // single trailers fit
}

// Nothing is sent before a login
void TestCoreFlow::ndefFirstLoginRefused()
{
    FakeClassic start(64);
    QVERIFY(Device(&start).run(request(osc::mfcndef::Kind::Write)).ok);
    osc::mfcndef::Request r = request(osc::mfcndef::Kind::Write);
    r.message = message("PETG");
    // Then no tag, or no key fits
    for (const bool gone : {true, false}) {
        for (const int block : {4, 20}) {
            FakeClassic tag = start;
            int refused = 0;
            Device d([&](const QJsonObject &o) {
                const int first = o.value(u"block"_s).toInt();
                const int blocks = int(o.value(u"data"_s).toString().size() / 32);
                if (o.value(u"cmd"_s) != u"mfcwrite"_s || block < first || block >= first + blocks)
                    return tag.handle(o);
                if (++refused > 1 && gone)
                    return QJsonObject{{u"status"_s, u"error"_s}, {u"code"_s, u"no_tag"_s}};
                QJsonObject before = o;
                before[u"data"_s] = o.value(u"data"_s).toString().left((block - first) * 32);
                return block > first && !tag.handle(before).isEmpty() ? loginFailed(block) : loginFailed(first);
            });
            const osc::mfcndef::Outcome o = d.run(r);
            QVERIFY(!o.ok && refused > 1);
            const bool untouched = block == 4;
            QCOMPARE(tag.memory == start.memory, untouched);
            QCOMPARE(o.code, std::string(!untouched ? "write_failed" : gone ? "no_tag" : "auth_failed"));
            QCOMPARE(o.error.render(), std::string(gone        ? "No tag on the reader."
                                                   : untouched ? "The sector does not accept the key."
                                                               : "Sector 5 does not accept the key. The tag may be partly "
                                                                 "written; write it again."));
        }
    }
}

// A readable key B logs in, nothing more
void TestCoreFlow::ndefRepeatStartsWithFirstKey()
{
    FakeClassic start(64);
    start.sectorsLeft = 4;
    QVERIFY(!Device(&start).run(request(osc::mfcndef::Kind::Write)).ok);
    start.sectorsLeft = -1;
    QCOMPARE(start.keyA(8), mfc::transportKey());
    FakeClassic whole = start;
    QVERIFY(Device(&whole).run(request(osc::mfcndef::Kind::Write)).ok);
    for (const bool forGood : {false, true}) {
        FakeClassic tag = start;
        int refused = 0, others = 0;
        Device d([&](const QJsonObject &o) {
            const int first = o.value(u"block"_s).toInt();
            if (o.value(u"cmd"_s) != u"mfcwrite"_s || first != 20)
                return tag.handle(o);
            if (o.value(u"keyb"_s).toBool()) {
                ++others;
                return tag.handle(o);
            }
            return forGood || refused < 2 ? (++refused, loginFailed(first)) : tag.handle(o);
        });
        const osc::mfcndef::Outcome o = d.run(request(osc::mfcndef::Kind::Write));
        QVERIFY(others > 0);
        QCOMPARE(refused, forGood ? 4 : 2);
        QVERIFY2(o.ok == !forGood, d.lines.back().c_str());
        QCOMPARE(tag.memory == whole.memory, !forGood);
        QVERIFY(!forGood || o.code == "write_failed");
    }
}

void TestCoreFlow::ndefWriteRefused()
{
    for (const bool stored : {false, true}) {
        FakeClassic tag(64);
        Device d(&tag);
        osc::mfcndef::Request r = request(osc::mfcndef::Kind::Write);
        r.protection = osc::mfc::Protection::Password;
        r.newKeyB = hex(KeyOne);
        QVERIFY(d.run(r).ok);
        r = request(osc::mfcndef::Kind::Protect);
        r.keyBCandidates = {hex(KeyOne)};
        tag.writes = 0;
        tag.failBlock = 43;
        tag.failTimes = 2;
        tag.failStores = stored;
        d.lines.clear();
        const osc::mfcndef::Outcome o = d.run(r);
        QVERIFY(!o.ok);
        QCOMPARE(d.lines.back(), std::string("job write_failed: Writing failed."));
        // Stored: the old key fails twice
        QCOMPARE(tag.writes, 10 + (stored ? 3 : 1));
        QCOMPARE(tag.keyB(9), mfc::transportKey());
        QCOMPARE(tag.keyB(11), QByteArray::fromHex(KeyOne));
        // The next run finishes it
        QVERIFY(d.run(r).ok);
        for (int s = 0; s < 16; ++s)
            QCOMPARE(tag.keyB(s), mfc::transportKey());
    }
    // The job never repeats a final trailer
    for (const auto &code : {u"write_failed"_s, u"verify_failed"_s, u"tag_lost"_s}) {
        FakeClassic tag(64);
        Device d(&tag);
        osc::mfcndef::Request r = request(osc::mfcndef::Kind::Write);
        QVERIFY(d.run(r).ok);
        r.protection = osc::mfc::Protection::Lock;
        d.commands = 0;
        d.failAt = 2 + 16 + 2 + 3; // directory, bits, keys, data
        d.broken = [&code](osc::mfcndef::Job *job) {
            return job->reply(corebridge::toReply({{u"status"_s, u"error"_s}, {u"code"_s, code}, {u"block"_s, 19}}));
        };
        const osc::mfcndef::Outcome o = d.run(r);
        QVERIFY(!o.ok && o.lockIncomplete);
        QCOMPARE(count(d.lines, "> mfcwrite block 19 "), 1);
    }
}

void TestCoreFlow::ndefRepeatStops_data()
{
    QTest::addColumn<QByteArray>("answer"); // error code
    QTest::addColumn<QString>("text");
    QTest::newRow("no tag") << "no_tag"_ba << u"No tag on the reader."_s;
    QTest::newRow("tag lost") << "tag_lost"_ba << u"The tag was lost during the command."_s;
    QTest::newRow("several tags") << "several_tags"_ba << u"Several tags on the reader. Leave only one."_s;
    QTest::newRow("in use") << "busy"_ba << u"The reader is in use on its own screen or by another program."_s;
    QTest::newRow("other error") << "read_failed"_ba << u"Reading failed."_s;
    QTest::newRow("failed again") << "write_failed"_ba << u"Writing failed."_s;
    QTest::newRow("no answer") << "silent"_ba << u"The reader did not answer."_s;
    QTest::newRow("not sent") << "notsent"_ba << u"The reader did not accept the command."_s;
}

// What follows on the repeated write
void TestCoreFlow::ndefRepeatStops()
{
    QFETCH(QByteArray, answer);
    QFETCH(QString, text);
    FakeClassic start(64);
    osc::mfcndef::Request r = request(osc::mfcndef::Kind::Write);
    r.protection = osc::mfc::Protection::Password;
    r.newKeyB = hex(KeyOne);
    QVERIFY(Device(&start).run(r).ok);
    r = request(osc::mfcndef::Kind::Protect);
    r.keyBCandidates = {hex(KeyOne)};
    for (const bool stored : {false, true}) {
        FakeClassic tag = start;
        tag.writes = 0;
        tag.failBlock = 7; // the first write
        tag.failTimes = 1;
        tag.failStores = stored;
        Device d([&](const QJsonObject &o) {
            const QJsonObject reply = tag.handle(o);
            if (tag.failTimes == 0 && d.failAt == INT_MAX)
                d.failAt = d.commands;
            return reply;
        });
        d.failAt = INT_MAX;
        d.broken = [&](osc::mfcndef::Job *job) {
            return answer == "silent"    ? job->noAnswer()
                   : answer == "notsent" ? job->notSent()
                                         : job->reply(reply("error", answer.constData()));
        };
        const osc::mfcndef::Outcome o = d.run(r);
        QVERIFY(!o.ok);
        QCOMPARE(o.code, std::string("write_failed"));
        QCOMPARE(QString::fromStdString(o.error.render()), text);
        QCOMPARE(tag.writes, 1);
        // The next run finishes it
        QVERIFY(Device(&tag).run(r).ok);
        for (int s = 0; s < 16; ++s)
            QCOMPARE(tag.keyB(s), mfc::transportKey());
    }
}

void TestCoreFlow::ndefLoginFailsOnce()
{
    osc::mfcndef::Request open = request(osc::mfcndef::Kind::Protect, 256);
    open.keyBCandidates = {hex(KeyOne)};
    for (int sector = 0; sector < 40; ++sector) {
        FakeClassic tag(256);
        Device d(&tag);
        osc::mfcndef::Request r = request(osc::mfcndef::Kind::Write, 256);
        r.protection = osc::mfc::Protection::Password;
        r.newKeyB = hex(KeyOne);
        QVERIFY(d.run(r).ok);
        tag.deafSector = sector;
        tag.deafKeyB = true;
        tag.deafTimes = 1;
        const osc::mfcndef::Outcome o = d.run(open);
        QCOMPARE(tag.deafTimes, 0);
        QVERIFY2(o.ok && o.keptMad.empty(), d.lines.back().c_str());
        for (int s = 0; s < 40; ++s)
            QCOMPARE(tag.keyB(s), mfc::transportKey());
    }
    // A foreign directory key costs one more round
    FakeClassic tag(64);
    Device d(&tag);
    d.run(request(osc::mfcndef::Kind::Write));
    tag.setTrailer(0, tag.keyA(0), tag.access(0), 0xC1, QByteArray::fromHex("A5A4A3A2A1A0"));
    d.lines.clear();
    QCOMPARE(d.run(open = request(osc::mfcndef::Kind::Write)).keptMad, std::vector<int>{0});
    QCOMPARE(count(d.lines, "> mfcread block 3 "), 2);
}

// Tags whose first reads meet a failed login
enum class Found { Blank, HalfFormatted, Formatted, HalfLocked };

FakeClassic foundTag(Found found, int blocks)
{
    FakeClassic tag(blocks);
    osc::mfcndef::Request r = request(osc::mfcndef::Kind::Write, blocks);
    if (found == Found::HalfFormatted)
        tag.sectorsLeft = 3;
    if (found == Found::HalfLocked) {
        r.protection = osc::mfc::Protection::Lock;
        tag.sectorsLeft = mfc::sectorCount(blocks) + 3;
    }
    if (found != Found::Blank)
        Device(&tag).run(r);
    tag.sectorsLeft = -1;
    return tag;
}

osc::mfcndef::Request foundRequest(Found found, bool write, int blocks)
{
    osc::mfcndef::Request r = request(write ? osc::mfcndef::Kind::Write : osc::mfcndef::Kind::Read, blocks);
    if (found == Found::HalfLocked)
        r.protection = osc::mfc::Protection::Lock;
    return r;
}

void TestCoreFlow::ndefReadLoginFailsOnce_data()
{
    QTest::addColumn<int>("found");
    QTest::addColumn<bool>("write");
    QTest::addColumn<int>("blocks");
    for (const int blocks : {64, 256}) {
        const auto row = [blocks](const char *name) -> QTestData & { return QTest::addRow("%d blocks: %s", blocks, name); };
        row("format") << int(Found::Blank) << true << blocks;
        row("format, stopped before") << int(Found::HalfFormatted) << true << blocks;
        row("write") << int(Found::Formatted) << true << blocks;
        row("finish the lock") << int(Found::HalfLocked) << true << blocks;
        row("read") << int(Found::Formatted) << false << blocks;
    }
}

// Every read once fails, login or data
void TestCoreFlow::ndefReadLoginFailsOnce()
{
    QFETCH(int, found);
    QFETCH(bool, write);
    QFETCH(int, blocks);
    const FakeClassic start = foundTag(Found(found), blocks);
    const osc::mfcndef::Request r = foundRequest(Found(found), write, blocks);
    FakeClassic whole = start;
    whole.reads = 0;
    const osc::mfcndef::Outcome good = Device(&whole).run(r);
    QVERIFY2(good.ok, good.error.render().c_str());
    QCOMPARE(good.message, write ? osc::Bytes() : message());
    QVERIFY(whole.reads > 1);
    for (int i = 0; i < 2 * whole.reads; ++i) {
        const int at = i / 2;
        FakeClassic tag = start;
        int reads = 0;
        Device d([&](const QJsonObject &o) {
            const int block = o.value(u"block"_s).toInt();
            const bool fails = o.value(u"cmd"_s) == u"mfcread"_s && reads++ == at;
            return !fails ? tag.handle(o) : i % 2 ? readFailed(block) : loginFailed(block);
        });
        const osc::mfcndef::Outcome o = d.run(r);
        QVERIFY(reads > at);
        QVERIFY2(o.ok && o.keptMad.empty(), qPrintable(u"read %1: "_s.arg(at) + QString::fromStdString(d.lines.back())));
        QCOMPARE(o.message, good.message);
        QVERIFY(o.protection == good.protection);
        QVERIFY(tag.memory == whole.memory);
    }
}

void TestCoreFlow::ndefReadLoginRefused_data()
{
    QTest::addColumn<int>("found");
    QTest::addColumn<bool>("write");
    QTest::addColumn<int>("blocks");
    QTest::addColumn<int>("block"); // its login fails
    QTest::addColumn<QByteArray>("key");
    QTest::addColumn<QString>("code");
    QTest::addColumn<QString>("text");
    const QByteArray mad = corebridge::toQByteArray(osc::mfc::madKeyA()), ndef = mfc::ndefKeyA(),
                     blank = mfc::transportKey();
    const auto row = [](const char *name, Found found, bool write, int blocks, int block, const QByteArray &key,
                        const QString &code, const QString &text) {
        QTest::newRow(name) << int(found) << write << blocks << block << key << code << text;
    };
    const QString foreign = u"OmniSpool cannot format this tag: sector %1 has an unknown key."_s;
    const QString mad2 = u"MAD2 (sector 16) does not accept the MAD key."_s;
    const QString refused = u"Authentication failed."_s;
    row("read, directory", Found::Formatted, false, 64, 1, mad, u"no_data"_s, u"The tag holds no OpenSpool data."_s);
    row("read, second directory", Found::Formatted, false, 256, 64, mad, u"auth_failed"_s, mad2);
    row("read, data", Found::Formatted, false, 64, 4, ndef, u"auth_failed"_s,
        u"Sector 1 does not accept the NDEF key."_s);
    row("write, directory", Found::Formatted, true, 64, 1, mad, u"not_possible"_s, foreign.arg(0));
    row("write, second directory", Found::Formatted, true, 256, 64, mad, u"auth_failed"_s, mad2);
    row("write, access bits", Found::Formatted, true, 64, 7, ndef, u"auth_failed"_s,
        u"OmniSpool cannot read this tag: it uses other keys."_s);
    row("format, blank sector", Found::Blank, true, 64, 20, blank, u"not_possible"_s, foreign.arg(5));
    row("format, formatted sector", Found::HalfFormatted, true, 64, 7, ndef, u"not_possible"_s, foreign.arg(1));
    row("lock, data", Found::HalfLocked, true, 64, 4, ndef, u"auth_failed"_s,
        u"Sector 1 does not accept the NDEF key."_s);
    row("lock, directory", Found::HalfLocked, true, 64, 3, mad, u"auth_failed"_s, refused);
    row("lock, second directory", Found::HalfLocked, true, 256, 67, mad, u"auth_failed"_s, refused);
}

void TestCoreFlow::ndefReadLoginRefused()
{
    QFETCH(int, found);
    QFETCH(bool, write);
    QFETCH(int, blocks);
    QFETCH(int, block);
    QFETCH(QByteArray, key);
    QFETCH(QString, code);
    QFETCH(QString, text);
    FakeClassic tag = foundTag(Found(found), blocks);
    const QByteArray before = tag.memory;
    QJsonObject last;
    int asked = 0; // the same command, one after another
    Device d([&](const QJsonObject &o) {
        asked = o == last ? asked + 1 : 1;
        last = o;
        const int first = o.value(u"block"_s).toInt();
        const bool fails = o.value(u"cmd"_s) == u"mfcread"_s && first <= block
                           && block < first + o.value(u"count"_s).toInt()
                           && o.value(u"key"_s).toString() == QString::fromLatin1(key.toHex().toUpper());
        return fails ? loginFailed(block) : tag.handle(o);
    });
    const osc::mfcndef::Outcome o = d.run(foundRequest(Found(found), write, blocks));
    QVERIFY(!o.ok && !o.lockIncomplete);
    QCOMPARE(QString::fromStdString(o.error.render()), text);
    QCOMPARE(QString::fromStdString(o.code), code);
    QCOMPARE(asked, 2);
    QVERIFY(tag.memory == before);
}

void TestCoreFlow::ndefReadFails_data()
{
    QTest::addColumn<int>("found");
    QTest::addColumn<bool>("write");
    QTest::addColumn<int>("block");
    QTest::addColumn<bool>("keyB");
    QTest::newRow("read, directory") << int(Found::Formatted) << false << 1 << false;
    QTest::newRow("read, data") << int(Found::Formatted) << false << 4 << false;
    QTest::newRow("write, access bits") << int(Found::Formatted) << true << 7 << false;
    QTest::newRow("write, key B") << int(Found::Formatted) << true << 7 << true;
    QTest::newRow("format, blank sector") << int(Found::Blank) << true << 0 << false;
    QTest::newRow("lock, directory") << int(Found::HalfLocked) << true << 3 << false;
}

// Fails again and again: asked twice, nothing written
void TestCoreFlow::ndefReadFails()
{
    QFETCH(int, found);
    QFETCH(bool, write);
    QFETCH(int, block);
    QFETCH(bool, keyB);
    FakeClassic tag = foundTag(Found(found), 64);
    const QByteArray before = tag.memory;
    int asked = 0;
    Device d([&](const QJsonObject &o) {
        const bool fails = o.value(u"cmd"_s) == u"mfcread"_s && o.value(u"block"_s).toInt() == block
                           && o.value(u"keyb"_s).toBool() == keyB;
        asked += fails;
        return fails ? readFailed(block) : tag.handle(o);
    });
    const osc::mfcndef::Outcome o = d.run(foundRequest(Found(found), write, 64));
    QVERIFY(!o.ok && !o.lockIncomplete);
    QCOMPARE(o.code, std::string("read_failed"));
    QCOMPARE(o.error.render(), std::string("Reading failed."));
    QCOMPARE(asked, 2);
    QVERIFY(tag.memory == before);
}

// The second key fits, its read fails once
void TestCoreFlow::ndefFindsKeyAfterFailedRead()
{
    FakeClassic tag(64);
    osc::mfcndef::Request r = request(osc::mfcndef::Kind::Write);
    r.protection = osc::mfc::Protection::Password;
    r.newKeyB = hex(KeyOne);
    QVERIFY(Device(&tag).run(r).ok);
    bool failed = false;
    Device d([&](const QJsonObject &o) {
        const bool fails = !failed && o.value(u"cmd"_s) == u"mfcread"_s
                           && o.value(u"key"_s).toString() == QLatin1StringView(KeyOne);
        failed = failed || fails;
        return fails ? readFailed(o.value(u"block"_s).toInt()) : tag.handle(o);
    });
    osc::mfcndef::Request open = request(osc::mfcndef::Kind::Protect);
    open.keyBCandidates = {hex(KeyOne)};
    const osc::mfcndef::Outcome o = d.run(open);
    QVERIFY(failed);
    QVERIFY2(o.ok && o.keptMad.empty(), d.lines.back().c_str());
    for (int s = 0; s < 16; ++s)
        QCOMPARE(tag.keyB(s), mfc::transportKey());
}

void TestCoreFlow::analysisLoginFailsOnce()
{
    FakeClassic protectedTag(64);
    osc::mfcndef::Request r = request(osc::mfcndef::Kind::Write);
    r.protection = osc::mfc::Protection::Password;
    r.newKeyB = hex("010203040506");
    QVERIFY(Device(&protectedTag).run(r).ok);
    for (int sector = 0; sector < 16; ++sector) {
        for (const bool keyB : {false, true}) {
            FakeClassic tag = protectedTag;
            tag.reads = 0;
            tag.deafSector = sector;
            tag.deafKeyB = keyB;
            tag.deafTimes = 1;
            Device d(&tag);
            d.names.secrets["one"] = {hex("01020304"), hex("0506")};
            const osc::taganalysis::Report report = d.analyze();
            QCOMPARE(tag.deafTimes, 0);
            QVERIFY(report.content == osc::taganalysis::Content::OpenSpool);
            for (const osc::taganalysis::Sector &s : report.sectors) {
                QVERIFY2(s.opened(), qPrintable(QString::number(s.index)));
                QCOMPARE(s.keyB.key, hex("010203040506"));
            }
            QVERIFY(report.ntagRefused.empty());
        }
    }
}

// Each read of the analysis fails once
void TestCoreFlow::analysisReadFailsOnce()
{
    FakeClassic protectedTag(64);
    osc::mfcndef::Request r = request(osc::mfcndef::Kind::Write);
    r.protection = osc::mfc::Protection::Password;
    r.newKeyB = hex(KeyOne);
    QVERIFY(Device(&protectedTag).run(r).ok);
    // Data of this sector only for key B
    osc::mfc::Conditions c{3, 3, 3, 3};
    protectedTag.setTrailer(5, protectedTag.keyA(5), corebridge::toQByteArray(osc::mfc::accessBytes(c)), 0x40,
                            protectedTag.keyB(5));
    FakeClassic wrongType(64);
    wrongType.block0Writable = true;
    wrongType.sakFromBlock0 = true;
    for (const FakeClassic &start : {protectedTag, wrongType}) {
        int fails = -1, reads = 0;
        const auto analyze = [&] {
            FakeClassic tag = start;
            reads = 0;
            Device d([&](const QJsonObject &o) {
                const bool now = o.value(u"cmd"_s) == u"mfcread"_s && reads++ == fails;
                return now ? readFailed(o.value(u"block"_s).toInt()) : tag.handle(o);
            });
            d.names.secrets["one"] = {hex("01020304"), hex("0506")};
            return d.analyze();
        };
        fails = -1;
        const osc::taganalysis::Report whole = analyze();
        const int count = reads;
        QCOMPARE(whole.wrongType(), start.sakFromBlock0);
        QVERIFY(count > 0);
        for (int at = 0; at < count; ++at) {
            fails = at;
            const osc::taganalysis::Report report = analyze();
            const QByteArray where = QByteArray::number(at);
            QVERIFY2(reads == count || reads == count + 1, where); // sector 5 fails by itself
            QVERIFY2(report.content == whole.content, where);
            QCOMPARE(report.wrongTypeKey, whole.wrongTypeKey);
            QCOMPARE(report.wrongTypeKeyB, whole.wrongTypeKeyB);
            QCOMPARE(report.sectors.size(), whole.sectors.size());
            for (size_t s = 0; s < whole.sectors.size(); ++s) {
                QVERIFY2(report.sectors[s].blocks == whole.sectors[s].blocks, where);
                QVERIFY2(report.sectors[s].access == whole.sectors[s].access, where);
                QVERIFY2(report.sectors[s].keyA.key == whole.sectors[s].keyA.key, where);
                QVERIFY2(report.sectors[s].keyB.key == whole.sectors[s].keyB.key, where);
            }
        }
    }
}

// Unknown keys: how many commands an analysis takes
void TestCoreFlow::analysisAsksOnce()
{
    const QByteArray foreign = QByteArray::fromHex("A5A4A3A2A1A0");
    const auto reads = [](FakeClassic *tag, bool password, osc::taganalysis::Report *report) {
        Device d(tag);
        d.names.secrets.erase("two");
        if (!password)
            d.names.secrets.clear();
        tag->reads = 0;
        *report = d.analyze();
        return tag->reads;
    };
    // No key fits: one round of five
    FakeClassic tag(64);
    for (int s = 0; s < 16; ++s)
        tag.setTrailer(s, foreign, tag.access(s), 0x69, foreign);
    osc::taganalysis::Report report;
    QCOMPARE(reads(&tag, false, &report), 16 * 5);
    // One sector opens: the others twice
    tag.setTrailer(7, mfc::transportKey(), tag.access(7), 0x69, mfc::transportKey());
    QCOMPARE(reads(&tag, false, &report), 1 + 2 * 15 * 5);
    QVERIFY(report.sectors[7].opened() && !report.sectors[0].opened() && !report.sectors[15].opened());
    // Unknown password everywhere: one round of key B
    osc::mfcndef::Request r = request(osc::mfcndef::Kind::Write);
    r.protection = osc::mfc::Protection::Password;
    r.newKeyB = hex(KeyTwo);
    FakeClassic locked(64);
    QVERIFY(Device(&locked).run(r).ok);
    const int wrong = reads(&locked, true, &report);
    QCOMPARE(int(report.ntagRefused.size()), 1);
    for (const osc::taganalysis::Sector &s : report.sectors)
        QVERIFY(s.opened() && s.keyB.isEmpty());
    const int keysA = wrong - 16 * 4; // FF, Bambu, 00, password
    QVERIFY2(keysA >= 16 && keysA <= 16 + 4, qPrintable(QString::number(wrong)));
    // One sector with another password
    r.newKeyB = hex(KeyOne);
    r.keyBCandidates = {hex(KeyTwo)};
    QVERIFY(Device(&locked).run(r).ok);
    locked.setTrailer(9, locked.keyA(9), locked.access(9), 0x40, foreign);
    reads(&locked, true, &report);
    QVERIFY(report.sectors[9].keyB.isEmpty() && !report.sectors[8].keyB.isEmpty());
    QCOMPARE(int(report.ntagRefused.size()), 1);
}

// Bambu clone: trailers whose keys then write nothing
void TestCoreFlow::cloneWriteFailsOnce()
{
    const osc::bambu::Dump dump = original("11223344");
    for (int block = 1; block < 64; ++block) {
        for (const auto &[stored, deaf] : {std::pair(false, false), {true, false}, {false, true}, {true, true}}) {
            FakeClassic tag(64);
            tag.block0Writable = true;
            tag.failBlock = block;
            tag.failTimes = 1;
            tag.failStores = stored;
            tag.failDeafens = deaf;
            tag.deafWrite = block / 4 + 1; // and the next login
            Device d = magicDevice(&tag);
            d.clone(dump);
            QCOMPARE(tag.failTimes + tag.lostLogins, 0);
            QCOMPARE(tag.deafWrite, block / 4 < 15 ? -1 : 16);
            QVERIFY2(d.cloner.result().verified, d.lines.back().c_str());
            QCOMPARE(corebridge::toBytes(tag.memory), dump.data);
        }
    }
    // Refused for good; block 0 not written twice
    for (const auto &[block, code] : {std::pair(0, u"write_failed"_s), {5, u"write_failed"_s}, {7, u"write_failed"_s},
                                      {0, u"auth_failed"_s}}) {
        const bool login = code == u"auth_failed"_s;
        FakeClassic tag(64);
        tag.block0Writable = true;
        int sent = 0;
        const Device::Handler magic = magicTag(&tag);
        Device d([&](const QJsonObject &o) {
            const int first = o.value(u"block"_s).toInt();
            const int blocks = int(o.value(u"data"_s).toString().size() / 32);
            if (o.value(u"cmd"_s) != u"mfcwrite"_s || block < first || block >= first + blocks)
                return magic(o);
            ++sent;
            return QJsonObject{{u"status"_s, u"error"_s}, {u"code"_s, code}, {u"block"_s, block},
                               {u"message"_s, login ? u"Refused"_s : u"Write failed"_s}};
        });
        d.clone(dump);
        QCOMPARE(d.end.code, std::string(login ? "auth_failed" : "write_failed"));
        QCOMPARE(resetHint(d.end), !login); // nothing written
        QCOMPARE(d.end.uidMayDiffer, !login);
        QCOMPARE(d.end.message.render(), std::string(login ? "Writing the clone failed: Refused"
                                                           : "Writing the clone failed: Writing failed."));
        QCOMPARE(sent, block == 0 && !login ? 1 : 2);
    }
    // One failed login at block 0
    FakeClassic tag(64);
    tag.block0Writable = true;
    int sent = 0;
    const Device::Handler magic = magicTag(&tag);
    Device d([&](const QJsonObject &o) {
        const bool block0 = o.value(u"cmd"_s) == u"mfcwrite"_s && o.value(u"block"_s).toInt() == 0;
        return block0 && ++sent == 1 ? loginFailed(0) : magic(o);
    });
    d.clone(dump);
    QCOMPARE(sent, 2);
    QVERIFY2(d.cloner.result().verified, d.lines.back().c_str());
    QCOMPARE(corebridge::toBytes(tag.memory), dump.data);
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
    QCOMPARE(o.error.render(), std::string("OmniSpool cannot write this tag: a key of sector 0 is not known."));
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
                                << u"The tag holds no OpenSpool data."_s;
    QTest::newRow("read empty") << read << 1 << u"no_data"_s << u"No NDEF message on the tag."_s;
    QTest::newRow("read bad directory") << read << 2 << u"invalid_data"_s << u"MAD: checksum wrong."_s;
    QTest::newRow("write bad directory") << write << 2 << u"not_possible"_s << u"MAD: checksum wrong."_s;
    QTest::newRow("read odd sector") << read << 3 << u"auth_failed"_s << u"Sector 5 does not accept the NDEF key."_s;
    QTest::newRow("write odd sector") << write << 3 << u"password_needed"_s
                                      << u"The tag is protected with a password that is not known. Enter the tag password."_s;
    QTest::newRow("write foreign blank") << write << 4 << u"not_possible"_s
                                         << u"OmniSpool cannot format this tag: sector 5 has an unknown key."_s;
    QTest::newRow("write odd access") << write << 5 << u"not_possible"_s
                                      << u"OmniSpool cannot format this tag: sector 5 is in use."_s;
    QTest::newRow("write odd NDEF access") << write << 6 << u"not_possible"_s
                                           << u"This tag is write-protected and cannot be written."_s;
    QTest::newRow("write no key") << write << 7 << u"not_possible"_s
                                  << u"OmniSpool cannot format this tag: sector 0 has an unknown key."_s;
    QTest::newRow("write other application")
        << write << 8 << u"not_possible"_s
        << u"Another application uses this tag; OmniSpool does not overwrite it."_s;
    QTest::newRow("write other layout")
        << write << 9 << u"not_possible"_s
        << u"The tag is formatted differently; OmniSpool cannot write it."_s;
    QTest::newRow("write one locked sector") << write << 10 << u"not_possible"_s
                                             << u"This tag is write-protected and cannot be written."_s;
    QTest::newRow("write no directory, locked sector") << write << 11 << u"not_possible"_s
                                                       << u"The tag is locked (read-only) for good."_s;
    QTest::newRow("write no directory, odd access")
        << write << 12 << u"not_possible"_s
        << u"OmniSpool cannot format this tag: sector 5 has an unknown key."_s;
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
    QTest::newRow("blank check") << 2 << false << 0 << u"no_tag"_s << u"No tag on the reader."_s;
    QTest::newRow("blank check, busy") << 2 << false << 3 << u"busy"_s << busy;
    // First write: only what reached the tag counts
    QTest::newRow("write") << 3 << false << 0 << u"no_tag"_s << u"No tag on the reader."_s;
    QTest::newRow("write, silent") << 3 << false << 2 << u"write_failed"_s << silent;
    QTest::newRow("write, busy") << 3 << false << 3 << u"busy"_s << busy;
    QTest::newRow("access bits") << 1 << true << 0 << u"no_tag"_s << u"No tag on the reader."_s;
    QTest::newRow("access bits, key") << 1 << true << 4 << u"auth_failed"_s << u"OmniSpool cannot read this "
                                                                                "tag: it uses other keys."_s;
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
        job->reply(reply("error", "auth_failed")); // asked again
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
    // Neither does a late timeout after locking
    FakeClassic locked(64);
    Device d(&locked);
    osc::mfcndef::Request lock = request(osc::mfcndef::Kind::Write);
    lock.protection = osc::mfc::Protection::Lock;
    QVERIFY(d.run(lock).ok);
    for (const osc::JobNext &late : {d.job.noAnswer(), d.job.notSent()})
        QVERIFY(late.kind == JobDo::Failed && late.code.empty() && late.error.isEmpty());
    QVERIFY(d.job.outcome().ok && d.job.outcome().code.empty() && !d.job.outcome().lockIncomplete);
    // An unexpected block is no written sector
    FakeClassic tag(64);
    const auto firstWrite = [&] {
        job.start(request(osc::mfcndef::Kind::Write));
        job.reply(reply("error", "auth_failed"));
        job.reply(reply("error", "auth_failed"));
        return job.reply(corebridge::toReply(
            tag.handle({{u"cmd"_s, u"mfcread"_s}, {u"block"_s, 0}, {u"count"_s, 64}, {u"key"_s, u"FFFFFFFFFFFF"_s}})));
    };
    for (const auto &code : {u"auth_failed"_s, u"write_failed"_s, u"verify_failed"_s, u"tag_lost"_s}) {
        osc::JobNext n = firstWrite();
        QCOMPARE(osc::stringAt(n.command, "cmd"), std::string("mfcwrite"));
        QCOMPARE(n.quiet, (std::vector<std::string>{"auth_failed", "write_failed", "verify_failed", "tag_lost"}));
        const int first = osc::intAt(n.command, "block");
        const int end = first + int(osc::stringAt(n.command, "data").size() / 32);
        QVERIFY(first > 2);
        for (const int block : {2, first - 1, first, end - 1, end, end + 1, 1000}) {
            firstWrite();
            n = job.reply(corebridge::toReply({{u"status"_s, u"error"_s}, {u"code"_s, code}, {u"block"_s, block}}));
            if (block >= first && block < end) {
                QCOMPARE(n.kind, JobDo::Send);
                continue;
            }
            QCOMPARE(n.error.render(), std::string("The reader reported an unexpected block."));
            QCOMPARE(n.code, std::string("write_failed"));
        }
    }
}

// The result names what was written
void TestCoreFlow::notSentAfterWriting()
{
    const std::string why = "The reader did not accept the command.";
    // OpenSpool
    FakeNtag ntag(u"NTAG215"_s);
    Device n(&ntag);
    n.names.secrets["one"] = {hex("01020304"), hex("0506")};
    n.cut = "> ntagwrite";
    QVERIFY(n.write({data(), Protection::Password, "one", false}));
    QCOMPARE(n.lines.back(), std::string("failed busy: "));
    for (const auto &[cut, protection] : {std::pair{"> ntagprotect", Protection::Password},
                                          std::pair{"> ntaglock", Protection::Lock},
                                          std::pair{"> ntagunprotect", Protection::None}}) {
        n.cut.clear();
        if (protection == Protection::None)
            QVERIFY(n.write({data(), Protection::Password, "one", false}));
        n.cut = cut;
        QVERIFY(n.write({data(), protection, "one", false}));
        QCOMPARE(n.lines.back(), "failed protect_failed: The data is written, but the protection could not be changed: " + why);
        QVERIFY(!resetHint(n.end)); // the tag is fine
    }
    QVERIFY(n.write({{}, Protection::Keep, "one", true}));
    QCOMPARE(n.lines.back(), std::string("failed busy: ")); // nothing changed
    // Bambu clone
    FakeClassic magic(64);
    magic.gen4 = true;
    Device b = magicDevice(&magic);
    b.cut = "> bamburead";
    b.clone(original("11223344"));
    QCOMPARE(b.end.code, std::string("verify_failed"));
    b.cut = "> mfcwprobe";
    b.clone(original("11223344"));
    QVERIFY(b.end.kind == Do::Finished);
    QVERIFY(b.cloner.result().verified);
    QVERIFY(b.cloner.result().ams == osc::bambu::Ams::NoResult);
    // OpenPrintTag: first command, then after the first block
    const TagV tag = fake::slix2();
    FakeReaderV reader({tag});
    Device o = nfcVDevice(&reader);
    o.cut = " 21";
    QVERIFY(o.write(pla()));
    QCOMPARE(o.lines.back(), std::string("failed busy: "));
    QCOMPARE(tag->writes, 0);
    o.cut = " 2103";
    QVERIFY(o.write(pla()));
    QVERIFY(tag->writes > 0);
    QCOMPARE(o.end.code, std::string("write_failed"));
    QVERIFY(o.end.message.render().find(why) != std::string::npos);
    QVERIFY(o.end.hint == osc::FlowNext::Hint::Analyse);
    // Before the first lock command nothing is locked
    osc::opt::Request lock = pla();
    lock.protection = Protection::Lock;
    o.cut = " 22";
    QVERIFY(o.write(lock));
    QCOMPARE(o.lines.back(), "failed protect_failed: The data is written, the protection is not: " + why + " Write the tag again.");
    o.cut = " 2205";
    QVERIFY(o.write(lock));
    QCOMPARE(o.end.code, std::string("lock_incomplete"));
}

void TestCoreFlow::readTags()
{
    FakeNtag ntag(u"NTAG215"_s);
    Device d(&ntag);
    QVERIFY(d.write({data(), Protection::Keep, {}, false}));
    osc::openspool::ReadFlow flow(corebridge::parseJsonObject);
    d.lines.clear();
    osc::FlowNext n = d.read(&flow);
    QVERIFY(n.kind == Do::Finished && n.code.empty());
    QCOMPARE(d.lines[0], std::string("> select"));
    QCOMPARE(d.lines[1], std::string("log: Checking the tag ... (place the tag on the reader)"));
    QCOMPARE(d.lines[2], std::string("> ntagread uid 04A1B2C3D4E5F6"));
    QCOMPARE(d.lines[3], std::string("log: OpenSpool data read."));
    // The user learns about a protection
    const std::string password = "log: Protected with a password.", locked = "log: Locked for good.";
    QVERIFY(!contains(d.lines, password) && !contains(d.lines, locked));
    ntag.auth0 = 4;
    d.lines.clear();
    QVERIFY(d.read(&flow).kind == Do::Finished);
    QVERIFY(contains(d.lines, password));
    ntag.lock = QByteArray::fromHex("0F00000000");
    ntag.cc[3] = 0x0F;
    d.lines.clear();
    QVERIFY(d.read(&flow).kind == Do::Finished);
    QVERIFY(contains(d.lines, locked) && !contains(d.lines, password));
    QCOMPARE(flow.result().data.type, std::string("PLA"));
    QCOMPARE(flow.result().data.maxTemp, 230);
    QCOMPARE(flow.result().message, message());
    QCOMPARE(flow.result().identity.uid, std::string("04A1B2C3D4E5F6"));
    QCOMPARE(flow.result().ntag.type, std::string("NTAG215"));
    QVERIFY(!flow.result().protectionKnown);
    // MIFARE Classic, each protection
    const std::vector<std::pair<Protection, const char *>> cases{
        {Protection::None, ""},
        {Protection::Password, "log: Protected with a password."},
        {Protection::Lock, "log: Locked for good."}};
    for (const auto &c : cases) {
        FakeClassic classic(64);
        Device e(&classic);
        QVERIFY(e.write({data("PETG"), c.first, "one", false}));
        e.lines.clear();
        n = e.read(&flow);
        QVERIFY(n.kind == Do::Finished);
        for (const std::string &line : {password, locked})
            QCOMPARE(contains(e.lines, line), line == c.second);
        QVERIFY(flow.result().protectionKnown);
        QCOMPARE(int(flow.result().protection), int(c.first == Protection::None       ? osc::mfc::Protection::None
                                                    : c.first == Protection::Password ? osc::mfc::Protection::Password
                                                                                      : osc::mfc::Protection::Lock));
        QCOMPARE(flow.result().data.type, std::string("PETG"));
        QVERIFY(flow.result().ntag.uid.empty()); // nothing left of the last read
    }
    // NDEF formatted, no message in it
    FakeClassic blank(64);
    Device e(&blank);
    QVERIFY(e.write({data("PETG"), Protection::None, {}, false}));
    blank.memory.replace(4 * 16, 3, QByteArray::fromHex("0300FE"));
    n = e.read(&flow);
    QVERIFY(n.kind == Do::Failed);
    QCOMPARE(n.code, std::string("no_data"));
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
                          << u"OpenSpool needs a MIFARE Classic tag with 1K or 4K."_s << false;
    QTest::newRow("DESFire") << u"select"_s << tag("04112233445566", "20", "MIFARE_DESFIRE") << u"wrong_tag"_s
                             << u"OpenSpool needs an NTAG21x or a MIFARE Classic 1K/4K tag."_s << false;
    QTest::newRow("no NTAG data") << u"ntagread"_s << R"({"status":"ok"})"_ba << u"unexpected_reply"_s
                                  << u"Unexpected answer from the reader (NTAG data)."_s << false;
    QTest::newRow("NTAG error") << u"ntagread"_s << R"({"status":"error","code":"read_failed","message":"bad"})"_ba
                                << u"read_failed"_s << u"bad"_s << true;
    // Known as an NTAG215: the reader's own text
    QTest::newRow("NTAG not told") << u"ntagread"_s << R"({"status":"error","code":"wrong_tag","message":"bad"})"_ba
                                   << u"wrong_tag"_s << u"bad"_s << true;
    QTest::newRow("empty") << u""_s << QByteArray() << u"no_data"_s
                           << u"The tag holds no OpenSpool data."_s << false;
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
    // Another Type 2 tag
    osc::openspool::ReadFlow other(corebridge::parseJsonObject);
    other.start();
    osc::FlowNext next = other.reply(corebridge::toReply(
        QJsonObject{{u"status"_s, u"ok"_s}, {u"uid"_s, u"04A1B2C3D4E5F6"_s}, {u"sak"_s, u"00"_s}}));
    QVERIFY(next.kind == Do::Send && next.quiet == std::vector<std::string>{"wrong_tag"});
    next = other.reply(reply("error", "wrong_tag"));
    QCOMPARE(next.code, std::string("wrong_tag"));
    QCOMPARE(next.message.render(), std::string("OpenSpool needs an NTAG21x or a MIFARE Classic 1K/4K tag."));
    QVERIFY(!next.readerError);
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
    const osc::FlowNext silent = flow.noAnswer();
    QCOMPARE(silent.code, std::string("no_answer"));
    QCOMPARE(silent.message.render(), std::string("The reader did not answer."));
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
    QVERIFY(d.write({data(), Protection::Keep, {}, false}));
    COMPARE_LINES(d.lines, {
        "> select",
        "> ntagread uid 04A1B2C3D4E5F6",
        "> ntagwrite page 4 uid 04A1B2C3D4E5F6 data " + std::to_string((message().size() + 3 + 3) / 4 * 4),
        "log: Keep the tag on the reader until writing is done.",
        "log: OpenSpool data written.",
        "finished: OpenSpool data written.",
    });
    QVERIFY(d.protection == Protection::None && d.end.code.empty());
    // Nothing to remove
    d.lines.clear();
    QVERIFY(d.write({data(), Protection::None, {}, false}));
    QVERIFY(d.end.kind == Do::Finished && d.protection == Protection::None);
    QCOMPARE(count(d.lines, "> ntagunprotect"), 0);
    // Locked after the check
    d.afterCheck = [&tag] { tag.lock = QByteArray::fromHex("0F00000000"); };
    const int writes = tag.writes;
    QVERIFY(d.write({data(), Protection::Keep, {}, false}));
    QCOMPARE(d.end.code, std::string("not_possible"));
    QVERIFY(!resetHint(d.end));
    QCOMPARE(tag.writes, writes);
    // Not formatted yet: with the capability container
    FakeNtag raw(u"NTAG215"_s);
    raw.cc = QByteArray(4, 0);
    Device e(&raw);
    QVERIFY(e.write({data(), Protection::Keep, {}, false}));
    QCOMPARE(raw.cc, QByteArray::fromHex("E1103E00"));
    QCOMPARE(count(e.lines, "ask"), 1);
    QCOMPARE(count(e.lines, "ask ntag-cc"), 1);
}

// After the end nothing holds the digits
void TestCoreFlow::wipesPasswords()
{
    FakeClassic classic(64);
    Device c(&classic);
    QVERIFY(c.write({data(), Protection::Password, "one", false}));
    QVERIFY(c.write({data(), Protection::Password, "two", false}));
    QCOMPARE(c.flow.request().newKeyB, c.names.secrets["two"].first + c.names.secrets["two"].second);
    QVERIFY(!c.flow.request().keyBCandidates.empty());
    c.flow.wipePasswords();
    c.job.wipeKeys();
    QVERIFY(c.flow.request().newKeyB.empty());
    QVERIFY(c.flow.request().keyBCandidates.empty());
    QVERIFY(c.job.outcome().ok);
    // Used again
    QVERIFY(c.write({data(), Protection::Password, "one", false}));
    QVERIFY(c.end.kind == Do::Finished);
    // Reset plans of both kinds
    FakeNtag ntag(u"NTAG215"_s);
    Device n(&ntag);
    QVERIFY(n.write({data(), Protection::Password, "one", false}));
    for (Device *d : {&c, &n}) {
        osc::tagreset::Flow flow;
        flow.start({});
        QVERIFY(flow.check(d->analyze()).empty());
        const osc::tagreset::Plan &plan = flow.plan();
        QCOMPARE(plan.classic.keysB.empty(), d == &n);
        QCOMPARE(plan.sequence.empty(), d == &c);
        osc::tagreset::Job job;
        QVERIFY(job.start(plan).kind == JobDo::Send);
        flow.wipePasswords();
        job.wipePasswords();
        QVERIFY(plan.classic.keysB.empty());
        QVERIFY(plan.sequence.empty());
        QVERIFY(!plan.possible());
    }
}

void TestCoreFlow::writeNtagPassword()
{
    FakeNtag tag(u"NTAG215"_s);
    Device d(&tag);
    QVERIFY(!d.write({data(), Protection::Password, {}, false}));
    COMPARE_LINES(d.lines, {"invalid: Choose or create a password first."});
    d.lines.clear();
    QVERIFY(d.write({data(), Protection::Password, "one", false}));
    QVERIFY(d.protection == Protection::Password);
    QCOMPARE(tag.pwd, QByteArray::fromHex("01020304"));
    QCOMPARE(tag.auth0, 2);
    QVERIFY(contains(d.lines, "> ntagprotect uid 04A1B2C3D4E5F6 newpwd 01020304 pack 0506"));
    QCOMPARE(d.lines.back(), std::string("finished: Tag protected with password \"one\" (saved)."));
    QCOMPARE(d.names.saved["04A1B2C3D4E5F6"], std::string("one"));
    // Kept, with the saved one
    d.lines.clear();
    QVERIFY(d.write({data("ABS"), Protection::Keep, {}, false}));
    QVERIFY(d.protection == Protection::Password);
    QVERIFY(contains(d.lines, "fetch one"));
    QVERIFY(count(d.lines, "> ntagwrite page 4 uid 04A1B2C3D4E5F6 pwd 01020304 data ") == 1);
    // Changed: old one writes, new one protects
    d.lines.clear();
    QVERIFY(d.write({data(), Protection::Password, "two", false}));
    QVERIFY(contains(d.lines, "> ntagprotect uid 04A1B2C3D4E5F6 pwd 01020304 newpwd 11223344 pack 5566"));
    QCOMPARE(d.names.saved["04A1B2C3D4E5F6"], std::string("two"));
    // Unknown tag: the chosen one is tried
    d.names.saved.clear();
    d.lines.clear();
    QVERIFY(d.write({data(), Protection::Keep, "two", false}));
    QVERIFY(d.end.kind == Do::Finished);
    d.lines.clear();
    QVERIFY(d.write({data(), Protection::Keep, {}, false}));
    QCOMPARE(d.lines.back(), std::string("failed password_needed: The tag is password-protected. Choose its password and try again."));
    d.lines.clear();
    QVERIFY(d.write({data(), Protection::Keep, "one", false}));
    QCOMPARE(d.lines.back(), std::string("failed password_needed: The password does not fit this tag; nothing written."));
    QVERIFY(!resetHint(d.end));
    // Removed
    d.lines.clear();
    QVERIFY(d.write({data(), Protection::None, "two", false}));
    QVERIFY(d.protection == Protection::None);
    QVERIFY(contains(d.lines, "> ntagunprotect uid 04A1B2C3D4E5F6 pwd 11223344"));
    QCOMPARE(tag.auth0, 0xFF);
    QVERIFY(d.names.saved.empty());
    // Not saved: digits must be written down
    d.names.unsaved = {"one"};
    d.names.saved["04A1B2C3D4E5F6"] = "two";
    QVERIFY(d.write({data(), Protection::Password, "one", false}));
    QCOMPARE(d.lines.back(),
             std::string("finished: Tag protected with password \"one\". It is not saved: write down all 12 digits."));
    QVERIFY(d.names.saved.empty());
    // New password not available: data is written
    FakeNtag other(u"NTAG215"_s);
    Device e(&other);
    QVERIFY(e.write({data(), Protection::Password, "gone", false}));
    QCOMPARE(e.lines.back(), std::string("failed protect_failed: The data is written, but the protection could not be "
                                         "changed: Password unknown."));
    QVERIFY(!resetHint(e.end)); // the tag is fine
    QCOMPARE(other.writes, 1);
}

// A TigerTag+ signature goes with any write
void TestCoreFlow::writeOverCertified()
{
    osc::taganalysis::Report report;
    report.identity.uid = report.ntag.uid = "04B1C2D3E4F506";
    report.identity.type = "ULTRALIGHT_NTAG";
    report.identity.getver = "0004040201001103"; // NTAG215
    report.family = osc::taganalysis::Family::Ntag;
    report.ntag.type = "NTAG215";
    report.ntag.pages = 135;
    report.ntag.lock = osc::Bytes(5, '\0');
    report.ntag.data = osc::Bytes(504, '\0');
    report.content = osc::taganalysis::Content::TigerTag;
    const auto ask = [&](Protection protection, const char *cc, const char *password) {
        Names names;
        report.ntag.cc = hex(cc);
        report.ntag.auth0 = *password ? 4 : 0xFF;
        report.ntagPassword = hex(password);
        if (*password)
            names.saved[report.identity.uid] = "one";
        osc::openspool::WriteFlow flow(&names);
        osc::Text error;
        if (!flow.start({data(), protection, {}, false}, &error) || !flow.check(report).empty())
            return osc::Question{"refused", {}, {}, {}, {}, {}};
        const osc::FlowNext next = flow.cleared();
        // A no sends nothing
        if (next.kind == Do::Ask && (flow.answered(false).code != "declined" || flow.answered(true).kind == Do::Send))
            return osc::Question{"wrote", {}, {}, {}, {}, {}};
        return next.question;
    };
    const auto has = [](const osc::Question &q, const char *text) { return q.text.render().find(text) != std::string::npos; };
    const char *formatted = "E1103E00", *raw = "00000000", *one = "010203040506";
    // Not certified: other data all the same
    for (const osc::tiger::Signature signature : {osc::tiger::Signature::None, osc::tiger::Signature::Invalid}) {
        report.tigerSignature = signature;
        const osc::Question other = ask(Protection::Keep, formatted, "");
        QCOMPARE(other.id, std::string("openspool-overwrite"));
        QCOMPARE(other.text.render(), std::string("The tag holds other data (TigerTag). It will be lost."));
        QVERIFY(other.checkText.isEmpty());
    }
    // One question names everything
    osc::Question q = ask(Protection::None, formatted, one);
    QCOMPARE(q.id, std::string("openspool-overwrite"));
    QVERIFY(has(q, "other data (TigerTag)") && has(q, "The password “one” protects"));
    q = ask(Protection::Keep, raw, "");
    QCOMPARE(q.id, std::string("ntag-cc"));
    QVERIFY(has(q, "other data (TigerTag)") && has(q, "not formatted yet"));
    q = ask(Protection::Lock, formatted, "");
    QCOMPARE(q.id, std::string("lock-permanent"));
    QVERIFY(has(q, "other data (TigerTag)") && has(q, "never be changed"));
    // Own data, empty tags, stopped writes: no question
    for (const osc::taganalysis::Content own : {osc::taganalysis::Content::Empty, osc::taganalysis::Content::OpenSpool,
                                                osc::taganalysis::Content::Unknown}) {
        report.content = own;
        QVERIFY(ask(Protection::Keep, formatted, "").id.empty());
    }
    // Other NDEF data: a record not ours
    const auto holds = [&report](std::uint8_t tnf, const char *type, const char *payload) {
        osc::Bytes data = osc::ndef::wrapTlv(osc::ndef::encodeMessage({{tnf, type, payload}}));
        data.resize(504, '\0');
        report.ntag.data = data;
        report.ntag.cc = hex("E1103E00");
    };
    report.content = osc::taganalysis::Content::Ndef;
    holds(0x01, "U", "\x04" "example.org"); // a URI record
    QCOMPARE(ask(Protection::Keep, formatted, "").id, std::string("openspool-overwrite"));
    // What our stopped write left is none
    holds(osc::ndef::TnfMimeMedia, "application/json", "{\"protocol\":\"openspool\",\"ty");
    QVERIFY(ask(Protection::Keep, formatted, "").id.empty());
    report.ntag.data = osc::Bytes(504, '\0');
    report.content = osc::taganalysis::Content::TigerTag;
    report.tigerSignature = osc::tiger::Signature::Valid;
    q = ask(Protection::Keep, formatted, "");
    QCOMPARE(q.id, std::string("tigertag-signed"));
    QVERIFY(has(q, "certified TigerTag+") && !q.checkText.isEmpty());
    // One question names everything
    q = ask(Protection::None, formatted, one);
    QCOMPARE(q.id, std::string("tigertag-signed"));
    QVERIFY(has(q, "certified TigerTag+") && has(q, "The password “one” protects"));
    q = ask(Protection::Keep, raw, "");
    QCOMPARE(q.id, std::string("ntag-cc"));
    QVERIFY(has(q, "certified TigerTag+") && has(q, "not formatted yet") && !q.checkText.isEmpty());
    q = ask(Protection::Lock, formatted, "");
    QCOMPARE(q.id, std::string("lock-permanent"));
    QVERIFY(has(q, "certified TigerTag+") && has(q, "never be changed"));
}

void TestCoreFlow::writeQuestions()
{
    const std::string uid = "04A1B2C3D4E5F6";
    const auto has = [](const Device &d, const char *text) { return d.asked.text.render().find(text) != std::string::npos; };
    const char *cc = "not formatted yet", *named = "The password “one” protects", *generic = "A password protects";
    enum Tag { Plain, Raw, Protected, RawProtected };
    const auto ntag = [](Tag kind) {
        FakeNtag tag(u"NTAG215"_s);
        if (kind == Raw || kind == RawProtected)
            tag.cc = QByteArray(4, '\0');
        if (kind == Protected || kind == RawProtected) {
            tag.pwd = QByteArray::fromHex("01020304"); // "one"
            tag.auth0 = 2;
        }
        return tag;
    };
    struct Case
    {
        Tag tag;
        Protection protection;
        std::vector<std::string> names; // linked, then pending
        const char *id;                 // empty: none
        std::vector<const char *> texts;
    };
    const std::vector<Case> cases{
        {Plain, Protection::None, {}, "", {}},
        {Plain, Protection::None, {"one"}, "", {}},
        {Raw, Protection::Keep, {}, "ntag-cc", {cc}},
        {Raw, Protection::Lock, {}, "lock-permanent", {cc, "never be changed"}},
        {Protected, Protection::Keep, {"one"}, "", {}},
        {Protected, Protection::Password, {"one"}, "", {}},
        {Protected, Protection::None, {"one"}, "protection-remove", {named}},
        {Protected, Protection::None, {"two", "one"}, "protection-remove", {generic}},
        {Protected, Protection::Lock, {"one"}, "lock-permanent", {"never be changed"}},
        {RawProtected, Protection::None, {"one"}, "ntag-cc", {named, cc}},
    };
    for (const Case &c : cases) {
        for (const bool yes : {false, true}) {
            FakeNtag tag = ntag(c.tag);
            const QByteArray before = tag.data, oldCc = tag.cc;
            Device d(&tag);
            d.linkedOnly = true;
            d.yes = yes;
            if (!c.names.empty())
                d.names.saved[uid] = c.names.front();
            if (c.names.size() > 1)
                d.names.pending[uid] = {c.names[1]};
            d.chosen = c.protection == Protection::Password ? "two" : "";
            QVERIFY(d.write({data(), c.protection, d.chosen, false}));
            QCOMPARE(count(d.lines, "ask"), *c.id ? 1 : 0);
            QCOMPARE(d.asked.id, std::string(c.id));
            for (const char *text : c.texts)
                QVERIFY2(has(d, text), d.asked.text.render().c_str());
            const bool written = yes || !*c.id;
            QVERIFY2((d.end.kind == Do::Finished) == written, d.end.message.render().c_str());
            QCOMPARE(d.end.code, std::string(written ? "" : "declined"));
            QCOMPARE(tag.writes > 0, written);
            if (!written)
                QVERIFY(tag.data == before && tag.cc == oldCc && count(d.lines, "> ntag") == 0);
        }
    }
    // Typed for this session: not called saved
    FakeNtag typed = ntag(Protected);
    Device d(&typed);
    d.linkedOnly = true;
    d.names.unsaved = {"one"};
    d.chosen = "one";
    QVERIFY(d.write({data(), Protection::None, "one", false}));
    QVERIFY(has(d, generic) && d.end.kind == Do::Finished);
    // No password, or a refused one: no question
    for (const char *name : {"", "two"}) {
        FakeNtag tag = ntag(RawProtected);
        Device e(&tag);
        e.linkedOnly = true;
        e.chosen = name;
        QVERIFY(e.write({data(), Protection::None, name, false}));
        QCOMPARE(e.end.code, std::string("password_needed"));
        QVERIFY(e.asked.id.empty());
        QCOMPARE(tag.writes, 0);
    }
    // The command to remove it is the yes
    FakeNtag removed = ntag(RawProtected);
    Device r(&removed);
    r.linkedOnly = true;
    r.names.saved[uid] = "one";
    osc::openspool::WriteRequest remove;
    remove.removeOnly = true;
    QVERIFY(r.write(remove));
    QVERIFY(r.asked.id.empty() && r.end.kind == Do::Finished);
    QCOMPARE(removed.auth0, 0xFF);
    // Left by a stopped reset
    FakeNtag factory = ntag(Protected);
    factory.pwd = QByteArray(4, '\xFF');
    Device f(&factory);
    f.linkedOnly = true;
    QVERIFY(f.write({data(), Protection::None, {}, false}));
    QVERIFY(f.asked.id.empty() && f.end.kind == Do::Finished);
    // MIFARE Classic
    FakeClassic classic(64);
    Device c(&classic);
    QVERIFY(c.write({data(), Protection::None, {}, false}));
    QVERIFY(c.asked.id.empty());
    QVERIFY(c.write({data(), Protection::Password, "one", false}));
    QVERIFY(c.asked.id.empty());
    c.yes = false;
    const QByteArray memory = classic.memory;
    QVERIFY(c.write({data("ABS"), Protection::None, {}, false}));
    QCOMPARE(c.end.code, std::string("declined"));
    QVERIFY(has(c, named) && classic.memory == memory);
    // Unknown here, also a wrong one: no question
    for (const char *name : {"", "two"}) {
        for (const Protection protection : {Protection::Keep, Protection::None, Protection::Lock}) {
            Device e(&classic);
            e.linkedOnly = true;
            e.chosen = name;
            QVERIFY(e.write({data("ABS"), protection, name, false}));
            QCOMPARE(e.end.code, std::string("password_needed"));
            QVERIFY(e.asked.id.empty() && classic.memory == memory);
        }
    }
    c.yes = true;
    QVERIFY(c.write({data("ABS"), Protection::None, {}, false}));
    QCOMPARE(c.asked.id, std::string("protection-remove"));
    QVERIFY(c.end.kind == Do::Finished && classic.memory != memory);
}

void TestCoreFlow::writeInvalidData()
{
    Names names;
    osc::openspool::WriteFlow flow(&names);
    osc::openspool::WriteRequest r;
    r.data = data();
    r.data.colorHex = "FF00";
    r.data.minTemp = 240; // above the maximum
    osc::Text error;
    QVERIFY(!flow.start(r, &error));
    const std::vector<osc::Text> errors = osc::openspool::validate(r.data);
    QCOMPARE(errors.size(), size_t(2));
    QCOMPARE(error.render(), errors[0].render() + ' ' + errors[1].render());
    QVERIFY(flow.check({}).empty()); // not started
    QVERIFY(flow.cleared().kind == Do::Failed);
    // Nothing is written then
    r.removeOnly = true;
    QVERIFY(flow.start(r, &error));
}

void TestCoreFlow::namesForTags()
{
    using List = std::vector<std::string>;
    const std::string uid = "04A1B2C3D4E5F6";
    Names names;
    QVERIFY(names.namesForTag(uid).empty());
    QCOMPARE(names.namesForTag(uid, "typed"), List{"typed"});
    names.saved[uid] = "one";
    names.pending[uid] = {"two", "one"};
    QCOMPARE(names.namesForTag(uid), (List{"one", "two"}));
    QCOMPARE(names.namesForTag(uid, "two"), (List{"one", "two"}));
    QCOMPARE(names.namesForTag(uid, "typed"), (List{"one", "two", "typed"}));
    QCOMPARE(names.namesForTag({}, "two"), List{"two"});
}

// A tag that counts wrong passwords
void TestCoreFlow::limitedTries()
{
    const std::string uid = "04A1B2C3D4E5F6";
    FakeNtag tag(u"NTAG215"_s);
    int wrong = 0;
    Device d([&](const QJsonObject &o) {
        const QJsonObject reply = tag.handle(o);
        wrong += o.contains(u"pwd"_s) && reply.value(u"code"_s) == u"auth_failed"_s;
        return reply;
    });
    d.linkedOnly = true;
    const auto write = [&](const char *linked, const char *chosen) {
        tag.pwd = QByteArray::fromHex("01020304"); // "one"
        tag.auth0 = 2;
        tag.access = 3;
        tag.writes = wrong = 0;
        d.lines.clear();
        d.names.saved.clear();
        if (*linked)
            d.names.saved[uid] = linked;
        d.chosen = chosen;
        return d.write({data(), Protection::Keep, chosen, false});
    };
    const std::string needed = "password_needed", choose = "Choose its password", fits = "does not fit";
    const auto refused = [&](const std::string &text) {
        return d.end.code == needed && d.end.message.render().find(text) != std::string::npos && tag.writes == 0;
    };
    QVERIFY(write("one", ""));
    QVERIFY(d.end.kind == Do::Finished);
    QCOMPARE(wrong, 0);
    QVERIFY(write("two", ""));
    QVERIFY(refused(fits));
    QCOMPARE(wrong, 1);
    QVERIFY(write("two", "one"));
    QVERIFY(d.end.kind == Do::Finished);
    QCOMPARE(wrong, 1);
    QVERIFY(write("", "two"));
    QVERIFY(refused(fits));
    QCOMPARE(wrong, 1);
    QVERIFY(write("", ""));
    QVERIFY(refused(choose));
    QCOMPARE(wrong, 0);
    // Both wrong: each once
    d.names.secrets["three"] = {hex("0A0B0C0D"), hex("0E0F")};
    QVERIFY(write("two", "three"));
    QVERIFY(refused(fits));
    QCOMPARE(wrong, 2);
    // The same digits under two names
    d.names.secrets["three"] = d.names.secrets["two"];
    QVERIFY(write("two", "three"));
    QVERIFY(refused(fits));
    QCOMPARE(wrong, 1);
}

// Reading needs the password, too
void TestCoreFlow::readProtectedNtag()
{
    const std::string uid = "04A1B2C3D4E5F6";
    for (const bool remove : {false, true}) {
        for (const char *linked : {"one", ""}) {
            FakeNtag tag(u"NTAG215"_s);
            tag.pwd = QByteArray::fromHex("01020304");
            tag.auth0 = 2;
            tag.access = 0x80;
            Device d(&tag);
            d.linkedOnly = true;
            if (*linked)
                d.names.saved[uid] = linked;
            d.chosen = "one";
            QVERIFY(d.write({data(), Protection::Keep, "one", remove}));
            QVERIFY2(d.end.kind == Do::Finished, d.end.message.render().c_str());
            QCOMPARE(tag.auth0, remove ? 0xFF : 2);
            // Wrong: not even read
            tag.auth0 = 2;
            tag.pwd = QByteArray::fromHex("77777777");
            const int writes = tag.writes;
            QVERIFY(d.write({data(), Protection::Keep, "one", remove}));
            QCOMPARE(d.end.code, std::string(osc::gate::Refused));
            QCOMPARE(tag.writes, writes);
        }
    }
}

// Whatever password the tag has, one is known
void TestCoreFlow::stoppedPasswordChanges()
{
    const std::string uid = "04A1B2C3D4E5F6";
    using Names = std::vector<std::string>;
    FakeNtag tag(u"NTAG215"_s);
    QString lost; // no answer to this command
    bool done = true;
    Device d([&](const QJsonObject &o) {
        if (o.value(u"cmd"_s) != lost)
            return tag.handle(o);
        if (done)
            tag.handle(o);
        return QJsonObject{{u"status"_s, u"error"_s}, {u"code"_s, u"tag_lost"_s}, {u"message"_s, u"Tag lost"_s}};
    });
    d.linkedOnly = true;
    d.names.secrets["three"] = {hex("0A0B0C0D"), hex("0E0F")};
    const auto fits = [&](const char *name) {
        lost.clear();
        d.lines.clear();
        return d.write({data("ABS"), Protection::Keep, {}, false}) && d.end.kind == Do::Finished
            && *std::find_if(d.lines.rbegin(), d.lines.rend(), [](const std::string &l) { return l.rfind("fetch ", 0) == 0; })
                   == std::string("fetch ") + name;
    };
    // First protection, the answer is lost
    lost = u"ntagprotect"_s;
    QVERIFY(d.write({data(), Protection::Password, "one", false}));
    QCOMPARE(d.end.code, std::string("protect_failed"));
    QCOMPARE(d.names.pending[uid], Names{"one"});
    QVERIFY(d.names.saved.empty());
    QVERIFY(fits("one"));
    // Two changes stop one after the other
    lost = u"ntagprotect"_s;
    QVERIFY(d.write({data(), Protection::Password, "two", false}));
    lost = u"ntagprotect"_s;
    QVERIFY(d.write({data(), Protection::Password, "three", false}));
    QCOMPARE(tag.pwd, QByteArray::fromHex("0A0B0C0D"));
    QCOMPARE(d.names.pending[uid], (Names{"one", "two", "three"}));
    QVERIFY(fits("three"));
    // This one stops before the password changes
    done = false;
    for (const char *command : {"ntagwrite", "ntagprotect"}) {
        lost = QString::fromLatin1(command);
        QVERIFY(d.write({data(), Protection::Password, "one", false}));
        QCOMPARE(tag.pwd, QByteArray::fromHex("0A0B0C0D"));
        QVERIFY(fits("three"));
    }
    QVERIFY(d.write({data(), Protection::Password, "two", false}));
    QVERIFY(d.end.kind == Do::Finished);
    QCOMPARE(d.names.saved[uid], std::string("two"));
    QVERIFY(d.names.pending.empty());
    // Outdated link: the chosen one is taken
    d.names.saved[uid] = "one";
    QVERIFY(d.write({data(), Protection::Keep, {}, false}));
    QCOMPARE(d.end.code, std::string("password_needed"));
    QVERIFY(d.write({data(), Protection::Keep, "two", false}));
    QVERIFY(d.end.kind == Do::Finished);

    // MIFARE Classic: three passwords on one tag
    FakeClassic classic(64);
    Device c(&classic);
    c.linkedOnly = true;
    c.names.secrets["three"] = {hex("0A0B0C0D"), hex("0E0F")};
    QVERIFY(c.write({data(), Protection::Password, "one", false}));
    for (const auto &[name, sectors] : {std::pair("two", 9), std::pair("three", 5)}) {
        c.afterCheck = [&classic, n = sectors] { classic.sectorsLeft = n; };
        QVERIFY(c.write({data(), Protection::Password, name, false}));
        QCOMPARE(c.end.code, std::string("write_failed"));
        classic.sectorsLeft = -1;
    }
    QCOMPARE(c.names.pending["3A1C6DAE"], (Names{"two", "three"}));
    QVERIFY(classic.keyB(1) != QByteArray::fromHex(KeyOne));
    c.afterCheck = nullptr;
    QVERIFY(c.write({data(), Protection::Password, "one", false}));
    QVERIFY(c.end.kind == Do::Finished);
    QCOMPARE(classic.keyB(1), QByteArray::fromHex(KeyOne));
    QVERIFY(c.names.pending.empty());
}

// A reset stopped between password and AUTH0
void TestCoreFlow::factoryPasswordLeft()
{
    FakeNtag tag(u"NTAG215"_s);
    int tries = 0;
    Device d([&](const QJsonObject &o) {
        tries += o.value(u"cmd"_s) == u"ntagread"_s && o.contains(u"pwd"_s);
        return tag.handle(o);
    });
    d.linkedOnly = true;
    d.names.saved["04A1B2C3D4E5F6"] = "one";
    tag.pwd = QByteArray(4, '\xFF');
    tag.auth0 = 2;
    QCOMPARE(d.analyze().ntagPassword, hex("FFFFFFFF0000"));
    QCOMPARE(tries, 2);
    QVERIFY(d.write({data(), Protection::Keep, {}, false}));
    QVERIFY(d.end.kind == Do::Finished);
    QVERIFY(d.write({data(), Protection::Password, "two", false}));
    QCOMPARE(tag.pwd, QByteArray::fromHex("11223344"));
    // Limited attempts (AUTHLIM): one try at most
    tag.access = 3;
    tag.pwd = QByteArray(4, '\x77');
    d.names.pending["04A1B2C3D4E5F6"] = {"one"};
    tries = 0;
    QVERIFY(d.analyze().ntagPassword.empty());
    QCOMPARE(tries, 1);
    // Not asked to try
    {
        using A = osc::Analyzer::Next::Kind;
        osc::Analyzer analyzer({hmac, corebridge::parseJsonObject, nullptr, nullptr, [] { return true; }});
        for (const bool tryLimited : {false, true}) {
            tag.pwd = QByteArray::fromHex("11223344");
            tries = 0;
            osc::Analyzer::Next next = analyzer.start({});
            while (next.kind == A::Send || next.kind == A::Passwords)
                next = next.kind == A::Passwords
                    ? analyzer.passwords({hex("11223344AABB")}, tryLimited)
                    : analyzer.reply(corebridge::toReply(d.handle(corebridge::toQJsonObject(next.command))));
            QVERIFY(next.kind == A::Finished);
            QCOMPARE(tries, tryLimited ? 1 : 0);
            QCOMPARE(analyzer.report().ntagPassword, tryLimited ? hex("11223344AABB") : osc::Bytes());
            analyzer.wipePasswords();
            QCOMPARE(analyzer.report().ntagPassword, tryLimited ? osc::Bytes(6, '\0') : osc::Bytes());
        }
        tag.pwd = QByteArray(4, '\x77');
    }
    // No saved password: never against a limit
    d.names.saved.clear();
    d.names.pending.clear();
    tag.pwd = QByteArray(4, '\xFF');
    for (const int access : {3, 0x80, 0}) {
        tag.access = access;
        tries = 0;
        const osc::taganalysis::Report report = d.analyze();
        QCOMPARE(report.ntag.isValid(), access != 0x80);
        QCOMPARE(report.ntagPassword, access == 0 ? hex("FFFFFFFF0000") : osc::Bytes());
        QCOMPARE(tries, access == 0 ? 1 : 0);
    }
}

// Nothing is written without a note
void TestCoreFlow::passwordNotNoted()
{
    FakeNtag ntag(u"NTAG215"_s);
    Device d(&ntag);
    d.names.full = true;
    QVERIFY(d.write({data(), Protection::Password, "one", false}));
    QCOMPARE(d.lines.back(), std::string("failed save_failed: It could not be saved which password the tag gets; "
                                         "nothing written."));
    QCOMPARE(ntag.writes, 0);
    d.names.unsaved = {"one"}; // needs no note
    QVERIFY(d.write({data(), Protection::Password, "one", false}));
    QVERIFY(d.end.kind == Do::Finished);
    FakeClassic classic(64);
    const QByteArray before = classic.memory;
    Device c(&classic);
    c.names.full = true;
    QVERIFY(c.write({data(), Protection::Password, "one", false}));
    QCOMPARE(c.end.code, std::string("save_failed"));
    QCOMPARE(classic.memory, before);
    QVERIFY(c.write({data(), Protection::None, {}, false}));
    QVERIFY(c.end.kind == Do::Finished);
    TagV slix = fake::slix2();
    FakeReaderV reader({slix});
    Device v = nfcVDevice(&reader);
    v.names.full = true;
    const auto blocks = slix->blocks;
    osc::opt::Request request = pla();
    request.protection = Protection::Password;
    QVERIFY(v.write(request, "one"));
    QCOMPARE(v.end.code, std::string("save_failed"));
    QCOMPARE(slix->blocks, blocks);
}

void TestCoreFlow::writeNtagLock()
{
    FakeNtag tag(u"NTAG215"_s);
    Device d(&tag);
    d.yes = false;
    QVERIFY(d.write({data(), Protection::Lock, {}, false}));
    COMPARE_LINES(d.lines, {"ask lock-permanent", "failed declined: Cancelled."});
    QCOMPARE(tag.writes, 0);
    // Accepted: written, then locked
    Device e([&tag](const QJsonObject &o) {
        return o.value(u"cmd"_s) == u"ntaglock"_s ? QJsonObject{{u"status"_s, u"ok"_s}} : tag.handle(o);
    });
    e.names.saved["04A1B2C3D4E5F6"] = "one";
    QVERIFY(e.write({data(), Protection::Lock, {}, false}));
    QVERIFY(contains(e.lines, "> ntaglock uid 04A1B2C3D4E5F6"));
    QCOMPARE(e.lines.back(), std::string("finished: Tag locked permanently."));
    QVERIFY(e.protection == Protection::Lock);
    QVERIFY(e.names.saved.empty());
    // The question itself
    osc::openspool::WriteFlow flow(&e.names);
    osc::Text error;
    osc::taganalysis::Report report = e.analyze();
    QVERIFY(flow.start({data(), Protection::Lock, {}, false}, &error));
    flow.check(report);
    osc::FlowNext n = flow.cleared();
    QVERIFY(n.kind == Do::Ask && n.question.kind == osc::Question::Kind::Warning);
    QCOMPARE(n.question.title.render(), std::string("Lock tag permanently"));
    const std::string text = "After writing, the tag is locked permanently and can never be changed again. Continue?";
    QCOMPARE(n.question.text.render(), text);
    report.block0Writable = 1;
    QVERIFY(flow.start({data(), Protection::Lock, {}, false}, &error));
    flow.check(report);
    QCOMPARE(flow.cleared().question.text.render(),
             text + "\n\nThis is a magic tag: its UID can still be changed after locking.");
}

void TestCoreFlow::writeNtagFails_data()
{
    QTest::addColumn<QString>("cmd");
    QTest::addColumn<QByteArray>("answer");
    QTest::addColumn<int>("protection");
    QTest::addColumn<QString>("code");
    QTest::addColumn<QString>("text");
    QTest::addColumn<bool>("hint");
    const auto error = [](const char *code, const char *text = "") {
        return QByteArray(R"({"status":"error","code":"%1","message":"%2"})").replace("%1", code).replace("%2", text);
    };
    const int keep = int(Protection::Keep), password = int(Protection::Password), lock = int(Protection::Lock);
    const QString partly = u"Writing failed. The tag may be partly written; write it again."_s;
    QTest::newRow("select") << u"select"_s << error("no_tag", "gone") << keep << u"no_tag"_s << u"gone"_s << false;
    QTest::newRow("no code") << u"select"_s << R"({"status":"error"})"_ba << keep << u"failed"_s << QString() << false;
    QTest::newRow("read") << u"ntagread"_s << error("read_failed", "bad") << keep << u"read_failed"_s << u"bad"_s << false;
    QTest::newRow("changed") << u"ntagread"_s << error("tag_mismatch", "bad") << keep << u"tag_mismatch"_s
                             << u"The tag changed after the check; nothing written."_s << false;
    QTest::newRow("odd read") << u"ntagread"_s << R"({"status":"ok"})"_ba << keep << u"unexpected_reply"_s
                              << u"Unexpected answer from the reader (NTAG data)."_s << false;
    QTest::newRow("write") << u"ntagwrite"_s << error("tag_lost") << keep << u"write_failed"_s << partly << true;
    QTest::newRow("verify") << u"ntagwrite"_s << error("verify_failed") << keep << u"verify_failed"_s << partly << true;
    QTest::newRow("no tag") << u"ntagwrite"_s << error("no_tag") << keep << u"no_tag"_s << u"No tag on the reader."_s << false;
    QTest::newRow("busy") << u"ntagwrite"_s << error("busy") << keep << u"busy"_s
                          << u"The reader is in use on its own screen or by another program."_s << false;
    QTest::newRow("reader chip gone") << u"ntagwrite"_s << error("no_reader", "No chip") << keep << u"no_reader"_s << u"No chip"_s
                                      << false;
    QTest::newRow("several tags") << u"ntagwrite"_s << error("several_tags") << keep << u"several_tags"_s
                                  << u"Several tags on the reader. Leave only one."_s << false;
    QTest::newRow("other tag") << u"ntagwrite"_s << error("tag_mismatch") << keep << u"tag_mismatch"_s
                               << u"Another tag is on the reader."_s << false;
    QTest::newRow("protect") << u"ntagprotect"_s << error("no_tag") << password << u"protect_failed"_s
                             << u"The data is written, but the protection could not be changed: No tag on the reader."_s << false;
    QTest::newRow("protect, lost") << u"ntagprotect"_s << error("tag_lost", "gone") << password << u"protect_failed"_s
                                   << u"The data is written, but the protection could not be changed: The tag was lost during the command."_s << true;
    QTest::newRow("protect, busy") << u"ntagprotect"_s << error("busy") << password << u"protect_failed"_s
                                   << u"The data is written, but the protection could not be changed: The reader is in use on its own screen or by another program."_s << false;
    QTest::newRow("lock") << u"ntaglock"_s << error("no_tag") << lock << u"protect_failed"_s
                          << u"The data is written, but the protection could not be changed: No tag on the reader."_s << false;
    // The first step failed: nothing is locked
    QTest::newRow("lock, first page")
        << u"ntaglock"_s << R"({"status":"error","code":"write_failed","error":"Locking failed","page":3})"_ba << lock
        << u"protect_failed"_s << u"The data is written, but the protection could not be changed: Writing failed."_s << false;
    const QString half = u"The data is written, but locking stopped half way: %1 The tag is read-only from now on, "
                         "but its lock is not complete. Write the same data with the permanent lock again to finish it."_s;
    const QString open = u"The data is written and the tag is read-only from now on, but its lock could not be confirmed: %1 "_s;
    const QString differs = open + u"Analyse the tag to check it."_s;
    // The last step may have worked
    const QString last = open + u"Write the same data with the permanent lock again to finish it. If it is then refused "
                                "as locked, the lock is complete."_s;
    QTest::newRow("lock, later page")
        << u"ntaglock"_s << R"({"status":"error","code":"tag_lost","error":"Tag lost","page":130})"_ba << lock
        << u"lock_incomplete"_s << half.arg(u"The tag was lost during the command."_s) << false;
    QTest::newRow("lock, not verified") << u"ntaglock"_s << error("verify_failed", "No lock bits") << lock
                                        << u"lock_incomplete"_s << differs.arg(u"Reading back after writing failed."_s) << false;
    QTest::newRow("lock, last page")
        << u"ntaglock"_s << R"({"status":"error","code":"tag_lost","error":"Tag lost","page":2})"_ba << lock
        << u"lock_incomplete"_s << last.arg(u"The tag was lost during the command."_s) << false;
    QTest::newRow("lock, last page not set")
        << u"ntaglock"_s << R"({"status":"error","code":"write_failed","error":"Locking failed","page":2})"_ba << lock
        << u"lock_incomplete"_s << last.arg(u"Writing failed."_s) << false;
    // No page named: every step may be done
    QTest::newRow("lock, lost somewhere")
        << u"ntaglock"_s << error("tag_lost", "gone") << lock << u"lock_incomplete"_s
        << u"The data is written, but the tag left while it was locked: The tag was lost during the command. It may "
           "be locked partly or completely. Write the same data with the permanent lock again to finish it. If "
           "it is then refused as locked, the lock is complete."_s
        << false;
}

void TestCoreFlow::writeNtagFails()
{
    QFETCH(QString, cmd);
    QFETCH(QByteArray, answer);
    QFETCH(int, protection);
    QFETCH(QString, code);
    QFETCH(QString, text);
    QFETCH(bool, hint);
    FakeNtag tag(u"NTAG215"_s);
    bool checked = false;
    Device d([&](const QJsonObject &o) {
        return checked && o.value(u"cmd"_s).toString() == cmd ? QJsonDocument::fromJson(answer).object() : tag.handle(o);
    });
    d.afterCheck = [&checked] { checked = true; };
    QVERIFY(d.write({data(), Protection(protection), "one", false}));
    QVERIFY(d.end.kind == Do::Failed);
    QCOMPARE(QString::fromStdString(d.end.code), code);
    QCOMPARE(QString::fromStdString(d.end.message.render()), text);
    QCOMPARE(resetHint(d.end), hint);
    QVERIFY(d.names.saved.empty());
}

// Lock unanswered: its state is open
void TestCoreFlow::writeNtagLockSilent()
{
    FakeNtag tag(u"NTAG215"_s);
    Device d(&tag);
    d.silent = "ntaglock";
    QVERIFY(d.write({data(), Protection::Lock, "one", false}));
    QCOMPARE(d.end.code, std::string("lock_incomplete"));
    QVERIFY(d.end.message.render().find("It may be locked partly or completely") != std::string::npos);
}

// Before writing: told, but the sender logged it
void TestCoreFlow::silentLoggedOnce()
{
    const std::string text = "The reader did not answer.";
    for (const char *command : {"select", "ntagread"}) {
        FakeNtag tag(u"NTAG215"_s);
        Device d(&tag);
        d.silent = command;
        QVERIFY(d.write({data(), Protection::None, {}, false}));
        QCOMPARE(d.lines.back(), "failed no_answer: " + text);
        QVERIFY2(!contains(d.lines, "log: " + text), command);
        QCOMPARE(tag.writes, 0);
    }
    {
        FakeNtag tag(u"NTAG215"_s);
        Device d(&tag);
        QVERIFY(d.write({data(), Protection::Password, "one", false}));
        d.silent = "ntagunprotect";
        d.lines.clear();
        QVERIFY(d.write({{}, Protection::Keep, "one", true}));
        QCOMPARE(d.lines.back(), "failed write_failed: " + text);
        QVERIFY(!contains(d.lines, "log: " + text));
        QVERIFY(resetHint(d.end));
    }
    // MIFARE Classic, before and after the first write
    for (const auto &[command, code] : {std::pair{"mfcread", "no_answer"}, {"mfcwrite", "write_failed"}}) {
        FakeClassic tag(64);
        Device d(&tag);
        d.silent = command;
        QVERIFY(d.write({data(), Protection::None, {}, false}));
        QCOMPARE(d.lines.back(), std::string("failed ") + code + ": " + text);
        QVERIFY2(!contains(d.lines, "log: " + text), command);
        QCOMPARE(d.end.hint == osc::FlowNext::Hint::Reset, std::string(command) == "mfcwrite");
    }
    {
        FakeClassic tag(64);
        Device d(&tag);
        d.silent = "mfcread";
        osc::openspool::ReadFlow flow(corebridge::parseJsonObject);
        const osc::FlowNext n = d.read(&flow);
        QCOMPARE(d.lines.back(), "failed no_answer: " + text);
        QVERIFY(n.readerError); // logged by the sender
        // Any other error is told
        d.silent.clear();
        QVERIFY(!d.read(&flow).readerError);
    }
    FakeClassic magic(64);
    magic.block0Writable = true;
    Device d = magicDevice(&magic);
    d.silent = "bamburead";
    d.clone(original("11223344"));
    QCOMPARE(d.lines.back(), "failed verify_failed: The clone is written, but could not be checked: " + text);
    QVERIFY(!contains(d.lines, "log: " + text));
}

// The same data again finishes it
void TestCoreFlow::writeNtagLockResumes()
{
    const osc::openspool::WriteRequest lock{data(), Protection::Lock, {}, false};
    for (const bool hasPassword : {false, true}) {
        for (const int stop : {130, 132, 2}) { // dynamic lock bytes, CFG1, static ones
            const QByteArray what = QByteArray::number(stop) + (hasPassword ? ", password" : "");
            FakeNtag tag(u"NTAG215"_s);
            Device d(&tag);
            if (hasPassword)
                QVERIFY(d.write({data(), Protection::Password, "one", false}));
            tag.lockStopsAt = stop;
            QVERIFY(d.write(lock));
            QVERIFY2(d.end.code == "lock_incomplete", what + d.lines.back().c_str());
            const std::string told = d.end.message.render();
            QVERIFY(told.find("Write the same data with the permanent lock again to finish it.") != std::string::npos);
            QCOMPARE(told.find("If it is then refused as locked, the lock is complete.") != std::string::npos, stop == 2);
            QCOMPARE(tag.cc, QByteArray::fromHex("E1103E0F"));
            QCOMPARE(tag.lock.left(2), QByteArray(2, '\0'));
            // Other data or no lock: refused
            const int writes = tag.writes;
            osc::openspool::Data other = data();
            other.brand = "Other";
            QVERIFY(d.write({other, Protection::Lock, {}, false}));
            QCOMPARE(d.end.code, std::string("refused"));
            QVERIFY(d.write({data(), Protection::Keep, {}, false}));
            QCOMPARE(d.end.code, std::string("refused"));
            QCOMPARE(tag.writes, writes);
            // Gone at once: still incomplete
            Device gone([&tag](const QJsonObject &o) {
                return o.value(u"cmd"_s) == u"ntaglock"_s ? QJsonObject{{u"status"_s, u"error"_s}, {u"code"_s, u"no_tag"_s}}
                                                          : tag.handle(o);
            });
            gone.names = d.names;
            QVERIFY(gone.write(lock));
            QCOMPARE(gone.end.code, std::string("lock_incomplete"));
            tag.lockStopsAt = -1;
            d.lines.clear();
            QVERIFY(d.write(lock));
            QVERIFY2(d.end.kind == Do::Finished, what + d.lines.back().c_str());
            QCOMPARE(d.asked.id, std::string("lock-permanent"));
            QVERIFY(contains(d.lines, hasPassword ? "> ntaglock uid 04A1B2C3D4E5F6 pwd 01020304"
                                                  : "> ntaglock uid 04A1B2C3D4E5F6"));
            QCOMPARE(tag.writes, writes + 1); // only the lock
            QCOMPARE(tag.lock, QByteArray::fromHex("FFFFFF0FBD"));
            QVERIFY(tag.access & 0x40);
            QVERIFY(d.protection == Protection::Lock && d.names.saved.empty());
            // Complete: nothing left to do
            QVERIFY(d.write(lock));
            QCOMPARE(d.end.code, std::string("refused"));
        }
    }
}

// Last step done, other bits differ
void TestCoreFlow::writeNtagLockUnconfirmed()
{
    const osc::openspool::WriteRequest lock{data(), Protection::Lock, {}, false};
    FakeNtag tag(u"NTAG215"_s);
    tag.lockDeviates = true;
    Device d(&tag);
    QVERIFY(d.write(lock));
    QCOMPARE(d.end.code, std::string("lock_incomplete"));
    QVERIFY(d.end.message.render().find("could not be confirmed") != std::string::npos);
    QVERIFY(d.end.message.render().find("again") == std::string::npos);
    QCOMPARE(tag.lock, QByteArray::fromHex("FFFF7F0FBD"));
    const int writes = tag.writes;
    QVERIFY(d.write(lock));
    QCOMPARE(d.end.code, std::string("refused"));
    QCOMPARE(tag.writes, writes);
}

void TestCoreFlow::writeRefusesDirectory_data()
{
    QTest::addColumn<int>("blocks");
    QTest::addColumn<int>("change");
    QTest::addColumn<QString>("text");
    QTest::newRow("checksum") << 64 << 0 << u"MAD: checksum wrong."_s;
    QTest::newRow("second checksum") << 256 << 1 << u"MAD2 (sector 16): checksum wrong."_s;
    QTest::newRow("other application") << 64 << 2 << u"Another application uses this tag; OmniSpool does not overwrite it."_s;
    QTest::newRow("other layout") << 64 << 3 << u"The tag is formatted differently; OmniSpool cannot write it."_s;
}

// Refused by the gate, before any question
void TestCoreFlow::writeRefusesDirectory()
{
    QFETCH(int, blocks);
    QFETCH(int, change);
    QFETCH(QString, text);
    FakeClassic tag(blocks);
    Device d(&tag);
    QVERIFY(d.write({data(), Protection::Keep, {}, false}));
    QVERIFY(d.end.kind == Do::Finished);
    QVERIFY(d.write({data("ABS"), Protection::Keep, {}, false})); // a good directory
    QVERIFY(d.end.kind == Do::Finished);
    if (change < 2)
        tag.memory[change == 0 ? 20 : 64 * 16 + 4] = char(tag.memory[change == 0 ? 20 : 64 * 16 + 4] ^ 1);
    else if (change == 2)
        setMad(&tag, 2 + 2 * 4, QByteArray::fromHex("0148"));
    else
        setMad(&tag, 2 + 2 * 14, QByteArray::fromHex("0000"));
    const QByteArray before = tag.memory;
    d.lines.clear();
    for (const Protection protection : {Protection::Keep, Protection::Lock})
        QVERIFY(d.write({data(), protection, {}, false}));
    const std::string refused = "failed refused: " + text.toStdString();
    COMPARE_LINES(d.lines, {refused, refused});
    QCOMPARE(tag.memory, before);
}

// The reset tries saved passwords only
void TestCoreFlow::typedPasswordNoReset()
{
    FakeNtag ntag(u"NTAG215"_s);
    Device n(&ntag);
    QVERIFY(n.write({data(), Protection::Password, "one", false}));
    n.silent = "ntagwrite";
    osc::openspool::Data other = data();
    other.brand = "Other";
    for (const bool linked : {true, false}) {
        if (!linked) {
            n.names.unsaved = {"one"};
            n.names.saved.clear();
        }
        QVERIFY(n.write({other, Protection::Keep, "one", false}));
        QCOMPARE(n.end.code, std::string("write_failed"));
        QCOMPARE(resetHint(n.end), linked);
    }
    FakeClassic classic(64);
    Device c(&classic);
    QVERIFY(c.write({data(), Protection::Password, "one", false}));
    c.afterCheck = [&classic] { classic.sectorsLeft = 1; };
    for (const bool linked : {true, false}) {
        if (!linked) {
            c.names.unsaved = {"one"};
            c.names.saved.clear();
            other.brand = "Third";
        }
        classic.sectorsLeft = -1;
        QVERIFY(c.write({other, Protection::Keep, "one", false}));
        QCOMPARE(c.end.code, std::string("write_failed"));
        QCOMPARE(resetHint(c.end), linked);
    }
}

// Advised only if the reset then works
void TestCoreFlow::resetHintHolds()
{
    int hints = 0, none = 0;
    osc::openspool::Data other = data();
    other.brand = "Other";
    const auto stopped = [&](Device &d, const std::string &linked, const std::string &given, bool typed,
                             Protection protection, const std::function<void()> &repair, const QByteArray &what) {
        d.linkedOnly = true;
        d.chosen = given;
        d.names.saved.clear();
        if (!linked.empty())
            d.names.saved[d.uid] = linked;
        if (typed)
            d.names.unsaved = {given};
        if (!d.write({other, protection, given, false}))
            return;
        repair();
        d.chosen.clear();
        const bool possible = osc::tagreset::plan(d.analyze()).possible();
        const bool open = !possible || resetHint(d.end);
        QVERIFY2(possible || !resetHint(d.end), what + " " + d.lines.back().c_str());
        // The plain case keeps its advice
        if (d.end.code == "write_failed" && given.empty())
            QVERIFY2(open, what);
        ++(resetHint(d.end) ? hints : none);
    };
    const std::vector<std::string> names{"", "one", "two"};
    for (const std::string &has : names) {
        for (const std::string &linked : names) {
            for (const std::string &given : names) {
                for (const bool typed : {false, true}) {
                    if (typed && (given.empty() || given == linked))
                        continue;
                    for (const Protection protection : {Protection::Keep, Protection::None, Protection::Password, Protection::Lock}) {
                        const QByteArray what = QByteArray::fromStdString("has " + has + ", linked " + linked + ", given " + given)
                                                + (typed ? " typed, " : ", ") + QByteArray::number(int(protection));
                        for (const char *cmd : {"ntagwrite", "ntagprotect", "ntagunprotect", "ntaglock"}) {
                            for (const bool done : {false, true}) { // only its answer is lost
                                FakeNtag tag(u"NTAG215"_s);
                                Device before(&tag);
                                if (!has.empty())
                                    QVERIFY(before.write({data(), Protection::Password, has, false}));
                                bool lost = false;
                                Device d([&](const QJsonObject &o) {
                                    if (!lost || o.value(u"cmd"_s) != QLatin1StringView(cmd))
                                        return tag.handle(o);
                                    if (done)
                                        tag.handle(o);
                                    return QJsonObject{{u"status"_s, u"error"_s}, {u"code"_s, u"tag_lost"_s}};
                                });
                                d.uid = tag.uid.toStdString();
                                d.afterCheck = [&lost] { lost = true; };
                                stopped(d, linked, given, typed, protection, [&lost] { lost = false; }, "NTAG, " + what + ", " + cmd);
                            }
                        }
                        for (const int sectors : {0, 1, 2, 5}) {
                            FakeClassic tag(64);
                            Device before(&tag);
                            if (!has.empty())
                                QVERIFY(before.write({data(), Protection::Password, has, false}));
                            Device d(&tag);
                            d.uid = tag.uid.toStdString();
                            d.afterCheck = [&tag, sectors] { tag.sectorsLeft = sectors; };
                            stopped(d, linked, given, typed, protection, [&tag] { tag.sectorsLeft = -1; },
                                    "Classic, " + what + ", " + QByteArray::number(sectors));
                        }
                    }
                }
            }
        }
    }
    QVERIFY2(hints > 50 && none > 50, qPrintable(u"%1 %2"_s.arg(hints).arg(none)));
}

void TestCoreFlow::removeNtagPassword()
{
    FakeNtag tag(u"NTAG215"_s);
    Device d(&tag);
    const osc::openspool::WriteRequest remove{{}, Protection::Keep, {}, true};
    QVERIFY(d.write(remove));
    COMPARE_LINES(d.lines, {"failed not_protected: The tag has no password protection."});
    QVERIFY(d.write({data(), Protection::Password, "one", false}));
    const QByteArray data = tag.data;
    d.lines.clear();
    QVERIFY(d.write(remove));
    QCOMPARE(d.lines.back(), std::string("finished: Password protection removed from the tag."));
    QVERIFY(d.protection == Protection::None && d.names.saved.empty());
    QCOMPARE(tag.data, data);
    QCOMPARE(count(d.lines, "> ntagwrite"), 0);
    // Protection gone after the check
    QVERIFY(d.write({::data(), Protection::Password, "one", false}));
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
    QVERIFY(resetHint(d.end));
    QVERIFY(!d.end.uidMayDiffer); // OpenSpool leaves block 0
    d.silent = "ntagwrite";
    QVERIFY(d.write({::data(), Protection::Keep, {}, false}));
    QCOMPARE(d.lines.back(), std::string("failed write_failed: Writing failed. The tag may be partly written; write it again."));
    // Wrong password, locked, lost
    const std::vector<std::tuple<const char *, const char *, bool>> cases{
        {"auth_failed", "password_needed", false}, {"locked", "locked", false}, {"write_failed", "write_failed", true}, {"tag_lost", "write_failed", true},
        {"no_tag", "no_tag", false}, {"several_tags", "several_tags", false}, {"tag_mismatch", "tag_mismatch", false},
        {"busy", "busy", false}};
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
        QCOMPARE(resetHint(e.end), std::get<2>(c));
        const bool wrong = std::string(std::get<0>(c)) == "auth_failed";
        QCOMPARE(e.end.message.render() == "The password does not fit this tag; nothing written.", wrong);
        QCOMPARE(e.names.saved["04A1B2C3D4E5F6"], std::string("one")); // still protected
    }
}

void TestCoreFlow::writeClassic()
{
    FakeClassic tag(64);
    Device d(&tag);
    d.names.saved["3A1C6DAE"] = "gone";
    d.names.secrets["gone"] = {hex("0A0B0C0D"), hex("0E0F")};
    QVERIFY(d.write({data(), Protection::None, {}, false}));
    QCOMPARE(d.lines[1], std::string("fetch gone"));
    QCOMPARE(d.lines[2], std::string(KeepTag));
    QCOMPARE(d.lines.back(), std::string("finished: OpenSpool data written."));
    QVERIFY(d.protection == Protection::None);
    QVERIFY(d.names.saved.empty()); // no password any more
    // 7-byte UID: a note, not for removing
    const char note[] = "log: Note: this tag has a 7-byte UID. OpenSpool's firmware reads such MIFARE Classic tags only if "
                        "it is built with ESPHome 2026.10.0 or newer.";
    FakeClassic seven(64);
    seven.uid = u"04112233445566"_s;
    Device e(&seven);
    QVERIFY(e.write({data(), Protection::Password, "one", false}));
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
    QVERIFY(d.write({data(), Protection::Password, "one", false}));
    QCOMPARE(d.lines.back(), std::string("finished: Tag protected with password \"one\" (saved)."));
    QVERIFY(d.protection == Protection::Password);
    QCOMPARE(tag.keyB(1), QByteArray::fromHex(KeyOne));
    QCOMPARE(d.names.saved["3A1C6DAE"], std::string("one"));
    QVERIFY(d.names.pending.empty());
    // Keeps the saved name
    QVERIFY(d.write({data("ABS"), Protection::Keep, {}, false}));
    QVERIFY(d.protection == Protection::Password);
    QCOMPARE(d.names.saved["3A1C6DAE"], std::string("one"));
    // A change that stops leaves both known
    d.afterCheck = [&tag] { tag.sectorsLeft = 5; };
    QVERIFY(d.write({data(), Protection::Password, "two", false}));
    QCOMPARE(d.end.code, std::string("write_failed"));
    QVERIFY(resetHint(d.end));
    QCOMPARE(d.names.saved["3A1C6DAE"], std::string("one"));
    QCOMPARE(d.names.pending["3A1C6DAE"], std::vector<std::string>{"two"});
    tag.sectorsLeft = -1;
    d.afterCheck = nullptr;
    d.lines.clear();
    QVERIFY(d.write({data(), Protection::Keep, {}, false}));
    QCOMPARE(d.lines[1], std::string("fetch one"));
    QCOMPARE(d.lines[2], std::string("fetch two"));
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
    QVERIFY(d.write({data(), Protection::Password, "gone", false}));
    QCOMPARE(d.lines.back(), std::string("failed password: Password unknown."));
    QCOMPARE(tag.memory, before);
    QVERIFY(d.names.pending.empty());
    // Not in the list: no name to remember
    d.names.unsaved = {"two"};
    d.afterCheck = [&tag] { tag.sectorsLeft = 5; };
    QVERIFY(d.write({data(), Protection::Password, "two", false}));
    QCOMPARE(d.end.code, std::string("write_failed"));
    QVERIFY(d.names.pending.empty());
}

void TestCoreFlow::writeClassicLock()
{
    FakeClassic tag(64);
    Device d(&tag);
    QVERIFY(d.write({data(), Protection::Lock, {}, false}));
    QVERIFY(d.protection == Protection::Lock);
    QCOMPARE(d.lines.back(), std::string("finished: Tag locked permanently."));
    // Own key B: the directory stays
    FakeClassic other(64);
    Device e(&other);
    e.run(request(osc::mfcndef::Kind::Write));
    other.setTrailer(0, other.keyA(0), other.access(0), 0xC1, QByteArray::fromHex("A5A4A3A2A1A0"));
    e.names.saved["3A1C6DAE"] = "one";
    QVERIFY(e.write({data(), Protection::Lock, {}, false}));
    QCOMPARE(e.lines.back(), std::string("finished: Data sectors locked permanently. The directory (MAD) is not locked: its key B is not known."));
    QVERIFY(e.names.saved.empty());
    // Stopped while locking: a reset cannot help
    FakeClassic third(64);
    Device f(&third);
    f.afterCheck = [&third] { third.sectorsLeft = 16 + 3; };
    QVERIFY(f.write({data(), Protection::Lock, {}, false}));
    QCOMPARE(f.end.code, std::string("lock_incomplete"));
    QVERIFY(!resetHint(f.end));
    third.sectorsLeft = -1;
    f.afterCheck = nullptr;
    // Other data or no lock: refused before writing
    const QByteArray before = third.memory;
    f.lines.clear();
    f.write({data("ABS"), Protection::Lock, {}, false});
    f.write({data(), Protection::None, {}, false});
    const std::string locked = "failed refused: Sectors 1\xE2\x80\x93" "3: locked for good.";
    COMPARE_LINES(f.lines, {locked, locked});
    QCOMPARE(third.memory, before);
    // The same data again finishes the lock
    f.lines.clear();
    QVERIFY(f.write({data(), Protection::Lock, {}, false}));
    QCOMPARE(f.lines.back(), std::string("finished: Tag locked permanently."));
    QVERIFY(!contains(f.lines, "step: Sector 1: write"));
    for (int s = 0; s < 16; ++s)
        QCOMPARE(third.access(s), QByteArray::fromHex("078F0F"));
}

// First lock command refused: nothing is locked
void TestCoreFlow::writeClassicLockRefused()
{
    FakeClassic tag(64);
    int refused = 0;
    Device d([&](const QJsonObject &o) {
        const QString written = o.value(u"data"_s).toString();
        if (o.value(u"cmd"_s).toString() == u"mfcwrite"_s && written.size() == 32
            && written.mid(12, 6).compare(u"078F0F"_s, Qt::CaseInsensitive) == 0) {
            ++refused;
            return QJsonObject{{u"status"_s, u"error"_s}, {u"code"_s, u"auth_failed"_s},
                               {u"error"_s, u"Authentication failed"_s}, {u"block"_s, o.value(u"block"_s).toInt()}};
        }
        return tag.handle(o);
    });
    QVERIFY(d.write({data(), Protection::Lock, {}, false}));
    QCOMPARE(refused, 2);
    QCOMPARE(d.end.code, std::string("protect_failed"));
    for (int s = 0; s < 16; ++s)
        QVERIFY(tag.access(s) != QByteArray::fromHex("078F0F"));
}

// Resumed, no lock command arrives: still half locked
void TestCoreFlow::writeClassicLockResumeStops()
{
    FakeClassic tag(64);
    bool gone = false;
    Device d([&](const QJsonObject &o) {
        if (gone && o.value(u"cmd"_s).toString() == u"mfcwrite"_s)
            return QJsonObject{{u"status"_s, u"error"_s}, {u"code"_s, u"no_tag"_s}, {u"error"_s, u"No tag"_s}};
        return tag.handle(o);
    });
    d.afterCheck = [&tag] { tag.sectorsLeft = 16 + 3; };
    QVERIFY(d.write({data(), Protection::Lock, {}, false}));
    QCOMPARE(d.end.code, std::string("lock_incomplete"));
    tag.sectorsLeft = -1;
    d.afterCheck = nullptr;
    gone = true;
    const QByteArray before = tag.memory;
    QVERIFY(d.write({data(), Protection::Lock, {}, false}));
    QCOMPARE(d.end.code, std::string("lock_incomplete"));
    QCOMPARE(tag.memory, before);
}

void TestCoreFlow::writeClassicFails()
{
    osc::Text error;
    FakeClassic tag(64);
    Device d(&tag);
    osc::openspool::WriteFlow flow(&d.names);
    const auto run = [&] {
        QVERIFY(flow.start({data(), Protection::Keep, {}, false}, &error));
        flow.check(d.analyze());
        flow.cleared();
        QVERIFY(flow.reply(corebridge::toReply(tag.handle({{u"cmd"_s, u"select"_s}}))).kind == Do::Run);
    };
    run();
    osc::FlowNext n = flow.notStarted(raw("Another %1"));
    QCOMPARE(n.code, std::string("busy"));
    QCOMPARE(n.message.render(), std::string("Another %1"));
    QVERIFY(!resetHint(n));
    // Nothing changed yet: no reset
    for (const std::string code : {"no_answer", "busy", "tag_lost", "no_reader", "no_tag", "several_tags", "tag_mismatch",
                                   "read_failed", "auth_failed", "password_needed", "write_failed", "not_possible"}) {
        run();
        osc::mfcndef::Outcome o;
        o.code = code;
        o.error = raw("Why");
        n = flow.ended(o);
        QVERIFY(n.kind == Do::Failed);
        QCOMPARE(n.code, o.code);
        QCOMPARE(n.message.render(), std::string("Why"));
        QCOMPARE(resetHint(n), code == "write_failed" || code == "not_possible" || code == "password_needed");
    }
    // Every login refused, before and after a write
    for (const int block : {4, 20}) {
        FakeClassic other(64);
        Device e([&](const QJsonObject &o) {
            const int first = o.value(u"block"_s).toInt();
            const int blocks = int(o.value(u"data"_s).toString().size() / 32);
            if (o.value(u"cmd"_s) != u"mfcwrite"_s || block < first || block >= first + blocks)
                return other.handle(o);
            QJsonObject before = o;
            before[u"data"_s] = o.value(u"data"_s).toString().left((block - first) * 32);
            return block > first && !other.handle(before).isEmpty() ? loginFailed(block) : loginFailed(first);
        });
        const QByteArray blank = other.memory;
        QVERIFY(e.write({data(), Protection::Keep, {}, false}));
        QCOMPARE(e.end.code, std::string(block == 4 ? "auth_failed" : "write_failed"));
        QCOMPARE(other.memory == blank, block == 4);
        QCOMPARE(resetHint(e.end), block != 4);
    }
    // Directory of another program: a reset refuses, too
    QVERIFY(d.write({data(), Protection::Keep, {}, false}));
    setMad(&tag, 1, QByteArray::fromHex("02"));
    tag.setTrailer(0, tag.keyA(0), tag.access(0), 0xC1, QByteArray::fromHex("A5A4A3A2A1A0"));
    QVERIFY(d.write({data(), Protection::Keep, {}, false}));
    QCOMPARE(d.end.code, std::string("not_possible"));
    QVERIFY(!resetHint(d.end));
    run();
    osc::mfcndef::Outcome half;
    half.code = "write_failed";
    QVERIFY(!resetHint(flow.ended(half)));
    tag.gen1a = true; // reset without keys
    QVERIFY(d.write({data(), Protection::Keep, {}, false}));
    QCOMPARE(d.end.code, std::string("not_possible"));
    QVERIFY(resetHint(d.end));
}

// Directory with a key that did not fit
void TestCoreFlow::directoryKept()
{
    const osc::openspool::WriteRequest remove{{}, Protection::Keep, {}, true};
    const osc::openspool::WriteRequest none{data(), Protection::None, {}, false};
    const QByteArray foreign = QByteArray::fromHex("0A0B0C0D0E0F");
    for (const bool closed : {false, true}) {
        FakeClassic tag(64);
        Device d(&tag);
        const std::string uid = tag.uid.toStdString();
        QVERIFY(d.write({data(), Protection::Password, "one", false}));
        tag.setTrailer(0, mfc::madKeyA(), QByteArray::fromHex("787788"), 0xC1, foreign);
        QCOMPARE(d.names.saved[uid], std::string("one"));
        QVERIFY(d.write(remove));
        QCOMPARE(d.lines.back(), std::string("finished: Password removed. The directory of the tag could not be "
                                             "changed and keeps its key."));
        QVERIFY(d.names.saved.empty()); // tried, does not fit
        QCOMPARE(tag.keyB(0), foreign);
        QCOMPARE(tag.keyB(1), mfc::transportKey());
        // Asked again: never "no password"
        QVERIFY(d.write(remove));
        QCOMPARE(d.end.code, std::string("password_needed"));
        QVERIFY(!resetHint(d.end));
        // Written without: the link stays if untried
        d.names.saved[uid] = "one";
        d.names.closed = closed;
        QVERIFY(d.write(none));
        QVERIFY(d.end.kind == Do::Finished);
        QCOMPARE(d.names.saved.count(uid), size_t(closed ? 1 : 0));
        QCOMPARE(d.lines.back(), std::string("finished: OpenSpool data written.")); // none was there
        // Another one given: the hidden link stays, too
        QVERIFY(d.write({data(), Protection::Password, "two", false}));
        d.names.saved[uid] = "one";
        QVERIFY(d.write({{}, Protection::Keep, "two", true}));
        QVERIFY(d.end.kind == Do::Finished);
        QCOMPARE(d.names.saved.count(uid), size_t(closed ? 1 : 0));
        // Written without: told as well
        QVERIFY(d.write({data(), Protection::Password, "two", false}));
        d.names.closed = false;
        QVERIFY(d.write({data(), Protection::None, "two", false}));
        QCOMPARE(d.lines.back(), std::string("finished: Password removed. The directory of the tag could not be "
                                             "changed and keeps its key."));
    }
}

void TestCoreFlow::writeWrongTag()
{
    // Refused by the check
    FakeClassic mini(20);
    Device d(&mini);
    QVERIFY(d.write({data(), Protection::Keep, {}, false}));
    COMPARE_LINES(d.lines, {"failed refused: OpenSpool needs a MIFARE Classic tag with 1K or 4K."});
    QCOMPARE(mini.writes, 0);
    // And by the flow, should the check fail
    osc::openspool::WriteFlow flow(&d.names);
    osc::Text error;
    FakeClassic tag(64);
    Device e(&tag);
    const std::vector<std::tuple<const char *, const char *, const char *>> cases{
        {"09", "MIFARE_MINI", "OpenSpool needs a MIFARE Classic tag with 1K or 4K."},
        {"20", "MIFARE_DESFIRE", "OpenSpool needs an NTAG21x or a MIFARE Classic 1K/4K tag."}};
    for (const auto &c : cases) {
        QVERIFY(flow.start({data(), Protection::Keep, {}, false}, &error));
        QVERIFY(flow.check(e.analyze()).empty());
        flow.cleared();
        const osc::FlowNext n = flow.reply(corebridge::toReply({{u"status"_s, u"ok"_s},
                                                                {u"uid"_s, u"3A1C6DAE"_s},
                                                                {u"sak"_s, QString::fromUtf8(std::get<0>(c))},
                                                                {u"type"_s, QString::fromUtf8(std::get<1>(c))}}));
        QCOMPARE(n.code, std::string("wrong_tag"));
        QCOMPARE(n.message.render(), std::string(std::get<2>(c)));
        QVERIFY(!resetHint(n));
    }
}

void TestCoreFlow::writeTagChanged()
{
    const std::string changed = "failed tag_mismatch: The tag changed after the check; nothing written.";
    FakeClassic tag(64);
    Device d(&tag);
    d.afterCheck = [&tag] { tag.uid = u"11223344"_s; };
    QVERIFY(d.write({data(), Protection::Keep, {}, false}));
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
    QVERIFY(e.write({data(), Protection::Keep, {}, false}));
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
    QVERIFY(f.write({data(), Protection::Keep, {}, false}));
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
    QVERIFY(flow.start({data(), Protection::Keep, {}, false}, &error));
    QVERIFY(idle(true));
    QVERIFY(!flow.check({}).empty());
    QVERIFY(idle(true));
    QVERIFY(flow.check(report).empty());
    QVERIFY(!flow.check({}).empty()); // the last check counts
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
    QVERIFY(flow.start({data(), Protection::Lock, {}, false}, &error));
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
    QVERIFY(flow.start({data(), Protection::Keep, {}, false}, &error));
    flow.check(report);
    flow.cleared();
    n = flow.noAnswer();
    QCOMPARE(n.code, std::string("no_answer"));
    QCOMPARE(n.message.render(), std::string("The reader did not answer."));
    QVERIFY(!resetHint(n) && !n.readerError);
}

void TestCoreFlow::bambuRead()
{
    const osc::bambu::Dump dump = original();
    FakeClassic tag(64);
    tag.memory = corebridge::toQByteArray(dump.data);
    Device d = magicDevice(&tag);
    osc::bambu::ReadFlow flow(hmac);
    const osc::FlowNext n = d.read(&flow);
    QVERIFY(n.kind == Do::Finished && n.code.empty() && n.message.isEmpty());
    COMPARE_LINES(d.lines, {
        "> bamburead",
        "log: Reading the Bambu tag ... (place it on the reader)",
        "finished: ",
    });
    QCOMPARE(flow.identity().uid, std::string("3A1C6DAE"));
    QCOMPARE(flow.dump().uid, std::string("3A1C6DAE"));
    QVERIFY(flow.dump().isValid());
    QCOMPARE(osc::toHex(flow.dump().data.substr(48, 10)), osc::toHex(dump.data.substr(48, 10))); // key A, bits
    // Only once
    const osc::Reply good = corebridge::toReply(readBambu(&tag));
    QVERIFY(flow.notSent().code.empty());
    QVERIFY(flow.noAnswer().code.empty());
    QVERIFY(flow.reply(good).kind == Do::Failed);
    QVERIFY(flow.dump().isValid());
    // Nothing left of the last tag
    flow.start();
    QCOMPARE(flow.reply(reply("error", "no_tag")).code, std::string("no_tag"));
    QVERIFY(!flow.dump().isValid() && flow.identity().uid.empty());
    QVERIFY(flow.notSent().code.empty());
    QVERIFY(flow.reply(good).kind == Do::Failed);
}

void TestCoreFlow::bambuReadFails_data()
{
    QTest::addColumn<QByteArray>("answer");
    QTest::addColumn<QString>("code");
    QTest::addColumn<QString>("text");
    QTest::addColumn<bool>("readerError");
    QTest::addColumn<bool>("analyse");
    QTest::newRow("no data") << R"({"status":"error","code":"no_data","message":"No %1"})"_ba << u"no_data"_s
                             << u"This is no Bambu Lab tag or clone."_s << false << true;
    QTest::newRow("other type") << R"({"status":"error","code":"wrong_tag","message":"No"})"_ba << u"wrong_tag"_s
                                << u"This is no Bambu Lab tag or clone."_s << false << false;
    QTest::newRow("read failed") << R"({"status":"error","code":"read_failed","message":"Bad %1"})"_ba << u"read_failed"_s
                                 << u"Bad %1"_s << true << true;
    QTest::newRow("no tag") << R"({"status":"error","code":"no_tag","message":"None"})"_ba << u"no_tag"_s << u"None"_s
                            << true << false;
    QTest::newRow("no code") << R"({"status":"error"})"_ba << u"failed"_s << QString() << true << false;
    QTest::newRow("no blocks") << R"({"status":"ok","uid":"3A1C6DAE"})"_ba << u"unexpected_reply"_s
                               << u"Unexpected Bambu response (block data)."_s << false << false;
    QTest::newRow("odd block") << R"({"status":"ok","uid":"3A1C6DAE","blocks":["00",5]})"_ba << u"unexpected_reply"_s
                               << u"Unexpected Bambu response (block data)."_s << false << false;
}

void TestCoreFlow::bambuReadFails()
{
    QFETCH(QByteArray, answer);
    QFETCH(QString, code);
    QFETCH(QString, text);
    QFETCH(bool, readerError);
    QFETCH(bool, analyse);
    Device d([&](const QJsonObject &) { return QJsonDocument::fromJson(answer).object(); });
    osc::bambu::ReadFlow flow(hmac);
    const osc::FlowNext n = d.read(&flow);
    QVERIFY(n.kind == Do::Failed);
    QCOMPARE(QString::fromStdString(n.code), code);
    QCOMPARE(QString::fromStdString(n.message.render()), text);
    QCOMPARE(n.readerError, readerError);
    QCOMPARE(n.hint == osc::FlowNext::Hint::Analyse, analyse);
    QVERIFY(!flow.dump().isValid());
    flow.start();
    QCOMPARE(flow.notSent().code, std::string("busy"));
    flow.start();
    const osc::FlowNext silent = flow.noAnswer();
    QCOMPARE(silent.code, std::string("no_answer"));
    QCOMPARE(silent.message.render(), std::string("The reader did not answer."));
    QVERIFY(silent.readerError);
}

void TestCoreFlow::bambuSectorFails_data()
{
    QTest::addColumn<int>("sector");
    QTest::addColumn<bool>("login"); // else the read fails
    QTest::addColumn<int>("times");
    for (const int sector : {0, 8, 15}) {
        for (const bool login : {true, false}) {
            for (const int times : {1, 2})
                QTest::addRow("sector %d, %s, %d", sector, login ? "login" : "read", times) << sector << login << times;
        }
    }
}

// One failure is no other tag, two are
void TestCoreFlow::bambuSectorFails()
{
    QFETCH(int, sector);
    QFETCH(bool, login);
    QFETCH(int, times);
    FakeClassic tag(64);
    tag.memory = corebridge::toQByteArray(original().data);
    int left = 0;
    Device d([&](const QJsonObject &o) {
        const int block = o.value(u"block"_s).toInt();
        if (o.value(u"cmd"_s) == u"mfcread"_s && block == sector * 4 && left > 0) {
            --left;
            return login ? loginFailed(block) : readFailed(block);
        }
        return tag.handle(o);
    });
    d.splits = true;
    osc::bambu::ReadFlow flow(hmac);
    QVERIFY(d.read(&flow).kind == Do::Finished);
    const osc::Bytes whole = flow.dump().data;
    left = times;
    tag.reads = 0;
    const osc::FlowNext n = d.read(&flow);
    QCOMPARE(left, 0);
    if (times == 1) {
        QVERIFY(n.kind == Do::Finished && flow.dump().isValid());
        QVERIFY(flow.dump().data == whole);
        QCOMPARE(tag.reads, 16);
        return;
    }
    QVERIFY(n.kind == Do::Failed && !flow.dump().isValid());
    QCOMPARE(n.code, std::string(login && sector == 0 ? "no_data" : "read_failed"));
}

// Each sector has its own two repeats
void TestCoreFlow::bambuEverySectorFailsOnce()
{
    FakeClassic tag(64);
    tag.memory = corebridge::toQByteArray(original().data);
    QHash<int, int> asked;
    Device d([&](const QJsonObject &o) {
        const int block = o.value(u"block"_s).toInt();
        const int nth = o.value(u"cmd"_s) == u"mfcread"_s ? asked[block]++ : 2;
        return nth == 0 ? loginFailed(block) : nth == 1 ? readFailed(block) : tag.handle(o);
    });
    d.splits = true;
    osc::bambu::ReadFlow flow(hmac);
    QVERIFY(d.read(&flow).kind == Do::Finished);
    QVERIFY(flow.dump().isValid());
    QCOMPARE(asked.size(), 16);
    QCOMPARE(tag.reads, 16);
}

// Reading back a right clone meets one failure
void TestCoreFlow::cloneCheckFailsOnce()
{
    for (const bool login : {true, false}) {
        FakeClassic tag(64);
        tag.block0Writable = true;
        bool written = false, failed = false;
        Device d([&](const QJsonObject &o) {
            const int block = o.value(u"block"_s).toInt();
            written = written || o.value(u"cmd"_s) == u"mfcwrite"_s;
            if (written && !failed && o.value(u"cmd"_s) == u"mfcread"_s && block == 32) {
                failed = true;
                return login ? loginFailed(block) : readFailed(block);
            }
            return tag.handle(o);
        });
        d.splits = true;
        d.clone(original("11223344"));
        QVERIFY(failed);
        QVERIFY2(d.cloner.result().verified, d.lines.back().c_str());
    }
}

// One failure at every command of every mode
void TestCoreFlow::oneFailure_data()
{
    QTest::addColumn<int>("mode");
    const std::vector<Mode> modes = allModes();
    for (size_t i = 0; i < modes.size(); ++i)
        QTest::newRow(modes[i].name) << int(i);
}

void TestCoreFlow::oneFailure()
{
    static const std::vector<Mode> modes = allModes();
    QFETCH(int, mode);
    const Mode &m = modes[size_t(mode)];
    Scene whole = m.scene();
    const QString result = whole.go();
    const QByteArray content = whole.content();
    QVERIFY2(!result.startsWith(u"failed"_s) && !result.startsWith(u"refused"_s) && !result.startsWith(u"invalid"_s),
             qPrintable(result));
    const int commands = int(whole.air.sent.size());
    const auto times = [](const Scene &s, QJsonObject cmd) {
        cmd.remove(u"timeout"_s);
        return std::count_if(s.air.sent.begin(), s.air.sent.end(), [&cmd](QJsonObject one) {
            one.remove(u"timeout"_s);
            return one == cmd;
        });
    };
    const QByteArray before = m.scene().content();
    int failures = 0, ends = 0;
    QStringList gaps;
    std::map<QString, int> stopped;
    for (int k = 0; k < commands; ++k) {
        const QJsonObject cmd = whole.air.sent.at(k);
        const QString kind = neverRepeated(cmd);
        for (const Failure &f : failuresOf(cmd)) {
            Scene s = m.scene();
            s.air.failures = {{k, f}};
            const QString got = s.go();
            ++failures;
            const bool same = got == result && s.content() == content;
            const QString where = u"%1/%2 %3: %4"_s.arg(k).arg(commands).arg(
                QString::fromUtf8(QJsonDocument(cmd).toJson(QJsonDocument::Compact)).left(110), f.text());
            // A refused login sent no write.
            // write_failed: the OpenPrintTag flow asks the tag
            const bool asks = cmd.value(u"cmd"_s) == u"i15xfer"_s && f.code == u"write_failed"_s;
            // Old UID: block 0 is not stored
            const bool shown = kind == u"block 0"_s && f.code == u"tag_lost"_s && !f.stored;
            if (!kind.isEmpty() && f.code != u"auth_failed"_s && !asks && !shown && times(s, cmd) > times(whole, cmd))
                gaps << where + u" -> sent again ("_s + kind + u')';
            if (waitsLong(s.air.sent, k, f))
                gaps << where + u" -> waits long"_s;
            if (saysUnchanged(s.end) && s.content() != before)
                gaps << where + u" -> changed, but "_s + got.left(200);
            if (same)
                continue;
            // The reader has searched all the time
            const bool told = (got.startsWith(u"failed "_s) && !got.startsWith(u"failed :"_s)) || got.startsWith(u"refused"_s)
                              || got.contains(u"No tag identified"_s);
            if (cmd.value(u"cmd"_s) == u"select"_s && told) {
                ++ends;
                ++stopped[u"search"_s];
                continue;
            }
            // Old privacy password, or open AFI, DSFID, EAS
            const bool warned = (kind == u"password"_s || kind == u"lock"_s) && got.count(u"; "_s) > result.count(u"; "_s)
                                && got.startsWith(result.section(u'.', 0, 0));
            const bool counted = m.countsPasswords && (cmd.contains(u"pwd"_s) || cmd.contains(u"newpwd"_s));
            if ((kind.isEmpty() && !counted)
                || (!warned && (!got.startsWith(u"failed "_s) || got.startsWith(u"failed :"_s)))) {
                gaps << where + u" -> "_s + (got == result ? u"other content"_s : got.left(200));
                continue;
            }
            ++ends;
            ++stopped[kind.isEmpty() ? u"password limit"_s : kind];
        }
    }
    QString kinds;
    for (const auto &[kind, n] : stopped)
        kinds += u" %1 %2"_s.arg(kind).arg(n);
    qInfo("%d commands, %d failures, %d stop:%s", commands, failures, ends, qPrintable(kinds));
    QVERIFY2(gaps.isEmpty(), qPrintable(u"%1 gaps\n"_s.arg(gaps.size()) + gaps.mid(0, 60).join(u'\n')));
}

// Badly placed tag: whole flows through the firmware
void TestCoreFlow::noisyAir_data()
{
    QTest::addColumn<int>("percent");
    QTest::newRow("10 %") << 10;
    QTest::newRow("17 %") << 17;
    QTest::newRow("25 %") << 25;
}

void TestCoreFlow::noisyAir()
{
    QFETCH(int, percent);
    using Run = std::function<QString(Device *)>;
    using Chip = NoisyReader::Chip;
    enum class Tag { Ntag213, Ntag215, Limited, Classic, Cuid, Bambu, Slix2 };
    struct Flow
    {
        const char *name;
        Tag tag;
        Run run, before;
        int most; // failures in percent
    };
    osc::openspool::WriteRequest small = spool(Protection::Password, "one");
    small.data.brand = "Ab";
    const Run plain = spoolWrite(spool(Protection::Keep)), one = spoolWrite(spool(Protection::Password, "one")),
              two = spoolWrite(spool(Protection::Password, "two", "ABS")), open = spoolWrite(unprotect());
    const Run resetClone = [](Device *d) {
        d->saved = original("11223344");
        return resetTag(d);
    };
    osc::opt::Request withPassword = pla();
    withPassword.protection = Protection::Password;
    // More than 1 %: no further tries for
    // block 0, a counting tag and NFC-V
    const std::vector<Flow> flows{
        {"NTAG, analysis", Tag::Ntag215, ::analysed, {}, 1},
        {"NTAG, read", Tag::Ntag215, ::ntagRead, plain, 1},
        {"NTAG, OpenSpool write", Tag::Ntag215, plain, {}, 1},
        {"NTAG, OpenSpool rewrite", Tag::Ntag215, plain, one, 1},
        {"NTAG, OpenSpool password", Tag::Ntag215, one, {}, 1},
        {"NTAG, OpenSpool new password", Tag::Ntag215, two, one, 1},
        {"NTAG, OpenSpool unprotect", Tag::Ntag215, open, one, 1},
        {"NTAG, reset", Tag::Ntag215, ::resetTag, one, 1},
        {"NTAG with limit, OpenSpool password", Tag::Limited, one, {}, 30},
        {"NTAG, TigerTag write", Tag::Ntag213, ::tigerWrite, {}, 1},
        {"NTAG, TigerTag read", Tag::Ntag213, ::tigerRead, ::tigerWrite, 1},
        {"Classic, analysis", Tag::Classic, ::analysed, one, 1},
        {"Classic, OpenSpool write", Tag::Classic, plain, {}, 1},
        {"Classic, OpenSpool password", Tag::Classic, one, {}, 1},
        {"Classic, OpenSpool new password", Tag::Classic, two, one, 1},
        {"Classic, OpenSpool unprotect", Tag::Classic, open, one, 1},
        {"Classic, reset", Tag::Classic, ::resetTag, one, 1},
        {"Bambu, analysis", Tag::Bambu, ::analysed, {}, 1},
        {"Bambu, read", Tag::Bambu, ::bambuRead, {}, 1},
        {"CUID, analysis", Tag::Cuid, ::analysed, {}, 3},
        {"CUID, Bambu clone", Tag::Cuid, ::bambuClone(), {}, 12},
        {"CUID, reset of a clone", Tag::Cuid, resetClone, ::bambuClone(), 1},
        {"NFC-V, analysis", Tag::Slix2, ::analysed, {}, 1},
        {"NFC-V, OpenPrintTag write", Tag::Slix2, ::printTagWrite(pla()), {}, 15},
        {"NFC-V, OpenPrintTag password", Tag::Slix2, ::printTagWrite(withPassword, "one"), {}, 45},
    };
    QStringList wrong;
    for (const Flow &flow : flows) {
        const int Runs = flow.most > 1 ? 60 : 30; // else chance decides
        int failed = 0, sent = 0, commands = 0;
        std::map<QString, int> reasons;
        for (const Chip chip : {Chip::Mfrc522, Chip::Clrc663, Chip::Pn532}) {
            if (flow.tag == Tag::Slix2 && chip != Chip::Clrc663)
                continue;
            QString expected;
            QByteArray content;
            // The first one without noise
            for (int run = 0; run <= Runs; ++run) {
                NoisyReader reader(chip);
                std::function<QByteArray()> memory;
                const auto put = [&](auto tag, auto bytes) {
                    reader.put(tag);
                    memory = [tag, bytes] {
                        const auto &all = bytes(*tag);
                        return QByteArray(reinterpret_cast<const char *>(all.data()), qsizetype(all.size()));
                    };
                };
                const auto pages = [](const fake::Ntag &t) { return t.pages; };
                const auto blocks = [](const fake::Mfc1k &t) { return t.blocks; };
                const fake::Bytes uid7{0x04, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66}, uid4{0x55, 0x66, 0x77, 0x88};
                std::shared_ptr<fake::NoisyTag<fake::Ntag>> ntag;
                if (flow.tag == Tag::Slix2) {
                    const auto tag = std::make_shared<fake::NoisyTagV>(&reader.noise, *fake::slix2());
                    reader.put(std::static_pointer_cast<fake::TagV>(tag));
                    memory = [tag] {
                        return corebridge::toQByteArray(::memory(*tag)) + QByteArray::number(tag->pointer) + ','
                               + QByteArray::number(tag->conditions) + ',' + QByteArray::number(tag->afi);
                    };
                } else if (flow.tag == Tag::Ntag213 || flow.tag == Tag::Ntag215 || flow.tag == Tag::Limited) {
                    const bool small = flow.tag == Tag::Ntag213;
                    ntag = std::make_shared<fake::NoisyTag<fake::Ntag>>(&reader.noise, uid7, uint8_t(small ? 0x29 : 0x83),
                                                                       uint8_t(small ? 0x0F : 0x11));
                    ntag->pages[14] = small ? 0x12 : 0x3E;
                    if (flow.tag == Tag::Limited)
                        ntag->pages[0x84 * 4] = 0x07;
                    put(ntag, pages);
                } else {
                    const auto tag = std::make_shared<fake::NoisyTag<fake::Mfc1k>>(&reader.noise, uid4, flow.tag == Tag::Cuid);
                    if (flow.tag == Tag::Bambu) {
                        const osc::Bytes dump = original("55667788").data;
                        std::copy(dump.begin(), dump.end(), tag->blocks.begin());
                    }
                    put(tag, blocks);
                }
                Scene s;
                s.air.tag = [&reader](const QJsonObject &o) { return reader.request(o); };
                s.reader = osc::json::readInfo(corebridge::Value(reader.request({{u"cmd"_s, u"ping"_s}})));
                s.run = flow.run;
                if (flow.before)
                    s.saved = prepared(s, flow.before);
                const QByteArray before = memory();
                if (run)
                    reader.noise.start(percent, uint32_t(run + 1000 * int(chip)));
                const QString got = s.go();
                reader.noise.stop();
                commands += int(s.air.sent.size());
                if (!run) {
                    expected = got;
                    content = memory();
                    QVERIFY2(!got.startsWith(u"failed"_s) && !got.startsWith(u"refused"_s) && !got.startsWith(u"invalid"_s),
                             qPrintable(QString::fromLatin1(flow.name) + got));
                    continue;
                }
                ++sent;
                const bool same = got == expected && memory() == content;
                const QString where = u"%1, reader %2, run %3: "_s.arg(QString::fromLatin1(flow.name)).arg(int(chip)).arg(run);
                if (saysUnchanged(s.end) && memory() != before)
                    wrong << where + u"changed, but "_s + got.left(200);
                if (ntag && ntag->refusedPwds)
                    wrong << where + u"password counted"_s;
                if (same)
                    continue;
                ++failed;
                ++reasons[got.left(110)];
                if (got.startsWith(u"finished"_s) && s.end.kind == Do::Finished && got == expected)
                    wrong << where + u"other content"_s;
            }
        }
        QString line = u"%1 of %2 failed: %3 (%4 commands)"_s.arg(failed).arg(sent).arg(QString::fromLatin1(flow.name)).arg(commands);
        for (const auto &[reason, n] : reasons)
            line += u"\n      %1x %2"_s.arg(n).arg(QString(reason).replace(u'\n', u' '));
        qInfo("%s", qPrintable(line));
        if (failed * 100 > flow.most * (percent > 17 ? 2 : 1) * sent)
            wrong << line;
    }
    QVERIFY2(wrong.isEmpty(), qPrintable(wrong.join(u'\n')));
}

// The next command fails too: told right?
void TestCoreFlow::twoFailures()
{
    static const std::vector<Mode> modes = allModes();
    QFETCH(int, mode);
    const Mode &m = modes[size_t(mode)];
    Scene whole = m.scene();
    const QByteArray before = whole.content();
    whole.go();
    int failures = 0;
    QStringList wrong;
    for (int k = 0; k < int(whole.air.sent.size()); ++k) {
        const QJsonObject cmd = whole.air.sent.at(k);
        if (!osc::changesTag(corebridge::toJsonObject(cmd)))
            continue;
        const bool nfcV = cmd.value(u"cmd"_s) == u"i15xfer"_s;
        const QList<Failure> firsts = failuresOf(cmd);
        for (const Failure &f : firsts) {
            if (f.at >= 0 && f.at != firsts.last().at && f.stored) // oneFailure() has every block
                continue;
            Scene one = m.scene();
            one.air.failures = {{k, f}};
            one.go();
            // NFC-V: field off, random number, password, command
            const int last = std::min(k + (nfcV ? 4 : 1), int(one.air.sent.size()) - 1);
            for (int next = k + 1; next <= last; ++next) {
                std::map<QString, Failure> all; // per code the one that changes most
                for (const Failure &g : failuresOf(one.air.sent.at(next)))
                    all[g.code] = g;
                if (nfcV)
                    all[u"tag_error"_s] = {u"tag_error"_s};
                for (const auto &[code, g] : all) {
                    Scene s = m.scene();
                    s.air.failures = {{k, f}, {next, g}};
                    const QString got = s.go();
                    ++failures;
                    if (saysUnchanged(s.end) && s.content() != before)
                        wrong << u"%1 %2: %3, then %4: %5 -> %6"_s.arg(k).arg(
                            QString::fromUtf8(QJsonDocument(cmd).toJson(QJsonDocument::Compact)).left(90), f.text()).arg(next)
                                     .arg(g.text(), got.left(160));
                }
            }
        }
    }
    qInfo("%d pairs", failures);
    QVERIFY2(wrong.isEmpty(), qPrintable(u"%1 wrong\n"_s.arg(wrong.size()) + wrong.mid(0, 40).join(u'\n')));
}

void TestCoreFlow::twoFailuresTold_data()
{
    QTest::addColumn<QString>("mode");
    QTest::addColumn<QString>("cmd");
    QTest::addColumn<QString>("request"); // NFC-V: starts with
    QTest::addColumn<QStringList>("codes");
    QTest::addColumn<QString>("second"); // request of the second one
    QTest::addColumn<QString>("end");
    const auto row = [](const char *name, const char *mode, const char *cmd, const char *request, const QStringList &codes,
                        const char *second, const char *end) {
        QTest::newRow(name) << QString::fromLatin1(mode) << QString::fromLatin1(cmd) << QString::fromLatin1(request) << codes
                            << QString::fromLatin1(second) << QString::fromLatin1(end);
    };
    row("write, login then lost", "NTAG, OpenSpool rewrite", "ntagwrite", "", {u"auth_failed"_s, u"tag_lost"_s}, "", "write_failed");
    row("unprotect, login then lost", "NTAG, OpenSpool unprotect", "ntagunprotect", "", {u"auth_failed"_s, u"tag_lost"_s}, "",
        "write_failed");
    row("TigerTag, lost then no answer to its model", "NTAG, TigerTag write", "ntagwrite", "", {u"tag_lost"_s, u"wrong_tag"_s}, "",
        "tag_lost");
    for (const char *code : {"tag_lost", "tag_error"}) {
        const QStringList codes{u"tag_lost"_s, QString::fromLatin1(code)};
        row(QByteArray("SLIX2, data then password ").append(code), "NFC-V, OpenPrintTag rewrite", "i15xfer", "21", codes, "B3", "write_failed");
        row(QByteArray("SLIX2, new password, data then password ").append(code), "NFC-V, OpenPrintTag new password", "i15xfer", "21",
            codes, "B3", "write_failed");
    }
}

void TestCoreFlow::twoFailuresTold()
{
    QFETCH(QString, mode);
    QFETCH(QString, cmd);
    QFETCH(QString, request);
    QFETCH(QStringList, codes);
    QFETCH(QString, second);
    QFETCH(QString, end);
    const std::vector<Mode> modes = allModes();
    const auto m = std::find_if(modes.begin(), modes.end(), [&mode](const Mode &one) { return mode == QLatin1String(one.name); });
    QVERIFY(m != modes.end());
    const auto find = [&cmd](const Scene &s, const QString &start, int from) {
        for (int i = from; i < int(s.air.sent.size()); ++i) {
            const QJsonObject c = s.air.sent.at(i);
            if (c.value(u"cmd"_s) == cmd && (start.isEmpty() || c.value(u"data"_s).toString().startsWith(start)))
                return i;
        }
        return -1;
    };
    Scene s = m->scene();
    s.go();
    const int first = find(s, request, 0);
    QVERIFY(first >= 0);
    s = m->scene();
    s.air.failures = {{first, {codes.at(0)}}};
    s.go();
    QVERIFY(s.end.kind == Do::Finished);
    const int next = find(s, second, first + 1);
    QVERIFY(next > first);
    s = m->scene();
    s.air.failures = {{first, {codes.at(0)}}, {next, {codes.at(1)}}};
    const QString got = s.go();
    QVERIFY(s.end.kind == Do::Failed);
    QVERIFY2(QString::fromStdString(s.end.code) == end, qPrintable(got));
    QVERIFY(!got.contains(u"password"_s) && !saysUnchanged(s.end));
    if (cmd == u"i15xfer"_s) { // not left mute
        QCOMPARE(s.air.sent.last().value(u"cmd"_s).toString(), u"field"_s);
        QVERIFY(!s.air.sent.last().value(u"on"_s).toBool(true));
        QVERIFY(s.end.hint == osc::FlowNext::Hint::Analyse);
    }
}

void TestCoreFlow::ntagRead()
{
    FakeNtag tag(u"NTAG215"_s);
    Device d(&tag);
    osc::ntag::ReadFlow flow;
    const osc::FlowNext n = d.read(&flow);
    QVERIFY(n.kind == Do::Finished && n.code.empty() && n.message.isEmpty());
    QCOMPARE(d.lines.size(), size_t(3));
    QCOMPARE(d.lines[0], std::string("> select"));
    QCOMPARE(d.lines[1], "> ntagread uid " + flow.identity().uid);
    QCOMPARE(d.lines[2], std::string("finished: "));
    QVERIFY(flow.tag().isValid());
    QCOMPARE(flow.identity().uid.size(), size_t(14));
    // Only once
    QVERIFY(flow.notSent().code.empty());
    QVERIFY(flow.noAnswer().code.empty());
    QVERIFY(flow.reply(reply("ok")).kind == Do::Failed);
    QVERIFY(flow.tag().isValid());
    // Nothing left of the last tag
    flow.start();
    QCOMPARE(flow.reply(reply("error", "no_tag")).code, std::string("no_tag"));
    QVERIFY(!flow.tag().isValid() && flow.identity().uid.empty());
    // An NFC-V tag is named
    const TagV slix = fake::slix2();
    FakeReaderV reader({slix});
    Device v = nfcVDevice(&reader);
    const osc::FlowNext wrong = v.read(&flow);
    QVERIFY(wrong.kind == Do::Failed && !wrong.readerError);
    QCOMPARE(wrong.code, std::string("wrong_tag"));
    QVERIFY2(QString::fromStdString(wrong.message.render()).startsWith(u"This is no NTAG213/215/216 tag: "_s),
             wrong.message.render().c_str());
    QCOMPARE(v.lines.front(), std::string("> select"));
    QCOMPARE(slix->writes, 0);
}

void TestCoreFlow::ntagReadFails_data()
{
    QTest::addColumn<QByteArray>("select");
    QTest::addColumn<QByteArray>("read");
    QTest::addColumn<QString>("code");
    QTest::addColumn<QString>("text");
    QTest::addColumn<bool>("shown");
    const QByteArray tag = R"({"status":"ok","uid":"04A1B2C3D4E5F6"})"_ba;
    const QString odd = u"Unexpected answer from the reader (NTAG data)."_s;
    QTest::newRow("no tag") << R"({"status":"error","code":"no_tag","message":"None"})"_ba << QByteArray() << u"no_tag"_s
                            << QString() << true;
    QTest::newRow("no code") << R"({"status":"error"})"_ba << QByteArray() << u"failed"_s << QString() << true;
    QTest::newRow("no uid") << R"({"status":"ok"})"_ba << QByteArray() << u"unexpected_reply"_s << odd << false;
    QTest::newRow("read refused") << tag << R"({"status":"error","code":"auth_failed","message":"No"})"_ba
                                  << u"auth_failed"_s << QString() << true;
    QTest::newRow("no pages") << tag << R"({"status":"ok","uid":"04A1B2C3D4E5F6"})"_ba << u"unexpected_reply"_s << odd
                              << false;
    const QByteArray wrong = R"({"status":"error","code":"wrong_tag","message":"Not an NTAG213/215/216 tag"})"_ba;
    QTest::newRow("other tag") << R"({"status":"ok","uid":"C0FFEE01","type":"MIFARE_1K","sak":"08","atqa":"0004"})"_ba
                               << wrong << u"wrong_tag"_s
                               << u"This is no NTAG213/215/216 tag: MIFARE Classic 1K, UID C0FFEE01, ATQA 0004, SAK 08"_s
                               << false;
    // Known as one: the reader's own text
    QTest::newRow("known model") << R"({"status":"ok","uid":"04A1B2C3D4E5F6","getver":"0004040201001103"})"_ba << wrong
                                 << u"wrong_tag"_s << QString() << true;
}

void TestCoreFlow::ntagReadFails()
{
    QFETCH(QByteArray, select);
    QFETCH(QByteArray, read);
    QFETCH(QString, code);
    QFETCH(QString, text);
    QFETCH(bool, shown);
    Device d([&](const QJsonObject &o) {
        const bool first = o.value("cmd"_L1).toString() == "select"_L1;
        return QJsonDocument::fromJson(first ? select : read).object();
    });
    osc::ntag::ReadFlow flow;
    const osc::FlowNext n = d.read(&flow);
    QVERIFY(n.kind == Do::Failed);
    QCOMPARE(QString::fromStdString(n.code), code);
    if (!shown)
        QCOMPARE(QString::fromStdString(n.message.render()), text);
    QCOMPARE(n.readerError, shown);
    QCOMPARE(int(d.lines.size()), read.isEmpty() ? 2 : 3);
    QVERIFY(!flow.tag().isValid());
    flow.start();
    QCOMPARE(flow.notSent().code, std::string("busy"));
    flow.start();
    const osc::FlowNext silent = flow.noAnswer();
    QCOMPARE(silent.code, std::string("no_answer"));
    QCOMPARE(silent.message.render(), std::string("The reader did not answer."));
    QVERIFY(silent.readerError);
}

void TestCoreFlow::cloneCuid()
{
    const osc::bambu::Dump dump = original("11223344");
    FakeClassic tag(64);
    tag.block0Writable = true;
    Device d = magicDevice(&tag);
    d.yes = false;
    d.clone(dump);
    COMPARE_LINES(d.lines, {
        "ask magic-cuid",
        "log: Cancelled.",
        "failed declined: Cancelled.",
    });
    QCOMPARE(tag.writes, 0);
    d.yes = true;
    d.lines.clear();
    d.clone(dump);
    QCOMPARE(corebridge::toBytes(tag.memory), dump.data);
    QCOMPARE(count(d.lines, KeepTag), 1);
    QVERIFY(contains(d.lines, "log: Bambu clone written and checked."));
    // Block 0 stays writable
    const std::string warning = "Do not put this tag into the AMS: it overwrites such tags and makes them unusable.";
    QCOMPARE(d.lines.back(), "finished: Warning: " + warning);
    QVERIFY(d.end.kind == Do::Finished && d.end.code.empty());
    QVERIFY(d.cloner.result().ams == osc::bambu::Ams::Writable);
    QCOMPARE(d.cloner.result().amsWarning.render(), warning);
    QVERIFY(d.cloner.result().verified);
    QCOMPARE(d.cloner.result().card.uid, std::string("3A1C6DAE"));
    QVERIFY(d.cloner.result().path == osc::tagid::ClonePath::Cuid);
    // Nothing left of the last clone
    osc::Text error;
    QVERIFY(d.cloner.start(dump, &error));
    QVERIFY(!d.cloner.result().verified);
    QVERIFY(d.cloner.result().ams == osc::bambu::Ams::NotChecked);
}

void TestCoreFlow::cloneFuid()
{
    const osc::bambu::Dump dump = original("11223344");
    FakeClassic tag(64);
    tag.block0Writable = true;
    tag.extraMagic = QStringList{u"fuid"_s};
    // Takes block 0 only once
    Device d([&tag](const QJsonObject &o) {
        if (o.value(u"cmd"_s) == u"bamburead"_s)
            return readBambu(&tag);
        const QJsonObject r = tag.handle(o);
        if (tag.uid == u"11223344"_s)
            tag.block0Writable = false;
        return r;
    });
    d.clone(dump);
    QVERIFY(contains(d.lines, "ask magic-fuid"));
    QCOMPARE(d.lines.back(), std::string("finished: The AMS cannot overwrite this tag."));
    QVERIFY(d.cloner.result().ams == osc::bambu::Ams::Safe);
    QVERIFY(d.cloner.result().amsWarning.isEmpty());
    // Both keys of sector 0, key B marked
    const std::string keyA = osc::toHex(dump.data.substr(48, 6));
    QVERIFY(contains(d.lines, "> mfcwprobe block 0 uid 11223344 key " + keyA));
    QVERIFY(contains(d.lines, "> mfcwprobe block 0 uid 11223344 key B0B1B2B3B4B5 keyb"));
    // The question names the UID
    FakeClassic other(64);
    other.extraMagic = QStringList{u"fuid"_s};
    Device e = magicDevice(&other);
    osc::Text error;
    QVERIFY(e.cloner.start(dump, &error));
    QVERIFY(e.cloner.check(e.analyze()).empty());
    const osc::FlowNext n = e.cloner.cleared();
    QVERIFY(n.kind == Do::Ask && n.question.kind == osc::Question::Kind::Warning);
    QVERIFY(!n.question.checkText.isEmpty() && !n.question.acceptText.isEmpty());
    QCOMPARE(n.question.text.render(), std::string("A FUID tag takes a UID only once. After this write it "
                                                   "keeps UID 11223344 for good.\n\nWrite the clone?"));
}

void TestCoreFlow::cloneFuidStopped_data()
{
    QTest::addColumn<int>("sectors"); // written before the break
    QTest::addColumn<int>("blocks");  // of the next one
    QTest::newRow("only block 0") << 0 << 0;
    QTest::newRow("within sector 0") << 0 << 1;
    QTest::newRow("after sector 0") << 1 << 0;
    QTest::newRow("within sector 5") << 5 << 2;
    QTest::newRow("only the last trailer missing") << 15 << 3;
}

// UID written: the same clone goes on
void TestCoreFlow::cloneFuidStopped()
{
    QFETCH(int, sectors);
    QFETCH(int, blocks);
    const osc::bambu::Dump dump = original("11223344");
    FakeClassic tag(64);
    int allowed = sectors; // -1: no break
    Device d([&, h = fuidTag(&tag)](const QJsonObject &o) {
        // Once lifted it stays away
        if (allowed >= 0 && tag.sectorsLeft < 0 && o.value(u"cmd"_s) == u"mfcwrite"_s && o.value(u"block"_s).toInt() != 0)
            tag.sectorsLeft = allowed;
        return h(o);
    });
    d.clone(dump);
    QVERIFY(contains(d.lines, "ask magic-fuid"));
    QCOMPARE(d.end.code, std::string("write_failed"));
    QCOMPARE(tag.uid, u"11223344"_s);
    tag.sectorsLeft = -1;
    for (int b = qMax(1, sectors * 4), left = blocks; left > 0; ++b, --left)
        tag.memory.replace(b * 16, 16, corebridge::toQByteArray(dump.data.substr(size_t(b) * 16, 16)));
    QVERIFY(corebridge::toBytes(tag.memory) != dump.data);
    // Lifted again at once: still half a clone
    allowed = 0;
    d.clone(dump);
    QCOMPARE(d.end.code, std::string("write_failed"));
    QVERIFY(resetHint(d.end));
    QVERIFY(d.end.uidMayDiffer); // block 0 may be written
    tag.sectorsLeft = -1;
    allowed = -1;
    d.lines.clear();
    d.clone(dump);
    QVERIFY2(d.end.kind == Do::Finished, d.end.message.render().c_str());
    QCOMPARE(corebridge::toBytes(tag.memory), dump.data);
    QVERIFY(d.cloner.result().verified);
    QVERIFY(d.cloner.result().path == osc::tagid::ClonePath::Fuid);
    QVERIFY(d.cloner.result().ams == osc::bambu::Ams::Safe);
    QCOMPARE(count(d.lines, "ask"), 0);
    QCOMPARE(count(d.lines, "> mfcwrite block 0 "), 0);
    QCOMPARE(count(d.lines, KeepTag), 1);
}

// Any other content or dump: refused
void TestCoreFlow::cloneFuidNotFinished()
{
    osc::bambu::Dump dump = original("11223344");
    for (size_t sector = 0; sector < 16; ++sector) // key B as in real dumps
        dump.data.replace(sector * 64 + 58, 6, 6, '\0');
    dump.addDerivedKeys(hmac);
    const QByteArray data = corebridge::toQByteArray(dump.data);
    const QByteArray strange = QByteArray::fromHex("123456789ABC");
    for (const char *name : {"nothing", "other dump", "block 0", "data", "written sector", "keys", "access bits",
                             "other magic", "complete"}) {
        const std::string what = name;
        FakeClassic tag(64);
        tag.uid = u"11223344"_s;
        tag.memory.replace(0, 64, data.left(64)); // stopped after sector 0
        osc::bambu::Dump wanted = dump;
        if (what == "other dump")
            wanted = original("55667788");
        else if (what == "block 0")
            wanted.data[8] = char(wanted.data[8] ^ 1);
        else if (what == "data")
            tag.memory[20 * 16 + 3] = char(0x77);
        else if (what == "written sector")
            tag.memory[16] = char(tag.memory[16] ^ 1);
        else if (what == "keys")
            tag.setTrailer(9, strange, QByteArray::fromHex("FF0780"), 0x69, strange);
        else if (what == "access bits")
            tag.setTrailer(9, mfc::transportKey(), QByteArray::fromHex("7F0788"), 0x40, mfc::transportKey());
        else if (what == "other magic")
            tag.extraMagic = QStringList{u"gen3"_s};
        else if (what == "complete")
            tag.memory = data;
        const QByteArray before = tag.memory;
        Device d = magicDevice(&tag);
        d.clone(wanted);
        if (what == "nothing") {
            QVERIFY2(d.end.kind == Do::Finished, d.end.message.render().c_str());
            QCOMPARE(tag.memory, data);
            continue;
        }
        QVERIFY2(d.end.code == "refused", name);
        QCOMPARE(tag.writes, 0);
        QCOMPARE(tag.memory, before);
        // Emptied, it takes the rest
        const bool isLeft = what == "data";
        QVERIFY2((d.end.message.render().find("The tag is not empty") == 0) == isLeft, (what + ": " + d.end.message.render()).c_str());
        if (isLeft) {
            osc::tagreset::Flow flow;
            flow.start({});
            QVERIFY(flow.check(d.analyze()).empty());
            osc::tagreset::Job job;
            osc::JobNext n = job.start(flow.plan());
            while (n.kind == JobDo::Send)
                n = job.reply(corebridge::toReply(d.handle(corebridge::toQJsonObject(n.command))));
            QVERIFY2(n.kind == JobDo::Finished, n.error.render().c_str());
            d.clone(wanted);
            QVERIFY2(d.end.kind == Do::Finished, d.end.message.render().c_str());
            QCOMPARE(tag.memory, data);
        }
    }
    // The original lies there: its sectors stay closed
    FakeClassic tag(64), real(64);
    tag.uid = real.uid = u"11223344"_s;
    tag.memory.replace(0, 64, data.left(64));
    real.memory = data;
    bool swapped = false;
    Device d([&](const QJsonObject &o) { return (swapped ? real : tag).handle(o); });
    d.afterCheck = [&swapped] { swapped = true; };
    d.clone(dump);
    QCOMPARE(d.end.code, std::string("write_failed"));
    QCOMPARE(real.memory, data);
}

// Another dump chosen: the stopped clone keeps its
void TestCoreFlow::cloneFuidOwnDump()
{
    const osc::bambu::Dump mine = original("11223344"), chosen = original("55667788");
    const QByteArray data = corebridge::toQByteArray(mine.data);
    int asked = 0;
    const auto own = [&](const std::string &uid) {
        ++asked;
        return uid == mine.uid ? mine : osc::bambu::Dump();
    };
    FakeClassic tag(64);
    tag.uid = u"11223344"_s;
    tag.memory.replace(0, 64, data.left(64)); // stopped after sector 0
    const QByteArray half = tag.memory;
    Device d = magicDevice(&tag);
    d.clone(chosen);
    QCOMPARE(d.end.code, std::string("refused"));
    QCOMPARE(tag.memory, half);
    // Another color has no such dump
    d.clone(chosen, [](const std::string &) { return osc::bambu::Dump(); });
    QCOMPARE(d.end.code, std::string("refused"));
    QVERIFY(d.cloner.dump().uid == chosen.uid);
    d.lines.clear();
    d.clone(chosen, own);
    QVERIFY2(d.end.kind == Do::Finished, d.end.message.render().c_str());
    QCOMPARE(tag.memory, data);
    QCOMPARE(d.cloner.dump().uid, mine.uid);
    QCOMPARE(asked, 1);
    QCOMPARE(count(d.lines, "ask"), 0);
    QVERIFY(contains(d.lines, "log: The tag holds a stopped clone with the UID 11223344, which is now completed."));
    // Complete now: refused, nothing written
    tag.writes = 0;
    d.clone(chosen, own);
    QCOMPARE(d.end.code, std::string("refused"));
    QCOMPARE(tag.writes, 0);
    // Then an empty magic tag: the chosen dump
    FakeClassic blank(64);
    blank.memory.replace(0, 64, data.left(64));
    osc::bambu::CloneFlow flow({[] { return fullReader(); }, {}, corebridge::hmacSha256});
    osc::Text error;
    QVERIFY(flow.start(chosen, &error, own));
    tag.memory = half;
    Device half1 = magicDevice(&tag);
    QVERIFY(flow.check(half1.analyze()).empty());
    QCOMPARE(flow.dump().uid, mine.uid);
    FakeClassic fresh(64);
    fresh.block0Writable = true;
    Device other = magicDevice(&fresh);
    QVERIFY(flow.check(other.analyze()).empty());
    QCOMPARE(flow.dump().uid, chosen.uid);
}

void TestCoreFlow::cloneUfuid()
{
    const osc::bambu::Dump dump = original("11223344");
    FakeClassic tag(64);
    tag.gen1a = true;
    tag.extraMagic = QStringList{u"uscuid"_s};
    // Without short frames there is no way
    Device d = magicDevice(&tag);
    d.reader.readers[0].raw.clear();
    d.clone(dump);
    QCOMPARE(d.lines.back(), std::string("failed not_supported: This reader cannot write UFUID tags."));
    QCOMPARE(tag.writes, 0);
    d.reader = fullReader();
    d.lines.clear();
    d.clone(dump);
    QVERIFY(contains(d.lines, "ask magic-ufuid"));
    QVERIFY(contains(d.lines, "log: Bambu clone written, checked and sealed."));
    QVERIFY(d.end.kind == Do::Finished);
    QVERIFY(d.cloner.result().verified);
    QVERIFY(d.cloner.result().ams == osc::bambu::Ams::Safe);
    QCOMPARE(corebridge::toBytes(tag.memory), dump.data);
    QVERIFY(!tag.gen1a);
    QCOMPARE(d.asked.text.render().find("After writing, the tag is sealed"), size_t(0));
    // Not empty: says what goes
    FakeClassic used(64);
    used.gen1a = true;
    used.extraMagic = QStringList{u"uscuid"_s};
    used.memory.replace(16, 4, "data");
    const QByteArray before = used.memory;
    Device e = magicDevice(&used);
    e.yes = false;
    e.clone(dump);
    QCOMPARE(e.end.code, std::string("declined"));
    QCOMPARE(e.asked.text.render().find("The clone replaces all data and the UID of tag 3A1C6DAE.\n\nAfter writing"),
             size_t(0));
    QCOMPARE(used.memory, before);
    // A covered second tag answers the backdoor
    FakeClassic top(64), below(64);
    top.gen1a = below.gen1a = true;
    top.extraMagic = QStringList{u"uscuid"_s};
    below.uid = u"11223344"_s;
    below.memory.replace(0, 5, QByteArray::fromHex("1122334444"));
    const QByteArray untouched = below.memory;
    Device f([&](const QJsonObject &o) {
        return o.value(u"cmd"_s) == u"raw"_s ? below.handle(o) : o.value(u"cmd"_s) == u"bamburead"_s ? readBambu(&top) : top.handle(o);
    });
    f.clone(dump);
    QCOMPARE(f.end.code, std::string("tag_mismatch"));
    QCOMPARE(below.memory, untouched);
}

void TestCoreFlow::cloneUfuidSealing_data()
{
    QTest::addColumn<int>("how");
    QTest::addColumn<QString>("code");
    QTest::addColumn<QString>("text");
    QTest::addColumn<bool>("hint");
    const QString still = u"The tag may not be sealed."_s;
    QTest::newRow("refused") << 0 << u"seal_failed"_s << u"Sealing failed: "_s << true;
    QTest::newRow("still Gen 1a") << 1 << u"seal_unconfirmed"_s << still << false;
    QTest::newRow("still Gen 1b") << 2 << u"seal_unconfirmed"_s << still << false;
    QTest::newRow("still UFUID") << 3 << u"seal_unconfirmed"_s << still << false;
    const QString other = u"No or another tag is on the reader; the clone may not be sealed."_s;
    QTest::newRow("gone") << 4 << u"seal_unconfirmed"_s << other << false;
    QTest::newRow("other tag") << 5 << u"seal_unconfirmed"_s << other << false;
    QTest::newRow("not sent") << 6 << u"seal_unconfirmed"_s << other << false;
    QTest::newRow("last answer lost, not sealed") << 7 << u"seal_unconfirmed"_s << still << false;
    QTest::newRow("last answer lost, sealed") << 8 << QString() << u"The AMS cannot overwrite this tag."_s << false;
    // Written and checked, sealing never began
    QTest::newRow("not started") << 9 << u"seal_failed"_s << u"Sealing failed: Busy."_s << true;
    QTest::newRow("not started, no reason")
        << 10 << u"seal_failed"_s << u"Sealing failed: The reader did not accept the command."_s << true;
}

void TestCoreFlow::cloneUfuidSealing()
{
    QFETCH(int, how);
    QFETCH(QString, code);
    QFETCH(QString, text);
    QFETCH(bool, hint);
    FakeClassic tag(64);
    tag.gen1a = true;
    tag.extraMagic = QStringList{u"uscuid"_s};
    bool sealed = false;
    const Device::Handler sealing = magicTag(&tag);
    Device d([&](const QJsonObject &o) {
        const QString cmd = o.value(u"cmd"_s).toString();
        if (cmd == u"bamburead"_s)
            return readBambu(&tag);
        if (how == 7 || how == 8) { // the last frame has no clear answer
            const bool last = o.value(u"data"_s).toString().startsWith(u"85"_s);
            if (last && how == 8)
                sealing(o);
            if (last)
                return QJsonObject{{u"status"_s, u"error"_s}, {u"code"_s, u"read_failed"_s}};
            return sealing(o);
        }
        if (o.value(u"data"_s) == u"E100"_s) {
            sealed = how != 0;
            return QJsonObject{{u"status"_s, u"error"_s}, {u"code"_s, u"tag_lost"_s}};
        }
        if (sealed && cmd == u"select"_s && how == 4)
            return QJsonObject{{u"status"_s, u"error"_s}, {u"code"_s, u"no_tag"_s}};
        QJsonObject r = tag.handle(o);
        if (sealed && cmd == u"select"_s)
            r[u"magic"_s] = QJsonArray{how == 1 ? u"gen1a"_s : how == 2 ? u"gen1b"_s : u"uscuid"_s};
        return r;
    });
    if ((how != 0 && how < 7) || how >= 9) {
        // Sealing itself goes through
        osc::Text error;
        QVERIFY(d.cloner.start(original("11223344"), &error));
        QVERIFY(d.cloner.check(d.analyze()).empty());
        d.cloner.cleared();
        QVERIFY(d.cloner.answered(true).kind == Do::Run);
        QCOMPARE(d.cloner.steps()[0].uids.front(), std::string("3A1C6DAE")); // the checked tag
        d.cloner.ended(true, {}, {}, -1);
        tag.memory = corebridge::toQByteArray(original("11223344").data);
        tag.uid = u"11223344"_s;
        osc::FlowNext n = d.cloner.reply(corebridge::toReply(readBambu(&tag)));
        QVERIFY(n.kind == Do::Run);
        QCOMPARE(n.description.render(), std::string("Seal UFUID tag"));
        QCOMPARE(d.cloner.steps().size(), size_t(9));
        QCOMPARE(d.cloner.steps()[0].uids, std::vector<std::string>{"11223344"});
        QVERIFY(!d.cloner.result().verified);
        if (how >= 9) {
            d.end = how == 9 ? d.cloner.notStarted(raw("Busy.")) : d.cloner.notStarted();
        } else {
            n = d.cloner.ended(true, {}, {}, -1);
            QVERIFY(n.kind == Do::Send);
            QCOMPARE(n.description.render(), std::string("Check sealing"));
            QJsonObject r = tag.handle({{u"cmd"_s, u"select"_s}});
            r[u"magic"_s] = QJsonArray{how == 1 ? u"gen1a"_s : how == 2 ? u"gen1b"_s : u"uscuid"_s};
            if (how == 5) {
                r[u"uid"_s] = u"55667788"_s;
                r[u"magic"_s] = QJsonArray();
            }
            d.end = how == 4   ? d.cloner.noAnswer()
                    : how == 6 ? d.cloner.notSent()
                               : d.cloner.reply(corebridge::toReply(r));
        }
    } else {
        d.clone(original("11223344"));
    }
    if (how == 8) {
        QVERIFY(d.end.kind == Do::Finished);
        QCOMPARE(QString::fromStdString(d.end.message.render()), text);
        QVERIFY(d.cloner.result().verified);
        return;
    }
    QVERIFY(d.end.kind == Do::Failed);
    QCOMPARE(QString::fromStdString(d.end.code), code);
    QVERIFY(QString::fromStdString(d.end.message.render()).startsWith(text));
    QCOMPARE(resetHint(d.end), hint);
    QCOMPARE(d.end.uidMayDiffer, hint);
    QVERIFY(!d.cloner.result().verified);
}

void TestCoreFlow::cloneGen4()
{
    const osc::bambu::Dump dump = original("11223344");
    FakeClassic tag(64);
    tag.gen4 = true;
    Device d = magicDevice(&tag);
    d.clone(dump);
    QCOMPARE(count(d.lines, "ask"), 0);
    QVERIFY(contains(d.lines, "log: Bambu clone written and checked."));
    QCOMPARE(corebridge::toBytes(tag.memory), dump.data);
    QVERIFY(d.cloner.result().path == osc::tagid::ClonePath::Gen4Gtu);
    // Now it holds data: only after a yes
    const osc::bambu::Dump other = original("55667788");
    d.yes = false;
    d.lines.clear();
    d.clone(other);
    QCOMPARE(d.end.code, std::string("declined"));
    QCOMPARE(count(d.lines, "ask magic-overwrite"), 1);
    QCOMPARE(d.asked.text.render(), std::string("The clone replaces all data and the UID of tag 11223344."));
    QCOMPARE(corebridge::toBytes(tag.memory), dump.data);
    d.yes = true;
    d.clone(other);
    QVERIFY2(d.end.kind == Do::Finished, d.end.message.render().c_str());
    QCOMPARE(corebridge::toBytes(tag.memory), other.data);
    d.clone(dump);
    QVERIFY(d.end.kind == Do::Finished);
    // Blocks of an error reply do not count
    osc::Text error;
    QVERIFY(d.cloner.start(dump, &error));
    QVERIFY(d.cloner.check(blankReport("11223344")).empty());
    QVERIFY(d.cloner.cleared().kind == Do::Run);
    QCOMPARE(d.cloner.steps()[0].uids, std::vector<std::string>{"11223344"}); // only the checked tag
    d.cloner.ended(true, {}, {}, -1);
    QJsonObject r = readBambu(&tag);
    r[u"status"_s] = u"error"_s;
    QCOMPARE(d.cloner.reply(corebridge::toReply(r)).code, std::string("verify_failed"));
}

void TestCoreFlow::cloneInUse_data()
{
    QTest::addColumn<int>("content");
    QTest::addColumn<bool>("fuid");
    QTest::newRow("OpenSpool") << 0 << false;
    QTest::newRow("OpenSpool with password") << 1 << false;
    QTest::newRow("clone") << 2 << false;
    QTest::newRow("OpenSpool on FUID") << 0 << true;
}

// Asks, empties the tag, then writes
void TestCoreFlow::cloneInUse()
{
    QFETCH(int, content);
    QFETCH(bool, fuid);
    const osc::bambu::Dump dump = original("11223344");
    FakeClassic tag(64);
    tag.block0Writable = true;
    if (fuid)
        tag.extraMagic = QStringList{u"fuid"_s};
    Device d = magicDevice(&tag);
    if (content == 2) {
        d.saved = original("55667788");
        d.clone(d.saved);
        QVERIFY(d.end.kind == Do::Finished);
    } else {
        QVERIFY(d.write({data(), content ? Protection::Password : Protection::None, content ? "one" : "", false}));
        QVERIFY(d.end.kind == Do::Finished);
    }
    QCOMPARE(d.names.saved.size(), size_t(content == 1));
    const std::string uid = corebridge::toStd(tag.uid);
    const QByteArray before = tag.memory;
    d.lines.clear();
    d.yes = false;
    d.clone(dump);
    COMPARE_LINES(d.lines, {
        fuid ? "ask magic-fuid" : "ask magic-cuid",
        "log: Cancelled.",
        "failed declined: Cancelled.",
    });
    QCOMPARE(d.asked.text.render().find("The clone replaces all data and the UID of tag " + uid + ".\n\n"), size_t(0));
    QCOMPARE(tag.memory, before);
    d.lines.clear();
    d.yes = true;
    d.clone(dump);
    QVERIFY2(d.end.kind == Do::Finished, d.end.message.render().c_str());
    QCOMPARE(corebridge::toBytes(tag.memory), dump.data);
    QVERIFY(d.cloner.result().verified);
    QVERIFY(d.cloner.result().path == (fuid ? osc::tagid::ClonePath::Fuid : osc::tagid::ClonePath::Cuid));
    QVERIFY(d.names.saved.empty()); // its password is gone
    QCOMPARE(count(d.lines, "ask"), 1);
    QCOMPARE(count(d.lines, KeepTag), 1);
    // Block 0 test, then hint, then first write
    const auto first = [&](const std::string &start) {
        return std::find_if(d.lines.begin(), d.lines.end(),
                            [&](const std::string &line) { return line.rfind(start, 0) == 0; });
    };
    QVERIFY(first("> mfcwprobe block 0 uid " + uid) < first("> mfcwrite"));
    QVERIFY(first("> mfcwrite") < first(KeepTag));
    // One failed login at the block 0 test
    FakeClassic again(64);
    again.memory = before;
    again.uid = QString::fromStdString(uid);
    again.block0Writable = true;
    again.extraMagic = tag.extraMagic;
    int probes = 0;
    const Device::Handler magic = magicTag(&again);
    Device e([&](const QJsonObject &o) {
        const bool probe = o.value(u"cmd"_s) == u"mfcwprobe"_s && o.value(u"uid"_s).toString() == QString::fromStdString(uid);
        return probe && ++probes == 2 ? loginFailed(0) : magic(o); // the first is the analysis
    });
    if (content == 2)
        e.saved = original("55667788");
    if (content == 1)
        e.names.secrets["one"] = d.names.secrets.at("one");
    e.clone(dump);
    QVERIFY2(e.end.kind == Do::Finished, e.end.message.render().c_str());
    QCOMPARE(probes, 3);
    QCOMPARE(corebridge::toBytes(again.memory), dump.data);
}

void TestCoreFlow::cloneInUseRefused()
{
    // One sector with an unknown key
    FakeClassic tag(64);
    tag.block0Writable = true;
    tag.setTrailer(5, QByteArray::fromHex("123456789ABC"), QByteArray::fromHex("FF0780"), 0x69,
                   QByteArray::fromHex("123456789ABC"));
    Device d = magicDevice(&tag);
    d.clone(original("11223344"));
    COMPARE_LINES(d.lines, {"failed refused: Sector 5: no known key fits."});
    // An original with a saved dump: never emptied
    FakeClassic real(64);
    d = magicDevice(&real);
    d.saved = original();
    real.memory = corebridge::toQByteArray(d.saved.data);
    d.clone(original("11223344"));
    QCOMPARE(d.end.code, std::string("refused"));
    QCOMPARE(d.end.message.render().find("The UID of this tag cannot be changed at the moment."), size_t(0));
    QCOMPARE(tag.writes + real.writes, 0);
}

// The original has its clone's UID and keys
void TestCoreFlow::cloneInUseSwapped()
{
    const osc::bambu::Dump dump = original();
    FakeClassic clone(64), real(64);
    clone.memory = real.memory = corebridge::toQByteArray(dump.data);
    clone.block0Writable = true;
    // Type known, block 0 protected: asks the type
    clone.block0Writable = false;
    clone.extraMagic << u"gen2"_s;
    for (const char *when : {"never", "at the question", "lifted"}) {
        clone.memory = corebridge::toQByteArray(dump.data);
        FakeClassic *tag = &clone;
        Device d([&](const QJsonObject &o) {
            return tag ? tag->handle(o)
                       : QJsonObject{{u"status"_s, u"error"_s}, {u"code"_s, u"no_tag"_s}, {u"message"_s, u"None"_s}};
        });
        d.saved = dump;
        osc::Text error;
        QVERIFY(d.cloner.start(original("11223344"), &error));
        const auto report = d.analyze();
        QVERIFY(report.block0Writable != 1);
        QVERIFY(d.cloner.check(report).empty());
        osc::FlowNext n = d.cloner.cleared();
        QVERIFY(n.kind == Do::Ask);
        if (when != std::string("never"))
            tag = when == std::string("lifted") ? nullptr : &real;
        n = d.cloner.answered(true);
        QVERIFY(n.kind == Do::Send);
        QCOMPARE(osc::stringAt(n.command, SP_KEY_CMD), std::string(SP_CMD_SELECT));
        n = d.cloner.reply(corebridge::toReply(d.handle(corebridge::toQJsonObject(n.command))));
        if (tag == &clone) {
            QVERIFY(n.kind == Do::Send);
            QCOMPARE(osc::stringAt(n.command, SP_KEY_CMD), std::string(SP_CMD_MFC_WRITE));
            continue;
        }
        QVERIFY(n.kind == Do::Failed && !resetHint(n));
        QCOMPARE(n.code, std::string(tag ? "tag_mismatch" : "no_tag"));
    }
    clone.block0Writable = true;
    clone.extraMagic.clear();
    FakeClassic foreign(64); // same UID, other keys
    for (FakeClassic *other : {&real, &foreign, static_cast<FakeClassic *>(nullptr)}) {
        const bool lifted = !other;
        FakeClassic *tag = &clone;
        Device d([&](const QJsonObject &o) {
            if (!tag)
                return QJsonObject{{u"status"_s, u"error"_s}, {u"code"_s, u"no_tag"_s}, {u"message"_s, u"None"_s}};
            const QJsonObject r = tag->handle(o);
            return r;
        });
        d.saved = dump;
        osc::Text error;
        QVERIFY(d.cloner.start(original("11223344"), &error));
        QVERIFY(d.cloner.check(d.analyze()).empty());
        QVERIFY(d.cloner.cleared().kind == Do::Ask);
        tag = other; // while the question waits
        osc::FlowNext n = d.cloner.answered(true);
        QVERIFY(n.kind == Do::Send);
        QCOMPARE(osc::stringAt(n.command, SP_KEY_CMD), std::string(SP_CMD_MFC_WPROBE));
        const std::string probe = osc::compactJson(n.command);
        n = d.cloner.reply(corebridge::toReply(d.handle(corebridge::toQJsonObject(n.command))));
        if (other == &foreign) { // one failed login says nothing
            QVERIFY(n.kind == Do::Send);
            QCOMPARE(osc::compactJson(n.command), probe);
            n = d.cloner.reply(corebridge::toReply(d.handle(corebridge::toQJsonObject(n.command))));
        }
        QVERIFY(n.kind == Do::Failed && !resetHint(n));
        QCOMPARE(n.code, std::string(lifted ? "no_tag" : "tag_mismatch"));
    }
    QCOMPARE(clone.writes + real.writes + foreign.writes, 0);
}

// Emptied or not, the write does not start
void TestCoreFlow::cloneInUseNotStarted()
{
    for (const bool used : {false, true}) {
        FakeClassic tag(64);
        tag.block0Writable = true;
        Device d = magicDevice(&tag);
        if (used)
            QVERIFY(d.write({data(), Protection::None, {}, false}));
        osc::bambu::CloneFlow &flow = d.cloner;
        osc::Text error;
        QVERIFY(flow.start(original("11223344"), &error));
        QVERIFY(flow.check(d.analyze()).empty());
        osc::FlowNext n = flow.cleared();
        QVERIFY(n.kind == Do::Ask);
        n = flow.answered(true);
        while (n.kind == Do::Send)
            n = flow.reply(corebridge::toReply(d.handle(corebridge::toQJsonObject(n.command))));
        QVERIFY(n.kind == Do::Run);
        if (used)
            QCOMPARE(tag.keyA(1), mfc::transportKey()); // emptied
        n = flow.notStarted();
        QVERIFY(n.kind == Do::Failed);
        QCOMPARE(n.code, std::string(used ? "write_failed" : "busy"));
        QCOMPARE(resetHint(n), used);
        QCOMPARE(n.uidMayDiffer, used);
        QVERIFY(n.message.isEmpty() && !n.readerError);
    }
}

// Lifted during or after emptying: next goes on
void TestCoreFlow::cloneInUseStopped()
{
    for (const char *code : {"no_tag", "tag_mismatch", "busy"}) {
        FakeClassic tag(64);
        tag.block0Writable = true;
        int probes = 0, commands = 0;
        Device d([&](const QJsonObject &o) {
            const bool block0 = o.value(u"cmd"_s) == u"mfcwrite"_s && o.value(u"block"_s) == 0;
            if (o.value(u"cmd"_s) == u"select"_s)
                probes = 0;
            else if (o.value(u"cmd"_s) == u"mfcwprobe"_s)
                ++probes;
            else if (probes > 0 && !block0)
                ++commands;
            return block0
                       ? QJsonObject{{u"status"_s, u"error"_s}, {u"code"_s, QLatin1String(code)}, {u"message"_s, u"Gone"_s}}
                       : tag.handle(o);
        });
        QVERIFY(d.write({data(), Protection::None, {}, false}));
        d.clone(original("11223344"));
        QCOMPARE(d.end.code, std::string("write_failed")); // its data is gone
        QVERIFY(resetHint(d.end));
        QVERIFY(commands >= 16);
    }
    const osc::bambu::Dump dump = original("11223344");
    for (const char *how : {"gone", "not sent", "silent"}) {
        FakeClassic tag(64);
        tag.block0Writable = true;
        Device d = magicDevice(&tag);
        QVERIFY(d.write({data(), Protection::None, {}, false}));
        const bool gone = how == std::string("gone");
        if (gone)
            tag.sectorsLeft = 5;
        else if (how == std::string("silent"))
            d.silent = "mfcwrite";
        else
            d.cut = "> mfcwrite block 7 ";
        d.clone(dump);
        QCOMPARE(d.end.code, std::string("write_failed"));
        QVERIFY(resetHint(d.end));
        QCOMPARE(d.end.message.render().find("Writing the clone failed: "), size_t(0));
        QCOMPARE(tag.uid, u"3A1C6DAE"_s);
        tag.sectorsLeft = -1;
        d.silent.clear();
        d.cut.clear();
        d.clone(dump);
        QVERIFY2(d.end.kind == Do::Finished, d.end.message.render().c_str());
        QCOMPARE(corebridge::toBytes(tag.memory), dump.data);
    }
}

// Stopped before the first write: nothing changed
void TestCoreFlow::cloneInUseUntouched()
{
    for (const char *code : {"no_tag", "several_tags", "tag_mismatch", "no_reader", "busy", "auth_failed"}) {
        FakeClassic tag(64);
        tag.block0Writable = true;
        bool armed = false, gone = false;
        Device d([&](const QJsonObject &o) {
            gone = gone || (armed && o.value(u"cmd"_s) == u"mfcwrite"_s);
            return gone ? QJsonObject{{u"status"_s, u"error"_s}, {u"code"_s, QLatin1String(code)}, {u"message"_s, u"Gone"_s}}
                        : tag.handle(o);
        });
        QVERIFY(d.write({data(), Protection::None, {}, false}));
        QVERIFY2(d.end.kind == Do::Finished, code);
        const QByteArray before = tag.memory;
        armed = true;
        d.clone(original("11223344"));
        QVERIFY(gone);
        QCOMPARE(d.end.code, std::string(code));
        QCOMPARE(d.end.message.render().find("Writing the clone failed: "), size_t(0));
        QVERIFY(!resetHint(d.end) && !d.end.uidMayDiffer);
        QCOMPARE(tag.memory, before);
    }
    // Not even sent
    FakeClassic tag(64);
    tag.block0Writable = true;
    Device d = magicDevice(&tag);
    QVERIFY(d.write({data(), Protection::None, {}, false}));
    const QByteArray before = tag.memory;
    d.cut = "> mfcwrite";
    d.clone(original("11223344"));
    QCOMPARE(d.end.code, std::string("busy"));
    QVERIFY(!resetHint(d.end) && !d.end.uidMayDiffer);
    QCOMPARE(tag.memory, before);
}

// Reading back unanswered: the text says so
void TestCoreFlow::cloneSilent()
{
    FakeClassic tag(64);
    tag.block0Writable = true;
    Device d = magicDevice(&tag);
    d.silent = "bamburead";
    d.clone(original("11223344"));
    QCOMPARE(d.end.code, std::string("verify_failed"));
    QCOMPARE(d.end.message.render(),
             std::string("The clone is written, but could not be checked: The reader did not answer."));
}

void TestCoreFlow::cloneUnknown()
{
    const osc::bambu::Dump dump = original("11223344");
    FakeClassic tag(64);
    tag.probesMagic = false;
    tag.block0Writable = true;
    Device d = magicDevice(&tag);
    d.reader.readers[0].raw.clear();
    d.reader.readers[0].chip = "PN532";
    d.clone(dump);
    QCOMPARE(d.lines.back(), std::string("failed not_supported: The PN532 cannot write clones yet."));
    // In use: no reset is offered for nothing
    tag.memory.replace(4 * 16, 16, QByteArray(16, 'x'));
    d.clone(dump);
    QCOMPARE(d.lines.back(), std::string("failed not_supported: The PN532 cannot write clones yet."));
    QVERIFY(!resetHint(d.end));
    d.reader.readers.clear();
    d.clone(dump);
    QCOMPARE(d.lines.back(), std::string("failed not_supported: The reader cannot write clones yet."));
    QCOMPARE(tag.writes, 0);
    // Probed: short lines mean more commands
    tag.probesMagic = true;
    d.reader = fullReader();
    d.reader.maxLine = 300;
    d.lines.clear();
    d.clone(dump);
    QVERIFY(d.cloner.result().verified);
    QVERIFY(count(d.lines, "> mfcwrite") > 5);
}

void TestCoreFlow::cloneRefuses()
{
    // No magic tag, by the check
    FakeClassic plain(64);
    Device d = magicDevice(&plain);
    d.clone(original());
    QCOMPARE(d.end.code, std::string("refused"));
    QCOMPARE(d.lines.size(), size_t(1));
    // Another tag after the check
    FakeClassic tag(64);
    tag.block0Writable = true;
    Device e = magicDevice(&tag);
    e.afterCheck = [&tag] { tag.uid = u"55667788"_s; };
    e.clone(original());
    QCOMPARE(e.lines.back(), std::string("failed tag_mismatch: Writing the clone failed: tag_mismatch"));
    // Block 0 takes nothing
    tag.uid = u"3A1C6DAE"_s;
    e.afterCheck = [&tag] { tag.block0Writable = false; };
    e.clone(original());
    QCOMPARE(e.end.code, std::string("write_failed"));
    QCOMPARE(tag.memory, FakeClassic(64).memory);
}

void TestCoreFlow::cloneFails_data()
{
    QTest::addColumn<QString>("cmd");
    QTest::addColumn<int>("nth");
    QTest::addColumn<QByteArray>("answer");
    QTest::addColumn<QString>("code");
    QTest::addColumn<QString>("text");
    QTest::addColumn<bool>("hint");
    const auto error = [](const char *code, const char *text = "") {
        return QByteArray(R"({"status":"error","code":"%1","message":"%2"})").replace("%1", code).replace("%2", text);
    };
    const QString verify = u"The clone was not written correctly."_s;
    // Bound to the tag: the sequence selects first
    QTest::newRow("no tag") << u"select"_s << 0 << error("no_tag") << u"no_tag"_s
                            << u"Writing the clone failed: No tag on the reader."_s << false;
    QTest::newRow("several tags") << u"select"_s << 0 << error("several_tags") << u"several_tags"_s
                                  << u"Writing the clone failed: Several tags on the reader. Leave only one."_s
                                  << false;
    QTest::newRow("reader chip gone") << u"select"_s << 0 << error("no_reader", "No chip") << u"no_reader"_s
                                      << u"Writing the clone failed: No chip"_s << false;
    QTest::newRow("busy") << u"select"_s << 0 << error("busy", "In use") << u"busy"_s
                          << u"Writing the clone failed: In use"_s << false;
    QTest::newRow("other tag") << u"select"_s << 0 << error("tag_mismatch") << u"tag_mismatch"_s
                               << u"Writing the clone failed: "_s << false;
    QTest::newRow("odd error") << u"select"_s << 0 << error("tag_error", "Odd") << u"write_failed"_s
                               << u"Writing the clone failed: "_s << true;
    QTest::newRow("later") << u"raw"_s << 2 << error("no_tag") << u"write_failed"_s << u"Writing the clone failed: "_s << true;
    QTest::newRow("read back") << u"bamburead"_s << 0 << error("no_data", "None") << u"verify_failed"_s
                               << u"The clone is written, but could not be checked: None"_s << false;
    QTest::newRow("read back, no blocks") << u"bamburead"_s << 0 << R"({"status":"ok"})"_ba << u"verify_failed"_s << verify << true;
}

void TestCoreFlow::cloneFails()
{
    QFETCH(QString, cmd);
    QFETCH(int, nth);
    QFETCH(QByteArray, answer);
    QFETCH(QString, code);
    QFETCH(QString, text);
    QFETCH(bool, hint);
    FakeClassic tag(64);
    tag.gen4 = true;
    int left = -1;
    Device d([&](const QJsonObject &o) {
        // Block writes are repeated: the tag stays away
        if (left >= 0 && o.value(u"cmd"_s) == cmd && (cmd == u"raw"_s && left == 0 ? true : left-- == 0))
            return QJsonDocument::fromJson(answer).object();
        return o.value(u"cmd"_s) == u"bamburead"_s ? readBambu(&tag) : tag.handle(o);
    });
    d.afterCheck = [&left, nth] { left = nth; };
    d.clone(original("11223344"));
    QVERIFY(d.end.kind == Do::Failed);
    QCOMPARE(QString::fromStdString(d.end.code), code);
    const QString message = QString::fromStdString(d.end.message.render());
    QVERIFY2(text.endsWith(u' ') ? message.startsWith(text) : message == text, qPrintable(message));
    QCOMPARE(resetHint(d.end), hint);
    QCOMPARE(d.end.uidMayDiffer, hint);
    QVERIFY(!d.cloner.result().verified);
    // Other content than written
    if (cmd == u"bamburead"_s) {
        left = -1;
        d.afterCheck = nullptr;
        FakeClassic odd(64);
        odd.gen4 = true;
        Device e([&odd](const QJsonObject &o) {
            if (o.value(u"cmd"_s) == u"bamburead"_s) {
                odd.memory[20] = char(0x77);
                return readBambu(&odd);
            }
            return odd.handle(o);
        });
        e.clone(original("11223344"));
        QCOMPARE(e.end.code, std::string("verify_failed"));
    }
}

// A tag saves the block; its answer lost
void TestCoreFlow::cloneAnswerLost_data()
{
    QTest::addColumn<bool>("gen4");
    QTest::addColumn<QString>("frame"); // begin of the frame
    QTest::addColumn<QString>("answer"); // empty: none, "?": garbled
    QTest::addColumn<int>("times");
    QTest::addColumn<int>("busy"); // frames the tag misses then
    QTest::addColumn<bool>("good");
    const QString dump = QString::fromStdString(osc::toHex(original("11223344").data));
    const QString block0 = dump.left(32), block5 = dump.mid(5 * 32, 32);
    QTest::newRow("UFUID, block 0") << false << block0 << u"?"_s << 1 << 0 << true;
    QTest::newRow("UFUID, block 5") << false << block5 << QString() << 1 << 0 << true;
    QTest::newRow("UFUID, still saving") << false << block5 << u"?"_s << 1 << 1 << true;
    QTest::newRow("UFUID, looks like a NAK") << false << block5 << u"04"_s << 1 << 0 << true;
    QTest::newRow("UFUID, twice") << false << block5 << u"?"_s << 2 << 0 << true;
    QTest::newRow("UFUID, always") << false << block5 << u"?"_s << 99 << 0 << false;
    QTest::newRow("UFUID, write command") << false << u"A005"_s << u"?"_s << 1 << 0 << true;
    QTest::newRow("UFUID, unlock 40") << false << u"40"_s << u"?"_s << 1 << 0 << true;
    QTest::newRow("UFUID, unlock 43") << false << u"43"_s << QString() << 1 << 0 << true;
    QTest::newRow("UFUID, unlock 40 always") << false << u"40"_s << u"?"_s << 99 << 0 << false;
    QTest::newRow("UFUID, unlock 43 always") << false << u"43"_s << QString() << 99 << 0 << false;
    QTest::newRow("Gen 4, block 0") << true << u"CF00000000CD00"_s << u"?"_s << 1 << 0 << true;
    QTest::newRow("Gen 4, block 63") << true << u"CF00000000CD3F"_s << QString() << 1 << 1 << true;
    QTest::newRow("Gen 4, always") << true << u"CF00000000CD05"_s << u"?"_s << 99 << 0 << false;
}

void TestCoreFlow::cloneAnswerLost()
{
    QFETCH(bool, gen4);
    QFETCH(QString, frame);
    QFETCH(QString, answer);
    QFETCH(int, times);
    QFETCH(int, busy);
    QFETCH(bool, good);
    const osc::bambu::Dump dump = original("11223344");
    FakeClassic tag(64);
    tag.gen4 = gen4;
    tag.gen1a = !gen4;
    if (!gen4)
        tag.extraMagic = QStringList{u"uscuid"_s};
    int lost = 0, misses = 0, sent = 0;
    const Device::Handler magic = magicTag(&tag);
    Device d([&](const QJsonObject &o) {
        const QString data = o.value(u"data"_s).toString();
        if (o.value(u"cmd"_s) != u"raw"_s)
            return magic(o);
        const QJsonObject nothing{{u"status"_s, u"ok"_s}, {u"data"_s, QString()}, {u"uid"_s, tag.uid}};
        if (misses > 0 && misses--)
            return nothing;
        QJsonObject r = magic(o);
        if (!data.startsWith(frame) || ++sent > times)
            return r;
        lost++;
        misses = busy;
        if (answer == u"?"_s)
            return QJsonObject{{u"status"_s, u"error"_s}, {u"code"_s, u"read_failed"_s}, {u"message"_s, u"Receive error"_s}};
        r[u"data"_s] = answer;
        return r;
    });
    d.clone(dump);
    // Three tries, then opened again five times
    QVERIFY(lost > 0 && lost <= 18);
    QVERIFY2((d.end.kind == Do::Finished) == good, d.lines.back().c_str());
    QCOMPARE(d.cloner.result().verified, good);
    if (good) {
        QCOMPARE(corebridge::toBytes(tag.memory), dump.data);
        return;
    }
    QCOMPARE(d.end.code, std::string("write_failed"));
    QVERIFY(resetHint(d.end));
}

// It slips away and does not come back
void TestCoreFlow::cloneOtherAfterSlip()
{
    FakeClassic tag(64), other(64);
    tag.gen4 = other.gen4 = true;
    other.uid = u"01020304"_s;
    const QByteArray before = other.memory;
    for (const bool none : {false, true}) {
        tag.uid = u"3A1C6DAE"_s;
        bool swapped = false, waited = false;
        Device d([&](const QJsonObject &o) {
            if (swapped && (none || !std::exchange(waited, true)))
                return QJsonObject{{u"status"_s, u"error"_s}, {u"code"_s, u"no_tag"_s}};
            if (swapped)
                return other.handle(o);
            QJsonObject r = tag.handle(o);
            if (o.value(u"data"_s).toString().startsWith(u"CF00000000CD05"_s)) {
                swapped = true;
                r[u"data"_s] = QString();
            }
            return r;
        });
        d.clone(original("11223344"));
        QCOMPARE(d.end.code, std::string("write_failed"));
        QVERIFY(resetHint(d.end));
        const std::string text = d.end.message.render();
        QCOMPARE(text, none ? "Writing the clone failed: No tag on the reader."
                                          : "Writing the clone failed: Tag 01020304 is on the reader instead of tag 3A1C6DAE; stopped.");
        QCOMPARE(other.memory, before);
    }
}

void TestCoreFlow::cloneAms_data()
{
    QTest::addColumn<int>("how"); // see cloneAms()
    QTest::addColumn<int>("ams");
    QTest::addColumn<QString>("text");
    using osc::bambu::Ams;
    QTest::newRow("key B writes") << 0 << int(Ams::Writable) << u"Warning: Do not put this tag into the AMS"_s;
    QTest::newRow("no result, key A") << 1 << int(Ams::NoResult)
                                      << u"AMS check without result."_s;
    QTest::newRow("no result, key B") << 2 << int(Ams::NoResult)
                                      << u"AMS check without result."_s;
    QTest::newRow("no answer") << 3 << int(Ams::NoResult)
                               << u"AMS check without result."_s;
    QTest::newRow("no short frames") << 4 << int(Ams::Skipped)
                                     << u"This reader cannot check for AMS safety."_s;
    QTest::newRow("not now") << 5 << int(Ams::NotChecked) << u"Later %1"_s;
    QTest::newRow("text, not true") << 6 << int(Ams::Safe) << u"The AMS cannot overwrite this tag."_s;
    QTest::newRow("one failed login, key A") << 7 << int(Ams::Safe) << u"The AMS cannot overwrite this tag."_s;
    QTest::newRow("one failed login, key B") << 8 << int(Ams::Safe) << u"The AMS cannot overwrite this tag."_s;
}

// The clone is fine whatever the check says
void TestCoreFlow::cloneAms()
{
    QFETCH(int, how);
    QFETCH(int, ams);
    QFETCH(QString, text);
    FakeClassic tag(64);
    tag.gen4 = true;
    int probes[2] = {}; // of the clone, per key
    Device d([&](const QJsonObject &o) {
        if (o.value(u"cmd"_s) == u"bamburead"_s)
            return readBambu(&tag);
        if (o.value(u"cmd"_s) != u"mfcwprobe"_s)
            return tag.handle(o);
        const bool keyB = o.value(u"keyb"_s).toBool();
        const bool first = o.value(u"uid"_s) == u"11223344"_s && ++probes[keyB] == 1;
        if ((how == 1 && !keyB) || (how == 2 && keyB) || (first && how == (keyB ? 8 : 7)))
            return QJsonObject{{u"status"_s, u"error"_s}, {u"code"_s, u"auth_failed"_s}};
        return QJsonObject{{u"status"_s, u"ok"_s}, {u"writable"_s, how == 6 ? QJsonValue(u"true"_s) : QJsonValue(how == 0 && keyB)}};
    });
    if (how == 3)
        d.silent = "mfcwprobe";
    if (how == 4)
        d.reader.readers[0].raw.clear();
    if (how == 5)
        d.blocked = raw("Later %1");
    d.clone(original("11223344"));
    QVERIFY(d.end.kind == Do::Finished && d.end.code.empty());
    QVERIFY(d.cloner.result().verified);
    QCOMPARE(int(d.cloner.result().ams), ams);
    QVERIFY2(QString::fromStdString(d.end.message.render()).startsWith(text), d.end.message.render().c_str());
    QCOMPARE(d.cloner.result().amsWarning.isEmpty(), how != 0);
    if (how == 1 || how == 2 || how > 6)
        QCOMPARE(probes[how == 2 || how == 8], 2);
}

void TestCoreFlow::cloneAmsAlone()
{
    const osc::bambu::Dump dump = original();
    FakeClassic tag(64);
    tag.memory = corebridge::toQByteArray(dump.data);
    // A real tag: key B follows from UID
    tag.memory.replace(3 * 16 + 10, 6, corebridge::toQByteArray(osc::bambu::Dump::deriveKeysB(hex("3A1C6DAE"), hmac)[0]));
    Device d = magicDevice(&tag);
    d.checkAms();
    QVERIFY(d.end.kind == Do::Finished);
    QVERIFY(d.cloner.result().ams == osc::bambu::Ams::Safe);
    QVERIFY(!d.cloner.result().verified);
    // It reads the tag on the reader itself
    QCOMPARE(d.lines.front(), std::string("> select"));
    // One failed login is no other tag
    for (const bool keyB : {false, true}) {
        tag.deafKeyB = keyB;
        tag.deafSector = 0;
        tag.deafTimes = 1;
        d.checkAms();
        QCOMPARE(tag.deafTimes, 0);
        QVERIFY(d.cloner.result().ams == osc::bambu::Ams::Safe);
    }
    // Any other tag: the keys do not fit
    FakeClassic blank(64);
    Device e = magicDevice(&blank);
    e.checkAms();
    QVERIFY(e.end.kind == Do::Failed);
    QCOMPARE(e.end.code, std::string("wrong_tag"));
    QCOMPARE(e.end.message.render(), std::string("This is no Bambu Lab tag or clone."));
    QCOMPARE(count(e.lines, "> mfcwprobe"), 2);
    FakeNtag ntag(u"NTAG215"_s);
    Device f(&ntag);
    f.checkAms();
    QCOMPARE(f.end.code, std::string("wrong_tag"));
    QVERIFY(std::none_of(f.lines.begin(), f.lines.end(),
                         [](const std::string &line) { return line.find("mfcwprobe") != std::string::npos; }));
    // Not possible now: no code
    d.reader.readers[0].raw.clear();
    d.checkAms();
    QVERIFY(d.end.kind == Do::Failed && d.end.code.empty());
    QVERIFY(d.cloner.result().ams == osc::bambu::Ams::Skipped);
    d.blocked = raw("Busy");
    d.checkAms();
    QCOMPARE(d.lines.back(), std::string("failed : Busy"));
    QVERIFY(d.cloner.result().ams == osc::bambu::Ams::NotChecked); // nothing left of the last one
    // Not sent
    osc::bambu::CloneFlow flow({[] { return fullReader(); }, nullptr, hmac});
    QVERIFY(flow.checkAms().kind == Do::Send);
    QCOMPARE(flow.notSent().code, std::string("busy"));
    QVERIFY(flow.notSent().code.empty());
}

void TestCoreFlow::cloneInvalid()
{
    Device d([](const QJsonObject &) { return QJsonObject(); });
    osc::bambu::Dump dump = original();
    const auto error = [&](const char *sak, const char *atqa) {
        return "invalid: Block 0 saved for tag 3A1C6DAE does not describe a MIFARE Classic tag with a 4-byte UID (SAK "
               + std::string(sak) + ", ATQA " + atqa + "); writing it would make the tag unusable.";
    };
    dump.data[5] = 0x20;
    d.clone(dump);
    dump.data[5] = 0x08;
    dump.data[6] = 0x44;
    d.clone(dump);
    dump.data[6] = 0x04;
    dump.data.resize(7);
    d.clone(dump);
    dump.data.clear();
    d.clone(dump);
    dump = original();
    dump.data[5] = 0x28;
    d.clone(dump);
    COMPARE_LINES(d.lines, {error("20", "0004"), error("08", "0044"), error("08", ""), error("", ""), error("28", "0004")});
    // Cut off, or of another tag
    d.lines.clear();
    dump = original();
    dump.data.pop_back();
    d.clone(dump);
    dump = original();
    dump.uid = "3A1C6DAF";
    d.clone(dump);
    dump.uid = "3a1c6dae";
    osc::Text none;
    QVERIFY(d.cloner.start(dump, &none));
    COMPARE_LINES(d.lines, {"invalid: The data saved for tag 3A1C6DAE is incomplete or belongs to another UID.",
                            "invalid: The data saved for tag 3A1C6DAF is incomplete or belongs to another UID."});
    // Wrong check byte: raw frames would write it
    d.lines.clear();
    dump = original();
    dump.data[4] = char(dump.data[4] ^ 1);
    d.clone(dump);
    COMPARE_LINES(d.lines, {"invalid: Block 0 saved for tag 3A1C6DAE has a wrong check byte (BCC); writing it would make the "
                            "tag unusable."});
    // Access bits as in some published dumps
    d.lines.clear();
    dump = original();
    dump.data.replace(9 * 64 + 48 + 6, 4, 4, '\0');
    d.clone(dump);
    dump = original();
    dump.data.replace(15 * 64 + 48 + 6, 4, "\x04\x00\x46\x8E", 4);
    d.clone(dump);
    const std::string blocked = "; written to a tag, they would block that sector for good.";
    COMPARE_LINES(d.lines, {"invalid: The data saved for tag 3A1C6DAE has invalid access bits in sector 9" + blocked,
                            "invalid: The data saved for tag 3A1C6DAE has invalid access bits in sector 15" + blocked});
    // Others are fine, the 4th byte is free
    dump = original();
    dump.data.replace(5 * 64 + 48 + 6, 4, "\xFF\x07\x80\x00", 4);
    QVERIFY(d.cloner.start(dump, &none));
    // Key A of another UID: reading back fails
    const std::string foreign = "The keys saved for tag 3A1C6DAE do not belong to its UID; a clone of it could not be checked.";
    d.lines.clear();
    dump = original();
    dump.data[15 * 64 + 48 + 5] = char(dump.data[15 * 64 + 48 + 5] ^ 1);
    d.clone(dump);
    COMPARE_LINES(d.lines, {"invalid: " + foreign});
    // Missing ones are filled in
    dump = original();
    dump.data.replace(3 * 64 + 48, 6, 6, '\0');
    QVERIFY(d.cloner.start(dump, &none));
    // Without the hook nothing can be checked
    osc::bambu::CloneFlow bare({});
    QVERIFY(!bare.start(original(), &none));
    QCOMPARE(none.render(), foreign);
}

// The reset itself forgets the tag's password
void TestCoreFlow::resetForgetsPassword()
{
    using Flow = osc::tagreset::Flow;
    FakeNtag tag(u"NTAG215"_s);
    Device d(&tag);
    const osc::taganalysis::Report report = d.analyze();
    const std::string uid = report.identity.uid;
    Names names;
    const auto known = [&] { return !names.forUid(uid).empty() && !names.pendingForUid(uid).empty(); };
    const auto asked = [&](Flow *flow) {
        names.saved[uid] = "one";
        names.pending[uid] = {"two"};
        flow->start({});
        QVERIFY(flow->check(report).empty());
        QVERIFY(flow->cleared().kind == Do::Ask);
    };
    Flow flow(&names);
    asked(&flow);
    QVERIFY(flow.answered(false).kind == Do::Failed);
    QVERIFY(known());
    asked(&flow);
    QVERIFY(flow.answered(true).kind == Do::Run);
    QVERIFY(flow.ended(false, raw("stopped")).kind == Do::Failed);
    QVERIFY(known());
    // An NTAG may be changed then
    asked(&flow);
    QVERIFY(flow.answered(true).kind == Do::Run);
    QCOMPARE(flow.ended(false, raw("stopped"), "auth_failed").code, std::string("reset_failed"));
    flow.start({});
    QVERIFY(flow.refused("no_tag", raw("no tag")).kind == Do::Failed);
    QVERIFY(known());
    asked(&flow);
    QVERIFY(flow.answered(true).kind == Do::Run);
    QVERIFY(flow.ended(true, {}).kind == Do::Finished);
    QVERIFY(names.forUid(uid).empty() && names.pendingForUid(uid).empty());
    // No password list
    Flow none;
    asked(&none);
    none.answered(true);
    QVERIFY(none.ended(true, {}).kind == Do::Finished);
    QVERIFY(known());
}

// The original has its clone's UID and keys
void TestCoreFlow::resetCloneSwapped()
{
    const osc::bambu::Dump dump = original();
    const QByteArray data = corebridge::toQByteArray(dump.data);
    const QJsonObject gone{{u"status"_s, u"error"_s}, {u"code"_s, u"no_tag"_s}, {u"message"_s, u"None"_s}};
    const std::vector<std::pair<std::string, std::string>> cases{
        {"never", ""},         {"original", "tag_mismatch"},   {"other UID", "tag_mismatch"}, {"other keys", "tag_mismatch"},
        {"lifted", "no_tag"},  {"odd answer", "tag_mismatch"}, {"silent", "no_answer"},       {"not sent", "busy"},
        {"one failed login", ""}};
    for (const auto &one : cases) {
        const std::string when = one.first;
        FakeClassic clone(64), other(64);
        clone.memory = data;
        clone.block0Writable = true;
        if (when == "other keys")
            other.block0Writable = true;
        else
            other.memory = data;
        if (when == "other UID")
            other.uid = u"55667788"_s;
        FakeClassic *tag = &clone;
        Device d([&](const QJsonObject &o) { return tag ? tag->handle(o) : gone; });
        d.saved = dump;
        osc::tagreset::Flow flow;
        flow.start({});
        QVERIFY(flow.check(d.analyze()).empty());
        QCOMPARE(flow.cleared().question.id, std::string("reset"));
        if (when != "never" && when != "one failed login")
            tag = when == "lifted" ? nullptr : &other;
        osc::FlowNext n = flow.answered(true);
        QVERIFY(n.kind == Do::Send);
        QCOMPARE(osc::stringAt(n.command, SP_KEY_CMD), std::string(SP_CMD_MFC_WPROBE));
        if (when == "silent")
            n = flow.noAnswer();
        else if (when == "not sent")
            n = flow.notSent();
        else if (when == "odd answer")
            n = flow.reply(corebridge::toReply({{u"status"_s, u"ok"_s}, {u"writable"_s, u"true"_s}}));
        else
            n = flow.reply(when == "one failed login" ? corebridge::toReply(loginFailed(0))
                                                      : corebridge::toReply(d.handle(corebridge::toQJsonObject(n.command))));
        if (n.kind == Do::Send) { // one failed login says nothing
            QVERIFY(when == "one failed login" || when == "other keys");
            QCOMPARE(osc::stringAt(n.command, SP_KEY_CMD), std::string(SP_CMD_MFC_WPROBE));
            n = flow.reply(corebridge::toReply(d.handle(corebridge::toQJsonObject(n.command))));
        }
        if (when == "never" || when == "one failed login") {
            QVERIFY(n.kind == Do::Run);
            QCOMPARE(n.logStarted.size(), size_t(2));
            osc::tagreset::Job job;
            osc::JobNext j = job.start(flow.plan());
            while (j.kind == JobDo::Send) {
                j = job.reply(corebridge::toReply(d.handle(corebridge::toQJsonObject(j.command))));
            }
            QVERIFY(j.kind == JobDo::Finished);
            QVERIFY(flow.ended(true, {}).kind == Do::Finished);
            QCOMPARE(clone.keyA(15), mfc::transportKey());
            continue;
        }
        QVERIFY2(n.kind == Do::Failed, when.c_str());
        QCOMPARE(n.code, one.second);
        QVERIFY(!n.message.isEmpty());
        QCOMPARE(clone.writes + other.writes, 0);
        // Over: nothing goes on
        QVERIFY(flow.reply(reply("ok")).code.empty() && flow.ended(true, {}).code.empty());
    }
    // An original can be erased after its question
    FakeClassic real(64);
    real.memory = data;
    Device d(&real);
    d.saved = dump;
    osc::tagreset::Flow flow;
    flow.start({});
    QVERIFY(flow.check(d.analyze()).empty());
    QCOMPARE(flow.cleared().question.id, std::string("reset-unrecoverable"));
    QVERIFY(flow.answered(true).kind == Do::Run);
    osc::tagreset::Job job;
    QVERIFY(osc::jsonValue(job.start(flow.plan()).command, SP_KEY_TIMEOUT).kind == osc::JsonValue::Kind::Missing);
}

// NFC-V: the reader stops halfway
void TestCoreFlow::resetNfcVReaderStops()
{
    const TagV tag = fake::slix2();
    tag->blocks[4] = tag->blocks[5] = {1, 2, 3, 4};
    FakeReaderV reader({tag});
    Device d = nfcVDevice(&reader);
    osc::tagreset::Flow flow;
    const auto begin = [&] {
        flow.start({});
        QVERIFY(flow.check(d.analyze()).empty());
        QVERIFY(flow.cleared().kind == Do::Ask);
        const osc::FlowNext n = flow.answered(true);
        QVERIFY(n.kind == Do::Send);
        QCOMPARE(n.logStarted.back().render(), osc::gate::keepTagHint(false).render());
        QCOMPARE(osc::stringAt(n.command, "data").substr(0, 4), std::string("2104"));
    };
    const std::string stopped = "Reset of tag E0040108662F6FBC stopped: The reader did not %1. Place the tag again and "
                                "repeat the reset to continue.";
    const auto text = [&stopped](const char *what) { return osc::Text("", stopped.c_str()).arg(what).render(); };
    begin();
    osc::FlowNext n = flow.notSent(); // nothing written yet
    QCOMPARE(n.code, std::string("busy"));
    QCOMPARE(n.message.render(), std::string("The reader did not accept the command."));
    begin();
    n = flow.noAnswer();
    QCOMPARE(n.code, std::string("reset_failed"));
    QCOMPARE(n.message.render(), text("answer"));
    begin();
    QVERIFY(flow.reply(reply("ok")).kind == Do::Send);
    n = flow.notSent();
    QCOMPARE(n.code, std::string("reset_failed"));
    QCOMPARE(n.message.render(), text("accept the command"));
    // Ended: nothing goes on
    QVERIFY(flow.reply(reply("ok")).kind == Do::Failed);
    QVERIFY(flow.noAnswer().kind == Do::Failed);
}

void TestCoreFlow::tagCloneOutOfOrder()
{
    FakeClassic from(64), to(64);
    from.memory.replace(16, 16, QByteArray(16, 'd'));
    Device reads(&from), writes(&to);
    const osc::taganalysis::Report source = reads.analyze(), target = writes.analyze();
    osc::tagclone::Flow flow;
    // Only the expected call may do anything
    enum Call { None, Cleared, Answered, Started, Verified };
    const auto silent = [&](Call expected) {
        std::vector<osc::FlowNext> all;
        if (expected != Cleared)
            all.push_back(flow.cleared(target));
        if (expected != Answered)
            all.push_back(flow.answered(true));
        if (expected != Started) {
            all.push_back(flow.notStarted());
            all.push_back(flow.ended(true, {}, {}, -1));
        }
        if (expected != Verified)
            all.push_back(flow.verified(true, target, {}));
        return std::all_of(all.begin(), all.end(), [](const osc::FlowNext &n) { return n.kind == Do::Failed && n.code.empty(); });
    };
    QVERIFY(silent(None));
    QCOMPARE(flow.begin().code, std::string("no_data"));
    QVERIFY(silent(None));
    QVERIFY(flow.sourceRead(true, source, {}, {}).kind == Do::Finished);
    QVERIFY(silent(None));
    QVERIFY(flow.begin().kind == Do::Finished);
    QVERIFY(flow.check(target).empty());
    QVERIFY(silent(Cleared));
    QVERIFY(flow.cleared(target).kind == Do::Ask);
    QVERIFY(silent(Answered));
    QVERIFY(flow.answered(true).kind == Do::Run);
    QVERIFY(!flow.steps().empty() && !flow.isVerifying());
    QVERIFY(silent(Started));
    QVERIFY(flow.ended(true, {}, {}, -1).kind == Do::Run);
    QVERIFY(flow.isVerifying());
    QVERIFY(silent(Verified));
    QVERIFY(flow.verified(true, source, {}).kind == Do::Finished);
    QVERIFY(silent(None));
    // No: over
    flow.begin();
    flow.cleared(target);
    QCOMPARE(flow.answered(false).code, std::string("declined"));
    QVERIFY(silent(None));
    // Another kind of tag, though cleared
    flow.begin();
    QCOMPARE(flow.cleared({}).code, std::string("not_possible"));
    QVERIFY(silent(None));
    // An incomplete source is none
    osc::taganalysis::Report closed = source;
    closed.sectors[3].keyA = {};
    QCOMPARE(flow.sourceRead(true, closed, {}, {}).code, std::string("not_possible"));
    QCOMPARE(flow.begin().code, std::string("no_data"));
    QVERIFY(silent(None));
    const osc::tagclone::Plan plan = osc::tagclone::plan(osc::tagclone::source(closed), target);
    QVERIFY(plan.steps.empty() && !plan.blockers.empty());
}

void TestCoreFlow::cloneOutOfOrder()
{
    FakeClassic tag(64);
    tag.block0Writable = true;
    Device d = magicDevice(&tag);
    osc::bambu::CloneFlow &flow = d.cloner;
    const osc::taganalysis::Report report = d.analyze();
    const osc::Reply select = corebridge::toReply(tag.handle({{u"cmd"_s, u"select"_s}}));
    // Nothing may write or look like success
    const auto idle = [&](bool withCleared) {
        std::vector<osc::FlowNext> all{flow.answered(true), flow.reply(reply("ok")), flow.noAnswer(), flow.notStarted(),
                                       flow.ended(true, {}, {}, -1)};
        if (withCleared)
            all.push_back(flow.cleared());
        return std::all_of(all.begin(), all.end(), [](const osc::FlowNext &n) { return n.kind == Do::Failed && n.code.empty(); });
    };
    osc::Text error;
    QVERIFY(idle(true));
    QVERIFY(flow.notSent().code.empty());
    QVERIFY(flow.check(report).empty()); // not started
    QVERIFY(idle(true));
    QVERIFY(flow.start(original(), &error));
    QVERIFY(idle(true));
    QVERIFY(flow.check(report).empty());
    QVERIFY(!flow.check({}).empty()); // the last check counts
    QVERIFY(idle(true));
    QCOMPARE(flow.refused("no_tag", raw("None")).code, std::string("no_tag"));
    QVERIFY(flow.check(report).empty());
    QVERIFY(idle(true));
    QVERIFY(flow.start(original(), &error));
    QVERIFY(flow.check(report).empty());
    QVERIFY(idle(false));
    QVERIFY(flow.answered(true).kind == Do::Failed); // before the question
    QVERIFY(flow.cleared().kind == Do::Ask);
    QVERIFY(flow.reply(select).kind == Do::Failed);
    osc::FlowNext n = flow.answered(true);
    QVERIFY(n.kind == Do::Run);
    QCOMPARE(n.description.render(), std::string("Write Bambu clone"));
    QCOMPARE(osc::stringAt(flow.steps()[0].command, "uid"), std::string("3A1C6DAE")); // only the checked tag
    n = flow.notStarted();
    QCOMPARE(n.code, std::string("busy"));
    QVERIFY(idle(true));
}

void TestCoreFlow::openPrintTagWrite()
{
    const TagV tag = fake::slix2();
    FakeReaderV reader({tag});
    Device d = nfcVDevice(&reader);
    QVERIFY(d.write(pla()));
    QVERIFY(d.end.kind == Do::Finished);
    QCOMPARE(count(d.lines, "ask"), 0);
    QCOMPARE(tag->others, 0);
    const osc::opt::WriteFlow::Result first = d.openPrintTag.result();
    QCOMPARE(first.identity.uid, std::string("E0040108662F6FBC"));
    QVERIFY(first.initialized);
    QCOMPARE(first.blocksWritten, tag->writes);
    QVERIFY(first.protection == Protection::None);
    QCOMPARE(first.main.at("brand_name").text, std::string("Acme"));
    QCOMPARE(first.main.count("instance_uuid"), size_t(0)); // an empty tag is new
    const osc::opt::Record record = osc::opt::parseTag(memory(*tag));
    QVERIFY(record.found);
    QCOMPARE(osc::opt::summary(opt::Spec::shipped().core(), memory(*tag)), std::string("PLA, Acme"));
    // Open maps: other apps can add fields
    QCOMPARE(memory(*tag).at(size_t(record.payloadStart + record.main.offset)), '\xBF');
    QVERIFY(first.aux.empty());
    QCOMPARE(count(d.lines, "log: Warning: "), 0); // only for the command line
    QVERIFY(contains(d.lines, "log: " + d.end.message.render()));
    // The same again: nothing to write
    const int writes = tag->writes;
    d.lines.clear();
    QVERIFY(d.write(pla()));
    QCOMPARE(tag->writes, writes);
    QCOMPARE(d.end.message.render(), std::string("The tag already holds this data; nothing written."));
    QVERIFY(d.end.kind == Do::Finished);
    QCOMPARE(d.openPrintTag.result().blocksWritten, 0);
    QVERIFY(!d.openPrintTag.result().initialized);
    // Another spool on the used tag: new instance
    osc::opt::Request next = pla();
    next.clear = true;
    next.main["brand_name"] = osc::opt::textValue("Other");
    next.newInstanceUuid = "b1f2c3d4-0001-4000-8000-00000000abcd";
    d.yes = false;
    QVERIFY(d.write(next));
    QCOMPARE(d.end.code, std::string("declined"));
    QCOMPARE(tag->writes, writes);
    QCOMPARE(d.asked.id, std::string("openprinttag-replace"));
    QCOMPARE(d.asked.text.render(), std::string("Writing replaces all OpenPrintTag data on the tag. What the new data "
                                                "does not contain is lost."));
    d.yes = true;
    d.lines.clear();
    QVERIFY(d.write(next));
    QCOMPARE(count(d.lines, "ask"), 1);
    QCOMPARE(d.asked.id, std::string("openprinttag-replace"));
    QVERIFY(d.end.kind == Do::Finished);
    QCOMPARE(d.openPrintTag.result().main.at("instance_uuid").text, next.newInstanceUuid);
    // Another tag after the check
    const TagV other = fake::slix2({0xE0, 0x04, 0x01, 0x08, 0x66, 0x2F, 0x6F, 0xBD});
    d.afterCheck = [&] { reader.air.air.tags = {other}; other->powerOn(); };
    next.main["brand_name"] = osc::opt::textValue("Third");
    QVERIFY(d.write(next));
    QCOMPARE(d.end.code, std::string("tag_mismatch"));
    QCOMPARE(other->writes, 0);
    // Foreign data: asks first
    d.afterCheck = nullptr;
    other->blocks[9] = {1, 2, 3, 4};
    d.yes = false;
    QVERIFY(d.write(pla()));
    QCOMPARE(d.end.code, std::string("declined"));
    QCOMPARE(other->writes, 0);
    d.yes = true;
    QVERIFY(d.write(pla()));
    QVERIFY(contains(d.lines, "ask openprinttag-overwrite"));
    QVERIFY(d.end.kind == Do::Finished);
    QVERIFY(d.openPrintTag.result().initialized);
}

void TestCoreFlow::openPrintTagPassword()
{
    const TagV tag = fake::slix2();
    FakeReaderV reader({tag});
    Device d = nfcVDevice(&reader);
    const std::string uid = "E0040108662F6FBC";
    osc::opt::Request request = pla();
    request.protection = Protection::Password;
    osc::Text error;
    QVERIFY(!d.openPrintTag.start(request, "", &error));
    QCOMPARE(error.render(), std::string("Choose or create a password first."));
    QVERIFY(d.write(request, "one"));
    QVERIFY(d.end.kind == Do::Finished);
    QVERIFY(contains(d.lines, "fetch one"));
    QVERIFY(d.openPrintTag.result().protection == Protection::Password);
    QCOMPARE(tag->passwords[0x02], (fake::Bytes{1, 2, 3, 4}));
    QCOMPARE(d.names.saved[uid], std::string("one"));
    QVERIFY(d.names.pending.empty());
    QVERIFY(contains(d.lines, "log: " + d.end.message.render()));
    // Keeps the protection; the saved name is enough
    osc::opt::Request change = pla();
    change.main["brand_name"] = osc::opt::textValue("Other");
    QVERIFY(d.write(change));
    QVERIFY(d.end.kind == Do::Finished);
    QVERIFY(d.openPrintTag.result().protection == Protection::Password);
    // Wrong password: the tag is mute
    d.names.saved.clear();
    const osc::Bytes before = memory(*tag);
    change.main["brand_name"] = osc::opt::textValue("Third");
    QVERIFY(d.write(change, "two"));
    QCOMPARE(d.end.code, std::string("password_needed"));
    QCOMPARE(d.end.message.render(), std::string("The password does not fit this tag."));
    QVERIFY(memory(*tag) == before);
    QVERIFY(d.write(change));
    QCOMPARE(d.end.code, std::string("password_needed"));
    QVERIFY(d.write(change, "gone"));
    QCOMPARE(d.end.code, std::string("password"));
    QVERIFY(d.asked.id.empty());
    // None removes it, but asks first
    change.protection = Protection::None;
    d.yes = false;
    QVERIFY(d.write(change, "one"));
    QCOMPARE(d.end.code, std::string("declined"));
    QCOMPARE(d.asked.id, std::string("protection-remove"));
    QVERIFY(memory(*tag) == before && int(tag->conditions) == 2);
    change.clear = true;
    d.lines.clear();
    QVERIFY(d.write(change, "one"));
    QCOMPARE(count(d.lines, "ask"), 1);
    QCOMPARE(d.asked.id, std::string("openprinttag-replace"));
    QCOMPARE(d.asked.text.render().find("A password protects this tag."), size_t(0));
    QVERIFY(d.asked.text.render().find("Writing replaces all OpenPrintTag data on the tag") != std::string::npos);
    // Without a password no question
    for (const Protection protection : {Protection::None, Protection::Password, Protection::Lock}) {
        change.protection = protection;
        d.names.saved.clear();
        QVERIFY(d.write(change, protection == Protection::Password ? "gone" : ""));
        if (protection == Protection::Password)
            continue; // a name to try
        QCOMPARE(d.end.code, std::string("password_needed"));
        QVERIFY(d.asked.id.empty());
    }
    QVERIFY(memory(*tag) == before && int(tag->conditions) == 2);
    d.yes = true;
    // Off again, with the right one
    osc::opt::Request off;
    off.unprotectOnly = true;
    QVERIFY(d.write(off, "one"));
    QVERIFY(d.end.kind == Do::Finished);
    QVERIFY(d.asked.id.empty()); // the command is the yes
    QCOMPARE(d.end.message.render(), std::string("Password protection removed from the tag."));
    QVERIFY(d.openPrintTag.result().protection == Protection::None);
    QCOMPARE(int(tag->conditions), 0);
    QVERIFY(d.write(off, "one"));
    QCOMPARE(d.end.code, std::string("not_protected"));
}

void TestCoreFlow::openPrintTagLock()
{
    const TagV tag = fake::slix2();
    FakeReaderV reader({tag});
    Device d = nfcVDevice(&reader);
    osc::opt::Request request = pla();
    request.protection = Protection::Lock;
    d.yes = false;
    QVERIFY(d.write(request));
    QCOMPARE(d.end.code, std::string("declined"));
    QCOMPARE(tag->writes, 0);
    d.yes = true;
    d.lines.clear();
    QVERIFY(d.write(request));
    QCOMPARE(count(d.lines, "ask lock-permanent"), 1);
    QVERIFY(d.end.kind == Do::Finished);
    QVERIFY(d.openPrintTag.result().protection == Protection::Lock);
    const osc::opt::Record record = osc::opt::parseTag(memory(*tag));
    const int aux = (record.payloadStart + record.aux.offset) / 4;
    QCOMPARE(int(tag->locked.size()), aux); // aux stays writable
    QCOMPARE(tag->locked.count(aux), size_t(0));
    // Refused from now on
    const int writes = tag->writes;
    osc::opt::Request change = pla();
    change.main["brand_name"] = osc::opt::textValue("Other");
    QVERIFY(d.write(change));
    QCOMPARE(d.end.code, std::string("refused"));
    QCOMPARE(tag->writes, writes);
    // Lock stops half way
    const TagV half = fake::slix2();
    half->lockRefused = 5;
    FakeReaderV second({half});
    Device e = nfcVDevice(&second);
    QVERIFY(e.write(request));
    QCOMPARE(e.end.code, std::string("lock_incomplete"));
    QCOMPARE(half->locked.size(), size_t(5));
}

// The same request again finishes the lock
void TestCoreFlow::openPrintTagLockResumed()
{
    for (const bool clear : {false, true}) {
        const TagV tag = fake::slix2();
        tag->lockRefused = 30;
        FakeReaderV reader({tag});
        Device d = nfcVDevice(&reader);
        osc::opt::Request request = pla();
        request.protection = Protection::Lock;
        request.clear = clear;
        request.newInstanceUuid = "11111111-2222-4333-8444-555555555555";
        QVERIFY(d.write(request));
        QCOMPARE(d.end.code, std::string("lock_incomplete"));
        tag->lockRefused = -1;
        const auto blocks = tag->blocks;
        const int writes = tag->writes;
        request.newInstanceUuid = "99999999-2222-4333-8444-555555555555";
        const auto stays = [&] {
            return d.end.code == "refused" && count(d.lines, "ask") == 0 && tag->locked.size() == 30
                   && tag->writes == writes && tag->blocks == blocks;
        };
        // Other data, or another ID the caller names
        osc::opt::Request other = request;
        other.main["brand_name"] = osc::opt::textValue("Other");
        d.lines.clear();
        QVERIFY(d.write(other));
        QVERIFY(stays());
        other = request;
        other.main["instance_uuid"] = osc::opt::textValue("77777777-2222-4333-8444-555555555555");
        QVERIFY(d.write(other));
        QVERIFY(stays());
        QVERIFY(d.write(request));
        QVERIFY2(d.end.kind == Do::Finished, d.end.message.render().c_str());
        QCOMPARE(count(d.lines, "ask"), 1);
        QCOMPARE(count(d.lines, "ask lock-permanent"), 1);
        QCOMPARE(d.end.message.render(), std::string("The data on the tag is now locked permanently."));
        QVERIFY(d.openPrintTag.result().protection == Protection::Lock);
        QCOMPARE(tag->writes, writes);
        QVERIFY(tag->blocks == blocks);
        QVERIFY(tag->locked.size() > 30);
        // Nothing left to do: refused
        d.lines.clear();
        QVERIFY(d.write(request));
        QCOMPARE(tag->writes, writes);
        QVERIFY(clear ? d.end.code == "refused" : d.end.kind == Do::Finished);
    }
}

void TestCoreFlow::openPrintTagFails_data()
{
    QTest::addColumn<int>("fault");
    QTest::addColumn<QString>("code");
    QTest::newRow("tag refuses a block") << 0 << u"write_failed"_s;
    QTest::newRow("tag stores nothing") << 1 << u"verify_failed"_s;
    QTest::newRow("tag taken away") << 2 << u"no_tag"_s;
    QTest::newRow("reader silent") << 3 << u"write_failed"_s;
}

void TestCoreFlow::openPrintTagFails()
{
    QFETCH(int, fault);
    QFETCH(QString, code);
    const TagV tag = fake::slix2();
    FakeReaderV reader({tag});
    Device d = nfcVDevice(&reader);
    d.afterCheck = [&] {
        if (fault == 0)
            tag->locked.insert(3);
        else if (fault == 1)
            tag->badWrites = true;
        else if (fault == 2)
            tag->gone = true;
        else
            d.silent = "i15xfer";
    };
    QVERIFY(d.write(pla()));
    QVERIFY(d.end.kind == Do::Failed);
    QCOMPARE(QString::fromStdString(d.end.code), code);
    QVERIFY(!d.end.message.isEmpty());
    // The tag may have changed: analyse again
    QCOMPARE(d.end.hint == osc::FlowNext::Hint::Analyse, fault != 2);
    QVERIFY(!contains(d.lines, "flow still runs"));
}

void TestCoreFlow::openPrintTagSetup()
{
    // Other content: CC off first, on last
    const TagV tag = fake::slix2();
    tag->blocks[0] = {0xE1, 0x40, 0x27, 0x01};
    tag->blocks[1] = {0x03, 0x05, 0xD1, 0x01};
    tag->blocks[2] = {0x01, 0x54, 0x02, 0xFE};
    FakeReaderV reader({tag});
    Device d = nfcVDevice(&reader);
    osc::opt::Request request = pla();
    request.aux = {{"consumed_weight", osc::opt::integerValue(5)}};
    QVERIFY(d.write(request, "one"));
    QVERIFY(d.end.kind == Do::Finished);
    QCOMPARE(count(d.lines, "fetch"), 0); // nothing to unlock
    QCOMPARE(d.openPrintTag.result().aux.at("consumed_weight").integer, 5ll);
    const std::string xfer = "> i15xfer uid E0040108662F6FBC ";
    Lines writes;
    for (const std::string &l : d.lines) {
        if (l.rfind(xfer + "21", 0) == 0)
            writes.push_back(l.substr(xfer.size()));
    }
    QCOMPARE(writes.front(), std::string("210000000000"));
    QCOMPARE(writes.back(), std::string("2100E1402701"));
    QCOMPARE(count(writes, "2100"), 2);
    QCOMPARE(tag->blocks[0], (fake::Bytes{0xE1, 0x40, 0x27, 0x01}));
    // Reads neighbouring blocks back at once
    QCOMPARE(count(d.lines, xfer + "20") + count(d.lines, xfer + "23"), 3);
    const osc::opt::Record record = osc::opt::parseTag(memory(*tag));
    QCOMPARE(memory(*tag).at(size_t(record.payloadStart + record.aux.offset)), '\xBF');
    QCOMPARE(osc::opt::read(opt::Spec::shipped().core(), d.analyze()).data[int(osc::opt::Region::Aux)]
                 ->at("consumed_weight").integer, 5ll);
    // Blank: nothing to switch off first; AFI stays
    const TagV blank = fake::slix2();
    blank->afi = 5;
    blank->afiLocked = true;
    blank->dsfid = 7;
    reader.air.air.tags = {blank};
    blank->powerOn();
    d.lines.clear();
    QVERIFY(d.write(pla()));
    QVERIFY(d.end.kind == Do::Finished);
    QCOMPARE(count(d.lines, xfer + "2100"), 1);
    QCOMPARE(int(blank->dsfid), 0);
    QCOMPARE(int(blank->afi), 5);
    QCOMPARE(d.openPrintTag.result().warnings.back().render(),
             std::string("Set AFI to 0 failed: The tag refused (error 0F)."));
    // Block 0 locked, but right: not written
    const TagV locked = fake::slix2();
    locked->blocks = {{0xE1, 0x40, 0x27, 0x01}};
    locked->blocks.resize(80, fake::Bytes(4, 0));
    locked->blocks[1] = {0x03, 0x05, 0xD1, 0x01};
    locked->blocks[2] = {0x01, 0x54, 0x02, 0xFE};
    locked->locked.insert(0);
    reader.air.air.tags = {locked};
    locked->powerOn();
    d.lines.clear();
    QVERIFY(d.write(pla()));
    QVERIFY(d.end.kind == Do::Finished);
    QCOMPARE(count(d.lines, xfer + "2100"), 0);
    // The last block does not keep its data
    const TagV lost = fake::slix2();
    FakeReaderV third({lost});
    const Device inner = nfcVDevice(&third);
    Device e([&](const QJsonObject &o) {
        const QJsonObject r = inner.handle(o);
        if (o.value(u"data"_s).toString().startsWith(u"2100"_s))
            lost->blocks[0] = {0, 0, 0, 0};
        return r;
    });
    QVERIFY(e.write(pla()));
    QCOMPARE(e.end.code, std::string("verify_failed"));
}

void TestCoreFlow::openPrintTagStops()
{
    const std::string uid = "E0040108662F6FBC";
    TagV tag = fake::slix2();
    FakeReaderV reader({tag});
    const Device inner = nfcVDevice(&reader);
    QString last; // the tag is taken away after this one
    Device d([&](const QJsonObject &o) {
        const QJsonObject r = inner.handle(o);
        if (!last.isEmpty() && o.value(u"data"_s).toString().startsWith(last))
            tag->gone = true;
        return r;
    });
    // One block is written
    last = u"21"_s;
    QVERIFY(d.write(pla()));
    QCOMPARE(d.end.code, std::string("write_failed"));
    QVERIFY(d.end.hint == osc::FlowNext::Hint::Analyse);
    // The new password is known beforehand
    osc::opt::Request request = pla();
    request.protection = Protection::Password;
    tag->gone = false;
    QVERIFY(d.write(request, "one"));
    QCOMPARE(d.names.pending[uid], std::vector<std::string>{"one"});
    d.names.pending.clear();
    d.names.unsaved = {"one"};
    tag->gone = false;
    QVERIFY(d.write(request, "one"));
    QVERIFY(d.names.pending.empty());
    d.names.unsaved.clear();
    tag->gone = false;
    last.clear();
    QVERIFY(d.write(request, "one"));
    QVERIFY(d.end.kind == Do::Finished);
    QVERIFY(contains(d.lines, "log: Tag protected with password \"one\" (saved)."));
    // Protection off, factory passwords not yet back
    osc::opt::Request off;
    off.unprotectOnly = true;
    last = u"B6"_s;
    QVERIFY(d.write(off));
    QCOMPARE(d.end.code, std::string("write_failed"));
    QVERIFY(d.end.message.render().find("half way") != std::string::npos);
    QVERIFY(d.end.hint == osc::FlowNext::Hint::Analyse);
    // Without a known password nothing is tried
    tag->gone = false;
    last.clear();
    QVERIFY(d.write(request, "one"));
    d.names.saved.clear();
    const int others = tag->others;
    QVERIFY(d.write(off));
    QCOMPARE(d.end.code, std::string("password_needed"));
    QCOMPARE(tag->others, others);
    // Privacy password unknown: the old name stays known
    for (const bool saved : {true, false}) {
        tag->passwords[0x04] = {9, 9, 9, 9};
        d.names.saved = {{uid, saved ? "one" : "two"}};
        d.names.pending.clear();
        d.names.unsaved = {saved ? "" : "one"};
        QVERIFY(d.write(request, saved ? "two" : "one"));
        QVERIFY(d.end.kind == Do::Finished);
        QCOMPARE(d.openPrintTag.result().warnings.back().render(),
                 std::string("The privacy and destroy passwords could not be changed."));
        QCOMPARE(d.names.pending[uid], std::vector<std::string>{saved ? "one" : "two"});
        QCOMPARE(d.names.saved[uid], std::string(saved ? "two" : ""));
    }
    // Same data, but another read password
    tag = fake::slix2();
    reader.air.air.tags = {tag};
    tag->powerOn();
    d.names = {};
    osc::opt::Request marked = pla();
    marked.main["write_protection"] = osc::opt::textValue("protect_page_unlockable");
    QVERIFY(d.write(marked));
    tag->passwords[0x01] = {9, 9, 9, 9};
    osc::opt::Request same;
    same.protection = Protection::Password;
    const int writes = tag->writes;
    QVERIFY(d.write(same, "one"));
    QCOMPARE(tag->writes, writes);
    QCOMPARE(d.end.code, std::string("protect_failed"));
}

void TestCoreFlow::openPrintTagProtectionIgnored()
{
    const TagV tag = fake::slix2();
    FakeReaderV reader({tag});
    Device d = nfcVDevice(&reader);
    QVERIFY(d.write(pla()));
    const osc::opt::Record record = osc::opt::parseTag(memory(*tag));
    tag->pointer = (record.payloadStart + record.aux.offset) / 4; // right, but no protection
    tag->protectIgnored = true;
    osc::opt::Request request = pla();
    request.protection = Protection::Password;
    QVERIFY(d.write(request, "one"));
    QCOMPARE(d.end.code, std::string("protect_failed"));
    QVERIFY(d.openPrintTag.result().protection != Protection::Password);
}

void TestCoreFlow::openPrintTagPlans()
{
    const osc::opt::Spec &spec = opt::Spec::shipped().core();
    const TagV tag = fake::slix2();
    FakeReaderV reader({tag});
    Device d = nfcVDevice(&reader);
    osc::opt::Request marked = pla();
    marked.main["write_protection"] = osc::opt::textValue("protect_page_unlockable");
    QVERIFY(d.write(marked));
    osc::taganalysis::Report report = d.analyze();
    // Protection off corrects the field as well
    osc::opt::Request request;
    request.protection = Protection::None;
    QCOMPARE(osc::opt::plan(spec, report, request).main.at("write_protection").text, std::string("no"));
    request.protection = Protection::Keep;
    QCOMPARE(osc::opt::plan(spec, report, request).main.at("write_protection").text, std::string("protect_page_unlockable"));
    // Unknown protection: none can be set
    request.protection = Protection::Password;
    QVERIFY(osc::opt::plan(spec, report, request).blockers.empty());
    report.type5.nxp.valid = false;
    QCOMPARE(osc::opt::plan(spec, report, request).blockers.size(), size_t(1));
    // Protection locked: only the same one fits
    report.type5.nxp.valid = true;
    report.type5.nxp.locks = 0x08;
    report.type5.nxp.pointer = osc::opt::plan(spec, report, request).auxBlock;
    report.type5.nxp.conditions = 0x02;
    QVERIFY(osc::opt::plan(spec, report, request).blockers.empty());
    report.type5.nxp.conditions = 0x22;
    QCOMPARE(osc::opt::plan(spec, report, request).blockers.size(), size_t(1));
    report.type5.nxp.conditions = 0x02;
    report.type5.nxp.pointer -= 1;
    QCOMPARE(osc::opt::plan(spec, report, request).blockers.size(), size_t(1));
    request.protection = Protection::Keep;
    const osc::opt::Plan kept = osc::opt::plan(spec, report, request);
    QVERIFY(kept.blockers.empty() && !kept.protect);
    QVERIFY(contains(texts(kept.warnings), "The page protection does not end where the aux region starts."));
    // Values that do not fit each other
    request.main = {{"min_print_temperature", osc::opt::integerValue(220)},
                    {"max_print_temperature", osc::opt::integerValue(200)}};
    osc::opt::Value tags;
    tags.kind = osc::opt::Value::Kind::List;
    tags.list = {osc::opt::textValue("emi_shielding")};
    request.main["tags"] = tags;
    const Lines warnings = texts(osc::opt::plan(spec, d.analyze(), request).warnings);
    QVERIFY(contains(warnings, "min_print_temperature (220) is greater than max_print_temperature (200)."));
    QVERIFY(contains(warnings, "The property emi_shielding is set, but the property conductive it implies is not."));
    // Against a value that stays on the tag
    const TagV second = fake::slix2();
    FakeReaderV secondReader({second});
    Device s = nfcVDevice(&secondReader);
    const auto onTag = [&](int max, const char *field, double value, bool clear = false) {
        osc::opt::Request r;
        r.protection = Protection::Keep;
        r.main = {{"material_class", osc::opt::textValue("FFF")}, {"max_print_temperature", osc::opt::integerValue(max)}};
        r.clear = true;
        r.newInstanceUuid = "11111111-2222-4333-8444-555555555555";
        if (!s.write(r))
            QTest::qFail("not written", __FILE__, __LINE__);
        r = {};
        r.protection = Protection::Keep;
        r.clear = clear;
        r.main = {{field, osc::opt::numberValue(value)}};
        if (clear)
            r.main["material_class"] = osc::opt::textValue("FFF");
        return texts(osc::opt::plan(spec, s.analyze(), r).blockers);
    };
    QCOMPARE(onTag(230, "min_print_temperature", 250),
             Lines{"min_print_temperature (250) is greater than max_print_temperature (230)."});
    QCOMPARE(onTag(230, "min_print_temperature", 230), Lines());
    QCOMPARE(onTag(230, "density", 1.24), Lines());
    QCOMPARE(onTag(230, "min_print_temperature", 250, true), Lines()); // the old value goes
    // Wrong already: other fields can still be written
    const osc::opt::Fields wrong{{"min_print_temperature", osc::opt::integerValue(250)},
                                 {"max_print_temperature", osc::opt::integerValue(230)}};
    QVERIFY(osc::opt::rangeErrors(wrong, {{"density", osc::opt::numberValue(1.24)}}).empty());
    QCOMPARE(osc::opt::rangeErrors(wrong, {{"max_print_temperature", osc::opt::integerValue(230)}}).size(), size_t(1));
    QVERIFY(osc::opt::rangeErrors(wrong, {{"max_print_temperature", {}}}).empty()); // removed
    // Impossible values are refused before a tag
    const auto errors = [&spec](const char *field, double value, const char *other = nullptr, int second = 0) {
        osc::opt::Request r;
        r.main = {{"material_class", osc::opt::textValue("FFF")}, {field, osc::opt::numberValue(value)}};
        if (other)
            r.main[other] = osc::opt::integerValue(second);
        return texts(osc::opt::inputErrors(spec, r));
    };
    QVERIFY(contains(errors("density", -1), "density must be greater than 0."));
    QVERIFY(contains(errors("nominal_netto_full_weight", 0), "nominal_netto_full_weight must be greater than 0."));
    QVERIFY(contains(errors("empty_container_weight", -5), "empty_container_weight must not be negative."));
    QVERIFY(errors("empty_container_weight", 0).empty() && errors("density", 1.24).empty());
    QVERIFY(contains(errors("min_print_temperature", 999, "max_print_temperature", 255),
                     "min_print_temperature (999) is greater than max_print_temperature (255)."));
    QVERIFY(errors("min_print_temperature", 255, "max_print_temperature", 255).empty());
    // Numbers given as text count the same
    osc::opt::Request text;
    text.main = {{"material_class", osc::opt::textValue("FFF")}, {"density", osc::opt::textValue("-1")},
                 {"min_print_temperature", osc::opt::textValue("250")},
                 {"max_print_temperature", osc::opt::textValue("230")}};
    const Lines told = texts(osc::opt::inputErrors(spec, text));
    QVERIFY(contains(told, "density must be greater than 0."));
    QVERIFY(contains(told, "min_print_temperature (250) is greater than max_print_temperature (230)."));
    // Less than nominal is a real spool
    QVERIFY(errors("actual_netto_full_weight", 987, "nominal_netto_full_weight", 1000).empty());
    // Asks only before data goes
    const osc::taganalysis::Report used = d.analyze();
    osc::opt::Request again = pla();
    again.main["brand_name"] = osc::opt::textValue("Other");
    again.newInstanceUuid = "11111111-2222-4333-8444-555555555555";
    QVERIFY(!osc::opt::plan(spec, used, again).replace);
    again.clear = true;
    QVERIFY(osc::opt::plan(spec, used, again).replace && !osc::opt::plan(spec, used, again).overwrite);
    again.unprotectOnly = true;
    QVERIFY(!osc::opt::plan(spec, used, again).replace);
    again.unprotectOnly = false;
    const TagV blank = fake::slix2(), foreign = fake::slix2();
    foreign->blocks[9] = {1, 2, 3, 4};
    for (const TagV &one : {blank, foreign}) {
        FakeReaderV air({one});
        Device e = nfcVDevice(&air);
        const osc::opt::Plan plan = osc::opt::plan(spec, e.analyze(), again);
        QVERIFY(!plan.replace && !plan.others);
        QCOMPARE(plan.overwrite, one == foreign);
    }
    // Known fields with values OmniSpool does not accept
    const auto invalid = [&spec](const char *main) {
        osc::Text error;
        osc::Bytes image = osc::opt::initialize(osc::opt::Layout{312, 4, 32, true, {}}, &error);
        if (!osc::opt::writeArea(&image, osc::opt::parseTag(image), osc::opt::Region::Main, hex(main), &error))
            return Lines{error.render()};
        const TagV one = fake::slix2();
        for (size_t i = 0; i < image.size(); ++i)
            one->blocks[i / 4][i % 4] = uint8_t(image[i]);
        FakeReaderV air({one});
        return osc::opt::read(spec, nfcVDevice(&air).analyze()).invalid;
    };
    QCOMPARE(invalid("bf08000b05ff"), Lines{"main.brand_name"}); // a number
    QVERIFY(invalid("bf08000b61410b05ff").empty());               // shown, and a second copy
    QVERIFY(invalid("bf080019ffff00ff").empty());                 // unknown key
    // Not read: no plan
    report.type5.blocks.clear();
    QVERIFY(!osc::opt::plan(spec, report, request).blockers.empty());
    // Reading
    const osc::opt::Reading reading = osc::opt::read(spec, d.analyze());
    QVERIFY(reading.code.empty());
    QCOMPARE(reading.data[int(osc::opt::Region::Main)]->at("brand_name").text, std::string("Acme"));
    QVERIFY(reading.protection == Protection::None);
    QCOMPARE(osc::opt::read(spec, {}).code, std::string("wrong_tag"));
    QVERIFY(!osc::opt::read(spec, blankReport("3A1C6DAE")).code.empty());
}

// Overlapping regions: the data moves to new ones
void TestCoreFlow::openPrintTagOverlap()
{
    const osc::opt::Spec &spec = opt::Spec::shipped().core();
    const TagV tag = fake::slix2();
    FakeReaderV reader({tag});
    Device d = nfcVDevice(&reader);
    // Nothing to keep: the class must be given
    osc::opt::Request used;
    used.aux["consumed_weight"] = osc::opt::numberValue(20);
    QVERIFY(contains(texts(osc::opt::plan(spec, d.analyze(), used).blockers), "The field material_class is required."));
    QVERIFY(d.write(pla()));
    const osc::opt::Record good = osc::opt::parseTag(memory(*tag));
    // Main 16 to 144, aux from 96
    osc::Bytes payload = hex("a30010011880021860");
    payload.resize(16, '\0');
    payload += osc::opt::encodeSection(good.main.section.entries, true);
    QVERIFY(payload.size() < 96);
    payload.resize(96, '\0');
    payload += hex("a100f94a48");
    payload.resize(144, '\0');
    for (size_t i = 0; i < payload.size(); ++i) {
        const size_t at = size_t(good.payloadStart) + i;
        tag->blocks[at / 4][at % 4] = uint8_t(payload[i]);
    }
    const osc::opt::Reading reading = osc::opt::read(spec, d.analyze());
    QVERIFY(reading.code.empty());
    QCOMPARE(reading.record.main.size + reading.record.aux.size, 0);
    QCOMPARE(reading.data[int(osc::opt::Region::Main)]->at("brand_name").text, std::string("Acme"));
    // Removing protection alone changes no layout
    osc::opt::Request off;
    off.unprotectOnly = true;
    const osc::opt::Plan plan = osc::opt::plan(spec, d.analyze(), off);
    QVERIFY(!plan.initialize && plan.blocks.empty());
    // Only starting anew loses the data
    osc::opt::Request anew = pla();
    anew.clear = true;
    d.yes = false;
    QVERIFY(d.write(anew));
    QCOMPARE(d.asked.id, std::string("openprinttag-overwrite"));
    QVERIFY(d.asked.text.render().find("It will be lost.") != std::string::npos);
    d.yes = true;
    QVERIFY(d.write(used));
    QVERIFY2(d.end.kind == Do::Finished, d.end.message.render().c_str());
    QCOMPARE(d.asked.id, std::string("openprinttag-overwrite"));
    QCOMPARE(d.asked.text.render(),
             std::string("The tag is set up anew. Its OpenPrintTag data stays, all other data on it is lost."));
    QVERIFY(d.openPrintTag.result().initialized);
    const osc::opt::Reading moved = osc::opt::read(spec, d.analyze());
    QVERIFY(moved.code.empty() && moved.record.main.size > 0 && moved.record.aux.size > 0);
    QCOMPARE(moved.data[int(osc::opt::Region::Main)]->at("brand_name").text, std::string("Acme"));
    QCOMPARE(moved.data[int(osc::opt::Region::Aux)]->at("consumed_weight").toDouble(), 20.0);
}

void TestCoreFlow::openPrintTagInvalid()
{
    const TagV tag = fake::slix2();
    FakeReaderV reader({tag});
    Device d = nfcVDevice(&reader);
    osc::opt::Request bad = pla();
    bad.main["material_type"] = osc::opt::textValue("Wood%1");
    QVERIFY(!d.write(bad));
    QCOMPARE(d.lines.back(), std::string("invalid: material_type: unknown value Wood%1."));
    // Cut within a character: unreadable later
    bad = pla();
    bad.main["brand_name"] = osc::opt::textValue("Acme\xC3");
    QVERIFY(!d.write(bad));
    QCOMPARE(d.lines.back(), std::string("invalid: brand_name expects a text."));
    bad = pla();
    bad.main["nope"] = osc::opt::integerValue(1);
    QVERIFY(!d.write(bad));
    bad = pla();
    bad.unknownMain = {{"zz", osc::opt::textValue("00")}};
    QVERIFY(!d.write(bad));
    // Another tag than the read one
    osc::opt::Request read = pla();
    read.keepInvalid = {"main.brand_name"};
    read.readUid = "E004010800000000";
    read.main["brand_name"] = osc::opt::Value{osc::opt::Value::Kind::Null, false, 0, 0, {}, {}};
    QVERIFY(d.write(read));
    QVERIFY(d.end.kind == Do::Finished);
    QCOMPARE(tag->others, 0);
    // Wrong tag type
    FakeNtag ntag(u"NTAG215"_s);
    Device n(&ntag);
    QVERIFY(n.write(pla()));
    QCOMPARE(n.end.code, std::string("refused"));
    QCOMPARE(n.end.message.render(), std::string("OpenPrintTag needs an NFC-V tag (ISO 15693)."));
}

// Fields of other programs: only on request
void TestCoreFlow::openSpoolKeepsOthers()
{
    using osc::openspool::Data;
    Data old = data("PLA");
    old.note.clear();
    old.others = {{"list", "[1,{\"a\":null}]"}, {"text", osc::jsonQuoted("Gr\xC3\xBCn \"x\"")}};
    const auto put = [](FakeNtag *tag, const Data &d) {
        const osc::Bytes area = osc::ndef::wrapTlv(osc::openspool::toNdefMessage(d));
        tag->data.replace(0, qsizetype(area.size()), corebridge::toQByteArray(area));
    };
    const auto on = [](const FakeNtag &tag) {
        bool found = false;
        Data d;
        osc::Text ignored;
        osc::openspool::fromNdefMessage(osc::ndef::findTlvMessage(corebridge::toBytes(tag.data), &found),
                                        corebridge::parseJsonObject, &d, &ignored);
        return d;
    };
    osc::Text error;
    osc::openspool::WriteRequest request;
    request.data = old;
    request.data.others.clear();
    request.protection = Protection::Keep;
    // As the command line: gone
    FakeNtag tag(u"NTAG215"_s);
    put(&tag, old);
    Device plain(&tag);
    QVERIFY(plain.write(request));
    QVERIFY(plain.end.kind == Do::Finished);
    QVERIFY(on(tag).others.empty());
    // Asked for: as they were
    request.keepsOthers = corebridge::parseJsonObject;
    put(&tag, old);
    request.data.note = "Shelf";
    Device keeps(&tag);
    QVERIFY(keeps.write(request));
    QVERIFY(keeps.end.kind == Do::Finished);
    QCOMPARE(on(tag).note, "Shelf");
    QVERIFY(on(tag).others == old.others);
    // Cut off: the second try has them
    FakeNtag *on215 = &tag;
    Device cut([&on215](const QJsonObject &o) { return on215->handle(o); });
    QVERIFY(cut.flow.start(request, &error));
    QVERIFY(cut.flow.check(cut.analyze()).empty());
    const QByteArray whole = tag.data;
    tag.data.replace(60, 40, QByteArray(40, '\x01'));
    QVERIFY(cut.write(request));
    QVERIFY(cut.end.kind == Do::Finished);
    QVERIFY(on(tag).others == old.others);
    // Not on another tag, nor after a reset
    FakeNtag broken(u"NTAG215"_s);
    broken.uid = u"04112233445566"_s;
    broken.data = whole;
    broken.data.replace(60, 40, QByteArray(40, '\x01'));
    on215 = &broken;
    QVERIFY(cut.write(request));
    QVERIFY(on(broken).others.empty());
    // Too large only with them: refused, nothing written
    old.others.emplace_back("long", osc::jsonQuoted(std::string(200, 'x')));
    put(&tag, old);
    request.data.note = std::string(120, 'n');
    const int before = tag.writes;
    Device large(&tag);
    QVERIFY(large.write(request));
    QCOMPARE(large.end.code, std::string("refused"));
    QCOMPARE(tag.writes, before);
    FakeNtag blank(u"NTAG215"_s);
    Device other(&blank);
    QVERIFY(other.write(request));
    QVERIFY(other.end.kind == Do::Finished);
    QVERIFY(on(blank).others.empty());
    // What counts as the same filament
    const auto same = [&old](const std::function<void(Data *)> &change) {
        Data d = old;
        change(&d);
        return osc::openspool::sameFilament(d, old, true) && osc::openspool::sameFilament(old, d, true);
    };
    QVERIFY(same([](Data *d) { d->weight = "5"; d->note = "x"; d->minTemp = 1; }));
    QVERIFY(same([](Data *d) { d->material.clear(); d->colorName.clear(); }));
    Data unnamed = old;
    unnamed.colorName = old.colorName.empty() ? "Pink" : "";
    QVERIFY(!osc::openspool::sameFilament(old, unnamed, false));
    QVERIFY(osc::openspool::sameFilament(old, old, false));
    QVERIFY(same([](Data *d) { d->colorHex = '#' + d->colorHex + "ff"; }));
    QVERIFY(!same([](Data *d) { d->colorHex += "80"; }));
    QVERIFY(!same([](Data *d) { d->colorHex = "010203"; }));
    QVERIFY(!same([](Data *d) { d->type = "PETG"; }));
    QVERIFY(!same([](Data *d) { d->brand = "Other"; }));
    old.material = "PLA+";
    QVERIFY(!same([](Data *d) { d->material = "PLA Silk"; }));
}

void TestCoreFlow::openPrintTagOutOfOrder()
{
    const TagV tag = fake::slix2();
    FakeReaderV reader({tag});
    Device d = nfcVDevice(&reader);
    const osc::taganalysis::Report report = d.analyze();
    osc::opt::WriteFlow flow(&opt::Spec::shipped().core(), &d.names);
    osc::Text error;
    // Nothing may write or look like success
    const auto idle = [&](bool withCleared) {
        std::vector<osc::FlowNext> all{flow.answered(true), flow.reply(reply("ok")), flow.noAnswer(),
                                       flow.fetched(hex("01020304"), hex("0506")), flow.notFetched(raw("x"))};
        if (withCleared)
            all.push_back(flow.cleared());
        return std::all_of(all.begin(), all.end(), [](const osc::FlowNext &n) { return n.kind == Do::Failed && n.code.empty(); });
    };
    QVERIFY(idle(true));
    QVERIFY(flow.notSent().code.empty());
    QVERIFY(flow.check(report).empty()); // not started
    QVERIFY(flow.cleared().kind == Do::Failed);
    QVERIFY(flow.start(pla(), {}, &error));
    QVERIFY(idle(true)); // no check yet
    QVERIFY(!flow.check({}).empty());
    QVERIFY(idle(true)); // reasons against it
    QCOMPARE(flow.refused("no_tag", raw("None")).code, std::string("no_tag"));
    QVERIFY(flow.start(pla(), {}, &error));
    QVERIFY(flow.check(report).empty());
    QVERIFY(idle(false));
    osc::FlowNext n = flow.cleared();
    QVERIFY(n.kind == Do::Send);
    QVERIFY(flow.cleared().kind == Do::Failed); // only once
    QVERIFY(flow.answered(true).kind == Do::Failed);
    QCOMPARE(flow.notSent().code, std::string("busy"));
    QVERIFY(idle(true));
    QVERIFY(flow.check(report).empty()); // ended: starts nothing
    QVERIFY(idle(true));
    // The question comes first
    osc::opt::Request lock = pla();
    lock.protection = Protection::Lock;
    QVERIFY(flow.start(lock, {}, &error));
    QVERIFY(flow.check(report).empty());
    QVERIFY(flow.cleared().kind == Do::Ask);
    QVERIFY(flow.reply(reply("ok")).kind == Do::Failed);
    QVERIFY(flow.cleared().kind == Do::Failed);
    QVERIFY(flow.answered(true).kind == Do::Send);
    QCOMPARE(tag->writes, 0);
}

void TestCoreFlow::blockWrite()
{
    const TagV tag = fake::slix2();
    tag->blocks[20] = {9, 8, 7, 6};
    FakeReaderV reader({tag});
    Device d = nfcVDevice(&reader);
    d.writeBlock(20, hex("01020304"));
    compare(d.lines, {"ask block-write", "> i15xfer uid E0040108662F6FBC 211401020304",
                      "> i15xfer uid E0040108662F6FBC 2014",
                      "log: Block 20 of tag E0040108662F6FBC written and read back: 01 02 03 04.",
                      "finished: Block 20 of tag E0040108662F6FBC written and read back: 01 02 03 04."});
    QCOMPARE(tag->blocks[20], (fake::Bytes{1, 2, 3, 4}));
    QVERIFY(d.block.before() == hex("09080706"));
    QCOMPARE(d.block.identity().uid, std::string("E0040108662F6FBC"));
    // No: nothing happens
    d.yes = false;
    d.writeBlock(20, hex("05060708"));
    QCOMPARE(d.end.code, std::string("declined"));
    QCOMPARE(tag->writes, 1);
}

void TestCoreFlow::blockFails_data()
{
    QTest::addColumn<int>("block");
    QTest::addColumn<int>("bytes");
    QTest::addColumn<int>("fault");
    QTest::addColumn<QString>("code");
    QTest::newRow("no such block") << 80 << 4 << -1 << u"refused"_s;
    QTest::newRow("negative block") << -1 << 4 << -1 << u"refused"_s;
    QTest::newRow("counter") << 79 << 4 << -1 << u"refused"_s;
    QTest::newRow("too short") << 20 << 3 << -1 << u"refused"_s;
    QTest::newRow("too long") << 20 << 5 << -1 << u"refused"_s;
    QTest::newRow("locked") << 21 << 4 << -1 << u"refused"_s;
    QTest::newRow("locked meanwhile") << 20 << 4 << 0 << u"write_failed"_s;
    QTest::newRow("not stored") << 20 << 4 << 1 << u"verify_failed"_s;
    QTest::newRow("taken away") << 20 << 4 << 2 << u"no_tag"_s;
    QTest::newRow("reader silent") << 20 << 4 << 3 << u"write_failed"_s;
}

void TestCoreFlow::blockFails()
{
    QFETCH(int, block);
    QFETCH(int, bytes);
    QFETCH(int, fault);
    QFETCH(QString, code);
    const TagV tag = fake::slix2();
    tag->locked.insert(21);
    FakeReaderV reader({tag});
    Device d = nfcVDevice(&reader);
    d.afterCheck = [&] {
        if (fault == 0)
            tag->locked.insert(20);
        tag->badWrites = fault == 1;
        tag->gone = fault == 2;
        d.silent = fault == 3 ? "i15xfer" : "";
    };
    d.writeBlock(block, osc::Bytes(size_t(bytes), '\x01'));
    QVERIFY(d.end.kind == Do::Failed);
    QCOMPARE(QString::fromStdString(d.end.code), code);
    QCOMPARE(tag->blocks[20], (fake::Bytes{0, 0, 0, 0}));
    QCOMPARE(tag->writes, fault == 0 || fault == 1 ? 1 : 0);
    QVERIFY(!contains(d.lines, "flow still runs"));
}

void TestCoreFlow::blockOutOfOrder()
{
    const TagV tag = fake::slix2();
    FakeReaderV reader({tag});
    Device d = nfcVDevice(&reader);
    const osc::taganalysis::Report report = d.analyze();
    osc::type5::WriteFlow flow;
    const auto idle = [&](bool withCleared) {
        std::vector<osc::FlowNext> all{flow.answered(true), flow.reply(reply("ok")), flow.noAnswer(), flow.notSent()};
        if (withCleared)
            all.push_back(flow.cleared());
        return std::all_of(all.begin(), all.end(), [](const osc::FlowNext &n) { return n.kind == Do::Failed && n.code.empty(); });
    };
    QVERIFY(idle(true));
    QVERIFY(!flow.check(report).empty()); // not started: no data
    QVERIFY(idle(true));
    flow.start(20, hex("01020304"));
    QVERIFY(idle(true)); // no check yet
    QVERIFY(!flow.check({}).empty());
    QVERIFY(idle(true));
    flow.start(20, hex("01020304"));
    QVERIFY(flow.check(report).empty());
    QVERIFY(idle(false));
    QVERIFY(flow.cleared().kind == Do::Ask);
    QVERIFY(flow.cleared().kind == Do::Failed); // the question comes first
    QVERIFY(flow.reply(reply("ok")).kind == Do::Failed);
    QVERIFY(flow.answered(true).kind == Do::Send);
    QCOMPARE(flow.notSent().code, std::string("busy"));
    QVERIFY(idle(true));
    flow.check(report); // ended: starts nothing
    QVERIFY(idle(true));
    QCOMPARE(tag->writes, 0);
}

QTEST_GUILESS_MAIN(TestCoreFlow)
#include "tst_coreflow.moc"

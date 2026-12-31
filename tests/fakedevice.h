#ifndef FAKEDEVICE_H
#define FAKEDEVICE_H

#include "core/bambudumpstore.h"
#include "core/corebridge.h"
#include "core/mfc.h"
#include "core/ntag.h"
#include "core/readerinfo.h"
#include "fakecard.h"
#include "fakeclassic.h"
#include "fakentag.h"
#include "fakereaderv.h"

#include <OscOpenPrintTag.h>
#include <OsdDumps.h>
#include <OsdSession.h>

#include <QJsonDocument>
#include <QTest>

#include <functional>
#include <memory>
#include <string>

// Session of a display board, emulated reader
namespace fakedevice {

using namespace Qt::StringLiterals;

using Handler = std::function<QJsonObject(const QJsonObject &)>;

inline constexpr char Rc522[] = R"({"chip":"MFRC522","ver":"92","rf":["14a"],"raw":["crc","bits","nocrc"],"bus":"spi"})";
inline constexpr char Pn5180[] = R"({"chip":"PN5180","ver":"41","rf":["14a","15693"],"raw":["crc"],"bus":"spi"})";
inline constexpr char Pn532[] = R"({"chip":"PN532","ver":"32010607","rf":["14a"],"raw":["crc","bits","nocrc"],"bus":"i2c"})";
inline constexpr char St25r3916[] = R"({"chip":"ST25R3916","ver":"2A","rf":["14a"],"raw":["crc"],"bus":"spi"})";

inline QJsonObject error(const char *code)
{
    return {{u"status"_s, u"error"_s},
            {u"code"_s, QLatin1StringView(code)},
            {u"message"_s, QLatin1StringView(code)}};
}

// The edge of the device, here with Qt
inline osd::Incoming incoming(const QJsonObject &o)
{
    osd::Incoming in;
    in.id = o.value(u"id"_s).toInt();
    if (o.value(u"status"_s) == "event"_L1) {
        in.kind = osd::Incoming::Kind::Progress;
        in.done = o.value(u"done"_s).toInt();
        in.total = o.value(u"total"_s).toInt();
        return in;
    }
    in.kind = osd::Incoming::Kind::Reply;
    in.reply = corebridge::toReply(o);
    if (o.contains(u"cmds"_s)) {
        in.kind = osd::Incoming::Kind::Identity;
        in.info = ReaderInfo::fromMessage(o).core();
    }
    return in;
}

// The edge of the device, here with Qt
inline osc::bambu::Dump parseDump(const osc::Bytes &json)
{
    const QJsonObject o = QJsonDocument::fromJson(corebridge::toQByteArray(json)).object();
    const BambuDump dump = BambuDump::fromJsonBlocks(o.value(u"uid"_s).toString(), o.value(u"blocks"_s).toArray());
    return {dump.uid.toStdString(), corebridge::toBytes(dump.data)};
}

// microSD card in memory, outlives its dumps()
class FakeCard : public CardFiles
{
public:
    static std::string scan(const std::string &uid) { return "/OmniSpool/bambu_scans/" + uid + ".json"; }

    std::shared_ptr<const osd::Dumps> dumps() { return std::make_shared<osd::Dumps>(originals(), parseDump); }
};

// Reader part and UI task of a device
class Device
{
public:
    explicit Device(const char *reader = Rc522, int limit = 300, const osd::TigerData *tiger = nullptr)
        : m_limit(limit), m_tiger(tiger)
    {
        chip = reader;
        noTag();
    }

    void noTag()
    {
        tag = [](const QJsonObject &) { return error("no_tag"); };
    }
    template <typename Fake>
    void place(Fake *fake)
    {
        tag = [fake](const QJsonObject &o) { return fake->handle(o); };
    }

    QJsonObject identity() const
    {
        QJsonObject o = QJsonDocument::fromJson(FakeReaderV::identity()).object();
        o.insert(u"status"_s, u"ok"_s);
        const QByteArray list = '[' + chip + ']';
        o.insert(u"readers"_s, QJsonDocument::fromJson(list).array());
        o.insert(u"maxline"_s, m_limit);
        o.insert(u"maxdata"_s, m_limit);
        return o;
    }

    // One turn of the UI task; true: sent
    bool turn()
    {
        session.tick(now);
        // A final step never goes by one tap
        const osd::View &view = session.view();
        if (view.state == osd::View::State::Ask && osc::isFinal(view.question.id) && view.question.checkText.isEmpty())
            QTest::qFail(("no check mark: " + view.question.id).c_str(), __FILE__, __LINE__);
        const std::string line = session.takeLine();
        if (line.empty()) {
            now += 50;
            return false;
        }
        if (int(line.size()) > m_limit)
            qFatal("line of %d characters: %s", int(line.size()), line.c_str());
        const QJsonObject cmd = QJsonDocument::fromJson(QByteArray::fromStdString(line)).object();
        const QString name = cmd.value(u"cmd"_s).toString();
        commands << name;
        lines << cmd;
        if (silent)
            return true;
        QJsonObject answer = name == "ping"_L1 ? identity() : chip == "{}" ? error("no_reader") : tag(cmd);
        answer.insert(u"id"_s, cmd.value(u"id"_s));
        now += name == "select"_L1 && answer.value(u"code"_s) == "no_tag"_L1 ? 300 : 20;
        if (events)
            session.received(incoming({{u"status"_s, u"event"_s},
                                       {u"id"_s, cmd.value(u"id"_s)},
                                       {u"done"_s, 3},
                                       {u"total"_s, 7}}),
                             now);
        else
            count(cmd, answer);
        session.received(incoming(answer), now);
        checkBar();
        return true;
    }
    // While it writes: never back or away
    void checkBar()
    {
        const osd::View &v = session.view();
        const bool same = v.state == osd::View::State::Write && v.shown == m_shown;
        if (same && m_total > 0 && (v.total == 0 || v.done * m_total < m_done * v.total))
            QTest::qFail(qPrintable(u"bar went from %1/%2 to %3/%4"_s.arg(m_done).arg(m_total).arg(v.done).arg(v.total)),
                         __FILE__, __LINE__);
        if (v.state == osd::View::State::Write && !same)
            steps.clear();
        m_shown = v.shown;
        m_done = v.done;
        m_total = v.total;
        if (v.state == osd::View::State::Write && v.total > 0 && (steps.isEmpty() || steps.last() != v.done * 100 / v.total))
            steps << v.done * 100 / v.total;
    }
    // As the firmware: one event per sector
    void count(const QJsonObject &cmd, const QJsonObject &answer)
    {
        const QString name = cmd.value(u"cmd"_s).toString();
        const int blocks = name == "mfcread"_L1    ? cmd.value(u"count"_s).toInt()
                           : name == "mfcwrite"_L1 ? int(cmd.value(u"data"_s).toString().size() / 32)
                                                   : 0;
        const int first = cmd.value(u"block"_s).toInt();
        if (blocks < 1)
            return;
        const int from = mfc::sectorOf(first), total = mfc::sectorOf(first + blocks - 1) - from + 1;
        const int done = answer.value(u"status"_s) == "ok"_L1 ? total : mfc::sectorOf(answer.value(u"block"_s).toInt(first)) - from;
        for (int i = 1; total > 1 && i <= done; ++i) {
            session.received(incoming({{u"status"_s, u"event"_s}, {u"id"_s, cmd.value(u"id"_s)}, {u"done"_s, i}, {u"total"_s, total}}), now);
            checkBar();
        }
    }
    bool until(const std::function<bool()> &reached, int turns = 5000)
    {
        while (turns-- > 0) {
            if (reached())
                return true;
            turn();
        }
        return false;
    }
    bool until(osd::View::Tag t)
    {
        return until([&] { return session.view().tag == t; });
    }
    bool until(osd::View::State s)
    {
        return until([&] { return session.view().state == s; });
    }
    void run(int ms)
    {
        for (const long long end = now + ms; now < end;)
            turn();
    }

    QByteArray chip;
    Handler tag;
    long long now = 1000;
    QStringList commands;
    QList<QJsonObject> lines;
    osd::Render render = [](const osc::Text &t) { return t.render(); };
    bool silent = false;
    bool events = false;
    bool pc = false;
    int claims = 0;
    int releases = 0;
    QList<int> steps; // of the bar while it writes, percent
    std::shared_ptr<const osd::Dumps> dumps; // null: no card slot
    osd::Passwords *passwords = nullptr;

private:
    unsigned m_shown = 0;
    int m_done = 0;
    int m_total = 0;
    int m_limit;
    const osd::TigerData *m_tiger; // null: no names

public:
    osd::Session session{{corebridge::hmacSha256, corebridge::parseJsonObject,
                          [this](const osc::Text &t) { return render(t); },
                          [this] {
                              if (pc)
                                  return false;
                              ++claims;
                              return true;
                          },
                          [this] { ++releases; }, [this] { return pc; },
                          [this](const std::string &uid) {
                              osc::bambu::Dump dump;
                              if (dumps)
                                  dumps->find(uid, &dump);
                              return dump;
                          },
                          [this](const std::string &uid, osc::Text *problem) {
                              return passwords ? passwords->lookUp(uid, problem) : std::vector<osc::Bytes>();
                          },
                          m_tiger}};
};

inline osc::openspool::Data openSpoolData()
{
    osc::openspool::Data d;
    d.type = "PLA";
    d.brand = "Acme";
    d.colorHex = "FF00AA";
    d.minTemp = 190;
    d.maxTemp = 230;
    d.colorName = "Pink";
    d.material = "PLA Silk";
    d.weight = "1000";
    d.diameter = "1.75";
    return d;
}

// Other bytes with every call
inline osc::Bytes fakeRandom(std::size_t count)
{
    static char next = 0;
    ++next;
    return osc::Bytes(count, next);
}

// Fits the 144 bytes of an NTAG213
inline osc::openspool::Data smallOpenSpoolData()
{
    osc::openspool::Data d = openSpoolData();
    d.brand = "A";
    d.colorName = d.material = d.weight = d.diameter = {};
    return d;
}

inline osc::Bytes openSpoolMessage()
{
    return osc::openspool::toNdefMessage(openSpoolData());
}

inline void writeOpenSpool(FakeNtag *tag, const osc::openspool::Data &data = openSpoolData())
{
    const osc::Bytes tlv = osc::ndef::wrapTlv(osc::openspool::toNdefMessage(data));
    QVERIFY(qsizetype(tlv.size()) <= tag->data.size());
    tag->data.replace(0, qsizetype(tlv.size()), corebridge::toQByteArray(tlv));
}

inline void writeOpenSpool(FakeClassic *tag)
{
    QString error;
    const QList<mfc::Write> plan = mfc::planNdef(tag->blocks(), corebridge::toQByteArray(openSpoolMessage()),
                                                 mfc::Protection::None, {}, &error);
    QVERIFY2(!plan.isEmpty(), qPrintable(error));
    for (const mfc::Write &w : plan)
        tag->memory.replace(w.block * 16, w.data.size(), w.data);
}

inline FakeClassic bambuTag(const QByteArray &hexUid = "3A1C6DAE")
{
    FakeClassic tag(64);
    tag.uid = QString::fromLatin1(hexUid);
    tag.memory.replace(0, 4, QByteArray::fromHex(hexUid));
    tag.memory[4] = char(tag.memory[0] ^ tag.memory[1] ^ tag.memory[2] ^ tag.memory[3]);
    tag.memory.replace(5, 3, QByteArray::fromHex("080400")); // SAK, ATQA
    const osc::Bytes uid = corebridge::toBytes(QByteArray::fromHex(tag.uid.toLatin1()));
    const std::vector<osc::Bytes> keys = osc::bambu::Dump::deriveKeysA(uid, corebridge::hmacSha256);
    for (int s = 0; s < 16; ++s)
        tag.setTrailer(s, corebridge::toQByteArray(keys[size_t(s)]), QByteArray::fromHex("878787"), 0x69,
                       QByteArray(6, char(0xB0 + s)));
    tag.memory.replace(2 * 16, 3, "PLA");
    tag.memory.replace(4 * 16, 9, "PLA Basic");
    tag.memory.replace(5 * 16, 4, QByteArray::fromHex("112233FF"));
    return tag;
}

// Empty OpenPrintTag data behind a well-known record
inline void initializeBehind(fake::TagV *tag, const std::string &type, const std::string &payload)
{
    // Last block of a SLIX2: its counter
    osc::opt::Layout layout = osc::opt::layoutFor(int(tag->blocks.size() - 1) * 4, 4, true);
    layout.preceding = {{1, type, payload}};
    osc::Text problem;
    const osc::Bytes data = osc::opt::initialize(layout, &problem);
    QVERIFY2(!data.empty(), problem.render().c_str());
    for (size_t i = 0; i < data.size(); ++i)
        tag->blocks[i / 4][i % 4] = uint8_t(data[i]);
}

// Dump file with all keys, as collected
inline QByteArray appDump(const FakeClassic &tag)
{
    return corebridge::toQByteArray(
        osc::bambu::Dump{corebridge::toStd(tag.uid), corebridge::toBytes(tag.memory)}.toJson());
}

} // namespace fakedevice

#endif // FAKEDEVICE_H

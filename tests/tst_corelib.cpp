#include "core/corebridge.h"
#include "qtcore.h"
#include "core/commandsequence.h"
#include "core/openspool.h"
#include "core/spoolmanclient.h"
#include "core/tagidentity.h"

#include <OscPasswordExportJson.h>

#include <QJsonArray>
#include <QJsonDocument>
#include <QMessageAuthenticationCode>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QTest>
#include <QTranslator>
#include <QUrl>
#include <QUrlQuery>

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <tuple>
#include <type_traits>

// Pure functions of OmniSpool.ino, see CMakeLists.txt
namespace sketch {
using byte = std::uint8_t;
static struct { byte sak; } g_tag;
#define PROGMEM
#include "sketchtables.h"
#undef PROGMEM
} // namespace sketch

using namespace Qt::StringLiterals;

namespace {

// Only the texts this test needs
class GermanTranslator : public QTranslator
{
public:
    QString translate(const char *context, const char *source, const char *, int) const override
    {
        if (qstrcmp(context, "tst_corelib") != 0)
            return {};
        if (qstrcmp(source, "%1 before %2") == 0)
            return u"%2 nach %1"_s;
        if (qstrcmp(source, "Size") == 0)
            return u"Größe"_s;
        return {};
    }
    bool isEmpty() const override { return false; }
};

template <typename T, typename = void>
struct HasArg : std::false_type {};
template <typename T>
struct HasArg<T, std::void_t<decltype(std::declval<osc::Text &>().arg(std::declval<T>()))>> : std::true_type {};

std::vector<std::string> list(std::initializer_list<const char *> items)
{
    return std::vector<std::string>(items.begin(), items.end());
}

osc::Bytes hmac(const osc::Bytes &key, const osc::Bytes &message)
{
    return corebridge::toBytes(QMessageAuthenticationCode::hash(
        corebridge::toQByteArray(message), corebridge::toQByteArray(key), QCryptographicHash::Sha256));
}

// Flat reply from JSON text, with its tags
osc::Reply reply(const char *json)
{
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    if (!doc.isObject())
        qFatal("bad test JSON: %s", json);
    return corebridge::toReply(doc.object());
}

osc::JsonObject object(const char *json)
{
    return reply(json).message;
}

using Kind = osc::Analyzer::Next::Kind;

osc::Analyzer analyzer(std::function<bool()> fullRaw = [] { return true; })
{
    return osc::Analyzer({hmac, corebridge::parseJsonObject, nullptr, nullptr, std::move(fullRaw)});
}

// Good answer with these bytes
osc::Reply dataReply(const osc::Bytes &bytes)
{
    osc::Reply r = reply(R"({"status":"ok"})");
    osc::jsonInsert(&r.message, "data", osc::jsonString(osc::toHex(bytes)));
    return r;
}

osc::ReaderInfo reader(int maxLine = 300, int maxData = 300, bool nfcV = false)
{
    osc::ReaderInfo info;
    info.valid = true;
    info.maxLine = maxLine;
    info.maxData = maxData;
    if (nfcV) {
        info.commands = {"i15inv"};
        info.readers = {{"CLRC663", "18", {"14a", "15693"}, {}, "spi"}};
    }
    return info;
}

osc::Bytes hex(const char *text)
{
    osc::Bytes b;
    if (!osc::fromHex(text, &b))
        qFatal("bad test hex: %s", text);
    return b;
}

using JobKind = osc::JobNext::Kind;

// "cmd block key[b] data" of a job's command
std::string line(const osc::JobNext &n)
{
    if (n.kind != JobKind::Send)
        return n.kind == JobKind::Finished ? "finished" : "failed: " + n.error.render();
    std::string out = osc::stringAt(n.command, "cmd");
    if (osc::jsonValue(n.command, "block").kind == osc::JsonValue::Kind::Number)
        out += " " + osc::jsonValue(n.command, "block").text;
    if (const std::string key = osc::stringAt(n.command, "key"); !key.empty())
        out += " " + key + (osc::jsonValue(n.command, "keyb").text == "true" ? "b" : "");
    if (const std::string data = osc::stringAt(n.command, "data"); !data.empty())
        out += " " + data;
    return out;
}

osc::Reply error(const char *code)
{
    osc::Reply r = reply(R"({"status":"error","message":"text"})");
    osc::jsonInsert(&r.message, "code", osc::jsonString(code));
    return r;
}

// A few fields of each type
osc::opt::Spec openPrintTagSpec()
{
    using osc::opt::Type;
    osc::opt::Spec s;
    s.fields[int(osc::opt::Region::Main)] = {
        {0, "material_type", Type::Enum, true, 0, {}, {}, "types"},
        {1, "brand_name", Type::String, true, 8, {}, {}, {}},
        {2, "density", Type::Number, false, 0, 0.0, 10.0, {}},
        {3, "tags", Type::EnumArray, false, 2, {}, {}, "tags"},
        {4, "temperature", Type::Int, false, 0, -5.0, 300.0, {}},
        {5, "primary_color", Type::ColorRgba, false, 0, {}, {}, {}},
        {6, "color_lab", Type::ColorLab, false, 0, {}, {}, {}},
        {7, "instance_uuid", Type::Uuid, false, 0, {}, {}, {}},
        {200, "opened", Type::Bool, false, 0, {}, {}, {}},
        {201, "made", Type::Timestamp, false, 0, {}, {}, {}},
    };
    s.enums["types"] = {{0, "PLA", {}}, {30, "PETG", {}}};
    s.enums["tags"] = {{0, "glitter", {"filled"}}, {1, "filled", {}}, {2, "matte", {}}};
    return s;
}

osc::opt::Value doubleValue(double number)
{
    osc::opt::Value v;
    v.kind = osc::opt::Value::Kind::Double;
    v.number = number;
    return v;
}

osc::opt::Value listValue(std::vector<osc::opt::Value> items)
{
    osc::opt::Value v;
    v.kind = osc::opt::Value::Kind::List;
    v.list = std::move(items);
    v.text = "[…]";
    return v;
}

osc::opt::Value kindValue(osc::opt::Value::Kind kind, bool flag = false)
{
    osc::opt::Value v;
    v.kind = kind;
    v.flag = flag;
    return v;
}

const char KeyF[] = "FFFFFFFFFFFF";
const char TransportTrailer[] = "FFFFFFFFFFFFFF078069FFFFFFFFFFFF";

// Per sector: two keys A, one B
osc::mfcreset::Request resetRequest(int blocks, std::vector<osc::mfcreset::TrailerWrite> trailers = {})
{
    osc::mfcreset::Request r;
    r.uid = "3A1C6DAE";
    r.tagBlocks = blocks;
    const size_t sectors = size_t(osc::mfc::sectorCount(blocks));
    r.keysA.assign(sectors, {hex("A0A1A2A3A4A5"), hex(KeyF)});
    r.keysB.assign(sectors, {hex("B0B1B2B3B4B5")});
    r.trailers = std::move(trailers);
    return r;
}

using osc::spoolman::Choice;
using osc::spoolman::Offer;
using SpoolFlow = osc::spoolman::Flow;

QJsonArray jsonArray(const char *text)
{
    const QJsonDocument doc = QJsonDocument::fromJson(text);
    if (!doc.isArray())
        qFatal("bad test JSON: %s", text);
    return doc.array();
}

QJsonObject jsonObject(const char *text)
{
    const QJsonDocument doc = QJsonDocument::fromJson(text);
    if (!doc.isObject())
        qFatal("bad test JSON: %s", text);
    return doc.object();
}

// Spoolman's lists that new spools need
class SmallSpoolman
{
public:
    QJsonArray vendors, filaments, spools, catalog, materials;
    QString version = u"0.27.1"_s;
    QStringList lines;         // requests and questions
    QList<QJsonObject> posted; // bodies
    std::string question;      // the last one
    int failAt = 0;            // 1: the next request
    bool isLost = false;       // done, only its answer fails
    QString broken;            // "GET /spool": no JSON
    std::function<void()> beforeLink; // once

    osc::spoolman::Response answer(const osc::spoolman::Request &r)
    {
        using Response = osc::spoolman::Response;
        const QString verb = QString::fromStdString(r.verb), path = QString::fromStdString(r.path).mid(7); // "/api/v1"
        const QString query = QString::fromStdString(r.query);
        lines << verb + u' ' + path + (query.isEmpty() ? QString() : u'?' + query);
        const bool fails = failAt > 0 && --failAt == 0;
        if (fails && !isLost)
            return {Response::Kind::Answer, 500, R"({"message":"made up"})", {}, {}};
        const auto [status, body] = verb == "GET"_L1
            ? read(path, query)
            : change(verb, path, QJsonDocument::fromJson(QByteArray::fromStdString(r.body)).object());
        if (fails)
            return {Response::Kind::Timeout, 0, {}, {}, osc::Text("", "10")};
        if (verb + u' ' + path == broken)
            return {Response::Kind::Answer, status, "[{", {}, {}};
        const QJsonDocument doc = body.isArray() ? QJsonDocument(body.toArray()) : QJsonDocument(body.toObject());
        return {Response::Kind::Answer, status, corebridge::toBytes(doc.toJson(QJsonDocument::Compact)), {}, {}};
    }

    void tag(int spool, const char *uid)
    {
        for (qsizetype i = 0; i < spools.size(); ++i) {
            QJsonObject s = spools.at(i).toObject();
            QJsonArray tags = s.value("tags"_L1).toArray(); // beside those it has
            tags.append(QJsonObject{{u"uid"_s, QString::fromLatin1(uid)}});
            if (s.value("id"_L1).toInt() == spool)
                s.insert("tags"_L1, tags);
            spools[i] = s;
        }
    }

    QString tagsOf(int spool) const
    {
        const QJsonDocument tags(byId(spools, spool).value("tags"_L1).toArray());
        return QString::fromUtf8(tags.toJson(QJsonDocument::Compact));
    }

private:
    using Answer = std::pair<int, QJsonValue>;

    static QJsonObject byId(const QJsonArray &list, int id)
    {
        for (const QJsonValue &one : list) {
            if (one.toObject().value("id"_L1).toInt() == id)
                return one.toObject();
        }
        return {};
    }

    // With the whole vendor or filament inside
    static QJsonArray filled(QJsonArray list, const QString &key, const QJsonArray &others)
    {
        for (qsizetype i = 0; i < list.size(); ++i) {
            QJsonObject one = list.at(i).toObject();
            const int id = one.take(key + "_id"_L1).toInt();
            if (id > 0)
                one.insert(key, byId(others, id));
            list[i] = one;
        }
        return list;
    }

    Answer read(const QString &path, const QString &query) const
    {
        if (path == "/info"_L1)
            return {200, QJsonObject{{u"version"_s, version}}};
        if (path == "/vendor"_L1)
            return {200, vendors};
        const QJsonArray full = filled(filaments, u"vendor"_s, vendors);
        if (path == "/filament"_L1)
            return {200, full};
        if (path == "/spool"_L1)
            return {200, filled(spools, u"filament"_s, full)};
        if (path == "/external/material"_L1)
            return {200, materials};
        if (path != "/external/filament/search"_L1)
            return {404, QJsonObject()};
        // As search_filaments() of Spoolman
        const QUrlQuery q(query);
        const QString text = q.queryItemValue(u"query"_s, QUrl::FullyDecoded).toLower();
        const QStringList words = text.split(u' ', Qt::SkipEmptyParts);
        const int limit = q.queryItemValue(u"limit"_s).toInt(), offset = q.queryItemValue(u"offset"_s).toInt();
        QJsonArray page;
        int found = 0;
        for (const QJsonValue &one : catalog) {
            const QJsonObject o = one.toObject();
            QString all;
            for (const char *key : {"manufacturer", "name", "material"})
                all += o.value(QLatin1StringView(key)).toString().toLower() + u' ';
            const bool fits = std::all_of(words.begin(), words.end(),
                                          [&all](const QString &word) { return all.contains(word); });
            if (fits && ++found > offset && page.size() < limit)
                page.append(o);
        }
        return {200, page};
    }

    Answer change(const QString &verb, const QString &path, QJsonObject body)
    {
        static const QRegularExpression tagPath(u"^/spool/(\\d+)/tag(?:/(\\w+))?$"_s);
        const QRegularExpressionMatch match = tagPath.match(path);
        const int spool = match.captured(1).toInt();
        if (match.hasMatch() && verb == "DELETE"_L1) {
            QJsonObject s = byId(spools, spool);
            s.remove("tags"_L1);
            replace(s);
            return {204, QJsonObject()};
        }
        posted << body;
        if (match.hasMatch()) {
            if (beforeLink)
                std::exchange(beforeLink, nullptr)();
            const QString uid = body.value("uid"_L1).toString();
            for (const QJsonValue &one : std::as_const(spools)) {
                const int id = one.toObject().value("id"_L1).toInt();
                if (tagsOf(id).contains(uid) && id != spool)
                    return {409, QJsonObject{{u"message"_s, u"taken"_s}, {u"spool_id"_s, id}}};
            }
            tag(spool, uid.toLatin1().constData());
            return {200, byId(spools, spool)};
        }
        QJsonArray *list = path == "/vendor"_L1 ? &vendors : path == "/filament"_L1 ? &filaments : &spools;
        body.insert("id"_L1, list->isEmpty() ? 1 : list->last().toObject().value("id"_L1).toInt() + 1);
        list->append(body);
        return {200, body};
    }

    void replace(const QJsonObject &spool)
    {
        for (qsizetype i = 0; i < spools.size(); ++i) {
            if (spools.at(i).toObject().value("id"_L1) == spool.value("id"_L1))
                spools[i] = spool;
        }
    }
};

// To its end; questions get the same answer
SpoolFlow::Outcome runFlow(SpoolFlow *flow, SmallSpoolman *server, bool yes = true)
{
    using Next = SpoolFlow::Next::Kind;
    server->lines.clear();
    server->posted.clear();
    SpoolFlow::Next next = flow->begin({});
    while (next.kind != Next::Finished) {
        if (next.kind == Next::Login) {
            next = flow->loggedIn();
        } else if (next.kind == Next::Send) {
            next = flow->answered(server->answer(next.request));
        } else if (next.kind == Next::Ask) {
            server->lines << u"ask "_s + QString::fromStdString(next.question.id);
            server->question = next.question.text.render();
            next = flow->answer(yes);
        } else {
            qFatal("the flow stopped");
        }
    }
    return flow->takeOutcome();
}

SpoolFlow::Outcome offerFor(SmallSpoolman *server, const osc::filamenttag::TagValues &tag,
                            const char *uid = "04:a1:b2:c3")
{
    SpoolFlow flow(SpoolmanClient::parser());
    flow.offer(uid, tag);
    return runFlow(&flow, server);
}

SpoolFlow::Outcome createFrom(SmallSpoolman *server, Offer &offer, const Choice &choice, double weight)
{
    SpoolFlow flow(SpoolmanClient::parser());
    flow.create(offer, choice, weight);
    return runFlow(&flow, server);
}

// "*filament 7: Black, 1000 g": the chosen one
QStringList rowsOf(const Offer &offer)
{
    QStringList rows;
    for (std::size_t i = 0; i < offer.choices.size(); ++i) {
        const Choice &c = offer.choices[i];
        const QString kind = c.kind == Choice::Kind::Filament ? u"filament %1"_s.arg(c.filament.id)
                             : c.kind == Choice::Kind::Spool  ? u"spool %1"_s.arg(c.spool.id)
                                                              : u"new"_s;
        rows << (int(i) == offer.chosen ? u"*"_s : QString()) + kind + ": "_L1
                    + QString::fromStdString(osc::spoolman::choiceName(c, false));
    }
    return rows;
}

osc::filamenttag::TagValues tagOf(const char *brand, const char *material, const char *detail, const char *color,
                                  const char *hex, const char *weight = "1000", const char *diameter = "1.75")
{
    osc::filamenttag::TagValues v;
    v.brand = brand;
    v.material = material;
    v.detail = detail;
    v.color = color;
    v.hex = hex;
    v.weight = weight;
    v.diameter = diameter;
    return v;
}

// As a Bambu Lab tag: no color name
osc::filamenttag::TagValues matteTag(const char *weight = "1000")
{
    return tagOf("Bambu Lab", "PLA", "PLA Matte", "", "000000FF", weight);
}

const char MatteCatalog[] = R"([
    {"id":"matte","manufacturer":"Bambu Lab","name":"Matte Charcoal","material":"PLA","density":1.31,"weight":1000.0,
     "spool_weight":250.0,"diameter":1.75,"color_hex":"000000","extruder_temp":220,"bed_temp":60,"finish":"matte",
     "translucent":false,"glow":false},
    {"id":"black","manufacturer":"Bambu Lab","name":"Black","material":"PLA","density":1.24,"weight":1000.0,
     "diameter":1.75,"color_hex":"000000"}])";
const char Materials[] = R"x([{"material":"PLA","density":1.24,"extruder_temp":210,"bed_temp":50},
    {"material":"PLA+","density":1.26},{"material":"Flexible (TPU)","density":1.21},{"material":"Odd","density":99}])x";
const char Searched[] = "GET /external/filament/search?query=Bambu%20Lab%20PLA&limit=100&offset=0";


} // namespace

class TestCoreLib : public QObject
{
    Q_OBJECT

private slots:
    void hexValid();
    void hexInvalid_data();
    void hexInvalid();
    void hexLoose();
    void hexTyped();
    void substitute_data();
    void substitute();
    void textArgs();
    void textEmpty();
    void bridgeBytes();
    void bridgeTranslation();
    void ndefRoundTrip();
    void ndefInvalid_data();
    void ndefInvalid();
    void ndefTlv();
    void ntagSignature();
    void ecdsaP256();
    void sha256Vectors();
    void tigerFields();
    void tigerInvalid();
    void tigerSignature();
    void tigerContent();
    void tigerWriteCheck();
    void tigerWriteFlow();
    void tigerOwnValues();
    void barLevels();
    void barNeverBack();
    void barInvalid_data();
    void barInvalid();
    void tigerRead();
    void tagValuesBambu();
    void tagValuesOpenSpool();
    void tagValuesOpenPrintTag();
    void tagValuesTiger();
    void tagValuesTaken();
    void productMatch_data();
    void productMatch();
    void onlyCertain();
    void urlEncoding();
    void catalogEntries();
    void newSpoolOffers();
    void newSpoolSecondTag();
    void newSpoolTwins();
    void searchFilaments_data();
    void searchFilaments();
    void newSpoolSizes();
    void newSpoolFromTag();
    void newSpoolDensity_data();
    void newSpoolDensity();
    void newSpoolSearches();
    void newSpoolOwner();
    void newSpoolRefused();
    void newSpoolWithoutCatalog();
    void newSpoolCreated();
    void newSpoolBodies();
    void newSpoolWeights_data();
    void newSpoolWeights();
    void newSpoolTriedAgain();
    void newSpoolConflict();
    void readerWithoutNfcV();
    void openPrintTagFullWeight();
    void analyzerLostVersion();
    void analyzerType2();
    void textNested();
    void mfcAccess();
    void sketchTables();
    void byteHelpers();
    void typedUid();
    void replyLists();
    void sectorReasons();
    void mfcLayoutAndMad();
    void mfcPlanErrors();
    void ntagPlan();
    void type5Parse();
    void hkdfRfc5869_data();
    void hkdfRfc5869();
    void hkdfLimits();
    void bambuDump();
    void cborDecode_data();
    void cborDecode();
    void cborDamaged_data();
    void cborDamaged();
    void cborEncode();
    void cborHalf();
    void stringsToDouble_data();
    void stringsToDouble();
    void stringsNumberText();
    void stringsUtf8();
    void openPrintTagFields();
    void openPrintTagApplies_data();
    void openPrintTagApplies();
    void openPrintTagRefuses_data();
    void openPrintTagRefuses();
    void openPrintTagKeeps();
    void openPrintTagLayout();
    void stringsTrimmed();
    void stringsToInt_data();
    void stringsToInt();
    void jsonWriteAndLookup();
    void openSpoolTypes();
    void bambuKeep();
    void bambuReadCheck();
    void databaseNames();
    void databaseTimeLeft();
    void directClonePath();
    void modeRule();
    void bambuDraw();
    void openSpoolSizeText();
    void openPrintTagSizeText();
    void openPrintTagLabels();
    void openPrintTagMaterialType();
    void spoolmanFirstColor();
    void onlineTexts();
    void firmwareAddress_data();
    void firmwareAddress();
    void firmwareOffer_data();
    void firmwareOffer();
    void firmwareSentOn_data();
    void firmwareSentOn();
    void wifiEntry();
    void openSpoolJson();
    void openSpoolRead();
    void tagKeys();
    void readerInfo();
    void tagIdentityReply();
    void tagIdentityModes();
    void bridgeStrings();
    void analysisClassify();
    void analysisClassic();
    void analysisNtagAndType5();
    void analysisHelpers();
    void reportLines();
    void commandJson();
    void magicCloneSteps();
    void resetPlans();
    void writeChecks();
    void unknownPasswords();
    void writeChecksType5();
    void protectionOfTags();
    void reasonsThatStay();
    void jsonAccess();
    void replyErrorTexts();
    void splitterWhole();
    void repeatedOnce_data();
    void repeatedOnce();
    void ntagAgain();
    void splitterWrite();
    void splitterWriteStops_data();
    void splitterWriteStops();
    void splitterReads();
    void splitterBambu();
    void splitterFindsNfcV();
    void splitterFindEnds();
    void splitterRepeats();
    void replyTagData();
    void analyzerClassic();
    void analyzerClassicKeys();
    void analyzerKeyOrder();
    void analyzerDump();
    void analyzerNtag();
    void exportBase64();
    void exportFile();
    void exportContent();
    void exportNames();
    void factoryPwd();
    void drawnPassword();
    void exportTexts();
    void passwordRules();
    void mergeLists();
    void analyzerType5();
    void analyzerType5Limits();
    void analyzerSlix2();
    void analyzerOther();
    void analyzerFails_data();
    void analyzerFails();
    void gateDecides();
    void sequenceRuns();
    void sequenceStops();
    void mfcResetRuns();
    void mfcResetStops_data();
    void mfcResetStops();
    void mfcResetSlips();
    void mfcResetLooks();
    void mfcResetCodes();
    void mfcResetInvalid();
    void tagResetJob();
    void tagResetFlow();
    void tagResetFlowRefuses();
    void gateOffersReset();
};

void TestCoreLib::hexValid()
{
    const osc::Bytes bytes("\x00\xFF\x7F\x0A", 4);
    QCOMPARE(osc::toHex(bytes), std::string("00FF7F0A"));
    QCOMPARE(osc::toHex(osc::Bytes()), std::string());
    osc::Bytes out = "unchanged";
    QVERIFY(osc::fromHex("00ff7F0a", &out));
    QCOMPARE(out, bytes);
    QVERIFY(osc::fromHex("", &out));
    QVERIFY(out.empty());
}

void TestCoreLib::hexInvalid_data()
{
    QTest::addColumn<QByteArray>("hex");
    QTest::newRow("odd") << "0"_ba;
    QTest::newRow("letter g") << "0G"_ba;
    QTest::newRow("leading space") << " 00"_ba;
    QTest::newRow("trailing space") << "00 "_ba;
    QTest::newRow("prefix") << "0x00"_ba;
    QTest::newRow("separator") << "00:11"_ba;
    QTest::newRow("umlaut") << "Ä00"_ba;
}

void TestCoreLib::hexInvalid()
{
    QFETCH(QByteArray, hex);
    osc::Bytes out = "unchanged";
    QVERIFY(!osc::fromHex(std::string_view(hex.constData(), size_t(hex.size())), &out));
    QCOMPARE(out, std::string("unchanged"));
}

void TestCoreLib::hexTyped()
{
    // Spaces, colons and dashes may separate bytes
    for (const char *text : {"CAFE0001", "ca:fe 00-01", " CA\tFE 00 01 ", "ca-fe:00 01"}) {
        osc::Bytes bytes = "old";
        QVERIFY2(osc::typedHex(text, &bytes), text);
        QCOMPARE(bytes, hex("CAFE0001"));
    }
    for (const char *text : {"", "- -", "::", "CAFE000", "CAFE000G", "0xCAFE0001", "CA FE 0", "\xC3\x84""0"}) {
        osc::Bytes bytes = "old";
        QVERIFY2(!osc::typedHex(text, &bytes), text);
        QCOMPARE(bytes, osc::Bytes("old"));
    }
    // While typing: half a byte, only separators
    for (const char *text : {"", "C", "CAFE000", "- -", "ca:fe 00-0", " \t"})
        QVERIFY2(osc::isTypedHex(text), text);
    for (const char *text : {"G", "CAFE000G", "0x", "CA.FE", "\xC3\x84"})
        QVERIFY2(!osc::isTypedHex(text), text);
}

void TestCoreLib::hexLoose()
{
    for (const QByteArray &text : {""_ba, "00ff7F0a"_ba, "0"_ba, "U1"_ba, "0G1"_ba, " 00 "_ba, "abc"_ba, "zz"_ba,
                                   "00:11"_ba, "\xC3\x84""12"_ba})
        QCOMPARE(corebridge::toQByteArray(osc::looseHex(text.toStdString())), QByteArray::fromHex(text));
}

void TestCoreLib::substitute_data()
{
    QTest::addColumn<QString>("pattern");
    QTest::addColumn<QStringList>("args");
    QTest::addColumn<QString>("expected");
    const QStringList ab{u"a"_s, u"b"_s};
    QTest::newRow("in order") << u"%1 %2"_s << ab << u"a b"_s;
    QTest::newRow("reordered") << u"%2 %1"_s << ab << u"b a"_s;
    QTest::newRow("repeated") << u"%1-%1"_s << ab << u"a-a"_s;
    QTest::newRow("missing argument") << u"%1 %3"_s << ab << u"a %3"_s;
    QTest::newRow("no arguments") << u"100% %1"_s << QStringList() << u"100% %1"_s;
    QTest::newRow("zero is no marker") << u"%0 %1"_s << ab << u"%0 a"_s;
    QTest::newRow("percent before marker") << u"%%1"_s << ab << u"%a"_s;
    QTest::newRow("trailing percent") << u"%1 %"_s << ab << u"a %"_s;
    QTest::newRow("digit after marker") << u"%1x %2"_s << ab << u"ax b"_s;
    QTest::newRow("two digits unmatched") << u"%10"_s << ab << u"%10"_s;
    QStringList twelve;
    for (int i = 1; i <= 12; i++)
        twelve << QString::number(i * 100);
    QTest::newRow("two digits") << u"%12 %10 %1"_s << twelve << u"1200 1000 100"_s;
    QTest::newRow("no rescan") << u"%1 %2"_s << QStringList{u"%2"_s, u"b"_s} << u"%2 b"_s;
    QTest::newRow("utf-8") << u"%1: %2"_s << QStringList{u"Größe"_s, u"→"_s} << u"Größe: →"_s;
}

void TestCoreLib::substitute()
{
    QFETCH(QString, pattern);
    QFETCH(QStringList, args);
    QFETCH(QString, expected);
    std::vector<std::string> values;
    for (const QString &a : std::as_const(args))
        values.push_back(a.toStdString());
    QCOMPARE(QString::fromStdString(osc::substitute(pattern.toStdString(), values)), expected);
}

void TestCoreLib::textArgs()
{
    osc::Text t = OSC_TR("tst_corelib", "%1 %2 %3 %4 %5 %6");
    t.arg("text").arg(std::string("std")).arg(-5).arg(size_t(7)).arg(42ULL).arg(static_cast<unsigned char>(9));
    QCOMPARE(t.args(), list({"text", "std", "-5", "7", "42", "9"}));
    QCOMPARE(t.render(), std::string("text std -5 7 42 9"));
    QCOMPARE(t.context(), "tst_corelib");
    QCOMPARE(t.source(), "%1 %2 %3 %4 %5 %6");
    // Character types are no numbers
    static_assert(HasArg<int>::value && HasArg<unsigned long>::value && HasArg<signed char>::value);
    static_assert(!HasArg<bool>::value && !HasArg<char>::value && !HasArg<wchar_t>::value);
    static_assert(!HasArg<char16_t>::value && !HasArg<char32_t>::value);
    QVERIFY(!t.isEmpty());
    // Chained on a temporary: a value, no reference
    static_assert(std::is_same_v<decltype(OSC_TR("a", "b").arg(1)), osc::Text>);
    static_assert(std::is_same_v<decltype(OSC_TR("a", "b").arg("x").arg(2)), osc::Text>);
    static_assert(std::is_same_v<decltype(t.arg(1)), osc::Text &>);
    const osc::Text &kept = OSC_TR("tst_corelib", "%1/%2").arg("x").arg(2);
    QCOMPARE(kept.render(), std::string("x/2"));
    QCOMPARE(kept.args(), list({"x", "2"}));
    // The meaning is not shown
    QVERIFY(t.meaning() == osc::Text::Meaning::None);
    osc::Text meant = OSC_TR("tst_corelib", "%1/%2").arg("x").as(osc::Text::Meaning::NotProtected);
    meant.arg(2);
    QCOMPARE(meant.render(), std::string("x/2"));
    QVERIFY(meant.meaning() == osc::Text::Meaning::NotProtected);
    QVERIFY(OSC_TR("a", "%1").arg(meant).meaning() == osc::Text::Meaning::None);
    QVERIFY(osc::joined({}).isEmpty());
    QCOMPARE(osc::joined({t, kept}).render(), std::string("text std -5 7 42 9 x/2"));
    QCOMPARE(osc::joined({kept, kept, kept}, "%1|%2").render(), std::string("x/2|x/2|x/2"));
}

void TestCoreLib::textEmpty()
{
    osc::Text empty;
    QVERIFY(empty.isEmpty());
    QCOMPARE(empty.render(), std::string());
    osc::Text noSource("tst_corelib", "");
    noSource.arg("x");
    QVERIFY(noSource.isEmpty());
    QCOMPARE(noSource.render(), std::string());
    QCOMPARE(corebridge::toQString(noSource), QString());
    osc::Text nullSource("tst_corelib", nullptr);
    QVERIFY(nullSource.isEmpty());
    QCOMPARE(nullSource.render(), std::string());
}

void TestCoreLib::bridgeBytes()
{
    const QByteArray data("\x00\x01\xFE\xFF", 4);
    const osc::Bytes bytes = corebridge::toBytes(data);
    QCOMPARE(bytes.size(), size_t(4));
    QCOMPARE(bytes, osc::Bytes("\x00\x01\xFE\xFF", 4));
    QCOMPARE(corebridge::toQByteArray(bytes), data);
    QCOMPARE(corebridge::toQByteArray(osc::Bytes()), QByteArray());
    QVERIFY(corebridge::toBytes(QByteArray()).empty());
}

void TestCoreLib::bridgeTranslation()
{
    osc::Text t = OSC_TR("tst_corelib", "%1 before %2");
    t.arg("Größe").arg(3);
    // Without translation: source text, filled
    QCOMPARE(corebridge::toQString(t), u"Größe before 3"_s);
    GermanTranslator german;
    QVERIFY(QCoreApplication::installTranslator(&german));
    // Translation may reorder the markers
    QCOMPARE(corebridge::toQString(t), u"3 nach Größe"_s);
    QCOMPARE(corebridge::toQString(OSC_TR("tst_corelib", "Size")), u"Größe"_s);
    // Unknown texts stay English
    QCOMPARE(corebridge::toQString(OSC_TR("other", "%1 before %2").arg("x").arg("y")), u"x before y"_s);
    QVERIFY(QCoreApplication::removeTranslator(&german));
    QCOMPARE(corebridge::toQString(t), u"Größe before 3"_s);
}

void TestCoreLib::ndefRoundTrip()
{
    namespace n = osc::ndef;
    // OpenSpool-like record: short, then long payload
    const n::Record shortRec{n::TnfMimeMedia, "application/json", "{\"a\":1}"};
    const n::Record longRec{n::TnfMimeMedia, "x/y", std::string(300, 'z')};
    const osc::Bytes one = n::encodeMessage({shortRec});
    QCOMPARE(osc::toHex(one.substr(0, 3)), std::string("D21007")); // MB ME SR, TNF 2
    const osc::Bytes two = n::encodeMessage({shortRec, longRec});
    QCOMPARE(std::uint8_t(two[0]), std::uint8_t(0x92)); // MB SR, not ME
    bool ok = false;
    const std::vector<n::Record> back = n::decodeMessage(two, &ok);
    QVERIFY(ok);
    QCOMPARE(back.size(), size_t(2));
    QCOMPARE(back[0].type, shortRec.type);
    QCOMPARE(back[0].payload, shortRec.payload);
    QCOMPARE(back[1].tnf, n::TnfMimeMedia);
    QCOMPARE(back[1].payload.size(), size_t(300));
    // Payload with zero bytes survives
    const n::Record binary{0x04, "t", std::string("\0\1\0", 3)};
    std::vector<n::Record> got = n::decodeMessage(n::encodeMessage({binary}), &ok);
    QVERIFY(ok);
    QCOMPARE(got.size(), size_t(1));
    QCOMPARE(got[0].payload, binary.payload);
    // ID field is skipped
    got = n::decodeMessage(hex("D901020161417878"), &ok);
    QVERIFY(ok);
    QCOMPARE(got.size(), size_t(1));
    QCOMPARE(got[0].payload, std::string("xx"));
    // Short record to 255 bytes, then 4-byte length
    const osc::Bytes s255 = n::encodeMessage({{n::TnfMimeMedia, "t", std::string(255, 'p')}});
    QCOMPARE(osc::toHex(s255.substr(0, 3)), std::string("D201FF"));
    const osc::Bytes l256 = n::encodeMessage({{n::TnfMimeMedia, "t", std::string(256, 'p')}});
    QCOMPARE(osc::toHex(l256.substr(0, 6)), std::string("C20100000100"));
    for (const osc::Bytes &m : {s255, l256}) {
        got = n::decodeMessage(m, &ok);
        QVERIFY(ok);
        QCOMPARE(got.size(), size_t(1));
        QCOMPARE(got[0].payload.size(), m == s255 ? size_t(255) : size_t(256));
    }
}

void TestCoreLib::ndefInvalid_data()
{
    QTest::addColumn<QByteArray>("message");
    QTest::newRow("empty") << QByteArray();
    QTest::newRow("chunked") << QByteArray::fromHex("F20100AA");
    QTest::newRow("header only") << QByteArray::fromHex("D1");
    QTest::newRow("payload too long") << QByteArray::fromHex("D1010574AA");
    QTest::newRow("long length cut") << QByteArray::fromHex("C1010000");
    QTest::newRow("no end record") << QByteArray::fromHex("91010074");
    QTest::newRow("bytes after end") << QByteArray::fromHex("D1010074FF");
    QTest::newRow("ID length missing") << QByteArray::fromHex("D90100");
}

void TestCoreLib::ndefInvalid()
{
    QFETCH(QByteArray, message);
    bool ok = true;
    QVERIFY(osc::ndef::decodeMessage(corebridge::toBytes(message), &ok).empty());
    QVERIFY(!ok);
}

void TestCoreLib::ndefTlv()
{
    for (const auto &[area, at] : {std::pair(osc::ndef::wrapTlv("AB"), size_t(2)),
                                   std::pair(osc::ndef::wrapTlv(osc::Bytes(300, 'x')), size_t(4)),
                                   std::pair(hex("0001030A0E4503024142FE"), size_t(8)),
                                   std::pair(hex("0305414243"), size_t(99))}) {
        bool there = false;
        size_t start = 99;
        osc::ndef::findTlvMessage(area, &there, &start);
        QCOMPARE(there, at != 99);
        QCOMPARE(start, at);
    }
    QCOMPARE(osc::toHex(osc::ndef::tlv("AB")), std::string("03024142"));
    QCOMPARE(osc::toHex(osc::ndef::tlv("")), std::string("0300"));
    QCOMPARE(osc::toHex(osc::ndef::tlv(osc::Bytes(254, 'x')).substr(0, 2)), std::string("03FE"));
    QCOMPARE(osc::toHex(osc::ndef::tlv(osc::Bytes(255, 'x')).substr(0, 4)), std::string("03FF00FF"));
    namespace n = osc::ndef;
    QCOMPARE(osc::toHex(n::wrapTlv("AB")), std::string("03024142FE"));
    // One length byte to 254, then FF, two
    QCOMPARE(osc::toHex(n::wrapTlv(osc::Bytes(254, 'q')).substr(0, 2)), std::string("03FE"));
    QCOMPARE(osc::toHex(n::wrapTlv(osc::Bytes(255, 'q')).substr(0, 4)), std::string("03FF00FF"));
    const osc::Bytes big(300, 'q');
    const osc::Bytes wrapped = n::wrapTlv(big);
    QCOMPARE(osc::toHex(wrapped.substr(0, 4)), std::string("03FF012C"));
    bool found = false;
    QCOMPARE(n::findTlvMessage(wrapped, &found), big);
    QVERIFY(found);
    // NULL and lock control TLVs before it
    QCOMPARE(n::findTlvMessage(hex("0001030A0E4503024142FE"), &found), std::string("AB"));
    QVERIFY(found);
    // Terminator first, cut length, cut value, none
    for (const char *area : {"FE0003024142", "03FF01", "030541", "0000", ""}) {
        found = true;
        QVERIFY2(n::findTlvMessage(hex(area), &found).empty(), area);
        QVERIFY2(!found, area);
    }
}

void TestCoreLib::ntagSignature()
{
    namespace s = osc::ntagsig;
    // Proxmark3 tools/recover_pk.py @4f771a39
    const osc::Bytes uid = hex("04E10CDA993C80");
    const osc::Bytes sig = hex("8B76052EE42F5567BEB53238B3E3F9950707C0DCC956B5C5EFCFDB709B2D82B3");
    QVERIFY(s::verify(uid, sig));
    QVERIFY(!s::verify(hex("04E10CDA993C81"), sig));
    QVERIFY(!s::verify(uid, sig, s::Key::Icode));
    QVERIFY(!s::verify(uid, sig.substr(0, 31)));
    QVERIFY(!s::verify(osc::Bytes(), sig));
    QVERIFY(!s::verify(uid, osc::Bytes(32, '\0')));
    const osc::Bytes icodeUid = hex("1F62C26F080104E0");
    const osc::Bytes icodeSig = hex("9F47BF33D9ED62A62AFEF5685BC4006CFB290C344EAD5C5B49BF976804A9EE62");
    QVERIFY(s::verify(icodeUid, icodeSig, s::Key::Icode));
    QVERIFY(!s::verify(icodeUid, icodeSig));
    QCOMPARE(s::origin(uid, sig, true), s::Origin::Nxp);
    QCOMPARE(s::origin(uid, osc::Bytes(), true), s::Origin::Other);
    QCOMPARE(s::origin(uid, sig, false), s::Origin::Unknown);
}

void TestCoreLib::ecdsaP256()
{
    namespace e = osc::ecdsa;
    // RFC 6979, A.2.5 with SHA-256
    const osc::Bytes key = hex("60FED4BA255A9D31C961EB74C6356D68C049B8923B61FA6CE669622E60F29FB6"
                               "7903FE1008B8BC99A41AE9E95628BC64F2F1B20C2D7E9F5177A3C294D4462299");
    const osc::Bytes sample = hex("EFD48B2AACB6A8FD1140DD9CD45E81D69D2C877B56AAF991C34D0EA84EAF3716"
                                  "F7CB1C942D657C41D436C7A1B6E29F65F3E900DBB9AFF4064DC4AB2F843ACDA8");
    const osc::Bytes test = hex("F1ABB023518351CD71D881567B1EA663ED3EFCF6C5132B354F28D3B0B7D38367"
                                "019F4113742A2B14BD25926B49C649155F267E60D3814B4C0CC84250E46F0083");
    const auto verify = [&key](const char *text, const osc::Bytes &sig) {
        return e::verify(e::Curve::P256, key, osc::sha256(text), sig);
    };
    QVERIFY(verify("sample", sample));
    QVERIFY(verify("test", test));
    QVERIFY(!verify("test", sample));
    for (size_t i = 0; i < sample.size(); i += 9) {
        osc::Bytes bad = sample;
        bad[i] = char(bad[i] ^ 1);
        QVERIFY(!verify("sample", bad));
    }
    QVERIFY(!verify("sample", sample.substr(1)));
    QVERIFY(!verify("sample", osc::Bytes(64, '\0')));
    QVERIFY(!verify("sample", osc::Bytes(64, '\xFF')));
    // Key not on the curve
    osc::Bytes off = key;
    off[63] = char(off[63] ^ 1);
    QVERIFY(!e::verify(e::Curve::P256, off, osc::sha256("sample"), sample));
    QVERIFY(!e::verify(e::Curve::P256, {}, osc::sha256("sample"), sample));
}

void TestCoreLib::sha256Vectors()
{
    // Against Qt, all lengths around the block size
    std::string text;
    for (int n = 0; n < 200; ++n) {
        const QByteArray expected = QCryptographicHash::hash(QByteArray::fromStdString(text), QCryptographicHash::Sha256);
        QCOMPARE(osc::sha256(text), expected.toStdString());
        osc::Sha256 pieces;
        pieces.add(std::string_view(text).substr(0, size_t(n) / 3));
        pieces.add(std::string_view(text).substr(size_t(n) / 3));
        QCOMPARE(pieces.result(), expected.toStdString());
        text += char(n * 7);
    }
}

namespace {

// TigerTag-RFID-Guide @46b1c641, README section 4.3, resin
osc::Bytes tigerResin()
{
    osc::Bytes b = hex("5BF59264FFFFFFFF20CA4300AD05FFFFFFA500800001F4300014001E3C1E19052F7A0A5C"
                       "000000110000000000000000") + "Castable 500ml";
    b.resize(76, '\0');
    b += hex("0001F400");
    b.resize(osc::tiger::TagBytes, '\0');
    return b;
}

osc::tiger::Data tigerFilament()
{
    osc::tiger::Data d;
    d.kind = osc::tiger::Kind::Standard;
    d.material = 38219;
    d.aspect1 = 104;
    d.diameter = osc::tiger::Diameter175;
    d.brand = 65535;
    d.color = {0x12, 0x34, 0x56};
    d.measure = d.available = 1000;
    d.nozzleMin = 200;
    d.nozzleMax = 230;
    d.bedMin = 50;
    d.bedMax = 60;
    d.dryTemp = 50;
    d.dryTime = 6;
    d.timestamp = 0x2F7A0A5C;
    d.message = "Test";
    return d;
}

} // namespace

void TestCoreLib::tigerFields()
{
    namespace g = osc::tiger;
    const g::Data d = g::parse(tigerResin());
    QVERIFY(d.kind == g::Kind::Standard);
    QCOMPARE(d.product, g::NoProduct);
    QCOMPARE(int(d.material), 0x20CA);
    QCOMPARE(int(d.aspect1), 67);
    QCOMPARE(int(d.type), int(g::TypeResin));
    QCOMPARE(int(d.diameter), 5);
    QCOMPARE(int(d.brand), 65535);
    QVERIFY(d.color == (g::Rgb{0xFF, 0xA5, 0x00}));
    QCOMPARE(int(d.alpha), 0x80);
    QCOMPARE(d.measure, 500u);
    QCOMPARE(int(d.unit), 48);
    QCOMPARE(g::grams(d), 0u); // millilitres
    QCOMPARE(int(d.nozzleMin), 20);
    QCOMPARE(int(d.nozzleMax), 30);
    QCOMPARE(int(d.dryTemp), 60);
    QCOMPARE(int(d.dryTime), 30);
    QCOMPARE(int(d.bedMin), 25);
    QCOMPARE(int(d.bedMax), 5);
    QCOMPARE(d.timestamp, 0x2F7A0A5Cu);
    QCOMPARE(int(d.tagIndex), 0x11);
    QCOMPARE(d.message, std::string("Castable 500ml"));
    QCOMPARE(d.available, 500u);
    QCOMPARE(g::build(d), tigerResin());
    // Every field survives
    g::Data f = tigerFilament();
    f.kind = g::Kind::Plus;
    f.product = 0xFEDCBA98;
    f.aspect2 = 24;
    f.color2 = {1, 2, 3};
    f.color3 = {4, 5, 6};
    f.td = 1000;
    f.alpha = 7;
    f.measure = 0xFFFFFF;
    f.available = 0xABCDEF;
    f.nozzleMax = 0x1234;
    const osc::Bytes b = g::build(f);
    QCOMPARE(b.size(), g::TagBytes);
    QCOMPARE(osc::toHex(b.substr(0, 8)), std::string("BC0FCB97FEDCBA98"));
    QVERIFY(g::parse(b) == f);
    QCOMPARE(b.substr(g::FieldBytes), osc::Bytes(64, '\0'));
    // Without a catalog product the number is fixed
    f.kind = g::Kind::Standard;
    QCOMPARE(g::parse(g::build(f)).product, g::NoProduct);
    f.unit = g::UnitKilogram;
    f.measure = 2;
    QCOMPARE(g::grams(f), 2000u);
    f.measure = 16777;
    QCOMPARE(g::grams(f), 16777000u);
    f.measure = 4294968; // 704 g in 32 bits
    QCOMPARE(g::grams(f), 0u);
    f.unit = 10; // mg
    f.measure = 750000;
    QCOMPARE(g::grams(f), 750u);
}

void TestCoreLib::tigerInvalid()
{
    namespace g = osc::tiger;
    osc::Bytes b = tigerResin();
    QVERIFY(g::parse(b.substr(0, g::FieldBytes)).kind == g::Kind::Standard);
    QVERIFY(g::parse(b.substr(0, g::FieldBytes - 1)).kind == g::Kind::None);
    QVERIFY(g::parse({}).kind == g::Kind::None);
    QVERIFY(g::parse(osc::Bytes(144, '\0')).kind == g::Kind::None);
    b.replace(0, 4, hex("6C41A2E1"));
    QVERIFY(g::parse(b).kind == g::Kind::Init);
    b[3] = char(b[3] ^ 1);
    QVERIFY(g::parse(b).kind == g::Kind::None);
    // Message without a terminator, cut at whole characters
    b = tigerResin();
    b.replace(48, 28, std::string(28, 'x'));
    QCOMPARE(g::parse(b).message, std::string(28, 'x'));
    QCOMPARE(g::fitMessage(std::string(40, 'x')).size(), size_t(28));
    QCOMPARE(g::fitMessage(std::string(27, 'x') + "\xC3\xA4").size(), size_t(27));
    QCOMPARE(g::fitMessage(std::string(26, 'x') + "\xC3\xA4").size(), size_t(28));
    QCOMPARE(g::fitMessage(std::string(25, 'x') + "\xF0\x9F\x98\x80").size(), size_t(25));
    QCOMPARE(g::fitMessage({}), std::string());
}

void TestCoreLib::tigerSignature()
{
    namespace g = osc::tiger;
    // Own key pair, made for this test
    const osc::Bytes key = hex("AC91263E1617584EBCAC41CDE3DCE933F45301CE39FCA5572AFCCBADFA27D2D7"
                               "89B554F9BC6A826D30D962482879543C71C5E4DE2D26D9B6E397C83B7BD7F30F");
    const osc::Bytes uid = hex("04B1C2D3E4F506");
    g::Data d = tigerFilament();
    d.kind = g::Kind::Plus;
    d.product = 123456789;
    osc::Bytes b = g::build(d);
    QVERIFY(g::signature(uid, b) == g::Signature::None);
    b.replace(g::FieldBytes, 64, hex("485893E3F8EB76BB223C33B2640BA33B597BFF43AB67D36101D9B1C1A9184E5B"
                               "A2EEB9B230B924BDCBB48377D3F8D30A541DEE9082E69B21B95D0B3B27868BBF"));
    QVERIFY(g::signature(uid, b, key) == g::Signature::Valid);
    QVERIFY(g::signature(uid, b) == g::Signature::Invalid); // not TigerTag's key
    g::setSignatureKey(key);
    const bool replaced = g::signature(uid, b) == g::Signature::Valid;
    g::setSignatureKey({});
    QVERIFY(replaced);
    QVERIFY(g::signature(uid, b) == g::Signature::Invalid);
    QVERIFY(g::signature(hex("04B1C2D3E4F507"), b, key) == g::Signature::Invalid);
    osc::Bytes other = b;
    other[7] = char(other[7] ^ 1);
    QVERIFY(g::signature(uid, other, key) == g::Signature::Invalid);
    QVERIFY(g::signature(uid.substr(0, 4), b, key) == g::Signature::None);
    QVERIFY(g::signature(uid, b.substr(0, 143), key) == g::Signature::None);
}

namespace {

osc::taganalysis::Report tigerReport(const osc::Bytes &data)
{
    osc::taganalysis::Report r;
    r.identity.uid = "04B1C2D3E4F506";
    r.identity.type = "ULTRALIGHT_NTAG";
    r.identity.getver = "0004040201000F03";
    r.family = osc::taganalysis::Family::Ntag;
    r.ntag.uid = r.identity.uid;
    r.ntag.type = "NTAG213";
    r.ntag.pages = 45;
    r.ntag.cc = hex("E1101200");
    r.ntag.lock = osc::Bytes(5, '\0');
    r.ntag.auth0 = 0xFF;
    r.ntag.data = data;
    osc::taganalysis::evaluate(&r, {}, nullptr);
    return r;
}

} // namespace

void TestCoreLib::tigerContent()
{
    using osc::taganalysis::Content;
    namespace g = osc::tiger;
    osc::taganalysis::Report r = tigerReport(tigerResin());
    QVERIFY(r.content == Content::TigerTag);
    QVERIFY(r.contentDetail.isEmpty());
    QCOMPARE(r.tiger.message, std::string("Castable 500ml"));
    // Another tag's signature is no reason to refuse
    osc::Bytes b = tigerResin();
    b[100] = 1;
    r = tigerReport(b);
    QVERIFY(r.tigerSignature == g::Signature::Invalid);
    QCOMPARE(r.contentDetail.render(), std::string("signature of another tag"));
    // Unknown number: no TigerTag
    b[0] = 0x5A;
    QVERIFY(tigerReport(b).content != Content::TigerTag);
    // Later evaluations forget the old tag
    osc::taganalysis::Report again = r;
    again.ntag.data = osc::Bytes(144, '\0');
    osc::taganalysis::evaluate(&again, {}, nullptr);
    QVERIFY(again.content == Content::Empty);
    QVERIFY(again.tiger.kind == g::Kind::None && again.tigerSignature == g::Signature::None);
}

void TestCoreLib::tigerWriteCheck()
{
    using osc::taganalysis::Family;
    const auto check = [](const osc::taganalysis::Report &r) {
        std::vector<std::string> out;
        for (const osc::Text &text : osc::writecheck::tigerTag(r))
            out.push_back(text.render());
        return out;
    };
    osc::taganalysis::Report r = tigerReport(osc::Bytes(144, '\0'));
    QCOMPARE(check(r), list({}));
    r.ntag.cc = hex("00000000"); // not needed for raw data
    QCOMPARE(check(r), list({}));
    r.ntag.cc = hex("E110120F");
    QCOMPARE(check(r), list({"The tag is locked for good."}));
    r.ntag.cc = hex("E1101200");
    r.ntag.lock[0] = 1;
    QCOMPARE(check(r), list({"The tag is locked for good."}));
    r.ntag.lock[0] = 0;
    r.ntag.auth0 = 4;
    r.ntagPassword = hex("010203040506");
    QCOMPARE(check(r), list({"TigerTag works without a password only. Reset the tag first."}));
    // A reset would refuse, too
    r.identity.getver = hex("0004040201000F03");
    r.ntagPassword.clear();
    QCOMPARE(check(r), list({"A password protects the tag, and OmniSpool does not know it."}));
    QVERIFY(!osc::gate::decide("TigerTag", r, osc::writecheck::tigerTag(r)).reset.possible());
    r.ntagPassword = hex("010203040506");
    QVERIFY(osc::gate::decide("TigerTag", r, osc::writecheck::tigerTag(r)).reset.possible());
    r.ntag.access = 0x40;
    QCOMPARE(check(r), list({"The protection of this tag can never be changed again."}));
    QVERIFY(!osc::gate::decide("TigerTag", r, osc::writecheck::tigerTag(r)).reset.possible());
    r.ntag = {};
    QCOMPARE(check(r), list({"The tag could not be read, not even with the saved passwords."}));
    for (const Family f : {Family::Classic, Family::Type5, Family::Other}) {
        r = tigerReport(osc::Bytes(144, '\0'));
        r.family = f;
        QCOMPARE(check(r), list({"TigerTag needs an NTAG213, NTAG215 or NTAG216."}));
    }
    QCOMPARE(check({}), list({"No tag identified."}));
}

void TestCoreLib::tigerWriteFlow()
{
    using Next = osc::FlowNext::Kind;
    using osc::tigertag::WriteFlow;
    osc::Text error;
    WriteFlow f;
    QVERIFY(f.cleared().kind == Next::Failed); // not started
    // Empty and TigerTag content: no question
    for (const osc::Bytes &content : {osc::Bytes(144, '\0'), tigerResin()}) {
        QVERIFY(f.start(tigerFilament(), &error));
        QVERIFY(f.check(tigerReport(content)).empty());
        const osc::FlowNext n = f.cleared();
        QVERIFY(n.kind == Next::Send);
        QCOMPARE(osc::stringAt(n.command, "cmd"), std::string("ntagwrite"));
        QCOMPARE(osc::stringAt(n.command, "uid"), std::string("04B1C2D3E4F506"));
        QCOMPARE(osc::jsonValue(n.command, "page").text, std::string("4"));
        QCOMPARE(osc::stringAt(n.command, "data"), osc::toHex(osc::tiger::build(tigerFilament())));
        QVERIFY(f.cleared().kind == Next::Failed); // only once
        QVERIFY(f.reply(reply(R"({"status":"ok"})")).kind == Next::Finished);
        QVERIFY(!f.result().signatureLost);
        QVERIFY(f.reply(reply(R"({"status":"ok"})")).kind == Next::Failed);
    }
    // Other data: ask first
    const osc::Bytes other = hex("0312D1010E5402656E68656C6C6F20776F726C64FE") + osc::Bytes(123, '\0');
    f.start(tigerFilament(), &error);
    f.check(tigerReport(other));
    osc::FlowNext n = f.cleared();
    QVERIFY(n.kind == Next::Ask);
    QCOMPARE(n.question.id, std::string("tigertag-overwrite"));
    n = f.answered(false);
    QVERIFY(n.kind == Next::Failed);
    QCOMPARE(n.code, std::string("declined"));
    f.start(tigerFilament(), &error);
    f.check(tigerReport(other));
    f.cleared();
    QVERIFY(f.answered(true).kind == Next::Send);
    n = f.reply(reply(R"({"status":"error","code":"write_failed","message":"x"})"));
    QVERIFY(n.kind == Next::Failed && n.readerError);
    QCOMPARE(n.code, std::string("write_failed"));
    // Certified: asked with a tick; a reset warns
    osc::taganalysis::Report certified = tigerReport(tigerResin());
    certified.tigerSignature = osc::tiger::Signature::Valid;
    f.start(tigerFilament(), &error);
    f.check(certified);
    n = f.cleared();
    QVERIFY(n.kind == Next::Ask);
    QCOMPARE(n.question.id, std::string("tigertag-signed"));
    QVERIFY(!n.question.checkText.isEmpty());
    QVERIFY(f.answered(true).kind == Next::Send);
    QVERIFY(f.result().signatureLost);
    n = f.noAnswer();
    QCOMPARE(n.code, std::string("no_answer"));
    QCOMPARE(n.message.render(), std::string("The reader did not answer."));
    QVERIFY(osc::tagreset::plan(certified).strongConfirm);
    QVERIFY(!osc::tagreset::plan(tigerReport(tigerResin())).strongConfirm);
    // Refused tag: nothing can be sent
    f.start(tigerFilament(), &error);
    osc::taganalysis::Report locked = tigerReport(tigerResin());
    locked.ntag.lock[0] = 1;
    QVERIFY(!f.check(locked).empty());
    QVERIFY(f.cleared().kind == Next::Failed);
    QVERIFY(f.answered(true).kind == Next::Failed);
    // Values that make no TigerTag
    const auto refused = [&](auto change) {
        osc::tiger::Data d = tigerFilament();
        change(&d);
        error = {};
        return !f.start(d, &error) && !error.isEmpty() && f.cleared().kind == Next::Failed;
    };
    using osc::tiger::Data;
    using osc::tiger::Kind;
    QVERIFY(refused([](Data *d) { d->kind = Kind::None; }));
    QVERIFY(refused([](Data *d) { d->kind = Kind::Init; }));
    QVERIFY(refused([](Data *d) { d->kind = Kind::Plus; }));
    QVERIFY(refused([](Data *d) { d->kind = Kind::Plus; d->product = 0; }));
    QVERIFY(refused([](Data *d) { d->type = osc::tiger::TypeResin; }));
    QVERIFY(refused([](Data *d) { d->material = 0; }));
    QVERIFY(refused([](Data *d) { d->diameter = 0; }));
    QVERIFY(refused([](Data *d) { d->nozzleMin = 231; }));
    QVERIFY(refused([](Data *d) { d->bedMin = 61; d->bedMax = 60; }));
    QVERIFY(!refused([](Data *d) { d->nozzleMax = d->bedMax = 0; })); // as in the source
    QVERIFY(refused([](Data *d) { d->bedMin = 61; }));
    QVERIFY(refused([](Data *d) { d->measure = 0x1000000; }));
    QVERIFY(refused([](Data *d) { d->available = 0x1000000; }));
    QVERIFY(refused([](Data *d) { d->td = 9; }));
    QVERIFY(refused([](Data *d) { d->td = 1001; }));
}

void TestCoreLib::textNested()
{
    GermanTranslator german;
    QCoreApplication::installTranslator(&german);
    const auto remove = qScopeGuard([&german] { QCoreApplication::removeTranslator(&german); });
    const osc::Text t = OSC_TR("tst_corelib", "%1 before %2").arg(OSC_TR("tst_corelib", "Size")).arg("x");
    QCOMPARE(t.render(), std::string("Size before x"));
    QCOMPARE(corebridge::toQString(t), u"x nach Größe"_s);
    QCOMPARE(t.args(), list({"Size", "x"}));
    // Nested one keeps its own arguments
    const osc::Text n = OSC_TR("tst_corelib", "%1 before %2").arg("a").arg(OSC_TR("tst_corelib", "%1 before %2").arg(1).arg(2));
    QCOMPARE(n.render(), std::string("a before 1 before 2"));
    QCOMPARE(corebridge::toQString(n), u"2 nach 1 nach a"_s);
    // Empty nested text
    QCOMPARE(OSC_TR("tst_corelib", "[%1]").arg(osc::Text()).render(), std::string("[]"));
    // Nested text keeps its own context
    const osc::Text other = OSC_TR("tst_corelib", "%1 before %2").arg(OSC_TR("tst_corelib_other", "Size")).arg("x");
    QCOMPARE(corebridge::toQString(other), u"x nach Size"_s);
    // Nested into itself: a copy of before
    osc::Text self = OSC_TR("tst_corelib", "%1 before %2").arg("a");
    self.arg(self);
    QCOMPARE(self.render(), std::string("a before a before %2"));
    // Markers inside arguments stay literal
    QCOMPARE(OSC_TR("tst_corelib", "%1 before %2").arg("%2").arg("b").render(), std::string("%2 before b"));
}

void TestCoreLib::replyLists()
{
    const auto read = [](const char *json) {
        return corebridge::toReply(QJsonDocument::fromJson(QByteArray(json)).object());
    };
    // Entries that are no tag are skipped
    osc::Reply r = read(R"({"status":"ok","tags":[{"uid":"A"},5,null,[],{"uid":"B"}]})");
    QCOMPARE(r.tags.size(), size_t(2));
    QCOMPARE(osc::stringAt(r.tags[1], "uid"), std::string("B"));
    QVERIFY(!r.hasMagic);
    QVERIFY(read(R"({"tags":"x"})").tags.empty());
    r = read(R"({"magic":[]})");
    QVERIFY(r.hasMagic && r.magic.empty());
    r = read(R"({"magic":["gen2",5],"blocks":["00",7]})");
    QCOMPARE(r.magic, std::vector<std::string>{"gen2"});
    QCOMPARE(r.blocks, (std::vector<std::string>{"00", ""}));
    QVERIFY(!read(R"({"magic":"gen2"})").hasMagic);
    // Values keep their kind
    r = read(R"({"a":5,"b":true,"c":null,"d":"x","e":[1]})");
    QCOMPARE(osc::intAt(r.message, "a"), 5);
    QVERIFY(osc::jsonValue(r.message, "b").kind == osc::JsonValue::Kind::Bool);
    QVERIFY(osc::jsonValue(r.message, "c").kind == osc::JsonValue::Kind::Other);
    QCOMPARE(osc::stringAt(r.message, "d"), std::string("x"));
    // Back to Qt, with the splitter's text
    r = read(R"({"status":"error","tags":[{"uid":"A"}],"magic":["gen2"],"blocks":["00"]})");
    const QJsonObject back = corebridge::toQJsonObject(r, osc::Text("", "why"));
    QCOMPARE(QJsonDocument(back).toJson(QJsonDocument::Compact),
             QByteArray(R"({"blocks":["00"],"magic":["gen2"],"message":"why","status":"error","tags":[{"uid":"A"}]})"));
    osc::JsonObject members = object(R"({"a":1,"b":2})");
    osc::jsonRemove(&members, "a");
    osc::jsonRemove(&members, "x");
    QCOMPARE(osc::compactJson(members), std::string(R"({"b":2})"));
    members.clear();
    osc::jsonRemove(&members, "a");
    QVERIFY(members.empty());
}

void TestCoreLib::typedUid()
{
    for (const auto &[text, uid] : {std::pair("1db8fa93", "1DB8FA93"), std::pair("04-A1-B2-C3", "04A1B2C3"),
                                    std::pair("0x04a1b2c3", "04A1B2C3"), std::pair("4d:d3:64:f4", "4DD364F4"),
                                    std::pair("04A1B2C3D4E5F6", "04A1B2C3D4E5F6"), std::pair("E00401 0011223344", "E004010011223344"),
                                    std::pair("00112233445566778899", "00112233445566778899")}) {
        QCOMPARE(osc::tagid::typedUid(text), std::string(uid));
        QVERIFY(osc::tagid::isUid(uid));
    }
    // Odd, no hex, or 1/3/5/6/9/11 bytes
    for (const char *bad : {"", "AB", "ABC", "XYZ1", "1DB8FA", "1DB8FA9300", "1DB8FA930011", "001122334455667788",
                            "0011223344556677889900", "00112233445566778899AABBCCDDEEFF00", "1DB8FA9X"}) {
        QVERIFY2(osc::tagid::typedUid(bad).empty(), bad);
        QVERIFY2(!osc::tagid::isUid(bad), bad);
    }
    QVERIFY(!osc::tagid::isUid("04-A1-B2-C3"));
    QCOMPARE(osc::tagid::invalidUidText().render(), std::string("Invalid UID: enter 8, 14, 16 or 20 hex digits."));
}

void TestCoreLib::sectorReasons()
{
    osc::taganalysis::SectorReasons reasons;
    QVERIFY(reasons.empty());
    QVERIFY(reasons.list().empty());
    for (int sector : {5, 6, 0}) // the clone adds sector 0 last
        reasons.add(sector, osc::Text("", "a"));
    reasons.add(3, osc::Text("", "b"));
    QVERIFY(!reasons.empty());
    const std::vector<osc::Text> list = reasons.list();
    QCOMPARE(list.size(), size_t(2));
    QCOMPARE(list[0].render(), std::string("Sectors 0, 5\xE2\x80\x93" "6: a"));
    QCOMPARE(list[1].render(), std::string("Sector 3: b"));
}

void TestCoreLib::byteHelpers()
{
    QCOMPARE(osc::slice("abc", 1), osc::Bytes("bc"));
    QCOMPARE(osc::slice("abc", 1, 1), osc::Bytes("b"));
    QCOMPARE(osc::slice("abc", 3), osc::Bytes());
    QCOMPARE(osc::slice("abc", 9), osc::Bytes());
    QCOMPARE(osc::slice("", 0), osc::Bytes());
    QVERIFY(osc::equalNoCase("04a1", "04A1"));
    QVERIFY(osc::equalNoCase("", ""));
    QVERIFY(!osc::equalNoCase("04A1", "04A2"));
    QVERIFY(!osc::equalNoCase("04A1", "04A1B2"));
    QVERIFY(!osc::equalNoCase("04A1B2", "04A1"));
    QVERIFY(!osc::equalNoCase("\xC3\x84", "\xC3\xA4")); // ASCII only
}

// The reader refuses itself: same rules in both
void TestCoreLib::sketchTables()
{
    namespace m = osc::mfc;
    const std::tuple<int, const char *, int, int> types[] = {
        {0x09, "MIFARE_MINI", 20, 5}, {0x08, "MIFARE_1K", 64, 16}, {0x18, "MIFARE_4K", 256, 40}};
    for (const auto &[sak, type, blocks, sectors] : types) {
        sketch::g_tag.sak = sketch::byte(sak);
        osc::tagid::Identity identity;
        identity.type = type;
        QCOMPARE(identity.classicBlocks(), blocks);
        QCOMPARE(sketch::mfcBlockCount(), blocks);
        QCOMPARE(m::sectorCount(blocks), sectors);
        QCOMPARE(int(sketch::sectorCount()), sectors);
    }
    for (int block = 0; block < 256; ++block) {
        QCOMPARE(int(sketch::sectorOf(sketch::byte(block))), m::sectorOf(block));
        QCOMPARE(sketch::isTrailer(block), m::isTrailer(block));
    }
    for (int i = 0; i < 4096; ++i) {
        const osc::Bytes good = m::accessBytes({std::uint8_t(i & 7), std::uint8_t(i >> 3 & 7),
                                               std::uint8_t(i >> 6 & 7), std::uint8_t(i >> 9)});
        for (int bit = -1; bit < 24; ++bit) {
            osc::Bytes access = good;
            if (bit >= 0)
                access[size_t(bit / 8)] = char(access[size_t(bit / 8)] ^ (1 << (bit % 8)));
            const osc::Bytes trailer = osc::Bytes(6, '\0') + access.substr(0, 3) + osc::Bytes(7, '\0');
            QCOMPARE(m::accessBytesValid(access.substr(0, 3)), bit < 0);
            QCOMPARE(sketch::accessBitsValid(reinterpret_cast<const sketch::byte *>(trailer.data())), bit < 0);
        }
    }
    for (int storage = 0; storage < 256; ++storage) {
        osc::tagid::Identity identity;
        identity.getver = hex("0004040201000003");
        identity.getver[6] = char(storage);
        std::string expected;
        for (const sketch::NtagModel &model : sketch::NTAG_MODELS) {
            if (model.storage == storage)
                expected = model.name;
        }
        QCOMPARE(identity.ntagModel(), expected);
    }
    for (const sketch::NtagModel &model : sketch::NTAG_MODELS) {
        QCOMPARE(int(model.dynLock), model.lastUser + 1);
        QCOMPARE(int(model.cfg0), model.dynLock + 1);
        const osc::Bytes cc = osc::ntag::defaultCc(model.name);
        QCOMPARE(cc.size(), size_t(4));
        QVERIFY((model.lastUser - 3) * 4 >= 8 * std::uint8_t(cc[2]));
    }
}

void TestCoreLib::mfcAccess()
{
    namespace m = osc::mfc;
    QCOMPARE(osc::toHex(m::accessBytes({0, 0, 0, 1})), std::string("FF0780")); // transport
    QCOMPARE(osc::toHex(m::accessBytes({2, 2, 2, 6})), std::string("078F0F")); // locked
    m::Conditions c{};
    QVERIFY(m::decodeAccess(hex("787788"), &c));
    QCOMPARE(c, (m::Conditions{4, 4, 4, 3}));
    for (const char *bad : {"FF0781", "FF07", "FF078000", ""})
        QVERIFY2(!m::decodeAccess(hex(bad), &c), bad);
    QVERIFY(m::writableWithKeyA(hex("FF0780")));
    QVERIFY(!m::writableWithKeyA(hex("787788")));
    QVERIFY(m::writableWithKeyB(hex("787788")));
    QVERIFY(!m::writableWithKeyB(hex("078F0F")));
    for (int condition = 0; condition < 9; ++condition) {
        const bool keyB = condition == 0 || condition == 3 || condition == 4 || condition == 6;
        QCOMPARE(m::dataWritable(std::uint8_t(condition), false), condition == 0);
        QCOMPARE(m::dataWritable(std::uint8_t(condition), true), keyB);
    }
    QCOMPARE(osc::toHex(m::transportAccess()), std::string("FF0780"));
    QCOMPARE(osc::toHex(m::transportTrailer(m::transportKey(), m::transportKey())),
             std::string("FFFFFFFFFFFFFF078069FFFFFFFFFFFF"));
    QVERIFY(m::trailerRights(3, true).any());
    QVERIFY(!m::trailerRights(6, true).any());
    QVERIFY(m::keyBReadable(1));
    QVERIFY(!m::keyBReadable(3));
    QCOMPARE(m::dataAccessText(0).render(), std::string("read A|B, write A|B (transport)"));
    QVERIFY(m::dataAccessText(8).isEmpty());
    QCOMPARE(m::trailerAccessText(7).render(), m::trailerAccessText(6).render());
    // 4K: big sectors from block 128
    QCOMPARE(m::sectorOf(128), 32);
    QCOMPARE(m::trailerBlock(32), 143);
    QVERIFY(m::isTrailer(143));
    QVERIFY(!m::isTrailer(142));
    QCOMPARE(m::sectorCount(256), 40);
    QVERIFY(m::block0Valid(hex("1B4EF15DF90804006263646566676869")));
    QVERIFY(!m::block0Valid(hex("1B4EF15DF80804006263646566676869"))); // BCC
    QVERIFY(!m::block0Valid(hex("1B4EF15DF9")));
    QVERIFY(!m::block0Valid(hex("1B4EF15DF92804006263646566676869"))); // SAK 28
    for (const char *sak : {"08", "88", "09", "18"}) // eight bytes are enough
        QVERIFY2(m::block0TypeValid(hex((std::string("0000000000") + sak + "0400").c_str())), sak);
    for (const char *bad : {"0000000000000400", "0000000000200400", "0000000000280400", "0000000000380400",
                            "0000000000084400", "00000000000804", ""})
        QVERIFY2(!m::block0TypeValid(hex(bad)), bad);
}

void TestCoreLib::mfcLayoutAndMad()
{
    namespace m = osc::mfc;
    const m::Layout l1k = m::ndefLayout(64);
    QCOMPARE(l1k.sectors.size(), size_t(15));
    QCOMPARE(l1k.capacity, 15 * 48);
    const m::Layout l4k = m::ndefLayout(256);
    QCOMPARE(l4k.sectors.size(), size_t(38)); // no 0, no 16
    QVERIFY(!m::ndefLayout(20).isValid());
    // MAD of a planned 1K tag parses back
    osc::Text error;
    const std::vector<m::Write> writes = m::planNdef(64, "hello", m::Protection::None, {}, &error);
    QVERIFY(error.isEmpty());
    QCOMPARE(writes.back().block, 1);
    const m::Mad mad = m::parseMad(writes.back().data.substr(0, 32));
    QVERIFY(mad.ok);
    QCOMPARE(mad.ndefSectors.size(), size_t(15));
    QVERIFY(!mad.otherApplications);
    // Broken MAD: length, checksum
    QCOMPARE(m::parseMad(osc::Bytes(31, '\0')).error.render(), std::string("MAD: unexpected length."));
    osc::Bytes broken = writes.back().data.substr(0, 32);
    broken[0] = char(broken[0] ^ 1);
    QCOMPARE(m::parseMad(broken).error.render(), std::string("MAD: checksum wrong."));
    // Data area skips trailers
    QCOMPARE(m::dataArea(osc::Bytes(64, 'd'), 4).size(), size_t(48));
}

void TestCoreLib::mfcPlanErrors()
{
    namespace m = osc::mfc;
    osc::Text error;
    QVERIFY(m::planNdef(20, "x", m::Protection::None, {}, &error).empty());
    QCOMPARE(error.render(), std::string("NDEF needs a MIFARE Classic 1K or 4K tag."));
    QVERIFY(m::planNdef(64, "x", m::Protection::Password, "12345", &error).empty());
    QCOMPARE(error.render(), std::string("Key B must have 6 bytes."));
    QVERIFY(m::planNdef(64, std::string(800, 'x'), m::Protection::None, {}, &error).empty());
    QCOMPARE(error.render(), std::string("The data does not fit on the MIFARE Classic tag: 804 bytes needed, 720 available."));
    // Fits exactly: no terminator
    QCOMPARE(m::tlv(std::string(716, 'x'), 720, nullptr).size(), size_t(720));
    QCOMPARE(m::tlv(std::string(715, 'x'), 720, nullptr).size(), size_t(720));
    QVERIFY(m::tlv(std::string(717, 'x'), 720, nullptr).empty());
    QVERIFY(m::planTrailers(64, m::Protection::Password, "123").empty());
    QCOMPARE(m::planTrailers(256, m::Protection::Lock, {}).size(), size_t(40));
}

void TestCoreLib::ntagPlan()
{
    osc::ntag::TagInfo bits;
    for (const auto &[access, locked, limited] : {std::tuple(0x40, true, false), std::tuple(0x07, false, true),
                                                  std::tuple(0x80, false, false), std::tuple(0, false, false)}) {
        bits.access = access;
        QCOMPARE(bits.configLocked(), locked);
        QCOMPARE(bits.limitsPasswords(), limited);
    }
    namespace n = osc::ntag;
    n::TagInfo tag{"04A1B2C3D4E5F6", "NTAG215", 135, hex("E1103E00"), osc::Bytes(5, '\0'), 255, 0, osc::Bytes(496, '\0')};
    QVERIFY(tag.isValid());
    QCOMPARE(tag.ndefCapacity(), 496);
    n::WritePlan plan = n::planWrite(tag, "abc");
    QVERIFY(plan.error.isEmpty());
    QCOMPARE(plan.startPage, 4);
    QCOMPARE(plan.bytes.size() % 4, size_t(0));
    QCOMPARE(n::describe(tag).render(), std::string("NTAG215, UID 04A1B2C3D4E5F6, NDEF memory 496 bytes, protection: none"));
    tag.auth0 = 4;
    tag.access = 0x80;
    QCOMPARE(n::describe(tag).render(), std::string("NTAG215, UID 04A1B2C3D4E5F6, NDEF memory 496 bytes, protection: password for reading and writing (from page 4)"));
    // Too big, locked, unformatted, broken
    plan = n::planWrite(tag, std::string(600, 'x'));
    QCOMPARE(plan.error.render(), std::string("The data does not fit on the NTAG215: 605 bytes needed, 496 available."));
    QVERIFY(plan.bytes.empty());
    tag.lock = hex("0000000001");
    QCOMPARE(n::planWrite(tag, "x").error.render(), std::string("The tag is locked (read-only) and cannot be written."));
    tag.lock = osc::Bytes(5, '\0');
    tag.cc = osc::Bytes(4, '\0');
    plan = n::planWrite(tag, "x");
    QCOMPARE(plan.startPage, 3);
    QCOMPARE(osc::toHex(plan.bytes.substr(0, 4)), std::string("E1103E00"));
    plan = n::planArea(tag, 496);
    QVERIFY(plan.error.isEmpty());
    QCOMPARE(plan.startPage, 3);
    QCOMPARE(osc::toHex(plan.bytes), std::string("E1103E00"));
    tag.cc = hex("E1103E00");
    plan = n::planArea(tag, 496);
    QVERIFY(plan.error.isEmpty());
    QCOMPARE(plan.startPage, 4);
    QVERIFY(plan.bytes.empty());
    QCOMPARE(n::planArea(tag, 497).error.render(), std::string("The data does not fit on the NTAG215: 497 bytes needed, 496 available."));
    tag.cc = hex("E1101200"); // announces less than there is
    QVERIFY(n::planArea(tag, 144).error.isEmpty());
    QVERIFY(!n::planArea(tag, 145).error.isEmpty());
    tag.cc = hex("E1203E00");
    QVERIFY(!n::planArea(tag, 0).error.isEmpty());
    QCOMPARE(n::planWrite(tag, "x").error.render(), std::string("Unsupported NDEF version in the capability container (E1203E00)."));
    tag.type = "NTAG2xx";
    QCOMPARE(n::planWrite(tag, "x").error.render(), std::string("Unexpected answer from the reader (NTAG data)."));
    QVERIFY(n::defaultCc("NTAG2xx").empty());
}

void TestCoreLib::type5Parse()
{
    osc::type5::NxpInfo nxpBits;
    for (const auto &[conditions, low, high] : {std::tuple(0x01, true, false), std::tuple(0x10, false, true),
                                                std::tuple(0x22, false, false)}) {
        nxpBits.conditions = std::uint8_t(conditions);
        QCOMPARE(nxpBits.readProtectedL(), low);
        QCOMPARE(nxpBits.readProtectedH(), high);
    }
    // Pages meet at the pointer
    nxpBits.pointer = 16;
    nxpBits.conditions = 0x21;
    QVERIFY(!nxpBits.writeProtected(16));
    nxpBits.valid = true;
    QVERIFY(!nxpBits.writeProtected(15) && nxpBits.writeProtected(16) && nxpBits.writeProtected(78));
    const auto pages = nxpBits.pages(78);
    QCOMPARE(pages[0].last, 15);
    QCOMPARE(pages[1].first, 16);
    QCOMPARE(pages[1].last, 78);
    QVERIFY(pages[0].read && !pages[0].write && !pages[1].read && pages[1].write);
    nxpBits.pointer = 0;
    QVERIFY(nxpBits.pages(78)[0].last < 0 && nxpBits.writeProtected(0));
    namespace t = osc::type5;
    const std::string slix2 = "E004010800000000", st = "E002000000000000", other = "E007000000000000";
    QCOMPARE(t::chipName(slix2, {}).render(), std::string("ICODE SLIX2"));
    QCOMPARE(t::chipName(st, "\x50").render(), std::string("ST25DV04KC"));
    QCOMPARE(t::chipName(st, {}).render(), std::string("NFC-V tag (STMicroelectronics)"));
    QCOMPARE(t::chipName(other, {}).render(), std::string("NFC-V tag (manufacturer 07)"));
    QCOMPARE(t::chipName("E004", {}).render(), std::string("NFC-V tag (manufacturer ?)"));
    QVERIFY(t::isSlix2(slix2));
    QVERIFY(t::isCounterBlock(slix2, 79));
    QVERIFY(!t::isCounterBlock(slix2, 78));
    QVERIFY(!t::isCounterBlock(st, 79));
    // Sent again after a garbled answer
    const std::string dna = "E004011800000000"; // NXP, counter elsewhere
    const auto repeatable = [](const std::string &uid, const char *data) { return t::isRepeatable(uid, hex(data)); };
    for (const char *data : {"2100CAFE0001", "214ECAFE0001", "2700", "2900", "A304", "AB04", "B204", "B6043B02"})
        QVERIFY2(repeatable(slix2, data), data);
    for (const char *data : {"214F01000000", "2200", "2800", "2A00", "A404", "B30401AABBCCDD", "B40401AABBCCDD", "B504", "B904", "BB04",
                             "BD04", "2000", "A302", "21", ""})
        QVERIFY2(!repeatable(slix2, data), data);
    QVERIFY(repeatable(st, "214FCAFE0001") && repeatable(other, "2100CAFE0001"));
    QVERIFY(!repeatable(dna, "213F01000000") && repeatable(dna, "2700"));
    // Unknown codes count as writing
    for (const int code : {0x20, 0x23, 0x2B, 0x30, 0x33, 0x3B, 0xAB, 0xB2, 0xB3, 0xBD})
        QVERIFY2(!t::changesTag(std::uint8_t(code)), qPrintable(QString::number(code, 16)));
    for (const int code : {0x21, 0x22, 0x27, 0x28, 0x29, 0x2A, 0xA3, 0xA4, 0xB4, 0xB6, 0xB9, 0x31, 0x00})
        QVERIFY2(t::changesTag(std::uint8_t(code)), qPrintable(QString::number(code, 16)));
    const auto changes = [](const char *cmd, const char *data) {
        return osc::changesTag({{"cmd", osc::jsonString(cmd)}, {"data", osc::jsonString(data)}});
    };
    for (const char *cmd : {"mfcwrite", "ntagwrite", "ntagprotect", "ntagunprotect", "ntaglock"})
        QVERIFY2(changes(cmd, ""), cmd);
    for (const char *cmd : {"select", "ntagread", "mfcread", "field", ""})
        QVERIFY2(!changes(cmd, ""), cmd);
    QVERIFY(!changes("raw", "3004") && changes("raw", "A204CAFE0001") && changes("raw", ""));
    // As shown in the log: digits hidden
    QVERIFY(!changes("i15xfer", "2000") && !changes("i15xfer", "B30404********"));
    QVERIFY(changes("i15xfer", "B40404********") && changes("i15xfer", ""));
    // System info with AFI, size and IC reference
    const t::SystemInfo info = t::parseSystemInfo(hex("0E" "0000000000000000" "AA" "3F03" "50"), false);
    QVERIFY(info.valid);
    QCOMPARE(osc::toHex(info.afi), std::string("AA"));
    QCOMPARE(info.blocks, 64);
    QCOMPARE(info.blockSize, 4);
    QCOMPARE(osc::toHex(info.icRef), std::string("50"));
    QVERIFY(!t::parseSystemInfo(hex("0E0000000000000000AA3F"), false).valid);
    // Blocks with lock status; bad lengths
    const std::vector<t::Block> blocks = t::parseBlocks(hex("0111111111" "0022222222"), 2, 4, true);
    QCOMPARE(blocks.size(), size_t(2));
    QCOMPARE(blocks[0].locked, 1);
    QCOMPARE(osc::toHex(blocks[1].data), std::string("22222222"));
    QVERIFY(t::parseBlocks(hex("11111111" "22222222"), 2, 4, true).empty());
    QVERIFY(t::parseBlocks(hex("111111"), 1, 4, false).empty());
    QCOMPARE(osc::toHex(t::readRequest(2, 3, true, true)), std::string("3302000200"));
    QCOMPARE(osc::toHex(t::nxpRequest(t::ReadSignature, {})), std::string("BD04"));
    bool found = false;
    QCOMPARE(t::ndefMessage(hex("E1400200" "03024142FE"), &found), std::string("AB"));
    QVERIFY(found);
    QVERIFY(t::ndefMessage(hex("E1400000"), &found).empty());
    QVERIFY(!found);
}

void TestCoreLib::hkdfRfc5869_data()
{
    // RFC 5869 Appendix A.1 to A.3 (SHA-256)
    QTest::addColumn<QByteArray>("ikm");
    QTest::addColumn<QByteArray>("salt");
    QTest::addColumn<QByteArray>("info");
    QTest::addColumn<int>("length");
    QTest::addColumn<QByteArray>("okm");
    QByteArray a2ikm, a2salt, a2info;
    for (int i = 0; i < 80; ++i) {
        a2ikm += char(i);
        a2salt += char(0x60 + i);
        a2info += char(0xB0 + i);
    }
    QTest::newRow("A.1") << QByteArray(22, '\x0b') << QByteArray::fromHex("000102030405060708090a0b0c")
                         << QByteArray::fromHex("f0f1f2f3f4f5f6f7f8f9") << 42
                         << QByteArray::fromHex("3cb25f25faacd57a90434f64d0362f2a2d2d0a90cf1a5a4c5db02d56ecc4c5bf34007208d5b887185865");
    QTest::newRow("A.2") << a2ikm << a2salt << a2info << 82
                         << QByteArray::fromHex("b11e398dc80327a1c8e7f78c596a49344f012eda2d4efad8a050cc4c19afa97c"
                                                "59045a99cac7827271cb41c65e590e09da3275600c2f09b8367793a9aca3db71"
                                                "cc30c58179ec3e87c14c01d5c1f3434f1d87");
    QTest::newRow("A.3") << QByteArray(22, '\x0b') << QByteArray() << QByteArray() << 42
                         << QByteArray::fromHex("8da4e775a563c18f715f802a063c5a31b8a11f5c5ee1879ec3454e5f3c738d2d9d201395faa4b61a96c8");
}

void TestCoreLib::hkdfRfc5869()
{
    QFETCH(QByteArray, ikm);
    QFETCH(QByteArray, salt);
    QFETCH(QByteArray, info);
    QFETCH(int, length);
    QFETCH(QByteArray, okm);
    QCOMPARE(corebridge::toQByteArray(osc::hkdfSha256(corebridge::toBytes(ikm), corebridge::toBytes(salt),
                                                      corebridge::toBytes(info), size_t(length), hmac)),
             okm);
}

void TestCoreLib::hkdfLimits()
{
    const osc::Bytes ikm(22, '\x0b');
    QVERIFY(osc::hkdfSha256(ikm, {}, {}, 0, hmac).empty());
    QCOMPARE(osc::hkdfSha256(ikm, {}, {}, 8160, hmac).size(), size_t(8160));
    QVERIFY(osc::hkdfSha256(ikm, {}, {}, 8161, hmac).empty());
    QVERIFY(osc::hkdfSha256(ikm, {}, {}, 42, osc::HmacSha256()).empty());
    // A hook that is no HMAC-SHA256
    QVERIFY(osc::hkdfSha256(ikm, {}, {}, 42, [](const osc::Bytes &, const osc::Bytes &) { return osc::Bytes(); }).empty());
    QVERIFY(osc::hkdfSha256(ikm, {}, {}, 42, [](const osc::Bytes &, const osc::Bytes &) { return osc::Bytes(20, 'x'); }).empty());
    // No salt: 32 zero bytes as the key
    osc::Bytes firstKey;
    osc::hkdfSha256(ikm, {}, {}, 1, [&firstKey](const osc::Bytes &key, const osc::Bytes &message) {
        if (firstKey.empty())
            firstKey = key + "!";
        return hmac(key, message);
    });
    QCOMPARE(firstKey, osc::Bytes(32, '\0') + "!");
    // Prefix of a longer output
    QCOMPARE(osc::hkdfSha256(ikm, "s", "i", 10, hmac), osc::hkdfSha256(ikm, "s", "i", 40, hmac).substr(0, 10));
}

void TestCoreLib::bambuDump()
{
    namespace b = osc::bambu;
    // Same vector as tst_bambudumpstore
    const std::vector<osc::Bytes> keys = b::Dump::deriveKeysA(hex("000AF845"), hmac);
    QCOMPARE(keys.size(), size_t(16));
    QCOMPARE(osc::toHex(keys[0]), std::string("5CD3F9B4DAC7"));
    QCOMPARE(osc::toHex(keys[15]), std::string("9F97F53CE15D"));
    QVERIFY(b::Dump::deriveKeysA({}, hmac).empty());
    const std::vector<osc::Bytes> keysB = b::Dump::deriveKeysB(hex("8C077C63"), hmac); // shipped dump
    QCOMPARE(keysB.size(), size_t(16));
    QCOMPARE(osc::toHex(keysB[0]), std::string("DA4CC84DBAC1"));
    QCOMPARE(osc::toHex(keysB[15]), std::string("8E2458C8437B"));
    QVERIFY(b::Dump::deriveKeysB({}, hmac).empty());
    // Blocks: text, colour, trailers
    std::vector<std::string> blocks(64, std::string(32, '0'));
    blocks[1] = "4130302D4B30202020" + std::string(14, '0'); // "A00-K0" plus spaces
    blocks[2] = osc::toHex(std::string("PLA\0junk", 8)) + std::string(16, '0');
    blocks[5] = "FF8800FF" + std::string(24, '0');
    b::Dump d = b::Dump::fromHexBlocks("000AF845", blocks);
    QVERIFY(d.isValid());
    QCOMPARE(d.material(), std::string("PLA"));
    QCOMPARE(d.variantId(), std::string("A00-K0"));
    QCOMPARE(d.colorRgba(), std::string("#FF8800FF"));
    QCOMPARE(d.blockHex(5), blocks[5]);
    QVERIFY(d.blockHex(64).empty());
    QVERIFY(d.text(-1).empty());
    QCOMPARE(d.addDerivedKeys(hmac), 16);
    QCOMPARE(osc::toHex(d.data.substr(3 * 16, 6)), std::string("5CD3F9B4DAC7"));
    QCOMPARE(d.data.substr(63 * 16 + 10, 6), b::Dump::deriveKeysB(hex("000AF845"), hmac)[15]);
    QCOMPARE(d.addDerivedKeys(hmac), 0); // keys already there
    // Clone: keys of trailers do not count
    b::Dump c = b::Dump::fromHexBlocks("000af845", blocks);
    QVERIFY(b::Dump::sameClone(d, c));
    c.data[3 * 16 + 6] = '\x01';
    QVERIFY(!b::Dump::sameClone(d, c));
    // Invalid: count, length, digits, UID
    QVERIFY(b::Dump::fromHexBlocks("1", std::vector<std::string>(63, std::string(32, '0'))).data.empty());
    QVERIFY(b::Dump::fromHexBlocks("1", std::vector<std::string>(65, std::string(32, '0'))).data.empty());
    blocks[7] = std::string(30, '0');
    QVERIFY(b::Dump::fromHexBlocks("1", blocks).data.empty());
    blocks[7] = std::string(34, '0');
    QVERIFY(b::Dump::fromHexBlocks("1", blocks).data.empty());
    blocks[7] = std::string(31, '0') + "G";
    QVERIFY(b::Dump::fromHexBlocks("1", blocks).data.empty());
    blocks[7] = std::string(32, '0');
    // Guards: wrong size, no hook, past the end
    b::Dump shortDump{"01", osc::Bytes(100, '\0')};
    QCOMPARE(shortDump.addDerivedKeys(hmac), 0);
    QCOMPARE(shortDump.data, osc::Bytes(100, '\0'));
    b::Dump noHook = b::Dump::fromHexBlocks("000AF845", blocks);
    const osc::Bytes before = noHook.data;
    QCOMPARE(noHook.addDerivedKeys(osc::HmacSha256()), 0);
    QCOMPARE(noHook.data, before);
    QVERIFY(d.blockHex(65).empty());
    QVERIFY(d.text(1 << 30).empty());
    QCOMPARE(b::Dump().colorRgba(), std::string("#"));
    QVERIFY(b::Dump().text(0).empty());
    // UIDs fold ASCII only
    QVERIFY(!b::Dump::sameClone(b::Dump{"\xC3\x84", d.data}, b::Dump{"\xC3\xA4", d.data}));
    b::Dump badUid = b::Dump::fromHexBlocks("0G", blocks);
    QCOMPARE(badUid.addDerivedKeys(hmac), 0);
}

void TestCoreLib::cborDecode_data()
{
    using K = osc::cbor::Value::Kind;
    QTest::addColumn<QByteArray>("raw");
    QTest::addColumn<int>("kind");
    QTest::addColumn<QString>("value");
    // RFC 8949 Appendix A
    QTest::newRow("0") << "00"_ba << int(K::Integer) << u"0"_s;
    QTest::newRow("23") << "17"_ba << int(K::Integer) << u"23"_s;
    QTest::newRow("24") << "1818"_ba << int(K::Integer) << u"24"_s;
    QTest::newRow("1000") << "1903E8"_ba << int(K::Integer) << u"1000"_s;
    QTest::newRow("1000000") << "1A000F4240"_ba << int(K::Integer) << u"1000000"_s;
    QTest::newRow("largest") << "1B7FFFFFFFFFFFFFFF"_ba << int(K::Integer) << u"9223372036854775807"_s;
    QTest::newRow("beyond 63 bits") << "1BFFFFFFFFFFFFFFFF"_ba << int(K::Double) << u"18446744073709552000"_s;
    QTest::newRow("-1") << "20"_ba << int(K::Integer) << u"-1"_s;
    QTest::newRow("-1000") << "3903E7"_ba << int(K::Integer) << u"-1000"_s;
    QTest::newRow("half 1.5") << "F93E00"_ba << int(K::Double) << u"1.5"_s;
    QTest::newRow("half -4") << "F9C400"_ba << int(K::Double) << u"-4"_s;
    QTest::newRow("half subnormal") << "F90400"_ba << int(K::Double) << u"6.103515625e-05"_s;
    QTest::newRow("single 100000") << "FA47C35000"_ba << int(K::Double) << u"100000"_s;
    QTest::newRow("double 1.1") << "FB3FF199999999999A"_ba << int(K::Double) << u"1.1"_s;
    QTest::newRow("bytes") << "4401020304"_ba << int(K::Bytes) << u"01020304"_s;
    QTest::newRow("bytes in chunks") << "5F42010243030405FF"_ba << int(K::Bytes) << u"0102030405"_s;
    QTest::newRow("text") << "6449455446"_ba << int(K::Text) << u"49455446"_s;
    QTest::newRow("text in chunks") << "7F657374726561646D696E67FF"_ba << int(K::Text) << u"73747265616D696E67"_s;
    QTest::newRow("no text") << "60"_ba << int(K::Text) << QString();
    QTest::newRow("array") << "83010203"_ba << int(K::Array) << u"01 02 03 "_s;
    QTest::newRow("open array") << "9F018202039F0405FFFF"_ba << int(K::Array) << u"01 820203 9F0405FF "_s;
    QTest::newRow("false") << "F4"_ba << int(K::Bool) << u"0"_s;
    QTest::newRow("true") << "F5"_ba << int(K::Bool) << u"1"_s;
    QTest::newRow("null") << "F6"_ba << int(K::Other) << QString();
    QTest::newRow("map") << "A10102"_ba << int(K::Other) << QString();
    QTest::newRow("tagged") << "C11A514B67B0"_ba << int(K::Other) << QString();
}

void TestCoreLib::cborDecode()
{
    QFETCH(QByteArray, raw);
    QFETCH(int, kind);
    QFETCH(QString, value);
    using K = osc::cbor::Value::Kind;
    const osc::Bytes bytes = hex(raw);
    QCOMPARE(osc::cbor::itemLength(bytes, 0), bytes.size());
    QCOMPARE(osc::cbor::itemLength("\x01" + bytes + "\x02", 1), bytes.size());
    const osc::cbor::Value v = osc::cbor::decode(bytes);
    QCOMPARE(int(v.kind), kind);
    std::string text;
    if (v.kind == K::Integer)
        text = std::to_string(v.integer);
    else if (v.kind == K::Double)
        text = osc::exactNumberText(v.number);
    else if (v.kind == K::Bytes || v.kind == K::Text)
        text = osc::toHex(v.data);
    else if (v.kind == K::Bool)
        text = v.flag ? "1" : "0";
    for (const osc::Bytes &item : v.items)
        text += osc::toHex(item) + ' ';
    QCOMPARE(QString::fromStdString(text), value);
    // Every shorter piece is damaged
    for (size_t n = 0; n < bytes.size(); ++n)
        QCOMPARE(osc::cbor::itemLength(bytes.substr(0, n), 0), size_t(0));
}

void TestCoreLib::cborDamaged_data()
{
    QTest::addColumn<QByteArray>("raw");
    QTest::newRow("reserved length") << "1C"_ba;
    QTest::newRow("open integer") << "1F"_ba;
    QTest::newRow("open tag") << "DF01"_ba;
    QTest::newRow("lone break") << "FF"_ba;
    QTest::newRow("break after a tag") << "C1FF"_ba;
    QTest::newRow("other chunk type") << "5F6161FF"_ba;
    QTest::newRow("chunk in a chunk") << "5F5F4101FFFF"_ba;
    QTest::newRow("no UTF-8") << "61C3"_ba;
    QTest::newRow("surrogate") << "63EDA080"_ba;
    QTest::newRow("key without value") << "BF01FF"_ba;
    QTest::newRow("break in a fixed array") << "8201FF"_ba;
    QTest::newRow("huge array") << "9BFFFFFFFFFFFFFFFF"_ba;
    QTest::newRow("huge map") << "BB8000000000000000"_ba;
    QTest::newRow("huge text") << "7BFFFFFFFFFFFFFFFF61"_ba;
    QTest::newRow("short simple value") << "F810"_ba;
}

void TestCoreLib::cborDamaged()
{
    QFETCH(QByteArray, raw);
    const osc::Bytes bytes = hex(raw);
    QCOMPARE(osc::cbor::itemLength(bytes, 0), size_t(0));
    QVERIFY(osc::cbor::decode(bytes).kind == osc::cbor::Value::Kind::Invalid);
    QCOMPARE(osc::cbor::itemLength(bytes, bytes.size()), size_t(0));
    QCOMPARE(osc::cbor::itemLength(bytes, 1000), size_t(0));
}

void TestCoreLib::cborEncode()
{
    namespace c = osc::cbor;
    QCOMPARE(osc::toHex(c::integer(0)), std::string("00"));
    QCOMPARE(osc::toHex(c::integer(23)), std::string("17"));
    QCOMPARE(osc::toHex(c::integer(24)), std::string("1818"));
    QCOMPARE(osc::toHex(c::integer(255)), std::string("18FF"));
    QCOMPARE(osc::toHex(c::integer(256)), std::string("190100"));
    QCOMPARE(osc::toHex(c::integer(65535)), std::string("19FFFF"));
    QCOMPARE(osc::toHex(c::integer(65536)), std::string("1A00010000"));
    QCOMPARE(osc::toHex(c::integer(4294967296)), std::string("1B0000000100000000"));
    QCOMPARE(osc::toHex(c::integer(-1)), std::string("20"));
    QCOMPARE(osc::toHex(c::integer(-25)), std::string("3818"));
    QCOMPARE(osc::toHex(c::integer(std::numeric_limits<long long>::min())), std::string("3B7FFFFFFFFFFFFFFF"));
    QCOMPARE(osc::toHex(c::head(3, 5)), std::string("65"));
    QCOMPARE(osc::toHex(c::half(1.5f)), std::string("F93E00"));
    QCOMPARE(osc::toHex(c::half(-4.0f)), std::string("F9C400"));
    QCOMPARE(osc::toHex(c::single(100000.0f)), std::string("FA47C35000"));
    QCOMPARE(osc::toHex(c::real(1.1)), std::string("FB3FF199999999999A"));
    // Maps: tags belong to them
    const c::MapHead closed = c::mapHead(hex("D9D9F7A201020304"), 0);
    QCOMPARE(closed.size, size_t(4));
    QVERIFY(!closed.indefinite);
    QCOMPARE(closed.pairs, 2ull);
    const c::MapHead open = c::mapHead(hex("00BFFF"), 1);
    QCOMPARE(open.size, size_t(1));
    QVERIFY(open.indefinite);
    QCOMPARE(c::mapHead(hex("8101"), 0).size, size_t(0));
    QCOMPARE(c::mapHead(hex("B8"), 0).size, size_t(0));
    QCOMPARE(c::mapHead({}, 0).size, size_t(0));
}

void TestCoreLib::cborHalf()
{
    // IEEE 754 binary16: ties to even
    QCOMPARE(osc::cbor::nearestHalf(1.0f), 1.0);
    QCOMPARE(osc::cbor::nearestHalf(65504.0f), 65504.0);
    QVERIFY(std::isinf(osc::cbor::nearestHalf(65520.0f)));
    QCOMPARE(osc::cbor::nearestHalf(2049.0f), 2048.0);
    QCOMPARE(osc::cbor::nearestHalf(2051.0f), 2052.0);
    QCOMPARE(osc::cbor::nearestHalf(-2051.0f), -2052.0);
    QCOMPARE(osc::cbor::nearestHalf(std::ldexp(1.0f, -24)), std::ldexp(1.0, -24)); // smallest
    QCOMPARE(osc::cbor::nearestHalf(std::ldexp(1.0f, -26)), 0.0);
    QCOMPARE(osc::cbor::nearestHalf(1.24f), 1.240234375);
}

void TestCoreLib::stringsToDouble_data()
{
    QTest::addColumn<QByteArray>("text");
    QTest::addColumn<bool>("ok");
    QTest::addColumn<double>("value");
    QTest::newRow("whole") << "5"_ba << true << 5.0;
    QTest::newRow("spaces") << " 1.5\t"_ba << true << 1.5;
    QTest::newRow("sign") << "-.5"_ba << true << -0.5;
    QTest::newRow("exponent") << "1e3"_ba << true << 1000.0;
    QTest::newRow("empty") << ""_ba << false << 0.0;
    QTest::newRow("comma") << "1,5"_ba << false << 0.0;
    QTest::newRow("rest") << "1.5g"_ba << false << 0.0;
    QTest::newRow("hex") << "0x10"_ba << false << 0.0;
    QTest::newRow("infinite") << "inf"_ba << false << 0.0;
    QTest::newRow("nan") << "nan"_ba << false << 0.0;
    QTest::newRow("too large") << "1e999"_ba << false << 0.0;
    QTest::newRow("two numbers") << "1 2"_ba << false << 0.0;
}

void TestCoreLib::stringsToDouble()
{
    QFETCH(QByteArray, text);
    QFETCH(bool, ok);
    QFETCH(double, value);
    double out = 0;
    QCOMPARE(osc::toDouble(text.toStdString(), &out), ok);
    if (ok)
        QCOMPARE(out, value);
}

void TestCoreLib::stringsNumberText()
{
    QCOMPARE(osc::numberText(1.25), std::string("1.25"));
    QCOMPARE(osc::numberText(1234567), std::string("1.23457e+06"));
    QCOMPARE(osc::numberText(-0.0), std::string("0"));
    // The texts of QJsonDocument
    for (const double v : {0.0, 1.0, -3.0, 0.1, 1.24, 1e15, 9007199254740992.0, 1e17, 1e20, 0.001, 0.0001, 1.5e-7, -1e300, 5e-324}) {
        const QByteArray json = QJsonDocument(QJsonArray{v}).toJson(QJsonDocument::Compact);
        QCOMPARE(QByteArray::fromStdString(osc::exactNumberText(v)), json.mid(1, json.size() - 2));
    }
    long long whole = 0;
    QVERIFY(osc::toLongLong("-9223372036854775808", &whole));
    QCOMPARE(whole, std::numeric_limits<long long>::min());
    QVERIFY(!osc::toLongLong("9223372036854775808", &whole));
    QVERIFY(!osc::toLongLong("1.0", &whole));
}

void TestCoreLib::stringsUtf8()
{
    QVERIFY(osc::isUtf8(""));
    QVERIFY(osc::isUtf8("a\xC3\xA4\xE2\x82\xAC\xF0\x9F\x98\x80"));
    for (const char *bad : {"\x80", "\xC3", "\xC0\x80", "\xE2\x82", "\xED\xA0\x80", "\xF4\x90\x80\x80", "\xFF", "a\xC3(", "\xE0\x80\x80"})
        QVERIFY2(!osc::isUtf8(bad), qPrintable(QString::fromLatin1(QByteArray(bad).toHex())));
}

void TestCoreLib::barLevels()
{
    osc::Bar bar;
    QCOMPARE(bar.total(), 0); // nothing counted yet
    const auto at = [&](int done, int total) { return bar.total() > 0 && bar.done() * total == done * bar.total(); };
    // One command alone
    bar.step(0, 0);
    QCOMPARE(bar.total(), 0);
    bar.command(1, 4);
    QVERIFY(at(1, 4));
    // Steps of different size, one counts itself
    bar = {};
    bar.step(0, 10);
    QVERIFY(at(0, 10));
    bar.command(3, 4); // part 0: not asked for
    QVERIFY(at(0, 10));
    bar.step(1, 10, 6);
    QVERIFY(at(1, 10));
    bar.command(1, 2);
    QVERIFY(at(4, 10));
    bar.command(2, 2);
    QVERIFY(at(7, 10));
    bar.step(7, 10, 3);
    QVERIFY(at(7, 10));
    bar.step(0, 0); // no count: the last one stays
    QVERIFY(at(7, 10));
    // Stages: the second begins at the half
    bar = {};
    bar.stage(0, 2);
    QVERIFY(at(0, 2));
    bar.step(1, 2, 1);
    QVERIFY(at(1, 4));
    bar.command(1, 2);
    QVERIFY(at(3, 8));
    bar.stage(1, 2);
    QVERIFY(at(1, 2));
    bar.command(1, 4); // no steps: the command alone
    QVERIFY(at(5, 8));
    bar.stage(1, 2); // the same one goes on
    bar.command(2, 4);
    QVERIFY(at(6, 8));
}

void TestCoreLib::barNeverBack()
{
    osc::Bar bar;
    bar.step(5, 10, 1);
    for (const auto &[done, total] : {std::pair(4, 10), std::pair(5, 12), std::pair(0, 1), std::pair(49, 100)}) {
        bar.step(done, total, 1);
        QCOMPARE(bar.done(), 5);
        QCOMPARE(bar.total(), 10);
    }
    bar.step(51, 100, 1);
    QCOMPARE(bar.done(), 51);
    // More than all steps
    bar.step(12, 10, 3);
    bar.command(1, 1);
    QCOMPARE(bar.done(), bar.total());
}

void TestCoreLib::barInvalid_data()
{
    QTest::addColumn<int>("done");
    QTest::addColumn<int>("total");
    QTest::newRow("no total") << 1 << 0;
    QTest::newRow("negative total") << 1 << -4;
    QTest::newRow("negative") << -1 << 4;
    QTest::newRow("beyond the end") << 5 << 4;
}

// What a reader may send
void TestCoreLib::barInvalid()
{
    QFETCH(int, done);
    QFETCH(int, total);
    osc::Bar bar;
    bar.command(done, total);
    QCOMPARE(bar.total(), 0);
    bar.step(1, 4, 1);
    bar.command(done, total);
    QCOMPARE(bar.done(), 1);
    QCOMPARE(bar.total(), 4);
}

void TestCoreLib::tigerOwnValues()
{
    namespace g = osc::tiger;
    const g::Data own = g::ownData();
    QVERIFY(own.kind == g::Kind::Standard);
    QCOMPARE(own.brand, g::GenericBrand);
    QCOMPARE(own.diameter, g::Diameter175);
    QCOMPARE(own.product, g::NoProduct);
    QCOMPARE(int(own.aspect1), 0);
    // Only the material is missing
    const std::vector<osc::Text> errors = osc::tigertag::inputErrors(own);
    QCOMPARE(errors.size(), size_t(1));
    QCOMPARE(errors.front().render(), std::string("Choose a material."));
    g::Data d = own;
    d.measure = 750;
    g::setFull(&d);
    QCOMPARE(d.available, std::uint32_t(750));
    QCOMPARE(std::string(g::diameterMm(g::Diameter175)), std::string("1.75"));
    QCOMPARE(std::string(g::diameterMm(g::Diameter285)), std::string("2.85"));
    QCOMPARE(g::diameterFor("1.75"), g::Diameter175);
    QCOMPARE(g::diameterFor("2.85"), g::Diameter285);
    for (const std::uint8_t other : {0, 5, 57, 255})
        QCOMPARE(std::string(g::diameterMm(std::uint8_t(other))), std::string());
    for (const char *other : {"", "3", "1.750", "1,75", "175", "1.75 "})
        QCOMPARE(int(g::diameterFor(other)), 0);
    QCOMPARE(g::MaxMeasure, std::uint32_t(0xFFFFFF));
    QCOMPARE(int(g::TdMin), 10);
    QCOMPARE(int(g::TdMax), 1000);
    // Limits as inputErrors uses them
    d = own;
    d.material = 1;
    d.measure = g::MaxMeasure;
    d.td = g::TdMin;
    QVERIFY(osc::tigertag::inputErrors(d).empty());
    d.td = g::TdMax;
    QVERIFY(osc::tigertag::inputErrors(d).empty());
    d.td = g::TdMin - 1;
    QCOMPARE(osc::tigertag::inputErrors(d).size(), size_t(1));
    d.td = g::TdMax + 1;
    QCOMPARE(osc::tigertag::inputErrors(d).size(), size_t(1));
    d.td = 0; // not given
    d.measure = g::MaxMeasure + 1;
    QCOMPARE(osc::tigertag::inputErrors(d).size(), size_t(1));
    // Undated tags are "tag 1 of 1"
    for (const std::uint8_t index : {0x00, 0x12}) {
        g::Data undated;
        undated.tagIndex = std::uint8_t(index);
        g::singleIfUndated(&undated);
        QCOMPARE(int(undated.tagIndex), 0x11);
        g::Data dated;
        dated.timestamp = 1000;
        dated.tagIndex = std::uint8_t(index);
        g::singleIfUndated(&dated);
        QCOMPARE(int(dated.tagIndex), int(index));
    }
}

void TestCoreLib::tigerRead()
{
    namespace a = osc::taganalysis;
    a::Report r = tigerReport(tigerResin());
    QVERIFY(r.content == a::Content::TigerTag);
    QVERIFY(osc::tigertag::read(r).code.empty());
    QVERIFY(osc::tigertag::read(r).message.isEmpty());
    // Another Type 2 tag with the same content
    r.family = a::Family::Other;
    r.type2 = r.ntag.data;
    QVERIFY(osc::tigertag::read(r).code.empty());
    // No Type 2 tag at all
    r.type2.clear();
    r.family = a::Family::Classic;
    QCOMPARE(osc::tigertag::read(r).code, std::string("wrong_tag"));
    QCOMPARE(osc::tigertag::read(r).message.render(), std::string("TigerTags are NFC Forum Type 2 tags such as NTAG213."));
    QCOMPARE(osc::tigertag::read({}).code, std::string("wrong_tag"));
    // An NTAG without TigerTag data
    r = tigerReport(osc::Bytes(144, '\0'));
    QCOMPARE(osc::tigertag::read(r).code, std::string("no_data"));
    QCOMPARE(osc::tigertag::read(r).message.render(), std::string("The tag holds no TigerTag data."));
    QCOMPARE(std::string(osc::tigertag::read(r).message.context()), std::string("TigerTagRead"));
}

namespace {

osc::filamenttag::TagTables tagTables()
{
    static const osc::tigerdb::Tables tiger{
        "2026-01-01T00:00:00Z",
        {{38219, osc::tiger::TypeFilament, "PLA", "PLA", 190, 240, 50, 8, 45, 55}},
        {{104, 1, "Basic"}, {92, 1, "Silk"}, {255, 0, "None"}},
        {{65535, true, "Generic"}, {30, true, "Acme"}},
        {}};
    osc::filamenttag::TagTables tables{corebridge::parseJsonObject, &opt::Spec::shipped().core(), &tiger};
    tables.tigerProduct = [](std::uint16_t brand, std::uint32_t id, osc::tigerdb::Product *product) {
        product->series = "PLA Matte";
        product->name = "Night Black";
        return brand == 30 && id == 0xABC;
    };
    return tables;
}

osc::taganalysis::Report bambuReport(const char *material, const char *name, const char *block5, const char *block6)
{
    osc::Bytes data(1024, '\0');
    const auto put = [&data](std::size_t block, const osc::Bytes &bytes) { data.replace(block * 16, bytes.size(), bytes); };
    put(2, material);
    put(4, name);
    put(5, hex(block5));
    put(6, hex(block6));
    osc::taganalysis::Report r;
    r.identity.uid = "3A1C6DAE";
    r.family = osc::taganalysis::Family::Classic;
    r.content = osc::taganalysis::Content::Bambu;
    for (int i = 0; i < 16; ++i) {
        osc::taganalysis::Sector s;
        s.index = i;
        s.blocks = data.substr(std::size_t(i) * 64, 64);
        r.sectors.push_back(s);
    }
    return r;
}

osc::taganalysis::Report openSpoolReport(const char *json)
{
    osc::taganalysis::Report r = tigerReport(osc::Bytes(144, '\0'));
    r.ntag.type = "NTAG215";
    r.ntag.data = osc::ndef::wrapTlv(osc::ndef::encodeMessage({{osc::ndef::TnfMimeMedia, "application/json", json}}));
    r.ntag.data.resize(496, '\0');
    osc::taganalysis::evaluate(&r, corebridge::parseJsonObject, nullptr);
    return r;
}

osc::taganalysis::Report openPrintTagReport(const osc::opt::Fields &main, const osc::opt::Fields &aux = {})
{
    using osc::opt::Region;
    osc::Text error;
    osc::Bytes image = osc::opt::initialize(osc::opt::layoutFor(316, 4, true), &error);
    const auto write = [&](Region region, const osc::opt::Fields &fields) {
        std::vector<osc::opt::Entry> entries;
        std::vector<osc::Text> errors;
        if (!osc::opt::apply(opt::Spec::shipped().core(), region, fields, {}, &entries, &errors)
            || !osc::opt::writeArea(&image, osc::opt::parseTag(image), region, osc::opt::encodeSection(entries, false), &error))
            qFatal("bad test data");
    };
    write(Region::Main, main);
    write(Region::Aux, aux);
    osc::taganalysis::Report r;
    r.identity.uid = "E002080012345678";
    r.family = osc::taganalysis::Family::Type5;
    r.content = osc::taganalysis::Content::OpenPrintTag;
    r.type5.blockSize = 4;
    for (std::size_t i = 0; i < image.size(); i += 4)
        r.type5.blocks.push_back({image.substr(i, 4), 0});
    return r;
}

} // namespace

void TestCoreLib::tagValuesBambu()
{
    const auto of = [](const char *material, const char *name, const char *block5, const char *block6) {
        return osc::filamenttag::tagValues(bambuReport(material, name, block5, block6), tagTables());
    };
    const char *none = "00000000000000000000000000000000";
    osc::filamenttag::TagValues v =
        of("PLA", "PLA Matte", "112233FFE80300000000E03F00000000", "3700080001002300E600BE0000000000");
    QVERIFY(v.usable());
    QCOMPARE(v.brand, std::string("Bambu Lab"));
    QVERIFY(v.twoTags);
    QCOMPARE(v.material, std::string("PLA"));
    QCOMPARE(v.detail, std::string("PLA Matte"));
    QCOMPARE(v.product(), std::string("PLA Matte"));
    QCOMPARE(v.hex, std::string("112233FF"));
    QCOMPARE(v.rgb(), std::string("112233"));
    QCOMPARE(v.weight, std::string("1000"));
    QCOMPARE(v.diameter, std::string("1.75"));
    QCOMPARE(v.nozzleMin, 190);
    QCOMPARE(v.nozzleMax, 230);
    // For one kind of plate, left out
    QCOMPARE(v.bedMax, 0);
    // Not on these tags
    QVERIFY(v.color.empty() && v.type.empty() && !v.remaining && !v.emptySpool);
    QCOMPARE(v.density, 0.0);
    QCOMPARE(v.tigerProduct, osc::tiger::NoProduct);
    // Alpha: transparent ones have no color
    QCOMPARE(of("PETG", "PETG Translucent", "11223380000000000000000000000000", none).rgb(), std::string("112233"));
    v = of("PETG", "PETG Translucent", "11223300000000000000000000000000", none);
    QCOMPARE(v.hex, std::string("11223300"));
    QVERIFY(v.rgb().empty());
    // Without numbers
    QVERIFY(v.usable() && v.weight.empty() && v.diameter.empty());
    QCOMPARE(v.nozzleMin + v.nozzleMax + v.bedMin + v.bedMax, 0);
    QCOMPARE(of("PLA-S", "Support W", "FFFFFFFFFA0000006666364000000000", none).diameter, std::string("2.85"));
    QVERIFY(of("PLA", "PLA Basic", "FFFFFFFFFA0000000000C07F00000000", none).diameter.empty()); // not a number
    // Erased, or not read in full
    QVERIFY(!of("", "", none, none).usable());
    osc::taganalysis::Report part = bambuReport("PLA", "PLA Basic", none, none);
    part.content = osc::taganalysis::Content::Partial;
    QVERIFY(!osc::filamenttag::tagValues(part, tagTables()).usable());
    for (const auto content : {osc::taganalysis::Content::Unknown, osc::taganalysis::Content::Empty, osc::taganalysis::Content::Ndef}) {
        part.content = content;
        v = osc::filamenttag::tagValues(part, tagTables());
        QVERIFY(!v.usable() && v.brand.empty() && v.problem.isEmpty());
    }
}

void TestCoreLib::tagValuesOpenSpool()
{
    const auto of = [](const char *json) { return osc::filamenttag::tagValues(openSpoolReport(json), tagTables()); };
    // Another program, required fields only
    osc::filamenttag::TagValues v = of(R"({"protocol":"openspool","version":"1.0","type":"PLA","color_hex":"#ff0000",)"
                                       R"("brand":"Generic","min_temp":"190","max_temp":220})");
    QVERIFY(v.usable());
    QCOMPARE(v.brand, std::string("Generic"));
    QCOMPARE(v.material, std::string("PLA"));
    QCOMPARE(v.type, std::string("PLA"));
    QCOMPARE(v.hex, std::string("FF0000"));
    QCOMPARE(v.nozzleMin, 190);
    QCOMPARE(v.nozzleMax, 220);
    QVERIFY(v.detail.empty() && v.color.empty() && v.weight.empty() && v.diameter.empty() && !v.remaining);
    // All fields of OmniSpool; the note stays behind
    v = of(R"({"protocol":"openspool","type":"PLA","color_hex":"00FF0080","brand":"Acme","color_name":"Pink",)"
           R"("material":"PLA+","weight":"750","diameter":"1.75","note":"mine"})");
    QCOMPARE(v.material, std::string("PLA"));
    QCOMPARE(v.detail, std::string("PLA+"));
    QCOMPARE(v.product(), std::string("PLA+"));
    QCOMPARE(v.color, std::string("Pink"));
    QCOMPARE(v.hex, std::string("00FF0080"));
    QCOMPARE(v.rgb(), std::string("00FF00"));
    QCOMPARE(v.weight, std::string("750"));
    QCOMPARE(v.diameter, std::string("1.75"));
    QCOMPARE(v.nozzleMin + v.nozzleMax + v.bedMin + v.bedMax, 0);
    // No type; unusable values stay
    v = of(R"({"protocol":"openspool","material":"PETG","color_hex":"red","weight":"heavy"})");
    QCOMPARE(v.material, std::string("PETG"));
    QVERIFY(v.detail.empty() && v.type.empty() && v.hex.empty());
    QCOMPARE(v.weight, std::string("heavy"));
    QVERIFY(!of(R"({"protocol":"openspool","brand":"Acme"})").usable()); // a brand alone
}

void TestCoreLib::tagValuesOpenPrintTag()
{
    using osc::opt::numberValue;
    using osc::opt::textValue;
    const auto of = [](const osc::opt::Fields &main, const osc::opt::Fields &aux = {}) {
        return osc::filamenttag::tagValues(openPrintTagReport(main, aux), tagTables());
    };
    osc::opt::Fields main{{"brand_name", textValue("Prusament")},
                          {"material_type", textValue("PETG")},
                          {"material_name", textValue("PETG Galaxy Black")},
                          {"primary_color", textValue("#3D3E3D")},
                          {"min_print_temperature", numberValue(240)},
                          {"max_print_temperature", numberValue(260)},
                          {"min_bed_temperature", numberValue(70)},
                          {"max_bed_temperature", numberValue(90)},
                          {"density", numberValue(1.27)},
                          {"filament_diameter", numberValue(1.75)},
                          {osc::opt::WeightField, numberValue(1000)},
                          {osc::opt::EmptySpoolField, numberValue(193)}};
    osc::filamenttag::TagValues v = of(main, {{"consumed_weight", numberValue(785)}});
    QVERIFY(v.usable() && v.problem.isEmpty());
    QCOMPARE(v.brand, std::string("Prusament"));
    QCOMPARE(v.material, std::string("PETG"));
    QCOMPARE(v.color, std::string("PETG Galaxy Black"));
    QCOMPARE(v.hex, std::string("3D3E3D"));
    QCOMPARE(v.nozzleMin, 240);
    QCOMPARE(v.nozzleMax, 260);
    QCOMPARE(v.bedMin, 70);
    QCOMPARE(v.bedMax, 90);
    QCOMPARE(v.density, 1.27);
    QCOMPARE(v.diameter, std::string("1.75"));
    QCOMPARE(v.weight, std::string("1000"));
    QCOMPARE(v.remaining.value_or(-1), 215.0);
    QCOMPARE(v.emptySpool.value_or(-1), 193.0);
    QVERIFY(v.detail.empty() && v.type.empty());
    // Weighed: still the product of its name
    osc::opt::Fields weighed = main;
    weighed["actual_netto_full_weight"] = numberValue(1012);
    v = of(weighed);
    QCOMPARE(v.weight + '|' + v.nominal + '|' + v.packed(), std::string("1012|1000|1000"));
    const osc::filamenttag::Product product{"Prusament", "PETG", "Galaxy Black", "3D3E3D", 1.75, 1000};
    QCOMPARE(int(osc::filamenttag::match(v, product)), int(osc::filamenttag::Match::Certain));
    v.nominal.clear();
    QCOMPARE(int(osc::filamenttag::match(v, product)), int(osc::filamenttag::Match::Proposal));
    // New spool, a refill without a reel
    main[osc::opt::EmptySpoolField] = numberValue(0);
    v = of(main);
    QVERIFY(!v.remaining);
    QCOMPARE(v.emptySpool.value_or(-1), 0.0);
    // Little or impossible
    v = of({{"material_type", textValue("PLA")}, {"max_print_temperature", numberValue(5000)}, {"density", numberValue(-1)},
            {osc::opt::EmptySpoolField, numberValue(-5)}});
    QVERIFY(v.usable() && v.brand.empty() && v.color.empty() && v.hex.empty() && v.weight.empty() && !v.emptySpool);
    QCOMPARE(v.nozzleMax, 0);
    QCOMPARE(v.density, 0.0);
    QVERIFY(!of({{"brand_name", textValue("Acme")}}).usable());
    QVERIFY(!of({}).usable());
    // Not readable: says why
    osc::taganalysis::Report r = openPrintTagReport(main);
    osc::filamenttag::TagTables tables = tagTables();
    tables.openPrintTag = nullptr;
    QVERIFY(!osc::filamenttag::tagValues(r, tables).usable());
    r.type5.blocks.clear();
    v = osc::filamenttag::tagValues(r, tagTables());
    QVERIFY(!v.usable());
    QCOMPARE(v.problem.render(), osc::taganalysis::memoryUnreadText().render());
}

void TestCoreLib::tagValuesTiger()
{
    namespace g = osc::tiger;
    const auto of = [](const g::Data &data, const osc::filamenttag::TagTables &tables = tagTables()) {
        osc::taganalysis::Report r;
        r.content = osc::taganalysis::Content::TigerTag;
        r.tiger = data;
        return osc::filamenttag::tagValues(r, tables);
    };
    g::Data d = tigerFilament();
    osc::filamenttag::TagValues v = of(d);
    QVERIFY(v.usable());
    QVERIFY(v.brand.empty()); // Generic is no maker
    QCOMPARE(v.material, std::string("PLA"));
    QVERIFY(v.detail.empty() && v.color.empty());
    QCOMPARE(v.hex, std::string("123456"));
    QCOMPARE(v.nozzleMin, 200);
    QCOMPARE(v.nozzleMax, 230);
    QCOMPARE(v.bedMin, 50);
    QCOMPARE(v.bedMax, 60);
    QCOMPARE(v.diameter, std::string("1.75"));
    QCOMPARE(v.weight, std::string("1000"));
    QVERIFY(!v.remaining);
    QCOMPARE(int(v.tigerMaterial), 38219);
    QCOMPARE(int(v.tigerAspect), int(g::BasicAspect));
    QCOMPARE(v.tigerProduct, g::NoProduct);
    // Used, with a finish, of a known maker
    d.brand = 30;
    d.aspect1 = 92;
    d.available = 215;
    v = of(d);
    QCOMPARE(v.brand, std::string("Acme"));
    QCOMPARE(v.detail, std::string("PLA Silk"));
    QCOMPARE(int(v.tigerAspect), 92);
    QCOMPARE(v.remaining.value_or(-1), 215.0);
    // A known product, then an unknown one
    d.kind = g::Kind::Plus;
    d.product = 0xABC;
    v = of(d);
    QCOMPARE(v.detail, std::string("PLA Matte"));
    QCOMPARE(v.color, std::string("Night Black"));
    QCOMPARE(v.tigerProduct, 0xABCu);
    QCOMPARE(int(v.tigerBrand), 30);
    d.product = 0xABD;
    v = of(d);
    QCOMPARE(v.detail, std::string("PLA Silk"));
    QVERIFY(v.color.empty());
    QCOMPARE(v.tigerProduct, g::NoProduct);
    // Numbers of no list
    d.kind = g::Kind::Standard;
    d.brand = 31;
    d.material = 1;
    d.aspect1 = 255;
    d.diameter = 5;
    d.unit = 0;
    v = of(d);
    QVERIFY(v.usable() && v.brand.empty() && v.product().empty() && v.diameter.empty() && v.weight.empty());
    QCOMPARE(int(v.tigerMaterial), 0);
    QCOMPARE(int(v.tigerAspect), int(g::BasicAspect));
    // No filament, no data, no tables
    d = tigerFilament();
    osc::filamenttag::TagTables tables = tagTables();
    tables.tiger = nullptr;
    QVERIFY(!of(d, tables).usable());
    d.kind = g::Kind::Init;
    QVERIFY(!of(d).usable());
    QVERIFY(!of(g::parse(tigerResin())).usable());
}

// Own values over those of a list
void TestCoreLib::tagValuesTaken()
{
    osc::openspool::Data data;
    osc::opt::DbValues numbers;
    const auto take = [&](const osc::filamenttag::TagValues &tag) {
        data = {};
        data.colorHex = "ABCDEF";
        data.minTemp = 1;
        data.maxTemp = 2;
        data.weight = "3";
        data.diameter = "4";
        numbers = {};
        numbers.minBed = 5;
        numbers.maxBed = 6;
        numbers.density = 7;
        numbers.emptySpool = 8;
        osc::filamenttag::takeValues(tag, &data, &numbers);
    };
    take({});
    QCOMPARE(data.colorHex, std::string("ABCDEF"));
    QCOMPARE(data.minTemp, 1);
    QCOMPARE(data.maxTemp, 2);
    QCOMPARE(data.weight, std::string("3"));
    QCOMPARE(data.diameter, std::string("4"));
    QCOMPARE(numbers.minBed, 5.0);
    QCOMPARE(numbers.maxBed, 6.0);
    QCOMPARE(numbers.density, 7.0);
    QCOMPARE(numbers.emptySpool, 8.0);
    osc::filamenttag::TagValues tag;
    tag.hex = "11223380";
    tag.nozzleMin = 200;
    tag.nozzleMax = 230;
    tag.bedMax = 60; // the lower one is missing
    tag.weight = "750.4";
    tag.diameter = "2.85";
    tag.density = 1.24;
    tag.emptySpool = 0;
    take(tag);
    QCOMPARE(data.colorHex, std::string("112233"));
    QCOMPARE(data.minTemp, 200);
    QCOMPARE(data.maxTemp, 230);
    QCOMPARE(data.weight, std::string("750")); // whole grams
    QCOMPARE(data.diameter, std::string("2.85"));
    QCOMPARE(numbers.minBed, 60.0);
    QCOMPARE(numbers.maxBed, 60.0);
    QCOMPARE(numbers.density, 1.24);
    QCOMPARE(numbers.emptySpool, 0.0);
    // Nonsense stays visible, the form refuses it
    for (const char *weight : {"heavy", "0", "1e9"}) {
        tag.weight = weight;
        take(tag);
        QCOMPARE(data.weight, std::string(weight));
    }
    // A spool has one value for both ends
    osc::filamenttag::SpoolValues spool;
    spool.brand = "Acme";
    spool.hex = "010203";
    spool.nozzle = 215;
    spool.bed = 55;
    tag = osc::filamenttag::tagValues(spool);
    QCOMPARE(tag.brand, std::string("Acme"));
    take(tag);
    QCOMPARE(data.colorHex, std::string("010203"));
    QCOMPARE(data.minTemp, 215);
    QCOMPARE(data.maxTemp, 215);
    QCOMPARE(numbers.minBed, 55.0);
    QCOMPARE(data.weight, std::string("3"));
}

void TestCoreLib::productMatch_data()
{
    using osc::filamenttag::Match;
    // brand|material|detail|name|color|diameter|weight
    QTest::addColumn<QString>("tag");
    // brand|material|name|color|diameter|weight
    QTest::addColumn<QString>("product");
    QTest::addColumn<int>("expected");
    const int none = int(Match::None), proposal = int(Match::Proposal), certain = int(Match::Certain);
    const QString matte = u"Bambu Lab|PLA|PLA Matte||000000FF|1.75|1000"_s, basic = u"Bambu Lab|PLA|PLA Basic||000000FF|1.75|1000"_s,
                  named = u"Prusament|PETG||Galaxy Black|3D3E3D|1.75|1000"_s, silk = u"Acme|PLA|PLA Silk|Red|FF0000||"_s;
    // Tags without a color name
    QTest::newRow("finish in the name") << matte << u"Bambu Lab|PLA|Matte Charcoal|000000|1.75|1000"_s << certain;
    QTest::newRow("finish missing") << matte << u"Bambu Lab|PLA|Black|000000|1.75|1000"_s << proposal;
    QTest::newRow("brand spelled apart") << matte << u"bambu-LAB|pla|Matte Charcoal|#000000|1.75|1000"_s << certain;
    QTest::newRow("other brand") << matte << u"Bambu|PLA|Matte Charcoal|000000|1.75|1000"_s << none;
    QTest::newRow("other material") << matte << u"Bambu Lab|PETG|Matte Charcoal|000000|1.75|1000"_s << none;
    QTest::newRow("material as the detail") << matte << u"Bambu Lab|PLA Matte|Charcoal|000000|1.75|1000"_s << certain;
    QTest::newRow("other color") << matte << u"Bambu Lab|PLA|Matte Ivory|FFFFFF|1.75|1000"_s << none;
    QTest::newRow("Basic is ignored") << basic << u"Bambu Lab|PLA|Black|000000|1.75|1000"_s << certain;
    QTest::newRow("another finish") << basic << u"Bambu Lab|PLA|Matte Charcoal|000000|1.75|1000"_s << proposal;
    QTest::newRow("made from the tag") << basic << u"Bambu Lab|PLA|PLA Basic|000000|1.75|1000"_s << certain;
    QTest::newRow("no name at all") << basic << u"Bambu Lab|PLA||000000|1.75|1000"_s << certain;
    QTest::newRow("several colors") << basic << u"Bambu Lab|PLA|Night|000000,FF0000|1.75|1000"_s << proposal;
    QTest::newRow("transparent product") << basic << u"Bambu Lab|PLA|Clear|00000000|1.75|1000"_s << none;
    QTest::newRow("transparent tag") << u"Bambu Lab|PETG|PETG Translucent||00000000|1.75|1000"_s
                                     << u"Bambu Lab|PETG|Translucent Clear|000000|1.75|1000"_s << none;
    QTest::newRow("more exact material") << u"Bambu Lab|PA-GF|PA6-GF||000000FF|1.75|1000"_s
                                         << u"Bambu Lab|PA6-GF|Black|000000|1.75|1000"_s << certain;
    // Sizes
    QTest::newRow("other weight") << basic << u"Bambu Lab|PLA|Black|000000|1.75|250"_s << proposal;
    QTest::newRow("a gram less") << basic << u"Bambu Lab|PLA|Black|000000|1.75|999"_s << certain;
    QTest::newRow("two grams less") << basic << u"Bambu Lab|PLA|Black|000000|1.75|998"_s << proposal;
    QTest::newRow("other diameter") << basic << u"Bambu Lab|PLA|Black|000000|2.85|1000"_s << proposal;
    QTest::newRow("a hundredth more") << basic << u"Bambu Lab|PLA|Black|000000|1.76|1000"_s << certain;
    QTest::newRow("product without sizes") << basic << u"Bambu Lab|PLA|Black|000000|0|0"_s << certain;
    QTest::newRow("tag without sizes") << u"Bambu Lab|PLA|PLA Basic||000000FF||"_s << u"Bambu Lab|PLA|Black|000000|2.85|250"_s << certain;
    QTest::newRow("no number") << u"Bambu Lab|PLA|PLA Basic||000000FF|thin|heavy"_s
                               << u"Bambu Lab|PLA|Black|000000|2.85|250"_s << certain;
    // Finish and name unknown: every finish fits
    const QString plain = u"Bambu Lab|PLA|||000000||"_s;
    QTest::newRow("no finish told") << plain << u"Bambu Lab|PLA|Black|000000|1.75|1000"_s << certain;
    QTest::newRow("no finish told, finish") << plain << u"Bambu Lab|PLA|Matte Charcoal|000000|1.75|1000"_s << certain;
    QTest::newRow("8 digits") << u"Acme|PETG|||00FFFF||"_s << u"Acme|PETG|Clear|00FFFFFF|0|0"_s << none;
    // Tags with a color name
    QTest::newRow("same name") << named << u"Prusament|PETG|galaxy black|3D3E3D|1.75|1000"_s << certain;
    QTest::newRow("material in the name") << named << u"Prusament|PETG|PETG Galaxy Black|3D3E3D|1.75|1000"_s << certain;
    QTest::newRow("material in the tag's name") << u"Prusament|PETG||PETG Galaxy Black|3D3E3D||"_s
                                                << u"Prusament|PETG|Galaxy Black|3D3E3D|1.75|1000"_s << certain;
    QTest::newRow("accents") << u"Acme|PLA||Gr\u00FCn|||"_s << u"Acme|PLA|Grun||0|0"_s << certain;
    QTest::newRow("other shade") << named << u"Prusament|PETG|Galaxy Black|101010|1.75|1000"_s << certain;
    QTest::newRow("only the color") << named << u"Prusament|PETG|My black|3D3E3D|1.75|1000"_s << proposal;
    QTest::newRow("neither") << named << u"Prusament|PETG|My black|101010|1.75|1000"_s << none;
    QTest::newRow("name and other weight") << named << u"Prusament|PETG|Galaxy Black|3D3E3D|1.75|2000"_s << proposal;
    QTest::newRow("finish and name") << silk << u"Acme|PLA|Silk Red|FF0000|0|0"_s << certain;
    QTest::newRow("finish as the material") << silk << u"Acme|PLA Silk|Red|FF0000|0|0"_s << certain;
    QTest::newRow("name without the finish") << silk << u"Acme|PLA|Red|FF0000|0|0"_s << proposal;
    QTest::newRow("PLA+") << u"Acme|PLA|PLA+|Red|FF0000||"_s << u"Acme|PLA+|Red|FF0000|0|0"_s << certain;
    QTest::newRow("PLA+ is not PLA") << u"Acme|PLA|PLA+|Red|FF0000||"_s << u"Acme|PLA|Red|FF0000|0|0"_s << proposal;
    // Without a brand
    QTest::newRow("no brand") << u"|PLA||Red|FF0000||"_s << u"|PLA|Red|FF0000|0|0"_s << certain;
    QTest::newRow("Generic") << u"Generic|PLA||Red|FF0000||"_s << u"|PLA|Red|FF0000|0|0"_s << certain;
    QTest::newRow("Generic and a maker") << u"Generic|PLA||Red|FF0000||"_s << u"Acme|PLA|Red|FF0000|0|0"_s << none;
    QTest::newRow("nothing on the tag") << u"||||||"_s << u"|||||"_s << none;
}

void TestCoreLib::productMatch()
{
    QFETCH(const QString, tag);
    QFETCH(const QString, product);
    QFETCH(const int, expected);
    const QStringList t = tag.split(u'|'), p = product.split(u'|');
    osc::filamenttag::TagValues values;
    values.brand = t[0].toStdString();
    values.material = t[1].toStdString();
    values.detail = t[2].toStdString();
    values.color = t[3].toStdString();
    values.hex = t[4].toStdString();
    values.diameter = t[5].toStdString();
    values.weight = t[6].toStdString();
    const osc::filamenttag::Product other{p[0].toStdString(), p[1].toStdString(), p[2].toStdString(), p[3].toStdString(),
                                          p[4].toDouble(), p[5].toDouble()};
    QCOMPARE(int(osc::filamenttag::match(values, other)), expected);
}

void TestCoreLib::onlyCertain()
{
    using osc::filamenttag::Match;
    const auto of = [](std::initializer_list<Match> matches) {
        osc::filamenttag::OnlyCertain found;
        int id = 0;
        for (const Match match : matches)
            found.add(id++, match);
        return found.id();
    };
    QCOMPARE(of({}), -1);
    QCOMPARE(of({Match::None, Match::Proposal}), -1);
    QCOMPARE(of({Match::Proposal, Match::Certain, Match::None}), 1);
    QCOMPARE(of({Match::Certain, Match::Certain}), -1);
    QCOMPARE(of({Match::Certain, Match::Certain, Match::Certain}), -1);
    using osc::filamenttag::sameBrand;
    QVERIFY(sameBrand("Bambu Lab", "bambulab"));
    QVERIFY(sameBrand("add:north", "Add:North"));
    QVERIFY(sameBrand("generic", ""));
    QVERIFY(!sameBrand("Acme", ""));
    QVERIFY(!sameBrand("Acme", "Acme 3D"));
}

void TestCoreLib::urlEncoding()
{
    QCOMPARE(osc::percentEncoded(""), std::string());
    QCOMPARE(osc::percentEncoded("aZ09-._~"), std::string("aZ09-._~"));
    QCOMPARE(osc::percentEncoded("Bambu Lab"), std::string("Bambu%20Lab"));
    QCOMPARE(osc::percentEncoded("Gr\u00FCn"), std::string("Gr%C3%BCn"));
    QCOMPARE(osc::percentEncoded("a&b=c+d%e#f?g/h\"\n"), std::string("a%26b%3Dc%2Bd%25e%23f%3Fg%2Fh%22%0A"));
    // The app sends it through QUrl
    const std::string text = "Gr\u00FCn & Co+ 50 % #1/2?=\"x\"";
    QUrl url(u"http://h/a"_s);
    url.setQuery(QString::fromStdString("query=" + osc::percentEncoded(text) + "&limit=100"));
    QCOMPARE(QUrlQuery(url).queryItemValue(u"query"_s, QUrl::FullyDecoded).toStdString(), text);
    QCOMPARE(QUrlQuery(url).queryItemValue(u"limit"_s), u"100"_s);
}

void TestCoreLib::catalogEntries()
{
    const osc::spoolman::Parser parser = SpoolmanClient::parser();
    std::vector<osc::spoolman::Filament> list;
    QVERIFY(parser.catalog(MatteCatalog, &list));
    QCOMPARE(list.size(), std::size_t(2));
    const osc::spoolman::Filament &matte = list.front();
    QCOMPARE(matte.id, 0);
    QCOMPARE(matte.externalId, std::string("matte"));
    QCOMPARE(matte.vendor, std::string("Bambu Lab"));
    QCOMPARE(matte.name, std::string("Matte Charcoal"));
    QCOMPARE(matte.material, std::string("PLA"));
    QCOMPARE(matte.colorHex, std::string("000000"));
    QCOMPARE(matte.values.density, 1.31);
    QCOMPARE(matte.values.weight, 1000.0);
    QCOMPARE(matte.values.diameter, 1.75);
    QCOMPARE(matte.values.extruderTemp, 220);
    QCOMPARE(matte.values.bedTemp, 60);
    QCOMPARE(matte.values.emptySpool.value_or(-1), 250.0);
    QVERIFY(!list.back().values.emptySpool && list.back().values.bedTemp == 0);
    // Colors: several need a direction
    const auto colorOf = [&](const char *json) {
        const bool good = parser.catalog(json, &list) && list.size() == 1;
        return good ? list.front().colorHex + '|' + list.front().colorDirection : std::string("bad");
    };
    QCOMPARE(colorOf(R"([{"color_hexes":["#ff0000","00FF00"],"multi_color_direction":"coaxial"}])"),
             std::string("FF0000,00FF00|coaxial"));
    QCOMPARE(colorOf(R"([{"color_hexes":["ff0000","00FF00"]}])"), std::string("|"));
    QCOMPARE(colorOf(R"([{"color_hexes":["red","00FF00"],"multi_color_direction":"coaxial"}])"), std::string("|"));
    QCOMPARE(colorOf(R"([{"color_hexes":"ff0000,00ff00","multi_color_direction":"coaxial"}])"), std::string("|"));
    QCOMPARE(colorOf(R"([{"color_hex":"red"}])"), std::string("|"));
    QCOMPARE(colorOf(R"([{"color_hex":"11223344"}])"), std::string("11223344|"));
    // Odd values are left out
    QVERIFY(parser.catalog(R"([{"id":5,"name":null,"material":["PLA"],"density":"1.2","weight":-1,
        "spool_weight":-5}])", &list));
    QVERIFY(list.front().externalId.empty() && list.front().name.empty() && list.front().material.empty());
    QVERIFY(list.front().values.density == 0 && list.front().values.weight == 0 && !list.front().values.emptySpool);
    for (const char *bad : {"", "{}", "[1]", "[{},[]]", "[{"}) {
        QVERIFY2(!parser.catalog(bad, &list), bad);
        QVERIFY(list.empty());
    }
    // Filaments of Spoolman tell where they come from
    QVERIFY(parser.filaments(R"([{"id":7,"vendor":{"id":3,"name":"Acme"},"external_id":"x"},
        {"id":8,"external_id":5}])", &list));
    QCOMPARE(list.front().vendorId, 3);
    QCOMPARE(list.front().externalId, std::string("x"));
    QVERIFY(list.back().vendorId == 0 && list.back().externalId.empty());
}

// First what is in Spoolman, then new ones
void TestCoreLib::newSpoolOffers()
{
    SmallSpoolman server;
    server.vendors = jsonArray(R"([{"id":1,"name":"Bambu Lab"}])");
    server.filaments = jsonArray(R"([
        {"id":7,"vendor_id":1,"name":"Matte Charcoal","material":"PLA","color_hex":"000000","weight":1000,
         "diameter":1.75},
        {"id":8,"vendor_id":1,"name":"Black","material":"PLA","color_hex":"000000","weight":1000,"diameter":1.75},
        {"id":9,"vendor_id":1,"name":"Black","material":"PETG","color_hex":"000000"}])");
    server.spools = jsonArray(R"([{"id":40,"filament_id":7,"remaining_weight":812},
        {"id":41,"filament_id":7,"archived":true},{"id":42,"filament_id":7,"tags":[{"uid":"AABB"}]},
        {"id":43,"filament_id":8}])");
    server.catalog = jsonArray(MatteCatalog);
    server.materials = jsonArray(Materials);
    SpoolFlow::Outcome o = offerFor(&server, matteTag());
    QVERIFY(o.ok() && o.message.isEmpty() && o.spools.empty() && o.filaments.empty());
    QCOMPARE(server.lines, QStringList({u"GET /info"_s, u"GET /spool?allow_archived=true"_s, u"GET /filament"_s,
                                        QString::fromLatin1(Searched)}));
    QVERIFY(server.posted.isEmpty());
    // Free spools, of the certain filament first
    QCOMPARE(rowsOf(o.offer), QStringList({u"*filament 7: Matte Charcoal"_s, u"filament 8: Black"_s,
                                           u"spool 40: Matte Charcoal"_s, u"spool 43: Black"_s}));
    QCOMPARE(o.offer.uid, std::string("04A1B2C3"));
    QCOMPARE(o.offer.tag.detail, std::string("PLA Matte"));
    QCOMPARE(o.offer.lastSpool, 43);
    QCOMPARE(o.offer.lastFilament, 9);
    QCOMPARE(o.offer.filaments.size(), std::size_t(3));
    QVERIFY(o.offer.problem.isEmpty());
    QCOMPARE(o.offer.choices.at(2).spool.remainingWeight.value_or(-1), 812.0);
    QCOMPARE(osc::spoolman::choiceName(o.offer.choices.front(), true), std::string("Bambu Lab PLA Matte Charcoal"));
    // Two that fit as well: nothing is chosen
    server.filaments.append(jsonObject(R"({"id":10,"vendor_id":1,"name":"PLA Matte","material":"PLA",
        "color_hex":"000000"})"));
    o = offerFor(&server, matteTag());
    QCOMPARE(rowsOf(o.offer), QStringList({u"filament 7: Matte Charcoal"_s, u"filament 10: PLA Matte"_s,
                                           u"filament 8: Black"_s, u"spool 40: Matte Charcoal"_s,
                                           u"spool 43: Black"_s}));
    // Imported once, renamed since
    server.filaments = jsonArray(R"([{"id":7,"vendor_id":1,"name":"My black","material":"PLA","color_hex":"111111",
        "external_id":"matte"}])");
    server.spools = {};
    o = offerFor(&server, matteTag());
    QCOMPARE(rowsOf(o.offer), QStringList{u"*filament 7: My black"_s});
    // Another shade, or the material in front
    server.catalog = jsonArray(R"([{"id":"galaxy","manufacturer":"Acme","name":"Galaxy Black","material":"PETG",
        "density":1.27,"weight":1000,"diameter":1.75,"color_hex":"3D3E3D"}])");
    for (const char *name : {"Galaxy Black", "PETG Galaxy Black"}) {
        server.filaments = jsonArray(R"([{"id":7,"vendor_id":2,"material":"PETG","color_hex":"101010","weight":1000}])");
        server.vendors = jsonArray(R"([{"id":2,"name":"Acme"}])");
        QJsonObject filament = server.filaments.first().toObject();
        filament.insert("name"_L1, QString::fromLatin1(name));
        server.filaments[0] = filament;
        o = offerFor(&server, tagOf("Acme", "PETG", "", "Galaxy Black", "3D3E3D"));
        QCOMPARE(rowsOf(o.offer), QStringList{u"*filament 7: %1"_s.arg(QString::fromLatin1(name))});
    }
    // Neither is certain; the tag's own comes last
    server.filaments = {};
    server.catalog = jsonArray(R"([{"id":"traffic","manufacturer":"Acme","name":"Traffic Red","material":"PLA",
        "density":1.2,"weight":1000,"diameter":1.75,"color_hex":"FF0000"}])");
    const osc::filamenttag::TagValues red = tagOf("Acme", "PLA", "", "My red", "FF0000");
    o = offerFor(&server, red);
    QCOMPARE(rowsOf(o.offer), QStringList({u"new: Traffic Red"_s, u"new: My red"_s}));
    QCOMPARE(server.lines.last(), u"GET /external/material"_s);
    QCOMPARE(o.offer.choices.front().filament.externalId, std::string("traffic"));
    QCOMPARE(o.offer.choices.back().filament.values.density, 1.24);
    server.materials = {};
    o = offerFor(&server, red);
    QCOMPARE(rowsOf(o.offer), QStringList{u"new: Traffic Red"_s});
    QVERIFY(o.offer.problem.isEmpty());
}

// The other side of a known spool
void TestCoreLib::newSpoolSecondTag()
{
    SmallSpoolman server;
    server.vendors = jsonArray(R"([{"id":1,"name":"Bambu Lab"}])");
    server.filaments = jsonArray(R"([
        {"id":7,"vendor_id":1,"name":"Matte Charcoal","material":"PLA","color_hex":"000000"},
        {"id":9,"vendor_id":1,"name":"Black","material":"PETG","color_hex":"000000"}])");
    server.spools = jsonArray(R"([{"id":42,"filament_id":7,"tags":[{"uid":"AA01"}]},{"id":43,"filament_id":7},
        {"id":44,"filament_id":7,"tags":[{"uid":"AA02"},{"uid":"AA03"}]},
        {"id":45,"filament_id":7,"tags":[{"uid":"AA04"}],"archived":true},
        {"id":46,"filament_id":9,"tags":[{"uid":"AA05"}]}])");
    osc::filamenttag::TagValues tag = matteTag();
    QCOMPARE(rowsOf(offerFor(&server, tag).offer),
             QStringList({u"*filament 7: Matte Charcoal"_s, u"spool 43: Matte Charcoal"_s}));
    tag.twoTags = true;
    Offer offer = offerFor(&server, tag).offer;
    QCOMPARE(rowsOf(offer), QStringList({u"filament 7: Matte Charcoal"_s, u"spool 43: Matte Charcoal"_s,
                                         u"spool 42: Matte Charcoal"_s}));
    QCOMPARE(offer.problem.render(), std::string("Bambu Lab spools have two tags. If this is the second one, choose "
                                                 "its spool, else the filament."));
    // Another filament, by hand
    const std::vector<Choice> other = osc::spoolman::choicesOf(offer, offer.filaments.front());
    QCOMPARE(offer.filaments.front().id, 9);
    QCOMPARE(other.size(), std::size_t(2));
    QCOMPARE(other.back().spool.id, 46);
    // It keeps the first one
    const SpoolFlow::Outcome o = createFrom(&server, offer, offer.choices.back(), 1000);
    QVERIFY(o.ok());
    QCOMPARE(o.message.render(), std::string("Tag 04A1B2C3 linked to spool 42."));
    QCOMPARE(server.spools.size(), 5);
    QVERIFY(server.tagsOf(42).contains("AA01"_L1) && server.tagsOf(42).contains("04A1B2C3"_L1));
    // No such spool: nothing to ask
    server.spools = jsonArray(R"([{"id":46,"filament_id":9,"tags":[{"uid":"AA05"}]}])");
    offer = offerFor(&server, tag).offer;
    QCOMPARE(rowsOf(offer), QStringList{u"*filament 7: Matte Charcoal"_s});
    QVERIFY(offer.problem.isEmpty());
}

// Same name and size: the number differs
void TestCoreLib::newSpoolTwins()
{
    SmallSpoolman server;
    server.vendors = jsonArray(R"([{"id":1,"name":"Acme"}])");
    server.filaments = jsonArray(R"([
        {"id":2,"vendor_id":1,"name":"Moss","material":"PETG","color_hex":"1B7A3E","weight":1000,"diameter":1.75},
        {"id":5,"vendor_id":1,"name":"Moss","material":"PETG","color_hex":"1B7A3E","weight":750,"diameter":1.75},
        {"id":9,"vendor_id":1,"name":"moss","material":"PETG","color_hex":"1C7A3E","weight":1000,"diameter":1.75}])");
    server.spools = jsonArray(R"([{"id":40,"filament_id":9}])");
    const osc::filamenttag::TagValues tag = tagOf("Acme", "PETG", "", "Moss", "1B7A3E");
    QCOMPARE(rowsOf(offerFor(&server, tag).offer),
             QStringList({u"filament 2: Moss, 1000 g, #2"_s, u"filament 9: moss, 1000 g, #9"_s,
                          u"filament 5: Moss, 750 g"_s, u"spool 40: moss, 1000 g, #9"_s}));
    server.filaments = server.spools = {};
    server.catalog = jsonArray(R"([
        {"id":"a","manufacturer":"Acme","name":"Moss","material":"PETG","density":1.27,"weight":1000,"diameter":1.75,
         "color_hex":"1b7a3e"},
        {"id":"b","manufacturer":"Acme","name":"Moss","material":"PETG","density":1.27,"weight":1000,"diameter":1.75,
         "color_hex":"445566"}])");
    QCOMPARE(rowsOf(offerFor(&server, tag).offer), QStringList({u"new: Moss, #1B7A3E"_s, u"new: Moss, #445566"_s}));
}

void TestCoreLib::searchFilaments_data()
{
    QTest::addColumn<QString>("text");
    QTest::addColumn<QList<int>>("found"); // places
    QTest::newRow("nothing typed") << QString() << QList<int>{0, 1, 2};
    QTest::newRow("only spaces") << u"  "_s << QList<int>{0, 1, 2};
    QTest::newRow("name") << u"moss"_s << QList<int>{0, 1};
    QTest::newRow("name and weight") << u"250 moss"_s << QList<int>{0};
    QTest::newRow("as shown") << u"Acme PETG Moss, 250 g"_s << QList<int>{};
    QTest::newRow("number") << u"#25"_s << QList<int>{2};
    QTest::newRow("accent") << u"grun"_s << QList<int>{2};
    QTest::newRow("neither") << u"moss abs"_s << QList<int>{};
}

void TestCoreLib::searchFilaments()
{
    QFETCH(QString, text);
    QFETCH(QList<int>, found);
    const auto filament = [](int id, const char *vendor, const char *material, const char *name, double weight) {
        osc::spoolman::Filament f;
        f.id = id;
        f.vendor = vendor;
        f.material = material;
        f.name = name;
        f.values.weight = weight;
        return f;
    };
    const std::vector<int> places = osc::spoolman::searchFilaments(
        {filament(3, "Acme", "PETG", "Moss", 250), filament(4, "Acme", "PETG", "Moss", 1000),
         filament(25, "Zeta", "ABS", "Gr\xC3\xBCn", 0)}, text.toStdString());
    QCOMPARE(QList<int>(places.begin(), places.end()), found);
}

void TestCoreLib::newSpoolSizes()
{
    SmallSpoolman server;
    server.vendors = jsonArray(R"([{"id":1,"name":"Bambu Lab"}])");
    server.filaments = jsonArray(R"([
        {"id":7,"vendor_id":1,"name":"Matte Charcoal","material":"PLA","color_hex":"000000","weight":1000,
         "diameter":1.75,"external_id":"matte"}])");
    server.spools = jsonArray(R"([{"id":40,"filament_id":7}])");
    server.catalog = jsonArray(MatteCatalog);
    server.materials = jsonArray(Materials);
    // Only the weight differs: both ways, none chosen
    SpoolFlow::Outcome o = offerFor(&server, matteTag("250"));
    QCOMPARE(rowsOf(o.offer), QStringList({u"filament 7: Matte Charcoal, 1000 g"_s,
                                           u"spool 40: Matte Charcoal, 1000 g"_s, u"new: Matte Charcoal, 250 g"_s}));
    QCOMPARE(server.lines.last(), QString::fromLatin1(Searched)); // the entry has the density
    const osc::spoolman::Filament small = o.offer.choices.back().filament;
    QVERIFY(small.externalId.empty() && !small.values.emptySpool); // of the 1000 g reel
    QCOMPARE(small.values.weight, 250.0);
    QCOMPARE(small.values.density, 1.31);
    QCOMPARE(osc::spoolman::startWeight(o.offer, o.offer.choices.front()), 250.0);
    // A spool may have its own weight
    server.spools = jsonArray(R"([{"id":40,"filament_id":7,"initial_weight":250}])");
    o = offerFor(&server, matteTag("250"));
    QCOMPARE(rowsOf(o.offer), QStringList({u"filament 7: Matte Charcoal, 1000 g"_s,
                                           u"spool 40: Matte Charcoal, 250 g"_s, u"new: Matte Charcoal, 250 g"_s}));
    server.spools = jsonArray(R"([{"id":40,"filament_id":7}])");
    // A gram less is the same package
    o = offerFor(&server, matteTag("999"));
    QCOMPARE(rowsOf(o.offer), QStringList({u"*filament 7: Matte Charcoal"_s, u"spool 40: Matte Charcoal"_s}));
    // No weight on the tag: also another package
    QJsonObject large = server.catalog.first().toObject();
    large.insert("id"_L1, u"large"_s);
    large.insert("weight"_L1, 2000);
    server.catalog.append(large);
    o = offerFor(&server, matteTag(""));
    QCOMPARE(rowsOf(o.offer), QStringList({u"*filament 7: Matte Charcoal, 1000 g"_s,
                                           u"spool 40: Matte Charcoal, 1000 g"_s, u"new: Matte Charcoal, 2000 g"_s}));
    QCOMPARE(osc::spoolman::choiceName(o.offer.choices.back(), true),
             std::string("Bambu Lab PLA Matte Charcoal, 2000 g"));
    QCOMPARE(osc::spoolman::startWeight(o.offer, o.offer.choices.back()), 2000.0);
    // Two reels of one filament: which is unknown
    server.filaments = server.spools = {};
    server.catalog = jsonArray(R"([
        {"id":"red_c","manufacturer":"Acme","name":"Red","material":"PLA","density":1.2,"weight":1000,"diameter":1.75,
         "spool_weight":265},
        {"id":"red_p","manufacturer":"Acme","name":"Red","material":"PLA","density":1.2,"weight":1000,"diameter":1.75,
         "spool_weight":600}])");
    const osc::filamenttag::TagValues red = tagOf("Acme", "PLA", "", "Red", "FF0000", "", "");
    o = offerFor(&server, red);
    QCOMPARE(rowsOf(o.offer), QStringList{u"*new: Red"_s});
    QVERIFY(o.offer.choices.front().filament.externalId.empty() && !o.offer.choices.front().filament.values.emptySpool);
    server.catalog.append(jsonObject(R"({"id":"red_2300","manufacturer":"Acme","name":"Red","material":"PLA",
        "density":1.2,"weight":2300,"diameter":1.75,"spool_weight":600})"));
    server.catalog.append(jsonObject(R"({"id":"red_285","manufacturer":"Acme","name":"Red","material":"PLA",
        "density":1.2,"weight":1000,"diameter":2.85})"));
    o = offerFor(&server, red);
    QCOMPARE(rowsOf(o.offer), QStringList({u"new: Red, 1000 g, 1.75 mm"_s, u"new: Red, 2300 g, 1.75 mm"_s,
                                           u"new: Red, 1000 g, 2.85 mm"_s}));
    QCOMPARE(o.offer.choices.at(1).filament.externalId, std::string("red_2300"));
    // Weights out of range count as not given
    osc::spoolman::Choice choice;
    Offer offer;
    offer.tag.weight = "99999";
    QCOMPARE(osc::spoolman::startWeight(offer, choice), 0.0);
    choice.filament.values.weight = 750;
    QCOMPARE(osc::spoolman::startWeight(offer, choice), 750.0);
    for (const char *weight : {"", "heavy", "0", "-5"}) {
        offer.tag.weight = weight;
        QCOMPARE(osc::spoolman::startWeight(offer, choice), 750.0);
    }
    QCOMPARE(osc::spoolman::choiceName({}, false), std::string());
}

// Its fields, if no list knows the filament
void TestCoreLib::newSpoolFromTag()
{
    SmallSpoolman server;
    server.materials = jsonArray(Materials);
    const auto only = [&server](const osc::filamenttag::TagValues &tag) {
        const SpoolFlow::Outcome o = offerFor(&server, tag);
        const bool one = o.ok() && o.offer.choices.size() == 1 && o.offer.chosen == 0
            && o.offer.choices.front().kind == Choice::Kind::New;
        return one ? o.offer.choices.front().filament : osc::spoolman::Filament();
    };
    osc::filamenttag::TagValues tag = matteTag();
    tag.nozzleMin = 190;
    tag.nozzleMax = 230;
    tag.bedMin = 45;
    osc::spoolman::Filament f = only(tag);
    QCOMPARE(f.id, 0);
    QCOMPARE(f.vendor, std::string("Bambu Lab"));
    QCOMPARE(f.material, std::string("PLA"));
    QCOMPARE(f.name, std::string("PLA Matte"));
    QCOMPARE(f.colorHex, std::string("000000"));
    QCOMPARE(f.values.extruderTemp, 230);
    QCOMPARE(f.values.bedTemp, 45);
    QCOMPARE(f.values.density, 1.24);
    QCOMPARE(f.values.weight, 1000.0);
    QCOMPARE(f.values.diameter, 1.75);
    QVERIFY(!f.values.emptySpool && f.externalId.empty());
    // The next tag finds it by its finish
    f = only(tagOf("Acme", "PLA", "PLA+", "Red", "FF0000"));
    QCOMPARE(f.material, std::string("PLA+"));
    QCOMPARE(f.name, std::string("Red"));
    f = only(tagOf("Acme", "PLA", "PLA Silk", "Silk Red", "FF0000"));
    QCOMPARE(f.material, std::string("PLA"));
    QCOMPARE(f.name, std::string("Silk Red"));
    // A series is no material
    const osc::filamenttag::TagValues series = tagOf("Acme", "PLA", "PolyTerra", "Red", "FF0000");
    f = only(series);
    QCOMPARE(f.material, std::string("PLA"));
    QCOMPARE(f.name, std::string("PolyTerra Red"));
    QCOMPARE(int(osc::filamenttag::match(series, {f.vendor, f.material, f.name, f.colorHex, 1.75, 1000})),
             int(osc::filamenttag::Match::Certain));
    // Transparent, no brand
    f = only(tagOf("Generic", "PLA", "", "", "FF000000"));
    QVERIFY(f.values.density > 0 && f.vendor.empty() && f.colorHex.empty() && f.name.empty());
    QVERIFY(server.lines.filter(u"search"_s).isEmpty());
    // Spoolman takes 64 letters
    std::string longName;
    for (int i = 0; i < 70; ++i)
        longName += "\u00FC";
    f = only(tagOf(std::string(70, 'x').c_str(), "PLA", "", longName.c_str(), "FF0000"));
    QCOMPARE(f.vendor, std::string(64, 'x'));
    QCOMPARE(f.name, longName.substr(0, 128));
}

void TestCoreLib::newSpoolDensity_data()
{
    QTest::addColumn<QByteArray>("material");
    QTest::addColumn<QByteArray>("detail");
    QTest::addColumn<double>("density");
    QTest::addColumn<QByteArray>("diameter");
    QTest::addColumn<double>("expected"); // 0: cannot be created
    QTest::addColumn<bool>("asks");
    const QByteArray thin = "1.75"_ba;
    QTest::newRow("material") << "PLA"_ba << ""_ba << 0.0 << thin << 1.24 << true;
    QTest::newRow("small letters") << "pla"_ba << ""_ba << 0.0 << thin << 1.24 << true;
    QTest::newRow("detail first") << "PLA"_ba << "PLA+"_ba << 0.0 << thin << 1.26 << true;
    QTest::newRow("detail unknown") << "PLA"_ba << "PLA Matte"_ba << 0.0 << thin << 1.24 << true;
    QTest::newRow("only a detail") << ""_ba << "PLA+"_ba << 0.0 << thin << 1.26 << true;
    QTest::newRow("in brackets") << "TPU"_ba << ""_ba << 0.0 << thin << 1.21 << true;
    QTest::newRow("part of a name") << "Flexible"_ba << ""_ba << 0.0 << thin << 0.0 << true;
    QTest::newRow("unknown") << "PA6-GF"_ba << ""_ba << 0.0 << thin << 0.0 << true;
    QTest::newRow("list out of range") << "Odd"_ba << ""_ba << 0.0 << thin << 0.0 << true;
    QTest::newRow("on the tag") << "PLA"_ba << ""_ba << 1.3 << thin << 1.3 << false;
    QTest::newRow("tag, other material") << "PA6-GF"_ba << ""_ba << 1.3 << thin << 1.3 << false;
    QTest::newRow("tag out of range") << "PLA"_ba << ""_ba << 12.0 << thin << 1.24 << true;
    QTest::newRow("no diameter") << "PLA"_ba << ""_ba << 0.0 << ""_ba << 0.0 << false;
    QTest::newRow("diameter too large") << "PLA"_ba << ""_ba << 1.3 << "7"_ba << 0.0 << false;
    QTest::newRow("diameter too small") << "PLA"_ba << ""_ba << 1.3 << "0.4"_ba << 0.0 << false;
    QTest::newRow("diameter no number") << "PLA"_ba << ""_ba << 1.3 << "thin"_ba << 0.0 << false;
}

void TestCoreLib::newSpoolDensity()
{
    QFETCH(const QByteArray, material);
    QFETCH(const QByteArray, detail);
    QFETCH(const double, density);
    QFETCH(const QByteArray, diameter);
    QFETCH(const double, expected);
    QFETCH(const bool, asks);
    SmallSpoolman server;
    server.materials = jsonArray(Materials);
    osc::filamenttag::TagValues tag = tagOf("", material.constData(), detail.constData(), "Red", "FF0000", "1000",
                                            diameter.constData());
    tag.density = density;
    const Offer offer = offerFor(&server, tag).offer;
    QCOMPARE(server.lines.contains("GET /external/material"_L1), asks);
    QCOMPARE(offer.choices.size(), std::size_t(expected > 0 ? 1 : 0));
    QCOMPARE(offer.problem.render(), expected > 0 ? std::string()
        : std::string("Density or diameter of this filament is unknown, and Spoolman needs both for a new one. "
                      "Choose another filament or create it in Spoolman first."));
    if (expected > 0)
        QCOMPARE(offer.choices.front().filament.values.density, expected);
    else
        QCOMPARE(offer.chosen, -1);
}

// Page by page, with loose spelling
void TestCoreLib::newSpoolSearches()
{
    SmallSpoolman server;
    server.catalog = jsonArray(MatteCatalog);
    osc::filamenttag::TagValues tag = matteTag();
    tag.brand = "BambuLab";
    Offer offer = offerFor(&server, tag).offer;
    QCOMPARE(server.lines.last(), QString::fromLatin1(Searched));
    QCOMPARE(rowsOf(offer), QStringList{u"*new: Matte Charcoal"_s});
    QCOMPARE(offer.choices.front().filament.vendor, std::string("Bambu Lab"));
    offerFor(&server, tagOf("Fiber-Logy & S\u00F6hne", "PA6-CF", "", "Red", ""));
    QCOMPARE(server.lines.at(3).section(u'&', 0, 0),
             u"GET /external/filament/search?query=Fiber%20Logy%20%26%20S%C3%B6hne%20PA6%20CF"_s);
    // More than one page, then too many
    for (const int count : {100, 250, 1200}) {
        server.catalog = {};
        for (int i = 1; i <= count; ++i) {
            QJsonObject entry = jsonObject(R"({"manufacturer":"Acme","material":"PLA","density":1.2,"weight":1000,
                "diameter":1.75})");
            entry.insert("id"_L1, u"id%1"_s.arg(i));
            entry.insert("name"_L1, u"Color %1"_s.arg(i));
            server.catalog.append(entry);
        }
        offer = offerFor(&server, tagOf("Acme", "PLA", "", count == 100 ? "Color 100" : "Color 230", "")).offer;
        QCOMPARE(rowsOf(offer), QStringList{count == 100 ? u"*new: Color 100"_s : u"*new: Color 230"_s});
        const QStringList pages = server.lines.filter(u"search"_s);
        QCOMPARE(pages.size(), count == 100 ? 2 : count == 250 ? 3 : 10);
        QVERIFY(pages.last().endsWith(u"&offset=%1"_s.arg((pages.size() - 1) * 100)));
    }
}

void TestCoreLib::newSpoolOwner()
{
    SmallSpoolman server;
    server.vendors = jsonArray(R"([{"id":1,"name":"Bambu Lab"}])");
    server.filaments = jsonArray(R"([{"id":7,"vendor_id":1,"name":"Matte Charcoal","material":"PLA",
        "color_hex":"000000"}])");
    server.spools = jsonArray(R"([{"id":40,"filament_id":7},{"id":41,"filament_id":7,"archived":true,
        "tags":[{"uid":"04:a1:b2:c3"}]}])");
    SpoolFlow::Outcome o = offerFor(&server, matteTag());
    QVERIFY(o.ok());
    QCOMPARE(server.lines.size(), 2);
    QCOMPARE(o.spools.size(), std::size_t(1));
    QVERIFY(o.spools.front().id == 41 && o.spools.front().archived);
    QCOMPARE(o.message.render(), std::string("Tag 04A1B2C3 belongs to spool 41."));
    QVERIFY(o.offer.choices.empty() && o.offer.chosen == -1);
    server.spools = {};
    QJsonObject filament = server.filaments.first().toObject();
    filament.insert("tags"_L1, jsonArray(R"([{"uid":"04A1B2C3"}])"));
    server.filaments[0] = filament;
    o = offerFor(&server, matteTag());
    QVERIFY(o.ok() && o.spools.empty());
    QCOMPARE(server.lines.size(), 3);
    QCOMPARE(o.filaments.size(), std::size_t(1));
    QCOMPARE(o.message.render(), std::string("Tag 04A1B2C3 belongs to filament 7 (Bambu Lab - Matte Charcoal)."));
    QVERIFY(o.offer.choices.empty());
}

void TestCoreLib::newSpoolRefused()
{
    SmallSpoolman server;
    // No request for a tag without a filament
    osc::filamenttag::TagValues tag;
    tag.brand = "Acme";
    SpoolFlow::Outcome o = offerFor(&server, tag);
    QCOMPARE(o.code, std::string("invalid_argument"));
    QCOMPARE(o.message.render(), std::string("There is no filament data on this tag."));
    QVERIFY(server.lines.isEmpty() && !o.sent);
    tag.problem = osc::Text("tst_corelib", "Not readable");
    QCOMPARE(offerFor(&server, tag).message.render(), std::string("Not readable"));
    for (const char *uid : {"", "04A", "xyz"}) {
        o = offerFor(&server, matteTag(), uid);
        QCOMPARE(o.code, std::string("invalid_argument"));
        QVERIFY(server.lines.isEmpty() && !o.message.isEmpty());
    }
    server.version = u"0.26.1"_s;
    o = offerFor(&server, matteTag());
    QCOMPARE(o.code, std::string("too_old"));
    QCOMPARE(server.lines, QStringList{u"GET /info"_s});
    server.version = u"0.27.0"_s;
    QVERIFY(offerFor(&server, matteTag()).ok());
    // Without the lists nothing is offered
    server.filaments = jsonArray(R"([{"id":7}])");
    server.spools = jsonArray(R"([{"id":40,"filament_id":7}])");
    for (const QString &path : {u"GET /spool"_s, u"GET /filament"_s}) {
        server.broken = path;
        o = offerFor(&server, matteTag());
        QCOMPARE(o.code, std::string("bad_reply"));
        QVERIFY(o.spools.empty() && o.filaments.empty() && o.offer.choices.empty());
    }
    server.broken.clear();
    for (int at = 1; at <= 3; ++at) {
        for (const bool lost : {false, true}) {
            server.failAt = at;
            server.isLost = lost;
            o = offerFor(&server, matteTag());
            QCOMPARE(o.code, std::string(lost ? "timeout" : "http"));
            QCOMPARE(o.sent, !lost); // it only reads
            QVERIFY(o.spools.empty() && o.filaments.empty() && o.offer.choices.empty());
        }
    }
}

// A server without internet access has no SpoolmanDB
void TestCoreLib::newSpoolWithoutCatalog()
{
    SmallSpoolman server;
    server.catalog = jsonArray(MatteCatalog);
    server.materials = jsonArray(Materials);
    for (const bool lost : {false, true}) {
        server.failAt = 4;
        server.isLost = lost;
        const SpoolFlow::Outcome o = offerFor(&server, matteTag());
        QVERIFY(o.ok());
        QCOMPARE(server.lines.size(), 5);
        QCOMPARE(rowsOf(o.offer), QStringList{u"*new: PLA Matte"_s});
        QCOMPARE(o.offer.choices.front().filament.values.density, 1.24);
    }
    server.broken = u"GET /external/filament/search"_s;
    QCOMPARE(rowsOf(offerFor(&server, matteTag()).offer), QStringList{u"*new: PLA Matte"_s});
    // Without the materials, too
    server.catalog = {};
    server.broken = u"GET /external/material"_s;
    SpoolFlow::Outcome o = offerFor(&server, matteTag());
    QVERIFY(o.ok() && o.offer.choices.empty() && !o.offer.problem.isEmpty());
    server.broken.clear();
    server.failAt = 5;
    o = offerFor(&server, matteTag());
    QVERIFY(o.ok() && o.offer.choices.empty() && !o.offer.problem.isEmpty());
}

// The requests, from an empty server on
void TestCoreLib::newSpoolCreated()
{
    SmallSpoolman server;
    server.catalog = jsonArray(MatteCatalog);
    Offer offer = offerFor(&server, matteTag()).offer;
    QCOMPARE(rowsOf(offer), QStringList{u"*new: Matte Charcoal"_s});
    QVERIFY(server.posted.isEmpty());
    SpoolFlow::Outcome o = createFrom(&server, offer, offer.choices.front(), 1000);
    QVERIFY(o.ok() && o.sent);
    QCOMPARE(o.spoolId, 1);
    QCOMPARE(o.message.render(), std::string("Spool #1 created and linked to the tag."));
    QCOMPARE(server.lines, QStringList({u"GET /filament"_s, u"GET /spool?allow_archived=true"_s, u"GET /vendor"_s,
                                        u"POST /vendor"_s, u"POST /filament"_s, u"POST /spool"_s,
                                        u"POST /spool/1/tag"_s}));
    QCOMPARE(server.posted.at(0), jsonObject(R"({"name":"Bambu Lab"})"));
    QCOMPARE(server.posted.at(1), jsonObject(R"({"name":"Matte Charcoal","material":"PLA","vendor_id":1,"density":1.31,
        "diameter":1.75,"weight":1000,"spool_weight":250,"settings_extruder_temp":220,"settings_bed_temp":60,
        "color_hex":"000000","external_id":"matte"})"));
    QCOMPARE(server.posted.at(2), jsonObject(R"({"filament_id":1,"initial_weight":1000})"));
    QCOMPARE(server.posted.at(3), jsonObject(R"({"uid":"04A1B2C3"})"));
    // The next spool of it
    offer = offerFor(&server, matteTag(), "04AABBCC").offer;
    QCOMPARE(rowsOf(offer), QStringList{u"*filament 1: Matte Charcoal"_s});
    o = createFrom(&server, offer, offer.choices.front(), 1000);
    QVERIFY(o.ok());
    QCOMPARE(o.spoolId, 2);
    QCOMPARE(server.lines, QStringList({u"GET /spool?allow_archived=true"_s, u"POST /spool"_s,
                                        u"POST /spool/2/tag"_s}));
    // A spool without a tag is only linked
    server.spools.append(jsonObject(R"({"id":3,"filament_id":1})"));
    offer = offerFor(&server, matteTag(), "04DDEEFF").offer;
    QCOMPARE(rowsOf(offer).last(), u"spool 3: Matte Charcoal"_s);
    o = createFrom(&server, offer, offer.choices.back(), 1000);
    QVERIFY(o.ok());
    QCOMPARE(o.spoolId, 3);
    QCOMPARE(o.message.render(), std::string("Tag 04DDEEFF linked to spool 3."));
    QCOMPARE(server.lines, QStringList({u"GET /info"_s, u"POST /spool/3/tag"_s}));
    QCOMPARE(server.spools.size(), 3);
    // Now each tag has its spool
    QCOMPARE(offerFor(&server, matteTag(), "04DDEEFF").spools.at(0).id, 3);
    // Another filament, chosen by hand, has one, too
    server.filaments.append(jsonObject(R"({"id":5,"vendor_id":1,"name":"Jade","material":"PETG","weight":1000})"));
    server.spools.append(jsonObject(R"({"id":6,"filament_id":5,"initial_weight":750})"));
    offer = offerFor(&server, matteTag(), "04A0B0C0").offer;
    QCOMPARE(rowsOf(offer), QStringList{u"*filament 1: Matte Charcoal"_s});
    QCOMPARE(offer.filaments.size(), std::size_t(2));
    Offer other;
    other.choices = osc::spoolman::choicesOf(offer, offer.filaments.front());
    QCOMPARE(rowsOf(other), QStringList({u"filament 5: Jade, 1000 g"_s, u"spool 6: Jade, 750 g"_s}));
    other.choices = osc::spoolman::choicesOf(offer, offer.filaments.back());
    QCOMPARE(rowsOf(other), QStringList{u"filament 1: Matte Charcoal"_s});
    // Entered meanwhile for another tag: not taken
    server.spools.append(jsonObject(R"({"id":7,"filament_id":1,"initial_weight":1000})"));
    o = createFrom(&server, offer, offer.choices.front(), 1000);
    QVERIFY(o.ok());
    QCOMPARE(o.spoolId, 8);
    QCOMPARE(server.tagsOf(7), u"[]"_s);
}

void TestCoreLib::newSpoolBodies()
{
    // Used, all values on the tag, known maker
    SmallSpoolman server;
    server.vendors = jsonArray(R"([{"id":4,"name":"Other"},{"id":5,"name":"PRUSAMENT"}])");
    osc::filamenttag::TagValues tag = tagOf("Prusament", "PETG", "", "PETG Galaxy Black", "3D3E3D");
    tag.nozzleMin = 240;
    tag.nozzleMax = 260;
    tag.bedMin = 70;
    tag.bedMax = 90;
    tag.density = 1.27;
    tag.remaining = 215;
    tag.emptySpool = 193;
    Offer offer = offerFor(&server, tag).offer;
    QVERIFY(createFrom(&server, offer, offer.choices.at(0), 1000).ok());
    QCOMPARE(server.lines.at(2), u"GET /vendor"_s);
    QCOMPARE(server.lines.at(3), u"POST /filament"_s);
    QCOMPARE(server.posted.at(0), jsonObject(R"({"name":"PETG Galaxy Black","material":"PETG","vendor_id":5,
        "density":1.27,"diameter":1.75,"weight":1000,"spool_weight":193,"settings_extruder_temp":260,
        "settings_bed_temp":90,"color_hex":"3D3E3D"})"));
    QCOMPARE(server.posted.at(1), jsonObject(R"({"filament_id":1,"initial_weight":1000,"remaining_weight":215,
        "spool_weight":193})"));
    // Weighed: the filament keeps its nominal weight
    tag.weight = "1012";
    tag.nominal = "1000";
    tag.color = "Orange";
    tag.hex = "FF8000";
    offer = offerFor(&server, tag, "04A0B0C0").offer;
    QCOMPARE(osc::spoolman::startWeight(offer, offer.choices.at(0)), 1012.0);
    QVERIFY(createFrom(&server, offer, offer.choices.at(0), 1012).ok());
    QCOMPARE(server.posted.at(0).value("weight"_L1).toInt(), 1000);
    QCOMPARE(server.posted.at(1).value("initial_weight"_L1).toInt(), 1012);
    tag.weight = "1000";
    // Another filament names the maker already
    tag.color = "Red";
    tag.hex = "FF0000";
    offer = offerFor(&server, tag, "04AABBCC").offer;
    QVERIFY(createFrom(&server, offer, offer.choices.at(0), 1000).ok());
    QVERIFY(!server.lines.contains("GET /vendor"_L1));
    QCOMPARE(server.posted.at(0).value("vendor_id"_L1).toInt(), 5);
    // No maker
    tag.brand = "Generic";
    offer = offerFor(&server, tag, "04DDEEFF").offer;
    QVERIFY(createFrom(&server, offer, offer.choices.at(0), 1000).ok());
    QCOMPARE(server.lines.at(2), u"POST /filament"_s);
    QVERIFY(!server.posted.at(0).contains("vendor_id"_L1));
    QCOMPARE(server.vendors.size(), 2);
    // Several colors
    server.catalog = jsonArray(R"([{"id":"dual","manufacturer":"Acme","name":"Dual","material":"PLA","density":1.2,
        "weight":1000,"diameter":1.75,"color_hexes":["ff0000","00ff00"],"multi_color_direction":"coaxial"}])");
    offer = offerFor(&server, tagOf("Acme", "PLA", "", "Dual", "FF0000"), "04112233").offer;
    QVERIFY(createFrom(&server, offer, offer.choices.at(0), 1000).ok());
    QCOMPARE(server.posted.at(1).value("multi_color_hexes"_L1).toString(), u"FF0000,00FF00"_s);
    QCOMPARE(server.posted.at(1).value("multi_color_direction"_L1).toString(), u"coaxial"_s);
    QVERIFY(!server.posted.at(1).contains("color_hex"_L1));
    // A maker list that ends early creates nothing
    server.broken = u"GET /vendor"_s;
    offer = offerFor(&server, tagOf("Nobody", "PLA", "", "Dual", "FF0000"), "04445566").offer;
    QVERIFY(offer.choices.empty());
    offer.choices.push_back({});
    offer.choices.back().filament.vendor = "Nobody";
    const SpoolFlow::Outcome o = createFrom(&server, offer, offer.choices.back(), 1000);
    QCOMPARE(o.code, std::string("bad_reply"));
    QVERIFY(server.posted.isEmpty() && o.spoolId == 0);
}

void TestCoreLib::newSpoolWeights_data()
{
    QTest::addColumn<double>("weight");
    QTest::addColumn<double>("remaining"); // -1: not on the tag
    QTest::addColumn<QByteArray>("body");
    QTest::newRow("full") << 1000.0 << -1.0 << R"({"filament_id":7,"initial_weight":1000})"_ba;
    QTest::newRow("used") << 1000.0 << 215.0 << R"({"filament_id":7,"initial_weight":1000,"remaining_weight":215})"_ba;
    QTest::newRow("typed") << 750.0 << 215.0 << R"({"filament_id":7,"initial_weight":750,"remaining_weight":215})"_ba;
    QTest::newRow("not used") << 1000.0 << 1000.0 << R"({"filament_id":7,"initial_weight":1000})"_ba;
    QTest::newRow("empty") << 1000.0 << 0.0 << R"({"filament_id":7,"initial_weight":1000,"remaining_weight":0})"_ba;
    // Without a full weight Spoolman takes no rest
    QTest::newRow("unknown") << 0.0 << 215.0 << R"({"filament_id":7})"_ba;
    QTest::newRow("too much") << 50001.0 << -1.0 << R"({"filament_id":7})"_ba;
    QTest::newRow("too little") << 0.5 << -1.0 << R"({"filament_id":7})"_ba;
    QTest::newRow("no number") << std::nan("") << 215.0 << R"({"filament_id":7})"_ba;
}

void TestCoreLib::newSpoolWeights()
{
    QFETCH(const double, weight);
    QFETCH(const double, remaining);
    QFETCH(const QByteArray, body);
    SmallSpoolman server;
    server.filaments = jsonArray(R"([{"id":7,"name":"Red","material":"PLA"}])");
    osc::filamenttag::TagValues tag = tagOf("", "PLA", "", "Red", "FF0000", "");
    if (remaining >= 0)
        tag.remaining = remaining;
    Offer offer = offerFor(&server, tag).offer;
    QCOMPARE(rowsOf(offer), QStringList{u"*filament 7: Red"_s});
    QVERIFY(createFrom(&server, offer, offer.choices.front(), weight).ok());
    QCOMPARE(server.posted.front(), jsonObject(body.constData()));
}

// Broken off at every request, then once more
void TestCoreLib::newSpoolTriedAgain()
{
    for (const bool known : {false, true}) {
        const int requests = known ? 3 : 7;
        for (int run = 0; run < requests * 4; ++run) {
            const int at = run / 4 + 1;
            const bool lost = run & 1, sameFlow = run & 2;
            const QByteArray name = u"known %1, request %2, lost %3, same flow %4"_s
                                        .arg(known).arg(at).arg(lost).arg(sameFlow).toUtf8();
            SmallSpoolman server;
            server.catalog = jsonArray(MatteCatalog);
            if (known) {
                server.vendors = jsonArray(R"([{"id":1,"name":"Bambu Lab"}])");
                server.filaments = jsonArray(R"([{"id":7,"vendor_id":1,"name":"Matte Charcoal","material":"PLA",
                    "color_hex":"000000","weight":1000,"diameter":1.75}])");
            }
            Offer offer = offerFor(&server, matteTag()).offer;
            QCOMPARE(offer.chosen, 0);
            SpoolFlow flow(SpoolmanClient::parser());
            flow.create(offer, offer.choices.front(), 1000);
            server.failAt = at;
            server.isLost = lost;
            SpoolFlow::Outcome o = runFlow(&flow, &server);
            QVERIFY2(o.code == (lost ? "timeout" : "http"), name.constData());
            QCOMPARE(server.lines.size(), at);
            // Read only: surely nothing saved
            QVERIFY2(o.sent == (!lost || server.lines.last().startsWith("POST"_L1)), name.constData());
            const bool isMade = at == requests;
            QVERIFY2(o.spoolId == (isMade ? 1 : 0), name.constData());
            const std::string reason = lost ? "The Spoolman server did not answer within 10 s."
                                            : "The Spoolman server answered with HTTP 500: made up";
            QCOMPARE(o.message.render(),
                     isMade ? "Spool #1 was created, but the tag is not linked: " + reason : reason);
            o = sameFlow ? runFlow(&flow, &server) : createFrom(&server, offer, offer.choices.front(), 1000);
            QVERIFY2(o.ok(), name.constData());
            QCOMPARE(o.spoolId, 1);
            QCOMPARE(o.message.render(), std::string("Spool #1 created and linked to the tag."));
            QVERIFY2(server.vendors.size() == 1 && server.filaments.size() == 1 && server.spools.size() == 1,
                     name.constData());
            QCOMPARE(server.tagsOf(1), uR"([{"uid":"04A1B2C3"}])"_s);
        }
    }
    // An unreadable answer: it is there anyway
    SmallSpoolman server;
    server.catalog = jsonArray(MatteCatalog);
    Offer offer = offerFor(&server, matteTag()).offer;
    server.broken = u"POST /filament"_s;
    const SpoolFlow::Outcome o = createFrom(&server, offer, offer.choices.front(), 1000);
    QVERIFY(o.code == "bad_reply" && o.sent && o.spoolId == 0);
    server.broken.clear();
    QVERIFY(createFrom(&server, offer, offer.choices.front(), 1000).ok());
    QCOMPARE(server.filaments.size(), 1);
}

// Another client was faster
void TestCoreLib::newSpoolConflict()
{
    const auto prepared = [] {
        SmallSpoolman server;
        server.vendors = jsonArray(R"([{"id":1,"name":"Bambu Lab"}])");
        server.filaments = jsonArray(R"([
            {"id":7,"vendor_id":1,"name":"Matte Charcoal","material":"PLA","color_hex":"000000"},
            {"id":9,"vendor_id":1,"name":"Black","material":"PETG","color_hex":"000000"}])");
        server.spools = jsonArray(R"([{"id":40,"filament_id":9}])");
        return server;
    };
    const std::string taken = "Tag 04A1B2C3 is already linked to spool 40.",
                      created = "Spool #41 created and linked to the tag.";
    // Before anything is created
    SmallSpoolman server = prepared();
    Offer offer = offerFor(&server, matteTag()).offer;
    QCOMPARE(rowsOf(offer), QStringList{u"*filament 7: Matte Charcoal"_s});
    server.tag(40, "04A1B2C3");
    SpoolFlow::Outcome o = createFrom(&server, offer, offer.choices.front(), 1000);
    QCOMPARE(o.code, std::string("conflict"));
    QCOMPARE(o.message.render(), taken);
    QVERIFY(o.spoolId == 0 && o.holder.spoolId == 40);
    QCOMPARE(server.lines, QStringList{u"GET /spool?allow_archived=true"_s});
    // Between the last two requests
    const QStringList linking{u"GET /spool?allow_archived=true"_s, u"POST /spool"_s, u"POST /spool/41/tag"_s,
                              u"GET /spool?tag=04A1B2C3&allow_archived=true"_s, u"ask spoolman-move"_s},
        moving{u"GET /info"_s, u"DELETE /spool/40/tag/04A1B2C3"_s, u"POST /spool/41/tag"_s};
    server = prepared();
    server.beforeLink = [&server] { server.tag(40, "04A1B2C3"); };
    o = createFrom(&server, offer, offer.choices.front(), 1000);
    QVERIFY(o.ok() && o.moveTried);
    QCOMPARE(o.spoolId, 41);
    QCOMPARE(o.message.render(), created);
    QCOMPARE(server.lines, linking + moving);
    QCOMPARE(server.question, std::string("Tag 04A1B2C3 is linked to spool 40 (Bambu Lab PETG Black). Unlink it there "
                                          "and link it to spool 41 (Bambu Lab PLA Matte Charcoal)?"));
    QCOMPARE(server.tagsOf(40), u"[]"_s);
    // Not moved: the spool stays, then asks again
    server = prepared();
    server.beforeLink = [&server] { server.tag(40, "04A1B2C3"); };
    SpoolFlow flow(SpoolmanClient::parser());
    flow.create(offer, offer.choices.front(), 1000);
    o = runFlow(&flow, &server, false);
    QCOMPARE(o.code, std::string("conflict"));
    QCOMPARE(o.message.render(), "Spool #41 was created, but the tag is not linked: " + taken);
    QVERIFY(o.sent && o.spoolId == 41 && o.holder.spoolId == 40);
    QCOMPARE(server.lines, linking);
    o = runFlow(&flow, &server);
    QVERIFY(o.ok());
    QCOMPARE(o.spoolId, 41);
    QCOMPARE(o.message.render(), created);
    QCOMPARE(server.spools.size(), 2);
    // The same flow then does something else
    flow.link(40, "04AABBCC");
    o = runFlow(&flow, &server);
    QCOMPARE(o.message.render(), std::string("Tag 04AABBCC linked to spool 40."));
    QCOMPARE(o.spoolId, 40);
    // On a filament meanwhile
    server = {};
    server.catalog = jsonArray(MatteCatalog);
    offer = offerFor(&server, matteTag()).offer;
    server.filaments = jsonArray(R"([{"id":5,"name":"White","tags":[{"uid":"04A1B2C3"}]}])");
    o = createFrom(&server, offer, offer.choices.front(), 1000);
    QCOMPARE(o.code, std::string("conflict"));
    QCOMPARE(o.message.render(), std::string("Tag 04A1B2C3 is already linked to filament 5."));
    QVERIFY(server.posted.isEmpty() && o.spoolId == 0);
}

void TestCoreLib::readerWithoutNfcV()
{
    // No chip named: the reader answers itself
    osc::ReaderInfo info;
    QVERIFY(info.noNfcV().isEmpty());
    info = reader(300, 300, true);
    QVERIFY(info.noNfcV().isEmpty());
    info.readers = {{"MFRC522", "92", {"14a"}, {}, "spi"}};
    QCOMPARE(info.noNfcV().render(),
             std::string("The reader chip MFRC522 has no NFC-V support (ISO 15693) in this firmware."));
}

void TestCoreLib::openPrintTagFullWeight()
{
    using osc::opt::numberValue;
    using osc::opt::textValue;
    const char *actual = "actual_netto_full_weight";
    QCOMPARE(osc::opt::fullWeight({}), 0.0);
    QCOMPARE(osc::opt::fullWeight({{osc::opt::WeightField, numberValue(1000)}}), 1000.0);
    QCOMPARE(osc::opt::fullWeight({{actual, numberValue(1012)}, {osc::opt::WeightField, numberValue(1000)}}), 1012.0);
    // An unusable measured weight does not count
    QCOMPARE(osc::opt::fullWeight({{actual, numberValue(0)}, {osc::opt::WeightField, numberValue(750)}}), 750.0);
    QCOMPARE(osc::opt::fullWeight({{actual, numberValue(-3)}, {osc::opt::WeightField, numberValue(750)}}), 750.0);
    QCOMPARE(osc::opt::fullWeight({{actual, textValue("heavy")}, {osc::opt::WeightField, numberValue(500)}}), 500.0);
    QCOMPARE(osc::opt::fullWeight({{actual, textValue("heavy")}}), 0.0);
    QCOMPARE(osc::opt::fullWeight({{osc::opt::WeightField, numberValue(-5)}}), 0.0);
    // Left on the spool; empty: full, or unknown
    const auto left = [](const osc::opt::Fields &main, const osc::opt::Fields &aux) {
        return osc::opt::remainingWeight(main, aux).value_or(-1);
    };
    const osc::opt::Fields kilo{{osc::opt::WeightField, numberValue(1000)}};
    QCOMPARE(left(kilo, {{"consumed_weight", numberValue(785)}}), 215.0);
    QCOMPARE(left(kilo, {{"consumed_weight", numberValue(1000)}}), 0.0);
    QCOMPARE(left(kilo, {{"consumed_weight", numberValue(1200)}}), 0.0);
    QCOMPARE(left(kilo, {{"consumed_weight", numberValue(0)}}), -1.0);
    QCOMPARE(left(kilo, {{"consumed_weight", numberValue(-4)}}), -1.0);
    QCOMPARE(left(kilo, {{"consumed_weight", textValue("much")}}), -1.0);
    QCOMPARE(left(kilo, {}), -1.0);
    QCOMPARE(left({}, {{"consumed_weight", numberValue(5)}}), -1.0);
    osc::tiger::Data tiger;
    tiger.available = 2;
    QCOMPARE(osc::tiger::gramsLeft(tiger), 2u);
    tiger.unit = osc::tiger::UnitKilogram;
    QCOMPARE(osc::tiger::gramsLeft(tiger), 2000u);
    tiger.unit = 0; // no weight
    QCOMPARE(osc::tiger::gramsLeft(tiger), 0u);
    // 0: not given
    tiger.measure = 1000;
    for (const auto &[left, used] : {std::pair(0u, false), std::pair(1u, true), std::pair(999u, true),
                                     std::pair(1000u, false), std::pair(1200u, false)}) {
        tiger.available = left;
        QCOMPARE(osc::tiger::isUsed(tiger), used);
    }
    // The same filament, whatever is left
    osc::tiger::Data twin = tiger;
    twin.available = 5;
    twin.nozzleMin = 200;
    twin.timestamp = 7;
    twin.color2 = {1, 2, 3};
    QVERIFY(osc::tiger::sameFilament(tiger, twin));
    twin.color = {9, 9, 9};
    QVERIFY(!osc::tiger::sameFilament(tiger, twin));
    twin = tiger;
    twin.material = 5;
    QVERIFY(!osc::tiger::sameFilament(tiger, twin));
    twin = tiger;
    twin.kind = osc::tiger::Kind::Plus;
    QVERIFY(!osc::tiger::sameFilament(tiger, twin));
    tiger.kind = osc::tiger::Kind::Plus;
    tiger.product = 1;
    twin.product = 2;
    QVERIFY(!osc::tiger::sameFilament(tiger, twin));
    twin.product = 1;
    twin.color = {9, 9, 9}; // its number says it all
    QVERIFY(osc::tiger::sameFilament(tiger, twin));
}

void TestCoreLib::openPrintTagFields()
{
    using K = osc::opt::Value::Kind;
    const osc::opt::Spec spec = openPrintTagSpec();
    const auto section = osc::opt::decodeSection(
        hex("BF00181E" "016341C3A4" "02F93E00" "03820001" "0424" "05441122334A" "0783010203" "18C8F5" "18C91A00000005" "19012C01FF"));
    QVERIFY(!section.corrupt);
    osc::opt::Fields unknown;
    const osc::opt::Fields f = osc::opt::toFields(spec, osc::opt::Region::Main, section, &unknown);
    QCOMPARE(f.at("material_type").text, std::string("PETG"));
    QCOMPARE(f.at("brand_name").text, std::string("A\xC3\xA4"));
    QCOMPARE(f.at("density").number, 1.5);
    QCOMPARE(f.at("tags").list.size(), size_t(2));
    QCOMPARE(f.at("tags").list[1].text, std::string("filled"));
    QCOMPARE(f.at("temperature").integer, -5ll);
    QCOMPARE(f.at("primary_color").text, std::string("#1122334a"));
    QVERIFY(f.at("opened").kind == K::Bool && f.at("opened").flag);
    QCOMPARE(f.at("made").integer, 5ll);
    // Wrong type and unknown key: raw
    QCOMPARE(f.count("instance_uuid"), size_t(0));
    QCOMPARE(unknown.size(), size_t(2));
    QCOMPARE(unknown.at("07").text, std::string("83010203"));
    QCOMPARE(unknown.at("19012c").text, std::string("01"));
    // Outside the limits: raw as well
    unknown.clear();
    QVERIFY(osc::opt::toFields(spec, osc::opt::Region::Main, osc::opt::decodeSection(hex("A10425")), &unknown).empty());
    QCOMPARE(unknown.at("04").text, std::string("25"));
    // Damaged map
    QVERIFY(osc::opt::decodeSection(hex("A20001")).corrupt);
    QVERIFY(osc::opt::decodeSection({}).corrupt);
    osc::opt::Value yes;
    yes.kind = osc::opt::Value::Kind::Bool;
    QCOMPARE(osc::opt::valueText(yes), std::string("false"));
    yes.flag = true;
    QCOMPARE(osc::opt::valueText(yes), std::string("true"));
    // Whole float: integer; wrong kinds stay raw
    const auto one = [&](const char *map) {
        unknown.clear();
        return osc::opt::toFields(spec, osc::opt::Region::Main, osc::opt::decodeSection(hex(map)), &unknown);
    };
    QCOMPARE(osc::opt::valueText(one("A104F94900").at("temperature")), std::string("10"));
    for (const char *bad : {"A104F93E00", "A1046135", "A1006150", "A10020", "A1001A00010000", "A107703031323334353637383941424344454647",
                            "A10743010203", "A10750000000000000000000000000000000" "00", "A118C801", "A1054101", "A106820102"}) {
        QVERIFY2(one(bad).empty(), bad);
        QCOMPARE(unknown.size(), size_t(1));
    }
}

void TestCoreLib::openPrintTagApplies_data()
{
    using osc::opt::integerValue;
    using osc::opt::textValue;
    QTest::addColumn<QString>("name");
    QTest::addColumn<osc::opt::Value>("value");
    QTest::addColumn<QString>("bytes"); // of the value
    QTest::newRow("enum") << u"material_type"_s << textValue("PETG") << u"181E"_s;
    QTest::newRow("enum by number") << u"material_type"_s << integerValue(99) << u"1863"_s;
    QTest::newRow("text at the limit") << u"brand_name"_s << textValue("12345678") << u"683132333435363738"_s;
    QTest::newRow("whole number") << u"density"_s << integerValue(1) << u"01"_s;
    QTest::newRow("half") << u"density"_s << doubleValue(1.5) << u"F93E00"_s;
    QTest::newRow("number as text") << u"density"_s << textValue("1.5") << u"F93E00"_s;
    QTest::newRow("largest number") << u"density"_s << integerValue(10) << u"0A"_s;
    QTest::newRow("list") << u"tags"_s << listValue({textValue("glitter"), textValue("matte")}) << u"9F0002FF"_s;
    QTest::newRow("empty list") << u"tags"_s << listValue({}) << u"9FFF"_s;
    QTest::newRow("smallest integer") << u"temperature"_s << integerValue(-5) << u"24"_s;
    QTest::newRow("integer as text") << u"temperature"_s << textValue("300") << u"19012C"_s;
    QTest::newRow("RGB") << u"primary_color"_s << textValue("#ff8000") << u"43FF8000"_s;
    QTest::newRow("RGBA") << u"primary_color"_s << textValue("#FF800080") << u"44FF800080"_s;
    QTest::newRow("Lab at its limits") << u"color_lab"_s << listValue({integerValue(100), integerValue(150), integerValue(-150)})
                                       << u"83186418963895"_s;
    QTest::newRow("uuid") << u"instance_uuid"_s << textValue("00112233-4455-6677-8899-aabbccddeeff")
                          << u"5000112233445566778899AABBCCDDEEFF"_s;
    QTest::newRow("bool") << u"opened"_s << kindValue(osc::opt::Value::Kind::Bool, true) << u"F5"_s;
}

void TestCoreLib::openPrintTagApplies()
{
    QFETCH(QString, name);
    QFETCH(osc::opt::Value, value);
    QFETCH(QString, bytes);
    const osc::opt::Spec spec = openPrintTagSpec();
    std::vector<osc::opt::Entry> entries;
    std::vector<osc::Text> errors;
    QVERIFY(osc::opt::apply(spec, osc::opt::Region::Main, {{name.toStdString(), value}}, {}, &entries, &errors));
    QVERIFY(errors.empty());
    QCOMPARE(entries.size(), size_t(1));
    QCOMPARE(QString::fromStdString(osc::toHex(entries[0].value)), bytes);
    // Null takes it out again
    QVERIFY(osc::opt::apply(spec, osc::opt::Region::Main, {{name.toStdString(), kindValue(osc::opt::Value::Kind::Null)}}, {},
                            &entries, &errors));
    QVERIFY(entries.empty());
}

void TestCoreLib::openPrintTagRefuses_data()
{
    using osc::opt::integerValue;
    using osc::opt::textValue;
    QTest::addColumn<QString>("name");
    QTest::addColumn<osc::opt::Value>("value");
    QTest::newRow("unknown field") << u"nope"_s << integerValue(1);
    QTest::newRow("unknown enum value") << u"material_type"_s << textValue("Wood");
    QTest::newRow("unknown enum number") << u"material_type"_s << integerValue(-1);
    QTest::newRow("text too long") << u"brand_name"_s << textValue("1234567\xC3\xA4");
    QTest::newRow("text from a number") << u"brand_name"_s << integerValue(5);
    QTest::newRow("below the minimum") << u"temperature"_s << integerValue(-6);
    QTest::newRow("above the maximum") << u"temperature"_s << integerValue(301);
    QTest::newRow("no whole number") << u"temperature"_s << doubleValue(1.5);
    QTest::newRow("number too large") << u"density"_s << doubleValue(10.5);
    QTest::newRow("no number") << u"density"_s << textValue("1,5");
    QTest::newRow("list too long") << u"tags"_s << listValue({textValue("glitter"), textValue("matte"), textValue("filled")});
    QTest::newRow("unknown list item") << u"tags"_s << listValue({textValue("gold")});
    QTest::newRow("no list") << u"tags"_s << textValue("matte");
    QTest::newRow("short color") << u"primary_color"_s << textValue("#FF80");
    QTest::newRow("no color") << u"primary_color"_s << textValue("#GG8000");
    QTest::newRow("two Lab values") << u"color_lab"_s << listValue({integerValue(1), integerValue(2)});
    QTest::newRow("Lab too light") << u"color_lab"_s << listValue({doubleValue(100.5), integerValue(0), integerValue(0)});
    QTest::newRow("Lab too red") << u"color_lab"_s << listValue({integerValue(50), integerValue(151), integerValue(0)});
    QTest::newRow("null uuid") << u"instance_uuid"_s << textValue("00000000-0000-0000-0000-000000000000");
    QTest::newRow("short uuid") << u"instance_uuid"_s << textValue("00112233-4455-6677-8899-aabbccddee");
    QTest::newRow("text after the uuid") << u"instance_uuid"_s << textValue("00112233-4455-6677-8899-aabbccddeeff00");
    QTest::newRow("brace not closed") << u"instance_uuid"_s << textValue("{00112233-4455-6677-8899-aabbccddeeff");
    QTest::newRow("brace only closed") << u"instance_uuid"_s << textValue("00112233-4455-6677-8899-aabbccddeeff}");
    QTest::newRow("no bool") << u"opened"_s << textValue("yes");
}

void TestCoreLib::openPrintTagRefuses()
{
    QFETCH(QString, name);
    QFETCH(osc::opt::Value, value);
    std::vector<osc::opt::Entry> entries;
    std::vector<osc::Text> errors;
    QVERIFY(!osc::opt::apply(openPrintTagSpec(), osc::opt::Region::Main, {{name.toStdString(), value}}, {}, &entries, &errors));
    QCOMPARE(errors.size(), size_t(1));
    QVERIFY(errors[0].render().find(name.toStdString()) != std::string::npos);
    QVERIFY(entries.empty());
}

void TestCoreLib::openPrintTagKeeps()
{
    const osc::opt::Spec spec = openPrintTagSpec();
    using osc::opt::textValue;
    const auto main = osc::opt::Region::Main;
    // Unknown entries stay; sorted by key
    std::vector<osc::opt::Entry> entries = osc::opt::decodeSection(hex("A3" "19012C01" "016141" "0000")).entries;
    std::vector<osc::Text> errors;
    QVERIFY(osc::opt::apply(spec, main, {{"brand_name", textValue("B")}}, {}, &entries, &errors));
    QCOMPARE(osc::toHex(osc::opt::encodeSection(entries, false)), std::string("A3000001614219012C01"));
    // Raw entries: change, remove, refuse
    QVERIFY(osc::opt::apply(spec, main, {}, {{"19012c", textValue("02")}}, &entries, &errors));
    QCOMPARE(osc::toHex(osc::opt::encodeSection(entries, true)), std::string("BF000001614219012C02FF"));
    QVERIFY(osc::opt::apply(spec, main, {}, {{"19012c", kindValue(osc::opt::Value::Kind::Null)}}, &entries, &errors));
    QCOMPARE(entries.size(), size_t(2));
    QVERIFY(!osc::opt::apply(spec, main, {}, {{"0101", textValue("02")}}, &entries, &errors)); // two items
    QVERIFY(!osc::opt::apply(spec, main, {}, {{"0A", textValue("1818FF")}}, &entries, &errors));
    QCOMPARE(entries.size(), size_t(2));
    // Texts about the whole main section
    QCOMPARE(osc::opt::missingRecommended(spec, {{"brand_name", textValue("B")}}), list({"material_type"}));
    QCOMPARE(osc::opt::impliedTagWarnings(spec, {{"tags", listValue({textValue("glitter")})}}).size(), size_t(1));
    QVERIFY(osc::opt::impliedTagWarnings(spec, {{"tags", listValue({textValue("glitter"), textValue("filled")})}}).empty());
}

void TestCoreLib::openPrintTagLayout()
{
    const osc::opt::Layout layout = osc::opt::layoutFor(316, 4, true);
    QCOMPARE(layout.capacity, 312); // multiple of 8
    osc::Text error;
    osc::Bytes image = osc::opt::initialize(layout, &error);
    QVERIFY(!image.empty());
    osc::opt::Record r = osc::opt::parseTag(image);
    QVERIFY(r.found);
    QVERIFY(r.hasMain());
    QVERIFY(r.hasAux());
    QCOMPARE(r.payloadStart + r.aux.offset, (r.payloadStart + r.aux.offset) / 4 * 4); // own blocks
    // Exactly full, then one byte more
    QVERIFY(osc::opt::writeArea(&image, r, osc::opt::Region::Main, osc::Bytes(size_t(r.main.size), '\x01'), &error));
    const osc::Bytes before = image;
    QVERIFY(!osc::opt::writeArea(&image, r, osc::opt::Region::Main, osc::Bytes(size_t(r.main.size) + 1, '\x01'), &error));
    QVERIFY(image == before);
    QVERIFY(!error.isEmpty());
    // Without aux; aux cannot be written then
    osc::opt::Layout single = layout;
    single.auxSize = 0;
    osc::Bytes noAux = osc::opt::initialize(single, &error);
    osc::opt::Record alone = osc::opt::parseTag(noAux);
    QVERIFY(alone.hasMain() && !alone.aux.present);
    QVERIFY(!osc::opt::writeArea(&noAux, alone, osc::opt::Region::Aux, hex("A0"), &error));
    QVERIFY(!osc::opt::writeArea(&noAux, osc::opt::Record(), osc::opt::Region::Main, hex("A0"), &error));
    // Sections end at 512 bytes
    osc::opt::Layout large = layout;
    large.capacity = 2040;
    osc::Bytes big = osc::opt::initialize(large, &error);
    const osc::opt::Record wide = osc::opt::parseTag(big);
    QVERIFY(wide.hasMain() && wide.main.size > 512);
    QVERIFY(osc::opt::writeArea(&big, wide, osc::opt::Region::Main, osc::Bytes(512, '\x01'), &error));
    QVERIFY(!osc::opt::writeArea(&big, wide, osc::opt::Region::Main, osc::Bytes(513, '\x01'), &error));
    // Too small, or not to describe
    for (const int capacity : {0, 8, 40, 2048}) {
        osc::opt::Layout bad = layout;
        bad.capacity = capacity;
        QVERIFY2(osc::opt::initialize(bad, &error).empty(), qPrintable(QString::number(capacity)));
    }
    // Damaged tags
    QVERIFY(!osc::opt::parseTag({}).found);
    // The last record ends with the memory
    QCOMPARE(osc::opt::parseTag(hex("E14001010306D10102550461")).uri, std::string("https://a"));
    QCOMPARE(osc::opt::parseTag(hex("E14001010306D10102552361")).uri, std::string("urn:nfc:a"));
    QCOMPARE(osc::opt::parseTag(hex("E14001010306D10102552461")).uri, std::string("a")); // no such prefix
    QVERIFY(osc::opt::parseTag(hex("E14001010307D10102550461")).uri.empty());
    // Analysis and OpenPrintTag read the same area
    bool found = false;
    size_t start = 99;
    QCOMPARE(osc::toHex(osc::type5::ndefMessage(hex("E14001010306D10102550461"), &found, &start)), std::string("D10102550461"));
    QVERIFY(found);
    QCOMPARE(start, size_t(6));
    for (const char *bad : {"E14001010307D10102550461", "E14000010306D10102550461", "E24001010306D10102550461", "E14001"}) {
        start = 99;
        QVERIFY2(osc::type5::ndefMessage(hex(bad), &found, &start).empty(), bad);
        QVERIFY2(!found && start == 99, bad);
    }
    QVERIFY(!osc::opt::parseTag(hex("E1")).found);
    QVERIFY(!osc::opt::parseTag(before.substr(0, 30)).found);
}

void TestCoreLib::stringsTrimmed()
{
    QCOMPARE(osc::trimmed(" \t\n x y \r\v\f"), std::string("x y"));
    // NBSP, EM SPACE, IDEOGRAPHIC SPACE, NEL as QString::trimmed
    QCOMPARE(osc::trimmed("\xC2\xA0\xE2\x80\x83x\xE3\x80\x80\xC2\x85"), std::string("x"));
    QCOMPARE(osc::trimmed("\xE2\x80\x8Bx"), std::string("\xE2\x80\x8Bx")); // ZWSP is no space
    QCOMPARE(osc::trimmed("\x1C" "x"), std::string("\x1C" "x"));
    QCOMPARE(osc::trimmed("   "), std::string());
    QCOMPARE(osc::trimmed(""), std::string());
    // Invalid UTF-8 stays
    QCOMPARE(osc::trimmed("\xC2 x \xA0"), std::string("\xC2 x \xA0"));
    QCOMPARE(osc::upperAscii("pla-\xC3\xBC" "cf"), std::string("PLA-\xC3\xBC" "CF"));
}

void TestCoreLib::stringsToInt_data()
{
    // Measured with QString::toInt in Qt 6.12
    QTest::addColumn<QByteArray>("text");
    QTest::addColumn<int>("value");
    QTest::addColumn<bool>("ok");
    QTest::newRow("plain") << "205"_ba << 205 << true;
    QTest::newRow("blanks") << "\t 205\n"_ba << 205 << true;
    QTest::newRow("plus") << "+205"_ba << 205 << true;
    QTest::newRow("minus") << "-5"_ba << -5 << true;
    QTest::newRow("zeros") << "0007"_ba << 7 << true;
    QTest::newRow("max") << "2147483647"_ba << 2147483647 << true;
    QTest::newRow("min") << "-2147483648"_ba << int(-2147483647 - 1) << true;
    QTest::newRow("over") << "2147483648"_ba << 0 << false;
    QTest::newRow("far over") << "99999999999999999999"_ba << 0 << false;
    QTest::newRow("decimal") << "205.0"_ba << 0 << false;
    QTest::newRow("hex") << "0x10"_ba << 0 << false;
    QTest::newRow("exponent") << "2e2"_ba << 0 << false;
    QTest::newRow("empty") << ""_ba << 0 << false;
    QTest::newRow("sign only") << "+"_ba << 0 << false;
    QTest::newRow("two signs") << "+-5"_ba << 0 << false;
    QTest::newRow("sign blank") << "- 5"_ba << 0 << false;
    QTest::newRow("nbsp") << "\xC2\xA0" "7"_ba << 0 << false;
    QTest::newRow("arabic digit") << "\xD9\xA3"_ba << 0 << false;
    // Qt reads up to the first NUL
    QTest::newRow("nul end") << "15\0"_ba << 15 << true;
    QTest::newRow("nul junk") << "15\0junk"_ba << 15 << true;
    QTest::newRow("nul first") << "\0" "15"_ba << 0 << false;
}

void TestCoreLib::stringsToInt()
{
    QFETCH(QByteArray, text);
    QFETCH(int, value);
    QFETCH(bool, ok);
    bool got = !ok;
    QCOMPARE(osc::toInt(text.toStdString(), &got), value);
    QCOMPARE(got, ok);
    QCOMPARE(osc::toInt(text.toStdString()), value);
    // Still as Qt measures it today
    bool qtOk = false;
    QCOMPARE(QString::fromUtf8(text).toInt(&qtOk), value);
    QCOMPARE(qtOk, ok);
}

void TestCoreLib::jsonWriteAndLookup()
{
    // QJsonDocument::Compact: sorted keys, its escapes
    QCOMPARE(osc::jsonText({{"b", "x"}, {"a", "q\"\\/\b\f\n\r\t\x01\x7F\xC3\xA9"}}),
             std::string("{\"a\":\"q\\\"\\\\/\\b\\f\\n\\r\\t\\u0001\x7F\xC3\xA9\",\"b\":\"x\"}"));
    QCOMPARE(osc::jsonText({{"k", "1"}, {"k", "2"}}), std::string("{\"k\":\"2\"}"));
    QCOMPARE(osc::jsonText({}), std::string("{}"));
    const osc::JsonObject o{{"k", {osc::JsonValue::Kind::String, "1"}}, {"k", {osc::JsonValue::Kind::Number, "2"}}};
    QCOMPARE(osc::jsonValue(o, "k").text, std::string("2"));
    QVERIFY(osc::jsonValue(o, "k").kind == osc::JsonValue::Kind::Number);
    QVERIFY(osc::jsonValue(o, "x").kind == osc::JsonValue::Kind::Missing);
}

void TestCoreLib::openSpoolTypes()
{
    namespace s = osc::openspool;
    QCOMPARE(s::typeForMaterial(" pla "), std::string("PLA"));
    QCOMPARE(s::typeForMaterial("Silk PLA"), std::string("PLA"));
    QCOMPARE(s::typeForMaterial("PLA Aero"), std::string("PLA-AERO"));
    QCOMPARE(s::typeForMaterial("PA12-CF15"), std::string("PA-CF"));
    QCOMPARE(s::typeForMaterial("TPU-95A"), std::string("TPU"));
    QCOMPARE(s::typeForMaterial("PC+ABS"), std::string()); // blend
    QCOMPARE(s::typeForMaterial("Wood"), std::string());
    QCOMPARE(s::typeForMaterial(""), std::string());
    QVERIFY(s::typeFitsMaterial("TPU-AMS", "TPU-95A"));
    QVERIFY(!s::typeFitsMaterial("PLA", "PETG"));
    QVERIFY(s::typeFitsMaterial("", "PETG"));
    QCOMPARE(s::typeHint("PETG", "PLA").render(),
             std::string("The filament type PETG does not fit the material PLA."));
    for (const auto &[type, material] : {std::pair{"PLA", "PLA+"}, std::pair{"TPU-AMS", "TPU-95A"},
                                         std::pair{"", "PETG"}, std::pair{" ", "PETG"}, std::pair{"PETG", ""},
                                         std::pair{"PETG", "PEEK"}, std::pair{"ABS", "PC+ABS"}})
        QVERIFY2(s::typeHint(type, material).isEmpty(), material);
    QCOMPARE(s::materialForType("tpu", {"PLA", "TPU-95A"}), std::string("TPU-95A"));
    QCOMPARE(s::materialForType("PETG", {"PLA"}), std::string());
    QCOMPARE(s::materialForType(" ", {"PLA"}), std::string());
    int lo = 0, hi = 0;
    QVERIFY(s::defaultTemperatures("pa6-cf", &lo, &hi));
    QCOMPARE(lo, 260);
    QCOMPARE(hi, 300);
    QVERIFY(!s::defaultTemperatures("WOOD", &lo, &hi));
    const auto filled = [](const char *type, int from, int to) {
        const bool typical = s::fillTemperatures(type, &from, &to);
        return std::make_tuple(typical, from, to);
    };
    QCOMPARE(filled("PLA", 205, 215), std::make_tuple(false, 205, 215)); // of the product
    QCOMPARE(filled("PLA", 0, 0), std::make_tuple(true, 190, 240));
    QCOMPARE(filled("pa6-cf", 0, 0), std::make_tuple(true, 260, 300));
    for (const char *none : {"PET-CF", "EVA", ""})
        QCOMPARE(filled(none, 0, 99), std::make_tuple(true, 0, 0));
    QCOMPARE(s::normalizeHex(" #ff8800 "), std::string("FF8800"));
    QCOMPARE(s::normalizeHex("FF8800CC"), std::string("FF8800CC"));
    QCOMPARE(s::normalizeHex("FF880"), std::string());
    QCOMPARE(s::normalizeHex("GG8800"), std::string());
    QCOMPARE(s::filamentTypes().size(), size_t(33));
}

static osc::taganalysis::Report blankClassic();

void TestCoreLib::bambuReadCheck()
{
    namespace a = osc::taganalysis;
    const auto reasons = [](const a::Report &r, std::vector<int> *unread) {
        std::vector<std::string> out;
        for (const osc::Text &text : osc::bambu::readCheck(r, unread))
            out.push_back(text.render());
        return out;
    };
    const char *notBambu = "only genuine Bambu Lab tags (keys derived from the UID)";
    const char *not1K = "Bambu Lab tags are MIFARE Classic 1K";
    std::vector<int> unread = {9};
    a::Report r = blankClassic();
    for (a::Sector &s : r.sectors) {
        s.kind = a::SectorKind::Bambu;
        s.blocks = osc::Bytes(64, 'b');
    }
    r.content = a::Content::Bambu;
    QCOMPARE(reasons(r, &unread), list({}));
    QVERIFY(unread.empty());
    // A read error is no other tag
    r.sectors[3].blocks.clear();
    r.sectors[4].blocks.clear();
    r.content = a::Content::Unknown;
    QCOMPARE(reasons(r, &unread), list({}));
    QCOMPARE(unread, (std::vector<int>{3, 4}));
    // Other tags
    a::Report other = blankClassic();
    QCOMPARE(reasons(other, &unread), list({notBambu}));
    QVERIFY(unread.empty());
    for (a::Sector &s : other.sectors)
        s.blocks = osc::Bytes(64, '\0');
    other.content = a::Content::Empty;
    QCOMPARE(reasons(other, &unread), list({notBambu}));
    for (const char *type : {"MIFARE_4K", "ULTRALIGHT_NTAG"}) {
        other.identity.type = type;
        QCOMPARE(reasons(other, &unread), list({not1K}));
        QVERIFY(unread.empty());
    }
    QCOMPARE(reasons({}, &unread), list({not1K}));
    QCOMPARE(osc::bambu::notSavedText("/x").render(), std::string("The tag could not be saved in /x."));
    QCOMPARE(std::string(osc::bambu::notSavedText("/x").context()), std::string("BambuRead"));
}

void TestCoreLib::modeRule()
{
    namespace t = osc::tagid;
    using Mode = t::Mode;
    const auto tag = [](const char *type, const char *uid, std::vector<std::string> magic = {}) {
        t::Identity id;
        id.uid = uid;
        id.type = type;
        id.magicChecked = true;
        id.magic = std::move(magic);
        return id;
    };
    // The list with notes follows the one rule
    for (const t::Identity &id : {tag("MIFARE_1K", "3A1C6DAE"), tag("MIFARE_1K", "3A1C6DAE", {"gen2"}),
                                  tag("MIFARE_4K", "3A1C6DAE"), tag("MIFARE_MINI", "3A1C6DAE"),
                                  tag("ULTRALIGHT_NTAG", "04B1C2D3E4F506"), tag("ISO15693", "E004010812345678"),
                                  tag("UNKNOWN", "3A1C6DAE")}) {
        const std::vector<t::ModeFit> fits = t::modes(id);
        QCOMPARE(fits.size(), size_t(6));
        for (const t::ModeFit &fit : fits)
            QVERIFY2(fit.possible == t::modePossible(id, fit.mode), (id.type + " " + t::modeName(fit.mode).render()).c_str());
    }
    QVERIFY(t::modePossible(tag("MIFARE_1K", "3A1C6DAE"), Mode::OpenSpool));
    QVERIFY(!t::modePossible(tag("MIFARE_MINI", "3A1C6DAE"), Mode::OpenSpool));
    QVERIFY(!t::modePossible(tag("MIFARE_1K", "3A1C6DAE"), Mode::OpenPrintTag));
    QVERIFY(t::modePossible(tag("ISO15693", "E004010812345678"), Mode::OpenPrintTag));
    QVERIFY(!t::modePossible(tag("MIFARE_1K", "3A1C6DAE"), Mode::BambuClone));
    QVERIFY(t::modePossible(tag("MIFARE_1K", "3A1C6DAE", {"gen2"}), Mode::BambuClone));
    // No tag: nothing fits
    for (const Mode m : {Mode::Spoolman, Mode::OpenSpool, Mode::OpenPrintTag, Mode::TigerTag, Mode::BambuRead, Mode::BambuClone})
        QVERIFY(!t::modePossible({}, m));
    QCOMPARE(std::string(t::gateName(Mode::OpenSpool)), std::string("OpenSpool"));
    QCOMPARE(std::string(t::gateName(Mode::TigerTag)), std::string("TigerTag"));
    QVERIFY(!t::gateName(Mode::BambuRead) && !t::gateName(Mode::BambuClone));
}

void TestCoreLib::directClonePath()
{
    namespace t = osc::tagid;
    using Path = t::ClonePath;
    const auto path = [](std::vector<std::string> magic, int probe) {
        t::Identity id;
        id.uid = "3A1C6DAE";
        id.type = "MIFARE_1K";
        id.magicChecked = true;
        id.magic = std::move(magic);
        return t::directPath(id, probe);
    };
    QVERIFY(path({"fuid"}, -1) == Path::Fuid);
    QVERIFY(path({"fuid", "gen2"}, 1) == Path::Fuid);
    QVERIFY(path({"gen2"}, 0) == Path::Cuid);
    QVERIFY(path({"gen2", "gen3"}, 0) == Path::Cuid);
    // Only the write probe tells
    QVERIFY(path({}, 1) == Path::Cuid);
    QVERIFY(path({"gen1b"}, 1) == Path::Cuid);
    QVERIFY(path({}, -1) == Path::None);
    QVERIFY(path({}, 0) == Path::None);
    // OmniSpool cannot write these
    QVERIFY(path({"gen3"}, 1) == Path::None);
    QVERIFY(path({"gdm"}, 1) == Path::None);
    QVERIFY(path({"gen4gtu"}, -1) == Path::None);
    t::Identity plain;
    QVERIFY(t::directPath(plain) == Path::None);
}

void TestCoreLib::bambuKeep()
{
    namespace b = osc::bambu;
    using Found = b::Found;
    using Keep = b::Keep;
    const auto dump = [](const std::string &uid, char fill = 'a') {
        return b::Dump{uid, osc::Bytes(1024, fill)};
    };
    const std::string uid = "3A1C6DAE";
    QCOMPARE(b::judge(uid, false, {}, true), Found::Kept);
    QCOMPARE(b::judge(uid, true, dump(uid), false), Found::Dump);
    QCOMPARE(b::judge(uid, true, dump("3a1c6dae"), true), Found::Dump);
    QCOMPARE(b::judge(uid, true, dump("3A1C6DAF"), true), Found::Kept);
    QCOMPARE(b::judge(uid, true, {}, true), Found::Broken);
    QCOMPARE(b::judge(uid, true, {}, false), Found::None); // of the collection
    QCOMPARE(b::keep(Found::None, {}, dump(uid)), Keep::Save);
    QCOMPARE(b::keep(Found::Broken, {}, dump(uid)), Keep::Replace);
    QCOMPARE(b::keep(Found::Kept, {}, dump(uid)), Keep::Unusable);
    QCOMPARE(b::keep(Found::Dump, dump(uid), dump(uid)), Keep::Stored);
    QCOMPARE(b::keep(Found::Dump, dump(uid, 'b'), dump(uid)), Keep::Differs);
    for (const Keep keep : {Keep::Save, Keep::Replace, Keep::Stored, Keep::Differs, Keep::Unusable}) {
        const std::string text = b::keepText(keep, uid).render();
        QCOMPARE(text.empty(), keep == Keep::Save || keep == Keep::Replace);
        QVERIFY(text.empty() || keep == Keep::Stored || text.find(uid) != std::string::npos);
        QVERIFY(text.find("dump") == std::string::npos); // a display calls it scan
    }
    for (const std::string &name : {uid, std::string(20, 'x'), std::string("0")})
        QVERIFY2(b::isFileName(name), name.c_str());
    for (const std::string &name : {std::string(), std::string(21, 'x'), std::string("../x"), std::string("a/b"),
                                    std::string("a.b"), std::string("a\n"), std::string("a\0", 2)})
        QVERIFY2(!b::isFileName(name), name.c_str());
    QVERIFY(b::isCloneUid("3A1C6DAE") && b::isCloneUid("3a1c6dae"));
    for (const char *other : {"", "3A1C6D", "3A1C6DAG", "04A1B2C3D4E5F6", "3A1C6DAE\n"})
        QVERIFY2(!b::isCloneUid(other), other);
    // The file as QJsonDocument writes it
    const std::string json = dump(uid).toJson();
    const QByteArray bytes(json.data(), qsizetype(json.size()));
    const QJsonDocument doc = QJsonDocument::fromJson(bytes);
    QCOMPARE(doc.toJson(QJsonDocument::Compact), bytes);
    QCOMPARE(doc.object().value(u"uid"_s).toString(), u"3A1C6DAE"_s);
    QCOMPARE(doc.object().value(u"blocks"_s).toArray().size(), 64);
}

void TestCoreLib::bambuDraw()
{
    const std::vector<std::string> names{"A", "B", "C", "D", "E"};
    int asked = 0;
    std::string good;
    const auto draw = [&](std::uint32_t count, std::uint32_t random, const std::string &before) {
        asked = 0;
        return osc::bambu::draw(count, random, before, [&](std::uint32_t i) { return names.at(i); },
                                [&](const std::string &uid) {
                                    ++asked;
                                    return good.find(uid) != std::string::npos;
                                });
    };
    good = "ABCDE";
    QCOMPARE(draw(0, 7, "A"), -1);
    QCOMPARE(asked, 0);
    QCOMPARE(draw(1, 7, "A"), 0); // no other one
    QCOMPARE(draw(2, 0, "A"), 1);
    QCOMPARE(draw(2, 1, "B"), 0);
    QCOMPARE(draw(2, 1, "A"), 1);
    QCOMPARE(draw(3, UINT32_MAX, ""), int(UINT32_MAX % 3));
    QCOMPARE(asked, 1);
    good = "BD";
    QCOMPARE(draw(5, 2, ""), 3);
    QCOMPARE(draw(5, 4, ""), 1); // over the end
    good.clear();
    QCOMPARE(draw(5, 0, ""), -1);
    QCOMPARE(asked, 3);
    QCOMPARE(draw(2, 0, ""), -1);
    QCOMPARE(asked, 2);
}

void TestCoreLib::openSpoolSizeText()
{
    const auto text = [](int bytes) {
        return QString::fromStdString(osc::openspool::sizeText(osc::Bytes(size_t(bytes), 'x')).render());
    };
    for (const int fits : {1, 141, 142, 491})
        QCOMPARE(text(fits), QString());
    QCOMPARE(text(492), u"Too much data for NTAG215."_s);
    // Without terminator it just fits a 1K tag
    QCOMPARE(text(716), u"Too much data for NTAG215."_s);
    QCOMPARE(text(717), u"Too much data for NTAG215, MIFARE Classic 1K."_s);
    QCOMPARE(text(867), u"Too much data for NTAG215, MIFARE Classic 1K."_s);
    QCOMPARE(text(868), u"Too much data for NTAG215, NTAG216, MIFARE Classic 1K."_s);
    QCOMPARE(text(3356), u"Too much data for NTAG215, NTAG216, MIFARE Classic 1K."_s);
    QCOMPARE(text(3357), u"Too much data for NTAG215, NTAG216, MIFARE Classic 1K, MIFARE Classic 4K."_s);
    // As ArduinoJson 7 indents it
    using osc::openspool::indentedSize;
    QCOMPARE(indentedSize(R"({"a":1,"b":2})"), std::string("{\r\n  \"a\": 1,\r\n  \"b\": 2\r\n}").size());
    QCOMPARE(indentedSize(R"({"a":1,"b":2})"), size_t(25));
    QCOMPARE(indentedSize(R"({"a":[1,{}],"b":[]})"),
             std::string("{\r\n  \"a\": [\r\n    1,\r\n    {}\r\n  ],\r\n  \"b\": []\r\n}").size());
    QCOMPARE(indentedSize("{\"a\":\"{,:\\\"[]\"}"), std::string("{\r\n  \"a\": \"{,:\\\"[]\"\r\n}").size());
    for (const char *flat : {"", "{}", "[]", "1", "}"})
        QCOMPARE(indentedSize(flat), std::string(flat).size());
    // OpenSpool's firmware takes 1024 bytes, indented
    osc::openspool::Data d;
    const auto note = [&d](size_t letters) {
        d.note = std::string(letters, 'n');
        return osc::openspool::sizeText(osc::openspool::toNdefMessage(d)).render();
    };
    const std::string tags = "Too much data for NTAG215, NTAG216, MIFARE Classic 1K.";
    // Flat: 5 more bytes per member, 2 more
    const std::string bare = osc::openspool::toJson(d);
    const size_t members = size_t(std::count(bare.begin(), bare.end(), ':')) + 1;
    const size_t most = 1024 - bare.size() - std::string(",\"note\":\"\"").size() - 5 * members - 2;
    QCOMPARE(note(most), tags);
    QCOMPARE(note(most + 1), tags + "\nToo much data for readers with OpenSpool's own firmware.");
    QVERIFY(note(10).empty());
}

void TestCoreLib::openPrintTagSizeText()
{
    osc::opt::Spec spec = openPrintTagSpec();
    for (auto &field : spec.fields[int(osc::opt::Region::Main)]) {
        if (field.name == "brand_name")
            field.maxLength = 0;
    }
    const auto text = [&spec](int letters) {
        osc::opt::Fields main;
        if (letters > 0)
            main["brand_name"] = osc::opt::textValue(std::string(size_t(letters), 'A'));
        return QString::fromStdString(osc::opt::sizeText(spec, main).render());
    };
    for (const int fits : {0, 1, 47, 225})
        QCOMPARE(text(fits), QString());
    QCOMPARE(text(226), u"Too much data for an ICODE SLIX2 tag."_s); // 231 of 230 bytes
}

void TestCoreLib::openPrintTagLabels()
{
    const osc::Text raw = OSC_TR("opt", "%1 must be greater than 0.").arg("min_print_temperature");
    QCOMPARE(raw.render(), std::string("min_print_temperature must be greater than 0."));
    QCOMPARE(osc::opt::withLabels(raw).render(), std::string("Nozzle temperature (min) must be greater than 0."));
    // Unknown fields and nested texts stay
    const osc::Text other = OSC_TR("opt", "%1 expects %2.").arg("own_field").arg(OSC_TR("opt", "a number"));
    QCOMPARE(osc::opt::withLabels(other).render(), std::string("own_field expects a number."));
    const osc::Text time = OSC_TR("opt", "%1 expects %2.").arg("drying_time").arg(OSC_TR("opt", "a number"));
    QCOMPARE(osc::opt::withLabels(time).render(), std::string("Drying time expects a number."));
    const osc::Text nested = osc::Text("", "%1 %2").arg(raw).arg("density");
    QCOMPARE(osc::opt::withLabels(nested).render(),
             std::string("Nozzle temperature (min) must be greater than 0. Density"));
    QVERIFY(osc::opt::withLabels(osc::Text()).isEmpty());
}

void TestCoreLib::openPrintTagMaterialType()
{
    osc::opt::Spec spec;
    QVERIFY(osc::opt::materialTypeFor(spec, "PLA").empty()); // no list
    spec.enums["material_type"] = {{0, "PLA", {}}, {30, "PETG", {}}};
    QCOMPARE(osc::opt::materialTypeFor(spec, " petg "), std::string("PETG"));
    QCOMPARE(osc::opt::materialTypeFor(spec, "PLA"), std::string("PLA"));
    for (const char *other : {"", " ", "PL", "HTPLA+", "PLAX", "WOOD", "PLA+PETG", "PETG/PLA", "PA", "PA-CF", "PE"})
        QVERIFY2(osc::opt::materialTypeFor(spec, other).empty(), other);
    spec.enums["material_type"] = {{0, "PLA", {}},  {1, "PETG", {}},  {3, "ABS", {}}, {5, "PC", {}},
                                   {8, "PA6", {}},  {10, "PA12", {}}, {11, "PA66", {}}, {16, "PET", {}}};
    const std::pair<const char *, const char *> known[] = {
        {"PLA+", "PLA"},       {"pla+ wood", "PLA"}, {"Silk PLA", "PLA"},   {"PLA-CF", "PLA"},     {"PLA+PLA", "PLA"},
        {"ABS+GF20", "ABS"},   {"PA6-CF20", "PA6"},  {"PA 12 CF", "PA12"},  {"PA6.6", "PA66"},     {"PET-CF", "PET"},
        {"PET-G", "PETG"},     {"PETG-CF", "PETG"},  {"PC+FR", "PC"},       {"PC+ABS", ""},        {"PC/ABS CF", ""},
        {"PA 6.6", "PA66"},    {"PA 6 6 CF", "PA66"}, {"PA 6", "PA6"},      {"PLA 2.0", "PLA"},    {"PET 85A", "PET"},
        // No PA6, and PA is not listed
        {"PA 6.12", ""},       {"PA6/66", ""},       {"PA6.10", ""},        {"PA+ABS", ""},        {"ABS/PA", ""},
        {"PE/ABS", ""},        {"Support for PA/PET", ""}};
    for (const auto &[material, type] : known)
        QCOMPARE(osc::opt::materialTypeFor(spec, material), std::string(type));
}

void TestCoreLib::spoolmanFirstColor()
{
    const auto color = [](const char *hex) {
        osc::spoolman::Spool spool;
        spool.colorHex = hex;
        return spool.firstColor();
    };
    QCOMPARE(color("ff8800"), std::string("FF8800"));
    QCOMPARE(color("FF0000,00FF00"), std::string("FF0000"));
    QCOMPARE(color("FF000080"), std::string("FF0000")); // without alpha
    QCOMPARE(color(" #00ff00 "), std::string("00FF00"));
    for (const char *bad : {"", "12345", "1234567", "GG0000", ",FF0000"})
        QVERIFY2(color(bad).empty(), bad);
}

void TestCoreLib::openSpoolJson()
{
    namespace s = osc::openspool;
    s::Data d;
    d.type = " PLA ";
    d.brand = "Prusament";
    d.colorHex = "#ff8800";
    d.minTemp = 205;
    d.maxTemp = 225;
    d.note = " Gr\xC3\xBCn \"x\" ";
    QVERIFY(s::validate(d).empty());
    QCOMPARE(s::toJson(d), std::string("{\"brand\":\"Prusament\",\"color_hex\":\"FF8800\",\"max_temp\":\"225\","
                                       "\"min_temp\":\"205\",\"note\":\"Gr\xC3\xBCn \\\"x\\\"\",\"protocol\":\"openspool\","
                                       "\"type\":\"PLA\",\"version\":\"1.0\"}"));
    // Same bytes as QJsonDocument writes
    const QJsonObject expected{{u"protocol"_s, u"openspool"_s}, {u"version"_s, u"1.0"_s},  {u"type"_s, u"PLA"_s},
                               {u"color_hex"_s, u"FF8800"_s},   {u"brand"_s, u"Prusament"_s},
                               {u"min_temp"_s, u"205"_s},       {u"max_temp"_s, u"225"_s},
                               {u"note"_s, u"Grün \"x\""_s}};
    QCOMPARE(QByteArray::fromStdString(s::toJson(d)), QJsonDocument(expected).toJson(QJsonDocument::Compact));
    QCOMPARE(s::jsonMembers(d).size(), size_t(8));
    // Fields of other programs: kept as they are
    s::Data back;
    osc::Text problem;
    using Kind = osc::JsonValue::Kind;
    QVERIFY(s::fromJson({{"protocol", {Kind::String, "openspool"}}, {"type", {Kind::String, "PLA"}},
                         {"subtype", {Kind::String, "S\"k"}}, {"bed_min_temp", {Kind::Number, "50"}},
                         {"list", {Kind::Other, "[1,\"a\"]"}}, {"unread", {Kind::Other, ""}}}, &back, &problem));
    QCOMPARE(back.others.size(), size_t(3));
    QCOMPARE(s::toJson(back), std::string("{\"bed_min_temp\":50,\"brand\":\"\",\"color_hex\":\"\",\"list\":[1,\"a\"],"
                                          "\"max_temp\":\"0\",\"min_temp\":\"0\",\"protocol\":\"openspool\","
                                          "\"subtype\":\"S\\\"k\",\"type\":\"PLA\",\"version\":\"1.0\"}"));
    // Invalid values: one text each
    s::Data bad;
    bad.colorHex = "FF8800CC";
    bad.minTemp = 300;
    bad.maxTemp = 200;
    bad.weight = "1.5";
    bad.diameter = "-1";
    const std::vector<osc::Text> errors = s::validate(bad);
    QCOMPARE(errors.size(), size_t(6));
    QCOMPARE(errors[3].render(), std::string("Enter both nozzle temperatures, the lower one first, at most 500 \xC2\xB0" "C."));
    bad.weight = " 1000 ";
    // A diameter is a positive, finite number
    for (const char *diameter : {"inf", "+INF", "nan", "0", "0e999", "-0.05", "1,75", "0x1p3", ".", "1e+", "1.5e3x",
                                 "1e999", "1e-400"}) {
        bad.diameter = diameter;
        QVERIFY2(s::validate(bad).size() == size_t(5), diameter);
    }
    for (const char *diameter : {"1.75", " 2.85 ", ".5", "5.", "1.e5", ""}) {
        bad.diameter = diameter;
        QVERIFY2(s::validate(bad).size() == size_t(4), diameter);
    }
}

void TestCoreLib::openSpoolRead()
{
    namespace s = osc::openspool;
    using K = osc::JsonValue::Kind;
    s::Data d;
    osc::Text error;
    const osc::JsonObject ok{{"protocol", {K::String, "openspool"}},  {"type", {K::String, " PETG "}},
                             {"min_temp", {K::Number, "230"}},        {"max_temp", {K::String, " 250 "}},
                             {"color_hex", {K::String, "#00ff00"}},   {"weight", {K::Number, "1000"}},
                             {"brand", {K::Other, ""}}};
    QVERIFY(s::fromJson(ok, &d, &error));
    QCOMPARE(d.type, std::string("PETG"));
    QCOMPARE(d.minTemp, 230);
    QCOMPARE(d.maxTemp, 250);
    QCOMPARE(d.colorHex, std::string("00FF00"));
    QCOMPARE(d.weight, std::string("1000"));
    QVERIFY(d.brand.empty());
    // protocol must be the exact string
    for (const osc::JsonValue &v : {osc::JsonValue{K::String, " openspool"}, osc::JsonValue{K::Number, "1"},
                                    osc::JsonValue{}}) {
        QVERIFY(!s::fromJson({{"protocol", v}}, &d, &error));
        QCOMPARE(error.render(), std::string("This is not an OpenSpool tag."));
    }
    // NDEF round trip through the caller's parser
    s::Data w;
    w.type = "PLA";
    w.brand = "B";
    w.colorHex = "FF8800";
    w.minTemp = 200;
    w.maxTemp = 220;
    const osc::JsonParser qt = [](const osc::Bytes &json, osc::JsonObject *o) {
        const QJsonDocument doc = QJsonDocument::fromJson(corebridge::toQByteArray(json));
        if (doc.isObject())
            *o = corebridge::toJsonObject(doc.object());
        return doc.isObject();
    };
    QVERIFY(s::fromNdefMessage(s::toNdefMessage(w), qt, &d, &error));
    QCOMPARE(d.brand, std::string("B"));
    QCOMPARE(d.maxTemp, 220);
    QVERIFY(!s::fromNdefMessage("\xD1", qt, &d, &error));
    QCOMPARE(error.render(), std::string("The OpenSpool data on the tag is damaged."));
    const osc::Bytes text = osc::ndef::encodeMessage({{osc::ndef::TnfMimeMedia, "application/json", "[1]"}});
    QVERIFY(!s::fromNdefMessage(text, qt, &d, &error));
    QCOMPARE(error.render(), std::string("The OpenSpool data on the tag is damaged."));
    QVERIFY(!s::fromNdefMessage(text, osc::JsonParser(), &d, &error));
    QVERIFY(!s::fromNdefMessage(osc::ndef::encodeMessage({{1, "T", "x"}}), qt, &d, &error));
    QCOMPARE(error.render(), std::string("This is not an OpenSpool tag."));
}

void TestCoreLib::tagKeys()
{
    namespace k = osc::tagkeys;
    const osc::bambu::Dump none;
    k::Keys keys = k::forUid("000AF845", 16, none, hmac);
    QCOMPARE(keys.classicA.size(), size_t(16));
    QCOMPARE(keys.classicA[0].size(), size_t(5)); // transport, MAD, NDEF, Bambu, zero
    QCOMPARE(osc::toHex(keys.classicA[0][3].key), std::string("5CD3F9B4DAC7"));
    QVERIFY(keys.classicA[0][3].source == k::Source::Bambu);
    QCOMPARE(keys.classicB[0].size(), size_t(3)); // transport, Bambu, zero
    QCOMPARE(keys.classicB[0][1].key, osc::bambu::Dump::deriveKeysB(hex("000AF845"), hmac)[0]);
    QVERIFY(keys.classicB[0][1].source == k::Source::Bambu);
    // 4K: no Bambu keys; bad UID: none either
    QCOMPARE(k::forUid("000AF845", 40, none, hmac).classicA[0].size(), size_t(4));
    QCOMPARE(k::forUid("000AF845", 40, none, hmac).classicB[0].size(), size_t(2));
    QCOMPARE(k::forUid("0G0AF845", 16, none, hmac).classicA[0].size(), size_t(4));
    QVERIFY(k::forUid("000AF845", 0, none, hmac).classicA.empty());
    // Dump keys of the same UID, any case
    std::vector<std::string> blocks(64, std::string(32, '0'));
    blocks[3] = "A1A2A3A4A5A6" "FF078069" "B1B2B3B4B5B6";
    const osc::bambu::Dump dump = osc::bambu::Dump::fromHexBlocks("000af845", blocks);
    keys = k::forUid("000AF845", 16, dump, hmac);
    QCOMPARE(osc::toHex(keys.classicB[0][1].key), std::string("B1B2B3B4B5B6"));
    QVERIFY(keys.classicB[0][1].source == k::Source::Dump);
    QCOMPARE(k::forUid("11223344", 16, dump, hmac).classicB[0].size(), size_t(3));
    // Password once, wrong length ignored
    k::addPassword(&keys, "123456");
    k::addPassword(&keys, "123456");
    k::addPassword(&keys, "12345");
    QCOMPARE(keys.ntagPasswords.size(), size_t(1));
    QCOMPARE(keys.classicB[5].back().key, osc::Bytes("123456"));
    k::Keys more;
    more.classicA = {{{osc::Bytes(6, '\x11'), k::Source::Read}, {osc::Bytes(6, '\x11'), k::Source::Read}}};
    const size_t before = keys.classicA[0].size();
    k::addKeys(&keys, more);
    QCOMPARE(keys.classicA[0].size(), before + 1); // duplicate once
    QCOMPARE(keys.classicA[0].back().key, osc::Bytes(6, '\x11'));
    QCOMPARE(keys.classicA[1].size(), keys.classicA[2].size());
    QCOMPARE(k::sourceName(k::Source::Read).render(), std::string("readable"));
    QCOMPARE(k::sourceName(k::Source::Dump).render(), std::string("saved data"));
}

void TestCoreLib::readerInfo()
{
    osc::ReaderInfo r;
    QVERIFY(!r.isSupported());
    QCOMPARE(osc::ReaderInfo::protocolOf(0), 1);
    QCOMPARE(osc::ReaderInfo::protocolOf(-5), 1);
    QCOMPARE(osc::ReaderInfo::protocolOf(19), 19);
    QCOMPARE(osc::ReaderInfo::limitOf(-1), osc::ReaderInfo::DefaultLimit);
    QCOMPARE(osc::ReaderInfo::limitOf(0), osc::ReaderInfo::DefaultLimit);
    QCOMPARE(osc::ReaderInfo::limitOf(64), 64);
    QCOMPARE(osc::ReaderInfo::limitOf(1LL << 40), 2147483647);
    r.valid = true;
    r.protocol = 16;
    r.commands = {"ping"};
    r.readers = {{"pn532", "1.6", {"iso14443a"}, {"bits", "nocrc"}, "i2c"}, {}};
    QVERIFY(r.isSupported());
    QVERIFY(r.supports("ping"));
    QVERIFY(!r.supports("Ping"));
    QVERIFY(r.hasChip());
    QVERIFY(!r.hasChip(1));
    QVERIFY(!r.hasChip(-1));
    QVERIFY(!r.hasChip(2));
    QVERIFY(r.hasRf("iso14443a"));
    QVERIFY(r.hasFullRaw());
    r.readers[0].raw = {"bits"};
    QVERIFY(!r.hasFullRaw());
    QVERIFY(!r.hasEvent("progress"));
}

void TestCoreLib::tagIdentityReply()
{
    namespace t = osc::tagid;
    t::SelectReply r;
    r.status = "ok";
    r.uid = "04a1b2c3d4e5f6";
    r.atqa = "0044";
    r.sak = "00";
    r.type = "ULTRALIGHT_NTAG";
    r.getver = "0004040201000F03";
    t::Identity id = t::fromReply(r);
    QCOMPARE(id.uid, std::string("04A1B2C3D4E5F6"));
    QCOMPARE(id.ntagModel(), std::string("NTAG213"));
    QVERIFY(!id.sigRead);
    QCOMPARE(t::describe(id).render(), std::string("NTAG213, UID 04A1B2C3D4E5F6, ATQA 0044, SAK 00"));
    r.getver = "0053040201000F03"; // other vendor
    QCOMPARE(t::fromReply(r).chipName().render(), std::string("NTAG213 compatible"));
    // Invalid: status, odd or non-hex UID, empty UID
    for (const char *uid : {"04A", "0G", "", "04AB\n"}) {
        t::SelectReply bad = r;
        bad.uid = uid;
        QVERIFY(!t::fromReply(bad).isValid());
    }
    t::SelectReply failed = r;
    failed.status = "no_tag";
    QVERIFY(!t::fromReply(failed).isValid());
    t::SelectReply slix;
    slix.status = "ok";
    slix.uid = "E004010812345678";
    slix.type = t::TypeIso15693;
    QCOMPARE(t::modes(t::fromReply(slix))[2].note.render(),
             std::string("NDEF on ICODE SLIX2, with password protection or lock if wanted"));
    QCOMPARE(osc::tagkeys::forUid("000AF845\n", 16, osc::bambu::Dump(), hmac).classicA[0].size(), size_t(4));
    // Bad hex fields stay empty
    r.getver = "XYZ";
    r.hasMagic = true;
    r.magic = {"gen2", "xyz"};
    id = t::fromReply(r);
    QVERIFY(id.getver.empty());
    QVERIFY(id.magicChecked);
    QCOMPARE(t::magicDescriptions(id).back().render(), std::string("xyz (unknown feature)."));
    // NFC-V with AFI and block count
    t::SelectReply v;
    v.status = "ok";
    v.uid = "E004010812345678";
    v.type = t::TypeIso15693;
    v.dsfid = "00";
    v.sysinfo = "0F" "785634120801" "04E0" "00" "01" "4F03" "01";
    id = t::fromReply(v);
    QVERIFY(id.isNfcV());
    QVERIFY(t::describe(id).render().find(", AFI 01") != std::string::npos);
    QVERIFY(t::originWarning(id).isEmpty());
}

void TestCoreLib::tagIdentityModes()
{
    namespace t = osc::tagid;
    t::Identity c;
    c.uid = "11223344";
    c.type = "MIFARE_1K";
    QCOMPARE(c.classicBlocks(), 64);
    QCOMPARE(c.chipName().render(), std::string("MIFARE Classic 1K"));
    QVERIFY(t::clonePath(c, nullptr) == t::ClonePath::Unknown);
    // Not probed: as the clone itself answers
    for (const t::ModeFit &fit : t::modes(c)) {
        if (fit.mode == t::Mode::BambuClone) {
            QVERIFY(!fit.possible);
            QCOMPARE(fit.note.render(), std::string("this reader cannot write clones yet"));
        }
    }
    c.magicChecked = true;
    osc::Text why;
    QVERIFY(t::clonePath(c, &why) == t::ClonePath::None);
    QVERIFY(why.render().find("The UID of this tag cannot be changed at the moment.") == 0);
    c.magic = {"gen1a"};
    QVERIFY(t::clonePath(c, &why) == t::ClonePath::None);
    c.magic = {"gen2", "gen4gtu"};
    QVERIFY(t::clonePath(c, nullptr) == t::ClonePath::Gen4Gtu);
    const std::vector<t::ModeFit> m = t::modes(c);
    QCOMPARE(m.size(), size_t(6));
    QVERIFY(m[1].possible); // OpenSpool on Classic
    QVERIFY(!m[2].possible);
    QVERIFY(m[3].mode == t::Mode::TigerTag && !m[3].possible);
    QCOMPARE(t::modeName(t::Mode::Spoolman).render(), std::string("Spoolman"));
    c.uid = "11223344556677";
    QCOMPARE(c.chipName().render(), std::string("MIFARE Classic 1K (7-byte UID)"));
    QVERIFY(t::clonePath(c, &why) == t::ClonePath::None);
    QVERIFY(t::modes(t::Identity()).empty());
    t::Identity u;
    u.uid = "04";
    u.sak = "%1";
    QCOMPARE(u.chipName().render(), std::string("Unknown tag (SAK %1)"));
}

void TestCoreLib::bridgeStrings()
{
    // A leading U+FEFF stays, both ways
    const QString bom = QString(QChar(0xFEFF)) + u"x"_s;
    QCOMPARE(corebridge::toStd(bom), std::string("\xEF\xBB\xBFx"));
    QCOMPARE(corebridge::fromStd("\xEF\xBB\xBFx"), bom);
    // Lone surrogates become U+FFFD, pairs stay
    const QString lone = u"04"_s + QChar(0xDCA3) + u"AB"_s;
    QCOMPARE(corebridge::toStd(lone), std::string("04\xEF\xBF\xBD" "AB"));
    const QString pair = QString::fromUtf8("\xF0\x9F\x98\x80");
    QCOMPARE(corebridge::toStd(pair), std::string("\xF0\x9F\x98\x80"));
    QCOMPARE(corebridge::toStd(QString(QChar(0xD800))), std::string("\xEF\xBF\xBD"));
    // So a broken UID stays invalid
    QJsonObject reply{{u"status"_s, u"ok"_s}, {u"uid"_s, lone}};
    QVERIFY(!tagid::fromResponse(reply).isValid());
    // JSON parser hook: objects only
    osc::JsonObject o;
    QVERIFY(!corebridge::parseJsonObject("", &o));
    QVERIFY(!corebridge::parseJsonObject("[1]", &o));
    QVERIFY(!corebridge::parseJsonObject("{", &o));
    QVERIFY(corebridge::parseJsonObject("\xEF\xBB\xBF{\"a\":\"\\ud800x\",\"n\":2.50,\"b\":true}", &o));
    QCOMPARE(osc::jsonValue(o, "a").text, std::string("\xEF\xBF\xBDx"));
    QCOMPARE(osc::jsonValue(o, "n").text, std::string("2.5"));
    QVERIFY(osc::jsonValue(o, "b").kind == osc::JsonValue::Kind::Bool);
    QCOMPARE(osc::jsonValue(o, "b").text, std::string("true"));
    QVERIFY(corebridge::parseJsonObject("{\"f\":false,\"z\":null,\"a\":[1],\"o\":{}}", &o));
    QCOMPARE(osc::jsonValue(o, "f").text, std::string("false"));
    for (const char *key : {"z", "a", "o"})
        QVERIFY(osc::jsonValue(o, key).kind == osc::JsonValue::Kind::Other);
    // Steps to the library and back
    const CommandSequence::Step step{QJsonObject{{u"cmd"_s, u"raw"_s}, {u"bits"_s, 7}, {u"crc"_s, true}, {u"x"_s, 2.5}},
                                     u"0A"_s, 300, u"100% %1"_s, {u"04AB"_s}, 1};
    const CommandSequence::Step back = fromCore(toCore(step));
    QCOMPARE(back.command, step.command);
    QCOMPARE(back.expect, step.expect);
    QCOMPARE(back.timeoutMs, 300);
    QCOMPARE(back.text, step.text);
    QCOMPARE(back.uids, step.uids);
    QCOMPARE(back.back, 1);
    QVERIFY(fromCore(toCore(CommandSequence::Step{})).text.isEmpty());
    // boundTo keeps the commands as given
    const QJsonObject odd{{u"cmd"_s, u"raw"_s}, {u"wupa"_s, true}, {u"list"_s, QJsonArray{1}}};
    const QList<CommandSequence::Step> bound = magicclone::boundTo(u"04AB"_s, {{odd, {}, 0, {}, {}}});
    QCOMPARE(bound.size(), 2);
    QCOMPARE(bound[1].command, odd);
    QCOMPARE(bound[1].uids, QStringList{u"04AB"_s});
    // UIDs: hex only, upper case
    QCOMPARE(osc::tagid::cleanUid("e004010812345678"), std::string("E004010812345678"));
    QCOMPARE(osc::tagid::cleanUid("04AB"), std::string("04AB"));
    QCOMPARE(osc::tagid::cleanUid("ABC"), std::string());
    QCOMPARE(osc::tagid::cleanUid("AB:CD"), std::string());
    QCOMPARE(osc::tagid::cleanUid("04AB\n"), std::string());
    QCOMPARE(osc::tagid::cleanUid(""), std::string());
}

void TestCoreLib::analysisClassify()
{
    namespace a = osc::taganalysis;
    using osc::tagkeys::Source;
    a::Sector s;
    QVERIFY(a::classify(s) == a::SectorKind::Unread);
    QCOMPARE(s.trailerCondition(), -1);
    s.keyA = {osc::mfc::transportKey(), Source::Transport};
    s.access = osc::Bytes("\xFF\x07\x80", 3);
    QVERIFY(a::classify(s) == a::SectorKind::Transport);
    QCOMPARE(s.trailerCondition(), 1);
    s.access = osc::Bytes("\x78\x77\x88", 3);
    QVERIFY(a::classify(s) == a::SectorKind::Other);
    s.keyA = {osc::Bytes(6, '\x11'), Source::Bambu};
    s.access = osc::Bytes("\x87\x87\x87", 3);
    QVERIFY(a::classify(s) == a::SectorKind::Bambu);
    s.keyA = {osc::mfc::madKeyA(), Source::Mad};
    s.index = 5;
    QVERIFY(a::classify(s) == a::SectorKind::Other); // MAD key only in 0 and 16
    s.index = 16;
    QVERIFY(a::classify(s) == a::SectorKind::Mad);
    s.keyA = {osc::mfc::ndefKeyA(), Source::Ndef};
    QVERIFY(a::classify(s) == a::SectorKind::Ndef);
    s.access = osc::Bytes("\xFF\x07", 2); // too short
    QCOMPARE(s.trailerCondition(), -1);
}

void TestCoreLib::analysisClassic()
{
    namespace a = osc::taganalysis;
    using osc::tagkeys::Source;
    const osc::JsonParser parse = corebridge::parseJsonObject;
    // 16 transport sectors with zero data: empty
    a::Report r;
    r.family = a::Family::Classic;
    r.identity.uid = "11223344";
    for (int i = 0; i < 16; ++i) {
        a::Sector s;
        s.index = i;
        s.keyA = {osc::mfc::transportKey(), Source::Transport};
        s.access = osc::Bytes("\xFF\x07\x80", 3);
        s.blocks = osc::Bytes(64, '\0');
        if (i == 0)
            s.blocks.replace(0, 4, "\x11\x22\x33\x44"); // UID ignored
        r.sectors.push_back(s);
    }
    a::evaluate(&r, parse, nullptr);
    QVERIFY(r.content == a::Content::Empty);
    QVERIFY(r.contentDetail.isEmpty());
    // Data in one sector: partly transport
    r.sectors[3].blocks[5] = '\x01';
    a::evaluate(&r, parse, nullptr);
    QVERIFY(r.content == a::Content::Partial);
    // Bambu: all sectors with Bambu keys
    for (a::Sector &s : r.sectors) {
        s.keyA = {osc::Bytes(6, '\x22'), Source::Bambu};
        s.access = osc::Bytes("\x87\x87\x87", 3);
    }
    r.sectors[0].blocks.replace(32, 3, "PLA");
    r.sectors[1].blocks.replace(0, 5, "Basic");
    a::evaluate(&r, parse, nullptr);
    QVERIFY(r.content == a::Content::Bambu);
    QCOMPARE(r.contentDetail.render(), std::string("PLA / Basic"));
    QVERIFY(r.sectors[5].kind == a::SectorKind::Bambu);
    // Not 16 sectors, no known key: unknown
    r.sectors.resize(5);
    for (a::Sector &s : r.sectors)
        s.keyA = {};
    a::evaluate(&r, parse, nullptr);
    QVERIFY(r.content == a::Content::Unknown);
    r.sectors.clear();
    a::evaluate(&r, parse, nullptr);
    QVERIFY(r.content == a::Content::Unknown);
}

void TestCoreLib::analysisNtagAndType5()
{
    namespace a = osc::taganalysis;
    const osc::JsonParser parse = corebridge::parseJsonObject;
    a::Report r;
    r.family = a::Family::Ntag;
    r.ntag.uid = "04A1B2C3D4E5F6";
    r.ntag.type = "NTAG213";
    r.ntag.pages = 45;
    r.ntag.cc = osc::Bytes("\xE1\x10\x12\x00", 4);
    r.ntag.lock = osc::Bytes(5, '\0');
    r.ntag.data = osc::Bytes(144, '\0');
    a::evaluate(&r, parse, nullptr);
    QVERIFY(r.content == a::Content::Empty);
    // OpenSpool NDEF, then without JSON parser
    osc::openspool::Data d;
    d.type = "PETG";
    d.brand = "B";
    d.colorHex = "00FF00";
    d.minTemp = 220;
    d.maxTemp = 250;
    const osc::Bytes message = osc::openspool::toNdefMessage(d);
    r.ntag.data = osc::Bytes("\x03", 1) + char(message.size()) + message + "\xFE";
    r.ntag.data.resize(144, '\0');
    a::evaluate(&r, parse, nullptr);
    QVERIFY(r.content == a::Content::OpenSpool);
    QCOMPARE(r.contentDetail.render(), std::string("PETG, B, #00FF00"));
    // Without a JSON parser it is plain NDEF
    a::evaluate(&r, osc::JsonParser(), nullptr);
    QVERIFY(r.content == a::Content::Ndef);
    QVERIFY(r.contentDetail.isEmpty());
    // Invalid NTAG info: content stays unknown
    r.ntag.lock.clear();
    a::evaluate(&r, parse, nullptr);
    QVERIFY(r.content == a::Content::Unknown);
    QVERIFY(r.contentDetail.isEmpty());
    // NFC-V: OpenPrintTag record
    a::Report v;
    v.family = a::Family::Type5;
    v.identity.uid = "E004010812345678";
    v.type5.blockSize = 4;
    const osc::Bytes opt = osc::ndef::encodeMessage({{osc::ndef::TnfMimeMedia, osc::opt::MimeType, "x"}});
    osc::Bytes memory = osc::Bytes("\xE1\x40\x08\x00\x03", 5) + char(opt.size()) + opt + "\xFE";
    memory.resize(64, '\0'); // CC: 8 * 8 bytes
    for (size_t i = 0; i < memory.size(); i += 4)
        v.type5.blocks.push_back({memory.substr(i, 4), 0});
    const osc::opt::Spec spec = openPrintTagSpec();
    a::evaluate(&v, parse, &spec);
    QVERIFY(v.content == a::Content::OpenPrintTag);
    QVERIFY(v.contentDetail.isEmpty()); // no CBOR in the record
    // Found also when the TLV is longer
    a::Report longer = v;
    longer.type5.blocks[1].data[1] = char(opt.size() + 2);
    a::evaluate(&longer, parse, &spec);
    QVERIFY(longer.content == a::Content::OpenPrintTag);
    // meta: empty; main: brand and color
    const osc::Bytes good = osc::ndef::encodeMessage(
        {{osc::ndef::TnfMimeMedia, osc::opt::MimeType, hex("A0" "A2" "0163412531" "0543FF8000")}});
    memory.replace(4, 2 + good.size(), osc::Bytes("\x03", 1) + char(good.size()) + good);
    for (size_t i = 0; i < v.type5.blocks.size(); ++i)
        v.type5.blocks[i].data = memory.substr(i * 4, 4);
    a::evaluate(&v, parse, &spec);
    QCOMPARE(v.contentDetail.render(), std::string("A%1, #ff8000"));
    a::evaluate(&v, parse, nullptr); // no field table: no detail
    QVERIFY(v.content == a::Content::OpenPrintTag);
    QVERIFY(v.contentDetail.isEmpty());
    // Zeros, all readable: empty; one unreadable block: unknown
    for (auto &b : v.type5.blocks)
        b.data = osc::Bytes(4, '\0');
    a::evaluate(&v, parse, nullptr);
    QVERIFY(v.content == a::Content::Empty);
    v.type5.blocks[7].data.clear();
    a::evaluate(&v, parse, nullptr);
    QVERIFY(v.content == a::Content::Unknown);
}

void TestCoreLib::analysisHelpers()
{
    namespace a = osc::taganalysis;
    QCOMPARE(osc::toHex(a::ntagDeliveryData("NTAG213", 144).substr(0, 8)), std::string("0103A00C340300FE"));
    QCOMPARE(a::ntagDeliveryData("NTAG216", 888).size(), size_t(888));
    QCOMPARE(osc::toHex(a::ntagDeliveryData("NTAG215", 4)), std::string("0300FE00"));
    QVERIFY(a::ntagDeliveryData("NTAG215", 3).empty());
    QVERIFY(a::ntagDeliveryData("NTAG210", 48).empty());
    QVERIFY(a::ntagDeliveryData("NTAG213", -1).empty());
    QCOMPARE(a::contentName(a::Content::Partial).render(), std::string("partly in the transport state"));
    QCOMPARE(a::contentName(a::Content::OpenPrintTag).render(), std::string("OpenPrintTag"));
    QCOMPARE(a::sectorList({}), std::string());
    QCOMPARE(a::sectorList({4}), std::string("4"));
    QCOMPARE(a::sectorList({0, 1, 2, 3, 5, 7, 8}), std::string("0\xE2\x80\x93" "3, 5, 7\xE2\x80\x93" "8"));
    QCOMPARE(a::sectorList({3, 2, 1}), std::string("3, 2, 1"));
}

void TestCoreLib::reportLines()
{
    namespace r = osc::tagreport;
    namespace a = osc::taganalysis;
    const auto plain = [](const char *, const char *source) { return std::string(source); };
    const auto has = [](const std::vector<std::string> &lines, const std::string &line) {
        return std::find(lines.begin(), lines.end(), line) != lines.end();
    };
    const auto texts = [](const std::vector<osc::Text> &lines) {
        std::vector<std::string> out;
        for (const osc::Text &t : lines)
            out.push_back(t.render());
        return out;
    };
    // No tag: nothing but the chip line
    const std::vector<std::string> none = r::describe({}, {}, plain);
    QCOMPARE(none.size(), size_t(2));
    QCOMPARE(none.at(1), std::string("Chip:  No tag identified."));

    a::Report report;
    report.identity.uid = "01020304";
    report.family = a::Family::Classic;
    for (int i = 0; i < 3; ++i) {
        a::Sector s;
        s.index = i;
        if (i < 2) {
            s.keyA = {osc::Bytes(6, '\xFF'), osc::tagkeys::Source::Transport};
            s.access = osc::Bytes("\xFF\x07\x80", 3);
        }
        report.sectors.push_back(s);
    }
    report.block0Writable = 0;
    osc::tagreset::Plan plan;
    QCOMPARE(r::resetField(plan).lines.size(), size_t(1));
    QCOMPARE(r::resetField(plan).lines.front().render(), std::string("not possible"));
    plan.blockers.push_back(OSC_TR("tagreset", "No key."));
    const std::vector<std::string> lines = r::describe(report, {r::resetField(plan)}, plain);
    // Title and rule: 40 characters and the frame
    QCOMPARE(lines.front(), std::string("\xE2\x94\x80\xE2\x94\x80 Tag 01020304 ") + [] {
        std::string rule;
        for (int i = 0; i < 28; ++i)
            rule += "\xE2\x94\x80";
        return rule;
    }());
    QVERIFY(has(lines, "Sectors:  2 of 3 open with known keys"));
    QVERIFY(has(lines, "Reset:    not possible"));
    QVERIFY(has(lines, "          No key."));
    // Like sectors share a row; columns by width
    QVERIFY(has(lines, "Sector  Key A                     Key B    Access bits"));
    QVERIFY(has(lines, "0\xE2\x80\x93" "1     FFFFFFFFFFFF (transport)  unknown  FF0780"));
    QVERIFY(has(lines, "2       no known key fits"));
    QVERIFY(lines.back().rfind("FF0780  data: ", 0) == 0);
    QVERIFY(lines.back().find("\n        trailer: ") != std::string::npos);
    // Invalid access bits are named, not decoded
    report.sectors[0].access = osc::Bytes("\x00\x00\x00", 3);
    QVERIFY(has(r::describe(report, {}, plain), "000000  invalid"));

    // Scan: numbers and keys right-aligned
    const osc::JsonObject open{{SP_KEY_SECTOR, osc::jsonNumber(0)}, {SP_KEY_KEY, osc::jsonString("FFFFFFFFFFFF")},
                               {SP_KEY_SLOT, osc::jsonString("A")}, {SP_KEY_READ, osc::jsonBool(true)},
                               {SP_KEY_WRITE, osc::jsonBool(true)}};
    const osc::JsonObject closed{{SP_KEY_SECTOR, osc::jsonNumber(1)}, {SP_KEY_KEY, osc::jsonString("-")},
                                 {SP_KEY_SLOT, osc::jsonString("-")}, {SP_KEY_READ, osc::jsonBool(false)}};
    QCOMPARE(texts(r::scanLines("AA", "MIFARE_1K", {open, closed})),
             (std::vector<std::string>{"Scan of tag UID AA, type MIFARE_1K:",
                                       "  Sector  0: key FFFFFFFFFFFF (A), read: yes, write: yes",
                                       "  Sector  1: key            - (-), read: NO, write: NO",
                                       "1 of 2 sectors writable."}));
    QCOMPARE(r::scanWritable({}), 0);
    QCOMPARE(texts(r::scanLines("", "", {})).back(), std::string("0 of 0 sectors writable."));

    // NTAG: configuration, NDEF, pages of four bytes
    osc::ntag::TagInfo ntag;
    ntag.cc = osc::Bytes("\xE1\x10\x12\x00", 4);
    ntag.lock = osc::Bytes(5, '\0');
    ntag.auth0 = 4;
    ntag.access = 0x85;
    ntag.data = osc::Bytes("\x03\x00\xFE\x00", 4) + osc::Bytes(16, '\x11');
    const std::vector<std::string> pages = texts(r::ntagLines(ntag));
    QVERIFY(has(pages, "  Capability container: E1 10 12 00"));
    QVERIFY(has(pages, "  Lock bytes (static, dynamic): 00 00 00 00 00"));
    QVERIFY(has(pages, "  AUTH0 4, ACCESS 85 (PROT 1, CFGLCK 0, AUTHLIM 5)"));
    QVERIFY(has(pages, "  NDEF message (0 bytes) is empty or damaged."));
    QVERIFY(has(pages, "    4: 03 00 FE 00 11 11 11 11 11 11 11 11 11 11 11 11"));
    QCOMPARE(pages.back(), std::string("    8: 11 11 11 11"));
    // Nothing read: no page, no message
    const std::vector<std::string> empty = texts(r::ntagLines({}));
    QCOMPARE(empty.back(), std::string("  No NDEF message."));

    // NFC-V: blocks with their marks
    a::Report v;
    v.identity.uid = "E004010812345678";
    v.family = a::Family::Type5;
    QCOMPARE(texts(r::type5Lines(v)).back(), std::string("  The memory could not be read."));
    v.type5.blockSize = 4;
    v.type5.blocks = {{osc::Bytes(4, '\0'), 1}, {osc::Bytes(), -1}};
    const std::vector<std::string> blocks = texts(r::type5Lines(v));
    QVERIFY(has(blocks, "    0: 00 00 00 00 (locked)"));
    QCOMPARE(blocks.back(), std::string("    1: not readable"));

    QCOMPARE(texts(r::bambuKeyLines("AA", {"112233445566"})),
             (std::vector<std::string>{"Bambu keys (key A) for UID AA:", "  Sector  0: 112233445566"}));
    QCOMPARE(texts(r::bambuKeyLines("", {})).size(), size_t(1));
    // Modes: one line each, a note in brackets
    const std::vector<std::string> info = texts(r::tagInfoLines(report.identity));
    QVERIFY(has(info, "Modes:"));
    QVERIFY(info.back().rfind("  ", 0) == 0 && info.back().find(": ") != std::string::npos);
}

void TestCoreLib::commandJson()
{
    osc::JsonObject cmd{{"cmd", osc::jsonString("raw")}, {"bits", osc::jsonNumber(7)}};
    osc::jsonInsert(&cmd, "crc", osc::jsonBool(true));
    osc::jsonInsert(&cmd, "bits", osc::jsonNumber(-1)); // replaced, not added
    osc::JsonObject dup{{"k", osc::jsonNumber(1)}, {"k", osc::jsonNumber(2)}};
    osc::jsonInsert(&dup, "k", osc::jsonNumber(3));
    QCOMPARE(dup.size(), size_t(1));
    QCOMPARE(osc::jsonValue(dup, "k").text, std::string("3"));
    cmd.push_back({"skip", {osc::JsonValue::Kind::Other, "x"}});
    cmd.push_back({"none", {}});
    QCOMPARE(osc::compactJson(cmd), std::string("{\"bits\":-1,\"cmd\":\"raw\",\"crc\":true}"));
    QCOMPARE(osc::compactJson({}), std::string("{}"));
    // Same bytes as QJsonDocument
    const QJsonObject q = corebridge::toQJsonObject(cmd);
    QCOMPARE(QByteArray::fromStdString(osc::compactJson(cmd)), QJsonDocument(q).toJson(QJsonDocument::Compact));
    QVERIFY(q.value(u"crc"_s).isBool());
    QCOMPARE(q.value(u"bits"_s).toInteger(), qint64(-1));
    QVERIFY(!q.contains(u"skip"_s));
    // Numbers that are no integers stay numbers
    const QJsonObject d = corebridge::toQJsonObject({{"n", {osc::JsonValue::Kind::Number, "2.5"}}});
    QCOMPARE(d.value(u"n"_s).toDouble(), 2.5);
}

void TestCoreLib::magicCloneSteps()
{
    namespace m = osc::magicclone;
    for (const char *code : {"no_tag", "several_tags", "tag_mismatch", "no_reader", "busy"}) {
        QVERIFY2(m::nothingWritten(false, 0, code), code);
        QVERIFY2(!m::nothingWritten(false, 1, code), code);
        QCOMPARE(m::nothingWritten(true, 5, code), std::string(code) == "tag_mismatch");
        QVERIFY2(!m::nothingWritten(true, 6, code), code); // blocks may be written
    }
    for (const char *code : {"", "write_failed", "tag_lost", "no_answer"})
        QVERIFY2(!m::nothingWritten(true, 0, code), code);
    const osc::Bytes blocks(64, '\x11');
    std::vector<osc::Step> w = m::ufuidWrite(blocks, 1);
    QCOMPARE(w.size(), size_t(5 + 4 * 2 + 1)); // unlock, read, 2 per block, field off
    QCOMPARE(osc::compactJson(w[2].command), std::string("{\"bits\":7,\"cmd\":\"raw\",\"data\":\"40\"}"));
    QCOMPARE(w[2].expect, std::string("0A"));
    QCOMPARE(osc::compactJson(w[4].command), std::string("{\"cmd\":\"raw\",\"crc\":true,\"data\":\"3000\"}"));
    QCOMPARE(osc::jsonValue(w[5].command, "data").text, std::string("A001"));
    QCOMPARE(w[5].text.render(), std::string("Block 1: start writing"));
    QCOMPARE(m::ufuidWrite({}, 0).size(), size_t(6));
    QCOMPARE(m::ufuidSeal().size(), size_t(8));
    // CUID: block 0, then whole sectors per line
    std::vector<osc::Step> c = m::cuidWrite(blocks, "01020304", 300);
    QCOMPARE(c.size(), size_t(2));
    QCOMPARE(osc::jsonValue(c[0].command, "uid").text, std::string("01020304"));
    QVERIFY(osc::jsonValue(c[0].command, "block0").kind == osc::JsonValue::Kind::Bool);
    QCOMPARE(c[1].text.render(), std::string("Blocks 1 to 3: write and read back"));
    const osc::Bytes big(1024, '\x22');
    std::vector<osc::Step> small = m::cuidWrite(big, "01020304", 200);
    std::vector<osc::Step> wide = m::cuidWrite(big, "01020304", 2000);
    QCOMPARE(small.size(), size_t(1 + 16)); // a sector does not fit 200: one each
    QVERIFY(wide.size() < small.size());
    // Exact limit: blocks 1-7 fit from length L
    const osc::JsonObject two{{"cmd", osc::jsonString("mfcwrite")}, {"block", osc::jsonNumber(1)},
                              {"key", osc::jsonString("FFFFFFFFFFFF")},
                              {"data", osc::jsonString(osc::toHex(big.substr(16, 7 * 16)))},
                              {"uid", osc::jsonString(osc::toHex(big.substr(0, 4)))},
                              {"id", osc::jsonNumber(2147483647)}};
    const int limit = int(osc::compactJson(two).size());
    QCOMPARE(m::cuidWrite(big, "01020304", limit)[1].text.render(), std::string("Blocks 1 to 7: write and read back"));
    QCOMPARE(m::cuidWrite(big, "01020304", limit - 1)[1].text.render(), std::string("Blocks 1 to 3: write and read back"));
    QVERIFY(m::cuidWrite(osc::Bytes(16, '\0'), "01", 300).empty()); // one block only
    QCOMPARE(m::cuidWrite(big, "01020304", 0).size(), size_t(1 + 16)); // nothing fits: per sector
    // Only the missing sectors, never block 0
    std::vector<bool> rest(16, false);
    rest[0] = rest[2] = rest[3] = true;
    std::vector<osc::Step> part = m::cuidWrite(big, "01020304", 2000, rest);
    QCOMPARE(part.size(), size_t(2));
    QCOMPARE(part[0].text.render(), std::string("Blocks 1 to 3: write and read back"));
    QCOMPARE(part[1].text.render(), std::string("Blocks 8 to 15: write and read back"));
    QCOMPARE(osc::jsonValue(part[0].command, "uid").text, std::string("22222222"));
    QVERIFY(osc::jsonValue(part[0].command, "block0").kind == osc::JsonValue::Kind::Missing);
    // GTU: CF frame, wupa and timeout
    std::vector<osc::Step> g = m::gtuWrite(osc::Bytes(32, '\x33'), osc::Bytes(4, '\0'), 5);
    QCOMPARE(g.size(), size_t(3));
    QCOMPARE(osc::jsonValue(g[0].command, "data").text,
             std::string("CF00000000CD05") + std::string(32, '3'));
    QVERIFY(osc::jsonValue(g[0].command, "wupa").kind == osc::JsonValue::Kind::Bool);
    QCOMPARE(g[0].timeoutMs, 5000);
    // Bound to the UID: select; wupa gets both
    std::vector<osc::Step> b = m::boundTo("01020304", g, "05060708");
    QCOMPARE(b.size(), size_t(4));
    QCOMPARE(osc::jsonValue(b[0].command, "cmd").text, std::string("select"));
    QCOMPARE(b[1].uids, (std::vector<std::string>{"01020304", "05060708"}));
    QVERIFY(b[0].uids == b[1].uids && b[0].back == 0);
    QVERIFY(b[3].uids.empty()); // field off has no wupa
    QCOMPARE(m::boundTo("01020304", g, "01020304")[1].uids.size(), size_t(1));
    // Backdoor: the new UID comes only later
    std::vector<osc::Step> u = m::boundTo("01020304", m::ufuidWrite(blocks, 0), "05060708");
    QCOMPARE(osc::jsonValue(u[5].command, "data").text, std::string("3000"));
    QCOMPARE(u[5].uids, u[0].uids);
    QVERIFY(u[4].uids.empty() && u[6].uids.empty());
}

void TestCoreLib::resetPlans()
{
    namespace r = osc::tagreset;
    namespace a = osc::taganalysis;
    using osc::tagkeys::Source;
    a::Report none;
    QVERIFY(!r::plan(none).possible());
    QCOMPARE(r::plan(none).blockers[0].render(), std::string("No tag identified."));
    a::Report v;
    v.family = a::Family::Type5;
    v.identity.uid = "E004010812345678"; // ICODE SLIX2
    QCOMPARE(r::plan(v).blockers[0].render(), std::string("The memory of the tag could not be read."));
    v.type5.blockSize = 4;
    for (int i = 0; i < 80; ++i)
        v.type5.blocks.push_back({osc::Bytes(4, i == 0 || i == 79 ? 'x' : '\0'), 0});
    QCOMPARE(r::plan(v).blockers[0].render(), std::string("The tag does not tell whether a password protects it."));
    v.type5.nxp.valid = true;
    QVERIFY(r::plan(v).possible());
    QCOMPARE(r::plan(v).steps.size(), size_t(1));
    v.type5.nxp.conditions = 0x02;
    QCOMPARE(r::plan(v).blockers.size(), size_t(1));
    QVERIFY(r::plan(v).blockers[0].meaning() == osc::Text::Meaning::PasswordUnknown);
    QVERIFY(r::plan(v, true).possible());
    QCOMPARE(r::plan(v, true).steps.size(), size_t(2));
    v.type5.blocks[0].data.clear();
    QVERIFY(r::plan(v, true).blockers[0].render().find("Block 0 is not readable") == 0);
    // A refused mode: resetting would not help
    v.type5.blocks[0].data = osc::Bytes(4, 'x');
    v.type5.nxp.conditions = 0;
    QVERIFY(r::plan(v).possible());
    QVERIFY(!osc::gate::decide("OpenSpool", v, {osc::Text("", "No.")}).reset.possible());
    // Classic: transport sector kept, unread sectors grouped
    a::Report c;
    c.family = a::Family::Classic;
    c.identity.uid = "11223344";
    c.identity.type = "MIFARE_1K";
    for (int i = 0; i < 16; ++i) {
        a::Sector s;
        s.index = i;
        if (i >= 13) {
            s.keyA = {osc::mfc::transportKey(), Source::Transport};
            s.keyB = {osc::mfc::transportKey(), Source::Transport};
            s.access = osc::Bytes("\xFF\x07\x80", 3);
            s.gpb = 0x69;
            s.kind = a::SectorKind::Transport;
        }
        c.sectors.push_back(s);
    }
    r::Plan p = r::plan(c);
    QVERIFY(!p.possible());
    QCOMPARE(p.blockers.size(), size_t(1));
    QCOMPARE(p.blockers[0].render(), std::string("Sectors 0\xE2\x80\x93" "12: no known key fits."));
    QVERIFY(p.classic.trailers.back() == osc::mfcreset::TrailerWrite::Keep);
    for (int i = 0; i < 13; ++i) {
        c.sectors[size_t(i)].keyA = {osc::Bytes(6, '\x44'), Source::Read};
        c.sectors[size_t(i)].access = osc::Bytes("\xFF\x07\x80", 3);
    }
    p = r::plan(c);
    QVERIFY(p.possible());
    QCOMPARE(p.classic.keysA[0].size(), size_t(2)); // own key, then transport
    // Only key B may change bits; B unknown
    c.sectors[0].access = osc::Bytes("\x78\x77\x88", 3);
    QCOMPARE(r::plan(c).blockers[0].render(), std::string("Sector 0: the key for changing the protection is not known."));
    c.sectors[0].keyB = {osc::Bytes(6, '\x55'), Source::Read};
    QVERIFY(r::plan(c).possible());
    QVERIFY(r::plan(c).classic.trailers[0] == osc::mfcreset::TrailerWrite::KeyB);
    c.sectors[0].access = osc::Bytes("\xFF\x07\x80", 3);
    QCOMPARE(p.steps[0].render(), std::string("Erases all data on the tag and sets its keys back to delivery state."));
    // Backdoor cards: sequence, no keys
    c.identity.magic = {"gen4gtu"};
    p = r::plan(c);
    QVERIFY(p.strategy == r::Strategy::Gen4Gtu);
    QCOMPARE(p.sequence.size(), size_t(1 + 63 + 1));
    c.identity.magic = {"gen1a"};
    p = r::plan(c);
    QVERIFY(p.strategy == r::Strategy::Gen1Backdoor);
    QCOMPARE(p.sequence.size(), size_t(1 + 5 + 2 * 63 + 1));
    QVERIFY(p.classic.keysA.empty());
    // Wrong type: needs magic check and good BCC
    a::Report w;
    w.family = a::Family::Other;
    w.identity.uid = "11223344";
    w.wrongTypeBlock0 = osc::Bytes("\x11\x22\x33\x44\x44\x18\x02\x00", 8) + osc::Bytes(8, '\0');
    w.wrongTypeKey = osc::mfc::transportKey();
    w.block0Writable = 1;
    QVERIFY(!r::plan(w).possible());
    w.identity.magicChecked = true;
    // Only after the write probe
    for (const int writable : {-1, 0}) {
        w.block0Writable = writable;
        QVERIFY(!r::plan(w).possible());
        QVERIFY(r::plan(w).sequence.empty());
    }
    w.block0Writable = 1;
    p = r::plan(w);
    QVERIFY(p.strategy == r::Strategy::WrongType);
    QCOMPARE(osc::jsonValue(p.sequence[0].command, "data").text.substr(0, 16), std::string("1122334444080400"));
    QVERIFY(osc::jsonValue(p.sequence[0].command, "keyb").kind == osc::JsonValue::Kind::Missing);
    w.wrongTypeKey = osc::mfc::madKeyA();
    QCOMPARE(osc::jsonValue(r::plan(w).sequence[0].command, "key").text, std::string("A0A1A2A3A4A5"));
    w.wrongTypeKeyB = true;
    QVERIFY(osc::jsonValue(r::plan(w).sequence[0].command, "keyb").kind == osc::JsonValue::Kind::Bool);
    QCOMPARE(osc::jsonValue(r::plan(w).sequence[0].command, "key").text, std::string("FFFFFFFFFFFF"));
    w.wrongTypeBlock0[4] = '\x00'; // bad BCC
    QCOMPARE(r::plan(w).blockers[0].render(), std::string("Block 0 has a wrong BCC; OmniSpool does not repair that."));
    // NTAG: write and protect; lock bits block it
    a::Report n;
    n.family = a::Family::Ntag;
    n.identity.uid = "04A1B2C3D4E5F6";
    n.ntag = {"04A1B2C3D4E5F6", "NTAG213", 45, osc::Bytes("\xE1\x10\x12\x00", 4), osc::Bytes(5, '\0'), 0xFF, 0x05,
              osc::Bytes(144, '\x55')};
    p = r::plan(n);
    QVERIFY(p.possible());
    QCOMPARE(p.sequence.size(), size_t(2));
    QCOMPARE(osc::jsonValue(p.sequence[1].command, "auth0").text, std::string("255"));
    QCOMPARE(p.keeps[0].render(), std::string("ACCESS byte 05: counter and limit bits stay."));
    // The password is named only if set
    QCOMPARE(p.steps.size(), size_t(1));
    QCOMPARE(p.steps[0].render(), std::string("Erases all data on the tag."));
    n.ntag.auth0 = 4;
    n.ntagPassword = osc::Bytes(6, '\x01');
    p = r::plan(n);
    QVERIFY(p.possible());
    QCOMPARE(p.steps.size(), size_t(2));
    QCOMPARE(p.steps[1].render(), std::string("Removes the password."));
    n.ntag.auth0 = 0xFF;
    n.ntag.lock[0] = '\x01';
    QCOMPARE(r::plan(n).blockers[0].render(), std::string("The tag is locked for good."));
    // Transport image
    QCOMPARE(r::transportImage(64).size(), size_t(63 * 16));
    QCOMPARE(osc::toHex(r::transportImage(64).substr(2 * 16, 16)), std::string("FFFFFFFFFFFFFF078069FFFFFFFFFFFF"));
    QVERIFY(r::transportImage(1).empty());
    QVERIFY(r::transportImage(-4).empty());
}

void TestCoreLib::writeChecks()
{
    namespace w = osc::writecheck;
    namespace a = osc::taganalysis;
    using osc::tagkeys::Source;
    const auto texts = [](const std::vector<osc::Text> &list) {
        std::string out;
        for (const osc::Text &t : list)
            out += t.render() + "|";
        return out;
    };
    const osc::Bytes message = osc::ndef::encodeMessage({{osc::ndef::TnfMimeMedia, "application/json", "{}"}});
    a::Report none;
    QCOMPARE(texts(w::openSpool(none, message)), std::string("No tag identified.|"));
    a::Report v;
    v.family = a::Family::Type5;
    QCOMPARE(texts(w::openSpool(v, message)), std::string("OpenSpool needs an NTAG21x or a MIFARE Classic 1K/4K tag.|"));
    // NTAG: fits, too long, CFGLCK
    a::Report n;
    n.family = a::Family::Ntag;
    n.identity.uid = "04A1B2C3D4E5F6";
    n.ntag = {"04A1B2C3D4E5F6", "NTAG213", 45, osc::Bytes("\xE1\x10\x12\x00", 4), osc::Bytes(5, '\0'), 0xFF, 0,
              osc::Bytes(144, '\0')};
    QVERIFY(w::openSpool(n, message).empty());
    QVERIFY(w::openSpool(n, osc::Bytes(200, 'x'))[0].render().find("does not fit on the NTAG213") != std::string::npos);
    n.ntag.access = 0x40;
    QVERIFY(w::openSpool(n, message, osc::TagProtection::Keep).empty());
    QVERIFY(w::openSpool(n, message, osc::TagProtection::Password)[0].render().find("can never be changed again") != std::string::npos);
    QCOMPARE(texts(w::openSpoolUnprotect(n)), w::noPassword().render() + "|");
    // Stopped lock: only the same data finishes it
    a::Report half = n;
    half.ntag.cc = hex("E110120F");
    half.ntag.data = osc::ndef::wrapTlv(message);
    half.ntag.data.resize(144, '\0');
    QVERIFY(w::openSpool(half, message, osc::TagProtection::Lock).empty());
    QVERIFY(!w::openSpool(half, message, osc::TagProtection::Keep).empty());
    QVERIFY(!w::openSpool(half, message + "x", osc::TagProtection::Lock).empty());
    half.ntag.lock = hex("FFFF000000"); // static lock bytes: the last step
    QVERIFY(!w::openSpool(half, message, osc::TagProtection::Lock).empty());
    half.ntag.lock = osc::Bytes(5, '\0');
    half.ntag.cc = hex("E1101200"); // no lock began
    QVERIFY(w::openSpool(half, message, osc::TagProtection::Lock)[0].render().find("can never be changed again") != std::string::npos);
    n.ntag.lock.clear();
    QCOMPARE(w::openSpool(n, message)[0].render(),
             std::string("The tag could not be read, not even with the saved passwords."));
    // Classic 1K: blank passes, bad sectors grouped
    a::Report c;
    c.family = a::Family::Classic;
    c.identity.uid = "11223344";
    c.identity.type = "MIFARE_1K";
    for (int i = 0; i < 16; ++i) {
        a::Sector s;
        s.index = i;
        s.keyA = {osc::mfc::transportKey(), Source::Transport};
        s.access = osc::Bytes("\xFF\x07\x80", 3);
        s.kind = a::SectorKind::Transport;
        c.sectors.push_back(s);
    }
    QVERIFY(w::openSpool(c, message).empty());
    QVERIFY(w::bambuClone(c).empty()); // not checked: all blank is enough
    c.sectors[2].keyA = {};
    c.sectors[3].keyA = {};
    c.sectors[5].kind = a::SectorKind::Other;
    c.sectors[7].kind = a::SectorKind::Ndef;
    c.sectors[7].access = osc::mfc::accessBytes({2, 2, 2, 6});
    QCOMPARE(texts(w::openSpool(c, message)),
             std::string("Sectors 2\xE2\x80\x93" "3: no known key fits.|Sector 5: neither blank nor NDEF formatted.|"
                         "Sector 7: locked for good.|"));
    QCOMPARE(texts(w::openSpoolUnprotect(c)), std::string("The tag is locked for good.|"));
    c.sectors[7].access = osc::mfc::accessBytes({4, 4, 4, 3});
    QVERIFY(w::openSpoolUnprotect(c).empty());
    c.identity.magicChecked = true;
    c.identity.magic = {"gen2"};
    QVERIFY(w::cloneNeedsReset(c)); // by kind
    QCOMPARE(texts(w::bambuClone(c)), texts(osc::tagreset::plan(c).blockers));
    QVERIFY(!w::bambuClone(c).empty());
    // Block 0 refuses although its bits allow it
    c.identity.magic = {"gen2"};
    for (const int writable : {-1, 0}) {
        c.block0Writable = writable;
        QCOMPARE(texts(w::bambuClone(c)) == "The UID of this tag cannot be changed.|", writable == 0);
    }
    c.block0Writable = -1;
    c.identity.magic = {"gen1a", "gen2"}; // its reset is another one
    QCOMPARE(texts(w::bambuClone(c)), std::string("The tag is not empty; a clone needs an empty tag.|"));
    // Not probed: the flow refuses, no reset helps
    c.identity.magicChecked = false;
    QVERIFY(w::bambuClone(c).empty());
    c.identity.magicChecked = true;
    // Used Gen 2 shows only at block 0
    c.identity.magic.clear();
    osc::Text why;
    for (const int writable : {-1, 0, 1}) {
        c.block0Writable = writable;
        QVERIFY(w::clonePath(c, &why) == (writable == 1 ? osc::tagid::ClonePath::Cuid : osc::tagid::ClonePath::None));
    }
    c.identity.magic = {"gen1a"};
    QVERIFY(w::clonePath(c, &why) == osc::tagid::ClonePath::None);
    c.block0Writable = -1;
    c.identity.magic = {"uscuid"};
    QVERIFY(w::bambuClone(c).empty());
    c.content = a::Content::Bambu;
    QCOMPARE(texts(w::openSpool(c, message)), std::string("The tag holds Bambu Lab data.|"));
    QCOMPARE(texts(w::openSpoolUnprotect(c)), std::string("The tag holds Bambu Lab data.|"));
    c.identity.type = "MIFARE_MINI";
    QCOMPARE(texts(w::openSpool(c, message)), std::string("OpenSpool needs a MIFARE Classic tag with 1K or 4K.|"));
    QCOMPARE(w::bambuClone(c)[0].render(), std::string("A Bambu Lab clone needs a MIFARE Classic 1K tag."));
    QCOMPARE(texts(w::reset(none)), std::string("No tag identified.|"));
}

void TestCoreLib::unknownPasswords()
{
    namespace w = osc::writecheck;
    namespace a = osc::taganalysis;
    using Meaning = osc::Text::Meaning;
    a::Report r;
    QVERIFY(!w::passwordUnknown(r) && !w::countsPasswords(r));
    r.family = a::Family::Ntag;
    r.ntag = {"04A1B2C3D4E5F6", "NTAG213", 45, osc::Bytes("\xE1\x10\x12\x00", 4), osc::Bytes(5, '\0'), 0xFF, 0,
              osc::Bytes(144, '\0')};
    QVERIFY(!w::passwordUnknown(r));
    QCOMPARE(w::openSpoolUnprotect(r).size(), size_t(1));
    QVERIFY(w::openSpoolUnprotect(r)[0].meaning() == Meaning::NotProtected);
    r.ntag.auth0 = 2;
    QVERIFY(w::passwordUnknown(r));
    const auto meanings = [&r] {
        std::vector<Meaning> list;
        for (const osc::Text &t : w::reset(r))
            list.push_back(t.meaning());
        return list;
    };
    QVERIFY(meanings() == std::vector<Meaning>{Meaning::PasswordUnknown});
    r.ntag.access = 0x40; // CFGLCK
    QVERIFY(!w::countsPasswords(r));
    QVERIFY((meanings() == std::vector<Meaning>{Meaning::PasswordUnknown, Meaning::None}));
    r.ntag.access = 3;
    QVERIFY(w::countsPasswords(r));
    r.ntagPassword = osc::Bytes(6, 'x');
    QVERIFY(!w::passwordUnknown(r));
    // SLIX2: no password is tried
    a::Report v;
    v.family = a::Family::Type5;
    QVERIFY(!w::passwordUnknown(v));
    v.type5.nxp.valid = true;
    v.type5.nxp.pointer = 16;
    v.type5.nxp.conditions = 0x20;
    v.ntag = r.ntag;
    QVERIFY(w::passwordUnknown(v) && !w::countsPasswords(v));
    a::Report c;
    c.family = a::Family::Classic;
    a::Sector s;
    s.kind = a::SectorKind::Ndef;
    s.keyB = {osc::mfc::transportKey(), osc::tagkeys::Source::Transport};
    c.sectors = {s, s};
    QVERIFY(!w::passwordUnknown(c));
    c.sectors[1].keyB = {osc::Bytes(6, 'x'), osc::tagkeys::Source::Password};
    QVERIFY(!w::passwordUnknown(c));
    c.sectors[1].keyB = {};
    QVERIFY(w::passwordUnknown(c));
    c.sectors[1].kind = a::SectorKind::Other;
    QVERIFY(!w::passwordUnknown(c));
    // Open except for the directory: writing works
    const auto meaning = [&c] {
        const std::vector<osc::Text> list = w::openSpoolUnprotect(c);
        return list.size() == 1 ? list[0].meaning() : Meaning::None;
    };
    c.sectors[0].access = hex("7F0788");
    c.sectors[1].kind = a::SectorKind::Mad;
    c.sectors[1].access = hex("787788");
    QVERIFY(w::directoryPasswordUnknown(c) && !w::passwordUnknown(c));
    QVERIFY(meaning() == Meaning::PasswordUnknown);
    c.sectors[1].access = hex("078F0F"); // key B may change nothing
    QVERIFY(!w::directoryPasswordUnknown(c));
    c.sectors[1].access = hex("787788");
    c.sectors[1].keyB = {osc::mfc::transportKey(), osc::tagkeys::Source::Transport};
    QVERIFY(!w::directoryPasswordUnknown(c));
    QVERIFY(meaning() == Meaning::NotProtected);
    c.sectors[1].keyB = {osc::Bytes(6, 'x'), osc::tagkeys::Source::Password};
    QVERIFY(!w::directoryPasswordUnknown(c) && !w::passwordUnknown(c));
    QVERIFY(w::openSpoolUnprotect(c).empty());
    c.sectors[1].keyB = {};
    c.sectors[0].access = hex("787788"); // all of it protected
    QVERIFY(!w::directoryPasswordUnknown(c) && w::openSpoolUnprotect(c).empty());
    c.sectors.erase(c.sectors.begin()); // blank but for the directory
    QVERIFY(!w::directoryPasswordUnknown(c));
    QVERIFY(!w::directoryPasswordUnknown(r) && !w::directoryPasswordUnknown(v));
    QVERIFY(!w::directoryPasswordUnknown(a::Report()));
}

void TestCoreLib::writeChecksType5()
{
    namespace w = osc::writecheck;
    namespace a = osc::taganalysis;
    a::Report r;
    QCOMPARE(w::type5Block(r, 0, "abcd")[0].render(), std::string("No tag identified."));
    QVERIFY(w::type5Block(r, 0, "abcd")[0].meaning() != osc::Text::Meaning::Stays);
    r.family = a::Family::Ntag;
    QCOMPARE(w::type5Block(r, 0, "abcd")[0].render(), std::string("This needs an NFC-V tag (ISO 15693)."));
    // No reset makes it an NFC-V tag
    QVERIFY(w::type5Block(r, 0, "abcd")[0].meaning() == osc::Text::Meaning::Stays);
    r.family = a::Family::Classic;
    QVERIFY(!osc::gate::decide("NFC-V block", r, w::type5Block(r, 0, "abcd")).reset.possible());
    r.family = a::Family::Type5;
    QCOMPARE(w::type5Block(r, 0, "abcd")[0].render(), std::string("The memory of the tag could not be read."));
    r.identity.uid = "E004010812345678"; // ICODE SLIX2
    r.type5.blockSize = 4;
    for (int i = 0; i < 300; ++i)
        r.type5.blocks.push_back({osc::Bytes(4, '\0'), 0});
    QVERIFY(w::type5Block(r, 3, "abcd").empty());
    QCOMPARE(w::type5Block(r, -1, "abcd")[0].render(), std::string("The tag has no block -1 (last block: 299)."));
    QCOMPARE(w::type5Block(r, 300, "abcd")[0].render(), std::string("The tag has no block 300 (last block: 299)."));
    QCOMPARE(w::type5Block(r, 256, "abcd")[0].render(), std::string("Only blocks 0 to 255 can be written."));
    QCOMPARE(w::type5Block(r, 3, "abc")[0].render(), std::string("A block of this tag has 4 bytes, not 3."));
    QCOMPARE(w::type5Block(r, 79, "abcd")[0].render(), std::string("Block 79 of an ICODE SLIX2 holds a counter, not data."));
    r.type5.blocks[4].locked = 1;
    QCOMPARE(w::type5Block(r, 4, "abcd")[0].render(), std::string("Block 4 is locked."));
    r.type5.blocks[5].data.clear();
    QVERIFY(w::type5Block(r, 5, "abcd")[0].render().find("not readable") != std::string::npos);
    r.type5.blocks[6].locked = -1;
    QCOMPARE(w::type5Block(r, 6, "abcd")[0].render(), std::string("The tag does not tell whether block 6 is locked."));
    // Writes that send no password
    QCOMPARE(w::type5BlockOpen(r, 4, "abcd")[0].render(), std::string("Block 4 is locked."));
    QCOMPARE(w::type5BlockOpen(r, 3, "abcd")[0].render(),
             std::string("The tag does not tell whether a password protects it."));
    r.type5.nxp.valid = true;
    QVERIFY(w::type5BlockOpen(r, 3, "abcd").empty());
    r.type5.nxp.pointer = 16;
    r.type5.nxp.conditions = 0x20; // page H
    QVERIFY(w::type5BlockOpen(r, 15, "abcd").empty());
    QCOMPARE(w::type5BlockOpen(r, 16, "abcd")[0].render(), std::string("Block 16 is protected by a password."));
    r.type5.nxp.conditions = 0x10; // reading only
    QVERIFY(w::type5BlockOpen(r, 16, "abcd").empty());
    r.type5.nxp = {};
    r.identity.uid = "E002010812345678"; // not NXP: block 79 is data
    QVERIFY(w::type5Block(r, 79, "abcd").empty());
    QVERIFY(w::type5BlockOpen(r, 79, "abcd").empty());
}

void TestCoreLib::protectionOfTags()
{
    namespace a = osc::taganalysis;
    using osc::TagProtection;
    a::Report r;
    QVERIFY(!a::protectionOf(r));
    r.family = a::Family::Ntag;
    QVERIFY(!a::protectionOf(r)); // not read
    r.ntag.uid = "04A1B2C3D4E5F6";
    r.ntag.type = "NTAG215";
    r.ntag.pages = 135;
    r.ntag.cc = hex("E1103E00");
    r.ntag.lock = osc::Bytes(5, '\0');
    r.ntag.data = osc::Bytes(504, '\0');
    QVERIFY(r.ntag.isValid());
    QVERIFY(a::protectionOf(r) == TagProtection::None);
    r.ntag.auth0 = 4;
    QVERIFY(a::protectionOf(r) == TagProtection::Password);
    r.ntag.cc = hex("E1103E0F"); // locked, with a password
    QVERIFY(a::protectionOf(r) == TagProtection::Lock);
    r.ntag.auth0 = 0xFF;
    QVERIFY(a::protectionOf(r) == TagProtection::Lock);
    // NFC-V without OpenPrintTag data
    r = {};
    r.family = a::Family::Type5;
    r.identity.uid = "E004010812345678";
    QVERIFY(!a::protectionOf(r));
    r.type5.blockSize = 4;
    r.type5.nxp.valid = true;
    for (int i = 0; i < 80; ++i)
        r.type5.blocks.push_back({osc::Bytes(4, '\0'), 0});
    QVERIFY(a::protectionOf(r) == TagProtection::None);
    r.type5.nxp.pointer = 40;
    r.type5.nxp.conditions = 0x02;
    QVERIFY(a::protectionOf(r) == TagProtection::Password);
    r.type5.blocks[3].locked = 1;
    QVERIFY(a::protectionOf(r) == TagProtection::Lock);
    r.type5.nxp.conditions = 0;
    QVERIFY(a::protectionOf(r) == TagProtection::Lock);
    // MIFARE Classic: the strongest sector
    r = {};
    r.family = a::Family::Classic;
    QVERIFY(!a::protectionOf(r));
    const auto add = [&r](const char *access) {
        a::Sector s;
        s.kind = a::SectorKind::Ndef;
        s.access = hex(access);
        r.sectors.push_back(s);
    };
    // Directory: only a password found there counts
    add("787788");
    r.sectors[0].kind = a::SectorKind::Mad;
    QVERIFY(!a::protectionOf(r));
    r.sectors[0].keyB = {osc::Bytes(6, 'x'), osc::tagkeys::Source::Password};
    QVERIFY(!a::protectionOf(r)); // no NDEF sector
    add("7F0788");
    QVERIFY(a::protectionOf(r) == TagProtection::Password);
    r.sectors[0].keyB = {osc::mfc::transportKey(), osc::tagkeys::Source::Transport};
    QVERIFY(a::protectionOf(r) == TagProtection::None);
    r.sectors[0].keyB = {};
    QVERIFY(a::protectionOf(r) == TagProtection::None);
    add("078F0F");
    add("787788");
    QVERIFY(a::protectionOf(r) == TagProtection::Lock);
}

void TestCoreLib::jsonAccess()
{
    const osc::JsonObject o = object(R"({"s":"12","n":12,"neg":-3,"half":1.5,"big":4294967296,"b":true,"list":[1]})");
    QCOMPARE(osc::stringAt(o, "s"), std::string("12"));
    QCOMPARE(osc::stringAt(o, "n"), std::string());
    QCOMPARE(osc::stringAt(o, "none"), std::string());
    QCOMPARE(osc::intAt(o, "n"), 12);
    QCOMPARE(osc::intAt(o, "neg", 7), -3);
    // As QJsonValue::toInt: the fallback
    for (const char *key : {"s", "half", "big", "b", "list", "none"})
        QCOMPARE(osc::intAt(o, key, 7), 7);
}

void TestCoreLib::replyErrorTexts()
{
    QCOMPARE(osc::errorText(object(R"({"code":"no_tag","message":"x"})")).render(), std::string("No tag on the reader."));
    QCOMPARE(osc::errorText(object(R"({"code":"several_tags","message":"x"})")).render(),
             std::string("Several tags on the reader. Leave only one."));
    for (const char *code : {"no_tag", "several_tags", "tag_mismatch", "no_reader"})
        QVERIFY(osc::notSentToTag(code));
    for (const char *code : {"tag_lost", "write_failed", "busy", ""})
        QVERIFY(!osc::notSentToTag(code));
    QCOMPARE(osc::errorText(object(R"({"code":"odd","message":"Said %1"})")).render(), std::string("Said %1"));
    QCOMPARE(osc::errorText(object(R"({"code":"odd"})")).render(), std::string("odd"));
    QVERIFY(osc::errorText({}).isEmpty());
    QVERIFY(reply(R"({"status":"ok"})").isOk());
    QVERIFY(reply(R"({"status":"error"})").isError());
    const osc::Reply none = reply(R"({"status":1,"tags":5})");
    QVERIFY(!none.isOk() && !none.isError() && none.tags.empty());
}

// NFC-V writes with a garbled answer
void TestCoreLib::splitterRepeats()
{
    osc::Splitter s(hmac);
    osc::Text error;
    const osc::JsonObject cmd = osc::type5::request("E004010800000000", hex("2105CAFE0001"), false);
    const osc::Reply good = reply(R"({"status":"ok","cmd":"i15xfer","data":""})");
    const auto begin = [&] {
        QVERIFY(s.plan(cmd, reader(300, 300, true), 0, &error) == osc::Splitter::Plan::Split);
        const osc::Splitter::Next n = s.first(0);
        QVERIFY(n.send && osc::compactJson(n.command) == osc::compactJson(cmd));
    };
    begin();
    osc::Splitter::Next n = s.reply(good, {}, 0);
    QVERIFY(!n.send && n.reply.isOk());
    // Twice garbled, then fine
    begin();
    for (int i = 0; i < 2; ++i) {
        n = s.reply(::error("write_failed"), {}, 0);
        QVERIFY(n.send && osc::compactJson(n.command) == osc::compactJson(cmd));
    }
    QVERIFY(s.reply(good, {}, 0).reply.isOk());
    // Three times at most
    begin();
    s.reply(::error("write_failed"), {}, 0);
    s.reply(::error("write_failed"), {}, 0);
    n = s.reply(::error("write_failed"), {}, 0);
    QVERIFY(!n.send);
    QCOMPARE(n.reply.code(), std::string("write_failed"));
    // Other errors end at once, even at first
    for (const char *code : {"no_tag", "tag_mismatch", "no_reader", "tag_error", "tag_lost", "busy"}) {
        begin();
        n = s.reply(::error(code), {}, 0);
        QVERIFY2(!n.send && n.reply.code() == code, code);
        // "no_tag" after a write is no "nothing sent"
        begin();
        s.reply(::error("write_failed"), {}, 0);
        n = s.reply(::error(code), {}, 0);
        const bool notSent = osc::notSentToTag(code);
        QVERIFY2(!n.send && n.reply.code() == (notSent ? "write_failed" : code), code);
    }
    // Once only: LOCK BLOCK, passwords, or no room
    for (const char *data : {"2205", "B30401AABBCCDD", "B40401AABBCCDD"})
        QVERIFY(s.plan(osc::type5::request("E004010800000000", hex(data), false), reader(300, 300, true), 0, &error)
                == osc::Splitter::Plan::Whole);
    QVERIFY(s.plan(cmd, reader(60, 300, true), 0, &error) == osc::Splitter::Plan::Whole);
}

// Which commands are repeated after which failure
void TestCoreLib::repeatedOnce_data()
{
    QTest::addColumn<QByteArray>("command");
    QTest::addColumn<QByteArray>("codes"); // repeated after these only
    const auto row = [](const char *name, const char *command, const char *codes) {
        QTest::newRow(name) << QByteArray(command) << QByteArray(codes);
    };
    const auto xfer = [&row](const char *name, const char *data, const char *codes) {
        row(name, QByteArray(R"({"cmd":"i15xfer","uid":"E004010800000000","data":"%1"})").replace("%1", data), codes);
    };
    row("select", R"({"cmd":"select"})", "tag_lost"); // it slipped while it was probed
    row("select, waits", R"({"cmd":"select","timeout":1000})", "tag_lost");
    row("select, only looks", R"({"cmd":"select","timeout":300})", "");
    row("mfcread, short wait", R"({"cmd":"mfcread","block":0,"count":4,"timeout":300})", "");
    row("mfcwrite, short wait", R"({"cmd":"mfcwrite","block":4,"data":"00112233445566778899AABBCCDDEEFF","timeout":300})", "");
    row("mfcread, long wait", R"({"cmd":"mfcread","block":0,"count":4,"timeout":1000})", "no_tag tag_lost");
    row("mfcread", R"({"cmd":"mfcread","block":0,"count":4})", "no_tag tag_lost");
    row("mfcwprobe", R"({"cmd":"mfcwprobe","block":0})", "no_tag tag_lost");
    row("scan", R"({"cmd":"scan"})", "no_tag tag_lost");
    row("mfcwrite", R"({"cmd":"mfcwrite","block":4,"data":"00112233445566778899AABBCCDDEEFF"})", "no_tag");
    row("mfcwrite, open trailer", R"({"cmd":"mfcwrite","block":7,"data":"FFFFFFFFFFFFFF078069FFFFFFFFFFFF"})", "no_tag");
    row("mfcwrite, final trailer", R"({"cmd":"mfcwrite","block":7,"data":"D3F7D3F7D3F7078F0F43FFFFFFFFFFFF"})", "");
    row("mfcwrite, block 0", R"({"cmd":"mfcwrite","block":0,"block0":true,"data":"3A1C6DAE5F0804006263646566676869"})", "");
    row("ntagread", R"({"cmd":"ntagread","page":4})", "no_tag tag_lost read_failed write_failed verify_failed wrong_tag");
    row("ntagread, password", R"({"cmd":"ntagread","pwd":"01020304"})",
        "no_tag read_failed write_failed verify_failed wrong_tag");
    row("ntagwrite", R"({"cmd":"ntagwrite","page":4,"data":"00000000"})",
        "no_tag tag_lost read_failed write_failed verify_failed wrong_tag");
    row("ntagwrite, password", R"({"cmd":"ntagwrite","page":4,"data":"00000000","pwd":"01020304"})",
        "no_tag read_failed write_failed verify_failed wrong_tag");
    row("ntagwrite, container", R"({"cmd":"ntagwrite","page":3,"data":"E1103E00"})", "");
    row("ntagwrite, no page", R"({"cmd":"ntagwrite","data":"00000000"})", "");
    row("ntagprotect", R"({"cmd":"ntagprotect","newpwd":"01020304","pack":"0506","auth0":2})", "no_tag wrong_tag");
    row("ntagunprotect", R"({"cmd":"ntagunprotect","pwd":"01020304"})", "no_tag wrong_tag");
    row("ntaglock", R"({"cmd":"ntaglock"})", "");
    row("raw, READ", R"({"cmd":"raw","data":"3000","crc":true,"wupa":true})", "no_tag");
    row("raw, other", R"({"cmd":"raw","data":"40","bits":7,"wupa":true})", "");
    row("i15inv", R"({"cmd":"i15inv"})", "");
    xfer("read block", "2005", "no_tag tag_lost read_failed");
    xfer("write block", "2105AABBCCDD", "no_tag tag_lost read_failed");
    xfer("random number", "B204", "no_tag");
    xfer("system information", "2B", "no_tag"); // Splitter
    for (const char *data : {"2205", "28", "2A", "A404", "B30401AABBCCDD", "B40401AABBCCDD", "B704", "B90401AABBCCDD", ""})
        xfer(QByteArray("final or password ").append(data), data, "");
    row("read block, waits", R"({"cmd":"i15xfer","uid":"E004010800000000","data":"2005","timeout":1000})", "no_tag");
    row("field", R"({"cmd":"field","on":true})", "");
    row("no command", "{}", "");
}

void TestCoreLib::repeatedOnce()
{
    QFETCH(QByteArray, command);
    QFETCH(QByteArray, codes);
    const osc::JsonObject cmd = object(command);
    const QList<QByteArray> repeated = codes.isEmpty() ? QList<QByteArray>() : codes.split(' ');
    const auto failed = [](const QByteArray &code) { return reply(R"({"status":"error","code":")" + code + R"("})"); };
    const osc::Reply good = reply(R"({"status":"ok"})");
    for (const QByteArray code : {"no_tag", "tag_lost", "read_failed", "write_failed", "verify_failed", "auth_failed", "wrong_tag",
                                  "tag_error", "tag_mismatch", "several_tags", "no_reader", "invalid_argument", "busy", ""}) {
        osc::Repeat r;
        r.sent(cmd, 300);
        QVERIFY(!r.wants(good));
        const bool again = r.wants(failed(code));
        QVERIFY2(again == repeated.contains(code), code.constData());
        if (!again) {
            QCOMPARE(r.counting(failed(code)).code(), code.toStdString());
            continue;
        }
        // A short wait; "raw" waits for the answer
        const bool raw = osc::stringAt(cmd, SP_KEY_CMD) == SP_CMD_RAW;
        QCOMPARE(osc::intAt(r.command(), SP_KEY_TIMEOUT, -1), raw ? -1 : code == "tag_lost" ? 5000 : 1000);
        QVERIFY(!r.wants(failed(code))); // once only
        QVERIFY(r.counting(good).isOk());
        // Nothing sent: the first one tells more
        QCOMPARE(r.counting(failed("no_tag")).code(), code.toStdString());
        QCOMPARE(r.counting(failed("several_tags")).code(), code == "no_tag" ? std::string("several_tags") : code.toStdString());
        QCOMPARE(r.counting(failed("read_failed")).code(), std::string("read_failed"));
        // Refused now: the first one may have written
        const bool writes = command.contains("ntagwrite") || command.contains("\"2105");
        for (const char *second : {"auth_failed", "wrong_tag", "tag_error", "busy"}) {
            const bool earlier = writes && code != "no_tag" && code != "wrong_tag";
            QCOMPARE(r.counting(failed(second)).code(), earlier ? code.toStdString() : std::string(second));
        }
        // Line too long: keeps its waiting time
        r.sent(cmd, 10);
        QVERIFY(r.wants(failed(code)));
        QCOMPARE(osc::compactJson(r.command()), osc::compactJson(cmd));
        r.wipe();
        QVERIFY(r.command().empty() && !r.wants(failed(code)));
    }
    osc::Repeat none;
    QVERIFY(!none.wants(failed("no_tag")));
}

// The answer that may have written counts
void TestCoreLib::ntagAgain()
{
    const osc::Reply good = reply(R"({"status":"ok"})");
    const auto run = [](const char *command, const std::vector<const char *> &codes) {
        osc::JsonObject cmd = object(command);
        osc::ntag::Again again;
        std::string counts;
        for (const char *code : codes) {
            const bool sent = again.wants(error(code), false, &cmd);
            counts = again.counting(error(code)).code();
            if (!sent)
                break;
        }
        return counts;
    };
    const char *const write = R"({"cmd":"ntagwrite","page":4,"data":"00000000","pwd":"01020304"})";
    const char *const open = R"({"cmd":"ntagunprotect","pwd":"01020304"})";
    const char *const protect = R"({"cmd":"ntagprotect","newpwd":"01020304","pack":"0506","auth0":2})";
    for (const char *command : {write, open}) {
        for (const char *code : {"tag_lost", "write_failed", "verify_failed", "read_failed"})
            QCOMPARE(run(command, {"auth_failed", code}), std::string(code));
        for (const char *code : {"tag_lost", "write_failed", "verify_failed"})
            QCOMPARE(run(command, {code, "auth_failed"}), std::string(code));
        QCOMPARE(run(command, {"auth_failed", "auth_failed"}), std::string("auth_failed"));
        QCOMPARE(run(command, {"auth_failed", "no_tag"}), std::string("auth_failed"));
    }
    // Three tries: the second one may have written
    QCOMPARE(run(protect, {"read_failed", "auth_failed", "auth_failed"}), std::string("read_failed"));
    // Reading changes nothing
    QCOMPARE(run(R"({"cmd":"ntagread","pwd":"01020304"})", {"auth_failed", "tag_lost"}), std::string("auth_failed"));
    // Done: not sent again
    osc::JsonObject cmd = object(protect);
    osc::ntag::Again again;
    QVERIFY(again.wants(error("tag_lost"), false, &cmd));
    QVERIFY(!again.wants(good, false, &cmd) && again.counting(good).isOk());
    again.wipe();
    QCOMPARE(again.counting(error("no_tag")).code(), std::string("no_tag"));
}

void TestCoreLib::splitterWhole()
{
    osc::Splitter s(hmac);
    osc::Text error;
    for (const char *cmd : {R"({"cmd":"ping"})", R"({"cmd":"select"})", R"({"cmd":"ntagread","page":4})",
                            R"({"cmd":"mfcread","block":0,"count":18})", R"({"cmd":"mfcread","block":0,"count":65})",
                            R"({"cmd":"mfcread","block":"0","count":64})", R"({"cmd":"mfcwrite","block":1,"data":"00"})",
                            "{}"}) {
        QVERIFY2(s.plan(object(cmd), reader(), 0, &error) == osc::Splitter::Plan::Whole, cmd);
        QVERIFY(!s.isActive());
    }
    QVERIFY(error.isEmpty());
    // NFC-V reader, no waiting time: no search
    osc::ReaderInfo info = reader(300, 300, true);
    QVERIFY(s.plan(object(R"({"cmd":"select","timeout":0})"), info, 0, &error) == osc::Splitter::Plan::Whole);
    // Nor without the inventory command, or its interface
    info.commands.clear();
    QVERIFY(s.plan(object(R"({"cmd":"select"})"), info, 0, &error) == osc::Splitter::Plan::Whole);
    info = reader(300, 300, true);
    info.readers[0].rf = {"14a"};
    QVERIFY(s.plan(object(R"({"cmd":"select"})"), info, 0, &error) == osc::Splitter::Plan::Whole);
    // A new plan ends the old one
    QVERIFY(s.plan(object(R"({"cmd":"bamburead"})"), reader(), 0, &error) == osc::Splitter::Plan::Split);
    QVERIFY(s.plan(object(R"({"cmd":"ping"})"), reader(), 0, &error) == osc::Splitter::Plan::Whole);
    QVERIFY(!s.isActive());
    // The waiting time goes to commands that wait
    for (const auto &[cmd, sent] : {std::pair(R"({"cmd":"select"})", R"({"cmd":"select","timeout":2500})"),
                                    std::pair(R"({"cmd":"select","timeout":300})", R"({"cmd":"select","timeout":300})"),
                                    std::pair(R"({"cmd":"ping"})", R"({"cmd":"ping"})"),
                                    std::pair(R"({"block":4,"cmd":"mfcread"})", R"({"block":4,"cmd":"mfcread"})")}) {
        QVERIFY(s.plan(object(cmd), reader(), 2500, &error) == osc::Splitter::Plan::Whole);
        QCOMPARE(osc::compactJson(s.command()), std::string(sent));
    }
    QVERIFY(s.plan(object(R"({"cmd":"bamburead"})"), reader(), 2500, &error) == osc::Splitter::Plan::Split);
    QCOMPARE(osc::compactJson(s.first(0).command), std::string(R"({"cmd":"select","timeout":2500})"));
    s.reset();
    QVERIFY(osc::Splitter::tooLong(300, 300).isEmpty());
    QCOMPARE(osc::Splitter::tooLong(301, 300).render(),
             std::string("The command is too long for this reader (301 of 300 characters)."));
    // Nothing planned: nothing to send, no crash
    QVERIFY(!s.first(0).send);
    QVERIFY(!s.reply(reply(R"({"status":"ok"})"), {}, 0).send);
}

void TestCoreLib::splitterWrite()
{
    osc::Splitter s(hmac);
    osc::Text error;
    // Room for the short wait of a repetition
    int fits = 0, split = 0;
    for (int pages = 20; pages < 30; ++pages) {
        osc::JsonObject one = object(R"({"cmd":"ntagwrite","page":4,"uid":"04A1B2C3D4E5F6"})");
        osc::jsonInsert(&one, "data", osc::jsonString(std::string(size_t(pages) * 8, '0')));
        const bool isWhole = s.plan(one, reader(), 0, &error) == osc::Splitter::Plan::Whole;
        ++(isWhole ? fits : split);
        QCOMPARE(isWhole, osc::lineSize(one) + 15 <= 300);
    }
    QVERIFY(fits > 0 && split > 0);
    // Cannot be split, but fits: the reader answers
    osc::JsonObject odd = object(R"({"cmd":"ntagwrite","page":4})");
    osc::jsonInsert(&odd, "data", osc::jsonString(std::string(245, '0')));
    QVERIFY(osc::lineSize(odd) <= 300 && osc::lineSize(odd) + 15 > 300);
    QVERIFY(s.plan(odd, reader(), 0, &error) == osc::Splitter::Plan::Whole);
    QCOMPARE(osc::compactJson(s.command()), osc::compactJson(odd));
    osc::Bytes data;
    for (int i = 0; i < 480; ++i)
        data += char(i);
    osc::JsonObject cmd = object(R"({"cmd":"ntagwrite","page":4,"uid":"04A1B2C3D4E5F6"})");
    osc::jsonInsert(&cmd, "data", osc::jsonString(osc::toHex(data)));
    QVERIFY(s.plan(cmd, reader(), 0, &error) == osc::Splitter::Plan::Split);
    QVERIFY(s.isActive());
    osc::Splitter::Next n = s.first(0);
    osc::Bytes written(data.size(), '\0');
    std::vector<int> pages;
    int bytes = 0;
    while (n.send) {
        osc::JsonObject line = n.command;
        osc::jsonInsert(&line, "id", osc::jsonNumber(2147483647));
        osc::jsonInsert(&line, "timeout", osc::jsonNumber(1000)); // room for the repetition
        QVERIFY(osc::compactJson(line).size() <= 300);
        QCOMPARE(osc::intAt(n.command, "end"), 4 + 120 - 1);
        QCOMPARE(osc::stringAt(n.command, "uid"), std::string("04A1B2C3D4E5F6"));
        const osc::Bytes part = hex(osc::stringAt(n.command, "data").c_str());
        pages.push_back(osc::intAt(n.command, "page"));
        written.replace(size_t(pages.back() - 4) * 4, part.size(), part);
        bytes += int(part.size());
        osc::Reply r = reply(R"({"status":"ok","cmd":"ntagwrite","id":5})");
        osc::jsonInsert(&r.message, "bytes", osc::jsonNumber((long long)part.size()));
        n = s.reply(r, {}, 0);
        QCOMPARE(n.done, int(pages.size()));
        QVERIFY(n.total >= n.done);
    }
    QCOMPARE(n.done, n.total);
    QCOMPARE(written, data);
    QCOMPARE(bytes, 480);
    // The last piece first, then ascending
    QCOMPARE(*std::max_element(pages.begin(), pages.end()), pages.front());
    QVERIFY(std::is_sorted(pages.begin() + 1, pages.end()));
    QCOMPARE(osc::compactJson(n.reply.message), std::string(R"({"bytes":480,"cmd":"ntagwrite","status":"ok"})"));
    s.reset();
    QVERIFY(!s.isActive());
    // At most 64 pages at once
    QVERIFY(s.plan(cmd, reader(980), 0, &error) == osc::Splitter::Plan::Split);
    QCOMPARE(osc::stringAt(s.first(0).command, "data").size(), size_t(56 * 8));
    QCOMPARE(osc::stringAt(s.reply(reply(R"({"status":"ok"})"), {}, 0).command, "data").size(), size_t(64 * 8));
    // Just at the limit, with the wait: whole
    osc::JsonObject whole = cmd;
    osc::jsonInsert(&whole, "timeout", osc::jsonNumber(1000));
    osc::jsonInsert(&whole, "id", osc::jsonNumber(2147483647));
    const int size = int(osc::compactJson(whole).size());
    QVERIFY(s.plan(cmd, reader(size), 0, &error) == osc::Splitter::Plan::Whole);
    QVERIFY(s.plan(cmd, reader(size - 1), 0, &error) == osc::Splitter::Plan::Split);
    // What one command could not carry
    const std::string many(2 * 896, '0');
    for (const auto &[page, text] : std::initializer_list<std::pair<osc::JsonValue, std::string>>{
             {osc::jsonNumber(4), many}, {osc::jsonNumber(4), std::string(301, 'A')},
             {osc::jsonNumber(4), std::string(600, 'X')}, {osc::jsonNumber(4), std::string(602, '0')},
             {osc::jsonNumber(4), std::string(600, '0') + "  "}, {osc::jsonNumber(4), std::string(599, '0')},
             {osc::jsonString("4"), std::string(600, '0')}}) {
        osc::jsonInsert(&cmd, "page", page);
        osc::jsonInsert(&cmd, "data", osc::jsonString(text));
        QVERIFY(s.plan(cmd, reader(), 0, &error) == osc::Splitter::Plan::Refused);
        QVERIFY(!s.isActive());
        QVERIFY(error.render().find("too long for this reader") != std::string::npos);
        QCOMPARE(error.args().back(), std::string("300"));
    }
    // No room for even one page
    osc::jsonInsert(&cmd, "page", osc::jsonNumber(4));
    osc::jsonInsert(&cmd, "data", osc::jsonString(std::string(600, '0')));
    QVERIFY(s.plan(cmd, reader(100), 0, &error) == osc::Splitter::Plan::Refused);
}

void TestCoreLib::splitterWriteStops_data()
{
    QTest::addColumn<QByteArray>("cmd");
    QTest::addColumn<int>("good");
    QTest::addColumn<QByteArray>("code");
    QTest::addColumn<QByteArray>("expected");
    QTest::newRow("at once") << "ntagwrite"_ba << 0 << "no_tag"_ba << "no_tag"_ba;
    QTest::newRow("several at once") << "ntagwrite"_ba << 0 << "several_tags"_ba << "several_tags"_ba;
    QTest::newRow("several later") << "ntagwrite"_ba << 1 << "several_tags"_ba << "write_failed"_ba;
    QTest::newRow("later") << "ntagwrite"_ba << 1 << "no_tag"_ba << "write_failed"_ba;
    QTest::newRow("NTAG key") << "ntagwrite"_ba << 1 << "auth_failed"_ba << "write_failed"_ba;
    QTest::newRow("Classic key") << "mfcwrite"_ba << 1 << "auth_failed"_ba << "auth_failed"_ba;
    QTest::newRow("verify") << "mfcwrite"_ba << 1 << "verify_failed"_ba << "verify_failed"_ba;
}

void TestCoreLib::splitterWriteStops()
{
    QFETCH(QByteArray, cmd);
    QFETCH(int, good);
    QFETCH(QByteArray, code);
    QFETCH(QByteArray, expected);
    osc::Splitter s(hmac);
    osc::Text error;
    osc::JsonObject command{{"cmd", osc::jsonString(cmd.toStdString())}, {"page", osc::jsonNumber(4)},
                            {"block", osc::jsonNumber(4)}, {"data", osc::jsonString(std::string(960, '0'))}};
    QVERIFY(s.plan(command, reader(), 0, &error) == osc::Splitter::Plan::Split);
    osc::Splitter::Next n = s.first(0);
    for (int i = 0; i < good; ++i)
        n = s.reply(reply(R"({"status":"ok","bytes":48})"), {}, 0);
    QVERIFY(n.send);
    n = s.reply(reply(("{\"status\":\"error\",\"code\":\"" + code + "\"}").constData()), {}, 0);
    QVERIFY(!n.send);
    QCOMPARE(n.total, 0);
    QCOMPARE(n.reply.code(), expected.toStdString());
    QVERIFY(n.reply.isError() && n.error.isEmpty());
}

void TestCoreLib::splitterReads()
{
    osc::Splitter s(hmac);
    osc::Text error;
    QVERIFY(s.plan(object(R"({"cmd":"mfcread","block":8,"count":40,"key":"FFFFFFFFFFFF"})"), reader(), 0, &error)
            == osc::Splitter::Plan::Split);
    osc::Splitter::Next n = s.first(0);
    std::string all;
    std::vector<int> counts;
    while (n.send) {
        QCOMPARE(osc::intAt(n.command, "block"), 8 + int(all.size()) / 32);
        counts.push_back(osc::intAt(n.command, "count"));
        const std::string part(size_t(counts.back()) * 32, char('0' + counts.size()));
        all += part;
        const std::string first = counts.size() == 1 ? ",\"first\":true" : "";
        n = s.reply(reply(("{\"status\":\"ok\",\"block\":99,\"data\":\"" + part + "\"" + first + "}").c_str()), {}, 0);
    }
    QCOMPARE(counts, (std::vector<int>{18, 18, 4}));
    // Built on the first reply
    QVERIFY(osc::jsonValue(n.reply.message, "first").kind == osc::JsonValue::Kind::Bool);
    QCOMPARE(osc::stringAt(n.reply.message, "data"), all);
    QCOMPARE(osc::intAt(n.reply.message, "block"), 8);
    // NTAG213: 45 pages, 36 of user memory
    QVERIFY(s.plan(object(R"({"cmd":"ntagread","pwd":"01020304"})"), reader(300, 64), 0, &error)
            == osc::Splitter::Plan::Split);
    n = s.first(0);
    QCOMPARE(osc::intAt(n.command, "page"), 4);
    QCOMPARE(osc::intAt(n.command, "count"), 16);
    n = s.reply(reply(("{\"status\":\"ok\",\"pages\":45,\"page\":4,\"data\":\"" + std::string(128, '1') + "\"}").c_str()),
                {}, 0);
    QCOMPARE(n.total, 3);
    QCOMPARE(osc::intAt(n.command, "page"), 20);
    QCOMPARE(osc::stringAt(n.command, "pwd"), std::string("01020304"));
    n = s.reply(reply(("{\"status\":\"ok\",\"data\":\"" + std::string(128, '2') + "\"}").c_str()), {}, 0);
    QCOMPARE(osc::intAt(n.command, "page"), 36);
    QCOMPARE(osc::intAt(n.command, "count"), 4);
    n = s.reply(reply(("{\"status\":\"ok\",\"data\":\"" + std::string(32, '3') + "\"}").c_str()), {}, 0);
    QVERIFY(!n.send);
    QCOMPARE(osc::stringAt(n.reply.message, "data").size(), size_t(288));
    QCOMPARE(osc::intAt(n.reply.message, "pages"), 45);
    for (const char *key : {"page", "id"})
        QVERIFY(osc::jsonValue(n.reply.message, key).kind == osc::JsonValue::Kind::Missing);
    // One command is enough: no progress
    QVERIFY(s.plan(object(R"({"cmd":"ntagread"})"), reader(), 0, &error) == osc::Splitter::Plan::Split);
    s.first(0);
    n = s.reply(reply(("{\"status\":\"ok\",\"pages\":45,\"data\":\"" + std::string(288, '1') + "\"}").c_str()), {}, 0);
    QVERIFY(!n.send);
    QCOMPARE(n.total, 0);
    QCOMPARE(osc::stringAt(n.reply.message, "data"), std::string(288, '1'));
    // Limit told after the start; absurd page counts
    for (const auto &[pages, count, total] : {std::tuple{231, 16, 13}, std::tuple{2147483647, 16, 15},
                                              std::tuple{-2147483647, 0, 1}}) {
        QVERIFY(s.plan(object(R"({"cmd":"ntagread"})"), reader(), 0, &error) == osc::Splitter::Plan::Split);
        s.first(0);
        s.setMaxData(64);
        osc::Reply r = reply(("{\"status\":\"ok\",\"data\":\"" + std::string(288, '1') + "\"}").c_str());
        osc::jsonInsert(&r.message, "pages", osc::jsonNumber(pages));
        n = s.reply(r, {}, 0);
        QCOMPARE(osc::intAt(n.command, "count"), count);
        QCOMPARE(n.total > 1 ? n.total : 1, total);
    }
}

void TestCoreLib::splitterBambu()
{
    osc::Splitter s(hmac);
    osc::Text error;
    const auto start = [&] {
        QVERIFY(s.plan(object(R"({"cmd":"bamburead","timeout":700})"), reader(), 0, &error)
                == osc::Splitter::Plan::Split);
        const osc::Splitter::Next n = s.first(0);
        QCOMPARE(osc::compactJson(n.command), std::string(R"({"cmd":"select","timeout":700})"));
    };
    start();
    osc::Splitter::Next n = s.reply(reply(R"({"status":"ok","uid":"3A1C6DAE","type":"MIFARE_1K"})"), {}, 0);
    const std::vector<osc::Bytes> keys = osc::bambu::Dump::deriveKeysA(hex("3A1C6DAE"), hmac);
    for (int sector = 0; sector < 16; ++sector) {
        QVERIFY(n.send);
        QCOMPARE(osc::intAt(n.command, "block"), sector * 4);
        QCOMPARE(osc::stringAt(n.command, "key"), osc::toHex(keys[size_t(sector)]));
        n = s.reply(reply(("{\"status\":\"ok\",\"data\":\"" + std::string(128, char('A' + sector % 6)) + "\"}").c_str()),
                    {}, 0);
        QCOMPARE(n.done, sector + 2);
        QCOMPARE(n.total, 17);
    }
    QVERIFY(!n.send);
    QCOMPARE(n.reply.blocks.size(), size_t(64));
    QCOMPARE(n.reply.blocks.at(4), std::string(32, 'B'));
    QCOMPARE(osc::compactJson(n.reply.message),
             std::string(R"({"cmd":"bamburead","status":"ok","type":"MIFARE_1K","uid":"3A1C6DAE"})"));
    // Same reads with NFC-V: the search is over
    QVERIFY(s.plan(object(R"({"cmd":"bamburead"})"), reader(300, 300, true), 0, &error) == osc::Splitter::Plan::Split);
    n = s.first(0);
    std::vector<int> asked;
    n = s.reply(reply(R"({"status":"ok","uid":"3A1C6DAE","type":"MIFARE_4K"})"), {}, 100);
    while (n.send && asked.size() < 20) {
        QCOMPARE(osc::stringAt(n.command, "cmd"), std::string("mfcread"));
        asked.push_back(osc::intAt(n.command, "block"));
        // Three and a half blocks: whole ones count
        n = s.reply(reply(("{\"status\":\"ok\",\"data\":\"" + std::string(112, '7') + "\"}").c_str()), {}, 200);
    }
    QCOMPARE(asked.size(), size_t(16));
    QCOMPARE(asked.back(), 60);
    QCOMPARE(osc::stringAt(n.reply.message, "type"), std::string("MIFARE_4K"));
    QCOMPARE(n.reply.blocks.size(), size_t(48));
    // Refusals without a block number
    for (const auto &[failure, code] : {std::pair{R"({"status":"error","code":"auth_failed"})", "read_failed"},
                                        std::pair{R"({"status":"error","code":"read_failed"})", "read_failed"}}) {
        start();
        s.reply(reply(R"({"status":"ok","uid":"3A1C6DAE","type":"MIFARE_1K"})"), {}, 0);
        QVERIFY(s.reply(reply(failure), {}, 0).send);
        n = s.reply(reply(failure), {}, 0);
        QVERIFY(!n.send);
        QCOMPARE(osc::stringAt(n.reply.message, "code"), std::string(code));
    }
    // Key refused, read error, wrong tag, no UID
    for (const auto &[failure, code, text] : std::initializer_list<std::tuple<const char *, const char *, const char *>>{
             {R"({"status":"error","code":"auth_failed","block":0})", "no_data", "sector 0 "},
             {R"({"status":"error","code":"auth_failed","block":12})", "read_failed", "sector 3 "},
             {R"({"status":"error","code":"read_failed","block":13})", "read_failed", "block 13 (sector 3)"}}) {
        start();
        s.reply(reply(R"({"status":"ok","uid":"3A1C6DAE","type":"MIFARE_1K"})"), {}, 0);
        QVERIFY(s.reply(reply(failure), {}, 0).send);
        n = s.reply(reply(failure), {}, 0);
        QVERIFY(!n.send);
        QCOMPARE(osc::stringAt(n.reply.message, "code"), std::string(code));
        QVERIFY(n.error.render().find(text) != std::string::npos);
    }
    for (const auto &[selected, code] : std::initializer_list<std::pair<const char *, const char *>>{
             {R"({"status":"ok","uid":"04A1B2C3D4E5F6","type":"ULTRALIGHT_NTAG"})", "wrong_tag"},
             {R"({"status":"ok","uid":"3A1C6D","type":""})", "wrong_tag"},
             {R"({"status":"ok","uid":"XYZ","type":"MIFARE_1K"})", "internal"}}) {
        start();
        n = s.reply(reply(selected), {}, 0);
        QVERIFY(!n.send);
        QCOMPARE(osc::stringAt(n.reply.message, "code"), std::string(code));
    }
}

void TestCoreLib::splitterFindsNfcV()
{
    osc::Splitter s(hmac);
    osc::Text error;
    const char *noTag = R"({"status":"error","code":"no_tag"})";
    const char *two = R"({"status":"ok","tags":[{"uid":"E0040108662F6FBC","dsfid":"A5"},{"uid":"E002500000000000"}]})";
    const auto start = [&] {
        QVERIFY(s.plan(object(R"({"cmd":"select"})"), reader(300, 300, true), 2000, &error)
                == osc::Splitter::Plan::Split);
        osc::Splitter::Next n = s.first(1000);
        QCOMPARE(osc::compactJson(n.command), std::string(R"({"cmd":"select","timeout":500})"));
        n = s.reply(reply(noTag), {}, 1500);
        QCOMPARE(osc::compactJson(n.command), std::string(R"({"cmd":"i15inv","timeout":300})"));
    };
    start();
    osc::Splitter::Next n = s.reply(reply(two), {}, 1800);
    QCOMPARE(osc::compactJson(n.command), std::string(R"({"cmd":"i15xfer","data":"2B","uid":"E0040108662F6FBC"})"));
    QVERIFY(n.uidFound);
    QCOMPARE(n.log.render(), std::string("2 NFC-V tags are on the reader; using E0040108662F6FBC."));
    n = s.reply(reply(R"({"status":"ok","data":"0FBC"})"), {}, 1900);
    QVERIFY(!n.send);
    QCOMPARE(osc::compactJson(n.reply.message),
             std::string(R"({"cmd":"select","dsfid":"A5","status":"ok","sysinfo":"0FBC","type":"ISO15693","uid":"E0040108662F6FBC"})"));
    // The expected one of two, without information
    start();
    n = s.reply(reply(two), "e002500000000000", 1800);
    QCOMPARE(osc::stringAt(n.command, "uid"), std::string("E002500000000000"));
    n = s.reply(reply(R"({"status":"error","code":"tag_error"})"), {}, 1900);
    QCOMPARE(osc::compactJson(n.reply.message),
             std::string(R"({"cmd":"select","status":"ok","type":"ISO15693","uid":"E002500000000000"})"));
    // Neither is expected
    start();
    n = s.reply(reply(two), "E0040100000000FF", 1800);
    QVERIFY(!n.send && !n.uidFound);
    QCOMPARE(osc::stringAt(n.reply.message, "code"), std::string("tag_mismatch"));
    QCOMPARE(n.error.render(),
             std::string("Tag E0040108662F6FBC is on the reader instead of tag E0040100000000FF."));
    // One tag: nothing to say
    start();
    n = s.reply(reply(R"({"status":"ok","tags":[{"uid":"E002500000000000"}]})"), {}, 1800);
    QVERIFY(n.send && n.log.isEmpty());
    // Tag gone before its information
    const char *lost = R"({"status":"error","code":"tag_lost"})";
    for (const char *second : {lost, noTag}) {
        start();
        s.reply(reply(two), {}, 1800);
        n = s.reply(reply(lost), {}, 1900);
        QCOMPARE(osc::compactJson(n.command),
                 std::string(R"({"cmd":"i15xfer","data":"2B","timeout":5000,"uid":"E0040108662F6FBC"})"));
        n = s.reply(reply(second), {}, 2900);
        QVERIFY(!n.send);
        QCOMPARE(osc::compactJson(n.reply.message), std::string(R"({"cmd":"select","code":"tag_lost","status":"error"})"));
    }
    // Only one answer lost
    start();
    s.reply(reply(two), {}, 1800);
    s.reply(reply(lost), {}, 1900);
    n = s.reply(reply(R"({"status":"ok","data":"0FBC"})"), {}, 2000);
    QVERIFY(!n.send && n.reply.isOk());
    QCOMPARE(osc::stringAt(n.reply.message, "sysinfo"), std::string("0FBC"));
}

void TestCoreLib::splitterFindEnds()
{
    osc::Splitter s(hmac);
    osc::Text error;
    const char *noTag = R"({"status":"error","code":"no_tag"})";
    const auto start = [&](const char *cmd) {
        QVERIFY(s.plan(object(cmd), reader(300, 300, true), 0, &error) == osc::Splitter::Plan::Split);
        QVERIFY(s.first(0).send);
    };
    // Time ends after an inventory; short last turns
    start(R"({"cmd":"select","timeout":600})");
    osc::Splitter::Next n = s.reply(reply(noTag), {}, 550);
    QCOMPARE(osc::intAt(n.command, "timeout"), 100);
    n = s.reply(reply(R"({"status":"ok","tags":[]})"), {}, 599);
    QCOMPARE(osc::stringAt(n.command, "cmd"), std::string("select"));
    n = s.reply(reply(noTag), {}, 700);
    QCOMPARE(osc::stringAt(n.command, "cmd"), std::string("i15inv"));
    n = s.reply(reply(R"({"status":"ok","tags":[]})"), {}, 800);
    QVERIFY(!n.send);
    QCOMPARE(osc::stringAt(n.reply.message, "code"), std::string("no_tag"));
    QCOMPARE(n.error.render(), std::string("No tag on the reader."));
    // Waiting time from the caller, else 10 s
    for (const int wait : {0, 2000}) {
        const int end = 5000 + (wait > 0 ? wait : 10000);
        for (const bool over : {false, true}) {
            QVERIFY(s.plan(object(R"({"cmd":"select"})"), reader(300, 300, true), wait, &error)
                    == osc::Splitter::Plan::Split);
            s.first(5000);
            s.reply(reply(noTag), {}, 5500);
            n = s.reply(reply(noTag), {}, over ? end : end - 1);
            QCOMPARE(n.send, !over);
        }
    }
    // The reader's own answers pass
    for (const char *r : {R"({"status":"ok","uid":"3A1C6DAE"})", R"({"status":"error","code":"no_reader"})"}) {
        start(R"({"cmd":"select"})");
        n = s.reply(reply(r), {}, 100);
        QVERIFY(!n.send && n.error.isEmpty());
        osc::JsonObject expected = object(r);
        osc::jsonInsert(&expected, "cmd", osc::jsonString("select"));
        QCOMPARE(osc::compactJson(n.reply.message), osc::compactJson(expected));
    }
    // A Bambu read ends at an NFC-V tag
    start(R"({"cmd":"bamburead"})");
    s.reply(reply(noTag), {}, 500);
    s.reply(reply(R"({"status":"ok","tags":[{"uid":"E0040108662F6FBC","dsfid":"00"}]})"), {}, 600);
    n = s.reply(reply(R"({"status":"ok","data":"0FBC"})"), {}, 700);
    QVERIFY(!n.send);
    QCOMPARE(osc::stringAt(n.reply.message, "code"), std::string("wrong_tag"));
    QCOMPARE(osc::stringAt(n.reply.message, "type"), std::string("ISO15693"));
    // Another tag keeps what the reader named
    const osc::Reply other = osc::Splitter::otherTag(
        object(R"({"status":"ok","cmd":"select","id":7,"uid":"3A1C6DAE","type":"MIFARE_1K","sak":"08"})"), "11223344",
        &error);
    QCOMPARE(error.render(), std::string("Tag 3A1C6DAE is on the reader instead of tag 11223344."));
    QCOMPARE(osc::compactJson(other.message), std::string(R"({"cmd":"select","code":"tag_mismatch","id":7,"status":"error",)"
                                                          R"("type":"MIFARE_1K","uid":"3A1C6DAE"})"));
}

void TestCoreLib::replyTagData()
{
    osc::Reply r = reply(R"({"status":"ok","magic":["gen2",5,"gen4gtu"],"uid":"3a1c6dae","sak":"08","sig":""})");
    QVERIFY(r.hasMagic);
    QCOMPARE(r.magic, list({"gen2", "gen4gtu"}));
    const osc::tagid::Identity id = osc::tagid::fromReply(osc::tagid::selectReply(r));
    QCOMPARE(id.uid, std::string("3A1C6DAE"));
    QVERIFY(id.sigRead && id.sig.empty() && id.magicChecked);
    r = reply(R"({"status":"ok","magic":"gen2","uid":"3A1C6DAE","sig":5})");
    QVERIFY(!r.hasMagic && r.magic.empty());
    QVERIFY(!osc::tagid::fromReply(osc::tagid::selectReply(r)).sigRead);

    const char *ntag = R"({"status":"%1","uid":"04A1B2C3D4E5F6","model":"NTAG213","pages":45,"cc":"E1101200",)"
                       R"("lock":"0000000000","auth0":4,"access":128,"data":"0300FE00"})";
    const QByteArray ok = QByteArray(ntag).replace("%1", "ok");
    const osc::ntag::TagInfo t = osc::ntag::fromReply(reply(ok.constData()));
    QCOMPARE(t.type, std::string("NTAG213"));
    QCOMPARE(t.pages, 45);
    QCOMPARE(t.auth0, 4);
    QCOMPARE(t.access, 128);
    QCOMPARE(osc::toHex(t.cc), std::string("E1101200"));
    QCOMPARE(t.lock.size(), size_t(5));
    QCOMPARE(osc::toHex(t.data), std::string("0300FE00"));
    const QByteArray failed = QByteArray(ntag).replace("%1", "error");
    QVERIFY(!osc::ntag::fromReply(reply(failed.constData())).isValid());
    QCOMPARE(osc::ntag::fromReply(reply(R"({"status":"ok"})")).auth0, 0xFF);
}

void TestCoreLib::analyzerClassic()
{
    bool raw = true;
    osc::Analyzer a = analyzer([&raw] { return raw; });
    osc::Analyzer::Next n = a.start({});
    QVERIFY(n.kind == Kind::Send);
    QCOMPARE(osc::compactJson(n.command), std::string(R"({"cmd":"select"})"));
    QCOMPARE(n.step.render(), std::string("Identify the tag"));
    QCOMPARE(n.quiet, osc::tagErrors()); // expected while trying
    n = a.reply(reply(R"({"status":"ok","uid":"3A1C6DAE","sak":"08","type":"MIFARE_1K","magic":[]})"));
    QVERIFY(n.kind == Kind::Passwords);
    QCOMPARE(a.report().identity.uid, std::string("3A1C6DAE"));
    n = a.passwords({});
    QCOMPARE(n.step.render(), std::string("Sector 0: try key A 1 of 5"));
    QCOMPARE(n.total, 16);
    // Transport keys everywhere: key B is readable
    osc::Bytes sector(64, '\0');
    sector.replace(54, 4, hex("FF078069"));
    sector.replace(58, 6, hex("FFFFFFFFFFFF"));
    int reads = 0;
    for (; n.kind == Kind::Send && osc::stringAt(n.command, "cmd") == "mfcread"; ++reads) {
        QCOMPARE(osc::intAt(n.command, "block"), reads * 4);
        QCOMPARE(osc::intAt(n.command, "count"), 4);
        QCOMPARE(osc::stringAt(n.command, "key"), std::string("FFFFFFFFFFFF"));
        QCOMPARE(osc::stringAt(n.command, "uid"), std::string("3A1C6DAE"));
        QCOMPARE(n.done, reads);
        if (reads == 0)
            sector.replace(0, 4, hex("3A1C6DAE"));
        n = a.reply(dataReply(sector));
        sector.replace(0, 4, osc::Bytes(4, '\0'));
    }
    QCOMPARE(reads, 16);
    // Then the probe of block 0
    QCOMPARE(osc::stringAt(n.command, "cmd"), std::string("mfcwprobe"));
    QCOMPARE(osc::stringAt(n.command, "key"), std::string("FFFFFFFFFFFF"));
    QCOMPARE(n.done, 16);
    n = a.reply(reply(R"({"status":"ok","writable":true})"));
    QVERIFY(n.kind == Kind::Finished);
    QVERIFY(a.report().content == osc::taganalysis::Content::Empty);
    QCOMPARE(a.report().block0Writable, 1);
    QCOMPARE(a.report().sectors.size(), size_t(16));
    QVERIFY(a.report().sectors[15].keyBReadable);
    // Only true counts; a refusal is no failure
    for (const auto &[answer, writable] : {std::pair{R"({"status":"ok","writable":1})", 0},
                                           std::pair{R"({"status":"error","code":"auth_failed"})", -1},
                                           std::pair{R"({"status":"error","code":"tag_lost"})", -1}}) {
        a.start({});
        a.reply(reply(R"({"status":"ok","uid":"3A1C6DAE","sak":"09","type":"MIFARE_MINI"})"));
        n = a.passwords({});
        for (int s = 0; s < 5; ++s)
            n = a.reply(dataReply(sector));
        QCOMPARE(osc::stringAt(n.command, "cmd"), std::string("mfcwprobe"));
        n = a.reply(reply(answer));
        if (std::string(answer).find("auth_failed") != std::string::npos) { // once more
            QCOMPARE(osc::stringAt(n.command, "cmd"), std::string("mfcwprobe"));
            n = a.reply(reply(answer));
        }
        QVERIFY(n.kind == Kind::Finished);
        QCOMPARE(a.report().block0Writable, writable);
    }
    // One failed login, also in the next run
    for (int run = 0; run < 2; ++run) {
        a.start({});
        a.reply(reply(R"({"status":"ok","uid":"3A1C6DAE","sak":"09","type":"MIFARE_MINI"})"));
        n = a.passwords({});
        for (int s = 0; s < 5; ++s)
            n = a.reply(dataReply(sector));
        const std::string probe = osc::compactJson(n.command);
        n = a.reply(error("auth_failed"));
        QCOMPARE(osc::compactJson(n.command), probe);
    }
    QVERIFY(a.reply(reply(R"({"status":"ok","writable":true})")).kind == Kind::Finished);
    QCOMPARE(a.report().block0Writable, 1);
    // Without full raw access: no probe
    raw = false;
    a.start({});
    a.reply(reply(R"({"status":"ok","uid":"3A1C6DAE","sak":"09","type":"MIFARE_MINI"})"));
    n = a.passwords({});
    for (int s = 0; s < 5; ++s)
        n = a.reply(dataReply(sector));
    QVERIFY(n.kind == Kind::Finished);
    QCOMPARE(n.done, 5);
    QCOMPARE(a.report().block0Writable, -1);
    // Reader changed meanwhile: the current one counts
    a.start({});
    a.reply(reply(R"({"status":"ok","uid":"3A1C6DAE","sak":"09","type":"MIFARE_MINI"})"));
    n = a.passwords({});
    raw = true;
    for (int s = 0; s < 5; ++s)
        n = a.reply(dataReply(sector));
    QCOMPARE(osc::stringAt(n.command, "cmd"), std::string("mfcwprobe"));
    // Without the hook: no probe
    osc::Analyzer plain = analyzer(nullptr);
    plain.start({});
    plain.reply(reply(R"({"status":"ok","uid":"3A1C6DAE","sak":"09","type":"MIFARE_MINI"})"));
    n = plain.passwords({});
    for (int s = 0; s < 5; ++s)
        n = plain.reply(dataReply(sector));
    QVERIFY(n.kind == Kind::Finished);
}

void TestCoreLib::analyzerClassicKeys()
{
    using osc::tagkeys::Source;
    osc::tagkeys::Keys more;
    more.classicA = {{{hex("112233445566"), Source::Read}}};
    more.classicB = {{{hex("665544332211"), Source::Read}}};
    osc::Analyzer a = analyzer();
    a.start(more);
    a.reply(reply(R"({"status":"ok","uid":"3A1C6DAE","sak":"09","type":"MIFARE_MINI"})"));
    osc::Analyzer::Next n = a.passwords({hex("010203040506")});
    const auto key = [&n] { return osc::stringAt(n.command, "key"); };
    const char *refused = R"({"status":"error","code":"auth_failed"})";
    // Wrong keys until the given one
    int tries = 1;
    for (; n.kind == Kind::Send && key() != "112233445566"; ++tries)
        n = a.reply(reply(refused));
    QVERIFY(tries > 1);
    QCOMPARE(osc::intAt(n.command, "block"), 0);
    // Opens, but the data blocks refuse key A
    n = a.reply(reply(R"({"status":"error","code":"read_failed"})"));
    QCOMPARE(osc::intAt(n.command, "block"), 0); // once more
    QCOMPARE(key(), std::string("112233445566"));
    n = a.reply(reply(R"({"status":"error","code":"read_failed"})"));
    QCOMPARE(n.step.render(), std::string("Sector 0: read the access bits"));
    QCOMPARE(osc::intAt(n.command, "block"), 3);
    QCOMPARE(osc::intAt(n.command, "count"), 1);
    QCOMPARE(key(), std::string("112233445566"));
    // Trailer condition 3: key B is hidden
    osc::Bytes trailer(16, '\0');
    trailer.replace(6, 4, osc::mfc::accessBytes({0, 0, 0, 3}) + "\x40");
    n = a.reply(dataReply(trailer));
    for (tries = 0; n.kind == Kind::Send && key() != "665544332211"; ++tries) {
        QCOMPARE(osc::compactJson(n.command).find(R"("keyb":true)") != std::string::npos, true);
        QVERIFY(n.step.render().rfind("Sector 0: try key B ", 0) == 0);
        n = a.reply(reply(refused));
    }
    n = a.reply(dataReply(trailer));
    const osc::taganalysis::Sector &s = a.report().sectors[0];
    QVERIFY(s.keyA.source == Source::Read && s.keyB.source == Source::Read);
    QVERIFY(!s.keyBReadable && s.blocks.empty());
    QCOMPARE(int(s.gpb), 0x40);
    QCOMPARE(osc::intAt(n.command, "block"), 4);
    QCOMPARE(n.done, 1);
    // Trailer refused as well: next sector
    a.reply(reply(R"({"status":"error","code":"read_failed"})"));
    n = a.reply(reply(R"({"status":"error","code":"read_failed"})"));
    QCOMPARE(n.total, 0); // told once
    QCOMPARE(osc::intAt(n.command, "block"), 7);
    n = a.reply(reply(refused));
    QCOMPARE(osc::intAt(n.command, "block"), 8);
    QVERIFY(a.report().sectors[1].opened() && a.report().sectors[1].access.empty());
    // No key fits: next sector, still a result
    while (n.kind == Kind::Send && osc::stringAt(n.command, "cmd") == "mfcread")
        n = a.reply(reply(refused));
    QCOMPARE(key(), std::string("112233445566")); // probe with the key found
    n = a.reply(reply(refused));
    QCOMPARE(key(), std::string("112233445566"));
    n = a.reply(reply(refused));
    QVERIFY(n.kind == Kind::Finished);
    QVERIFY(!a.report().sectors[4].opened());
    // The saved password is a key B
    bool found = false;
    for (const osc::tagkeys::Key &k : a.keys().classicB[1])
        found = found || k.key == hex("010203040506");
    QVERIFY(found);
    // Sector 0 stays closed: no probe
    a.start({});
    a.reply(reply(R"({"status":"ok","uid":"3A1C6DAE","sak":"09","type":"MIFARE_MINI"})"));
    n = a.passwords({});
    while (n.kind == Kind::Send) {
        QCOMPARE(osc::stringAt(n.command, "cmd"), std::string("mfcread"));
        n = a.reply(reply(refused));
    }
    QVERIFY(n.kind == Kind::Finished);
}

// The source that fitted comes first
void TestCoreLib::analyzerKeyOrder()
{
    using osc::tagkeys::Source;
    osc::tagkeys::Keys more;
    for (int s = 0; s < 5; ++s) {
        more.classicA.push_back({{hex("112233445566"), Source::Read}});
        more.classicB.push_back({{hex("665544332211"), Source::Read}});
    }
    osc::Bytes trailer(16, '\0');
    trailer.replace(6, 4, osc::mfc::accessBytes({0, 0, 0, 3}) + "\x40");
    const osc::Bytes sector = osc::Bytes(48, '\0') + trailer;
    osc::Analyzer a = analyzer();
    a.start(more);
    a.reply(reply(R"({"status":"ok","uid":"3A1C6DAE","sak":"09","type":"MIFARE_MINI"})"));
    osc::Analyzer::Next n = a.passwords({});
    // Keys tried until the last one fits
    const auto tried = [&](const std::string &last, const osc::Bytes &answer) {
        std::vector<std::string> keys;
        const int block = osc::intAt(n.command, "block");
        while (n.kind == Kind::Send && osc::intAt(n.command, "block") == block) {
            keys.push_back(osc::stringAt(n.command, "key"));
            const bool fits = keys.back() == last;
            n = a.reply(fits ? dataReply(answer) : reply(R"({"status":"error","code":"auth_failed"})"));
            if (fits)
                break;
        }
        return keys;
    };
    const auto names = [](const std::vector<osc::tagkeys::Key> &keys, bool readFirst) {
        std::vector<std::string> out;
        for (const osc::tagkeys::Key &k : keys)
            out.insert(readFirst && k.source == Source::Read ? out.begin() : out.end(), osc::toHex(k.key));
        return out;
    };
    QCOMPARE(tried("112233445566", sector), names(a.keys().classicA[0], false));
    QCOMPARE(tried("665544332211", trailer), names(a.keys().classicB[0], false));
    QCOMPARE(tried({}, {}), names(a.keys().classicA[1], true));
    QCOMPARE(tried("112233445566", sector), list({"112233445566"}));
    QCOMPARE(tried({}, {}), names(a.keys().classicB[2], true));
}

void TestCoreLib::analyzerDump()
{
    std::vector<std::string> asked;
    osc::Analyzer a({hmac, corebridge::parseJsonObject, nullptr, [&asked](const std::string &uid) {
                         asked.push_back(uid);
                         osc::bambu::Dump d;
                         d.uid = uid;
                         d.data.assign(1024, '\x5A');
                         return d;
                     }});
    a.start({});
    a.reply(reply(R"({"status":"ok","uid":"3A1C6DAE","sak":"08","type":"MIFARE_1K"})"));
    QCOMPARE(asked, list({"3A1C6DAE"}));
    const auto &keys = a.keys().classicA[3];
    QVERIFY(std::any_of(keys.begin(), keys.end(), [](const osc::tagkeys::Key &k) {
        return k.source == osc::tagkeys::Source::Dump && k.key == osc::Bytes(6, '\x5A');
    }));
    // Bambu Lab tags are 1K
    a.start({});
    a.reply(reply(R"({"status":"ok","uid":"3A1C6DAE","sak":"09","type":"MIFARE_MINI"})"));
    QCOMPARE(asked.size(), size_t(1));
}

// Same as Qt, which stands for other programs
void TestCoreLib::exportBase64()
{
    using namespace osc::pwexport;
    for (int size = 0; size < 70; ++size) {
        QByteArray bytes(size, '\0');
        for (int i = 0; i < size; ++i)
            bytes[i] = char(i * 37 + size);
        const std::string text = toBase64(corebridge::toBytes(bytes));
        QCOMPARE(QByteArray::fromStdString(text), bytes.toBase64());
        osc::Bytes back = "x";
        QVERIFY(fromBase64(text, &back));
        QCOMPARE(corebridge::toQByteArray(back), bytes);
    }
    for (const char *wrong : {"A", "AA", "AAA", "A===", "====", "AA=A", "=AAA", "AAAA=", "AAAA====", "AA==AAAA", "AB==",
                              "AAB=", "A-AA", "AA A", "AAA\n"}) {
        osc::Bytes kept = "x";
        QVERIFY2(!fromBase64(wrong, &kept), wrong);
        QCOMPARE(kept, std::string("x"));
    }
}

void TestCoreLib::exportFile()
{
    using namespace osc::pwexport;
    File file{Device, osc::Bytes(16, 's'), osc::Bytes(24, 'n'), osc::Bytes(16, 'c')};
    osc::JsonObject json;
    QVERIFY(corebridge::parseJsonObject(fileText(file), &json));
    File back;
    QVERIFY(readFile(json, Device.memory, &back) == State::Ok);
    QCOMPARE(back.cost.passes, 5);
    QCOMPARE(back.cost.memory, 7u * 1024 * 1024);
    QCOMPARE(back.salt, file.salt);
    QCOMPARE(back.nonce, file.nonce);
    QCOMPARE(back.cipher, file.cipher);
    QVERIFY(readFile(json, Device.memory - 1, &back) == State::TooMuchMemory);
    const auto with = [&json](const char *key, osc::JsonValue value) {
        osc::JsonObject changed = json;
        osc::jsonInsert(&changed, key, std::move(value));
        File out;
        return readFile(changed, MaxMemory, &out);
    };
    QVERIFY(with("format", osc::jsonString("omnispool-ntag-passwords")) == State::Foreign);
    QVERIFY(with("version", osc::jsonNumber(2)) == State::Foreign);
    QVERIFY(with("version", osc::jsonString("1")) == State::Foreign);
    QVERIFY(with("kdf", osc::jsonString("scrypt")) == State::Foreign);
    QVERIFY(with("opslimit", osc::jsonNumber(MaxPasses)) == State::Ok);
    for (const long long passes : {-1, 0, MaxPasses + 1})
        QVERIFY(with("opslimit", osc::jsonNumber(passes)) == State::Damaged);
    QVERIFY(with("memlimit", osc::jsonNumber(8192)) == State::Ok);
    QVERIFY(with("memlimit", osc::jsonNumber(MaxMemory)) == State::Ok);
    for (const long long memory : {-1LL, 0LL, 8191LL, MaxMemory + 1LL, 1LL << 36})
        QVERIFY(with("memlimit", osc::jsonNumber(memory)) == State::Damaged);
    QVERIFY(with("salt", osc::jsonString(toBase64(osc::Bytes(15, 's')))) == State::Damaged);
    QVERIFY(with("nonce", osc::jsonString(toBase64(osc::Bytes(25, 'n')))) == State::Damaged);
    QVERIFY(with("ciphertext", osc::jsonString(toBase64(osc::Bytes(15, 'c')))) == State::Damaged);
    QVERIFY(with("ciphertext", osc::jsonString("!")) == State::Damaged);
    QVERIFY(with("salt", {}) == State::Damaged);
    QVERIFY(readFile({}, MaxMemory, &back) == State::Foreign);
}

void TestCoreLib::exportContent()
{
    using namespace osc::pwexport;
    const auto read = [](const std::string &text, Content *content) {
        const QJsonDocument doc = QJsonDocument::fromJson(QByteArray::fromStdString(text));
        return readContent(corebridge::Value(doc.object()), content);
    };
    Content content;
    content.passwords = {{"Shelf \"1\" ü\\", hex("11223344"), hex("AABB")}, {"New", hex("00000000"), hex("0000")}};
    content.linked = {{"04AA", "New"}, {"04BB", "Shelf \"1\" ü\\"}};
    content.pending = {{"04AA", "New"}, {"04CC", "New"}, {"04CC", "Shelf \"1\" ü\\"}};
    Content back;
    QVERIFY(read(contentText(content), &back) == State::Ok);
    QCOMPARE(back.passwords.size(), size_t(2));
    QCOMPARE(back.passwords[0].name, content.passwords[0].name);
    QCOMPARE(back.passwords[0].pwd, content.passwords[0].pwd);
    QCOMPARE(back.passwords[0].pack, content.passwords[0].pack);
    QCOMPARE(back.passwords[1].pwd, osc::Bytes(4, '\0'));
    QVERIFY(back.linked == content.linked);
    QVERIFY(back.pending == content.pending);
    // As every version before wrote it
    content.pending.clear();
    content.passwords.pop_back();
    content.linked = {{"04BB", "x"}};
    content.passwords[0].name = "x";
    QCOMPARE(contentText(content),
             std::string(R"({"format":"omnispool-ntag-passwords","passwords":[{"name":"x","pack":"AABB","pwd":"11223344"}],)"
                         R"("uids":{"04BB":"x"},"version":1})"));
    QVERIFY(read(contentText({}), &back) == State::Ok);
    QVERIFY(back.passwords.empty() && back.linked.empty() && back.pending.empty());
    QVERIFY(read("{}", &back) == State::Foreign);
    QVERIFY(read(R"({"format":"other","passwords":[]})", &back) == State::Foreign);
    const std::string start = R"({"format":"omnispool-ntag-passwords","passwords":)";
    for (const char *wrong : {"{}", "[1]", "[{}]", R"([{"name":" ","pwd":"11223344","pack":"AABB"}])",
                              R"([{"name":"x","pwd":"1122334","pack":"AABB"}])",
                              R"([{"name":"x","pwd":"1122334455","pack":"AABB"}])",
                              R"([{"name":"x","pwd":"11223344","pack":"AA"}])",
                              R"([{"name":"x","pwd":"11223344"}])", R"([{"name":1,"pwd":"11223344","pack":"AABB"}])"}) {
        QVERIFY2(read(start + wrong + '}', &back) == State::Damaged, wrong);
        QVERIFY(back.passwords.empty());
    }
    // Wrong links are left out
    QVERIFY(read(start + R"([{"name":" x ","pwd":"11223344","pack":"aabb"}],"uids":{"04AA":1,"04BB":" x"},)"
                         R"("pending":{"04AA":"x","04CC":[1,"x"]}})", &back) == State::Ok);
    QCOMPARE(back.passwords[0].name, std::string("x"));
    QVERIFY(back.linked == (Links{{"04BB", "x"}}));
    QVERIFY(back.pending == (Links{{"04CC", "x"}}));
    QVERIFY(read(start + R"([],"uids":[],"pending":3})", &back) == State::Ok);
}

void TestCoreLib::exportNames()
{
    using namespace osc::pwexport;
    QVERIFY(isDevicePassphrase("twelve chars"));
    QVERIFY(isDevicePassphrase("~ !\"#$%&'()*+"));
    QVERIFY(isDevicePassphrase(std::string(128, 'x')));
    QVERIFY(!isDevicePassphrase(std::string(129, 'x')));
    for (const char *wrong : {"", "eleven char", "zwölf Zeichen", "twelve chars\n", "twelve chars\x7F"})
        QVERIFY2(!isDevicePassphrase(wrong), wrong);
    QVERIFY(devicePassphraseText().render().find("12 to 128 characters") != std::string::npos);
    QVERIFY(isDeviceName("x"));
    QVERIFY(isDeviceName(std::string(62, 'x') + "ü"));
    for (const std::string &wrong : {std::string(), std::string(63, 'x') + "ü", std::string(" x"), std::string("x "),
                                     std::string("x\ty"), std::string("x\0y", 3), std::string("x\xFF")})
        QVERIFY2(!isDeviceName(wrong), wrong.c_str());
    QCOMPARE(uniqueName("a", {}), std::string("a"));
    QCOMPARE(uniqueName("a", {"b"}), std::string("a"));
    QCOMPARE(uniqueName("a", {"a", "a (2)"}), std::string("a (3)"));
    QCOMPARE(uniqueName("a", {"a"}), std::string("a (2)"));
    const std::string full = std::string(62, 'x') + "ü";
    QCOMPARE(uniqueName(full, {full}), full + " (2)");
    QCOMPARE(uniqueName(full, {full}, true), std::string(60, 'x') + " (2)");
}

void TestCoreLib::drawnPassword()
{
    int calls = 0;
    std::vector<osc::Bytes> draws = {hex("FFFFFFFF1234"), hex("010203040506")};
    const auto random = [&](std::size_t count) {
        ++calls;
        if (count != 6 || draws.empty())
            return osc::Bytes();
        const osc::Bytes next = draws.front();
        draws.erase(draws.begin());
        return next;
    };
    // The factory PWD is drawn again
    QCOMPARE(osc::tagkeys::drawPassword(random), hex("010203040506"));
    QCOMPARE(calls, 2);
    draws = {hex("FFFFFFFE0000")};
    QCOMPARE(osc::tagkeys::drawPassword(random), hex("FFFFFFFE0000"));
    // No or too few random bytes
    calls = 0;
    QVERIFY(osc::tagkeys::drawPassword(random).empty());
    QCOMPARE(calls, 1);
    draws = {hex("0102030405")};
    QVERIFY(osc::tagkeys::drawPassword(random).empty());
}

void TestCoreLib::exportTexts()
{
    using namespace osc::pwexport;
    QVERIFY(stateText(State::Ok).isEmpty());
    QCOMPARE(stateText(State::Foreign).render(), std::string("The file is not an OmniSpool password export."));
    QCOMPARE(stateText(State::Damaged).render(), std::string("The password export is damaged."));
    QCOMPARE(stateText(State::TooMuchMemory).render(), std::string("The password export is damaged."));
    QCOMPARE(wrongPassphraseText().render(), std::string("Wrong export password or damaged file."));
    // The translations are found by this context
    for (const osc::Text &text : {stateText(State::Foreign), stateText(State::Damaged), wrongPassphraseText()})
        QCOMPARE(std::string(text.context()), std::string("exportcrypto"));
}

void TestCoreLib::passwordRules()
{
    using namespace osc::tagkeys;
    osc::Bytes pwd, pack;
    QVERIFY(typedPassword("0102030405ab", &pwd, &pack));
    QCOMPARE(osc::toHex(pwd + pack), std::string("0102030405AB"));
    QVERIFY(typedPassword("A1B2C3D4", &pwd, &pack));
    QCOMPARE(osc::toHex(pwd + pack), std::string("A1B2C3D40000"));
    for (const char *bad : {"", "0102030", "010203040", "0102030405", "0102030405AB0", "0102030G", "01020304 ",
                            "01:02:03:04", "0x010203"})
        QVERIFY2(!typedPassword(bad, &pwd, &pack), bad);
    QVERIFY(digitsProblem("0102030405AB").isEmpty() && digitsProblem("01020304").isEmpty());
    QCOMPARE(digitsProblem("0102").render(),
             std::string("The password needs 12 hex digits; with 8 the last four count as 0000."));
    for (const char *factory : {"FFFFFFFF", "ffffffff0000", "FFFFFFFF1234"})
        QCOMPARE(digitsProblem(factory).render(),
                 std::string("Tags come with the password FFFFFFFF; it protects nothing. Choose other digits."));
    const std::vector<std::string> taken{"Box"};
    QVERIFY(nameProblem("Shelf", taken).isEmpty() && nameProblem("box", taken).isEmpty());
    for (const char *empty : {"", " ", "\t "})
        QCOMPARE(nameProblem(empty, taken).render(), std::string("Enter a name."));
    for (const char *used : {"Box", " Box "})
        QCOMPARE(nameProblem(used, taken).render(), std::string("This name is already used."));
    using namespace osc::pwexport;
    QVERIFY(deviceNameProblem("Box").isEmpty() && deviceNameProblem(std::string(MaxDeviceName, 'a')).isEmpty());
    const std::string longName(MaxDeviceName + 1, 'a');
    QCOMPARE(deviceNameProblem(longName).render(),
             "The display device cannot store the name \"" + longName
                 + "\": longer than 64 bytes or with control characters.");
    for (const std::string &bad : {std::string(), std::string("a\nb"), std::string(" a")})
        QVERIFY2(!deviceNameProblem(bad).isEmpty(), bad.c_str());
}

void TestCoreLib::factoryPwd()
{
    for (const char *yes : {"FFFFFFFF", "FFFFFFFF0000", "FFFFFFFF1234", "FFFFFFFFFFFF"})
        QVERIFY2(osc::tagkeys::isFactoryPwd(hex(yes)), yes);
    for (const char *no : {"FFFFFFFE", "00000000", "FFFFFF", ""})
        QVERIFY2(!osc::tagkeys::isFactoryPwd(hex(no)), no);
}

void TestCoreLib::mergeLists()
{
    using namespace osc::pwexport;
    const auto entry = [](const std::string &name, const char *digits) {
        const osc::Bytes b = hex(digits);
        return Password{name, b.substr(0, 4), b.substr(4)};
    };
    const char *same = "11223344AABB", *other = "00000001AABB";
    const auto line = [](const Merge &m) {
        std::string out;
        for (const Merge::Added &a : m.added)
            out += "+" + a.name + (a.renamed ? "* " : " ");
        for (const std::string &name : m.known)
            out += "=" + name + " ";
        for (const auto &[uid, name] : m.linked)
            out += uid + ":" + name + " ";
        for (const auto &[uid, name] : m.pending)
            out += uid + "?" + name + " ";
        return out;
    };
    const auto both = [&](const std::vector<Password> &saved, const std::vector<Password> &list, const char *expected) {
        for (const bool device : {false, true})
            QCOMPARE(line(merge({saved, {}, {}}, {list, {}, {}}, device)), std::string(expected));
    };
    both({entry("Shelf", same)}, {entry("Shelf", same)}, "=Shelf ");
    // Renamed by an earlier import, even without first
    both({entry("Shelf", other), entry("Shelf (2)", same)}, {entry("Shelf", same)}, "=Shelf (2) ");
    both({entry("Shelf (2)", same)}, {entry("Shelf", same)}, "=Shelf (2) ");
    both({entry("Shelf (12)", same)}, {entry("Shelf", same)}, "=Shelf (12) ");
    // Name taken: any name with these digits
    both({entry("Shelf", other), entry("Box", same)}, {entry("Shelf", same)}, "=Box ");
    both({entry("Shelf", other), entry("Box", same), entry("Shelf (3)", same)}, {entry("Shelf", same)}, "=Shelf (3) ");
    // Name free: unrelated names do not count
    for (const char *name : {"Box", "Shelf x", "Shelf (2) old", "Shelfboard (2)", "Shelf (x)", "Shelf ()", "Shelf(2)"})
        both({entry(name, same)}, {entry("Shelf", same)}, "+Shelf ");
    both({entry("Shelf", other)}, {entry("Shelf", same)}, "+Shelf (2)* ");
    // Lost digits: the name stays taken
    both({{"Shelf", {}, {}}}, {entry("Shelf", same)}, "+Shelf (2)* ");
    both({}, {entry("Shelf", same), entry("Shelf", other), entry("Shelf", same)}, "+Shelf +Shelf (2)* =Shelf ");
    both({}, {}, "");
    // Names a display cannot store
    const std::string full(64, 'x'), tooLong(65, 'x');
    const Content bad{{entry(tooLong, same), entry("a\tb", other)}, {{"04AABBCCDDEEFF", tooLong}}, {}};
    QCOMPARE(line(merge({}, bad, true)), std::string("+?* +? (2)* 04AABBCCDDEEFF:? "));
    QCOMPARE(line(merge({}, bad)), "+" + tooLong + " +a\tb 04AABBCCDDEEFF:" + tooLong + " ");
    QCOMPARE(line(merge({{entry("Box", same)}, {}, {}}, {{entry(tooLong, same)}, {}, {}}, true)), std::string("=Box "));
    QCOMPARE(line(merge({{entry(full, other)}, {}, {}}, {{entry(full, same)}, {}, {}}, true)),
             "+" + std::string(60, 'x') + " (2)* ");
    QCOMPARE(line(merge({{entry(std::string(60, 'x') + " (2)", same)}, {}, {}}, {{entry(full, same)}, {}, {}}, true)),
             "=" + std::string(60, 'x') + " (2) ");
    // Tags: new, the same, another one, stopped writes
    const std::string a = "04AABBCCDDEE01", b = "04AABBCCDDEE02", c = "04AABBCCDDEE03", d = "04AABBCCDDEE04";
    const Content saved{{entry("Shelf", same), entry("Box", other)}, {{a, "Shelf"}, {b, "Box"}}, {{c, "Box"}}};
    const Content list{{entry("Shelf", same), entry("New", "0102030405FF")},
                       {{"04aabbccddee01", "Shelf"}, {b, "Shelf"}, {c, "Shelf"}, {d, "New"}, {"04AABBCCDDEE05", "none"}},
                       {{a, "Shelf"}, {d, "Shelf"}, {d, "Shelf"}, {c, "none"}}};
    for (const bool device : {false, true})
        QCOMPARE(line(merge(saved, list, device)),
                 "+New =Shelf " + d + ":New " + b + "?Shelf " + c + "?Shelf " + d + "?Shelf ");
    // The PC keeps what it cannot judge
    const Content odd{{entry("Shelf", same)}, {{"04aa", "Shelf"}}, {{"04BB", "Shelf"}}};
    QCOMPARE(line(merge({}, odd)), std::string("+Shelf 04AA:Shelf 04BB?Shelf "));
    QCOMPARE(line(merge({}, odd, true)), std::string("+Shelf "));
}

void TestCoreLib::analyzerNtag()
{
    const char *select = R"({"status":"ok","uid":"04A1B2C3D4E5F6","sak":"00","type":"ULTRALIGHT_NTAG",)"
                         R"("getver":"0004040201000F03"})";
    const QByteArray zeros(288, '0');
    const auto read = [&zeros](int auth0, int access) {
        return reply((R"({"status":"ok","uid":"04A1B2C3D4E5F6","model":"NTAG213","pages":45,"cc":"E1101200",)"
                      R"("lock":"0000000000","auth0":)" + QByteArray::number(auth0) + R"(,"access":)"
                      + QByteArray::number(access) + R"(,"data":")" + zeros + R"("})").constData());
    };
    const char *refused = R"({"status":"error","code":"auth_failed"})";
    osc::Analyzer a = analyzer();
    a.start({});
    QVERIFY(a.reply(reply(select)).kind == Kind::Passwords);
    osc::Analyzer::Next n = a.passwords({hex("010203040506")});
    QCOMPARE(osc::compactJson(n.command), std::string(R"({"cmd":"ntagread","uid":"04A1B2C3D4E5F6"})"));
    QVERIFY(a.reply(read(0xFF, 0)).kind == Kind::Finished);
    QVERIFY(a.report().content == osc::taganalysis::Content::Empty);
    QVERIFY(a.report().ntagPassword.empty());
    QVERIFY(a.report().ntagRefused.empty());
    // Protected: the second password fits
    a.start({});
    a.reply(reply(select));
    a.passwords({hex("010203040506"), hex("AABBCCDDEEFF")});
    n = a.reply(read(4, 0));
    QCOMPARE(osc::stringAt(n.command, "pwd"), std::string("01020304"));
    QCOMPARE(n.step.render(), std::string("Read the NTAG memory with password 1 of 3"));
    n = a.reply(reply(refused));
    QCOMPARE(osc::stringAt(n.command, "pwd"), std::string("AABBCCDD"));
    QVERIFY(a.reply(read(4, 0)).kind == Kind::Finished);
    QCOMPARE(osc::toHex(a.report().ntagPassword), std::string("AABBCCDDEEFF"));
    QCOMPARE(a.report().ntagRefused, std::vector<osc::Bytes>{hex("010203040506")});
    // The tag goes while passwords are tried
    a.start({});
    a.reply(reply(select));
    a.passwords({hex("010203040506"), hex("AABBCCDDEEFF")});
    a.reply(read(4, 0));
    n = a.reply(reply(R"({"status":"error","code":"no_tag","message":"gone"})"));
    QVERIFY(n.kind == Kind::Failed);
    QCOMPARE(n.code, std::string("no_tag"));
    // One lost answer: again, with a short wait
    a.start({});
    a.reply(reply(select));
    a.passwords({hex("010203040506")});
    n = a.reply(read(4, 0));
    QCOMPARE(osc::intAt(n.command, "timeout", -1), -1);
    n = a.reply(error("tag_lost"));
    QCOMPARE(osc::stringAt(n.command, "pwd"), std::string("01020304"));
    QCOMPARE(osc::intAt(n.command, "timeout", -1), 5000);
    QCOMPARE(a.reply(error("tag_lost")).code, std::string("tag_lost"));
    // Password fits; the first answer counts
    for (const bool readable : {true, false}) {
        a.start({});
        a.reply(reply(select));
        a.passwords({hex("010203040506")});
        a.reply(readable ? read(4, 0) : reply(refused));
        QVERIFY(a.reply(read(4, 128)).kind == Kind::Finished);
        QCOMPARE(a.report().ntag.access, readable ? 0 : 128);
        QVERIFY(a.report().ntag.isValid());
    }
    // None fits: result only if it was readable
    for (const bool readable : {true, false}) {
        a.start({});
        a.reply(reply(select));
        a.passwords({hex("010203040506")});
        a.reply(readable ? read(4, 0) : reply(refused));
        n = a.reply(reply(refused));
        if (readable) { // the factory password comes last
            QCOMPARE(osc::stringAt(n.command, "pwd"), std::string("FFFFFFFF"));
            // Both once more: one login may have failed
            for (const char *pwd : {"01020304", "FFFFFFFF"}) {
                n = a.reply(reply(refused));
                QCOMPARE(osc::stringAt(n.command, "pwd"), std::string(pwd));
            }
            n = a.reply(reply(refused));
        } // else: limit unknown, only one
        QVERIFY(n.kind == (readable ? Kind::Finished : Kind::Failed));
        QCOMPARE(n.code, std::string(readable ? "" : "auth_failed"));
        QVERIFY(a.report().ntagPassword.empty());
        // Without the factory password
        QCOMPARE(a.report().ntagRefused, std::vector<osc::Bytes>{hex("010203040506")});
    }
    // A limit of attempts: only one
    a.start({});
    a.reply(reply(select));
    a.passwords({hex("010203040506"), hex("AABBCCDDEEFF")});
    n = a.reply(read(4, 3));
    QCOMPARE(n.step.render(), std::string("Read the NTAG memory with password 1 of 1"));
    QVERIFY(a.reply(reply(refused)).kind == Kind::Finished);
}

void TestCoreLib::analyzerType5()
{
    // 80 blocks of 4 bytes, 32 at once
    const char *select = R"({"status":"ok","uid":"E002500000000000","type":"ISO15693","dsfid":"00",)"
                         R"("sysinfo":"0F00000000005002E000004F0301"})";
    const char *refused = R"({"status":"error","code":"tag_error"})";
    const auto lines = [](const osc::Analyzer::Next &n) { return osc::stringAt(n.command, "data"); };
    osc::Analyzer a = analyzer();
    a.start({});
    osc::Analyzer::Next n = a.reply(reply(select));
    QCOMPARE(a.report().identity.system.blocks, 80);
    QCOMPARE(lines(n), std::string("23001F"));
    QCOMPARE(osc::intAt(n.command, "flags"), 0x40);
    QCOMPARE(n.total, 80);
    n = a.reply(dataReply(osc::Bytes(32 * 5, '\0')));
    QCOMPARE(lines(n), std::string("23201F"));
    QCOMPARE(n.done, 32);
    // Refused: one by one, one stays unread
    n = a.reply(reply(refused));
    for (int b = 32; b < 64; ++b) {
        QCOMPARE(lines(n), osc::toHex(osc::Bytes{'\x20', char(b)}));
        n = a.reply(b == 40 ? reply(refused) : dataReply(osc::Bytes("\x01\x02\x03\x04\x05", 5)));
    }
    QCOMPARE(lines(n), std::string("23400F"));
    n = a.reply(dataReply(osc::Bytes(16 * 5, '\0')));
    QVERIFY(n.kind == Kind::Finished);
    const osc::type5::Memory &m = a.report().type5;
    QCOMPARE(m.blocks.size(), size_t(80));
    QVERIFY(m.multiple && m.blocks[40].data.empty() && m.blocks[40].locked == -1);
    QCOMPARE(m.blocks[41].locked, 1);
    QCOMPARE(osc::toHex(m.blocks[41].data), std::string("02030405"));

    // Size unknown: reads until a block fails
    a.start({});
    n = a.reply(reply(R"({"status":"ok","uid":"E002500000000000","type":"ISO15693","dsfid":"00"})"));
    QCOMPARE(lines(n), std::string("3B0F"));
    QCOMPARE(osc::intAt(n.command, "flags"), 0);
    n = a.reply(reply(refused));
    QCOMPARE(lines(n), std::string("2000"));
    QCOMPARE(osc::intAt(n.command, "flags"), 0);
    n = a.reply(dataReply(osc::Bytes(4, '\0')));
    // No lock status from this tag
    QCOMPARE(osc::intAt(n.command, "flags"), 0x40);
    n = a.reply(reply(refused));
    QCOMPARE(osc::intAt(n.command, "flags"), 0);
    for (int b = 0; b < 3; ++b) {
        QCOMPARE(lines(n), osc::toHex(osc::Bytes{'\x20', char(b)}));
        n = a.reply(dataReply(osc::Bytes(4, char(b))));
    }
    n = a.reply(reply(refused));
    QVERIFY(n.kind == Kind::Finished);
    QCOMPARE(a.report().type5.blocks.size(), size_t(3));
    QCOMPARE(n.total, 0);
    // Not even block 0: a report without memory
    a.start({});
    a.reply(reply(R"({"status":"ok","uid":"E002500000000000","type":"ISO15693","dsfid":"00"})"));
    a.reply(reply(refused));
    QVERIFY(a.reply(reply(refused)).kind == Kind::Finished);
    QVERIFY(!a.report().type5.isRead());
    // Any other error ends it
    const char *lost = R"({"status":"error","code":"tag_lost"})";
    for (const char *second : {lost, R"({"status":"error","code":"no_tag"})"}) {
        a.start({});
        a.reply(reply(select));
        n = a.reply(reply(lost));
        QCOMPARE(lines(n), std::string("23001F")); // once more
        QCOMPARE(osc::intAt(n.command, "flags"), 0x40);
        QCOMPARE(osc::intAt(n.command, "timeout"), 5000);
        n = a.reply(reply(second));
        QVERIFY(n.kind == Kind::Failed);
        QCOMPARE(n.code, std::string("tag_lost"));
        QCOMPARE(n.error.render(), std::string("The tag was lost during the command."));
    }
    // A silent reader ends it at once
    a.start({});
    a.reply(reply(select));
    n = a.noAnswer();
    QVERIFY(n.kind == Kind::Failed);
    QCOMPARE(n.code, std::string("no_answer"));
    QCOMPARE(n.error.render(), std::string("The reader did not answer."));
    // The next run knows nothing of it
    a.start({});
    a.reply(reply(select));
    QCOMPARE(a.notSent().code, std::string("busy"));
}

void TestCoreLib::analyzerType5Limits()
{
    const char *select = R"({"status":"ok","uid":"E002500000000000","type":"ISO15693","dsfid":"00",)"
                         R"("sysinfo":"0F00000000005002E000004F0301"})";
    const char *refused = R"({"status":"error","code":"tag_error"})";
    const auto line = [](const osc::Analyzer::Next &n) { return osc::stringAt(n.command, "data"); };
    const auto flags = [](const osc::Analyzer::Next &n) { return osc::intAt(n.command, "flags"); };
    const osc::Bytes one = "\x01\x02\x03\x04\x05";
    osc::Analyzer a = analyzer();
    // One protected block, then none
    a.start({});
    osc::Analyzer::Next n = a.reply(reply(select));
    n = a.reply(reply(refused));
    for (int b = 0; b < 32; ++b)
        n = a.reply(b == 9 ? reply(refused) : dataReply(one));
    QCOMPARE(line(n), std::string("23201F"));
    n = a.reply(reply(refused));
    for (int b = 32; b < 80; ++b) {
        QCOMPARE(line(n), osc::toHex(osc::Bytes{'\x20', char(b)}));
        n = a.reply(dataReply(one));
    }
    QVERIFY(n.kind == Kind::Finished);
    QVERIFY(!a.report().type5.multiple);
    // The next tag starts afresh
    a.start({});
    n = a.reply(reply(select));
    QCOMPARE(line(n), std::string("23001F"));
    // Block 0 fails either way: status again
    a.reply(reply(refused));
    n = a.reply(reply(refused));
    QCOMPARE(line(n) + ' ' + std::to_string(flags(n)), std::string("2000 0"));
    n = a.reply(reply(refused));
    QCOMPARE(line(n) + ' ' + std::to_string(flags(n)), std::string("2001 64"));
    // Works without status: stays so, this tag only
    a.reply(reply(refused));
    n = a.reply(dataReply(osc::Bytes(4, '\x01')));
    QCOMPARE(line(n) + ' ' + std::to_string(flags(n)), std::string("2002 0"));
    n = a.reply(reply(refused));
    QCOMPARE(line(n) + ' ' + std::to_string(flags(n)), std::string("2003 0"));
    a.start({});
    n = a.reply(reply(select));
    QCOMPARE(flags(n), 0x40);
    a.reply(reply(refused));
    a.reply(reply(refused));
    n = a.reply(reply(refused));
    QCOMPARE(line(n) + ' ' + std::to_string(flags(n)), std::string("2001 64"));

    // 256 blocks: still the short commands
    a.start({});
    n = a.reply(reply(R"({"status":"ok","uid":"E002500000000000","type":"ISO15693","dsfid":"00",)"
                      R"("sysinfo":"0F00000000005002E00000FF0301"})"));
    QCOMPARE(n.total, 256);
    QCOMPARE(line(n), std::string("23001F"));
    // 300 blocks of 8 bytes: extended commands
    const char *unsized = R"({"status":"ok","uid":"E002500000000000","type":"ISO15693","dsfid":"00"})";
    a.start({});
    a.reply(reply(unsized));
    n = a.reply(dataReply(hex("0F00000000005002E000002B010701")));
    QCOMPARE(a.report().type5.blockSize, 8);
    QCOMPARE(line(n), std::string("3300001000"));
    QCOMPARE(n.total, 300);
    // Size never told: 256 blocks at most
    a.start({});
    a.reply(reply(unsized));
    a.reply(reply(refused));
    n = a.reply(dataReply(osc::Bytes(4, '\0')));
    int blocks = 0;
    for (; n.kind == Kind::Send && blocks < 600; ++blocks)
        n = a.reply(dataReply(one));
    QCOMPARE(blocks, 256);
    QCOMPARE(a.report().type5.blocks.size(), size_t(256));
}

void TestCoreLib::analyzerSlix2()
{
    const char *silent = R"({"status":"error","code":"write_failed"})";
    const osc::Bytes signature(32, '\x5A');
    osc::Analyzer a = analyzer();
    // answers: to READ SIGNATURE; read: one came
    const auto run = [&](std::vector<osc::Reply> answers, bool read, const osc::Bytes &sig) {
        a.start({});
        osc::Analyzer::Next n = a.reply(reply(R"({"status":"ok","uid":"E0040108662F6FBC","type":"ISO15693","dsfid":"00",)"
                                              R"("sysinfo":"0FBC6F2F66080104E00000030301"})"));
        n = a.reply(dataReply(osc::Bytes(4 * 5, '\0')));
        QCOMPARE(osc::stringAt(n.command, "data"), std::string("AB04"));
        QCOMPARE(n.quiet, osc::tagErrors());
        // Silent: asked three times, then unknown
        for (int i = 0; i < 3; ++i) {
            QCOMPARE(osc::stringAt(n.command, "data"), std::string("AB04"));
            n = a.reply(reply(silent));
        }
        QVERIFY(!a.report().type5.nxp.valid);
        for (const osc::Reply &r : answers) {
            QVERIFY(n.kind == Kind::Send);
            QCOMPARE(osc::stringAt(n.command, "data"), std::string("BD04"));
            n = a.reply(r);
        }
        QVERIFY(n.kind == Kind::Finished);
        QCOMPARE(a.report().identity.sigRead, read);
        QCOMPARE(a.report().identity.sig, sig);
    };
    run({dataReply(signature)}, true, signature);
    run({reply(silent), reply(silent), dataReply(signature)}, true, signature);
    run({reply(silent), reply(silent), reply(silent)}, true, {});
    run({reply(R"({"status":"error","code":"tag_error"})")}, true, {});
    run({reply(R"({"status":"error","code":"odd"})")}, false, {});
    // A line end after it: no UID
    a.start({});
    const osc::Analyzer::Next odd = a.reply(reply(R"({"status":"ok","uid":"E0040108662F6FBC\n","type":"ISO15693","dsfid":"00",)"
                  R"("sysinfo":"0FBC6F2F66080104E00000030301"})"));
    QVERIFY(odd.kind == Kind::Finished);
    QVERIFY(a.report().family == osc::taganalysis::Family::Other);
    // Tag gone at an NXP command
    for (const bool first : {true, false}) {
        a.start({});
        a.reply(reply(R"({"status":"ok","uid":"E0040108662F6FBC","type":"ISO15693","dsfid":"00",)"
                      R"("sysinfo":"0FBC6F2F66080104E00000030301"})"));
        a.reply(dataReply(osc::Bytes(4 * 5, '\0')));
        for (int i = 0; !first && i < 3; ++i)
            a.reply(reply(silent));
        const osc::Analyzer::Next n = a.reply(reply(R"({"status":"error","code":"no_tag"})"));
        QVERIFY(n.kind == Kind::Failed);
        QCOMPARE(n.code, std::string("no_tag"));
    }
}

void TestCoreLib::analyzerOther()
{
    const char *refused = R"({"status":"error","code":"auth_failed"})";
    osc::Analyzer a = analyzer();
    // 4-byte UID: perhaps Classic with wrong SAK
    const char *select = R"({"status":"ok","uid":"11223344","sak":"20","type":"ISO14443_4"})";
    a.start({});
    osc::Analyzer::Next n = a.reply(reply(select));
    std::vector<std::string> keys;
    while (n.kind == Kind::Send) {
        QVERIFY(osc::compactJson(n.command).find(R"("anytype":true)") != std::string::npos);
        keys.push_back(osc::stringAt(n.command, "key") + (osc::compactJson(n.command).find("keyb") == std::string::npos ? "A" : "B"));
        n = a.reply(reply(refused));
    }
    QCOMPARE(keys, list({"FFFFFFFFFFFFA", "FFFFFFFFFFFFA", "A0A1A2A3A4A5A", "A0A1A2A3A4A5A", "FFFFFFFFFFFFB", "FFFFFFFFFFFFB"}));
    QVERIFY(n.kind == Kind::Finished && !a.report().wrongType());
    // One failed login is no wrong key
    a.start({});
    a.reply(reply(select));
    a.reply(reply(refused));
    a.reply(dataReply(osc::Bytes(16, '\x07')));
    QVERIFY(a.report().wrongType());
    QCOMPARE(osc::toHex(a.report().wrongTypeKey), std::string("FFFFFFFFFFFF"));
    a.start({});
    a.reply(reply(select));
    a.reply(reply(refused));
    a.reply(reply(refused));
    n = a.reply(dataReply(osc::Bytes(16, '\x07')));
    // Which key writes block 0?
    const char *yes = R"({"status":"ok","writable":true})";
    const char *no = R"({"status":"ok","writable":false})";
    const char *lost = R"({"status":"error","code":"tag_lost"})";
    struct { const char *keyA, *keyB; int writable; } const probes[] = {
        {yes, nullptr, 1}, {no, yes, 1}, {refused, yes, 1}, {no, no, 0}, {no, refused, 0}, {refused, refused, -1}, {lost, lost, -1}};
    const auto answered = [&](const char *answer) {
        const std::string command = osc::compactJson(n.command);
        n = a.reply(reply(answer));
        if (answer != refused)
            return true;
        const bool again = osc::compactJson(n.command) == command;
        n = a.reply(reply(answer));
        return again;
    };
    for (const auto &probe : probes) {
        QCOMPARE(osc::compactJson(n.command), std::string(R"({"anytype":true,"block":0,"cmd":"mfcwprobe","key":"A0A1A2A3A4A5","uid":"11223344"})"));
        QVERIFY(answered(probe.keyA));
        if (probe.keyB) {
            QCOMPARE(osc::compactJson(n.command),
                     std::string(R"({"anytype":true,"block":0,"cmd":"mfcwprobe","key":"FFFFFFFFFFFF","keyb":true,"uid":"11223344"})"));
            QVERIFY(answered(probe.keyB));
        }
        QVERIFY(n.kind == Kind::Finished && a.report().wrongType());
        QCOMPARE(a.report().block0Writable, probe.writable);
        QCOMPARE(osc::toHex(a.report().wrongTypeKey), std::string("A0A1A2A3A4A5"));
        QCOMPARE(a.report().wrongTypeKeyB, probe.keyB != nullptr);
        a.start({});
        a.reply(reply(select));
        a.reply(reply(refused));
        a.reply(reply(refused));
        n = a.reply(dataReply(osc::Bytes(16, '\x07')));
    }
    // The login of the write probe fails once
    const std::string probe = osc::compactJson(n.command);
    QCOMPARE(osc::compactJson(a.reply(reply(refused)).command), probe);
    QVERIFY(a.reply(reply(yes)).kind == Kind::Finished);
    QCOMPARE(a.report().block0Writable, 1);
    QVERIFY(!a.report().wrongTypeKeyB);
    a.start({});
    a.reply(reply(select));
    for (int i = 0; i < 4; ++i) // two keys A
        a.reply(reply(refused));
    a.reply(dataReply(osc::Bytes(16, '\x07')));
    QVERIFY(a.report().wrongType() && a.report().wrongTypeKeyB);
    // Other errors end the probe, not the analysis
    a.start({});
    a.reply(reply(select));
    QVERIFY(a.reply(reply(R"({"status":"error","code":"tag_lost"})")).kind == Kind::Finished);
    // 7-byte UID: nothing to probe
    a.start({});
    n = a.reply(reply(R"({"status":"ok","uid":"04112233445566","sak":"20","type":"ISO14443_4"})"));
    QVERIFY(n.kind == Kind::Finished);
    QVERIFY(a.report().family == osc::taganalysis::Family::Other);
}

// One lost answer does not hide an NTAG
void TestCoreLib::analyzerLostVersion()
{
    using osc::taganalysis::Family;
    const char *lost = R"({"status":"ok","uid":"04A1B2C3D4E5F6","sak":"00","type":"ULTRALIGHT_NTAG","getver":""})";
    const char *known = R"({"status":"ok","uid":"04A1B2C3D4E5F6","sak":"00","type":"ULTRALIGHT_NTAG","getver":"0004040201001103"})";
    const char *wrong = R"({"status":"error","code":"wrong_tag"})";
    const char *memory = R"({"status":"ok","uid":"04A1B2C3D4E5F6","model":"NTAG215","pages":135,"cc":"E1103E00","lock":"0000000000","auth0":255,"access":0,"first":4,"count":126,"data":""})";
    osc::Analyzer a = analyzer();
    a.start({});
    a.reply(reply(lost));
    // Another tag in between is refused
    for (const char *other : {R"({"status":"ok","uid":"04A1B2C3D4E5F7","sak":"00","type":"ULTRALIGHT_NTAG","getver":"0004040201001103"})",
                              R"({"status":"ok","uid":"3A1C6DAE","sak":"08","type":"MIFARE_1K"})"}) {
        const osc::Analyzer::Next swapped = a.reply(reply(other));
        QVERIFY(swapped.kind == Kind::Failed);
        QCOMPARE(swapped.code, std::string("tag_mismatch"));
        a.start({});
        a.reply(reply(lost));
    }
    QVERIFY(a.reply(reply(known)).kind == Kind::Passwords);
    QVERIFY(a.report().family == Family::Ntag);
    // Also while its memory is read
    osc::Analyzer::Next n = a.passwords({hex("010203040506")});
    const std::string read = osc::compactJson(n.command);
    // Asked again without an error in the log
    QVERIFY(std::find(n.quiet.begin(), n.quiet.end(), "wrong_tag") != n.quiet.end());
    n = a.reply(reply(wrong));
    QCOMPARE(osc::compactJson(n.command), read);
    n = a.reply(reply(memory));
    QVERIFY(n.kind == Kind::Finished);
    QCOMPARE(a.report().ntag.type, std::string("NTAG215"));
    QVERIFY(a.report().ntagRefused.empty());
    // Three in a row end it
    a.start({});
    a.reply(reply(known));
    n = a.passwords({});
    int sent = 0;
    while (n.kind == Kind::Send && sent < 20) {
        n = a.reply(reply(wrong));
        ++sent;
    }
    QVERIFY(n.kind == Kind::Failed);
    QCOMPARE(n.code, std::string("wrong_tag"));
    QCOMPARE(sent, 3);
    // Other tags are selected once
    a.start({});
    QVERIFY(a.reply(reply(R"({"status":"ok","uid":"04112233445566","sak":"20","type":"ISO14443_4"})")).kind == Kind::Finished);
}

void TestCoreLib::analyzerType2()
{
    // Type 2 without GET_VERSION: pages through raw frames
    const char *select = R"({"status":"ok","uid":"04B1C2D3E4F506","sak":"00","type":"ULTRALIGHT_NTAG","getver":""})";
    const auto crc = [](const osc::Bytes &data) {
        std::uint16_t c = 0x6363;
        for (const char ch : data) {
            std::uint8_t b = std::uint8_t(std::uint8_t(ch) ^ c);
            b = std::uint8_t(b ^ (b << 4));
            c = std::uint16_t((c >> 8) ^ (b << 8) ^ (b << 3) ^ (b >> 4));
        }
        return osc::Bytes{char(c), char(c >> 8)};
    };
    // ISO/IEC 14443-3 annex B: 0000 gives A01E
    QCOMPARE(osc::toHex(crc(osc::Bytes(2, '\0'))), std::string("A01E"));
    const osc::Bytes memory = hex("04B1C2FFD3E4F50600480000E1101200") + tigerResin() + osc::Bytes(20, '\0');
    const auto frame = [&](size_t page, const char *uid = "04B1C2D3E4F506") {
        const osc::Bytes data = memory.substr(page * 4, 16);
        return reply((R"({"status":"ok","uid":")" + std::string(uid) + R"(","data":")" + osc::toHex(data + crc(data))
                      + R"("})").c_str());
    };
    osc::Analyzer a = analyzer();
    // Its GET_VERSION answer may be lost: three tries
    const auto begin = [&] {
        a.start({});
        for (int i = 0; i < 2; ++i) {
            const osc::Analyzer::Next again = a.reply(reply(select));
            if (osc::compactJson(again.command) != R"({"cmd":"select"})")
                QTest::qFail("not selected again", __FILE__, __LINE__);
        }
        return a.reply(reply(select));
    };
    osc::Analyzer::Next n = begin();
    std::vector<std::string> sent;
    while (n.kind == Kind::Send && sent.size() < 30) {
        sent.push_back(osc::compactJson(n.command));
        n = a.reply(frame(4 * (sent.size() - 1)));
    }
    QVERIFY(n.kind == Kind::Finished);
    QCOMPARE(sent.size(), size_t(10)); // pages 0 to 39
    QCOMPARE(sent[0], std::string(R"({"cmd":"raw","crc":true,"data":"3000","wupa":true})"));
    QCOMPARE(sent[9], std::string(R"({"cmd":"raw","crc":true,"data":"3024","wupa":true})"));
    QVERIFY(a.report().family == osc::taganalysis::Family::Other); // so never writable
    QVERIFY(a.report().content == osc::taganalysis::Content::TigerTag);
    QCOMPARE(a.report().tiger.message, std::string("Castable 500ml"));
    // Garbled answers repeat; three in a row end
    const char *garbled = R"({"status":"ok","uid":"04B1C2D3E4F506","data":"00112233445566778899AABBCCDDEEFF0000"})";
    const char *silent = R"({"status":"ok","uid":"04B1C2D3E4F506","data":""})";
    begin();
    a.reply(reply(garbled));
    n = a.reply(reply(silent));
    QCOMPARE(osc::stringAt(n.command, "data"), std::string("3000"));
    n = a.reply(frame(0));
    QCOMPARE(osc::stringAt(n.command, "data"), std::string("3004"));
    a.reply(reply(garbled));
    a.reply(reply(garbled));
    n = a.reply(reply(garbled));
    QVERIFY(n.kind == Kind::Finished);
    QCOMPARE(a.report().type2.size(), size_t(16));
    QVERIFY(a.report().content == osc::taganalysis::Content::Unknown);
    // NAK: end of a small memory
    begin();
    a.reply(frame(0));
    n = a.reply(reply(R"({"status":"ok","uid":"04B1C2D3E4F506","data":"00","bits":4})"));
    QVERIFY(n.kind == Kind::Finished);
    // Another tag, or the tag is gone
    begin();
    n = a.reply(frame(0, "04B1C2D3E4F507"));
    QVERIFY(n.kind == Kind::Failed);
    QCOMPARE(n.code, std::string("tag_mismatch"));
    begin();
    n = a.reply(reply(R"({"status":"error","code":"no_tag"})"));
    QVERIFY(n.kind == Kind::Failed);
    QCOMPARE(n.code, std::string("no_tag"));
    // Reader without raw frames: chip only
    begin();
    n = a.reply(reply(R"({"status":"error","code":"not_supported"})"));
    QVERIFY(n.kind == Kind::Finished);
    QVERIFY(a.report().type2.empty());
    // No NDEF container: one read is enough
    const osc::Bytes plain = hex("04B1C2FFD3E4F5060048000000000000");
    begin();
    n = a.reply(reply((R"({"status":"ok","uid":"04B1C2D3E4F506","data":")" + osc::toHex(plain + crc(plain))
                       + R"("})").c_str()));
    QVERIFY(n.kind == Kind::Finished);
}

void TestCoreLib::analyzerFails_data()
{
    QTest::addColumn<QByteArray>("answer");
    QTest::addColumn<QByteArray>("code");
    QTest::addColumn<QByteArray>("text");
    QTest::newRow("lost") << R"({"status":"error","code":"tag_lost","message":"x"})"_ba << "tag_lost"_ba << QByteArray();
    QTest::newRow("no code") << R"({"status":"error","message":"Said %1"})"_ba << "failed"_ba << "Said %1"_ba;
    QTest::newRow("short data") << R"({"status":"ok","data":"0011"})"_ba << "failed"_ba << QByteArray();
    QTest::newRow("no data") << R"({"status":"ok"})"_ba << "failed"_ba << QByteArray();
}

void TestCoreLib::analyzerFails()
{
    QFETCH(QByteArray, answer);
    QFETCH(QByteArray, code);
    QFETCH(QByteArray, text);
    osc::Analyzer a = analyzer();
    a.start({});
    a.reply(reply(R"({"status":"ok","uid":"3A1C6DAE","sak":"08","type":"MIFARE_1K"})"));
    a.passwords({});
    const osc::Analyzer::Next n = a.reply(reply(answer.constData()));
    QVERIFY(n.kind == Kind::Failed);
    QCOMPARE(n.code, code.toStdString());
    if (!text.isEmpty())
        QCOMPARE(n.error.render(), text.toStdString());
    // Tag gone at access bits or key B
    osc::Bytes sector(64, '\0');
    sector.replace(54, 4, osc::mfc::accessBytes({0, 0, 0, 3}) + "\x69");
    for (const bool keyB : {false, true}) {
        for (const char *gone : {"tag_lost", "no_tag", "tag_mismatch"}) {
            a.start({});
            a.reply(reply(R"({"status":"ok","uid":"3A1C6DAE","sak":"08","type":"MIFARE_1K"})"));
            a.passwords({});
            const char *failed = R"({"status":"error","code":"read_failed"})";
            if (!keyB)
                QCOMPARE(osc::intAt(a.reply(reply(failed)).command, "block"), 0); // once more
            const osc::Analyzer::Next at = a.reply(keyB ? dataReply(sector) : reply(failed));
            QCOMPARE(osc::intAt(at.command, "block"), 3);
            QCOMPARE(osc::compactJson(at.command).find("keyb") != std::string::npos, keyB);
            const QByteArray lost = QByteArray(R"({"status":"error","code":"%1"})").replace("%1", gone);
            const osc::Analyzer::Next end = a.reply(reply(lost.constData()));
            QVERIFY(end.kind == Kind::Failed);
            QCOMPARE(end.code, std::string(gone));
        }
    }
    // Nothing is running any more: refused, no crash
    QVERIFY(a.reply(dataReply(osc::Bytes(64, '\0'))).kind == Kind::Failed);
    QVERIFY(a.passwords({}).kind == Kind::Failed);
    a.start({});
    QVERIFY(a.reply(reply(R"({"status":"ok","uid":"04112233445566","sak":"20"})")).kind == Kind::Finished);
    QVERIFY(a.reply(reply(R"({"status":"ok","uid":"04112233445566","sak":"20"})")).kind == Kind::Failed);
    // The reader itself
    a.start({});
    QCOMPARE(a.notSent().code, std::string("busy"));
    a.start({});
    const osc::Analyzer::Next silent = a.noAnswer();
    QVERIFY(silent.kind == Kind::Failed);
    QCOMPARE(silent.error.render(), std::string("The reader did not answer."));
    // The next run starts afresh
    QVERIFY(a.start({}).kind == Kind::Send);
    QVERIFY(a.report().sectors.empty() && a.keys().classicA.empty());
}

void TestCoreLib::gateDecides()
{
    osc::taganalysis::Report r;
    r.family = osc::taganalysis::Family::Ntag;
    r.identity.uid = "04A1B2C3D4E5F6";
    r.identity.type = "ULTRALIGHT_NTAG";
    r.identity.getver = hex("0004040201000F03");
    osc::gate::Verdict v = osc::gate::decide("OpenSpool", r, {});
    QVERIFY(v.cleared && v.code.empty() && v.warning.isEmpty());
    QVERIFY(v.message.isEmpty()); // nothing to tell
    // Signature read but none there: perhaps no original
    r.identity.sigRead = true;
    v = osc::gate::decide("OpenSpool", r, {});
    QVERIFY(v.cleared && !v.warning.isEmpty());
    // Reasons go in as they are
    const auto text = [](const char *s) { return osc::Text("", "%1").arg(s); };
    v = osc::gate::decide("Mode %2", r, {text("Because %1."), text("Second.")});
    QVERIFY(!v.cleared && v.warning.isEmpty());
    QCOMPARE(v.code, std::string("refused"));
    QCOMPARE(v.message.render(), std::string("Mode %2: nothing written. Because %1. Second."));
    QVERIFY(!v.reset.possible());
    // A tag to reset comes with a plan
    r.ntag.uid = r.identity.uid;
    r.ntag.type = "NTAG213";
    r.ntag.pages = 45;
    r.ntag.cc = hex("E1101200");
    r.ntag.lock = osc::Bytes(5, '\0');
    r.ntag.data = osc::Bytes(144, '\x01');
    v = osc::gate::decide("OpenSpool", r, {text("No.")});
    QVERIFY(!v.cleared && v.reset.possible());
    v = osc::gate::failed("OpenSpool", "No tag.", "no_tag");
    QVERIFY(!v.cleared && !v.reset.possible());
    QCOMPARE(v.code, std::string("no_tag"));
    QCOMPARE(v.message.render(), std::string("OpenSpool: nothing written. No tag."));
    // An empty reason also refuses
    QVERIFY(!osc::gate::decide("OpenSpool", r, {osc::Text()}).cleared);
    QVERIFY(osc::gate::isCheckedTag(r.identity, "04A1B2C3D4E5F6"));
    QVERIFY(!osc::gate::isCheckedTag(r.identity, "04A1B2C3D4E5F7"));
    QVERIFY(!osc::gate::isCheckedTag({}, ""));
}

void TestCoreLib::sequenceRuns()
{
    const osc::JsonObject ping{{"cmd", osc::jsonString("ping")}};
    const std::vector<osc::Step> steps{{ping, "0A", 250, osc::Text("", "First"), {}},
                                       {ping, {}, 0, osc::Text(), {"04ab", "04CD"}}};
    osc::Sequence s;
    QCOMPARE(s.step(), -1);
    osc::JobNext n = s.start(steps);
    QCOMPARE(line(n), std::string("ping"));
    QCOMPARE(n.timeoutMs, 250);
    QCOMPARE(n.step.render(), std::string("First"));
    QCOMPARE(std::make_pair(n.done, n.total), std::make_pair(0, 2));
    QCOMPARE(s.step(), 0);
    n = s.reply(reply(R"({"status":"ok","data":"0a"})"));
    QCOMPARE(line(n), std::string("ping"));
    QCOMPARE(n.timeoutMs, 0);
    QVERIFY(n.step.isEmpty() && n.quiet == list({"read_failed", "write_failed", "auth_failed", "tag_lost", "verify_failed", "no_tag"}));
    QCOMPARE(std::make_pair(n.done, n.total), std::make_pair(1, 2));
    QCOMPARE(s.step(), 1);
    n = s.reply(reply(R"({"status":"ok","uid":"04cd","data":"FF"})"));
    QVERIFY(n.kind == JobKind::Finished);
    QCOMPARE(std::make_pair(n.done, n.total), std::make_pair(2, 2));
    QCOMPARE(s.step(), -1);
    QCOMPARE(s.failedStep(), -1);
    // Nothing is out: never a success
    QVERIFY(s.reply(reply(R"({"status":"ok"})")).kind == JobKind::Failed);
}

void TestCoreLib::sequenceStops()
{
    const osc::JsonObject ping{{"cmd", osc::jsonString("ping")}};
    const std::vector<osc::Step> steps{{ping, {}, 0, {}, {"04AB"}}, {ping, "0A", 0, {}, {"04AB"}}};
    osc::Sequence s;
    const auto second = [&] {
        s.start(steps);
        return s.reply(reply(R"({"status":"ok","uid":"04AB"})")).kind == JobKind::Send;
    };
    QCOMPARE(line(s.start({})), std::string("failed: The reader did not accept the command."));
    s.start(steps);
    osc::JobNext n = s.reply(reply(R"({"status":"ok","uid":"04CD"})"));
    QCOMPARE(line(n), std::string("failed: Tag 04CD is on the reader instead of tag 04AB; nothing written."));
    QCOMPARE(n.code, std::string("tag_mismatch"));
    QCOMPARE(n.total, 0);
    QCOMPARE(s.failedStep(), 0);
    QCOMPARE(s.step(), -1);
    QVERIFY(second());
    n = s.reply(reply(R"({"status":"ok","data":"0A"})")); // no UID
    QCOMPARE(line(n), std::string("failed: Tag  is on the reader instead of tag 04AB; stopped."));
    QCOMPARE(s.failedStep(), 1);
    QVERIFY(second());
    n = s.reply(reply(R"({"status":"ok","uid":"04AB","data":"0b"})"));
    QCOMPARE(line(n), std::string("failed: The tag gave an unexpected answer."));
    QVERIFY(n.code.empty());
    QVERIFY(second());
    n = s.reply(reply(R"({"status":"ok","uid":"04AB"})"));
    QCOMPARE(line(n), std::string("failed: The tag gave an unexpected answer."));
    // Neither ok nor error
    QVERIFY(second());
    QCOMPARE(line(s.reply(reply(R"({"uid":"04AB","data":"0A"})"))), std::string("failed: "));
    // mfcwrite again from the failed sector on
    const std::string two = std::string(96, '1') + TransportTrailer;
    const osc::JsonObject sectors{{"cmd", osc::jsonString("mfcwrite")}, {"block", osc::jsonNumber(4)},
                                  {"key", osc::jsonString("FFFFFFFFFFFF")}, {"data", osc::jsonString(two + two)}};
    const auto failsAt = [](const char *code, int block) {
        return reply((R"({"status":"error","code":")" + QByteArray(code) + R"(","block":)" + QByteArray::number(block) + "}").constData());
    };
    for (const char *code : {"no_tag", "tag_mismatch", "busy", "write_failed"}) {
        s.start({{sectors, {}, 0, {}, {}}});
        n = s.reply(failsAt("write_failed", 9));
        QCOMPARE(line(n), "mfcwrite 8 FFFFFFFFFFFF " + two);
        QVERIFY(s.isChecking());
        n = s.reply(failsAt(code, 9));
        QVERIFY(n.kind == JobKind::Failed);
        QCOMPARE(n.code, std::string("write_failed"));
        QCOMPARE(s.failedStep(), 0);
        QVERIFY(!s.isChecking());
    }
    // A failed login: once more, per sector
    s.start({{sectors, {}, 0, {}, {}}});
    QCOMPARE(line(s.reply(failsAt("auth_failed", 4))), "mfcwrite 4 FFFFFFFFFFFF " + two + two);
    QCOMPARE(line(s.reply(failsAt("auth_failed", 8))), "mfcwrite 8 FFFFFFFFFFFF " + two);
    QVERIFY(s.isChecking());
    n = s.reply(failsAt("auth_failed", 8));
    QCOMPARE(std::make_pair(n.kind, n.code), std::make_pair(JobKind::Failed, std::string("auth_failed")));
    QVERIFY(!s.isChecking());
    // Block 0: only a failed login, unchanged
    const osc::JsonObject block0Alone{{"cmd", osc::jsonString("mfcwrite")}, {"block", osc::jsonNumber(0)},
                                      {"key", osc::jsonString("FFFFFFFFFFFF")}, {"data", osc::jsonString(std::string(32, '1'))}};
    s.start({{block0Alone, {}, 0, {}, {}}});
    QCOMPARE(line(s.reply(failsAt("auth_failed", 0))), "mfcwrite 0 FFFFFFFFFFFF " + std::string(32, '1'));
    QVERIFY(!s.isChecking());
    n = s.reply(failsAt("auth_failed", 0));
    QCOMPARE(std::make_pair(n.kind, n.code), std::make_pair(JobKind::Failed, std::string("auth_failed")));
    for (const bool login : {false, true}) {
        s.start({{block0Alone, {}, 0, {}, {}}});
        if (login)
            s.reply(failsAt("auth_failed", 0));
        n = s.reply(failsAt("write_failed", 0));
        QCOMPARE(std::make_pair(n.kind, n.code), std::make_pair(JobKind::Failed, std::string("write_failed")));
    }
    // Nor blocks not sent
    for (const char *code : {"auth_failed", "write_failed"}) {
        s.start({{sectors, {}, 0, {}, {}}});
        QCOMPARE(s.reply(failsAt(code, 12)).kind, JobKind::Failed);
        QCOMPARE(s.step(), -1);
    }
    // Refused twice at the trailer: is it stored
    const std::string hiddenB = "D3F7D3F7D3F77F078840010203040506";
    const auto look = [&](const std::string &trailer, int block) {
        const std::string data = std::string(96, '1') + trailer;
        osc::JsonObject command = sectors;
        osc::jsonInsert(&command, "data", osc::jsonString(data + data));
        s.start({{command, {}, 0, {}, {}}});
        s.reply(failsAt("write_failed", block));
        return s.reply(failsAt("write_failed", block));
    };
    const std::string readA = "mfcread 11 D3F7D3F7D3F7", readB = "mfcread 11 010203040506b";
    const osc::Reply readable = dataReply(hex("000000000000FF078069FFFFFFFFFFFF"));
    const osc::Reply hidden = dataReply(hex("0000000000007F078840000000000000"));
    QCOMPARE(line(look(TransportTrailer, 11)), std::string("mfcread 11 FFFFFFFFFFFF"));
    QCOMPARE(line(s.reply(readable)), std::string("finished"));
    look(TransportTrailer, 7);
    QCOMPARE(line(s.reply(readable)), "mfcwrite 8 FFFFFFFFFFFF " + two);
    // A data block and the trailer
    for (const auto &[first, second] : {std::pair(9, 11), {11, 9}}) {
        s.start({{sectors, {}, 0, {}, {}}});
        s.reply(failsAt("write_failed", first));
        QCOMPARE(line(s.reply(failsAt("write_failed", second))), std::string("mfcread 11 FFFFFFFFFFFF"));
        n = s.reply(readable);
        if (second == 9) { // the first check is outdated
            QCOMPARE(line(n), std::string("mfcread 8 FFFFFFFFFFFF"));
            QCOMPARE(osc::intAt(n.command, "count"), 3);
            n = s.reply(dataReply(osc::Bytes(48, '\x11')));
        }
        QCOMPARE(line(n), std::string("finished"));
    }
    // Its data blocks: same bytes, or it stops
    const osc::Reply same = dataReply(osc::Bytes(48, '\x11'));
    const auto openData = [&](const std::string &trailer) {
        const std::string data = std::string(96, '1') + trailer;
        osc::JsonObject command = sectors;
        osc::jsonInsert(&command, "data", osc::jsonString(data + data));
        s.start({{command, {}, 0, {}, {}}});
        s.reply(failsAt("write_failed", 7));
        s.reply(failsAt("write_failed", 5));
        if (trailer == TransportTrailer)
            return s.reply(readable);
        s.reply(dataReply(hex("0000000000007F078840000000000000")));
        return s.reply(dataReply(hex("0000000000007F078840000000000000")));
    };
    QCOMPARE(line(openData(TransportTrailer)), std::string("mfcread 4 FFFFFFFFFFFF"));
    QCOMPARE(line(s.reply(same)), "mfcwrite 8 FFFFFFFFFFFF " + two); // the rest
    QCOMPARE(line(openData("D3F7D3F7D3F77F078840010203040506")), std::string("mfcread 4 D3F7D3F7D3F7"));
    QVERIFY(s.reply(same).kind == JobKind::Send);
    for (const char *code : {"read_failed", "auth_failed"}) {
        openData(TransportTrailer);
        QCOMPARE(line(s.reply(failsAt(code, 4))), std::string("mfcread 4 FFFFFFFFFFFF"));
        QCOMPARE(line(s.reply(same)), "mfcwrite 8 FFFFFFFFFFFF " + two);
        openData(TransportTrailer);
        s.reply(failsAt(code, 4));
        n = s.reply(failsAt(code, 4));
        QCOMPARE(std::make_pair(n.kind, n.code), std::make_pair(JobKind::Failed, std::string("write_failed")));
    }
    for (const osc::Bytes &other : {osc::Bytes(), osc::Bytes(32, '\x11'), osc::Bytes(47, '\x11') + '\x10'}) {
        openData(TransportTrailer);
        n = s.reply(dataReply(other));
        QCOMPARE(std::make_pair(n.kind, n.code), std::make_pair(JobKind::Failed, std::string("write_failed")));
    }
    // The old key fails: the check holds
    s.start({{sectors, {}, 0, {}, {}}});
    s.reply(failsAt("write_failed", 11));
    s.reply(failsAt("auth_failed", 8));
    QCOMPARE(line(s.reply(failsAt("auth_failed", 8))), std::string("mfcread 11 FFFFFFFFFFFF"));
    QCOMPARE(line(s.reply(readable)), std::string("finished"));
    s.start({{sectors, {}, 0, {}, {}}});
    s.reply(failsAt("write_failed", 9)); // trailer never sent
    QCOMPARE(s.reply(failsAt("write_failed", 10)).kind, JobKind::Failed);
    for (const char *other : {"", "000000000000FF078069FFFFFFFFFF", "0000000000007F078869FFFFFFFFFFFF",
                              "000000000000FF078040FFFFFFFFFFFF", "000000000000FF078069FFFFFFFFFFFE",
                              "000000000000FF078069000000000000"}) {
        look(TransportTrailer, 11);
        n = s.reply(dataReply(hex(other)));
        QVERIFY2(n.kind == JobKind::Failed, other);
        QCOMPARE(n.code, std::string("write_failed"));
    }
    // A hidden key B has to log in
    QCOMPARE(line(look(hiddenB, 11)), readA);
    QCOMPARE(line(s.reply(failsAt("auth_failed", 11))), readA);
    QCOMPARE(line(s.reply(hidden)), readB);
    QCOMPARE(line(s.reply(failsAt("auth_failed", 11))), readB);
    QCOMPARE(line(s.reply(hidden)), std::string("finished"));
    QCOMPARE(line(look(hiddenB, 11)), readA);
    QCOMPARE(line(s.reply(failsAt("read_failed", 11))), readA);
    QCOMPARE(line(s.reply(hidden)), readB);
    QCOMPARE(line(s.reply(failsAt("read_failed", 11))), readB);
    QCOMPARE(line(s.reply(hidden)), std::string("finished"));
    look(hiddenB, 11);
    QCOMPARE(s.reply(readable).kind, JobKind::Failed); // other access bits
    look(hiddenB, 11);
    s.reply(failsAt("auth_failed", 11));
    QCOMPARE(s.reply(failsAt("auth_failed", 11)).code, std::string("write_failed"));
    for (const char *code : {"auth_failed", "read_failed", "no_tag"}) {
        look(hiddenB, 11);
        n = s.reply(hidden);
        QCOMPARE(line(n), readB);
        n = s.reply(failsAt(code, 11));
        if (std::string(code) != "no_tag") {
            QCOMPARE(line(n), readB);
            n = s.reply(failsAt(code, 11));
        }
        QCOMPARE(std::make_pair(n.kind, n.code), std::make_pair(JobKind::Failed, std::string("write_failed")));
    }
    // Two repeats per block, only where allowed
    s.start({{ping, {}, 0, {}, {}}, {ping, "0A", 0, {}, {}, 0}, {ping, "0A", 0, {}, {}, 1}});
    QVERIFY(s.reply(reply(R"({"status":"ok"})")).kind == JobKind::Send);
    QVERIFY(s.reply(reply(R"({"status":"ok","data":"0A"})")).kind == JobKind::Send);
    n = s.reply(error("read_failed"));
    QCOMPARE(std::make_tuple(n.kind == JobKind::Send, s.step(), n.done, n.total), std::make_tuple(true, 1, 2, 3));
    n = s.reply(reply(R"({"status":"ok","data":""})")); // still saving
    QCOMPARE(std::make_tuple(n.kind == JobKind::Send, s.step(), n.done, n.total), std::make_tuple(true, 1, 2, 3));
    n = s.reply(reply(R"({"status":"ok","data":"0A"})"));
    QCOMPARE(std::make_pair(s.step(), n.done), std::make_pair(2, 2));
    QCOMPARE(line(s.reply(error("read_failed"))), std::string("failed: text"));
    QCOMPARE(s.failedStep(), 2);
    s.start({{ping, "0A", 0, {}, {}, 0}, {ping, "0A", 0, {}, {}, 0}});
    for (int i = 0; i < 6; i++) // counted anew for every block
        n = s.reply(i % 3 == 2 ? reply(R"({"status":"ok","data":"0A"})") : error("read_failed"));
    QVERIFY(n.kind == JobKind::Finished);
    // Bound to a tag: garbled frames repeated
    const osc::JsonObject select{{"cmd", osc::jsonString("select")}};
    const osc::Reply old = reply(R"({"status":"ok","uid":"04AB"})"), fresh = reply(R"({"status":"ok","uid":"04cd","data":"0A"})");
    const std::vector<osc::Step> bound{{select, {}, 0, {}, {"04AB", "04CD"}, 0},
                                       {ping, "0A", 300, {}, {"04AB", "04CD"}, 0},
                                       {ping, "0A", 300, {}, {"04AB", "04CD"}, 0}};
    s.start(bound);
    s.reply(old);
    for (int i = 0; i < 2; ++i) {
        n = s.reply(reply(R"({"status":"ok","uid":"04AB","data":""})"));
        QCOMPARE(std::make_tuple(line(n), n.timeoutMs, s.isChecking(), s.step()), std::make_tuple(std::string("ping"), 300, false, 1));
    }
    s.reply(fresh);
    // Slipped: goes on with the new UID
    n = s.reply(error("no_tag"));
    QCOMPARE(std::make_tuple(line(n), osc::intAt(n.command, "timeout", -1), s.isChecking(), s.step()),
             std::make_tuple(std::string("select"), 5000, true, 0));
    QCOMPARE(std::make_pair(n.done, n.total), std::make_pair(2, 3));
    n = s.reply(error("tag_lost")); // and again
    QCOMPARE(line(n), std::string("select"));
    n = s.reply(fresh);
    QCOMPARE(std::make_tuple(line(n), n.timeoutMs, s.isChecking(), s.step()), std::make_tuple(std::string("ping"), 300, false, 2));
    QCOMPARE(std::make_pair(n.done, n.total), std::make_pair(2, 3));
    s.reply(error("no_tag"));
    n = s.reply(reply(R"({"status":"ok","uid":"04EF"})"));
    QCOMPARE(line(n), std::string("failed: Tag 04EF is on the reader instead of tag 04AB; stopped."));
    QCOMPARE(std::make_pair(n.code, s.failedStep()), std::make_pair(std::string("tag_mismatch"), 2));
    QVERIFY(!s.isChecking());
    // At the start only the old UID
    s.start(bound);
    QCOMPARE(line(s.reply(fresh)), std::string("failed: Tag 04cd is on the reader instead of tag 04AB; nothing written."));
    // Taken away: one wait only
    for (const int at : {0, 1}) {
        s.start(bound);
        if (at == 1) {
            s.reply(old);
            QCOMPARE(line(s.reply(error("no_tag"))), std::string("select"));
        }
        n = s.reply(error("no_tag"));
        QCOMPARE(std::make_tuple(n.kind == JobKind::Failed, n.code, s.failedStep()), std::make_tuple(true, std::string("no_tag"), at));
    }
    // Slips on and on
    s.start(bound);
    int waits = 0;
    for (n = s.reply(old); n.kind == JobKind::Send; n = s.reply(line(n) == "select" ? old : error("no_tag")))
        waits += line(n) == "select";
    QCOMPARE(std::make_pair(waits, n.code), std::make_pair(5, std::string("no_tag")));
    for (const char *code : {"tag_mismatch", "several_tags", "busy"}) {
        s.start({{ping, "0A", 0, {}, {}, 0}});
        QVERIFY2(s.reply(error(code)).kind == JobKind::Failed, code);
    }
    // One missed search ends nothing
    s.start({{ping, "0A", 0, {}, {}, 0}});
    for (int i = 0; i < 2; ++i)
        QCOMPARE(line(s.reply(error("no_tag"))), std::string("ping"));
    QCOMPARE(s.reply(error("no_tag")).code, std::string("no_tag"));
    s.start({{ping, "0A", 0, {}, {}}});
    QVERIFY(s.reply(error("no_tag")).kind == JobKind::Failed);
    // The reader's own text where it says more
    for (const auto &[code, text] : {std::pair("read_failed", "text"), std::pair("no_tag", "No tag on the reader."),
                                     std::pair("several_tags", "Several tags on the reader. Leave only one.")}) {
        QVERIFY(second());
        n = s.reply(error(code));
        QCOMPARE(line(n), std::string("failed: ") + text);
        QCOMPARE(n.code, std::string(code));
    }
    QVERIFY(second());
    QCOMPARE(line(s.notSent()), std::string("failed: The reader did not accept the command."));
    QCOMPARE(s.failedStep(), 1);
    QVERIFY(second());
    QCOMPARE(line(s.noAnswer()), std::string("failed: The reader did not answer."));
    // Gen 1 backdoor: block 0 names the tag
    const std::vector<osc::Step> seal = osc::magicclone::boundTo("3A1C6DAE", osc::magicclone::ufuidSeal());
    const auto block0 = [&](const char *data) {
        s.start(seal);
        for (const char *r : {R"({"status":"ok","uid":"3A1C6DAE"})", R"({"status":"ok","on":false})",
                              R"({"status":"ok","on":true})", R"({"status":"ok","data":"0A"})",
                              R"({"status":"ok","data":"0A"})"})
            s.reply(reply(r));
        return s.reply(dataReply(hex(data)));
    };
    QCOMPARE(line(block0("3A1C6DAEE508040062636465666768690000")), std::string("raw E100"));
    n = block0("112233444408040062636465666768690000");
    QCOMPARE(line(n), std::string("failed: Tag 11223344 is on the reader instead of tag 3A1C6DAE; stopped."));
    QCOMPARE(n.code, std::string("tag_mismatch"));
    QCOMPARE(s.failedStep(), 5);
    // No answer, NAK, cut: unlocked again
    for (const char *bad : {"", "04", "3A1C6DAE", "3A1C6DAEE50804006263646566676869"}) {
        n = block0(bad);
        for (int again = 1; again < 3 * 6; ++again) {
            if (again % 3 == 0) {
                QCOMPARE(line(n), std::string("select"));
                n = s.reply(reply(R"({"status":"ok","uid":"3A1C6DAE"})"));
            }
            QCOMPARE(line(n), std::string("field"));
            for (const char *r : {R"({"status":"ok","on":false})", R"({"status":"ok","on":true})",
                                  R"({"status":"ok","data":"0A"})", R"({"status":"ok","data":"0A"})"})
                n = s.reply(reply(r));
            QCOMPARE(line(n), std::string("raw 3000"));
            n = s.reply(dataReply(hex(bad)));
        }
        QCOMPARE(line(n), std::string("failed: The tag gave an unexpected answer."));
    }
    // Slipped at block 2: opened again
    const std::vector<osc::Step> write = osc::magicclone::boundTo("3A1C6DAE", osc::magicclone::ufuidWrite(osc::Bytes(32, '\x11')), "11223344");
    s.start(write);
    std::vector<std::string> lines;
    int block = 0, slips = 0;
    const osc::Reply ack = reply(R"({"status":"ok","data":"0A"})");
    n = s.reply(reply(R"({"status":"ok","uid":"3A1C6DAE"})"));
    while (n.kind == JobKind::Send && lines.size() < 60) {
        lines.push_back(line(n));
        const std::string &l = lines.back();
        if (l.rfind("raw A0", 0) == 0)
            block = l[7] - '0';
        if (l == "select")
            n = s.reply(reply(R"({"status":"ok","uid":"11223344"})"));
        else if (l == "raw 3000")
            n = s.reply(dataReply(hex(slips ? "112233444408040062636465666768690000" : "3A1C6DAEE508040062636465666768690000")));
        else if (block == 1 && l.rfind("raw 11", 0) == 0 && ++slips <= 3)
            n = s.reply(reply(R"({"status":"ok","data":""})"));
        else
            n = s.reply(l == "field" ? reply(R"({"status":"ok"})") : ack);
    }
    QVERIFY(n.kind == JobKind::Finished);
    QCOMPARE(std::count(lines.begin(), lines.end(), std::string("select")), 1);
    QCOMPARE(std::count(lines.begin(), lines.end(), std::string("raw A000")), 1); // not from the start
    // Slipped at block 0: the UID decides
    const std::vector<osc::Step> cuid = osc::magicclone::cuidWrite(hex("11223344440804006263646566676869") + osc::Bytes(48, '\0'), "3A1C6DAE", 1000);
    const osc::Reply lostAt0 = failsAt("tag_lost", 0);
    for (const char *uid : {"11223344", "3a1c6dae", "55667788", ""}) {
        n = s.start(cuid);
        const std::string first = line(n);
        n = s.reply(lostAt0);
        QCOMPARE(std::make_tuple(line(n), osc::intAt(n.command, "timeout", -1), s.isChecking()), std::make_tuple(std::string("select"), 5000, true));
        n = s.reply(*uid ? reply(QByteArray(R"({"status":"ok","uid":"%1"})").replace("%1", uid)) : error("no_tag"));
        QVERIFY(!s.isChecking());
        if (uid == std::string("11223344"))
            QCOMPARE(s.step(), 1); // on to block 1
        else if (uid == std::string("3a1c6dae"))
            QCOMPARE(std::make_pair(line(n), s.step()), std::make_pair(first, 0));
        else
            QCOMPARE(std::make_pair(n.kind, n.code), std::make_pair(JobKind::Failed, std::string("tag_lost")));
    }
    n = s.start(cuid);
    int looks = 0;
    for (n = s.reply(lostAt0); n.kind == JobKind::Send; n = s.reply(lostAt0)) {
        ++looks;
        s.reply(reply(R"({"status":"ok","uid":"3A1C6DAE"})"));
    }
    QCOMPARE(looks, 5);
    // A new start forgets the failure
    s.start(steps);
    QCOMPARE(s.failedStep(), -1);
}

// Every way a trailer gets back
void TestCoreLib::mfcResetRuns()
{
    using Write = osc::mfcreset::TrailerWrite;
    const osc::Reply ok = reply(R"({"status":"ok"})");
    const osc::Reply good = dataReply(hex("000000000000FF078069FFFFFFFFFFFF"));
    const std::string trailer = TransportTrailer;
    const std::string zero3(96, '0'), zero2(64, '0');
    osc::mfcreset::Job job;
    osc::JobNext n = job.start(resetRequest(20, {Write::KeyA, Write::KeyB, Write::KeyBThenKeyA, Write::Keep, Write::KeyA}));
    QCOMPARE(std::make_pair(n.done, n.total), std::make_pair(0, 5));
    // Sector 0: second key A, no block 0
    QCOMPARE(line(n), "mfcwrite 3 A0A1A2A3A4A5 " + trailer);
    QCOMPARE(osc::stringAt(n.command, "uid"), std::string("3A1C6DAE"));
    QCOMPARE(n.quiet, list({"auth_failed", "write_failed", "tag_lost", "verify_failed", "no_tag"}));
    QCOMPARE(n.step.render(), std::string("Sector 0: reset keys and access bits with key A 1 of 2"));
    n = job.reply(error("auth_failed"));
    QCOMPARE(line(n), "mfcwrite 3 A0A1A2A3A4A5 " + trailer); // once more
    n = job.reply(error("auth_failed"));
    QCOMPARE(line(n), "mfcwrite 3 FFFFFFFFFFFF " + trailer);
    QCOMPARE(n.step.render(), std::string("Sector 0: reset keys and access bits with key A 2 of 2"));
    n = job.reply(ok);
    QCOMPARE(line(n), "mfcwrite 1 FFFFFFFFFFFF " + zero2);
    QCOMPARE(n.step.render(), std::string("Sector 0: clear the data blocks"));
    n = job.reply(ok);
    QCOMPARE(line(n), std::string("mfcread 3 FFFFFFFFFFFF"));
    QCOMPARE(osc::intAt(n.command, "count"), 1);
    QCOMPARE(osc::stringAt(n.command, "uid"), std::string("3A1C6DAE"));
    QCOMPARE(n.step.render(), std::string("Sector 0: check the transport state"));
    // Sector 1: key B writes everything at once
    n = job.reply(good);
    QCOMPARE(std::make_pair(n.done, n.total), std::make_pair(1, 5));
    QCOMPARE(line(n), "mfcwrite 7 B0B1B2B3B4B5b " + trailer);
    QCOMPARE(n.step.render(), std::string("Sector 1: reset the access bits with key B 1 of 1"));
    n = job.reply(ok);
    QCOMPARE(line(n), "mfcwrite 4 FFFFFFFFFFFF " + zero3);
    QVERIFY(job.reply(ok).kind == JobKind::Send);
    // Sector 2: first the bits, then keys
    n = job.reply(good);
    QCOMPARE(line(n), std::string("mfcwrite 11 B0B1B2B3B4B5b A0A1A2A3A4A5FF078069B0B1B2B3B4B5"));
    n = job.reply(ok);
    QCOMPARE(line(n), "mfcwrite 11 A0A1A2A3A4A5 " + trailer);
    QCOMPARE(n.step.render(), std::string("Sector 2: reset the keys"));
    n = job.reply(ok);
    QCOMPARE(line(n), "mfcwrite 8 FFFFFFFFFFFF " + zero3);
    QVERIFY(job.reply(ok).kind == JobKind::Send);
    // Sector 3: trailer never written
    n = job.reply(good);
    QCOMPARE(line(n), "mfcwrite 12 FFFFFFFFFFFF " + zero3);
    QVERIFY(job.reply(ok).kind == JobKind::Send);
    // Sector 4: key A may not write
    n = job.reply(good);
    QCOMPARE(line(n), "mfcwrite 19 A0A1A2A3A4A5 " + trailer);
    n = job.reply(error("write_failed"));
    QCOMPARE(line(n), "mfcwrite 19 A0A1A2A3A4A5 " + trailer); // once more
    n = job.reply(error("write_failed"));
    QCOMPARE(line(n), std::string("mfcwrite 19 B0B1B2B3B4B5b A0A1A2A3A4A5FF078069B0B1B2B3B4B5"));
    QVERIFY(job.reply(ok).kind == JobKind::Send);
    QVERIFY(job.reply(ok).kind == JobKind::Send);
    QVERIFY(job.reply(ok).kind == JobKind::Send);
    n = job.reply(good);
    QVERIFY(n.kind == JobKind::Finished);
    QCOMPARE(std::make_pair(n.done, n.total), std::make_pair(5, 5));
    QVERIFY(job.reply(good).kind == JobKind::Failed);
    // 4K: large sectors have 15 data blocks
    n = job.start(resetRequest(256, std::vector<Write>(40, Write::Keep)));
    QCOMPARE(n.total, 40);
    for (int s = 0; s < 32; ++s) {
        job.reply(ok);
        n = job.reply(good);
    }
    QCOMPARE(line(n), "mfcwrite 128 FFFFFFFFFFFF " + std::string(15 * 32, '0'));
    QCOMPARE(line(job.reply(ok)), std::string("mfcread 143 FFFFFFFFFFFF"));
}

void TestCoreLib::mfcResetStops_data()
{
    using Write = osc::mfcreset::TrailerWrite;
    QTest::addColumn<int>("write");
    QTest::addColumn<QStringList>("replies"); // "ok", hex data or error code
    QTest::addColumn<QString>("error");
    const int a = int(Write::KeyA), b = int(Write::KeyBThenKeyA), keep = int(Write::Keep);
    const QString noB = u"Sector 0: the key for changing the protection is not known. A tag never returns it; it has "
                        "to come from saved tag data."_s;
    QTest::newRow("no key A") << a << QStringList{u"auth_failed"_s, u"auth_failed"_s, u"auth_failed"_s, u"auth_failed"_s}
                              << u"Sector 0 opens with none of the known keys A."_s;
    QTest::newRow("no key B") << a << QStringList{u"write_failed"_s, u"write_failed"_s, u"auth_failed"_s, u"auth_failed"_s} << noB;
    QTest::newRow("key B, write") << b << QStringList{u"write_failed"_s, u"write_failed"_s, u"auth_failed"_s, u"auth_failed"_s} << u"Writing failed."_s;
    QTest::newRow("key B, login") << b << QStringList{u"auth_failed"_s, u"auth_failed"_s} << noB;
    QTest::newRow("unlock") << b << QStringList{u"ok"_s, u"auth_failed"_s, u"auth_failed"_s} << u"Authentication failed."_s;
    QTest::newRow("data") << keep << QStringList{u"write_failed"_s, u"write_failed"_s} << u"Writing failed."_s;
    QTest::newRow("read back") << keep << QStringList{u"ok"_s, u"read_failed"_s, u"read_failed"_s} << u"Reading failed."_s;
    // Trailer twice failed: is it stored
    const QString lost = u"write_failed"_s;
    QTest::newRow("look, not readable") << b << QStringList{u"ok"_s, lost, lost, u"read_failed"_s, u"read_failed"_s} << u"Writing failed."_s;
    QTest::newRow("look, no tag") << b << QStringList{u"ok"_s, lost, lost, u"no_tag"_s, u"no_tag"_s} << u"Tag 3A1C6DAE was removed during the reset."_s;
    QTest::newRow("look, no data") << b << QStringList{u"ok"_s, lost, lost, u"="_s} << u"Writing failed."_s;
    QTest::newRow("look, both steps failed") << b << QStringList{lost, lost, lost, lost, u"=000000000000FF078069B0B1B2B3B4B5"_s} << u"Writing failed."_s;
    const QString wrong = u"Sector 0 does not read back in the transport state."_s;
    for (const char *data : {"", "000000000000FF078069FFFFFFFFFF", "000000000000FF078068FFFFFFFFFFFF",
                             "000000000000FF068069FFFFFFFFFFFF", "000000000000FF078069FFFFFFFFFFFE"})
        QTest::newRow(QByteArray("state ").append(data)) << keep << QStringList{u"ok"_s, u"="_s + QLatin1StringView(data)} << wrong;
    const QString removed = u"Tag 3A1C6DAE was removed during the reset."_s;
    QTest::newRow("removed") << keep << QStringList{u"tag_lost"_s, u"tag_lost"_s, u"no_tag"_s} << removed;
    QTest::newRow("other tag") << keep << QStringList{u"tag_lost"_s, u"tag_lost"_s, u"other"_s} << removed;
    const QString several = u"Several tags on the reader. Leave only one."_s;
    QTest::newRow("several tags") << keep << QStringList{u"several_tags"_s} << several;
    QTest::newRow("second tag while writing") << keep << QStringList{u"tag_lost"_s, u"tag_lost"_s, u"several_tags"_s} << several;
    // The check itself failed: nobody knows
    const QString busy = u"The reader is in use on its own screen or by another program."_s;
    QTest::newRow("reader in use") << keep << QStringList{u"busy"_s} << busy;
    QTest::newRow("in use while writing") << keep << QStringList{u"tag_lost"_s, u"tag_lost"_s, u"busy"_s} << busy;
    QTest::newRow("no reader chip") << keep << QStringList{u"no_reader"_s} << u"text"_s;
    QTest::newRow("reader chip gone while writing") << keep << QStringList{u"tag_lost"_s, u"tag_lost"_s, u"no_reader"_s} << u"text"_s;
    QTest::newRow("error with UID") << keep << QStringList{u"tag_lost"_s, u"tag_lost"_s, u"halfhere"_s} << removed;
    QTest::newRow("no answer") << keep << QStringList{u"silent"_s} << u"The reader did not answer."_s;
    QTest::newRow("not sent") << keep << QStringList{u"ok"_s, u"notsent"_s}
                              << u"The reader did not accept the command."_s;
}

void TestCoreLib::mfcResetStops()
{
    QFETCH(int, write);
    QFETCH(QStringList, replies);
    osc::mfcreset::Job job;
    osc::JobNext n = job.start(resetRequest(20, std::vector<osc::mfcreset::TrailerWrite>(5, osc::mfcreset::TrailerWrite(write))));
    for (const QString &r : std::as_const(replies)) {
        QCOMPARE(n.kind, JobKind::Send);
        if (r == u"other"_s) {
            QCOMPARE(line(n), std::string("select"));
            QCOMPARE(n.step.render(), std::string("Check whether the tag is still on the reader"));
        }
        if (r == u"ok"_s)
            n = job.reply(reply(R"({"status":"ok"})"));
        else if (r == u"halfhere"_s)
            n = job.reply(reply(R"({"status":"error","uid":"3A1C6DAE"})"));
        else if (r == u"other"_s)
            n = job.reply(reply(R"({"status":"ok","uid":"11223344"})"));
        else if (r.startsWith(u'='))
            n = job.reply(dataReply(osc::looseHex(r.mid(1).toStdString())));
        else if (r == u"silent"_s)
            n = job.noAnswer();
        else if (r == u"notsent"_s)
            n = job.notSent();
        else
            n = job.reply(error(r.toLatin1()));
    }
    QCOMPARE(n.kind, JobKind::Failed);
    QTEST(corebridge::toQString(n.error), "error");
    QVERIFY(job.reply(reply(R"({"status":"ok"})")).kind == JobKind::Failed);
}

// A slipped tag: the sector goes on
void TestCoreLib::mfcResetSlips()
{
    using Write = osc::mfcreset::TrailerWrite;
    const osc::Reply ok = reply(R"({"status":"ok"})"), here = reply(R"({"status":"ok","uid":"3a1c6dae"})");
    const osc::Reply good = dataReply(hex("000000000000FF078069FFFFFFFFFFFF"));
    const std::string read = "mfcread 3 FFFFFFFFFFFF", data = "mfcwrite 1 FFFFFFFFFFFF " + std::string(64, '0');
    osc::mfcreset::Job job;
    const std::string bits = "mfcwrite 3 B0B1B2B3B4B5b A0A1A2A3A4A5FF078069B0B1B2B3B4B5";
    const std::string keys = std::string("mfcwrite 3 A0A1A2A3A4A5 ") + TransportTrailer;
    for (const Write write : {Write::KeyA, Write::KeyBThenKeyA, Write::Keep}) {
        const std::string first = write == Write::KeyA ? keys : write == Write::Keep ? data : bits;
        for (const char *code : {"no_tag", "tag_lost"}) {
            const bool lost = code == std::string("tag_lost");
            const auto slip = [&] {
                osc::JobNext n = job.reply(error(code));
                if (lost)
                    n = job.reply(error(code)); // the write is repeated once
                return n;
            };
            // Trailer stored already
            QCOMPARE(line(job.start(resetRequest(20, std::vector<Write>(5, write)))), first);
            osc::JobNext n = slip();
            QCOMPARE(std::make_pair(line(n), osc::intAt(n.command, "timeout", -1)), std::make_pair(std::string("select"), lost ? 5000 : 1000));
            QCOMPARE(n.step.render(), std::string("Check whether the tag is still on the reader"));
            QCOMPARE(line(job.reply(here)), read);
            QCOMPARE(line(job.reply(good)), data);
            // Not stored: from the start of the sector
            n = slip();
            QCOMPARE(line(n), std::string("select"));
            QCOMPARE(line(job.reply(here)), read);
            QCOMPARE(line(job.reply(error("auth_failed"))), read);
            QCOMPARE(line(job.reply(error("auth_failed"))), first);
            // Slips on and on
            int waits = 2;
            const bool unsure = write == Write::KeyBThenKeyA; // not repeated
            for (n = unsure ? job.reply(error(code)) : slip(); n.kind == JobKind::Send && waits < 20; n = job.reply(error(code))) {
                QCOMPARE(line(n), std::string("select"));
                ++waits;
                n = job.reply(here);
                if (n.kind != JobKind::Send)
                    break;
                QCOMPARE(line(n), read);
            }
            QCOMPARE(std::make_pair(n.kind, waits), std::make_pair(JobKind::Failed, 6));
        }
    }
    // Bits stored: key B no longer works
    job.start(resetRequest(20, std::vector<Write>(5, Write::KeyBThenKeyA)));
    QCOMPARE(line(job.reply(ok)), keys);
    QCOMPARE(line(job.reply(error("no_tag"))), std::string("select"));
    QCOMPARE(line(job.reply(here)), read);
    job.reply(error("auth_failed"));
    QCOMPARE(line(job.reply(error("auth_failed"))), bits);
    QCOMPARE(line(job.reply(error("auth_failed"))), bits);
    QCOMPARE(line(job.reply(error("auth_failed"))), keys);
    QCOMPARE(line(job.reply(ok)), data);
    // At the last check of a sector, too
    QCOMPARE(line(job.reply(ok)), read);
    QCOMPARE(line(job.reply(error("tag_lost"))), std::string("select"));
    QCOMPARE(line(job.reply(here)), read);
    QCOMPARE(line(job.reply(good)), data);
    job.reply(ok);
    const osc::JobNext n = job.reply(good);
    QCOMPARE(std::make_pair(n.kind, n.done), std::make_pair(JobKind::Send, 1));
}

// Disturbed, but the sector gets done
void TestCoreLib::mfcResetLooks()
{
    using Write = osc::mfcreset::TrailerWrite;
    const osc::Reply ok = reply(R"({"status":"ok"})");
    const osc::Reply good = dataReply(hex("000000000000FF078069FFFFFFFFFFFF"));
    const osc::Reply lost = error("write_failed");
    const std::string read = "mfcread 3 FFFFFFFFFFFF", data = "mfcwrite 1 FFFFFFFFFFFF " + std::string(64, '0');
    osc::mfcreset::Job job;
    // Access bits, then keys: stored at last
    for (const bool login : {false, true}) {
        job.start(resetRequest(20, std::vector<Write>(5, Write::KeyBThenKeyA)));
        job.reply(lost);
        osc::JobNext n = job.reply(login ? error("auth_failed") : lost);
        if (login)
            n = job.reply(error("auth_failed"));
        QCOMPARE(line(n), std::string("mfcwrite 3 A0A1A2A3A4A5 ") + TransportTrailer);
        job.reply(lost);
        QCOMPARE(line(job.reply(lost)), read);
        QCOMPARE(line(job.reply(good)), data);
    }
    // First step unsure: only the trailer leads on
    for (const char *code : {"", "auth_failed", "read_failed", "no_tag", "several_tags", "tag_mismatch", "tag_lost", "no_reader", "busy"}) {
        osc::mfcreset::Request r = resetRequest(20, std::vector<Write>(5, Write::KeyBThenKeyA));
        r.keysB[0].push_back(hex("C0C1C2C3C4C5"));
        job.start(r);
        for (int i = 0; i < 3; ++i)
            job.reply(lost);
        QCOMPARE(line(job.reply(lost)), read);
        const std::string answer = code;
        osc::JobNext n = job.reply(answer.empty() ? dataReply(hex("000000000000FF078069B0B1B2B3B4B5")) : error(code));
        if (answer == "read_failed" || answer == "auth_failed") {
            QCOMPARE(line(n), read);
            n = job.reply(error(code));
        }
        const bool next = answer.empty() || answer == "auth_failed";
        if (!next && answer != "no_tag" && answer != "tag_lost") {
            QCOMPARE(line(n), std::string("failed: Writing failed."));
            QCOMPARE(n.code, std::string("write_failed"));
            continue;
        }
        QCOMPARE(osc::stringAt(n.command, "cmd"), std::string(next ? "mfcwrite" : "select"));
        QCOMPARE(osc::stringAt(n.command, "key"), std::string(next ? "C0C1C2C3C4C5" : ""));
        if (!next) {
            n = job.reply(error("no_tag"));
            QCOMPARE(line(n), std::string("failed: Tag 3A1C6DAE was removed during the reset."));
            QCOMPARE(n.code, std::string("write_failed"));
        }
    }
    // One failed read says nothing
    for (const char *code : {"read_failed", "auth_failed"}) {
        job.start(resetRequest(20, std::vector<Write>(5, Write::KeyBThenKeyA)));
        job.reply(ok);
        job.reply(lost);
        QCOMPARE(line(job.reply(lost)), read);
        QCOMPARE(line(job.reply(error(code))), read);
        QCOMPARE(line(job.reply(good)), data);
        QCOMPARE(line(job.reply(ok)), read);
        QCOMPARE(line(job.reply(error(code))), read);
        const osc::JobNext n = job.reply(good);
        QCOMPARE(std::make_pair(n.kind, n.done), std::make_pair(JobKind::Send, 1));
    }
}

void TestCoreLib::mfcResetCodes()
{
    using Write = osc::mfcreset::TrailerWrite;
    const std::vector<std::pair<std::vector<const char *>, const char *>> cases{
        {{"no_tag", "no_tag"}, "no_tag"},
        {{"several_tags"}, "several_tags"},
        {{"auth_failed", "tag_mismatch"}, "tag_mismatch"},
        {{"busy"}, "busy"},
        {{"no_reader"}, "no_reader"},
        {{"auth_failed", "auth_failed", "auth_failed", "auth_failed"}, "auth_failed"},
        // The select tells the reason
        {{"no_tag", "several_tags"}, "several_tags"},
        {{"no_tag", "no_reader"}, "no_reader"},
        {{"no_tag", "busy"}, "busy"},
        {{"no_tag", "other tag"}, "tag_mismatch"},
        {{"ok", "no_tag", "no_reader"}, "write_failed"},
        {{"ok", "no_tag", "other tag"}, "write_failed"},
        {{"tag_lost", "tag_lost", "no_tag"}, "write_failed"},
        {{"tag_lost", "no_tag", "no_tag"}, "write_failed"},
        {{"ok", "no_tag", "no_tag"}, "write_failed"},
        {{"ok", "ok", "no_tag", "no_tag"}, "write_failed"}};
    const auto answer = [](const std::string &name) {
        if (name == "ok")
            return reply(R"({"status":"ok"})");
        return name == "other tag" ? reply(R"({"status":"ok","uid":"11223344"})") : error(name.c_str());
    };
    osc::mfcreset::Job job;
    for (const auto &[replies, code] : cases) {
        osc::JobNext n = job.start(resetRequest(20, std::vector<Write>(5, Write::KeyA)));
        for (const char *r : replies) {
            QCOMPARE(n.kind, JobKind::Send);
            n = job.reply(answer(r));
        }
        QCOMPARE(n.kind, JobKind::Failed);
        QCOMPARE(n.code, std::string(code));
    }
    job.start(resetRequest(20, std::vector<Write>(5, Write::KeyA)));
    QCOMPARE(job.notSent().code, std::string("busy"));
    // Ended: no command is out
    QVERIFY(job.notSent().error.isEmpty() && job.noAnswer().error.isEmpty());
    job.start(resetRequest(20, std::vector<Write>(5, Write::KeyA)));
    QCOMPARE(job.noAnswer().code, std::string("write_failed")); // it may have arrived
    // Only the select without an answer writes nothing
    for (const bool written : {false, true}) {
        osc::JobNext n = job.start(resetRequest(20, std::vector<Write>(5, Write::KeyA)));
        if (written)
            job.reply(reply(R"({"status":"ok"})"));
        n = job.reply(error("no_tag"));
        QCOMPARE(line(n), std::string("select"));
        QCOMPARE(job.noAnswer().code, std::string(written ? "write_failed" : "no_answer"));
    }
}

void TestCoreLib::mfcResetInvalid()
{
    using Write = osc::mfcreset::TrailerWrite;
    std::vector<osc::mfcreset::Request> bad(10, resetRequest(64));
    bad[0].uid.clear();
    bad[1].tagBlocks = 0;
    bad[2].tagBlocks = -64;
    bad[3].keysA.pop_back();
    bad[4].keysA[5].clear();
    bad[5].keysA[0][1].pop_back();
    bad[6].keysB[15] = {hex("00112233445566")};
    bad[7].keysB.pop_back();
    bad[8].trailers.assign(15, Write::KeyA);
    bad[9] = resetRequest(3); // no whole sector
    osc::mfcreset::Job job;
    for (const osc::mfcreset::Request &r : bad) {
        QCOMPARE(line(job.start(r)), std::string("failed: Invalid reset request (UID or keys)."));
        QVERIFY(job.reply(reply(R"({"status":"ok"})")).kind == JobKind::Failed);
    }
    // Key B needed, but none given
    osc::mfcreset::Request none = resetRequest(20, std::vector<Write>(5, Write::KeyB));
    none.keysB.assign(5, {});
    QCOMPARE(line(job.start(none)), std::string("failed: The reader did not accept the command."));
    // Without trailers: all with key A
    QCOMPARE(line(job.start(resetRequest(64))), "mfcwrite 3 A0A1A2A3A4A5 " + std::string(TransportTrailer));
}

void TestCoreLib::tagResetJob()
{
    namespace r = osc::tagreset;
    const osc::Reply ok = reply(R"({"status":"ok"})");
    r::Job job;
    r::Plan p;
    QCOMPARE(line(job.start(p)), std::string("failed: Nothing to reset."));
    QVERIFY(job.reply(ok).kind == JobKind::Failed);
    p.strategy = r::Strategy::Classic;
    p.classic = resetRequest(20);
    p.sequence = {{{{"cmd", osc::jsonString("ntagwrite")}}, {}, 0, {}, {}}};
    p.blockers = {osc::Text("", "First."), osc::Text("", "Second.")};
    QCOMPARE(line(job.start(p)), std::string("failed: First."));
    p.blockers.clear();
    QCOMPARE(line(job.start(p)), "mfcwrite 3 A0A1A2A3A4A5 " + std::string(TransportTrailer));
    QCOMPARE(line(job.reply(ok)), "mfcwrite 1 FFFFFFFFFFFF " + std::string(64, '0'));
    QCOMPARE(line(job.noAnswer()), std::string("failed: The reader did not answer."));
    QVERIFY(job.reply(ok).kind == JobKind::Failed);
    job.start(p);
    QCOMPARE(line(job.notSent()), std::string("failed: The reader did not accept the command."));
    QVERIFY(job.reply(ok).kind == JobKind::Failed);
    // Every other family runs the steps
    for (const r::Strategy s : {r::Strategy::Gen1Backdoor, r::Strategy::Gen4Gtu, r::Strategy::Ntag, r::Strategy::WrongType}) {
        p.strategy = s;
        QCOMPARE(line(job.start(p)), std::string("ntagwrite"));
        QCOMPARE(line(job.reply(ok)), std::string("finished"));
        job.start(p);
        QCOMPARE(line(job.notSent()), std::string("failed: The reader did not accept the command."));
        job.start(p);
        QCOMPARE(line(job.noAnswer()), std::string("failed: The reader did not answer."));
    }
    // Only the first step has written nothing
    p.sequence.push_back(p.sequence.front());
    job.start(p);
    QCOMPARE(job.reply(error("no_tag")).code, std::string("no_tag"));
    job.start(p);
    job.reply(ok);
    QCOMPARE(job.reply(error("no_tag")).code, std::string("write_failed"));
}

// Blank MIFARE Classic 1K, block 0 not writable
static osc::taganalysis::Report blankClassic()
{
    namespace a = osc::taganalysis;
    a::Report c;
    c.family = a::Family::Classic;
    c.identity.uid = "3A1C6DAE";
    c.identity.type = "MIFARE_1K";
    c.block0Writable = 0;
    for (int i = 0; i < 16; ++i) {
        a::Sector s;
        s.index = i;
        s.keyA = s.keyB = {osc::mfc::transportKey(), osc::tagkeys::Source::Transport};
        s.access = osc::Bytes("\xFF\x07\x80", 3);
        s.gpb = 0x69;
        c.sectors.push_back(s);
    }
    return c;
}

void TestCoreLib::tagResetFlow()
{
    using Flow = osc::tagreset::Flow;
    using Do = osc::FlowNext::Kind;
    QCOMPARE(Flow::mode().render(), std::string("Reset"));
    Flow f;
    f.start("3a1c6dae");
    QVERIFY(f.check(blankClassic()).empty());
    QVERIFY(f.plan().possible());
    osc::FlowNext n = f.cleared();
    QVERIFY(n.kind == Do::Ask);
    QCOMPARE(n.question.id, std::string("reset"));
    QVERIFY(n.question.kind == osc::Question::Kind::Warning);
    QCOMPARE(n.question.title.render(), std::string("Reset tag"));
    QCOMPARE(n.question.text.render(),
             std::string("Erases all data on the tag and sets its keys back to delivery state.\n\nThe UID stays."));
    QCOMPARE(n.question.acceptText.render(), std::string("Reset"));
    QVERIFY(n.question.checkText.isEmpty());
    n = f.answered(true);
    QVERIFY(n.kind == Do::Run);
    QCOMPARE(n.logStarted.size(), size_t(2));
    QCOMPARE(n.logStarted[0].render(), std::string("Resetting tag 3A1C6DAE ..."));
    QCOMPARE(n.logStarted[1].render(), osc::gate::keepTagHint().render());
    n = f.ended(true, {});
    QVERIFY(n.kind == Do::Finished && n.code.empty());
    QCOMPARE(n.message.render(), std::string("Tag reset."));
    QVERIFY(f.ended(true, {}).kind == Do::Failed); // only once
    // Stopped halfway
    f.start({});
    f.check(blankClassic());
    f.cleared();
    f.answered(true);
    n = f.ended(false, osc::Text("", "Gone %1."));
    QVERIFY(n.kind == Do::Failed);
    QCOMPARE(n.code, std::string("reset_failed"));
    QCOMPARE(n.message.render(), std::string("Reset of tag 3A1C6DAE stopped: Gone %1. Place the tag again and repeat "
                                             "the reset to continue."));
    // Nothing written: the reason itself
    for (const auto &[code, end, text] : {std::tuple{"tag_mismatch", "tag_mismatch", "The tag changed after the check; nothing written."},
                                          std::tuple{"no_tag", "no_tag", "The tag changed after the check; nothing written."},
                                          std::tuple{"several_tags", "several_tags", "Several tags on the reader. Leave only one."},
                                          std::tuple{"no_reader", "no_reader", "Gone."},
                                          std::tuple{"auth_failed", "auth_failed", "Gone."},
                                          std::tuple{"no_answer", "no_answer", "Gone."},
                                          std::tuple{"busy", "busy", "Gone."},
                                          std::tuple{"write_failed", "reset_failed", "Reset of tag 3A1C6DAE stopped: Gone. Place the tag "
                                                                                     "again and repeat the reset to continue."}}) {
        f.start({});
        f.check(blankClassic());
        f.cleared();
        f.answered(true);
        n = f.ended(false, osc::Text("", "Gone."), code);
        QCOMPARE(n.code, std::string(end));
        QCOMPARE(n.message.render(), std::string(text));
    }
    // Perhaps an original: stronger question, two lines each
    osc::taganalysis::Report bambu = blankClassic();
    bambu.content = osc::taganalysis::Content::Bambu;
    f.start({});
    QVERIFY(f.check(bambu).empty());
    n = f.cleared();
    QCOMPARE(n.question.id, std::string("reset-unrecoverable"));
    QCOMPARE(n.question.checkText.render(), std::string("I know what I am doing and want to erase this tag."));
    QVERIFY(n.question.text.render().find("only its own saved data can turn it back into a Bambu tag.") != std::string::npos);
    // Original or clone unknown, also without probe
    for (const int writable : {-1, 0}) {
        bambu.block0Writable = writable;
        f.start({});
        QVERIFY(f.check(bambu).empty());
        n = f.cleared();
        QCOMPARE(n.question.id, std::string("reset-unrecoverable"));
        QVERIFY(n.question.text.render().find("If this is an original Bambu Lab tag or a clone on a FUID or UFUID tag, ")
                != std::string::npos);
    }
    // Block 0 writable: surely a clone
    bambu.block0Writable = 1;
    f.start({});
    QVERIFY(f.check(bambu).empty());
    n = f.cleared();
    QCOMPARE(n.question.id, std::string("reset"));
    QVERIFY(n.question.checkText.isEmpty());
    QVERIFY(n.question.text.render().find("original") == std::string::npos);
}

// Offered only if the mode could write then
void TestCoreLib::gateOffersReset()
{
    using Meaning = osc::Text::Meaning;
    namespace a = osc::taganalysis;
    a::Report r = blankClassic();
    const auto offered = [&r](const char *mode) {
        return osc::gate::decide(mode, r, {osc::Text("", "No.")}).reset.possible();
    };
    QVERIFY(offered("OpenSpool"));
    QVERIFY(offered("Bambu Lab"));
    // One reason that stays is enough
    for (const Meaning meaning : {Meaning::None, Meaning::PasswordUnknown, Meaning::NotProtected, Meaning::Stays}) {
        const bool helps = meaning == Meaning::None || meaning == Meaning::PasswordUnknown;
        const osc::gate::Verdict v =
            osc::gate::decide("OpenSpool", r, {osc::Text("", "No."), osc::Text("", "Never.").as(meaning)});
        QCOMPARE(v.reset.possible(), helps);
        QCOMPARE(v.message.render(), std::string("OpenSpool: nothing written. No. Never."));
    }
    QVERIFY(!offered("TigerTag"));
    QVERIFY(!offered("OpenPrintTag"));
    r.identity.type = "MIFARE_MINI";
    QVERIFY(osc::tagreset::plan(r).possible());
    QVERIFY(!offered("OpenSpool") && !offered("Bambu Lab"));
    r = tigerReport(osc::Bytes(144, '\x01')); // NTAG213
    r.identity.getver = hex("0004040201000F03");
    QVERIFY(offered("OpenSpool") && offered("TigerTag"));
    QVERIFY(!offered("OpenPrintTag") && !offered("Bambu Lab"));
    // Wrong SAK: the reset makes it Classic 1K
    r = a::Report();
    r.family = a::Family::Other;
    r.identity.uid = "11223344";
    r.identity.magicChecked = true;
    r.wrongTypeBlock0 = hex("11223344441802000000000000000000");
    r.wrongTypeKey = osc::mfc::transportKey();
    r.block0Writable = 1;
    QVERIFY(offered("OpenSpool"));
    QVERIFY(!offered("TigerTag") && !offered("OpenPrintTag"));
}

// Reasons that no reset removes
void TestCoreLib::reasonsThatStay()
{
    namespace a = osc::taganalysis;
    namespace w = osc::writecheck;
    using Meaning = osc::Text::Meaning;
    using osc::TagProtection;
    const osc::Bytes small(20, 'x'), large(150, 'x'), huge(1000, 'x');
    const auto isSo = [](const std::vector<osc::Text> &list, Meaning meaning) {
        return list.size() == 1 && list[0].meaning() == meaning;
    };
    a::Report r;
    r.family = a::Family::Ntag;
    r.identity.uid = "04A1B2C3D4E5F6";
    r.ntag = {"04A1B2C3D4E5F6", "NTAG213", 45, hex("E1101200"), osc::Bytes(5, '\0'), 0xFF, 0, osc::Bytes(144, '\0')};
    QVERIFY(w::openSpool(r, small).empty());
    QVERIFY(isSo(w::openSpool(r, large), Meaning::Stays));
    r.ntag.cc = hex("E1201200"); // NDEF version 2
    QVERIFY(isSo(w::openSpool(r, small), Meaning::Stays));
    r.ntag.cc = hex("AA101200");
    QVERIFY(isSo(w::openSpool(r, small), Meaning::Stays));
    r.ntag.cc = hex("E1101200");
    r.ntag.access = 0x40; // configuration locked
    QVERIFY(isSo(w::openSpool(r, small, TagProtection::Password), Meaning::Stays));
    r.ntag.auth0 = 4;
    QVERIFY(isSo(w::openSpoolUnprotect(r), Meaning::Stays));
    r = blankClassic();
    for (a::Sector &s : r.sectors)
        s.kind = a::SectorKind::Transport;
    QVERIFY(w::openSpool(r, large).empty());
    QVERIFY(isSo(w::openSpool(r, huge), Meaning::Stays));
    r.content = a::Content::Bambu;
    QVERIFY(isSo(w::openSpool(r, huge), Meaning::None)); // a reset comes first
    r.content = a::Content::Empty;
    r.identity.magicChecked = true;
    for (const char *magic : {"gen1a", "gen1b", "gen3", "gdm"}) {
        r.identity.magic = {magic};
        QVERIFY2(isSo(w::bambuClone(r), Meaning::Stays), magic);
    }
    // The probe opens sector 0 only while empty
    r.identity.magic.clear();
    QVERIFY(isSo(w::bambuClone(r), Meaning::Stays));
    QCOMPARE(w::bambuClone(r)[0].render(), std::string("The UID of this tag cannot be changed."));
    // The probe of block 0 got no answer
    r.block0Writable = -1;
    QVERIFY(isSo(w::bambuClone(r), Meaning::Stays)); // empty: no reset helps
    QCOMPARE(w::bambuClone(r)[0].render().find("OmniSpool could not check"), size_t(0));
    r.block0Writable = 0;
    r.identity.uid = "04A1B2C3D4E5F6"; // this reason is told as it is
    QVERIFY(isSo(w::bambuClone(r), Meaning::Stays));
    QCOMPARE(w::bambuClone(r)[0].render(), std::string("A Bambu Lab clone needs a tag with a 4-byte UID."));
    r.identity.uid = "3A1C6DAE";
    r.sectors[0].kind = a::SectorKind::Mad;
    QVERIFY(isSo(w::bambuClone(r), Meaning::None));
    r.sectors.clear();
    QVERIFY(isSo(w::bambuClone(r), Meaning::None));
}

void TestCoreLib::tagResetFlowRefuses()
{
    using Flow = osc::tagreset::Flow;
    using Do = osc::FlowNext::Kind;
    const auto isRefusal = [](const osc::FlowNext &n, const char *code, const std::string &message) {
        return n.kind == Do::Failed && n.code == code && n.message.render() == message;
    };
    Flow f;
    // Never out of order: no question, no reset
    QVERIFY(isRefusal(f.cleared(), "", ""));
    QVERIFY(isRefusal(f.answered(true), "", ""));
    QVERIFY(isRefusal(f.ended(true, {}), "", ""));
    f.check(blankClassic());
    QVERIFY(isRefusal(f.cleared(), "", "")); // not started
    f.start({});
    QVERIFY(isRefusal(f.cleared(), "", "")); // not checked yet
    QVERIFY(isRefusal(f.answered(true), "", ""));
    f.check(blankClassic());
    QVERIFY(isRefusal(f.answered(true), "", "")); // not asked yet
    QVERIFY(isRefusal(f.ended(true, {}), "", ""));
    QVERIFY(f.cleared().kind == Do::Ask);
    QVERIFY(isRefusal(f.answered(false), "declined", "Reset cancelled; the tag was not changed."));
    QVERIFY(isRefusal(f.answered(true), "", "")); // answered once
    // Analysis failed: the gate's code and text
    f.start({});
    QVERIFY(isRefusal(f.refused("no_tag", osc::Text("", "No tag.")), "no_tag", "No tag."));
    // Another tag than the hint was for
    f.start("11223344");
    const std::string other = "Tag 3A1C6DAE is on the reader instead of tag 11223344; nothing was reset.";
    const std::vector<osc::Text> reasons = f.check(blankClassic());
    QCOMPARE(reasons.size(), size_t(1));
    QCOMPARE(reasons[0].render(), other);
    QVERIFY(isRefusal(f.cleared(), "", ""));
    QVERIFY(isRefusal(f.refused("refused", osc::Text("", "Gate.")), "tag_mismatch", other));
    // Not possible: all reasons in one text
    osc::taganalysis::Report locked;
    locked.family = osc::taganalysis::Family::Ntag;
    locked.identity.uid = "04A1B2C3D4E5F6";
    locked.ntag.uid = locked.identity.uid;
    locked.ntag.type = "NTAG213";
    locked.ntag.pages = 45;
    locked.ntag.cc = hex("E110120F");
    locked.ntag.lock = hex("0F00000000");
    locked.ntag.data = osc::Bytes(144, '\0');
    f.start({});
    QCOMPARE(f.check(locked).size(), size_t(1));
    QVERIFY(isRefusal(f.cleared(), "", ""));
    QVERIFY(isRefusal(f.refused("refused", {}), "not_possible",
                      "Reset not possible: The tag is locked for good."));
    // The last check counts, also after the question
    f.start({});
    QVERIFY(f.check(blankClassic()).empty());
    QVERIFY(!f.check(locked).empty());
    QVERIFY(isRefusal(f.cleared(), "", ""));
    QVERIFY(f.check(blankClassic()).empty());
    QVERIFY(f.cleared().kind == Do::Ask);
    f.check(locked);
    QCOMPARE(f.answered(true).logStarted[0].render(), std::string("Resetting tag 3A1C6DAE ..."));
    // The refusal does not outlive a new start
    f.start({});
    QVERIFY(isRefusal(f.refused("no_answer", osc::Text("", "Silent.")), "no_answer", "Silent."));
    // The job did not start
    f.start({});
    f.check(blankClassic());
    f.cleared();
    f.answered(true);
    QVERIFY(isRefusal(f.notStarted(osc::Text("", "Busy.")), "busy", "Busy."));
    QVERIFY(isRefusal(f.ended(true, {}), "", ""));
}

// A board sends English; the app finds it
void TestCoreLib::firmwareAddress_data()
{
    QTest::addColumn<QString>("address");
    QTest::addColumn<bool>("good");
    QTest::newRow("latest release") << QString::fromStdString(osc::release::latest("esp32")) << true;
    QTest::newRow("own server") << u"http://192.168.1.5:8000/OmniSpool.ino.bin"_s << true;
    QTest::newRow("query before the end") << u"https://example.com/get?file=a.bin"_s << true;
    QTest::newRow("longest") << u"http://a/"_s + QString(187, u'b') + u".bin"_s << true;
    QTest::newRow("too long") << u"http://a/"_s + QString(188, u'b') + u".bin"_s << false;
    QTest::newRow("empty") << QString() << false;
    QTest::newRow("other file") << u"https://example.com/a.json"_s << false;
    QTest::newRow("only the end") << u".bin"_s << false;
    QTest::newRow("no scheme") << u"example.com/a.bin"_s << false;
    QTest::newRow("other scheme") << u"ftp://example.com/a.bin"_s << false;
    QTest::newRow("no host") << u"http:///a.bin"_s << false;
    QTest::newRow("only a port") << u"http://:80/a.bin"_s << false;
    QTest::newRow("no port") << u"http://192.0.2.7:/a.bin"_s << false;
    QTest::newRow("port 0") << u"http://192.0.2.7:0/a.bin"_s << false;
    QTest::newRow("highest port") << u"http://192.0.2.7:65535/a.bin"_s << true;
    QTest::newRow("port too high") << u"http://192.0.2.7:65536/a.bin"_s << false;
    QTest::newRow("two ports") << u"http://192.0.2.7:80:81/a.bin"_s << false;
    QTest::newRow("name with _") << u"http://my_nas:8000/a.bin"_s << true;
    QTest::newRow("user name") << u"http://me@example.com/a.bin"_s << false;
    QTest::newRow("space") << u"http://example.com/a b.bin"_s << false;
    QTest::newRow("line break") << u"http://example.com/a\r\nHost: b.bin"_s << false;
    QTest::newRow("umlaut") << u"http://example.com/\u00e4.bin"_s << false;
}

void TestCoreLib::firmwareAddress()
{
    QFETCH(QString, address);
    QFETCH(bool, good);
    QCOMPARE(osc::release::addressError(address.toStdString()).isEmpty(), good);
    if (good)
        QCOMPARE(QString::fromStdString(osc::release::description(address.toStdString())), address.chopped(4) + u".json"_s);
}

void TestCoreLib::firmwareOffer_data()
{
    QTest::addColumn<QByteArray>("json");
    QTest::addColumn<int>("version");
    QTest::addColumn<int>("size");
    QTest::addColumn<bool>("hashed");
    QTest::addColumn<QString>("error");
    const QByteArray hash(64, 'a');
    const QString damaged = u"The download is damaged. The firmware did not change."_s, other = u"The update is not for this device."_s;
    QTest::newRow("all") << QByteArray(R"({"mcu":"esp32","fw":43,"proto":22,"size":1318000,"sha256":")" + hash + R"("})") << 43 << 1318000 << true << QString();
    QTest::newRow("spaces") << QByteArray("\r\n{ \"mcu\" : \"esp32\",\n  \"fw\" : 43 ,\n \"size\" : 5 }\n") << 43 << 5 << false << QString();
    QTest::newRow("only the version") << R"({"fw":43})"_ba << 43 << 0 << false << QString();
    QTest::newRow("nothing told") << "{}"_ba << 0 << 0 << false << QString();
    QTest::newRow("no file") << QByteArray() << 0 << 0 << false << QString();
    QTest::newRow("a page") << "<!DOCTYPE html>\n<p>{\"fw\":43}"_ba << 0 << 0 << false << QString();
    QTest::newRow("cut off") << R"({"mcu":"esp32","fw":4)"_ba << 0 << 0 << false << QString();
    QTest::newRow("no numbers") << R"({"fw":"x","size":-5})"_ba << 0 << 0 << false << QString();
    QTest::newRow("numbers too large") << R"({"fw":4298007648,"size":4298007648})"_ba << 0 << 0 << false << QString();
    QTest::newRow("escaped") << R"({"mcu":"esp\u0033","fw":43})"_ba << 43 << 0 << false << QString();
    QTest::newRow("other board") << R"({"mcu":"esp32s3","fw":43})"_ba << 43 << 0 << false << other;
    QTest::newRow("fills the slot") << R"({"fw":43,"size":2031616})"_ba << 43 << 2031616 << false << QString();
    QTest::newRow("too large") << R"({"fw":43,"size":2031617})"_ba << 43 << 2031617 << false << u"The update is too large for this device."_s;
    QTest::newRow("short hash") << QByteArray(R"({"fw":43,"sha256":")" + hash.chopped(2) + R"("})") << 43 << 0 << false << damaged;
    QTest::newRow("hash not hex") << QByteArray(R"({"fw":43,"sha256":")" + QByteArray(64, 'x') + R"("})") << 43 << 0 << false << damaged;
}

void TestCoreLib::firmwareOffer()
{
    QFETCH(QByteArray, json);
    QFETCH(int, version);
    QFETCH(int, size);
    QFETCH(bool, hashed);
    QFETCH(QString, error);
    osc::release::Offer offer{7, 7, "old"};
    osc::Text problem;
    QCOMPARE(osc::release::readOffer(json.toStdString(), "esp32", 2031616, &offer, &problem), error.isEmpty());
    QCOMPARE(QString::fromStdString(problem.render()), error);
    QCOMPARE(offer.version, version);
    QCOMPARE(offer.size, std::uint32_t(size));
    if (error.isEmpty())
        QCOMPARE(offer.sha256, hashed ? osc::Bytes(32, '\xAA') : osc::Bytes());
}

void TestCoreLib::firmwareSentOn_data()
{
    QTest::addColumn<QString>("from");
    QTest::addColumn<QString>("to");
    QTest::addColumn<QString>("next");
    const QString git = u"https://github.com/a/b.bin"_s, own = u"http://192.0.2.7:8000/a/b.bin"_s;
    const auto row = [](const char *name, const QString &from, const QString &to, const QString &next) {
        QTest::newRow(name) << from << to << next;
    };
    for (const QString &good : {u"https://release-assets.githubusercontent.com/a?sig=b%2Bc&x=1"_s, u"https://example.com/a"_s})
        row(qPrintable(good), git, good, good);
    row("more protection", own, git, git);
    row("same protection", own, u"http://example.com/a"_s, u"http://example.com/a"_s);
    row("same host", own, u"/c?d=1"_s, u"http://192.0.2.7:8000/c?d=1"_s);
    row("less protection", git, u"http://github.com/a"_s, {});
    row("only a host", git, u"//example.com/a"_s, {});
    row("beside", git, u"c.bin"_s, {});
    row("user name", git, u"https://github.com@example.com/a"_s, {});
    row("back slash", git, u"https://example.com\\a"_s, {});
    row("line break", git, u"/a\r\nHost: b"_s, {});
    row("empty", git, {}, {});
    row("too long", git, u"https://github.com/"_s + QString(2000, u'a'), {});
}

void TestCoreLib::firmwareSentOn()
{
    QFETCH(QString, from);
    QFETCH(QString, to);
    QFETCH(QString, next);
    QCOMPARE(QString::fromStdString(osc::release::next(from.toStdString(), to.toStdString())), next);
}

void TestCoreLib::onlineTexts()
{
    using osc::Online;
    for (int i = 0; i < int(Online::Count); ++i) {
        const osc::Text text = osc::onlineText(Online(i));
        QVERIFY(!text.isEmpty());
        const bool open = std::string(text.source()).find("%1") != std::string::npos;
        for (const osc::Text &arg : {osc::Text("", "%1").arg(503), osc::onlineText(Online::HostNotFound),
                                     osc::onlineText(Online::TimedOut).arg(10)}) {
            const std::string english = open ? osc::Text(text).arg(arg).render() : text.render();
            const osc::Text again = osc::onlineText(english);
            QCOMPARE(again.source(), text.source());
            QCOMPARE(again.render(), english);
        }
    }
    // Both parts in the language of the user
    const osc::Text nested = osc::onlineText("The address cannot be reached: no answer within 10 seconds.");
    const auto marked = [](const char *context, const char *source) {
        return *context ? "<" + std::string(source) + ">" : std::string(source);
    };
    QCOMPARE(nested.render(marked), std::string("<The address cannot be reached: <no answer within 10 seconds>.>"));
    for (const char *other : {"", "%1", "Moon phase wrong", "The address cannot be reached: ",
                              "The address cannot be reached: .", "no answer within  second"})
        QCOMPARE(osc::onlineText(std::string(other)).render(), std::string(other));
    QCOMPARE(osc::errorText(object(R"({"code":"wifi_failed","message":"No Wi-Fi connection."})")).context(),
             osc::onlineText(Online::NotConnected).context());
    QCOMPARE(osc::errorText(object(R"({"code":"wifi_failed"})")).render(), std::string("wifi_failed"));
}

void TestCoreLib::wifiEntry()
{
    const std::string name(osc::MaxSsid, 'a'), shortest(osc::MinWifiPassword, 'b'), longest(osc::MaxWifiPassword, 'b');
    QVERIFY(osc::wifiEntryError(name, "").isEmpty());
    QVERIFY(osc::wifiEntryError(name, shortest).isEmpty());
    QVERIFY(osc::wifiEntryError(name, longest).isEmpty());
    QVERIFY(!osc::wifiEntryError("", shortest).isEmpty());
    QVERIFY(!osc::wifiEntryError(name + "a", shortest).isEmpty());
    QVERIFY(!osc::wifiEntryError(name, shortest.substr(1)).isEmpty());
    QVERIFY(!osc::wifiEntryError(name, longest + "b").isEmpty());
}

namespace db = osc::database;

void TestCoreLib::databaseNames()
{
    for (const db::Kind kind : db::Kinds) {
        db::Kind out = db::Kind::OpenSpool;
        QVERIFY(db::kindFrom(db::name(kind), &out));
        QCOMPARE(out, kind);
        const std::string file = std::string("originals/") + db::name(kind);
        QVERIFY(db::isDataFile(file + ".data") && db::isDataFile(file + ".index"));
    }
    db::Kind out = db::Kind::Bambu;
    for (const char *bad : {"", "OpenSpool", "all", "tigertag/"})
        QVERIFY(!db::kindFrom(bad, &out));
    QCOMPARE(out, db::Kind::Bambu);
    // Nothing else of the card
    for (const char *bad : {"", "originals/", "originals/bambu", "originals/.data", "originals/other.data", "originals/bambu.data.",
                            "originals/../bambu.data", "/originals/bambu.data", "bambu.data", "originals\\bambu.data",
                            "originals/bambu.data\n", "originals/BAMBU.data", "device-key.txt", "ca.pem", "bambu_scans/A1B2C3D4.json"})
        QVERIFY2(!db::isDataFile(bad), bad);
}

void TestCoreLib::databaseTimeLeft()
{
    db::TimeLeft left;
    left.start(100000);
    QVERIFY(left.text().isEmpty());
    left.update(1000, 100000, 101000); // too early
    QCOMPARE(left.seconds(), -1);
    left.update(0, 100000, 105000);
    left.update(5000, 0, 105000); // size unknown
    QVERIFY(left.text().isEmpty());
    left.update(50000, 100000, 110000);
    QCOMPARE(left.seconds(), 10);
    QCOMPARE(left.text().render(), std::string("about 10 s left"));
    left.update(46000, 100000, 110000);
    QCOMPARE(left.text().render(), std::string("about 15 s left"));
    left.update(99999, 100000, 120000);
    QCOMPARE(left.text().render(), std::string("about 5 s left"));
    left.update(100000, 100000, 120000);
    QCOMPARE(left.seconds(), 0);
    left.update(120000, 100000, 120000);
    QCOMPARE(left.seconds(), 0);
    left.update(10000, 100000, 107000); // 63 s
    QCOMPARE(left.text().render(), std::string("about 1 min left"));
    left.update(10000, 100000, 125000); // 225 s
    QCOMPARE(left.text().render(), std::string("about 4 min left"));
    left.update(1, std::size_t(4) * 1024 * 1024 * 1024 - 1, 1100000);
    QCOMPARE(left.seconds(), 86400);
    left.start(200000);
    QVERIFY(left.text().isEmpty());
}

QTEST_MAIN(TestCoreLib)
#include "tst_corelib.moc"

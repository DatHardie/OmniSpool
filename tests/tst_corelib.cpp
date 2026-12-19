#include "core/corebridge.h"

#include <QMessageAuthenticationCode>
#include <QScopeGuard>
#include <QTest>
#include <QTranslator>

#include <type_traits>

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

osc::Bytes hex(const char *text)
{
    osc::Bytes b;
    if (!osc::fromHex(text, &b))
        qFatal("bad test hex: %s", text);
    return b;
}

} // namespace

class TestCoreLib : public QObject
{
    Q_OBJECT

private slots:
    void hexValid();
    void hexInvalid_data();
    void hexInvalid();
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
    void textNested();
    void mfcAccess();
    void mfcLayoutAndMad();
    void mfcPlanErrors();
    void ntagPlan();
    void type5Parse();
    void hkdfRfc5869_data();
    void hkdfRfc5869();
    void hkdfLimits();
    void bambuDump();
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
    // Chained on a temporary: a value, not a reference
    static_assert(std::is_same_v<decltype(OSC_TR("a", "b").arg(1)), osc::Text>);
    static_assert(std::is_same_v<decltype(OSC_TR("a", "b").arg("x").arg(2)), osc::Text>);
    static_assert(std::is_same_v<decltype(t.arg(1)), osc::Text &>);
    const osc::Text &kept = OSC_TR("tst_corelib", "%1/%2").arg("x").arg(2);
    QCOMPARE(kept.render(), std::string("x/2"));
    QCOMPARE(kept.args(), list({"x", "2"}));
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
    // Short record up to 255 bytes, then 4-byte length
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
    namespace n = osc::ndef;
    QCOMPARE(osc::toHex(n::wrapTlv("AB")), std::string("03024142FE"));
    // One length byte up to 254, then FF and two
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
    tag.cc = hex("E1203E00");
    QCOMPARE(n::planWrite(tag, "x").error.render(), std::string("Unsupported NDEF version in the capability container (E1203E00)."));
    tag.type = "NTAG2xx";
    QCOMPARE(n::planWrite(tag, "x").error.render(), std::string("Unexpected answer from the reader (NTAG data)."));
    QVERIFY(n::defaultCc("NTAG2xx").empty());
}

void TestCoreLib::type5Parse()
{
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
    const std::string before = noHook.toHex();
    QCOMPARE(noHook.addDerivedKeys(osc::HmacSha256()), 0);
    QCOMPARE(noHook.toHex(), before);
    QVERIFY(d.blockHex(65).empty());
    QVERIFY(d.text(1 << 30).empty());
    QCOMPARE(b::Dump().colorRgba(), std::string("#"));
    QVERIFY(b::Dump().text(0).empty());
    // UIDs fold ASCII only
    QVERIFY(!b::Dump::sameClone(b::Dump{"\xC3\x84", d.data}, b::Dump{"\xC3\xA4", d.data}));
    b::Dump badUid = b::Dump::fromHexBlocks("0G", blocks);
    QCOMPARE(badUid.addDerivedKeys(hmac), 0);
}

QTEST_MAIN(TestCoreLib)
#include "tst_corelib.moc"

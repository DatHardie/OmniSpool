#include "core/corebridge.h"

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

QTEST_MAIN(TestCoreLib)
#include "tst_corelib.moc"

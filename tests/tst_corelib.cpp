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

QTEST_MAIN(TestCoreLib)
#include "tst_corelib.moc"

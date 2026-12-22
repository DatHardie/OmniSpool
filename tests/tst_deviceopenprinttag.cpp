#include "deviceopenprinttag.h"
#include "core/openprinttag.h"

#include <OsdOpenPrintTag.h>

#include <QFile>
#include <QtTest>

using namespace Qt::StringLiterals;

// OpenPrintTag tables of the display boards
class TestDeviceOpenPrintTag : public QObject
{
    Q_OBJECT

private slots:
    void tableIsCurrent();
    void sameAsTheApp();
    void generatorRefuses();
};

void TestDeviceOpenPrintTag::tableIsCurrent()
{
    const QString file = QStringLiteral(OMNISPOOL_SOURCE_DIR)
                         + u"/firmware/libraries/OmniSpoolDevice/src/data/OsdOpenPrintTagData.cpp"_s;
    QString error;
    const opt::Spec &spec = opt::Spec::shipped();
    const QByteArray table = deviceopenprinttag::generate(spec.core(), spec.source(), &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    if (qEnvironmentVariableIntValue("OMNISPOOL_UPDATE_DEVICE_OPENPRINTTAG") == 1) {
        QFile out(file);
        QVERIFY(out.open(QIODevice::WriteOnly | QIODevice::Truncate));
        QCOMPARE(out.write(table), table.size());
        return;
    }
    QFile in(file);
    QVERIFY(in.open(QIODevice::ReadOnly | QIODevice::Text)); // CRLF checkouts
    QVERIFY2(in.readAll() == table,
             "OsdOpenPrintTagData.cpp is stale: cmake --build build --target update_device_openprinttag");
}

void TestDeviceOpenPrintTag::sameAsTheApp()
{
    const osc::opt::Spec &app = opt::Spec::shipped().core();
    const osc::opt::Spec &device = osd::openprinttag::shipped();
    int fields = 0;
    for (const osc::opt::Region region : osc::opt::AllRegions) {
        const std::vector<osc::opt::Field> &a = app.fields[int(region)], &d = device.fields[int(region)];
        QCOMPARE(d.size(), a.size());
        for (size_t i = 0; i < a.size(); ++i, ++fields) {
            QCOMPARE(d[i].key, a[i].key);
            QCOMPARE(d[i].name, a[i].name);
            QCOMPARE(d[i].type, a[i].type);
            QCOMPARE(d[i].recommended, a[i].recommended);
            QCOMPARE(d[i].maxLength, a[i].maxLength);
            QVERIFY(d[i].min == a[i].min);
            QVERIFY(d[i].max == a[i].max);
            QCOMPARE(d[i].enumName, a[i].enumName);
        }
    }
    QVERIFY(fields > 20);
    QCOMPARE(device.enums.size(), app.enums.size());
    for (const auto &[name, items] : app.enums) {
        const std::vector<osc::opt::Item> &d = device.items(name);
        QCOMPARE(d.size(), items.size());
        for (size_t i = 0; i < items.size(); ++i) {
            QCOMPARE(d[i].key, items[i].key);
            QCOMPARE(d[i].name, items[i].name);
            QVERIFY(d[i].implies == items[i].implies);
        }
    }
}

void TestDeviceOpenPrintTag::generatorRefuses()
{
    QString error;
    QVERIFY(deviceopenprinttag::generate({}, {}, &error).isEmpty());
    QVERIFY(!error.isEmpty());
    osc::opt::Spec spec;
    osc::opt::Field field;
    field.key = 1;
    field.name = "a \"b\"";
    field.min = 0.1;
    spec.fields[1] = {field};
    spec.enums["list"] = {{1, "x", {"y", "z"}}};
    const QByteArray table = deviceopenprinttag::generate(spec, u"s"_s, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY2(table.contains("{Region::Main, 1, \"a \\\"b\\\"\", Type::Int, false, 0, 0.10000000000000001, None, \"\"}"),
             table.constData());
    spec.enums["list"] = {{1, "x", {"y", "z", "w"}}};
    QVERIFY(deviceopenprinttag::generate(spec, {}, &error).isEmpty());
    QVERIFY(!error.isEmpty());
    spec.enums["list"] = {{1, "x", {}}};
    spec.fields[1].front().key = -1;
    QVERIFY(deviceopenprinttag::generate(spec, {}, &error).isEmpty());
    QVERIFY(!error.isEmpty());
}

QTEST_GUILESS_MAIN(TestDeviceOpenPrintTag)
#include "tst_deviceopenprinttag.moc"

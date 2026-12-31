#include "core/filamentdb.h"
#include "core/ndef.h"
#include "core/ntag.h"
#include "core/openspool.h"
#include "core/spooltag.h"
#include "core/tagprotection.h"
#include "qtcore.h"
#include "realoriginals.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <QTest>

using namespace Qt::StringLiterals;

class TestOpenSpool : public QObject
{
    Q_OBJECT

private slots:
    void ndefRoundTripShortAndLong();
    void ndefDecodeRejectsBrokenMessages_data();
    void ndefDecodeRejectsBrokenMessages();
    void tlvWrapAndFind();
    void tlvFindHandlesOtherTlvs_data();
    void tlvFindHandlesOtherTlvs();
    void tagInfoFromResponse();
    void tagProtectionAndCapacity();
    void planWriteFormattedAndBlank();
    void planWriteRejects_data();
    void planWriteRejects();
    void planWriteCapacityBoundary();
    void typeForMaterial_data();
    void typeForMaterial();
    void typeFitsMaterial_data();
    void typeFitsMaterial();
    void materialForType_data();
    void materialForType();
    void typesOfBundledMaterials();
    void spoolFilledFromList();
    void defaultTemperatures();
    void normalizeHex_data();
    void normalizeHex();
    void previewKeepsInvalidColor();
    void validate_data();
    void validate();
    void jsonFieldsAndRoundTrip();
    void readsSpecExampleAndNumbers();
    void fromNdefRejects_data();
    void fromNdefRejects();

private:
    static QJsonObject response(const QString &type, const QByteArray &cc, const QByteArray &lock,
                                int auth0, int dataBytes);
    static OpenSpoolData sample();
};

QJsonObject TestOpenSpool::response(const QString &type, const QByteArray &cc,
                                    const QByteArray &lock, int auth0, int dataBytes)
{
    const int pages = type == "NTAG213"_L1 ? 45 : type == "NTAG215"_L1 ? 135 : 231;
    return {{u"status"_s, u"ok"_s},
            {u"uid"_s, u"04A1B2C3D4E5F6"_s},
            {u"type"_s, u"ULTRALIGHT_NTAG"_s},
            {u"model"_s, type},
            {u"pages"_s, pages},
            {u"cc"_s, QString::fromLatin1(cc.toHex())},
            {u"lock"_s, QString::fromLatin1(lock.toHex())},
            {u"auth0"_s, auth0},
            {u"access"_s, 0},
            {u"data"_s, QString::fromLatin1(QByteArray(dataBytes, '\0').toHex())}};
}

OpenSpoolData TestOpenSpool::sample()
{
    OpenSpoolData d;
    d.type = u"PLA"_s;
    d.brand = u"Generic"_s;
    d.colorHex = u"#ffaabb"_s;
    d.minTemp = 220;
    d.maxTemp = 240;
    return d;
}

void TestOpenSpool::ndefRoundTripShortAndLong()
{
    const ndef::Record shortRec{ndef::TnfMimeMedia, "application/json"_ba, "{}"_ba};
    const QByteArray msg = ndef::encodeMessage({shortRec});
    // MB|ME|SR|TNF=2, type length 16, payload 2
    QCOMPARE(msg.left(3), QByteArray::fromHex("D21002"));
    bool ok = false;
    QList<ndef::Record> back = ndef::decodeMessage(msg, &ok);
    QVERIFY(ok);
    QCOMPARE(back.size(), 1);
    QCOMPARE(back.first().type, shortRec.type);
    QCOMPARE(back.first().payload, shortRec.payload);

    const ndef::Record longRec{ndef::TnfMimeMedia, "a/b"_ba, QByteArray(300, 'x')};
    const QByteArray longMsg = ndef::encodeMessage({longRec, shortRec});
    QCOMPARE(quint8(longMsg.at(0)), quint8(0x82)); // MB, no SR, TNF 2
    QCOMPARE(longMsg.mid(2, 4), QByteArray::fromHex("0000012C"));
    back = ndef::decodeMessage(longMsg, &ok);
    QVERIFY(ok);
    QCOMPARE(back.size(), 2);
    QCOMPARE(back.at(0).payload.size(), 300);
    QCOMPARE(back.at(1).payload, "{}"_ba);
}

void TestOpenSpool::ndefDecodeRejectsBrokenMessages_data()
{
    QTest::addColumn<QByteArray>("message");
    QTest::newRow("empty") << QByteArray();
    QTest::newRow("header only") << QByteArray::fromHex("D2");
    QTest::newRow("payload too short") << QByteArray::fromHex("D2010578") + "ab";
    QTest::newRow("chunked") << QByteArray::fromHex("F2010178") + "a";
    QTest::newRow("no message end") << QByteArray::fromHex("92010178") + "a";
    QTest::newRow("trailing bytes") << QByteArray::fromHex("D2010178") + "aXX";
    QTest::newRow("long length truncated") << QByteArray::fromHex("C201000001");
}

void TestOpenSpool::ndefDecodeRejectsBrokenMessages()
{
    QFETCH(QByteArray, message);
    bool ok = true;
    QVERIFY(ndef::decodeMessage(message, &ok).isEmpty());
    QVERIFY(!ok);
}

void TestOpenSpool::tlvWrapAndFind()
{
    const QByteArray shortMsg(10, 'a');
    QCOMPARE(ndef::wrapTlv(shortMsg), QByteArray::fromHex("030A") + shortMsg + QByteArray::fromHex("FE"));
    const QByteArray longMsg(300, 'b');
    const QByteArray tlv = ndef::wrapTlv(longMsg);
    QCOMPARE(tlv.left(4), QByteArray::fromHex("03FF012C"));
    QCOMPARE(tlv.size(), 4 + 300 + 1);
    bool found = false;
    QCOMPARE(ndef::findTlvMessage(tlv + QByteArray(8, '\0'), &found), longMsg);
    QVERIFY(found);
}

void TestOpenSpool::tlvFindHandlesOtherTlvs_data()
{
    QTest::addColumn<QByteArray>("area");
    QTest::addColumn<bool>("found");
    QTest::addColumn<QByteArray>("message");
    // Empty NDEF TLV (NTAG data sheet Table 6)
    QTest::newRow("NTAG215 delivery") << QByteArray::fromHex("0300FE00") << true << QByteArray();
    // NTAG213: Lock Control TLV before NDEF (Table 5)
    QTest::newRow("NTAG213 delivery") << QByteArray::fromHex("0103A00C340300FE") << true << QByteArray();
    QTest::newRow("null padding") << QByteArray::fromHex("0000000302ABCDFE") << true
                                  << QByteArray::fromHex("ABCD");
    QTest::newRow("terminator first") << QByteArray::fromHex("FE0302ABCD") << false << QByteArray();
    QTest::newRow("length too long") << QByteArray::fromHex("0309ABCD") << false << QByteArray();
    QTest::newRow("three byte length truncated") << QByteArray::fromHex("03FF01") << false
                                                 << QByteArray();
    QTest::newRow("all zero") << QByteArray(16, '\0') << false << QByteArray();
}

void TestOpenSpool::tlvFindHandlesOtherTlvs()
{
    QFETCH(QByteArray, area);
    QFETCH(bool, found);
    QFETCH(QByteArray, message);
    bool f = !found;
    QCOMPARE(ndef::findTlvMessage(area, &f), message);
    QCOMPARE(f, found);
}

void TestOpenSpool::tagInfoFromResponse()
{
    const ntag::TagInfo t = ntag::fromResponse(
        response(u"NTAG215"_s, QByteArray::fromHex("E1103E00"), QByteArray(5, '\0'), 255, 504));
    QVERIFY(t.isValid());
    QCOMPARE(t.uid, u"04A1B2C3D4E5F6"_s);
    QCOMPARE(t.pages, 135);
    QCOMPARE(t.data.size(), 504);
    QVERIFY(t.isFormatted());

    QJsonObject wrong = response(u"NTAG215"_s, QByteArray::fromHex("E1103E00"),
                                 QByteArray(5, '\0'), 255, 504);
    wrong.insert(u"status"_s, u"error"_s);
    QVERIFY(!ntag::fromResponse(wrong).isValid());
    // Success of another command: no NTAG data
    QVERIFY(!ntag::fromResponse({{u"status"_s, u"ok"_s}, {u"uid"_s, u"04A1B2C3D4E5F6"_s}}).isValid());
    QVERIFY(!ntag::fromResponse(response(u"MIFARE_1K"_s, QByteArray::fromHex("E1103E00"),
                                         QByteArray(5, '\0'), 255, 504))
                 .isValid());
    QVERIFY(!ntag::fromResponse(response(u"NTAG215"_s, QByteArray::fromHex("E110"),
                                         QByteArray(5, '\0'), 255, 504))
                 .isValid());
    QVERIFY(!ntag::fromResponse(response(u"NTAG215"_s, QByteArray::fromHex("E1103E00"),
                                         QByteArray(5, '\0'), 255, 0))
                 .isValid());
}

void TestOpenSpool::tagProtectionAndCapacity()
{
    const QStringList names{u"keep"_s, u"none"_s, u"password"_s, u"lock"_s}; // interface of the CLI
    const TagProtection all[] = {TagProtection::Keep, TagProtection::None, TagProtection::Password,
                                 TagProtection::Lock};
    for (int i = 0; i < 4; ++i) {
        QCOMPARE(protectionName(all[i]), names.at(i));
        QVERIFY(protectionFromName(names.at(i)) == all[i]);
    }
    for (const QString &name : {u""_s, u"Lock"_s, u"locked"_s})
        QVERIFY(!protectionFromName(name));
    const QByteArray noLock(5, '\0');
    auto info = [&](const QString &type, const char *cc, const QByteArray &lock, int auth0) {
        const int bytes = type == "NTAG213"_L1 ? 144 : type == "NTAG215"_L1 ? 504 : 888;
        return ntag::fromResponse(response(type, QByteArray::fromHex(cc), lock, auth0, bytes));
    };
    QCOMPARE(info(u"NTAG213"_s, "E1101200", noLock, 255).ndefCapacity(), 144);
    QCOMPARE(info(u"NTAG215"_s, "E1103E00", noLock, 255).ndefCapacity(), 496);
    QCOMPARE(info(u"NTAG216"_s, "E1106D00", noLock, 255).ndefCapacity(), 872);
    QCOMPARE(info(u"NTAG215"_s, "00000000", noLock, 255).ndefCapacity(), 496);

    QVERIFY(!info(u"NTAG215"_s, "E1103E00", noLock, 255).isPasswordProtected());
    QVERIFY(!info(u"NTAG215"_s, "E1103E00", noLock, 135).isPasswordProtected());
    QVERIFY(info(u"NTAG215"_s, "E1103E00", noLock, 134).isPasswordProtected());
    QVERIFY(info(u"NTAG215"_s, "E1103E00", noLock, 2).isPasswordProtected());

    QVERIFY(!info(u"NTAG215"_s, "E1103E00", noLock, 255).isReadOnly());
    QVERIFY(info(u"NTAG215"_s, "E1103E0F", noLock, 255).isReadOnly());
    QVERIFY(info(u"NTAG215"_s, "E1103E00", QByteArray::fromHex("0000000001"), 255).isReadOnly());
    QVERIFY(info(u"NTAG215"_s, "E1103E00", QByteArray::fromHex("0100000000"), 255).isReadOnly());
}

void TestOpenSpool::planWriteFormattedAndBlank()
{
    const QByteArray message = openspool::toNdefMessage(sample());
    const QByteArray tlv = ndef::wrapTlv(message);

    ntag::TagInfo formatted = ntag::fromResponse(
        response(u"NTAG215"_s, QByteArray::fromHex("E1103E00"), QByteArray(5, '\0'), 255, 504));
    ntag::WritePlan plan = ntag::planWrite(formatted, message);
    QVERIFY2(plan.error.isEmpty(), qPrintable(plan.error));
    QCOMPARE(plan.startPage, 4);
    QCOMPARE(plan.bytes.left(tlv.size()), tlv);
    QCOMPARE(plan.bytes.size() % 4, 0);
    QVERIFY(plan.bytes.size() - tlv.size() < 4);

    ntag::TagInfo blank = ntag::fromResponse(
        response(u"NTAG216"_s, QByteArray(4, '\0'), QByteArray(5, '\0'), 255, 888));
    plan = ntag::planWrite(blank, message);
    QVERIFY2(plan.error.isEmpty(), qPrintable(plan.error));
    QCOMPARE(plan.startPage, 3);
    QCOMPARE(plan.bytes.left(4), QByteArray::fromHex("E1106D00"));
    QCOMPARE(plan.bytes.mid(4, tlv.size()), tlv);
}

void TestOpenSpool::planWriteRejects_data()
{
    QTest::addColumn<QString>("type");
    QTest::addColumn<QByteArray>("cc");
    QTest::addColumn<QByteArray>("lock");
    QTest::addColumn<QString>("errorPart");
    const QByteArray noLock(5, '\0');
    QTest::newRow("read-only CC") << u"NTAG215"_s << QByteArray::fromHex("E1103E0F") << noLock
                                  << u"locked"_s;
    QTest::newRow("lock bits") << u"NTAG215"_s << QByteArray::fromHex("E1103E00")
                               << QByteArray::fromHex("00FF000000") << u"locked"_s;
    QTest::newRow("NDEF version 2") << u"NTAG215"_s << QByteArray::fromHex("E1203E00") << noLock
                                    << u"Unsupported NDEF version"_s;
    QTest::newRow("foreign CC") << u"NTAG215"_s << QByteArray::fromHex("AABBCC00") << noLock
                                << u"not NDEF formatted"_s;
    QTest::newRow("unknown type") << u"NTAG210"_s << QByteArray::fromHex("E1100600") << noLock
                                  << u"Unexpected answer"_s;
}

void TestOpenSpool::planWriteRejects()
{
    QFETCH(QString, type);
    QFETCH(QByteArray, cc);
    QFETCH(QByteArray, lock);
    QFETCH(QString, errorPart);
    const ntag::TagInfo t = ntag::fromResponse(response(type, cc, lock, 255, 504));
    const ntag::WritePlan plan = ntag::planWrite(t, openspool::toNdefMessage(sample()));
    QVERIFY2(plan.error.contains(errorPart), qPrintable(plan.error));
    QVERIFY(plan.bytes.isEmpty());
}

void TestOpenSpool::planWriteCapacityBoundary()
{
    const ntag::TagInfo t = ntag::fromResponse(
        response(u"NTAG213"_s, QByteArray::fromHex("E1101200"), QByteArray(5, '\0'), 255, 144));
    // TLV adds 3 bytes: 03, length, FE
    const QByteArray fits(144 - 3, 'x');
    QVERIFY(ntag::planWrite(t, fits).error.isEmpty());
    QCOMPARE(ntag::planWrite(t, fits).bytes.size(), 144);
    const ntag::WritePlan tooBig = ntag::planWrite(t, fits + 'x');
    QVERIFY2(tooBig.error.contains(u"145"_s) && tooBig.error.contains(u"144"_s),
             qPrintable(tooBig.error));
    QVERIFY(tooBig.bytes.isEmpty());
}

void TestOpenSpool::typeForMaterial_data()
{
    QTest::addColumn<QString>("material");
    QTest::addColumn<QString>("type");
    QTest::newRow("exact") << u"PETG"_s << u"PETG"_s;
    QTest::newRow("lower case") << u"pla"_s << u"PLA"_s;
    QTest::newRow("plus") << u"PLA+"_s << u"PLA"_s;
    QTest::newRow("plus suffix") << u"ABS+MATTE"_s << u"ABS"_s;
    QTest::newRow("plus fiber") << u"ABS+GF20"_s << u"ABS-GF"_s;
    QTest::newRow("shore") << u"TPU-95A"_s << u"TPU"_s;
    QTest::newRow("nylon digits") << u"PA12-CF15"_s << u"PA-CF"_s;
    QTest::newRow("PA6 kept") << u"PA6-CF20"_s << u"PA6-CF"_s;
    QTest::newRow("PA6 glass") << u"PA6-GF25"_s << u"PA-GF"_s;
    QTest::newRow("fiber unknown") << u"PC-CF"_s << u"PC"_s;
    QTest::newRow("PPS glass") << u"PPS-GF20"_s << u"PPS"_s;
    QTest::newRow("PA12") << u"PA12"_s << u"PA"_s;
    QTest::newRow("unknown") << u"PEEK"_s << QString();
    QTest::newRow("brand name") << u"EASYASA"_s << QString();
    QTest::newRow("type in second word") << u"Flexible (TPU)"_s << u"TPU"_s;
    QTest::newRow("silk word") << u"Silk PLA"_s << u"PLA"_s;
    QTest::newRow("variant word") << u"PLA Aero"_s << u"PLA-AERO"_s;
    QTest::newRow("AMS word") << u"TPU AMS"_s << u"TPU-AMS"_s;
    QTest::newRow("fiber after space") << u"PA6 CF"_s << u"PA6-CF"_s;
    QTest::newRow("fiber word later") << u"PETG HF CF10"_s << u"PETG-CF"_s;
    QTest::newRow("additive") << u"PLA+WOOD"_s << u"PLA"_s;
    QTest::newRow("blend") << u"PC+ABS"_s << QString();
    QTest::newRow("blend unknown part") << u"PC+PBT"_s << u"PC"_s;
    QTest::newRow("no suffix guessing") << u"TPE"_s << QString();
    QTest::newRow("digits only") << u"2 CF"_s << QString();
    QTest::newRow("symbols only") << u"+-/"_s << QString();
    QTest::newRow("empty") << QString() << QString();
}

void TestOpenSpool::typeForMaterial()
{
    QFETCH(QString, material);
    QFETCH(QString, type);
    QCOMPARE(openspool::typeForMaterial(material), type);
    if (!type.isEmpty())
        QVERIFY(openspool::filamentTypes().contains(type));
}

void TestOpenSpool::typeFitsMaterial_data()
{
    QTest::addColumn<QString>("type");
    QTest::addColumn<QString>("material");
    QTest::addColumn<bool>("fits");
    QTest::newRow("same") << u"PLA"_s << u"PLA"_s << true;
    QTest::newRow("variant") << u"PLA-AERO"_s << u"PLA+"_s << true;
    QTest::newRow("AMS") << u"TPU-AMS"_s << u"TPU-95A"_s << true;
    QTest::newRow("fiber left out") << u"PLA"_s << u"PLA-CF"_s << true;
    QTest::newRow("PA6") << u"PA6-CF"_s << u"PA12-CF15"_s << true;
    QTest::newRow("lower case") << u"petg"_s << u"PETG-CF"_s << true;
    QTest::newRow("other family") << u"PETG"_s << u"PLA"_s << false;
    QTest::newRow("PET vs PETG") << u"PET-CF"_s << u"PETG"_s << false;
    QTest::newRow("PP vs PPS") << u"PP"_s << u"PPS-CF"_s << false;
    QTest::newRow("unknown material") << u"PETG"_s << u"PEEK"_s << true;
    QTest::newRow("blend") << u"ABS"_s << u"PC+ABS"_s << true;
    QTest::newRow("no material") << u"PETG"_s << QString() << true;
    QTest::newRow("no type") << QString() << u"PLA"_s << true;
}

void TestOpenSpool::typeFitsMaterial()
{
    QFETCH(QString, type);
    QFETCH(QString, material);
    QFETCH(bool, fits);
    QCOMPARE(openspool::typeFitsMaterial(type, material), fits);
}

void TestOpenSpool::materialForType_data()
{
    QTest::addColumn<QString>("type");
    QTest::addColumn<QStringList>("materials");
    QTest::addColumn<QString>("material");
    const QStringList list{u"Silk PLA"_s, u"PLA+"_s, u"PLA"_s, u"TPU-95A"_s, u"PETG-CF"_s, u"PEEK"_s};
    QTest::newRow("same name first") << u"PLA"_s << list << u"PLA"_s;
    QTest::newRow("lower case type") << u"pla"_s << list << u"PLA"_s;
    QTest::newRow("exact type") << u"PLA"_s << QStringList{u"Silk PLA"_s, u"PLA+"_s} << u"Silk PLA"_s;
    QTest::newRow("fiber exact") << u"PETG-CF"_s << list << u"PETG-CF"_s;
    QTest::newRow("same family") << u"TPU-AMS"_s << list << u"TPU-95A"_s;
    QTest::newRow("family for base type") << u"PETG"_s << list << u"PETG-CF"_s;
    QTest::newRow("none fits") << u"ABS"_s << list << QString();
    QTest::newRow("same name, no Bambu type") << u"PEEK"_s << QStringList{u"PEEK"_s} << u"PEEK"_s;
    QTest::newRow("empty list") << u"PLA"_s << QStringList() << QString();
    QTest::newRow("empty type") << QString() << list << QString();
}

void TestOpenSpool::materialForType()
{
    QFETCH(QString, type);
    QFETCH(QStringList, materials);
    QFETCH(QString, material);
    QCOMPARE(openspool::materialForType(type, materials), material);
}

void TestOpenSpool::typesOfBundledMaterials()
{
    NEED_ORIGINALS();
    // Reviewed; a new SpoolmanDB name fails here
    const QHash<QString, QString> expected{
        {u"ABS"_s, u"ABS"_s}, {u"ABS+"_s, u"ABS"_s}, {u"ABS+GF20"_s, u"ABS-GF"_s},
        {u"ABS+GLOSS"_s, u"ABS"_s}, {u"ABS+MATTE"_s, u"ABS"_s}, {u"ABS-CF"_s, u"ABS"_s},
        {u"ABS-GF"_s, u"ABS-GF"_s}, {u"ABS-GF25"_s, u"ABS-GF"_s}, {u"ASA"_s, u"ASA"_s},
        {u"ASA-CF"_s, u"ASA-CF"_s}, {u"ASA-GF"_s, u"ASA"_s}, {u"ASA-X"_s, u"ASA"_s},
        {u"BIOFUSION"_s, {}}, {u"BVOH"_s, u"BVOH"_s}, {u"CPE"_s, {}}, {u"EASYASA"_s, {}},
        {u"FLAX"_s, {}}, {u"GREENTEC"_s, {}}, {u"GREENTEC-CF"_s, {}}, {u"HIPS"_s, u"HIPS"_s},
        {u"HTPET+"_s, {}}, {u"HTPLA+"_s, {}}, {u"PA"_s, u"PA"_s}, {u"PA-CF"_s, u"PA-CF"_s},
        {u"PA11-CF"_s, u"PA-CF"_s}, {u"PA12"_s, u"PA"_s}, {u"PA12-CF"_s, u"PA-CF"_s},
        {u"PA12-CF10"_s, u"PA-CF"_s}, {u"PA12-CF15"_s, u"PA-CF"_s}, {u"PA6-CF"_s, u"PA6-CF"_s},
        {u"PA6-CF20"_s, u"PA6-CF"_s}, {u"PA6-GF"_s, u"PA-GF"_s}, {u"PA6-GF25"_s, u"PA-GF"_s},
        {u"PAHT-CF"_s, {}}, {u"PC"_s, u"PC"_s}, {u"PC+ABS"_s, {}}, {u"PC+FR"_s, u"PC"_s},
        {u"PC+PBT"_s, u"PC"_s}, {u"PC-CF"_s, u"PC"_s}, {u"PCPBT"_s, {}}, {u"PCPBT-CF"_s, {}},
        {u"PCTG"_s, u"PCTG"_s}, {u"PEARL"_s, {}}, {u"PEBA"_s, {}}, {u"PEEK"_s, {}},
        {u"PEEK-CF"_s, {}}, {u"PEI"_s, {}}, {u"PEKK"_s, {}}, {u"PET-CF"_s, u"PET-CF"_s},
        {u"PET-GF"_s, {}}, {u"PETG"_s, u"PETG"_s}, {u"PETG-CF"_s, u"PETG-CF"_s},
        {u"PETG-CF10"_s, u"PETG-CF"_s}, {u"PETG-GF"_s, u"PETG"_s}, {u"PHA"_s, u"PHA"_s},
        {u"PLA"_s, u"PLA"_s}, {u"PLA+"_s, u"PLA"_s}, {u"PLA+WOOD"_s, u"PLA"_s},
        {u"PLA-CF"_s, u"PLA-CF"_s}, {u"PLAX"_s, {}}, {u"PP"_s, u"PP"_s}, {u"PP-CF"_s, u"PP-CF"_s},
        {u"PP-GF"_s, u"PP-GF"_s}, {u"PPA"_s, {}}, {u"PPA-CF"_s, u"PPA-CF"_s},
        {u"PPA-CF25"_s, u"PPA-CF"_s}, {u"PPA-GF"_s, u"PPA-GF"_s}, {u"PPE"_s, {}},
        {u"PPS-CF"_s, u"PPS-CF"_s}, {u"PPS-GF20"_s, u"PPS"_s}, {u"PPSU"_s, {}}, {u"PVA"_s, u"PVA"_s},
        {u"PVB"_s, {}}, {u"PVDF"_s, {}}, {u"PVDF+GRAPHENE"_s, {}}, {u"TPC"_s, {}}, {u"TPE"_s, {}},
        {u"TPI"_s, {}}, {u"TPU"_s, u"TPU"_s}, {u"TPU-55D"_s, u"TPU"_s}, {u"TPU-64D"_s, u"TPU"_s},
        {u"TPU-75A"_s, u"TPU"_s}, {u"TPU-85A"_s, u"TPU"_s}, {u"TPU-90A"_s, u"TPU"_s},
        {u"TPU-93A"_s, u"TPU"_s}, {u"TPU-95A"_s, u"TPU"_s}, {u"TPU-98A"_s, u"TPU"_s},
        {u"TPU-CF"_s, u"TPU"_s}, {u"WOOD"_s, {}},
        {u"ASA-CF08"_s, u"ASA-CF"_s}, {u"PA6"_s, u"PA"_s}, {u"PA612-CF15"_s, u"PA-CF"_s},
        {u"PEBA-90A"_s, {}}, {u"PET-CF17"_s, u"PET-CF"_s}, {u"PET-GF15"_s, {}},
        {u"PETG-CF08"_s, u"PETG-CF"_s}, {u"PLA-GF12"_s, u"PLA"_s}, {u"POM"_s, {}},
        {u"PPS-CF10"_s, u"PPS-CF"_s}, {u"TPU-72D"_s, u"TPU"_s}, {u"TPU-75D"_s, u"TPU"_s},
        {u"TPU-80A"_s, u"TPU"_s}};
    qputenv("OMNISPOOL_SHIPPED_ORIGINALS_DIR", realoriginals::folder().toUtf8());
    FilamentDb db;
    QVERIFY(db.load());
    QSet<QString> materials;
    for (const Manufacturer &m : db.manufacturers())
        materials.unite(QSet<QString>(m.materials.begin(), m.materials.end()));
    QVERIFY(materials.size() > 50);
    QStringList unknown;
    for (const QString &material : std::as_const(materials)) {
        const QString type = openspool::typeForMaterial(material);
        if (!expected.contains(material)) {
            unknown << u"%1 -> \"%2\""_s.arg(material, type);
            continue;
        }
        QVERIFY2(type == expected.value(material), qPrintable(material + u" -> "_s + type));
    }
    unknown.sort();
    QVERIFY2(unknown.isEmpty(),
             qPrintable(u"New SpoolmanDB materials, check and add: "_s + unknown.join(u", "_s)));
}

// The rule of the display, too
void TestOpenSpool::spoolFilledFromList()
{
    qputenv("OMNISPOOL_SHIPPED_ORIGINALS_DIR", realoriginals::folder().toUtf8());
    FilamentDb db;
    QVERIFY(db.load());
    const auto filled = [&db](const char *brand, const char *name) {
        SpoolmanSpool spool;
        spool.core.vendor = brand;
        spool.core.material = "PLA";
        spool.core.filament = name;
        return spooltag::openSpool(spool, db);
    };
    for (const char *brand : {"Bambu Lab", "bambu-lab", "BambuLab"}) {
        const OpenSpoolData d = filled(brand, "Matte Charcoal");
        QCOMPARE(d.brand + u'|' + d.colorName + u'|' + d.colorHex, u"Bambu Lab|Matte Charcoal|000000"_s);
        QCOMPARE(d.diameter, u"1.75"_s);
    }
    for (const auto &[brand, name] : {std::pair("Bambu", "Matte Charcoal"), std::pair("Bambu Lab", "Matte Nothing")}) {
        const OpenSpoolData d = filled(brand, name);
        QCOMPARE(d.brand + u'|' + d.colorName + u'|' + d.colorHex,
                 QLatin1StringView(brand) + u'|' + QLatin1StringView(name) + u'|');
        QVERIFY(d.diameter.isEmpty());
    }
}

void TestOpenSpool::defaultTemperatures()
{
    int lo = 0, hi = 0;
    QVERIFY(osc::openspool::defaultTemperatures("PLA", &lo, &hi));
    QCOMPARE(lo, 190);
    QCOMPARE(hi, 240);
    QVERIFY(osc::openspool::defaultTemperatures("PA6-CF", &lo, &hi));
    QCOMPARE(lo, 260);
    QCOMPARE(hi, 300);
    QVERIFY(osc::openspool::defaultTemperatures("tpu-ams", &lo, &hi));
    QCOMPARE(lo, 200);
    lo = hi = -1;
    QVERIFY(!osc::openspool::defaultTemperatures("PET-CF", &lo, &hi));
    QVERIFY(!osc::openspool::defaultTemperatures("EVA", &lo, &hi));
    QVERIFY(!osc::openspool::defaultTemperatures("", &lo, &hi));
    QCOMPARE(lo, -1);
    QCOMPARE(openspool::filamentTypes().size(), 33);
}

void TestOpenSpool::normalizeHex_data()
{
    QTest::addColumn<QString>("input");
    QTest::addColumn<QString>("expected");
    QTest::newRow("hash lower") << u"#ff8800"_s << u"FF8800"_s;
    QTest::newRow("spaces") << u" abcdef "_s << u"ABCDEF"_s;
    QTest::newRow("rgba") << u"FF880080"_s << u"FF880080"_s;
    QTest::newRow("short") << u"FF88"_s << QString();
    QTest::newRow("three digits") << u"123"_s << QString();
    QTest::newRow("two digits") << u"12"_s << QString();
    QTest::newRow("five digits") << u"12345"_s << QString();
    QTest::newRow("seven") << u"FF88001"_s << QString();
    QTest::newRow("not hex") << u"GG8800"_s << QString();
    QTest::newRow("double hash") << u"##FF8800"_s << QString();
    QTest::newRow("empty") << QString() << QString();
}

void TestOpenSpool::normalizeHex()
{
    QFETCH(QString, input);
    QFETCH(QString, expected);
    QCOMPARE(openspool::normalizeHex(input), expected);
}

void TestOpenSpool::previewKeepsInvalidColor()
{
    OpenSpoolData d;
    d.colorHex = u" 12 "_s;
    QCOMPARE(openspool::toJson(d).value(u"color_hex"_s).toString(), u"12"_s);
    d.colorHex = u"#ff8800"_s;
    QCOMPARE(openspool::toJson(d).value(u"color_hex"_s).toString(), u"FF8800"_s);
}

void TestOpenSpool::validate_data()
{
    QTest::addColumn<QString>("field");
    QTest::addColumn<QString>("value");
    QTest::addColumn<int>("errors");
    QTest::newRow("valid") << QString() << QString() << 0;
    QTest::newRow("no brand") << u"brand"_s << u" "_s << 1;
    QTest::newRow("no type") << u"type"_s << QString() << 1;
    QTest::newRow("bad color") << u"color"_s << u"12345"_s << 1;
    QTest::newRow("color with alpha") << u"color"_s << u"FF880080"_s << 1;
    QTest::newRow("color with hash") << u"color"_s << u"#ff8800"_s << 0;
    QTest::newRow("color three digits") << u"color"_s << u"f80"_s << 1;
    QTest::newRow("min zero") << u"min"_s << u"0"_s << 1;
    QTest::newRow("min above max") << u"min"_s << u"250"_s << 1;
    QTest::newRow("max too high") << u"max"_s << u"501"_s << 1;
    QTest::newRow("max limit") << u"max"_s << u"500"_s << 0;
    QTest::newRow("min equals max") << u"min"_s << u"240"_s << 0;
    QTest::newRow("weight text") << u"weight"_s << u"viel"_s << 1;
    QTest::newRow("weight negative") << u"weight"_s << u"-1"_s << 1;
    QTest::newRow("weight ok") << u"weight"_s << u"1000"_s << 0;
    QTest::newRow("weight fraction") << u"weight"_s << u"1000.5"_s << 1;
    QTest::newRow("weight zero") << u"weight"_s << u"0"_s << 1;
    QTest::newRow("weight exponent") << u"weight"_s << u"1e3"_s << 1;
    QTest::newRow("diameter fraction ok") << u"diameter"_s << u"2.85"_s << 0;
    QTest::newRow("diameter zero") << u"diameter"_s << u"0"_s << 1;
    QTest::newRow("diameter ok") << u"diameter"_s << u"1.75"_s << 0;
}

void TestOpenSpool::validate()
{
    QFETCH(QString, field);
    QFETCH(QString, value);
    QFETCH(int, errors);
    OpenSpoolData d = sample();
    if (field == "brand"_L1)
        d.brand = value;
    else if (field == "type"_L1)
        d.type = value;
    else if (field == "color"_L1)
        d.colorHex = value;
    else if (field == "min"_L1)
        d.minTemp = value.toInt();
    else if (field == "max"_L1)
        d.maxTemp = value.toInt();
    else if (field == "weight"_L1)
        d.weight = value;
    else if (field == "diameter"_L1)
        d.diameter = value;
    const QStringList list = openspool::validate(d);
    QVERIFY2(list.size() == errors, qPrintable(list.join(u" | "_s)));
}

void TestOpenSpool::jsonFieldsAndRoundTrip()
{
    OpenSpoolData d = sample();
    QJsonObject o = openspool::toJson(d);
    QCOMPARE(o.keys(), (QStringList{u"brand"_s, u"color_hex"_s, u"max_temp"_s, u"min_temp"_s,
                                    u"protocol"_s, u"type"_s, u"version"_s}));
    QCOMPARE(o.value(u"color_hex").toString(), u"FFAABB"_s);
    QCOMPARE(o.value(u"min_temp").toString(), u"220"_s);
    QCOMPARE(o.value(u"protocol").toString(), u"openspool"_s);
    QCOMPARE(o.value(u"version").toString(), u"1.0"_s);

    d.colorName = u"Rosa"_s;
    d.material = u"TPU-95A"_s;
    d.weight = u"1000"_s;
    d.diameter = u"1.75"_s;
    d.note = u"Regal 3"_s;
    o = openspool::toJson(d);
    QCOMPARE(o.size(), 12);
    QCOMPARE(o.value(u"note").toString(), u"Regal 3"_s);
    QCOMPARE(o.value(u"material").toString(), u"TPU-95A"_s);

    // Blank extra fields stay off the tag
    OpenSpoolData blank = sample();
    blank.material = u"  "_s;
    QVERIFY(!openspool::toJson(blank).contains(u"material"_s));

    OpenSpoolData back;
    QString error;
    QVERIFY(openspool::fromNdefMessage(openspool::toNdefMessage(d), &back, &error));
    QCOMPARE(back.type, d.type);
    QCOMPARE(back.brand, d.brand);
    QCOMPARE(back.colorHex, u"FFAABB"_s);
    QCOMPARE(back.minTemp, 220);
    QCOMPARE(back.maxTemp, 240);
    QCOMPARE(back.colorName, d.colorName);
    QCOMPARE(back.material, d.material);
    QCOMPARE(back.weight, d.weight);
    QCOMPARE(back.diameter, d.diameter);
    QCOMPARE(back.note, d.note);
}

void TestOpenSpool::readsSpecExampleAndNumbers()
{
    // Example from the spuder/OpenSpool README
    const QByteArray spec = R"({"protocol":"openspool","version":"1.0","type":"PLA",)"
                            R"("color_hex":"FFAABB","brand":"Generic","min_temp":"220","max_temp":"240"})";
    OpenSpoolData d;
    QString error;
    QVERIFY(openspool::fromJson(QJsonDocument::fromJson(spec).object(), &d, &error));
    QCOMPARE(d.brand, u"Generic"_s);
    QCOMPARE(d.maxTemp, 240);
    QVERIFY(d.material.isEmpty());
    QVERIFY(openspool::validate(d).isEmpty());

    // Numbers instead of strings, as OpenSpool firmware writes
    const QByteArray numbers = R"({"protocol":"openspool","type":"PETG","color_hex":"00ff00AA",)"
                               R"("brand":"X","min_temp":230,"max_temp":250.0,"weight":750})";
    QVERIFY(openspool::fromJson(QJsonDocument::fromJson(numbers).object(), &d, &error));
    QCOMPARE(d.minTemp, 230);
    QCOMPARE(d.maxTemp, 250);
    QCOMPARE(d.colorHex, u"00FF00AA"_s);
    QCOMPARE(d.weight, u"750"_s);
}

void TestOpenSpool::fromNdefRejects_data()
{
    QTest::addColumn<QByteArray>("message");
    QTest::addColumn<QString>("errorPart");
    const QByteArray json = R"({"protocol":"other"})";
    QTest::newRow("damaged") << QByteArray::fromHex("D201") << u"damaged"_s;
    QTest::newRow("text record") << ndef::encodeMessage({{0x01, "T"_ba, "\x02" "enHallo"_ba}})
                                 << u"not an OpenSpool tag"_s;
    QTest::newRow("invalid json")
        << ndef::encodeMessage({{ndef::TnfMimeMedia, "application/json"_ba, "{nope"_ba}})
        << u"damaged"_s;
    QTest::newRow("other protocol")
        << ndef::encodeMessage({{ndef::TnfMimeMedia, "application/json"_ba, json}})
        << u"not an OpenSpool tag"_s;
}

void TestOpenSpool::fromNdefRejects()
{
    QFETCH(QByteArray, message);
    QFETCH(QString, errorPart);
    OpenSpoolData d;
    QString error;
    QVERIFY(!openspool::fromNdefMessage(message, &d, &error));
    QVERIFY2(error.contains(errorPart), qPrintable(error));
}

QTEST_GUILESS_MAIN(TestOpenSpool)
#include "tst_openspool.moc"

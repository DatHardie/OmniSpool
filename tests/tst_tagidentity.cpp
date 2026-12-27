#include "core/commandsequence.h"
#include "core/processtracker.h"
#include "core/protocol.h"
#include "core/readerconnection.h"
#include "core/tagidentity.h"
#include "loopbackdevice.h"
#include "qtcore.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QTest>

using namespace Qt::StringLiterals;

namespace {

QJsonObject json(const char *text)
{
    return QJsonDocument::fromJson(text).object();
}

tagid::Identity classic(const char *magic, const char *uid = "3A1C6DAE", const char *type = "MIFARE_1K")
{
    QJsonObject r{{u"status"_s, u"ok"_s}, {u"uid"_s, QLatin1StringView(uid)},
                  {u"atqa"_s, u"0004"_s}, {u"sak"_s, u"08"_s}, {u"type"_s, QLatin1StringView(type)}};
    if (magic)
        r.insert(u"magic"_s, QJsonDocument::fromJson(magic).array());
    return tagid::fromResponse(r);
}

tagid::ModeFit fit(const tagid::Identity &id, tagid::Mode mode)
{
    for (const tagid::ModeFit &f : tagid::modes(id)) {
        if (f.mode == mode)
            return f;
    }
    return {mode, false, u"missing"_s};
}

} // namespace

class TestTagIdentity : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void parsesSelectReply();
    void rejectsInvalidReplies();
    void ntagModels();
    void ntagSignature();
    void ntagOrigin();
    void icodeSignature();
    void slix2Origin();
    void classicChips();
    void magicDescriptions();
    void clonePaths();
    void modes();

    void ufuidSteps();
    void gtuSteps();

    void sequenceRunsAllSteps();
    void sequenceStopsOnWrongAnswer();
    void sequenceStopsOnReaderError();
    void sequenceBoundToTag();
    void sequenceReportsLostReader();
    void sequenceRefusesSecondStart();

private:
    QJsonObject takeCommand();
    void answer(const QJsonObject &cmd, const char *rest);

    ReaderConnection *m_conn = nullptr;
    LoopbackDevice *m_device = nullptr;
};

void TestTagIdentity::init()
{
    m_conn = new ReaderConnection;
    m_device = new LoopbackDevice(m_conn);
    m_conn->attachDevice(m_device);
    m_device->feed(R"({"status":"ready","device":"D","fw":32,"proto":16,)"
                   R"("cmds":["ping","select","raw","field"],"maxline":8192,"maxdata":8192,)"
                   R"("readers":[{"chip":"MFRC522","ver":"92","rf":["14a"],"raw":["crc","bits","nocrc"]}]})" "\n");
}

void TestTagIdentity::cleanup()
{
    delete m_conn;
}

QJsonObject TestTagIdentity::takeCommand()
{
    return QJsonDocument::fromJson(m_device->takeWritten()).object();
}

void TestTagIdentity::answer(const QJsonObject &cmd, const char *rest)
{
    QByteArray line = R"({"id":)" + QByteArray::number(cmd.value(u"id"_s).toInt()) + ',' + rest + "}\n";
    m_device->feed(line);
}

void TestTagIdentity::parsesSelectReply()
{
    const tagid::Identity id = tagid::fromResponse(json(
        R"({"status":"ok","cmd":"select","uid":"3a1c6dae","atqa":"0004","sak":"08",)"
        R"("type":"MIFARE_1K","ats":"0978009102DABC1910F005","magic":["gen2",7,"futurething"]})"));
    QVERIFY(id.isValid());
    QCOMPARE(id.uid, u"3A1C6DAE"_s);
    QCOMPARE(tagid::toCore(id).uidBytes(), 4);
    QCOMPARE(id.ats, QByteArray::fromHex("0978009102DABC1910F005"));
    QVERIFY(id.magicChecked);
    QCOMPARE(id.magic, (QStringList{u"gen2"_s, u"futurething"_s}));
    QVERIFY(tagid::toCore(id).hasMagic(SP_MAGIC_GEN2));
    QVERIFY(id.isClassic());
    QCOMPARE(tagid::toCore(id).classicBlocks(), 64);
    QVERIFY(tagid::describe(id).contains(u"MIFARE Classic 1K, UID 3A1C6DAE, ATQA 0004, SAK 08, ATS 0978"_s));

    // No "magic": reader did not probe
    const tagid::Identity plain = classic(nullptr);
    QVERIFY(plain.isValid());
    QVERIFY(!plain.magicChecked);
    QVERIFY(classic("[]").magicChecked);
}

void TestTagIdentity::rejectsInvalidReplies()
{
    for (const char *bad : {R"({"status":"error","code":"no_tag","uid":"3A1C6DAE"})",
                            R"({"status":"ok"})", R"({"status":"ok","uid":""})",
                            R"({"status":"ok","uid":"3A1C6DA"})", R"({"status":"ok","uid":"XYZ0"})",
                            R"({"status":"ok","uid":12345678})"}) {
        QVERIFY2(!tagid::fromResponse(json(bad)).isValid(), bad);
    }
    // Broken optional hex fields are dropped
    const tagid::Identity id = tagid::fromResponse(json(
        R"({"status":"ok","uid":"04AABBCCDDEEFF","sak":"00","type":"ULTRALIGHT_NTAG","getver":"00040402010011","ats":"zz"})"));
    QVERIFY(id.isValid());
    QCOMPARE(id.getver.size(), 7);
    QVERIFY(id.ntagModel().isEmpty());     // GET_VERSION needs 8 bytes
    QVERIFY(id.ats.isEmpty());
}

void TestTagIdentity::ntagModels()
{
    const auto ntag = [](const char *getver) {
        return tagid::fromResponse(QJsonObject{{u"status"_s, u"ok"_s}, {u"uid"_s, u"04AABBCCDDEEFF"_s},
                                               {u"sak"_s, u"00"_s}, {u"type"_s, u"ULTRALIGHT_NTAG"_s},
                                               {u"getver"_s, QLatin1StringView(getver)}});
    };
    QCOMPARE(ntag("0004040201000F03").ntagModel(), u"NTAG213"_s);
    QCOMPARE(ntag("0004040201001103").ntagModel(), u"NTAG215"_s);
    QCOMPARE(ntag("0004040201001303").ntagModel(), u"NTAG216"_s);
    QCOMPARE(ntag("0004040201001303").chipName(), u"NTAG216"_s);
    // Feiju clones (Proxmark3 cmdhfmfu.c table)
    QCOMPARE(ntag("0053040201000F03").ntagModel(), u"NTAG213"_s);
    QCOMPARE(ntag("0005340201001103").ntagModel(), u"NTAG215"_s);
    QCOMPARE(ntag("0005340201001103").chipName(), u"NTAG215 compatible"_s);
    // Not NTAG: Ultralight EV1, Mikron, unknown size
    QVERIFY(ntag("0004030101000B03").ntagModel().isEmpty());
    QCOMPARE(ntag("0004030101000B03").chipName(), u"MIFARE Ultralight EV1"_s);
    QVERIFY(ntag("0034210101000E03").ntagModel().isEmpty());
    QVERIFY(ntag("0004040201000E03").ntagModel().isEmpty());
    QCOMPARE(ntag("0004040201000E03").chipName(), u"NTAG (unknown size)"_s);
    QCOMPARE(ntag("").chipName(), u"MIFARE Ultralight, Ultralight C or NTAG203"_s);
}

void TestTagIdentity::ntagSignature()
{
    const auto bytes = [](const char *hex) { return QByteArray::fromHex(hex); };
    // Genuine NTAG21x (Proxmark3 tools/recover_pk.py @4f771a39)
    const QByteArray uid1 = bytes("04E10CDA993C80");
    const QByteArray sig1 = bytes("8B76052EE42F5567BEB53238B3E3F9950707C0DCC956B5C5EFCFDB709B2D82B3");
    QVERIFY(ntagsig::verify(uid1, sig1));
    QVERIFY(ntagsig::verify(bytes("04DB0BDA993C80"),
                            bytes("6048EFD9417CD10F6B7F1818D471A7FE5B46868D2EABDC6307A1E0AAE139D8D0")));
    // One bit off in UID, r or s
    QVERIFY(!ntagsig::verify(bytes("04E10CDA993C81"), sig1));
    QByteArray bad = sig1;
    bad[0] = char(bad.at(0) ^ 0x01);
    QVERIFY(!ntagsig::verify(uid1, bad));
    bad = sig1;
    bad[31] = char(bad.at(31) ^ 0x80);
    QVERIFY(!ntagsig::verify(uid1, bad));
    // Swapped tags
    QVERIFY(!ntagsig::verify(bytes("04DB0BDA993C80"), sig1));
    // Out of range: r=0, s=0, r=n
    QVERIFY(!ntagsig::verify(uid1, QByteArray(32, 0)));
    QVERIFY(!ntagsig::verify(uid1, sig1.first(16) + QByteArray(16, 0)));
    QVERIFY(!ntagsig::verify(uid1, bytes("FFFFFFFE0000000075A30D1B9038A115") + sig1.last(16)));
    // Wrong sizes
    QVERIFY(!ntagsig::verify(uid1, sig1.first(31)));
    QVERIFY(!ntagsig::verify(uid1, sig1 + '\0'));
    QVERIFY(!ntagsig::verify(QByteArray(), sig1));
    // Answers of three clones (2026-12-18)
    QVERIFY(!ntagsig::verify(bytes("04F35A25D12A81"), QByteArray(32, 0)));
    QVERIFY(!ntagsig::verify(bytes("536B62C5A50001"),
                             bytes("536B62D2C5A5000161480000E1101200536B62D2C5A5000161480000E1101200")));
    QVERIFY(!ntagsig::verify(bytes("0467C8B1D72A81"),
                             bytes("0467C823B1D72A81CD480000E1103E000467C823B1D72A81CD480000E1103E00")));
    QCOMPARE(ntagsig::origin(uid1, sig1, true), ntagsig::Origin::Nxp);
    QCOMPARE(ntagsig::origin(uid1, bad, true), ntagsig::Origin::Other);
    QCOMPARE(ntagsig::origin(uid1, QByteArray(), true), ntagsig::Origin::Other);
    QCOMPARE(ntagsig::origin(uid1, sig1, false), ntagsig::Origin::Unknown);
}

void TestTagIdentity::ntagOrigin()
{
    const auto ntag = [](const char *uid, const char *getver, const char *sig) {
        QJsonObject r{{u"status"_s, u"ok"_s}, {u"uid"_s, QLatin1StringView(uid)}, {u"sak"_s, u"00"_s},
                      {u"type"_s, u"ULTRALIGHT_NTAG"_s}, {u"getver"_s, QLatin1StringView(getver)}};
        if (sig)
            r.insert(u"sig"_s, QLatin1StringView(sig));
        return tagid::fromResponse(r);
    };
    const auto openSpoolNote = [](const tagid::Identity &id) {
        for (const tagid::ModeFit &f : tagid::modes(id)) {
            if (f.mode == tagid::Mode::OpenSpool)
                return f.note;
        }
        return QString();
    };
    const char *genuine = "8B76052EE42F5567BEB53238B3E3F9950707C0DCC956B5C5EFCFDB709B2D82B3";
    // Older firmware: no sig, nothing claimed
    const tagid::Identity old = ntag("04E10CDA993C80", "0004040201001103", nullptr);
    QVERIFY(!old.sigRead);
    QCOMPARE(old.origin(), ntagsig::Origin::Unknown);
    QCOMPARE(old.chipName(), u"NTAG215"_s);
    QVERIFY(tagid::originWarning(old).isEmpty());
    // Valid signature
    const tagid::Identity nxp = ntag("04E10CDA993C80", "0004040201001103", genuine);
    QCOMPARE(nxp.origin(), ntagsig::Origin::Nxp);
    QCOMPARE(nxp.chipName(), u"NTAG215"_s);
    QVERIFY(tagid::originWarning(nxp).isEmpty());
    QVERIFY(!openSpoolNote(nxp).contains(u"NXP original"_s));
    // NXP vendor byte, echo instead of a signature
    const tagid::Identity clone = ntag("0467C8B1D72A81", "0004040201001103",
                                       "0467C823B1D72A81CD480000E1103E000467C823B1D72A81CD480000E1103E00");
    QCOMPARE(clone.origin(), ntagsig::Origin::Other);
    QCOMPARE(clone.chipName(), u"NTAG215 clone"_s);
    QVERIFY(tagid::originWarning(clone).contains(u"Not an NXP original"_s));
    QVERIFY(openSpoolNote(clone).contains(u"not an NXP original"_s));
    // No answer to READ_SIG
    const tagid::Identity silent = ntag("04F35A25D12A81", "0004040201001303", "");
    QVERIFY(silent.sigRead);
    QCOMPARE(silent.origin(), ntagsig::Origin::Other);
    // Signature of another tag
    QCOMPARE(ntag("04F35A25D12A81", "0004040201001303", genuine).origin(), ntagsig::Origin::Other);
    // Other vendor: called compatible, with a warning
    const tagid::Identity feiju = ntag("536B62C5A50001", "0053040201000F03", "");
    QCOMPARE(feiju.chipName(), u"NTAG213 compatible"_s);
    QVERIFY(!tagid::originWarning(feiju).isEmpty());
    // Not an NTAG: never a claim
    QCOMPARE(ntag("04E10CDA993C80", "0004030101000B03", "").origin(), ntagsig::Origin::Unknown);
    QCOMPARE(classic("[]").origin(), ntagsig::Origin::Unknown);
}

void TestTagIdentity::icodeSignature()
{
    const auto bytes = [](const char *hex) { return QByteArray::fromHex(hex); };
    using ntagsig::Key;
    // Proxmark3 tools/recover_pk.py @4f771a39: UID least significant byte first
    const QByteArray uid1 = bytes("1F62C26F080104E0");
    const QByteArray sig1 = bytes("9F47BF33D9ED62A62AFEF5685BC4006CFB290C344EAD5C5B49BF976804A9EE62");
    QVERIFY(ntagsig::verify(uid1, sig1, Key::Icode));
    QVERIFY(ntagsig::verify(bytes("838ED22A080104E0"),
                            bytes("CAE8183CB4823C765AFDEB78C9D66C959990FD52A5820E76E1D6E025D76EAD79"), Key::Icode));
    QVERIFY(ntagsig::verify(bytes("EE5F9B00180104E0"),
                            bytes("32D9E7579CD77E6F1FA11419231E874826984C5F189FDE1421684563A9663377"), Key::Icode));
    // UID as printed, one bit off, swapped tags
    QVERIFY(!ntagsig::verify(bytes("E00401086FC2621F"), sig1, Key::Icode));
    QVERIFY(!ntagsig::verify(bytes("1E62C26F080104E0"), sig1, Key::Icode));
    QByteArray bad = sig1;
    bad[31] = char(bad.at(31) ^ 0x01);
    QVERIFY(!ntagsig::verify(uid1, bad, Key::Icode));
    QVERIFY(!ntagsig::verify(bytes("838ED22A080104E0"), sig1, Key::Icode));
    // Keys do not mix
    QVERIFY(!ntagsig::verify(uid1, sig1));
    QVERIFY(!ntagsig::verify(bytes("04E10CDA993C80"),
                             bytes("8B76052EE42F5567BEB53238B3E3F9950707C0DCC956B5C5EFCFDB709B2D82B3"), Key::Icode));
    // Wrong sizes, zero
    QVERIFY(!ntagsig::verify(uid1, sig1.first(31), Key::Icode));
    QVERIFY(!ntagsig::verify(uid1, QByteArray(32, 0), Key::Icode));
    QCOMPARE(ntagsig::origin(uid1, sig1, true, Key::Icode), ntagsig::Origin::Nxp);
    QCOMPARE(ntagsig::origin(uid1, bad, true, Key::Icode), ntagsig::Origin::Other);
    QCOMPARE(ntagsig::origin(uid1, sig1, false, Key::Icode), ntagsig::Origin::Unknown);
}

void TestTagIdentity::slix2Origin()
{
    const auto nfcV = [](const char *uid, const char *sig) {
        tagid::Identity id;
        id.uid = QLatin1StringView(uid);
        id.type = proto::TypeIso15693;
        if (sig) {
            id.sig = QByteArray::fromHex(sig);
            id.sigRead = true;
        }
        return id;
    };
    const char *genuine = "9F47BF33D9ED62A62AFEF5685BC4006CFB290C344EAD5C5B49BF976804A9EE62";
    // Not read: nothing claimed
    const tagid::Identity unread = nfcV("E00401086FC2621F", nullptr);
    QCOMPARE(unread.origin(), ntagsig::Origin::Unknown);
    QCOMPARE(unread.chipName(), u"ICODE SLIX2"_s);
    QVERIFY(tagid::originWarning(unread).isEmpty());
    // Valid signature
    const tagid::Identity nxp = nfcV("E00401086FC2621F", genuine);
    QCOMPARE(nxp.origin(), ntagsig::Origin::Nxp);
    QCOMPARE(nxp.chipName(), u"ICODE SLIX2"_s);
    QVERIFY(tagid::originWarning(nxp).isEmpty());
    // Signature of another tag, none, no answer
    for (const char *sig : {"CAE8183CB4823C765AFDEB78C9D66C959990FD52A5820E76E1D6E025D76EAD79", ""}) {
        const tagid::Identity clone = nfcV("E00401086FC2621F", sig);
        QCOMPARE(clone.origin(), ntagsig::Origin::Other);
        QCOMPARE(clone.chipName(), u"ICODE SLIX2 clone"_s);
        QCOMPARE(tagid::originWarning(clone), u"Not an NXP original: the tag may behave differently."_s);
    }
    // ICODE SLIX, ST: never a claim
    QCOMPARE(nfcV("E004011000000000", "").origin(), ntagsig::Origin::Unknown);
    QCOMPARE(nfcV("E002500000000000", "").origin(), ntagsig::Origin::Unknown);
    QVERIFY(tagid::originWarning(nfcV("E002500000000000", "")).isEmpty());
}

void TestTagIdentity::classicChips()
{
    QCOMPARE(tagid::toCore(classic("[]", "3A1C6DAE", "MIFARE_MINI")).classicBlocks(), 20);
    QCOMPARE(tagid::toCore(classic("[]", "3A1C6DAE", "MIFARE_4K")).classicBlocks(), 256);
    QCOMPARE(classic("[]", "04AABBCCDDEEFF").chipName(), u"MIFARE Classic 1K (7-byte UID)"_s);
    QCOMPARE(classic("[]", "3A1C6DAE", "MIFARE_4K").chipName(), u"MIFARE Classic 4K"_s);
    const tagid::Identity unknown = classic("[]", "3A1C6DAE", "UNKNOWN");
    QCOMPARE(tagid::toCore(unknown).classicBlocks(), 0);
    QVERIFY(!unknown.isClassic());
    QCOMPARE(unknown.chipName(), u"Unknown tag (SAK 08)"_s);
}

void TestTagIdentity::magicDescriptions()
{
    QVERIFY(tagid::magicDescriptions(classic(nullptr)).first().contains(u"not checked"_s));
    QVERIFY(tagid::magicDescriptions(classic("[]")).first().contains(u"No magic"_s));
    const QStringList all = tagid::magicDescriptions(classic(
        R"(["gen1a","gen1b","uscuid","gdm","gen2","fuid","gen3","gen4gtu","ntag21x","other"])"));
    QCOMPARE(all.size(), 10);
    QVERIFY(all.at(0).startsWith(u"Gen 1a"_s));
    QVERIFY(all.at(7).startsWith(u"Gen 4 GTU"_s));
    QVERIFY(all.at(9).contains(u"other (unknown feature)"_s));
}

void TestTagIdentity::clonePaths()
{
    using tagid::ClonePath;
    QString reason;
    QCOMPARE(tagid::clonePath(classic(R"(["gen4gtu","gen2"])"), &reason), ClonePath::Gen4Gtu);
    QCOMPARE(tagid::clonePath(classic(R"(["gen1a","uscuid"])"), &reason), ClonePath::Ufuid);
    QCOMPARE(tagid::clonePath(classic(R"(["fuid"])"), &reason), ClonePath::Fuid);
    QCOMPARE(tagid::clonePath(classic(R"(["gen2"])"), &reason), ClonePath::Cuid);
    QCOMPARE(tagid::clonePath(classic(nullptr), &reason), ClonePath::Unknown);
    QCOMPARE(tagid::clonePath(classic(R"(["gen1a"])"), &reason), ClonePath::None);
    QVERIFY(reason.contains(u"AMS rejects Gen 1"_s));
    QCOMPARE(tagid::clonePath(classic(R"(["gen1b"])"), &reason), ClonePath::None);
    QCOMPARE(tagid::clonePath(classic(R"(["gen3"])"), &reason), ClonePath::None);
    QVERIFY(reason.contains(u"Gen 3"_s));
    QCOMPARE(tagid::clonePath(classic(R"(["gdm"])"), &reason), ClonePath::None);
    QVERIFY(reason.contains(u"GDM"_s));
    QCOMPARE(tagid::clonePath(classic("[]"), &reason), ClonePath::None);
    QVERIFY(reason.contains(u"cannot be changed"_s));
    QCOMPARE(tagid::clonePath(classic(R"(["gen2"])", "04AABBCCDDEEFF"), &reason), ClonePath::None);
    QVERIFY(reason.contains(u"4-byte UID"_s));
    QCOMPARE(tagid::clonePath(classic(R"(["gen4gtu"])", "3A1C6DAE", "MIFARE_4K"), &reason),
             ClonePath::None);
    QVERIFY(reason.contains(u"1K"_s));
    QCOMPARE(tagid::clonePath(classic(R"(["gen2"])"), nullptr), ClonePath::Cuid);
    QCOMPARE(tagid::clonePath(classic("[]"), nullptr), ClonePath::None);
}

void TestTagIdentity::modes()
{
    using tagid::Mode;
    QVERIFY(tagid::modes(tagid::Identity()).isEmpty());

    const tagid::Identity k1 = classic(R"(["gen2"])");
    QCOMPARE(tagid::modes(k1).size(), 6);
    QVERIFY(!fit(k1, Mode::TigerTag).possible);
    QVERIFY(fit(k1, Mode::Spoolman).possible);
    QVERIFY(fit(k1, Mode::OpenSpool).possible);
    QVERIFY(fit(k1, Mode::OpenSpool).note.contains(u"AN1304"_s));
    QVERIFY(!fit(k1, Mode::OpenPrintTag).possible);
    QVERIFY(fit(k1, Mode::BambuRead).possible);
    QVERIFY(fit(k1, Mode::BambuClone).possible);
    QVERIFY(fit(k1, Mode::BambuClone).note.contains(u"unusable"_s));

    // The select sees no Gen 2 in use
    QVERIFY(!fit(classic("[]"), Mode::BambuClone).possible);
    QVERIFY(fit(classic("[]"), Mode::BambuClone).note.contains(u"only recognized when a clone is written"_s));
    QVERIFY(!fit(classic("[]"), Mode::BambuClone).note.contains(u"cannot be changed"_s)); // not known here
    QCOMPARE(fit(classic(R"(["gen3"])"), Mode::BambuClone).note, u"OmniSpool cannot write Gen 3 tags."_s);

    const tagid::Identity k1u7 = classic("[]", "04AABBCCDDEEFF");
    QVERIFY(fit(k1u7, Mode::OpenSpool).note.contains(u"2026.10.0"_s));
    QVERIFY(!fit(k1u7, Mode::BambuClone).possible);

    const tagid::Identity mini = classic("[]", "3A1C6DAE", "MIFARE_MINI");
    QVERIFY(!fit(mini, Mode::OpenSpool).possible);
    QVERIFY(!fit(mini, Mode::BambuRead).possible);

    const tagid::Identity k4 = classic("[]", "3A1C6DAE", "MIFARE_4K");
    QVERIFY(fit(k4, Mode::OpenSpool).possible);
    QVERIFY(!fit(k4, Mode::BambuRead).possible);

    const tagid::Identity ntag213 = tagid::fromResponse(json(
        R"({"status":"ok","uid":"04AABBCCDDEEFF","sak":"00","type":"ULTRALIGHT_NTAG","getver":"0004040201000F03","magic":["ntag21x"]})"));
    QVERIFY(fit(ntag213, Mode::OpenSpool).possible);
    QVERIFY(fit(ntag213, Mode::OpenSpool).note.contains(u"144 bytes"_s));
    QVERIFY(fit(ntag213, Mode::OpenSpool).note.contains(u"magic NTAG"_s));
    QVERIFY(!fit(ntag213, Mode::BambuClone).possible);

    const tagid::Identity ultralight = tagid::fromResponse(json(
        R"({"status":"ok","uid":"04AABBCCDDEEFF","sak":"00","type":"ULTRALIGHT_NTAG"})"));
    QVERIFY(!fit(ultralight, Mode::OpenSpool).possible);
    QVERIFY(fit(ultralight, Mode::OpenSpool).note.contains(u"planned"_s));
}

void TestTagIdentity::ufuidSteps()
{
    QByteArray blocks;
    for (int i = 0; i < 64 * 16; ++i)
        blocks += char(i);
    const QList<CommandSequence::Step> steps = magicclone::ufuidWrite(blocks);
    QCOMPARE(steps.size(), 5 + 2 * 64 + 1);
    QCOMPARE(steps.at(0).command, json(R"({"cmd":"field","on":false})"));
    QCOMPARE(steps.at(1).command, json(R"({"cmd":"field","on":true})"));
    QCOMPARE(steps.at(2).command, json(R"({"cmd":"raw","data":"40","bits":7})"));
    QCOMPARE(steps.at(2).expect, u"0A"_s);
    QCOMPARE(steps.at(3).command, json(R"({"cmd":"raw","data":"43"})"));
    QCOMPARE(steps.at(4).command, json(R"({"cmd":"raw","data":"3000","crc":true})"));
    QCOMPARE(steps.at(5).command, json(R"({"cmd":"raw","data":"A000","crc":true})"));
    QCOMPARE(steps.at(6).command.value(u"data"_s).toString(), u"000102030405060708090A0B0C0D0E0F"_s);
    QCOMPARE(steps.at(5 + 2 * 63).command, json(R"({"cmd":"raw","data":"A03F","crc":true})"));
    for (int i = 2; i < steps.size() - 1; ++i)
        QCOMPARE(steps.at(i).expect, i == 4 ? QString() : u"0A"_s); // 4: block 0
    QCOMPARE(steps.last().command, json(R"({"cmd":"field","on":false})"));
    // Every step names itself in the status bar
    QCOMPARE(steps.at(0).text, u"Switch the field off"_s);
    QCOMPARE(steps.at(1).text, u"Switch the field on"_s);
    QCOMPARE(steps.at(2).text, u"Unlock the tag (Gen 1, command 40)"_s);
    QCOMPARE(steps.at(3).text, u"Unlock the tag (Gen 1, command 43)"_s);
    QCOMPARE(steps.at(4).text, u"Check that the same tag is on the reader"_s);
    QCOMPARE(steps.at(5).text, u"Block 0: start writing"_s);
    QCOMPARE(steps.at(6).text, u"Block 0: send the data"_s);
    QCOMPARE(steps.at(5 + 2 * 63).text, u"Block 63: start writing"_s);
    QCOMPARE(steps.at(6 + 2 * 63).text, u"Block 63: send the data"_s);
    QCOMPARE(steps.last().text, u"Switch the field off"_s);
    // Offset start block
    const QList<CommandSequence::Step> part = magicclone::ufuidWrite(blocks.left(32), 8);
    QCOMPARE(part.at(5).text, u"Block 8: start writing"_s);
    QCOMPARE(part.at(8).text, u"Block 9: send the data"_s);

    // Sealing as in the RFID Tag Guide WriteTags.md
    const QList<CommandSequence::Step> seal = magicclone::ufuidSeal();
    QCOMPARE(seal.size(), 8);
    QCOMPARE(seal.at(5).command, json(R"({"cmd":"raw","data":"E100","crc":true})"));
    QCOMPARE(seal.at(6).command,
             json(R"({"cmd":"raw","data":"85000000000000000000000000000008","crc":true})"));
    QCOMPARE(seal.at(5).text, u"Seal the tag, step 1 of 2"_s);
    QCOMPARE(seal.at(6).text, u"Seal the tag, step 2 of 2"_s);
    for (const CommandSequence::Step &step : seal)
        QVERIFY(!step.text.isEmpty());
}

void TestTagIdentity::gtuSteps()
{
    const QByteArray blocks(64 * 16, char(0xAB));
    const QList<CommandSequence::Step> steps = magicclone::gtuWrite(blocks);
    QCOMPARE(steps.size(), 65);
    const QJsonObject first = steps.first().command;
    QCOMPARE(first.value(u"data"_s).toString(), u"CF00000000CD00"_s + u"AB"_s.repeated(16));
    QCOMPARE(first.value(u"crc"_s).toBool(), true);
    QCOMPARE(first.value(u"wupa"_s).toBool(), true);
    QCOMPARE(first.value(u"timeout"_s).toInt(), magicclone::GtuTimeoutMs);
    QCOMPARE(steps.first().expect, u"9000FD07"_s);
    QVERIFY(steps.at(63).command.value(u"data"_s).toString().startsWith(u"CF00000000CD3F"_s));
    QCOMPARE(steps.first().text, u"Block 0: write (Gen 4)"_s);
    QCOMPARE(steps.at(63).text, u"Block 63: write (Gen 4)"_s);
    QCOMPARE(steps.last().text, u"Switch the field off"_s);
    const QList<CommandSequence::Step> pw = magicclone::gtuWrite(blocks.left(16), QByteArray::fromHex("01020304"));
    QCOMPARE(pw.size(), 2);
    QVERIFY(pw.first().command.value(u"data"_s).toString().startsWith(u"CF01020304CD00"_s));
}

void TestTagIdentity::sequenceRunsAllSteps()
{
    CommandSequence seq(m_conn);
    QSignalSpy finished(&seq, &CommandSequence::finished);
    QList<int> progress; // status bar counts, no repeats
    connect(m_conn->processes(), &ProcessTracker::changed, &seq, [&] {
        const int done = m_conn->processes()->done();
        if (done > 0 && (progress.isEmpty() || progress.last() != done))
            progress.append(done);
    });
    const QList<CommandSequence::Step> steps = magicclone::ufuidSeal();
    QVERIFY(seq.start(u"Seal"_s, steps));
    QVERIFY(seq.isRunning());
    for (const CommandSequence::Step &step : steps) {
        // Status bar shows the running step
        QCOMPARE(m_conn->processes()->name(), u"Seal"_s);
        QCOMPARE(m_conn->processes()->step(), step.text);
        QJsonObject cmd = takeCommand();
        const int id = cmd.take(u"id"_s).toInt();
        QCOMPARE(cmd, step.command);
        const QByteArray data = step.expect.isEmpty() ? "" : step.expect.toLatin1();
        m_device->feed(R"({"status":"ok","id":)" + QByteArray::number(id) + R"(,"data":")" + data.toLower()
                       + "\"}\n");
    }
    QCOMPARE(finished.size(), 1);
    QCOMPARE(finished.first().at(0).toBool(), true);
    QCOMPARE(progress.size(), steps.size());
    QCOMPARE(progress.last(), int(steps.size()));
    QVERIFY(!seq.isRunning());
    QCOMPARE(m_conn->processes()->step(), QString());
    QVERIFY(m_device->takeWritten().isEmpty());
}

void TestTagIdentity::sequenceStopsOnWrongAnswer()
{
    CommandSequence seq(m_conn);
    QSignalSpy finished(&seq, &CommandSequence::finished);
    QVERIFY(seq.start(u"Write"_s, magicclone::ufuidWrite(QByteArray(64 * 16, '\0'))));
    for (int tries = 0; tries < 3; ++tries) { // unlocked twice more
        QCOMPARE(finished.size(), 0);
        for (int i = 0; i < 2; ++i)
            answer(takeCommand(), R"("status":"ok","on":true)");
        answer(takeCommand(), R"("status":"ok","data":"","bits":0)"); // no answer to 40
    }
    QCOMPARE(finished.size(), 1);
    QCOMPARE(finished.first().at(0).toBool(), false);
    QVERIFY(finished.first().at(1).toString().contains(u"The tag gave an unexpected answer."_s));
    QVERIFY(m_device->takeWritten().isEmpty());
}

void TestTagIdentity::sequenceStopsOnReaderError()
{
    CommandSequence seq(m_conn);
    QSignalSpy finished(&seq, &CommandSequence::finished);
    QVERIFY(seq.start(u"Write"_s, magicclone::gtuWrite(QByteArray(32, '\0'))));
    for (int tries = 0; tries < 3; ++tries) { // the same block twice more
        QCOMPARE(finished.size(), 0);
        answer(takeCommand(), R"("status":"error","code":"no_tag","message":"No tag detected")");
    }
    QCOMPARE(finished.size(), 1);
    QVERIFY(finished.first().at(1).toString().contains(u"No tag on the reader."_s));
    QVERIFY(m_device->takeWritten().isEmpty());
}

// Backdoor commands take any card: the UID decides
void TestTagIdentity::sequenceBoundToTag()
{
    const QByteArray data = QByteArray::fromHex("0A0B0C0D") + QByteArray(28, '\0');
    const auto steps = magicclone::boundTo(u"3A1C6DAE"_s, magicclone::gtuWrite(data), u"0A0B0C0D"_s);
    QCOMPARE(steps.size(), 4); // select, two blocks, field off
    QCOMPARE(steps.at(0).command.value(u"cmd"_s).toString(), u"select"_s);
    QCOMPARE(steps.at(0).uids, steps.at(2).uids); // the new one only later
    QCOMPARE(steps.at(2).uids, (QStringList{u"3A1C6DAE"_s, u"0A0B0C0D"_s}));
    QVERIFY(steps.at(3).uids.isEmpty());
    // Backdoor: block 0 names the tag
    const auto gen1 = magicclone::boundTo(u"3A1C6DAE"_s, magicclone::ufuidWrite(data), u"0A0B0C0D"_s);
    QCOMPARE(gen1.at(5).command.value(u"data"_s).toString(), u"3000"_s);
    QCOMPARE(gen1.at(5).uids, gen1.at(0).uids);
    CommandSequence seq(m_conn);
    QSignalSpy finished(&seq, &CommandSequence::finished);
    QVERIFY(seq.start(u"Write"_s, steps));
    answer(takeCommand(), R"("status":"ok","uid":"3a1c6dae")");
    answer(takeCommand(), R"("status":"ok","uid":"3A1C6DAE","data":"9000FD07")");
    answer(takeCommand(), R"("status":"ok","uid":"0A0B0C0D","data":"9000FD07")");
    answer(takeCommand(), R"("status":"ok","on":false)");
    QCOMPARE(finished.size(), 1);
    QVERIFY(finished.first().at(0).toBool());

    // Another card before the first write
    finished.clear();
    QVERIFY(seq.start(u"Seal"_s, magicclone::boundTo(u"3A1C6DAE"_s, magicclone::ufuidSeal())));
    answer(takeCommand(), R"("status":"ok","uid":"11223344")");
    QCOMPARE(finished.size(), 1);
    QCOMPARE(finished.first().at(1).toString(),
             u"Tag 11223344 is on the reader instead of tag 3A1C6DAE; nothing written."_s);
    QCOMPARE(seq.failedStep(), 0);
    QCOMPARE(seq.errorCode(), u"tag_mismatch"_s);
    QVERIFY(m_device->takeWritten().isEmpty());

    // Another card later, or no UID
    for (const char *uid : {R"("uid":"11223344",)", ""}) {
        finished.clear();
        QVERIFY(seq.start(u"Write"_s, steps));
        answer(takeCommand(), R"("status":"ok","uid":"3A1C6DAE")");
        answer(takeCommand(), QByteArray(R"("status":"ok",)") + uid + R"("data":"9000FD07")");
        QCOMPARE(finished.size(), 1);
        QVERIFY(!finished.first().at(0).toBool());
        QVERIFY(finished.first().at(1).toString().endsWith(u"stopped."_s));
        QCOMPARE(seq.failedStep(), 1);
        QVERIFY(m_device->takeWritten().isEmpty());
    }
}

void TestTagIdentity::sequenceReportsLostReader()
{
    CommandSequence seq(m_conn);
    QSignalSpy finished(&seq, &CommandSequence::finished);
    QVERIFY(seq.start(u"Write"_s, magicclone::ufuidSeal()));
    m_conn->close();
    QTRY_COMPARE(finished.size(), 1);
    QCOMPARE(finished.first().at(0).toBool(), false);
    QVERIFY(finished.first().at(1).toString().contains(u"did not answer"_s));
}

void TestTagIdentity::sequenceRefusesSecondStart()
{
    CommandSequence seq(m_conn);
    QVERIFY(!seq.start(u"Empty"_s, {}));
    QVERIFY(seq.start(u"Seal"_s, magicclone::ufuidSeal()));
    QVERIFY(!seq.start(u"Seal"_s, magicclone::ufuidSeal()));
    CommandSequence other(m_conn);
    QVERIFY(!other.start(u"Busy"_s, magicclone::ufuidSeal())); // reader busy
    QVERIFY(!other.isRunning());
}

QTEST_MAIN(TestTagIdentity)
#include "tst_tagidentity.moc"

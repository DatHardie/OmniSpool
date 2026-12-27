// NFC-V tags: formats, analysis, writing
#include "core/ndef.h"
#include "core/protocol.h"
#include "core/readerconnection.h"
#include "core/taganalyzer.h"
#include "core/tagreport.h"
#include "core/tagreset.h"
#include "core/type5.h"
#include "core/type5write.h"
#include "fakereaderv.h"
#include "loopbackdevice.h"
#include "qtcore.h"

#include <QElapsedTimer>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QTest>

using namespace Qt::StringLiterals;
using fake::Bytes;

namespace {

// Yes or no to every question
class TestAsker : public Asker
{
public:
    void ask(const Question &question, std::function<void(bool)> answer) override
    {
        asked << question;
        if (before)
            before();
        answer(yes);
    }
    bool yes = true;
    QList<Question> asked;
    std::function<void()> before;
};

QByteArray openPrintTag(int size = 312)
{
    // Container as in utils/nfc_initialize.py
    QByteArray message = ndef::encodeMessage(
        {{ndef::TnfMimeMedia, "application/vnd.openprinttag", QByteArray(100, char(0xA0))}});
    return QByteArray::fromHex("E140") + char(size / 8) + char(0x01) + ndef::wrapTlv(message);
}

void store(fake::TagV &tag, const QByteArray &data)
{
    for (int i = 0; i < data.size(); i++)
        tag.blocks[size_t(i / tag.blockSize)][size_t(i % tag.blockSize)] = uint8_t(data.at(i));
}

} // namespace

class TestType5 : public QObject
{
    Q_OBJECT

private:
    std::unique_ptr<ReaderConnection> m_conn;
    LoopbackDevice *m_device = nullptr;
    std::unique_ptr<FakeReaderV> m_reader;
    QStringList m_log;
    int m_i15 = 0; // i15 commands sent
    int m_sigRequests = 0; // READ SIGNATURE requests
    QString m_sigError;    // reader error for them instead
    QString m_nxpError;    // same for GET NXP SYSTEM INFORMATION
    int m_xfers = 0;       // i15xfer commands so far
    int m_garbleFrom = 0;  // from this one on,
    int m_garble = 0;      // this many answers are noise
    QString m_garbleCode;  // reader error for them, or the usual one

    void connectReader(std::vector<std::shared_ptr<fake::TagV>> tags)
    {
        m_reader = std::make_unique<FakeReaderV>(std::move(tags));
        m_conn = std::make_unique<ReaderConnection>();
        m_device = new LoopbackDevice(m_conn.get());
        m_conn->attachDevice(m_device);
        m_log.clear();
        m_i15 = 0;
        m_sigRequests = 0;
        m_sigError.clear();
        m_nxpError.clear();
        connect(m_conn.get(), &ReaderConnection::logMessage, this, [this](const QString &t) { m_log << t; });
        QJsonObject ready = QJsonDocument::fromJson(FakeReaderV::identity()).object();
        ready.insert(u"status"_s, u"ready"_s);
        m_device->feed(QJsonDocument(ready).toJson(QJsonDocument::Compact) + '\n');
        answer();
        m_conn->setTagWait(100);
    }
    // Answers until nothing more is sent
    void answer()
    {
        QElapsedTimer guard;
        guard.start();
        while (guard.elapsed() < 5000) {
            const QByteArray line = m_device->takeWritten().trimmed();
            if (line.isEmpty()) {
                QCoreApplication::processEvents();
                if (m_conn->isBusy())
                    continue;
                return;
            }
            const QJsonObject cmd = QJsonDocument::fromJson(line).object();
            const QString name = cmd.value(u"cmd"_s).toString();
            m_i15 += name.startsWith(u"i15"_s);
            const QString data = name == u"i15xfer"_s ? cmd.value(u"data"_s).toString().toUpper() : QString();
            const bool sig = data.startsWith(u"BD"_s);
            m_sigRequests += sig;
            const QString error = sig ? m_sigError : data.startsWith(u"AB"_s) ? m_nxpError : QString();
            QJsonObject reply = name == u"subscribe"_s ? QJsonObject{{u"status"_s, u"ok"_s}}
                                : !error.isEmpty() ? QJsonObject{{u"status"_s, u"error"_s}, {u"code"_s, error}}
                                                   : m_reader->handle(cmd);
            // Noise: the reader's own repeats failed, too
            if (name == u"i15xfer"_s && m_xfers++ >= m_garbleFrom && m_garble > 0) {
                --m_garble;
                const bool reads = data.startsWith(u'2') || data.startsWith(u'3');
                const QString usual = reads ? u"read_failed"_s : u"write_failed"_s;
                reply = {{u"status"_s, u"error"_s}, {u"code"_s, m_garbleCode.isEmpty() ? usual : m_garbleCode}};
            }
            reply.insert(u"id"_s, cmd.value(u"id"_s));
            m_device->feed(QJsonDocument(reply).toJson(QJsonDocument::Compact) + '\n');
        }
        QFAIL("no end");
    }
    bool analyse(taganalysis::Report *report, QString *code = nullptr)
    {
        TagAnalyzer analyzer(m_conn.get(), nullptr);
        bool ok = false, done = false;
        connect(&analyzer, &TagAnalyzer::finished, this, [&](bool o) { ok = o; done = true; });
        QString error;
        if (!analyzer.start(&error))
            return false;
        answer();
        *report = analyzer.report();
        if (code)
            *code = analyzer.errorCode();
        return done && ok;
    }
    // A report as the analysis would give it
    static taganalysis::Report slix2Report()
    {
        taganalysis::Report r;
        r.family = taganalysis::Family::Type5;
        r.identity.uid = u"E0040108662F6FBC"_s;
        r.identity.type = proto::TypeIso15693;
        r.type5.blockSize = 4;
        for (int i = 0; i < 80; i++)
            r.type5.blocks << type5::Block{QByteArray(4, '\0'), 0};
        return r;
    }

private slots:
    // SL2S2602 Table 8; ST: DS13519 Table 161
    void chips_data()
    {
        QTest::addColumn<QString>("uid");
        QTest::addColumn<QByteArray>("icRef");
        QTest::addColumn<QString>("chip");
        QTest::addColumn<QString>("maker");
        // UID of the OpenPrintTag specification
        QTest::newRow("SLIX2") << u"E0040108662F6FBC"_s << "01"_ba << u"ICODE SLIX2"_s << u"NXP"_s;
        QTest::newRow("SLIX2, other serial bits") << u"E00401EF00000000"_s << ""_ba << u"ICODE SLIX2"_s << u"NXP"_s;
        QTest::newRow("SLIX") << u"E004011000000000"_s << "01"_ba << u"ICODE SLIX"_s << u"NXP"_s;
        QTest::newRow("SLI") << u"E004010700000000"_s << "01"_ba << u"ICODE SLI"_s << u"NXP"_s;
        QTest::newRow("RFU type bits") << u"E004011800000000"_s << "01"_ba << u"NFC-V tag (NXP)"_s << u"NXP"_s;
        QTest::newRow("other NXP type") << u"E004020800000000"_s << "01"_ba << u"NFC-V tag (NXP)"_s << u"NXP"_s;
        QTest::newRow("ST 04") << u"E002500000000000"_s << "50"_ba << u"ST25DV04KC"_s << u"STMicroelectronics"_s;
        QTest::newRow("ST 16/64") << u"E002510000000000"_s << "51"_ba << u"ST25DV16KC/ST25DV64KC"_s << u"STMicroelectronics"_s;
        QTest::newRow("ST, other") << u"E002240000000000"_s << "24"_ba << u"NFC-V tag (STMicroelectronics)"_s << u"STMicroelectronics"_s;
        QTest::newRow("other maker") << u"E007000000000000"_s << ""_ba << u"NFC-V tag (manufacturer 07)"_s << QString();
        QTest::newRow("no UID") << u"E004"_s << ""_ba << u"NFC-V tag (manufacturer ?)"_s << QString();
    }
    void chips()
    {
        QFETCH(QString, uid);
        QFETCH(QByteArray, icRef);
        QFETCH(QString, chip);
        QFETCH(QString, maker);
        QCOMPARE(type5::chipName(uid, QByteArray::fromHex(icRef)), chip);
        QCOMPARE(type5::manufacturer(uid), maker);
        QCOMPARE(type5::isCounterBlock(uid, 79), chip == u"ICODE SLIX2"_s);
        QVERIFY(!type5::isCounterBlock(uid, 78));
    }

    void systemInformation_data()
    {
        QTest::addColumn<QByteArray>("data");
        QTest::addColumn<bool>("extended");
        QTest::addColumn<bool>("valid");
        QTest::addColumn<int>("blocks");
        QTest::addColumn<int>("size");
        QTest::addColumn<QByteArray>("afi");
        QTest::addColumn<QByteArray>("ic");
        const QByteArray u = "BC6F2F66080104E0"_ba;
        QTest::newRow("all") << "0F"_ba + u + "00A54F0301" << false << true << 80 << 4 << "A5"_ba << "01"_ba;
        QTest::newRow("no size") << "0B"_ba + u + "000051" << false << true << 0 << 0 << "00"_ba << "51"_ba;
        QTest::newRow("nothing") << "00"_ba + u << false << true << 0 << 0 << ""_ba << ""_ba;
        QTest::newRow("256 blocks of 32") << "04"_ba + u + "FFFF" << false << true << 256 << 32 << ""_ba << ""_ba;
        QTest::newRow("extended") << "1F"_ba + u + "0000FF070351" << true << true << 2048 << 4 << "00"_ba << "51"_ba;
        QTest::newRow("one byte short") << "0F"_ba + u + "00A54F03" << false << false << 0 << 0 << ""_ba << ""_ba;
        QTest::newRow("no UID") << "0F"_ba << false << false << 0 << 0 << ""_ba << ""_ba;
        QTest::newRow("empty") << ""_ba << false << false << 0 << 0 << ""_ba << ""_ba;
    }
    void systemInformation()
    {
        QFETCH(QByteArray, data);
        QFETCH(bool, extended);
        const type5::SystemInfo i = type5::parseSystemInfo(QByteArray::fromHex(data), extended);
        QTEST(i.valid, "valid");
        QTEST(i.blocks, "blocks");
        QTEST(i.blockSize, "size");
        QTEST(i.afi.toHex().toUpper(), "afi");
        QTEST(i.icRef.toHex().toUpper(), "ic");
    }

    void readRequests()
    {
        QCOMPARE(type5::readRequest(5, 1, false, false).toHex(), "2005"_ba);
        QCOMPARE(type5::readRequest(5, 32, true, false).toHex(), "23051f"_ba);
        QCOMPARE(type5::readRequest(0x1FF, 1, false, true).toHex(), "30ff01"_ba);
        QCOMPARE(type5::readRequest(0x100, 2, true, true).toHex(), "3300010100"_ba);
        const QJsonObject o = type5::request(u"E0040108662F6FBC"_s, QByteArray::fromHex("2005"), true);
        QCOMPARE(o, (QJsonObject{{u"cmd"_s, u"i15xfer"_s}, {u"uid"_s, u"E0040108662F6FBC"_s},
                                 {u"data"_s, u"2005"_s}, {u"flags"_s, 64}}));
        QVERIFY(!type5::request({}, {}).contains(u"flags"_s));
    }

    void blockAnswers_data()
    {
        QTest::addColumn<int>("bytes");
        QTest::addColumn<int>("count");
        QTest::addColumn<bool>("option");
        QTest::addColumn<int>("blocks");
        QTest::newRow("all") << 20 << 4 << true << 4;
        QTest::newRow("fewer at the end") << 10 << 4 << true << 2;
        QTest::newRow("without status") << 16 << 4 << false << 4;
        QTest::newRow("more than asked") << 25 << 4 << true << 0;
        QTest::newRow("cut") << 19 << 4 << true << 0;
        QTest::newRow("empty") << 0 << 4 << true << 0;
        QTest::newRow("status missing, one block") << 4 << 1 << true << 0;
        // 5 blocks, or 4 with status
        QTest::newRow("ambiguous") << 20 << 5 << true << 0;
    }
    void blockAnswers()
    {
        QFETCH(int, bytes);
        QFETCH(int, count);
        QFETCH(bool, option);
        QByteArray data;
        for (int i = 0; i < bytes; i++)
            data += char(option && i % 5 == 0 ? i / 5 % 2 : i);
        const QList<type5::Block> b = type5::parseBlocks(data, count, 4, option);
        QTEST(int(b.size()), "blocks");
        for (int i = 0; i < b.size(); i++) {
            QCOMPARE(b.at(i).locked, option ? i % 2 : -1);
            QCOMPARE(b.at(i).data, data.mid(option ? i * 5 + 1 : i * 4, 4));
        }
        QVERIFY(type5::parseBlocks(data, count, 0, option).isEmpty());
    }

    void capabilityContainer()
    {
        bool found = false;
        const QByteArray data = openPrintTag();
        QVERIFY(!type5::ndefMessage(data, &found).isEmpty());
        QVERIFY(found);
        for (const char *cc : {"E2402701", "E1400001", "00000000", "E140"}) {
            type5::ndefMessage(QByteArray::fromHex(cc) + data.mid(4), &found);
            QVERIFY2(!found, cc);
        }
        // The message must lie inside the size given
        type5::ndefMessage(QByteArray::fromHex("E1400201") + data.mid(4), &found);
        QVERIFY(!found);
    }

    void analysis_data()
    {
        QTest::addColumn<int>("setup");
        QTest::addColumn<int>("blocks");
        QTest::addColumn<bool>("lockKnown");
        QTest::newRow("SLIX2") << 0 << 80 << true;
        QTest::newRow("ST 04") << 1 << 128 << true;
        QTest::newRow("ST 16: size only in the extended information") << 2 << 512 << true;
        QTest::newRow("no READ MULTIPLE") << 3 << 80 << true;
        QTest::newRow("no lock status") << 4 << 80 << false;
        QTest::newRow("neither") << 5 << 80 << false;
        QTest::newRow("no system information") << 6 << 80 << true;
        QTest::newRow("no answer instead of errors") << 7 << 80 << true;
        QTest::newRow("no system information, mute") << 8 << 80 << true;
    }
    void analysis()
    {
        QFETCH(int, setup);
        QFETCH(int, blocks);
        QFETCH(bool, lockKnown);
        auto tag = setup == 1 ? fake::st25dv() : setup == 2 ? fake::st25dv(512) : fake::slix2();
        tag->hasReadMultiple = setup != 3 && setup != 5;
        tag->hasOption = setup != 4 && setup != 5;
        tag->hasSystemInfo = setup != 6 && setup != 8;
        tag->silentErrors = setup >= 7;
        tag->dsfid = 0xA5;
        tag->locked = {3, 70};
        for (int i = 0; i < blocks; i++)
            tag->blocks[size_t(i)] = {uint8_t(i), uint8_t(i >> 8), 0x55, 0xAA};
        const auto before = tag->blocks;
        connectReader({tag});
        taganalysis::Report r;
        QVERIFY(analyse(&r));
        QCOMPARE(r.family, taganalysis::Family::Type5);
        QCOMPARE(r.identity.uid, FakeReaderV::printed(tag->uid.data()));
        QCOMPARE(r.identity.dsfid.toHex(), "a5"_ba);
        QCOMPARE(int(r.type5.blocks.size()), blocks);
        QCOMPARE(r.type5.blockSize, 4);
        if (setup == 3) // READ MULTIPLE once, plus NXP information and signature
            QCOMPARE(m_i15, 2 + 1 + 80 + 1 + 1);
        for (int i = 0; i < blocks; i++) {
            QCOMPARE(r.type5.blocks.at(i).data, QByteArray(reinterpret_cast<const char *>(before[size_t(i)].data()), 4));
            QCOMPARE(r.type5.blocks.at(i).locked, lockKnown ? int(tag->locked.count(i)) : -1);
        }
        QVERIFY(type5::toCore(r.type5).unreadableBlocks().empty());
        QCOMPARE(r.content, taganalysis::Content::Unknown);
        QVERIFY(!tagreset::plan(r).possible());
        // Reading only
        QCOMPARE(tag->writes + tag->others, 0);
        QVERIFY(tag->blocks == before);
        QCOMPARE(tag->unreadable, 0);
        // Missing abilities are no errors
        for (const QString &line : std::as_const(m_log))
            QVERIFY2(!line.contains(u"error"_s, Qt::CaseInsensitive), qPrintable(line));
    }

    void protectedBlocks_data()
    {
        QTest::addColumn<bool>("st");
        QTest::addColumn<QList<int>>("closed");
        QTest::addColumn<int>("commands"); // ST sends the blocks before
        for (bool st : {false, true}) {
            const char *chip = st ? "ST" : "SLIX2";
            // SLIX2: GET NXP SYSTEM INFORMATION and READ SIGNATURE
            QTest::addRow("%s, first", chip) << st << QList<int>{0} << (st ? 38 : 40);
            QTest::addRow("%s, first page", chip) << st << QList<int>{0, 1, 2, 3} << (st ? 41 : 43);
            QTest::addRow("%s, in the middle", chip) << st << QList<int>{40, 41, 42, 43} << (st ? 38 : 39);
            QTest::addRow("%s, last", chip) << st << QList<int>{78, 79} << (st ? 8 : 23);
        }
    }
    void protectedBlocks()
    {
        QFETCH(bool, st);
        QFETCH(QList<int>, closed);
        auto tag = st ? fake::st25dv(80) : fake::slix2();
        for (int b : closed)
            tag->readProtected.insert(b);
        connectReader({tag});
        taganalysis::Report r;
        QVERIFY(analyse(&r));
        QCOMPARE(int(r.type5.blocks.size()), 80);
        QCOMPARE(qtcore::toList(type5::toCore(r.type5).unreadableBlocks()), closed);
        // The lock status of the others is known
        for (int i = 0; i < 80; i++)
            QCOMPARE(r.type5.blocks.at(i).locked, closed.contains(i) ? -1 : 0);
        QCOMPARE(r.content, taganalysis::Content::Unknown); // not "empty"
        QTEST(m_i15, "commands");
    }

    // READ SIGNATURE: SL2S2602 9.5.3.20
    void signature_data()
    {
        QTest::addColumn<int>("setup");
        QTest::addColumn<ntagsig::Origin>("origin");
        QTest::addColumn<int>("tries");
        QTest::newRow("genuine") << 0 << ntagsig::Origin::Nxp << 1;
        QTest::newRow("signature of another tag") << 1 << ntagsig::Origin::Other << 1;
        QTest::newRow("refused") << 2 << ntagsig::Origin::Other << 1;
        QTest::newRow("no answer") << 3 << ntagsig::Origin::Other << 3;
        QTest::newRow("ST") << 4 << ntagsig::Origin::Unknown << 0;
        QTest::newRow("genuine, answer lost once") << 5 << ntagsig::Origin::Nxp << 2;
        QTest::newRow("genuine, answer lost twice") << 6 << ntagsig::Origin::Nxp << 3;
        QTest::newRow("genuine, answer always lost") << 7 << ntagsig::Origin::Other << 3;
        QTest::newRow("reader error") << 8 << ntagsig::Origin::Unknown << 1;
        QTest::newRow("NXP information unanswered") << 9 << ntagsig::Origin::Nxp << 1;
    }
    void signature()
    {
        QFETCH(int, setup);
        QFETCH(ntagsig::Origin, origin);
        const bool genuine = setup == 0 || setup >= 5;
        auto tag = setup == 4 ? fake::st25dv() : genuine ? fake::slix2Genuine() : fake::slix2();
        if (setup == 1)
            tag->signature = fake::slix2Genuine()->signature;
        tag->silentErrors = setup == 3;
        tag->signatureLost = setup >= 5 && setup <= 7 ? setup - 4 : 0;
        connectReader({tag});
        if (setup == 8)
            m_sigError = u"internal"_s;
        if (setup == 9)
            m_nxpError = u"write_failed"_s;
        taganalysis::Report r;
        QVERIFY(analyse(&r));
        QTEST(r.identity.origin(), "origin");
        QTEST(m_sigRequests, "tries");
        // Reader error: not checked, no claim
        const bool read = setup != 4 && setup != 8;
        QCOMPARE(r.identity.sigRead, read);
        const QByteArray answered(reinterpret_cast<const char *>(tag->signature.data()),
                                  qsizetype(tag->signature.size()));
        const QByteArray expected = setup <= 1 || setup == 5 || setup == 6 || setup == 9 ? answered : QByteArray();
        QCOMPARE(r.identity.sig, expected);
        QCOMPARE(r.type5.nxp.valid, setup != 4 && setup != 9);
        QCOMPARE(int(r.type5.blocks.size()), setup == 4 ? 128 : 80);
        QCOMPARE(tag->writes + tag->others, 0);
        // Missing signature: a warning, no reader error
        for (const QString &line : std::as_const(m_log)) {
            if (setup != 8)
                QVERIFY2(!line.contains(u"error"_s, Qt::CaseInsensitive), qPrintable(line));
        }
        const QJsonObject tagJson = tagreport::identityJson(r.identity);
        QCOMPARE(tagJson.value(u"nxp_original"_s),
                 read ? QJsonValue(origin == ntagsig::Origin::Nxp) : QJsonValue(QJsonValue::Null));
        QCOMPARE(tagJson.value(u"iso15693"_s).toObject().value(u"sig"_s),
                 read ? QJsonValue(QString::fromLatin1(expected.toHex().toUpper())) : QJsonValue(QJsonValue::Null));
    }

    void content_data()
    {
        QTest::addColumn<QByteArray>("data");
        QTest::addColumn<taganalysis::Content>("content");
        using C = taganalysis::Content;
        QTest::newRow("zeros") << QByteArray() << C::Empty;
        QTest::newRow("OpenPrintTag") << openPrintTag() << C::OpenPrintTag;
        QTest::newRow("empty NDEF") << QByteArray::fromHex("E14027010300FE") << C::Empty;
        QTest::newRow("other NDEF")
            << QByteArray(QByteArray::fromHex("E1402701")
                          + ndef::wrapTlv(ndef::encodeMessage({{1, "U", "\x04openprinttag.org"}})))
            << C::Ndef;
        QTest::newRow("other MIME type")
            << QByteArray(QByteArray::fromHex("E1402701")
                          + ndef::wrapTlv(ndef::encodeMessage({{ndef::TnfMimeMedia, "text/plain", "x"}})))
            << C::Ndef;
        QTest::newRow("binary") << QByteArray::fromHex("0102030405") << C::Unknown;
        QTest::newRow("container only") << QByteArray::fromHex("E1402701") << C::Unknown;
    }
    void content()
    {
        QFETCH(QByteArray, data);
        QFETCH(taganalysis::Content, content);
        auto tag = fake::slix2();
        store(*tag, data);
        tag->blocks[79] = {0x07, 0x01, 0x00, 0x00}; // counter: no content
        connectReader({tag});
        taganalysis::Report r;
        QVERIFY(analyse(&r));
        QCOMPARE(r.content, content);
    }

    // Tag taken away at every request
    // Noise is no locked or missing memory
    void analysisWithNoise_data()
    {
        QTest::addColumn<int>("inARow");
        QTest::newRow("once") << 1;
        QTest::newRow("twice") << 2;
    }
    void analysisWithNoise()
    {
        QFETCH(int, inARow);
        auto tag = fake::slix2();
        tag->locked = {3};
        connectReader({tag});
        taganalysis::Report want;
        m_xfers = 0;
        QVERIFY(analyse(&want));
        const int xfers = m_xfers;
        QVERIFY(xfers > 4);
        for (int k = 0; k < xfers; ++k) {
            taganalysis::Report r;
            m_xfers = 0;
            m_garbleFrom = k;
            m_garble = inARow;
            QVERIFY(analyse(&r));
            QCOMPARE(m_garble, 0);
            const QByteArray at = QByteArray::number(k);
            QCOMPARE(r.type5.blocks.size(), want.type5.blocks.size());
            for (int i = 0; i < want.type5.blocks.size(); ++i) {
                QVERIFY2(r.type5.blocks.at(i).data == want.type5.blocks.at(i).data, at);
                QVERIFY2(r.type5.blocks.at(i).locked == want.type5.blocks.at(i).locked, at);
            }
            QVERIFY2(r.type5.nxp.valid && r.identity.sig == want.identity.sig, at);
            QVERIFY2(r.identity.system.afi == want.identity.system.afi, at);
        }
    }

    // One answer lost anywhere: the same report
    void analysisLosesOne_data()
    {
        QTest::addColumn<bool>("slix2");
        QTest::addColumn<QString>("code");
        for (const QString &code : {u"tag_lost"_s, u"read_failed"_s}) {
            QTest::addRow("ICODE SLIX2, %s", qPrintable(code)) << true << code;
            QTest::addRow("ST25DV64KC, %s", qPrintable(code)) << false << code; // size in 3Bh only
        }
    }
    void analysisLosesOne()
    {
        QFETCH(bool, slix2);
        QFETCH(QString, code);
        auto tag = slix2 ? fake::slix2() : fake::st25dv(2048);
        tag->locked = {3};
        connectReader({tag});
        const auto reset = qScopeGuard([this] { m_garbleCode.clear(); });
        taganalysis::Report want;
        m_xfers = 0;
        QVERIFY(analyse(&want));
        const int xfers = m_xfers;
        QVERIFY(xfers > 4);
        for (int k = 0; k < xfers; ++k) {
            taganalysis::Report r;
            m_xfers = 0;
            m_garbleFrom = k;
            m_garble = 1;
            m_garbleCode = code;
            QString error;
            QVERIFY2(analyse(&r, &error), qPrintable(u"%1: %2"_s.arg(k).arg(error)));
            QCOMPARE(m_garble, 0);
            const QByteArray at = QByteArray::number(k);
            QVERIFY2(r.type5.blockSize == want.type5.blockSize, at);
            QCOMPARE(r.type5.blocks.size(), want.type5.blocks.size());
            for (int i = 0; i < want.type5.blocks.size(); ++i) {
                QVERIFY2(r.type5.blocks.at(i).data == want.type5.blocks.at(i).data, at);
                QVERIFY2(r.type5.blocks.at(i).locked == want.type5.blocks.at(i).locked, at);
            }
            QVERIFY2(r.identity.system.blocks == want.identity.system.blocks, at);
            // The signature tells its failures itself
            if (code == u"tag_lost"_s)
                QVERIFY2(r.type5.nxp.valid == want.type5.nxp.valid && r.identity.sig == want.identity.sig, at);
        }
        // Lost for good: code of the first loss
        if (code == u"tag_lost"_s) {
            for (int k = 0; k < xfers; ++k) {
                taganalysis::Report r;
                m_xfers = 0;
                m_garbleFrom = k;
                m_garble = 1000;
                QString error;
                QVERIFY(!analyse(&r, &error));
                QCOMPARE(error, code);
                QCOMPARE(m_xfers, k + 2);
            }
            m_garble = 0;
        }
    }

    void analysisTagGone()
    {
        for (int at = 0;; ++at) {
            auto tag = fake::slix2();
            tag->readProtected = {40}; // also the single reads
            tag->removeAt = at;
            connectReader({tag});
            taganalysis::Report r;
            QString code;
            const bool ok = analyse(&r, &code);
            if (!tag->gone) {
                QVERIFY(ok);
                QVERIFY(at > 20); // reached the single reads
                break;
            }
            QVERIFY2(!ok, qPrintable(QString::number(at)));
            QVERIFY2(code == u"no_tag"_s || code == u"tag_lost"_s, qPrintable(code));
        }
    }

    void otherTagDuringAnalysis()
    {
        auto tag = fake::slix2();
        auto other = fake::st25dv();
        other->gone = true;
        connectReader({tag, other});
        TagAnalyzer analyzer(m_conn.get(), nullptr);
        QSignalSpy done(&analyzer, &TagAnalyzer::finished);
        QString error;
        QVERIFY(analyzer.start(&error));
        connect(m_conn.get(), &ReaderConnection::lineSent, this, [&](const QByteArray &line) {
            if (line.contains("i15xfer") && tag->requests > 4) {
                tag->gone = true;
                other->gone = false;
            }
        });
        answer();
        QCOMPARE(done.size(), 1);
        QVERIFY(!done.at(0).at(0).toBool());
        QCOMPARE(analyzer.errorCode(), u"tag_mismatch"_s);
    }

    void writeCheck_data()
    {
        QTest::addColumn<int>("change");
        QTest::addColumn<int>("block");
        QTest::addColumn<int>("bytes");
        QTest::addColumn<QString>("reason"); // empty: allowed
        QTest::newRow("first block") << 0 << 0 << 4 << QString();
        QTest::newRow("last data block") << 0 << 78 << 4 << QString();
        QTest::newRow("counter") << 0 << 79 << 4 << u"Block 79 of an ICODE SLIX2 holds a counter, not data."_s;
        QTest::newRow("behind the end") << 0 << 80 << 4 << u"The tag has no block 80 (last block: 79)."_s;
        QTest::newRow("negative") << 0 << -1 << 4 << u"The tag has no block -1 (last block: 79)."_s;
        QTest::newRow("too short") << 0 << 5 << 3 << u"A block of this tag has 4 bytes, not 3."_s;
        QTest::newRow("too long") << 0 << 5 << 5 << u"A block of this tag has 4 bytes, not 5."_s;
        QTest::newRow("no data") << 0 << 5 << 0 << u"A block of this tag has 4 bytes, not 0."_s;
        QTest::newRow("locked") << 1 << 5 << 4 << u"Block 5 is locked."_s;
        QTest::newRow("another one is locked") << 1 << 6 << 4 << QString();
        QTest::newRow("lock status unknown") << 2 << 5 << 4 << u"The tag does not tell whether block 5 is locked."_s;
        QTest::newRow("not readable") << 3 << 5 << 4
            << u"Block 5 is not readable (password protection); the result could not be checked."_s;
        QTest::newRow("no tag") << 4 << 5 << 4 << u"No tag identified."_s;
        QTest::newRow("MIFARE Classic") << 5 << 5 << 4 << u"This needs an NFC-V tag (ISO 15693)."_s;
        QTest::newRow("memory not read") << 6 << 5 << 4 << u"The memory of the tag could not be read."_s;
        QTest::newRow("block 79 of another chip") << 7 << 79 << 4 << QString();
        QTest::newRow("block 255") << 8 << 255 << 4 << QString();
        QTest::newRow("block 256") << 8 << 256 << 4 << u"Only blocks 0 to 255 can be written."_s;
    }
    void writeCheck()
    {
        QFETCH(int, change);
        QFETCH(int, block);
        QFETCH(int, bytes);
        QFETCH(QString, reason);
        taganalysis::Report r = slix2Report();
        if (change == 1)
            r.type5.blocks[5].locked = 1;
        else if (change == 2)
            r.type5.blocks[5].locked = -1;
        else if (change == 3)
            r.type5.blocks[5] = type5::Block();
        else if (change == 4)
            r = taganalysis::Report();
        else if (change == 5)
            r.family = taganalysis::Family::Classic;
        else if (change == 6)
            r.type5 = type5::Memory();
        else if (change == 7)
            r.identity.uid = u"E002500000000000"_s;
        else if (change == 8)
            r.type5.blocks = QList<type5::Block>(512, type5::Block{QByteArray(4, '\0'), 0});
        QCOMPARE(writecheck::type5Block(r, block, QByteArray(bytes, 'x')),
                 reason.isEmpty() ? QStringList() : QStringList{reason});
        // Every other mode refuses NFC-V tags
        if (change == 0) {
            QVERIFY(!writecheck::openSpool(r, "x").isEmpty());
            QVERIFY(!writecheck::openSpoolUnprotect(r).isEmpty());
            QVERIFY(!writecheck::bambuClone(r).isEmpty());
            QVERIFY(!writecheck::sectorScan(r).isEmpty());
        }
    }

    void writeBlock()
    {
        auto tag = fake::slix2();
        tag->blocks[7] = {1, 2, 3, 4};
        auto neighbour = fake::slix2({0xE0, 0x04, 0x01, 0x08, 9, 9, 9, 9});
        connectReader({tag, neighbour});
        m_conn->setExpectedUid(FakeReaderV::printed(tag->uid.data()));
        TestAsker asker;
        Type5Write flow(m_conn.get(), &asker);
        QSignalSpy done(&flow, &Type5Write::finished);
        QVERIFY(flow.start(7, QByteArray::fromHex("CAFE0001")));
        QVERIFY(!flow.start(8, QByteArray::fromHex("CAFE0001"))); // runs already
        answer();
        QCOMPARE(done.size(), 1);
        QVERIFY(done.at(0).at(0).toBool());
        QVERIFY(tag->blocks[7] == (Bytes{0xCA, 0xFE, 0x00, 0x01}));
        QVERIFY(tag->blocks[8] == Bytes(4, 0));
        QCOMPARE(tag->writes, 1);
        QCOMPARE(neighbour->writes, 0);
        QCOMPARE(flow.result().before, QByteArray::fromHex("01020304"));
        QCOMPARE(flow.result().code, QString());
        QCOMPARE(asker.asked.size(), 1);
        QCOMPARE(asker.asked.first().id, u"block-write"_s);
        QVERIFY(asker.asked.first().text.contains(u"Now: 01 02 03 04"_s));
        QVERIFY(asker.asked.first().text.contains(u"New: CA FE 00 01"_s));
    }

    // Nothing is sent that could write
    void writeRefused_data()
    {
        QTest::addColumn<int>("setup");
        QTest::addColumn<QString>("code");
        QTest::newRow("locked block") << 0 << u"refused"_s;
        QTest::newRow("answer no") << 1 << u"declined"_s;
        QTest::newRow("lock status unknown") << 2 << u"refused"_s;
        QTest::newRow("no tag") << 3 << u"no_tag"_s;
        QTest::newRow("another tag after the question") << 4 << u"tag_mismatch"_s;
        QTest::newRow("tag gone after the question") << 5 << u"no_tag"_s;
    }
    void writeRefused()
    {
        QFETCH(int, setup);
        QFETCH(QString, code);
        auto tag = fake::slix2();
        auto other = fake::slix2({0xE0, 0x04, 0x01, 0x08, 9, 9, 9, 9});
        other->gone = true;
        if (setup == 0)
            tag->locked = {7};
        tag->hasOption = setup != 2;
        tag->gone = setup == 3;
        connectReader({tag, other});
        TestAsker asker;
        asker.yes = setup != 1;
        asker.before = [&] {
            tag->gone = setup >= 4;
            other->gone = setup != 4;
        };
        Type5Write flow(m_conn.get(), &asker);
        QSignalSpy done(&flow, &Type5Write::finished);
        QVERIFY(flow.start(7, QByteArray::fromHex("CAFE0001")));
        answer();
        QCOMPARE(done.size(), 1);
        QVERIFY(!done.at(0).at(0).toBool());
        QCOMPARE(flow.result().code, code);
        QCOMPARE(tag->writes + other->writes, 0);
    }

    void readerWithoutNfcV()
    {
        ReaderConnection conn;
        auto *device = new LoopbackDevice(&conn);
        conn.attachDevice(device);
        device->feed(R"({"status":"ready","fw":39,"proto":22,"readers":[{"chip":"MFRC522","rf":["14a"]}]})" "\n");
        device->takeWritten();
        TestAsker asker;
        Type5Write flow(&conn, &asker);
        QStringList log;
        connect(&flow, &Type5Write::logMessage, this, [&log](const QString &text) { log << text; });
        QVERIFY(!flow.start(7, QByteArray::fromHex("CAFE0001")));
        QCOMPARE(flow.result().code, u"not_supported"_s);
        QVERIFY(flow.result().message.contains(u"MFRC522"_s));
        QCOMPARE(log, QStringList{flow.result().message});
        QVERIFY(device->takeWritten().isEmpty());
    }

    void writeFails_data()
    {
        QTest::addColumn<int>("setup");
        QTest::addColumn<QString>("code");
        QTest::addColumn<QString>("message");
        QTest::newRow("password protection") << 0 << u"write_failed"_s
                                             << u"The tag refused to write block 7 (error 0F)."_s;
        QTest::newRow("nothing stored") << 1 << u"verify_failed"_s
                                        << u"Block 7 reads back as 00 00 00 00, not as written."_s;
    }
    void writeFails()
    {
        QFETCH(int, setup);
        auto tag = fake::slix2();
        if (setup == 0)
            tag->writeProtected = {7};
        tag->badWrites = setup == 1;
        connectReader({tag});
        TestAsker asker;
        Type5Write flow(m_conn.get(), &asker);
        QVERIFY(flow.start(7, QByteArray::fromHex("CAFE0001")));
        answer();
        QTEST(flow.result().code, "code");
        QTEST(flow.result().message, "message");
        QCOMPARE(tag->writes, 1); // never repeated
    }

    // Gone at every request
    void writeTagGone_data()
    {
        QTest::addColumn<bool>("after");
        QTest::newRow("before the request") << false;
        QTest::newRow("after the request") << true;
    }
    void writeTagGone()
    {
        QFETCH(bool, after);
        QSet<QString> codes;
        for (int at = 0;; ++at) {
            auto tag = fake::slix2();
            tag->removeAt = at;
            tag->removeAfterAction = after;
            connectReader({tag});
            TestAsker asker;
            Type5Write flow(m_conn.get(), &asker);
            QSignalSpy done(&flow, &Type5Write::finished);
            QVERIFY(flow.start(7, QByteArray::fromHex("CAFE0001")));
            answer();
            QCOMPARE(done.size(), 1);
            const QString code = flow.result().code;
            codes << code;
            const bool written = tag->blocks[7] != Bytes(4, 0);
            if (!tag->gone) {
                QCOMPARE(code, QString());
                break;
            }
            QVERIFY(!done.at(0).at(0).toBool());
            // Written, or perhaps: never "no tag"
            if (written || tag->writes > 0)
                QVERIFY2(code == u"write_failed"_s || code == u"verify_failed"_s, qPrintable(code));
            else
                QVERIFY2(code == u"no_tag"_s || code == u"tag_lost"_s || code == u"write_failed"_s,
                         qPrintable(code));
        }
        QVERIFY(codes.contains(u"write_failed"_s));
        QVERIFY(codes.contains(u"verify_failed"_s));
        QVERIFY(codes.contains(u"no_tag"_s));
    }
};

QTEST_GUILESS_MAIN(TestType5)
#include "tst_type5.moc"

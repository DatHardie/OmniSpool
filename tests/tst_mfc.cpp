#include "core/mfc.h"
#include "core/mfcndefjob.h"
#include "core/corebridge.h"
#include "core/tagreset.h"
#include "core/processtracker.h"
#include "core/protocol.h"
#include "core/readerconnection.h"
#include "barcheck.h"
#include "fakeclassic.h"
#include "loopbackdevice.h"

#include <QJsonDocument>
#include <QSignalSpy>
#include <QTest>

using namespace Qt::StringLiterals;

namespace {

QByteArray h(const char *hex)
{
    return QByteArray::fromHex(hex);
}

QByteArray bambuKeyA(int sector)
{
    return QByteArray(6, char(0xA0 + sector));
}

QByteArray bambuKeyB(int sector)
{
    return QByteArray(6, char(0xB0 + sector));
}

// Clone as written to a magic tag
void makeBambuClone(FakeClassic &tag)
{
    for (int s = 0; s < 16; ++s) {
        tag.setTrailer(s, bambuKeyA(s), mfc::accessBytes({2, 2, 2, 5}), 0x69, bambuKeyB(s));
        for (int b = qMax(1, s * 4); b < s * 4 + 3; ++b)
            tag.memory.replace(b * 16, 16, QByteArray(16, char(0x11)));
    }
}

bool isTransport(const FakeClassic &tag, int sector)
{
    const QByteArray ff = mfc::transportKey();
    if (tag.block(mfc::trailerBlock(sector)) != mfc::trailer(ff, h("FF0780"), 0x69, ff))
        return false;
    for (int b = qMax(1, sector * 4); b < sector * 4 + 3; ++b) {
        if (tag.block(b) != QByteArray(16, '\0'))
            return false;
    }
    return true;
}

} // namespace

class TestMfc : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void accessBytesKnownValues();
    void accessBytesRoundTrip();
    void accessBytesInvalid();
    void accessHelpers();
    void madCrcMatchesReferenceTags();
    void geometry();
    void layout();
    void tlvBoundaries();
    void parseMad();
    void dataArea();
    void planNdefMatchesEsphomeFormat();
    void planNdef4k();
    void planNdefProtection();
    void planNdefInvalid();
    void planTrailers();

    void jobWritesBlankTagAndReadsBack();
    void jobWritesBlank4k();
    void jobPasswordNeedsKey();
    void jobLockIsFinal();
    void jobRemovesPassword();
    void jobRecoversPartlyWrittenTag();
    void jobKeepsForeignMadKey();
    void jobLockStopsAnywhere_data();
    void jobLockStopsAnywhere();
    void jobLockWithForeignMadKey();
    void jobMadSectorGone();
    void jobFirstFormatResumes_data();
    void jobFirstFormatResumes();
    void jobMixedSectorKeys();
    void jobKeepsProtection();
    void jobHalfProtectedTag();
    void jobKeyMissingLater_data();
    void jobKeyMissingLater();
    void jobSectorNotWritable();
    void jobRefusesForeignTags();
    void jobRefusesOtherApplications();
    void jobInvalidRequests();
    void jobReportsLostReader();

    void resetBambuClone();
    void resetResumesPartlyResetTag();
    void resetNeedsKeyB();
    void resetNeedsKeyA();
    void resetChecksReadBack();
    void resetInvalidRequests();
    void resetReportsLostReader();
    void statusBarSteps();

private:
    // Lets the fake answer until the job stops
    void run(FakeClassic &tag);
    QList<QVariant> start(const mfcndef::Request &request, FakeClassic &tag);
    mfcndef::Request request(MfcNdefJob::Kind kind, const FakeClassic &tag) const;
    int readerErrors() const;
    QString errorCode() const { return QString::fromStdString(m_job->outcome().code); }
    tagreset::Plan resetRequest(const FakeClassic &tag) const;
    QList<QVariant> startReset(const tagreset::Plan &request, FakeClassic &tag);

    ReaderConnection *m_conn = nullptr;
    LoopbackDevice *m_device = nullptr;
    MfcNdefJob *m_job = nullptr;
    QSignalSpy *m_finished = nullptr;
    QSignalSpy *m_log = nullptr;
    QSignalSpy *m_connLog = nullptr;
    TagResetJob *m_reset = nullptr;
    QSignalSpy *m_resetFinished = nullptr;
    QList<int> m_resetProgress; // status bar counts, no repeats
    QList<int> m_bar;           // of the last job, percent
    QStringList m_steps; // status bar steps, no repeats
};

void TestMfc::init()
{
    m_conn = new ReaderConnection;
    m_device = new LoopbackDevice(m_conn);
    m_conn->attachDevice(m_device);
    m_device->feed(R"({"status":"ready","device":"D","fw":32,"proto":16,)"
                   R"("cmds":["ping","select","mfcread","mfcwrite"],"maxline":8192,"maxdata":8192})" "\n");
    m_job = new MfcNdefJob(m_conn, m_conn);
    m_finished = new QSignalSpy(m_job, &MfcNdefJob::finished);
    m_log = new QSignalSpy(m_job, &MfcNdefJob::logMessage);
    m_connLog = new QSignalSpy(m_conn, &ReaderConnection::logMessage);
    m_reset = new TagResetJob(m_conn, m_conn);
    m_resetFinished = new QSignalSpy(m_reset, &TagResetJob::finished);
    m_steps.clear();
    connect(m_conn->processes(), &ProcessTracker::changed, m_conn, [this] {
        const QString step = m_conn->processes()->step();
        if (!step.isEmpty() && (m_steps.isEmpty() || m_steps.last() != step))
            m_steps.append(step);
        const int done = m_conn->processes()->done();
        if (done > 0 && (m_resetProgress.isEmpty() || m_resetProgress.last() != done))
            m_resetProgress.append(done);
    });
}

void TestMfc::cleanup()
{
    delete m_finished;
    delete m_log;
    delete m_connLog;
    delete m_resetFinished;
    delete m_conn;
}

// Bambu keys first, then 00 and FF
tagreset::Plan TestMfc::resetRequest(const FakeClassic &tag) const
{
    osc::tagreset::Plan plan;
    plan.strategy = tagreset::Strategy::Classic;
    osc::mfcreset::Request &r = plan.classic;
    r.uid = corebridge::toStd(tag.uid);
    r.tagBlocks = tag.blocks();
    const auto keys = [](std::initializer_list<QByteArray> list) {
        std::vector<osc::Bytes> out;
        for (const QByteArray &key : list)
            out.push_back(corebridge::toBytes(key));
        return out;
    };
    for (int s = 0; s < 16; ++s) {
        r.keysA.push_back(keys({bambuKeyA(s), QByteArray(6, '\0'), mfc::transportKey()}));
        r.keysB.push_back(keys({bambuKeyB(s), QByteArray(6, '\0')}));
    }
    return tagreset::fromCore(plan);
}

QList<QVariant> TestMfc::startReset(const tagreset::Plan &request, FakeClassic &tag)
{
    m_resetFinished->clear();
    m_resetProgress.clear();
    QString error;
    if (!m_reset->start(request, &error))
        return {false, error};
    for (int guard = 0; guard < 400 && m_reset->isRunning(); ++guard) {
        const QByteArray line = m_device->takeWritten();
        if (line.isEmpty())
            return {false, u"job waits without a command"_s};
        const QJsonObject reply = tag.handle(QJsonDocument::fromJson(line).object());
        m_device->feed(QJsonDocument(reply).toJson(QJsonDocument::Compact) + '\n');
    }
    if (m_reset->isRunning() || m_resetFinished->size() != 1)
        return {false, u"finished %1 times"_s.arg(m_resetFinished->size())};
    return m_resetFinished->takeFirst();
}

int TestMfc::readerErrors() const
{
    int n = 0;
    for (const QList<QVariant> &args : *m_connLog)
        n += args.at(0).toString().startsWith(u"Reader error:"_s) ? 1 : 0;
    return n;
}

void TestMfc::run(FakeClassic &tag)
{
    BarCheck bar(m_conn->processes());
    for (int guard = 0; guard < 400 && m_job->isRunning(); ++guard) {
        const QByteArray line = m_device->takeWritten();
        QVERIFY2(!line.isEmpty(), "job waits without a command");
        const QJsonObject cmd = QJsonDocument::fromJson(line).object();
        const QJsonObject reply = tag.handle(cmd);
        // As the firmware: one event per sector
        for (int i = 1; i < 4; ++i)
            m_device->feed(R"({"status":"event","event":"progress","done":)" + QByteArray::number(i) + ",\"total\":4}\n");
        m_device->feed(QJsonDocument(reply).toJson(QJsonDocument::Compact) + '\n');
    }
    QVERIFY(!m_job->isRunning());
    m_bar = bar.steps;
}

QList<QVariant> TestMfc::start(const mfcndef::Request &req, FakeClassic &tag)
{
    m_finished->clear();
    QString error;
    const int writes = tag.writes;
    if (!m_job->start(mfcndef::toCore(req), &error))
        return {false, error, QByteArray()};
    run(tag);
    if (m_finished->size() != 1)
        return {false, u"finished %1 times"_s.arg(m_finished->size()), QByteArray()};
    const bool ok = m_finished->first().at(0).toBool();
    // write_failed exactly when a write was sent
    if (!ok && (errorCode() == u"write_failed"_s) != (tag.writes > writes))
        QTest::qFail(qPrintable(u"code "_s + errorCode()), __FILE__, __LINE__);
    return m_finished->takeFirst();
}

mfcndef::Request TestMfc::request(MfcNdefJob::Kind kind, const FakeClassic &tag) const
{
    mfcndef::Request r;
    r.kind = kind;
    r.uid = tag.uid;
    r.tagBlocks = tag.blocks();
    return r;
}

void TestMfc::accessBytesKnownValues()
{
    // Transport, AN1304 read/write, MAD, AN1304 read-only
    QCOMPARE(mfc::accessBytes({0, 0, 0, 1}), h("FF0780"));
    QCOMPARE(mfc::accessBytes({0, 0, 0, 3}), h("7F0788"));
    QCOMPARE(mfc::accessBytes({4, 4, 4, 3}), h("787788"));
    QCOMPARE(mfc::accessBytes({2, 2, 2, 6}), h("078F0F"));
}

void TestMfc::accessBytesRoundTrip()
{
    for (int v = 0; v < 8 * 8 * 8 * 8; ++v) {
        const mfc::Conditions c{quint8(v & 7), quint8((v >> 3) & 7), quint8((v >> 6) & 7),
                                quint8((v >> 9) & 7)};
        const QByteArray bytes = mfc::accessBytes(c);
        QVERIFY(mfc::accessBytesValid(bytes));
        mfc::Conditions back{};
        QVERIFY(mfc::decodeAccess(bytes, &back));
        QCOMPARE(back, c);
    }
}

void TestMfc::accessBytesInvalid()
{
    mfc::Conditions c{};
    for (const QByteArray &bad : {QByteArray(), h("FF07"), h("FF078000"), h("FF0781"), h("FE0780"),
                                  h("FF0F80"), h("000000"), h("FFFFFF")}) {
        QVERIFY2(!mfc::accessBytesValid(bad), bad.toHex().constData());
        QVERIFY(!mfc::decodeAccess(bad, &c));
    }
}

void TestMfc::accessHelpers()
{
    mfc::Protection p = mfc::Protection::Lock;
    QVERIFY(mfc::protectionOf(h("7F0788"), &p));
    QCOMPARE(p, mfc::Protection::None);
    QVERIFY(mfc::protectionOf(h("787788"), &p));
    QCOMPARE(p, mfc::Protection::Password);
    QVERIFY(mfc::protectionOf(h("078F0F"), &p));
    QCOMPARE(p, mfc::Protection::Lock);
    QVERIFY(!mfc::protectionOf(h("FF0780"), &p));
    QVERIFY(!mfc::protectionOf(h("FF0781"), &p));

    QVERIFY(mfc::writableWithKeyA(h("FF0780")));
    QVERIFY(!mfc::writableWithKeyA(h("7F0788")));
    QVERIFY(!mfc::writableWithKeyA(h("FF0781")));
    QVERIFY(mfc::writableWithKeyB(h("7F0788")));
    QVERIFY(mfc::writableWithKeyB(h("787788")));
    QVERIFY(!mfc::writableWithKeyB(h("078F0F")));
    QVERIFY(!mfc::writableWithKeyB(h("FF0780")));
    QVERIFY(!mfc::writableWithKeyB(mfc::accessBytes({2, 0, 0, 3}))); // data block read-only
    QVERIFY(!mfc::writableWithKeyB(h("7F0789")));
}

void TestMfc::madCrcMatchesReferenceTags()
{
    // MAD blocks of ESPHome pn532_mifare_classic.cpp and AOSP rw_mfc.cc
    QByteArray mad1(1, char(0x01));
    for (int i = 0; i < 15; ++i)
        mad1 += h("03E1");
    QCOMPARE(mfc::madCrc(mad1), quint8(0x14));
    QByteArray mad2(1, char(0x01));
    for (int i = 0; i < 23; ++i)
        mad2 += h("03E1");
    QCOMPARE(mfc::madCrc(mad2), quint8(0xE8));
    QVERIFY(mfc::madCrc(h("00")) != mfc::madCrc(h("01")));
}

void TestMfc::geometry()
{
    QCOMPARE(mfc::sectorCount(20), 5);
    QCOMPARE(mfc::sectorCount(64), 16);
    QCOMPARE(mfc::sectorCount(256), 40);
    QCOMPARE(mfc::firstBlock(31), 124);
    QCOMPARE(mfc::firstBlock(32), 128);
    QCOMPARE(mfc::firstBlock(39), 240);
    QCOMPARE(mfc::blocksInSector(31), 4);
    QCOMPARE(mfc::blocksInSector(32), 16);
    QCOMPARE(mfc::trailerBlock(0), 3);
    QCOMPARE(mfc::trailerBlock(32), 143);
    QCOMPARE(mfc::trailerBlock(39), 255);
    QCOMPARE(mfc::sectorOf(127), 31);
    QCOMPARE(mfc::sectorOf(128), 32);
    QCOMPARE(mfc::sectorOf(255), 39);
    QVERIFY(mfc::isTrailer(3));
    QVERIFY(mfc::isTrailer(143));
    QVERIFY(!mfc::isTrailer(131));
    QVERIFY(!mfc::isTrailer(0));
}

void TestMfc::layout()
{
    const mfc::Layout k1 = mfc::ndefLayout(64);
    QVERIFY(k1.isValid());
    QCOMPARE(k1.sectors.size(), 15);
    QCOMPARE(k1.sectors.first(), 1);
    QCOMPARE(k1.capacity, 720);
    const mfc::Layout k4 = mfc::ndefLayout(256);
    QCOMPARE(k4.sectors.size(), 38);
    QVERIFY(!k4.sectors.contains(16));
    QVERIFY(!k4.sectors.contains(0));
    QCOMPARE(k4.capacity, 3360);
    for (int bad : {0, 20, 63, 128, 255, 257})
        QVERIFY(!mfc::ndefLayout(bad).isValid());
}

void TestMfc::tlvBoundaries()
{
    QString error;
    QCOMPARE(mfc::tlv(h("D1"), 720, &error), h("0301D1FE"));
    QCOMPARE(mfc::tlv(QByteArray(254, 'x'), 720, &error).left(2), h("03FE"));
    QCOMPARE(mfc::tlv(QByteArray(255, 'x'), 720, &error).left(4), h("03FF00FF"));
    // 716 bytes fill 1K, no terminator
    QByteArray full = mfc::tlv(QByteArray(716, 'x'), 720, &error);
    QCOMPARE(full.size(), 720);
    QVERIFY(full.at(719) == 'x');
    full = mfc::tlv(QByteArray(715, 'x'), 720, &error);
    QCOMPARE(full.size(), 720);
    QCOMPARE(quint8(full.at(719)), quint8(0xFE));
    error.clear();
    QVERIFY(mfc::tlv(QByteArray(717, 'x'), 720, &error).isEmpty());
    QVERIFY(error.contains(u"721 bytes needed, 720 available"_s));
    QCOMPARE(mfc::tlv(QByteArray(3356, 'x'), 3360, &error).size(), 3360);
    QVERIFY(mfc::tlv(QByteArray(3357, 'x'), 3360, nullptr).isEmpty());
}

void TestMfc::parseMad()
{
    const QByteArray esphome = h("140103E103E103E103E103E103E103E1") + h("03E103E103E103E103E103E103E103E1");
    mfc::Mad mad = mfc::parseMad(esphome);
    QVERIFY2(mad.ok, qPrintable(mad.error));
    QCOMPARE(mad.ndefSectors, mfc::ndefLayout(64).sectors);
    QVERIFY(!mad.otherApplications);

    QByteArray broken = esphome;
    broken[0] = char(0x15);
    mad = mfc::parseMad(broken);
    QVERIFY(!mad.ok);
    QVERIFY(mad.error.contains(u"checksum"_s));
    QVERIFY(!mfc::parseMad(esphome.left(31)).ok);
    QVERIFY(!mfc::parseMad(QByteArray(32, '\0')).ok); // erased sector 0

    // Sectors: NDEF 1-3, free, NDEF, other app
    QByteArray dir = h("01") + h("03E103E103E1") + h("0000") + h("03E1") + h("1048");
    dir = dir.leftJustified(31, '\0');
    mad = mfc::parseMad(QByteArray(1, char(mfc::madCrc(dir))) + dir);
    QVERIFY(mad.ok);
    QCOMPARE(mad.ndefSectors, (QList<int>{1, 2, 3}));
    QVERIFY(mad.otherApplications);

    // Administration codes are no applications
    dir = h("01") + h("0100") + h("03E1");
    dir += QByteArray(31 - dir.size(), '\0');
    mad = mfc::parseMad(QByteArray(1, char(mfc::madCrc(dir))) + dir);
    QCOMPARE(mad.ndefSectors, (QList<int>{2}));
    QVERIFY(!mad.otherApplications);

    dir = h("01") + QByteArray(30, '\0');
    mad = mfc::parseMad(QByteArray(1, char(mfc::madCrc(dir))) + dir);
    QVERIFY(!mad.ok);
    QVERIFY(mad.error.contains(u"no NDEF"_s));

    // MAD2 (AOSP rw_mfc.cc MAD_B64)
    QByteArray mad2 = h("E801");
    for (int i = 0; i < 23; ++i)
        mad2 += h("03E1");
    mad = mfc::parseMad(esphome, mad2);
    QVERIFY(mad.ok);
    QCOMPARE(mad.ndefSectors, mfc::ndefLayout(256).sectors);
    mad2[0] = char(0xE9);
    QVERIFY(!mfc::parseMad(esphome, mad2).ok);
    QVERIFY(!mfc::parseMad(esphome, mad2.left(47)).ok);
}

void TestMfc::dataArea()
{
    QByteArray blocks;
    for (int i = 0; i < 4; ++i)
        blocks += QByteArray(16, char('a' + i));
    QCOMPARE(mfc::dataArea(blocks, 4), QByteArray(16, 'a') + QByteArray(16, 'b') + QByteArray(16, 'c'));
    QCOMPARE(mfc::dataArea(QByteArray(16 * 16, 'x'), 128).size(), 15 * 16);
    QCOMPARE(mfc::dataArea(QByteArray(20, 'x'), 4).size(), 16); // partial block ignored
}

void TestMfc::planNdefMatchesEsphomeFormat()
{
    QString error;
    const QList<mfc::Write> writes = mfc::planNdef(64, h("D00000"), mfc::Protection::None, {}, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(writes.size(), 2);
    QCOMPARE(writes.at(0).block, 4);
    QCOMPARE(writes.at(0).data.size(), 60 * 16);
    QCOMPARE(writes.at(0).data.left(6), h("0303D00000FE"));
    // Same blocks as ESPHome format_mifare_classic_ndef_
    const QByteArray ndefTrailer = h("D3F7D3F7D3F77F078840FFFFFFFFFFFF");
    for (int s = 1; s < 16; ++s)
        QCOMPARE(writes.at(0).data.mid((s * 4 - 1) * 16, 16), ndefTrailer);
    QCOMPARE(writes.at(1).block, 1);
    QCOMPARE(writes.at(1).data, h("140103E103E103E103E103E103E103E1") + h("03E103E103E103E103E103E103E103E1")
                                    + h("A0A1A2A3A4A5787788C1FFFFFFFFFFFF"));
}

void TestMfc::planNdef4k()
{
    QString error;
    const QList<mfc::Write> writes = mfc::planNdef(256, QByteArray(3356, 'x'), mfc::Protection::None, {}, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QList<int> starts;
    for (const mfc::Write &w : writes) {
        starts << w.block;
        QVERIFY(w.data.size() / 16 <= 64);
        QCOMPARE(w.data.size() % 16, 0);
    }
    QCOMPARE(starts, (QList<int>{4, 68, 128, 192, 64, 1}));
    QCOMPARE(writes.at(4).data.left(16), h("E80103E103E103E103E103E103E103E1"));
    QCOMPARE(writes.at(4).data.mid(48, 16), h("A0A1A2A3A4A5787788") + h("00") + h("FFFFFFFFFFFF"));
    QCOMPARE(quint8(writes.at(5).data.at(32 + 9)), quint8(0xC2));
    QVERIFY(mfc::planNdef(256, QByteArray(3357, 'x'), mfc::Protection::None, {}, &error).isEmpty());
}

void TestMfc::planNdefProtection()
{
    QString error;
    const QByteArray key = h("A1B2C3D4E5F6");
    QList<mfc::Write> writes = mfc::planNdef(64, h("D00000"), mfc::Protection::Password, key, &error);
    QCOMPARE(writes.at(0).data.mid(3 * 16, 16), h("D3F7D3F7D3F7787788") + h("40") + key);
    QCOMPARE(writes.at(1).data.mid(32, 16), h("A0A1A2A3A4A5787788C1") + key);
    writes = mfc::planNdef(64, h("D00000"), mfc::Protection::Lock, key, &error);
    QCOMPARE(writes.at(0).data.mid(3 * 16, 16), h("D3F7D3F7D3F7078F0F43FFFFFFFFFFFF"));
    QCOMPARE(writes.at(1).data.mid(32, 16), h("A0A1A2A3A4A5078F0FC1FFFFFFFFFFFF"));
}

void TestMfc::planNdefInvalid()
{
    QString error;
    QVERIFY(mfc::planNdef(20, h("D00000"), mfc::Protection::None, {}, &error).isEmpty());
    QVERIFY(error.contains(u"1K or 4K"_s));
    error.clear();
    QVERIFY(mfc::planNdef(64, h("D00000"), mfc::Protection::Password, h("A1B2C3D4E5"), &error).isEmpty());
    QVERIFY(error.contains(u"6 bytes"_s));
    error.clear();
    QVERIFY(mfc::planNdef(64, QByteArray(717, 'x'), mfc::Protection::None, {}, &error).isEmpty());
    QVERIFY(!error.isEmpty());
    QVERIFY(!mfc::planNdef(64, QByteArray(716, 'x'), mfc::Protection::None, {}, &error).isEmpty());
}

void TestMfc::planTrailers()
{
    const QByteArray key = h("A1B2C3D4E5F6");
    QList<mfc::Write> writes = mfc::planTrailers(64, mfc::Protection::Password, key);
    QCOMPARE(writes.size(), 16);
    QCOMPARE(writes.first().block, 7);
    QCOMPARE(writes.last().block, 3);
    for (const mfc::Write &w : writes) {
        QVERIFY(mfc::isTrailer(w.block));
        QCOMPARE(w.data.size(), 16);
        QCOMPARE(w.data.right(6), key);
    }
    writes = mfc::planTrailers(256, mfc::Protection::None, {});
    QCOMPARE(writes.size(), 40);
    QCOMPARE(writes.at(38).block, 67);
    QCOMPARE(quint8(writes.at(38).data.at(9)), quint8(0x00));
    QVERIFY(mfc::planTrailers(64, mfc::Protection::Password, {}).isEmpty());
    QVERIFY(mfc::planTrailers(20, mfc::Protection::None, {}).isEmpty());
}

void TestMfc::jobWritesBlankTagAndReadsBack()
{
    FakeClassic tag(64);
    const QByteArray block0 = tag.block(0);
    mfcndef::Request w = request(MfcNdefJob::Kind::Write, tag);
    w.message = QByteArray(700, 'm');
    QList<QVariant> result = start(w, tag);
    QVERIFY2(result.at(0).toBool(), qPrintable(result.at(1).toString()));
    // run() refuses every step back
    QVERIFY(m_bar.size() > 4 && m_bar.first() == 0 && m_bar.last() >= 95);
    QCOMPARE(tag.block(0), block0);
    QCOMPARE(tag.block(1), h("140103E103E103E103E103E103E103E1"));
    QCOMPARE(tag.block(7), h("D3F7D3F7D3F77F078840FFFFFFFFFFFF"));
    QCOMPARE(tag.writes, 2);
    // MAD key refused: expected, not told
    for (const QList<QVariant> &line : std::as_const(*m_log))
        QVERIFY2(!line.at(0).toString().contains(u"MAD"_s), qPrintable(line.at(0).toString()));
    QCOMPARE(readerErrors(), 0);

    result = start(request(MfcNdefJob::Kind::Read, tag), tag);
    QVERIFY2(result.at(0).toBool(), qPrintable(result.at(1).toString()));
    QCOMPARE(result.at(2).toByteArray(), w.message);
    QVERIFY(m_bar.size() > 2 && m_bar.first() == 0);
    QVERIFY(m_job->outcome().protectionKnown);
    QCOMPARE(m_job->outcome().protection, mfc::Protection::None);

    // Formatted tag: second write with key B FF
    w.message = h("D00000");
    result = start(w, tag);
    QVERIFY2(result.at(0).toBool(), qPrintable(result.at(1).toString()));
    QVERIFY(m_bar.size() > 16 && m_bar.first() == 0 && m_bar.last() >= 95);
    result = start(request(MfcNdefJob::Kind::Read, tag), tag);
    QCOMPARE(result.at(2).toByteArray(), h("D00000"));
}

void TestMfc::jobWritesBlank4k()
{
    FakeClassic tag(256);
    mfcndef::Request w = request(MfcNdefJob::Kind::Write, tag);
    for (int i = 0; i < 3356; ++i)
        w.message += char(i % 251);
    QList<QVariant> result = start(w, tag);
    QVERIFY2(result.at(0).toBool(), qPrintable(result.at(1).toString()));
    QCOMPARE(tag.block(64), h("E80103E103E103E103E103E103E103E1"));
    result = start(request(MfcNdefJob::Kind::Read, tag), tag);
    QVERIFY2(result.at(0).toBool(), qPrintable(result.at(1).toString()));
    QCOMPARE(result.at(2).toByteArray(), w.message);
}

void TestMfc::jobPasswordNeedsKey()
{
    FakeClassic tag(64);
    const QByteArray key = h("A1B2C3D4E5F6");
    mfcndef::Request w = request(MfcNdefJob::Kind::Write, tag);
    w.message = h("D00000");
    w.protection = mfc::Protection::Password;
    w.newKeyB = key;
    QList<QVariant> result = start(w, tag);
    QVERIFY2(result.at(0).toBool(), qPrintable(result.at(1).toString()));
    QCOMPARE(tag.keyB(1), key);
    QCOMPARE(tag.keyB(0), key);
    QCOMPARE(tag.access(15), h("787788"));

    // Readable with key A, as ESPHome does
    result = start(request(MfcNdefJob::Kind::Read, tag), tag);
    QVERIFY(result.at(0).toBool());
    QCOMPARE(m_job->outcome().protection, mfc::Protection::Password);

    mfcndef::Request plain = request(MfcNdefJob::Kind::Write, tag);
    plain.message = h("D00001");
    result = start(plain, tag);
    QVERIFY(!result.at(0).toBool());
    QVERIFY(result.at(1).toString().contains(u"password that is not known"_s));
    QCOMPARE(errorCode(), u"password_needed"_s);
    QCOMPARE(tag.block(4).left(6), h("0303D00000FE"));

    plain.keyBCandidates = {h("000000000000"), key};
    result = start(plain, tag);
    QVERIFY2(result.at(0).toBool(), qPrintable(result.at(1).toString()));
    QCOMPARE(tag.keyB(1), h("FFFFFFFFFFFF"));
    QCOMPARE(tag.access(1), h("7F0788"));
    QCOMPARE(readerErrors(), 0); // key B probes are expected

    // Other errors are still logged
    plain.uid = u"00000000"_s;
    result = start(plain, tag);
    QVERIFY(!result.at(0).toBool());
    QCOMPARE(result.at(1).toString(), u"Another tag is on the reader."_s);
    QCOMPARE(errorCode(), u"tag_mismatch"_s);
    QCOMPARE(readerErrors(), 1);
}

void TestMfc::jobLockIsFinal()
{
    FakeClassic tag(64);
    mfcndef::Request w = request(MfcNdefJob::Kind::Write, tag);
    w.message = h("D00000");
    w.protection = mfc::Protection::Lock;
    QList<QVariant> result = start(w, tag);
    QVERIFY2(result.at(0).toBool(), qPrintable(result.at(1).toString()));
    QCOMPARE(tag.access(3), h("078F0F"));
    QCOMPARE(quint8(tag.block(7).at(9)), quint8(0x43));

    result = start(request(MfcNdefJob::Kind::Read, tag), tag);
    QVERIFY(result.at(0).toBool());
    QCOMPARE(m_job->outcome().protection, mfc::Protection::Lock);

    w.protection = mfc::Protection::None;
    result = start(w, tag);
    QVERIFY(!result.at(0).toBool());
    QVERIFY(result.at(1).toString().contains(u"locked"_s));
    mfcndef::Request p = request(MfcNdefJob::Kind::Protect, tag);
    result = start(p, tag);
    QVERIFY(!result.at(0).toBool());
}

void TestMfc::jobRemovesPassword()
{
    FakeClassic tag(64);
    const QByteArray key = h("0102030405A0");
    mfcndef::Request w = request(MfcNdefJob::Kind::Write, tag);
    w.message = h("D00000");
    w.protection = mfc::Protection::Password;
    w.newKeyB = key;
    QVERIFY(start(w, tag).at(0).toBool());
    const QByteArray data = tag.block(4);

    mfcndef::Request p = request(MfcNdefJob::Kind::Protect, tag);
    p.protection = mfc::Protection::None;
    QList<QVariant> result = start(p, tag);
    QVERIFY(!result.at(0).toBool());
    p.keyBCandidates = {key};
    result = start(p, tag);
    QVERIFY2(result.at(0).toBool(), qPrintable(result.at(1).toString()));
    QCOMPARE(tag.block(4), data);
    for (int s = 0; s < 16; ++s)
        QCOMPARE(tag.keyB(s), h("FFFFFFFFFFFF"));
    QCOMPARE(tag.access(5), h("7F0788"));
    QCOMPARE(tag.access(0), h("787788"));
}

void TestMfc::jobRecoversPartlyWrittenTag()
{
    FakeClassic tag(64);
    const QByteArray oldKey = h("111111111111");
    const QByteArray newKey = h("222222222222");
    mfcndef::Request w = request(MfcNdefJob::Kind::Write, tag);
    w.message = h("D00000");
    w.protection = mfc::Protection::Password;
    w.newKeyB = oldKey;
    QVERIFY(start(w, tag).at(0).toBool());
    // Earlier run stopped after sector 4
    for (int s = 1; s <= 4; ++s)
        tag.setTrailer(s, mfc::ndefKeyA(), h("787788"), 0x40, newKey);

    w.newKeyB = newKey;
    w.keyBCandidates = {oldKey, newKey};
    const QList<QVariant> result = start(w, tag);
    QVERIFY2(result.at(0).toBool(), qPrintable(result.at(1).toString()));
    for (int s = 0; s < 16; ++s)
        QCOMPARE(tag.keyB(s), newKey);
}

void TestMfc::jobKeepsForeignMadKey()
{
    // Proxmark3 "hf mf ndefformat" MAD trailer (cmdhfmf.c)
    FakeClassic tag(64);
    mfcndef::Request w = request(MfcNdefJob::Kind::Write, tag);
    w.message = h("D00000");
    QVERIFY(start(w, tag).at(0).toBool());
    tag.setTrailer(0, mfc::madKeyA(), h("787788"), 0xC1, h("89ECA97F8C2A"));

    w.message = h("D00001");
    QList<QVariant> result = start(w, tag);
    QVERIFY2(result.at(0).toBool(), qPrintable(result.at(1).toString()));
    QCOMPARE(tag.keyB(0), h("89ECA97F8C2A"));

    // A different MAD directory is not skipped
    QByteArray dir = tag.memory.mid(17, 31);
    dir[0] = '\0'; // info byte
    tag.memory.replace(16, 32, QByteArray(1, char(mfc::madCrc(dir))) + dir);
    const QByteArray before = tag.memory;
    tag.writes = 0;
    result = start(w, tag);
    QVERIFY(!result.at(0).toBool());
    QVERIFY(result.at(1).toString().contains(u"a key of sector 0 is not known"_s));
    QCOMPARE(tag.writes, 0);
    QCOMPARE(tag.memory, before);

    // MAD2 of a 4K tag
    FakeClassic big(256);
    w = request(MfcNdefJob::Kind::Write, big);
    w.message = h("D00000");
    QVERIFY(start(w, big).at(0).toBool());
    big.setTrailer(16, mfc::madKeyA(), h("787788"), 0x40, h("89ECA97F8C2A"));
    w.message = h("D00001");
    result = start(w, big);
    QVERIFY2(result.at(0).toBool(), qPrintable(result.at(1).toString()));
    QCOMPARE(m_job->outcome().keptMad, std::vector<int>{16});
    QCOMPARE(big.keyB(16), h("89ECA97F8C2A"));
    QCOMPARE(big.block(4).left(6), h("0303D00001FE"));
}

void TestMfc::jobLockStopsAnywhere_data()
{
    QTest::addColumn<int>("blocks");
    QTest::addColumn<int>("stopAfter");
    for (int n = 0; n < 32; ++n)
        QTest::addRow("1K, %d sectors", n) << 64 << n;
    for (int n : {0, 1, 39, 40, 41, 60, 79})
        QTest::addRow("4K, %d sectors", n) << 256 << n;
}

// No lock before data and MAD are complete
void TestMfc::jobLockStopsAnywhere()
{
    QFETCH(int, blocks);
    QFETCH(int, stopAfter);
    FakeClassic tag(blocks);
    mfcndef::Request w = request(MfcNdefJob::Kind::Write, tag);
    w.message = QByteArray(600, 'm');
    w.protection = mfc::Protection::Lock;
    tag.sectorsLeft = stopAfter;
    QList<QVariant> result = start(w, tag);
    tag.sectorsLeft = -1;
    QVERIFY(!result.at(0).toBool());
    const int sectors = mfc::sectorCount(blocks);
    int locked = 0;
    for (int s = 0; s < sectors; ++s)
        locked += tag.access(s) == h("078F0F") ? 1 : 0;
    QCOMPARE(locked, qMax(0, stopAfter - sectors));
    // Not begun: nothing is locked
    QCOMPARE(m_job->outcome().lockIncomplete, stopAfter > sectors);
    QCOMPARE(m_job->outcome().notLocked, stopAfter == sectors);
    if (stopAfter >= sectors) {
        // Readable with all data, honest message
        if (stopAfter > sectors)
            QVERIFY2(result.at(1).toString().contains(u"written completely"_s), qPrintable(result.at(1).toString()));
        result = start(request(MfcNdefJob::Kind::Read, tag), tag);
        QVERIFY2(result.at(0).toBool(), qPrintable(result.at(1).toString()));
        QCOMPARE(result.at(2).toByteArray(), w.message);
    }
    if (stopAfter > sectors) {
        // Other data or no lock: refused, nothing written
        const QByteArray before = tag.memory;
        mfcndef::Request other = w;
        other.message = QByteArray(600, 'n');
        QVERIFY(!start(other, tag).at(0).toBool());
        QCOMPARE(errorCode(), u"not_possible"_s);
        other = w;
        other.protection = mfc::Protection::None;
        QVERIFY(!start(other, tag).at(0).toBool());
        QCOMPARE(errorCode(), u"not_possible"_s);
        QCOMPARE(tag.memory, before);
        // Stops again after one more sector
        const bool last = stopAfter + 1 == 2 * sectors;
        tag.sectorsLeft = 1;
        QCOMPARE(start(w, tag).at(0).toBool(), last);
        tag.sectorsLeft = -1;
        QCOMPARE(m_job->outcome().lockIncomplete, !last);
        ++stopAfter;
    }
    // The same data again completes it
    const int writes = tag.writes;
    if (stopAfter < 2 * sectors) {
        result = start(w, tag);
        QVERIFY2(result.at(0).toBool(), qPrintable(result.at(1).toString()));
    }
    for (int s = 0; s < sectors; ++s)
        QCOMPARE(tag.access(s), h("078F0F"));
    // Only the missing trailers
    if (stopAfter > sectors)
        QCOMPARE(tag.writes - writes, 2 * sectors - stopAfter);
    result = start(request(MfcNdefJob::Kind::Read, tag), tag);
    QCOMPARE(result.at(2).toByteArray(), w.message);
    // Complete: nothing left to finish
    QVERIFY(!start(w, tag).at(0).toBool());
    QCOMPARE(errorCode(), u"not_possible"_s);
}

void TestMfc::jobLockWithForeignMadKey()
{
    FakeClassic tag(64);
    mfcndef::Request w = request(MfcNdefJob::Kind::Write, tag);
    w.message = h("D00000");
    QVERIFY(start(w, tag).at(0).toBool());
    QVERIFY(m_job->outcome().keptMad.empty());
    tag.setTrailer(0, mfc::madKeyA(), h("787788"), 0xC1, h("89ECA97F8C2A"));
    w.protection = mfc::Protection::Lock;
    const QList<QVariant> result = start(w, tag);
    QVERIFY2(result.at(0).toBool(), qPrintable(result.at(1).toString()));
    for (int s = 1; s < 16; ++s)
        QCOMPARE(tag.access(s), h("078F0F"));
    QCOMPARE(tag.access(0), h("787788")); // and the caller knows
    QCOMPARE(m_job->outcome().keptMad, std::vector<int>{0});
}

// auth_failed may also mean: tag gone
void TestMfc::jobMadSectorGone()
{
    FakeClassic tag(64);
    mfcndef::Request w = request(MfcNdefJob::Kind::Write, tag);
    w.message = h("D00000");
    QVERIFY(start(w, tag).at(0).toBool());
    QString error;
    m_finished->clear();
    QVERIFY(m_job->start(mfcndef::toCore(w), &error));
    while (m_job->isRunning()) {
        const QJsonObject cmd = QJsonDocument::fromJson(m_device->takeWritten()).object();
        QJsonObject reply = tag.handle(cmd);
        const int block = cmd.value(u"block"_s).toInt(-1);
        if (cmd.value(u"cmd"_s) == u"mfcwrite"_s && block == 1)
            reply = {{u"id"_s, cmd.value(u"id"_s)}, {u"status"_s, u"error"_s},
                     {u"code"_s, u"auth_failed"_s}, {u"block"_s, 1}};
        else if (tag.writes > 2 && cmd.value(u"cmd"_s) == u"mfcread"_s)
            reply = {{u"id"_s, cmd.value(u"id"_s)}, {u"status"_s, u"error"_s}, {u"code"_s, u"no_tag"_s}};
        m_device->feed(QJsonDocument(reply).toJson(QJsonDocument::Compact) + '\n');
    }
    QCOMPARE(m_finished->size(), 1);
    QVERIFY(!m_finished->at(0).at(0).toBool());
    QVERIFY(m_finished->at(0).at(1).toString().contains(u"Sector 0 does not accept the key"_s));
    QVERIFY(m_job->outcome().keptMad.empty());
}

void TestMfc::jobFirstFormatResumes_data()
{
    QTest::addColumn<int>("blocks");
    QTest::addColumn<int>("stopAfter");
    QTest::addColumn<bool>("password");
    QTest::addColumn<bool>("otherAfter"); // second run: another protection
    for (bool password : {false, true}) {
        for (bool other : {false, true}) {
            for (int n : {1, 2, 7, 14, 15})
                QTest::addRow("1K, %d sectors, %s%s", n, password ? "password" : "none",
                              other ? ", then the other" : "")
                    << 64 << n << password << other;
            for (int n : {1, 15, 16, 31, 38, 39})
                QTest::addRow("4K, %d sectors, %s%s", n, password ? "password" : "none",
                              other ? ", then the other" : "")
                    << 256 << n << password << other;
        }
    }
}

// A stopped first format: no MAD
void TestMfc::jobFirstFormatResumes()
{
    QFETCH(int, blocks);
    QFETCH(int, stopAfter);
    QFETCH(bool, password);
    QFETCH(bool, otherAfter);
    const QByteArray key = h("A1B2C3D4E5F6");
    FakeClassic tag(blocks);
    mfcndef::Request w = request(MfcNdefJob::Kind::Write, tag);
    w.message = QByteArray(500, 'a');
    w.protection = password ? mfc::Protection::Password : mfc::Protection::None;
    w.newKeyB = password ? key : QByteArray();
    tag.sectorsLeft = stopAfter;
    QVERIFY(!start(w, tag).at(0).toBool());
    tag.sectorsLeft = -1;

    w.message = QByteArray(600, 'b');
    w.keyBCandidates = {key};
    const bool now = password != otherAfter;
    w.protection = now ? mfc::Protection::Password : mfc::Protection::None;
    w.newKeyB = now ? key : QByteArray();
    QList<QVariant> result = start(w, tag);
    QVERIFY2(result.at(0).toBool(), qPrintable(result.at(1).toString()));
    for (int s = 0; s < mfc::sectorCount(blocks); ++s)
        QCOMPARE(tag.keyB(s), now ? key : mfc::transportKey());
    result = start(request(MfcNdefJob::Kind::Read, tag), tag);
    QVERIFY2(result.at(0).toBool(), qPrintable(result.at(1).toString()));
    QCOMPARE(result.at(2).toByteArray(), w.message);

    // NDEF key A, foreign access bits
    FakeClassic foreign(blocks);
    foreign.setTrailer(3, mfc::ndefKeyA(), h("FF0780"), 0x69, mfc::transportKey());
    result = start(w, foreign);
    QVERIFY(!result.at(0).toBool());
    QVERIFY(result.at(1).toString().contains(u"cannot format this tag: sector 3 has an unknown key"_s));
    QCOMPARE(foreign.writes, 0);

    // Unknown password: refused, nothing more written
    if (password && stopAfter < mfc::sectorCount(blocks) - 1) {
        FakeClassic lost(blocks);
        w.newKeyB = key;
        w.protection = mfc::Protection::Password;
        w.keyBCandidates.clear();
        lost.sectorsLeft = stopAfter;
        QVERIFY(!start(w, lost).at(0).toBool());
        lost.sectorsLeft = -1;
        const QByteArray before = lost.memory;
        w.newKeyB = h("000000000001");
        result = start(w, lost);
        QVERIFY(!result.at(0).toBool());
        QVERIFY(result.at(1).toString().contains(u"password that is not known"_s));
        QCOMPARE(lost.memory, before);
    }
}

void TestMfc::jobMixedSectorKeys()
{
    // Sectors alternate between three key sets
    FakeClassic tag(64);
    const QByteArray a = h("111111111111");
    const QByteArray b = h("222222222222");
    mfcndef::Request w = request(MfcNdefJob::Kind::Write, tag);
    w.message = h("D00000");
    QVERIFY(start(w, tag).at(0).toBool());
    for (int s = 1; s < 16; ++s) {
        if (s % 3 != 0)
            tag.setTrailer(s, mfc::ndefKeyA(), h("787788"), 0x40, s % 3 == 1 ? a : b);
    }
    w.keyBCandidates = {b, a};
    const QList<QVariant> result = start(w, tag);
    QVERIFY2(result.at(0).toBool(), qPrintable(result.at(1).toString()));
    for (int s = 0; s < 16; ++s)
        QCOMPARE(tag.keyB(s), mfc::transportKey());
}

void TestMfc::jobKeepsProtection()
{
    const QByteArray key = h("A1B2C3D4E5F6");
    FakeClassic tag(64);
    mfcndef::Request w = request(MfcNdefJob::Kind::Write, tag);
    w.message = h("D00000");
    w.keepProtection = true;
    QVERIFY(start(w, tag).at(0).toBool()); // blank: no protection
    QCOMPARE(m_job->outcome().protection, mfc::Protection::None);
    QCOMPARE(tag.keyB(5), mfc::transportKey());
    QVERIFY(start(w, tag).at(0).toBool()); // formatted, open: stays open
    QCOMPARE(m_job->outcome().protection, mfc::Protection::None);

    w.keepProtection = false;
    w.protection = mfc::Protection::Password;
    w.newKeyB = key;
    QVERIFY(start(w, tag).at(0).toBool());
    mfcndef::Request keep = request(MfcNdefJob::Kind::Write, tag);
    keep.keepProtection = true;
    keep.message = h("D00001");
    QList<QVariant> result = start(keep, tag);
    QVERIFY(!result.at(0).toBool()); // needs the password
    QVERIFY(result.at(1).toString().contains(u"password that is not known"_s));
    keep.keyBCandidates = {key};
    result = start(keep, tag);
    QVERIFY2(result.at(0).toBool(), qPrintable(result.at(1).toString()));
    QCOMPARE(m_job->outcome().protection, mfc::Protection::Password);
    for (int s = 0; s < 16; ++s) {
        QCOMPARE(tag.keyB(s), key);
        QCOMPARE(tag.access(s), h("787788"));
    }
    QCOMPARE(tag.block(4).left(6), h("0303D00001FE"));
}

// Stopped unprotect: only sectors 1-3 are open
void TestMfc::jobHalfProtectedTag()
{
    const QByteArray key = h("A1B2C3D4E5F6");
    FakeClassic tag(64);
    mfcndef::Request w = request(MfcNdefJob::Kind::Write, tag);
    w.message = h("D00000");
    w.protection = mfc::Protection::Password;
    w.newKeyB = key;
    QVERIFY(start(w, tag).at(0).toBool());
    for (int s = 1; s < 4; ++s)
        tag.setTrailer(s, mfc::ndefKeyA(), h("7F0788"), 0x40, mfc::transportKey());
    const QByteArray before = tag.memory;
    tag.writes = 0;

    QVERIFY(start(request(MfcNdefJob::Kind::Read, tag), tag).at(0).toBool());
    QVERIFY(m_job->outcome().protectionKnown);
    QCOMPARE(m_job->outcome().protection, mfc::Protection::Password);

    mfcndef::Request keep = request(MfcNdefJob::Kind::Write, tag);
    keep.keepProtection = true;
    keep.message = h("D00001");
    mfcndef::Request none = keep;
    none.keepProtection = false;
    for (const mfcndef::Request &r : {keep, none, request(MfcNdefJob::Kind::Protect, tag)}) {
        for (const QList<QByteArray> &keys : {QList<QByteArray>{}, QList<QByteArray>{h("010203040506")}}) {
            mfcndef::Request wrong = r;
            wrong.keyBCandidates = keys;
            const QList<QVariant> result = start(wrong, tag);
            QVERIFY(!result.at(0).toBool());
            QVERIFY2(result.at(1).toString().contains(u"password that is not known"_s),
                     qPrintable(result.at(1).toString()));
            QCOMPARE(tag.writes, 0);
            QCOMPARE(tag.memory, before);
        }
    }

    // Keep: the open sectors get the password again
    keep.keyBCandidates = {key};
    const QList<QVariant> result = start(keep, tag);
    QVERIFY2(result.at(0).toBool(), qPrintable(result.at(1).toString()));
    QCOMPARE(m_job->outcome().protection, mfc::Protection::Password);
    for (int s = 0; s < 16; ++s) {
        QCOMPARE(tag.keyB(s), key);
        QCOMPARE(tag.access(s), h("787788"));
    }
}

void TestMfc::jobKeyMissingLater_data()
{
    QTest::addColumn<int>("blocks");
    QTest::addColumn<int>("sector");
    QTest::addColumn<bool>("formatted");
    for (int blocks : {64, 256}) {
        for (int sector : {1, 2, blocks == 64 ? 15 : 39}) {
            for (bool formatted : {true, false})
                QTest::addRow("%d blocks, sector %d, %s", blocks, sector, formatted ? "formatted" : "partly")
                    << blocks << sector << formatted;
        }
    }
}

// One unknown key B: nothing is written
void TestMfc::jobKeyMissingLater()
{
    QFETCH(int, blocks);
    QFETCH(int, sector);
    QFETCH(bool, formatted);
    FakeClassic tag(blocks);
    mfcndef::Request w = request(MfcNdefJob::Kind::Write, tag);
    w.message = h("D00000");
    if (formatted)
        QVERIFY(start(w, tag).at(0).toBool());
    tag.setTrailer(sector, mfc::ndefKeyA(), h("787788"), 0x40, h("A1B2C3D4E5F6"));
    const QByteArray before = tag.memory;
    tag.writes = 0;
    QList<QVariant> result = start(w, tag);
    QVERIFY(!result.at(0).toBool());
    QVERIFY2(result.at(1).toString().contains(u"password that is not known"_s),
             qPrintable(result.at(1).toString()));
    QCOMPARE(tag.writes, 0);
    QCOMPARE(tag.memory, before);
    w.keyBCandidates = {h("A1B2C3D4E5F6")};
    result = start(w, tag);
    QVERIFY2(result.at(0).toBool(), qPrintable(result.at(1).toString()));
    QCOMPARE(tag.keyB(sector), mfc::transportKey());

    // The new password alone is enough, too
    tag.memory = before;
    w.keyBCandidates.clear();
    w.protection = mfc::Protection::Password;
    w.newKeyB = h("A1B2C3D4E5F6");
    result = start(w, tag);
    QVERIFY2(result.at(0).toBool(), qPrintable(result.at(1).toString()));
    QCOMPARE(tag.keyB(mfc::sectorCount(blocks) - 1), w.newKeyB);
}

// Key B known, access bits forbid writing
void TestMfc::jobSectorNotWritable()
{
    FakeClassic tag(64);
    mfcndef::Request w = request(MfcNdefJob::Kind::Write, tag);
    w.message = h("D00000");
    QVERIFY(start(w, tag).at(0).toBool());
    tag.setTrailer(9, mfc::ndefKeyA(), h("078F0F"), 0x43, mfc::transportKey());
    const QByteArray before = tag.memory;
    tag.writes = 0;
    QList<QVariant> result = start(w, tag);
    QVERIFY(!result.at(0).toBool());
    QVERIFY(result.at(1).toString().contains(u"write-protected"_s));
    QCOMPARE(tag.writes, 0);
    QCOMPARE(tag.memory, before);
    QVERIFY(start(request(MfcNdefJob::Kind::Read, tag), tag).at(0).toBool());
    QCOMPARE(m_job->outcome().protection, mfc::Protection::Lock);

    // Same for the MAD alone: it is kept
    tag.setTrailer(9, mfc::ndefKeyA(), h("7F0788"), 0x40, mfc::transportKey());
    tag.setTrailer(0, mfc::madKeyA(), h("078F0F"), 0xC1, mfc::transportKey());
    w.message = h("D00001");
    result = start(w, tag);
    QVERIFY2(result.at(0).toBool(), qPrintable(result.at(1).toString()));
    QCOMPARE(m_job->outcome().keptMad, std::vector<int>{0});
    QCOMPARE(tag.block(4).left(6), h("0303D00001FE"));

    // Unknown access bits in one sector: protection unknown
    tag.setTrailer(9, mfc::ndefKeyA(), h("FF0780"), 0x40, mfc::transportKey());
    QVERIFY(start(request(MfcNdefJob::Kind::Read, tag), tag).at(0).toBool());
    QVERIFY(!m_job->outcome().protectionKnown);
}

void TestMfc::jobRefusesForeignTags()
{
    FakeClassic tag(64);
    QList<QVariant> result = start(request(MfcNdefJob::Kind::Read, tag), tag);
    QVERIFY(!result.at(0).toBool());
    QVERIFY(result.at(1).toString().contains(u"holds no OpenSpool data"_s));
    QCOMPARE(errorCode(), u"no_data"_s);

    // Bambu-like: other keys in sector 5
    tag.setTrailer(5, h("0123456789AB"), h("FF0780"), 0x69, h("0123456789AB"));
    mfcndef::Request w = request(MfcNdefJob::Kind::Write, tag);
    w.message = h("D00000");
    result = start(w, tag);
    QVERIFY(!result.at(0).toBool());
    QVERIFY(result.at(1).toString().contains(u"sector 5"_s));
    QCOMPARE(errorCode(), u"not_possible"_s);
    QCOMPARE(tag.writes, 0);

    FakeClassic locked(64);
    locked.setTrailer(9, h("FFFFFFFFFFFF"), h("7F0788"), 0x69, h("FFFFFFFFFFFF"));
    result = start(w, locked);
    QVERIFY(!result.at(0).toBool());
    QVERIFY(result.at(1).toString().contains(u"sector 9"_s));
    QCOMPARE(errorCode(), u"not_possible"_s);
    QCOMPARE(locked.writes, 0);

    FakeClassic other(64);
    other.uid = u"04AABBCC"_s;
    result = start(w, other);
    QVERIFY(!result.at(0).toBool());
    QCOMPARE(result.at(1).toString(), u"Another tag is on the reader."_s);
}

void TestMfc::jobRefusesOtherApplications()
{
    FakeClassic tag(64);
    mfcndef::Request w = request(MfcNdefJob::Kind::Write, tag);
    w.message = h("D00000");
    QVERIFY(start(w, tag).at(0).toBool());
    QByteArray dir = tag.memory.mid(17, 31);
    dir.replace(29, 2, h("1048")); // sector 15: other application
    tag.memory.replace(16, 32, QByteArray(1, char(mfc::madCrc(dir))) + dir);
    QList<QVariant> result = start(w, tag);
    QVERIFY(!result.at(0).toBool());
    QVERIFY(result.at(1).toString().contains(u"Another application uses this tag"_s));
    QCOMPARE(errorCode(), u"not_possible"_s);
    result = start(request(MfcNdefJob::Kind::Read, tag), tag);
    QVERIFY2(result.at(0).toBool(), qPrintable(result.at(1).toString()));
    QCOMPARE(result.at(2).toByteArray(), h("D00000"));
}

void TestMfc::jobInvalidRequests()
{
    FakeClassic tag(64);
    QString error;
    mfcndef::Request r = request(MfcNdefJob::Kind::Read, tag);
    r.tagBlocks = 20;
    QVERIFY(!m_job->start(mfcndef::toCore(r), &error));
    QVERIFY(error.contains(u"1K or 4K"_s));
    r = request(MfcNdefJob::Kind::Protect, tag);
    r.protection = mfc::Protection::Password;
    QVERIFY(!m_job->start(mfcndef::toCore(r), &error));
    QVERIFY(error.contains(u"6 bytes"_s));
    r = request(MfcNdefJob::Kind::Write, tag);
    r.message = QByteArray(717, 'x');
    QVERIFY(!m_job->start(mfcndef::toCore(r), &error));
    QVERIFY(error.contains(u"does not fit"_s));
    QVERIFY(m_device->takeWritten().isEmpty());

    QVERIFY(m_job->start(mfcndef::toCore(request(MfcNdefJob::Kind::Read, tag)), &error));
    QVERIFY(!m_job->start(mfcndef::toCore(request(MfcNdefJob::Kind::Read, tag)), &error));
    QVERIFY(error.contains(u"still running"_s));
}

void TestMfc::jobReportsLostReader()
{
    FakeClassic tag(64);
    QString error;
    QVERIFY(m_job->start(mfcndef::toCore(request(MfcNdefJob::Kind::Read, tag)), &error));
    QVERIFY(!m_device->takeWritten().isEmpty());
    m_conn->close();
    QTRY_COMPARE(m_finished->size(), 1);
    QCOMPARE(m_finished->at(0).at(0).toBool(), false);
    QVERIFY(m_finished->at(0).at(1).toString().contains(u"did not answer"_s));
    QCOMPARE(errorCode(), u"no_answer"_s);
    QVERIFY(!m_job->isRunning());
}

void TestMfc::resetBambuClone()
{
    // Bambu access bits: data read-only, trailer 101
    QCOMPARE(mfc::accessBytes({2, 2, 2, 5}), h("878787"));
    FakeClassic tag(64);
    makeBambuClone(tag);
    const QByteArray block0 = tag.block(0);
    const QList<QVariant> result = startReset(resetRequest(tag), tag);
    QVERIFY2(result.at(0).toBool(), qPrintable(result.at(1).toString()));
    for (int s = 0; s < 16; ++s)
        QVERIFY2(isTransport(tag, s), qPrintable(u"sector %1"_s.arg(s)));
    QCOMPARE(tag.block(0), block0);
    QCOMPARE(m_resetProgress.size(), 16);
    QCOMPARE(m_resetProgress.last(), 16);
    QCOMPARE(m_conn->processes()->total(), 0); // ended
    // Refused keys are expected, not reader errors
    QCOMPARE(readerErrors(), 0);
}

void TestMfc::resetResumesPartlyResetTag()
{
    FakeClassic tag(64);
    makeBambuClone(tag);
    const QByteArray ff = mfc::transportKey();
    // Sector 0 partly done; 1 after key B
    tag.setTrailer(0, ff, h("FF0780"), 0x69, ff);
    tag.memory.replace(16, 16, QByteArray(16, char(0x22)));
    tag.setTrailer(1, bambuKeyA(1), h("FF0780"), 0x69, bambuKeyB(1));
    // Own scan cloned before key A was derived
    tag.setTrailer(2, QByteArray(6, '\0'), mfc::accessBytes({2, 2, 2, 5}), 0x69, QByteArray(6, '\0'));
    QList<QVariant> result = startReset(resetRequest(tag), tag);
    QVERIFY2(result.at(0).toBool(), qPrintable(result.at(1).toString()));
    for (int s = 0; s < 16; ++s)
        QVERIFY2(isTransport(tag, s), qPrintable(u"sector %1"_s.arg(s)));
    // Again on the reset tag
    result = startReset(resetRequest(tag), tag);
    QVERIFY2(result.at(0).toBool(), qPrintable(result.at(1).toString()));
    QCOMPARE(m_resetProgress.size(), 16);
}

void TestMfc::resetNeedsKeyB()
{
    FakeClassic tag(64);
    makeBambuClone(tag);
    tagreset::Plan r = resetRequest(tag);
    r.core.classic.keysB[3] = {osc::Bytes(6, '\0'), osc::mfc::transportKey()};
    const QByteArray sector3 = tag.memory.mid(12 * 16, 64);
    QList<QVariant> result = startReset(r, tag);
    QCOMPARE(result.at(0).toBool(), false);
    QVERIFY(result.at(1).toString().contains(u"Sector 3: the key for changing the protection is not known"_s));
    // Earlier sectors reset, sector 3 unchanged
    for (int s = 0; s < 3; ++s)
        QVERIFY(isTransport(tag, s));
    QCOMPARE(tag.memory.mid(12 * 16, 64), sector3);
    QCOMPARE(m_resetProgress.size(), 3);

    // Key A may not either; no key B
    FakeClassic other(64);
    makeBambuClone(other);
    r = resetRequest(other);
    r.core.classic.keysB[0].clear();
    result = startReset(r, other);
    QCOMPARE(result.at(0).toBool(), false);
    QCOMPARE(result.at(1).toString(), u"Writing failed."_s);
    QVERIFY(!isTransport(other, 0));
}

void TestMfc::resetNeedsKeyA()
{
    FakeClassic tag(64);
    makeBambuClone(tag);
    const QByteArray before = tag.memory;
    tagreset::Plan r = resetRequest(tag);
    r.core.classic.keysA[0] = {corebridge::toBytes(bambuKeyA(1)), osc::mfc::transportKey()};
    const QList<QVariant> result = startReset(r, tag);
    QCOMPARE(result.at(0).toBool(), false);
    QCOMPARE(result.at(1).toString(), u"Sector 0 opens with none of the known keys A."_s);
    QCOMPARE(tag.memory, before);
}

void TestMfc::resetChecksReadBack()
{
    // Access 000: key A writes keys, never bits
    FakeClassic tag(64);
    makeBambuClone(tag);
    tag.setTrailer(2, bambuKeyA(2), mfc::accessBytes({0, 0, 0, 0}), 0x69, bambuKeyB(2));
    const QList<QVariant> result = startReset(resetRequest(tag), tag);
    QCOMPARE(result.at(0).toBool(), false);
    QCOMPARE(result.at(1).toString(), u"Sector 2 does not read back in the transport state."_s);
    QCOMPARE(m_resetProgress.size(), 2);
}

void TestMfc::resetInvalidRequests()
{
    FakeClassic tag(64);
    const tagreset::Plan good = resetRequest(tag);
    QList<tagreset::Plan> bad(7, good);
    bad[0].core.classic.uid.clear();
    bad[1].core.classic.tagBlocks = 0;
    bad[2].core.classic.keysA.pop_back();
    bad[3].core.classic.keysA[5].clear();
    bad[4].core.classic.keysA[0][1] = corebridge::toBytes(h("0011223344"));
    bad[5].core.classic.keysB[15] = {corebridge::toBytes(h("00112233445566"))};
    bad[6].core.classic.keysB.pop_back();
    for (const tagreset::Plan &r : bad) {
        QString error;
        QVERIFY(!m_reset->start(r, &error));
        QCOMPARE(error, u"Invalid reset request (UID or keys)."_s);
        QVERIFY(m_device->takeWritten().isEmpty());
    }
    // Second start while running
    QString error;
    QVERIFY(m_reset->start(good, &error));
    QVERIFY(!m_reset->start(good, &error));
    QCOMPARE(error, u"Another reset is still running."_s);
}

void TestMfc::resetReportsLostReader()
{
    FakeClassic tag(64);
    QString error;
    QVERIFY(m_reset->start(resetRequest(tag), &error));
    QVERIFY(!m_device->takeWritten().isEmpty());
    m_conn->close();
    QTRY_COMPARE(m_resetFinished->size(), 1);
    QCOMPARE(m_resetFinished->at(0).at(0).toBool(), false);
    QVERIFY(m_resetFinished->at(0).at(1).toString().contains(u"did not answer"_s));
    QVERIFY(!m_reset->isRunning());
}

void TestMfc::statusBarSteps()
{
    // Blank tag: MAD refused, blank check, write
    FakeClassic tag(64);
    mfcndef::Request w = request(MfcNdefJob::Kind::Write, tag);
    w.message = h("D00000");
    QList<QVariant> result = start(w, tag);
    QVERIFY2(result.at(0).toBool(), qPrintable(result.at(1).toString()));
    QCOMPARE(m_steps.first(), u"Read the application directory (MAD)"_s);
    QVERIFY(m_steps.contains(u"Sectors 0–15: check whether the tag is blank"_s));
    QVERIFY(m_steps.contains(u"Sector 0: write"_s));
    QCOMPARE(m_conn->processes()->step(), QString());

    m_steps.clear();
    result = start(request(MfcNdefJob::Kind::Read, tag), tag);
    QVERIFY2(result.at(0).toBool(), qPrintable(result.at(1).toString()));
    QCOMPARE(m_steps.first(), u"Read the application directory (MAD)"_s);
    QVERIFY(m_steps.contains(u"Sectors 1–15: read the NDEF data"_s));

    // Formatted tag: access bits, then key B
    m_steps.clear();
    result = start(w, tag);
    QVERIFY2(result.at(0).toBool(), qPrintable(result.at(1).toString()));
    QVERIFY(m_steps.contains(u"Read the access bits"_s));
    QVERIFY(m_steps.contains(u"Find key B: try key 1 of 1"_s));

    // Unknown password: every key B, then failure
    FakeClassic locked(64);
    mfcndef::Request protect = request(MfcNdefJob::Kind::Write, locked);
    protect.message = h("D00000");
    protect.protection = mfc::Protection::Password;
    protect.newKeyB = h("A1B2C3D4E5F6");
    result = start(protect, locked);
    QVERIFY2(result.at(0).toBool(), qPrintable(result.at(1).toString()));
    mfcndef::Request plain = request(MfcNdefJob::Kind::Write, locked);
    plain.message = h("D00001");
    plain.keyBCandidates = {h("000000000000")};
    m_steps.clear();
    result = start(plain, locked);
    QVERIFY(!result.at(0).toBool());
    QVERIFY(m_steps.contains(u"Find key B: try key 1 of 2"_s));
    QCOMPARE(m_steps.last(), u"Find key B: try key 2 of 2"_s);
    QCOMPARE(m_conn->processes()->step(), QString());

    // Bambu clone reset: key A, then key B
    FakeClassic clone(64);
    makeBambuClone(clone);
    m_steps.clear();
    result = startReset(resetRequest(clone), clone);
    QVERIFY2(result.at(0).toBool(), qPrintable(result.at(1).toString()));
    QCOMPARE(m_steps.mid(0, 5),
             (QStringList{u"Sector 0: reset keys and access bits with key A 1 of 3"_s,
                          u"Sector 0: reset the access bits with key B 1 of 2"_s,
                          u"Sector 0: reset the keys"_s,
                          u"Sector 0: clear the data blocks"_s,
                          u"Sector 0: check the transport state"_s}));
    QCOMPARE(m_steps.last(), u"Sector 15: check the transport state"_s);
    QCOMPARE(m_conn->processes()->step(), QString());

    // Failed reset: no key A opens sector 0
    FakeClassic foreign(64);
    foreign.setTrailer(0, h("112233445566"), h("FF0780"), 0x69, h("112233445566"));
    m_steps.clear();
    result = startReset(resetRequest(foreign), foreign);
    QVERIFY(!result.at(0).toBool());
    QCOMPARE(m_steps,
             (QStringList{u"Sector 0: reset keys and access bits with key A 1 of 3"_s,
                          u"Sector 0: reset keys and access bits with key A 2 of 3"_s,
                          u"Sector 0: reset keys and access bits with key A 3 of 3"_s}));
    QCOMPARE(m_conn->processes()->step(), QString());
}

QTEST_MAIN(TestMfc)
#include "tst_mfc.moc"

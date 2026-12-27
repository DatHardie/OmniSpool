#include "core/bambudumpstore.h"
#include "core/frontend.h"
#include "core/mfc.h"
#include "core/openspool.h"
#include "core/passwordstore.h"
#include "core/readerconnection.h"
#include "core/secretbackend.h"
#include "core/sectorscan.h"
#include "core/taganalyzer.h"
#include "core/tagreport.h"
#include "core/tagreset.h"
#include "fakeclassic.h"
#include "fakentag.h"
#include "loopbackdevice.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <algorithm>
#include <functional>

using namespace Qt::StringLiterals;
using namespace taganalysis;

namespace {

QByteArray h(const char *hex)
{
    return QByteArray::fromHex(hex);
}

const QByteArray Password = h("11223344AABB"); // PWD + PACK

QByteArray openSpoolMessage()
{
    OpenSpoolData d;
    d.type = u"PLA"_s;
    d.brand = u"Acme"_s;
    d.colorHex = u"112233"_s;
    d.minTemp = 190;
    d.maxTemp = 220;
    return openspool::toNdefMessage(d);
}

// Formats a blank card as OmniSpool does
void writeOpenSpool(FakeClassic &tag, mfc::Protection protection)
{
    QString error;
    const QList<mfc::Write> writes = mfc::planNdef(tag.blocks(), openSpoolMessage(), protection,
                                                   Password, &error);
    QVERIFY2(!writes.isEmpty(), qPrintable(error));
    for (const mfc::Write &w : writes) {
        const QJsonObject r = tag.handle({{u"cmd"_s, u"mfcwrite"_s}, {u"uid"_s, tag.uid},
                                          {u"block"_s, w.block},
                                          {u"data"_s, QString::fromLatin1(w.data.toHex())},
                                          {u"key"_s, u"FFFFFFFFFFFF"_s}});
        QCOMPARE(r.value(u"status"_s).toString(), u"ok"_s);
    }
}

// Clone as written to a magic tag
void makeBambuClone(FakeClassic &tag)
{
    tag.uid = u"C0FFEE01"_s;
    tag.memory.replace(0, 4, h("C0FFEE01"));
    const QList<QByteArray> keys = BambuDump::deriveKeysA(h("C0FFEE01"));
    for (int s = 0; s < 16; ++s) {
        tag.setTrailer(s, keys.at(s), h("878787"), 0x69, QByteArray(6, char(0xB0 + s)));
        for (int b = qMax(1, s * 4); b < s * 4 + 3; ++b)
            tag.memory.replace(b * 16, 16, QByteArray(16, char(0x11)));
    }
}

bool isTransport(const FakeClassic &tag)
{
    const QByteArray ff = mfc::transportKey();
    for (int b = 1; b < tag.blocks(); ++b) {
        const QByteArray want = mfc::isTrailer(b) ? mfc::trailer(ff, h("FF0780"), 0x69, ff)
                                                  : QByteArray(16, '\0');
        if (tag.block(b) != want)
            return false;
    }
    return true;
}

// Says yes, after "before"
class YesAsker : public Asker
{
public:
    void ask(const Question &question, std::function<void(bool)> answer) override
    {
        asked = question;
        before();
        answer(true);
    }
    std::function<void()> before;
    Question asked;
};

} // namespace

class TestTagReset : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    void trailerRightsKnownValues();
    void keyCandidates();
    void ntagDeliveryValues();
    void sectorLists();

    void impossiblePlans();
    void blankClassic();
    void openSpoolClassic();
    void resetTrailerWrites();
    void resetWriteFailsOnce_data();
    void resetWriteFailsOnce();
    void resetWriteRefused();
    void resetTagRemoved();
    void wrongTypeRescue();
    void wrongTypeNeedsMagicCheck();
    void block0ProbeNeedsFullRaw();
    void passwordClassic();
    void lockedClassic();
    void bambuClone();
    void bambuOriginal();
    void unknownSectorKey();
    void gen1aBackdoor();
    void gen4Backdoor();

    void ntagDelivered();
    void ntagOpenSpoolWithPassword();
    void ntagLockedOrReadOnly();
    void otherTag();
    void analyzerErrors();

    void writeCheckClassic();
    void writeCheckNtag();
    void writeCheckBambuClone();
    void sectorScanUnplugged();

private:
    // Fake answers until done() is true
    bool serve(const std::function<QJsonObject(const QJsonObject &)> &tag,
               const std::function<bool()> &running);
    bool analyze(const std::function<QJsonObject(const QJsonObject &)> &tag);
    bool reset(const tagreset::Plan &plan, const std::function<QJsonObject(const QJsonObject &)> &tag,
               QString *error = nullptr);
    void saveDump(const FakeClassic &tag);

    QTemporaryDir m_dir;
    ReaderConnection *m_conn = nullptr;
    LoopbackDevice *m_device = nullptr;
    PasswordStore *m_store = nullptr;
    TagAnalyzer *m_analyzer = nullptr;
    TagResetJob *m_reset = nullptr;
};

void TestTagReset::initTestCase()
{
    QVERIFY(m_dir.isValid());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_dir.path());
    QCoreApplication::setOrganizationName(u"OmniSpoolTest"_s);
    QCoreApplication::setApplicationName(u"TagResetTest"_s);
    qputenv("OMNISPOOL_BAMBU_DUMPS_DIR", QDir::toNativeSeparators(m_dir.filePath(u"dumps"_s)).toUtf8());
    qputenv("OMNISPOOL_BAMBU_SCANS_DIR", QDir::toNativeSeparators(m_dir.filePath(u"scans"_s)).toUtf8());
}

void TestTagReset::init()
{
    QSettings().clear();
    QDir(m_dir.filePath(u"dumps"_s)).removeRecursively();
    QVERIFY(QDir().mkpath(m_dir.filePath(u"dumps"_s)));
    m_conn = new ReaderConnection;
    m_device = new LoopbackDevice(m_conn);
    m_conn->attachDevice(m_device);
    m_device->feed(R"({"status":"ready","device":"D","fw":32,"proto":16,)"
                   R"("cmds":["ping","select","mfcread","mfcwrite","mfcwprobe","raw","field",)"
                   R"("ntagread","ntagwrite","ntagprotect","ntagunprotect"],"maxline":8192,"maxdata":8192,)"
                   R"("readers":[{"chip":"MFRC522","raw":["crc","bits","nocrc"]}]})" "\n");
    m_store = new PasswordStore(std::make_unique<MemorySecretBackend>(), m_conn);
    m_analyzer = new TagAnalyzer(m_conn, m_store, m_conn);
    m_reset = new TagResetJob(m_conn, m_conn);
}

void TestTagReset::cleanup()
{
    delete m_conn;
}

bool TestTagReset::serve(const std::function<QJsonObject(const QJsonObject &)> &tag,
                         const std::function<bool()> &running)
{
    for (int guard = 0; guard < 3000 && running(); ++guard) {
        const QByteArray line = m_device->takeWritten();
        if (line.isEmpty()) {
            QTest::qWait(1); // keychain answers later
            continue;
        }
        const QJsonObject reply = tag(QJsonDocument::fromJson(line).object());
        m_device->feed(QJsonDocument(reply).toJson(QJsonDocument::Compact) + '\n');
    }
    return !running();
}

bool TestTagReset::analyze(const std::function<QJsonObject(const QJsonObject &)> &tag)
{
    QSignalSpy done(m_analyzer, &TagAnalyzer::finished);
    QString error;
    if (!m_analyzer->start(&error)) {
        qWarning() << error;
        return false;
    }
    if (!serve(tag, [this] { return m_analyzer->isRunning(); }) || done.size() != 1)
        return false;
    if (!done.at(0).at(0).toBool())
        qWarning() << done.at(0).at(1).toString();
    return done.at(0).at(0).toBool();
}

bool TestTagReset::reset(const tagreset::Plan &plan,
                         const std::function<QJsonObject(const QJsonObject &)> &tag, QString *error)
{
    QSignalSpy done(m_reset, &TagResetJob::finished);
    QString startError;
    if (!m_reset->start(plan, &startError)) {
        if (error)
            *error = startError;
        return false;
    }
    if (!serve(tag, [this] { return m_reset->isRunning(); }) || done.size() != 1)
        return false;
    if (error)
        *error = done.at(0).at(1).toString();
    return done.at(0).at(0).toBool();
}

void TestTagReset::saveDump(const FakeClassic &tag)
{
    QJsonArray blocks;
    for (int b = 0; b < 64; ++b)
        blocks.append(QString::fromLatin1(tag.block(b).toHex().toUpper()));
    QFile f(QDir(m_dir.filePath(u"dumps"_s)).filePath(tag.uid + u".json"_s));
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(QJsonDocument(QJsonObject{{u"uid"_s, tag.uid}, {u"blocks"_s, blocks}}).toJson());
}

// Unplugged while the question is open
void TestTagReset::sectorScanUnplugged()
{
    FakeClassic tag(64);
    YesAsker asker;
    asker.before = [this] { m_conn->close(); };
    SectorScan scan(m_conn, &asker);
    QSignalSpy done(&scan, &SectorScan::finished), log(&scan, &SectorScan::logMessage);
    QVERIFY(scan.start());
    QVERIFY(serve([&](const QJsonObject &c) { return tag.handle(c); }, [&] { return scan.isRunning(); }));
    QCOMPARE(done.size(), 1);
    QCOMPARE(done.at(0).at(0).toBool(), false);
    QCOMPARE(scan.result().code, u"no_answer"_s);
    QCOMPARE(scan.result().message, ReaderConnection::notConnectedMessage());
    // Said once, in the log
    QCOMPARE(asker.asked.id, u"sector-scan"_s);
    QVERIFY(!asker.asked.text.contains(u"Keep the tag"_s));
    const auto keeps = [](const QVariantList &l) { return l.at(0).toString().contains(u"Keep the tag"_s); };
    QCOMPARE(int(std::count_if(log.begin(), log.end(), keeps)), 1);
}

void TestTagReset::trailerRightsKnownValues()
{
    // MF1S50YYX_V1 Table 7
    const auto rights = [](quint8 t, bool b) {
        const mfc::TrailerRights r = mfc::trailerRights(t, b);
        return QList<bool>{r.keyA, r.access, r.keyB};
    };
    QCOMPARE(rights(1, false), (QList<bool>{true, true, true}));
    QCOMPARE(rights(1, true), (QList<bool>{false, false, false}));
    QCOMPARE(rights(3, true), (QList<bool>{true, true, true}));
    QCOMPARE(rights(5, true), (QList<bool>{false, true, false}));
    QCOMPARE(rights(5, false), (QList<bool>{false, false, false}));
    QCOMPARE(rights(0, false), (QList<bool>{true, false, true}));
    QCOMPARE(rights(4, true), (QList<bool>{true, false, true}));
    for (quint8 t : {2, 6, 7})
        QVERIFY(!mfc::trailerRights(t, false).any() && !mfc::trailerRights(t, true).any());
    QVERIFY(!mfc::trailerRights(9, true).any());
    for (quint8 t = 0; t < 8; ++t)
        QCOMPARE(mfc::keyBReadable(t), t <= 2);
    QVERIFY(mfc::dataAccessText(2).contains(u"write never"_s));
    QVERIFY(mfc::trailerAccessText(6).contains(u"locked for good"_s));
    QVERIFY(mfc::trailerAccessText(8).isEmpty());
}

void TestTagReset::keyCandidates()
{
    FakeClassic tag(64);
    makeBambuClone(tag);
    BambuDump dump;
    dump.uid = tag.uid;
    dump.data = tag.memory;
    tagkeys::Keys keys = tagkeys::forUid(tag.uid, 16, dump);
    QCOMPARE(keys.classicA.size(), 16);
    QList<tagkeys::Source> a;
    for (const tagkeys::Key &k : keys.classicA.at(3))
        a << k.source;
    // Dump key A equals the Bambu key
    QCOMPARE(a, (QList<tagkeys::Source>{tagkeys::Source::Transport, tagkeys::Source::Mad,
                                        tagkeys::Source::Ndef, tagkeys::Source::Bambu,
                                        tagkeys::Source::Zero}));
    QCOMPARE(keys.classicB.at(3).at(1).key, QByteArray(6, char(0xB3)));
    QCOMPARE(keys.classicB.at(3).at(1).source, tagkeys::Source::Dump);

    // 4K and an invalid UID: no Bambu keys
    for (const tagkeys::Keys &k : {tagkeys::forUid(tag.uid, 40, dump), tagkeys::forUid(u""_s, 16, {})}) {
        for (const QList<tagkeys::Key> &list : k.classicA) {
            for (const tagkeys::Key &key : list)
                QVERIFY(key.source != tagkeys::Source::Bambu && key.source != tagkeys::Source::Dump);
        }
    }
    tagkeys::addPassword(&keys, Password);
    tagkeys::addPassword(&keys, Password);
    tagkeys::addPassword(&keys, h("1122"));
    QCOMPARE(keys.ntagPasswords, QList<QByteArray>{Password});
    QCOMPARE(keys.classicB.at(0).last().source, tagkeys::Source::Password);
}

void TestTagReset::sectorLists()
{
    QCOMPARE(sectorList({}), QString());
    QCOMPARE(sectorList({5}), u"5"_s);
    QCOMPARE(sectorList({0, 1, 2, 3, 5, 7, 8}), u"0–3, 5, 7–8"_s);
}

void TestTagReset::ntagDeliveryValues()
{
    // NXP data sheet Rev. 3.2, Tables 5-7
    QCOMPARE(ntagDeliveryData(u"NTAG213"_s, 144).left(8), h("0103A00C340300FE"));
    QCOMPARE(ntagDeliveryData(u"NTAG215"_s, 504).left(8), h("0300FE0000000000"));
    QCOMPARE(ntagDeliveryData(u"NTAG216"_s, 888).size(), 888);
    QCOMPARE(ntagDeliveryData(u"NTAG216"_s, 888).mid(4).count('\0'), 884);
    QVERIFY(ntagDeliveryData(u"NTAG210"_s, 48).isEmpty());
    QVERIFY(ntagDeliveryData(u"NTAG213"_s, 4).isEmpty());
}

void TestTagReset::impossiblePlans()
{
    QString error;
    QVERIFY(!m_reset->start({}, &error));
    QCOMPARE(error, u"Nothing to reset."_s);
    osc::tagreset::Plan blocked;
    blocked.strategy = tagreset::Strategy::Ntag;
    blocked.blockers = {osc::Text("", "first"), osc::Text("", "second")};
    QVERIFY(!m_reset->start(tagreset::fromCore(blocked), &error));
    QCOMPARE(error, u"first"_s);
    QVERIFY(!m_reset->isRunning());
    QVERIFY(m_device->takeWritten().isEmpty());
}

void TestTagReset::blankClassic()
{
    FakeClassic tag(64);
    QVERIFY(analyze([&](const QJsonObject &c) { return tag.handle(c); }));
    const Report &r = m_analyzer->report();
    QCOMPARE(r.family, Family::Classic);
    QCOMPARE(r.content, Content::Empty);
    QCOMPARE(r.sectors.size(), 16);
    QCOMPARE(r.sectors.at(7).kind, SectorKind::Transport);
    QVERIFY(r.sectors.at(7).keyBReadable);
    QCOMPARE(r.sectors.at(7).keyB.source, tagkeys::Source::Read);
    QCOMPARE(r.block0Writable, 0);
    QVERIFY(describe(r).join(u'\n').contains(u"read A|B, write A|B (transport)"_s));
    const tagreset::Plan p = tagreset::plan(r);
    QVERIFY(p.possible());
    QCOMPARE(p.strategy, tagreset::Strategy::Classic);
    QVERIFY(!p.strongConfirm);
    QVERIFY(reset(p, [&](const QJsonObject &c) { return tag.handle(c); }));
    QVERIFY(isTransport(tag));
}

void TestTagReset::openSpoolClassic()
{
    FakeClassic tag(64);
    writeOpenSpool(tag, mfc::Protection::None);
    const QByteArray block0 = tag.block(0);
    QVERIFY(analyze([&](const QJsonObject &c) { return tag.handle(c); }));
    const Report &r = m_analyzer->report();
    QCOMPARE(r.content, Content::OpenSpool);
    QCOMPARE(r.contentDetail, u"PLA, Acme, #112233"_s);
    QCOMPARE(r.sectors.at(0).kind, SectorKind::Mad);
    QCOMPARE(r.sectors.at(1).kind, SectorKind::Ndef);
    QCOMPARE(r.sectors.at(1).keyB.key, mfc::transportKey());
    QVERIFY(!r.sectors.at(1).keyBReadable);
    const tagreset::Plan p = tagreset::plan(r);
    QVERIFY2(p.possible(), qPrintable(p.blockers.join(u' ')));
    QString error;
    QVERIFY2(reset(p, [&](const QJsonObject &c) { return tag.handle(c); }, &error), qPrintable(error));
    QVERIFY(isTransport(tag));
    QCOMPARE(tag.block(0), block0);
    QVERIFY(analyze([&](const QJsonObject &c) { return tag.handle(c); }));
    QCOMPARE(m_analyzer->report().content, Content::Empty);
}

// Each trailer write risks the sector
void TestTagReset::resetTrailerWrites()
{
    int trailers = 0;
    FakeClassic *current = nullptr;
    const auto count = [&](const QJsonObject &c) {
        if (c.value(u"cmd"_s).toString() == u"mfcwrite"_s && c.value(u"block"_s).toInt() % 4 == 3)
            ++trailers;
        return current->handle(c);
    };
    // Transport: trailers stay as they are
    FakeClassic blank(64);
    current = &blank;
    QVERIFY(analyze(count));
    trailers = 0;
    QVERIFY(reset(tagreset::plan(m_analyzer->report()), count));
    QCOMPARE(trailers, 0);
    QVERIFY(isTransport(blank));
    // MAD 787788, NDEF 7F0788: one key B write
    FakeClassic os(64);
    writeOpenSpool(os, mfc::Protection::None);
    current = &os;
    QVERIFY(analyze(count));
    trailers = 0;
    QString error;
    QVERIFY2(reset(tagreset::plan(m_analyzer->report()), count, &error), qPrintable(error));
    QCOMPARE(trailers, 16);
    QVERIFY(isTransport(os));
    // Bambu 878787: B writes bits, A the keys
    FakeClassic clone(64);
    makeBambuClone(clone);
    clone.block0Writable = true;
    saveDump(clone);
    current = &clone;
    QVERIFY(analyze(count));
    trailers = 0;
    QVERIFY2(reset(tagreset::plan(m_analyzer->report()), count, &error), qPrintable(error));
    QCOMPARE(trailers, 32);
    QVERIFY(isTransport(clone));
}

void TestTagReset::resetWriteFailsOnce_data()
{
    QTest::addColumn<int>("content");
    QTest::addColumn<int>("blocks");
    for (const int blocks : {20, 64, 256}) {
        QTest::addRow("%d blocks: key A writes the trailer", blocks) << 0 << blocks;
        QTest::addRow("%d blocks: key B writes the trailer", blocks) << 1 << blocks;
    }
    QTest::newRow("key B, then key A") << 2 << 64; // Bambu Lab
}

// Every write once reported as failed
void TestTagReset::resetWriteFailsOnce()
{
    QFETCH(int, content);
    QFETCH(int, blocks);
    const int sectors = mfc::sectorCount(blocks);
    FakeClassic start(blocks);
    if (content == 0) {
        for (int s = 0; s < sectors; ++s)
            start.setTrailer(s, mfc::madKeyA(), h("FF0780"), 0x69, mfc::transportKey());
    } else if (content == 1 && blocks == 20) { // too small for OpenSpool
        for (int s = 0; s < sectors; ++s)
            start.setTrailer(s, mfc::ndefKeyA(), h("7F0788"), 0x40, mfc::transportKey());
    } else if (content == 1) {
        writeOpenSpool(start, mfc::Protection::None);
    } else {
        makeBambuClone(start);
        saveDump(start);
    }
    QVERIFY(analyze([&](const QJsonObject &c) { return start.handle(c); }));
    const tagreset::Plan p = tagreset::plan(m_analyzer->report());
    QVERIFY(p.possible());
    enum Fault { Refused, Stored, StoredSecond }; // write_failed once, once, twice
    for (const int sector : {0, 1, sectors / 2, sectors - 1}) {
        for (int block = qMax(1, mfc::firstBlock(sector)); block <= mfc::trailerBlock(sector); ++block) {
            const bool trailer = mfc::isTrailer(block);
            for (int nth = 1; nth <= (content == 2 && trailer ? 2 : 1); ++nth) {
                for (const auto &[fault, deaf] : {std::pair(Refused, false), {Stored, false}, {StoredSecond, false},
                                                  {Refused, true}, {Stored, true}}) {
                    if (fault == StoredSecond && !trailer)
                        continue;
                    FakeClassic tag = start;
                    tag.failBlock = block;
                    tag.failStores = fault == Stored;
                    tag.failStoresLast = fault == StoredSecond;
                    tag.failDeafens = deaf;
                    int seen = 0;
                    QString error;
                    const bool ok = reset(p, [&](const QJsonObject &c) {
                        const int first = c.value(u"block"_s).toInt();
                        if (c.value(u"cmd"_s) == u"mfcwrite"_s && block >= first
                            && block < first + c.value(u"data"_s).toString().size() / 32 && ++seen == nth)
                            tag.failTimes = fault == StoredSecond ? 2 : 1;
                        return tag.handle(c);
                    }, &error);
                    const QString where = u"block %1, write %2, fault %3, login %4: %5"_s.arg(block).arg(nth).arg(fault).arg(deaf).arg(error);
                    QVERIFY2(tag.failTimes + tag.lostLogins == 0, qPrintable(where));
                    QVERIFY2(ok, qPrintable(where));
                    QVERIFY2(isTransport(tag), qPrintable(where));
                }
            }
        }
        // Only one login fails, at every command
        for (int nth = 1, seen = 0; nth == 1 || seen >= nth - 1; ++nth) {
            FakeClassic tag = start;
            seen = 0;
            QString error;
            const bool ok = reset(p, [&](const QJsonObject &c) {
                if (c.contains(u"key"_s) && mfc::sectorOf(c.value(u"block"_s).toInt()) == sector && ++seen == nth)
                    tag.lostLogins = 1;
                return tag.handle(c);
            }, &error);
            QCOMPARE(tag.lostLogins, 0);
            QVERIFY2(ok, qPrintable(u"sector %1, command %2: %3"_s.arg(sector).arg(nth).arg(error)));
            QVERIFY(isTransport(tag));
        }
    }
}

// Key A FF opens the old trailer too
void TestTagReset::resetWriteRefused()
{
    for (const QByteArray &keyA : {mfc::transportKey(), mfc::madKeyA()}) {
        FakeClassic tag(64);
        const QByteArray keyB = h("C1C2C3C4C5C6");
        for (int s = 0; s < 16; ++s)
            tag.setTrailer(s, keyA, h("FF0780"), 0x69, keyB);
        tag.memory.replace(4 * 16, 16, QByteArray(16, 'x'));
        const auto serve = [&](const QJsonObject &c) { return tag.handle(c); };
        QVERIFY(analyze(serve));
        const tagreset::Plan p = tagreset::plan(m_analyzer->report());
        QVERIFY(p.possible());
        tag.failBlock = 7;
        tag.failTimes = 2;
        QString error;
        QVERIFY(!reset(p, serve, &error));
        QCOMPARE(error, u"Writing failed."_s);
        QCOMPARE(tag.failTimes, 0);
        QCOMPARE(tag.block(4), QByteArray(16, 'x'));
        QCOMPARE(tag.keyB(1), keyB);
        // The next run finishes it
        QVERIFY(analyze(serve));
        QVERIFY(reset(tagreset::plan(m_analyzer->report()), serve, &error));
        QVERIFY(isTransport(tag));
    }
}

void TestTagReset::resetTagRemoved()
{
    FakeClassic tag(64);
    writeOpenSpool(tag, mfc::Protection::None);
    // Sector 1 trailer fails; gone: the tag left
    const auto failAt = [&tag](bool gone) {
        return [&tag, gone](const QJsonObject &c) {
            const QString cmd = c.value(u"cmd"_s).toString();
            if (cmd == u"mfcwrite"_s && c.value(u"block"_s).toInt() == 7)
                return QJsonObject{{u"id"_s, c.value(u"id"_s)}, {u"status"_s, u"error"_s},
                                   {u"code"_s, gone ? u"tag_lost"_s : u"write_failed"_s}, {u"block"_s, 7},
                                   {u"message"_s, u"Write failed"_s}};
            if (cmd == u"select"_s && gone)
                return QJsonObject{{u"id"_s, c.value(u"id"_s)}, {u"status"_s, u"error"_s},
                                   {u"code"_s, u"no_tag"_s},
                                   {u"message"_s, u"No tag detected (timeout)"_s}};
            return tag.handle(c);
        };
    };
    QVERIFY(analyze([&](const QJsonObject &c) { return tag.handle(c); }));
    QString error;
    QVERIFY(!reset(tagreset::plan(m_analyzer->report()), failAt(true), &error));
    QCOMPARE(error, u"Tag %1 was removed during the reset."_s.arg(tag.uid));
    // Still there: the old reason stands
    QVERIFY(analyze([&](const QJsonObject &c) { return tag.handle(c); }));
    QVERIFY(!reset(tagreset::plan(m_analyzer->report()), failAt(false), &error));
    QCOMPARE(error, u"Writing failed."_s);
}

// Magic tag whose block 0 claims another type
void TestTagReset::wrongTypeRescue()
{
    FakeClassic tag(64);
    tag.block0Writable = true;
    tag.sakFromBlock0 = true;
    tag.memory.replace(0, 16, h("3A1C6DAEE500440003EF37C33A19A090"));
    const auto serveTag = [&](const QJsonObject &c) { return tag.handle(c); };
    QVERIFY(analyze(serveTag));
    const Report &r = m_analyzer->report();
    QVERIFY(r.wrongType());
    QCOMPARE(r.wrongTypeBlock0, tag.block(0));
    QVERIFY(describe(r).join(u'\n').contains(u"SAK 00 and ATQA 0044 make this MIFARE Classic "
                                             "magic tag claim another type"_s));
    QCOMPARE(tagreport::analysisJson(r).value(u"type_mismatch"_s).toObject(),
             (QJsonObject{{u"sak"_s, u"00"_s}, {u"atqa"_s, u"0044"_s}}));
    const tagreset::Plan p = tagreset::plan(r);
    QVERIFY(p.possible());
    QCOMPARE(p.strategy, tagreset::Strategy::WrongType);
    QString error;
    QVERIFY2(reset(p, serveTag, &error), qPrintable(error));
    QCOMPARE(tag.block(0), h("3A1C6DAEE508040003EF37C33A19A090"));
    // Classic again: the normal reset follows
    QVERIFY(analyze(serveTag));
    QCOMPARE(m_analyzer->report().family, Family::Classic);
    QVERIFY(!m_analyzer->report().wrongType());
    // MAD in sector 0: B writes block 0
    tag.memory.replace(5, 3, h("004400"));
    tag.setTrailer(0, mfc::madKeyA(), h("787788"), 0xC1, mfc::transportKey());
    QVERIFY(analyze(serveTag));
    QVERIFY(m_analyzer->report().wrongType());
    QCOMPARE(m_analyzer->report().wrongTypeKey, mfc::madKeyA());
    QVERIFY2(reset(tagreset::plan(m_analyzer->report()), serveTag, &error), qPrintable(error));
    QCOMPARE(tag.block(0).mid(5, 3), h("080400"));
    tag.block0Obeys = true;
    // MAD key A, but key A writes
    tag.memory.replace(5, 3, h("004400"));
    tag.setTrailer(0, mfc::madKeyA(), h("FF0780"), 0x69, mfc::transportKey());
    QVERIFY(analyze(serveTag));
    QVERIFY2(reset(tagreset::plan(m_analyzer->report()), serveTag, &error), qPrintable(error));
    QCOMPARE(tag.block(0).mid(5, 3), h("080400"));
    // Refused first: other key B, locked, block 0
    tag.memory.replace(5, 3, h("004400"));
    const auto refused = [&] {
        const int writes = tag.writes;
        const bool ok = analyze(serveTag) && m_analyzer->report().wrongType();
        const tagreset::Plan p = tagreset::plan(m_analyzer->report());
        return ok && !p.possible() && p.core.sequence.empty() && tag.writes == writes
               && p.blockers.join(u'\n').contains(u"Block 0 accepts no writes with the known keys"_s);
    };
    tag.setTrailer(0, mfc::madKeyA(), h("787788"), 0xC1, h("112233445566"));
    QVERIFY(refused());
    tag.setTrailer(0, mfc::madKeyA(), h("078F0F"), 0xC1, mfc::transportKey());
    QVERIFY(refused());
    tag.setTrailer(0, mfc::transportKey(), h("FF0780"), 0x69, mfc::transportKey());
    tag.block0Writable = false;
    QVERIFY(refused());
    tag.block0Writable = true;
    // Unknown keys: only a probe, nothing found
    tag.memory.replace(5, 3, h("004400"));
    tag.setTrailer(0, h("112233445566"), h("FF0780"), 0x69, h("112233445566"));
    QVERIFY(analyze(serveTag));
    QVERIFY(!m_analyzer->report().wrongType());
    QCOMPARE(m_analyzer->report().family, Family::Other);
}

// Reader without raw frames: no block 0 repair
void TestTagReset::wrongTypeNeedsMagicCheck()
{
    FakeClassic tag(64);
    tag.block0Writable = true;
    tag.sakFromBlock0 = true;
    tag.probesMagic = false;
    tag.memory.replace(0, 16, h("3A1C6DAEE500440003EF37C33A19A090"));
    m_device->feed(R"({"status":"ready","device":"D","fw":32,"proto":16,)"
                   R"("cmds":["ping","select","mfcread","mfcwrite","raw","field"],)"
                   R"("maxline":300,"maxdata":300,"readers":[{"chip":"PN532","raw":["crc"]}]})" "\n");
    QVERIFY(analyze([&](const QJsonObject &c) { return tag.handle(c); }));
    const Report &r = m_analyzer->report();
    QVERIFY(r.wrongType());
    QVERIFY(!r.identity.magicChecked);
    const tagreset::Plan p = tagreset::plan(r);
    QVERIFY(!p.possible());
    QVERIFY(p.blockers.join(u'\n').contains(u"repairs block 0 only after that check"_s));
    QVERIFY(p.core.sequence.empty());
    QCOMPARE(tag.writes, 0);
}

// Chips without short frames refuse mfcwprobe
void TestTagReset::block0ProbeNeedsFullRaw()
{
    for (const bool full : {false, true}) {
        m_device->feed(R"({"status":"ready","device":"D","fw":32,"proto":16,)"
                       R"("cmds":["ping","select","mfcread","mfcwrite","mfcwprobe","raw","field"],)"
                       R"("maxline":300,"maxdata":300,"readers":[{"chip":"X","raw":["crc")"
                       + QByteArray(full ? R"(,"bits","nocrc")" : "") + "]}]}\n");
        FakeClassic tag(64);
        QStringList commands;
        QVERIFY(analyze([&](const QJsonObject &c) {
            commands << c.value(u"cmd"_s).toString();
            return tag.handle(c);
        }));
        QCOMPARE(commands.count(u"mfcwprobe"_s), full ? 1 : 0);
        QCOMPARE(m_analyzer->report().block0Writable, full ? 0 : -1);
        QCOMPARE(m_analyzer->report().content, Content::Empty);
    }
}

void TestTagReset::passwordClassic()
{
    FakeClassic tag(64);
    writeOpenSpool(tag, mfc::Protection::Password);
    // Without the password: key B unknown
    QVERIFY(analyze([&](const QJsonObject &c) { return tag.handle(c); }));
    QCOMPARE(m_analyzer->report().content, Content::OpenSpool);
    tagreset::Plan p = tagreset::plan(m_analyzer->report());
    QVERIFY(!p.possible());
    QVERIFY(p.blockers.first().contains(u"the key for changing the protection is not known"_s));
    QString error;
    QVERIFY(!m_reset->start(p, &error));

    // Stored password of this UID
    bool added = false;
    m_store->add({u"Shelf"_s, Password.left(4), Password.mid(4)}, [&](bool ok, const QString &) { added = ok; });
    QTRY_VERIFY(added);
    m_store->setPasswordForUid(tag.uid, u"Shelf"_s);
    QVERIFY(analyze([&](const QJsonObject &c) { return tag.handle(c); }));
    QCOMPARE(m_analyzer->report().sectors.at(2).keyB.source, tagkeys::Source::Password);
    p = tagreset::plan(m_analyzer->report());
    QVERIFY(p.possible());
    QVERIFY(reset(p, [&](const QJsonObject &c) { return tag.handle(c); }, &error));
    QVERIFY(isTransport(tag));
}

void TestTagReset::lockedClassic()
{
    FakeClassic tag(64);
    writeOpenSpool(tag, mfc::Protection::Lock);
    QVERIFY(analyze([&](const QJsonObject &c) { return tag.handle(c); }));
    const tagreset::Plan p = tagreset::plan(m_analyzer->report());
    QVERIFY(!p.possible());
    QVERIFY(p.blockers.join(u' ').contains(u"can never be changed again"_s));
    const osc::tagreport::Field reset = tagreset::summary(p);
    QCOMPARE(reset.label.render(), std::string("Reset:"));
    QCOMPARE(reset.lines.front().render(), std::string("not possible"));
    QCOMPARE(int(reset.lines.size()), 1 + int(p.blockers.size()));
}

void TestTagReset::bambuClone()
{
    FakeClassic tag(64);
    makeBambuClone(tag);
    tag.block0Writable = true;
    saveDump(tag);
    QVERIFY(analyze([&](const QJsonObject &c) { return tag.handle(c); }));
    const Report &r = m_analyzer->report();
    QCOMPARE(r.content, Content::Bambu);
    QCOMPARE(r.block0Writable, 1);
    QCOMPARE(r.sectors.at(9).kind, SectorKind::Bambu);
    QCOMPARE(r.sectors.at(9).keyB.source, tagkeys::Source::Dump);
    QVERIFY(describe(r).contains(u"0–15    per sector (Bambu)  per sector (saved data)  878787"_s));
    const tagreset::Plan p = tagreset::plan(r);
    QVERIFY(p.possible());
    QVERIFY(!p.strongConfirm);
    QVERIFY(reset(p, [&](const QJsonObject &c) { return tag.handle(c); }));
    QVERIFY(isTransport(tag));
}

void TestTagReset::bambuOriginal()
{
    FakeClassic tag(64);
    makeBambuClone(tag);
    // No dump: key B unknown
    QVERIFY(analyze([&](const QJsonObject &c) { return tag.handle(c); }));
    QCOMPARE(m_analyzer->report().block0Writable, 0);
    tagreset::Plan p = tagreset::plan(m_analyzer->report());
    const QStringList text = describe(m_analyzer->report(), {tagreset::summary(p)});
    QVERIFY(text.contains(u"Content:  Bambu Lab"_s));
    QVERIFY(text.contains(u"0–15    per sector (Bambu)  unknown  878787"_s));
    QVERIFY(!p.possible());
    QCOMPARE(p.blockers, QStringList{u"Sectors 0–15: the key for changing the protection is not known."_s});
    // Key B from the collection
    saveDump(tag);
    QVERIFY(analyze([&](const QJsonObject &c) { return tag.handle(c); }));
    p = tagreset::plan(m_analyzer->report());
    QVERIFY(p.possible());
    QVERIFY(p.strongConfirm);
}

void TestTagReset::unknownSectorKey()
{
    FakeClassic tag(64);
    tag.setTrailer(5, h("123456789ABC"), h("FF0780"), 0x69, mfc::transportKey());
    QVERIFY(analyze([&](const QJsonObject &c) { return tag.handle(c); }));
    const Report &r = m_analyzer->report();
    QCOMPARE(r.sectors.at(5).kind, SectorKind::Unread);
    QCOMPARE(r.content, Content::Partial);
    QVERIFY(describe(r).contains(u"5       no known key fits"_s));
    const tagreset::Plan p = tagreset::plan(r);
    QCOMPARE(p.blockers, QStringList{u"Sector 5: no known key fits."_s});
}

void TestTagReset::gen1aBackdoor()
{
    FakeClassic tag(64);
    tag.gen1a = true;
    for (int s = 0; s < 16; ++s)
        tag.setTrailer(s, h("123456789ABC"), h("878787"), 0x69, h("CBA987654321"));
    tag.memory.replace(32, 16, QByteArray(16, char(0x55)));
    const QByteArray block0 = tag.block(0);
    QVERIFY(analyze([&](const QJsonObject &c) { return tag.handle(c); }));
    const tagreset::Plan p = tagreset::plan(m_analyzer->report());
    QCOMPARE(p.strategy, tagreset::Strategy::Gen1Backdoor);
    QVERIFY(p.possible());
    QString error;
    QVERIFY2(reset(p, [&](const QJsonObject &c) { return tag.handle(c); }, &error), qPrintable(error));
    QVERIFY(isTransport(tag));
    QCOMPARE(tag.block(0), block0);
    QCOMPARE(tagreset::transportImage(64).size(), 63 * 16);
    // Another card after the question: left alone
    FakeClassic other(64);
    other.gen1a = true;
    other.uid = u"11223344"_s;
    const QByteArray before = other.memory;
    QVERIFY(!reset(p, [&](const QJsonObject &c) { return other.handle(c); }, &error));
    QVERIFY2(error.contains(u"instead of tag 3A1C6DAE; nothing written"_s), qPrintable(error));
    QCOMPARE(other.memory, before);
    QCOMPARE(other.writes, 0);
    // A covered neighbour answers only the backdoor
    FakeClassic below(64);
    below.gen1a = true;
    below.uid = u"11223344"_s;
    below.memory.replace(0, 5, h("1122334444"));
    const QByteArray untouched = below.memory;
    QVERIFY(!reset(p, [&](const QJsonObject &c) {
        return c.value(u"cmd"_s).toString() == u"select"_s ? tag.handle(c) : below.handle(c);
    }, &error));
    QVERIFY2(error.contains(u"Tag 11223344 is on the reader instead of tag 3A1C6DAE; stopped."_s), qPrintable(error));
    QCOMPARE(below.memory, untouched);
}

void TestTagReset::gen4Backdoor()
{
    FakeClassic tag(64);
    tag.gen4 = true;
    for (int s = 0; s < 16; ++s)
        tag.setTrailer(s, h("123456789ABC"), h("078F0F"), 0x69, h("CBA987654321"));
    QVERIFY(analyze([&](const QJsonObject &c) { return tag.handle(c); }));
    const tagreset::Plan p = tagreset::plan(m_analyzer->report());
    QCOMPARE(p.strategy, tagreset::Strategy::Gen4Gtu);
    QString error;
    QVERIFY2(reset(p, [&](const QJsonObject &c) { return tag.handle(c); }, &error), qPrintable(error));
    QVERIFY(isTransport(tag));
    FakeClassic other(64);
    other.gen4 = true;
    other.uid = u"11223344"_s;
    QVERIFY(!reset(p, [&](const QJsonObject &c) { return other.handle(c); }, &error));
    QCOMPARE(other.writes, 0);
}

void TestTagReset::ntagDelivered()
{
    FakeNtag tag(u"NTAG215"_s);
    QVERIFY(analyze([&](const QJsonObject &c) { return tag.handle(c); }));
    const Report &r = m_analyzer->report();
    QCOMPARE(r.family, Family::Ntag);
    QCOMPARE(r.content, Content::Empty);
    const tagreset::Plan p = tagreset::plan(r);
    QVERIFY(p.possible());
    QCOMPARE(p.core.sequence.size(), size_t(2));
    QVERIFY(reset(p, [&](const QJsonObject &c) { return tag.handle(c); }));
    QCOMPARE(tag.data, ntagDeliveryData(u"NTAG215"_s, 504));
}

void TestTagReset::ntagOpenSpoolWithPassword()
{
    FakeNtag tag(u"NTAG215"_s);
    const ntag::TagInfo info = ntag::fromResponse(tag.handle({{u"cmd"_s, u"ntagread"_s}}));
    const ntag::WritePlan w = ntag::planWrite(info, openSpoolMessage());
    QVERIFY2(w.error.isEmpty(), qPrintable(w.error));
    tag.data.replace((w.startPage - 4) * 4, w.bytes.size(), w.bytes);
    tag.pwd = Password.left(4);
    tag.pack = Password.mid(4);
    tag.auth0 = ntag::ProtectFromPage;

    // Unknown password blocks the reset
    QVERIFY(analyze([&](const QJsonObject &c) { return tag.handle(c); }));
    QCOMPARE(m_analyzer->report().content, Content::OpenSpool);
    QVERIFY(tagreset::plan(m_analyzer->report()).blockers.join(u' ').contains(u"does not know it"_s));

    bool added = false;
    m_store->add({u"Shelf"_s, Password.left(4), Password.mid(4)}, [&](bool ok, const QString &) { added = ok; });
    QTRY_VERIFY(added);
    m_store->setPasswordForUid(tag.uid, u"Shelf"_s);
    QVERIFY(analyze([&](const QJsonObject &c) { return tag.handle(c); }));
    QCOMPARE(m_analyzer->report().ntagPassword, Password);
    const tagreset::Plan p = tagreset::plan(m_analyzer->report());
    QVERIFY(p.possible());
    QString error;
    QStringList sent;
    QVERIFY2(reset(p, [&](const QJsonObject &c) {
        sent.append(c.value(u"cmd"_s).toString());
        // Else a stop there leaves an unknown password
        if (sent.last() == u"ntagprotect"_s && tag.auth0 != 255)
            sent.append(u"protected"_s);
        return tag.handle(c);
    }, &error), qPrintable(error));
    QCOMPARE(sent.mid(sent.indexOf(u"ntagwrite"_s)), QStringList({u"ntagwrite"_s, u"ntagunprotect"_s, u"ntagprotect"_s}));
    QCOMPARE(tag.data, ntagDeliveryData(u"NTAG215"_s, 504));
    QCOMPARE(tag.pwd, h("FFFFFFFF"));
    QCOMPARE(tag.pack, h("0000"));
    QCOMPARE(tag.auth0, 255);
}

void TestTagReset::ntagLockedOrReadOnly()
{
    FakeNtag locked(u"NTAG216"_s);
    locked.lock = h("0000010000");
    QVERIFY(analyze([&](const QJsonObject &c) { return locked.handle(c); }));
    QVERIFY(tagreset::plan(m_analyzer->report()).blockers.join(u' ').contains(u"locked for good"_s));

    FakeNtag readOnly(u"NTAG216"_s);
    readOnly.cc = h("E1106D0F");
    QVERIFY(analyze([&](const QJsonObject &c) { return readOnly.handle(c); }));
    QVERIFY(tagreset::plan(m_analyzer->report()).blockers.join(u' ').contains(u"locked for good"_s));

    // CFGLCK without password: data only
    FakeNtag cfg(u"NTAG215"_s);
    cfg.access = 0x40;
    cfg.data.fill('\x7E');
    QVERIFY(analyze([&](const QJsonObject &c) { return cfg.handle(c); }));
    const tagreset::Plan p = tagreset::plan(m_analyzer->report());
    QVERIFY(p.possible());
    QCOMPARE(p.core.sequence.size(), size_t(1));
    QVERIFY(p.keeps.join(u' ').contains(u"CFGLCK"_s));
    QVERIFY(reset(p, [&](const QJsonObject &c) { return cfg.handle(c); }));
    QCOMPARE(cfg.data, ntagDeliveryData(u"NTAG215"_s, 504));
}

void TestTagReset::otherTag()
{
    const auto ultralight = [](const QJsonObject &c) {
        return QJsonObject{{u"id"_s, c.value(u"id"_s)}, {u"status"_s, u"ok"_s},
                           {u"uid"_s, u"04112233445566"_s}, {u"atqa"_s, u"0044"_s},
                           {u"sak"_s, u"00"_s}, {u"type"_s, u"MIFARE_UL"_s}};
    };
    QVERIFY(analyze(ultralight));
    QCOMPARE(m_analyzer->report().family, Family::Other);
    QCOMPARE(tagreset::plan(m_analyzer->report()).blockers,
             QStringList{u"This kind of tag cannot be reset."_s});
    QCOMPARE(tagreset::plan(Report()).blockers, QStringList{u"No tag identified."_s});
}

void TestTagReset::analyzerErrors()
{
    const auto noTag = [](const QJsonObject &c) {
        return QJsonObject{{u"id"_s, c.value(u"id"_s)}, {u"status"_s, u"error"_s},
                           {u"code"_s, u"no_tag"_s}, {u"message"_s, u"No tag detected (timeout)"_s}};
    };
    QSignalSpy done(m_analyzer, &TagAnalyzer::finished);
    QString error;
    QVERIFY(m_analyzer->start(&error));
    QVERIFY(!m_analyzer->start(&error));
    QCOMPARE(error, u"Another tag analysis is still running."_s);
    QVERIFY(serve(noTag, [this] { return m_analyzer->isRunning(); }));
    QCOMPARE(done.size(), 1);
    QCOMPARE(done.at(0).at(1).toString(), u"No tag on the reader."_s);

    // Reader lost during the analysis
    QVERIFY(m_analyzer->start(&error));
    QVERIFY(!m_device->takeWritten().isEmpty());
    m_conn->close();
    QTRY_COMPARE(done.size(), 2);
    QVERIFY(done.at(1).at(1).toString().contains(u"did not answer"_s));
}

void TestTagReset::writeCheckClassic()
{
    const auto check = [this](FakeClassic &tag) {
        return analyze([&](const QJsonObject &c) { return tag.handle(c); });
    };
    const QByteArray message = openSpoolMessage();
    FakeClassic blank(64);
    QVERIFY(check(blank));
    QCOMPARE(writecheck::openSpool(m_analyzer->report(), message), QStringList());
    QCOMPARE(writecheck::openSpoolUnprotect(m_analyzer->report()),
             QStringList{u"The tag has no password protection."_s});
    // Too large for a 1K card
    QVERIFY(writecheck::openSpool(m_analyzer->report(), QByteArray(1000, 'x')).join(u' ')
                .contains(u"does not fit"_s));

    // Rewriting own data is allowed
    FakeClassic plain(64);
    writeOpenSpool(plain, mfc::Protection::None);
    QVERIFY(check(plain));
    QCOMPARE(writecheck::openSpool(m_analyzer->report(), message), QStringList());

    FakeClassic password(64);
    writeOpenSpool(password, mfc::Protection::Password);
    QVERIFY(check(password));
    QCOMPARE(writecheck::openSpool(m_analyzer->report(), message), QStringList());
    QCOMPARE(writecheck::openSpoolUnprotect(m_analyzer->report()), QStringList());

    // Removing it stopped before the directory
    password.setTrailer(0, mfc::madKeyA(), h("787788"), 0xC1, h("5A6B7C8DE1F2"));
    for (int s = 1; s < 16; ++s)
        password.setTrailer(s, mfc::ndefKeyA(), h("7F0788"), 0x40, mfc::transportKey());
    QVERIFY(check(password));
    QCOMPARE(writecheck::openSpool(m_analyzer->report(), message), QStringList());
    QCOMPARE(writecheck::openSpoolUnprotect(m_analyzer->report()),
             QStringList{u"The directory of this tag has a key OmniSpool does not know, from an earlier password or "
                         "another program. If you know the password, choose it and try again."_s});

    FakeClassic locked(64);
    writeOpenSpool(locked, mfc::Protection::Lock);
    QVERIFY(check(locked));
    const QStringList lockedReasons = writecheck::openSpool(m_analyzer->report(), message);
    QCOMPARE(lockedReasons.size(), 1);
    QVERIFY2(lockedReasons.first().endsWith(u": locked for good."_s),
             qPrintable(lockedReasons.first()));
    QCOMPARE(writecheck::openSpoolUnprotect(m_analyzer->report()),
             QStringList{u"The tag is locked for good."_s});

    // A stopped lock: the same data finishes it
    const auto lockedAt = [](int blocks, const QList<int> &lockedSectors) {
        FakeClassic t(blocks);
        writeOpenSpool(t, mfc::Protection::None);
        for (const mfc::Write &w : mfc::planTrailers(blocks, mfc::Protection::Lock, {})) {
            if (lockedSectors.contains(mfc::sectorOf(w.block)))
                t.memory.replace(w.block * 16, 16, w.data);
        }
        return t;
    };
    const auto stopped = [&](FakeClassic t, const QByteArray &wanted) {
        return check(t) && writecheck::openSpool(m_analyzer->report(), wanted, osc::TagProtection::Lock).isEmpty();
    };
    QVERIFY(stopped(lockedAt(64, {1, 2, 3}), message));
    QVERIFY(stopped(lockedAt(256, {1, 2, 3}), message));
    QVERIFY(!stopped(lockedAt(64, {1, 2, 3}), openspool::toNdefMessage(OpenSpoolData())));
    // Not where locking starts: no stopped lock
    QVERIFY(!stopped(lockedAt(64, {2, 3}), message));
    // Complete, or the directory has a foreign key
    QList<int> all;
    for (int s = 0; s < 16; ++s)
        all << s;
    QVERIFY(!stopped(lockedAt(64, all), message));
    FakeClassic directory = lockedAt(64, all.mid(1));
    QVERIFY(stopped(directory, message));
    directory.setTrailer(0, mfc::madKeyA(), h("787788"), 0xC1, h("89ECA97F8C2A"));
    QVERIFY(!stopped(directory, message));
    // A password between locked sectors is no lock
    FakeClassic mixed = lockedAt(64, {1, 2, 3});
    FakeClassic withPassword(64);
    writeOpenSpool(withPassword, mfc::Protection::Password);
    mixed.memory.replace(mfc::trailerBlock(5) * 16, 16, withPassword.block(mfc::trailerBlock(5)));
    QVERIFY(!stopped(mixed, message));

    // Foreign keys, grouped per reason
    FakeClassic foreign(64);
    for (int s : {3, 4, 5, 9})
        foreign.setTrailer(s, h("123456789ABC"), h("FF0780"), 0x69, mfc::transportKey());
    QVERIFY(check(foreign));
    QCOMPARE(writecheck::openSpool(m_analyzer->report(), message),
             QStringList{u"Sectors 3–5, 9: no known key fits."_s});

    // Readable, but foreign data
    FakeClassic other(64);
    other.setTrailer(2, mfc::transportKey(), h("7F0788"), 0x69, mfc::transportKey());
    QVERIFY(check(other));
    QCOMPARE(writecheck::openSpool(m_analyzer->report(), message),
             QStringList{u"Sector 2: neither blank nor NDEF formatted."_s});

    FakeClassic bambu(64);
    makeBambuClone(bambu);
    QVERIFY(check(bambu));
    QCOMPARE(writecheck::openSpool(m_analyzer->report(), message),
             QStringList{u"The tag holds Bambu Lab data."_s});
    QCOMPARE(writecheck::openSpoolUnprotect(m_analyzer->report()),
             QStringList{u"The tag holds Bambu Lab data."_s});

    FakeClassic mini(20);
    QVERIFY(check(mini));
    QCOMPARE(writecheck::openSpool(m_analyzer->report(), message),
             QStringList{u"OpenSpool needs a MIFARE Classic tag with 1K or 4K."_s});

    // Blank sector beside the directory: only a reset
    const QStringList partly{u"The tag is only partly formatted."_s};
    for (const int blocks : {64, 256}) {
        FakeClassic tag(blocks);
        writeOpenSpool(tag, mfc::Protection::None);
        const int blankSector = blocks == 64 ? 5 : 20;
        tag.setTrailer(blankSector, mfc::transportKey(), h("FF0780"), 0x69, mfc::transportKey());
        QVERIFY(check(tag));
        QCOMPARE(writecheck::openSpool(m_analyzer->report(), message), partly);
        QVERIFY(tagreset::plan(m_analyzer->report()).possible());
        QCOMPARE(writecheck::openSpoolUnprotect(m_analyzer->report()),
                 QStringList{u"The tag has no password protection."_s});
        // Without a directory, formatting goes on
        tag.setTrailer(0, mfc::transportKey(), h("FF0780"), 0x69, mfc::transportKey());
        QVERIFY(check(tag));
        QCOMPARE(writecheck::openSpool(m_analyzer->report(), message), QStringList());
    }
    FakeClassic half(64);
    writeOpenSpool(half, mfc::Protection::Password);
    half.setTrailer(5, mfc::transportKey(), h("FF0780"), 0x69, mfc::transportKey());
    QVERIFY(check(half));
    QCOMPARE(writecheck::openSpoolUnprotect(m_analyzer->report()), partly);

    QCOMPARE(writecheck::openSpool(Report(), message), QStringList{u"No tag identified."_s});
    QCOMPARE(writecheck::openSpoolUnprotect(Report()), QStringList{u"No tag identified."_s});
}

void TestTagReset::writeCheckNtag()
{
    const QByteArray message = openSpoolMessage();
    FakeNtag delivered(u"NTAG215"_s);
    QVERIFY(analyze([&](const QJsonObject &c) { return delivered.handle(c); }));
    QCOMPARE(writecheck::openSpool(m_analyzer->report(), message), QStringList());
    QCOMPARE(writecheck::openSpoolUnprotect(m_analyzer->report()),
             QStringList{u"The tag has no password protection."_s});

    // Password unknown: the write flow asks
    FakeNtag protectedTag(u"NTAG215"_s);
    protectedTag.pwd = Password.left(4);
    protectedTag.pack = Password.mid(4);
    protectedTag.auth0 = ntag::ProtectFromPage;
    QVERIFY(analyze([&](const QJsonObject &c) { return protectedTag.handle(c); }));
    QCOMPARE(writecheck::openSpool(m_analyzer->report(), message), QStringList());
    QCOMPARE(writecheck::openSpoolUnprotect(m_analyzer->report()), QStringList());
    protectedTag.access = 0x40;
    QVERIFY(analyze([&](const QJsonObject &c) { return protectedTag.handle(c); }));
    QCOMPARE(writecheck::openSpoolUnprotect(m_analyzer->report()),
             QStringList{u"The protection of this tag can never be changed again."_s});

    FakeNtag small(u"NTAG213"_s);
    QVERIFY(analyze([&](const QJsonObject &c) { return small.handle(c); }));
    OpenSpoolData d;
    d.type = u"PLA"_s;
    d.brand = u"Acme"_s;
    d.colorHex = u"112233"_s;
    d.minTemp = 190;
    d.maxTemp = 220;
    d.colorName = u"Signal black"_s;
    d.note = u"Shelf 3, box 12, opened 2026"_s;
    const QStringList tooLarge = writecheck::openSpool(m_analyzer->report(), openspool::toNdefMessage(d));
    QCOMPARE(tooLarge.size(), 1);
    QVERIFY2(tooLarge.first().contains(u"does not fit on the NTAG213"_s), qPrintable(tooLarge.first()));

    FakeNtag readOnly(u"NTAG216"_s);
    readOnly.cc = h("E1106D0F");
    QVERIFY(analyze([&](const QJsonObject &c) { return readOnly.handle(c); }));
    QVERIFY(writecheck::openSpool(m_analyzer->report(), message).join(u' ').contains(u"read-only"_s));

    // Configuration locked: data yes, protection no
    FakeNtag fixedConfig(u"NTAG215"_s);
    fixedConfig.access = 0x40;
    QVERIFY(analyze([&](const QJsonObject &c) { return fixedConfig.handle(c); }));
    for (TagProtection p : {TagProtection::Keep, TagProtection::None})
        QCOMPARE(writecheck::openSpool(m_analyzer->report(), message, p), QStringList());
    for (TagProtection p : {TagProtection::Password, TagProtection::Lock})
        QVERIFY(writecheck::openSpool(m_analyzer->report(), message, p).join(u' ').contains(u"can never be changed again"_s));
    QVERIFY(!writecheck::sectorScan(m_analyzer->report()).isEmpty());
    fixedConfig.auth0 = 4;
    QVERIFY(analyze([&](const QJsonObject &c) { return fixedConfig.handle(c); }));
    QVERIFY(writecheck::openSpool(m_analyzer->report(), message, TagProtection::None)
                .join(u' ').contains(u"can never be changed again"_s)); // it has a password
    QCOMPARE(writecheck::openSpool(m_analyzer->report(), message, TagProtection::Keep), QStringList());

    QVERIFY(!writecheck::sectorScan(Report()).isEmpty());
    FakeClassic plain(64);
    QVERIFY(analyze([&](const QJsonObject &c) { return plain.handle(c); }));
    QCOMPARE(writecheck::sectorScan(m_analyzer->report()), QStringList());
    QCOMPARE(writecheck::reset(m_analyzer->report()), tagreset::plan(m_analyzer->report()).blockers);

    const auto ultralight = [](const QJsonObject &c) {
        return QJsonObject{{u"id"_s, c.value(u"id"_s)}, {u"status"_s, u"ok"_s},
                           {u"uid"_s, u"04112233445566"_s}, {u"atqa"_s, u"0044"_s},
                           {u"sak"_s, u"00"_s}, {u"type"_s, u"MIFARE_UL"_s}};
    };
    QVERIFY(analyze(ultralight));
    QCOMPARE(writecheck::openSpool(m_analyzer->report(), message),
             QStringList{u"OpenSpool needs an NTAG21x or a MIFARE Classic 1K/4K tag."_s});
}

void TestTagReset::writeCheckBambuClone()
{
    const auto check = [this](FakeClassic &tag) {
        return analyze([&](const QJsonObject &c) { return tag.handle(c); });
    };
    FakeClassic plain(64);
    QVERIFY(check(plain));
    QVERIFY(writecheck::bambuClone(m_analyzer->report()).first().startsWith(u"The UID of this tag cannot be changed."_s));
    // The probe of block 0 got no answer
    QVERIFY(analyze([&](const QJsonObject &c) {
        return c.value(u"cmd"_s).toString() == u"mfcwprobe"_s
                   ? QJsonObject{{u"id"_s, c.value(u"id"_s)}, {u"status"_s, u"error"_s}, {u"code"_s, u"tag_lost"_s}}
                   : plain.handle(c);
    }));
    QCOMPARE(m_analyzer->report().block0Writable, -1);
    QVERIFY(writecheck::bambuClone(m_analyzer->report()).first().startsWith(u"OmniSpool could not check"_s));
    QCOMPARE(plain.writes, 0);

    FakeClassic cuid(64);
    cuid.block0Writable = true;
    QVERIFY(check(cuid));
    QCOMPARE(writecheck::bambuClone(m_analyzer->report()), QStringList());
    cuid.setTrailer(6, h("123456789ABC"), h("FF0780"), 0x69, mfc::transportKey());
    QVERIFY(check(cuid));
    QCOMPARE(writecheck::bambuClone(m_analyzer->report()), QStringList{u"Sector 6: no known key fits."_s});
    cuid.setTrailer(6, mfc::transportKey(), h("FF0780"), 0x69, mfc::transportKey());
    for (int s : {7, 8, 12})
        cuid.setTrailer(s, mfc::transportKey(), h("7F0788"), 0x69, mfc::transportKey());
    QVERIFY(check(cuid));
    QCOMPARE(writecheck::bambuClone(m_analyzer->report()), QStringList()); // a reset empties it
    // MAD key in sector 0 hides Gen 2
    FakeClassic openSpool(64);
    openSpool.block0Writable = true;
    writeOpenSpool(openSpool, mfc::Protection::None);
    QVERIFY(check(openSpool));
    QCOMPARE(writecheck::bambuClone(m_analyzer->report()), QStringList()); // block 0 takes the write
    openSpool.block0Writable = false;
    QVERIFY(check(openSpool));
    QVERIFY(writecheck::bambuClone(m_analyzer->report()).first().startsWith(u"The UID of this tag cannot be changed at the moment."_s));

    // Backdoor cards need no keys
    FakeClassic gen4(64);
    gen4.gen4 = true;
    makeBambuClone(gen4);
    QVERIFY(check(gen4));
    QCOMPARE(writecheck::bambuClone(m_analyzer->report()), QStringList());
    FakeClassic ufuid(64);
    ufuid.extraMagic = {u"uscuid"_s};
    makeBambuClone(ufuid);
    QVERIFY(check(ufuid));
    QCOMPARE(writecheck::bambuClone(m_analyzer->report()), QStringList());

    FakeClassic gen1(64);
    gen1.gen1a = true;
    QVERIFY(check(gen1));
    QVERIFY(writecheck::bambuClone(m_analyzer->report()).first().startsWith(u"The AMS rejects Gen 1 tags."_s));
    FakeClassic fourK(256);
    fourK.block0Writable = true;
    QVERIFY(check(fourK));
    QCOMPARE(writecheck::bambuClone(m_analyzer->report()),
             QStringList{u"A Bambu Lab clone needs a MIFARE Classic 1K tag."_s});
    QVERIFY(!writecheck::bambuClone(Report()).isEmpty());

    // An older clone protects block 0 until reset
    FakeClassic cloned(64);
    cloned.block0Writable = true;
    cloned.block0Obeys = true;
    makeBambuClone(cloned);
    QVERIFY(check(cloned));
    QCOMPARE(m_analyzer->report().block0Writable, 0);
    QCOMPARE(writecheck::bambuClone(m_analyzer->report()),
             QStringList{u"The UID of this tag cannot be changed at the moment. If it is a Gen 2 tag (CUID), reset it "
                         "first."_s});
    const QString text = describe(m_analyzer->report()).join(u'\n');
    QVERIFY2(text.contains(u"a used Gen 2 tag only after a reset"_s), qPrintable(text));
    // Keys as after the reset
    for (int s = 0; s < 16; ++s)
        cloned.setTrailer(s, mfc::transportKey(), h("FF0780"), 0x69, mfc::transportKey());
    QVERIFY(check(cloned));
    QCOMPARE(writecheck::bambuClone(m_analyzer->report()), QStringList());
    QVERIFY(describe(m_analyzer->report()).join(u'\n').contains(u"writable (magic tag)"_s));
    QCOMPARE(cloned.writes, 0);
}

QTEST_MAIN(TestTagReset)
#include "tst_tagreset.moc"

// Cloning tags: plan, write check and flow
#include "core/bambuclone.h"
#include "core/bambudumpstore.h"
#include "core/mfc.h"
#include "core/openspool.h"
#include "core/openspoolwrite.h"
#include "core/passwordstore.h"
#include "core/protocol.h"
#include "core/readerconnection.h"
#include "core/secretbackend.h"
#include "core/taganalyzer.h"
#include "core/tagcloneflow.h"
#include "core/tagreset.h"
#include "core/tagresetflow.h"
#include "core/tigertagwrite.h"
#include "core/type5write.h"
#include "barcheck.h"
#include "fakeclassic.h"
#include "fakentag.h"
#include "fakereaderv.h"
#include "loopbackdevice.h"

#include <QElapsedTimer>
#include <QJsonDocument>
#include <QSettings>
#include <QTemporaryDir>
#include <QSignalSpy>
#include <QTest>

#include <type_traits>

using namespace Qt::StringLiterals;
using osc::tagclone::Method;

namespace {

const char *const Fw32 =
    R"({"status":"ready","device":"OmniSpool-ESP8266","fw":32,"proto":16,"mcu":"ESP8266",)"
    R"("cmds":["ping","subscribe","scan","ntagread","ntagwrite","ntagprotect","ntagunprotect",)"
    R"("ntaglock","select","mfcread","mfcwrite","raw","field","mfcwprobe"],)"
    R"("readers":[{"chip":"MFRC522","ver":"92","rf":["14a"],"raw":["crc","bits","nocrc"]}],)"
    R"("maxline":300,"maxdata":300,"events":["progress"]})";

QByteArray h(const char *hex)
{
    return QByteArray::fromHex(hex);
}

// Unplugged while the keychain opens
class ClosingBackend : public MemorySecretBackend
{
public:
    std::function<void()> onRead;
    void read(const QString &key, Done done) override
    {
        if (onRead)
            onRead();
        MemorySecretBackend::read(key, std::move(done));
    }
};

const QByteArray Password = h("11223344AABB"); // PWD + PACK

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

FakeClassic card(const char *uid, int blocks = 64)
{
    FakeClassic t(blocks);
    QByteArray b = h(uid);
    b += char(b.at(0) ^ b.at(1) ^ b.at(2) ^ b.at(3));
    t.memory.replace(0, 16, b + h("0804006263646566676869"));
    t.uid = QString::fromLatin1(uid);
    return t;
}

OpenSpoolData openSpoolData(const QString &type = u"PLA"_s)
{
    OpenSpoolData d;
    d.type = type;
    d.brand = u"Acme"_s;
    d.colorHex = u"112233"_s;
    d.minTemp = 190;
    d.maxTemp = 220;
    return d;
}

QByteArray openSpoolMessage(const QString &type = u"PLA"_s)
{
    return openspool::toNdefMessage(openSpoolData(type));
}

// As OmniSpool formats a blank card
void writeOpenSpool(FakeClassic &tag, mfc::Protection protection, const QString &type = u"PLA"_s)
{
    QString error;
    for (const mfc::Write &w : mfc::planNdef(tag.blocks(), openSpoolMessage(type), protection, Password, &error))
        tag.memory.replace(w.block * 16, w.data.size(), w.data);
    QVERIFY2(error.isEmpty(), qPrintable(error));
}

void writeBambu(FakeClassic &tag, bool keyB = true)
{
    const QList<QByteArray> keys = BambuDump::deriveKeysA(QByteArray::fromHex(tag.uid.toLatin1()));
    for (int s = 0; s < 16; ++s) {
        tag.setTrailer(s, keys.at(s), h("878787"), 0x69,
                       keyB ? QByteArray(6, '\0') : QByteArray(6, char(0xB0 + s)));
        for (int b = qMax(1, s * 4); b < s * 4 + 3; ++b)
            tag.memory.replace(b * 16, 16, QByteArray(16, char(b)));
    }
}

void store(fake::TagV &tag, const QByteArray &data)
{
    for (int i = 0; i < data.size(); i++)
        tag.blocks[size_t(i / tag.blockSize)][size_t(i % tag.blockSize)] = uint8_t(data.at(i));
}

} // namespace

class TestTagClone : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_dir;
    std::unique_ptr<ReaderConnection> m_conn;
    std::unique_ptr<PasswordStore> m_store;
    std::unique_ptr<TagCloneFlow> m_flow;
    LoopbackDevice *m_device = nullptr;
    TestAsker m_asker;
    std::function<QJsonObject(const QJsonObject &)> m_tag;
    QStringList m_log;
    QList<Hint> m_hints;
    QList<QJsonObject> m_writes; // commands that can write
    std::function<void(const QJsonObject &)> m_after; // after each command

    void connectReader(const QByteArray &ready)
    {
        m_flow.reset();
        m_conn = std::make_unique<ReaderConnection>();
        m_device = new LoopbackDevice(m_conn.get());
        m_conn->attachDevice(m_device);
        m_store = std::make_unique<PasswordStore>(std::make_unique<MemorySecretBackend>());
        m_flow = std::make_unique<TagCloneFlow>(m_conn.get(), m_store.get(), &m_asker);
        connect(m_flow.get(), &TagCloneFlow::logMessage, this, [this](const QString &t) { m_log << t; });
        connect(m_flow.get(), &TagCloneFlow::hint, this, [this](const Hint &hint) { m_hints << hint; });
        m_device->feed(ready + '\n');
        serve();
        m_conn->setTagWait(100);
    }
    // Answers until nothing more is sent
    void serve()
    {
        QElapsedTimer guard;
        guard.start();
        while (guard.elapsed() < 10000) {
            const QByteArray line = m_device->takeWritten().trimmed();
            if (line.isEmpty()) {
                QCoreApplication::processEvents();
                if (m_conn->isBusy())
                    continue;
                return;
            }
            const QJsonObject cmd = QJsonDocument::fromJson(line).object();
            const QString name = cmd.value(u"cmd"_s).toString();
            const QByteArray data = QByteArray::fromHex(cmd.value(u"data"_s).toString().toLatin1());
            if (name == u"mfcwrite"_s || name == u"ntagwrite"_s || name == u"raw"_s || name == u"scan"_s
                || name == u"ntagprotect"_s || name == u"ntagunprotect"_s || name == u"ntaglock"_s
                || (name == u"i15xfer"_s && !osrI15ReadOnly(uint8_t(data.at(0)))))
                m_writes << cmd;
            QJsonObject reply = name == u"subscribe"_s || !m_tag ? QJsonObject{{u"status"_s, u"ok"_s}}
                                                                 : m_tag(cmd);
            if (m_after)
                m_after(cmd);
            reply.insert(u"id"_s, cmd.value(u"id"_s));
            m_device->feed(QJsonDocument(reply).toJson(QJsonDocument::Compact) + '\n');
        }
        QFAIL("no end");
    }
    template<class Tag>
    void place(Tag &tag)
    {
        m_tag = [&tag](const QJsonObject &cmd) { return tag.handle(cmd); };
    }
    bool run(bool (TagCloneFlow::*start)())
    {
        m_log.clear();
        m_hints.clear();
        m_writes.clear();
        m_asker.asked.clear();
        bool ok = false, done = false;
        const auto c = connect(m_flow.get(), &TagCloneFlow::finished, this, [&](bool o) { ok = o; done = true; });
        const bool started = (m_flow.get()->*start)();
        if (started)
            serve();
        disconnect(c);
        if (started && !done)
            QTest::qFail("not finished", __FILE__, __LINE__);
        return started && ok;
    }
    template<class Tag>
    bool read(Tag &tag)
    {
        place(tag);
        return run(&TagCloneFlow::readSource);
    }
    template<class Tag>
    bool write(Tag &tag)
    {
        place(tag);
        return run(&TagCloneFlow::writeClone);
    }
    void savePassword(const QString &uid, const QString &name = u"Shelf"_s, const QByteArray &password = Password)
    {
        bool added = false;
        m_store->add({name, password.left(4), password.mid(4)}, [&](bool ok, const QString &) { added = ok; });
        QTRY_VERIFY(added);
        m_store->setPasswordForUid(uid, name);
    }
    QString code() const { return m_flow->result().code; }
    QString message() const { return m_flow->result().message; }
    QString question() const { return m_asker.asked.isEmpty() ? QString() : m_asker.asked.last().text; }

private slots:
    void initTestCase()
    {
        QVERIFY(m_dir.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_dir.path());
        QCoreApplication::setOrganizationName(u"OmniSpoolTest"_s);
        QCoreApplication::setApplicationName(u"TagCloneTest"_s);
        qputenv("OMNISPOOL_ORIGINALS_DIR", m_dir.filePath(u"originals"_s).toUtf8());
        qputenv("OMNISPOOL_BAMBU_SCANS_DIR", m_dir.filePath(u"scans"_s).toUtf8());
    }
    void init()
    {
        m_asker = TestAsker();
        m_tag = {};
        m_after = {};
        connectReader(Fw32);
    }

    void block0Values()
    {
        QVERIFY(mfc::block0Valid(card("11223344").block(0)));
        QVERIFY(mfc::block0Valid(h("3A1C6DAEE5880400C185149849803612"))); // SAK 88 as on NXP chips
        QVERIFY(!mfc::block0Valid(h("3A1C6DAEE60804006263646566676869"))); // BCC
        QVERIFY(!mfc::block0Valid(h("3A1C6DAEE50004006263646566676869"))); // SAK 00
        QVERIFY(!mfc::block0Valid(h("3A1C6DAEE50844006263646566676869"))); // 7-byte UID
        for (const char *sak : {"09", "18"})
            QVERIFY2(mfc::block0Valid(h(QByteArray("3A1C6DAEE5") + sak + "04006263646566676869")), sak);
        for (const char *sak : {"28", "38"}) // the reader refuses them too
            QVERIFY2(!mfc::block0Valid(h(QByteArray("3A1C6DAEE5") + sak + "04006263646566676869")), sak);
        QVERIFY(!mfc::block0Valid(h("3A1C6DAEE5")));
        QVERIFY(!mfc::block0Valid({}));
    }

    // Plain tag: all but block 0
    void classicToPlain_data()
    {
        QTest::addColumn<int>("content");
        QTest::newRow("blank") << 0;
        QTest::newRow("OpenSpool") << 1;
        QTest::newRow("OpenSpool with password") << 2;
    }
    void classicToPlain()
    {
        QFETCH(int, content);
        FakeClassic from = card("11223344"), to = card("A1B2C3D4");
        if (content == 1 || content == 2)
            writeOpenSpool(from, content == 1 ? mfc::Protection::None : mfc::Protection::Password);
        if (content == 2) { // key B as an own saved password
            savePassword(from.uid);
        }
        const QByteArray original = from.memory;
        QVERIFY2(read(from), qPrintable(message()));
        QVERIFY(message().contains(u"Ready to clone"_s) && message().contains(u"11223344"_s));
        QVERIFY(m_flow->source().notes.empty());
        QCOMPARE(corebridge::toQByteArray(m_flow->source().image), original);
        QVERIFY(m_writes.isEmpty());
        const bool ok = write(to);
        QCOMPARE(m_flow->result().method, Method::Memory);
        QCOMPARE(from.memory, original);
        QVERIFY2(ok, qPrintable(message()));
        QCOMPARE(to.memory.mid(16), original.mid(16));
        QCOMPARE(to.memory.left(16), card("A1B2C3D4").memory.left(16));
        QVERIFY(m_flow->result().verified && !m_flow->result().sameUid);
        QCOMPARE(m_flow->result().written, content != 0);
        QCOMPARE(m_asker.asked.size(), content ? 1 : 0); // blank onto blank: nothing to do
        if (content) {
            QCOMPARE(m_asker.asked.last().id, u"tag-clone"_s);
            QVERIFY2(question().contains(u"keeps its UID A1B2C3D4"_s), qPrintable(question()));
        }
        // Once more: nothing to write
        QVERIFY(write(to));
        QVERIFY(m_writes.isEmpty() && m_asker.asked.isEmpty());
        QVERIFY(!m_flow->result().written);
        QVERIFY(message().contains(u"nothing written"_s));
        // Another copy from the same source
        FakeClassic second = card("01020304");
        QVERIFY(write(second));
        QCOMPARE(second.memory.mid(16), original.mid(16));
    }

    // One write reported as failed, stored or not
    void writeFailsOnce_data()
    {
        QTest::addColumn<bool>("bambu");
        QTest::newRow("OpenSpool with password") << false;
        QTest::newRow("Bambu Lab with its UID") << true;
    }
    void writeFailsOnce()
    {
        QFETCH(bool, bambu);
        FakeClassic from = card("11223344");
        if (bambu)
            writeBambu(from);
        else
            writeOpenSpool(from, mfc::Protection::Password);
        savePassword(from.uid);
        QVERIFY2(read(from), qPrintable(message()));
        for (const int block : {1, 3, 4, 7, 39, 63}) {
            for (const bool stored : {false, true}) {
                FakeClassic to = card("A1B2C3D4");
                to.block0Writable = bambu;
                to.failBlock = block;
                to.failTimes = 1;
                to.failStores = stored;
                QVERIFY2(write(to), qPrintable(u"block %1, stored %2: %3"_s.arg(block).arg(stored).arg(message())));
                QCOMPARE(to.failTimes, 0);
                QCOMPARE(to.memory.mid(16), from.memory.mid(16));
            }
        }
        // Refused twice: a failure
        FakeClassic to = card("A1B2C3D4");
        to.block0Writable = bambu;
        to.failBlock = 7;
        to.failTimes = 2;
        QVERIFY(!write(to));
        QCOMPARE(code(), u"write_failed"_s);
        QCOMPARE(to.failTimes, 0);
    }

    // The target holds data, its key A stays
    void writeFailsOnWritten_data()
    {
        QTest::addColumn<int>("blocks");
        QTest::addColumn<int>("before");
        QTest::addColumn<int>("block"); // trailer that fails
        for (const auto &[blocks, block] : {std::pair(64, 7), {64, 63}, {256, 7}, {256, 143}, {256, 255}}) {
            QTest::addRow("%d blocks, block %d: blank", blocks, block) << blocks << 0 << block;
            QTest::addRow("%d blocks, block %d: other password", blocks, block) << blocks << 1 << block;
            QTest::addRow("%d blocks, block %d: other access bits", blocks, block) << blocks << 2 << block;
        }
    }
    void writeFailsOnWritten()
    {
        QFETCH(int, blocks);
        QFETCH(int, before);
        QFETCH(int, block);
        const QByteArray other = h("0A0B0C0D0E0F");
        FakeClassic from = card("11223344", blocks), start = card("A1B2C3D4", blocks);
        writeOpenSpool(from, mfc::Protection::Password);
        savePassword(from.uid);
        if (before != 0) {
            writeOpenSpool(start, mfc::Protection::Password);
            savePassword(start.uid, u"Other"_s, other);
        }
        for (int s = 0; before != 0 && s < mfc::sectorCount(blocks); ++s) {
            const quint8 gpb = quint8(from.block(mfc::trailerBlock(s)).at(9));
            start.setTrailer(s, from.keyA(s), before == 1 ? from.access(s) : h("FF0780"), gpb, other);
        }
        QVERIFY2(read(from), qPrintable(message()));
        const int sector = mfc::sectorOf(block);
        enum Fault { Refused, Stored, StoredSecond, RefusedTwice };
        for (const Fault fault : {Refused, Stored, StoredSecond, RefusedTwice}) {
            for (const bool deaf : {false, true}) {
                FakeClassic to = start;
                to.failBlock = block;
                to.failTimes = fault == Refused || fault == Stored ? 1 : 2;
                to.failStores = fault == Stored;
                to.failStoresLast = fault == StoredSecond;
                to.failDeafens = deaf;
                const bool ok = write(to);
                const QString where = u"fault %1, login %2: %3"_s.arg(fault).arg(deaf).arg(message());
                QVERIFY2(to.failTimes == 0, qPrintable(where));
                QVERIFY2(ok == (fault != RefusedTwice), qPrintable(where));
                if (ok) {
                    QCOMPARE(to.memory.mid(16), from.memory.mid(16));
                    continue;
                }
                QCOMPARE(code(), u"write_failed"_s);
                QCOMPARE(to.keyB(sector), start.keyB(sector));
                QCOMPARE(to.access(sector), start.access(sector));
                // The next run finishes it
                QVERIFY2(write(to), qPrintable(message()));
                QCOMPARE(to.memory.mid(16), from.memory.mid(16));
            }
        }
        // Only the login fails
        FakeClassic to = start;
        to.deafWrite = sector;
        QVERIFY2(write(to), qPrintable(message()));
        QCOMPARE(to.deafWrite, -1);
        QCOMPARE(to.memory.mid(16), from.memory.mid(16));
    }

    // Keys of another UID would lock everyone out
    void bambuNeedsItsUid()
    {
        FakeClassic from = card("11223344"), to = card("A1B2C3D4");
        writeBambu(from);
        QVERIFY2(read(from), qPrintable(message()));
        QVERIFY(!write(to));
        QVERIFY2(message().contains(u"needs a tag that takes its UID"_s), qPrintable(message()));
        QVERIFY(m_writes.isEmpty() && m_asker.asked.isEmpty());
        QCOMPARE(to.memory, card("A1B2C3D4").memory);
        // With the same UID the content may follow
        FakeClassic same = card("11223344");
        QVERIFY2(write(same), qPrintable(message()));
        QCOMPARE(same.memory, from.memory);
    }

    void source_data()
    {
        QTest::addColumn<int>("kind");
        QTest::addColumn<QString>("blocker");
        QTest::newRow("unknown key A") << 0 << u"Sector 5: no known key fits."_s;
        QTest::newRow("data readable with key B only") << 1 << u"Sector 5: key A does not read the data."_s;
        QTest::newRow("data never readable") << 2 << u"Sector 5: key A does not read the data."_s;
        QTest::newRow("two sectors") << 3 << u"Sectors 5–6: no known key fits."_s;
    }
    void source()
    {
        QFETCH(int, kind);
        QFETCH(QString, blocker);
        FakeClassic from = card("11223344"), to = card("A1B2C3D4");
        const QByteArray ff = mfc::transportKey();
        if (kind == 0 || kind == 3)
            from.setTrailer(5, h("010203040506"), h("FF0780"), 0x69, ff);
        if (kind == 3)
            from.setTrailer(6, h("010203040506"), h("FF0780"), 0x69, ff);
        if (kind == 1)
            from.setTrailer(5, ff, mfc::accessBytes({3, 3, 3, 3}), 0x69, ff);
        if (kind == 2)
            from.setTrailer(5, ff, mfc::accessBytes({7, 7, 7, 3}), 0x69, ff);
        QVERIFY(!read(from));
        QCOMPARE(code(), u"not_possible"_s);
        QVERIFY2(message().contains(blocker), qPrintable(message()));
        // No copy of a part
        QVERIFY(!write(to));
        QCOMPARE(code(), u"no_data"_s);
        QVERIFY(m_writes.isEmpty());
        QCOMPARE(to.memory, card("A1B2C3D4").memory);
    }

    void unknownKeyB()
    {
        FakeClassic from = card("C0FFEE01"), to = card("A1B2C3D4");
        writeBambu(from, false);
        QVERIFY(read(from));
        QCOMPARE(m_flow->source().notes.size(), size_t(1));
        QVERIFY2(message().contains(u"Sectors 0–15: key B is not known"_s), qPrintable(message()));
        to.block0Writable = true;
        QVERIFY2(write(to), qPrintable(message()));
        QVERIFY(question().contains(u"key B is not known"_s));
        for (int b = 0; b < 64; ++b)
            QCOMPARE(to.block(b), mfc::isTrailer(b) ? from.block(b).left(10) + QByteArray(6, '\0') : from.block(b));
    }

    // Locks never come along
    void lockedSource()
    {
        FakeClassic from = card("11223344"), to = card("A1B2C3D4"), open = card("A1B2C3D4");
        writeOpenSpool(from, mfc::Protection::Lock);
        writeOpenSpool(open, mfc::Protection::None);
        QVERIFY(read(from));
        QVERIFY2(message().contains(u"Sectors 0–15: locked for good"_s), qPrintable(message()));
        QVERIFY2(write(to), qPrintable(message()));
        QCOMPARE(to.memory.toHex(), open.memory.toHex());
        // Key B readable: key A writes again
        from = card("11223344");
        to = card("A1B2C3D4");
        from.setTrailer(3, mfc::transportKey(), mfc::accessBytes({2, 1, 0, 2}), 0x69, h("C1C2C3C4C5C6"));
        QVERIFY(read(from));
        QVERIFY2(write(to), qPrintable(message()));
        QCOMPARE(to.block(15), mfc::trailer(mfc::transportKey(), h("FF0780"), 0x69, h("C1C2C3C4C5C6")));
        // Value block and write-once, key B secret
        from.setTrailer(3, mfc::transportKey(), mfc::accessBytes({1, 2, 0, 6}), 0x69, mfc::transportKey());
        QVERIFY(read(from));
        QVERIFY2(write(to), qPrintable(message()));
        QCOMPARE(to.access(3), mfc::accessBytes({6, 4, 0, 3}));
    }

    void withUid_data()
    {
        QTest::addColumn<QString>("magic");
        QTest::addColumn<int>("method");
        QTest::addColumn<QString>("id");
        QTest::newRow("Gen 2") << u"gen2"_s << int(Method::Cuid) << u"tag-clone"_s;
        QTest::newRow("FUID") << u"fuid"_s << int(Method::Fuid) << u"magic-fuid"_s;
        QTest::newRow("Gen 1a") << u"gen1a"_s << int(Method::Gen1) << u"tag-clone"_s;
        QTest::newRow("UFUID") << u"uscuid"_s << int(Method::Gen1) << u"tag-clone"_s;
        QTest::newRow("Gen 4 GTU") << u"gen4gtu"_s << int(Method::Gen4Gtu) << u"tag-clone"_s;
    }
    void withUid()
    {
        QFETCH(QString, magic);
        QFETCH(int, method);
        QFETCH(QString, id);
        FakeClassic from = card("C0FFEE01"), to = card("A1B2C3D4");
        writeBambu(from);
        to.block0Writable = magic == u"gen2"_s || magic == u"fuid"_s;
        to.gen1a = magic == u"gen1a"_s || magic == u"uscuid"_s;
        to.gen4 = magic == u"gen4gtu"_s;
        if (magic == u"fuid"_s || magic == u"uscuid"_s)
            to.extraMagic << magic;
        QVERIFY(read(from));
        // No: nothing written
        m_asker.yes = false;
        const QByteArray before = to.memory;
        QVERIFY(!write(to));
        QCOMPARE(code(), u"declined"_s);
        QVERIFY(m_writes.isEmpty());
        QCOMPARE(to.memory, before);
        QCOMPARE(m_asker.asked.last().id, id);
        QVERIFY(question().contains(u"gets UID C0FFEE01"_s));
        QCOMPARE(question().contains(u"AMS"_s), magic == u"gen2"_s);
        m_asker.yes = true;
        QVERIFY2(write(to), qPrintable(message()));
        QCOMPARE(int(m_flow->result().method), method);
        QCOMPARE(to.memory.toHex(), from.memory.toHex());
        QCOMPARE(to.uid, u"C0FFEE01"_s);
        QVERIFY(m_flow->result().sameUid && m_flow->result().verified);
        QCOMPARE(m_flow->result().target.uid, u"A1B2C3D4"_s);
        // Only a UFUID tag can be sealed
        QCOMPARE(message().contains(u"not sealed"_s), magic == u"uscuid"_s);
        // The copy itself is complete now
        QVERIFY(write(to));
        QVERIFY(m_writes.isEmpty());
    }

    // A covered second tag answers the backdoor
    void neighbourGen1()
    {
        FakeClassic from = card("C0FFEE01"), to = card("A1B2C3D4"), below = card("11223344");
        writeBambu(from);
        to.gen1a = below.gen1a = true;
        const QByteArray before = below.memory;
        QVERIFY(read(from));
        m_tag = [&](const QJsonObject &cmd) {
            return cmd.value(u"cmd"_s).toString() == u"raw"_s ? below.handle(cmd) : to.handle(cmd);
        };
        QVERIFY(!run(&TagCloneFlow::writeClone));
        QCOMPARE(code(), u"tag_mismatch"_s);
        QVERIFY(!m_flow->result().written);
        QCOMPARE(below.memory, before);
    }

    // NFC-V blocks: resetting an NTAG does not help
    void blockOntoNtag()
    {
        connectReader(QByteArray(FakeReaderV::identity()).replace("{\"device\"", "{\"status\":\"ready\",\"device\""));
        FakeNtag ntag(u"NTAG215"_s);
        const QByteArray before = ntag.data;
        Type5Write flow(m_conn.get(), &m_asker);
        QList<Hint> hints;
        QSignalSpy done(&flow, &Type5Write::finished);
        connect(&flow, &Type5Write::hint, this, [&](const Hint &hint) { hints << hint; });
        place(ntag);
        QVERIFY(flow.start(7, QByteArray::fromHex("CAFE0001")));
        serve();
        QCOMPARE(done.size(), 1);
        QVERIFY(!done.at(0).at(0).toBool());
        QCOMPARE(ntag.data, before);
        QCOMPARE(hints.size(), 1);
        QCOMPARE(hints.first().kind, Hint::Kind::Analyse);
    }

    // Content only where the UID cannot follow
    void uidStays_data()
    {
        QTest::addColumn<int>("why");
        QTest::newRow("source with 7-byte UID") << 0;
        QTest::newRow("block 0 of another type") << 1;
        QTest::newRow("reader without magic check") << 2;
        QTest::newRow("Gen 3") << 3;
        QTest::newRow("Gen 1b") << 4;
        // As for a Bambu Lab clone: not written
        QTest::newRow("Gen 3, block 0 writable") << 5;
        QTest::newRow("GDM, block 0 writable") << 6;
    }
    void uidStays()
    {
        QFETCH(int, why);
        FakeClassic from = card("11223344"), to = card("A1B2C3D4");
        writeOpenSpool(from, mfc::Protection::None);
        if (why == 0)
            from.uid = u"04112233445566"_s;
        if (why == 1)
            from.memory[5] = '\0';
        to.block0Writable = why < 2 || why > 4;
        if (why == 2) {
            to.gen4 = true;
            to.probesMagic = false;
        }
        if (why > 2)
            to.extraMagic << (why == 3 || why == 5 ? u"gen3"_s : why == 6 ? u"gdm"_s : u"gen1b"_s);
        // Used: only the analysis sees writable block 0
        if (why > 4)
            writeOpenSpool(to, mfc::Protection::None, u"PETG"_s);
        QVERIFY2(read(from), qPrintable(message()));
        QVERIFY2(write(to), qPrintable(message()));
        QCOMPARE(m_flow->result().method, Method::Memory);
        QVERIFY(!m_flow->result().sameUid);
        QCOMPARE(to.block(0), card("A1B2C3D4").block(0));
        QCOMPARE(to.memory.mid(16), from.memory.mid(16));
    }

    // Written tags: overwritten with the fitting key
    void usedTarget()
    {
        FakeClassic from = card("11223344"), to = card("A1B2C3D4");
        writeOpenSpool(from, mfc::Protection::None, u"PETG"_s);
        writeOpenSpool(to, mfc::Protection::None);
        QVERIFY(read(from));
        QVERIFY2(write(to), qPrintable(message()));
        QVERIFY2(question().contains(u"not empty (content: OpenSpool"_s), qPrintable(question()));
        QCOMPARE(to.memory.mid(16), from.memory.mid(16));
        // Same trailers: only data blocks that differ
        QCOMPARE(m_writes.size(), 3);
        for (const QJsonObject &w : std::as_const(m_writes))
            QCOMPARE(w.value(u"data"_s).toString().size(), 3 * 32);
        // Onto a blank one all trailers differ
        FakeClassic blank = card("01020304");
        QVERIFY(write(blank));
        QCOMPARE(m_writes.size(), 16);
        // Blank onto written: back through key B
        FakeClassic empty = card("05060708");
        QVERIFY(read(empty));
        QVERIFY2(write(to), qPrintable(message()));
        QCOMPARE(to.memory.mid(16), empty.memory.mid(16));
        QVERIFY(m_writes.first().value(u"keyb"_s).toBool());
    }

    void refusedTarget_data()
    {
        QTest::addColumn<int>("kind");
        QTest::addColumn<QString>("reason");
        QTest::addColumn<bool>("reset");
        QTest::newRow("secret key B") << 0 << u"Sectors 0–15: the key for changing the protection is not known"_s << false;
        QTest::newRow("locked for good") << 1 << u"Sectors 0–15: locked for good."_s << false;
        QTest::newRow("Bambu content") << 2 << u"Sectors 0–15: the access bits do not allow writing."_s << true;
        QTest::newRow("unknown key A") << 3 << u"Sector 7: no known key fits."_s << false;
        QTest::newRow("4K tag") << 4 << u"needs the same kind of tag, not a MIFARE Classic 4K"_s << false;
        QTest::newRow("NTAG") << 5 << u"needs the same kind of tag, not a NTAG215"_s << false;
        QTest::newRow("too much for the NTAG") << 8 << u"The content does not fit on the NTAG213"_s << false;
        QTest::newRow("other SAK") << 6 << u"needs the same kind of tag"_s << true;
        QTest::newRow("other SAK for good") << 7 << u"needs the same kind of tag"_s << false;
        QTest::newRow("4K onto another SAK") << 9 << u"needs the same kind of tag"_s << false;
    }
    void refusedTarget()
    {
        QFETCH(int, kind);
        QFETCH(QString, reason);
        QFETCH(bool, reset);
        FakeClassic from = card("11223344", kind == 9 ? 256 : 64), to = card("A1B2C3D4", kind == 4 ? 256 : 64);
        FakeNtag ntag(kind == 8 ? u"NTAG213"_s : u"NTAG215"_s), large(u"NTAG215"_s);
        large.data = QByteArray::fromHex("03C8") + QByteArray(200, 'x') + QByteArray(302, '\0');
        from.memory.replace(16, 48, QByteArray(32, 'x') + from.block(3));
        for (int s = 1; s < 16; ++s)
            from.memory.replace(s * 64, 16, QByteArray(16, char(s)));
        if (kind < 2)
            writeOpenSpool(to, kind ? mfc::Protection::Lock : mfc::Protection::Password);
        if (kind == 2)
            writeBambu(to);
        if (kind == 3)
            to.setTrailer(7, h("010203040506"), h("FF0780"), 0x69, mfc::transportKey());
        if (kind == 6 || kind == 7 || kind == 9) {
            to.block0Writable = kind != 7;
            to.sakFromBlock0 = true;
            to.memory[5] = '\0';
            to.memory[6] = 0x44;
        }
        const QByteArray before = to.memory;
        const QByteArray ntagBefore = ntag.data;
        QVERIFY(kind == 8 ? read(large) : read(from));
        QVERIFY(!(kind == 5 || kind == 8 ? write(ntag) : write(to)));
        QCOMPARE(code(), u"refused"_s);
        QVERIFY2(message().contains(reason), qPrintable(message()));
        QVERIFY(m_writes.isEmpty());
        QVERIFY(m_asker.asked.isEmpty());
        QCOMPARE(to.memory, before);
        QCOMPARE(ntag.data, ntagBefore);
        QCOMPARE(m_hints.size(), 1);
        QCOMPARE(m_hints.first().kind, reset ? Hint::Kind::Reset : Hint::Kind::Analyse);
        // Backdoor writes need no key
        if (kind < 4) {
            to.gen4 = true;
            QVERIFY2(write(to), qPrintable(message()));
            QCOMPARE(to.memory, from.memory);
        }
    }

    // One sector: blocks written and the key
    void sectorPlans_data()
    {
        QTest::addColumn<QByteArray>("want"); // trailer of the source
        QTest::addColumn<QByteArray>("have"); // trailer of the target
        QTest::addColumn<bool>("sameData");
        QTest::addColumn<int>("sector");
        QTest::addColumn<QString>("expected"); // block+count and key, or the reason
        const QByteArray ff = mfc::transportKey(), ndef = mfc::ndefKeyA(), zero(6, '\0');
        const auto t = [](const QByteArray &a, const mfc::Conditions &c, const QByteArray &b, quint8 gpb = 0x69) {
            return mfc::trailer(a, mfc::accessBytes(c), gpb, b);
        };
        const QByteArray plain = t(ff, {0, 0, 0, 1}, ff);
        const QString no = u"the access bits do not allow writing."_s;
        QTest::newRow("data only") << plain << plain << false << 2 << u"8+3 A"_s;
        QTest::newRow("key A only") << plain << t(ndef, {0, 0, 0, 1}, ff) << true << 2 << u"11+1 A"_s;
        QTest::newRow("access bits only") << plain << t(ff, {0, 0, 0, 3}, ff) << true << 2 << u"11+1 B"_s;
        QTest::newRow("GPB only") << plain << t(ff, {0, 0, 0, 1}, ff, 0x40) << true << 2 << u"11+1 A"_s;
        QTest::newRow("key B only") << plain << t(ff, {0, 0, 0, 1}, zero) << true << 2 << u"11+1 A"_s;
        QTest::newRow("data and trailer, key B") << plain << t(ff, {4, 3, 6, 3}, ff) << false << 2 << u"8+4 B"_s;
        QTest::newRow("same trailer, keys fixed") << t(ff, {0, 0, 0, 5}, ff) << t(ff, {0, 0, 0, 5}, ff) << false << 2
                                                  << u"8+3 A"_s;
        QTest::newRow("read-only data that fits") << t(ff, {0, 0, 0, 3}, ff) << t(ff, {2, 2, 2, 3}, ff) << true << 2
                                                  << u"11+1 B"_s;
        QTest::newRow("read-only data that differs") << plain << t(ff, {0, 2, 0, 3}, ff) << false << 2 << no;
        QTest::newRow("value block without increment") << plain << t(ff, {0, 0, 1, 3}, ff) << false << 2 << no;
        QTest::newRow("only the access bits writable") << plain << t(ff, {0, 0, 0, 5}, ff) << true << 2 << no;
        QTest::newRow("key B readable, so useless") << plain << t(ff, {4, 0, 0, 1}, ff) << false << 2 << no;
        QTest::newRow("key B readable, same trailer") << t(ff, {4, 0, 0, 1}, ff) << t(ff, {4, 0, 0, 1}, ff) << false
                                                      << 2 << no;
        QTest::newRow("only the keys writable") << plain << t(ff, {0, 0, 0, 4}, ff) << true << 2
                                                << u"locked for good."_s;
        QTest::newRow("block 0 does not count") << plain << t(ff, {2, 0, 0, 1}, ff) << false << 0 << u"1+3 A"_s;
    }
    void sectorPlans()
    {
        QFETCH(QByteArray, want);
        QFETCH(QByteArray, have);
        QFETCH(bool, sameData);
        QFETCH(int, sector);
        QFETCH(QString, expected);
        FakeClassic from = card("11223344"), to = card("A1B2C3D4");
        const int last = sector * 4 + 3;
        from.memory.replace(last * 16, 16, want);
        to.memory.replace(last * 16, 16, have);
        const QByteArray data(16, 'd');
        for (int b = qMax(1, sector * 4); b < last; ++b) {
            from.memory.replace(b * 16, 16, data);
            if (sameData)
                to.memory.replace(b * 16, 16, data);
        }
        from.memory.replace(12 * 4 * 16, 16, data); // another sector that could be written
        QVERIFY2(read(from), qPrintable(message()));
        TagAnalyzer analyzer(m_conn.get(), nullptr);
        QString error;
        place(to);
        QVERIFY(analyzer.start(&error));
        serve();
        const osc::tagclone::Plan plan =
            osc::tagclone::plan(m_flow->source(), taganalysis::toCore(analyzer.report()));
        if (!expected.contains(u'+')) {
            QVERIFY(!plan.isDone());
            QVERIFY(plan.steps.empty());
            QCOMPARE(corebridge::toQStringList(plan.blockers), QStringList{u"Sector %1: %2"_s.arg(QString::number(sector), expected)});
            QVERIFY(!write(to));
            QVERIFY(m_writes.isEmpty());
            return;
        }
        QCOMPARE(int(plan.steps.size()), 2);
        const QJsonObject cmd = corebridge::toQJsonObject(plan.steps.at(size_t(sector ? 0 : 1)).command);
        const QString got = u"%1+%2 %3"_s.arg(QString::number(cmd.value(u"block"_s).toInt()),
                                             QString::number(cmd.value(u"data"_s).toString().size() / 32),
                                             cmd.value(u"keyb"_s).toBool() ? u"B"_s : u"A"_s);
        QCOMPARE(got, expected);
        QVERIFY2(write(to), qPrintable(message()));
        QCOMPARE(to.memory.mid(16), from.memory.mid(16));
    }

    // Gen 2 without transport key in sector 0
    void usedGen2()
    {
        FakeClassic from = card("11223344"), to = card("A1B2C3D4");
        writeOpenSpool(from, mfc::Protection::None, u"PETG"_s);
        writeOpenSpool(to, mfc::Protection::None);
        to.block0Writable = true;
        QVERIFY(read(from));
        QVERIFY2(write(to), qPrintable(message()));
        QCOMPARE(m_flow->result().method, Method::Cuid);
        QVERIFY(!question().contains(u"AMS"_s)); // Bambu content only
        QCOMPARE(to.memory, from.memory);
    }

    // Block 0 behind the access bits
    void block0Bits_data()
    {
        QTest::addColumn<QByteArray>("bits");
        QTest::addColumn<bool>("obeys");
        QTest::addColumn<bool>("written");
        QTest::addColumn<bool>("probed");
        QTest::addColumn<bool>("fuid");
        QTest::newRow("read-only, obeyed") << mfc::accessBytes({2, 0, 0, 1}) << true << false << true << false;
        QTest::newRow("read-only, ignored") << mfc::accessBytes({2, 0, 0, 1}) << false << true << true << false;
        QTest::newRow("FUID, read-only, obeyed") << mfc::accessBytes({2, 0, 0, 1}) << true << false << true << true;
        QTest::newRow("FUID, read-only, ignored") << mfc::accessBytes({2, 0, 0, 1}) << false << true << true << true;
        QTest::newRow("key B writes") << mfc::accessBytes({4, 0, 0, 3}) << true << true << true << false;
        QTest::newRow("key B readable") << mfc::accessBytes({4, 0, 0, 1}) << true << false << true << false;
        QTest::newRow("open") << mfc::accessBytes({0, 0, 0, 1}) << true << true << true << false;
        QTest::newRow("read-only, probe lost") << mfc::accessBytes({2, 0, 0, 1}) << false << false << false << false;
        QTest::newRow("open, probe lost") << mfc::accessBytes({0, 0, 0, 1}) << true << true << false << false;
    }
    void block0Bits()
    {
        QFETCH(QByteArray, bits);
        QFETCH(bool, obeys);
        QFETCH(bool, written);
        QFETCH(bool, probed);
        QFETCH(bool, fuid);
        FakeClassic from = card("11223344"), to = card("A1B2C3D4");
        from.memory.replace(16, 16, QByteArray(16, 'd'));
        to.block0Writable = true;
        to.block0Obeys = obeys;
        to.probeLost = !probed;
        if (fuid)
            to.extraMagic << u"fuid"_s;
        to.setTrailer(0, mfc::transportKey(), bits, 0x69, mfc::transportKey());
        const QByteArray before = to.memory;
        QVERIFY(read(from));
        QCOMPARE(write(to), written);
        if (!written) {
            // Refused before the other sectors are written
            QCOMPARE(code(), u"refused"_s);
            QVERIFY(m_writes.isEmpty());
            QVERIFY(m_asker.asked.isEmpty());
            QCOMPARE(to.memory, before);
            if (!probed) {
                // Unknown is not "the bits": place it again
                QVERIFY2(message().contains(u"could not check whether the UID of this tag can be changed"_s),
                         qPrintable(message()));
                QVERIFY2(!message().contains(u"access bits"_s), qPrintable(message()));
                for (const Hint &hint : std::as_const(m_hints))
                    QVERIFY(hint.kind != Hint::Kind::Reset); // a reset tells no more
                return;
            }
            QVERIFY2(message().contains(u"Sector 0: the access bits do not allow writing."_s), qPrintable(message()));
            QCOMPARE(m_hints.size(), 1);
            QCOMPARE(m_hints.first().kind, Hint::Kind::Reset);
            return;
        }
        QCOMPARE(m_flow->result().method, fuid ? Method::Fuid : Method::Cuid);
        QCOMPARE(to.uid, u"11223344"_s);
        QCOMPARE(to.memory, from.memory);
    }

    // The tag leaves right after the UID step
    void stoppedAfterUid_data()
    {
        QTest::addColumn<bool>("fuid");
        QTest::newRow("Gen 2") << false;
        QTest::newRow("FUID") << true;
    }
    void stoppedAfterUid()
    {
        QFETCH(bool, fuid);
        FakeClassic from = card("C0FFEE01"), to = card("A1B2C3D4");
        writeBambu(from);
        to.block0Writable = true;
        if (fuid)
            to.extraMagic << u"fuid"_s;
        QVERIFY(read(from));
        m_after = [&](const QJsonObject &cmd) {
            if (cmd.value(u"cmd"_s).toString() != u"mfcwrite"_s || cmd.value(u"block"_s).toInt() != 0)
                return;
            to.sectorsLeft = 0;
            if (fuid) { // takes block 0 only once
                to.block0Writable = false;
                to.extraMagic.clear();
            }
        };
        QVERIFY(!write(to));
        QCOMPARE(code(), u"write_failed"_s);
        QVERIFY(m_flow->result().written);
        QCOMPARE(m_flow->result().method, fuid ? Method::Fuid : Method::Cuid);
        QCOMPARE(to.uid, u"C0FFEE01"_s);
        QCOMPARE(to.memory.left(16), from.memory.left(16));
        QCOMPARE(to.memory.mid(16, 48), card("A1B2C3D4").memory.mid(16, 48));
        QCOMPARE(to.memory.mid(64), from.memory.mid(64));
        // Again: only the rest of sector 0
        m_after = {};
        to.sectorsLeft = -1;
        QVERIFY2(write(to), qPrintable(message()));
        QCOMPARE(m_writes.size(), 1);
        QCOMPARE(m_writes.first().value(u"block"_s).toInt(), 1);
        QCOMPARE(m_flow->result().method, fuid ? Method::Memory : Method::Cuid);
        QCOMPARE(to.memory, from.memory);
        QVERIFY(m_flow->result().sameUid && m_flow->result().verified);
    }

    // Block 0 opens only by new access bits
    void uidWritableAfterwards()
    {
        FakeClassic from = card("11223344"), to = card("A1B2C3D4");
        writeOpenSpool(from, mfc::Protection::None);
        QVERIFY(read(from));
        m_after = [&](const QJsonObject &cmd) {
            to.block0Writable = to.block0Writable || cmd.value(u"cmd"_s).toString() == u"mfcwrite"_s;
        };
        QVERIFY2(write(to), qPrintable(message()));
        QVERIFY(question().contains(u"keeps its UID A1B2C3D4"_s));
        QCOMPARE(m_flow->result().method, Method::Memory);
        QVERIFY(!m_flow->result().sameUid);
        QCOMPARE(to.uid, u"A1B2C3D4"_s);
        // Asked for anew, the UID follows
        QVERIFY2(write(to), qPrintable(message()));
        QVERIFY(question().contains(u"gets UID 11223344"_s));
        QCOMPARE(to.memory, from.memory);
    }

    // A stopped clone writes like a blank tag
    void stoppedCloneStaysUsable()
    {
        FakeClassic from = card("11223344"), to = card("A1B2C3D4");
        writeOpenSpool(from, mfc::Protection::None);
        QVERIFY(read(from));
        m_asker.before = [&] { to.sectorsLeft = 6; };
        QVERIFY(!write(to));
        m_asker.before = {};
        to.sectorsLeft = -1;
        OpenSpoolWrite flow(m_conn.get(), m_store.get(), &m_asker);
        OpenSpoolWrite::Request request;
        request.data = openSpoolData(u"PETG"_s);
        request.protection = TagProtection::None;
        bool ok = false;
        connect(&flow, &OpenSpoolWrite::finished, this, [&](bool o) { ok = o; });
        QVERIFY(flow.start(request));
        serve();
        QVERIFY2(ok, qPrintable(flow.result().message));
        FakeClassic want = card("A1B2C3D4");
        writeOpenSpool(want, mfc::Protection::None, u"PETG"_s);
        QCOMPARE(to.memory, want.memory);
    }

    // Reading, writing and protecting share one bar
    void openSpoolBar()
    {
        FakeNtag tag(u"NTAG215"_s);
        place(tag);
        OpenSpoolWrite flow(m_conn.get(), m_store.get(), &m_asker);
        BarCheck bar(m_conn->processes());
        OpenSpoolWrite::Request request;
        request.data = openSpoolData(u"PLA"_s);
        request.protection = TagProtection::None;
        QVERIFY(flow.start(request));
        serve();
        QVERIFY2(flow.result().code.isEmpty(), qPrintable(flow.result().message));
        QCOMPARE(bar.last, u"Write OpenSpool tag"_s);
        QVERIFY(bar.steps.size() >= 4);
        QCOMPARE(bar.steps.first(), 0);
        QVERIFY(bar.steps.last() >= 75);
        QVERIFY(!m_conn->processes()->isActive());
    }

    // Another tag with the same content proves nothing
    void swappedBeforeComparing()
    {
        FakeClassic from = card("11223344"), to = card("A1B2C3D4"), twin = card("01020304");
        writeOpenSpool(from, mfc::Protection::None);
        twin.memory.replace(16, 63 * 16, from.memory.mid(16));
        QVERIFY(read(from));
        m_after = [&](const QJsonObject &cmd) {
            if (cmd.value(u"cmd"_s).toString() == u"mfcwrite"_s && cmd.value(u"block"_s).toInt() < 4)
                place(twin);
        };
        QVERIFY(!write(to));
        QCOMPARE(code(), u"verify_failed"_s);
    }

    // Keys of the last source are gone
    void keysAreForgotten()
    {
        FakeClassic from = card("11223344"), to = card("A1B2C3D4"), next = card("01020304");
        writeOpenSpool(from, mfc::Protection::Password);
        writeOpenSpool(next, mfc::Protection::Password);
        savePassword(from.uid);
        QVERIFY(read(from));
        QVERIFY(m_flow->source().notes.empty());
        QVERIFY(write(to));
        QVERIFY(read(next));
        QCOMPARE(m_flow->source().notes.size(), size_t(1));
        QVERIFY(QString::fromStdString(m_flow->source().notes.front().render()).contains(u"key B is not known"_s));
    }

    // Tag gone after every sector, then repeated
    void stoppedCopy_data()
    {
        QTest::addColumn<bool>("magic");
        QTest::newRow("plain") << false;
        QTest::newRow("Gen 2") << true;
    }
    void stoppedCopy()
    {
        QFETCH(bool, magic);
        FakeClassic from = card("C0FFEE01");
        // A plain tag takes no Bambu content
        if (magic) {
            writeBambu(from);
        } else {
            for (int b = 1; b < 64; ++b) {
                if (b % 4 != 3)
                    from.memory.replace(b * 16, 16, QByteArray(16, char(b)));
            }
        }
        QVERIFY(read(from));
        for (int n = 0; n < 16; ++n) {
            FakeClassic to = card("A1B2C3D4");
            to.block0Writable = magic;
            to.sectorsLeft = -1;
            m_asker.before = [&] { to.sectorsLeft = n; };
            QVERIFY(!write(to));
            QCOMPARE(code(), n == 0 ? u"no_tag"_s : u"write_failed"_s);
            QCOMPARE(m_flow->result().written, n > 0);
            // Sector 0 and the UID come last
            QCOMPARE(to.uid, u"A1B2C3D4"_s);
            QCOMPARE(to.memory.left(64), card("A1B2C3D4").memory.left(64));
            QCOMPARE(to.memory.mid(64, n * 64), from.memory.mid(64, n * 64));
            to.sectorsLeft = -1;
            m_asker.before = {};
            QVERIFY2(write(to), qPrintable(message()));
            QCOMPARE(m_writes.size(), 16 - n + magic); // the rest only
            QCOMPARE(to.memory.mid(magic ? 0 : 16), from.memory.mid(magic ? 0 : 16));
            QCOMPARE(m_flow->result().sameUid, magic);
        }
    }

    void swappedAfterTheCheck()
    {
        FakeClassic from = card("11223344"), to = card("A1B2C3D4"), other = card("01020304");
        writeOpenSpool(from, mfc::Protection::None);
        for (bool gen4 : {false, true}) {
            to.gen4 = other.gen4 = gen4;
            QVERIFY(read(from));
            m_asker.before = [&] { place(other); };
            QVERIFY(!write(to));
            QCOMPARE(code(), u"tag_mismatch"_s);
            QVERIFY(!m_flow->result().written);
            QCOMPARE(to.memory, card("A1B2C3D4").memory);
            QCOMPARE(other.memory, card("01020304").memory);
            m_asker.before = {};
        }
    }

    void severalAfterTheCheck()
    {
        FakeClassic from = card("11223344"), to = card("A1B2C3D4");
        writeOpenSpool(from, mfc::Protection::None);
        QVERIFY(read(from));
        m_asker.before = [&] { to.several = true; };
        QVERIFY(!write(to));
        QCOMPARE(code(), u"several_tags"_s);
        QCOMPARE(message(), u"Several tags on the reader. Leave only one."_s);
        QVERIFY(!m_flow->result().written);
        QCOMPARE(to.memory, card("A1B2C3D4").memory);
        // The reader chip fell out
        to.several = false;
        m_asker.before = [&] { to.chipGone = true; };
        QVERIFY(!write(to));
        QCOMPARE(code(), u"no_reader"_s);
        QVERIFY2(!message().isEmpty() && !message().contains(u"changed"_s), qPrintable(message()));
        QVERIFY(!m_flow->result().written);
        QCOMPARE(to.memory, card("A1B2C3D4").memory);
    }

    // The reader went to its own screen meanwhile
    void busyAfterTheCheck()
    {
        FakeClassic from = card("11223344"), to = card("A1B2C3D4");
        writeOpenSpool(from, mfc::Protection::None);
        QVERIFY(read(from));
        const QJsonObject busy{{u"status"_s, u"error"_s}, {u"code"_s, u"busy"_s}, {u"message"_s, u"In use"_s}};
        m_asker.before = [&] { m_tag = [busy](const QJsonObject &) { return busy; }; };
        QVERIFY(!write(to));
        m_asker.before = {};
        QCOMPARE(code(), u"busy"_s);
        QCOMPARE(message(), u"The reader is in use on its own screen or by another program."_s);
        QVERIFY(!m_flow->result().written);
        QCOMPARE(to.memory, card("A1B2C3D4").memory);
        QVERIFY2(write(to), qPrintable(message()));
    }

    // Its signature is lost: asked first
    void certifiedTarget()
    {
        using osc::tiger::Signature;
        FakeNtag from(u"NTAG213"_s);
        QVERIFY(read(from));
        taganalysis::Report target;
        target.identity.uid = u"04B1C2D3E4F506"_s;
        target.content = taganalysis::Content::TigerTag;
        for (const Signature signature : {Signature::None, Signature::Invalid, Signature::Valid}) {
            target.tigerSignature = signature;
            const Question q = tagclone::question(m_flow->source(), {}, target);
            const bool certified = signature == Signature::Valid;
            QCOMPARE(q.id, certified ? u"tigertag-signed"_s : u"tag-clone"_s);
            QCOMPARE(q.checkText.isEmpty(), !certified);
            QCOMPARE(q.text.contains(u"Writing deletes its signature, and it cannot be restored."_s), certified);
            QVERIFY(q.text.contains(u"onto tag 04B1C2D3E4F506"_s) && q.text.contains(u"it is overwritten"_s));
        }
        // Back onto its own tag: the signature stays
        osc::tagclone::Source own = m_flow->source();
        own.data = osc::Bytes(36 * 4, 'x');
        target.ntag.data = corebridge::toQByteArray(own.data);
        const std::vector<std::pair<int, bool>> changes{{0, true}, {7, true}, {8, false}, {79, false}, {80, true}, {143, true}};
        for (const auto &[at, lost] : changes) {
            target.ntag.data = corebridge::toQByteArray(own.data);
            target.ntag.data[at] = 'y';
            QCOMPARE(tagclone::question(own, {}, target).id, lost ? u"tigertag-signed"_s : u"tag-clone"_s);
        }
    }

    void damagedCopy()
    {
        FakeClassic from = card("11223344"), to = card("A1B2C3D4");
        writeOpenSpool(from, mfc::Protection::None);
        QVERIFY(read(from));
        bool armed = true;
        m_after = [&](const QJsonObject &cmd) {
            if (armed && cmd.value(u"cmd"_s).toString() == u"mfcwrite"_s && cmd.value(u"block"_s).toInt() == 63) {
                to.memory[4 * 16 + 3] = 0x77;
                armed = false;
            }
        };
        QVERIFY(!write(to));
        QCOMPARE(code(), u"verify_failed"_s);
        QVERIFY(!m_flow->result().verified && m_flow->result().written);
        QVERIFY2(write(to), qPrintable(message()));
        QCOMPARE(m_writes.size(), 1);
        QCOMPARE(to.memory.mid(16), from.memory.mid(16));
    }

    void otherSizes()
    {
        for (int blocks : {20, 256}) {
            FakeClassic from = card("11223344", blocks), to = card("A1B2C3D4", blocks);
            for (int b = 1; b < blocks; ++b) {
                if (!mfc::isTrailer(b))
                    from.memory.replace(b * 16, 16, QByteArray(16, char(b)));
            }
            to.block0Writable = true; // magic writes are known for 1K
            QVERIFY2(read(from), qPrintable(message()));
            QVERIFY2(write(to), qPrintable(message()));
            QCOMPARE(m_flow->result().method, Method::Memory);
            QCOMPARE(to.memory.mid(16), from.memory.mid(16));
            QCOMPARE(to.uid, u"A1B2C3D4"_s);
        }
    }

    void ntagCopy_data()
    {
        QTest::addColumn<QString>("from");
        QTest::addColumn<QString>("to");
        for (const char *a : {"NTAG213", "NTAG215", "NTAG216"}) {
            for (const char *b : {"NTAG213", "NTAG215", "NTAG216"})
                QTest::addRow("%s to %s", a, b) << QString::fromLatin1(a) << QString::fromLatin1(b);
        }
    }
    void ntagCopy()
    {
        QFETCH(QString, from);
        QFETCH(QString, to);
        FakeNtag a(from), b(to);
        b.uid = u"04AABBCCDDEEFF"_s;
        const QByteArray content = h("0314") + QByteArray(20, 'n') + h("FE");
        const QByteArray lockTlv = from == u"NTAG213"_s ? h("0103A00C34") : QByteArray();
        a.data.replace(0, lockTlv.size() + content.size(), lockTlv + content);
        b.data.fill(char(0x55)); // old content
        QVERIFY2(read(a), qPrintable(message()));
        QVERIFY2(write(b), qPrintable(message()));
        const QByteArray want = from == to ? a.data : content;
        QCOMPARE(b.data.left(want.size()), want);
        QCOMPARE(b.data.mid(want.size()), QByteArray(b.data.size() - want.size(), '\0'));
        QCOMPARE(b.cc, ntag::defaultCc(to));
        QCOMPARE(b.uid, u"04AABBCCDDEEFF"_s);
        QVERIFY(question().contains(u"keeps its UID 04AABBCCDDEEFF"_s));
        QVERIFY(write(b));
        QVERIFY(m_writes.isEmpty());
    }

    void ntagLimits()
    {
        FakeNtag big(u"NTAG215"_s), small(u"NTAG213"_s);
        small.uid = u"04AABBCCDDEEFF"_s;
        big.data.replace(0, 145, QByteArray(145, 'x'));
        QVERIFY(read(big));
        QVERIFY(!write(small));
        QCOMPARE(code(), u"refused"_s);
        QVERIFY2(message().contains(u"does not fit on the NTAG213: 145 bytes needed, 144 available"_s),
                 qPrintable(message()));
        QVERIFY(m_writes.isEmpty());
        big.data[144] = '\0';
        QVERIFY(read(big));
        QVERIFY2(write(small), qPrintable(message()));
        QCOMPARE(small.data, QByteArray(144, 'x'));
        // Never formatted: gets its own container
        FakeNtag raw(u"NTAG216"_s);
        raw.uid = u"04010203040506"_s;
        raw.cc = QByteArray(4, '\0');
        QVERIFY2(write(raw), qPrintable(message()));
        // Formatting is for good: its own question
        QCOMPARE(m_asker.asked.last().id, u"ntag-cc"_s);
        QVERIFY(!m_asker.asked.last().checkText.isEmpty());
        QVERIFY2(question().contains(u"Writing formats it"_s), qPrintable(question()));
        QCOMPARE(raw.cc, h("E1106D00"));
        QCOMPARE(raw.data.left(144), QByteArray(144, 'x'));
        // Only what differs, whole pages
        raw.data[41] = 'y';
        QVERIFY2(write(raw), qPrintable(message()));
        QCOMPARE(m_writes.size(), 1);
        QCOMPARE(m_writes.first().value(u"page"_s).toInt(), 14);
        QCOMPARE(m_writes.first().value(u"data"_s).toString(), u"78787878"_s);
        // Content there, container missing
        raw.cc = QByteArray(4, '\0');
        raw.data[41] = 'y';
        QVERIFY2(write(raw), qPrintable(message()));
        QCOMPARE(raw.cc, h("E1106D00"));
        QCOMPARE(raw.data.left(145), QByteArray(144, 'x') + '\0');
        raw.data.fill('\0');
        const std::pair<const char *, QString> foreign[] = {
            {"01020300", u"not NDEF formatted (capability container 01020300)"_s},
            {"01020304", u"locked for good"_s}}; // forbids writing, too
        for (const auto &[cc, reason] : foreign) {
            raw.cc = h(cc);
            QVERIFY(!write(raw));
            QVERIFY2(message().contains(reason), qPrintable(message()));
            QVERIFY(m_writes.isEmpty());
        }
    }

    // The target container announces less, or another version
    void ntagContainer()
    {
        FakeNtag source(u"NTAG215"_s), target(u"NTAG215"_s);
        target.uid = u"04AABBCCDDEEFF"_s;
        const auto fill = [](FakeNtag *tag, const QByteArray &tlv) {
            tag->data.fill('\0');
            tag->data.replace(0, tlv.size(), tlv);
        };
        fill(&source, h("03FF0128") + QByteArray(296, 'x')); // 300 bytes
        target.cc = h("E1101200");
        QVERIFY(read(source));
        QVERIFY(!write(target));
        QCOMPARE(code(), u"refused"_s);
        QVERIFY2(message().contains(u"300 bytes needed, 144 available"_s), qPrintable(message()));
        QVERIFY(m_writes.isEmpty());
        target.cc = h("E1203E00");
        QVERIFY(!write(target));
        QVERIFY2(message().contains(u"Unsupported NDEF version"_s), qPrintable(message()));
        QVERIFY(m_writes.isEmpty());
        fill(&source, h("0362") + QByteArray(98, 'x'));
        target.cc = h("E1101200");
        QVERIFY(read(source));
        QVERIFY2(write(target), qPrintable(message()));
        QCOMPARE(target.data, source.data);
        // Full to the last byte, no terminator
        FakeNtag full(u"NTAG213"_s), blank(u"NTAG213"_s);
        blank.uid = u"04010203040506"_s;
        fill(&full, h("038E") + QByteArray(142, 'x'));
        QVERIFY(read(full));
        QVERIFY2(write(blank), qPrintable(message()));
        QCOMPARE(blank.data, full.data);
    }

    void ntagProtection()
    {
        FakeNtag a(u"NTAG215"_s), b(u"NTAG215"_s);
        b.uid = u"04AABBCCDDEEFF"_s;
        a.data.replace(0, 8, "12345678");
        a.auth0 = 2;
        a.pwd = Password.left(4);
        QVERIFY(read(a));
        QVERIFY2(message().contains(u"password protection is not copied"_s), qPrintable(message()));
        // Locked source: the clone stays writable
        a.lock = h("0F00000000");
        a.cc[3] = 0x0F;
        QVERIFY(read(a));
        QVERIFY(message().contains(u"locked for good; the clone stays writable"_s));
        QVERIFY2(write(b), qPrintable(message()));
        QCOMPARE(b.data, a.data);
        QCOMPARE(b.cc, h("E1103E00"));
        QCOMPARE(b.lock, QByteArray(5, '\0'));
        QCOMPARE(b.auth0, 0xFF);
        // Target with an unknown, then a known password
        FakeNtag c(u"NTAG215"_s);
        c.uid = u"04010203040506"_s;
        c.auth0 = 2;
        c.pwd = Password.left(4);
        QVERIFY(!write(c));
        QVERIFY2(message().contains(u"OmniSpool does not know it"_s), qPrintable(message()));
        QVERIFY(m_writes.isEmpty());
        savePassword(c.uid);
        QVERIFY2(write(c), qPrintable(message()));
        QCOMPARE(c.data, a.data);
        QCOMPARE(c.auth0, 2); // its own protection stays
        // Locked target
        c.data.fill('\0');
        c.lock = h("0F00000000");
        QVERIFY(!write(c));
        QVERIFY2(message().contains(u"The tag is locked for good."_s), qPrintable(message()));
        QVERIFY(m_writes.isEmpty());
        // Read protection without the password
        FakeNtag d(u"NTAG215"_s);
        d.auth0 = 4;
        d.access = 0x80;
        QVERIFY(!read(d));
        QVERIFY(!m_flow->source().isValid());
    }

    void nfcV_data()
    {
        QTest::addColumn<bool>("stSource");
        QTest::addColumn<bool>("stTarget");
        QTest::addColumn<bool>("fits");
        QTest::newRow("SLIX2 to SLIX2") << false << false << true;
        QTest::newRow("SLIX2 to ST25DV") << false << true << true;
        QTest::newRow("ST25DV to ST25DV") << true << true << true;
        QTest::newRow("ST25DV to SLIX2") << true << false << false;
    }
    void nfcV()
    {
        QFETCH(bool, stSource);
        QFETCH(bool, stTarget);
        QFETCH(bool, fits);
        connectReader(QByteArray(FakeReaderV::identity()).replace("{\"device\"", "{\"status\":\"ready\",\"device\""));
        auto a = stSource ? fake::st25dv() : fake::slix2();
        auto b = stTarget ? fake::st25dv(128, {0xE0, 0x02, 0x50, 1, 2, 3, 4, 5})
                          : fake::slix2({0xE0, 0x04, 0x01, 0x08, 1, 2, 3, 4});
        store(*a, h("E1402701") + QByteArray(100, 'v'));
        if (!stSource)
            a->blocks[79] = {7, 0, 0, 0}; // counters stay
        b->blocks[60] = {9, 9, 9, 9};
        if (!stTarget)
            b->blocks[79] = {3, 0, 0, 0};
        FakeReaderV ra({a}), rb({b});
        QVERIFY2(read(ra), qPrintable(message()));
        QCOMPARE(write(rb), fits);
        if (!fits) {
            QCOMPARE(code(), u"refused"_s);
            QVERIFY2(message().contains(u"needs 128 blocks of 4 bytes; this tag has 80 blocks"_s), qPrintable(message()));
            QCOMPARE(b->writes, 0);
            return;
        }
        for (size_t i = 0; i < b->blocks.size(); ++i) {
            fake::Bytes want = i < a->blocks.size() ? a->blocks[i] : fake::Bytes(4, 0);
            if (i == 79 && !stTarget)
                want = {3, 0, 0, 0};
            else if (i == 79 && !stSource)
                want = {0, 0, 0, 0};
            QCOMPARE(b->blocks[i], want);
        }
        QCOMPARE(b->writes, 26 + 1); // blocks that differ
        QCOMPARE(b->others + a->others + a->writes, 0);
        QVERIFY(write(rb));
        QCOMPARE(b->writes, 27);
    }

    void nfcVRefused()
    {
        connectReader(QByteArray(FakeReaderV::identity()).replace("{\"device\"", "{\"status\":\"ready\",\"device\""));
        auto a = fake::slix2Genuine(), b = fake::slix2({0xE0, 0x04, 0x01, 0x08, 1, 2, 3, 4});
        store(*a, QByteArray(40, 'v'));
        a->locked = {0, 1};
        FakeReaderV ra({a}), rb({b});
        QVERIFY(read(ra));
        QVERIFY(message().contains(u"Blocks are locked for good; the clone stays writable"_s));
        b->locked = {3, 4, 50};
        QVERIFY(!write(rb));
        QCOMPARE(code(), u"refused"_s);
        QVERIFY2(message().contains(u"cannot be written: 3–4. Block 3 is locked."_s), qPrintable(message()));
        QCOMPARE(b->writes, 0);
        // Password: refused, nothing sent
        b->locked.clear();
        b->pointer = 4;
        b->conditions = 0x20;
        QVERIFY(!write(rb));
        QCOMPARE(code(), u"refused"_s);
        QVERIFY2(message().contains(u"Block 4 is protected by a password."_s), qPrintable(message()));
        QCOMPARE(b->writes, 0);
        b->conditions = 0;
        b->locked = {3, 4, 50};
        // Locked, but already as wanted
        b->blocks[3] = a->blocks[3];
        b->blocks[4] = a->blocks[4];
        QVERIFY2(write(rb), qPrintable(message()));
        QCOMPARE(b->blocks[9], a->blocks[9]);
        // Neither of them MIFARE Classic
        FakeNtag other(u"NTAG215"_s);
        QVERIFY(!write(other));
        QVERIFY2(message().contains(u"A clone of a ICODE SLIX2 needs the same kind of tag, not a NTAG215"_s),
                 qPrintable(message()));
        // Protected source
        a->readProtected = {5};
        QVERIFY(!read(ra));
        QCOMPARE(code(), u"not_possible"_s);
        QVERIFY2(message().contains(u"Blocks not readable (password protection): 5."_s), qPrintable(message()));
        // Other block size
        auto c = std::make_shared<fake::TagV>(fake::Bytes{0xE0, 0x04, 0x01, 0x08, 9, 9, 9, 9},
                                              fake::TagV::Kind::Slix2, 80, 8);
        a->readProtected.clear();
        FakeReaderV rc({c});
        QVERIFY(read(ra));
        QVERIFY(!write(rc));
        QVERIFY2(message().contains(u"this tag has 80 blocks of 8 bytes"_s), qPrintable(message()));
        QCOMPARE(c->writes, 0);
    }

    // Taken away at every request, then repeated
    void nfcVStopped()
    {
        connectReader(QByteArray(FakeReaderV::identity()).replace("{\"device\"", "{\"status\":\"ready\",\"device\""));
        auto a = fake::slix2();
        store(*a, QByteArray(20, 'v'));
        FakeReaderV ra({a});
        QVERIFY(read(ra));
        for (int n = 0; n < 12; ++n) {
            auto b = fake::slix2({0xE0, 0x04, 0x01, 0x08, 1, 2, 3, 4});
            FakeReaderV rb({b});
            m_asker.before = [&] {
                b->removeAt = b->requests + n;
                b->removeAfterAction = true;
            };
            QVERIFY(!write(rb));
            QVERIFY2(code() == u"write_failed"_s || code() == u"verify_failed"_s || code() == u"no_tag"_s,
                     qPrintable(code()));
            QVERIFY(!m_flow->result().verified);
            m_asker.before = {};
            b->gone = false;
            b->removeAt = -1;
            QVERIFY2(write(rb), qPrintable(message()));
            QCOMPARE(b->blocks, a->blocks);
        }
    }

    void notStarted()
    {
        QVERIFY(!run(&TagCloneFlow::writeClone));
        QCOMPARE(code(), u"no_data"_s);
        QVERIFY(m_log.last().contains(u"Read the tag to clone first"_s));
        // A failed reading forgets the old one
        FakeClassic from = card("11223344");
        QVERIFY(read(from));
        QVERIFY(m_flow->source().isValid());
        from.sectorsLeft = 0;
        QVERIFY(!read(from));
        QCOMPARE(code(), u"no_tag"_s);
        QVERIFY(!m_flow->source().isValid());
        from.sectorsLeft = -1;
        // One at a time
        QVERIFY(m_flow->readSource());
        QVERIFY(m_flow->isRunning());
        QVERIFY(!m_flow->readSource() && !m_flow->writeClone());
        serve();
        QVERIFY(m_flow->source().isValid() && !m_flow->isRunning());
        m_conn->close();
        QVERIFY(!m_flow->readSource());
        QCOMPARE(code(), u"no_answer"_s);
        QVERIFY(m_log.last().contains(u"Connect to the reader first"_s));
    }

    // Reader gone while the question is open
    void unpluggedAtKeychain()
    {
        FakeClassic from = card("11223344"), to = card("A1B2C3D4");
        writeOpenSpool(from, mfc::Protection::None);
        writeOpenSpool(to, mfc::Protection::Password);
        const QByteArray before = to.memory;
        auto backend = std::make_unique<ClosingBackend>();
        ClosingBackend *keychain = backend.get();
        m_flow.reset();
        m_store = std::make_unique<PasswordStore>(std::move(backend));
        m_flow = std::make_unique<TagCloneFlow>(m_conn.get(), m_store.get(), &m_asker);
        savePassword(to.uid);
        QVERIFY(read(from));
        bool closed = false;
        keychain->onRead = [&] {
            closed = true;
            m_conn->close();
        };
        QVERIFY(!write(to));
        QVERIFY(closed);
        QCOMPARE(code(), u"no_answer"_s);
        QVERIFY(m_writes.isEmpty() && m_asker.asked.isEmpty());
        QCOMPARE(to.memory, before);
        // Refused with the reader there: another code
        connectReader(Fw32);
        m_asker.yes = false;
        QVERIFY(read(from));
        to.setTrailer(5, h("010203040506"), h("FF0780"), 0x69, h("010203040506"));
        QVERIFY(!write(to));
        QCOMPARE(code(), u"refused"_s);
    }

    void unplugged()
    {
        const auto closes = [this] { m_asker.before = [this] { m_conn->close(); }; };
        // Every mode ends with the same code
        const auto ends = [this](auto &flow, const auto &start) {
            m_asker.asked.clear();
            bool ok = true, done = false;
            connect(&flow, &std::decay_t<decltype(flow)>::finished, this, [&](bool o) { ok = o; done = true; });
            if (!start())
                return u"not started"_s;
            serve();
            if (ok || !done || m_asker.asked.size() != 1)
                return u"not failed after one question"_s;
            return flow.result().code;
        };
        FakeClassic from = card("11223344"), to = card("A1B2C3D4");
        writeOpenSpool(from, mfc::Protection::None);
        QVERIFY(read(from));
        closes();
        QVERIFY(!write(to));
        QCOMPARE(m_asker.asked.size(), 1);
        QCOMPARE(code(), u"no_answer"_s);
        QCOMPARE(to.memory, card("A1B2C3D4").memory);

        connectReader(Fw32);
        closes();
        const QByteArray before = from.memory;
        place(from);
        {
            TagResetFlow flow(m_conn.get(), m_store.get(), &m_asker);
            QString error;
            QCOMPARE(ends(flow, [&] { return flow.start({}, &error); }), u"no_answer"_s);
        }
        QCOMPARE(from.memory, before);

        connectReader(Fw32);
        closes();
        FakeClassic original = card("11223344");
        writeBambu(original);
        to.block0Writable = true;
        place(to);
        {
            BambuClone flow(m_conn.get(), m_store.get(), &m_asker);
            QCOMPARE(ends(flow, [&] { return flow.start({original.uid, original.memory}); }), u"no_answer"_s);
        }
        QCOMPARE(to.memory, card("A1B2C3D4").memory);

        FakeNtag ntag(u"NTAG215"_s);
        connectReader(Fw32);
        closes();
        place(ntag);
        {
            OpenSpoolWrite flow(m_conn.get(), m_store.get(), &m_asker);
            OpenSpoolWrite::Request request;
            request.data = openSpoolData();
            request.protection = TagProtection::Lock;
            QCOMPARE(ends(flow, [&] { return flow.start(request); }), u"no_answer"_s);
        }
        connectReader(Fw32);
        closes();
        place(ntag);
        ntag.data.replace(0, 4, h("DEADBEEF")); // asks before replacing it
        {
            TigerTagWrite flow(m_conn.get(), m_store.get(), &m_asker);
            tigertag::Data data;
            data.kind = osc::tiger::Kind::Standard;
            data.material = 38219;
            data.diameter = osc::tiger::Diameter175;
            data.brand = 65535;
            data.measure = data.available = 1000;
            QCOMPARE(ends(flow, [&] { return flow.start(data); }), u"no_answer"_s);
        }
        QCOMPARE(ntag.writes, 0);

        connectReader(QByteArray(FakeReaderV::identity()).replace("{\"device\"", "{\"status\":\"ready\",\"device\""));
        closes();
        auto tag = fake::slix2();
        FakeReaderV reader({tag});
        place(reader);
        {
            Type5Write flow(m_conn.get(), &m_asker);
            QCOMPARE(ends(flow, [&] { return flow.start(7, QByteArray::fromHex("CAFE0001")); }), u"no_answer"_s);
        }
        QCOMPARE(tag->writes, 0);
    }
};

QTEST_GUILESS_MAIN(TestTagClone)
#include "tst_tagclone.moc"

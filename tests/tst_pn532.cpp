// PN532 driver against the host link model
#include "fakepn532.h"
#include "readerchecks.h"

#include <QTest>

using fake::Bytes;

// Notes the bit count of the last byte
class BitTag : public fake::Ntag
{
public:
    explicit BitTag(std::vector<uint8_t> *seen)
        : Ntag({0x04, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66}, 0x83, 0x11), m_seen(seen)
    {
    }
    fake::Reply handle(const Bytes &frame, uint8_t txBits, bool crypto) override
    {
        m_seen->push_back(txBits);
        return Ntag::handle(frame, txBits, crypto);
    }

private:
    std::vector<uint8_t> *m_seen;
};

class TestPn532 : public QObject
{
    Q_OBJECT

private:
    fake::Pn532Bus m_bus;
    std::unique_ptr<OsrPn532> m_pn;

    std::shared_ptr<fake::Ntag> ntag215()
    {
        auto t = std::make_shared<fake::Ntag>(Bytes{0x04, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66}, 0x83, 0x11);
        m_bus.chip.setTag(t);
        return t;
    }
    std::shared_ptr<fake::Mfc1k> mfc(bool gen2 = false)
    {
        auto t = std::make_shared<fake::Mfc1k>(Bytes{0xDE, 0xAD, 0xBE, 0xEF}, gen2);
        m_bus.chip.setTag(t);
        return t;
    }
    static const uint8_t *ffKey()
    {
        static const uint8_t k[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
        return k;
    }
    bool crcRegistersOn() const
    {
        return (m_bus.chip.m_regs.at(0x6302) & 0x80) && (m_bus.chip.m_regs.at(0x6303) & 0x80)
               && m_bus.chip.m_regs.at(0x633D) == 0;
    }

private slots:
    void init()
    {
        m_bus = fake::Pn532Bus();
        m_pn = std::make_unique<OsrPn532>(&m_bus);
    }

    void nextSector() { checks::nextSector(*m_pn, m_bus.chip); }

    void beginFindsTheChip()
    {
        QVERIFY(m_pn->begin());
        QVERIFY(m_bus.chip.sam); // normal mode, no SAM
        QCOMPARE(m_pn->version(), uint8_t(0x16)); // firmware 1.6
    }

    void beginWithoutChip_data()
    {
        QTest::addColumn<bool>("ready");
        QTest::addColumn<bool>("nack");
        QTest::addColumn<int>("maxMs");
        QTest::newRow("SPI, MISO high") << true << false << 1;
        QTest::newRow("SPI, MISO low") << false << false << 200; // two ACK waits
        QTest::newRow("I2C, address NACK") << false << true << 1;
    }
    void beginWithoutChip()
    {
        QFETCH(bool, ready);
        QFETCH(bool, nack);
        QFETCH(int, maxMs);
        m_bus.absent = true;
        m_bus.absentReady = ready;
        m_bus.nack = nack;
        QVERIFY(!m_pn->begin());
        QVERIFY2(m_bus.now <= uint32_t(maxMs), qPrintable(QString::number(m_bus.now)));
        QCOMPARE(m_pn->version(), uint8_t(0));
    }

    void beginOtherChip()
    {
        m_bus.chip.ic = 0x07; // not a PN532
        QVERIFY(!m_pn->begin());
    }

    void noTag()
    {
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(!m_pn->wakeup(t));
        QVERIFY(!m_pn->fieldIsOn()); // the chip switches it off
    }

    void wakeupFourByteUid()
    {
        mfc();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        QCOMPARE(Bytes(t.uid, t.uid + t.uidLen), (Bytes{0xDE, 0xAD, 0xBE, 0xEF}));
        QCOMPARE(t.atqa[0], uint8_t(0x04)); // air order
        QCOMPARE(t.atqa[1], uint8_t(0x00));
        QCOMPARE(t.sak, uint8_t(0x08));
        QVERIFY(m_pn->fieldIsOn());
    }

    void wakeupSevenByteUid()
    {
        ntag215();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        QCOMPARE(Bytes(t.uid, t.uid + t.uidLen), (Bytes{0x04, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66}));
        QCOMPARE(t.atqa[0], uint8_t(0x44));
        QCOMPARE(t.sak, uint8_t(0x00));
    }

    void haltedTagWakesAfterFieldCycle()
    {
        auto tag = mfc();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        m_pn->halt();
        QCOMPARE(tag->state, fake::Tag14A::Halt);
        QVERIFY(m_pn->wakeup(t)); // REQA alone would not reach it
        QCOMPARE(m_bus.chip.listed, 2);
        QCOMPARE(tag->state, fake::Tag14A::Active);
    }

    void severalTags_data()
    {
        QTest::addColumn<QByteArray>("other");
        QTest::newRow("4 bytes") << QByteArray::fromHex("DEADBEF0");
        QTest::newRow("7 bytes") << QByteArray::fromHex("04112233445566");
        QTest::newRow("10 bytes") << QByteArray::fromHex("08112233445566778899");
    }
    void severalTags()
    {
        QFETCH(QByteArray, other);
        auto tag = mfc();
        auto second = std::make_shared<fake::Tag14A>(Bytes(other.begin(), other.end()), 0x0044, 0x00);
        m_bus.chip.setOther(second);
        QVERIFY(m_pn->begin());
        OsrTag t{};
        for (int i = 0; i < 3; i++) {
            QVERIFY(!m_pn->wakeup(t));
            QVERIFY(m_pn->several());
        }
        m_bus.chip.setTag(tag); // alone again
        QVERIFY(m_pn->wakeup(t));
        QVERIFY(!m_pn->several());
        QCOMPARE(Bytes(t.uid, t.uid + t.uidLen), (Bytes{0xDE, 0xAD, 0xBE, 0xEF}));
        m_bus.chip.setTag(nullptr);
        QVERIFY(!m_pn->wakeup(t));
        QVERIFY(!m_pn->several());
    }

    // The first is listed twice, hiding the second
    void severalTagsListedTwice()
    {
        auto tag = ntag215();
        m_bus.chip.setOther(std::make_shared<fake::Mfc1k>(Bytes{0xDE, 0xAD, 0xBE, 0xEF}, false));
        m_bus.chip.missesHalt = true;
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(!m_pn->wakeup(t));
        QCOMPARE(m_pn->several(), OSR_SEVERAL);
        QCOMPARE(m_bus.chip.listed, 2);
    }

    // Another tag when the first is selected again
    void otherTagAfterTheSearch()
    {
        auto tag = ntag215();
        m_bus.chip.failSelect = true;
        m_bus.chip.afterFailedSelect = std::make_shared<fake::Mfc1k>(Bytes{0xDE, 0xAD, 0xBE, 0xEF}, false);
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(!m_pn->wakeup(t));
        QCOMPARE(m_pn->several(), OSR_SEVERAL);
        m_bus.chip.failSelect = false;
        QVERIFY(m_pn->wakeup(t)); // now alone
        QVERIFY(!m_pn->several());
    }

    // Two 7-byte UIDs exceed a 32-byte Wire buffer
    void severalTagsSmallBuffer()
    {
        auto tag = ntag215();
        m_bus.chip.wireMax = 32;
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        m_bus.chip.setOther(std::make_shared<fake::Tag14A>(Bytes{0x04, 1, 2, 3, 4, 5, 6}, 0x0044, 0x00));
        QVERIFY(!m_pn->wakeup(t));
        QCOMPARE(m_pn->several(), OSR_MAYBE_SEVERAL);
        m_bus.chip.setTag(nullptr);
        QVERIFY(!m_pn->wakeup(t));
        QVERIFY(!m_pn->several());
    }

    // Searching a second tag leaves the first asleep
    void oneTagIsSelectedAgain_data()
    {
        QTest::addColumn<bool>("failSelect");
        QTest::addColumn<bool>("missesHalt");
        QTest::addColumn<int>("listed");
        QTest::newRow("InSelect") << false << false << 1;
        QTest::newRow("InSelect fails") << true << false << 2;
        QTest::newRow("listed twice") << false << true << 2;
    }
    void oneTagIsSelectedAgain()
    {
        QFETCH(bool, failSelect);
        QFETCH(bool, missesHalt);
        QFETCH(int, listed);
        auto tag = ntag215();
        m_bus.chip.failSelect = failSelect;
        m_bus.chip.missesHalt = missesHalt;
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        QVERIFY(!m_pn->several());
        QCOMPARE(m_bus.chip.listed, listed);
        QCOMPARE(tag->state, fake::Tag14A::Active);
        QCOMPARE(Bytes(t.uid, t.uid + t.uidLen), (Bytes{0x04, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66}));
        // Both ways to the tag
        uint8_t out[16];
        QVERIFY(m_pn->read16(0, out));
        const uint8_t cmd[2] = {0x30, 0x00};
        uint8_t rx[18], len = sizeof(rx), bits = 0;
        QCOMPARE(m_pn->transceive(cmd, 2, 0, true, rx, &len, &bits, OSR_FRAME_MS), OSR_OK);
    }

    void fieldOnOff()
    {
        QVERIFY(m_pn->begin());
        m_pn->field(true);
        QVERIFY(m_pn->fieldIsOn());
        m_pn->field(false);
        QVERIFY(!m_pn->fieldIsOn());
    }

    void classicReadWrite()
    {
        mfc();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        QVERIFY(m_pn->mfcAuth(4, ffKey(), false, t));
        uint8_t data[16];
        for (int i = 0; i < 16; i++)
            data[i] = uint8_t(i * 5);
        QVERIFY(m_pn->mfcWrite(5, data));
        uint8_t out[16];
        QVERIFY(m_pn->read16(5, out));
        QCOMPARE(Bytes(out, out + 16), Bytes(data, data + 16));
        QVERIFY(!m_pn->read16(8, out)); // other sector
        QVERIFY(m_pn->wakeup(t));
        QVERIFY(m_pn->mfcAuth(4, ffKey(), false, t));
        m_pn->mfcStop();
        QCOMPARE(m_bus.chip.m_regs.at(0x6338) & 0x08, 0); // MFCrypto1On cleared
    }

    void classicKeyB()
    {
        mfc();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        QVERIFY(m_pn->mfcAuth(63, ffKey(), true, t));
    }

    void classicWrongKey()
    {
        auto tag = mfc();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        const uint8_t key[6] = {1, 2, 3, 4, 5, 6};
        QVERIFY(!m_pn->mfcAuth(4, key, false, t));
        QCOMPARE(tag->authFails, 1);
        m_pn->halt();
        QVERIFY(m_pn->wakeup(t)); // the tag answers again
        QVERIFY(m_pn->mfcAuth(4, ffKey(), false, t));
    }

    void classicBlock0_data()
    {
        QTest::addColumn<bool>("gen2");
        QTest::newRow("gen 2: written") << true;
        QTest::newRow("original: refused") << false;
    }
    void classicBlock0()
    {
        QFETCH(bool, gen2);
        auto tag = mfc(gen2);
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        QVERIFY(m_pn->mfcAuth(0, ffKey(), false, t));
        uint8_t block0[16];
        std::copy(tag->blocks.begin(), tag->blocks.begin() + 16, block0);
        QCOMPARE(m_pn->mfcWrite(0, block0), gen2);
    }

    void ntagReadWrite()
    {
        auto tag = ntag215();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        const uint8_t page[4] = {0xCA, 0xFE, 0x00, 0x01};
        QVERIFY(m_pn->ulWrite(4, page));
        uint8_t out[16];
        QVERIFY(m_pn->read16(4, out));
        QCOMPARE(Bytes(out, out + 4), Bytes(page, page + 4));
        QVERIFY(!m_pn->ulWrite(0xF0, page)); // beyond the memory: NAK
    }

    void transceiveWithCrc()
    {
        ntag215();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        const uint8_t read[2] = {0x30, 0x04};
        uint8_t rx[20], n = sizeof(rx), bits = 0xFF;
        QCOMPARE(m_pn->transceive(read, 2, 0, true, rx, &n, &bits, OSR_FRAME_MS), OSR_OK);
        QCOMPARE(n, uint8_t(16));
        QCOMPARE(bits, uint8_t(0));
        QVERIFY(crcRegistersOn()); // restored for the chip's commands
        const uint8_t write[6] = {0xA2, 0x05, 1, 2, 3, 4};
        n = sizeof(rx);
        QCOMPARE(m_pn->transceive(write, 6, 0, true, rx, &n, &bits, OSR_FRAME_MS), OSR_OK);
        QCOMPARE(n, uint8_t(1)); // 4-bit ACK
        QCOMPARE(bits, uint8_t(4));
        QCOMPARE(rx[0] & 0x0F, 0x0A);
    }

    // READ_SIG: longest answer
    void transceiveLongAnswer()
    {
        auto tag = ntag215();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        const uint8_t cmd[2] = {0x3C, 0x00};
        uint8_t rx[34], n = sizeof(rx), bits = 0;
        QCOMPARE(m_pn->transceive(cmd, 2, 0, true, rx, &n, &bits, OSR_FRAME_MS), OSR_TIMEOUT);
        for (int i = 0; i < 32; i++)
            tag->signature.push_back(uint8_t(0xA0 + i));
        n = sizeof(rx);
        QCOMPARE(m_pn->transceive(cmd, 2, 0, true, rx, &n, &bits, OSR_FRAME_MS), OSR_OK);
        QCOMPARE(Bytes(rx, rx + n), tag->signature);
        QCOMPARE(bits, uint8_t(0));
        // Cut by a 32-byte Wire buffer: no timeout
        m_bus.chip.wireMax = 32;
        n = sizeof(rx);
        QCOMPARE(m_pn->transceive(cmd, 2, 0, true, rx, &n, &bits, OSR_FRAME_MS), OSR_ERROR);
        uint8_t out[16];
        QVERIFY(m_pn->read16(4, out)); // short answers still fit
    }

    void transceiveNoAnswer()
    {
        ntag215();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        const uint8_t unknown[1] = {0x99};
        uint8_t rx[4], n = sizeof(rx), bits = 0;
        QCOMPARE(m_pn->transceive(unknown, 1, 0, true, rx, &n, &bits, OSR_FRAME_MS), OSR_TIMEOUT);
        QCOMPARE(n, uint8_t(0));
        QVERIFY(crcRegistersOn());
    }

    void transceiveWithoutTarget()
    {
        QVERIFY(m_pn->begin());
        const uint8_t read[2] = {0x30, 0x04};
        uint8_t rx[20], n = sizeof(rx), bits = 0;
        QCOMPARE(m_pn->transceive(read, 2, 0, true, rx, &n, &bits, OSR_FRAME_MS), OSR_TIMEOUT);
    }

    // Half a WRITE within a session
    void classicWriteProbe_data()
    {
        QTest::addColumn<bool>("gen2");
        QTest::addColumn<int>("answer");
        QTest::newRow("gen 2: ACK") << true << 1;
        QTest::newRow("original: NAK") << false << 0;
    }
    void classicWriteProbe()
    {
        QFETCH(bool, gen2);
        QFETCH(int, answer);
        mfc(gen2);
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        QVERIFY(m_pn->mfcAuth(0, ffKey(), false, t));
        const uint8_t halfWrite[2] = {0xA0, 0x00};
        QCOMPARE(int(m_pn->ack(halfWrite, 2)), answer);
    }

    void magicFrames() { checks::magicFrames(*m_pn, m_bus.chip); }

    // Gen 4 write: 23 bytes and CRC
    void longFrame()
    {
        Bytes got;
        m_bus.chip.setTag(std::make_shared<checks::OddTag>([&got](const Bytes &f) {
            got = f;
            return fake::Frame{fake::withCrc({0x90, 0x00}), 0};
        }));
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        Bytes tx(23, 0x5A);
        tx[0] = 0xCF;
        uint8_t rx[4], n = sizeof(rx), bits = 0;
        QCOMPARE(m_pn->transceive(tx.data(), 23, 0, true, rx, &n, &bits, OSR_FRAME_MS), OSR_OK);
        QCOMPARE(got, fake::withCrc(tx));
        // Exceeds a 32-byte Wire buffer; the next fits
        m_bus.chip.wireMax = 32;
        got.clear();
        n = sizeof(rx);
        QCOMPARE(m_pn->transceive(tx.data(), 23, 0, true, rx, &n, &bits, OSR_FRAME_MS), OSR_ERROR);
        QVERIFY(got.empty());
        n = sizeof(rx);
        QCOMPARE(m_pn->transceive(tx.data(), 2, 0, true, rx, &n, &bits, OSR_FRAME_MS), OSR_OK);
        QCOMPARE(got, fake::withCrc(Bytes(tx.begin(), tx.begin() + 2)));
    }

    void invalidTransceiveArguments_data()
    {
        QTest::addColumn<int>("len");
        QTest::addColumn<int>("bits");
        QTest::addColumn<bool>("crc");
        QTest::newRow("empty") << 0 << 0 << false;
        QTest::newRow("8 bits") << 2 << 8 << false;
        QTest::newRow("bits with CRC") << 1 << 7 << true;
        QTest::newRow("too long") << 26 << 0 << false;
        QTest::newRow("too long with CRC") << 24 << 0 << true;
    }
    void invalidTransceiveArguments()
    {
        QFETCH(int, len);
        QFETCH(int, bits);
        QFETCH(bool, crc);
        QVERIFY(m_pn->begin());
        const int before = m_bus.chip.commands;
        const uint8_t tx[32] = {0x30};
        uint8_t rx[4], n = sizeof(rx), b = 9;
        QCOMPARE(m_pn->transceive(tx, uint8_t(len), uint8_t(bits), crc, rx, &n, &b, OSR_FRAME_MS),
                 OSR_ERROR);
        QCOMPARE(n, uint8_t(0));
        QCOMPARE(b, uint8_t(0));
        QCOMPARE(m_bus.chip.commands, before); // nothing sent
    }

    void replyLongerThanBuffer()
    {
        ntag215();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        const uint8_t read[2] = {0x30, 0x04};
        uint8_t rx[8], n = sizeof(rx), bits = 0;
        QCOMPARE(m_pn->transceive(read, 2, 0, true, rx, &n, &bits, OSR_FRAME_MS), OSR_ERROR);
        QCOMPARE(n, uint8_t(0));
    }

    // CRC error or silence: noise; a NAK: refused
    void garbledIsNoRefusal()
    {
        class Odd : public fake::Ntag
        {
        public:
            using Ntag::Ntag;
            fake::Reply handle(const Bytes &frame, uint8_t txBits, bool crypto) override
            {
                fake::Reply r = Ntag::handle(frame, txBits, crypto);
                if (!r || frame[0] != 0x30 || !kind)
                    return r;
                if (kind == 1)
                    r->bytes[3] ^= 0x10;
                else if (kind == 2)
                    return std::nullopt;
                else
                    return fake::Frame{{0x00}, 4};
                return r;
            }
            int kind = 0;
        };
        const auto tag = std::make_shared<Odd>(Bytes{4, 7, 7, 7, 7, 7, 7}, uint8_t(0x83), uint8_t(0x11));
        m_bus.chip.setTag(tag);
        QVERIFY(m_pn->begin());
        uint8_t out[16];
        for (const auto &[kind, reads, refused] : {std::tuple{0, true, false}, {1, false, false}, {2, false, false}, {3, false, true}}) {
            OsrTag t{};
            tag->kind = 0;
            m_pn->halt();
            QVERIFY(m_pn->wakeup(t));
            tag->kind = kind;
            QCOMPARE(m_pn->read16(4, out), reads);
            QCOMPARE(m_pn->isRefused(), refused);
        }
    }

    void badChecksum()
    {
        ntag215();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        uint8_t out[16];
        m_bus.chip.corruptNext = true; // DCS wrong
        QVERIFY(!m_pn->read16(4, out));
        QVERIFY(m_pn->read16(4, out)); // next exchange is fine
    }

    void missingAck()
    {
        QVERIFY(m_pn->begin());
        m_bus.chip.dropAck = true;
        QVERIFY(!m_pn->fieldIsOn()); // no ACK: no answer taken
        QVERIFY(!m_pn->begin());
    }

    void noResponseAborts()
    {
        mfc();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        m_bus.chip.silent = true;
        const uint32_t before = m_bus.now;
        QVERIFY(!m_pn->mfcAuth(4, ffKey(), false, t));
        QVERIFY(m_bus.now - before >= OSR_FRAME_MS); // waited, then gave up
        QCOMPARE(m_bus.chip.aborts, 1);
        QVERIFY(!m_bus.chip.ready()); // abort cleared the output
    }

    void classicWriteAnswerLost() { checks::lostWriteAnswer(*m_pn, m_bus.chip); }
    void pageAnswerLost() { checks::lostPageAnswer(*m_pn, m_bus.chip); }

    void everyDriver_data()
    {
        QTest::addColumn<int>("check");
        const char *const names[] = {"key A and key B", "7-byte UID", "wakeup in a session", "slow tag",
                                     "odd answers"};
        for (int i = 0; i < 5; i++)
            QTest::newRow(names[i]) << i;
    }
    void everyDriver()
    {
        QFETCH(int, check);
        if (check == 0)
            checks::classicKeys(*m_pn, m_bus.chip);
        else if (check == 1)
            checks::classicSevenByteUid(*m_pn, m_bus.chip);
        else if (check == 2)
            checks::wakeupInSession(*m_pn, m_bus.chip);
        else if (check == 3)
            checks::slowTag(*m_pn, m_bus.chip);
        else
            checks::oddAnswers(*m_pn, m_bus.chip);
    }

    void beginConfiguration()
    {
        QVERIFY(m_pn->begin());
        QCOMPARE(int(m_bus.chip.parameters), 0x24); // no automatic RATS
        QVERIFY(!m_bus.chip.endlessList);
        QCOMPARE(m_bus.chip.retryCode, 9); // 25.6 ms
    }

    // The chip rounds up its timeout
    void muteTagIsATimeout()
    {
        ntag215();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        for (int ms = 1; ms <= 1600; ms = ms < 100 ? ms + 7 : ms + 13) {
            QVERIFY(m_pn->wakeup(t));
            const uint8_t cmd[2] = {0x3F, 0x00}; // unknown command: no answer
            uint8_t rx[18], n = sizeof(rx), bits = 0;
            const uint32_t start = m_bus.now;
            const OsrStatus st = m_pn->transceive(cmd, 2, 0, true, rx, &n, &bits, uint16_t(ms));
            QVERIFY2(st == OSR_TIMEOUT, qPrintable(QString::number(ms)));
            QVERIFY(m_bus.now - start >= uint32_t(ms));
        }
        QCOMPARE(m_bus.chip.aborts, 0);
    }

    // Address NACK after an exchange (UM0701-02)
    void addressNackIsRepeated()
    {
        ntag215();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        m_bus.nackWrites = 2;
        QVERIFY(m_pn->wakeup(t));
        uint8_t out[16];
        m_bus.nackWrites = 2;
        QVERIFY(m_pn->read16(4, out));
    }

    void shortFrameBits()
    {
        ntag215();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        m_bus.chip.m_regs[0x633D] = 0;
        std::vector<uint8_t> seen;
        auto tag = std::make_shared<BitTag>(&seen);
        m_bus.chip.setTag(tag);
        QVERIFY(m_pn->wakeup(t));
        const uint8_t cmd = 0x40;
        uint8_t rx[4], n = sizeof(rx), bits = 0;
        m_pn->transceive(&cmd, 1, 7, false, rx, &n, &bits, OSR_FRAME_MS);
        QVERIFY(!seen.empty());
        QCOMPARE(int(seen.back()), 7);
    }

    void slowResponse()
    {
        mfc();
        QVERIFY(m_pn->begin());
        m_bus.chip.busyPolls = 20;
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        QVERIFY(m_pn->mfcAuth(4, ffKey(), false, t));
    }
};

QTEST_GUILESS_MAIN(TestPn532)
#include "tst_pn532.moc"

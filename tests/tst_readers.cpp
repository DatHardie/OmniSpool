// Firmware reader drivers against chip models
#include "fakerc522.h"
#include "readerchecks.h"

#include <OsrMfrc522.h>

#include <QTest>

using fake::Bytes;

class TestReaders : public QObject
{
    Q_OBJECT

private:
    fake::Rc522Bus m_bus;
    std::unique_ptr<OsrMfrc522> m_rc;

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

private slots:
    void init()
    {
        m_bus = fake::Rc522Bus();
        m_rc = std::make_unique<OsrMfrc522>(&m_bus);
    }

    void nextSector() { checks::nextSector(*m_rc, m_bus.chip); }

    void crcA()
    {
        uint8_t c[2];
        const uint8_t hlta[2] = {0x50, 0x00};
        osrCrcA(hlta, 2, c);
        QCOMPARE(c[0], uint8_t(0x57));
        QCOMPARE(c[1], uint8_t(0xCD));
        const uint8_t read0[2] = {0x30, 0x00};
        osrCrcA(read0, 2, c);
        QCOMPARE(c[0], uint8_t(0x02));
        QCOMPARE(c[1], uint8_t(0xA8));
        osrCrcA(nullptr, 0, c); // empty: the preset
        QCOMPARE(c[0], uint8_t(0x63));
        QCOMPARE(c[1], uint8_t(0x63));
    }

    void beginFindsTheChip()
    {
        QVERIFY(m_rc->begin());
        QCOMPARE(m_rc->version(), uint8_t(0x92));
        QVERIFY(m_rc->fieldIsOn());
        QCOMPARE(m_rc->raw(), uint8_t(OSR_RAW_BITS | OSR_RAW_NOCRC));
    }

    void beginWithoutChip_data()
    {
        QTest::addColumn<int>("value");
        QTest::newRow("bus reads FF") << 0xFF;
        QTest::newRow("bus reads 00") << 0x00;
        QTest::newRow("bus reads 92") << 0x92; // version only, no registers
    }
    void beginWithoutChip()
    {
        QFETCH(int, value);
        m_bus.absent = true;
        m_bus.absentValue = uint8_t(value);
        QVERIFY(!m_rc->begin());
    }

    void noTag()
    {
        QVERIFY(m_rc->begin());
        OsrTag t{};
        QVERIFY(!m_rc->wakeup(t));
    }

    void wakeupFourByteUid()
    {
        mfc();
        QVERIFY(m_rc->begin());
        OsrTag t{};
        QVERIFY(m_rc->wakeup(t));
        QCOMPARE(t.uidLen, uint8_t(4));
        QCOMPARE(Bytes(t.uid, t.uid + 4), (Bytes{0xDE, 0xAD, 0xBE, 0xEF}));
        QCOMPARE(t.sak, uint8_t(0x08));
        QCOMPARE(t.atqa[0], uint8_t(0x04));
        QCOMPARE(t.atqa[1], uint8_t(0x00));
    }

    void wakeupSevenByteUid()
    {
        ntag215();
        QVERIFY(m_rc->begin());
        OsrTag t{};
        QVERIFY(m_rc->wakeup(t));
        QCOMPARE(t.uidLen, uint8_t(7));
        QCOMPARE(Bytes(t.uid, t.uid + 7), (Bytes{0x04, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66}));
        QCOMPARE(t.sak, uint8_t(0x00));
        QCOMPARE(t.atqa[0], uint8_t(0x44));
    }

    void wakeupTenByteUid()
    {
        const Bytes uid{1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
        m_bus.chip.setTag(std::make_shared<fake::Tag14A>(uid, 0x0084, 0x20));
        QVERIFY(m_rc->begin());
        OsrTag t{};
        QVERIFY(m_rc->wakeup(t));
        QCOMPARE(t.uidLen, uint8_t(10));
        QCOMPARE(Bytes(t.uid, t.uid + 10), uid);
        QCOMPARE(t.sak, uint8_t(0x20));
    }

    void haltThenWakeup()
    {
        auto tag = ntag215();
        QVERIFY(m_rc->begin());
        OsrTag t{};
        QVERIFY(m_rc->wakeup(t));
        m_rc->halt();
        QCOMPARE(tag->state, fake::Tag14A::Halt);
        QVERIFY(m_rc->wakeup(t)); // WUPA wakes halted tags
    }

    void fieldOffLosesTheTag()
    {
        ntag215();
        QVERIFY(m_rc->begin());
        m_rc->field(false);
        QVERIFY(!m_rc->fieldIsOn());
        OsrTag t{};
        QVERIFY(!m_rc->wakeup(t));
        m_rc->field(true);
        QVERIFY(m_rc->fieldIsOn());
        QVERIFY(m_rc->wakeup(t));
    }

    void ntagReadWrite()
    {
        auto tag = ntag215();
        QVERIFY(m_rc->begin());
        OsrTag t{};
        QVERIFY(m_rc->wakeup(t));
        uint8_t out[16];
        QVERIFY(m_rc->read16(0, out));
        QCOMPARE(out[0], uint8_t(0x04));
        const uint8_t data[4] = {0x03, 0x10, 0xD1, 0x01};
        QVERIFY(m_rc->ulWrite(4, data));
        QVERIFY(m_rc->read16(4, out));
        QCOMPARE(Bytes(out, out + 4), Bytes(data, data + 4));
        QVERIFY(!m_rc->read16(0xF0, out)); // outside: NAK
    }

    void ntagWriteRefused()
    {
        auto tag = ntag215();
        tag->pages[10] = 0x10; // page 4 locked
        QVERIFY(m_rc->begin());
        OsrTag t{};
        QVERIFY(m_rc->wakeup(t));
        const uint8_t data[4] = {1, 2, 3, 4};
        const uint8_t cmd[6] = {0xA2, 4, 1, 2, 3, 4};
        QCOMPARE(m_rc->ack(cmd, 6), int8_t(0)); // NAK
        QVERIFY(m_rc->wakeup(t));
        QVERIFY(!m_rc->ulWrite(4, data));
    }

    void ntagCommandsWithCrc()
    {
        ntag215();
        QVERIFY(m_rc->begin());
        OsrTag t{};
        QVERIFY(m_rc->wakeup(t));
        const uint8_t getVersion = 0x60;
        uint8_t rx[16], n = sizeof(rx), bits = 0;
        QCOMPARE(m_rc->transceive(&getVersion, 1, 0, true, rx, &n, &bits, OSR_FRAME_MS), OSR_OK);
        QCOMPARE(n, uint8_t(8));
        QCOMPARE(rx[6], uint8_t(0x11));
        const uint8_t pwdAuth[5] = {0x1B, 1, 2, 3, 4}; // wrong password
        n = sizeof(rx);
        QCOMPARE(m_rc->transceive(pwdAuth, 5, 0, true, rx, &n, &bits, OSR_FRAME_MS), OSR_OK);
        QCOMPARE(n, uint8_t(1));
        QCOMPARE(bits, uint8_t(4));
        QCOMPARE(rx[0], uint8_t(0x00));
    }

    void badCrcInReply()
    {
        ntag215();
        QVERIFY(m_rc->begin());
        OsrTag t{};
        QVERIFY(m_rc->wakeup(t));
        m_bus.chip.corruptNext = true;
        uint8_t out[16];
        QVERIFY(!m_rc->read16(0, out));
    }

    // READ_SIG of a tag and its copy
    void collisionInReadSig()
    {
        auto tag = ntag215();
        auto copy = std::make_shared<fake::Ntag>(tag->uid(), 0x83, 0x11);
        tag->signature = Bytes(32, 0xA5);
        copy->signature = Bytes(32, 0x5A);
        m_bus.chip.addTag(copy);
        QVERIFY(m_rc->begin());
        OsrTag t{};
        QVERIFY(m_rc->wakeup(t)); // one UID, no collision
        QVERIFY(!m_rc->several());
        const uint8_t cmd[2] = {0x3C, 0x00};
        uint8_t rx[34], n = sizeof(rx), bits = 0;
        QCOMPARE(m_rc->transceive(cmd, 2, 0, true, rx, &n, &bits, OSR_FRAME_MS), OSR_COLLISION);
        copy->signature.clear(); // only one answers
        n = sizeof(rx);
        QCOMPARE(m_rc->transceive(cmd, 2, 0, true, rx, &n, &bits, OSR_FRAME_MS), OSR_OK);
        QCOMPARE(Bytes(rx, rx + n), tag->signature);
    }

    void invalidTransceiveArguments_data()
    {
        QTest::addColumn<int>("len");
        QTest::addColumn<int>("bits");
        QTest::addColumn<bool>("crc");
        QTest::newRow("empty") << 0 << 0 << false;
        QTest::newRow("8 bits") << 1 << 8 << false;
        QTest::newRow("bits with CRC") << 1 << 7 << true;
        QTest::newRow("too long") << 65 << 0 << false;
        QTest::newRow("too long with CRC") << 63 << 0 << true;
    }
    void invalidTransceiveArguments()
    {
        QFETCH(int, len);
        QFETCH(int, bits);
        QFETCH(bool, crc);
        QVERIFY(m_rc->begin());
        const int before = m_bus.chip.frames;
        uint8_t tx[70] = {}, rx[4], n = sizeof(rx), b = 9;
        QCOMPARE(m_rc->transceive(tx, uint8_t(len), uint8_t(bits), crc, rx, &n, &b, OSR_FRAME_MS), OSR_ERROR);
        QCOMPARE(n, uint8_t(0));
        QCOMPARE(b, uint8_t(0));
        QCOMPARE(m_bus.chip.frames, before); // nothing sent
    }

    void replyLongerThanBuffer()
    {
        ntag215();
        QVERIFY(m_rc->begin());
        OsrTag t{};
        QVERIFY(m_rc->wakeup(t));
        const uint8_t read0[2] = {0x30, 0x00};
        uint8_t rx[8], n = sizeof(rx), bits = 0;
        QCOMPARE(m_rc->transceive(read0, 2, 0, true, rx, &n, &bits, OSR_FRAME_MS), OSR_ERROR);
    }

    void rawShortFrame()
    {
        ntag215();
        QVERIFY(m_rc->begin());
        const uint8_t wupa = 0x52;
        uint8_t rx[4], n = sizeof(rx), bits = 0;
        QCOMPARE(m_rc->transceive(&wupa, 1, 7, false, rx, &n, &bits, 100), OSR_OK);
        QCOMPARE(n, uint8_t(2));
        QCOMPARE(rx[0], uint8_t(0x44));
        n = sizeof(rx);
        QCOMPARE(m_rc->transceive(&wupa, 1, 7, false, rx, &n, &bits, 100), OSR_TIMEOUT); // tag is READY
        QCOMPARE(n, uint8_t(0));
    }

    void timeoutWithoutInterrupt()
    {
        ntag215();
        QVERIFY(m_rc->begin());
        m_bus.stuckIrq = true;
        const uint32_t before = m_bus.now;
        OsrTag t{};
        QVERIFY(!m_rc->wakeup(t));
        QVERIFY(m_bus.now - before >= 36); // 25 ms timer plus margin
    }

    void classicReadWrite()
    {
        auto tag = mfc();
        QVERIFY(m_rc->begin());
        OsrTag t{};
        QVERIFY(m_rc->wakeup(t));
        QVERIFY(m_rc->mfcAuth(4, ffKey(), false, t));
        QVERIFY(m_bus.chip.crypto());
        uint8_t data[16];
        for (int i = 0; i < 16; i++)
            data[i] = uint8_t(i * 3);
        QVERIFY(m_rc->mfcWrite(5, data));
        uint8_t out[16];
        QVERIFY(m_rc->read16(5, out));
        QCOMPARE(Bytes(out, out + 16), Bytes(data, data + 16));
        QVERIFY(!m_rc->read16(8, out)); // other sector
        m_rc->mfcStop();
        QVERIFY(!m_bus.chip.crypto());
    }

    void classicKeyB()
    {
        mfc();
        QVERIFY(m_rc->begin());
        OsrTag t{};
        QVERIFY(m_rc->wakeup(t));
        QVERIFY(m_rc->mfcAuth(63, ffKey(), true, t));
    }

    void classicWrongKey()
    {
        auto tag = mfc();
        QVERIFY(m_rc->begin());
        OsrTag t{};
        QVERIFY(m_rc->wakeup(t));
        const uint8_t key[6] = {1, 2, 3, 4, 5, 6};
        QVERIFY(!m_rc->mfcAuth(4, key, false, t));
        QCOMPARE(tag->authFails, 1);
        QVERIFY(!m_bus.chip.crypto());
        m_rc->halt();
        QVERIFY(m_rc->wakeup(t)); // the tag answers again
        QVERIFY(m_rc->mfcAuth(4, ffKey(), false, t));
    }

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
        QVERIFY(m_rc->begin());
        OsrTag t{};
        QVERIFY(m_rc->wakeup(t));
        QVERIFY(m_rc->mfcAuth(0, ffKey(), false, t));
        const uint8_t halfWrite[2] = {0xA0, 0x00};
        QCOMPARE(int(m_rc->ack(halfWrite, 2)), answer);
    }

    void magicFrames() { checks::magicFrames(*m_rc, m_bus.chip); }

    void classicWriteAnswerLost() { checks::lostWriteAnswer(*m_rc, m_bus.chip); }
    void uidStartsWith88() { checks::uidStartsWith88(*m_rc, m_bus.chip); }
    void pageAnswerLost() { checks::lostPageAnswer(*m_rc, m_bus.chip); }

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
            checks::classicKeys(*m_rc, m_bus.chip);
        else if (check == 1)
            checks::classicSevenByteUid(*m_rc, m_bus.chip);
        else if (check == 2)
            checks::wakeupInSession(*m_rc, m_bus.chip);
        else if (check == 3)
            checks::slowTag(*m_rc, m_bus.chip);
        else
            checks::oddAnswers(*m_rc, m_bus.chip);
    }

    // begin() sets these, resets the rest
    void beginConfiguration()
    {
        m_bus.chip.write(0x26, 0x00); // RFCfgReg of an earlier user
        m_bus.chip.write(0x0E, 0xFF);
        QVERIFY(m_rc->begin());
        const std::pair<int, int> expected[] = {{0x11, 0x3D}, {0x12, 0x00}, {0x13, 0x00}, {0x14, 0x83},
                                                {0x15, 0x40}, {0x24, 0x26}, {0x26, 0x48}, {0x2A, 0x80},
                                                {0x2B, 0xA9}};
        for (const auto &e : expected)
            QCOMPARE(int(m_bus.chip.regValue(uint8_t(e.first))), e.second);
    }

    void severalTags_data() { checks::severalTags_data(); }
    void severalTags() { checks::severalTags(*m_rc, m_bus.chip); }
    // Without CollErr, as an RC522 compatible does
    void severalTagsCut_data() { checks::severalTags_data(); }
    void severalTagsCut()
    {
        m_bus.chip.cutsAtCollision = true;
        checks::severalTags(*m_rc, m_bus.chip);
    }

    void errorRegister_data()
    {
        QTest::addColumn<int>("bits");
        QTest::newRow("parity") << 0x02;
        QTest::newRow("protocol") << 0x01;
        QTest::newRow("buffer overflow") << 0x10;
    }
    void errorRegister()
    {
        QFETCH(int, bits);
        ntag215();
        QVERIFY(m_rc->begin());
        OsrTag t{};
        QVERIFY(m_rc->wakeup(t));
        uint8_t out[16];
        m_bus.chip.nextError = uint8_t(bits);
        const uint8_t cmd[2] = {0x30, 0x00};
        uint8_t rx[18], n = sizeof(rx), rxBits = 0;
        QCOMPARE(m_rc->transceive(cmd, 2, 0, true, rx, &n, &rxBits, OSR_FRAME_MS), OSR_ERROR);
        QVERIFY(m_rc->read16(0, out));
        mfc();
        QVERIFY(m_rc->wakeup(t));
        m_bus.chip.nextError = uint8_t(bits);
        QVERIFY(!m_rc->mfcAuth(4, ffKey(), false, t));
    }

    void corruptSak() { checks::corruptSak(*m_rc, m_bus.chip); }

    void noAnswerIsNoAck()
    {
        QVERIFY(m_rc->begin());
        const uint8_t cmd[2] = {0xA0, 0x04};
        QCOMPARE(m_rc->ack(cmd, 2), int8_t(-1));
    }
};

QTEST_GUILESS_MAIN(TestReaders)
#include "tst_readers.moc"

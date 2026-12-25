// PN5180 driver against the instruction model
#include "fakepn5180.h"
#include "readerchecks.h"

#include <QTest>

using fake::Bytes;

class TestPn5180 : public QObject
{
    Q_OBJECT

private:
    fake::Pn5180Bus m_bus;
    std::unique_ptr<OsrPn5180> m_pn;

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
    // CRC_A in software: chip CRC off both ways
    bool chipCrcOff() const
    {
        return !(m_bus.chip.reg(0x19) & 1) && !(m_bus.chip.reg(0x12) & 1);
    }
    int sent(uint8_t op) const
    {
        int n = 0;
        for (const Bytes &f : m_bus.chip.frames)
            n += !f.empty() && f[0] == op;
        return n;
    }

private slots:
    void init()
    {
        m_bus = fake::Pn5180Bus();
        m_pn = std::make_unique<OsrPn5180>(&m_bus);
    }

    void nextSector() { checks::nextSector(*m_pn, m_bus.chip); }

    void beginFindsTheChip()
    {
        QVERIFY(m_pn->begin());
        QCOMPARE(m_pn->version(), uint8_t(0x41)); // firmware 4.1
        QCOMPARE(m_bus.chip.frames.front(), (Bytes{0x07, 0x10, 0x06})); // reads first
        QCOMPARE(m_bus.chip.txConfig, 0x00); // ISO 14443-A 106 kBd
        QCOMPARE(m_bus.chip.rxConfig, 0x80);
        QVERIFY(chipCrcOff());
        QVERIFY(!(m_bus.chip.reg(0x28) & 1)); // EMD off
        QVERIFY(m_bus.chip.reg(0x04) & 1);    // INITIATOR
        QVERIFY(m_pn->fieldIsOn());
        QCOMPARE(m_pn->raw(), uint8_t(0)); // raw frames not offered yet
        QCOMPARE(m_bus.chip.forbidden, 0);
        QCOMPARE(m_bus.resets, 1);
    }

    void firmwareVersions_data()
    {
        QTest::addColumn<int>("major");
        QTest::addColumn<int>("minor");
        QTest::addColumn<bool>("found");
        QTest::newRow("3.A") << 0x03 << 0x0A << true;
        QTest::newRow("4.0") << 0x04 << 0x00 << true;
        QTest::newRow("4.1") << 0x04 << 0x01 << true;
        QTest::newRow("2.0: undocumented") << 0x02 << 0x00 << false;
        QTest::newRow("5.0: undocumented") << 0x05 << 0x00 << false;
    }
    void firmwareVersions()
    {
        QFETCH(int, major);
        QFETCH(int, minor);
        QFETCH(bool, found);
        m_bus.chip.fwMajor = uint8_t(major);
        m_bus.chip.fwMinor = uint8_t(minor);
        QCOMPARE(m_pn->begin(), found);
        if (!found) // nothing but the EEPROM read was sent
            QCOMPARE(m_bus.chip.frames.size(), size_t(1));
    }

    void beginWithoutChip()
    {
        m_bus.absent = true;
        QVERIFY(!m_pn->begin());
        QVERIFY(m_bus.now < 100);
    }

    void busyStuckHigh()
    {
        m_bus.stuckBusy = true;
        QVERIFY(!m_pn->begin());
        QVERIFY(m_bus.chip.frames.empty()); // nothing sent
        QVERIFY(m_bus.now >= 50);
    }

    // Without a field: no reader, not "no tag"
    void beginNeedsTheField()
    {
        ntag215();
        m_bus.chip.fieldBlocked = true;
        QVERIFY(!m_pn->begin());
        QCOMPARE(m_pn->version(), uint8_t(0));
        QVERIFY(m_bus.now < 100);
        m_bus.chip.fieldBlocked = false; // the next command searches
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
    }

    void fieldComesLate_data()
    {
        QTest::addColumn<int>("ms");
        QTest::addColumn<bool>("found");
        QTest::newRow("1 ms") << 1 << true;
        QTest::newRow("40 ms") << 40 << true;
        QTest::newRow("too late") << 200 << false;
    }
    void fieldComesLate()
    {
        QFETCH(int, ms);
        QFETCH(bool, found);
        m_bus.chip.fieldMs = ms;
        QCOMPARE(m_pn->begin(), found);
        m_pn->field(false);
        QCOMPARE(m_pn->i15Field(), found);
        m_pn->field(false);
        QVERIFY(!m_pn->fieldIsOn());
    }

    void slowBusy()
    {
        ntag215();
        m_bus.chip.busyPolls = 3;
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
    }

    void noTag()
    {
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(!m_pn->wakeup(t));
    }

    void wakeupFourByteUid()
    {
        mfc();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        QCOMPARE(Bytes(t.uid, t.uid + t.uidLen), (Bytes{0xDE, 0xAD, 0xBE, 0xEF}));
        QCOMPARE(t.sak, uint8_t(0x08));
        QCOMPARE(t.atqa[0], uint8_t(0x04));
    }

    void wakeupSevenByteUid()
    {
        ntag215();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        QCOMPARE(Bytes(t.uid, t.uid + t.uidLen), (Bytes{0x04, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66}));
        QCOMPARE(t.atqa[0], uint8_t(0x44));
    }

    void wakeupTenByteUid()
    {
        const Bytes uid{1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
        m_bus.chip.setTag(std::make_shared<fake::Tag14A>(uid, 0x0084, 0x20));
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        QCOMPARE(Bytes(t.uid, t.uid + t.uidLen), uid);
        QCOMPARE(t.sak, uint8_t(0x20));
    }

    void severalTags_data() { checks::severalTags_data(); }
    void severalTags() { checks::severalTags(*m_pn, m_bus.chip); }
    void corruptSak() { checks::corruptSak(*m_pn, m_bus.chip); }

    void haltThenWakeup()
    {
        auto tag = ntag215();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        m_pn->halt();
        QCOMPARE(tag->state, fake::Tag14A::Halt);
        QVERIFY(m_pn->wakeup(t)); // WUPA wakes halted tags
    }

    // RF off resets the AGC: reload before RF on
    void fieldOffAndOn()
    {
        auto tag = ntag215();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        const int loads = sent(0x11);
        m_pn->field(false);
        QVERIFY(!m_pn->fieldIsOn());
        QCOMPARE(tag->state, fake::Tag14A::Off);
        QVERIFY(!m_pn->wakeup(t));
        m_pn->field(true);
        QVERIFY(m_pn->fieldIsOn());
        QCOMPARE(sent(0x11), loads + 1);
        QVERIFY(chipCrcOff());
        QVERIFY(m_pn->wakeup(t));
    }

    void ntagReadWrite()
    {
        ntag215();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        const uint8_t page[4] = {0xCA, 0xFE, 0x00, 0x01};
        QVERIFY(m_pn->ulWrite(4, page)); // 4-bit ACK with EMD off
        uint8_t out[16];
        QVERIFY(m_pn->read16(4, out));
        QCOMPARE(Bytes(out, out + 4), Bytes(page, page + 4));
        QVERIFY(!m_pn->ulWrite(0xF0, page)); // beyond the memory: NAK
    }

    void ntagCommandsWithCrc()
    {
        ntag215();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        const uint8_t getVersion = 0x60;
        uint8_t rx[12], n = sizeof(rx), bits = 0;
        QCOMPARE(m_pn->transceive(&getVersion, 1, 0, true, rx, &n, &bits, OSR_FRAME_MS), OSR_OK);
        QCOMPARE(n, uint8_t(8));
        QCOMPARE(rx[6], uint8_t(0x11));
    }

    void badCrcInReply()
    {
        ntag215();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        m_bus.chip.corruptNext = true;
        uint8_t out[16];
        QVERIFY(!m_pn->read16(0, out));
        QVERIFY(m_pn->read16(0, out));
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
        QVERIFY(m_pn->begin());
        const int before = sent(0x09);
        uint8_t tx[70] = {}, rx[4], n = sizeof(rx), b = 9;
        QCOMPARE(m_pn->transceive(tx, uint8_t(len), uint8_t(bits), crc, rx, &n, &b, OSR_FRAME_MS),
                 OSR_ERROR);
        QCOMPARE(n, uint8_t(0));
        QCOMPARE(b, uint8_t(0));
        QCOMPARE(sent(0x09), before); // nothing sent
    }

    void replyLongerThanBuffer()
    {
        ntag215();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        const uint8_t read0[2] = {0x30, 0x00};
        uint8_t rx[8], n = sizeof(rx), bits = 0;
        QCOMPARE(m_pn->transceive(read0, 2, 0, true, rx, &n, &bits, OSR_FRAME_MS), OSR_ERROR);
        QCOMPARE(n, uint8_t(0));
    }

    void rawShortFrame()
    {
        ntag215();
        QVERIFY(m_pn->begin());
        const uint8_t wupa = 0x52;
        uint8_t rx[4], n = sizeof(rx), bits = 0;
        QCOMPARE(m_pn->transceive(&wupa, 1, 7, false, rx, &n, &bits, 100), OSR_OK);
        QCOMPARE(n, uint8_t(2));
        QCOMPARE(rx[0], uint8_t(0x44));
        QVERIFY(m_bus.chip.frames.size() > 0);
        bool sevenBits = false;
        for (const Bytes &f : m_bus.chip.frames)
            sevenBits = sevenBits || f == Bytes{0x09, 0x07, 0x52};
        QVERIFY(sevenBits);
        // Timer1 ticks at 424 kHz
        QCOMPARE(m_bus.chip.reg(0x0C), uint32_t(100 * 424));
        n = sizeof(rx);
        QCOMPARE(m_pn->transceive(&wupa, 1, 7, false, rx, &n, &bits, 1600), OSR_TIMEOUT); // READY
        QCOMPARE(m_bus.chip.reg(0x0C), uint32_t(1600 * 424));
    }

    void timeoutWithoutInterrupt()
    {
        ntag215();
        QVERIFY(m_pn->begin());
        m_bus.stuckIrq = true;
        const uint32_t before = m_bus.now;
        OsrTag t{};
        QVERIFY(!m_pn->wakeup(t));
        QVERIFY(m_bus.now - before >= 36); // 25 ms timer plus margin
    }

    void classicReadWrite()
    {
        mfc();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        QVERIFY(m_pn->mfcAuth(4, ffKey(), false, t));
        QVERIFY(m_bus.chip.crypto());
        uint8_t data[16];
        for (int i = 0; i < 16; i++)
            data[i] = uint8_t(i * 7);
        QVERIFY(m_pn->mfcWrite(5, data));
        uint8_t out[16];
        QVERIFY(m_pn->read16(5, out));
        QCOMPARE(Bytes(out, out + 16), Bytes(data, data + 16));
        QVERIFY(!m_pn->read16(8, out)); // other sector
        m_pn->mfcStop();
        QVERIFY(!m_bus.chip.crypto());
        QCOMPARE(m_bus.chip.forbidden, 0);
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
        QVERIFY(!m_bus.chip.crypto());
        m_pn->halt();
        QVERIFY(m_pn->wakeup(t));
        QVERIFY(m_pn->mfcAuth(4, ffKey(), false, t));
    }

    void classicAuthWithoutTag()
    {
        mfc();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        m_pn->field(false);
        m_pn->field(true);
        QVERIFY(!m_pn->mfcAuth(4, ffKey(), false, t)); // status 2: timeout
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
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        QVERIFY(m_pn->mfcAuth(0, ffKey(), false, t));
        const uint8_t halfWrite[2] = {0xA0, 0x00};
        QCOMPARE(int(m_pn->ack(halfWrite, 2)), answer);
    }

    void classicWriteAnswerLost() { checks::lostWriteAnswer(*m_pn, m_bus.chip); }
    void uidStartsWith88() { checks::uidStartsWith88(*m_pn, m_bus.chip); }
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

    // Long answer, started just in time
    void timerStopsWithTheAnswer()
    {
        auto tag = ntag215();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        tag->replyMs = 24;
        m_bus.chip.airMs = 3;
        uint8_t out[16];
        QVERIFY(m_pn->read16(0, out));
    }

    void muteTagEndsWithTheTimer()
    {
        QVERIFY(m_pn->begin());
        const uint8_t cmd[2] = {0x30, 0x00};
        for (int ms : {1, 25, 100, 600}) {
            uint8_t rx[18], n = sizeof(rx), bits = 0;
            const uint32_t start = m_bus.now;
            QCOMPARE(m_pn->transceive(cmd, 2, 0, true, rx, &n, &bits, uint16_t(ms)), OSR_TIMEOUT);
            QVERIFY(m_bus.now - start >= uint32_t(ms) && m_bus.now - start <= uint32_t(ms + 2));
        }
    }

    void errorFlags_data()
    {
        QTest::addColumn<int>("bit");
        QTest::newRow("data integrity") << 16;
        QTest::newRow("protocol") << 17;
    }
    void errorFlags()
    {
        QFETCH(int, bit);
        ntag215();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        m_bus.chip.nextStatus = 1u << bit;
        const uint8_t cmd[2] = {0x30, 0x00};
        uint8_t rx[18], n = sizeof(rx), bits = 0;
        QCOMPARE(m_pn->transceive(cmd, 2, 0, true, rx, &n, &bits, OSR_FRAME_MS), OSR_ERROR);
        uint8_t out[16];
        QVERIFY(m_pn->read16(0, out));
        QCOMPARE(m_bus.chip.reg(0x00) & 7, 0u); // back to Idle after a frame
    }

    void sendsOnlyInWaitTransmit()
    {
        ntag215();
        QVERIFY(m_pn->begin());
        m_bus.chip.stuckState = true;
        OsrTag t{};
        QVERIFY(!m_pn->wakeup(t));
        QCOMPARE(m_bus.chip.earlySends, 0);
    }

    void authenticationNeedsCrypto()
    {
        mfc();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        m_bus.chip.authLies = true;
        QVERIFY(!m_pn->mfcAuth(4, ffKey(), false, t));
    }

    void i15Checks_data()
    {
        QTest::addColumn<int>("check");
        QTest::newRow("both kinds of tags") << 0;
        QTest::newRow("memory") << 1;
        QTest::newRow("several tags") << 2;
        QTest::newRow("several tags, only a CRC error") << 3;
        QTest::newRow("short answers") << 4;
    }
    void i15Checks()
    {
        QFETCH(int, check);
        m_bus.chip.collisionBit = check != 3;
        if (check == 0)
            checks::i15Both(*m_pn, m_bus.chip);
        else if (check == 1)
            checks::i15Memory(*m_pn, m_bus.chip);
        else if (check == 4)
            checks::i15ShortAnswers(*m_pn, m_bus.chip);
        else
            checks::i15Several(*m_pn, m_bus.chip);
        QCOMPARE(m_bus.chip.forbidden, 0);
        QCOMPARE(m_bus.chip.earlySends, 0);
    }

    void i15Settings()
    {
        QVERIFY(m_pn->begin());
        m_pn->field(false);
        QVERIFY(m_pn->i15Field());
        QCOMPARE(m_bus.chip.txConfig, 0x0D); // Table 32
        QCOMPARE(m_bus.chip.rxConfig, 0x8D);
        QVERIFY(chipCrcOff());
        m_pn->field(false);
        m_pn->field(true);
        QCOMPARE(m_bus.chip.txConfig, 0x00);
        QVERIFY(chipCrcOff());
        // Field that never comes on
        m_pn->field(false);
        m_bus.chip.fieldBlocked = true;
        QVERIFY(!m_pn->i15Field());
        m_bus.absent = true;
        m_bus.chip.frames.clear();
        QVERIFY(!m_pn->i15Field());
    }

    void i15BadFrames()
    {
        auto v = fake::slix2();
        m_bus.chip.addTag(v);
        QVERIFY(m_pn->begin());
        QVERIFY(m_pn->i15Field());
        uint8_t rx[255], n = sizeof(rx), tx[64] = {0x02, 0x2B};
        m_bus.chip.corruptNext = true;
        QCOMPARE(m_pn->i15Frame(tx, 2, rx, &n, OSR_FRAME_MS), OSR_ERROR);
        n = sizeof(rx);
        QCOMPARE(m_pn->i15Frame(tx, 2, rx, &n, OSR_FRAME_MS), OSR_OK);
        QCOMPARE(int(n), 15);
        m_bus.chip.nextStatus = 3u << 13; // last byte incomplete
        n = sizeof(rx);
        QCOMPARE(m_pn->i15Frame(tx, 2, rx, &n, OSR_FRAME_MS), OSR_ERROR);
        const int before = sent(0x09);
        QCOMPARE(m_pn->i15Frame(tx, 63, rx, &n, OSR_FRAME_MS), OSR_ERROR); // no room for the CRC
        QCOMPARE(int(n), 0);
        QCOMPARE(m_pn->i15Frame(tx, 0, rx, &n, OSR_FRAME_MS), OSR_ERROR);
        QCOMPARE(sent(0x09), before);
    }

    void noAnswerIsNoAck()
    {
        QVERIFY(m_pn->begin());
        const uint8_t cmd[2] = {0xA0, 0x04};
        QCOMPARE(m_pn->ack(cmd, 2), int8_t(-1));
    }
};

QTEST_GUILESS_MAIN(TestPn5180)
#include "tst_pn5180.moc"

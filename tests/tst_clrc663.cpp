// CLRC663 driver against the register model
#include "fakeclrc663.h"
#include "readerchecks.h"

#include <QTest>

using fake::Bytes;

class TestClrc663 : public QObject
{
    Q_OBJECT

private:
    fake::Clrc663Bus m_bus;
    std::unique_ptr<OsrClrc663> m_rc;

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
    // CRC in software: chip CRC off both ways
    bool chipCrcOff() const
    {
        return !(m_bus.chip.regValue(0x2C) & 0x01) && !(m_bus.chip.regValue(0x2D) & 0x01);
    }
    // Table 278 with less noise, field on
    void antennaRegisters() const
    {
        const Bytes expected{0x8E, 0xD2, 0x31, 0x0A, 0x18, 0x18, 0x08, 0x21, 0x00,
                             0xC0, 0x12, 0xCF, 0x00, 0x04, 0x90, 0xCC, 0x12, 0x0A};
        for (int i = 0; i < 18; i++)
            if (i != 12) // the chip notes answers there
                QCOMPARE(int(m_bus.chip.regValue(uint8_t(0x28 + i))), int(expected[size_t(i)]));
    }

private slots:
    void init()
    {
        m_bus = fake::Clrc663Bus();
        m_rc = std::make_unique<OsrClrc663>(&m_bus);
    }

    void nextSector() { checks::nextSector(*m_rc, m_bus.chip); }

    void beginFindsTheChip()
    {
        QVERIFY(m_rc->begin());
        QCOMPARE(m_rc->version(), uint8_t(0x1A));
        QCOMPARE(m_rc->product(), uint8_t(0x01));
        QCOMPARE(m_bus.chip.rxProto, 0); // ISO 14443-A 106 kBd
        QCOMPARE(m_bus.chip.txProto, 0);
        QVERIFY(chipCrcOff());
        QVERIFY(m_bus.chip.regValue(0x02) & 0x80); // 255-byte FIFO
        QVERIFY(m_rc->fieldIsOn());
        QCOMPARE(m_bus.chip.eepromWrites, 0);
    }

    void beginVariants_data()
    {
        QTest::addColumn<int>("version");
        QTest::addColumn<int>("product");
        QTest::addColumn<bool>("found");
        QTest::newRow("CLRC66301/02") << 0x18 << 0x01 << true;
        QTest::newRow("CLRC66303") << 0x1A << 0x01 << true;
        QTest::newRow("MFRC630") << 0x1A << 0x80 << true;
        QTest::newRow("MFRC631") << 0x1A << 0xC0 << true;
        QTest::newRow("SLRC610: no 14443-A") << 0x1A << 0x20 << false;
        QTest::newRow("unknown product") << 0x1A << 0x02 << false;
        QTest::newRow("MFRC522 version") << 0x92 << 0x01 << false;
        QTest::newRow("version 19h") << 0x19 << 0x01 << false;
    }
    void beginVariants()
    {
        QFETCH(int, version);
        QFETCH(int, product);
        QFETCH(bool, found);
        m_bus.chip.version = uint8_t(version);
        m_bus.chip.product = uint8_t(product);
        QCOMPARE(m_rc->begin(), found);
        QCOMPARE(m_rc->product(), uint8_t(found ? product : 0));
        QCOMPARE(m_bus.chip.eepromWrites, 0);
    }

    // Auto search must not write into other chips
    void beginReadsOnlyUntilIdentified()
    {
        m_bus.chip.version = 0x92;
        QVERIFY(!m_rc->begin());
        QCOMPARE(m_bus.chip.writes, 0);
        QVERIFY(m_bus.now < 5);
    }

    void beginWithoutChip_data()
    {
        QTest::addColumn<int>("value");
        QTest::newRow("bus reads FF") << 0xFF;
        QTest::newRow("bus reads 00") << 0x00;
        QTest::newRow("bus reads 1A") << 0x1A; // version only, no registers
    }
    void beginWithoutChip()
    {
        QFETCH(int, value);
        m_bus.absent = true;
        m_bus.absentValue = uint8_t(value);
        QVERIFY(!m_rc->begin());
        QVERIFY(m_bus.now < 200);
    }

    void beginWithPowerDownPin()
    {
        m_bus.pdown = true;
        QVERIFY(m_rc->begin());
        m_bus.chip.version = 0x00; // never ready
        const uint32_t before = m_bus.now;
        QVERIFY(!m_rc->begin());
        QVERIFY(m_bus.now - before >= 50); // waited for start-up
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

    void severalTags_data() { checks::severalTags_data(); }
    void severalTags() { checks::severalTags(*m_rc, m_bus.chip); }
    void corruptSak() { checks::corruptSak(*m_rc, m_bus.chip); }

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
        auto tag = ntag215();
        QVERIFY(m_rc->begin());
        OsrTag t{};
        QVERIFY(m_rc->wakeup(t));
        m_rc->field(false);
        QVERIFY(!m_rc->fieldIsOn());
        QCOMPARE(tag->state, fake::Tag14A::Off);
        QVERIFY(!m_rc->wakeup(t));
        m_rc->field(true);
        QVERIFY(m_rc->fieldIsOn());
        QVERIFY(m_rc->wakeup(t));
    }

    void ntagReadWrite()
    {
        ntag215();
        QVERIFY(m_rc->begin());
        OsrTag t{};
        QVERIFY(m_rc->wakeup(t));
        const uint8_t page[4] = {0xCA, 0xFE, 0x00, 0x01};
        QVERIFY(m_rc->ulWrite(4, page));
        uint8_t out[16];
        QVERIFY(m_rc->read16(4, out));
        QCOMPARE(Bytes(out, out + 4), Bytes(page, page + 4));
        QVERIFY(!m_rc->ulWrite(0xF0, page)); // beyond the memory: NAK
        antennaRegisters();
        QVERIFY(chipCrcOff());
    }

    void ntagCommandsWithCrc()
    {
        ntag215();
        QVERIFY(m_rc->begin());
        OsrTag t{};
        QVERIFY(m_rc->wakeup(t));
        const uint8_t getVersion = 0x60;
        uint8_t rx[12], n = sizeof(rx), bits = 0;
        QCOMPARE(m_rc->transceive(&getVersion, 1, 0, true, rx, &n, &bits, OSR_FRAME_MS), OSR_OK);
        QCOMPARE(n, uint8_t(8));
        QCOMPARE(rx[6], uint8_t(0x11)); // NTAG215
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
        QVERIFY(m_rc->read16(0, out));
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
        QCOMPARE(m_rc->transceive(tx, uint8_t(len), uint8_t(bits), crc, rx, &n, &b, OSR_FRAME_MS),
                 OSR_ERROR);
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
        // T1 counts 1 ms ticks: reload 99 for 100 ms
        QCOMPARE(m_bus.chip.regValue(0x16), uint8_t(99));
        QCOMPARE(m_bus.chip.regValue(0x15), uint8_t(0));
        n = sizeof(rx);
        QCOMPARE(m_rc->transceive(&wupa, 1, 7, false, rx, &n, &bits, 1600), OSR_TIMEOUT); // READY
        QCOMPARE(n, uint8_t(0));
        QCOMPARE(m_bus.chip.regValue(0x15) << 8 | m_bus.chip.regValue(0x16), 1599);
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
        QCOMPARE(m_bus.chip.eepromWrites, 0); // keys only through LoadKey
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

    void classicAuthWithoutTag()
    {
        auto tag = mfc();
        QVERIFY(m_rc->begin());
        OsrTag t{};
        QVERIFY(m_rc->wakeup(t));
        m_rc->field(false);
        m_rc->field(true);
        const uint32_t before = m_bus.now;
        QVERIFY(!m_rc->mfcAuth(4, ffKey(), false, t));
        QVERIFY(m_bus.now - before < 40); // timer, then host guard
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

    void antennaConfiguration()
    {
        QVERIFY(m_rc->begin());
        antennaRegisters();
    }

    // Garbled transfers leave wrong settings behind
    void wrongSettingIsRepaired_data()
    {
        QTest::addColumn<int>("reg");
        for (int r : {0x09, 0x0F, 0x10, 0x11, 0x14, 0x28, 0x29, 0x2A, 0x37, 0x39, 0x4A, 0x4B, 0x5D, 0x5E})
            QTest::addRow("%02X", r) << r;
    }
    void wrongSettingIsRepaired()
    {
        QFETCH(int, reg);
        mfc();
        QVERIFY(m_rc->begin());
        const uint8_t right = m_bus.chip.regValue(uint8_t(reg));
        m_bus.chip.write(uint8_t(reg), right ^ 0x10);
        QVERIFY(!m_rc->fieldIsOn());
        m_rc->field(true);
        QVERIFY(m_rc->fieldIsOn());
        QCOMPARE(m_bus.chip.regValue(uint8_t(reg)), right);
        antennaRegisters();
        OsrTag t{};
        QVERIFY(m_rc->wakeup(t));
    }

    void lostWriteLeavesNoWrongSetting()
    {
        int failed = 0;
        for (int n = 0;; n++) {
            init();
            m_bus.lostWrite = n;
            const bool good = m_rc->begin();
            if (m_bus.lostWrite >= 0) { // nothing was lost
                QVERIFY(good);
                QCOMPARE(n, 35);
                break;
            }
            if (!good) {
                failed++; // the firmware tries again
                continue;
            }
            antennaRegisters();
            QCOMPARE(m_bus.chip.rxProto, 0);
            QCOMPARE(m_bus.chip.txProto, 0);
            QVERIFY(m_bus.chip.timerMs() > 0);
        }
        QCOMPARE(failed, 2); // reading the product ID
    }

    void lostWriteLeavesNoWrongProtocol()
    {
        for (int n = 0;; n++) {
            init();
            QVERIFY(m_rc->begin());
            m_rc->field(false);
            m_bus.lostWrite = n;
            QVERIFY(m_rc->i15Field());
            QCOMPARE(m_bus.chip.rxProto, 10);
            QCOMPARE(m_bus.chip.txProto, 10);
            if (m_bus.lostWrite >= 0) // nothing was lost
                break;
        }
    }

    // LoadProtocol with a garbled number
    void wrongProtocolIsRepaired_data()
    {
        QTest::addColumn<int>("right");
        QTest::addColumn<int>("rx");
        QTest::addColumn<int>("tx");
        const int wrong[][3] = {{0, 10, 10}, {0, 10, 0}, {0, 0, 10},  {0, 1, 0},    {0, 0, 1},   {0, 4, 0}, {0, 0, 4},
                                {10, 0, 0},  {10, 0, 10}, {10, 10, 0}, {10, 11, 10}, {10, 8, 10}, {10, 10, 8}};
        for (const auto &w : wrong)
            QTest::addRow("%d: RX %d, TX %d", w[0], w[1], w[2]) << w[0] << w[1] << w[2];
    }
    void wrongProtocolIsRepaired()
    {
        QFETCH(int, right);
        QFETCH(int, rx);
        QFETCH(int, tx);
        const auto start = [&] {
            if (right == 10)
                return m_rc->i15Field();
            m_rc->field(true);
            return m_rc->fieldIsOn();
        };
        QVERIFY(m_rc->begin());
        QVERIFY(start());
        m_bus.chip.loadProtocol(rx, tx);
        QVERIFY(!m_rc->fieldIsOn());
        QVERIFY(start());
        QCOMPARE(m_bus.chip.rxProto, right);
        QCOMPARE(m_bus.chip.txProto, right);
    }

    // The chip notes every answer in a register
    void answerKeepsTheField()
    {
        mfc();
        QVERIFY(m_rc->begin());
        OsrTag t{};
        QVERIFY(m_rc->wakeup(t));
        QVERIFY(m_bus.chip.regValue(0x34) != 0);
        QVERIFY(m_rc->fieldIsOn());
        m_bus.chip.setTag(nullptr);
        m_bus.chip.addTag(fake::slix2());
        QVERIFY(m_rc->i15Field());
        OsrI15Tag found[2];
        QCOMPARE(int(osrI15Inventory(*m_rc, found, 2)), 1);
        QVERIFY(m_bus.chip.regValue(0x34) != 0);
        QVERIFY(m_rc->fieldIsOn());
    }

    void lostFieldOff()
    {
        QVERIFY(m_rc->begin());
        m_bus.lostWrite = 0;
        m_rc->field(false);
        QVERIFY(!m_bus.chip.antenna());
    }

    void wrongReadKeepsTheField()
    {
        QVERIFY(m_rc->begin());
        for (int n = 0; n < 26; n++) {
            m_bus.badRead = n;
            QVERIFY(m_rc->fieldIsOn());
        }
    }

    // The chip's timer ends the wait
    void muteTagEndsWithTheTimer()
    {
        QVERIFY(m_rc->begin());
        const uint8_t cmd[2] = {0x30, 0x00};
        for (int ms : {1, 25, 100, 600}) {
            uint8_t rx[18], n = sizeof(rx), bits = 0;
            const uint32_t start = m_bus.now;
            QCOMPARE(m_rc->transceive(cmd, 2, 0, true, rx, &n, &bits, uint16_t(ms)), OSR_TIMEOUT);
            QVERIFY(m_bus.now - start >= uint32_t(ms));
            QVERIFY2(m_bus.now - start <= uint32_t(ms + 2), qPrintable(QString::number(m_bus.now - start)));
        }
    }

    // ErrIRQ before RxIRQ (data sheet 8.1)
    void errorBeforeEndOfFrame()
    {
        m_bus.chip.errFirst = true;
        m_bus.chip.addTag(std::make_shared<fake::Tag14A>(Bytes{0x11, 0x00, 0x22, 0x33}, 0x0004, 0x08));
        m_bus.chip.addTag(std::make_shared<fake::Tag14A>(Bytes{0x11, 0x08, 0x22, 0x33}, 0x0004, 0x08));
        QVERIFY(m_rc->begin());
        OsrTag t{};
        QVERIFY(!m_rc->wakeup(t));
        QVERIFY(m_rc->several());
        // Any other error stays one
        ntag215();
        QVERIFY(m_rc->wakeup(t));
        m_bus.chip.nextError = 0x01;
        uint8_t rx[18], n = sizeof(rx), bits = 0;
        const uint8_t cmd[2] = {0x30, 0x00};
        QCOMPARE(m_rc->transceive(cmd, 2, 0, true, rx, &n, &bits, OSR_FRAME_MS), OSR_ERROR);
    }

    void errorRegister_data()
    {
        QTest::addColumn<int>("bits");
        QTest::newRow("IntegErr") << 0x01;
        QTest::newRow("ProtErr") << 0x02;
        QTest::newRow("NoDataErr") << 0x08;
        QTest::newRow("FIFOOvl") << 0x20;
        QTest::newRow("FIFOWrErr") << 0x40;
    }
    void errorRegister()
    {
        QFETCH(int, bits);
        ntag215();
        QVERIFY(m_rc->begin());
        OsrTag t{};
        QVERIFY(m_rc->wakeup(t));
        m_bus.chip.nextError = uint8_t(bits);
        const uint8_t cmd[2] = {0x30, 0x00};
        uint8_t rx[18], n = sizeof(rx), rxBits = 0;
        QCOMPARE(m_rc->transceive(cmd, 2, 0, true, rx, &n, &rxBits, OSR_FRAME_MS), OSR_ERROR);
        uint8_t out[16];
        QVERIFY(m_rc->read16(0, out));
        if (bits != 0x02)
            return;
        mfc();
        QVERIFY(m_rc->wakeup(t));
        m_bus.chip.nextError = uint8_t(bits);
        QVERIFY(!m_rc->mfcAuth(4, ffKey(), false, t));
    }

    void collisionWithoutPosition()
    {
        m_bus.chip.noCollPos = true;
        m_bus.chip.addTag(std::make_shared<fake::Tag14A>(Bytes{0x10, 0x00, 0x22, 0x33}, 0x0004, 0x08));
        m_bus.chip.addTag(std::make_shared<fake::Tag14A>(Bytes{0x11, 0x00, 0x22, 0x33}, 0x0004, 0x08));
        QVERIFY(m_rc->begin());
        OsrTag t{};
        QVERIFY(!m_rc->wakeup(t));
        QVERIFY(m_rc->several());
    }

    // The FIFO holds an answer too long
    void leftoversAreFlushed()
    {
        ntag215();
        QVERIFY(m_rc->begin());
        OsrTag t{};
        QVERIFY(m_rc->wakeup(t));
        const uint8_t cmd[2] = {0x30, 0x00};
        uint8_t rx[4], n = sizeof(rx), bits = 0;
        QCOMPARE(m_rc->transceive(cmd, 2, 0, true, rx, &n, &bits, OSR_FRAME_MS), OSR_ERROR);
        uint8_t out[16];
        QVERIFY(m_rc->read16(0, out));
        QCOMPARE(out[0], uint8_t(0x04));
    }

    void i15Checks_data()
    {
        QTest::addColumn<int>("check");
        QTest::addColumn<bool>("crcDropped");
        QTest::addColumn<bool>("collisionBit");
        QTest::newRow("both kinds of tags") << 0 << false << true;
        QTest::newRow("memory") << 1 << false << true;
        QTest::newRow("memory, chip drops the CRC") << 1 << true << true;
        QTest::newRow("several tags") << 2 << false << true;
        QTest::newRow("several tags, only a CRC error") << 2 << false << false;
        QTest::newRow("several tags, one drowns the others") << 4 << false << true;
        QTest::newRow("short answers") << 3 << false << true;
    }
    void i15Checks()
    {
        QFETCH(int, check);
        QFETCH(bool, crcDropped);
        QFETCH(bool, collisionBit);
        m_bus.chip.crcDropped = crcDropped;
        m_bus.chip.collisionBit = collisionBit;
        if (check == 0)
            checks::i15Both(*m_rc, m_bus.chip);
        else if (check == 1)
            checks::i15Memory(*m_rc, m_bus.chip);
        else if (check == 2)
            checks::i15Several(*m_rc, m_bus.chip);
        else if (check == 4) {
            m_bus.chip.v.firstDrowns = true;
            checks::i15Several(*m_rc, m_bus.chip);
        }
        else
            checks::i15ShortAnswers(*m_rc, m_bus.chip);
        QCOMPARE(m_bus.chip.eepromWrites, 0);
    }

    // Not on MFRC630 and MFRC631
    void i15NeedsTheClrc663_data()
    {
        QTest::addColumn<int>("version");
        QTest::addColumn<int>("product");
        QTest::addColumn<bool>("able");
        QTest::newRow("CLRC66301/02") << 0x18 << 0x01 << true;
        QTest::newRow("CLRC66303") << 0x1A << 0x01 << true;
        QTest::newRow("MFRC630") << 0x1A << 0x80 << false;
        QTest::newRow("MFRC631") << 0x1A << 0xC0 << false;
    }
    void i15NeedsTheClrc663()
    {
        QFETCH(int, version);
        QFETCH(int, product);
        QFETCH(bool, able);
        m_bus.chip.version = uint8_t(version);
        m_bus.chip.product = uint8_t(product);
        QVERIFY(!m_rc->i15()); // not identified yet
        QVERIFY(m_rc->begin());
        QCOMPARE(m_rc->i15(), able);
        QCOMPARE(m_rc->i15Field(), able);
        QCOMPARE(m_bus.chip.rxProto, able ? 10 : 0);
        m_bus.chip.version = 0x92;
        QVERIFY(!m_rc->begin());
        QVERIFY(!m_rc->i15());
    }

    void i15Settings()
    {
        mfc();
        QVERIFY(m_rc->begin());
        OsrTag t{};
        QVERIFY(m_rc->wakeup(t));
        QVERIFY(m_rc->mfcAuth(4, ffKey(), false, t));
        m_rc->field(false);
        QVERIFY(m_rc->i15Field());
        QVERIFY(m_rc->fieldIsOn());
        QVERIFY(!m_bus.chip.crypto());
        QCOMPARE(m_bus.chip.rxProto, 10); // Tables 47, 48
        QCOMPARE(m_bus.chip.txProto, 10);
        // Table 288 with the measured receiver, without chip CRC
        const Bytes expected{0x89, 0x10, 0x09, 0x0A, 0x7A, 0xFA, 0x08, 0x00, 0x00,
                             0x88, 0xA9, 0x0F, 0x00, 0x02, 0x9C, 0xC4, 0x13, 0x02};
        for (int i = 0; i < 18; i++)
            QCOMPARE(int(m_bus.chip.regValue(uint8_t(0x28 + i))), int(expected[size_t(i)]));
        QVERIFY(chipCrcOff());
        m_rc->field(false);
        QVERIFY(!m_rc->fieldIsOn());
        m_rc->field(true);
        QCOMPARE(m_bus.chip.rxProto, 0);
        antennaRegisters();
        QVERIFY(m_rc->wakeup(t));
    }

    void i15FieldFails()
    {
        QVERIFY(m_rc->begin());
        m_rc->field(false);
        m_bus.chip.stuckLoad = true;
        const uint32_t before = m_bus.now;
        QVERIFY(!m_rc->i15Field());
        QVERIFY(!m_rc->fieldIsOn());
        m_rc->field(true); // wrong protocol: field stays off
        QVERIFY(!m_rc->fieldIsOn());
        QVERIFY(m_bus.now - before < 50);
        QVERIFY(!m_rc->begin());
        m_bus.chip.stuckLoad = false;
        QVERIFY(m_rc->begin());
        m_bus.absent = true;
        QVERIFY(!m_rc->i15Field());
    }

    void i15BadFrames()
    {
        auto v = fake::slix2();
        m_bus.chip.addTag(v);
        QVERIFY(m_rc->begin());
        QVERIFY(m_rc->i15Field());
        uint8_t rx[255], n = sizeof(rx), tx[64] = {0x02, 0x2B};
        m_bus.chip.corruptNext = true;
        QCOMPARE(m_rc->i15Frame(tx, 2, rx, &n, OSR_FRAME_MS), OSR_ERROR);
        n = sizeof(rx);
        QCOMPARE(m_rc->i15Frame(tx, 2, rx, &n, OSR_FRAME_MS), OSR_OK);
        QCOMPARE(int(n), 15);
        // Buffer with room for the CRC, without
        n = 17;
        QCOMPARE(m_rc->i15Frame(tx, 2, rx, &n, OSR_FRAME_MS), OSR_OK);
        QCOMPARE(int(n), 15);
        n = 16;
        QCOMPARE(m_rc->i15Frame(tx, 2, rx, &n, OSR_FRAME_MS), OSR_ERROR);
        for (int bits : {0x01, 0x08, 0x20, 0x40}) {
            m_bus.chip.nextError = uint8_t(bits);
            n = sizeof(rx);
            QCOMPARE(m_rc->i15Frame(tx, 2, rx, &n, OSR_FRAME_MS), OSR_ERROR);
        }
        // ProtErr comes with every answer: the CRC decides
        QVERIFY(m_bus.chip.regValue(0x0A) & 0x02);
        m_bus.chip.nextError = 0x02;
        m_bus.chip.corruptNext = true;
        n = sizeof(rx);
        QCOMPARE(m_rc->i15Frame(tx, 2, rx, &n, OSR_FRAME_MS), OSR_ERROR);
        m_bus.chip.lastBits = 3; // last byte incomplete
        n = sizeof(rx);
        QCOMPARE(m_rc->i15Frame(tx, 2, rx, &n, OSR_FRAME_MS), OSR_ERROR);
        const int before = m_bus.chip.frames;
        n = sizeof(rx);
        QCOMPARE(m_rc->i15Frame(tx, 63, rx, &n, OSR_FRAME_MS), OSR_ERROR); // no room for the CRC
        QCOMPARE(int(n), 0);
        n = sizeof(rx);
        QCOMPARE(m_rc->i15Frame(tx, 0, rx, &n, OSR_FRAME_MS), OSR_ERROR);
        QCOMPARE(int(n), 0);
        QCOMPARE(m_bus.chip.frames, before);
    }

    // Longest answer: 77 ms on the air
    void i15Times()
    {
        auto v = fake::slix2();
        m_bus.chip.addTag(v);
        QVERIFY(m_rc->begin());
        QVERIFY(m_rc->i15Field());
        uint8_t rx[255], n = sizeof(rx);
        const uint8_t read[3] = {0x23, 0, 49};
        uint32_t start = m_bus.now;
        QCOMPARE(osrI15Request(*m_rc, v->uid.data(), read, 3, true, rx, &n), OSR_OK);
        QCOMPARE(int(n), 251);
        QVERIFY(m_bus.now - start >= 76);
        // 252 bytes of data
        v->blocks.assign(63, Bytes(4, 0x5A));
        const uint8_t full[3] = {0x23, 0, 62};
        n = sizeof(rx);
        QCOMPARE(osrI15Request(*m_rc, v->uid.data(), full, 3, false, rx, &n), OSR_OK);
        QCOMPARE(int(n), 253);
        // Mute tag: the chip's timer ends it
        v->gone = true;
        start = m_bus.now;
        n = sizeof(rx);
        QCOMPARE(osrI15Request(*m_rc, v->uid.data(), full, 3, false, rx, &n), OSR_TIMEOUT);
        QVERIFY(m_bus.now - start >= OSR_FRAME_MS);
        QVERIFY(m_bus.now - start <= OSR_FRAME_MS + 7);
        // No interrupt at all: the host's limit
        m_bus.stuckIrq = true;
        start = m_bus.now;
        n = sizeof(rx);
        QCOMPARE(osrI15Request(*m_rc, v->uid.data(), full, 3, false, rx, &n), OSR_TIMEOUT);
        QVERIFY(m_bus.now - start < 200);
    }

    void noAnswerIsNoAck()
    {
        QVERIFY(m_rc->begin());
        const uint8_t cmd[2] = {0xA0, 0x04};
        QCOMPARE(m_rc->ack(cmd, 2), int8_t(-1));
    }
};

QTEST_GUILESS_MAIN(TestClrc663)
#include "tst_clrc663.moc"

// PN7150/PN7160 NCI driver against the NCI model
#include "fakepn71xx.h"
#include "readerchecks.h"

#include <QTest>

using fake::Bytes;

class TestPn71xx : public QObject
{
    Q_OBJECT

private:
    fake::Pn71xxBus m_bus;
    std::unique_ptr<OsrPn71xx> m_pn;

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
    int sent(const Bytes &prefix) const
    {
        int n = 0;
        for (const Bytes &p : m_bus.chip.sent)
            n += p.size() >= prefix.size() && std::equal(prefix.begin(), prefix.end(), p.begin());
        return n;
    }
    // Both chips for the tests that follow
    static void chips()
    {
        QTest::addColumn<bool>("nci2");
        QTest::newRow("PN7150, NCI 1.0") << false;
        QTest::newRow("PN7160, NCI 2.0") << true;
    }
    void useChip()
    {
        QFETCH(bool, nci2);
        m_bus.chip.nci2 = nci2;
        if (nci2) {
            m_bus.chip.fwMinor = 0x05;
            m_bus.chip.ackStatus = 0x14; // short frame status
        }
    }

private slots:
    void init()
    {
        m_bus = fake::Pn71xxBus();
        m_pn = std::make_unique<OsrPn71xx>(&m_bus);
    }
    // Transport and EEPROM rules, in every test
    void cleanup()
    {
        QCOMPARE(m_bus.chip.eepromWrites, 0);   // no CORE_SET_CONFIG
        QCOMPARE(m_bus.chip.configResets, 0);   // reset keeps the configuration
        QCOMPARE(m_bus.chip.writesWhileIrq, 0); // UM10936 3.4
        QCOMPARE(m_bus.chip.creditViolations, 0);
        QCOMPARE(m_bus.chip.incomplete, 0);
        QCOMPARE(m_bus.chip.unknownCommands, 0);
        QCOMPARE(m_bus.chip.idleReads, 0);      // never read without IRQ
    }

    void beginFindsTheChip_data() { chips(); }
    void beginFindsTheChip()
    {
        useChip();
        QFETCH(bool, nci2);
        QVERIFY(m_pn->begin());
        QCOMPARE(m_pn->model(), uint8_t(nci2 ? 0x61 : 0x50));
        QCOMPARE(m_pn->version(), uint8_t(nci2 ? 0x05 : 0xA0));
        QCOMPARE(m_pn->raw(), uint8_t(0)); // NCI has no raw frames
        QCOMPARE(m_bus.resets, 1);         // VEN pulse first
        QCOMPARE(m_bus.chip.sent.front(), (Bytes{0x20, 0x00, 0x01, 0x00}));
        QCOMPARE(sent({0x21, 0x00, 0x0A, 0x03, 0x02, 0x01, 0x01, 0x04, 0x01, 0x01, 0x80, 0x01, 0x80}), 1);
        QCOMPARE(m_bus.chip.state, fake::Pn71xx::Discovery);
        QVERIFY(m_pn->fieldIsOn());
    }

    void beginRejects_data()
    {
        QTest::addColumn<bool>("nci2");
        QTest::addColumn<int>("id");
        QTest::newRow("PN7120: ROM 08") << false << 0x08;
        QTest::newRow("NCI 2.0, unknown model") << true << 0x62;
    }
    void beginRejects()
    {
        QFETCH(bool, nci2);
        QFETCH(int, id);
        m_bus.chip.nci2 = nci2;
        m_bus.chip.rom = uint8_t(id);
        m_bus.chip.modelId = uint8_t(id);
        QVERIFY(!m_pn->begin());
        QCOMPARE(m_pn->model(), uint8_t(0));
        QCOMPARE(sent({0x21}), 0); // no RF command
    }

    void pn7161()
    {
        m_bus.chip.nci2 = true;
        m_bus.chip.modelId = 0x71;
        QVERIFY(m_pn->begin());
        QCOMPARE(m_pn->model(), uint8_t(0x71));
    }

    void beginWithoutChip_data()
    {
        QTest::addColumn<bool>("irqHigh");
        QTest::newRow("IRQ low") << false;
        QTest::newRow("IRQ floating high") << true;
    }
    void beginWithoutChip()
    {
        QFETCH(bool, irqHigh);
        m_bus.absent = true;
        m_bus.floatingIrq = irqHigh;
        QVERIFY(!m_pn->begin());
        QVERIFY(m_bus.now < 10); // address NACK: no waiting
        OsrTag t{};
        QVERIFY(!m_pn->wakeup(t));
    }

    // Left over from the probes of other chips
    void beginDrainsPendingPackets()
    {
        m_bus.ven = false; // no hard reset possible
        m_bus.chip.hardReset();
        m_bus.chip.push({0x40, 0x04, 0x01, 0x05});
        m_bus.chip.push({0x60, 0x07, 0x01, 0x05});
        QVERIFY(m_pn->begin());
    }

    void nackedWriteIsRepeated()
    {
        ntag215();
        m_bus.nackWrites = 1;
        QVERIFY(m_pn->begin());
        QCOMPARE(sent({0x20, 0x00}), 1); // the first try never reached the chip
        m_bus.nackWrites = 2; // twice in a row: given up
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        uint8_t out[16];
        QVERIFY(!m_pn->read16(4, out));
    }

    void unusablePacketsAreSkipped()
    {
        ntag215();
        QVERIFY(m_pn->begin());
        Bytes big{0x6F, 0x10, 0xC8};
        big.resize(3 + 200, 0xAA);
        m_bus.chip.push(big);                              // longer than the buffer
        m_bus.chip.push({0x71, 0x05, 0x02, 0x00, 0x00});   // segmented
        m_bus.chip.push({0xE0, 0x00, 0x01, 0x00});         // RFU type
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        QCOMPARE(t.uidLen, uint8_t(7));
    }

    void noTagWaitsForTheFirstPollOnce()
    {
        QVERIFY(m_pn->begin());
        OsrTag t{};
        uint32_t before = m_bus.now;
        QVERIFY(!m_pn->wakeup(t));
        const uint32_t first = m_bus.now - before;
        QVERIFY2(first >= 1000 && first <= 1100, qPrintable(QString::number(first))); // period 1 s
        before = m_bus.now;
        QVERIFY(!m_pn->wakeup(t));
        QVERIFY(m_bus.now - before < 5); // later calls only look at IRQ
    }

    void periodIsReadFromTheChip_data()
    {
        QTest::addColumn<int>("period");
        QTest::addColumn<int>("waited");
        QTest::newRow("300 ms") << 300 << 350;
        QTest::newRow("not readable: 1 s") << -1 << 1050;
        QTest::newRow("capped at 3 s") << 9000 << 3050;
    }
    void periodIsReadFromTheChip()
    {
        QFETCH(int, period);
        QFETCH(int, waited);
        m_bus.chip.totalDuration = period;
        QVERIFY(m_pn->begin());
        OsrTag t{};
        const uint32_t before = m_bus.now;
        QVERIFY(!m_pn->wakeup(t));
        QVERIFY2(qAbs(int(m_bus.now - before) - waited) <= 5, qPrintable(QString::number(m_bus.now - before)));
    }

    void wakeupNtag_data() { chips(); }
    void wakeupNtag()
    {
        useChip();
        ntag215();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        QCOMPARE(Bytes(t.uid, t.uid + t.uidLen), (Bytes{0x04, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66}));
        QCOMPARE(t.atqa[0], uint8_t(0x44)); // as on air
        QCOMPARE(t.atqa[1], uint8_t(0x00));
        QCOMPARE(t.sak, uint8_t(0x00));
    }

    void wakeupClassicAndTenByteUid()
    {
        mfc();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        QCOMPARE(Bytes(t.uid, t.uid + t.uidLen), (Bytes{0xDE, 0xAD, 0xBE, 0xEF}));
        QCOMPARE(t.atqa[0], uint8_t(0x04));
        QCOMPARE(t.sak, uint8_t(0x08));
        const Bytes uid{1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
        m_bus.chip.setTag(std::make_shared<fake::Tag14A>(uid, 0x0084, 0x20)); // ISO-DEP: Frame RF
        m_pn->field(false);
        m_pn->field(true);
        QVERIFY(m_pn->wakeup(t));
        QCOMPARE(Bytes(t.uid, t.uid + t.uidLen), uid);
        QCOMPARE(t.sak, uint8_t(0x20));
    }

    void firstPollComesLate()
    {
        ntag215();
        m_bus.chip.firstPollMs = 400;
        QVERIFY(m_pn->begin());
        OsrTag t{};
        const uint32_t before = m_bus.now;
        QVERIFY(m_pn->wakeup(t));
        QVERIFY(m_bus.now - before >= 400 && m_bus.now - before < 450);
    }

    // An old notification is no proof of presence
    void tagPlacedLaterIsChecked()
    {
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(!m_pn->wakeup(t));
        auto tag = ntag215();
        m_bus.now += 5000;
        const int selects = sent({0x21, 0x04});
        QVERIFY(m_pn->wakeup(t));
        QCOMPARE(sent({0x21, 0x04}), selects + 1); // sleep, select again
        QCOMPARE(tag->state, fake::Tag14A::Active);
        // Placed and removed again before the next call
        m_pn->field(false);
        m_pn->field(true);
        m_bus.now += 1100; // activation notification waits in the chip
        QVERIFY(m_bus.chip.irq(m_bus.now));
        m_bus.chip.setTag(nullptr);
        m_bus.now += 5000;
        QVERIFY(!m_pn->wakeup(t));
    }

    void usedActivationIsRenewed_data() { chips(); }
    void usedActivationIsRenewed()
    {
        useChip();
        auto tag = ntag215();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        const int selects = sent({0x21, 0x04});
        QVERIFY(m_pn->wakeup(t)); // unused and recent: no traffic
        QCOMPARE(sent({0x21, 0x04}), selects);
        uint8_t out[16];
        QVERIFY(m_pn->read16(4, out));
        QVERIFY(m_pn->wakeup(t));
        QCOMPARE(sent({0x21, 0x06, 0x01, 0x01}), 1); // RF_DEACTIVATE(Sleep)
        QCOMPARE(sent({0x21, 0x04}), selects + 1);
        QCOMPARE(tag->state, fake::Tag14A::Active);
        // PN7160: host halts the tag before sleep
        QFETCH(bool, nci2);
        QCOMPARE(sent({0x00, 0x00, 0x02, 0x50, 0x00}), nci2 ? 1 : 0);
    }

    void pn7160AckStatus()
    {
        ntag215();
        m_bus.chip.ackStatus = 0x14; // only the PN7160 may send it
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        const uint8_t page[4] = {1, 2, 3, 4};
        QVERIFY(!m_pn->ulWrite(4, page));
    }

    void classicReactivation_data() { chips(); }
    void classicReactivation()
    {
        useChip();
        QFETCH(bool, nci2);
        auto tag = mfc();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        QVERIFY(m_pn->mfcAuth(4, ffKey(), false, t));
        uint8_t out[16];
        QVERIFY(m_pn->read16(4, out));
        QVERIFY(m_pn->wakeup(t));
        QCOMPARE(sent({0x00, 0x00, 0x03, 0x10, 0x50, 0x00}), nci2 ? 1 : 0); // HLTA through XCHG_DATA
        QVERIFY(m_pn->mfcAuth(8, ffKey(), false, t));
        QVERIFY(m_pn->read16(8, out));
    }

    void tagRemovedAndBack()
    {
        auto tag = ntag215();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        m_bus.chip.setTag(nullptr);
        uint8_t out[16];
        QVERIFY(!m_pn->read16(4, out));
        QVERIFY(!m_pn->wakeup(t)); // select fails: new discovery
        QCOMPARE(m_bus.chip.state, fake::Pn71xx::Discovery);
        m_bus.chip.setTag(tag);
        QVERIFY(m_pn->wakeup(t));
        QCOMPARE(t.uidLen, uint8_t(7));
    }

    // Several tags: T2T and Classic first
    void severalTags()
    {
        m_bus.chip.setTag(nullptr);
        m_bus.chip.addTag(std::make_shared<fake::Tag14A>(Bytes{9, 8, 7, 6}, 0x0004, 0x20)); // ISO-DEP
        auto classic = std::make_shared<fake::Mfc1k>(Bytes{0xDE, 0xAD, 0xBE, 0xEF}, false);
        m_bus.chip.addTag(classic);
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        QCOMPARE(Bytes(t.uid, t.uid + t.uidLen), (Bytes{0xDE, 0xAD, 0xBE, 0xEF}));
        QCOMPARE(sent({0x21, 0x04, 0x03, 0x02, 0x80, 0x80}), 1); // ID 2, MIFARE Classic, TAG-CMD
        QVERIFY(m_pn->mfcAuth(4, ffKey(), false, t));
    }

    void haltThenWakeup()
    {
        auto tag = ntag215();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        m_pn->halt();
        QCOMPARE(tag->state, fake::Tag14A::Halt);
        QCOMPARE(m_bus.chip.state, fake::Pn71xx::HostSelect);
        QVERIFY(m_pn->wakeup(t));
        QCOMPARE(tag->state, fake::Tag14A::Active);
    }

    void fieldOffAndOn()
    {
        auto tag = ntag215();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        m_pn->field(false);
        QVERIFY(!m_pn->fieldIsOn());
        QCOMPARE(tag->state, fake::Tag14A::Off);
        QCOMPARE(m_bus.chip.state, fake::Pn71xx::Idle);
        QVERIFY(!m_pn->wakeup(t));
        uint8_t out[16];
        QVERIFY(!m_pn->read16(4, out));
        m_pn->field(true);
        QVERIFY(m_pn->fieldIsOn());
        QVERIFY(m_pn->wakeup(t));
    }

    void ntagReadWrite_data() { chips(); }
    void ntagReadWrite()
    {
        useChip();
        ntag215();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        const uint8_t page[4] = {0xCA, 0xFE, 0x00, 0x01};
        QVERIFY(m_pn->ulWrite(4, page));
        uint8_t out[16];
        QVERIFY(m_pn->read16(4, out));
        QCOMPARE(Bytes(out, out + 4), Bytes(page, page + 4));
        QVERIFY(!m_pn->ulWrite(0xF0, page)); // beyond the memory: NAK
        QCOMPARE(sent({0x00, 0x00, 0x06, 0xA2, 0x04, 0xCA, 0xFE, 0x00, 0x01}), 1); // no CRC from the host
    }

    void transceiveWithCrc()
    {
        ntag215();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        const uint8_t getVersion = 0x60;
        uint8_t rx[20], n = sizeof(rx), bits = 9;
        QCOMPARE(m_pn->transceive(&getVersion, 1, 0, true, rx, &n, &bits, OSR_FRAME_MS), OSR_OK);
        QCOMPARE(n, uint8_t(8));
        QCOMPARE(bits, uint8_t(0));
        QCOMPARE(rx[6], uint8_t(0x11)); // NTAG215
        const uint8_t write[6] = {0xA2, 0x05, 1, 2, 3, 4};
        n = sizeof(rx);
        QCOMPARE(m_pn->transceive(write, 6, 0, true, rx, &n, &bits, OSR_FRAME_MS), OSR_OK);
        QCOMPARE(n, uint8_t(1)); // 4-bit ACK
        QCOMPARE(bits, uint8_t(4));
        QCOMPARE(rx[0], uint8_t(0x0A));
    }

    // raw with crc:true arrives with CRC_A appended
    void frameWithOwnCrc()
    {
        ntag215();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        uint8_t tx[4] = {0x30, 0x04};
        osrCrcA(tx, 2, tx + 2);
        uint8_t rx[20], n = sizeof(rx), bits = 0;
        QCOMPARE(m_pn->transceive(tx, 4, 0, false, rx, &n, &bits, OSR_FRAME_MS), OSR_OK);
        QCOMPARE(n, uint8_t(18)); // CRC_A put back for the caller
        uint8_t c[2];
        osrCrcA(rx, 16, c);
        QCOMPARE(rx[16], c[0]);
        QCOMPARE(rx[17], c[1]);
        QCOMPARE(sent({0x00, 0x00, 0x02, 0x30, 0x04}), 1); // sent without it
        n = 17; // no room for the CRC
        QCOMPARE(m_pn->transceive(tx, 4, 0, false, rx, &n, &bits, OSR_FRAME_MS), OSR_ERROR);
    }

    void unsupportedFrames_data()
    {
        QTest::addColumn<Bytes>("tx");
        QTest::addColumn<int>("bits");
        QTest::addColumn<bool>("crc");
        QTest::newRow("empty") << Bytes{} << 0 << true;
        QTest::newRow("7 bits") << Bytes{0x52} << 7 << false;
        QTest::newRow("7 bits, CRC asked") << Bytes{0x52} << 7 << true;
        QTest::newRow("without CRC") << Bytes{0x30, 0x04} << 0 << false;
        QTest::newRow("wrong CRC at the end") << Bytes{0x30, 0x04, 0x00, 0x00} << 0 << false;
        QTest::newRow("too long") << Bytes(29, 0x00) << 0 << true;
    }
    void unsupportedFrames()
    {
        QFETCH(Bytes, tx);
        QFETCH(int, bits);
        QFETCH(bool, crc);
        ntag215();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        const int packets = int(m_bus.chip.sent.size());
        uint8_t rx[8], n = sizeof(rx), b = 9;
        tx.resize(qMax<size_t>(tx.size(), 1));
        QCOMPARE(m_pn->transceive(tx.data(), uint8_t(QTest::currentDataTag() == QByteArray("empty") ? 0 : tx.size()),
                                  uint8_t(bits), crc, rx, &n, &b, OSR_FRAME_MS),
                 OSR_ERROR);
        QCOMPARE(n, uint8_t(0));
        QCOMPARE(b, uint8_t(0));
        QCOMPARE(int(m_bus.chip.sent.size()), packets); // nothing sent
    }

    void badCrcInReply()
    {
        ntag215();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        m_bus.chip.corruptNext = true; // status 02: frame corrupted
        uint8_t out[16];
        QVERIFY(!m_pn->read16(0, out));
        QVERIFY(m_pn->read16(0, out));
    }

    void muteTag_data()
    {
        QTest::addColumn<bool>("credit");
        QTest::addColumn<bool>("notification");
        QTest::newRow("credit comes back") << true << false;
        QTest::newRow("no credit either") << false << false;
        QTest::newRow("error notification") << true << true;
    }
    void muteTag()
    {
        QFETCH(bool, credit);
        QFETCH(bool, notification);
        ntag215();
        m_bus.chip.creditOnMute = credit;
        m_bus.chip.muteNotification = notification;
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        const uint8_t unknown = 0x99;
        uint8_t rx[4], n = sizeof(rx), bits = 0;
        const uint32_t before = m_bus.now;
        QCOMPARE(m_pn->transceive(&unknown, 1, 0, true, rx, &n, &bits, OSR_FRAME_MS), OSR_TIMEOUT);
        if (notification)
            QVERIFY(m_bus.now - before < 5); // status B2 ends the wait
        else
            QVERIFY(m_bus.now - before >= OSR_FRAME_MS); // the host times out, the chip is mute
        if (!credit) { // nothing more may be sent on this activation
            const int packets = int(m_bus.chip.sent.size());
            n = sizeof(rx);
            QCOMPARE(m_pn->transceive(&unknown, 1, 0, true, rx, &n, &bits, OSR_FRAME_MS), OSR_ERROR);
            QCOMPARE(int(m_bus.chip.sent.size()), packets);
        }
        QVERIFY(m_pn->wakeup(t)); // new activation, new credit
        uint8_t out[16];
        QVERIFY(m_pn->read16(4, out));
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

    void classicReadWrite_data() { chips(); }
    void classicReadWrite()
    {
        useChip();
        mfc();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        QVERIFY(m_pn->mfcAuth(4, ffKey(), false, t));
        // Sector 1, key A in the request
        QCOMPARE(sent({0x00, 0x00, 0x09, 0x40, 0x01, 0x10, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}), 1);
        uint8_t data[16];
        for (int i = 0; i < 16; i++)
            data[i] = uint8_t(i * 3);
        QVERIFY(m_pn->mfcWrite(5, data));
        QCOMPARE(sent({0x00, 0x00, 0x03, 0x10, 0xA0, 0x05}), 1); // XCHG_DATA, no CRC
        uint8_t out[16];
        QVERIFY(m_pn->read16(5, out));
        QCOMPARE(Bytes(out, out + 16), Bytes(data, data + 16));
        QVERIFY(!m_pn->read16(8, out)); // other sector
    }

    void classicKeyBAndSectorNumbers()
    {
        mfc();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        QVERIFY(m_pn->mfcAuth(63, ffKey(), true, t));
        QCOMPARE(sent({0x00, 0x00, 0x09, 0x40, 0x0F, 0x90}), 1); // sector 15, key B
        // 4K: sectors 32-39 have 16 blocks
        QVERIFY(m_pn->wakeup(t));
        QVERIFY(!m_pn->mfcAuth(128, ffKey(), false, t)); // the 1K tag has no such block
        QCOMPARE(sent({0x00, 0x00, 0x09, 0x40, 0x20, 0x10}), 1);
        QVERIFY(m_pn->wakeup(t));
        QVERIFY(!m_pn->mfcAuth(255, ffKey(), false, t));
        QCOMPARE(sent({0x00, 0x00, 0x09, 0x40, 0x27, 0x10}), 1);
    }

    void classicWrongKey()
    {
        auto tag = mfc();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        const uint8_t key[6] = {1, 2, 3, 4, 5, 6};
        QVERIFY(!m_pn->mfcAuth(4, key, false, t)); // status 03
        QCOMPARE(tag->authFails, 1);
        m_pn->halt();
        QVERIFY(m_pn->wakeup(t)); // the tag answers again
        QVERIFY(m_pn->mfcAuth(4, ffKey(), false, t));
    }

    // Crypto1 ends only with a new activation
    void everyDriver_data()
    {
        QTest::addColumn<bool>("nci2");
        QTest::addColumn<int>("check");
        const char *const names[] = {"key A and key B", "7-byte UID", "wakeup in a session"};
        for (int i = 0; i < 6; i++)
            QTest::addRow("%s, %s", i / 3 ? "PN7160" : "PN7150", names[i % 3]) << (i / 3 == 1) << i % 3;
    }
    void everyDriver()
    {
        QFETCH(int, check);
        useChip();
        if (check == 0)
            checks::classicKeys(*m_pn, m_bus.chip);
        else if (check == 1)
            checks::classicSevenByteUid(*m_pn, m_bus.chip);
        else
            checks::wakeupInSession(*m_pn, m_bus.chip);
    }

    // CORE_RESET_NTF without a command: watchdog, temperature
    void chipRestartsByItself_data()
    {
        QTest::addColumn<int>("reason");
        QTest::addColumn<bool>("selected");
        for (int reason : {0xA0, 0xA1, 0xA3}) {
            for (bool selected : {false, true})
                QTest::addRow("%02X, %s", reason, selected ? "tag selected" : "searching") << reason << selected;
        }
    }
    void chipRestartsByItself()
    {
        QFETCH(int, reason);
        QFETCH(bool, selected);
        m_bus.chip.nci2 = true;
        m_bus.chip.ackStatus = 0x14;
        auto tag = ntag215();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        uint8_t out[16];
        if (selected) {
            QVERIFY(m_pn->wakeup(t));
            QVERIFY(m_pn->read16(0, out));
        }
        m_bus.chip.selfReset(uint8_t(reason));
        if (selected)
            QVERIFY(!m_pn->read16(0, out));
        int tries = 0;
        while (!m_pn->wakeup(t) && ++tries < 5) { }
        QVERIFY2(tries < 5, "chip not started again");
        QVERIFY(m_pn->read16(0, out));
        QCOMPARE(out[0], uint8_t(0x04));
        // The field command does it, too
        m_bus.chip.selfReset(uint8_t(reason));
        m_pn->field(true);
        QVERIFY(m_pn->fieldIsOn());
        QVERIFY(m_pn->wakeup(t) || m_pn->wakeup(t));
    }

    // No credit: nothing may be sent
    void creditIsAwaited()
    {
        ntag215();
        m_bus.chip.creditOnMute = false;
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        const uint8_t cmd[2] = {0x3F, 0x00}; // no answer, no credit
        uint8_t rx[18], n = sizeof(rx), bits = 0;
        QCOMPARE(m_pn->transceive(cmd, 2, 0, true, rx, &n, &bits, OSR_FRAME_MS), OSR_TIMEOUT);
        n = sizeof(rx);
        QCOMPARE(m_pn->transceive(cmd, 2, 0, true, rx, &n, &bits, OSR_FRAME_MS), OSR_ERROR);
        // Other notifications are no credit
        for (int i = 0; i < 24; i++)
            m_bus.chip.push({0x60, 0x0A, 0x00});
        n = sizeof(rx);
        QCOMPARE(m_pn->transceive(cmd, 2, 0, true, rx, &n, &bits, OSR_FRAME_MS), OSR_ERROR);
        QCOMPARE(m_bus.chip.creditViolations, 0);
    }

    // TAG-CMD status B2: RF timeout
    void classicMuteTag()
    {
        auto tag = std::make_shared<checks::OddTag>([](const Bytes &) { return fake::Reply(); });
        m_bus.chip.setTag(tag);
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        const uint8_t cmd[2] = {0x30, 0x00};
        uint8_t rx[18], n = sizeof(rx), bits = 0;
        QCOMPARE(m_pn->transceive(cmd, 2, 0, true, rx, &n, &bits, OSR_FRAME_MS), OSR_TIMEOUT);
    }

    void classicStop()
    {
        auto tag = mfc();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        m_pn->mfcStop(); // not authenticated: nothing happens
        QCOMPARE(sent({0x21, 0x06}), 0);
        QVERIFY(m_pn->mfcAuth(4, ffKey(), false, t));
        m_pn->mfcStop();
        QCOMPARE(tag->authSector, -1);
        uint8_t out[16];
        QVERIFY(!m_pn->read16(4, out)); // no tag selected
        QVERIFY(m_pn->wakeup(t));
        QVERIFY(!m_pn->read16(4, out)); // not authenticated
        QVERIFY(m_pn->wakeup(t));
        QVERIFY(m_pn->mfcAuth(8, ffKey(), false, t));
        QVERIFY(m_pn->read16(8, out));
    }

    // Sleep rejected on TAG-CMD: HLTA, discovery
    void classicSleepRejected()
    {
        auto tag = mfc();
        m_bus.chip.sleepRejectedOnTagCmd = true;
        m_bus.chip.totalDuration = 200;
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        QVERIFY(m_pn->mfcAuth(4, ffKey(), false, t));
        uint8_t out[16];
        QVERIFY(m_pn->read16(4, out));
        QVERIFY(m_pn->wakeup(t)); // back through a new discovery
        QCOMPARE(sent({0x00, 0x00, 0x03, 0x10, 0x50, 0x00}), 1); // HLTA
        QCOMPARE(sent({0x21, 0x06, 0x01, 0x03}), 1);
        QVERIFY(m_pn->mfcAuth(8, ffKey(), false, t));
        QVERIFY(m_pn->read16(8, out));
    }

    void classicNeedsTagCmd()
    {
        ntag215();
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(m_pn->wakeup(t));
        const int packets = int(m_bus.chip.sent.size());
        QVERIFY(!m_pn->mfcAuth(4, ffKey(), false, t)); // Frame RF: no authentication
        QCOMPARE(int(m_bus.chip.sent.size()), packets);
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

    void activationNotUnderstood()
    {
        ntag215();
        m_bus.chip.activationTech = 0x01; // NFC-B: not asked for
        QVERIFY(m_pn->begin());
        OsrTag t{};
        QVERIFY(!m_pn->wakeup(t));
        QCOMPARE(sent({0x21, 0x06, 0x01, 0x00}), 1); // to idle,
        QCOMPARE(sent({0x21, 0x03}), 2);             // then a new discovery
    }
};

QTEST_GUILESS_MAIN(TestPn71xx)
#include "tst_pn71xx.moc"

// ST25R3916 driver and Crypto1 against model and traces
#include "fakest25r3916.h"

#include <QTest>

using fake::Bytes;

namespace {
Bytes hex(const char *s)
{
    const QByteArray b = QByteArray::fromHex(s);
    return Bytes(b.begin(), b.end());
}
// Reference packer: 8 data bits, then parity
Bytes packed(const Bytes &data, uint8_t lastBits, int *bits)
{
    std::vector<uint8_t> stream;
    for (size_t i = 0; i < data.size(); i++) {
        const bool partial = lastBits && i + 1 == data.size();
        for (int b = 0; b < (partial ? lastBits : 8); b++)
            stream.push_back((data[i] >> b) & 1);
        if (!partial)
            stream.push_back(fake::oddParity(data[i]));
    }
    Bytes out((stream.size() + 7) / 8, 0);
    for (size_t k = 0; k < stream.size(); k++)
        out[k / 8] |= uint8_t(stream[k] << (k % 8));
    *bits = int(stream.size());
    return out;
}
} // namespace

class TestSt25r3916 : public QObject
{
    Q_OBJECT

private:
    fake::St25rBus m_bus;
    std::unique_ptr<OsrSt25r3916> m_rc;

    fake::St25r3916 &chip() { return m_bus.chip; }
    std::shared_ptr<fake::Ntag> ntag215()
    {
        auto t = std::make_shared<fake::Ntag>(Bytes{0x04, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66}, 0x83, 0x11);
        chip().setTag(t);
        return t;
    }
    std::shared_ptr<fake::Mfc1k> mfc(bool gen2 = false)
    {
        auto t = std::make_shared<fake::Mfc1k>(Bytes{0xDE, 0xAD, 0xBE, 0xEF}, gen2);
        chip().setTag(t);
        return t;
    }
    static const uint8_t *ffKey()
    {
        static const uint8_t k[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
        return k;
    }
    void setKeys(fake::Mfc1k &t, int sector, const uint8_t *a, const uint8_t *b)
    {
        std::copy(a, a + 6, t.blocks.begin() + sector * 64 + 48);
        std::copy(b, b + 6, t.blocks.begin() + sector * 64 + 58);
    }
    void lineMode(bool line)
    {
        m_bus.lineWired = line;
    }

private slots:
    // FreeRTOS: sleep(n) may end early
    void shortSleeps_data()
    {
        QTest::addColumn<bool>("line");
        QTest::newRow("no IRQ line") << false;
        QTest::newRow("IRQ line") << true;
    }
    void shortSleeps()
    {
        QFETCH(bool, line);
        lineMode(line);
        m_bus.shortSleeps = true;
        auto tag = ntag215();
        QVERIFY(m_rc->begin());
        OsrTag t{};
        uint8_t out[16];
        for (int i = 0; i < 20; i++) {
            m_rc->halt();
            QVERIFY(m_rc->wakeup(t));
            QVERIFY(m_rc->read16(0, out));
        }
        mfc();
        QVERIFY(m_rc->wakeup(t));
        QVERIFY(m_rc->mfcAuth(4, ffKey(), false, t));
        QVERIFY(m_rc->read16(4, out));
        m_bus.shortSleeps = false;
    }

    // Answer with a gap, no I_rxe
    void answerWithGap_data() { shortSleeps_data(); }
    void answerWithGap()
    {
        QFETCH(bool, line);
        lineMode(line);
        ntag215();
        QVERIFY(m_rc->begin());
        OsrTag t{};
        QVERIFY(m_rc->wakeup(t));
        chip().noRxe = !line;
        chip().stallMs = 1;
        uint8_t out[16];
        QVERIFY(m_rc->read16(0, out));
        QCOMPARE(out[0], uint8_t(0x04));
    }

    // I_col before the FIFO is complete
    void earlyCollision_data() { shortSleeps_data(); }
    void earlyCollision()
    {
        QFETCH(bool, line);
        lineMode(line);
        chip().colEarly = true;
        chip().addTag(std::make_shared<fake::Tag14A>(Bytes{0x11, 0x22, 0x00, 0x33}, 0x0004, 0x08));
        chip().addTag(std::make_shared<fake::Tag14A>(Bytes{0x11, 0x22, 0x08, 0x33}, 0x0004, 0x08));
        QVERIFY(m_rc->begin());
        OsrTag t{};
        QVERIFY(m_rc->wakeup(t));
        QCOMPARE(Bytes(t.uid, t.uid + 4), (Bytes{0x11, 0x22, 0x08, 0x33}));
    }

    void fifoOverflowIsAnError_data() { shortSleeps_data(); }
    void fifoOverflowIsAnError()
    {
        QFETCH(bool, line);
        lineMode(line);
        ntag215();
        QVERIFY(m_rc->begin());
        OsrTag t{};
        QVERIFY(m_rc->wakeup(t));
        chip().overflowIn = 1;
        const uint8_t cmd[2] = {0x30, 0x00};
        uint8_t rx[18], n = sizeof(rx), bits = 0;
        QCOMPARE(m_rc->transceive(cmd, 2, 0, true, rx, &n, &bits, OSR_FRAME_MS), OSR_ERROR);
    }

    void init()
    {
        m_bus = fake::St25rBus();
        m_rc = std::make_unique<OsrSt25r3916>(&m_bus);
    }
    // Rules of both data sheets, in every test
    void cleanup()
    {
        QCOMPARE(chip().writesBeforeId, 0);
        QCOMPARE(chip().unknownCommands, 0);
        QCOMPARE(chip().badTestAccess, 0);
        QCOMPARE(chip().sup3vAbove36, 0);
        QCOMPARE(chip().earlyStatusReads, 0);
        QCOMPARE(chip().adjustWithoutToggle, 0);
        QCOMPARE(chip().fifoWithoutOsc, 0);
        QCOMPARE(chip().wupaWithBits, 0);
        QCOMPARE(chip().timerWhileRunning, 0);
        QCOMPARE(chip().underflows, 0);
        QCOMPARE(chip().badStreams, 0);
        QCOMPARE(chip().noRxParUsed, 0);
        QCOMPARE(chip().commandsWithoutEn, 0);
        QCOMPARE(chip().modeWithoutOsc, 0);
        QCOMPARE(chip().idleLineReads, 0);
        QCOMPARE(chip().statusDuringTx, 0);
        QCOMPARE(m_bus.badAccess, 0);
    }

    // Proxmark3 tools/pm3_tests.sh:329-332 (a40cdad)
    void crypto1Traces_data()
    {
        QTest::addColumn<QByteArray>("key");
        QTest::addColumn<QByteArray>("uid");
        QTest::addColumn<QByteArray>("nt");
        QTest::addColumn<QByteArray>("ntEnc");
        QTest::addColumn<QByteArray>("nrEnc");
        QTest::addColumn<QByteArray>("arEnc");
        QTest::addColumn<QByteArray>("atEnc");
        QTest::addColumn<QByteArrayList>("frames");
        const auto row = [](const char *name, const char *key, const char *uid, const char *nt,
                            const char *ntEnc, const char *nrEnc, const char *arEnc, const char *atEnc,
                            const QByteArrayList &frames = {}) {
            QTest::newRow(name) << QByteArray(key) << QByteArray(uid) << QByteArray(nt)
                                << QByteArray(ntEnc) << QByteArray(nrEnc) << QByteArray(arEnc)
                                << QByteArray(atEnc) << frames;
        };
        row("mfkey64", "ffffffffffff", "9c599b32", "82a4166c", "", "a1e458ce", "6eea41e0", "5cadf439");
        row("mfkey32v2, first", "a0a1a2a3a4a5", "12345678", "1ad8df2b", "", "1d316024", "620ef048", "");
        row("mfkey32v2, second", "a0a1a2a3a4a5", "12345678", "30d6cb07", "", "c52077e2", "837ac61a", "");
        row("mfkey64 long trace", "091e639cb715", "14579f69", "ce844261", "", "f8049ccb", "0525c84f",
            "9431cc40",
            {"7093df99", "9972428ce2e8523f456b99c831e769dced09", "8ca6827b",
             "ab797fd369e8b93a86776b40dae3ef686efd", "c3c381ba",
             "49e2c9def4868d1777670e584c27230286f4", "fbdcd7c1",
             "4abd964b07d3563aa066ed0a2eac7f6312bf", "9f9149ea"});
        row("mfkey32nested", "059e2905bfcc", "5c467f63", "4bbf8a12", "abb30bd1", "46033966", "adc18162", "");
    }
    void crypto1Traces()
    {
        QFETCH(QByteArray, key);
        QFETCH(QByteArray, uid);
        QFETCH(QByteArray, nt);
        QFETCH(QByteArray, ntEnc);
        QFETCH(QByteArray, nrEnc);
        QFETCH(QByteArray, arEnc);
        QFETCH(QByteArray, atEnc);
        QFETCH(QByteArrayList, frames);
        const Bytes k = hex(key), u = hex(uid), n = hex(nt), nr = hex(nrEnc);
        // Reader side and tag side of the cipher
        OsrCrypto1 c;
        fake::TagCrypto1 t;
        c.init(k.data());
        t.init(k.data());
        if (ntEnc.isEmpty()) {
            for (int i = 0; i < 4; i++)
                QCOMPARE(c.step8(u[i] ^ n[i], false), t.byte(u[i] ^ n[i], false));
        } else { // nested: the nonce arrives encrypted
            const Bytes e = hex(ntEnc);
            for (int i = 0; i < 4; i++) {
                QCOMPARE(uint8_t(e[i] ^ c.step8(u[i] ^ e[i], true)), n[i]);
                QCOMPARE(uint8_t(n[i] ^ t.byte(u[i] ^ n[i], false)), e[i]);
            }
        }
        for (int i = 0; i < 4; i++)
            QCOMPARE(c.step8(nr[i], true), t.byte(nr[i], true));
        uint8_t ar[4], at[4];
        osrCrypto1Suc(n.data(), 64, ar);
        osrCrypto1Suc(n.data(), 96, at);
        QCOMPARE(Bytes(ar, ar + 4), fake::prngSuc(n, 64));
        QCOMPARE(Bytes(at, at + 4), fake::prngSuc(n, 96));
        const Bytes wantAr = hex(arEnc);
        for (int i = 0; i < 4; i++) {
            QCOMPARE(uint8_t(ar[i] ^ c.step8(0, false)), wantAr[i]);
            t.byte(0, false);
        }
        if (!atEnc.isEmpty()) {
            const Bytes wantAt = hex(atEnc);
            for (int i = 0; i < 4; i++) {
                QCOMPARE(uint8_t(at[i] ^ c.step8(0, false)), wantAt[i]);
                t.byte(0, false);
            }
        }
        // Every later frame decrypts to a valid CRC_A
        for (const QByteArray &f : frames) {
            Bytes plain = hex(f);
            for (uint8_t &v : plain) {
                QCOMPARE(c.peek(), t.peek());
                v ^= c.step8(0, false);
                t.byte(0, false);
            }
            QVERIFY2(fake::stripCrc(plain).has_value(), f.constData());
        }
    }
    void crypto1WrongKeyFailsTheTrace()
    {
        const Bytes k = hex("a0a1a2a3a4a4"), u = hex("12345678"), n = hex("1ad8df2b"), nr = hex("1d316024");
        OsrCrypto1 c;
        c.init(k.data());
        for (int i = 0; i < 4; i++)
            c.step8(u[i] ^ n[i], false);
        for (int i = 0; i < 4; i++)
            c.step8(nr[i], true);
        uint8_t ar[4];
        osrCrypto1Suc(n.data(), 64, ar);
        Bytes got;
        for (int i = 0; i < 4; i++)
            got.push_back(uint8_t(ar[i] ^ c.step8(0, false)));
        QVERIFY(got != hex("620ef048"));
    }
    void oddParity()
    {
        for (int v = 0; v < 256; v++)
            QCOMPARE(osrOddParity(uint8_t(v)), fake::oddParity(uint8_t(v)));
        QCOMPARE(osrOddParity(0x00), uint8_t(1));
        QCOMPARE(osrOddParity(0x01), uint8_t(0));
        QCOMPARE(osrOddParity(0xFF), uint8_t(1));
    }

    void beginFindsTheChip()
    {
        QVERIFY(m_rc->begin());
        QCOMPARE(m_rc->version(), uint8_t(0x2A));
        QVERIFY(!m_rc->isB());
        QCOMPARE(m_rc->raw(), uint8_t(0)); // raw frames not offered yet
        QCOMPARE(chip().setDefaults, 1);
        QCOMPARE(chip().testFrames, std::vector<Bytes>{Bytes({0x04, 0x10})}); // DS12484 4.1
        QCOMPARE(chip().a(0x00), uint8_t(0x07)); // MCU_CLK off
        QCOMPARE(chip().a(0x01), uint8_t(0x18)); // SPI, 5 V: sup3V clear
        QCOMPARE(chip().a(0x02), uint8_t(0xC8)); // en, rx_en, tx_en
        QCOMPARE(chip().a(0x03), uint8_t(0x08)); // ISO 14443-A initiator
        QCOMPARE(chip().a(0x04), uint8_t(0x00)); // 106 kbit/s
        QCOMPARE(chip().a(0x05), uint8_t(0x00));
        QCOMPARE(chip().a(0x0A), uint8_t(0x80)); // CRC_A on the host
        QCOMPARE(chip().a(0x2C), uint8_t(0x00)); // reg_s back to 0
        QCOMPARE(chip().measures, 1);
        QCOMPARE(chip().adjusts, 1);
        QCOMPARE(chip().rcCals, 0);
        QVERIFY(m_rc->fieldIsOn());
        // Receiver and driver registers keep their reset values
        for (uint8_t r : {0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x26, 0x27, 0x28, 0x2A, 0x2B})
            QCOMPARE(chip().a(r), chip().resetA(r));
        QCOMPARE(chip().b(0x0C), uint8_t(0x93));
        QCOMPARE(chip().b(0x05), uint8_t(0x00)); // no EMD suppression
        for (uint8_t r = 0x16; r <= 0x19; r++)
            QCOMPARE(chip().a(r), uint8_t(0x00)); // nothing masked
    }

    void beginVariants_data()
    {
        QTest::addColumn<int>("identity");
        QTest::addColumn<bool>("found");
        QTest::addColumn<bool>("b");
        QTest::newRow("ST25R3916 rev 3.1") << 0x2A << true << false;
        QTest::newRow("ST25R3916, other revision") << 0x2B << true << false;
        QTest::newRow("ST25R3916B rev 4.1") << 0x31 << true << true;
        QTest::newRow("ST25R3916B, other revision") << 0x32 << true << true;
        QTest::newRow("type 4") << 0x22 << false << false;
        QTest::newRow("type 7") << 0x39 << false << false;
        QTest::newRow("zero") << 0x00 << false << false;
        QTest::newRow("FFh") << 0xFF << false << false;
        QTest::newRow("MFRC522 version") << 0x92 << false << false;
        QTest::newRow("CLRC663 version") << 0x1A << false << false;
    }
    void beginVariants()
    {
        QFETCH(int, identity);
        QFETCH(bool, found);
        QFETCH(bool, b);
        chip().identity = uint8_t(identity);
        QCOMPARE(m_rc->begin(), found);
        if (!found) { // nothing was written (cleanup: writesBeforeId)
            QCOMPARE(chip().setDefaults, 0);
            QCOMPARE(chip().a(0x02), uint8_t(0x00));
            QVERIFY(m_bus.now <= 15);
            return;
        }
        QCOMPARE(m_rc->version(), uint8_t(identity));
        QCOMPARE(m_rc->isB(), b);
        // DS13541 4.1: RC calibration, no test access
        QCOMPARE(chip().rcCals, b ? 1 : 0);
        QCOMPARE(int(chip().testFrames.size()), b ? 0 : 1);
        QCOMPARE(chip().a(0x0C), uint8_t(b ? 0x2D : 0x2C));
        QCOMPARE(chip().a(0x2B), uint8_t(b ? 0x22 : 0x33));
        QVERIFY(m_rc->fieldIsOn());
    }

    void beginSupply_data()
    {
        QTest::addColumn<int>("mv");
        QTest::addColumn<bool>("fails");
        QTest::addColumn<bool>("sup3v");
        QTest::newRow("5.0 V") << 5000 << false << false;
        QTest::newRow("5.5 V") << 5500 << false << false;
        QTest::newRow("3.3 V") << 3300 << false << true;
        QTest::newRow("3.0 V") << 3000 << false << true;
        QTest::newRow("2.45 V") << 2450 << false << true;
        QTest::newRow("3.58 V") << 3580 << false << true;
        QTest::newRow("3.61 V") << 3610 << false << false;
        QTest::newRow("4.0 V") << 4000 << false << false;
        QTest::newRow("2.3 V: implausible") << 2300 << false << false;
        QTest::newRow("0 V reading") << 0 << false << false;
        QTest::newRow("no result at 3.3 V") << 3300 << true << false;
    }
    void beginSupply()
    {
        QFETCH(int, mv);
        QFETCH(bool, fails);
        QFETCH(bool, sup3v);
        chip().vddMv = mv;
        chip().measureFails = fails;
        QVERIFY(m_rc->begin());
        QCOMPARE(bool(chip().a(0x01) & 0x80), sup3v);
        QCOMPARE(chip().a(0x01) & 0x7F, 0x18);
    }

    void beginOnI2c()
    {
        m_bus.onI2c = true;
        chip().vddMv = 3300;
        QVERIFY(m_rc->begin());
        QCOMPARE(chip().a(0x00), uint8_t(0x07)); // i2c_thd 00: 100 kHz
        QCOMPARE(chip().a(0x01), uint8_t(0x84)); // sup3V, io_drv_lvl, no pull-down on SDA
    }

    void beginAbsent_data()
    {
        QTest::addColumn<int>("value");
        QTest::newRow("FFh") << 0xFF;
        QTest::newRow("00h") << 0x00;
        QTest::newRow("2Ah on every read, no chip") << 0x2A;
    }
    void beginAbsent()
    {
        QFETCH(int, value);
        m_bus.absent = true;
        m_bus.absentValue = uint8_t(value);
        QVERIFY(!m_rc->begin());
        QCOMPARE(chip().setDefaults, 0);
        QCOMPARE(m_rc->version(), uint8_t(0));
    }

    void beginWithoutOscillator()
    {
        chip().oscStartMs = -1;
        QVERIFY(!m_rc->begin());
        QVERIFY(m_bus.now >= 50 && m_bus.now < 70);
        QVERIFY(!(chip().a(0x02) & 0x08)); // field stays off
    }
    void beginWithSlowOscillator()
    {
        chip().oscStartMs = 40;
        QVERIFY(m_rc->begin());
    }

    void beginWithIrqLine()
    {
        lineMode(true);
        QVERIFY(m_rc->begin());
        QVERIFY(m_rc->fieldIsOn());
    }
    void beginWithDeadIrqLine_data()
    {
        QTest::addColumn<int>("level");
        QTest::newRow("stuck low") << 0;
        QTest::newRow("stuck high") << 1;
    }
    void beginWithDeadIrqLine()
    {
        QFETCH(int, level);
        lineMode(true);
        m_bus.lineStuck = level;
        QVERIFY(!m_rc->begin());
        QVERIFY(!(chip().a(0x02) & 0x08));
        QCOMPARE(chip().adjusts, 0);
    }
    void beginWithIrqLineButNoResult()
    {
        lineMode(true);
        chip().measureFails = true; // I_dct never raises the line
        QVERIFY(!m_rc->begin());
    }

    void beginAfterForeignWrites()
    {
        // Other drivers' probes on shared SPI pins
        QVERIFY(m_rc->begin());
        chip().writeA(0x02, 0x0F);
        chip().writeA(0x26, 0x00);
        chip().writeA(0x2A, 0x40);
        chip().writeA(0x22, 0x3D);
        QVERIFY(m_rc->begin());
        QCOMPARE(chip().a(0x02), uint8_t(0xC8));
        QCOMPARE(chip().a(0x26), uint8_t(0x80));
        QCOMPARE(chip().a(0x2A), uint8_t(0x33));
        QCOMPARE(chip().setDefaults, 2);
        auto tag = mfc();
        OsrTag t;
        QVERIFY(m_rc->wakeup(t));
    }

    void rcCalibrationWithoutInterrupt()
    {
        chip().identity = 0x31;
        chip().rcCalMs = -1;
        const uint32_t before = m_bus.now;
        QVERIFY(m_rc->begin());
        QVERIFY(m_bus.now - before < 40);
    }

    void fieldOffAndOn()
    {
        auto tag = mfc();
        QVERIFY(m_rc->begin());
        QCOMPARE(tag->state, fake::Tag14A::Idle);
        m_rc->field(false);
        QVERIFY(!m_rc->fieldIsOn());
        QCOMPARE(chip().a(0x02), uint8_t(0xC0)); // en and rx_en stay
        QCOMPARE(tag->state, fake::Tag14A::Off);
        m_rc->field(true);
        QVERIFY(m_rc->fieldIsOn());
        QCOMPARE(tag->state, fake::Tag14A::Idle);
    }

    void wakeup_data()
    {
        QTest::addColumn<bool>("line");
        QTest::newRow("bus only") << false;
        QTest::newRow("IRQ line") << true;
    }
    void wakeup()
    {
        QFETCH(bool, line);
        lineMode(line);
        auto tag = ntag215();
        QVERIFY(m_rc->begin());
        OsrTag t;
        QVERIFY(m_rc->wakeup(t));
        QCOMPARE(t.uidLen, uint8_t(7));
        QCOMPARE(Bytes(t.uid, t.uid + 7), tag->uid());
        QCOMPARE(t.sak, uint8_t(0x00));
        QCOMPARE(t.atqa[0], uint8_t(0x44));
        QCOMPARE(t.atqa[1], uint8_t(0x00));
        QCOMPARE(tag->state, fake::Tag14A::Active);
        // WUPA by direct command, anticollision mode
        QCOMPARE(chip().txLog[0].cmd, uint8_t(0xC7));
        QCOMPARE(chip().txLog[0].isoA, uint8_t(0x01));
        // Two levels: anticollision with antcl, SELECT without
        QCOMPARE(int(chip().txLog.size()), 5);
        QCOMPARE(chip().txLog[1].isoA, uint8_t(0x01));
        QCOMPARE(chip().txLog[1].bits, 16);
        QCOMPARE(chip().txLog[2].isoA, uint8_t(0x00));
        QCOMPARE(chip().txLog[2].bits, 72);
        QCOMPARE(chip().txLog[2].cmd, uint8_t(0xC5)); // CRC_A from the host
        QCOMPARE(chip().gainResets, 5);
    }

    void wakeupUidSizes_data()
    {
        QTest::addColumn<QByteArray>("uid");
        QTest::newRow("4 bytes") << QByteArray::fromHex("a1b2c3d4");
        QTest::newRow("7 bytes") << QByteArray::fromHex("04a1b2c3d4e5f6");
        QTest::newRow("10 bytes") << QByteArray::fromHex("0102030405060708090a");
    }
    void wakeupUidSizes()
    {
        QFETCH(QByteArray, uid);
        const Bytes u(uid.begin(), uid.end());
        auto tag = std::make_shared<fake::Tag14A>(u, 0x0044, 0x20);
        chip().setTag(tag);
        QVERIFY(m_rc->begin());
        OsrTag t;
        QVERIFY(m_rc->wakeup(t));
        QCOMPARE(Bytes(t.uid, t.uid + t.uidLen), u);
        QCOMPARE(t.sak, uint8_t(0x20));
    }

    void wakeupWithoutTag_data() { wakeup_data(); }
    void wakeupWithoutTag()
    {
        QFETCH(bool, line);
        lineMode(line);
        QVERIFY(m_rc->begin());
        OsrTag t;
        const uint32_t before = m_bus.now;
        QVERIFY(!m_rc->wakeup(t));
        QCOMPARE(chip().frames, 1);
        QCOMPARE(chip().nrtMs(), 26); // 25 ms and the timer start
        const uint32_t took = m_bus.now - before;
        // Line: ends with I_nre; bus: by time
        QVERIFY2(line ? took <= 30 : (took >= 37 && took <= 40), qPrintable(QString::number(took)));
    }

    void wakeupHaltedTag()
    {
        auto tag = ntag215();
        QVERIFY(m_rc->begin());
        OsrTag t;
        QVERIFY(m_rc->wakeup(t));
        const uint32_t before = m_bus.now;
        m_rc->halt();
        QCOMPARE(tag->state, fake::Tag14A::Halt);
        QVERIFY(m_bus.now - before <= 15); // 1 ms for an answer, not 25
        QVERIFY(m_rc->wakeup(t));
        QCOMPARE(tag->state, fake::Tag14A::Active);
    }

    void wakeupTwoTags_data()
    {
        QTest::addColumn<QByteArray>("first");
        QTest::addColumn<QByteArray>("second");
        QTest::addColumn<bool>("line");
        QTest::addColumn<bool>("rxe");
        const auto row = [](const char *name, const char *a, const char *b) {
            for (int v = 0; v < 4; v++)
                QTest::addRow("%s%s%s", name, (v & 1) ? ", IRQ line" : "", (v & 2) ? ", no I_rxe" : "")
                    << QByteArray::fromHex(a) << QByteArray::fromHex(b) << bool(v & 1) << !(v & 2);
        };
        row("first bit", "10aabbcc", "11aabbcc");
        row("inside byte 1", "10aabbcc", "108abbcc");
        row("byte border", "10aabbcc", "10aabacc");
        row("last UID bit", "10aabbcc", "10aabb4c");
        row("several bits", "5a000000", "a5ffffff");
    }
    void wakeupTwoTags()
    {
        QFETCH(QByteArray, first);
        QFETCH(QByteArray, second);
        QFETCH(bool, line);
        QFETCH(bool, rxe);
        lineMode(line);
        chip().rxeOnBadFrames = rxe;
        auto a = std::make_shared<fake::Mfc1k>(Bytes(first.begin(), first.end()));
        auto b = std::make_shared<fake::Mfc1k>(Bytes(second.begin(), second.end()));
        chip().setTag(a);
        chip().addTag(b);
        QVERIFY(m_rc->begin());
        OsrTag t;
        const uint32_t before = m_bus.now;
        QVERIFY(m_rc->wakeup(t));
        if (line) // I_col ends the wait at once
            QVERIFY2(m_bus.now - before < 40, qPrintable(QString::number(m_bus.now - before)));
        QCOMPARE(t.uidLen, uint8_t(4));
        const Bytes got(t.uid, t.uid + 4);
        QVERIFY(got == a->uid() || got == b->uid());
        auto chosen = got == a->uid() ? a : b, other = got == a->uid() ? b : a;
        QCOMPARE(chosen->state, fake::Tag14A::Active);
        QVERIFY(other->state != fake::Tag14A::Active);
        // The tag with the 1 there wins
        int bit = 0;
        while (!(((a->uid()[bit / 8] ^ b->uid()[bit / 8]) >> (bit % 8)) & 1))
            bit++;
        QVERIFY((got[bit / 8] >> (bit % 8)) & 1);
        // Alone in the field, the other one answers
        chip().setTag(other);
        QVERIFY(m_rc->wakeup(t));
        QCOMPARE(Bytes(t.uid, t.uid + 4), other->uid());
    }

    void wakeupTwoSevenByteTags()
    {
        auto a = std::make_shared<fake::Ntag>(Bytes{0x04, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66}, 0x83, 0x11);
        auto b = std::make_shared<fake::Ntag>(Bytes{0x04, 0x11, 0x22, 0x33, 0x44, 0x57, 0x66}, 0x83, 0x11);
        chip().setTag(a);
        chip().addTag(b);
        QVERIFY(m_rc->begin());
        OsrTag t;
        QVERIFY(m_rc->wakeup(t)); // collision at level 2
        QCOMPARE(Bytes(t.uid, t.uid + 7), b->uid());
        uint8_t page[16];
        QVERIFY(m_rc->read16(0, page));
        QCOMPARE(page[0], uint8_t(0x04));
    }

    void wakeupTruncatedUidAnswer()
    {
        // The UID bytes alone already XOR to 0
        auto tag = std::make_shared<fake::Mfc1k>(Bytes{0x11, 0x22, 0x33, 0x00});
        chip().setTag(tag);
        QVERIFY(m_rc->begin());
        chip().truncateIn = 2; // UID answer without its BCC
        OsrTag t;
        QVERIFY(!m_rc->wakeup(t));
        m_rc->halt();
        QVERIFY(m_rc->wakeup(t));
        QCOMPARE(Bytes(t.uid, t.uid + 4), tag->uid());
    }

    void wakeupCollisionInParity()
    {
        auto a = std::make_shared<fake::Mfc1k>(Bytes{0x10, 0xAA, 0xBB, 0xCC});
        auto b = std::make_shared<fake::Mfc1k>(Bytes{0x10, 0xAE, 0xBB, 0xCC});
        chip().setTag(a);
        chip().addTag(b);
        chip().collisionInParity = true; // Table 68: position invalid
        QVERIFY(m_rc->begin());
        OsrTag t;
        QVERIFY(!m_rc->wakeup(t));
        chip().collisionInParity = false;
        m_rc->halt();
        QVERIFY(m_rc->wakeup(t));
    }

    void wakeupCollidedAtqa_data() { wakeup_data(); }
    void wakeupCollidedAtqa()
    {
        QFETCH(bool, line);
        lineMode(line);
        // ATQA 0044h and 0004h at once
        auto a = std::make_shared<fake::Ntag>(Bytes{0x04, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66}, 0x83, 0x11);
        auto b = std::make_shared<fake::Mfc1k>(Bytes{0x89, 0xAD, 0xBE, 0xEF});
        chip().setTag(a);
        chip().addTag(b);
        QVERIFY(m_rc->begin());
        OsrTag t;
        QVERIFY(m_rc->wakeup(t));
        QCOMPARE(Bytes(t.uid, t.uid + t.uidLen), b->uid()); // 89h against the cascade tag 88h
        QCOMPARE(t.sak, uint8_t(0x08));
    }

    void wakeupFailures_data()
    {
        QTest::addColumn<int>("answer");
        QTest::addColumn<int>("kind");
        QTest::newRow("ATQA with a hard framing error") << 1 << 0;
        QTest::newRow("UID answer with a wrong parity bit") << 2 << 1;
        QTest::newRow("UID answer with a wrong BCC") << 2 << 2;
        QTest::newRow("SAK with a wrong CRC") << 3 << 2;
        QTest::newRow("SAK with a hard framing error") << 3 << 0;
    }
    void wakeupFailures()
    {
        QFETCH(int, answer);
        QFETCH(int, kind);
        auto tag = mfc();
        QVERIFY(m_rc->begin());
        (kind == 0 ? chip().hardErrorIn : kind == 1 ? chip().badParityIn : chip().corruptIn) = answer;
        OsrTag t;
        QVERIFY(!m_rc->wakeup(t));
        m_rc->halt();
        QVERIFY(m_rc->wakeup(t)); // and works again
    }

    void ntagReadAndWrite_data() { wakeup_data(); }
    void ntagReadAndWrite()
    {
        QFETCH(bool, line);
        lineMode(line);
        auto tag = ntag215();
        QVERIFY(m_rc->begin());
        OsrTag t;
        QVERIFY(m_rc->wakeup(t));
        uint8_t page[16];
        const uint32_t before = m_bus.now;
        QVERIFY(m_rc->read16(0, page));
        QVERIFY(m_bus.now - before <= 4); // ends with I_rxe
        QVERIFY(std::equal(page, page + 16, tag->pages.begin()));
        const uint8_t data[4] = {0x11, 0x22, 0x33, 0x44};
        QVERIFY(m_rc->ulWrite(9, data)); // 4-bit ACK with parity flags
        QVERIFY(std::equal(data, data + 4, tag->pages.begin() + 9 * 4));
        QVERIFY(m_rc->read16(9, page));
        QVERIFY(std::equal(data, data + 4, page));
        // Plain frames: chip parity, CRC_A from the host
        const fake::St25r3916::Tx &last = chip().txLog.back();
        QCOMPARE(last.cmd, uint8_t(0xC5));
        QCOMPARE(last.isoA, uint8_t(0x00));
        QCOMPARE(last.bits, 32);
        QCOMPARE(last.fifo, fake::withCrc({0x30, 0x09}));
    }
    void ntagWriteRefused()
    {
        auto tag = ntag215();
        QVERIFY(m_rc->begin());
        OsrTag t;
        QVERIFY(m_rc->wakeup(t));
        const uint8_t data[4] = {1, 2, 3, 4};
        QVERIFY(!m_rc->ulWrite(200, data)); // NAK
    }

    void transceiveWithoutCrc()
    {
        auto tag = ntag215();
        QVERIFY(m_rc->begin());
        OsrTag t;
        QVERIFY(m_rc->wakeup(t));
        const Bytes cmd = fake::withCrc({0x30, 0x04});
        uint8_t rx[32], n = sizeof(rx), bits = 0xFF;
        QCOMPARE(m_rc->transceive(cmd.data(), 4, 0, false, rx, &n, &bits, OSR_FRAME_MS), OSR_OK);
        QCOMPARE(n, uint8_t(18)); // CRC_A stays in
        QCOMPARE(bits, uint8_t(0));
        QVERIFY(fake::stripCrc(Bytes(rx, rx + 18)).has_value());
    }

    void transceiveShortFrame()
    {
        auto tag = mfc();
        QVERIFY(m_rc->begin());
        const uint8_t reqa = 0x26;
        uint8_t rx[8], n = sizeof(rx), bits = 0xFF;
        QCOMPARE(m_rc->transceive(&reqa, 1, 7, false, rx, &n, &bits, OSR_FRAME_MS), OSR_OK);
        QCOMPARE(n, uint8_t(2));
        QCOMPARE(rx[0], uint8_t(0x04));
        // Seven bits from the host, no parity bit
        const fake::St25r3916::Tx &tx = chip().txLog.back();
        QCOMPARE(tx.cmd, uint8_t(0xC5));
        QCOMPARE(tx.isoA, uint8_t(0x80));
        QCOMPARE(tx.bits, 7);
        QCOMPARE(tx.fifo, Bytes{0x26});
        QCOMPARE(chip().sent.back().lastBits, uint8_t(7));
    }

    void hostParityStream_data()
    {
        QTest::addColumn<QByteArray>("frame");
        QTest::addColumn<int>("lastBits");
        QTest::addColumn<QByteArray>("fifo");
        QTest::addColumn<int>("bits");
        // 30 04 05, 3 bits: by hand
        QTest::newRow("two bytes and 3 bits") << QByteArray::fromHex("300405") << 3
                                              << QByteArray::fromHex("300914") << 21;
        QTest::newRow("7 bits") << QByteArray::fromHex("40") << 7 << QByteArray::fromHex("40") << 7;
        QTest::newRow("one byte and 1 bit") << QByteArray::fromHex("ff01") << 1
                                            << QByteArray::fromHex("ff03") << 10;
        QTest::newRow("eight bytes and 5 bits") << QByteArray::fromHex("0102040810204080ff") << 5
                                                << QByteArray() << 77;
    }
    void hostParityStream()
    {
        QFETCH(QByteArray, frame);
        QFETCH(int, lastBits);
        QFETCH(QByteArray, fifo);
        QFETCH(int, bits);
        QVERIFY(m_rc->begin());
        uint8_t rx[8], n = sizeof(rx), rb = 0;
        QCOMPARE(m_rc->transceive(reinterpret_cast<const uint8_t *>(frame.constData()),
                                  uint8_t(frame.size()), uint8_t(lastBits), false, rx, &n, &rb, 2),
                 OSR_TIMEOUT);
        const fake::St25r3916::Tx &tx = chip().txLog.back();
        int refBits = 0;
        const Bytes ref = packed(Bytes(frame.begin(), frame.end()), uint8_t(lastBits), &refBits);
        QCOMPARE(tx.bits, bits);
        QCOMPARE(refBits, bits);
        QCOMPARE(tx.fifo, ref);
        if (!fifo.isEmpty())
            QCOMPARE(tx.fifo, Bytes(fifo.begin(), fifo.end()));
        // On the air: bytes with parity, then bits
        const fake::AirFrame &air = chip().sent.back();
        QCOMPARE(air.lastBits, uint8_t(lastBits));
        QCOMPARE(int(air.parity.size()), int(frame.size()) - 1);
        for (size_t i = 0; i < air.parity.size(); i++) {
            QCOMPARE(air.bytes[i], uint8_t(frame[int(i)]));
            QCOMPARE(air.parity[i], fake::oddParity(air.bytes[i]));
        }
    }

    void transceiveInvalid_data()
    {
        QTest::addColumn<int>("len");
        QTest::addColumn<int>("txBits");
        QTest::addColumn<bool>("crc");
        QTest::newRow("no data") << 0 << 0 << false;
        QTest::newRow("8 bits in the last byte") << 2 << 8 << false;
        QTest::newRow("CRC with a partial byte") << 2 << 7 << true;
        QTest::newRow("43 bytes") << 43 << 0 << false;
        QTest::newRow("41 bytes and CRC") << 41 << 0 << true;
    }
    void transceiveInvalid()
    {
        QFETCH(int, len);
        QFETCH(int, txBits);
        QFETCH(bool, crc);
        QVERIFY(m_rc->begin());
        const int before = chip().frames;
        const Bytes tx(64, 0x55);
        uint8_t rx[8], n = sizeof(rx), bits = 0xFF;
        QCOMPARE(m_rc->transceive(tx.data(), uint8_t(len), uint8_t(txBits), crc, rx, &n, &bits, 10), OSR_ERROR);
        QCOMPARE(n, uint8_t(0));
        QCOMPARE(bits, uint8_t(0));
        QCOMPARE(chip().frames, before); // nothing sent
    }
    void transceiveLongestFrames()
    {
        QVERIFY(m_rc->begin());
        const Bytes tx(64, 0xA5);
        uint8_t rx[8], n = sizeof(rx), bits = 0;
        QCOMPARE(m_rc->transceive(tx.data(), 42, 0, false, rx, &n, &bits, 2), OSR_TIMEOUT);
        QCOMPARE(chip().txLog.back().bits, 42 * 8);
        n = sizeof(rx);
        QCOMPARE(m_rc->transceive(tx.data(), 40, 0, true, rx, &n, &bits, 2), OSR_TIMEOUT);
        QCOMPARE(chip().txLog.back().bits, 42 * 8);
        n = sizeof(rx);
        QCOMPARE(m_rc->transceive(tx.data(), 42, 3, false, rx, &n, &bits, 2), OSR_TIMEOUT);
        QCOMPARE(chip().txLog.back().bits, 41 * 9 + 3);
    }

    // The model keeps the frame in the FIFO while it is sent
    void sendTimeIsAwaited_data()
    {
        QTest::addColumn<int>("len");
        for (int len : {1, 11, 12, 13, 23, 24, 35, 36, 42})
            QTest::addRow("%d bytes", len) << len;
    }
    void sendTimeIsAwaited()
    {
        QFETCH(int, len);
        QVERIFY(m_rc->begin());
        const Bytes tx(64, 0x5A);
        uint8_t rx[8], n = sizeof(rx), bits = 0;
        QCOMPARE(m_rc->transceive(tx.data(), uint8_t(len), 0, false, rx, &n, &bits, 5), OSR_TIMEOUT);
        QCOMPARE(chip().statusDuringTx, 0);
    }

    void timeouts_data()
    {
        QTest::addColumn<int>("ms");
        QTest::addColumn<bool>("coarse");
        QTest::newRow("1 ms") << 1 << false;
        QTest::newRow("25 ms") << 25 << false;
        QTest::newRow("308 ms: last fine value") << 308 << false;
        QTest::newRow("309 ms") << 309 << true;
        QTest::newRow("1 s") << 1000 << true;
        QTest::newRow("65535 ms") << 65535 << true;
    }
    void timeouts()
    {
        QFETCH(int, ms);
        QFETCH(bool, coarse);
        QVERIFY(m_rc->begin());
        const uint8_t cmd[2] = {0x30, 0x00};
        uint8_t rx[32], n = sizeof(rx), bits = 0;
        const uint32_t before = m_bus.now;
        QCOMPARE(m_rc->transceive(cmd, 2, 0, true, rx, &n, &bits, uint16_t(ms)), OSR_TIMEOUT);
        QCOMPARE(bool(chip().a(0x12) & 0x01), coarse);
        // Chip timer: up to 1.5 ms more
        const int want = ms > 19000 ? 19795 : ms + 1; // FFFFh steps of 4096/fc
        QVERIFY2(chip().nrtMs() >= want && chip().nrtMs() <= want + 1, qPrintable(QString::number(chip().nrtMs())));
        QVERIFY(m_bus.now - before >= uint32_t(ms));
        QVERIFY(m_bus.now - before <= uint32_t(ms) + 16);
    }

    void receiveErrors_data()
    {
        QTest::addColumn<int>("kind");
        QTest::addColumn<bool>("line");
        QTest::addColumn<bool>("rxe");
        for (bool line : {false, true}) {
            const char *m = line ? ", IRQ line" : "";
            QTest::addRow("hard framing error%s", m) << 0 << line << true;
            QTest::addRow("hard framing error, no I_rxe%s", m) << 0 << line << false;
            QTest::addRow("parity error%s", m) << 1 << line << true;
            QTest::addRow("wrong CRC%s", m) << 2 << line << true;
        }
    }
    void receiveErrors()
    {
        QFETCH(int, kind);
        QFETCH(bool, line);
        QFETCH(bool, rxe);
        lineMode(line);
        chip().rxeOnBadFrames = rxe;
        auto tag = ntag215();
        QVERIFY(m_rc->begin());
        OsrTag t;
        QVERIFY(m_rc->wakeup(t));
        (kind == 0 ? chip().hardErrorIn : kind == 1 ? chip().badParityIn : chip().corruptIn) = 1;
        uint8_t page[16];
        const uint32_t before = m_bus.now;
        QVERIFY(!m_rc->read16(4, page));
        QVERIFY2(m_bus.now - before < 12, qPrintable(QString::number(m_bus.now - before)));
        QVERIFY(m_rc->read16(4, page)); // the next frame is clean
    }

    void slowAnswers_data()
    {
        QTest::addColumn<int>("delay");
        QTest::addColumn<bool>("line");
        for (int delay : {0, 1, 4, 9, 20}) {
            QTest::addRow("%d ms", delay) << delay << false;
            QTest::addRow("%d ms, IRQ line", delay) << delay << true;
        }
    }
    void slowAnswers()
    {
        QFETCH(int, delay);
        QFETCH(bool, line);
        lineMode(line);
        auto tag = mfc(true);
        chip().answerDelayMs = delay;
        QVERIFY(m_rc->begin());
        OsrTag t;
        QVERIFY(m_rc->wakeup(t));
        QVERIFY(m_rc->mfcAuth(4, ffKey(), false, t));
        uint8_t block[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16}, out[16];
        QVERIFY(m_rc->mfcWrite(4, block));
        QVERIFY(m_rc->read16(4, out));
        QVERIFY(std::equal(block, block + 16, out));
        // A shorter wait than the tag needs: no answer
        if (delay >= 4) {
            const uint8_t cmd[2] = {0x30, 0x04};
            uint8_t rx[32], n = sizeof(rx), bits = 0;
            QCOMPARE(m_rc->transceive(cmd, 2, 0, true, rx, &n, &bits, uint16_t(delay - 2)), OSR_TIMEOUT);
        }
    }

    void answerLongerThanTheBuffer()
    {
        auto tag = ntag215();
        QVERIFY(m_rc->begin());
        OsrTag t;
        QVERIFY(m_rc->wakeup(t));
        const uint8_t cmd[2] = {0x30, 0x04};
        uint8_t rx[10], n = sizeof(rx), bits = 0;
        QCOMPARE(m_rc->transceive(cmd, 2, 0, true, rx, &n, &bits, OSR_FRAME_MS), OSR_ERROR);
        QCOMPARE(n, uint8_t(0));
    }

    void missingEndOfReceive_data() { wakeup_data(); }
    void missingEndOfReceive()
    {
        QFETCH(bool, line);
        lineMode(line);
        auto tag = ntag215();
        QVERIFY(m_rc->begin());
        chip().noRxe = true; // DS13541 4.3.1
        OsrTag t;
        QVERIFY(m_rc->wakeup(t));
        uint8_t page[16];
        QVERIFY(m_rc->read16(4, page));
        QVERIFY(std::equal(page, page + 16, tag->pages.begin() + 16));
    }

    void classic_data() { wakeup_data(); }
    void classic()
    {
        QFETCH(bool, line);
        lineMode(line);
        auto tag = mfc(true);
        for (int i = 0; i < 16; i++)
            tag->blocks[4 * 16 + i] = uint8_t(0x40 + i);
        QVERIFY(m_rc->begin());
        OsrTag t;
        QVERIFY(m_rc->wakeup(t));
        QVERIFY(m_rc->mfcAuth(4, ffKey(), false, t));
        QVERIFY(chip().air()->on());
        QCOMPARE(tag->authSector, 1);
        uint8_t block[16];
        QVERIFY(m_rc->read16(4, block));
        QVERIFY(std::equal(block, block + 16, tag->blocks.begin() + 4 * 16));
        uint8_t data[16];
        for (int i = 0; i < 16; i++)
            data[i] = uint8_t(0xC0 + i);
        QVERIFY(m_rc->mfcWrite(5, data)); // two encrypted 4-bit ACKs
        QVERIFY(std::equal(data, data + 16, tag->blocks.begin() + 5 * 16));
        QVERIFY(m_rc->read16(5, block));
        QVERIFY(std::equal(data, data + 16, block));
        QCOMPARE(chip().air()->parityErrors, 0);
        // {nR}{aR}: 72 bits with parity from the host
        bool answer = false;
        for (const fake::St25r3916::Tx &tx : chip().txLog)
            answer = answer || (tx.isoA == 0x80 && tx.bits == 72 && tx.fifo.size() == 9);
        QVERIFY(answer);
        // READ in the session: 36 bits, encrypted
        const fake::St25r3916::Tx &last = chip().txLog.back();
        QCOMPARE(last.isoA, uint8_t(0x80));
        QCOMPARE(last.bits, 36);
        QCOMPARE(int(last.fifo.size()), 5);
        QVERIFY(chip().sent.back().bytes != fake::withCrc({0x30, 0x05}));
        m_rc->halt(); // encrypted HLTA
        QCOMPARE(tag->state, fake::Tag14A::Halt);
        // After it the reader sends in clear again
        const uint8_t cmd[2] = {0x30, 0x04};
        uint8_t rx[32], n = sizeof(rx), bits = 0;
        QCOMPARE(m_rc->transceive(cmd, 2, 0, true, rx, &n, &bits, 2), OSR_TIMEOUT);
        QCOMPARE(chip().txLog.back().isoA, uint8_t(0x00));
        QVERIFY(m_rc->wakeup(t));
    }

    void classicKeys_data()
    {
        QTest::addColumn<bool>("keyB");
        QTest::addColumn<QByteArray>("key");
        QTest::addColumn<bool>("ok");
        QTest::newRow("key A") << false << QByteArray::fromHex("a0a1a2a3a4a5") << true;
        QTest::newRow("key B") << true << QByteArray::fromHex("091e639cb715") << true;
        QTest::newRow("key A as B") << true << QByteArray::fromHex("a0a1a2a3a4a5") << false;
        QTest::newRow("key B as A") << false << QByteArray::fromHex("091e639cb715") << false;
        QTest::newRow("one bit wrong") << false << QByteArray::fromHex("a0a1a2a3a4a4") << false;
        QTest::newRow("bytes reversed") << false << QByteArray::fromHex("a5a4a3a2a1a0") << false;
        QTest::newRow("transport key") << false << QByteArray::fromHex("ffffffffffff") << false;
    }
    void classicKeys()
    {
        QFETCH(bool, keyB);
        QFETCH(QByteArray, key);
        QFETCH(bool, ok);
        auto tag = mfc();
        const Bytes a = hex("a0a1a2a3a4a5"), b = hex("091e639cb715");
        setKeys(*tag, 2, a.data(), b.data());
        QVERIFY(m_rc->begin());
        OsrTag t;
        QVERIFY(m_rc->wakeup(t));
        QCOMPARE(m_rc->mfcAuth(9, reinterpret_cast<const uint8_t *>(key.constData()), keyB, t), ok);
        QCOMPARE(chip().air()->on(), ok);
        QCOMPARE(tag->authFails, ok ? 0 : 1);
        uint8_t block[16];
        if (ok) {
            QVERIFY(m_rc->read16(8, block));
            return;
        }
        // Failed auth drops the tag; right key works
        QCOMPARE(tag->state, fake::Tag14A::Idle);
        m_rc->mfcStop();
        QVERIFY(m_rc->wakeup(t));
        QVERIFY(m_rc->mfcAuth(9, a.data(), false, t));
        QVERIFY(m_rc->read16(8, block));
    }

    void classicNested_data() { wakeup_data(); }
    void classicNested()
    {
        QFETCH(bool, line);
        lineMode(line);
        auto tag = mfc();
        const Bytes a = hex("a0a1a2a3a4a5"), b = hex("091e639cb715");
        setKeys(*tag, 2, a.data(), b.data());
        tag->blocks[8 * 16] = 0x77;
        QVERIFY(m_rc->begin());
        OsrTag t;
        QVERIFY(m_rc->wakeup(t));
        QVERIFY(m_rc->mfcAuth(4, ffKey(), false, t));
        // Next sector without a new select
        QVERIFY(m_rc->mfcAuth(8, b.data(), true, t));
        QCOMPARE(chip().air()->nested, 1);
        QCOMPARE(tag->authSector, 2);
        uint8_t block[16];
        QVERIFY(m_rc->read16(8, block));
        QCOMPARE(block[0], uint8_t(0x77));
        QVERIFY(m_rc->mfcAuth(0, ffKey(), false, t));
        QCOMPARE(chip().air()->nested, 2);
        QVERIFY(m_rc->read16(0, block));
        QCOMPARE(block[0], uint8_t(0xDE));
        QCOMPARE(chip().air()->parityErrors, 0);
        // Nested with a wrong key: session over
        QVERIFY(!m_rc->mfcAuth(8, ffKey(), false, t));
        QVERIFY(!chip().air()->on());
        QVERIFY(!m_rc->read16(0, block));
        QCOMPARE(chip().txLog.back().isoA, uint8_t(0x00)); // in clear
    }

    void classicNestedWithoutAnswer()
    {
        auto tag = mfc();
        QVERIFY(m_rc->begin());
        OsrTag t;
        QVERIFY(m_rc->wakeup(t));
        QVERIFY(m_rc->mfcAuth(4, ffKey(), false, t));
        chip().setTag(nullptr); // tag gone
        QVERIFY(!m_rc->mfcAuth(8, ffKey(), false, t));
        const uint8_t cmd[2] = {0x30, 0x04};
        uint8_t rx[32], n = sizeof(rx), bits = 0;
        QCOMPARE(m_rc->transceive(cmd, 2, 0, true, rx, &n, &bits, 2), OSR_TIMEOUT);
        QCOMPARE(chip().txLog.back().isoA, uint8_t(0x00)); // in clear
    }

    void wakeupEndsTheSession()
    {
        auto tag = mfc();
        QVERIFY(m_rc->begin());
        OsrTag t;
        QVERIFY(m_rc->wakeup(t));
        QVERIFY(m_rc->mfcAuth(4, ffKey(), false, t));
        QVERIFY(!m_rc->wakeup(t)); // WUPA in clear: the tag drops out
        QVERIFY(m_rc->wakeup(t));
        const Bytes cmd = fake::withCrc({0x30, 0x04});
        uint8_t rx[32], n = sizeof(rx), bits = 0;
        m_rc->transceive(cmd.data(), 4, 0, false, rx, &n, &bits, 2);
        QCOMPARE(chip().txLog.back().isoA, uint8_t(0x00));
    }

    void classicSevenByteUid()
    {
        // The cipher takes the last four UID bytes
        auto tag = std::make_shared<fake::Mfc1k7>(Bytes{0x04, 0xA1, 0xB2, 0xC3, 0xD4, 0xE5, 0xF6});
        chip().setTag(tag);
        tag->blocks[4 * 16 + 3] = 0x5A;
        QVERIFY(m_rc->begin());
        OsrTag t;
        QVERIFY(m_rc->wakeup(t));
        QCOMPARE(t.uidLen, uint8_t(7));
        QCOMPARE(t.sak, uint8_t(0x08));
        QVERIFY(m_rc->mfcAuth(4, ffKey(), false, t));
        uint8_t block[16];
        QVERIFY(m_rc->read16(4, block));
        QCOMPARE(block[3], uint8_t(0x5A));
        QVERIFY(m_rc->mfcAuth(8, ffKey(), true, t)); // nested
        QCOMPARE(chip().air()->nested, 1);
    }

    void classicReaderNonceChanges()
    {
        auto tag = mfc();
        QVERIFY(m_rc->begin());
        OsrTag t;
        QVERIFY(m_rc->wakeup(t));
        const Bytes nonce = chip().air()->nextNonce;
        QVERIFY(m_rc->mfcAuth(4, ffKey(), false, t));
        const Bytes first = chip().air()->lastNr;
        m_rc->halt();
        QVERIFY(m_rc->wakeup(t));
        chip().air()->nextNonce = nonce; // the same tag nonce again
        QVERIFY(m_rc->mfcAuth(4, ffKey(), false, t));
        QVERIFY(chip().air()->lastNr != first);
    }

    void classicWrongTagAnswer()
    {
        auto tag = mfc();
        chip().air()->wrongTagAnswer = true;
        QVERIFY(m_rc->begin());
        OsrTag t;
        QVERIFY(m_rc->wakeup(t));
        QVERIFY(!m_rc->mfcAuth(4, ffKey(), false, t));
        // The reader starts no session with it
        const uint8_t cmd[2] = {0x30, 0x04};
        uint8_t rx[32], n = sizeof(rx), bits = 0;
        m_rc->transceive(cmd, 2, 0, true, rx, &n, &bits, OSR_FRAME_MS);
        QCOMPARE(chip().txLog.back().isoA, uint8_t(0x00));
    }

    void classicOtherSectorRefused()
    {
        auto tag = mfc();
        QVERIFY(m_rc->begin());
        OsrTag t;
        QVERIFY(m_rc->wakeup(t));
        QVERIFY(m_rc->mfcAuth(4, ffKey(), false, t));
        uint8_t block[16];
        QVERIFY(!m_rc->read16(8, block)); // encrypted NAK
        QCOMPARE(tag->state, fake::Tag14A::Idle);
        QVERIFY(!m_rc->mfcWrite(5, block));
    }

    void classicBlock0_data()
    {
        QTest::addColumn<bool>("gen2");
        QTest::newRow("original") << false;
        QTest::newRow("gen 2") << true;
    }
    void classicBlock0()
    {
        QFETCH(bool, gen2);
        auto tag = mfc(gen2);
        QVERIFY(m_rc->begin());
        OsrTag t;
        QVERIFY(m_rc->wakeup(t));
        QVERIFY(m_rc->mfcAuth(0, ffKey(), false, t));
        uint8_t block[16];
        QVERIFY(m_rc->read16(0, block));
        block[15] ^= 0xFF;
        QCOMPARE(m_rc->mfcWrite(0, block), gen2);
        QCOMPARE(tag->blocks[15] == block[15], gen2);
    }

    void classicErrorsInSession_data()
    {
        QTest::addColumn<int>("kind");
        QTest::newRow("hard framing error") << 0;
        QTest::newRow("wrong CRC after decryption") << 2;
    }
    void classicErrorsInSession()
    {
        QFETCH(int, kind);
        auto tag = mfc();
        QVERIFY(m_rc->begin());
        OsrTag t;
        QVERIFY(m_rc->wakeup(t));
        QVERIFY(m_rc->mfcAuth(4, ffKey(), false, t));
        (kind == 0 ? chip().hardErrorIn : chip().corruptIn) = 1;
        uint8_t block[16];
        QVERIFY(!m_rc->read16(4, block));
        // As the firmware recovers: stop, halt, select, auth
        m_rc->mfcStop();
        m_rc->halt();
        QVERIFY(m_rc->wakeup(t));
        QVERIFY(m_rc->mfcAuth(4, ffKey(), false, t));
        QVERIFY(m_rc->read16(4, block));
    }

    void classicAuthOnNtag()
    {
        auto tag = ntag215();
        QVERIFY(m_rc->begin());
        OsrTag t;
        QVERIFY(m_rc->wakeup(t));
        QVERIFY(!m_rc->mfcAuth(4, ffKey(), false, t));
        m_rc->halt();
        QVERIFY(m_rc->wakeup(t));
        uint8_t page[16];
        QVERIFY(m_rc->read16(0, page));
    }

    void classicAuthWithoutTag()
    {
        QVERIFY(m_rc->begin());
        OsrTag t{};
        t.uidLen = 4;
        QVERIFY(!m_rc->mfcAuth(4, ffKey(), false, t));
    }

    void fieldOffEndsTheSession()
    {
        auto tag = mfc();
        QVERIFY(m_rc->begin());
        OsrTag t;
        QVERIFY(m_rc->wakeup(t));
        QVERIFY(m_rc->mfcAuth(4, ffKey(), false, t));
        m_rc->field(false);
        m_rc->field(true);
        const uint8_t cmd[2] = {0x30, 0x04};
        uint8_t rx[32], n = sizeof(rx), bits = 0;
        QCOMPARE(m_rc->transceive(cmd, 2, 0, true, rx, &n, &bits, 2), OSR_TIMEOUT);
        QCOMPARE(chip().txLog.back().isoA, uint8_t(0x00)); // in clear
        QVERIFY(m_rc->wakeup(t));
        QVERIFY(m_rc->mfcAuth(4, ffKey(), false, t));
        QCOMPARE(chip().air()->nested, 0);
    }

    void beginAgainEndsTheSession()
    {
        auto tag = mfc();
        QVERIFY(m_rc->begin());
        OsrTag t;
        QVERIFY(m_rc->wakeup(t));
        QVERIFY(m_rc->mfcAuth(4, ffKey(), false, t));
        QVERIFY(m_rc->begin());
        const uint8_t cmd[2] = {0x30, 0x04};
        uint8_t rx[32], n = sizeof(rx), bits = 0;
        QCOMPARE(m_rc->transceive(cmd, 2, 0, true, rx, &n, &bits, 2), OSR_TIMEOUT);
        QCOMPARE(chip().txLog.back().isoA, uint8_t(0x00)); // in clear
        QVERIFY(m_rc->wakeup(t));
        QVERIFY(m_rc->mfcAuth(4, ffKey(), false, t));
        QCOMPARE(chip().air()->nested, 0);
    }
};

QTEST_GUILESS_MAIN(TestSt25r3916)
#include "tst_st25r3916.moc"

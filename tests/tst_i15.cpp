// ISO 15693 requests and tag search
#include "fakenfcv.h"

#include <QTest>

#include <cstring>

using fake::Bytes;

class TestI15 : public QObject
{
    Q_OBJECT

private:
    fake::ReaderV m_reader;

    void put(std::vector<std::shared_ptr<fake::TagV>> tags)
    {
        m_reader = fake::ReaderV();
        m_reader.air.tags = std::move(tags);
        m_reader.air.power(true);
    }
    // Printed UIDs found, sorted
    std::vector<Bytes> found(uint8_t max = 8)
    {
        OsrI15Tag tags[16];
        std::vector<Bytes> out;
        const uint8_t n = osrI15Inventory(m_reader, tags, max);
        for (uint8_t i = 0; i < n; i++)
            out.push_back(Bytes(std::rbegin(tags[i].uid), std::rend(tags[i].uid)));
        std::sort(out.begin(), out.end());
        return out;
    }
    OsrStatus ask(const fake::TagV &tag, const Bytes &data, bool option, Bytes *reply)
    {
        uint8_t rx[255], n = sizeof(rx);
        const OsrStatus st = osrI15Request(m_reader, tag.uid.data(), data.data(), uint8_t(data.size()),
                                           option, rx, &n);
        *reply = Bytes(rx, rx + n);
        return st;
    }

private slots:
    // CRC-16/X-25, check value of "123456789" is 906E
    void crc()
    {
        uint8_t c[2];
        osrCrc15(reinterpret_cast<const uint8_t *>("123456789"), 9, c);
        QCOMPARE(int(c[0]), 0x6E);
        QCOMPARE(int(c[1]), 0x90);
        osrCrc15(nullptr, 0, c);
        QCOMPARE(int(c[0] | c[1]), 0);
    }

    void inventoryFrame()
    {
        auto tag = fake::slix2();
        tag->dsfid = 0xA5;
        put({tag});
        OsrI15Tag t{};
        QCOMPARE(int(osrI15Inventory(m_reader, &t, 1)), 1);
        QCOMPARE(m_reader.frames, 1);
        QCOMPARE(int(t.dsfid), 0xA5);
        QCOMPARE(int(t.uid[7]), 0xE0); // LSB first on the air
        QCOMPARE(int(t.uid[0]), 0xBC);
        QCOMPARE(tag->unreadable, 0);
    }

    void severalTags_data()
    {
        QTest::addColumn<int>("count");
        QTest::addColumn<bool>("topBit");
        for (int n : {0, 1, 2, 3, 8}) {
            QTest::addRow("%d, first bits differ", n) << n << false;
            QTest::addRow("%d, last bits differ", n) << n << true;
        }
    }
    void severalTags()
    {
        QFETCH(int, count);
        QFETCH(bool, topBit);
        std::vector<std::shared_ptr<fake::TagV>> tags;
        std::vector<Bytes> want;
        for (int i = 0; i < count; i++) {
            Bytes uid{0xE0, 0x04, 0x01, 0x10, 0, 0, 0, 0x55};
            uid[topBit ? 1 : 7] = uint8_t(uid[topBit ? 1 : 7] + i);
            want.push_back(uid);
            tags.push_back(fake::slix2(uid));
        }
        std::sort(want.begin(), want.end());
        put(tags);
        QVERIFY(found() == want);
        QVERIFY2(m_reader.frames <= 160, qPrintable(QString::number(m_reader.frames)));
    }

    void stopsAtTheLimit()
    {
        std::vector<std::shared_ptr<fake::TagV>> tags;
        for (int i = 0; i < 5; i++)
            tags.push_back(fake::slix2({0xE0, 0x04, 0x01, 0x10, 0, 0, 0, uint8_t(i)}));
        put(tags);
        QCOMPARE(found(2).size(), size_t(2));
        QCOMPARE(found(1).size(), size_t(1));
    }

    void noiseEnds()
    {
        put({fake::slix2()});
        m_reader.noise = true;
        QVERIFY(found().empty());
        QVERIFY(m_reader.frames <= 160);
    }

    // Valid CRC, but no inventory answer
    void oddInventoryAnswers_data()
    {
        QTest::addColumn<bool>("errorFlag");
        QTest::addColumn<int>("bytes");
        QTest::newRow("error flag") << true << 10;
        QTest::newRow("too short") << false << 9;
        QTest::newRow("too long") << false << 11;
    }
    void oddInventoryAnswers()
    {
        QFETCH(bool, errorFlag);
        QFETCH(int, bytes);
        auto tag = fake::slix2();
        put({tag});
        Bytes good{0x00, 0x00};
        good.insert(good.end(), tag->uid.begin(), tag->uid.end());
        Bytes a = good;
        a[0] = uint8_t(errorFlag);
        a.resize(size_t(bytes), 0);
        m_reader.answerAlways = a;
        QVERIFY(found().empty());
        QVERIFY(!osrI15Present(m_reader, tag->uid.data()));
        m_reader.answerAlways = good;
        QVERIFY(osrI15Present(m_reader, tag->uid.data()));
        // The UID must fit the mask
        uint8_t other[8];
        std::memcpy(other, tag->uid.data(), 8);
        other[3] ^= 0x10;
        QVERIFY(!osrI15Present(m_reader, other));
    }

    // One garbled answer: the longer masks find it
    void garbledOnce()
    {
        auto tag = fake::slix2();
        put({tag});
        m_reader.garbleNext = 1;
        QCOMPARE(found().size(), size_t(1));
        m_reader.garbleNext = 2;
        QVERIFY(osrI15Present(m_reader, tag->uid.data()));
        m_reader.garbleNext = 3;
        QVERIFY(!osrI15Present(m_reader, tag->uid.data()));
    }

    void presentMeansThisTag()
    {
        auto one = fake::slix2();
        auto two = fake::st25dv();
        put({one, two});
        QVERIFY(osrI15Present(m_reader, one->uid.data()));
        QVERIFY(osrI15Present(m_reader, two->uid.data()));
        uint8_t other[8];
        std::memcpy(other, one->uid.data(), 8);
        other[7] ^= 0x01; // last bit of the mask counts
        QVERIFY(!osrI15Present(m_reader, other));
        one->gone = true;
        QVERIFY(!osrI15Present(m_reader, one->uid.data()));
    }

    void requestsReachOneTag()
    {
        auto one = fake::slix2();
        auto two = fake::slix2({0xE0, 0x04, 0x01, 0x10, 1, 2, 3, 4});
        put({one, two});
        Bytes r;
        QCOMPARE(ask(*one, {0x21, 5, 1, 2, 3, 4}, false, &r), OSR_OK);
        QVERIFY(r == Bytes{0x00});
        QVERIFY(one->blocks[5] == (Bytes{1, 2, 3, 4}));
        QVERIFY(two->blocks[5] == Bytes(4, 0));
        QCOMPARE(two->writes, 0);
        QCOMPARE(ask(*one, {0x20, 5}, true, &r), OSR_OK);
        QVERIFY(r == (Bytes{0, 0, 1, 2, 3, 4})); // flags, lock status, block
        one->locked.insert(5);
        QCOMPARE(ask(*one, {0x20, 5}, true, &r), OSR_OK);
        QCOMPARE(int(r[1]), 1);
    }

    void tagErrorsComeBack()
    {
        auto tag = fake::st25dv();
        put({tag});
        Bytes r;
        QCOMPARE(ask(*tag, {0x20, 200}, false, &r), OSR_OK);
        QVERIFY(r == (Bytes{0x01, 0x10}));
        tag->gone = true;
        QCOMPARE(ask(*tag, {0x20, 0}, false, &r), OSR_TIMEOUT);
        QVERIFY(r.empty());
    }

    // Manufacturer code before the UID
    void customRequest()
    {
        auto tag = fake::slix2();
        put({tag});
        Bytes r;
        QCOMPARE(ask(*tag, {0xB2, 0x04}, false, &r), OSR_OK);
        QCOMPARE(tag->others, 1);
        QCOMPARE(ask(*tag, {0xB2}, false, &r), OSR_ERROR);
        QCOMPARE(tag->others, 1);
    }

    void requestLengths()
    {
        auto tag = fake::slix2();
        put({tag});
        Bytes r;
        const int before = m_reader.frames;
        QCOMPARE(ask(*tag, {}, false, &r), OSR_ERROR);
        QCOMPARE(ask(*tag, Bytes(OSR_I15_MAX_DATA + 1, 0x20), false, &r), OSR_ERROR);
        QCOMPARE(m_reader.frames, before);
        QCOMPARE(ask(*tag, Bytes(OSR_I15_MAX_DATA, 0x20), false, &r), OSR_OK);
        QCOMPARE(m_reader.frames, before + 1);
    }

    void readOnlyCodes()
    {
        std::vector<int> codes;
        for (int c = 0; c < 256; c++)
            if (osrI15ReadOnly(uint8_t(c)))
                codes.push_back(c);
        QVERIFY(codes == (std::vector<int>{0x20, 0x23, 0x2B, 0x2C, 0x30, 0x33, 0x3B, 0x3C}));
    }
};

QTEST_GUILESS_MAIN(TestI15)
#include "tst_i15.moc"

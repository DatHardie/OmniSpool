// Checks for every reader driver
#ifndef READERCHECKS_H
#define READERCHECKS_H

#include "fakenfcv.h"
#include "fakerc522.h"

#include <QTest>

#include <functional>

namespace checks {

using fake::Bytes;

inline const uint8_t KeyA[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
inline const uint8_t KeyB[6] = {0xA1, 0xB2, 0xC3, 0xD4, 0xE5, 0xF6};

// Answers as told, keeps every command
class OddTag : public fake::Tag14A
{
public:
    using Answer = std::function<fake::Reply(const Bytes &)>;
    explicit OddTag(Answer answer)
        : Tag14A({0xDE, 0xAD, 0xBE, 0xEF}, 0x0004, 0x08), m_answer(std::move(answer))
    {
    }
    fake::Reply command(const Bytes &frame, bool) override
    {
        commands.push_back(frame);
        return m_answer(frame);
    }
    std::vector<Bytes> commands;

private:
    Answer m_answer;
};

// Different keys A and B
template<class Reader, class Chip>
void classicKeys(Reader &rc, Chip &chip)
{
    auto tag = std::make_shared<fake::Mfc1k>(Bytes{0xDE, 0xAD, 0xBE, 0xEF});
    tag->setKeyB(15, Bytes(KeyB, KeyB + 6));
    chip.setTag(tag);
    QVERIFY(rc.begin());
    OsrTag t{};
    const auto tryKey = [&](const uint8_t *key, bool b) {
        rc.halt();
        for (int i = 0; i < 3; i++) {
            if (rc.wakeup(t))
                return rc.mfcAuth(63, key, b, t);
        }
        return false;
    };
    QVERIFY(tryKey(KeyA, false));
    QCOMPARE(tag->authFails, 0);
    QVERIFY(tryKey(KeyB, true));
    QCOMPARE(tag->authFails, 0);
    QVERIFY(!tryKey(KeyA, true));
    QVERIFY(!tryKey(KeyB, false));
    QCOMPARE(tag->authFails, 2);
}

// 7-byte UID: the last four bytes count (AN10927)
template<class Reader, class Chip>
void classicSevenByteUid(Reader &rc, Chip &chip)
{
    auto tag = std::make_shared<fake::Mfc1k>(Bytes{0x04, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66});
    chip.setTag(tag);
    QVERIFY(rc.begin());
    OsrTag t{};
    QVERIFY(rc.wakeup(t));
    QCOMPARE(t.uidLen, uint8_t(7));
    QVERIFY(rc.mfcAuth(4, KeyA, false, t));
}

// Wakeup without halt: the old session must end
template<class Reader, class Chip>
void wakeupInSession(Reader &rc, Chip &chip)
{
    chip.setTag(std::make_shared<fake::Mfc1k>(Bytes{0xDE, 0xAD, 0xBE, 0xEF}));
    QVERIFY(rc.begin());
    OsrTag t{};
    QVERIFY(rc.wakeup(t));
    QVERIFY(rc.mfcAuth(4, KeyA, false, t));
    if (!rc.wakeup(t)) // plain WUPA is garbage for the tag once
        QVERIFY(rc.wakeup(t));
    QVERIFY(rc.mfcAuth(8, KeyA, false, t));
}

// Answers within the frame time, later ones not
template<class Reader, class Chip>
void slowTag(Reader &rc, Chip &chip)
{
    auto tag = std::make_shared<fake::Ntag>(Bytes{0x04, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66}, 0x83, 0x11);
    chip.setTag(tag);
    QVERIFY(rc.begin());
    OsrTag t{};
    QVERIFY(rc.wakeup(t));
    uint8_t out[16];
    tag->replyMs = 20;
    QVERIFY(rc.read16(4, out));
    const uint8_t data[4] = {1, 2, 3, 4};
    QVERIFY(rc.ulWrite(4, data));
    tag->replyMs = 60;
    QVERIFY(!rc.read16(4, out));
}

// Odd answers are no success
template<class Reader, class Chip>
void oddAnswers(Reader &rc, Chip &chip)
{
    fake::Reply answer;
    auto tag = std::make_shared<OddTag>([&answer](const Bytes &) { return answer; });
    chip.setTag(tag);
    QVERIFY(rc.begin());
    OsrTag t{};
    QVERIFY(rc.wakeup(t));
    uint8_t out[16];
    answer = fake::Frame{fake::withCrc({1, 2, 3, 4}), 0}; // READ with 4 bytes
    QVERIFY(!rc.read16(4, out));
    answer = fake::Frame{fake::withCrc(Bytes(16, 0x55)), 0};
    QVERIFY(rc.read16(4, out));
    const uint8_t cmd[2] = {0xA0, 0x04};
    answer = fake::ack();
    QCOMPARE(int(rc.ack(cmd, 2)), 1);
    answer = fake::Frame{{0x0A}, 0}; // a whole byte is no ACK
    QCOMPARE(int(rc.ack(cmd, 2)), -1);
    for (const fake::Frame &bad : {fake::Frame{{0x0A, 0x0A}, 0}, fake::Frame{fake::withCrc({1, 2}), 3}}) {
        answer = bad; // too short, last byte incomplete
        uint8_t rx[18], len = sizeof(rx), bits = 0;
        QCOMPARE(rc.transceive(cmd, 2, 0, true, rx, &len, &bits, OSR_FRAME_MS), OSR_ERROR);
    }
    // After a NAK no data part
    int n = 0;
    answer = fake::nak(0x04);
    auto picky = std::make_shared<OddTag>([&n](const Bytes &) { return n++ ? fake::ack() : fake::nak(0x04); });
    chip.setTag(picky);
    for (int i = 0; i < 3 && !rc.wakeup(t); i++) { }
    picky->commands.clear();
    const uint8_t data[16] = {};
    QVERIFY(!rc.mfcWrite(4, data));
    QCOMPARE(int(picky->commands.size()), 1);
}

// Several tags: none is selected, the reason is told
inline void severalTags_data()
{
    QTest::addColumn<QList<QByteArray>>("uids");
    const auto row = [](const char *name, const QList<QByteArray> &uids) {
        QList<QByteArray> bytes;
        for (const QByteArray &uid : uids)
            bytes << QByteArray::fromHex(uid);
        QTest::newRow(name) << bytes;
    };
    row("bit 1", {"DEADBEE1", "DFADBEE0"});
    row("bit 8", {"DEADBEE1", "DEACBEE1"});
    row("bit 12", {"11002233", "11082233"});
    row("bit 12, other order", {"11082233", "11002233"});
    row("bit 32", {"11223344", "112233C4"});
    row("second cascade level", {"04112233445566", "04112233C45566"});
    row("4 and 7 bytes, other ATQA", {"04112233445566", "DEADBEEF"});
    row("three tags, bits 12 and 20", {"11002233", "11082233", "11082A33"});
}
template<class Reader, class Chip>
void severalTags(Reader &rc, Chip &chip)
{
    QFETCH(QList<QByteArray>, uids);
    std::vector<std::shared_ptr<fake::Tag14A>> tags;
    chip.setTag(nullptr);
    for (const QByteArray &uid : uids) {
        tags.push_back(std::make_shared<fake::Tag14A>(Bytes(uid.begin(), uid.end()),
                                                      uid.size() == 7 ? 0x0044 : 0x0004, 0x08));
        chip.addTag(tags.back());
    }
    QVERIFY(rc.begin());
    OsrTag t{};
    for (int i = 0; i < 3; i++) {
        QVERIFY(!rc.wakeup(t));
        QVERIFY(rc.several());
        for (const auto &tag : tags)
            QVERIFY(tag->state != fake::Tag14A::Active);
        rc.halt(); // ends their READY state
    }
    // Nothing there is something else
    chip.setTag(nullptr);
    QVERIFY(!rc.wakeup(t));
    QVERIFY(!rc.several());
    // The one left is found again
    chip.setTag(tags.front());
    QVERIFY(rc.wakeup(t) || rc.wakeup(t));
    QVERIFY(!rc.several());
    QCOMPARE(QByteArray(reinterpret_cast<const char *>(t.uid), t.uidLen), uids.front());
}

// The third reply is the SAK
template<class Reader, class Chip>
void corruptSak(Reader &rc, Chip &chip)
{
    chip.setTag(std::make_shared<fake::Mfc1k>(Bytes{0xDE, 0xAD, 0xBE, 0xEF}, false));
    QVERIFY(rc.begin());
    OsrTag t{};
    chip.corruptIn = 3;
    QVERIFY(!rc.wakeup(t));
    QVERIFY(rc.wakeup(t) || rc.wakeup(t));
}

// ISO 15693 and back, both tag kinds
template<class Reader, class Chip>
void i15Both(Reader &rc, Chip &chip)
{
    auto a = std::make_shared<fake::Ntag>(Bytes{0x04, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66}, 0x83, 0x11);
    auto v = fake::slix2();
    chip.setTag(a);
    chip.addTag(v);
    QVERIFY(rc.begin());
    QVERIFY(rc.i15());
    OsrTag t{};
    OsrI15Tag i[2];
    for (int round = 0; round < 2; round++) {
        QVERIFY(rc.wakeup(t));
        QCOMPARE(int(t.uidLen), 7);
        rc.field(false);
        QVERIFY(rc.i15Field());
        QVERIFY(rc.fieldIsOn());
        QCOMPARE(int(osrI15Inventory(rc, i, 2)), 1);
        QCOMPARE(Bytes(i[0].uid, i[0].uid + 8), v->uid);
        rc.field(false);
        rc.field(true);
    }
}

// Reading, writing, tag errors, a slow write
template<class Reader, class Chip>
void i15Memory(Reader &rc, Chip &chip)
{
    auto v = fake::slix2();
    v->slowMs = 20; // longest write (ISO 15693-3)
    chip.addTag(v);
    QVERIFY(rc.begin());
    rc.field(false);
    QVERIFY(rc.i15Field());
    uint8_t rx[255], n = sizeof(rx);
    const uint8_t write[6] = {0x21, 7, 0xCA, 0xFE, 0x00, 0x01};
    QCOMPARE(osrI15Request(rc, v->uid.data(), write, 6, false, rx, &n), OSR_OK);
    QCOMPARE(Bytes(rx, rx + n), Bytes{0x00});
    QCOMPARE(v->blocks[7], (Bytes{0xCA, 0xFE, 0x00, 0x01}));
    // Longest answer: 49 blocks with lock status
    const uint8_t read[3] = {0x23, 0, 48};
    n = sizeof(rx);
    QCOMPARE(osrI15Request(rc, v->uid.data(), read, 3, true, rx, &n), OSR_OK);
    QCOMPARE(int(n), 1 + 49 * 5);
    QCOMPARE(Bytes(rx + 1 + 7 * 5, rx + 1 + 8 * 5), (Bytes{0x00, 0xCA, 0xFE, 0x00, 0x01}));
    // Longer than the buffer
    const uint8_t all[3] = {0x23, 0, 79};
    n = sizeof(rx);
    QCOMPARE(osrI15Request(rc, v->uid.data(), all, 3, false, rx, &n), OSR_ERROR);
    const uint8_t beyond[2] = {0x20, 200};
    n = sizeof(rx);
    QCOMPARE(osrI15Request(rc, v->uid.data(), beyond, 2, false, rx, &n), OSR_OK);
    QCOMPARE(Bytes(rx, rx + n), (Bytes{0x01, 0x0F}));
    v->gone = true;
    n = sizeof(rx);
    QCOMPARE(osrI15Request(rc, v->uid.data(), read, 3, true, rx, &n), OSR_TIMEOUT);
    QCOMPARE(int(n), 0);
}

// Too short for flags and CRC
template<class Reader, class Chip>
void i15ShortAnswers(Reader &rc, Chip &chip)
{
    auto v = fake::slix2();
    chip.addTag(v);
    QVERIFY(rc.begin());
    QVERIFY(rc.i15Field());
    const uint8_t info = 0x2B;
    uint8_t rx[255], n = 0;
    for (const Bytes &b : {Bytes{0x00}, Bytes{0x00, 0x00}, fake::withCrc15({})}) {
        v->garbled = b;
        n = sizeof(rx);
        QCOMPARE(osrI15Request(rc, v->uid.data(), &info, 1, false, rx, &n), OSR_ERROR);
        QVERIFY(!osrI15Present(rc, v->uid.data()));
    }
    v->garbled = fake::withCrc15({0x00});
    n = sizeof(rx);
    QCOMPARE(osrI15Request(rc, v->uid.data(), &info, 1, false, rx, &n), OSR_OK);
    QCOMPARE(Bytes(rx, rx + n), Bytes{0x00});
}

template<class Reader, class Chip>
void i15Several(Reader &rc, Chip &chip)
{
    for (uint8_t i = 0; i < 4; i++)
        chip.addTag(fake::slix2({0xE0, 0x04, 0x01, 0x10, i, 0, 0, uint8_t(i / 2)}));
    QVERIFY(rc.begin());
    QVERIFY(rc.i15Field());
    OsrI15Tag t[8];
    QCOMPARE(int(osrI15Inventory(rc, t, 8)), 4);
    if (rc.i15Collisions())
        return;
    // Quiet until the field goes off
    QCOMPARE(int(osrI15Inventory(rc, t, 8)), 0);
    rc.field(false);
    QVERIFY(rc.i15Field());
    QCOMPARE(int(osrI15Inventory(rc, t, 8)), 4);
}

} // namespace checks

#endif // READERCHECKS_H

// Checks for every reader driver
#ifndef READERCHECKS_H
#define READERCHECKS_H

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

} // namespace checks

#endif // READERCHECKS_H

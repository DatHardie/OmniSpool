// Checks for every reader driver
#ifndef READERCHECKS_H
#define READERCHECKS_H

#include "fakenfcv.h"
#include "fakerc522.h"

#include <utility>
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

// Gen 1a: 40h (7 bits), 43h, no select
class BackdoorTag : public fake::Mfc1k
{
public:
    using Mfc1k::Mfc1k;
    fake::Reply handle(const Bytes &frame, uint8_t txBits, bool readerCrypto) override
    {
        const bool first = frame == Bytes{0x40} && txBits == 7 && doors > 0;
        const bool second = frame == Bytes{0x43} && !txBits && open && doors > 1;
        if (state == Off || (!first && !second))
            return Mfc1k::handle(frame, txBits, readerCrypto);
        open = first;
        return fake::ack();
    }
    bool open = false;
    int doors = 2; // Gen 1b: 40h only
};

// The frames that find and open magic tags
template<class Reader, class Chip>
void magicFrames(Reader &rc, Chip &chip, uint8_t offered = OSR_RAW_BITS | OSR_RAW_NOCRC)
{
    QCOMPARE(rc.raw(), offered);
    const Bytes uid{0xDE, 0xAD, 0xBE, 0xEF};
    for (const bool magic : {true, false}) {
        chip.setTag(magic ? std::make_shared<BackdoorTag>(uid) : std::make_shared<fake::Mfc1k>(uid));
        QVERIFY(rc.begin());
        rc.field(true);
        for (const std::pair<uint8_t, uint8_t> f : {std::pair<uint8_t, uint8_t>{0x40, 7}, {0x43, 0}}) {
            uint8_t rx[4], n = sizeof(rx), bits = 0;
            const OsrStatus st = rc.transceive(&f.first, 1, f.second, false, rx, &n, &bits, 30);
            QCOMPARE(st, magic ? OSR_OK : OSR_TIMEOUT);
            QVERIFY(!magic || (n == 1 && bits == 4 && (rx[0] & 0x0F) == 0x0A));
        }
    }
}

// Loses the n-th answer, or refuses writes
class LossyClassic : public fake::Mfc1k
{
public:
    using Mfc1k::Mfc1k;
    // Still saving: misses frames after the lost answer
    fake::Reply handle(const Bytes &frame, uint8_t txBits, bool readerCrypto) override
    {
        if (isLost && deaf > 0) {
            if (--deaf == 0)
                toIdle();
            return std::nullopt;
        }
        return Mfc1k::handle(frame, txBits, readerCrypto);
    }
    fake::Reply command(const Bytes &frame, bool authed) override
    {
        const bool write = frame.size() == 4 && frame[0] == 0xA0;
        if (authed && write && refuse) {
            toIdle();
            return fake::nak(0x04);
        }
        if (authed && write && loseWrites) {
            toIdle();
            return std::nullopt;
        }
        fake::Reply r = Mfc1k::command(frame, authed);
        if (r && lose > 0 && --lose == 0) {
            isLost = true;
            lose = std::exchange(loseNext, 0);
            return std::nullopt;
        }
        if (r && frame[0] == 0x30 && loseRead > 0 && --loseRead == 0)
            return std::nullopt;
        if (r && hideKeyB && frame[0] == 0x30 && frame[1] % 4 == 3) {
            Bytes b(r->bytes.begin(), r->bytes.end() - 2);
            std::fill(b.begin() + 10, b.end(), 0);
            r->bytes = fake::withCrc(b);
        }
        return r;
    }
    int lose = 0;
    int loseNext = 0; // lose after that, counted from there
    int loseRead = 0; // the same for a READ
    int deaf = 0;
    bool isLost = false;
    bool refuse = false;
    bool loseWrites = false;
    bool hideKeyB = false;
};

// The next sector within the open session
template<class Reader, class Chip>
void nextSector(Reader &rc, Chip &chip)
{
    const uint8_t key[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    const auto tag = std::make_shared<fake::Mfc1k>(Bytes{0xDE, 0xAD, 0xBE, 0xEF});
    chip.setTag(tag);
    QVERIFY(rc.begin());
    OsrTag t{};
    uint8_t out[16];
    QVERIFY(rc.wakeup(t));
    for (uint8_t block = 0; block < 64; block = uint8_t(block + 4)) {
        QVERIFY2(rc.mfcAuth(block, key, false, t), qPrintable(QString::number(block)));
        QVERIFY(rc.read16(block, out));
    }
    QCOMPARE(tag->authFails, 0);
    chip.setTag(nullptr); // no answer is no login
    QVERIFY(!rc.mfcAuth(4, key, false, t));
}

// A lost WRITE answer: no refusal, no success
template<class Reader, class Chip>
void lostWriteAnswer(Reader &rc, Chip &chip)
{
    static int waited;
    // Not the field reset after another tag
    const auto wait = [](uint16_t ms) { waited += ms == OSR_FRAME_MS ? ms : 0; };
    const Bytes uid{0xDE, 0xAD, 0xBE, 0xEF};
    Bytes data(16, 0x3C), newKeys(KeyB, KeyB + 6), block0(16, 0x11);
    newKeys.insert(newKeys.end(), {0x78, 0x77, 0x88, 0x69, 1, 2, 3, 4, 5, 6});
    const Bytes otherB{0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x07, 0x80, 0x69, 1, 2, 3, 4, 5, 6};
    Bytes zeroB = otherB;
    std::fill(zeroB.begin() + 10, zeroB.end(), 0);
    const Bytes otherBits{0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x78, 0x77, 0x88, 0x69, 9, 8, 7, 6, 5, 4}; // key B of the tag
    const Bytes final{0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x77, 0x8F, 0x08, 0x69, 9, 8, 7, 6, 5, 4};
    const Bytes newUid{0x01, 0x02, 0x03, 0x04, 0x04, 0x08};
    std::copy(newUid.begin(), newUid.end(), block0.begin());
    const Bytes before5(16, 0);
    struct Case
    {
        const char *name;
        uint8_t block;
        Bytes data;
        int lose; // 1: answer to the command, 2: to data
        bool refuse, hideKeyB, keyB, away, good;
        int writes;
    };
    const Case cases[] = {
        {"data, stored", 5, data, 2, false, false, false, false, true, 1},
        {"data with key B, stored", 5, data, 2, false, false, true, false, true, 1},
        {"data with key B, not stored", 5, data, 1, false, false, true, false, true, 2},
        {"data, not stored", 5, data, 1, false, false, false, false, true, 2},
        {"data, refused", 5, data, 0, true, false, false, false, false, 0},
        {"data, refused, there already", 5, before5, 0, true, false, false, false, true, 0},
        {"trailer, stored", 7, newKeys, 2, false, false, false, false, true, 1},
        {"trailer, stored, key B hidden", 7, newKeys, 2, false, true, false, false, true, 1},
        {"trailer, not stored", 7, newKeys, 1, false, false, false, false, true, 2},
        {"trailer with key B, stored", 7, newKeys, 2, false, true, true, false, true, 1},
        {"trailer with key B, not stored", 7, newKeys, 1, false, true, true, false, true, 2},
        {"only key B, stored", 7, otherB, 2, false, true, false, false, true, 1},
        {"only key B, refused", 7, otherB, 0, true, false, false, false, false, 0},
        {"only key B, hidden, refused", 7, otherB, 0, true, true, false, false, false, 0},
        {"key B of zeros, hidden, stored", 7, zeroB, 2, false, true, false, false, true, 1},
        {"key B of zeros, hidden, not stored", 7, zeroB, 1, false, true, true, false, true, 2},
        {"key B of zeros, hidden, refused", 7, zeroB, 0, true, true, true, false, false, 0},
        {"only access bits, stored", 7, otherBits, 2, false, false, false, false, true, 1},
        {"only access bits, refused", 7, otherBits, 0, true, false, false, false, false, 0},
        {"final trailer, stored", 7, final, 2, false, false, false, false, true, 1},
        {"final trailer, not stored", 7, final, 1, false, false, false, false, true, 2},
        {"final trailer, refused", 7, final, 0, true, false, false, false, false, 0},
        {"block 0, refused", 0, block0, 0, true, false, false, false, false, 0},
        {"block 0, stored", 0, block0, 2, false, false, false, false, true, 1},
        {"block 0, not stored", 0, block0, 1, false, false, false, false, true, 2},
        {"another tag", 5, data, 1, false, false, false, true, false, 1},
    };
    for (int i = 0; i < int(2 * std::size(cases)); i++) {
        const Case &c = cases[i / 2];
        auto tag = std::make_shared<LossyClassic>(uid, true);
        const uint8_t oldB[6] = {9, 8, 7, 6, 5, 4};
        const uint8_t *const key = c.keyB ? oldB : KeyA;
        tag->setKeyB(c.block / 4, Bytes(oldB, oldB + 6));
        chip.setTag(tag);
        QVERIFY2(rc.begin(), c.name);
        OsrTag t{};
        QVERIFY2(rc.wakeup(t), c.name);
        QVERIFY2(rc.mfcAuth(c.block, key, c.keyB, t), c.name);
        tag->lose = c.lose;
        tag->deaf = i % 2 * 2; // the halt and the wakeup
        tag->refuse = c.refuse;
        tag->hideKeyB = c.hideKeyB;
        const Bytes before = tag->blocks;
        QVERIFY2(!rc.mfcWrite(c.block, c.data.data()), c.name);
        auto other = std::make_shared<LossyClassic>(Bytes{0xCA, 0xFE, 0x00, 0x01}, true);
        if (c.away)
            chip.setTag(other);
        waited = 0;
        QVERIFY2(rc.mfcWriteAgain(c.block, c.data.data(), key, c.keyB, t, wait) == c.good, c.name);
        // PN532 counts every try there
        const bool once = !rc.seesNak() && (c.block == 0 || c.data == final);
        QCOMPARE(waited, (c.good || c.away ? 1 : once ? 2 : OSR_REFUSALS) * OSR_FRAME_MS);
        QCOMPARE(tag->writes, c.writes);
        QCOMPARE(other->writes, 0);
        Bytes want = before;
        if (c.good)
            std::copy(c.data.begin(), c.data.end(), want.begin() + c.block * 16);
        QVERIFY2(tag->blocks == want, c.name);
        if (c.good && c.block == 5) { // the next block needs no login
            uint8_t out[16];
            QVERIFY2(rc.read16(4, out), c.name);
        }
    }
    // The look at the block may garble once
    auto tag = std::make_shared<LossyClassic>(uid, true);
    chip.setTag(tag);
    QVERIFY(rc.begin());
    OsrTag t{};
    QVERIFY(rc.wakeup(t));
    QVERIFY(rc.mfcAuth(5, KeyA, false, t));
    tag->lose = 2;
    tag->loseRead = 1;
    QVERIFY(!rc.mfcWrite(5, data.data()));
    QVERIFY(rc.mfcWriteAgain(5, data.data(), KeyA, false, t, wait));
    QCOMPARE(tag->writes, 1);
    // Two answers lost, stored at the second
    for (const auto &[block, bytes] : {std::pair<uint8_t, Bytes>{5, data}, {7, newKeys}}) {
        tag = std::make_shared<LossyClassic>(uid, true);
        chip.setTag(tag);
        QVERIFY(rc.begin());
        QVERIFY(rc.wakeup(t));
        QVERIFY(rc.mfcAuth(block, KeyA, false, t));
        tag->lose = 1;
        tag->loseNext = block == 5 ? 3 : 2; // READ, or no login to it
        QVERIFY(!rc.mfcWrite(block, bytes.data()));
        QVERIFY(rc.mfcWriteAgain(block, bytes.data(), KeyA, false, t, wait));
        QCOMPARE(tag->writes, 2);
        QVERIFY(std::equal(bytes.begin(), bytes.end(), tag->blocks.begin() + block * 16));
        // Neither stored: the third is
        tag->lose = 1;
        tag->loseNext = 2;
        QVERIFY(rc.mfcAuth(5, block == 5 ? KeyA : KeyB, false, t));
        const Bytes other(16, 0x77), last(16, 0x78);
        QVERIFY(!rc.mfcWrite(5, other.data()));
        QVERIFY(rc.mfcWriteAgain(5, other.data(), block == 5 ? KeyA : KeyB, false, t, wait));
        QVERIFY(std::equal(other.begin(), other.end(), tag->blocks.begin() + 5 * 16));
        // None ever stored: a failure
        tag->loseWrites = true;
        const Bytes before = tag->blocks;
        QVERIFY(!rc.mfcWrite(5, last.data()));
        QVERIFY(!rc.mfcWriteAgain(5, last.data(), block == 5 ? KeyA : KeyB, false, t, wait));
        QVERIFY(tag->blocks == before);
    }
}

// A 4-byte UID may start like a cascade
template<class Reader, class Chip>
void uidStartsWith88(Reader &rc, Chip &chip)
{
    chip.setTag(std::make_shared<fake::Mfc1k>(Bytes{0x88, 0x11, 0x22, 0x33}));
    QVERIFY(rc.begin());
    OsrTag t{};
    QVERIFY(rc.wakeup(t));
    QCOMPARE(int(t.uidLen), 4);
    QCOMPARE(QByteArray(reinterpret_cast<const char *>(t.uid), 4).toHex(), QByteArray("88112233"));
}

// Loses its next answer to a page write
class LossyNtag : public fake::Ntag
{
public:
    using Ntag::Ntag;
    fake::Reply command(const Bytes &frame, bool authed) override
    {
        const bool write = frame.size() == 8 && frame[0] == 0xA2;
        const fake::Reply r = Ntag::command(frame, authed);
        return write && std::exchange(lose, false) ? std::nullopt : r;
    }
    bool lose = false;
};

// A page is written again: the tag listens
template<class Reader, class Chip>
void lostPageAnswer(Reader &rc, Chip &chip)
{
    auto tag = std::make_shared<LossyNtag>(Bytes{0x04, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66}, 0x83, 0x11);
    chip.setTag(tag);
    QVERIFY(rc.begin());
    OsrTag t{};
    QVERIFY(rc.wakeup(t));
    const uint8_t page[4] = {0xCA, 0xFE, 0x00, 0x01};
    static std::vector<uint16_t> waits;
    waits.clear();
    const auto again = [](uint16_t ms) {
        waits.push_back(ms);
        return true;
    };
    tag->lose = true;
    QVERIFY(rc.ulWriteSure(4, page, again));
    QCOMPARE(tag->writes, 2);
    QCOMPARE(waits, std::vector<uint16_t>{OSR_FRAME_MS});
    uint8_t out[16];
    QVERIFY(rc.read16(4, out));
    QCOMPARE(Bytes(out, out + 4), Bytes(page, page + 4));
    QVERIFY(rc.ulWriteSure(5, page, again));
    QCOMPARE(tag->writes, 3); // once is enough
    QVERIFY(!rc.ulWriteSure(0xF0, page, again)); // refused stays refused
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

// Several tags: none is selected, the reason told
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

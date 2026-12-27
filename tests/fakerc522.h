// MFRC522 register model with ISO 14443-A tags.
// No Crypto1: only the auth state must agree
#ifndef FAKERC522_H
#define FAKERC522_H

#include <OsrReader.h>

#include <algorithm>
#include <cstdint>
#include <deque>
#include <memory>
#include <optional>
#include <vector>

namespace fake {

using Bytes = std::vector<uint8_t>;

struct Frame
{
    Bytes bytes;
    uint8_t lastBits = 0;
};
using Reply = std::optional<Frame>;

inline Bytes withCrc(Bytes b)
{
    uint8_t c[2];
    osrCrcA(b.data(), b.size(), c);
    b.push_back(c[0]);
    b.push_back(c[1]);
    return b;
}

// Body without CRC_A, empty if invalid
inline std::optional<Bytes> stripCrc(const Bytes &f)
{
    if (f.size() < 3)
        return std::nullopt;
    Bytes body(f.begin(), f.end() - 2);
    uint8_t c[2];
    osrCrcA(body.data(), body.size(), c);
    if (c[0] != f[f.size() - 2] || c[1] != f[f.size() - 1])
        return std::nullopt;
    return body;
}

inline Frame ack() { return {{0x0A}, 4}; }
inline Frame nak(uint8_t code) { return {{code}, 4}; }

class Tag14A
{
public:
    enum State { Off, Idle, Ready, Active, Halt };

    Tag14A(Bytes uid, uint16_t atqa, uint8_t sak) : m_uid(std::move(uid)), m_atqa(atqa), m_sak(sak) {}
    virtual ~Tag14A() = default;

    virtual Bytes uid() const { return m_uid; }
    virtual void powerOn() { state = Idle; authSector = -1; m_cl = 1; onPower(); }
    virtual void powerOff() { state = Off; authSector = -1; onPower(); }
    virtual void toIdle()
    {
        if (state != Off)
            state = Idle;
        authSector = -1;
    }

    std::vector<Bytes> levels() const
    {
        const Bytes u = uid();
        if (u.size() == 4)
            return {u};
        if (u.size() == 7)
            return {{0x88, u[0], u[1], u[2]}, {u[3], u[4], u[5], u[6]}};
        return {{0x88, u[0], u[1], u[2]}, {0x88, u[3], u[4], u[5]}, {u[6], u[7], u[8], u[9]}};
    }

    virtual Reply handle(const Bytes &frame, uint8_t txBits, bool readerCrypto)
    {
        if (state == Off)
            return std::nullopt;
        const bool authed = authSector >= 0;
        if (readerCrypto != authed) { // garbage for the tag
            if (state == Ready || state == Active)
                toIdle();
            return std::nullopt;
        }
        if (txBits == 7 && frame.size() == 1) {
            const uint8_t c = frame[0];
            if ((c == 0x26 && state == Idle) || (c == 0x52 && (state == Idle || state == Halt))) {
                state = Ready;
                m_cl = 1;
                authSector = -1;
                onWake();
                return Frame{{uint8_t(m_atqa & 0xFF), uint8_t(m_atqa >> 8)}, 0};
            }
            if (state == Ready || state == Active)
                toIdle();
            return std::nullopt;
        }
        static const uint8_t sel[3] = {0x93, 0x95, 0x97};
        if (state == Ready && frame.size() >= 2 && frame[0] == sel[m_cl - 1]) {
            const Bytes part = levels()[m_cl - 1];
            const uint8_t bcc = part[0] ^ part[1] ^ part[2] ^ part[3];
            // Anticollision: NVB = bytes << 4 | bits
            const int known = ((frame[1] >> 4) - 2) * 8 + (frame[1] & 0x0F);
            if (frame[1] < 0x70 && (frame[1] & 0x0F) < 8 && known >= 0 && known < 40
                && frame.size() == size_t(2 + (known + 7) / 8) && txBits == (known % 8)) {
                Bytes all = part;
                all.push_back(bcc);
                for (int i = 0; i < known; i++) {
                    if (((all[i / 8] ^ frame[2 + i / 8]) >> (i % 8)) & 1)
                        return std::nullopt; // other UID: silent, stays READY
                }
                Bytes out(all.begin() + known / 8, all.end());
                out[0] &= uint8_t(0xFF << (known % 8));
                return Frame{out, 0};
            }
            if (frame[1] == 0x70 && frame.size() == 9) {
                const auto body = stripCrc(frame);
                if (!body || !std::equal(part.begin(), part.end(), body->begin() + 2) || (*body)[6] != bcc)
                    return std::nullopt;
                const bool last = m_cl == int(levels().size());
                if (last)
                    state = Active;
                else
                    m_cl++;
                return Frame{withCrc({last ? m_sak : uint8_t(0x04)}), 0};
            }
            toIdle();
            return std::nullopt;
        }
        if (state == Ready) {
            toIdle();
            return std::nullopt;
        }
        if (state != Active)
            return std::nullopt;
        if (frame.size() == 4 && frame[0] == 0x50 && frame[1] == 0x00 && stripCrc(frame)) {
            state = Halt;
            authSector = -1;
            onWake();
            return std::nullopt;
        }
        return command(frame, authed);
    }

    virtual Reply command(const Bytes &, bool) { return std::nullopt; }
    virtual bool auth(const Bytes &) { return false; }
    virtual void onPower() {}
    virtual void onWake() {}

    State state = Off;
    int authSector = -1;
    int replyMs = 0; // answer delay, against the readers' timers

protected:
    Bytes m_uid;
    uint16_t m_atqa;
    uint8_t m_sak;
    int m_cl = 1;
};

// NTAG213/215/216, NXP data sheet Rev. 3.2
class Ntag : public Tag14A
{
public:
    // cfg0: page of CFG0; storage: GET_VERSION byte 6
    Ntag(Bytes uid7, uint8_t cfg0, uint8_t storage)
        : Tag14A(uid7, 0x0044, 0x00), m_cfg0(cfg0), m_storage(storage), pages((cfg0 + 4) * 4, 0)
    {
        pages[0] = uid7[0]; pages[1] = uid7[1]; pages[2] = uid7[2];
        pages[3] = 0x88 ^ uid7[0] ^ uid7[1] ^ uid7[2];
        std::copy(uid7.begin() + 3, uid7.end(), pages.begin() + 4);
        pages[8] = uid7[3] ^ uid7[4] ^ uid7[5] ^ uid7[6];
        pages[9] = 0x48;
        const uint8_t cc[4] = {0xE1, 0x10, 0x3E, 0x00}; // NTAG215
        std::copy(cc, cc + 4, pages.begin() + 12);
        const uint8_t cfg[8] = {0x04, 0x00, 0x00, 0xFF, 0x00, 0x05, 0x00, 0x00};
        std::copy(cfg, cfg + 8, pages.begin() + cfg0 * 4);
        std::fill(pages.begin() + (cfg0 + 2) * 4, pages.begin() + (cfg0 + 3) * 4, 0xFF);
    }
    void onPower() override
    {
        m_pwdOk = false;
        // CFGLCK applies from here on (Table 11)
        m_cfgLocked = pages[(m_cfg0 + 1) * 4] & 0x40;
        m_auth0 = pages[m_cfg0 * 4 + 3];
    }
    void onWake() override { m_pwdOk = false; }
    void toIdle() override { Tag14A::toIdle(); m_pwdOk = false; }
    int pageCount() const { return m_cfg0 + 4; }

    Reply command(const Bytes &frame, bool) override
    {
        const auto body = stripCrc(frame);
        if (!body)
            return std::nullopt;
        const Bytes &b = *body;
        const uint8_t auth0 = appliesLate ? m_auth0 : pages[m_cfg0 * 4 + 3];
        if (b[0] == 0x60 && b.size() == 1) {
            versions++;
            if (noVersion) {
                toIdle();
                return nak(0x00);
            }
            return Frame{withCrc({0x00, 0x04, 0x04, 0x02, 0x01, 0x00, m_storage, 0x03}), 0};
        }
        if (b[0] == 0x30 && b.size() == 2) {
            reads++;
            const bool hidden = (pages[(m_cfg0 + 1) * 4] & 0x80) && b[1] >= auth0 && !m_pwdOk; // PROT
            if (b[1] >= pageCount() || hidden) {
                toIdle();
                return nak(0x00);
            }
            Bytes out;
            for (int i = 0; i < 4; i++) {
                const int pg = (b[1] + i) % pageCount();
                const bool secret = pg == m_cfg0 + 2 || pg == m_cfg0 + 3;
                for (int j = 0; j < 4; j++)
                    out.push_back(secret ? 0 : pages[pg * 4 + j]);
            }
            return Frame{withCrc(out), 0};
        }
        if (b[0] == 0xA2 && b.size() == 6) {
            const int p = b[1];
            writes++;
            if (p < 2 || p >= pageCount() || (p >= auth0 && !m_pwdOk) || locked(p)) {
                toIdle();
                return nak(0x00);
            }
            if (p == badPage)
                return ack();
            // Lock bits and CC only gain bits (8.5.2-8.5.4)
            const bool ored = p == 2 || p == 3 || p == m_cfg0 - 1;
            for (int j = p == 2 ? 2 : 0; j < 4; j++) {
                uint8_t &to = pages[p * 4 + j];
                to = ored ? uint8_t(to | b[2 + j]) : b[2 + j];
            }
            return ack();
        }
        if (b[0] == 0x3C && b.size() == 2 && !signature.empty())
            return Frame{withCrc(signature), 0};
        if (b[0] == 0x1B && b.size() == 5) {
            // AUTHLIM (8.8.2): at the limit locked for good
            logins++;
            const int limit = pages[(m_cfg0 + 1) * 4] & 0x07;
            if (limit && refusedPwds >= limit) {
                toIdle();
                return nak(0x04);
            }
            if (std::equal(b.begin() + 1, b.end(), pages.begin() + (m_cfg0 + 2) * 4)) {
                m_pwdOk = true;
                refusedPwds = 0;
                return Frame{withCrc({pages[(m_cfg0 + 3) * 4], pages[(m_cfg0 + 3) * 4 + 1]}), 0};
            }
            refusedPwds += limit > 0;
            toIdle();
            return nak(0x00);
        }
        return std::nullopt;
    }

    bool locked(int page) const
    {
        if (page >= 3 && page <= 7)
            return pages[10] & (1 << page);
        if (page >= 8 && page <= 15)
            return pages[11] & (1 << (page - 8));
        if (page == m_cfg0 || page == m_cfg0 + 1)
            return m_cfgLocked;
        if (page < 16 || page > m_cfg0 - 2)
            return false;
        // NTAG213: 2 pages per bit, else 16 (8.5.3)
        const int bit = (page - 16) / (m_cfg0 == 0x29 ? 2 : 16);
        return pages[(m_cfg0 - 1) * 4 + bit / 8] & (1 << (bit % 8));
    }

    Bytes signature; // READ_SIG, empty: no answer
    Bytes pages;
    int writes = 0;           // A2h received
    int refusedPwds = 0;      // counted for AUTHLIM
    int logins = 0;           // PWD_AUTH received
    int reads = 0, versions = 0; // READ, GET_VERSION received
    bool noVersion = false;   // MIFARE Ultralight
    int badPage = -1;         // acknowledged, not stored
    bool appliesLate = false; // AUTH0 only from power-up on

private:
    uint8_t m_cfg0;
    uint8_t m_storage;
    bool m_pwdOk = false, m_cfgLocked = false;
    uint8_t m_auth0 = 0xFF;
};

// MIFARE Classic, transport keys; access bits ignored
class Mfc1k : public Tag14A
{
public:
    // UID of 4 or 7 bytes
    // SAK 09h: Mini, 18h: 4K
    Mfc1k(Bytes uid, bool gen2 = false, uint8_t sak = 0x08)
        : Tag14A(uid, uint16_t((uid.size() == 7 ? 0x40 : 0) | (sak == 0x18 ? 0x02 : 0x04)), sak),
          blocks(size_t(sak == 0x18 ? 256 : sak == 0x09 ? 20 : 64) * 16, 0), m_gen2(gen2)
    {
        std::copy(uid.begin(), uid.end(), blocks.begin());
        if (uid.size() == 4)
            blocks[4] = uid[0] ^ uid[1] ^ uid[2] ^ uid[3];
        for (int s = 0; s <= sectorOf(blockCount() - 1); s++) {
            uint8_t *t = trailer(s);
            std::fill(t, t + 6, 0xFF);
            t[6] = 0xFF; t[7] = 0x07; t[8] = 0x80; t[9] = 0x69;
            std::fill(t + 10, t + 16, 0xFF);
        }
    }
    Bytes uid() const override { return Bytes(blocks.begin(), blocks.begin() + int(m_uid.size())); }
    int blockCount() const { return int(blocks.size() / 16); }
    // From block 128 on 16 blocks per sector
    static int sectorOf(int block) { return block < 128 ? block / 4 : 32 + (block - 128) / 16; }
    static int trailerOf(int sector) { return sector < 32 ? sector * 4 + 3 : (sector - 32) * 16 + 143; }
    uint8_t *trailer(int sector) { return blocks.data() + trailerOf(sector) * 16; }
    void setKeyA(int sector, const Bytes &key) { std::copy(key.begin(), key.end(), trailer(sector)); }
    void setKeyB(int sector, const Bytes &key) { std::copy(key.begin(), key.end(), trailer(sector) + 10); }
    void onPower() override { m_pending = -1; }
    void toIdle() override { Tag14A::toIdle(); m_pending = -1; }

    bool auth(const Bytes &d) override
    {
        if (state != Active || d.size() != 12 || d[1] >= blockCount()) {
            toIdle();
            return false;
        }
        const int s = sectorOf(d[1]);
        const uint8_t *t = trailer(s) + (d[0] == 0x61 ? 10 : 0);
        const Bytes u = uid();
        if (!std::equal(d.begin() + 2, d.begin() + 8, t) || !std::equal(u.end() - 4, u.end(), d.begin() + 8)) {
            authFails++;
            toIdle();
            return false;
        }
        authSector = s;
        m_pending = -1;
        return true;
    }

    Reply command(const Bytes &frame, bool authed) override
    {
        const auto body = stripCrc(frame);
        const bool isData = authed && m_pending >= 0;
        writes += !isData && body && body->size() == 2 && (*body)[0] == 0xA0;
        if (!authed) {
            if (body)
                toIdle();
            return body ? Reply(nak(0x04)) : std::nullopt;
        }
        if (isData) {
            dataWrites++;
            const int blk = m_pending;
            m_pending = -1;
            if (!body || body->size() != 16) {
                toIdle();
                return nak(0x04);
            }
            if (blk != badBlock)
                std::copy(body->begin(), body->end(), blocks.begin() + blk * 16);
            return ack();
        }
        if (!body || body->size() != 2) {
            toIdle();
            return std::nullopt;
        }
        const uint8_t c = (*body)[0], blk = (*body)[1];
        if (blk >= blockCount() || sectorOf(blk) != authSector) {
            toIdle();
            return nak(0x04);
        }
        if (c == 0x30) {
            reads++;
            if (blk == deniedRead) {
                toIdle();
                return nak(0x04);
            }
            Bytes out(blocks.begin() + blk * 16, blocks.begin() + blk * 16 + 16);
            if (blk == trailerOf(sectorOf(blk)))
                std::fill(out.begin(), out.begin() + 6, 0);
            return Frame{withCrc(out), 0};
        }
        if (c == 0xA0) {
            if (blk == 0 && !m_gen2) {
                toIdle();
                return nak(0x04);
            }
            m_pending = blk;
            return ack();
        }
        toIdle();
        return nak(0x04);
    }

    Bytes blocks;
    int authFails = 0;
    int writes = 0;     // A0h received
    int dataWrites = 0; // and its data part
    int badBlock = -1;  // acknowledged, not stored
    int reads = 0;
    int deniedRead = -1; // by the access bits

private:
    bool m_gen2;
    int m_pending = -1;
};

// Registers of NXP MFRC522 Rev. 3.9 Table 20
class Rc522
{
public:
    Rc522() { softReset(); }

    void setTag(std::shared_ptr<Tag14A> tag)
    {
        for (auto &t : m_tags)
            t->powerOff();
        m_tags.clear();
        if (tag)
            addTag(std::move(tag));
    }
    void addTag(std::shared_ptr<Tag14A> tag)
    {
        m_tags.push_back(std::move(tag));
        if (antenna())
            m_tags.back()->powerOn();
    }
    bool antenna() const { return (m_regs[0x14] & 3) == 3; }
    uint8_t regValue(uint8_t r) const { return m_regs[r & 0x3F]; }
    // TModeReg, TPrescalerReg, TReloadReg (section 8.5); -1: not started
    double timerMs() const
    {
        if (!(m_regs[0x2A] & 0x80)) // TAuto
            return -1;
        const int prescaler = (m_regs[0x2A] & 0x0F) << 8 | m_regs[0x2B];
        const int reload = m_regs[0x2C] << 8 | m_regs[0x2D];
        return (2.0 * prescaler + 1) * (reload + 1) / 13560.0;
    }
    bool crypto() const { return m_crypto; }

    uint8_t read(uint8_t r)
    {
        switch (r) {
        case 0x08: return uint8_t((m_regs[8] & ~0x08) | (m_crypto ? 0x08 : 0));
        case 0x09: {
            if (m_fifo.empty())
                return 0;
            const uint8_t v = m_fifo.front();
            m_fifo.pop_front();
            return v;
        }
        case 0x0A: return uint8_t(m_fifo.size());
        default: return m_regs[r & 0x3F];
        }
    }

    void write(uint8_t r, uint8_t v)
    {
        switch (r) {
        case 0x01:
            m_regs[1] = uint8_t((m_regs[1] & 0xF0) | (v & 0x0F));
            exec(v & 0x0F);
            return;
        case 0x04:
        case 0x05:
            if (v & 0x80)
                m_regs[r] |= v & 0x7F;
            else
                m_regs[r] &= uint8_t(~(v & 0x7F));
            return;
        case 0x08:
            m_crypto = (v & 0x08) && m_crypto;
            m_regs[8] = v & ~0x08;
            return;
        case 0x09:
            if (m_fifo.size() < 64)
                m_fifo.push_back(v);
            return;
        case 0x0A:
            if (v & 0x80)
                m_fifo.clear();
            return;
        case 0x0D:
            m_regs[0x0D] = v & 0x7F;
            if ((v & 0x80) && (m_regs[1] & 0x0F) == 0x0C)
                transceive();
            return;
        case 0x14: {
            const bool was = antenna();
            m_regs[0x14] = v;
            if (was != antenna()) {
                for (auto &t : m_tags)
                    was ? t->powerOff() : t->powerOn();
            }
            return;
        }
        default:
            m_regs[r & 0x3F] = v;
        }
    }

    int frames = 0;
    bool corruptNext = false; // flips the next reply's last byte
    int corruptIn = 0;        // the same for the n-th reply
    uint8_t nextError = 0;    // ErrorReg bits with the next reply
    bool cutsAtCollision = false; // chip version 82h (measured): cut there, no CollErr

private:
    void softReset()
    {
        std::fill(std::begin(m_regs), std::end(m_regs), 0);
        m_regs[0x01] = 0x20; m_regs[0x0E] = 0xA0; m_regs[0x11] = 0x3F; m_regs[0x14] = 0x80;
        m_regs[0x26] = 0x48; m_regs[0x37] = 0x92;
        m_fifo.clear();
        m_crypto = false;
        for (auto &t : m_tags)
            t->powerOff();
    }

    Tag14A *active()
    {
        for (auto &t : m_tags) {
            if (t->state == Tag14A::Active)
                return t.get();
        }
        return nullptr;
    }

    void exec(uint8_t cmd)
    {
        if (cmd == 0x0F) {
            softReset();
            return;
        }
        if (cmd == 0x0E) {
            const Bytes data(m_fifo.begin(), m_fifo.end());
            m_fifo.clear();
            frames++;
            m_regs[6] = nextError;
            nextError = 0;
            Tag14A *tag = active();
            bool ok = false;
            if (antenna() && tag && m_crypto == (tag->authSector >= 0))
                ok = tag->auth(data);
            else if (tag)
                tag->toIdle();
            m_crypto = ok;
            m_regs[4] |= ok ? 0x10 : 0x01;
            m_regs[1] &= 0xF0;
        }
    }

    void transceive()
    {
        const uint8_t txBits = m_regs[0x0D] & 7;
        const Bytes frame(m_fifo.begin(), m_fifo.end());
        m_fifo.clear();
        frames++;
        m_regs[6] = 0;
        m_regs[0x0C] &= ~7;
        m_regs[0x0E] = uint8_t((m_regs[0x0E] & 0x80) | 0x20); // CollPosNotValid
        const double timer = timerMs();
        std::vector<Frame> replies;
        if (antenna() && (m_regs[0x15] & 0x40)) { // type A needs 100 % ASK
            for (auto &t : m_tags) {
                const Reply r = t->handle(frame, txBits, m_crypto);
                if (r && (timer < 0 || t->replyMs < timer))
                    replies.push_back(*r);
            }
        }
        if (replies.empty()) {
            m_regs[4] |= timer < 0 ? 0x40 : 0x41; // TxIRq, TimerIRq
            return;
        }
        Reply resp = replies.front();
        // CollReg (Table 50): 32nd bit reads 0
        const int align = (m_regs[0x0D] >> 4) & 7;
        int coll = -1; // the first one of all
        for (size_t k = 1; k < replies.size(); k++) {
            const Bytes &o = replies[k].bytes;
            for (int i = align; i < int(std::min(resp->bytes.size(), o.size()) * 8); i++) {
                if (((resp->bytes[i / 8] ^ o[i / 8]) >> (i % 8)) & 1) {
                    coll = coll < 0 ? i : std::min(coll, i);
                    break;
                }
            }
        }
        if (coll >= 0 && cutsAtCollision) {
            resp->bytes.resize(size_t(coll / 8 + 1));
            resp->bytes.back() = uint8_t((resp->bytes.back() | 1 << (coll % 8)) & ((2 << (coll % 8)) - 1));
            resp->lastBits = uint8_t((coll + 1) % 8);
            m_regs[0x0E] = uint8_t((m_regs[0x0E] & 0x80) | 0x20 | ((coll + 1) % 32)); // CollPosNotValid
        } else if (coll >= 0) {
            for (int j = coll; j < int(resp->bytes.size() * 8); j++) { // ValuesAfterColl
                if (m_regs[0x0E] & 0x80)
                    resp->bytes[j / 8] |= uint8_t(1 << (j % 8));
                else
                    resp->bytes[j / 8] &= uint8_t(~(1 << (j % 8)));
            }
            m_regs[6] |= 0x08; // CollErr
            if (coll < 32)
                m_regs[0x0E] = uint8_t((m_regs[0x0E] & 0x80) | (coll + 1) % 32);
        }
        m_regs[6] |= nextError;
        nextError = 0;
        if ((corruptNext || (corruptIn > 0 && --corruptIn == 0)) && !resp->bytes.empty()) {
            resp->bytes.back() ^= 0xFF;
            corruptNext = false;
        }
        m_fifo.assign(resp->bytes.begin(), resp->bytes.end());
        m_regs[0x0C] = uint8_t((m_regs[0x0C] & ~7) | (resp->lastBits & 7));
        m_regs[4] |= 0x60; // TxIRq, RxIRq
    }

    uint8_t m_regs[64];
    std::deque<uint8_t> m_fifo;
    bool m_crypto = false;
    std::vector<std::shared_ptr<Tag14A>> m_tags;
};

// The model behind the driver's register bus
class Rc522Bus : public OsrRegBus
{
public:
    bool begin() override { return false; }
    void write(uint8_t reg, const uint8_t *data, uint8_t len) override
    {
        if (!absent)
            for (uint8_t i = 0; i < len; i++)
                chip.write(reg, data[i]);
    }
    void read(uint8_t reg, uint8_t *data, uint8_t len) override
    {
        for (uint8_t i = 0; i < len; i++)
            data[i] = absent ? absentValue : (stuckIrq && reg == 0x04) ? 0 : chip.read(reg);
    }
    uint32_t ms() override { return now; }
    void sleep(uint16_t ms) override { now += ms ? ms : 1; }

    Rc522 chip;
    uint32_t now = 0;
    bool absent = false;       // nothing on the bus
    uint8_t absentValue = 0xFF;
    bool stuckIrq = false;     // ComIrqReg never sets
};

} // namespace fake

#endif // FAKERC522_H

// CLRC663 register model (data sheet Rev. 5.4) with the
// 14443-A tags of fakerc522.h; several tags collide.
#ifndef FAKECLRC663_H
#define FAKECLRC663_H

#include "fakerc522.h"

#include <OsrClrc663.h>

namespace fake {

class Clrc663
{
public:
    Clrc663() { softReset(); }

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

    // TxEn and modem on (Tables 52, 132)
    bool antenna() const { return (m_regs[0x28] & 0x08) && !(m_regs[0x00] & 0xC0); }
    bool crypto() const { return m_crypto; }
    uint8_t regValue(uint8_t r) const { return m_regs[r & 0x7F]; }

    // T1 counts T0 (Tables 82, 92); -1: never
    double timerMs() const
    {
        if ((m_regs[0x0F] & 0xBB) != 0x99 || (m_regs[0x14] & 0xB3) != 0x92)
            return -1;
        const int t0 = m_regs[0x10] << 8 | m_regs[0x11], t1 = m_regs[0x15] << 8 | m_regs[0x16];
        return (t0 + 1.0) * (t1 + 1.0) / 211.875;
    }

    uint8_t read(uint8_t r)
    {
        r &= 0x7F;
        if (r == 0x07 && m_timerAt >= 0 && now >= m_timerAt) {
            m_regs[7] |= 0x02; // Timer1IRQ
            m_timerAt = -1;
        }
        if (r == 0x06 && m_late) { // the end of the frame comes later
            const uint8_t v = m_regs[6];
            m_fifo.assign(m_lateData.begin(), m_lateData.end());
            m_regs[6] |= 0x04;
            m_late = false;
            return v;
        }
        switch (r) {
        case 0x04: return uint8_t(m_fifo.size());
        case 0x05: {
            if (m_fifo.empty())
                return 0;
            const uint8_t v = m_fifo.front();
            m_fifo.pop_front();
            return v;
        }
        case 0x0B: return uint8_t((m_regs[0x0B] & ~0x20) | (m_crypto ? 0x20 : 0));
        case 0x7F: return version;
        default: return m_regs[r];
        }
    }

    void write(uint8_t r, uint8_t v)
    {
        r &= 0x7F;
        writes++;
        const bool was = antenna();
        switch (r) {
        case 0x00:
            m_regs[0] = v;
            m_late = false;
            exec(v & 0x1F);
            break;
        case 0x0E:
            if (v & 0x03)
                m_timerAt = -1; // T0, T1 stopped
            m_regs[r] = v;
            break;
        case 0x02:
            if (v & 0x10)
                m_fifo.clear();
            m_regs[2] = uint8_t(v & 0x80);
            break;
        case 0x05:
            if (m_fifo.size() < ((m_regs[2] & 0x80) ? 255u : 512u))
                m_fifo.push_back(v);
            break;
        case 0x06:
        case 0x07: // bit 7 Set: 1 sets, 0 clears (section 9.5)
            if (v & 0x80)
                m_regs[r] |= v & 0x7F;
            else
                m_regs[r] &= uint8_t(~(v & 0x7F));
            break;
        case 0x0B:
            m_crypto = m_crypto && (v & 0x20); // only cleared by the host
            m_regs[0x0B] = v & ~0x20;
            break;
        case 0x7F:
            break;
        default:
            m_regs[r] = v;
        }
        if (was != antenna()) {
            for (auto &t : m_tags)
                was ? t->powerOff() : t->powerOn();
            m_crypto = false;
        }
    }

    uint8_t version = 0x1A;  // CLRC66303
    uint8_t product = 0x01;  // EEPROM 0001h
    int writes = 0;          // register writes
    int eepromWrites = 0;    // WriteE2, WriteE2Page, StoreKeyE2
    int frames = 0;
    bool corruptNext = false;
    uint8_t nextError = 0;   // Error bits with the next reply
    bool noCollPos = false;  // CollPosValid stays 0
    bool errFirst = false;   // ErrIRQ before RxIRQ (section 8.1)
    uint32_t now = 0;
    int rxProto = -1, txProto = -1;

private:
    void softReset()
    {
        std::fill(std::begin(m_regs), std::end(m_regs), 0);
        static const std::pair<uint8_t, uint8_t> defaults[] = {
            {0x00, 0x40}, {0x02, 0x80}, {0x03, 0x05}, {0x08, 0x10}, {0x11, 0x80}, {0x16, 0x80},
            {0x28, 0x86}, {0x29, 0x15}, {0x2A, 0x11}, {0x2B, 0x06}, {0x2C, 0x18}, {0x2D, 0x18},
            {0x2E, 0x08}, {0x33, 0xCF}, {0x35, 0x04}, {0x36, 0x90}, {0x37, 0x3F}, {0x38, 0x12},
            {0x39, 0x0A}};
        for (const auto &d : defaults)
            m_regs[d.first] = d.second;
        m_fifo.clear();
        m_crypto = false;
        rxProto = txProto = -1;
        for (auto &t : m_tags)
            t->powerOff();
    }

    void done(uint8_t irq0)
    {
        m_regs[0] &= 0xC0; // back to Idle
        m_regs[6] |= irq0;
    }

    Bytes takeFifo()
    {
        Bytes b(m_fifo.begin(), m_fifo.end());
        m_fifo.clear();
        return b;
    }

    void exec(uint8_t cmd)
    {
        switch (cmd) {
        case 0x02: // LoadKey
            if (m_fifo.size() < 6)
                return done(0x10);
            m_key = takeFifo();
            m_key.resize(6);
            return done(0x10);
        case 0x03: { // MFAuthent: 60/61, block, UID 4
            const Bytes p = takeFifo();
            frames++;
            m_regs[0x0A] = 0;
            Tag14A *tag = active();
            if (p.size() != 6 || !antenna() || !tag) {
                startTimer(); // the command keeps running
                return;
            }
            Bytes d{p[0], p[1]};
            d.insert(d.end(), m_key.begin(), m_key.end());
            d.insert(d.end(), p.begin() + 2, p.end());
            const bool ok = m_crypto == (tag->authSector >= 0) && tag->auth(d);
            if (!ok)
                tag->toIdle();
            m_crypto = ok;
            if (!ok)
                m_regs[0x0A] |= 0x02; // ProtErr
            m_regs[0x0A] |= nextError;
            nextError = 0;
            return done(ok ? 0x10 : 0x12);
        }
        case 0x07:
            return transceive();
        case 0x08:
        case 0x09:
        case 0x0F:
            eepromWrites++;
            takeFifo();
            return done(0x10);
        case 0x0A: { // ReadE2: address, length
            const Bytes p = takeFifo();
            if (p.size() != 3)
                return done(0x10);
            const int addr = p[0] << 8 | p[1];
            for (int i = 0; i < p[2]; i++)
                m_fifo.push_back(addr + i == 1 ? product : 0);
            return done(0x10);
        }
        case 0x0D: { // LoadProtocol: RX, TX
            const Bytes p = takeFifo();
            if (p.size() == 2) {
                rxProto = p[0];
                txProto = p[1];
            }
            return done(0x10);
        }
        case 0x1F:
            softReset();
            return;
        default:
            return;
        }
    }

    Tag14A *active()
    {
        for (auto &t : m_tags) {
            if (t->state == Tag14A::Active)
                return t.get();
        }
        return nullptr;
    }

    void startTimer() { m_timerAt = timerMs() < 0 ? -1 : now + timerMs(); }

    void transceive()
    {
        frames++;
        Bytes frame = takeFifo();
        const uint8_t txBits = m_regs[0x2E] & 0x07;
        m_regs[0x0A] = 0;
        m_regs[0x0D] = 0;
        m_regs[0x0C] &= 0xF8;
        if (m_regs[0x2C] & 0x01) // TxCRCEn
            frame = withCrc(frame);
        std::vector<Frame> replies;
        if (antenna() && (m_regs[0x2E] & 0x08) && rxProto == 0 && txProto == 0) {
            for (auto &t : m_tags) {
                const Reply r = t->handle(frame, txBits, m_crypto);
                if (r && (timerMs() < 0 || t->replyMs < timerMs()))
                    replies.push_back(*r);
            }
        }
        if (replies.empty()) {
            m_regs[6] |= 0x08; // TxIRQ
            startTimer();
            return;
        }
        Frame r = replies.front();
        const int align = (m_regs[0x0C] >> 4) & 0x07;
        for (size_t k = 1; k < replies.size(); k++) {
            const Bytes &o = replies[k].bytes;
            for (int i = align; i < int(std::min(r.bytes.size(), o.size()) * 8); i++) {
                if (((r.bytes[i / 8] ^ o[i / 8]) >> (i % 8)) & 1) {
                    for (int j = i; j < int(r.bytes.size() * 8); j++) // ValuesAfterColl 0
                        r.bytes[j / 8] &= uint8_t(~(1 << (j % 8)));
                    m_regs[0x0A] |= 0x04; // CollDet
                    if (i < 64 && !noCollPos)
                        m_regs[0x0D] = uint8_t(0x80 | i); // incl. RxAlign (Table 78)
                    break;
                }
            }
        }
        if (corruptNext && !r.bytes.empty()) {
            r.bytes.back() ^= 0xFF;
            corruptNext = false;
        }
        if (m_regs[0x2D] & 0x01) { // RxCrcEn: checked and stripped
            const auto body = stripCrc(r.bytes);
            if (!body) {
                m_regs[0x0A] |= 0x01; // IntegErr
                m_regs[6] |= 0x02;
            } else {
                r.bytes = *body;
            }
        }
        m_regs[0x0A] |= nextError;
        nextError = 0;
        m_regs[0x0C] = uint8_t((m_regs[0x0C] & 0xF8) | (r.lastBits & 0x07));
        if (errFirst && m_regs[0x0A]) {
            m_regs[6] |= 0x0A; // TxIRQ, ErrIRQ
            m_late = true;
            m_lateData = r.bytes;
            return;
        }
        m_fifo.insert(m_fifo.end(), r.bytes.begin(), r.bytes.end());
        m_regs[6] |= 0x0C; // TxIRQ, RxIRQ
    }

    uint8_t m_regs[128];
    std::deque<uint8_t> m_fifo;
    Bytes m_key, m_lateData;
    bool m_crypto = false, m_late = false;
    double m_timerAt = -1;
    std::vector<std::shared_ptr<Tag14A>> m_tags;
};

class Clrc663Bus : public OsrRegBus
{
public:
    bool begin() override { return pdown; }
    void write(uint8_t reg, const uint8_t *data, uint8_t len) override
    {
        chip.now = now;
        if (!absent)
            for (uint8_t i = 0; i < len; i++)
                chip.write(reg, data[i]);
    }
    void read(uint8_t reg, uint8_t *data, uint8_t len) override
    {
        chip.now = now;
        const bool irq = reg == 0x06 || reg == 0x07;
        for (uint8_t i = 0; i < len; i++)
            data[i] = absent ? absentValue : (stuckIrq && irq) ? 0 : chip.read(reg);
    }
    uint32_t ms() override { return now; }
    void sleep(uint16_t ms) override { now += ms ? ms : 1; }

    Clrc663 chip;
    uint32_t now = 0;
    bool pdown = false;        // PDOWN wired: begin() reset
    bool absent = false;       // nothing on the bus
    uint8_t absentValue = 0xFF;
    bool stuckIrq = false;     // IRQ registers never set
};

} // namespace fake

#endif // FAKECLRC663_H

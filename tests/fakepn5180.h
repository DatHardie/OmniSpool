// PN5180 instruction model (data sheet Rev. 4.3, AN12650) with
// the 14443-A tags of fakerc522.h. Behaviour the documents leave
// open is modelled as the driver expects it.
#ifndef FAKEPN5180_H
#define FAKEPN5180_H

#include "fakenfcv.h"
#include "fakerc522.h"

#include <OsrPn5180.h>

#include <map>

namespace fake {

class Pn5180
{
public:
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
        if (field())
            m_tags.back()->powerOn();
    }

    AirV v; // ISO 15693 tags
    void addTag(std::shared_ptr<TagV> tag)
    {
        v.tags.push_back(std::move(tag));
        if (field())
            v.tags.back()->powerOn();
    }

    bool field() const { return reg(0x1D) & (1u << 17); }
    bool crypto() const { return reg(0x00) & 0x40; }
    uint32_t reg(uint8_t a) const
    {
        const auto it = m_regs.find(a);
        return it == m_regs.end() ? 0 : it->second;
    }

    // One instruction frame from the host
    void receive(const Bytes &f)
    {
        frames.push_back(f);
        m_out.clear();
        m_busy = busyPolls;
        if (f.empty())
            return;
        const uint8_t op = f[0];
        switch (op) {
        case 0x00:
        case 0x01:
        case 0x02: {
            if (f.size() != 6)
                return error();
            const uint32_t v = f[2] | f[3] << 8 | f[4] << 16 | uint32_t(f[5]) << 24;
            const uint32_t old = reg(f[1]);
            writeReg(f[1], op == 0x00 ? v : op == 0x01 ? old | v : old & v);
            return;
        }
        case 0x04:
            if (f.size() != 2)
                return error();
            if (f[1] == 0x26)
                forbidden++; // starts an LPCD calibration
            if (f[1] == 0x02) { // IRQ_STATUS: events up to now
                if (m_rxAt >= 0 && now >= m_rxAt) {
                    m_regs[0x02] |= 1; // RX_IRQ
                    m_rxAt = -1;
                }
                if (m_timerAt >= 0 && now >= m_timerAt) {
                    m_regs[0x02] |= 1u << 12; // TIMER1_IRQ
                    m_timerAt = -1;
                }
            }
            if (m_fieldAt >= 0 && now >= m_fieldAt) {
                setField(true);
                m_fieldAt = -1;
            }
            return put32(reg(f[1]));
        case 0x07: {
            if (f.size() != 3)
                return error();
            for (int i = 0; i < f[2]; i++)
                m_out.push_back(eeprom(f[1] + i));
            return;
        }
        case 0x09:
            return sendData(f);
        case 0x0A:
            m_out = m_rx;
            return;
        case 0x0C:
            return authenticate(f);
        case 0x11:
            if (f.size() != 3)
                return error();
            txConfig = f[1];
            rxConfig = f[2];
            m_loaded = txConfig == 0x00 && rxConfig == 0x80;
            m_loadedV = txConfig == 0x0D && rxConfig == 0x8D;
            // Assumed: the load turns CRC and EMD on
            m_regs[0x19] |= 1;
            m_regs[0x12] |= 1;
            m_regs[0x28] |= 1;
            return;
        case 0x16:
            if ((m_loaded || m_loadedV) && !fieldBlocked) {
                if (fieldMs > 0)
                    m_fieldAt = double(now) + fieldMs;
                else
                    setField(true);
            }
            return;
        case 0x17:
            setField(false);
            m_fieldAt = -1;
            m_loaded = m_loadedV = false; // RF off resets the AGC (11.8.9.2)
            return;
        default:
            forbidden++; // EEPROM writes, SWITCH_MODE, test bus, unknown
            return;
        }
    }

    bool ready()
    {
        if (m_busy > 0) {
            m_busy--;
            return false;
        }
        return true;
    }
    Bytes read(uint8_t n)
    {
        Bytes b = m_out;
        b.resize(n, 0xFF);
        m_out.clear();
        return b;
    }

    std::vector<Bytes> frames;
    int forbidden = 0;
    int busyPolls = 0;
    int txConfig = -1, rxConfig = -1;
    uint8_t fwMajor = 0x04, fwMinor = 0x01;
    bool corruptNext = false;
    int corruptIn = 0;       // the same for the n-th reply
    uint32_t nextStatus = 0;  // RX_STATUS bits with the next reply
    bool authLies = false;    // status 0 without MFC_CRYPTO_ON
    bool stuckState = false;  // transceive state stays Idle
    int earlySends = 0;       // SEND_DATA outside WaitTransmit
    int airMs = 0;            // length of an answer
    bool fieldBlocked = false; // external field: RF_ON fails
    int fieldMs = 0;           // from RF_ON to the field
    bool collisionBit = true; // ISO 15693: RX_COLLISION_DETECTED (assumed)
    uint32_t now = 0;

    // TIMER1 in ms (Table 89); -1: never
    double timerMs() const
    {
        const uint32_t c = reg(0x0F);
        if (!(c & 0x01) || !(c & (1u << 11))) // enabled, start after TX
            return -1;
        return reg(0x0C) / 424.0;
    }

private:
    uint8_t eeprom(int a) const
    {
        switch (a) {
        case 0x10: return 0x01;   // product version minor (assumed)
        case 0x11: return 0x04;
        case 0x12: return fwMinor;
        case 0x13: return fwMajor;
        default: return 0x00;
        }
    }

    void error() { m_regs[0x02] |= 1u << 17; } // GENERAL_ERROR_IRQ

    void put32(uint32_t v)
    {
        m_out = {uint8_t(v), uint8_t(v >> 8), uint8_t(v >> 16), uint8_t(v >> 24)};
    }

    void writeReg(uint8_t a, uint32_t v)
    {
        if (a == 0x03) { // IRQ_CLEAR
            m_regs[0x02] &= ~v;
            return;
        }
        if (a == 0x00) {
            const uint32_t cmd = v & 7;
            uint32_t rf = reg(0x1D) & ~(7u << 24);
            // Transceive: WaitTransmit only as initiator (Fig. 37)
            if (cmd != 3)
                m_rxAt = m_timerAt = -1;
            if (cmd == 3 && !stuckState)
                rf |= (reg(0x04) & 1 ? 1u : 3u) << 24;
            m_regs[0x1D] = rf;
        }
        m_regs[a] = v;
    }

    void setField(bool on)
    {
        if (on == field())
            return;
        m_regs[0x1D] = on ? reg(0x1D) | (1u << 17) : reg(0x1D) & ~(1u << 17);
        m_regs[0x02] |= on ? 1u << 9 : 1u << 8;
        m_regs[0x00] &= ~0x40u;
        for (auto &t : m_tags)
            on ? t->powerOn() : t->powerOff();
        v.power(on);
    }

    Tag14A *active()
    {
        for (auto &t : m_tags) {
            if (t->state == Tag14A::Active)
                return t.get();
        }
        return nullptr;
    }

    void sendData(const Bytes &f)
    {
        if (f.size() < 3 || f[1] > 7 || (reg(0x00) & 7) != 3 || ((reg(0x1D) >> 24) & 7) != 1) {
            earlySends++;
            return error();
        }
        const double timer = timerMs();
        int replyMs = 0;
        Bytes frame(f.begin() + 2, f.end());
        const uint8_t txBits = f[1];
        m_rx.clear();
        m_regs[0x13] = 0;
        if (m_loadedV)
            return sendV(frame, txBits);
        if (reg(0x19) & 1) // TX_CRC_ENABLE
            frame = withCrc(frame);
        std::vector<Frame> replies;
        if (field() && m_loaded) {
            for (auto &t : m_tags) {
                const Reply r = t->handle(frame, txBits, crypto());
                if (r && (timer < 0 || t->replyMs < timer)) {
                    replies.push_back(*r);
                    replyMs = t->replyMs;
                }
            }
        }
        // EMD suppression drops short frames (11.8.9.4)
        if ((reg(0x28) & 1) && !replies.empty() && replies.front().lastBits)
            replies.clear();
        if (replies.empty()) {
            m_timerAt = timer < 0 ? -1 : now + timer;
            return;
        }
        Frame r = replies.front();
        const int align = (reg(0x12) >> 6) & 7;
        uint32_t status = 0;
        for (size_t k = 1; k < replies.size(); k++) {
            const Bytes &o = replies[k].bytes;
            for (int i = align; i < int(std::min(r.bytes.size(), o.size()) * 8); i++) {
                if (((r.bytes[i / 8] ^ o[i / 8]) >> (i % 8)) & 1) {
                    for (int j = i; j < int(r.bytes.size() * 8); j++) // ValuesAfterColl 0
                        r.bytes[j / 8] &= uint8_t(~(1 << (j % 8)));
                    status |= 1u << 18 | uint32_t(i) << 19; // 0-based, incl. alignment
                    break;
                }
            }
        }
        if ((corruptNext || (corruptIn > 0 && --corruptIn == 0)) && !r.bytes.empty()) {
            r.bytes.back() ^= 0xFF;
            corruptNext = false;
        }
        if (reg(0x12) & 1) { // RX_CRC_ENABLE: checked and stripped
            const auto body = stripCrc(r.bytes);
            if (body)
                r.bytes = *body;
            else
                status |= 1u << 16; // RX_DATA_INTEGRITY_ERROR
        }
        m_rx = r.bytes;
        m_regs[0x13] = status | uint32_t(r.lastBits & 7) << 13 | uint32_t(r.bytes.size());
        m_regs[0x13] |= nextStatus;
        nextStatus = 0;
        m_rxAt = now + replyMs + airMs;
        // T1_STOP_ON_RX_STARTED, else it runs on
        m_timerAt = timer < 0 || (reg(0x0F) & (1u << 20)) ? -1 : now + timer;
    }

    // 302 us per byte in both directions
    void sendV(Bytes frame, uint8_t txBits)
    {
        const double timer = timerMs();
        if (reg(0x19) & 1)
            frame = withCrc15(frame);
        const double sent = now + double(frame.size()) * 0.302;
        int replies = 0, waitMs = 0;
        std::optional<Bytes> r;
        if (field() && !txBits)
            r = v.send(frame, &replies, &waitMs);
        if (!r || (timer >= 0 && waitMs >= timer)) {
            m_timerAt = timer < 0 ? -1 : sent + timer;
            return;
        }
        uint32_t status = 0;
        if (replies > 1)
            status |= collisionBit ? 1u << 18 : 1u << 16;
        if (corruptNext) {
            r->back() ^= 0xFF;
            corruptNext = false;
        }
        if (reg(0x12) & 1) {
            const auto body = stripCrc15(*r);
            if (body)
                r = body;
            else
                status |= 1u << 16;
        }
        m_rx = *r;
        m_regs[0x13] = status | nextStatus | uint32_t(r->size() & 0x1FF);
        nextStatus = 0;
        m_rxAt = sent + waitMs + double(r->size()) * 0.302;
        m_timerAt = timer < 0 || (reg(0x0F) & (1u << 20)) ? -1 : sent + timer;
    }

    void authenticate(const Bytes &f)
    {
        if (f.size() != 13)
            return error();
        Tag14A *tag = active();
        if (!field() || !tag) {
            m_out = {0x02}; // timeout
            return;
        }
        Bytes d{f[7], f[8]};
        d.insert(d.end(), f.begin() + 1, f.begin() + 7);
        d.insert(d.end(), f.begin() + 9, f.end());
        const bool ok = crypto() == (tag->authSector >= 0) && tag->auth(d);
        if (!ok)
            tag->toIdle();
        m_regs[0x00] = ok && !authLies ? reg(0x00) | 0x40 : reg(0x00) & ~0x40u; // assumed
        m_out = {uint8_t(ok ? 0x00 : 0x01)};
    }

    std::map<uint8_t, uint32_t> m_regs;
    std::vector<std::shared_ptr<Tag14A>> m_tags;
    Bytes m_out, m_rx;
    bool m_loaded = false;
    bool m_loadedV = false;
    int m_busy = 0;
    double m_rxAt = -1, m_timerAt = -1, m_fieldAt = -1;
};

class Pn5180Bus : public OsrFrameBus
{
public:
    bool begin() override
    {
        resets++;
        return rst;
    }
    bool write(const uint8_t *frame, uint8_t len) override
    {
        if (absent || stuckBusy)
            return false; // BUSY never rises
        chip.now = now;
        chip.receive(Bytes(frame, frame + len));
        return true;
    }
    bool ready() override
    {
        if (stuckBusy)
            return false;
        return absent || chip.ready();
    }
    void read(uint8_t *data, uint8_t len) override
    {
        const Bytes b = absent ? Bytes(len, 0xFF) : chip.read(len);
        // IRQ_STATUS stays 0
        const bool irq = !chip.frames.empty() && chip.frames.back() == Bytes{0x04, 0x02};
        for (uint8_t i = 0; i < len; i++)
            data[i] = stuckIrq && irq ? 0 : b[i];
    }
    uint32_t ms() override { return now; }
    void sleep(uint16_t ms) override { now += ms ? ms : 1; }

    Pn5180 chip;
    uint32_t now = 0;
    int resets = 0;
    bool rst = true;        // RST wired
    bool absent = false;    // nothing on the bus, BUSY reads low
    bool stuckBusy = false; // BUSY stays high
    bool stuckIrq = false;  // IRQ_STATUS reads 0
};

} // namespace fake

#endif // FAKEPN5180_H

// ST25R3916 / ST25R3916B model with ISO 14443-A tags,
// after DS12484 Rev 8 and DS13541 Rev 11.
// It counts what the host must never do.
#ifndef FAKEST25R3916_H
#define FAKEST25R3916_H

#include "fakecrypto1.h"

#include <OsrSt25r3916.h>

#include <cmath>
#include <functional>

namespace fake {

class St25r3916
{
public:
    // One transmit command as the chip saw it
    struct Tx
    {
        uint8_t cmd;
        Bytes fifo;
        int bits;
        uint8_t isoA;
    };

    St25r3916() { reset(); }

    // Settings
    uint8_t identity = 0x2A;    // 31h: ST25R3916B
    int vddMv = 5000;           // supply at the chip
    int oscStartMs = 1;         // en to osc_ok, -1: never
    int rcCalMs = 2;            // EAh, -1: no I_dct
    bool measureFails = false;  // DFh never terminates
    bool noRxe = false;         // I_rxe stays away
    bool rxeOnBadFrames = true; // I_rxe after collisions, framing errors
    int corruptIn = 0;          // n-th answer: last byte flipped
    int hardErrorIn = 0;        // n-th answer: I_err1
    int badParityIn = 0;        // n-th answer: wrong parity bit
    int truncateIn = 0;         // n-th answer: last byte missing
    int answerDelayMs = 0;      // tag thinks before it answers
    int stallMs = 0;            // the answer stops half way
    bool colEarly = false;      // I_col before the FIFO is complete
    int overflowIn = 0;         // n-th answer: FIFO overflow
    uint8_t ackFlags = 0x60;    // I_par, I_err2 with a 4-bit answer
    bool collisionInParity = false; // c_pb with the next collision
    bool lineUsed = false;      // the host waits on the IRQ line

    // What the host must never do
    int writesBeforeId = 0, unknownCommands = 0, badTestAccess = 0, sup3vAbove36 = 0;
    int earlyStatusReads = 0, adjustWithoutToggle = 0, fifoWithoutOsc = 0, wupaWithBits = 0;
    int timerWhileRunning = 0, underflows = 0, badStreams = 0, noRxParUsed = 0;
    int commandsWithoutEn = 0, modeWithoutOsc = 0, idleLineReads = 0, statusDuringTx = 0;
    // For the tests
    int frames = 0, setDefaults = 0, gainResets = 0, adjusts = 0, rcCals = 0, measures = 0;
    std::vector<Bytes> testFrames;
    std::vector<Tx> txLog;
    std::vector<AirFrame> sent;
    uint32_t now = 0;

    void setTag(std::shared_ptr<Tag14A> t)
    {
        for (Slot &s : m_slots)
            s.tag->powerOff();
        m_slots.clear();
        if (t)
            addTag(std::move(t));
    }
    void addTag(std::shared_ptr<Tag14A> t)
    {
        Slot s{t, nullptr};
        if (auto m = std::dynamic_pointer_cast<Mfc1k>(t))
            s.air = std::make_shared<CryptoAir>(m);
        if (fieldOn())
            t->powerOn();
        m_slots.push_back(std::move(s));
    }
    CryptoAir *air(size_t i = 0) { return m_slots[i].air.get(); }

    uint8_t a(uint8_t r) const { return m_a[r]; }
    uint8_t b(uint8_t r) const { return m_b[r]; }
    bool is3916b() const { return (identity >> 3) == 0x06; }
    bool oscOk() const { return (m_a[2] & 0x80) && m_oscAt >= 0 && now >= uint32_t(m_oscAt); }
    bool fieldOn() const { return oscOk() && (m_a[2] & 0x08); }
    bool line() const
    {
        for (int i = 0; i < 4; i++) {
            if (m_irq[i] & ~m_a[0x16 + i])
                return true;
        }
        return false;
    }
    // No-response timer of the registers, 0: off
    int nrtMs() const
    {
        const int n = m_a[0x10] << 8 | m_a[0x11];
        const double step = (m_a[0x12] & 0x01) ? 4096.0 / 13560.0 : 64.0 / 13560.0;
        return n ? int(std::lround(n * step)) : 0;
    }
    // Reset value, space A (Table 17)
    uint8_t resetA(uint8_t r) const
    {
        switch (r) {
        case 0x03: return 0x08;
        case 0x0C: return is3916b() ? 0x2D : 0x2C;
        case 0x0D: return 0xD8;
        case 0x0F: return is3916b() ? 0x0C : 0x08;
        case 0x26:
        case 0x27: return 0x80;
        case 0x28: return 0x70;
        case 0x2A: return 0x33;
        case 0x2B: return is3916b() ? 0x22 : 0x33;
        default: return 0x00;
        }
    }

    void tick(uint32_t t)
    {
        now = t;
        for (;;) {
            auto next = m_events.end();
            for (auto it = m_events.begin(); it != m_events.end(); ++it) {
                if (it->at <= now && (next == m_events.end() || it->at < next->at))
                    next = it;
            }
            if (next == m_events.end())
                break;
            const auto fn = next->fn;
            m_events.erase(next);
            fn();
        }
        updateField();
    }

    void writeA(uint8_t r, uint8_t v)
    {
        if (!m_idRead)
            writesBeforeId++;
        r &= 0x3F;
        switch (r) {
        case 0x01:
            if ((v & 0x80) && vddMv > 3600)
                sup3vAbove36++;
            break;
        case 0x02: {
            const bool was = m_a[2] & 0x80;
            m_a[2] = v;
            if (!was && (v & 0x80)) {
                m_oscAt = oscStartMs < 0 ? -1 : int64_t(now) + oscStartMs;
                if (oscStartMs >= 0)
                    after(oscStartMs, Other, [this] { m_irq[0] |= 0x80; }); // I_osc
            } else if (!(v & 0x80)) {
                m_oscAt = -1;
            }
            updateField();
            return;
        }
        case 0x03:
            if (!oscOk()) { // Table 22 footnote 1
                modeWithoutOsc++;
                return;
            }
            break;
        case 0x10:
        case 0x11:
        case 0x12:
            if (m_nrtRunning)
                timerWhileRunning++;
            break;
        case 0x2C:
            if ((m_a[r] & 0x80) && !(v & 0x80))
                m_regToggled = true;
            break;
        default:
            if ((r >= 0x1A && r <= 0x20) || r == 0x24 || r == 0x25 || r == 0x31 || r == 0x3F)
                return; // read only
            break;
        }
        m_a[r] = v;
    }
    uint8_t readA(uint8_t r)
    {
        r &= 0x3F;
        switch (r) {
        case 0x1A:
        case 0x1B:
        case 0x1C:
        case 0x1D: {
            // DS13541 4.3.1: not before I_rxs, FIFO empty
            if (r != 0x1D && m_waitRx && !lineUsed && m_fifo.empty())
                earlyStatusReads++;
            // Without the line: not while the frame goes out
            if (r != 0x1D && m_txBusy && !lineUsed)
                statusDuringTx++;
            // With the line: only while it is high
            if (r == 0x1C && m_busy && lineUsed && !line())
                idleLineReads++;
            const uint8_t v = m_irq[r - 0x1A];
            m_irq[r - 0x1A] = 0;
            if (r == 0x1A)
                m_irq[2] = 0; // Table 64 footnote 1
            return v;
        }
        case 0x1E:
            return uint8_t(m_fifo.size());
        case 0x1F:
            return uint8_t(((m_fifo.size() >> 8) & 3) << 6 | (m_overflow ? 0x10 : 0) | m_lastBits << 1);
        case 0x20:
            return m_coll;
        case 0x25:
            return m_adc;
        case 0x31:
            return oscOk() ? 0x10 : 0x00;
        case 0x3F:
            m_idRead = true;
            return identity;
        default:
            return m_a[r];
        }
    }
    void writeB(uint8_t r, uint8_t v)
    {
        if (!m_idRead)
            writesBeforeId++;
        if ((r & 0x3F) != 0x2C) // regulator display
            m_b[r & 0x3F] = v;
    }
    uint8_t readB(uint8_t r) const { return m_b[r & 0x3F]; }

    void fifoLoad(const uint8_t *d, uint8_t len)
    {
        if (!oscOk()) {
            fifoWithoutOsc++;
            return;
        }
        m_fifo.insert(m_fifo.end(), d, d + len);
    }
    uint8_t fifoRead()
    {
        if (!oscOk()) {
            fifoWithoutOsc++;
            return 0;
        }
        if (m_fifo.empty())
            return 0;
        const uint8_t v = m_fifo.front();
        m_fifo.erase(m_fifo.begin());
        return v;
    }
    // FCh: only the frame of DS12484 4.1
    void test(const Bytes &d)
    {
        if (!m_idRead)
            writesBeforeId++;
        testFrames.push_back(d);
        if (is3916b() || d != Bytes{0x04, 0x10})
            badTestAccess++;
    }

    void exec(uint8_t code)
    {
        if (!m_idRead)
            writesBeforeId++;
        const bool en = m_a[2] & 0x80;
        if (code == 0xC0 || code == 0xC1) {
            const uint8_t op = m_a[2];
            reset();
            m_a[2] = op; // Table 21 footnote 1
            setDefaults++;
            return;
        }
        if (!en) {
            commandsWithoutEn++;
            return;
        }
        switch (code) {
        case 0xC2:
        case 0xC3:
            stopAll();
            return;
        case 0xC4:
        case 0xC5:
            return transmit(code);
        case 0xC6:
        case 0xC7:
            return shortFrame(code);
        case 0xD5:
            gainResets++;
            return;
        case 0xD6: // 4.4.10
            if (m_a[0x2C] & 0x80)
                return;
            if (!m_regToggled)
                adjustWithoutToggle++;
            m_regToggled = false;
            adjusts++;
            after(5, Other, [this] { m_irq[1] |= 0x80; });
            return;
        case 0xDB:
            m_fifo.clear();
            m_lastBits = 0;
            m_overflow = false;
            return;
        case 0xDF: // VDD / 3, 7.8125 mV per step
            measures++;
            if (measureFails || !oscOk()) {
                m_adc = 0x8D; // an old value stays
                return;
            }
            m_adc = uint8_t(std::min(255L, std::lround(vddMv / 23.4375)));
            m_irq[1] |= 0x80; // I_dct
            return;
        case 0xEA:
            if (!is3916b()) {
                unknownCommands++;
                return;
            }
            rcCals++;
            if (rcCalMs >= 0)
                after(rcCalMs, Other, [this] { m_irq[1] |= 0x80; });
            return;
        default:
            unknownCommands++;
        }
    }

private:
    enum Kind { Other, Frame_ };
    struct Event
    {
        uint32_t at;
        Kind kind;
        std::function<void()> fn;
    };
    struct Slot
    {
        std::shared_ptr<Tag14A> tag;
        std::shared_ptr<CryptoAir> air;
    };

    static bool due(int &n) { return n > 0 && --n == 0; }
    void after(int ms, Kind k, std::function<void()> fn) { m_events.push_back({now + uint32_t(ms), k, std::move(fn)}); }
    void cancelFrame()
    {
        m_events.erase(std::remove_if(m_events.begin(), m_events.end(),
                                      [](const Event &e) { return e.kind == Frame_; }),
                       m_events.end());
        m_waitRx = false;
        m_nrtRunning = false;
        m_busy = false;
        m_txBusy = false;
    }
    void reset()
    {
        for (int r = 0; r < 64; r++) {
            m_a[r] = resetA(uint8_t(r));
            m_b[r] = 0;
        }
        m_b[0x0C] = 0x93;
        m_b[0x15] = 0x33;
        m_b[0x28] = 0x10;
        m_b[0x29] = 0x7C;
        m_fifo.clear();
        m_irq[0] = m_irq[1] = m_irq[2] = m_irq[3] = 0;
        m_coll = 0;
        m_lastBits = 0;
        m_overflow = false;
        m_regToggled = false;
        cancelFrame();
    }
    // 4.4.2: FIFO, timers, interrupt bits; field stays
    void stopAll()
    {
        cancelFrame();
        m_fifo.clear();
        m_lastBits = 0;
        m_overflow = false;
        m_irq[0] = m_irq[1] = m_irq[2] = m_irq[3] = 0;
    }
    void updateField()
    {
        const bool on = fieldOn();
        if (on == m_field)
            return;
        m_field = on;
        for (Slot &s : m_slots) {
            if (on)
                s.tag->powerOn();
            else
                s.tag->powerOff();
        }
    }

    void transmit(uint8_t code)
    {
        if (!oscOk())
            return;
        frames++;
        const int bits = m_a[0x22] << 8 | m_a[0x23];
        const Bytes f = m_fifo; // stays there until it is sent
        txLog.push_back({code, f, bits, m_a[5]});
        if (bits == 0 || int(f.size()) * 8 < bits) {
            underflows++;
            m_fifo.clear();
            return;
        }
        AirFrame air;
        const auto bit = [&f](int k) { return uint8_t((f[k / 8] >> (k % 8)) & 1); };
        if (m_a[5] & 0x80) { // no_tx_par: the stream as it is
            int pos = 0;
            for (; bits - pos >= 9; pos += 9) {
                uint8_t v = 0;
                for (int j = 0; j < 8; j++)
                    v |= uint8_t(bit(pos + j) << j);
                air.bytes.push_back(v);
                air.parity.push_back(bit(pos + 8));
            }
            const int rest = bits - pos;
            if (rest == 8) { // a byte without its parity bit
                badStreams++;
                m_fifo.clear();
                return;
            }
            if (rest) {
                uint8_t v = 0;
                for (int j = 0; j < rest; j++)
                    v |= uint8_t(bit(pos + j) << j);
                air.bytes.push_back(v);
                air.lastBits = uint8_t(rest);
            }
        } else {
            const int full = bits / 8, rest = bits % 8;
            Bytes body(f.begin(), f.begin() + full);
            if (code == 0xC4)
                body = withCrc(body);
            for (uint8_t v : body) {
                air.bytes.push_back(v);
                air.parity.push_back(oddParity(v));
            }
            if (rest) { // split byte: no parity (Table 71)
                air.bytes.push_back(uint8_t(f[full] & ((1 << rest) - 1)));
                air.lastBits = uint8_t(rest);
            }
        }
        onAir(air, bits / 8, false);
    }
    void shortFrame(uint8_t code)
    {
        if (!fieldOn())
            return;
        frames++;
        txLog.push_back({code, {}, 0, m_a[5]});
        if ((m_a[5] & 0x01) && (m_a[0x23] & 0x07)) { // Table 71 footnote 1
            wupaWithBits++;
            m_irq[2] |= 0x40;
        }
        onAir(AirFrame{{uint8_t(code == 0xC6 ? 0x26 : 0x52)}, {}, 7}, 0, true);
    }

    std::optional<AirFrame> ask(Slot &s, const AirFrame &f)
    {
        if (s.air)
            return s.air->exchange(f);
        const size_t full = f.lastBits ? f.bytes.size() - 1 : f.bytes.size();
        for (size_t i = 0; i < full; i++) {
            if (f.parity[i] != oddParity(f.bytes[i]))
                return std::nullopt; // the tag ignores the frame
        }
        const Reply r = s.tag->handle(f.bytes, f.lastBits, false);
        return r ? std::optional<AirFrame>(plainAir(*r)) : std::nullopt;
    }

    void onAir(const AirFrame &air, int fullTx, bool shortCmd)
    {
        sent.push_back(air);
        if (m_a[5] & 0x40)
            noRxParUsed++;
        m_coll = 0;
        m_waitRx = true;
        m_busy = true;
        m_txBusy = true;
        // 128/fc a bit; the FIFO empties while sending
        const int airBits = int(air.bytes.size()) * 8 - (air.lastBits ? 8 - air.lastBits : 0)
                            + int(air.parity.size());
        const int txMs = std::max(1, int(std::ceil(airBits * 128.0 / 13560.0)));
        after(txMs, Frame_, [this] {
            m_fifo.clear();
            m_txBusy = false;
            m_irq[0] |= 0x08; // I_txe
        });
        std::vector<AirFrame> replies;
        if (fieldOn()) {
            for (Slot &s : m_slots) {
                if (auto r = ask(s, air))
                    replies.push_back(*r);
            }
        }
        const int ms = nrtMs();
        if (ms && answerDelayMs + 1 > ms)
            replies.clear(); // too late for the timer
        if (replies.empty()) {
            if (!ms)
                return; // timer not started
            m_nrtRunning = true;
            after(txMs + ms, Frame_, [this] {
                m_irq[1] |= 0x40; // I_nre
                m_waitRx = false;
                m_nrtRunning = false;
                m_busy = false;
            });
            return;
        }
        AirFrame r = replies.front();
        const bool antcl = m_a[5] & 0x01;
        const int align = antcl && !shortCmd ? air.lastBits : 0;
        int coll = -1;
        for (size_t k = 1; k < replies.size() && coll < 0; k++) {
            const Bytes &o = replies[k].bytes;
            for (int i = align; i < int(std::min(r.bytes.size(), o.size()) * 8); i++) {
                if (((r.bytes[i / 8] ^ o[i / 8]) >> (i % 8)) & 1) {
                    coll = i;
                    break;
                }
            }
        }
        uint8_t error = 0, main = 0;
        if (coll >= 0 && !antcl) {
            error |= 0x10; // no anticollision frame: I_err1
        } else if (coll >= 0) {
            // Bits before the collision, counted from SEL
            const int p = 8 * fullTx + coll;
            m_coll = uint8_t((p / 8) << 4 | (p % 8) << 1 | (collisionInParity ? 1 : 0));
            r.bytes.resize(coll > align ? (coll + 7) / 8 : 0);
            r.parity.clear();
            r.lastBits = uint8_t(coll > align ? coll % 8 : 0);
            if (r.lastBits)
                r.bytes.back() &= uint8_t((1 << r.lastBits) - 1);
            main |= 0x04; // I_col
        }
        if (due(corruptIn) && !r.bytes.empty())
            r.bytes.back() ^= 0xFF;
        if (due(hardErrorIn))
            error |= 0x10;
        if (due(badParityIn) && !r.parity.empty())
            r.parity[0] ^= 1;
        if (due(truncateIn) && r.bytes.size() > 1 && !r.lastBits) {
            r.bytes.pop_back();
            if (r.parity.size() > r.bytes.size())
                r.parity.pop_back();
        }
        const size_t full = r.lastBits ? r.bytes.size() - 1 : r.bytes.size();
        for (size_t i = 0; i < full && i < r.parity.size(); i++) {
            if (r.parity[i] != oddParity(r.bytes[i]))
                error |= 0x40; // I_par
        }
        if (r.bytes.size() == 1 && r.lastBits == 4)
            error |= ackFlags;
        // CRC check of the chip (Table 36)
        if (!(m_a[0x0A] & 0x80) && !shortCmd && !antcl && !stripCrc(r.bytes))
            error |= 0x80;
        const Bytes data = r.bytes;
        const uint8_t lastBits = r.lastBits;
        const size_t early = full >= 2 ? full / 2 : 0;
        const bool over = due(overflowIn);
        const uint8_t colNow = colEarly ? uint8_t(main & 0x04) : uint8_t(0);
        after(txMs + 1 + answerDelayMs, Frame_, [this, data, early, colNow] {
            m_irq[0] |= uint8_t(0x20 | colNow); // I_rxs
            m_waitRx = false;
            m_fifo.assign(data.begin(), data.begin() + early);
        });
        after(txMs + 2 + answerDelayMs + stallMs, Frame_, [this, data, lastBits, error, main, over] {
            m_fifo = data;
            m_overflow = over;
            m_lastBits = lastBits;
            m_busy = false;
            m_irq[2] |= error;
            m_irq[0] |= main;
            if (!noRxe && (rxeOnBadFrames || !((error & 0x10) || (main & 0x04))))
                m_irq[0] |= 0x10; // I_rxe
        });
    }

    uint8_t m_a[64], m_b[64];
    uint8_t m_irq[4] = {0, 0, 0, 0};
    uint8_t m_coll = 0, m_adc = 0, m_lastBits = 0;
    bool m_overflow = false, m_idRead = false, m_regToggled = false, m_field = false;
    bool m_waitRx = false, m_nrtRunning = false, m_busy = false, m_txBusy = false;
    int64_t m_oscAt = -1;
    Bytes m_fifo;
    std::vector<Event> m_events;
    std::vector<Slot> m_slots;
};

// The model behind the driver's bus interface
class St25rBus : public OsrSt25rBus
{
public:
    bool i2c() const override { return onI2c; }
    int8_t irq() override
    {
        if (!lineWired)
            return -1;
        if (lineStuck >= 0)
            return int8_t(lineStuck);
        sync();
        return !absent && chip.line() ? 1 : 0;
    }
    bool begin() override { return false; }
    void write(uint8_t reg, const uint8_t *data, uint8_t len) override
    {
        if (absent)
            return;
        sync();
        if (reg < 0x40) {
            for (uint8_t i = 0; i < len; i++)
                chip.writeA(uint8_t(reg + i), data[i]);
        } else if (reg < 0x80) {
            for (uint8_t i = 0; i < len; i++)
                chip.writeB(uint8_t(reg + i), data[i]);
        } else if (reg == 0x80) {
            chip.fifoLoad(data, len);
        } else if (reg == 0xFC) {
            chip.test(Bytes(data, data + len));
        } else if (reg >= 0xC0 && reg != 0xFB && len == 0) {
            chip.exec(reg);
        } else {
            badAccess++;
        }
    }
    void read(uint8_t reg, uint8_t *data, uint8_t len) override
    {
        sync();
        for (uint8_t i = 0; i < len; i++) {
            if (absent)
                data[i] = absentValue;
            else if (reg < 0x40)
                data[i] = chip.readA(uint8_t(reg + i));
            else if (reg < 0x80)
                data[i] = chip.readB(uint8_t(reg + i));
            else if (reg == 0x9F)
                data[i] = chip.fifoRead();
            else
                data[i] = 0;
        }
        if (!absent && reg >= 0x80 && reg != 0x9F)
            badAccess++;
    }
    uint32_t ms() override { return now; }
    // FreeRTOS: the first tick is shorter
    void sleep(uint16_t ms) override
    {
        const bool early = shortSleeps && m_active && (m_toggle = !m_toggle);
        now += !ms ? 1 : ms - (early ? 1 : 0);
        m_active = false;
    }

    St25r3916 chip;
    bool shortSleeps = false;
    uint32_t now = 0;
    bool onI2c = false;
    bool lineWired = false; // IRQ pin given to the driver
    int lineStuck = -1;     // 0, 1: the line does not follow
    bool absent = false;
    uint8_t absentValue = 0xFF;
    int badAccess = 0;      // bus use outside Table 11

private:
    bool m_active = false; // bus used since the last sleep
    bool m_toggle = false;
    void sync()
    {
        m_active = true;
        chip.lineUsed = lineWired;
        chip.tick(now);
    }
};

} // namespace fake

#endif // FAKEST25R3916_H

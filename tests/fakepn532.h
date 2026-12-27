// PN532 host link model (UM0701-02), tags of fakerc522.h.
// Commands as documented
// Open points: as the driver expects, marked
#ifndef FAKEPN532_H
#define FAKEPN532_H

#include "fakerc522.h"

#include <OsrPn532.h>

#include <map>

namespace fake {

class Pn532
{
public:
    void setTag(std::shared_ptr<Tag14A> tag)
    {
        m_tag = std::move(tag);
        m_other = nullptr;
    }
    void setOther(std::shared_ptr<Tag14A> tag) { m_other = std::move(tag); }
    void swapTags() { std::swap(m_tag, m_other); } // the other one is target 1

    // Host writes one frame
    void receive(const Bytes &f)
    {
        if (f == Bytes{0x00, 0x00, 0xFF, 0x00, 0xFF, 0x00}) { // abort
            aborts++;
            m_out.clear();
            return;
        }
        size_t i = 0;
        while (i + 1 < f.size() && !(f[i] == 0x00 && f[i + 1] == 0xFF))
            i++;
        if (i + 5 >= f.size())
            return;
        const uint8_t len = f[i + 2];
        if (uint8_t(len + f[i + 3]) != 0 || len < 2 || i + 5 + len > f.size())
            return; // no ACK: host resends (UM0701-02 6.2.2)
        uint8_t sum = 0;
        for (size_t k = 0; k <= len; k++)
            sum = uint8_t(sum + f[i + 4 + k]);
        if (sum != 0 || f[i + 4] != 0xD4)
            return;
        commands++;
        const Bytes cmd(f.begin() + i + 5, f.begin() + i + 4 + len);
        m_out.clear();
        if (!dropAck)
            m_out.push_back({0x00, 0x00, 0xFF, 0x00, 0xFF, 0x00});
        m_respAt = now;
        m_never = false;
        Bytes resp = run(cmd);
        if (silent || m_never)
            return;
        m_out.push_back(frame(uint8_t(cmd[0] + 1), resp));
        m_busy = busyPolls;
    }

    bool ready()
    {
        if (m_out.empty())
            return false;
        if (m_out.size() == 1 && now < m_respAt)
            return false; // still waiting for the tag
        if (m_out.size() == 1 && m_busy > 0) {
            m_busy--;
            return false;
        }
        return true;
    }

    Bytes read(uint8_t n)
    {
        Bytes b = m_out.empty() ? Bytes() : m_out.front();
        if (!m_out.empty())
            m_out.pop_front();
        if (wireMax && b.size() + 1 > wireMax) // status byte first
            b.resize(wireMax - 1);
        b.resize(n, 0x00);
        return b;
    }

    Bytes frame(uint8_t code, const Bytes &data)
    {
        Bytes f{0x00, 0x00, 0xFF, uint8_t(data.size() + 2), 0, 0xD5, code};
        f[4] = uint8_t(0x100 - f[3]);
        uint8_t sum = uint8_t(0xD5 + code);
        for (uint8_t b : data) {
            f.push_back(b);
            sum = uint8_t(sum + b);
        }
        f.push_back(uint8_t(0x100 - sum));
        f.push_back(0x00);
        if (corruptNext) {
            f[f.size() - 2] ^= 0xFF;
            corruptNext = false;
        }
        return f;
    }

    bool fieldOn() const { return m_regs.at(0x6304) & 0x03; }

    std::map<uint16_t, uint8_t> m_regs{{0x6302, 0x80}, {0x6303, 0x80}, {0x6304, 0x80},
                                       {0x6338, 0x00}, {0x633C, 0x00}, {0x633D, 0x00}};
    int commands = 0;
    int aborts = 0;
    uint32_t now = 0;
    uint8_t parameters = 0x34; // SetParameters flags
    int retryCode = 0x0A;      // fRetryTimeout: 100 us * 2^(n-1)
    bool endlessList = true;   // MxRtyPassiveActivation FFh
    // Off time that resets a tag
    uint32_t tagOffMs = 5;
    int listed = 0;      // InListPassiveTarget calls
    int selects = 0;     // InSelect calls
    bool failSelect = false;
    std::shared_ptr<Tag14A> afterFailedSelect; // exchanged for target 1
    bool missesHalt = false; // the first target answers REQA again
    int busyPolls = 0;   // RDY = 0 this often before a response
    uint8_t ic = 0x32;   // GetFirmwareVersion IC
    size_t wireMax = 0;  // Wire buffer, 0: large enough
    bool dropAck = false;
    bool silent = false; // ACK, then no response
    bool corruptNext = false;
    bool sam = false;    // SAMConfiguration done

private:
    void setField(bool on)
    {
        if (on == fieldOn())
            return;
        m_regs[0x6304] = uint8_t((m_regs[0x6304] & ~0x03) | (on ? 0x03 : 0));
        m_target = false;
        if (!on)
            m_offAt = now;
        else {
            for (Tag14A *t : {m_tag.get(), m_other.get()}) {
                if (t && (t->state == Tag14A::Off || now - m_offAt >= tagOffMs))
                    t->powerOn();
            }
        }
    }

    // The status comes after fRetryTimeout
    void mute()
    {
        if (retryCode)
            m_respAt = now + (1u << (retryCode - 1)) / 10;
        else
            m_never = true;
    }

    void crypto(bool on)
    {
        m_regs[0x6338] = uint8_t((m_regs[0x6338] & ~0x08) | (on ? 0x08 : 0));
    }
    bool crypto() const { return m_regs.at(0x6338) & 0x08; }

    Reply tagFrame(const Bytes &frame, uint8_t bits) { return tagFrame(m_tag.get(), frame, bits); }
    Reply tagFrame(Tag14A *tag, const Bytes &frame, uint8_t bits)
    {
        if (!tag || !fieldOn())
            return std::nullopt;
        const Reply r = tag->handle(frame, bits, crypto());
        if (r && tag->replyMs && retryCode && tag->replyMs * 10 >= (1 << (retryCode - 1)))
            return std::nullopt;
        return r;
    }

    // Anticollision, select: SENS_RES, SEL_RES, NFCID1
    // stored: only this UID gets the SELECT
    std::optional<Bytes> activate(Tag14A *tag, uint8_t wake, const Bytes *stored = nullptr)
    {
        const Reply atqa = tagFrame(tag, {wake}, 7);
        if (!atqa || atqa->bytes.size() != 2)
            return std::nullopt;
        Bytes uid;
        static const uint8_t sel[3] = {0x93, 0x95, 0x97};
        uint8_t sak = 0;
        for (int lvl = 0; lvl < 3; lvl++) {
            const Reply part = tagFrame(tag, {sel[lvl], 0x20}, 0);
            if (!part || part->bytes.size() != 5)
                return std::nullopt;
            const bool more = part->bytes[0] == 0x88;
            if (stored && (stored->size() < uid.size() + (more ? 3 : 4)
                           || !std::equal(part->bytes.begin() + more, part->bytes.begin() + 4, stored->begin() + long(uid.size()))))
                return std::nullopt;
            Bytes s{sel[lvl], 0x70};
            s.insert(s.end(), part->bytes.begin(), part->bytes.end());
            const Reply r = tagFrame(tag, withCrc(s), 0);
            const auto body = r ? stripCrc(r->bytes) : std::nullopt;
            if (!body || body->size() != 1)
                return std::nullopt;
            sak = (*body)[0];
            const bool ct = part->bytes[0] == 0x88;
            uid.insert(uid.end(), part->bytes.begin() + (ct ? 1 : 0), part->bytes.begin() + 4);
            if (!(sak & 0x04))
                break;
        }
        Bytes out{atqa->bytes[1], atqa->bytes[0], sak, uint8_t(uid.size())};
        out.insert(out.end(), uid.begin(), uid.end());
        return out;
    }

    // REQA; all targets but the last sleep (7.3.5)
    Bytes list(int maxTags)
    {
        listed++;
        setField(true);
        m_target = m_known = false;
        Bytes out{0x00};
        for (int search = 0; search < 4 && out[0] < maxTags; ++search) {
            for (Tag14A *t : {m_tag.get(), m_other.get()}) {
                const auto found = activate(t, 0x26);
                if (!found)
                    continue;
                out.push_back(++out[0]);
                out.insert(out.end(), found->begin(), found->end());
                m_known = true;
                m_uid = Bytes(found->begin() + 4, found->end());
                m_target = out[0] == maxTags && t == m_tag.get();
                if (out[0] < maxTags && missesHalt)
                    t->toIdle();
                else if (out[0] < maxTags)
                    tagFrame(t, withCrc({0x50, 0x00}), 0);
                break;
            }
        }
        if (!out[0]) {
            m_never = endlessList;
            setField(false); // no target: field off (UM0701-02 7.3.5)
        }
        return out;
    }

    // Two-part commands, 4-bit ACK; guessed 0x14 on NAK
    uint8_t ackStep(const Bytes &frame)
    {
        const Reply r = tagFrame(withCrc(frame), 0);
        if (!r) {
            mute();
            return 0x01;
        }
        return r->lastBits == 4 && (r->bytes[0] & 0x0F) == 0x0A ? 0x00 : 0x14;
    }

    Bytes exchange(const Bytes &d)
    {
        if (!m_target || d.size() < 2 || d[0] != 0x01)
            return {0x27};
        const Bytes c(d.begin() + 1, d.end());
        if ((c[0] == 0x60 || c[0] == 0x61) && c.size() == 12) {
            const bool ok = m_tag && fieldOn() && crypto() == (m_tag->authSector >= 0) && m_tag->auth(c);
            crypto(ok);
            return {uint8_t(ok ? 0x00 : 0x14)};
        }
        if (c[0] == 0x30 && c.size() == 2) {
            const Reply r = tagFrame(withCrc(c), 0);
            const auto body = r && r->lastBits == 0 ? stripCrc(r->bytes) : std::nullopt;
            if (!r)
                mute();
            // NAK: guessed; CRC error: UM0701-02 Table 13
            if (!body || body->size() != 16)
                return {uint8_t(!r ? 0x01 : r->lastBits ? 0x14 : 0x02)};
            Bytes out{0x00};
            out.insert(out.end(), body->begin(), body->end());
            return out;
        }
        if (c[0] == 0xA0 && c.size() == 18) {
            const uint8_t st = ackStep({0xA0, c[1]});
            return {st ? st : ackStep(Bytes(c.begin() + 2, c.end()))};
        }
        // Measured (V1.6, NTAG216): a NAK is no error
        if (c[0] == 0xA2 && c.size() == 6)
            return {uint8_t(ackStep(c) == 0x01 ? 0x01 : 0x00)};
        return {0x10}; // invalid parameter
    }

    // CRC and bits as CIU registers say (7.3.9)
    // Without a target, too (measured, firmware 1.6)
    Bytes thru(const Bytes &d)
    {
        Bytes f = d;
        if (m_regs[0x6302] & 0x80)
            f = withCrc(f);
        const Reply r = tagFrame(f, m_regs[0x633D] & 0x07);
        if (!r) {
            mute();
            return {0x01};
        }
        Bytes data = r->bytes;
        if (m_regs[0x6303] & 0x80) {
            const auto body = r->lastBits == 0 ? stripCrc(data) : std::nullopt;
            if (!body)
                return {0x02};
            data = *body;
        }
        m_regs[0x633C] = uint8_t((m_regs[0x633C] & ~0x07) | (r->lastBits & 0x07));
        Bytes out{0x00};
        out.insert(out.end(), data.begin(), data.end());
        return out;
    }

    Bytes run(const Bytes &c)
    {
        const Bytes a(c.begin() + 1, c.end());
        switch (c[0]) {
        case 0x02:
            return {ic, 0x01, 0x06, 0x07};
        case 0x14:
            sam = a.size() >= 1 && a[0] == 0x01;
            return {};
        case 0x12:
            if (a.size() == 1)
                parameters = a[0];
            return {};
        case 0x32:
            if (a.size() == 2 && a[0] == 0x01)
                setField(a[1] & 0x01);
            if (a.size() == 4 && a[0] == 0x02)
                retryCode = a[3];
            if (a.size() == 4 && a[0] == 0x05)
                endlessList = a[3] == 0xFF;
            return {};
        case 0x4A:
            return a.size() == 2 && (a[0] == 1 || a[0] == 2) && a[1] == 0x00 ? list(a[0]) : Bytes{0x10};
        case 0x40:
            return exchange(a);
        case 0x42:
            return thru(a);
        case 0x44:
            if (m_target)
                tagFrame(withCrc({0x50, 0x00}), 0);
            m_target = false;
            crypto(false);
            return {0x00};
        case 0x54:
            selects++;
            if (!m_known || a != Bytes{0x01})
                return {0x27};
            if (failSelect) {
                if (afterFailedSelect)
                    m_tag = afterFailedSelect;
                return {0x01};
            }
            if (!m_target)
                m_target = bool(activate(m_tag.get(), 0x52, &m_uid)); // UM0701-02 Table 25
            return {uint8_t(m_target ? 0x00 : 0x01)};
        case 0x06: {
            Bytes out;
            for (size_t i = 0; i + 1 < a.size(); i += 2)
                out.push_back(m_regs[uint16_t(a[i] << 8 | a[i + 1])]);
            return out;
        }
        case 0x08:
            for (size_t i = 0; i + 2 < a.size(); i += 3)
                m_regs[uint16_t(a[i] << 8 | a[i + 1])] = a[i + 2];
            return {};
        default:
            return {};
        }
    }

    std::deque<Bytes> m_out;
    std::shared_ptr<Tag14A> m_tag, m_other; // target 1, a second tag
    Bytes m_uid; // of the last one listed
    bool m_known = false, m_target = false, m_never = false; // target 1: listed, selected
    int m_busy = 0;
    uint32_t m_offAt = 0, m_respAt = 0;
};

class Pn532Bus : public OsrFrameBus
{
public:
    bool begin() override { return false; }
    bool write(const uint8_t *frame, uint8_t len) override
    {
        if (absent)
            return !nack;
        if (nackWrites > 0) { // I2C: busy after an exchange
            nackWrites--;
            return false;
        }
        if (chip.wireMax && len > chip.wireMax)
            return false; // as OsrPn532I2c
        chip.now = now;
        chip.receive(Bytes(frame, frame + len));
        return true;
    }
    bool ready() override
    {
        chip.now = now;
        return absent ? absentReady : chip.ready();
    }
    void read(uint8_t *data, uint8_t len) override
    {
        const Bytes b = absent ? Bytes(len, 0xFF) : chip.read(len);
        std::copy(b.begin(), b.end(), data);
    }
    uint32_t ms() override { return now; }
    void sleep(uint16_t ms) override { now += ms ? ms : 1; }

    Pn532 chip;
    uint32_t now = 0;
    bool absent = false;
    bool absentReady = true; // MISO pulled up: RDY reads 1
    bool nack = false;       // I2C: nobody acknowledges the address
    int nackWrites = 0;      // address not acknowledged this often
};

} // namespace fake

#endif // FAKEPN532_H

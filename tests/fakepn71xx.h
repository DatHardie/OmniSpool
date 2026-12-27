// NCI model of PN7150 and PN7160
// Counts what the host must never do
#ifndef FAKEPN71XX_H
#define FAKEPN71XX_H

#include "fakenfcv.h"
#include "fakerc522.h"

#include <OsrPn71xx.h>

#include <cmath>
#include <map>
#include <utility>

namespace fake {

class Pn71xx
{
public:
    enum State { Boot, Idle, Discovery, HostSelect, Active };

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

    bool field() const { return state != Boot && state != Idle; }
    bool polls15() const { return m_tech == 0x06; }

    // VEN pulse
    void hardReset()
    {
        m_queue.clear();
        m_pos = 0;
        setState(Boot);
        m_map.clear();
        m_propAct = false;
    }

    // One complete write transfer from the host
    void receive(const Bytes &p, uint32_t now)
    {
        tick(now);
        sent.push_back(p);
        if (irq(now))
            writesWhileIrq++; // forbidden (UM10936 3.4)
        if (p.size() < 3 || p.size() != size_t(3 + p[2])) {
            incomplete++;
            return;
        }
        const int mt = p[0] >> 5;
        const Bytes a(p.begin() + 3, p.end());
        if (mt == 0)
            return polls15() ? data15(a, now) : data(a);
        if (mt != 1)
            return; // responses and notifications are ignored
        const int gid = p[0] & 0x0F, oid = p[1] & 0x3F;
        const auto rsp = [&](Bytes payload) {
            Bytes r{uint8_t(0x40 | gid), uint8_t(oid), uint8_t(payload.size())};
            r.insert(r.end(), payload.begin(), payload.end());
            m_queue.push_back(r);
        };
        if (gid == 0 && oid == 0) { // CORE_RESET_CMD
            if (a != Bytes{0x00})
                configResets++; // only "keep configuration"
            setState(Idle);
            m_init = false;
            m_propAct = false;
            if (!nci2) {
                rsp({0x00, 0x11, 0x00});
            } else {
                rsp({0x00});
                m_queue.push_back({0x60, 0x00, 0x09, 0x02, 0x00, 0x20, 0x04, 0x04, modelId, 0x12, 0x50, fwMinor});
            }
            return;
        }
        if (state == Boot)
            return rsp({0x06});
        if (gid == 0 && oid == 1) { // CORE_INIT_CMD
            if (a != (nci2 ? Bytes{0x00, 0x00} : Bytes{}))
                return rsp({0x05});
            m_init = true;
            if (nci2)
                return rsp({0x00, 0x1A, 0x7E, 0x06, 0x02, 0x01, 0xD0, 0x02, 0xFF, 0xFF, 0x01, 0xFF, 0x00,
                            0x08, 0x00, 0x00, 0x01, 0x00, 0x02, 0x00, 0x03, 0x00, 0x80, 0x00});
            return rsp({0x00, 0x1E, 0x1A, 0x00, 0x00, 0x04, 0x01, 0x02, 0x03, 0x80, 0x01, 0x00, 0x00,
                        0xFF, 0xFF, 0x00, 0x04, 0x51, rom, fwMajor, fwMinor});
        }
        if (!m_init)
            return rsp({0x06});
        if (gid == 0 && oid == 2) { // CORE_SET_CONFIG_CMD: an EEPROM write
            eepromWrites++;
            return rsp({0x00, 0x00});
        }
        if (gid == 0 && oid == 3) { // CORE_GET_CONFIG_CMD
            if (state != Idle)
                return rsp({0x06, 0x00});
            if (a == Bytes{0x01, 0x00} && totalDuration >= 0)
                return rsp({0x00, 0x01, 0x00, 0x02, uint8_t(totalDuration), uint8_t(totalDuration >> 8)});
            return rsp({0x09, 0x00});
        }
        if (gid == 0x0F && oid == 2) { // NCI_PROPRIETARY_ACT_CMD
            m_propAct = true;
            return rsp({0x00, 0x00, 0x00, 0x01, 0x10});
        }
        if (gid == 1 && oid == 0) { // RF_DISCOVER_MAP_CMD
            if (state != Idle)
                return rsp({0x06});
            m_map.clear();
            for (size_t i = 1; i + 2 < a.size() + 0u && i < size_t(1 + 3 * a[0]); i += 3)
                m_map[a[i]] = a[i + 2];
            return rsp({0x00});
        }
        if (gid == 1 && oid == 3) { // RF_DISCOVER_CMD
            if (state != Idle)
                return rsp({0xA0});
            if (!m_propAct || a.size() != 3 || a[0] != 0x01 || a[2] != 0x01 || (a[1] != 0x00 && a[1] != 0x06))
                return rsp({0x06});
            m_tech = a[1];
            setState(Discovery);
            m_pollAt = now + (firstPollMs >= 0 ? firstPollMs : 0);
            return rsp({0x00});
        }
        if (gid == 1 && oid == 4) { // RF_DISCOVER_SELECT_CMD
            if (state != HostSelect || a.size() != 3)
                return rsp({0x06});
            rsp({0x00});
            if (polls15()) { // at once, unchecked (UM10936 6.4.4)
                if (a[0] >= 1 && a[0] <= m_found15.size() && a[1] == 0x06 && a[2] == 0x01)
                    activate15(m_found15[a[0] - 1], a[0]);
                else
                    m_queue.push_back({0x60, 0x07, 0x01, 0xA1});
                return;
            }
            Tag14A *t = a[0] >= 1 && a[0] <= m_found.size() ? m_found[a[0] - 1] : nullptr;
            if (t && a[2] == interfaceFor(t) && activate(t, a[0]))
                return;
            m_queue.push_back({0x60, 0x07, 0x01, 0xA1});
            return;
        }
        if (gid == 1 && oid == 6) { // RF_DEACTIVATE_CMD
            if (state == Idle || a.size() != 1)
                return rsp({0x06});
            if (state != Active) {
                setState(Idle);
                return rsp({0x00});
            }
            if (a[0] == 0x01) {
                if (m_intf == 0x80 && sleepRejectedOnTagCmd)
                    return rsp({0x01});
                rsp({0x00});
                // NCI 2.0: state machine only (UM11495 5.5)
                if (m_active && !nci2)
                    m_active->handle(withCrc({0x50, 0x00}), 0, m_crypto);
                m_crypto = false;
                m_active = nullptr;
                state = HostSelect;
                m_queue.push_back({0x61, 0x06, 0x02, 0x01, 0x00});
                return;
            }
            rsp({0x00});
            m_queue.push_back({0x61, 0x06, 0x02, a[0], 0x00});
            if (a[0] == 0x03) {
                setState(Idle); // field off, then polling again
                setState(Discovery);
                m_pollAt = now + (firstPollMs >= 0 ? firstPollMs : 0);
            } else {
                setState(Idle);
            }
            return;
        }
        unknownCommands++;
        rsp({0x05});
    }

    bool irq(uint32_t now)
    {
        tick(now);
        return !m_queue.empty() && (m_queue.front()[0] != 0x00 || now >= m_dataAt);
    }

    // Header and payload may come in separate transfers
    Bytes read(uint8_t n)
    {
        Bytes out;
        if (m_queue.empty()) {
            idleReads++;
            return Bytes(n, 0x00);
        }
        Bytes &p = m_queue.front();
        while (out.size() < n && m_pos < p.size())
            out.push_back(p[m_pos++]);
        out.resize(n, 0x00); // more clocks: zeros
        if (m_pos >= p.size()) {
            m_queue.pop_front();
            m_pos = 0;
        }
        return out;
    }

    void push(const Bytes &packet) { m_queue.push_back(packet); }

    // Restart by itself: A0h assert, A3h watchdog
    void selfReset(uint8_t reason)
    {
        m_queue.clear();
        m_pos = 0;
        setState(Idle);
        m_init = false;
        m_propAct = false;
        m_map.clear();
        m_queue.push_back({0x60, 0x00, 0x09, reason, 0x00, 0x20, 0x04, 0x04, modelId, 0x12, 0x50, fwMinor});
    }

    State state = Boot;
    std::vector<Bytes> sent;
    // Settings of a test
    bool nci2 = false;       // PN7160, PN7161
    uint8_t modelId = 0x61;  // CORE_RESET_NTF: 61h PN7160, 71h PN7161
    uint8_t rom = 0x10, fwMajor = 0x01, fwMinor = 0xA0;
    int totalDuration = 1000; // ms; -1: not readable
    int firstPollMs = -1;     // first poll after RF_DISCOVER_CMD
    bool sleepRejectedOnTagCmd = false;
    bool creditOnMute = true;
    bool muteNotification = false; // CORE_INTERFACE_ERROR_NTF for a mute tag
    bool corruptNext = false;
    bool listedStayQuiet = true; // NFC-V, several tags (assumed)
    bool optionMute = false;     // NFC-V: option bit loses the answer (assumed)
    // What the host must not do
    int eepromWrites = 0, configResets = 0, writesWhileIrq = 0, creditViolations = 0;
    int incomplete = 0, unknownCommands = 0, idleReads = 0;

private:
    void setState(State s)
    {
        const bool was = field();
        state = s;
        if (was != field()) {
            for (auto &t : m_tags)
                was ? t->powerOff() : t->powerOn();
            v.power(!was);
        }
        if (s != Active) {
            m_active = nullptr;
            m_crypto = false;
        }
        if (s == Boot || s == Idle || s == Discovery) {
            m_found.clear();
            m_found15.clear();
        }
    }

    static uint8_t protocolOf(uint8_t sak)
    {
        if (sak == 0x08 || sak == 0x18 || sak == 0x09)
            return 0x80; // MIFARE Classic
        return sak & 0x20 ? 0x04 : 0x02;
    }
    uint8_t interfaceFor(Tag14A *t)
    {
        const auto it = m_map.find(protocolOf(m_sak[t]));
        return it == m_map.end() ? 0x01 : it->second;
    }

    // Poll: one tag is activated, several are listed
    void tick(uint32_t now)
    {
        if (state != Discovery || now < m_pollAt)
            return;
        m_pollAt = now + (totalDuration > 0 ? totalDuration : 1000);
        if (polls15())
            return poll15();
        m_found.clear();
        std::vector<Bytes> atqa;
        for (auto &t : m_tags) {
            t->toIdle();
            const Reply r = t->handle({0x52}, 7, false);
            if (!r || r->bytes.size() != 2)
                continue;
            m_found.push_back(t.get());
            atqa.push_back(r->bytes);
            m_atqa[t.get()] = r->bytes;
        }
        if (m_found.empty())
            return;
        if (m_found.size() == 1) {
            if (!activate(m_found[0], 1))
                m_queue.push_back({0x60, 0x07, 0x01, 0xA1});
            return;
        }
        for (size_t i = 0; i < m_found.size(); i++) {
            Tag14A *t = m_found[i];
            m_sak[t] = sakOf(t);
            const Bytes uid = t->uid();
            Bytes n{0x61, 0x03, 0, uint8_t(i + 1), protocolOf(m_sak[t]), 0x00, uint8_t(uid.size() + 5),
                    m_atqa[t][0], m_atqa[t][1], uint8_t(uid.size())};
            n.insert(n.end(), uid.begin(), uid.end());
            n.push_back(0x01);
            n.push_back(m_sak[t]);
            n.push_back(i + 1 < m_found.size() ? 0x02 : 0x00);
            n[2] = uint8_t(n.size() - 3);
            m_queue.push_back(n);
        }
        state = HostSelect;
    }

    // UM10936 6.4.4: two tags at most
    void poll15()
    {
        m_found15.clear();
        v.power(false);
        v.power(true);
        size_t answers = 0;
        for (auto &t : v.tags) {
            const auto r = t->handle(withCrc15({0x26, 0x01, 0x00}));
            const auto body = r ? stripCrc15(*r) : std::nullopt;
            if (!body || body->size() != 10)
                continue;
            if (++answers <= 2)
                m_found15.push_back(*body);
        }
        if (m_found15.size() == 1)
            return activate15(m_found15[0], 1);
        for (size_t i = 0; i < m_found15.size(); i++) {
            const Bytes &inv = m_found15[i];
            Bytes n{0x61, 0x03, 0x0F, uint8_t(i + 1), 0x06, 0x06, 0x0A};
            n.insert(n.end(), inv.begin(), inv.end());
            n.push_back(i == 0 ? 0x02 : answers > 2 ? 0x01 : 0x00);
            m_queue.push_back(n);
            if (listedStayQuiet) {
                Bytes quiet{0x22, 0x02};
                quiet.insert(quiet.end(), inv.begin() + 2, inv.end());
                for (auto &t : v.tags)
                    t->handle(withCrc15(quiet));
            }
            state = HostSelect;
        }
    }

    // UM10936 Table 64, UM11495 Table 78: inventory response
    void activate15(const Bytes &inv, uint8_t id)
    {
        m_credit = true;
        m_intf = 0x01;
        state = Active;
        Bytes n{0x61, 0x05, 0, id, m_intf, 0x06, activationTech15, 0xFF, 0x01, 0x0A};
        n.insert(n.end(), inv.begin(), inv.end());
        const uint8_t rate = nci2 ? 0x20 : 0x80; // 26 kbit/s
        n.insert(n.end(), {activationTech15, rate, rate, 0x00});
        n[2] = uint8_t(n.size() - 3);
        m_queue.push_back(n);
    }

    // Transparent, the chip handles the CRC
    void data15(const Bytes &a, uint32_t now)
    {
        if (state != Active)
            return;
        if (!m_credit)
            creditViolations++;
        m_credit = false;
        int replies = 0, slow = 0;
        auto r = v.send(withCrc15(a), &replies, &slow);
        if (optionMute && !a.empty() && (a[0] & 0x44) == 0x40)
            r.reset();
        if (r || creditOnMute) {
            m_queue.push_back({0x60, 0x06, 0x03, 0x01, 0x00, 0x01});
            m_credit = true;
        }
        if (!r) {
            if (muteNotification)
                m_queue.push_back({0x60, 0x08, 0x02, 0xB2, 0x00});
            return;
        }
        if (corruptNext) {
            r->back() ^= 0xFF;
            corruptNext = false;
        }
        const auto plain = replies == 1 ? stripCrc15(*r) : std::nullopt;
        // Damaged: part of the answer and status 02
        Bytes body = plain ? *plain : Bytes(r->begin(), r->end() - std::min<long>(2, long(r->size())));
        const bool fits = body.size() <= 254;
        body.resize(std::min<size_t>(body.size(), 254));
        body.push_back(plain && fits ? 0x00 : 0x02);
        body.insert(body.begin(), {0x00, 0x00, uint8_t(body.size())});
        m_queue.push_back(body);
        // 26.48 kbit/s both ways
        m_dataAt = now + uint32_t(slow + std::ceil((a.size() + 2 + r->size()) * 8 / 26.48));
    }

    // SAK from a full select
    uint8_t sakOf(Tag14A *t)
    {
        uint8_t sak = 0;
        selectTag(t, &sak);
        t->toIdle();
        return sak;
    }

    bool selectTag(Tag14A *t, uint8_t *sak)
    {
        for (auto &o : m_tags)
            if (o.get() != t && o->state != Tag14A::Off && o->state != Tag14A::Halt)
                o->toIdle();
        if (t->state != Tag14A::Ready && !t->handle({0x52}, 7, false))
            return false;
        static const uint8_t sel[3] = {0x93, 0x95, 0x97};
        const std::vector<Bytes> levels = t->levels();
        for (size_t l = 0; l < levels.size(); l++) {
            const Bytes &part = levels[l];
            Bytes f{sel[l], 0x70, part[0], part[1], part[2], part[3],
                    uint8_t(part[0] ^ part[1] ^ part[2] ^ part[3])};
            const Reply r = t->handle(withCrc(f), 0, false);
            const auto body = r ? stripCrc(r->bytes) : std::nullopt;
            if (!body || body->size() != 1)
                return false;
            *sak = (*body)[0];
        }
        return t->state == Tag14A::Active;
    }

    bool activate(Tag14A *t, uint8_t id)
    {
        uint8_t sak = 0;
        const bool present = std::any_of(m_tags.begin(), m_tags.end(),
                                         [t](const std::shared_ptr<Tag14A> &o) { return o.get() == t; });
        if (!present || t->state == Tag14A::Off || !selectTag(t, &sak))
            return false;
        m_active = t;
        m_crypto = false;
        m_credit = true;
        m_sak[t] = sak;
        m_intf = interfaceFor(t);
        state = Active;
        const Bytes uid = t->uid();
        Bytes n{0x61, 0x05, 0, id, m_intf, protocolOf(sak), activationTech, 0xFF, 0x01,
                uint8_t(uid.size() + 5), m_atqa[t][0], m_atqa[t][1], uint8_t(uid.size())};
        n.insert(n.end(), uid.begin(), uid.end());
        n.insert(n.end(), {0x01, sak, 0x00, 0x00, 0x00, 0x00});
        n[2] = uint8_t(n.size() - 3);
        m_queue.push_back(n);
        return true;
    }

    // Data packet on the static RF connection
    void data(const Bytes &a)
    {
        if (state != Active || !m_active)
            return; // ignored (NCI 1.0 3.6)
        if (!m_credit)
            creditViolations++;
        m_credit = false;
        const auto credit = [this] {
            m_queue.push_back({0x60, 0x06, 0x03, 0x01, 0x00, 0x01});
            m_credit = true;
        };
        const auto reply = [this](Bytes payload) {
            Bytes r{0x00, 0x00, uint8_t(payload.size())};
            r.insert(r.end(), payload.begin(), payload.end());
            m_queue.push_back(r);
        };
        const bool present = m_active->state != Tag14A::Off;
        if (m_intf == 0x80 && !a.empty() && a[0] == 0x40) { // MFC_Authenticate_REQ
            credit();
            if (a.size() != 9 || !(a[2] & 0x10))
                return reply({0x40, 0x03});
            const uint8_t block = uint8_t(a[1] < 32 ? a[1] * 4 : 128 + (a[1] - 32) * 16);
            Bytes d{uint8_t(a[2] & 0x80 ? 0x61 : 0x60), block};
            d.insert(d.end(), a.begin() + 3, a.end());
            const Bytes uid = m_active->uid();
            d.insert(d.end(), uid.end() - 4, uid.end());
            const bool ok = present && m_active->auth(d);
            if (!ok)
                m_active->toIdle();
            m_crypto = ok;
            return reply({0x40, uint8_t(ok ? 0x00 : 0x03)});
        }
        const bool tagCmd = m_intf == 0x80;
        if (tagCmd && (a.empty() || a[0] != 0x10)) {
            unknownCommands++;
            return;
        }
        const Bytes frame(a.begin() + (tagCmd ? 1 : 0), a.end());
        Reply r = present ? m_active->handle(withCrc(frame), 0, m_crypto) : std::nullopt;
        if (!r) { // mute tag
            if (creditOnMute)
                credit();
            if (tagCmd)
                reply({0x10, 0xB2});
            else if (muteNotification)
                m_queue.push_back({0x60, 0x08, 0x02, 0xB2, 0x00});
            return;
        }
        credit();
        Bytes body = r->bytes;
        uint8_t status = 0x00;
        if (r->lastBits == 0) {
            if (corruptNext) {
                body.back() ^= 0xFF;
                corruptNext = false;
            }
            const auto plain = stripCrc(body);
            if (plain)
                body = *plain;
            else
                status = tagCmd ? 0xB0 : 0x02;
        } else if (body.size() == 1 && r->lastBits == 4) {
            // Only 4 bits are ACK/NAK (NCI 8.2.1.2)
            body = {uint8_t(body[0] & 0x0F)};
            status = ackStatus;
        } else {
            status = tagCmd ? 0xB0 : 0x02;
        }
        if (status != 0x00 && status != ackStatus)
            body.clear();
        if (tagCmd)
            body.insert(body.begin(), 0x10);
        body.push_back(status);
        reply(body);
    }

public:
    uint8_t ackStatus = 0x00;      // status octet after ACK or NAK
    uint8_t activationTech = 0x00; // NFC-A passive poll
    uint8_t activationTech15 = 0x06;

private:
    std::deque<Bytes> m_queue;
    size_t m_pos = 0;
    std::vector<std::shared_ptr<Tag14A>> m_tags;
    std::vector<Tag14A *> m_found;
    std::vector<Bytes> m_found15; // inventory responses
    std::map<Tag14A *, Bytes> m_atqa;
    std::map<Tag14A *, uint8_t> m_sak;
    std::map<uint8_t, uint8_t> m_map; // protocol -> interface
    Tag14A *m_active = nullptr;
    uint32_t m_pollAt = 0, m_dataAt = 0;
    uint8_t m_intf = 0x01, m_tech = 0x00;
    bool m_init = false, m_propAct = false, m_crypto = false, m_credit = false;
};

class Pn71xxBus : public OsrFrameBus
{
public:
    bool begin() override
    {
        resets++;
        if (ven)
            chip.hardReset();
        return ven;
    }
    bool write(const uint8_t *frame, uint8_t len) override
    {
        if (absent)
            return false; // address NACK
        if (nackWrites > 0) {
            nackWrites--;
            for (const Bytes &p : std::exchange(afterRefusal, {}))
                chip.push(p);
            return false;
        }
        chip.receive(Bytes(frame, frame + len), now);
        if (frame[0] == 0x00)
            for (const Bytes &p : std::exchange(afterWrite, {}))
                chip.push(p);
        return true;
    }
    bool ready() override { return absent ? floatingIrq : chip.irq(now); }
    void read(uint8_t *data, uint8_t len) override
    {
        const Bytes b = absent ? Bytes(len, 0xFF) : chip.read(len);
        std::copy_n(b.begin(), std::min<size_t>(b.size(), len), data);
    }
    uint32_t ms() override { return now; }
    void sleep(uint16_t ms) override { now += ms ? ms : 1; }

    Pn71xx chip;
    uint32_t now = 0;
    int resets = 0;
    int nackWrites = 0;       // writes the chip does not take
    std::vector<Bytes> afterWrite; // packets after the next data packet
    std::vector<Bytes> afterRefusal; // packets after the next refused write
    bool ven = true;          // VEN wired
    bool absent = false;      // nothing at the address
    bool floatingIrq = false; // IRQ pin reads high without a chip
};

} // namespace fake

#endif // FAKEPN71XX_H

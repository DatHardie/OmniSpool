// MIFARE Classic tag with real Crypto1
// Cipher: Garcia et al., ESORICS 2008, section 2
#ifndef FAKECRYPTO1_H
#define FAKECRYPTO1_H

#include "fakerc522.h"

#include <array>

namespace fake {

// Bytes with one parity bit each
struct AirFrame
{
    Bytes bytes;
    std::vector<uint8_t> parity; // one per full byte
    uint8_t lastBits = 0;        // 1-7: last byte is partial
};

inline uint8_t oddParity(uint8_t v)
{
    int ones = 0;
    for (int i = 0; i < 8; i++)
        ones += (v >> i) & 1;
    return ones % 2 == 0 ? 1 : 0;
}

inline AirFrame plainAir(const Frame &f)
{
    AirFrame a{f.bytes, {}, f.lastBits};
    const size_t full = f.lastBits ? f.bytes.size() - 1 : f.bytes.size();
    for (size_t i = 0; i < full; i++)
        a.parity.push_back(oddParity(f.bytes[i]));
    return a;
}

// Tag side of the cipher, state x0..x47
class TagCrypto1
{
public:
    void init(const uint8_t *key)
    {
        for (int i = 0; i < 48; i++)
            x[i] = (key[i / 8] >> (i % 8)) & 1;
    }
    uint8_t peek() const
    {
        return fc(fa(x[9], x[11], x[13], x[15]), fb(x[17], x[19], x[21], x[23]),
                  fb(x[25], x[27], x[29], x[31]), fa(x[33], x[35], x[37], x[39]),
                  fb(x[41], x[43], x[45], x[47]));
    }
    uint8_t bit(uint8_t in, bool enc)
    {
        static const int taps[] = {0, 5, 9, 10, 12, 14, 15, 17, 19, 24, 25, 27, 29, 35, 39, 41, 42, 43};
        const uint8_t z = peek();
        uint8_t fbk = in ^ (enc ? z : 0);
        for (int t : taps)
            fbk ^= x[t];
        for (int i = 0; i < 47; i++)
            x[i] = x[i + 1];
        x[47] = fbk & 1;
        return z;
    }
    uint8_t byte(uint8_t in, bool enc)
    {
        uint8_t v = 0;
        for (int i = 0; i < 8; i++)
            v |= uint8_t(bit((in >> i) & 1, enc) << i);
        return v;
    }

private:
    static uint8_t fa(uint8_t a, uint8_t b, uint8_t c, uint8_t d) { return ((a | b) ^ (a & d)) ^ (c & ((a ^ b) | d)); }
    static uint8_t fb(uint8_t a, uint8_t b, uint8_t c, uint8_t d) { return ((a & b) | c) ^ ((a ^ b) & (c | d)); }
    static uint8_t fc(uint8_t a, uint8_t b, uint8_t c, uint8_t d, uint8_t e)
    {
        return (a | ((b | e) & (d ^ e))) ^ ((a ^ (b & d)) & ((c ^ d) | (b & e)));
    }
    std::array<uint8_t, 48> x{};
};

// suc() of the tag PRNG, bits as sent
inline Bytes prngSuc(Bytes n, int steps)
{
    std::array<uint8_t, 32> b{};
    for (int i = 0; i < 32; i++)
        b[i] = (n[i / 8] >> (i % 8)) & 1;
    while (steps--) {
        const uint8_t next = b[16] ^ b[18] ^ b[19] ^ b[21];
        for (int i = 0; i < 31; i++)
            b[i] = b[i + 1];
        b[31] = next;
    }
    Bytes out(4, 0);
    for (int i = 0; i < 32; i++)
        out[i / 8] |= uint8_t(b[i] << (i % 8));
    return out;
}

// MIFARE Classic 1K with a 7-byte UID
class Mfc1k7 : public Mfc1k
{
public:
    explicit Mfc1k7(const Bytes &uid7) : Mfc1k(Bytes(uid7.begin(), uid7.begin() + 4)), m_uid7(uid7)
    {
        std::copy(uid7.begin(), uid7.end(), blocks.begin());
        m_atqa = 0x0044;
    }
    Bytes uid() const override { return m_uid7; }

private:
    Bytes m_uid7;
};

// Crypto1 around a MIFARE Classic tag model
class CryptoAir
{
public:
    explicit CryptoAir(std::shared_ptr<Mfc1k> tag) : m_tag(std::move(tag)) {}

    std::optional<AirFrame> exchange(const AirFrame &rx)
    {
        if (m_tag->state == Tag14A::Off || (m_on && m_tag->authSector < 0))
            reset();
        const bool shortFrame = rx.lastBits == 7 && rx.bytes.size() == 1;
        if (m_wait && !shortFrame)
            return answer(rx);
        if (m_wait)
            fail(); // REQA/WUPA instead of the answer
        Bytes plain = rx.bytes;
        if (m_on && shortFrame) { // plain frame in a session
            reset();
            m_tag->toIdle();
            return std::nullopt;
        }
        if (m_on) {
            if (!decrypt(rx, plain))
                return drop();
        } else if (!plainParity(rx)) {
            parityErrors++;
            return std::nullopt; // the tag ignores the frame
        }
        const auto body = stripCrc(plain);
        if (m_tag->state == Tag14A::Active && !rx.lastBits && body && body->size() == 2
            && ((*body)[0] == 0x60 || (*body)[0] == 0x61) && (*body)[1] < m_tag->blockCount())
            return challenge((*body)[0], (*body)[1]);
        const bool session = m_on;
        const Reply r = m_tag->handle(plain, rx.lastBits, m_on);
        if (m_on && m_tag->authSector < 0)
            m_on = false; // the tag left the session
        if (!r)
            return std::nullopt;
        return session ? encrypt(*r) : plainAir(*r); // a last NAK is encrypted
    }

    bool on() const { return m_on; }
    Bytes nextNonce = {0x01, 0x20, 0x01, 0x45};
    Bytes lastNr;            // reader nonce of the last auth
    int parityErrors = 0;    // frames with a wrong parity bit
    int nested = 0;          // auths inside a session
    bool wrongTagAnswer = false;

private:
    void reset()
    {
        m_on = false;
        m_wait = false;
    }
    std::optional<AirFrame> drop()
    {
        parityErrors++;
        reset();
        m_tag->toIdle();
        return std::nullopt;
    }
    static bool plainParity(const AirFrame &f)
    {
        const size_t full = f.lastBits ? f.bytes.size() - 1 : f.bytes.size();
        if (f.parity.size() != full)
            return false;
        for (size_t i = 0; i < full; i++) {
            if (f.parity[i] != oddParity(f.bytes[i]))
                return false;
        }
        return true;
    }
    bool decrypt(const AirFrame &f, Bytes &plain)
    {
        const size_t full = f.lastBits ? f.bytes.size() - 1 : f.bytes.size();
        if (f.parity.size() != full)
            return false;
        for (size_t i = 0; i < full; i++) {
            plain[i] = f.bytes[i] ^ m_c.byte(0, false);
            if (f.parity[i] != (oddParity(plain[i]) ^ m_c.peek()))
                return false;
        }
        if (f.lastBits) {
            uint8_t v = 0;
            for (int i = 0; i < f.lastBits; i++)
                v |= uint8_t((((f.bytes[full] >> i) & 1) ^ m_c.bit(0, false)) << i);
            plain[full] = v;
        }
        return true;
    }
    AirFrame encrypt(const Frame &f)
    {
        AirFrame a{f.bytes, {}, f.lastBits};
        const size_t full = f.lastBits ? f.bytes.size() - 1 : f.bytes.size();
        for (size_t i = 0; i < full; i++) {
            a.bytes[i] = f.bytes[i] ^ m_c.byte(0, false);
            a.parity.push_back(oddParity(f.bytes[i]) ^ m_c.peek());
        }
        if (f.lastBits) {
            uint8_t v = 0;
            for (int i = 0; i < f.lastBits; i++)
                v |= uint8_t((((f.bytes[full] >> i) & 1) ^ m_c.bit(0, false)) << i);
            a.bytes[full] = v;
        }
        return a;
    }
    const uint8_t *key() const
    {
        return m_tag->trailer(Mfc1k::sectorOf(m_block)) + (m_cmd == 0x61 ? 10 : 0);
    }
    std::optional<AirFrame> challenge(uint8_t cmd, uint8_t block)
    {
        m_cmd = cmd;
        m_block = block;
        m_nt = nextNonce;
        nextNonce = prngSuc(nextNonce, 37);
        m_wait = true;
        const Bytes all = m_tag->uid(); // the cipher takes the last four
        const Bytes u(all.end() - 4, all.end());
        const bool inSession = m_on;
        m_on = false;
        m_c.init(key());
        AirFrame a{m_nt, {}, 0};
        for (int i = 0; i < 4; i++) {
            const uint8_t ks = m_c.byte(u[i] ^ m_nt[i], false);
            if (inSession)
                a.bytes[i] ^= ks;
            a.parity.push_back(inSession ? oddParity(m_nt[i]) ^ m_c.peek() : oddParity(m_nt[i]));
        }
        if (inSession)
            nested++;
        return a;
    }
    void fail()
    {
        m_wait = false;
        m_on = false;
        Bytes d = {m_cmd, m_block};
        for (int i = 0; i < 6; i++)
            d.push_back(uint8_t(~key()[i]));
        const Bytes u = m_tag->uid();
        d.insert(d.end(), u.end() - 4, u.end());
        m_tag->auth(d); // counts the failure, tag to idle
    }
    std::optional<AirFrame> answer(const AirFrame &rx)
    {
        m_wait = false;
        if (rx.bytes.size() != 8 || rx.lastBits || rx.parity.size() != 8) {
            fail();
            return std::nullopt;
        }
        Bytes nr(4), ar(4);
        bool parityOk = true;
        for (int i = 0; i < 4; i++) {
            nr[i] = rx.bytes[i] ^ m_c.byte(rx.bytes[i], true);
            parityOk = parityOk && rx.parity[i] == (oddParity(nr[i]) ^ m_c.peek());
        }
        for (int i = 0; i < 4; i++) {
            ar[i] = rx.bytes[4 + i] ^ m_c.byte(0, false);
            parityOk = parityOk && rx.parity[4 + i] == (oddParity(ar[i]) ^ m_c.peek());
        }
        lastNr = nr;
        if (!parityOk && ar == prngSuc(m_nt, 64))
            parityErrors++; // right key, wrong parity
        if (!parityOk || ar != prngSuc(m_nt, 64)) {
            fail();
            return std::nullopt;
        }
        Bytes d = {m_cmd, m_block};
        d.insert(d.end(), key(), key() + 6);
        const Bytes u = m_tag->uid();
        d.insert(d.end(), u.end() - 4, u.end());
        if (!m_tag->auth(d))
            return std::nullopt;
        m_on = true;
        Bytes at = prngSuc(m_nt, 96);
        if (wrongTagAnswer)
            at[2] ^= 0x10;
        return encrypt(Frame{at, 0});
    }

    std::shared_ptr<Mfc1k> m_tag;
    TagCrypto1 m_c;
    bool m_on = false, m_wait = false;
    uint8_t m_cmd = 0, m_block = 0;
    Bytes m_nt;
};

} // namespace fake

#endif

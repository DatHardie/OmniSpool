// ISO/IEC 15693 tags on the air.
// ST25DVxxKC: ST DS13519 Rev. 9, 7.6
// ICODE SLIX2: NXP SL2S2602 Rev. 4.1, 9.5;
// passwords and pages: Rev. 4.2, 9.5.3
#ifndef FAKENFCV_H
#define FAKENFCV_H

#include <OsrI15.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <vector>

namespace fake {

using Bytes = std::vector<uint8_t>;

inline Bytes withCrc15(Bytes b)
{
    uint8_t c[2];
    osrCrc15(b.data(), b.size(), c);
    b.push_back(c[0]);
    b.push_back(c[1]);
    return b;
}

// Body without CRC, empty if invalid
inline std::optional<Bytes> stripCrc15(const Bytes &f)
{
    if (f.size() < 3)
        return std::nullopt;
    Bytes body(f.begin(), f.end() - 2);
    return withCrc15(body) == f ? std::optional<Bytes>(body) : std::nullopt;
}

class TagV
{
public:
    enum State { Off, Ready, Quiet, Selected };
    enum class Kind { Slix2, St };

    // printed: E0 first
    TagV(const Bytes &printed, Kind k, int blockCount, int bytes = 4)
        : uid(printed.rbegin(), printed.rend())
        , kind(k)
        , blockSize(bytes)
        , blocks(size_t(blockCount), Bytes(size_t(bytes), 0))
        , icRef(k == Kind::Slix2 ? 0x01 : blockCount > 128 ? 0x51 : 0x50)
    {
    }

    void powerOn() { state = Ready; }
    void powerOff()
    {
        state = Off;
        authed.clear();
        mute = false;
        random = uint16_t(~random); // forgotten (measured)
    }

    // Request and answer with CRC
    std::optional<Bytes> handle(const Bytes &frame)
    {
        if (state == Off || gone || mute)
            return std::nullopt;
        const auto body = stripCrc15(frame);
        if (!body || body->size() < 2)
            return std::nullopt;
        if ((*body)[1] == deafTo)
            return std::nullopt;
        const int now = requests++;
        if (now == removeAt && !removeAfterAction) {
            gone = true;
            return std::nullopt;
        }
        if (now == dropAt)
            return std::nullopt;
        auto reply = answer(*body);
        if (now == garbleAt && reply) {
            Bytes noisy = withCrc15(*reply);
            noisy.back() ^= 0x10;
            return noisy;
        }
        if (now == removeAt) {
            gone = true;
            return std::nullopt;
        }
        if (!reply)
            return std::nullopt;
        if (garbled)
            return garbled;
        // Low data rate, two subcarriers: not receivable
        if (((*body)[0] & 0x03) != 0x02) {
            unreadable++;
            return std::nullopt;
        }
        return withCrc15(*reply);
    }

    Bytes uid; // LSB first
    Kind kind;
    int blockSize;
    std::vector<Bytes> blocks;
    uint8_t icRef;
    uint8_t dsfid = 0x00;
    uint8_t afi = 0x00;
    std::set<int> locked;         // LOCK BLOCK or locked area
    std::set<int> writeProtected; // by password, not in the lock status
    std::set<int> readProtected;  // by password
    bool hasSystemInfo = true;
    bool hasReadMultiple = true;
    bool hasOption = true;
    bool silentErrors = false; // no answer instead of an error
    bool badWrites = false;    // acknowledges without storing
    std::optional<Bytes> garbled; // every answer, as it is on the air
    State state = Off;
    // Tag taken away at this request (0-based)
    int removeAt = -1;
    bool removeAfterAction = false;
    int dropAt = -1;   // does not hear this request
    int deafTo = -1;   // nor any with this code
    int garbleAt = -1; // noise in the answer to this one
    bool gone = false;
    int requests = 0;
    int writes = 0; // write commands received
    int others = 0; // lock, AFI, DSFID, custom commands except ABh, BDh
    int unreadable = 0;
    int slowMs = 0; // write time
    int lastMs = 0; // time before the last answer
    // ICODE SLIX2 passwords by identifier, factory values (9.2.3)
    std::map<uint8_t, Bytes> passwords{{0x01, {0, 0, 0, 0}}, {0x02, {0, 0, 0, 0}},
                                       {0x04, {15, 15, 15, 15}}, {0x08, {15, 15, 15, 15}},
                                       {0x10, {0, 0, 0, 0}}};
    std::set<uint8_t> authed; // SET PASSWORD done
    bool mute = false;        // wrong password: silent until power off
    bool wrongSilent = false; // the error for it is lost
    uint16_t random = 0x5A3C;
    int pointer = 0;          // PROTECT PAGE
    uint8_t conditions = 0;
    bool pageLocked = false;
    bool protectIgnored = false; // acknowledges PROTECT PAGE only
    Bytes signature;             // READ SIGNATURE; empty: not supported
    bool noNxpInfo = false;      // GET NXP SYSTEM INFORMATION fails
    int signatureLost = 0;       // READ SIGNATURE answers lost
    int lockRefused = -1;        // LOCK BLOCK of this block fails
    bool afiLocked = false;
    bool dsfidLocked = false;
    bool easLocked = false;
    bool eas = true;
    int passwordWrites = 0;
    // Block protected by the page conditions
    bool pageProtected(int n, bool write) const
    {
        const uint8_t bits = (n < pointer ? conditions : conditions >> 4) & 0x03; // Table 30
        if (kind != Kind::Slix2 || !bits || (!write && !(bits & 0x01)))
            return false;
        const bool read = (bits & 0x01) && !authed.count(0x01);
        return read || (write && (bits & 0x02) && !authed.count(0x02));
    }

private:
    using Reply = std::optional<Bytes>;

    Reply error(uint8_t st) const
    {
        if (silentErrors)
            return std::nullopt;
        return Bytes{0x01, kind == Kind::Slix2 ? uint8_t(0x0F) : st};
    }

    Reply answer(const Bytes &b)
    {
        lastMs = 0;
        const uint8_t flags = b[0], code = b[1];
        if (flags & 0x08) // protocol extension
            return std::nullopt;
        if (flags & 0x04)
            return inventory(b);
        // Custom commands: manufacturer code before the UID
        size_t at = code >= 0xA0 ? 3 : 2;
        const bool addressed = flags & 0x20;
        if (addressed) {
            if (b.size() < at + 8 || !std::equal(uid.begin(), uid.end(), b.begin() + long(at)))
                return std::nullopt;
            at += 8;
        } else if (flags & 0x10 ? state != Selected : state == Quiet) {
            return std::nullopt;
        }
        Bytes p(b.begin() + long(std::min(at, b.size())), b.end());
        const bool option = flags & 0x40;
        if (code == 0x02) {
            state = Quiet;
            return std::nullopt;
        }
        if (option && !hasOption)
            return error(0x03);
        if (code >= 0xA0)
            return custom(code, b[2], p);
        switch (code) {
        case 0x20:
            return p.size() == 1 ? read(p[0], 1, option) : error(0x0F);
        case 0x30:
            return p.size() == 2 && kind == Kind::St ? read(p[0] | p[1] << 8, 1, option) : error(0x01);
        case 0x23:
            return p.size() == 2 && hasReadMultiple ? read(p[0], p[1] + 1, option) : error(0x01);
        case 0x33:
            return p.size() == 4 && kind == Kind::St && hasReadMultiple
                       ? read(p[0] | p[1] << 8, (p[2] | p[3] << 8) + 1, option)
                       : error(0x01);
        case 0x21:
            writes++;
            return write(p, option);
        case 0x25:
            state = Selected;
            return Bytes{0x00};
        case 0x26:
            state = Ready;
            return Bytes{0x00};
        case 0x2B:
            return hasSystemInfo ? systemInfo() : error(0x01);
        case 0x3B:
            return p.size() == 1 && kind == Kind::St ? extendedInfo(p[0]) : error(0x01);
        case 0x22:
            others++;
            if (p.size() != 1 || p[0] >= blocks.size())
                return error(0x10);
            if (locked.count(p[0]))
                return error(0x11);
            if (pageProtected(p[0], true) || p[0] == lockRefused)
                return error(0x12);
            locked.insert(p[0]);
            return Bytes{0x00};
        case 0x27:
        case 0x29:
            others++;
            if (p.size() != 1 || (code == 0x27 ? afiLocked : dsfidLocked))
                return error(0x12);
            (code == 0x27 ? afi : dsfid) = p[0];
            return Bytes{0x00};
        case 0x28:
        case 0x2A: {
            others++;
            bool &lock = code == 0x28 ? afiLocked : dsfidLocked;
            if (lock)
                return error(0x11);
            lock = true;
            return Bytes{0x00};
        }
        case 0x2C: {
            if (p.size() != 2 || p[0] >= blocks.size())
                return error(0x10);
            Bytes out{0x00};
            for (int i = p[0]; i <= p[0] + p[1]; i++)
                out.push_back(locked.count(i) ? 1 : 0);
            return out;
        }
        default:
            others++;
            return error(0x01);
        }
    }

    Reply inventory(const Bytes &b)
    {
        // One slot only, no AFI
        if (b[1] != 0x01 || (b[0] & 0x30) != 0x20 || b.size() < 3 || state == Quiet)
            return std::nullopt;
        const int bits = b[2];
        if (bits > 64 || b.size() != size_t(3 + (bits + 7) / 8))
            return std::nullopt;
        for (int i = 0; i < bits; i++)
            if (((b[size_t(3 + i / 8)] ^ uid[size_t(i / 8)]) >> (i % 8)) & 1)
                return std::nullopt;
        Bytes out{0x00, dsfid};
        out.insert(out.end(), uid.begin(), uid.end());
        return out;
    }

    // NXP commands, SL2S2602 9.5.3
    Reply custom(uint8_t code, uint8_t maker, const Bytes &p)
    {
        if (code != 0xAB && code != 0xBD)
            others++;
        if (kind != Kind::Slix2 || maker != 0x04)
            return error(0x01);
        const auto key = [&p] { return Bytes(p.begin() + 1, p.end()); };
        switch (code) {
        case 0xB2: // GET RANDOM NUMBER
            random = uint16_t(random * 75 + 74);
            return Bytes{0x00, uint8_t(random), uint8_t(random >> 8)};
        case 0xB3: { // SET PASSWORD: XOR with the number twice
            if (p.size() != 5 || !passwords.count(p[0]))
                return error(0x0F);
            Bytes plain = key();
            for (size_t i = 0; i < 4; i++)
                plain[i] ^= uint8_t(random >> (8 * (i % 2)));
            if (plain != passwords[p[0]]) {
                mute = true; // measured: after the error
                return wrongSilent ? std::nullopt : error(0x0F);
            }
            authed.insert(p[0]);
            return Bytes{0x00};
        }
        case 0xB4: // WRITE PASSWORD, takes effect at once
            if (p.size() != 5 || !passwords.count(p[0]) || !authed.count(p[0]))
                return error(0x0F);
            passwords[p[0]] = key();
            authed.erase(p[0]);
            passwordWrites++;
            return Bytes{0x00};
        case 0xB6: // PROTECT PAGE
            if (p.size() != 2 || pageLocked || p[0] > 0x4E || !authed.count(0x01) || !authed.count(0x02))
                return error(0x0F);
            if (protectIgnored)
                return Bytes{0x00};
            pointer = p[0];
            conditions = p[1];
            return Bytes{0x00};
        case 0xBD: // READ SIGNATURE, 9.5.3.20
            if (signature.empty())
                return error(0x01);
            if (signatureLost > 0) { // transmission error: silent (9.6.1)
                signatureLost--;
                return std::nullopt;
            }
            {
                Bytes out{0x00};
                out.insert(out.end(), signature.begin(), signature.end());
                return out;
            }
        case 0xAB: { // GET NXP SYSTEM INFORMATION, Table 71
            if (noNxpInfo)
                return error(0x0F);
            const uint8_t locks = uint8_t(afiLocked | easLocked << 1 | dsfidLocked << 2 | pageLocked << 3);
            // Feature flag bit 9: ORIGINALITY SIG (Table 74)
            const uint8_t sig = signature.empty() ? 0x00 : 0x01;
            return Bytes{0x00, uint8_t(pointer), conditions, locks, 0x01, uint8_t(0x30 | sig), 0x00, 0x00};
        }
        case 0xA2:
        case 0xA3: // SET and RESET EAS
            if (easLocked)
                return error(0x0F);
            eas = code == 0xA2;
            return Bytes{0x00};
        case 0xA4:
            easLocked = true;
            return Bytes{0x00};
        default:
            return error(0x01);
        }
    }

    Reply read(int first, int count, bool option)
    {
        if (first >= int(blocks.size()))
            return error(0x10);
        Bytes out{0x00};
        // Fewer blocks at the end of the memory
        for (int i = first; i < first + count && i < int(blocks.size()); i++) {
            if (readProtected.count(i) || pageProtected(i, false)) {
                if (kind == Kind::Slix2 || i == first)
                    return error(0x15);
                break;
            }
            if (option)
                out.push_back(locked.count(i) ? 1 : 0);
            out.insert(out.end(), blocks[size_t(i)].begin(), blocks[size_t(i)].end());
        }
        return out;
    }

    Reply write(const Bytes &p, bool option)
    {
        lastMs = slowMs;
        if (p.size() != size_t(1 + blockSize))
            return error(0x0F);
        const int n = p[0];
        if (n >= int(blocks.size()))
            return error(0x10);
        if (locked.count(n) || writeProtected.count(n) || pageProtected(n, true))
            return error(0x12);
        if (kind == Kind::Slix2 && n == 79) { // 16-bit counter (9.5.3.21)
            if (p[1] != 1 || p[2] != 0)
                return error(0x0F);
            const int v = (blocks[79][0] | blocks[79][1] << 8) + 1;
            blocks[79] = {uint8_t(v), uint8_t(v >> 8), 0, 0};
            return Bytes{0x00};
        }
        if (!badWrites)
            blocks[size_t(n)] = Bytes(p.begin() + 1, p.end());
        if (option) // waits for an EOF of its own
            return std::nullopt;
        return Bytes{0x00};
    }

    // Memory size missing above 256 blocks (Table 161)
    Reply systemInfo() const
    {
        const bool size = blocks.size() <= 256 && (kind == Kind::Slix2 || blocks.size() <= 128);
        Bytes out{0x00, uint8_t(size ? 0x0F : 0x0B)};
        out.insert(out.end(), uid.begin(), uid.end());
        out.push_back(dsfid);
        out.push_back(afi);
        if (size) {
            out.push_back(uint8_t(blocks.size() - 1));
            out.push_back(uint8_t(blockSize - 1));
        }
        out.push_back(icRef);
        return out;
    }

    Reply extendedInfo(uint8_t want) const
    {
        want &= 0x0F;
        Bytes out{0x00, uint8_t(want | 0x10)};
        out.insert(out.end(), uid.begin(), uid.end());
        if (want & 0x01)
            out.push_back(dsfid);
        if (want & 0x02)
            out.push_back(afi);
        if (want & 0x04) {
            out.push_back(uint8_t(blocks.size() - 1));
            out.push_back(uint8_t((blocks.size() - 1) >> 8));
            out.push_back(uint8_t(blockSize - 1));
        }
        if (want & 0x08)
            out.push_back(icRef);
        return out;
    }
};

inline std::shared_ptr<TagV> slix2(const Bytes &printed = {0xE0, 0x04, 0x01, 0x08, 0x66, 0x2F, 0x6F, 0xBC})
{
    return std::make_shared<TagV>(printed, TagV::Kind::Slix2, 80);
}

// Genuine SLIX2: Proxmark3 tools/recover_pk.py @4f771a39
inline std::shared_ptr<TagV> slix2Genuine()
{
    auto tag = slix2({0xE0, 0x04, 0x01, 0x08, 0x6F, 0xC2, 0x62, 0x1F});
    tag->signature = {0x9F, 0x47, 0xBF, 0x33, 0xD9, 0xED, 0x62, 0xA6, 0x2A, 0xFE, 0xF5, 0x68, 0x5B, 0xC4, 0x00, 0x6C,
                      0xFB, 0x29, 0x0C, 0x34, 0x4E, 0xAD, 0x5C, 0x5B, 0x49, 0xBF, 0x97, 0x68, 0x04, 0xA9, 0xEE, 0x62};
    return tag;
}

inline std::shared_ptr<TagV> st25dv(int blockCount = 128,
                                    const Bytes &printed = {0xE0, 0x02, 0x50, 0x12, 0x34, 0x56, 0x78, 0x9A})
{
    return std::make_shared<TagV>(printed, TagV::Kind::St, blockCount);
}

// Answers of several tags at once: garbled
struct AirV
{
    std::vector<std::shared_ptr<TagV>> tags;
    bool firstDrowns = false; // the others are too weak

    // replies: 0 none, 1 clean, 2 garbled
    std::optional<Bytes> send(const Bytes &frame, int *replies, int *waitMs = nullptr)
    {
        std::optional<Bytes> first;
        *replies = 0;
        for (auto &t : tags) {
            const auto r = t->handle(frame);
            if (!r)
                continue;
            if (waitMs)
                *waitMs = t->lastMs;
            if (!first) {
                first = r;
                *replies = 1;
            } else if (*first != *r && !firstDrowns) {
                *replies = 2;
                for (size_t i = 0; i < std::min(first->size(), r->size()); i++)
                    (*first)[i] |= (*r)[i];
            }
        }
        return first;
    }
    void power(bool on)
    {
        for (auto &t : tags)
            on ? t->powerOn() : t->powerOff();
    }
};

// Reader chip without flaws, ISO 15693 only
class ReaderV : public OsrReader
{
public:
    AirV air;
    int frames = 0;
    int garbleNext = 0; // this many answers get garbled
    bool noise = false; // every answer is garbled
    Bytes answerAlways; // instead of the tags

    bool begin() override { return true; }
    uint8_t version() override { return 0; }
    uint8_t raw() const override { return 0; }
    void field(bool on) override { air.power(on); }
    bool fieldIsOn() override { return true; }
    bool wakeup(OsrTag &) override { return false; }
    void halt() override {}
    OsrStatus transceive(const uint8_t *, uint8_t, uint8_t, bool, uint8_t *, uint8_t *rxLen, uint8_t *,
                         uint16_t) override
    {
        *rxLen = 0;
        return OSR_TIMEOUT;
    }
    bool mfcAuth(uint8_t, const uint8_t *, bool, const OsrTag &) override { return false; }
    void mfcStop() override {}

    bool i15() const override { return true; }
    bool i15Field() override
    {
        air.power(true);
        return true;
    }
    OsrStatus i15Frame(const uint8_t *tx, uint8_t txLen, uint8_t *rx, uint8_t *rxLen, uint16_t) override
    {
        const uint8_t max = *rxLen;
        *rxLen = 0;
        frames++;
        int n = 0;
        const auto r = air.send(withCrc15(Bytes(tx, tx + txLen)), &n);
        if (noise)
            return OSR_ERROR;
        if (!answerAlways.empty()) {
            std::copy(answerAlways.begin(), answerAlways.end(), rx);
            *rxLen = uint8_t(answerAlways.size());
            return OSR_OK;
        }
        if (!r)
            return OSR_TIMEOUT;
        if (n > 1 || r->size() > max)
            return OSR_ERROR;
        if (garbleNext > 0) {
            garbleNext--;
            return OSR_ERROR;
        }
        std::copy(r->begin(), r->end() - 2, rx);
        *rxLen = uint8_t(r->size() - 2);
        return OSR_OK;
    }
};

} // namespace fake

#endif // FAKENFCV_H

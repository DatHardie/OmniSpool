// A badly placed tag: garbled frames, fixed seed
#ifndef NOISE_H
#define NOISE_H

#include "fakenfcv.h"
#include "fakerc522.h"

#include <cmath>
#include <functional>
#include <random>

namespace fake {

// Percent of the exchanges that fail
// Half at the tag, half at the reader
class Noise
{
public:
    void start(int percent, uint32_t seed)
    {
        m_each = int(1000000 * (1 - std::sqrt(1 - percent / 100.0)));
        m_random.seed(seed);
    }
    void stop() { m_each = 0; }
    int below(int n) { return int(m_random() % uint32_t(n)); }
    bool hits() { return m_each && below(1000000) < m_each; }

    // Wrong bit, answer cut, or one byte more
    // Only CRC_A shows a wrong bit, not parity
    Reply garble(Frame f, bool hasCrc)
    {
        if (f.lastBits) { // ACK, NAK
            if (below(2))
                return std::nullopt;
            f.bytes[0] ^= uint8_t(1 << below(4));
            return f;
        }
        const int kind = below(hasCrc ? 3 : 2);
        if (kind == 2)
            f.bytes[size_t(below(int(f.bytes.size())))] ^= uint8_t(1 << below(8));
        else if (kind == 1)
            f.bytes.push_back(uint8_t(below(256)));
        else
            f.bytes.resize(size_t(below(int(f.bytes.size()))));
        return f.bytes.empty() ? Reply() : f;
    }

private:
    int m_each = 0; // per million and direction
    std::mt19937 m_random;
};

template<class Tag>
class NoisyTag : public Tag
{
public:
    template<class... Args>
    explicit NoisyTag(Noise *noise, Args &&...args) : Tag(std::forward<Args>(args)...), m_noise(noise) {}

    Reply handle(const Bytes &frame, uint8_t txBits, bool readerCrypto) override
    {
        if (this->state == Tag14A::Off || away)
            return std::nullopt;
        if (awayAt >= 0 && frames == awayAt) {
            away = true;
            if (onAway)
                onAway();
            return std::nullopt;
        }
        if (leaves && leaves(frame)) {
            away = true;
            if (onAway)
                onAway();
            return std::nullopt;
        }
        frames++;
        if (onFrame)
            onFrame();
        if (deafToHalt && frame.size() == 4 && frame[0] == 0x50)
            return std::nullopt; // stays active
        if (this->state == Tag14A::Active && !frame.empty())
            heard.push_back(frame[0]);
        if (m_noise->hits()) {
            // NTAG21x 8.4, Table 23: NAK 1h, then IDLE
            const bool answers = this->state == Tag14A::Active;
            if (this->state != Tag14A::Halt)
                this->toIdle();
            return answers && m_noise->below(2) ? Reply(nak(0x01)) : std::nullopt;
        }
        const bool selecting = this->state != Tag14A::Active && !(frame.size() > 1 && frame[1] == 0x70);
        const Reply r = Tag::handle(frame, txBits, readerCrypto);
        if (r && loses && loses(frame))
            return std::nullopt;
        // Silence sounds like an ACK at times
        if (!r && m_noise->hits() && !m_noise->below(4))
            return nak(0x0A);
        return r && m_noise->hits() ? m_noise->garble(*r, !selecting) : r;
    }
    // Two exchanges, as MFAuthent does them
    bool auth(const Bytes &data) override
    {
        if (away)
            return false;
        if (this->state == Tag14A::Active)
            heard.push_back(data[0]);
        for (int i = 0; i < 4; i++) {
            if (m_noise->hits()) {
                this->toIdle();
                return false;
            }
        }
        return Tag::auth(data);
    }

    // keepsPower: the field did not go off
    void powerOff() override
    {
        if (!keepsPower || this->state != Tag14A::Active)
            Tag::powerOff();
    }
    void powerOn() override
    {
        if (!keepsPower || this->state != Tag14A::Active)
            Tag::powerOn();
    }

    int awayAt = -1; // lifted at this frame
    std::function<bool(const Bytes &)> leaves, loses; // lifted at it; its answer gets lost
    int frames = 0;
    bool away = false;
    std::function<void()> onAway, onFrame;
    bool deafToHalt = false, keepsPower = false;
    Bytes heard; // first bytes while selected, and logins

private:
    Noise *m_noise;
};

class NoisyTagV : public TagV
{
public:
    template<class... Args>
    explicit NoisyTagV(Noise *noise, Args &&...args) : TagV(std::forward<Args>(args)...), m_noise(noise) {}

    std::optional<Bytes> handle(const Bytes &frame) override
    {
        if (m_noise->hits())
            return std::nullopt;
        const auto r = TagV::handle(frame);
        if (!r || !m_noise->hits())
            return r;
        const auto garbled = m_noise->garble(Frame{*r, 0}, true);
        return garbled ? std::optional<Bytes>(garbled->bytes) : std::nullopt;
    }

private:
    Noise *m_noise;
};

} // namespace fake

#endif // NOISE_H

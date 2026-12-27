#include "OsdSounds.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

namespace osd {

const std::vector<Tone> &tones()
{
    // Append only: the number is stored
    static const std::vector<Tone> all = {
        //: name of a tone
        {OSC_TR("OsdUi", "Click"), {{1568, 40}}},
        //: name of a tone
        {OSC_TR("OsdUi", "Rising"), {{1047, 90}, {1568, 160}}},
        //: name of a tone
        {OSC_TR("OsdUi", "Low, twice"), {{392, 140}, {0, 70}, {392, 180}}},
        //: name of a tone
        {OSC_TR("OsdUi", "Bell"), {{1319, 320}}},
        //: name of a tone
        {OSC_TR("OsdUi", "Falling"), {{1047, 110}, {698, 200}}},
        //: name of a tone
        {OSC_TR("OsdUi", "Three tones"), {{1047, 80}, {1319, 80}, {1568, 160}}},
        //: name of a tone
        {OSC_TR("OsdUi", "Double beep"), {{2093, 60}, {0, 50}, {2093, 60}}},
    };
    return all;
}

osc::Text toneName(int number)
{
    if (number < 1 || number > static_cast<int>(tones().size()))
        //: no tone
        return OSC_TR("OsdUi", "Off");
    return tones()[static_cast<std::size_t>(number - 1)].name;
}

const std::vector<osc::Text> &runningSounds()
{
    // Append only: the number is stored
    static const std::vector<osc::Text> all = {
        //: sound while reading or writing
        OSC_TR("OsdUi", "Electric arc"),
        //: sound while reading or writing
        OSC_TR("OsdUi", "Humming"),
        //: sound while reading or writing
        OSC_TR("OsdUi", "Ticking"),
        //: sound while reading or writing
        OSC_TR("OsdUi", "Crackling"),
    };
    return all;
}

osc::Text runningName(int number)
{
    if (number < 1 || number > static_cast<int>(runningSounds().size()))
        return toneName(0);
    return runningSounds()[static_cast<std::size_t>(number - 1)];
}

bool SoundSettings::isSilent() const
{
    return volume == 0
        || (!running && std::all_of(tones.begin(), tones.end(), [](std::uint8_t tone) { return tone == 0; }));
}

std::vector<std::uint8_t> SoundSettings::save() const
{
    std::vector<std::uint8_t> bytes = {volume};
    bytes.insert(bytes.end(), tones.begin(), tones.end());
    bytes.push_back(running);
    return bytes;
}

bool SoundSettings::load(std::vector<std::uint8_t> bytes)
{
    constexpr std::size_t Running = 1 + EventCount; // its place
    if (bytes.size() == Running) // stored before v1049
        bytes.insert(bytes.begin() + 1 + Lost, SoundSettings().tones[Lost]);
    if (bytes.size() != Running + 1 || bytes[0] > MaxVolume
        || std::any_of(bytes.begin() + 1, bytes.begin() + Running, [](std::uint8_t tone) { return tone > osd::tones().size(); })
        || bytes[Running] > runningSounds().size())
        return false;
    volume = bytes[0];
    std::copy(bytes.begin() + 1, bytes.begin() + Running, tones.begin());
    running = bytes[Running];
    return true;
}

void Sounds::play(SoundSettings::Event event)
{
    if (const int tone = m_settings.tones[event]; tone && m_settings.volume)
        m_play(tone, m_settings.volume);
}

void Sounds::tick(const View &view, long long nowMs, int waitedMs)
{
    constexpr int GapMs = 200;   // shorter ones are not heard
    constexpr int StartMs = 250; // until the reader has looked for the tag
    // Silent once the tag may go or went
    const bool works = view.state == View::State::Check || view.state == View::State::Write;
    if (works && !m_works) // after a question the tag may be away
        m_fromMs = nowMs + (view.state == View::State::Write ? StartMs : 0);
    m_works = works;
    const bool sounds = works && (m_running ? waitedMs < GapMs : waitedMs == 0 && nowMs >= m_fromMs);
    const int running = sounds && m_settings.volume ? m_settings.running : 0;
    if (std::exchange(m_running, running) != running)
        m_run(running, m_settings.volume);
    const bool lost = std::exchange(m_lost, view.lost);
    const unsigned laid = std::exchange(m_laid, view.laid), shown = std::exchange(m_shown, view.shown);
    if (view.shown != shown) {
        switch (view.state) {
        case View::State::Done:
            return play(SoundSettings::Done);
        case View::State::Refused:
        case View::State::Failed:
            return play(SoundSettings::Failed);
        case View::State::Ask:
            return play(SoundSettings::Question);
        default:
            break;
        }
    }
    if (view.laid != laid)
        play(SoundSettings::Placed);
    else if (view.lost && !lost)
        play(SoundSettings::Lost);
}

namespace {

constexpr float Pi = 3.14159265f;

// 6 dB per step
float loudness(int volume)
{
    const int below = SoundSettings::MaxVolume - std::clamp(volume, 1, SoundSettings::MaxVolume);
    return 32767.0f / static_cast<float>(1 << below);
}

} // namespace

Synth::Synth(int tone, int volume)
{
    if (tone < 1 || tone > static_cast<int>(tones().size()))
        return;
    m_notes = tones()[static_cast<std::size_t>(tone - 1)].notes;
    m_peak = 0.7f * loudness(volume); // the loudest keeps 3 dB
}

std::size_t Synth::fill(std::int16_t *samples, std::size_t count)
{
    constexpr int Ramp = Rate / 200; // 5 ms, else it cracks
    std::size_t n = 0;
    while (n < count && m_note < m_notes.size()) {
        const Note &note = m_notes[m_note];
        const int length = note.ms * (Rate / 1000);
        const float fade = std::min({1.0f, static_cast<float>(m_at) / Ramp, static_cast<float>(length - 1 - m_at) / Ramp});
        const float decay = std::exp(-2.0f * static_cast<float>(m_at) / static_cast<float>(length));
        samples[n++] = note.hertz > 0
            ? static_cast<std::int16_t>(std::lround(m_peak * fade * decay * std::sin(2 * Pi * m_phase))) : std::int16_t(0);
        m_phase += note.hertz / Rate;
        m_phase -= std::floor(m_phase);
        if (++m_at < length)
            continue;
        ++m_note;
        m_at = 0;
        m_phase = 0;
    }
    return n;
}

// ---- Running sounds

namespace {

constexpr int Rate = Synth::Rate;
constexpr std::uint32_t Seed = 2463534242u; // any but 0
constexpr int FadeIn = Rate / 50; // 20 ms

struct Shape
{
    int period;  // samples
    float level; // arc and hum: equal power, ticks: equal peak
};

constexpr Shape Shapes[] = {{Rate / 100, 0.80f}, {Rate / 100, 0.126f}, {Rate / 4, 0.70f}, {Rate / 4, 1.26f}};

// Short sound with soft edges
float edge(int at, int length)
{
    return std::min({1.0f, static_cast<float>(at) / 8, static_cast<float>(length - 1 - at) / 32});
}

// Transformer: 100 Hz and its multiples
std::vector<float> hum(int period)
{
    constexpr float Parts[] = {0.5f, 1, 0.55f, 0.6f, 0.25f, 0.35f, 0.12f, 0.15f};
    std::vector<float> wave(static_cast<std::size_t>(period));
    for (std::size_t at = 0; at < wave.size(); ++at) {
        for (std::size_t i = 0; i < std::size(Parts); ++i)
            wave[at] += Parts[i] * std::sin(2 * Pi * static_cast<float>((i + 1) * at) / static_cast<float>(period));
    }
    return wave;
}

} // namespace

Running::Running(int sound, int volume) : m_sound(sound), m_random(Seed)
{
    if (sound < 1 || sound > static_cast<int>(std::size(Shapes)))
        return;
    m_period = Shapes[sound - 1].period;
    m_level = Shapes[sound - 1].level * loudness(volume);
    m_fade = sound > 2 ? FadeIn : 0; // the first tick counts, it has soft edges
    if (sound == 2)
        m_wave = hum(m_period);
}

// xorshift32, Marsaglia 2003
float Running::random()
{
    m_random ^= m_random << 13;
    m_random ^= m_random >> 17;
    m_random ^= m_random << 5;
    return static_cast<float>(m_random >> 8) / (1 << 24);
}

// Mains arc: strikes each half wave, hisses, sparks
float Running::arc()
{
    if (m_at == 0) {
        m_burst = random() < 0.08f ? 0.1f : 0.45f + 0.55f * random();
        m_start = 0.08f + 0.2f * random();
    }
    const float at = static_cast<float>(m_at) / static_cast<float>(m_period), after = at - m_start;
    const float noise = 2 * random() - 1;
    m_low += 0.35f * (noise - m_low);
    m_high += 0.12f * (m_low - m_high);
    float sum = 0;
    if (after > 0)
        sum = std::exp(-5 * after) * m_burst
            * (1.6f * (m_low - m_high) + 0.35f * std::sin(2 * Pi * 9 * at) + 0.3f * (1 - 2 * after));
    if (random() < 4.0f / Rate)
        m_spark = 0.5f + 0.5f * random();
    m_spark *= 0.985f;
    return std::tanh(1.6f * sum + 1.3f * m_spark * noise);
}

float Running::tick() const
{
    constexpr int Length = Rate / 50;
    const float at = static_cast<float>(m_at);
    return m_at < Length ? edge(m_at, Length) * std::exp(-at / 64) * std::sin(2 * Pi * 2637 * at / Rate) : 0;
}

float Running::crackle()
{
    constexpr int Length = Rate / 100;
    if (m_at == 0)
        m_random = Seed; // always the same one
    if (m_at >= Length)
        return 0;
    const float at = static_cast<float>(m_at), noise = 2 * random() - 1;
    return edge(m_at, Length) * std::exp(-at / 28) * (0.75f * noise + 0.25f * std::sin(2 * Pi * 900 * at / Rate));
}

float Running::next()
{
    switch (m_sound) {
    case 1:
        return arc();
    case 2:
        return m_wave[static_cast<std::size_t>(m_at)];
    case 3:
        return tick();
    case 4:
        return crackle();
    default:
        return 0;
    }
}

void Running::fill(std::int16_t *samples, std::size_t count, bool last)
{
    for (std::size_t i = 0; i < count; ++i) {
        float value = m_level * next() * static_cast<float>(m_fade) / FadeIn;
        if (last)
            value *= static_cast<float>(count - 1 - i) / static_cast<float>(count);
        samples[i] = static_cast<std::int16_t>(std::lround(value));
        m_fade = std::min(m_fade + 1, FadeIn);
        m_at = (m_at + 1) % m_period;
    }
}

} // namespace osd

#include "OsdSounds.h"

#include <algorithm>
#include <cmath>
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

bool SoundSettings::isSilent() const
{
    return std::all_of(tones.begin(), tones.end(), [](std::uint8_t tone) { return tone == 0; });
}

std::vector<std::uint8_t> SoundSettings::save() const
{
    std::vector<std::uint8_t> bytes = {volume};
    bytes.insert(bytes.end(), tones.begin(), tones.end());
    return bytes;
}

bool SoundSettings::load(const std::vector<std::uint8_t> &bytes)
{
    if (bytes.size() != 1 + EventCount || bytes[0] < 1 || bytes[0] > MaxVolume
        || std::any_of(bytes.begin() + 1, bytes.end(), [](std::uint8_t tone) { return tone > osd::tones().size(); }))
        return false;
    volume = bytes[0];
    std::copy(bytes.begin() + 1, bytes.end(), tones.begin());
    return true;
}

void Sounds::play(SoundSettings::Event event)
{
    if (const int tone = m_settings.tones[event])
        m_play(tone, m_settings.volume);
}

void Sounds::tick(const View &view)
{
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
}

Synth::Synth(int tone, int volume)
{
    if (tone < 1 || tone > static_cast<int>(tones().size()))
        return;
    m_notes = tones()[static_cast<std::size_t>(tone - 1)].notes;
    // 6 dB per step, the loudest keeps 3 dB
    const int below = SoundSettings::MaxVolume - std::clamp(volume, 1, SoundSettings::MaxVolume);
    m_peak = 32767 * 0.7f / static_cast<float>(1 << below);
}

std::size_t Synth::fill(std::int16_t *samples, std::size_t count)
{
    constexpr float Pi = 3.14159265f;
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

} // namespace osd

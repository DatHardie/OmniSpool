#ifndef OSD_SOUNDS_H
#define OSD_SOUNDS_H

#include "OsdSession.h"

#include <OscText.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

// Tones for processes started on the device
namespace osd {

struct Note
{
    float hertz = 0; // 0: pause
    int ms = 0;
};

struct Tone
{
    osc::Text name;
    std::vector<Note> notes;
};

struct SoundSettings
{
    // Place in the stored settings
    enum Event { Placed, Done, Failed, Question, EventCount };
    static constexpr int MaxVolume = 5;

    std::array<std::uint8_t, EventCount> tones = {1, 2, 3, 4}; // 0: off
    std::uint8_t volume = 3;                                   // 1 to MaxVolume

    bool isSilent() const;
    // Stored form; false: not valid, unchanged
    std::vector<std::uint8_t> save() const;
    bool load(const std::vector<std::uint8_t> &bytes);
};

// Number 1 is the first one
const std::vector<Tone> &tones();
osc::Text toneName(int number); // 0: off

// Watches the session and picks the tone
class Sounds
{
public:
    using Play = std::function<void(int tone, int volume)>;

    explicit Sounds(Play play) : m_play(std::move(play)) {}
    void set(const SoundSettings &settings) { m_settings = settings; }
    void tick(const View &view);

private:
    void play(SoundSettings::Event event);

    Play m_play;
    SoundSettings m_settings;
    unsigned m_laid = 0, m_shown = 0;
};

// Samples of one tone, 16 bit, one channel
class Synth
{
public:
    static constexpr int Rate = 16000; // samples per second

    Synth(int tone, int volume);
    // Fewer than count: finished
    std::size_t fill(std::int16_t *samples, std::size_t count);

private:
    std::vector<Note> m_notes;
    float m_peak = 0;
    std::size_t m_note = 0;
    int m_at = 0;       // sample of the note
    float m_phase = 0;  // 0 to 1
};

} // namespace osd

#endif // OSD_SOUNDS_H

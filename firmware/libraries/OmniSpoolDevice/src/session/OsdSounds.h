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
    std::uint8_t running = 1;                                  // while it reads or writes, 0: off
    std::uint8_t volume = 3;                                   // 1 to MaxVolume

    bool isSilent() const;
    // Stored form, also the one without running
    // false: not valid, unchanged
    std::vector<std::uint8_t> save() const;
    bool load(const std::vector<std::uint8_t> &bytes);
};

// Number 1 is the first one
const std::vector<Tone> &tones();
osc::Text toneName(int number); // 0: off
// Sounds without an end, number 1 is the first one
const std::vector<osc::Text> &runningSounds();
osc::Text runningName(int number); // 0: off

// Watches the session and picks the tone
class Sounds
{
public:
    using Play = std::function<void(int tone, int volume)>;
    using Run = std::function<void(int sound, int volume)>; // sound 0: stop

    Sounds(Play play, Run run) : m_play(std::move(play)), m_run(std::move(run)) {}
    void set(const SoundSettings &settings) { m_settings = settings; }
    // waitedMs: how long the reader has been looking for the tag, 0: not at all
    void tick(const View &view, long long nowMs, int waitedMs);

private:
    void play(SoundSettings::Event event);

    Play m_play;
    Run m_run;
    SoundSettings m_settings;
    int m_running = 0;
    bool m_works = false;
    long long m_fromMs = 0;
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

// Samples of a running sound
class Running
{
public:
    Running(int sound, int volume);
    // last: fades out within these samples
    void fill(std::int16_t *samples, std::size_t count, bool last = false);

private:
    float random(); // 0 to 1
    float next();
    float arc();
    float tick() const;
    float crackle();

    int m_sound;
    float m_level = 0;
    int m_at = 0;     // sample of the period
    int m_period = 1; // samples
    int m_fade = 0;   // samples faded in
    std::uint32_t m_random;
    std::vector<float> m_wave; // hum: one period
    // Arc: strength and start of this burst, filters, spark
    float m_burst = 0, m_start = 0, m_low = 0, m_high = 0, m_spark = 0;
};

} // namespace osd

#endif // OSD_SOUNDS_H

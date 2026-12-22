#ifndef OSD_AUDIO_H
#define OSD_AUDIO_H

// Speaker of the board: codec ES8311, amplifier
namespace osd::audio {

// After panel::begin; false: no codec found
bool begin();
// Returns at once; a newer tone waits for this one
void play(int tone, int volume);
// Until sound 0 or ms are over; tones interrupt it
void run(int sound, int volume, int ms = 0);
#if defined(OSD_SCRIPT)
struct State
{
    unsigned played = 0, failed = 0, stack = 0; // stack: bytes left
    int last = 0;                               // tone
    int running = 0;                            // sound
    unsigned blocks = 0, slowest = 0;           // of the running sound; us to make one
};
State state();
#endif

} // namespace osd::audio

#endif // OSD_AUDIO_H

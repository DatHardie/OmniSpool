#ifndef OSD_AUDIO_H
#define OSD_AUDIO_H

// Speaker of the board: codec ES8311, amplifier
namespace osd::audio {

// After panel::begin; false: no codec found
bool begin();
// Returns at once; a newer tone waits for this one
void play(int tone, int volume);
#if defined(OSD_SCRIPT)
struct State
{
    unsigned played = 0, failed = 0, stack = 0; // stack: bytes left
    int last = 0;                               // tone
};
State state();
#endif

} // namespace osd::audio

#endif // OSD_AUDIO_H

#ifndef OPENCLAW_AUX_MIDI_PLAYER_H
#define OPENCLAW_AUX_MIDI_PLAYER_H

#include <stddef.h>
#include <stdint.h>

namespace AuxMidiPlayer {
    bool Init(int sampleRate);
    void Shutdown();
    bool IsInitialized();

    void Play(const char* midiData, size_t midiSize, bool looping);
    void Pause();
    void Resume();
    void Stop();
    void SetVolume(int volume0To128);
}

#endif

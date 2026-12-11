#include "aux_midi_player.h"
#include "bootlog.h"
#include "aux_midi/system.h"
#include "aux_midi/midisynth.h"
#include "aux_midi/midisequencer.h"

#include <SDL2/SDL.h>
#include <SDL2/SDL_mixer.h>
#include <cstring>
#include <memory>
#include <vector>
#include <chrono>

namespace {

class SynthOutput : public midisequencer::output {
public:
    explicit SynthOutput(midisynth::synthesizer* synth) : m_Synth(synth) {}

    void midi_message(int /*port*/, uint_least32_t message) override {
        if (m_Synth) {
            m_Synth->midi_event(message);
        }
    }
    void sysex_message(int /*port*/, const void* data, std::size_t size) override {
        if (m_Synth) {
            m_Synth->sysex_message(data, size);
        }
    }
    void meta_event(int /*type*/, const void* /*data*/, std::size_t /*size*/) override {
    }
    void reset() override {
        if (m_Synth) {
            m_Synth->reset();
        }
    }
private:
    midisynth::synthesizer* m_Synth;
};

struct MemReader {
    const uint8_t* data;
    size_t size;
    size_t pos;
};

static int mem_fgetc(void* fp) {
    MemReader* r = static_cast<MemReader*>(fp);
    if (!r || r->pos >= r->size) {
        return EOF;
    }
    return static_cast<int>(r->data[r->pos++]);
}

struct AuxMidiState {
    SDL_mutex* mutex = nullptr;
    std::unique_ptr<midisynth::fm_note_factory> note_factory;
    std::unique_ptr<midisynth::synthesizer> synth;
    std::unique_ptr<SynthOutput> synth_out;
    std::unique_ptr<midisequencer::sequencer> seq;

    int sampleRate = 22050;
    int volume = 96; // 0..128
    bool initialized = false;
    bool playing = false;
    bool paused = false;
    bool looping = true;
    int64_t playTimeUs = 0;
    std::vector<int16_t> scratch;
};

static AuxMidiState g_State;

static void LoadGmPrograms(midisynth::fm_note_factory* note_factory) {
    midisynth::DRUMPARAMETER p;
    std::memset(&p, 0, sizeof(p));
    #include "aux_midi/midiprogram.h"
}

static void SDLCALL MixMusicCallback(void* /*udata*/, Uint8* stream, int len) {
    if (!stream || len <= 0) {
        return;
    }
    std::memset(stream, 0, static_cast<size_t>(len));

    if (!g_State.initialized || !g_State.mutex) {
        return;
    }

    SDL_LockMutex(g_State.mutex);
    if (!g_State.playing || g_State.paused || !g_State.synth || !g_State.seq) {
        SDL_UnlockMutex(g_State.mutex);
        return;
    }

    const int totalFrames = len / 4; // 16-bit stereo = 4 bytes per frame
    if (totalFrames <= 0) {
        SDL_UnlockMutex(g_State.mutex);
        return;
    }

    // Use 512-frame sub-slices (~23.2 ms @ 22.05 kHz, 2 slices per 1024-frame callback):
    // minimizes HZ=250 jiffy overshoot while triggering SCHED_IDLE yield at >= 4 voices!
    const int kSliceFrames = 512;
    if (static_cast<int>(g_State.scratch.size()) < kSliceFrames * 2) {
        g_State.scratch.resize(kSliceFrames * 2);
    }

    int16_t* dst = reinterpret_cast<int16_t*>(stream);
    const int vol = g_State.volume;
    const float rate = static_cast<float>(g_State.sampleRate);
    int framesDone = 0;

    while (framesDone < totalFrames) {
        int chunk = totalFrames - framesDone;
        if (chunk > kSliceFrames) {
            chunk = kSliceFrames;
        }

        const int64_t deltaUs = (static_cast<int64_t>(chunk) * 1000000LL) / g_State.sampleRate;
        g_State.playTimeUs += deltaUs;
        g_State.seq->play(std::chrono::microseconds(g_State.playTimeUs), g_State.synth_out.get());

        if (g_State.seq->is_at_end()) {
            if (g_State.looping && g_State.seq->get_total_time().count() > 0) {
                auto loopIt = g_State.seq->rewind_to_loop();
                g_State.synth->all_note_off();
                g_State.playTimeUs = g_State.seq->is_at_end() ? 0 : loopIt->time.count();
                // Skip leading silence on loop restart if song starts at 0
                if (g_State.playTimeUs == 0) {
                    g_State.playTimeUs = g_State.seq->get_start_skipping_silence().count();
                }
                g_State.seq->play(std::chrono::microseconds(g_State.playTimeUs), g_State.synth_out.get());
            } else {
                g_State.playing = false;
            }
        }

        int16_t* outPtr = g_State.scratch.data();
        g_State.synth->synthesize(reinterpret_cast<int_least16_t*>(outPtr),
                                  static_cast<std::size_t>(chunk), rate);

        int16_t* d = dst + framesDone * 2;
        if (vol >= 128) {
            std::memcpy(d, outPtr, static_cast<size_t>(chunk) * 4);
        } else if (vol > 0) {
            const int samples = chunk * 2;
            for (int i = 0; i < samples; ++i) {
                d[i] = static_cast<int16_t>((static_cast<int32_t>(outPtr[i]) * vol) >> 7);
            }
        }
        framesDone += chunk;
    }

    SDL_UnlockMutex(g_State.mutex);
}

} // namespace

namespace AuxMidiPlayer {

bool Init(int sampleRate) {
    if (g_State.initialized) {
        return true;
    }

    midisynth::aux_audio_init();

    g_State.mutex = SDL_CreateMutex();
    if (!g_State.mutex) {
        midisynth::aux_audio_shutdown();
        return false;
    }

    g_State.sampleRate = (sampleRate > 0) ? sampleRate : 22050;
    g_State.note_factory.reset(new midisynth::fm_note_factory());
    LoadGmPrograms(g_State.note_factory.get());
    g_State.synth.reset(new midisynth::synthesizer(g_State.note_factory.get()));
    g_State.synth->set_system_mode(midisynth::system_mode_gm);
    g_State.synth_out.reset(new SynthOutput(g_State.synth.get()));
    g_State.seq.reset(new midisequencer::sequencer());
    g_State.playing = false;
    g_State.paused = false;
    g_State.looping = true;
    g_State.playTimeUs = 0;
    g_State.initialized = true;

    Mix_HookMusic(MixMusicCallback, nullptr);
    bootlog("AUX FM MIDI synth initialized @ %d Hz (Mix_HookMusic active)", g_State.sampleRate);
    return true;
}

void Shutdown() {
    if (!g_State.initialized) {
        return;
    }

    Mix_HookMusic(nullptr, nullptr);

    if (g_State.mutex) {
        SDL_LockMutex(g_State.mutex);
        g_State.playing = false;
        g_State.initialized = false;
        g_State.seq.reset();
        g_State.synth_out.reset();
        g_State.synth.reset();
        g_State.note_factory.reset();
        SDL_UnlockMutex(g_State.mutex);
        SDL_DestroyMutex(g_State.mutex);
        g_State.mutex = nullptr;
    }

    midisynth::aux_audio_shutdown();
    bootlog("AUX FM MIDI synth shut down");
}

bool IsInitialized() {
    return g_State.initialized;
}

void Play(const char* midiData, size_t midiSize, bool looping) {
    if (!g_State.initialized || !midiData || midiSize == 0) {
        return;
    }

    SDL_LockMutex(g_State.mutex);
    g_State.playing = false;
    g_State.seq->clear();
    g_State.synth->reset();
    g_State.synth->set_system_mode(midisynth::system_mode_gm);

    MemReader reader{ reinterpret_cast<const uint8_t*>(midiData), midiSize, 0 };
    if (g_State.seq->load(&reader, mem_fgetc)) {
        g_State.seq->rewind();
        g_State.playTimeUs = g_State.seq->get_start_skipping_silence().count();
        g_State.looping = looping;
        g_State.playing = true;
        bootlog("AUX MIDI playing (%u bytes, loop=%d, total=%lldms)",
                static_cast<unsigned>(midiSize), looping ? 1 : 0,
                static_cast<long long>(g_State.seq->get_total_time().count() / 1000));
    } else {
        bootlog("AUX MIDI failed to parse SMF (%u bytes)", static_cast<unsigned>(midiSize));
    }
    SDL_UnlockMutex(g_State.mutex);
}

void Pause() {
    if (!g_State.initialized) return;
    SDL_LockMutex(g_State.mutex);
    g_State.paused = true;
    SDL_UnlockMutex(g_State.mutex);
}

void Resume() {
    if (!g_State.initialized) return;
    SDL_LockMutex(g_State.mutex);
    g_State.paused = false;
    SDL_UnlockMutex(g_State.mutex);
}

void Stop() {
    if (!g_State.initialized) return;
    SDL_LockMutex(g_State.mutex);
    g_State.playing = false;
    if (g_State.synth) {
        g_State.synth->all_sound_off_immediately();
    }
    SDL_UnlockMutex(g_State.mutex);
}

void SetVolume(int volume0To128) {
    if (volume0To128 < 0) volume0To128 = 0;
    if (volume0To128 > 128) volume0To128 = 128;
    if (!g_State.initialized) {
        g_State.volume = volume0To128;
        return;
    }
    SDL_LockMutex(g_State.mutex);
    g_State.volume = volume0To128;
    SDL_UnlockMutex(g_State.mutex);
}

} // namespace AuxMidiPlayer

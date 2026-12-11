#ifndef OPENCLAW_AUX_MIDI_OUTPUT_H
#define OPENCLAW_AUX_MIDI_OUTPUT_H

#include <cstdio>
#include <string>

namespace Output {
    inline void Warning(const char* msg) {
        std::fprintf(stderr, "[AUX-MIDI WARN] %s\n", msg);
    }
    inline void Warning(const char* fmt, const std::string& arg) {
        std::fprintf(stderr, "[AUX-MIDI WARN] %s (%s)\n", fmt, arg.c_str());
    }
    inline void Debug(const char* msg) {
        (void)msg;
    }
}

#endif

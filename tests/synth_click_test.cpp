#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>
#include "engine/fxstation/groovesynth.h"
using namespace mixxx::fxstation;

static float maxJump(const std::vector<float>& x, size_t a, size_t b) {
    float m = 0.f;
    for (size_t i = std::max<size_t>(a, 1); i < b && i < x.size(); ++i) m = std::max(m, std::fabs(x[i] - x[i - 1]));
    return m;
}

int main() {
    const int presets[] = {9, 6, 1, 5, 2};
    const char* names[] = {"Organ Chords", "Warm Pad", "Sub Bass", "Supersaw Lead", "Reese Bass"};
    printf("%-15s %-22s %10s %10s %8s\n", "preset", "evento", "base", "salto", "x base");
    for (int k = 0; k < 5; ++k) {
        for (int scenario = 0; scenario < 2; ++scenario) {
            GrooveSynth s;
            s.prepare(48000.f);
            s.setPreset(0, presets[k]);
            std::vector<float> out;
            auto run = [&](int n) { for (int i = 0; i < n; ++i) { float l = 0, r = 0; s.processSample(0, &l, &r); out.push_back(l); } };
            const int chord[] = {48, 52, 55, 59, 62, 65};
            for (int n : chord) s.noteOn(0, (int8_t)n, 0.9f, 0);
            run(48000);                       // 1 s: all envelopes settled
            const size_t ev = out.size();
            if (scenario == 0) s.noteOn(0, 67, 0.4f, 0);   // 7th note: steals a voice
            else               s.noteOn(0, 48, 0.4f, 0);   // same note again
            run(4800);
            const float base = maxJump(out, ev - 4800, ev);
            const float after = maxJump(out, ev, ev + 192); // the next 4 ms
            printf("%-15s %-22s %10.4f %10.4f %7.1fx\n", names[k],
                   scenario == 0 ? "robar voz (7a nota)" : "misma nota otra vez", base, after, after / std::max(base, 1e-9f));
        }
    }
    return 0;
}

#include <cstdio>
#include <cmath>
#include <vector>
#include "engine/fxstation/fxstationdsp.h"
using mixxx::fxstation::LookaheadLimiter;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; printf("FALLO: "); printf(__VA_ARGS__); printf("\n"); } else { printf("ok:    "); printf(__VA_ARGS__); printf("\n"); } } while (0)
int main() {
    const float sr = 48000.f;
    LookaheadLimiter lim; lim.allocate(96000); lim.prepare(sr);
    const int D = lim.latency();
    // 1) below the ceiling: the same signal, delayed by D frames
    {
        lim.clear(); float maxErr = 0;
        std::vector<float> in;
        for (int i = 0; i < 20000; ++i) in.push_back(0.9f * std::sin(2 * 3.14159265f * 440.f * i / sr));
        for (int i = 0; i < (int)in.size(); ++i) { float l = in[i], r = -in[i]; lim.process(&l, &r);
            if (i >= D) maxErr = std::max(maxErr, std::fabs(l - in[i - D])); }
        CHECK(maxErr < 1e-6f, "bajo el techo: salida = entrada retrasada %d muestras (error max %.2e)", D, maxErr);
    }
    // 2) way over the ceiling: never above it
    {
        lim.clear(); float peakOut = 0, peakIn = 0;
        for (int i = 0; i < 48000; ++i) { float v = 3.f * std::sin(2 * 3.14159265f * 60.f * i / sr);
            float l = v, r = 0.5f * v; peakIn = std::max(peakIn, std::fabs(v)); lim.process(&l, &r);
            peakOut = std::max(peakOut, std::max(std::fabs(l), std::fabs(r))); }
        CHECK(peakOut <= LookaheadLimiter::kCeiling + 1e-5f, "entrada pico %.1f -> salida pico %.4f (techo %.3f)", peakIn, peakOut, LookaheadLimiter::kCeiling);
    }
    // 3) a loud hit over a steady signal: the gain comes down in a ramp, not in a step
    {
        lim.clear(); std::vector<float> in, out;
        for (int i = 0; i < 4000; ++i) { float v = i < 1000 ? 0.9f : 2.5f; float l = v, r = v; in.push_back(v); lim.process(&l, &r); out.push_back(l); }
        float peak = 0; for (float x : out) peak = std::max(peak, std::fabs(x));
        float prev = 1.f, maxStep = 0, gmin = 1.f;
        for (int i = 1000 - 5; i < 1000 + 3 * D; ++i) { float g = out[i] / in[i - D]; maxStep = std::max(maxStep, std::fabs(g - prev)); prev = g; gmin = std::min(gmin, g); }
        CHECK(peak <= LookaheadLimiter::kCeiling + 1e-5f, "golpe fuerte: pico %.4f", peak);
        CHECK(maxStep < 0.02f, "golpe fuerte: la ganancia baja en rampa (mayor paso %.4f por muestra, minimo %.3f)", maxStep, gmin);
    }
    // 4) recovery: after a loud part, quiet material comes back to full level
    {
        lim.clear(); float lastRatio = 0;
        for (int i = 0; i < 48000; ++i) { float v = i < 12000 ? 2.f : 0.5f; float l = v, r = v; lim.process(&l, &r); if (i == 47999) lastRatio = l / 0.5f; }
        CHECK(lastRatio > 0.999f, "recuperación tras 0.75 s de pasaje flojo: ganancia %.4f", lastRatio);
    }
    // 5) NaN / inf in the input: output stays finite and the limiter recovers
    {
        lim.clear(); bool finite = true; float l, r;
        for (int i = 0; i < 2000; ++i) { l = (i == 500) ? NAN : (i == 700 ? INFINITY : 0.3f); r = 0.3f; lim.process(&l, &r); finite &= std::isfinite(l) && std::isfinite(r); }
        CHECK(finite && std::fabs(l - 0.3f) < 1e-5f, "NaN/inf: salida finita y vuelve a la normalidad (%.4f)", l);
    }
    // 6) a steady bass at the ceiling does not pump: gain nearly constant
    {
        lim.clear(); float gmin = 9, gmax = 0;
        for (int i = 0; i < 96000; ++i) { float v = 1.4f * std::sin(2 * 3.14159265f * 55.f * i / sr); float l = v, r = v; lim.process(&l, &r);
            if (i > 48000 && std::fabs(v) > 1.3f) { float g = std::fabs(l / v) * 1.f; (void)g; } }
        // measure by peak of each cycle after settling
        std::vector<float> peaks; lim.clear(); float cyc = 0; int count = 0;
        for (int i = 0; i < 96000; ++i) { float v = 1.4f * std::sin(2 * 3.14159265f * 55.f * i / sr); float l = v, r = v; lim.process(&l, &r);
            cyc = std::max(cyc, std::fabs(l)); if (++count == 873) { if (i > 48000) peaks.push_back(cyc); cyc = 0; count = 0; } }
        for (float p : peaks) { gmin = std::min(gmin, p); gmax = std::max(gmax, p); }
        CHECK(gmax - gmin < 0.02f && gmax <= LookaheadLimiter::kCeiling + 1e-5f, "bajo 55 Hz sostenido: picos por ciclo entre %.4f y %.4f (sin bombeo)", gmin, gmax);
    }
    printf("\n%s\n", fails ? "HAY FALLOS" : "TODO OK");
    return fails;
}

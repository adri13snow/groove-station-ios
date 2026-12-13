#include <QCoreApplication>
#include <QStandardPaths>
#include <cmath>
#include <cstdio>
#include <vector>
#include <string>
#include "control/controlobject.h"
#include "engine/fxstation/fxstation.h"
static ControlObject* C(const QString& k, const char* g = "[GrooveStation]") { return ControlObject::getControl(ConfigKey(QString::fromLatin1(g), k)); }
int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    QCoreApplication::setOrganizationName("gs_test"); QCoreApplication::setApplicationName("gs_test");
    QStandardPaths::setTestModeEnabled(true);
    mixxx::FxStation st;
    const float sr = 48000.f; const int N = 480;
    const bool dense = argc > 1 && std::string(argv[1]) == "dense";
    if (dense) {
        for (int t = 1; t <= 8; ++t) { for (int s = 1; s <= 32; ++s) if (auto* c = C(QString("cell_%1_%2").arg(t).arg(s))) c->set(1.0); if (auto* v = C(QString("volume_%1").arg(t))) v->set(1.0); }
    } else {  // a normal groove: kick, snare, hats, a bass and a chord synth, default volumes
        for (int s = 1; s <= 32; ++s) {
            if ((s - 1) % 8 == 0) C(QString("cell_1_%1").arg(s))->set(0.95);
            if ((s - 1) % 8 == 4) C(QString("cell_2_%1").arg(s))->set(0.9);
            if (s % 2 == 1) C(QString("cell_3_%1").arg(s))->set(0.7);
            if (s % 4 == 3) C(QString("cell_4_%1").arg(s))->set(0.6);
            if ((s - 1) % 4 == 0) C(QString("cell_7_%1").arg(s))->set(0.9);
            if ((s - 1) % 16 == 0) C(QString("cell_8_%1").arg(s))->set(0.8);
        }
    }
    if (dense) C("volume")->set(1.0);
    C("play")->set(1.0);
    std::vector<float> buf(2 * N), all;
    auto run = [&](double seconds) { for (int i = 0; i < int(seconds * sr / N); ++i) { std::fill(buf.begin(), buf.end(), 0.f); st.process(buf.data(), N, sr); all.insert(all.end(), buf.begin(), buf.end()); } };
    run(4);                                           // 4 s of the dense pattern
    const size_t faderStart = all.size();
    C("volume_1")->set(0.0);                          // kick fader to zero in the middle of the music
    run(1);
    C("mute_7")->set(1.0);                            // mute a synth track
    run(1);
    C("mute_7")->set(0.0);
    C("volume_1")->set(1.0);
    run(2);
    bool finite = true; float peak = 0; double sumSq = 0;
    for (float x : all) { finite &= std::isfinite(x); peak = std::max(peak, std::fabs(x)); sumSq += double(x) * x; }
    // biggest sample-to-sample step in the second after the fader moved
    float maxStep = 0; for (size_t i = faderStart + 2; i < faderStart + 2 * 48000; i += 2) maxStep = std::max(maxStep, std::fabs(all[i] - all[i - 2]));
    printf("frames=%zu finite=%d peak=%.4f rms=%.4f maxStepAfterFader=%.4f\n", all.size() / 2, finite, peak, std::sqrt(sumSq / all.size()), maxStep);
    return finite ? 0 : 1;
}

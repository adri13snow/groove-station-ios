#include <QCoreApplication>
#include <QStandardPaths>
#include <cmath>
#include <cstdio>
#include <vector>
#include "control/controlobject.h"
#include "engine/fxstation/fxstation.h"
static ControlObject* C(const QString& k) { return ControlObject::getControl(ConfigKey("[GrooveStation]", k)); }
int main(int argc, char** argv) {
    QCoreApplication app(argc, argv); QCoreApplication::setApplicationName("gs_test2"); QStandardPaths::setTestModeEnabled(true);
    mixxx::FxStation st; const float sr = 48000.f; const int N = 48;
    for (int s = 1; s <= 32; ++s) if ((s - 1) % 4 == 0) C(QString("cell_7_%1").arg(s))->set(1.0);
    C("sample_7")->set(1.0);                       // Sub Bass: long, sustained notes
    C("play")->set(1.0);
    std::vector<float> buf(2 * N), all;
    auto run = [&](double sec) { for (int i = 0; i < int(sec * sr / N); ++i) { std::fill(buf.begin(), buf.end(), 0.f); st.process(buf.data(), N, sr); all.insert(all.end(), buf.begin(), buf.end()); } };
    run(2.0);
    float worst = 0, baseline = 0;
    for (int k = 0; k < 10; ++k) {
        run(0.011 * k + 0.31);
        const size_t at = all.size() / 2;                  // frame index of the mute
        C("mute_7")->set(1.0);
        run(0.03);
        float b = 0, m = 0;
        for (size_t i = at - 480; i < at; ++i) b = std::max(b, std::fabs(all[2 * i] - all[2 * (i - 1)]));
        for (size_t i = at; i < at + 480; ++i) m = std::max(m, std::fabs(all[2 * i] - all[2 * (i - 1)]));
        baseline = std::max(baseline, b); worst = std::max(worst, m);
        C("mute_7")->set(0.0); run(0.4);
    }
    printf("silenciar sinte: salto max en 10 ms tras mute = %.4f (salto max normal antes = %.4f) -> %.1fx\n", worst, baseline, worst / std::max(baseline, 1e-9f));
}

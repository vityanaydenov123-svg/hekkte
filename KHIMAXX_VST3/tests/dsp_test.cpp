#include "../Source/Synth.h"
#include <cstdio>
#include <cstring>
struct Row { const char* n; float v[khx::NP + 6]; };
static const Row ROWS[] = {
#include "presets.inc"
};
static khx::Patch mk(const Row& r) {
    khx::Patch p; for (int i = 0; i < khx::NP; i++) p.p[i] = r.v[i];
    int o = khx::NP; p.a = (int)r.v[o]; p.b = (int)r.v[o + 1]; p.f = (int)r.v[o + 2]; p.l = (int)r.v[o + 3]; p.d = (int)r.v[o + 4]; p.type = (int)r.v[o + 5]; return p;
}
int main() {
    int bad = 0; const float sr = 44100;
    for (auto& r : ROWS) {
        khx::Patch p = mk(r); float tr = khx::Engine::measureTrim(p, sr);
        khx::Engine e; e.prepare(sr); e.setPatch(p, tr); e.noteOn(60, .8f);
        int n = (int)(sr * 3); std::vector<float> L(n), R(n); e.render(L.data(), R.data(), n);
        float pk = 0; bool nan = false; for (int i = 0; i < n; i++) { if (!std::isfinite(L[i])) nan = true; pk = std::max(pk, std::fabs(L[i])); }
        if (nan || pk < .01f || pk > 1.001f) { bad++; printf("BAD %-16s pk=%.3f nan=%d\n", r.n, pk, (int)nan); }
    }
    printf("presets=%d bad=%d\n", (int)(sizeof(ROWS) / sizeof(ROWS[0])), bad);
    // lofi crackle must die with the note: no reverb/delay so only the voice contributes
    for (auto& r : ROWS) if (!strcmp(r.n, "Lofi Keys")) {
        khx::Patch p = mk(r); p.p[khx::k_rev] = 0; p.p[khx::k_dly] = 0;
        khx::Engine e; e.prepare(sr); e.setPatch(p, 1.f); e.noteOn(60, .8f);
        int a = (int)(sr * .5f), b = (int)(sr * 4); std::vector<float> L(b), R(b);
        e.render(L.data(), R.data(), a); e.noteOff(60); e.render(L.data() + a, R.data() + a, b - a);
        double sq = 0; int c = 0; for (int i = (int)(sr * 3); i < b; i++) { sq += L[i] * L[i]; c++; }
        printf("Lofi Keys tail rms (3-4s) = %.8f  voices active=%d\n", std::sqrt(sq / c), (int)e.anyActive());
    }
    return bad ? 1 : 0;
}

// KHIMAXX Synth - DSP engine (plain C++, no JUCE dependency)
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace khx {

#define KHX_PARAMS X(aLv) X(aFine) X(aOct) X(bLv) X(bDet) X(bOct) X(sub) X(glide) X(cut) X(res) X(drv) X(envAmt) \
    X(A) X(D) X(S) X(R) X(lfoR) X(lfoD) X(rev) X(dly) X(cho) X(dest) X(dtone) X(dmix) X(vol) X(fm) X(fr) X(fd) \
    X(nz) X(wob) X(pd) X(lofi)

enum Param {
#define X(n) k_##n,
    KHX_PARAMS
#undef X
    NP
};
static const char* const KEYS[NP] = {
#define X(n) #n,
    KHX_PARAMS
#undef X
};

struct Patch {
    float p[NP];
    int a = 0, b = 0, f = 0, l = 1, d = 0, type = 0;
    Patch() { for (auto& v : p) v = 0.f; p[k_vol] = .76f; p[k_aFine] = .5f; p[k_bDet] = .5f; p[k_aLv] = .8f; p[k_bLv] = .5f; p[k_aOct] = p[k_bOct] = 2.f / 3.f; p[k_cut] = .6f; }
};

static inline float clampf(float x, float a, float b) { return std::max(a, std::min(b, x)); }
static inline float destr(float x, int m, float a) {
    if (a < .01f) return x;
    if (m == 0) return clampf(x * (1 + a * 18), -1, 1);
    if (m == 1) return std::sin(x * (1 + a * 7) * 1.5707963f);
    if (m == 2) { float q = std::max(3.f, std::round(48 * (1 - a) + 3)); return std::round(x * q) / q; }
    float k = 1 + a * 10, b = a * .55f;
    return clampf((std::tanh(k * x + b) - std::tanh(b)) / (std::tanh(k + b) - std::tanh(b)), -1, 1);
}

struct Rng { uint32_t s = 2463534242u; float next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (s >> 8) * (1.f / 8388608.f); } float bi() { return next() * 2 - 1; } };

struct SVF {
    float ic1 = 0, ic2 = 0, k = 1, a1 = 0, a2 = 0, a3 = 0;
    void set(float fc, float Q, float sr) {
        fc = clampf(fc, 20.f, sr * .45f);
        float g = std::tan(3.14159265f * fc / sr); k = 1.f / std::max(.1f, Q);
        a1 = 1.f / (1.f + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    void run(float v0, float& lp, float& bp, float& hp) {
        float v3 = v0 - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2; bp = v1; lp = v2; hp = v0 - k * v1 - v2;
    }
    void reset() { ic1 = ic2 = 0; }
};

static inline float blep(float t, float dt) {
    if (t < dt) { t /= dt; return t + t - t * t - 1.f; }
    if (t > 1.f - dt) { t = (t - 1.f) / dt; return t * t + t + t + 1.f; }
    return 0.f;
}
static inline float wave(int w, double& ph, float inc) {
    ph += inc; ph -= std::floor(ph);
    float t = (float)ph, dt = std::min(.45f, std::fabs(inc));
    switch (w) {
        case 0: return std::sin(6.2831853f * t);
        case 1: return 1.f - 4.f * std::fabs(t - .5f);
        case 2: return 2.f * t - 1.f - blep(t, dt);
        default: { float t2 = t + .5f; t2 -= std::floor(t2); return (t < .5f ? 1.f : -1.f) + blep(t, dt) - blep(t2, dt); }
    }
}
static const float FR[9] = {.5f, 1.f, 1.5f, 2.f, 3.f, 3.5f, 4.f, 5.f, 7.f};
static inline float coefTau(float tau, float sr) { return 1.f - std::exp(-1.f / std::max(1e-5f, tau * sr)); }

struct Voice {
    bool on = false, rel = false; int note = 0; Patch q; float vel = .8f, f = 440, pv = 440, sr = 44100;
    double t = 0; float relT = 0, relLen = 0;
    double phA = 0, phB = 0, phS = 0, phM = 0, phW = 0, phL = 0, phC = 0;
    float gain = .0001f, fc = 1000, Aa = .01f, Dd = .1f, lv = .5f, base = 1000, pk = 1000, su = 1000, gt = 0;
    float oA = 1, oB = 1, frr = 1, wobF = 1, chF = 1, lfoF = 1, cDec = 0, cRel = 0, cFilt = 0, hpz = 0;
    SVF flt, nzf, dtf; Rng rng;

    void start(const Patch& pp, int n, float v, float prevF, float rate, uint32_t seed) {
        q = pp; note = n; vel = v; sr = rate; f = 440.f * std::pow(2.f, (n - 69) / 12.f); pv = prevF > 0 ? prevF : f;
        on = true; rel = false; t = 0; relT = 0; phA = phB = phS = phM = phW = phL = phC = 0; flt.reset(); nzf.reset(); dtf.reset(); hpz = 0; rng.s = seed | 1;
        const float* p = q.p;
        oA = std::pow(2.f, std::round(p[k_aOct] * 3) - 2); oB = std::pow(2.f, std::round(p[k_bOct] * 3) - 2);
        gt = p[k_glide] * .5f; frr = FR[(int)std::round(p[k_fr] * 8)];
        Aa = .003f + p[k_A] * p[k_A] * 2.4f; Dd = .03f + p[k_D] * p[k_D] * 1.8f;
        base = std::min(18000.f, 60.f * std::pow(300.f, p[k_cut]));
        float oc = p[k_envAmt] * 5.f * (.5f + .5f * vel);
        pk = std::max(base, std::min(18000.f, base * std::pow(2.f, oc))); su = std::max(30.f, std::min(18000.f, base * std::pow(2.f, oc * p[k_S])));
        lv = .6f * (.35f + .65f * vel); gain = .0001f; fc = base;
        wobF = .5f + rng.next() * 2.5f; chF = .35f + p[k_cho] * .8f; lfoF = .2f * std::pow(60.f, p[k_lfoR]);
        cDec = coefTau(Dd / 3, sr); cFilt = cDec;
        float R = .05f + p[k_R] * p[k_R] * 3.5f; relLen = R; cRel = coefTau(R / 4, sr);
        dtf.set(std::min(18000.f, 300.f * std::pow(60.f, p[k_dtone])), .707f, sr);
        nzf.set(std::min(9000.f, f * 3), .6f, sr);
    }
    void release(bool fast) {
        if (rel) return; rel = true; relT = 0;
        float R = fast ? .03f : .05f + q.p[k_R] * q.p[k_R] * 3.5f; relLen = R; cRel = coefTau(R / 4, sr);
    }
    float dropCents(float fk) const {
        const float* p = q.p; if (p[k_pd] <= .02f) return 0;
        float fl = clampf(1.2f - std::log2(fk / 55.f) * .45f, 0, 1);
        return p[k_pd] * 700.f * fl * std::exp(-(float)t / (.015f + p[k_pd] * .03f));
    }
    float tick() {
        const float* p = q.p; const float dt = 1.f / sr; const float T = (float)t;
        float lfo = 0;
        if (p[k_lfoD] > .02f) { phL += lfoF * dt; phL -= std::floor(phL); lfo = std::sin(6.2831853f * (float)phL); }
        float wob = 0, cho = 0;
        if (p[k_wob] > .02f) { phW += wobF * dt; phW -= std::floor(phW); wob = std::sin(6.2831853f * (float)phW) * p[k_wob] * 28.f; }
        if (p[k_cho] > .02f) { phC += chF * dt; phC -= std::floor(phC); cho = std::sin(6.2831853f * (float)phC) * p[k_cho] * 14.f; }
        float lfoP = (q.l == 0) ? lfo * p[k_lfoD] * 80.f : 0.f;
        float gl = 1.f;
        if (gt > .01f && pv != f && T < gt) gl = std::pow(pv / f, 1.f - T / gt);
        float ctA = (p[k_aFine] - .5f) * 60.f + wob + cho + lfoP, ctB = (p[k_bDet] - .5f) * 80.f + wob + cho + lfoP;
        float fA = f * oA * gl * std::pow(2.f, (ctA + dropCents(f * oA)) / 1200.f);
        float fB = f * oB * gl * std::pow(2.f, (ctB + dropCents(f * oB)) / 1200.f);
        if (p[k_fm] > .02f) {
            float fmod = f * frr * oA * gl * std::pow(2.f, dropCents(f * frr * oA) / 1200.f);
            phM += fmod * dt; phM -= std::floor(phM);
            float m = std::sin(6.2831853f * (float)phM);
            float dp = f * oA * frr * p[k_fm] * 6.f, tau = .02f + p[k_fd] * p[k_fd] * 1.2f;
            float dep = dp * (.12f + .88f * std::exp(-T / tau));
            fA += m * dep; if (q.b == 0 && p[k_bLv] > .05f) fB += m * dep;
        }
        float x = wave(q.a, phA, fA * dt) * p[k_aLv] * .5f + wave(q.b, phB, fB * dt) * p[k_bLv] * .5f;
        if (p[k_sub] > .02f) { float fs = f * gl * std::pow(2.f, dropCents(f) / 1200.f); x += wave(0, phS, fs * dt) * p[k_sub] * .9f; }
        if (p[k_nz] > .02f) { float l_, b_, h_; nzf.run(rng.bi(), l_, b_, h_); x += b_ * p[k_nz] * .5f; }
        if (p[k_drv] > .02f) { float k = 1.f + p[k_drv] * 6.f; x = std::tanh(x * k) / std::tanh(k); }
        if (p[k_dest] > .01f) {
            float l_, b_, h_; dtf.run(destr(clampf(x, -1, 1), q.d, p[k_dest]), l_, b_, h_);
            x = x * (1.f - p[k_dmix]) + l_ * p[k_dmix];
        }
        if (T < Aa) fc = base * std::pow(pk / base, T / Aa); else fc += (su - fc) * cFilt;
        float fcm = fc; if (q.l == 1) fcm *= std::pow(2.f, lfo * p[k_lfoD] * 2400.f / 1200.f);
        float Q = q.f == 1 ? .7f + p[k_res] * 8.f : std::pow(10.f, (.5f + p[k_res] * 14.f) / 20.f);
        flt.set(fcm, Q, sr);
        float lp, bp, hp; flt.run(x, lp, bp, hp);
        float y = q.f == 0 ? lp : q.f == 1 ? bp : hp;
        // vinyl crackle lives inside the voice: gated by the amp envelope, it dies with the note
        if (p[k_lofi] > .02f) {
            float c = (rng.next() < .0009f ? rng.bi() : 0.f) + rng.bi() * .012f;
            hpz += (c - hpz) * .8f; y += (c - hpz) * p[k_lofi] * .08f;
        }
        if (q.l == 2) y *= (1.f - p[k_lfoD] * .5f) + p[k_lfoD] * .5f * lfo;
        if (rel) { gain += (.0001f - gain) * cRel; relT += dt; }
        else if (T < Aa) gain = .0001f + (lv - .0001f) * (T / Aa);
        else gain += (std::max(.0001f, lv * p[k_S]) - gain) * cDec;
        t += dt;
        if (rel && (relT > relLen + .2f || gain < 2e-5f)) on = false;
        return y * gain;
    }
};

struct Reverb {
    struct Comb { std::vector<float> b; int i = 0; float s = 0; };
    struct AP { std::vector<float> b; int i = 0; };
    Comb c[2][8]; AP a[2][4];
    void init(float sr) {
        static const int ct[8] = {1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617}, at[4] = {556, 441, 341, 225};
        for (int ch = 0; ch < 2; ch++) {
            for (int k = 0; k < 8; k++) { c[ch][k].b.assign((int)((ct[k] + ch * 23) * sr / 44100.f * 1.6f), 0.f); c[ch][k].i = 0; c[ch][k].s = 0; }
            for (int k = 0; k < 4; k++) { a[ch][k].b.assign((int)((at[k] + ch * 23) * sr / 44100.f), 0.f); a[ch][k].i = 0; }
        }
    }
    void process(float in, float& oL, float& oR) {
        float o[2];
        for (int ch = 0; ch < 2; ch++) {
            float s = 0, x = in * .03f;
            for (int k = 0; k < 8; k++) {
                auto& cb = c[ch][k]; float y = cb.b[cb.i];
                cb.s = y * .7f + cb.s * .3f; cb.b[cb.i] = x + cb.s * .92f; if (++cb.i >= (int)cb.b.size()) cb.i = 0; s += y;
            }
            for (int k = 0; k < 4; k++) { auto& ap = a[ch][k]; float bo = ap.b[ap.i], y = -s + bo; ap.b[ap.i] = s + bo * .5f; if (++ap.i >= (int)ap.b.size()) ap.i = 0; s = y; }
            o[ch] = s;
        }
        oL = o[0]; oR = o[1];
    }
};

class Engine {
public:
    void prepare(float rate) {
        sr = rate; rv.init(sr); dl.assign((int)(sr * .34f) + 2, 0.f); dlw = 0; dlLp = 0;
        for (auto& v : voices) v.on = false; last = 0; comp = 0; mlp[0].reset(); mlp[1].reset();
    }
    void setPatch(const Patch& p, float trimGain) { patch = p; trim = trimGain; }
    void noteOn(int n, float vel) {
        for (auto& v : voices) if (v.on && v.note == n && !v.rel) v.release(true);
        if (patch.type == 6) for (auto& v : voices) if (v.on && !v.rel) v.release(true);
        int active = 0; for (auto& v : voices) if (v.on && !v.rel) active++;
        if (active > 14) { for (auto& v : voices) if (v.on && !v.rel) { v.release(true); break; } }
        Voice* fv = nullptr; for (auto& v : voices) if (!v.on) { fv = &v; break; }
        if (!fv) fv = &voices[0];
        float f = 440.f * std::pow(2.f, (n - 69) / 12.f);
        fv->start(patch, n, vel, last > 0 ? last : f, sr, seed += 7919u); last = f;
    }
    void noteOff(int n) { for (auto& v : voices) if (v.on && v.note == n && !v.rel) v.release(false); }
    void allOff() { for (auto& v : voices) if (v.on) v.release(true); }
    void render(float* L, float* R, int n) {
        const float* p = patch.p; float mst = p[k_vol] * .8f * trim;
        float lpf = 18000.f - p[k_lofi] * 12500.f; mlp[0].set(lpf, .707f, sr); mlp[1].set(lpf, .707f, sr);
        float lc = coefTau(.2f, sr), la = coefTau(.01f, sr), dlc = 1.f - std::exp(-6.2831853f * 3200.f / sr);
        for (int i = 0; i < n; i++) {
            float d = 0; for (auto& v : voices) if (v.on) d += v.tick();
            float del = dl[dlw]; dlLp += (del - dlLp) * dlc;
            dl[dlw] = d * p[k_dly] * .9f + dlLp * .42f; if (++dlw >= (int)dl.size()) dlw = 0;
            float rl, rr; rv.process(d * p[k_rev] * .9f, rl, rr);
            float xl = (d + dlLp * .6f + rl * .9f) * mst, xr = (d + dlLp * .6f + rr * .9f) * mst, a, b, c;
            mlp[0].run(xl, a, b, c); xl = a; mlp[1].run(xr, a, b, c); xr = a;
            float pkv = std::max(std::fabs(xl), std::fabs(xr)); comp += (pkv - comp) * (pkv > comp ? la : lc);
            float g = 1.f; const float th = .398f; if (comp > th) g = (th * std::pow(comp / th, 1.f / 3.f)) / comp;
            L[i] = std::tanh(xl * g); R[i] = std::tanh(xr * g);
        }
    }
    bool anyActive() const { for (auto& v : voices) if (v.on) return true; return false; }
    static float measureTrim(const Patch& pt, float rate = 44100.f) {
        Engine e; e.prepare(rate); e.setPatch(pt, 1.f);
        float tA = .003f + pt.p[k_A] * pt.p[k_A] * 2.4f; int len = (int)(rate * std::min(5.f, tA + 1.2f));
        int m = pt.type == 6 ? 36 : (pt.type == 3 || pt.type == 8) ? 52 : 60; e.noteOn(m, .8f);
        std::vector<float> L(len), R(len); e.render(L.data(), R.data(), len);
        int s0 = (int)(tA * .5f * rate), s1 = std::min(len, (int)((tA + .45f) * rate)); double sq = 0; float pkv = 0;
        for (int k = 0; k < len; k++) pkv = std::max(pkv, std::fabs(L[k]));
        for (int k = s0; k < s1; k++) sq += L[k] * L[k];
        float rms = std::sqrt((float)(sq / std::max(1, s1 - s0))) + 1e-5f;
        return std::min(clampf(.11f / rms, .3f, 4.f), 1.3f / (pkv + 1e-5f));
    }
private:
    float sr = 44100, trim = 1, last = 0, comp = 0, dlLp = 0; uint32_t seed = 12345; int dlw = 0;
    Voice voices[24]; Patch patch; Reverb rv; std::vector<float> dl; SVF mlp[2];
};

} // namespace khx

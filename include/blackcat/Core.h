// Black Cat DSP core. Original code, no JUCE needed, so it can be tested offline.
// Tube saturator (pentode + triode + parallel 12AX7) and six-band tube-boost EQ,
// channel modes (Mono, Stereo, Mid/Side, Dual Mono), Stereo Turbo, free module order.
// Copyright Studio 87. AGPL-3.0-or-later.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace bc {

constexpr double kPi = 3.14159265358979323846;
constexpr int kSub = 32;  // control block: coefficients and gains update every 32 samples

inline double clampd(double v, double a, double b) { return v < a ? a : (v > b ? b : v); }
inline float dbToLin(double db) { return (float) std::pow(10.0, db * 0.05); }

// ------------------------------------------------------------------ parameters
struct Params {
    // Tube page
    float inG = 0, pent = 4, tri = 3, dens = 30, sat = 0, air = 20, mix = 100, out = 0;
    int satOn = 0, alt = 0, satF = 1, cal = 1;  // alt 0=A 1=B; satF 0 low 1 mid 2 high; cal 0 dark 1 normal 2 bright
    // EQ page: bands 0..2 are tube boosts (B1..B3), 3..5 clean cuts (C1..C3)
    float f[6] = {60, 1000, 8000, 120, 2500, 12000};
    float g[6] = {3, 2, 3, -2, -2, -1};
    float q[6] = {1, 1, 1, 1, 1, 1};
    int on[6] = {1, 1, 1, 1, 1, 1};
    float hp = 20, lp = 20000, esat = 0, eout = 0;
    int x2 = 0, par = 0;  // x2: 16 dB range; par: parallel band routing
    // Global
    float turbo = 0;                  // ms, 0..12, right channel delay
    float mid = 0, side = 0, bass = 20;  // M/S: level trims in dB, bass mono frequency (20 = off)
    int mode = 1;                     // 0 mono, 1 stereo, 2 mid/side, 3 dual mono
    int order = 0;                    // 0 tube then EQ, 1 EQ then tube
    int tubeOn = 1, eqOn = 1;
};

// ------------------------------------------------------------------ small DSP parts
struct Biquad {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    inline double process(double x) {
        double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void reset() { z1 = z2 = 0; }
    void set(double B0, double B1, double B2, double A0, double A1, double A2) {
        b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0;
    }
};
enum class FT { LP, HP, BP, PEAK, HSH };
inline void design(Biquad& f, FT t, double fs, double f0, double Q, double gDb = 0) {
    f0 = clampd(f0, 3.0, 0.47 * fs);
    Q = clampd(Q, 0.1, 20.0);
    const double w = 2 * kPi * f0 / fs, cw = std::cos(w), sw = std::sin(w), al = sw / (2 * Q);
    const double A = std::pow(10.0, gDb / 40.0);
    switch (t) {
        case FT::LP: f.set((1 - cw) / 2, 1 - cw, (1 - cw) / 2, 1 + al, -2 * cw, 1 - al); break;
        case FT::HP: f.set((1 + cw) / 2, -(1 + cw), (1 + cw) / 2, 1 + al, -2 * cw, 1 - al); break;
        case FT::BP: f.set(al, 0, -al, 1 + al, -2 * cw, 1 - al); break;  // constant 0 dB peak
        case FT::PEAK: f.set(1 + al * A, -2 * cw, 1 - al * A, 1 + al / A, -2 * cw, 1 - al / A); break;
        case FT::HSH: {
            const double a = sw / 2.0 * std::sqrt(2.0), sA = 2 * std::sqrt(A) * a;
            f.set(A * ((A + 1) + (A - 1) * cw + sA), -2 * A * ((A - 1) + (A + 1) * cw),
                  A * ((A + 1) + (A - 1) * cw - sA), (A + 1) - (A - 1) * cw + sA,
                  2 * ((A - 1) - (A + 1) * cw), (A + 1) - (A - 1) * cw - sA);
            break;
        }
    }
}

// log(cosh(x)) without overflow; antiderivative of tanh, used for first-order ADAA
inline double logCosh(double x) {
    const double a = std::fabs(x);
    return a + std::log1p(std::exp(-2 * a)) - 0.6931471805599453;
}
// tanh with antiderivative anti-aliasing: returns the average of tanh over [prev, u]
struct AdaaTanh {
    double xp = 0, Fp = 0;
    inline double process(double u) {
        const double F = logCosh(u), d = u - xp;
        double y;
        if (std::fabs(d) < 1e-5) y = std::tanh(0.5 * (u + xp)); else y = (F - Fp) / d;
        xp = u; Fp = F;
        return y;
    }
    void reset() { xp = 0; Fp = 0; }
};

// ------------------------------------------------------------------ oversampling (linear phase half-band)
struct HalfBand {
    int M = 0;  // odd; kernel has 2M+1 taps
    std::vector<double> h;  // causal taps hc[0..2M]
    void design(int m, double beta) {
        M = m;
        h.assign(2 * M + 1, 0.0);
        auto I0 = [](double x) { double s = 1, t = 1; for (int k = 1; k < 40; ++k) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; } return s; };
        double sum = 0;
        for (int k = 0; k <= 2 * M; ++k) {
            const int j = k - M;
            double v;
            if (j == 0) v = 0.5;
            else if ((j & 1) == 0) v = 0.0;
            else v = std::sin(kPi * j / 2.0) / (kPi * j);
            const double r = (double) j / M;
            v *= I0(beta * std::sqrt(std::max(0.0, 1 - r * r))) / I0(beta);
            h[k] = v; sum += v;
        }
        for (auto& v : h) v /= sum;  // exact unity gain at DC
    }
};
struct Up2 {
    const HalfBand* hb = nullptr;
    std::vector<double> x;  // history of input samples, newest at index pos
    int pos = 0, len = 0;
    void init(const HalfBand* k) { hb = k; len = k->M + 2; x.assign(len, 0.0); pos = 0; }
    void reset() { std::fill(x.begin(), x.end(), 0.0); }
    // n in -> 2n out
    void process(const float* in, float* out, int n) {
        const int M = hb->M;
        for (int i = 0; i < n; ++i) {
            pos = (pos + 1) % len; x[pos] = in[i];
            double acc = 0;
            for (int j = 0; j <= M; ++j) acc += hb->h[2 * j] * x[(pos - j + len) % len];
            out[2 * i] = (float) (2.0 * acc);
            out[2 * i + 1] = (float) x[(pos - (M - 1) / 2 + len) % len];
        }
    }
};
struct Down2 {
    const HalfBand* hb = nullptr;
    std::vector<double> x;
    int pos = 0, len = 0;
    void init(const HalfBand* k) { hb = k; len = 2 * k->M + 2; x.assign(len, 0.0); pos = 0; }
    void reset() { std::fill(x.begin(), x.end(), 0.0); }
    // 2n in -> n out
    void process(const float* in, float* out, int n) {
        const int M = hb->M;
        for (int i = 0; i < n; ++i) {
            pos = (pos + 1) % len; x[pos] = in[2 * i];
            pos = (pos + 1) % len; x[pos] = in[2 * i + 1];
            // output taken at the newest even-aligned sample
            double acc = 0;
            for (int k = 0; k <= 2 * M; k += 2) acc += hb->h[k] * x[(pos - 1 - k + 2 * len) % len];
            acc += hb->h[M] * x[(pos - 1 - M + 2 * len) % len];
            out[i] = (float) acc;
        }
    }
};
class Oversampler {
public:
    void prepare(int factor) {
        factor_ = factor;
        if (!k1_ready_) { k1_.design(33, 9.0); k2_.design(11, 8.0); k1_ready_ = true; }
        u1.init(&k1_); d1.init(&k1_); u2.init(&k2_); d2.init(&k2_);
        extra.assign(2, 0.0f); ep = 0;
        reset();
    }
    void reset() { u1.reset(); d1.reset(); u2.reset(); d2.reset(); std::fill(extra.begin(), extra.end(), 0.0f); }
    int factor() const { return factor_; }
    // latency in base-rate samples (integer by construction)
    int latency() const { return factor_ == 1 ? 0 : (factor_ == 2 ? k1_.M : k1_.M + (k2_.M + 1) / 2); }
    // returns pointer to oversampled data, n*factor samples
    float* up(const float* in, int n) {
        if (factor_ == 1) { std::memcpy(b1, in, sizeof(float) * n); return b1; }
        u1.process(in, b1, n);
        if (factor_ == 2) return b1;
        u2.process(b1, b2, 2 * n);
        return b2;
    }
    void down(float* hi, float* out, int n) {
        if (factor_ == 1) { std::memcpy(out, hi, sizeof(float) * n); return; }
        if (factor_ == 4) {
            d2.process(hi, b3, 2 * n);
            for (int i = 0; i < 2 * n; ++i) {  // one-sample delay in the 2x domain makes total latency whole
                const float v = b3[i]; b3[i] = extra[0]; extra[0] = v;
            }
            d1.process(b3, out, n);
        } else d1.process(hi, out, n);
    }
private:
    int factor_ = 1;
    HalfBand k1_, k2_;
    bool k1_ready_ = false;
    Up2 u1, u2; Down2 d1, d2;
    std::vector<float> extra; int ep = 0;
    float b1[2 * kSub + 8], b2[4 * kSub + 8], b3[2 * kSub + 8];
};

struct DelayLine {
    std::vector<float> buf; int pos = 0, len = 1;
    void prepare(int maxSamples) { len = std::max(2, maxSamples + 2); buf.assign(len, 0.0f); pos = 0; }
    void reset() { std::fill(buf.begin(), buf.end(), 0.0f); }
    inline void push(float v) { buf[pos] = v; if (++pos >= len) pos = 0; }
    inline float tap(int d) const { int i = pos - 1 - d; while (i < 0) i += len; return buf[i]; }
};

// ------------------------------------------------------------------ Tube module
struct TubeCh {
    Oversampler os;
    AdaaTanh a1, a2, aS;
    Biquad sel1, sel2, airF, calF;
    DelayLine dry;
    double dcx = 0, dcy = 0;
    void reset() { os.reset(); a1.reset(); a2.reset(); aS.reset(); sel1.reset(); sel2.reset(); airF.reset(); calF.reset(); dry.reset(); dcx = dcy = 0; }
};
struct TubeCoef {
    double g1, g2, b, tb, satGain, dA, bA, tbA;
    bool satActive;
};

inline TubeCoef makeTubeCoef(const Params& p) {
    TubeCoef c;
    const double dm = 1.0 + p.dens / 100.0;
    c.g1 = p.pent * 0.6 * dm;
    c.g2 = p.tri * 0.45 * dm;
    c.b = 0.1 + p.tri * 0.035; c.tb = std::tanh(c.b);
    c.satActive = p.satOn && p.sat > 1e-3f;
    c.satGain = c.satActive ? 0.6 * (p.sat / 10.0) : 0.0;  // parallel 12AX7 band path added on top; both paths rise with level, so the sum never folds back or inverts
    c.dA = p.alt ? 9.0 : 3.5; c.bA = p.alt ? 0.28 : 0.14; c.tbA = std::tanh(c.bA);
    return c;
}

class TubeModule {
public:
    void prepare(double fs, int factor) {
        fs_ = fs; factor_ = factor;
        for (auto& c : ch) { c.os.prepare(factor); c.dry.prepare(c.os.latency() + 4); }
        lat_ = ch[0].os.latency();
        satFLast_ = -1; calLast_ = -1; airLast_ = -1;
        reset();
    }
    void reset() {
        for (auto& c : ch) c.reset();
        pIn_ = pOut_ = 1e-6; mk_ = 1; mkPrev_ = 1; actPrev_ = act_ = 0; enPrev_ = en_ = 0; gInPrev_ = gOutPrev_ = 1;
    }
    int latency() const { return lat_; }
    // io[0], io[1]: in place. nch 1 or 2. linked: share the level-match between channels.
    void process(float* const* io, int nch, int n, const Params& p, bool linked) {
        const double fsHi = fs_ * factor_;
        // ---- targets
        const bool enT = p.tubeOn != 0;
        if (!enT && en_ <= 0.f && enPrev_ <= 0.f) {  // fully bypassed: only the latency-matched dry path runs
            for (int k = 0; k < nch; ++k) {
                for (int i = 0; i < n; ++i) { ch[k].dry.push(io[k][i]); io[k][i] = ch[k].dry.tap(lat_); }
                ch[k].os.reset(); ch[k].a1.reset(); ch[k].a2.reset(); ch[k].aS.reset(); ch[k].sel1.reset(); ch[k].sel2.reset(); ch[k].airF.reset(); ch[k].calF.reset(); ch[k].dcx = ch[k].dcy = 0;
            }
            return;
        }
        const bool actT = p.pent > 1e-3f || p.tri > 1e-3f || (p.satOn && p.sat > 1e-3f) || p.air > 1e-3f || p.cal != 1;
        const float en1 = ramp(en_, enT ? 1.f : 0.f, n), act1 = ramp(act_, actT ? 1.f : 0.f, n);
        // ---- coefficients
        const TubeCoef c = makeTubeCoef(p);
        if (p.satF != satFLast_) {
            satFLast_ = p.satF;
            for (auto& s : ch) {
                if (p.satF == 0) { design(s.sel1, FT::LP, fsHi, 300, 0.707); design(s.sel2, FT::LP, fsHi, 300, 0.707); }
                else if (p.satF == 1) { design(s.sel1, FT::HP, fsHi, 300, 0.707); design(s.sel2, FT::LP, fsHi, 3000, 0.707); }
                else { design(s.sel1, FT::HP, fsHi, 3000, 0.707); design(s.sel2, FT::HP, fsHi, 3000, 0.707); }
            }
        }
        const double airDb = 6.0 * p.air / 100.0, calDb = p.cal == 0 ? -2.5 : (p.cal == 2 ? 2.5 : 0.0);
        if (airDb != airLast_) { airLast_ = airDb; for (auto& s : ch) design(s.airF, FT::HSH, fs_, 10000, 0.707, airDb); }
        if (calDb != calLast_) { calLast_ = calDb; for (auto& s : ch) design(s.calF, FT::HSH, fs_, 6000, 0.707, calDb); }
        const float gIn = dbToLin(p.inG), gOut = dbToLin(p.out), mx = clampf(p.mix / 100.f, 0.f, 1.f);

        float wet[2][kSub], dryD[2][kSub];
        double sIn = 0, sOut = 0; int cnt = 0;
        for (int k = 0; k < nch; ++k) {
            double si = 0, so = 0;
            run(ch[k], io[k], wet[k], dryD[k], n, c, gInPrev_, gIn, si, so);
            if (linked && nch == 2) { sIn += si; sOut += so; } else if (k == 0) { sIn = si; sOut = so; }
            cnt = (int) (n * factor_);
        }
        // closed-loop RMS level match (slow), wet path only
        const double alpha = 1.0 - std::exp(-(double) n / (fs_ * 0.25));
        const double nn = (double) cnt * (linked && nch == 2 ? 2 : 1);
        pIn_ += alpha * (sIn / nn - pIn_); pOut_ += alpha * (sOut / nn - pOut_);
        double mkT = (pOut_ > 1e-9 && pIn_ > 1e-9) ? std::sqrt(pIn_ / pOut_) : 1.0;
        mkT = clampd(mkT, 0.5, 2.5);
        mk_ += (1.0 - std::exp(-(double) n / (fs_ * 0.1))) * (mkT - mk_);
        const float mk1 = (float) mk_;
        for (int k = 0; k < nch; ++k) {
            for (int i = 0; i < n; ++i) {
                const float t = (float) (i + 1) / n;
                const float gi = gInPrev_ + (gIn - gInPrev_) * t, go = gOutPrev_ + (gOut - gOutPrev_) * t;
                const float m = mkPrev_ + (mk1 - mkPrev_) * t;
                const float a = actPrev_ + (act1 - actPrev_) * t, e = enPrev_ + (en1 - enPrev_) * t;
                const float lin = dryD[k][i];
                const float linG = lin * gi * go;
                const float proc = (lin * gi * (1.f - mx) + wet[k][i] * m * mx) * go;
                const float y = linG * (1.f - a) + proc * a;
                io[k][i] = lin * (1.f - e) + y * e;  // module off: latency-matched dry
            }
        }
        gInPrev_ = gIn; gOutPrev_ = gOut; mkPrev_ = mk1; actPrev_ = act1; enPrev_ = en1; en_ = en1; act_ = act1;
    }
private:
    static float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
    static float ramp(float cur, float tgt, int n) {  // ~8 ms glide, returns value at block end
        const float step = (float) n / (float) (fsRamp * 0.008);
        if (tgt > cur) return std::min(tgt, cur + step);
        return std::max(tgt, cur - step);
    }
    void run(TubeCh& s, const float* in, float* wet, float* dryD, int n, const TubeCoef& c, float g0, float g1, double& sIn, double& sOut) {
        float x[kSub];
        for (int i = 0; i < n; ++i) {
            s.dry.push(in[i]);
            dryD[i] = s.dry.tap(lat_);  // exactly lat_ samples late
            const float t = (float) (i + 1) / n;
            x[i] = in[i] * (g0 + (g1 - g0) * t);
        }
        float* hi = s.os.up(x, n);
        const int N = n * factor_;
        for (int k = 0; k < N; ++k) {
            const double xin = hi[k];
            double y1 = c.g1 > 1e-4 ? s.a1.process(c.g1 * xin) / c.g1 : xin;
            double y2 = c.g2 > 1e-4 ? (s.a2.process(c.g2 * y1 + c.b) - c.tb) / (c.g2 * (1 - c.tb * c.tb)) : y1;
            if (c.satActive) {
                const double sl = s.sel2.process(s.sel1.process(xin));
                const double ys = (s.aS.process(c.dA * sl + c.bA) - c.tbA) / (c.dA * (1 - c.tbA * c.tbA));
                y2 += c.satGain * ys;
            }
            sIn += xin * xin; sOut += y2 * y2;
            hi[k] = (float) y2;
        }
        float tmp[kSub];
        s.os.down(hi, tmp, n);
        for (int i = 0; i < n; ++i) {  // DC block, calibration, air
            double v = tmp[i];
            const double dc = v - s.dcx + 0.9995 * s.dcy; s.dcx = v; s.dcy = dc;
            v = s.calF.process(s.airF.process(dc));
            wet[i] = (float) v;
        }
    }
    friend class Engine;
public:
    static inline double fsRamp = 48000.0;
    TubeCh ch[2];
private:
    double fs_ = 48000; int factor_ = 4, lat_ = 0;
    int satFLast_ = -1, calLast_ = -1; double airLast_ = -1;
    double pIn_ = 1e-6, pOut_ = 1e-6, mk_ = 1; float mkPrev_ = 1;
    float act_ = 0, actPrev_ = 0, en_ = 0, enPrev_ = 0, gInPrev_ = 1, gOutPrev_ = 1;
};

// ------------------------------------------------------------------ EQ module
struct EqCh {
    Oversampler os;
    Biquad bp[3], cut[3], hp, lp;
    AdaaTanh ad[3];
    DelayLine dry;
    void reset() { os.reset(); for (auto& b : bp) b.reset(); for (auto& b : cut) b.reset(); hp.reset(); lp.reset(); for (auto& a : ad) a.reset(); dry.reset(); }
};
class EqModule {
public:
    void prepare(double fs, int factor) {
        fs_ = fs; factor_ = factor;
        for (auto& c : ch) { c.os.prepare(factor); c.dry.prepare(c.os.latency() + 4); }
        lat_ = ch[0].os.latency();
        reset();
    }
    void reset() { for (auto& c : ch) c.reset(); actPrev_ = act_ = 0; enPrev_ = en_ = 0; goPrev_ = 1; }
    int latency() const { return lat_; }
    void process(float* const* io, int nch, int n, const Params& p) {
        if (!p.eqOn && en_ <= 0.f && enPrev_ <= 0.f) {
            for (int k = 0; k < nch; ++k) {
                for (int i = 0; i < n; ++i) { ch[k].dry.push(io[k][i]); io[k][i] = ch[k].dry.tap(lat_); }
                ch[k].os.reset(); for (auto& b : ch[k].bp) b.reset(); for (auto& b : ch[k].cut) b.reset(); ch[k].hp.reset(); ch[k].lp.reset(); for (auto& a : ch[k].ad) a.reset();
            }
            return;
        }
        const double fsHi = fs_ * factor_;
        const double rng = p.x2 ? 16.0 : 8.0;
        bool flat = std::fabs(p.eout) < 1e-4f && p.esat < 1e-3f && p.hp <= 20.5f && p.lp >= 19900.f;
        double kk[3], cc[3], cg[3];
        const double e = p.esat / 10.0;
        for (int i = 0; i < 3; ++i) {
            const double gb = p.on[i] ? clampd(p.g[i], 0.0, rng) : 0.0;
            kk[i] = std::pow(10.0, gb / 20.0) - 1.0;
            cc[i] = (1.5 * e + 0.1 * std::min(kk[i], 2.0)) * (p.x2 ? 1.4 : 1.0);
            cg[i] = p.on[i + 3] ? clampd(p.g[i + 3], -rng, 0.0) : 0.0;
            if (kk[i] > 1e-4 || cg[i] < -1e-4) flat = false;
        }
        const float en1 = ramp(en_, p.eqOn ? 1.f : 0.f, n), act1 = ramp(act_, flat ? 0.f : 1.f, n);
        // coefficients (shared by both channels)
        Biquad tb[3], tc[3], th, tl;
        for (int i = 0; i < 3; ++i) {
            design(tb[i], FT::BP, fsHi, p.f[i], p.q[i]);
            design(tc[i], FT::PEAK, fsHi, p.f[i + 3], p.q[i + 3], cg[i]);
        }
        design(th, FT::HP, fsHi, p.hp <= 20.5f ? 4.0 : p.hp, 0.707);
        design(tl, FT::LP, fsHi, p.lp >= 19900.f ? 0.45 * fsHi : p.lp, 0.707);
        const double d = 1.0 + 2.0 * e, bz = 0.15, tbz = std::tanh(bz), nrm = d * (1 - tbz * tbz);
        const float go = dbToLin(p.eout);
        for (int k = 0; k < nch; ++k) {
            EqCh& s = ch[k];
            for (int i = 0; i < 3; ++i) { copyCoef(s.bp[i], tb[i]); copyCoef(s.cut[i], tc[i]); }
            copyCoef(s.hp, th); copyCoef(s.lp, tl);
            float dryD[kSub];
            for (int i = 0; i < n; ++i) { s.dry.push(io[k][i]); dryD[i] = s.dry.tap(lat_); }
            float* hi = s.os.up(io[k], n);
            const int N = n * factor_;
            for (int j = 0; j < N; ++j) {
                const double x = hi[j];
                double y = x, acc = 0;
                for (int i = 0; i < 3; ++i) {
                    const double z = s.bp[i].process(p.par ? x : y);
                    const double gk = 1.0 + 0.35 * kk[i], zin = gk * z;
                    double r = 0;
                    if (cc[i] > 1e-6) r = (s.ad[i].process(d * zin + bz) - tbz) / nrm - zin;
                    const double comp = kk[i] * z + cc[i] * r / gk;
                    if (p.par) acc += comp; else y += comp;
                }
                if (p.par) y = x + acc;
                if (p.par) {
                    double a2 = 0;
                    for (int i = 0; i < 3; ++i) a2 += s.cut[i].process(x) - x;
                    y += a2;
                } else for (int i = 0; i < 3; ++i) y = s.cut[i].process(y);
                y = s.lp.process(s.hp.process(y));
                hi[j] = (float) y;
            }
            float out[kSub];
            s.os.down(hi, out, n);
            for (int i = 0; i < n; ++i) {
                const float t = (float) (i + 1) / n;
                const float a = actPrev_ + (act1 - actPrev_) * t, en = enPrev_ + (en1 - enPrev_) * t;
                const float g = goPrev_ + (go - goPrev_) * t;
                const float y = dryD[i] * g * (1.f - a) + out[i] * g * a;
                io[k][i] = dryD[i] * (1.f - en) + y * en;
            }
        }
        goPrev_ = go; actPrev_ = act1; enPrev_ = en1; act_ = act1; en_ = en1;
    }
    static inline double fsRamp = 48000.0;
    EqCh ch[2];
private:
    static void copyCoef(Biquad& d, const Biquad& s) { d.b0 = s.b0; d.b1 = s.b1; d.b2 = s.b2; d.a1 = s.a1; d.a2 = s.a2; }
    static float ramp(float cur, float tgt, int n) {
        const float step = (float) n / (float) (fsRamp * 0.008);
        if (tgt > cur) return std::min(tgt, cur + step);
        return std::max(tgt, cur - step);
    }
    double fs_ = 48000; int factor_ = 2, lat_ = 0;
    float act_ = 0, actPrev_ = 0, en_ = 0, enPrev_ = 0, goPrev_ = 1;
};

// ------------------------------------------------------------------ Stereo Turbo (right channel delay, click free)
struct Turbo {
    DelayLine d;
    float dly[2] = {0, 0}, fade = 1.f; int act = 0;
    double fs = 48000;
    void prepare(double sr) { fs = sr; d.prepare((int) (sr * 0.0125) + 8); reset(); }
    void reset() { d.reset(); dly[0] = dly[1] = 0; fade = 1.f; act = 0; }
    static inline float read(const DelayLine& dl, float delay) {
        const int i0 = (int) delay; const float fr = delay - (float) i0;
        return dl.tap(i0) * (1.f - fr) + dl.tap(i0 + 1) * fr;
    }
    // Two taps with a 15 ms crossfade whenever the delay time moves: no pitch wobble.
    void process(float* r, int n, float ms) {
        const float want = (float) (ms * 0.001 * fs);
        if (fade >= 1.f && std::fabs(want - dly[act]) > 0.25f) { dly[1 - act] = want; fade = 0.f; }
        const float fstep = (float) (1.0 / (fs * 0.015));
        for (int i = 0; i < n; ++i) {
            d.push(r[i]);
            if (fade < 1.f) {
                fade = std::min(1.f, fade + fstep);
                r[i] = read(d, dly[act]) * (1.f - fade) + read(d, dly[1 - act]) * fade;
                if (fade >= 1.f) act = 1 - act;
            } else r[i] = read(d, dly[act]);
        }
    }
};

// ------------------------------------------------------------------ Engine
class Engine {
public:
    void prepare(double fs, int /*maxBlock*/) {
        fs_ = fs;
        tubeF_ = fs <= 50000 ? 4 : (fs <= 100000 ? 2 : 1);
        eqF_ = fs <= 100000 ? 2 : 1;
        TubeModule::fsRamp = EqModule::fsRamp = fs;
        tube_.prepare(fs, tubeF_); eq_.prepare(fs, eqF_);
        turbo_.prepare(fs);
        reset();
    }
    void reset() {
        tube_.reset(); eq_.reset(); turbo_.reset();
        cur_ = tgt_; modeCur_ = tgt_.mode; orderCur_ = tgt_.order;
        duck_ = 1; duckPrev_ = 1; duckPending_ = false;
        mtr_ = {0, 0, 0, 0};
        bassF_.reset(); midPrev_ = sidePrev_ = 1;
    }
    int latency() const { return tube_.latency() + eq_.latency(); }
    void setParams(const Params& p) { tgt_ = p; if (first_) { cur_ = p; modeCur_ = p.mode; orderCur_ = p.order; first_ = false; } }
    struct Meters { float inL, inR, outL, outR; };
    Meters takeMeters() { Meters m = mtr_; mtr_ = {0, 0, 0, 0}; return m; }

    void process(float* l, float* r, int n) {
        int pos = 0;
        while (pos < n) {
            const int m = std::min(kSub, n - pos);
            sub(l + pos, r + pos, m);
            pos += m;
        }
    }
private:
    void smooth(int m) {
        const double a = 1.0 - std::exp(-(double) m / (fs_ * 0.006));
        auto sm = [&](float& c, float t) { c += (float) (a * (t - c)); if (std::fabs(c - t) < 1e-6f) c = t; };
        sm(cur_.inG, tgt_.inG); sm(cur_.pent, tgt_.pent); sm(cur_.tri, tgt_.tri); sm(cur_.dens, tgt_.dens);
        sm(cur_.sat, tgt_.sat); sm(cur_.air, tgt_.air); sm(cur_.mix, tgt_.mix); sm(cur_.out, tgt_.out);
        for (int i = 0; i < 6; ++i) { sm(cur_.f[i], tgt_.f[i]); sm(cur_.g[i], tgt_.g[i]); sm(cur_.q[i], tgt_.q[i]); cur_.on[i] = tgt_.on[i]; }
        sm(cur_.hp, tgt_.hp); sm(cur_.lp, tgt_.lp); sm(cur_.esat, tgt_.esat); sm(cur_.eout, tgt_.eout);
        sm(cur_.turbo, tgt_.turbo); sm(cur_.mid, tgt_.mid); sm(cur_.side, tgt_.side); sm(cur_.bass, tgt_.bass);
        cur_.satOn = tgt_.satOn; cur_.alt = tgt_.alt; cur_.satF = tgt_.satF; cur_.cal = tgt_.cal; cur_.x2 = tgt_.x2; cur_.par = tgt_.par;
        cur_.tubeOn = tgt_.tubeOn; cur_.eqOn = tgt_.eqOn;
    }
    void sub(float* l, float* r, int m) {
        smooth(m);
        for (int i = 0; i < m; ++i) {
            mtr_.inL = std::max(mtr_.inL, std::fabs(l[i])); mtr_.inR = std::max(mtr_.inR, std::fabs(r[i]));
        }
        // mode / order changes: fade out, switch, fade in
        if (tgt_.mode != modeCur_ || tgt_.order != orderCur_) duckPending_ = true;
        float duckT = 1.f;
        if (duckPending_) {
            duckT = 0.f;
            if (duck_ <= 0.001f) {
                modeCur_ = tgt_.mode; orderCur_ = tgt_.order; duckPending_ = false; duckT = 1.f;
                tube_.reset(); eq_.reset(); bassF_.reset();
            }
        }
        const float dstep = (float) m / (float) (fs_ * 0.008);
        const float duck1 = duckT > duck_ ? std::min(duckT, duck_ + dstep) : std::max(duckT, duck_ - dstep);

        float a[kSub], b[kSub];
        const int mode = modeCur_;
        if (mode == 0) for (int i = 0; i < m; ++i) { a[i] = 0.5f * (l[i] + r[i]); b[i] = 0; }
        else if (mode == 2) for (int i = 0; i < m; ++i) { a[i] = 0.5f * (l[i] + r[i]); b[i] = 0.5f * (l[i] - r[i]); }
        else for (int i = 0; i < m; ++i) { a[i] = l[i]; b[i] = r[i]; }
        float* io[2] = {a, b};
        const int nch = mode == 0 ? 1 : 2;
        const bool linked = mode == 1;  // Stereo links the level match; Dual Mono and M/S keep channels independent
        for (int s = 0; s < 2; ++s) {
            const bool tubeNow = (s == 0) == (orderCur_ == 0);
            if (tubeNow) tube_.process(io, nch, m, cur_, linked); else eq_.process(io, nch, m, cur_);
        }
        if (mode == 2) {
            const float gm = dbToLin(cur_.mid), gs = dbToLin(cur_.side);
            const bool bm = cur_.bass > 20.5f;
            Biquad hp; design(hp, FT::HP, fs_, bm ? cur_.bass : 4.0, 0.707);
            bassF_.b0 = hp.b0; bassF_.b1 = hp.b1; bassF_.b2 = hp.b2; bassF_.a1 = hp.a1; bassF_.a2 = hp.a2;
            for (int i = 0; i < m; ++i) {
                const float t = (float) (i + 1) / m;
                const float u = midPrev_ + (gm - midPrev_) * t, v = sidePrev_ + (gs - sidePrev_) * t;
                a[i] *= u;
                double sd = b[i] * v;
                const double hs = bassF_.process(sd);
                b[i] = (float) (bm ? hs : sd);
            }
            midPrev_ = gm; sidePrev_ = gs;
            for (int i = 0; i < m; ++i) { const float M = a[i], S = b[i]; a[i] = M + S; b[i] = M - S; }
        } else if (mode == 0) for (int i = 0; i < m; ++i) b[i] = a[i];
        if (mode != 0) turbo_.process(b, m, cur_.turbo);
        for (int i = 0; i < m; ++i) {
            const float t = (float) (i + 1) / m, g = duckPrev_ + (duck1 - duckPrev_) * t;
            float L = a[i] * g, R = b[i] * g;
            if (!std::isfinite(L)) L = 0;
            if (!std::isfinite(R)) R = 0;
            l[i] = L; r[i] = R;
            mtr_.outL = std::max(mtr_.outL, std::fabs(L)); mtr_.outR = std::max(mtr_.outR, std::fabs(R));
        }
        duck_ = duck1; duckPrev_ = duck1;
    }
    double fs_ = 48000; int tubeF_ = 4, eqF_ = 2; bool first_ = true;
    TubeModule tube_; EqModule eq_; Turbo turbo_;
    Params tgt_, cur_; int modeCur_ = 1, orderCur_ = 0;
    float duck_ = 1, duckPrev_ = 1; bool duckPending_ = false;
    Meters mtr_{0, 0, 0, 0};
    Biquad bassF_; float midPrev_ = 1, sidePrev_ = 1;
};

}  // namespace bc

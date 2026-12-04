// Offline tests for the Black Cat core (no JUCE). Run: sh tests/run.sh
#include <chrono>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <random>
#include "blackcat/Display.h"
using namespace bc;

static int fails = 0, checks = 0;
#define CHECK(cond, ...) do { ++checks; if (!(cond)) { ++fails; std::printf("  FAIL line %d: %s  ", __LINE__, #cond); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)
static double db(double x) { return 20.0 * std::log10(std::max(x, 1e-12)); }

static Params neutral() {
    Params p; p.inG = 0; p.pent = 0; p.tri = 0; p.dens = 0; p.sat = 0; p.air = 0; p.mix = 100; p.out = 0; p.satOn = 0; p.cal = 1;
    for (int i = 0; i < 6; ++i) { p.g[i] = 0; p.on[i] = 1; }
    p.hp = 20; p.lp = 20000; p.esat = 0; p.eout = 0; p.turbo = 0; p.mid = 0; p.side = 0; p.bass = 20; p.mode = 1; p.order = 0; p.tubeOn = 1; p.eqOn = 1;
    return p;
}
// run in odd block sizes to exercise the sub-blocking
static void run(Engine& e, std::vector<float>& l, std::vector<float>& r) {
    const int sizes[] = {64, 113, 7, 480, 33, 1};
    size_t pos = 0; int k = 0;
    while (pos < l.size()) {
        const size_t n = std::min<size_t>(sizes[k++ % 6], l.size() - pos);
        e.process(l.data() + pos, r.data() + pos, (int) n);
        pos += n;
    }
}
static void fft(std::vector<std::complex<double>>& a) {
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) { size_t bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap(a[i], a[j]); }
    for (size_t len = 2; len <= n; len <<= 1) {
        const double ang = -2 * kPi / len; std::complex<double> wl(std::cos(ang), std::sin(ang));
        for (size_t i = 0; i < n; i += len) { std::complex<double> w(1); for (size_t j = 0; j < len / 2; ++j) { auto u = a[i + j], v = a[i + j + len / 2] * w; a[i + j] = u + v; a[i + j + len / 2] = u - v; w *= wl; } }
    }
}
static std::vector<double> spectrum(const float* x, size_t n) {  // magnitude per bin, amplitude scaled
    std::vector<std::complex<double>> a(n); for (size_t i = 0; i < n; ++i) a[i] = x[i];
    fft(a); std::vector<double> m(n / 2); for (size_t i = 0; i < n / 2; ++i) m[i] = 2.0 * std::abs(a[i]) / n; return m;
}
static double rms(const float* x, size_t n) { double s = 0; for (size_t i = 0; i < n; ++i) s += (double) x[i] * x[i]; return std::sqrt(s / n); }
static std::vector<float> sine(size_t n, double f, double amp, double fs, double ph = 0) { std::vector<float> v(n); for (size_t i = 0; i < n; ++i) v[i] = (float) (amp * std::sin(2 * kPi * f * i / fs + ph)); return v; }
static const double FS = 48000;

static void testOversampler() {
    std::printf("oversampler\n");
    for (int f : {2, 4}) {
        Oversampler os; os.prepare(f);
        const int N = 2048; std::vector<float> in(N, 0.f), out(N, 0.f);
        in[100] = 1.f;
        for (int p = 0; p < N; p += kSub) { float* hi = os.up(in.data() + p, kSub); os.down(hi, out.data() + p, kSub); }
        int pk = 0; for (int i = 0; i < N; ++i) if (std::fabs(out[i]) > std::fabs(out[pk])) pk = i;
        CHECK(pk - 100 == os.latency(), "factor %d: measured latency %d, reported %d", f, pk - 100, os.latency());
        for (double hz : {100.0, 1000.0, 8000.0, 15000.0}) {
            os.reset(); auto s = sine(8192, hz, 0.5, FS); std::vector<float> o(8192);
            for (int p = 0; p < 8192; p += kSub) { float* hi = os.up(s.data() + p, kSub); os.down(hi, o.data() + p, kSub); }
            const double g = db(rms(o.data() + 4096, 4096) / rms(s.data() + 4096, 4096));
            CHECK(std::fabs(g) < 0.05, "factor %d %.0f Hz passband %.4f dB", f, hz, g);
        }
    }
}
static void testBypassExact() {
    std::printf("neutral settings are an exact delay\n");
    Engine e; e.prepare(FS, 512); Params p = neutral(); e.setParams(p);
    const int N = 48000; std::vector<float> l(N), r(N); std::mt19937 g(1); std::uniform_real_distribution<float> u(-0.8f, 0.8f);
    for (int i = 0; i < N; ++i) { l[i] = u(g); r[i] = u(g); }
    auto l0 = l, r0 = r; run(e, l, r);
    const int L = e.latency(); int bad = 0;
    for (int i = 4000; i < N; ++i) if (l[i] != l0[i - L] || r[i] != r0[i - L]) ++bad;
    CHECK(bad == 0, "%d samples differ from the delayed input (latency %d)", bad, L);
    CHECK(L > 0 && L < 120, "latency %d", L);
    std::printf("  reported latency %d samples (%.2f ms at 48 kHz)\n", L, 1000.0 * L / FS);
}
static void testTubeCharacter() {
    std::printf("each tube has its own character\n");
    const size_t N = 16384; const double f0 = 1000.0 * 0 + 12 * FS / N * 16;  // integer cycles
    auto x = sine(N + 8000, f0, 0.3, FS);
    struct R { double h2, h3; };
    auto meas = [&](float pent, float tri, float sat, int satOn) {
        Engine e; e.prepare(FS, 512); Params p = neutral(); p.pent = pent; p.tri = tri; p.sat = sat; p.satOn = satOn; p.dens = 0; e.setParams(p);
        auto l = x, r = x; run(e, l, r);
        auto m = spectrum(l.data() + 8000, N); const int k = (int) std::lround(f0 * N / FS);
        return R{db(m[2 * k] / m[k]), db(m[3 * k] / m[k])};
    };
    auto pen = meas(6, 0, 0, 0), tri = meas(0, 6, 0, 0), sat = meas(0, 0, 8, 1);
    std::printf("  pentode H2 %.1f dB H3 %.1f dB | triode H2 %.1f dB H3 %.1f dB | 12AX7 H2 %.1f dB H3 %.1f dB\n", pen.h2, pen.h3, tri.h2, tri.h3, sat.h2, sat.h3);
    CHECK(pen.h3 > -60 && pen.h3 > pen.h2 + 15, "pentode must be odd dominated");
    CHECK(tri.h2 > -60 && tri.h2 > tri.h3 + 3, "triode must be even dominated");
    CHECK(sat.h2 > -70 && sat.h3 > -70, "parallel 12AX7 must add both families");
    auto flat = meas(0, 0, 0, 0);
    CHECK(flat.h2 < -100 && flat.h3 < -100, "no drive must be clean: %.1f %.1f", flat.h2, flat.h3);
}
static void testAliasing() {
    std::printf("aliasing (energy not on a harmonic of a 9 kHz sine, relative to the fundamental)\n");
    const size_t N = 16384, W = 150000; const double f0 = 3072 * FS / N;  // 9 kHz, whole cycles
    auto x = sine(N + W, f0, 0.5, FS);
    struct Sc { float pent, tri, dens, sat; int satOn, alt; const char* name; double maxAud; } sc[] = {
        {4, 3, 30, 0, 0, 0, "default", -100}, {6, 4, 40, 0, 0, 0, "driven", -95}, {8, 6, 60, 5, 1, 0, "hard", -75}, {10, 10, 100, 10, 1, 1, "maximum", -55}};
    for (auto& q : sc) {
        Engine e; e.prepare(FS, 512); Params p = neutral(); p.pent = q.pent; p.tri = q.tri; p.dens = q.dens; p.sat = q.sat; p.satOn = q.satOn; p.alt = q.alt; e.setParams(p);
        auto l = x, r = x; run(e, l, r);
        auto m = spectrum(l.data() + W, N); const int k = 3072;
        double aud = 0, tot = 0;
        for (size_t i = 1; i < m.size(); ++i) {
            bool harm = false; for (int h = 1; h * k < (int) m.size(); ++h) if (std::abs((int) i - h * k) <= 2) harm = true;
            if (harm) continue;
            tot += m[i] * m[i];
            if (i * FS / N < 16000) aud += m[i] * m[i];
        }
        const double a1 = 10 * std::log10(std::max(aud, 1e-30) / (m[k] * m[k])), a2 = 10 * std::log10(std::max(tot, 1e-30) / (m[k] * m[k]));
        std::printf("  %-8s below 16 kHz %.1f dB, whole band %.1f dB\n", q.name, a1, a2);
        CHECK(a1 < q.maxAud, "%s alias %.1f dB", q.name, a1);
    }
}
static void testEq() {
    std::printf("eq response\n");
    auto gain = [&](Params p, double hz, double amp) {
        Engine e; e.prepare(FS, 512); e.setParams(p);
        auto s = sine(30000, hz, amp, FS); auto l = s, r = s; run(e, l, r);
        return db(rms(l.data() + 20000, 8000) / rms(s.data() + 20000, 8000));
    };
    Params p = neutral(); p.g[1] = 6; p.f[1] = 1000;
    double g = gain(p, 1000, 0.02); std::printf("  B2 +6 dB at 1 kHz reads %.2f dB\n", g); CHECK(std::fabs(g - 6.0) < 0.3, "boost %.2f", g);
    g = gain(p, 100, 0.02); CHECK(std::fabs(g) < 0.7, "far from band %.2f", g);
    { double dd = eqResponseDb(p, FS, 1000); CHECK(std::fabs(dd - 6.0) < 0.05 && std::fabs(eqResponseDb(p, FS, 100) - g) < 0.3, "curve %.2f", dd); }
    p = neutral(); p.g[4] = -6; p.f[4] = 2500; g = gain(p, 2500, 0.2); std::printf("  C2 -6 dB at 2.5 kHz reads %.2f dB\n", g); CHECK(std::fabs(g + 6.0) < 0.2, "cut %.2f", g);
    p = neutral(); p.hp = 100; g = gain(p, 50, 0.2); std::printf("  HP 100 Hz at 50 Hz reads %.2f dB\n", g); CHECK(std::fabs(g + 12.3) < 0.7, "hp %.2f", g);
    p = neutral(); p.lp = 5000; g = gain(p, 10000, 0.2); std::printf("  LP 5 kHz at 10 kHz reads %.2f dB\n", g); CHECK(std::fabs(g + 12.3) < 1.0, "lp %.2f", g);
    p = neutral(); p.x2 = 0; p.g[0] = 16; p.f[0] = 1000; double g8 = gain(p, 1000, 0.01); p.x2 = 1; double g16 = gain(p, 1000, 0.01);
    std::printf("  1X limits +16 to %.1f dB, 2X reads %.1f dB\n", g8, g16); CHECK(g8 < 8.6 && g16 > 14.0, "range");
}
static void testEqColor() {
    std::printf("eq color (E-SAT) with flat bands\n");
    const size_t N = 16384; const double f0 = 336 * FS / N;  // about 984 Hz
    auto x = sine(N + 12000, f0, 0.5, FS);
    auto h = [&](float esat) {
        Engine e; e.prepare(FS, 512); Params p = neutral(); p.esat = esat; e.setParams(p);
        auto l = x, r = x; run(e, l, r); auto m = spectrum(l.data() + 12000, N); const int k = 336;
        return std::make_pair(db(m[2 * k] / m[k]), db(m[3 * k] / m[k]));
    };
    auto off = h(0), on = h(10), mid = h(4);
    std::printf("  E-SAT 0: H2 %.1f H3 %.1f | E-SAT 4: H2 %.1f H3 %.1f | E-SAT 10: H2 %.1f H3 %.1f dB\n", off.first, off.second, mid.first, mid.second, on.first, on.second);
    CHECK(off.first < -100 && off.second < -100, "E-SAT 0 must be clean");
    CHECK(on.first > -50 && on.second > -60, "E-SAT 10 must color");
    CHECK(mid.first < on.first - 3 && mid.first > off.first + 20, "E-SAT must scale");
}
static void testLevelMatch() {
    std::printf("level match (wet 100%%)\n");
    std::mt19937 g(2); std::normal_distribution<float> nd(0.f, 1.f);
    const size_t N = FS * 5;
    for (int kind = 0; kind < 3; ++kind) {
        std::vector<float> x(N); float lp = 0;
        for (size_t i = 0; i < N; ++i) {
            float w = nd(g);
            if (kind == 0) x[i] = 0.2f * w;
            else if (kind == 1) { lp += 0.01f * (w - lp); x[i] = 4.f * lp; }
            else x[i] = (float) (0.5 * std::sin(2 * kPi * 100 * i / FS));
        }
        Engine e; e.prepare(FS, 512); Params p = neutral(); p.pent = 6; p.tri = 5; p.dens = 50; e.setParams(p);
        auto l = x, r = x; run(e, l, r);
        const double d = db(rms(l.data() + N - 48000, 48000) / rms(x.data() + N - 48000, 48000));
        std::printf("  material %d: output vs input %.2f dB\n", kind, d);
        CHECK(std::fabs(d) < 1.0, "material %d level drift %.2f dB", kind, d);
    }
}
static void testRobust() {
    std::printf("random abuse: no NaN, bounded\n");
    std::mt19937 g(3); std::uniform_real_distribution<float> u(0.f, 1.f), un(-1.f, 1.f);
    for (double fs : {44100.0, 48000.0, 96000.0, 192000.0}) {
        Engine e; e.prepare(fs, 512); Params p = neutral(); e.setParams(p);
        bool bad = false; float peak = 0;
        for (int blk = 0; blk < 800; ++blk) {
            p.inG = -12 + 24 * u(g); p.pent = 10 * u(g); p.tri = 10 * u(g); p.dens = 100 * u(g); p.sat = 10 * u(g); p.air = 100 * u(g); p.mix = 100 * u(g); p.out = -12 + 24 * u(g);
            p.satOn = g() % 2; p.alt = g() % 2; p.satF = g() % 3; p.cal = g() % 3;
            for (int i = 0; i < 6; ++i) { p.f[i] = 20 * std::pow(1000.f, u(g)); p.q[i] = 0.3f + 2.7f * u(g); p.on[i] = g() % 4 != 0; p.g[i] = (i < 3 ? 1 : -1) * 16 * u(g); }
            p.hp = 20 + 380 * u(g) * (g() % 2); p.lp = 20000 - 18000 * u(g) * (g() % 2); p.esat = 10 * u(g); p.x2 = g() % 2; p.par = g() % 2; p.eout = -12 + 24 * u(g);
            p.turbo = 12 * u(g); p.mid = -12 + 24 * u(g); p.side = -12 + 24 * u(g); p.bass = 20 + 280 * u(g); p.mode = g() % 4; p.order = g() % 2; p.tubeOn = g() % 4 != 0; p.eqOn = g() % 4 != 0;
            e.setParams(p);
            std::vector<float> l(256), r(256); for (int i = 0; i < 256; ++i) { l[i] = 3.f * un(g); r[i] = 3.f * un(g); }
            e.process(l.data(), r.data(), 256);
            for (int i = 0; i < 256; ++i) { if (!std::isfinite(l[i]) || !std::isfinite(r[i])) bad = true; peak = std::max(peak, std::max(std::fabs(l[i]), std::fabs(r[i]))); }
        }
        CHECK(!bad, "NaN or Inf at %.0f Hz", fs);
        CHECK(peak < 100.f, "peak %.1f at %.0f Hz", peak, fs);
        std::printf("  %.0f Hz ok, peak %.1f, latency %d\n", fs, peak, e.latency());
    }
}
static void testKnobToSound() {
    std::printf("knob to sound time\n");
    Engine e; e.prepare(FS, 512); Params p = neutral(); e.setParams(p);
    auto s = sine(20000, 440, 0.3, FS, 1.0); std::vector<float> ref = s, l = s, r = s;
    { Engine e2; e2.prepare(FS, 512); e2.setParams(p); auto a = s, b = s; run(e2, a, b); ref = a; }
    const int at = 9600;  // multiple of 32
    std::vector<float> l1(l.begin(), l.begin() + at), r1(r.begin(), r.begin() + at); e.process(l1.data(), r1.data(), at);
    p.out = 12; e.setParams(p);
    std::vector<float> l2(l.begin() + at, l.end()), r2(r.begin() + at, r.end()); e.process(l2.data(), r2.data(), (int) l2.size());
    int first = -1; for (size_t i = 0; i < l2.size(); ++i) if (std::fabs(l2[i] - ref[at + i]) > 1e-4f) { first = (int) i; break; }
    std::printf("  output starts to change %d samples after the block that carries the new value (modules downstream add their own latency)\n", first);
    CHECK(first >= 0 && first <= kSub + e.latency(), "first change at %d", first);
}
static void testClick() {
    std::printf("no click when a drive knob jumps\n");
    Engine e; e.prepare(FS, 512); Params p = neutral(); p.pent = 0; e.setParams(p);
    const size_t N = 48000; auto x = sine(N, 220, 0.5, FS); auto l = x, r = x;
    std::vector<float> a(l.begin(), l.begin() + 24000), b(r.begin(), r.begin() + 24000); e.process(a.data(), b.data(), 24000);
    p.pent = 10; e.setParams(p);
    std::vector<float> c(l.begin() + 24000, l.end()), d(r.begin() + 24000, r.end()); e.process(c.data(), d.data(), 24000);
    auto hf = [&](const float* y, size_t n) { double s = 0, pv = 0, pv2 = 0; for (size_t i = 0; i < n; ++i) { const double v = y[i] - 2 * pv + pv2; s += v * v; pv2 = pv; pv = y[i]; } return s; };
    double ev = 0, steady = 0;
    const size_t w = 1200;
    ev = hf(c.data(), w); steady = hf(c.data() + 20000, w);
    std::printf("  second-difference energy at the jump %.4f vs steady %.4f\n", ev, steady);
    CHECK(ev < 3.0 * steady + 1e-4, "click energy %.4f steady %.4f", ev, steady);
}
static void testMs() {
    std::printf("mid/side\n");
    std::mt19937 g(5); std::normal_distribution<float> nd(0.f, 0.2f);
    const size_t N = 48000; std::vector<float> n1(N); for (auto& v : n1) v = nd(g);
    // side only
    Params p = neutral(); p.mode = 2; p.side = -12; Engine e; e.prepare(FS, 512); e.setParams(p);
    std::vector<float> l = n1, r(N); for (size_t i = 0; i < N; ++i) r[i] = -n1[i];
    run(e, l, r);
    const double d = db(rms(l.data() + 20000, 20000) / rms(n1.data() + 20000, 20000));
    std::printf("  side only input, side -12 dB: output %.2f dB\n", d); CHECK(std::fabs(d + 12) < 0.3, "side trim %.2f", d);
    { double e2s = 0; for (size_t i = 20000; i < N; ++i) { const double v = l[i] + r[i]; e2s += v * v; } CHECK(std::sqrt(e2s / 28000) < 1e-6, "side only must come out as L = -R"); }
    // mid only unaffected
    Engine e2; e2.prepare(FS, 512); e2.setParams(p); l = n1; r = n1; run(e2, l, r);
    const double dm = db(rms(l.data() + 20000, 20000) / rms(n1.data() + 20000, 20000));
    CHECK(std::fabs(dm) < 0.05, "mid changed %.3f dB", dm);
    { double e2s = 0; for (size_t i = 20000; i < N; ++i) { const double v = l[i] - r[i]; e2s += v * v; } CHECK(std::sqrt(e2s / 28000) < 1e-6, "mid only must come out as L = R"); }
    // bass mono
    p = neutral(); p.mode = 2; p.bass = 200; Engine e3; e3.prepare(FS, 512); e3.setParams(p);
    auto s = sine(N, 60, 0.4, FS); l = s; for (size_t i = 0; i < N; ++i) r[i] = -s[i]; run(e3, l, r);
    const double db60 = db(rms(l.data() + 20000, 20000) / rms(s.data() + 20000, 20000));
    std::printf("  bass mono 200 Hz on a 60 Hz side signal: %.1f dB\n", db60); CHECK(db60 < -15, "bass mono %.1f", db60);
    auto s2 = sine(N, 2000, 0.4, FS); l = s2; for (size_t i = 0; i < N; ++i) r[i] = -s2[i]; Engine e4; e4.prepare(FS, 512); e4.setParams(p); run(e4, l, r);
    CHECK(std::fabs(db(rms(l.data() + 20000, 20000) / rms(s2.data() + 20000, 20000))) < 0.3, "bass mono must leave highs alone");
    // mono mode folds to the centre
    p = neutral(); p.mode = 0; Engine e5; e5.prepare(FS, 512); e5.setParams(p); l = n1; for (size_t i = 0; i < N; ++i) r[i] = -n1[i]; run(e5, l, r);
    CHECK(rms(l.data() + 20000, 20000) < 1e-6 && rms(r.data() + 20000, 20000) < 1e-6, "mono mode with out-of-phase input must be silent");
}
static void testTurbo() {
    std::printf("stereo turbo\n");
    std::mt19937 g(6); std::normal_distribution<float> nd(0.f, 0.2f);
    const size_t N = 48000; std::vector<float> n1(N); for (auto& v : n1) v = nd(g);
    Params p = neutral(); p.turbo = 5; Engine e; e.prepare(FS, 512); e.setParams(p);
    auto l = n1, r = n1; run(e, l, r);
    int best = 0; double bv = -1;
    for (int lag = 0; lag < 600; ++lag) { double s = 0; for (size_t i = 20000; i < 40000; ++i) s += (double) l[i - lag] * r[i]; if (s > bv) { bv = s; best = lag; } }
    std::printf("  right channel lags left by %d samples (5 ms = %d)\n", best, (int) std::lround(5 * FS / 1000));
    CHECK(std::abs(best - (int) std::lround(5 * FS / 1000)) <= 1, "turbo lag %d", best);
    // moving the knob must not click
    Engine e2; e2.prepare(FS, 512); p.turbo = 0; e2.setParams(p);
    auto s = sine(N, 300, 0.5, FS); l = s; r = s; std::vector<float> a(l.begin(), l.begin() + 20000), b(r.begin(), r.begin() + 20000); e2.process(a.data(), b.data(), 20000);
    p.turbo = 9; e2.setParams(p); std::vector<float> c(l.begin() + 20000, l.end()), d(r.begin() + 20000, r.end()); e2.process(c.data(), d.data(), (int) c.size());
    double mx = 0; for (size_t i = 1; i < d.size(); ++i) mx = std::max(mx, (double) std::fabs(d[i] - d[i - 1]));
    CHECK(mx < 0.08, "turbo move click %.3f", mx);
}
static void testModeAndOrderSwitch() {
    std::printf("mode and order switches\n");
    Engine e; e.prepare(FS, 512); Params p = neutral(); p.pent = 5; p.tri = 4; p.g[0] = 4; e.setParams(p);
    auto s = sine(96000, 330, 0.5, FS); double mx = 0;
    for (int blk = 0; blk < 150; ++blk) {
        if (blk % 15 == 5) { p.order ^= 1; e.setParams(p); }
        if (blk % 15 == 10) { p.mode = (p.mode + 1) % 4; e.setParams(p); }
        std::vector<float> l(s.begin() + blk * 640, s.begin() + blk * 640 + 640), r = l; e.process(l.data(), r.data(), 640);
        double pv = 0; for (int i = 0; i < 640; ++i) { mx = std::max(mx, std::fabs(l[i] - pv)); pv = l[i]; }
    }
    Engine eb; eb.prepare(FS, 512); Params pb = neutral(); pb.pent = 5; pb.tri = 4; pb.g[0] = 4; eb.setParams(pb); double base = 0;
    for (int blk = 0; blk < 150; ++blk) { std::vector<float> l(s.begin() + blk * 640, s.begin() + blk * 640 + 640), r = l; eb.process(l.data(), r.data(), 640); double pv = 0; for (int i = 0; i < 640; ++i) { if (blk > 20) base = std::max(base, std::fabs(l[i] - pv)); pv = l[i]; } }
    std::printf("  largest sample step during switches %.3f, without switching %.3f\n", mx, base);
    CHECK(mx < base * 1.6 + 0.05, "switch click %.3f vs %.3f", mx, base);
}
static void testCpu() {
    std::printf("cpu (this build)\n");
    Engine e; e.prepare(FS, 512); Params p = neutral(); p.pent = 6; p.tri = 5; p.sat = 6; p.satOn = 1; p.esat = 8; for (int i = 0; i < 3; ++i) p.g[i] = 4; for (int i = 3; i < 6; ++i) p.g[i] = -3; e.setParams(p);
    std::vector<float> l(48000 * 10, 0.1f), r = l; for (size_t i = 0; i < l.size(); ++i) l[i] = r[i] = (float) (0.3 * std::sin(i * 0.05));
    auto t0 = std::chrono::steady_clock::now(); run(e, l, r);
    const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::printf("  10 s of stereo took %.2f s (%.1f %% of one core)\n", s, s * 10.0);
}
int main(int argc, char** argv) {
    testOversampler(); testBypassExact(); testTubeCharacter(); testAliasing(); testEq(); testEqColor(); testLevelMatch(); testRobust();
    testKnobToSound(); testClick(); testMs(); testTurbo(); testModeAndOrderSwitch();
    if (argc > 1 && std::string(argv[1]) == "cpu") testCpu();
    std::printf("\n%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}

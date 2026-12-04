// Display helpers shared by the editor and the tests: static tube curve, harmonics and EQ response.
#pragma once
#include <complex>
#include "Core.h"

namespace bc {

// One tube section (pentode, triode, parallel 12AX7 over the whole band) without oversampling, for drawing.
inline double tubeStage(const TubeCoef& c, double x) {
    const double y1 = c.g1 > 1e-4 ? std::tanh(c.g1 * x) / c.g1 : x;
    double y2 = c.g2 > 1e-4 ? (std::tanh(c.g2 * y1 + c.b) - c.tb) / (c.g2 * (1 - c.tb * c.tb)) : y1;
    if (c.satActive) {
        const double ys = (std::tanh(c.dA * x + c.bA) - c.tbA) / (c.dA * (1 - c.tbA * c.tbA));
        y2 += c.satGain * ys;
    }
    return y2;
}
// Output level in dB for an input level in dB (input gain included).
inline double tubeCurveDb(const Params& p, double inDb) {
    const TubeCoef c = makeTubeCoef(p);
    const double a = std::pow(10.0, (inDb + p.inG) / 20.0);
    return 20.0 * std::log10(std::max(std::fabs(tubeStage(c, a)), 1e-4));
}
// Levels of harmonics 2..9 in dB relative to the fundamental for a sine at amplitude dB (input gain included).
inline void tubeHarmonicsDb(const Params& p, double inDb, double out[8]) {
    const TubeCoef c = makeTubeCoef(p);
    const int N = 192; double ys[N];
    const double A = std::pow(10.0, (inDb + p.inG) / 20.0);
    for (int n = 0; n < N; ++n) ys[n] = tubeStage(c, A * std::sin(2 * kPi * n / N));
    double mag[10];
    for (int k = 1; k <= 9; ++k) {
        double re = 0, im = 0;
        for (int q = 0; q < N; ++q) { re += ys[q] * std::cos(2 * kPi * k * q / N); im += ys[q] * std::sin(2 * kPi * k * q / N); }
        mag[k] = 2.0 / N * std::sqrt(re * re + im * im);
    }
    for (int k = 2; k <= 9; ++k) out[k - 2] = 20.0 * std::log10(mag[k] / std::max(mag[1], 1e-9) + 1e-9);
}
inline std::complex<double> biquadH(const Biquad& b, double w) {
    const std::complex<double> z1 = std::polar(1.0, -w), z2 = std::polar(1.0, -2 * w);
    return (b.b0 + b.b1 * z1 + b.b2 * z2) / (1.0 + b.a1 * z1 + b.a2 * z2);
}
// Small-signal magnitude of the whole EQ in dB at frequency f, for the curve on screen.
inline double eqResponseDb(const Params& p, double fs, double f) {
    if (!p.eqOn) return 0.0;
    const double w = 2 * kPi * f / fs, rng = p.x2 ? 16.0 : 8.0;
    std::complex<double> series(1.0, 0.0), par(1.0, 0.0);
    for (int i = 0; i < 3; ++i) {
        const double gb = p.on[i] ? clampd(p.g[i], 0.0, rng) : 0.0, k = std::pow(10.0, gb / 20.0) - 1.0;
        Biquad bp; design(bp, FT::BP, fs, p.f[i], p.q[i]);
        const auto h = biquadH(bp, w);
        series *= 1.0 + k * h; par += k * h;
    }
    for (int i = 0; i < 3; ++i) {
        const double gc = p.on[i + 3] ? clampd(p.g[i + 3], -rng, 0.0) : 0.0;
        Biquad pk; design(pk, FT::PEAK, fs, p.f[i + 3], p.q[i + 3], gc);
        const auto h = biquadH(pk, w);
        series *= h; par += h - 1.0;
    }
    std::complex<double> h = p.par ? par : series;
    Biquad hp, lp;
    if (p.hp > 20.5f) { design(hp, FT::HP, fs, p.hp, 0.707); h *= biquadH(hp, w); }
    if (p.lp < 19900.f) { design(lp, FT::LP, fs, p.lp, 0.707); h *= biquadH(lp, w); }
    return 20.0 * std::log10(std::max(std::abs(h), 1e-6));
}

}  // namespace bc

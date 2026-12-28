#pragma once
#include "Engine.h"
using Curve = std::array<float, kBands>;

inline void centre (Curve& c) { float m = 0; for (int i = 1; i < 19; ++i) m += c[(size_t) i] / 18.0f; for (auto& x : c) x -= m; }

// Third-octave balance of the parts where something is actually playing. Level is removed.
inline bool balanceOf (const float* x, int n, double sr, Curve& out)
{
    constexpr int order = 13, N = 1 << order; if (n < N) return false;
    juce::dsp::FFT fft (order); juce::dsp::WindowingFunction<float> win ((size_t) N, juce::dsp::WindowingFunction<float>::hann, false);
    std::vector<double> lv; for (int o = 0; o + N <= n; o += N / 2) { double e = 0; for (int i = 0; i < N; ++i) e += (double) x[o + i] * x[o + i]; lv.push_back (e); }
    const double top = *std::max_element (lv.begin(), lv.end()); if (top < 1e-6) return false;
    std::vector<double> acc ((size_t) N / 2, 0.0); std::vector<float> t ((size_t) N * 2);
    for (size_t h = 0; h < lv.size(); ++h)
    {
        if (lv[h] < top * 0.003) continue;
        std::fill (t.begin(), t.end(), 0.0f); std::copy_n (x + (int) h * N / 2, N, t.begin()); win.multiplyWithWindowingTable (t.data(), (size_t) N); fft.performFrequencyOnlyForwardTransform (t.data());
        for (size_t i = 0; i < acc.size(); ++i) acc[i] += (double) t[i] * t[i] / lv[h];
    }
    for (int b = 0; b < kBands; ++b)
    {
        const double lo = bandHz (b) / 1.1225, hi = bandHz (b) * 1.1225; double e = 1e-12;
        for (size_t i = 1; i < acc.size(); ++i) { const double f = (double) i * sr / N; if (f >= lo && f < hi) e += acc[i]; }
        out[(size_t) b] = (float) (10 * std::log10 (e));
    }
    centre (out); return true;
}

// Difference between a goal and the current sound, smoothed so single notes do not carve notches, and kept within
// +-14 dB (+8 dB in the top octave, where a cabinet has little left to boost except hiss).
inline Curve curveFor (const Curve& goal, const Curve& now)
{
    Curve d, s; for (size_t i = 0; i < kBands; ++i) d[i] = goal[i] - now[i];
    for (int i = 0; i < kBands; ++i) { float a = 0, w = 0; for (int k = -1; k <= 1; ++k) if (i + k >= 0 && i + k < kBands) { const float g = k == 0 ? 2.0f : 1.0f; a += g * d[(size_t) (i + k)]; w += g; } s[(size_t) i] = juce::jlimit (-14.0f, bandHz (i) > 6000 ? 8.0f : 14.0f, a / w); }
    return s;
}

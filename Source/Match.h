#pragma once
#include "Engine.h"
#include <juce_audio_formats/juce_audio_formats.h>
using Curve = std::array<float, kBands>;

inline void centre (Curve& c) { float m = 0; for (int i = 1; i < 19; ++i) m += c[(size_t) i] / 18.0f; for (auto& x : c) x -= m; }

// Third-octave balance of the parts where something is actually playing. Level is removed.
inline bool balanceOf (const float* x, int n, double sr, Curve& out, double quietest = 0.003)
{
    constexpr int order = 13, N = 1 << order; if (n < N) return false;
    juce::dsp::FFT fft (order); juce::dsp::WindowingFunction<float> win ((size_t) N, juce::dsp::WindowingFunction<float>::hann, false);
    std::vector<double> lv; for (int o = 0; o + N <= n; o += N / 2) { double e = 0; for (int i = 0; i < N; ++i) e += (double) x[o + i] * x[o + i]; lv.push_back (e); }
    const double top = *std::max_element (lv.begin(), lv.end()); if (top < 1e-6) return false;
    std::vector<double> acc ((size_t) N / 2, 0.0); std::vector<float> t ((size_t) N * 2);
    for (size_t h = 0; h < lv.size(); ++h)
    {
        if (lv[h] < top * quietest) continue;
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

// What the ear judges as level: deep bass counts for little, the bite range for more.
inline std::vector<float> earWeighted (const float* x, int n, double sr) { Biquad h, s; h.hp (sr, 150, 0.7); s.shelf (sr, 1500, 4, true); std::vector<float> y ((size_t) n); for (int i = 0; i < n; ++i) y[(size_t) i] = (float) s (h (x[i])); return y; }
inline double loudnessDb (const float* x, int n, double sr) { double e = 1e-14; for (auto v : earWeighted (x, n, sr)) e += (double) v * v; return 10 * std::log10 (e / juce::jmax (1, n)); }

// Guitar balance from a whole song. Rhythm guitars recorded twice sit left and right while drums, bass and voice sit in the
// middle, so left minus right is mostly guitar. A clip with little at the sides is taken as it is.
struct SongBalance { bool ok = false, sides = false; Curve balance {}; };
inline SongBalance guitarFromSong (const juce::File& f, const std::atomic<bool>* cancel = nullptr)
{
    SongBalance r; juce::AudioFormatManager fm; fm.registerBasicFormats(); std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (f)); if (rd == nullptr || rd->sampleRate < 8000) return r;
    const int total = (int) juce::jmin (rd->lengthInSamples, (juce::int64) (rd->sampleRate * 480)), step = 1 << 16; std::vector<float> mid, side; mid.reserve ((size_t) total); double em = 1e-12, es = 1e-12; juce::AudioBuffer<float> b (2, step);
    for (int o = 0; o < total; o += step)
    {
        if (cancel != nullptr && *cancel) return r; const int n = juce::jmin (step, total - o); b.clear(); if (! rd->read (&b, 0, n, o, true, true)) break; const float* L = b.getReadPointer (0); const float* R = b.getReadPointer (rd->numChannels > 1 ? 1 : 0);
        for (int i = 0; i < n; ++i) { const float m = 0.5f * (L[i] + R[i]), s = 0.5f * (L[i] - R[i]); if (! std::isfinite (m) || ! std::isfinite (s)) continue; em += (double) m * m; es += (double) s * s; mid.push_back (m); side.push_back (s); }
    }
    r.sides = 10 * std::log10 (es / em) > -14; const auto& x = r.sides ? side : mid; r.ok = balanceOf (x.data(), (int) x.size(), rd->sampleRate, r.balance, x.size() > rd->sampleRate * 45 ? 0.06 : 0.003); return r;
}

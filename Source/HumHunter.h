#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

// Listens to the clean guitar and finds steady tones that are there while nobody is playing: mains hum and its
// harmonics, lighting whine, and (optionally) a microphonic squeal. The audio thread only copies samples in and
// reads the results; the analysis runs elsewhere.
class HumHunter
{
public:
    static constexpr int slots = 12;
    std::array<std::atomic<float>, slots> freq {}, depth {};      // depth in dB of cut, 0 = unused
    std::atomic<bool> idle { false };

    void prepare (double sampleRate)
    {
        sr = sampleRate; order = sr < 50000 ? 15 : sr < 100000 ? 16 : 17; N = 1 << order;
        fft = std::make_unique<juce::dsp::FFT> (order);
        ring = std::vector<std::atomic<float>> ((size_t) N * 2); for (auto& r : ring) r = 0;
        win.resize ((size_t) N); for (int i = 0; i < N; ++i) win[(size_t) i] = (float) (0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * i / N));
        x.assign ((size_t) N, 0); work.assign ((size_t) N * 2, 0); mag.assign ((size_t) N / 2, 0); near.reserve (256);
        written = 0; lastRun = 0; clear();
    }
    void clear() { for (int i = 0; i < slots; ++i) { depth[(size_t) i] = 0; freq[(size_t) i] = 0; seen[i] = 0; missed[i] = 0; isSqueal[i] = false; } nPending = 0; }

    void push (const float* in, int n) noexcept                    // audio thread
    {
        auto w = written.load (std::memory_order_relaxed);
        for (int i = 0; i < n; ++i) ring[(size_t) ((w + i) & (2 * N - 1))].store (in[i], std::memory_order_relaxed);
        written.store (w + n, std::memory_order_release);
    }
    bool due() const { const auto w = written.load (std::memory_order_acquire); return w >= N && w - lastRun >= (juce::int64) (sr * 0.25); }

    void analyse (float gateThresholdDb, bool squeal)              // background thread, or inline when rendering offline
    {
        const auto w = written.load (std::memory_order_acquire); lastRun = w;
        for (int i = 0; i < N; ++i) x[(size_t) i] = ring[(size_t) ((w - N + i) & (2 * N - 1))].load (std::memory_order_relaxed);

        // Steady? A plucked string always dies away, even a sustained one. Hum does not.
        constexpr int F = 12; const int L = N / F; double lv[F], lo = 999, hi = -999, mean = 0;
        for (int f = 0; f < F; ++f) { double e = 1e-14; for (int i = 0; i < L; ++i) { const double v = x[(size_t) (f * L + i)]; e += v * v; } lv[f] = 10 * std::log10 (e / L); lo = juce::jmin (lo, lv[f]); hi = juce::jmax (hi, lv[f]); mean += lv[f] / F; }
        const double drift = std::abs ((lv[0] + lv[1] + lv[2] + lv[3]) - (lv[8] + lv[9] + lv[10] + lv[11])) / 4;
        const bool steady = hi - lo < 2.5 && drift < 0.45, quiet = mean < juce::jmax (-38.0, gateThresholdDb + 12.0);
        idle = steady && quiet;
        if (! steady || (! quiet && ! squeal)) { nPending = 0; age (false); return; }

        std::fill (work.begin(), work.end(), 0.0f); for (int i = 0; i < N; ++i) work[(size_t) i] = x[(size_t) i] * win[(size_t) i];
        fft->performFrequencyOnlyForwardTransform (work.data(), true);
        double total = 1e-20; for (int i = 0; i < N / 2; ++i) { const float m = work[(size_t) i] * 4.0f / (float) N; mag[(size_t) i] = m; total += (double) m * m; }

        const int b0 = (int) (40 * N / sr), b1 = juce::jmin (N / 2 - 3, (int) (9000 * N / sr)); nFound = 0;
        for (int b = juce::jmax (3, b0); b < b1; ++b)
        {
            const float m = mag[(size_t) b]; if (m < 1.8e-4f || m < mag[(size_t) b - 1] || m <= mag[(size_t) b + 1] || m < mag[(size_t) b - 2] || m < mag[(size_t) b + 2]) continue;   // -75 dBFS: weaker lines are left to the gate, notching them all costs tone
            near.clear(); for (int k = juce::jmax (2, b - 60); k <= juce::jmin (N / 2 - 1, b + 60); ++k) if (std::abs (k - b) > 4) near.push_back (mag[(size_t) k]);
            std::nth_element (near.begin(), near.begin() + (std::ptrdiff_t) near.size() / 2, near.end());
            const double over = 20 * std::log10 (m / (near[near.size() / 2] + 1e-9)); if (over < 14) continue;
            const double A = std::log (mag[(size_t) b - 1] + 1e-12), B = std::log (m), C = std::log (mag[(size_t) b + 1] + 1e-12), off = juce::jlimit (-0.5, 0.5, 0.5 * (A - C) / (A - 2 * B + C - 1e-12)), hz = (b + off) * sr / N;
            if (! quiet)      // loud and steady: only a lone high tone counts as a squeal, never a held note or chord
            {
                double line = 0; for (int k = -3; k <= 3; ++k) line += (double) mag[(size_t) (b + k)] * mag[(size_t) (b + k)];
                if (hz < 700 || line < 0.85 * total) continue;
            }
            Tone t { (float) hz, m, (float) juce::jlimit (8.0, 36.0, over + 2) }; int at = nFound < slots ? nFound++ : slots; for (; at > 0 && found[at - 1].level < m; --at) if (at < slots) found[at] = found[at - 1]; if (at < slots) found[at] = t;
        }

        // A tone must turn up in two looks running before it is touched.
        age (true);
        for (int s = 0; s < slots; ++s) if (depth[(size_t) s] > 0 && ! isSqueal[s])      // a hand on the strings makes the hum quieter, not gone: keep the notch while any trace is left
        {
            const int b = juce::jlimit (3, N / 2 - 70, juce::roundToInt (freq[(size_t) s] * N / sr)); float m = 0; for (int k = b - 2; k <= b + 2; ++k) m = juce::jmax (m, mag[(size_t) k]);
            near.clear(); for (int k = juce::jmax (2, b - 60); k <= b + 60; ++k) if (std::abs (k - b) > 4) near.push_back (mag[(size_t) k]);
            std::nth_element (near.begin(), near.begin() + (std::ptrdiff_t) near.size() / 2, near.end()); if (m > 5.0e-6f && m > 2 * near[near.size() / 2]) missed[s] = 0;
        }
        for (int i = 0; i < nFound; ++i)
        {
            const auto& t = found[i]; int s = slotFor (t.hz);
            if (s >= 0) { seen[s] = 1; missed[s] = 0; freq[(size_t) s] = t.hz; depth[(size_t) s] = juce::jmax (t.cut, depth[(size_t) s].load() - 0.05f); continue; }
            bool twice = false; for (int k = 0; k < nPending; ++k) twice = twice || std::abs (pending[k].hz - t.hz) < juce::jmax (0.8f, t.hz * 0.004f);
            if (! twice) continue;
            for (s = 0; s < slots && depth[(size_t) s] > 0; ++s) {} if (s == slots) continue;
            freq[(size_t) s] = t.hz; depth[(size_t) s] = t.cut; missed[s] = 0; isSqueal[s] = ! quiet;
        }
        for (int i = 0; i < nFound; ++i) pending[i] = found[i]; nPending = nFound;
    }

private:
    struct Tone { float hz = 0, level = 0, cut = 0; };
    int slotFor (float hz) const { for (int s = 0; s < slots; ++s) if (depth[(size_t) s] > 0 && std::abs (freq[(size_t) s] - hz) < juce::jmax (0.8f, hz * 0.004f)) return s; return -1; }
    // Hum notches are only let go after two seconds of silence without the hum. Squeal notches time out on their own.
    void age (bool looking) { for (int s = 0; s < slots; ++s) if (depth[(size_t) s] > 0 && (looking || isSqueal[s]) && ++missed[s] > (isSqueal[s] ? 16 : 8)) depth[(size_t) s] = 0; }

    double sr = 48000; int order = 15, N = 1 << 15; std::unique_ptr<juce::dsp::FFT> fft; std::vector<std::atomic<float>> ring; std::atomic<juce::int64> written { 0 }; juce::int64 lastRun = 0;
    std::vector<float> win, x, work, mag, near; Tone found[slots], pending[slots]; int nFound = 0, nPending = 0, seen[slots] {}, missed[slots] {}; bool isSqueal[slots] {};
};

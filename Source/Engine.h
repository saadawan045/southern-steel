#pragma once
#include <juce_dsp/juce_dsp.h>
#include "Params.h"
#include <array>
#include <cmath>
#include <vector>

struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void reset() { z1 = z2 = 0; }
    inline double operator() (double x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void set (double B0, double B1, double B2, double A0, double A1, double A2)
    { b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0; }

    static double w (double sr, double f) { return juce::MathConstants<double>::twoPi * juce::jlimit (5.0, sr * 0.47, f) / sr; }
    void peak (double sr, double f, double dB, double q)
    {
        const double A = std::pow (10.0, dB / 40), W = w (sr, f), c = std::cos (W), al = std::sin (W) / (2 * q);
        set (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    void lp (double sr, double f, double q)
    {
        const double W = w (sr, f), c = std::cos (W), al = std::sin (W) / (2 * q);
        set ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void hp (double sr, double f, double q)
    {
        const double W = w (sr, f), c = std::cos (W), al = std::sin (W) / (2 * q);
        set ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void shelf (double sr, double f, double dB, bool high)
    {
        const double A = std::pow (10.0, dB / 40), W = w (sr, f), s = high ? -1.0 : 1.0, c = std::cos (W);
        const double k = std::sqrt (A) * std::sin (W) * juce::MathConstants<double>::sqrt2;
        set (A * ((A + 1) - s * (A - 1) * c + k), s * 2 * A * ((A - 1) - s * (A + 1) * c), A * ((A + 1) - s * (A - 1) * c - k),
             (A + 1) + s * (A - 1) * c + k, -s * 2 * ((A - 1) + s * (A + 1) * c), (A + 1) + s * (A - 1) * c - k);
    }
};

// Fixed character of each amp. The knobs move around these.
struct Voice
{
    double tight, preF, preDb, gLo, gHi, lp1, lp2, bias, hard, bassF, midF, trebF, power;
};
inline constexpr Voice kVoices[5] = {
    //tight preF  preDb gLo gHi  lp1    lp2   bias  hard bassF midF trebF power
    {  95,  900,  3,    8,  44,  7500,  6500, 0.15, 0.4, 110,  650, 2400, 0.9 },  // Early 80s combo
    { 120,  850,  5,   14,  58,  9500,  8500, 0.08, 1.0, 105,  600, 2900, 1.1 },  // RG100
    { 140, 1000,  4,   16,  62, 11500,  9500, 0.04, 1.0,  95,  520, 3300, 1.0 },  // Century 200
    { 110,  800,  4,   14,  58,  8500,  7500, 0.06, 0.8,  90,  560, 2700, 1.2 },  // Late Randall
    { 100,  750,  4,   12,  56,  8000,  7000, 0.30, 0.0, 115,  620, 2600, 1.6 },  // Tube head
};

struct AmpPath
{
    Biquad tightF, pre, bright, l1, dc, l2, dc2, lo, mi, hi, prs;
    double g1 = 1, g2 = 1, bias = 0, biasOut = 0, hard = 1, power = 1;

    static inline double soft (double x) { return x / std::sqrt (1 + x * x); }
    static inline double knee (double x) { const double s = x * x; return x / std::sqrt (std::sqrt (1 + s * s)); }

    void reset() { for (auto* b : { &tightF, &pre, &bright, &l1, &dc, &l2, &dc2, &lo, &mi, &hi, &prs }) b->reset(); }
    void set (double sr, const Voice& v, const float* p, double extraDb, double extraBass)
    {
        const double dB = v.gLo + (v.gHi - v.gLo) * p[gain] / 10.0 + extraDb;
        g1 = std::pow (10.0, dB * 0.55 / 20); g2 = std::pow (10.0, dB * 0.45 / 20);
        bias = v.bias; biasOut = soft (bias); hard = v.hard; power = v.power;
        tightF.hp (sr, v.tight, 0.6);      pre.peak (sr, v.preF, v.preDb, 0.6);
        bright.shelf (sr, 1500, 6, true);   // bright input stage; real pickups are much darker than the test guitar
        l1.lp (sr, v.lp1, 0.6);            dc.hp (sr, 35, 0.707);
        l2.lp (sr, v.lp2, 0.6);            dc2.hp (sr, 25, 0.707);
        lo.shelf (sr, v.bassF * 1.6, 4.5 + (p[bass] - 5) * 2.2 + extraBass, false);
        mi.peak (sr, v.midF, (p[mid] - 5) * 2.8, 0.65);
        hi.shelf (sr, v.trebF, (p[treble] - 5) * 1.8 + 2.0, true);
        prs.peak (sr, 4200, (p[pres] - 5) * 1.1, 0.8);
    }
    inline double operator() (double x)
    {
        x = bright (pre (tightF (x))) * g1;
        x = l1 (dc (soft (x + bias) - biasOut)) * g2;
        x = l2 (hard * knee (x) + (1 - hard) * soft (x));
        x = prs (hi (mi (lo (x))));
        return dc2 (knee (x * 0.45 * power) / power);
    }
};

struct ModDelay
{
    std::vector<float> buf; int w = 0;
    void prepare (int n) { buf.assign ((size_t) n, 0.0f); w = 0; }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); }
    void push (float x) { buf[(size_t) w] = x; if (++w == (int) buf.size()) w = 0; }
    float read (double d) const   // delay in samples, 1 = most recent sample
    {
        const int n = (int) buf.size();
        d = juce::jlimit (1.0, (double) n - 3, d);
        double pos = w - d; if (pos < 0) pos += n;
        const int i = (int) pos; const float f = (float) (pos - i);
        const float a = buf[(size_t) (i % n)], b = buf[(size_t) ((i + 1) % n)];
        return a + f * (b - a);
    }
};

class Engine
{
public:
    static constexpr int sub = 32;

    void prepare (double sampleRate, int)
    {
        sr = sampleRate;
        const size_t order = sr < 50000 ? 3 : sr < 100000 ? 2 : 1;
        os = std::make_unique<juce::dsp::Oversampling<float>> (2, order, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
        os->initProcessing (sub);
        osr = sr * (double) (1 << order);
        flDelay.prepare ((int) (sr * 0.02) + 8); chDelay.prepare ((int) (sr * 0.03) + 8);
        dbl.prepare ((int) (sr * 0.05) + 8);     roomD.prepare ((int) (sr * 0.06) + 8);
        reset();
    }
    void reset()
    {
        for (auto& b : pre) b.reset(); for (auto& b : cab) b.reset(); for (auto& b : post) b.reset();
        for (auto& a : amps) a.reset(); dblTilt.reset(); roomLp.reset();
        flDelay.clear(); chDelay.clear(); dbl.clear(); roomD.clear();
        if (os) os->reset();
        env = 0; gateG = 0; hold = 0; flFb = 0; flPh = chPh = dbPh = dbPh2 = 0; first = true;
    }
    int latency() const { return os ? juce::roundToInt (os->getLatencyInSamples()) : 0; }

    // in: mono guitar. L/R: output. conv: optional cabinet impulse response.
    void process (const float* in, float* L, float* R, int n, const std::array<float, numP>& target, juce::dsp::Convolution* conv)
    {
        const int mode = (int) target[cabMode];
        const bool useIr = mode == 1 && conv != nullptr;
        for (int o = 0; o < n; o += sub) front (in + o, L + o, juce::jmin (sub, n - o), target, mode == 0 || (mode == 1 && ! useIr));
        if (useIr)
        {
            float* ch[] = { L };
            juce::dsp::AudioBlock<float> b (ch, 1, (size_t) n);
            conv->process (juce::dsp::ProcessContextReplacing<float> (b));
        }
        for (int o = 0; o < n; o += sub) back (L + o, R + o, juce::jmin (sub, n - o));
    }

private:
    double sr = 48000, osr = 384000;
    std::unique_ptr<juce::dsp::Oversampling<float>> os;
    std::array<float, numP> p {};
    std::array<Biquad, 9> pre; std::array<Biquad, 10> cab; std::array<Biquad, 3> post;
    std::array<AmpPath, 3> amps;                     // main, flanged, hot
    Biquad dblTilt, roomLp;
    ModDelay flDelay, chDelay, dbl, roomD;
    double env = 0, gateG = 0, flPh = 0, chPh = 0, dbPh = 0, dbPh2 = 0; float flFb = 0; int hold = 0; bool first = true, open = false;

    static double lin (double dB) { return std::pow (10.0, dB / 20); }

    void smooth (const std::array<float, numP>& t, int n)
    {
        const float k = first ? 1.0f : (float) (1 - std::exp (-n / (sr * 0.015)));
        bool dirty = first;
        for (int i = 0; i < numP; ++i)
        {
            const float d = t[(size_t) i] - p[(size_t) i];
            if (d == 0) continue;
            const float range = kParams[i].hi - kParams[i].lo;
            p[(size_t) i] = (kParams[i].choices || std::abs (d) < range * 1e-5f) ? t[(size_t) i] : p[(size_t) i] + k * d;
            dirty = true;
        }
        first = false;
        if (dirty) update();
    }

    void update()
    {
        const auto* q = p.data();
        const float pq = q[pqOn], mx = q[mxrOn];
        pre[0].peak (sr, q[pqLoF],  q[pqLoG]  * pq, q[pqLoQ]);
        pre[1].peak (sr, q[pqMidF], q[pqMidG] * pq, q[pqMidQ]);
        pre[2].peak (sr, q[pqHiF],  q[pqHiG]  * pq, q[pqHiQ]);
        const double f6[] = { 100, 200, 400, 800, 1600, 3200 };
        for (int i = 0; i < 6; ++i) pre[(size_t) (3 + i)].peak (sr, f6[i], q[m100 + i] * mx, 1.1);

        const auto& v = kVoices[juce::jlimit (0, 4, (int) q[ampModel])];
        amps[0].set (osr, v, q, 0, 0);
        amps[1].set (osr, v, q, -3, -2);
        amps[2].set (osr, v, q, 8, 3);

        const double pos = q[micPos]; const bool m58 = q[mic] > 0.5f;
        cab[0].hp   (sr, 72, 0.9);
        cab[1].peak (sr, 125, 8.0, 0.75);
        cab[2].peak (sr, 430, -3.5, 0.9);
        cab[3].peak (sr, 1450, -3.5, 0.7);
        cab[4].peak (sr, 2700, 4.0, 1.0);
        cab[5].peak (sr, m58 ? 3900 : 4600, m58 ? 0.5 : 2.0, 2.0);
        cab[6].peak (sr, 5700, -5, 3.5);
        cab[7].shelf (sr, 2800, -1 - pos * 0.8, true);
        cab[8].lp   (sr, m58 ? 5600 : 6100, 0.95);
        cab[9].lp   (sr, m58 ? 6800 : 7600, 0.6);
        post[0].hp (sr, q[lowCut], 0.707);
        post[1].lp (sr, q[highCut], 0.707);
        post[2].hp (sr, 20, 0.707);
        dblTilt.shelf (sr, 2200, -1.0, true);
        roomLp.lp (sr, 3500, 0.6);
    }

    void front (const float* in, float* out, int n, const std::array<float, numP>& t, bool builtInCab)
    {
        smooth (t, n);
        float a[sub], b[sub], gate[sub];
        const double ig = lin (p[inTrim]), push = lin (p[mxrLvl] * p[mxrOn]);
        const double thr = lin (p[gateThr]), thrLo = thr * 0.6;
        const double rel = std::exp (-1 / (sr * 0.008)), att = 1 - std::exp (-1 / (sr * 0.0008)), gr = 1 - std::exp (-1 / (sr * 0.001 * p[gateRel] * 0.4));
        for (int i = 0; i < n; ++i)
        {
            const double x = std::isfinite (in[i]) ? in[i] * ig : 0.0;
            env = juce::jmax (std::abs (x), env * rel);
            if (env > thr)        { open = true; hold = (int) (sr * 0.012); }
            else if (env < thrLo) { if (hold > 0) --hold; else open = false; }
            gateG += (open ? 1.0 - gateG : -gateG) * (open ? att : gr);
            gate[i] = (float) gateG;
            double y = x;
            for (auto& f : pre) y = f (y);
            a[i] = b[i] = (float) (y * push);
        }
        float* ch[] = { a, b };
        juce::dsp::AudioBlock<float> blk (ch, 2, (size_t) n);
        auto up = os->processSamplesUp (blk);
        float* u0 = up.getChannelPointer (0); float* u1 = up.getChannelPointer (1);
        const float wet = p[wetAmp], hot = p[hotAmp];
        const double norm = 1.0 / (1 + 0.6 * wet + 0.7 * hot);
        const bool doWet = wet > 0.001f, doHot = hot > 0.001f;
        for (size_t i = 0; i < up.getNumSamples(); ++i)
        {
            const double x = u0[i];
            double d = amps[0] (x);
            if (doHot) d += hot * amps[2] (x);
            u0[i] = (float) (d * norm);
            u1[i] = doWet ? (float) (amps[1] (x) * wet * norm) : 0.0f;
        }
        os->processSamplesDown (blk);

        const double flInc = p[flRate] / sr;
        for (int i = 0; i < n; ++i)
        {
            const float lfo = 0.5f + 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * flPh);
            if ((flPh += flInc) >= 1) flPh -= 1;
            const float dl = flDelay.read ((0.0006 + 0.0052 * lfo * lfo) * sr);
            flDelay.push (b[i] + 0.45f * dl);
            const float m = p[flMix];
            double s = (a[i] + (b[i] + m * dl) / (1 + 0.5f * m)) * gate[i];
            if (builtInCab) for (auto& f : cab) s = f (s);
            out[i] = (float) s;
        }
    }

    void back (float* L, float* R, int n)
    {
        const float rm = p[room], cm = p[chMix], dOn = p[dblOn];
        const float og = (float) lin (p[outLvl]);
        for (int i = 0; i < n; ++i)
        {
            float s = (float) post[2] (post[1] (post[0] (L[i])));
            const float refl = 0.5f * roomD.read (0.0067 * sr) - 0.38f * roomD.read (0.0113 * sr) + 0.3f * roomD.read (0.0191 * sr)
                             + 0.24f * roomD.read (0.0297 * sr) - 0.18f * roomD.read (0.0433 * sr);
            roomD.push (s);
            s += rm * (float) roomLp (refl);

            const double tp = juce::MathConstants<double>::twoPi;
            const float cd = chDelay.read ((0.0085 + 0.0022 * std::sin (tp * chPh)) * sr);
            if ((chPh += 0.7 / sr) >= 1) chPh -= 1;
            chDelay.push (s);

            // Stands in for a second take: two slow, unrelated drifts so it never settles into a fixed comb.
            const double drift = 0.0011 * std::sin (tp * dbPh) + 0.0007 * std::sin (tp * dbPh2);
            if ((dbPh += 0.31 / sr) >= 1) dbPh -= 1;
            if ((dbPh2 += 0.83 / sr) >= 1) dbPh2 -= 1;
            const float second = (float) dblTilt (dbl.read ((0.001 * p[dblMs] + drift) * sr));
            dbl.push (s);

            const float r = dOn > 0.5f ? second : s;
            L[i] = og * (s + cm * 0.7f * cd);
            R[i] = og * (r - cm * 0.7f * cd);
        }
    }
};

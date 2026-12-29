#pragma once
#include <juce_dsp/juce_dsp.h>
#include "Params.h"
#include "HumHunter.h"
#include <array>
#include <cmath>
#include <complex>
#include <atomic>
#include <vector>

struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void reset() { z1 = z2 = 0; }
    void like (const Biquad& o) { b0 = o.b0; b1 = o.b1; b2 = o.b2; a1 = o.a1; a2 = o.a2; }      // same filter, own memory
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
    {  95,  900,  3,   14,  60,  7500,  6500, 0.15, 0.4, 110,  480, 2400, 0.9 },  // Early 80s combo
    { 120, 1000,  6,   24,  80,  9500,  8500, 0.08, 1.0, 105,  430, 2900, 1.1 },  // RG100
    { 140, 1100,  6,   26,  84, 11500,  9500, 0.04, 1.0,  95,  400, 3300, 1.0 },  // Century 200
    { 110, 1000,  5,   24,  80,  8500,  7500, 0.06, 0.8,  90,  420, 2700, 1.2 },  // Late Randall
    { 100,  900,  5,   24,  80,  8000,  7000, 0.30, 0.0, 115,  450, 2600, 1.6 },  // Tube head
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
        mi.peak (sr, v.midF, (p[mid] - 5) * 2.4, 0.8);
        hi.shelf (sr, v.trebF, (p[treble] - 5) * 1.8 + 2.0, true);
        prs.peak (sr, 4200, (p[pres] - 5) * 1.1, 0.8);
    }
    void like (const AmpPath& o)
    {
        tightF.like (o.tightF); pre.like (o.pre); bright.like (o.bright); l1.like (o.l1); dc.like (o.dc); l2.like (o.l2); dc2.like (o.dc2); lo.like (o.lo); mi.like (o.mi); hi.like (o.hi); prs.like (o.prs);
        g1 = o.g1; g2 = o.g2; bias = o.bias; biasOut = o.biasOut; hard = o.hard; power = o.power;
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
    std::vector<float> buf; int w = 0, filled = 0;
    void prepare (int n) { buf.assign ((size_t) n, 0.0f); w = filled = 0; }
    void clear() { filled = 0; }                                   // instant: old samples are simply never read again
    void push (float x) { buf[(size_t) w] = x; if (++w == (int) buf.size()) w = 0; if (filled < (int) buf.size()) ++filled; }
    float read (double d) const   // delay in samples, 1 = most recent sample
    {
        const int n = (int) buf.size();
        d = juce::jlimit (1.0, (double) n - 3, d); if (d + 1 > filled) return 0.0f;
        double pos = w - d; if (pos < 0) pos += n;
        const int i = (int) pos; const float f = (float) (pos - i);
        const float a = buf[(size_t) (i % n)], b = buf[(size_t) ((i + 1) % n)];
        return a + f * (b - a);
    }
};

struct CabVoice { double hpF, boomF, boomG, dipF, dipG, midF, midG, p1F, p1G, p2F, p2G, nF, nG, lpF; };
inline constexpr CabVoice kCabs[4] = {
    { 92, 155, 4.0, 500, -1.5, 1450, -1.0, 2300, 4.0, 3600, 3.0, 5000, -4, 5000 },   // 2x12 combo
    { 72, 125, 8.0, 400, -3.0, 1450, -0.5, 2700, 3.5, 4600, 2.0, 5700, -5, 6100 },   // 4x12 solid state
    { 78, 115, 6.0, 400, -2.0, 1200, -1.0, 2300, 5.5, 3500, 2.0, 4700, -6, 5300 },   // 4x12 vintage
    { 58,  95, 9.0, 360, -3.5, 1000, -0.5, 3100, 4.0, 5000, 2.5, 6400, -4, 6800 },   // 4x12 oversized
};

// Turns a wanted third-octave curve into band gains, allowing for overlap between neighbouring bands.
inline std::array<float, kBands> solveBands (const std::array<float, kBands>& want)
{
    auto mag = [] (double f, double dB, double at) { Biquad b; b.peak (48000, f, dB, 4.3); const std::complex<double> z = std::polar (1.0, -juce::MathConstants<double>::twoPi * at / 48000);
        return 20 * std::log10 (std::abs ((b.b0 + b.b1 * z + b.b2 * z * z) / (1.0 + b.a1 * z + b.a2 * z * z))); };
    std::array<float, kBands> g = want;
    for (int it = 0; it < 25; ++it)
    {
        std::array<double, kBands> r {};
        for (int i = 0; i < kBands; ++i) for (int k = juce::jmax (0, i - 5); k < juce::jmin (kBands, i + 6); ++k) r[(size_t) i] += mag (bandHz (k), g[(size_t) k], bandHz (i));
        for (size_t i = 0; i < kBands; ++i) g[i] = juce::jlimit (-16.0f, 16.0f, g[i] + 0.5f * (want[i] - (float) r[i]));
    }
    return g;
}

class Engine
{
public:
    static constexpr int sub = 32;
    using Params = std::array<float, numP>;
    std::array<std::atomic<float>, kBands> bandGain {};       // written by the message thread
    HumHunter hum;
    std::atomic<float> learnedDb { -120 };                    // where the gate has put its own threshold, -120 = nothing learned

    // Health. A unit that produces an invalid or runaway signal is silenced and restarted on its own; if it keeps
    // failing it is rested for a few seconds while the rest of the rig plays on.
    std::atomic<int> faults { 0 }, lastFault { -1 }, resting { 0 }, testFault { -1 };

    std::vector<float> capture; std::atomic<int> capturePos { -1 };   // -1 idle, otherwise samples recorded

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        const size_t order = sr < 50000 ? 4 : sr < 100000 ? 3 : 2;      // 16x at 44.1 and 48 kHz: this much gain folds back audibly at 8x
        using OS = juce::dsp::Oversampling<float>;
        for (auto& o : os) { o = std::make_unique<OS> (2, order, OS::filterHalfBandPolyphaseIIR, true, true); o->initProcessing (sub); }
        drOs = std::make_unique<OS> (2, 2, OS::filterHalfBandPolyphaseIIR, true, true); drOs->initProcessing (sub);
        osr = sr * (double) (1 << order);
        ampLat = juce::roundToInt (os[0]->getLatencyInSamples()); drLat = juce::roundToInt (drOs->getLatencyInSamples());
        auto len = [this] (double s) { return (int) (sr * s) + 8; };
        for (int c = 0; c < 2; ++c) { wetD[c].prepare (len (0.02)); flD[c].prepare (len (0.02)); chD[c].prepare (len (0.03)); rmD[c].prepare (len (0.06)); piD[c].prepare (len (0.09)); dlD[c].prepare (len (0.95)); ampBy[c].prepare (64); drBy[c].prepare (64); }
        dbl.prepare (len (0.05)); hum.prepare (sr); floorIn = 0; learnedDb = -120; rawIn = 0; blocks.fill ({}); blockAt = 0; blockN = 0; blockPk = rawPk = 0; for (auto& c : notchDepth) c = 0; for (auto& r : rest) r = 0; for (auto& s : strikes) s = 0; resting = 0;
        capture.assign ((size_t) (sr * 10), 0.0f); capturePos = -1;
        reverb.setSampleRate (sr); reset();
    }
    void reset()
    {
        for (int b = 0; b < numB; ++b) resetBlock (b);
        for (auto& f : notch) f.reset(); gLo.reset(); gLo.lp (sr, 1800, 0.707); gRaw.reset(); gRaw.like (gLo); env = 0; gateG = 0; hold = 0; open = false; duck = 0; first = true;
    }
    int latency() const { return ampLat + drLat; }

    void process (const float* in, float* L, float* R, int n, const Params& t, unsigned long long order, juce::dsp::Convolution* conv)
    {
        for (int o = 0; o < n; o += sub) chunk (in + o, L + o, R + o, juce::jmin (sub, n - o), t, order, conv);
    }

private:
    struct Sig { float* c[2]; int n; bool st; int chans() const { return st ? 2 : 1; } void widen() { if (! st) std::copy_n (c[0], n, c[1]); st = true; } };
    static constexpr double tp = juce::MathConstants<double>::twoPi;
    double sr = 48000, osr = 384000; int ampLat = 0, drLat = 0;
    std::unique_ptr<juce::dsp::Oversampling<float>> os[2], drOs;
    Params p {}; unsigned long long order = 0; std::array<float, kBands> mg {};
    std::array<Biquad, 3> pq[2]; std::array<Biquad, 6> six[2]; std::array<Biquad, 10> cab[2]; std::array<Biquad, 2> post[2]; std::array<Biquad, kBands> match[2];
    std::array<AmpPath, 3> amps[2];                   // main, flanged, hot
    Biquad roomLp[2], drHp[2], drLp[2], drMid[2], waBp[2], dlLp[2], dblTilt, dcOut[2];
    ModDelay wetD[2], flD[2], chD[2], rmD[2], piD[2], dlD[2], ampBy[2], drBy[2], dbl;
    juce::Reverb reverb;
    double env = 0, gateG = 0, wetPh = 0, flPh = 0, chPh = 0, piPh = 0, dbPh = 0, dbPh2 = 0, dlSm = 0; int hold = 0; float duck = 0; bool first = true, open = false;

    static double lin (double dB) { return std::pow (10.0, dB / 20); }
    static float ceiling (float x) { const float a = std::abs (x); return a <= 0.85f ? x : std::copysign (0.85f + 0.14f * std::tanh ((a - 0.85f) / 0.14f), x); }   // untouched below -1.4 dB, never over 0
    static void adv (double& ph, double inc) { if ((ph += inc) >= 1) ph -= 1; }

    void resetBlock (int b)
    {
        auto clr = [] (auto& a) { for (auto& x : a) x.reset(); };
        for (int c = 0; c < 2; ++c) switch (b)
        {
            case bPitch: piD[c].clear(); break;       case bWah: waBp[c].reset(); break;
            case bDrive: drHp[c].reset(); drLp[c].reset(); drMid[c].reset(); drBy[c].clear(); if (drOs) drOs->reset(); break;
            case bPq: clr (pq[c]); break;             case bSix: clr (six[c]); break;
            case bAmp: sqMid[c].reset(); for (auto& a : amps[c]) a.reset(); wetD[c].clear(); ampBy[c].clear(); if (os[c]) os[c]->reset(); break;
            case bFlanger: flD[c].clear(); break;     case bCab: clr (cab[c]); clr (post[c]); rmD[c].clear(); roomLp[c].reset(); break;
            case bMatch: clr (match[c]); break;       case bChorus: chD[c].clear(); break;
            case bDelay: dlD[c].clear(); dlLp[c].reset(); break;
            case bReverb: reverb.reset(); break;      case bDouble: dbl.clear(); dblTilt.reset(); dcOut[c].reset(); break;
            default: break;
        }
    }

    bool smooth (const Params& t, unsigned long long ord, int n)
    {
        bool change = ord != order, switched = false;
        for (size_t i = 0; i < numP; ++i) change = change || (kParams[i].choices && i != inChan && t[i] != p[i]);
        if (first || (change && duck <= 0))           // switches only flip while the output is faded out
        {
            for (size_t i = 0; i < numP; ++i) if (kParams[i].choices) p[i] = t[i];
            if (! first) for (int b = 0; b < numB; ++b) resetBlock (b);
            order = ord; change = false;
            for (size_t i = 0; i < numP; ++i) p[i] = t[i];
            update (gAll); switched = ! first;
        }
        fadeTo = change ? 0.0f : 1.0f;
        const float k = first ? 1.0f : (float) (1 - std::exp (-n / (sr * 0.015))); int dirty = 0;
        for (size_t i = 0; i < numP; ++i)
        {
            const float d = t[i] - p[i]; if (d == 0 || kParams[i].choices) continue;
            p[i] = std::abs (d) < (kParams[i].hi - kParams[i].lo) * 1e-5f ? t[i] : p[i] + k * d; dirty |= groupOf ((int) i);
        }
        for (size_t i = 0; i < kBands; ++i) { const float w = bandGain[i].load (std::memory_order_relaxed), d = w - mg[i]; if (d != 0) { mg[i] = std::abs (d) < 1e-3f ? w : mg[i] + k * d; dirty |= gMatch; } }
        if (dirty) update (dirty);
        first = false; return switched;
    }
    float fadeTo = 1, ease = 1, warm = 1; int settle = 0;        // after a switch: ease the guitar in, let the units settle unheard, then fade up
    std::array<Biquad, HumHunter::slots> notch; std::array<float, HumHunter::slots> notchHz {}, notchDepth {};
    std::array<int, numB> rest {}, strikes {}; int calm = 0;

    // Squeal: on a pinch harmonic the low string note all but vanishes and one high partial takes over. When the clean
    // guitar looks like that, the amp is turned up; ordinary notes and chords are left alone.
    Biquad sqLo, sqLo2, sqHiA, sqHiA2, sqHiB, sqMid[2]; double sqL = 0, sqH = 0, sqG = 0;
    void hearSqueal (const float* x, float* lift, int n)
    {
        const double at = 1 - std::exp (-1 / (sr * 0.004)), rl = 1 - std::exp (-1 / (sr * 0.045)), sm = 1 - std::exp (-1 / (sr * 0.012));
        for (int i = 0; i < n; ++i)
        {
            const double l = std::abs (sqLo2 (sqLo (x[i]))), h = std::abs (sqHiB (sqHiA2 (sqHiA (x[i])))); sqL += (l - sqL) * (l > sqL ? at : rl); sqH += (h - sqH) * (h > sqH ? at : rl);
            const double over = sqH / (sqL + 1e-6), t = open ? juce::jlimit (0.0, 1.0, (over - squealFrom) / squealSpan) : 0.0; sqG += (t - sqG) * sm; lift[i] = (float) sqG;
        }
        if (! std::isfinite (sqG + sqL + sqH)) { for (auto* f : { &sqLo, &sqLo2, &sqHiA, &sqHiA2, &sqHiB }) f->reset(); sqL = sqH = sqG = 0; }
    }
    float lift[sub] {};
    static constexpr double squealFrom = 1.9, squealSpan = 2.2;

    static bool healthy (const float* x, int n) { float m = 0; for (int i = 0; i < n; ++i) { const float a = std::abs (x[i]); if (! (a < 1.0e4f)) return false; m = juce::jmax (m, a); } return m < 1.0e4f; }
    void fault (int b, Sig& s)
    {
        for (int c = 0; c < 2; ++c) std::fill_n (s.c[c], s.n, 0.0f);
        resetBlock (b); duck = 0; settle = (int) (sr * 0.003);                                  // everything after a fault fades back in
        if (++strikes[(size_t) b] >= 3) { rest[(size_t) b] = (int) (sr * 5); strikes[(size_t) b] = 0; }
        calm = 0; faults.fetch_add (1); lastFault = b;
    }
    void poison (int b)                                            // test hook: corrupts a unit's memory from the inside
    {
        const double bad = std::numeric_limits<double>::quiet_NaN();
        switch (b) { case bPitch: piD[0].push ((float) bad); piD[0].buf.assign (piD[0].buf.size(), (float) bad); break; case bWah: waBp[0].z1 = bad; break; case bDrive: drLp[0].z1 = bad; break; case bPq: pq[0][1].z1 = bad; break; case bSix: six[0][2].z1 = 1e30; break; case bAmp: amps[0][0].l1.z1 = bad; break;
            case bGate: gateG = bad; break; case bFlanger: std::fill (flD[0].buf.begin(), flD[0].buf.end(), (float) bad); break; case bCab: cab[0][4].z1 = bad; break; case bMatch: match[0][7].z1 = bad; break; case bChorus: std::fill (chD[1].buf.begin(), chD[1].buf.end(), 1e20f); break;
            case bDelay: std::fill (dlD[0].buf.begin(), dlD[0].buf.end(), (float) bad); break; case bReverb: { float l[8], r[8]; std::fill_n (l, 8, (float) bad); std::fill_n (r, 8, (float) bad); reverb.processStereo (l, r, 8); break; } case bDouble: std::fill (dbl.buf.begin(), dbl.buf.end(), (float) bad); break; default: break; }
    }

    enum { gPq = 1, gSix = 2, gAmp = 4, gCab = 8, gWah = 16, gDrive = 32, gMatch = 64, gVerb = 128, gAll = 255 };
    static int groupOf (int i)
    {
        if (i >= pqLoF && i <= pqHiQ) return gPq; if (i >= m100 && i <= m3k2) return gSix; if (i >= ampModel && i <= pres) return gAmp; if (i == micPos || i == lowCut || i == highCut) return gCab;
        if (i == waPos || i == waRes) return gWah; if (i == drTone) return gDrive; if (i == mqAmt) return gMatch; if (i == rvSize || i == rvMix) return gVerb; return 0;   // the rest are read directly
    }
    void update (int what)
    {
        const auto* q = p.data(); const auto& v = kVoices[juce::jlimit (0, 4, (int) q[ampModel])]; const auto& cv = kCabs[juce::jlimit (0, 3, (int) q[cabModel])];
        const double f6[] = { 100, 200, 400, 800, 1600, 3200 }, pos = q[micPos]; const bool m58 = q[mic] > 0.5f;
        auto twin = [] (auto& bank) { for (size_t i = 0; i < bank[0].size(); ++i) bank[1][i].like (bank[0][i]); };      // right channel copies the left's settings
        if (what & gPq)   { pq[0][0].peak (sr, q[pqLoF], q[pqLoG], q[pqLoQ]); pq[0][1].peak (sr, q[pqMidF], q[pqMidG], q[pqMidQ]); pq[0][2].peak (sr, q[pqHiF], q[pqHiG], q[pqHiQ]); twin (pq); }
        if (what & gSix)  { for (int i = 0; i < 6; ++i) six[0][(size_t) i].peak (sr, f6[i], q[m100 + i], 1.1); twin (six); }
        if (what & gAmp)  { amps[0][0].set (osr, v, q, 0, 0); amps[0][1].set (osr, v, q, -3, -2); amps[0][2].set (osr, v, q, 8, 3); for (size_t i = 0; i < 3; ++i) amps[1][i].like (amps[0][i]); }
        if (what & gCab)
        {
            auto& k = cab[0];
            k[0].hp (sr, cv.hpF, 0.9); k[1].peak (sr, cv.boomF, cv.boomG, 0.75); k[2].peak (sr, cv.dipF, cv.dipG, 0.9); k[3].peak (sr, cv.midF, cv.midG, 0.7); k[4].peak (sr, cv.p1F, cv.p1G, 1.0);
            k[5].peak (sr, cv.p2F * (m58 ? 0.86 : 1), cv.p2G - (m58 ? 1.5 : 0), 2.0); k[6].peak (sr, cv.nF, cv.nG, 3.5); k[7].shelf (sr, 2800, -1 - pos * 0.8, true);
            k[8].lp (sr, cv.lpF * (m58 ? 0.92 : 1), 0.95); k[9].lp (sr, cv.lpF * (m58 ? 1.12 : 1.25), 0.6); twin (cab);
            post[0][0].hp (sr, q[lowCut], 0.707); post[0][1].lp (sr, q[highCut], 0.707); twin (post);
        }
        if (what & gWah)   { waBp[0].peak (sr, 380 * std::pow (2.0, q[waPos] * 0.255), 10 + q[waRes] * 0.9, 1.6 + q[waRes] * 0.35); waBp[1].like (waBp[0]); }
        if (what & gDrive) { drLp[0].lp (sr * 4, 1200 * std::pow (2.0, q[drTone] * 0.28), 0.6); drLp[1].like (drLp[0]); }
        if (what & gMatch) { for (int i = 0; i < kBands; ++i) match[0][(size_t) i].peak (sr, bandHz (i), mg[(size_t) i] * q[mqAmt], 4.3); twin (match); }
        if (what == gAll) { sqLo.lp (sr, 330, 0.54); sqLo2.lp (sr, 330, 1.31); sqHiA.hp (sr, 540, 0.54); sqHiA2.hp (sr, 540, 1.31); sqHiB.lp (sr, 5000, 0.7); const double W = Biquad::w (sr, 950), al = std::sin (W) / (2 * 0.55); for (auto& f : sqMid) f.set (al, 0, -al, 1 + al, -2 * std::cos (W), 1 - al); }
        if (what == gAll) for (int c = 0; c < 2; ++c) { roomLp[c].lp (sr, 3500, 0.6); dcOut[c].hp (sr, 20, 0.707); dlLp[c].lp (sr, 3200, 0.6); drHp[c].hp (sr * 4, 420, 0.5); drMid[c].peak (sr * 4, 750, 4, 0.7); }
        if (what == gAll) dblTilt.shelf (sr, 2200, -1.0, true);
        if (what & gVerb) { juce::Reverb::Parameters r; r.roomSize = 0.3f + 0.6f * q[rvSize]; r.damping = 0.45f; r.wetLevel = 0.33f * q[rvMix]; r.dryLevel = 0.5f; r.width = 1; reverb.setParameters (r); }
    }

    void chunk (const float* in, float* L, float* R, int n, const Params& t, unsigned long long ord, juce::dsp::Convolution* conv)
    {
        if (smooth (t, ord, n)) { std::fill_n (L, n, 0.0f); std::fill_n (R, n, 0.0f); hum.push (in, n); ease = 0; settle = (int) (sr * 0.014); warm = 0; return; }      // faded out: do the switch now, play on in the next slice
        if (const int f = testFault.exchange (-1); f >= 0) poison (f);
        if ((calm += n) > sr) { calm = 0; for (auto& k : strikes) k = 0; }
        int down = 0; for (auto& r : rest) if (r > 0) { r -= n; ++down; } resting = down;
        float gate[sub], clean[sub]; const double ig = lin (p[inTrim]), thr = listenFloor (ig, floorOver), thrLo = juce::jmax (lin (p[gateThr]) * 0.6, juce::jmin (listenFloor (ig, floorHold), thr * 0.6));      // once open, stay open until the note sinks into the noise
        const double rel = std::exp (-1 / (sr * 0.008)), att = 1 - std::exp (-1 / (sr * 0.0008)), gr = 1 - std::exp (-1 / (sr * 0.001 * p[gateRel] * 0.4));
        for (int i = 0; i < n; ++i) clean[i] = std::isfinite (in[i]) ? juce::jlimit (-8.0f, 8.0f, (float) (in[i] * ig)) : 0.0f;
        hum.push (clean, n); for (int i = 0; i < n; ++i) rawPk = juce::jmax (rawPk, std::abs (gRaw (clean[i]))); dehum (clean, n);
        if (! std::isfinite (env) || ! std::isfinite (gateG) || ! std::isfinite (gLo.z1 + gRaw.z1)) { gLo.reset(); gRaw.reset(); blockPk = rawPk = 0; env = 0; gateG = 0; faults.fetch_add (1); lastFault = bGate; }
        for (int i = 0; i < n; ++i)                   // the gate always listens to the clean guitar, wherever it acts
        {
            const double x = clean[i];
            const double heard = std::abs (gLo (x)); env = juce::jmax (heard, env * rel); blockPk = juce::jmax (blockPk, heard);     // below the clicks of dimmers and chargers, where the strings are
            if (env > thr) { open = true; hold = (int) (sr * 0.012); }
            else if (env < thrLo) { if (hold > 0) --hold; else open = false; }
            gateG += (open ? 1.0 - gateG : -gateG) * (open ? att : gr); gate[i] = (float) gateG; L[i] = (float) x * ease * ease * (3 - 2 * ease); if (ease < 1) ease = juce::jmin (1.0f, ease + (float) (1 / (sr * 0.005)));
        }
        learnFloor (n, ig); hearSqueal (clean, lift, n);
        Sig s { { L, R }, n, false };
        for (int i = 0; i < numB; ++i)
        {
            const int b = slotOf (order, i); run (b, s, gate, conv);
            if (! healthy (s.c[0], n) || (s.st && ! healthy (s.c[1], n))) fault (b, s);
        }
        s.widen();
        const float og = (float) lin (p[outLvl]), step = (float) (1 / (sr * 0.004));
        const float aim = settle > 0 ? 0.0f : fadeTo; settle = juce::jmax (0, settle - n);
        for (int i = 0; i < n; ++i)
        {
            duck = aim > duck ? juce::jmin (aim, duck + step) : juce::jmax (aim, duck - step);
            L[i] = ceiling ((float) dcOut[0] (L[i]) * og * duck); R[i] = ceiling ((float) dcOut[1] (R[i]) * og * duck);
        }
    }

    // The gate finds its own threshold. Whenever the guitar is idle it notes how loud the leftover noise is and stays a
    // little above that; the Threshold knob is the lowest it will go. It remembers the noisiest it has been lately,
    // because letting go of the strings makes a guitar buzz louder.
    double listenFloor (double trim, double over) const { const double knob = lin (p[gateThr]); return p[humMode] < 0.5f ? knob : juce::jmax (knob, juce::jmin (floorIn * trim * over, floorCap)); }
    void learnFloor (int n, double trim)
    {
        if ((blockN += n) < (int) (sr * 0.1)) return;
        blockN = 0; const int size = (int) blocks.size(); blocks[(size_t) blockAt] = { blockPk / juce::jmax (1e-6, trim), rawPk / juce::jmax (1e-6, trim) }; blockAt = (blockAt + 1) % size; blockPk = rawPk = 0;
        if (hum.idle.load (std::memory_order_relaxed))
        {
            double m = 0, raw = 0; for (int age = 4; age < 8; ++age) { const auto& k = blocks[(size_t) ((blockAt - 1 - age + 2 * size) % size)]; m = juce::jmax (m, k.first); raw = juce::jmax (raw, k.second); }      // skip the newest: a note may just have started
            if (raw > rawIn * 0.8) { floorIn = m; rawIn = juce::jmax (raw, rawIn * 0.9971); }                 // as noisy as it gets: this is the level to beat, with whatever the notches have already taken off
            else { rawIn *= 0.9971; floorIn = juce::jmax (m, floorIn * 0.9971); }                          // quieter, so probably a hand on the strings: come down only a quarter of a dB a second
        }
        learnedDb = floorIn > 0 && p[humMode] >= 0.5f ? (float) (20 * std::log10 (listenFloor (trim, floorOver))) : -120.0f;
    }
    static constexpr double floorOver = 2.0, floorHold = 1.12, floorCap = 0.0178;      // opens 6 dB above the noise, closes 1 dB above it, never above -35 dB
    Biquad gLo, gRaw; std::array<std::pair<double, double>, 10> blocks {}; double floorIn = 0, rawIn = 0, blockPk = 0, rawPk = 0; int blockAt = 0, blockN = 0;

    void dehum (float* x, int n)
    {
        const bool off = p[humMode] < 0.5f; const float k = (float) (1 - std::exp (-n / (sr * 0.06)));
        for (size_t i = 0; i < HumHunter::slots; ++i)
        {
            const float f = hum.freq[i].load (std::memory_order_relaxed); float want = off ? 0.0f : hum.depth[i].load (std::memory_order_relaxed);
            if (std::abs (f - notchHz[i]) > 0.02f) { if (notchDepth[i] < 0.05f || std::abs (f - notchHz[i]) < 0.01f * notchHz[i]) { notchHz[i] = f; } else want = 0; }   // fade out before jumping elsewhere
            const float d = want - notchDepth[i]; if (notchDepth[i] == 0 && want == 0) continue;
            notchDepth[i] = std::abs (d) < 0.02f ? want : notchDepth[i] + k * d;
            if (notchDepth[i] == 0) { notch[i].reset(); continue; }
            notch[i].peak (sr, notchHz[i], -notchDepth[i], notchHz[i] / juce::jmax (1.2, notchHz[i] * 0.006) * std::pow (10.0, notchDepth[i] / 40));      // about 1 Hz wide at any depth: narrower than the gap between two notes
            for (int s = 0; s < n; ++s) x[s] = (float) notch[i] (x[s]);
            if (! std::isfinite (notch[i].z1)) { notch[i].reset(); std::fill_n (x, n, 0.0f); }
        }
    }

    void run (int b, Sig& s, const float* gate, juce::dsp::Convolution* conv)
    {
        const bool on = p[(size_t) kOnParam[b]] > 0.5f && rest[(size_t) b] <= 0; const int n = s.n;
        if (! on)
        {
            // Oversampled blocks keep their delay when off, so the reported latency stays true.
            if (b == bAmp || b == bDrive) for (int c = 0; c < s.chans(); ++c) { auto& d = b == bAmp ? ampBy[c] : drBy[c]; const int lat = b == bAmp ? ampLat : drLat; if (lat > 0) for (int i = 0; i < n; ++i) { d.push (s.c[c][i]); s.c[c][i] = d.read (lat + 1); } }
            if (b == bMatch) record (s);
            return;
        }
        auto filt = [&] (auto& bank, double g) { for (int c = 0; c < s.chans(); ++c) for (int i = 0; i < n; ++i) { double y = s.c[c][i]; for (auto& f : bank[c]) y = f (y); s.c[c][i] = (float) (y * g); } };
        switch (b)
        {
            case bPitch:
            {
                const double ratio = std::pow (2.0, p[whPitch] / 12), w = sr * 0.045, inc = (1 - ratio) / w; const float m = p[whMix]; double ph = piPh;
                for (int c = 0; c < s.chans(); ++c) { ph = piPh; for (int i = 0; i < n; ++i)
                {
                    piD[c].push (s.c[c][i]); ph += inc; ph -= std::floor (ph); const double p2 = ph >= 0.5 ? ph - 0.5 : ph + 0.5;
                    const float g1 = (float) (0.5 - 0.5 * std::cos (tp * ph)); const float y = g1 * piD[c].read (2 + ph * w) + (1 - g1) * piD[c].read (2 + p2 * w);
                    s.c[c][i] += m * (y - s.c[c][i]);
                } }
                piPh = ph; break;
            }
            case bWah: for (int c = 0; c < s.chans(); ++c) for (int i = 0; i < n; ++i) s.c[c][i] = 0.42f * (float) waBp[c] (s.c[c][i]); break;
            case bDrive:
            {
                const double g = lin (6 + p[drDrive] * 3.6), lv = lin (p[drLevel]) * 0.5; s.st ? void() : (void) std::copy_n (s.c[0], n, s.c[1]);
                juce::dsp::AudioBlock<float> blk (s.c, 2, (size_t) n); auto up = drOs->processSamplesUp (blk);
                for (int c = 0; c < s.chans(); ++c) { float* u = up.getChannelPointer ((size_t) c); for (size_t i = 0; i < up.getNumSamples(); ++i) { const double x = u[i]; u[i] = (float) (lv * drLp[c] (drMid[c] (AmpPath::soft (g * drHp[c] (x)) + 0.7 * x))); } }
                drOs->processSamplesDown (blk); break;
            }
            case bPq: filt (pq, 1.0); break;
            case bSix: filt (six, lin (p[mxrLvl])); break;
            case bAmp:
                amp (s);
                if (warm < 1)                   // mute the amp's settling thump here, before any delay can store and replay it
                {
                    const float up = settle > 0 ? 0.0f : (float) (1 / (sr * 0.004)); float w = warm;
                    for (int c = 0; c < s.chans(); ++c) { w = warm; for (int i = 0; i < n; ++i) { s.c[c][i] *= w; w = juce::jmin (1.0f, w + up); } } warm = w;
                }
                if (p[squeal] > 0.01f)          // fill the scooped mids, but only while a squeal is ringing
                {
                    const float bell = (float) lin (p[squeal] * 1.3) - 1, all = (float) lin (p[squeal] * 0.35) - 1;
                    for (int c = 0; c < s.chans(); ++c) for (int i = 0; i < n; ++i) { const float x = s.c[c][i], m = (float) sqMid[c] (x); s.c[c][i] = (x + lift[i] * bell * m) * (1 + lift[i] * all); }
                }
                break;
            case bGate: for (int c = 0; c < s.chans(); ++c) for (int i = 0; i < n; ++i) s.c[c][i] *= gate[i]; break;
            case bFlanger:
            {
                double ph = flPh; const float fb = p[fpFb], m = p[fpMix];
                for (int c = 0; c < s.chans(); ++c) { ph = flPh; for (int i = 0; i < n; ++i)
                { const double l = 0.5 + 0.5 * std::sin (tp * ph); adv (ph, p[fpRate] / sr); const float d = flD[c].read ((0.0005 + 0.0075 * p[fpDepth] * l * l) * sr); flD[c].push (s.c[c][i] + fb * d); s.c[c][i] = (s.c[c][i] + m * d) / (1 + 0.5f * m); } }
                flPh = ph; break;
            }
            case bCab:
            {
                if (p[cabMode] > 0.5f && conv != nullptr) { if (! s.st) std::copy_n (s.c[0], n, s.c[1]); juce::dsp::AudioBlock<float> blk (s.c, 2, (size_t) n); conv->process (juce::dsp::ProcessContextReplacing<float> (blk)); }
                else filt (cab, 1.0);
                filt (post, 1.0);
                for (int c = 0; c < s.chans(); ++c) for (int i = 0; i < n; ++i)
                {
                    auto& d = rmD[c]; const float r = 0.5f * d.read (0.0067 * sr) - 0.38f * d.read (0.0113 * sr) + 0.3f * d.read (0.0191 * sr) + 0.24f * d.read (0.0297 * sr) - 0.18f * d.read (0.0433 * sr);
                    d.push (s.c[c][i]); s.c[c][i] += p[room] * (float) roomLp[c] (r);
                }
                break;
            }
            case bMatch: record (s); filt (match, 1.0); break;
            case bChorus:
            {
                s.widen(); const float m = 0.7f * p[chMix];
                for (int i = 0; i < n; ++i) { const double l = std::sin (tp * chPh); adv (chPh, p[chRate] / sr); const float a = chD[0].read ((0.0085 + 0.0022 * l) * sr), bb = chD[1].read ((0.0085 - 0.0022 * l) * sr); chD[0].push (s.c[0][i]); chD[1].push (s.c[1][i]); s.c[0][i] = (s.c[0][i] + m * a) / (1 + 0.5f * m); s.c[1][i] = (s.c[1][i] + m * bb) / (1 + 0.5f * m); }
                break;
            }
            case bDelay:
            {
                double d0 = dlSm; const double target = p[dlTime] * 0.001 * sr; if (d0 <= 0) d0 = target;
                for (int c = 0; c < s.chans(); ++c) { double d = d0; for (int i = 0; i < n; ++i) { d += (target - d) * 0.0003; const float y = dlD[c].read (d); dlD[c].push ((float) dlLp[c] (s.c[c][i] + p[dlFb] * y)); s.c[c][i] += p[dlMix] * y; } dlSm = d; }
                break;
            }
            case bReverb: s.widen(); reverb.processStereo (s.c[0], s.c[1], n); break;
            case bDouble:
            {
                s.widen();                            // stands in for a second take: two unrelated drifts, so it never settles into a fixed comb
                for (int i = 0; i < n; ++i) { const double dr = 0.0011 * std::sin (tp * dbPh) + 0.0007 * std::sin (tp * dbPh2); adv (dbPh, 0.31 / sr); adv (dbPh2, 0.83 / sr); const float y = (float) dblTilt (dbl.read ((0.001 * p[dblMs] + dr) * sr)); dbl.push (s.c[1][i]); s.c[1][i] = y; }
                break;
            }
            default: break;
        }
    }

    void record (const Sig& s)
    {
        int at = capturePos.load(); if (at < 0 || at >= (int) capture.size()) return;
        for (int i = 0; i < s.n && at < (int) capture.size(); ++i) if (gateG > 0.5) capture[(size_t) at++] = s.c[0][i];   // only counts while you play
        capturePos = at;
    }

    void amp (Sig& s)
    {
        const float wet = p[wetAmp], hot = p[hotAmp]; const double norm = 1.0 / (1 + 0.6 * wet + 0.7 * hot); const bool doWet = wet > 0.001f, doHot = hot > 0.001f; double ph = wetPh;
        for (int c = 0; c < s.chans(); ++c)
        {
            float a[sub], b[sub]; std::copy_n (s.c[c], s.n, a); std::copy_n (s.c[c], s.n, b); float* ch[] = { a, b };
            juce::dsp::AudioBlock<float> blk (ch, 2, (size_t) s.n); auto up = os[c]->processSamplesUp (blk); float* u0 = up.getChannelPointer (0); float* u1 = up.getChannelPointer (1);
            for (size_t i = 0; i < up.getNumSamples(); ++i) { const double x = u0[i]; double d = amps[c][0] (x); if (doHot) d += hot * amps[c][2] (x); u0[i] = (float) (d * norm); u1[i] = doWet ? (float) (amps[c][1] (x) * wet * norm) : 0.0f; }
            os[c]->processSamplesDown (blk); ph = wetPh;
            for (int i = 0; i < s.n; ++i) { const float l = 0.5f + 0.5f * (float) std::sin (tp * ph); adv (ph, p[flRate] / sr); const float d = wetD[c].read ((0.0006 + 0.0052 * l * l) * sr); wetD[c].push (b[i] + 0.45f * d); s.c[c][i] = a[i] + (b[i] + p[flMix] * d) / (1 + 0.5f * p[flMix]); }
        }
        wetPh = ph;
    }
};

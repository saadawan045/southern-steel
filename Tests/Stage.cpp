// SteelCheck --stage hum|faults|rates|soak|live ... : is it fit to play a show with?
#include "../Source/Plugin.h"
#include <iostream>
#include <new>
#include <thread>
#include <windows.h>
#include <psapi.h>
#include <avrt.h>
#pragma comment(lib, "avrt.lib")
#pragma comment(lib, "psapi.lib")
using namespace juce;
AudioProcessor* JUCE_CALLTYPE createPluginFilter();
void selectUnitForTest (AudioProcessorEditor&, int);

static thread_local bool onAudio = false; static std::atomic<int> audioAllocs { 0 };
void* operator new (size_t n) { if (onAudio) ++audioAllocs; if (void* p = std::malloc (n ? n : 1)) return p; throw std::bad_alloc(); }
void operator delete (void* p) noexcept { if (onAudio && p) ++audioAllocs; std::free (p); }
void operator delete (void* p, size_t) noexcept { if (onAudio && p) ++audioAllocs; std::free (p); }

namespace
{
int fails = 0; void check (bool ok, const String& s) { std::cout << (ok ? "PASS  " : "FAIL  ") << s << std::endl; if (! ok) ++fails; }
double dB (double x) { return 20 * std::log10 (x + 1e-12); }
std::vector<float> load (const char* path, double start, double len) { AudioFormatManager fm; fm.registerBasicFormats(); std::unique_ptr<AudioFormatReader> r (fm.createReaderFor (File (String::fromUTF8 (path)))); std::vector<float> v; if (! r) return v; const int64 s0 = (int64) (start * r->sampleRate); const int n = (int) jmin (r->lengthInSamples - s0, (int64) (len * r->sampleRate)); AudioBuffer<float> b ((int) r->numChannels, n); r->read (&b, 0, n, s0, true, true); v.assign (b.getReadPointer (0), b.getReadPointer (0) + n); return v; }
struct Rig
{
    std::unique_ptr<AudioProcessor> own { createPluginFilter() }; SteelProcessor& p { dynamic_cast<SteelProcessor&> (*own) }; MidiBuffer m;
    void set (const char* id, float v) { auto* q = p.state.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); }
    void start (double sr, int block, bool offline = true) { p.setNonRealtime (offline); p.setRateAndBufferSizeDetails (sr, block); p.prepareToPlay (sr, block); }
    std::vector<float> play (const std::vector<float>& x, int block = 256) { std::vector<float> o; o.reserve (x.size()); AudioBuffer<float> b (2, block); for (size_t i = 0; i + (size_t) block <= x.size(); i += (size_t) block) { for (int c = 0; c < 2; ++c) b.copyFrom (c, 0, x.data() + i, block); p.processBlock (b, m); o.insert (o.end(), b.getReadPointer (0), b.getReadPointer (0) + block); } return o; }
    int notches (std::vector<int>* hz = nullptr) { int n = 0; for (int i = 0; i < HumHunter::slots; ++i) if (p.engine.hum.depth[(size_t) i] > 0) { ++n; if (hz) hz->push_back (roundToInt (p.engine.hum.freq[(size_t) i].load())); } return n; }
};
double rms (const std::vector<float>& v, size_t a, size_t b) { double e = 0; b = jmin (b, v.size()); for (size_t i = a; i < b; ++i) e += (double) v[i] * v[i]; return dB (std::sqrt (e / jmax ((size_t) 1, b - a))); }
bool fine (const std::vector<float>& v) { for (auto x : v) if (! std::isfinite (x) || std::abs (x) > 1.0f) return false; return true; }
double tone (const std::vector<float>& v, size_t a, size_t n, double hz, double sr) { double re = 0, im = 0; for (size_t i = 0; i < n; ++i) { const double w = 0.5 - 0.5 * std::cos (MathConstants<double>::twoPi * i / n), t = MathConstants<double>::twoPi * hz * i / sr; re += w * v[a + i] * std::cos (t); im += w * v[a + i] * std::sin (t); } return dB (4 * std::sqrt (re * re + im * im) / n); }
double heard (const std::vector<float>& a, const std::vector<float>& b, size_t from, size_t to)      // difference in frequency content over time, ignoring phase
{
    dsp::FFT f (12); std::vector<float> x (8192), y (8192); double e = 0, r = 0; for (size_t o = from; o + 4096 < to; o += 2048) { for (size_t i = 0; i < 4096; ++i) { const float w = (float) (0.5 - 0.5 * std::cos (MathConstants<double>::twoPi * i / 4096)); x[i] = w * a[o + i]; y[i] = w * b[o + i]; x[i + 4096] = y[i + 4096] = 0; } f.performFrequencyOnlyForwardTransform (x.data(), true); f.performFrequencyOnlyForwardTransform (y.data(), true); for (int i = 2; i < 900; ++i) { e += std::pow (x[(size_t) i] - y[(size_t) i], 2); r += std::pow (y[(size_t) i], 2); } } return 10 * std::log10 (e / r);
}
std::vector<float> humSignal (double sr, double secs, double mains, double level) { std::vector<float> h ((size_t) (sr * secs)); Random r (3); const double rel[] = { 1, 0.55, 0.7, 0.3, 0.42, 0.2, 0.25 }; for (size_t i = 0; i < h.size(); ++i) { double y = 0; for (int k = 0; k < 7; ++k) y += rel[k] * std::sin (MathConstants<double>::twoPi * mains * (k + 1) * i / sr + k * 1.3); h[i] = (float) (level * (y + 0.01 * (r.nextDouble() - 0.5))); } return h; }

// --stage buzz riff.wav start idle.wav first last : a real guitar's recorded idle noise, then playing on top of it, then noise again
int buzzTests (const char* path, double at, const char* noise, int from, int to)
{
    const double sr = 44100; const size_t S = (size_t) sr; const auto hum = load (noise, 1, 16), riff = load (path, at, 9), all = load (noise, 1, 23); if (hum.size() < 16 * S || riff.size() < 9 * S) return 3;
    auto x = hum, clean = std::vector<float> (hum.size(), 0.0f); for (size_t i = 0; i < riff.size(); ++i) { x[i + 4 * S] += riff[i]; clean[i + 4 * S] = riff[i]; }
    for (int al = from; al <= to; ++al)
    {
        Rig g; g.p.applyPreset (al); g.set ("dblOn", 0); g.start (sr, 256); g.play (std::vector<float> (x.begin(), x.begin() + 4 * (std::ptrdiff_t) S)); const int found = g.notches(); const float learned = g.p.engine.learnedDb; g.start (sr, 256); const auto o = g.play (x); g.start (sr, 256); const auto ref = g.play (clean); g.start (sr, 256); const auto real = g.play (all);
        const size_t F = S / 20; double loud = -200; std::vector<double> a, b; for (size_t i = 0; i + F <= o.size(); i += F) { a.push_back (rms (o, i, i + F)); b.push_back (rms (ref, i, i + F)); loud = jmax (loud, b.back()); }
        int notes = 0, lost = 0; String gone; for (size_t i = 80; i < 260; ++i) if (b[i] > loud - 22 && rms (riff, (i - 80) * F, (i - 79) * F) > rms (hum, 0, S) + 8) { ++notes; if (a[i] < b[i] - 6) { ++lost; gone << " " << String (i * 0.05 - 4, 2) << ":" << roundToInt (rms (riff, (i - 80) * F, (i - 79) * F)); } }
        double first = -1; for (size_t i = 0; i < 80 && first < 0; ++i) { bool q = true; for (size_t k = i; k < 80; ++k) q = q && a[k] < loud - 60; if (q) first = i * 0.05; }
        int open = 0; for (size_t i = 0; i + F <= real.size(); i += F) if (i > 2 * S && rms (real, i, i + F) > loud - 60) ++open;
        const double before = rms (o, 2 * S, 4 * S) - loud, after = rms (o, 14 * S + S / 2, 16 * S) - loud;
        std::cout << String (presets()[(size_t) al].name).paddedRight (' ', 34) << "idle " << String (before, 0) << " dB, after playing " << String (after, 0) << " dB vs the riff; quiet after " << String (first, 2) << " s; noise got through " << String (open * 0.05, 2) << " of 21 s; notes lost " << lost << " of " << notes << "; notches " << found << ", gate learned " << String (learned, 0) << " dB" << std::endl; if (lost) std::cout << "      lost at (s:dry level)" << gone << std::endl;
        { std::vector<float> y (all.begin(), all.begin() + 5 * (std::ptrdiff_t) S); y.insert (y.end(), all.begin() + 18 * (std::ptrdiff_t) S, all.begin() + 22 * (std::ptrdiff_t) S); y.insert (y.end(), all.begin(), all.begin() + 5 * (std::ptrdiff_t) S); g.start (sr, 256); const auto z = g.play (y); int late = 0; for (size_t i = 9 * S; i + F <= z.size(); i += F) if (rms (z, i, i + F) > loud - 60) ++late; std::cout << "      after letting go of the strings: " << String (late * 0.05, 2) << " s of noise" << std::endl; check (late <= 4, "stays shut when you let go of the strings"); }
        const double tail = rms (ref, 14 * S + S / 2, 16 * S) - loud; std::cout << "      reverb left at that point without any noise: " << String (tail, 1) << " dB" << std::endl; check (before < -60 && after < jmax (-60.0, tail + 1.5) && open <= 4, "silent when you are not playing"); check (lost * 50 <= notes, "playing gets through"); check (fine (o), "valid audio");
    }
    return fails;
}

int humTests (const char* path, double at)
{
    const double sr = 48000; const auto dry = load (path, at, 12); if (dry.empty()) return 3; Rig g; const size_t S = (size_t) sr;
    for (double mains : { 60.0, 50.0 })
    {
        const auto hum = humSignal (sr, 6 + 12 + 3, mains, 0.006); auto x = hum; for (size_t i = 0; i < dry.size(); ++i) x[i + 6 * S] += dry[i];
        auto clean = std::vector<float> (x.size(), 0.0f); for (size_t i = 0; i < dry.size(); ++i) clean[i + 6 * S] = dry[i];
        double quiet[2], play[2]; for (int mode = 0; mode < 2; ++mode) { g.p.applyPreset (6); g.set ("dblOn", 0); g.set ("wetAmp", 0); g.set ("humMode", (float) mode); g.start (sr, 256); auto o = g.play (x); g.start (sr, 256); auto ref = g.play (clean); quiet[mode] = rms (o, 4 * S, 6 * S); play[mode] = heard (o, ref, 7 * S, 17 * S); check (fine (o), "hum mode " + String (mode) + " output is valid"); }
        std::cout << "      " << mains << " Hz hum at " << String (rms (hum, 0, S), 0) << " dB: silence level " << String (quiet[0], 0) << " dB without the filter, " << String (quiet[1], 0) << " dB with it; difference from hum-free playing " << String (play[0], 1) << " dB -> " << String (play[1], 1) << " dB" << std::endl;
        check (quiet[1] < -80, "loud " + String (mains, 0) + " Hz hum that held the gate open is now silent between songs"); check (play[1] < play[0] + 1.5, "the filter barely alters the played tone, even with notes right beside the hum (" + String (mains, 0) + " Hz)");
        { double left = 0, was = 0; std::vector<float> out[2]; for (int with = 0; with < 2; ++with) { Rig q; q.p.applyPreset (5); for (int b = 0; b < numB; ++b) q.set (kParams[kOnParam[b]].id, 0); q.set ("outLvl", 0); q.start (sr, 256); auto y = x; if (! with) for (size_t i = 6 * S; i < y.size(); ++i) y[i] = clean[i]; for (auto& v : y) v *= 0.5f; out[with] = q.play (y); } for (size_t i = 9 * S; i < 17 * S; ++i) { left += std::pow (out[1][i] - out[0][i], 2); was += std::pow (0.5 * hum[i], 2); } const double cut = 10 * std::log10 (left / was); check (cut < -20, "hum underneath your playing is cut by " + String (-cut, 0) + " dB before it reaches the amp"); }
        g.set ("humMode", 1); g.start (sr, 256); g.play (std::vector<float> (x.begin(), x.begin() + 6 * (std::ptrdiff_t) S)); std::vector<int> hz; g.notches (&hz); String s; for (auto h : hz) s << h << " "; std::cout << "      found: " << s << "Hz" << std::endl; check (hz.size() >= 6, "finds the hum and its harmonics");
        const double before = g.notches(); g.play (dry); check (g.notches() == before, "notches hold still while you play"); g.play (std::vector<float> (4 * S, 0.0f)); check (g.notches() == 0, "notches let go once the hum is gone");
    }
    { g.set ("humMode", 1); g.start (sr, 256); int worst = 0; for (double st : { at, 40.0, 70.0, 150.0, 180.0 }) { const auto d = load (path, st, 20); for (size_t i = 0; i + 12000 <= d.size(); i += 12000) { g.play (std::vector<float> (d.begin() + (std::ptrdiff_t) i, d.begin() + (std::ptrdiff_t) i + 12000), 240); worst = jmax (worst, g.notches()); } } check (worst == 0, "100 seconds of your real playing never triggers a false notch (most at once: " + String (worst) + ")"); }
    { std::vector<float> note ((size_t) (8 * S)); for (size_t i = 0; i < note.size(); ++i) { const double t = i / sr; double y = 0; for (int k = 1; k < 9; ++k) y += std::exp (-t * (0.25 + 0.05 * k)) * std::sin (MathConstants<double>::twoPi * 110 * k * t) / k; note[i] = (float) (0.25 * y); } for (int mode : { 1, 2 }) { g.set ("humMode", (float) mode); g.start (sr, 256); int worst = 0; for (size_t i = 0; i + 12000 <= note.size(); i += 12000) { g.play (std::vector<float> (note.begin() + (std::ptrdiff_t) i, note.begin() + (std::ptrdiff_t) i + 12000), 240); worst = jmax (worst, g.notches()); } check (worst == 0, "an 8 second sustained note is left alone in mode " + String (mode) + " (" + String (worst) + ")"); } }
    { std::vector<float> sq ((size_t) (5 * S)); for (size_t i = 0; i < sq.size(); ++i) sq[i] = 0.2f * (float) std::sin (MathConstants<double>::twoPi * 2350 * i / sr); for (int mode : { 1, 2 }) { g.set ("humMode", (float) mode); g.start (sr, 256); g.play (sq); check (g.notches() == (mode == 2 ? 1 : 0), mode == 2 ? "Hum + Squeal catches a steady 2350 Hz squeal" : "Hum mode leaves deliberate feedback alone"); } g.play (std::vector<float> (6 * S, 0.0f)); check (g.notches() == 0, "the squeal notch lets go afterwards"); }
    { Rig q; q.p.applyPreset (5); for (int b = 0; b < numB; ++b) q.set (kParams[kOnParam[b]].id, 0); q.set ("outLvl", 0); q.start (sr, 256); q.play (humSignal (sr, 5, 60, 0.006)); std::vector<float> t ((size_t) S); auto loss = [&] (double hz) { for (size_t i = 0; i < t.size(); ++i) t[i] = 0.3f * (float) std::sin (MathConstants<double>::twoPi * hz * i / sr); auto o = q.play (t); return tone (o, S / 2, S / 4, hz, sr) - tone (t, S / 2, S / 4, hz, sr); }; std::cout << "      cost to nearby notes:"; double worst = 0; for (auto [n, f] : { std::pair<const char*, double> { "D2", 73.42 }, { "E2", 82.41 }, { "A2", 110.0 }, { "B2", 123.47 }, { "D3", 146.83 }, { "F#3", 185.0 }, { "B3", 246.94 } }) { const double l = loss (f); worst = jmin (worst, l); std::cout << " " << n << " " << String (l, 1); } std::cout << " dB" << std::endl; check (worst > -3, "notches take less than 3 dB off the nearest real notes"); }
    return fails;
}

int faultTests (const char* path, double at)
{
    const double sr = 48000; const size_t S = 48000; const auto dry = load (path, at, 6); if (dry.empty()) return 3;
    for (int b = 0; b < numB; ++b)
    {
        Rig g; g.p.applyPreset (6); for (int k = 0; k < numB; ++k) g.set (kParams[kOnParam[k]].id, 1); g.set ("whPitch", 0); g.start (sr, 64); auto a = g.play (std::vector<float> (dry.begin(), dry.begin() + 2 * (std::ptrdiff_t) S), 64); const int f0 = g.p.engine.faults; g.p.engine.testFault = b; auto o = g.play (std::vector<float> (dry.begin() + 2 * (std::ptrdiff_t) S, dry.end()), 64);
        size_t back = 0; for (size_t i = 0; i + 240 < o.size(); i += 240) if (rms (o, i, i + 240) > -45) { back = i; if (i > 0 || rms (o, 240, 480) > -45) break; } const bool saw = g.p.engine.faults > f0; double low = 0; for (size_t i = 4800; i + 4800 < o.size(); i += 4800) low = jmin (low, rms (o, i, i + 4800));
        check (fine (a) && fine (o) && saw && back < S / 10 && low > -45, String (kParams[kOnParam[b]].name).upToLastOccurrenceOf (" On", false, false) + " corrupted mid-song: caught, audio back within " + String (back * 1000.0 / sr, 0) + " ms");
    }
    { Rig g; g.p.applyPreset (6); g.set ("flOn", 1); g.start (sr, 64); std::vector<float> all; int most = 0; std::vector<float> two; for (int k = 0; k < 5; ++k) two.insert (two.end(), dry.begin(), dry.end()); for (size_t i = 0; i + 4800 <= two.size(); i += 4800) { if (i < 6 * 4800) g.p.engine.testFault = bFlanger; auto o = g.play (std::vector<float> (two.begin() + (std::ptrdiff_t) i, two.begin() + (std::ptrdiff_t) i + 4800), 64); most = jmax (most, g.p.engine.resting.load()); all.insert (all.end(), o.begin(), o.end()); } check (most == 1 && g.p.engine.resting == 0 && fine (all), "a unit that keeps failing is rested, then brought back"); check (rms (all, 6 * S, 8 * S) > -30, "the rest of the rig plays on meanwhile"); }
    { Rig g; g.p.applyPreset (5); g.start (sr, 128); auto bad = dry; Random r (4); for (int k = 0; k < 300; ++k) { const float junk[] = { std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(), -1e30f, 1e-42f, 50.0f }; bad[(size_t) r.nextInt ((int) bad.size())] = junk[k % 5]; } auto o = g.play (bad, 128); check (fine (o) && rms (o, 2 * S, 5 * S) > -30, "300 corrupt samples from the interface do not stop the sound"); }
    return fails;
}

int rateTests (const char* path, double at)
{
    const auto dry = load (path, at, 1); if (dry.empty()) return 3; Rig g; bool ok = true; int n = 0; Random r (9); double worst = 0;
    for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 }) for (int bl : { 1, 16, 17, 32, 64, 100, 128, 480, 512, 1024, 4096 }) { g.p.applyPreset (n % 11); g.start (sr, bl); std::vector<float> d (dry.begin(), dry.begin() + (bl == 1 ? 4800 : 24000)); const auto t = Time::getMillisecondCounterHiRes(); auto o = g.play (d, bl); const double load = (Time::getMillisecondCounterHiRes() - t) / (d.size() / sr * 1000); if (bl >= 32) worst = jmax (worst, load); ok = ok && fine (o); ++n; }
    check (ok, String (n) + " sample rate and buffer combinations run clean"); std::cout << "      heaviest combination uses " << String (worst * 100, 0) << "% of the available time" << std::endl;
    { bool good = true; for (int k = 0; k < 60; ++k) { g.start (r.nextBool() ? 48000 : 96000, 32 << r.nextInt (6)); auto o = g.play (std::vector<float> (dry.begin(), dry.begin() + 8192), 32); good = good && fine (o); g.p.releaseResources(); if (k % 3 == 0) g.p.reset(); } check (good, "60 device restarts in a row"); }
    { g.p.applyPreset (6); g.set ("rvOn", 1); g.set ("dlOn", 1); g.start (48000, 64); auto time = [&] (const std::vector<float>& x) { const auto t = Time::getMillisecondCounterHiRes(); g.play (x, 64); return (Time::getMillisecondCounterHiRes() - t) / (x.size() / 48.0); }; const double a = time (dry); std::vector<float> z (48000 * 20, 0.0f); const double b = time (z), c = time (std::vector<float> (48000, 0.0f)); check (c < a * 1.6, "no slowdown as sound fades to silence (" + String (a * 100, 1) + "% playing, " + String (jmax (b, c) * 100, 1) + "% silent)"); }
    { g.p.applyPreset (6); for (int k = 0; k < numB; ++k) g.set (kParams[kOnParam[k]].id, 1); g.start (48000, 128, false); AudioBuffer<float> b (2, 128); audioAllocs = 0; for (int k = 0; k < 300; ++k) { if (k % 25 == 0) { g.p.applyPreset (k / 25 % 11); g.p.moveBlock (k % numB, (k + 5) % numB); } for (int c = 0; c < 2; ++c) b.copyFrom (c, 0, dry.data() + k * 128 % 40000, 128); onAudio = true; g.p.processBlock (b, g.m); onAudio = false; } check (audioAllocs == 0, "audio thread never touches the memory allocator (" + String (audioAllocs.load()) + ")"); }
    return fails;
}

int profile (const char* path)
{
    { auto t = [] (const char* n, auto f) { const auto a = Time::getMillisecondCounterHiRes(); f(); std::cout << "      " << n << ": " << String (Time::getMillisecondCounterHiRes() - a, 0) << " ms" << std::endl; }; Rig g;
      t ("default font", [] { Font f (FontOptions (12.0f)); f.getTypefacePtr(); }); for (auto* n : { "Franklin Gothic Medium", "Ink Free", "Courier New", "Georgia" }) t (n, [n] { Font f (FontOptions (n, 12.0f, 0)); f.getTypefacePtr(); });
      std::unique_ptr<AudioProcessorEditor> e; t ("editor", [&] { e.reset (g.p.createEditor()); }); e.reset(); t ("editor again", [&] { e.reset (g.p.createEditor()); }); }
    const auto dry = load (path, 106, 8); SetThreadPriority (GetCurrentThread(), THREAD_PRIORITY_HIGHEST); const double sr = 48000; AudioBuffer<float> b (2, 64);
    for (int w = 0; w < 6; ++w)
    {
        const char* nm[] = { "standard tone", "every unit on", "every unit on, amp in stereo", "switching albums", "all knobs moving", "loaded cabinet IR" }; Rig g; g.p.applyPreset (6); if (w == 1 || w == 2 || w == 4) for (int k = 0; k < numB; ++k) g.set (kParams[kOnParam[k]].id, 1); if (w == 2) { for (int i = 0; i < numB; ++i) if (g.p.blockAt (i) == bChorus) { g.p.moveBlock (i, 0); break; } } g.start (sr, 64, false); if (w == 5) { AudioBuffer<float> ir (1, 9600); Random r (1); for (int k = 0; k < 9600; ++k) ir.setSample (0, k, (r.nextFloat() - 0.5f) * std::exp (-k / 900.0f)); auto f = File::getSpecialLocation (File::tempDirectory).getChildFile ("steel_prof.wav"); f.deleteFile(); { WavAudioFormat wf; std::unique_ptr<AudioFormatWriter> wr (wf.createWriterFor (new FileOutputStream (f), sr, 1, 24, {}, 0)); wr->writeFromAudioSampleBuffer (ir, 0, 9600); } g.p.loadIr (f); g.set ("cabMode", 1); Thread::sleep (200); f.deleteFile(); }
        std::vector<double> c; for (size_t i = 0; i + 64 <= dry.size(); i += 64) { const int k = (int) (i / 64); if (w == 3 && k % 60 == 0) g.p.applyPreset (k / 60 % 11); if (w == 4) for (int q = 0; q < numP; ++q) if (! kParams[q].choices && q != outLvl && q != inTrim) g.p.state.getParameter (kParams[q].id)->setValueNotifyingHost (0.5f + 0.4f * (float) std::sin (k * 0.02 + q)); for (int h = 0; h < 2; ++h) b.copyFrom (h, 0, dry.data() + i, 64); const auto t = Time::getMillisecondCounterHiRes(); g.p.processBlock (b, g.m); c.push_back (Time::getMillisecondCounterHiRes() - t); }
        std::sort (c.begin(), c.end()); std::cout << "      " << String (nm[w]).paddedRight (' ', 30) << " typical " << String (c[c.size() / 2], 3) << "  99.9% " << String (c[(size_t) (c.size() * 0.999)], 3) << "  worst " << String (c.back(), 3) << " ms of 1.33" << std::endl;
    }
    return 0;
}

size_t memory() { PROCESS_MEMORY_COUNTERS c {}; GetProcessMemoryInfo (GetCurrentProcess(), &c, sizeof (c)); return c.PagefileUsage; }

int soak (const char* path, double minutes, int seed)      // simulated hours, with a player who will not leave it alone
{
    const double sr = 48000; auto dry = load (path, 20, 190); if (dry.empty()) return 3; Rig g; Random r (seed); g.p.applyPreset (seed % 11); g.start (sr, 128); AudioBuffer<float> b (2, 128); const int64 blocks = (int64) (minutes * 60 * sr / 128); bool ok = true; double first = 0, last = 0, longest = 0, gap = 0; size_t m0 = 0; int changes = 0; int64 pos = 0; const int64 tenth = blocks / 10; auto t0 = Time::getMillisecondCounterHiRes(); double inLoud = 0;
    for (int64 k = 0; k < blocks; ++k)
    {
        if (k % 4000 == 3999) { ++changes; switch (r.nextInt (6)) { case 0: g.p.applyPreset (r.nextInt (11)); break; case 1: g.p.moveBlock (r.nextInt (numB), r.nextInt (numB)); break; case 2: { MemoryBlock s; g.p.getStateInformation (s); g.p.setStateInformation (s.getData(), (int) s.getSize()); break; } case 3: { const int q = r.nextInt (numB); if (q != bAmp && q != bGate) g.set (kParams[kOnParam[q]].id, (float) r.nextInt (2)); break; } case 4: g.set ("gain", 4 + r.nextFloat() * 6); break; default: g.p.applyPreset (g.p.album()); } }
        if (k == tenth) { first = Time::getMillisecondCounterHiRes() - t0; m0 = memory(); }
        for (int c = 0; c < 2; ++c) b.copyFrom (c, 0, dry.data() + pos, 128); float ip = 0; for (int i = 0; i < 128; ++i) ip = jmax (ip, std::abs (dry[(size_t) (pos + i)])); inLoud = 0.9 * inLoud + 0.1 * ip; pos += 128; if (pos + 128 > (int64) dry.size()) pos = 0;
        g.p.processBlock (b, g.m); const float pk = b.getMagnitude (0, 128); if (! (pk <= 1.0f)) ok = false; if (inLoud > 0.03 && ip > 0.02f && pk < 0.002f) { gap += 128 / sr * 1000; longest = jmax (longest, gap); } else gap = 0;
    }
    // Different albums and pedals cost different amounts, so compare with a fresh copy on the very same settings.
    juce::ignoreUnused (first); { Rig h; MemoryBlock st; g.p.getStateInformation (st); h.p.setStateInformation (st.getData(), (int) st.getSize()); h.start (sr, 128); first = last = 1e9; const std::vector<float> bit (dry.begin(), dry.begin() + 4 * (std::ptrdiff_t) sr); for (int i = 0; i < 4; ++i) { auto t = Time::getMillisecondCounterHiRes(); h.play (bit, 128); first = jmin (first, Time::getMillisecondCounterHiRes() - t); t = Time::getMillisecondCounterHiRes(); g.play (bit, 128); last = jmin (last, Time::getMillisecondCounterHiRes() - t); } }
    const double grown = ((double) memory() - (double) m0) / 1048576;
    check (ok, String (minutes, 0) + " min of playing, " + String (changes) + " changes: every sample valid"); check (g.p.engine.faults == 0, "no internal faults (" + String (g.p.engine.faults.load()) + ")"); check (longest < 60, "longest dropout while playing " + String (longest, 0) + " ms"); check (last < first * 1.25, "speed holds: 4 s of playing takes a fresh copy " + String (first, 0) + " ms, this one " + String (last, 0) + " ms"); check (grown < 8, "memory growth " + String (grown, 1) + " MB");
    return fails;
}

static void waitUntil (HANDLE t, double when) { const double ms = when - Time::getMillisecondCounterHiRes(); if (ms <= 0) return; LARGE_INTEGER d; d.QuadPart = -(LONGLONG) (ms * 10000); SetWaitableTimer (t, &d, 0, nullptr, nullptr, FALSE); WaitForSingleObject (t, INFINITE); }
static std::atomic<const char*> doing { "" };
int live (const char* path, double seconds, int seed, int only, int bl)               // real time, high priority, while the interface is abused
{
    ScopedJuceInitialiser_GUI gui; const double sr = 48000; auto dry = load (path, 100, 40); if (dry.empty()) return 3; Rig g; g.p.applyPreset (6); g.start (sr, bl, false); std::atomic<bool> stop { false }; std::vector<float> cost; cost.reserve ((size_t) (seconds * sr / bl) + 10000); std::atomic<bool> bad { false }; audioAllocs = 0; std::atomic<int64> count { 0 };
    double worstOwn = 0, lateWall[8] {}, lateOwn[8] {}; const char* lateWhat[8] {}; int nLate = 0;
    std::thread audio ([&] { double next = 0; DWORD task = 0; AvSetMmThreadCharacteristicsA ("Pro Audio", &task); /* the scheduling class REAPER and ASIO drivers use */ ULONG64 c0 = 0, c1 = 0; double cyc = 0; { QueryThreadCycleTime (GetCurrentThread(), &c0); const auto t = Time::getMillisecondCounterHiRes(); while (Time::getMillisecondCounterHiRes() < t + 50) {} QueryThreadCycleTime (GetCurrentThread(), &c1); cyc = (c1 - c0) / 50.0; } next = 0; HANDLE timer = CreateWaitableTimerExW (nullptr, nullptr, 0x2 /* high resolution */, TIMER_ALL_ACCESS); AudioBuffer<float> b (2, bl); size_t pos = 0; const double step = bl / sr * 1000; double next2 = Time::getMillisecondCounterHiRes() + 60; next = next2; while (! stop) { waitUntil (timer, next); next += step; for (int c = 0; c < 2; ++c) b.copyFrom (c, 0, dry.data() + pos, bl); pos = (pos + bl) % (dry.size() - bl); const auto t = Time::getMillisecondCounterHiRes(); QueryThreadCycleTime (GetCurrentThread(), &c0); onAudio = true; g.p.processBlock (b, g.m); onAudio = false; const auto e = Time::getMillisecondCounterHiRes(); QueryThreadCycleTime (GetCurrentThread(), &c1); const double own = (c1 - c0) / cyc; worstOwn = jmax (worstOwn, own); if (e - t > step && nLate < 8) { lateWhat[nLate] = doing; lateWall[nLate] = e - t; lateOwn[nLate++] = own; } if (cost.size() < cost.capacity()) cost.push_back ((float) (e - t)); if (e > next + 20) next = e; if (! (b.getMagnitude (0, bl) <= 1.0f)) bad = true; ++count; } });
    SystemStats::setApplicationCrashHandler ([] (void*) { std::cout << "CRASH during: " << doing.load() << (onAudio ? " (audio thread)" : "") << "\n" << SystemStats::getStackBacktrace() << std::endl; });
    // Control: the same schedule and priority with plain arithmetic instead of the plugin. It shows what Windows alone does to the timing.
    std::atomic<int> controlLate { 0 }; std::thread control ([&] { DWORD task = 0; AvSetMmThreadCharacteristicsA ("Pro Audio", &task); HANDLE timer = CreateWaitableTimerExW (nullptr, nullptr, 0x2, TIMER_ALL_ACCESS); const double step = bl / sr * 1000; double next = Time::getMillisecondCounterHiRes() + 100; volatile double sink = 0; while (! stop) { waitUntil (timer, next); next += step; const auto t = Time::getMillisecondCounterHiRes(); for (int i = 0; i < 30000; ++i) sink = sink + i * 0.5; const auto e = Time::getMillisecondCounterHiRes(); if (e - t > step) ++controlLate; if (e > next + 20) next = e; } });
    Random r (seed); std::unique_ptr<AudioProcessorEditor> ed; auto closeWindow = [&] { if (ed) { g.p.editorBeingDeleted (ed.get()); ed.reset(); } };      // as every host does
    const auto end = Time::getMillisecondCounterHiRes() + seconds * 1000; double slow = 0, firstMs = 0; bool opened = false; String slowest; int acts = 0; auto ir = File::getSpecialLocation (File::tempDirectory).getChildFile ("steel_stage_ir.wav"); { ir.deleteFile(); WavAudioFormat w; AudioBuffer<float> i (1, 4800); Random q (1); for (int k = 0; k < 4800; ++k) i.setSample (0, k, (q.nextFloat() - 0.5f) * std::exp (-k / 300.0f)); std::unique_ptr<AudioFormatWriter> wr (w.createWriterFor (new FileOutputStream (ir), sr, 1, 24, {}, 0)); wr->writeFromAudioSampleBuffer (i, 0, 4800); }
    while (Time::getMillisecondCounterHiRes() < end)
    {
        const int a = only >= 10 ? only - 10 : only >= 0 && r.nextInt (4) ? only : r.nextInt (9); const char* nm[] = { "album", "move", "save+load", "open window", "close window", "knob", "impulse response", "learn", "select unit" }; doing = nm[a]; const auto t = Time::getMillisecondCounterHiRes();
        switch (a) { case 0: g.p.applyPreset (r.nextInt (11)); break; case 1: g.p.moveBlock (r.nextInt (numB), r.nextInt (numB)); break; case 2: { MemoryBlock s; g.p.getStateInformation (s); g.p.setStateInformation (s.getData(), (int) s.getSize()); break; } case 3: if (! ed) { const auto q0 = Time::getMillisecondCounterHiRes(); ed.reset (g.p.createEditorIfNeeded()); const auto q1 = Time::getMillisecondCounterHiRes(); ed->addToDesktop (0); const auto q2 = Time::getMillisecondCounterHiRes(); ed->setVisible (true); const auto q3 = Time::getMillisecondCounterHiRes(); if (q3 - q0 > 150) std::cout << "      window: build " << String (q1 - q0, 0) << " ms, attach " << String (q2 - q1, 0) << " ms, show " << String (q3 - q2, 0) << " ms" << std::endl; } break; case 4: closeWindow(); break; case 5: for (int k = 0; k < 20; ++k) { const int i = r.nextInt (numP); if (i != outLvl && i != inTrim) g.p.state.getParameter (kParams[i].id)->setValueNotifyingHost (r.nextFloat()); } break; case 6: g.p.loadIr (ir); g.set ("cabMode", (float) r.nextInt (2)); break; case 7: g.p.loadReference (ir); g.p.startLearning(); break; default: if (ed) selectUnitForTest (*ed, r.nextInt (numB)); }
        const double ms = Time::getMillisecondCounterHiRes() - t; const bool firstOpen = a == 3 && ! opened; opened = opened || a == 3; if (firstOpen) firstMs = ms; else if (ms > slow) { slow = ms; slowest = nm[a]; } ++acts; MessageManager::getInstance()->runDispatchLoopUntil (25);
    }
    closeWindow(); stop = true; audio.join(); control.join(); ir.deleteFile(); const double limit = bl / sr * 1000; int late = 0; for (auto c : cost) late += c > limit; auto s = cost; std::sort (s.begin(), s.end()); const float p999 = s[(size_t) (0.999 * (s.size() - 1))];
    std::cout << "      " << acts << " actions against " << count.load() << " live blocks of " << String (limit, 2) << " ms; typical " << String (s[s.size() / 2], 3) << " ms, 99.9% under " << String (p999, 3) << " ms, worst " << String (s.back(), 2) << " ms, late " << late << "; first window " << String (firstMs, 0) << " ms (graphics start-up, once per session); slowest action after that: " << slowest << " " << String (slow, 0) << " ms" << std::endl;
    std::cout << "      most processor time any block needed: " << String (worstOwn, 2) << " ms" << std::endl; for (int i = 0; i < nLate; ++i) std::cout << "      late: " << String (lateWall[i], 2) << " ms on the clock, " << String (lateOwn[i], 2) << " ms of work, during " << lateWhat[i] << std::endl;
    check (! bad, "every live block is valid audio"); check (worstOwn < limit, "no block needs more time than a " + String (bl) + "-sample buffer allows"); check (late <= controlLate + 2, "audio is no later than plain arithmetic would be (" + String (late) + " late, control " + String (controlLate.load()) + ", of " + String ((int) cost.size()) + ")"); check (audioAllocs == 0, "no memory allocation on the live audio thread (" + String (audioAllocs.load()) + ")"); check (slow < 500 && firstMs < 3000, "interface never freezes"); check (g.p.engine.faults == 0, "no internal faults (" + String (g.p.engine.faults.load()) + ")");
    return fails;
}
}

int stage (int argc, char** argv)
{
    const String w (argv[2]); if (argc < 4) return 2; const double a = argc > 4 ? String (argv[4]).getDoubleValue() : 0; int r = 2;
    if (w == "live") r = live (argv[3], a, argc > 5 ? String (argv[5]).getIntValue() : 2, argc > 6 ? String (argv[6]).getIntValue() : -1, argc > 7 ? String (argv[7]).getIntValue() : 64); else { ScopedJuceInitialiser_GUI gui; if (w == "profile") r = profile (argv[3]); if (w == "buzz" && argc > 7) r = buzzTests (argv[3], a, argv[5], String (argv[6]).getIntValue(), String (argv[7]).getIntValue()); if (w == "hum") r = humTests (argv[3], a); if (w == "faults") r = faultTests (argv[3], a); if (w == "rates") r = rateTests (argv[3], a); if (w == "soak") r = soak (argv[3], a, argc > 5 ? String (argv[5]).getIntValue() : 1); }
    std::cout << (r ? "FAILED " + String (r) : String ("ALL PASSED")) << "  [" << w << "]" << std::endl; return r;
}

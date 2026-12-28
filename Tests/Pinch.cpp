// SteelCheck --pinch dry.wav [album] [other amp.vst3 [param=value ...]] : do pinch harmonics get through?
#include "../Source/Plugin.h"
#include <iostream>
using namespace juce;
AudioProcessor* JUCE_CALLTYPE createPluginFilter();
namespace
{
constexpr int ord = 12, N = 1 << ord, H = 1024;
struct Event { int a, b; double hz, over; };
using Spec = std::vector<std::vector<float>>;
Spec stft (const std::vector<float>& x) { dsp::FFT f (ord); Spec s; std::vector<float> t ((size_t) N * 2); for (size_t o = 0; o + N <= x.size(); o += H) { std::fill (t.begin(), t.end(), 0.0f); for (int i = 0; i < N; ++i) t[(size_t) i] = x[o + (size_t) i] * (float) (0.5 - 0.5 * std::cos (MathConstants<double>::twoPi * i / N)) * 4.0f / N; f.performFrequencyOnlyForwardTransform (t.data(), true); s.emplace_back (t.begin(), t.begin() + N / 2); } return s; }
double band (const std::vector<float>& m, double sr, double lo, double hi) { double e = 1e-14; for (int i = jmax (1, (int) (lo * N / sr)); i <= jmin (N / 2 - 1, (int) (hi * N / sr)); ++i) e += 0.5 * m[(size_t) i] * m[(size_t) i]; return 10 * std::log10 (e); }
double peakHz (const std::vector<float>& m, double sr, double lo, double hi, double& level) { int b = 1; for (int i = (int) (lo * N / sr); i < (int) (hi * N / sr); ++i) if (m[(size_t) i] > m[(size_t) b] || b == 1) b = i; level = 20 * std::log10 (m[(size_t) b] + 1e-9); return b * sr / N; }
std::vector<Event> find (const Spec& s, double sr)
{
    std::vector<Event> e; int start = -1; double f0 = 0, best = -99;
    for (int i = 0; i <= (int) s.size(); ++i)
    {
        bool on = false; double hz = 0, over = -99;
        if (i < (int) s.size()) { double hi, lo; hz = peakHz (s[(size_t) i], sr, 550, 5000, hi); peakHz (s[(size_t) i], sr, 65, 500, lo); over = hi - lo; on = over > 0 && band (s[(size_t) i], sr, 65, 8000) > -58 && (start < 0 || std::abs (hz / f0 - 1) < 0.08); }
        if (on) { if (start < 0) { start = i; f0 = hz; best = over; } best = jmax (best, over); }
        else if (start >= 0) { if (i - start >= 4) e.push_back ({ start, i, f0, best }); start = -1; best = -99; }
    }
    return e;
}
std::vector<float> through (AudioProcessor& p, const std::vector<float>& x, double sr)
{
    p.setNonRealtime (true); p.setRateAndBufferSizeDetails (sr, 256); p.prepareToPlay (sr, 256); const int ch = jmax (2, p.getTotalNumInputChannels(), p.getTotalNumOutputChannels()), lat = p.getLatencySamples(); std::vector<float> o; MidiBuffer m; AudioBuffer<float> b (ch, 256);
    for (size_t i = 0; i < x.size() + (size_t) lat; i += 256) { b.clear(); for (int c = 0; c < 2; ++c) for (int k = 0; k < 256; ++k) b.setSample (c, k, i + (size_t) k < x.size() ? x[i + (size_t) k] : 0.0f); p.processBlock (b, m); o.insert (o.end(), b.getReadPointer (0), b.getReadPointer (0) + 256); }
    o.erase (o.begin(), o.begin() + lat); o.resize (x.size()); return o;
}
void report (const String& name, const std::vector<float>& y, const std::vector<Event>& ev, double sr)
{
    const auto s = stft (earWeighted (y.data(), (int) y.size(), sr)); std::vector<double> lv; for (auto& f : s) lv.push_back (band (f, sr, 65, 9000)); auto q = lv; std::sort (q.begin(), q.end()); const double riff = q[(size_t) (q.size() * 0.75)];
    double line = 0, clear = 0, hold = 0; for (auto& e : ev)
    {
        double pk = -200, cl = -99; for (int i = e.a; i < e.b && i < (int) s.size(); ++i) { const auto& f = s[(size_t) i]; const double v = band (f, sr, e.hz * 0.965, e.hz * 1.035), near = 10 * std::log10 (std::pow (10.0, band (f, sr, e.hz * 0.6, e.hz * 0.95) / 10) + std::pow (10.0, band (f, sr, e.hz * 1.05, e.hz * 1.7) / 10)); pk = jmax (pk, v); cl = jmax (cl, v - near); }
        int k = e.a; while (k < (int) s.size() && k < e.a + 60 && band (s[(size_t) k], sr, e.hz * 0.965, e.hz * 1.035) > pk - 10) ++k; line += pk - riff; clear += cl; hold += (k - e.a) * H / sr;
    }
    const double n = (double) jmax ((size_t) 1, ev.size()); std::cout << name.paddedRight (' ', 34) << String (line / n, 1).paddedLeft (' ', 9) << String (clear / n, 1).paddedLeft (' ', 10) << String (1000 * hold / n, 0).paddedLeft (' ', 9) << "   sound range " << String (q[(size_t) (q.size() * 0.9)] - q[(size_t) (q.size() * 0.45)], 1) << std::endl;
}
}
int pinch (int argc, char** argv)
{
    AudioFormatManager fm; fm.registerBasicFormats(); std::unique_ptr<AudioFormatReader> r (fm.createReaderFor (File (String::fromUTF8 (argv[2])))); if (! r) return 3; const double sr = r->sampleRate; AudioBuffer<float> b ((int) r->numChannels, (int) r->lengthInSamples); r->read (&b, 0, b.getNumSamples(), 0, true, true); std::vector<float> x (b.getReadPointer (0), b.getReadPointer (0) + b.getNumSamples());
    const auto ds = stft (x); const auto ev = find (ds, sr); std::cout << ev.size() << " squeals in the dry take\n"; for (auto& e : ev) std::cout << "  " << String (e.a * H / sr, 2) << " s  " << roundToInt (e.hz) << " Hz, " << String (e.over, 0) << " dB over the note, " << roundToInt ((e.b - e.a) * H / sr * 1000) << " ms, level " << String (band (ds[(size_t) e.a + 1], sr, 65, 8000), 0) << "\n";
    std::cout << "\n                                   squeal     stands   lasts ms\n                                   vs riff    out by" << std::endl; report ("dry guitar", x, ev, sr);
    std::unique_ptr<AudioProcessor> own (createPluginFilter()); auto& p = dynamic_cast<SteelProcessor&> (*own); auto set = [&] (const char* id, float v) { auto* q = p.state.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
    const int al2 = argc > 3 ? String (argv[3]).getIntValue() : 4, al = jmax (0, al2); auto base = [&] { p.applyPreset (al); set ("dblOn", 0); };
    base(); report ("this plugin: " + String (presets()[(size_t) al].name), through (p, x, sr), ev, sr);
    if (al2 < 0) { for (int i = 0; i < 11; ++i) { p.applyPreset (i); set ("dblOn", 0); report (presets()[(size_t) i].name, through (p, x, sr), ev, sr); } return 0; }
    const std::pair<const char*, const char*> off[] = { { "gateOn", "  without gate" }, { "pqOn", "  without parametric EQ" }, { "mxrOn", "  without six band EQ" }, { "mqOn", "  without album curve" }, { "cabOn", "  without cabinet" }, { "rvOn", "  without reverb" } }; for (auto& o : off) { base(); set (o.first, 0); report (o.second, through (p, x, sr), ev, sr); }
    { base(); set ("squeal", 0); const auto s0 = stft (through (p, x, sr)); set ("squeal", 10); const auto s1 = stft (through (p, x, sr)); std::vector<char> in (ds.size(), 0); for (auto& e : ev) for (int i = e.a; i < e.b; ++i) in[(size_t) i] = 1; double g[2] {}, hit[2] {}; int n[2] {}; for (size_t i = 0; i < ds.size(); ++i) if (band (ds[i], sr, 65, 8000) > -55) { const double d = band (s1[i], sr, 65, 9000) - band (s0[i], sr, 65, 9000); g[(int) in[i]] += d; hit[(int) in[i]] += d > 3; ++n[(int) in[i]]; }
      std::cout << "squeal knob lifts squeals by " << String (g[1] / n[1], 1) << " dB (" << roundToInt (100 * hit[1] / n[1]) << "% of the time), everything else by " << String (g[0] / n[0], 1) << " dB (" << roundToInt (100 * hit[0] / n[0]) << "%)" << std::endl; }
    for (float q : { 0.0f, 10.0f }) { base(); set ("squeal", q); report ("  squeal knob at " + String (q, 0), through (p, x, sr), ev, sr); }
    base(); set ("gain", 10); report ("  gain at 10", through (p, x, sr), ev, sr); base(); set ("inTrim", 12); report ("  input +12 dB", through (p, x, sr), ev, sr); base(); set ("inTrim", 24); set ("gain", 10); report ("  input +24 dB, gain 10", through (p, x, sr), ev, sr); base(); set ("mid", 6); report ("  mid at 6", through (p, x, sr), ev, sr); base(); set ("drOn", 1); set ("drLevel", 12); report ("  overdrive on", through (p, x, sr), ev, sr);
    if (argc > 4)
    {
        AudioPluginFormatManager pm; pm.addFormat (new VST3PluginFormat()); OwnedArray<PluginDescription> t; pm.getFormat (0)->findAllTypesForFile (t, String::fromUTF8 (argv[4])); if (t.isEmpty()) { std::cout << "could not open that amp\n"; return 4; } String err; auto o = pm.createPluginInstance (*t[0], sr, 256, err); if (! o) { std::cout << err << "\n"; return 4; }
        for (int a = 5; a < argc; ++a) { const auto k = String (argv[a]); for (auto* q : o->getParameters()) if (q->getName (64).equalsIgnoreCase (k.upToFirstOccurrenceOf ("=", false, false))) q->setValue (k.fromFirstOccurrenceOf ("=", false, false).getFloatValue()); }
        std::cout << o->getName() << ": "; int c = 0; for (auto* q : o->getParameters()) if (++c < 40) std::cout << q->getName (24) << "=" << String (q->getValue(), 2) << "[" << q->getCurrentValueAsText() << "] "; std::cout << std::endl;
        auto y = through (*o, x, sr); report (o->getName() + " raw", y, ev, sr); for (int k = 0; k < numB; ++k) set (kParams[kOnParam[k]].id, k == bCab ? 1.0f : 0.0f); double e = 0; for (auto v : y) e = jmax (e, (double) std::abs (v)); for (auto& v : y) v *= (float) (0.5 / jmax (1e-6, e)); report (o->getName() + " + same cabinet", through (p, y, sr), ev, sr);
    }
    return 0;
}

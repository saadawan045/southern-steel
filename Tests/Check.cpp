// SteelCheck <Southern Steel.vst3> <output folder>: measures every tone and exercises the built plugin.
#include "../Source/Plugin.h"
#include <iostream>
using namespace juce;
AudioProcessor* JUCE_CALLTYPE createPluginFilter();
static int fails = 0;
static void check (bool ok, const String& s) { std::cout << (ok ? "PASS  " : "FAIL  ") << s << std::endl; if (! ok) ++fails; }

// Plucked-string test guitar: open-E chugs, power chords, then a lead line.
static std::vector<float> guitar (double sr)
{
    std::vector<float> out ((size_t) (sr * 7), 0.0f); Random rnd (7);
    auto pluck = [&] (double t, double f, double len, double damp, float amp)
    {
        const int n = (int) (sr / f); const double frac = sr / f - n; std::vector<double> d ((size_t) n + 1); double lp = 0, last = 0;
        for (auto& x : d) { lp += 0.55 * ((rnd.nextDouble() * 2 - 1) - lp); x = lp; }
        size_t k = 0; const size_t s0 = (size_t) (t * sr), cnt = (size_t) (len * sr); std::vector<double> comb ((size_t) jmax (1, n / 7), 0.0);
        for (size_t i = 0; i < cnt && s0 + i < out.size(); ++i)
        {
            const size_t k1 = (k + 1) % d.size(), k2 = (k + 2) % d.size();
            const double y = d[k]; const double z = (1 - frac) * d[k1] + frac * y; ignoreUnused (k2);
            d[k] = damp * (0.62 * z + 0.38 * last); last = z; k = k1;
            const double c = y - 0.8 * comb[i % comb.size()]; comb[i % comb.size()] = y;
            const double fade = jmin (1.0, (double) (cnt - i) / (0.005 * sr));
            out[s0 + i] += (float) (amp * c * fade);
        }
    };
    for (int i = 0; i < 12; ++i) { pluck (i * 0.16, 82.41, 0.11, 0.965, 0.5f); pluck (i * 0.16, 123.47, 0.11, 0.955, 0.3f); }
    for (int i = 0; i < 2; ++i) { const double r = i ? 98.0 : 82.41; pluck (2.1 + i * 1.1, r, 1.05, 0.9985, 0.4f); pluck (2.1 + i * 1.1, r * 1.4983, 1.05, 0.9985, 0.35f); pluck (2.1 + i * 1.1, r * 2, 1.05, 0.998, 0.3f); }
    const double lead[] = { 329.63, 392, 440, 493.88, 587.33, 659.26 };
    for (int i = 0; i < 6; ++i) pluck (4.4 + i * 0.25, lead[i], 0.25, 0.9992, 0.5f);
    float pk = 0; for (auto x : out) pk = jmax (pk, std::abs (x)); for (auto& x : out) x *= 0.4f / pk;   // about -8 dBFS peak
    return out;
}

static AudioBuffer<float> run (AudioProcessor& p, const std::vector<float>& in, double sr, int block, bool vary = false)
{
    p.setRateAndBufferSizeDetails (sr, block); p.prepareToPlay (sr, block);
    AudioBuffer<float> out (2, (int) in.size()); MidiBuffer m; Random r (3);
    for (int o = 0; o < (int) in.size();)
    {
        const int n = jmin ((int) in.size() - o, vary ? 1 + r.nextInt (block) : block);
        AudioBuffer<float> b (2, n); for (int c = 0; c < 2; ++c) b.copyFrom (c, 0, in.data() + o, n);
        p.processBlock (b, m); for (int c = 0; c < 2; ++c) out.copyFrom (c, o, b, c, 0, n); o += n;
    }
    return out;
}
static bool sane (const AudioBuffer<float>& b, float lim = 4) { for (int c = 0; c < 2; ++c) for (int i = 0; i < b.getNumSamples(); ++i) if (! std::isfinite (b.getSample (c, i)) || std::abs (b.getSample (c, i)) > lim) return false; return true; }
static double db (double x) { return 20 * std::log10 (x + 1e-12); }

static std::vector<float> spectrum (const AudioBuffer<float>& b, int from, int order, int hops)   // average power
{
    const int N = 1 << order; dsp::FFT fft (order); dsp::WindowingFunction<float> win ((size_t) N, dsp::WindowingFunction<float>::blackmanHarris, false);
    std::vector<float> acc ((size_t) N / 2, 0.0f), t ((size_t) N * 2);
    for (int h = 0; h < hops; ++h)
    {
        const int o = from + h * N / 2; if (o + N > b.getNumSamples()) break;
        std::fill (t.begin(), t.end(), 0.0f); std::copy_n (b.getReadPointer (0, o), N, t.begin());
        win.multiplyWithWindowingTable (t.data(), (size_t) N); fft.performFrequencyOnlyForwardTransform (t.data());
        for (int i = 0; i < N / 2; ++i) acc[(size_t) i] += t[(size_t) i] * t[(size_t) i];
    }
    return acc;
}
static double band (const std::vector<float>& s, double sr, double lo, double hi)
{ double e = 0; for (size_t i = 1; i < s.size(); ++i) { const double f = i * sr / (2.0 * s.size()); if (f >= lo && f < hi) e += s[i]; } return 10 * std::log10 (e + 1e-20); }
static void wav (const File& f, const AudioBuffer<float>& b, double sr)
{ f.deleteFile(); WavAudioFormat w; std::unique_ptr<AudioFormatWriter> wr (w.createWriterFor (new FileOutputStream (f), sr, 2, 24, {}, 0)); if (wr) wr->writeFromAudioSampleBuffer (b, 0, b.getNumSamples()); }

// Real recordings. Files are only ever opened for reading.
static AudioBuffer<float> readWav (const File& f, double& sr, double start = 0, double len = 1e9)
{
    AudioFormatManager fm; fm.registerBasicFormats(); std::unique_ptr<AudioFormatReader> r (fm.createReaderFor (f)); AudioBuffer<float> b;
    if (r == nullptr) return b;
    sr = r->sampleRate; const auto s0 = (int64) (start * sr); const int n = (int) jmax ((int64) 0, jmin (r->lengthInSamples - s0, (int64) (len * sr)));
    b.setSize ((int) r->numChannels, n); r->read (&b, 0, n, s0, true, true); return b;
}
static std::vector<double> frames (const float* x, int n, int hop) { std::vector<double> v; for (int o = 0; o + hop <= n; o += hop) { double e = 0; for (int i = 0; i < hop; ++i) e += (double) x[o + i] * x[o + i]; v.push_back (10 * std::log10 (e / hop + 1e-14)); } return v; }
static double pct (std::vector<double> v, double q) { if (v.empty()) return -140; std::sort (v.begin(), v.end()); return v[(size_t) (q * (v.size() - 1))]; }

static int scan (int argc, char** argv)
{
    std::cout << "   sec    sr ch   peak  crest  floor |  60-150 150-400 400-1k 1k-2.5k 2.5-6k 6-12k | busiest 20 s starts\n";
    for (int a = 2; a < argc; ++a)
    {
        double sr = 0; const File f (String::fromUTF8 (argv[a])); auto b = readWav (f, sr); const int n = b.getNumSamples(); if (n < 48000) { std::cout << "unreadable or short: " << f.getFileName() << "\n"; continue; }
        const float* x = b.getReadPointer (0); auto fr = frames (x, n, (int) (sr * 0.05)); std::vector<double> act, cr;
        for (int o = 0; o + (int) (sr * 0.05) <= n; o += (int) (sr * 0.05)) { double e = 0; float pk = 0; for (int i = 0; i < (int) (sr * 0.05); ++i) { e += x[o + i] * x[o + i]; pk = jmax (pk, std::abs (x[o + i])); } cr.push_back (db (pk) - 10 * std::log10 (e / (sr * 0.05) + 1e-14)); }
        const double top = pct (fr, 0.98); std::vector<double> c2; for (size_t i = 0; i < fr.size(); ++i) if (fr[i] > top - 20) c2.push_back (cr[i]);
        size_t best = 0; double bv = -1; const size_t W = 400; for (size_t i = 0; i + W <= fr.size(); i += 20) { double k = 0; for (size_t j = i; j < i + W; ++j) k += fr[j] > top - 20; if (k > bv) { bv = k; best = i; } }
        auto s = spectrum (b, (int) (best * 0.05 * sr), 12, 400); const double tot = band (s, sr, 30, 20000);
        std::cout << String (n / sr, 1).paddedLeft (' ', 6) << String ((int) sr).paddedLeft (' ', 7) << String (b.getNumChannels()).paddedLeft (' ', 3) << String (db (b.getMagnitude (0, 0, n)), 1).paddedLeft (' ', 7) << String (pct (c2, 0.5), 1).paddedLeft (' ', 7) << String (pct (fr, 0.03), 0).paddedLeft (' ', 7) << " |";
        const double e[] = { 60, 150, 400, 1000, 2500, 6000, 12000 }; for (int k = 0; k < 6; ++k) std::cout << String (band (s, sr, e[k], e[k + 1]) - tot, 1).paddedLeft (' ', 7);
        std::cout << " | " << String (best * 0.05, 1) << "  " << f.getParentDirectory().getParentDirectory().getFileName() << "/" << f.getFileName() << std::endl;
    }
    return 0;
}

// --di out start seconds left.wav [right.wav]
static int di (int argc, char** argv)
{
    if (argc < 6) return 2;
    const File dir (String::fromUTF8 (argv[2])); dir.createDirectory(); const double start = String (argv[3]).getDoubleValue(), len = String (argv[4]).getDoubleValue();
    std::vector<std::vector<float>> in; double sr = 48000;
    for (int a = 5; a < argc; ++a) { auto b = readWav (File (String::fromUTF8 (argv[a])), sr, start, len); if (b.getNumSamples() == 0) return 3; in.emplace_back (b.getReadPointer (0), b.getReadPointer (0) + b.getNumSamples()); }
    if (in.size() > 1) { const size_t n = jmin (in[0].size(), in[1].size()); in[0].resize (n); in[1].resize (n); }
    std::unique_ptr<AudioProcessor> own (createPluginFilter()); auto& p = dynamic_cast<SteelProcessor&> (*own); const int hop = (int) (sr * 0.05);
    auto fi = frames (in[0].data(), (int) in[0].size(), hop); const double top = pct (fi, 0.98);
    std::cout << "input loudest " << String (top, 1) << " dB RMS, quietest 3% " << String (pct (fi, 0.03), 1) << " dB, take " << String (in[0].size() / sr, 1) << " s\n";
    std::cout << "TONE                              RMS   peak | 60-150 150-400 400-1k 1k-2.5k 2.5-6k 6-12k | note range  cut-off%  width\n";
    for (int i = 0; i < (int) presets().size(); ++i)
    {
        p.applyPreset (i); auto o = run (p, in[0], sr, 256);
        if (in.size() > 1) { auto* q = p.state.getParameter ("dblOn"); q->setValueNotifyingHost (0); auto l = run (p, in[0], sr, 256), r = run (p, in[1], sr, 256); wav (dir.getChildFile (String (i + 1).paddedLeft ('0', 2) + " " + presets()[(size_t) i].name + " - both takes.wav"), [&] { AudioBuffer<float> m (2, l.getNumSamples()); m.copyFrom (0, 0, l, 0, 0, l.getNumSamples()); m.copyFrom (1, 0, r, 0, 0, l.getNumSamples()); return m; }(), sr); }
        wav (dir.getChildFile (String (i + 1).paddedLeft ('0', 2) + " " + presets()[(size_t) i].name + ".wav"), o, sr);
        auto s = spectrum (o, 0, 12, 100000); const double tot = band (s, sr, 30, 20000); auto fo = frames (o.getReadPointer (0), o.getNumSamples(), hop);
        const double ot = pct (fo, 0.98); int play = 0, cut = 0; std::vector<double> lv; for (size_t k = 0; k < fo.size(); ++k) if (fi[k] > top - 30) { ++play; lv.push_back (fo[k]); cut += fo[k] < ot - 35; }
        double lr = 0, ll = 0, rr = 0; for (int n = 0; n < o.getNumSamples(); ++n) { const double a = o.getSample (0, n), b = o.getSample (1, n); lr += a * b; ll += a * a; rr += b * b; }
        std::cout << String (presets()[(size_t) i].name).paddedRight (' ', 30) << String (db (o.getRMSLevel (0, 0, o.getNumSamples())), 1).paddedLeft (' ', 7) << String (db (o.getMagnitude (0, o.getNumSamples())), 1).paddedLeft (' ', 7) << " |";
        const double e[] = { 60, 150, 400, 1000, 2500, 6000, 12000 }; for (int k = 0; k < 6; ++k) std::cout << String (band (s, sr, e[k], e[k + 1]) - tot, 1).paddedLeft (' ', 7);
        std::cout << " |" << String (pct (lv, 0.9) - pct (lv, 0.1), 1).paddedLeft (' ', 9) << String (100.0 * cut / jmax (1, play), 1).paddedLeft (' ', 10) << String (lr / std::sqrt (ll * rr + 1e-20), 2).paddedLeft (' ', 9) << "  trim " << String (-17.0 - db (o.getRMSLevel (0, 0, o.getNumSamples())) + p.state.getRawParameterValue ("outLvl")->load(), 1) << std::endl;
    }
    return 0;
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;
    if (argc > 2 && String (argv[1]) == "--scan") return scan (argc, argv);
    if (argc > 2 && String (argv[1]) == "--di") return di (argc, argv);
    if (argc < 3) { std::cout << "usage: SteelCheck plugin.vst3 outdir\n"; return 2; }
    const File vst (String::fromUTF8 (argv[1])), dir (String::fromUTF8 (argv[2])); dir.createDirectory();
    std::unique_ptr<AudioProcessor> own (createPluginFilter()); auto& p = dynamic_cast<SteelProcessor&> (*own);
    const double sr = 48000; const auto dry = guitar (sr); const int np = (int) presets().size();

    std::cout << "\nTONE                              RMS   peak | 60-150 150-400 400-1k 1k-2.5k 2.5-6k 6-12k (dB vs total) | gap dB  corr\n";
    std::vector<std::array<double, 6>> shapes; std::vector<double> rmsAll;
    for (int i = 0; i < np; ++i)
    {
        p.applyPreset (i); const auto t0 = Time::getMillisecondCounterHiRes(); auto o = run (p, dry, sr, 256); const double cpu = (Time::getMillisecondCounterHiRes() - t0) / (dry.size() / sr * 10);
        auto s = spectrum (o, 0, 12, 100); const double tot = band (s, sr, 30, 20000);
        const double e[] = { 60, 150, 400, 1000, 2500, 6000, 12000 }; std::array<double, 6> v; for (int k = 0; k < 6; ++k) v[(size_t) k] = band (s, sr, e[k], e[k + 1]) - tot;
        const double rms = db (o.getRMSLevel (0, 0, (int) (sr * 5.8))), pk = db (o.getMagnitude (0, o.getNumSamples()));
        const double gap = db (o.getRMSLevel (0, (int) (sr * 6.5), (int) (sr * 0.4))) - rms;
        double lr = 0, ll = 0, rr = 0; for (int n = 0; n < o.getNumSamples(); ++n) { const double a = o.getSample (0, n), b = o.getSample (1, n); lr += a * b; ll += a * a; rr += b * b; }
        std::cout << String (presets()[(size_t) i].name).paddedRight (' ', 30) << String (rms, 1).paddedLeft (' ', 7) << String (pk, 1).paddedLeft (' ', 7) << " |";
        for (auto x : v) std::cout << String (x, 1).paddedLeft (' ', 7); std::cout << " |" << String (gap, 0).paddedLeft (' ', 6) << String (lr / std::sqrt (ll * rr + 1e-20), 2).paddedLeft (' ', 7) << "  cpu " << String (cpu, 1) << "%  trim " << String (-17.0 - rms + p.state.getRawParameterValue ("outLvl")->load(), 1) << std::endl;
        shapes.push_back (v); rmsAll.push_back (rms); if (! sane (o, 1.0f)) check (false, String (presets()[(size_t) i].name) + " clips or is not finite");
        wav (dir.getChildFile (String (i + 1).paddedLeft ('0', 2) + " " + presets()[(size_t) i].name + ".wav"), o, sr);
    }
    const auto mm = std::minmax_element (rmsAll.begin(), rmsAll.end()); check (*mm.second - *mm.first < 3.0, "tones are loudness matched within 3 dB on the test guitar (spread " + String (*mm.second - *mm.first, 2) + ")");
    double closest = 99; String pair; for (int a = 0; a < np; ++a) for (int b = a + 1; b < np; ++b) { double d = 0; for (size_t k = 0; k < 6; ++k) d += std::abs (shapes[(size_t) a][k] - shapes[(size_t) b][k]); if (d < closest) { closest = d; pair = String (presets()[(size_t) a].name) + " / " + presets()[(size_t) b].name; } }
    check (closest > 1.5, "every tone has its own spectrum (closest: " + pair + ", " + String (closest, 1) + " dB summed)");

    // Aliasing: bright cabless signal from a high note; anything off the harmonic grid is aliasing or noise.
    p.applyPreset (7); auto set = [&] (const char* id, float v) { auto* q = p.state.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
    set ("dblOn", 0); set ("room", 0); set ("chMix", 0); set ("wetAmp", 0); set ("gateThr", -90);
    std::vector<float> sine ((size_t) sr * 3); for (size_t i = 0; i < sine.size(); ++i) sine[i] = 0.3f * (float) std::sin (MathConstants<double>::twoPi * 1244.5 * i / sr);
    { auto s = spectrum (run (p, sine, sr, 256), (int) sr, 14, 6); double h = 0, x = 0; for (size_t i = 2; i < s.size(); ++i) { const double f = i * sr / (2.0 * s.size()), r = std::abs (f / 1244.5 - std::round (f / 1244.5)) * 1244.5; (r < 25 && f > 600 ? h : x) += s[i]; } const double a = 10 * std::log10 (x / h); check (a < -50, "aliasing at the highest gain, D#6: " + String (a, 1) + " dB"); }

    p.applyPreset (5); { auto a = run (p, dry, sr, 512), b = run (p, dry, sr, 512, true); check (sane (a) && sane (b), "varying block sizes stay finite"); }
    for (double r : { 44100.0, 96000.0, 192000.0 }) check (sane (run (p, guitar (r), r, 128), 1.2f), "runs at " + String (r, 0) + " Hz, latency " + String (p.getLatencySamples()));
    { std::vector<float> q (dry.size()); Random rn (1); for (auto& x : q) x = 0.0003f * (rn.nextFloat() * 2 - 1); auto o = run (p, q, sr, 256); check (db (o.getRMSLevel (0, 0, o.getNumSamples())) < -80, "gate silences hiss at -70 dBFS"); }
    { auto bad = dry; bad[1000] = std::numeric_limits<float>::quiet_NaN(); bad[2000] = std::numeric_limits<float>::infinity(); check (sane (run (p, bad, sr, 256)), "recovers from invalid input samples"); check (std::isfinite (p.inPeak.load()), "input meter recovers too"); }
    { Random rn (5); bool ok = true; for (int k = 0; k < 12; ++k) { for (int i = 0; i < numP; ++i) if (i != cabMode) p.state.getParameter (kParams[i].id)->setValueNotifyingHost (rn.nextFloat()); std::vector<float> shortDi (dry.begin(), dry.begin() + (int) sr); ok = ok && sane (run (p, shortDi, sr, 256), 40); } check (ok, "random knob settings stay stable"); }

    { p.applyPreset (6); set ("gain", 3.3f); MemoryBlock m; p.getStateInformation (m); p.applyPreset (0); p.setStateInformation (m.getData(), (int) m.getSize()); check (p.album() == 6 && std::abs (p.state.getRawParameterValue ("gain")->load() - 3.3f) < 0.01f, "saved projects restore the album and edited knobs"); }
    { AudioBuffer<float> i (1, 1024); i.clear(); i.setSample (0, 0, 1); i.setSample (0, 9, -0.5f); auto f = dir.getChildFile ("test_ir.wav"); f.deleteFile(); { WavAudioFormat w; std::unique_ptr<AudioFormatWriter> wr (w.createWriterFor (new FileOutputStream (f), sr, 1, 24, {}, 0)); wr->writeFromAudioSampleBuffer (i, 0, 1024); }
      p.applyPreset (5); auto a = run (p, dry, sr, 256); check (p.loadIr (f), "loads a cabinet impulse response"); set ("cabMode", 1); p.prepareToPlay (sr, 256); Thread::sleep (300); auto b = run (p, dry, sr, 256); check (sane (b) && b.getRMSLevel (0, 0, b.getNumSamples()) > 0.001f && std::abs (a.getRMSLevel (0, 0, 90000) - b.getRMSLevel (0, 0, 90000)) > 1e-4f, "impulse response changes the sound"); check (! p.loadIr (dir.getChildFile ("missing.wav")), "missing impulse response is rejected"); set ("cabMode", 0); f.deleteFile(); }

    p.applyPreset (6); { std::unique_ptr<AudioProcessorEditor> ed (p.createEditor()); auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.5f); auto f = dir.getChildFile ("interface.png"); f.deleteFile(); FileOutputStream os (f); check (PNGImageFormat().writeImageToStream (img, os), "interface draws"); }

    { AudioPluginFormatManager fm; fm.addFormat (new VST3PluginFormat()); OwnedArray<PluginDescription> types; fm.getFormat (0)->findAllTypesForFile (types, vst.getFullPathName()); check (types.size() == 1, "host finds the built VST3");
      if (types.size()) { String err; auto inst = fm.createPluginInstance (*types[0], sr, 256, err); check (inst != nullptr, "host loads the built VST3 " + err); if (inst) { auto o = run (*inst, dry, sr, 256); check (sane (o, 1.0f) && db (o.getRMSLevel (0, 0, o.getNumSamples())) > -40, "built VST3 makes sound: " + String (db (o.getRMSLevel (0, 0, o.getNumSamples())), 1) + " dB RMS"); check (inst->hasEditor(), "built VST3 has its interface"); inst->releaseResources(); } } }
    std::cout << "\n" << (fails ? String (fails) + " FAILED" : String ("ALL PASSED")) << std::endl; return fails ? 1 : 0;
}
